#include "g_local.h"
#include "../../Shared/ascendant_map_modes.h"
#include "zeq_ai_server.h"
#include "zeq_ai_team.h"

#define ASC_SERVER_MAX_MODELS 128
#define ASC_SERVER_LIST_BUFFER 32768

static char ascServerModels[ASC_SERVER_MAX_MODELS][MAX_QPATH];
static int ascServerModelCount;
static qboolean ascServerModelsBuilt;
static int ascServerNextFillTime;
static int ascServerLastPopulation;
static qboolean ascServerModelWarningPrinted;
static qboolean ascServerModeTransitionPending;
static qboolean ascServerMapTransitionPending;
static int ascServerTransitionLastSecond = -1;
static int ascServerRestartAt;
static int ascServerRestartLastSecond;
static char ascServerRestartMap[MAX_QPATH];
static char ascServerRestartConfig[MAX_QPATH];


static qboolean ASC_ServerFileExists( const char *path ) {
	return path && path[0]
		&& trap_FS_FOpenFile( path, NULL, FS_READ ) > 0;
}


static qboolean ASC_ServerHasModelPart(
	const char *modelName,
	const char *partName
) {
	char path[MAX_QPATH * 2];

	Com_sprintf(
		path, sizeof( path ),
		"players/%s/tier1/%s.iqm", modelName, partName
	);
	if ( ASC_ServerFileExists( path ) ) {
		return qtrue;
	}
	Com_sprintf(
		path, sizeof( path ),
		"players/%s/tier1/%s.md3", modelName, partName
	);
	return ASC_ServerFileExists( path );
}


/* Match the mandatory tier-1 checks used by the Ascendant bot menu. */
static qboolean ASC_ServerRuntimeModel(
	const char *modelName,
	const char *skinName
) {
	char path[MAX_QPATH * 2];
	qboolean skeletalBody;

	if ( !modelName || !modelName[0] || !skinName || !skinName[0] ) {
		return qfalse;
	}

	Com_sprintf( path, sizeof( path ), "players/%s/animation.cfg", modelName );
	if ( !ASC_ServerFileExists( path ) ) {
		Com_sprintf(
			path, sizeof( path ),
			"players/characters/%s/animation.cfg", modelName
		);
		if ( !ASC_ServerFileExists( path ) ) {
			return qfalse;
		}
	}

	Com_sprintf( path, sizeof( path ), "players/%s/tier1/icon.png", modelName );
	if ( !ASC_ServerFileExists( path ) ) {
		return qfalse;
	}

	Com_sprintf( path, sizeof( path ), "players/%s/tier1/body.zMesh", modelName );
	skeletalBody = ASC_ServerFileExists( path );
	if (
		!skeletalBody
		&& (
			!ASC_ServerHasModelPart( modelName, "lower" )
			|| !ASC_ServerHasModelPart( modelName, "upper" )
			|| !ASC_ServerHasModelPart( modelName, "head" )
		)
	) {
		return qfalse;
	}

	Com_sprintf(
		path, sizeof( path ),
		"players/%s/tier1/%s.skin", modelName, skinName
	);
	if ( ASC_ServerFileExists( path ) ) {
		return qtrue;
	}

	Com_sprintf(
		path, sizeof( path ),
		"players/%s/tier1/%slower_.skin", modelName, skinName
	);
	if ( !ASC_ServerFileExists( path ) ) {
		return qfalse;
	}
	Com_sprintf(
		path, sizeof( path ),
		"players/%s/tier1/%supper_.skin", modelName, skinName
	);
	if ( !ASC_ServerFileExists( path ) ) {
		return qfalse;
	}
	Com_sprintf(
		path, sizeof( path ),
		"players/%s/tier1/%shead_.skin", modelName, skinName
	);
	return ASC_ServerFileExists( path );
}


