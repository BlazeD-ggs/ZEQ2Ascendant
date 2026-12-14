/* Remember the exact mutually locked opponent BEFORE human Soar. A free-flight
 * encounter must never nominate a new pursuer. Stored only on the server. */
typedef struct {
	int opponent, seenAt, since, lastCheck;
	int session, spawn, opponentSession, opponentSpawn;
} ascHumanEscape_t;
static ascHumanEscape_t ascHumanEscapes[MAX_CLIENTS];

static qboolean ASC_HumanEscapePairValid(gentity_t *human, gentity_t *bot) {
	ascHumanEscape_t *s;
	int n;
	if (!human || !human->client || !bot || !bot->client) return qfalse;
	n=(int)(human-g_entities);
	if (n<0 || n>=level.maxclients || (human->r.svFlags & SVF_BOT)
		|| !(bot->r.svFlags & SVF_BOT)) return qfalse;
	s=&ascHumanEscapes[n];
	return s->opponent==(int)(bot-g_entities)+1
		&& s->session==human->client->pers.enterTime
		&& s->spawn==human->client->ps.persistant[PERS_SPAWN_COUNT]
		&& s->opponentSession==bot->client->pers.enterTime
		&& s->opponentSpawn==bot->client->ps.persistant[PERS_SPAWN_COUNT]
		&& level.time>=s->seenAt && level.time-s->seenAt<=8000
		&& (human->client->ps.lockedTarget==0 || human->client->ps.lockedTarget==s->opponent)
		&& (bot->client->ps.lockedTarget==0 || bot->client->ps.lockedTarget==n+1)
		&& human->inuse && bot->inuse
		&& human->client->pers.connected==CON_CONNECTED
		&& bot->client->pers.connected==CON_CONNECTED
		&& human->client->sess.sessionTeam!=TEAM_SPECTATOR
		&& bot->client->sess.sessionTeam!=TEAM_SPECTATOR
		&& !(human->client->ps.bitFlags & (isDead|isUnconcious|isCrashed))
		&& !(bot->client->ps.bitFlags & (isDead|isUnconcious|isCrashed))
		&& !ZEQ_AI_AreAllies(human,bot);
}

static gentity_t *ASC_ObserveHumanEscape(gentity_t *human) {
	ascHumanEscape_t *s;
	gentity_t *bot;
	playerState_t *ps;
	vec3_t away, velocity;
	float distance, speed;
	trace_t tr;
	int n, opponent;
	if (!human || !human->client || (human->r.svFlags & SVF_BOT)) return NULL;
	n=(int)(human-g_entities);
	if (n<0 || n>=level.maxclients) return NULL;
	ps=&human->client->ps; s=&ascHumanEscapes[n];
	opponent=ps->lockedTarget-1;
	if (opponent>=0 && opponent<level.maxclients && opponent!=n
		&& !(ps->bitFlags & (usingSoar|isDead|isUnconcious|isCrashed))
		&& ps->stats[stSoarPursuitTime]<=0) {
		bot=&g_entities[opponent];
		if (bot->inuse && bot->client && (bot->r.svFlags & SVF_BOT)
			&& bot->client->ps.lockedTarget==n+1 && !ZEQ_AI_AreAllies(human,bot)) {
			s->opponent=opponent+1; s->seenAt=level.time; s->since=0;
			s->session=human->client->pers.enterTime; s->spawn=ps->persistant[PERS_SPAWN_COUNT];
			s->opponentSession=bot->client->pers.enterTime;
			s->opponentSpawn=bot->client->ps.persistant[PERS_SPAWN_COUNT];
		}
	}
	if (s->opponent<=0 || s->opponent>level.maxclients) return NULL;
	bot=&g_entities[s->opponent-1];
	if (!ASC_HumanEscapePairValid(human,bot)) { memset(s,0,sizeof(*s)); return NULL; }
	if (!(ps->bitFlags & usingSoar) || ps->stats[stSoarPursuitTime]>0
		|| bot->client->ps.stats[stSoarPursuitTime]>0
		|| ps->stats[stSoarRecovery]>0 || bot->client->ps.stats[stSoarRecovery]>0
		|| bot->client->ps.stats[stSoarCharges]<=0
		|| !(bot->client->ps.states & canFly)
		|| (bot->client->ps.bitFlags & (usingMelee|usingWeapon|usingZanzoken|isTransforming|isStruggling))
		|| bot->client->ps.timers[tmKnockback]>0) { s->since=0; return NULL; }
	/* A remembered combat link is not vision. Soar must never reveal a
	 * fugitive behind the observer or an obstacle, including while searching. */
	if(bot->client->ps.timers[tmLockSightLoss]>0
		|| !ASC_LockSightVisible(bot,human,qfalse)) { s->since=0; return NULL; }
	VectorSubtract(ps->origin,bot->client->ps.origin,away); distance=VectorNormalize(away);
	VectorCopy(ps->velocity,velocity); speed=VectorNormalize(velocity);
	if (distance<=300 || speed<=100 || DotProduct(away,velocity)<=0.5f) {
		s->since=0; return NULL;
	}
	if (!s->since || level.time-s->lastCheck>300) s->since=level.time;
	s->lastCheck=level.time;
	if (level.time-s->since<600) return NULL;
	trap_Trace(&tr,bot->client->ps.origin,NULL,NULL,ps->origin,(int)(bot-g_entities),MASK_SOLID);
	return !tr.startsolid && tr.fraction>=1 ? bot : NULL;
}
