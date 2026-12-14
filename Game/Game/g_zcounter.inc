/* Authoritative Zanzoken strike exchanges. Included by g_active.c so pursuit
 * ownership and the replacement sequence change atomically in one module. */
#include "zeq_ai_difficulty.h"

#define ASC_Z_FOLLOW_MS 1500

typedef struct {
	qboolean active, impacted, normalStrike, followKick, launchedDefender;
	qboolean parryFollowUsed, chargedStrike;
	qboolean kiReserveAwarded[2]; /* Current attacker, then defender. */
	int attacker, defender, counters, impactAt, endAt, botParryAt;
	int direction, chaseStep;
	int spawn[2], session[2], damageEvent[2], health[2];
	float damageScale;
	vec3_t kickDirection;
	int kickMoveTime;
	int opposingDirection, opposingMoveAt;
} ascZExchange_t;

static ascZExchange_t ascZExchanges[MAX_CLIENTS];
static int ascZOwner[MAX_CLIENTS];
static int ascZCooldownUntil[MAX_CLIENTS];
static qboolean ascZKeyHeld[MAX_CLIENTS];
static qboolean ascZConsumedHeld[MAX_CLIENTS];
/* One confirmed launch grants one short-lived continuation, bound to both
 * lives/sessions. Never infer a combo from merely being near a falling body. */
static struct {
	int target,until,spawn[2],session[2],damageEvent,chaseStep,direction;
	int queuedTarget,queuedUntil;
	qboolean parryFollowUsed, botFollowRejected, botFollowDecided;
	qboolean kiReserveAwarded[2];
} ascZFollow[MAX_CLIENTS];

/* Difficulty changes the bot's decisions. Every accepted action still
 * enters the same eligibility, fatigue and reserve path as a player. */
static qboolean ASC_BotComboReady(int n){
 return !(g_entities[n].r.svFlags&SVF_BOT) || level.time>=g_entities[n].client->pers.ascBotComboNext;
}
static void ASC_BotComboSpent(int n){
 if(g_entities[n].r.svFlags&SVF_BOT){
  int skill=ZEQ_AI_DifficultyGet(&g_entities[n])->level;
  if(skill<=ZEQ_AI_DIFFICULTY_NORMAL)
   g_entities[n].client->pers.ascBotComboNext=level.time+(skill==ZEQ_AI_DIFFICULTY_NORMAL?9000:12000);
 }
}
static qboolean ASC_BotChasingOwnLaunch(gentity_t *ent){
 int t=ent->client->ps.lockedTarget-1;
 playerState_t *rival;
 if(!(ent->r.svFlags&SVF_BOT) || t<0 || t>=level.maxclients || !g_entities[t].client)return qfalse;
 rival=&g_entities[t].client->ps;
 return rival->persistant[PERS_ATTACKER]==ent-g_entities
  && (rival->timers[tmKnockback]>0 || (rival->bitFlags&isCrashed));
}

static qboolean ASC_ZSeesWindup(int defender,int attacker) {
	playerState_t *ps=&g_entities[defender].client->ps;
	vec3_t direction, forward;
	trace_t tr;
	if (ps->lockedTarget!=attacker+1 || ps->timers[tmLockSightLoss]>0) return qfalse;
	VectorSubtract(g_entities[attacker].client->ps.origin,ps->origin,direction);
	VectorNormalize(direction); AngleVectors(ps->viewangles,forward,NULL,NULL);
	if (DotProduct(direction,forward)<0.35f) return qfalse;
	trap_Trace(&tr,ps->origin,NULL,NULL,g_entities[attacker].client->ps.origin,defender,MASK_SOLID);
	return !tr.startsolid && tr.fraction>=1;
}

/* Permit a lower-probability defensive read only when this bot retained the
 * lock on this exact attacker and is in the visual-search state caused by
 * that attacker's Zanzoken. Never infer a hidden target from coordinates. */
static qboolean ASC_ZSearchingForAttacker(int defender,int attacker) {
	playerState_t *ps;
	if ( defender < 0 || defender >= level.maxclients
		|| attacker < 0 || attacker >= level.maxclients
		|| !g_entities[defender].client ) return qfalse;
	ps = &g_entities[defender].client->ps;
	return ps->lockedTarget == attacker + 1
		&& ps->timers[tmLockSightLoss] > 0
		&& ascSightLossTarget[defender] == attacker + 1;
}

static qboolean ASC_ZFighterValidForFollow( int n, qboolean allowCrash ) {
	gentity_t *ent;
	if ( n < 0 || n >= level.maxclients ) return qfalse;
	ent = &g_entities[n];
	return ent->inuse && ent->client && ent->client->pers.connected == CON_CONNECTED
		&& ent->client->sess.sessionTeam != TEAM_SPECTATOR
		&& ent->client->ps.powerLevel[plHealth] > 0
		&& ent->client->ps.timers[tmParryPose] >= 0
		&& !( ent->client->ps.pm_flags & PMF_CAPSULE )
		&& !( ent->client->ps.bitFlags & ( isDead | isUnconcious | isTransforming | isStruggling ) )
		&& (allowCrash || !(ent->client->ps.bitFlags & isCrashed));
}

static qboolean ASC_ZFighterValid( int n ) {
	return ASC_ZFighterValidForFollow(n,qfalse);
}
static void ASC_ZLockPair( gentity_t *a, gentity_t *b ) {
	playerState_t *ps = &a->client->ps;
	ps->lockedTarget = (int)( b - g_entities ) + 1;
	ps->lockedPlayer = &b->client->ps;
	ps->lockedPosition = &b->r.currentOrigin;
	ps->timers[tmLockSightLoss] = 0;
	ps->pm_flags |= PMF_LOCK_HELD;
	ps->bitFlags |= isTargeted;
	ps->lockedPlayerData[lkPowerCurrent] = b->client->ps.powerLevel[plCurrent];
	ps->lockedPlayerData[lkPowerHealth] = b->client->ps.powerLevel[plHealth];
	ps->lockedPlayerData[lkPowerMaximum] = b->client->ps.powerLevel[plMaximum];
}

/* Test the full player hull and a world-clear route. Never killbox, cross a
 * wall, or place a fighter inside another player when finding the rear slot. */
static qboolean ASC_ZFindPlacement( gentity_t *a, gentity_t *b, vec3_t result ) {
	vec3_t angles, forward, right, candidate;
	vec3_t mins = { -15, -15, MINS_Z }, maxs = { 15, 15, 32 };
	trace_t tr;
	int i, height;
	VectorSet( angles, 0, b->client->ps.viewangles[YAW], 0 );
	AngleVectors( angles, forward, right, NULL );
	/* Prefer level placement. A ceiling must not protect the fugitive: also
	 * try below, but keep the full hull/path tests and the normal hit range. */
	for ( height = 0; height < 4; height++ ) {
	for ( i = 0; i < 4; i++ ) {
		VectorCopy( b->client->ps.origin, candidate );
		if ( i == 0 ) VectorMA( candidate, -56, forward, candidate );
		if ( i == 1 ) VectorMA( candidate, 56, right, candidate );
		if ( i == 2 ) VectorMA( candidate, -56, right, candidate );
		if ( i == 3 ) VectorMA( candidate, 56, forward, candidate );
		candidate[2] += height == 0 ? 0 : height == 1 ? -24 : height == 2 ? 8 : 40;
		trap_Trace( &tr, candidate, mins, maxs, candidate,
			(int)( a - g_entities ), MASK_PLAYERSOLID );
		if ( tr.startsolid || tr.allsolid ) continue;
		trap_Trace( &tr, a->client->ps.origin, mins, maxs, candidate,
			(int)( a - g_entities ), MASK_SOLID );
		if ( tr.startsolid || tr.allsolid || tr.fraction < 1.0f ) continue;
		VectorCopy( candidate, result );
		return qtrue;
	}
	}
	return qfalse;
}

static void ASC_ZBlinkTo( gentity_t *ent, vec3_t position ) {
	gentity_t *fx;
	fx = G_TempEntity( ent->client->ps.origin, EV_ZANZOKEN_START );
	fx->s.clientNum = (int)( ent - g_entities );
	trap_UnlinkEntity( ent );
	VectorCopy( position, ent->client->ps.origin );
	VectorCopy( position, ent->r.currentOrigin );
	VectorCopy( position, ent->client->oldOrigin );
	ent->client->ps.eFlags ^= EF_TELEPORT_BIT;
	VectorClear( ent->client->ps.velocity );
	BG_PlayerStateToEntityState( &ent->client->ps, &ent->s, qtrue );
	trap_LinkEntity( ent );
	fx = G_TempEntity( position, EV_ZANZOKEN_END );
	fx->s.clientNum = (int)( ent - g_entities );
}