static void ASC_ServerBuildModelPool( void ) {
	static char directoryList[ASC_SERVER_LIST_BUFFER];
	static char fileList[ASC_SERVER_LIST_BUFFER];
	char directoryName[MAX_QPATH];
	char skinName[MAX_QPATH];
	char *directoryPointer;
	char *filePointer;
	int directoryCount;
	int fileCount;
	int directoryIndex;
	int fileIndex;
	int directoryLength;
	int fileLength;

	ascServerModelCount = 0;
	ascServerModelsBuilt = qtrue;
	directoryCount = trap_FS_GetFileList(
		"players/", "/", directoryList, sizeof( directoryList )
	);
	directoryPointer = directoryList;

	for (
		directoryIndex = 0;
		directoryIndex < directoryCount
			&& ascServerModelCount < ASC_SERVER_MAX_MODELS;
		directoryIndex++, directoryPointer += directoryLength + 1
	) {
		directoryLength = strlen( directoryPointer );
		Q_strncpyz( directoryName, directoryPointer, sizeof( directoryName ) );
		if (
			directoryName[0]
			&& directoryName[strlen( directoryName ) - 1] == '/'
		) {
			directoryName[strlen( directoryName ) - 1] = '\0';
		}
		if (
			!directoryName[0]
			|| !Q_stricmp( directoryName, "." )
			|| !Q_stricmp( directoryName, ".." )
			|| !Q_stricmp( directoryName, "ascendant_template" )
		) {
			continue;
		}

		fileCount = trap_FS_GetFileList(
			va( "players/%s", directoryName ),
			"png", fileList, sizeof( fileList )
		);
		filePointer = fileList;
		for (
			fileIndex = 0;
			fileIndex < fileCount;
			fileIndex++, filePointer += fileLength + 1
		) {
			fileLength = strlen( filePointer );
			COM_StripExtension( filePointer, skinName, sizeof( skinName ) );
			if ( Q_stricmpn( skinName, "icon_", 5 ) ) {
				continue;
			}
			if ( !ASC_ServerRuntimeModel( directoryName, skinName + 5 ) ) {
				continue;
			}
			Com_sprintf(
				ascServerModels[ascServerModelCount],
				sizeof( ascServerModels[ascServerModelCount] ),
				"%s/%s", directoryName, skinName + 5
			);
			ascServerModelCount++;
			/* One skin per character keeps a 16-player lobby unique. */
			break;
		}
	}

	G_Printf(
		"Ascendant server manager: %d safe bot models detected.\n",
		ascServerModelCount
	);
}


static int ASC_ServerPopulation( void ) {
	int clientNum;
	int connected;
	gentity_t *entity;

	connected = 0;
	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		entity = &g_entities[clientNum];
		if (
			entity->inuse
			&& entity->client
			&& entity->client->pers.connected != CON_DISCONNECTED
		) {
			connected++;
		}
	}
	return connected;
}


static qboolean ASC_ServerModelOccupied( const char *model ) {
	char userinfo[MAX_INFO_STRING];
	char occupied[MAX_QPATH];
	char requested[MAX_QPATH];
	char *separator;
	int clientNum;

	Q_strncpyz( requested, model, sizeof( requested ) );
	separator = strchr( requested, '/' );
	if ( separator ) {
		*separator = '\0';
	}

	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		if (
			!g_entities[clientNum].inuse
			|| !g_entities[clientNum].client
			|| g_entities[clientNum].client->pers.connected == CON_DISCONNECTED
		) {
			continue;
		}
		trap_GetUserinfo( clientNum, userinfo, sizeof( userinfo ) );
		Q_strncpyz(
			occupied, Info_ValueForKey( userinfo, "model" ), sizeof( occupied )
		);
		separator = strchr( occupied, '/' );
		if ( separator ) {
			*separator = '\0';
		}
		if ( !Q_stricmp( occupied, requested ) ) {
			return qtrue;
		}
	}
	return qfalse;
}


static int ASC_ServerPickModel( void ) {
	int start;
	int offset;
	int candidate;

	if ( ascServerModelCount <= 0 ) {
		return -1;
	}
	start = rand() % ascServerModelCount;
	for ( offset = 0; offset < ascServerModelCount; offset++ ) {
		candidate = ( start + offset ) % ascServerModelCount;
		if ( !ASC_ServerModelOccupied( ascServerModels[candidate] ) ) {
			return candidate;
		}
	}
	/* More slots than characters: reuse only after every unique model is used. */
	return start;
}


