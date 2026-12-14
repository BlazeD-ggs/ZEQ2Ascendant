#include "g_local.h"
#include "../../Shared/asc_profile.h"
#include "zeq_ai_server.h"
#include "zeq_ai_team.h"
#include "zeq_ai_main.h"
#include "zeq_ai_dialogue.h"

static zeqAITeam_t zeqAITeamByClient[MAX_CLIENTS];
static qboolean zeqAITeamInitialized[MAX_CLIENTS];

static qboolean zeqAIRoundActive;
static int zeqAIRoundFinishTime;
static int zeqAIRoundStartGuardUntil;
static int zeqAIRoundCountdownUntil;
static int zeqAIRoundEndTime;
static int zeqAIRoundCountdownLastSecond;
static int zeqAIRoundNumber;
static int zeqAIRoundWins[4];
static int zeqAIRoundSharedLives[4];
static int zeqAIRoundPublishedSharedLives[4];
static int zeqAIRoundPublishedDuel = -1;
static int zeqAIRoundRespawnAt[MAX_CLIENTS];
static int zeqAIRoundMatchWinner;
static int zeqAIRoundLastWinner;
static qboolean zeqAIRoundParticipant[MAX_CLIENTS];
static qboolean zeqAIRoundEliminated[MAX_CLIENTS];
static int zeqAIRoundKills[MAX_CLIENTS];
static int zeqAIRoundDeaths[MAX_CLIENTS];
static int zeqAIRoundAssists[MAX_CLIENTS];
static int zeqAIRoundDamageSources[MAX_CLIENTS][4];
static qboolean zeqAIStruggleDeathHandled[MAX_CLIENTS];
static int zeqAIStruggleRespawnAt[MAX_CLIENTS];
static int zeqAIStruggleSpectateAt[MAX_CLIENTS];
static qboolean zeqAIStruggleSpectating[MAX_CLIENTS];
static int zeqAIStruggleDeathKiller[MAX_CLIENTS];
static int ascDeathDuration[MAX_CLIENTS][3];
static int ascDeathAnimation[MAX_CLIENTS];
static int ascDeathSafetyAt[MAX_CLIENTS];

/* Death entries are the first three rows in the shared animation format. */
static void ASC_LoadDeathDurations(int clientNum) {
	char info[MAX_INFO_STRING], model[MAX_QPATH], path[MAX_QPATH*2];
	char text[8192], *cursor, *before, *token, *slash;
	fileHandle_t file;
	int len,i,frames;
	float fps;
	for(i=0;i<3;i++) ascDeathDuration[clientNum][i]=1500;
	trap_GetUserinfo(clientNum,info,sizeof(info));
	Q_strncpyz(model,Info_ValueForKey(info,"model"),sizeof(model));
	slash=strchr(model,'/');if(slash) *slash=0;
	if(!model[0] || strstr(model,"..") || strchr(model,'\\')) return;
	Com_sprintf(path,sizeof(path),"players/%s/animation.cfg",model);
	len=trap_FS_FOpenFile(path,&file,FS_READ);
	if(len<=0) {
		if(file) trap_FS_FCloseFile(file);
		Com_sprintf(path,sizeof(path),"players/characters/%s/animation.cfg",model);
		len=trap_FS_FOpenFile(path,&file,FS_READ);
	}
	if(len<=0 || len>=sizeof(text)) {if(file) trap_FS_FCloseFile(file);return;}
	trap_FS_Read(text,len,file);trap_FS_FCloseFile(file);text[len]=0;cursor=text;
	while(1) {
		before=cursor;token=COM_Parse(&cursor);if(!token[0]) return;
		if(token[0]>='0' && token[0]<='9') {cursor=before;break;}
		if(!Q_stricmp(token,"headoffset")) {for(i=0;i<3;i++) COM_Parse(&cursor);}
		else if(!Q_stricmp(token,"sex") || !Q_stricmp(token,"footsteps")
			|| !Q_stricmp(token,"mesh_type")) COM_Parse(&cursor);
	}
	for(i=0;i<3;i++) {
		token=COM_Parse(&cursor);if(!token[0]) return;
		token=COM_Parse(&cursor);if(!token[0]) return;frames=abs(atoi(token));
		token=COM_Parse(&cursor);if(!token[0]) return;
		token=COM_Parse(&cursor);if(!token[0]) return;fps=atof(token);
		if(frames>0 && fps>0) ascDeathDuration[clientNum][i]=
			(int)Com_Clamp(200,10000,(frames+1)*1000.0f/fps+200);
	}
}

static qboolean ASC_DeathAnimationReady(gentity_t *entity,int clientNum) {
	int anim=entity->client->ps.legsAnim & ~ANIM_TOGGLEBIT;
	if(level.time>=ascDeathSafetyAt[clientNum]) return qtrue;
	if(anim<ANIM_DEATH_GROUND || anim>ANIM_DEATH_AIR_LAND) return qfalse;
	if(anim!=ascDeathAnimation[clientNum]) {
		ascDeathAnimation[clientNum]=anim;
		zeqAIStruggleSpectateAt[clientNum]=level.time+ascDeathDuration[clientNum][anim];
	}
	/* Air death loops during the fall; wait for the ground/landing stage. */
	if(anim==ANIM_DEATH_AIR) return qfalse;
	return level.time>=zeqAIStruggleSpectateAt[clientNum];
}
static void ZEQ_AI_RoundsPublishState( void );
static int zeqAIRoundMVPClient = -1;
static int zeqAIRoundMVPKills;
static int zeqAIMatchMVPClient = -1;
static int zeqAIMatchMVPKills;
static int zeqAIMatchMVPDeaths;
static int zeqAIMatchMVPAssists;
static int zeqAIRoundFinalKiller = -1;
/* Several eliminations can occur during the delay before FOLLOW. */
static int ascDeathTarget[MAX_CLIENTS],ascDeathSession[MAX_CLIENTS];
static int zeqAIRoundFinalVictim = -1;
static int zeqAIBattleWinnerClient = -1;
static int zeqAIBattleWinnerTeam = -1;
static char zeqAIBattlePublishedState[MAX_INFO_STRING];
static int zeqAIBattleLastSelected = -1;
static int zeqAIBattleRosterStableUntil;
static int zeqAIBattleInitialStartAt;
static qboolean zeqAIBattleImmediateRestart;
static qboolean zeqAIBattleSpawning;
static int zeqAIBattleSpawnCursor;
static int zeqAIDuoTeamChangeUntil[MAX_CLIENTS];
static int zeqAIPowerTeamCount;

#define ZEQ_AI_POWER_RING_VERTEX_COUNT 128
#define ZEQ_AI_POWER_RING_OUT_CONFIRM_MS 750
#define ZEQ_AI_POWER_RING_EDGE_MARGIN 128.0f
static vec3_t zeqAIPowerRingVertex[ZEQ_AI_POWER_RING_VERTEX_COUNT];
static qboolean zeqAIPowerRingReady;
static qboolean zeqAIPowerRingLoadAttempted;
static int zeqAIPowerRingOutSince[MAX_CLIENTS];


zeqAIRoundBreak_t ZEQ_AI_RoundsGetBreakType( void ) {
	if (
		( !g_ascendantRounds.integer
			&& !g_ascendantBattleRoyale.integer )
		|| !zeqAIRoundActive
		|| zeqAIRoundFinishTime <= level.time
	) {
		return ZEQ_AI_ROUND_BREAK_NONE;
	}

	if ( g_ascendantBattleRoyale.integer ) {
		return ZEQ_AI_ROUND_BREAK_MATCH;
	}

	if ( zeqAIRoundMatchWinner != ZEQ_AI_TEAM_FREE ) {
		return ZEQ_AI_ROUND_BREAK_MATCH;
	}

	return ZEQ_AI_ROUND_BREAK_ROUND;
}


int ZEQ_AI_RoundsGetBreakRemaining( void ) {
	if ( ZEQ_AI_RoundsGetBreakType() == ZEQ_AI_ROUND_BREAK_NONE ) {
		return 0;
	}

	return zeqAIRoundFinishTime - level.time;
}
static qboolean zeqAIRoundAutoSpectator[MAX_CLIENTS];
static int zeqAIRoundSpectatorDelayUntil[MAX_CLIENTS];
static int zeqAITeamInitialLobbyDeadline;
static int zeqAITeamInitialRosterStableUntil;
static int zeqAITeamInitialRosterCount;
static qboolean zeqAITeamInitialRoundStarted;
static team_t zeqAIRoundSavedSessionTeam[MAX_CLIENTS];
static qboolean zeqAIRoundSelectionPrepared[MAX_CLIENTS];
static qboolean zeqAIRoundWaitingForNext[MAX_CLIENTS];
#define ZEQ_AI_ROUND_IDENTITY_SIZE 96
static char zeqAIRoundSlotIdentity[MAX_CLIENTS][ZEQ_AI_ROUND_IDENTITY_SIZE];
static char zeqAIRoundSeenIdentity[MAX_CLIENTS][ZEQ_AI_ROUND_IDENTITY_SIZE];
static int zeqAIRoundSeenIdentityCount;
static qboolean zeqAIRoundTeamChoicePending[MAX_CLIENTS];
static int zeqAIRoundTeamChoiceDeadline[MAX_CLIENTS];
/*
 * A full server briefly disconnects a filler bot before accepting the real
 * player in exactly the same client slot. Preserve the competitive slot so
 * that this hand-off cannot invalidate or restart a live round.
 */
static qboolean zeqAIReplacementPending[MAX_CLIENTS];
static int zeqAIReplacementExpires[MAX_CLIENTS];
static int zeqAIReplacementProtectUntil[MAX_CLIENTS];
static zeqAITeam_t zeqAIReplacementTeam[MAX_CLIENTS];
static qboolean zeqAIReplacementParticipant[MAX_CLIENTS];
static qboolean zeqAIReplacementEliminated[MAX_CLIENTS];
static qboolean zeqAIReplacementAutoSpectator[MAX_CLIENTS];
static qboolean zeqAIReplacementWaiting[MAX_CLIENTS];
static int zeqAIReplacementKills[MAX_CLIENTS];
static int zeqAIReplacementDeaths[MAX_CLIENTS];
static int zeqAIReplacementAssists[MAX_CLIENTS];
static int zeqAIReplacementDamageSources[MAX_CLIENTS][4];
static char zeqAIReplacementIdentity[MAX_CLIENTS][ZEQ_AI_ROUND_IDENTITY_SIZE];
static qboolean zeqAIReplacementTeamChoicePending[MAX_CLIENTS];
static int zeqAIReplacementTeamChoiceDeadline[MAX_CLIENTS];
static int zeqAIRoundPublishedActive = -1;
static int zeqAIRoundPublishedNumber = -1;
static int zeqAIRoundPublishedWins[4] = { -1, -1, -1, -1 };
static int zeqAIRoundPublishedLimit = -1;
static int zeqAIRoundPublishedCountdownUntil = -1;
static int zeqAIRoundPublishedEndTime = -1;
static int zeqAIRoundPublishedFinishTime = -1;
static int zeqAIRoundPublishedWinner = -1;
static int zeqAIRoundPublishedMatchWinner = -1;
static int zeqAIRoundPublishedParticipants[4] = { -1, -1, -1, -1 };
static int zeqAIRoundPublishedEliminated[4] = { -1, -1, -1, -1 };
static int zeqAIRoundPublishedMVPClient = -2;
static int zeqAIRoundPublishedMVPKills = -1;
static int zeqAIRoundPublishedMatchMVPClient = -2;
static int zeqAIRoundPublishedMatchMVPKills = -1;
static int zeqAIRoundPublishedMatchMVPDeaths = -1;
static int zeqAIRoundPublishedMatchMVPAssists = -1;
static int zeqAIRoundPublishedFinalKiller = -2;
static int zeqAIRoundPublishedFinalVictim = -2;
static char zeqAIRoundPublishedStats[MAX_CLIENTS * 15 + 1];

#define ZEQ_AI_MAX_TACTICAL_SPAWNS 128
#define ZEQ_AI_ELIMINATION_VIEW_TIME 2500
#define ZEQ_AI_REPLACEMENT_LIFETIME 30000
#define ZEQ_AI_REPLACEMENT_FINISH_GUARD 10000


static qboolean ZEQ_AI_ReplacementValid( int clientNum ) {
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
		return qfalse;
	}
	if (
		!zeqAIReplacementPending[clientNum]
		|| level.time > zeqAIReplacementExpires[clientNum]
		|| !zeqAIRoundActive
		|| zeqAIRoundFinishTime > 0
		|| ( !g_ascendantRounds.integer
			&& !g_ascendantBattleRoyale.integer )
	) {
		zeqAIReplacementPending[clientNum] = qfalse;
		return qfalse;
	}
	return qtrue;
}


static qboolean ZEQ_AI_ReplacementProtectsRound( void ) {
	int clientNum;

	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		if (
			ZEQ_AI_ReplacementValid( clientNum )
			&& level.time < zeqAIReplacementProtectUntil[clientNum]
		) {
			return qtrue;
		}
	}
	return qfalse;
}

/*
 * Team Rounds reutiliza los puntos normales de cada mapa. Cada ronda
 * selecciona zonas alejadas para los equipos y puntos cercanos para sus
 * integrantes, sin exigir entidades nuevas en mapas antiguos.
 */
#define ZEQ_AI_TACTICAL_TEAM_LIMIT (ZEQ_AI_TEAM_DUO_H + 1)
static gentity_t *zeqAITacticalTeamAnchor[ZEQ_AI_TACTICAL_TEAM_LIMIT];
static gentity_t *zeqAITacticalUsedSpawn[ZEQ_AI_MAX_TACTICAL_SPAWNS];
static int zeqAITacticalUsedSpawnCount;
static qboolean zeqAITacticalSpawnPending[MAX_CLIENTS];
static qboolean zeqAITacticalReserved[MAX_CLIENTS];
static vec3_t zeqAITacticalReservedOrigin[MAX_CLIENTS];

static int ZEQ_AI_TeamClientIndex( const gentity_t *entity );
static void ZEQ_AI_BattleRoyaleUpdate( void );
static zeqAITeam_t ZEQ_AI_DuoAutoTeam( int clientNum );
static int ZEQ_AI_PowerTeamCount( void );
static qboolean ZEQ_AI_IsPowerTeam( zeqAITeam_t team );
static zeqAITeam_t ZEQ_AI_PowerAutoTeam( int clientNum );
#include "g_top_elimination.inc"

static qboolean ZEQ_AI_TacticalTeamValid(int team) {
	if(g_ascendantPowerTournament.integer)
		return ZEQ_AI_IsPowerTeam((zeqAITeam_t)team);
	return team>=ZEQ_AI_TEAM_RED && team<=ZEQ_AI_TEAM_GREEN;
}


static void ZEQ_AI_PowerRingLoadReferences( void ) {
	int i;
	int found;
	char targetname[32];
	gentity_t *marker;

	if ( zeqAIPowerRingReady || zeqAIPowerRingLoadAttempted ) return;
	zeqAIPowerRingLoadAttempted = qtrue;
	found = 0;
	for ( i = 0; i < ZEQ_AI_POWER_RING_VERTEX_COUNT; i++ ) {
		Com_sprintf( targetname, sizeof( targetname ), "top_ring_edge_%03d", i );
		marker = G_Find( NULL, FOFS( targetname ), targetname );
		if ( !marker ) {
			memset( zeqAIPowerRingOutSince, 0, sizeof( zeqAIPowerRingOutSince ) );
			return;
		}
		VectorCopy( marker->r.currentOrigin, zeqAIPowerRingVertex[i] );
		found++;
	}
	zeqAIPowerRingReady = ( found == ZEQ_AI_POWER_RING_VERTEX_COUNT );
}


/* Point-to-segment distance in the ring's horizontal plane. */
static float ZEQ_AI_PowerRingEdgeDistanceSquared( const vec3_t point,
	const vec3_t start, const vec3_t end ) {
	float dx, dy, lengthSquared, t, px, py;
	dx = end[0] - start[0];
	dy = end[1] - start[1];
	lengthSquared = dx * dx + dy * dy;
	if ( lengthSquared <= 0.0f ) {
		px = point[0] - start[0];
		py = point[1] - start[1];
		return px * px + py * py;
	}
	t = ( ( point[0] - start[0] ) * dx
		+ ( point[1] - start[1] ) * dy ) / lengthSquared;
	if ( t < 0.0f ) t = 0.0f;
	if ( t > 1.0f ) t = 1.0f;
	px = point[0] - ( start[0] + t * dx );
	py = point[1] - ( start[1] + t * dy );
	return px * px + py * py;
}


/*
 * Ring-out is horizontal and polygon-based. Merely falling below the ring
 * projection or touching its support structure is not an elimination.
 */
static qboolean ZEQ_AI_PowerRingOutside( const vec3_t point, float actorRadius ) {
	int i, j;
	qboolean inside;
	float edgeDistanceSquared, limit;
	inside = qfalse;
	limit = actorRadius + ZEQ_AI_POWER_RING_EDGE_MARGIN;
	for ( i = 0, j = ZEQ_AI_POWER_RING_VERTEX_COUNT - 1;
		i < ZEQ_AI_POWER_RING_VERTEX_COUNT; j = i++ ) {
		if ( ( ( zeqAIPowerRingVertex[i][1] > point[1] )
			!= ( zeqAIPowerRingVertex[j][1] > point[1] ) )
			&& point[0] < ( zeqAIPowerRingVertex[j][0]
				- zeqAIPowerRingVertex[i][0] )
				* ( point[1] - zeqAIPowerRingVertex[i][1] )
				/ ( zeqAIPowerRingVertex[j][1]
					- zeqAIPowerRingVertex[i][1] )
				+ zeqAIPowerRingVertex[i][0] ) {
			inside = !inside;
		}
	}
	if ( inside ) return qfalse;

	limit *= limit;
	for ( i = 0; i < ZEQ_AI_POWER_RING_VERTEX_COUNT; i++ ) {
		j = ( i + 1 ) % ZEQ_AI_POWER_RING_VERTEX_COUNT;
		edgeDistanceSquared = ZEQ_AI_PowerRingEdgeDistanceSquared(
			point, zeqAIPowerRingVertex[i], zeqAIPowerRingVertex[j] );
		if ( edgeDistanceSquared <= limit ) return qfalse;
	}
	return qtrue;
}


/* Use the real ring polygon for carrying unconscious opponents to an edge.
 * Return an inward stand point and an outward throw direction. */
qboolean ZEQ_AI_PowerRingAvailable(void) {
	ZEQ_AI_PowerRingLoadReferences();
	return zeqAIPowerRingReady;
}
qboolean ZEQ_AI_PowerRingSafePoint(const vec3_t point,float margin) {
	int i,j;
	ZEQ_AI_PowerRingLoadReferences();
	if(!zeqAIPowerRingReady) return qfalse;
	/* Negative radius cancels the elimination tolerance: require true interior. */
	if(ZEQ_AI_PowerRingOutside(point,-ZEQ_AI_POWER_RING_EDGE_MARGIN)) return qfalse;
	for(i=0;i<ZEQ_AI_POWER_RING_VERTEX_COUNT;i++) {
		j=(i+1)%ZEQ_AI_POWER_RING_VERTEX_COUNT;
		if(ZEQ_AI_PowerRingEdgeDistanceSquared(point,zeqAIPowerRingVertex[i],zeqAIPowerRingVertex[j])<margin*margin)
			return qfalse;
	}
	return qtrue;
}

qboolean ZEQ_AI_PowerRingThrowRoute(const vec3_t origin, vec3_t stand, vec3_t outward) {
	vec3_t center, point, normal;
	float best=1e30f, dx, dy, length, t, distance;
	int i, j;
	ZEQ_AI_PowerRingLoadReferences();
	if(!zeqAIPowerRingReady) return qfalse;
	VectorClear(center);
	for(i=0;i<ZEQ_AI_POWER_RING_VERTEX_COUNT;i++) VectorAdd(center,zeqAIPowerRingVertex[i],center);
	VectorScale(center,1.0f/ZEQ_AI_POWER_RING_VERTEX_COUNT,center);
	for(i=0;i<ZEQ_AI_POWER_RING_VERTEX_COUNT;i++) {
		j=(i+1)%ZEQ_AI_POWER_RING_VERTEX_COUNT;
		dx=zeqAIPowerRingVertex[j][0]-zeqAIPowerRingVertex[i][0];
		dy=zeqAIPowerRingVertex[j][1]-zeqAIPowerRingVertex[i][1];
		length=dx*dx+dy*dy;
		if(length<1) continue;
		t=Com_Clamp(0,1,((origin[0]-zeqAIPowerRingVertex[i][0])*dx+(origin[1]-zeqAIPowerRingVertex[i][1])*dy)/length);
		VectorSet(point,zeqAIPowerRingVertex[i][0]+t*dx,zeqAIPowerRingVertex[i][1]+t*dy,zeqAIPowerRingVertex[i][2]);
		distance=(point[0]-origin[0])*(point[0]-origin[0])+(point[1]-origin[1])*(point[1]-origin[1]);
		if(distance>=best) continue;
		VectorSet(normal,dy,-dx,0); VectorNormalize(normal);
		if(normal[0]*(point[0]-center[0])+normal[1]*(point[1]-center[1])<0) VectorScale(normal,-1,normal);
		VectorCopy(normal,outward);
		VectorMA(point,-256,normal,stand); stand[2]+=300;
		best=distance;
	}
	return best<1e29f;
}

static void ZEQ_AI_PowerRingOutUpdate( void ) {
	int clientNum;
	float radius;
	gentity_t *entity;
	playerState_t *ps;

	if ( !g_ascendantBattleRoyale.integer
		|| !g_ascendantPowerTournament.integer || !zeqAIRoundActive ) {
		memset( zeqAIPowerRingOutSince, 0, sizeof( zeqAIPowerRingOutSince ) );
		return;
	}
	ZEQ_AI_PowerRingLoadReferences();
	if ( !zeqAIPowerRingReady ) return; /* Missing markers fail safe. */

	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		entity = &g_entities[clientNum];
		if ( !zeqAIRoundParticipant[clientNum] || !entity->inuse
			|| !entity->client
			|| entity->client->pers.connected != CON_CONNECTED
			|| entity->client->sess.sessionTeam == TEAM_SPECTATOR ) {
			zeqAIPowerRingOutSince[clientNum] = 0;
			continue;
		}
		ps = &entity->client->ps;
		if ( ps->bitFlags & isDead ) {
			zeqAIPowerRingOutSince[clientNum] = 0;
			continue;
		}

		radius = 16.0f;
		if ( entity->r.maxs[0] > radius ) radius = entity->r.maxs[0];
		if ( -entity->r.mins[0] > radius ) radius = -entity->r.mins[0];
		if ( entity->r.maxs[1] > radius ) radius = entity->r.maxs[1];
		if ( -entity->r.mins[1] > radius ) radius = -entity->r.mins[1];
		if ( !ZEQ_AI_PowerRingOutside( ps->origin, radius ) ) {
			zeqAIPowerRingOutSince[clientNum] = 0;
			if(!BG_TournamentIsKnockedOut(ps) && ps->timers[tmKnockback]<=0
				&& level.time-ascTopLaunch[clientNum].time>1000) ZEQ_AI_PowerCancelLaunch(clientNum);
			continue;
		}
		if ( !zeqAIPowerRingOutSince[clientNum] ) {
			zeqAIPowerRingOutSince[clientNum] = level.time ? level.time : 1;
			continue;
		}
		if ( level.time - zeqAIPowerRingOutSince[clientNum]
			< ZEQ_AI_POWER_RING_OUT_CONFIRM_MS ) continue;

		/* Let the regular BR death path count and spectate the elimination. */
		ps->bitFlags |= isDead;
		ps->bitFlags &= ~( isUnconcious | isStruggling | isCrashed );
		ps->powerLevel[plHealth] = 0;
		ps->powerups[PW_STATE] = -2;
		ps->timers[tmFreeze] = 0;
		ps->timers[tmKnockback] = 0;
		ascTopConfirmedKiller[clientNum]=ASC_TopLaunchAttacker(clientNum)+1;
		ps->persistant[PERS_ATTACKER] = ascTopConfirmedKiller[clientNum]>0
			? ascTopConfirmedKiller[clientNum]-1 : ENTITYNUM_WORLD;
		ps->lockedTarget = 0;
		entity->client->lasthurt_client = ps->persistant[PERS_ATTACKER];
		ASC_TopAnnounceRingOut(clientNum,ascTopConfirmedKiller[clientNum]-1);
		ZEQ_AI_PowerCancelLaunch(clientNum);
		VectorClear( ps->velocity );
		BG_AddPredictableEventToPlayerstate( EV_DEATH, 0, ps );
		entity->eventTime = level.time;
		zeqAIPowerRingOutSince[clientNum] = 0;
	}
}


