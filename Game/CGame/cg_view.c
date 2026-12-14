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
// cg_view.c -- setup all the parameters (position, angle, etc)
// for a 3D rendering
#include "cg_local.h"
#include "../Game/bg_shuttle.h"

#define MASK_CAMERACLIP (MASK_SOLID|CONTENTS_PLAYERCLIP)
#define CAMERA_SIZE	4

#include "cg_camera_clip.inc"
#include "cg_ko_carry_camera.inc"
#include "cg_zcounter_camera.inc"
#include "cg_action_lock_camera.inc"

/*
=============================================================================

  MODEL TESTING

The viewthing and gun positioning tools from Q2 have been integrated and
enhanced into a single model testing facility.

Model viewing can begin with either "testmodel <modelname>" or "testgun <modelname>".

The names must be the full pathname after the basedir, like 
"models/weapons/v_launch/tris.md3" or "players/male/tris.md3"

Testmodel will create a fake entity 100 units in front of the current view
position, directly facing the viewer.  It will remain immobile, so you can
move around it to view it from different angles.

Testgun will cause the model to follow the player around and supress the real
view weapon model.  The default frame 0 of most guns is completely off screen,
so you will probably have to cycle a couple frames to see it.

"nextframe", "prevframe", "nextskin", and "prevskin" commands will change the
frame or skin of the testmodel.  These are bound to F5, F6, F7, and F8 in
q3default.cfg.

If a gun is being tested, the "gun_x", "gun_y", and "gun_z" variables will let
you adjust the positioning.

Note that none of the model testing features update while the game is paused, so
it may be convenient to test with deathmatch set to 1 so that bringing down the
console doesn't pause the game.

=============================================================================
*/

/*
=================
CG_TestModel_f

Creates an entity in front of the current position, which
can then be moved around
=================
*/
void CG_TestModel_f (void) {
	vec3_t		angles;

	memset( &cg.testModelEntity, 0, sizeof(cg.testModelEntity) );
	if ( trap_Argc() < 2 ) {
		return;
	}

	Q_strncpyz (cg.testModelName, CG_Argv( 1 ), MAX_QPATH );
	cg.testModelEntity.hModel = trap_R_RegisterModel( cg.testModelName );

	if ( trap_Argc() == 3 ) {
		cg.testModelEntity.backlerp = atof( CG_Argv( 2 ) );
		cg.testModelEntity.frame = 1;
		cg.testModelEntity.oldframe = 0;
	}
	if (! cg.testModelEntity.hModel ) {
		CG_Printf( CG_LocalizedText("Can't register model\n") );
		return;
	}

	VectorMA( cg.refdef.vieworg, 100, cg.refdef.viewaxis[0], cg.testModelEntity.origin );

	angles[PITCH] = 0;
	angles[YAW] = 180 + cg.refdefViewAngles[1];
	angles[ROLL] = 0;

	AnglesToAxis( angles, cg.testModelEntity.axis );
	cg.testGun = qfalse;
}

/*
=================
CG_TestGun_f

Replaces the current view weapon with the given model
=================
*/
void CG_TestGun_f (void) {
	CG_TestModel_f();
	cg.testGun = qtrue;
	cg.testModelEntity.renderfx = RF_MINLIGHT | RF_DEPTHHACK | RF_FIRST_PERSON;
}


void CG_TestModelNextFrame_f (void) {
	cg.testModelEntity.frame++;
	CG_Printf( CG_LocalizedText("frame %i\n"), cg.testModelEntity.frame );
}

void CG_TestModelPrevFrame_f (void) {
	cg.testModelEntity.frame--;
	if ( cg.testModelEntity.frame < 0 ) {
		cg.testModelEntity.frame = 0;
	}
	CG_Printf( CG_LocalizedText("frame %i\n"), cg.testModelEntity.frame );
}

void CG_TestModelNextSkin_f (void) {
	cg.testModelEntity.skinNum++;
	CG_Printf( CG_LocalizedText("skin %i\n"), cg.testModelEntity.skinNum );
}

void CG_TestModelPrevSkin_f (void) {
	cg.testModelEntity.skinNum--;
	if ( cg.testModelEntity.skinNum < 0 ) {
		cg.testModelEntity.skinNum = 0;
	}
	CG_Printf( CG_LocalizedText("skin %i\n"), cg.testModelEntity.skinNum );
}

static void CG_AddTestModel (void) {
	int		i;

	// re-register the model, because the level may have changed
	cg.testModelEntity.hModel = trap_R_RegisterModel( cg.testModelName );
	if (! cg.testModelEntity.hModel ) {
		CG_Printf ("Can't register model\n");
		return;
	}

	// if testing a gun, set the origin reletive to the view origin
	if ( cg.testGun ) {
		VectorCopy( cg.refdef.vieworg, cg.testModelEntity.origin );
		VectorCopy( cg.refdef.viewaxis[0], cg.testModelEntity.axis[0] );
		VectorCopy( cg.refdef.viewaxis[1], cg.testModelEntity.axis[1] );
		VectorCopy( cg.refdef.viewaxis[2], cg.testModelEntity.axis[2] );

		// allow the position to be adjusted
		for (i=0 ; i<3 ; i++) {
			cg.testModelEntity.origin[i] += cg.refdef.viewaxis[0][i] * cg_gun_x.value;
			cg.testModelEntity.origin[i] += cg.refdef.viewaxis[1][i] * cg_gun_y.value;
			cg.testModelEntity.origin[i] += cg.refdef.viewaxis[2][i] * cg_gun_z.value;
		}
	}

	trap_R_AddRefEntityToScene( &cg.testModelEntity );
}



//============================================================================


/*
=================
CG_CalcVrect

Sets the coordinates of the rendered window
=================
*/
static void CG_CalcVrect (void) {
	int		size;

	// the intermission should allways be full screen
	if ( cg.snap->ps.pm_type == PM_INTERMISSION ) {
		size = 100;
	} else {
		// bound normal viewsize
		if (cg_viewsize.integer < 30) {
			trap_Cvar_Set ("cg_viewsize","30");
			size = 30;
		} else if (cg_viewsize.integer > 100) {
			trap_Cvar_Set ("cg_viewsize","100");
			size = 100;
		} else {
			size = cg_viewsize.integer;
		}

	}
	cg.refdef.width = cgs.glconfig.vidWidth*size/100;
	cg.refdef.width &= ~1;

	cg.refdef.height = cgs.glconfig.vidHeight*size/100;
	cg.refdef.height &= ~1;

	cg.refdef.x = (cgs.glconfig.vidWidth - cg.refdef.width)/2;
	cg.refdef.y = (cgs.glconfig.vidHeight - cg.refdef.height)/2;
}



//==============================================================================


/*
=================================

CG_WorldCoordToScreenCoordFloat

=================================
Gives screen projection of point in worldspace.
Returns false if out of view.
*/
qboolean CG_WorldCoordToScreenCoordFloat(vec3_t worldCoord, float *x, float *y) {
	float xcenter, ycenter;
	vec3_t local, transformed;
	vec3_t vforward;
	vec3_t vright;
	vec3_t vup;
	float xzi;
	float yzi;

	xcenter = 640.0f / 2.0f;//gives screen coords in virtual 640x480, to be adjusted when drawn
	ycenter = 480.0f / 2.0f;//gives screen coords in virtual 640x480, to be adjusted when drawn

	AngleVectors( cg.refdefViewAngles, vforward, vright, vup );

	VectorSubtract( worldCoord, cg.refdef.vieworg, local );

	transformed[0] = DotProduct( local,vright );
	transformed[1] = DotProduct( local,vup );
	transformed[2] = DotProduct( local,vforward );

	// Make sure Z is not negative.
	if(transformed[2] < 0.01f) {
		return qfalse;
	}

	xzi = xcenter / transformed[2] * (  96.0f / cg.refdef.fov_x );
	yzi = ycenter / transformed[2] * ( 102.0f / cg.refdef.fov_y );

	*x = xcenter + xzi * transformed[0];
	*y = ycenter - yzi * transformed[1];

	return qtrue;
}


qboolean CG_WorldCoordToScreenCoordVec( vec3_t world, vec2_t screen ) {
	return CG_WorldCoordToScreenCoordFloat( world, &screen[0], &screen[1] );
}


//==============================================================================

//==============================================================================
//==============================================================================

#define CAMERA_DAMP_INTERVAL	50

static vec3_t	cameramins = { -CAMERA_SIZE, -CAMERA_SIZE, -CAMERA_SIZE };
static vec3_t	cameramaxs = { CAMERA_SIZE, CAMERA_SIZE, CAMERA_SIZE };
vec3_t	camerafwd, cameraup;

vec3_t	cameraFocusAngles,			cameraFocusLoc;
vec3_t	cameraIdealTarget,			cameraIdealLoc;
vec3_t	cameraCurTarget={0,0,0},	cameraCurLoc={0,0,0};
vec3_t	cameraOldLoc={0,0,0},		cameraNewLoc={0,0,0};
int		cameraLastFrame=0;
static qboolean cameraWasSoaring = qfalse;
static qboolean soarBlendWasActive = qfalse;
static qboolean soarBlendWasFlying, soarBlendReturning;
static qboolean soarBlendActive = qfalse;
static qboolean soarBlendSampleValid = qfalse;
static int soarBlendStartTime = 0;
static vec3_t soarBlendStartOffset = { 0, 0, 0 };
static vec3_t soarBlendStartAngles = { 0, 0, 0 };
static float soarBlendStartFovX = 90.0f;
static float soarBlendStartFovY = 73.7f;
static vec3_t soarBlendLastOffset = { 0, 0, 0 };
static vec3_t soarBlendLastAngles = { 0, 0, 0 };
static float soarBlendLastFovX = 90.0f;
static float soarBlendLastFovY = 73.7f;
#define ASC_SOAR_CAMERA_BLEND_MS 360

float	cameraLastYaw=0;
float	cameraStiffFactor=0.0f;

float qvm_powf ( float x, int y )
{
	float r = x;
	for ( y--; y>0; y-- )
		r = r * r;
	return r;
}

/*
===============
Notes on the camera viewpoint in and out...

cg.refdef.vieworg
--at the start of the function holds the player actor's origin (center of player model).
--it is set to the final view location of the camera at the end of the camera code.
cg.refdef.viewangles
--at the start holds the client's view angles
--it is set to the final view angle of the camera at the end of the camera code.

===============
*/

/*
 * Soar is a movement state with its own presentation.  Camera sliders are
 * intended for ground third-person play; applying them while soaring makes
 * the chase camera inherit arbitrary orbit/pitch/range values and can even
 * place it in front of the fighter. Soar has its own archived camera cvars.
 */

static qboolean CG_IsSoarCamera( void )
{
	/* Framing and free-look must switch on the same predicted frame. */
	return cg.snap && (cg.predictedPlayerState.bitFlags & usingSoar);
}

/* Explicit pursuit state, not ordinary unlocked flight. Its framing is
 * fixed and does not read or overwrite the user's Soar camera settings. */
static qboolean CG_IsTransformOpponentCamera(void) {
	int role = cg.predictedPlayerState.stats[stSoarPursuitTarget];
	return cg.predictedPlayerState.stats[stSoarPursuitTime] > 0
		&& role > ASC_TRANSFORM_CAMERA_BASE
		&& role <= ASC_TRANSFORM_CAMERA_BASE + MAX_CLIENTS;
}

static qboolean CG_IsSoarPursuitCamera(void) {
	return cg.predictedPlayerState.stats[stSoarPursuitTime]>0
		&& cg.predictedPlayerState.stats[stSoarPursuitTarget]!=0
		&& cg.predictedPlayerState.stats[stSoarPursuitTarget]!=ASC_SOAR_CAPTURE_CAMERA_SENTINEL
		&& !BG_ZCounterRole( &cg.predictedPlayerState )
		&& !CG_IsTransformOpponentCamera();
}

static int CG_SoarApproachTargetNum(void);

static qboolean CG_IsSoarApproachCamera(void) {
	int targetNum = CG_SoarApproachTargetNum();
	if (BG_ZCounterFreeDefender(&cg.predictedPlayerState)
		|| BG_AirKickActive(&cg.predictedPlayerState)) return qfalse;
	if ( BG_ZCounterRole( &cg.predictedPlayerState ) ) return qtrue;
	return cg.predictedPlayerState.stats[stSoarPursuitTime] > 0
		&& targetNum >= 0 && targetNum < MAX_CLIENTS
		&& cg_entities[targetNum].currentValid;
}

static int CG_SoarApproachTargetNum(void) {
	int role = cg.predictedPlayerState.stats[stSoarPursuitTarget];
	int counterTarget;
	static int lastTarget = -1, lastClient = -1;
	if ( lastClient != cg.predictedPlayerState.clientNum ) {
		lastClient = cg.predictedPlayerState.clientNum;
		lastTarget = -1;
	}
	counterTarget = BG_ZCounterTarget( &cg.predictedPlayerState );
	if ( counterTarget >= 0 ) {
		lastTarget = counterTarget;
		return lastTarget;
	}
	if ( role == ASC_SOAR_CAPTURE_CAMERA_SENTINEL ) {
		if ( cg.snap && cg.snap->ps.lockedTarget > 0 )
			lastTarget = cg.snap->ps.lockedTarget - 1;
		return lastTarget;
	}
	if ( role >= ASC_SOAR_APPROACH_CAMERA_BASE + 1
		&& role <= ASC_SOAR_APPROACH_CAMERA_BASE + MAX_CLIENTS ) {
		lastTarget = role - ASC_SOAR_APPROACH_CAMERA_BASE - 1;
		return lastTarget;
	} else if ( role > 0 && role <= MAX_CLIENTS ) {
		/* Derive the approach locally as a fallback: the presentation must not
		 * depend on a special marker surviving every prediction/snapshot step. */
		lastTarget = role - 1;
		return lastTarget;
	}
	return -1;
}

static qboolean CG_IsSoarCaptureCamera(void) {
	return cg.predictedPlayerState.stats[stSoarPursuitTime]>0
		&& !BG_ZCounterFreeDefender(&cg.predictedPlayerState)
		&& !BG_AirKickActive(&cg.predictedPlayerState)
		&& ( cg.predictedPlayerState.stats[stSoarPursuitTarget]==ASC_SOAR_CAPTURE_CAMERA_SENTINEL
			|| BG_ZCounterRole( &cg.predictedPlayerState ) );
}

/* Free-flight chase must not be pushed inward or sideways by map collision
 * brushes. Cinematic pursuit/capture/approach cameras keep their own framing. */
static qboolean CG_IsFreeSoarChaseCamera(void) {
	return CG_IsSoarCamera() && !CG_IsSoarPursuitCamera()
		&& !CG_IsSoarCaptureCamera() && !CG_IsSoarApproachCamera();
}

qboolean CG_IsSpectating( void ) {
	return cg.snap && ( ( cg.snap->ps.pm_flags & PMF_FOLLOW )
		|| cg.snap->ps.pm_type == PM_SPECTATOR
		|| cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR );
}

/* The user prefers the old, predictable chase while grounded: the newer
 * wall-avoidance director can swing to a low side angle and hide the fighter.
 * Keep Soar and special cinematic directors on their dedicated paths. */
static qboolean CG_IsGroundedLegacyCamera( void ) {
	playerState_t *ps = &cg.predictedPlayerState;
	if ( !cg.snap || CG_IsSoarCamera() || ps->groundEntityNum == ENTITYNUM_NONE )
		return qfalse;
	return qtrue;
}

qboolean CG_PhotoCameraActive( void )
{
	return cg_photoMode.integer && cg.snap
		&& cg.predictedPlayerState.pm_type != PM_INTERMISSION
		&& ( CG_IsSpectating() || cg.predictedPlayerState.timers[tmTransform] <= 1 );
}

#define CG_IsPhotoCamera CG_PhotoCameraActive

static int CG_ActiveCameraStyle( void )
{
	if ( CG_IsTransformOpponentCamera() ) return 2;
	if ( CG_IsSoarCaptureCamera() ) return 2;
	if ( CG_IsSoarCamera() ) return (CG_IsSoarPursuitCamera() ? 2 : cg_soarCameraStyle.integer);
	if ( cg.predictedPlayerState.lockedTarget > 0 ) return cg_lockCameraStyle.integer;
	return cg_freeCameraStyle.integer;
}

static float CG_HeldPowerCameraWeight(void) {
	static float weight;
	static int lastTime;
	float target, step;
	if ( lastTime == cg.time ) return weight;
	lastTime = cg.time;
	target = cg.snap && cg.predictedPlayerState.timers[tmParryPose] < -250 ? 1.0f : 0.0f;
	step = cg.frametime * 0.004f;
	if ( step > 1 ) step = 1;
	if ( step < 0 ) step = 0;
	weight += (target-weight)*step;
	return weight;
}

static qboolean ascLockTransitionLens;
static float ascAirKickLensBlend;
static float CG_LockMouseOrbit(void) {
	char value[32];
	if(CG_IsSpectating() || CG_IsSoarCamera() || CG_IsPhotoCamera()
		|| BG_ZCounterRole( &cg.predictedPlayerState )
		|| cg_ascendantCameraMode.integer!=1 || cg.predictedPlayerState.lockedTarget<=0
		|| cg.predictedPlayerState.timers[tmLockSightLoss]>0
		|| cg.predictedPlayerState.timers[tmTransform]>1) return 0;
	trap_Cvar_VariableStringBuffer("cg_lockOrbitYaw",value,sizeof(value));
	return AngleNormalize180(atof(value));
}

static int CG_ActiveBeamControl( void )
{
	if ( CG_IsSoarCaptureCamera() ) return 0;
	if ( CG_IsSoarCamera() ) return cg_soarBeamControl.integer;
	if ( cg.predictedPlayerState.lockedTarget > 0 ) return cg_lockBeamControl.integer;
	return cg_freeBeamControl.integer;
}

/*
===============
CG_CalcTargetThirdPersonViewLocation

===============
*/
static void CG_CalcIdealThirdPersonViewTarget(void)
{
	float vertOffset = CG_IsSoarCaptureCamera() ? 8.0f
		: CG_IsSoarCamera() ? (CG_IsSoarPursuitCamera() ? -15.0f : cg_soarCameraHeight.value)
		: (cg.predictedPlayerState.lockedTarget > 0 ? cg_lockedHeight.value : cg_thirdPersonHeight.value);
	float horzOffset = CG_IsSoarCaptureCamera() ? 0.0f
		: CG_IsSoarCamera() ? (CG_IsSoarPursuitCamera() ? -55.0f : cg_soarCameraSlide.value)
		: (cg.predictedPlayerState.lockedTarget > 0 ? cg_lockedSlide.value : cg_thirdPersonSlide.value);
	vec3_t cameraRight;

	VectorCopy(cg.refdef.vieworg, cameraFocusLoc);

	// Add in the new viewheight
	cameraFocusLoc[2] += cg.snap->ps.viewheight;
	
	// Add in a vertical offset from the viewpoint, which puts the actual target above the head, regardless of angle.
	VectorCopy( cameraFocusLoc, cameraIdealTarget );

	cameraIdealTarget[2] += vertOffset;
	AngleVectors( cameraFocusAngles, NULL, cameraRight, NULL );
	VectorMA( cameraIdealTarget, horzOffset, cameraRight, cameraIdealTarget );
}

/*
===============
CG_CalcTargetThirdPersonViewLocation

===============
*/
static void CG_CalcIdealThirdPersonViewLocation(void)
{
	float thirdPersonRange = cg.predictedPlayerState.lockedTarget > 0
		? cg_lockedRange.value : cg_thirdPersonRange.value;
	if ( CG_IsSoarCamera() ) {
		/* Updated each frame from the archived console cvar. Keep the camera
		 * behind the model even if an invalid value is entered. */
		thirdPersonRange = (CG_IsSoarPursuitCamera() ? 363.0f : cg_soarCameraRange.value);
		if ( thirdPersonRange < 40.0f ) thirdPersonRange = 40.0f;
		if ( thirdPersonRange > 600.0f ) thirdPersonRange = 600.0f;
	}
	if ( CG_IsSoarCaptureCamera() ) thirdPersonRange=92.0f;

	VectorMA(cameraIdealTarget, -(thirdPersonRange), camerafwd, cameraIdealLoc);
}

static void CG_ResetThirdPersonViewDamp(void)
{
	trace_t trace;

	// Cap the pitch within reasonable limits
	if (cameraFocusAngles[PITCH] > 80.0)
	{
		cameraFocusAngles[PITCH] = 80.0;
	}
	else if (cameraFocusAngles[PITCH] < -80.0)
	{
		cameraFocusAngles[PITCH] = -80.0;
	}

	AngleVectors(cameraFocusAngles, camerafwd, NULL, cameraup);

	// A movement-mode switch invalidates the old chase-camera sample.  Build
	// the target from the current player before deriving the camera location;
	// otherwise the first soar frame can start near the map origin and leave
	// the character tiny or off-screen until the damped camera catches up.
	CG_CalcIdealThirdPersonViewTarget();

	// Set the cameraIdealLoc
	CG_CalcIdealThirdPersonViewLocation();

	// Now, we just set everything to the new positions.
	VectorCopy(cameraIdealLoc, cameraCurLoc);
	VectorCopy(cameraIdealTarget, cameraCurTarget);

	if ( !CG_IsFreeSoarChaseCamera() ) {
		// First trace from the first-person viewpoint out to the new target.
		CG_Trace(&trace, cameraFocusLoc, cameramins, cameramaxs, cameraCurTarget, cg.snap->ps.clientNum, MASK_CAMERACLIP);
		if (trace.fraction <= 1.0)
		{
			VectorCopy(trace.endpos, cameraCurTarget);
		}

		// Keep ordinary and cinematic cameras outside solid geometry.
		CG_Trace(&trace, cameraCurTarget, cameramins, cameramaxs, cameraCurLoc, cg.snap->ps.clientNum, MASK_CAMERACLIP);
		if (trace.fraction <= 1.0)
		{
			VectorCopy(trace.endpos, cameraCurLoc);
		}
	}

	cameraLastFrame = cg.time;
	cameraLastYaw = cameraFocusAngles[YAW];
	cameraStiffFactor = 0.0f;
}