static const char *ASC_ServerBotTeam( void ) {
	static const char *roundTeams[3] = { "red", "blue", "green" };
	static const char *powerTeams[ZEQ_AI_POWER_TEAM_MAX] = {
		"team_a", "team_b", "team_c", "team_d",
		"team_e", "team_f", "team_g", "team_h"
	};
	int populations[ZEQ_AI_DUO_TEAM_COUNT];
	int teamCount;
	int clientNum;
	int team;
	int minimum;
	int start;
	int offset;
	int selected;
	gentity_t *entity;

	if ( g_ascendantBattleRoyale.integer
		&& g_ascendantPowerTournament.integer ) {
		teamCount = g_ascendantPowerTournamentTeams.integer;
		if ( teamCount <= 0 ) teamCount = ( ASC_ServerPopulation() + 9 ) / 10;
		if ( teamCount < 2 ) teamCount = 2;
		if ( teamCount > ZEQ_AI_POWER_TEAM_MAX ) teamCount = ZEQ_AI_POWER_TEAM_MAX;
	} else if ( g_ascendantBattleRoyale.integer ) {
		if ( !g_ascendantBattleRoyaleDuos.integer ) {
			return "free";
		}
		teamCount = (ZEQ_AI_ServerLobbyTarget()+1)/2;
        if(teamCount<2)teamCount=2;
	} else if ( g_ascendantRounds.integer ) {
		teamCount = g_ascendantTeamDuel.integer ? 2 : 3;
	} else {
		return "free";
	}

	memset( populations, 0, sizeof( populations ) );
	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		entity = &g_entities[clientNum];
		if (
			!entity->inuse || !entity->client
			|| entity->client->pers.connected == CON_DISCONNECTED
		) {
			continue;
		}
		team = (int)ZEQ_AI_TeamGet( entity );
		if ( g_ascendantPowerTournament.integer ) {
			team -= (int)ZEQ_AI_DUO_TEAM_FIRST;
		} else if ( g_ascendantBattleRoyaleDuos.integer ) {
			team -= (int)ZEQ_AI_DUO_TEAM_FIRST;
		} else {
			team -= (int)ZEQ_AI_TEAM_RED;
		}
		if ( team >= 0 && team < teamCount ) {
			populations[team]++;
		}
	}

	minimum = populations[0];
	for ( team = 1; team < teamCount; team++ ) {
		if ( populations[team] < minimum ) {
			minimum = populations[team];
		}
	}
	start = rand() % teamCount;
	selected = 0;
	for ( offset = 0; offset < teamCount; offset++ ) {
		team = ( start + offset ) % teamCount;
		if ( populations[team] == minimum ) {
			selected = team;
			break;
		}
	}
	if ( g_ascendantPowerTournament.integer ) return powerTeams[selected];
	return g_ascendantBattleRoyaleDuos.integer
		? ZEQ_AI_TeamName((zeqAITeam_t)(ZEQ_AI_DUO_TEAM_FIRST+selected)) : roundTeams[selected];
}


static const char *ASC_ServerDifficulty( void ) {
	static const char *levels[4] = { "easy", "normal", "hard", "elite" };
	if ( !Q_stricmp( g_ascendantBotDifficulty.string, "random" ) )
		return levels[rand() % 4];
	if ( !Q_stricmp( g_ascendantBotDifficulty.string, "easy" ) ) return "easy";
	if ( !Q_stricmp( g_ascendantBotDifficulty.string, "hard" ) ) return "hard";
	if ( !Q_stricmp( g_ascendantBotDifficulty.string, "elite" ) ) return "elite";
	return "normal";
}


static qboolean ASC_ServerPrepareFillBot( char *command, int size ) {
	char botName[64];
	char modelName[MAX_QPATH];
	char *separator;
	int modelIndex;

	if ( !ascServerModelsBuilt ) {
		ASC_ServerBuildModelPool();
	}
	if ( ascServerModelCount <= 0 ) {
		if ( !ascServerModelWarningPrinted ) {
			G_Printf( "Ascendant autofill: no safe player models were found.\n" );
			ascServerModelWarningPrinted = qtrue;
		}
		return qfalse;
	}
	modelIndex = ASC_ServerPickModel();
	if ( modelIndex < 0 ) return qfalse;
	Q_strncpyz( modelName, ascServerModels[modelIndex], sizeof( modelName ) );
	Q_strncpyz( botName, modelName, sizeof( botName ) );
	separator = strchr( botName, '/' );
	if ( separator ) *separator = '\0';
	Com_sprintf( command, size, "addbot \"%s\" \"%s\" %s %s\n",
		botName, modelName, ASC_ServerDifficulty(), ASC_ServerBotTeam() );
	return qtrue;
}

qboolean ZEQ_AI_QueueTournamentBot(const char *model) {
 char command[256],name[MAX_QPATH],*slash;
 if(!trap_Cvar_VariableIntegerValue("bot_enable") || ASC_ServerPopulation()>=level.maxclients)return qfalse;
 if(model){
  Q_strncpyz(name,model,sizeof(name));slash=strchr(name,'/');if(slash)*slash=0;
  Com_sprintf(command,sizeof(command),"addbot \"%s\" \"%s\" %s free\n",
   name,model,ASC_ServerDifficulty());
 }else if(!ASC_ServerPrepareFillBot(command,sizeof(command)))return qfalse;
 trap_SendConsoleCommand(EXEC_INSERT,command);
 return qtrue;
}

