/*
===========================================================================
ZEQ2: Ascendant - configurador de bots
===========================================================================
*/

#include "ui_local.h"
#include "ui_remake.h"
#include "ui_mode_context.h"
static const char *abModeTeams[10];
static void AscendantBots_ModernDraw(void);
static void AscendantBots_ModernLayout(qboolean manager);
static void AscendantBots_ModernManagerDraw(void);

#define ASC_BOTS_FRAME "interface/art/addbotframe"

#define ASC_BOTS_MAX_MODELS 256
#define ASC_BOTS_LIST_BUFFER 8192
#define ASC_BOTS_SAFE_UNIQUE_MODELS 16
#define ID_ASC_BOT_ADD  700
#define ID_ASC_BOT_BACK 701
#define ID_ASC_BOT_MODEL 702
#define ID_ASC_BOT_MANAGE 703
#define ID_ASC_BOT_RANDOM 704
#define ID_ASC_BOT_FILL 705

#define ID_ASC_BOT_REMOVE 710
#define ID_ASC_BOT_REMOVE_ALL 711
#define ID_ASC_BOT_REFRESH 712
#define ID_ASC_BOT_MANAGER_BACK 713

typedef struct {
	menuframework_s menu;
	menubitmap_s frame;
	menutext_s banner;
	menufield_s name;
	menulist_s model;
	menulist_s difficulty;
	menulist_s team;
	menutext_s add;
	menutext_s random;
	menutext_s fill;
	menutext_s manage;
	menutext_s back;
	int selectedModel;
	int namedModel;
	qboolean roundsMode;
	qboolean battleRoyaleMode;
	qboolean battleRoyaleDuosMode;
	int nextSafeAddTime;
	int addedCount;
	char status[128];
} ascendantBotMenu_t;

static ascendantBotMenu_t s_ascendantBots;

typedef struct {
	menuframework_s menu;
	menubitmap_s frame;
	menutext_s banner;
	menulist_s bot;
	menutext_s remove;
	menutext_s removeAll;
	menutext_s refresh;
	menutext_s back;
	char status[128];
} ascendantBotManagerMenu_t;

static ascendantBotManagerMenu_t s_ascendantBotManager;
static char ascendantConnectedBotLabels[MAX_CLIENTS][96];
static const char *ascendantConnectedBotItems[MAX_CLIENTS + 1];
static int ascendantConnectedBotClientNums[MAX_CLIENTS];
static int ascendantConnectedBotCount;

void AscendantBots_Cache( void );
static void AscendantBotManager_Menu( void );

static char ascendantBotModelValues[ASC_BOTS_MAX_MODELS][MAX_QPATH];
static char ascendantBotModelLabels[ASC_BOTS_MAX_MODELS][64];
static char ascendantBotModelIcons[ASC_BOTS_MAX_MODELS][MAX_QPATH];
static const char *ascendantBotModelItems[ASC_BOTS_MAX_MODELS + 1];
static qhandle_t ascendantBotModelShaders[ASC_BOTS_MAX_MODELS];
static int ascendantBotModelCount;
static const char *ascendantBotSelectedModelItems[2];
static unsigned int ascendantBotRandomState;
static int ascendantAutoFillModelPool[ASC_BOTS_SAFE_UNIQUE_MODELS];
static int ascendantAutoFillModelPoolCount;

static const char *ascendantBotDifficulties[] = {
	"EASY",
	"NORMAL",
	"HARD",
	"ELITE",
	NULL
};

static const char *ascendantBotDifficultyValues[] = {
	"easy",
	"normal",
	"hard",
	"elite"
};

static const char *ascendantBotTeams[] = {
	"FREE",
	"BLUE",
	"RED",
	"GREEN",
	NULL
};

static const char *ascendantBotTeamValues[] = {
	"free",
	"blue",
	"red",
	"green"
};

static const char *ascendantBotRoundTeams[] = {
	"BLUE",
	"RED",
	"GREEN",
	NULL
};

static const char *ascendantBotRoundTeamValues[] = {
	"blue",
	"red",
	"green"
};

static const char *ascendantBotBattleRoyaleTeams[] = {
	"FREE (LOCKED)",
	NULL
};

static const char *ascendantBotDuoTeams[] = {
	"AUTO", "TEAM A", "TEAM B", "TEAM C", "TEAM D", "TEAM E",
	"TEAM F", "TEAM G", "TEAM H", NULL
};

static const char *ascendantBotDuoTeamValues[] = {
	"auto", "team_a", "team_b", "team_c", "team_d", "team_e",
	"team_f", "team_g", "team_h"
};

static void AscendantBots_LocalizeLists(void) {
	int i;
	static const char *difficulty[4]={"EASY","NORMAL","HARD","ELITE"};
	static const char *teams[4]={"FREE","BLUE","RED","GREEN"};
	static char duoLabels[8][24];
	for(i=0;i<4;i++) {
		ascendantBotDifficulties[i]=UI_SettingsText(difficulty[i]);
		ascendantBotTeams[i]=UI_SettingsText(teams[i]);
	}
	for(i=0;i<3;i++) ascendantBotRoundTeams[i]=UI_SettingsText(teams[i+1]);
	ascendantBotBattleRoyaleTeams[0]=UI_SettingsText("FREE (LOCKED)");
	for(i=0;i<8;i++) {
		Com_sprintf(duoLabels[i],sizeof(duoLabels[i]),UI_SettingsText("TEAM %c"),'A'+i);
		ascendantBotDuoTeams[i+1]=duoLabels[i];
	}
}

/*
 * En una partida local, el cliente que muestra esta interfaz es tambien el
 * anfitrion. En un servidor remoto, la administracion usa la autenticacion
 * rcon estandar del motor. El servidor vuelve a validar la contrasena antes
 * de ejecutar cada orden.
 */
static qboolean AscendantBots_IsLocalHost( void ) {
	return trap_Cvar_VariableValue( "sv_running" ) != 0;
}

static qboolean AscendantBots_HasRemoteAdmin( void ) {
	char password[128];

	trap_Cvar_VariableStringBuffer(
		"rconPassword",
		password,
		sizeof( password )
	);

	return password[0] != '\0';
}

static qboolean AscendantBots_CanManage( void ) {
	return AscendantBots_IsLocalHost()
		|| AscendantBots_HasRemoteAdmin();
}

static void AscendantBots_ExecuteAdminCommand(
	const char *command
) {
	char buffer[MAX_STRING_CHARS];

	if ( !command || !command[0] ) {
		return;
	}

	if ( AscendantBots_IsLocalHost() ) {
		Com_sprintf(
			buffer,
			sizeof( buffer ),
			"%s\n",
			command
		);
	} else if ( AscendantBots_HasRemoteAdmin() ) {
		Com_sprintf(
			buffer,
			sizeof( buffer ),
			"rcon %s\n",
			command
		);
	} else {
		return;
	}

	trap_Cmd_ExecuteText( EXEC_APPEND, buffer );
}

static void AscendantBots_ModelName(
	int modelIndex,
	char *name,
	int nameSize
) {
	char *separator;

	if ( !name || nameSize <= 0 ) {
		return;
	}

	name[0] = '\0';
	if ( modelIndex < 0 || modelIndex >= ascendantBotModelCount ) {
		return;
	}

	Q_strncpyz(
		name,
		ascendantBotModelValues[modelIndex],
		nameSize
	);
	separator = strchr( name, '/' );
	if ( separator ) {
		*separator = '\0';
	}
}


static void AscendantBots_RememberLoadedModel( int modelIndex ) {
	char modelName[64];
	char rememberedName[64];
	int poolIndex;

	if ( modelIndex < 0 || modelIndex >= ascendantBotModelCount ) {
		return;
	}
	AscendantBots_ModelName( modelIndex, modelName, sizeof( modelName ) );
	for ( poolIndex = 0; poolIndex < ascendantAutoFillModelPoolCount; poolIndex++ ) {
		AscendantBots_ModelName(
			ascendantAutoFillModelPool[poolIndex],
			rememberedName,
			sizeof( rememberedName )
		);
		if ( !Q_stricmp( modelName, rememberedName ) ) {
			return;
		}
	}
	if ( ascendantAutoFillModelPoolCount >= ASC_BOTS_SAFE_UNIQUE_MODELS ) {
		return;
	}
	ascendantAutoFillModelPool[ascendantAutoFillModelPoolCount++] = modelIndex;
}

