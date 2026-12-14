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
// bg_misc.c -- both games misc functions, all completely stateless

#include "../../Shared/q_shared.h"
#include "bg_public.h"

/* FOLLOW contains another fighter's complete playerstate. A new life must
 * never inherit its transformation, weapon, stagger or mobility timeline.
 * Leave character attributes, progression and persistent scores untouched. */
void BG_KiReserveEarn( playerState_t *ps ) {
	if (ps->powerLevel[plKiReserve] < ASC_KI_RESERVE_MAX)
		ps->powerLevel[plKiReserve]++;
}

qboolean BG_KiReserveCanRelease( const playerState_t *ps ) {
	int windup = ps->powerLevel[plKiReserveWindup];
	return !windup || windup >= ASC_KI_RESERVE_MIN_MS;
}

void BG_ResetSpawnTransientState( playerState_t *ps ) {
	int i;
	memset(ps->timers,0,sizeof(ps->timers));
	ps->pm_flags=0; ps->pm_time=0;
	ps->bitFlags=0;
	ps->weaponstate=WEAPON_READY; ps->weaponTime=0;
	ps->torsoTimer=ps->legsTimer=0;
	ps->torsoAnim=ps->legsAnim=ANIM_IDLE;
	ps->stats[stTransformState]=0;
	ps->stats[stMeleeState]=0; ps->stats[stAnimState]=0;
	ps->stats[stChargePercentPrimary]=ps->stats[stChargePercentSecondary]=0;
	ps->stats[stSoarPursuitTime]=ps->stats[stSoarPursuitTarget]=0;
	ps->stats[stSoarRecovery]=ps->stats[stSoarRecoveryBoost]=0;
	ps->knockBackDirection=0;
	ps->powerLevel[plKiGrabTarget]=ps->powerLevel[plKiGrabOwner]=0;
	ps->powerLevel[plTierSelectLimit]=0;
	ps->powerLevel[plTierCharge]=0;
	ps->powerLevel[plTierShot]=0;
	ps->powerLevel[plTierSelectFloor]=0;
	ps->powerLevel[plKiReserve]=0;
	ps->powerLevel[plKiReserveWindup]=0;
	ps->powerLevel[plZanzokenDrift]=0;
	ps->powerLevel[plAirDashDrift]=0;
	ps->powerLevel[plUltimateDamageFloor]=0;
	for (i=0;i<MAX_POWERUPS;i++) if (i!=PW_SKILLS) ps->powerups[i]=0;
}

int BG_TierCheckpointTime(int steps, qboolean descending) {
	int first = descending ? ASC_TIER_DOWN_FIRST_MS : ASC_TIER_FIRST_CHECKPOINT_MS;
	int next = descending ? ASC_TIER_DOWN_NEXT_MS : ASC_TIER_NEXT_CHECKPOINT_MS;
	return steps > 0 ? first + (steps - 1) * next : 0;
}

int BG_TierReachedSteps(int elapsed, qboolean descending) {
	int first = BG_TierCheckpointTime(1, descending);
	int next = BG_TierCheckpointTime(2, descending) - first;
	return elapsed >= first ? 1 + (elapsed - first) / next : 0;
}

qboolean BG_TierWindupAura(const playerState_t *ps) {
	int elapsed=ps->powerLevel[plTierCharge];
	return (ps->bitFlags & keyTierUp) && (ps->eFlags & EF_AURA)
		&& (elapsed>0 || elapsed < -1)
		&& ps->powerLevel[plTierSelectLimit]>ps->powerLevel[plTierCurrent]+1;
}

qboolean BG_TierChargeAllowed(const playerState_t *ps) {
	return ps->pm_type == PM_NORMAL && !(ps->pm_flags & (PMF_FOLLOW | PMF_CAPSULE))
		&& ps->powerLevel[plHealth] > 0 && ps->weaponstate == WEAPON_READY
		&& !ps->powerLevel[plKiGrabOwner] && !ps->powerLevel[plKiGrabTarget]
		&& !(ps->bitFlags & (isDead | isUnconcious | isCrashed | usingSoar
			| usingZanzoken | isTransforming | isStruggling | usingMelee))
		&& !ps->timers[tmTransform] && !ps->timers[tmKnockback]
		&& !ps->timers[tmFreeze] && !ps->timers[tmImpede] && ps->timers[tmParryPose] >= 0
		&& !BG_ZCounterRole(ps) && !BG_DownChargeActive(ps);
}

/* Shared Tournament-of-Power knockout and revive state. */
void BG_ApplyKiGrabAnimation( playerState_t *ps ) {
	int pose;
	if ( !ps || !ps->persistant[PERS_ASC_TOURNAMENT] ) return;
	if ( ps->powerLevel[plKiGrabOwner] > 0 && BG_TournamentIsKnockedOut(ps) )
		pose = ANIM_DEATH_AIR;
	else if ( ps->powerLevel[plKiGrabTarget] > 0
		&& !(ps->bitFlags & (isDead | isUnconcious)) )
		pose = ANIM_KI_ATTACK1_PREPARE;
	else return;
	if ( (ps->torsoAnim & ~ANIM_TOGGLEBIT) != pose )
		ps->torsoAnim = pose | ((ps->torsoAnim ^ ANIM_TOGGLEBIT) & ANIM_TOGGLEBIT);
	if ( (ps->legsAnim & ~ANIM_TOGGLEBIT) != pose )
		ps->legsAnim = pose | ((ps->legsAnim ^ ANIM_TOGGLEBIT) & ANIM_TOGGLEBIT);
	ps->legsTimer = ps->torsoTimer = 0;
}

