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
#include "bg_local.h"
#include "bg_shuttle.h"
#include "zeq_ai_main.h"
#include "zeq_ai_combat.h"
#include "zeq_ai_team.h"
#include "zeq_ai_dialogue.h"
#include "g_ko_drone.inc"

/*
 * r1536 limita el power level a 32767, por lo que aumentar la vida
 * numérica del bot puede desbordar el protocolo. Reducir un 20% el
 * daño entrante equivale a darle un 25% más de vida efectiva.
 */
qboolean BG_HasCloseSpeedAttacker( playerState_t *ps ) {
    int i;
    vec3_t delta, start, end;
    trace_t trace;
    gentity_t *attacker;
    for ( i = 0; i < level.maxclients; i++ ) {
        attacker = &g_entities[i];
        if ( i == ps->clientNum || !attacker->inuse || !attacker->client
            || attacker->client->ps.lockedTarget != ps->clientNum+1
            || attacker->client->ps.stats[stMeleeState] != stMeleeUsingSpeed
            || !(attacker->client->ps.bitFlags & usingMelee)
            || attacker->client->ps.timers[tmLockSightLoss] > 0
            || attacker->client->ps.timers[tmFreeze] > 0
            || (attacker->client->ps.bitFlags & (isDead | isCrashed | usingZanzoken)) ) continue;
        VectorSubtract(attacker->client->ps.origin,ps->origin,delta);
        if ( VectorLengthSquared(delta) > 80.0f*80.0f ) continue;
        VectorCopy(ps->origin,start); start[2] += ps->viewheight;
        VectorCopy(attacker->client->ps.origin,end); end[2] += attacker->client->ps.viewheight;
        trap_Trace(&trace,start,NULL,NULL,end,ps->clientNum,MASK_SHOT);
        if ( trace.fraction >= 1 || trace.entityNum == i ) return qtrue;
    }
    return qfalse;
}

qboolean BG_HasPowerContact(const playerState_t *ps,float range) {
	int i;
	trace_t trace;
	for(i=0;i<level.maxclients;i++){
		gentity_t *other=&g_entities[i];
		if(i==ps->clientNum || !other->inuse || !other->client
			|| other->client->pers.connected!=CON_CONNECTED || other->client->sess.sessionTeam==TEAM_SPECTATOR
			|| (other->client->ps.bitFlags&(isDead|isUnconcious|isCrashed|usingZanzoken))
			|| DistanceSquared(ps->origin,other->client->ps.origin)>range*range
			|| ZEQ_AI_AreAllies(&g_entities[ps->clientNum],other))continue;
		trap_Trace(&trace,ps->origin,NULL,NULL,other->client->ps.origin,ps->clientNum,MASK_SHOT);
		if(trace.fraction>=1 || trace.entityNum==i)return qtrue;
	}
	return qfalse;
}

void G_RecordMeleePressure(int victim,int attacker) {
	gclient_t *client=&level.clients[victim];
	if(client->ps.lockedTarget>0 || victim==attacker || (g_entities[victim].r.svFlags&SVF_BOT)){
		client->pers.ascMeleePressureStart=0;
		return;
	}
	if(client->pers.ascMeleePressureAttacker!=attacker || !client->pers.ascMeleePressureStart
		|| level.time-client->pers.ascMeleePressureLast>1750){
		client->pers.ascMeleePressureStart=level.time;
		client->pers.ascMeleePressureAttacker=attacker;
		client->pers.ascMeleePressureContacts=0;
	}
	if(client->pers.ascMeleePressureLast!=level.time)client->pers.ascMeleePressureContacts++;
	client->pers.ascMeleePressureLast=level.time;
}

static void ASC_LockUnderMeleePressure(gentity_t *ent) {
	gclient_t *cl=ent->client;
	int attacker=cl->pers.ascMeleePressureAttacker;
	gentity_t *other;
	if(!cl->pers.ascMeleePressureStart || cl->ps.lockedTarget>0 ||
		level.time-cl->pers.ascMeleePressureLast>1750){
		cl->pers.ascMeleePressureStart=0;
		return;
	}
	if(level.time-cl->pers.ascMeleePressureStart<1500 || cl->pers.ascMeleePressureContacts<2 || attacker<0 || attacker>=level.maxclients
		|| cl->ps.pm_type!=PM_NORMAL || (cl->ps.bitFlags&(isDead|isUnconcious|isCrashed|isTransforming)))return;
	other=&g_entities[attacker];
	if(!other->inuse || !other->client || other->client->pers.connected!=CON_CONNECTED
		|| other->client->sess.sessionTeam==TEAM_SPECTATOR || ZEQ_AI_AreAllies(ent,other)
		|| (other->client->ps.bitFlags&(isDead|isUnconcious|isCrashed|usingZanzoken)))return;
	cl->ps.lockedTarget=attacker+1;
	cl->ps.lockedPlayer=&other->client->ps;
	cl->ps.lockedPosition=&other->r.currentOrigin;
	cl->pers.ascMeleePressureStart=0;
	BG_AddPredictableEventToPlayerstate(EV_LOCKON_START,0,&cl->ps);
}

static int ascLockReacquireTarget[MAX_CLIENTS];
#include "g_transform_link.inc"
static void ASC_CloseAggressorLock( gentity_t *ent, usercmd_t *cmd ) {
    playerState_t *ps;
    gentity_t *other;
    vec3_t delta;
    trace_t trace;
    float bestDistance, distance;
    int i, best;
    ps = &ent->client->ps;
    if ( ps->lockedTarget > 0 || !(cmd->buttons & BUTTON_GESTURE)
        || (ps->pm_flags & PMF_LOCK_HELD) || ps->pm_type != PM_NORMAL
        || (ps->bitFlags & (isDead | isUnconcious | isCrashed)) ) return;
    best = -1; bestDistance = 96.0f*96.0f;
    for ( i = 0; i < level.maxclients; i++ ) {
        other = &g_entities[i];
        if ( i == ps->clientNum || !other->inuse || !other->client
            || other->client->pers.connected != CON_CONNECTED
            || other->client->sess.sessionTeam == TEAM_SPECTATOR
            || ZEQ_AI_AreAllies(ent,other)
            || other->client->ps.lockedTarget != ps->clientNum+1
            || (other->client->ps.bitFlags & (isDead | isUnconcious |
                isCrashed | usingZanzoken)) ) continue;
        VectorSubtract(other->client->ps.origin,ps->origin,delta);
        distance = VectorLengthSquared(delta);
        if ( distance > bestDistance ) continue;
        trap_Trace(&trace,ps->origin,NULL,NULL,other->client->ps.origin,ps->clientNum,MASK_SHOT);
        if ( trace.fraction < 1 && trace.entityNum != i ) continue;
        best = i; bestDistance = distance;
    }
    if ( best < 0 ) return;
    ps->lockedTarget = best+1;
    ps->lockedPlayer = &g_entities[best].client->ps;
    ps->lockedPosition = &g_entities[best].r.currentOrigin;
    ps->pm_flags |= PMF_LOCK_HELD;
    BG_AddPredictableEventToPlayerstate(EV_LOCKON_START,0,ps);
}
static int ascLockReacquireUntil[MAX_CLIENTS];
static int ascDefensiveVisualUntil[MAX_CLIENTS];
static vec3_t ascDefensiveViewerAngles[MAX_CLIENTS][MAX_CLIENTS];
static int ascSightLossTarget[MAX_CLIENTS];
static int ascSightLossSince[MAX_CLIENTS];
static int ascLookSwitchCandidate[MAX_CLIENTS];
static int ascLookSwitchSince[MAX_CLIENTS];
static int ascLookSwitchCooldown[MAX_CLIENTS];

static qboolean ASC_LockSightVisible( gentity_t *viewer, gentity_t *target,
    qboolean requireFront ) {
    vec3_t start, end, direction, forward;
    trace_t trace;
    VectorCopy( viewer->client->ps.origin, start );
    VectorCopy( target->client->ps.origin, end );
    start[2] += viewer->client->ps.viewheight;
    end[2] += target->client->ps.viewheight;
    VectorSubtract( end, start, direction );
    VectorNormalize( direction );
    /* On the teleport edge, use the facing captured before the target moved;
     * while searching, use the observer's live yaw AND pitch. This keeps the
     * retained lock from seeing through the rear of the character. */
    if ( requireFront ) {
        AngleVectors( ascDefensiveViewerAngles[(int)(target-g_entities)]
            [(int)(viewer-g_entities)], forward, NULL, NULL );
    } else {
        AngleVectors( viewer->client->ps.viewangles, forward, NULL, NULL );
    }
    if ( DotProduct( forward, direction ) < 0.65f ) return qfalse;
    trap_Trace( &trace, start, NULL, NULL, end,
        (int)( viewer - g_entities ), MASK_SHOT );
    return trace.fraction >= 1.0f || trace.entityNum == (int)( target - g_entities );
}

/* Keep the combat link/HUD while the rival is outside the live view cone.
 * Resume immediately when unobstructed sight returns; no blind 2s delay. */
static int ASC_SightLossRemaining( qboolean clearView ) {
    if ( !clearView ) {
        return 1;
    }
    return 0;
}

/* Select a visible aggressor immediately during speed/block/evade as well.
 * Charged moves and enforced stun are not transferable. Mouse and controller
 * share the horizontal usercmd heading. */