static const char *AscendantBots_TeamValue(int choice){int mode=UI_ModeContext(qtrue),teams=UI_PowerTeamContext(qtrue,64);return ASC_TeamToken(ASC_ModeTeamAt(mode,teams,choice));}
static const char *AscendantBots_TeamLabel(int choice){int mode=UI_ModeContext(qtrue),teams=UI_PowerTeamContext(qtrue,64);return UI_SettingsText(ASC_TeamLabel(ASC_ModeTeamAt(mode,teams,choice)));}

static qboolean AscendantBots_FileExists( const char *path ) {
	return path && path[0]
		&& trap_FS_FOpenFile( path, NULL, FS_READ ) > 0;
}

static qboolean AscendantBots_HasModelPart(
	const char *modelName,
	const char *partName
) {
	char path[MAX_QPATH * 2];

	Com_sprintf(
		path,
		sizeof( path ),
		"players/%s/tier1/%s.iqm",
		modelName,
		partName
	);
	if ( AscendantBots_FileExists( path ) ) {
		return qtrue;
	}

	Com_sprintf(
		path,
		sizeof( path ),
		"players/%s/tier1/%s.md3",
		modelName,
		partName
	);
	return AscendantBots_FileExists( path );
}

static qboolean AscendantBots_IsRuntimeModel(
	const char *modelName,
	const char *skinName
) {
	char path[MAX_QPATH * 2];
	qboolean skeletalBody;

	if ( !modelName || !modelName[0] || !skinName || !skinName[0] ) {
		return qfalse;
	}

	Com_sprintf(
		path,
		sizeof( path ),
		"players/%s/animation.cfg",
		modelName
	);
	if ( !AscendantBots_FileExists( path ) ) {
		Com_sprintf(
			path,
			sizeof( path ),
			"players/characters/%s/animation.cfg",
			modelName
		);
		if ( !AscendantBots_FileExists( path ) ) {
			return qfalse;
		}
	}

	Com_sprintf(
		path,
		sizeof( path ),
		"players/%s/tier1/icon.png",
		modelName
	);
	if ( !AscendantBots_FileExists( path ) ) {
		return qfalse;
	}

	Com_sprintf(
		path,
		sizeof( path ),
		"players/%s/tier1/body.zMesh",
		modelName
	);
	skeletalBody = AscendantBots_FileExists( path );
	Com_sprintf(path,sizeof(path),"players/%s/iqm_fullbody.cfg",modelName);
	if(AscendantBots_FileExists(path)) {
		Com_sprintf(path,sizeof(path),"players/%s/tier1/body.iqm",modelName);
		if(!AscendantBots_FileExists(path)) return qfalse;
		skeletalBody=qtrue;
	}
	if (
		!skeletalBody
		&& (
			!AscendantBots_HasModelPart( modelName, "lower" )
			|| !AscendantBots_HasModelPart( modelName, "upper" )
			|| !AscendantBots_HasModelPart( modelName, "head" )
		)
	) {
		return qfalse;
	}

	/* A combined skin is the normal ZEQ2 layout. */
	Com_sprintf(
		path,
		sizeof( path ),
		"players/%s/tier1/%s.skin",
		modelName,
		skinName
	);
	if ( AscendantBots_FileExists( path ) ) {
		return qtrue;
	}

	/* Preserve support for the split names expected by cg_tiers.c. */
	Com_sprintf(
		path,
		sizeof( path ),
		"players/%s/tier1/%slower_.skin",
		modelName,
		skinName
	);
	if ( !AscendantBots_FileExists( path ) ) {
		return qfalse;
	}
	Com_sprintf(
		path,
		sizeof( path ),
		"players/%s/tier1/%supper_.skin",
		modelName,
		skinName
	);
	if ( !AscendantBots_FileExists( path ) ) {
		return qfalse;
	}
	Com_sprintf(
		path,
		sizeof( path ),
		"players/%s/tier1/%shead_.skin",
		modelName,
		skinName
	);
	return AscendantBots_FileExists( path );
}

/*
 * Construye la lista desde los mismos iconos que utiliza PLAYER MODEL.
 * El valor real queda como "personaje/skin" y nunca se escribe a mano.
 */
static qhandle_t AB_RegisterPortrait(const char *icon){
 char clean[128],preview[192];COM_StripExtension(icon,clean,sizeof(clean));
 UI_PortraitPreviewPath(clean,preview,sizeof(preview));return trap_R_RegisterShaderNoMip(preview);
}
static void AscendantBots_BuildModelList( void ) {
	static char directoryList[ASC_BOTS_LIST_BUFFER];
	static char fileList[ASC_BOTS_LIST_BUFFER];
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
	int modelIndex;

	ascendantBotModelCount = 0;
	memset( ascendantBotModelItems, 0, sizeof( ascendantBotModelItems ) );
	memset( ascendantBotModelShaders, 0, sizeof( ascendantBotModelShaders ) );

	directoryCount = trap_FS_GetFileList(
		"players/",
		"/",
		directoryList,
		sizeof( directoryList )
	);

	directoryPointer = directoryList;

	for (
		directoryIndex = 0;
		directoryIndex < directoryCount
			&& ascendantBotModelCount < ASC_BOTS_MAX_MODELS;
		directoryIndex++, directoryPointer += directoryLength + 1
	) {
		directoryLength = strlen( directoryPointer );

		Q_strncpyz(
			directoryName,
			directoryPointer,
			sizeof( directoryName )
		);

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
			"png",
			fileList,
			sizeof( fileList )
		);

		filePointer = fileList;

		for (
			fileIndex = 0;
			fileIndex < fileCount
				&& ascendantBotModelCount < ASC_BOTS_MAX_MODELS;
			fileIndex++, filePointer += fileLength + 1
		) {
			fileLength = strlen( filePointer );
			COM_StripExtension(
				filePointer,
				skinName,
				sizeof( skinName )
			);

			if ( Q_stricmpn( skinName, "icon_", 5 ) ) {
				continue;
			}
			if (
				!AscendantBots_IsRuntimeModel(
					directoryName,
					skinName + 5
				)
			) {
				continue;
			}

			modelIndex = ascendantBotModelCount;

			Com_sprintf(
				ascendantBotModelValues[modelIndex],
				sizeof( ascendantBotModelValues[modelIndex] ),
				"%s/%s",
				directoryName,
				skinName + 5
			);

			Com_sprintf(
				ascendantBotModelLabels[modelIndex],
				sizeof( ascendantBotModelLabels[modelIndex] ),
				"%s / %s",
				directoryName,
				skinName + 5
			);
			Q_strupr( ascendantBotModelLabels[modelIndex] );

			Com_sprintf(
				ascendantBotModelIcons[modelIndex],
				sizeof( ascendantBotModelIcons[modelIndex] ),
				"players/%s/%s.png",
				directoryName,
				skinName
			);

			ascendantBotModelItems[modelIndex] =
				ascendantBotModelLabels[modelIndex];

			ascendantBotModelShaders[modelIndex] =
				AB_RegisterPortrait(ascendantBotModelIcons[modelIndex]);

			ascendantBotModelCount++;
		}
	}

	if ( ascendantBotModelCount <= 0 ) {
		Q_strncpyz(
			ascendantBotModelValues[0],
			"goku/default",
			sizeof( ascendantBotModelValues[0] )
		);
		Q_strncpyz(
			ascendantBotModelLabels[0],
			"GOKU / DEFAULT",
			sizeof( ascendantBotModelLabels[0] )
		);
		Q_strncpyz(
			ascendantBotModelIcons[0],
			"players/goku/icon_default.png",
			sizeof( ascendantBotModelIcons[0] )
		);
		ascendantBotModelItems[0] = ascendantBotModelLabels[0];
		ascendantBotModelShaders[0] =
			AB_RegisterPortrait(ascendantBotModelIcons[0]);
		ascendantBotModelCount = 1;
	}

	ascendantBotModelItems[ascendantBotModelCount] = NULL;
}