qboolean BG_TournamentIsKnockedOut( const playerState_t *ps ) {
	return ps
		&& ps->persistant[PERS_ASC_TOURNAMENT]
		&& ( ps->bitFlags & isUnconcious )
		&& ps->powerups[PW_STATE] == ASC_TOURNAMENT_KO_STATE;
}

void BG_TournamentBeginKnockout( playerState_t *ps ) {
	if ( !ps ) return;
	ps->bitFlags |= isUnconcious;
	ps->bitFlags &= ~( isDead | isStruggling | isCrashed );
	ps->powerups[PW_STATE] = ASC_TOURNAMENT_KO_STATE;
	ps->powerLevel[plHealth] = 0;
	ps->powerLevel[plTournamentReviveProgress] = 0;
	ps->timers[tmRecover] = 0;
	ps->timers[tmFreeze] = 0;
	ps->timers[tmKnockback] = 0;
	ps->timers[tmImpede] = 0;
	VectorClear( ps->velocity );
}

qboolean BG_TournamentApplyReviveEnergy( playerState_t *ps, int energyMs ) {
	int maximum;
	int progress;
	if ( !BG_TournamentIsKnockedOut( ps ) || energyMs <= 0 ) return qfalse;
	progress = ps->powerLevel[plTournamentReviveProgress] + energyMs;
	if ( progress < ASC_TOURNAMENT_REVIVE_REQUIRED_MS ) {
		ps->powerLevel[plTournamentReviveProgress] = progress;
		return qtrue;
	}
	maximum = ps->powerLevel[plMaximum];
	if ( maximum < 1 ) maximum = 1;
	ps->powerLevel[plHealth] = maximum * ASC_TOURNAMENT_REVIVE_HEALTH_PERCENT / 100;
	if ( ps->powerLevel[plHealth] < 1 ) ps->powerLevel[plHealth] = 1;
	ps->powerLevel[plDrainHealth] = 0;
	/* Revived life is deliberately low, but the missing part must remain
	 * recoverable with the ordinary healing/fatigue inputs. */
	if(ps->powerLevel[plHealthPool]<maximum-ps->powerLevel[plHealth])
		ps->powerLevel[plHealthPool]=maximum-ps->powerLevel[plHealth];
	ps->powerLevel[plTournamentReviveProgress] = 0;
	ps->bitFlags &= ~( isUnconcious | isDead | isCrashed );
	ps->powerups[PW_STATE] = 0;
	ps->timers[tmRecover] = 0;
	ps->weaponstate = WEAPON_READY;
	BG_AddPredictableEventToPlayerstate( EV_SYNCTIER, 0, ps );
	return qtrue;
}

/* Only real input release can rearm a melee/teleport-consumed attack. Pmove
 * edits cmd.buttons internally and may simulate several steps per command. */
void BG_UpdateCombatAttackLatches( playerState_t *ps, int rawButtons, qboolean consumed ) {
	if (!(rawButtons & BUTTON_ATTACK)) ps->pm_flags &= ~PMF_ATTACK1_HELD;
	else if (consumed) ps->pm_flags |= PMF_ATTACK1_HELD;
	if (!(rawButtons & BUTTON_ALT_ATTACK)) ps->pm_flags &= ~PMF_ATTACK2_HELD;
	else if (consumed) ps->pm_flags |= PMF_ATTACK2_HELD;
}

/* Shared by normal fighter flight, the KO camera and its server-side portal. */
int BG_FighterMoveSpeed(const playerState_t *ps) {
	return (int)(ps->powerLevel[plFatigue]/72.81 + ps->stats[stSpeed]);
}
float BG_FlightSpeedFactor(qboolean boosting,int buttons) {
	if(buttons & BUTTON_WALKING) return 1.0f;
	return boosting ? 4.4f : 1.1f;
}

float BG_SoarClosingScale( const playerState_t *ps, const vec3_t forward ) {
	vec3_t motion;
	int elapsed;
	if (ps->stats[stSoarPursuitTarget]<=0
		|| ps->stats[stSoarPursuitTarget]>MAX_CLIENTS
		|| ps->stats[stSoarPursuitTime]<=0
		|| ps->stats[stSoarPursuitTime]>ASC_SOAR_PURSUIT_WINDOW_MS-600
		|| ps->powerLevel[plFatigue]<=ps->powerLevel[plMaximum]/5) return 1;
	elapsed=ASC_SOAR_PURSUIT_WINDOW_MS-ps->stats[stSoarPursuitTime]-600;
	if (elapsed%2400>=800) return 1;
	VectorCopy(ps->velocity,motion);
	return VectorNormalize(motion)>0 && DotProduct(motion,forward)>0.95f ? 1.12f : 1;
}