static void ASC_UpdateLookTarget( gentity_t *ent, usercmd_t *cmd ) {
    playerState_t *ps;
    gentity_t *other;
	vec3_t angles, direction, start, end, requestedForward;
    trace_t trace;
    float dot, bestDot, requestedSide, candidateSide, range;
	int index, i, best;
	qboolean actionLook=(cmd->buttons & BUTTON_LOCK_ORBIT)!=0;
    index = (int)(ent - g_entities);
    ps = &ent->client->ps;
    if ( index < 0 || index >= MAX_CLIENTS ) return;
    if ( (ent->r.svFlags & SVF_BOT) || ps->pm_type != PM_NORMAL
        || ps->lockedTarget <= 0 || ps->lockedTarget > level.maxclients
        || ps->timers[tmLockSightLoss] > 0 || ps->timers[tmFreeze] > 0
        || ps->timers[tmKnockback] > 0 || ps->timers[tmTransform] > 1
        || ( ps->stats[stMeleeState] > stMeleeIdle
            && ps->stats[stMeleeState] != stMeleeUsingSpeed
            && ps->stats[stMeleeState] != stMeleeUsingBlock
            && ps->stats[stMeleeState] != stMeleeUsingEvade )
        || ps->weaponstate != WEAPON_READY
        || (ps->bitFlags & (usingAlter | usingZanzoken | usingSoar |
            isDead | isUnconcious | isCrashed | isStruggling))
        || (cmd->buttons & (BUTTON_GESTURE | BUTTON_POWERLEVEL))
        || level.time < ascLookSwitchCooldown[index] ) {
        ascLookSwitchCandidate[index] = 0;
        return;
    }
    VectorClear(angles);
    angles[YAW] = SHORT2ANGLE(cmd->angles[YAW] + ps->delta_angles[YAW]);
	angles[PITCH]=SHORT2ANGLE(cmd->angles[PITCH]+ps->delta_angles[PITCH]);
	AngleVectors(angles,requestedForward,NULL,NULL);
    requestedSide = AngleNormalize180(angles[YAW]-ps->viewangles[YAW]);
    if ( fabs(requestedSide) < (actionLook?12.0f:0.4f) ) return;
    best = -1;
    bestDot = actionLook?.9063f:-1;
    for ( i = 0; i < level.maxclients; i++ ) {
        other = &g_entities[i];
        if ( i == index || i == ps->lockedTarget-1 || !other->inuse
            || !other->client || other->client->pers.connected != CON_CONNECTED
            || other->client->sess.sessionTeam == TEAM_SPECTATOR
            || ZEQ_AI_AreAllies(ent,other)
            || (!actionLook && other->client->ps.lockedTarget != index+1)
            || (other->client->ps.bitFlags & (usingZanzoken | isDead |
                isUnconcious | isCrashed | isTransforming | isStruggling)) ) continue;
        VectorSubtract(other->r.currentOrigin,ps->origin,direction);
        range = VectorLength(direction);
        if ( range > (actionLook?1200:900) || (!actionLook && fabs(direction[2]) > 240) ) continue;
        vectoangles(direction,angles);
        candidateSide = AngleNormalize180(angles[YAW]-ps->viewangles[YAW]);
        if (!actionLook && (fabs(candidateSide) < 5 || candidateSide*requestedSide <= 0)) continue;
		VectorNormalize(direction);
        dot = actionLook?DotProduct(direction,requestedForward):180.0f-fabs(candidateSide);
        if ( dot <= bestDot ) continue;
        VectorCopy(ps->origin,start);
        start[2] += ps->viewheight;
        VectorCopy(other->r.currentOrigin,end);
        end[2] += other->client->ps.viewheight;
        trap_Trace(&trace,start,NULL,NULL,end,index,MASK_SHOT);
        if ( trace.fraction < 1 && trace.entityNum != i ) continue;
        best = i;
        bestDot = dot;
    }
    if ( best < 0 ) { ascLookSwitchCandidate[index] = 0; return; }
    if ( ascLookSwitchCandidate[index] != best+1 ) {
        ascLookSwitchCandidate[index] = best+1;
        ascLookSwitchSince[index] = level.time;
    }
    /* No deliberate dwell: the next authoritative command selects the rival.
     * Detach only the previous reciprocal pair, never a third-party pair. */
    if ( ps->lockedPlayer && ps->lockedPlayer->lockedTarget == index+1
        && (ps->bitFlags & usingMelee) ) {
        ps->lockedPlayer->stats[stMeleeState] = stMeleeInactive;
        ps->lockedPlayer->bitFlags &= ~usingMelee;
        ps->lockedPlayer->powerups[PW_DRIFTING] = 0;
    }
    ps->powerups[PW_DRIFTING] = 0;
    other = &g_entities[best];
    ps->lockedTarget = best+1;
    ps->lockedPosition = &other->r.currentOrigin;
    ps->lockedPlayer = &other->client->ps;
    if ( !(ps->bitFlags & usingMelee) ) ps->stats[stMeleeState] = stMeleeInactive;
    ps->lockedPlayerData[lkPowerCurrent] = other->client->ps.powerLevel[plCurrent];
    ps->lockedPlayerData[lkPowerHealth] = other->client->ps.powerLevel[plHealth];
    ps->lockedPlayerData[lkPowerMaximum] = other->client->ps.powerLevel[plMaximum];
    other->client->ps.bitFlags |= isTargeted;
    ascLookSwitchCandidate[index] = 0;
    ascLookSwitchCooldown[index] = level.time + (actionLook?400:120);
    ascLockReacquireTarget[index] = 0;
}

static void ASC_UpdateLockSightLoss( gentity_t *ent ) {
    playerState_t *ps;
    gentity_t *target;
    int clientNum, targetNum;
    qboolean clearView;
    clientNum = (int)( ent - g_entities );
    if ( clientNum < 0 || clientNum >= MAX_CLIENTS || !ent->client ) return;
    ps = &ent->client->ps;
    targetNum = ps->lockedTarget - 1;
    if ( targetNum < 0 || targetNum >= level.maxclients
        || ps->pm_type == PM_SPECTATOR
        || ( ps->bitFlags & ( isDead | isUnconcious | isCrashed ) ) ) {
        ascSightLossTarget[clientNum] = 0;
        ascSightLossSince[clientNum] = 0;
        ps->timers[tmLockSightLoss] = 0;
        return;
    }
    target = &g_entities[targetNum];
    if ( !target->inuse || !target->client
        || target->client->pers.connected != CON_CONNECTED
        || ( target->client->ps.bitFlags & ( isDead | isUnconcious ) ) ) {
        ascSightLossTarget[clientNum] = 0;
        ps->timers[tmLockSightLoss] = 0;
        return;
    }
    if ( ascSightLossTarget[clientNum] != ps->lockedTarget ) {
        ascSightLossTarget[clientNum] = 0;
        ascSightLossSince[clientNum] = 0;
        ps->timers[tmLockSightLoss] = 0;
    }
    if ( ascSightLossTarget[clientNum] ) {
        /* The retained link reacquires only when the target returns to the
         * current visual cone and clear line of sight. */
        clearView = !( target->client->ps.bitFlags & usingZanzoken )
            && ASC_LockSightVisible( ent, target, qfalse );
        ps->timers[tmLockSightLoss] = ASC_SightLossRemaining( clearView );
        if ( !ps->timers[tmLockSightLoss] ) {
            ascSightLossTarget[clientNum] = 0;
            ascSightLossSince[clientNum] = 0;
        } else if(level.time-ascSightLossSince[clientNum]>=15000) {
            /* Release only this observer's lost link, not a third party's. */
            ps->lockedTarget=0;ps->lockedPlayer=NULL;ps->lockedPosition=NULL;
            ps->timers[tmLockSightLoss]=0;
            ascSightLossTarget[clientNum]=ascSightLossSince[clientNum]=0;
        }
        return;
    }
    if ( ascDefensiveVisualUntil[targetNum] > level.time
        && ((target->client->ps.bitFlags & usingZanzoken)
            || !ASC_LockSightVisible( ent, target, qtrue )) ) {
        ascSightLossTarget[clientNum] = ps->lockedTarget;
        ascSightLossSince[clientNum] = level.time;
        ps->timers[tmLockSightLoss] = 1;
    }
}

static int ascForwardTapTime[MAX_CLIENTS];
static qboolean ascForwardKeyHeld[MAX_CLIENTS];

void ASC_ClearSpawnLock( gentity_t *ent ) {
	int clientNum;
	if ( !ent || !ent->client ) return;
	clientNum = (int)( ent - g_entities );
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) return;
	ascForwardTapTime[clientNum]=0;
	ascForwardKeyHeld[clientNum]=qfalse;
	ascLockReacquireTarget[clientNum] = 0;
	memset(&ascTransformLives[clientNum],0,sizeof(ascTransformLives[clientNum]));
	ascLockReacquireUntil[clientNum] = 0;
	ascDefensiveVisualUntil[clientNum] = 0;
	ascLookSwitchCandidate[clientNum] = 0;
	ascLookSwitchSince[clientNum] = 0;
	ascLookSwitchCooldown[clientNum] = 0;
	ascSightLossTarget[clientNum] = 0;
	ascSightLossSince[clientNum] = 0;
	ent->client->ps.timers[tmLockSightLoss] = 0;
	ent->client->ps.timers[tmCombatFlow] = 0;
	ent->client->ps.powerups[PW_GUARD_CONTACT] = 0;
	ent->client->ps.timers[tmParryWindow] = 0;
	ent->client->ps.timers[tmParryPose] = 0;
	ent->client->ps.pm_flags &= ~PMF_BLOCK_HELD;
	ent->client->ps.pm_flags &= ~PMF_ENTRY_HELD;
	ent->client->ps.lockedTarget = 0;
	ent->client->ps.lockedPlayer = NULL;
	ent->client->ps.lockedPosition = NULL;
	memset( ent->client->ps.lockedPlayerData, 0,
		sizeof( ent->client->ps.lockedPlayerData ) );
}
static int ascSoarInterceptUntil[MAX_CLIENTS];
static int ascSoarCaptureUntil[MAX_CLIENTS];
static int ascSoarEscapeLockUntil[MAX_CLIENTS];
static int ascSoarPursuitVictim[MAX_CLIENTS];
static int ascSoarCapturedBy[MAX_CLIENTS];
static int ascSoarRadarHiddenUntil[MAX_CLIENTS];
static int ascSoarRadarHiddenSpawn[MAX_CLIENTS];
static int ascSoarRadarHiddenSession[MAX_CLIENTS];
static int ascSoarPursuitExpires[MAX_CLIENTS];
static qboolean ascSoarTeleportUsed[MAX_CLIENTS];
static qboolean ascSoarPursuitChargeTaken[MAX_CLIENTS];
static int ascSoarPursuitDamageEvent[MAX_CLIENTS];
static int ascSoarCaptureTarget[MAX_CLIENTS];
static int ascSoarApproachCameraUntil[MAX_CLIENTS];
static qboolean ascSoarApproachCameraTriggered[MAX_CLIENTS];
static int ascSoarCinematicStarted[MAX_CLIENTS];

#define ASC_SOAR_INTERCEPT_COOLDOWN 1200
#define ASC_SOAR_STRIKE_RADIUS 200.0f
#define ASC_SOAR_PURSUIT_TIME ASC_SOAR_PURSUIT_WINDOW_MS
#define ASC_SOAR_CAPTURE_INPUT_TIME 700
#define ASC_SOAR_APPROACH_CAMERA_DISTANCE 1800.0f
#define ASC_SOAR_APPROACH_CAMERA_TIME 1800
#define ASC_SOAR_ESCAPE_LOCK_TIME 3000

static float ASC_SoarPowerSpeed( const playerState_t *ps ) {
	float speed;

	speed = ( ps->powerLevel[plCurrent] / 60.0f ) + ps->stats[stSpeed];
	/* Mouse3 adds the same extra Space-flight advantage used by pmove. */
	if ( ps->bitFlags & usingBoost ) speed *= 1.5f;
	return speed;
}

#include "g_human_escape.inc"

/* Open only from tactical retreat or the bot's validated, sustained detection
 * of its recent human opponent escaping. Never select a passing Soar target. */