static void ASC_ZPublishPair( ascZExchange_t *s ) {
	int i, n, other, remaining;
	gentity_t *a, *b;
	playerState_t *ps;
	remaining = s->endAt - level.time;
	if ( remaining < 1 ) remaining = 1;
	for ( i = 0; i < 2; i++ ) {
		n = i == 0 ? s->attacker : s->defender;
		other = i == 0 ? s->defender : s->attacker;
		if (n < 0) continue;
		a = &g_entities[n]; ps = &a->client->ps;
		if (other < 0) {
			ps->stats[stSoarPursuitTime] = remaining;
			ps->stats[stSoarPursuitTarget] = ASC_AIR_KICK_SOLO;
			ps->stats[stAnimState] = ASC_AIR_KICK_ANIM_STATE;
			BG_ApplyZCounterAnimation(ps);
			continue;
		}
		b = &g_entities[other];
		if (i==1 && s->impacted) {
			ps->stats[stSoarPursuitTime]=0;
			ps->stats[stSoarPursuitTarget]=0;
			continue;
		}
		ps->stats[stSoarPursuitTime] = remaining;

		ps->stats[stSoarPursuitTarget] = (s->normalStrike
			? (i==0 || s->opposingDirection ? ASC_ZCOUNTER_NORMAL_ATTACK_BASE : !s->counters && !s->followKick
				? ASC_ZCOUNTER_FREE_DEFEND_BASE : ASC_ZCOUNTER_NORMAL_DEFEND_BASE)
			: (i==0 ? ASC_ZCOUNTER_ATTACK_BASE : ASC_ZCOUNTER_DEFEND_BASE)) + other + 1;
		/* A fresh heavy leaves its defender free. A paid follow kick resumes
		 * the previous launch and holds contact only until impact/parry. */
		if (s->normalStrike && !s->counters && !s->followKick && i == 1 && !s->opposingDirection) continue;
		ps->stats[stAnimState] = s->followKick ? 99 : s->chaseStep ? 97 : (s->counters>0?98:(i==1 && s->opposingDirection ? s->opposingDirection : s->direction));
		ASC_ZLockPair( a, b );
		BG_ApplyZCounterAnimation( ps );
	}
}

static void ASC_ZFinish( int owner, qboolean separate ) {
	ascZExchange_t *s = &ascZExchanges[owner];
	int i, n;
	playerState_t *ps;
	vec3_t direction;
	for ( i = 0; i < 2; i++ ) {
		n = i == 0 ? s->attacker : s->defender;
		if ( n < 0 || n >= MAX_CLIENTS || ascZOwner[n] != owner + 1 ) continue;
		ascZOwner[n] = 0;
		if ( !g_entities[n].client
			|| g_entities[n].client->pers.enterTime != s->session[i]
			|| g_entities[n].client->ps.persistant[PERS_SPAWN_COUNT] != s->spawn[i] ) continue;
		ps = &g_entities[n].client->ps;
		if ( BG_ZCounterRole( ps ) ) {
			ps->stats[stSoarPursuitTime] = 0;
			ps->stats[stSoarPursuitTarget] = 0;
		}
		if (s->normalStrike && !s->counters && !s->followKick && i == 1 && !s->opposingDirection) continue;
		ascZCooldownUntil[n] = level.time + 800;
		ps->stats[stMeleeState] = stMeleeInactive;
		ps->stats[stAnimState] = 0;
		ps->timers[tmMeleeCharge] = 0;
		ps->timers[tmCombatFlow] = 6000;
		ps->bitFlags &= ~usingMelee;
		if ( separate && ASC_ZFighterValid( n ) ) {
			VectorSubtract( g_entities[s->defender].client->ps.origin,
				g_entities[s->attacker].client->ps.origin, direction );
			if ( VectorNormalize( direction ) < 0.01f ) VectorSet( direction, 1, 0, 0 );
			VectorScale( direction, i == 0 ? -250.0f : 250.0f, ps->velocity );
		}
	}
	s->active = qfalse;
}

static void ASC_ZPrepareProfile( int owner, int attacker, int defender, int counters,
	float damageScale, qboolean normalStrike, qboolean followKick ) {
	ascZExchange_t *s = &ascZExchanges[owner];
	int i, n, chance;
	vec3_t direction, angles;
	const zeqAIDifficulty_t *difficulty;
	playerState_t *ps;
	qboolean blindSearchReaction = defender >= 0 && normalStrike
		&& ASC_ZSearchingForAttacker(defender,attacker);
	memset( s, 0, sizeof( *s ) );
	s->active = qtrue; s->attacker = attacker; s->defender = defender;
	s->counters = counters; s->damageScale = damageScale;
	s->normalStrike = normalStrike; s->followKick = followKick;
	s->launchedDefender = defender >= 0 && normalStrike && !counters && !followKick
		&& g_entities[defender].client->ps.timers[tmKnockback] > 0;
	s->impactAt = level.time + (normalStrike ? ASC_DOWN_STRIKE_MS : ASC_ZCOUNTER_WINDUP_MS);
	s->endAt = s->impactAt + ASC_ZCOUNTER_RECOVERY_MS;
	for ( i = 0; i < 2; i++ ) {
		n = i == 0 ? attacker : defender;
		if (n < 0) continue;
		ps = &g_entities[n].client->ps;
		ascZOwner[n] = owner + 1;
		ascZFollow[n].queuedTarget = 0;
		s->spawn[i] = ps->persistant[PERS_SPAWN_COUNT];
		s->session[i] = g_entities[n].client->pers.enterTime;
		s->damageEvent[i] = ps->damageEvent;
		s->health[i] = ps->powerLevel[plHealth];
		ascZKeyHeld[n] = ( g_entities[n].client->pers.cmd.buttons & BUTTON_TELEPORT ) != 0;
		if (normalStrike && !counters && !followKick && i == 1) continue;
		BG_UpdateCombatAttackLatches(ps,g_entities[n].client->pers.cmd.buttons
			& (BUTTON_ATTACK|BUTTON_ALT_ATTACK),qtrue);
		ascSoarPursuitVictim[n] = ascSoarCapturedBy[n] = 0;
		ascSoarPursuitExpires[n] = ascSoarApproachCameraUntil[n] = 0;
		ascSoarPursuitChargeTaken[n] = qfalse;
		ascSoarCaptureUntil[n] = 0;
		ascSoarEscapeLockUntil[n] = 0;
		ascSoarCaptureTarget[n] = 0;
		ps->bitFlags &= ~( usingSoar | usingBlock | usingZanzoken | usingJump | usingBallFlip
			| usingWeapon | isGuiding | isPreparing | usingAlter );
		ps->bitFlags |= usingMelee;
		if (!normalStrike) ps->bitFlags |= usingFlight;
		ps->weaponstate = WEAPON_READY; ps->weaponTime = 0;
		ps->stats[stChargePercentPrimary] = ps->stats[stChargePercentSecondary] = 0;
		ps->eFlags &= ~EF_FIRING;
		ps->timers[tmFreeze] = ps->timers[tmKnockback] = 0;
		ps->timers[tmZanzoken] = ps->timers[tmImpede] = 0;
		ps->timers[tmMeleeCharge] = 0;
		ps->timers[tmMeleeBreaker] = ps->timers[tmMeleeBreakerWait] = 0;
		ps->timers[tmCombatFlow] = 6000;
		ps->stats[stMeleeState] = stMeleeIdle;
		ps->powerups[PW_DRIFTING] = 0;
		VectorClear( ps->velocity );
		if (!normalStrike && (g_entities[n].r.svFlags & SVF_BOT)) ZEQ_AI_OnSoarCaptured( &g_entities[n] );
	}
	if (defender >= 0) {
		VectorSubtract(g_entities[defender].client->ps.origin,g_entities[attacker].client->ps.origin,direction);
		vectoangles(direction,angles);
		angles[ROLL] = 0;
		SetClientViewAngle(&g_entities[attacker],angles);
	}
	/* Difficulty schedules an attempted response, never a guaranteed escape.
	 * The actual reaction still passes the same window, reserve and hull checks. */
	if (defender >= 0 && (g_entities[defender].r.svFlags & SVF_BOT)
		&& ASC_BotComboReady(defender)
		&& (!normalStrike || counters || ASC_ZSeesWindup(defender,attacker)
			|| blindSearchReaction)) {
		difficulty = ZEQ_AI_DifficultyGet( &g_entities[defender] );
		/* Searching bots may read the attack, but less often than when they
		 * actually see its windup. Difficulty still scales the response. */
		{
			static const int visibleChance[]={4,10,45,69};
			static const int blindChance[]={1,4,22,35};
			chance=(blindSearchReaction ? blindChance : visibleChance)[difficulty->level];
		}
		if ( rand() % 100 < chance )
			s->botParryAt = s->impactAt - ( 55 + rand() % 85 );
	}
	ASC_ZPublishPair( s );
}

