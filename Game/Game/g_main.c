/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Quake III Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
//

#include "g_local.h"
#include "zeq_ai_server.h"

level_locals_t	level;

typedef struct {
	vmCvar_t	*vmCvar;
	char		*cvarName;
	char		*defaultString;
	int			cvarFlags;
	int			modificationCount;  // for tracking changes
	qboolean	trackChange;	    // track this variable, and announce if changed
  qboolean teamShader;        // track and if changed, update shader state
} cvarTable_t;

gentity_t		g_entities[MAX_GENTITIES];
gclient_t		g_clients[MAX_CLIENTS];

#if MAPLENSFLARES	// JUHOX: cvars for map lens flares
vmCvar_t	g_editmode;
#endif
vmCvar_t	g_gametype;
vmCvar_t	g_dmflags;
vmCvar_t	g_fraglimit;
vmCvar_t	g_timelimit;
vmCvar_t	g_capturelimit;
static vmCvar_t g_ascWeather;
vmCvar_t g_struggleOrders;
vmCvar_t	g_friendlyFire;
vmCvar_t	g_password;
vmCvar_t g_ascendantBannedCharacters;
vmCvar_t	g_needpass;
vmCvar_t	g_maxclients;
vmCvar_t	g_maxGameClients;
vmCvar_t	g_dedicated;
vmCvar_t	g_cheats;
vmCvar_t	g_knockback;
vmCvar_t	g_quadfactor;
vmCvar_t	g_forcerespawn;
vmCvar_t	g_inactivity;
vmCvar_t	g_debugMove;
vmCvar_t	g_debugDamage;
vmCvar_t	g_debugAlloc;
vmCvar_t	g_weaponRespawn;
vmCvar_t	g_weaponTeamRespawn;
vmCvar_t	g_motd;
vmCvar_t	g_synchronousClients;
vmCvar_t	g_warmup;
vmCvar_t	g_doWarmup;
vmCvar_t	g_restarted;
vmCvar_t	g_logfile;
vmCvar_t	g_logfileSync;
vmCvar_t	g_blood;
vmCvar_t	g_podiumDist;
vmCvar_t	g_podiumDrop;
vmCvar_t	g_allowVote;
vmCvar_t	g_teamAutoJoin;
vmCvar_t	g_teamForceBalance;
vmCvar_t	g_banIPs;
vmCvar_t	g_filterBan;
vmCvar_t	g_smoothClients;
vmCvar_t	pmove_fixed;
vmCvar_t	pmove_msec;
vmCvar_t	g_rankings;
vmCvar_t	g_listEntity;
// ADDING FOR ZEQ2
vmCvar_t	g_verboseParse;
vmCvar_t	g_powerlevel;
vmCvar_t	g_powerlevelMaximum;
vmCvar_t	g_breakLimitRate;
vmCvar_t	g_allowTiers;
vmCvar_t	g_allowScoreboard;
vmCvar_t	g_allowSoar;
vmCvar_t	g_allowBoost;
vmCvar_t	g_allowFly;
vmCvar_t	g_allowZanzoken;
vmCvar_t	g_allowJump;
vmCvar_t	g_allowBallFlip;
vmCvar_t	g_allowOverheal;
vmCvar_t	g_allowBreakLimit;
vmCvar_t	g_allowMelee;
vmCvar_t	g_allowLockon;
vmCvar_t	g_allowBlock;
vmCvar_t	g_allowAdvancedMelee;
vmCvar_t	g_rolling;
vmCvar_t	g_running;
vmCvar_t	g_ascendantRounds;
vmCvar_t	g_ascendantTournament;
vmCvar_t	g_ascendantTournamentSize;
vmCvar_t	g_ascendantTournamentTime;
vmCvar_t	g_ascendantTournamentManual;
static vmCvar_t g_ascendantTournamentSeedCvars[16];
vmCvar_t	g_ascendantBattleRoyale;
vmCvar_t	g_ascendantBattleRoyaleDuos;
vmCvar_t	g_ascendantPowerTournament;
vmCvar_t	g_ascendantPowerTournamentTeams;
vmCvar_t	g_ascendantRoundDelay;
vmCvar_t	g_ascendantMatchDelay;
vmCvar_t	g_ascendantRoundLimit;
vmCvar_t	g_ascendantRoundTime;
vmCvar_t	g_ascendantTeamBalance;
vmCvar_t	g_ascendantTeamLateJoinTime;
vmCvar_t	g_ascendantAIDebug;
vmCvar_t	g_ascendantModeRotation;
vmCvar_t	g_ascendantRotationModes;
vmCvar_t	g_ascendantRotationStruggleRounds;
vmCvar_t	g_ascendantStruggleTime;
vmCvar_t	g_ascendantTeamDuel;
vmCvar_t	g_ascendantTeamLives;
vmCvar_t	g_ascendantRotationTeamRounds;
vmCvar_t	g_ascendantRotationBRSoloRounds;
vmCvar_t	g_ascendantRotationBRDuosRounds;
vmCvar_t	g_ascendantRotationProgress;
vmCvar_t	g_ascendantRandomMaps;
vmCvar_t g_ascendantMapRotationSequential;
vmCvar_t	g_ascendantRandomMapInterval;
vmCvar_t	g_ascendantRandomMapProgress;
vmCvar_t	g_ascendantRotationMaps;
vmCvar_t	g_ascendantRotationMaps2;
vmCvar_t	g_ascendantRotationMaps3;
vmCvar_t	g_ascendantRotationMaps4;
vmCvar_t	g_ascendantAutoFill;
vmCvar_t	g_ascendantAutoFillTarget;
vmCvar_t	g_ascendantBotDifficulty;
vmCvar_t	g_ascendantBattleRoyaleTime;
vmCvar_t	g_ascendantBattleRoyaleStartDelay;