// This is called every frame.
static void CG_UpdateThirdPersonTargetDamp(void)
{
	vec3_t	targetdiff;
	float	dampfactor, dtime, ratio;
	/* Keep the target on the fighter; only the camera position may lag. */
	float targetDamp = CG_IsSoarCamera() ? 1.0f : cg_thirdPersonTargetDamp.value;
	float meleeTargetDamp = CG_IsSoarCamera() ? 0.9f : cg_thirdPersonMeleeTargetDamp.value;

	// Set the cameraIdealTarget
	// Automatically get the ideal target, to avoid jittering.
	CG_CalcIdealThirdPersonViewTarget();

	if (targetDamp>=1.0||meleeTargetDamp>=1.0||cg.thisFrameTeleport||cg.snap->ps.bitFlags & usingZanzoken)
	{	// No damping.
		VectorCopy(cameraIdealTarget, cameraCurTarget);
	}
	else if (targetDamp>=0.0||meleeTargetDamp>=0.0)
	{	
		// Calculate the difference from the current position to the new one.
		VectorSubtract(cameraIdealTarget, cameraCurTarget, targetdiff);

		// Now we calculate how much of the difference we cover in the time allotted.
		// The equation is (Damp)^(time)
		dampfactor = 1.0-targetDamp;
		dtime = (float)(cg.time-cameraLastFrame) * (1.0/(float)CAMERA_DAMP_INTERVAL);	// Our dampfactor is geared towards a time interval equal to "1".

		// Note that since there are a finite number of "practical" delta millisecond values possible, 
		// the ratio should be initialized into a chart ultimately.
		ratio = qvm_powf(dampfactor, dtime);
		
		// This value is how much distance is "left" from the ideal.
		VectorMA(cameraIdealTarget, -ratio, targetdiff, cameraCurTarget);
		/////////////////////////////////////////////////////////////////////////////////////////////////////////
	}

	// Now we trace to see if the new location is cool or not.

	// First thing we do is trace from the first person viewpoint out to the new target location.
	/* The aim target is allowed beyond the world. Clip the camera eye,
	 * not the virtual point that determines where the player looks. */
}

// This can be called every interval, at the user's discretion.
//extern void CG_CalcEntityLerpPositions( centity_t *cent ); //cg_ents.c
static void CG_UpdateThirdPersonCameraDamp(void)
{
	trace_t trace;
	vec3_t	locdiff;
	float dampfactor, dtime, ratio;
	float cameraDamp = CG_IsSoarCamera() ? 0.9f : cg_thirdPersonCameraDamp.value;
	float meleeCameraDamp = CG_IsSoarCamera() ? 0.1f : cg_thirdPersonMeleeCameraDamp.value;

	// Set the cameraIdealLoc
	CG_CalcIdealThirdPersonViewLocation();
	if ( CG_IsFreeSoarChaseCamera() ) {
		/* Keep the full authored chase arm through clip brushes, rocks and map
		 * edges instead of collapsing the view to an obstruction trace. */
		VectorCopy( cameraIdealLoc, cameraCurLoc );
		return;
	}

	// First thing we do is calculate the appropriate damping factor for the camera.
	dampfactor=0.0;
	if (cameraDamp != 0.0 || meleeCameraDamp != 0.0)
	{
		float pitch;
		float dFactor;
		dFactor = cameraDamp;

		// Note that the camera pitch has already been capped off to 89.
		pitch = Q_fabs(cameraFocusAngles[PITCH]);

		// The higher the pitch, the larger the factor, so as you look up, it damps a lot less.
		pitch /= 115.0;	
		dampfactor = (1.0-dFactor)*(pitch*pitch);

		dampfactor += dFactor;

		// Now we also multiply in the stiff factor, so that faster yaw changes are stiffer.
		if (cameraStiffFactor > 0.0f)
		{	// The cameraStiffFactor is how much of the remaining damp below 1 should be shaved off, i.e. approach 1 as stiffening increases.
			dampfactor += (1.0-dampfactor)*cameraStiffFactor;
		}
	}

	if (dampfactor>=1.0||cg.thisFrameTeleport||cg.snap->ps.bitFlags & usingZanzoken)
	{	// No damping.
		VectorCopy(cameraIdealLoc, cameraCurLoc);
	}
	else if (dampfactor>=0.0)
	{	
		// Calculate the difference from the current position to the new one.
		VectorSubtract(cameraIdealLoc, cameraCurLoc, locdiff);

		// Now we calculate how much of the difference we cover in the time allotted.
		// The equation is (Damp)^(time)
		dampfactor = 1.0-dampfactor;	// We must exponent the amount LEFT rather than the amount bled off
		dtime = (float)(cg.time-cameraLastFrame) * (1.0/(float)CAMERA_DAMP_INTERVAL);	// Our dampfactor is geared towards a time interval equal to "1".

		// Note that since there are a finite number of "practical" delta millisecond values possible, 
		// the ratio should be initialized into a chart ultimately.
		ratio = qvm_powf(dampfactor, dtime);
		
		// This value is how much distance is "left" from the ideal.
		VectorMA(cameraIdealLoc, -ratio, locdiff, cameraCurLoc);
		/////////////////////////////////////////////////////////////////////////////////////////////////////////
	}

	/* Bound the Soar delay even at maximum flight speed. */
	if ( CG_IsSoarCamera() ) {
		vec3_t lag;
		float lagLength;
		VectorSubtract( cameraCurLoc, cameraIdealLoc, lag );
		lagLength = VectorLength( lag );
		if ( lagLength > 24.0f ) {
			VectorMA( cameraIdealLoc, 24.0f / lagLength, lag, cameraCurLoc );
		}
	}

	// Now we trace from the new target location to the new view location, to make sure there is nothing in the way.
	CG_Trace(&trace, cameraCurTarget, cameramins, cameramaxs, cameraCurLoc, cg.snap->ps.clientNum, MASK_CAMERACLIP);

	if (trace.fraction < 1.0)
	{
		if (trace.entityNum < ENTITYNUM_WORLD &&
			cg_entities[trace.entityNum].currentState.solid == SOLID_BMODEL &&
			cg_entities[trace.entityNum].currentState.eType == ET_MOVER)
		{ //get a different position for movers
			centity_t *mover = &cg_entities[trace.entityNum];

			//this is absolutely hackiful, since we calc view values before we add packet ents and lerp,
			//if we hit a mover we want to update its lerp pos and force it when we do the trace against
			//it.
			if (mover->currentState.pos.trType != TR_STATIONARY &&
				mover->currentState.pos.trType != TR_LINEAR)
			{
				int curTr = mover->currentState.pos.trType;
				vec3_t curTrB;

				VectorCopy(mover->currentState.pos.trBase, curTrB);

				//calc lerporigin for this client frame
				//CG_CalcEntityLerpPositions(mover);

				//force the calc'd lerp to be the base and say we are stationary so we don't try to extrapolate
				//out further.
				mover->currentState.pos.trType = TR_STATIONARY;
				VectorCopy(mover->lerpOrigin, mover->currentState.pos.trBase);
				
				//retrace
				CG_Trace(&trace, cameraCurTarget, cameramins, cameramaxs, cameraCurLoc, cg.snap->ps.clientNum, MASK_CAMERACLIP);

				//copy old data back in
				mover->currentState.pos.trType = (trType_t) curTr;
				VectorCopy(curTrB, mover->currentState.pos.trBase);
			}
			if (trace.fraction < 1.0f)
			{ //still hit it, so take the proper trace endpos and use that.
				VectorCopy(trace.endpos, cameraCurLoc);
			}
		}
		else
		{
			VectorCopy( trace.endpos, cameraCurLoc );
		}
	}
}

/*
===============
CG_OffsetThirdPersonView2

===============
*/
static void CG_OffsetThirdPersonView2( void ) 
{
	vec3_t diff;
	vec3_t forward;
	float deltayaw;
	float		transformPercent;
	float		orbit,pan,zoom;
	float		cameraAngle, cameraPitch;
	qboolean	soarCamera;
	int 		clientNum;
	float		newAngle,newRange,newHeight;
	entityState_t *ent;
	clientInfo_t *ci;
	tierConfig_cg *tier;

	clientNum = cg.predictedPlayerState.clientNum;
	ci = &cgs.clientinfo[clientNum];
	soarCamera = CG_IsSoarCamera();
	/* The ground free-orbit and SOAR chase share this damped camera. Restart
	 * its interpolation sample when crossing between movement modes. */
	if ( cameraWasSoaring != soarCamera ) {
		cameraWasSoaring = soarCamera;
		cameraLastFrame = 0;
	}
	cameraAngle = CG_IsSoarCaptureCamera() ? 0.0f
		: soarCamera ? (CG_IsSoarPursuitCamera() ? 0.0f : cg_soarCameraAngle.value) : cg_thirdPersonAngle.value;
	cameraPitch = CG_IsSoarCaptureCamera() ? 8.0f
		: soarCamera ? (CG_IsSoarPursuitCamera() ? 21.0f : cg_soarCameraPitch.value) : cg_thirdPersonPitch.value;

	cameraStiffFactor = 0.0;

	// Set camera viewing direction.
	VectorCopy( cg.refdefViewAngles, cameraFocusAngles );

	// Add in the third Person Angle.
	/* Soar always uses the stock chase offset.  In normal third person the
	 * mouse-driven view remains free to orbit around the character. */
	cameraFocusAngles[YAW] += CG_IsSoarCaptureCamera() ? 0.0f
		: soarCamera ? (CG_IsSoarPursuitCamera() ? 0.0f : cg_soarCameraAngle.value)
		: (cg.snap->ps.lockedTarget > 0 ? cg_lockedAngle.value : cameraAngle);
	cameraFocusAngles[PITCH] += CG_IsSoarCaptureCamera() ? 8.0f
		: soarCamera ? (CG_IsSoarPursuitCamera() ? 21.0f : cg_soarCameraPitch.value)
		: (cg.snap->ps.lockedTarget > 0 ? cg_lockedPitch.value : cameraPitch);
	cameraFocusAngles[YAW]+=CG_LockMouseOrbit();
	if ( !soarCamera ) cameraFocusAngles[YAW] += 35*CG_HeldPowerCameraWeight();
	/* Camera settings can be changed while already in game. Keep the restore
	 * snapshot current whenever no temporary cinematic owns the camera. */
	if ( !soarCamera && cg.snap->ps.lockedTarget <= 0 && !ci->transformStart
		&& cg.snap->ps.timers[tmTransform] <= 1 ) {
		ci->cameraBackup[0] = cg_thirdPersonAngle.value;
		ci->cameraBackup[1] = cg_thirdPersonHeight.value;
		ci->cameraBackup[2] = cg_thirdPersonRange.value;
		ci->cameraBackup[3] = cg_thirdPersonSlide.value;
	}

	if(CG_ActiveBeamControl() == 0){
		if(((cg.snap->ps.weaponstate == WEAPON_GUIDING) || (cg.snap->ps.weaponstate == WEAPON_ALTGUIDING) ) && (cg.guide_view)) {
			float oldRoll;
			VectorSubtract( cg.guide_target, cg.snap->ps.origin, forward );
			VectorNormalize( forward );
			oldRoll = cameraFocusAngles[ROLL];
			vectoangles( forward, cameraFocusAngles );
			cg.refdefViewAngles[ROLL] = oldRoll;
			VectorCopy( cg.snap->ps.origin,cg.guide_target);
			cg.guide_view = qfalse;
		}
	}
	// TRANSFORMATIONS
	if(!soarCamera && cg.snap->ps.timers[tmTransform] > 1
		&& !cg.snap->ps.powerLevel[plTierShot]){
		tier = &ci->tierConfig[ci->tierCurrent];
		if(!ci->transformStart){
			tier = &ci->tierConfig[ci->tierCurrent+1];
			ci->transformStart = qtrue;
			ci->transformLength = cg.snap->ps.timers[tmTransform];
		}
		transformPercent = 1.0 - ((float)cg.snap->ps.timers[tmTransform] / (float)ci->transformLength);
		orbit = (float)abs(tier->transformCameraOrbit[1] - tier->transformCameraOrbit[0]);
		pan = (float)abs(tier->transformCameraPan[1] - tier->transformCameraPan[0]);
		zoom = (float)abs(tier->transformCameraZoom[1] - tier->transformCameraZoom[0]);
		newAngle = tier->transformCameraOrbit[0]
			+ (tier->transformCameraOrbit[1] - tier->transformCameraOrbit[0]) * transformPercent;
		newHeight = tier->transformCameraPan[0]
			+ (tier->transformCameraPan[1] - tier->transformCameraPan[0]) * transformPercent;
		newRange = tier->transformCameraZoom[0]
			+ (tier->transformCameraZoom[1] - tier->transformCameraZoom[0]) * transformPercent;
		cg_thirdPersonAngle.value = orbit > 0 ? newAngle : tier->transformCameraDefault[0];
		cg_thirdPersonHeight.value = pan > 0 ? newHeight : tier->transformCameraDefault[1];
		cg_thirdPersonRange.value = zoom > 0 ? newRange : tier->transformCameraDefault[2];
	}
	else if(!soarCamera && ci->transformStart){
		ci->transformStart = qfalse;
		cg_thirdPersonAngle.value = ci->cameraBackup[0];
		cg_thirdPersonHeight.value = ci->cameraBackup[1];
		cg_thirdPersonRange.value = ci->cameraBackup[2];
		cg_thirdPersonSlide.value = ci->cameraBackup[3];
	}

	// The next thing to do is to see if we need to calculate a new camera target location.

	// If we went back in time for some reason, or if we just started, reset the sample.
	if (cameraLastFrame == 0 || cameraLastFrame > cg.time)
	{
		CG_ResetThirdPersonViewDamp();
	}
	else
	{
		// Cap the pitch within reasonable limits

		if (cameraFocusAngles[PITCH] > 80.0)
		{
			cameraFocusAngles[PITCH] = 80.0;
		}
		else if (cameraFocusAngles[PITCH] < -80.0)
		{
			cameraFocusAngles[PITCH] = -80.0;
		}

		AngleVectors(cameraFocusAngles, camerafwd, NULL, cameraup);

		deltayaw = fabs(cameraFocusAngles[YAW] - cameraLastYaw);
		if (deltayaw > 180.0f)
		{ // Normalize this angle so that it is between 0 and 180.
			deltayaw = fabs(deltayaw - 360.0f);
		}
		cameraStiffFactor = deltayaw / (float)(cg.time-cameraLastFrame);
		if (cameraStiffFactor < 1.0)
		{
			cameraStiffFactor = 0.0;
		}
		else if (cameraStiffFactor > 2.5)
		{
			cameraStiffFactor = 0.75;
		}
		else
		{	// 1 to 2 scales from 0.0 to 0.5
			cameraStiffFactor = (cameraStiffFactor-1.0f)*0.5f;
		}
		cameraLastYaw = cameraFocusAngles[YAW];

		// Move the target to the new location.
		CG_UpdateThirdPersonTargetDamp();
		CG_UpdateThirdPersonCameraDamp();
	}

	// We must now take the angle taken from the camera target and location.
	VectorSubtract(cameraCurTarget, cameraCurLoc, diff);
	{
		float dist = VectorNormalize(diff);
		//under normal circumstances, should never be 0.00000 and so on.
		if ( dist < 0.001f )
		{//must be hitting something, need some value to calc angles, so use cam forward
			VectorCopy( camerafwd, diff );
		}
	}

	vectoangles(diff, cg.refdefViewAngles);

	// ...and of course we should copy the new view location to the proper spot too.
	VectorCopy(cameraCurLoc, cg.refdef.vieworg);

	cameraLastFrame=cg.time;
}