static void ASC_ZPrepare( int owner, int attacker, int defender, int counters, float damageScale ) {
	ASC_ZPrepareProfile(owner,attacker,defender,counters,damageScale,qfalse,qfalse);
}

static qboolean ASC_ZBegin( gentity_t *a, gentity_t *b, qboolean blink, float damageScale ) {
	int an = (int)( a - g_entities ), bn = (int)( b - g_entities );
	vec3_t position;
	if ( !ASC_ZFighterValid( an ) || !ASC_ZFighterValid( bn ) || an == bn
		|| (b->client->ps.eFlags & (EF_SPAWN_PROTECTED|EF_TRANSFORM_WAVE))
		|| BG_TierWindupAura(&b->client->ps)
		|| ascZOwner[an] || ascZOwner[bn] || ZEQ_AI_AreAllies( a, b )
		|| a->client->ps.powerLevel[plDamageFromMelee] > 0
		|| a->client->ps.powerLevel[plDamageFromEnergy] > 0
		|| b->client->ps.powerLevel[plDamageFromMelee] > 0
		|| b->client->ps.powerLevel[plDamageFromEnergy] > 0
		|| ( a->client->ps.bitFlags & usingZanzoken )
		|| ( b->client->ps.bitFlags & usingZanzoken )
		|| a->client->ps.timers[tmKnockback] > 0 || b->client->ps.timers[tmKnockback] > 0
		|| a->client->ps.timers[tmImpede] > 0 || b->client->ps.timers[tmImpede] > 0
		|| level.time < ascZCooldownUntil[an] || level.time < ascZCooldownUntil[bn] ) return qfalse;
	if ( blink ) {
		if ( !ASC_ZFindPlacement( a, b, position ) ) return qfalse;
		ASC_ZBlinkTo( a, position );
	}
	ASC_ZPrepare( an, an, bn, 0, damageScale );
	return qtrue;
}

/* A normal heavy never acquires a distant target. Its small forward lunge
 * is swept with the player hull, without teleport effects or world crossing. */
static qboolean ASC_ZBeginDownStrike(gentity_t *a,gentity_t *b) {
	int an=(int)(a-g_entities), bn=(int)(b-g_entities);
	playerState_t *ap=&a->client->ps, *bp;
	vec3_t direction, forward, end;
	vec3_t mins={-15,-15,MINS_Z}, maxs={15,15,32};
	float distance, advance;
	int strikeDirection = ap->stats[stAnimState];
	ascZExchange_t *s = &ascZExchanges[an];
	trace_t tr;
	if (!ASC_ZFighterValid(an) || !ASC_ZFighterValid(bn) || an==bn
		|| ascZOwner[an] || ascZOwner[bn] || ZEQ_AI_AreAllies(a,b)
		|| level.time < ascZCooldownUntil[an] || ap->lockedTarget != bn+1
		|| ap->weaponstate != WEAPON_READY
		|| ap->timers[tmLockSightLoss] > 0 || ap->timers[tmFreeze] > 0
		|| ap->timers[tmKnockback] > 0 || ap->timers[tmImpede] > 0
		|| ap->powerLevel[plDamageFromMelee] > 0 || ap->powerLevel[plDamageFromEnergy] > 0
		|| (ap->bitFlags & (usingSoar|usingZanzoken|usingWeapon|isGuiding))
		|| ascSoarPursuitVictim[an] || ascSoarPursuitVictim[bn]) return qfalse;
	bp=&b->client->ps;
	if ((bp->eFlags & (EF_SPAWN_PROTECTED|EF_TRANSFORM_WAVE))
		|| BG_TierWindupAura(bp)
		|| (bp->bitFlags & usingZanzoken)) return qfalse;
	VectorSubtract(bp->origin,ap->origin,direction);
	distance=VectorNormalize(direction);
	if (distance < 1 || distance > ASC_DOWN_APPROACH_RANGE) return qfalse;
	AngleVectors(ap->viewangles,forward,NULL,NULL);
	if (DotProduct(direction,forward)<0.65f) return qfalse;
	trap_Trace(&tr,ap->origin,NULL,NULL,bp->origin,an,MASK_SOLID);
	if (tr.startsolid || tr.fraction < 1) return qfalse;
	advance=Com_Clamp(0,ASC_DOWN_LUNGE,distance-72);
	if (advance>0) {
		VectorMA(ap->origin,advance,direction,end);
		trap_Trace(&tr,ap->origin,mins,maxs,end,an,MASK_PLAYERSOLID);
		if (tr.startsolid || tr.allsolid || tr.fraction < 1) return qfalse;
		/* No EF_TELEPORT_BIT: snapshots interpolate this short attack step. */
		trap_UnlinkEntity(a);
		VectorCopy(end,ap->origin); VectorCopy(end,a->r.currentOrigin);
		trap_LinkEntity(a);
	}
	ASC_ZPrepareProfile(an,an,bn,0,0.15f,qtrue,qfalse);
	s->chargedStrike = qtrue;
	s->direction = strikeDirection >= 1 && strikeDirection <= 4 ? strikeDirection : 2;
	ASC_ZPublishPair(s);
	BG_AddPredictableEventToPlayerstate(EV_DOWN_STRIKE,0,ap);
	return qtrue;
}

static qboolean ASC_ZBeginAirKick(gentity_t *ent, int target) {
	int attacker = ent - g_entities;
	playerState_t *ps = &ent->client->ps;
	ascZExchange_t *s = &ascZExchanges[attacker];
	vec3_t heading;

	if (!ASC_ZFighterValid(attacker) || ascZOwner[attacker]
		|| ascSoarPursuitVictim[attacker] || level.time < ascZCooldownUntil[attacker]
		|| ps->timers[tmFreeze] > 0 || ps->timers[tmKnockback] != 0 || ps->timers[tmImpede] > 0)
		return qfalse;

	AngleVectors(ps->viewangles,heading,NULL,NULL);
	if (ASC_ZFighterValid(target)) {
		gentity_t *rival = &g_entities[target];
		playerState_t *bp = &rival->client->ps;
		if (target == attacker || ascZOwner[target] || ascSoarPursuitVictim[target]
			|| ZEQ_AI_AreAllies(ent,rival) || ps->timers[tmLockSightLoss] > 0
			|| (bp->eFlags & (EF_SPAWN_PROTECTED|EF_TRANSFORM_WAVE))
			|| (bp->bitFlags & usingZanzoken) || BG_TierWindupAura(bp)
			|| DistanceSquared(ps->origin,bp->origin) > ASC_AIR_KICK_RANGE*ASC_AIR_KICK_RANGE)
			target = -1;
	} else target = -1;

	ASC_ZPrepareProfile(attacker,attacker,target,0,0.05f,qtrue,qfalse);
	s->direction = ASC_AIR_KICK_ANIM_STATE;
	s->chargedStrike = qtrue;
	s->kickMoveTime = level.time + ASC_AIR_KICK_POSE_MS;
	if (s->botParryAt > 0)
		s->botParryAt = level.time + 110 + (3 - ZEQ_AI_DifficultyGet(&g_entities[target])->level) * 45;
	s->impactAt = s->kickMoveTime + ASC_AIR_KICK_TRAVEL_MS;
	s->endAt = s->impactAt + ASC_ZCOUNTER_RECOVERY_MS;
	if (target >= 0) AngleVectors(ps->viewangles,heading,NULL,NULL);
	VectorCopy(heading,s->kickDirection);
	ASC_ZPublishPair(s);
	BG_AddPredictableEventToPlayerstate(EV_DOWN_STRIKE,0,ps);
	return qtrue;
}

