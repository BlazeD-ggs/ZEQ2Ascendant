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
// bg_pmove.c -- both games player movement code
// takes a playerstate and a usercmd as input and returns a modifed playerstate

#include "../../Shared/q_shared.h"
#include "bg_public.h"
#include "bg_local.h"
#include "bg_groundprofiles.h"
#include "bg_userweapons.h"
#include "g_tiers.h"
#ifndef CGAME
void ZEQ_AI_RoundsRecordDamageSource( int victimNum, int attackerNum );
void ZEQ_AI_PowerRecordLaunch(int victim,int attacker);
void ZEQ_AI_RecordMeleeLaunch(int victim,int attacker);
void G_RecordChargedLaunch(int attacker,int victim);
void G_RecordMeleePressure(int victim,int attacker);
float G_SparringDamage(int victim,int attacker,float damage);
qboolean G_InterruptPowerForMeleeHit(int victim);
void ZEQ_AI_RecordCrashDirection( int victimNum, int attackerNum, int direction );
#endif
pmove_t		*pm;
pml_t		pml;
static int pmRawAttackButtons;
static qboolean pmFreshPrimary;
static qboolean pmFreshSecondary;
// movement parameters
float	pm_stopspeed = 100.0f;
float	pm_swimScale = 0.80f;
float	pm_accelerate = 10.0f;
float	pm_airaccelerate = 15.0f;
float	pm_wateraccelerate = 4.0f;
float	pm_flyaccelerate = 15.0f;
float	pm_dashaccelerate = 15.0f;
float	pm_friction = 15.0f;
float	pm_waterfriction = 1.0f;
float	pm_flightfriction = 15.0f;
float	pm_spectatorfriction = 7.0f;
int		c_pmove = 0;
/*===============
DECLARATIONS
===============*/
int PM_CheckDirection(vec3_t direction,qboolean player);
void PM_StopBoost(void);
void PM_StopZanzoken(void);
void PM_StopDash(void);
void PM_StopJump(void);
void PM_StopSoar(void);
void PM_StopFlight(void);
void PM_StopMovement(void);
void PM_StopMelee(void);
void PM_StopDirections(void);
void PM_StopLockon(void);
void PM_EndDrift(void);
void PM_Crash(qboolean vertical);
void PM_ContinueLegsAnim(int anim);
void PM_ContinueTorsoAnim(int anim);
void PM_Accelerate(vec3_t wishdir,float wishspeed,float accel);
void PM_WeaponRelease(void);
void PM_CheckBlock(void);
void PM_CheckZanzoken(void);
float PM_CmdScale(usercmd_t *cmd);
/*===================
PM_StartTorsoAnim
===================*/
void PM_StartTorsoAnim(int anim){
	if (BG_DownChargeActive(pm->ps) && (pm->ps->torsoAnim & ~ANIM_TOGGLEBIT)==ANIM_POWER_MELEE_2_CHARGE) return;
	pm->ps->torsoAnim = ((pm->ps->torsoAnim & ANIM_TOGGLEBIT)^ ANIM_TOGGLEBIT) | anim;
}
void PM_StartLegsAnim(int anim){
	if (BG_DownChargeActive(pm->ps) && (pm->ps->legsAnim & ~ANIM_TOGGLEBIT)==ANIM_POWER_MELEE_2_CHARGE) return;
	if((pm->ps->bitFlags & isGuiding) && (pm->cmd.buttons & BUTTON_ANY) && !(VectorLength(pm->ps->velocity)== 0.0f)){return;}
	pm->ps->legsAnim = ((pm->ps->legsAnim & ANIM_TOGGLEBIT)^ ANIM_TOGGLEBIT ) | anim;
}

void PM_ContinueLegsAnim(int anim){
	if((pm->ps->bitFlags & isGuiding) && (pm->cmd.buttons & BUTTON_ANY) && !(VectorLength(pm->ps->velocity)== 0.0f)){return;}
	if((pm->ps->legsAnim & ~ANIM_TOGGLEBIT)== anim){
		return;
	}
	PM_StartLegsAnim(anim );
}

void PM_ContinueTorsoAnim(int anim){
	if((pm->ps->torsoAnim & ~ANIM_TOGGLEBIT)== anim){
		return;
	}
	PM_StartTorsoAnim(anim );
}
void PM_ForceTorsoAnim(int anim){
	pm->ps->torsoTimer = 0;
	PM_StartTorsoAnim(anim);
}
void PM_ForceLegsAnim(int anim){
	if((pm->ps->bitFlags & isGuiding) && (pm->cmd.buttons & BUTTON_ANY) && !(VectorLength(pm->ps->velocity)== 0.0f)){return;}
	pm->ps->legsTimer = 0;
	PM_StartLegsAnim(anim );
}
/*===================
FREEZE
===================*/
void PM_Freeze(void){
	if(pm->ps->bitFlags & usingZanzoken){
		pm->ps->timers[tmFreeze] = 0;
		return;
	}
	if(pm->ps->timers[tmFreeze] > 0){
		pm->ps->timers[tmFreeze] -= pml.msec;
		VectorClear(pm->ps->velocity);
		if(pm->ps->timers[tmFreeze]<0){pm->ps->timers[tmFreeze] = 0;}
	}
}
/*================
IMPEDE
================*/
void PM_Impede(void){
	if(pm->ps->timers[tmImpede] > 0){
		pm->ps->timers[tmImpede] -= pml.msec;
		if(pm->ps->timers[tmImpede] <= 0){pm->ps->timers[tmImpede] = 0;}
		if((pm->ps->bitFlags & usingJump) &&
			(pm->ps->weaponstate == WEAPON_CHARGING || pm->ps->weaponstate == WEAPON_ALTCHARGING)){
			PM_StopJump();
			pm->ps->bitFlags |= usingFlight;
		}
		VectorClear(pm->ps->velocity);
		PM_StopDirections();
		if(!(pm->ps->bitFlags & usingZanzoken)){
			PM_StopZanzoken();
		}
	}
}
/*================
RIDE
================*/
void PM_Ride(void){
	if(pm->ps->states & isRiding){
		if((pm->ps->bitFlags & usingJump) &&
			(pm->ps->weaponstate == WEAPON_CHARGING || pm->ps->weaponstate == WEAPON_ALTCHARGING)){
			PM_StopJump();
			pm->ps->bitFlags |= usingFlight;
		}
		VectorClear(pm->ps->velocity);
		//PM_StopDirections();
		PM_StopZanzoken();
		pm->cmd.forwardmove = -1;
	}
}
/*================
Burn
================*/
void PM_Burn(void){
	if(pm->ps->states & isBurning){
		if((pm->ps->bitFlags & usingJump) &&
			(pm->ps->weaponstate == WEAPON_CHARGING || pm->ps->weaponstate == WEAPON_ALTCHARGING)){
			PM_StopJump();
			pm->ps->bitFlags |= usingFlight;
		}
		VectorClear(pm->ps->velocity);
		PM_StopDirections();
		PM_StopZanzoken();
	}
}
/*===================
BLIND
===================*/
void PM_Blind(void){
	if(pm->ps->timers[tmBlind] > 0){
		pm->ps->timers[tmBlind] -= pml.msec;
		if(pm->ps->timers[tmBlind]<0){pm->ps->timers[tmBlind] = 0;}
	}
}
/*===================
CHECK LOOPING SOUND
===================*/
void PM_CheckLoopingSound(void){
	if(pm->ps->timers[tmKnockback] ||
		pm->ps->timers[tmMeleeCharge] != 0 ||
		pm->ps->timers[tmMeleeIdle]  ||
		pm->ps->bitFlags & usingMelee ||
		pm->ps->bitFlags & isUnconcious ||
		pm->ps->bitFlags & isCrashed ||
		pm->ps->bitFlags & isDead){
		PM_AddEvent(EV_STOPLOOPINGSOUND);
	}
}
/*===================
KNOCKBACK
===================*/
void PM_StopKnockback(void){
	pm->ps->timers[tmKnockback] = 0;
	pm->ps->knockBackDirection = 0;
}
void PM_StopDirections(void){
	pm->cmd.forwardmove = 0;
	pm->cmd.upmove = 0;
	pm->cmd.rightmove = 0;
}
static qboolean PM_WorldDownKnockback(void) {
 return pm->ps->knockBackDirection==ASC_KNOCKBACK_WORLD_DOWN||pm->ps->knockBackDirection==ASC_KNOCKBACK_FOLLOW_DOWN;
}
static qboolean PM_ForwardKnockback(void) {
	return pm->ps->knockBackDirection==ASC_KNOCKBACK_FOLLOW_FORWARD
		|| pm->ps->knockBackDirection==ASC_KNOCKBACK_CZ_FORWARD;
}
static void PM_RecoverTransformKnockback(void) {
	BG_UpdateCombatAttackLatches(pm->ps, pmRawAttackButtons, qtrue);
	pm->cmd.buttons &= ~BUTTON_ALT_ATTACK;
	PM_StopKnockback();
}
void PM_CheckKnockback(void){
	vec3_t pre_vel,post_vel,wishvel,wishdir,direction;
	qboolean vertical;
	float scale,wishspeed;
	int i,speed;
	vertical = qfalse;
	if(pm->ps->timers[tmFreeze]){return;}
	if(pm->ps->timers[tmKnockback] < 0){
		if (!(pm->ps->bitFlags & atopGround)
			&& (pm->ps->knockBackDirection==ASC_KNOCKBACK_WORLD_DOWN
				|| PM_ForwardKnockback())
			&& !(pm->cmd.buttons & BUTTON_ALT_ATTACK)) {
			pm->ps->timers[tmKnockback] += pml.msec;
			if (pm->ps->timers[tmKnockback] >= 0) {
				PM_StopKnockback();
				return;
			}
			PM_StopDirections();
			PM_ContinueLegsAnim(ANIM_KNOCKBACK);
			return;
		}
		if (pm->ps->knockBackDirection==ASC_KNOCKBACK_WORLD_DOWN
			&& (pm->cmd.buttons & BUTTON_ALT_ATTACK)) {
			PM_StopKnockback();
			return;
		}
		if ((PM_ForwardKnockback()
			|| pm->ps->knockBackDirection==ASC_KNOCKBACK_TRANSFORM)
			&& (pm->cmd.buttons & BUTTON_ALT_ATTACK)) {
			if (pm->ps->knockBackDirection==ASC_KNOCKBACK_TRANSFORM) PM_RecoverTransformKnockback();
			else PM_StopKnockback();
			return;
		}
		pm->ps->timers[tmKnockback] += pml.msec;
		PM_ContinueLegsAnim(ANIM_KNOCKBACK_RECOVER_2);
		if(pm->ps->timers[tmKnockback] >= 0){
			pm->ps->timers[tmKnockback] = 0;
		}
	}
	if (pm->ps->timers[tmKnockback]>0 &&
		(pm->ps->knockBackDirection==ASC_KNOCKBACK_TRANSFORM || PM_ForwardKnockback())) {
		PM_StopDirections();
		PM_ContinueLegsAnim(ANIM_KNOCKBACK);
		PM_ContinueTorsoAnim(ANIM_KNOCKBACK);
		if (pm->ps->knockBackDirection==ASC_KNOCKBACK_TRANSFORM) {
			int impulseLeft = pm->ps->timers[tmKnockback]
				- (ASC_TRANSFORM_KNOCKBACK_MS - ASC_TRANSFORM_IMPULSE_MS);
			if (impulseLeft > 0) {
				float frameTime = pml.frametime;
				pml.frametime = Com_Clamp(0, pml.msec, impulseLeft) * .001f;
				PM_StepSlideMove(qfalse);
				pml.frametime = frameTime;
			}
			if (impulseLeft <= pml.msec) VectorClear(pm->ps->velocity);
			pm->ps->timers[tmKnockback] -= pml.msec;
			if (pm->ps->timers[tmKnockback] <= 0) {
				pm->ps->timers[tmKnockback] = -500;
				if (pm->cmd.buttons & BUTTON_ALT_ATTACK) PM_RecoverTransformKnockback();
			}
			return;
		}
		pm->ps->timers[tmKnockback]-=pml.msec;
		PM_StepSlideMove(qfalse);
		if (pm->ps->knockBackDirection==ASC_KNOCKBACK_CZ_FORWARD) {
			int braking = ASC_CZ_HITSTUN_MS - ASC_CZ_IMPULSE_MS - pm->ps->timers[tmKnockback];
			float seconds = Com_Clamp(0, pml.msec, braking) * .001f;
			VectorScale(pm->ps->velocity, 1.0f / (1.0f + 2.8f * seconds), pm->ps->velocity);
			if (pm->ps->timers[tmKnockback]<=0) VectorClear(pm->ps->velocity);
		} else VectorScale(pm->ps->velocity,Com_Clamp(0,1,1-2.8f*pml.frametime),pm->ps->velocity);
		if (pm->ps->timers[tmKnockback]<=0) {
			if (pm->cmd.buttons & BUTTON_ALT_ATTACK) PM_StopKnockback();
			else pm->ps->timers[tmKnockback]=-ASC_AIR_RECOVERY_GRACE_MS;
		}
		return;
	}
	if(pm->ps->timers[tmKnockback] > 0){
		PM_ContinueLegsAnim(ANIM_KNOCKBACK);
		pm->ps->timers[tmKnockback] -= pml.msec;
		PM_StopDirections();
		VectorScale(pml.forward,-1,direction);
		if(pm->ps->timers[tmKnockback] > 0){
			PM_WeaponRelease();
			if(pm->ps->knockBackDirection == 1){
				VectorSet(direction,0,0,1);
				vertical = qtrue;
				pm->cmd.upmove = 127;
			}
			else if(pm->ps->knockBackDirection == 2){
				VectorScale(pml.up,-1.0,direction);
				vertical = qtrue;
				pm->cmd.upmove = -127;
			}
			else if(pm->ps->knockBackDirection == 3){
				VectorScale(pml.right,-1.0,direction);
				pm->cmd.rightmove = -127;
			}
			else if(pm->ps->knockBackDirection == 4){
				VectorCopy(pml.right,direction);
				pm->cmd.rightmove = 127;
			}
			else if(pm->ps->knockBackDirection == 5){
				VectorScale(pml.forward,-1.0,direction);
				pm->cmd.forwardmove = -127;
			}
			else if(pm->ps->knockBackDirection == 6){
				VectorCopy(pml.forward,direction);
				pm->cmd.forwardmove = 127;
			}
			else if(PM_WorldDownKnockback()){
				VectorSet(direction,0,0,-1);
				vertical = qtrue;
				pm->cmd.upmove = -127;
			}
		}
		else{
			pm->ps->timers[tmKnockback] = PM_WorldDownKnockback() && !pml.onGround
				? -ASC_AIR_RECOVERY_GRACE_MS : 0;
			if (pm->ps->timers[tmKnockback] && (pm->cmd.buttons & BUTTON_ALT_ATTACK))
				PM_StopKnockback();
			if (PM_WorldDownKnockback()) VectorClear(pm->ps->velocity);
			return;
		}
		scale = PM_CmdScale(&pm->cmd);
		for(i=0;i<3;i++){
			wishvel[i] = scale * pml.forward[i] * pm->cmd.forwardmove + scale * pml.right[i] * pm->cmd.rightmove + scale * pml.up[i] * pm->cmd.upmove;
		}
		VectorCopy(wishvel,wishdir);
		if ( PM_WorldDownKnockback() || pm->ps->knockBackDirection==1 )
			VectorScale( direction, scale * 127, wishdir );
		wishspeed = VectorNormalize(wishdir);
		PM_Accelerate(wishdir,wishspeed,50);
		if ( PM_WorldDownKnockback() )
			VectorCopy( direction, pm->ps->velocity );
		VectorNormalize(pm->ps->velocity);
		VectorCopy(pm->ps->velocity,pre_vel);
		speed = pm->ps->powerups[PW_KNOCKBACK_SPEED];
		if(pm->ps->knockBackDirection!=ASC_KNOCKBACK_FOLLOW_DOWN && (!PM_WorldDownKnockback() || pm->ps->timers[tmKnockback]<950) && (pm->cmd.buttons & BUTTON_ALT_ATTACK) && (pm->ps->timers[tmKnockback] < 4000)){
			pm->ps->powerLevel[plUseFatigue] += ((float)pm->ps->timers[tmKnockback] / 5000.0) * (0.2 * pm->ps->powerLevel[plFatigue]);
			pm->ps->timers[tmKnockback] = -500;
			speed = 0;
		}
		else if(pm->ps->knockBackDirection!=ASC_KNOCKBACK_FOLLOW_DOWN && (!PM_WorldDownKnockback() || pm->ps->timers[tmKnockback]<950) && (pm->cmd.buttons & BUTTON_ATTACK)){
			pm->ps->timers[tmKnockback] -= pml.msec;
			//PM_ContinueLegsAnim(ANIM_KNOCKBACK_RECOVER_1);
			speed /= 2;
		}
		VectorScale(pm->ps->velocity,speed,pm->ps->velocity);
		PM_StepSlideMove(qfalse);
		VectorNormalize2(pm->ps->velocity,post_vel);
		if(PM_CheckDirection(direction,qfalse)){PM_Crash(vertical);}
	}
}
void PM_Crash(qboolean vertical){
 int groundImpact=0,impactSpeed;
 /* Optional cosmetic payload on the existing event; zero keeps old crashes.
  * Save launch speed before StopKnockback and collision clear the velocity. */
 if(pm->ps->timers[tmKnockback]>0
  && (PM_WorldDownKnockback()
   || (vertical && pm->ps->velocity[2]<-200))) {
  impactSpeed=(int)(-pm->ps->velocity[2]>pm->ps->powerups[PW_KNOCKBACK_SPEED]?-pm->ps->velocity[2]:pm->ps->powerups[PW_KNOCKBACK_SPEED]);
  if(impactSpeed>=400)groundImpact=1+(int)Com_Clamp(0,254,impactSpeed/16);
 }

#ifndef CGAME
    /* StopKnockback clears the direction: retain server-only impact history
     * before that cleanup, without changing prediction or player state. */
    ZEQ_AI_RecordCrashDirection( pm->ps->clientNum,
        pm->ps->persistant[PERS_ATTACKER],
        PM_WorldDownKnockback() ? 2 : pm->ps->knockBackDirection );
#endif
	pm->ps->powerLevel[plDamageGeneric] = pm->ps->bitFlags & usingSoar ? VectorLength(pm->ps->velocity) * 0.03 : VectorLength(pm->ps->velocity) * 0.3;
	{
 int crashTime=2500;
 if(pm->ps->knockBackDirection==ASC_KNOCKBACK_FOLLOW_DOWN && pm->ps->timers[tmKnockback]>crashTime)crashTime=pm->ps->timers[tmKnockback];
 pm->ps->timers[tmCrash]=vertical?-crashTime:crashTime;
 }
	pm->ps->bitFlags |= isCrashed;
	BG_AddPredictableEventToPlayerstate(EV_CRASH,groundImpact,pm->ps);
	PM_StopSoar();
	PM_StopKnockback();
}
/*===================
TALK
===================*/
void PM_CheckTalk(void){
	if(pm->cmd.buttons & BUTTON_TALK){pm->ps->eFlags |= EF_TALK;}
	else{pm->ps->eFlags &= ~EF_TALK;}
	if(pm->cmd.buttons & BUTTON_TALK){
		pm->cmd.buttons = BUTTON_TALK;
	}
}
/*===============
ZANZOKEN
===============*/
void PM_StopZanzoken(void){
	if(pm->ps->bitFlags & usingZanzoken){
		vec3_t forward, level;
        /* Arrival retains a small collision-aware impulse, never teleport speed.
         * Hits, landings and interrupted states cannot manufacture a new dash. */
        if(pm->ps->powerLevel[plZanzokenDrift] > 0
            && !pml.onGround && !(pm->ps->bitFlags & (atopGround|isDead|isUnconcious|isCrashed|isTransforming))
            && pm->ps->timers[tmKnockback] == 0 && pm->ps->timers[tmFreeze] == 0
            && pm->ps->powerLevel[plFatigue] > 1){
            float arrivalSpeed=VectorNormalize2(pm->ps->velocity,forward);
            VectorScale(forward,arrivalSpeed < ASC_ZANZOKEN_DRIFT_SPEED ? arrivalSpeed : ASC_ZANZOKEN_DRIFT_SPEED,pm->ps->velocity);
        }else pm->ps->powerLevel[plZanzokenDrift]=0;
		AngleVectors(pm->ps->viewangles,forward,NULL,NULL);
		forward[2]=0;
		if (VectorNormalize(forward)>.001f) {
			vectoangles(forward,level);
			pm->ps->viewangles[YAW]=level[YAW];
		}
		pm->ps->viewangles[PITCH]=pm->ps->viewangles[ROLL]=0;
		pm->ps->delta_angles[PITCH]=-pm->cmd.angles[PITCH];
		pm->ps->delta_angles[YAW]=ANGLE2SHORT(pm->ps->viewangles[YAW])-pm->cmd.angles[YAW];
		pm->ps->delta_angles[ROLL]=-pm->cmd.angles[ROLL];
		pm->ps->bitFlags &= ~usingZanzoken;
		PM_AddEvent(EV_ZANZOKEN_END);
		/* A held power charge is paused during the teleport, not discarded.
		 * Restore its preparation pose as the fighter reappears. */
		if ( pm->ps->weapon > WP_NONE
			&& pm->ps->weaponstate == WEAPON_CHARGING ) {
			PM_StartTorsoAnim(ANIM_KI_ATTACK1_PREPARE
				+ (pm->ps->weapon - 1) * 2);
		} else if ( pm->ps->weapon > WP_NONE
			&& pm->ps->weaponstate == WEAPON_ALTCHARGING ) {
			PM_StartTorsoAnim(ANIM_KI_ATTACK1_ALT_PREPARE
				+ (pm->ps->weapon - 1) * 2);
		}
	}
	pm->ps->timers[tmZanzoken] = 0;
}

static void PM_UpdateMobilityCharge( int stat, int timer, int rechargeMs ) {
	int maximum = stat == stSoarCharges ? ASC_SPECIAL_MAX_CHARGES : ASC_MOBILITY_MAX_CHARGES;
	if ( pm->ps->stats[stat] < 0 ) pm->ps->stats[stat] = 0;
	if ( pm->ps->stats[stat] > maximum ) {
		pm->ps->stats[stat] = maximum;
	}
	if ( pm->ps->stats[stat] >= maximum ) {
		pm->ps->timers[timer] = 0;
		return;
	}
	if ( pm->ps->timers[timer] <= 0 ) {
		pm->ps->timers[timer] = rechargeMs;
	}
	pm->ps->timers[timer] -= pml.msec;
	if ( pm->ps->timers[timer] <= 0 ) {
		pm->ps->stats[stat]++;
		pm->ps->timers[timer] = pm->ps->stats[stat] < maximum
			? rechargeMs : 0;
	}
}

static void PM_UpdateMobilityCharges( void ) {
	PM_UpdateMobilityCharge( stZanzokenCharges, tmZanzokenRecharge,
		ASC_ZANZOKEN_RECHARGE_MS );
	PM_UpdateMobilityCharge( stSoarCharges, tmSoarRecharge,
		ASC_SPECIAL_RECHARGE_MS );
}