static void AscendantBots_SelectInitialModel( void ) {
	char currentModel[MAX_QPATH];
	char automaticName[64];
	int modelIndex;

	s_ascendantBots.selectedModel = 0;
	trap_Cvar_VariableStringBuffer(
		"ui_ascendantBotModel",
		currentModel,
		sizeof( currentModel )
	);

	/* La primera vez se propone el modelo actual del jugador. */
	if ( !currentModel[0] ) {
		trap_Cvar_VariableStringBuffer(
			"model",
			currentModel,
			sizeof( currentModel )
		);
	}

	for ( modelIndex = 0; modelIndex < ascendantBotModelCount; modelIndex++ ) {
		if ( !Q_stricmp( currentModel, ascendantBotModelValues[modelIndex] ) ) {
			s_ascendantBots.selectedModel = modelIndex;
			break;
		}
	}

	ascendantBotSelectedModelItems[0] =
		ascendantBotModelLabels[s_ascendantBots.selectedModel];
	ascendantBotSelectedModelItems[1] = NULL;
	s_ascendantBots.model.itemnames = ascendantBotSelectedModelItems;
	s_ascendantBots.model.curvalue = 0;

	trap_Cvar_Set(
		"ui_ascendantBotModel",
		ascendantBotModelValues[s_ascendantBots.selectedModel]
	);

	/* Cambiar de retrato propone automaticamente el nombre del modelo. */
	if ( s_ascendantBots.namedModel != s_ascendantBots.selectedModel ) {
		AscendantBots_ModelName(
			s_ascendantBots.selectedModel,
			automaticName,
			sizeof( automaticName )
		);
		Q_strncpyz(
			s_ascendantBots.name.field.buffer,
			automaticName,
			sizeof( s_ascendantBots.name.field.buffer )
		);
		s_ascendantBots.namedModel = s_ascendantBots.selectedModel;
	}
}

/*
 * Conserva nombres legibles y rutas de modelo, pero impide introducir
 * separadores capaces de ejecutar un segundo comando de consola.
 */
static void AscendantBots_SanitizeArgument(
	const char *input,
	char *output,
	int outputSize
) {
	int inputIndex;
	int outputIndex;
	char character;

	if ( !output || outputSize <= 0 ) {
		return;
	}

	outputIndex = 0;

	if ( input ) {
		for (
			inputIndex = 0;
			input[inputIndex]
				&& outputIndex < outputSize - 1;
			inputIndex++
		) {
			character = input[inputIndex];

			if (
				( character >= 'a' && character <= 'z' )
				|| ( character >= 'A' && character <= 'Z' )
				|| ( character >= '0' && character <= '9' )
				|| character == ' '
				|| character == '_'
				|| character == '-'
				|| character == '/'
			) {
				output[outputIndex++] = character;
			}
		}
	}

	while (
		outputIndex > 0
		&& output[outputIndex - 1] == ' '
	) {
		outputIndex--;
	}

	output[outputIndex] = '\0';
}


static unsigned int AscendantBots_Random( void ) {
	ascendantBotRandomState =
		ascendantBotRandomState * 1664525u + 1013904223u;
	return ascendantBotRandomState;
}


static void AscendantBots_ReseedRandom( void ) {
	qtime_t now;
	unsigned int realSeconds;

	realSeconds = (unsigned int)trap_RealTime( &now );
	ascendantBotRandomState ^=
		realSeconds
		^ (unsigned int)uis.realtime
		^ ( (unsigned int)now.tm_sec << 24 )
		^ ( (unsigned int)now.tm_min << 16 )
		^ ( (unsigned int)now.tm_hour << 8 )
		^ (unsigned int)now.tm_yday;
	if ( ascendantBotRandomState == 0 ) {
		ascendantBotRandomState = 0x9e3779b9u;
	}
	AscendantBots_Random();
}


static int AscendantBots_ServerPopulation(
	int *botCount,
	int teamPopulation[3],
	int *maxClients
) {
	char serverInfo[MAX_INFO_STRING];
	char playerInfo[MAX_INFO_STRING];
	const char *team;
	int clientNum;
	int connected;

	if ( botCount ) {
		*botCount = 0;
	}
	if ( teamPopulation ) {
		memset( teamPopulation, 0, sizeof( int ) * 3 );
	}

	trap_GetConfigString( CS_SERVERINFO, serverInfo, sizeof( serverInfo ) );
	if ( maxClients ) {
		*maxClients = atoi( Info_ValueForKey( serverInfo, "sv_maxclients" ) );
		if ( *maxClients < 1 || *maxClients > MAX_CLIENTS ) {
			*maxClients = MAX_CLIENTS;
		}
	}

	connected = 0;
	for ( clientNum = 0; clientNum < MAX_CLIENTS; clientNum++ ) {
		playerInfo[0] = '\0';
		if (
			!trap_GetConfigString(
				CS_PLAYERS + clientNum,
				playerInfo,
				sizeof( playerInfo )
			)
			|| !playerInfo[0]
		) {
			continue;
		}

		connected++;
		if (
			botCount
			&& atoi( Info_ValueForKey( playerInfo, "bot" ) )
		) {
			( *botCount )++;
		}

		if ( !teamPopulation ) {
			continue;
		}
		team = Info_ValueForKey( playerInfo, "ait" );
		if ( !team[0] ) {
			team = Info_ValueForKey( playerInfo, "ai_team" );
		}
		if ( !Q_stricmp( team, "blue" ) ) {
			teamPopulation[0]++;
		} else if ( !Q_stricmp( team, "red" ) ) {
			teamPopulation[1]++;
		} else if ( !Q_stricmp( team, "green" ) ) {
			teamPopulation[2]++;
		}
	}

	return connected;
}