void G_BeginSoarPursuit( gentity_t *fugitive, gentity_t *pursuer ) {
	int fugitiveNum,pursuerNum;
	playerState_t *fugitivePS,*pursuerPS;
	if (ASC_TournamentEnabled()) return;
	if (!fugitive || !pursuer || !fugitive->client || !pursuer->client
		|| ((fugitive->r.svFlags & SVF_BOT) && !ZEQ_AI_IsFleeing(fugitive))
		|| (!(fugitive->r.svFlags & SVF_BOT)
			&& (!(pursuer->r.svFlags & SVF_BOT)
				|| !(fugitive->client->ps.bitFlags & usingSoar)
				|| !ASC_HumanEscapePairValid(fugitive,pursuer)
				|| !ascHumanEscapes[fugitive-g_entities].since
				|| level.time-ascHumanEscapes[fugitive-g_entities].since<600))
		|| fugitive->client->pers.connected!=CON_CONNECTED
		|| pursuer->client->pers.connected!=CON_CONNECTED
		|| fugitive->client->sess.sessionTeam==TEAM_SPECTATOR
		|| pursuer->client->sess.sessionTeam==TEAM_SPECTATOR
		|| (fugitive->client->ps.bitFlags&(isDead|isUnconcious|isCrashed))
		|| (pursuer->client->ps.bitFlags&(isDead|isUnconcious|isCrashed))
		|| (fugitive->client->ps.eFlags & EF_SPAWN_PROTECTED)
		|| ZEQ_AI_AreAllies(fugitive,pursuer)) return;
	fugitiveNum=(int)(fugitive-g_entities);
	pursuerNum=(int)(pursuer-g_entities);
	if (fugitiveNum<0 || fugitiveNum>=level.maxclients
		|| pursuerNum<0 || pursuerNum>=level.maxclients
		|| ascSoarCapturedBy[fugitiveNum] || ascSoarPursuitVictim[pursuerNum]
		|| ascSoarCapturedBy[pursuerNum] || ascSoarPursuitVictim[fugitiveNum]
		|| fugitive->client->ps.stats[stSoarRecovery]>0
		|| pursuer->client->ps.stats[stSoarRecovery]>0) return;
	fugitivePS=&fugitive->client->ps;
	pursuerPS=&pursuer->client->ps;
	/* Soar alone is never enough to choose a victim. Pursuit is the continuation
	 * of this exact fight, so the player must have had the fleeing bot locked. */
	if ( ((fugitive->r.svFlags & SVF_BOT) && pursuerPS->lockedTarget != fugitiveNum + 1)
		|| pursuerPS->timers[tmLockSightLoss]>0
		|| !ASC_LockSightVisible(pursuer,fugitive,qfalse)
		|| BG_ZCounterRole( pursuerPS ) || BG_ZCounterRole( fugitivePS ) ) return;
	ascSoarPursuitVictim[pursuerNum]=fugitiveNum+1;
	ascSoarCapturedBy[fugitiveNum]=pursuerNum+1;
	ascSoarPursuitExpires[pursuerNum]=level.time+ASC_SOAR_PURSUIT_TIME;
	ascSoarTeleportUsed[pursuerNum]=qfalse;
	ascSoarPursuitChargeTaken[pursuerNum]=qfalse;
	ascSoarPursuitDamageEvent[pursuerNum]=pursuerPS->damageEvent;
	ascSoarApproachCameraUntil[pursuerNum]=0;
	ascSoarApproachCameraTriggered[pursuerNum]=qfalse;
	ascSoarCinematicStarted[pursuerNum]=level.time;
	pursuerPS->stats[stSoarPursuitTime]=ASC_SOAR_PURSUIT_TIME;
	pursuerPS->stats[stSoarPursuitTarget]=fugitiveNum+1;
	fugitivePS->stats[stSoarPursuitTime]=ASC_SOAR_PURSUIT_TIME;
	fugitivePS->stats[stSoarPursuitTarget]=-(pursuerNum+1);
	pursuerPS->lockedTarget=0;
	pursuerPS->lockedPosition=NULL;
	pursuerPS->lockedPlayer=NULL;
	pursuerPS->timers[tmLockSightLoss]=0;
}

#include "g_zcounter.inc"


qboolean G_SoarRadarHidden(gentity_t *ent) {
	int clientNum;
	if (!ent || !ent->client) return qfalse;
	clientNum=(int)(ent-g_entities);
	if (clientNum<0 || clientNum>=level.maxclients) return qfalse;
	return ent->client->pers.connected==CON_CONNECTED
		&& ent->client->sess.sessionTeam!=TEAM_SPECTATOR
		&& !(ent->client->ps.bitFlags & (isDead|isUnconcious|isCrashed))
		&& level.time<ascSoarRadarHiddenUntil[clientNum]
		&& ent->client->pers.enterTime==ascSoarRadarHiddenSession[clientNum]
		&& ent->client->ps.persistant[PERS_SPAWN_COUNT]==ascSoarRadarHiddenSpawn[clientNum];
}

static qboolean ASC_SoarStrikeVisible(gentity_t *attacker, gentity_t *victim) {
	trace_t trace;
	vec3_t travel,relative,closest,start;
	float lengthSquared,fraction;
	/* Test the whole movement segment. At Soar speed a fighter can cross
	 * the contact radius between server frames and finish behind the rival. */
	VectorCopy(attacker->client->oldOrigin,start);
	VectorSubtract(attacker->client->ps.origin,start,travel);
	VectorSubtract(victim->client->ps.origin,start,relative);
	lengthSquared=VectorLengthSquared(travel);
	fraction=lengthSquared>0 ? Com_Clamp(0,1,DotProduct(relative,travel)/lengthSquared) : 0;
	VectorMA(start,fraction,travel,closest);
	if (DistanceSquared(closest,victim->client->ps.origin)
		> ASC_SOAR_STRIKE_RADIUS * ASC_SOAR_STRIKE_RADIUS) return qfalse;
	/* A physical near-contact is sufficient: after overshooting, the camera
	 * can already face away although this segment did reach the opponent. */
	if (!(attacker->client->ps.bitFlags & usingSoar)) return qfalse;
	trap_Trace(&trace,closest,NULL,NULL,
		victim->client->ps.origin,(int)(attacker-g_entities),MASK_SOLID);
	return trace.fraction >= 1.0f;
}

/* Receiving an opponent's hit breaks the chase before pmove can suppress
 * lock-on again. The normal Soar recovery stat is deliberately untouched. */
static qboolean ASC_CancelSoarPursuitOnInterception( gentity_t *pursuer ) {
	gentity_t *fugitive;
	gentity_t *source;
	playerState_t *ps;
	int pursuerNum, fugitiveNum, sourceNum;

	if ( !pursuer || !pursuer->client ) return qfalse;
	pursuerNum = (int)( pursuer - g_entities );
	if ( pursuerNum < 0 || pursuerNum >= MAX_CLIENTS
		|| !ascSoarPursuitVictim[pursuerNum] ) return qfalse;
	ps = &pursuer->client->ps;
	if ( ps->damageEvent == ascSoarPursuitDamageEvent[pursuerNum] ) return qfalse;
	ascSoarPursuitDamageEvent[pursuerNum] = ps->damageEvent;
	sourceNum = ps->persistant[PERS_ATTACKER];
	if ( sourceNum < 0 || sourceNum >= level.maxclients
		|| sourceNum == pursuerNum ) return qfalse;
	source = &g_entities[sourceNum];
	if ( !source->inuse || !source->client
		|| source->client->pers.connected != CON_CONNECTED
		|| ZEQ_AI_AreAllies( pursuer, source ) ) return qfalse;

	fugitiveNum = ascSoarPursuitVictim[pursuerNum] - 1;
	fugitive = fugitiveNum >= 0 && fugitiveNum < level.maxclients
		? &g_entities[fugitiveNum] : NULL;
	ascSoarPursuitVictim[pursuerNum] = 0;
	ascSoarPursuitExpires[pursuerNum] = 0;
	ascSoarPursuitChargeTaken[pursuerNum] = qfalse;
	ascSoarPursuitDamageEvent[pursuerNum] = 0;
	ascSoarCapturedBy[pursuerNum] = 0;
	ps->stats[stSoarPursuitTime] = 0;
	ps->stats[stSoarPursuitTarget] = 0;
	ps->lockedTarget = 0;
	ps->lockedPlayer = NULL;
	ps->lockedPosition = NULL;
	ps->pm_flags &= ~PMF_LOCK_HELD;
	if ( fugitive && fugitive->client ) {
		if ( ascSoarCapturedBy[fugitiveNum] == pursuerNum + 1 )
			ascSoarCapturedBy[fugitiveNum] = 0;
		fugitive->client->ps.stats[stSoarPursuitTime] = 0;
		fugitive->client->ps.stats[stSoarPursuitTarget] = 0;
	}
	return qtrue;
}

/* Pursuit flight is homing, independent of mouse movement. Keep ordinary
 * Soar camera steering unchanged outside the active chase. */
static void ASC_SteerSoarPursuit( gentity_t *pursuer, usercmd_t *cmd ) {
	gentity_t *target;
	vec3_t direction, angles;
	int pursuerNum, targetNum;
	if ( !pursuer || !pursuer->client || !cmd ) return;
	pursuerNum = (int)( pursuer - g_entities );
	if ( pursuerNum < 0 || pursuerNum >= MAX_CLIENTS
		|| !ascSoarPursuitVictim[pursuerNum] ) return;
	if ( !( pursuer->client->ps.bitFlags & usingSoar )
		&& !( cmd->buttons & BUTTON_JUMP ) ) return;
	targetNum = ascSoarPursuitVictim[pursuerNum] - 1;
	if ( targetNum < 0 || targetNum >= level.maxclients ) return;
	target = &g_entities[targetNum];
	if ( !target->inuse || !target->client ) return;
	VectorSubtract( target->client->ps.origin, pursuer->client->ps.origin, direction );
	if ( VectorNormalize( direction ) == 0 ) return;
	vectoangles( direction, angles );
	cmd->angles[PITCH] = ANGLE2SHORT( angles[PITCH] )
		- pursuer->client->ps.delta_angles[PITCH];
	cmd->angles[YAW] = ANGLE2SHORT( angles[YAW] )
		- pursuer->client->ps.delta_angles[YAW];
	if ( pursuer->client->ps.bitFlags & usingSoar ) {
		cmd->forwardmove = 127;
		cmd->rightmove = 0;
		cmd->upmove = 0;
	}
}

static void ASC_UpdateSoarPursuit( gentity_t *attacker ) {
	gentity_t *victim;
	int attackerNum;
	int victimNum;

	if ( !attacker || !attacker->client ) return;
	attackerNum = (int)( attacker - g_entities );
	if ( attackerNum < 0 || attackerNum >= MAX_CLIENTS ) return;
	if ( !ascSoarPursuitVictim[attackerNum] ) return;
	if ( ASC_CancelSoarPursuitOnInterception( attacker ) ) return;
	if ( attacker->client->ps.bitFlags & usingZanzoken ) {
		ascSoarTeleportUsed[attackerNum] = qtrue;
	}

	victimNum = ascSoarPursuitVictim[attackerNum] - 1;
	victim = victimNum >= 0 && victimNum < level.maxclients
		? &g_entities[victimNum] : NULL;
	if ( !victim || !victim->client
		|| attacker->client->pers.connected != CON_CONNECTED
		|| attacker->client->sess.sessionTeam == TEAM_SPECTATOR
		|| (attacker->client->ps.bitFlags & (isDead | isUnconcious | isCrashed))
		|| victim->client->pers.connected != CON_CONNECTED
		|| victim->client->sess.sessionTeam == TEAM_SPECTATOR
		|| ZEQ_AI_AreAllies(attacker,victim)
		|| victim->client->ps.bitFlags & ( isDead | isUnconcious | isCrashed )
		|| level.time >= ascSoarPursuitExpires[attackerNum] ) {
		/* Only an expired, otherwise valid chase grants escape. Death,
		 * disconnects and a cancelled flight never award concealment. */
		if (ascSoarPursuitExpires[attackerNum]>0
			&& level.time>=ascSoarPursuitExpires[attackerNum]
			&& victim && victim->client
			&& attacker->client->pers.connected==CON_CONNECTED
			&& attacker->client->sess.sessionTeam!=TEAM_SPECTATOR
			&& !(attacker->client->ps.bitFlags & (isDead|isUnconcious|isCrashed))
			&& victim->client->pers.connected==CON_CONNECTED
			&& victim->client->sess.sessionTeam!=TEAM_SPECTATOR
			&& !(victim->client->ps.bitFlags & (isDead|isUnconcious|isCrashed))
			&& !ZEQ_AI_AreAllies(attacker,victim)) {
			ascSoarRadarHiddenUntil[victimNum]=level.time+20000;
			attacker->client->ps.stats[stSoarRecovery]=ASC_SOAR_RECOVERY_MS;
			attacker->client->ps.stats[stSoarRecoveryBoost]=0;
			attacker->client->ps.stats[stZanzokenCharges]=0;
			attacker->client->ps.timers[tmZanzokenRecharge]=ASC_ZANZOKEN_RECHARGE_MS;
			ascSoarRadarHiddenSpawn[victimNum]=victim->client->ps.persistant[PERS_SPAWN_COUNT];
			ascSoarRadarHiddenSession[victimNum]=victim->client->pers.enterTime;
			ZEQ_AI_OnSoarPursuitExpired(victim,attacker);
		}
		ascSoarPursuitVictim[attackerNum] = 0;
		ascSoarPursuitExpires[attackerNum] = 0;
		ascSoarApproachCameraUntil[attackerNum] = 0;
		ascSoarPursuitChargeTaken[attackerNum] = qfalse;
		ascSoarPursuitDamageEvent[attackerNum] = 0;
		if ( victimNum >= 0 && victimNum < MAX_CLIENTS ) {
			if (ascSoarCapturedBy[victimNum] == attackerNum+1)
				ascSoarCapturedBy[victimNum] = 0;
		}
		return;
	}
	if ((attacker->client->ps.bitFlags & usingSoar)
		&& !ascSoarPursuitChargeTaken[attackerNum]) {
		if (attacker->client->ps.stats[stSoarCharges]<=0) {
			ascSoarPursuitVictim[attackerNum]=0;
			ascSoarPursuitExpires[attackerNum]=0;
			ascSoarApproachCameraUntil[attackerNum]=0;
			ascSoarPursuitDamageEvent[attackerNum]=0;
			if (ascSoarCapturedBy[victimNum]==attackerNum+1)
				ascSoarCapturedBy[victimNum]=0;
			return;
		}
		BG_SpendSpecialCharge(&attacker->client->ps);
		ascSoarPursuitChargeTaken[attackerNum]=qtrue;
	}

	/* Start with the standard pursuit cinematic. Once it has established the
	 * chase, switch to the close configured director shot featuring the fugitive. */
	if ( !ascSoarApproachCameraTriggered[attackerNum]
		&& (attacker->client->ps.bitFlags & usingSoar)
		&& level.time - ascSoarCinematicStarted[attackerNum] >= 900
		&& DistanceSquared(attacker->client->ps.origin,victim->client->ps.origin)
			<= ASC_SOAR_APPROACH_CAMERA_DISTANCE * ASC_SOAR_APPROACH_CAMERA_DISTANCE ) {
		/* The camera performs its own collision clipping; don't suppress the cut
		 * just because a map prop briefly blocks this server-side point trace. */
		ascSoarApproachCameraTriggered[attackerNum]=qtrue;
		ascSoarApproachCameraUntil[attackerNum]=level.time+ASC_SOAR_APPROACH_CAMERA_TIME;
	}
	attacker->client->ps.lockedTarget = 0;
	attacker->client->ps.lockedPosition = NULL;
	attacker->client->ps.lockedPlayer = NULL;
	if ((attacker->client->ps.bitFlags & usingSoar)
		&& ASC_SoarStrikeVisible(attacker,victim)) {
		ASC_CompleteSoarIntercept( attacker, victim );
	}
}