void PM_CheckZanzoken(void){
	vec3_t pre_vel,post_vel,minSize,maxSize,forward,up,end,initialDirection;
	vec3_t currentDirection,desiredDirection,predictedTarget,steeredDirection;
	int speed,cost;
	float steeringFactor,targetDistance;
	qboolean directionalStart;
	qboolean directionalNow;
	qboolean defensiveStart;
	trace_t trace;
	if (pm->ps->timers[tmKnockback] != 0) {
		PM_StopZanzoken();
		return;
	}
	defensiveStart = pm->ps->timers[tmImpede] > 0
		|| ( pm->ps->bitFlags & usingMelee );
	if(pm->ps->powerLevel[plFatigue] <= 1){
		PM_StopZanzoken();
		return;
	}
	if(!(pm->ps->states & canZanzoken)){return;}
	/* A prepared Space-flight may transition into a deliberate Zanzoken. The
	 * pursuit controller limits its use during a capture; preparation itself
	 * still blocks it so the two start-up states cannot overlap. */
	if(pm->ps->bitFlags & isPreparing){return;}
	/* A deliberate teleport press may break out of a melee exchange. Both
	 * players leave the paired melee state before the usual Zanzoken cost,
	 * cooldown, trace and invulnerability rules are applied below. */
	directionalStart = (pm->cmd.forwardmove || pm->cmd.rightmove || pm->cmd.upmove
		|| (pm->ps->bitFlags & usingJump)) ? qtrue : qfalse;
	if(pm->ps->bitFlags & usingMelee){
		if(!(pm->cmd.buttons & BUTTON_TELEPORT) || pm->ps->timers[tmZanzoken] != -1
			){return;}
		PM_StopMelee();
	}
	if(!(pm->cmd.buttons & BUTTON_TELEPORT)){
		pm->ps->timers[tmZanzoken] = -1;
	}
	if((pm->ps->bitFlags & usingZanzoken) && (pm->ps->timers[tmZanzoken] <= 0)){
		minSize[0] = minSize[1] = minSize[2] = -1;
		maxSize[0] = maxSize[1] = maxSize[2] = 1;
		VectorCopy(pm->ps->velocity,forward);
		if(VectorNormalize(forward) == 0){
			AngleVectors(pm->ps->viewangles,forward,NULL,NULL);
		}
		VectorMA(pm->ps->origin,10,forward,end);
		pm->trace(&trace,pm->ps->origin,minSize,maxSize,end,pm->ps->clientNum,CONTENTS_BODY);
		if(trace.fraction == 1.0){
			PM_StopZanzoken();
		}
	}
	if(pm->ps->timers[tmZanzoken] > 0){
		speed = (pm->ps->powerLevel[plCurrent] / 13.1) + pm->ps->stats[stZanzokenSpeed];
		pm->ps->timers[tmZanzoken] -= pml.msec;
		if(pm->ps->timers[tmZanzoken] < 0){
			pm->ps->timers[tmZanzoken] = 0;
		}
		directionalNow = (pm->cmd.forwardmove || pm->cmd.rightmove
			|| pm->cmd.upmove) ? qtrue : qfalse;
		VectorCopy(pm->ps->velocity,currentDirection);
		VectorNormalize(currentDirection);
		VectorCopy(currentDirection,pre_vel);
		/* Only W+Z is guided. Without a lock it follows the live camera exactly;
		 * with a lock it uses bounded homing and a short movement prediction.
		 * A/D, S and R/C retain their independent directional teleports. */
		if(!directionalNow){
			/* Z alone is the classic motionless disappearance. Movement begins
			 * only while a direction is actually held. */
			if(!pm->ps->powerLevel[plZanzokenDrift])VectorClear(pm->ps->velocity);
			return;
		}
		if(pm->cmd.forwardmove > 0 && pm->ps->lockedTarget > 0
			&& pm->ps->timers[tmLockSightLoss] <= 0
			&& pm->ps->lockedPosition){
			/* A launched rival's predicted point can remain far ahead even
			 * at real melee contact. Release the teleport here so W may chain
			 * the existing descending hit instead of flying past the body. */
			if(pm->ps->lockedPlayer
				&& pm->ps->lockedPlayer->timers[tmKnockback] > 0
				&& DistanceSquared(pm->ps->origin,*(pm->ps->lockedPosition)) <= 72.0f*72.0f){
				PM_StopZanzoken();
				return;
			}
			VectorCopy(*(pm->ps->lockedPosition),predictedTarget);
			if(pm->ps->lockedPlayer){
				VectorMA(predictedTarget,0.10f,pm->ps->lockedPlayer->velocity,predictedTarget);
			}
			VectorSubtract(predictedTarget,pm->ps->origin,desiredDirection);
			targetDistance = VectorNormalize(desiredDirection);
			if(targetDistance <= 72.0f){
				PM_StopZanzoken();
				return;
			}
			steeringFactor = pml.msec * 0.006f;
			if(steeringFactor > 0.22f){steeringFactor = 0.22f;}
			VectorScale(currentDirection,1.0f - steeringFactor,steeredDirection);
			VectorMA(steeredDirection,steeringFactor,desiredDirection,steeredDirection);
			if(VectorNormalize(steeredDirection) != 0){
				VectorCopy(steeredDirection,currentDirection);
			}
		}
		else if(pm->cmd.forwardmove > 0){
			VectorCopy(pml.forward,currentDirection);
		}
		else if(pm->cmd.forwardmove < 0){
			VectorScale(pml.forward,-1.0f,currentDirection);
		}
		else if(pm->cmd.rightmove > 0){
			VectorCopy(pml.right,currentDirection);
		}
		else if(pm->cmd.rightmove < 0){
			VectorScale(pml.right,-1.0f,currentDirection);
		}
		else if(pm->cmd.upmove > 0){
			VectorSet(currentDirection,0,0,1);
		}
		else if(pm->cmd.upmove < 0){
			VectorSet(currentDirection,0,0,-1);
		}
		if(pm->ps->lockedTarget > 0){speed *= 1.5;}
		VectorScale(currentDirection,speed,pm->ps->velocity);
		/* Outside powered flight, an upward Zanzoken is a short evasive
		 * burst, not a way to sustain flight by repeatedly resetting vertical
		 * velocity. Preserve its direction but cap its upward impulse. */
		if ( !( pm->ps->bitFlags & ( usingFlight | usingSoar ) )
			&& pm->ps->velocity[2] > 320.0f ) {
			pm->ps->velocity[2] = 320.0f;
		}
		VectorNormalize2(pm->ps->velocity,post_vel);
	}
	if((pm->cmd.buttons & BUTTON_TELEPORT) && !(pm->ps->bitFlags & usingZanzoken) && (pm->ps->timers[tmZanzoken] == -1)){
		if ( pm->ps->stats[stZanzokenCharges] <= 0 ) return;
		/* W+Z starts toward the target or live camera. Every other key keeps the
		 * classic lateral/backward/vertical behavior. */
		if(pm->cmd.forwardmove > 0 && pm->ps->lockedTarget > 0
			&& pm->ps->timers[tmLockSightLoss] <= 0
			&& pm->ps->lockedPosition){
			VectorCopy(*(pm->ps->lockedPosition),predictedTarget);
			if(pm->ps->lockedPlayer){
				VectorMA(predictedTarget,0.10f,pm->ps->lockedPlayer->velocity,predictedTarget);
			}
			VectorSubtract(predictedTarget,pm->ps->origin,initialDirection);
		}
		else if(pm->cmd.forwardmove > 0){
			VectorCopy(pml.forward,initialDirection);
		}
		else if(pm->cmd.forwardmove < 0){
			VectorScale(pml.forward,-1.0f,initialDirection);
		}
		else if(pm->cmd.rightmove > 0){
			VectorCopy(pml.right,initialDirection);
		}
		else if(pm->cmd.rightmove < 0){
			VectorScale(pml.right,-1.0f,initialDirection);
		}
		else if(pm->cmd.upmove > 0){
			VectorSet(initialDirection,0,0,1);
		}
		else if(pm->cmd.upmove < 0){
			VectorSet(initialDirection,0,0,-1);
		}
		else if(pm->ps->bitFlags & usingJump){
			VectorCopy(pm->ps->velocity,initialDirection);
		}
		if(!directionalStart){
			VectorClear(initialDirection);
		}
		else if(VectorNormalize(initialDirection) == 0){
			/* At the exact apex of a jump velocity can be zero for one frame. Keep
			 * the expected vertical Zanzoken instead of starting a motionless one. */
			VectorSet(initialDirection,0,0,1);
		}
		/* One upward burst per jump/airborne period. This still allows a
		 * normal vertical Zanzoken while jumping, but prevents chaining the
		 * technique into repeated pseudo-flight before touching the ground. */
		if ( !( pm->ps->bitFlags & ( usingFlight | usingSoar ) )
			&& initialDirection[2] > 0.25f ) {
			/* Do not turn a fall, knockback launch, or hit reaction into an
			 * upward escape boost. Horizontal/forward defensive Zanzoken remains
			 * available while falling or being launched. */
			if ( pm->ps->timers[tmFall] > 0
				|| pm->ps->timers[tmKnockback] > 0 ) {
				return;
			}
			if ( pm->ps->pm_flags & PMF_ZANZOKEN_UP_USED ) {
				return;
			}
			pm->ps->pm_flags |= PMF_ZANZOKEN_UP_USED;
		}
		PM_StopDash();
		pm->ps->stats[stZanzokenCharges]--;
		/* A charge already in progress survives Zanzoken. Its attack button is
		 * not consumed, so holding it resumes charging on arrival and releasing
		 * it during the teleport resolves normally when weapon processing resumes.
		 * Other held attack presses stay latched to prevent accidental shots. */
		if ( pm->ps->weaponstate != WEAPON_CHARGING
			&& pm->ps->weaponstate != WEAPON_ALTCHARGING ) {
			BG_UpdateCombatAttackLatches(pm->ps,pmRawAttackButtons,qtrue);
		}
		/* Teleport clears residual firing/melee poses, but keeps active charge
		 * timers, percentages and selected-power state; guided projectiles remain. */
		if ( pm->ps->weaponstate != WEAPON_CHARGING
			&& pm->ps->weaponstate != WEAPON_ALTCHARGING
			&& pm->ps->weaponstate != WEAPON_GUIDING
			&& pm->ps->weaponstate != WEAPON_ALTGUIDING
			&& !(pm->ps->bitFlags & isGuiding) ) {
			PM_WeaponRelease();
			pm->ps->bitFlags &= ~usingWeapon;
		}
		pm->ps->torsoTimer=0;
		pm->ps->legsTimer=0;
		PM_StartLegsAnim(ANIM_FLY_IDLE);
		PM_StartTorsoAnim(ANIM_FLY_IDLE);
		if ( pm->ps->timers[tmZanzokenRecharge] <= 0 ) {
			pm->ps->timers[tmZanzokenRecharge] = ASC_ZANZOKEN_RECHARGE_MS;
		}
		pm->ps->powerLevel[plZanzokenDrift] =
            (!pm->cmd.forwardmove && (pm->cmd.rightmove || pm->cmd.upmove)) ? ASC_ZANZOKEN_DRIFT_MS : 0;
        pm->ps->bitFlags |= usingZanzoken;
		pm->ps->timers[tmZanzoken] = (pm->ps->powerLevel[plFatigue] / 93.62) + pm->ps->stats[stZanzokenDistance];
		speed = (pm->ps->powerLevel[plCurrent] / 13.1) + pm->ps->stats[stZanzokenSpeed];
		if(pm->ps->lockedTarget > 0){speed *= 1.5;}
		VectorScale(initialDirection,speed,pm->ps->velocity);
		if ( !( pm->ps->bitFlags & ( usingFlight | usingSoar ) )
			&& pm->ps->velocity[2] > 320.0f ) {
			pm->ps->velocity[2] = 320.0f;
		}
		cost = (pm->ps->powerLevel[plMaximum] * 0.12) * pm->ps->baseStats[stZanzokenCost];
		if(pm->ps->lockedTarget > 0){cost *= 0.8;}
		if(pm->ps->bitFlags & usingJump){cost *= 0.4;}
		pm->ps->powerLevel[plUseFatigue] += cost;
		BG_AddPredictableEventToPlayerstate( EV_ZANZOKEN_START,
			defensiveStart ? 1 : 0, pm->ps );
	}	
}
/*===============
POWER LEVEL
===============*/
void PM_UsePowerLevel(){
	int newValue,amount,stat,useType,limit;
	useType = 0;
	limit = pm->ps->powerLevel[plLimit];
	while(useType < 4){
		stat = useType == 1 ? pm->ps->powerLevel[plFatigue] : pm->ps->powerLevel[plCurrent];
		stat = useType == 2 ? pm->ps->powerLevel[plHealth] : stat;
		stat = useType == 3 ? pm->ps->powerLevel[plMaximum] : stat;
		amount = useType == 1 ? pm->ps->powerLevel[plUseFatigue] : pm->ps->powerLevel[plUseCurrent];
		amount = useType == 2 ? pm->ps->powerLevel[plUseHealth] : amount;
		amount = useType == 3 ? pm->ps->powerLevel[plUseMaximum] : amount;
		newValue = (stat - amount) > limit ? limit : stat - amount;
		if(newValue <= 0 && useType == 0 && pm->ps->powerLevel[plFatigue] > 0){
			/* Current-Ki overdraft still costs fatigue, but at the same
			 * engine-wide reduced rate as other fatigue expenditure. */
			pm->ps->powerLevel[plFatigue] -= (int)(amount * 0.75f);
			pm->ps->powerLevel[plCurrent] = 1;
			pm->ps->powerLevel[plUseCurrent] = 0;
			return;
		}
		newValue = newValue < -limit ? -limit : newValue;
		if(useType == 1){
			/* Global engine tuning: techniques/movement spend 25% less fatigue,
			 * independent of character tier files or hand-edited values. */
			amount = (int)(amount * 0.75f);
			newValue = (stat - amount) > limit ? limit : stat - amount;
			pm->ps->powerLevel[plFatigue] = newValue;
			if(pm->ps->powerLevel[plFatigue] < 0){
				amount = (pm->ps->powerLevel[plFatigue]*-1)*0.75;
				if(pm->ps->powerLevel[plHealth] - amount <= 0){
					amount = pm->ps->powerLevel[plHealth] - 1;
				}
				pm->ps->powerLevel[plUseHealth] += amount;
				pm->ps->powerLevel[plFatigue] = 0;
			}
			pm->ps->powerLevel[plUseFatigue] = 0;
		}
		else if(useType == 2){
			pm->ps->powerLevel[plHealth] = newValue;
			pm->ps->powerLevel[plUseHealth] = 0;
		}
		else if(useType == 3){
			pm->ps->powerLevel[plMaximum] = newValue;
			pm->ps->powerLevel[plUseMaximum] = 0;
		}
		else{
			pm->ps->powerLevel[plCurrent] = newValue;
			pm->ps->powerLevel[plUseCurrent] = 0;
		}
		useType += 1;
	}
}
void PM_BurnPowerLevel(){
	float percent;
	int defense;
	int burn,initial;
	int newValue;
	int burnType;
	int limit;
	limit = pm->ps->powerLevel[plLimit];
	burnType = 0;
	if(pm->ps->eFlags & EF_TRANSFORM_WAVE){
		pm->ps->powerLevel[plDamageFromMelee]=pm->ps->powerLevel[plDamageFromEnergy]=pm->ps->powerLevel[plDamageGeneric]=0;
		pm->ps->powerLevel[plUltimateDamageFloor]=0;
		return;
	}
	if(pm->ps->powerLevel[plDamageFromMelee] || pm->ps->powerLevel[plDamageFromEnergy] || pm->ps->powerLevel[plDamageGeneric] || pm->ps->states & causedDamage){
		pm->ps->bitFlags |= isUnsafe;
		pm->ps->states &= ~causedDamage;
		pm->ps->timers[tmSafe] = 0;
	}
	else if(pm->ps->timers[tmSafe] > 10000){
		pm->ps->bitFlags &= ~isUnsafe;
	}
	pm->ps->timers[tmSafe] += pml.msec;
	while(burnType < 3){
		burn = burnType == 1 ? pm->ps->powerLevel[plDamageFromMelee] : pm->ps->powerLevel[plDamageFromEnergy];
		burn = burnType == 2 ? pm->ps->powerLevel[plDamageGeneric] : burn;
		if(!burn){
			burnType += 1;
			continue;
		}
		defense = burnType == 1 ? pm->ps->stats[stMeleeDefense] : pm->ps->stats[stEnergyDefense];
		defense = pm->ps->bitFlags & usingBlock ? defense * 2.0 : defense;
		defense = pm->ps->bitFlags & usingBallFlip ? defense * 1.5 : defense;
		defense = pm->ps->bitFlags & atopGround ? defense * 1.1 : defense;
		defense = (pm->cmd.buttons & BUTTON_WALKING) && pm->ps->bitFlags & atopGround ? defense * 1.5 : defense;
		initial = burn;
		percent = 1.0 - ((float)pm->ps->powerLevel[plCurrent] / (float)pm->ps->powerLevel[plMaximum]);
		burn -= (int)(((float)pm->ps->powerLevel[plFatigue] * 0.01) * defense);
		/* Scale net combat damage, leaving terrain/crash damage unchanged.
		 * Defense is applied first so its effectiveness is not amplified. */
		if ( burn > 0 && burnType < 2 ) {
			/* Halve all energy-power damage again at the shared motor path,
			 * independent of tiers; melee keeps its separate balance path. */
			float scale = burnType == 0 ? ASC_ENERGY_DAMAGE_SCALE : 0.63f;
			burn = (int)( burn * scale );
			initial = (int)( initial * scale );
		}
        if (burnType==0 && pm->ps->powerLevel[plUltimateDamageFloor]>0) {
            if (burn<pm->ps->powerLevel[plUltimateDamageFloor])
                burn=pm->ps->powerLevel[plUltimateDamageFloor];
            pm->ps->powerLevel[plUltimateDamageFloor]=0;
        }
		if(burnType != 2){
			pm->ps->powerLevel[plHealthPool] += burn * 0.5;
			pm->ps->powerLevel[plMaximumPool] += burn * 0.7;
		}
		if(pm->ps->powerLevel[plHealthPool] > limit){pm->ps->powerLevel[plHealthPool] = limit;}
		if(pm->ps->powerLevel[plMaximumPool] > limit){pm->ps->powerLevel[plMaximumPool] = limit;}
		newValue = pm->ps->powerLevel[plHealth] - burn;
		if(burn > 0){
			pm->tookDamage=qtrue;
			if (burnType<2 && pm->ps->stats[stSoarRecovery]>0)
				pm->ps->stats[stSoarRecoveryBoost]=ASC_SOAR_HIT_RECOVERY_MS;
			newValue = newValue > limit ? limit : newValue;
			pm->ps->powerLevel[plHealth] = newValue < 0 ? 0 : newValue;
			if(burnType != 2){
				newValue = pm->ps->powerLevel[plMaximum] + ((initial*0.7) * percent);
			}
			newValue = newValue < 0 ? 0 : newValue;
			if(burnType != 2){pm->ps->powerLevel[plMaximum] = newValue > limit ? limit : newValue;}
		}
		if(burnType == 0){pm->ps->powerLevel[plDamageFromEnergy] = 0;}
		else if(burnType == 1){pm->ps->powerLevel[plDamageFromMelee] = 0;}
		else if(burnType == 2){pm->ps->powerLevel[plDamageGeneric] = 0;}
		burnType += 1;
	}
}
void PM_CheckCrash(void){
	if(pm->ps->timers[tmCrash] > 0){
		pm->ps->timers[tmCrash] -= pml.msec;
		PM_ContinueTorsoAnim(ANIM_KNOCKBACK_HIT_WALL);
		PM_ContinueLegsAnim(ANIM_KNOCKBACK_HIT_WALL);
		if(pm->ps->timers[tmCrash] <= 0){
			pm->ps->powerups[PW_STATE] = -1;
			pm->ps->timers[tmCrash] = 0;
		}
	}
	else if(pm->ps->timers[tmCrash] < 0){
		pm->ps->timers[tmCrash] += pml.msec;
		PM_ContinueTorsoAnim(ANIM_DEATH_AIR_LAND);
		PM_ContinueLegsAnim(ANIM_DEATH_AIR_LAND);
		if(pm->ps->timers[tmCrash] >= 0){
			pm->ps->powerups[PW_STATE] = -1;
			pm->ps->timers[tmCrash] = 0;
		}
	}
}
void PM_CheckStatus(void){
	if(pm->ps->persistant[PERS_TEAM] == TEAM_SPECTATOR){return;}
	if(pm->ps->powerLevel[plHealth] <= 0){
		if ( pm->ps->persistant[PERS_ASC_TOURNAMENT]
			&& !( pm->ps->bitFlags & isDead ) ) {
			if ( !BG_TournamentIsKnockedOut( pm->ps ) ) {
				BG_TournamentBeginKnockout( pm->ps );
				PM_StopMovement();
				PM_StopFlight();
				PM_WeaponRelease();
				PM_AddEvent( EV_UNCONCIOUS );
			} else if ( pm->ps->bitFlags & atopGround ) {
				if ( !( pm->ps->bitFlags & nearGround ) ) {
					PM_ContinueTorsoAnim( ANIM_DEATH_AIR_LAND );
					PM_ContinueLegsAnim( ANIM_DEATH_AIR_LAND );
				} else {
					PM_ContinueTorsoAnim( ANIM_DEATH_GROUND );
					PM_ContinueLegsAnim( ANIM_DEATH_GROUND );
				}
			} else {
				PM_ContinueTorsoAnim( ANIM_DEATH_AIR );
				PM_ContinueLegsAnim( ANIM_DEATH_AIR );
			}
			return;
		}
		if(pm->ps->powerups[PW_STATE] != -2){
			pm->ps->bitFlags |= isDead;
			pm->ps->bitFlags &= ~isStruggling;
			pm->ps->powerups[PW_STATE] = -2;
			pm->ps->timers[tmFreeze] = 0;
			PM_StopMovement();
			PM_StopFlight();
			PM_WeaponRelease();
			PM_AddEvent(EV_DEATH);
		}
		else{
			if(pm->ps->bitFlags & atopGround){
				if(!(pm->ps->bitFlags & nearGround)){
					PM_ContinueTorsoAnim(ANIM_DEATH_AIR_LAND);
					PM_ContinueLegsAnim(ANIM_DEATH_AIR_LAND);
				}
				else{
					PM_ContinueTorsoAnim(ANIM_DEATH_GROUND);
					PM_ContinueLegsAnim(ANIM_DEATH_GROUND);
				}
			}
			else{
				PM_ContinueTorsoAnim(ANIM_DEATH_AIR);
				PM_ContinueLegsAnim(ANIM_DEATH_AIR);
			}
		}
	}
	/*else if(pm->ps->powerLevel[plFatigue] <= 0){
		if(pm->ps->powerups[PW_STATE] != -1){
			pm->ps->bitFlags |= isUnconcious;
			pm->ps->bitFlags &= ~isStruggling;
			pm->ps->powerups[PW_STATE] = -1;
			pm->ps->timers[tmFreeze] = 0;
			pm->ps->powerLevel[plCurrent] = 1;
			PM_StopMovement();
			PM_StopFlight();
			PM_StopBoost();
			PM_WeaponRelease();
			PM_AddEvent(EV_UNCONCIOUS);
			if(pm->ps->powerLevel[plFatigue] > -2500){
				pm->ps->powerLevel[plFatigue] = -2500;
			}
		}
		else{
			pm->ps->powerLevel[plFatigue] += pml.msec / 2;
			if(pm->ps->bitFlags & atopGround){
				if(!(pm->ps->bitFlags & nearGround)){
					PM_ContinueTorsoAnim(ANIM_DEATH_AIR_LAND);
					PM_ContinueLegsAnim(ANIM_DEATH_AIR_LAND);
				}
				else{
					PM_ContinueTorsoAnim(ANIM_DEATH_GROUND);
					PM_ContinueLegsAnim(ANIM_DEATH_GROUND);
				}
			}
			else{
				PM_ContinueTorsoAnim(ANIM_DEATH_AIR);
				PM_ContinueLegsAnim(ANIM_DEATH_AIR);
			}
		}
	}*/
	else{
		if(pm->ps->powerups[PW_STATE] == -1){
			if(pm->ps->timers[tmRecover] <= 0){pm->ps->timers[tmRecover] = 2000;}
			pm->ps->timers[tmRecover] -= pml.msec;
			if(pm->ps->timers[tmRecover] <= 0){
				pm->ps->bitFlags &= ~isUnconcious;
				pm->ps->bitFlags &= ~isCrashed;
				pm->ps->powerups[PW_STATE] = 0;
			}
			else if(pm->ps->bitFlags & isCrashed && !(pm->ps->bitFlags & atopGround)){
				PM_StopMovement();
				pm->ps->bitFlags |= usingFlight;
				PM_ContinueTorsoAnim(ANIM_KNOCKBACK_HIT_WALL);
				PM_ContinueLegsAnim(ANIM_KNOCKBACK_HIT_WALL);
				return;
			}
			else{
				PM_ContinueTorsoAnim(ANIM_FLOOR_RECOVER);
				PM_ContinueLegsAnim(ANIM_FLOOR_RECOVER);
				return;
			}
		}
		pm->ps->powerups[PW_STATE] = 0;
	}
}

#ifndef CGAME
/* Crew movement belongs to the hull. Resolve just the queued combat damage
 * and lethal state transition, without consuming a command or simulating a
 * second movement step. Keep the caller's movement context intact. */
qboolean PM_ApplyRiderDamage(playerState_t *ps) {
    pmove_t ride, *savedMove=pm;
    pml_t savedLocals;
    savedLocals=pml;
    memset(&ride,0,sizeof(ride));
    memset(&pml,0,sizeof(pml));
    ride.ps=ps;
    pm=&ride;
    PM_BurnPowerLevel();
    if(ps->powerLevel[plHealth]<=0)PM_CheckStatus();
    pm=savedMove;
    pml=savedLocals;
    return ride.tookDamage;
}
#endif

qboolean PM_CheckTransform(void){
	pm->ps->timers[tmUpdateTier] += pml.msec;
	if(pm->ps->timers[tmUpdateTier] > 300){
		pm->ps->timers[tmUpdateTier] = 0;
		if(pm->ps->stats[stTransformState] == -1){PM_AddEvent(EV_TIERDOWN);}
		else if(pm->ps->stats[stTransformState] == 1){PM_AddEvent(EV_TIERUP);}
		else if(pm->ps->stats[stTransformState] == 2){PM_AddEvent(EV_TIERUP_FIRST);}
		pm->ps->stats[stTransformState] = 0;
		PM_AddEvent(EV_TIERCHECK);
	}
	if(pm->ps->timers[tmTransform] == 1 && !(pm->ps->bitFlags & isTransforming)){
		pm->ps->timers[tmTransform] = -100;
		PM_AddEvent(EV_SYNCTIER);
		return qtrue;
	}
	else if(pm->ps->timers[tmTransform] == -1){
		pm->ps->timers[tmTransform] = -100;
		PM_AddEvent(EV_SYNCTIER);
		return qtrue;
	}
	else if(pm->ps->timers[tmTransform] > 0){
		PM_StopDirections();
		if(pm->ps->bitFlags & isTransforming){
			PM_ContinueLegsAnim(ANIM_TRANS_UP);
			PM_ContinueTorsoAnim(ANIM_TRANS_UP);
			pm->ps->eFlags |= EF_AURA;
			pm->ps->timers[tmTransform] -= pml.msec;
			if(pm->ps->timers[tmTransform] <= 1){pm->ps->timers[tmTransform] = 0;}
			PM_StopMovement();
		}
		else{
			pm->ps->bitFlags |= isTransforming;
			PM_AddEvent(EV_SYNCTIER);
			return qtrue;
		}
	}
	else if(pm->ps->timers[tmTransform] < 0){
		if(pm->ps->timers[tmTransform] > 100 || pm->ps->timers[tmTransform] < -100){PM_StopDirections();}
		pm->ps->timers[tmTransform] += pml.msec;
		if(pm->ps->timers[tmTransform] >= -1){
			pm->ps->timers[tmTransform] = 0;
		}
	}
	if(pm->ps->timers[tmTransform] == 0){
		pm->ps->bitFlags &= ~isTransforming;
		pm->ps->powerLevel[plTierShot] = 0;
	}
	return qfalse;
}

/* Recharge spends fatigue to restore missing health to the current maximum. */
static void PM_RechargeHealth(int amount) {
	playerState_t *ps = pm->ps;
	int *power = ps->powerLevel;
	int missing = power[plMaximum] - power[plHealth];
	int pool = power[plHealthPool] > 0 ? power[plHealthPool] : 0;
	int available = power[plFatigue] - power[plUseFatigue];
	int cost;

	if (missing <= 0 || available < 2) return;
	if (amount < 1) amount = 1;
	if (amount > missing) amount = missing;
	if (amount - amount / 6 > available) amount = available + available / 5;
	if (amount <= 0) return;

	/* Keep the 0.25 / 0.30 nominal cost-to-heal ratio. Queue only the
	 * actual gain, with a minimum that survives the global cost rounding. */
	cost = amount - amount / 6;
	power[plUseFatigue] += cost < 2 ? 2 : cost;
	power[plHealth] += amount;
	power[plHealthPool] = pool > amount ? pool - amount : 0;
}

/* This follows the same usercmd time on the server and in prediction.
 * Releasing queues a checkpoint; only the server can apply the form. */
static int pmTierInputDirection;
static qboolean pmTierInputInterrupted;

static qboolean PM_TierSelection(void) {
	playerState_t *ps = pm->ps;
	int *elapsed = &ps->powerLevel[plTierCharge];
	int current = ps->powerLevel[plTierCurrent];
	qboolean held = pmTierInputDirection != 0;
	qboolean descending = *elapsed
		? (ps->bitFlags & keyTierDown) != 0 : pmTierInputDirection < 0;
	int steps = descending ? current - ps->powerLevel[plTierSelectFloor]
		: ps->powerLevel[plTierSelectLimit] - 1 - current;
	int maximumTime;
	qboolean interrupted;

	if (!ps->powerLevel[plTierSelectLimit]) return qfalse;

	interrupted = !BG_TierChargeAllowed(ps) || pmTierInputInterrupted
		|| (*elapsed > 0 && held && descending != (pmTierInputDirection < 0));
	if (interrupted || *elapsed == -1) {
		if (*elapsed != 0 || held) ps->bitFlags &= ~(keyTierUp | keyTierDown);
		*elapsed = held ? -1 : 0;
		if (held) PM_StopDirections();
		return qfalse;
	}
	if (!held) {
		if (*elapsed > 0) *elapsed = -*elapsed - 1;
		if (*elapsed >= 0) return qfalse;
	} else if (*elapsed >= 0) {
		/* Even with no eligible forms, the HUD explains the locked state. */
		maximumTime = BG_TierCheckpointTime(steps, descending);
		if (maximumTime < 1) maximumTime = 1;
		*elapsed += pml.msec;
		if (*elapsed > maximumTime) *elapsed = maximumTime;
	}
	ps->bitFlags &= ~(usingAlter | isBreakingLimit | keyTierUp | keyTierDown);
	ps->bitFlags |= descending ? keyTierDown : keyTierUp;
	ps->movementDir = 0;
	PM_StopDirections();
	PM_StopDash();
	VectorClear(ps->velocity);
	PM_ContinueLegsAnim(ASC_TIER_WINDUP_POSE);
	PM_ContinueTorsoAnim(ASC_TIER_WINDUP_POSE);
	/* Base begins quietly; the other forms keep their aura throughout. */
	if (!descending && steps > 0 && (current > 0 || *elapsed >= ASC_TIER_AURA_WINDUP_MS
		|| *elapsed <= -ASC_TIER_AURA_WINDUP_MS - 1)) {
		ps->eFlags |= EF_AURA;
	} else {
		ps->eFlags &= ~EF_AURA;
	}
	return qtrue;
}

void PM_CheckPowerLevel(void){
	int plSpeed,amount,limit;
	int *timers,*powerLevel;
	float lower,raise,recovery;
	float statScale;
	float fatigueScale;
	float check;
	float pushLimit;
	int newValue;
	float idleScale;
	timers = pm->ps->timers;
	powerLevel = pm->ps->powerLevel;
	timers[tmPowerAuto] += pml.msec;
	limit = powerLevel[plLimit];
	/*if(powerLevel[plFatigue] <= 0 && powerLevel[plCurrent] > 0){
		powerLevel[plCurrent] = 1;
	}*/
	while(timers[tmPowerAuto] >= 100){
		timers[tmPowerAuto] -= 100;
		idleScale = (!pm->cmd.forwardmove && !pm->cmd.rightmove && !pm->cmd.upmove) ? 2.8 : 1;
		statScale = 1.0 - ((float)powerLevel[plCurrent] / (float)powerLevel[plMaximum]);
		if(statScale > 0.75){statScale = 0.75;}
		if(statScale < 0.25){statScale = 0.25;}
		fatigueScale = (float)powerLevel[plFatigue] / (float)powerLevel[plMaximum];
		/* All characters recover fatigue 50% faster in the shared motor. */
		recovery = (float)powerLevel[plMaximum] * 0.015 * idleScale;
		recovery *=  statScale;
		recovery *=  fatigueScale < 0.15 ? 0.15 : fatigueScale;
		recovery *= pm->ps->baseStats[stFatigueRecovery];
		if ((pm->ps->bitFlags & (isStruggling | usingSoar)) || pm->ps->weaponstate >= WEAPON_GUIDING) {
			recovery = 0;
		} else if ((pm->ps->bitFlags & (usingAlter | isBreakingLimit))
		           && !((pm->cmd.buttons & BUTTON_POWERLEVEL) && pm->cmd.rightmove > 0 &&
		                powerLevel[plHealth] < powerLevel[plMaximum] &&
		                powerLevel[plFatigue] < powerLevel[plMaximum]*.12f)) {
			recovery = 0;
		}
		/* Integer power pools must still make progress when a valid recovery
		 * tick is fractional. Never bypass the no-recovery flight/combat gates. */
		if (recovery>0 && recovery<1) recovery=1;
		/*if(powerLevel[plCurrent] > powerLevel[plFatigue]){
			newValue = powerLevel[plCurrent] - (powerLevel[plMaximum] * 0.005);
			powerLevel[plCurrent] = (powerLevel[plCurrent] - newValue >= 0) ? newValue : 0;
		}*/
		newValue = powerLevel[plCurrent] + powerLevel[plDrainCurrent];
		if(newValue < powerLevel[plMaximum] && newValue > 0){powerLevel[plCurrent] = newValue;}
		newValue = powerLevel[plFatigue] + powerLevel[plDrainFatigue];
		if(newValue < powerLevel[plMaximum]){powerLevel[plFatigue] = newValue;}
		newValue = powerLevel[plHealth] + powerLevel[plDrainHealth];
		if(newValue < powerLevel[plMaximum]){powerLevel[plHealth] = newValue;}
		newValue = powerLevel[plMaximum] + powerLevel[plDrainMaximum];
		if(newValue < limit &&  newValue > 0){powerLevel[plMaximum] = newValue;}
		if(powerLevel[plFatigue] + recovery < powerLevel[plMaximum]){
			powerLevel[plFatigue] += recovery;
		}
		else{
			powerLevel[plFatigue] = powerLevel[plMaximum];
		}
	}
	if (PM_TierSelection()) return;
	if(pm->cmd.buttons & BUTTON_POWERLEVEL){
		qboolean canAlter;
		pm->ps->bitFlags &= ~keyTierDown;
		pm->ps->bitFlags &= ~keyTierUp;
		canAlter = qtrue;
		if(pm->ps->bitFlags & usingJump){
			pm->ps->bitFlags |= usingFlight;
			PM_StopJump();
		}
		/* Boost is also the controller aura toggle. Allow raise/heal while it is on. */
		if(((pm->ps->bitFlags & usingBoost) && pm->cmd.rightmove <= 0)
		   || pm->ps->timers[tmTransform] < 0 || pm->ps->bitFlags & usingSoar ||
		   pm->ps->weaponstate == WEAPON_CHARGING || pm->ps->weaponstate == WEAPON_ALTCHARGING){
			canAlter = qfalse;
		}
		if(canAlter && pm->cmd.upmove < 0){
			PM_StopFlight();
			PM_ForceLegsAnim(ANIM_FLY_DOWN);
		}
		if(pm->cmd.forwardmove > 0 && !powerLevel[plTierSelectLimit]){
			pm->ps->bitFlags |= keyTierUp;
			pm->ps->bitFlags &= ~usingAlter;
		}
		else if(pm->cmd.forwardmove < 0 && !powerLevel[plTierSelectLimit]){
			pm->ps->bitFlags |= keyTierDown;
			pm->ps->bitFlags &= ~usingAlter;
		}
		else if(canAlter && pm->cmd.rightmove < 0){
			pm->ps->eFlags &= ~EF_AURA;
			lower = powerLevel[plMaximum] * 0.01;
			powerLevel[plCurrent] = (powerLevel[plCurrent] - lower > 1) ? powerLevel[plCurrent] - lower : 1;
			if(!(pm->ps->bitFlags & usingAlter)){PM_AddEvent(EV_ALTERDOWN_START);}
			pm->ps->bitFlags |= usingAlter;
		}
		else if(canAlter && (pm->cmd.rightmove > 0)){
			pm->ps->eFlags |= EF_AURA;
			timers[tmPowerRaise] += pml.msec;
			while(timers[tmPowerRaise] >= 25){
				timers[tmPowerRaise] -= 25;
				raise = powerLevel[plMaximum] * 0.009;
				if(raise < 1){raise = 1;}
				if(powerLevel[plCurrent] > powerLevel[plFatigue]){raise *= 0.6;}
				newValue = powerLevel[plCurrent] + raise;
				if(newValue > powerLevel[plMaximum]){newValue = powerLevel[plMaximum];}
				if(newValue > limit){newValue = limit;}
				powerLevel[plCurrent] = newValue;
				if(powerLevel[plCurrent] >= (powerLevel[plMaximum] < limit ? powerLevel[plMaximum] : limit)){
					PM_RechargeHealth(raise * 0.3);
				}
				if(powerLevel[plCurrent] == powerLevel[plMaximum]){
					if(!(pm->ps->bitFlags & isBreakingLimit)){PM_AddEvent(EV_POWERINGUP_START);}
					pm->ps->bitFlags |= isBreakingLimit;
					pushLimit = powerLevel[plCurrent] + pm->ps->breakLimitRate;
					if(powerLevel[plMaximumPool] > 0 && pushLimit < limit){
						powerLevel[plCurrent] = powerLevel[plMaximum] = pushLimit;
					}
					powerLevel[plMaximumPool] -= raise * 0.3;
					if(powerLevel[plMaximumPool] < 0){powerLevel[plMaximumPool] = 0;}
				}
				if(pm->ps->bitFlags & isBreakingLimit){
					if(powerLevel[plCurrent] < ((float)powerLevel[plMaximum] * 0.95)){
						pm->ps->bitFlags &= ~isBreakingLimit;
					}
				}
			}
			if(!(pm->ps->bitFlags & usingAlter)){PM_AddEvent(EV_ALTERUP_START);}
			pm->ps->bitFlags |= usingAlter;
		}
		else{
			pm->ps->bitFlags &= ~usingAlter;
			pm->ps->bitFlags &= ~isBreakingLimit;
		}
		if (canAlter && !pm->cmd.forwardmove && pm->cmd.rightmove
			&& (pm->ps->bitFlags & usingAlter)) {
			/* A/D selects ki regulation, never lateral locomotion. Do not
			 * cancel external knockback, projectile pressure or a crash. */
			pm->cmd.rightmove=0;
			if (!pm->ps->timers[tmKnockback]
				&& !(pm->ps->bitFlags & (isCrashed|isUnconcious|isDead))
				&& pm->ps->timers[tmParryPose]>=-250) VectorClear(pm->ps->velocity);
		}
	}
	else{
		pm->ps->bitFlags &= ~usingAlter;
		pm->ps->bitFlags &= ~keyTierDown;
		pm->ps->bitFlags &= ~keyTierUp;
		pm->ps->bitFlags &= ~isBreakingLimit;
	}
}
void PM_CheckHover(void){
	if(VectorLength(pm->ps->velocity) && pm->ps->bitFlags & usingFlight){
		if(pm->cmd.buttons & BUTTON_WALKING){
			if(!(pm->ps->states & isHovering)){
				pm->ps->states |= isHovering;
				PM_AddEvent(EV_HOVER);
			}
		}else{
			if(!(pm->ps->states & isDashing)){
				pm->ps->states |= isDashing;
				//PM_AddEvent(EV_HOVER_FAST);
			}
		}
	}
	else{
		pm->ps->states &= ~isDashing;
		pm->ps->states &= ~isHovering;
	}
}
/*===============
BOOST TYPES
===============*/
void PM_StopBoost(void){
	pm->ps->bitFlags &= ~usingBoost;
	pm->ps->powerups[PW_BOOST] = 0;
	pm->ps->timers[tmBoost] = 0;
}
void PM_StopDash(void){
	VectorClear(pm->ps->dashDir);
}
void PM_StopMovementTypes(void){
	PM_StopDash();
	PM_StopJump();
	PM_StopSoar();
	PM_StopZanzoken();
	PM_StopKnockback();
	//PM_EndDrift();
}
void PM_StopMovement(void){
	PM_StopMovementTypes();
	VectorClear(pm->ps->velocity);
}
void PM_CheckBoost(void){
	int limit;
	float boostCost;
	limit = pm->ps->powerLevel[plLimit];
	/* Aura remains an ordinary paid action during held powers and clashes.
	 * Those states own movement/pose; boost must not release or replace them. */
	if(!(pm->ps->states & canBoost)){PM_StopBoost();return;}
	if(!(pm->cmd.buttons & BUTTON_BOOST)){
		PM_StopBoost();
	}
	else if(pm->ps->powerups[PW_BOOST]){
		pm->ps->eFlags |= EF_AURA;
		pm->ps->powerups[PW_BOOST] += pml.msec;
		pm->ps->timers[tmBoost] += pml.msec;
		if(pm->ps->timers[tmBoost] > limit){pm->ps->timers[tmBoost] = limit;}
		if(pm->ps->powerups[PW_BOOST] > 150){
			boostCost = (pm->ps->powerLevel[plMaximum] * 0.003)
				* pm->ps->baseStats[stBoostCost];
			/* Aura/boost during Space-flight must not restore the old heavy drain. */
			if ( pm->ps->bitFlags & usingSoar ) boostCost *= 0.05f;
			pm->ps->powerLevel[plUseFatigue] += boostCost;
			pm->ps->powerups[PW_BOOST] -= 150;
		}
	}
	else{
		pm->ps->eFlags |= EF_AURA;
		pm->ps->timers[tmBoost] = 0;
		pm->ps->powerups[PW_BOOST] = 1;
		if(!(pm->ps->bitFlags & usingBoost)){PM_AddEvent(EV_BOOST_START);}
		pm->ps->bitFlags |= usingBoost;
	}
}
/*===============
PM_AddEvent
===============*/
void PM_AddEvent(int newEvent){
	BG_AddPredictableEventToPlayerstate(newEvent,0,pm->ps);
}
/*===============
PM_AddTouchEnt
===============*/
void PM_AddTouchEnt(int entityNum){
	int		i;
	if(entityNum == ENTITYNUM_WORLD){
		return;
	}
	if(pm->numtouch == MAXTOUCH){
		return;
	}
	// see ifit is already added
	for (i = 0 ; i < pm->numtouch ; i++){
		if(pm->touchents[ i ] == entityNum){
			return;
		}
	}
	// add it
	pm->touchents[pm->numtouch] = entityNum;
	pm->numtouch++;
}