static void ZEQ_AI_RoundsClientIdentity(
	const gentity_t *entity,
	char *identity,
	int identitySize
) {
	char userinfo[MAX_INFO_STRING];
	char guid[64];
	char ip[64];
	char name[MAX_NETNAME];
	char *separator;
	int clientNum;

	if ( !identity || identitySize <= 0 ) {
		return;
	}
	identity[0] = '\0';
	clientNum = ZEQ_AI_TeamClientIndex( entity );
	if ( clientNum < 0 || ( entity->r.svFlags & SVF_BOT ) ) {
		return;
	}

	trap_GetUserinfo( clientNum, userinfo, sizeof( userinfo ) );
	Q_strncpyz( guid, Info_ValueForKey( userinfo, "cl_guid" ), sizeof( guid ) );
	if ( guid[0] ) {
		Com_sprintf( identity, identitySize, "guid:%s", guid );
		return;
	}

	/* Fallback for old clients without cl_guid. */
	Q_strncpyz( ip, Info_ValueForKey( userinfo, "ip" ), sizeof( ip ) );
	if ( ip[0] == '[' ) {
		separator = strchr( ip, ']' );
		if ( separator ) separator[1] = '\0';
	} else {
		separator = strchr( ip, ':' );
		if ( separator ) *separator = '\0';
	}
	Q_strncpyz( name, Info_ValueForKey( userinfo, "name" ), sizeof( name ) );
	Q_CleanStr( name );
	Com_sprintf( identity, identitySize, "client:%s|%s", ip, name );
}


static qboolean ZEQ_AI_RoundsIdentitySeen( const char *identity ) {
	int index;

	if ( !identity || !identity[0] ) {
		return qfalse;
	}
	for ( index = 0; index < zeqAIRoundSeenIdentityCount; index++ ) {
		if ( !Q_stricmp( zeqAIRoundSeenIdentity[index], identity ) ) {
			return qtrue;
		}
	}
	return qfalse;
}


static void ZEQ_AI_RoundsRememberIdentity( const char *identity ) {
	if (
		!identity
		|| !identity[0]
		|| ZEQ_AI_RoundsIdentitySeen( identity )
		|| zeqAIRoundSeenIdentityCount >= MAX_CLIENTS
	) {
		return;
	}
	Q_strncpyz(
		zeqAIRoundSeenIdentity[zeqAIRoundSeenIdentityCount++],
		identity,
		ZEQ_AI_ROUND_IDENTITY_SIZE
	);
}


static void ZEQ_AI_RoundsRebuildIdentityLedger( void ) {
	char identity[ZEQ_AI_ROUND_IDENTITY_SIZE];
	int clientNum;
	gentity_t *entity;

	memset( zeqAIRoundSeenIdentity, 0, sizeof( zeqAIRoundSeenIdentity ) );
	zeqAIRoundSeenIdentityCount = 0;
	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		if ( !zeqAIRoundParticipant[clientNum] ) {
			continue;
		}
		entity = &g_entities[clientNum];
		if (
			!entity->inuse
			|| !entity->client
			|| entity->client->pers.connected != CON_CONNECTED
		) {
			continue;
		}

		if ( !( entity->r.svFlags & SVF_BOT ) ) {
			ZEQ_AI_RoundsClientIdentity( entity, identity, sizeof( identity ) );
			Q_strncpyz(
				zeqAIRoundSlotIdentity[clientNum],
				identity,
				sizeof( zeqAIRoundSlotIdentity[clientNum] )
			);
		}
		ZEQ_AI_RoundsRememberIdentity( zeqAIRoundSlotIdentity[clientNum] );
	}
}


static qboolean ZEQ_AI_RoundsLateJoinOpen( void ) {
	int seconds;

	if (
		!g_ascendantRounds.integer
		|| !zeqAIRoundActive
		|| zeqAIRoundFinishTime > 0
	) {
		return qfalse;
	}
	seconds = g_ascendantTeamLateJoinTime.integer;
	if ( seconds < 0 ) seconds = 0;
	if ( seconds > 3600 ) seconds = 3600;
	return level.time <= zeqAIRoundCountdownUntil + seconds * 1000;
}


static qboolean ZEQ_AI_IsDuoTeam( zeqAITeam_t team ) {
	return team >= ZEQ_AI_DUO_TEAM_FIRST && team <= ZEQ_AI_DUO_TEAM_LAST;
}


static float ZEQ_AI_RoundsSpawnDistanceSquared(
	const gentity_t *first,
	const gentity_t *second
) {
	vec3_t difference;

	VectorSubtract( first->s.origin, second->s.origin, difference );
	return VectorLengthSquared( difference );
}


static qboolean ZEQ_AI_RoundsSpawnAlreadyUsed(
	const gentity_t *spot
) {
	int index;

	for ( index = 0; index < zeqAITacticalUsedSpawnCount; index++ ) {
		if ( zeqAITacticalUsedSpawn[index] == spot ) {
			return qtrue;
		}
	}

	return qfalse;
}


static void ZEQ_AI_RoundsPrepareTacticalSpawns( void ) {
	gentity_t *spots[ZEQ_AI_MAX_TACTICAL_SPAWNS];
	gentity_t *spot;
	qboolean represented[ZEQ_AI_TACTICAL_TEAM_LIMIT];
	qboolean anchorUsed[ZEQ_AI_MAX_TACTICAL_SPAWNS];
	float minimumDistance;
	float distance;
	float bestDistance;
	int spotCount;
	int clientNum;
	int team;
	int otherTeam;
	int spotIndex;
	int bestIndex;
	int firstIndex;
	qboolean hasAnchor;

	memset( represented, 0, sizeof( represented ) );
	memset( anchorUsed, 0, sizeof( anchorUsed ) );
	memset( zeqAITacticalTeamAnchor, 0, sizeof( zeqAITacticalTeamAnchor ) );
	memset( zeqAITacticalUsedSpawn, 0, sizeof( zeqAITacticalUsedSpawn ) );
	memset( zeqAITacticalSpawnPending, 0, sizeof( zeqAITacticalSpawnPending ) );
	memset(zeqAITacticalReserved,0,sizeof(zeqAITacticalReserved));
	zeqAITacticalUsedSpawnCount = 0;

	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		if ( !zeqAIRoundParticipant[clientNum] ) {
			continue;
		}

		team = (int)ZEQ_AI_TeamGet( &g_entities[clientNum] );
		if ( ZEQ_AI_TacticalTeamValid(team) ) {
			represented[team] = qtrue;
		}
	}

	spotCount = 0;
	spot = NULL;
	while (
		( spot = G_Find(
			spot,
			FOFS( classname ),
			"info_player_deathmatch"
		) ) != NULL
		&& spotCount < ZEQ_AI_MAX_TACTICAL_SPAWNS
	) {
		spots[spotCount++] = spot;
	}

	if ( spotCount <= 0 ) {
		return;
	}

	firstIndex = ( zeqAIRoundNumber * 17 + level.time / 1000 ) % spotCount;
	hasAnchor = qfalse;

	for ( team = ZEQ_AI_TEAM_RED; team < ZEQ_AI_TACTICAL_TEAM_LIMIT; team++ ) {
		if ( !represented[team] ) {
			continue;
		}

		bestIndex = -1;
		bestDistance = -1.0f;
		for ( spotIndex = 0; spotIndex < spotCount; spotIndex++ ) {
			if ( anchorUsed[spotIndex] ) {
				continue;
			}

			if ( !hasAnchor ) {
				if ( spotIndex == firstIndex ) {
					bestIndex = spotIndex;
					break;
				}
				continue;
			}

			minimumDistance = 999999999.0f;
			for (
				otherTeam = ZEQ_AI_TEAM_RED;
				otherTeam < ZEQ_AI_TACTICAL_TEAM_LIMIT;
				otherTeam++
			) {
				if ( !zeqAITacticalTeamAnchor[otherTeam] ) {
					continue;
				}

				distance = ZEQ_AI_RoundsSpawnDistanceSquared(
					spots[spotIndex],
					zeqAITacticalTeamAnchor[otherTeam]
				);
				if ( distance < minimumDistance ) {
					minimumDistance = distance;
				}
			}

			if ( bestIndex < 0 || minimumDistance > bestDistance ) {
				bestIndex = spotIndex;
				bestDistance = minimumDistance;
			}
		}

		if ( bestIndex >= 0 ) {
			anchorUsed[bestIndex] = qtrue;
			zeqAITacticalTeamAnchor[team] = spots[bestIndex];
			hasAnchor = qtrue;
		}
	}

	/* Remove old round positions before assigning the new formation. */
	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		if (
			zeqAIRoundParticipant[clientNum]
			&& g_entities[clientNum].inuse
			&& g_entities[clientNum].client
		) {
			trap_UnlinkEntity( &g_entities[clientNum] );
		}
	}
}


/* Legacy arenas often have fewer map entities than 50 participants. Build
 * compact hull-safe formations around separated team anchors instead of
 * exhausting entities and falling back to random enemy-side spawns. */
static qboolean ZEQ_AI_PowerFormation(int client,int team,vec3_t origin) {
	int radius,x,y,i,other;
	vec3_t start,end,candidate;
	vec3_t mins={-15,-15,MINS_Z},maxs={15,15,32};
	trace_t tr;
	float own;
	gentity_t *anchor=zeqAITacticalTeamAnchor[team];
	if(!g_ascendantPowerTournament.integer || !anchor)return qfalse;
	for(radius=0;radius<=4;radius++)for(y=-radius;y<=radius;y++)for(x=-radius;x<=radius;x++) {
		if(abs(x)!=radius && abs(y)!=radius)continue;
		VectorCopy(anchor->s.origin,start);start[0]+=x*96;start[1]+=y*96;
		VectorCopy(start,end);start[2]+=128;end[2]-=384;
		trap_Trace(&tr,start,mins,maxs,end,client,MASK_PLAYERSOLID);
		if(tr.startsolid || tr.allsolid || tr.fraction>=1 || tr.entityNum<MAX_CLIENTS
			|| tr.plane.normal[2]<.65f)continue;
		VectorCopy(tr.endpos,candidate);candidate[2]+=9;
		if(!ZEQ_AI_PowerRingSafePoint(candidate,64))continue;
		own=DistanceSquared(candidate,anchor->s.origin);
		for(other=ZEQ_AI_TEAM_RED;other<ZEQ_AI_TACTICAL_TEAM_LIMIT;other++)
			if(other!=team && zeqAITacticalTeamAnchor[other]
				&& DistanceSquared(candidate,zeqAITacticalTeamAnchor[other]->s.origin)<own+256*256)break;
		if(other<ZEQ_AI_TACTICAL_TEAM_LIMIT)continue;
		for(i=0;i<level.maxclients;i++)
			if(zeqAITacticalReserved[i] && DistanceSquared(candidate,zeqAITacticalReservedOrigin[i])<64*64)break;
		if(i<level.maxclients)continue;
		trap_Trace(&tr,candidate,mins,maxs,candidate,client,MASK_PLAYERSOLID);
		if(tr.startsolid || tr.allsolid)continue;
		VectorCopy(candidate,origin);VectorCopy(candidate,zeqAITacticalReservedOrigin[client]);
		zeqAITacticalReserved[client]=qtrue;return qtrue;
	}
	return qfalse;
}

gentity_t *ZEQ_AI_RoundsSelectSpawnPoint(
	gentity_t *entity,
	vec3_t origin,
	vec3_t angles
) {
	gentity_t *anchor;
	gentity_t *enemyAnchor;
	gentity_t *bestSpot;
	gentity_t *spot;
	vec3_t facing;
	float distance;
	float bestDistance;
	int clientNum;
	int team;
	int otherTeam;
	qboolean isBot;

	clientNum = ZEQ_AI_TeamClientIndex( entity );
	if ( clientNum < 0 || !zeqAITacticalSpawnPending[clientNum] ) {
		return NULL;
	}

	zeqAITacticalSpawnPending[clientNum] = qfalse;
	team = (int)ZEQ_AI_TeamGet( entity );
	if ( !ZEQ_AI_TacticalTeamValid(team) ) {
		return NULL;
	}

	anchor = zeqAITacticalTeamAnchor[team];
	if ( !anchor ) {
		return NULL;
	}

	if(ZEQ_AI_PowerFormation(clientNum,team,origin)) {
		VectorCopy(anchor->s.angles,angles);
		return anchor;
	}

	isBot = !!( entity->r.svFlags & SVF_BOT );
	bestSpot = NULL;
	bestDistance = 999999999.0f;
	spot = NULL;
	while (
		( spot = G_Find(
			spot,
			FOFS( classname ),
			"info_player_deathmatch"
		) ) != NULL
	) {
		if (
			ZEQ_AI_RoundsSpawnAlreadyUsed( spot )
			|| SpotWouldTelefrag( spot )
			|| ( ( spot->flags & FL_NO_BOTS ) && isBot )
			|| ( ( spot->flags & FL_NO_HUMANS ) && !isBot )
		) {
			continue;
		}

		distance = ZEQ_AI_RoundsSpawnDistanceSquared( spot, anchor );
		if ( distance < bestDistance ) {
			bestDistance = distance;
			bestSpot = spot;
		}
	}

	if ( !bestSpot ) {
		return NULL;
	}

	if ( zeqAITacticalUsedSpawnCount < ZEQ_AI_MAX_TACTICAL_SPAWNS ) {
		zeqAITacticalUsedSpawn[zeqAITacticalUsedSpawnCount++] = bestSpot;
	}

	VectorCopy( bestSpot->s.origin, origin );
	origin[2] += 9;
	VectorCopy( bestSpot->s.angles, angles );

	enemyAnchor = NULL;
	bestDistance = 999999999.0f;
	for (
		otherTeam = ZEQ_AI_TEAM_RED;
		otherTeam < ZEQ_AI_TACTICAL_TEAM_LIMIT;
		otherTeam++
	) {
		if ( otherTeam == team || !zeqAITacticalTeamAnchor[otherTeam] ) {
			continue;
		}

		distance = ZEQ_AI_RoundsSpawnDistanceSquared(
			bestSpot,
			zeqAITacticalTeamAnchor[otherTeam]
		);
		if ( distance < bestDistance ) {
			bestDistance = distance;
			enemyAnchor = zeqAITacticalTeamAnchor[otherTeam];
		}
	}

	if ( enemyAnchor ) {
		VectorSubtract( enemyAnchor->s.origin, bestSpot->s.origin, facing );
		vectoangles( facing, angles );
		angles[ROLL] = 0;
	}

	return bestSpot;
}


void ZEQ_AI_RoundsRecordDamageSource( int victimNum, int attackerNum ) {
	gentity_t *victim;
	gentity_t *attacker;
	int segment;
	int bit;
	/* Real contact must reach defensive AI even outside Team Rounds. */
	ZEQ_AI_NotifyDamageImpact(victimNum,attackerNum);

	if (
		victimNum < 0 || victimNum >= level.maxclients
		|| attackerNum < 0 || attackerNum >= level.maxclients
		|| attackerNum == victimNum
		|| !zeqAIRoundActive
		|| !zeqAIRoundParticipant[victimNum]
		|| zeqAIRoundEliminated[victimNum]
	) {
		return;
	}
	victim = &g_entities[victimNum];
	attacker = &g_entities[attackerNum];
	if (
		!victim->inuse || !victim->client
		|| !attacker->inuse
		|| !attacker->client
		|| attacker->client->pers.connected != CON_CONNECTED
		|| ZEQ_AI_AreAllies( victim, attacker )
	) {
		return;
	}

	segment = attackerNum / 16;
	bit = 1 << ( attackerNum % 16 );
	zeqAIRoundDamageSources[victimNum][segment] |= bit;
}


static qboolean ZEQ_AI_RoundsSelectedPlayer(
	const gentity_t *entity
) {
	int clientNum;
	zeqAITeam_t team;

	clientNum = ZEQ_AI_TeamClientIndex( entity );
	if (
		clientNum < 0
		|| !entity->inuse
		|| entity->client->pers.connected != CON_CONNECTED
	) {
		return qfalse;
	}

	team = ZEQ_AI_TeamGet( entity );
	if ( g_ascendantBattleRoyale.integer ) {
		if ( g_ascendantPowerTournament.integer ) {
			return ZEQ_AI_IsPowerTeam( team )
				&& ( entity->client->sess.sessionTeam != TEAM_SPECTATOR
					|| zeqAIRoundWaitingForNext[clientNum]
					|| zeqAIRoundAutoSpectator[clientNum] );
		}
		if ( g_ascendantBattleRoyaleDuos.integer ) {
			return
				ZEQ_AI_IsDuoTeam( team )
				&& (
					entity->client->sess.sessionTeam != TEAM_SPECTATOR
					|| zeqAIRoundWaitingForNext[clientNum]
					|| zeqAIRoundAutoSpectator[clientNum]
				);
		}
		return
			team == ZEQ_AI_TEAM_FREE
			&& (
				entity->client->sess.sessionTeam != TEAM_SPECTATOR
				|| zeqAIRoundWaitingForNext[clientNum]
				|| zeqAIRoundAutoSpectator[clientNum]
			);
	}
	return
		team >= ZEQ_AI_TEAM_RED
		&& team <= ZEQ_AI_TEAM_GREEN
		&& (
			entity->client->sess.sessionTeam != TEAM_SPECTATOR
			|| zeqAIRoundWaitingForNext[clientNum]
			|| zeqAIRoundAutoSpectator[clientNum]
		);
}


static void ZEQ_AI_RoundsMakeSpectator(
	gentity_t *entity,
	qboolean openTeamMenu
) {
	int clientNum;

	clientNum = ZEQ_AI_TeamClientIndex( entity );
	if ( clientNum < 0 ) {
		return;
	}

	entity->client->sess.sessionTeam = TEAM_SPECTATOR;
	entity->client->sess.spectatorState = SPECTATOR_FREE;
	entity->client->sess.spectatorClient = -1;
	entity->client->ps.persistant[PERS_TEAM] = TEAM_SPECTATOR;
	ClientSpawn( entity );

	trap_SendServerCommand(
		clientNum,
		g_ascendantBattleRoyale.integer
			? "cp \"JOIN BATTLE ROYALE / ENTRA A BATTLE ROYALE\""
			: "cp \"CHOOSE A TEAM / ELIGE UN EQUIPO\""
	);
	if ( openTeamMenu ) {
		trap_SendServerCommand( clientNum, "asc_teamselect" );
	}
}

void ZEQ_AI_RoundsSpectate( gentity_t *entity ) {
	int clientNum;
	char userinfo[MAX_INFO_STRING];

	clientNum = ZEQ_AI_TeamClientIndex( entity );
	if ( clientNum < 0 || !g_ascendantRounds.integer ) return;
	zeqAIRoundParticipant[clientNum] = qfalse;
	zeqAIRoundEliminated[clientNum] = qfalse;
	zeqAIRoundWaitingForNext[clientNum] = qfalse;
	zeqAIRoundAutoSpectator[clientNum] = qfalse;
	zeqAIRoundTeamChoicePending[clientNum] = qfalse;
	zeqAIRoundTeamChoiceDeadline[clientNum] = 0;
	zeqAIRoundRespawnAt[clientNum] = 0;
	zeqAIRoundSelectionPrepared[clientNum] = qtrue;
	zeqAITeamByClient[clientNum] = ZEQ_AI_TEAM_FREE;
	zeqAITeamInitialized[clientNum] = qtrue;
	trap_GetUserinfo( clientNum, userinfo, sizeof( userinfo ) );
	Info_SetValueForKey( userinfo, "ai_team", "free" );
	trap_SetUserinfo( clientNum, userinfo );
	ClientUserinfoChanged( clientNum );
	entity->client->sess.sessionTeam = TEAM_SPECTATOR;
	entity->client->sess.spectatorState = SPECTATOR_FREE;
	entity->client->sess.spectatorClient = -1;
	ClientSpawn( entity );
	ZEQ_AI_RoundsPublishState();
}