/* Snapshot-only presentation: positive target = pursuing, negative = escaping.
 * Existing stats slots preserve the packet structure and protocol revision. */
static void ASC_PublishSoarPursuit(gentity_t *ent) {
	int clientNum,pursuer,remaining;
	playerState_t *ps;
	if ( ASC_ZPublishClient( ent ) ) return;
	clientNum=(int)(ent-g_entities);
	ps=&ent->client->ps;
	if (ps->stats[stSoarPursuitTarget]==ASC_SOAR_CAPTURE_CAMERA_SENTINEL
		&& ps->timers[tmFreeze]>0) {
		ps->stats[stSoarPursuitTime]=ps->timers[tmFreeze];
		return;
	}
	if ( ps->stats[stSoarPursuitTarget] == ASC_SOAR_CAPTURE_CAMERA_SENTINEL ) {
		int capturedTarget = ascSoarCaptureTarget[clientNum] - 1;
		if ( capturedTarget >= 0 && capturedTarget < level.maxclients
			&& g_entities[capturedTarget].inuse
			&& g_entities[capturedTarget].client
			&& !( ps->bitFlags & ( isDead | isUnconcious | isCrashed ) ) ) {
			gentity_t *target = &g_entities[capturedTarget];
			ps->lockedTarget = capturedTarget + 1;
			ps->lockedPosition = G_VehicleAim(target);
			ps->lockedPlayer = &target->client->ps;
			ps->pm_flags |= PMF_LOCK_HELD;
			ps->lockedPlayerData[lkPowerCurrent] = target->client->ps.powerLevel[plCurrent];
			ps->lockedPlayerData[lkPowerHealth] = target->client->ps.powerLevel[plHealth];
			ps->lockedPlayerData[lkPowerMaximum] = target->client->ps.powerLevel[plMaximum];
			target->client->ps.bitFlags |= isTargeted;
		}
		ascSoarCaptureTarget[clientNum] = 0;
	}
	ps->stats[stSoarPursuitTime]=0;
	ps->stats[stSoarPursuitTarget]=0;
	pursuer=ascSoarPursuitVictim[clientNum]?clientNum:ascSoarCapturedBy[clientNum]-1;
	if (pursuer>=0 && pursuer<level.maxclients && ascSoarPursuitVictim[pursuer]
		&& (pursuer==clientNum || ascSoarPursuitVictim[pursuer]==clientNum+1)) {
		remaining=ascSoarPursuitExpires[pursuer]-level.time;
		if (remaining>0) {
			if (remaining>ASC_SOAR_PURSUIT_TIME) remaining=ASC_SOAR_PURSUIT_TIME;
			ps->stats[stSoarPursuitTime]=remaining;
			/* The client already directs its shots from the regular role. Keep
			 * the full pursuit clock and role stable for AI and prediction. */
			ps->stats[stSoarPursuitTarget]=pursuer==clientNum
				? ascSoarPursuitVictim[pursuer] : -(pursuer+1);
			return;
		}
	}

	/* The regular transform animation temporarily drops lock-on. Reuse the
	 * replicated camera-state slots to direct a short close shot at that exact
	 * rival; normal lock reacquisition restores the combat camera afterward. */
	if ( clientNum >= 0 && clientNum < MAX_CLIENTS
		&& ascLockReacquireTarget[clientNum] > 0 ) {
		int targetNum = ascLockReacquireTarget[clientNum] - 1;
		if ( ASC_TransformLinkUsable(clientNum,targetNum,ascLockReacquireUntil[clientNum]) ) {
			gentity_t *transforming = &g_entities[targetNum];
			if ( transforming->inuse && transforming->client
				&& ( transforming->client->ps.bitFlags & isTransforming ) ) {
				remaining = transforming->client->ps.timers[tmTransform];
				if ( remaining < 100 ) remaining = 100;
				ps->stats[stSoarPursuitTime] = remaining;
				ps->stats[stSoarPursuitTarget] = ASC_TRANSFORM_CAMERA_BASE
					+ targetNum + 1;
			}
		}
	}
}



static void ASC_ApplySoarCaptureInputLock( gentity_t *ent, usercmd_t *ucmd ) {
	gentity_t *soarTarget;
	int clientNum;
	int targetNum;
	float distanceSquared;
	vec3_t distance;

	if ( !ent || !ent->client || !ucmd ) return;
	clientNum = (int)( ent - g_entities );
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) return;

	/* Enforce the same distance-and-reserve rule after the AI command has been
	 * assembled. Flight suppresses fatigue regeneration, so continuous aura
	 * made pursuers arrive depleted and unable to capture. */
	if ( ( ent->r.svFlags & SVF_BOT )
		&& ( ent->client->ps.bitFlags & usingSoar )
		&& ent->client->ps.powerLevel[plMaximum] > 0 ) {
		targetNum = ent->client->ps.lockedTarget - 1;
		soarTarget = targetNum >= 0 && targetNum < level.maxclients
			? &g_entities[targetNum] : NULL;
		if ( soarTarget && soarTarget->client
			&& ( soarTarget->client->ps.bitFlags & usingSoar )
			&& !ZEQ_AI_AreAllies( ent, soarTarget ) ) {
			VectorSubtract( soarTarget->client->ps.origin,
				ent->client->ps.origin, distance );
			distanceSquared = VectorLengthSquared( distance );
			if ( ( ent->client->ps.states & canBoost )
				&& ent->client->ps.powerLevel[plFatigue] * 100
					> ent->client->ps.powerLevel[plMaximum] * 45
				&& distanceSquared > ( 1000.0f * 1000.0f ) ) {
				ucmd->buttons |= BUTTON_BOOST;
			} else {
				ucmd->buttons &= ~BUTTON_BOOST;
			}
		}
	}
	if ( !( ent->client->ps.bitFlags & usingFlight )
		&& !ascSoarPursuitVictim[clientNum] ) {
		ascSoarTeleportUsed[clientNum] = qfalse;
	}
	/* One optional Zanzoken per active pursuit. Normal teleports outside this
	 * short capture window are never blocked by the chase mechanic. */
	if ( ascSoarPursuitVictim[clientNum]
		&& ascSoarTeleportUsed[clientNum]
		&& !( ent->client->ps.bitFlags & usingZanzoken ) ) {
		ucmd->buttons &= ~BUTTON_TELEPORT;
	}

	/* Capturing a fugitive never drives the pursuer. The player may close the
	 * remaining distance with normal flight or spend the one optional flight
	 * Zanzoken manually. Only the captured victim is input-locked below. */

	if ( level.time < ascSoarCaptureUntil[clientNum] ) {
		ucmd->buttons &= ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK | BUTTON_BLOCK
			| BUTTON_BOOST | BUTTON_JUMP | BUTTON_TELEPORT );
		ucmd->forwardmove = 0;
		ucmd->rightmove = 0;
		ucmd->upmove = 0;
		ent->client->ps.bitFlags &= ~( usingSoar | usingBoost | usingBlock | isPreparing );
		if ( ascSoarCapturedBy[clientNum] ) {
			ent->client->ps.bitFlags &= ~usingFlight;
			VectorClear( ent->client->ps.velocity );
		}
	} else if ( level.time < ascSoarEscapeLockUntil[clientNum] ) {
		/* Temporary core cooldown. The future rechargeable flight resource can
		 * replace this timer without changing the capture itself. */
		ucmd->buttons &= ~( BUTTON_JUMP | BUTTON_BOOST );
		ucmd->upmove = 0;
		ent->client->ps.bitFlags &= ~( usingSoar | usingBoost );
	}

}

/*===============
P_DamageFeedback
===============*/
void P_DamageFeedback( gentity_t *player ) {
	gclient_t	*client;
	float	count;
	vec3_t	angles;

	client = player->client;
	// total points of damage shot at the player this frame
	if (client->damage_blood>0) client->pers.profileTookDamage=qtrue;
	count = client->damage_blood; // + client->damage_armor;
	if ( count == 0 ) { // didn't take any damage
		// ADDING FOR ZEQ2
		// but we DO need to reset this to 0 for the deductHP to work!
		client->ps.damageCount = 0;
		return;		
	}

	if ( count > 255 ) {
		count = 255;
	}

	// send the information to the client

	// world damage (falling, slime, etc) uses a special code
	// to make the blend blob centered instead of positional
	if ( client->damage_fromWorld ) {
		client->ps.damagePitch = 255;
		client->ps.damageYaw = 255;

		client->damage_fromWorld = qfalse;
	} else {
		vectoangles( client->damage_from, angles );
		client->ps.damagePitch = angles[PITCH]/360.0 * 256;
		client->ps.damageYaw = angles[YAW]/360.0 * 256;
	}

	// play an apropriate pain sound
	if ( (level.time > player->pain_debounce_time) && !(player->flags & FL_GODMODE) ) {
		player->pain_debounce_time = level.time + 700;
		G_AddEvent( player, EV_PAIN, player->powerLevelTotal );
		client->ps.damageEvent++;
	}


	client->ps.damageCount = count;

	//
	// clear totals
	//
	client->damage_blood = 0;
	//client->damage_armor = 0;
	client->damage_knockback = 0;
}