/*
==================
PM_ClipVelocity

Slide off of the impacting surface
==================
*/
void PM_ClipVelocity(vec3_t in, vec3_t normal, vec3_t out, float overbounce){
	float	backoff;
	float	change;
	int		i;
	backoff = DotProduct (in, normal);
	if(backoff < 0){
		backoff *= overbounce;
	} else{
		backoff /= overbounce;
	}
	for (i=0 ; i<3 ; i++){
		change = normal[i]*backoff;
		out[i] = in[i] - change;
	}
}


/*==================
PM_Friction
==================*/
void PM_Friction(void){
	float speed,newspeed,control,drop;
	int drift=pm->ps->powerLevel[plAirDashDrift];
	if(drift>0){
		int remaining=drift-pml.msec;
		if(remaining<0)remaining=0;
		/* Decay the existing velocity over the full coast without boosting a
		 * short dash to teleport speed. Collision still owns the traveled path. */
		VectorScale(pm->ps->velocity,(float)remaining/drift,pm->ps->velocity);
		pm->ps->powerLevel[plAirDashDrift]=remaining;
		return;
	}
	/* Start each substep from its own surface drag, never stack residue. */
	drop = 0.0f;
	speed = VectorLength(pm->ps->velocity);
	if(speed < 5){
		PM_StopDash();
		VectorClear(pm->ps->velocity);
		return;
	}
	if(pm->waterlevel){
		drop += speed*pm_waterfriction*pm->waterlevel*pml.frametime;
	}
	if(pm->ps->bitFlags & usingFlight || pml.onGround || pm->ps->powerLevel[plZanzokenDrift]>0){
		float friction=pm_friction;
		int drift=pm->ps->powerLevel[plZanzokenDrift];
		control = speed < pm_stopspeed ? pm_stopspeed : speed;
		if(!pml.onGround && drift>0){
			/* Ease out of the extra teleport coast into the shared final brake.
			 * SOAR release starts directly at that brake, as before. */
			float coast=Com_Clamp(0,1,(drift-ASC_SOAR_RELEASE_DRIFT_MS)/85.0f);
			friction=(pm->ps->bitFlags & usingZanzoken)?8.0f:ASC_ZANZOKEN_DRIFT_DRAG*(1-.92f*coast);
		}
		drop+=control*friction*pml.frametime;
	}
	/*
	if(pm->ps->timers[tmKnockback] > 0){
		if(!(pm->ps->pm_flags & PMF_TIME_KNOCKBACK)){
			drop = speed*20*pml.frametime;
		} else {
			drop = speed*pml.frametime;
		}
	}*/
	newspeed = speed - drop;
	if(newspeed < 0) {newspeed = 0;}
	newspeed /= speed;
	pm->ps->velocity[0] *= newspeed;
	pm->ps->velocity[1] *= newspeed;
	pm->ps->velocity[2] *= newspeed;
}
/*==============
PM_Accelerate
==============*/
void PM_Accelerate(vec3_t wishdir, float wishspeed, float accel){
#if 1
	// q2 style
	int			i;
	float		addspeed, accelspeed, currentspeed;

	// clamp the speed lower if wading or moving underwater.
	if(pm->waterlevel){
		float waterScale;
		pm->ps->bitFlags |= underWater;
		waterScale = 1.0f - (1.0f - pm_swimScale)* (float)pm->waterlevel / 3.0f;
		wishspeed = wishspeed * waterScale;
	}
	else{
		pm->ps->bitFlags &= ~underWater;
	}
	currentspeed = DotProduct (pm->ps->velocity, wishdir);
	addspeed = wishspeed - currentspeed;
	if(addspeed <= 0) {
		return;
	}
	accelspeed = accel*pml.frametime*wishspeed;
	if(accelspeed > addspeed) {
		accelspeed = addspeed;
	}

	for (i=0 ; i<3 ; i++) {
		pm->ps->velocity[i] += accelspeed*wishdir[i];
	}

#else
	// proper way (avoids strafe jump maxspeed bug), but feels bad
	vec3_t		wishVelocity;
	vec3_t		pushDir;
	float		pushLen;
	float		canPush;

	VectorScale(wishdir, wishspeed, wishVelocity );
	VectorSubtract(wishVelocity, pm->ps->velocity, pushDir );
	pushLen = VectorNormalize(pushDir );

	canPush = accel*pml.frametime*wishspeed;
	if(canPush > pushLen) {
		canPush = pushLen;
	}

	VectorMA(pm->ps->velocity, canPush, pushDir, pm->ps->velocity );
#endif
}



/*
============
PM_CmdScale

Returns the scale factor to apply to cmd movements
This allows the clients to use axial -127 to 127 values for all directions
without getting a sqrt(2) distortion in speed.
============
*/
static void PM_UpdateSoarRecovery(void) {
	int elapsed,bonus;
	if (pm->ps->stats[stSoarRecovery]<=0) {
		pm->ps->stats[stSoarRecoveryBoost]=0;
		return;
	}
	elapsed=pml.msec;
	bonus=pm->ps->stats[stSoarRecoveryBoost];
	if (bonus<0) bonus=0;
	if (bonus>elapsed) bonus=elapsed;
	pm->ps->stats[stSoarRecovery]-=elapsed+bonus;
	pm->ps->stats[stSoarRecoveryBoost]-=bonus;
	if (pm->ps->stats[stSoarRecovery]<0) pm->ps->stats[stSoarRecovery]=0;
	/* Keep this substep unboosted even when recovery finishes during it. */
	pm->cmd.buttons &= ~BUTTON_BOOST;
	PM_StopBoost();
	if ((pm->ps->bitFlags & usingSoar)
		|| ((pm->ps->bitFlags & isPreparing) && (pm->ps->bitFlags & usingFlight)))
		PM_StopSoar();
	if (!(pm->ps->bitFlags & isTransforming)) pm->ps->eFlags &= ~EF_AURA;
}

float PM_CmdScale(usercmd_t *cmd){
	int		max;
	int		totalSpeed;
	float	total;
	float	scale;

	max = abs(cmd->forwardmove );
	if(abs(cmd->rightmove)> max){
		max = abs(cmd->rightmove );
	}
	if(abs(cmd->upmove)> max){
		max = abs(cmd->upmove );
	}
	if(!max){
		return 0;
	}
	total = sqrt(cmd->forwardmove * cmd->forwardmove + cmd->rightmove * cmd->rightmove + cmd->upmove * cmd->upmove );
	/* Spectator-only speed modifiers; never inherit fighter tier/fatigue.
	 * Walking takes priority over boost for precise filming. */
	if ( pm->ps->pm_type == PM_SPECTATOR ) {
		float droneSpeed;
		float inputMaximum;
		droneSpeed = Com_Clamp( 20, 1500, pm->ps->stats[stSpeed] );
		inputMaximum = 127.0f;
		if ( cmd->buttons & BUTTON_WALKING ) {
			droneSpeed *= 0.25f;
			/* Keyboard walking already reduces the axes from 127 to 64. */
			inputMaximum = 64.0f;
		} else if ( cmd->buttons & BUTTON_BOOST ) {
			droneSpeed *= 3.0f;
		}
		return droneSpeed * max / ( inputMaximum * total );
	}
	totalSpeed = BG_FighterMoveSpeed(pm->ps);
	if(pm->ps->powerups[PW_DRIFTING] > 0){
		totalSpeed = 500;
		if(pm->ps->lockedPlayer->timers[tmMeleeIdle] > 1500 && pm->ps->timers[tmMeleeIdle] > 1500){totalSpeed = 1500;}
	}
	if(pm->ps->timers[tmMeleeIdle] < 0){totalSpeed = 4000;}
	if (BG_DownChargeActive(pm->ps)) totalSpeed = totalSpeed * 3 / 4;
	scale = (float)totalSpeed * max / (127.0 * total );
	return scale;
}

/* Space-flight follows released combat power rather than the remaining
 * fatigue reserve. Tier speed still contributes, so transformations can
 * genuinely overtake their base forms. */
static float PM_SoarCmdScale( usercmd_t *cmd ) {
	int max;
	float total;
	float totalSpeed;

	max = abs( cmd->forwardmove );
	if ( abs( cmd->rightmove ) > max ) max = abs( cmd->rightmove );
	if ( abs( cmd->upmove ) > max ) max = abs( cmd->upmove );
	if ( !max ) return 0;
	total = sqrt( cmd->forwardmove * cmd->forwardmove
		+ cmd->rightmove * cmd->rightmove
		+ cmd->upmove * cmd->upmove );
	totalSpeed = ( pm->ps->powerLevel[plCurrent] / 60.0f )
		+ pm->ps->stats[stSpeed];
	/* Short, predictable closing pulses, identical in server and prediction.
	 * Only a real pursuit benefits; ordinary Soar and the fugitive do not.
	 * Keeping most of each cycle at native speed avoids permanent rubberbanding. */
	totalSpeed *= BG_SoarClosingScale(pm->ps,pml.forward);
	totalSpeed *= BG_SoarHealthScale(pm->ps);
	return totalSpeed * max / ( 127.0f * total );
}
/*=============
PM_CheckJump
=============*/
void PM_NotOnGround(void){
	pml.groundPlane = qfalse;
	pml.onGround = qfalse;
	pm->ps->bitFlags &= ~atopGround;
	pm->ps->groundEntityNum = ENTITYNUM_NONE;
}
void PM_StopJump(void){
	if(pm->ps->bitFlags & usingJump){
		pm->ps->bitFlags &= ~usingJump;
		VectorScale(pm->ps->velocity,0.01,pm->ps->velocity);
	}
	if(pm->ps->bitFlags & usingBallFlip){
		pm->ps->bitFlags &= ~usingBallFlip;
		PM_AddEvent(EV_STOPLOOPINGSOUND);
	}
}
void PM_CheckJump(void){
	int jumpPower;
	float jumpScale,jumpEmphasis;
	vec3_t pre_vel,post_vel;
	if(!(pm->ps->states & canJump)){return;}
	if(pm->ps->bitFlags & usingBallFlip){return;}
	if(pm->ps->bitFlags & usingJump){
		if(pm->ps->bitFlags & nearGround && pm->ps->velocity[2] < 0){
			PM_ContinueLegsAnim(ANIM_FLY_DOWN);
		}
		else if(pm->ps->velocity[2] < 200){
			if(pm->ps->pm_flags & PMF_BACKWARDS_JUMP){PM_ForceLegsAnim(ANIM_LAND_BACK);}
			else if(pm->ps->pm_flags & PMF_FORWARDS_JUMP){PM_ForceLegsAnim(ANIM_LAND_UP);}
			else{PM_ForceLegsAnim(ANIM_LAND_UP);}
		}
		return;
	}	
	if(pm->ps->bitFlags & usingAlter || pm->ps->bitFlags & usingFlight
		|| pm->ps->bitFlags & isStruggling || (!(pm->ps->bitFlags & atopGround && !(pm->waterlevel)))){return;}
	if(!(pm->cmd.buttons & BUTTON_JUMP) || pm->cmd.upmove < 0 || pm->ps->weaponstate == WEAPON_GUIDING){return;}
	PM_NotOnGround();
	PM_StopDash();
	pm->ps->bitFlags |= usingJump;
	jumpPower = pm->ps->stats[stSpeed];
	jumpEmphasis = 2500.0;
	pm->ps->gravity[2] = 12000;
	pm->ps->velocity[2] = 0;
	VectorNormalize(pm->ps->velocity);
	VectorCopy(pm->ps->velocity,pre_vel);
	VectorScale(pm->ps->velocity,2500.0,pm->ps->velocity);
	VectorNormalize2(pm->ps->velocity,post_vel);
	if((pm->cmd.forwardmove != 0) || (pm->cmd.rightmove != 0)){
		pm->ps->velocity[2] = jumpPower * 6;
		pm->ps->powerLevel[plUseFatigue] += pm->ps->powerLevel[plMaximum] * 0.01;
		PM_AddEvent(EV_HIGHJUMP);
	} else{
		pm->ps->gravity[2] = 6000;
		pm->ps->velocity[2] = jumpPower * 8;
		pm->ps->powerLevel[plUseFatigue] += pm->ps->powerLevel[plMaximum] * 0.06;
		PM_AddEvent(EV_JUMP);
	}
	if(pm->cmd.forwardmove > 0){
		PM_ForceLegsAnim(ANIM_JUMP_UP);
		pm->ps->pm_flags |= PMF_FORWARDS_JUMP;
		pm->ps->pm_flags &= ~PMF_BACKWARDS_JUMP;
	}else if(pm->cmd.forwardmove < 0 || pm->ps->pm_flags & PMF_BACKWARDS_JUMP){
		PM_ForceLegsAnim(ANIM_JUMP_BACK);
		pm->ps->pm_flags |= PMF_BACKWARDS_JUMP;
		pm->ps->pm_flags &= ~PMF_FORWARDS_JUMP;
	}
	else{
		PM_ForceLegsAnim(ANIM_JUMP_UP);
		pm->ps->pm_flags &= ~PMF_BACKWARDS_JUMP;
		pm->ps->pm_flags &= ~PMF_FORWARDS_JUMP;
	}
}

/*==================
PM_CheckStruggling
==================*/
void PM_CheckStruggling(void){
	if(pm->ps->bitFlags & isStruggling){
		PM_StopMovement();
		pm->ps->timers[tmFreeze] = 100;
		pm->ps->powerLevel[plUseFatigue] += pm->ps->powerLevel[plMaximum] * 0.001;
	}
}

/*=============
PM_CheckBlock
=============*/
static qboolean PM_BlockYieldsToAction(const usercmd_t *cmd) {
	return abs(cmd->forwardmove)>8 || abs(cmd->rightmove)>8 || abs(cmd->upmove)>8
		|| (cmd->buttons & (BUTTON_ATTACK|BUTTON_ALT_ATTACK|BUTTON_MELEE_ENTRY
			|BUTTON_TELEPORT|BUTTON_JUMP|BUTTON_POWERLEVEL));
}

void PM_CheckBlock(void){
	pm->ps->bitFlags &= ~usingBlock;
	if((pm->cmd.buttons & BUTTON_BLOCK)
		&& pm->ps->powerups[PW_GUARD_CONTACT] >= 0
		&& !PM_BlockYieldsToAction(&pm->cmd)
		&& !(pm->ps->weaponstate == WEAPON_CHARGING || pm->ps->weaponstate == WEAPON_ALTCHARGING)
		&& !(pm->ps->bitFlags & usingAlter)
		&& !(pm->ps->bitFlags & usingSoar)
		&& !(pm->ps->bitFlags & usingZanzoken)
		&& !(pm->ps->bitFlags & usingWeapon)
		&& !(pm->ps->bitFlags & isStruggling)
		&& !(pm->ps->bitFlags & isGuiding)
		&& !(pm->ps->bitFlags & isPreparing)){
		pm->ps->bitFlags |= usingBlock;
	}
	if ( pm->ps->bitFlags & usingBlock ) {
		if ( !(pm->ps->pm_flags & PMF_BLOCK_HELD)
			&& pm->ps->timers[tmParryWindow] == 0 )
			pm->ps->timers[tmParryWindow] = 180;
		pm->ps->pm_flags |= PMF_BLOCK_HELD;
	} else {
		pm->ps->pm_flags &= ~PMF_BLOCK_HELD;
		if (pm->ps->powerups[PW_GUARD_CONTACT] > 0) pm->ps->powerups[PW_GUARD_CONTACT] = 0;
		pm->ps->eFlags &= ~EF_BLAST_GUARD;
		if ( pm->ps->timers[tmParryWindow] > 0 )
			pm->ps->timers[tmParryWindow] = -700;
	}
}
/*===================
PM_FlyMove
===================*/
void PM_StopSoar(void){
	pm->ps->bitFlags &= ~isPreparing;
	pm->ps->bitFlags &= ~usingSoar;
	pm->ps->bitFlags &= ~lockedRoll;
	pm->ps->bitFlags &= ~lockedPitch;
	pm->ps->bitFlags &= ~lockedYaw;
	pm->ps->bitFlags &= ~locked360;
}
void PM_StopFlight(void){
	pm->ps->bitFlags &= ~usingFlight;
}
#include "bg_lock_approach.inc"
static void PM_UpdateAirDashGlide(void){
	playerState_t *ps=pm->ps;
	int *drift=&ps->powerLevel[plAirDashDrift];
	if(ps->pm_type!=PM_NORMAL || !(ps->states&canFly) || pml.onGround || pm->waterlevel>1
		|| !(ps->bitFlags&usingFlight) || (ps->bitFlags&(atopGround|usingSoar|isPreparing
		 |usingZanzoken|usingMelee|usingBlock|usingWeapon|usingAlter|isGuiding|isStruggling
		 |isDead|isUnconcious|isCrashed|isTransforming)) || ps->powerLevel[plZanzokenDrift]>0
		|| ps->weaponstate!=WEAPON_READY || BG_DownChargeActive(ps) || ps->timers[tmParryPose]<0
		|| ps->timers[tmKnockback] || ps->timers[tmFreeze]
		|| ps->timers[tmImpede] || ps->timers[tmTransform] || (ps->eFlags&EF_TRANSFORM_BRACE)
		|| (pm->cmd.buttons&(BUTTON_WALKING|BUTTON_JUMP|BUTTON_POWERLEVEL)) || pm->cmd.upmove){
		*drift=0;
		return;
	}
	if(pm->cmd.forwardmove || pm->cmd.rightmove)*drift=-1;
	else if(*drift<0){
		float speed=VectorLength(ps->velocity);
		*drift=speed>20?ASC_AIR_DASH_DRIFT_MS:0;
		if(speed>ASC_ZANZOKEN_DRIFT_SPEED)
			VectorScale(ps->velocity,ASC_ZANZOKEN_DRIFT_SPEED/speed,ps->velocity);
	}
}

static qboolean PM_DynamicFlightSteering(void){
 return (pm->cmd.buttons & BUTTON_LOCK_ORBIT) && pm->ps->lockedTarget>0
  && pm->ps->lockedPosition && pm->ps->timers[tmLockSightLoss]<=0
  && (pm->ps->bitFlags & usingFlight)
  && !(pm->ps->bitFlags & (usingSoar|usingMelee|usingAlter|isStruggling))
  && (pm->ps->states & canFly);
}

void PM_FlyMove(void){
	int		i;
	vec3_t	wishvel;
	vec3_t	wishdir;
	float	soarCost;
	float	wishspeed;
	float	scale;
	float	boostFactor;
	if(!(pm->ps->states & canFly)){return;}
	/* Soar is the explicit movement action: it preempts a charge pose instead
	 * of carrying the selected power animation into flight. Guided shots remain
	 * untouched, since releasing one would detonate it. */
	if ( (pm->cmd.buttons & BUTTON_JUMP)
		&& (pm->ps->weaponstate == WEAPON_CHARGING
			|| pm->ps->weaponstate == WEAPON_ALTCHARGING)
		&& !(pm->ps->bitFlags & isGuiding) ) {
		PM_WeaponRelease();
		pm->ps->torsoTimer = 0;
		PM_StartTorsoAnim(ANIM_FLY_IDLE);
	}
	if(pm->cmd.upmove > 0){
		pm->ps->bitFlags |= usingFlight;
		PM_StopDash();
		PM_StopJump();
	}
	if(pm->cmd.buttons & BUTTON_POWERLEVEL && !VectorLength(pm->ps->velocity)){return;}
	if(!(pm->ps->bitFlags & usingFlight) ||(pm->cmd.buttons & BUTTON_POWERLEVEL && !VectorLength(pm->ps->velocity))){return;}
	/* Exhaustion blocks Space-flight, not ordinary ground jumping. */
	if (pm->ps->stats[stSoarRecovery]>0) pm->cmd.buttons &= ~BUTTON_JUMP;
	boostFactor = BG_FlightSpeedFactor((pm->ps->bitFlags & usingBoost)!=0,pm->cmd.buttons);
	if(pm->ps->stats[stSoarRecovery]<=0 && ((pm->cmd.buttons & BUTTON_JUMP &&
		!(pm->ps->weaponstate == WEAPON_CHARGING || pm->ps->weaponstate == WEAPON_ALTCHARGING) && 
		!(pm->ps->weaponstate == WEAPON_GUIDING || pm->ps->weaponstate == WEAPON_ALTGUIDING) && 
		!(pm->ps->bitFlags & usingZanzoken)) ||
		(pm->ps->bitFlags & lockedPitch || pm->ps->bitFlags & lockedYaw || pm->ps->bitFlags & lockedRoll))){
		if(pm->ps->bitFlags & usingJump){return;}
		//if(PM_CheckDirection(pml.forward,qfalse)){PM_Crash(qtrue);}
		pm->ps->timers[tmSoar] += pml.msec;
		pm->ps->eFlags |= EF_AURA;
		if(pm->cmd.buttons & BUTTON_POWERLEVEL){pm->cmd.forwardmove = 0;}
		if(!(pm->ps->bitFlags & usingSoar)){
			pm->cmd.upmove = pm->cmd.rightmove = pm->cmd.forwardmove = 0;
			pm->ps->bitFlags |= isPreparing;
			pm->ps->soarBase[YAW] = pm->ps->soarLimit[YAW] = pm->ps->viewangles[YAW];
			pm->ps->soarBase[ROLL] = pm->ps->soarLimit[ROLL] = 0.0;
			pm->ps->soarBase[PITCH] = pm->ps->soarLimit[PITCH] = 0.0;
			if(pm->ps->lockedTarget<=0) pm->ps->viewangles[PITCH] = 0.0;
			if(pm->ps->timers[tmSoar] < 700){return;}
			pm->ps->bitFlags |= usingSoar;
            pm->ps->powerLevel[plZanzokenDrift]=0;
			pm->ps->bitFlags &= ~isPreparing;
			pm->ps->timers[tmSoar] = 0;
		}
		soarCost = 0;
		if(pm->ps->powerLevel[plMaximum] * 0.8 > pm->ps->powerLevel[plFatigue]){
			soarCost = pm->ps->powerLevel[plMaximum] * 0.001;
		}
		boostFactor = 5.8;
		if(pm->ps->lockedTarget>0 && pm->ps->lockedPosition && pm->ps->timers[tmLockSightLoss]<=0){
			PM_UpdateViewAngles(pm->ps,&pm->cmd);
			AngleVectors(pm->ps->viewangles,pml.forward,pml.right,pml.up);
		}

		/*
		 * Vuelo con Espacio dirigido por la camara.
		 *
		 * Esta es la rama BUTTON_JUMP/usingSoar, distinta del vuelo
		 * vertical normal activado con R (upmove). Conservamos su
		 * preparacion, aura, coste y animacion, pero ya no fijamos
		 * viewangles a soarBase ni utilizamos WASD para girar.
		 * pml.forward ya representa la direccion actual del raton.
		 */
		pm->ps->bitFlags &= ~lockedPitch;
		pm->ps->bitFlags &= ~lockedYaw;
		pm->ps->bitFlags &= ~lockedRoll;
		pm->ps->bitFlags &= ~lockedSpin;
		pm->ps->bitFlags &= ~locked360;

		if(pm->cmd.buttons & BUTTON_BOOST){
			if(soarCost){soarCost = pm->ps->powerLevel[plMaximum] * 0.002;}
			boostFactor *= 1.5;
		}

		while(pm->ps->timers[tmSoar] > 10){
			pm->ps->timers[tmSoar] -= 10;
			/* Ascendant flight consumes only five percent of the legacy cost. */
			pm->ps->powerLevel[plUseFatigue] += soarCost * 0.05f;
		}
		pm->cmd.upmove = 0;
		pm->cmd.rightmove = 0;
		pm->cmd.forwardmove = 127;
	}
	else if(pm->ps->bitFlags & usingSoar || pm->ps->bitFlags & isPreparing){
        /* A deliberate flight release shares the accepted arrival coast.
         * Arm it here, never in StopSoar: crashes, hits and forced stops also
         * call that cleanup and must not create another impulse. */
        if((pm->ps->bitFlags & usingSoar)
            && !(pm->ps->bitFlags & (usingZanzoken|usingWeapon|usingAlter|usingMelee|
                isDead|isUnconcious|isCrashed|isTransforming|isStruggling|isGuiding))
            && !pm->ps->timers[tmKnockback] && !pm->ps->timers[tmFreeze]
            && !pm->ps->timers[tmImpede] && !pml.onGround){
            float speed=VectorLength(pm->ps->velocity);
            if(speed>5){
                if(speed>ASC_ZANZOKEN_DRIFT_SPEED)
                    VectorScale(pm->ps->velocity,ASC_ZANZOKEN_DRIFT_SPEED/speed,pm->ps->velocity);
                pm->ps->powerLevel[plZanzokenDrift]=ASC_SOAR_RELEASE_DRIFT_MS;
            }
        }
		PM_StopSoar();
		pm->ps->eFlags &= ~EF_AURA;
	}
	else{
		/*
		pm->ps->viewangles[ROLL] = pm->ps->soarBase[ROLL];
		if(pm->cmd.buttons & BUTTON_ROLL_LEFT){pm->ps->soarBase[ROLL] -= 3;}
		if(pm->cmd.buttons & BUTTON_ROLL_RIGHT){pm->ps->soarBase[ROLL] += 3;}
		*/
	}
	scale = ( pm->ps->bitFlags & usingSoar
		? PM_SoarCmdScale( &pm->cmd )
		: PM_CmdScale( &pm->cmd ) ) * boostFactor;
	if(!scale){
		wishvel[0] = 0;
		wishvel[1] = 0;
		wishvel[2] = 0;
	}
	else{
		if (PM_DynamicFlightSteering()) {
			vec3_t approach,heading,tangent;
			VectorSubtract(*pm->ps->lockedPosition,pm->ps->origin,approach);
			VectorSet(heading,approach[0],approach[1],0);
			if(VectorNormalize(heading)<.01f){
				float yaw=DEG2RAD(pm->ps->viewangles[YAW]);
				VectorSet(heading,cos(yaw),sin(yaw),0);
			}
			/* Forward follows the rival in 3D. An explicit climb or descent
			 * keeps its own axis, and strafing is horizontal at either pole. */
			if(pm->cmd.upmove)VectorCopy(heading,approach);
			else VectorNormalize(approach);
			VectorSet(tangent,heading[1],-heading[0],0);
			VectorScale(approach,scale*pm->cmd.forwardmove,wishvel);
			VectorMA(wishvel,scale*pm->cmd.rightmove,tangent,wishvel);
		} else {
			for(i=0;i<3;i++)
				wishvel[i] = scale * (pml.forward[i]*pm->cmd.forwardmove + pml.right[i]*pm->cmd.rightmove);
		}
		wishvel[2] += scale*pm->cmd.upmove;
	}
	VectorCopy(wishvel, wishdir);
	wishspeed = VectorNormalize(wishdir);
	PM_Accelerate(wishdir,wishspeed,pm_flyaccelerate);
	PM_LockApproach();
}