static qboolean ASC_ZValidate( int owner );

static qboolean ASC_ZOpposeSpecial(int owner, int n, int target, int direction) {
	ascZExchange_t *s = &ascZExchanges[owner];
	playerState_t *ps = &g_entities[n].client->ps;
	playerState_t *rival;
	vec3_t aim, forward;
	trace_t trace;
	float distance, range;

	if (!ASC_ZValidate(owner) || !s->chargedStrike || s->counters || s->impacted
		|| s->defender != n || s->attacker != target || level.time >= s->impactAt) return qfalse;
	if (s->opposingDirection) return qtrue;
	if (direction < 1 || direction > ASC_AIR_KICK_ANIM_STATE) return qfalse;
	rival = &g_entities[target].client->ps;
	if (ps->timers[tmLockSightLoss] || ps->timers[tmKnockback] || ps->timers[tmFreeze]
		|| ps->timers[tmImpede] || (ps->eFlags & (EF_SPAWN_PROTECTED|EF_TRANSFORM_WAVE))) return qfalse;
	VectorSubtract(rival->origin, ps->origin, aim);
	distance = VectorNormalize(aim);
	range = ASC_DOWN_REACH;
	if (s->direction == ASC_AIR_KICK_ANIM_STATE)
		range = direction == ASC_AIR_KICK_ANIM_STATE ? ASC_AIR_KICK_RANGE : ASC_DOWN_APPROACH_RANGE;
	if (distance < 1 || distance > range) return qfalse;
	AngleVectors(ps->viewangles,forward,NULL,NULL);
	if (DotProduct(aim,forward) < .5f) return qfalse;
	trap_Trace(&trace,ps->origin,NULL,NULL,rival->origin,n,MASK_SOLID);
	if (trace.startsolid || trace.fraction < 1) return qfalse;

	s->opposingDirection = direction;
	s->opposingMoveAt = level.time + ASC_AIR_KICK_POSE_MS;
	s->botParryAt = 0;
	ps->bitFlags &= ~(usingBlock|usingSoar|usingJump|usingBallFlip);
	ps->bitFlags |= usingMelee;
	ps->powerups[PW_DRIFTING] = 0;
	VectorClear(ps->velocity);
	ASC_ZPublishPair(s);
	BG_AddPredictableEventToPlayerstate(EV_DOWN_STRIKE,0,ps);
	return qtrue;
}

static void ASC_ZTryDownStrike(gentity_t *ent) {
	playerState_t *ps=&ent->client->ps;
	int n=ent-g_entities, t=ps->lockedTarget-1;
	if (ps->stats[stMeleeState] != stMeleeDownRelease) return;
	if (ascZOwner[n] && ASC_ZFighterValid(t) && ps->lockedTarget==ps->timers[tmMeleeBreaker]
		&& g_entities[t].client->ps.persistant[PERS_SPAWN_COUNT]==ps->timers[tmMeleeBreakerWait]
		&& ASC_ZOpposeSpecial(ascZOwner[n]-1,n,t,ps->stats[stAnimState])) return;
	if (ps->stats[stAnimState] == ASC_AIR_KICK_ANIM_STATE) {
		if (ps->lockedTarget != ps->timers[tmMeleeBreaker] || !ASC_ZFighterValid(t)
			|| g_entities[t].client->ps.persistant[PERS_SPAWN_COUNT] != ps->timers[tmMeleeBreakerWait])
			t = -1;
		if (ASC_ZBeginAirKick(ent,t)) return;
	} else if (t>=0 && t<level.maxclients && ps->lockedTarget==ps->timers[tmMeleeBreaker]
		&& ASC_ZFighterValid(t)
		&& g_entities[t].client->ps.persistant[PERS_SPAWN_COUNT]==ps->timers[tmMeleeBreakerWait]
		&& ASC_ZBeginDownStrike(ent,&g_entities[t])) return;
	/* An out-of-range release is a whiff, never a reserved future capture. */
	ps->stats[stMeleeState]=stMeleeDownMiss;
	ps->timers[tmMeleeCharge]=300;
	ps->timers[tmMeleeBreaker]=ps->timers[tmMeleeBreakerWait]=0;
	BG_ApplyDownChargeAnimation(ps);
	BG_AddPredictableEventToPlayerstate(EV_DOWN_STRIKE,0,ps);
}

/* Distance remains the acquisition rule; placement and animation now happen
 * before damage, rather than applying a launch on the acquisition frame. */
static void ASC_CompleteSoarIntercept( gentity_t *attacker, gentity_t *victim ) {
	ASC_ZBegin( attacker, victim, qtrue, 0.02f );
}

static void ASC_ZRecordFollow(int attacker, int defender, int direction) {
	ascZFollow[attacker].botFollowDecided=qfalse;
	ascZFollow[attacker].botFollowRejected=qfalse;
	ascZFollow[attacker].direction=direction;
	ascZFollow[attacker].target=defender+1;
	ascZFollow[attacker].until=level.time+ASC_Z_FOLLOW_MS;
	ascZFollow[attacker].spawn[0]=g_entities[attacker].client->ps.persistant[PERS_SPAWN_COUNT];
	ascZFollow[attacker].spawn[1]=g_entities[defender].client->ps.persistant[PERS_SPAWN_COUNT];
	ascZFollow[attacker].session[0]=g_entities[attacker].client->pers.enterTime;
	ascZFollow[attacker].session[1]=g_entities[defender].client->pers.enterTime;
	ascZFollow[attacker].damageEvent=g_entities[attacker].client->ps.damageEvent;
}

void G_RecordChargedLaunch(int attacker, int defender) {
	if (!ASC_ZFighterValid(attacker) || !ASC_ZFighterValid(defender)
		|| g_entities[defender].client->ps.timers[tmKnockback]<=0) return;
	ascZFollow[attacker].chaseStep=0;
	ascZFollow[attacker].parryFollowUsed=qfalse;
	ascZFollow[attacker].kiReserveAwarded[0]=qtrue;
	ascZFollow[attacker].kiReserveAwarded[1]=qfalse;
	ASC_ZRecordFollow(attacker,defender,g_entities[defender].client->ps.knockBackDirection);
}

qboolean G_BotChargedFollowInput(gentity_t *bot,gentity_t *target,usercmd_t *cmd) {
	static const int delays[]={800,620,285,150};
	static const int chances[]={5,18,72,100};
	int n=bot-g_entities, t=target-g_entities, age, delay;
	playerState_t *ps=&bot->client->ps, *victim=&target->client->ps;
	const zeqAIDifficulty_t *difficulty;
	qboolean landed=(victim->bitFlags & isCrashed) && victim->timers[tmCrash]<0
		&& victim->persistant[PERS_ATTACKER]==n;
	if (!ASC_BotComboReady(n) || ascZFollow[n].target!=t+1 || ps->lockedTarget!=t+1
		|| level.time>ascZFollow[n].until || ascZFollow[n].chaseStep
		|| ascZFollow[n].botFollowRejected
		|| ps->damageEvent!=ascZFollow[n].damageEvent
		|| ps->persistant[PERS_SPAWN_COUNT]!=ascZFollow[n].spawn[0]
		|| victim->persistant[PERS_SPAWN_COUNT]!=ascZFollow[n].spawn[1]
		|| bot->client->pers.enterTime!=ascZFollow[n].session[0]
		|| target->client->pers.enterTime!=ascZFollow[n].session[1]
		|| !(ps->states & canZanzoken) || ps->stats[stZanzokenCharges]<=0
		|| ps->timers[tmImpede]>0 || ps->timers[tmKnockback]>0
		|| (ps->bitFlags & (usingZanzoken|usingSoar|usingWeapon|usingAlter))
		|| (!landed && victim->timers[tmKnockback]<=0)
		|| DistanceSquared(ps->origin,victim->origin)>1550.0f*1550.0f) return qfalse;
	difficulty=ZEQ_AI_DifficultyGet(bot);
	delay=delays[difficulty->level];
	age=level.time-(ascZFollow[n].until-ASC_Z_FOLLOW_MS);
	if (!ascZFollow[n].botFollowDecided) {
		ascZFollow[n].botFollowDecided=qtrue;
		ascZFollow[n].botFollowRejected=rand()%100>=chances[difficulty->level];
		if (ascZFollow[n].botFollowRejected) return qfalse;
	}
	cmd->buttons=0;
	cmd->forwardmove=127;
	cmd->upmove=cmd->rightmove=0;
	if (age>=delay && !ascZKeyHeld[n]
		&& DistanceSquared(ps->origin,victim->origin)<=1400.0f*1400.0f
		&& victim->powerLevel[plDamageFromMelee]<=0
		&& (landed || !(victim->bitFlags & atopGround) || victim->velocity[2]<0)) {
		cmd->upmove=-127;
		cmd->buttons=BUTTON_TELEPORT;
	}
	return qtrue;
}