/*
=============
P_WorldEffects

Check for lava / slime contents and drowning
=============
*/
void P_WorldEffects( gentity_t *ent ) {}



/*
===============
G_SetClientSound
===============
*/
void G_SetClientSound( gentity_t *ent ) {
	ent->client->ps.loopSound = 0;
}



//==============================================================

/*
==============
ClientImpacts
==============
*/
void ClientImpacts( gentity_t *ent, pmove_t *pm ) {
	int		i, j;
	trace_t	trace;
	gentity_t	*other;

	memset( &trace, 0, sizeof( trace ) );
	for (i=0 ; i<pm->numtouch ; i++) {
		for (j=0 ; j<i ; j++) {
			if (pm->touchents[j] == pm->touchents[i] ) {
				break;
			}
		}
		if (j != i) {
			continue;	// duplicated
		}
		other = &g_entities[ pm->touchents[i] ];

		if ( ( ent->r.svFlags & SVF_BOT ) && ( ent->touch ) ) {
			ent->touch( ent, other, &trace );
		}

		if ( !other->touch ) {
			continue;
		}

		other->touch( other, ent, &trace );
	}

}

/*
============
G_TouchTriggers

Find all trigger entities that ent's current position touches.
Spectators will only interact with teleporters.
============
*/
void	G_TouchTriggers( gentity_t *ent ) {
	int			i, num;
	int			touch[MAX_GENTITIES];
	gentity_t	*hit;
	trace_t		trace;
	vec3_t		mins, maxs;
	static vec3_t	range = { 40, 40, 52 };

	if ( !ent->client ) {
		return;
	}

#if MAPLENSFLARES	// JUHOX: never touch triggers in lens flare editor
	if (g_editmode.integer == EM_mlf) return;
#endif
	VectorSubtract( ent->client->ps.origin, range, mins );
	VectorAdd( ent->client->ps.origin, range, maxs );

	num = trap_EntitiesInBox( mins, maxs, touch, MAX_GENTITIES );

	// can't use ent->absmin, because that has a one unit pad
	VectorAdd( ent->client->ps.origin, ent->r.mins, mins );
	VectorAdd( ent->client->ps.origin, ent->r.maxs, maxs );

	for ( i=0 ; i<num ; i++ ) {
		hit = &g_entities[touch[i]];

		if ( !hit->touch && !ent->touch ) {
			continue;
		}
		if ( !( hit->r.contents & CONTENTS_TRIGGER ) ) {
			continue;
		}

		// ignore most entities if a spectator
		if ( ent->client->sess.sessionTeam == TEAM_SPECTATOR ) {
			if ( hit->s.eType != ET_TELEPORT_TRIGGER &&
				// this is ugly but adding a new ET_? type will
				// most likely cause network incompatibilities
				hit->touch != Touch_DoorTrigger) {
				continue;
			}
		}

		if ( !trap_EntityContact( mins, maxs, hit ) ) {
				continue;
		}
		memset( &trace, 0, sizeof(trace) );

		if ( hit->touch ) {
			hit->touch (hit, ent, &trace);
		}

		if ( ( ent->r.svFlags & SVF_BOT ) && ( ent->touch ) ) {
			ent->touch( ent, hit, &trace );
		}
	}

	// if we didn't touch a jump pad this pmove frame
	if ( ent->client->ps.jumppad_frame != ent->client->ps.pmove_framecount ) {
		ent->client->ps.jumppad_frame = 0;
		ent->client->ps.jumppad_ent = 0;
	}
}

/*
 * Modos de cámara propios de ZEQ2: Ascendant.
 *
 * El valor se envía a cgame mediante "asc_cam" para que el cliente
 * pueda aplicar la cámara cinematográfica sin modificar playerState.
 */
#define ASCENDANT_SPEC_CAMERA_PLAYER		0
#define ASCENDANT_SPEC_CAMERA_DIRECTOR		1



static void AscendantSendSpectatorCameraMode(
	gentity_t *ent
) {
	int clientNum;

	if ( !ent || !ent->client ) {
		return;
	}

	clientNum = (int)( ent - g_entities );

	trap_SendServerCommand(
		clientNum,
		va(
			"asc_cam %d",
			ent->client->ascendantSpectatorCameraMode
		)
	);
}

void AscendantSetSpectatorCameraMode(
	gentity_t *ent,
	int mode
) {
	if ( !ent || !ent->client
		|| ent->client->sess.sessionTeam != TEAM_SPECTATOR ) {
		return;
	}

	if (
		mode < ASCENDANT_SPEC_CAMERA_PLAYER
		|| mode > ASCENDANT_SPEC_CAMERA_NORMAL
	) {
		mode = ASCENDANT_SPEC_CAMERA_PLAYER;
	}

	ent->client->ascendantSpectatorCameraMode =
		mode;

	if ( mode == ASCENDANT_SPEC_CAMERA_FREE ) {
		StopFollowing( ent );
	} else if (
		ent->client->sess.spectatorState
			!= SPECTATOR_FOLLOW
	) {
		Cmd_FollowCycle_f( ent, 1 );
	}

	AscendantSendSpectatorCameraMode( ent );
}

static qboolean ASC_TournamentCanFollow( int clientNum ) {
	return clientNum >= 0 && clientNum < level.maxclients
		&& level.clients[clientNum].pers.connected == CON_CONNECTED
		&& level.clients[clientNum].sess.sessionTeam != TEAM_SPECTATOR;
}

/* A camera choice applies to the current duel. The next sequence starts with
 * the director again, even if the previous target went back to spectators. */
void ASC_TournamentInitializeSpectatorCameras( int first, int second, qboolean newSequence ) {
	int i, followed, current;
	gclient_t *client;
	followed = ASC_TournamentCanFollow( first ) ? first : second;
	if ( !ASC_TournamentCanFollow( followed ) ) followed = -1;
	for ( i = 0; i < level.maxclients; i++ ) {
		client = &level.clients[i];
		if ( client->pers.connected != CON_CONNECTED
			|| client->sess.sessionTeam != TEAM_SPECTATOR
			|| ( g_entities[i].r.svFlags & SVF_BOT ) ) continue;
		if ( newSequence ) client->pers.ascendantTournamentCameraManual = qfalse;
		if ( client->pers.ascendantTournamentCameraManual || followed < 0 ) continue;
		current = client->sess.spectatorClient;
		if ( !newSequence && client->sess.spectatorState == SPECTATOR_FOLLOW
			&& client->ascendantSpectatorCameraMode == ASCENDANT_SPEC_CAMERA_DIRECTOR
			&& ( current == first || current == second )
			&& ASC_TournamentCanFollow( current ) ) continue;
		client->sess.spectatorState = SPECTATOR_FOLLOW;
		client->sess.spectatorClient = followed;
		AscendantSetSpectatorCameraMode( &g_entities[i], ASCENDANT_SPEC_CAMERA_DIRECTOR );
	}
}

/*
=================
SpectatorThink
=================
*/
void SpectatorThink( gentity_t *ent, usercmd_t *ucmd ) {
	pmove_t	pm;
	gclient_t	*client;

	client = ent->client;

	if ( client->sess.spectatorState != SPECTATOR_FOLLOW ) {
		char cameraInfo[MAX_INFO_STRING];
		int cameraSpeed;
		trap_GetUserinfo( (int)( ent - g_entities ), cameraInfo, sizeof( cameraInfo ) );
		cameraSpeed = atoi( Info_ValueForKey( cameraInfo, "cg_spectatorSpeed" ) );
		if ( cameraSpeed <= 0 ) cameraSpeed = 180;
		client->ps.pm_type = PM_SPECTATOR;
		client->ps.stats[stSpeed] = (int)Com_Clamp( 20, 1500, cameraSpeed );

		// set up for pmove
		memset (&pm, 0, sizeof(pm));
		pm.ps = &client->ps;
		pm.cmd = *ucmd;
		pm.tracemask = MASK_PLAYERSOLID & ~CONTENTS_BODY;	// spectators can fly through bodies
		pm.trace = trap_Trace;
		pm.pointcontents = trap_PointContents;
		// perform a pmove
		Pmove (&pm);
		// save results of pmove
		VectorCopy( client->ps.origin, ent->s.origin );
		// END ADDING

		G_TouchTriggers( ent );
		trap_UnlinkEntity( ent );
	}

	client->oldbuttons = client->buttons;
	client->buttons = ucmd->buttons;

	// attack button cycles through spectators
	if ( ( client->buttons & BUTTON_ATTACK ) && ! ( client->oldbuttons & BUTTON_ATTACK ) ) {
		client->pers.ascendantTournamentCameraManual = qtrue;
		/*
		 * Desde cámara libre, el clic izquierdo vuelve a la vista
		 * del jugador y selecciona al siguiente participante.
		 */
		if (
			client->ascendantSpectatorCameraMode
				== ASCENDANT_SPEC_CAMERA_FREE
		) {
			client->ascendantSpectatorCameraMode =
				ASCENDANT_SPEC_CAMERA_PLAYER;

			AscendantSendSpectatorCameraMode( ent );
		}

		Cmd_FollowCycle_f( ent, 1 );
	}

	/*
	 * Clic derecho:
	 *
	 * jugador -> director -> libre -> jugador
	 */
	if (
		( client->buttons & BUTTON_ALT_ATTACK )
		&& !(
			client->oldbuttons
				& BUTTON_ALT_ATTACK
		)
	) {
		client->pers.ascendantTournamentCameraManual = qtrue;
		AscendantSetSpectatorCameraMode(
			ent,
			(
				client->ascendantSpectatorCameraMode
				+ 1
			) % 4
		);
	}
}



/*
=================
ClientInactivityTimer

Returns qfalse if the client is dropped
=================
*/
qboolean ClientInactivityTimer( gclient_t *client ) {
	if ( ! g_inactivity.integer ) {
		// give everyone some time, so if the operator sets g_inactivity during
		// gameplay, everyone isn't kicked
		client->inactivityTime = level.time + 60 * 1000;
		client->inactivityWarning = qfalse;
	} else if ( client->pers.cmd.forwardmove || 
		client->pers.cmd.rightmove || 
		client->pers.cmd.upmove ||
		(client->pers.cmd.buttons & BUTTON_ATTACK) ) {
		client->inactivityTime = level.time + g_inactivity.integer * 1000;
		client->inactivityWarning = qfalse;
	} else if ( !client->pers.localClient ) {
		if ( level.time > client->inactivityTime ) {
			trap_DropClient( client - level.clients, "Dropped due to inactivity" );
			return qfalse;
		}
		if ( level.time > client->inactivityTime - 10000 && !client->inactivityWarning ) {
			client->inactivityWarning = qtrue;
			trap_SendServerCommand( client - level.clients, "cp \"Ten seconds until inactivity drop!\n\"" );
		}
	}
	return qtrue;
}

/*
====================
ClientIntermissionThink
====================
*/
void ClientIntermissionThink( gclient_t *client ) {
	client->ps.eFlags &= ~EF_TALK;
	client->ps.eFlags &= ~EF_FIRING;

	// the level will exit when everyone wants to or after timeouts

	// swap and latch button actions
	client->oldbuttons = client->buttons;
	client->buttons = client->pers.cmd.buttons;
	if ( client->buttons & ( BUTTON_ATTACK | BUTTON_USE_HOLDABLE ) & ( client->oldbuttons ^ client->buttons ) ) {
		// this used to be an ^1 but once a player says ready, it should stick
		client->readyToExit = 1;
	}
}