/*
===============
CG_OffsetThirdPersonView

===============
*/
#define FOCUS_DISTANCE 512
static void CG_OffsetThirdPersonView( void ) {
	vec3_t		forward, right, up;
	vec3_t		view;
	vec3_t		cameraBackoff;
	vec3_t		focusAngles;
	trace_t		trace;
	static vec3_t	mins = { -4, -4, -4 };
	static vec3_t	maxs = { 4, 4, 4 };
	vec3_t		focusPoint;
	float		focusDist;
	float		forwardScale, sideScale;
	float		verticalAngle, verticalScale;
	// ADDING FOR ZEQ2
	playerState_t	*ps;
	vec3_t		overrideAngles;
	vec3_t		overrideOrg;
	vec3_t		rotationOffsetAngles;
	vec3_t		focusDirCam;
	vec3_t		focusDirOrig;
	vec4_t		quatOrient;
	vec4_t		quatRot;
	vec4_t		quatResult;
	float		transformPercent;
	float		orbit,pan,zoom;
	float		activeCameraAngle, activeCameraHeight, activeCameraRange, activeCameraSlide;
	qboolean	transformCamera;
	int 		clientNum;
	float		newAngle,newRange,newHeight;
	entityState_t *ent;
	clientInfo_t *ci;
	tierConfig_cg *tier;
	ps = &cg.predictedPlayerState;
	transformCamera = (ps->timers[tmTransform] > 1) && !ps->powerLevel[plTierShot]
		&& !CG_IsSoarCamera();
	/* Switching between the grounded orbit and soar chase camera must not
	 * interpolate from the previous mode's stale camera position. */
	if ( cameraWasSoaring != ((ps->bitFlags & usingSoar) != 0) ) {
		cameraWasSoaring = (ps->bitFlags & usingSoar) != 0;
		cameraLastFrame = 0;
	}
	clientNum = cg.predictedPlayerState.clientNum;
	ci = &cgs.clientinfo[clientNum];
	if(CG_ActiveBeamControl() == 0){
		if(((ps->weaponstate == WEAPON_GUIDING) || (ps->weaponstate == WEAPON_ALTGUIDING) ) && (cg.guide_view)) {
			float oldRoll;
			VectorSubtract( cg.guide_target, ps->origin, forward );
			VectorNormalize( forward );
			oldRoll = cg.refdefViewAngles[ROLL];
			vectoangles( forward, cg.refdefViewAngles );
			cg.refdefViewAngles[ROLL] = oldRoll;
			VectorCopy( ps->origin,cg.guide_target);
			cg.guide_view = qfalse;
		}	
	}
	// backup for when flying
	VectorCopy( cg.refdefViewAngles, overrideAngles );
	if ( transformCamera ) {
		/* Ignore gameplay look-pitch while the tier's transformation shot owns
		 * the camera; otherwise the user has to aim down to see the model. */
		overrideAngles[PITCH] = 0.0f;
	}
	VectorCopy( cg.refdef.vieworg, overrideOrg );
	// END ADDING
	cg.refdef.vieworg[2] += cg.predictedPlayerState.viewheight;
	VectorCopy( overrideAngles, focusAngles );
	AngleVectors( focusAngles, forward, NULL, NULL );
	VectorMA( cg.refdef.vieworg, FOCUS_DISTANCE, forward, focusPoint );
	VectorCopy( cg.refdef.vieworg, view );	
	AngleVectors( cg.refdefViewAngles, forward, right, up );
	// Keep the user's camera cvars untouched while lock-on is active.  The
	// combat offsets below are only temporary values for this rendered frame.
	if(ps->lockedTarget <= 0 && !ci->transformStart
		&& ps->timers[tmTransform] <= 1){
		ci->cameraBackup[0] = cg_thirdPersonAngle.value;
		ci->cameraBackup[1] = cg_thirdPersonHeight.value;
		ci->cameraBackup[2] = cg_thirdPersonRange.value;
		ci->cameraBackup[3] = cg_thirdPersonSlide.value;
	}
	/* Use local camera values below so the transformation shot never writes
	 * over the player's regular camera sliders. */
	activeCameraAngle = ps->lockedTarget > 0 ? cg_lockedAngle.value : cg_thirdPersonAngle.value;
	activeCameraHeight = ps->lockedTarget > 0 ? cg_lockedHeight.value : cg_thirdPersonHeight.value;
	activeCameraRange = ps->lockedTarget > 0 ? cg_lockedRange.value : cg_thirdPersonRange.value;
	activeCameraSlide = ps->lockedTarget > 0 ? cg_lockedSlide.value : cg_thirdPersonSlide.value;
	if ( CG_IsSoarCamera() ) {
		activeCameraAngle = (CG_IsSoarPursuitCamera() ? 0.0f : cg_soarCameraAngle.value);
		activeCameraHeight = (CG_IsSoarPursuitCamera() ? -15.0f : cg_soarCameraHeight.value);
		activeCameraRange = Com_Clamp( 40.0f, 600.0f, (CG_IsSoarPursuitCamera() ? 363.0f : cg_soarCameraRange.value) );
		activeCameraSlide = (CG_IsSoarPursuitCamera() ? -55.0f : cg_soarCameraSlide.value);
	}
	if ( CG_IsSoarCaptureCamera() ) {
		activeCameraAngle=0.0f;
		activeCameraHeight=8.0f;
		activeCameraRange=92.0f;
		activeCameraSlide=0.0f;
	}
	// TRANSFORMATIONS
	if(transformCamera){
		tier = &ci->tierConfig[ci->tierCurrent];
		if(!ci->transformStart){
			ci->cameraBackup[0] = cg_thirdPersonAngle.value;
			ci->cameraBackup[1] = cg_thirdPersonHeight.value;
			ci->cameraBackup[2] = cg_thirdPersonRange.value;
			ci->cameraBackup[3] = cg_thirdPersonSlide.value;
			tier = &ci->tierConfig[ci->tierCurrent+1];
			ci->transformStart = qtrue;
			ci->transformLength = ps->timers[tmTransform];
		}
		transformPercent = 1.0 - ((float)ps->timers[tmTransform] / (float)ci->transformLength);
		orbit = (float)abs(tier->transformCameraOrbit[1] - tier->transformCameraOrbit[0]);
		pan = (float)abs(tier->transformCameraPan[1] - tier->transformCameraPan[0]);
		zoom = (float)abs(tier->transformCameraZoom[1] - tier->transformCameraZoom[0]);
		newAngle = tier->transformCameraOrbit[0]
			+ (tier->transformCameraOrbit[1] - tier->transformCameraOrbit[0]) * transformPercent;
		newHeight = tier->transformCameraPan[0]
			+ (tier->transformCameraPan[1] - tier->transformCameraPan[0]) * transformPercent;
		newRange = tier->transformCameraZoom[0]
			+ (tier->transformCameraZoom[1] - tier->transformCameraZoom[0]) * transformPercent;
		activeCameraAngle = orbit > 0 ? newAngle : tier->transformCameraDefault[0];
		activeCameraHeight = pan > 0 ? newHeight : tier->transformCameraDefault[1];
		activeCameraRange = zoom > 0 ? newRange : tier->transformCameraDefault[2];
		activeCameraSlide = 0.0f;
		/* Keep the tier-authored transform zoom.  Forcing a large minimum
		 * range overrides the default 50-unit framing and leaves the player
		 * far below/behind the camera during the transformation. */
	}
	else if(ci->transformStart){
		ci->transformStart = qfalse;
	}
	//view[1] += activeCameraSlide;
	VectorMA(view,activeCameraSlide,right,view);
	view[2] += activeCameraHeight;
	verticalAngle = CG_IsSoarCaptureCamera() ? 8.0f
		: CG_IsSoarCamera() ? (CG_IsSoarPursuitCamera() ? 21.0f : cg_soarCameraPitch.value)
		: ps->lockedTarget > 0 ? cg_lockedPitch.value
		: (transformCamera ? 0.0f : cg_thirdPersonPitch.value);
	verticalScale = cos( verticalAngle / 180 * M_PI );
	activeCameraAngle-=CG_LockMouseOrbit();
	if ( !CG_IsSoarCamera() ) {
		float holdWeight = CG_HeldPowerCameraWeight();
		activeCameraAngle += 35*holdWeight;
		activeCameraRange += 65*holdWeight;
		view[2] += 6*holdWeight;
	}
	forwardScale = cos( activeCameraAngle / 180 * M_PI ) * verticalScale;
	sideScale = sin( activeCameraAngle / 180 * M_PI );
	VectorMA( view, -activeCameraRange * forwardScale, forward, view );
	VectorMA( view, -activeCameraRange * sideScale * verticalScale, right, view );
	view[2] += activeCameraRange * sin( verticalAngle / 180 * M_PI );
	cg.refdefViewAngles[YAW] -= activeCameraAngle;
	// trace a ray from the origin to the viewpoint to make sure the view isn't
	// in a solid block.  Use an 8 by 8 block to prevent the view from near clipping anything
	if (!cg_cameraMode.integer && !CG_IsFreeSoarChaseCamera()) {
		CG_Trace( &trace, cg.refdef.vieworg, mins, maxs, view, clientNum, MASK_SOLID );

		if ( trace.fraction != 1.0 ) {
			/* Do not compensate for a ceiling/wall collision by lifting the
			 * camera: that can put it on the wrong side of the surface and lose
			 * the fighter. Back off a few units toward the focus instead. */
			VectorSubtract( cg.refdef.vieworg, trace.endpos, cameraBackoff );
			if ( VectorNormalize( cameraBackoff ) > 0 ) {
				VectorMA( trace.endpos, 4.0f, cameraBackoff, view );
			} else {
				VectorCopy( trace.endpos, view );
			}
			CG_Trace( &trace, cg.refdef.vieworg, mins, maxs, view, clientNum, MASK_SOLID );
			VectorCopy( trace.endpos, view );
		}
	}
	VectorCopy( view, cg.refdef.vieworg );
	// select pitch to look at focus point from vieword
	VectorSubtract( focusPoint, cg.refdef.vieworg, focusPoint );
	focusDist = sqrt( focusPoint[0] * focusPoint[0] + focusPoint[1] * focusPoint[1] );
	if(focusDist < 1){
		focusDist = 1;	// should never happen
	}
	//cg.refdefViewAngles[PITCH] = -180 / M_PI * atan2( focusPoint[2], focusDist );
	// ADDING FOR ZEQ2
	if (CG_ActiveCameraStyle() == 0) {
		//if(cg.snap->ps.bitFlags & usingFlight){
			vec3_t cameraAngles;
			VectorCopy( overrideAngles, cg.refdefViewAngles );
			// Apply offset for thirdperson angle, if it's present in LOCAL(!) coordinate system


			VectorCopy( overrideAngles, cameraAngles );
			cameraAngles[YAW] += activeCameraAngle;
			cameraAngles[PITCH] += verticalAngle;
			AngleVectors( overrideAngles, forward, NULL, up );
			VectorMA( overrideOrg, cg.predictedPlayerState.viewheight, up, overrideOrg );
			VectorMA( overrideOrg, FOCUS_DISTANCE, forward, focusPoint );
			AngleVectors( cameraAngles, forward, right, up );
			VectorMA( overrideOrg, activeCameraHeight, up, overrideOrg);
			VectorMA( overrideOrg, activeCameraSlide, right, cg.refdef.vieworg );
			VectorMA( cg.refdef.vieworg, -activeCameraRange, forward, cg.refdef.vieworg );
			if (!cg_cameraMode.integer && !CG_IsFreeSoarChaseCamera()) {
				CG_Trace( &trace, overrideOrg, mins, maxs, cg.refdef.vieworg, clientNum, MASK_SOLID );
				if ( trace.fraction != 1.0f ) {
					VectorSubtract( overrideOrg, trace.endpos, cameraBackoff );
					if ( VectorNormalize( cameraBackoff ) > 0 )
						VectorMA( trace.endpos, 4.0f, cameraBackoff, cg.refdef.vieworg );
					else VectorCopy( trace.endpos, cg.refdef.vieworg );
					CG_Trace( &trace, overrideOrg, mins, maxs,
						cg.refdef.vieworg, clientNum, MASK_SOLID );
					VectorCopy( trace.endpos, cg.refdef.vieworg );
				}
			}
			if ( transformCamera ) {
				/* During the transform shot, look at the character rather than
				 * the gameplay focus point hundreds of units ahead. */
				VectorCopy( ps->origin, focusPoint );
				focusPoint[2] += ps->viewheight * 0.5f;
			}
			VectorSubtract(focusPoint, cg.refdef.vieworg, focusDirCam);
			vectoangles(focusDirCam, cg.refdefViewAngles);
			AngleNormalize180(cg.refdefViewAngles[0]);
			AngleNormalize180(cg.refdefViewAngles[1]);
			AngleNormalize180(cg.refdefViewAngles[2]);
		//}	
	}
	// END ADDING
}

/* Client-side photo orbit: it follows the player but never leaves the
 * configured 40..300 unit radius. It does not pause multiplayer gameplay. */
static void CG_OffsetPhotoView( void ) {
	vec3_t focus, desired, forward, right, orbitAngles, offset;
	usercmd_t photoCmd;
	trace_t trace;
	float range = Com_Clamp( 40.0f, 300.0f, cg_photoRange.value );
	float offsetLength;
	static vec3_t mins = { -4, -4, -4 };
	static vec3_t maxs = { 4, 4, 4 };

	VectorCopy( cg.predictedPlayerState.origin, focus );
	focus[2] += cg.predictedPlayerState.viewheight;
	VectorCopy( cg.refdefViewAngles, orbitAngles );
	/* FOLLOW copies fighter angles; photography keeps its own mouse orbit. */
	if ( CG_IsSpectating() && ( cg.snap->ps.pm_flags & PMF_FOLLOW )
		&& trap_GetUserCmd( trap_GetCurrentCmdNumber(), &photoCmd ) ) {
		orbitAngles[YAW] = SHORT2ANGLE( photoCmd.angles[YAW] );
		orbitAngles[PITCH] = AngleNormalize180( SHORT2ANGLE( photoCmd.angles[PITCH] ) );
	}
	orbitAngles[YAW] += cg_photoAngle.value;
	orbitAngles[PITCH] = Com_Clamp( -80.0f, 80.0f,
		orbitAngles[PITCH] + cg_photoPitch.value );
	AngleVectors( orbitAngles, forward, right, NULL );
	VectorCopy( focus, desired );
	desired[2] += cg_photoHeight.value;
	VectorMA( desired, cg_photoSlide.value, right, desired );
	VectorMA( desired, -range, forward, desired );
	VectorSubtract( desired, focus, offset );
	offsetLength = VectorLength( offset );
	if ( offsetLength > 300.0f ) {
		VectorMA( focus, 300.0f / offsetLength, offset, desired );
	}
	CG_Trace( &trace, focus, mins, maxs, desired,
		cg.predictedPlayerState.clientNum, MASK_CAMERACLIP );
	VectorCopy( trace.endpos, cg.refdef.vieworg );
	VectorSubtract( focus, cg.refdef.vieworg, forward );
	vectoangles( forward, cg.refdefViewAngles );
}


// this causes a compiler bug on mac MrC compiler
static void CG_StepOffset( void ) {
	int		timeDelta;
	
	// smooth out stair climbing
	timeDelta = cg.time - cg.stepTime;
	if ( timeDelta < STEP_TIME ) {
		cg.refdef.vieworg[2] -= cg.stepChange 
			* (STEP_TIME - timeDelta) / STEP_TIME;
	}
}

/*
===============
CG_OffsetFirstPersonView

===============
*/
//static playerEntity_t	playerInfoDuplicate[MAX_GENTITIES];
static void CG_OffsetFirstPersonView( void ) {
	float			*origin;
	float			*angles;
	float			bob;
	float			ratio;
	float			delta;
	float			speed;
	float			f;
	float			firstPersonForward;
	vec3_t			predictedVelocity;
	int				timeDelta;
	vec3_t			forward;
	vec3_t			desiredOrigin;
	trace_t			trace;

	if ( cg.snap->ps.pm_type == PM_INTERMISSION ) {
		return;
	}

	/*
	 * El codigo historico intentaba leer tag_eyes mediante punteros sin
	 * inicializar. ZEQ2 siempre forzaba tercera persona, por lo que el
	 * fallo permanecio oculto. La vista estable parte del playerState.
	 */
	origin = cg.refdef.vieworg;
	angles = cg.refdefViewAngles;

/*
	// if dead, fix the angle and don't add any kick
	if ( cg.snap->ps.powerLevel[current] <= 0 ) {
		angles[ROLL] = 40;
		angles[PITCH] = -15;
		angles[YAW] = cg.snap->ps.stats[deathCameraAngle];
		origin[2] += cg.predictedPlayerState.viewheight;
		return;
	}
*/
	// add angles based on weapon kick
	VectorAdd (angles, cg.kick_angles, angles);

	// add angles based on damage kick
	if ( cg.damageTime ) {
		ratio = cg.time - cg.damageTime;
		if ( ratio < DAMAGE_DEFLECT_TIME ) {
			ratio /= DAMAGE_DEFLECT_TIME;
			angles[PITCH] += ratio * cg.v_dmg_pitch;
			angles[ROLL] += ratio * cg.v_dmg_roll;
		} else {
			ratio = 1.0 - ( ratio - DAMAGE_DEFLECT_TIME ) / DAMAGE_RETURN_TIME;
			if ( ratio > 0 ) {
				angles[PITCH] += ratio * cg.v_dmg_pitch;
				angles[ROLL] += ratio * cg.v_dmg_roll;
			}
		}
	}

	// add pitch based on fall kick
#if 0
	ratio = ( cg.time - cg.landTime) / FALL_TIME;
	if (ratio < 0)
		ratio = 0;
	angles[PITCH] += ratio * cg.fall_value;
#endif

	// add angles based on velocity
	VectorCopy( cg.predictedPlayerState.velocity, predictedVelocity );

	delta = DotProduct ( predictedVelocity, cg.refdef.viewaxis[0]);
	angles[PITCH] += delta * cg_runpitch.value;
	
	delta = DotProduct ( predictedVelocity, cg.refdef.viewaxis[1]);
	angles[ROLL] -= delta * cg_runroll.value;

	// add angles based on bob

	// make sure the bob is visible even at low speeds
	speed = cg.xyspeed > 200 ? cg.xyspeed : 200;

	delta = cg.bobfracsin * cg_bobpitch.value * speed;
	angles[PITCH] += delta;
	delta = cg.bobfracsin * cg_bobroll.value * speed;
	if (cg.bobcycle & 1)
		delta = -delta;
	angles[ROLL] += delta;

//===================================

	// add view height
	origin[2] += cg.predictedPlayerState.viewheight;

	// smooth out duck height changes
	timeDelta = cg.time - cg.duckTime;
	if ( timeDelta < DUCK_TIME) {
		cg.refdef.vieworg[2] -= cg.duckChange 
			* (DUCK_TIME - timeDelta) / DUCK_TIME;
	}

	// add bob height
	bob = cg.bobfracsin * cg.xyspeed * cg_bobup.value;
	if (bob > 6) {
		bob = 6;
	}

	origin[2] += bob;


	// add fall height
	delta = cg.time - cg.landTime;
	if ( delta < LAND_DEFLECT_TIME ) {
		f = delta / LAND_DEFLECT_TIME;
		cg.refdef.vieworg[2] += cg.landChange * f;
	} else if ( delta < LAND_DEFLECT_TIME + LAND_RETURN_TIME ) {
		delta -= LAND_DEFLECT_TIME;
		f = 1.0 - ( delta / LAND_RETURN_TIME );
		cg.refdef.vieworg[2] += cg.landChange * f;
	}

	// add step offset
	CG_StepOffset();

	// add kick offset

	VectorAdd (origin, cg.kick_origin, origin);

	/*
	 * Adelantar ligeramente la camara evita intersecciones con cabeza y
	 * torso. El trazado impide atravesar una pared situada frente al ojo.
	 */
	AngleVectors( angles, forward, NULL, NULL );
	firstPersonForward =
		cg_ascendantFirstPersonForward.value;

	/*
	 * Los valores demasiado pequenos vuelven a introducir la camara en
	 * la cabeza, especialmente en modelos de una sola pieza (MD4).
	 */
	if ( firstPersonForward < 8.0f ) {
		firstPersonForward = 8.0f;
	} else if ( firstPersonForward > 24.0f ) {
		firstPersonForward = 24.0f;
	}

	VectorMA(
		origin,
		firstPersonForward,
		forward,
		desiredOrigin
	);
	CG_Trace(
		&trace,
		origin,
		NULL,
		NULL,
		desiredOrigin,
		cg.predictedPlayerState.clientNum,
		MASK_CAMERACLIP
	);
	VectorCopy( trace.endpos, origin );

	// pivot the eye based on a neck length
#if 0
	{
#define	NECK_LENGTH		8
	vec3_t			forward, up;
 
	cg.refdef.vieworg[2] -= NECK_LENGTH;
	AngleVectors( cg.refdefViewAngles, forward, NULL, up );
	VectorMA( cg.refdef.vieworg, 3, forward, cg.refdef.vieworg );
	VectorMA( cg.refdef.vieworg, NECK_LENGTH, up, cg.refdef.vieworg );
	}
#endif
}

//======================================================================

void CG_ZoomDown_f( void ) { 
	if ( cg.zoomed ) {
		return;
	}
	cg.zoomed = qtrue;
	cg.zoomTime = cg.time;
}

void CG_ZoomUp_f( void ) { 
	if ( !cg.zoomed ) {
		return;
	}
	cg.zoomed = qfalse;
	cg.zoomTime = cg.time;
}


/*
====================
CG_CalcFov

Fixed fov at intermissions, otherwise account for fov variable and zooms.
====================
*/
#define	WAVE_AMPLITUDE	1
#define	WAVE_FREQUENCY	0.4

static int CG_CalcFov( void ) {
	float	x;
	float	phase;
	float	v;
	int		contents;
	float	fov_x, fov_y;
	float	aspect;
	float	zoomFov;
	float	f;
	int		inwater;

	if ( cg.predictedPlayerState.pm_type == PM_INTERMISSION ) {
		// if in intermission, use a fixed value
		fov_x = 90;
	} else {
		// user selectable
		if ( cgs.dmflags & DF_FIXED_FOV ) {
			// dmflag to prevent wide fov for all clients
			fov_x = 90;
		} else {
			if ( AIR_RIDING(&cg.predictedPlayerState) || (cg.predictedPlayerState.pm_flags & PMF_CAPSULE) ) {
                fov_x=cg.renderingThirdPerson ? Com_Clamp(60,135,cg_vehicleCameraFov.value) : 94;
            } else if ( CG_IsKOCarryCamera() && !CG_IsPhotoCamera() ) {
                fov_x = 42.0f;
			} else if ( CG_IsTransformOpponentCamera() ) {
				fov_x = 48.0f;
			} else if (BG_ZCounterRole(&cg.predictedPlayerState)
				&& !BG_ZCounterFreeDefender(&cg.predictedPlayerState)
				&& !CG_IsSpectating() && !CG_IsPhotoCamera()
				&& cg.ascendantActiveCamera==4) {
				/* The normal-heavy director owns its lens as well as its eye.
				 * Do not overwrite its impact zoom with pursuit/capture's 60 FOV.
				 * Once the exchange ends, ordinary settings resume below. */
				/* The Z exchange director owns the tighter 28–32 degree lens.
				 * The generic camera minimum of 40 silently widened its shots. */
				fov_x = Com_Clamp(28,80,cg.ascendantCameraFov);
			} else if ( CG_IsSoarCaptureCamera() ) {
				fov_x = 60.0f;
			} else if ( CG_IsSoarApproachCamera() ) {
				fov_x = 60.0f;
			} else if ( (cg.ascendantActiveCamera == 8 || cg.ascendantActiveCamera == 9
				|| cg.ascendantActiveCamera == 10 || cg.ascendantActiveCamera == 11
				|| cg.ascendantActiveCamera == 12 || ascLockTransitionLens) ) {
				fov_x = cg.ascendantCameraFov;
			} else if ( CG_IsPhotoCamera() ) {
				fov_x = cg_photoFov.value;
			} else if ( ( CG_IsSpectating() && cg.ascendantActiveCamera != 1 ) || cg.ascendantActiveCamera == 2
				|| cg.ascendantActiveCamera == 3 ) {
				fov_x = cg.ascendantCameraFov;
			} else if ( CG_IsSoarCamera() ) {
				fov_x = (CG_IsSoarPursuitCamera() ? 60.0f : cg_soarCameraFov.value);
			} else if ( !CG_IsSpectating() && cg_ascendantCameraMode.integer == 0 ) {
				fov_x = cg_ascendantFirstPersonFov.value;
			} else {
				fov_x = cg.predictedPlayerState.lockedTarget > 0
					? cg_lockedFov.value : cg_thirdPersonFov.value;
			}
			fov_x += (68.0f - fov_x) * ascAirKickLensBlend;
			if ( fov_x < 1 ) {
				fov_x = 1;
			} else if ( fov_x > 160 ) {
				fov_x = 160;
			}
		}

		// account for zooms
		zoomFov = cg_zoomFov.value;
		if ( zoomFov < 1 ) {
			zoomFov = 1;
		} else if ( zoomFov > 160 ) {
			zoomFov = 160;
		}

		if ((cg.predictedPlayerState.bitFlags&isStruggling) && cg.ascendantActiveCamera==2
			&& cg_ascendantCameraMode.integer!=0 && !CG_IsSpectating()) {
			fov_x=cg.ascendantCameraFov;
		} else if ( cg.zoomed ) {
			f = ( cg.time - cg.zoomTime ) / (float)ZOOM_TIME;
			if ( f > 1.0 ) {
				fov_x = zoomFov;
			} else {
				fov_x = fov_x + f * ( zoomFov - fov_x );
			}
		} else {
			f = ( cg.time - cg.zoomTime ) / (float)ZOOM_TIME;
			if ( f > 1.0 ) {
				fov_x = fov_x;
			} else {
				fov_x = zoomFov + f * ( fov_x - zoomFov );
			}
		}
	}

	/* Keep vertical framing at 21:9 and wider instead of cropping the
	 * sides of the 16:9 view.  Existing 4:3/16:9 FOV remains unchanged. */
	aspect = (float)cg.refdef.width / (float)cg.refdef.height;
	if ( aspect > 16.0f / 9.0f ) {
		fov_x = 360.0f / M_PI * atan2(
			tan( fov_x / 360.0f * M_PI )
			* aspect / ( 16.0f / 9.0f ), 1.0f
		);
	}
	x = cg.refdef.width / tan( fov_x / 360 * M_PI );
	fov_y = atan2( cg.refdef.height, x );
	fov_y = fov_y * 360 / M_PI;

	// warp if underwater
	contents = CG_PointContents( cg.refdef.vieworg, -1 );
	if ( contents & ( CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA ) ){
		phase = cg.time / 1000.0 * WAVE_FREQUENCY * M_PI * 2;
		v = WAVE_AMPLITUDE * sin( phase );
		fov_x += v;
		fov_y -= v;
		inwater = qtrue;
	}
	else {
		inwater = qfalse;
	}

	// set it
	cg.refdef.fov_x = fov_x;
	cg.refdef.fov_y = fov_y;

	if ( !cg.zoomed ) {
		cg.zoomSensitivity = 1;
	} else {
		cg.zoomSensitivity = cg.refdef.fov_y / 75.0;
	}

	return inwater;
}



