/* Session/life scoped launch evidence. A lock target is never attribution. */
typedef struct {
	int attacker, time, attackerSession, attackerSpawn, victimSession, victimSpawn;
} ascTopLaunch_t;
static ascTopLaunch_t ascTopLaunch[MAX_CLIENTS];
static int ascTopConfirmedKiller[MAX_CLIENTS];

void ZEQ_AI_PowerCancelLaunch(int victim) {
	if(victim>=0 && victim<MAX_CLIENTS) memset(&ascTopLaunch[victim],0,sizeof(ascTopLaunch[victim]));
}

void ZEQ_AI_PowerRecordLaunch(int victim,int attacker) {
	gentity_t *v,*a;
	ascTopLaunch_t *r;
	if(!g_ascendantBattleRoyale.integer || !g_ascendantPowerTournament.integer
		|| victim<0 || victim>=level.maxclients) return;
	/* New momentum supersedes old evidence even when its source is world,
	 * self or allied: never award the old enemy a later unrelated fall. */
	ZEQ_AI_PowerCancelLaunch(victim);
	if(attacker<0 || attacker>=level.maxclients || victim==attacker) return;
	v=&g_entities[victim];a=&g_entities[attacker];
	if(!v->inuse || !v->client || !a->inuse || !a->client
		|| v->client->pers.connected!=CON_CONNECTED || a->client->pers.connected!=CON_CONNECTED
		|| ZEQ_AI_AreAllies(v,a)) return;
	r=&ascTopLaunch[victim];r->attacker=attacker+1;r->time=level.time;
	r->attackerSession=a->client->pers.enterTime;r->attackerSpawn=a->client->ps.persistant[PERS_SPAWN_COUNT];
	r->victimSession=v->client->pers.enterTime;r->victimSpawn=v->client->ps.persistant[PERS_SPAWN_COUNT];
}

static int ASC_TopLaunchAttacker(int victim) {
	ascTopLaunch_t *r=&ascTopLaunch[victim];
	gentity_t *v=&g_entities[victim],*a;
	int n=r->attacker-1;
	if(n<0 || n>=level.maxclients || level.time<r->time || level.time-r->time>15000) return -1;
	a=&g_entities[n];
	if(!v->inuse || !v->client || v->client->pers.connected!=CON_CONNECTED
		|| !a->inuse || !a->client || a->client->pers.connected!=CON_CONNECTED
		|| v->client->pers.enterTime!=r->victimSession || a->client->pers.enterTime!=r->attackerSession
		|| v->client->ps.persistant[PERS_SPAWN_COUNT]!=r->victimSpawn
		|| a->client->ps.persistant[PERS_SPAWN_COUNT]!=r->attackerSpawn || ZEQ_AI_AreAllies(v,a)) return -1;
	return n;
}

static void ASC_TopAnnounceRingOut(int victim,int attacker) {
	int i,remaining=0,team=(int)ZEQ_AI_TeamGet(&g_entities[victim]);
	for(i=0;i<level.maxclients;i++) {
		gentity_t *e=&g_entities[i];
		if(i!=victim && zeqAIRoundParticipant[i] && !zeqAIRoundEliminated[i]
			&& e->inuse && e->client && e->client->pers.connected==CON_CONNECTED
			&& e->client->sess.sessionTeam!=TEAM_SPECTATOR && !(e->client->ps.bitFlags & isDead)
			&& (int)ZEQ_AI_TeamGet(e)==team) remaining++;
	}
	trap_SendServerCommand(-1,va("asc_topout %d %d %d %d",victim,attacker,team-ZEQ_AI_DUO_TEAM_FIRST,remaining));
}
