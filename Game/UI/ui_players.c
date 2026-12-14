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
// ui_players.c

#include "ui_local.h"
#include "../../Shared/qfiles.h"
#include "../ascendant_uniforms.inc"


#define UI_TIMER_GESTURE		2300
#define UI_TIMER_JUMP			1000
#define UI_TIMER_LAND			130
#define UI_TIMER_WEAPON_SWITCH	300
#define UI_TIMER_ATTACK			500
#define	UI_TIMER_MUZZLE_FLASH	20
#define	UI_TIMER_WEAPON_DELAY	250

#define JUMP_HEIGHT				56

#define SWINGSPEED				0.3f

#define SPIN_SPEED				0.9f
#define COAST_TIME				1000


static int			dp_realtime;
static float		jumpHeight;


/*
===============
UI_PlayerInfo_SetWeapon
===============
*/
static void UI_PlayerInfo_SetWeapon( playerInfo_t *pi, weapon_t weaponNum ) {
	char		path[MAX_QPATH];

	pi->currentWeapon = weaponNum;
tryagain:
	pi->realWeapon = weaponNum;
	pi->weaponModel = 0;
	pi->barrelModel = 0;
	pi->flashModel = 0;

	if ( weaponNum == WP_NONE ) {
		return;
	}
	if( pi->weaponModel == 0 ) {
		if( weaponNum == WP_MACHINEGUN ) {
			weaponNum = WP_NONE;
			goto tryagain;
		}
		weaponNum = WP_MACHINEGUN;
		goto tryagain;
	}

	if ( weaponNum == WP_MACHINEGUN || weaponNum == WP_GAUNTLET || weaponNum == WP_BFG ) {
		COM_StripExtension( path, path, sizeof(path) );
		strcat( path, "_barrel.md3" );
		pi->barrelModel = trap_R_RegisterModel( path );
	}

	COM_StripExtension( path, path, sizeof(path) );
	strcat( path, "_flash.md3" );
	pi->flashModel = trap_R_RegisterModel( path );

	switch( weaponNum ) {
	case WP_GAUNTLET:
		MAKERGB( pi->flashDlightColor, 0.6f, 0.6f, 1 );
		break;

	case WP_MACHINEGUN:
		MAKERGB( pi->flashDlightColor, 1, 1, 0 );
		break;

	case WP_SHOTGUN:
		MAKERGB( pi->flashDlightColor, 1, 1, 0 );
		break;

	case WP_GRENADE_LAUNCHER:
		MAKERGB( pi->flashDlightColor, 1, 0.7f, 0.5f );
		break;

	case WP_ROCKET_LAUNCHER:
		MAKERGB( pi->flashDlightColor, 1, 0.75f, 0 );
		break;

	case WP_LIGHTNING:
		MAKERGB( pi->flashDlightColor, 0.6f, 0.6f, 1 );
		break;

	case WP_RAILGUN:
		MAKERGB( pi->flashDlightColor, 1, 0.5f, 0 );
		break;

	case WP_PLASMAGUN:
		MAKERGB( pi->flashDlightColor, 0.6f, 0.6f, 1 );
		break;

	case WP_BFG:
		MAKERGB( pi->flashDlightColor, 1, 0.7f, 1 );
		break;

	case WP_GRAPPLING_HOOK:
		MAKERGB( pi->flashDlightColor, 0.6f, 0.6f, 1 );
		break;

	default:
		MAKERGB( pi->flashDlightColor, 1, 1, 1 );
		break;
	}
}


/*
===============
UI_ForceLegsAnim
===============
*/
static void UI_ForceLegsAnim( playerInfo_t *pi, int anim ) {
	pi->legsAnim = ( ( pi->legsAnim & ANIM_TOGGLEBIT ) ^ ANIM_TOGGLEBIT ) | anim;

	if ( anim == ANIM_JUMP_UP ) {
		pi->legsAnimationTimer = UI_TIMER_JUMP;
	}
}


/*
===============
UI_SetLegsAnim
===============
*/
static void UI_SetLegsAnim( playerInfo_t *pi, int anim ) {
	if ( pi->pendingLegsAnim ) {
		anim = pi->pendingLegsAnim;
		pi->pendingLegsAnim = 0;
	}
	UI_ForceLegsAnim( pi, anim );
}


/*
===============
UI_ForceTorsoAnim
===============
*/
static void UI_ForceTorsoAnim( playerInfo_t *pi, int anim ) {
	pi->torsoAnim = ( ( pi->torsoAnim & ANIM_TOGGLEBIT ) ^ ANIM_TOGGLEBIT ) | anim;
/*
	if ( anim == ANIM_GESTURE ) {
		pi->torsoAnimationTimer = UI_TIMER_GESTURE;
	}

	if ( anim == ANIM_ATTACK || anim == ANIM_ATTACK2 ) {
		pi->torsoAnimationTimer = UI_TIMER_ATTACK;
	}
*/
}


/*
===============
UI_SetTorsoAnim
===============
*/
static void UI_SetTorsoAnim( playerInfo_t *pi, int anim ) {
	if ( pi->pendingTorsoAnim ) {
		anim = pi->pendingTorsoAnim;
		pi->pendingTorsoAnim = 0;
	}

	UI_ForceTorsoAnim( pi, anim );
}


/*
===============
UI_TorsoSequencing
===============
*/
static void UI_TorsoSequencing( playerInfo_t *pi ) {
	int		currentAnim;

	currentAnim = pi->torsoAnim & ~ANIM_TOGGLEBIT;
/*
	if ( pi->weapon != pi->currentWeapon ) {
		if ( currentAnim != ANIM_DROP ) {
			pi->torsoAnimationTimer = UI_TIMER_WEAPON_SWITCH;
			UI_ForceTorsoAnim( pi, ANIM_DROP );
		}
	}
*/
	if ( pi->torsoAnimationTimer > 0 ) {
		return;
	}
/*
	if( currentAnim == ANIM_GESTURE ) {
		UI_SetTorsoAnim( pi, ANIM_IDLE );
		return;
	}

	if( currentAnim == ANIM_ATTACK || currentAnim == ANIM_ATTACK2 ) {
		UI_SetTorsoAnim( pi, ANIM_IDLE );
		return;
	}

	if ( currentAnim == ANIM_DROP ) {
		UI_PlayerInfo_SetWeapon( pi, pi->weapon );
		pi->torsoAnimationTimer = UI_TIMER_WEAPON_SWITCH;
		UI_ForceTorsoAnim( pi, ANIM_RAISE );
		return;
	}

	if ( currentAnim == ANIM_RAISE ) {
		UI_SetTorsoAnim( pi, ANIM_IDLE );
		return;
	}
*/
}


/*
===============
UI_LegsSequencing
===============
*/
static void UI_LegsSequencing( playerInfo_t *pi ) {
	int		currentAnim;

	currentAnim = pi->legsAnim & ~ANIM_TOGGLEBIT;

	if ( pi->legsAnimationTimer > 0 ) {
		if ( currentAnim == ANIM_JUMP_UP ) {
			jumpHeight = JUMP_HEIGHT * sin( M_PI * ( UI_TIMER_JUMP - pi->legsAnimationTimer ) / UI_TIMER_JUMP );
		}
		return;
	}

	if ( currentAnim == ANIM_JUMP_UP ) {
		UI_ForceLegsAnim( pi, ANIM_LAND_UP );
		pi->legsAnimationTimer = UI_TIMER_LAND;
		jumpHeight = 0;
		return;
	}

	if ( currentAnim == ANIM_LAND_UP ) {
		UI_SetLegsAnim( pi, ANIM_IDLE );
		return;
	}
}


/*
======================
UI_PositionEntityOnTag
======================
*/
static void UI_PositionEntityOnTag( refEntity_t *entity, const refEntity_t *parent, 
							clipHandle_t parentModel, char *tagName ) {
	int				i;
	orientation_t	lerped;
	
	// lerp the tag
	trap_CM_LerpTag( &lerped, parentModel, parent->oldframe, parent->frame,
		1.0 - parent->backlerp, tagName );

	// FIXME: allow origin offsets along tag?
	VectorCopy( parent->origin, entity->origin );
	for ( i = 0 ; i < 3 ; i++ ) {
		VectorMA( entity->origin, lerped.origin[i], parent->axis[i], entity->origin );
	}

	// cast away const because of compiler problems
	MatrixMultiply( lerped.axis, ((refEntity_t*)parent)->axis, entity->axis );
	entity->backlerp = parent->backlerp;
}


/*
======================
UI_PositionRotatedEntityOnTag
======================
*/
static void UI_PositionRotatedEntityOnTag( refEntity_t *entity, const refEntity_t *parent, 
							clipHandle_t parentModel, char *tagName ) {
	int				i;
	orientation_t	lerped;
	vec3_t			tempAxis[3];

	// lerp the tag
	trap_CM_LerpTag( &lerped, parentModel, parent->oldframe, parent->frame,
		1.0 - parent->backlerp, tagName );

	// FIXME: allow origin offsets along tag?
	VectorCopy( parent->origin, entity->origin );
	for ( i = 0 ; i < 3 ; i++ ) {
		VectorMA( entity->origin, lerped.origin[i], parent->axis[i], entity->origin );
	}

	// cast away const because of compiler problems
	MatrixMultiply( entity->axis, ((refEntity_t *)parent)->axis, tempAxis );
	MatrixMultiply( lerped.axis, tempAxis, entity->axis );
}


/*
===============
UI_SetLerpFrameAnimation
===============
*/
static void UI_SetLerpFrameAnimation( playerInfo_t *ci, lerpFrame_t *lf, int newAnimation ) {
	animation_t	*anim;

	lf->animationNumber = newAnimation;
	newAnimation &= ~ANIM_TOGGLEBIT;

	if ( newAnimation < 0 || newAnimation >= MAX_ANIMATIONS ) {
		trap_Error( va("Bad animation number: %i", newAnimation) );
	}

	anim = &ci->animations[ newAnimation ];

	lf->animation = anim;
	lf->animationTime = lf->frameTime + anim->initialLerp;
}