/*
===============
CG_DamageBlendBlob

===============
*/
static void CG_DamageBlendBlob( void ) {
	int			t;
	int			maxTime;
	refEntity_t		ent;

	if ( !cg.damageValue ) {
		return;
	}

	//if (cg.cameraMode) {
	//	return;
	//}

	// ragePro systems can't fade blends, so don't obscure the screen
	if ( cgs.glconfig.hardwareType == GLHW_RAGEPRO ) {
		return;
	}

	maxTime = DAMAGE_TIME;
	t = cg.time - cg.damageTime;
	if ( t <= 0 || t >= maxTime ) {
		return;
	}


	memset( &ent, 0, sizeof( ent ) );
	ent.reType = RT_SPRITE;
	ent.renderfx = RF_FIRST_PERSON;

	VectorMA( cg.refdef.vieworg, 8, cg.refdef.viewaxis[0], ent.origin );
	VectorMA( ent.origin, cg.damageX * -8, cg.refdef.viewaxis[1], ent.origin );
	VectorMA( ent.origin, cg.damageY * 8, cg.refdef.viewaxis[2], ent.origin );

	ent.radius = cg.damageValue * 3;
	ent.customShader = cgs.media.viewBloodShader;
	ent.shaderRGBA[0] = 255;
	ent.shaderRGBA[1] = 255;
	ent.shaderRGBA[2] = 255;
	ent.shaderRGBA[3] = 200 * ( 1.0 - ((float)t / maxTime) );
	trap_R_AddRefEntityToScene( &ent );
}

/*
===============
JUHOX: CG_AddEarthquake
===============
*/
#if EARTHQUAKE_SYSTEM
void CG_AddEarthquake(
	const vec3_t origin, float radius,
	float duration, float fadeIn, float fadeOut,	// in seconds
	float amplitude
) {
	int i;

	// So camera dosn't make your head explode from too much shaking ...
	if ( amplitude > 1500 ) {
		amplitude = 1500;
	}

	if (duration <= 0) {
		float a;

		a = amplitude / 100;

		if (radius > 0) {
			float distance;
			
			distance = Distance(cg.refdef.vieworg, origin);
			if (distance >= radius) return;

			a *= 1 - (distance / radius);
		}

		cg.additionalTremble += a;
		return;
	}

	for (i = 0; i < MAX_EARTHQUAKES; i++) {
		earthquake_t* quake;

		quake = &cg.earthquakes[i];
		if (quake->startTime) continue;

		quake->startTime = cg.time;
		quake->endTime = (int) floor(cg.time + 1000 * duration + 0.5);
		quake->fadeInTime = (int) floor(1000 * fadeIn + 0.5);
		quake->fadeOutTime = (int) floor(1000 * fadeOut + 0.5);
		quake->amplitude = amplitude;
		VectorCopy(origin, quake->origin);
		quake->radius = radius;
		break;
	}
}
#endif

/*
===============
JUHOX: CG_AdjustEarthquakes
===============
*/
#if EARTHQUAKE_SYSTEM
void CG_AdjustEarthquakes(const vec3_t delta) {
	int i;

	for (i = 0; i < MAX_EARTHQUAKES; i++) {
		earthquake_t* quake;

		quake = &cg.earthquakes[i];
		if (!quake->startTime) continue;
		if (quake->radius <= 0) continue;

		VectorAdd(quake->origin, delta, quake->origin);
	}
}
#endif

/*
===============
JUHOX: AddEarthquakeTremble
===============
*/
#if EARTHQUAKE_SYSTEM
static void AddEarthquakeTremble(earthquake_t* quake) {
	int time;
	float a;
	const float offsetAmplitude = 0.2;
	const float angleAmplitude = 0.2;

	if (quake) {
		if (cg.time >= quake->endTime) {
			memset(quake, 0, sizeof(*quake));
			return;
		}

		if (quake->radius > 0) {
			float distance;
			
			distance = Distance(cg.refdef.vieworg, quake->origin);
			if (distance >= quake->radius) return;

			a = 1 - (distance / quake->radius);
		}
		else {
			a = 1;
		}

		time = cg.time - quake->startTime;
		a *= quake->amplitude / 100;
		if (time < quake->fadeInTime) {
			a *= (float)time / (float)(quake->fadeInTime);
		}
		else if (cg.time > quake->endTime - quake->fadeOutTime) {
			a *= (float)(quake->endTime - cg.time) / (float)(quake->fadeOutTime);
		}
	}
	else {
		a = cg.additionalTremble;
	}

	cg.refdef.vieworg[0] += offsetAmplitude * a * crandom();
	cg.refdef.vieworg[1] += offsetAmplitude * a * crandom();
	cg.refdef.vieworg[2] += offsetAmplitude * a * crandom();
	cg.refdefViewAngles[YAW] += angleAmplitude * a * crandom();
	cg.refdefViewAngles[PITCH] += angleAmplitude * a * crandom();
	cg.refdefViewAngles[ROLL] += angleAmplitude * a * crandom();
}
#endif

/*
===============
CG_AscendantDirectorCamera

Construye una cámara cinematográfica alrededor del jugador observado.
Si este tiene un lock-on válido, encuadra a ambos combatientes; de lo
contrario, utiliza un punto situado delante del personaje.
===============
*/
/* Half-life damping keeps camera travel consistent at 30/60/144 FPS. */
static float CG_CameraBlend( float milliseconds ) {
	float x, denominator;
	if ( milliseconds <= 0 ) return 1.0f;
	/* QVM has no pow/exp syscall; approximate half-life damping locally. */
	x = 0.69314718f * Com_Clamp( 0, 100, cg.frametime ) / milliseconds;
	denominator = 1 + x * ( 1 + x * ( 0.5f + x * ( 0.16666667f + x * 0.04166667f ) ) );
	return 1.0f - 1.0f / denominator;
}

/* Free spectator controls use live mouse orientation, not an observed
 * fighter's settings. The server moves the spectator for correct PVS. */
static void CG_AscendantDroneCamera( void ) {
	vec3_t desired, delta;
	trace_t trace;
	float positionBlend, turnBlend;
	int axis;
	static vec3_t mins = { -4, -4, -4 }, maxs = { 4, 4, 4 };
	VectorCopy( cg.refdef.vieworg, desired );
	desired[2] += Com_Clamp( -100, 100, cg_droneSettings[4].value );
	positionBlend = CG_CameraBlend( Com_Clamp( 0, 1000, cg_droneSettings[1].value ) );
	turnBlend = CG_CameraBlend( Com_Clamp( 0, 1000, cg_droneSettings[2].value ) );
	VectorSubtract( desired, cg.ascendantDroneOrigin, delta );
	if ( !cg.ascendantDroneInitialized || VectorLength( delta ) > 1000 ) {
		VectorCopy( desired, cg.ascendantDroneOrigin );
		VectorCopy( cg.refdefViewAngles, cg.ascendantDroneAngles );
		cg.ascendantDroneInitialized = qtrue;
	} else {
		VectorMA( cg.ascendantDroneOrigin, positionBlend, delta, cg.ascendantDroneOrigin );
		for ( axis = 0; axis < 2; axis++ ) {
			cg.ascendantDroneAngles[axis] += turnBlend * AngleNormalize180(
				cg.refdefViewAngles[axis] - cg.ascendantDroneAngles[axis] );
		}
	}
	/* Recheck after interpolation, so damping cannot pass through a wall. */
	CG_Trace( &trace, desired, mins, maxs, cg.ascendantDroneOrigin,
		cg.predictedPlayerState.clientNum, MASK_CAMERACLIP );
	VectorCopy( trace.endpos, cg.ascendantDroneOrigin );
	VectorCopy( cg.ascendantDroneOrigin, cg.refdef.vieworg );
	VectorCopy( cg.ascendantDroneAngles, cg.refdefViewAngles );
	cg.refdefViewAngles[ROLL] = Com_Clamp( -45, 45, cg_droneSettings[3].value );
	cg.ascendantActiveCamera = 4;
	cg.ascendantCameraFov = Com_Clamp( 40, 140, cg_droneSettings[5].value );
	cg.ascendantDirectorCameraInitialized = qfalse;
}

#include "cg_ko_drone.inc"

/* Profile 1: action-oriented lateral / shoulder / tracking compositions.
 * Profile 2: uninterrupted broadcast orbit with both fighters in frame.
 * No profile falls back to the player's third-person camera. */
enum {
	DIR_PAIR, DIR_TRACK, DIR_STRUGGLE, DIR_EXCHANGE, DIR_SUBJECT_FACE,
	DIR_TARGET_FACE, DIR_OVER_SHOULDER
};

enum {
	DIR_IDLE, DIR_MELEE, DIR_CLASH, DIR_FAST, DIR_RANGED
};

static void CG_AscendantDirectorCamera( void ) {
	playerState_t *ps = &cg.predictedPlayerState;
	vmCvar_t *settings;
	vec3_t subject, target, focus, direction, desired, delta, look, forward;
	vec3_t candidate;
	trace_t trace;
	float separation, range, height, blend, phase, yaw, angle, fit, best;
	float elevation, horizontalRange;
	int profile, targetNum, i, shot, previousShot, elapsed, duration, subjectKey, action, targetFlags;
	qboolean hasTarget, reset, cut, closeShot, fitPair;
	static const int exchanges[] = {DIR_EXCHANGE, DIR_TARGET_FACE, DIR_OVER_SHOULDER, DIR_SUBJECT_FACE, DIR_PAIR};
	static const int ranged[] = {DIR_OVER_SHOULDER, DIR_PAIR, DIR_TARGET_FACE, DIR_TRACK};
	static vec3_t mins = { -6, -6, -6 }, maxs = { 6, 6, 6 };

	profile = CG_IsSpectating() && cg.ascendantSpectatorCameraMode == 1 ? 1 : 0;
	settings = cg_directorSettings[profile];
	/* Local, match-only orbit offsets. Do not move the fighter or rewrite
	 * saved settings while filming in spectator cinematic mode. */
	if ( CG_IsSpectating() && cg.ascendantDirectorManualTime != cg.time ) {
		usercmd_t cameraCmd;
		float seconds;
		cg.ascendantDirectorManualTime = cg.time;
		trap_GetUserCmd( trap_GetCurrentCmdNumber(), &cameraCmd );
		seconds = Com_Clamp( 0, 100, cg.frametime ) * 0.001f;
		if ( !( cameraCmd.buttons & BUTTON_TALK ) ) {
			cg.ascendantDirectorManualYaw[profile] = AngleNormalize180(
				cg.ascendantDirectorManualYaw[profile]
				- cameraCmd.rightmove / 127.0f * 45.0f * seconds );
			cg.ascendantDirectorManualElevation[profile] = Com_Clamp( -65, 65,
				cg.ascendantDirectorManualElevation[profile]
				+ cameraCmd.forwardmove / 127.0f * 35.0f * seconds );
		}
	}
	VectorCopy( ps->origin, subject );
	subject[2] += ps->viewheight * 0.6f;
	targetNum = ps->lockedTarget - 1;
	if ( CG_IsSoarApproachCamera() ) {
		targetNum = ps->stats[stSoarPursuitTarget]
			- ASC_SOAR_APPROACH_CAMERA_BASE - 1;
	}
	if ( ( ps->pm_flags & PMF_FOLLOW ) && cgs.gametype == GT_TOURNAMENT ) {
		const char *info = CG_ConfigString( CS_ASCENDANT_TOURNAMENT );
		if ( atoi( Info_ValueForKey( info, "phase" ) ) == 1 ) {
			int a = atoi( Info_ValueForKey( info, "a" ) );
			int b = atoi( Info_ValueForKey( info, "b" ) );
			if ( ps->clientNum == a ) targetNum = b;
			else if ( ps->clientNum == b ) targetNum = a;
		}
	}
	/* Without lock-on find a visible combatant, never another spectator.
	 * Selection remains subject-centric rather than jumping to random fights. */
	if ( targetNum < 0 || targetNum >= MAX_CLIENTS || targetNum == ps->clientNum
		|| !cg_entities[targetNum].currentValid
		|| cg_entities[targetNum].currentState.eType != ET_PLAYER
		|| ( cg_entities[targetNum].currentState.playerBitFlags & isDead ) ) {
		targetNum = -1;
		best = 3000;
		for ( i = 0; i < MAX_CLIENTS; i++ ) {
			if ( i == ps->clientNum || !cg_entities[i].currentValid
				|| cg_entities[i].currentState.eType != ET_PLAYER
				|| ( cg_entities[i].currentState.playerBitFlags & isDead )
				|| !cgs.clientinfo[i].infoValid || cgs.clientinfo[i].team == TEAM_SPECTATOR ) continue;
			if ( cgs.gametype >= GT_TEAM && cgs.clientinfo[i].team
				== cgs.clientinfo[ps->clientNum].team ) continue;
			VectorSubtract( cg_entities[i].lerpOrigin, subject, candidate );
			if ( VectorLength( candidate ) < best ) {
				best = VectorLength( candidate );
				targetNum = i;
			}
		}
	}
	hasTarget = targetNum >= 0 && targetNum < MAX_CLIENTS;
	if ( hasTarget ) {
		VectorCopy( cg_entities[targetNum].lerpOrigin, target );
		target[2] += ps->viewheight * 0.6f;
	} else {
		VectorCopy( subject, target );
	}
	VectorSubtract( target, subject, direction );
	separation = VectorLength( direction );
	VectorAdd( subject, target, focus );
	VectorScale( focus, 0.5f, focus );
	/* Modest motion lead; never extrapolate farther than a character. */
	VectorScale( ps->velocity, 0.035f, candidate );
	if ( VectorLength( candidate ) > 60 ) {
		VectorNormalize( candidate );
		VectorScale( candidate, 60, candidate );
	}
	VectorAdd( focus, candidate, focus );
	if ( separation > 8 ) {
		yaw = atan2( direction[1], direction[0] ) * 180.0f / M_PI;
	} else {
		yaw = ps->viewangles[YAW];
	}
	duration = (int)Com_Clamp( 800, 12000, settings[4].value );
	subjectKey = ps->clientNum + profile * MAX_CLIENTS;
	reset = !cg.ascendantDirectorCameraInitialized
		|| cg.ascendantDirectorSubject != subjectKey
		|| cg.time < cg.ascendantDirectorShotTime;
	elapsed = cg.time - cg.ascendantDirectorShotTime;
	shot = cg.ascendantDirectorShot;
	previousShot = cg.ascendantDirectorFraming;
	targetFlags = hasTarget ? cg_entities[targetNum].currentState.playerBitFlags : 0;
	if ( ps->bitFlags & isStruggling ) action = DIR_CLASH;
	else if ( !profile && hasTarget && separation < 230
		&& ((ps->bitFlags | targetFlags) & usingMelee) ) action = DIR_MELEE;
	else if ( VectorLengthSquared( ps->velocity ) > 500*500 ) action = DIR_FAST;
	else if ( !profile && hasTarget && ((ps->bitFlags | targetFlags) & usingWeapon) ) action = DIR_RANGED;
	else action = DIR_IDLE;

	if ( action == DIR_MELEE ) duration = (int)Com_Clamp( 950, 1750, duration * .60f );
	else if ( action == DIR_RANGED ) duration = (int)Com_Clamp( 1150, 2200, duration * .8f );
	if ( reset || ( !cg_directorHold.integer && ( elapsed >= duration
		|| ( !profile && action != DIR_IDLE && action != cg.ascendantDirectorAction && elapsed >= 750 ) ) ) ) {
		if ( action == DIR_CLASH ) shot = DIR_STRUGGLE;
		else if ( action == DIR_MELEE || action == DIR_RANGED ) {
			const int *sequence = action == DIR_MELEE ? exchanges : ranged;
			int count = action == DIR_MELEE ? ARRAY_LEN(exchanges) : ARRAY_LEN(ranged);
			for ( i=0; i<count && sequence[i]!=shot; i++ ) {}
			shot = sequence[reset || i==count ? 0 : (i+1)%count];
		} else if ( action == DIR_FAST ) shot = DIR_TRACK;
		else shot = reset ? DIR_PAIR : ( shot + 1 ) % 3;
		cg.ascendantDirectorShot = shot;
		cg.ascendantDirectorAction = action;
		cg.ascendantDirectorShotTime = cg.time;
		cg.ascendantDirectorYaw = yaw;
		elapsed = 0;
	}
	phase = cg_directorHold.integer ? .5f : Com_Clamp( 0, 1, elapsed / (float)duration );
	if ( !profile && shot >= DIR_EXCHANGE && ( !hasTarget || separation > 420
		|| (action == DIR_FAST && shot != DIR_OVER_SHOULDER) ) ) shot = DIR_TRACK;
	closeShot = !profile && shot >= DIR_EXCHANGE;
	cg.ascendantDirectorFraming = shot;
	cut = !profile && previousShot != shot && ( closeShot || previousShot >= DIR_EXCHANGE );
	fitPair = hasTarget && ( profile || shot == DIR_STRUGGLE || ( shot == DIR_PAIR && separation <= 300 ) );
	range = Com_Clamp( 70, 1200, settings[0].value );
	height = Com_Clamp( -40, 500, settings[1].value );
	cg.ascendantCameraFov = Com_Clamp( 40, 120, settings[5].value );
	if ( closeShot && shot == DIR_SUBJECT_FACE ) yaw = ps->viewangles[YAW];
	else if ( closeShot && shot == DIR_TARGET_FACE ) yaw = cg_entities[targetNum].lerpAngles[YAW];
	if ( reset || cut ) cg.ascendantDirectorYaw = yaw;
	else cg.ascendantDirectorYaw += CG_CameraBlend( 220 ) * AngleNormalize180( yaw - cg.ascendantDirectorYaw );
	angle = cg.ascendantDirectorYaw + 90;
	if ( closeShot ) {
		if ( shot == DIR_SUBJECT_FACE || shot == DIR_TARGET_FACE ) {
			if ( shot == DIR_SUBJECT_FACE ) { VectorCopy( subject, focus ); }
			else { VectorCopy( target, focus ); }
			focus[2] += 17;
			angle = cg.ascendantDirectorYaw + (shot == DIR_SUBJECT_FACE ? 34 : -34);
			range = Com_Clamp( 72, 150, range * .72f ) - 9*phase;
			height = Com_Clamp( 0, 18, height * .25f );
			cg.ascendantCameraFov = Com_Clamp( 49, 69, cg.ascendantCameraFov - 11 );
		} else if ( shot == DIR_EXCHANGE ) {
			angle -= 14;
			range = Com_Clamp( 100, 190, range * .9f );
			height = Com_Clamp( -9, 18, height * .25f - 12 ) + 7*phase;
			fitPair = qtrue;
		} else {
			VectorMA( subject, Com_Clamp( 0, .55f, 140 / (separation+1) ), direction, focus );
			angle += 64;
			range = Com_Clamp( 115, 230, range + 15 );
			height = Com_Clamp( 15, 64, height + 6 );
		}
	} else if ( !profile && ( shot == DIR_TRACK || (shot == DIR_PAIR && separation > 300)
		|| shot >= DIR_EXCHANGE ) ) {
		VectorAdd( subject, candidate, focus );
		if ( shot == DIR_TRACK ) angle -= 55;
	}
	angle += sin( phase * M_PI - M_PI * .5f ) *
		Com_Clamp( 0, closeShot ? 18 : 70, settings[2].value );
	if ( CG_IsSpectating() ) angle += cg.ascendantDirectorManualYaw[profile];
	angle *= M_PI / 180.0f;
	fit = (closeShot ? separation * .44f + 31 : separation * .5f + 50)
		/ tan( cg.ascendantCameraFov * .5f * M_PI / 180.0f );
	fit *= cgs.glconfig.vidWidth / (float)cgs.glconfig.vidHeight;
	if ( fitPair && range < fit ) range = fit;
	if ( !profile && shot == DIR_STRUGGLE ) range *= 1.15f;
	elevation = CG_IsSpectating() ? cg.ascendantDirectorManualElevation[profile]
		* M_PI / 180.0f : 0;
	horizontalRange = range * cos( elevation );
	height += range * sin( elevation );
	VectorCopy( focus, desired );
	desired[0] += cos( angle ) * horizontalRange;
	desired[1] += sin( angle ) * horizontalRange;
	desired[2] += height;
	CG_Trace( &trace, focus, mins, maxs, desired, ps->clientNum, MASK_CAMERACLIP );
	if ( trace.fraction < 0.35f ) {
		/* An obstructed side uses the mirrored composition, not a wall shot. */
		VectorCopy( focus, desired );
		desired[0] -= cos( angle ) * horizontalRange;
		desired[1] -= sin( angle ) * horizontalRange;
		desired[2] += height;
		CG_Trace( &trace, focus, mins, maxs, desired, ps->clientNum, MASK_CAMERACLIP );
	}
	VectorCopy( trace.endpos, desired );
	if ( closeShot && (trace.startsolid || DistanceSquared(focus, desired) < 52*52) ) {
		VectorCopy( subject, focus );
		VectorSet( desired, focus[0]+cos(angle)*range, focus[1]+sin(angle)*range, focus[2]+28 );
		ASC_ResolveCameraClip( focus, desired, ps->clientNum, delta );
		VectorCopy( delta, desired );
	}
	VectorSubtract( desired, cg.ascendantDirectorCameraOrigin, delta );
	if ( reset || cut || VectorLength( delta ) > 1800 ) {
		VectorCopy( desired, cg.ascendantDirectorCameraOrigin );
		VectorCopy( focus, cg.ascendantDirectorFocus );
	} else {
		blend = CG_CameraBlend( closeShot || action == DIR_FAST
			? Com_Clamp( 0, 50, settings[3].value ) : Com_Clamp( 0, 1000, settings[3].value ) );
		VectorMA( cg.ascendantDirectorCameraOrigin, blend, delta, cg.ascendantDirectorCameraOrigin );
		if ( closeShot || action == DIR_FAST ) VectorCopy( focus, cg.ascendantDirectorFocus );
		else {
			VectorSubtract( focus, cg.ascendantDirectorFocus, delta );
			VectorMA( cg.ascendantDirectorFocus, CG_CameraBlend( 45 ), delta, cg.ascendantDirectorFocus );
		}
	}
	CG_Trace( &trace, focus, mins, maxs, cg.ascendantDirectorCameraOrigin,
		ps->clientNum, MASK_CAMERACLIP );
	VectorCopy( trace.endpos, cg.ascendantDirectorCameraOrigin );
	VectorCopy( cg.ascendantDirectorCameraOrigin, cg.refdef.vieworg );
	VectorSubtract( cg.ascendantDirectorFocus, cg.refdef.vieworg, look );
	if ( VectorLength( look ) > 0.01f ) vectoangles( look, cg.refdefViewAngles );
	cg.refdefViewAngles[ROLL] = 0;
	cg.ascendantDirectorCameraInitialized = qtrue;
	cg.ascendantDirectorSubject = subjectKey;
	cg.ascendantDroneInitialized = qfalse;
	cg.ascendantActiveCamera = profile + 2;
}
entityState_t *CG_LocalClashShot(const playerState_t *ps) {
    int i, owner;
    if (!cg.snap) return NULL;
    for (i=0; i<cg.snap->numEntities; i++) {
        entityState_t *shot = &cg.snap->entities[i];
        if (shot->time2 != ASC_CLASH_PULSE_TAG || shot->dashDir[2] <= 0
            || (shot->eType != ET_BEAMHEAD && shot->eType != ET_MISSILE)) continue;
        owner = shot->otherEntityNum2 ? shot->otherEntityNum2-1 : shot->clientNum;
        if (owner == ps->clientNum) return shot;
    }
    return NULL;
}