static int AscendantBots_BuildRandomDeck(
	int *deck,
	int deckCapacity
) {
	int shuffled[ASC_BOTS_MAX_MODELS];
	int reusableModels[ASC_BOTS_SAFE_UNIQUE_MODELS];
	char loadedNames[MAX_CLIENTS + ASC_BOTS_SAFE_UNIQUE_MODELS][64];
	char occupiedNames[MAX_CLIENTS][64];
	char playerInfo[MAX_INFO_STRING];
	char fullPlayerModel[MAX_QPATH];
	char playerModel[MAX_QPATH];
	char candidateName[64];
	char *separator;
	int shuffledCount;
	int deckCount;
	int loadedCount;
	int occupiedCount;
	int reusableCount;
	int reusableIndex;
	int availableUnique;
	int clientNum;
	int modelIndex;
	int compareIndex;
	int swapIndex;
	int swap;
	qboolean knownCharacter;

	if ( !deck || deckCapacity <= 0 || ascendantBotModelCount <= 0 ) {
		return 0;
	}
	if ( deckCapacity > MAX_CLIENTS ) {
		deckCapacity = MAX_CLIENTS;
	}

	/*
	 * Keep a cast of at most sixteen different characters. Previously this
	 * safety limit was eight, which forced visible duplicates in a 16-player
	 * match even though sixteen distinct characters are supported.
	 */
	loadedCount = 0;
	occupiedCount = 0;
	reusableCount = 0;
	for (
		compareIndex = 0;
		compareIndex < ascendantAutoFillModelPoolCount;
		compareIndex++
	) {
		modelIndex = ascendantAutoFillModelPool[compareIndex];
		if ( modelIndex < 0 || modelIndex >= ascendantBotModelCount ) {
			continue;
		}
		reusableModels[reusableCount++] = modelIndex;
		AscendantBots_ModelName(
			modelIndex,
			loadedNames[loadedCount],
			sizeof( loadedNames[loadedCount] )
		);
		loadedCount++;
	}
	for ( clientNum = 0; clientNum < MAX_CLIENTS; clientNum++ ) {
		playerInfo[0] = '\0';
		if (
			!trap_GetConfigString(
				CS_PLAYERS + clientNum,
				playerInfo,
				sizeof( playerInfo )
			)
			|| !playerInfo[0]
		) {
			continue;
		}

		Q_strncpyz(
			fullPlayerModel,
			Info_ValueForKey( playerInfo, "model" ),
			sizeof( fullPlayerModel )
		);
		Q_strncpyz(
			playerModel,
			fullPlayerModel,
			sizeof( playerModel )
		);
		separator = strchr( playerModel, '/' );
		if ( separator ) {
			*separator = '\0';
		}
		if ( !playerModel[0] ) {
			continue;
		}
		knownCharacter = qfalse;
		for ( compareIndex = 0; compareIndex < occupiedCount; compareIndex++ ) {
			if ( !Q_stricmp( playerModel, occupiedNames[compareIndex] ) ) {
				knownCharacter = qtrue;
				break;
			}
		}
		if ( !knownCharacter && occupiedCount < MAX_CLIENTS ) {
			Q_strncpyz(
				occupiedNames[occupiedCount++],
				playerModel,
				sizeof( occupiedNames[0] )
			);
		}

		knownCharacter = qfalse;
		for ( compareIndex = 0; compareIndex < loadedCount; compareIndex++ ) {
			if ( !Q_stricmp( playerModel, loadedNames[compareIndex] ) ) {
				knownCharacter = qtrue;
				break;
			}
		}
		if ( knownCharacter ) {
			continue;
		}

		Q_strncpyz(
			loadedNames[loadedCount],
			playerModel,
			sizeof( loadedNames[loadedCount] )
		);
		loadedCount++;

		if ( reusableCount >= ASC_BOTS_SAFE_UNIQUE_MODELS ) {
			continue;
		}
		modelIndex = -1;
		for ( compareIndex = 0; compareIndex < ascendantBotModelCount; compareIndex++ ) {
			if (
				!Q_stricmp(
					fullPlayerModel,
					ascendantBotModelValues[compareIndex]
				)
			) {
				modelIndex = compareIndex;
				break;
			}
		}
		for (
			compareIndex = 0;
			modelIndex < 0 && compareIndex < ascendantBotModelCount;
			compareIndex++
		) {
			AscendantBots_ModelName(
				compareIndex,
				candidateName,
				sizeof( candidateName )
			);
			if ( !Q_stricmp( playerModel, candidateName ) ) {
				modelIndex = compareIndex;
				break;
			}
		}
		if ( modelIndex >= 0 ) {
			reusableModels[reusableCount++] = modelIndex;
			AscendantBots_RememberLoadedModel( modelIndex );
		}
	}

	shuffledCount = ascendantBotModelCount;
	for ( modelIndex = 0; modelIndex < shuffledCount; modelIndex++ ) {
		shuffled[modelIndex] = modelIndex;
	}
	for ( modelIndex = shuffledCount - 1; modelIndex > 0; modelIndex-- ) {
		swapIndex = (int)( AscendantBots_Random() % ( modelIndex + 1 ) );
		swap = shuffled[modelIndex];
		shuffled[modelIndex] = shuffled[swapIndex];
		shuffled[swapIndex] = swap;
	}

	availableUnique = ASC_BOTS_SAFE_UNIQUE_MODELS - loadedCount;
	if ( availableUnique < 0 ) {
		availableUnique = 0;
	}
	deckCount = 0;
	for (
		modelIndex = 0;
		modelIndex < shuffledCount
			&& deckCount < deckCapacity
			&& availableUnique > 0;
		modelIndex++
	) {
		AscendantBots_ModelName(
			shuffled[modelIndex],
			candidateName,
			sizeof( candidateName )
		);
		knownCharacter = qfalse;
		for ( compareIndex = 0; compareIndex < loadedCount; compareIndex++ ) {
			if ( !Q_stricmp( candidateName, loadedNames[compareIndex] ) ) {
				knownCharacter = qtrue;
				break;
			}
		}
		if ( knownCharacter ) {
			continue;
		}

		deck[deckCount] = shuffled[modelIndex];
		Q_strncpyz(
			loadedNames[loadedCount],
			candidateName,
			sizeof( loadedNames[loadedCount] )
		);
		loadedCount++;
		if ( reusableCount < ASC_BOTS_SAFE_UNIQUE_MODELS ) {
			reusableModels[reusableCount++] = shuffled[modelIndex];
		}
		AscendantBots_RememberLoadedModel( shuffled[modelIndex] );
		deckCount++;
		availableUnique--;
	}

	if ( reusableCount <= 0 && shuffledCount > 0 ) {
		reusableModels[reusableCount++] = shuffled[0];
		if ( deckCount < deckCapacity ) {
			deck[deckCount++] = shuffled[0];
		}
	}

	/* Reuse remembered characters without replacement and never clone a
	 * character that is already connected. */
	for ( reusableIndex = reusableCount - 1; reusableIndex > 0; reusableIndex-- ) {
		swapIndex = (int)( AscendantBots_Random() % ( reusableIndex + 1 ) );
		swap = reusableModels[reusableIndex];
		reusableModels[reusableIndex] = reusableModels[swapIndex];
		reusableModels[swapIndex] = swap;
	}
	for (
		reusableIndex = 0;
		reusableIndex < reusableCount && deckCount < deckCapacity;
		reusableIndex++
	) {
		AscendantBots_ModelName(
			reusableModels[reusableIndex],
			candidateName,
			sizeof( candidateName )
		);
		knownCharacter = qfalse;
		for ( compareIndex = 0; compareIndex < occupiedCount; compareIndex++ ) {
			if ( !Q_stricmp( candidateName, occupiedNames[compareIndex] ) ) {
				knownCharacter = qtrue;
				break;
			}
		}
		if ( knownCharacter ) {
			continue;
		}
		deck[deckCount++] = reusableModels[reusableIndex];
	}

	return deckCount;
}