/*===================
PM_AirMove
===================*/
void PM_AirMove(void){
	int			i,backupDrift;
	int			traceMask;
	vec3_t		wishvel;
	float		fmove, smove;
	vec3_t		wishdir;
	qboolean	gravity;
	float		wishspeed;
	float		scale;
	usercmd_t	cmd;
	backupDrift = pm->cmd.forwardmove;
	if((!pm->ps->powerups[PW_DRIFTING] && pm->ps->timers[tmMeleeIdle] >= 0) && (pml.onGround
		|| (pm->cmd.buttons & BUTTON_POWERLEVEL && !VectorLength(pm->ps->velocity))
		&& !(pm->ps->bitFlags & isUnconcious) && !(pm->ps->bitFlags & isDead) && !(pm->ps->bitFlags & isCrashed))){return;}
	if ((pm->ps->bitFlags & isGuiding) && !(pm->ps->bitFlags & (isDead|isUnconcious))) return;
	if(!(pm->ps->bitFlags & usingFlight)){
		if((pm->ps->states & canBallFlip)){
			if(pm->ps->bitFlags & usingJump && pm->cmd.upmove < 0){
				pm->ps->gravity[2] = 3000;
				pm->ps->bitFlags |= usingBallFlip;
				PM_AddEvent(EV_BALLFLIP);
				if(pm->ps->bitFlags & nearGround && pm->ps->velocity[2] < 0){PM_ContinueLegsAnim(ANIM_FLY_DOWN);}
				else{PM_ContinueLegsAnim(ANIM_JUMP_FORWARD);}
			}
			else if(pm->ps->bitFlags & usingJump && pm->ps->bitFlags & usingBallFlip && pm->cmd.upmove == 0){
				pm->ps->gravity[2] = 6000;
				pm->ps->bitFlags &= ~usingBallFlip;
				PM_AddEvent(EV_STOPLOOPINGSOUND);
			}
			if(pm->ps->bitFlags & usingBallFlip){PM_StopDirections();}
		}
	}
	if(pm->ps->timers[tmMeleeIdle] < 0){
		PM_StopDirections();
		pm->cmd.forwardmove = -127;
		pm->ps->timers[tmMeleeIdle] += pml.msec;
		if(pm->ps->timers[tmMeleeIdle] > 0){pm->ps->timers[tmMeleeIdle] = 0;}
	}
	if(pm->ps->bitFlags & usingMelee){
		PM_StopDirections();
		if(pm->ps->powerups[PW_DRIFTING] == 1){pm->cmd.forwardmove = 127;}
		else if(pm->ps->powerups[PW_DRIFTING] == 2){pm->cmd.forwardmove = -127;}
	}
	fmove = pm->cmd.forwardmove;
	smove = pm->cmd.rightmove;
	cmd = pm->cmd;
	scale = PM_CmdScale(&cmd);
	pml.forward[2] = 0;
	pml.right[2] = 0;
	VectorNormalize(pml.forward);
	VectorNormalize(pml.right);
	for(i = 0 ; i < 2 ; i++){
		wishvel[i] = pml.forward[i]*fmove + pml.right[i]*smove;
	}
	wishvel[2] = 0;
	VectorCopy (wishvel, wishdir);
	wishspeed = VectorNormalize(wishdir);
	wishspeed *= scale;
	/* Flight steering already applied the full radial/tangential input.
	 * The flat air acceleration would fight that direction at the pole. */
	if(!PM_DynamicFlightSteering())PM_Accelerate(wishdir,wishspeed,pm_airaccelerate);
	if(pml.groundPlane){
		PM_ClipVelocity(pm->ps->velocity, pml.groundTrace.plane.normal,pm->ps->velocity, OVERCLIP);
	}
	if(pm->waterlevel == 3){
		pm->ps->velocity[2] += 0.7f * pm->ps->gravity[2] * pml.frametime;
	}
	gravity = pm->ps->bitFlags & usingFlight ? qfalse : qtrue;
	traceMask = pm->tracemask;
	if(pm->ps->bitFlags & usingZanzoken){
		if(pm->ps->bitFlags & usingJump){gravity = qtrue;}
		/* Phase through fighters while retaining map collision brushes. */
		pm->tracemask &= ~CONTENTS_BODY;
	}
	PM_LockApproach();
	PM_StepSlideMove(gravity); 
	pm->tracemask = traceMask;
	if(pm->ps->bitFlags & usingMelee){
		PM_StopDirections();
	}
	pm->cmd.forwardmove = backupDrift;
}
/*===================
PM_WalkMove
===================*/
void PM_WalkMove(void){
	int			i;
	vec3_t		wishvel;
	float		fmove, smove;
	vec3_t		wishdir;
	float		wishspeed;
	float		scale;
	usercmd_t	cmd;
	float		accelerate;
	float		vel;
	if(pm->ps->bitFlags & usingFlight){return;}
	if(pm->cmd.buttons & BUTTON_POWERLEVEL && !VectorLength(pm->ps->velocity)){return;}
	if(!pml.onGround || VectorLength(pm->ps->dashDir)){return;}
	fmove = pm->cmd.forwardmove;
	smove = pm->cmd.rightmove;
	cmd = pm->cmd;
	scale = PM_CmdScale(&cmd) * 2.5;
	// set the movementDir so clients can rotate the legs for strafing
	pml.forward[2] = 0;
	pml.right[2] = 0;
	PM_ClipVelocity (pml.forward, pml.groundTrace.plane.normal, pml.forward, OVERCLIP );
	PM_ClipVelocity (pml.right, pml.groundTrace.plane.normal, pml.right, OVERCLIP );
	VectorNormalize (pml.forward);
	VectorNormalize (pml.right);
	for (i = 0 ; i < 3 ; i++){
		wishvel[i] = pml.forward[i]*fmove + pml.right[i]*smove;
	}
	VectorCopy (wishvel, wishdir);
	wishspeed = VectorNormalize(wishdir);
	wishspeed *= scale * ((pm->cmd.buttons & BUTTON_WALKING) ? 0.27f : 0.60f);
	accelerate = pm_accelerate;
	PM_Accelerate (wishdir, wishspeed,accelerate);
	vel = VectorLength(pm->ps->velocity);
	PM_ClipVelocity(pm->ps->velocity, pml.groundTrace.plane.normal,pm->ps->velocity, OVERCLIP );
	VectorNormalize(pm->ps->velocity);
	VectorScale(pm->ps->velocity, vel, pm->ps->velocity);
	if(!pm->ps->velocity[0] && !pm->ps->velocity[1]) {
		return;
	}
	if(pm->waterlevel == 3){
		pm->ps->velocity[2] += 0.7f * pm->ps->gravity[2] * pml.frametime;
	}
	PM_LockApproach();
	PM_StepSlideMove(qfalse);
}
/*=============
PM_DashMove
=============*/
void PM_DashMove(void){
	int			i;
	vec3_t		wishvel;
	vec3_t		wishdir;
	float		fmove,smove;
	float		wishspeed;
	float		scale;
	float		dashAmount;
	float		boostFactor;
	float		accelerate;
	usercmd_t	cmd;
	dashAmount = VectorLength(pm->ps->dashDir);
	if(pm->cmd.buttons & BUTTON_POWERLEVEL && !VectorLength(pm->ps->velocity)){return;}
	if((pml.onGround && !(pm->cmd.buttons & BUTTON_WALKING) && (pm->cmd.forwardmove || pm->cmd.rightmove))){
		pm->cmd.upmove = 0;
		boostFactor = pm->ps->bitFlags & usingBoost ? 4.4 : 1.1;
		if(dashAmount == 0){
			pm->ps->dashDir[0] = 0;
			pm->ps->dashDir[1] = 0;
			if(pm->cmd.forwardmove > 0){
				pm->ps->dashDir[0] = 1;
				pm->cmd.forwardmove = 127;
			}else if(pm->cmd.forwardmove < 0){
				pm->ps->dashDir[0] = -1;
				pm->cmd.forwardmove = -127;
			}
			if(pm->cmd.rightmove > 0){
				pm->ps->dashDir[1] = 1;
				pm->cmd.rightmove = 127;
			}else if(pm->cmd.rightmove < 0){
				pm->ps->dashDir[1] = -1;
				pm->cmd.rightmove = -127;
			}
		}
		cmd = pm->cmd;
		fmove = pm->cmd.forwardmove;
		smove = pm->cmd.rightmove;
		scale = PM_CmdScale(&cmd) * boostFactor * 0.60f;
		pml.forward[2] = 0;
		pml.right[2] = 0;
		VectorNormalize(pml.forward);
		VectorNormalize(pml.right);
		for(i=0;i<2;i++){
			wishvel[i] = pml.forward[i]*fmove + pml.right[i]*smove;
		}
		wishvel[2] = 0;
		VectorCopy (wishvel, wishdir);
		wishspeed = VectorNormalize(wishdir);
		wishspeed *= scale;
		accelerate = pm_dashaccelerate;
		PM_Accelerate(wishdir,wishspeed,accelerate);
		if(pml.groundPlane){
			PM_ClipVelocity(pm->ps->velocity,pml.groundTrace.plane.normal,pm->ps->velocity,OVERCLIP);
		}
		if(pm->waterlevel == 3){
			pm->ps->velocity[2] += 0.7f * pm->ps->gravity[2] * pml.frametime;
		}
		PM_StepSlideMove(qtrue);
	}
	else{	
		PM_StopDash();
	}
}
/*===============
PM_NoclipMove
===============*/
void PM_NoclipMove(void){
	float	speed, drop, friction, control, newspeed;
	int			i;
	vec3_t		wishvel;
	float		fmove, smove;
	vec3_t		wishdir;
	float		wishspeed;
	float		scale;

	pm->ps->viewheight = DEFAULT_VIEWHEIGHT;

	// friction

	speed = VectorLength (pm->ps->velocity);
	if(speed < 1){
		VectorCopy (vec3_origin, pm->ps->velocity);
	}
	else
	{
		drop = 0;

		friction = pm_friction*1.5;	// extra friction
		control = speed < pm_stopspeed ? pm_stopspeed : speed;
		drop += control*friction*pml.frametime;

		// scale the velocity
		newspeed = speed - drop;
		if(newspeed < 0)
			newspeed = 0;
		newspeed /= speed;

		VectorScale (pm->ps->velocity, newspeed, pm->ps->velocity);
	}

	// accelerate
	scale = PM_CmdScale(&pm->cmd );

	fmove = pm->cmd.forwardmove;
	smove = pm->cmd.rightmove;

	for (i=0 ; i<3 ; i++)
		wishvel[i] = pml.forward[i]*fmove + pml.right[i]*smove;
	wishvel[2] += pm->cmd.upmove;

	VectorCopy (wishvel, wishdir);
	wishspeed = VectorNormalize(wishdir);
	wishspeed *= scale;

	PM_Accelerate(wishdir, wishspeed, pm_accelerate );

	// move
	VectorMA (pm->ps->origin, pml.frametime, pm->ps->velocity, pm->ps->origin);
}
/*================
PM_FootstepForSurface
================*/
int PM_FootstepForSurface(void){
	if(pml.groundTrace.surfaceFlags & SURF_NOSTEPS){
		return 0;
	}
	if(pml.groundTrace.surfaceFlags & SURF_METALSTEPS){
		return EV_FOOTSTEP_METAL;
	}
	return EV_FOOTSTEP;
}
/*=================
PM_Land
=================*/
void PM_Land(void){
	float		delta;
	float		dist;
	float		vel, acc;
	float		t;
	float		a, b, c, den;
	pm->ps->legsTimer = TIMER_LAND;
	// calculate the exact velocity on landing
	dist = pm->ps->origin[2] - pml.previous_origin[2];
	vel = pml.previous_velocity[2];
	acc = -pm->ps->gravity[2];

	a = acc / 2;
	b = vel;
	c = -dist;

	den =  b * b - 4 * a * c;
	if(den < 0){
		return;
	}
	t = (-b - sqrt(den)) / (2 * a );

	delta = vel + t * acc;
	delta = delta*delta * 0.0001;
	// reduce falling damage ifthere is standing water
	if(pm->waterlevel == 2){
		delta *= 0.25;
	}
	if(pm->waterlevel == 1){
		delta *= 0.5;
	}

	if(delta < 1){
		return;
	}
	// start footstep cycle over
	pm->ps->bobCycle = 0;
}
/*
=============
PM_CorrectAllSolid
=============
*/
int PM_CorrectAllSolid(trace_t *trace){
	int			i, j, k;
	vec3_t		point;
	// jitter around
	for (i = -1; i <= 1; i++) {
		for (j = -1; j <= 1; j++) {
			for (k = -1; k <= 1; k++) {
				VectorCopy(pm->ps->origin, point);
				point[0] += (float) i;
				point[1] += (float) j;
				point[2] += (float) k;
				pm->trace (trace, point, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask);
				if(!trace->allsolid){
					point[0] = pm->ps->origin[0];
					point[1] = pm->ps->origin[1];
					point[2] = pm->ps->origin[2] - 0.25;

					pm->trace (trace, pm->ps->origin, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask);
					pml.groundTrace = *trace;
					return qtrue;
				}
			}
		}
	}
	PM_NotOnGround();
	return qfalse;
}
/*
=============
PM_GroundTraceMissed

The ground trace didn't hit a surface, so we are in freefall
=============
*/
int PM_CheckDirection(vec3_t direction,qboolean player){
	vec3_t	point;
	trace_t	trace;
	int flags = pm->tracemask &~ CONTENTS_BODY;
	VectorMA(pm->ps->origin,64,direction,point);
	if(player){flags = CONTENTS_BODY;}
	pm->trace(&trace,pm->ps->origin,pm->mins,pm->maxs,point,pm->ps->clientNum,flags);
	if(trace.allsolid && (!PM_CorrectAllSolid(&trace))){return 0;}
	if(trace.fraction == 1.0){
		return 0;
	}
	if(player){return trace.entityNum+1;}
	return 1;
}
void PM_GroundTraceMissed(void){
	trace_t		trace;
	vec3_t		point;
	if(pm->ps->groundEntityNum != ENTITYNUM_NONE){
		VectorCopy(pm->ps->origin, point );
		point[2] -= 64;
		pm->trace (&trace, pm->ps->origin, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask);
		if(trace.fraction == 1.0){
			PM_StopDash();
		}
	}
	PM_NotOnGround();
}
void PM_NotNearGround(void){
	pm->ps->bitFlags &= ~nearGround;
}
void PM_NearGroundTrace(void){
	vec3_t		point;
	trace_t		trace;
	if(pm->ps->bitFlags & atopGround){
		if(pm->ps->timers[tmFall] >= 4000){PM_AddEvent(EV_FALL_FAR);}
		else if(pm->ps->timers[tmFall] >= 2000){PM_AddEvent(EV_FALL_MEDIUM);}
		else if(pm->ps->timers[tmFall] >= 500){PM_AddEvent(EV_FALL_SHORT);}
		pm->ps->timers[tmFall] = 0;
		return;
	}
	pm->ps->timers[tmFall] += pml.msec;
	point[0] = pm->ps->origin[0];
	point[1] = pm->ps->origin[1];
	point[2] = pm->ps->origin[2] - 450.0f;
	pm->trace(&trace,pm->ps->origin,pm->mins,pm->maxs,point,pm->ps->clientNum,pm->tracemask);
	if(trace.allsolid && (!PM_CorrectAllSolid(&trace))){return;}
	if(trace.fraction == 1.0){
		PM_NotNearGround();
		return;
	}
	pm->ps->bitFlags |= nearGround;
}
/*=============
PM_GroundTrace
=============*/
void PM_GroundTrace(void){
	vec3_t		point;
	trace_t		trace;
	if(pm->ps->bitFlags & usingSoar){return;}
	point[0] = pm->ps->origin[0];
	point[1] = pm->ps->origin[1];
	point[2] = pm->ps->origin[2] - 0.75f;
	pm->trace (&trace, pm->ps->origin, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask);
	pml.groundTrace = trace;
	if(trace.allsolid && (!PM_CorrectAllSolid(&trace))){return;}
	// if the trace didn't hit anything, we are in free fall
	if(trace.fraction == 1.0){
		PM_GroundTraceMissed();
		pml.groundPlane = qfalse;
		pml.onGround = qfalse;
		pm->ps->bitFlags &= ~atopGround;
		return;
	}
	if(pm->ps->velocity[2] > 0 && DotProduct(pm->ps->velocity, trace.plane.normal)> 10){
		PM_NotOnGround();
		return;
	}
	if(pm->ps->bitFlags & usingFlight){
		/* An explicit down command (C) is an intentional landing request;
		 * honor it even when diagonal steering tilts the view's up axis. */
		if(pm->cmd.upmove >= 0){
			PM_NotOnGround();
			return;
		} else{
			PM_StopFlight();
			pm->ps->timers[tmZanzoken] = 0;
		}
	}
	// slopes that are too steep will not be considered onground
	if(trace.plane.normal[2] < MIN_WALK_NORMAL){
		PM_NotOnGround();
		pml.groundPlane = qtrue;
		return;
	}
	pml.groundPlane = qtrue;
	pml.onGround = qtrue;
	pm->ps->bitFlags |= atopGround;
	if(pm->ps->groundEntityNum == ENTITYNUM_NONE && (pm->ps->bitFlags & usingJump || pm->ps->bitFlags & usingFlight
		|| pm->ps->bitFlags & usingBallFlip || pm->ps->bitFlags & isUnconcious || pm->ps->bitFlags & isDead)){
		PM_StopFlight();
		PM_Land();
		PM_StopJump();
	}
	pm->ps->groundEntityNum = trace.entityNum;
	pm->ps->pm_flags &= ~PMF_ZANZOKEN_UP_USED;
	// don't reset the z velocity for slopes
	pm->ps->velocity[2] = 0;
	PM_AddTouchEnt(trace.entityNum );
}


/*=============
PM_SetWaterLevel
=============*/
void PM_SetWaterLevel(void){
	vec3_t		point;
	int			cont;
	int			sample1;
	int			sample2;
	pm->waterlevel = 0;
	pm->watertype = 0;
	if(pm->ps->pm_flags & PMF_TIME_WATERJUMP){
		return;
	}

	point[0] = pm->ps->origin[0];
	point[1] = pm->ps->origin[1];
	point[2] = pm->ps->origin[2] + MINS_Z + 1;
	cont = pm->pointcontents(point, pm->ps->clientNum );

	if(cont & MASK_WATER){
		sample2 = pm->ps->viewheight - MINS_Z;
		sample1 = sample2 / 2;

		pm->watertype = cont;
		pm->waterlevel = 1;
		point[2] = pm->ps->origin[2] + MINS_Z + sample1;
		cont = pm->pointcontents (point, pm->ps->clientNum );
		if(cont & MASK_WATER){
			pm->waterlevel = 2;
			point[2] = pm->ps->origin[2] + MINS_Z + sample2;
			cont = pm->pointcontents (point, pm->ps->clientNum );
			if(cont & MASK_WATER ){
				pm->waterlevel = 3;
			}
		}
	}

}
/*==============
PM_SetView
==============*/
void PM_SetView(void){
	pm->mins[0] = -15;
	pm->mins[1] = -15;
	pm->mins[2] = MINS_Z;
	pm->maxs[0] = 15;
	pm->maxs[1] = 15;
	pm->maxs[2] = 32;
	pm->ps->viewheight = DEFAULT_VIEWHEIGHT;
}
/*
================
PM_DamagedIdleAnimation

Chooses one of Ascendant's optional wounded idle states.  The animation
readers transparently map these states to legacy idle animations when a
character does not provide the appended animation.cfg entries.
================
*/
static int PM_DamagedIdleAnimation( qboolean flying ) {
	int maximum;
	int health;

	maximum = pm->ps->powerLevel[plMaximum];
	health = pm->ps->powerLevel[plHealth];

	if ( maximum <= 0 || health <= 0 || health * 100 > maximum * 60 ) {
		return -1;
	}

	if ( flying ) {
		return ANIM_FATIGUE_AIR;
	}

	if ( health * 100 <= maximum * 15 ) {
		return pm->ps->lockedTarget > 0 ? ANIM_FATIGUE_HIGH : ANIM_FATIGUE_HIGH_ALT;
	}

	if ( health * 100 <= maximum * 35 ) {
		return ANIM_FATIGUE_MEDIUM;
	}

	return ANIM_FATIGUE_LOW;
}

/*===============
PM_Footsteps
===============*/
void PM_Footsteps(void){
	float bobmove;
	int	old;
	qboolean footstep;
	if(pm->ps->bitFlags & usingZanzoken || pm->ps->bitFlags & usingJump || pm->ps->bitFlags & usingBallFlip){return;}
	if(pm->ps->bitFlags & keyTierUp || pm->ps->bitFlags & keyTierDown && VectorLength(pm->ps->velocity) <= 5){return;}
	if((pm->ps->bitFlags & usingAlter) && (VectorLength(pm->ps->velocity) <= 5)){
		if(pm->cmd.rightmove < 0){
			PM_ContinueLegsAnim(ANIM_IDLE);
			return;
		}
		if(pm->ps->powerLevel[plCurrent] > 31000){PM_ContinueLegsAnim(ANIM_KI_CHARGE);}
		else{pm->ps->powerLevel[plCurrent] > pm->ps->powerLevel[plFatigue] ? PM_ContinueLegsAnim(ANIM_KI_CHARGE) : PM_ContinueLegsAnim(ANIM_PL_UP);}
		return;
	}
	pm->xyspeed = sqrt(pm->ps->velocity[0] * pm->ps->velocity[0] +  pm->ps->velocity[1] * pm->ps->velocity[1]);
	if(pm->waterlevel > 2 && !(pm->ps->bitFlags & usingFlight)){
		if(pm->cmd.forwardmove > 0){
			PM_ContinueLegsAnim(ANIM_SWIM);
			return;
		}
		else if(!pm->cmd.forwardmove && !pm->cmd.rightmove && !pm->cmd.upmove){
			PM_ContinueLegsAnim(ANIM_SWIM_IDLE);
			return;
		}
	}
	if(pm->ps->bitFlags & usingFlight){
		if(pm->ps->bitFlags & usingSoar || pm->ps->bitFlags & isPreparing){
			pm->ps->bitFlags & usingSoar ? PM_ContinueLegsAnim(ANIM_FLY_FORWARD) : PM_ContinueLegsAnim(ANIM_FLY_START);
			return;
		}

		if((!pm->cmd.forwardmove && !pm->cmd.rightmove) || (pm->cmd.buttons & BUTTON_WALKING )) {
			int	tempAnimIndex;
			int	damagedIdleAnim;
			pm->ps->bobCycle = 0;
			tempAnimIndex = pm->ps->torsoAnim & ~ANIM_TOGGLEBIT;
			damagedIdleAnim = PM_DamagedIdleAnimation( qtrue );
			if((tempAnimIndex >= ANIM_KI_ATTACK1_PREPARE) && (tempAnimIndex <= ANIM_KI_ATTACK6_ALT_FIRE)) {
				tempAnimIndex = tempAnimIndex - ANIM_KI_ATTACK1_PREPARE;
				tempAnimIndex = ANIM_KI_ATTACK1_PREPARE + tempAnimIndex;
				PM_ContinueLegsAnim(tempAnimIndex);
			} else{
				if(pm->cmd.upmove > 0){PM_ContinueLegsAnim(ANIM_FLY_UP);} 
				else if(pm->cmd.upmove < 0){PM_ContinueLegsAnim(ANIM_FLY_DOWN);}
				else if(damagedIdleAnim >= 0){PM_ContinueLegsAnim(damagedIdleAnim);}
				else if(pm->ps->lockedTarget>0){PM_ContinueLegsAnim(ANIM_IDLE_LOCKED);}
				else{PM_ContinueLegsAnim(ANIM_FLY_IDLE);}
			}
			return;
		}
		if(pm->cmd.forwardmove > 0){
			PM_ContinueLegsAnim(ANIM_DASH_FORWARD);
		} else if(pm->cmd.forwardmove < 0){
			PM_ContinueLegsAnim(ANIM_DASH_BACKWARD);
		} else if(pm->cmd.rightmove > 0){
			PM_ContinueLegsAnim(ANIM_DASH_RIGHT);
		} else if(pm->cmd.rightmove < 0){
			PM_ContinueLegsAnim(ANIM_DASH_LEFT);
		}
		return;
	}
	if(!(pm->ps->bitFlags & atopGround)){
		if(pm->ps->timers[tmFall] > 750){
			PM_ContinueLegsAnim(ANIM_FLY_DOWN);
		}
		return;
	}
	if(!pm->cmd.forwardmove && !pm->cmd.rightmove){
		if(pm->xyspeed < 5){
			int	tempAnimIndex;
			int	damagedIdleAnim;
			pm->ps->bobCycle = 0;
			tempAnimIndex = pm->ps->torsoAnim & ~ANIM_TOGGLEBIT;
			damagedIdleAnim = PM_DamagedIdleAnimation( qfalse );
			if((tempAnimIndex >= ANIM_KI_ATTACK1_PREPARE) && (tempAnimIndex <= ANIM_KI_ATTACK6_ALT_FIRE)) {
				tempAnimIndex = tempAnimIndex - ANIM_KI_ATTACK1_PREPARE;
				tempAnimIndex = ANIM_KI_ATTACK1_PREPARE + tempAnimIndex;
				PM_ContinueLegsAnim(tempAnimIndex);
			}
			else if(pm->ps->bitFlags & atopGround){
				if(damagedIdleAnim >= 0){PM_ContinueLegsAnim(damagedIdleAnim);}
				else if(pm->ps->lockedTarget>0){PM_ContinueLegsAnim(ANIM_IDLE_LOCKED);}
				else{PM_ContinueLegsAnim(ANIM_IDLE);}
			}
		}
		return;
	}
	footstep = qfalse;
	if(!(pm->cmd.buttons & BUTTON_WALKING)){
		bobmove = 0.4f;
		if(!pm->ps->running){
			if(pm->cmd.forwardmove < 0) {
				PM_ContinueLegsAnim(ANIM_DASH_BACKWARD);
			} else if(pm->cmd.forwardmove > 0){
				PM_ContinueLegsAnim(ANIM_DASH_FORWARD);
			} else if(pm->cmd.rightmove > 0){
				PM_ContinueLegsAnim(ANIM_DASH_RIGHT);
			} else if(pm->cmd.rightmove < 0){
				PM_ContinueLegsAnim(ANIM_DASH_LEFT);
			}
		}else{
			if(pm->cmd.forwardmove < 0){
				PM_ContinueLegsAnim(ANIM_BACKRUN);
			} else if(pm->cmd.forwardmove > 0){
				PM_ContinueLegsAnim(ANIM_RUN);
			} else if(pm->cmd.rightmove > 0){
				PM_ContinueLegsAnim(ANIM_DASH_RIGHT );
			} else if(pm->cmd.rightmove < 0){
				PM_ContinueLegsAnim(ANIM_DASH_LEFT);
			}
		}
		footstep = qtrue;
	}
	else{
		bobmove = 0.3f;
		if(pm->cmd.forwardmove < 0){
			PM_ContinueLegsAnim(ANIM_BACKWALK );
		}
		else{
			PM_ContinueLegsAnim(ANIM_WALK);
		}
	}
	old = pm->ps->bobCycle;
	pm->ps->bobCycle = (int)(old + bobmove * pml.msec)& 255;
	if(((old + 64)^ (pm->ps->bobCycle + 64)) & 128){
		if(pm->waterlevel == 0){
			if(footstep && !pm->noFootsteps){
				PM_AddEvent(PM_FootstepForSurface());
			}
		} else if(pm->waterlevel == 1){
			PM_AddEvent(EV_FOOTSPLASH );
		} else if(pm->waterlevel == 2){
			PM_AddEvent(EV_SWIM );
		} else if(pm->waterlevel == 3){
		}
	}
}

/*
==============
PM_WaterEvents

Generate sound events for entering and leaving water
==============
*/
void PM_WaterEvents(void){		// FIXME?
/*
	//
	// ifjust entered a water volume at a high velocity, play a sound and effect
	//
	if(!pml.previous_waterlevel && pm->waterlevel && pm->xyspeed > 200) {
		PM_AddEvent(EV_WATER_SPLASH );
	}
*/
	//
	// ifjust entered a water volume, play a sound
	//
	if(!pml.previous_waterlevel && pm->waterlevel) {
		PM_AddEvent(EV_WATER_TOUCH );
	}

	//
	// ifjust completely exited a water volume, play a sound
	//
	if(pml.previous_waterlevel && !pm->waterlevel) {
		PM_AddEvent(EV_WATER_LEAVE );
	}

	//
	// check for head just going under water
	//
	if(pml.previous_waterlevel != 3 && pm->waterlevel == 3) {
		PM_AddEvent(EV_WATER_UNDER );
	}

	//
	// check for head just coming out of water
	//
	if(pml.previous_waterlevel == 3 && pm->waterlevel != 3) {
		PM_AddEvent(EV_WATER_CLEAR );
	}
}


/*
===============
PM_BeginWeaponChange
===============
*/
void PM_BeginWeaponChange(int weapon){
	qboolean charging;
	qboolean usable;
	charging = (pm->ps->weaponstate == WEAPON_CHARGING || pm->ps->weaponstate == WEAPON_ALTCHARGING) ? qtrue : qfalse;
	if(pm->ps->weapon == pm->cmd.weapon){
		return;
	}
	if(weapon==WP_NONE && !charging && pm->ps->weaponstate==WEAPON_READY && pm->ps->weaponTime<=0 && !pm->ps->timers[tmTransform]){
 pm->ps->weapon=WP_NONE;pm->ps->pm_flags|=PMF_ATTACK1_HELD|PMF_ATTACK2_HELD;return;
 }
 if(weapon <= WP_NONE || weapon >= WP_NUM_WEAPONS){
		return;
	}
	if(pm->ps->stats[stMeleeState] || pm->ps->timers[tmTransform] || charging){
		return;
	}
	if(!(pm->ps->stats[stSkills] & (1 << weapon))){
		return;
	}

	if(pm->ps->weaponstate == WEAPON_DROPPING){
		return;
	}
	PM_AddEvent(EV_CHANGE_WEAPON);
	usable = qfalse;
	weapon = pm->cmd.weapon;
	while(!usable){
		if(weapon == 1 && pm->ps->powerups[PW_SKILLS] & USABLE_SKILL1){usable = qtrue;}
		if(weapon == 2 && pm->ps->powerups[PW_SKILLS] & USABLE_SKILL2){usable = qtrue;}
		if(weapon == 3 && pm->ps->powerups[PW_SKILLS] & USABLE_SKILL3){usable = qtrue;}
		if(weapon == 4 && pm->ps->powerups[PW_SKILLS] & USABLE_SKILL4){usable = qtrue;}
		if(weapon == 5 && pm->ps->powerups[PW_SKILLS] & USABLE_SKILL5){usable = qtrue;}
		if(weapon == 6 && pm->ps->powerups[PW_SKILLS] & USABLE_SKILL6){usable = qtrue;}
		if(!usable){
			if(pm->cmd.weapon < pm->ps->weapon){weapon -=1;}
			else if(pm->cmd.weapon > pm->ps->weapon){weapon +=1;}
			else{break;}
			if(weapon > 6){weapon = 1;}
			if(weapon < 1){weapon = 6;}
		}
	}
	pm->ps->weapon = weapon;
	pm->ps->timers[tmAttack1] = 0;
	pm->ps->timers[tmAttack2] = 0;
}

/*==============
PM_TorsoAnimation
==============*/
/* Guard pose belongs to the defender, not to a single locked opponent.
 * Recent contact is replicated/predicted via tmCombatFlow, including attacks
 * arriving from the side or rear. This changes no immunity or damage costs. */
static qboolean PM_CombatGuardPose( playerState_t *ps ) {
	return ps->pm_type == PM_NORMAL && ps->weaponstate == WEAPON_READY
		&& (ps->bitFlags & usingBlock)
		&& ps->timers[tmLockSightLoss] <= 0
		&& ps->timers[tmKnockback] <= 0
		&& ps->timers[tmImpede] <= 0 && ps->timers[tmTransform] == 0
		&& !(ps->bitFlags & (isDead | isUnconcious | isCrashed |
			isStruggling | isTransforming | usingZanzoken | usingSoar | usingWeapon))
		&& ps->powerups[PW_GUARD_CONTACT] > 0;
}