void ZEQ_AI_RoundsPrepareClient( gentity_t *entity ) {
	char userinfo[MAX_INFO_STRING];
	int clientNum;

	clientNum = ZEQ_AI_TeamClientIndex( entity );
	if (
		clientNum < 0
		|| ( !g_ascendantRounds.integer && !g_ascendantBattleRoyale.integer )
		|| zeqAIRoundSelectionPrepared[clientNum]
	) {
		return;
	}

	zeqAIRoundSelectionPrepared[clientNum] = qtrue;
	zeqAIRoundWaitingForNext[clientNum] = qfalse;
	if ( entity->r.svFlags & SVF_BOT ) {
		/* A refill bot that arrives during combat joins on the next round. */
		if ( zeqAIRoundActive && zeqAIRoundFinishTime <= 0 ) {
			zeqAIRoundWaitingForNext[clientNum] = qtrue;
			ZEQ_AI_RoundsMakeSpectator( entity, qfalse );
		}
		return;
	}

	/* Solo Battle Royale has no team decision: every fighter is FREE.  The
	 * previous path forced humans to spectator and opened a team menu while
	 * bots were already filling the initial roster. */
	if ( g_ascendantBattleRoyale.integer
		&& g_ascendantPowerTournament.integer ) {
		zeqAITeamByClient[clientNum] = ZEQ_AI_PowerAutoTeam( clientNum );
		zeqAITeamInitialized[clientNum] = qtrue;
		if ( zeqAITeamByClient[clientNum] == ZEQ_AI_TEAM_FREE ) {
			zeqAIRoundSelectionPrepared[clientNum] = qfalse;
			return;
		}
		trap_GetUserinfo( clientNum, userinfo, sizeof( userinfo ) );
		Info_SetValueForKey( userinfo, "ai_team", ZEQ_AI_TeamName( zeqAITeamByClient[clientNum] ) );
		trap_SetUserinfo( clientNum, userinfo );
		if ( zeqAIRoundActive && zeqAIRoundFinishTime <= 0
			&& level.time >= zeqAIRoundCountdownUntil ) {
			zeqAIRoundWaitingForNext[clientNum] = qtrue;
			ZEQ_AI_RoundsMakeSpectator( entity, qfalse );
		} else {
			if ( zeqAIRoundActive ) {
				zeqAIRoundParticipant[clientNum] = qtrue;
				zeqAIRoundEliminated[clientNum] = qfalse;
			}
			entity->client->sess.sessionTeam = TEAM_FREE;
			entity->client->sess.spectatorState = SPECTATOR_NOT;
			entity->client->sess.spectatorClient = -1;
		}
		return;
	}
	if ( g_ascendantBattleRoyale.integer
		&& !g_ascendantBattleRoyaleDuos.integer ) {
		zeqAITeamByClient[clientNum] = ZEQ_AI_TEAM_FREE;
		zeqAITeamInitialized[clientNum] = qtrue;
		zeqAIRoundSelectionPrepared[clientNum] = qtrue;
		trap_GetUserinfo( clientNum, userinfo, sizeof( userinfo ) );
		Info_SetValueForKey( userinfo, "ai_team", "free" );
		trap_SetUserinfo( clientNum, userinfo );

		if ( zeqAIRoundActive && zeqAIRoundFinishTime <= 0
			&& level.time >= zeqAIRoundCountdownUntil ) {
			zeqAIRoundWaitingForNext[clientNum] = qtrue;
			entity->client->sess.sessionTeam = TEAM_SPECTATOR;
			entity->client->sess.spectatorState = SPECTATOR_FREE;
			entity->client->sess.spectatorClient = -1;
		} else {
			zeqAIRoundWaitingForNext[clientNum] = qfalse;
			if ( zeqAIRoundActive ) {
				zeqAIRoundParticipant[clientNum] = qtrue;
				zeqAIRoundEliminated[clientNum] = qfalse;
			}
			entity->client->sess.sessionTeam = TEAM_FREE;
			entity->client->sess.spectatorState = SPECTATOR_NOT;
			entity->client->sess.spectatorClient = -1;
		}
		return;
	}
	zeqAITeamByClient[clientNum] = ZEQ_AI_TEAM_FREE;
	zeqAITeamInitialized[clientNum] = qtrue;
	entity->client->sess.sessionTeam = TEAM_SPECTATOR;
	entity->client->sess.spectatorState = SPECTATOR_FREE;
	entity->client->sess.spectatorClient = -1;

	trap_GetUserinfo( clientNum, userinfo, sizeof( userinfo ) );
	Info_SetValueForKey( userinfo, "ai_team", "free" );
	trap_SetUserinfo( clientNum, userinfo );

	trap_SendServerCommand( clientNum, "cp \"CHOOSE A TEAM\"" );
	trap_SendServerCommand( clientNum, "asc_teamselect" );
}


static qboolean ZEQ_AI_RoundsConnectedParticipant(
	const gentity_t *entity
) {
	int clientNum;

	clientNum = ZEQ_AI_TeamClientIndex( entity );
	if (
		clientNum < 0
		|| !zeqAIRoundParticipant[clientNum]
		|| entity->client->pers.connected != CON_CONNECTED
	) {
		return qfalse;
	}

	return qtrue;
}


static int ZEQ_AI_RoundsFindSpectatorTarget(
	gentity_t *spectator
) {
	int spectatorNum;
	int clientNum;
	int pass;
	gentity_t *candidate;

	spectatorNum = ZEQ_AI_TeamClientIndex( spectator );

	for ( pass = 0; pass < 2; pass++ ) {
		for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
			candidate = &g_entities[clientNum];

			if (
				clientNum == spectatorNum
				|| !ZEQ_AI_RoundsConnectedParticipant( candidate )
				|| zeqAIRoundEliminated[clientNum]
				|| ( candidate->client->ps.bitFlags & isDead )
				|| candidate->client->sess.sessionTeam == TEAM_SPECTATOR
			) {
				continue;
			}

			if (
				pass == 0
				&& !ZEQ_AI_AreAllies( spectator, candidate )
			) {
				continue;
			}

			return clientNum;
		}
	}

	return -1;
}


static void ZEQ_AI_RoundsRestoreParticipant(
	gentity_t *entity,
	qboolean spawnPlayer
) {
	int clientNum;

	clientNum = ZEQ_AI_TeamClientIndex( entity );
	if ( clientNum < 0 ) {
		return;
	}
	ZEQ_AI_PowerCancelLaunch(clientNum);ascTopConfirmedKiller[clientNum]=0;

	/*
	 * Team Rounds utiliza los equipos Ascendant, no los equipos nativos
	 * de Quake. Al volver de espectador hay que limpiar SIEMPRE todo el
	 * estado de seguimiento; depender solamente de autoSpectator dejaba
	 * algunos clientes jugando con PMF_FOLLOW todavía activo.
	 */
	entity->client->sess.sessionTeam = TEAM_FREE;
	entity->client->sess.spectatorState = SPECTATOR_NOT;
	entity->client->sess.spectatorClient = -1;
	entity->client->ps.persistant[PERS_TEAM] = TEAM_FREE;
	entity->client->ps.pm_flags &= ~PMF_FOLLOW;
	zeqAIRoundAutoSpectator[clientNum] = qfalse;
	zeqAIRoundSpectatorDelayUntil[clientNum] = 0;

	zeqAIRoundEliminated[clientNum] = qfalse;
	zeqAIRoundRespawnAt[clientNum] = 0;

	if ( spawnPlayer ) {
		zeqAITacticalSpawnPending[clientNum] = qtrue;
		respawn( entity );
	}
	entity->client->ps.persistant[PERS_ATTACKER] = ENTITYNUM_WORLD;
}


static void ZEQ_AI_RoundsEnterEliminatedSpectator(
	gentity_t *entity
) {
	int clientNum;
	int spectatorTarget;

	clientNum = ZEQ_AI_TeamClientIndex( entity );
	if (
		clientNum < 0
		|| zeqAIRoundAutoSpectator[clientNum]
		|| !entity->client
		|| entity->client->pers.connected != CON_CONNECTED
	) {
		return;
	}

	zeqAIRoundAutoSpectator[clientNum] = qtrue;
	zeqAIRoundSpectatorDelayUntil[clientNum] = 0;
	entity->client->sess.sessionTeam = TEAM_SPECTATOR;

	spectatorTarget = ascDeathTarget[clientNum];
	if(spectatorTarget<0 || spectatorTarget>=level.maxclients || spectatorTarget==clientNum
		|| !g_entities[spectatorTarget].inuse || !g_entities[spectatorTarget].client
		|| !ZEQ_AI_RoundsConnectedParticipant(&g_entities[spectatorTarget])
		|| zeqAIRoundEliminated[spectatorTarget]
		|| level.clients[spectatorTarget].pers.enterTime!=ascDeathSession[clientNum]
		|| level.clients[spectatorTarget].sess.sessionTeam==TEAM_SPECTATOR
		|| (level.clients[spectatorTarget].ps.bitFlags & (isDead|isUnconcious)))
		spectatorTarget = ZEQ_AI_RoundsFindSpectatorTarget( entity );
	if ( spectatorTarget >= 0 ) {
		entity->client->sess.spectatorState = SPECTATOR_FOLLOW;
		entity->client->sess.spectatorClient = spectatorTarget;
	} else {
		entity->client->sess.spectatorState = SPECTATOR_FREE;
		entity->client->sess.spectatorClient = -1;
	}

	ClientSpawn( entity );
	if(spectatorTarget>=0 && !(entity->r.svFlags & SVF_BOT))
		AscendantSetSpectatorCameraMode(entity,ASCENDANT_SPEC_CAMERA_NORMAL);
	trap_SendServerCommand(
		clientNum,
		g_ascendantBattleRoyale.integer
			? "cp \"ELIMINATED - SPECTATING / ELIMINADO - ESPECTADOR\""
			: zeqAIRoundRespawnAt[clientNum] > level.time
			? "cp \"RESPAWNING SOON / REAPARECERAS PRONTO\""
			: "cp \"WAITING FOR NEXT ROUND / ESPERANDO LA SIGUIENTE RONDA\""
	);
}


static void ZEQ_AI_RoundsPublishState( void ) {
	char stats[MAX_CLIENTS * 15 + 1];
	char statEntry[16];
	char respawns[MAX_CLIENTS * 8 + 1];
	char respawnEntry[9];
	int active;
	int roundLimit;
	int participants[4];
	int eliminated[4];
	int clientNum;
	int segment;
	int bit;
	int kills;
	int deaths;
	int assists;
	int ping;
	int statsClientLimit;
	qboolean rosterChanged;
	static char publishedRespawns[MAX_CLIENTS * 8 + 1];
	static int publishedPing[MAX_CLIENTS];
	static int nextPingSampleTime;
	qboolean samplePing;

	/* A ticket belongs to the player who spent it, not to the team pool. */
	respawns[0] = '\0';
	for ( clientNum = 0; clientNum < MAX_CLIENTS; clientNum++ ) {
		Com_sprintf( respawnEntry, sizeof( respawnEntry ), "%08x",
			g_ascendantRounds.integer && g_ascendantTeamDuel.integer
				? zeqAIRoundRespawnAt[clientNum] : 0 );
		Q_strcat( respawns, sizeof( respawns ), respawnEntry );
	}
	if ( !g_ascendantTournament.integer
		&& Q_stricmp( respawns, publishedRespawns ) ) {
		trap_SetConfigstring( CS_ASCENDANT_DUEL_RESPAWN, respawns );
		Q_strncpyz( publishedRespawns, respawns,
			sizeof( publishedRespawns ) );
	}

	/*
	 * Publicar K/D/A independientemente del antiguo comando "scores".
	 * Cada cliente ocupa exactamente quince digitos hexadecimales:
	 * KKKKDDDDAAAAPPP. PPP is authoritative ping (fff means BOT). The block
	 * still fits in a configstring with 64 clients and fixes scoreboards that
	 * stayed at zero while waiting for the legacy score response.
	 * con 64 clientes y evita que TAB dependa de una solicitud puntual.
	 */
	/* Ping used to be sampled every server frame. Since it naturally varies,
	 * that retransmitted the entire stats configstring continuously and could
	 * build a reliable-command backlog even on a listen server. */
	samplePing = level.time >= nextPingSampleTime;
	if ( samplePing ) {
		nextPingSampleTime = level.time + 1000;
	}
	statsClientLimit = level.maxclients;
	if ( statsClientLimit < 0 ) statsClientLimit = 0;
	if ( statsClientLimit > MAX_CLIENTS ) statsClientLimit = MAX_CLIENTS;

	stats[0] = '\0';
	for ( clientNum = 0; clientNum < statsClientLimit; clientNum++ ) {
		if (
			!g_ascendantRounds.integer
			&& !g_ascendantBattleRoyale.integer
			&& g_gametype.integer == GT_STRUGGLE
			&& clientNum < level.maxclients
		) {
			kills = level.clients[clientNum].sess.ascendantStruggleKills;
			deaths = level.clients[clientNum].sess.ascendantStruggleDeaths;
			assists = level.clients[clientNum].sess.ascendantStruggleAssists;
		} else {
			kills = zeqAIRoundKills[clientNum];
			deaths = zeqAIRoundDeaths[clientNum];
			assists = zeqAIRoundAssists[clientNum];
		}

		if ( level.clients[clientNum].pers.connected == CON_DISCONNECTED ) {
			publishedPing[clientNum] = 0;
		} else {
			if ( g_entities[clientNum].r.svFlags & SVF_BOT ) {
				/* 0xfff is a wire-format sentinel meaning BOT, not 4095 ms. */
				publishedPing[clientNum] = 0xfff;
			} else if ( samplePing ) {
				publishedPing[clientNum] = level.clients[clientNum].ps.ping;
				if ( publishedPing[clientNum] < 0 ) publishedPing[clientNum] = 0;
				if ( publishedPing[clientNum] > 0xffe ) publishedPing[clientNum] = 0xffe;
			}
		}
		ping = publishedPing[clientNum];
		Com_sprintf(
			statEntry,
			sizeof( statEntry ),
			"%04x%04x%04x%03x",
			kills & 0xffff,
			deaths & 0xffff,
			assists & 0xffff,
			ping & 0xfff
		);
		Q_strcat( stats, sizeof( stats ), statEntry );
	}

	if ( Q_stricmp( stats, zeqAIRoundPublishedStats ) ) {
		trap_SetConfigstring( CS_ASCENDANT_STATS, stats );
		Q_strncpyz(
			zeqAIRoundPublishedStats,
			stats,
			sizeof( zeqAIRoundPublishedStats )
		);
	}

	memset( participants, 0, sizeof( participants ) );
	memset( eliminated, 0, sizeof( eliminated ) );
	for ( clientNum = 0; clientNum < MAX_CLIENTS; clientNum++ ) {
		segment = clientNum / 16;
		bit = 1 << ( clientNum % 16 );
		if ( zeqAIRoundParticipant[clientNum] ) {
			participants[segment] |= bit;
		}
		if ( zeqAIRoundEliminated[clientNum] ) {
			eliminated[segment] |= bit;
		}
	}

	rosterChanged = qfalse;
	for ( segment = 0; segment < 4; segment++ ) {
		if (
			zeqAIRoundPublishedParticipants[segment] != participants[segment]
			|| zeqAIRoundPublishedEliminated[segment] != eliminated[segment]
		) {
			rosterChanged = qtrue;
		}
	}

	active = g_ascendantRounds.integer ? 1 : 0;
	roundLimit = g_ascendantRoundLimit.integer;
	if ( roundLimit < 1 ) {
		roundLimit = 1;
	} else if ( roundLimit > 99 ) {
		roundLimit = 99;
	}
	if (
		zeqAIRoundPublishedActive == active
		&& zeqAIRoundPublishedDuel == ( g_ascendantTeamDuel.integer ? 1 : 0 )
		&& zeqAIRoundPublishedSharedLives[ZEQ_AI_TEAM_RED]
			== zeqAIRoundSharedLives[ZEQ_AI_TEAM_RED]
		&& zeqAIRoundPublishedSharedLives[ZEQ_AI_TEAM_BLUE]
			== zeqAIRoundSharedLives[ZEQ_AI_TEAM_BLUE]
		&& zeqAIRoundPublishedSharedLives[ZEQ_AI_TEAM_GREEN]
			== zeqAIRoundSharedLives[ZEQ_AI_TEAM_GREEN]
		&& zeqAIRoundPublishedNumber == zeqAIRoundNumber
		&& zeqAIRoundPublishedWins[ZEQ_AI_TEAM_RED]
			== zeqAIRoundWins[ZEQ_AI_TEAM_RED]
		&& zeqAIRoundPublishedWins[ZEQ_AI_TEAM_BLUE]
			== zeqAIRoundWins[ZEQ_AI_TEAM_BLUE]
		&& zeqAIRoundPublishedWins[ZEQ_AI_TEAM_GREEN]
			== zeqAIRoundWins[ZEQ_AI_TEAM_GREEN]
		&& zeqAIRoundPublishedLimit == roundLimit
		&& zeqAIRoundPublishedCountdownUntil
			== zeqAIRoundCountdownUntil
		&& zeqAIRoundPublishedEndTime == zeqAIRoundEndTime
		&& zeqAIRoundPublishedFinishTime == zeqAIRoundFinishTime
		&& zeqAIRoundPublishedWinner == zeqAIRoundLastWinner
		&& zeqAIRoundPublishedMatchWinner
			== zeqAIRoundMatchWinner
		&& zeqAIRoundPublishedMVPClient == zeqAIRoundMVPClient
		&& zeqAIRoundPublishedMVPKills == zeqAIRoundMVPKills
		&& zeqAIRoundPublishedMatchMVPClient == zeqAIMatchMVPClient
		&& zeqAIRoundPublishedMatchMVPKills == zeqAIMatchMVPKills
		&& zeqAIRoundPublishedMatchMVPDeaths == zeqAIMatchMVPDeaths
		&& zeqAIRoundPublishedMatchMVPAssists == zeqAIMatchMVPAssists
		&& zeqAIRoundPublishedFinalKiller == zeqAIRoundFinalKiller
		&& zeqAIRoundPublishedFinalVictim == zeqAIRoundFinalVictim
		&& !rosterChanged
	) {
		return;
	}

	trap_SetConfigstring(
		CS_ASCENDANT_ROUNDS,
		va(
			"\\active\\%d\\round\\%d\\red\\%d\\blue\\%d\\green\\%d\\limit\\%d\\start\\%d\\end\\%d\\break\\%d\\winner\\%d\\match\\%d\\mvp\\%d\\mvpk\\%d\\mmvp\\%d\\mmk\\%d\\mmd\\%d\\mma\\%d\\fk\\%d\\fv\\%d\\p0\\%d\\p1\\%d\\p2\\%d\\p3\\%d\\e0\\%d\\e1\\%d\\e2\\%d\\e3\\%d\\duel\\%d\\lr\\%d\\lb\\%d\\lg\\%d",
			active,
			zeqAIRoundNumber,
			zeqAIRoundWins[ZEQ_AI_TEAM_RED],
			zeqAIRoundWins[ZEQ_AI_TEAM_BLUE],
			zeqAIRoundWins[ZEQ_AI_TEAM_GREEN],
			roundLimit,
			zeqAIRoundCountdownUntil,
			zeqAIRoundEndTime,
			zeqAIRoundFinishTime,
			zeqAIRoundLastWinner,
			zeqAIRoundMatchWinner,
			zeqAIRoundMVPClient,
			zeqAIRoundMVPKills,
			zeqAIMatchMVPClient,
			zeqAIMatchMVPKills,
			zeqAIMatchMVPDeaths,
			zeqAIMatchMVPAssists,
			zeqAIRoundFinalKiller,
			zeqAIRoundFinalVictim,
			participants[0], participants[1],
			participants[2], participants[3],
			eliminated[0], eliminated[1],
			eliminated[2], eliminated[3],
			g_ascendantTeamDuel.integer ? 1 : 0,
			zeqAIRoundSharedLives[ZEQ_AI_TEAM_RED],
			zeqAIRoundSharedLives[ZEQ_AI_TEAM_BLUE],
			zeqAIRoundSharedLives[ZEQ_AI_TEAM_GREEN]
		)
	);

	zeqAIRoundPublishedActive = active;
	zeqAIRoundPublishedDuel = g_ascendantTeamDuel.integer ? 1 : 0;
	zeqAIRoundPublishedSharedLives[ZEQ_AI_TEAM_RED] =
		zeqAIRoundSharedLives[ZEQ_AI_TEAM_RED];
	zeqAIRoundPublishedSharedLives[ZEQ_AI_TEAM_BLUE] =
		zeqAIRoundSharedLives[ZEQ_AI_TEAM_BLUE];
	zeqAIRoundPublishedSharedLives[ZEQ_AI_TEAM_GREEN] =
		zeqAIRoundSharedLives[ZEQ_AI_TEAM_GREEN];
	zeqAIRoundPublishedNumber = zeqAIRoundNumber;
	zeqAIRoundPublishedWins[ZEQ_AI_TEAM_RED] =
		zeqAIRoundWins[ZEQ_AI_TEAM_RED];
	zeqAIRoundPublishedWins[ZEQ_AI_TEAM_BLUE] =
		zeqAIRoundWins[ZEQ_AI_TEAM_BLUE];
	zeqAIRoundPublishedWins[ZEQ_AI_TEAM_GREEN] =
		zeqAIRoundWins[ZEQ_AI_TEAM_GREEN];
	zeqAIRoundPublishedLimit = roundLimit;
	zeqAIRoundPublishedCountdownUntil = zeqAIRoundCountdownUntil;
	zeqAIRoundPublishedEndTime = zeqAIRoundEndTime;
	zeqAIRoundPublishedFinishTime = zeqAIRoundFinishTime;
	zeqAIRoundPublishedWinner = zeqAIRoundLastWinner;
	zeqAIRoundPublishedMatchWinner = zeqAIRoundMatchWinner;
	zeqAIRoundPublishedMVPClient = zeqAIRoundMVPClient;
	zeqAIRoundPublishedMVPKills = zeqAIRoundMVPKills;
	zeqAIRoundPublishedMatchMVPClient = zeqAIMatchMVPClient;
	zeqAIRoundPublishedMatchMVPKills = zeqAIMatchMVPKills;
	zeqAIRoundPublishedMatchMVPDeaths = zeqAIMatchMVPDeaths;
	zeqAIRoundPublishedMatchMVPAssists = zeqAIMatchMVPAssists;
	zeqAIRoundPublishedFinalKiller = zeqAIRoundFinalKiller;
	zeqAIRoundPublishedFinalVictim = zeqAIRoundFinalVictim;
	for ( segment = 0; segment < 4; segment++ ) {
		zeqAIRoundPublishedParticipants[segment] = participants[segment];
		zeqAIRoundPublishedEliminated[segment] = eliminated[segment];
	}
}


static qboolean ZEQ_AI_RoundsEligible(
	const gentity_t *entity
) {
	if (
		!entity
		|| !entity->inuse
		|| !entity->client
		|| entity->client->pers.connected != CON_CONNECTED
		|| entity->client->sess.sessionTeam == TEAM_SPECTATOR
	) {
		return qfalse;
	}

	if ( g_ascendantBattleRoyale.integer ) {
		if ( g_ascendantPowerTournament.integer ) {
			return ZEQ_AI_IsPowerTeam( ZEQ_AI_TeamGet( entity ) );
		}
		return g_ascendantBattleRoyaleDuos.integer
			? ZEQ_AI_IsDuoTeam( ZEQ_AI_TeamGet( entity ) )
			: ZEQ_AI_TeamGet( entity ) == ZEQ_AI_TEAM_FREE;
	}

	return ZEQ_AI_TeamGet( entity ) != ZEQ_AI_TEAM_FREE;
}


static qboolean ZEQ_AI_RoundsAlive(
	const gentity_t *entity
) {
	return
		ZEQ_AI_RoundsEligible( entity )
		&& !( entity->client->ps.bitFlags & isDead );
}


static void ZEQ_AI_RoundsAnnounce(
	const char *message
) {
	trap_SendServerCommand(
		-1,
		va( "print \"%s\\n\"", message )
	);

	trap_SendServerCommand(
		-1,
		va( "cp \"%s\"", message )
	);
}


/*
 * Mientras comienza una ronda, todos los participantes permanecen
 * inmóviles. Se comprueba por cliente para no afectar espectadores,
 * jugadores que esperan la siguiente ronda ni el modo Struggle.
 */
qboolean ZEQ_AI_RoundsInputLocked(
	const gentity_t *entity
) {
	int clientNum;

	clientNum = ZEQ_AI_TeamClientIndex( entity );
	if (
		clientNum < 0
		|| ( !g_ascendantRounds.integer && !g_ascendantBattleRoyale.integer )
		|| !zeqAIRoundActive
		|| !zeqAIRoundParticipant[clientNum]
		|| zeqAIRoundEliminated[clientNum]
	) {
		return qfalse;
	}

	/*
	 * Inmovilizar también a los supervivientes mientras se muestra
	 * el resultado. Así nadie puede seguir atacando, volando o
	 * transformándose entre una ronda y la siguiente.
	 */
	return (
		zeqAIRoundTeamChoicePending[clientNum]
		|| level.time < zeqAIRoundCountdownUntil
		|| (
			zeqAIRoundFinishTime > 0
			&& level.time < zeqAIRoundFinishTime
		)
	);
}


#include "g_brstorm.inc"