static cvarTable_t		gameCvarTable[] = {
	// don't override the cheat state set by the system
	{ &g_cheats, "sv_cheats", "", 0, 0, qfalse },

	// noset vars
	{ NULL, "gamename", GAME_VERSION , CVAR_SERVERINFO | CVAR_ROM, 0, qfalse  },
	{ NULL, "gamedate", __DATE__ , CVAR_ROM, 0, qfalse  },
	{ &g_restarted, "g_restarted", "0", CVAR_ROM, 0, qfalse  },
	{ NULL, "sv_mapname", "", CVAR_SERVERINFO | CVAR_ROM, 0, qfalse  },
#if MAPLENSFLARES	// JUHOX: cvars for map lens flares
	{ &g_editmode, "g_editmode", "0", CVAR_SERVERINFO | CVAR_INIT, 0, qfalse },
#endif

	// latched vars
	{ &g_gametype, "g_gametype", "0", CVAR_SERVERINFO | CVAR_USERINFO | CVAR_LATCH, 0, qfalse  },

	{ &g_maxclients, "sv_maxclients", "8", CVAR_SERVERINFO | CVAR_LATCH | CVAR_ARCHIVE, 0, qfalse  },
	{ &g_maxGameClients, "g_maxGameClients", "0", CVAR_SERVERINFO | CVAR_LATCH | CVAR_ARCHIVE, 0, qfalse  },

	// change anytime vars
	{ &g_dmflags, "dmflags", "0", CVAR_SERVERINFO | CVAR_ARCHIVE, 0, qtrue  },
	{ &g_fraglimit, "fraglimit", "20", CVAR_SERVERINFO | CVAR_ARCHIVE | CVAR_NORESTART, 0, qtrue },
	{ &g_timelimit, "timelimit", "0", CVAR_SERVERINFO | CVAR_ARCHIVE | CVAR_NORESTART, 0, qtrue },
	{ &g_capturelimit, "capturelimit", "8", CVAR_SERVERINFO | CVAR_ARCHIVE | CVAR_NORESTART, 0, qtrue },

	{ &g_synchronousClients, "g_synchronousClients", "0", CVAR_ARCHIVE, 0, qfalse  },

	{ &g_struggleOrders, "g_struggleOrders", "0", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ascWeather,"g_ascWeather","0",CVAR_ARCHIVE|CVAR_SERVERINFO,0,qfalse },
	{ &g_friendlyFire, "g_friendlyFire", "0", CVAR_ARCHIVE, 0, qtrue  },

	{ &g_teamAutoJoin, "g_teamAutoJoin", "0", CVAR_ARCHIVE  },
	{ &g_teamForceBalance, "g_teamForceBalance", "0", CVAR_ARCHIVE  },

	{ &g_warmup, "g_warmup", "20", CVAR_ARCHIVE, 0, qtrue  },
	{ &g_doWarmup, "g_doWarmup", "0", 0, 0, qtrue  },
	{ &g_logfile, "g_log", "games.log", CVAR_ARCHIVE, 0, qfalse  },
	{ &g_logfileSync, "g_logsync", "0", CVAR_ARCHIVE, 0, qfalse  },

	{ &g_password, "g_password", "", CVAR_USERINFO, 0, qfalse  },
	{ &g_banIPs, "g_banIPs", "", CVAR_ARCHIVE, 0, qfalse  },
	{ &g_ascendantBannedCharacters, "g_ascendantBannedCharacters", "", CVAR_ARCHIVE, 0, qfalse },
	{ &g_filterBan, "g_filterBan", "1", CVAR_ARCHIVE, 0, qfalse  },
	{ &g_needpass, "g_needpass", "0", CVAR_SERVERINFO | CVAR_ROM, 0, qfalse },
	{ &g_dedicated, "dedicated", "0", 0, 0, qfalse  },
	{ &g_knockback, "g_knockback", "1000", 0, 0, qtrue  },
	{ &g_quadfactor, "g_quadfactor", "3", 0, 0, qtrue  },
	{ &g_weaponRespawn, "g_weaponrespawn", "5", 0, 0, qtrue  },
	{ &g_weaponTeamRespawn, "g_weaponTeamRespawn", "30", 0, 0, qtrue },
	{ &g_forcerespawn, "g_forcerespawn", "20", 0, 0, qtrue },
	{ &g_inactivity, "g_inactivity", "0", 0, 0, qtrue },
	{ &g_debugMove, "g_debugMove", "0", 0, 0, qfalse },
	{ &g_debugDamage, "g_debugDamage", "0", 0, 0, qfalse },
	{ &g_debugAlloc, "g_debugAlloc", "0", 0, 0, qfalse },
	{ &g_motd, "g_motd", "", 0, 0, qfalse },
	{ &g_blood, "com_blood", "1", 0, 0, qfalse },

	{ &g_podiumDist, "g_podiumDist", "80", 0, 0, qfalse },
	{ &g_podiumDrop, "g_podiumDrop", "70", 0, 0, qfalse },

	{ &g_allowVote, "g_allowVote", "1", CVAR_ARCHIVE, 0, qfalse },
	{ &g_listEntity, "g_listEntity", "0", 0, 0, qfalse },
	{ &g_smoothClients, "g_smoothClients", "1", 0, 0, qfalse },
	{ &pmove_fixed, "pmove_fixed", "0", CVAR_SYSTEMINFO, 0, qfalse },
	{ &pmove_msec, "pmove_msec", "8", CVAR_SYSTEMINFO, 0, qfalse },

	{ &g_rankings, "g_rankings", "0", 0, 0, qfalse },
	// ADDING FOR ZEQ2
	{ &g_verboseParse, "g_verboseParse", "0", CVAR_ARCHIVE, 0, qfalse },
	{ &g_powerlevel, "g_powerlevel", "32767", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qtrue  },
	{ &g_powerlevelMaximum, "g_powerlevelMaximum", "32767", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qtrue  },
	{ &g_rolling, "g_rolling", "1", CVAR_ARCHIVE, 0, qtrue },
	{ &g_running, "g_running", "0", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ascendantRounds, "g_ascendantRounds", "0", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qtrue },
	{ &g_ascendantTournament, "g_ascendantTournament", "0", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qtrue },
	{ &g_ascendantTournamentSize, "g_ascendantTournamentSize", "8", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qtrue },
	{ &g_ascendantTournamentTime, "g_ascendantTournamentTime", "180", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qtrue },
	{ &g_ascendantTournamentManual, "g_ascendantTournamentManual", "0", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qtrue },
	{ &g_ascendantBattleRoyale, "g_ascendantBattleRoyale", "0", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qtrue },
	{ &g_ascendantBattleRoyaleDuos, "g_ascendantBattleRoyaleDuos", "0", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qtrue },
	{ &g_ascendantPowerTournament, "g_ascendantPowerTournament", "0", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qtrue },
	{ &g_ascendantPowerTournamentTeams, "g_ascendantPowerTournamentTeams", "0", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qtrue },
	{ &g_ascendantRoundDelay, "g_ascendantRoundDelay", "8", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qtrue },
	{ &g_ascendantMatchDelay, "g_ascendantMatchDelay", "30", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qtrue },
	{ &g_ascendantRoundLimit, "g_ascendantRoundLimit", "7", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qtrue },
	{ &g_ascendantRoundTime, "g_ascendantRoundTime", "600", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qtrue },
	{ &g_ascendantTeamBalance, "g_ascendantTeamBalance", "0", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qtrue },
	{ &g_ascendantTeamLateJoinTime, "g_ascendantTeamLateJoinTime", "180", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qtrue },
	{ &g_ascendantAIDebug, "g_ascendantAIDebug", "0", CVAR_ARCHIVE, 0, qfalse },
	{ &g_ascendantModeRotation, "g_ascendantModeRotation", "0", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ascendantRotationModes, "g_ascendantRotationModes", "brsolo brduos teamrounds teamduel struggle", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ascendantRotationStruggleRounds, "g_ascendantRotationStruggleRounds", "5", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ascendantStruggleTime, "g_ascendantStruggleTime", "20", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ascendantTeamDuel, "g_ascendantTeamDuel", "0", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qtrue },
	{ &g_ascendantTeamLives, "g_ascendantTeamLives", "12", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qtrue },
	{ &g_ascendantRotationTeamRounds, "g_ascendantRotationTeamRounds", "7", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ascendantRotationBRSoloRounds, "g_ascendantRotationBRSoloRounds", "5", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ascendantRotationBRDuosRounds, "g_ascendantRotationBRDuosRounds", "5", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ascendantRotationProgress, "g_ascendantRotationProgress", "0", 0, 0, qfalse },
	{ &g_ascendantRandomMaps, "g_ascendantRandomMaps", "0", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ascendantMapRotationSequential, "g_ascendantMapRotationSequential", "0", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ascendantRandomMapInterval, "g_ascendantRandomMapInterval", "0", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ascendantRandomMapProgress, "g_ascendantRandomMapProgress", "0", 0, 0, qfalse },
	{ &g_ascendantRotationMaps, "g_ascendantRotationMaps", "", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ascendantRotationMaps2, "g_ascendantRotationMaps2", "", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ascendantRotationMaps3, "g_ascendantRotationMaps3", "", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ascendantRotationMaps4, "g_ascendantRotationMaps4", "", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ascendantAutoFill, "g_ascendantAutoFill", "0", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ascendantAutoFillTarget, "g_ascendantAutoFillTarget", "16", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ascendantBotDifficulty, "g_ascendantBotDifficulty", "normal", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ascendantBattleRoyaleTime, "g_ascendantBattleRoyaleTime", "960", CVAR_ARCHIVE, 0, qtrue },
	{ &g_ascendantBattleRoyaleStartDelay, "g_ascendantBattleRoyaleStartDelay", "15", CVAR_ARCHIVE, 0, qtrue },
	{ &g_allowTiers, "g_allowTiers", "1", CVAR_ARCHIVE | CVAR_SERVERINFO,0,qtrue },
	//{ &g_allowScoreboard, "g_allowScoreboard", "0", CVAR_ARCHIVE | CVAR_SERVERINFO,0,qtrue },
	{ &g_allowSoar, "g_allowSoar", "1", CVAR_ARCHIVE | CVAR_SERVERINFO,0,qtrue },
	{ &g_allowBoost, "g_allowBoost", "1", CVAR_ARCHIVE | CVAR_SERVERINFO,0,qtrue },
	{ &g_allowFly, "g_allowFly", "1", CVAR_ARCHIVE | CVAR_SERVERINFO,0,qtrue },
	{ &g_allowZanzoken, "g_allowZanzoken", "1", CVAR_ARCHIVE | CVAR_SERVERINFO,0,qtrue },
	{ &g_allowJump, "g_allowJump", "1", CVAR_ARCHIVE | CVAR_SERVERINFO,0,qtrue },
	{ &g_allowBallFlip, "g_allowBallFlip", "1", CVAR_ARCHIVE | CVAR_SERVERINFO,0,qtrue },
	{ &g_allowOverheal, "g_allowOverheal", "1", CVAR_ARCHIVE | CVAR_SERVERINFO,0,qtrue },
	{ &g_allowBreakLimit, "g_allowBreakLimit", "1", CVAR_ARCHIVE | CVAR_SERVERINFO,0,qtrue },
	{ &g_allowMelee, "g_allowMelee", "1", CVAR_ARCHIVE | CVAR_SERVERINFO,0,qtrue },
	{ &g_allowLockon, "g_allowLockon", "1", CVAR_ARCHIVE | CVAR_SERVERINFO,0,qtrue },
	{ &g_allowBlock, "g_allowBlock", "1", CVAR_ARCHIVE | CVAR_SERVERINFO,0,qtrue },
	{ &g_allowAdvancedMelee, "g_allowAllowAdvancedMelee", "1", CVAR_ARCHIVE | CVAR_SERVERINFO,0,qtrue },
	{ &g_breakLimitRate, "g_breakLimitRate", "1.0", CVAR_ARCHIVE | CVAR_SERVERINFO, 0, qtrue  },
	// END ADDING

};

static int gameCvarTableSize = sizeof( gameCvarTable ) / sizeof( gameCvarTable[0] );

void G_InitGame( int levelTime, int randomSeed, int restart );
void G_RunFrame( int levelTime );
static void ASC_AdminTournamentClear(void);
static int ascLobbyRevision, ascLobbyStartAt, ascLobbyDelay;
static qboolean ascAdminLiveRoster;
static int ascAdminSlots[16],ascAdminSessions[16];
static void G_CheckCvarHandles( const char *stage );
void G_ShutdownGame( int restart );
void CheckExitRules( void );


/*
================
vmMain

This is the only way control passes into the module.
This must be the very first function compiled into the .q3vm file
================
*/
Q_EXPORT intptr_t vmMain( int command, int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6, int arg7, int arg8, int arg9, int arg10, int arg11  ) {
	switch ( command ) {
		case GAME_INIT:
			G_InitGame( arg0, arg1, arg2 );
			return 0;
		case GAME_SHUTDOWN:
			G_ShutdownGame( arg0 );
			return 0;
		case GAME_CLIENT_CONNECT:
		return (intptr_t)ClientConnect( arg0, arg1, arg2 );
		case GAME_CLIENT_THINK:
			ClientThink( arg0 );
			return 0;
		case GAME_CLIENT_USERINFO_CHANGED:
			ClientUserinfoChanged( arg0 );
			return 0;
		case GAME_CLIENT_DISCONNECT:
			ClientDisconnect( arg0 );
			return 0;
		case GAME_CLIENT_BEGIN:
			ClientBegin( arg0 );
			return 0;
		case 73: {
            extern int G_AscVoiceGain(int sender,int listener,int mode);
            return G_AscVoiceGain(arg0,arg1,arg2);
        }
        case GAME_CLIENT_COMMAND:
			ClientCommand( arg0 );
			return 0;
		case GAME_RUN_FRAME:
			G_RunFrame( arg0 );
			return 0;
		case GAME_CONSOLE_COMMAND:
			return ConsoleCommand();
	}

	return -1;
}

#define ASC_TOURNAMENT_MAP_RULES
#define ASC_MAP_MODES_IMPLEMENTATION
#include "../../Shared/ascendant_map_modes.h"

/* vmMain must remain the first compiled function in the QVM. */
static void G_CheckCvarHandles( const char *stage ) {
	int i;
	cvarTable_t *cv;

	for ( i = 0, cv = gameCvarTable; i < gameCvarTableSize; i++, cv++ ) {
		if ( cv->vmCvar && (unsigned)cv->vmCvar->handle >= MAX_CVAR_HANDLES ) {
			G_Error( "G_CheckCvarHandles: %s: cvar '%s' (table entry %d) has invalid handle %d",
				stage, cv->cvarName, i, cv->vmCvar->handle );
			return;
		}
	}
}


void QDECL G_Printf( const char *fmt, ... ) {
	va_list		argptr;
	char		text[1024];

	va_start (argptr, fmt);
	Q_vsnprintf (text, sizeof(text), fmt, argptr);
	va_end (argptr);

	trap_Printf( text );
}

void QDECL ZEQ_AI_DebugPrintf( const char *fmt, ... ) {
	va_list		argptr;
	char		text[1024];

	if ( !g_ascendantAIDebug.integer ) {
		return;
	}
	va_start( argptr, fmt );
	Q_vsnprintf( text, sizeof( text ), fmt, argptr );
	va_end( argptr );
	trap_Printf( text );
}

void QDECL ZEQ_AI_ImportantPrintf( const char *fmt, ... ) {
	va_list		argptr;
	char		text[1024];

	va_start( argptr, fmt );
	Q_vsnprintf( text, sizeof( text ), fmt, argptr );
	va_end( argptr );
	trap_Printf( text );
}

void QDECL G_Error( const char *fmt, ... ) {
	va_list		argptr;
	char		text[1024];

	va_start (argptr, fmt);
	Q_vsnprintf (text, sizeof(text), fmt, argptr);
	va_end (argptr);

	trap_Error( text );
}