static void ASC_ZSpecialClash(ascZExchange_t *s, const vec3_t direction) {
	int i, fighters[2];
	vec3_t center, away;
	fighters[0]=s->attacker;
	fighters[1]=s->defender;
	VectorAdd(g_entities[fighters[0]].client->ps.origin,g_entities[fighters[1]].client->ps.origin,center);
	VectorScale(center,.5f,center);
	G_TempEntity(center, EV_BLOCK)->s.eventParm=ASC_BLOCK_SPECIAL_CLASH;
	VectorCopy(direction,away);
	if (VectorNormalize(away)<.01f) VectorSet(away,1,0,0);
	ASC_ZFinish(ascZOwner[fighters[0]]-1,qfalse);
	for (i=0; i<2; i++) {
		int n=fighters[i];
		playerState_t *ps=&g_entities[n].client->ps;
		memset(&ascZFollow[n],0,sizeof(ascZFollow[n]));
		BG_BreakGuard(ps);
		ps->bitFlags &= ~(usingMelee|usingSoar|usingJump|usingBallFlip);
		ps->bitFlags |= usingFlight;
		ps->powerups[PW_DRIFTING] = 0;
		ps->stats[stMeleeState] = stMeleeInactive;
		ps->timers[tmFreeze] = 0;
		ps->knockBackDirection = ASC_KNOCKBACK_CZ_FORWARD;
		ps->timers[tmKnockback] = ASC_CZ_HITSTUN_MS;
		ps->powerups[PW_KNOCKBACK_SPEED] = 1800;
		VectorScale(away,i==0?-1800.0f:1800.0f,ps->velocity);
	}
}

static void ASC_ZImpact( ascZExchange_t *s ) {
	gentity_t *a = &g_entities[s->attacker], *b = &g_entities[s->defender];
	playerState_t *ap = &a->client->ps, *bp = &b->client->ps;
	float speed;
	int damage;
	qboolean guarded = s->normalStrike && !s->counters
		&& bp->powerups[PW_GUARD_CONTACT]>=0 && (bp->bitFlags & usingBlock);
	/* Only the rival lost through Zanzoken may punish this blind guard.
	 * Recheck live sight at impact: stale search timers must not punish a
	 * defender who has already turned to see the attacker again. Damage
	 * mitigation remains separate from protection against the downward throw. */
	qboolean blindGuard = guarded && bp->timers[tmLockSightLoss] > 0
		&& bp->lockedTarget == s->attacker + 1
		&& ascSightLossTarget[s->defender] == s->attacker + 1
		&& !ASC_LockSightVisible(b,a,qfalse);
	vec3_t direction;
	trace_t trace;
	s->impacted = qtrue;
	if ((bp->eFlags & (EF_SPAWN_PROTECTED|EF_TRANSFORM_WAVE))
		|| BG_TierWindupAura(bp)) return;
	/* A third-party shove, a wall or a failed alignment must not deal a remote hit. */
	if ( DistanceSquared( ap->origin, bp->origin ) >
		(s->normalStrike ? ASC_DOWN_REACH*ASC_DOWN_REACH : 90.0f*90.0f) ) return;
	if (s->normalStrike && !s->counters && (bp->bitFlags & usingZanzoken)) return;
	trap_Trace( &trace, ap->origin, NULL, NULL, bp->origin, s->attacker, MASK_SOLID );
	if ( trace.startsolid || trace.fraction < 1.0f ) return;
	VectorSubtract( bp->origin, ap->origin, direction );
	VectorNormalize( direction );
	if (s->normalStrike && !s->counters && !s->followKick) {
		vec3_t forward;
		AngleVectors(ap->viewangles,forward,NULL,NULL);
		if (DotProduct(forward,direction) < 0.5f) return;
	}
	if (s->opposingDirection) {
		ASC_ZSpecialClash(s,direction);
		return;
	}
	speed = Com_Clamp( 900, 2400, ASC_SoarPowerSpeed( ap ) * 2.2f );
	if (!guarded || blindGuard) {
	VectorScale( direction, speed * 0.20f, bp->velocity );
	bp->velocity[2] = -speed;
	bp->powerups[PW_KNOCKBACK_SPEED] = (int)speed;
	bp->timers[tmFreeze] = 0;
	bp->timers[tmKnockback] = 1200;
	if (s->followKick) bp->timers[tmKnockback] = ASC_CZ_HITSTUN_MS;
	else if (s->direction == ASC_AIR_KICK_ANIM_STATE)
		bp->timers[tmKnockback] = ASC_FOLLOW_HITSTUN_MS;
	bp->knockBackDirection = ASC_KNOCKBACK_WORLD_DOWN;
	if (s->followKick || s->direction == ASC_AIR_KICK_ANIM_STATE) {
		direction[2]=0;
		if (VectorNormalize(direction)<.01f) {
			vec3_t angles;
			VectorSet(angles,0,ap->viewangles[YAW],0);
			AngleVectors(angles,direction,NULL,NULL);
		}
		VectorScale(direction,speed*(s->followKick?1.30f:.65f),bp->velocity);
		if(s->followKick)bp->powerups[PW_KNOCKBACK_SPEED]=(int)(speed*1.30f);
		bp->knockBackDirection=s->followKick ? ASC_KNOCKBACK_CZ_FORWARD : ASC_KNOCKBACK_FOLLOW_FORWARD;
	}
	if (s->normalStrike && !s->counters && !s->followKick) {
		if (s->chaseStep) {
			VectorScale(direction, speed * 0.45f, bp->velocity);
			bp->powerups[PW_KNOCKBACK_SPEED] = (int)(speed * 0.45f);
			bp->knockBackDirection = 5;
			bp->timers[tmKnockback] = 650;
		} else if (s->direction == 1) {
			bp->velocity[2] = speed;
			bp->knockBackDirection = 1;
		} else if (s->direction == 3 || s->direction == 4) {
			vec3_t right;
			AngleVectors(ap->viewangles, NULL, right, NULL);
			VectorScale(right, s->direction == 3 ? -speed : speed, bp->velocity);
			bp->knockBackDirection = s->direction == 3 ? 4 : 3;
		}
	}
	bp->stats[stMeleeState] = stMeleeStartHit;
	bp->bitFlags &= ~usingMelee;
	G_InterruptPowerForMelee(b);
	}
	if (guarded && (s->chargedStrike || (s->normalStrike && !s->followKick && !s->chaseStep))) {
		BG_BreakGuard(bp);
	} else if (guarded && bp->powerups[PW_GUARD_CONTACT]>=0) {
		bp->powerups[PW_GUARD_CONTACT] = 300;
	}
	/* Current parry .15*1.10, raised 25%, also used by charged strikes.
	 * Keep plain Soar interception at its existing acquisition damage. */
	damage=(int)(ap->powerLevel[plCurrent]
		*((s->normalStrike || s->counters>0 || s->damageScale>=.15f)?0.20625f:s->damageScale)
		*ap->stats[stMeleeAttack]);
	if (s->direction == ASC_AIR_KICK_ANIM_STATE) damage=(int)(ap->powerLevel[plCurrent]*.05f*ap->stats[stMeleeAttack]);
	if (s->chaseStep) damage = (int)(damage * (s->chaseStep == 1 ? 0.30f : 0.20f));
	if (guarded) damage = (int)(damage * 0.3f);
	if ( damage < 1 ) damage = 1;
	bp->powerLevel[plDamageFromMelee] += (int)G_SparringDamage(s->defender,s->attacker,damage);
	G_RecordMeleePressure(s->defender,s->attacker);
	bp->persistant[PERS_ATTACKER] = s->attacker;
	ZEQ_AI_RoundsRecordDamageSource( s->defender, s->attacker );
	if(!guarded || blindGuard) {
		ZEQ_AI_PowerRecordLaunch(s->defender,s->attacker);
		ZEQ_AI_RecordMeleeLaunch(s->defender,s->attacker);
	}
	if (s->chargedStrike && !guarded && !s->kiReserveAwarded[0]) {
		BG_KiReserveEarn(ap);
		s->kiReserveAwarded[0] = qtrue;
	}
	BG_AddPredictableEventToPlayerstate(EV_MELEE_KNOCKBACK,s->normalStrike ? 1 : 0,ap);
	ascSoarEscapeLockUntil[s->defender] = level.time + ASC_SOAR_ESCAPE_LOCK_TIME;
	if((!guarded || blindGuard) && (!s->followKick || (s->counters && !s->parryFollowUsed))
		&& s->chaseStep < 2 && (s->normalStrike || s->counters>0 || s->damageScale>=.15f)) {
		ascZFollow[s->attacker].chaseStep=s->chaseStep;
		memcpy(ascZFollow[s->attacker].kiReserveAwarded,s->kiReserveAwarded,sizeof(s->kiReserveAwarded));
		ascZFollow[s->attacker].parryFollowUsed=s->parryFollowUsed || s->followKick;
		ASC_ZRecordFollow(s->attacker,s->defender,s->counters?2:s->direction?s->direction:2);
	}
}