void ZEQ_AI_RoundsReset( void ) {
	int clientNum;
	gentity_t *entity;

	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		entity = &g_entities[clientNum];
		if (
			zeqAIRoundAutoSpectator[clientNum]
			&& entity->client
			&& entity->client->pers.connected == CON_CONNECTED
		) {
			ZEQ_AI_RoundsRestoreParticipant( entity, qtrue );
		}
	}

	BR_ClearStorm();
	zeqAIRoundActive = qfalse;
	zeqAIRoundFinishTime = 0;
	zeqAIRoundStartGuardUntil = 0;
	zeqAIRoundCountdownUntil = 0;
	zeqAIRoundEndTime = 0;
	zeqAIRoundCountdownLastSecond = -1;
	zeqAIRoundNumber = 1;
	zeqAIRoundMatchWinner = ZEQ_AI_TEAM_FREE;
	zeqAIPowerRingReady = qfalse;
	zeqAIPowerRingLoadAttempted = qfalse;
	memset( zeqAIPowerRingVertex, 0, sizeof( zeqAIPowerRingVertex ) );
	memset( zeqAIPowerRingOutSince, 0, sizeof( zeqAIPowerRingOutSince ) );
	memset(ascTopLaunch,0,sizeof(ascTopLaunch));
	memset(ascTopConfirmedKiller,0,sizeof(ascTopConfirmedKiller));
	zeqAIRoundLastWinner = ZEQ_AI_TEAM_FREE;
	zeqAIRoundMVPClient = -1;
	zeqAIRoundMVPKills = 0;
	zeqAIMatchMVPClient = -1;
	zeqAIMatchMVPKills = 0;
	zeqAIMatchMVPDeaths = 0;
	zeqAIMatchMVPAssists = 0;
	zeqAIRoundFinalKiller = -1;
	zeqAIRoundFinalVictim = -1;
	zeqAIBattleWinnerClient = -1;
	zeqAIBattleWinnerTeam = -1;
	zeqAIPowerTeamCount = 0;
	zeqAIBattlePublishedState[0] = '\0';
	zeqAIBattleLastSelected = -1;
	zeqAIBattleRosterStableUntil = 0;
	zeqAITeamInitialLobbyDeadline = 0;
	zeqAITeamInitialRosterStableUntil = 0;
	zeqAITeamInitialRosterCount = 0;
	zeqAITeamInitialRoundStarted = qfalse;
	zeqAIBattleInitialStartAt = 0;
	zeqAIBattleImmediateRestart = qfalse;
	zeqAIBattleSpawning = qfalse;
	zeqAIBattleSpawnCursor = 0;
	memset( zeqAIDuoTeamChangeUntil, 0, sizeof( zeqAIDuoTeamChangeUntil ) );
	memset( zeqAITacticalTeamAnchor, 0, sizeof( zeqAITacticalTeamAnchor ) );
	memset( zeqAITacticalUsedSpawn, 0, sizeof( zeqAITacticalUsedSpawn ) );
	memset( zeqAITacticalSpawnPending, 0, sizeof( zeqAITacticalSpawnPending ) );
	zeqAITacticalUsedSpawnCount = 0;
	memset( zeqAIRoundWins, 0, sizeof( zeqAIRoundWins ) );
	memset( zeqAIRoundSharedLives, 0, sizeof( zeqAIRoundSharedLives ) );
	memset( zeqAIRoundPublishedSharedLives, 0, sizeof( zeqAIRoundPublishedSharedLives ) );
	memset( zeqAIRoundRespawnAt, 0, sizeof( zeqAIRoundRespawnAt ) );
	memset( zeqAIRoundKills, 0, sizeof( zeqAIRoundKills ) );
	memset( zeqAIRoundDeaths, 0, sizeof( zeqAIRoundDeaths ) );
	memset( zeqAIRoundAssists, 0, sizeof( zeqAIRoundAssists ) );
	memset(
		zeqAIRoundDamageSources,
		0,
		sizeof( zeqAIRoundDamageSources )
	);
	memset( zeqAIRoundParticipant, 0, sizeof( zeqAIRoundParticipant ) );
	memset( zeqAIRoundEliminated, 0, sizeof( zeqAIRoundEliminated ) );
	memset( zeqAIRoundAutoSpectator, 0, sizeof( zeqAIRoundAutoSpectator ) );
	memset(
		zeqAIRoundSpectatorDelayUntil,
		0,
		sizeof( zeqAIRoundSpectatorDelayUntil )
	);
	memset( zeqAIRoundWaitingForNext, 0, sizeof( zeqAIRoundWaitingForNext ) );
	memset( zeqAIRoundSelectionPrepared, 0, sizeof( zeqAIRoundSelectionPrepared ) );
	memset( zeqAIRoundSlotIdentity, 0, sizeof( zeqAIRoundSlotIdentity ) );
	memset( zeqAIRoundSeenIdentity, 0, sizeof( zeqAIRoundSeenIdentity ) );
	zeqAIRoundSeenIdentityCount = 0;
	memset( zeqAIRoundTeamChoicePending, 0, sizeof( zeqAIRoundTeamChoicePending ) );
	memset( zeqAIRoundTeamChoiceDeadline, 0, sizeof( zeqAIRoundTeamChoiceDeadline ) );
	memset( zeqAIReplacementPending, 0, sizeof( zeqAIReplacementPending ) );
	memset( zeqAIReplacementExpires, 0, sizeof( zeqAIReplacementExpires ) );
	memset(
		zeqAIReplacementProtectUntil,
		0,
		sizeof( zeqAIReplacementProtectUntil )
	);
	memset(
		zeqAIReplacementDamageSources,
		0,
		sizeof( zeqAIReplacementDamageSources )
	);
	memset( zeqAIReplacementIdentity, 0, sizeof( zeqAIReplacementIdentity ) );
	memset(
		zeqAIReplacementTeamChoicePending,
		0,
		sizeof( zeqAIReplacementTeamChoicePending )
	);
	memset(
		zeqAIReplacementTeamChoiceDeadline,
		0,
		sizeof( zeqAIReplacementTeamChoiceDeadline )
	);
	ZEQ_AI_RoundsPublishState();
	trap_SetConfigstring( CS_ASCENDANT_BATTLE_ROYALE, "" );
}


qboolean ZEQ_AI_RoundsHoldRespawn( void ) {
	return
		( g_ascendantRounds.integer || g_ascendantBattleRoyale.integer )
		&& zeqAIRoundActive;
}


void ZEQ_AI_BattleRoyaleSpectate( gentity_t *entity ) {
	int clientNum;

	clientNum = ZEQ_AI_TeamClientIndex( entity );
	if ( clientNum < 0 || !g_ascendantBattleRoyale.integer ) {
		return;
	}

	zeqAIRoundParticipant[clientNum] = qfalse;
	zeqAIRoundEliminated[clientNum] = qfalse;
	zeqAIRoundWaitingForNext[clientNum] = qfalse;
	zeqAIRoundAutoSpectator[clientNum] = qfalse;
	zeqAIRoundSpectatorDelayUntil[clientNum] = 0;
}


int ZEQ_AI_RoundsGetKills( int clientNum ) {
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
		return 0;
	}

	return zeqAIRoundKills[clientNum];
}


int ZEQ_AI_RoundsGetDeaths( int clientNum ) {
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
		return 0;
	}

	return zeqAIRoundDeaths[clientNum];
}


int ZEQ_AI_RoundsGetAssists( int clientNum ) {
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
		return 0;
	}

	return zeqAIRoundAssists[clientNum];
}


qboolean ZEQ_AI_RoundsHandleDeath( gentity_t *entity ) {
	gentity_t *attacker;
	int attackerNum;
	int clientNum;
	int sourceNum;
	int segment;
	int bit;
	qboolean killerCredited;

	clientNum = ZEQ_AI_TeamClientIndex( entity );
	if (
		clientNum >= 0
		&& !g_ascendantRounds.integer
		&& !g_ascendantBattleRoyale.integer
		&& g_gametype.integer == GT_STRUGGLE
	) {
		/* ClientThink observes a dead client on several consecutive frames. */
		/* FOLLOW copies the fighter's death flags. They are not this
		 * spectator's death and must never schedule a respawn for them. */
		if ( entity->client->sess.sessionTeam == TEAM_SPECTATOR ) return qtrue;
		if ( zeqAIStruggleDeathHandled[clientNum] ) {
			return qtrue;
		}

		zeqAIStruggleDeathHandled[clientNum] = qtrue;
		zeqAIStruggleRespawnAt[clientNum] = level.time + 5000;
		zeqAIStruggleSpectateAt[clientNum] = level.time + 1500;
		ASC_LoadDeathDurations(clientNum);
		ascDeathAnimation[clientNum]=-1;
		ascDeathSafetyAt[clientNum]=level.time+20000;
		zeqAIStruggleSpectating[clientNum] = qfalse;
		zeqAIStruggleDeathKiller[clientNum] = -1;
		entity->client->sess.ascendantStruggleDeaths++;
		entity->client->sess.ascendantStruggleAssists = 0;

		attackerNum = entity->client->ps.persistant[PERS_ATTACKER];
		if (
			attackerNum < 0
			|| attackerNum >= level.maxclients
			|| attackerNum == clientNum
		) {
			attackerNum = entity->client->lasthurt_client;
		}
		/* A lock target is not evidence of who caused the death. */

		if (
			attackerNum >= 0
			&& attackerNum < level.maxclients
			&& attackerNum != clientNum
		) {
			attacker = &g_entities[attackerNum];
			if (
				attacker->inuse
				&& attacker->client
				&& attacker->client->pers.connected == CON_CONNECTED
			) {
				attacker->client->sess.ascendantStruggleKills++;
				zeqAIStruggleDeathKiller[clientNum] = attackerNum;
				G_WriteClientSessionData( attacker->client );
			}
		}

		G_WriteClientSessionData( entity->client );
		ZEQ_AI_RoundsPublishState();
		return qtrue;
	}

	if (
		clientNum < 0
		|| !ZEQ_AI_RoundsHoldRespawn()
		|| !zeqAIRoundParticipant[clientNum]
	) {
		return qfalse;
	}

	/* ClientThink can observe the dead state on several frames. */
	if ( zeqAIRoundEliminated[clientNum] ) {
		return qtrue;
	}

	entity->client->ps.persistant[PERS_KILLED]++;
	zeqAIRoundDeaths[clientNum]++;
	zeqAIRoundFinalKiller = -1;
	zeqAIRoundFinalVictim = clientNum;
	ascDeathTarget[clientNum]=-1;
	killerCredited = qfalse;

	attackerNum = entity->client->ps.persistant[PERS_ATTACKER];
	if (
		!g_ascendantPowerTournament.integer && (attackerNum < 0
		|| attackerNum >= level.maxclients
		|| attackerNum == clientNum)
	) {
		attackerNum = entity->client->lasthurt_client;
	}
	if (
		!g_ascendantPowerTournament.integer && (attackerNum < 0
		|| attackerNum >= level.maxclients
		|| attackerNum == clientNum)
	) {
		if (!g_ascendantBattleRoyale.integer)
			attackerNum = entity->client->ps.lockedTarget - 1;
	}
	if(g_ascendantPowerTournament.integer) attackerNum=ascTopConfirmedKiller[clientNum]-1;

	if (
		attackerNum >= 0
		&& attackerNum < level.maxclients
		&& attackerNum != clientNum
	) {
		attacker = &g_entities[attackerNum];
		if (
			attacker->inuse
			&& attacker->client
			&& attacker->client->pers.connected == CON_CONNECTED
			&& !ZEQ_AI_AreAllies( entity, attacker )
		) {
			attacker->client->ps.persistant[PERS_SCORE]++;
			zeqAIRoundKills[attackerNum]++;
			zeqAIRoundFinalKiller = attackerNum;
			zeqAIRoundFinalVictim = clientNum;
			ascDeathTarget[clientNum]=attackerNum;
			ascDeathSession[clientNum]=attacker->client->pers.enterTime;
			killerCredited = qtrue;
		}
	}

	/*
	 * Cada compañero que haya dañado a la víctima durante esta ronda
	 * recibe una sola asistencia. El autor del golpe final no suma A.
	 */
	if ( killerCredited ) {
		for ( sourceNum = 0; sourceNum < level.maxclients; sourceNum++ ) {
			segment = sourceNum / 16;
			bit = 1 << ( sourceNum % 16 );
			if (
				sourceNum == attackerNum
				|| !( zeqAIRoundDamageSources[clientNum][segment] & bit )
			) {
				continue;
			}

			attacker = &g_entities[sourceNum];
			if (
				attacker->inuse
				&& attacker->client
				&& attacker->client->pers.connected == CON_CONNECTED
				&& !ZEQ_AI_AreAllies( entity, attacker )
				&& ZEQ_AI_AreAllies( attacker, &g_entities[attackerNum] )
			) {
				zeqAIRoundAssists[sourceNum]++;
			}
		}
	}

	memset(
		zeqAIRoundDamageSources[clientNum],
		0,
		sizeof( zeqAIRoundDamageSources[clientNum] )
	);

	zeqAIRoundEliminated[clientNum] = qtrue;
	if ( g_ascendantRounds.integer && g_ascendantTeamDuel.integer ) {
		int teamIndex;
		teamIndex = (int)ZEQ_AI_TeamGet( entity );
		if ( teamIndex >= ZEQ_AI_TEAM_RED
			&& teamIndex <= ZEQ_AI_TEAM_GREEN
			&& zeqAIRoundSharedLives[teamIndex] > 0 ) {
			zeqAIRoundSharedLives[teamIndex]--;
			zeqAIRoundRespawnAt[clientNum] = level.time + 20000;
		}
	}
	ZEQ_AI_RoundsPublishState();

	if ( !zeqAIRoundAutoSpectator[clientNum] ) {
		zeqAIRoundSavedSessionTeam[clientNum] =
			entity->client->sess.sessionTeam;
		zeqAIRoundSpectatorDelayUntil[clientNum] =
			level.time + ( ( entity->r.svFlags & SVF_BOT )
				? 1000 : ZEQ_AI_ELIMINATION_VIEW_TIME );
		if ( !( entity->r.svFlags & SVF_BOT ) ) {
			trap_SendServerCommand(
				clientNum,
				"cp \"ELIMINATED / ELIMINADO\""
			);
		}
	}

	return qtrue;
}


static void ZEQ_AI_BattleRoyalePublishState( void ) {
	static int finalLiving[4],finalFinish;
	char state[MAX_INFO_STRING];
	int used;
	int participants[4];
	int eliminated[4];
	int livingPortraits[4];
	int teamTotal[ZEQ_AI_DUO_TEAM_COUNT];
	int teamAlive[ZEQ_AI_DUO_TEAM_COUNT];
	int teamKills[ZEQ_AI_DUO_TEAM_COUNT];
	int teamDeaths[ZEQ_AI_DUO_TEAM_COUNT];
	int clientNum;
	int segment;
	int bit;
	int total;
	int alive;
	int livingTeams;
	int teamIndex;
	int teamLimit;
	gentity_t *entity;

	memset( participants, 0, sizeof( participants ) );
	memset( eliminated, 0, sizeof( eliminated ) );
	memset( livingPortraits, 0, sizeof( livingPortraits ) );
	total = 0;
	alive = 0;
	livingTeams = 0;
	teamLimit = g_ascendantPowerTournament.integer
		? ZEQ_AI_PowerTeamCount() : ZEQ_AI_DUO_TEAM_COUNT;
	memset( teamTotal, 0, sizeof( teamTotal ) );
	memset( teamAlive, 0, sizeof( teamAlive ) );
	memset( teamKills, 0, sizeof( teamKills ) );
	memset( teamDeaths, 0, sizeof( teamDeaths ) );

	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		if ( !zeqAIRoundParticipant[clientNum] ) {
			continue;
		}

		entity = &g_entities[clientNum];
		if (
			!entity->inuse
			|| !entity->client
			|| entity->client->pers.connected != CON_CONNECTED
		) {
			continue;
		}

		segment = clientNum / 16;
		bit = 1 << ( clientNum % 16 );
		participants[segment] |= bit;
		total++;
		teamIndex = -1;
		if ( g_ascendantBattleRoyaleDuos.integer
			|| g_ascendantPowerTournament.integer ) {
			teamIndex = (int)ZEQ_AI_TeamGet( entity ) - (int)ZEQ_AI_DUO_TEAM_FIRST;
			if ( teamIndex >= 0 && teamIndex < teamLimit ) {
				teamTotal[teamIndex]++;
				teamKills[teamIndex] += zeqAIRoundKills[clientNum];
				teamDeaths[teamIndex] += zeqAIRoundDeaths[clientNum];
			}
		}
		if ( zeqAIRoundEliminated[clientNum] ) {
			eliminated[segment] |= bit;
		} else if ( !( entity->client->ps.bitFlags & isDead ) ) {
			/* Same survivor definition as teamAlive above/below: still in the
			 * ring, not eliminated/dead. KO or crash is not a ring-out in ToP. */
			livingPortraits[segment] |= bit;
			alive++;
			if ( teamIndex >= 0 && teamIndex < teamLimit ) {
				teamAlive[teamIndex]++;
			}
		}
	}
	/* Keep the public scoreboard stable while a client slot changes owner. */
	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		if ( !ZEQ_AI_ReplacementValid( clientNum ) ) {
			continue;
		}
		segment = clientNum / 16;
		bit = 1 << ( clientNum % 16 );
		participants[segment] |= bit;
		total++;
		teamIndex = (int)zeqAIReplacementTeam[clientNum]
			- (int)ZEQ_AI_DUO_TEAM_FIRST;
		if (
			( g_ascendantBattleRoyaleDuos.integer
				|| g_ascendantPowerTournament.integer )
			&& teamIndex >= 0
			&& teamIndex < teamLimit
		) {
			teamTotal[teamIndex]++;
			teamKills[teamIndex] += zeqAIReplacementKills[clientNum];
			teamDeaths[teamIndex] += zeqAIReplacementDeaths[clientNum];
		}
		if ( zeqAIReplacementEliminated[clientNum] ) {
			eliminated[segment] |= bit;
		} else {
			alive++;
			if (
				( g_ascendantBattleRoyaleDuos.integer
					|| g_ascendantPowerTournament.integer )
				&& teamIndex >= 0
				&& teamIndex < teamLimit
			) {
				teamAlive[teamIndex]++;
			}
		}
	}
	for ( teamIndex = 0; teamIndex < teamLimit; teamIndex++ ) {
		if ( teamAlive[teamIndex] > 0 ) {
			livingTeams++;
		}
	}

	Com_sprintf(
		state,
		sizeof( state ),
		"\\enabled\\%d\\duos\\%d\\power\\%d\\teamcount\\%d\\active\\%d\\alive\\%d\\total\\%d\\teamsalive\\%d\\start\\%d\\end\\%d\\break\\%d\\winner\\%d\\winnerteam\\%d\\p0\\%d\\p1\\%d\\p2\\%d\\p3\\%d\\e0\\%d\\e1\\%d\\e2\\%d\\e3\\%d",
		g_ascendantBattleRoyale.integer ? 1 : 0,
		g_ascendantBattleRoyaleDuos.integer ? 1 : 0,
		g_ascendantPowerTournament.integer ? 1 : 0,
		g_ascendantPowerTournament.integer ? teamLimit : 0,
		zeqAIRoundActive ? 1 : 0,
		alive,
		total,
		livingTeams,
		zeqAIRoundCountdownUntil,
		zeqAIRoundEndTime,
		zeqAIRoundFinishTime,
		zeqAIBattleWinnerClient,
		zeqAIBattleWinnerTeam,
		participants[0], participants[1],
		participants[2], participants[3],
		eliminated[0], eliminated[1],
		eliminated[2], eliminated[3]
	);
	if ( g_ascendantBattleRoyaleDuos.integer
		|| g_ascendantPowerTournament.integer ) {
		used=strlen(state);
		if(!g_ascendantPowerTournament.integer){
            int rank[3]={-1,-1,-1},r,j,t;
            for(t=0;t<teamLimit;t++)if(teamTotal[t]){
                for(r=0;r<3;r++)if(rank[r]<0 || teamKills[t]>teamKills[rank[r]]
                    || (teamKills[t]==teamKills[rank[r]] && teamDeaths[t]<teamDeaths[rank[r]])){
                    for(j=2;j>r;j--)rank[j]=rank[j-1];
                    rank[r]=t;break;
                }
            }
            for(r=0;r<3 && rank[r]>=0;r++){
                t=rank[r];
                Com_sprintf(state+used,sizeof(state)-used,"\\rank%d\\%d,%d,%d",r,t,teamKills[t],teamDeaths[t]);
                used+=strlen(state+used);
            }
        }
		for ( teamIndex = 0; teamIndex < teamLimit && teamIndex<8; teamIndex++ ) {
            Com_sprintf(state+used,sizeof(state)-used,"\\d%d\\%d,%d\\k%d\\%d,%d",
                teamIndex,teamAlive[teamIndex],teamTotal[teamIndex],teamIndex,teamKills[teamIndex],teamDeaths[teamIndex]);
            used+=strlen(state+used);
		}
	}

	/* Explicit live roster, not every teammate nor a PVS-dependent entity flag. */
	if(zeqAIRoundFinishTime>0) {
		if(finalFinish!=zeqAIRoundFinishTime) {
			memcpy(finalLiving,livingPortraits,sizeof(finalLiving));
			finalFinish=zeqAIRoundFinishTime;
		} else memcpy(livingPortraits,finalLiving,sizeof(finalLiving));
	} else finalFinish=0;
    used=strlen(state);
    for(segment=0;segment<4;segment++){
        Com_sprintf(state+used,sizeof(state)-used,"\\live%d\\%d",segment,livingPortraits[segment]);
        used+=strlen(state+used);
	}

	if ( Q_stricmp( state, zeqAIBattlePublishedState ) ) {
		trap_SetConfigstring( CS_ASCENDANT_BATTLE_ROYALE, state );
		Q_strncpyz(
			zeqAIBattlePublishedState,
			state,
			sizeof( zeqAIBattlePublishedState )
		);
	}
}