/*
===============
UI_RunLerpFrame
===============
*/
static void UI_RunLerpFrame( playerInfo_t *ci, lerpFrame_t *lf, int newAnimation ) {
	int			f;
	animation_t	*anim;

	// see if the animation sequence is switching
	if ( newAnimation != lf->animationNumber || !lf->animation ) {
		UI_SetLerpFrameAnimation( ci, lf, newAnimation );
	}

	// if we have passed the current frame, move it to
	// oldFrame and calculate a new frame
	if ( dp_realtime >= lf->frameTime ) {
		lf->oldFrame = lf->frame;
		lf->oldFrameTime = lf->frameTime;

		// get the next frame based on the animation
		anim = lf->animation;
		if ( anim->numFrames <= 0 || anim->frameLerp <= 0 ) {
			lf->frame = lf->oldFrame = anim->firstFrame > 0 ? anim->firstFrame : 0;
			lf->backlerp = 0;
			return;
		}
		if ( dp_realtime < lf->animationTime ) {
			lf->frameTime = lf->animationTime;		// initial lerp
		} else {
			lf->frameTime = lf->oldFrameTime + anim->frameLerp;
		}
		f = ( lf->frameTime - lf->animationTime ) / anim->frameLerp;
		if ( f >= anim->numFrames ) {
			f -= anim->numFrames;
			if ( anim->loopFrames ) {
				f %= anim->loopFrames;
				f += anim->numFrames - anim->loopFrames;
			} else {
				f = anim->numFrames - 1;
				// the animation is stuck at the end, so it
				// can immediately transition to another sequence
				lf->frameTime = dp_realtime;
			}
		}
		if ( f < 0 ) f = 0;
		lf->frame = anim->firstFrame + f;
		if ( dp_realtime > lf->frameTime ) {
			lf->frameTime = dp_realtime;
		}
	}

	if ( lf->frameTime > dp_realtime + 200 ) {
		lf->frameTime = dp_realtime;
	}

	if ( lf->oldFrameTime > dp_realtime ) {
		lf->oldFrameTime = dp_realtime;
	}
	// calculate current lerp value
	if ( lf->frameTime == lf->oldFrameTime ) {
		lf->backlerp = 0;
	} else {
		lf->backlerp = 1.0 - (float)( dp_realtime - lf->oldFrameTime ) / ( lf->frameTime - lf->oldFrameTime );
	}
}


/*
===============
UI_PlayerAnimation
===============
*/
static void UI_PlayerAnimation( playerInfo_t *pi, 
						int *legsOld, int *legs, float *legsBackLerp,
						int *torsoOld, int *torso, float *torsoBackLerp,
						int *headOld, int *head, float *headBackLerp) {

	// legs animation
	pi->legsAnimationTimer -= uis.frametime;
	if ( pi->legsAnimationTimer < 0 ) {
		pi->legsAnimationTimer = 0;
	}

	UI_LegsSequencing( pi );

	if ( pi->legs.yawing && ( pi->legsAnim & ~ANIM_TOGGLEBIT ) == ANIM_IDLE ) {
		UI_RunLerpFrame( pi, &pi->legs, ANIM_TURN );
	} else {
		UI_RunLerpFrame( pi, &pi->legs, pi->legsAnim );
	}
	*legsOld = pi->legs.oldFrame;
	*legs = pi->legs.frame;
	*legsBackLerp = pi->legs.backlerp;

	// torso animation
	pi->torsoAnimationTimer -= uis.frametime;
	if ( pi->torsoAnimationTimer < 0 ) {
		pi->torsoAnimationTimer = 0;
	}

	UI_TorsoSequencing( pi );

	UI_RunLerpFrame( pi, &pi->torso, pi->torsoAnim );
	*torsoOld = pi->torso.oldFrame;
	*torso = pi->torso.frame;
	*torsoBackLerp = pi->torso.backlerp;

	// ADDING FOR ZEQ2
	{
		int				torsoAnimNum;
		int				legsAnimNum;

		// NOTE: Torso animations take precedence over leg animations when deciding which
		//       head animation to play.
		torsoAnimNum = pi->torsoAnim & ~ANIM_TOGGLEBIT;
		if ( ANIM_FLY_UP == torsoAnimNum && pi->overrideHead ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_KI_CHARGE );
		} else if ( ANIM_FLY_DOWN == torsoAnimNum && pi->overrideHead ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_KI_CHARGE );
		} else if ( ANIM_FLOOR_RECOVER == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_FLOOR_RECOVER );
		} else if ( ANIM_WALK == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_WALK );
		} else if ( ANIM_RUN == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_RUN );
		} else if ( ANIM_JUMP_UP == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_JUMP_UP );
		} else if ( ANIM_LAND_UP == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_LAND_UP );
		} else if ( ANIM_JUMP_FORWARD == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_JUMP_FORWARD );
		} else if ( ANIM_LAND_FORWARD == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_LAND_FORWARD );
		} else if ( ANIM_JUMP_BACK == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_JUMP_BACK );
		} else if ( ANIM_LAND_BACK == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_LAND_BACK );
		} else if ( ANIM_SWIM_IDLE == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_SWIM_IDLE );
		} else if ( ANIM_SWIM == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_SWIM );
		} else if ( ANIM_DASH_RIGHT == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_DASH_RIGHT );
		} else if ( ANIM_DASH_LEFT == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_DASH_LEFT );
		} else if ( ANIM_DASH_FORWARD == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_DASH_FORWARD );
		} else if ( ANIM_DASH_BACKWARD == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_DASH_BACKWARD );
		} else if ( ANIM_KI_CHARGE == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_KI_CHARGE );
		} else if ( ANIM_PL_DOWN == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_PL_DOWN );
		} else if ( ANIM_PL_UP == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_PL_UP );
		} else if ( ANIM_TRANS_UP == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_TRANS_UP );
		} else if ( ANIM_TRANS_BACK == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_TRANS_BACK );
		} else if ( ANIM_FLY_IDLE == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_FLY_IDLE );
		} else if ( ANIM_FLY_START == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_FLY_START );
		} else if ( ANIM_FLY_FORWARD == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_FLY_FORWARD );
		} else if ( ANIM_FLY_BACKWARD == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_FLY_BACKWARD );
		} else if ( ANIM_FLY_UP == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_FLY_UP );
		} else if ( ANIM_FLY_DOWN == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_FLY_DOWN );
		} else if ( ANIM_STUNNED == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_STUNNED );
		} else if ( ANIM_PUSH == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_PUSH );
		} else if ( ANIM_DEFLECT == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_DEFLECT );
		} else if ( ANIM_BLOCK == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_BLOCK );
		} else if ( ANIM_SPEED_MELEE_ATTACK == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_SPEED_MELEE_ATTACK );
		} else if ( ANIM_SPEED_MELEE_DODGE == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_SPEED_MELEE_DODGE );
		} else if ( ANIM_SPEED_MELEE_BLOCK == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_SPEED_MELEE_BLOCK );
		} else if ( ANIM_SPEED_MELEE_HIT == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_SPEED_MELEE_HIT );
		} else if ( ANIM_BREAKER_MELEE_ATTACK1 == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_BREAKER_MELEE_ATTACK1 );
		} else if ( ANIM_BREAKER_MELEE_ATTACK2 == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_BREAKER_MELEE_ATTACK2 );
		} else if ( ANIM_BREAKER_MELEE_ATTACK3 == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_BREAKER_MELEE_ATTACK3 );
		} else if ( ANIM_BREAKER_MELEE_ATTACK4 == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_BREAKER_MELEE_ATTACK4 );
		} else if ( ANIM_BREAKER_MELEE_ATTACK5 == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_BREAKER_MELEE_ATTACK5 );
		} else if ( ANIM_BREAKER_MELEE_ATTACK6 == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_BREAKER_MELEE_ATTACK6 );
		} else if ( ANIM_BREAKER_MELEE_HIT1 == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_BREAKER_MELEE_HIT1 );
		} else if ( ANIM_BREAKER_MELEE_HIT2 == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_BREAKER_MELEE_HIT2 );
		} else if ( ANIM_BREAKER_MELEE_HIT3 == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_BREAKER_MELEE_HIT3 );
		} else if ( ANIM_BREAKER_MELEE_HIT4 == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_BREAKER_MELEE_HIT4 );
		} else if ( ANIM_BREAKER_MELEE_HIT5 == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_BREAKER_MELEE_HIT5 );
		} else if ( ANIM_BREAKER_MELEE_HIT6 == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_BREAKER_MELEE_HIT6 );
		} else if ( ANIM_POWER_MELEE_1_CHARGE == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_POWER_MELEE_1_CHARGE );
		} else if ( ANIM_POWER_MELEE_2_CHARGE == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_POWER_MELEE_2_CHARGE );
		} else if ( ANIM_POWER_MELEE_3_CHARGE == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_POWER_MELEE_3_CHARGE );
		} else if ( ANIM_POWER_MELEE_4_CHARGE == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_POWER_MELEE_4_CHARGE );
		} else if ( ANIM_POWER_MELEE_5_CHARGE == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_POWER_MELEE_5_CHARGE );
		} else if ( ANIM_POWER_MELEE_6_CHARGE == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_POWER_MELEE_6_CHARGE );
		} else if ( ANIM_POWER_MELEE_1_HIT == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_POWER_MELEE_1_HIT );
		} else if ( ANIM_POWER_MELEE_2_HIT == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_POWER_MELEE_2_HIT );
		} else if ( ANIM_POWER_MELEE_3_HIT == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_POWER_MELEE_3_HIT );
		} else if ( ANIM_POWER_MELEE_4_HIT == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_POWER_MELEE_4_HIT );
		} else if ( ANIM_POWER_MELEE_5_HIT == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_POWER_MELEE_5_HIT );
		} else if ( ANIM_POWER_MELEE_6_HIT == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_POWER_MELEE_6_HIT );
		} else if ( ANIM_STUNNED_MELEE == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_STUNNED_MELEE );
		} else if ( ANIM_KNOCKBACK == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_KNOCKBACK );
		} else if ( ANIM_KNOCKBACK_HIT_WALL == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_KNOCKBACK_HIT_WALL );
		} else if ( ANIM_KNOCKBACK_RECOVER_1 == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_KNOCKBACK_RECOVER_1 );
		} else if ( ANIM_KNOCKBACK_RECOVER_2 == torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, ANIM_KNOCKBACK_RECOVER_2 );
		} else if ( ANIM_KI_ATTACK1_PREPARE <= torsoAnimNum && ANIM_KI_ATTACK6_ALT_FIRE >= torsoAnimNum ) {
			UI_RunLerpFrame( pi, &pi->head, torsoAnimNum - ANIM_KI_ATTACK1_PREPARE + ANIM_KI_ATTACK1_PREPARE );
		} else {
			legsAnimNum = pi->legsAnim & ~ANIM_TOGGLEBIT;
			if ( 0 ) {
			} else {
				UI_RunLerpFrame( pi, &pi->head, ANIM_IDLE );
			}
		}
	}

	*headOld = pi->head.oldFrame;
	*head = pi->head.frame;
	*headBackLerp = pi->head.backlerp;

	// END ADDING
}


