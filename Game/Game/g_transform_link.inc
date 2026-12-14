/* A transformation camera/relock belongs to one life, not just a client slot. */
typedef struct {
	int target, viewerSpawn, viewerSession, targetSpawn, targetSession;
	int viewerDamageEvent, viewerHealth;
} ascTransformLife_t;
static ascTransformLife_t ascTransformLives[MAX_CLIENTS];
static void ASC_RecordTransformLife(int viewer,int target) {
	ascTransformLife_t *s=&ascTransformLives[viewer];
	s->target=target+1;
	s->viewerSpawn=g_entities[viewer].client->ps.persistant[PERS_SPAWN_COUNT];
	s->viewerSession=g_entities[viewer].client->pers.enterTime;
	s->targetSpawn=g_entities[target].client->ps.persistant[PERS_SPAWN_COUNT];
	s->targetSession=g_entities[target].client->pers.enterTime;
	s->viewerDamageEvent=g_entities[viewer].client->ps.damageEvent;
	s->viewerHealth=g_entities[viewer].client->ps.powerLevel[plHealth];
}
static qboolean ASC_TransformLifeMatches(int viewer,int target) {
	ascTransformLife_t *s;
	if(viewer<0 || viewer>=level.maxclients || target<0 || target>=level.maxclients
		|| !g_entities[viewer].client || !g_entities[target].client) return qfalse;
	s=&ascTransformLives[viewer];
	return s->target==target+1
		&& s->viewerSpawn==g_entities[viewer].client->ps.persistant[PERS_SPAWN_COUNT]
		&& s->viewerSession==g_entities[viewer].client->pers.enterTime
		&& s->targetSpawn==g_entities[target].client->ps.persistant[PERS_SPAWN_COUNT]
		&& s->targetSession==g_entities[target].client->pers.enterTime;
}
/* Shared gate for publishing the camera and restoring the combat lock. */
static qboolean ASC_TransformLinkUsable(int viewer,int target,int until) {
	gentity_t *a,*b;
	playerState_t *ps;
	if (!ASC_TransformLifeMatches(viewer,target) || viewer==target
		|| level.time>until) return qfalse;
	a=&g_entities[viewer]; b=&g_entities[target]; ps=&a->client->ps;
	return a->inuse && b->inuse
		&& a->client->pers.connected==CON_CONNECTED
		&& b->client->pers.connected==CON_CONNECTED
		&& a->client->sess.sessionTeam!=TEAM_SPECTATOR
		&& b->client->sess.sessionTeam!=TEAM_SPECTATOR
		&& ps->pm_type==PM_NORMAL
		&& !(ps->bitFlags & (isDead|isUnconcious|isCrashed|isStruggling
			|isTransforming|usingSoar|usingZanzoken))
		&& !(b->client->ps.bitFlags & (isDead|isUnconcious|isCrashed
			|isStruggling|usingZanzoken))
		&& ps->powerLevel[plHealth]>0 && b->client->ps.powerLevel[plHealth]>0
		/* Damage can still be queued, or already consumed by Pmove. Neither
		 * path may keep the viewer watching an unrelated transformation. */
		&& ps->damageEvent==ascTransformLives[viewer].viewerDamageEvent
		&& ps->powerLevel[plHealth]>=ascTransformLives[viewer].viewerHealth
		&& ps->powerLevel[plDamageFromMelee]<=0
		&& ps->powerLevel[plDamageFromEnergy]<=0
		&& ps->powerLevel[plDamageGeneric]<=0
		&& ps->timers[tmKnockback]<=0 && ps->timers[tmImpede]<=0
		&& !BG_ZCounterRole(ps)
		&& !ZEQ_AI_AreAllies(a,b) && ps->lockedTarget==0;
}