/*
================
G_FindTeams

Chain together all entities with a matching team field.
Entity teams are used for item groups and multi-entity mover groups.

All but the first will have the FL_TEAMSLAVE flag set and teammaster field set
All but the last will have the teamchain field set to the next one
================
*/
void G_FindTeams( void ) {
	gentity_t	*e, *e2;
	int		i, j;
	int		c, c2;

	c = 0;
	c2 = 0;
	for ( i=1, e=g_entities+i ; i < level.num_entities ; i++,e++ ){
		if (!e->inuse)
			continue;
		if (!e->team)
			continue;
		if (e->flags & FL_TEAMSLAVE)
			continue;
		e->teammaster = e;
		c++;
		c2++;
		for (j=i+1, e2=e+1 ; j < level.num_entities ; j++,e2++)
		{
			if (!e2->inuse)
				continue;
			if (!e2->team)
				continue;
			if (e2->flags & FL_TEAMSLAVE)
				continue;
			if (!strcmp(e->team, e2->team))
			{
				c2++;
				e2->teamchain = e->teamchain;
				e->teamchain = e2;
				e2->teammaster = e;
				e2->flags |= FL_TEAMSLAVE;

				// make sure that targets only point at the master
				if ( e2->targetname ) {
					e->targetname = e2->targetname;
					e2->targetname = NULL;
				}
			}
		}
	}

	G_Printf ("%i teams with %i entities\n", c, c2);
}

void G_RemapTeamShaders(){}


/*
=================
G_RegisterCvars
=================
*/
void G_RegisterCvars( void ) {
	int			i;
	cvarTable_t	*cv;
	char seedCvarName[64];
	qboolean remapped = qfalse;

	for ( i = 0, cv = gameCvarTable ; i < gameCvarTableSize ; i++, cv++ ) {
		trap_Cvar_Register( cv->vmCvar, cv->cvarName,
			cv->defaultString, cv->cvarFlags );
		if ( cv->vmCvar )
			cv->modificationCount = cv->vmCvar->modificationCount;

		if (cv->teamShader) {
			remapped = qtrue;
		}
	}
	for ( i = 0; i < 16; i++ ) {
		Com_sprintf( seedCvarName, sizeof( seedCvarName ),
			"g_ascendantTournamentSeed%d", i + 1 );
		trap_Cvar_Register( &g_ascendantTournamentSeedCvars[i],
			seedCvarName, "", CVAR_ARCHIVE );
	}

	if (remapped) {
		G_RemapTeamShaders();
	}

	// check some things
	if ( g_gametype.integer < 0 || g_gametype.integer >= GT_MAX_GAME_TYPE ) {
		G_Printf( "g_gametype %i is out of range, defaulting to 0\n", g_gametype.integer );
		trap_Cvar_Set( "g_gametype", "0" );
	}

	level.warmupModificationCount = g_warmup.modificationCount;
}

/*
=================
G_UpdateCvars
=================
*/
void G_UpdateCvars( void ) {
	int			i;
	cvarTable_t	*cv;
	qboolean remapped = qfalse;

	for ( i = 0, cv = gameCvarTable ; i < gameCvarTableSize ; i++, cv++ ) {
		if ( cv->vmCvar ) {
			/* Cvar handles are engine indexes in [0, MAX_CVARS). Catch a
			 * corrupted game-VM cvar here, while its table name is available,
			 * instead of letting the engine report only the raw bad index. */
			if ( (unsigned)cv->vmCvar->handle >= MAX_CVAR_HANDLES ) {
				G_Error( "G_UpdateCvars: cvar '%s' (table entry %d) has invalid handle %d",
					cv->cvarName, i, cv->vmCvar->handle );
				return;
			}
			trap_Cvar_Update( cv->vmCvar );

			if ( cv->modificationCount != cv->vmCvar->modificationCount ) {
				cv->modificationCount = cv->vmCvar->modificationCount;
				if(cv->vmCvar==&g_ascendantBannedCharacters) {
					int clientNum;
					for(clientNum=0;clientNum<level.maxclients;clientNum++)
						if(level.clients[clientNum].pers.connected==CON_CONNECTED)
							ClientUserinfoChanged(clientNum);
				}

				if ( cv->trackChange ) {
					//trap_SendServerCommand( -1, va("print \"Server: %s changed to %s\n\"",cv->cvarName, cv->vmCvar->string ) );
				}

				if (cv->teamShader) {
					remapped = qtrue;
				}
			}
		}
	}

	if (remapped) {
		G_RemapTeamShaders();
	}
}

/*
============
G_InitGame

============
*/


/* G_SkycarInit shares vehicle state with g_capsule.c. */

void G_InitGame( int levelTime, int randomSeed, int restart ) {
	int					i;

	G_Printf ("------- Game Initialization -------\n");
	G_Printf ("gamename: %s\n", GAME_VERSION);
	G_Printf ("gamedate: %s\n", __DATE__);

	srand( randomSeed );

	G_RegisterCvars();
 ASC_AdminTournamentClear();
	trap_Cvar_Register(NULL,"g_ascendantAdminUI","1",CVAR_SERVERINFO|CVAR_ROM);
	trap_Cvar_Set("g_ascendantAdminUI","1");
	G_CheckCvarHandles( "after registration" );

	G_ProcessIPBans();

	G_InitMemory();

	// set some level globals
	memset( &level, 0, sizeof( level ) );
	level.time = levelTime;
	level.startTime = levelTime;
	G_KODroneInit();
	ZEQ_AI_RoundsReset();
	ZEQ_AI_ServerInit();

	if ( g_gametype.integer != GT_SINGLE_PLAYER && g_logfile.string[0] ) {
		if ( g_logfileSync.integer ) {
			trap_FS_FOpenFile( g_logfile.string, &level.logFile, FS_APPEND_SYNC );
		} else {
			trap_FS_FOpenFile( g_logfile.string, &level.logFile, FS_APPEND );
		}
		if ( !level.logFile ) {
			G_Printf( "WARNING: Couldn't open logfile: %s\n", g_logfile.string );
		} else {
			char	serverinfo[MAX_INFO_STRING];

			trap_GetServerinfo( serverinfo, sizeof( serverinfo ) );

			G_LogPrintf("------------------------------------------------------------\n" );
			G_LogPrintf("InitGame: %s\n", serverinfo );
		}
	} else {
		G_Printf( "Not logging to disk.\n" );
	}

	G_InitWorldSession();

	// initialize all entities for this game
	memset( g_entities, 0, MAX_GENTITIES * sizeof(g_entities[0]) );
	level.gentities = g_entities;

	// initialize all clients for this game
	level.maxclients = g_maxclients.integer;
	memset( g_clients, 0, MAX_CLIENTS * sizeof(g_clients[0]) );
	level.clients = g_clients;
	G_CheckCvarHandles( "after clearing clients" );

	// set client fields on player ents
	for ( i=0 ; i<level.maxclients ; i++ ) {
		g_entities[i].client = level.clients + i;
	}

	// always leave room for the max number of clients,
	// even if they aren't all used, so numbers inside that
	// range are NEVER anything but clients
	level.num_entities = MAX_CLIENTS;

	// let the server system know where the entites are
	trap_LocateGameData( level.gentities, level.num_entities, sizeof( gentity_t ), 
		&level.clients[0].ps, sizeof( level.clients[0] ) );

	// reserve some spots for dead player bodies
	InitBodyQue();


	// parse the key/value pairs and spawn gentities
	G_SpawnEntitiesFromString();
	G_CapsuleVehicleInit();
	G_ShuttleInit();
	G_AttackPodInit();
	G_SkycarInit();
	ZEQ_AI_PatrolInit();
	G_CheckCvarHandles( "after spawning entities" );

	// general initialization
	G_FindTeams();

	// make sure we have flags for CTF, etc
	// ADDING FOR ZEQ2
	// Parse the weapon lists.
	// FIXME: As soon as these become variable, move them
	// to the client spawning functions!
	if( g_gametype.integer == GT_SINGLE_PLAYER || trap_Cvar_VariableIntegerValue( "com_buildScript" ) ) {
		G_ModelIndex( SP_PODIUM_MODEL );
		G_SoundIndex( "sound/player/gurp1.ogg" );
		G_SoundIndex( "sound/player/gurp2.ogg" );
	}
	G_RemapTeamShaders();
	G_CheckCvarHandles( "end of initialization" );
}



/*
=================
G_ShutdownGame
=================
*/
void G_ShutdownGame( int restart ) {
	G_Printf ("==== ShutdownGame ====\n");

	if ( level.logFile ) {
		G_LogPrintf("ShutdownGame:\n" );
		G_LogPrintf("------------------------------------------------------------\n" );
		trap_FS_FCloseFile( level.logFile );
	}

	// write all the client session data so we can get it back
	G_WriteSessionData();
}



//===================================================================

void QDECL Com_Error ( int level, const char *error, ... ) {
	va_list		argptr;
	char		text[1024];

	va_start (argptr, error);
	Q_vsnprintf (text, sizeof(text), error, argptr);
	va_end (argptr);

	G_Error( "%s", text);
}

void QDECL Com_Printf( const char *msg, ... ) {
	va_list		argptr;
	char		text[1024];

	va_start (argptr, msg);
	Q_vsnprintf (text, sizeof(text), msg, argptr);
	va_end (argptr);

	G_Printf ("%s", text);
}

/*
========================================================================

PLAYER COUNTING / SCORE SORTING

========================================================================
*/

/*
=============
AddTournamentPlayer

If there are less than two tournament players, put a
spectator in the game and restart
=============
*/
void AddTournamentPlayer( void ) {
	int			i;
	gclient_t	*client;
	gclient_t	*nextInLine;

	if ( level.numPlayingClients >= 2 ) {
		return;
	}

	// never change during intermission
	if ( level.intermissiontime ) {
		return;
	}

	nextInLine = NULL;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		client = &level.clients[i];
		if ( client->pers.connected != CON_CONNECTED ) {
			continue;
		}
		if ( client->sess.sessionTeam != TEAM_SPECTATOR ) {
			continue;
		}
		// never select the dedicated follow or scoreboard clients
		if ( client->sess.spectatorState == SPECTATOR_SCOREBOARD || 
			client->sess.spectatorClient < 0  ) {
			continue;
		}

		if ( !nextInLine || client->sess.spectatorTime < nextInLine->sess.spectatorTime ) {
			nextInLine = client;
		}
	}

	if ( !nextInLine ) {
		return;
	}

	level.warmupTime = -1;

	// set them to free-for-all team
	SetTeam( &g_entities[ nextInLine - level.clients ], "f" );
}

/*
=======================
RemoveTournamentLoser

Make the loser a spectator at the back of the line
=======================
*/
void RemoveTournamentLoser( void ) {
	int			clientNum;

	if ( level.numPlayingClients != 2 ) {
		return;
	}

	clientNum = level.sortedClients[1];

	if ( level.clients[ clientNum ].pers.connected != CON_CONNECTED ) {
		return;
	}

	// make them a spectator
	SetTeam( &g_entities[ clientNum ], "s" );
}

/*
=======================
RemoveTournamentWinner
=======================
*/
void RemoveTournamentWinner( void ) {
	int			clientNum;

	if ( level.numPlayingClients != 2 ) {
		return;
	}

	clientNum = level.sortedClients[0];

	if ( level.clients[ clientNum ].pers.connected != CON_CONNECTED ) {
		return;
	}

	// make them a spectator
	SetTeam( &g_entities[ clientNum ], "s" );
}