static void ZEQ_AI_BattleRoyaleUpdate( void ) {
	int selected;
	int alive;
	int selectedTeams;
	int aliveTeams;
	int duoPopulation[ZEQ_AI_DUO_TEAM_COUNT];
	int duoAlive[ZEQ_AI_DUO_TEAM_COUNT];
	int duoKills[ZEQ_AI_DUO_TEAM_COUNT];
	int duoPower[ZEQ_AI_DUO_TEAM_COUNT];
	int teamIndex;
	int winnerTeam;
	int winnerClient;
	int lobbyTarget;
	int startDelaySeconds;
	int battleSeconds;
	int spawnedThisFrame;
	int resultDelaySeconds;
	int bestAlive;
	int bestKills;
	int bestPower;
	int tiedWinners;
	int clientNum;
	int spectatorTarget;
	int teamLimit;
	qboolean teamMode;
	gentity_t *entity;
	qboolean timedOut;
	char message[160];
	char countdownMessage[16];

	/* Battle Royale and Team Rounds are intentionally mutually exclusive. */
	if ( g_ascendantRounds.integer ) {
		trap_Cvar_Set( "g_ascendantRounds", "0" );
	}
	teamMode = g_ascendantBattleRoyaleDuos.integer
		|| g_ascendantPowerTournament.integer;
	teamLimit = g_ascendantPowerTournament.integer
		? ZEQ_AI_PowerTeamCount() : ZEQ_AI_DUO_TEAM_COUNT;

	selected = 0;
	selectedTeams = 0;
	memset( duoPopulation, 0, sizeof( duoPopulation ) );
	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		entity = &g_entities[clientNum];
		if (
			entity->inuse
			&& entity->client
			&& entity->client->pers.connected == CON_CONNECTED
		) {
			/* Solo BR remains free-for-all; team modes retain their alliances. */
			if ( !teamMode ) {
				zeqAITeamByClient[clientNum] = ZEQ_AI_TEAM_FREE;
				zeqAITeamInitialized[clientNum] = qtrue;
			}
		}
		if ( ZEQ_AI_RoundsSelectedPlayer( entity ) ) {
			selected++;
			if ( teamMode ) {
				teamIndex = (int)ZEQ_AI_TeamGet( entity ) - (int)ZEQ_AI_DUO_TEAM_FIRST;
				if ( teamIndex >= 0 && teamIndex < teamLimit ) {
					duoPopulation[teamIndex]++;
				}
			}
		}
	}
	for ( teamIndex = 0; teamIndex < teamLimit; teamIndex++ ) {
		if ( duoPopulation[teamIndex] > 0 ) {
			selectedTeams++;
		}
	}
	if ( selected != zeqAIBattleLastSelected ) {
		zeqAIBattleLastSelected = selected;
		zeqAIBattleRosterStableUntil = level.time + 2500;
	}
	lobbyTarget = ZEQ_AI_ServerLobbyTarget();
    /* Occupied spectator/non-playing slots cannot be filled with another bot. */
    if(!g_ascendantPowerTournament.integer){
        int available=selected;
        for(clientNum=0;clientNum<level.maxclients;clientNum++)
            if(level.clients[clientNum].pers.connected!=CON_CONNECTED)available++;
        if(lobbyTarget>available)lobbyTarget=available;
        if(lobbyTarget<2)lobbyTarget=2;
    }

	if (
		!zeqAIRoundActive
		&& (
			selected < lobbyTarget
			|| ( teamMode && selectedTeams < 2 )
		)
	) {
		for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
			entity = &g_entities[clientNum];
			if (
				zeqAIRoundAutoSpectator[clientNum]
				&& entity->client
				&& entity->client->pers.connected == CON_CONNECTED
			) {
				ZEQ_AI_RoundsRestoreParticipant( entity, qtrue );
			}
		}
		zeqAIRoundActive = qfalse;
		zeqAIRoundFinishTime = 0;
		zeqAIRoundCountdownUntil = 0;
		zeqAIRoundEndTime = 0;
		zeqAIBattleWinnerClient = -1;
		zeqAIBattleWinnerTeam = -1;
		zeqAIBattleInitialStartAt = 0;
		zeqAIBattleSpawning = qfalse;
		memset( zeqAIRoundParticipant, 0, sizeof( zeqAIRoundParticipant ) );
		memset( zeqAIRoundEliminated, 0, sizeof( zeqAIRoundEliminated ) );
		ZEQ_AI_RoundsPublishState();
		ZEQ_AI_BattleRoyalePublishState();
		return;
	}

	if (
		!zeqAIRoundActive
		&& level.time < zeqAIBattleRosterStableUntil
	) {
		ZEQ_AI_RoundsPublishState();
		ZEQ_AI_BattleRoyalePublishState();
		return;
	}

	if ( !zeqAIRoundActive ) {
		memset( zeqAIRoundParticipant, 0, sizeof( zeqAIRoundParticipant ) );
		memset( zeqAIRoundEliminated, 0, sizeof( zeqAIRoundEliminated ) );
		memset( zeqAIRoundKills, 0, sizeof( zeqAIRoundKills ) );
		memset( zeqAIRoundDeaths, 0, sizeof( zeqAIRoundDeaths ) );
		memset( zeqAIRoundAssists, 0, sizeof( zeqAIRoundAssists ) );
		memset( zeqAIRoundDamageSources, 0, sizeof( zeqAIRoundDamageSources ) );
		zeqAIBattleWinnerClient = -1;
		zeqAIBattleWinnerTeam = -1;

		for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
			entity = &g_entities[clientNum];
			if ( !ZEQ_AI_RoundsSelectedPlayer( entity ) ) {
				continue;
			}
			zeqAIRoundParticipant[clientNum] = qtrue;
			zeqAIRoundWaitingForNext[clientNum] = qfalse;
			entity->client->ps.persistant[PERS_SCORE] = 0;
			entity->client->ps.persistant[PERS_KILLED] = 0;
			entity->client->ps.persistant[PERS_ATTACKER] = ENTITYNUM_WORLD;
		}

		zeqAIRoundActive = qtrue;
		zeqAIRoundFinishTime = 0;
		startDelaySeconds = zeqAIBattleImmediateRestart
			? 3 : g_ascendantBattleRoyaleStartDelay.integer;
		if ( startDelaySeconds < 3 ) startDelaySeconds = 3;
		if ( startDelaySeconds > 60 ) startDelaySeconds = 60;
		zeqAIBattleImmediateRestart = qfalse;
		zeqAIRoundCountdownUntil = level.time + startDelaySeconds * 1000;
		battleSeconds = g_ascendantPowerTournament.integer ? 1800 : g_ascendantBattleRoyaleTime.integer;
		if ( battleSeconds < 60 ) battleSeconds = 60;
		if ( battleSeconds > 7200 ) battleSeconds = 7200;
		zeqAIRoundEndTime = zeqAIRoundCountdownUntil + battleSeconds * 1000;
		BR_StartStorm(zeqAIRoundCountdownUntil,zeqAIRoundEndTime);
		zeqAIBattleInitialStartAt = 0;
		zeqAIBattleSpawning = qtrue;
		/* Prepare all team anchors once, before the staggered initial spawns.
		 * Ordinary BR and duos keep their existing placement. */
		if(g_ascendantPowerTournament.integer) ZEQ_AI_RoundsPrepareTacticalSpawns();
		zeqAIBattleSpawnCursor = 0;
		zeqAIRoundCountdownLastSecond = -1;
		zeqAIRoundStartGuardUntil = zeqAIRoundCountdownUntil + 500;
		ZEQ_AI_RoundsAnnounce( g_ascendantPowerTournament.integer
			? "TOURNAMENT OF POWER - LAST TEAM STANDING / TORNEO DEL PODER - ULTIMO EQUIPO EN PIE"
			: g_ascendantBattleRoyaleDuos.integer
				? "BATTLE ROYALE DUOS - LAST TEAM STANDING / ULTIMO EQUIPO EN PIE"
				: "BATTLE ROYALE - LAST FIGHTER STANDING / ULTIMO LUCHADOR EN PIE" );
		ZEQ_AI_RoundsPublishState();
		ZEQ_AI_BattleRoyalePublishState();
		return;
	}

	if ( zeqAIRoundFinishTime > 0 ) {
		if ( level.time < zeqAIRoundFinishTime ) {
			ZEQ_AI_ServerPublishTransitionCountdown( zeqAIRoundFinishTime );
			ZEQ_AI_BattleRoyalePublishState();
			return;
		}
		if ( ZEQ_AI_ServerRotationPending() ) {
			ZEQ_AI_ServerApplyPendingTransition();
			return;
		}
		zeqAIRoundActive = qfalse;
		zeqAIRoundFinishTime = 0;
		zeqAIRoundCountdownUntil = 0;
		zeqAIRoundEndTime = 0;
		zeqAIBattleImmediateRestart = qtrue;
		zeqAIBattleSpawning = qfalse;
		ZEQ_AI_BattleRoyalePublishState();
		return;
	}

	if ( zeqAIBattleSpawning ) {
		spawnedThisFrame = 0;
		while (
			zeqAIBattleSpawnCursor < level.maxclients
			&& spawnedThisFrame < 2
		) {
			clientNum = zeqAIBattleSpawnCursor++;
			entity = &g_entities[clientNum];
			if (
				ZEQ_AI_RoundsConnectedParticipant( entity )
				&& entity->client->pers.connected == CON_CONNECTED
			) {
				ZEQ_AI_RoundsRestoreParticipant( entity, qtrue );
				spawnedThisFrame++;
			}
		}
		if ( zeqAIBattleSpawnCursor >= level.maxclients ) {
			zeqAIBattleSpawning = qfalse;
		}
	}

	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		entity = &g_entities[clientNum];
		if (
			zeqAIRoundEliminated[clientNum]
			&& !zeqAIRoundAutoSpectator[clientNum]
			&& entity->inuse
			&& entity->client
			&& entity->client->pers.connected == CON_CONNECTED
			&& zeqAIRoundSpectatorDelayUntil[clientNum] > 0
			&& level.time >= zeqAIRoundSpectatorDelayUntil[clientNum]
		) {
			ZEQ_AI_RoundsEnterEliminatedSpectator( entity );
		}

		if ( zeqAIRoundAutoSpectator[clientNum] ) {
			int current=entity->client->sess.spectatorClient;
			if(entity->client->ascendantSpectatorCameraMode==ASCENDANT_SPEC_CAMERA_FREE
				&& entity->client->sess.spectatorState==SPECTATOR_FREE)continue;
			if(entity->client->sess.spectatorState==SPECTATOR_FOLLOW
				&& current>=0 && current<level.maxclients && !zeqAIRoundEliminated[current]
				&& ZEQ_AI_RoundsConnectedParticipant(&g_entities[current])
				&& level.clients[current].sess.sessionTeam!=TEAM_SPECTATOR
				&& !(level.clients[current].ps.bitFlags&isDead))continue;
			spectatorTarget = ZEQ_AI_RoundsFindSpectatorTarget( entity );
			if ( spectatorTarget >= 0 ) {
				entity->client->sess.spectatorState = SPECTATOR_FOLLOW;
				entity->client->sess.spectatorClient = spectatorTarget;
			} else {
				entity->client->sess.spectatorState = SPECTATOR_FREE;
				entity->client->sess.spectatorClient = -1;
			}
		}
	}

	if ( level.time < zeqAIRoundCountdownUntil ) {
		int countdownSecond;
		countdownSecond =
			( zeqAIRoundCountdownUntil - level.time + 999 ) / 1000;
		if ( countdownSecond != zeqAIRoundCountdownLastSecond ) {
			zeqAIRoundCountdownLastSecond = countdownSecond;
			Com_sprintf(
				countdownMessage,
				sizeof( countdownMessage ),
				"%d",
				countdownSecond
			);
			ZEQ_AI_RoundsAnnounce( countdownMessage );
		}
		ZEQ_AI_BattleRoyalePublishState();
		return;
	}

	if ( zeqAIRoundCountdownLastSecond != 0 ) {
		zeqAIRoundCountdownLastSecond = 0;
		ZEQ_AI_RoundsAnnounce( "FIGHT / PELEA" );
	}
	if ( level.time < zeqAIRoundStartGuardUntil ) {
		return;
	}
	if ( ZEQ_AI_ReplacementProtectsRound() ) {
		ZEQ_AI_RoundsPublishState();
		ZEQ_AI_BattleRoyalePublishState();
		return;
	}

	alive = 0;
	aliveTeams = 0;
	winnerTeam = -1;
	memset( duoAlive, 0, sizeof( duoAlive ) );
	memset( duoKills, 0, sizeof( duoKills ) );
	memset( duoPower, 0, sizeof( duoPower ) );
	winnerClient = -1;
	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		entity = &g_entities[clientNum];
		if ( !ZEQ_AI_RoundsConnectedParticipant( entity ) ) {
			continue;
		}
		if (
			!zeqAIRoundEliminated[clientNum]
			&& !( entity->client->ps.bitFlags & isDead )
		) {
			alive++;
			winnerClient = clientNum;
			if ( teamMode ) {
				teamIndex = (int)ZEQ_AI_TeamGet( entity ) - (int)ZEQ_AI_DUO_TEAM_FIRST;
				if ( teamIndex >= 0 && teamIndex < teamLimit ) {
					duoAlive[teamIndex]++;
					duoPower[teamIndex] += entity->powerLevelTotal;
				}
			}
		}
		if ( teamMode ) {
			teamIndex = (int)ZEQ_AI_TeamGet( entity ) - (int)ZEQ_AI_DUO_TEAM_FIRST;
			if ( teamIndex >= 0 && teamIndex < teamLimit ) {
				duoKills[teamIndex] += zeqAIRoundKills[clientNum];
			}
		}
	}
	if ( teamMode ) {
		for ( teamIndex = 0; teamIndex < teamLimit; teamIndex++ ) {
			if ( duoAlive[teamIndex] > 0 ) {
				aliveTeams++;
				winnerTeam = teamIndex;
			}
		}
	}

	ZEQ_AI_RoundsPublishState();
	ZEQ_AI_BattleRoyalePublishState();
	timedOut = zeqAIRoundEndTime > 0 && level.time >= zeqAIRoundEndTime;
	if (
		!timedOut
		&& ( teamMode ? aliveTeams > 1 : alive > 1 )
	) {
		return;
	}

	if ( timedOut && teamMode && aliveTeams > 1 ) {
		bestAlive = -1;
		bestKills = -1;
		bestPower = -1;
		tiedWinners = 0;
		winnerTeam = -1;
		for ( teamIndex = 0; teamIndex < teamLimit; teamIndex++ ) {
			if ( duoAlive[teamIndex] <= 0 ) continue;
			if (
				duoAlive[teamIndex] > bestAlive
				|| ( duoAlive[teamIndex] == bestAlive && duoKills[teamIndex] > bestKills )
				|| (
					duoAlive[teamIndex] == bestAlive
					&& duoKills[teamIndex] == bestKills
					&& duoPower[teamIndex] > bestPower
				)
			) {
				bestAlive = duoAlive[teamIndex];
				bestKills = duoKills[teamIndex];
				bestPower = duoPower[teamIndex];
				winnerTeam = teamIndex;
				tiedWinners = 1;
			} else if (
				duoAlive[teamIndex] == bestAlive
				&& duoKills[teamIndex] == bestKills
				&& duoPower[teamIndex] == bestPower
			) {
				tiedWinners++;
			}
		}
		aliveTeams = tiedWinners == 1 ? 1 : 0;
	}
	if ( timedOut && !teamMode && alive > 1 ) {
		bestKills = -1;
		bestPower = -1;
		tiedWinners = 0;
		winnerClient = -1;
		for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
			entity = &g_entities[clientNum];
			if (
				!ZEQ_AI_RoundsConnectedParticipant( entity )
				|| zeqAIRoundEliminated[clientNum]
				|| ( entity->client->ps.bitFlags & isDead )
			) continue;
			if (
				zeqAIRoundKills[clientNum] > bestKills
				|| (
					zeqAIRoundKills[clientNum] == bestKills
					&& entity->powerLevelTotal > bestPower
				)
			) {
				bestKills = zeqAIRoundKills[clientNum];
				bestPower = entity->powerLevelTotal;
				winnerClient = clientNum;
				tiedWinners = 1;
			} else if (
				zeqAIRoundKills[clientNum] == bestKills
				&& entity->powerLevelTotal == bestPower
			) {
				tiedWinners++;
			}
		}
		alive = tiedWinners == 1 ? 1 : 0;
	}

	zeqAIBattleWinnerTeam = teamMode && aliveTeams == 1
		? winnerTeam : -1;
	zeqAIBattleWinnerClient = !teamMode && alive == 1
		? winnerClient : -1;
    for (clientNum=0;clientNum<level.maxclients;clientNum++) {
        entity=&g_entities[clientNum];
        if (!ZEQ_AI_RoundsConnectedParticipant(entity)) continue;
        ASC_ProfileResult(clientNum,g_ascendantPowerTournament.integer?AP_POWER:AP_BR,
            teamMode ? zeqAIBattleWinnerTeam>=0 &&
                (int)ZEQ_AI_TeamGet(entity)-(int)ZEQ_AI_DUO_TEAM_FIRST==zeqAIBattleWinnerTeam
                : clientNum==zeqAIBattleWinnerClient);
    }
	/*
	 * Una pausa amplia deja revisar el ganador, conversar y cambiar el
	 * personaje antes de que se reconstruya la siguiente batalla.
	 */
	resultDelaySeconds = g_ascendantMatchDelay.integer;
	if ( resultDelaySeconds < 40 ) resultDelaySeconds = 40;
	if ( resultDelaySeconds > 120 ) resultDelaySeconds = 120;
	zeqAIRoundFinishTime = level.time + resultDelaySeconds * 1000;
	zeqAIRoundEndTime = 0;
	ZEQ_AI_ServerRoundCompleted();
	if ( ZEQ_AI_ServerRotationPending() ) {
		zeqAIRoundFinishTime = level.time + 10000;
	}
	if ( zeqAIBattleWinnerTeam >= 0 && g_ascendantPowerTournament.integer ) {
		Com_sprintf(
			message, sizeof( message ),
			"TEAM %c WINS TOURNAMENT OF POWER / EQUIPO %c GANA EL TORNEO DEL PODER",
			'A' + zeqAIBattleWinnerTeam, 'A' + zeqAIBattleWinnerTeam
		);
	} else if ( zeqAIBattleWinnerTeam >= 0 ) {
		Com_sprintf(
			message, sizeof( message ),
			"TEAM %c WINS BATTLE ROYALE DUOS / TEAM %c GANA BATTLE ROYALE DUOS",
			'A' + zeqAIBattleWinnerTeam, 'A' + zeqAIBattleWinnerTeam
		);
	} else if ( zeqAIBattleWinnerClient >= 0 ) {
		Com_sprintf(
			message,
			sizeof( message ),
			"%s WINS BATTLE ROYALE / %s GANA BATTLE ROYALE",
			g_entities[zeqAIBattleWinnerClient].client->pers.netname,
			g_entities[zeqAIBattleWinnerClient].client->pers.netname
		);
	} else if ( teamMode && timedOut && alive > 0 ) {
		Q_strncpyz(
			message,
			"TIME LIMIT DRAW / EMPATE POR TIEMPO",
			sizeof( message )
		);
	} else {
		Q_strncpyz( message, "NO SURVIVORS / SIN SUPERVIVIENTES", sizeof( message ) );
	}
	ZEQ_AI_RoundsAnnounce( message );
	ZEQ_AI_BattleRoyalePublishState();
}


static void ZEQ_AI_RoundsResetSharedLives( void ) {
	int team;
	int lives;

	memset( zeqAIRoundRespawnAt, 0, sizeof( zeqAIRoundRespawnAt ) );
	lives = g_ascendantTeamLives.integer;
	if ( lives < 1 ) lives = 1;
	if ( lives > 99 ) lives = 99;
	for ( team = ZEQ_AI_TEAM_RED; team <= ZEQ_AI_TEAM_GREEN; team++ ) {
		zeqAIRoundSharedLives[team] = g_ascendantTeamDuel.integer
			&& team <= ZEQ_AI_TEAM_BLUE
			? lives : 0;
	}
}

static int ZEQ_AI_StruggleSpectatorTarget( int spectatorNum ) {
	int clientNum;
	int choices;
	int selected;
	gentity_t *candidate;

	choices = 0;
	selected = -1;
	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		candidate = &g_entities[clientNum];
		if ( clientNum == spectatorNum || !candidate->inuse
			|| !candidate->client
			|| candidate->client->pers.connected != CON_CONNECTED
			|| candidate->client->sess.sessionTeam == TEAM_SPECTATOR
			|| candidate->client->ps.bitFlags & ( isDead | isUnconcious ) ) {
			continue;
		}
		choices++;
		if ( rand() % choices == 0 ) selected = clientNum;
	}
	return selected;
}