#include "cg_clash_pulse.inc"

/* Use a camera-relative frame test before accepting a clipped shot. */
static qboolean CG_ClashFits(const vec3_t eye,const vec3_t point,vec3_t axes[3],float aspect) {
	vec3_t delta;
	float depth;
	VectorSubtract(point,eye,delta);
	depth=DotProduct(delta,axes[0]);
	return depth>24 && fabs(DotProduct(delta,axes[1]))<.78f*depth
		&& fabs(DotProduct(delta,axes[2]))<.78f*depth/aspect;
}

static qboolean CG_ClashCameraVisible(const vec3_t eye,const vec3_t point,int clientNum) {
	trace_t tr;
	CG_Trace(&tr,eye,NULL,NULL,point,clientNum,MASK_CAMERACLIP);
	return !tr.startsolid && (tr.fraction>=.995f || DistanceSquared(tr.endpos,point)<64);
}

static void CG_ClashCinematicCamera(const playerState_t *ps) {
	vec3_t anchor,contact,focus,heading,side,eye,desired,angles,axes[3],look;
	entityState_t *shot=CG_LocalClashShot(ps);
	float range,back,offset,lift,phase,aspect,span;
	int elapsed,i;
	qboolean framed=qfalse;
	VectorCopy(ps->origin,anchor);
	anchor[2]+=ps->viewheight*.65f;
	if(shot){
		BG_EvaluateTrajectory(shot,&shot->pos,cg.time,contact);
		VectorSubtract(contact,anchor,heading);
		range=VectorNormalize(heading);
	} else {
		AngleVectors(ps->viewangles,heading,NULL,NULL);
		VectorMA(anchor,180,heading,contact);
		range=180;
	}
	if(range<1){
		AngleVectors(ps->viewangles,heading,NULL,NULL);
		VectorMA(anchor,1,heading,contact);
		range=1;
	}
	VectorSet(side,-heading[1],heading[0],0);
	if(VectorNormalize(side)<.1f)AngleVectors(ps->viewangles,NULL,side,NULL);

	/* Shoulder, broadside, and rising reverse angle. Position each shot
	 * from the caster/contact separation so long clashes retain both. */
	elapsed=shot && shot->apos.trTime ? cg.time-(shot->apos.trTime-ASC_CLASH_DURATION_MS):0;
	span=range>230?range:230;
	phase=Com_Clamp(0,1,(elapsed-4500)/3300.0f);
	if(elapsed<2000 || elapsed>=8000){back=.76f;offset=.36f;lift=.18f;}
	else if(elapsed<4500){back=.16f;offset=.86f;lift=.25f;}
	else {back=.26f-.22f*phase;offset=-.83f;lift=.31f+.15f*phase;}
	VectorMA(anchor,range*.56f,heading,focus);
	aspect=Com_Clamp(1,16.0f/9.0f,(float)cg.refdef.width/cg.refdef.height);
	for(i=0;i<4;i++){
		VectorMA(focus,-span*back,heading,desired);
		VectorMA(desired,span*(i&1?-offset:offset),side,desired);
		desired[2]+=span*(i<2?lift:lift*.24f);
		ASC_ResolveCameraClip(focus,desired,ps->clientNum,eye);
		VectorSubtract(focus,eye,look);
		if(VectorLengthSquared(look)<1)continue;
		vectoangles(look,angles);
		angles[ROLL]=0;
		AnglesToAxis(angles,axes);
		if(CG_ClashFits(eye,contact,axes,aspect) && CG_ClashFits(eye,anchor,axes,aspect)
			&& CG_ClashCameraVisible(eye,contact,ps->clientNum)
			&& CG_ClashCameraVisible(eye,anchor,ps->clientNum)){
			framed=qtrue;
			break;
		}
	}
	if(!framed){
		/* Blocked wide shots fall back to a view aimed directly at the
		 * beat, using the fighter's side of the clash to avoid walls. */
		VectorMA(anchor,-155,heading,desired);
		VectorMA(desired,58,side,desired);
		desired[2]+=28;
		ASC_ResolveCameraClip(anchor,desired,ps->clientNum,eye);
		if(!CG_ClashCameraVisible(eye,contact,ps->clientNum)){
			VectorMA(contact,-(float)Com_Clamp(44,220,range*.48f),heading,desired);
			ASC_ResolveCameraClip(contact,desired,ps->clientNum,eye);
			if(!CG_ClashCameraVisible(eye,contact,ps->clientNum))VectorCopy(anchor,eye);
		}
		VectorSubtract(contact,eye,look);
		if(VectorLengthSquared(look)<1)VectorCopy(heading,look);
		vectoangles(look,angles);
		angles[ROLL]=0;
	}
	VectorCopy(eye,cg.refdef.vieworg);
	VectorCopy(angles,cg.refdefViewAngles);
	cg.ascendantCameraFov=framed?90:82;
	cg.ascendantActiveCamera=2;
	cg.renderingThirdPerson=qtrue;
	cg.ascendantDirectorCameraInitialized=qfalse;
	cg.ascendantDroneInitialized=qfalse;
}
/* Close orbit around the opponent whose transformation caused this player's
 * temporary lock drop. The server encodes that opponent in existing stats. */
static void CG_TransformOpponentCamera( void ) {
	int targetNum;
	vec3_t focus, anchor, desired, forward, right, look;
	targetNum = cg.predictedPlayerState.stats[stSoarPursuitTarget]
		- ASC_TRANSFORM_CAMERA_BASE - 1;
	if ( targetNum < 0 || targetNum >= MAX_CLIENTS
		|| !cg_entities[targetNum].currentValid ) {
		CG_AscendantDirectorCamera();
		return;
	}
	VectorCopy( cg_entities[targetNum].lerpOrigin, focus );
	focus[2] += cg.predictedPlayerState.viewheight * 0.55f;
	VectorCopy( cg_entities[targetNum].lerpAngles, look );
	look[YAW] += 128.0f + 18.0f * sin( cg.time * 0.0009f );
	look[PITCH] = -4.0f + 5.0f * sin( cg.time * 0.0012f );
	AngleVectors( look, forward, right, NULL );
	VectorCopy( focus, desired );
	VectorMA( desired, 132.0f, forward, desired );
	VectorMA( desired, 16.0f, right, desired );
	desired[2] += 12.0f;
	VectorCopy(cg_entities[targetNum].lerpOrigin,anchor); anchor[2]+=8;
	ASC_ResolveCameraClip(anchor,desired,cg.predictedPlayerState.clientNum,cg.refdef.vieworg);
	VectorSubtract( focus, cg.refdef.vieworg, look );
	vectoangles( look, cg.refdefViewAngles );
	cg.refdefViewAngles[ROLL] = 0;
	cg.ascendantActiveCamera = 4;
	cg.ascendantCameraFov = 48.0f;
	cg.ascendantDroneInitialized = qfalse;
	cg.ascendantDirectorCameraInitialized = qfalse;
}

/* Normal-heavy Z exchanges have their own local two-participant director. */
static void CG_NormalZExchangeCamera(const vec3_t self,const vec3_t other,int targetNum) {
	static ascZShotCamera_t camera;
	vec3_t desired, focus, forward, anchor, look;
	float fov;
	AngleVectors(cg.predictedPlayerState.viewangles,forward,NULL,NULL);
	ASC_ZShotFrame(&camera,cg.time,cg.predictedPlayerState.clientNum,targetNum,
		BG_ZCounterRole(&cg.predictedPlayerState),
		cg.predictedPlayerState.stats[stSoarPursuitTime],self,other,forward,desired,focus,&fov);
	if (cg.refdef.height>0 && (float)cg.refdef.width/cg.refdef.height>16.0f/9.0f)
		ASC_ZShotFit(self,other,focus,fov,(float)cg.refdef.width/cg.refdef.height,desired);
	/* A confirmed Z reversal gets a tighter insert than the initiating heavy.
	 * This is an intentional upper-body crop; world collision still wins. */
	if(cg.predictedPlayerState.stats[stAnimState]==98) {
		VectorSubtract(desired,focus,look);VectorMA(focus,.85f,look,desired);
	}
	VectorCopy(cg.predictedPlayerState.origin,anchor); anchor[2]+=8;
	ASC_ResolveCameraClip(anchor,desired,cg.predictedPlayerState.clientNum,cg.refdef.vieworg);
	/* Feed back the resolved eye for the next cut, never an obstructed wish. */
	VectorCopy(cg.refdef.vieworg,camera.eye);
	/* Tight lens remains the default; only ease it slightly when world
	 * collision forces the eye unusually close to the local body. */
	if (Distance(anchor,cg.refdef.vieworg)<120) fov=Com_Clamp(32,40,fov+6);
	VectorSubtract(focus,cg.refdef.vieworg,look);
	if (VectorLength(look)>0.01f) vectoangles(look,cg.refdefViewAngles);
	cg.refdefViewAngles[ROLL]=0;
	cg.ascendantActiveCamera=4; cg.ascendantCameraFov=fov;
	cg.ascendantDroneInitialized=qfalse; cg.ascendantDirectorCameraInitialized=qfalse;
}

static void CG_ActionLockCamera(void) {
	static ascActionLock_t state;
	vec3_t eye,focus,anchor,look;
	int target=cg.predictedPlayerState.lockedTarget-1;
	ASC_ActionLockFrame(&state,cg.time,cg.predictedPlayerState.clientNum,target,
		cg.predictedPlayerState.origin,cg_entities[target].lerpOrigin,
		AngleNormalize180(cg_lockedAngle.value-320)*.15f,
		cg_lockedPitch.value,cg_lockedRange.value,
		cg_lockedHeight.value,cg_lockedSlide.value,CG_IsSoarCamera(),eye,focus);
	VectorCopy(cg.predictedPlayerState.origin,anchor);anchor[2]+=12;
	ASC_ResolveCameraClip(anchor,eye,cg.predictedPlayerState.clientNum,cg.refdef.vieworg);
	VectorSubtract(focus,cg.refdef.vieworg,look);
	if(VectorLengthSquared(look)>1)vectoangles(look,cg.refdefViewAngles);
	cg.refdefViewAngles[PITCH]=Com_Clamp(-55,55,AngleNormalize180(cg.refdefViewAngles[PITCH]));
	cg.refdefViewAngles[ROLL]=0;cg.ascendantActiveCamera=9;
	cg.ascendantCameraFov=Com_Clamp(35,140,cg_lockedFov.value+state.fovOffset);
}

static void CG_DynamicFreeCamera(const playerState_t *ps) {
	static vec3_t eye,previous;
	static float lens;
	static int lastTime,client;
	vec3_t aim,anchor,forward,right,goal,floorEnd,look;
	trace_t floor;
	float dt, blend, fast, arm;
	qboolean reset;

	dt=Com_Clamp(0,100,cg.time-lastTime);
	reset=!lastTime || client!=ps->clientNum || cg.time<lastTime ||
	      cg.time-lastTime>200 || DistanceSquared(previous,ps->origin)>256*256;
	blend=reset ? 1 : dt/(dt+115);
	VectorCopy(cg.refdefViewAngles,aim);
	aim[PITCH]=Com_Clamp(-80,80,AngleNormalize180(aim[PITCH])+cg_thirdPersonPitch.value);
	aim[YAW]+=cg_thirdPersonAngle.value;
	aim[ROLL]=0;
	AngleVectors(aim,forward,right,NULL);
	fast=(ps->bitFlags & (usingSoar|usingBoost)) ? 1 :
	     Com_Clamp(0,.6f,(cg.xyspeed-250)/750);
	arm=Com_Clamp(15,300,cg_thirdPersonRange.value)+36+fast*65;
	VectorCopy(ps->origin,anchor);
	anchor[2]+=12;
	VectorMA(anchor,-arm,forward,goal);
	VectorMA(goal,Com_Clamp(-150,150,cg_thirdPersonSlide.value),right,goal);
	goal[2]+=18+cg_thirdPersonHeight.value;

	/* Raise an eye near the ground before sweeping the arm from the fighter. */
	VectorCopy(goal,floorEnd);
	floorEnd[2]-=24;
	CG_Trace(&floor,goal,NULL,NULL,floorEnd,ps->clientNum,MASK_CAMERACLIP);
	if(!floor.startsolid && floor.fraction<1 && floor.plane.normal[2]>.55f)
		goal[2]=floor.endpos[2]+24;
	VectorSubtract(goal,eye,look);
	VectorMA(eye,blend,look,eye);
	VectorCopy(ps->origin,previous);
	client=ps->clientNum;lastTime=cg.time;
	ASC_ResolveCameraClip(anchor,eye,ps->clientNum,cg.refdef.vieworg);
	VectorMA(anchor,84,forward,goal);
	VectorSubtract(goal,cg.refdef.vieworg,look);
	if(VectorLengthSquared(look)>1) vectoangles(look,cg.refdefViewAngles);
	cg.refdefViewAngles[PITCH]=Com_Clamp(-80,80,AngleNormalize180(cg.refdefViewAngles[PITCH]));
	cg.refdefViewAngles[ROLL]=0;
	lens+=blend*(Com_Clamp(60,155,cg_thirdPersonFov.value+fast*20)-lens);
	cg.ascendantCameraFov=lens;
	cg.ascendantActiveCamera=12;
}

/* Keep pursuit framing separate from the normal-heavy shot sequence and
 * from configurable Director overrides. */
static void CG_SoarApproachCamera( void ) {
	int targetNum;
	vec3_t pursuer, fugitive, focus, direction, right, desired, look;
	trace_t trace;
	float separation, yaw, phase, blend, back, side, height;
	int shot, next;
	qboolean capture, targetValid;
	static int startTime, lastTime, lastTarget = -1, lastClient = -1, elapsed;
	static vec3_t heading;
	static float backs[4] = { 600, 520, 650, 560 };
	static float sides[4] = { 180, -310, -140, 320 };
	static float heights[4] = { 140, 230, 95, 190 };
	static vec3_t mins = { -6, -6, -6 }, maxs = { 6, 6, 6 };

	targetNum = CG_SoarApproachTargetNum();
	targetValid = targetNum >= 0 && targetNum < MAX_CLIENTS
		&& cg_entities[targetNum].currentValid;
	separation=100.0f;
	if ( !targetValid && !BG_ZCounterRole( &cg.predictedPlayerState ) ) {
		CG_AscendantDirectorCamera();
		return;
	}
	VectorCopy( cg.predictedPlayerState.origin, pursuer );
	pursuer[2] += cg.predictedPlayerState.viewheight * 0.55f;
	if ( targetValid ) {
		VectorCopy( cg_entities[targetNum].lerpOrigin, fugitive );
		fugitive[2] += cg.predictedPlayerState.viewheight * 0.55f;
		VectorSubtract( fugitive, pursuer, direction );
		separation = VectorLength( direction );
		if ( separation > 1.0f ) VectorScale( direction, 1.0f / separation, direction );
		else AngleVectors( cg.predictedPlayerState.viewangles, direction, NULL, NULL );
	} else {
		/* The local fighter remains drawable if an opponent leaves the PVS
		 * during a teleport; do not fall back to an unrelated Director shot. */
		AngleVectors( cg.predictedPlayerState.viewangles, direction, NULL, NULL );
		VectorMA(pursuer,100,direction,fugitive);
	}
	if (BG_ZCounterRole(&cg.predictedPlayerState)) {
		CG_NormalZExchangeCamera(pursuer,fugitive,targetNum);
		return;
	}
	capture = CG_IsSoarCaptureCamera();
	if ( lastTarget != targetNum || lastClient != cg.predictedPlayerState.clientNum
		|| cg.time < lastTime || cg.time - lastTime > 250 ) {
		startTime = cg.time;
		elapsed = 0;
		VectorCopy( direction, heading );
	}
	if ( !capture ) {
		elapsed = cg.time - startTime;
		blend = CG_CameraBlend( 160 );
		VectorScale( heading, 1.0f - blend, heading );
		VectorMA( heading, blend, direction, heading );
		if ( VectorNormalize( heading ) < 0.01f ) VectorCopy( direction, heading );
	}
	/* Keep the local fighter as the subject, and preserve the pursuit shot
	 * through a capture or Z-counter role swap. Neither the teleport nor the
	 * victim's downward launch should spin the camera to the other fighter. */
	VectorCopy( heading, direction );
	lastTime = cg.time;
	lastTarget = targetNum;
	lastClient = cg.predictedPlayerState.clientNum;
	shot = ( elapsed / 2500 ) % 4;
	next = ( shot + 1 ) % 4;
	phase = ( elapsed % 2500 ) / 2500.0f;
	phase = phase * phase * ( 3.0f - 2.0f * phase );
	back = backs[shot] + phase * ( backs[next] - backs[shot] );
	side = sides[shot] + phase * ( sides[next] - sides[shot] );
	height = heights[shot] + phase * ( heights[next] - heights[shot] );
	yaw = atan2( direction[1], direction[0] );
	VectorSet( right, -sin( yaw ), cos( yaw ), 0 );
	/* Keep the pursuing player as the cinematic subject at every distance.
	 * A fixed trailing composition avoids zooming toward a distant opponent. */
	VectorMA( pursuer, 80.0f, direction, focus );
	VectorMA( pursuer, -back, direction, desired );
	VectorMA( desired, side, right, desired );
	desired[2] += height;
	CG_Trace( &trace, pursuer, mins, maxs, desired,
		cg.predictedPlayerState.clientNum, MASK_CAMERACLIP );
	VectorCopy( trace.endpos, cg.refdef.vieworg );
	VectorSubtract( focus, cg.refdef.vieworg, look );
	if ( VectorLength( look ) > 0.01f ) vectoangles( look, cg.refdefViewAngles );
	cg.refdefViewAngles[ROLL] = 0;
	cg.ascendantActiveCamera = 4;
	cg.ascendantCameraFov = 60.0f;
	cg.ascendantDroneInitialized = qfalse;
	cg.ascendantDirectorCameraInitialized = qfalse;
}

/*
===============
CG_AscendantHandleLockCameraTransition

Guarda la vista normal que estaba activa al comenzar el encuentro.
Cuando se pierde el lock-on, primera persona vuelve a primera persona
y tercera persona vuelve a tercera persona. Los modos Director se
consideran temporales y regresan a tercera persona.
===============
*/
static void CG_AscendantHandleLockCameraTransition( void ) {
	int lockedTarget;
	int restoreMode;

	lockedTarget = cg.predictedPlayerState.lockedTarget;
	/* The observed fighter's lock state must never rewrite spectator modes. */
	if ( CG_IsSpectating() ) {
		cg.ascendantLockCameraModeCaptured = qfalse;
		cg.ascendantPreviousLockedTarget = 0;
		return;
	}
	/* A transform cut is part of the current duel, not a user lock-on cancel.
	 * Keep the pre-lock camera mode captured until the server restores the lock. */
	if ( CG_IsTransformOpponentCamera()
		|| BG_ZCounterRole( &cg.predictedPlayerState ) ) return;

	if (
		cg.ascendantPreviousLockedTarget <= 0
		&& lockedTarget > 0
	) {
		cg.ascendantCameraModeBeforeLock =
			(int)Com_Clamp( 0, 2, cg_ascendantCameraMode.integer );

		cg.ascendantLockCameraModeCaptured = qtrue;
	}

	if ( lockedTarget <= 0
		&& cg.ascendantLockCameraModeCaptured
		&& !( cg.predictedPlayerState.pm_flags & PMF_FOLLOW ) ) {
		restoreMode = 1;

		if ( cg.ascendantLockCameraModeCaptured ) {
			restoreMode =
				cg.ascendantCameraModeBeforeLock;
		}

		trap_Cvar_Set(
			"cg_ascendantCameraMode",
			va( "%d", restoreMode )
		);
		trap_Cvar_Update( &cg_ascendantCameraMode );
		trap_Cvar_Set(
			"cg_thirdPerson",
			restoreMode == 0 ? "0" : "1"
		);

		cg.ascendantSpectatorCameraMode = 0;
		/* The regular camera cvars were never changed by lock-on, so they
		 * already contain the exact pre-combat settings. */
		cg.lockonStart = qfalse;
		cameraLastFrame = 0;
		cg.ascendantDirectorCameraInitialized = qfalse;
		cg.ascendantDynamicCameraSwitchTime = 0;
		cg.ascendantDynamicCameraUsesDirector = qfalse;
		cg.ascendantLockCameraModeCaptured = qfalse;

		CG_Printf(
			CG_LocalizedText("CAMERA: %s (LOCK-ON ENDED)\n"),
			restoreMode == 0
				? CG_LocalizedText("FIRST PERSON")
				: CG_LocalizedText( restoreMode == 1 ? "NORMAL" : "CINEMATIC 1" )
		);
	}

	cg.ascendantPreviousLockedTarget = lockedTarget;
}