/*
=======================
AdjustTournamentScores
=======================
*/
void AdjustTournamentScores( void ) {
	int			clientNum;

	clientNum = level.sortedClients[0];
	if ( level.clients[ clientNum ].pers.connected == CON_CONNECTED ) {
		level.clients[ clientNum ].sess.wins++;
		ClientUserinfoChanged( clientNum );
	}

	clientNum = level.sortedClients[1];
	if ( level.clients[ clientNum ].pers.connected == CON_CONNECTED ) {
		level.clients[ clientNum ].sess.losses++;
		ClientUserinfoChanged( clientNum );
	}

}

/*
=============
SortRanks

=============
*/
int QDECL SortRanks( const void *a, const void *b ) {
	gclient_t	*ca, *cb;

	ca = &level.clients[*(int *)a];
	cb = &level.clients[*(int *)b];

	// sort special clients last
	if ( ca->sess.spectatorState == SPECTATOR_SCOREBOARD || ca->sess.spectatorClient < 0 ) {
		return 1;
	}
	if ( cb->sess.spectatorState == SPECTATOR_SCOREBOARD || cb->sess.spectatorClient < 0  ) {
		return -1;
	}

	// then connecting clients
	if ( ca->pers.connected == CON_CONNECTING ) {
		return 1;
	}
	if ( cb->pers.connected == CON_CONNECTING ) {
		return -1;
	}


	// then spectators
	if ( ca->sess.sessionTeam == TEAM_SPECTATOR && cb->sess.sessionTeam == TEAM_SPECTATOR ) {
		if ( ca->sess.spectatorTime < cb->sess.spectatorTime ) {
			return -1;
		}
		if ( ca->sess.spectatorTime > cb->sess.spectatorTime ) {
			return 1;
		}
		return 0;
	}
	if ( ca->sess.sessionTeam == TEAM_SPECTATOR ) {
		return 1;
	}
	if ( cb->sess.sessionTeam == TEAM_SPECTATOR ) {
		return -1;
	}

	// then sort by score
	if ( ca->ps.persistant[PERS_SCORE]
		> cb->ps.persistant[PERS_SCORE] ) {
		return -1;
	}
	if ( ca->ps.persistant[PERS_SCORE]
		< cb->ps.persistant[PERS_SCORE] ) {
		return 1;
	}
	return 0;
}

/*
============
CalculateRanks

Recalculates the score ranks of all players
This will be called on every client connect, begin, disconnect, death,
and team change.
============
*/
void CalculateRanks( void ) {
	int		i;
	int		rank;
	int		score;
	int		newScore;
	gclient_t	*cl;

	level.follow1 = -1;
	level.follow2 = -1;
	level.numConnectedClients = 0;
	level.numNonSpectatorClients = 0;
	level.numPlayingClients = 0;
	level.numVotingClients = 0;		// don't count bots
	for ( i = 0; i < TEAM_NUM_TEAMS; i++ ) {
		level.numteamVotingClients[i] = 0;
	}
	/* Rebuild membership before sorting: leaving the counters at zero makes
	 * every score request return an empty roster, including after restart. */
	for ( i = 0; i < level.maxclients; i++ ) {
		cl = &level.clients[i];
		if ( cl->pers.connected == CON_DISCONNECTED ) continue;
		level.sortedClients[level.numConnectedClients++] = i;
		if ( cl->sess.sessionTeam == TEAM_SPECTATOR ) continue;
		level.numNonSpectatorClients++;
		if ( cl->pers.connected != CON_CONNECTED ) continue;
		level.numPlayingClients++;
		if ( level.follow1 == -1 ) level.follow1 = i;
		else if ( level.follow2 == -1 ) level.follow2 = i;
		if ( !( g_entities[i].r.svFlags & SVF_BOT ) ) {
			level.numVotingClients++;
			if ( cl->sess.sessionTeam >= 0 && cl->sess.sessionTeam < TEAM_NUM_TEAMS ) {
				level.numteamVotingClients[cl->sess.sessionTeam]++;
			}
		}
	}
	qsort( level.sortedClients, level.numConnectedClients, 
		sizeof(level.sortedClients[0]), SortRanks );

	// set the CS_SCORES1/2 configstrings, which will be visible to everyone
	if ( g_gametype.integer >= GT_TEAM ) {
		trap_SetConfigstring( CS_SCORES1, va("%i", level.teamScores[TEAM_RED] ) );
		trap_SetConfigstring( CS_SCORES2, va("%i", level.teamScores[TEAM_BLUE] ) );
	} else {
		if ( level.numConnectedClients == 0 ) {
			trap_SetConfigstring( CS_SCORES1, va("%i", SCORE_NOT_PRESENT) );
			trap_SetConfigstring( CS_SCORES2, va("%i", SCORE_NOT_PRESENT) );
		} else if ( level.numConnectedClients == 1 ) {
			trap_SetConfigstring( CS_SCORES1, va("%i", level.clients[ level.sortedClients[0] ].ps.persistant[PERS_SCORE] ) );
			trap_SetConfigstring( CS_SCORES2, va("%i", SCORE_NOT_PRESENT) );
		} else {
			trap_SetConfigstring( CS_SCORES1, va("%i", level.clients[ level.sortedClients[0] ].ps.persistant[PERS_SCORE] ) );
			trap_SetConfigstring( CS_SCORES2, va("%i", level.clients[ level.sortedClients[1] ].ps.persistant[PERS_SCORE] ) );
		}
	}

	// see if it is time to end the level
	CheckExitRules();

	// if we are at the intermission, send the new info to everyone
	if ( level.intermissiontime ) {
		SendScoreboardMessageToAllClients();
	}
}


/*
========================================================================

MAP CHANGING

========================================================================
*/

/*
========================
SendScoreboardMessageToAllClients

Do this at BeginIntermission time and whenever ranks are recalculated
due to enters/exits/forced team changes
========================
*/
void SendScoreboardMessageToAllClients( void ) {
	int		i;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		if ( level.clients[ i ].pers.connected == CON_CONNECTED ) {
			DeathmatchScoreboardMessage( g_entities + i );
		}
	}
}

/*
========================
MoveClientToIntermission

When the intermission starts, this will be called for all players.
If a new client connects, this will be called after the spawn function.
========================
*/
void MoveClientToIntermission( gentity_t *ent ) {
	// take out of follow mode if needed
	if ( ent->client->sess.spectatorState == SPECTATOR_FOLLOW ) {
		StopFollowing( ent );
	}


	// move to the spot
	VectorCopy( level.intermission_origin, ent->s.origin );
	VectorCopy( level.intermission_origin, ent->client->ps.origin );
	VectorCopy (level.intermission_angle, ent->client->ps.viewangles);
	ent->client->ps.pm_type = PM_INTERMISSION;

	// clean up powerup info
	memset( ent->client->ps.powerups, 0, sizeof(ent->client->ps.powerups) );

	ent->client->ps.eFlags = 0;
	ent->s.eFlags = 0;
	ent->s.eType = ET_GENERAL;
	ent->s.modelindex = 0;
	ent->s.loopSound = 0;
	ent->s.event = 0;
	ent->r.contents = 0;
}

/*
==================
FindIntermissionPoint

This is also used for spectator spawns
==================
*/
void FindIntermissionPoint( void ) {
	gentity_t	*ent, *target;
	vec3_t		dir;

	// find the intermission spot
	ent = G_Find (NULL, FOFS(classname), "info_player_intermission");
	if ( !ent ) {	// the map creator forgot to put in an intermission point...
		SelectSpawnPoint ( vec3_origin, level.intermission_origin, level.intermission_angle, qfalse );
	} else {
		VectorCopy (ent->s.origin, level.intermission_origin);
		VectorCopy (ent->s.angles, level.intermission_angle);
		// if it has a target, look towards it
		if ( ent->target ) {
			target = G_PickTarget( ent->target );
			if ( target ) {
				VectorSubtract( target->s.origin, level.intermission_origin, dir );
				vectoangles( dir, level.intermission_angle );
			}
		}
	}

}

/*
==================
BeginIntermission
==================
*/
#include "../../Shared/asc_profile.h"

void ASC_ProfileResult(int clientNum,int mode,qboolean won) {
    gentity_t *ent=&g_entities[clientNum];
    if (!ent->inuse || !ent->client || (ent->r.svFlags & SVF_BOT)
        || !ent->client->pers.localClient || ent->client->pers.connected!=CON_CONNECTED) return;
    trap_SendServerCommand(clientNum,va("asc_profile_result %d %d %d",mode,won,
        won && mode==AP_MATCH && !g_ascendantRounds.integer
        && !ent->client->pers.profileTookDamage && !ent->client->damage_blood
        && ent->client->ps.powerLevel[plDamageFromMelee]<=0
        && ent->client->ps.powerLevel[plDamageFromEnergy]<=0
        && ent->client->ps.powerLevel[plDamageGeneric]<=0
        && !ent->client->ps.persistant[PERS_KILLED]
        && !(ent->flags & FL_GODMODE)));
}

void BeginIntermission( void ) {
	int			i;
	gentity_t	*client;

	if ( level.intermissiontime ) {
		return;		// already active
	}

	// if in tournement mode, change the wins / losses
	if ( g_gametype.integer == GT_TOURNAMENT ) {
		AdjustTournamentScores();
	}

	level.intermissiontime = level.time;
	if (level.numPlayingClients>=2 && level.intermissionQueued
        && !g_ascendantBattleRoyale.integer && !g_ascendantPowerTournament.integer
        && !g_ascendantRounds.integer && !g_ascendantTournament.integer) {
        int winner=level.sortedClients[0], second=level.sortedClients[1];
        qboolean decisive=level.clients[winner].ps.persistant[PERS_SCORE]
            >level.clients[second].ps.persistant[PERS_SCORE];
        for (i=0;i<level.maxclients;i++) {
            if (level.clients[i].sess.sessionTeam==TEAM_SPECTATOR) continue;
            ASC_ProfileResult(i,g_gametype.integer==GT_TOURNAMENT?AP_TOURNAMENT:AP_MATCH,
                g_gametype.integer>=GT_TEAM
                    ? level.teamScores[TEAM_RED]!=level.teamScores[TEAM_BLUE] &&
                      level.clients[i].sess.sessionTeam==
                        (level.teamScores[TEAM_RED]>level.teamScores[TEAM_BLUE]?TEAM_RED:TEAM_BLUE)
                    : decisive && i==winner);
        }
    }
	FindIntermissionPoint();

#ifdef MISSIONPACK
	if (g_singlePlayer.integer) {
		trap_Cvar_Set("ui_singlePlayerActive", "0");
		UpdateTournamentInfo();
	}
#else
	// if single player game
	if ( g_gametype.integer == GT_SINGLE_PLAYER ) {
		UpdateTournamentInfo();
		SpawnModelsOnVictoryPads();
	}
#endif

	// move all clients to the intermission point
	for (i=0 ; i< level.maxclients ; i++) {
		client = g_entities + i;
		if (!client->inuse)
			continue;
		// respawn if dead
		if (client->powerLevelTotal <= 0) {
			respawn(client);
		}
		MoveClientToIntermission( client );
	}

	// send the current scoring to all clients
	SendScoreboardMessageToAllClients();

}