static void ASC_ServerAutoFillFrame( void ) {
	char command[256];
	int connected = ASC_ServerPopulation();
	int target;

	if ( ASC_TournamentEnabled() || !g_ascendantAutoFill.integer ) {
		ascServerLastPopulation = connected;
		return;
	}

	target = ZEQ_AI_ServerLobbyTarget();
	if ( ascServerLastPopulation < 0 ) {
		ascServerLastPopulation = connected;
		ascServerNextFillTime = level.time + 1500;
		return;
	}
	if ( connected != ascServerLastPopulation ) {
		ascServerLastPopulation = connected;
		ascServerNextFillTime = level.time + 1500;
		return;
	}
	if ( connected >= target || level.time < ascServerNextFillTime ) {
		return;
	}

	if ( !ASC_ServerPrepareFillBot( command, sizeof(command) ) ) return;
	trap_SendConsoleCommand( EXEC_APPEND, command );
	ascServerLastPopulation = connected + 1;
	ascServerNextFillTime = level.time + 900;
}

static void ASC_ServerPrefillMatch( const char *expected ) {
	char command[256];
	int i, connected = ASC_ServerPopulation();
	int reserved = 1;

	if ( ASC_TournamentEnabled() || !g_ascendantAutoFill.integer || trap_Cvar_VariableIntegerValue("dedicated") ) return;
	/* Retry only when the preceding addbot actually filled its slot. */
	if ( expected[0] && atoi(expected) != connected ) return;
	for ( i = 0; i < level.maxclients; i++ ) {
		gentity_t *ent = &g_entities[i];
		if ( ent->inuse && ent->client && ent->client->pers.localClient
			&& ent->client->pers.connected != CON_DISCONNECTED
			&& !(ent->r.svFlags & SVF_BOT) ) {
			reserved = 0;
			break;
		}
	}
	if ( connected + reserved >= ZEQ_AI_ServerLobbyTarget() ) return;
	if ( !ASC_ServerPrepareFillBot(command, sizeof(command)) ) return;
	trap_SendConsoleCommand( EXEC_INSERT, va("%sasc_match_prefill %d\n", command, connected + 1) );
}


static const char *ASC_ServerCurrentMode( void ) {
	if ( g_gametype.integer == GT_TOURNAMENT
		&& g_ascendantTournament.integer ) return "tournament";
	if ( g_ascendantPowerTournament.integer ) return "top";
	if ( g_ascendantBattleRoyale.integer ) {
		return g_ascendantBattleRoyaleDuos.integer ? "brduos" : "brsolo";
	}
	if ( g_ascendantRounds.integer ) {
		return g_ascendantTeamDuel.integer ? "teamduel" : "teamrounds";
	}
	return "struggle";
}


static int ASC_ServerModeRoundLimit( const char *modeName ) {
	int limit;

	if ( !Q_stricmp( modeName, "brsolo" ) ) {
		limit = g_ascendantRotationBRSoloRounds.integer;
	} else if ( !Q_stricmp( modeName, "brduos" ) ) {
		limit = g_ascendantRotationBRDuosRounds.integer;
	} else if ( !Q_stricmp( modeName, "teamrounds" )
		|| !Q_stricmp( modeName, "teamduel" ) ) {
		limit = g_ascendantRotationTeamRounds.integer;
	} else {
		limit = g_ascendantRotationStruggleRounds.integer;
	}
	if ( limit < 1 ) limit = 1;
	if ( limit > 99 ) limit = 99;
	return limit;
}


static int ASC_ServerParseModes(
	char modes[8][24],
	int capacity
) {
	char buffer[MAX_CVAR_VALUE_STRING];
	char *pointer;
	char *start;
	int count;
	int length;

	Q_strncpyz( buffer, g_ascendantRotationModes.string, sizeof( buffer ) );
	pointer = buffer;
	count = 0;
	while ( *pointer && count < capacity ) {
		while ( *pointer == ' ' || *pointer == ',' || *pointer == ';' ) pointer++;
		if ( !*pointer ) break;
		start = pointer;
		while ( *pointer && *pointer != ' ' && *pointer != ',' && *pointer != ';' ) pointer++;
		length = pointer - start;
		if ( length <= 0 || length >= 24 ) continue;
		Q_strncpyz( modes[count], start, length + 1 );
		if (
			Q_stricmp( modes[count], "struggle" )
			&& Q_stricmp( modes[count], "teamrounds" )
			&& Q_stricmp( modes[count], "teamduel" )
			&& Q_stricmp( modes[count], "brsolo" )
			&& Q_stricmp( modes[count], "brduos" )
		) {
			continue;
		}
		count++;
	}
	return count;
}


static const char *ASC_ServerNextMode( void ) {
	static char modes[8][24];
	const char *current;
	int count;
	int index;

	count = ASC_ServerParseModes( modes, 8 );
	if ( count <= 0 ) {
		return ASC_ServerCurrentMode();
	}
	current = ASC_ServerCurrentMode();
	for ( index = 0; index < count; index++ ) {
		if ( !Q_stricmp( modes[index], current ) ) {
			return modes[( index + 1 ) % count];
		}
	}
	return modes[0];
}