void ZEQ_AI_RoundsUpdate( void ) {
	int totalByTeam[4];
	int aliveByTeam[4];
	int representedTeams;
	int aliveTeams;
	int winnerTeam;
	int delaySeconds;
	int matchDelaySeconds;
	int roundLimit;
	int roundSeconds;
	int bestAlive;
	int tiedTeams;
	int clientNum;
	int team;
	int lastTeam;
	int spectatorTarget;
	gentity_t *entity;
	qboolean startingNewMatch;
	char message[160];
	char countdownMessage[16];

	ZEQ_AI_PowerRingOutUpdate();

	/* A bot can stop issuing user commands in the death frame.  Handle its
	 * death from the server frame as well so it cannot remain a corpse while
	 * the round waits for it.  The death handler is guarded against repeats. */
	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		entity = &g_entities[clientNum];
		if ( entity->inuse && entity->client
			&& entity->client->pers.connected == CON_CONNECTED
			&& ( entity->client->ps.bitFlags & isDead )
			&& ( ( g_gametype.integer == GT_STRUGGLE
					&& !g_ascendantRounds.integer )
				|| ( zeqAIRoundActive
					&& zeqAIRoundParticipant[clientNum] ) ) ) {
			ZEQ_AI_RoundsHandleDeath( entity );
		}
	}

	if ( g_ascendantBattleRoyale.integer ) {
		ZEQ_AI_BattleRoyaleUpdate();
		return;
	}

	if ( !g_ascendantRounds.integer ) {
		for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
			entity = &g_entities[clientNum];
			if ( !entity->client
				|| entity->client->pers.connected != CON_CONNECTED ) {
				zeqAIStruggleRespawnAt[clientNum] = 0;
				zeqAIStruggleDeathHandled[clientNum] = qfalse;
				continue;
			}
			if ( entity->client->sess.sessionTeam == TEAM_SPECTATOR
				&& !zeqAIStruggleSpectating[clientNum] ) {
				zeqAIStruggleRespawnAt[clientNum] = 0;
				zeqAIStruggleSpectateAt[clientNum] = 0;
				zeqAIStruggleDeathHandled[clientNum] = qfalse;
				continue;
			}
			if ( g_gametype.integer == GT_STRUGGLE
				&& zeqAIStruggleRespawnAt[clientNum] > 0 ) {
				if ( zeqAIStruggleSpectating[clientNum]
					&& level.time >= zeqAIStruggleRespawnAt[clientNum] ) {
					zeqAIStruggleRespawnAt[clientNum] = 0;
					zeqAIStruggleSpectateAt[clientNum] = 0;
					zeqAIStruggleSpectating[clientNum] = qfalse;
					zeqAIStruggleDeathHandled[clientNum] = qfalse;
					entity->client->sess.sessionTeam = TEAM_FREE;
					entity->client->sess.spectatorState = SPECTATOR_NOT;
					entity->client->sess.spectatorClient = -1;
					entity->client->ps.pm_flags &= ~PMF_FOLLOW;
					respawn( entity );
				} else if ( !zeqAIStruggleSpectating[clientNum]
					&& ASC_DeathAnimationReady(entity,clientNum) ) {
					int target;
					target = zeqAIStruggleDeathKiller[clientNum];
					if ( target < 0 || target >= level.maxclients
						|| !g_entities[target].inuse || !g_entities[target].client
						|| g_entities[target].client->pers.connected != CON_CONNECTED
						|| g_entities[target].client->sess.sessionTeam == TEAM_SPECTATOR
						|| g_entities[target].client->ps.bitFlags & ( isDead | isUnconcious ) )
						target = ZEQ_AI_StruggleSpectatorTarget( clientNum );
					zeqAIStruggleSpectating[clientNum] = qtrue;
					zeqAIStruggleRespawnAt[clientNum] = level.time + 5000;
					entity->client->sess.sessionTeam = TEAM_SPECTATOR;
					entity->client->sess.spectatorState = target >= 0
						? SPECTATOR_FOLLOW : SPECTATOR_FREE;
					entity->client->sess.spectatorClient = target;
					ClientSpawn( entity );
					if(target>=0 && !(entity->r.svFlags & SVF_BOT))
						AscendantSetSpectatorCameraMode(entity,ASCENDANT_SPEC_CAMERA_NORMAL);
				}
			} else if ( !( entity->client->ps.bitFlags & isDead ) ) {
				zeqAIStruggleDeathHandled[clientNum] = qfalse;
			}
		}
		if ( zeqAIRoundActive || zeqAIRoundFinishTime ) {
			ZEQ_AI_RoundsReset();
		}
		ZEQ_AI_RoundsPublishState();
		return;
	}
	lastTeam = g_ascendantTeamDuel.integer
		? ZEQ_AI_TEAM_BLUE : ZEQ_AI_TEAM_GREEN;
	if ( g_ascendantTeamDuel.integer ) {
		zeqAIRoundWins[ZEQ_AI_TEAM_GREEN] = 0;
		zeqAIRoundSharedLives[ZEQ_AI_TEAM_GREEN] = 0;
	}

	/*
	 * FREE is never a playable side in Team Rounds.  This also covers
	 * bots created without an explicit team and clients already present
	 * when the mode is enabled from the console.
	 */
	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		entity = &g_entities[clientNum];
		if (
			!entity->inuse
			|| !entity->client
			|| entity->client->pers.connected != CON_CONNECTED
			|| ZEQ_AI_TeamGet( entity ) != ZEQ_AI_TEAM_FREE
			|| entity->client->sess.sessionTeam == TEAM_SPECTATOR
		) {
			continue;
		}

		zeqAIRoundParticipant[clientNum] = qfalse;
		zeqAIRoundEliminated[clientNum] = qfalse;
		zeqAIRoundWaitingForNext[clientNum] = qfalse;
		ZEQ_AI_RoundsMakeSpectator(
			entity,
			( entity->r.svFlags & SVF_BOT ) ? qfalse : qtrue
		);
	}

	/*
	 * A full-server handoff keeps the displaced bot's competitive place
	 * alive briefly while the real player chooses a side. Do not let an
	 * abandoned menu create a permanent phantom survivor.
	 */
	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		if (
			!zeqAIRoundTeamChoicePending[clientNum]
			|| zeqAIRoundTeamChoiceDeadline[clientNum] <= 0
			|| level.time < zeqAIRoundTeamChoiceDeadline[clientNum]
		) {
			continue;
		}
		entity = &g_entities[clientNum];
		zeqAIRoundTeamChoicePending[clientNum] = qfalse;
		zeqAIRoundTeamChoiceDeadline[clientNum] = 0;
		zeqAIRoundParticipant[clientNum] = qfalse;
		zeqAIRoundEliminated[clientNum] = qfalse;
		zeqAIRoundWaitingForNext[clientNum] = qtrue;
		if (
			entity->inuse
			&& entity->client
			&& entity->client->pers.connected == CON_CONNECTED
		) {
			ZEQ_AI_RoundsMakeSpectator( entity, qfalse );
			trap_SendServerCommand(
				clientNum,
				"cp \"TEAM SELECTION EXPIRED - WAIT FOR NEXT ROUND / SE ACABO EL TIEMPO PARA ELEGIR - ESPERA LA PROXIMA RONDA\""
			);
		}
	}

	if ( zeqAIRoundActive && g_ascendantTeamDuel.integer
		&& zeqAIRoundFinishTime <= 0 ) {
		for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
			entity = &g_entities[clientNum];
			if ( zeqAIRoundRespawnAt[clientNum] > 0
				&& level.time >= zeqAIRoundRespawnAt[clientNum]
				&& ZEQ_AI_RoundsConnectedParticipant( entity ) ) {
				ZEQ_AI_RoundsRestoreParticipant( entity, qtrue );
				ZEQ_AI_RoundsPublishState();
			}
		}
	}

	memset( totalByTeam, 0, sizeof( totalByTeam ) );
	memset( aliveByTeam, 0, sizeof( aliveByTeam ) );

	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		entity = &g_entities[clientNum];

		if (
			zeqAIRoundActive
			? !ZEQ_AI_RoundsConnectedParticipant( entity )
			: !ZEQ_AI_RoundsSelectedPlayer( entity )
		) {
			continue;
		}

		team = (int)ZEQ_AI_TeamGet( entity );
		if ( team <= ZEQ_AI_TEAM_FREE || team > ZEQ_AI_TEAM_GREEN ) {
			continue;
		}


		totalByTeam[team]++;
		if (
			zeqAIRoundActive
				? (
					( !zeqAIRoundEliminated[clientNum]
						&& !( entity->client->ps.bitFlags & isDead ) )
					|| ( g_ascendantTeamDuel.integer
						&& zeqAIRoundRespawnAt[clientNum] > 0 )
				)
				: ZEQ_AI_RoundsAlive( entity )
		) {
			aliveByTeam[team]++;
		}
	}

	representedTeams = 0;
	for ( team = ZEQ_AI_TEAM_RED; team <= lastTeam; team++ ) {
		if ( totalByTeam[team] > 0 ) {
			representedTeams++;
		}
	}

	/*
	 * A human connection reuses the bot's exact client slot.  During the
	 * short disconnect/connect handoff the vacated team can temporarily look
	 * empty; do not tear down the live round or respawn every participant.
	 */
	if ( zeqAIRoundActive && ZEQ_AI_ReplacementProtectsRound() ) {
		ZEQ_AI_RoundsPublishState();
		return;
	}

	if ( representedTeams < 2 ) {
		for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
			entity = &g_entities[clientNum];
			if (
				zeqAIRoundAutoSpectator[clientNum]
				&& entity->client
				&& entity->client->pers.connected == CON_CONNECTED
			) {
				ZEQ_AI_RoundsRestoreParticipant( entity, qtrue );
			}
		}

		zeqAIRoundActive = qfalse;
		zeqAIRoundFinishTime = 0;
		zeqAIRoundCountdownUntil = 0;
		zeqAIRoundEndTime = 0;
		zeqAIRoundLastWinner = ZEQ_AI_TEAM_FREE;
		zeqAIRoundMatchWinner = ZEQ_AI_TEAM_FREE;
		memset(
			zeqAIRoundParticipant,
			0,
			sizeof( zeqAIRoundParticipant )
		);
		memset(
			zeqAIRoundEliminated,
			0,
			sizeof( zeqAIRoundEliminated )
		);
		memset( zeqAIRoundKills, 0, sizeof( zeqAIRoundKills ) );
		memset( zeqAIRoundDeaths, 0, sizeof( zeqAIRoundDeaths ) );
		memset( zeqAIRoundAssists, 0, sizeof( zeqAIRoundAssists ) );
		memset(
			zeqAIRoundDamageSources,
			0,
			sizeof( zeqAIRoundDamageSources )
		);
		zeqAIRoundMVPClient = -1;
		zeqAIRoundMVPKills = 0;
		zeqAIMatchMVPClient = -1;
		zeqAIMatchMVPKills = 0;
		zeqAIMatchMVPDeaths = 0;
		zeqAIMatchMVPAssists = 0;
		zeqAIRoundFinalKiller = -1;
		zeqAIRoundFinalVictim = -1;
		ZEQ_AI_RoundsPublishState();
		return;
	}

	/* Do not start the first team round while autofill is still adding bots.
	 * Otherwise late bots are forced into WAIT until round two. */
	if ( !zeqAIRoundActive && !zeqAITeamInitialRoundStarted ) {
		int rosterCount;
		rosterCount = 0;
		for ( team = ZEQ_AI_TEAM_RED; team <= lastTeam; team++ ) {
			rosterCount += totalByTeam[team];
		}
		if ( !zeqAITeamInitialLobbyDeadline ) {
			zeqAITeamInitialLobbyDeadline = level.time + 20000;
		}
		if ( rosterCount != zeqAITeamInitialRosterCount ) {
			zeqAITeamInitialRosterCount = rosterCount;
			zeqAITeamInitialRosterStableUntil = level.time + 1500;
		}
		if ( level.time < zeqAITeamInitialLobbyDeadline
			&& ( rosterCount < ZEQ_AI_ServerLobbyTarget()
				|| level.time < zeqAITeamInitialRosterStableUntil ) ) {
			ZEQ_AI_RoundsPublishState();
			return;
		}
	}

	if ( !zeqAIRoundActive ) {
		ZEQ_AI_RoundsResetSharedLives();
		memset(
			zeqAIRoundParticipant,
			0,
			sizeof( zeqAIRoundParticipant )
		);
		memset(
			zeqAIRoundEliminated,
			0,
			sizeof( zeqAIRoundEliminated )
		);
		memset( zeqAIRoundKills, 0, sizeof( zeqAIRoundKills ) );
		memset( zeqAIRoundDeaths, 0, sizeof( zeqAIRoundDeaths ) );
		memset( zeqAIRoundAssists, 0, sizeof( zeqAIRoundAssists ) );
		memset(
			zeqAIRoundDamageSources,
			0,
			sizeof( zeqAIRoundDamageSources )
		);
		zeqAIRoundMVPClient = -1;
		zeqAIRoundMVPKills = 0;
		zeqAIMatchMVPClient = -1;
		zeqAIMatchMVPKills = 0;
		zeqAIMatchMVPDeaths = 0;
		zeqAIMatchMVPAssists = 0;
		zeqAIRoundFinalKiller = -1;
		zeqAIRoundFinalVictim = -1;

		for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
			entity = &g_entities[clientNum];
			if ( !ZEQ_AI_RoundsSelectedPlayer( entity ) ) {
				continue;
			}

			zeqAIRoundParticipant[clientNum] = qtrue;
			zeqAIRoundEliminated[clientNum] = qfalse;
			entity->client->ps.persistant[PERS_ATTACKER] = ENTITYNUM_WORLD;
			entity->client->ps.persistant[PERS_SCORE] = 0;
			entity->client->ps.persistant[PERS_KILLED] = 0;
			zeqAIRoundWaitingForNext[clientNum] = qfalse;
		}
		ZEQ_AI_RoundsRebuildIdentityLedger();

		ZEQ_AI_RoundsPrepareTacticalSpawns();
		for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
			if ( !zeqAIRoundParticipant[clientNum] ) {
				continue;
			}

			entity = &g_entities[clientNum];
			if (
				entity->client
				&& entity->client->pers.connected == CON_CONNECTED
			) {
				ZEQ_AI_RoundsRestoreParticipant( entity, qtrue );
			}
		}

		zeqAIRoundActive = qtrue;
		zeqAITeamInitialRoundStarted = qtrue;
		zeqAIRoundFinishTime = 0;
		zeqAIRoundLastWinner = ZEQ_AI_TEAM_FREE;
		zeqAIRoundMatchWinner = ZEQ_AI_TEAM_FREE;
		zeqAIRoundCountdownUntil = level.time + 3000;
		roundSeconds = g_ascendantRoundTime.integer;
		if ( roundSeconds < 30 ) {
			roundSeconds = 30;
		} else if ( roundSeconds > 3600 ) {
			roundSeconds = 3600;
		}
		zeqAIRoundEndTime =
			zeqAIRoundCountdownUntil + roundSeconds * 1000;
		zeqAIRoundCountdownLastSecond = -1;
		zeqAIRoundStartGuardUntil =
			zeqAIRoundCountdownUntil + 500;

		Com_sprintf(
			message,
			sizeof( message ),
			"ASCENDANT ROUND %d / RONDA %d",
			zeqAIRoundNumber,
			zeqAIRoundNumber
		);
		ZEQ_AI_RoundsAnnounce( message );
		ZEQ_AI_RoundsPublishState();
		return;
	}

	if ( zeqAIRoundFinishTime > 0 ) {
		if ( level.time < zeqAIRoundFinishTime ) {
			ZEQ_AI_ServerPublishTransitionCountdown( zeqAIRoundFinishTime );
			return;
		}
		if ( ZEQ_AI_ServerRotationPending() ) {
			ZEQ_AI_ServerApplyPendingTransition();
			return;
		}

		startingNewMatch =
			zeqAIRoundMatchWinner != ZEQ_AI_TEAM_FREE;

		/* Incorporate late joiners before choosing the team zones. */
		ZEQ_AI_RoundsResetSharedLives();
		for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
			entity = &g_entities[clientNum];
			if (
				zeqAIRoundWaitingForNext[clientNum]
				&& ZEQ_AI_RoundsSelectedPlayer( entity )
			) {
				zeqAIRoundParticipant[clientNum] = qtrue;
				zeqAIRoundEliminated[clientNum] = qfalse;
				zeqAIRoundWaitingForNext[clientNum] = qfalse;
				zeqAIRoundTeamChoicePending[clientNum] = qfalse;
				zeqAIRoundTeamChoiceDeadline[clientNum] = 0;
			}
		}
		ZEQ_AI_RoundsRebuildIdentityLedger();

		ZEQ_AI_RoundsPrepareTacticalSpawns();
		for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
			entity = &g_entities[clientNum];
			if ( ZEQ_AI_RoundsConnectedParticipant( entity ) ) {
				ZEQ_AI_RoundsRestoreParticipant( entity, qtrue );
			}
		}

		if ( zeqAIRoundMatchWinner != ZEQ_AI_TEAM_FREE ) {
			zeqAIRoundNumber = 1;
			memset(
				zeqAIRoundWins,
				0,
				sizeof( zeqAIRoundWins )
			);
			zeqAIRoundMatchWinner = ZEQ_AI_TEAM_FREE;
		} else {
			zeqAIRoundNumber++;
		}
		zeqAIRoundLastWinner = ZEQ_AI_TEAM_FREE;
		memset(
			zeqAIRoundDamageSources,
			0,
			sizeof( zeqAIRoundDamageSources )
		);
		zeqAIRoundMVPClient = -1;
		zeqAIRoundMVPKills = 0;
		zeqAIRoundFinalKiller = -1;
		zeqAIRoundFinalVictim = -1;
		zeqAIRoundFinishTime = 0;
		zeqAIRoundCountdownUntil = level.time + 3000;
		roundSeconds = g_ascendantRoundTime.integer;
		if ( roundSeconds < 30 ) {
			roundSeconds = 30;
		} else if ( roundSeconds > 3600 ) {
			roundSeconds = 3600;
		}
		zeqAIRoundEndTime =
			zeqAIRoundCountdownUntil + roundSeconds * 1000;
		zeqAIRoundCountdownLastSecond = -1;
		zeqAIRoundStartGuardUntil =
			zeqAIRoundCountdownUntil + 500;

		if ( startingNewMatch ) {
			memset( zeqAIRoundKills, 0, sizeof( zeqAIRoundKills ) );
			memset( zeqAIRoundDeaths, 0, sizeof( zeqAIRoundDeaths ) );
			memset( zeqAIRoundAssists, 0, sizeof( zeqAIRoundAssists ) );
			zeqAIMatchMVPClient = -1;
			zeqAIMatchMVPKills = 0;
			zeqAIMatchMVPDeaths = 0;
			zeqAIMatchMVPAssists = 0;
			for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
				entity = &g_entities[clientNum];
				if ( entity->client ) {
					entity->client->ps.persistant[PERS_SCORE] = 0;
					entity->client->ps.persistant[PERS_KILLED] = 0;
					entity->client->ps.persistant[PERS_ATTACKER] = ENTITYNUM_WORLD;
				}
			}
			Q_strncpyz(
				message,
				"NEW MATCH - ROUND 1 / NUEVA PARTIDA - RONDA 1",
				sizeof( message )
			);
		} else {
			Com_sprintf(
				message,
				sizeof( message ),
				"ASCENDANT ROUND %d / RONDA %d",
				zeqAIRoundNumber,
				zeqAIRoundNumber
			);
		}
		ZEQ_AI_RoundsAnnounce( message );
		ZEQ_AI_RoundsPublishState();
		return;
	}

	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		entity = &g_entities[clientNum];
		if (
			zeqAIRoundEliminated[clientNum]
			&& !zeqAIRoundAutoSpectator[clientNum]
			&& entity->inuse
			&& entity->client
			&& entity->client->pers.connected == CON_CONNECTED
			&& zeqAIRoundSpectatorDelayUntil[clientNum] > 0
			&& level.time >= zeqAIRoundSpectatorDelayUntil[clientNum]
		) {
			ZEQ_AI_RoundsEnterEliminatedSpectator( entity );
		}

		if ( zeqAIRoundAutoSpectator[clientNum] ) {
			if (
				entity->client->sess.spectatorState != SPECTATOR_FOLLOW
				|| entity->client->sess.spectatorClient < 0
				|| entity->client->sess.spectatorClient >= MAX_CLIENTS
				|| zeqAIRoundEliminated[
					entity->client->sess.spectatorClient
				]
			) {
				spectatorTarget =
					ZEQ_AI_RoundsFindSpectatorTarget( entity );
				if ( spectatorTarget >= 0 ) {
					entity->client->sess.spectatorState = SPECTATOR_FOLLOW;
					entity->client->sess.spectatorClient =
						spectatorTarget;
				} else {
					entity->client->sess.spectatorState = SPECTATOR_FREE;
					entity->client->sess.spectatorClient = -1;
				}
			}
		}
	}

	if ( level.time < zeqAIRoundCountdownUntil ) {
		int countdownSecond;

		countdownSecond =
			( zeqAIRoundCountdownUntil - level.time + 999 )
			/ 1000;

		if ( countdownSecond != zeqAIRoundCountdownLastSecond ) {
			zeqAIRoundCountdownLastSecond = countdownSecond;
			Com_sprintf(
				countdownMessage,
				sizeof( countdownMessage ),
				"%d",
				countdownSecond
			);
			ZEQ_AI_RoundsAnnounce( countdownMessage );
		}
		return;
	}

	if (
		zeqAIRoundCountdownUntil > 0
		&& zeqAIRoundCountdownLastSecond != 0
	) {
		zeqAIRoundCountdownLastSecond = 0;
		ZEQ_AI_RoundsAnnounce( "FIGHT / PELEA" );
	}

	if ( level.time < zeqAIRoundStartGuardUntil ) {
		return;
	}
	if ( ZEQ_AI_ReplacementProtectsRound() ) {
		ZEQ_AI_RoundsPublishState();
		return;
	}

	aliveTeams = 0;
	winnerTeam = ZEQ_AI_TEAM_FREE;
	for ( team = ZEQ_AI_TEAM_RED; team <= lastTeam; team++ ) {
		if ( totalByTeam[team] > 0 && aliveByTeam[team] > 0 ) {
			aliveTeams++;
			winnerTeam = team;
		}
	}

	if (
		aliveTeams > 1
		&& ( zeqAIRoundEndTime <= 0 || level.time < zeqAIRoundEndTime )
	) {
		return;
	}

	/*
	 * Al agotarse el reloj, gana el equipo con más supervivientes.
	 * Si dos o más equipos conservan la misma cantidad, es empate.
	 */
	if ( aliveTeams > 1 ) {
		bestAlive = -1;
		tiedTeams = 0;
		winnerTeam = ZEQ_AI_TEAM_FREE;

		for (
			team = ZEQ_AI_TEAM_RED;
			team <= lastTeam;
			team++
		) {
			if ( totalByTeam[team] <= 0 ) {
				continue;
			}

			if ( aliveByTeam[team] > bestAlive ) {
				bestAlive = aliveByTeam[team];
				winnerTeam = team;
				tiedTeams = 1;
			} else if ( aliveByTeam[team] == bestAlive ) {
				tiedTeams++;
			}
		}

		aliveTeams = ( tiedTeams == 1 && bestAlive > 0 ) ? 1 : 0;
	}

	delaySeconds = g_ascendantRoundDelay.integer;
	if ( delaySeconds < 8 ) {
		delaySeconds = 8;
	} else if ( delaySeconds > 30 ) {
		delaySeconds = 30;
	}

	zeqAIRoundFinishTime = level.time + delaySeconds * 1000;
	zeqAIRoundEndTime = 0;
	ZEQ_AI_ServerRoundCompleted();
	if ( ZEQ_AI_ServerRotationPending() ) {
		zeqAIRoundFinishTime = level.time + 10000;
	}
	roundLimit = g_ascendantRoundLimit.integer;
	if ( roundLimit < 1 ) {
		roundLimit = 1;
	} else if ( roundLimit > 99 ) {
		roundLimit = 99;
	}

	if ( aliveTeams == 1 ) {
		zeqAIRoundWins[winnerTeam]++;
		zeqAIRoundLastWinner = winnerTeam;
		if ( zeqAIRoundWins[winnerTeam] >= roundLimit ) {
			zeqAIRoundMatchWinner = winnerTeam;
			for (clientNum=0;clientNum<level.maxclients;clientNum++) {
				entity=&g_entities[clientNum];
				if (ZEQ_AI_RoundsConnectedParticipant(entity))
					ASC_ProfileResult(clientNum,AP_MATCH,
						(int)ZEQ_AI_TeamGet(entity)==winnerTeam);
			}

			/*
			 * Una victoria de partida permanece más tiempo en pantalla
			 * que una victoria de ronda normal. Esto permite leer el
			 * resultado final antes de reiniciar el marcador.
			 */
			matchDelaySeconds = g_ascendantMatchDelay.integer;
			if ( matchDelaySeconds < 30 ) {
				matchDelaySeconds = 30;
			} else if ( matchDelaySeconds > 60 ) {
				matchDelaySeconds = 60;
			}
			zeqAIRoundFinishTime =
				level.time + matchDelaySeconds * 1000;

			Com_sprintf(
				message,
				sizeof( message ),
				"TEAM %s WINS THE MATCH / EQUIPO %s GANA LA PARTIDA",
				ZEQ_AI_TeamName( (zeqAITeam_t)winnerTeam ),
				ZEQ_AI_TeamName( (zeqAITeam_t)winnerTeam )
			);
		} else {
			Com_sprintf(
				message,
				sizeof( message ),
				"TEAM %s WINS / EQUIPO %s GANA",
				ZEQ_AI_TeamName( (zeqAITeam_t)winnerTeam ),
				ZEQ_AI_TeamName( (zeqAITeam_t)winnerTeam )
			);
		}
	} else {
		zeqAIRoundLastWinner = ZEQ_AI_TEAM_FREE;
		Q_strncpyz(
			message,
			"DRAW / EMPATE",
			sizeof( message )
		);
	}

	zeqAIRoundMVPClient = -1;
	zeqAIRoundMVPKills = 0;
	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		if (
			zeqAIRoundParticipant[clientNum]
			&& zeqAIRoundKills[clientNum] > zeqAIRoundMVPKills
		) {
			zeqAIRoundMVPClient = clientNum;
			zeqAIRoundMVPKills = zeqAIRoundKills[clientNum];
		}
	}

	/*
	 * Al concluir la partida, elegir al jugador más valioso usando todas
	 * las rondas: más bajas, luego más asistencias y finalmente menos
	 * muertes. Durante una ronda normal se conserva el MVP de esa ronda.
	 */
	if ( zeqAIRoundMatchWinner != ZEQ_AI_TEAM_FREE ) {
		zeqAIMatchMVPClient = -1;
		zeqAIMatchMVPKills = -1;
		zeqAIMatchMVPDeaths = 0;
		zeqAIMatchMVPAssists = 0;

		for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
			if (
				!zeqAIRoundParticipant[clientNum]
				|| !g_entities[clientNum].inuse
				|| !g_entities[clientNum].client
				|| g_entities[clientNum].client->pers.connected
					!= CON_CONNECTED
			) {
				continue;
			}

			if (
				zeqAIRoundKills[clientNum]
					> zeqAIMatchMVPKills
				|| (
					zeqAIRoundKills[clientNum]
						== zeqAIMatchMVPKills
					&& zeqAIRoundAssists[clientNum]
						> zeqAIMatchMVPAssists
				)
				|| (
					zeqAIRoundKills[clientNum]
						== zeqAIMatchMVPKills
					&& zeqAIRoundAssists[clientNum]
						== zeqAIMatchMVPAssists
					&& zeqAIRoundDeaths[clientNum]
						< zeqAIMatchMVPDeaths
				)
			) {
				zeqAIMatchMVPClient = clientNum;
				zeqAIMatchMVPKills = zeqAIRoundKills[clientNum];
				zeqAIMatchMVPDeaths = zeqAIRoundDeaths[clientNum];
				zeqAIMatchMVPAssists = zeqAIRoundAssists[clientNum];
			}
		}
	}

	ZEQ_AI_RoundsAnnounce( message );
	ZEQ_AI_RoundsPublishState();
}