/* Both kicks can travel toward the same contact. Sweep the opposing kick
 * separately so it cannot pass through terrain or another fighter. */
static void ASC_ZAdvanceOpposingKick(ascZExchange_t *s, int now) {
	gentity_t *ent=&g_entities[s->defender];
	playerState_t *ps=&ent->client->ps;
	vec3_t aim, end, angles, mins={-15,-15,MINS_Z}, maxs={15,15,32};
	trace_t tr;
	float distance, advance;
	if (s->opposingDirection!=ASC_AIR_KICK_ANIM_STATE || now<=s->opposingMoveAt) return;
	advance=ASC_AIR_KICK_TRAVEL*(now-s->opposingMoveAt)/ASC_AIR_KICK_TRAVEL_MS;
	s->opposingMoveAt=now;
	VectorSubtract(g_entities[s->attacker].client->ps.origin,ps->origin,aim);
	distance=VectorNormalize(aim);
	if (distance<=ASC_AIR_KICK_CONTACT) return;
	VectorMA(ps->origin,Com_Clamp(0,advance,distance-ASC_AIR_KICK_CONTACT),aim,end);
	trap_Trace(&tr,ps->origin,mins,maxs,end,s->defender,
		MASK_PLAYERSOLID | ((ent->r.svFlags & SVF_BOT) ? CONTENTS_BOTCLIP : 0));
	if (tr.startsolid || tr.allsolid || tr.fraction<=0) return;
	trap_UnlinkEntity(ent);
	VectorCopy(tr.endpos,ps->origin);
	VectorCopy(tr.endpos,ent->r.currentOrigin);
	trap_LinkEntity(ent);
	vectoangles(aim,angles);
	angles[ROLL]=0;
	SetClientViewAngle(ent,angles);
}

/* The kick advances at a fixed speed, clipping each step to the contact
 * radius and full player hull. A lost target leaves a forward whiff. */
static void ASC_ZAdvanceAirKick(ascZExchange_t *s) {
	gentity_t *ent = &g_entities[s->attacker];
	playerState_t *ps = &ent->client->ps;
	vec3_t aim, angles, end;
	vec3_t mins = {-15,-15,MINS_Z}, maxs = {15,15,32};
	trace_t tr;
	int now = level.time < s->impactAt ? level.time : s->impactAt;
	float distance = 0, advance;
	qboolean targetInPath = qfalse, obstructed = qfalse;

	if (now <= s->kickMoveTime) return;
	if (s->opposingDirection) ASC_ZAdvanceOpposingKick(s,now);
	advance = ASC_AIR_KICK_TRAVEL * (now - s->kickMoveTime) / ASC_AIR_KICK_TRAVEL_MS;
	s->kickMoveTime = now;
	if (s->defender >= 0) {
		playerState_t *bp = &g_entities[s->defender].client->ps;
		VectorSubtract(bp->origin,ps->origin,aim);
		distance = VectorNormalize(aim);
		if (distance > 0.01f && DotProduct(aim,s->kickDirection) >= 0.5f
			&& !(bp->bitFlags & usingZanzoken)
			&& !(bp->eFlags & (EF_SPAWN_PROTECTED|EF_TRANSFORM_WAVE)) && !BG_TierWindupAura(bp)) {
			trap_Trace(&tr,ps->origin,NULL,NULL,bp->origin,s->attacker,MASK_SOLID);
			if (!tr.startsolid && !tr.allsolid && tr.fraction == 1) {
				targetInPath = qtrue;
				VectorCopy(aim,s->kickDirection);
				if (distance - ASC_AIR_KICK_CONTACT < advance)
					advance = Com_Clamp(0,advance,distance-ASC_AIR_KICK_CONTACT);
			}
		}
	}
	vectoangles(s->kickDirection,angles);
	angles[ROLL] = 0;
	SetClientViewAngle(ent,angles);

	if (advance > 0) {
		VectorMA(ps->origin,advance,s->kickDirection,end);
		trap_Trace(&tr,ps->origin,mins,maxs,end,s->attacker,
			MASK_PLAYERSOLID | ((ent->r.svFlags & SVF_BOT) ? CONTENTS_BOTCLIP : 0));
		obstructed = tr.startsolid || tr.allsolid || tr.fraction < 1;
		if (!tr.startsolid && !tr.allsolid && tr.fraction > 0) {
			trap_UnlinkEntity(ent);
			VectorCopy(tr.endpos,ps->origin);
			VectorCopy(tr.endpos,ent->r.currentOrigin);
			trap_LinkEntity(ent);
		}
		advance *= tr.fraction;
		if (obstructed && (!targetInPath || tr.entityNum != s->defender
			|| tr.startsolid || tr.allsolid)) targetInPath = qfalse;
	}
	if (targetInPath && distance - advance <= ASC_AIR_KICK_CONTACT + 0.01f)
		ASC_ZImpact(s);
	if (s->impacted || obstructed || now >= s->impactAt) {
		s->impacted = qtrue;
		/* A sparse command stream still obeys the original time limit. */
		s->endAt = now + ASC_ZCOUNTER_RECOVERY_MS;
	}
}

static qboolean ASC_ZValidate( int owner ) {
	ascZExchange_t *s = &ascZExchanges[owner];
	qboolean releasedHeavy = s->normalStrike && !s->counters && !s->followKick && !s->chaseStep;
	int i, n;
	if ( !s->active ) return qfalse;
	for ( i = 0; i < 2; i++ ) {
		n = i == 0 ? s->attacker : s->defender;
		if (n < 0) continue;
		if ( !ASC_ZFighterValid( n )
			|| (s->normalStrike && !s->counters && (g_entities[n].client->ps.bitFlags & usingZanzoken)
				&& (i == 0 || s->direction != ASC_AIR_KICK_ANIM_STATE))
			|| (!releasedHeavy && s->normalStrike && !s->counters && i==0
				&& g_entities[n].client->ps.timers[tmFreeze]>0)
			|| g_entities[n].client->pers.enterTime != s->session[i]
			|| g_entities[n].client->ps.persistant[PERS_SPAWN_COUNT] != s->spawn[i]
			/* Damage can stop a preparation. A released heavy still checks actual
			 * contact at impact, and its defender can use the Zanzoken window. */
			|| ( !releasedHeavy && !( s->impacted && i == 1 )
				&& ( g_entities[n].client->ps.damageEvent != s->damageEvent[i]
					|| g_entities[n].client->ps.powerLevel[plHealth] < s->health[i]
					|| g_entities[n].client->ps.powerLevel[plDamageFromMelee] > 0
					|| g_entities[n].client->ps.powerLevel[plDamageFromEnergy] > 0
					|| (g_entities[n].client->ps.timers[tmKnockback] > 0
						&& !(i == 1 && s->launchedDefender))
					|| g_entities[n].client->ps.timers[tmImpede] > 0 ) ) ) {
			ASC_ZFinish( owner, qfalse );
			return qfalse;
		}
	}
	return qtrue;
}

static qboolean ASC_ZParryWindow(const ascZExchange_t *s) {
	if (s->impacted || s->opposingDirection || s->defender < 0 || level.time >= s->impactAt) return qfalse;
	if (s->direction == ASC_AIR_KICK_ANIM_STATE) {
		float reach = ASC_AIR_KICK_CONTACT
			+ ASC_AIR_KICK_TRAVEL * ASC_ZCOUNTER_PARRY_MS / ASC_AIR_KICK_TRAVEL_MS;
		return DistanceSquared(g_entities[s->attacker].client->ps.origin,
			g_entities[s->defender].client->ps.origin) <= reach*reach;
	}
	return level.time >= s->impactAt - ASC_ZCOUNTER_PARRY_MS;
}