void PM_TorsoAnimation(void){
	if (pm->ps->bitFlags & usingZanzoken) {
		PM_ContinueLegsAnim(ANIM_FLY_IDLE);
		PM_ContinueTorsoAnim(ANIM_FLY_IDLE);
		return;
	}
	if(pm->ps->weaponstate != WEAPON_READY){return;}
	if ( pm->ps->timers[tmKnockback] > 0 ) {
		PM_ContinueLegsAnim(ANIM_KNOCKBACK);
		PM_ContinueTorsoAnim(ANIM_KNOCKBACK);
		return;
	}
	if ( pm->ps->timers[tmParryPose] < 0 ) {
		BG_ApplyParryAnimation(pm->ps);
		return;
	}
	if ( PM_CombatGuardPose(pm->ps) ) {
		PM_ContinueLegsAnim(ANIM_SPEED_MELEE_BLOCK);
		PM_ContinueTorsoAnim(ANIM_SPEED_MELEE_BLOCK);
		return;
	}
	if(pm->ps->timers[tmImpede] || pm->ps->states & isBurning){PM_ContinueLegsAnim(ANIM_STUNNED);}
	if(pm->ps->states & isRiding){PM_ContinueLegsAnim(ANIM_KNOCKBACK);}
	if(pm->ps->bitFlags & usingBlock && (!(pm->ps->bitFlags & usingMelee)
		|| pm->ps->powerups[PW_GUARD_CONTACT] <= 0)){
		if(pm->ps->bitFlags & isStruggling){
			PM_ContinueTorsoAnim(ANIM_PUSH);
			PM_ContinueLegsAnim(ANIM_PUSH);
			return;
		}else{
			PM_ContinueTorsoAnim(ANIM_BLOCK);
			if(!pm->cmd.forwardmove && !pm->cmd.rightmove){
				PM_ContinueLegsAnim(ANIM_BLOCK);
			}
			return;
		}
	}
	switch(pm->ps->legsAnim & ~ANIM_TOGGLEBIT){
	case ANIM_DEATH_AIR_LAND:
		PM_ContinueTorsoAnim(ANIM_DEATH_AIR_LAND);	
		break;
	case ANIM_KNOCKBACK:
		PM_ContinueTorsoAnim(ANIM_KNOCKBACK);
		break;
	case ANIM_KNOCKBACK_HIT_WALL:
		PM_ContinueTorsoAnim(ANIM_KNOCKBACK_HIT_WALL);
		break;
	case ANIM_KNOCKBACK_RECOVER_1:
		PM_ContinueTorsoAnim(ANIM_KNOCKBACK_RECOVER_1);
		break;
	case ANIM_KNOCKBACK_RECOVER_2:
		PM_ContinueTorsoAnim(ANIM_KNOCKBACK_RECOVER_2);
		break;
	case ANIM_STUNNED_MELEE:
		PM_ContinueTorsoAnim(ANIM_STUNNED_MELEE);
		break;
	case ANIM_POWER_MELEE_1_CHARGE:
		PM_ContinueTorsoAnim(ANIM_POWER_MELEE_1_CHARGE);
		break;
	case ANIM_POWER_MELEE_2_CHARGE:
		PM_ContinueTorsoAnim(ANIM_POWER_MELEE_2_CHARGE);
		break;
	case ANIM_POWER_MELEE_3_CHARGE:
		PM_ContinueTorsoAnim(ANIM_POWER_MELEE_3_CHARGE);
		break;
	case ANIM_POWER_MELEE_4_CHARGE:
		PM_ContinueTorsoAnim(ANIM_POWER_MELEE_4_CHARGE);
		break;
	case ANIM_POWER_MELEE_5_CHARGE:
		PM_ContinueTorsoAnim(ANIM_POWER_MELEE_5_CHARGE);
		break;
	case ANIM_POWER_MELEE_6_CHARGE:
		PM_ContinueTorsoAnim(ANIM_POWER_MELEE_6_CHARGE);
		break;
	case ANIM_POWER_MELEE_1_HIT:
		PM_ContinueTorsoAnim(ANIM_POWER_MELEE_1_HIT);
		break;
	case ANIM_POWER_MELEE_2_HIT:
		PM_ContinueTorsoAnim(ANIM_POWER_MELEE_2_HIT);
		break;
	case ANIM_POWER_MELEE_3_HIT:
		PM_ContinueTorsoAnim(ANIM_POWER_MELEE_3_HIT);
		break;
	case ANIM_POWER_MELEE_4_HIT:
		PM_ContinueTorsoAnim(ANIM_POWER_MELEE_4_HIT);
		break;
	case ANIM_POWER_MELEE_5_HIT:
		PM_ContinueTorsoAnim(ANIM_POWER_MELEE_5_HIT);
		break;
	case ANIM_POWER_MELEE_6_HIT:
		PM_ContinueTorsoAnim(ANIM_POWER_MELEE_6_HIT);
		break;
	case ANIM_BREAKER_MELEE_HIT1:
		PM_ContinueTorsoAnim(ANIM_BREAKER_MELEE_HIT1);
		break;
	case ANIM_BREAKER_MELEE_HIT2:
		PM_ContinueTorsoAnim(ANIM_BREAKER_MELEE_HIT2);
		break;
	case ANIM_BREAKER_MELEE_HIT3:
		PM_ContinueTorsoAnim(ANIM_BREAKER_MELEE_HIT3);
		break;
	case ANIM_BREAKER_MELEE_HIT4:
		PM_ContinueTorsoAnim(ANIM_BREAKER_MELEE_HIT4);
		break;
	case ANIM_BREAKER_MELEE_HIT5:
		PM_ContinueTorsoAnim(ANIM_BREAKER_MELEE_HIT5);
		break;
	case ANIM_BREAKER_MELEE_HIT6:
		PM_ContinueTorsoAnim(ANIM_BREAKER_MELEE_HIT6);
		break;
	case ANIM_BREAKER_MELEE_ATTACK1:
		PM_ContinueTorsoAnim(ANIM_BREAKER_MELEE_ATTACK1);
		break;
	case ANIM_BREAKER_MELEE_ATTACK2:
		PM_ContinueTorsoAnim(ANIM_BREAKER_MELEE_ATTACK2);
		break;
	case ANIM_BREAKER_MELEE_ATTACK3:
		PM_ContinueTorsoAnim(ANIM_BREAKER_MELEE_ATTACK3);
		break;
	case ANIM_BREAKER_MELEE_ATTACK4:
		PM_ContinueTorsoAnim(ANIM_BREAKER_MELEE_ATTACK4);
		break;
	case ANIM_BREAKER_MELEE_ATTACK5:
		PM_ContinueTorsoAnim(ANIM_BREAKER_MELEE_ATTACK5);
		break;
	case ANIM_BREAKER_MELEE_ATTACK6:
		PM_ContinueTorsoAnim(ANIM_BREAKER_MELEE_ATTACK6);
		break;
	case ANIM_SPEED_MELEE_DODGE:
		PM_ContinueTorsoAnim(ANIM_SPEED_MELEE_DODGE);
		break;
	case ANIM_SPEED_MELEE_ATTACK:
		PM_ContinueTorsoAnim(ANIM_SPEED_MELEE_ATTACK);
		break;
	case ANIM_SPEED_MELEE_BLOCK:
		PM_ContinueTorsoAnim(ANIM_SPEED_MELEE_BLOCK);
		break;
	case ANIM_SPEED_MELEE_HIT:
		PM_ContinueTorsoAnim(ANIM_SPEED_MELEE_HIT);
		break;
	case ANIM_RUN:
		PM_ContinueTorsoAnim(ANIM_RUN);
		break;
	case ANIM_BACKRUN:
		PM_ContinueTorsoAnim(ANIM_BACKRUN);
		break;
	case ANIM_DASH_FORWARD:
		PM_ContinueTorsoAnim(ANIM_DASH_FORWARD );
		break;
	case ANIM_DASH_BACKWARD:
		PM_ContinueTorsoAnim(ANIM_DASH_BACKWARD );
		break;
	case ANIM_DASH_RIGHT:
		PM_ContinueTorsoAnim(ANIM_DASH_RIGHT );
		break;
	case ANIM_DASH_LEFT:
		PM_ContinueTorsoAnim(ANIM_DASH_LEFT );
		break;
	case ANIM_WALK:
		PM_ContinueTorsoAnim(ANIM_WALK );
		break;
	case ANIM_BACKWALK:
		PM_ContinueTorsoAnim(ANIM_BACKWALK );
		break;
	case ANIM_SWIM_IDLE:
		PM_ContinueTorsoAnim(ANIM_SWIM_IDLE );
		break;
	case ANIM_SWIM:
		PM_ContinueTorsoAnim(ANIM_SWIM );
		break;
	case ANIM_JUMP_UP:
		PM_ContinueTorsoAnim(ANIM_JUMP_UP );
		break;
	case ANIM_JUMP_FORWARD:
		PM_ContinueTorsoAnim(ANIM_JUMP_FORWARD );
		break;
	case ANIM_JUMP_BACK:
		PM_ContinueTorsoAnim(ANIM_JUMP_BACK );
		break;
	case ANIM_LAND_UP:
		PM_ContinueTorsoAnim(ANIM_LAND_UP );
		break;
	case ANIM_LAND_FORWARD:
		PM_ContinueTorsoAnim(ANIM_LAND_FORWARD );
		break;
	case ANIM_LAND_BACK:
		PM_ContinueTorsoAnim(ANIM_LAND_BACK );
		break;
	case ANIM_STUNNED:
		PM_ContinueTorsoAnim(ANIM_STUNNED);
		break;
	case ANIM_PUSH:
		PM_ContinueTorsoAnim(ANIM_PUSH);
		break;
	case ANIM_DEFLECT:
		PM_ContinueTorsoAnim(ANIM_DEFLECT);
		break;
	case ANIM_BLOCK:
		PM_ContinueTorsoAnim(ANIM_BLOCK);
		break;
	case ANIM_KI_CHARGE:
		PM_ContinueTorsoAnim(ANIM_KI_CHARGE );
		break;
	case ANIM_PL_UP:
		PM_ContinueTorsoAnim(ANIM_PL_UP );
		break;
	case ANIM_TRANS_UP:
		PM_ContinueTorsoAnim(ANIM_TRANS_UP);
		break;
	case ANIM_TRANS_BACK:
		PM_ContinueTorsoAnim(ANIM_TRANS_BACK );
		break;
	case ANIM_FLY_IDLE:
		PM_ContinueTorsoAnim(ANIM_FLY_IDLE);
		break;
	case ANIM_FLY_START:
		PM_ContinueTorsoAnim(ANIM_FLY_START);
		break;
	case ANIM_FLY_FORWARD:
		PM_ContinueTorsoAnim(ANIM_FLY_FORWARD );
		break;
	case ANIM_FLY_BACKWARD:
		PM_ContinueTorsoAnim(ANIM_FLY_BACKWARD);
		break;
	case ANIM_FLY_UP:
		PM_ContinueTorsoAnim(ANIM_FLY_UP );
		break;
	case ANIM_FLY_DOWN:
		PM_ContinueTorsoAnim(ANIM_FLY_DOWN);
		break;
	case ANIM_BATTLE_READY_HOVER:
	case ANIM_BATTLE_READY_IDLE:
	case ANIM_FATIGUE_LOW:
	case ANIM_FATIGUE_MEDIUM:
	case ANIM_FATIGUE_HIGH:
	case ANIM_FATIGUE_HIGH_ALT:
	case ANIM_FATIGUE_AIR:
		PM_ContinueTorsoAnim(pm->ps->legsAnim & ~ANIM_TOGGLEBIT);
		break;
	case ANIM_IDLE:
		PM_ContinueTorsoAnim(ANIM_IDLE);
		break;
	case ANIM_FLOOR_RECOVER:
		PM_ContinueTorsoAnim(ANIM_FLOOR_RECOVER);
		break;
	default:
		(pm->ps->lockedTarget>0) ? PM_ContinueTorsoAnim(ANIM_IDLE_LOCKED) : PM_ContinueTorsoAnim(ANIM_IDLE);
		break;
	}
}
/*=============================================*\
    Amazin' Melee (now with 99% more strategy!)
\*=============================================*/
qboolean BG_KiEmissionActive(const playerState_t *ps) {
	return (ps->bitFlags&(usingWeapon|isGuiding)) != 0
		|| ps->weaponstate==WEAPON_FIRING || ps->weaponstate==WEAPON_ALTFIRING
		|| ps->weaponstate==WEAPON_GUIDING || ps->weaponstate==WEAPON_ALTGUIDING;
}

qboolean BG_KiMeleeInterruptible(const playerState_t *ps) {
	return ps->weaponstate == WEAPON_CHARGING || ps->weaponstate == WEAPON_ALTCHARGING
		|| BG_KiEmissionActive(ps);
}

static qboolean PM_CommittedCharge(const playerState_t *ps) {
	return ps->stats[stMeleeState]==stMeleeChargingDown
		|| ps->stats[stMeleeState]==stMeleeDownRelease
		|| ps->stats[stMeleeState]==stMeleeChargingPower
		|| ps->stats[stMeleeState]==stMeleeChargingDirection
		|| ps->stats[stMeleeState]==stMeleeReleaseDirection
		|| (BG_ZCounterNormalStrike(ps) && BG_ZCounterRole(ps)>0)
		|| ps->weaponstate==WEAPON_CHARGING || ps->weaponstate==WEAPON_ALTCHARGING;
}

void PM_StopMelee(void){
	if (BG_DownChargeActive(pm->ps)) {
		BG_UpdateCombatAttackLatches(pm->ps,pmRawAttackButtons,qtrue);
		pm->ps->stats[stMeleeState]=stMeleeInactive;
		pm->ps->timers[tmMeleeCharge]=0;
		pm->ps->timers[tmMeleeIdle]=0;
		pm->ps->timers[tmMeleeBreaker]=pm->ps->timers[tmMeleeBreakerWait]=0;
		pm->ps->bitFlags &= ~usingMelee;
		return;
	}
	if(pm->ps->bitFlags & usingMelee || pm->ps->stats[stMeleeState]){
		if (pm->ps->bitFlags & usingMelee)
			BG_UpdateCombatAttackLatches(pm->ps,pmRawAttackButtons,qtrue);
		pm->ps->stats[stMeleeState] = 0;
		pm->ps->timers[tmMeleeCharge] = 0;
		pm->ps->timers[tmMeleeIdle] = 0;
		pm->ps->timers[tmMeleeBreaker] = 0;
		pm->ps->bitFlags &= ~usingMelee;
		PM_AddEvent(EV_STOPLOOPINGSOUND);
		PM_EndDrift();
		if(pm->ps->lockedPlayer && pm->ps->lockedPlayer->lockedTarget == pm->ps->clientNum+1
			&& !BG_DownChargeActive(pm->ps->lockedPlayer)
			&& !PM_CommittedCharge(pm->ps->lockedPlayer)){
			pm->ps->lockedPlayer->stats[stMeleeState] = 0;
			pm->ps->lockedPlayer->timers[tmMeleeCharge] = 0;
			pm->ps->lockedPlayer->timers[tmMeleeIdle] = 0;
			pm->ps->lockedPlayer->timers[tmMeleeBreaker] = 0;
			pm->ps->lockedPlayer->powerups[PW_DRIFTING] = 0;
			pm->ps->lockedPlayer->bitFlags &= ~usingMelee;
		}
	}
}
void PM_CheckDrift(void){
	if(!pm->ps->lockedPlayer->powerups[PW_DRIFTING] && pm->ps->stats[stMeleeState] == stMeleeUsingSpeed){
		pm->ps->powerups[PW_DRIFTING] = 1;
		pm->ps->lockedPlayer->powerups[PW_DRIFTING] = 2;
	}
}
void PM_EndDrift(void){
	pm->ps->powerups[PW_DRIFTING] = 0;
	if(pm->ps->lockedTarget > 0 && pm->ps->lockedPlayer
		&& pm->ps->lockedPlayer->lockedTarget == pm->ps->clientNum+1){pm->ps->lockedPlayer->powerups[PW_DRIFTING] = 0;}
}
void PM_StopDrift(void){
	if(pm->ps->powerups[PW_DRIFTING] == 1){PM_EndDrift();}
}
void PM_SyncMelee(void){
	pm->ps->timers[tmCombatFlow] = 6000;
	pm->ps->lockedPlayer->timers[tmCombatFlow] = 6000;
	if(pm->ps->lockedPlayer->bitFlags & usingZanzoken || pm->ps->lockedPlayer->bitFlags & usingZanzoken){return;}
	pm->ps->pm_flags |= PMF_ATTACK1_HELD;
	pm->ps->pm_flags |= PMF_ATTACK2_HELD;
	pm->ps->bitFlags |= usingMelee;
	pm->ps->bitFlags |= usingFlight;
	pm->ps->timers[tmUpdateMelee] = 300;
	pm->ps->lockedPlayer->timers[tmUpdateMelee] = 300;
	if((pm->ps->lockedPlayer->bitFlags&(usingWeapon|isGuiding))
		|| PM_CommittedCharge(pm->ps->lockedPlayer)) return;
	pm->ps->lockedPlayer->bitFlags |= usingMelee;
	pm->ps->lockedPlayer->bitFlags |= usingFlight;
	pm->ps->lockedPlayer->weaponstate = WEAPON_READY;
	if(pm->ps->lockedPlayer->lockedTarget == pm->ps->clientNum+1 && pm->ps->lockedPlayer->stats[stMeleeState] == 0){
		pm->ps->lockedPlayer->pm_flags |= PMF_ATTACK1_HELD;
		pm->ps->lockedPlayer->pm_flags |= PMF_ATTACK2_HELD;
	}
}
void PM_MeleeIdle(void){
	pm->ps->timers[tmMeleeIdle] += pml.msec;
	if(pm->ps->timers[tmMeleeIdle] > 1500 && pm->ps->lockedPlayer->timers[tmMeleeIdle] > 1500){
		pm->ps->powerups[PW_DRIFTING] = 2;
		pm->ps->lockedPlayer->powerups[PW_DRIFTING] = 2;
	}
}

/*
 * Keep the server-side attacker identity in sync with melee damage.
 * Energy attacks already fill PERS_ATTACKER in g_usermissile.c, but
 * r1536's melee path writes damage directly into the target playerState.
 */
static int PM_MeleeDamageAmount(int damage) {
#ifndef CGAME
	return (int)G_SparringDamage(pm->ps->lockedPlayer->clientNum,pm->ps->clientNum,damage);
#else
	return damage;
#endif
}

static void PM_RecordMeleeAttacker( float damage ) {
	if ( !pm->ps->lockedPlayer ) {
		return;
	}

	/* A real aerial impact must face the defender toward its own locked
	 * opponent even during freeze, when normal view updates are skipped.
	 * Never redirect a fighter who is engaging a different opponent. */
	if(pm->ps->lockedPlayer->lockedTarget==pm->ps->clientNum+1
		&& !(pm->ps->lockedPlayer->bitFlags & (atopGround|usingSoar|usingZanzoken|isDead|isUnconcious|isCrashed))) {
		vec3_t facing, angles;
		int axis;
		VectorSubtract(pm->ps->origin,pm->ps->lockedPlayer->origin,facing);
		if(VectorLengthSquared(facing)>1) {
			vectoangles(facing,angles);
			for(axis=0;axis<2;axis++) {
				pm->ps->lockedPlayer->delta_angles[axis]+=ANGLE2SHORT(AngleNormalize180(angles[axis]-pm->ps->lockedPlayer->viewangles[axis]));
				pm->ps->lockedPlayer->viewangles[axis]=angles[axis];
			}
		}
	}
#ifndef CGAME
	G_RecordMeleePressure(pm->ps->lockedPlayer->clientNum,pm->ps->clientNum);
#endif
	pm->ps->lockedPlayer->persistant[PERS_ATTACKER] =
		pm->ps->clientNum;
#ifndef CGAME
	ZEQ_AI_RoundsRecordDamageSource(
		pm->ps->lockedPlayer->clientNum, pm->ps->clientNum );
	if(damage>0 && pm->ps->lockedPlayer->timers[tmKnockback]>0) {
		ZEQ_AI_PowerRecordLaunch(pm->ps->lockedPlayer->clientNum,pm->ps->clientNum);
		ZEQ_AI_RecordMeleeLaunch(pm->ps->lockedPlayer->clientNum,pm->ps->clientNum);
	}
#endif
}

/* Every speed impact feeds the defender's reaction, independently of its
 * selected opponent. Do not restart animation on every hit: keep the authored
 * alternating-hands loop flowing while multiple attackers refresh contact. */
static qboolean pmManualEntryRequested;
static qboolean pmEntryButtonHeld;
/* Record the defender's actual reaction in the same command as contact.
 * The latest impact replaces the previous clip, even during hit-stop. */
static void PM_RecordMeleeContact(playerState_t *defender, int hitPose, int duration) {
	if (defender->timers[tmKnockback] || defender->timers[tmParryPose] < 0 ||
		(defender->bitFlags & (isDead | isUnconcious | isCrashed | isStruggling |
			usingZanzoken | usingSoar | isTransforming))) return;
	if ((defender->bitFlags & usingBlock) && defender->powerups[PW_GUARD_CONTACT] >= 0) {
		defender->powerups[PW_GUARD_CONTACT] = duration;
		defender->powerups[PW_MELEE_CONTACT] = 0;
	} else if (!PM_CommittedCharge(defender)) {
		defender->powerups[PW_MELEE_CONTACT] = hitPose * ASC_MELEE_CONTACT_UNIT + duration;
	}
}

/* A neutral secondary still beats a simultaneous neutral primary. */
static qboolean PM_SecondaryClickWins(int reach){
	playerState_t *ps=pm->ps,*enemy=ps->lockedPlayer;
	int damage, enemyState, animation;
	trace_t tr;
	if (!enemy || !ps->lockedPosition || DistanceSquared(ps->origin,*ps->lockedPosition)>reach*reach
		|| ps->timers[tmImpede] || ps->timers[tmFreeze] || ps->weaponstate!=WEAPON_READY
		|| (ps->bitFlags&(usingZanzoken|usingAlter|usingWeapon|isGuiding|usingSoar|isPreparing))
		|| (pm->cmd.buttons&(BUTTON_BLOCK|BUTTON_JUMP|BUTTON_TELEPORT|BUTTON_POWERLEVEL))) return qfalse;
	enemyState=enemy->stats[stMeleeState];
	if ((enemy->bitFlags&(usingBlock|usingZanzoken|isDead|isUnconcious|isCrashed|isStruggling|
			isTransforming|usingWeapon|isGuiding))
		|| (enemy->eFlags&(EF_SPAWN_PROTECTED|EF_TRANSFORM_WAVE)) || BG_TierWindupAura(enemy)
		|| enemyState==stMeleeUsingBlock || enemyState==stMeleeUsingEvade
		|| enemyState==stMeleeDownRelease || enemy->timers[tmKnockback]) return qfalse;
	pm->trace(&tr,ps->origin,NULL,NULL,*ps->lockedPosition,ps->clientNum,MASK_SHOT);
	if (tr.startsolid || (tr.fraction<1 && tr.entityNum!=enemy->clientNum)) return qfalse;
	PM_StopMelee();
	PM_EndDrift();
	enemy->stats[stMeleeState]=stMeleeIdle;
	enemy->timers[tmMeleeCharge]=enemy->timers[tmMeleeBreaker]=enemy->timers[tmMeleeBreakerWait]=0;
	enemy->powerups[PW_DRIFTING]=0;
	enemy->timers[tmMeleeSpeed]=enemy->timers[tmFreeze]=0;
	enemy->bitFlags&=~usingMelee;
	ps->timers[tmFreeze]=380;
	ps->stats[stMeleeState]=stMeleeUsingPower;
	BG_UpdateCombatAttackLatches(ps,pmRawAttackButtons,qtrue);
	pm->cmd.buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
	PM_StopDirections();
	damage=PM_MeleeDamageAmount(ps->powerLevel[plCurrent]*.10f*ps->stats[stMeleeAttack]);
	enemy->powerLevel[plDamageFromMelee]+=damage;
	PM_RecordMeleeAttacker(damage);
	enemy->knockBackDirection=5;
	enemy->powerups[PW_KNOCKBACK_SPEED]=ps->powerLevel[plCurrent]/21.84f+ps->stats[stKnockbackPower];
	enemy->timers[tmKnockback]=5000;
	animation=ps->bitFlags&usingBoost?ANIM_POWER_MELEE_3_HIT:ANIM_POWER_MELEE_1_HIT;
	PM_ForceLegsAnim(animation);
	PM_ForceTorsoAnim(animation);
#ifndef CGAME
	G_RecordChargedLaunch(ps->clientNum,enemy->clientNum);
#endif
	PM_AddEvent(EV_MELEE_KNOCKBACK);
	return qtrue;
}

#include "bg_down_charge.inc"

static int PM_ResolvePowerMelee(int direction,int enemyState,qboolean opener,qboolean paid) {
	playerState_t *ps=pm->ps,*opponent=ps->lockedPlayer;
	qboolean guarded=enemyState==stMeleeUsingBlock;
	qboolean evaded=enemyState==stMeleeUsingEvade;
	qboolean clash=(enemyState==stMeleeChargingPower || enemyState==stMeleeChargingDirection
		|| enemyState==stMeleeReleaseDirection)
		&& (opponent->timers[tmMeleeCharge]>50 || enemyState==stMeleeReleaseDirection)
		&& opponent->lockedTarget==ps->clientNum+1;
	int damage=0;
	ps->timers[tmFreeze]=1000;
	PM_EndDrift();
	if(!paid)ps->powerLevel[plUseFatigue]+=ps->powerLevel[plMaximum]*ASC_CHARGED_MELEE_FATIGUE;
	if(clash){
		opponent->timers[tmMeleeCharge]=opponent->timers[tmMeleeBreaker]=0;
		opponent->stats[stMeleeState]=stMeleeIdle;
		ps->timers[tmMeleeIdle]=opponent->timers[tmMeleeIdle]=-480;
		ps->timers[tmFreeze]=opponent->timers[tmFreeze]=500;
		PM_AddEvent(EV_MELEE_KNOCKBACK);
		return stMeleeIdle;
	}
	if(guarded){
		damage=ps->powerLevel[plCurrent]*.045f*ps->stats[stMeleeAttack];
		PM_RecordMeleeContact(opponent,ANIM_SPEED_MELEE_HIT,300);
	}else if(!evaded){
		damage=ps->powerLevel[plCurrent]*.15f*ps->stats[stMeleeAttack];
		if(!opener)PM_AddEvent(EV_MELEE_KNOCKBACK);
		opponent->knockBackDirection=direction;
		opponent->powerups[PW_KNOCKBACK_SPEED]=ps->powerLevel[plCurrent]/21.84f+ps->stats[stKnockbackPower];
		if(opponent->timers[tmKnockback])opponent->powerups[PW_KNOCKBACK_SPEED]*=2;
		if(ps->bitFlags&usingBoost){
			damage*=1.5f;
			opponent->powerups[PW_KNOCKBACK_SPEED]*=1.8f;
		}
		opponent->timers[tmKnockback]=5000;
		PM_StopMelee();
	}
	ps->powerLevel[plHealthPool]+=damage;
	ps->powerLevel[plMaximumPool]+=damage*.8f;
	if(damage>0){
#ifndef CGAME
		if(!guarded){
			BG_KiReserveEarn(ps);
			G_RecordChargedLaunch(ps->clientNum,opponent->clientNum);
		}
#endif
		PM_RecordMeleeAttacker(damage);
	}
	opponent->powerLevel[plDamageFromMelee]+=PM_MeleeDamageAmount(damage);
	return enemyState;
}

static int PM_DirectionalInput(void) {
	if(pm->cmd.upmove>0)return 1;
	if(pm->cmd.upmove<0)return 2;
	if(pm->cmd.rightmove>0)return 3;
	if(pm->cmd.rightmove<0)return 4;
	return 0;
}

static qboolean PM_DirectionalHeavy(qboolean tookHit) {
	static const int chargePose[]={ANIM_POWER_MELEE_4_CHARGE,ANIM_POWER_MELEE_2_CHARGE,
		ANIM_POWER_MELEE_6_CHARGE,ANIM_POWER_MELEE_5_CHARGE};
	static const int hitPose[]={ANIM_POWER_MELEE_4_HIT,ANIM_POWER_MELEE_2_HIT,
		ANIM_POWER_MELEE_6_HIT,ANIM_POWER_MELEE_5_HIT};
	playerState_t *ps=pm->ps,*enemy=ps->lockedPlayer;
	int state=ps->stats[stMeleeState],direction=PM_DirectionalInput();
	int reach=ps->timers[tmCombatFlow]>0?80:64,pose,cost;
	qboolean active=state==stMeleeChargingDirection || state==stMeleeReleaseDirection;
	qboolean held=(pm->cmd.buttons&BUTTON_ALT_ATTACK)!=0;
	trace_t tr;
	if(!active && (!held || !direction || pm->cmd.weapon!=WP_NONE
		|| BG_DownChargeActive(ps) || (!pmFreshSecondary && state!=stMeleeChargingPower)))return qfalse;
	if(!enemy || !ps->lockedPosition || ps->lockedTarget<=0
		|| DistanceSquared(ps->origin,*ps->lockedPosition)>reach*reach
		|| tookHit || ps->timers[tmLockSightLoss]>0 || ps->timers[tmFreeze]>0
		|| ps->timers[tmImpede]>0 || ps->timers[tmParryPose]<0
		|| ps->weaponstate!=WEAPON_READY || (ps->bitFlags&(usingSoar|usingZanzoken|usingAlter|isStruggling|isTransforming))
		|| (enemy->bitFlags&(isDead|isUnconcious|isCrashed|usingZanzoken|isStruggling|isTransforming))
		|| (enemy->eFlags&(EF_SPAWN_PROTECTED|EF_TRANSFORM_WAVE)) || BG_TierWindupAura(enemy)
		|| (active && (ps->timers[tmMeleeBreaker]!=ps->lockedTarget
			|| ps->timers[tmMeleeBreakerWait]!=enemy->persistant[PERS_SPAWN_COUNT]))) {
		if(active){
			PM_StopMelee();
			ps->timers[tmMeleeBreakerWait]=0;
		}
		return active;
	}
	if(!active){
		state=stMeleeChargingDirection;
		ps->stats[stMeleeState]=state;
		ps->stats[stAnimState]=direction;
		ps->timers[tmMeleeCharge]=0;
		ps->timers[tmMeleeBreaker]=ps->lockedTarget;
		ps->timers[tmMeleeBreakerWait]=enemy->persistant[PERS_SPAWN_COUNT];
		PM_EndDrift();
		PM_StopSoar();
		PM_StopDash();
		ps->bitFlags|=usingMelee;
	}else direction=ps->stats[stAnimState];
	BG_UpdateCombatAttackLatches(ps,pmRawAttackButtons,qtrue);
	pm->cmd.buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK|BUTTON_MELEE_ENTRY|BUTTON_JUMP);
	PM_StopDirections();
	VectorClear(ps->velocity);
	if(state==stMeleeChargingDirection){
		pose=chargePose[direction-1];
		if(held){
			ps->timers[tmMeleeCharge]=(int)Com_Clamp(0,ASC_MELEE_HEAVY_CHARGE_MS,ps->timers[tmMeleeCharge]+pml.msec);
		}else{
			cost=ps->powerLevel[plMaximum]*ASC_CHARGED_MELEE_FATIGUE;
			if(cost<1)cost=1;
			if(ps->timers[tmMeleeCharge]<ASC_MELEE_HEAVY_CHARGE_MS
				|| ps->powerLevel[plFatigue]-ps->powerLevel[plUseFatigue]<cost){
				PM_StopMelee();
				ps->timers[tmMeleeBreakerWait]=0;
				return qtrue;
			}
			ps->powerLevel[plUseFatigue]+=cost;
			ps->stats[stMeleeState]=stMeleeReleaseDirection;
			ps->timers[tmMeleeCharge]=ASC_DIRECTIONAL_IMPACT_MS;
			pose=hitPose[direction-1];
		}
	}else{
		pose=hitPose[direction-1];
		ps->timers[tmMeleeCharge]-=pml.msec;
		if(ps->timers[tmMeleeCharge]<=0){
			int enemyState=enemy->bitFlags&usingBlock?stMeleeUsingBlock:enemy->stats[stMeleeState];
			pm->trace(&tr,ps->origin,NULL,NULL,*ps->lockedPosition,ps->clientNum,MASK_SHOT);
			PM_StopMelee();
			ps->timers[tmMeleeBreakerWait]=0;
			if(!tr.startsolid && (tr.fraction>=1 || tr.entityNum==enemy->clientNum)){
				PM_ResolvePowerMelee(direction,enemyState,qfalse,qtrue);
			}else ps->timers[tmFreeze]=380;
			ps->stats[stMeleeState]=stMeleeUsingPower;
		}
	}
	PM_ContinueLegsAnim(pose);
	PM_ContinueTorsoAnim(pose);
	return qtrue;
}