static int ZEQ_AI_TeamClientIndex(
	const gentity_t *entity
) {
	int clientNum;

	if ( !entity || !entity->client ) {
		return -1;
	}

	clientNum = (int)( entity - g_entities );

	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
		return -1;
	}

	return clientNum;
}


static qboolean ZEQ_AI_TeamParse(
	const char *teamName,
	zeqAITeam_t *team
) {
	int duoIndex;
	const char *duoName;
	if ( !team ) {
		return qfalse;
	}

	if (
		!teamName
		|| !teamName[0]
		|| !Q_stricmp( teamName, "free" )
		|| !Q_stricmp( teamName, "libre" )
		|| !Q_stricmp( teamName, "none" )
		|| !Q_stricmp( teamName, "ninguno" )
	) {
		*team = ZEQ_AI_TEAM_FREE;
		return qtrue;
	}

	duoName = teamName;
	if ( !Q_stricmpn( duoName, "team_", 5 ) ) {
		duoName += 5;
	} else if ( !Q_stricmpn( duoName, "team", 4 ) ) {
		duoName += 4;
	}
	if ((duoName[0]=='a'||duoName[0]=='A') && duoName[1]>='a' && duoName[1]<='f' && !duoName[2]){
        *team=(zeqAITeam_t)(ZEQ_AI_DUO_TEAM_FIRST+26+duoName[1]-'a');return qtrue;
    }
	if ( duoName[0] && !duoName[1] ) {
		duoIndex = duoName[0] >= 'a' && duoName[0] <= 'z'
			? duoName[0] - 'a'
			: duoName[0] >= 'A' && duoName[0] <= 'Z'
			? duoName[0] - 'A' : -1;
		if ( duoIndex >= 0 && duoIndex < ZEQ_AI_DUO_TEAM_COUNT ) {
			*team = (zeqAITeam_t)( ZEQ_AI_DUO_TEAM_FIRST + duoIndex );
			return qtrue;
		}
	}

	if (
		!Q_stricmp( teamName, "red" )
		|| !Q_stricmp( teamName, "rojo" )
		|| !Q_stricmp( teamName, "enemy" )
		|| !Q_stricmp( teamName, "enemigo" )
	) {
		*team = ZEQ_AI_TEAM_RED;
		return qtrue;
	}

	if (
		!Q_stricmp( teamName, "blue" )
		|| !Q_stricmp( teamName, "azul" )
		|| !Q_stricmp( teamName, "ally" )
		|| !Q_stricmp( teamName, "aliado" )
	) {
		*team = ZEQ_AI_TEAM_BLUE;
		return qtrue;
	}

	if (
		!Q_stricmp( teamName, "green" )
		|| !Q_stricmp( teamName, "verde" )
	) {
		*team = ZEQ_AI_TEAM_GREEN;
		return qtrue;
	}

	return qfalse;
}


const char *ZEQ_AI_TeamName(
	zeqAITeam_t team
) {
	static const char *duoNames[ZEQ_AI_DUO_TEAM_COUNT] = {
		"team_a", "team_b", "team_c", "team_d",
		"team_e", "team_f", "team_g", "team_h",
        "team_i", "team_j", "team_k", "team_l", "team_m", "team_n", "team_o", "team_p", "team_q", "team_r", "team_s", "team_t", "team_u", "team_v", "team_w", "team_x", "team_y", "team_z", "team_aa", "team_ab", "team_ac", "team_ad", "team_ae", "team_af"
	};
	if ( ZEQ_AI_IsDuoTeam( team ) ) {
		return duoNames[(int)team - (int)ZEQ_AI_DUO_TEAM_FIRST];
	}
	switch ( team ) {
		case ZEQ_AI_TEAM_RED:
			return "red";

		case ZEQ_AI_TEAM_BLUE:
			return "blue";

		case ZEQ_AI_TEAM_GREEN:
			return "green";

		case ZEQ_AI_TEAM_FREE:
		default:
			return "free";
	}
}


static int ZEQ_AI_PowerTeamCount( void ) {
	int count;
	int connected;
	int clientNum;
	count = g_ascendantPowerTournamentTeams.integer;
	if ( count <= 0 ) {
		connected = 0;
		for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
			if ( g_entities[clientNum].inuse && g_entities[clientNum].client
				&& g_entities[clientNum].client->pers.connected != CON_DISCONNECTED ) {
				connected++;
			}
		}
		/* The series uses eight teams of ten; scale toward ten fighters per
		 * team, respecting Ascendant's 64 connected-client ceiling. */
		count = ( connected + 9 ) / 10;
	}
	if ( count < 2 ) count = 2;
	if ( count > ZEQ_AI_POWER_TEAM_MAX ) count = ZEQ_AI_POWER_TEAM_MAX;
	/* Keep the roster's team IDs valid if players disconnect mid-match. */
	if ( count > zeqAIPowerTeamCount ) zeqAIPowerTeamCount = count;
	return zeqAIPowerTeamCount;
}


static qboolean ZEQ_AI_IsPowerTeam( zeqAITeam_t team ) {
	int index;
	index = (int)team - (int)ZEQ_AI_DUO_TEAM_FIRST;
	return index >= 0 && index < ZEQ_AI_PowerTeamCount();
}


static zeqAITeam_t ZEQ_AI_PowerAutoTeam( int clientNum ) {
	int populations[ZEQ_AI_POWER_TEAM_MAX];
	int otherClient;
	int teamCount;
	int teamIndex;
	int selected;
	gentity_t *candidate;

	memset( populations, 0, sizeof( populations ) );
	teamCount = ZEQ_AI_PowerTeamCount();
	for ( otherClient = 0; otherClient < level.maxclients; otherClient++ ) {
		if ( otherClient == clientNum ) continue;
		candidate = &g_entities[otherClient];
		if ( !candidate->inuse || !candidate->client
			|| candidate->client->pers.connected == CON_DISCONNECTED
			|| !zeqAITeamInitialized[otherClient] ) continue;
		teamIndex = (int)zeqAITeamByClient[otherClient] - (int)ZEQ_AI_DUO_TEAM_FIRST;
		if ( teamIndex >= 0 && teamIndex < teamCount ) populations[teamIndex]++;
	}
	selected = 0;
	for ( teamIndex = 1; teamIndex < teamCount; teamIndex++ ) {
		if ( populations[teamIndex] < populations[selected] ) selected = teamIndex;
	}
	return (zeqAITeam_t)( ZEQ_AI_DUO_TEAM_FIRST + selected );
}


void ZEQ_AI_TeamSyncClient(
	int clientNum,
	char *userinfo
) {
	zeqAITeam_t team;
	const char *teamName;
	int populations[4];
	int otherClient;
	int otherTeam;

	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
		return;
	}

	teamName = userinfo
		? Info_ValueForKey( userinfo, "ai_team" )
		: "";

	if ( !ZEQ_AI_TeamParse( teamName, &team ) ) {
		team = ZEQ_AI_TEAM_FREE;
	}
	if (
		( g_ascendantBattleRoyale.integer
			&& !g_ascendantBattleRoyaleDuos.integer
			&& !g_ascendantPowerTournament.integer )
		|| ( !g_ascendantBattleRoyale.integer
			&& !g_ascendantRounds.integer
			&& g_gametype.integer != GT_STRUGGLE )
	) {
		team = ZEQ_AI_TEAM_FREE;
	}
	if ( g_ascendantRounds.integer && g_ascendantTeamDuel.integer
		&& team == ZEQ_AI_TEAM_GREEN ) {
		team = ZEQ_AI_TEAM_FREE;
	}
	if ( g_ascendantPowerTournament.integer && !ZEQ_AI_IsPowerTeam( team ) ) {
		team = ZEQ_AI_PowerAutoTeam( clientNum );
	} else if ( g_ascendantBattleRoyaleDuos.integer && !ZEQ_AI_IsDuoTeam( team ) ) {
		team = ( g_entities[clientNum].inuse
			&& ( g_entities[clientNum].r.svFlags & SVF_BOT ) )
			? ZEQ_AI_DuoAutoTeam( clientNum )
			: ZEQ_AI_TEAM_FREE;
	}

	/* Bots may never occupy an invalid slot in Team Rounds. */
	if (
		g_ascendantRounds.integer
		&& g_entities[clientNum].inuse
		&& ( g_entities[clientNum].r.svFlags & SVF_BOT )
		&& ( team < ZEQ_AI_TEAM_RED || team > ZEQ_AI_TEAM_GREEN )
	) {
		memset( populations, 0, sizeof( populations ) );
		for ( otherClient = 0; otherClient < level.maxclients; otherClient++ ) {
			if ( otherClient == clientNum || !zeqAITeamInitialized[otherClient] ) continue;
			otherTeam = (int)zeqAITeamByClient[otherClient];
			if ( otherTeam >= ZEQ_AI_TEAM_RED && otherTeam <= ZEQ_AI_TEAM_GREEN ) {
				populations[otherTeam]++;
			}
		}
		team = ZEQ_AI_TEAM_RED;
		if ( populations[ZEQ_AI_TEAM_BLUE] < populations[team] ) team = ZEQ_AI_TEAM_BLUE;
		if ( !g_ascendantTeamDuel.integer
			&& populations[ZEQ_AI_TEAM_GREEN] < populations[team] )
			team = ZEQ_AI_TEAM_GREEN;
	} else if (
		g_ascendantRounds.integer
		&& ( team < ZEQ_AI_TEAM_RED || team > ZEQ_AI_TEAM_GREEN )
	) {
		team = ZEQ_AI_TEAM_FREE;
	}
	if ( ZEQ_AI_ReplacementValid( clientNum ) ) {
		team = zeqAIReplacementTeam[clientNum];
	}

	zeqAITeamByClient[clientNum] = team;
	zeqAITeamInitialized[clientNum] = qtrue;
	if ( userinfo && Q_stricmp( teamName, ZEQ_AI_TeamName( team ) ) ) {
		Info_SetValueForKey( userinfo, "ai_team", ZEQ_AI_TeamName( team ) );
		trap_SetUserinfo( clientNum, userinfo );
	}
}


void ZEQ_AI_TeamClearClient( int clientNum ) {
	qboolean preserveSlot;

	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
		return;
	}
	zeqAIStruggleDeathHandled[clientNum] = qfalse;
	zeqAIStruggleRespawnAt[clientNum] = 0;
	zeqAIStruggleSpectateAt[clientNum] = 0;
	zeqAIStruggleSpectating[clientNum] = qfalse;
	preserveSlot =
		( g_ascendantRounds.integer || g_ascendantBattleRoyale.integer )
		&& zeqAIRoundActive
		&& zeqAIRoundFinishTime <= 0
		&& zeqAIRoundParticipant[clientNum]
		&& g_entities[clientNum].client
		&& g_entities[clientNum].client->pers.connected
			!= CON_DISCONNECTED;
	if ( preserveSlot ) {
		zeqAIReplacementPending[clientNum] = qtrue;
		zeqAIReplacementExpires[clientNum] =
			level.time + ZEQ_AI_REPLACEMENT_LIFETIME;
		zeqAIReplacementProtectUntil[clientNum] =
			level.time + ZEQ_AI_REPLACEMENT_FINISH_GUARD;
		zeqAIReplacementTeam[clientNum] = zeqAITeamByClient[clientNum];
		zeqAIReplacementParticipant[clientNum] =
			zeqAIRoundParticipant[clientNum];
		zeqAIReplacementEliminated[clientNum] =
			zeqAIRoundEliminated[clientNum];
		zeqAIReplacementAutoSpectator[clientNum] =
			zeqAIRoundAutoSpectator[clientNum];
		zeqAIReplacementWaiting[clientNum] =
			zeqAIRoundWaitingForNext[clientNum];
		zeqAIReplacementKills[clientNum] = zeqAIRoundKills[clientNum];
		zeqAIReplacementDeaths[clientNum] = zeqAIRoundDeaths[clientNum];
		zeqAIReplacementAssists[clientNum] = zeqAIRoundAssists[clientNum];
		memcpy(
			zeqAIReplacementDamageSources[clientNum],
			zeqAIRoundDamageSources[clientNum],
			sizeof( zeqAIReplacementDamageSources[clientNum] )
		);
		Q_strncpyz(
			zeqAIReplacementIdentity[clientNum],
			zeqAIRoundSlotIdentity[clientNum],
			sizeof( zeqAIReplacementIdentity[clientNum] )
		);
		zeqAIReplacementTeamChoicePending[clientNum] =
			zeqAIRoundTeamChoicePending[clientNum];
		zeqAIReplacementTeamChoiceDeadline[clientNum] =
			zeqAIRoundTeamChoiceDeadline[clientNum];
	} else {
		zeqAIReplacementPending[clientNum] = qfalse;
		zeqAIReplacementIdentity[clientNum][0] = '\0';
		zeqAIReplacementTeamChoicePending[clientNum] = qfalse;
		zeqAIReplacementTeamChoiceDeadline[clientNum] = 0;
	}

	zeqAITeamByClient[clientNum] = ZEQ_AI_TEAM_FREE;
	zeqAITeamInitialized[clientNum] = qfalse;
	zeqAIRoundParticipant[clientNum] = qfalse;
	zeqAIRoundEliminated[clientNum] = qfalse;
	zeqAIRoundAutoSpectator[clientNum] = qfalse;
	zeqAIRoundSpectatorDelayUntil[clientNum] = 0;
	zeqAIRoundSelectionPrepared[clientNum] = qfalse;
	zeqAIRoundWaitingForNext[clientNum] = qfalse;
	zeqAIRoundSlotIdentity[clientNum][0] = '\0';
	zeqAIRoundTeamChoicePending[clientNum] = qfalse;
	zeqAIRoundTeamChoiceDeadline[clientNum] = 0;
	zeqAIRoundKills[clientNum] = 0;
	zeqAIRoundDeaths[clientNum] = 0;
	zeqAIRoundAssists[clientNum] = 0;
	memset(
		zeqAIRoundDamageSources[clientNum],
		0,
		sizeof( zeqAIRoundDamageSources[clientNum] )
	);
}


qboolean ZEQ_AI_RoundsClaimReplacementSlot( gentity_t *entity ) {
	char userinfo[MAX_INFO_STRING];
	char identity[ZEQ_AI_ROUND_IDENTITY_SIZE];
	int clientNum;
	qboolean isBot;
	qboolean sameOwner;
	qboolean newHumanChoice;
	qboolean blockedHuman;
	qboolean blockedByPriorEntry;

	clientNum = ZEQ_AI_TeamClientIndex( entity );
	if ( clientNum < 0 || !ZEQ_AI_ReplacementValid( clientNum ) ) {
		return qfalse;
	}
	isBot = ( entity->r.svFlags & SVF_BOT ) ? qtrue : qfalse;
	identity[0] = '\0';
	if ( !isBot ) {
		ZEQ_AI_RoundsClientIdentity( entity, identity, sizeof( identity ) );
	}
	sameOwner =
		!isBot
		&& identity[0]
		&& zeqAIReplacementIdentity[clientNum][0]
		&& !Q_stricmp( identity, zeqAIReplacementIdentity[clientNum] );
	newHumanChoice = qfalse;
	blockedHuman = qfalse;
	blockedByPriorEntry = qfalse;

	zeqAITeamByClient[clientNum] = zeqAIReplacementTeam[clientNum];
	zeqAITeamInitialized[clientNum] = qtrue;
	zeqAIRoundParticipant[clientNum] =
		zeqAIReplacementParticipant[clientNum];
	zeqAIRoundEliminated[clientNum] =
		zeqAIReplacementEliminated[clientNum];
	zeqAIRoundAutoSpectator[clientNum] =
		zeqAIReplacementAutoSpectator[clientNum];
	zeqAIRoundWaitingForNext[clientNum] =
		zeqAIReplacementWaiting[clientNum];
	zeqAIRoundSelectionPrepared[clientNum] = qtrue;
	Q_strncpyz(
		zeqAIRoundSlotIdentity[clientNum],
		zeqAIReplacementIdentity[clientNum],
		sizeof( zeqAIRoundSlotIdentity[clientNum] )
	);
	zeqAIRoundTeamChoicePending[clientNum] =
		zeqAIReplacementTeamChoicePending[clientNum];
	zeqAIRoundTeamChoiceDeadline[clientNum] =
		zeqAIReplacementTeamChoiceDeadline[clientNum];
	zeqAIRoundKills[clientNum] = zeqAIReplacementKills[clientNum];
	zeqAIRoundDeaths[clientNum] = zeqAIReplacementDeaths[clientNum];
	zeqAIRoundAssists[clientNum] = zeqAIReplacementAssists[clientNum];
	memcpy(
		zeqAIRoundDamageSources[clientNum],
		zeqAIReplacementDamageSources[clientNum],
		sizeof( zeqAIRoundDamageSources[clientNum] )
	);

	if ( g_ascendantRounds.integer && !isBot && !sameOwner ) {
		blockedByPriorEntry = ZEQ_AI_RoundsIdentitySeen( identity );
		if ( ZEQ_AI_RoundsLateJoinOpen() && !blockedByPriorEntry ) {
			/* Reserve the bot's live place until this newcomer chooses a team. */
			newHumanChoice = qtrue;
			zeqAIRoundParticipant[clientNum] = qtrue;
			zeqAIRoundEliminated[clientNum] = qfalse;
			zeqAIRoundAutoSpectator[clientNum] = qfalse;
			zeqAIRoundWaitingForNext[clientNum] = qfalse;
			zeqAIRoundTeamChoicePending[clientNum] = qtrue;
			zeqAIRoundTeamChoiceDeadline[clientNum] = level.time + 15000;
			zeqAIRoundKills[clientNum] = 0;
			zeqAIRoundDeaths[clientNum] = 0;
			zeqAIRoundAssists[clientNum] = 0;
			memset(
				zeqAIRoundDamageSources[clientNum],
				0,
				sizeof( zeqAIRoundDamageSources[clientNum] )
			);
			Q_strncpyz(
				zeqAIRoundSlotIdentity[clientNum],
				identity,
				sizeof( zeqAIRoundSlotIdentity[clientNum] )
			);
			ZEQ_AI_RoundsRememberIdentity( identity );
		} else {
			blockedHuman = qtrue;
			zeqAIRoundParticipant[clientNum] = qfalse;
			zeqAIRoundEliminated[clientNum] = qfalse;
			zeqAIRoundAutoSpectator[clientNum] = qfalse;
			zeqAIRoundWaitingForNext[clientNum] = qtrue;
			zeqAIRoundTeamChoicePending[clientNum] = qfalse;
			zeqAIRoundTeamChoiceDeadline[clientNum] = 0;
		}
	} else if ( isBot ) {
		/* A refill bot immediately continues the preserved competitive slot. */
		zeqAIRoundTeamChoicePending[clientNum] = qfalse;
		zeqAIRoundTeamChoiceDeadline[clientNum] = 0;
	}

	trap_GetUserinfo( clientNum, userinfo, sizeof( userinfo ) );
	Info_SetValueForKey(
		userinfo,
		"ai_team",
		ZEQ_AI_TeamName( zeqAITeamByClient[clientNum] )
	);
	trap_SetUserinfo( clientNum, userinfo );

	if ( newHumanChoice || blockedHuman || zeqAIRoundTeamChoicePending[clientNum] ) {
		entity->client->sess.sessionTeam = TEAM_SPECTATOR;
		entity->client->sess.spectatorState = SPECTATOR_FREE;
		entity->client->sess.spectatorClient = -1;
		entity->client->ps.persistant[PERS_TEAM] = TEAM_SPECTATOR;
		zeqAIRoundAutoSpectator[clientNum] = qfalse;
	} else if (
		zeqAIRoundParticipant[clientNum]
		&& !zeqAIRoundEliminated[clientNum]
	) {
		entity->client->sess.sessionTeam = TEAM_FREE;
		entity->client->sess.spectatorState = SPECTATOR_NOT;
		entity->client->sess.spectatorClient = -1;
		entity->client->ps.persistant[PERS_TEAM] = TEAM_FREE;
		entity->client->ps.pm_flags &= ~PMF_FOLLOW;
		zeqAIRoundAutoSpectator[clientNum] = qfalse;
		zeqAIRoundSpectatorDelayUntil[clientNum] = 0;
	} else {
		entity->client->sess.sessionTeam = TEAM_SPECTATOR;
		entity->client->sess.spectatorState = SPECTATOR_FREE;
		entity->client->sess.spectatorClient = -1;
		entity->client->ps.persistant[PERS_TEAM] = TEAM_SPECTATOR;
		zeqAIRoundAutoSpectator[clientNum] = qtrue;
	}

	zeqAIReplacementPending[clientNum] = qfalse;
	if ( newHumanChoice || zeqAIRoundTeamChoicePending[clientNum] ) {
		trap_SendServerCommand(
			clientNum,
			"cp \"CHOOSE A TEAM - 15 SECONDS / ELIGE UN EQUIPO - 15 SEGUNDOS\""
		);
		trap_SendServerCommand( clientNum, "asc_teamselect" );
	} else if ( blockedHuman ) {
		trap_SendServerCommand(
			clientNum,
			blockedByPriorEntry
				? "cp \"YOU ALREADY PLAYED THIS ROUND - WAIT / YA JUGASTE ESTA RONDA - ESPERA\""
				: "cp \"LATE JOIN CLOSED - WAIT FOR NEXT ROUND / INGRESO CERRADO - ESPERA LA PROXIMA RONDA\""
		);
		trap_SendServerCommand( clientNum, "asc_teamselect" );
	}
	ZEQ_AI_RoundsPublishState();
	if ( g_ascendantBattleRoyale.integer ) {
		ZEQ_AI_BattleRoyalePublishState();
	}
	return qtrue;
}


zeqAITeam_t ZEQ_AI_TeamGet(
	const gentity_t *entity
) {
	char userinfo[MAX_INFO_STRING];
	int clientNum;

	clientNum = ZEQ_AI_TeamClientIndex( entity );

	if ( clientNum < 0 ) {
		return ZEQ_AI_TEAM_FREE;
	}

	if ( !zeqAITeamInitialized[clientNum] ) {
		trap_GetUserinfo(
			clientNum,
			userinfo,
			sizeof( userinfo )
		);

		ZEQ_AI_TeamSyncClient(
			clientNum,
			userinfo
		);
	}

	return zeqAITeamByClient[clientNum];
}


/*
 * Comprueba el equilibrio usando todos los jugadores ya asignados,
 * incluidos quienes esperan la ronda siguiente. Solo se aplica a la
 * eleccion de humanos; el anfitrion conserva libertad para preparar
 * combates asimetricos con bots.
 */
