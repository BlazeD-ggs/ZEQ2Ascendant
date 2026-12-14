#ifndef ZEQ_AI_TEAM_H
#define ZEQ_AI_TEAM_H

typedef enum {
	ZEQ_AI_TEAM_FREE = 0,
	ZEQ_AI_TEAM_RED,
	ZEQ_AI_TEAM_BLUE,
	ZEQ_AI_TEAM_GREEN,
	ZEQ_AI_TEAM_DUO_A,
	ZEQ_AI_TEAM_DUO_B,
	ZEQ_AI_TEAM_DUO_C,
	ZEQ_AI_TEAM_DUO_D,
	ZEQ_AI_TEAM_DUO_E,
	ZEQ_AI_TEAM_DUO_F,
	ZEQ_AI_TEAM_DUO_G,
	ZEQ_AI_TEAM_DUO_H,
	ZEQ_AI_TEAM_DUO_I,
	ZEQ_AI_TEAM_DUO_J,
	ZEQ_AI_TEAM_DUO_K,
	ZEQ_AI_TEAM_DUO_L,
	ZEQ_AI_TEAM_DUO_M,
	ZEQ_AI_TEAM_DUO_N,
	ZEQ_AI_TEAM_DUO_O,
	ZEQ_AI_TEAM_DUO_P
} zeqAITeam_t;

#define ZEQ_AI_DUO_TEAM_FIRST ZEQ_AI_TEAM_DUO_A
/* The supported 16-player target yields eight complete duo teams.  Keep the
 * later enum values reserved so older userinfo/protocol data stays stable. */
#define ZEQ_AI_DUO_TEAM_COUNT 32
#define ZEQ_AI_DUO_TEAM_LAST (ZEQ_AI_DUO_TEAM_FIRST+ZEQ_AI_DUO_TEAM_COUNT-1)
#define ZEQ_AI_POWER_TEAM_MAX 8

typedef enum {
	ZEQ_AI_ROUND_BREAK_NONE = 0,
	ZEQ_AI_ROUND_BREAK_ROUND,
	ZEQ_AI_ROUND_BREAK_MATCH
} zeqAIRoundBreak_t;

void ZEQ_AI_TeamSyncClient(
	int clientNum,
	char *userinfo
);

void ZEQ_AI_TeamClearClient( int clientNum );

qboolean ZEQ_AI_TeamSet(
	gentity_t *entity,
	const char *teamName
);

zeqAITeam_t ZEQ_AI_TeamGet(
	const gentity_t *entity
);

const char *ZEQ_AI_TeamName(
	zeqAITeam_t team
);

qboolean ZEQ_AI_AreAllies(
	gentity_t *first,
	gentity_t *second
);

void ZEQ_AI_TeamPrintRoster(
	gentity_t *viewer
);

void ZEQ_AI_RoundsReset( void );
qboolean ZEQ_AI_PowerRingThrowRoute(const vec3_t origin, vec3_t stand, vec3_t outward);
qboolean ZEQ_AI_PowerRingAvailable(void);
qboolean ZEQ_AI_PowerRingSafePoint(const vec3_t point, float margin);
void ZEQ_AI_RoundsUpdate( void );
qboolean ZEQ_AI_RoundsHoldRespawn( void );
qboolean ZEQ_AI_RoundsHandleDeath( gentity_t *entity );
void ZEQ_AI_RoundsPrepareClient( gentity_t *entity );
void ZEQ_AI_RoundsSpectate( gentity_t *entity );
qboolean ZEQ_AI_RoundsClaimReplacementSlot( gentity_t *entity );
void ZEQ_AI_BattleRoyaleSpectate( gentity_t *entity );
qboolean ZEQ_AI_RoundsInputLocked( const gentity_t *entity );
gentity_t *ZEQ_AI_RoundsSelectSpawnPoint(
	gentity_t *entity,
	vec3_t origin,
	vec3_t angles
);
int ZEQ_AI_RoundsGetAssists( int clientNum );
int ZEQ_AI_RoundsGetKills( int clientNum );
int ZEQ_AI_RoundsGetDeaths( int clientNum );
void ZEQ_AI_RoundsRecordDamageSource( int victimNum, int attackerNum );
void ZEQ_AI_PowerRecordLaunch(int victim,int attacker);
void ZEQ_AI_PowerCancelLaunch(int victim);
zeqAIRoundBreak_t ZEQ_AI_RoundsGetBreakType( void );
int ZEQ_AI_RoundsGetBreakRemaining( void );

#endif