float BG_SoarHealthScale( const playerState_t *ps ) {
	float ratio;
	if(!ps || ps->powerLevel[plMaximum]<=0) return 1;
	ratio=Com_Clamp(0,1,(float)ps->powerLevel[plHealth]/ps->powerLevel[plMaximum]);
	return 0.65f+0.35f*ratio;
}

void BG_SpendSpecialCharge( playerState_t *ps ) {
	if ( ps->stats[stSoarCharges] > 0 ) ps->stats[stSoarCharges]--;
	if ( ps->timers[tmSoarRecharge] <= 0 ) ps->timers[tmSoarRecharge] = ASC_SPECIAL_RECHARGE_MS;
}

void BG_BreakGuard( playerState_t *ps ) {
	if ( ps->powerups[PW_GUARD_CONTACT] >= 0 ) {
		BG_AddPredictableEventToPlayerstate( EV_BLOCK, ASC_BLOCK_GUARD_BREAK, ps );
	}
	ps->powerups[PW_GUARD_CONTACT] = -ASC_GUARD_BREAK_MS;
	ps->bitFlags &= ~usingBlock;
	ps->eFlags &= ~EF_BLAST_GUARD;
	ps->timers[tmParryWindow] = 0;
	if ( ps->stats[stMeleeState] == stMeleeUsingBlock ) {
		ps->stats[stMeleeState] = stMeleeIdle;
	}
}

qboolean BG_DownChargeActive( const playerState_t *ps ) {
	return ps->stats[stMeleeState] >= stMeleeChargingDown
		&& ps->stats[stMeleeState] <= stMeleeDownMiss;
}

void BG_ApplyDownChargeAnimation( playerState_t *ps ) {
	int pose;
	if ( !BG_DownChargeActive(ps) || (ps->bitFlags & usingBallFlip) || ps->timers[tmFreeze] > 0
		|| ps->timers[tmKnockback] > 0 || ps->timers[tmImpede] > 0 || (ps->bitFlags &
		(isDead|isUnconcious|isCrashed|usingZanzoken|usingSoar|isTransforming)) ) return;
	pose = ps->stats[stMeleeState] == stMeleeDownMiss
		? ANIM_POWER_MELEE_2_HIT : ANIM_POWER_MELEE_2_CHARGE;
	if (ps->stats[stAnimState] == 1) pose = ANIM_POWER_MELEE_1_CHARGE;
	else if (ps->stats[stAnimState] == 3) pose = ANIM_POWER_MELEE_3_CHARGE;
	else if (ps->stats[stAnimState] == 4) pose = ANIM_POWER_MELEE_4_CHARGE;
	else if (ps->stats[stAnimState] == ASC_AIR_KICK_ANIM_STATE) pose = ANIM_POWER_MELEE_3_HIT;
	else if (ps->stats[stAnimState] == 0 && ps->stats[stMeleeState] == stMeleeDownMiss) pose = ANIM_FLY_IDLE;
	/* Apply the same charge pose to both animation tracks. */
	if ((ps->torsoAnim & ~ANIM_TOGGLEBIT) != pose)
		ps->torsoAnim = pose | ((ps->torsoAnim ^ ANIM_TOGGLEBIT) & ANIM_TOGGLEBIT);
	if ((ps->legsAnim & ~ANIM_TOGGLEBIT) != pose)
		ps->legsAnim = pose | ((ps->legsAnim ^ ANIM_TOGGLEBIT) & ANIM_TOGGLEBIT);
	ps->torsoTimer = ps->legsTimer = 0;
}

/* Sequence presentation reuses two existing replicated stats. No playerstate
 * layout or network command is added for the Zanzoken counter exchange. */
int BG_ZCounterRole( const playerState_t *ps ) {
	int role;
	if ( !ps || ps->stats[stSoarPursuitTime] <= 0 ) return 0;
	role = ps->stats[stSoarPursuitTarget];
	if ( role == ASC_AIR_KICK_SOLO ) return 1;
	if ( role > ASC_ZCOUNTER_ATTACK_BASE
		&& role <= ASC_ZCOUNTER_ATTACK_BASE + MAX_CLIENTS ) return 1;
	if ( role > ASC_ZCOUNTER_DEFEND_BASE
		&& role <= ASC_ZCOUNTER_DEFEND_BASE + MAX_CLIENTS ) return -1;
	if ( role > ASC_ZCOUNTER_FREE_DEFEND_BASE
		&& role <= ASC_ZCOUNTER_FREE_DEFEND_BASE + MAX_CLIENTS ) return -1;
	if ( role > ASC_ZCOUNTER_NORMAL_ATTACK_BASE
		&& role <= ASC_ZCOUNTER_NORMAL_ATTACK_BASE + MAX_CLIENTS ) return 1;
	if ( role > ASC_ZCOUNTER_NORMAL_DEFEND_BASE
		&& role <= ASC_ZCOUNTER_NORMAL_DEFEND_BASE + MAX_CLIENTS ) return -1;
	return 0;
}