static void ASC_ServerSetMode( const char *modeName ) {
	trap_Cvar_Set( "g_ascendantTeamDuel",
		!Q_stricmp( modeName, "teamduel" ) ? "1" : "0" );
	if ( !Q_stricmp( modeName, "brsolo" ) ) {
		trap_Cvar_Set( "g_ascendantRounds", "0" );
		trap_Cvar_Set( "g_ascendantBattleRoyale", "1" );
		trap_Cvar_Set( "g_ascendantBattleRoyaleDuos", "0" );
	} else if ( !Q_stricmp( modeName, "brduos" ) ) {
		trap_Cvar_Set( "g_ascendantRounds", "0" );
		trap_Cvar_Set( "g_ascendantBattleRoyale", "1" );
		trap_Cvar_Set( "g_ascendantBattleRoyaleDuos", "1" );
	} else if ( !Q_stricmp( modeName, "teamrounds" )
		|| !Q_stricmp( modeName, "teamduel" ) ) {
		trap_Cvar_Set( "g_ascendantRounds", "1" );
		trap_Cvar_Set( "g_ascendantBattleRoyale", "0" );
		trap_Cvar_Set( "g_ascendantBattleRoyaleDuos", "0" );
	} else {
		trap_Cvar_Set( "g_ascendantRounds", "0" );
		trap_Cvar_Set( "g_ascendantBattleRoyale", "0" );
		trap_Cvar_Set( "g_ascendantBattleRoyaleDuos", "0" );
	}
}


static void ASC_ServerCurrentMap( char *mapName, int mapNameSize ) {
	trap_Cvar_VariableStringBuffer( "mapname", mapName, mapNameSize );
	if ( !mapName[0] ) {
		Q_strncpyz( mapName, "desert", mapNameSize );
	}
}

static qboolean ASC_ServerMapInList( const char *mapName, const char *list ) {
	char copy[MAX_CVAR_VALUE_STRING];
	char *cursor;
	char *token;

	if ( !list || !list[0] ) return qfalse;
	Q_strncpyz( copy, list, sizeof( copy ) );
	cursor = copy;
	while ( 1 ) {
		token = COM_Parse( &cursor );
		if ( !token[0] ) break;
		if ( !Q_stricmp( token, mapName ) ) return qtrue;
	}
	return qfalse;
}

static qboolean ASC_ServerMapAllowed( const char *mapName ) {
	qboolean hasSelection;

	hasSelection = g_ascendantRotationMaps.string[0]
		|| g_ascendantRotationMaps2.string[0]
		|| g_ascendantRotationMaps3.string[0]
		|| g_ascendantRotationMaps4.string[0];
	if ( !hasSelection ) return qtrue;
	return ASC_ServerMapInList( mapName, g_ascendantRotationMaps.string )
		|| ASC_ServerMapInList( mapName, g_ascendantRotationMaps2.string )
		|| ASC_ServerMapInList( mapName, g_ascendantRotationMaps3.string )
		|| ASC_ServerMapInList( mapName, g_ascendantRotationMaps4.string );
}


static void ASC_ServerRandomMap( char *mapName, int mapNameSize, int mode ) {
	static char mapList[ASC_SERVER_LIST_BUFFER];
	char current[MAX_QPATH];
	static char candidates[128][MAX_QPATH];
	char stripped[MAX_QPATH];
	char *pointer;
	int fileCount;
	int fileIndex;
	int fileLength;
	int candidateCount;

	ASC_ServerCurrentMap( current, sizeof( current ) );
	fileCount = trap_FS_GetFileList(
		"maps", "bsp", mapList, sizeof( mapList )
	);
	pointer = mapList;
	candidateCount = 0;
	for (
		fileIndex = 0;
		fileIndex < fileCount && candidateCount < 128;
		fileIndex++, pointer += fileLength + 1
	) {
		fileLength = strlen( pointer );
		COM_StripExtension( pointer, stripped, sizeof( stripped ) );
		if ( !stripped[0] ) continue;
		if (!ASC_ModeMapAllowed(mode,stripped)) continue;
		if ( !ASC_ServerMapAllowed( stripped ) ) continue;
		if ( fileCount > 1 && !Q_stricmp( stripped, current ) ) continue;
		Q_strncpyz(
			candidates[candidateCount++], stripped,
			sizeof( candidates[0] )
		);
	}
	if ( candidateCount <= 0 ) {
		Q_strncpyz( mapName, current, mapNameSize );
		return;
	}
	if(trap_Cvar_VariableIntegerValue("g_ascendantMapRotationSequential")) {
		const char *lists[4];char list[MAX_CVAR_VALUE_STRING],*p,*token;int chunk,i,first=-1;qboolean after=qfalse;
		lists[0]=g_ascendantRotationMaps.string;lists[1]=g_ascendantRotationMaps2.string;lists[2]=g_ascendantRotationMaps3.string;lists[3]=g_ascendantRotationMaps4.string;
		for(chunk=0;chunk<4;chunk++){Q_strncpyz(list,lists[chunk],sizeof(list));p=list;
			while((token=COM_Parse(&p))[0]){
				if(!Q_stricmp(token,current)){after=qtrue;continue;}
				for(i=0;i<candidateCount;i++)if(!Q_stricmp(token,candidates[i]))break;
				if(i==candidateCount)continue;if(first<0)first=i;
				if(after){Q_strncpyz(mapName,candidates[i],mapNameSize);return;}
			}}
		Q_strncpyz(mapName,candidates[first>=0?first:0],mapNameSize);return;
	}
	Q_strncpyz(
		mapName, candidates[rand() % candidateCount], mapNameSize
	);
}