/*
==================
UI_SwingAngles
==================
*/
static void UI_SwingAngles( float destination, float swingTolerance, float clampTolerance,
					float speed, float *angle, qboolean *swinging ) {
	float	swing;
	float	move;
	float	scale;

	if ( !*swinging ) {
		// see if a swing should be started
		swing = AngleSubtract( *angle, destination );
		if ( swing > swingTolerance || swing < -swingTolerance ) {
			*swinging = qtrue;
		}
	}

	if ( !*swinging ) {
		return;
	}
	
	// modify the speed depending on the delta
	// so it doesn't seem so linear
	swing = AngleSubtract( destination, *angle );
	scale = fabs( swing );
	if ( scale < swingTolerance * 0.5 ) {
		scale = 0.5;
	} else if ( scale < swingTolerance ) {
		scale = 1.0;
	} else {
		scale = 2.0;
	}

	// swing towards the destination angle
	if ( swing >= 0 ) {
		move = uis.frametime * scale * speed;
		if ( move >= swing ) {
			move = swing;
			*swinging = qfalse;
		}
		*angle = AngleMod( *angle + move );
	} else if ( swing < 0 ) {
		move = uis.frametime * scale * -speed;
		if ( move <= swing ) {
			move = swing;
			*swinging = qfalse;
		}
		*angle = AngleMod( *angle + move );
	}

	// clamp to no more than tolerance
	swing = AngleSubtract( destination, *angle );
	if ( swing > clampTolerance ) {
		*angle = AngleMod( destination - (clampTolerance - 1) );
	} else if ( swing < -clampTolerance ) {
		*angle = AngleMod( destination + (clampTolerance - 1) );
	}
}


/*
======================
UI_MovedirAdjustment
======================
*/
static float UI_MovedirAdjustment( playerInfo_t *pi ) {
	vec3_t		relativeAngles;
	vec3_t		moveVector;

	VectorSubtract( pi->viewAngles, pi->moveAngles, relativeAngles );
	AngleVectors( relativeAngles, moveVector, NULL, NULL );
	if ( Q_fabs( moveVector[0] ) < 0.01 ) {
		moveVector[0] = 0.0;
	}
	if ( Q_fabs( moveVector[1] ) < 0.01 ) {
		moveVector[1] = 0.0;
	}

	if ( moveVector[1] == 0 && moveVector[0] > 0 ) {
		return 0;
	}
	if ( moveVector[1] < 0 && moveVector[0] > 0 ) {
		return 22;
	}
	if ( moveVector[1] < 0 && moveVector[0] == 0 ) {
		return 45;
	}
	if ( moveVector[1] < 0 && moveVector[0] < 0 ) {
		return -22;
	}
	if ( moveVector[1] == 0 && moveVector[0] < 0 ) {
		return 0;
	}
	if ( moveVector[1] > 0 && moveVector[0] < 0 ) {
		return 22;
	}
	if ( moveVector[1] > 0 && moveVector[0] == 0 ) {
		return  -45;
	}

	return -22;
}


/*
===============
UI_PlayerAngles
===============
*/
static void UI_PlayerAngles( playerInfo_t *pi, vec3_t legs[3], vec3_t torso[3], vec3_t head[3] ) {
	vec3_t		legsAngles, torsoAngles, headAngles;
	float		dest;
	float		adjust;

	VectorCopy( pi->viewAngles, headAngles );
	headAngles[YAW] = AngleMod( headAngles[YAW] );
	VectorClear( legsAngles );
	VectorClear( torsoAngles );

	// --------- yaw -------------

	// allow yaw to drift a bit
	if ( ( pi->legsAnim & ~ANIM_TOGGLEBIT ) != ANIM_IDLE 
		|| ( pi->torsoAnim & ~ANIM_TOGGLEBIT ) != ANIM_IDLE  ) {
		// if not standing still, always point all in the same direction
		pi->torso.yawing = qtrue;	// always center
		pi->torso.pitching = qtrue;	// always center
		pi->legs.yawing = qtrue;	// always center
	}

	// adjust legs for movement dir
	adjust = UI_MovedirAdjustment( pi );
	legsAngles[YAW] = headAngles[YAW] + adjust;
	torsoAngles[YAW] = headAngles[YAW] + 0.25 * adjust;


	// torso
	UI_SwingAngles( torsoAngles[YAW], 25, 90, SWINGSPEED, &pi->torso.yawAngle, &pi->torso.yawing );
	UI_SwingAngles( legsAngles[YAW], 40, 90, SWINGSPEED, &pi->legs.yawAngle, &pi->legs.yawing );

	torsoAngles[YAW] = pi->torso.yawAngle;
	legsAngles[YAW] = pi->legs.yawAngle;

	// --------- pitch -------------

	// only show a fraction of the pitch angle in the torso
	if ( headAngles[PITCH] > 180 ) {
		dest = (-360 + headAngles[PITCH]) * 0.75;
	} else {
		dest = headAngles[PITCH] * 0.75;
	}
	UI_SwingAngles( dest, 15, 30, 0.1f, &pi->torso.pitchAngle, &pi->torso.pitching );
	torsoAngles[PITCH] = pi->torso.pitchAngle;

	// torso rotation locked?
//	if ( pi->fixedtorso ) {
		torsoAngles[PITCH] = 0.0f;
//	}

//	if ( pi->fixedlegs ) {
		legsAngles[YAW] = torsoAngles[YAW];
		legsAngles[PITCH] = 0.0f;
		legsAngles[ROLL] = 0.0f;
//	}
	// pull the angles back out of the hierarchial chain
	AnglesSubtract( headAngles, torsoAngles, headAngles );
	AnglesSubtract( torsoAngles, legsAngles, torsoAngles );
	AnglesToAxis( legsAngles, legs );
	AnglesToAxis( torsoAngles, torso );
	AnglesToAxis( headAngles, head );
}


/*
===============
UI_PlayerFloatSprite
===============
*/
static void UI_PlayerFloatSprite( playerInfo_t *pi, vec3_t origin, qhandle_t shader ) {
	refEntity_t		ent;

	memset( &ent, 0, sizeof( ent ) );
	VectorCopy( origin, ent.origin );
	ent.origin[2] += 48;
	ent.reType = RT_SPRITE;
	ent.customShader = shader;
	ent.radius = 10;
	ent.renderfx = 0;
	trap_R_AddRefEntityToScene( &ent );
}


/*
======================
UI_MachinegunSpinAngle
======================
*/
float	UI_MachinegunSpinAngle( playerInfo_t *pi ) {
	int		delta;
	float	angle;
	float	speed;
	int		torsoAnim;
/*
	delta = dp_realtime - pi->barrelTime;
	if ( pi->barrelSpinning ) {
		angle = pi->barrelAngle + delta * SPIN_SPEED;
	} else {
		if ( delta > COAST_TIME ) {
			delta = COAST_TIME;
		}

		speed = 0.5 * ( SPIN_SPEED + (float)( COAST_TIME - delta ) / COAST_TIME );
		angle = pi->barrelAngle + delta * speed;
	}

	torsoAnim = pi->torsoAnim  & ~ANIM_TOGGLEBIT;

	if( torsoAnim == ANIM_ATTACK2 ) {
		torsoAnim = ANIM_ATTACK;
	}
	if ( pi->barrelSpinning == !(torsoAnim == ANIM_ATTACK) ) {
		pi->barrelTime = dp_realtime;
		pi->barrelAngle = AngleMod( angle );
		pi->barrelSpinning = !!(torsoAnim == ANIM_ATTACK);
	}
*/
	return angle;
}


/*
===============
UI_DrawPlayer
===============
*/
static qboolean uiSelectorPreview, uiPortraitPreview;
static qhandle_t uiArrivalEffect;
static int uiArrivalAge=-1;

static qboolean UI_AddPlayerArrival(const vec3_t origin, float low, float high) {
	refEntity_t sprite;
	float progress;
	if (uiArrivalAge<0 || uiArrivalAge>=UI_ARRIVAL_FLASH_MS || !uiArrivalEffect) return qtrue;
	progress=uiArrivalAge/(float)UI_ARRIVAL_FLASH_MS;
	memset(&sprite,0,sizeof(sprite));
	AxisClear(sprite.axis);
	VectorCopy(origin,sprite.origin);
	sprite.origin[0]-=(high-low)*.13f;
	sprite.origin[2]+=(high+low)*.5f;
	sprite.radius=(high-low)*(.47f+.16f*progress);
	sprite.reType=RT_SPRITE;
	sprite.customShader=uiArrivalEffect;
	sprite.shaderRGBA[0]=sprite.shaderRGBA[1]=sprite.shaderRGBA[2]=255;
	sprite.shaderRGBA[3]=(byte)(255*(1-progress));
	trap_R_AddRefEntityToScene(&sprite);
	return uiArrivalAge>=UI_ARRIVAL_REVEAL_MS;
}

static void UI_ReadPreviewAura(const char *path, qboolean *enabled, playerInfo_t *pi, char *spikes)
{
	fileHandle_t file;
	char data[16384], *p, *token;
	int axis, size;

	size = trap_FS_FOpenFile(path, &file, FS_READ);
	if (size > 0 && size < sizeof(data)) {
		trap_FS_Read(data, size, file);
		data[size] = 0;
		p = data;
		while ((token = COM_Parse(&p))[0]) {
			if (!Q_stricmp(token, "auraAlways")) {
				token = COM_ParseExt(&p, qfalse);
				*enabled = !Q_stricmp(token, "true");
			} else if (!Q_stricmp(token, "auraShader")) {
				Q_strncpyz(spikes, COM_ParseExt(&p, qfalse), MAX_QPATH);
			} else if (!Q_stricmp(token, "auraScale")) {
				pi->previewAuraScale = atof(COM_ParseExt(&p, qfalse));
			} else if (!Q_stricmp(token, "auraLength")) {
				pi->previewAuraLength = atof(COM_ParseExt(&p, qfalse));
			} else if (!Q_stricmp(token, "auraTagCount")) {
				for (axis = 0; axis < 3; axis++)
					pi->previewAuraTags[axis] = Com_Clamp(0, 16, atoi(COM_ParseExt(&p, qfalse)));
			} else if (!Q_stricmp(token, "auraColor")) {
				for (axis = 0; axis < 3; axis++) {
					token = COM_ParseExt(&p, qfalse);
					if (!token[0]) break;
					pi->previewAuraColor[axis] = Com_Clamp(0, 1, atof(token));
				}
			}
			while (p && *p && *p != '\n') p++;
		}
	}
	if (file) trap_FS_FCloseFile(file);
}

#include "../ascendant_aura_normal.h"
#include "../CGame/cg_auras.h"
#include "../ascendant_aura_hull.h"

/* Project the effect in the preview camera, independently of the model.
 * Fade the last part of oversized spikes before the viewport scissor. */