qboolean BG_ZCounterFreeDefender( const playerState_t *ps ) {
	return ps->stats[stSoarPursuitTime] > 0
		&& ps->stats[stSoarPursuitTarget] > ASC_ZCOUNTER_FREE_DEFEND_BASE
		&& ps->stats[stSoarPursuitTarget] <= ASC_ZCOUNTER_FREE_DEFEND_BASE + MAX_CLIENTS;
}

qboolean BG_ZCounterNormalStrike( const playerState_t *ps ) {
	int marker=ps->stats[stSoarPursuitTarget];
	return BG_ZCounterFreeDefender(ps) || (ps->stats[stSoarPursuitTime]>0
		&& ((marker>ASC_ZCOUNTER_NORMAL_ATTACK_BASE && marker<=ASC_ZCOUNTER_NORMAL_ATTACK_BASE+MAX_CLIENTS)
			|| (marker>ASC_ZCOUNTER_NORMAL_DEFEND_BASE && marker<=ASC_ZCOUNTER_NORMAL_DEFEND_BASE+MAX_CLIENTS)));
}

int BG_ZCounterTarget( const playerState_t *ps ) {
	int role = BG_ZCounterRole( ps );
	if ( !role || ps->stats[stSoarPursuitTarget] == ASC_AIR_KICK_SOLO ) return -1;
	if (BG_ZCounterFreeDefender(ps)) return ps->stats[stSoarPursuitTarget]
		- ASC_ZCOUNTER_FREE_DEFEND_BASE - 1;
	if (BG_ZCounterNormalStrike(ps)) return ps->stats[stSoarPursuitTarget]
		- (role>0?ASC_ZCOUNTER_NORMAL_ATTACK_BASE:ASC_ZCOUNTER_NORMAL_DEFEND_BASE)-1;
	return ps->stats[stSoarPursuitTarget]
		- ( role > 0 ? ASC_ZCOUNTER_ATTACK_BASE : ASC_ZCOUNTER_DEFEND_BASE ) - 1;
}

qboolean BG_ZCounterHolding( const playerState_t *ps ) {
	int role = BG_ZCounterRole( ps );
	if (BG_ZCounterFreeDefender(ps)) return qfalse;
	return role > 0 || ( role < 0
		&& ps->stats[stSoarPursuitTime] > ASC_ZCOUNTER_RECOVERY_MS );
}

qboolean BG_AirKickActive( const playerState_t *ps ) {
	return BG_ZCounterRole(ps) > 0 && ps->stats[stAnimState] == ASC_AIR_KICK_ANIM_STATE;
}

void BG_ApplyZCounterAnimation( playerState_t *ps ) {
	int pose, role;
	role = BG_ZCounterRole( ps );
	if ( !role || ( ps->bitFlags & ( isDead | isUnconcious | isCrashed ) ) ) return;
	if ( role < 0 ) {
		if ( !BG_ZCounterHolding( ps ) ) return;
		pose = ANIM_FLY_IDLE;
	} else {
		pose = ps->stats[stSoarPursuitTime]
			> ASC_ZCOUNTER_RECOVERY_MS + ASC_ZCOUNTER_SWING_MS
			? ANIM_POWER_MELEE_2_CHARGE : ANIM_POWER_MELEE_2_HIT;
		if (ps->stats[stAnimState] == 97) pose = ANIM_SPEED_MELEE_ATTACK;
		else if (ps->stats[stAnimState] == 1) pose = ps->stats[stSoarPursuitTime] > ASC_ZCOUNTER_RECOVERY_MS + ASC_ZCOUNTER_SWING_MS ? ANIM_POWER_MELEE_1_CHARGE : ANIM_POWER_MELEE_1_HIT;
		else if (ps->stats[stAnimState] == 3) pose = ps->stats[stSoarPursuitTime] > ASC_ZCOUNTER_RECOVERY_MS + ASC_ZCOUNTER_SWING_MS ? ANIM_POWER_MELEE_3_CHARGE : ANIM_POWER_MELEE_3_HIT;
		else if (ps->stats[stAnimState] == 4) pose = ps->stats[stSoarPursuitTime] > ASC_ZCOUNTER_RECOVERY_MS + ASC_ZCOUNTER_SWING_MS ? ANIM_POWER_MELEE_4_CHARGE : ANIM_POWER_MELEE_4_HIT;
		else if (ps->stats[stAnimState] == ASC_AIR_KICK_ANIM_STATE) pose = ANIM_POWER_MELEE_3_HIT;
		else if(ps->stats[stAnimState]==99) pose=ps->stats[stSoarPursuitTime]
			> ASC_ZCOUNTER_RECOVERY_MS+ASC_ZCOUNTER_SWING_MS
			? ANIM_POWER_MELEE_3_CHARGE : ANIM_POWER_MELEE_3_HIT;
	}
	if ( ( ps->legsAnim & ~ANIM_TOGGLEBIT ) != pose )
		ps->legsAnim = pose | (( ps->legsAnim ^ ANIM_TOGGLEBIT ) & ANIM_TOGGLEBIT);
	if ( ( ps->torsoAnim & ~ANIM_TOGGLEBIT ) != pose )
		ps->torsoAnim = pose | (( ps->torsoAnim ^ ANIM_TOGGLEBIT ) & ANIM_TOGGLEBIT);
	ps->legsTimer = ps->torsoTimer = 0;
}