void ZEQ_AI_ServerRoundCompleted( void ) {
	int progress;
	int mapProgress;

	if ( g_ascendantModeRotation.integer ) {
		progress = g_ascendantRotationProgress.integer + 1;
		trap_Cvar_Set( "g_ascendantRotationProgress", va( "%d", progress ) );
		if ( progress >= ASC_ServerModeRoundLimit( ASC_ServerCurrentMode() ) ) {
			ascServerModeTransitionPending = qtrue;
		}
	}
	ascServerTransitionLastSecond = -1;

	if (
		g_ascendantRandomMaps.integer
		&& g_ascendantRandomMapInterval.integer > 0
	) {
		mapProgress = g_ascendantRandomMapProgress.integer + 1;
		trap_Cvar_Set( "g_ascendantRandomMapProgress", va( "%d", mapProgress ) );
		if ( mapProgress >= g_ascendantRandomMapInterval.integer ) {
			ascServerMapTransitionPending = qtrue;
		}
	}
}


void ZEQ_AI_ServerPublishTransitionCountdown( int finishTime ) {
	int seconds;
	const char *nextMode;

	if ( !ZEQ_AI_ServerRotationPending() || finishTime <= level.time ) return;
	seconds = ( finishTime - level.time + 999 ) / 1000;
	/* Leave the victory/MVP announcement readable first, then use the final
	 * five seconds for the actual mode-change countdown. */
	if ( seconds > 5 ) return;
	if ( seconds == ascServerTransitionLastSecond ) return;
	ascServerTransitionLastSecond = seconds;
	nextMode = ascServerModeTransitionPending
		? ASC_ServerNextMode() : ASC_ServerCurrentMode();
	trap_SendServerCommand( -1, va(
		"cp \"NEXT MODE: %s IN %d SECONDS\"", nextMode, seconds ) );
}


static void ASC_ServerResetPersistentTeams( const char *nextMode ) {
	char userinfo[MAX_INFO_STRING];
	const char *team;
	const char *replacement;
	int clientNum;

	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		if ( level.clients[clientNum].pers.connected == CON_DISCONNECTED ) continue;
		trap_GetUserinfo( clientNum, userinfo, sizeof( userinfo ) );
		team = Info_ValueForKey( userinfo, "ai_team" );
		replacement = NULL;
		/* Struggle begins as free-for-all after a team mode. Players may still
		 * choose a colour later from the menu. */
		if ( !Q_stricmp( nextMode, "struggle" )
			|| !Q_stricmp( nextMode, "brsolo" ) ) {
			replacement = "free";
		} else if ( !Q_stricmp( nextMode, "teamduel" )
			&& Q_stricmp( team, "red" ) && Q_stricmp( team, "blue" ) ) {
			replacement = "auto";
		}
		if ( replacement ) {
			Info_SetValueForKey( userinfo, "ai_team", replacement );
			trap_SetUserinfo( clientNum, userinfo );
		}
	}
}


qboolean ZEQ_AI_ServerRotationPending( void ) {
	return ascServerModeTransitionPending || ascServerMapTransitionPending;
}