static qboolean ASC_ZCounter( int owner ) {
	ascZExchange_t *s = &ascZExchanges[owner];
	int oldAttacker = s->attacker, newAttacker = s->defender;
	int count = s->counters + 1, cost;
	float damageScale = s->damageScale;
	qboolean normalStrike = s->normalStrike;
	qboolean followKick = s->followKick;
	qboolean parryFollowUsed = s->parryFollowUsed;
	int chaseStep = s->chaseStep;
	qboolean previousAttackerAwarded = s->kiReserveAwarded[0];
	playerState_t *ps;
	vec3_t position;
	if (!ASC_ZParryWindow(s) || !ASC_BotComboReady(newAttacker)) return qfalse;
	ps = &g_entities[newAttacker].client->ps;
	if (normalStrike && !s->counters && (ps->weaponstate != WEAPON_READY
		|| ps->timers[tmFreeze] > 0 || ps->timers[tmImpede] > 0
		|| (ps->bitFlags & (usingWeapon|isGuiding|usingAlter|usingSoar)))) return qfalse;
	cost = ps->powerLevel[plMaximum] * ( 6 + s->counters * 4 ) / 100;
	if ( cost < 1 ) cost = 1;
	if ( !( ps->states & canZanzoken ) || ps->stats[stZanzokenCharges] <= 0
		|| ps->powerLevel[plFatigue] - ps->powerLevel[plUseFatigue] < cost
		|| !ASC_ZFindPlacement( &g_entities[newAttacker], &g_entities[oldAttacker], position ) ) return qfalse;
	ps->powerLevel[plFatigue] -= cost;
	ps->stats[stZanzokenCharges]--;
	ASC_BotComboSpent(newAttacker);
	if (!s->kiReserveAwarded[1]) BG_KiReserveEarn(ps);
	if ( ps->timers[tmZanzokenRecharge] <= 0 )
		ps->timers[tmZanzokenRecharge] = ASC_ZANZOKEN_RECHARGE_MS;
	ASC_ZBlinkTo( &g_entities[newAttacker], position );
	if ( count >= ASC_ZCOUNTER_MAX_COUNTERS ) {
		ASC_ZFinish( owner, qtrue );
		return qtrue;
	}
	ASC_ZPrepareProfile( owner, newAttacker, oldAttacker, count, damageScale, normalStrike, followKick );
	ascZExchanges[owner].chaseStep = chaseStep ? 2 : 0;
	ascZExchanges[owner].parryFollowUsed = parryFollowUsed;
	ascZExchanges[owner].kiReserveAwarded[0] = qtrue;
	ascZExchanges[owner].kiReserveAwarded[1] = previousAttackerAwarded;
	return qtrue;
}

static qboolean ASC_ZTryFollow(int n,usercmd_t *cmd) {
	int t=ascZFollow[n].target-1,owner=ascZOwner[n]-1,cost;
	playerState_t *ap,*bp;
	qboolean chase = cmd->upmove >= 0 && cmd->forwardmove > 0;
	qboolean landed;
	int chaseStep = ascZFollow[n].chaseStep + 1;
	vec3_t position;
	if(!ASC_BotComboReady(n) || t<0 || t>=level.maxclients || (chase && level.time>ascZFollow[n].until)
		|| level.time<ascZFollow[n].until-ASC_Z_FOLLOW_MS
		|| !ASC_ZFighterValid(n) || !ASC_ZFighterValidForFollow(t,!chase)) return qfalse;
	ap=&g_entities[n].client->ps;bp=&g_entities[t].client->ps;
	landed=!chase && (bp->bitFlags & isCrashed) && bp->timers[tmCrash]<0
		&& bp->persistant[PERS_ATTACKER]==n;
	if(ap->persistant[PERS_SPAWN_COUNT]!=ascZFollow[n].spawn[0]
		|| bp->persistant[PERS_SPAWN_COUNT]!=ascZFollow[n].spawn[1]
		|| g_entities[n].client->pers.enterTime!=ascZFollow[n].session[0]
		|| g_entities[t].client->pers.enterTime!=ascZFollow[n].session[1]
		|| ap->damageEvent!=ascZFollow[n].damageEvent
		|| ap->lockedTarget!=t+1 || (bp->eFlags & EF_TRANSFORM_WAVE)
		|| BG_TierWindupAura(bp) || ZEQ_AI_AreAllies(&g_entities[n],&g_entities[t])
		|| ap->powerLevel[plDamageFromMelee]>0 || ap->powerLevel[plDamageFromEnergy]>0
		|| ap->timers[tmKnockback]>0 || ap->timers[tmImpede]>0
		|| (ap->bitFlags & (usingWeapon|usingZanzoken|usingSoar|usingAlter))
		|| (!landed && bp->timers[tmKnockback]==0)
		|| (!chase && chaseStep>1)
		|| bp->powerLevel[plDamageFromMelee]>0
		|| bp->powerLevel[plDamageFromEnergy]>0
		|| DistanceSquared(ap->origin,bp->origin)>1400.0f*1400.0f
		|| !(ap->states & canZanzoken) || ap->stats[stZanzokenCharges]<=0) return qfalse;
	if ((g_entities[n].r.svFlags & SVF_BOT) && chaseStep>1
		&& ZEQ_AI_DifficultyGet(&g_entities[n])->level<=ZEQ_AI_DIFFICULTY_NORMAL) return qfalse;
	if(owner>=0 && (!ascZExchanges[owner].active || !ascZExchanges[owner].impacted
		|| ascZExchanges[owner].attacker!=n || ascZExchanges[owner].defender!=t)) return qfalse;
	if(ascZOwner[t] && ascZOwner[t]!=owner+1) return qfalse;
	cost=ap->powerLevel[plMaximum]*(chase && chaseStep > 1 ? 9 : 6)/100;if(cost<1)cost=1;
	if(ap->powerLevel[plFatigue]-ap->powerLevel[plUseFatigue]<cost
		|| !ASC_ZFindPlacement(&g_entities[n],&g_entities[t],position)) return qfalse;
	/* Hull/path checks above reject walls; failure spends nothing. */
	ascZFollow[n].target=0;
	if(owner>=0) ASC_ZFinish(owner,qfalse);
	ap->powerLevel[plFatigue]-=cost;ap->stats[stZanzokenCharges]--;
	ASC_BotComboSpent(n);
	if(ap->timers[tmZanzokenRecharge]<=0)ap->timers[tmZanzokenRecharge]=ASC_ZANZOKEN_RECHARGE_MS;
	ASC_ZBlinkTo(&g_entities[n],position);
	if (landed) {
		bp->bitFlags &= ~isCrashed;
		bp->timers[tmCrash]=0;
	}
	bp->timers[tmKnockback]=bp->timers[tmFreeze]=0;
	bp->powerups[PW_KNOCKBACK_SPEED]=0;VectorClear(bp->velocity);
	bp->stats[stMeleeState]=stMeleeInactive;bp->timers[tmMeleeIdle]=0;
	/* This is a continuation of the confirmed launch, not a fresh free heavy.
     * Set the profile before publishing so both Pmove and validation agree
     * on the short held contact; the existing timed Z counter remains open. */
	ASC_ZPrepareProfile(n,n,t,0,0.15f,qtrue,!chase);
	ascZExchanges[n].parryFollowUsed=ascZFollow[n].parryFollowUsed;
	memcpy(ascZExchanges[n].kiReserveAwarded,ascZFollow[n].kiReserveAwarded,sizeof(ascZExchanges[n].kiReserveAwarded));
	if (chase) {
		ascZExchanges[n].chaseStep = chaseStep;
		ASC_ZPublishPair(&ascZExchanges[n]);
	}
	ascZConsumedHeld[n]=qtrue;
	cmd->buttons &= ~BUTTON_TELEPORT;cmd->upmove=0;
	return qtrue;
}

#include "g_zchase.inc"

#define ASC_DOWN_FOLLOW_BUFFER_MS 180