static float uiAuraTanX,uiAuraTanY;
static void UI_PreviewAuraQuad(qhandle_t material, polyVert_t *vertices) {
    polyVert_t quad[4];
    int i,k,visible=0;
    for(i=0;i<4;i++) {
        float *v=quad[i].xyz;
        float x,y,fade;
        quad[i]=vertices[i];
        /* The roster column is narrower than a free combat camera. */
        if(uiArrivalAge<0) {
            v[1]*=.74f;
            v[2]*=.78f;
            quad[i].modulate[3]*=.76f;
        }
        /* Both preview renderers use the identity view at the origin. */
        x=fabs(v[1])*uiAuraTanX;
        y=fabs(v[2])*uiAuraTanY;
        fade=v[0]>.01f ? Com_Clamp(0,1,(.985f-(x>y?x:y)/v[0])*6.0f) : 0;
        if(fade>0)visible=1;
        if(fade<1) {
            fade=fade*fade*(3-2*fade);
            for(k=0;k<4;k++)quad[i].modulate[k]*=fade;
        }
    }
    if(visible)trap_R_AddPolyToScene(material,4,quad);
}

#include "ui_aura_authored.inc"

static qboolean UI_ProjectAuraPoint(const refdef_t *view, auraTag_t *point)
{
	vec3_t offset;
	float depth;
	VectorSubtract(point->pos_world, view->vieworg, offset);
	depth = DotProduct(offset, view->viewaxis[0]);
	if (depth <= 0) return qfalse;
	point->pos_screen[0] = -DotProduct(offset, view->viewaxis[1]) / depth;
	point->pos_screen[1] = -DotProduct(offset, view->viewaxis[2]) / depth;
	return qtrue;
}

static void UI_DrawCombatAura(const playerInfo_t *pi, const refEntity_t *body,
	const refEntity_t *torso, const refEntity_t *head, const refdef_t *view, int time)
{
	static auraState_t hull;
	const char *tagPrefix[3] = {"head_", "", "lower_"};
	const refEntity_t *parts[3];
	auraConfig_t *config = &hull.configurations[0];
	auraTag_t *point;
	orientation_t tag;
	vec3_t axis;
	char name[32], setting[16];
	int part, i, k, count = 0;
	qboolean coarse, modern;
	float size = sqrt(Com_Clamp(.5f, 2.2f, pi->previewAuraScale / 1.5f));
    if(uiPortraitPreview)return;
    uiAuraTanX=1.0f/tan(DEG2RAD(view->fov_x)*.5f);
    uiAuraTanY=1.0f/tan(DEG2RAD(view->fov_y)*.5f);
	parts[0] = head;
	parts[1] = torso;
	parts[2] = body;
	VectorCopy(body->axis[2], axis);
	if (VectorNormalize(axis) < .1f) VectorSet(axis, 0, 0, 1);
	trap_Cvar_VariableStringBuffer("cg_auraModern", setting, sizeof(setting));
	modern = !setting[0] || atoi(setting) != 0;
	trap_Cvar_VariableStringBuffer("cg_particlesQuality", setting, sizeof(setting));
	coarse = setting[0] && atoi(setting) <= 0;
	if(modern)UI_DrawAuthoredAura(pi,parts,view,axis,size,time);
	else uiAuthoredValid=qfalse;
	if (modern&&!uiAuthoredValid) {
		AN_Render(pi->previewAuraShader, body->origin, axis, view->vieworg, pi->previewAuraColor,
			size, 0, 1, time, 0, coarse ? 1 : 12, coarse ? 2 : 8, coarse, !coarse, qfalse, (anBandEdit_t)0, UI_PreviewAuraQuad);
		if (!coarse)
			AN_GroupedCurrentsRender(pi->previewAuraGroups, body->origin, axis, view->vieworg,
				pi->previewAuraColor, size, 1, time, 0, 8, UI_PreviewAuraQuad);
	}

    if(uiAuthoredValid){
     qboolean hullNeeded=(uiAuthoredProfile.legacyMask&AURA_LAYER_SPIKES)!=0;
     for(i=0;i<uiAuthoredProfile.count;i++)if(uiAuthoredProfile.strokes[i].kind==5)hullNeeded=qtrue;
     if(!hullNeeded)return;
    }
	if (!pi->previewAuraSpikes) return;
	VectorCopy(body->origin, hull.origin);
	config->auraShader = pi->previewAuraSpikes;
	VectorCopy(AuraProfileColor(uiAuthoredValid?&uiAuthoredProfile:NULL,pi->previewAuraColor),config->auraColor);
	for (part = 0; part < 3; part++) {
		const refEntity_t *model = parts[part] ? parts[part] : body;
		const char *prefix = torso ? "" : tagPrefix[part];
		for (i = 0; i < pi->previewAuraTags[part]; i++) {
			Com_sprintf(name, sizeof(name), "%stag_aura%d", prefix, i);
			if (!trap_CM_LerpTag(&tag, model->hModel, model->oldframe, model->frame, 1-model->backlerp, name))
				continue;
			point = &hull.convexHull[count];
			VectorCopy(model->origin, point->pos_world);
			for (k = 0; k < 3; k++)
				VectorMA(point->pos_world, tag.origin[k], model->axis[k], point->pos_world);
			if (modern) AM_FitPoint(body->origin, axis, size, point->pos_world);
			point->is_tail = qfalse;
			if (UI_ProjectAuraPoint(view, point)) count++;
		}
	}
	VectorMA(body->origin, pi->previewAuraScale * pi->previewAuraLength, axis, hull.tailPos);
	if (modern) AM_FitPoint(body->origin, axis, size, hull.tailPos);
	point = &hull.convexHull[count];
	VectorCopy(hull.tailPos, point->pos_world);
	point->is_tail = qtrue;
	if (UI_ProjectAuraPoint(view, point)) count++;
	if (count < 3) return;
	hull.convexHullCount = count;
	VectorCopy(body->origin, hull.rootPos);
	CG_Aura_MarkRootPoint(&hull);
	if (!CG_Aura_ArrangeConvexHull(hull.convexHull, &hull.convexHullCount)) return;
	CG_Aura_SetHullAttributes(&hull, view->vieworg);
    if(!uiAuthoredValid||(uiAuthoredProfile.legacyMask&AURA_LAYER_SPIKES))
     for(i=0;i<NR_AURASPIKES;i++)CG_LerpSpike(&hull,config,i,1,view->vieworg,time,modern,UI_PreviewAuraQuad);
    if(uiAuthoredValid){
     int j,copies=0;
     for(j=0;j<uiAuthoredProfile.count;j++)if(uiAuthoredProfile.strokes[j].kind==5)copies++;
     for(j=0;j<uiAuthoredProfile.count;j++)if(uiAuthoredProfile.strokes[j].kind==5){
      uiAuthoredEntry=&uiAuthoredProfile.strokes[j];
      for(i=0;i<NR_AURASPIKES&&i<2304/copies;i++)CG_LerpSpike(&hull,config,i,1,view->vieworg,time,modern,UI_AuthoredHullQuad);
     }
    }
}

static void UI_PreviewAccent(const playerInfo_t *pi, const vec3_t origin)
{
	vec3_t light;
	VectorCopy(origin, light);
	if (uiSelectorPreview && pi->previewKaioken) {
		light[0] -= 38;
		light[2] += 19;
		trap_R_AddLightToScene(light, 124, 1, .08f, .08f);
	} else if (uiSelectorPreview && pi->previewAuraShader) {
		/* The cel aura stages are additive. Use a restrained key light. */
		light[0] -= 34;
		light[1] += 65;
		light[2] += 28;
		trap_R_AddLightToScene(light, 110,
			0.65f + 0.35f*pi->previewAuraColor[0],
			0.65f + 0.35f*pi->previewAuraColor[1],
			0.65f + 0.35f*pi->previewAuraColor[2]);
	} else {
		light[1] += 100;
		trap_R_AddLightToScene(light, 500, 1, 1, 1);
	}
}
void UI_DrawSelectorPlayer(float x,float y,float w,float h,playerInfo_t *pi,int time) {
	uiSelectorPreview=qtrue;
	trap_Cvar_Set("ui_selectorPreviewBounds","1");
	UI_DrawPlayer(x,y,w,h,pi,time);
	trap_Cvar_Set("ui_selectorPreviewBounds","0");
	uiSelectorPreview=qfalse;
}

void UI_DrawPortraitPlayer(playerInfo_t *pi) {
	vec3_t angle = {0, 158, 0};
	UI_PlayerInfo_SetInfo(pi,ANIM_IDLE,ANIM_IDLE,angle,vec3_origin,WP_NONE,qfalse);
	uiPortraitPreview = qtrue;
	UI_DrawSelectorPlayer(0,0,256,256,pi,427);
	uiPortraitPreview = qfalse;
}

void UI_DrawArrivingPlayer(float x,float y,float w,float h,playerInfo_t *pi,int time,qhandle_t effect,int age) {
	uiArrivalEffect=effect;
	uiArrivalAge=age;
	UI_DrawSelectorPlayer(x,y,w,h,pi,time);
	uiArrivalAge=-1;
}

static qboolean UI_FitPreview(playerInfo_t *pi,refEntity_t *legs,refEntity_t *torso,
	refEntity_t *head,refdef_t *view,vec3_t origin) {
	refEntity_t parts[3];
	vec3_t mins,maxs,lo,hi,point;
	float distance,fit;
	int count,i,j,k,corner;
	if(!uiSelectorPreview) return qtrue;
	parts[0]=*legs;parts[0].hModel=pi->legsModel;VectorClear(parts[0].origin);
	count=1;
	if(!pi->fullBodyIQM && pi->torsoModel && pi->headModel) {
		parts[1]=*torso;parts[1].hModel=pi->torsoModel;
		UI_PositionRotatedEntityOnTag(&parts[1],&parts[0],pi->legsModel,"tag_torso");
		parts[2]=*head;parts[2].hModel=pi->headModel;
		UI_PositionRotatedEntityOnTag(&parts[2],&parts[1],pi->torsoModel,"tag_head");count=3;
	}
	ClearBounds(lo,hi);
	for(i=0;i<count;i++) {
		trap_Cvar_Set("ui_selectorPreviewFrame",va("%d",parts[i].frame));
		trap_Cvar_Set("ui_selectorPreviewOldFrame",va("%d",parts[i].oldframe));
		trap_R_ModelBounds(parts[i].hModel,mins,maxs);
		for(corner=0;corner<8;corner++) {
			VectorCopy(parts[i].origin,point);
			for(j=0;j<3;j++) for(k=0;k<3;k++)
				point[k]+=((corner & (1<<j)) ? maxs[j] : mins[j])*parts[i].axis[j][k];
			AddPointToBounds(point,lo,hi);
		}
	}
	if(hi[2]-lo[2]<1 || view->fov_x<=0 || view->fov_y<=0) return qtrue;
	distance=0.60f*(hi[2]-lo[2])/tan(DEG2RAD(view->fov_y)*0.5f);
	fit=0.60f*(hi[1]-lo[1])/tan(DEG2RAD(view->fov_x)*0.5f);
	if(fit>distance) distance=fit;
    if(pi->previewAuraShader && !uiPortraitPreview && uiArrivalAge<0)
        distance*=1.17f;
	origin[0]=distance-lo[0];
	origin[1]=-0.5f*(lo[1]+hi[1]);
	origin[2]=-0.5f*(lo[2]+hi[2]);
	if (uiPortraitPreview) {
		origin[0]=distance*.32f-lo[0];
		origin[2]-=(hi[2]-lo[2])*.32f;
        /* A long cape can dominate the body bounds. Frame a rigid head
         * by its own tag and dimensions, leaving room for the shoulders. */
        if(count==3 && pi->staticHeadMD3 && maxs[2]-mins[2]>1) {
            float span=maxs[2]-mins[2];
            if(maxs[1]-mins[1]>span)span=maxs[1]-mins[1];
            VectorAdd(mins,maxs,point);
            VectorScale(point,.5f,point);
            VectorCopy(parts[2].origin,origin);
            for(j=0;j<3;j++)VectorMA(origin,point[j],parts[2].axis[j],origin);
            VectorNegate(origin,origin);
            origin[0]+=1.16f*span/tan(DEG2RAD(view->fov_y)*.5f);
            origin[2]+=span*.28f;
        }
	}
	return UI_AddPlayerArrival(origin,lo[2],hi[2]);
}