qboolean ZEQ_AI_ServerApplyPendingTransition( void ) {
	char mapName[MAX_QPATH];
	const char *nextMode;

	if ( !ZEQ_AI_ServerRotationPending() ) {
		return qfalse;
	}

	nextMode = ascServerModeTransitionPending ? ASC_ServerNextMode() : ASC_ServerCurrentMode();
	ASC_ServerCurrentMap( mapName, sizeof( mapName ) );
	if (g_ascendantRandomMaps.integer || !ASC_ModeMapAllowed(ASC_MapModeNumber(nextMode),mapName))
		ASC_ServerRandomMap(mapName,sizeof(mapName),ASC_MapModeNumber(nextMode));
	if (!ASC_ModeMapAllowed(ASC_MapModeNumber(nextMode),mapName)) {
		/* This rotation slot has no installed compatible map. Stay in the
		 * current match rather than starting a mode on an incompatible map. */
		ascServerModeTransitionPending=ascServerMapTransitionPending=qfalse;
		ascServerTransitionLastSecond=-1;
		trap_Cvar_Set("g_ascendantRotationProgress","0");
		trap_Cvar_Set("g_ascendantRandomMapProgress","0");
		return qfalse;
	}
	if (ascServerModeTransitionPending) {
		ASC_ServerResetPersistentTeams(nextMode);
		ASC_ServerSetMode(nextMode);
		trap_Cvar_Set("g_ascendantRotationProgress","0");
	}
	trap_Cvar_Set( "g_ascendantRandomMapProgress", "0" );

	trap_SendServerCommand(
		-1,
		va(
			"print \"ROTATING TO %s ON %s / CAMBIANDO A %s EN %s\\n\"",
			nextMode, mapName, nextMode, mapName
		)
	);
	trap_SendConsoleCommand( EXEC_APPEND, va( "map \"%s\"\n", mapName ) );
	ascServerModeTransitionPending = qfalse;
	ascServerMapTransitionPending = qfalse;
	ascServerTransitionLastSecond = -1;
	return qtrue;
}


int ZEQ_AI_ServerLobbyTarget( void ) {
	int target;

	if ( !g_ascendantAutoFill.integer ) {
		return 2;
	}
	target = g_ascendantAutoFillTarget.integer;
	if ( target < 2 ) target = 2;
	if ( target > level.maxclients ) target = level.maxclients;
	return target;
}


static qboolean ASC_ServerValidMap( const char *mapName ) {
	char path[MAX_QPATH * 2];

	if ( !mapName || !mapName[0] ) return qfalse;
	Com_sprintf( path, sizeof( path ), "maps/%s.bsp", mapName );
	return ASC_ServerFileExists( path );
}


static void ASC_ServerCommandRestart( void ) {
	char secondsText[16];
	char mapName[MAX_QPATH];
	char configName[MAX_QPATH];
	int seconds;

	trap_Argv( 1, secondsText, sizeof( secondsText ) );
	trap_Argv( 2, mapName, sizeof( mapName ) );
	trap_Argv( 3, configName, sizeof( configName ) );
	seconds = secondsText[0] ? atoi( secondsText ) : 10;
	if ( seconds < 0 ) seconds = 0;
	if ( seconds > 60 ) seconds = 60;
	if ( mapName[0] && !ASC_ServerValidMap( mapName ) ) {
		G_Printf( "asc_restart: unknown map '%s'.\n", mapName );
		return;
	}
	ascServerRestartAt = level.time + seconds * 1000;
	ascServerRestartLastSecond = -1;
	Q_strncpyz( ascServerRestartMap, mapName, sizeof( ascServerRestartMap ) );
	Q_strncpyz(
		ascServerRestartConfig, configName, sizeof( ascServerRestartConfig )
	);
	G_Printf( "Ascendant restart scheduled in %d seconds.\n", seconds );
}


static void ASC_ServerRestartFrame( void ) {
	int seconds;

	if ( ascServerRestartAt <= 0 ) return;
	seconds = ( ascServerRestartAt - level.time + 999 ) / 1000;
	if ( seconds < 0 ) seconds = 0;
	if ( seconds != ascServerRestartLastSecond ) {
		ascServerRestartLastSecond = seconds;
		trap_SendServerCommand(
			-1,
			va(
				"cp \"SERVER RESTART IN %d / REINICIO DEL SERVIDOR EN %d\"",
				seconds, seconds
			)
		);
	}
	if ( level.time < ascServerRestartAt ) return;

	if ( ascServerRestartConfig[0] ) {
		trap_SendConsoleCommand(
			EXEC_APPEND, va( "exec \"%s\"\n", ascServerRestartConfig )
		);
	}
	if ( ascServerRestartMap[0] ) {
		trap_SendConsoleCommand(
			EXEC_APPEND, va( "map \"%s\"\n", ascServerRestartMap )
		);
	} else {
		trap_SendConsoleCommand( EXEC_APPEND, "map_restart 0\n" );
	}
	ascServerRestartAt = 0;
	ascServerRestartMap[0] = '\0';
	ascServerRestartConfig[0] = '\0';
}