void BG_ApplyParryAnimation( playerState_t *ps ) {
	int pose;
	if ( ps->timers[tmParryPose] >= 0
		|| ps->timers[tmKnockback] > 0
		|| (ps->bitFlags & (isDead | isUnconcious | isCrashed | isTransforming)) ) return;
	pose = ps->timers[tmParryPose] < -250 ? ANIM_PUSH : ANIM_DEFLECT;
	/* Change clips once per phase, never restart the loop every frame. */
	if ( (ps->legsAnim & ~ANIM_TOGGLEBIT) != pose )
		ps->legsAnim = pose | ((ps->legsAnim ^ ANIM_TOGGLEBIT) & ANIM_TOGGLEBIT);
	if ( (ps->torsoAnim & ~ANIM_TOGGLEBIT) != pose )
		ps->torsoAnim = pose | ((ps->torsoAnim ^ ANIM_TOGGLEBIT) & ANIM_TOGGLEBIT);
	ps->legsTimer = ps->torsoTimer = 0;
}

//======================================================================

#define	QUADB1(t)		(t*t)
#define	QUADB2(t)		(2*t*(1-t))
#define	QUADB3(t)		((1-t)*(1-t))

#define	QUADB1dt(t)		(2*t)
#define	QUADB2dt(t)		(2-4*t)
#define	QUADB3dt(t)		(2*t-2)

void BG_LerpQuadraticSpline( const vec3_t cp1, const vec3_t cp2, const vec3_t cp3, float t, vec3_t lerpBase )
{
	// CP1: Start point
	// CP2: Mid point
	// CP3: End point
	lerpBase[0] = cp1[0]*QUADB1(t) + cp2[0]*QUADB2(t) + cp3[0]*QUADB3(t);
	lerpBase[1] = cp1[1]*QUADB1(t) + cp2[1]*QUADB2(t) + cp3[1]*QUADB3(t);
	lerpBase[2] = cp1[2]*QUADB1(t) + cp2[2]*QUADB2(t) + cp3[2]*QUADB3(t);
}

void BG_LerpQuadraticSplineDelta( const vec3_t cp1, const vec3_t cp2, const vec3_t cp3, float t, vec3_t lerpDelta )
{
	// CP1: Start point
	// CP2: Mid point
	// CP3: End point
	lerpDelta[0] = cp1[0]*QUADB1(t) + cp2[0]*QUADB2(t) + cp3[0]*QUADB3(t);
	lerpDelta[1] = cp1[1]*QUADB1(t) + cp2[1]*QUADB2(t) + cp3[1]*QUADB3(t);
	lerpDelta[2] = cp1[2]*QUADB1(t) + cp2[2]*QUADB2(t) + cp3[2]*QUADB3(t);
	VectorInverse( lerpDelta );
}


/*
================
BG_EvaluateTrajectory

================
*/
void BG_EvaluateTrajectory( entityState_t *es, const trajectory_t *tr, int atTime, vec3_t result ) {
	float			deltaTime;
	float			phase;
	float			v0;
	vec3_t			dir;

	switch( tr->trType ) {
	case TR_STATIONARY:
	case TR_INTERPOLATE:
		VectorCopy( tr->trBase, result );
		break;

	case TR_LINEAR:
	case TR_DRUNKEN:
		deltaTime = ( atTime - tr->trTime ) * 0.001;	// milliseconds to seconds
		VectorMA( tr->trBase, deltaTime, tr->trDelta, result );

		if ( tr->trType == TR_DRUNKEN ) { // trDuration is how much the missile will wobble
			vec3_t	axis[3];
			float	ph1, ph2;

			if ( VectorNormalize2( tr->trDelta, axis[0] ) == 0.0f ) {
				VectorSet( axis[0], 0, 0, 1 );
			}
			MakeNormalVectors( tr->trDelta, axis[1], axis[2] );
			RotateAroundDirection( axis, deltaTime );
			ph1 = sin( deltaTime * M_PI * 2 );
			ph2 = (cos( deltaTime * M_PI * 2 ) - ph1) + cos( deltaTime * M_PI * 4 );
			VectorMA( result, tr->trDuration * ph1, axis[1], result );
			VectorMA( result, tr->trDuration * ph2, axis[2], result );
		}
		break;

	case TR_SINE:
		deltaTime = ( atTime - tr->trTime ) / (float) tr->trDuration;
		phase = sin( deltaTime * M_PI * 2 );
		VectorMA( tr->trBase, phase, tr->trDelta, result );
		break;

	case TR_LINEAR_STOP:
		if ( atTime > tr->trTime + tr->trDuration ) {
			atTime = tr->trTime + tr->trDuration;
		}
		deltaTime = ( atTime - tr->trTime ) * 0.001;	// milliseconds to seconds
		if ( deltaTime < 0 ) {
			deltaTime = 0;
		}
		VectorMA( tr->trBase, deltaTime, tr->trDelta, result );
		break;

	case TR_GRAVITY:
		deltaTime = ( atTime - tr->trTime ) * 0.001;	// milliseconds to seconds
		VectorMA( tr->trBase, deltaTime, tr->trDelta, result );
		result[2] -= 0.5 * DEFAULT_GRAVITY * deltaTime * deltaTime;		// FIXME: local gravity...
		break;

	case TR_ACCEL:
		deltaTime = ( atTime - tr->trTime ) * 0.001f;	// milliseconds to seconds

		/*
			NOTE:
			There's a problem with accelerated missiles being able to
			get a negative acceleration and thus 'boomeranging' backwards.
			We want to set a minimum velocity of 0 to prevent this.

			NOTE:
			trDuration = acceleration,
		*/

		VectorCopy( tr->trDelta, dir );
		v0 = VectorNormalize( dir );
		phase = v0 + tr->trDuration * deltaTime;
		if ( phase < 0 ) {

			// We have to find the point in time at which the velocity
			// becomes zero. We solve 0 = v0 + a * t for t.

			deltaTime = -v0 / tr->trDuration;

			// Now we can use this time to get the missile's position
		}

			// the 0.5*a*t^2 part. 
			phase = (tr->trDuration / 2.0f) * (deltaTime * deltaTime);
			VectorMA (tr->trBase, phase, dir, result);

			// The u*t part.
			VectorMA (result, deltaTime, tr->trDelta, result);
		break;

	case TR_ARCH:
		if (!es) {
			Com_Error( ERR_DROP, "BG_EvaluateTrajectory: NULL entityState: %i", tr->trTime );
		} else {
			deltaTime = 1.0f - ( ( atTime - tr->trTime ) / (float) tr->trDuration );
			BG_LerpQuadraticSpline( tr->trBase, es->angles2, tr->trDelta, deltaTime, result );
		}
		break;

	default:
		Com_Error( ERR_DROP, "BG_EvaluateTrajectory: unknown trType: %i", tr->trTime );
		break;
	}
}