/*
=============
ExitLevel

When the intermission has been exited, the server is either killed
or moved to a new level based on the "nextmap" cvar 

=============
*/
void ExitLevel (void) {
	int		i;
	gclient_t *cl;
	char nextmap[MAX_STRING_CHARS];
	char d1[MAX_STRING_CHARS];

	// if we are running a tournement map, kick the loser to spectator status,
	// which will automatically grab the next spectator and restart
	if ( g_gametype.integer == GT_TOURNAMENT  ) {
		if ( !level.restarted ) {
			RemoveTournamentLoser();
			trap_SendConsoleCommand( EXEC_APPEND, "map_restart 0\n" );
			level.restarted = qtrue;
			level.changemap = NULL;
			level.intermissiontime = 0;
		}
		return;	
	}

	trap_Cvar_VariableStringBuffer( "nextmap", nextmap, sizeof(nextmap) );
	trap_Cvar_VariableStringBuffer( "d1", d1, sizeof(d1) );

	if ( ZEQ_AI_ServerApplyPendingTransition() ) {
		/* The Ascendant server manager already queued the map transition. */
	} else if( !Q_stricmp( nextmap, "map_restart 0" ) && Q_stricmp( d1, "" ) ) {
		trap_Cvar_Set( "nextmap", "vstr d2" );
		trap_SendConsoleCommand( EXEC_APPEND, "vstr d1\n" );
	} else {
		trap_SendConsoleCommand( EXEC_APPEND, "vstr nextmap\n" );
	}

	level.changemap = NULL;
	level.intermissiontime = 0;

	// reset all the scores so we don't enter the intermission again
	level.teamScores[TEAM_RED] = 0;
	level.teamScores[TEAM_BLUE] = 0;
	for ( i=0 ; i< g_maxclients.integer ; i++ ) {
		cl = level.clients + i;
		if ( cl->pers.connected != CON_CONNECTED ) {
			continue;
		}
		cl->ps.persistant[PERS_SCORE] = 0;
	}

	// we need to do this here before chaning to CON_CONNECTING
	G_WriteSessionData();

	// change all client states to connecting, so the early players into the
	// next level will know the others aren't done reconnecting
	for (i=0 ; i< g_maxclients.integer ; i++) {
		if ( level.clients[i].pers.connected == CON_CONNECTED ) {
			level.clients[i].pers.connected = CON_CONNECTING;
		}
	}

}

/*
=================
G_LogPrintf

Print to the logfile with a time stamp if it is open
=================
*/
void QDECL G_LogPrintf( const char *fmt, ... ) {
	va_list		argptr;
	char		string[1024];
	int			min, tens, sec;

	sec = level.time / 1000;

	min = sec / 60;
	sec -= min * 60;
	tens = sec / 10;
	sec -= tens * 10;

	Com_sprintf( string, sizeof(string), "%3i:%i%i ", min, tens, sec );

	va_start( argptr, fmt );
	Q_vsnprintf(string + 7, sizeof(string) - 7, fmt, argptr);
	va_end( argptr );

	if ( g_dedicated.integer ) {
		G_Printf( "%s", string + 7 );
	}

	if ( !level.logFile ) {
		return;
	}

	trap_FS_Write( string, strlen( string ), level.logFile );
}

/*
================
LogExit

Append information about this game to the log file
================
*/
void LogExit( const char *string ) {
	int				i, numSorted;
	gclient_t		*cl;
#ifdef MISSIONPACK
	qboolean won = qtrue;
#endif
	G_LogPrintf( "Exit: %s\n", string );

	level.intermissionQueued = level.time;

	// this will keep the clients from playing any voice sounds
	// that will get cut off when the queued intermission starts
	trap_SetConfigstring( CS_INTERMISSION, "1" );

	// don't send more than 32 scores (FIXME?)
	numSorted = level.numConnectedClients;
	if ( numSorted > 32 ) {
		numSorted = 32;
	}

	if ( g_gametype.integer >= GT_TEAM ) {
		G_LogPrintf( "red:%i  blue:%i\n",
			level.teamScores[TEAM_RED], level.teamScores[TEAM_BLUE] );
	}

	for (i=0 ; i < numSorted ; i++) {
		int		ping;

		cl = &level.clients[level.sortedClients[i]];

		if ( cl->sess.sessionTeam == TEAM_SPECTATOR ) {
			continue;
		}
		if ( cl->pers.connected == CON_CONNECTING ) {
			continue;
		}

		ping = cl->ps.ping < 999 ? cl->ps.ping : 999;

		G_LogPrintf( "score: %i  ping: %i  client: %i %s\n", cl->ps.persistant[PERS_SCORE], ping, level.sortedClients[i],	cl->pers.netname );

	}

#ifdef MISSIONPACK
	if (g_singlePlayer.integer) {
		if (g_gametype.integer >= GT_CTF) {
			won = level.teamScores[TEAM_RED] > level.teamScores[TEAM_BLUE];
		}
		trap_SendConsoleCommand( EXEC_APPEND, (won) ? "spWin\n" : "spLose\n" );
	}
#endif


}


/*
=================
CheckIntermissionExit

The level will stay at the intermission for a minimum of 5 seconds
If all players wish to continue, the level will then exit.
If one or more players have not acknowledged the continue, the game will
wait 10 seconds before going on.
=================
*/
void CheckIntermissionExit( void ) {ExitLevel();}

/*
=============
ScoreIsTied
=============
*/
qboolean ScoreIsTied( void ) {
	int		a, b;

	if ( level.numPlayingClients < 2 ) {
		return qfalse;
	}
	
	if ( g_gametype.integer >= GT_TEAM ) {
		return level.teamScores[TEAM_RED] == level.teamScores[TEAM_BLUE];
	}

	a = level.clients[level.sortedClients[0]].ps.persistant[PERS_SCORE];
	b = level.clients[level.sortedClients[1]].ps.persistant[PERS_SCORE];

	return a == b;
}

/*
=================
CheckExitRules

There will be a delay between the time the exit is qualified for
and the time everyone is moved to the intermission spot, so you
can see the last frag.
=================
*/
void CheckExitRules( void ) {
	int i;
	gclient_t *client;

	/* Team Rounds and both Battle Royale variants own their lifecycle. */
	if ( g_ascendantRounds.integer || g_ascendantBattleRoyale.integer
		|| ASC_TournamentEnabled() ) {
		return;
	}

	if ( level.intermissiontime ) {
		if ( level.time - level.intermissiontime > 10000 ) {
			ExitLevel();
		}
		return;
	}

	if ( level.intermissionQueued ) {
		if ( level.time - level.intermissionQueued >= INTERMISSION_DELAY_TIME ) {
			BeginIntermission();
			level.intermissionQueued = 0;
		}
		return;
	}

	if ( level.warmupTime ) {
		return;
	}

	if (
		( g_timelimit.integer > 0
			&& level.time - level.startTime >= g_timelimit.integer * 60000 )
		|| ( g_gametype.integer == GT_STRUGGLE
			&& g_timelimit.integer == 0
			&& ( g_ascendantModeRotation.integer || g_ascendantRandomMaps.integer )
			&& g_ascendantStruggleTime.integer > 0
			&& level.time - level.startTime >= g_ascendantStruggleTime.integer * 60000 )
	) {
		ZEQ_AI_ServerRoundCompleted();
		LogExit( "Timelimit hit." );
		return;
	}

	if ( g_fraglimit.integer <= 0 ) {
		return;
	}
	for ( i = 0; i < level.maxclients; i++ ) {
		client = &level.clients[i];
		if ( client->pers.connected != CON_CONNECTED ) continue;
		if ( client->sess.sessionTeam == TEAM_SPECTATOR ) continue;
		if ( client->ps.persistant[PERS_SCORE] < g_fraglimit.integer ) continue;
		ZEQ_AI_ServerRoundCompleted();
		LogExit( "Fraglimit hit." );
		return;
	}
}



/*
========================================================================

FUNCTIONS CALLED EVERY FRAME

========================================================================
*/


/* Ascendant bracket: the original Quake III tournament is only a rotating
 * two-player queue. This state is authoritative and is sent to every client
 * through a configstring so spectators and late joiners see the same tree. */
static int ascTournamentEntrants[16];
static int ascTournamentCurrent[16];
static int ascTournamentNext[16];
static int ascTournamentWinners[15];
static int ascTournamentSize;
static int ascTournamentRoundSize;
static int ascTournamentRound;
static int ascTournamentMatch;
static int ascTournamentResultCount;
static int ascTournamentPhase;
static int ascTournamentDeadline;
static int ascTournamentAdvanceAt;
static int ascTournamentChampion;
static int ascTournamentChampionStart;
static int ascTournamentFightStart;
static int ascTournamentLevelStart = -1;
static qboolean ascTournamentForfeited[MAX_CLIENTS];
static int ascTournamentFinalWins[2];
static qboolean ascTournamentMatchComplete;

/* 0 waiting, 1 fighting, 2 death animation, 3 champion,
 * 4 bracket intermission, 5 ten-second pre-fight countdown. */
#define ASC_TOURNAMENT_DEATH_HOLD 5000
#define ASC_TOURNAMENT_RESTART_DELAY 180000

static qboolean ASC_TournamentConnected(int clientNum);
#include "g_tournament_entries.inc"

qboolean ASC_TournamentEnabled( void ) {
	return g_gametype.integer == GT_TOURNAMENT
		&& g_ascendantTournament.integer;
}

/* The original tournament maps share the same central fighting platform. */
qboolean ASC_TournamentDuelSpawn(int clientNum,vec3_t origin,vec3_t angles) {
	char map[MAX_QPATH];
	vec3_t start,end,mins={-15,-15,MINS_Z},maxs={15,15,32};
	trace_t tr;
	int side;
	if (!ASC_TournamentEnabled() || ascTournamentPhase!=ASC_TOURNEY_INTRO
		|| !ASC_TournamentAllowedClient(clientNum)) return qfalse;
	trap_Cvar_VariableStringBuffer("mapname",map,sizeof(map));
	if (!ASC_ModeMapAllowed(ASC_MAP_TOURNAMENT,map)) return qfalse;
	side = clientNum==ASC_DuelClient(0) ? -1 : 1;
	if ( !Q_stricmp(map,"MoonGate") || !Q_stricmp(map,"MoonGateDay") ) {
		gentity_t *entry = G_Find(NULL, FOFS(targetname),
			side < 0 ? "asc_duel_start_1" : "asc_duel_start_2");
		if ( !entry ) return qfalse;
		VectorCopy(entry->s.origin,start);
		VectorCopy(start,end);
		start[2] += 64;
		end[2] -= 96;
		trap_Trace(&tr,start,mins,maxs,end,clientNum,MASK_PLAYERSOLID);
		if ( tr.startsolid || tr.allsolid || tr.fraction >= 1 || tr.plane.normal[2] < .8f
			|| fabs(tr.endpos[2]-entry->s.origin[2]) > 24 ) return qfalse;
		VectorCopy(tr.endpos,origin);
		origin[2] += 2;
		VectorCopy(entry->s.angles,angles);
		return qtrue;
	}
	VectorSet(start,-2157+side*62,23720,-12940);
	VectorCopy(start,end);
	end[2]=-13180;
	trap_Trace(&tr,start,mins,maxs,end,clientNum,MASK_PLAYERSOLID);
	if (tr.startsolid || tr.allsolid || tr.fraction>=1 || tr.plane.normal[2]<.8f
		|| fabs(tr.endpos[2]-(-13077-MINS_Z))>26) return qfalse;
	VectorCopy(tr.endpos,origin);
	origin[2]+=2;
	VectorSet(angles,0,side>0?180:0,0);
	return qtrue;
}