static qboolean ZEQ_AI_TeamWouldUnbalance(
	int changingClientNum,
	zeqAITeam_t requestedTeam
) {
	int population[4];
	int clientNum;
	int team;
	int representedTeams;
	int minimumPopulation;
	int maximumPopulation;
	gentity_t *candidate;

	if (
		!g_ascendantTeamBalance.integer
		|| requestedTeam < ZEQ_AI_TEAM_RED
		|| requestedTeam > ZEQ_AI_TEAM_GREEN
	) {
		return qfalse;
	}

	memset( population, 0, sizeof( population ) );

	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		if ( clientNum == changingClientNum ) {
			continue;
		}

		candidate = &g_entities[clientNum];
		if (
			!candidate->inuse
			|| !candidate->client
			|| candidate->client->pers.connected == CON_DISCONNECTED
		) {
			continue;
		}

		team = (int)ZEQ_AI_TeamGet( candidate );
		if ( team >= ZEQ_AI_TEAM_RED && team <= ZEQ_AI_TEAM_GREEN ) {
			population[team]++;
		}
	}

	population[(int)requestedTeam]++;
	representedTeams = 0;
	minimumPopulation = MAX_CLIENTS + 1;
	maximumPopulation = 0;

	for ( team = ZEQ_AI_TEAM_RED; team <= ZEQ_AI_TEAM_GREEN; team++ ) {
		if ( population[team] <= 0 ) {
			continue;
		}

		representedTeams++;
		if ( population[team] < minimumPopulation ) {
			minimumPopulation = population[team];
		}
		if ( population[team] > maximumPopulation ) {
			maximumPopulation = population[team];
		}
	}

	/* Si ya hay alguien, el siguiente jugador debe abrir otro equipo. */
	if ( representedTeams < 2 ) {
		return population[(int)requestedTeam] > 1;
	}

	return
		population[(int)requestedTeam] == maximumPopulation
		&& maximumPopulation - minimumPopulation > 1;
}


static int ZEQ_AI_DuoTeamPopulation(
	zeqAITeam_t team,
	int ignoreClient,
	int *humans,
	int *firstBot
) {
	int clientNum;
	int population;
	gentity_t *candidate;

	population = 0;
	if ( humans ) *humans = 0;
	if ( firstBot ) *firstBot = -1;
	for ( clientNum = 0; clientNum < level.maxclients; clientNum++ ) {
		if ( clientNum == ignoreClient ) continue;
		candidate = &g_entities[clientNum];
		if ( !candidate->inuse || !candidate->client
			|| candidate->client->pers.connected == CON_DISCONNECTED
			|| ZEQ_AI_TeamGet( candidate ) != team ) {
			continue;
		}
		population++;
		if ( candidate->r.svFlags & SVF_BOT ) {
			if ( firstBot && *firstBot < 0 ) *firstBot = clientNum;
		} else if ( humans ) {
			( *humans )++;
		}
	}
	return population;
}


static zeqAITeam_t ZEQ_AI_DuoAutoTeam( int clientNum ) {
	int teamIndex;
	int population;
	int humans;
	int bestScore;
	int score;
	zeqAITeam_t team;
	zeqAITeam_t best;

	best = ZEQ_AI_TEAM_FREE;
	bestScore = 999;
	for ( teamIndex = 0; teamIndex < (int)Com_Clamp(2,ZEQ_AI_DUO_TEAM_COUNT,(level.maxclients+1)/2); teamIndex++ ) {
		team = (zeqAITeam_t)( ZEQ_AI_DUO_TEAM_FIRST + teamIndex );
		population = ZEQ_AI_DuoTeamPopulation( team, clientNum, &humans, NULL );
		if ( population >= 2 ) continue;
		/* Complete a human duo first, then use the emptiest available team. */
		score = ZEQ_AI_ServerLobbyTarget()<4 ? population*ZEQ_AI_DUO_TEAM_COUNT : (population == 1 ? 0 : ZEQ_AI_DUO_TEAM_COUNT);
		score += ( teamIndex + level.time / 1000 ) % ZEQ_AI_DUO_TEAM_COUNT;
		if ( score < bestScore ) {
			bestScore = score;
			best = team;
		}
	}
	return best;
}


static void ZEQ_AI_DuoAssignDirect( int clientNum, zeqAITeam_t team ) {
	char userinfo[MAX_INFO_STRING];
	if ( clientNum < 0 || clientNum >= level.maxclients ) return;
	zeqAITeamByClient[clientNum] = team;
	zeqAITeamInitialized[clientNum] = qtrue;
	trap_GetUserinfo( clientNum, userinfo, sizeof( userinfo ) );
	Info_SetValueForKey( userinfo, "ai_team", ZEQ_AI_TeamName( team ) );
	trap_SetUserinfo( clientNum, userinfo );
	ClientUserinfoChanged( clientNum );
}


qboolean ZEQ_AI_TeamSet(
	gentity_t *entity,
	const char *teamName
) {
	char userinfo[MAX_INFO_STRING];
	char identity[ZEQ_AI_ROUND_IDENTITY_SIZE];
	zeqAITeam_t team;
	zeqAITeam_t currentTeam;
	int clientNum;
	int autoIndex;
	int autoHumans;
	int autoBot;
	qboolean pendingTeamChoice;
	qboolean identitySeen;

	clientNum = ZEQ_AI_TeamClientIndex( entity );

	if ( clientNum < 0 ) {
		return qfalse;
	}
	if ( ( g_ascendantRounds.integer
			|| ( g_gametype.integer == GT_STRUGGLE
				&& !g_ascendantPowerTournament.integer ) )
		&& ( !Q_stricmp( teamName, "auto" )
			|| !Q_stricmp( teamName, "automatic" ) ) ) {
		int population[4];
		int otherClient;
		int otherTeam;
		gentity_t *other;
		memset( population, 0, sizeof( population ) );
		for ( otherClient = 0; otherClient < level.maxclients; otherClient++ ) {
			if ( otherClient == clientNum ) continue;
			other = &g_entities[otherClient];
			if ( !other->inuse || !other->client
				|| other->client->pers.connected == CON_DISCONNECTED ) continue;
			otherTeam = (int)ZEQ_AI_TeamGet( other );
			if ( otherTeam >= ZEQ_AI_TEAM_RED
				&& otherTeam <= ( g_ascendantTeamDuel.integer
					? ZEQ_AI_TEAM_BLUE : ZEQ_AI_TEAM_GREEN ) ) {
				population[otherTeam]++;
			}
		}
		team = ZEQ_AI_TEAM_RED;
		if ( population[ZEQ_AI_TEAM_BLUE] < population[team] )
			team = ZEQ_AI_TEAM_BLUE;
		if ( !g_ascendantTeamDuel.integer
			&& population[ZEQ_AI_TEAM_GREEN] < population[team] )
			team = ZEQ_AI_TEAM_GREEN;
	} else if ( g_ascendantPowerTournament.integer
		&& ( !Q_stricmp( teamName, "auto" ) || !Q_stricmp( teamName, "automatic" ) ) ) {
		team = ZEQ_AI_PowerAutoTeam( clientNum );
		if ( team == ZEQ_AI_TEAM_FREE ) return qtrue;
	} else if ( g_ascendantBattleRoyaleDuos.integer
		&& ( !Q_stricmp( teamName, "auto" ) || !Q_stricmp( teamName, "automatic" ) ) ) {
		team = ZEQ_AI_DuoAutoTeam( clientNum );
		if ( team == ZEQ_AI_TEAM_FREE && !( entity->r.svFlags & SVF_BOT ) ) {
			for ( autoIndex = 0; autoIndex < ZEQ_AI_DUO_TEAM_COUNT; autoIndex++ ) {
				team = (zeqAITeam_t)( ZEQ_AI_DUO_TEAM_FIRST + autoIndex );
				ZEQ_AI_DuoTeamPopulation( team, clientNum, &autoHumans, &autoBot );
				if ( autoHumans < 2 && autoBot >= 0 ) break;
				team = ZEQ_AI_TEAM_FREE;
			}
		}
		if ( team == ZEQ_AI_TEAM_FREE ) {
			trap_SendServerCommand( clientNum, "cp \"ALL DUOS FULL / TODOS LOS DUOS ESTAN LLENOS\"" );
			return qtrue;
		}
	} else if ( !ZEQ_AI_TeamParse( teamName, &team ) ) {
		return qfalse;
	}
	if ( g_ascendantRounds.integer && g_ascendantTeamDuel.integer
		&& team == ZEQ_AI_TEAM_GREEN ) return qfalse;

	currentTeam = ZEQ_AI_TeamGet( entity );
	pendingTeamChoice = zeqAIRoundTeamChoicePending[clientNum];
	if (
		pendingTeamChoice
		&& zeqAIRoundTeamChoiceDeadline[clientNum] > 0
		&& level.time > zeqAIRoundTeamChoiceDeadline[clientNum]
	) {
		pendingTeamChoice = qfalse;
		zeqAIRoundTeamChoicePending[clientNum] = qfalse;
		zeqAIRoundTeamChoiceDeadline[clientNum] = 0;
	}
	if ( g_ascendantBattleRoyale.integer
		&& !g_ascendantBattleRoyaleDuos.integer
		&& !g_ascendantPowerTournament.integer ) {
		team = ZEQ_AI_TEAM_FREE;
	}
	if ( g_ascendantPowerTournament.integer && !ZEQ_AI_IsPowerTeam( team ) ) {
		if ( entity->r.svFlags & SVF_BOT ) {
			team = ZEQ_AI_PowerAutoTeam( clientNum );
		} else {
			return qfalse;
		}
	}
	if ( g_ascendantBattleRoyaleDuos.integer && !ZEQ_AI_IsDuoTeam( team ) ) {
		if ( entity->r.svFlags & SVF_BOT ) {
			team = ZEQ_AI_DuoAutoTeam( clientNum );
		} else {
			return qfalse;
		}
	}
	if ( g_ascendantBattleRoyaleDuos.integer && team == ZEQ_AI_TEAM_FREE ) {
		return qfalse;
	}

	if (
		( g_ascendantRounds.integer || g_ascendantBattleRoyaleDuos.integer
			|| g_ascendantPowerTournament.integer )
		&& ( entity->r.svFlags & SVF_BOT )
		&& team == ZEQ_AI_TEAM_FREE
	) {
		team = currentTeam != ZEQ_AI_TEAM_FREE
			? currentTeam
			: ZEQ_AI_TEAM_RED;
	}

	if ( g_ascendantBattleRoyaleDuos.integer && team != currentTeam ) {
		int population;
		int humans;
		int botClient;
		zeqAITeam_t replacement;

		if ( !( entity->r.svFlags & SVF_BOT )
			&& zeqAIDuoTeamChangeUntil[clientNum] > level.time ) {
			trap_SendServerCommand( clientNum, "cp \"WAIT BEFORE SWITCHING TEAM / ESPERA ANTES DE CAMBIAR DE EQUIPO\"" );
			return qtrue;
		}
		population = ZEQ_AI_DuoTeamPopulation( team, clientNum, &humans, &botClient );
		if ( population >= 2 ) {
			if ( !( entity->r.svFlags & SVF_BOT ) && humans < 2 && botClient >= 0 ) {
				replacement = ZEQ_AI_DuoAutoTeam( botClient );
				if ( replacement != ZEQ_AI_TEAM_FREE && replacement != team ) {
					ZEQ_AI_DuoAssignDirect( botClient, replacement );
				} else {
					trap_DropClient( botClient, "Human player has priority" );
				}
			} else {
				trap_SendServerCommand( clientNum, "cp \"TEAM FULL / EQUIPO LLENO\"" );
				return qtrue;
			}
		}
		if ( !( entity->r.svFlags & SVF_BOT ) ) {
			zeqAIDuoTeamChangeUntil[clientNum] = level.time + 3000;
		}
	}

	/*
	 * Durante una ronda viva, cambiar de equipo equivaldria a abandonar
	 * el combate sin registrar una eliminacion. Se conserva el equipo
	 * actual hasta la pausa entre rondas.
	 */
	if (
		g_ascendantRounds.integer
		&& !( entity->r.svFlags & SVF_BOT )
		&& team != currentTeam
		&& team != ZEQ_AI_TEAM_FREE
		&& zeqAIRoundActive
		&& zeqAIRoundFinishTime <= 0
		&& zeqAIRoundParticipant[clientNum]
		&& !zeqAIRoundEliminated[clientNum]
		&& !pendingTeamChoice
	) {
		trap_SendServerCommand(
			clientNum,
			"cp \"TEAM LOCKED UNTIL ROUND END / EQUIPO BLOQUEADO HASTA EL FINAL DE LA RONDA\""
		);
		trap_SendServerCommand(
			clientNum,
			"print \"Ascendant: no puedes cambiar de equipo durante una ronda activa. / You cannot switch teams during a live round.\n\""
		);
		return qtrue;
	}

	/* Repetir el equipo actual no debe enviar al jugador a espectador. */
	if (
		g_ascendantRounds.integer
		&& team == currentTeam
		&& zeqAIRoundParticipant[clientNum]
		&& !zeqAIRoundEliminated[clientNum]
		&& !pendingTeamChoice
	) {
		trap_SendServerCommand(
			clientNum,
			va(
				"print \"Ascendant: ya perteneces al equipo %s. / You are already on team %s.\n\"",
				ZEQ_AI_TeamName( team ),
				ZEQ_AI_TeamName( team )
			)
		);
		return qtrue;
	}

	if (
		g_ascendantRounds.integer
		&& !( entity->r.svFlags & SVF_BOT )
		&& team != currentTeam
		&& ZEQ_AI_TeamWouldUnbalance( clientNum, team )
	) {
		trap_SendServerCommand(
			clientNum,
			"cp \"TEAM FULL - CHOOSE ANOTHER / EQUIPO LLENO - ELIGE OTRO\""
		);
		trap_SendServerCommand(
			clientNum,
			"print \"Ascendant: el equilibrado impide unirte a ese equipo. El anfitrion puede usar g_ascendantTeamBalance 0 para permitir equipos asimetricos.\n\""
		);
		return qtrue;
	}

	entity->client->pers.escortLeader=0;
    entity->client->pers.escortSession=0;
    zeqAITeamByClient[clientNum] = team;
	zeqAITeamInitialized[clientNum] = qtrue;

	if (
		g_ascendantBattleRoyale.integer
		&& !( entity->r.svFlags & SVF_BOT )
	) {
		zeqAIRoundSelectionPrepared[clientNum] = qtrue;
		if (
			zeqAIRoundActive
			&& zeqAIRoundFinishTime <= 0
			&& !zeqAIRoundParticipant[clientNum]
		) {
			/* Team choice is still valid during the pre-battle countdown. */
			if ( level.time < zeqAIRoundCountdownUntil ) {
				zeqAIRoundParticipant[clientNum] = qtrue;
				zeqAIRoundEliminated[clientNum] = qfalse;
				zeqAIRoundWaitingForNext[clientNum] = qfalse;
				zeqAIRoundAutoSpectator[clientNum] = qfalse;
				ZEQ_AI_RoundsRestoreParticipant( entity, qtrue );
				trap_SendServerCommand( clientNum, "cp \"JOINED BATTLE\"" );
			} else {
				zeqAIRoundWaitingForNext[clientNum] = qtrue;
				ZEQ_AI_RoundsMakeSpectator( entity, qfalse );
				trap_SendServerCommand( clientNum, "cp \"WAIT FOR NEXT BATTLE\"" );
			}
		} else if ( !zeqAIRoundActive ) {
			zeqAIRoundWaitingForNext[clientNum] = qfalse;
			ZEQ_AI_RoundsRestoreParticipant( entity, qtrue );
		}
	}

	if (
		g_ascendantRounds.integer
		&& !( entity->r.svFlags & SVF_BOT )
	) {
		zeqAIRoundSelectionPrepared[clientNum] = qtrue;
		if ( team == ZEQ_AI_TEAM_FREE ) {
			ZEQ_AI_RoundsSpectate( entity );
			return qtrue;
		}


		identity[0] = '\0';
		ZEQ_AI_RoundsClientIdentity( entity, identity, sizeof( identity ) );
		identitySeen = ZEQ_AI_RoundsIdentitySeen( identity );

		if (
			zeqAIRoundActive
			&& zeqAIRoundFinishTime <= 0
			&& ZEQ_AI_RoundsLateJoinOpen()
			&& ( pendingTeamChoice || !identitySeen )
		) {
			/*
			 * The network slot already displaced (or prevented) one filler bot,
			 * so activating the human here keeps the population stable and does
			 * not restart or respawn the rest of the round.
			 */
			zeqAIRoundParticipant[clientNum] = qtrue;
			zeqAIRoundEliminated[clientNum] = qfalse;
			zeqAIRoundWaitingForNext[clientNum] = qfalse;
			zeqAIRoundAutoSpectator[clientNum] = qfalse;
			zeqAIRoundSpectatorDelayUntil[clientNum] = 0;
			zeqAIRoundTeamChoicePending[clientNum] = qfalse;
			zeqAIRoundTeamChoiceDeadline[clientNum] = 0;
			zeqAIRoundKills[clientNum] = 0;
			zeqAIRoundDeaths[clientNum] = 0;
			zeqAIRoundAssists[clientNum] = 0;
			memset(
				zeqAIRoundDamageSources[clientNum],
				0,
				sizeof( zeqAIRoundDamageSources[clientNum] )
			);
			entity->client->ps.persistant[PERS_SCORE] = 0;
			entity->client->ps.persistant[PERS_KILLED] = 0;
			entity->client->ps.persistant[PERS_ATTACKER] = ENTITYNUM_WORLD;
			Q_strncpyz(
				zeqAIRoundSlotIdentity[clientNum],
				identity,
				sizeof( zeqAIRoundSlotIdentity[clientNum] )
			);
			ZEQ_AI_RoundsRememberIdentity( identity );
			ZEQ_AI_RoundsRestoreParticipant( entity, qtrue );
			trap_SendServerCommand(
				clientNum,
				va(
					"cp \"JOINED TEAM %s - FIGHT / EQUIPO %s - ENTRA A COMBATIR\"",
					ZEQ_AI_TeamName( team ),
					ZEQ_AI_TeamName( team )
				)
			);
		} else {
			zeqAIRoundParticipant[clientNum] = qfalse;
			zeqAIRoundEliminated[clientNum] = qfalse;
			zeqAIRoundWaitingForNext[clientNum] = qtrue;
			zeqAIRoundTeamChoicePending[clientNum] = qfalse;
			zeqAIRoundTeamChoiceDeadline[clientNum] = 0;
			ZEQ_AI_RoundsMakeSpectator( entity, qfalse );
			trap_SendServerCommand(
				clientNum,
				va(
					zeqAIRoundActive && zeqAIRoundFinishTime <= 0 && identitySeen
						? "cp \"TEAM %s SELECTED - ALREADY PLAYED THIS ROUND / EQUIPO %s - YA JUGASTE ESTA RONDA\""
						: "cp \"TEAM %s SELECTED - WAIT FOR NEXT ROUND / EQUIPO %s SELECCIONADO - ESPERA LA PROXIMA RONDA\"",
					ZEQ_AI_TeamName( team ),
					ZEQ_AI_TeamName( team )
				)
			);
		}
	}

	trap_GetUserinfo(
		clientNum,
		userinfo,
		sizeof( userinfo )
	);

	Info_SetValueForKey(
		userinfo,
		"ai_team",
		ZEQ_AI_TeamName( team )
	);

	trap_SetUserinfo( clientNum, userinfo );

	/*
	 * trap_SetUserinfo only stores the new value.  Refresh the public
	 * CS_PLAYERS entry as well so cgame can see the human player's
	 * Ascendant team immediately (bots already arrived with it set).
	 */
	ClientUserinfoChanged( clientNum );
	if ( g_ascendantRounds.integer ) {
		/* A mid-round join changes the live roster even without a score event. */
		ZEQ_AI_RoundsPublishState();
	}

	return qtrue;
}


/* A free pilot can have companions without claiming a color for everyone. */
static gentity_t *ASC_EscortLeader(gentity_t *bot) {
    int i=bot->client->pers.escortLeader-1;
    extern vmCvar_t g_struggleOrders;
    if(i<0 || i>=level.maxclients || !g_struggleOrders.integer || !(bot->r.svFlags&SVF_BOT)
        || g_gametype.integer!=GT_STRUGGLE || g_ascendantRounds.integer
        || g_ascendantTournament.integer || g_ascendantBattleRoyale.integer
        || level.clients[i].pers.connected!=CON_CONNECTED || level.clients[i].sess.sessionTeam==TEAM_SPECTATOR
        || level.clients[i].pers.ascendantAdminSession!=bot->client->pers.escortSession)return bot;
    return &g_entities[i];
}

qboolean ZEQ_AI_AreAllies(
	gentity_t *first,
	gentity_t *second
) {
	zeqAITeam_t firstTeam;
	zeqAITeam_t secondTeam;

	if (
		!first
		|| !first->client
		|| !second
		|| !second->client
		|| first == second
	) {
		return qfalse;
	}
	if ( g_ascendantBattleRoyale.integer ) {
		if ( g_ascendantPowerTournament.integer ) {
			firstTeam = ZEQ_AI_TeamGet( first );
			secondTeam = ZEQ_AI_TeamGet( second );
			return ZEQ_AI_IsPowerTeam( firstTeam ) && firstTeam == secondTeam;
		}
		if ( !g_ascendantBattleRoyaleDuos.integer ) {
			return qfalse;
		}
		firstTeam = ZEQ_AI_TeamGet( first );
		secondTeam = ZEQ_AI_TeamGet( second );
		return ZEQ_AI_IsDuoTeam( firstTeam ) && firstTeam == secondTeam;
	}

    first=ASC_EscortLeader(first);
    second=ASC_EscortLeader(second);
    if(first==second)return qtrue;
	if ( OnSameTeam( first, second ) ) {
		return qtrue;
	}

	firstTeam = ZEQ_AI_TeamGet( first );
	secondTeam = ZEQ_AI_TeamGet( second );

	return
		firstTeam != ZEQ_AI_TEAM_FREE
		&& firstTeam == secondTeam;
}


void ZEQ_AI_TeamPrintRoster(
	gentity_t *viewer
) {
	gentity_t *candidate;
	int viewerClientNum;
	int i;

	if ( !viewer || !viewer->client ) {
		return;
	}

	viewerClientNum = (int)( viewer - g_entities );

	trap_SendServerCommand(
		viewerClientNum,
		"print \"AI teams:\n\""
	);

	for ( i = 0; i < level.maxclients; i++ ) {
		candidate = &g_entities[i];

		if (
			!candidate->inuse
			|| !candidate->client
			|| candidate->client->pers.connected
				== CON_DISCONNECTED
		) {
			continue;
		}

        if ((candidate->r.svFlags & SVF_BOT) && g_gametype.integer==GT_STRUGGLE) {
            gentity_t *leader=NULL;
            zeqAIDialogueOrder_t job=ZEQ_AI_DialogueGetOrder(candidate,&leader);
            if(leader==viewer && (job==ZEQ_AI_DIALOGUE_ORDER_WAIT || job==ZEQ_AI_DIALOGUE_ORDER_FOLLOW)){
                trap_SendServerCommand(viewerClientNum,va("print \"  %d: %s - %s [%s]\n\"",i,
                    candidate->client->pers.netname,ZEQ_AI_TeamName(ZEQ_AI_TeamGet(candidate)),
                    job==ZEQ_AI_DIALOGUE_ORDER_WAIT?"WAIT":"FOLLOW"));
                continue;
            }
        }
		trap_SendServerCommand(
			viewerClientNum,
			va(
				"print \"  %d: %s - %s\n\"",
				i,
				candidate->client->pers.netname,
				ZEQ_AI_TeamName(
					ZEQ_AI_TeamGet( candidate )
				)
			)
		);
	}
}