static void AscendantBots_AutoFill( void ) {
	int deck[MAX_CLIENTS];
	int teamPopulation[3];
	int tiedTeams[3];
	char name[64];
	char command[MAX_STRING_CHARS];
	const char *teamValue;
	int difficultyIndex;
	int botCount;
	int connected;
	int maxClients;
	int freeSlots;
	int deckCount;
	int slot;
	int teamIndex;
	int team;
	int minimum;
	int tiedCount;
	int duoPopulation[8];
	char battleInfo[MAX_INFO_STRING];
	char playerInfo[MAX_INFO_STRING];
	const char *duoTeam;
	int clientNum;
	int candidate;

	if ( !AscendantBots_CanManage() ) {
		Q_strncpyz(
			s_ascendantBots.status,
			"ADMIN ACCESS REQUIRED",
			sizeof( s_ascendantBots.status )
		);
		return;
	}
	if ( s_ascendantBots.battleRoyaleMode ) {
		battleInfo[0] = '\0';
		trap_GetConfigString(
			CS_ASCENDANT_BATTLE_ROYALE,
			battleInfo,
			sizeof( battleInfo )
		);
		if ( atoi( Info_ValueForKey( battleInfo, "active" ) ) ) {
			Q_strncpyz(
				s_ascendantBots.status,
				"REFILL AVAILABLE BETWEEN ROUNDS / RELLENA ENTRE RONDAS",
				sizeof( s_ascendantBots.status )
			);
			return;
		}
	}

	connected = AscendantBots_ServerPopulation(
		&botCount,
		teamPopulation,
		&maxClients
	);
	/* Fill every slot. The server releases a bot automatically for a real player. */
	freeSlots = maxClients - connected;
	if ( freeSlots <= 0 ) {
		Q_strncpyz(
			s_ascendantBots.status,
			"SERVER FULL / SERVIDOR LLENO",
			sizeof( s_ascendantBots.status )
		);
		return;
	}

	difficultyIndex = s_ascendantBots.difficulty.curvalue;
	if ( difficultyIndex < 0 || difficultyIndex > 3 ) {
		difficultyIndex = 1;
	}

	AscendantBots_ReseedRandom();
	memset( duoPopulation, 0, sizeof( duoPopulation ) );
	if ( s_ascendantBots.battleRoyaleDuosMode ) {
		for ( clientNum = 0; clientNum < MAX_CLIENTS; clientNum++ ) {
			playerInfo[0] = '\0';
			if ( !trap_GetConfigString( CS_PLAYERS + clientNum, playerInfo, sizeof( playerInfo ) )
				|| !playerInfo[0] ) continue;
			duoTeam = Info_ValueForKey( playerInfo, "ait" );
			if ( !Q_stricmpn( duoTeam, "team_", 5 ) && duoTeam[5] >= 'a'
				&& duoTeam[5] <= 'h' && !duoTeam[6] ) duoPopulation[duoTeam[5] - 'a']++;
		}
	}
	deckCount = AscendantBots_BuildRandomDeck( deck, freeSlots );
	if ( deckCount <= 0 ) {
		Q_strncpyz(
			s_ascendantBots.status,
			"NO INSTALLED MODELS WERE FOUND",
			sizeof( s_ascendantBots.status )
		);
		return;
	}

	for ( slot = 0; slot < deckCount; slot++ ) {
		AscendantBots_ModelName(
			deck[slot],
			name,
			sizeof( name )
		);

		teamValue = "free";
		if ( s_ascendantBots.battleRoyaleDuosMode ) {
			minimum = 3;
			tiedCount = 0;
			for ( team = 0; team < 8; team++ ) {
				if ( duoPopulation[team] < minimum ) {
					minimum = duoPopulation[team];
					tiedCount = 0;
				}
				if ( duoPopulation[team] == minimum && minimum < 2 ) tiedTeams[tiedCount++ % 3] = team;
			}
			/* Pick among all minima without relying on the 3-team scratch array. */
			teamIndex = (int)( AscendantBots_Random() % 8 );
			for ( team = 0; team < 8; team++ ) {
				candidate = ( teamIndex + team ) % 8;
				if ( duoPopulation[candidate] == minimum ) { teamIndex = candidate; break; }
			}
			duoPopulation[teamIndex]++;
			teamValue = ascendantBotDuoTeamValues[teamIndex + 1];
		} else if (
			s_ascendantBots.roundsMode
			&& !s_ascendantBots.battleRoyaleMode
		) {
			minimum = teamPopulation[0];
			for ( team = 1; team < 3; team++ ) {
				if ( teamPopulation[team] < minimum ) {
					minimum = teamPopulation[team];
				}
			}
			tiedCount = 0;
			for ( team = 0; team < 3; team++ ) {
				if ( teamPopulation[team] == minimum ) {
					tiedTeams[tiedCount++] = team;
				}
			}
			teamIndex = tiedTeams[
				(int)( AscendantBots_Random() % tiedCount )
			];
			teamPopulation[teamIndex]++;
			teamValue = ascendantBotRoundTeamValues[teamIndex];
		}

		/* Shared lives has two teams; ToP balances its named teams on the server. */
		if(UI_ModeContext(qtrue)==3||UI_ModeContext(qtrue)==6)teamValue="auto";
		Com_sprintf(
			command,
			sizeof( command ),
			"addbot \"%s\" \"%s\" %s %s\nwait 55",
			name,
			ascendantBotModelValues[deck[slot]],
			ascendantBotDifficultyValues[difficultyIndex],
			teamValue
		);
		AscendantBots_ExecuteAdminCommand( command );
	}

	s_ascendantBots.addedCount += deckCount;
	s_ascendantBots.nextSafeAddTime =
		uis.realtime + deckCount * 900;
	Com_sprintf(
		s_ascendantBots.status,
		sizeof( s_ascendantBots.status ),
		UI_SettingsText("FILLING %d UNIQUE BOTS (~%d S) / RELLENANDO %d BOTS UNICOS"),
		deckCount,
		deckCount > 0 ? deckCount - 1 : 0,
		deckCount
	);
}

static void AscendantBots_Draw(void){AscendantBots_ModernDraw();}

static void AscendantBots_Event( void *ptr, int event ) {
	char name[64];
	char model[MAX_QPATH];
	char command[MAX_STRING_CHARS];
	int difficultyIndex;
	int modelIndex;
	int teamIndex;

	if ( event != QM_ACTIVATED ) {
		return;
	}

	switch ( ( (menucommon_s *)ptr )->id ) {
	case ID_ASC_BOT_MODEL:
		UI_AscendantBotModelMenu();
		break;

	case ID_ASC_BOT_ADD:
		if ( !AscendantBots_CanManage() ) {
			Q_strncpyz(
				s_ascendantBots.status,
				"ADMIN ACCESS REQUIRED",
				sizeof( s_ascendantBots.status )
			);
			return;
		}
		if ( uis.realtime < s_ascendantBots.nextSafeAddTime ) {
			Q_strncpyz(
				s_ascendantBots.status,
				"WAIT A MOMENT / ESPERA UN MOMENTO",
				sizeof( s_ascendantBots.status )
			);
			return;
		}

		difficultyIndex = s_ascendantBots.difficulty.curvalue;
		teamIndex = s_ascendantBots.team.curvalue;
		if ( difficultyIndex < 0 || difficultyIndex > 3 ) {
			difficultyIndex = 1;
		}

		AscendantBots_SanitizeArgument(
			s_ascendantBots.name.field.buffer,
			name,
			sizeof( name )
		);

		if (
			s_ascendantBots.selectedModel < 0
			|| s_ascendantBots.selectedModel >= ascendantBotModelCount
		) {
			s_ascendantBots.selectedModel = 0;
		}

		Q_strncpyz(
			model,
			ascendantBotModelValues[s_ascendantBots.selectedModel],
			sizeof( model )
		);

		if ( !name[0] || !model[0] ) {
			Q_strncpyz(
				s_ascendantBots.status,
				"NAME AND MODEL ARE REQUIRED",
				sizeof( s_ascendantBots.status )
			);
			return;
		}

		Com_sprintf(
			command,
			sizeof( command ),
			"addbot \"%s\" \"%s\" %s %s",
			name,
			model,
			ascendantBotDifficultyValues[difficultyIndex],
			AscendantBots_TeamValue( teamIndex )
		);
		s_ascendantBots.nextSafeAddTime = uis.realtime + 900;
		AscendantBots_RememberLoadedModel(
			s_ascendantBots.selectedModel
		);
		AscendantBots_ExecuteAdminCommand( command );
		s_ascendantBots.addedCount++;

		Com_sprintf(
			s_ascendantBots.status,
			sizeof( s_ascendantBots.status ),
			UI_SettingsText("ADDING %s - %s / %s"),
			name,
			ascendantBotDifficulties[difficultyIndex],
			AscendantBots_TeamLabel( teamIndex )
		);
		break;

	case ID_ASC_BOT_RANDOM:
		if ( ascendantBotModelCount <= 0 ) {
			Q_strncpyz(
				s_ascendantBots.status,
				"NO INSTALLED MODELS WERE FOUND",
				sizeof( s_ascendantBots.status )
			);
			return;
		}

		AscendantBots_ReseedRandom();
		modelIndex = (int)(
			AscendantBots_Random() % ascendantBotModelCount
		);
		s_ascendantBots.selectedModel = modelIndex;
		Q_strncpyz(
			model,
			ascendantBotModelValues[modelIndex],
			sizeof( model )
		);
		AscendantBots_ModelName( modelIndex, name, sizeof( name ) );

		trap_Cvar_Set( "ui_ascendantBotModel", model );
		Q_strncpyz(
			s_ascendantBots.name.field.buffer,
			name,
			sizeof( s_ascendantBots.name.field.buffer )
		);
		s_ascendantBots.namedModel = modelIndex;
		Com_sprintf(
			s_ascendantBots.status,
			sizeof( s_ascendantBots.status ),
			UI_SettingsText("RANDOM MODEL: %s (PRESS ADD BOT)"),
			name
		);
		break;

	case ID_ASC_BOT_FILL:
		if ( uis.realtime < s_ascendantBots.nextSafeAddTime ) {
			Q_strncpyz(
				s_ascendantBots.status,
				"WAIT A MOMENT / ESPERA UN MOMENTO",
				sizeof( s_ascendantBots.status )
			);
			return;
		}
		AscendantBots_AutoFill();
		break;

	case ID_ASC_BOT_MANAGE:
		if ( AscendantBots_CanManage() ) {
			AscendantBotManager_Menu();
		} else {
			Q_strncpyz(
				s_ascendantBots.status,
				"ADMIN ACCESS REQUIRED",
				sizeof( s_ascendantBots.status )
			);
		}
		break;

	case ID_ASC_BOT_BACK:
		UI_PopMenu();
		break;
	}
}