qboolean ASC_TournamentAllowedClient( int clientNum ) {
	if ( !ASC_TournamentEnabled() ) return qtrue;
	return (ascTournamentPhase == ASC_TOURNEY_FIGHT || ascTournamentPhase == ASC_TOURNEY_INTRO)
		&& clientNum >= 0 && clientNum < MAX_CLIENTS
		&& !ascTournamentForfeited[clientNum]
		&& ( clientNum == ASC_DuelClient(0)
			|| clientNum == ASC_DuelClient(1) );
}

qboolean ASC_TournamentInputLocked( int clientNum ) {
	if ( !ASC_TournamentEnabled()
		|| clientNum < 0 || clientNum >= MAX_CLIENTS ) return qfalse;
	if ( ascTournamentPhase == 3 )
		return clientNum == (ascEntryCap?ASC_DuelClient(ascTournamentChampion==ascTournamentCurrent[0]?0:1):ascTournamentChampion);
	if ( ascTournamentPhase != 5 ) return qfalse;
	return clientNum == ASC_DuelClient(0)
		|| clientNum == ASC_DuelClient(1);
}

void ASC_TournamentClientDisconnected( int clientNum ) {
	if ( ASC_TournamentEnabled() && ascTournamentPhase > 0
		&& clientNum >= 0 && clientNum < MAX_CLIENTS ) {
		ascTournamentForfeited[clientNum] = qtrue;
	}
}

static qboolean ASC_TournamentConnected( int clientNum ) {
	return clientNum >= 0 && clientNum < level.maxclients
		&& !ascTournamentForfeited[clientNum]
		&& level.clients[clientNum].pers.connected == CON_CONNECTED;
}

static void ASC_TournamentPublish( void ) {
	char state[MAX_INFO_STRING];
	char previous[MAX_INFO_STRING];
	int i;

	state[0] = '\0';
	Info_SetValueForKey( state, "active", "1" );
	Info_SetValueForKey( state, "size", va( "%d", ascTournamentSize ) );
	Info_SetValueForKey( state, "phase", va( "%d", ascTournamentPhase ) );
	Info_SetValueForKey(state,"rev",va("%d",ascLobbyRevision));
	if(ascEntryFill)Info_SetValueForKey(state,"fill",va("%d",ascEntryFill));
	if(ascTournamentPhase==ASC_TOURNEY_CHECKIN && ascEntryFill){
		char provisional[17];
		for(i=0;i<ascTournamentSize;i++){
			int clientNum=ascTournamentEntrants[i];
			provisional[i]=clientNum>=0 && clientNum<MAX_CLIENTS &&
				ascLobbyAutoBotSession[clientNum] &&
				ascLobbyAutoBotSession[clientNum]==level.clients[clientNum].pers.ascendantAdminSession?'1':'0';
		}
		provisional[ascTournamentSize]=0;
		Info_SetValueForKey(state,"auto",provisional);
	}
	if(ascAdminLiveRoster || ascTournamentPhase)Info_SetValueForKey(state,"locked","1");
	Info_SetValueForKey( state, "round", va( "%d", ascTournamentRound ) );
	Info_SetValueForKey( state, "match", va( "%d", ascTournamentMatch ) );
	Info_SetValueForKey( state, "end", va( "%d", ascTournamentDeadline ) );
	Info_SetValueForKey( state, "champ", va( "%d", ascEntryCap && ascTournamentChampion>=0?
		ASC_DuelClient(ascTournamentChampion==ascTournamentCurrent[0]?0:1):ascTournamentChampion ) );
	if(ascEntryCap){
		Info_SetValueForKey(state,"cap",va("%d",ascEntryCap));
		Info_SetValueForKey(state,"people",va("%d",ascEntryPeople));
		if(ascEntryShared)Info_SetValueForKey(state,"shared","1");
		if(ascEntryStartRequested)Info_SetValueForKey(state,"filling","1");
		Info_SetValueForKey(state,"ea",va("%d",ascTournamentCurrent[ascTournamentMatch*2]));
		Info_SetValueForKey(state,"eb",va("%d",ascTournamentCurrent[ascTournamentMatch*2+1]));
		Info_SetValueForKey(state,"ec",va("%d",ascTournamentChampion));
	}
	Info_SetValueForKey( state, "cstart", va( "%d", ascTournamentChampionStart ) );
	Info_SetValueForKey(state,"start",va("%d",ascTournamentFightStart));
	Info_SetValueForKey( state, "f0", va( "%d", ascTournamentFinalWins[0] ) );
	Info_SetValueForKey( state, "f1", va( "%d", ascTournamentFinalWins[1] ) );
	Info_SetValueForKey( state, "a", va( "%d",
		ascTournamentPhase ? ASC_DuelClient(0) : -1 ) );
	Info_SetValueForKey( state, "b", va( "%d",
		ascTournamentPhase ? ASC_DuelClient(1) : -1 ) );
	for ( i = 0; i < ascTournamentSize; i++ ) {
		Info_SetValueForKey( state, va( "p%d", i ),
			va( "%d", ascTournamentEntrants[i] ) );
	}
	for ( i = 0; i < ascTournamentSize - 1; i++ ) {
		Info_SetValueForKey( state, va( "w%d", i ),
			va( "%d", ascTournamentWinners[i] ) );
	}
	trap_GetConfigstring( CS_ASCENDANT_TOURNAMENT, previous,
		sizeof( previous ) );
	if ( Q_stricmp( previous, state ) ) {
		trap_SetConfigstring( CS_ASCENDANT_TOURNAMENT, state );
	}
}

static void ASC_TournamentReset( void ) {
	int i;
	for ( i = 0; i < 16; i++ ) {
		ascTournamentEntrants[i] = -1;
		ascTournamentCurrent[i] = -1;
		ascTournamentNext[i] = -1;
	}
	for ( i = 0; i < 15; i++ ) ascTournamentWinners[i] = -1;
	memset( ascTournamentForfeited, 0, sizeof( ascTournamentForfeited ) );
	ascTournamentSize = g_ascendantTournamentSize.integer >= 16 ? 16 : 8;
	ascTournamentRoundSize = ascTournamentSize;
	ascTournamentRound = 0;
	ascTournamentMatch = 0;
	ascTournamentResultCount = 0;
	ascTournamentPhase = ASC_TOURNEY_CHECKIN;
	ascLobbyRevision++;
	ascLobbyStartAt=ascLobbyDelay=0;
	ascTournamentDeadline = 0;
	ascTournamentAdvanceAt = 0;
	ascTournamentChampion = -1;
	ascTournamentChampionStart = 0;
	ascTournamentFightStart = 0;
	ascTournamentFinalWins[0] = 0;
	ascTournamentFinalWins[1] = 0;
	ascTournamentMatchComplete = qfalse;
	ascEntryStartRequested=qfalse;
	ASC_EntryResetDuel();
}

/* Advance empty branches without spawning a fighter or recording a win over a bye. */
static qboolean ASC_TournamentWalkover(int first,int second) {
	int winner;
	if(ASC_EntryConnected(first) && ASC_EntryConnected(second))return qfalse;
	winner=ASC_EntryConnected(first)?first:ASC_EntryConnected(second)?second:-1;
	ascTournamentWinners[ascTournamentSize-ascTournamentRoundSize+ascTournamentMatch]=winner;
	ascTournamentNext[ascTournamentMatch]=winner;
	ascTournamentMatchComplete=qtrue;
	if(ascTournamentRoundSize==2 && winner>=0)ascTournamentFinalWins[winner==first?0:1]=2;
	ascTournamentPhase=ASC_TOURNEY_BREAK;
	ascTournamentAdvanceAt=ascTournamentDeadline=level.time+750;
	ASC_TournamentPublish();
	return qtrue;
}

static void ASC_TournamentPrepareMatch( void ) {
	int i, first, second;
	first = ascTournamentCurrent[ascTournamentMatch * 2];
	second = ascTournamentCurrent[ascTournamentMatch * 2 + 1];
	if(ASC_TournamentWalkover(first,second))return;
	if(!ASC_EntrySetDuel(first,second)){
		ascTournamentPhase=ASC_TOURNEY_HANDOFF;
		ascTournamentDeadline=0;
		for(i=0;i<level.maxclients;i++)
			if(ASC_TournamentConnected(i)&&level.clients[i].sess.sessionTeam!=TEAM_SPECTATOR)
				SetTeam(&g_entities[i],"spectator");
		ASC_TournamentPublish();
		return;
	}
	first=ASC_DuelClient(0);second=ASC_DuelClient(1);
	ascTournamentPhase = ASC_TOURNEY_INTRO;
	ascTournamentFightStart = 0;
	ascTournamentDeadline = level.time + ASC_TOURNAMENT_COUNTDOWN + (ascEntryShared?5000:0);

	/* Seat spectators first, then spawn only the scheduled pair into the arena. */
	for ( i = 0; i < level.maxclients; i++ ) {
		if ( level.clients[i].pers.connected != CON_CONNECTED ) continue;
		if ( i != first && i != second
			&& level.clients[i].sess.sessionTeam != TEAM_SPECTATOR ) {
			SetTeam( &g_entities[i], "spectator" );
		}
	}
	if ( ASC_TournamentConnected( first )
		&& level.clients[first].sess.sessionTeam == TEAM_SPECTATOR )
		SetTeam( &g_entities[first], "free" );
	if ( ASC_TournamentConnected( second )
		&& level.clients[second].sess.sessionTeam == TEAM_SPECTATOR )
		SetTeam( &g_entities[second], "free" );
	if ( ASC_TournamentConnected( first ) && ASC_TournamentConnected( second ) ) {
		level.clients[first].ps.lockedTarget = second + 1;
		level.clients[first].ps.lockedPlayer = &level.clients[second].ps;
		level.clients[first].ps.lockedPosition = &g_entities[second].r.currentOrigin;
		level.clients[second].ps.lockedTarget = first + 1;
		level.clients[second].ps.lockedPlayer = &level.clients[first].ps;
		level.clients[second].ps.lockedPosition = &g_entities[first].r.currentOrigin;
	}
	ASC_TournamentInitializeSpectatorCameras( first, second, qtrue );
	ASC_TournamentPublish();
}