#define ASC_MELEE_CLICK_WINDOW_MS 120
static qboolean PM_SecondaryMeleeCounter(int state,int enemyState,int reach){
	playerState_t *ps=pm->ps,*enemy=ps->lockedPlayer;
	qboolean pressed=pmFreshSecondary && (pm->cmd.buttons&BUTTON_ALT_ATTACK);
	if(PM_DirectionalInput())return qfalse;
	return enemyState==stMeleeChargingStun && enemy->lockedTarget==ps->clientNum+1
		&& enemy->timers[tmMeleeCharge]<=ASC_MELEE_CLICK_WINDOW_MS
		&& (pressed || (state==stMeleeChargingPower && (pmRawAttackButtons&BUTTON_ALT_ATTACK)
			&& ps->timers[tmMeleeCharge]<=ASC_MELEE_CLICK_WINDOW_MS))
		&& PM_SecondaryClickWins(reach);
}

void PM_Melee(void){
	int meleeCharge,enemyState,state,option,damage,distance,animation,direction,entity;
	int meleeReach;
	qboolean charging,movingForward,idleTime,enemyChanged,enemyDefense,counteringSpeed,mutualSpeed;
	qtime_t realRandom;
	if ( pm->ps->timers[tmParryPose] < 0 ) return;
	if ( pm->ps->timers[tmLockSightLoss] > 0 ) {
		PM_StopMelee();
		return;
	}
	trap_RealTime(&realRandom);
	if(pm->ps->persistant[PERS_TEAM] == TEAM_SPECTATOR || pm->ps->bitFlags & isStruggling || pm->ps->timers[tmMeleeIdle] < 0){return;}
	charging = (pm->ps->weaponstate == WEAPON_CHARGING || pm->ps->weaponstate == WEAPON_ALTCHARGING) ? qtrue : qfalse;
	state = pm->ps->stats[stMeleeState];
	idleTime = qfalse;
	distance = 9000;
	meleeReach = pmManualEntryRequested || pm->ps->timers[tmCombatFlow] > 0 ? 80 : 64;
	pm->ps->timers[tmUpdateMelee] += pml.msec;
	// ===================
	// Setup
	// ===================
	if(pm->ps->lockedTarget > 0 && pm->ps->lockedPlayer && pm->ps->lockedPosition && !charging){
		if(pm->ps->timers[tmUpdateMelee] >= 300){
			pm->ps->timers[tmUpdateMelee] = 0;
			PM_AddEvent(EV_MELEE_CHECK);
		}
		if(pm->ps->bitFlags & usingZanzoken){
			PM_StopMelee();
			return;
		}
		if(pm->ps->lockedPlayer){
			if((pm->ps->lockedPlayer->bitFlags & usingZanzoken)
				|| (pm->ps->lockedPlayer->eFlags & EF_SPAWN_PROTECTED)) {
				PM_StopMelee();
				return;
			}
			if (BG_TierWindupAura(pm->ps->lockedPlayer)
				|| (pm->ps->lockedPlayer->eFlags & EF_TRANSFORM_WAVE)) return;
			distance = Distance(pm->ps->origin,*(pm->ps->lockedPosition));
			/* A legacy heavy may start directly at contact before either
             * fighter entered synchronized melee (notably a beam caster). */
            if(!(pm->ps->bitFlags & usingMelee) && state!=stMeleeChargingPower && state!=stMeleeChargingStun){
                state = stMeleeInactive;
				if(pm->cmd.forwardmove > 0){state = stMeleeAggressing;}
				if(pm->cmd.forwardmove < 0){state = stMeleeDegressing;}
			}
			if(pm->ps->lockedPlayer->bitFlags & (isDead|isUnconcious|isCrashed)){
				PM_StopMelee();
				if (pm->ps->lockedPlayer->bitFlags & (isDead|isUnconcious)) PM_StopLockon();
				return;
			}
			if(state != stMeleeIdle){pm->ps->timers[tmMeleeIdle] = 0;}
			if (distance > meleeReach && state==stMeleeChargingPower) {
				if (pm->cmd.buttons & BUTTON_ALT_ATTACK) {
					pm->ps->timers[tmMeleeCharge] = Com_Clamp(0,ASC_MELEE_HEAVY_CHARGE_MS,pm->ps->timers[tmMeleeCharge]+pml.msec);
				} else PM_StopMelee();
				return;
			}
            if(distance > meleeReach && pm->ps->bitFlags & usingMelee){PM_StopMelee();}
		}
	}
	else{
		PM_StopMelee();
		return;
	}
	damage = 0;
	animation = pm->ps->bitFlags & usingMelee ? ANIM_FLY_IDLE : 0;
	meleeCharge = pm->ps->timers[tmMeleeCharge];
	enemyState = pm->ps->lockedPlayer->stats[stMeleeState];
 if(pm->ps->lockedPlayer->bitFlags&(usingWeapon|isGuiding))enemyState=stMeleeInactive;
 if(pm->ps->lockedPlayer->bitFlags&usingBlock)enemyState=stMeleeUsingBlock;
	if (distance<=meleeReach && PM_SecondaryMeleeCounter(state,enemyState,meleeReach)) return;
	/* A deliberate second tap can interrupt the startup or emission of ki.
	 * Ordinary held forward keeps its existing melee rules. */
	if(pmManualEntryRequested && distance<=meleeReach && !pm->ps->timers[tmFreeze]
		&& BG_KiMeleeInterruptible(pm->ps->lockedPlayer)
		&& !(pm->ps->lockedPlayer->bitFlags&(usingBlock|isStruggling))
		&& enemyState!=stMeleeUsingEvade && enemyState!=stMeleeDegressing) {
		trace_t tr;
		int victim=pm->ps->lockedPlayer->clientNum;
		pm->trace(&tr,pm->ps->origin,NULL,NULL,*pm->ps->lockedPosition,pm->ps->clientNum,MASK_SHOT);
		if(!tr.startsolid && (tr.fraction>=1 || tr.entityNum==victim)){
#ifndef CGAME
			if(!G_InterruptPowerForMeleeHit(victim))return;
#endif
			damage=(pm->ps->powerLevel[plCurrent]*.05f)*pm->ps->stats[stMeleeAttack];
			pm->ps->lockedPlayer->powerLevel[plDamageFromMelee]+=PM_MeleeDamageAmount(damage);
			PM_RecordMeleeAttacker(damage);
			PM_RecordMeleeContact(pm->ps->lockedPlayer,ANIM_BREAKER_MELEE_HIT1,320);
			PM_ForceLegsAnim(ANIM_BREAKER_MELEE_ATTACK1);
			PM_ForceTorsoAnim(ANIM_BREAKER_MELEE_ATTACK1);
			pm->ps->timers[tmFreeze]=220;
			pm->ps->timers[tmCombatFlow]=6000;
			PM_AddEvent(EV_MELEE_BREAKER);
			return;
		}
	}

	/* Light approach/jabs cannot force a charge into a synchronized melee
	 * exchange. Committed heavy inputs still resolve through their hit paths. */
	if (PM_CommittedCharge(pm->ps->lockedPlayer)) {
		if (pmManualEntryRequested && distance<=meleeReach && !pm->ps->timers[tmFreeze]
			&& !BG_KiMeleeInterruptible(pm->ps->lockedPlayer)) {
			damage=(pm->ps->powerLevel[plCurrent]*0.05f)*pm->ps->stats[stMeleeAttack];
			pm->ps->lockedPlayer->powerLevel[plDamageFromMelee]+=PM_MeleeDamageAmount(damage);
			PM_RecordMeleeAttacker(damage);
			PM_ForceTorsoAnim(ANIM_BREAKER_MELEE_ATTACK1);
			pm->ps->timers[tmFreeze]=350;
			PM_AddEvent(EV_MELEE_BREAKER);
			return;
		}
		if (enemyState!=stMeleeChargingPower) {
			if (state!=stMeleeChargingPower && state!=stMeleeStartPower
				&& !(pm->cmd.buttons & BUTTON_ALT_ATTACK)) return;
			/* A stale light breaker must not resolve before the selected heavy. */
			if (pm->ps->timers[tmMeleeBreaker]<0) pm->ps->timers[tmMeleeBreaker]=0;
		}
	}

	enemyDefense = enemyState == stMeleeUsingEvade || enemyState == stMeleeUsingBlock ? qtrue : qfalse;
	// ===================
	// Melee Logic
	// ===================
	/* Reciprocal forward pressure is two independent speed attacks.
	 * The second command may arrive just after the opener on the same tick. */
	mutualSpeed = distance <= meleeReach && !pmManualEntryRequested && pm->cmd.forwardmove > 0
		&& !(pm->cmd.buttons & (BUTTON_ATTACK|BUTTON_ALT_ATTACK|BUTTON_BLOCK))
		&& !(pm->ps->bitFlags & usingBlock) && !pm->ps->timers[tmMeleeBreaker]
		&& pm->ps->lockedPlayer->lockedTarget == pm->ps->clientNum+1
		&& !pm->ps->timers[tmKnockback] && !pm->ps->lockedPlayer->timers[tmKnockback]
		&& !pm->ps->timers[tmImpede] && !pm->ps->lockedPlayer->timers[tmImpede];
	if (mutualSpeed && state==stMeleeStartHit && enemyState==stMeleeStartAttack
		&& pm->ps->timers[tmFreeze]>=2400 && pm->ps->lockedPlayer->timers[tmFreeze]>=900
		&& !(pm->ps->lockedPlayer->pm_flags & PMF_ENTRY_HELD)) {
		pm->ps->timers[tmFreeze]=pm->ps->lockedPlayer->timers[tmFreeze]=0;
		pm->ps->powerups[PW_MELEE_CONTACT]=0;
		enemyState=stMeleeUsingSpeed;
	}
	mutualSpeed = mutualSpeed && (enemyState==stMeleeAggressing || enemyState==stMeleeUsingSpeed);
	/* W's opening hit-stop can still accept its original light-punch counter. */
	counteringSpeed = (enemyState==stMeleeUsingSpeed || enemyState==stMeleeStartAttack)
		&& pm->ps->lockedPlayer->lockedTarget==pm->ps->clientNum+1
		&& (state==stMeleeStartHit || state==stMeleeChargingStun)
		&& !pm->ps->timers[tmImpede]
		&& ((pmFreshPrimary && (pm->cmd.buttons&BUTTON_ATTACK))
			|| state==stMeleeChargingStun || pm->ps->timers[tmMeleeBreaker]<0);
	if(distance <= meleeReach && (!pm->ps->timers[tmFreeze] || counteringSpeed)){
		BG_UpdateCombatAttackLatches(pm->ps,pmRawAttackButtons,qtrue);
		// Preparation
		if(mutualSpeed) PM_EndDrift(); else PM_CheckDrift();
		if(state != stMeleeStartAttack && state != stMeleeUsingSpeed){PM_StopDrift();}
		// Breakers
		if(pm->ps->timers[tmMeleeBreakerWait]){
			pm->ps->timers[tmMeleeBreakerWait] -= pml.msec;
			if(pm->ps->timers[tmMeleeBreakerWait] < 0){pm->ps->timers[tmMeleeBreakerWait] = 0;}
		}
		if(pm->ps->timers[tmMeleeBreaker]){
			damage = (pm->ps->powerLevel[plCurrent] * 0.05) * pm->ps->stats[stMeleeAttack];
			if(pm->ps->timers[tmMeleeBreaker] > 0){
				state = stMeleeUsingChargeBreaker;
				if(enemyState == stMeleeUsingSpeed){
					//PM_AddEvent(EV_MELEE_BREAKER_BACKFIRE);
					pm->ps->timers[tmFreeze] = 950;
					pm->ps->powerLevel[plUseFatigue] = damage;
					state = stMeleeIdle;
				}
				else if(pm->ps->lockedPlayer->timers[tmMeleeBreaker]){
					//PM_AddEvent(EV_MELEE_BREAKER_CLASH);
					PM_AddEvent(EV_MELEE_KNOCKBACK);
					pm->ps->timers[tmFreeze] = 500;
					pm->ps->timers[tmMeleeIdle] = -480;
					pm->ps->lockedPlayer->timers[tmFreeze] = 500;
					pm->ps->lockedPlayer->timers[tmMeleeIdle] = -480;
				}
				else if(enemyState != stMeleeUsingEvade){
					PM_EndDrift();
					PM_AddEvent(EV_MELEE_BREAKER);
					enemyState = stMeleeIdle;
					pm->ps->timers[tmFreeze] = 100;
					pm->ps->powerLevel[plHealthPool] += damage * 0.5;
					pm->ps->powerLevel[plMaximumPool] += damage * 0.3;
					PM_RecordMeleeContact(pm->ps->lockedPlayer, ANIM_BREAKER_MELEE_HIT1 + (int)Com_Clamp(0,5,pm->ps->stats[stAnimState]-1), 350);
					PM_RecordMeleeAttacker(damage);
					pm->ps->lockedPlayer->powerLevel[plDamageFromMelee] += PM_MeleeDamageAmount(damage);
					pm->ps->lockedPlayer->timers[tmFreeze] = 500;
					pm->ps->lockedPlayer->timers[tmMeleeCharge] = 0;
				}
			}
			else{
				state = stMeleeUsingSpeedBreaker;
				if(pm->ps->lockedPlayer->timers[tmMeleeCharge]){
					//PM_AddEvent(EV_MELEE_BREAKER_BACKFIRE);
					pm->ps->timers[tmFreeze] = 300;
					pm->ps->lockedPlayer->timers[tmMeleeCharge] = 1000;
					state = stMeleeIdle;
				}
				else if(pm->ps->lockedPlayer->timers[tmMeleeBreaker]){
					//PM_AddEvent(EV_MELEE_CLASH);
					PM_AddEvent(EV_MELEE_KNOCKBACK);
					pm->ps->timers[tmFreeze] = 500;
					pm->ps->timers[tmMeleeIdle] = -480;
					pm->ps->lockedPlayer->timers[tmFreeze] = 500;
					pm->ps->lockedPlayer->timers[tmMeleeIdle] = -480;
				}
				else if(enemyState == stMeleeUsingBlock){
					PM_RecordMeleeContact(pm->ps->lockedPlayer, ANIM_SPEED_MELEE_HIT, 250);
				}
				else{
					PM_EndDrift();
					PM_AddEvent(EV_MELEE_BREAKER);
					enemyState = stMeleeIdle;
					pm->ps->powerLevel[plHealthPool] += damage * 0.5;
					pm->ps->powerLevel[plMaximumPool] += damage * 0.3;
					PM_RecordMeleeContact(pm->ps->lockedPlayer, ANIM_BREAKER_MELEE_HIT1 + (int)Com_Clamp(0,5,pm->ps->stats[stAnimState]-1), 350);
					PM_RecordMeleeAttacker(damage);
					pm->ps->lockedPlayer->powerLevel[plDamageFromMelee] += PM_MeleeDamageAmount(damage);
					pm->ps->timers[tmFreeze] = 100;
					pm->ps->lockedPlayer->timers[tmFreeze] = 500;
					pm->ps->lockedPlayer->timers[tmMeleeSpeed] = 0;
				}
			}
			pm->ps->timers[tmMeleeBreaker] = 0;
		}
		// Power Melee / Charge Breaker
		else if(state == stMeleeChargingPower || state == stMeleeStartPower || pm->cmd.buttons & BUTTON_ALT_ATTACK){
			if((state == stMeleeChargingPower || state == stMeleeStartPower) && (!(pm->cmd.buttons & BUTTON_ALT_ATTACK) || meleeCharge >= ASC_MELEE_HEAVY_CHARGE_MS)){
				if(meleeCharge >= ASC_MELEE_HEAVY_CHARGE_MS){
					direction=pm->ps->lockedPlayer->knockBackDirection;
					enemyState=PM_ResolvePowerMelee(direction,enemyState,state==stMeleeStartPower,qfalse);
					state = stMeleeUsingPower;
					meleeCharge = 0;
				}
				else if(!pm->ps->timers[tmMeleeBreakerWait]){
					pm->ps->timers[tmMeleeBreaker] = 1;
					pm->ps->timers[tmMeleeBreakerWait] = 500;
					pm->ps->stats[stAnimState] = (Q_random(&realRandom.tm_sec) * 5)+1;
					meleeCharge = 0;
				}
				else{meleeCharge = 0;state=stMeleeIdle;}
			}
			else{
				direction = 5;
				if(pm->cmd.upmove > 0){direction = 1;}
				else if(pm->cmd.upmove < 0){direction = 2;}
				else if(pm->cmd.rightmove > 0){direction = 3;} 
				else if(pm->cmd.rightmove < 0){direction = 4;}
				pm->ps->lockedPlayer->knockBackDirection = direction;
				state = stMeleeChargingPower;
				meleeCharge += pml.msec;
				if(meleeCharge >= ASC_MELEE_HEAVY_CHARGE_MS){meleeCharge = ASC_MELEE_HEAVY_CHARGE_MS;}
			}
		}
		// Stun Melee / Speed Breaker
		else if(state == stMeleeChargingStun || pm->cmd.buttons & BUTTON_ATTACK){
			if(state == stMeleeChargingStun && (!(pm->cmd.buttons & BUTTON_ATTACK) ||  meleeCharge >= 1000)){
				if(!pm->ps->timers[tmMeleeBreakerWait]){
					if (meleeCharge >= 1000)
						pm->ps->powerLevel[plUseFatigue] += pm->ps->powerLevel[plMaximum] * ASC_CHARGED_MELEE_FATIGUE;
					pm->ps->timers[tmMeleeBreaker] = -1;
					pm->ps->timers[tmMeleeBreakerWait] = 500;
					pm->ps->stats[stAnimState] = (Q_random(&realRandom.tm_sec) * 5)+1;
					meleeCharge = 0;
				}
				else{meleeCharge = 0;state=stMeleeIdle;}
			}
			else{
				state = stMeleeChargingStun;
				meleeCharge += pml.msec;
				if(meleeCharge >= 1000){meleeCharge = 1000;}
			}
		}
		// Start / Speed Melee / Evade
		else if(pm->cmd.forwardmove){
			if(pm->cmd.forwardmove > 0){
				meleeCharge = 0;
				// Start Sequence
				/* Contact with an already launched rival keeps the legacy W
				 * follow-up. Combat-flow entry rules must not turn it into speed
				 * melee; range, teleport, freeze and defense gates still apply. */
				if(pm->ps->lockedPlayer->timers[tmKnockback]>0
					&& (pm->ps->lockedPlayer->bitFlags & usingBlock)) {
					/* Guard may survive a launch. It can reject the automatic
					 * follow-up, but must never refresh a first-hit freeze that
					 * pins both fighters indefinitely while W stays held. */
					state=stMeleeIdle;PM_StopDrift();
				}
				else if(!mutualSpeed && (pmManualEntryRequested || pm->ps->lockedPlayer->timers[tmKnockback] > 0 || (!(pm->ps->bitFlags & usingMelee) && !(pm->ps->lockedPlayer->bitFlags & usingMelee) &&
					pm->ps->timers[tmCombatFlow] <= 0 && pm->ps->lockedPlayer->timers[tmCombatFlow] <= 0 &&
					!(pm->ps->bitFlags & isStruggling) && !(pm->ps->lockedPlayer->bitFlags & isStruggling)))){
					state = stMeleeStartAttack;
					pm->ps->timers[tmFreeze] = 1000;
					pm->ps->lockedPlayer->timers[tmFreeze] = 1000;
					PM_SyncMelee();
					/* Knockback owns the victim's motion. Its stored aggression/
					 * retreat state can predate the launch and must not turn W
					 * contact into another first-hit freeze every time it expires.
					 * Keep a real guard authoritative, but reach the downward
					 * continuation below before considering stale movement. */
					if(enemyState == stMeleeAggressing
						&& pm->ps->lockedPlayer->timers[tmKnockback] <= 0){
						pm->ps->powerups[PW_DRIFTING] = 0;
						pm->ps->lockedPlayer->powerups[PW_DRIFTING] = 0;
						PM_AddEvent(EV_MELEE_BREAKER);
						enemyState = stMeleeStartAttack;
					}
					else if((pm->ps->lockedPlayer->bitFlags & usingBlock)
						|| (enemyState == stMeleeDegressing
							&& pm->ps->lockedPlayer->timers[tmKnockback] <= 0)){
						pm->ps->powerups[PW_DRIFTING] = 1;
						pm->ps->lockedPlayer->powerups[PW_DRIFTING] = 2;
						enemyState = stMeleeStartDodge;
						if (pm->ps->lockedPlayer->bitFlags & usingBlock)
							PM_RecordMeleeContact(pm->ps->lockedPlayer, ANIM_BREAKER_MELEE_HIT1, 320);
						PM_AddEvent(EV_MELEE_BREAKER);
						pm->ps->powerLevel[plUseFatigue] = pm->ps->powerLevel[plMaximum] * 0.10;
					}
					else{
						if(pm->ps->lockedPlayer->timers[tmKnockback]){
							state = stMeleeChargingPower;
							meleeCharge = 750;
							pm->ps->timers[tmFreeze] = 300;
							pm->ps->lockedPlayer->timers[tmFreeze] = 300;
							pm->ps->lockedPlayer->knockBackDirection = 2;
						}
						else if(pm->ps->timers[tmBoost] > 2500){
							state = stMeleeStartPower;
							enemyState = stMeleeStartHit;
							meleeCharge = 750;
							pm->ps->timers[tmFreeze] = 1000;
							pm->ps->lockedPlayer->timers[tmFreeze] = 1000;
							pm->ps->lockedPlayer->knockBackDirection = 5;
							PM_AddEvent(EV_MELEE_KNOCKBACK);
						}
						else{
							pm->ps->powerups[PW_DRIFTING] = 1;
							pm->ps->lockedPlayer->powerups[PW_DRIFTING] = 2;
							if(pm->ps->timers[tmBoost]){
								pm->ps->powerups[PW_DRIFTING] = 1;
								pm->ps->lockedPlayer->powerups[PW_DRIFTING] = 2;
								pm->ps->timers[tmFreeze] = 0;
								pm->ps->lockedPlayer->timers[tmFreeze] = 0;
								state = stMeleeUsingSpeed;
							}
							else{
								pm->ps->lockedPlayer->timers[tmFreeze] = 2500;
								enemyState = stMeleeStartHit;
#ifndef CGAME
								G_RecordMeleePressure(pm->ps->lockedPlayer->clientNum,pm->ps->clientNum);
#endif
								PM_RecordMeleeContact(pm->ps->lockedPlayer, ANIM_BREAKER_MELEE_HIT1, 400);
								PM_AddEvent(EV_MELEE_KNOCKBACK);
							}
						}
					}
				}
				// Speed Melee
				else{
					if (mutualSpeed && pm->ps->powerups[PW_MELEE_CONTACT]/ASC_MELEE_CONTACT_UNIT==ANIM_SPEED_MELEE_HIT)
						pm->ps->powerups[PW_MELEE_CONTACT]=0;
					pm->ps->bitFlags |= usingMelee | usingFlight;
					pm->ps->timers[tmCombatFlow] = 6000;
					pm->ps->lockedPlayer->timers[tmCombatFlow] = 6000;
					damage = (pm->ps->powerLevel[plFatigue] * 0.013) * pm->ps->stats[stMeleeAttack];
					if(pm->ps->powerups[PW_DRIFTING]==1){damage *= 1.2;}
					if(pm->ps->bitFlags & usingBoost){damage *= 1.5;}
					pm->ps->timers[tmMeleeSpeed] += pml.msec;
					if(pm->ps->timers[tmMeleeSpeed] >= 100){
						if(enemyState == stMeleeUsingBlock || (pm->ps->lockedPlayer->bitFlags & usingBlock)){damage *= 0.2;}
						if(enemyState == stMeleeUsingEvade){
							playerState_t *defender = pm->ps->lockedPlayer;
							int recovery = (int)(damage * 0.15f);
							int missing = defender->powerLevel[plMaximum] - defender->powerLevel[plFatigue];
							pm->ps->powerLevel[plUseFatigue] += damage * 0.5;
							if (recovery > 0 && missing > 0)
								defender->powerLevel[plFatigue] += recovery < missing ? recovery : missing;
							damage = 0;
						}
						if (enemyState != stMeleeUsingEvade) {
							if (!mutualSpeed) PM_RecordMeleeContact(pm->ps->lockedPlayer, ANIM_SPEED_MELEE_HIT, 160);
							PM_AddEvent(EV_MELEE_SPEED);
						}
						if(pm->ps->lockedPlayer->powerLevel[plHealth] > damage){
							pm->ps->powerLevel[plHealthPool] += damage * 0.7;
							pm->ps->powerLevel[plMaximumPool] += damage * 0.5;
							if ( damage > 0 ) {
								PM_RecordMeleeAttacker(damage);
							}
							pm->ps->lockedPlayer->powerLevel[plDamageFromMelee] += PM_MeleeDamageAmount(damage);
						}
						else{
							pm->ps->lockedPlayer->powerLevel[plUseFatigue] += damage;
						}
						pm->ps->timers[tmMeleeSpeed] -= 100;
					}
					state = stMeleeUsingSpeed;
				}
			}
			// Evade
			else{
				if((pm->ps->lockedPlayer->timers[tmFreeze]>0 && enemyState!=stMeleeUsingSpeed
					&& enemyState!=stMeleeChargingPower) || enemyDefense){PM_StopMelee();}
				else{state = stMeleeUsingEvade;}
				PM_MeleeIdle();
			}
		}
		// Blocking
		else if(pm->ps->bitFlags & usingBlock){
			meleeCharge = 0;
			state = stMeleeUsingBlock;
			PM_MeleeIdle();
			if(enemyDefense){PM_StopMelee();}
		}
		else{
			meleeCharge = 0;
			state = stMeleeIdle;
			PM_MeleeIdle();
		}
	}
	// ===========================
	// Melee Animations / Events
	// ===========================
	enemyChanged = pm->ps->lockedPlayer->stats[stMeleeState] == enemyState ? qfalse : qtrue;
	if(pm->ps->lockedPlayer->lockedTarget != pm->ps->clientNum + 1 && !enemyChanged){enemyState = -1;}
	if((pm->ps->lockedPlayer->timers[tmKnockback] || pm->ps->lockedPlayer->timers[tmFreeze]) && !enemyChanged){enemyState = -1;}
	if(state){
		if(state == stMeleeStartAttack){animation = ANIM_BREAKER_MELEE_ATTACK1;}
		if(state == stMeleeStartHit){animation = ANIM_BREAKER_MELEE_HIT1;}
		if(state == stMeleeStartDodge){animation = ANIM_BLOCK;}
		if(state == stMeleeUsingSpeed || enemyState == stMeleeUsingSpeed){	
			if(state == stMeleeUsingSpeed){
				animation = ANIM_SPEED_MELEE_ATTACK;
			}
			else{		
				if(state == stMeleeUsingBlock){animation = ANIM_SPEED_MELEE_BLOCK;}
				else if(state == stMeleeUsingEvade){
					animation = ANIM_SPEED_MELEE_DODGE;
					PM_AddEvent(EV_MELEE_MISS);
				}
				else if(state != stMeleeChargingPower && state != stMeleeChargingStun){animation = ANIM_SPEED_MELEE_HIT;}
			}
		}
		if(state == stMeleeUsingPower || state == stMeleeStartPower || enemyState == stMeleeUsingPower || enemyState == stMeleeStartPower){
			if(state == stMeleeUsingPower || state == stMeleeStartPower){
				direction = pm->ps->lockedPlayer->knockBackDirection;
				if(direction == 1){animation = ANIM_POWER_MELEE_4_HIT;}
				else if(direction == 2){animation = ANIM_POWER_MELEE_2_HIT;}
				else if(direction == 3){animation = ANIM_POWER_MELEE_6_HIT;}
				else if(direction == 4){animation = ANIM_POWER_MELEE_5_HIT;}
				else if(pm->ps->bitFlags & usingBoost && state != stMeleeStartPower){animation = ANIM_POWER_MELEE_3_HIT;}
				else{animation = ANIM_POWER_MELEE_1_HIT;}
			}
			else{
				if(state == stMeleeUsingBlock){animation = ANIM_BLOCK;}
				if(state == stMeleeStartPower){animation = ANIM_BREAKER_MELEE_HIT1;}
			}
		}
		if(state == stMeleeUsingStun  || enemyState == stMeleeUsingStun){
			if(state == stMeleeUsingStun){
				animation = ANIM_POWER_MELEE_3_HIT;
			}
			else{
				if(state == stMeleeUsingBlock){animation = ANIM_BLOCK;}
				else{animation = ANIM_STUNNED_MELEE;}
			}
		}
		if(state == stMeleeChargingPower){
			direction = pm->ps->lockedPlayer->knockBackDirection;
			if(direction == 1){animation = ANIM_POWER_MELEE_4_CHARGE;}
			else if(direction == 2){animation = ANIM_POWER_MELEE_2_CHARGE;}
			else if(direction == 3){animation = ANIM_POWER_MELEE_6_CHARGE;}
			else if(direction == 4){animation = ANIM_POWER_MELEE_5_CHARGE;}
			else if(pm->ps->bitFlags & usingBoost){animation = ANIM_POWER_MELEE_3_CHARGE;}
			else{animation = ANIM_POWER_MELEE_1_CHARGE;}
		}
		if(state == stMeleeChargingStun){
			animation = ANIM_POWER_MELEE_1_CHARGE;
		}
		if(state == stMeleeUsingSpeedBreaker || enemyState == stMeleeUsingSpeedBreaker || state == stMeleeUsingChargeBreaker || enemyState == stMeleeUsingChargeBreaker){
			int breaker = pm->ps->stats[stAnimState];
			int enemyBreaker = pm->ps->lockedPlayer->stats[stAnimState];
			if(state == stMeleeUsingSpeedBreaker || state == stMeleeUsingChargeBreaker){
				if(breaker == 1){animation = ANIM_BREAKER_MELEE_ATTACK1;}
				else if(breaker == 2){animation = ANIM_BREAKER_MELEE_ATTACK2;}
				else if(breaker == 3){animation = ANIM_BREAKER_MELEE_ATTACK3;}
				else if(breaker == 4){animation = ANIM_BREAKER_MELEE_ATTACK4;}
				else if(breaker == 5){animation = ANIM_BREAKER_MELEE_ATTACK5;}
				else if(breaker == 6){animation = ANIM_BREAKER_MELEE_ATTACK6;}
			}
			else{
				if(enemyBreaker == 1){animation = ANIM_BREAKER_MELEE_HIT1;}
				else if(enemyBreaker == 2){animation = ANIM_BREAKER_MELEE_HIT2;}
				else if(enemyBreaker == 3){animation = ANIM_BREAKER_MELEE_HIT3;}
				else if(enemyBreaker == 4){animation = ANIM_BREAKER_MELEE_HIT4;}
				else if(enemyBreaker == 5){animation = ANIM_BREAKER_MELEE_HIT5;}
				else if(enemyBreaker == 6){animation = ANIM_BREAKER_MELEE_HIT6;}
			}
		}
	}
	if(animation){PM_ContinueLegsAnim(animation);}
	/* Defense input owns the defender's pose, even if another attacker changed
	 * the selected opponent's melee state earlier in this server frame. */
	if ( distance <= meleeReach && pm->ps->timers[tmCombatFlow] > 0
		&& !pm->ps->timers[tmFreeze] && !pm->ps->timers[tmKnockback]
		&& !(pm->cmd.buttons & (BUTTON_ATTACK | BUTTON_ALT_ATTACK))
		&& pm->ps->powerups[PW_GUARD_CONTACT] > 0 ) {
		if ( pm->ps->bitFlags & usingBlock ) {
			state = stMeleeUsingBlock;
			PM_ContinueLegsAnim(ANIM_SPEED_MELEE_BLOCK);
			PM_ContinueTorsoAnim(ANIM_SPEED_MELEE_BLOCK);
		} else if ( pm->cmd.forwardmove < 0 ) {
			state = stMeleeUsingEvade;
			PM_ContinueLegsAnim(ANIM_SPEED_MELEE_DODGE);
			PM_ContinueTorsoAnim(ANIM_SPEED_MELEE_DODGE);
		}
	}
	/* Back defends while a speed exchange is in reach. */
	if (distance <= meleeReach && state == stMeleeUsingEvade
		&& enemyState == stMeleeUsingSpeed && pm->cmd.forwardmove < 0) {
		pm->ps->bitFlags |= usingMelee | usingFlight;
		pm->cmd.forwardmove = 0;
	}
	if(enemyState != -1){pm->ps->lockedPlayer->stats[stMeleeState] = enemyState;}
	pm->ps->stats[stMeleeState] = state;
	pm->ps->timers[tmMeleeCharge] = meleeCharge;
	if(distance <= meleeReach){pm->cmd.rightmove = 0;}
}
/*==============
PM_Weapon
Generates weapon events and modifes the weapon counter
==============*/
static void PM_StartReserveCharge( int flags, int attackTimer ) {
	if (pm->ps->weapon > 2 && (flags & WPF_KI_RESERVE)
		&& pm->ps->powerLevel[plKiReserve] >= ASC_KI_RESERVE_MAX) {
		pm->ps->powerLevel[plKiReserveWindup] = 1;
		pm->ps->timers[attackTimer] = 0;
	}
}