static void AscendantBots_MenuInit( void ) {
	int x;
	int y;

	memset( &s_ascendantBots, 0, sizeof( s_ascendantBots ) );
	s_ascendantBots.namedModel = -1;
	{
		char info[MAX_INFO_STRING];
		trap_GetConfigString( CS_SERVERINFO, info, sizeof( info ) );
		s_ascendantBots.roundsMode =
			atoi( Info_ValueForKey( info, "g_ascendantRounds" ) ) != 0;
		s_ascendantBots.battleRoyaleMode =
			atoi( Info_ValueForKey( info, "g_ascendantBattleRoyale" ) ) != 0;
		s_ascendantBots.battleRoyaleDuosMode =
			atoi( Info_ValueForKey( info, "g_ascendantBattleRoyaleDuos" ) ) != 0;
	}

	s_ascendantBots.menu.wrapAround = qtrue;
	s_ascendantBots.menu.fullscreen = qfalse;
	s_ascendantBots.menu.draw = AscendantBots_Draw;

	s_ascendantBots.frame.generic.type = MTYPE_BITMAP;
	s_ascendantBots.frame.generic.flags = QMF_INACTIVE;
	s_ascendantBots.frame.generic.name = ASC_BOTS_FRAME;
	s_ascendantBots.frame.generic.x = 110;
	s_ascendantBots.frame.generic.y = 70;
	s_ascendantBots.frame.width = 420;
	s_ascendantBots.frame.height = 350;

	s_ascendantBots.banner.generic.type = MTYPE_BTEXT;
	s_ascendantBots.banner.generic.flags = QMF_CENTER_JUSTIFY;
	s_ascendantBots.banner.generic.x = 320;
	s_ascendantBots.banner.generic.y = 95;
	s_ascendantBots.banner.string = "ASCENDANT BOTS";
	s_ascendantBots.banner.color = color_white;
	s_ascendantBots.banner.style = UI_CENTER | UI_DROPSHADOW;

	AscendantBots_BuildModelList();

	x = 320;
	y = 159;

	s_ascendantBots.name.generic.type = MTYPE_FIELD;
	s_ascendantBots.name.generic.name = "Name:";
	s_ascendantBots.name.generic.flags = QMF_PULSEIFFOCUS | QMF_SMALLFONT;
	s_ascendantBots.name.generic.x = x;
	s_ascendantBots.name.generic.y = y;
	s_ascendantBots.name.field.widthInChars = 20;
	s_ascendantBots.name.field.maxchars = 31;
	Q_strncpyz(
		s_ascendantBots.name.field.buffer,
		"AscendantBot",
		sizeof( s_ascendantBots.name.field.buffer )
	);

	y += 38;
	s_ascendantBots.model.generic.type = MTYPE_SPINCONTROL;
	s_ascendantBots.model.generic.name = "Model:";
	s_ascendantBots.model.generic.flags = QMF_PULSEIFFOCUS | QMF_SMALLFONT;
	s_ascendantBots.model.generic.id = ID_ASC_BOT_MODEL;
	s_ascendantBots.model.generic.callback = AscendantBots_Event;
	s_ascendantBots.model.generic.x = x;
	s_ascendantBots.model.generic.y = y;
	AscendantBots_SelectInitialModel();

	y += 38;
	s_ascendantBots.difficulty.generic.type = MTYPE_SPINCONTROL;
	s_ascendantBots.difficulty.generic.name = "Difficulty:";
	s_ascendantBots.difficulty.generic.flags = QMF_PULSEIFFOCUS | QMF_SMALLFONT;
	s_ascendantBots.difficulty.generic.x = x;
	s_ascendantBots.difficulty.generic.y = y;
	s_ascendantBots.difficulty.itemnames = ascendantBotDifficulties;
	s_ascendantBots.difficulty.curvalue = 1;

	y += 38;
	s_ascendantBots.team.generic.type = MTYPE_SPINCONTROL;
	s_ascendantBots.team.generic.name = "Team:";
	s_ascendantBots.team.generic.flags = QMF_PULSEIFFOCUS | QMF_SMALLFONT;
	s_ascendantBots.team.generic.x = x;
	s_ascendantBots.team.generic.y = y;
	{int mode=UI_ModeContext(qtrue),teams=UI_PowerTeamContext(qtrue,64),i,count=ASC_ModeTeamCount(mode,teams);for(i=0;i<count;i++)abModeTeams[i]=UI_SettingsText(ASC_TeamLabel(ASC_ModeTeamAt(mode,teams,i)));abModeTeams[count]=NULL;s_ascendantBots.team.itemnames=abModeTeams;if(count==1)s_ascendantBots.team.generic.flags|=QMF_GRAYED;}
	s_ascendantBots.team.curvalue = 0;

	s_ascendantBots.add.generic.type = MTYPE_PTEXT;
	s_ascendantBots.add.generic.flags = QMF_CENTER_JUSTIFY | QMF_PULSEIFFOCUS;
	s_ascendantBots.add.generic.id = ID_ASC_BOT_ADD;
	s_ascendantBots.add.generic.callback = AscendantBots_Event;
	s_ascendantBots.add.generic.x = 125;
	s_ascendantBots.add.generic.y = 442;
	s_ascendantBots.add.string = "ADD BOT";
	s_ascendantBots.add.color = color_white;
	s_ascendantBots.add.style = UI_CENTER | UI_SMALLFONT | UI_DROPSHADOW;
	if ( !AscendantBots_CanManage() ) {
		s_ascendantBots.add.generic.flags |= QMF_GRAYED;
	}

	s_ascendantBots.random.generic.type = MTYPE_PTEXT;
	s_ascendantBots.random.generic.flags = QMF_CENTER_JUSTIFY | QMF_PULSEIFFOCUS;
	s_ascendantBots.random.generic.id = ID_ASC_BOT_RANDOM;
	s_ascendantBots.random.generic.callback = AscendantBots_Event;
	s_ascendantBots.random.generic.x = 255;
	s_ascendantBots.random.generic.y = 442;
	s_ascendantBots.random.string = "RANDOM";
	s_ascendantBots.random.color = color_white;
	s_ascendantBots.random.style = UI_CENTER | UI_SMALLFONT | UI_DROPSHADOW;

	s_ascendantBots.fill.generic.type = MTYPE_PTEXT;
	s_ascendantBots.fill.generic.flags = QMF_CENTER_JUSTIFY | QMF_PULSEIFFOCUS;
	s_ascendantBots.fill.generic.id = ID_ASC_BOT_FILL;
	s_ascendantBots.fill.generic.callback = AscendantBots_Event;
	s_ascendantBots.fill.generic.x = 320;
	s_ascendantBots.fill.generic.y = 412;
	s_ascendantBots.fill.string = "AUTO FILL / RELLENAR";
	s_ascendantBots.fill.color = color_white;
	s_ascendantBots.fill.style = UI_CENTER | UI_SMALLFONT | UI_DROPSHADOW;
	if ( !AscendantBots_CanManage() ) {
		s_ascendantBots.fill.generic.flags |= QMF_GRAYED;
	}

	s_ascendantBots.manage.generic.type = MTYPE_PTEXT;
	s_ascendantBots.manage.generic.flags = QMF_CENTER_JUSTIFY | QMF_PULSEIFFOCUS;
	s_ascendantBots.manage.generic.id = ID_ASC_BOT_MANAGE;
	s_ascendantBots.manage.generic.callback = AscendantBots_Event;
	s_ascendantBots.manage.generic.x = 390;
	s_ascendantBots.manage.generic.y = 442;
	s_ascendantBots.manage.string = "MANAGE";
	s_ascendantBots.manage.color = color_white;
	s_ascendantBots.manage.style = UI_CENTER | UI_SMALLFONT | UI_DROPSHADOW;
	if ( !AscendantBots_CanManage() ) {
		s_ascendantBots.manage.generic.flags |= QMF_GRAYED;
		Q_strncpyz(
			s_ascendantBots.status,
			"USE /RCONPASSWORD <PASSWORD> FOR ADMIN ACCESS",
			sizeof( s_ascendantBots.status )
		);
	}

	s_ascendantBots.back.generic.type = MTYPE_PTEXT;
	s_ascendantBots.back.generic.flags = QMF_CENTER_JUSTIFY | QMF_PULSEIFFOCUS;
	s_ascendantBots.back.generic.id = ID_ASC_BOT_BACK;
	s_ascendantBots.back.generic.callback = AscendantBots_Event;
	s_ascendantBots.back.generic.x = 515;
	s_ascendantBots.back.generic.y = 442;
	s_ascendantBots.back.string = "BACK";
	s_ascendantBots.back.color = color_white;
	s_ascendantBots.back.style = UI_CENTER | UI_SMALLFONT | UI_DROPSHADOW;

	/* Display labels only; command values and user-entered names stay untouched. */
	{
		int i;
		menucommon_s *fields[]={&s_ascendantBots.name.generic,&s_ascendantBots.model.generic,&s_ascendantBots.difficulty.generic,&s_ascendantBots.team.generic};
		menutext_s *texts[]={&s_ascendantBots.banner,&s_ascendantBots.add,&s_ascendantBots.random,&s_ascendantBots.fill,&s_ascendantBots.manage,&s_ascendantBots.back};
		AscendantBots_LocalizeLists();
		for(i=0;i<4;i++) fields[i]->name=UI_SettingsText(fields[i]->name);
		for(i=0;i<6;i++) texts[i]->string=(char *)UI_SettingsText(texts[i]->string);
	}
	Menu_AddItem( &s_ascendantBots.menu, &s_ascendantBots.frame );
	Menu_AddItem( &s_ascendantBots.menu, &s_ascendantBots.banner );
	Menu_AddItem( &s_ascendantBots.menu, &s_ascendantBots.name );
	Menu_AddItem( &s_ascendantBots.menu, &s_ascendantBots.model );
	Menu_AddItem( &s_ascendantBots.menu, &s_ascendantBots.difficulty );
	Menu_AddItem( &s_ascendantBots.menu, &s_ascendantBots.team );
	Menu_AddItem( &s_ascendantBots.menu, &s_ascendantBots.add );
	Menu_AddItem( &s_ascendantBots.menu, &s_ascendantBots.random );
	Menu_AddItem( &s_ascendantBots.menu, &s_ascendantBots.fill );
	Menu_AddItem( &s_ascendantBots.menu, &s_ascendantBots.manage );
	Menu_AddItem( &s_ascendantBots.menu, &s_ascendantBots.back );
}