void UI_DrawPlayer( float x, float y, float w, float h, playerInfo_t *pi, int time ) {
	refdef_t		refdef;
	refEntity_t		legs;
	refEntity_t		torso;
	refEntity_t		head;
	refEntity_t		gun;
	refEntity_t		barrel;
	refEntity_t		flash;
	vec3_t			origin;
	int				renderfx;
	vec3_t			mins = {-16, -16, -24};
	vec3_t			maxs = {16, 16, 32};
	float			len;
	float			modelHeight;
	float			modelWidth;
	float			xx;

	if(pi->legsModel && !pi->torsoModel && !pi->headModel)
	{
		UI_DrawPlayer_zMesh(x,y,w,h,pi,time);
		return;
	}
	if ( !pi->legsModel || !pi->torsoModel || !pi->headModel || !pi->animations[0].numFrames ) {
		return;
	}

	dp_realtime = time;

	if ( pi->pendingWeapon != -1 && dp_realtime > pi->weaponTimer ) {
		pi->weapon = pi->pendingWeapon;
		pi->lastWeapon = pi->pendingWeapon;
		pi->pendingWeapon = -1;
		pi->weaponTimer = 0;
	}

	UI_AdjustFrom640( &x, &y, &w, &h );

	y -= jumpHeight;

	memset( &refdef, 0, sizeof( refdef ) );
	memset( &legs, 0, sizeof(legs) );
	memset( &torso, 0, sizeof(torso) );
	memset( &head, 0, sizeof(head) );

	refdef.rdflags = RDF_NOWORLDMODEL;

	AxisClear( refdef.viewaxis );

	refdef.x = x;
	refdef.y = y;
	if (uiPortraitPreview) {
		refdef.x = 0;
		refdef.y = uis.glconfig.vidHeight-256;
		w = h = 256;
	}
	refdef.width = w;
	refdef.height = h;

	refdef.fov_x = (int)((float)refdef.width / 640.0f * 35.0f);
	xx = refdef.width / tan( refdef.fov_x / 360 * M_PI );
	refdef.fov_y = atan2( refdef.height, xx );
	refdef.fov_y *= ( 360 / M_PI );

	// Fit each one-piece IQM from its actual bounds. A slightly tighter camera
	// makes these previews comparable to segmented MD3 characters; very tall
	// or broad models automatically move farther away instead of being clipped.
	if ( pi->fullBodyIQM ) {
		trap_R_ModelBounds(pi->legsModel,mins,maxs);
		modelHeight = maxs[2] - mins[2];
		modelWidth = maxs[0] - mins[0];
		if ( (maxs[1] - mins[1]) > modelWidth ) modelWidth = maxs[1] - mins[1];
		if ( modelHeight < 1.0f ) modelHeight = 56.0f;
		if ( modelWidth < 1.0f ) modelWidth = 32.0f;
		len = 0.82f * modelHeight;
		if ( 0.50f * modelWidth > len ) len = 0.50f * modelWidth;
		if ( len < 44.0f ) len = 44.0f;
	} else {
		len = 0.90f * ( maxs[2] - mins[2] );
		if ( len < 50.0f ) len = 50.0f;
	}
	origin[0] = len / tan( DEG2RAD(refdef.fov_x) * 0.5 );
	if ( uiSelectorPreview && pi->fullBodyIQM && refdef.fov_x > 0 && refdef.fov_y > 0 ) {
		/* Respect BOTH viewport axes, including tall/broad giant models. */
		float verticalFit = 0.60f * modelHeight / tan(DEG2RAD(refdef.fov_y)*0.5f);
		float horizontalFit = 0.60f * modelWidth / tan(DEG2RAD(refdef.fov_x)*0.5f);
		if ( verticalFit > origin[0] ) origin[0] = verticalFit;
		if ( horizontalFit > origin[0] ) origin[0] = horizontalFit;
	}
	origin[1] = 0.5 * ( mins[1] + maxs[1] );
	origin[2] = -0.5 * ( mins[2] + maxs[2] );

	refdef.time = dp_realtime;

	trap_R_ClearScene();

	// get the rotation information
	UI_PlayerAngles( pi, legs.axis, torso.axis, head.axis );
	
	// get the animation state (after rotation, to allow feet shuffle)
	UI_PlayerAnimation( pi, &legs.oldframe, &legs.frame, &legs.backlerp,
		 &torso.oldframe, &torso.frame, &torso.backlerp,
		 &head.oldframe, &head.frame, &head.backlerp);

    if(pi->staticHeadMD3) {
        head.oldframe=head.frame=0;
        head.backlerp=0;
    }
	if (!UI_FitPreview(pi,&legs,&torso,&head,&refdef,origin)) {
		trap_R_RenderScene(&refdef);
		return;
	}
	renderfx = RF_LIGHTING_ORIGIN | RF_NOSHADOW;

	//
	// add the legs
	//
	legs.hModel = pi->legsModel;
	legs.customSkin = pi->legsSkin;

	VectorCopy( origin, legs.origin );

	VectorCopy( origin, legs.lightingOrigin );
	legs.renderfx = renderfx;
	VectorCopy (legs.origin, legs.oldorigin);

	trap_R_AddRefEntityToScene( &legs );

	if (!legs.hModel) {
		return;
	}

	//
	// add the torso
	//
	if (!pi->fullBodyIQM) {
	torso.hModel = pi->torsoModel;
	if (!torso.hModel) {
		return;
	}

	torso.customSkin = pi->torsoSkin;

	VectorCopy( origin, torso.lightingOrigin );

	UI_PositionRotatedEntityOnTag( &torso, &legs, pi->legsModel, "tag_torso");

	torso.renderfx = renderfx;

	trap_R_AddRefEntityToScene( &torso );

	//
	// add the head
	//
	head.hModel = pi->headModel;
	if (!head.hModel) {
		return;
	}
	head.customSkin = pi->headSkin;

	VectorCopy( origin, head.lightingOrigin );

	UI_PositionRotatedEntityOnTag( &head, &torso, pi->torsoModel, "tag_head");

	head.renderfx = renderfx;

	trap_R_AddRefEntityToScene( &head );
	}
/*
	//
	// add the gun
	//
	if ( pi->currentWeapon != WP_NONE ) {
		memset( &gun, 0, sizeof(gun) );
		gun.hModel = pi->weaponModel;
		VectorCopy( origin, gun.lightingOrigin );
		UI_PositionEntityOnTag( &gun, &torso, pi->torsoModel, "tag_weapon");
		gun.renderfx = renderfx;
		trap_R_AddRefEntityToScene( &gun );
	}

	//
	// add the spinning barrel
	//
	if ( pi->realWeapon == WP_MACHINEGUN || pi->realWeapon == WP_GAUNTLET || pi->realWeapon == WP_BFG ) {
		vec3_t	angles;

		memset( &barrel, 0, sizeof(barrel) );
		VectorCopy( origin, barrel.lightingOrigin );
		barrel.renderfx = renderfx;

		barrel.hModel = pi->barrelModel;
		angles[YAW] = 0;
		angles[PITCH] = 0;
		angles[ROLL] = UI_MachinegunSpinAngle( pi );
		if( pi->realWeapon == WP_GAUNTLET || pi->realWeapon == WP_BFG ) {
			angles[PITCH] = angles[ROLL];
			angles[ROLL] = 0;
		}
		AnglesToAxis( angles, barrel.axis );

		UI_PositionRotatedEntityOnTag( &barrel, &gun, pi->weaponModel, "tag_barrel");

		trap_R_AddRefEntityToScene( &barrel );
	}

	//
	// add muzzle flash
	//
	if ( dp_realtime <= pi->muzzleFlashTime ) {
		if ( pi->flashModel ) {
			memset( &flash, 0, sizeof(flash) );
			flash.hModel = pi->flashModel;
			VectorCopy( origin, flash.lightingOrigin );
			UI_PositionEntityOnTag( &flash, &gun, pi->weaponModel, "tag_flash");
			flash.renderfx = renderfx;
			trap_R_AddRefEntityToScene( &flash );
		}

		// make a dlight for the flash
		if ( pi->flashDlightColor[0] || pi->flashDlightColor[1] || pi->flashDlightColor[2] ) {
			trap_R_AddLightToScene( flash.origin, 200 + (rand()&31), pi->flashDlightColor[0],
				pi->flashDlightColor[1], pi->flashDlightColor[2] );
		}
	}
*/
	//
	// add the chat icon
	//
	if ( pi->chat ) {
		UI_PlayerFloatSprite( pi, origin, trap_R_RegisterShaderNoMip( "chatBubble" ) );
	}

	//
	// add an accent light
	//
	if (uiSelectorPreview && pi->previewAuraShader)
		UI_DrawCombatAura(pi, &legs, pi->fullBodyIQM ? NULL : &torso,
			pi->fullBodyIQM ? NULL : &head, &refdef, time*PLAYER_MODEL_SPEED);
	UI_PreviewAccent(pi, origin);
	trap_R_RenderScene( &refdef );
}
void UI_DrawPlayer_zMesh( float x, float y, float w, float h, playerInfo_t *pi, int time ) {
	refdef_t		refdef;
	refEntity_t		legs;
	refEntity_t		torso;
	refEntity_t		head;
	refEntity_t		gun;
	refEntity_t		barrel;
	refEntity_t		flash;
	vec3_t			origin;
	int				renderfx;
	vec3_t			mins = {-16, -16, -24};
	vec3_t			maxs = {16, 16, 32};
	float			len;
	float			xx;

	if ( !pi->legsModel || !pi->animations[0].numFrames ) {
		return;
	}

	dp_realtime = time;

	if ( pi->pendingWeapon != -1 && dp_realtime > pi->weaponTimer ) {
		pi->weapon = pi->pendingWeapon;
		pi->lastWeapon = pi->pendingWeapon;
		pi->pendingWeapon = -1;
		pi->weaponTimer = 0;
	}

	UI_AdjustFrom640( &x, &y, &w, &h );

	y -= jumpHeight;

	memset( &refdef, 0, sizeof( refdef ) );
	memset( &legs, 0, sizeof(legs) );

	refdef.rdflags = RDF_NOWORLDMODEL;

	AxisClear( refdef.viewaxis );

	refdef.x = x;
	refdef.y = y;
	if (uiPortraitPreview) {
		refdef.x = 0;
		refdef.y = uis.glconfig.vidHeight-256;
		w = h = 256;
	}
	refdef.width = w;
	refdef.height = h;

	refdef.fov_x = (int)((float)refdef.width / 640.0f * 35.0f);
	xx = refdef.width / tan( refdef.fov_x / 360 * M_PI );
	refdef.fov_y = atan2( refdef.height, xx );
	refdef.fov_y *= ( 360 / M_PI );

	// calculate distance so the player nearly fills the box
	len = 0.90f * ( maxs[2] - mins[2] );
	if ( len < 50.0f ) len = 50.0f;
	origin[0] = len / tan( DEG2RAD(refdef.fov_x) * 0.5 );
	origin[1] = 0.5 * ( mins[1] + maxs[1] );
	origin[2] = -0.5 * ( mins[2] + maxs[2] );

	refdef.time = dp_realtime;

	trap_R_ClearScene();

	// get the rotation information
	UI_PlayerAngles( pi, legs.axis, torso.axis, head.axis );
	
	// get the animation state (after rotation, to allow feet shuffle)
	UI_PlayerAnimation( pi, &legs.oldframe, &legs.frame, &legs.backlerp,
		 &torso.oldframe, &torso.frame, &torso.backlerp,
		 &head.oldframe, &head.frame, &head.backlerp);

	if (!UI_FitPreview(pi,&legs,&torso,&head,&refdef,origin)) {
		trap_R_RenderScene(&refdef);
		return;
	}
	renderfx = RF_LIGHTING_ORIGIN | RF_NOSHADOW;

	//
	// add the legs
	//
	legs.hModel = pi->legsModel;
	legs.customSkin = pi->legsSkin;

	VectorCopy( origin, legs.origin );

	VectorCopy( origin, legs.lightingOrigin );
	legs.renderfx = renderfx;
	VectorCopy (legs.origin, legs.oldorigin);

	trap_R_AddRefEntityToScene( &legs );

	if (!legs.hModel) {
		return;
	}

	//
	// add the chat icon
	//
	if ( pi->chat ) {
		UI_PlayerFloatSprite( pi, origin, trap_R_RegisterShaderNoMip( "chatBubble" ) );
	}

	//
	// add an accent light
	//
	if (uiSelectorPreview && pi->previewAuraShader)
		UI_DrawCombatAura(pi, &legs, NULL, NULL, &refdef, time*PLAYER_MODEL_SPEED);
	UI_PreviewAccent(pi, origin);
	trap_R_RenderScene( &refdef );
}