static int PM_ChargeInterval( int normalInterval ) {
	if (!pm->ps->powerLevel[plKiReserveWindup]) return normalInterval;
	if (pm->ps->powerLevel[plKiReserveWindup] < ASC_KI_RESERVE_MIN_MS)
		pm->ps->powerLevel[plKiReserveWindup] += pml.msec;
	return normalInterval > 0 ? 1 + (normalInterval - 1) / ASC_KI_RESERVE_DIVISOR : 1;
}

void PM_WeaponRelease(void){
	if(pm->ps->bitFlags & isStruggling){return;}
	pm->ps->powerLevel[plKiReserveWindup] = 0;
	if(pm->ps->bitFlags & isGuiding){
		PM_AddEvent(EV_DETONATE_WEAPON);
		pm->ps->bitFlags &= ~isGuiding;
	}
	pm->ps->weaponstate = WEAPON_READY;
	pm->ps->stats[stChargePercentPrimary] = 0;
	pm->ps->stats[stChargePercentSecondary] = 0;
}
#define ASC_POWER_MIN_RANGE 96.0f
static qboolean PM_ClosePowerContact(void) {
	return BG_HasPowerContact(pm->ps,ASC_POWER_MIN_RANGE);
}

void PM_Weapon(void){
	int	*weaponInfo;
	int	*alt_weaponInfo;
	int chargeRate, chargeInterval;
	int costPrimary,costSecondary;
	float energyScale;
 /* Mode selection never fires a held charge; already-emitted powers
  * finish normally. No extra action or protocol field is needed. */
 if(pm->ps->bitFlags&usingZanzoken || pm->ps->persistant[PERS_TEAM]==TEAM_SPECTATOR)return;
 if (pm->ps->weaponstate != WEAPON_CHARGING && pm->ps->weaponstate != WEAPON_ALTCHARGING)
	pm->ps->powerLevel[plKiReserveWindup] = 0;
 if(!(pm->ps->bitFlags&(isStruggling|isTransforming|isGuiding)) && pm->ps->timers[tmTransform]==0){
  if(pm->cmd.weapon==WP_NONE && (pm->ps->weaponstate==WEAPON_CHARGING||pm->ps->weaponstate==WEAPON_ALTCHARGING)){
   PM_WeaponRelease();pm->ps->weaponTime=0;
  }
  if(pm->ps->weaponstate==WEAPON_READY&&pm->ps->weaponTime<=0&&(pm->cmd.weapon==WP_NONE||pm->ps->weapon==WP_NONE)){
   int old=pm->ps->weapon;PM_BeginWeaponChange(pm->cmd.weapon);
   if(old!=pm->ps->weapon)pm->ps->pm_flags|=PMF_ATTACK1_HELD|PMF_ATTACK2_HELD;
  }
 }
	/* Visual search frees aim; it must not freeze the weapon state machine.
	 * Charging/release/cancel still follow the actual attack button. */
	if(pm->ps->weaponstate != WEAPON_GUIDING){pm->ps->bitFlags &= ~isGuiding;}
	if(pm->ps->persistant[PERS_TEAM] == TEAM_SPECTATOR){return;}
	if(pm->ps->bitFlags & isStruggling || pm->ps->bitFlags & usingSoar
		|| pm->ps->bitFlags & isPreparing || pm->ps->timers[tmTransform] > 1 || pm->ps->bitFlags & usingMelee){
		if(pm->ps->timers[tmTransform] > 1 || pm->ps->bitFlags & usingMelee){PM_WeaponRelease();}
		return;
	}
	if(pm->ps->bitFlags & isStruggling){return;}
	if(pm->ps->weapon == WP_NONE || pm->ps->bitFlags & usingMelee){
		PM_WeaponRelease();
		return;
	}
	if(pm->ps->pm_flags & PMF_ATTACK1_HELD){
		pm->cmd.buttons &= ~BUTTON_ATTACK;
	}
	if(pm->ps->pm_flags & PMF_ATTACK2_HELD){
		pm->cmd.buttons &= ~BUTTON_ALT_ATTACK;
	}
	// A charge already in progress may still fire at contact.
	if (pm->ps->weaponstate == WEAPON_READY || pm->ps->weaponstate == WEAPON_COOLING
		|| pm->ps->weaponstate == WEAPON_DROPPING || pm->ps->weaponstate == WEAPON_RAISING) {
		int attacks=pm->cmd.buttons & (BUTTON_ATTACK|BUTTON_ALT_ATTACK);
		if (attacks && PM_ClosePowerContact()) {
			if(attacks&BUTTON_ATTACK)pm->ps->pm_flags|=PMF_ATTACK1_HELD;
			if(attacks&BUTTON_ALT_ATTACK)pm->ps->pm_flags|=PMF_ATTACK2_HELD;
			pm->cmd.buttons&=~attacks;
		}
	}
	// Retrieve our weapon's settings
	weaponInfo = pm->ps->currentSkill;
	if(weaponInfo[WPSTAT_BITFLAGS] & WPF_ALTWEAPONPRESENT){
		alt_weaponInfo = &weaponInfo[WPSTAT_ALT_POWERLEVELCOST];
	} else{
		alt_weaponInfo = weaponInfo;	 // Keep both sets the same.
		if(pm->cmd.buttons & BUTTON_ALT_ATTACK) {	// ifwe have no altfire,
			pm->cmd.buttons &= ~BUTTON_ALT_ATTACK;	// override ALT_ATTACK to ATTACK.
			pm->cmd.buttons |= BUTTON_ATTACK;
		}
	}
	if(weaponInfo[WPSTAT_NUMCHECK] != pm->ps->weapon){return;}
	costPrimary = weaponInfo[WPSTAT_POWERLEVELCOST];
	costSecondary = alt_weaponInfo[WPSTAT_POWERLEVELCOST];
	energyScale = (float)pm->ps->powerLevel[plCurrent] / (float)pm->ps->powerLevel[plMaximum];
	switch(pm->ps->weaponstate){
	case WEAPON_READY:
	case WEAPON_DROPPING:
	case WEAPON_RAISING:
	case WEAPON_COOLING:
		pm->ps->timers[tmAttackLife] = 0;
		if(pm->ps->weaponTime > 0){
			pm->ps->weaponTime -= pml.msec;
		}

		if(pm->ps->weaponTime > 0){
			break;
		} else{
			pm->ps->weaponTime = 0;
			pm->ps->weaponstate = WEAPON_READY;
		}
		if(pm->ps->weapon == pm->cmd.weapon){
			if(pm->cmd.buttons & BUTTON_ATTACK) {
				if(weaponInfo[WPSTAT_BITFLAGS] & WPF_NEEDSCHARGE){
					pm->ps->weaponstate = WEAPON_CHARGING;
					PM_StartReserveCharge(weaponInfo[WPSTAT_BITFLAGS], tmAttack1);
					PM_StartTorsoAnim(ANIM_KI_ATTACK1_PREPARE + (pm->ps->weapon - 1) * 2 );
					break;
				}
				pm->ps->stats[stChargePercentPrimary] = 100;
				pm->ps->powerLevel[plUseFatigue] += costPrimary * pm->ps->baseStats[stEnergyAttackCost] * energyScale;
				if(weaponInfo[WPSTAT_BITFLAGS] & WPF_CONTINUOUS){
					PM_AddEvent(EV_FIRE_WEAPON );
					pm->ps->weaponstate = WEAPON_FIRING;
				} else{
					BG_AddPredictableEventToPlayerstate(EV_FIRE_WEAPON, pm->ps->powerLevel[plKiReserveWindup] != 0, pm->ps);
					pm->ps->weaponstate = WEAPON_COOLING;
					pm->ps->weaponTime += weaponInfo[WPSTAT_COOLTIME];
				}
				PM_StartTorsoAnim(ANIM_KI_ATTACK1_FIRE + (pm->ps->weapon - 1) * 2 );
				break;
			}
			if(pm->cmd.buttons & BUTTON_ALT_ATTACK){
				if(alt_weaponInfo[WPSTAT_BITFLAGS] & WPF_NEEDSCHARGE){
					pm->ps->weaponstate = WEAPON_ALTCHARGING;
					PM_StartReserveCharge(alt_weaponInfo[WPSTAT_BITFLAGS], tmAttack2);
					PM_StartTorsoAnim(ANIM_KI_ATTACK1_ALT_PREPARE + (pm->ps->weapon - 1) * 2 );
					break;
				}
				pm->ps->stats[stChargePercentSecondary] = 100;
				pm->ps->powerLevel[plUseFatigue] += costSecondary * pm->ps->baseStats[stEnergyAttackCost] * energyScale;
				if(alt_weaponInfo[WPSTAT_BITFLAGS] & WPF_CONTINUOUS){
					pm->ps->weaponstate = WEAPON_ALTFIRING;
					BG_AddPredictableEventToPlayerstate(EV_ALTFIRE_WEAPON, pm->ps->powerLevel[plKiReserveWindup] != 0, pm->ps);
				} else{
					pm->ps->weaponstate = WEAPON_COOLING;
					pm->ps->weaponTime += alt_weaponInfo[WPSTAT_COOLTIME];
					BG_AddPredictableEventToPlayerstate(EV_ALTFIRE_WEAPON, pm->ps->powerLevel[plKiReserveWindup] != 0, pm->ps);
				}
				PM_StartTorsoAnim(ANIM_KI_ATTACK1_ALT_FIRE + (pm->ps->weapon - 1) * 2 );
				break;
			}
		}
		else{
			PM_BeginWeaponChange(pm->cmd.weapon);
		}
		break;
	case WEAPON_GUIDING:
		if(pm->cmd.buttons & BUTTON_ATTACK && !(pm->ps->bitFlags & isStruggling) &&	pm->ps->timers[tmAttackLife] > 2000){
			PM_AddEvent(EV_DETONATE_WEAPON);
			pm->ps->weaponTime += weaponInfo[WPSTAT_COOLTIME];
			PM_StartTorsoAnim(ANIM_IDLE);
		}
		pm->ps->timers[tmAttackLife] += pml.msec;
		pm->ps->timers[tmImpede] = 100;
		break;
	case WEAPON_ALTGUIDING:
		if(pm->cmd.buttons & BUTTON_ALT_ATTACK && !(pm->ps->bitFlags & isStruggling) &&	pm->ps->timers[tmAttackLife] > 2000){
			PM_AddEvent(EV_DETONATE_WEAPON);
			pm->ps->weaponTime += alt_weaponInfo[WPSTAT_COOLTIME];
			PM_StartTorsoAnim(ANIM_IDLE);
		}
		pm->ps->timers[tmAttackLife] += pml.msec;
		pm->ps->timers[tmImpede] = 100;
		break;
	case WEAPON_CHARGING:
		chargeRate = (pm->ps->bitFlags & usingBoost) ? 2 : 1;
		pm->ps->timers[tmAttack1] += pml.msec;
		pm->ps->timers[tmImpede] = weaponInfo[WPSTAT_RESTRICT_MOVEMENT];
		chargeInterval = PM_ChargeInterval(weaponInfo[WPSTAT_CHRGTIME]);
		while(pm->ps->timers[tmAttack1] >= chargeInterval){
			pm->ps->timers[tmAttack1] -= chargeInterval;
			if(pm->ps->stats[stChargePercentPrimary] < 100){
				/* Aura accelerates an intentional charge, but no longer grants an
				 * instant 25% charge from a single click. */
				pm->ps->stats[stChargePercentPrimary] += chargeRate;
				if(pm->ps->stats[stChargePercentPrimary] > 100){
					pm->ps->stats[stChargePercentPrimary] = 100;
				}
				pm->ps->powerLevel[plUseFatigue] += costPrimary * pm->ps->baseStats[stEnergyAttackCost] * energyScale;
				pm->ps->powerLevel[plUseHealth] += weaponInfo[WPSTAT_HEALTHCOST] * ((float)pm->ps->powerLevel[plMaximum] * 0.0001) * pm->ps->baseStats[stEnergyAttackCost];
				pm->ps->powerLevel[plUseMaximum] += weaponInfo[WPSTAT_MAXIMUMCOST] * ((float)pm->ps->powerLevel[plMaximum] * 0.0001) * pm->ps->baseStats[stEnergyAttackCost];
			}
			if (!pm->ps->powerLevel[plKiReserveWindup]) break;
		}
		if(!(pm->cmd.buttons & BUTTON_ATTACK)) {
			pm->ps->timers[tmAttack1] = 0;
			if((weaponInfo[WPSTAT_BITFLAGS] & WPF_READY) && BG_KiReserveCanRelease(pm->ps)){
				weaponInfo[WPSTAT_BITFLAGS] &= ~WPF_READY;
				if(weaponInfo[WPSTAT_BITFLAGS] & WPF_GUIDED){
					pm->ps->weaponstate = WEAPON_GUIDING;
					pm->ps->bitFlags |= isGuiding;
				} else{
					pm->ps->weaponstate = WEAPON_COOLING;
					pm->ps->weaponTime += weaponInfo[WPSTAT_COOLTIME];
				}
				BG_AddPredictableEventToPlayerstate(EV_FIRE_WEAPON, pm->ps->powerLevel[plKiReserveWindup] != 0, pm->ps);
				PM_StartTorsoAnim(ANIM_KI_ATTACK1_FIRE + (pm->ps->weapon - 1) * 2 );
			} else{
				pm->ps->weaponTime = 0;
				pm->ps->weaponstate = WEAPON_READY;
				pm->ps->stats[stChargePercentPrimary] = 0;
				PM_StartTorsoAnim(ANIM_IDLE);
			}
			pm->ps->powerLevel[plKiReserveWindup] = 0;
		}
		break;
	case WEAPON_ALTCHARGING:
		chargeRate = (pm->ps->bitFlags & usingBoost) ? 2 : 1;
		pm->ps->timers[tmAttack2] += pml.msec;
		pm->ps->timers[tmImpede] = weaponInfo[WPSTAT_ALT_RESTRICT_MOVEMENT];
		chargeInterval = PM_ChargeInterval(weaponInfo[WPSTAT_ALT_CHRGTIME]);
		while(pm->ps->timers[tmAttack2] >= chargeInterval){
			pm->ps->timers[tmAttack2] -= chargeInterval;
			if(pm->ps->stats[stChargePercentSecondary] < 100){
				pm->ps->stats[stChargePercentSecondary] += chargeRate;
				if(pm->ps->stats[stChargePercentSecondary] > 100){
					pm->ps->stats[stChargePercentSecondary] = 100;
				}
				pm->ps->powerLevel[plUseFatigue] += costSecondary * pm->ps->baseStats[stEnergyAttackCost] * energyScale;
				pm->ps->powerLevel[plUseHealth] += weaponInfo[WPSTAT_ALT_HEALTHCOST] * ((float)pm->ps->powerLevel[plMaximum] * 0.0001);
				pm->ps->powerLevel[plUseMaximum] += weaponInfo[WPSTAT_ALT_MAXIMUMCOST] * ((float)pm->ps->powerLevel[plMaximum] * 0.0001);
			}
			if (!pm->ps->powerLevel[plKiReserveWindup]) break;
		}
		if(!(pm->cmd.buttons & BUTTON_ALT_ATTACK)) {
			pm->ps->timers[tmAttack2] = 0;
			if((alt_weaponInfo[WPSTAT_BITFLAGS] & WPF_READY) && BG_KiReserveCanRelease(pm->ps)){
				alt_weaponInfo[WPSTAT_BITFLAGS] &= ~WPF_READY;
				if(alt_weaponInfo[WPSTAT_BITFLAGS] & WPF_GUIDED){
					pm->ps->weaponstate = WEAPON_ALTGUIDING;
					pm->ps->bitFlags |= isGuiding;
				} else{
					pm->ps->weaponstate = WEAPON_COOLING;
					pm->ps->weaponTime += alt_weaponInfo[WPSTAT_COOLTIME];
				}
				BG_AddPredictableEventToPlayerstate(EV_ALTFIRE_WEAPON, pm->ps->powerLevel[plKiReserveWindup] != 0, pm->ps);
				PM_StartTorsoAnim(ANIM_KI_ATTACK1_ALT_FIRE + (pm->ps->weapon - 1) * 2 );
			} else{
				pm->ps->weaponTime = 0;
				pm->ps->weaponstate = WEAPON_READY;
				pm->ps->stats[stChargePercentSecondary] = 0;
				PM_StartTorsoAnim(ANIM_IDLE );
			}
			pm->ps->powerLevel[plKiReserveWindup] = 0;
		}
		break;
	case WEAPON_FIRING:
		if(!(pm->cmd.buttons & BUTTON_ATTACK)){
			pm->ps->weaponstate = WEAPON_COOLING;
			pm->ps->weaponTime += weaponInfo[WPSTAT_COOLTIME];
			PM_StartTorsoAnim(ANIM_IDLE );
			break;
		}
		pm->ps->weaponTime += pml.msec;
		while(pm->ps->weaponTime > 100){
			pm->ps->weaponTime -= 100;
			pm->ps->powerLevel[plUseFatigue] += costPrimary * pm->ps->baseStats[stEnergyAttackCost] * energyScale;
		}
		break;
	case WEAPON_ALTFIRING:
		if(!(pm->cmd.buttons & BUTTON_ALT_ATTACK)){
			pm->ps->weaponstate = WEAPON_COOLING;
			pm->ps->weaponTime += alt_weaponInfo[WPSTAT_COOLTIME];
			PM_StartTorsoAnim(ANIM_IDLE );
			break;
		}
		pm->ps->weaponTime += pml.msec;
		while(pm->ps->weaponTime > 100){
			pm->ps->weaponTime -= 100;
			pm->ps->powerLevel[plUseFatigue] += costSecondary * pm->ps->baseStats[stEnergyAttackCost] * energyScale;
		}
		break;
	default:
		break;
	}
}
/*================
PM_CheckLockon
================*/
void PM_StopLockon(void){
	if(pm->ps->lockedTarget>0){
		if ( pm->ps->lockedPlayer ) {
			pm->ps->lockedPlayer->bitFlags &= ~isTargeted;
		}
		PM_AddEvent(EV_LOCKON_END);
	}
	pm->ps->lockedPosition = NULL;
	pm->ps->lockedPlayer = NULL;
	pm->ps->lockedTarget = 0;
	pm->ps->timers[tmLockSightLoss] = 0;
}
void PM_CheckLockon(void){
	int	lockBox;
	int axis;
	trace_t	trace;
	vec3_t commandAim;
	vec3_t minSize,maxSize,forward,start,end;
	if (pm->ps->stats[stSoarPursuitTime]>0 && pm->ps->stats[stSoarPursuitTarget]>0
		&& !BG_ZCounterRole( pm->ps )) {
		PM_StopLockon();
		return;
	}
	if(pm->ps->lockedTarget > 0 && pm->ps->lockedPlayer){
		pm->ps->lockedPlayerData[lkPowerCurrent] = pm->ps->lockedPlayer->powerLevel[plCurrent];
		pm->ps->lockedPlayerData[lkPowerHealth] = pm->ps->lockedPlayer->powerLevel[plHealth];
		pm->ps->lockedPlayerData[lkPowerMaximum] = pm->ps->lockedPlayer->powerLevel[plMaximum];
		pm->ps->lockedPlayer->bitFlags |= isTargeted;
	}
	if(pm->cmd.buttons & BUTTON_GESTURE && pm->ps->stats[stMeleeState] == 0){
		if(pm->ps->pm_flags & PMF_LOCK_HELD){return;}
		pm->ps->pm_flags |= PMF_LOCK_HELD;
		if(pm->ps->lockedTarget>0){
			PM_StopLockon();
			return;
		}
		/* Stationary free-camera aim has not reached ps->viewangles yet at
		 * this point in pmove. Use this command, including spawn delta. */
		for ( axis = 0; axis < 3; axis++ )
			commandAim[axis] = SHORT2ANGLE(pm->cmd.angles[axis] + pm->ps->delta_angles[axis]);
		AngleVectors(commandAim,forward,NULL,NULL);
		VectorCopy( pm->ps->origin, start );
		start[2] += pm->ps->viewheight;
		VectorMA(start,131072,forward,end);
        /* Keep lockedTarget a client index, never a world entity. */
        if(pm->vehicleLock){
            int occupant=pm->vehicleLock(pm->ps->clientNum,start,end);
            if(occupant>=0){
                if(occupant<MAX_CLIENTS){
                    PM_AddEvent(EV_LOCKON_START);
                    pm->ps->lockedTarget=occupant+1;
                }
                return;
            }
        }
		lockBox = 250;
		minSize[0] = -lockBox;
		minSize[1] = -lockBox;
		minSize[2] = -lockBox;
		maxSize[0] = -minSize[0];
		maxSize[1] = -minSize[1];
		maxSize[2] = -minSize[2];
		pm->trace(&trace,start,minSize,maxSize,end,pm->ps->clientNum,CONTENTS_BODY);
		if((trace.entityNum >= MAX_CLIENTS)){return;}
		PM_AddEvent(EV_LOCKON_START);
		pm->ps->lockedTarget = trace.entityNum+1;
	}
	else{
		pm->ps->pm_flags &= ~PMF_LOCK_HELD;
	}
}
/*
================
PM_DropTimers
================
*/
void PM_DropTimers(void){
    if(pm->ps->powerLevel[plZanzokenDrift]>0 && !(pm->ps->bitFlags & usingZanzoken)){
        if(pml.onGround || (pm->ps->bitFlags & (atopGround|isDead|isUnconcious|isCrashed|usingMelee|isTransforming))
            || pm->ps->timers[tmKnockback]>0 || pm->ps->timers[tmFreeze]>0)
            pm->ps->powerLevel[plZanzokenDrift]=0;
        else {
            pm->ps->powerLevel[plZanzokenDrift]-=pml.msec;
            if(pm->ps->powerLevel[plZanzokenDrift]<0)pm->ps->powerLevel[plZanzokenDrift]=0;
        }
    }
	if ( pm->ps->timers[tmParryWindow] > 0 ) {
		pm->ps->timers[tmParryWindow] -= pml.msec;
		if ( pm->ps->timers[tmParryWindow] <= 0 ) pm->ps->timers[tmParryWindow] = -700;
	} else if ( pm->ps->timers[tmParryWindow] < 0 ) {
		pm->ps->timers[tmParryWindow] += pml.msec;
		if ( pm->ps->timers[tmParryWindow] > 0 ) pm->ps->timers[tmParryWindow] = 0;
	}
	if ( pm->ps->timers[tmParryPose] < 0 ) {
		qboolean holding = pm->ps->timers[tmParryPose] < -250;
		pm->ps->timers[tmParryPose] += pml.msec;
		/* Only Space changes hold into throw. Server handles deadline failure. */
		if ( holding && pm->ps->timers[tmParryPose] >= -250 )
			pm->ps->timers[tmParryPose] = -251;
		if ( pm->ps->timers[tmParryPose] > 0 ) pm->ps->timers[tmParryPose] = 0;
	}
	if (pm->ps->powerups[PW_MELEE_CONTACT] > 0) {
		if (pm->ps->powerups[PW_MELEE_CONTACT] % ASC_MELEE_CONTACT_UNIT <= pml.msec)
			pm->ps->powerups[PW_MELEE_CONTACT] = 0;
		else pm->ps->powerups[PW_MELEE_CONTACT] -= pml.msec;
	}
	if ( pm->ps->powerups[PW_GUARD_CONTACT] < 0 ) {
		pm->ps->powerups[PW_GUARD_CONTACT] += pml.msec;
		if ( pm->ps->powerups[PW_GUARD_CONTACT] > 0 )
			pm->ps->powerups[PW_GUARD_CONTACT] = 0;
	} else if ( pm->ps->powerups[PW_GUARD_CONTACT] > 0 ) {
		pm->ps->powerups[PW_GUARD_CONTACT] -= pml.msec;
		if ( pm->ps->powerups[PW_GUARD_CONTACT] < 0 )
			pm->ps->powerups[PW_GUARD_CONTACT] = 0;
	}
	if ( pm->ps->timers[tmCombatFlow] > 0 ) {
		pm->ps->timers[tmCombatFlow] -= pml.msec;
		if ( pm->ps->timers[tmCombatFlow] < 0 ) pm->ps->timers[tmCombatFlow] = 0;
	}
	if(pm->ps->pm_time){
		if(pml.msec >= pm->ps->pm_time){
			pm->ps->pm_time = 0;
		} else{
			pm->ps->pm_time -= pml.msec;
		}
	}
	if(pm->ps->legsTimer > 0){
		pm->ps->legsTimer -= pml.msec;
		if(pm->ps->legsTimer < 0){
			pm->ps->legsTimer = 0;
		}
	}
	if(pm->ps->torsoTimer > 0){
		pm->ps->torsoTimer -= pml.msec;
		if(pm->ps->torsoTimer < 0){
			pm->ps->torsoTimer = 0;
		}
	}
	if(pm->ps->lockTimer > 0){
		pm->ps->lockTimer -= pml.msec;
		if(pm->ps->lockTimer < 0){
			pm->ps->lockTimer = 0;
		}
	}
}

/*================
PM_UpdateViewAngles
================*/
void PM_UpdateViewAngles(playerState_t *ps, const usercmd_t *cmd){
	short		temp;
	int			i;
	int			roll = 0;
	float		oldCmdAngle;
	vec3_t		offset_angles;
	vec4_t		quatOrient;
	vec4_t		quatRot;
	vec4_t		quatResult;
	vec3_t		new_angles;
	float		pitchNorm;
	if(ps->pm_type == PM_INTERMISSION || ps->pm_type == PM_SPINTERMISSION) {
		return;		// no view changes at all
	}
	/* Render look is independent of the fighter's facing in free orbit.
	 * Do not consume the orbit angle as movement input during ki actions. */
	if (ps->pm_type == PM_NORMAL && !(ps->bitFlags & (isDead | isUnconcious | isCrashed))
		&& (ps->timers[tmTransform] || ps->powerLevel[plTierCharge] > 0
			|| ps->powerLevel[plTierCharge] < -1
			|| (ps->bitFlags & (usingAlter | keyTierUp | keyTierDown)))) return;
	if((pm->ps->lockedTarget > 0) && ps->timers[tmLockSightLoss] <= 0
		&& ps->lockedPosition){
		vec3_t dir;
		vec3_t angles;
		VectorSubtract(*(ps->lockedPosition),ps->origin,dir);
		vectoangles(dir, angles);
		if ((cmd->buttons & BUTTON_LOCK_ORBIT) && !(ps->bitFlags & usingSoar)) {
			float step=(pml.msec>0?pml.msec:1)*.72f;
			float delta=AngleNormalize180(angles[YAW]-ps->viewangles[YAW]);
			angles[YAW]=ps->viewangles[YAW]+Com_Clamp(-step,step,delta);
		}

		for (i = 0; i < 3; i++) {
			ps->delta_angles[i] = ANGLE2SHORT(angles[i]) - cmd->angles[i];
		}
	}
	else if(pm->ps->bitFlags & usingFlight && pm->ps->states & advancedFlight){
		if(cmd->buttons & BUTTON_ROLL_LEFT){
			roll -= 28 * (pml.msec / 200.0f);
		}
		if(cmd->buttons & BUTTON_ROLL_RIGHT) {
			roll += 28 * (pml.msec / 200.0f);
		}
		for (i=0; i<3; i++) {
			// Get the offsets for the angles
			oldCmdAngle = ps->viewangles[i] - SHORT2ANGLE(ps->delta_angles[i]);
			offset_angles[i] = AngleNormalize180(SHORT2ANGLE(cmd->angles[i]) - oldCmdAngle);
		}
		// Don't forget to add our customized roll function if
		// we're not guiding a weapon!
		if(!(pm->ps->bitFlags & isGuiding)){
			offset_angles[ROLL] = AngleNormalize180(offset_angles[ROLL] + roll);
		}

		// There's a drifting problem with the quaternions' rounding, so when we DON'T change
		// our viewangles at all, we don't run through the quaternions to prevent drifting.
		// (As a bonus; this also means we won't be doing needless matrix manipulations.)

		if(((offset_angles[0] == 0) && (offset_angles[1] == 0)) && (offset_angles[2] == 0)) {
			return;
		}
		AnglesToQuat(ps->viewangles, quatOrient);
		AnglesToQuat(offset_angles, quatRot);
		QuatMul(quatOrient, quatRot, quatResult);
		QuatToAngles(quatResult, new_angles);
		// Try and compensate for the drifting problem.
		new_angles[PITCH] += 0.05f;
		// HACK: Because an exact pitch of -90 degrees STILL causes trouble troughout the
		//       code due to 'bad mathematics', we give a slight nudge ifthis threatens
		//       to happen. 2 degrees is not really noticeable, and is big enough to
		//       compensate for round off errors leading to -90 degrees of pitch.
		// NOTE: For some reason the program 'auto-magically' prevents angles of 90 degree
		//       pitch, by forcing you into a bit more yaw. Strange...
		AngleNormalize180(new_angles[PITCH]);
		if((new_angles[PITCH] < -89.0f)&& (new_angles[PITCH] > -91.0f)) {
			if(ps->viewangles[PITCH] < new_angles[PITCH]){
				new_angles[PITCH] += 2;
			} else{
				new_angles[PITCH] -= 2;
			}
		}
		// Correct the 3 delta_angles;
		if(i == ROLL && ps->viewangles[i] != 0) {
			ps->viewangles[i] = 0;
			ps->delta_angles[i] = 0 - cmd->angles[i];
		}
		for (i=0; i<3; i++) {
			ps->viewangles[i] = AngleNormalize180(new_angles[i]);
			ps->delta_angles[i] = ANGLE2SHORT(ps->viewangles[i]) - cmd->angles[i];
		}
		return;
	}
	else{
		ps->viewangles[ROLL] = 0;
		ps->delta_angles[ROLL] = 0;
		offset_angles[ROLL]= 0;
	}
	// We've been flying and we've inverted our pitch to a good amount upside down.
	// Cheat the view, by adjusting the yaw to 'swing around' and adjusting the pitch to match.
	pitchNorm = AngleNormalize180(ps->viewangles[PITCH]);
	if(pitchNorm > 100){
		ps->delta_angles[YAW] += ANGLE2SHORT(180);
		ps->delta_angles[PITCH] -= ANGLE2SHORT(pitchNorm);
		ps->delta_angles[PITCH] += ANGLE2SHORT(180 - pitchNorm);
	}
	if(pitchNorm < -100){
		ps->delta_angles[YAW] += ANGLE2SHORT(180);
		ps->delta_angles[PITCH] -= ANGLE2SHORT(pitchNorm);
		ps->delta_angles[PITCH] += ANGLE2SHORT(-180 - pitchNorm);
	}
	for (i=0 ; i<3 ; i++) {
		temp = cmd->angles[i] + ps->delta_angles[i];
		if(i == PITCH){
			if(pm->ps->lockedTarget <= 0 || ps->timers[tmLockSightLoss] > 0){
				if(temp > 16000){
					ps->delta_angles[i] = 16000 - cmd->angles[i];
					temp = 16000;
				} else if(temp < -16000){
					ps->delta_angles[i] = -16000 - cmd->angles[i];
					temp = -16000;
				}
			}
			
		}
		ps->viewangles[i] = SHORT2ANGLE(temp);
	}
}
/*================
PmoveSingle
================*/
void trap_SnapVector(float *v );

