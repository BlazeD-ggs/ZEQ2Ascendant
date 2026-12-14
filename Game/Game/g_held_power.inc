/* Lifecycle only: capture eligibility, cost, four-second deadline and return
 * damage remain in g_usermissile.c. One holder owns one live capture. */
static gentity_t *ascHeldBy[MAX_CLIENTS];

static gentity_t *ASC_HeldFindOwner(gentity_t *weapon) {
	int depth;
	/* A broken/cyclic parent chain must not recurse forever or dereference NULL. */
	for(depth=0;depth<MAX_GENTITIES && weapon && weapon->inuse;depth++) {
		if(weapon->s.eType==ET_PLAYER || weapon->s.eType==ET_INVISIBLE)
			return weapon->client ? weapon : NULL;
		weapon=weapon->parent;
	}
	return NULL;
}

static void ASC_HeldRecord(gentity_t *weapon,gentity_t *holder,gentity_t *owner) {
	ascHeldPower_t *s=&weapon->ascHeldPower;
	int n=(int)(holder-g_entities);
	memset(s,0,sizeof(*s));
	if(n<0 || n>=level.maxclients || !holder->client || !owner || !owner->client) return;
	s->active=qtrue; s->holder=n;
	s->holderSession=holder->client->pers.enterTime;
	s->holderSpawn=holder->client->ps.persistant[PERS_SPAWN_COUNT];
	s->damageEvent=holder->client->ps.damageEvent;
	s->health=holder->client->ps.powerLevel[plHealth];
	s->owner=(int)(owner-g_entities);
	s->ownerSession=owner->client->pers.enterTime;
	s->ownerSpawn=owner->client->ps.persistant[PERS_SPAWN_COUNT];
	ascHeldBy[n]=weapon;
}

static qboolean ASC_HeldSameLife(gentity_t *weapon) {
	ascHeldPower_t *s=&weapon->ascHeldPower;
	gentity_t *holder;
	if(!s->active || s->holder<0 || s->holder>=level.maxclients
		|| ascHeldBy[s->holder]!=weapon) return qfalse;
	holder=&g_entities[s->holder];
	return holder->client && holder->client->pers.enterTime==s->holderSession
		&& holder->client->ps.persistant[PERS_SPAWN_COUNT]==s->holderSpawn;
}

static qboolean ASC_HeldCanContinue(gentity_t *weapon) {
	gentity_t *holder;
	playerState_t *ps;
	if(!ASC_HeldSameLife(weapon)) return qfalse;
	holder=&g_entities[weapon->ascHeldPower.holder]; ps=&holder->client->ps;
	return holder==weapon->enemy && holder->inuse
		&& holder->client->pers.connected==CON_CONNECTED
		&& holder->client->sess.sessionTeam!=TEAM_SPECTATOR
		&& ps->powerLevel[plHealth]>0 && ps->timers[tmParryPose]<0
		&& !(ps->bitFlags & (isDead|isUnconcious|isCrashed|isTransforming
			|isStruggling|usingZanzoken|usingSoar))
		&& ps->timers[tmKnockback]<=0 && ps->timers[tmImpede]<=0
		&& ps->timers[tmFreeze]<=0
		&& ps->damageEvent==weapon->ascHeldPower.damageEvent
		&& ps->powerLevel[plHealth]>=weapon->ascHeldPower.health
		&& ps->powerLevel[plDamageFromMelee]<=0
		&& ps->powerLevel[plDamageFromEnergy]<=0
		&& ps->powerLevel[plDamageGeneric]<=0;
}

static gentity_t *ASC_HeldOriginalOwner(gentity_t *weapon) {
	ascHeldPower_t *s=&weapon->ascHeldPower;
	gentity_t *owner;
	if(!s->active || s->owner<0 || s->owner>=level.maxclients) return NULL;
	owner=&g_entities[s->owner];
	return owner->inuse && owner->client
		&& owner->client->pers.connected==CON_CONNECTED
		&& owner->client->pers.enterTime==s->ownerSession
		&& owner->client->ps.persistant[PERS_SPAWN_COUNT]==s->ownerSpawn ? owner : NULL;
}

/* Safe on both explicit release and arbitrary explosion/free paths. Never
 * clear the pose of a new life, a replacement hold, or real incoming stun. */
void G_ClearHeldPower(gentity_t *weapon) {
	ascHeldPower_t *s;
	playerState_t *ps;
	if(!weapon || !weapon->ascHeldPower.active) return;
	s=&weapon->ascHeldPower;
	if(ASC_HeldSameLife(weapon)) {
		ps=&g_entities[s->holder].client->ps;
		if(ps->timers[tmParryPose]<0) ps->timers[tmParryPose]=0;
		if (ps->powerups[PW_GUARD_CONTACT]>0) ps->powerups[PW_GUARD_CONTACT]=0;
		if(ps->timers[tmKnockback]<=0) ps->powerups[PW_KNOCKBACK_SPEED]=0;
	}
	if(s->holder>=0 && s->holder<MAX_CLIENTS && ascHeldBy[s->holder]==weapon)
		ascHeldBy[s->holder]=NULL;
	memset(s,0,sizeof(*s));
	weapon->s.time2=weapon->s.generic1=0;
	weapon->strugglingPlayer=qfalse;
}