/*
==========================
UI_RegisterClientSkin
==========================
*/
static int uiPreviewRequestedTier=1;
static qboolean uiPreviewStepping, uiPreviewSpent, uiPreviewWaiting;
static struct {
	char path[MAX_QPATH*2];
	qboolean exists;
} uiPreviewFiles[32];
static int uiPreviewFileCount;

static qboolean UI_PreviewFileExists(const char *path)
{
	int i;
	qboolean exists;
	if (!uiPreviewStepping) return trap_FS_FOpenFile(path,NULL,FS_READ)>0;
	for (i=0; i<uiPreviewFileCount; i++)
		if (!Q_stricmp(uiPreviewFiles[i].path,path)) return uiPreviewFiles[i].exists;
	exists=trap_FS_FOpenFile(path,NULL,FS_READ)>0;
	if (i<ARRAY_LEN(uiPreviewFiles) && strlen(path)<sizeof(uiPreviewFiles[i].path)) {
		Q_strncpyz(uiPreviewFiles[i].path,path,sizeof(uiPreviewFiles[i].path));
		uiPreviewFiles[i].exists=exists;
		uiPreviewFileCount++;
	}
	return exists;
}
static const char *UI_PreviewTierPath(const char *filename) {
	static char path[MAX_QPATH*2];const char *tier=strstr(filename,"/tier1/");
	if(uiPreviewRequestedTier<=1 || !tier)return filename;
	Com_sprintf(path,sizeof(path),"%.*s/tier%d/%s",(int)(tier-filename),filename,uiPreviewRequestedTier,tier+7);
	if(UI_PreviewFileExists(path))return path;return filename;
}
/* Only one uncached registration per frame. Graphics handles stay on the
 * render thread and the VM retries from the last resolved dependency. */
#define PREVIEW_RESOURCE_CACHE 192
static struct {
	char path[MAX_QPATH*2];
	qhandle_t handle;
	qboolean skin;
} uiPreviewResources[PREVIEW_RESOURCE_CACHE];
static int uiPreviewResourceNext;

static qhandle_t UI_PreviewRegister(const char *path, qboolean skin) {
	qhandle_t result;
	int i, started;
	if (uiPreviewStepping) {
		for (i=0;i<PREVIEW_RESOURCE_CACHE;i++) {
			if (uiPreviewResources[i].skin==skin && !Q_stricmp(uiPreviewResources[i].path,path))
				return uiPreviewResources[i].handle;
		}
		if (!UI_PreviewFileExists(path)) return 0;
		if (uiPreviewSpent) {
			uiPreviewWaiting=qtrue;
			return 0;
		}
		uiPreviewSpent=qtrue;
	}
	started=trap_Milliseconds();
	if (skin && uiPreviewStepping && trap_Cvar_VariableValue("cl_previewSkinSteps"))
		result=trap_R_RegisterSkinStep(path);
	else if(!skin && uiPreviewStepping && trap_Cvar_VariableValue("cl_previewModelSkin"))
		result=trap_R_RegisterPreviewModel(path);
	else
		result=skin ? trap_R_RegisterSkin(path) : trap_R_RegisterModel(path);
	UI_ProfileMenuLoad(skin ? "character-skin" : "character-model",path,started);
	if (result<0) {
		uiPreviewWaiting=qtrue;
		return 0;
	}
	if (uiPreviewStepping) {
		i=uiPreviewResourceNext++ % PREVIEW_RESOURCE_CACHE;
		Q_strncpyz(uiPreviewResources[i].path,path,sizeof(uiPreviewResources[i].path));
		uiPreviewResources[i].handle=result;
		uiPreviewResources[i].skin=skin;
	}
	return result;
}

static qhandle_t UI_PreviewRegisterSkin(const char *filename) {
	return UI_PreviewRegister(UI_PreviewTierPath(filename),qtrue);
}
static qhandle_t UI_PreviewRegisterModel(const char *filename) {
	return UI_PreviewRegister(UI_PreviewTierPath(filename),qfalse);
}

static qboolean UI_RegisterClientSkin( playerInfo_t *pi, const char *modelName, const char *skinName, const ascUniform_t *uniform ) {
	char		filename[MAX_QPATH];
	char headPrefix[8],upperPrefix[8],lowerPrefix[8];
	if(uniform) {
		char path[ASC_UNIFORM_PATH];
		if(Asc_UniformTierFile(uniform,uiPreviewRequestedTier,"default.skin",path)) {
			qhandle_t handle=UI_PreviewRegister(path,qtrue);
			if(handle) {
				pi->legsSkin=pi->torsoSkin=pi->headSkin=handle;
				return qtrue;
			}
			if(uiPreviewWaiting)return qfalse;
		}
	}
	if(!Q_stricmpn(skinName,"uniform_",8))skinName="default";
	strcpy(headPrefix,"head_");
	strcpy(lowerPrefix,"lower_");
	strcpy(upperPrefix,"upper_");
	Com_sprintf(filename,sizeof(filename),"players/%s/tier1/%s.skin",modelName,skinName);
	if(UI_PreviewFileExists(filename)){
		strcpy(headPrefix,"");
		strcpy(lowerPrefix,"");
		strcpy(upperPrefix,"");
	}
	Com_sprintf( filename, sizeof( filename ), "players/%s/tier1/%s%s.skin", modelName, lowerPrefix,skinName );
	pi->legsSkin = UI_PreviewRegisterSkin( filename );
	if (uiPreviewWaiting) return qfalse;

	Com_sprintf( filename, sizeof( filename ), "players/%s/tier1/%s%s.skin", modelName, upperPrefix,skinName );
	pi->torsoSkin = UI_PreviewRegisterSkin( filename );
	if (uiPreviewWaiting) return qfalse;

	Com_sprintf( filename, sizeof( filename ), "players/%s/tier1/%s%s.skin", modelName, headPrefix,skinName );
	pi->headSkin = UI_PreviewRegisterSkin( filename );


	if ( !pi->legsSkin || !pi->torsoSkin || !pi->headSkin ) {
		return qfalse;
	}

	return qtrue;
}