static void PM_CapsuleMove(void) {
    vec3_t angles, forward;
    float speed, yaw, throttle, turn;
    const groundProfile_t *profile=GroundProfile(pm->ps->stats[stVehicleType]);
    pm->ps->commandTime=pm->cmd.serverTime;
    pml.frametime=pml.msec*.001f;
    VectorCopy(pm->ps->origin,pml.previous_origin);
    VectorCopy(pm->ps->velocity,pml.previous_velocity);
    VectorSet(pm->mins,-152,-152,-48);VectorSet(pm->maxs,152,152,80);
    pm->ps->viewheight=30;
    pm->ps->eFlags &= ~(EF_FIRING|EF_AURA);
    PM_CheckStatus();
    if(pm->ps->bitFlags & (isDead|isUnconcious)) {pm->ps->pm_flags &= ~PMF_CAPSULE;return;}
    speed=pm->ps->stats[stVehicleSpeed];
    throttle=pm->cmd.forwardmove/127.0f;
    speed+=throttle*profile->acceleration*pml.frametime;
    if(!pm->cmd.forwardmove || pm->cmd.upmove>0) {
        float drop=(pm->cmd.upmove>0 ? 1800 : 450)*pml.frametime;
        if(speed>0)speed=speed>drop ? speed-drop : 0;
        else speed=-speed>drop ? speed+drop : 0;
    }
    speed=Com_Clamp(-profile->reverseSpeed,profile->maxSpeed,speed);
    yaw=pm->ps->stats[stVehicleYaw]*.1f;
    turn=-pm->cmd.rightmove/127.0f;
    if(fabs(speed)>5 || pm->ps->stats[stVehicleType]==2)yaw+=turn*profile->turnRate*pml.frametime*(speed<0 ? -1 : 1);
    yaw=AngleNormalize360(yaw);
    pm->ps->stats[stVehicleYaw]=(int)(yaw*10);
    VectorSet(angles,0,yaw,0);AngleVectors(angles,forward,NULL,NULL);
    pm->ps->viewangles[YAW]=yaw;pm->ps->viewangles[PITCH]=12;pm->ps->viewangles[ROLL]=0;
    pm->ps->velocity[0]=forward[0]*speed;pm->ps->velocity[1]=forward[1]*speed;
    PM_GroundTrace();
    PM_StepSlideMove(qtrue);
    /* Derive longitudinal speed after collisions so a wall stops the engine impulse. */
    pm->ps->stats[stVehicleSpeed]=(int)DotProduct(pm->ps->velocity,forward);
    PM_GroundTrace();
    trap_SnapVector(pm->ps->velocity);
}

/* A downed fighter is no longer controlled by a charge, drift or exchange. */
static void PM_MoveDownedFighter(void) {
	AngleVectors(pm->ps->viewangles,pml.forward,pml.right,pml.up);
	if(BG_TournamentIsKnockedOut(pm->ps)) {
		pm->cmd.forwardmove=pm->cmd.rightmove=pm->cmd.upmove=0;
		pm->cmd.buttons=0;
	}
	if (BG_DownChargeActive(pm->ps)) PM_ClearDownCharge();
	if (pm->ps->bitFlags & (isDead|isUnconcious)) {
		pm->ps->timers[tmFreeze] = pm->ps->timers[tmImpede] = 0;
		pm->ps->timers[tmTransform] = 0;
		pm->ps->bitFlags &= ~(isTransforming|isStruggling|usingMelee);
		pm->ps->powerups[PW_DRIFTING] = 0;
		pm->ps->timers[tmMeleeIdle] = 0;
		pm->ps->gravity[2] = 800;
		if (pm->ps->bitFlags & isGuiding) PM_WeaponRelease();
	}
	PM_StopMovementTypes();
	PM_StopFlight();
	PM_StopDirections();
	PM_StopLockon();
	PM_GroundTrace();
	if(BG_TournamentIsKnockedOut(pm->ps) && pml.onGround && pm->ps->timers[tmKnockback]<=0) {
		pm->ps->velocity[0]=pm->ps->velocity[1]=0;
	}
	PM_AirMove();
	PM_UpdateViewAngles(pm->ps, &pm->cmd);
}

void PmoveSingle(pmove_t *pmove){
	int state;
	qboolean tierHit=qfalse;
	qboolean meleeRange;
	qboolean defensiveTeleportAttempted;
	qboolean downChargeInputLocked;
	pm = pmove;
	if ((pm->ps->bitFlags & usingJump) && !(pm->ps->bitFlags & usingFlight)
		&& (pm->ps->states & canBallFlip) && pm->cmd.upmove<0
		&& !(pm->ps->bitFlags & (isDead|isUnconcious|isCrashed|isStruggling|isTransforming)))
		pm->ps->bitFlags |= usingBallFlip;
	if ((pm->ps->bitFlags & usingBallFlip) && !(pm->ps->bitFlags & (isGuiding|isStruggling))
		&& (pm->ps->weaponstate==WEAPON_CHARGING || pm->ps->weaponstate==WEAPON_ALTCHARGING)) {
		PM_WeaponRelease();
		pm->ps->bitFlags &= ~usingWeapon;
		pm->ps->weaponTime=0;
		pm->ps->torsoTimer=pm->ps->legsTimer=0;
	}
	if ((pm->ps->bitFlags & usingBallFlip) && (!(pm->ps->bitFlags & usingJump)
		|| (pm->ps->bitFlags & (usingFlight|usingSoar|isDead|isUnconcious|isCrashed|isTransforming)))) {
		pm->ps->bitFlags &= ~usingBallFlip;
		pm->ps->torsoTimer=pm->ps->legsTimer=0;
		if (!(pm->ps->bitFlags & (isDead|isUnconcious|isCrashed|isTransforming))
			&& !BG_DownChargeActive(pm->ps) && !BG_ZCounterRole(pm->ps)) {
			PM_StartLegsAnim(ANIM_FLY_IDLE);
			PM_StartTorsoAnim(ANIM_FLY_IDLE);
		}
	}
	if ( pm->ps->powerLevel[plKiGrabTarget] > 0 ) {
		pm->cmd.buttons &= ~(BUTTON_ATTACK | BUTTON_ALT_ATTACK | BUTTON_MELEE_ENTRY
			| BUTTON_TELEPORT | BUTTON_GESTURE | BUTTON_JUMP);
	}
	if (pm->ps->eFlags & EF_TRANSFORM_BRACE) {
		PM_StopDirections();
		pm->cmd.buttons &= ~(BUTTON_BOOST|BUTTON_JUMP|BUTTON_MELEE_ENTRY);
	}
	pmFreshPrimary = (pmRawAttackButtons & BUTTON_ATTACK)
		&& !(pm->ps->pm_flags & PMF_ATTACK1_HELD);
	pmFreshSecondary = (pmRawAttackButtons & BUTTON_ALT_ATTACK)
		&& !(pm->ps->pm_flags & PMF_ATTACK2_HELD);
	if (!(pmRawAttackButtons & BUTTON_ATTACK)) pm->ps->pm_flags &= ~PMF_DOWN_ATTACK_HELD;
	downChargeInputLocked = PM_DownChargeOwnsAttackInput(pm->ps);
	if ((pm->ps->pm_flags & PMF_DOWN_ATTACK_HELD) && !BG_DownChargeActive(pm->ps))
		pm->cmd.buttons &= ~BUTTON_ATTACK;
	if ( downChargeInputLocked )
		pm->cmd.buttons &= ~(BUTTON_ATTACK|BUTTON_ALT_ATTACK|BUTTON_MELEE_ENTRY);
	/* A simultaneous double-W entry must not steal the fresh C charge press. */
	if ( pmFreshPrimary && pm->cmd.weapon==WP_NONE && pm->cmd.upmove < 0 && pm->ps->lockedTarget > 0 )
		downChargeInputLocked = qtrue;
	BG_UpdateCombatAttackLatches(pm->ps,pmRawAttackButtons,
		((((pm->ps->bitFlags & (usingMelee|usingZanzoken)) != 0)
			&& pm->ps->weaponstate != WEAPON_CHARGING
			&& pm->ps->weaponstate != WEAPON_ALTCHARGING)
			|| BG_DownChargeActive(pm->ps)) && !(pm->ps->bitFlags & usingBallFlip));
	if (BG_DownChargeActive(pm->ps) && (pm->ps->timers[tmKnockback] > 0
		|| pm->ps->timers[tmImpede] > 0 || (pm->ps->bitFlags &
		(isDead|isUnconcious|isCrashed|isTransforming))
		|| pm->ps->powerLevel[plDamageFromMelee] > 0 || pm->ps->powerLevel[plDamageFromEnergy] > 0
		|| (pm->cmd.buttons & BUTTON_GESTURE))) {
		PM_ClearDownCharge();
		pm->cmd.buttons &= ~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
	}
	if ( pm->ps->timers[tmParryPose] < 0 ) {
		/* Space releases a captured ball; it cannot also jump/start melee. */
		if ( pm->ps->timers[tmParryPose] < -250
			&& (pm->cmd.buttons & BUTTON_JUMP)
			&& !(pm->ps->pm_flags & PMF_ENTRY_HELD) ) {
			pm->ps->timers[tmParryPose] = -250;
			pm->ps->pm_flags |= PMF_ENTRY_HELD;
		}
		pm->cmd.forwardmove = pm->cmd.rightmove = pm->cmd.upmove = 0;
		pm->cmd.buttons &= (BUTTON_BLOCK | BUTTON_BOOST);
	}
	pmManualEntryRequested = qfalse;
	if ( !pmEntryButtonHeld ) pm->ps->pm_flags &= ~PMF_ENTRY_HELD;
	if ( (pm->cmd.buttons & BUTTON_MELEE_ENTRY) && !downChargeInputLocked
		&& pm->ps->lockedTarget > 0
		&& !PM_CommittedCharge(pm->ps)
		&& pm->ps->lockedPosition && pm->ps->lockedPlayer
		&& Distance(pm->ps->origin,*(pm->ps->lockedPosition)) <= 80
		&& pm->ps->weaponstate == WEAPON_READY
		&& pm->ps->timers[tmLockSightLoss] <= 0
		&& !pm->ps->timers[tmFreeze] && !pm->ps->timers[tmKnockback]
		&& !(pm->ps->bitFlags & (usingSoar | usingZanzoken | isDead |
			isUnconcious | isCrashed | isStruggling | isTransforming | usingAlter)) ) {
		pmManualEntryRequested = !(pm->ps->pm_flags & PMF_ENTRY_HELD);
		pm->ps->pm_flags |= PMF_ENTRY_HELD;
		pm->cmd.buttons &= ~BUTTON_MELEE_ENTRY;
		if ( pmManualEntryRequested ) {
			/* A fresh entry wins over a previous close-combat charge state.
			 * Keep real freeze/knockback gates above; do not erase hitstun. */
			pm->ps->stats[stMeleeState]=stMeleeAggressing;
			pm->ps->timers[tmMeleeCharge]=0;
			pm->ps->timers[tmMeleeBreaker]=0;
			pm->ps->timers[tmMeleeBreakerWait]=0;
			pm->cmd.forwardmove = 127;
			pm->cmd.buttons &= ~(BUTTON_BLOCK | BUTTON_ATTACK | BUTTON_ALT_ATTACK);
		}
	}
	c_pmove++;
	meleeRange = qfalse;
	defensiveTeleportAttempted = qfalse;
	pm->numtouch = 0;
	pm->watertype = 0;
	pm->waterlevel = 0;
	pm->ps->gravity[2] = pm->ps->bitFlags & usingJump ? pm->ps->gravity[2] : 800;
	pm->ps->eFlags &= ~EF_AURA;
	memset (&pml, 0, sizeof(pml));
	pml.msec = pmove->cmd.serverTime - pm->ps->commandTime;
	if(pml.msec < 1){pml.msec = 1;}
	else if(pml.msec > 200){pml.msec = 200;}
	pml.frametime=pml.msec*.001f;
	if ( BG_TournamentIsKnockedOut(pm->ps) && pm->ps->powerLevel[plKiGrabOwner] > 0 ) {
		pm->ps->commandTime = pm->cmd.serverTime;
		PM_SetView();
		VectorClear(pm->ps->velocity);
		BG_ApplyKiGrabAnimation(pm->ps);
		return;
	}
	/* Spectators must not run fighter flight/soar/weapon timers. This also
	 * gives the drone unrestricted pitch and independent vertical travel. */
	if ( pm->ps->pm_type == PM_SPECTATOR ) {
		int axis;
		pm->ps->commandTime = pm->cmd.serverTime;
		pml.frametime = pml.msec * 0.001f;
		for ( axis = 0; axis < 3; axis++ ) {
			pm->ps->viewangles[axis] = SHORT2ANGLE( (short)(
				pm->cmd.angles[axis] + pm->ps->delta_angles[axis] ) );
		}
		pm->ps->viewangles[PITCH] = Com_Clamp( -89, 89,
			AngleNormalize180( pm->ps->viewangles[PITCH] ) );
		pm->ps->viewangles[ROLL] = 0;
		AngleVectors( pm->ps->viewangles, pml.forward, pml.right, pml.up );
		/* Drone translation is level even while looking straight up/down.
		 * Vertical travel is exclusively the +moveup/+movedown axis (R/C). */
		{
			vec3_t travelAngles;
			VectorSet( travelAngles, 0, pm->ps->viewangles[YAW], 0 );
			AngleVectors( travelAngles, pml.forward, pml.right, pml.up );
		}
		PM_NoclipMove();
		trap_SnapVector( pm->ps->velocity );
		return;
	}
	if(pm->ps->pm_flags & PMF_CAPSULE) {PM_CapsuleMove();return;}
	/* The server owns placement, timing and parry input during an exchange.
	 * Still consume incoming damage/status so this is never invulnerability. */
	if ( BG_ZCounterHolding( pm->ps )
		&& !( pm->ps->bitFlags & ( isDead | isUnconcious | isCrashed ) ) ) {
		pm->ps->commandTime = pm->cmd.serverTime;
		pml.frametime = pml.msec * 0.001f;
		PM_SetView();
		PM_DropTimers();
		/* The orange reserve recharges even during a committed special. */
		PM_UpdateMobilityCharge(stSoarCharges,tmSoarRecharge,ASC_SPECIAL_RECHARGE_MS);
		PM_UpdateSoarRecovery();
		PM_CheckBoost();
		PM_UsePowerLevel();
		PM_BurnPowerLevel();
		PM_CheckStatus();
		if (pm->ps->bitFlags & (isDead | isUnconcious)) PM_MoveDownedFighter();
		else {
			VectorClear( pm->ps->velocity );
			BG_ApplyZCounterAnimation( pm->ps );
		}
		return;
	}
	PM_UpdateMobilityCharges();
	PM_UpdateSoarRecovery();
	if(abs(pm->cmd.forwardmove)> 64 || abs(pm->cmd.rightmove)> 64){pm->cmd.buttons &= ~BUTTON_WALKING;}
	AngleVectors(pm->ps->viewangles,pml.forward,pml.right,pml.up);
	pml.previous_waterlevel = pmove->waterlevel;
	if (!(pm->ps->bitFlags & (isDead|isUnconcious))) {
		PM_Impede();
		PM_Burn();
		PM_Ride();
	}
	/* A press made during a launch must be released before normal Z can rearm.
	 * Timed counters are handled by the server before Pmove. */
	if ( pm->ps->timers[tmKnockback] != 0 ) {
		PM_StopZanzoken();
		if (!(pm->cmd.buttons & BUTTON_TELEPORT)) pm->ps->timers[tmZanzoken] = -1;
	}
	if ( pm->ps->timers[tmKnockback] == 0 && pm->ps->timers[tmImpede] > 0
		&& ( pm->cmd.buttons & BUTTON_TELEPORT )
		&& !( pm->ps->bitFlags & ( isDead | isUnconcious | isCrashed ) ) ) {
		defensiveTeleportAttempted = qtrue;
		/* Impede resets this latch every frame. Treat the defensive press as
		 * armed so the player can actually escape the stun. */
		if ( pm->ps->timers[tmZanzoken] == 0 ) {
			pm->ps->timers[tmZanzoken] = -1;
		}
		PM_CheckZanzoken();
		if ( pm->ps->bitFlags & usingZanzoken ) {
			PM_StopKnockback();
			pm->ps->timers[tmImpede] = 0;
			pm->ps->timers[tmFreeze] = 0;
		}
	}
	PM_SetView();
	if(pm->ps->timers[tmKnockback]
		&& (pm->ps->stats[stMeleeState]==stMeleeChargingDirection || pm->ps->stats[stMeleeState]==stMeleeReleaseDirection)){
		PM_StopMelee();
		pm->ps->timers[tmMeleeBreakerWait]=0;
	}
	PM_CheckKnockback();
	/* Holding block during hit-stun protects against subsequent ki hits. */
	if ( pm->ps->timers[tmKnockback] > 0
		|| pm->ps->timers[tmImpede] > 0 ) {
		PM_CheckBlock();
	}
	PM_CheckHover();
	{
		qboolean transformStarted = PM_CheckTransform();
		/* Damage and death must still resolve while a transformation animation
		 * is playing. Otherwise an interrupted timer can make a player immortal. */
		if (transformStarted || (pm->ps->bitFlags & isTransforming)) {
			PM_BurnPowerLevel();
			PM_CheckStatus();
			if (pm->ps->bitFlags & isDead) {
				pm->ps->timers[tmTransform] = 0;
				pm->ps->powerLevel[plTierShot] = 0;
				pm->ps->bitFlags &= ~isTransforming;
				pm->ps->eFlags &= ~EF_AURA;
			}
		}
		if (transformStarted) return;
	}
	PM_CheckLoopingSound();
	PM_SetWaterLevel();
	if(pm->cmd.buttons != 0 && pm->cmd.buttons != 2048){
		//Com_Printf("%i\n",pm->cmd.buttons);
	}
	if(pm->ps->lockedTarget > 0 && pm->ps->lockedPosition){
		meleeRange = Distance(pm->ps->origin,*(pm->ps->lockedPosition)) <= 64 ? qtrue : qfalse;
	}
	if(!(pm->ps->bitFlags & isTransforming)){
		tierHit = pm->ps->powerLevel[plDamageFromMelee] > 0
			|| pm->ps->powerLevel[plDamageFromEnergy] > 0
			|| pm->ps->powerLevel[plDamageGeneric] > 0;
		PM_UsePowerLevel();
		PM_BurnPowerLevel();
		PM_CheckCrash();
		PM_CheckStatus();
		PM_CheckStruggling();
		if ((pm->ps->powerLevel[plTierCharge] || pmTierInputDirection)
			&& (tierHit || !BG_TierChargeAllowed(pm->ps))
			&& pm->ps->powerLevel[plTierSelectLimit]) {
			pm->ps->powerLevel[plTierCharge] = pmTierInputDirection ? -1 : 0;
			pm->ps->bitFlags &= ~(keyTierUp | keyTierDown);
		}
		if(!pm->ps->timers[tmKnockback] && !(pm->ps->bitFlags & isUnconcious) && !(pm->ps->bitFlags & isDead) && !(pm->ps->bitFlags & isCrashed)){
			PM_CheckBoost();
			PM_CheckPowerLevel();
			PM_CheckLockon();
			if ( !defensiveTeleportAttempted ) PM_CheckZanzoken();
			/* Read guard input even inside the 48-unit melee lock radius. */
			PM_CheckBlock();
			if(!meleeRange && !(pm->ps->bitFlags & usingMelee)){
				PM_CheckJump();
				PM_Footsteps();
			}
		}
	}
	PM_CheckTalk();
	pm->ps->commandTime = pmove->cmd.serverTime;
	VectorCopy(pm->ps->origin, pml.previous_origin);
	VectorCopy(pm->ps->velocity, pml.previous_velocity);
	pml.frametime = pml.msec * 0.001;
	PM_DropTimers();
	if (pm->ps->bitFlags & (isUnconcious | isDead | isCrashed)) {
		PM_MoveDownedFighter();
		return;
	}
	if(!pm->ps->timers[tmKnockback]){
		int state;
		qboolean downChargeHandled;
		if ((pm->cmd.buttons & BUTTON_JUMP) && (pm->ps->bitFlags & atopGround)
			&& pm->ps->lockedTarget>0 && !PM_CommittedCharge(pm->ps)) {
			PM_StopMelee();
			PM_CheckJump();
		}
		downChargeHandled = PM_AirKick() || PM_DirectionalHeavy(tierHit) || PM_DownCharge();
		if ( downChargeHandled || downChargeInputLocked ) {
			PM_UpdateViewAngles(pm->ps,&pm->cmd);
			PM_DownChargeStopAtRange();
		}
		if (!downChargeHandled && !downChargeInputLocked
			&& !(pm->ps->bitFlags & usingBallFlip)) PM_Melee();
		state = pm->ps->stats[stMeleeState];
		if (!downChargeHandled && state != stMeleeUsingPower && state != stMeleeUsingStun){
			PM_UpdateViewAngles(pm->ps,&pm->cmd);
			PM_Weapon();
		}
	}
	if (pm->ps->pm_type == PM_NORMAL && (meleeRange || (pm->ps->bitFlags & usingMelee))) {
		pm->cmd.rightmove = 0;
		if (!(pm->ps->bitFlags & usingJump)) pm->cmd.upmove = 0;
	}
	if(pm->ps->pm_type == PM_SPECTATOR){
		PM_FlyMove();
	}
	/* Ground guard uses walking input, never the automatic ground dash.
	 * Keep aerial guard and spectator controls unchanged. */
	PM_GroundTrace();
	if ( pml.onGround && pm->ps->pm_type == PM_NORMAL
		&& (pm->ps->bitFlags & usingBlock)
		&& !(pm->ps->bitFlags & (usingSoar | usingZanzoken | usingMelee))
		&& pm->cmd.upmove <= 0 ) {
		pm->cmd.buttons |= BUTTON_WALKING;
		pm->cmd.forwardmove = Com_Clamp( -64, 64, pm->cmd.forwardmove );
		pm->cmd.rightmove = Com_Clamp( -64, 64, pm->cmd.rightmove );
		PM_StopDash();
		PM_StopFlight();
	}
	PM_TorsoAnimation();
	if ((pm->ps->eFlags & EF_TRANSFORM_BRACE) && pm->ps->timers[tmKnockback]==0) {
		PM_ContinueLegsAnim(ANIM_PUSH);
		PM_ContinueTorsoAnim(ANIM_PUSH);
	}
	PM_Freeze();
	PM_Blind();
	PM_GroundTrace();
	PM_NearGroundTrace();
	PM_UpdateAirDashGlide();
	/* These radial launches already moved through the collision hull above. */
	if (pm->ps->timers[tmKnockback]>0 &&
		(pm->ps->knockBackDirection==ASC_KNOCKBACK_TRANSFORM || PM_ForwardKnockback())) {
		/* The normal flight path must not apply a second movement step. */
	} else if ((pm->ps->eFlags & EF_TRANSFORM_BRACE) && !pm->ps->timers[tmFreeze]
		&& !pm->ps->timers[tmImpede] && !pm->ps->timers[tmKnockback]) {
		PM_StepSlideMove(qfalse);
	} else if ((((pm->ps->eFlags & EF_BLAST_GUARD) && (pm->ps->bitFlags & usingBlock))
		|| ((pm->ps->eFlags & EF_WAVE_BEAM) && (pm->ps->bitFlags & isStruggling)))
			&& !(pm->ps->bitFlags & (isDead | isUnconcious | isCrashed))
			&& !pm->ps->timers[tmKnockback] && !pm->ps->timers[tmFreeze]) {
		vec3_t backward;
		AngleVectors(pm->ps->viewangles,backward,NULL,NULL);
		if (pml.onGround) backward[2]=0;
		VectorNormalize(backward);
		VectorMA(pm->ps->velocity, ((pm->ps->eFlags & EF_WAVE_BEAM) ? -120 : -460)
			-DotProduct(pm->ps->velocity,backward),
			backward,pm->ps->velocity);
		PM_StepSlideMove(qfalse);
		if (pm->ps->eFlags & EF_BLAST_GUARD) {
			PM_ContinueLegsAnim(ANIM_PUSH);
			PM_ContinueTorsoAnim(ANIM_PUSH);
		}
	} else if(!pm->ps->timers[tmFreeze] && !pm->ps->timers[tmImpede] && pm->ps->timers[tmTransform] < 100 && pm->ps->timers[tmTransform] > -100){
		if ( pm->ps->timers[tmParryPose] < -250 ) {
			vec3_t push;
			AngleVectors(pm->ps->viewangles,push,NULL,NULL);
			push[2] = 0;
			VectorNormalize(push);
			VectorScale(push,-pm->ps->powerups[PW_KNOCKBACK_SPEED],pm->ps->velocity);
			PM_StepSlideMove(qfalse);
		} else if(!(pm->ps->bitFlags & usingAlter) && !(pm->ps->bitFlags & isStruggling) && !(pm->ps->bitFlags & usingMelee)){
			PM_FlyMove();
			PM_DashMove();
			PM_WalkMove();
			PM_AirMove();
		}
		else if(pm->ps->powerups[PW_DRIFTING] || pm->ps->timers[tmMeleeIdle] < 0){PM_AirMove();}
	}
	/* The combo launch decelerates in its own movement step. Flight/ground
	 * drag would zero a horizontal hit in just a few server commands. */
	if (pm->ps->knockBackDirection!=ASC_KNOCKBACK_CZ_FORWARD) PM_Friction();
	PM_GroundTrace();
	if(pml.onGround || !(pm->ps->bitFlags&usingFlight))pm->ps->powerLevel[plAirDashDrift]=0;
	/* Movement animation selection must not replace an active combat guard. */
	if ( !(pm->ps->eFlags & EF_BLAST_GUARD) && PM_CombatGuardPose(pm->ps) ) {
		PM_ContinueLegsAnim(ANIM_SPEED_MELEE_BLOCK);
		PM_ContinueTorsoAnim(ANIM_SPEED_MELEE_BLOCK);
	}
	BG_ApplyParryAnimation(pm->ps);
	BG_ApplyDownChargeAnimation(pm->ps);
	BG_ApplyKiGrabAnimation(pm->ps);
	if ( pm->ps->powerups[PW_GUARD_CONTACT] < -ASC_GUARD_BREAK_MS + ASC_GUARD_BREAK_POSE_MS
		&& !(pm->ps->bitFlags & (isDead|isUnconcious|isTransforming|usingWeapon|isGuiding))
		&& !BG_ZCounterHolding(pm->ps) && !BG_DownChargeActive(pm->ps) ) {
		pm->ps->torsoTimer = 0;
		PM_ContinueTorsoAnim(ANIM_SWIM_IDLE);
	}
	trap_SnapVector(pm->ps->velocity);
}

/*================
Pmove
================*/
void Pmove(pmove_t *pmove){
	int	finalTime;
	pmove->tookDamage=qfalse;
	finalTime = pmove->cmd.serverTime;
	if (PM_BlockYieldsToAction(&pmove->cmd)) pmove->cmd.buttons &= ~BUTTON_BLOCK;
	pmTierInputDirection = (pmove->cmd.buttons & BUTTON_POWERLEVEL)
		? (pmove->cmd.forwardmove > 0) - (pmove->cmd.forwardmove < 0) : 0;
	pmTierInputInterrupted = (pmove->cmd.buttons & (BUTTON_TALK | BUTTON_ATTACK | BUTTON_ALT_ATTACK
		| BUTTON_BLOCK | BUTTON_TELEPORT | BUTTON_JUMP | BUTTON_GESTURE)) != 0;
	pmRawAttackButtons = pmove->cmd.buttons & (BUTTON_ATTACK|BUTTON_ALT_ATTACK);
	/* Space belongs to jump/Soar, not the double-forward melee entry. */
	pmEntryButtonHeld = (pmove->cmd.buttons & BUTTON_MELEE_ENTRY) != 0;
	if(finalTime < pmove->ps->commandTime){return;}
	if(finalTime > pmove->ps->commandTime + 1000){
		pmove->ps->commandTime = finalTime - 1000;
	}
	pmove->ps->pmove_framecount = (pmove->ps->pmove_framecount+1) & ((1<<PS_PMOVEFRAMECOUNTBITS)-1);
	while(pmove->ps->commandTime != finalTime){
		int	msec;
		msec = finalTime - pmove->ps->commandTime;
		if(pmove->pmove_fixed){
			if(msec > pmove->pmove_msec){
				msec = pmove->pmove_msec;
			}
		}
		else if(msec > 66){
			msec = 66;
		}
		pmove->cmd.serverTime = pmove->ps->commandTime + msec;
		PmoveSingle(pmove);
	}
}