/*
================
BG_EvaluateTrajectoryDelta

For determining velocity at a given time
================
*/
void BG_EvaluateTrajectoryDelta( entityState_t *es, const trajectory_t *tr, int atTime, vec3_t result ) {
	float	deltaTime;
	float	phase;
	vec3_t	dir;

	switch( tr->trType ) {
	case TR_STATIONARY:
	case TR_INTERPOLATE:
		VectorClear( result );
		break;
	case TR_LINEAR:
	case TR_DRUNKEN:
		VectorCopy( tr->trDelta, result );
		break;
	case TR_SINE:
		deltaTime = ( atTime - tr->trTime ) / (float) tr->trDuration;
		phase = cos( deltaTime * M_PI * 2 );	// derivative of sin = cos
		phase *= 0.5;
		VectorScale( tr->trDelta, phase, result );
		break;
	case TR_LINEAR_STOP:
		if ( atTime > tr->trTime + tr->trDuration ) {
			VectorClear( result );
			return;
		}
		VectorCopy( tr->trDelta, result );
		break;
	case TR_GRAVITY:
		deltaTime = ( atTime - tr->trTime ) * 0.001;	// milliseconds to seconds
		VectorCopy( tr->trDelta, result );
		result[2] -= DEFAULT_GRAVITY * deltaTime;		// FIXME: local gravity...
		break;
	case TR_ACCEL:
		deltaTime = ( atTime - tr->trTime ) * 0.001;	// milliseconds to seconds

		// Turn magnitude of acceleration into a vector
		VectorCopy(tr->trDelta, dir);
		phase = VectorNormalize (dir);
		phase = phase + tr->trDuration * deltaTime;
		if ( phase < 0 ) { // prevent 'negative' velocity, clamp it at zero.
			VectorSet( dir, 0, 0, 0);
		} else {
			VectorScale (dir, tr->trDuration, dir);
		}

		// u + t * a = v
		VectorMA (tr->trDelta, deltaTime, dir, result);
		break;
	case TR_ARCH:
		if (!es) {
			Com_Error( ERR_DROP, "BG_EvaluateTrajectory: NULL entityState: %i", tr->trTime );
		} else {
			deltaTime = 1.0f - ( ( atTime - tr->trTime ) / (float) tr->trDuration );
			BG_LerpQuadraticSplineDelta( tr->trBase, es->angles2, tr->trDelta, deltaTime, result );
			VectorNormalize( result );

			// Reverse the speed calculation we did in user_missile.c under HOM_ARCH
			VectorScale( result, 1000.0f * Distance( tr->trBase, tr->trDelta ) / (float) tr->trDuration, result );
		}
		break;
	default:
		Com_Error( ERR_DROP, "BG_EvaluateTrajectoryDelta: unknown trType: %i", tr->trTime );
		break;
	}
}