/*
===============
CG_CalcViewValues

Sets cg.refdef view values
===============
*/
#include "cg_power_camera.inc"
#include "cg_camera_studio.inc"
#include "cg_tier_camera.inc"

#include "cg_lock_transition.inc"
#include "cg_tournament_camera.inc"

/* Blend over the ordinary chase so entry, early contact and timeout all
 * share the same return. Stay behind the fighter and leave room ahead. */
static void CG_AirKickCamera(const playerState_t *ps) {
	static int lastTime, lastClient = -1;
	static float amount;
	static vec3_t kickAngles;
	qboolean active = BG_AirKickActive(ps);
	float blend;
	vec3_t anchor, heading, right, eye, focus, look, orbit, blendedEye, delta;
	int axis;

	ascAirKickLensBlend = 0;
	if (!(cg.renderingThirdPerson && !CG_IsSpectating() && !CG_IsPhotoCamera())
		|| (ps->bitFlags & (isDead|isUnconcious|isCrashed|isTransforming|isStruggling))
		|| (BG_ZCounterRole(ps) && !active)) {
		amount = 0;
		lastTime = cg.time;
		return;
	}
	if (lastClient != ps->clientNum || cg.time < lastTime || cg.time - lastTime > 250) amount = 0;
	if (active) VectorCopy(ps->viewangles,kickAngles);
	amount = Com_Clamp(0,1,amount + Com_Clamp(0,50,cg.time-lastTime)
		* (active ? 1.0f/200.0f : -1.0f/280.0f));
	lastTime = cg.time;
	lastClient = ps->clientNum;
	if (amount <= 0) return;

	blend = amount*amount*(3.0f - 2.0f*amount);
	VectorCopy(ps->origin,anchor);
	anchor[2] += ps->viewheight * 0.60f;
	VectorSet(orbit,Com_Clamp(-24,24,AngleNormalize180(kickAngles[PITCH])),kickAngles[YAW],0);
	AngleVectors(orbit,heading,right,NULL);
	VectorMA(anchor,-112.0f,heading,eye);
	VectorMA(eye,104.0f,right,eye);
	eye[2] += 15;
	VectorMA(anchor,47.0f,heading,focus);
	VectorSubtract(eye,cg.refdef.vieworg,delta);
	VectorMA(cg.refdef.vieworg,blend,delta,blendedEye);
	ASC_ResolveCameraClip(anchor,blendedEye,ps->clientNum,cg.refdef.vieworg);
	VectorSubtract(focus,cg.refdef.vieworg,look);
	if (VectorLengthSquared(look) > 1) {
		vectoangles(look,orbit);
		orbit[ROLL] = 0;
		for (axis = 0; axis < 3; ++axis)
			cg.refdefViewAngles[axis] = LerpAngle(cg.refdefViewAngles[axis],orbit[axis],blend);
	}
	ascAirKickLensBlend = blend;
}

/* Offset the eye in the camera plane. Only the rendering axes orbit the
 * hull. Never feed them back into the pilot's command or view angles. */
void CG_VehicleFraming(const vec3_t center, float pitch, float yaw, float base, vec3_t eye, vec3_t angles) {
    vec3_t forward,right,up;
    float distance=base*Com_Clamp(60,220,cg_vehicleCameraRange.value)*.01f;
    VectorSet(angles,Com_Clamp(-88,88,pitch+Com_Clamp(-60,60,cg_vehicleCameraPitch.value)),
              yaw+Com_Clamp(0,359,cg_vehicleCameraAngle.value),0);
    AngleVectors(angles,forward,right,up);
    VectorMA(center,-distance,forward,eye);
    VectorMA(eye,distance*.01f*Com_Clamp(-35,35,cg_vehicleCameraHeight.value),up,eye);
    VectorMA(eye,distance*.01f*Com_Clamp(-35,35,cg_vehicleCameraSlide.value),right,eye);
}

static void CG_VehicleChase(vec3_t center,float pitch,float yaw,float base,float clearance,int skip) {
    vec3_t angles,end,mins={-12,-12,-12},maxs={12,12,12};
    trace_t hit;
    CG_VehicleFraming(center,pitch,yaw,base,end,angles);
    CG_Trace(&hit,center,mins,maxs,end,skip,MASK_SOLID);
    /* Absolute hull clearance, independent of the selected boom length. */
    if(hit.startsolid || hit.allsolid || Distance(hit.endpos,center)<=clearance)return;
    VectorCopy(angles,cg.refdefViewAngles);
    VectorCopy(hit.endpos,cg.refdef.vieworg);
    cg.renderingThirdPerson=qtrue;
    cg.ascendantActiveCamera=1;
}

/* Use the same interpolated hull as cg_ents, not last frame's lerpOrigin.
 * Exclude only our hull from the camera trace. A short boom inside the hull
 * would put the eye in the machinery, so use the cockpit in tight spaces. */
static void CG_ShuttleView(playerState_t *ps) {
    int i,seat=ps->stats[stVehicleType];
    qboolean pilot=seat>=SHUTTLE_HELM;
    qboolean pod=POD_RIDING(ps);
    qboolean car=SKY_RIDING(ps);
    int index=car?SKY_INDEX(ps):seat-(pod?POD_SEAT:(pilot?SHUTTLE_HELM:SHUTTLE_SEAT));
    vec3_t center;
    qboolean cockpit=cg.shuttleCockpit && !CG_VehiclePreviewActive();
    cg.shuttleSpeed=0;
    cg.renderingThirdPerson=qfalse;
    cg.ascendantActiveCamera=0;
    VectorCopy(ps->viewangles,cg.refdefViewAngles);
    VectorCopy(ps->origin,cg.refdef.vieworg);
    cg.refdef.vieworg[2]+=31;
    for(i=0;i<cg.snap->numEntities;i++){
        entityState_t *b=&cg.snap->entities[i];
        centity_t *cent;
        float frac=0;
        if(b->eType!=ET_GENERAL || b->time2!=(car?SKY_MODEL:pod?POD_MODEL:SHUTTLE_MODEL) || b->otherEntityNum!=index)continue;
        cent=&cg_entities[b->number];
        VectorCopy(b->pos.trBase,center);
        cg.shuttleSpeed=b->angles2[0];
        if(cent->interpolate && cg.nextSnap && cg.nextSnap->serverTime>cg.snap->serverTime){
            int j;
            frac=Com_Clamp(0,1,(float)(cg.time-cg.snap->serverTime)/(cg.nextSnap->serverTime-cg.snap->serverTime));
            for(j=0;j<3;j++)center[j]+=frac*(cent->nextState.pos.trBase[j]-center[j]);
            cg.shuttleSpeed+=frac*(cent->nextState.angles2[0]-cg.shuttleSpeed);
        }
        if(car){
            vec3_t yaw,axis[3];
            int k=SKY_SLOT(ps);
            VectorCopy(b->apos.trBase,yaw);
            if(cent->interpolate)yaw[YAW]=LerpAngle(yaw[YAW],cent->nextState.apos.trBase[YAW],frac);
            AnglesToAxis(yaw,axis);
            VectorMA(center,k<2?6:-40,axis[0],cg.refdef.vieworg);
            VectorMA(cg.refdef.vieworg,(k&1)?-20:20,axis[1],cg.refdef.vieworg);
            cg.refdef.vieworg[2]+=42;
            if(!cockpit){
                center[2]+=21;
                CG_VehicleChase(center,Com_Clamp(-72,82,AngleNormalize180(ps->viewangles[PITCH])+21),
                                ps->viewangles[YAW],308,308*.45f,b->number);
            }
            break;
        }
        if(pod){
            orientation_t eye;
            int k;
            vec3_t axes[3];
            AnglesToAxis(ps->viewangles,axes);
            VectorCopy(center,cg.refdef.vieworg);
            if(trap_R_LerpTag(&eye,cgs.gameModels[b->modelindex],b->frame,b->frame,1,"tag_eye")){
                for(k=0;k<3;k++)VectorMA(cg.refdef.vieworg,eye.origin[k],axes[k],cg.refdef.vieworg);
            }else cg.refdef.vieworg[2]+=19;
            if(!cockpit)CG_VehicleChase(center,Com_Clamp(-83,85,AngleNormalize180(ps->viewangles[PITCH])+8),
                                        ps->viewangles[YAW],265,265*.36f,b->number);
            break;
        }
        if(pilot && !cockpit)CG_VehicleChase(center,Com_Clamp(-65,76,AngleNormalize180(ps->viewangles[PITCH])+15),
                                              ps->viewangles[YAW],4200,4200*.36f,b->number);
        break;
    }
    AnglesToAxis(cg.refdefViewAngles,cg.refdef.viewaxis);
}

static void CG_ShuttleMotor(void) {
    playerState_t *ps=&cg.predictedPlayerState;
    int seat=ps->stats[stVehicleType];
    if(!AIR_RIDING(ps) || seat<SHUTTLE_HELM || CG_IsSpectating()){
        cg.shuttleEngineSeat=0;
        return;
    }
    if(cg.shuttleEngineSeat!=seat || cg.time<cg.shuttleEngineStart){
        cg.shuttleEngineSeat=seat;
        cg.shuttleEngineStart=cg.time;
        if(!cg.shuttleLoopSound){
            cg.shuttleStartSound=trap_S_RegisterSound("sound/vehicles/asc_hover_start.wav",qfalse);
            cg.shuttleLoopSound=trap_S_RegisterSound("sound/vehicles/asc_hover_loop.wav",qfalse);
        }
        if(cg.shuttleStartSound)trap_S_StartLocalSound(cg.shuttleStartSound,CHAN_AUTO);
    }
    if(cg.time-cg.shuttleEngineStart>=1400 && cg.shuttleLoopSound)
        trap_S_AddLoopingSound(ps->clientNum,cg.refdef.vieworg,vec3_origin,cg.shuttleLoopSound);
}

static int CG_CalcViewValues( void ) {
	playerState_t	*ps;
	vec3_t soarDelta;
	qboolean soarNow, soarFlying, soarReturn, soarBlocked;
	float soarBlend;
	float soarProgress;
	int inwater;
	qboolean koDrone,clashCamera,dynamicLock;

	memset( &cg.refdef, 0, sizeof( cg.refdef ) );

	// strings for in game rendering
	// Q_strncpyz( cg.refdef.text[0], "Park Ranger", sizeof(cg.refdef.text[0]) );
	// Q_strncpyz( cg.refdef.text[1], "19", sizeof(cg.refdef.text[1]) );

	// calculate size of 3D view
	CG_CalcVrect();

	ps = &cg.predictedPlayerState;
	koDrone=CG_UpdateKODrone();
	dynamicLock = cg_lockCameraStyle.integer==3 && ps->lockedTarget>0
		&& ps->lockedTarget<=MAX_CLIENTS && ps->timers[tmLockSightLoss]<=0
		&& cg_entities[ps->lockedTarget-1].currentValid && !CG_IsSoarPursuitCamera();
	soarNow = CG_IsFreeSoarChaseCamera() && !dynamicLock;
	soarFlying = CG_IsSoarCamera() && !CG_IsSoarApproachCamera() && !CG_IsSoarCaptureCamera();
	soarReturn = soarBlendWasFlying && !CG_IsSoarCamera() && !dynamicLock;
	soarBlocked = cg.thisFrameTeleport || cg.time < soarBlendStartTime
		|| CG_IsSpectating() || CG_IsPhotoCamera() || koDrone
		|| (ps->pm_flags & PMF_CAPSULE) || (ps->bitFlags & (isTransforming|isDead|isUnconcious));
	if ( soarBlocked || dynamicLock ) {
		soarBlendActive = qfalse;
		soarBlendSampleValid = qfalse;
	} else if ( soarBlendSampleValid && ((soarNow && !soarBlendWasActive) || soarReturn) ) {
		soarBlendReturning = soarReturn;
		VectorCopy( soarBlendLastOffset, soarBlendStartOffset );
		VectorCopy( soarBlendLastAngles, soarBlendStartAngles );
		soarBlendStartFovX = soarBlendLastFovX;
		soarBlendStartFovY = soarBlendLastFovY;
		soarBlendStartTime = cg.time;
		soarBlendActive = qtrue;
	} else if ( !soarNow && !soarBlendReturning ) {
		soarBlendActive = qfalse;
	}
	soarBlendWasActive = soarNow;
	soarBlendWasFlying = soarFlying && !soarBlocked;

    if(AIR_RIDING(ps)){
        CG_ShuttleView(ps);
        return CG_CalcFov();
    }
    if(ps->pm_flags & PMF_CAPSULE) {
        vec3_t end, mins={-5,-5,-5}, maxs={5,5,5};
        trace_t tr;
        cg.renderingThirdPerson=qtrue;
        VectorCopy(ps->origin,cg.refdef.vieworg);cg.refdef.vieworg[2]+=130;
        CG_VehicleFraming(cg.refdef.vieworg,12,ps->stats[stVehicleYaw]*.1f,350,end,cg.refdefViewAngles);
        CG_Trace(&tr,cg.refdef.vieworg,mins,maxs,end,ps->clientNum,MASK_SOLID);
        VectorCopy(tr.endpos,cg.refdef.vieworg);
        AnglesToAxis(cg.refdefViewAngles,cg.refdef.viewaxis);
        return CG_CalcFov();
    }

	cg.ascendantCameraFov = cg_droneSettings[5].value;
	cg.ascendantActiveCamera = cg_ascendantCameraMode.integer == 0 ? 0 : 1;
/*
	if (cg.cameraMode) {
		vec3_t origin, angles;
		if (trap_getCameraInfo(cg.time, &origin, &angles)) {
			VectorCopy(origin, cg.refdef.vieworg);
			angles[ROLL] = 0;
			VectorCopy(angles, cg.refdefViewAngles);
			AnglesToAxis( cg.refdefViewAngles, cg.refdef.viewaxis );
			return CG_CalcFov();
		} else {
			cg.cameraMode = qfalse;
		}
	}
*/
	// intermission view
	if ( ps->pm_type == PM_INTERMISSION ) {
		VectorCopy( ps->origin, cg.refdef.vieworg );
		VectorCopy( ps->viewangles, cg.refdefViewAngles );		
		AnglesToAxis( cg.refdefViewAngles, cg.refdef.viewaxis );
		return CG_CalcFov();
	}

	cg.bobcycle = ( ps->bobCycle & 128 ) >> 7;
	cg.bobfracsin = fabs( sin( ( ps->bobCycle & 127 ) / 127.0 * M_PI ) );
	cg.xyspeed = sqrt( ps->velocity[0] * ps->velocity[0] +
		ps->velocity[1] * ps->velocity[1] );


	VectorCopy( ps->origin, cg.refdef.vieworg );
	VectorCopy( ps->viewangles, cg.refdefViewAngles );
	if ( cg_ascendantCameraMode.integer == 1
		&& !CG_IsSoarPursuitCamera()
		&& ps->lockedTarget <= 0 && !( ps->pm_flags & PMF_FOLLOW ) ) {
		/* The engine supplies the mouse orbit independently of the rendered
		 * chase-camera angles; movement commands adopt the same heading. */
		/* Soar is steered by the live command/player angles. The free-look
		 * cvars intentionally stop updating while soaring, so using them here
		 * would leave the chase camera aimed at the pre-flight heading. */
		if ( !( ps->bitFlags & usingSoar ) ) {
			trap_Cvar_Update( &cg_freeLookYaw );
			trap_Cvar_Update( &cg_freeLookPitch );
			cg.refdefViewAngles[YAW] = cg_freeLookYaw.value;
			cg.refdefViewAngles[PITCH] = cg_freeLookPitch.value;
		}
	}
	
	if (cg_cameraOrbit.integer) {
		if (cg.time > cg.nextOrbitTime) {
			cg.nextOrbitTime = cg.time + cg_cameraOrbitDelay.integer;
			cg_thirdPersonAngle.value += cg_cameraOrbit.value;
		}
	}
	// add error decay
	if ( cg_errorDecay.value > 0 ) {
		int		t;
		float	f;

		t = cg.time - cg.predictedErrorTime;
		f = ( cg_errorDecay.value - t ) / cg_errorDecay.value;
		if ( f > 0 && f < 1 ) {
			VectorMA( cg.refdef.vieworg, f, cg.predictedError, cg.refdef.vieworg );
		} else {
			cg.predictedErrorTime = 0;
		}
	}

	if (CG_TournamentPresentationView()) {
		AnglesToAxis(cg.refdefViewAngles,cg.refdef.viewaxis);
		return CG_CalcFov();
	}

	if ( CG_IsSpectating() && !CG_IsPhotoCamera() ) {
		/* Spectators have their own view pipeline, never the fighter's chase. */
		if ( cg.ascendantSpectatorCameraMode == 3 && ( ps->pm_flags & PMF_FOLLOW ) ) {
			if ( CG_ActiveCameraStyle() == 2 ) CG_OffsetThirdPersonView2();
			else CG_OffsetThirdPersonView();
			cg.ascendantActiveCamera = 1;
			cg.ascendantDirectorCameraInitialized = qfalse;
			cg.ascendantDroneInitialized = qfalse;
		} else if ( cg.ascendantSpectatorCameraMode < 2 && ( ps->pm_flags & PMF_FOLLOW ) ) {
			CG_AscendantDirectorCamera();
		} else {
			CG_AscendantDroneCamera();
		}
	} else if ( CG_IsPhotoCamera() ) {
		/* A free drone has no fighter to orbit: photo mode preserves its shot
		 * and only supplies photo FOV / clean HUD. FOLLOW uses the photo orbit. */
		if ( CG_IsSpectating() && !( ps->pm_flags & PMF_FOLLOW ) )
			CG_AscendantDroneCamera();
		else CG_OffsetPhotoView();
		cg.ascendantActiveCamera = 5;
	} else if ( koDrone ) {
		CG_KODroneCamera();
	} else if ( CG_IsKOCarryCamera() ) {
		CG_KOCarryCamera();
	} else if ( CG_IsTransformOpponentCamera() ) {
		CG_TransformOpponentCamera();
	} else if ( CG_IsSoarApproachCamera() ) {
		CG_SoarApproachCamera();
	} else if ( cg.renderingThirdPerson ) {
		// back away from character
		if (dynamicLock) {
			CG_ActionLockCamera();
		} else if (cg_freeCameraStyle.integer==2 && ps->lockedTarget<=0 &&
		           cg_ascendantCameraMode.integer==1 && !CG_IsSoarCamera() && !CG_IsTransformOpponentCamera()) {
			CG_DynamicFreeCamera(ps);
		} else if ( CG_ActiveCameraStyle() == 2 && !CG_IsGroundedLegacyCamera() ) {
			CG_OffsetThirdPersonView2();
		} else {
			/* Locked styles follow directly; delay style uses the damped chase.
			 * Grounded normal play explicitly uses the legacy framing. */
			CG_OffsetThirdPersonView();
		}
		if (cg.ascendantActiveCamera!=9 && cg.ascendantActiveCamera!=12 &&
		    !cg_cameraMode.integer && !CG_IsGroundedLegacyCamera()
			&& !CG_IsFreeSoarChaseCamera()) {
			vec3_t anchor, resolved;
			VectorCopy(ps->origin,anchor);
			anchor[2]+=8;
			if (ASC_ResolveCameraClip(anchor,cg.refdef.vieworg,ps->clientNum,resolved)) {
				VectorCopy(resolved,cg.refdef.vieworg);

			}
		}
	} else {
		// offset for local bobbing and kicks
		CG_OffsetFirstPersonView();
	}

	/*
	 * Durante un choque de poderes, los participantes abandonan
	 * temporalmente la vista de combate normal y utilizan la cámara
	 * cinematográfica. PMF_FOLLOW excluye expresamente a espectadores:
	 * ellos conservan el modo de cámara que hayan seleccionado.
	 */
	clashCamera=!CG_IsPhotoCamera() && !CG_IsSpectating() && cg_ascendantCameraMode.integer!=0
		&& !(ps->pm_flags&PMF_FOLLOW) && (ps->bitFlags&isStruggling)
		&& !(ps->bitFlags&usingSoar) && !BG_ZCounterRole(ps);
	if ( !clashCamera && !CG_IsSpectating() && !CG_IsPhotoCamera()
		&& !CG_IsKOCarryCamera()
		&& !CG_IsSoarApproachCamera() && !CG_IsSoarCaptureCamera()
		&& !CG_IsTransformOpponentCamera() && !BG_AirKickActive(ps)
		&& cg_ascendantCameraMode.integer == 2
		&& ps->timers[tmTransform] <= 1 ) {
		CG_AscendantDirectorCamera();
	} else if ( !CG_IsSpectating() || CG_IsPhotoCamera() ) {
		cg.ascendantDirectorCameraInitialized =
			qfalse;
	}

#if EARTHQUAKE_SYSTEM	// JUHOX: add earthquakes
	{
		int i;

		for (i = 0; i < MAX_EARTHQUAKES; i++) {
			earthquake_t* quake;

			quake = &cg.earthquakes[i];
			if (!quake->startTime) continue;

			AddEarthquakeTremble(quake);
		}
		AddEarthquakeTremble(NULL);	// additional tremble
	}
#endif

	CG_PowerCamera();
	CG_BlendLockTransition();
	CG_ManualTierCamera();
	if (CG_IsFreeSoarChaseCamera() && cg.renderingThirdPerson && cg.ascendantActiveCamera!=9) {
		vec3_t focus, direction;
		VectorCopy(ps->origin,focus);
		focus[2]+=ps->viewheight+cg_soarCameraHeight.value;
		VectorSubtract(focus,cg.refdef.vieworg,direction);
		if (VectorLengthSquared(direction)>1)
			vectoangles(direction,cg.refdefViewAngles);
	}

	CG_AirKickCamera(ps);
	if(clashCamera)CG_ClashCinematicCamera(ps);
	// position eye reletive to origin
	AnglesToAxis( cg.refdefViewAngles, cg.refdef.viewaxis );

	// JUHOX: offset vieworg for lens flare editor fine move mode
#if MAPLENSFLARES
	/*
	if (
		cgs.editMode == EM_mlf &&
		cg.lfEditor.selectedLFEnt &&
		cg.lfEditor.editMode > LFEEM_none &&
		cg.lfEditor.selectedLFEnt->lock
	) {
		VectorAdd(cg.lfEditor.selectedLFEnt->lock->lerpOrigin, cg.lfEditorMoverOffset, cg.refdef.vieworg);
	}
	*/
	if (
		cgs.editMode == EM_mlf &&
		cg.lfEditor.selectedLFEnt &&
		cg.lfEditor.editMode > LFEEM_none &&
		cg.lfEditor.moveMode == LFEMM_fine
	) {
		vec3_t cursor;

		CG_LFEntOrigin(cg.lfEditor.selectedLFEnt, cursor);
		if (cg.lfEditor.editMode == LFEEM_pos) {
			VectorAdd(cg.refdef.vieworg, cg.lfEditor.fmm_offset, cursor);
			CG_SetLFEntOrigin(cg.lfEditor.selectedLFEnt, cursor);
		}
		VectorMA(cursor, -cg.lfEditor.fmm_distance, cg.refdef.viewaxis[0], cg.refdef.vieworg);
	}
#endif

	if ( cg.hyperspace ) {
		cg.refdef.rdflags |= RDF_NOWORLDMODEL | RDF_HYPERSPACE;
	}

	// Blend from the pose actually displayed when starting or leaving SOAR.
	inwater = CG_CalcFov();
	if ( soarBlendActive ) {
		soarProgress = ( cg.time - soarBlendStartTime )
			/ (float)ASC_SOAR_CAMERA_BLEND_MS;
		if ( soarProgress >= 1.0f ) {
			soarBlendActive = qfalse;
		} else {
			if ( soarProgress < 0.0f ) soarProgress = 0.0f;
			/* Smoothstep has zero velocity at both ends of the camera move. */
			soarBlend = soarProgress * soarProgress * ( 3.0f - 2.0f * soarProgress );
			/* Blend offsets in the moving fighter's frame. A stationary world
             * anchor left the aura hundreds of units behind the camera target. */
            VectorSubtract( cg.refdef.vieworg, ps->origin, soarDelta );
            VectorSubtract( soarDelta, soarBlendStartOffset, soarDelta );
            VectorMA( soarBlendStartOffset, soarBlend, soarDelta, cg.refdef.vieworg );
            VectorAdd( ps->origin, cg.refdef.vieworg, cg.refdef.vieworg );
			if ( soarBlendReturning && cg.renderingThirdPerson && !cg_cameraMode.integer ) {
				vec3_t anchor, resolved;
				VectorCopy(ps->origin,anchor);
				anchor[2]+=ps->viewheight;
				if(ASC_ResolveCameraClip(anchor,cg.refdef.vieworg,ps->clientNum,resolved))
					VectorCopy(resolved,cg.refdef.vieworg);
			}
			{
				int axis;
				for ( axis = 0; axis < 3; axis++ ) {
					cg.refdefViewAngles[axis] = soarBlendStartAngles[axis]
						+ soarBlend * AngleSubtract( cg.refdefViewAngles[axis],
							soarBlendStartAngles[axis] );
				}
			}
			cg.refdef.fov_x = soarBlendStartFovX
				+ soarBlend * ( cg.refdef.fov_x - soarBlendStartFovX );
			cg.refdef.fov_y = soarBlendStartFovY
				+ soarBlend * ( cg.refdef.fov_y - soarBlendStartFovY );
			AnglesToAxis( cg.refdefViewAngles, cg.refdef.viewaxis );
		}
	}
	if (cg.ascendantActiveCamera!=9 && (ps->bitFlags&usingSoar) && ps->lockedTarget>0 && ps->lockedTarget<=MAX_CLIENTS
		&& ps->timers[tmLockSightLoss]<=0 && !CG_IsSoarCaptureCamera() && !CG_IsSoarApproachCamera()
		&& !CG_IsTransformOpponentCamera() && cg_entities[ps->lockedTarget-1].currentValid) {
		vec3_t look;
		VectorSubtract(cg_entities[ps->lockedTarget-1].lerpOrigin,cg.refdef.vieworg,look);
		if(VectorLengthSquared(look)>1) {
			vectoangles(look,cg.refdefViewAngles);
			cg.refdefViewAngles[ROLL]=0;
			AnglesToAxis(cg.refdefViewAngles,cg.refdef.viewaxis);
		}
	}
    if(ps->lockedTarget>0 && !ps->timers[tmLockSightLoss] && !CG_IsPhotoCamera() && !CG_IsSpectating()){
        int i;
        for(i=0;i<cg.snap->numEntities;i++){
            entityState_t *body=&cg.snap->entities[i];
            if(body->eType==ET_GENERAL && (body->time2==SHUTTLE_MODEL || body->time2==POD_MODEL || body->time2==SKY_MODEL) &&
               body->otherEntityNum2==ps->lockedTarget && body->angles2[1]>0){
                vec3_t aim;
                VectorSubtract(cg_entities[body->number].lerpOrigin,cg.refdef.vieworg,aim);
                if(VectorLengthSquared(aim)>1){
                    vectoangles(aim,cg.refdefViewAngles);
                    AnglesToAxis(cg.refdefViewAngles,cg.refdef.viewaxis);
                }
                break;
            }
        }
    }
	VectorSubtract( cg.refdef.vieworg, ps->origin, soarBlendLastOffset );
	VectorCopy( cg.refdefViewAngles, soarBlendLastAngles );
	soarBlendLastFovX = cg.refdef.fov_x;
	soarBlendLastFovY = cg.refdef.fov_y;
	soarBlendSampleValid = qtrue;
	return inwater;
}