/*
================
ClientEvents

Events will be passed on to the clients for presentation,
but any server game effects are handled here
================
*/
void ClientEvents( gentity_t *ent, int oldEventSequence ) {
	int			i, j;
	int			event;
	int 		tier;
	int			distance;
	int 		enemyMelee,playerMelee;
	gclient_t	*client;
	gentity_t	*enemy;
	int			damage;
	int			amount;
	vec3_t		dir;
	vec3_t		origin, angles;
//	qboolean	fired;
	gentity_t	*drop;
	playerState_t *ps;
	// ADDING FOR ZEQ2
	gentity_t	*missile;
	// END ADDING
	client = ent->client;
	ps = &client->ps;
	tier = ps->powerLevel[plTierCurrent];
	if ( oldEventSequence < client->ps.eventSequence - MAX_PS_EVENTS ) {
		oldEventSequence = client->ps.eventSequence - MAX_PS_EVENTS;
	}
	for ( i = oldEventSequence ; i < client->ps.eventSequence ; i++ ) {
		event = client->ps.events[ i & (MAX_PS_EVENTS-1) ];
		switch ( event ) {
		case EV_FALL_MEDIUM:
		case EV_FALL_FAR:
			break;
		case EV_FIRE_WEAPON:
		case EV_ALTFIRE_WEAPON: {
			qboolean alt = event == EV_ALTFIRE_WEAPON;
			const g_userWeapon_t *weapon = G_FindUserWeaponData(ent->s.clientNum, ent->s.weapon);
			if (alt && (weapon->general_bitflags & WPF_ALTWEAPONPRESENT))
				weapon = G_FindUserAltWeaponData(ent->s.clientNum, ent->s.weapon);
			FireWeapon(ent,alt);
			if (client->ps.eventParms[i & (MAX_PS_EVENTS-1)] && ent->s.weapon > 2
				&& G_KiReserveEligible(weapon))
				client->ps.powerLevel[plKiReserve] = 0;
			break;
		}
		case EV_CHANGE_WEAPON:
			break;
		case EV_ZANZOKEN_START:
			/* Every real teleport can break visual contact, including one
			 * started outside a melee stun. Z-counter temp effects are separate. */
			{
				int observer;
				for ( observer = 0; observer < level.maxclients; observer++ ) {
					if ( g_entities[observer].client )
						VectorCopy(g_entities[observer].client->ps.viewangles,
							ascDefensiveViewerAngles[ps->clientNum][observer]);
				}
				ascDefensiveVisualUntil[ps->clientNum] = level.time + 650;
			}
			break;

		case EV_DETONATE_WEAPON:
			missile = client->guidetarget;
			G_DetachUserWeapon(missile);
			break;
		case EV_BALLFLIP:
			break;
		case EV_MELEE_CHECK:
			if(ps->lockedTarget>0){
				if ( ps->lockedTarget > level.maxclients ) {
					ps->lockedPosition = NULL;
					ps->lockedPlayer = NULL;
					ps->lockedTarget = 0;
					break;
				}
				enemy = &g_entities[ps->lockedTarget-1];
				if(
					!enemy->inuse || !enemy->client
					|| enemy->client->pers.connected != CON_CONNECTED
					|| ZEQ_AI_AreAllies( ent, enemy )
				){
					ps->lockedPosition = 0;
					ps->lockedPlayer = 0;
					ps->lockedTarget = 0;
					break;
				}
				if ( enemy->client->ps.bitFlags & isTransforming ) {
					ASC_RecordTransformLife(ps->clientNum,ps->lockedTarget-1);
					ascLockReacquireTarget[ps->clientNum] = ps->lockedTarget;
					ascLockReacquireUntil[ps->clientNum] = level.time + 10000;
				}
				if(enemy->client->ps.bitFlags & ( isStruggling | isDead |
					isUnconcious | isTransforming )){
					ps->lockedPosition = 0;
					ps->lockedPlayer = 0;
					ps->lockedTarget = 0;
					break;
				}
				ps->lockedPosition = G_VehicleAim(enemy);
				ps->lockedPlayer = &enemy->client->ps;
			}
			break;
		case EV_MELEE_SPEED:
			break;
		case EV_MELEE_MISS:
			break;
		case EV_MELEE_KNOCKBACK:
			break;
		case EV_MELEE_STUN:
			break;
		case EV_MELEE_KNOCKOUT:
			enemy = &g_entities[ps->lockedTarget-1];
			enemy->enemy = ent;
			break;
		case EV_TIERCHECK:
			checkTier(client);
			break;
		case EV_TIERUP_FIRST:
		case EV_TIERUP:
		case EV_TIERDOWN:
			break;
		case EV_SYNCTIER:
			syncTier(client);
			break;
		case EV_ALTERUP_START:
			break;
		case EV_ALTERDOWN_START:
			break;
		case EV_POWERINGUP_START:
			break;
		case EV_BOOST_START:
			break;
		case EV_LOCKON_START:
			ascLockReacquireTarget[ps->clientNum] = 0;
			if ( ps->lockedTarget <= 0 || ps->lockedTarget > level.maxclients ) {
				ps->lockedTarget = 0;
				ps->lockedPosition = NULL;
				ps->lockedPlayer = NULL;
				break;
			}
			enemy = &g_entities[ps->lockedTarget - 1];
			if ( !enemy->inuse || !enemy->client
				|| enemy->client->pers.connected != CON_CONNECTED
				|| enemy->client->sess.sessionTeam == TEAM_SPECTATOR
				|| enemy->client->ps.bitFlags & ( isDead | isUnconcious )
				|| ZEQ_AI_AreAllies( ent, enemy ) ) {
				ps->lockedTarget = 0;
				ps->lockedPosition = NULL;
				ps->lockedPlayer = NULL;
				break;
			}
			ps->lockedPosition = G_VehicleAim(enemy);
			ps->lockedPlayer = &enemy->client->ps;
			break;
		case EV_LOCKON_END:
			ascLockReacquireTarget[ps->clientNum] = 0;
			break;
		case EV_DEATH:
			{
				int killer = ps->persistant[PERS_ATTACKER];
				if ( killer < 0 || killer >= level.maxclients
					|| killer == ps->clientNum
					|| !g_entities[killer].inuse
					|| !g_entities[killer].client
					|| g_entities[killer].client->pers.connected != CON_CONNECTED
					|| ZEQ_AI_AreAllies( ent, &g_entities[killer] ) ) {
					killer = -1;
				}
				trap_SendServerCommand( -1,
					va( "asc_kill %d %d", killer, ps->clientNum ) );
			}
			ps->powerLevel[plTierCurrent] = 0;
			ent->r.contents &= ~CONTENTS_BODY;
			syncTier(client);
			client->respawnTime = level.time +
				( g_gametype.integer == GT_STRUGGLE
					&& !g_ascendantRounds.integer
					&& !g_ascendantBattleRoyale.integer ? 5000 : 10000 );
			break;
		case EV_UNCONCIOUS:
			ps->powerLevel[plTierCurrent] = 0;
			syncTier(client);
			break;
		default:
			break;
		}
	}
	if ( ps->clientNum >= 0 && ps->clientNum < level.maxclients
		&& ascLockReacquireTarget[ps->clientNum] > 0 ) {
		int targetNum;
		targetNum = ascLockReacquireTarget[ps->clientNum] - 1;
		if ( ps->lockedTarget > 0 || level.time > ascLockReacquireUntil[ps->clientNum]
			|| targetNum < 0 || targetNum >= level.maxclients
			|| !ASC_TransformLinkUsable(ps->clientNum,targetNum,ascLockReacquireUntil[ps->clientNum])
			|| ps->bitFlags & ( isDead | isUnconcious ) ) {
			ascLockReacquireTarget[ps->clientNum] = 0;
		} else {
			enemy = &g_entities[targetNum];
			if ( !enemy->inuse || !enemy->client
				|| enemy->client->pers.connected != CON_CONNECTED
				|| enemy->client->sess.sessionTeam == TEAM_SPECTATOR
				|| enemy->client->ps.bitFlags & ( isDead | isUnconcious )
				|| ZEQ_AI_AreAllies( ent, enemy ) ) {
				ascLockReacquireTarget[ps->clientNum] = 0;
			} else if ( !( enemy->client->ps.bitFlags & isTransforming ) ) {
				ps->lockedTarget = targetNum + 1;
				ps->lockedPosition = G_VehicleAim(enemy);
				ps->lockedPlayer = &enemy->client->ps;
				ascLockReacquireTarget[ps->clientNum] = 0;
			}
		}
	}

}
void BotTestSolid(vec3_t origin);

/*
==============
SendPendingPredictableEvents
==============
*/
void SendPendingPredictableEvents( playerState_t *ps ) {
	gentity_t *t;
	int event, seq;
	int extEvent, number;

	// if there are still events pending
	if ( ps->entityEventSequence < ps->eventSequence ) {
		// create a temporary entity for this event which is sent to everyone
		// except the client who generated the event
		seq = ps->entityEventSequence & (MAX_PS_EVENTS-1);
		event = ps->events[ seq ] | ( ( ps->entityEventSequence & 3 ) << 8 );
		// set external event to zero before calling BG_PlayerStateToEntityState
		extEvent = ps->externalEvent;
		ps->externalEvent = 0;
		// create temporary entity for event
		t = G_TempEntity( ps->origin, event );
		number = t->s.number;
		BG_PlayerStateToEntityState( ps, &t->s,qtrue );
		t->s.number = number;
		t->s.eType = ET_EVENTS + event;
		t->s.eFlags |= EF_PLAYER_EVENT;
		t->s.otherEntityNum = ps->clientNum;
		// send to everyone except the client who generated the event
		t->r.svFlags |= SVF_NOTSINGLECLIENT;
		t->r.singleClient = ps->clientNum;
		// set back external event
		ps->externalEvent = extEvent;
	}
}

void G_CheckSafety(vec3_t origin,playerState_t *ps){
	/*int radius,distance;
	int	entityList[MAX_GENTITIES];
	int areaEntities;
	int i,e;
	gentity_t *ent;
	vec3_t mins,maxs,deltaRadius;
	if(ps->bitFlags & isTargeted || ps->lockedTarget > 0){
		ps->bitFlags &= ~isSafe;
		ps->timers[tmSafe] = level.time;
		return;
	}
	for(i=0;i<3;i++){
		mins[i] = origin[i] - radius;
		maxs[i] = origin[i] + radius;
	}
	radius = 5000;
	areaEntities = trap_EntitiesInBox(mins,maxs,entityList,MAX_GENTITIES);
	for(e=0;e<areaEntities;e++){
		ent = &g_entities[entityList[e]];
		for(i=0;i<3;i++){
			if(origin[i]<ent->r.absmin[i]){deltaRadius[i] = ent->r.absmin[i] - origin[i];}
			else if(origin[i]>ent->r.absmax[i]){deltaRadius[i] = origin[i] - ent->r.absmax[i];}
			else{deltaRadius[i] = 0;}
		}
		distance = VectorLength(deltaRadius);
		if(distance >= radius){continue;}
		if(ent->s.eType == ET_PLAYER && ent->r.currentOrigin != origin){
			ps->bitFlags &= ~isSafe;
			ps->timers[tmSafe] = level.time;
			return;
		}
	}*/
}

/* A lock target can die outside the attacker's own pmove. Waiting for the
 * next melee event left view angles and the lock camera attached to a corpse. */
