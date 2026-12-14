/* Damage queues can be consumed before the next AI thought. Keep confirmed
 * impacts independent of those queues, with life/session ownership checks. */
typedef struct {
	int attacker, until, victimSession, victimSpawn, attackerSession, attackerSpawn;
} ascAIImpact_t;
static ascAIImpact_t ascAIImpacts[MAX_CLIENTS];

void ZEQ_AI_NotifyDamageImpact(int victimNum,int attackerNum) {
	gentity_t *victim,*attacker;
	ascAIImpact_t *s;
	if (victimNum<0 || victimNum>=level.maxclients || attackerNum<0
		|| attackerNum>=level.maxclients || victimNum==attackerNum) return;
	victim=&g_entities[victimNum]; attacker=&g_entities[attackerNum];
	if (!(victim->r.svFlags & SVF_BOT) || !victim->inuse || !victim->client
		|| victim->client->pers.connected!=CON_CONNECTED
		|| victim->client->sess.sessionTeam==TEAM_SPECTATOR
		|| !ZEQ_AI_TargetUsableForBot(victim,attacker)
		|| ZEQ_AI_AreAllies(victim,attacker)) return;
	s=&ascAIImpacts[victimNum];
	s->attacker=attackerNum+1; s->until=level.time+4500;
	s->victimSession=victim->client->pers.enterTime;
	s->victimSpawn=victim->client->ps.persistant[PERS_SPAWN_COUNT];
	s->attackerSession=attacker->client->pers.enterTime;
	s->attackerSpawn=attacker->client->ps.persistant[PERS_SPAWN_COUNT];
}

static gentity_t *ASC_AIRecentImpact(gentity_t *bot) {
	ascAIImpact_t *s;
	gentity_t *attacker;
	int n;
	if(!bot || !bot->client) return NULL;
	n=(int)(bot-g_entities);
	if(n<0 || n>=level.maxclients) return NULL;
	s=&ascAIImpacts[n];
	if(s->attacker<=0 || s->attacker>level.maxclients || level.time>=s->until) return NULL;
	attacker=&g_entities[s->attacker-1];
	if(s->victimSession!=bot->client->pers.enterTime
		|| s->victimSpawn!=bot->client->ps.persistant[PERS_SPAWN_COUNT]
		|| !attacker->client || s->attackerSession!=attacker->client->pers.enterTime
		|| s->attackerSpawn!=attacker->client->ps.persistant[PERS_SPAWN_COUNT]
		|| !ZEQ_AI_TargetUsableForBot(bot,attacker) || ZEQ_AI_AreAllies(bot,attacker)) {
		memset(s,0,sizeof(*s)); return NULL;
	}
	return attacker;
}