/*
=====================
CG_PowerupTimerSounds
=====================
*/
static void CG_PowerupTimerSounds( void ) {
	int		i;
	int		t;

	// powerup timers going away
	for ( i = 0 ; i < MAX_POWERUPS ; i++ ) {
		t = cg.snap->ps.powerups[i];
		if ( t <= cg.time ) {
			continue;
		}
		if ( t - cg.time >= POWERUP_BLINKS * POWERUP_BLINK_TIME ) {
			continue;
		}
		if ( ( t - cg.time ) / POWERUP_BLINK_TIME != ( t - cg.oldTime ) / POWERUP_BLINK_TIME ) {
			trap_S_StartSound( NULL, cg.snap->ps.clientNum, CHAN_ITEM, cgs.media.wearOffSound );
		}
	}
}

/*
=====================
CG_AddBufferedSound
=====================
*/
void CG_AddBufferedSound( sfxHandle_t sfx ) {
	if ( !sfx )
		return;
	cg.soundBuffer[cg.soundBufferIn] = sfx;
	cg.soundBufferIn = (cg.soundBufferIn + 1) % MAX_SOUNDBUFFER;
	if (cg.soundBufferIn == cg.soundBufferOut) {
		cg.soundBufferOut++;
	}
}

/*
=====================
CG_PlayBufferedSounds
=====================
*/
static void CG_PlayBufferedSounds( void ) {
	if ( cg.soundTime < cg.time ) {
		if (cg.soundBufferOut != cg.soundBufferIn && cg.soundBuffer[cg.soundBufferOut]) {
			trap_S_StartLocalSound(cg.soundBuffer[cg.soundBufferOut], CHAN_ANNOUNCER);
			cg.soundBuffer[cg.soundBufferOut] = 0;
			cg.soundBufferOut = (cg.soundBufferOut + 1) % MAX_SOUNDBUFFER;
			cg.soundTime = cg.time + 750;
		}
	}
}


/*
===============
JUHOX: CG_DrawMapLensFlare
===============
*/
#if MAPLENSFLARES
static void CG_DrawMapLensFlare(
	const lensFlare_t* lf,
	float distance,
	vec3_t center, vec3_t dir, vec3_t angles,
	float alpha, float visibleLight
) {
	refEntity_t ent;
	float radius;

	memset(&ent, 0, sizeof(ent));

	radius = lf->size;

	switch (lf->mode) {
	case LFM_reflexion:
		alpha *= 0.2 * lf->rgba[3];

		radius *= cg.refdef.fov_x / 90;	// lens flares do not change size through zooming
		//alpha /= radius;
		break;
	case LFM_glare:
		alpha *= 0.14 * lf->rgba[3];
		radius *= visibleLight * 1000000.0 / Square(distance);
		break;
	case LFM_star:
		/*
		alpha *= lf->rgba[3];
		radius *= 40000.0 / (distance * sqrt(distance) * sqrt(sqrt(sqrt(distance))));

		radius *= cg.refdef.fov_x / 90;	// lens flares do not change size through zooming
		alpha /= radius;
		*/
		alpha *= lf->rgba[3];
		radius *= visibleLight * 40000.0 / (distance * sqrt(distance) * sqrt(sqrt(sqrt(distance))));
		break;
	}

	alpha *= visibleLight;
	if (alpha > 255) alpha = 255;

	ent.reType = RT_SPRITE;
	ent.customShader = lf->shader;
	ent.shaderRGBA[0] = lf->rgba[0];
	ent.shaderRGBA[1] = lf->rgba[1];
	ent.shaderRGBA[2] = lf->rgba[2];
	ent.shaderRGBA[3] = alpha;
	ent.radius = radius;

	ent.rotation =
		lf->rotationOffset +
		lf->rotationYawFactor * angles[YAW] +
		lf->rotationPitchFactor * angles[PITCH] +
		lf->rotationRollFactor * angles[ROLL];

	VectorMA(center, lf->pos, dir, ent.origin);
	trap_R_AddRefEntityToScene(&ent);
}
#endif

/*
=====================
JUHOX: CG_AddLensFlareMarker
=====================
*/
#if MAPLENSFLARES
static void CG_AddLensFlareMarker(int lfe) {
	const lensFlareEntity_t* lfent;
	float radius;
	refEntity_t ent;
	vec3_t origin;

	lfent = &cgs.lensFlareEntities[lfe];
	
	memset(&ent, 0, sizeof(ent));
	ent.reType = RT_MODEL;
	ent.hModel = trap_R_RegisterModel("models/powerups/plHealth/small_sphere.md3");
	ent.customShader = trap_R_RegisterShader("lfeditorcursor");
	radius = lfent->radius;
	ent.shaderRGBA[0] = 0x00;
	ent.shaderRGBA[1] = 0x80;
	ent.shaderRGBA[2] = 0x00;
	if (lfent->angle >= 0) {
		ent.shaderRGBA[0] = 0x00;
		ent.shaderRGBA[1] = 0x00;
		ent.shaderRGBA[2] = 0x80;
	}
	if (
		!cg.lfEditor.selectedLFEnt &&
		lfe == cg.lfEditor.markedLFEnt
	) {
		int c;

		c = 0x40 * (1 + sin(0.01 * cg.time));
		ent.shaderRGBA[0] += c;
		ent.shaderRGBA[1] += c;
		ent.shaderRGBA[2] += c;
	}
	else if (cg.lfEditor.selectedLFEnt == lfent) {
		ent.shaderRGBA[0] = 0xff;
		ent.shaderRGBA[1] >>= 1;
		ent.shaderRGBA[2] >>= 1;
		if (cg.lfEditor.editMode == LFEEM_radius) {
			radius = cg.lfEditor.selectedLFEnt->lightRadius;
		}
		else if (cg.lfEditor.cursorSize == LFECS_small) {
			radius = 2;
		}
		else if (cg.lfEditor.cursorSize == LFECS_lightRadius) {
			radius = cg.lfEditor.selectedLFEnt->lightRadius;
		}
		else {
			radius = cg.lfEditor.selectedLFEnt->radius;
		}
	}
	CG_LFEntOrigin(lfent, origin);
	VectorCopy(origin, ent.origin);

	ent.origin[2] -= 0.5 * radius;

	ent.axis[0][0] = 0.1 * radius;
	ent.axis[1][1] = 0.1 * radius;
	ent.axis[2][2] = 0.1 * radius;
	ent.nonNormalizedAxes = qtrue;
	trap_R_AddRefEntityToScene(&ent);

	if (lfent->angle >= 0) {
		float len;
		vec3_t end;

		len = 2 * lfent->radius + 10;
		VectorMA(origin, len, lfent->dir, end);
		CG_Draw3DLine(origin, end, trap_R_RegisterShader("dischargeFlash"));

		if (lfent->angle < 70) {
			float size;
			vec3_t right, up;
			vec3_t p1, p2;

			size = len * tan(DEG2RAD(lfent->angle));
			MakeNormalVectors(lfent->dir, right, up);

			VectorMA(end, size, right, p1);
			VectorMA(end, -size, right, p2);
			CG_Draw3DLine(p1, p2, trap_R_RegisterShader("dischargeFlash"));

			VectorMA(end, size, up, p1);
			VectorMA(end, -size, up, p2);
			CG_Draw3DLine(p1, p2, trap_R_RegisterShader("dischargeFlash"));
		}
	}
}
#endif

/*
=====================
JUHOX: CG_IsLFVisible
=====================
*/
#if MAPLENSFLARES
static qboolean CG_IsLFVisible(const vec3_t origin, const vec3_t pos, float lfradius) {
	trace_t trace;

	CG_SmoothTrace(&trace, cg.refdef.vieworg, NULL, NULL, pos, cg.snap->ps.clientNum, MASK_OPAQUE|CONTENTS_BODY);
	//return (1.0 - trace.fraction) * distance <= lfradius;
	return Distance(trace.endpos, origin) <= lfradius;
}
#endif

/*
=====================
JUHOX: CG_ComputeVisibleLightSample
=====================
*/
#if MAPLENSFLARES
#define NUMVISSAMPLES 50
static float CG_ComputeVisibleLightSample(
	lensFlareEntity_t* lfent,
	const vec3_t origin,		// redundant, but we have this already
	float distance,				// ditto
	vec3_t visOrigin,
	int quality
) {
	/*
	static const float angleTab[48] = {
		0, 45, 90, 135, 180, 225, 270, 315,
		7.5, 15, 22.5, 30, 37.5, 52.5, 60, 67.5,
		75, 82.5, 97.5, 105, 112.5, 120, 127.5, 142.5,
		150, 157.5, 165, 172.5, 187.5, 195, 202.5, 210,
		217.5, 232.5, 240, 247.5, 255, 262.5, 277.5, 285,
		292.5, 300, 307.5, 322.5, 330, 337.5, 345, 352.5
	};
	*/
	vec3_t vx, vy;
	int visCount;
	int i;

	if (lfent->lightRadius <= 1 || quality < 2) {
		VectorCopy(origin, visOrigin);
		return CG_IsLFVisible(origin, origin, lfent->radius);
	}

	visCount = 0;
	for (i = 0; i < 8; i++) {
		vec3_t corner;

		VectorCopy(origin, corner);
		corner[0] += i&1? lfent->lightRadius : -lfent->lightRadius;
		corner[1] += i&2? lfent->lightRadius : -lfent->lightRadius;
		corner[2] += i&4? lfent->lightRadius : -lfent->lightRadius;
		if (!CG_IsLFVisible(origin, corner, 1.8 * lfent->radius)) continue;	// 1.8 = rough approx. of sqrt(3)
		visCount++;
	}
	if (visCount == 0) {
		VectorClear(visOrigin);
		return 0;
	}
	else if (visCount == 8) {
		VectorCopy(origin, visOrigin);
		return 1;
	}

	{
		vec3_t vz;

		VectorSubtract(origin, cg.refdef.vieworg, vz);
		VectorNormalize(vz);
		CrossProduct(vz, axisDefault[2], vx);
		VectorNormalize(vx);
		CrossProduct(vz, vx, vy);
		// NOTE: the handedness of (vx, vy, vz) is not important
	}
	
	visCount = 0;
	VectorClear(visOrigin);
	//offset = 45 * random();
	for (i = 0; i < NUMVISSAMPLES; i++) {
		vec3_t end;

		VectorCopy(origin, end);
		{
			float angle;
			float radius;
			float x, y;

			/*
			if (i == 8) {
				if (visCount <= 0) return 0;
				if (visCount >= 8) {
					VectorCopy(origin, visOrigin);
					return 1;
				}
			}
			*/
			/*
			angle = (M_PI/180) * (angleTab[i] + offset);
			x = 0.95 * lfent->lightRadius * cos(angle);
			y = 0.95 * lfent->lightRadius * sin(angle);
			*/
			angle = (2*M_PI) * /*random()*/i / (float)NUMVISSAMPLES;
			radius = 0.95 * lfent->lightRadius * sqrt(random());

			x = radius * cos(angle);
			y = radius * sin(angle);

			VectorMA(end, x, vx, end);
			VectorMA(end, y, vy, end);
		}

		if (!CG_IsLFVisible(origin, end, lfent->radius)) continue;

		VectorAdd(visOrigin, end, visOrigin);
		visCount++;
	}

	if (visCount > 0) {
		_VectorScale(visOrigin, 1.0 / visCount, visOrigin);
	}

	return (float)visCount / (float)NUMVISSAMPLES;
}
#endif

/*
=====================
JUHOX: CG_SetVisibleLightSample
=====================
*/
#if MAPLENSFLARES
static void CG_SetVisibleLightSample(lensFlareEntity_t* lfent, float visibleLight, const vec3_t visibleOrigin) {
	vec3_t vorg;

	lfent->lib[lfent->libPos].light = visibleLight;
	VectorCopy(visibleOrigin, vorg);
#if ESCAPE_MODE
	if (cgs.gametype == GT_EFH) {
		vorg[0] += cg.currentReferenceX;
		vorg[1] += cg.currentReferenceY;
		vorg[2] += cg.currentReferenceZ;
	}
#endif
	VectorCopy(vorg, lfent->lib[lfent->libPos].origin);
	lfent->libPos++;
	if (lfent->libPos >= LIGHT_INTEGRATION_BUFFER_SIZE) {
		lfent->libPos = 0;
	}
	lfent->libNumEntries++;
}
#endif

/*
=====================
JUHOX: CG_GetVisibleLight
=====================
*/
#if MAPLENSFLARES
static float CG_GetVisibleLight(lensFlareEntity_t* lfent, vec3_t visibleOrigin) {
	int maxLibEntries;
	int i;
	float visLight;
	vec3_t visOrigin;
	int numVisPoints;

	if (lfent->lightRadius < 1) {
		maxLibEntries = 1;
	}
	else if (cg.viewMovement > 1 || lfent->lock) {
		maxLibEntries = LIGHT_INTEGRATION_BUFFER_SIZE / 2;
	}
	else {
		maxLibEntries = LIGHT_INTEGRATION_BUFFER_SIZE;
	}

	if (lfent->libNumEntries > maxLibEntries) {
		lfent->libNumEntries = maxLibEntries;
	}

	visLight = 0;
	VectorClear(visOrigin);
	numVisPoints = 0;
	for (i = 1; i <= lfent->libNumEntries; i++) {
		const lightSample_t* sample;

		sample = &lfent->lib[(lfent->libPos - i) & (LIGHT_INTEGRATION_BUFFER_SIZE - 1)];
		if (sample->light > 0) {
			vec3_t sorg;

			visLight += sample->light;
			VectorCopy(sample->origin, sorg);
#if ESCAPE_MODE
			if (cgs.gametype == GT_EFH) {
				sorg[0] -= cg.currentReferenceX;
				sorg[1] -= cg.currentReferenceY;
				sorg[2] -= cg.currentReferenceZ;
			}
#endif
			VectorAdd(visOrigin, sorg, visOrigin);
			numVisPoints++;
		}
	}
	if (lfent->libNumEntries > 0) visLight /= lfent->libNumEntries;
	if (numVisPoints > 0) {
		VectorScale(visOrigin, 1.0 / numVisPoints, visibleOrigin);
	}
	else {
		VectorCopy(visOrigin, visibleOrigin);
	}
	return visLight;
}
#endif