static qboolean ASC_ZDownWindup(int owner,int n,int target) {
	const ascZExchange_t *s;
	if(owner<0 || owner>=MAX_CLIENTS) return qfalse;
	s=&ascZExchanges[owner];
	return target>0 && s->active && !s->impacted && s->attacker==n
		&& s->defender+1==target
		&& ((s->normalStrike && !s->followKick && s->direction==2)
			|| (s->counters && !s->parryFollowUsed))
		&& s->impactAt<=level.time+ASC_DOWN_FOLLOW_BUFFER_MS;
}

static qboolean ASC_ZLaunchDamagePending(int target) {
	const gclient_t *client;
	if(target<1 || target>level.maxclients) return qfalse;
	client=g_entities[target-1].client;
	return client && client->ps.powerLevel[plDamageFromMelee]>0;
}

/* Sample the unmodified Z key before capture/AI input filters consume it. */
static void ASC_ZProcessInput( gentity_t *ent, usercmd_t *cmd ) {
	int n = (int)( ent - g_entities ), owner;
	qboolean pressed, launched = ent->client->ps.timers[tmKnockback] != 0;
	ascZExchange_t *s;
	vec3_t direction, angles;
	pressed = ( cmd->buttons & BUTTON_TELEPORT ) && !ascZKeyHeld[n];
	ascZKeyHeld[n] = ( cmd->buttons & BUTTON_TELEPORT ) != 0;
	if (!(cmd->buttons & BUTTON_TELEPORT)) ascZConsumedHeld[n] = qfalse;
	if (ascZConsumedHeld[n]) cmd->buttons &= ~BUTTON_TELEPORT;
	owner = ascZOwner[n] - 1;
	if (pressed && ASC_ZChaseGuess(n, cmd)) return;
	if (!launched) {
		int target=ent->client->ps.lockedTarget;
		qboolean downFollow=target>0 && ascZFollow[n].target==target
			&& ascZFollow[n].direction==2 && target<=level.maxclients
			&& g_entities[target-1].client
			&& (g_entities[target-1].client->ps.timers[tmKnockback]!=0
				|| (g_entities[target-1].client->ps.bitFlags & isCrashed));
		qboolean windup=ASC_ZDownWindup(owner,n,target);
		qboolean pending=downFollow && ASC_ZLaunchDamagePending(target);
		if (ascZFollow[n].queuedTarget) {
			if(ascZFollow[n].queuedTarget!=target || level.time>ascZFollow[n].queuedUntil
				|| (!windup && !downFollow)) ascZFollow[n].queuedTarget=0;
			else if(!windup && !pending) {
				usercmd_t follow=*cmd;
				ascZFollow[n].queuedTarget=0;
				follow.upmove=-127;
				if(ASC_ZTryFollow(n,&follow)){
					ascZConsumedHeld[n]=ascZKeyHeld[n];
					cmd->buttons &= ~BUTTON_TELEPORT;
					cmd->upmove=0;
					return;
				}
			}
		}
		if (pressed) {
			if ((cmd->upmove<0 || cmd->forwardmove>0 || downFollow) && ASC_ZTryFollow(n,cmd)) return;
			if ((ent->r.svFlags & SVF_BOT) && cmd->forwardmove>0 && cmd->upmove<0 && target>0
				&& ascZFollow[n].target==target && level.time<=ascZFollow[n].until) {
				ascZConsumedHeld[n]=qtrue;
				cmd->buttons &= ~BUTTON_TELEPORT;
				cmd->upmove=0;
			}
			/* Keep a fresh down+Z edge across the impact command or the
			 * victim's next damage update. A whiff still grants no follow. */
			if ((cmd->upmove<0 && windup) || (pending && cmd->forwardmove<=0)) {
				ascZFollow[n].queuedTarget=target;
				ascZFollow[n].queuedUntil=level.time+ASC_DOWN_FOLLOW_BUFFER_MS;
				ascZConsumedHeld[n]=qtrue;
				cmd->buttons &= ~BUTTON_TELEPORT;
			}
			/* A blocked continuation must not become a free downward blink. */
			if (downFollow && cmd->upmove<0) {
				ascZConsumedHeld[n]=qtrue;
				cmd->buttons &= ~BUTTON_TELEPORT;
			}
		}
	} else ascZFollow[n].queuedTarget=0;
	/* Keep the raw edge above for parry. Do not pass the key to ordinary Pmove. */
	if (launched) {
		if (ascZKeyHeld[n]) ascZConsumedHeld[n] = qtrue;
		cmd->buttons &= ~BUTTON_TELEPORT;
	}
	if ( owner < 0 || owner >= MAX_CLIENTS || !ASC_ZValidate( owner ) ) return;
	s = &ascZExchanges[owner];
	if (!s->impacted && n == s->defender && pressed && ASC_ZCounter(owner)) {
		ascZConsumedHeld[n] = qtrue;
		ascZKeyHeld[n] = qtrue;
		cmd->buttons &= ~BUTTON_TELEPORT;
	}
	if ( !s->active ) return;
	if (n==s->defender && s->botParryAt>0 && level.time>=s->botParryAt
		&& !ascZKeyHeld[n] && ASC_ZParryWindow(s)) {
		s->botParryAt=0;
		if ((!s->normalStrike || s->counters || s->followKick
			|| !(ent->client->ps.bitFlags&usingBlock)) && ASC_ZCounter(owner)) {
			ascZConsumedHeld[n]=qtrue;
			cmd->buttons&=~BUTTON_TELEPORT;
		}
	}
	if ( !s->active ) return;
	if (!s->impacted) {
		if (s->direction == ASC_AIR_KICK_ANIM_STATE) ASC_ZAdvanceAirKick(s);
		else if (level.time >= s->impactAt) ASC_ZImpact(s);
	}
	if ( !s->active ) return;
	if ( level.time >= s->endAt ) {
		ASC_ZFinish( owner, qfalse );
		return;
	}
	ASC_ZPublishPair( s );
	if ( BG_ZCounterHolding( &ent->client->ps ) ) {
		cmd->buttons &= (BUTTON_TALK | BUTTON_BOOST);
		cmd->forwardmove = cmd->rightmove = cmd->upmove = 0;
		if ( n == s->attacker && !s->impacted && s->direction != ASC_AIR_KICK_ANIM_STATE ) {
			VectorSubtract( g_entities[s->defender].client->ps.origin,
				ent->client->ps.origin, direction );
			vectoangles( direction, angles ); angles[ROLL] = 0;
			SetClientViewAngle( ent, angles );
		}
	}
}

/* First normal-melee integration: a fully charged descending strike uses the
 * same visible windup/window. Other directions and breaker releases keep their
 * established rules. Guarded opponents retain the direct melee impact. */
static void ASC_ZTryStrongStrike( gentity_t *ent, usercmd_t *cmd ) {
	playerState_t *ps = &ent->client->ps;
	gentity_t *target;
	int n = (int)( ent - g_entities ), t = ps->lockedTarget - 1;
	int charge = ps->timers[tmMeleeCharge];
	int msec = cmd->serverTime - ps->commandTime;
	if ( ascZOwner[n] || ascSoarPursuitVictim[n] || ps->timers[tmFreeze] > 0
		|| ps->stats[stMeleeState] != stMeleeChargingPower
		|| !( ps->bitFlags & usingMelee ) || !ASC_ZFighterValid( t )
		|| ( charge < ASC_MELEE_HEAVY_CHARGE_MS && ( !( cmd->buttons & BUTTON_ALT_ATTACK )
			|| charge + Com_Clamp( 0, 200, msec ) < ASC_MELEE_HEAVY_CHARGE_MS ) ) ) return;
	target = &g_entities[t];
	if ( target->client->ps.knockBackDirection != 2
		|| ( target->client->ps.bitFlags & usingBlock )
		|| DistanceSquared( ps->origin, target->client->ps.origin ) > 80.0f * 80.0f ) return;
	if ( ASC_ZBegin( ent, target, qfalse, 0.15f ) ) {
		ascZExchanges[n].chargedStrike = qtrue;
		ps->powerLevel[plUseFatigue] += ps->powerLevel[plMaximum] * ASC_CHARGED_MELEE_FATIGUE;
	}
}

static qboolean ASC_ZPublishClient( gentity_t *ent ) {
	int n = (int)( ent - g_entities ), owner = ascZOwner[n] - 1;
	if ( owner < 0 || owner >= MAX_CLIENTS || !ASC_ZValidate( owner ) ) return qfalse;
	ASC_ZPublishPair( &ascZExchanges[owner] );
	return qtrue;
}