static void ASC_ServerPrintStatus( void ) {
	G_Printf(
		"Ascendant server: mode=%s rotation=%d progress=%d/%d randomMaps=%d "
		"autofill=%d target=%d players=%d/%d BRtime=%ds lobby=%ds\n",
		ASC_ServerCurrentMode(),
		g_ascendantModeRotation.integer,
		g_ascendantRotationProgress.integer,
		ASC_ServerModeRoundLimit( ASC_ServerCurrentMode() ),
		g_ascendantRandomMaps.integer,
		g_ascendantAutoFill.integer,
		ZEQ_AI_ServerLobbyTarget(),
		ASC_ServerPopulation(), level.maxclients,
		g_ascendantBattleRoyaleTime.integer,
		g_ascendantBattleRoyaleStartDelay.integer
	);
}


qboolean ZEQ_AI_ServerConsoleCommand( const char *command ) {
	char value[MAX_CVAR_VALUE_STRING];
	char targetText[16];
	if ( !Q_stricmp( command, "asc_match_prefill" ) ) {
		trap_Argv( 1, targetText, sizeof(targetText) );
		ASC_ServerPrefillMatch( targetText );
		return qtrue;
	}

	if ( !Q_stricmp( command, "asc_server_status" ) ) {
		ASC_ServerPrintStatus();
		return qtrue;
	}
	if ( !Q_stricmp( command, "asc_server_help" ) ) {
		G_Printf(
			"Ascendant commands:\n"
			"  asc_server_status\n"
			"  asc_rotation <0|1> \"brsolo brduos teamrounds teamduel struggle\"\n"
			"  asc_rotation_next\n"
			"  asc_randommaps <0|1> [round interval, 0=mode changes]\n"
			"  asc_autofill <0|1> [target] [easy|normal|hard|elite]\n"
			"  asc_restart [seconds] [map] [config]\n"
		);
		return qtrue;
	}
	if ( !Q_stricmp( command, "asc_restart" ) ) {
		ASC_ServerCommandRestart();
		return qtrue;
	}
	if ( !Q_stricmp( command, "asc_rotation_next" ) ) {
		ascServerModeTransitionPending = qtrue;
		ZEQ_AI_ServerApplyPendingTransition();
		return qtrue;
	}
	if ( !Q_stricmp( command, "asc_rotation" ) ) {
		trap_Argv( 1, value, sizeof( value ) );
		if ( value[0] ) trap_Cvar_Set( "g_ascendantModeRotation", atoi( value ) ? "1" : "0" );
		trap_Argv( 2, value, sizeof( value ) );
		if ( value[0] ) trap_Cvar_Set( "g_ascendantRotationModes", value );
		ASC_ServerPrintStatus();
		return qtrue;
	}
	if ( !Q_stricmp( command, "asc_randommaps" ) ) {
		trap_Argv( 1, value, sizeof( value ) );
		if ( value[0] ) trap_Cvar_Set( "g_ascendantRandomMaps", atoi( value ) ? "1" : "0" );
		trap_Argv( 2, value, sizeof( value ) );
		if ( value[0] ) trap_Cvar_Set( "g_ascendantRandomMapInterval", value );
		ASC_ServerPrintStatus();
		return qtrue;
	}
	if ( !Q_stricmp( command, "asc_autofill" ) ) {
		trap_Argv( 1, value, sizeof( value ) );
		if ( value[0] ) trap_Cvar_Set( "g_ascendantAutoFill", atoi( value ) ? "1" : "0" );
		trap_Argv( 2, targetText, sizeof( targetText ) );
		if ( targetText[0] ) trap_Cvar_Set( "g_ascendantAutoFillTarget", targetText );
		trap_Argv( 3, value, sizeof( value ) );
		if ( value[0] ) trap_Cvar_Set( "g_ascendantBotDifficulty", value );
		ascServerNextFillTime = level.time + 500;
		ASC_ServerPrintStatus();
		return qtrue;
	}
	return qfalse;
}


void ZEQ_AI_ServerInit( void ) {
	ascServerModelsBuilt = qfalse;
	ascServerModelCount = 0;
	ascServerNextFillTime = level.time + 1500;
	ascServerLastPopulation = -1;
	ascServerModelWarningPrinted = qfalse;
	ascServerModeTransitionPending = qfalse;
	ascServerMapTransitionPending = qfalse;
	ascServerRestartAt = 0;
	ascServerRestartLastSecond = -1;
	ascServerRestartMap[0] = '\0';
	ascServerRestartConfig[0] = '\0';
}


void ZEQ_AI_ServerFrame( void ) {
	ASC_ServerRestartFrame();
	ASC_ServerAutoFillFrame();
}