static void ASC_ValidateLiveLockTarget( gentity_t *ent ) {
	playerState_t *ps;
	gentity_t *target;
	int targetNum;
	if ( !ent || !ent->client ) return;
	ps = &ent->client->ps;
	if ( ps->lockedTarget <= 0 ) return;
	targetNum = ps->lockedTarget - 1;
	target = targetNum >= 0 && targetNum < level.maxclients
		? &g_entities[targetNum] : NULL;
	if ( target && target != ent && target->inuse && target->client
		&& target->client->pers.connected == CON_CONNECTED
		&& target->client->sess.sessionTeam != TEAM_SPECTATOR
		&& !( target->client->ps.bitFlags & ( isDead | isUnconcious ) )
		&& !ZEQ_AI_AreAllies( ent, target ) ) {
		/* Refresh pointers after entity changes or respawns. */
		ps->lockedPosition = G_VehicleAim(target);
		ps->lockedPlayer = &target->client->ps;
		return;
	}
	if ( target && target->client )
		target->client->ps.bitFlags &= ~isTargeted;
	ps->lockedTarget = 0;
	ps->lockedPosition = NULL;
	ps->lockedPlayer = NULL;
	if ( ps->clientNum >= 0 && ps->clientNum < MAX_CLIENTS ) {
		ascLockReacquireTarget[ps->clientNum] = 0;
		ascLockReacquireUntil[ps->clientNum] = 0;
	}
}
/*
==============
ClientThink

This will be called once for each client frame, which will
usually be a couple times for each server frame on fast clients.

If "g_synchronousClients 1" is set, this will be called exactly
once for each server frame, which makes for smooth demo recording.
==============
*/
#include "g_visual_lock.inc"
#include "g_ki_grab.inc"
#include "g_top_bot_boundary.inc"
#include "g_top_help.inc"
#include "g_top_bot_revive.inc"

void ClientThink_real( gentity_t *ent ) {
	gclient_t	*client;
	pmove_t		pm;
	int			oldEventSequence;
	int			msec;
	int			clientNum;
	qboolean roundInputLocked;
	qboolean tournamentInputLocked;
	int chaseWitness, escapeDirection, zChargesBeforeMove;
	qboolean botChasingLaunch;
	vec3_t escapeOrigin;
	float escapeYaw;
	usercmd_t	*ucmd;
	client = ent->client;
	if (client->pers.connected != CON_CONNECTED){return;}
	/* Shared pmove needs an authoritative, networked mode marker so prediction
	 * can turn lethal damage into a Tournament-of-Power knockout as well. */
	client->ps.persistant[PERS_ASC_TOURNAMENT] =
		g_ascendantBattleRoyale.integer ? (g_ascendantPowerTournament.integer ? 1 : g_ascendantBattleRoyaleDuos.integer ? 2 : 0) : 0;
	if ( client->sess.sessionTeam != TEAM_SPECTATOR )
		ASC_ValidateLiveLockTarget( ent );
	ucmd = &ent->client->pers.cmd;
	if ( ucmd->serverTime > level.time + 200 ) {ucmd->serverTime = level.time + 200;}
	if ( ucmd->serverTime < level.time - 1000 ) {ucmd->serverTime = level.time - 1000;} 
	msec = ucmd->serverTime - client->ps.commandTime;
	if(msec < 1 && client->sess.spectatorState != SPECTATOR_FOLLOW){return;}
	if(msec > 200){msec = 200;}
	if(pmove_msec.integer < 8 ){trap_Cvar_Set("pmove_msec", "8");}
	else if(pmove_msec.integer > 33){trap_Cvar_Set("pmove_msec", "33");}
	if(pmove_fixed.integer || client->pers.pmoveFixed){
		ucmd->serverTime = ((ucmd->serverTime + pmove_msec.integer-1) / pmove_msec.integer) * pmove_msec.integer;
	}
	if(level.intermissiontime){
		ClientIntermissionThink( client );
		return;
	}
	if(client->sess.sessionTeam == TEAM_SPECTATOR){
		if ( client->sess.spectatorState == SPECTATOR_SCOREBOARD ) {
			return;
		}
		SpectatorThink( ent, ucmd );
		return;
	}
	/*
	 * Preparación sincronizada de Team Rounds. Se conserva la mirada y
	 * serverTime, pero se bloquean desplazamiento, ataques, técnicas y
	 * cambios de transformación hasta que aparezca FIGHT.
	 */
	roundInputLocked = ZEQ_AI_RoundsInputLocked( ent );
	tournamentInputLocked = ASC_TournamentInputLocked(
		(int)( ent - g_entities ) );
	if ( roundInputLocked || tournamentInputLocked ) {
        if (client->ps.pm_flags & PMF_CAPSULE) client->ps.stats[stVehicleSpeed] = 0;
		ucmd->forwardmove = 0;
		ucmd->rightmove = 0;
		ucmd->upmove = 0;
		ucmd->buttons = 0;

		/*
		 * Detener también el impulso que venía del frame anterior.
		 * Sin esto, un jugador lanzado o con aura podía continuar
		 * desplazándose durante la cuenta atrás o tras la victoria.
		 */
		if ( roundInputLocked ) {
			VectorClear( client->ps.velocity );
		} else {
			/* Let tournament fighters fall and land during the frozen intro. */
			client->ps.velocity[0] = 0.0f;
			client->ps.velocity[1] = 0.0f;
		}
	}
	if(!ClientInactivityTimer(client)){return;}
	if(G_ShuttleInput(ent,ucmd))return;
	if(!roundInputLocked && !tournamentInputLocked && !ASC_TopHelpBotInput(ent,ucmd)
		&& !ASC_TopBotRevive(ent,ucmd)) ASC_KiGrabBotInput(ent,ucmd);
	if(!roundInputLocked && !tournamentInputLocked) ASC_TopBotBoundary(ent,ucmd);
	ASC_KiGrabInput(ent,ucmd);
	G_CapsuleVehiclePrepare(ent);
	if(client->noclip){
		client->ps.pm_type = PM_NOCLIP;
	}
	else{
		client->ps.pm_type = PM_NORMAL;
	}
	ent->s.playerBitFlags = client->ps.bitFlags;
	ent->s.attackPowerCurrent = client->ps.powerLevel[plHealth];
	ent->s.attackPowerTotal = client->ps.powerLevel[plMaximum];
	G_LinkUserWeaponData( &(client->ps) );
	G_CheckSkills(&(client->ps));
	G_CheckSafety(ent->r.currentOrigin,&(client->ps));
	if ( client->ps.weapon == WP_GRAPPLING_HOOK &&
		client->hook && !( ucmd->buttons & BUTTON_ATTACK ) ) {
		Weapon_HookFree(client->hook);
	}

	// set up for pmove
	oldEventSequence = client->ps.eventSequence;
    /* A launch can arrive between bot decisions. Enforce the same held
     * recovery input before either server Zanzoken path consumes this cmd. */
    if ((ent->r.svFlags & SVF_BOT) && client->ps.timers[tmKnockback]!=0) {
        ucmd->buttons &= ~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
        ucmd->buttons |= BUTTON_ALT_ATTACK;
    }
	botChasingLaunch=ASC_BotChasingOwnLaunch(ent);
	if (botChasingLaunch && (ucmd->buttons&BUTTON_TELEPORT)
		&& !ASC_BotComboReady(ent-g_entities)) {
		ucmd->buttons&=~BUTTON_TELEPORT;
		if(ucmd->upmove<0)ucmd->upmove=0;
	}
	ASC_ZTryStrongStrike( ent, ucmd );
	if (!roundInputLocked && !tournamentInputLocked && (ent->r.svFlags & SVF_BOT))
		ASC_ZChaseBotInput((int)(ent - g_entities), ucmd);
	ASC_ZProcessInput( ent, ucmd );
	ASC_ApplySoarCaptureInputLock( ent, ucmd );
	ASC_CancelSoarPursuitOnInterception( ent );
	if ( ascSoarPursuitVictim[ent-g_entities] ) {
		ASC_SteerSoarPursuit( ent, ucmd );
	}

	memset (&pm, 0, sizeof(pm));
	ASC_TryVisualLock(ent,ucmd);
	if ( ent->flags & FL_FORCE_GESTURE ) {
		ent->flags &= ~FL_FORCE_GESTURE;
		ent->client->pers.cmd.buttons |= BUTTON_GESTURE;
	}
	pm.ps = &client->ps;
	pm.cmd = *ucmd;
	/* The close-combat entry pulse is internal to pmove. Generate it from two
	 * distinct forward-key presses so the second W tap starts Melee Hit 1. */
	clientNum = (int)( ent - g_entities );
	if ( !( ent->r.svFlags & SVF_BOT ) && clientNum >= 0 && clientNum < MAX_CLIENTS ) {
		if (pm.ps->pm_type!=PM_NORMAL || (pm.ps->pm_flags & PMF_FOLLOW)
			|| (pm.cmd.buttons & BUTTON_POWERLEVEL)
			|| (pm.ps->bitFlags & (isDead|isUnconcious|isCrashed|usingSoar|usingZanzoken|isTransforming))) {
			ascForwardTapTime[clientNum]=0;
			ascForwardKeyHeld[clientNum]=qfalse;
			pm.cmd.buttons &= ~BUTTON_MELEE_ENTRY;
		} else if ( pm.cmd.forwardmove > 64 ) {
			if ( !ascForwardKeyHeld[clientNum] ) {
				int sinceTap = pm.cmd.serverTime - ascForwardTapTime[clientNum];
				if ( ascForwardTapTime[clientNum] > 0
					&& sinceTap >= 60 && sinceTap <= 400 ) {
					pm.cmd.buttons |= BUTTON_MELEE_ENTRY;
					ascForwardTapTime[clientNum] = 0;
				} else {
					ascForwardTapTime[clientNum] = pm.cmd.serverTime;
				}
			}
			ascForwardKeyHeld[clientNum] = qtrue;
		} else {
			ascForwardKeyHeld[clientNum] = qfalse;
			if ( ascForwardTapTime[clientNum] > 0
				&& pm.cmd.serverTime - ascForwardTapTime[clientNum] > 400 )
				ascForwardTapTime[clientNum] = 0;
		}
	}
	if ( ent->r.svFlags & SVF_BOT ) {
		pm.tracemask = MASK_PLAYERSOLID | CONTENTS_BOTCLIP;
	}
	else {
		pm.tracemask = MASK_PLAYERSOLID;
	}
	pm.trace = trap_Trace;
    pm.vehicleLock = G_VehicleLock;
	pm.pointcontents = trap_PointContents;
	pm.debugLevel = g_debugMove.integer;
	pm.noFootsteps = ( g_dmflags.integer & DF_NO_FOOTSTEPS ) > 0;

	pm.pmove_fixed = pmove_fixed.integer | client->pers.pmoveFixed;
	pm.pmove_msec = pmove_msec.integer;


	VectorCopy( client->ps.origin, client->oldOrigin );
	if ( !BG_ZCounterRole( &client->ps ) ) ASC_UpdateLockSightLoss( ent );
	if (!ascSoarPursuitVictim[ent-g_entities] && !BG_ZCounterRole( &client->ps )) {
		ASC_CloseAggressorLock( ent, &pm.cmd );
		ASC_LockUnderMeleePressure(ent);
		ASC_UpdateLookTarget( ent, &pm.cmd );
	}
	if(client->ps.powerLevel[plDamageFromMelee]>0 && client->ps.timers[tmKnockback]>0) G_InterruptPowerForMelee(ent);
	G_RefreshTierSelection(client, qtrue);
	if (level.time >= client->blastGuardUntil)
		client->ps.eFlags &= ~(EF_BLAST_GUARD|EF_WAVE_BEAM);
	if (!roundInputLocked && !tournamentInputLocked) ASC_ZChaseMove(clientNum, &pm.cmd);
	chaseWitness = ASC_ZChaseWitness(ent, &pm.cmd);
	if (chaseWitness >= 0) {
		escapeDirection = ASC_ZChaseDirection(&pm.cmd);
		escapeYaw = client->ps.viewangles[YAW];
		VectorCopy(client->ps.origin, escapeOrigin);
	}
	zChargesBeforeMove=client->ps.stats[stZanzokenCharges];
	Pmove(&pm);
	if(botChasingLaunch && client->ps.stats[stZanzokenCharges]<zChargesBeforeMove)
		ASC_BotComboSpent(clientNum);
	if (chaseWitness >= 0 && (client->ps.bitFlags & usingZanzoken))
		ASC_ZChaseOpen(ent, chaseWitness, escapeDirection, escapeOrigin, escapeYaw);
	if (pm.tookDamage) client->pers.profileTookDamage=qtrue;
	G_CommitTierSelection(client);
	G_RefreshTierSelection(client, qtrue);
 if(client->ps.lockedTarget>0 && client->ps.lockedTarget<=level.maxclients){
  gentity_t *hit=&g_entities[client->ps.lockedTarget-1];
  if(hit->inuse&&hit->client&&hit->client->ps.powerLevel[plDamageFromMelee]>0&&hit->client->ps.timers[tmKnockback]>0)G_InterruptPowerForMelee(hit);
 }

	ASC_KiGrabPlace(ent);
	/* Consume the physical release in this same server command. */
	ASC_ZTryDownStrike(ent);
	G_CapsuleVehicleUpdate(ent);
	if ((client->ps.eFlags & EF_TRANSFORM_WAVE) && client->ps.timers[tmTransform]<=1) {
		if (!client->pers.ascTransformGraceUntil) client->pers.ascTransformGraceUntil=level.time+1000;
		if (level.time>=client->pers.ascTransformGraceUntil) client->ps.eFlags&=~EF_TRANSFORM_WAVE;
	}
	G_ApplyTransformPressure(ent);
	if ( ent->client->ps.eventSequence != oldEventSequence ) {
		ent->eventTime = level.time;
	}
	BG_PlayerStateToEntityState( &ent->client->ps, &ent->s, qtrue );
	SendPendingPredictableEvents(&ent->client->ps);
	if ( !( ent->client->ps.eFlags & EF_FIRING ) ) {
		client->fireHeld = qfalse;
	}
	VectorCopy( ent->s.pos.trBase, ent->r.currentOrigin );
	VectorCopy (pm.mins, ent->r.mins);
	VectorCopy (pm.maxs, ent->r.maxs);
	ent->waterlevel = pm.waterlevel;
	ent->watertype = pm.watertype;
	ClientEvents(ent,oldEventSequence);

	/*
	 * Ascendant Zanzoken intangibility.
	 *
	 * The client already hides players while usingZanzoken is active, but
	 * keeping CONTENTS_BODY on the authoritative server entity still made
	 * beams and missiles collide with that invisible body.  Remove only the
	 * player-body contents while the technique is active: world collision is
	 * still handled by pmove's world and player-clip traces, so this cannot be
	 * used to travel through walls.
	 *
	 * Restore the body in the exact frame Zanzoken ends.  Dead players are
	 * excluded because EV_DEATH deliberately removes CONTENTS_BODY.
	 */
	if ((client->ps.bitFlags & usingZanzoken) || (client->ps.eFlags & EF_SPAWN_PROTECTED)) {
		ent->r.contents &= ~CONTENTS_BODY;
	}
	else if ( !( client->ps.bitFlags & isDead ) ) {
		ent->r.contents |= CONTENTS_BODY;
	}

	trap_LinkEntity (ent);
	if ( !ent->client->noclip ) {
		G_TouchTriggers( ent );
	}
	VectorCopy( ent->client->ps.origin, ent->r.currentOrigin );
	ClientImpacts(ent,&pm);
	if (!ASC_TournamentEnabled()) {
		gentity_t *escapePursuer=ASC_ObserveHumanEscape(ent);
		if (escapePursuer) G_BeginSoarPursuit(ent,escapePursuer);
	}
	ASC_UpdateSoarPursuit( ent );
	ASC_PublishSoarPursuit( ent );
	if(ent->client->ps.eventSequence != oldEventSequence) {
		ent->eventTime = level.time;
	}
	client->oldbuttons = client->buttons;
	client->buttons = ucmd->buttons;
	client->latched_buttons |= client->buttons & ~client->oldbuttons;
	if (client->ps.bitFlags & isDead){
		client->pers.ascSparringPartner=0;
		client->pers.ascMeleePressureStart=0;
		if ( ZEQ_AI_RoundsHandleDeath( ent ) ) {
			return;
		}
		if ( g_gametype.integer == GT_TOURNAMENT
			&& g_ascendantTournament.integer ) {
			return;
		}

		if ( level.time > client->respawnTime ) {
			respawn(ent);
		}
		return;
	}
}