/*
=====================
JUHOX: CG_AddLensFlare
=====================
*/
#if MAPLENSFLARES
#define SPRITE_DISTANCE 8
void CG_AddLensFlare(lensFlareEntity_t* lfent, int quality) {
	const lensFlareEffect_t* lfeff;
	vec3_t origin;
	float distanceSqr;
	float distance;
	vec3_t dir;
	vec3_t angles;
	float cosViewAngle;
	float viewAngle;
	float angleToLightSource;
	vec3_t virtualOrigin;
	vec3_t visibleOrigin;
	float visibleLight;
	float alpha;
	vec3_t center;
	int j;

	lfeff = lfent->lfeff;
	if (!lfeff) return;

	CG_LFEntOrigin(lfent, origin);

	distanceSqr = DistanceSquared(origin, cg.refdef.vieworg);
	if (lfeff->range > 0 && distanceSqr >= lfeff->rangeSqr) {
		SkipLF:
		lfent->libNumEntries = 0;
		return;
	}
	if (distanceSqr < Square(16)) goto SkipLF;

	VectorSubtract(origin, cg.refdef.vieworg, dir);

	distance = VectorNormalize(dir);
	cosViewAngle = DotProduct(dir, cg.refdef.viewaxis[0]);
	viewAngle = acos(cosViewAngle) * (180.0 / M_PI);
	if (viewAngle >= 89.99) goto SkipLF;

	// for spotlights
	angleToLightSource = acos(-DotProduct(dir, lfent->dir)) * (180.0 / M_PI);
	if (angleToLightSource > lfent->maxVisAngle) goto SkipLF;

	if (
		cg.numFramesWithoutViewMovement <= LIGHT_INTEGRATION_BUFFER_SIZE ||
		lfent->lock ||
		lfent->libNumEntries <= 0
	) {
		float vls;

		vls = CG_ComputeVisibleLightSample(lfent, origin, distance, visibleOrigin, quality);
		CG_SetVisibleLightSample(lfent, vls, visibleOrigin);
	}

	VectorCopy(origin, visibleOrigin);
	visibleLight = CG_GetVisibleLight(lfent, visibleOrigin);
	if (visibleLight <= 0) return;

	VectorSubtract(visibleOrigin, cg.refdef.vieworg, dir);
	VectorNormalize(dir);
	vectoangles(dir, angles);
	angles[YAW] = AngleSubtract(angles[YAW], cg.predictedPlayerState.viewangles[YAW]);
	angles[PITCH] = AngleSubtract(angles[PITCH], cg.predictedPlayerState.viewangles[PITCH]);

	VectorMA(cg.refdef.vieworg, SPRITE_DISTANCE / cosViewAngle, dir, virtualOrigin);
	if (lfeff->range < 0) {
		alpha = -lfeff->range / distance;
	}
	else {
		alpha = 1.0 - distance / lfeff->range;
	}

	if (viewAngle > 0.5 * cg.refdef.fov_x) {
		alpha *= 1.0 - (viewAngle - 0.5 * cg.refdef.fov_x) / (90 - 0.5 * cg.refdef.fov_x);
	}

	VectorMA(cg.refdef.vieworg, SPRITE_DISTANCE, cg.refdef.viewaxis[0], center);
	VectorSubtract(virtualOrigin, center, dir);
	
	{
		vec3_t v;

		VectorRotate(dir, cg.refdef.viewaxis, v);
		angles[ROLL] = 90.0 - atan2(v[2], v[1]) * (180.0/M_PI);
	}

	for (j = 0; j < lfeff->numLensFlares; j++) {
		float a;
		float vl;
		const lensFlare_t* lf;

		a = alpha;
		vl = visibleLight;
		lf = &lfeff->lensFlares[j];
		if (lfent->angle >= 0) {
			float innerAngle;
			
			innerAngle = lfent->angle * lf->entityAngleFactor;
			if (angleToLightSource > innerAngle) {
				float fadeAngle;

				fadeAngle = lfeff->fadeAngle * lf->fadeAngleFactor;
				if (fadeAngle < 0.1) continue;
				if (angleToLightSource >= innerAngle + fadeAngle) continue;

				vl *= 1.0 - (angleToLightSource - innerAngle) / fadeAngle;
			}
		}
		if (lf->intensityThreshold > 0) {
			float threshold;
			float intensity;

			threshold = lf->intensityThreshold;
			intensity = a * vl;
			if (intensity < threshold) continue;
			intensity -= threshold;
			if (lfeff->range >= 0) intensity /= 1 - threshold;
			a = intensity / vl;
		}
		CG_DrawMapLensFlare(lf, distance, center, dir, angles, a, vl);
	}
}
#endif

/*
=====================
JUHOX: CG_AddMapLensFlares
=====================
*/
#if MAPLENSFLARES
#define SPRITE_DISTANCE 8
static void CG_AddMapLensFlares(void) {
	int i;

	cg.viewMovement = Distance(cg.refdef.vieworg, cg.lastViewOrigin);
	if (cg.viewMovement > 0) {
		cg.numFramesWithoutViewMovement = 0;
	}
	else {
		cg.numFramesWithoutViewMovement++;
	}

	if (cgs.editMode == EM_mlf) {
		if (cg.lfEditor.drawMode == LFEDM_none) {
			if (!cg.lfEditor.selectedLFEnt && cg.lfEditor.markedLFEnt >= 0) {
				CG_AddLensFlareMarker(cg.lfEditor.markedLFEnt);
			}
			return;
		}
		if (cg.lfEditor.drawMode == LFEDM_marks) {
			int selectedLFEntNum;

			selectedLFEntNum = cg.lfEditor.selectedLFEnt - cgs.lensFlareEntities;
			for (i = 0; i < cgs.numLensFlareEntities; i++) {
				if (i == selectedLFEntNum) continue;

				CG_AddLensFlareMarker(i);
			}
			return;
		}
	}
	else if (
		!cg_lensFlare.integer ||
		(
			!cg_mapFlare.integer &&
			!cg_sunFlare.integer
		)
	) {
		return;
	}

//	if (cg.viewMode == VIEW_scanner) return;
	if (cg.clientFrame < 5) return;

	for (i = -1; i < cgs.numLensFlareEntities; i++) {
		lensFlareEntity_t* lfent;
		const lensFlareEffect_t* lfeff;
		vec3_t origin;
		int quality;
		float distanceSqr;
		float distance;
		vec3_t dir;
		vec3_t angles;
		float cosViewAngle;
		float viewAngle;
		float angleToLightSource;
		vec3_t virtualOrigin;
		vec3_t visibleOrigin;
		float visibleLight;
		float alpha;
		vec3_t center;
		int j;

		if (i < 0) {
			if (!cg_sunFlare.integer && cgs.editMode != EM_mlf) continue;

			lfent = &cgs.sunFlare;
			lfeff = lfent->lfeff;
			if (!lfeff) continue;

			VectorAdd(lfent->origin, cg.refdef.vieworg, origin);

			quality = cg_sunFlare.integer;
		}
		else {
			if (!cg_mapFlare.integer && cgs.editMode != EM_mlf) continue;

			lfent = &cgs.lensFlareEntities[i];
			lfeff = lfent->lfeff;
			if (!lfeff) continue;

			/*
			if (cgs.editMode == EM_mlf && !cg.lfEditor.selectedLFEnt && cg.lfEditor.markedLFEnt == i) {
				CG_AddLensFlareMarker(i);
			}
			*/

			CG_LFEntOrigin(lfent, origin);

			quality = cg_mapFlare.integer;
		}

		distanceSqr = DistanceSquared(origin, cg.refdef.vieworg);
		if (lfeff->range > 0 && distanceSqr >= lfeff->rangeSqr) {
			SkipLF:
			lfent->libNumEntries = 0;
			continue;
		}
		if (distanceSqr < Square(16)) goto SkipLF;

		VectorSubtract(origin, cg.refdef.vieworg, dir);

		distance = VectorNormalize(dir);
		cosViewAngle = DotProduct(dir, cg.refdef.viewaxis[0]);
		viewAngle = acos(cosViewAngle) * (180.0 / M_PI);
		if (viewAngle >= 89.99) goto SkipLF;

		// for spotlights
		angleToLightSource = acos(-DotProduct(dir, lfent->dir)) * (180.0 / M_PI);
		if (angleToLightSource > lfent->maxVisAngle) goto SkipLF;

		if (
			cg.numFramesWithoutViewMovement <= LIGHT_INTEGRATION_BUFFER_SIZE ||
			lfent->lock ||
			lfent->libNumEntries <= 0
		) {
			float vls;

			vls = CG_ComputeVisibleLightSample(lfent, origin, distance, visibleOrigin, quality);
			CG_SetVisibleLightSample(lfent, vls, visibleOrigin);
		}

		VectorCopy(origin, visibleOrigin);
		visibleLight = CG_GetVisibleLight(lfent, visibleOrigin);
		if (visibleLight <= 0) continue;

		VectorSubtract(visibleOrigin, cg.refdef.vieworg, dir);
		VectorNormalize(dir);
		vectoangles(dir, angles);
		angles[YAW] = AngleSubtract(angles[YAW], cg.predictedPlayerState.viewangles[YAW]);
		angles[PITCH] = AngleSubtract(angles[PITCH], cg.predictedPlayerState.viewangles[PITCH]);

		VectorMA(cg.refdef.vieworg, SPRITE_DISTANCE / cosViewAngle, dir, virtualOrigin);
		if (lfeff->range < 0) {
			alpha = -lfeff->range / distance;
		}
		else {
			alpha = 1.0 - distance / lfeff->range;
		}

		/*
		if (fabs(angles[YAW]) > 0.5 * cg.refdef.fov_x) {
			alpha *= 1.0 - (fabs(angles[YAW]) - 0.5 * cg.refdef.fov_x) / (90 - 0.5 * cg.refdef.fov_x);
		}
		if (fabs(angles[PITCH]) > 0.5 * cg.refdef.fov_y) {
			alpha *= 1.0 - (fabs(angles[PITCH]) - 0.5 * cg.refdef.fov_y) / (90 - 0.5 * cg.refdef.fov_y);
		}
		*/
		if (viewAngle > 0.5 * cg.refdef.fov_x) {
			alpha *= 1.0 - (viewAngle - 0.5 * cg.refdef.fov_x) / (90 - 0.5 * cg.refdef.fov_x);
		}

		VectorMA(cg.refdef.vieworg, SPRITE_DISTANCE, cg.refdef.viewaxis[0], center);
		VectorSubtract(virtualOrigin, center, dir);
		
		{
			vec3_t v;

			VectorRotate(dir, cg.refdef.viewaxis, v);
			angles[ROLL] = 90.0 - atan2(v[2], v[1]) * (180.0/M_PI);
		}

		for (j = 0; j < lfeff->numLensFlares; j++) {
			float a;
			float vl;
			const lensFlare_t* lf;

			a = alpha;
			vl = visibleLight;
			lf = &lfeff->lensFlares[j];
			if (lfent->angle >= 0) {
				float innerAngle;
				
				innerAngle = lfent->angle * lf->entityAngleFactor;
				if (angleToLightSource > innerAngle) {
					float fadeAngle;

					fadeAngle = lfeff->fadeAngle * lf->fadeAngleFactor;
					if (fadeAngle < 0.1) continue;
					if (angleToLightSource >= innerAngle + fadeAngle) continue;

					vl *= 1.0 - (angleToLightSource - innerAngle) / fadeAngle;
				}
			}
			if (lf->intensityThreshold > 0) {
				float threshold;
				float intensity;

				threshold = lf->intensityThreshold;
				intensity = a * vl;
				if (intensity < threshold) continue;
				intensity -= threshold;
				if (lfeff->range >= 0) intensity /= 1 - threshold;
				a = intensity / vl;
			}
			CG_DrawMapLensFlare(lf, distance, center, dir, angles, a, vl);
		}
	}

	VectorCopy(cg.refdef.vieworg, cg.lastViewOrigin);
}
#endif

/*
=====================
JUHOX: CG_AddLFEditorCursor
=====================
*/
#if MAPLENSFLARES
void CG_AddLFEditorCursor(void) {
	trace_t trace;
	vec3_t end;
	refEntity_t ent;

	if (cgs.editMode != EM_mlf) return;

	cg.lfEditor.markedLFEnt = -1;
	if (!cg.lfEditor.selectedLFEnt) {
		int i;
		float lowestWeight;

		lowestWeight = 10000000.0;
		for (i = 0; i < cgs.numLensFlareEntities; i++) {
			const lensFlareEntity_t* lfent;
			vec3_t origin;
			vec3_t dir;
			float distance;
			float alpha;
			float weight;

			lfent = &cgs.lensFlareEntities[i];
			if (!lfent->lfeff) continue;

			CG_LFEntOrigin(lfent, origin);
			VectorSubtract(origin, cg.refdef.vieworg, dir);
			distance = VectorNormalize(dir);
			if (distance > 2000) continue;

			alpha = acos(DotProduct(dir, cg.refdef.viewaxis[0])) * (180.0 / M_PI);
			if (alpha > 10.0) continue;

			weight = alpha * distance;
			if (weight >= lowestWeight) continue;

			/* NOTE: with this trace enabled one would not be able to select entities within solids
			CG_SmoothTrace(&trace, cg.refdef.vieworg, NULL, NULL, origin, -1, MASK_SOLID);
			if (trace.fraction < 1.0) continue;
			*/

			lowestWeight = weight;
			cg.lfEditor.markedLFEnt = i;
		}
		return;
	}

	if (cg.lfEditor.editMode == LFEEM_pos) {
		if (cg.lfEditor.moveMode == LFEMM_coarse) {
			vec3_t cursor;

			VectorMA(cg.refdef.vieworg, 10000, cg.refdef.viewaxis[0], end);
			CG_SmoothTrace(&trace, cg.refdef.vieworg, NULL, NULL, end, -1, MASK_OPAQUE|CONTENTS_BODY);
			VectorMA(trace.endpos, -1, cg.refdef.viewaxis[0], cursor);
			CG_SetLFEntOrigin(cg.lfEditor.selectedLFEnt, cursor);
		}
		// NOTE: LFEMM_fine handled in CG_CalcViewValues()
	}

	CG_AddLensFlareMarker(cg.lfEditor.selectedLFEnt - cgs.lensFlareEntities);

	{
		int i;

		for (i = 0; i < 50; i++) {
			vec3_t dir;
			float len;
			int grey;

			dir[0] = crandom();
			dir[1] = crandom();
			dir[2] = crandom();
			len = VectorNormalize(dir);
			if (len > 1 || len < 0.01) continue;

			CG_LFEntOrigin(cg.lfEditor.selectedLFEnt, end);
			VectorMA(end, cg.lfEditor.selectedLFEnt->radius, dir, end);
			CG_SmoothTrace(&trace, cg.refdef.vieworg, NULL, NULL, end, -1, MASK_OPAQUE|CONTENTS_BODY);
			if (trace.fraction < 1) continue;

			VectorSubtract(end, cg.refdef.vieworg, dir);
			VectorNormalize(dir);
			VectorMA(cg.refdef.vieworg, 8, dir, end);

			memset(&ent, 0, sizeof(ent));
			ent.reType = RT_SPRITE;
			VectorCopy(end, ent.origin);
			ent.customShader = trap_R_RegisterShader("tssgroupTemporary");
			grey = rand() & 0xff;
			ent.shaderRGBA[0] = grey;
			ent.shaderRGBA[1] = grey;
			ent.shaderRGBA[2] = grey;
			ent.shaderRGBA[3] = 0xff;
			ent.radius = 0.05;
			trap_R_AddRefEntityToScene(&ent);
		}
	}
}
#endif


//=========================================================================

/*
=================
CG_DrawActiveFrame

Generates and draws a game scene and status information at the given time.
=================
*/
void CG_DrawActiveFrame( int serverTime, stereoFrame_t stereoView, qboolean demoPlayback ) {
	int		inwater;
	float	attenuation;
	char	var[MAX_TOKEN_CHARS];
	int entryStart=0, entrySnapshot=0, entryEntities=0, entryDraw=0;


 {static int displayRevision=-1;char revisionText[16];int revision;
 trap_Cvar_VariableStringBuffer("cl_videoRevision",revisionText,sizeof(revisionText));revision=atoi(revisionText);
 if(revision!=displayRevision){displayRevision=revision;trap_GetGlconfig(&cgs.glconfig);cgs.screenXScale=cgs.glconfig.vidWidth/640.0f;cgs.screenYScale=cgs.glconfig.vidHeight/480.0f;}}
	cg.time = serverTime;
	cg.demoPlayback = demoPlayback;

	// update cvars
	CG_UpdateCvars();

	// if we are only updating the screen as a loading
	// pacifier, don't even try to read snapshots
	if ( cg.infoScreenText[0] != 0 ) {
		CG_DrawInformation();
		return;
	}

	// any looped sounds will be respecified as entities
	// are added to the render list
	trap_S_ClearLoopingSounds(qfalse);

	// clear all the render lists
	trap_R_ClearScene();

	// set up cg.snap and possibly cg.nextSnap
	if(!cg.clientFrame) {
		trap_Cvar_VariableStringBuffer("developer",var,sizeof(var));
		if(atoi(var))entryStart=trap_Milliseconds();
	}
	CG_ProcessSnapshots();
	if(entryStart)entrySnapshot=trap_Milliseconds();

	// if we haven't received any snapshots yet, all
	// we can draw is the information screen
	if ( !cg.snap || ( cg.snap->snapFlags & SNAPFLAG_NOT_ACTIVE ) ) {
		CG_DrawInformation();
		return;
	}

	// let the client system know what our weapon and zoom settings are
	trap_SetUserCmdValue( cg.weaponSelect, cg.zoomSensitivity );

	// this counter will be bumped for every valid scene we generate
	cg.clientFrame++;

	// update cg.predictedPlayerState
	CG_PredictPlayerState();
	if(CG_CameraStudioFrame())return;
	/* The old mixed Director-2 mode is spectator-only now. */
	if ( !CG_IsSpectating() && ( cg_ascendantCameraMode.integer > 2
		|| cg_ascendantCameraMode.integer < 0 ) ) {
		trap_Cvar_Set( "cg_ascendantCameraMode", "1" );
		trap_Cvar_Update( &cg_ascendantCameraMode );
	}
	CG_AscendantHandleLockCameraTransition();


	// ADDING FOR ZEQ2

	/*
	 * Primera persona es ahora un modo estricto: ataques guiados,
	 * cansancio, choques y animaciones de impacto no pueden sacarla de
	 * esa vista. El Director de espectador conserva su prioridad propia.
	 */
	cg.renderingThirdPerson =
		CG_IsKOCarryCamera()
		||
		CG_IsSoarCaptureCamera()
		|| CG_IsSoarApproachCamera()
		|| CG_IsSoarPursuitCamera()
		|| CG_IsTransformOpponentCamera()
		|| ( cg_ascendantCameraMode.integer != 0 )
		|| CG_IsPhotoCamera()
		|| ( cg_ascendantCameraMode.integer != 0 && ( cg.snap->ps.bitFlags & usingSoar ) )
		|| ( cg.snap->ps.pm_flags & PMF_FOLLOW )
		/* Briefly step out of strict first person for transformation shots so
		 * the local player can actually see the form-change animation. */
		|| ( cg.predictedPlayerState.timers[tmTransform] > 1 )
		|| ( cg.snap->ps.timers[tmTransform] > 1 );
	if ( CG_IsSpectating() ) {
		cg.renderingThirdPerson = ( cg.snap->ps.pm_flags & PMF_FOLLOW ) || CG_IsPhotoCamera();
	} else {
		cg.ascendantDroneInitialized = qfalse;
	}
/*
	// decide on third person view
	cg.renderingThirdPerson = cg_thirdPerson.integer || (cg.snap->ps.powerLevel[current] <= 0);
*/

	// END ADDING

	// build cg.refdef
	inwater = CG_CalcViewValues();

#if EARTHQUAKE_SYSTEM
	cg.additionalTremble = 0;	// JUHOX
#endif

	// first person blend blobs, done after AnglesToAxis
	if ( !cg.renderingThirdPerson ) {
		CG_DamageBlendBlob();
	}

	// build the render lists
	/* Preview must also show the local model when play uses first person. */
	if(CG_CameraSettingsPreviewActive())cg.renderingThirdPerson=qtrue;
	cg.spiritBlastInterior=0;
	if ( !cg.hyperspace ) {
		CG_FrameHist_NextFrame();
		CG_AddPacketEntities();			// adter calcViewValues, so predicted player state is correct
		CG_AddSpiritBlastDust();
		CG_AddBeamTables();
		CG_AddTrailsToScene();
		CG_AddMarks();
		CG_AddParticles ();
		CG_AddLocalEntities();
		CG_AddGroundImpacts();
		CG_AddParticleSystems();
#if MAPLENSFLARES	// JUHOX: add map lens flares
		CG_AddMapLensFlares();
#endif
	}
	//CG_AddViewWeapon( &cg.predictedPlayerState );

    CG_ShuttleMotor();
	// add buffered sounds
	CG_PlayBufferedSounds();

	// play buffered voice chats
	CG_PlayBufferedVoiceChats();

	// finish up the rest of the refdef
	if ( cg.testModelEntity.hModel ) {
		CG_AddTestModel();
	}
	cg.refdef.time = cg.time;
	memcpy( cg.refdef.areamask, cg.snap->areamask, sizeof( cg.refdef.areamask ) );

	// warning sounds when powerup is wearing off
	CG_PowerupTimerSounds();

	attenuation = cg_soundAttenuation.value; // 0.0001f; // Quake 3 default was 0.0008f;

	// update audio positions
	trap_S_Respatialize( cg.snap->ps.clientNum, cg.refdef.vieworg, cg.refdef.viewaxis, inwater, attenuation );

	if ( stereoView != STEREO_RIGHT ) {
		cg.frametime = cg.time - cg.oldTime;
		if ( cg.frametime < 0 ) {
			cg.frametime = 0;
		}
		cg.oldTime = cg.time;
	}
	if (cg_timescale.value != cg_timescaleFadeEnd.value) {
		if (cg_timescale.value < cg_timescaleFadeEnd.value) {
			cg_timescale.value += cg_timescaleFadeSpeed.value * ((float)cg.frametime) / 1000;
			if (cg_timescale.value > cg_timescaleFadeEnd.value)
				cg_timescale.value = cg_timescaleFadeEnd.value;
		}
		else {
			cg_timescale.value -= cg_timescaleFadeSpeed.value * ((float)cg.frametime) / 1000;
			if (cg_timescale.value < cg_timescaleFadeEnd.value)
				cg_timescale.value = cg_timescaleFadeEnd.value;
		}
		if (cg_timescaleFadeSpeed.value) {
			trap_Cvar_Set("timescale", va("%f", cg_timescale.value));
		}
	}
	// actually issue the rendering calls
	if(entryStart)entryEntities=trap_Milliseconds();
	CG_DrawActive( stereoView );
	if(entryStart)entryDraw=trap_Milliseconds();
	CG_CheckMusic();
	if(entryStart)
		CG_Printf("Match entry: snapshot %d ms, entities %d ms, draw %d ms, music %d ms\n",
			entrySnapshot-entryStart,entryEntities-entrySnapshot,entryDraw-entryEntities,
			trap_Milliseconds()-entryDraw);

	trap_Cvar_VariableStringBuffer( "cl_paused", var, sizeof( var ) );
	cgs.clientPaused = atoi( var );

	if ( cg_stats.integer ) {
		CG_Printf( "cg.clientFrame:%i\n", cg.clientFrame );
	}

}