static void ASC_TournamentStartMatch( void ) {
	int first=ASC_DuelClient(0),second=ASC_DuelClient(1);
	int duelSeconds = g_ascendantTournamentTime.integer;
	if(!ASC_TournamentConnected(first)||!ASC_TournamentConnected(second)){
		ASC_TournamentPrepareMatch();
		return;
	}
	/* Old archived configurations may still say 30 seconds. */
	if ( duelSeconds < 180 ) duelSeconds = 180;
	ascTournamentPhase = ASC_TOURNEY_FIGHT;
	ascTournamentFightStart = level.time;
	ascTournamentDeadline = level.time + duelSeconds * 1000;
	if ( ASC_TournamentConnected( first )
		&& level.clients[first].sess.sessionTeam == TEAM_SPECTATOR )
		SetTeam( &g_entities[first], "free" );
	if ( ASC_TournamentConnected( second )
		&& level.clients[second].sess.sessionTeam == TEAM_SPECTATOR )
		SetTeam( &g_entities[second], "free" );
	if ( ASC_TournamentConnected( first ) && ASC_TournamentConnected( second ) ) {
		level.clients[first].ps.lockedTarget = second + 1;
		level.clients[first].ps.lockedPlayer = &level.clients[second].ps;
		level.clients[first].ps.lockedPosition = &g_entities[second].r.currentOrigin;
		level.clients[second].ps.lockedTarget = first + 1;
		level.clients[second].ps.lockedPlayer = &level.clients[first].ps;
		level.clients[second].ps.lockedPosition = &g_entities[first].r.currentOrigin;
	}
	ASC_TournamentInitializeSpectatorCameras( first, second, qfalse );
	ASC_TournamentPublish();
}

static void ASC_TournamentFinishMatch( int winner ) {
	int first = ascTournamentCurrent[ascTournamentMatch * 2];
	int second = ascTournamentCurrent[ascTournamentMatch * 2 + 1];
	int loser = winner == first ? second : first;
	ascTournamentMatchComplete = qtrue;
	if ( ascTournamentRoundSize == 2 ) {
		int finalist = winner == first ? 0 : 1;
		ascTournamentFinalWins[finalist]++;
		/* A disconnected finalist cannot play the remaining bouts. */
		if ( !ASC_EntryConnected( loser ) )
			ascTournamentFinalWins[finalist] = 2;
		ascTournamentMatchComplete = ascTournamentFinalWins[finalist] >= 2;
	}
	if ( ascTournamentMatchComplete ) {
		ascTournamentWinners[ascTournamentSize - ascTournamentRoundSize
			+ ascTournamentMatch] = winner;
		ascTournamentResultCount++;
		ascTournamentNext[ascTournamentMatch] = winner;
	}
	ascTournamentPhase = 2;
	/* Keep both entities in the arena until the defeat animation finishes. */
	ascTournamentAdvanceAt = level.time + ASC_TOURNAMENT_DEATH_HOLD;
	ascTournamentDeadline = ascTournamentAdvanceAt;
	trap_SendServerCommand( -1,
		ascTournamentMatchComplete
			? "cp \"TOURNAMENT MATCH COMPLETE\""
			: "cp \"FINAL - NEXT BOUT\"" );
	ASC_TournamentPublish();
}

#include "g_admin_tournament.inc"

static void ASC_TournamentFrame( void ) {
	int i, count, first, second, winner;
	qboolean filling;
	gclient_t *client;
	if ( !ASC_TournamentEnabled() ) return;
	if ( ascTournamentLevelStart != level.startTime ) {
		ascTournamentLevelStart = level.startTime;
		ASC_TournamentReset();
		ascEntryFill=g_ascendantAutoFill.integer?17:0;
	}
	if ( ascTournamentPhase == ASC_TOURNEY_CHECKIN ) {
		count=ASC_LobbyRefresh();
		filling=ASC_LobbyFillBots(count);
		count=ASC_LobbyRefresh();
		if(!filling && (ascEntryStartRequested || ASC_LobbyReady(count)) && count>=2)
			ASC_LobbyBegin();
		else ASC_TournamentPublish();
		return;
	}
	if(ascTournamentPhase==ASC_TOURNEY_HANDOFF){
		ASC_TournamentPrepareMatch();
		return;
	}
	if ( ascTournamentPhase == 3 ) {
		if ( level.time >= ascTournamentDeadline ) {
			for ( i = 0; i < level.maxclients; i++ ) {
				if ( level.clients[i].pers.connected == CON_CONNECTED
					&& level.clients[i].sess.sessionTeam != TEAM_SPECTATOR ) {
					SetTeam( &g_entities[i], "spectator" );
				}
			}
			ASC_TournamentReset();
			trap_SendServerCommand( -1,
				"cp \"NEW ASCENDANT TOURNAMENT\"" );
			ASC_TournamentPublish();
		}
		return;
	}
	if ( ascTournamentPhase == 2 ) {
		if ( level.time < ascTournamentAdvanceAt ) return;
		/* The loser has finished dying; now show the result bracket. */
		for ( i = 0; i < level.maxclients; i++ ) {
			if ( level.clients[i].pers.connected == CON_CONNECTED
				&& level.clients[i].sess.sessionTeam != TEAM_SPECTATOR
				&& !( ascTournamentRoundSize == 2
					&& ascTournamentMatchComplete
					&& i == ASC_DuelClient(ascTournamentNext[ascTournamentMatch]==ascTournamentCurrent[0]?0:1) ) ) {
				SetTeam( &g_entities[i], "spectator" );
			}
		}
		ascTournamentPhase = 4;
		ascTournamentAdvanceAt = level.time + ASC_TOURNAMENT_BRACKET_HOLD;
		ascTournamentDeadline = ascTournamentAdvanceAt;
		ASC_TournamentPublish();
		return;
	}
	if ( ascTournamentPhase == 4 ) {
		if ( level.time < ascTournamentAdvanceAt ) return;
		if ( !ascTournamentMatchComplete ) {
			ASC_TournamentPrepareMatch();
			return;
		}
		ascTournamentMatch++;
		if ( ascTournamentMatch >= ascTournamentRoundSize / 2 ) {
			ascTournamentRoundSize /= 2;
			if ( ascTournamentRoundSize == 1 ) {
				ascTournamentChampion = ascTournamentNext[0];
				if(ascTournamentChampion<0){
					ASC_TournamentReset();
					ASC_TournamentPublish();
					return;
				}
				for (i=0;i<ascTournamentSize;i++) {
					int entrant=ascTournamentEntrants[i];
					if (ASC_EntryConnected(entrant) && !(ascEntryShared && ASC_Entry(entrant))){
						int owner=ASC_EntryOwner(entrant);
						int previous;
						for(previous=0;previous<i;previous++)
							if(ASC_EntryConnected(ascTournamentEntrants[previous])&&ASC_EntryOwner(ascTournamentEntrants[previous])==owner)break;
						if(previous==i&&ASC_TournamentConnected(owner))
							ASC_ProfileResult(owner,AP_TOURNAMENT,owner==ASC_EntryOwner(ascTournamentChampion));
					}
				}
				ascTournamentMatch = 0;
				ascTournamentPhase = 3;
				ascTournamentChampionStart = level.time;
				ascTournamentDeadline = level.time + ASC_TOURNAMENT_RESTART_DELAY;
				ASC_TournamentInitializeSpectatorCameras(
					ASC_DuelClient(ascTournamentChampion==ascTournamentCurrent[0]?0:1),
					ASC_DuelClient(ascTournamentChampion==ascTournamentCurrent[0]?0:1), qtrue );
				ASC_TournamentPublish();
				return;
			}
			for ( i = 0; i < ascTournamentRoundSize; i++ ) {
				ascTournamentCurrent[i] = ascTournamentNext[i];
				ascTournamentNext[i] = -1;
			}
			ascTournamentRound++;
			ascTournamentMatch = 0;
		}
		ASC_TournamentPrepareMatch();
		return;
	}
	if ( ascTournamentPhase == 5 ) {
		if ( level.time >= ascTournamentDeadline ) ASC_TournamentStartMatch();
		return;
	}
	first=ASC_DuelClient(0);second=ASC_DuelClient(1);
	if(ascEntryCap && (!ASC_TournamentConnected(first)||!ASC_TournamentConnected(second))){
		if(!ASC_TournamentWalkover(ascTournamentCurrent[ascTournamentMatch*2],ascTournamentCurrent[ascTournamentMatch*2+1]))
			ASC_TournamentPrepareMatch();
		return;
	}
	ASC_TournamentInitializeSpectatorCameras( first, second, qfalse );
	if ( !ASC_TournamentConnected( first )
		&& !ASC_TournamentConnected( second ) ) {
		ASC_TournamentWalkover(first,second);
		return;
	}
	if ( !ASC_TournamentConnected( first ) ) winner = second;
	else if ( !ASC_TournamentConnected( second ) ) winner = first;
	else if ( level.clients[first].sess.sessionTeam == TEAM_SPECTATOR )
		winner = second;
	else if ( level.clients[second].sess.sessionTeam == TEAM_SPECTATOR )
		winner = first;
	else {
		client = &level.clients[first];
		if ( client->ps.bitFlags & isDead ) winner = second;
		else if ( level.clients[second].ps.bitFlags & isDead ) winner = first;
		else if ( level.time >= ascTournamentDeadline ) {
			/* A timed duel goes to the fighter with more health remaining. */
			winner = (float)client->ps.powerLevel[plHealth] /
				Com_Clamp(1,2147483647.0f,client->ps.powerLevel[plMaximum])
				>= (float)level.clients[second].ps.powerLevel[plHealth] /
				Com_Clamp(1,2147483647.0f,level.clients[second].ps.powerLevel[plMaximum])
				? first : second;
		} else return;
	}
	ASC_TournamentFinishMatch(ascTournamentCurrent[ascTournamentMatch*2+(winner==first?0:1)]);
}