/*
==================
ClientThink

A new command has arrived from the client
==================
*/
void ClientThink( int clientNum ) {
	gentity_t *ent;

	ent = g_entities + clientNum;
	trap_GetUsercmd( clientNum, &ent->client->pers.cmd );
	if (!(ent->r.svFlags & SVF_BOT)) G_ClashInput(ent,&ent->client->pers.cmd);

	// mark the time we got info, so we can display the
	// phone jack if they don't get any for a while
	ent->client->lastCmdTime = level.time;

	if ( !(ent->r.svFlags & SVF_BOT) && !g_synchronousClients.integer && !ent->client->ps.lockedTarget) {
		ClientThink_real( ent );
	}
}


void G_RunClient( gentity_t *ent ) {
	static int zeqAINextDecisionTime[MAX_CLIENTS];
	int clientNum;
	int firstDecisionOffset;

	clientNum = (int)( ent - g_entities );
	/* Repair bots affected by any legacy path that removed SVF_BOT while
	 * spectating. Only inspect stale non-bot clients, avoiding userinfo work
	 * during normal human and bot frames. */
	if ( !( ent->r.svFlags & SVF_BOT )
		&& level.time - ent->client->lastCmdTime > 1000 ) {
		char userinfo[MAX_INFO_STRING];

		trap_GetUserinfo( (int)( ent - g_entities ), userinfo,
			sizeof( userinfo ) );
		if ( atoi( Info_ValueForKey( userinfo, "bot" ) ) ) {
			ent->r.svFlags |= SVF_BOT;
		}
	}

	/*
	 * Los bots generan sus propios comandos.
	 */
	if ( ent->r.svFlags & SVF_BOT ) {
		if(AIR_RIDING(&ent->client->ps)){
            ent->client->lastCmdTime=level.time;
            ent->client->ps.commandTime=level.time;
            return;
        }
        /* Keep physics and usercmd execution at the full server rate, but do
		 * not recalculate the complete tactical/dialogue AI 60 times per
		 * second for every bot. Native id Tech bots use the same separation.
		 * Reusing the held command keeps movement smooth while 20 Hz decisions
		 * remove the CPU spikes that inflated listen-server ping with 16 bots. */
		if ( clientNum >= 0 && clientNum < MAX_CLIENTS ) {
			if ( !zeqAINextDecisionTime[clientNum] ) {
				memset( &ent->client->pers.cmd, 0,
					sizeof( ent->client->pers.cmd ) );
				firstDecisionOffset = ( clientNum * 7 ) % 50;
				zeqAINextDecisionTime[clientNum] =
					level.time + firstDecisionOffset;
			}
			if ( level.time >= zeqAINextDecisionTime[clientNum] ) {
				ZEQ_AI_RunClient( ent );
				zeqAINextDecisionTime[clientNum] = level.time + 50;
			} else {
				ent->client->pers.cmd.serverTime = level.time;
			}
		} else {
			ZEQ_AI_RunClient( ent );
		}
		G_ClashInput(ent,&ent->client->pers.cmd);
		ent->client->lastCmdTime = level.time;
		ClientThink_real( ent );
		return;
	}
	if ( clientNum >= 0 && clientNum < MAX_CLIENTS ) {
		zeqAINextDecisionTime[clientNum] = 0;
	}

	/*
	 * Comportamiento original para jugadores humanos.
	 */
	if (
		!g_synchronousClients.integer
		&& !ent->client->ps.lockedTarget
	) {
		return;
	}

	ent->client->pers.cmd.serverTime = level.time;
	ClientThink_real( ent );
}


/*==================
SpectatorClientEndFrame
==================*/
void SpectatorClientEndFrame( gentity_t *ent ) {
	gclient_t	*cl;

	// if we are doing a chase cam or a remote view, grab the latest info
	if ( ent->client->sess.spectatorState == SPECTATOR_FOLLOW ) {
		int		clientNum, flags;

		clientNum = ent->client->sess.spectatorClient;

		// team follow1 and team follow2 go to whatever clients are playing
		if ( clientNum == -1 ) {
			clientNum = level.follow1;
		} else if ( clientNum == -2 ) {
			clientNum = level.follow2;
		}
		if ( clientNum >= 0 && clientNum < level.maxclients ) {
			cl = &level.clients[ clientNum ];
			if ( cl->pers.connected == CON_CONNECTED && cl->sess.sessionTeam != TEAM_SPECTATOR ) {
				flags = (cl->ps.eFlags & ~(EF_VOTED | EF_TEAMVOTED)) | (ent->client->ps.eFlags & (EF_VOTED | EF_TEAMVOTED));
				ent->client->ps = cl->ps;
				ent->client->ps.pm_flags |= PMF_FOLLOW;
				ent->client->ps.eFlags = flags;
				return;
			} else {
				// drop them to free spectators unless they are dedicated camera followers
				if ( ent->client->sess.spectatorClient >= 0 ) {
					/* A lost follow target is not a join/spawn request. */
					Cmd_FollowCycle_f( ent, 1 );
				}
			}
		}
	}

	if ( ent->client->sess.spectatorState == SPECTATOR_SCOREBOARD ) {
		ent->client->ps.pm_flags |= PMF_SCOREBOARD;
	} else {
		ent->client->ps.pm_flags &= ~PMF_SCOREBOARD;
	}
}

/*
==============
ClientEndFrame

Called at the end of each server frame for each connected client
A fast client will have multiple ClientThink for each ClientEdFrame,
while a slow client may have multiple ClientEndFrame between ClientThink.
==============
*/
void ClientEndFrame( gentity_t *ent ) {
//	int			i;
	clientPersistant_t	*pers;
	if ( ent->client->sess.sessionTeam == TEAM_SPECTATOR ) {
		SpectatorClientEndFrame( ent );
		return;
	}

	pers = &ent->client->pers;
	//
	// If the end of unit layout is displayed, don't give
	// the player any normal movement attributes
	//
	if ( level.intermissiontime ) {
		return;
	}

	if ((ent->client->ps.eFlags & EF_SPAWN_PROTECTED) && level.time >= pers->spawnProtectionUntil) {
		ent->client->ps.eFlags &= ~EF_SPAWN_PROTECTED;
		if (!AIR_RIDING(&ent->client->ps) && !(ent->client->ps.bitFlags & (isDead|usingZanzoken))) {
			ent->r.contents |= CONTENTS_BODY;
			trap_LinkEntity(ent);
		}
	}

	// burn from lava, etc
	P_WorldEffects( ent );

	// apply all the damage taken this frame
	P_DamageFeedback( ent );

	// add the EF_CONNECTION flag if we haven't gotten commands recently
	if ( level.time - ent->client->lastCmdTime > 1000 ) {
		ent->s.eFlags |= EF_CONNECTION;
	} else {
		ent->s.eFlags &= ~EF_CONNECTION;
	}
	G_SetClientSound (ent);
	// set the latest infor
	BG_PlayerStateToEntityState( &ent->client->ps, &ent->s, qtrue );
	SendPendingPredictableEvents( &ent->client->ps );

	// set the bit for the reachability area the client is currently in
//	i = trap_AAS_PointReachabilityAreaIndex( ent->client->ps.origin );
//	ent->client->areabits[i >> 3] |= 1 << (i & 7);
}