char *eventnames[] = {
	"EV_NONE",
	"EV_FOOTSTEP",
	"EV_FOOTSTEP_METAL",
	"EV_FOOTSPLASH",
	"EV_FOOTWADE",
	"EV_SWIM",
	"EV_STEP_4",
	"EV_STEP_8",
	"EV_STEP_12",
	"EV_STEP_16",
	"EV_MISSILE_HIT",
	"EV_MISSILE_MISS",
	"EV_MISSILE_MISS_METAL",
	"EV_MISSILE_MISS_AIR",
	"EV_FALL_SHORT",
	"EV_FALL_MEDIUM",
	"EV_FALL_FAR",
	"EV_JUMP_PAD",			// boing sound at origin", jump sound on player
	"EV_HIGHJUMP",
	"EV_JUMP",
	"EV_WATER_TOUCH",	// foot touches
	"EV_WATER_LEAVE",	// foot leaves
	"EV_WATER_UNDER",	// head touches
	"EV_WATER_CLEAR",	// head leaves
	"EV_CHANGE_WEAPON",
	"EV_FIRE_WEAPON",
	"EV_DETONATE_WEAPON",
	"EV_ALTFIRE_WEAPON",
	"EV_TIERCHECK",
	"EV_TIERUP_FIRST",
	"EV_TIERUP",
	"EV_TIERDOWN",
	"EV_SYNCTIER",
	"EV_ALTERUP_START",
	"EV_ALTERDOWN_START",
	"EV_POWERINGUP_START",
	"EV_BOOST_START",
	"EV_BALLFLIP",
	"EV_MELEE_SPEED",
	"EV_MELEE_KNOCKBACK",
	"EV_MELEE_STUN",
	"EV_MELEE_CHECK",
	"EV_ZANZOKEN_END",
	"EV_ZANZOKEN_START",
	"EV_DRAIN",
	"EV_PLAYER_TELEPORT_IN",
	"EV_PLAYER_TELEPORT_OUT",
	"EV_GENERAL_SOUND",
	"EV_GLOBAL_SOUND",		// no attenuation
	"EV_PAIN",
	"EV_DEATH",
	"EV_DEATH1",
	"EV_DEATH2",
	"EV_DEATH3",
	"EV_UNCONCIOUS",
	"EV_OBITUARY",
	"EV_SCOREPLUM",			// score plum
	"EV_DEBUG_LINE",
	"EV_STOPLOOPINGSOUND",
	"EV_LOCKON_START",
	"EV_MELEE_CHECK",
	"EV_LOCKON_END",
	"EV_BEAM_FADE"
};

/*
===============
BG_AddPredictableEventToPlayerstate

Handles the sequence numbers
===============
*/

void	trap_Cvar_VariableStringBuffer( const char *var_name, char *buffer, int bufsize );

extern void BG_AddPredictableEventToPlayerstate( int newEvent, int eventParm, playerState_t *ps ) {

#ifdef _DEBUG
	{
		char buf[256];
		const char *eventName = newEvent==EV_DOWN_CHARGE_READY ? "EV_DOWN_CHARGE_READY"
			: newEvent==EV_DOWN_STRIKE ? "EV_DOWN_STRIKE"
			: newEvent>=0 && newEvent<sizeof(eventnames)/sizeof(eventnames[0])
				? eventnames[newEvent] : "EV_EXTENDED";
		trap_Cvar_VariableStringBuffer("showevents", buf, sizeof(buf));
		if ( atof(buf) != 0 ) {
#ifdef GAME
			Com_Printf(" game event svt %5d -> %5d: num = %20s parm %d\n", ps->pmove_framecount/*ps->commandTime*/, ps->eventSequence, eventName, eventParm);
#else
			Com_Printf("Cgame event svt %5d -> %5d: num = %20s parm %d\n", ps->pmove_framecount/*ps->commandTime*/, ps->eventSequence, eventName, eventParm);
#endif
		}
	}
#endif
	ps->events[ps->eventSequence & (MAX_PS_EVENTS-1)] = newEvent;
	ps->eventParms[ps->eventSequence & (MAX_PS_EVENTS-1)] = eventParm;
	ps->eventSequence++;
}

/*
========================
BG_TouchJumpPad
========================
*/
void BG_TouchJumpPad( playerState_t *ps, entityState_t *jumppad ) {
	vec3_t	angles;
	float p;
	int effectNum;

	// spectators don't use jump pads
	if ( ps->pm_type != PM_NORMAL ) {
		return;
	}

	// if we didn't hit this same jumppad the previous frame
	// then don't play the event sound again if we are in a fat trigger
	if ( ps->jumppad_ent != jumppad->number ) {

		vectoangles( jumppad->origin2, angles);
		p = fabs( AngleNormalize180( angles[PITCH] ) );
		if( p < 45 ) {
			effectNum = 0;
		} else {
			effectNum = 1;
		}
		BG_AddPredictableEventToPlayerstate( EV_JUMP_PAD, effectNum, ps );
	}
	// remember hitting this jumppad this frame
	ps->jumppad_ent = jumppad->number;
	ps->jumppad_frame = ps->pmove_framecount;
	// give the player the velocity from the jumppad
	VectorCopy( jumppad->origin2, ps->velocity );
}