/*
=============
CheckTournament

Once a frame, check for changes in tournement player state
=============
*/
void CheckTournament( void ) {
	if ( ASC_TournamentEnabled() ) return;
	// check because we run 3 game frames before calling Connect and/or ClientBegin
	// for clients on a map_restart
	if ( level.numPlayingClients == 0 ) {
		return;
	}

	if ( g_gametype.integer == GT_TOURNAMENT ) {

		// pull in a spectator if needed
		if ( level.numPlayingClients < 2 ) {
			AddTournamentPlayer();
		}

		// if we don't have two players, go back to "waiting for players"
		if ( level.numPlayingClients != 2 ) {
			if ( level.warmupTime != -1 ) {
				level.warmupTime = -1;
				trap_SetConfigstring( CS_WARMUP, va("%i", level.warmupTime) );
				G_LogPrintf( "Warmup:\n" );
			}
			return;
		}

		if ( level.warmupTime == 0 ) {
			return;
		}

		// if the warmup is changed at the console, restart it
		if ( g_warmup.modificationCount != level.warmupModificationCount ) {
			level.warmupModificationCount = g_warmup.modificationCount;
			level.warmupTime = -1;
		}

		// if all players have arrived, start the countdown
		if ( level.warmupTime < 0 ) {
			if ( level.numPlayingClients == 2 ) {
				// fudge by -1 to account for extra delays
				if ( g_warmup.integer > 1 ) {
					level.warmupTime = level.time + ( g_warmup.integer - 1 ) * 1000;
				} else {
					level.warmupTime = 0;
				}
				trap_SetConfigstring( CS_WARMUP, va("%i", level.warmupTime) );
			}
			return;
		}

		// if the warmup time has counted down, restart
		if ( level.time > level.warmupTime ) {
			level.warmupTime += 10000;
			trap_Cvar_Set( "g_restarted", "1" );
			trap_SendConsoleCommand( EXEC_APPEND, "map_restart 0\n" );
			level.restarted = qtrue;
			return;
		}
	} else if ( g_gametype.integer != GT_SINGLE_PLAYER && level.warmupTime != 0 ) {
		int		counts[TEAM_NUM_TEAMS];
		qboolean	notEnough = qfalse;

		if ( g_gametype.integer > GT_TEAM ) {
			counts[TEAM_BLUE] = TeamCount( -1, TEAM_BLUE );
			counts[TEAM_RED] = TeamCount( -1, TEAM_RED );

			if (counts[TEAM_RED] < 1 || counts[TEAM_BLUE] < 1) {
				notEnough = qtrue;
			}
		} else if ( level.numPlayingClients < 2 ) {
			notEnough = qtrue;
		}

		if ( notEnough ) {
			if ( level.warmupTime != -1 ) {
				level.warmupTime = -1;
				trap_SetConfigstring( CS_WARMUP, va("%i", level.warmupTime) );
				G_LogPrintf( "Warmup:\n" );
			}
			return; // still waiting for team members
		}

		if ( level.warmupTime == 0 ) {
			return;
		}

		// if the warmup is changed at the console, restart it
		if ( g_warmup.modificationCount != level.warmupModificationCount ) {
			level.warmupModificationCount = g_warmup.modificationCount;
			level.warmupTime = -1;
		}

		// if all players have arrived, start the countdown
		if ( level.warmupTime < 0 ) {
			// fudge by -1 to account for extra delays
			level.warmupTime = level.time + ( g_warmup.integer - 1 ) * 1000;
			trap_SetConfigstring( CS_WARMUP, va("%i", level.warmupTime) );
			return;
		}

		// if the warmup time has counted down, restart
		if ( level.time > level.warmupTime ) {
			level.warmupTime += 10000;
			trap_Cvar_Set( "g_restarted", "1" );
			trap_SendConsoleCommand( EXEC_APPEND, "map_restart 0\n" );
			level.restarted = qtrue;
			return;
		}
	}
}


/*
==================
CheckVote
==================
*/
void CheckVote( void ) {
	if ( level.voteExecuteTime && level.voteExecuteTime < level.time ) {
		level.voteExecuteTime = 0;
		trap_SendConsoleCommand( EXEC_APPEND, va("%s\n", level.voteString ) );
	}
	if ( !level.voteTime ) {
		return;
	}
	if ( level.time - level.voteTime >= VOTE_TIME ) {
		trap_SendServerCommand( -1, "print \"Vote failed.\n\"" );
	} else {
		// ATVI Q3 1.32 Patch #9, WNF
		if ( level.voteYes > level.numVotingClients/2 ) {
			// execute the command, then remove the vote
			trap_SendServerCommand( -1, "print \"Vote passed.\n\"" );
			level.voteExecuteTime = level.time + 3000;
		} else if ( level.voteNo >= level.numVotingClients/2 ) {
			// same behavior as a timeout
			trap_SendServerCommand( -1, "print \"Vote failed.\n\"" );
		} else {
			// still waiting for a majority
			return;
		}
	}
	level.voteTime = 0;
	trap_SetConfigstring( CS_VOTE_TIME, "" );

}

/*
==================
PrintTeam
==================
*/
void PrintTeam(int team, char *message) {
	int i;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		if (level.clients[i].sess.sessionTeam != team)
			continue;
		trap_SendServerCommand( i, message );
	}
}

/*
==================
SetLeader
==================
*/
void SetLeader(int team, int client) {
	int i;

	if ( level.clients[client].pers.connected == CON_DISCONNECTED ) {
		PrintTeam(team, va("print \"%s is not connected\n\"", level.clients[client].pers.netname) );
		return;
	}
	if (level.clients[client].sess.sessionTeam != team) {
		PrintTeam(team, va("print \"%s is not on the team anymore\n\"", level.clients[client].pers.netname) );
		return;
	}
	for ( i = 0 ; i < level.maxclients ; i++ ) {
		if (level.clients[i].sess.sessionTeam != team)
			continue;
		if (level.clients[i].sess.teamLeader) {
			level.clients[i].sess.teamLeader = qfalse;
			ClientUserinfoChanged(i);
		}
	}
	level.clients[client].sess.teamLeader = qtrue;
	ClientUserinfoChanged( client );
	PrintTeam(team, va("print \"%s is the new team leader\n\"", level.clients[client].pers.netname) );
}

/*
==================
CheckTeamLeader
==================
*/
void CheckTeamLeader( int team ) {}

/*
==================
CheckTeamVote
==================
*/
void CheckTeamVote( int team ) {
	int cs_offset;

	if ( team == TEAM_RED )
		cs_offset = 0;
	else if ( team == TEAM_BLUE )
		cs_offset = 1;
	else
		return;

	if ( !level.teamVoteTime[cs_offset] ) {
		return;
	}
	if ( level.time - level.teamVoteTime[cs_offset] >= VOTE_TIME ) {
		trap_SendServerCommand( -1, "print \"Team vote failed.\n\"" );
	} else {
		if ( level.teamVoteYes[cs_offset] > level.numteamVotingClients[cs_offset]/2 ) {
			// execute the command, then remove the vote
			trap_SendServerCommand( -1, "print \"Team vote passed.\n\"" );
			//
			if ( !Q_strncmp( "leader", level.teamVoteString[cs_offset], 6) ) {
				//set the team leader
				SetLeader(team, atoi(level.teamVoteString[cs_offset] + 7));
			}
			else {
				trap_SendConsoleCommand( EXEC_APPEND, va("%s\n", level.teamVoteString[cs_offset] ) );
			}
		} else if ( level.teamVoteNo[cs_offset] >= level.numteamVotingClients[cs_offset]/2 ) {
			// same behavior as a timeout
			trap_SendServerCommand( -1, "print \"Team vote failed.\n\"" );
		} else {
			// still waiting for a majority
			return;
		}
	}
	level.teamVoteTime[cs_offset] = 0;
	trap_SetConfigstring( CS_TEAMVOTE_TIME + cs_offset, "" );

}


/*
==================
CheckCvars
==================
*/
void CheckCvars( void ) {
	static int lastMod = -1;

	if ( g_password.modificationCount != lastMod ) {
		lastMod = g_password.modificationCount;
		if ( *g_password.string && Q_stricmp( g_password.string, "none" ) ) {
			trap_Cvar_Set( "g_needpass", "1" );
		} else {
			trap_Cvar_Set( "g_needpass", "0" );
		}
	}
}

/*
=============
G_RunThink

Runs thinking code for this frame if necessary
=============
*/
void G_RunThink (gentity_t *ent) {
	float	thinktime;

	thinktime = ent->nextthink;
	if (thinktime <= 0) {
		return;
	}
	if (thinktime > level.time) {
		return;
	}
	
	ent->nextthink = 0;
	if (!ent->think) {
		G_Error ( "NULL ent->think");
	}
	ent->think (ent);
}

/*
================
G_RunFrame

Advances the non-player objects in the world
================
*/
void G_RunFrame( int levelTime ) {
	int			i;
	gentity_t	*ent;
	int			msec;
	int start, end;

	// if we are waiting for the level to restart, do nothing
	if ( level.restarted ) {
		return;
	}

	level.framenum++;
	level.previousTime = level.time;
	level.time = levelTime;
	msec = level.time - level.previousTime;
	G_KODroneFrame();

	// get any cvar changes
	G_UpdateCvars();

	//
	// go through all allocated objects
	//
	start = trap_Milliseconds();
	ent = &g_entities[0];
	for (i=0 ; i<level.num_entities ; i++, ent++) {
		if ( !ent->inuse ) {
			continue;
		}

		// clear events that are too old
		if ( level.time - ent->eventTime > EVENT_VALID_MSEC ) {
			if ( ent->s.event ) {
				ent->s.event = 0;	// &= EV_EVENT_BITS;
				if ( ent->client ) {
					ent->client->ps.externalEvent = 0;
					// predicted events should never be set to zero
					//ent->client->ps.events[0] = 0;
					//ent->client->ps.events[1] = 0;
				}
			}
			if ( ent->freeAfterEvent ) {
				G_FreeEntity( ent );
				continue;
			} else if ( ent->unlinkAfterEvent ) {
				ent->unlinkAfterEvent = qfalse;
				trap_UnlinkEntity( ent );
			}
		}

		// temporary entities don't think
		if ( ent->freeAfterEvent ) {
			continue;
		}

		if ( !ent->r.linked && ent->neverFree ) {
			continue;
		}

		if ( ent->s.eType == ET_MISSILE ) {
			G_RunUserMissile( ent );
			continue;
		}
		if ( ent->s.eType == ET_EXPLOSION ) {
			G_RunUserExplosion( ent );
			continue;
		}
		if ( ent->s.eType == ET_BEAMHEAD ) {
			G_RunUserMissile( ent );
		}

		if ( ent->s.eType == ET_SKIMMER ) {
			G_RunUserSkimmer( ent );
		}

		if ( ent->s.eType == ET_RIFT ) {
			G_RunRiftWeaponClass( ent );
		}

		if ( ent->s.eType == ET_TORCH ) {
			G_RunUserTorch( ent );
		}
		if ( ent->s.eType == ET_MOVER ) {
			G_RunMover( ent );
			continue;
		}

		if ( i < MAX_CLIENTS ) {
			G_RunClient( ent );
			continue;
		}

		G_RunThink( ent );
	}
	end = trap_Milliseconds();

	start = trap_Milliseconds();
	/* Resolve gas before vehicle ejection and the outgoing player snapshots. */
	G_BRUpdateStorm();
	G_ShuttleFrame();
	// perform final fixups on the players
	ent = &g_entities[0];
	for (i=0 ; i < level.maxclients ; i++, ent++ ) {
		if ( ent->inuse ) {
			ClientEndFrame( ent );
		}
	}
	end = trap_Milliseconds();

	G_RadarUpdateCS();
	ZEQ_AI_RoundsUpdate();
	ZEQ_AI_ServerFrame();
	ASC_TournamentFrame();

	// see if it is time to do a tournement restart
	CheckTournament();

	// see if it is time to end the level
	CheckExitRules();

	// update to team status?
	CheckTeamStatus();

	// cancel vote if timed out
	CheckVote();

	// check team votes
	CheckTeamVote( TEAM_RED );
	CheckTeamVote( TEAM_BLUE );

	// for tracking changes
	CheckCvars();

	if (g_listEntity.integer) {
		for (i = 0; i < MAX_GENTITIES; i++) {
			G_Printf("%4i: %s\n", i, g_entities[i].classname);
		}
		trap_Cvar_Set("g_listEntity", "0");
	}
}