/*
======================
UI_ParseAnimationFile
======================
*/
static qboolean UI_ParseAnimationFile( const char *filename, animation_t *animations, playerInfo_t *pi ) {
	char		*text_p, *prev;
	int			len;
	int			i;
	char		*token;
	float		fps;
	int			skip;
	char		text[20000];
	fileHandle_t	f;

	memset( animations, 0, sizeof( animation_t ) * MAX_ANIMATIONS );

	// load the file
	len = trap_FS_FOpenFile( filename, &f, FS_READ );
	if ( len <= 0 ) {
		return qfalse;
	}
	if ( len >= ( sizeof( text ) - 1 ) ) {
		Com_Printf( "File %s too long\n", filename );
		trap_FS_FCloseFile( f );
		return qfalse;
	}
	trap_FS_Read( text, len, f );
	text[len] = 0;
	trap_FS_FCloseFile( f );

	// parse the text
	text_p = text;
	skip = 0;	// quite the compiler warning

	pi->fixedlegs = qfalse;
	pi->fixedtorso = qfalse;
	pi->overrideHead = qfalse;

	// read optional parameters
	while ( 1 ) {
		prev = text_p;	// so we can unget
		token = COM_Parse( &text_p );
		if ( !*token ) {
			break;
		}
		if ( !Q_stricmp( token, "footsteps" ) ) {
			token = COM_Parse( &text_p );
			if ( !token ) {
				break;
			}
			continue;
		} else if ( !Q_stricmp( token, "headoffset" ) ) {
			for ( i = 0 ; i < 3 ; i++ ) {
				token = COM_Parse( &text_p );
				if ( !token ) {
					break;
				}
			}
			continue;
		} else if ( !Q_stricmp( token, "sex" ) ) {
			token = COM_Parse( &text_p );
			if ( !token ) {
				break;
			}
			continue;
		} else if ( !Q_stricmp( token, "fixedlegs" ) ) {
			pi->fixedlegs = qtrue;
			continue;
		} else if ( !Q_stricmp( token, "fixedtorso" ) ) {
			pi->fixedtorso = qtrue;
			continue;
		} else if ( !Q_stricmp( token, "overrideHead" ) ) {
			pi->overrideHead = qtrue;
			continue;
		}

		// if it is a number, start parsing animations
		if ( token[0] >= '0' && token[0] <= '9' ) {
			text_p = prev;	// unget the token
			break;
		}

		Com_Printf( "unknown token '%s' is %s\n", token, filename );
	}

	// read information for each frame
	for ( i = 0 ; i < MAX_ANIMATIONS ; i++ ) {

		token = COM_Parse( &text_p );
		if ( !*token ) {
			break;
		}
		animations[i].firstFrame = atoi( token );
/*
		// leg only frames are adjusted to not count the upper body only frames
		if ( i == ANIM_WALKCR ) {
			skip = animations[ANIM_WALKCR].firstFrame - animations[ANIM_GESTURE].firstFrame;
		}
		if ( i >= ANIM_WALKCR ) {
			animations[i].firstFrame -= skip;
		}
*/
		token = COM_Parse( &text_p );
		if ( !*token ) {
			break;
		}
		animations[i].numFrames = atoi( token );

		token = COM_Parse( &text_p );
		if ( !*token ) {
			break;
		}
		animations[i].loopFrames = atoi( token );

		token = COM_Parse( &text_p );
		if ( !token ) {
			break;
		}
		fps = atof( token );
		if ( fps == 0 ) {
			fps = 1;
		}
		animations[i].frameLerp = 1000 / fps;
		animations[i].initialLerp = 1000 / fps;

		// ADDING FOR ZEQ2

		// Read the continuous flag for ki attack animations
		if ( i >= ANIM_KI_ATTACK1_FIRE &&
			 i <= ANIM_KI_ATTACK6_ALT_FIRE &&
			 (i - ANIM_KI_ATTACK1_FIRE) % 2 == 0 ) {
			token = COM_Parse( &text_p );
			if ( !*token ) {
				break;
			}
			animations[i].continuous = atoi( token );
		}

		// END ADDING
	}

	if ( i < ANIM_BATTLE_READY_HOVER ) {
		Com_Printf( "Error parsing animation file: %s", filename );
		return qfalse;
	}

	if ( i <= ANIM_BATTLE_READY_HOVER ) {
		memcpy( &animations[ANIM_BATTLE_READY_HOVER], &animations[ANIM_FLY_IDLE], sizeof( animation_t ) );
	}
	if ( i <= ANIM_BATTLE_READY_IDLE ) {
		memcpy( &animations[ANIM_BATTLE_READY_IDLE], &animations[ANIM_IDLE_LOCKED], sizeof( animation_t ) );
	}
	if ( i <= ANIM_FATIGUE_LOW ) {
		memcpy( &animations[ANIM_FATIGUE_LOW], &animations[ANIM_IDLE_LOCKED], sizeof( animation_t ) );
	}
	if ( i <= ANIM_FATIGUE_MEDIUM ) {
		memcpy( &animations[ANIM_FATIGUE_MEDIUM], &animations[ANIM_IDLE_LOCKED], sizeof( animation_t ) );
	}
	if ( i <= ANIM_FATIGUE_HIGH ) {
		memcpy( &animations[ANIM_FATIGUE_HIGH], &animations[ANIM_IDLE_LOCKED], sizeof( animation_t ) );
	}
	if ( i <= ANIM_FATIGUE_HIGH_ALT ) {
		memcpy( &animations[ANIM_FATIGUE_HIGH_ALT], &animations[ANIM_IDLE_LOCKED], sizeof( animation_t ) );
	}
	if ( i <= ANIM_FATIGUE_AIR ) {
		memcpy( &animations[ANIM_FATIGUE_AIR], &animations[ANIM_FLY_IDLE], sizeof( animation_t ) );
	}

	return qtrue;
}


/*
==========================
UI_RegisterClientModelname
==========================
*/
static qboolean UI_PreviewParseAnimations( const char *filename, animation_t *animations, playerInfo_t *pi ) {
	int started;
	qboolean result;
	started = trap_Milliseconds();
	result = UI_ParseAnimationFile(filename, animations, pi);
	UI_ProfileMenuLoad("character-animation", filename, started);
	return result;
}

qboolean UI_RegisterClientModelname( playerInfo_t *pi, const char *modelSkinName ) {
	char		modelName[MAX_QPATH];
	char		skinName[MAX_QPATH];
	char		filename[ASC_UNIFORM_PATH];
	char path[ASC_UNIFORM_PATH];
	ascUniform_t uniform;
	qboolean baseIQM, segmented;
	const char *character;
	char		*slash;

	pi->torsoModel = 0;
	pi->headModel = 0;
    pi->staticHeadMD3=qfalse;
	pi->fullBodyIQM = qfalse;

	if ( !modelSkinName[0] ) {
		return qfalse;
	}

	Q_strncpyz( modelName, modelSkinName, sizeof( modelName ) );

	slash = strchr( modelName, '/' );
	if ( !slash ) {
		// modelName did not include a skin name
		Q_strncpyz( skinName, "default", sizeof( skinName ) );
	} else {
		Q_strncpyz( skinName, slash + 1, sizeof( skinName ) );
		// truncate modelName
		*slash = 0;
	}

	Asc_ResolveUniform(&uniform,modelName,skinName);
	character=uniform.character;
 Q_strncpyz(pi->previewAuraModel,character,sizeof(pi->previewAuraModel));
 pi->previewAuraTier=uiPreviewRequestedTier;
	Com_sprintf(filename,sizeof(filename),"players/%s/iqm_fullbody.cfg",character);
	baseIQM=Asc_UniformExists(filename);
	segmented=Asc_UniformSegmented(&uniform,uiPreviewRequestedTier);
	if(Asc_UniformTierFile(&uniform,uiPreviewRequestedTier,"body.iqm",path)) {
		pi->legsModel=UI_PreviewRegister(path,qfalse);
		if(uiPreviewWaiting)return qfalse;
	}
	pi->fullBodyIQM=pi->legsModel || (baseIQM && !segmented);
	if(uiPreviewStepping && !UI_RegisterClientSkin(pi,character,skinName,&uniform)) {
		if(uiPreviewWaiting || !UI_RegisterClientSkin(pi,character,"default",NULL))
			return qfalse;
	}
	if(pi->fullBodyIQM) {
		if(!pi->legsModel) {
			Com_sprintf(filename,sizeof(filename),"players/%s/tier1/body.iqm",character);
			pi->legsModel=UI_PreviewRegisterModel(filename);
		}
		if(!pi->legsModel) return qfalse;
		pi->headModel=pi->torsoModel=pi->legsModel;
	}
	else {
	// load cmodels before models so filecache works
	
	if(!segmented) {
		Com_sprintf(filename,sizeof(filename),"players/%s/tier1/body.zMesh",character);
		pi->legsModel=UI_PreviewRegisterModel(filename);
		if(uiPreviewWaiting)return qfalse;
	}
	if ( !pi->legsModel ) {
		//Com_Printf( "Failed to load model file %s, trying players/%s/tier1/body.zMesh\n", filename, modelName );
	

				/*
		* ZEQ2 Ascendant:
		* Preferir modelos IQM para la vista previa del menú,
		* conservando compatibilidad con personajes MD3.
		*/

		qhandle_t *handles[3];
		const char *parts[3]={"lower","upper","head"};
		int i;
		handles[0]=&pi->legsModel;
		handles[1]=&pi->torsoModel;
		handles[2]=&pi->headModel;
		for(i=0;i<3;i++) {
            const char *partPath=path;
			if(Asc_UniformPart(&uniform,uiPreviewRequestedTier,parts[i],path)) {
				*handles[i]=UI_PreviewRegister(path,qfalse);
				if(uiPreviewWaiting)return qfalse;
			}
			if(!*handles[i]) {
                partPath=filename;
				Com_sprintf(filename,sizeof(filename),"players/%s/tier1/%s.iqm",character,parts[i]);
				*handles[i]=UI_PreviewRegisterModel(filename);
				if(uiPreviewWaiting)return qfalse;
			}
			if(!*handles[i]) {
				Com_sprintf(filename,sizeof(filename),"players/%s/tier1/%s.md3",character,parts[i]);
				*handles[i]=UI_PreviewRegisterModel(filename);
				if(!*handles[i])return qfalse;
			}
            if(i==2 && strstr(partPath,".md3")) {
                /* A rigid MD3 head still follows the animated torso tag. */
                fileHandle_t f=0;
                md3Header_t header;
                if(trap_FS_FOpenFile(partPath,&f,FS_READ)>=(int)sizeof(header) && f) {
                    trap_FS_Read(&header,sizeof(header),f);
                    pi->staticHeadMD3=LittleLong(header.numFrames)==1;
                }
                if(f)trap_FS_FCloseFile(f);
            }
		}
	}
	}

	// if any skins failed to load, fall back to default
	if ( !uiPreviewStepping && !UI_RegisterClientSkin(pi,character,skinName,&uniform) ) {
		if ( !UI_RegisterClientSkin(pi,character,"default",NULL) ) {
			//Com_Printf( "Failed to load skin file: %s : %s\n", modelName, skinName );
			return qfalse;
		}
	}

	// load the animations
	if(Asc_UniformRootFile(&uniform,"animation.cfg",filename) &&
	   UI_PreviewParseAnimations(filename,pi->animations,pi))return qtrue;
	Com_sprintf(filename,sizeof(filename),"players/%s/animation.cfg",character);
	if ( !UI_PreviewParseAnimations( filename, pi->animations, pi ) ) {
		//Com_Printf( "Failed to load animation file %s\n", filename );
		return qfalse;
	}

	return qtrue;
}


/*
===============
UI_PlayerInfo_SetModel
===============
*/
void UI_PlayerInfo_SetModel( playerInfo_t *pi, const char *model ) {
	memset( pi, 0, sizeof(*pi) );
	if (!UI_RegisterClientModelname(pi,model) && uiPreviewStepping) {
		pi->legsModel=0;
		return;
	}
	pi->weapon = WP_MACHINEGUN;
	pi->currentWeapon = pi->weapon;
	pi->lastWeapon = pi->weapon;
	pi->pendingWeapon = -1;
	pi->weaponTimer = 0;
	pi->chat = qfalse;
	pi->newModel = qtrue;
	UI_PlayerInfo_SetWeapon( pi, pi->weapon );
}
static qboolean UI_PreviewWarmAura(const char *spikes) {
	char fallback[MAX_QPATH];
	qboolean ready=qtrue;
	int i;
	if(!uiPreviewStepping || !trap_Cvar_VariableValue("cl_previewWarmIO")) return qtrue;
	for(i=0;i<3;i++) {
		if(!trap_PreviewWarmReady(va("effects/aura/ascendantKiGroup_v16_%d.png",i),"",0)) ready=qfalse;
	}
	if(*spikes && !Q_stricmpn(spikes,"effects/",8)) {
		COM_StripExtension(spikes,fallback,sizeof(fallback));
		Q_strcat(fallback,sizeof(fallback),".jpg");
		if(!trap_PreviewWarmReady(spikes,fallback,0)) ready=qfalse;
	}
	return ready;
}