/*
 * Lee los clientes publicados por el servidor. La clave "bot" se agrega
 * solamente a los clientes artificiales, por lo que un humano nunca entra
 * accidentalmente en esta lista.
 */
static void AscendantBotManager_BuildList( void ) {
	char info[MAX_INFO_STRING];
	char name[64];
	char difficulty[32];
	int clientNum;
	int listIndex;

	ascendantConnectedBotCount = 0;
	memset(
		ascendantConnectedBotItems,
		0,
		sizeof( ascendantConnectedBotItems )
	);

	for (
		clientNum = 0;
		clientNum < MAX_CLIENTS
			&& ascendantConnectedBotCount < MAX_CLIENTS;
		clientNum++
	) {
		info[0] = '\0';
		if (
			!trap_GetConfigString(
				CS_PLAYERS + clientNum,
				info,
				sizeof( info )
			)
			|| !info[0]
			|| !atoi( Info_ValueForKey( info, "bot" ) )
		) {
			continue;
		}

		Q_strncpyz(
			name,
			Info_ValueForKey( info, "n" ),
			sizeof( name )
		);
		Q_strncpyz(
			difficulty,
			Info_ValueForKey( info, "skill" ),
			sizeof( difficulty )
		);
		Q_strupr( difficulty );

		listIndex = ascendantConnectedBotCount;
		Com_sprintf(
			ascendantConnectedBotLabels[listIndex],
			sizeof( ascendantConnectedBotLabels[listIndex] ),
			"%s  [%s]",
			name[0] ? name : "BOT",
			UI_SettingsText(difficulty[0] ? difficulty : "NORMAL")
		);
		ascendantConnectedBotClientNums[listIndex] = clientNum;
		ascendantConnectedBotItems[listIndex] =
			ascendantConnectedBotLabels[listIndex];
		ascendantConnectedBotCount++;
	}

	if ( ascendantConnectedBotCount <= 0 ) {
		Q_strncpyz(
			ascendantConnectedBotLabels[0],
			UI_SettingsText("NO BOTS CONNECTED"),
			sizeof( ascendantConnectedBotLabels[0] )
		);
		ascendantConnectedBotClientNums[0] = -1;
		ascendantConnectedBotItems[0] = ascendantConnectedBotLabels[0];
		ascendantConnectedBotItems[1] = NULL;
		return;
	}

	ascendantConnectedBotItems[ascendantConnectedBotCount] = NULL;
}

static void AscendantBotManager_Draw(void){AscendantBots_ModernManagerDraw();}

static void AscendantBotManager_Event( void *ptr, int event ) {
	int selected;
	int clientNum;
	char command[MAX_STRING_CHARS];

	if ( event != QM_ACTIVATED ) {
		return;
	}

	switch ( ( (menucommon_s *)ptr )->id ) {
	case ID_ASC_BOT_REMOVE:
		if ( !AscendantBots_CanManage() ) {
			Q_strncpyz(
				s_ascendantBotManager.status,
				"ADMIN ACCESS REQUIRED",
				sizeof( s_ascendantBotManager.status )
			);
			return;
		}

		if ( ascendantConnectedBotCount <= 0 ) {
			Q_strncpyz(
				s_ascendantBotManager.status,
				"THERE ARE NO BOTS TO REMOVE",
				sizeof( s_ascendantBotManager.status )
			);
			return;
		}

		selected = s_ascendantBotManager.bot.curvalue;
		if ( selected < 0 || selected >= ascendantConnectedBotCount ) {
			selected = 0;
		}
		clientNum = ascendantConnectedBotClientNums[selected];
		if ( clientNum < 0 ) {
			return;
		}

		Com_sprintf(
			command,
			sizeof( command ),
			"removebot %d",
			clientNum
		);
		AscendantBots_ExecuteAdminCommand( command );
		Com_sprintf(
			s_ascendantBotManager.status,
			sizeof( s_ascendantBotManager.status ),
			UI_SettingsText("REMOVING %s"),
			ascendantConnectedBotLabels[selected]
		);
		break;

	case ID_ASC_BOT_REMOVE_ALL:
		if ( !AscendantBots_CanManage() ) {
			Q_strncpyz(
				s_ascendantBotManager.status,
				"ADMIN ACCESS REQUIRED",
				sizeof( s_ascendantBotManager.status )
			);
			return;
		}
		AscendantBots_ExecuteAdminCommand( "removebot all" );
		Q_strncpyz(
			s_ascendantBotManager.status,
			"REMOVING ALL BOTS",
			sizeof( s_ascendantBotManager.status )
		);
		break;

	case ID_ASC_BOT_REFRESH:
		UI_PopMenu();
		AscendantBotManager_Menu();
		break;

	case ID_ASC_BOT_MANAGER_BACK:
		UI_PopMenu();
		break;
	}
}