/*
========================
BG_PlayerStateToEntityState

This is done after each set of usercmd_t on the server,
and after local prediction on the client
========================
*/
void BG_PlayerStateToEntityState( playerState_t *ps, entityState_t *s,qboolean snap ) {
	int	i;
	int time;
	time = ps->commandTime;
	if(ps->pm_type == PM_INTERMISSION || ps->pm_type == PM_SPECTATOR){s->eType = ET_INVISIBLE;}
	else{s->eType = ET_PLAYER;}
	s->number = ps->clientNum;
	s->pos.trType = TR_INTERPOLATE;
	VectorCopy( ps->origin, s->pos.trBase );
	if(snap){
		SnapVector(s->pos.trBase);
	}
	VectorCopy(ps->velocity,s->pos.trDelta);
	s->pos.trTime = time;
	s->pos.trDuration = 50;
	s->apos.trType = TR_INTERPOLATE;
	if(ps->weaponstate != WEAPON_GUIDING && ps->weaponstate != WEAPON_ALTGUIDING && !(ps->bitFlags & isDead) && !(ps->bitFlags & isUnconcious) && !(ps->bitFlags & isCrashed) && !(ps->bitFlags & usingAlter)){
		VectorCopy(ps->viewangles,s->apos.trBase);
		if(snap){SnapVector(s->apos.trBase);}
	}
	s->angles2[YAW] = ps->movementDir;
	s->legsAnim = ps->legsAnim;
	s->torsoAnim = ps->torsoAnim;
	/* Both the local model and remote snapshots use the same resolved pose. */
	if (ps->pm_type == PM_NORMAL && !ps->timers[tmKnockback] &&
	    !ps->timers[tmTransform] && ps->timers[tmParryPose] >= 0 &&
	    !(ps->bitFlags & (isDead | isUnconcious | isCrashed | isStruggling |
	      usingZanzoken | usingSoar | isTransforming | isGuiding)) &&
	    !(ps->eFlags & (EF_TRANSFORM_BRACE | EF_BLAST_GUARD)) &&
	    !BG_DownChargeActive(ps) && !BG_ZCounterRole(ps)) {
		int pose = 0;
		if ((ps->bitFlags & usingBlock) && ps->powerups[PW_GUARD_CONTACT] > 0)
			pose = ANIM_SPEED_MELEE_BLOCK;
		else if (ps->powerups[PW_MELEE_CONTACT] > 0 && !(ps->bitFlags & usingBlock)) {
			pose = ps->powerups[PW_MELEE_CONTACT] / ASC_MELEE_CONTACT_UNIT;
			if (pose != ANIM_SPEED_MELEE_HIT &&
			    (pose < ANIM_BREAKER_MELEE_HIT1 || pose > ANIM_BREAKER_MELEE_HIT6))
				pose = ANIM_SPEED_MELEE_HIT;
		}
		if (pose) {
			s->legsAnim = pose | (ps->legsAnim & ANIM_TOGGLEBIT);
			s->torsoAnim = pose | (ps->torsoAnim & ANIM_TOGGLEBIT);
		}
	}
	s->clientNum = ps->clientNum;
	s->eFlags = ps->eFlags;
    if((ps->powerLevel[plZanzokenDrift]>0 || ps->powerLevel[plAirDashDrift]>0)
        && !(ps->bitFlags & (usingZanzoken|atopGround|isDead|isUnconcious|isCrashed|isTransforming))
        && !ps->timers[tmKnockback] && !ps->timers[tmFreeze]
        && VectorLength(ps->velocity)>15)
        s->eFlags |= EF_ZANZOKEN_DRIFT;
	if (BG_TournamentIsKnockedOut(ps) && !(ps->bitFlags & isDead)
		&& ((ps->bitFlags & atopGround) || ps->powerLevel[plKiGrabOwner] > 0))
		s->eFlags |= EF_ASC_KO_EYES;
	if(ps->externalEvent){
		s->event = ps->externalEvent;
		s->eventParm = ps->externalEventParm;
	}
	else if(ps->entityEventSequence < ps->eventSequence){
		int	seq;
		if(ps->entityEventSequence < ps->eventSequence - MAX_PS_EVENTS){
			ps->entityEventSequence = ps->eventSequence - MAX_PS_EVENTS;
		}
		seq = ps->entityEventSequence & (MAX_PS_EVENTS-1);
		s->event = ps->events[seq] | ((ps->entityEventSequence & 3 ) << 8);
		s->eventParm = ps->eventParms[ seq ];
		ps->entityEventSequence++;
	}
	s->weapon = ps->weapon;
	s->weaponstate = ps->weaponstate;
	s->playerBitFlags = ps->bitFlags;
	s->attackPowerCurrent = ps->powerLevel[plHealth];
	s->attackPowerTotal = ps->powerLevel[plMaximum];
	s->charge1.chBase = ps->stats[stChargePercentPrimary];
	s->charge2.chBase = ps->stats[stChargePercentSecondary];
	s->groundEntityNum = ps->groundEntityNum;
	s->tier = ps->powerLevel[plTierCurrent];
	s->powerups = 0;
	for(i = 0;i < MAX_POWERUPS;i++){
		if ( ps->powerups[i] && (i!=PW_GUARD_CONTACT || ps->powerups[i]>0) ) {
			s->powerups |= 1 << i;
		}
	}
	s->loopSound = ps->loopSound;
	s->generic1 = ps->generic1;
}