void UI_PlayerInfo_SetModelTier(playerInfo_t *pi,const char *model,int tier) {
	char name[MAX_QPATH], path[MAX_QPATH*2], spikes[MAX_QPATH] = "", *slash;
	qboolean enabled = qfalse;
	ascUniform_t uniform;

	uiPreviewRequestedTier = (int)Com_Clamp(1, 8, tier);
	UI_PlayerInfo_SetModel(pi, model);
	if (uiPreviewWaiting) {
		uiPreviewRequestedTier=1;
		return;
	}
	Q_strncpyz(name, model, sizeof(name));
	slash = strchr(name, '/');
	if (slash) *slash++ = 0;
	Asc_ResolveUniform(&uniform,name,slash?slash:"default");
	VectorSet(pi->previewAuraColor, 1, 1, 1);
	UI_ReadPreviewAura("players/tierDefault.cfg", &enabled, pi, spikes);
	Com_sprintf(path, sizeof(path), "players/%s/tier%d/tier.cfg", uniform.character, uiPreviewRequestedTier);
	UI_ReadPreviewAura(path, &enabled, pi, spikes);
	if(Asc_UniformTierFile(&uniform,uiPreviewRequestedTier,"tier.cfg",path))
		UI_ReadPreviewAura(path,&enabled,pi,spikes);
	if (enabled) {
		int i;
		if(!UI_PreviewWarmAura(spikes)) {
			uiPreviewWaiting=qtrue;
			uiPreviewRequestedTier=1;
			return;
		}
		pi->previewAuraShader = trap_R_RegisterShaderNoMip("ascendant/auraNormalBandsV12");
		if (spikes[0]) pi->previewAuraSpikes = trap_R_RegisterShaderNoMip(spikes);
		pi->previewKaioken = uiPreviewRequestedTier == 2 && !Q_stricmp(uniform.character, "goku");
		for (i = 0; i < 3; i++)
			pi->previewAuraGroups[i] = trap_R_RegisterShaderNoMip(va("ascendant/auraGroupedCurrentV16_%d", i));
	}
	uiPreviewRequestedTier = 1;
}

qboolean UI_PlayerInfo_StepModelTier(playerInfo_t *pi,const char *model,int tier) {
	static char warming[MAX_QPATH], warmBase[MAX_QPATH*2], warmUniform[MAX_QPATH*2];
	static int warmTier, nextRegistration;
	int started;
	if(warmTier!=tier || Q_stricmp(warming,model)) {
		ascUniform_t uniform;
		Asc_ResolveUniformIdentity(&uniform,model);
		Q_strncpyz(warming,model,sizeof(warming));
		Com_sprintf(warmBase,sizeof(warmBase),"players/%s",uniform.character);
		Q_strncpyz(warmUniform,uniform.folder,sizeof(warmUniform));
		warmTier=tier;
		uiPreviewFileCount=0;
	}
	if (trap_Cvar_VariableValue("cl_previewWarmIO") &&
	    !trap_PreviewWarmReady(warmBase,warmUniform,tier)) return qfalse;
	if (trap_Milliseconds()<nextRegistration) return qfalse;
	started=trap_Milliseconds();
	uiPreviewStepping=qtrue;
	uiPreviewSpent=uiPreviewWaiting=qfalse;
	UI_PlayerInfo_SetModelTier(pi,model,tier);
	uiPreviewStepping=qfalse;
	if (uiPreviewSpent || uiPreviewWaiting) {
		int finished=trap_Milliseconds();
		nextRegistration=finished+(finished-started >= 8 ? 16 : 4);
	}
	return !uiPreviewWaiting;
}

static void UI_DrawLoadingStrip(qhandle_t shader, float x, float y, float w, float h, float top, float bottom) {
	if (bottom <= top) return;
	y += h*top;
	h *= bottom-top;
	UI_AdjustFrom640(&x,&y,&w,&h);
	trap_R_DrawStretchPic(x,y,w,h,0,top,1,bottom,shader);
}

void UI_DrawPreviewPlaceholder(float x,float y,float w,float h) {
	float height=h*.64f, width=height*.50f*uis.scaleY/uis.scaleX;
	float left=x+(w-width)*.5f, top=y+h*.12f;
	float beam=(uis.realtime%1500)/1500.0f;
	float tear=.22f+.50f*((uis.realtime/1730)%5)/4.0f;
	int phase=uis.realtime%1730;
	static const vec4_t scan={.44f,.82f,1,.76f};
	static qhandle_t silhouette, sweep;
	if (!silhouette) silhouette=trap_R_RegisterShaderNoMip("interface/ascendant/fighter-loading");
	if (!sweep) sweep=trap_R_RegisterShaderNoMip("ascendant/fighterLoadingSweep");
	if (silhouette) {
		/* Occasionally shift two narrow bands while the body stays centered. */
		if (phase<150) {
			UI_DrawLoadingStrip(silhouette,left,top,width,height,0,tear);
			UI_DrawLoadingStrip(silhouette,left+2,top,width,height,tear,tear+.012f);
			UI_DrawLoadingStrip(silhouette,left-1.4f,top,width,height,tear+.012f,tear+.022f);
			UI_DrawLoadingStrip(silhouette,left,top,width,height,tear+.022f,1);
		} else UI_DrawHandlePic(left,top,width,height,silhouette);
		if (sweep) {
			trap_R_SetColor(scan);
			UI_DrawLoadingStrip(sweep,left,top,width,height,Com_Clamp(0,1,beam-.016f),beam);
			trap_R_SetColor(NULL);
		}
	}
	UI_DrawProportionalString((int)(x+w*.5f),(int)(y+h*.785f),
		UI_SettingsText("LOADING"),UI_CENTER|UI_SMALLFONT|UI_DROPSHADOW,color_white);
}

/*
===============
UI_PlayerInfo_SetInfo
===============
*/
void UI_PlayerInfo_SetInfo( playerInfo_t *pi, int legsAnim, int torsoAnim, vec3_t viewAngles, vec3_t moveAngles, weapon_t weaponNumber, qboolean chat ) {
	int			currentAnim;
	weapon_t	weaponNum;

	pi->chat = chat;

	// view angles
	VectorCopy( viewAngles, pi->viewAngles );

	// move angles
	VectorCopy( moveAngles, pi->moveAngles );

	if ( pi->newModel ) {
		pi->newModel = qfalse;

		jumpHeight = 0;
		pi->pendingLegsAnim = 0;
		UI_ForceLegsAnim( pi, legsAnim );
		pi->legs.yawAngle = viewAngles[YAW];
		pi->legs.yawing = qfalse;

		pi->pendingTorsoAnim = 0;
		UI_ForceTorsoAnim( pi, torsoAnim );
		pi->torso.yawAngle = viewAngles[YAW];
		pi->torso.yawing = qfalse;
/*
		pi->pendingHeadAnim = 0;
		UI_ForceHeadAnim( pi, headAnim );
		pi->head.yawAngle = viewAngles[YAW];
		pi->head.yawing = qfalse;
*/
		if ( weaponNumber != -1 ) {
			pi->weapon = weaponNumber;
			pi->currentWeapon = weaponNumber;
			pi->lastWeapon = weaponNumber;
			pi->pendingWeapon = -1;
			pi->weaponTimer = 0;
			UI_PlayerInfo_SetWeapon( pi, pi->weapon );
		}

		return;
	}

	// weapon
	if ( weaponNumber == -1 ) {
		pi->pendingWeapon = -1;
		pi->weaponTimer = 0;
	}
	else if ( weaponNumber != WP_NONE ) {
		pi->pendingWeapon = weaponNumber;
		pi->weaponTimer = dp_realtime + UI_TIMER_WEAPON_DELAY;
	}
	weaponNum = pi->lastWeapon;
	pi->weapon = weaponNum;

	if ( torsoAnim == ANIM_DEATH_GROUND || legsAnim == ANIM_DEATH_GROUND ) {
		torsoAnim = legsAnim = ANIM_DEATH_GROUND;
		pi->weapon = pi->currentWeapon = WP_NONE;
		UI_PlayerInfo_SetWeapon( pi, pi->weapon );

		jumpHeight = 0;
		pi->pendingLegsAnim = 0;
		UI_ForceLegsAnim( pi, legsAnim );

		pi->pendingTorsoAnim = 0;
		UI_ForceTorsoAnim( pi, torsoAnim );

		return;
	}

	// leg animation
	currentAnim = pi->legsAnim & ~ANIM_TOGGLEBIT;
	if ( legsAnim != ANIM_JUMP_UP && ( currentAnim == ANIM_JUMP_UP || currentAnim == ANIM_LAND_UP ) ) {
		pi->pendingLegsAnim = legsAnim;
	}
	else if ( legsAnim != currentAnim ) {
		jumpHeight = 0;
		pi->pendingLegsAnim = 0;
		UI_ForceLegsAnim( pi, legsAnim );
	}

	// torso animation
	if ( torsoAnim == ANIM_IDLE || torsoAnim == ANIM_IDLE_LOCKED ) {
		if ( weaponNum == WP_NONE || weaponNum == WP_GAUNTLET ) {
			torsoAnim = ANIM_IDLE;
		}
		else {
			torsoAnim = ANIM_IDLE;
		}
	}
/*
	if ( torsoAnim == ANIM_ATTACK || torsoAnim == ANIM_ATTACK2 ) {
		if ( weaponNum == WP_NONE || weaponNum == WP_GAUNTLET ) {
			torsoAnim = ANIM_ATTACK2;
		}
		else {
			torsoAnim = ANIM_ATTACK;
		}
		pi->muzzleFlashTime = dp_realtime + UI_TIMER_MUZZLE_FLASH;
		//FIXME play firing sound here
	}
*/
	currentAnim = pi->torsoAnim & ~ANIM_TOGGLEBIT;
/*
	if ( weaponNum != pi->currentWeapon || currentAnim == ANIM_RAISE || currentAnim == ANIM_DROP ) {
		pi->pendingTorsoAnim = torsoAnim;
	}
	else if ( ( currentAnim == ANIM_GESTURE || currentAnim == ANIM_ATTACK ) && ( torsoAnim != currentAnim ) ) {
		pi->pendingTorsoAnim = torsoAnim;
	}
	else */if ( torsoAnim != currentAnim ) {
		pi->pendingTorsoAnim = 0;
		UI_ForceTorsoAnim( pi, torsoAnim );
	}

}