static void AscendantBotManager_MenuInit( void ) {
	memset(
		&s_ascendantBotManager,
		0,
		sizeof( s_ascendantBotManager )
	);

	s_ascendantBotManager.menu.wrapAround = qtrue;
	s_ascendantBotManager.menu.fullscreen = qfalse;
	s_ascendantBotManager.menu.draw = AscendantBotManager_Draw;

	s_ascendantBotManager.frame.generic.type = MTYPE_BITMAP;
	s_ascendantBotManager.frame.generic.flags = QMF_INACTIVE;
	s_ascendantBotManager.frame.generic.name = ASC_BOTS_FRAME;
	s_ascendantBotManager.frame.generic.x = 110;
	s_ascendantBotManager.frame.generic.y = 70;
	s_ascendantBotManager.frame.width = 420;
	s_ascendantBotManager.frame.height = 350;

	s_ascendantBotManager.banner.generic.type = MTYPE_BTEXT;
	s_ascendantBotManager.banner.generic.flags = QMF_CENTER_JUSTIFY;
	s_ascendantBotManager.banner.generic.x = 320;
	s_ascendantBotManager.banner.generic.y = 105;
	s_ascendantBotManager.banner.string = (char *)UI_SettingsText("MANAGE BOTS");
	s_ascendantBotManager.banner.color = color_white;
	s_ascendantBotManager.banner.style = UI_CENTER | UI_DROPSHADOW;

	AscendantBotManager_BuildList();
	s_ascendantBotManager.bot.generic.type = MTYPE_SPINCONTROL;
	s_ascendantBotManager.bot.generic.name = "Bot:";
	s_ascendantBotManager.bot.generic.flags =
		QMF_PULSEIFFOCUS | QMF_SMALLFONT;
	s_ascendantBotManager.bot.generic.x = 320;
	s_ascendantBotManager.bot.generic.y = 185;
	s_ascendantBotManager.bot.itemnames = ascendantConnectedBotItems;
	s_ascendantBotManager.bot.curvalue = 0;

	s_ascendantBotManager.remove.generic.type = MTYPE_PTEXT;
	s_ascendantBotManager.remove.generic.flags =
		QMF_CENTER_JUSTIFY | QMF_PULSEIFFOCUS;
	s_ascendantBotManager.remove.generic.id = ID_ASC_BOT_REMOVE;
	s_ascendantBotManager.remove.generic.callback = AscendantBotManager_Event;
	s_ascendantBotManager.remove.generic.x = 320;
	s_ascendantBotManager.remove.generic.y = 245;
	s_ascendantBotManager.remove.string = (char *)UI_SettingsText("REMOVE SELECTED");
	s_ascendantBotManager.remove.color = color_white;
	s_ascendantBotManager.remove.style =
		UI_CENTER | UI_SMALLFONT | UI_DROPSHADOW;
	if ( !AscendantBots_CanManage() ) {
		s_ascendantBotManager.remove.generic.flags |= QMF_GRAYED;
	}

	s_ascendantBotManager.removeAll.generic.type = MTYPE_PTEXT;
	s_ascendantBotManager.removeAll.generic.flags =
		QMF_CENTER_JUSTIFY | QMF_PULSEIFFOCUS;
	s_ascendantBotManager.removeAll.generic.id = ID_ASC_BOT_REMOVE_ALL;
	s_ascendantBotManager.removeAll.generic.callback = AscendantBotManager_Event;
	s_ascendantBotManager.removeAll.generic.x = 320;
	s_ascendantBotManager.removeAll.generic.y = 280;
	s_ascendantBotManager.removeAll.string = (char *)UI_SettingsText("REMOVE ALL");
	s_ascendantBotManager.removeAll.color = color_white;
	s_ascendantBotManager.removeAll.style =
		UI_CENTER | UI_SMALLFONT | UI_DROPSHADOW;
	if ( !AscendantBots_CanManage() ) {
		s_ascendantBotManager.removeAll.generic.flags |= QMF_GRAYED;
		Q_strncpyz(
			s_ascendantBotManager.status,
			"USE /RCONPASSWORD <PASSWORD> FOR ADMIN ACCESS",
			sizeof( s_ascendantBotManager.status )
		);
	}

	s_ascendantBotManager.refresh.generic.type = MTYPE_PTEXT;
	s_ascendantBotManager.refresh.generic.flags =
		QMF_CENTER_JUSTIFY | QMF_PULSEIFFOCUS;
	s_ascendantBotManager.refresh.generic.id = ID_ASC_BOT_REFRESH;
	s_ascendantBotManager.refresh.generic.callback = AscendantBotManager_Event;
	s_ascendantBotManager.refresh.generic.x = 255;
	s_ascendantBotManager.refresh.generic.y = 325;
	s_ascendantBotManager.refresh.string = (char *)UI_SettingsText("REFRESH");
	s_ascendantBotManager.refresh.color = color_white;
	s_ascendantBotManager.refresh.style =
		UI_CENTER | UI_SMALLFONT | UI_DROPSHADOW;

	s_ascendantBotManager.back.generic.type = MTYPE_PTEXT;
	s_ascendantBotManager.back.generic.flags =
		QMF_CENTER_JUSTIFY | QMF_PULSEIFFOCUS;
	s_ascendantBotManager.back.generic.id = ID_ASC_BOT_MANAGER_BACK;
	s_ascendantBotManager.back.generic.callback = AscendantBotManager_Event;
	s_ascendantBotManager.back.generic.x = 385;
	s_ascendantBotManager.back.generic.y = 325;
	s_ascendantBotManager.back.string = (char *)UI_SettingsText("BACK");
	s_ascendantBotManager.back.color = color_white;
	s_ascendantBotManager.back.style =
		UI_CENTER | UI_SMALLFONT | UI_DROPSHADOW;

	Menu_AddItem(
		&s_ascendantBotManager.menu,
		&s_ascendantBotManager.frame
	);
	Menu_AddItem(
		&s_ascendantBotManager.menu,
		&s_ascendantBotManager.banner
	);
	Menu_AddItem(
		&s_ascendantBotManager.menu,
		&s_ascendantBotManager.bot
	);
	Menu_AddItem(
		&s_ascendantBotManager.menu,
		&s_ascendantBotManager.remove
	);
	Menu_AddItem(
		&s_ascendantBotManager.menu,
		&s_ascendantBotManager.removeAll
	);
	Menu_AddItem(
		&s_ascendantBotManager.menu,
		&s_ascendantBotManager.refresh
	);
	Menu_AddItem(
		&s_ascendantBotManager.menu,
		&s_ascendantBotManager.back
	);
}

static void AscendantBotManager_Menu( void ) {
	AscendantBots_Cache();
	AscendantBotManager_MenuInit();
	AscendantBots_ModernLayout(qtrue);
	UI_PushMenu( &s_ascendantBotManager.menu );
}

void AscendantBots_Cache( void ) {
	trap_R_RegisterShaderNoMip( ASC_BOTS_FRAME );
}

void UI_AscendantBotsMenu( void ) {
	AscendantBots_Cache();
	AscendantBots_MenuInit();
	AscendantBots_ModernLayout(qfalse);
	UI_PushMenu( &s_ascendantBots.menu );
}

#include "ui_bots_modern.inc"
