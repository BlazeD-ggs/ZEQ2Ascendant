#include "g_local.h"
#include "bg_shuttle.h"
#include "zeq_ai_difficulty.h"
#include "zeq_ai_combat.h"
#include "zeq_ai_team.h"
#include "g_held_power.inc"
#define	MIN_SKIM_NORMAL	0.5f
#define	MISSILE_PRESTEP_TIME	 50
#define SOLID_ADD				400  // Add extra to guide line to go behind solids with weapon
#define BEAM_SECTION_TIME		520  // Timeframe to spawn a new beam section
#define SKIM_MIN_GROUNDCLEARANCE	 5	// Amount the attack will 'hover' above ground
#define	SKIM_MAX_GROUNDCLEARANCE	25	// How much distance are we allowed to take to reach ground level again.

/*
 * Ascendant: los beamheads originales nacen con una caja de una
 * sola unidad durante 800 ms. El trazado adicional usa una zona
 * exclusivamente destinada a capturar otro ET_BEAMHEAD, sin
 * agrandar la colisión contra jugadores ni contra el escenario.
 */
#define ASCENDANT_BEAM_CLASH_CAPTURE_RADIUS	72.0f

/*
 * Una vez iniciado un choque, mantener el punto de encuentro
 * estable el tiempo suficiente para que la escena pueda verse.
 */
#define ASCENDANT_BEAM_CLASH_MIN_DURATION	2400

#define ASCENDANT_BEAM_CLASH_INTRO_MS 650

#include "g_clash_pulse.inc"
/*-------------------------------
 M I S C   F U N C T I O N S
-------------------------------*/
/*=======================
GetMissileOwnerEntity
=======================*/
gentity_t *GetMissileOwnerEntity (gentity_t *missile) {
	gentity_t *parent;

	parent = missile->parent;
	while((parent->s.eType != ET_PLAYER)&&(parent->s.eType != ET_INVISIBLE)) {
		parent = GetMissileOwnerEntity( parent );
	}
	return parent;
}
/*---------------------------------
  T H I N K   F U N C T I O N S
---------------------------------*/

// Prototypes
void Think_NormalMissile (gentity_t *self);
void Think_NormalMissileStruggle (gentity_t *self);
static void Think_NormalMissileBurnPlayer (gentity_t *self);
static void Think_NormalMissileRidePlayer (gentity_t *self);
static void Think_NormalMissileStrugglePlayer (gentity_t *self);
static void G_StruggleUserMissile( gentity_t *self, gentity_t *other );
static void G_PushUserMissile( gentity_t *self, gentity_t *other );
static void G_BounceUserMissile( gentity_t *self, trace_t *trace );
void G_UserWeaponDamage(gentity_t *target,gentity_t *inflictor,gentity_t *attacker,vec3_t dir,vec3_t point,int damage,int dflags,int knockback);
void G_LocationImpact(vec3_t point, gentity_t* targ, gentity_t* attacker);

/*
=======================
G_UserWeaponOwnerSafe

Obtiene el jugador dueño sin asumir que la entidad intermedia
tiene gentity_t::client. Los beamheads no son clientes.
=======================
*/
static gentity_t *G_UserWeaponOwnerSafe( gentity_t *weapon ) {
	if ( !weapon || !weapon->inuse ) {
		return NULL;
	}

	if (
		weapon->s.eType == ET_PLAYER
		|| weapon->s.eType == ET_INVISIBLE
	) {
		return weapon;
	}

	if ( !weapon->parent ) {
		return NULL;
	}

	return GetMissileOwnerEntity( weapon );
}

/* End the owner's guided-weapon state only when this projectile is still the
 * one they control. This prevents late cleanup from unlocking a newer shot. */
static void G_ClearGuidedWeaponState( gentity_t *weapon, gentity_t *owner ) {
	if ( !weapon || !owner || !owner->client
		|| owner->client->guidetarget != weapon ) return;
	owner->client->guidetarget = NULL;
	owner->client->ps.bitFlags &= ~(isGuiding | usingWeapon | isPreparing);
	owner->client->ps.weaponstate = WEAPON_READY;
	owner->client->ps.weaponTime = 0;
	owner->client->ps.timers[tmAttackLife] = 0;
	owner->client->ps.attackPowerCurrent = 0;
}

static qboolean G_GuidedWeaponExpired( const gentity_t *weapon ) {
	return weapon && weapon->missileSpawnTime + weapon->maxMissileTime <= level.time;
}

/* An attached beam cannot outlive its emission pose. Independent missiles
 * keep their authored lifetime; struggles and captured powers own their flow. */
static qboolean G_BeamEmissionEnded( const gentity_t *weapon, const gentity_t *owner ) {
	int anim, i;
	const playerState_t *ps;
	if (!weapon || weapon->s.eType != ET_BEAMHEAD || weapon->ascHeldPower.active
		|| weapon->strugglingAttack || weapon->strugglingPlayer || weapon->strugglingAllyAttack) return qfalse;
	if (!owner || !owner->inuse || !owner->client) return qtrue;
	ps=&owner->client->ps;
	if (ps->bitFlags & (isDead|isUnconcious)) return qtrue;
	if (owner->client->guidetarget != weapon) return qtrue;
	if (ps->weaponstate==WEAPON_READY || ps->weaponstate==WEAPON_CHARGING
		|| ps->weaponstate==WEAPON_ALTCHARGING) return qtrue;
	anim=ps->torsoAnim & ~ANIM_TOGGLEBIT;
	for(i=0;i<6;i++) {
		if(anim==ANIM_KI_ATTACK1_FIRE+i*2 || anim==ANIM_KI_ATTACK1_ALT_FIRE+i*2) return qfalse;
	}
	return qtrue;
}

static void G_EndBeamStruggle(gentity_t *self);
#include "g_cooperative_energy.inc"

static qboolean ASC_ClashProjectile(gentity_t *power) {
	return power->s.eType==ET_BEAMHEAD
		|| (power->s.eType==ET_MISSILE && power->ascEnergyKind);
}

/*
=======================
G_StartBeamStruggle

Centraliza el enlace de dos beams. El código original escribía
isStruggling mediante beam->client, pero los beams no tienen
cliente propio. Debe modificarse el playerState de sus dueños.
=======================
*/
static qboolean G_StartBeamStruggle(
	gentity_t *self,
	gentity_t *other,
	int eventParm,
	const vec3_t contact
) {
	gentity_t *selfOwner;
	gentity_t *otherOwner;
	vec3_t point;

	if (
		!self
		|| !other
		|| !self->inuse
		|| !other->inuse
		|| self == other
		|| !ASC_ClashProjectile(self)
		|| !ASC_ClashProjectile(other)
		|| self->strugglingPlayer || other->strugglingPlayer
		|| self->ascClashLead || other->ascClashLead
		|| self->freeAfterEvent || other->freeAfterEvent
		|| self->strugglingAttack
		|| other->strugglingAttack
	) {
		return qfalse;
	}

	selfOwner=ASC_HeldFindOwner(self);
	otherOwner=ASC_HeldFindOwner(other);

	if (
		!selfOwner
		|| !selfOwner->client
		|| !otherOwner
		|| !otherOwner->client
		|| !ASC_EnergyAlive(selfOwner) || !ASC_EnergyAlive(otherOwner)
		|| ((selfOwner->client->ps.eFlags | otherOwner->client->ps.eFlags) & EF_SPAWN_PROTECTED)
		|| selfOwner == otherOwner || ZEQ_AI_AreAllies(selfOwner,otherOwner)
		|| (
			selfOwner->client->ps.bitFlags
			& isStruggling
		)
		|| (
			otherOwner->client->ps.bitFlags
			& isStruggling
		)
	) {
		return qfalse;
	}

	G_AddEvent(
		self,
		EV_POWER_STRUGGLE_START,
		eventParm
	);

	if (contact) VectorCopy(contact,point);
	else {
		VectorAdd(self->r.currentOrigin,other->r.currentOrigin,point);
		VectorScale(point,.5f,point);
	}
	VectorCopy(point,self->clashOrigin);
	VectorCopy(point,other->clashOrigin);
	self->clashPressure = other->clashPressure = 0;
	self->clashUpdateTime = other->clashUpdateTime = level.time;
	G_SetOrigin(self,point);
	G_SetOrigin(other,point);
	trap_LinkEntity(self);
	trap_LinkEntity(other);
	self->enemy = other;
	other->enemy = self;
	if (self->ascEnergyKind || other->ascEnergyKind)
		G_Printf("ASC ENERGY mixed clash %d vs %d kinds=%d/%d\n",
			self->s.number,other->s.number,self->ascEnergyKind,other->ascEnergyKind);

	self->strugglingAttack = qtrue;
	other->strugglingAttack = qtrue;

	self->strugglingAllyAttack = qfalse;
	other->strugglingAllyAttack = qfalse;

	self->s.dashDir[2] = 1.0f;
	other->s.dashDir[2] = 1.0f;

	self->timestamp =
		level.time
		+ ASCENDANT_BEAM_CLASH_MIN_DURATION;
	other->timestamp = self->timestamp;

	self->struggleEndTime =
		level.time
		+ ASC_CLASH_DURATION_MS;
	other->struggleEndTime = self->struggleEndTime;

	self->think = Think_NormalMissileStruggle;
	other->think = Think_NormalMissileStruggle;

	self->nextthink = level.time;
	other->nextthink = level.time;

	selfOwner->client->ps.bitFlags |=
		isStruggling;
	otherOwner->client->ps.bitFlags |=
		isStruggling;

	G_BeginClashPulse(selfOwner,self);
	G_BeginClashPulse(otherOwner,other);

	if ( self->s.eFlags & EF_GUIDED ) {
		self->s.eFlags &= ~EF_GUIDED;
	}

	if ( other->s.eFlags & EF_GUIDED ) {
		other->s.eFlags &= ~EF_GUIDED;
	}

	return qtrue;
}

/*
=======================
G_ClearBeamStruggleParticipant

Devuelve al dueño y al beam a un estado utilizable. Es importante
limpiar también isGuiding, usingWeapon y tmFreeze: isStruggling
detiene al jugador y renueva la congelación cada frame.
=======================
*/
static void G_ClearBeamStruggleParticipant(
	gentity_t *beam
) {
	gentity_t *owner;

	if ( !beam || !beam->inuse ) {
		return;
	}

	ASC_ClearSupports(beam);
	owner = G_UserWeaponOwnerSafe( beam );
	G_EndClashPulse(beam,owner);

	if ( owner && owner->client ) {
		owner->client->ps.bitFlags &= ~isStruggling;
		G_ClearGuidedWeaponState( beam, owner );
		owner->client->ps.timers[tmFreeze] = 0;
	}

	beam->strugglingAttack = qfalse;
	beam->strugglingAllyAttack = qfalse;
	beam->s.dashDir[2] = 0.0f;
	beam->timestamp = 0;
	beam->struggleEndTime = 0;
	beam->clashPressure = 0;
}

/*
=======================
G_EndBeamStruggle

Cierra simétricamente un choque aunque la salida sea impacto,
explosión, agotamiento, cancelación o desaparición de un beam.
=======================
*/
static void G_EndBeamStruggle(
	gentity_t *self
) {
	gentity_t *other;

	if ( !self || !self->inuse ) {
		return;
	}

	other = self->enemy;

	G_ClearBeamStruggleParticipant( self );

	if (
		other
		&& other->inuse
		&& ASC_ClashProjectile(other)
		&& other->enemy==self
	) {
		G_ClearBeamStruggleParticipant( other );

		if ( other->enemy == self ) {
			other->enemy = NULL;
		}
	}

	self->enemy = NULL;
}
/*
=============
Think_Torch
=============
*/
void Think_Torch( gentity_t *self ) {
	// NOTE: This function is called to override and destroy a torch type continuous
	//       attack when its lifetime runs out. It is specificly optimized for torches,
	//       and doesn't need to be run every frame.
	g_userWeapon_t	*weaponInfo;

	weaponInfo = G_FindUserWeaponData( self->r.ownerNum, self->s.weapon );

	// Set the weapon state to WEAPON_COOLING
	g_entities[self->r.ownerNum].client->ps.weaponstate = WEAPON_COOLING;
	
	// Set the cooldown time on the weapon
	g_entities[self->r.ownerNum].client->ps.weaponTime = weaponInfo->costs_cooldownTime;
	
	// Free the entity
	G_FreeEntity( self );
}


/*
===============
Think_ProxDet
===============
*/
void Think_ProxDet( gentity_t *self ) {
	int			i; // loop variable
	gentity_t	*target_ent;
	gentity_t	*target_owner;
	vec3_t		midbody;
	float		proxDistance;	// The distance between a potential
								// target and the missile.

	for (i = 0; i < level.maxclients; i++) {
		// Here we use target_ent to point to potential targets
		target_ent = &g_entities[i];
		target_owner = GetMissileOwnerEntity( self );

		// We don't bother with non-used clients, ourselves,
		// or clients on our team.
		if ( !target_ent->inuse ) continue;
		if ( target_ent == target_owner ) continue;
		if ( OnSameTeam( target_ent, target_owner ) ) continue;

		// Judge the distance from the middle of the body, not the feet
		midbody[0] = target_ent->r.currentOrigin[0] + 
			(target_ent->r.mins[0] + target_ent->r.maxs[0]) * 0.5;
		midbody[1] = target_ent->r.currentOrigin[1] + 
			(target_ent->r.mins[1] + target_ent->r.maxs[1]) * 0.5;
		midbody[2] = target_ent->r.currentOrigin[2] + 
			(target_ent->r.mins[2] + target_ent->r.maxs[2]) * 0.5;

		proxDistance = Distance(midbody, self->r.currentOrigin);

		// We don't detonate on this entity if it's not within homing range.
		if ( proxDistance > self->homRange ) continue;

		
		// We're within range and have to detonate with the next think.
		self->think = G_ExplodeUserWeapon;

		// Force premature exit of Bounded Linear Search
		i = level.maxclients;
	}

	// If the weapon has existed too long, make the next think detonate it.
	if ( ( self->missileSpawnTime + self->maxMissileTime ) <= level.time) {
	  self->think = G_ExplodeUserWeapon;
	}
	self->nextthink = level.time + FRAMETIME;
}


/*
==============
Think_Guided
==============
*/
void Think_Guided (gentity_t *self) {
	vec3_t forward, right, up; 
	vec3_t muzzle;
	float dist;
	gentity_t *owner = GetMissileOwnerEntity(self);
	if ( G_BeamEmissionEnded(self,owner) ) {
		self->powerLevelCurrent=0; /* dissolve, without an extra impact/explosion */
		G_RemoveUserWeapon(self);
		return;
	}
	if ( !owner || !owner->client ) {
		G_RemoveUserWeapon( self );
		return;
	}
	/* Unlike the other homing thinkers, this legacy path had no lifetime
	 * check. A lost projectile could therefore keep its owner locked forever. */
	if ( G_GuidedWeaponExpired(self) ) {
		G_ExplodeUserWeapon( self );
		return;
	}

	self->s.dashDir[1] = owner->client->ps.attackPowerCurrent = self->powerLevelCurrent; // Use this free field to transfer current power level
	if(self->isDrainable && self->s.eType != ET_BEAMHEAD){
		self->powerLevelCurrent -= (float)self->powerLevelTotal * 0.01;
	}
	if (self->powerLevelCurrent <= 0) {
		G_RemoveUserWeapon(self);
		return;
	}
	if((owner->client->ps.bitFlags & usingBoost) && self->s.eType == ET_BEAMHEAD){
		self->powerLevelCurrent += 1 + ((float)self->powerLevelTotal * 0.005);
		self->speed += 10 + ((float)owner->client->ps.powerLevel[plMaximum] * 0.0003);
	}

	{
		AngleVectors( owner->client->ps.viewangles, forward, right, up );
		CalcMuzzlePoint( owner, forward, right, up, muzzle );
		VectorCopy( self->r.currentOrigin, self->s.pos.trBase );	
		VectorSubtract( muzzle, self->r.currentOrigin, muzzle );
		dist = VectorLength( muzzle ) + SOLID_ADD;
		VectorScale( forward, dist, forward );
		VectorAdd( forward, muzzle, muzzle );
		VectorNormalize( muzzle );
		VectorScale( muzzle, self->speed, forward );
		VectorCopy( forward, self->s.pos.trDelta );
		vectoangles( muzzle, self->s.angles );
		SnapVector( self->s.pos.trDelta );
		self->s.pos.trType = TR_LINEAR;
		self->s.pos.trTime = level.time;
	}
	// If we're dealing with a beam, we have to record beamsections.
	if (self->s.eType == ET_BEAMHEAD) {
		// Have we reached the time at which to start a new section?
		if ( ( self->sectionSpawnTime + self->newSectionTime ) <= level.time ) {
			// FIXME: HOOKUP TO SERVERSIDE BEAMTABLES
			// Reset the timer for the drop of the next beamsection.
			self->sectionSpawnTime = level.time;
		}
	} // END OF BEAM SECTIONS
	// If the weapon has existed too long, make the next think detonate it.
	self->nextthink = level.time + FRAMETIME;
}


/*
==============
Think_Homing
==============
*/
void Think_Homing (gentity_t *self) {
	gentity_t	*target_ent, *target_owner;
	float		target_length;
	int			i;
	vec3_t		target_dir, forward, midbody;
	trace_t		tr;
	
	vec3_t		chosen_dir;
	float		chosen_length;
	gentity_t	*missileOwner = GetMissileOwnerEntity(self);

	self->s.dashDir[1] = missileOwner->client->ps.attackPowerCurrent = self->powerLevelCurrent; // Use this free field to transfer current power level
	if(self->isDrainable){
		self->powerLevelCurrent -= (float)self->powerLevelTotal * 0.01;
	}
	if (self->powerLevelCurrent <= 0) {
		G_RemoveUserWeapon(self);
		return;
	}

	// Best way to get forward vector for this rocket?
	VectorCopy(self->s.pos.trDelta, forward);
	VectorNormalize(forward);

	// Set the base position
	VectorCopy( self->r.currentOrigin, self->s.pos.trBase );
	self->s.pos.trTime = level.time;
	self->s.pos.trType = TR_LINEAR;

	// Set the first choice to an 'empty' one.
	VectorCopy(forward, chosen_dir);
	chosen_length = -1;

	// Cycle through the clients for a qualified target
	for (i = 0; i < level.maxclients; i++) {
		// Here we use target_ent to point to potential targets
		target_ent = &g_entities[i];
		target_owner = GetMissileOwnerEntity( self );

		if (!target_ent->inuse) continue;
		if (target_ent == target_owner) continue;
		if ( OnSameTeam( target_ent, target_owner ) ) continue;

		// Aim for the body, not the feet
		midbody[0] = target_ent->r.currentOrigin[0] + 
			(target_ent->r.mins[0] + target_ent->r.maxs[0]) * 0.5;
		midbody[1] = target_ent->r.currentOrigin[1] + 
			(target_ent->r.mins[1] + target_ent->r.maxs[1]) * 0.5;
		midbody[2] = target_ent->r.currentOrigin[2] + 
			(target_ent->r.mins[2] + target_ent->r.maxs[2]) * 0.5;

		// Get the distance
		VectorSubtract(midbody, self->r.currentOrigin, target_dir);
		target_length = VectorLength(target_dir);

		// We don't home in on this entity if its not within range.
		if ( target_length > self->homRange ) continue;

		// Quick normalization of target_dir since 
		// we already have the length
		target_dir[0] /= target_length;
		target_dir[1] /= target_length;
		target_dir[2] /= target_length;

		// We don't home in on this entity if its outside our view 'funnel' either.
		if ( DotProduct(forward, target_dir) < cos(DEG2RAD(self->homAngle)) ) continue;

		trap_Trace( &tr,  self->r.currentOrigin, NULL, NULL, 
			self->r.currentOrigin, ENTITYNUM_NONE, MASK_SHOT );
		if ( target_ent != &g_entities[tr.entityNum] ) continue;

		// Only pick this target if it's the closest to the missile,
		// but keep in account that there might not have been a pick
		// yet!
		if ( (target_length > chosen_length) && (chosen_length >= 0) ) continue;

		VectorCopy(target_dir, chosen_dir);
		chosen_length = target_length;
	}

	// Set the new direction.
	// FIXME: Does this remain the same if chosen_dir == forward? (aka no target found)
	VectorMA(forward, 0.05, chosen_dir, chosen_dir);
	VectorNormalize(chosen_dir);
	VectorScale(chosen_dir, self->speed, self->s.pos.trDelta);

	// If the weapon has existed too long, make the next think detonate it.
	if ( ( self->missileSpawnTime + self->maxMissileTime ) <= level.time ) {
	  self->think = G_ExplodeUserWeapon;
	}
	self->nextthink = level.time + FRAMETIME;
}


/*
======================
Think_CylinderHoming
======================
*/
void Think_CylinderHoming (gentity_t *self) {
	gentity_t	*target_ent, *target_owner;
	float		target_length;
	int			i;
	vec3_t		target_dir, forward, midbody;
	trace_t		tr;
	
	vec3_t		chosen_dir;
	float		chosen_length;
	gentity_t	*missileOwner = GetMissileOwnerEntity(self);

	self->s.dashDir[1] = missileOwner->client->ps.attackPowerCurrent = self->powerLevelCurrent; // Use this free field to transfer current power level
	if(self->isDrainable){
		self->powerLevelCurrent -= (float)self->powerLevelTotal * 0.01;
	}
	if (self->powerLevelCurrent <= 0) {
		G_RemoveUserWeapon(self);
		return;
	}

	// Best way to get forward vector for this rocket?
	VectorCopy(self->s.pos.trDelta, forward);
	VectorNormalize(forward);

	// Set the base position
	VectorCopy( self->r.currentOrigin, self->s.pos.trBase );
	self->s.pos.trTime = level.time;
	self->s.pos.trType = TR_LINEAR;

	// Set the first choice to an 'empty' one.
	VectorCopy(forward, chosen_dir);
	chosen_length = -1;

	// Cycle through the clients for a qualified target
	for (i = 0; i < level.maxclients; i++) {
		// Here we use target_ent to point to potential targets
		target_ent = &g_entities[i];
		target_owner = GetMissileOwnerEntity( self );

		if (!target_ent->inuse) continue;
		if (target_ent == target_owner) continue;
		if ( OnSameTeam( target_ent, target_owner ) ) continue;

		// Aim for the body, not the feet
		midbody[0] = target_ent->r.currentOrigin[0] + 
			(target_ent->r.mins[0] + target_ent->r.maxs[0]) * 0.5;
		midbody[1] = target_ent->r.currentOrigin[1] + 
			(target_ent->r.mins[1] + target_ent->r.maxs[1]) * 0.5;
		midbody[2] = target_ent->r.currentOrigin[2] + 
			(target_ent->r.mins[2] + target_ent->r.maxs[2]) * 0.5;

		// Get the distance on the horizontal plane
		VectorSubtract(midbody, self->r.currentOrigin, target_dir);
		target_dir[2] = 0; // <-- eliminate vertical difference here!
		target_length = VectorLength(target_dir);

		// We don't home in on this entity if its not within range on the
		// horizontal plane.
		if ( target_length > self->homRange ) continue;

		// We don't home in on this entity if it is 'higher up' than the missile is.
		if (midbody[2] > self->r.currentOrigin[2]) continue;

		// Now set the true direction, including the vertical offset!
		VectorSubtract(midbody, self->r.currentOrigin, target_dir);
		target_length = VectorLength(target_dir);

		// Quick normalization of target_dir since 
		// we already have the length
		target_dir[0] /= target_length;
		target_dir[1] /= target_length;
		target_dir[2] /= target_length;


		trap_Trace( &tr,  self->r.currentOrigin, NULL, NULL, 
			self->r.currentOrigin, ENTITYNUM_NONE, MASK_SHOT );
		if ( target_ent != &g_entities[tr.entityNum] ) continue;

		// Only pick this target if it's the closest to the missile,
		// but keep in account that there might not have been a pick
		// yet!
		if ( (target_length > chosen_length) && (chosen_length >= 0) ) continue;

		VectorCopy(target_dir, chosen_dir);
		chosen_length = target_length;
	}

	// Set the new direction.
	// FIXME: Does this remain the same if chosen_dir == forward? (aka no target found)
	VectorMA(forward, 0.05, chosen_dir, chosen_dir);
	VectorNormalize(chosen_dir);
	VectorScale(chosen_dir, self->speed, self->s.pos.trDelta);

	// If the weapon has existed too long, make the next think detonate it.
	if ( ( self->missileSpawnTime + self->maxMissileTime ) <= level.time ) {
	  self->think = G_ExplodeUserWeapon;
	}
	self->nextthink = level.time + FRAMETIME;
}

/*
=====================
Think_NormalMissile
=====================
*/
void Think_NormalMissile (gentity_t *self) {
	gentity_t	*missileOwner = GetMissileOwnerEntity(self);
	if (!missileOwner || !missileOwner->client || G_BeamEmissionEnded(self,missileOwner)) {
		self->powerLevelCurrent=0;
		G_RemoveUserWeapon(self);
		return;
	}

	if(level.time > self->startTimer && self->radius){
		int radius = self->radius;
		self->radius = 0;
		VectorSet( self->r.mins, -radius, -radius, -radius );
		VectorSet( self->r.maxs, radius, radius, radius );
		VectorCopy( self->r.mins, self->r.absmin );
		VectorCopy( self->r.maxs, self->r.absmax );
	}

	self->s.dashDir[1] = missileOwner->client->ps.attackPowerCurrent = self->powerLevelCurrent; // Use this free field to transfer current power level

	if ((self->missileSpawnTime + self->maxMissileTime) <= level.time){
		self->think = G_ExplodeUserWeapon;
		self->nextthink = level.time + FRAMETIME;
		return;
	}

	if(self->isDrainable && self->s.eType != ET_BEAMHEAD){
		self->powerLevelCurrent -= (float)self->powerLevelTotal * 0.01;
	}
	if (self->powerLevelCurrent <= 0) {
		G_RemoveUserWeapon(self);
		return;
	}
	if((missileOwner->client->ps.bitFlags & usingBoost) && self->s.eType == ET_BEAMHEAD){
		self->powerLevelCurrent += 10 + ((float)self->powerLevelTotal * 0.005);
		self->speed += 10 + ((float)missileOwner->client->ps.powerLevel[plMaximum] * 0.0003);
	}
	self->nextthink = level.time + FRAMETIME;
}

/*
=====================
Think_NormalMissileStruggle
=====================
*/
static void G_ClashTargetCenter(const gentity_t *target,vec3_t center) {
	VectorAdd(target->r.mins,target->r.maxs,center);
	VectorMA(target->r.currentOrigin,.5f,center,center);
}

static void G_ResolveBeamStruggle(gentity_t *winner,gentity_t *loser,gentity_t *target) {
	vec3_t direction, center;
	/* Count valid support before G_EndBeamStruggle releases it. */
	winner->clashDamageMultiplier = ASC_SupportPower(winner)>0 ? 4 : 2;
	G_ClashTargetCenter(target,center);
	VectorSubtract(center,winner->r.currentOrigin,direction);
	if (VectorNormalize(direction) < 1) VectorCopy(winner->movedir,direction);
	G_EndBeamStruggle(winner);
	G_FreeEntity(loser);

	/* Release the winning shot independently so both fighters regain control
	 * immediately, even when terrain absorbs the final projectile. */
	winner->s.eType = ET_MISSILE;
	winner->s.pos.trType = TR_LINEAR;
	winner->s.pos.trTime = level.time;
	VectorScale(direction,Com_Clamp(800,4000,winner->speed),winner->s.pos.trDelta);
	VectorCopy(direction,winner->movedir);
	vectoangles(direction,winner->s.angles);
	winner->isDrainable = qfalse;
	winner->clashTarget = target;
	winner->clashTargetSession = target->client->pers.ascendantAdminSession;
	winner->clashTargetSpawn = target->client->ps.persistant[PERS_SPAWN_COUNT];
	winner->count = 0;
	winner->missileSpawnTime = level.time;
	winner->maxMissileTime = 2500;
	winner->think = Think_NormalMissile;
	winner->nextthink = level.time+FRAMETIME;
	trap_LinkEntity(winner);
}

void Think_NormalMissileStruggle(gentity_t *self) {
	gentity_t *other = self->enemy;
	gentity_t *owner = ASC_HeldFindOwner(self), *rival;
	float strength, opposingStrength, effort, opposingEffort, force, reach, share;
	int elapsed, start, fatigue, opposingFatigue;
	vec3_t axis, desired;
	trace_t trace;
	qboolean selfWins;

	if (!self->strugglingAttack || !other || !other->inuse || !other->strugglingAttack
		|| !ASC_ClashProjectile(other) || other->enemy != self) {
		if (self->strugglingAttack) G_EndBeamStruggle(self);
		G_FreeEntity(self);
		return;
	}
	rival = ASC_HeldFindOwner(other);
	if (!ASC_EnergyAlive(owner) || !ASC_EnergyAlive(rival) || level.intermissionQueued
		|| level.intermissiontime || self->powerLevelCurrent < 1 || other->powerLevelCurrent < 1) {
		G_EndBeamStruggle(self);
		G_FreeEntity(other);
		G_FreeEntity(self);
		return;
	}
	self->nextthink = level.time+FRAMETIME;
	/* Both projectiles share one contact point and one pressure accumulator. */
	if (self->s.number > other->s.number) return;
	strength = (float)self->powerLevelCurrent + ASC_SupportPower(self);
	opposingStrength = (float)other->powerLevelCurrent + ASC_SupportPower(other);
	effort = G_ClashEffort(owner);
	opposingEffort = G_ClashEffort(rival);
	force = 570*(strength-opposingStrength)/(strength+opposingStrength)
		+ 620*(effort-opposingEffort);
	if ((force < 0 && G_ClashDefending(owner)) || (force > 0 && G_ClashDefending(rival)))
		force *= .48f;
	start = self->struggleEndTime-ASC_CLASH_DURATION_MS+ASCENDANT_BEAM_CLASH_INTRO_MS;
	elapsed = (level.time < self->struggleEndTime ? level.time : self->struggleEndTime)
		- (self->clashUpdateTime > start ? self->clashUpdateTime : start);
	if (elapsed < 0) elapsed = 0;
	self->clashUpdateTime = level.time;
	self->clashPressure = Com_Clamp(-ASC_CLASH_PRESSURE_MAX,ASC_CLASH_PRESSURE_MAX,
		self->clashPressure+Com_Clamp(-1450,1450,force)*elapsed*.001f);
	other->clashPressure = -self->clashPressure;
	share = self->clashPressure/ASC_CLASH_PRESSURE_MAX;
	VectorSubtract((share >= 0 ? rival : owner)->r.currentOrigin,self->clashOrigin,axis);
	reach = VectorNormalize(axis);
	VectorMA(self->clashOrigin,fabs(share)*Com_Clamp(0,1050,reach*.68f),axis,desired);
	trap_Trace(&trace,self->r.currentOrigin,NULL,NULL,desired,ENTITYNUM_NONE,MASK_SOLID);
	G_SetOrigin(self,trace.endpos);
	G_SetOrigin(other,trace.endpos);
	self->s.pos.trType = other->s.pos.trType = TR_INTERPOLATE;
	trap_LinkEntity(self);
	trap_LinkEntity(other);
	self->s.dashDir[1] = owner->client->ps.attackPowerCurrent = self->powerLevelCurrent;
	other->s.dashDir[1] = rival->client->ps.attackPowerCurrent = other->powerLevelCurrent;

	if (level.time >= self->struggleEndTime
		|| (level.time >= self->timestamp && fabs(self->clashPressure) >= ASC_CLASH_PRESSURE_MAX)) {
		fatigue = owner->client->ps.powerLevel[plFatigue]-owner->client->ps.powerLevel[plUseFatigue];
		opposingFatigue = rival->client->ps.powerLevel[plFatigue]-rival->client->ps.powerLevel[plUseFatigue];
		if (fabs(self->clashPressure) >= 1) selfWins = self->clashPressure > 0;
		else if (fatigue != opposingFatigue) selfWins = fatigue > opposingFatigue;
		else selfWins = owner->s.number < rival->s.number;
		if (selfWins) G_ResolveBeamStruggle(self,other,rival);
		else G_ResolveBeamStruggle(other,self,owner);
		return;
	}
	G_ClashPublish(owner,G_ClashPulse(owner));
	G_ClashPublish(rival,G_ClashPulse(rival));
}

/*
====================
G_UserWeaponDamage
====================
Does damage to a client or object
target = entity to be damaged
inflictor = entity doing the damage
attacker = entity the inflictor belongs to
dir = direction for knockback
point = origin of attack
*/
static qboolean ASC_TransformStopsEnergy(const gclient_t *fighter,const gentity_t *power,int damage) {
	int maximum=fighter->ps.powerLevel[plMaximum];
	if (fighter->ps.eFlags & EF_TRANSFORM_WAVE) return qtrue;
	if (!BG_TierWindupAura(&fighter->ps) || (power && power->ascEnergyKind)) return qfalse;
	return damage<maximum*12.0f/100.0f
		&& !(power && power->s.weapon>2 && power->chargelvl>=80 && damage>=maximum*6.0f/100.0f);
}

void G_UserWeaponDamage(gentity_t *target,gentity_t *inflictor,gentity_t *attacker,vec3_t dir,vec3_t point,int damage,int dflags,int knockback){
	gclient_t *tgClient;
	if(!target->takedamage){return;}
	if(level.intermissionQueued){return;}
	if(target->flags & FL_GODMODE){return;}
	if(!inflictor){inflictor = &g_entities[ENTITYNUM_WORLD];}
	if(!attacker){attacker = &g_entities[ENTITYNUM_WORLD];}
	tgClient = target->client;
	if(tgClient && (tgClient->noclip || (tgClient->ps.eFlags & EF_SPAWN_PROTECTED))){return;}
	/*
	 * A Zanzoken user has no server-side body while the technique is active.
	 * Keep this damage guard as a safety net for impacts resolved during the
	 * same server frame in which the body contents changed.
	 */
	if(tgClient && (tgClient->ps.bitFlags & usingZanzoken)){return;}
	if(tgClient && ASC_TransformStopsEnergy(tgClient,inflictor,damage)) return;
	if ( tgClient && attacker->client && ZEQ_AI_AreAllies(target,attacker)
		&& !BG_TournamentIsKnockedOut( &tgClient->ps ) ) { return; }
	else{VectorNormalize(dir);}
	if ( tgClient && BG_TournamentIsKnockedOut( &tgClient->ps ) ) {
		if ( inflictor && inflictor->s.weapon == 2 && attacker
			&& attacker->client
			&& ( attacker == target || ZEQ_AI_AreAllies( target, attacker ) ) ) {
			int energyMs = 100;
			if ( inflictor->chargelvl > 0 )
				energyMs += Com_Clamp( 0, 100, inflictor->chargelvl ) * 2;
			BG_TournamentApplyReviveEnergy( &tgClient->ps, energyMs );
		}
		/* A knockout is not a killable corpse: only friendly/own power 2
		 * primary energy can advance its revive. */
		return;
	}
	if (tgClient && damage>0) {
		if(!inflictor->ascEnergyKind && inflictor->splashRadius<ASC_LARGE_BLAST_RADIUS && inflictor->s.weapon>0) damage=(int)(damage*.70f);
		damage=(int)G_SparringDamage(target->s.number,attacker->s.number,damage);
	}
	if(target == attacker){knockback = 0;}
	if(target->flags & FL_NO_KNOCKBACK) {knockback = 0;}
	if(tgClient){
		//VectorCopy(dir ? dir : target->r.currentOrigin,tgClient->damage_from);
		tgClient->ps.persistant[PERS_ATTACKER] = attacker ? attacker->s.number : ENTITYNUM_WORLD;
		tgClient->damage_fromWorld = dir ? qfalse : qtrue;
		tgClient->lasthurt_client = attacker->s.number;
		tgClient->lasthurt_mod = 1;
	}
	if(damage){
		if(tgClient){
			if ( damage > 0 && attacker->client ) {
				ZEQ_AI_RoundsRecordDamageSource(
					target->s.number, attacker->s.number );
			}
			attacker->client->ps.states |= causedDamage;
			G_LocationImpact(inflictor->r.currentOrigin,target,inflictor);
			if(target == attacker){damage *= 0.2f;}
			attacker->client->ps.powerLevel[plHealthPool] += damage * 0.7;
			attacker->client->ps.powerLevel[plMaximumPool] += damage * 0.3;
			tgClient->ps.powerLevel[plDamageFromEnergy] += damage;
			if(inflictor->impede){tgClient->ps.timers[tmImpede] = inflictor->impede;}
			if(knockback){
				tgClient->ps.timers[tmKnockback] = knockback;
				if(attacker) ZEQ_AI_PowerRecordLaunch(target->s.number,attacker->s.number);
				tgClient->ps.powerups[PW_KNOCKBACK_SPEED] = knockback;
				if(tgClient->lasthurt_location == LOCATION_BACK){tgClient->ps.knockBackDirection = 6;}
				else if(tgClient->lasthurt_location == LOCATION_LEFT){tgClient->ps.knockBackDirection = 4;}
				else if(tgClient->lasthurt_location == LOCATION_RIGHT){tgClient->ps.knockBackDirection = 3;}
				else{tgClient->ps.knockBackDirection = 5;}
			}
		}
	}
}

/*
=====================
G_UserRadiusDamage
=====================
*/
qboolean G_UserRadiusDamage ( vec3_t origin, gentity_t *attacker, gentity_t *ignore, float centerDamage, float radius,int extraKnockback ) {
	int			entityList[MAX_GENTITIES];
	int			numListedEntities;
	
	float		realDamage, distance;
	gentity_t	*ent;
	gentity_t	*owner = GetMissileOwnerEntity(ignore);
	
	vec3_t		mins, maxs;
	vec3_t		deltaRadius;
	vec3_t		dir;
	int			i, e;
	qboolean	hitClient = qfalse;

	if ( radius < 1 ) {
		radius = 1;
	}

	for ( i = 0 ; i < 3 ; i++ ) {
		mins[i] = origin[i] - radius;
		maxs[i] = origin[i] + radius;
	}

	numListedEntities = trap_EntitiesInBox( mins, maxs, entityList, MAX_GENTITIES );

	for ( e = 0 ; e < numListedEntities ; e++ ) {
		ent = &g_entities[entityList[ e ]];

		if (ent == ignore)
			continue;
        if(ent->vehicleHull){
            trace_t path;
            if(ent->s.time2==SKY_CLIP)continue;
            if(ignore && ignore->directVehicleHit==ent->s.number+1)continue;
            for(i=0;i<3;i++)
                deltaRadius[i]=origin[i]-Com_Clamp(ent->r.absmin[i],ent->r.absmax[i],origin[i]);
            distance=VectorLength(deltaRadius);
            if(distance>=radius)continue;
            trap_Trace(&path,origin,NULL,NULL,ent->r.currentOrigin,ignore?ignore->s.number:ENTITYNUM_NONE,MASK_SOLID);
            if(path.entityNum==ent->s.number || path.fraction>=1 || (g_entities[path.entityNum].s.time2==SKY_CLIP && g_entities[path.entityNum].parent==ent))
                G_VehicleDamage(ent,attacker,centerDamage*(1-distance/radius));
            continue;
        }
		if (!ent->takedamage)
			continue;
		/* The hull already transmits its share to the crew. */
        if(ent->client && AIR_RIDING(&ent->client->ps))continue;
        /* Splash damage is not trace-filtered by CONTENTS_BODY. */
		if (ent->client && ((ent->client->ps.bitFlags & usingZanzoken) || (ent->client->ps.eFlags & EF_TRANSFORM_WAVE)))
			continue;
		if (ent->client && attacker && attacker->client
			&& ZEQ_AI_AreAllies(ent,attacker)
			&& !BG_TournamentIsKnockedOut( &ent->client->ps ))
			continue;
		if (ent == owner && ignore->isBlindable)
			continue;
		
		// Find the distance between the perimeter of the entities' bounding box
		// and the explosion's origin.
		for ( i = 0 ; i < 3 ; i++ ) {
			if ( origin[i] < ent->r.absmin[i] ) {
				deltaRadius[i] = ent->r.absmin[i] - origin[i];
			} else if ( origin[i] > ent->r.absmax[i] ) {
				deltaRadius[i] = origin[i] - ent->r.absmax[i];
			} else {
				deltaRadius[i] = 0;
			}
		}

		distance = VectorLength( deltaRadius );
		if ( distance >= radius ) {
			continue;
		}
		if ( ent->client
			&& BG_TournamentIsKnockedOut( &ent->client->ps ) ) {
			if ( CanDamage( ent, origin ) && ignore
				&& ignore->s.weapon == 2 && owner && owner->client
				&& ( owner == ent || ZEQ_AI_AreAllies( ent, owner ) ) ) {
				int energyMs = 100;
				if ( ignore->chargelvl > 0 )
					energyMs += Com_Clamp( 0, 100, ignore->chargelvl ) * 2;
				BG_TournamentApplyReviveEnergy( &ent->client->ps, energyMs );
			}
			continue;
		}

		realDamage = centerDamage;
		if(ignore && !ignore->ascEnergyKind && ignore->splashRadius<ASC_LARGE_BLAST_RADIUS && ignore->s.weapon>0)realDamage*=.70f;
		if(attacker)realDamage=G_SparringDamage(ent->s.number,attacker->s.number,realDamage);

		if(CanDamage(ent, origin)){
			VectorSubtract (ent->r.currentOrigin, origin, dir);
			// push the center of mass higher than the origin so players
			// get knocked into the air more
			dir[2] += 24;
			G_LocationImpact(origin,ent,attacker);
			if(ent->client){
				/* Splash from ki attacks is also energy damage for balance,
				 * but keep the legacy generic channel's other behavior. */
				ent->client->ps.powerLevel[plDamageGeneric] += realDamage * 0.40f;
				if(ent->pain){ent->pain(ent,attacker,realDamage);}
				/*if(ent->client->lasthurt_location == LOCATION_FRONT){
					ent->client->ps.timers[tmBlind] = 10000;
				}*/
			}
		}
	}
	return hitClient;
}


/*
   -----------------------------------
     F I R I N G   F U N C T I O N S
   -----------------------------------
*/


void UserHitscan_Fire (gentity_t *self, g_userWeapon_t *weaponInfo, int weaponNum, vec3_t muzzle, vec3_t forward ) {
	trace_t		tr;
	vec3_t		end;
	gentity_t	*tempEnt;
	gentity_t	*tempEnt2;
	gentity_t	*traceEnt;
	int			i, passent;
	float		rnd;
	float		physics_range;
	// Get the end point
	if ( weaponInfo->physics_range_min != weaponInfo->physics_range_max ) {
		rnd = crandom();
		physics_range = ( 1.0f - rnd ) * weaponInfo->physics_range_min + rnd * weaponInfo->physics_range_max;
	} else {
		physics_range = weaponInfo->physics_range_max;
	}	
	VectorMA (muzzle, physics_range, forward, end);

	// Set the player to not be able of being hurt by this shot
	passent = self->s.number;

	// Note; if bounce is enabled, this will let the projectile bounce a max. of 10 times
	for (i = 0; i < 10; i++) {

		trap_Trace (&tr, muzzle, NULL, NULL, end, passent, MASK_SHOT);
		traceEnt = &g_entities[ tr.entityNum ];
		// snap the endpos to integers, but nudged towards the line
		SnapVectorTowards( tr.endpos, muzzle );

		// Add an explosion event entity, and make it free itself after the event.
		tempEnt = G_Spawn();
		tempEnt->s.eType = ET_GENERAL;
		tempEnt->s.clientNum = self->s.number;
		tempEnt->s.weapon = weaponNum;
		SnapVectorTowards( tr.endpos, tempEnt->s.pos.trBase ); // save net bandwidth
		G_SetOrigin( tempEnt, tr.endpos );

		if ( traceEnt->takedamage && traceEnt->client ) {
			G_AddEvent( tempEnt, EV_MISSILE_HIT, DirToByte( tr.plane.normal ) );
			tempEnt->s.otherEntityNum = traceEnt->s.number;
			
			// Log an accuracy hit for this weapon

		} else if( tr.fraction == 1.0f || tr.surfaceFlags & SURF_NOIMPACT ) {
			G_AddEvent( tempEnt, EV_MISSILE_MISS_AIR, DirToByte( tr.plane.normal ) );
		} else if( tr.surfaceFlags & SURF_METALSTEPS ) {
			G_AddEvent( tempEnt, EV_MISSILE_MISS_METAL, DirToByte( tr.plane.normal ) );
		} else  {
			G_AddEvent( tempEnt, EV_MISSILE_MISS, DirToByte( tr.plane.normal ) );
		}
		tempEnt->freeAfterEvent = qtrue;
		trap_LinkEntity( tempEnt );

		// the final trace endpos will be the terminal point of the rail trail


		// Send railgun beam effect. The client will draw it only if set through the 
		// weapon's scripted graphics clientside, but we _always_ have to send the event.
		tempEnt2 = G_TempEntity( tr.endpos, EV_NULL );
		tempEnt2->s.clientNum = self->s.number;
		tempEnt2->s.weapon = weaponNum;
		VectorCopy( muzzle, tempEnt2->s.origin2 );

		if ( tr.surfaceFlags & SURF_NOIMPACT ) {
			return;
		}
		
        if(traceEnt->vehicleHull)G_VehicleDamage(traceEnt,self,weaponInfo->damage_damage);
		if ( traceEnt->takedamage) {
		G_UserWeaponDamage( traceEnt, self, self, forward, tr.endpos,
							weaponInfo->damage_damage, 0,
							weaponInfo->damage_extraKnockback );
		}
		break;
	}
}


void Release_UserWeapon( gentity_t *self, qboolean altfire ) {
	// Work on primary or alternate fire.
	if ( altfire ) {

		// If the altfired entity exists, then destroy it and null the pointer (just incase).
		if ( self->contAltfire_ent ) {
			G_FreeEntity( self->contAltfire_ent );
			self->contAltfire_ent = NULL;
		}
	} else {
		// If the fired entity exists, then destroy it and null the pointer (just incase).
		if ( self->contFire_ent ) {
			G_FreeEntity( self->contAltfire_ent );
			self->contAltfire_ent = NULL;
		}
	}
}

/*
=================
Fire_UserWeapon
=================
*/
void Fire_UserWeapon( gentity_t *self, vec3_t start, vec3_t dir, qboolean altfire ) {
	gentity_t		*bolt;
	g_userWeapon_t	*weaponInfo;
	float powerScale;
	int homingType;
	vec3_t			muzzle, forward, right, up;
	vec3_t			firingDir, firingStart; // <-- Contain the altered aiming and origin vectors.
	powerScale = ((float)self->client->ps.powerLevel[plCurrent] / 1000.0) * self->client->ps.stats[stEnergyAttack];
	// Get a hold of the weapon we're firing.
	// If altfire is used and it exists, use altfire, else use regular fire
	// Due to the nature of altfire presence detection, the regular fire must
	// always be loaded first. Since this is only one pointer dereference it is
	// negligable.
	weaponInfo = G_FindUserWeaponData( self->s.clientNum, self->s.weapon );
	if ( ( weaponInfo->general_bitflags & WPF_ALTWEAPONPRESENT ) && altfire ) {
		weaponInfo = G_FindUserAltWeaponData( self->s.clientNum, self->s.weapon );
	}

	// Retrieve the muzzle that was set in g_weapons.c
	G_GetMuzzleSettings(muzzle, forward, right, up);


	// Determine the corrected firing angle and firing origin

	VectorCopy( dir, firingDir);
	if ( weaponInfo->firing_angleW_min || weaponInfo->firing_angleW_max ) {
		vec3_t	temp;
		float	rnd;
		float	firing_angleW;

		rnd = crandom(); // <-- between 0.0f and 1.0f
		firing_angleW = ( 1.0f - rnd ) * weaponInfo->firing_angleW_min + rnd * weaponInfo->firing_angleW_max;

		if ( ( self->client->ps.bitFlags & hasFlipOffset ) && weaponInfo->firing_offsetWFlip ) {
			RotatePointAroundVector( temp, up, firingDir, firing_angleW );
		} else {
			RotatePointAroundVector( temp, up, firingDir, -firing_angleW );
		}
		VectorCopy( temp, firingDir );
	}
	if ( weaponInfo->firing_angleH_min || weaponInfo->firing_angleH_max ) {
		vec3_t temp;
		float	rnd;
		float	firing_angleH;

		rnd = crandom(); // <-- between 0.0f and 1.0f
		firing_angleH = ( 1.0f - rnd ) * weaponInfo->firing_angleH_min + rnd * weaponInfo->firing_angleH_max;

		if ( ( self->client->ps.bitFlags & hasFlipOffset ) && weaponInfo->firing_offsetHFlip ) {
			RotatePointAroundVector( temp, right, firingDir, firing_angleH );
		} else {
			RotatePointAroundVector( temp, right, firingDir, -firing_angleH );
		}
		VectorCopy( temp, firingDir );
	}
	VectorNormalize( firingDir );

	VectorCopy( start, firingStart );
	if ( weaponInfo->firing_offsetW_min || weaponInfo->firing_offsetW_max ) {
		float rnd;
		float firing_offsetW;

		rnd = crandom(); // <-- between 0.0f and 1.0f
		firing_offsetW = ( 1.0f - rnd ) * weaponInfo->firing_offsetW_min + rnd * weaponInfo->firing_offsetW_max;

		if ( ( self->client->ps.bitFlags & hasFlipOffset ) && weaponInfo->firing_offsetWFlip ) {
			VectorMA( firingStart, -firing_offsetW, right, firingStart );
		} else {
			VectorMA( firingStart, firing_offsetW, right, firingStart );
		}
	}
	if ( weaponInfo->firing_offsetH_min || weaponInfo->firing_offsetH_max ) {
		float rnd;
		float firing_offsetH;

		rnd = crandom(); // <-- between 0.0f and 1.0f
		firing_offsetH = ( 1.0f - rnd ) * weaponInfo->firing_offsetH_min + rnd * weaponInfo->firing_offsetH_max;

		if ( ( self->client->ps.bitFlags & hasFlipOffset ) && weaponInfo->firing_offsetHFlip ) {
			VectorMA( firingStart, -firing_offsetH, up, firingStart );
		} else {
			VectorMA( firingStart, firing_offsetH, up, firingStart );
		}
	}
	

	/* Primary slot 2 in ToP is precise revive energy. Authored spread and
	 * alternating hand offsets must not move its return arc off the thrower. */
	if ( self->client->ps.persistant[PERS_ASC_TOURNAMENT]
		&& self->s.weapon == 2 && !altfire ) {
		VectorCopy(dir,firingDir);
		VectorNormalize(firingDir);
		if ( fabs(firingDir[2]) > 0.995f )
			VectorSet(firingDir,0,0,firingDir[2] > 0 ? 1 : -1);
		VectorCopy(self->client->ps.origin,firingStart);
		firingStart[2] += self->client->ps.viewheight;
		VectorMA(firingStart,24,firingDir,firingStart);
	}
	if ((self->r.svFlags & SVF_BOT) && weaponInfo->general_type != WPT_NONE)
        ZEQ_AI_CombatRecordPowerFire(self->s.number, self->s.weapon, altfire);
    // Take the necessary steps to configure and fire the weapon.
	switch ( weaponInfo->general_type ) {

	/* MISSILES */

	case WPT_MISSILE:
		bolt = G_Spawn();
		bolt->classname = "rocket";
		bolt->s.eType = ET_MISSILE;
		bolt->ascEnergyKind=weaponInfo->ascEnergyKind;
		if (!bolt->ascEnergyKind && weaponInfo->damage_radius>=ASC_LARGE_BLAST_RADIUS)
			bolt->ascEnergyKind=ASC_ENERGY_LARGE_BLAST;
		bolt->ascEnergyOwnerSession=self->client->pers.ascendantAdminSession;
		bolt->startTimer = level.time + 800;
		bolt->r.svFlags = SVF_USE_CURRENT_ORIGIN;

		// Set the weapon number correct, depending on altfire status.
		if ( !altfire ) {
			bolt->s.weapon = self->s.weapon;
		} else {
			bolt->s.weapon = self->s.weapon + ALTWEAPON_OFFSET;
		}
		bolt->r.ownerNum = self->s.number;
		bolt->s.clientNum = self->s.number;	// <-- clientNum is free on all but ET_PLAYER so
		bolt->parent = self;				//     use it to store the owner for clientside.

		bolt->damage = weaponInfo->damage_damage;
		bolt->splashRadius = weaponInfo->damage_radius;
		bolt->splashDuration = weaponInfo->damage_radiusDuration;
		bolt->extraKnockback = weaponInfo->damage_extraKnockback;
		bolt->impede = weaponInfo->damage_impede;
		bolt->isSwattable = weaponInfo->physics_swat;
		bolt->isDrainable = weaponInfo->physics_drain;
		bolt->isBlindable = weaponInfo->physics_blind;
		if (altfire) {
			bolt->chargelvl = self->client->ps.stats[stChargePercentSecondary];
			self->client->ps.stats[stChargePercentSecondary] = 0; // Only reset it here!
		} else {
			bolt->chargelvl = self->client->ps.stats[stChargePercentPrimary];
			self->client->ps.stats[stChargePercentPrimary] = 0; // Only reset it here!
		}
		bolt->s.powerups = bolt->chargelvl; // Use this free field to transfer chargelvl
		bolt->powerLevelCurrent = bolt->powerLevelTotal = bolt->damage * ((float)bolt->chargelvl / 100.0f) * powerScale;
		bolt->s.dashDir[0] = self->client->ps.attackPowerTotal = bolt->powerLevelTotal; // Use this free field to transfer total power level
		
		bolt->clipmask = MASK_SHOT;
		bolt->target_ent = NULL;
		bolt->takedamage = qtrue;
		self->s.dashDir[2] = 0.0f;
		bolt->count = 0;
		{
			float radius;
			radius = weaponInfo->physics_radius + weaponInfo->physics_radiusMultiplier * (bolt->chargelvl / 100.0f);
			radius = sqrt((radius * radius) / 3); // inverse of Pythagoras
			bolt->radius = radius;
            if (bolt->ascEnergyKind) {
                /* Published radius is also the visible ball radius. Its hull
                 * is linked immediately so a fast counter beam can hit it. */
                radius=Com_Clamp(96,1200,(weaponInfo->physics_radius
                    + weaponInfo->physics_radiusMultiplier*(bolt->chargelvl*.01f))
                    * (bolt->ascEnergyKind==ASC_ENERGY_SPIRIT_BOMB?5.0f:2.45f));
                bolt->s.origin2[2]=radius;
                bolt->radius=0;
                if (bolt->powerLevelCurrent<1)
                    bolt->powerLevelCurrent=bolt->powerLevelTotal=1;
                bolt->s.dashDir[0]=bolt->s.dashDir[1]=bolt->powerLevelCurrent;
            } else radius=1;
			VectorSet( bolt->r.mins, -radius, -radius, -radius );
			VectorSet( bolt->r.maxs, radius, radius, radius );
			VectorCopy( bolt->r.mins, bolt->r.absmin );
			VectorCopy( bolt->r.maxs, bolt->r.absmax );

			bolt->r.contents = CONTENTS_CORPSE; // So we can pass through a missile, but can still fire at it.

			bolt->die = G_DieUserWeapon;			
		}

		bolt->speed = weaponInfo->physics_speed;
		bolt->accel = weaponInfo->physics_acceleration;
		bolt->bounceFrac = weaponInfo->physics_bounceFrac;
		bolt->bouncesLeft = weaponInfo->physics_maxBounces;
		bolt->timesTriggered = 0;
		
		// Configure the type correctly if we're using gravity or acceleration
		// Gravity affection takes precedence over acceleration.
		// FIXME: Can we get both simultaneously?
		if (weaponInfo->physics_gravity > 0) {
			bolt->gravity = (weaponInfo->physics_gravity / 100) * 1000; 
			bolt->s.pos.trType = TR_MAPGRAVITY;
			bolt->s.pos.trDuration = bolt->gravity;
		} else {
			if (bolt->accel != 0.0f) {
				bolt->s.pos.trType = TR_ACCEL;
				bolt->s.pos.trDuration = bolt->accel;
			} else {
				bolt->s.pos.trType = TR_LINEAR;
			}
		}
		
		// move a bit on the very first frame
		bolt->s.pos.trTime = level.time - MISSILE_PRESTEP_TIME;
		VectorCopy( firingStart, bolt->s.pos.trBase );
		VectorCopy( firingStart, bolt->r.currentOrigin );

		VectorCopy( self->client->ps.viewangles, self->s.angles );
		VectorCopy( self->client->ps.viewangles, bolt->s.angles2 );

		VectorScale( firingDir, bolt->speed, bolt->s.pos.trDelta );
		VectorCopy(firingDir,bolt->movedir);
		// This saves network bandwidth.
		SnapVector( bolt->s.pos.trDelta );

		// Set the correct think based on homing properties.
		switch (weaponInfo->homing_type) {
		case HOM_PROX:
			bolt->think = Think_ProxDet;
			bolt->nextthink = level.time + FRAMETIME;
			bolt->homRange = weaponInfo->homing_range;
			break;

		case HOM_GUIDED:
			bolt->think = Think_Guided;
			bolt->nextthink = level.time + FRAMETIME;
			
			// Kill off previously set accel, bounce and gravity. Guided missiles
			// do not accelerate, bounce or experience gravity.
			bolt->accel = 0;
			bolt->bounceFrac = 0;
			bolt->bouncesLeft = 0;
			bolt->gravity = 0;

			// Set guidetarget.
			bolt->s.eFlags |= EF_GUIDED;
			self->client->guidetarget = bolt;
			
			bolt->guided = qtrue;
			break;

		case HOM_REGULAR:
			bolt->think = Think_Homing;
			bolt->nextthink = level.time + FRAMETIME;
			bolt->homRange = weaponInfo->homing_range;
			//bolt->homAccel = weaponInfo->homing_accel;
			break;

		case HOM_CYLINDER:
			bolt->think = Think_CylinderHoming;
			bolt->nextthink = level.time + FRAMETIME;
			bolt->homRange = weaponInfo->homing_range;
			//bolt->homAccel = weaponInfo->homing_accel;
			break;

		case HOM_ARCH:
			bolt->think = Think_NormalMissile;
			bolt->nextthink = level.time + FRAMETIME;

			bolt->bounceFrac = 0;
			bolt->bouncesLeft = 0;
			bolt->accel = 0;
			bolt->gravity = 0;

			{ // Open new block to get some local variables in here
				trace_t	trace;
				vec3_t  begin, mid, end;
				float	length;

				VectorCopy( bolt->s.pos.trBase, begin );
				VectorMA( begin, weaponInfo->homing_range, dir, end );
				trap_Trace( &trace, begin, NULL, NULL, end, self->s.number, MASK_SHOT );
				VectorCopy( trace.endpos, end );

				length = Distance( begin, end );

				VectorMA( begin, length / 2.0f, firingDir, mid );

				bolt->s.pos.trType = TR_ARCH;
				bolt->s.pos.trDuration = 1000.0f * length / weaponInfo->physics_speed;
				VectorCopy( begin, bolt->s.pos.trBase );
				VectorCopy( mid, bolt->s.angles2 );
				VectorCopy( end, bolt->s.pos.trDelta );
			}
			break;

		case HOM_DRUNKEN:
			bolt->think = Think_NormalMissile;
			bolt->nextthink = level.time + FRAMETIME;

			bolt->s.pos.trType = TR_DRUNKEN;
			bolt->s.pos.trDuration = weaponInfo->homing_range;
			break;
		
		case HOM_NONE:
			bolt->think = Think_NormalMissile;
			bolt->nextthink = level.time + FRAMETIME;
			break;

		default:
			// This should never happen!
			break;
		}

		/* Tournament revive energy must be a physical, falling power so the
		 * thrower can launch it upward and time a self-revive on its return. */
		if ( self->client->ps.persistant[PERS_ASC_TOURNAMENT]
			&& bolt->s.weapon == 2 && !altfire ) {
			if ( bolt->guided ) G_ClearGuidedWeaponState( bolt, self );
			bolt->guided = qfalse;
			bolt->s.eFlags &= ~EF_GUIDED;
			bolt->accel = 0;
			bolt->gravity = DEFAULT_GRAVITY;
			bolt->think = Think_NormalMissile;
			bolt->nextthink = level.time + FRAMETIME;
			bolt->s.pos.trType = TR_GRAVITY;
			bolt->s.pos.trDuration = 0;
			bolt->s.pos.trTime = level.time;
			bolt->bounceFrac = 0;
			bolt->bouncesLeft = 0;
			bolt->speed = ASC_REVIVE_PROJECTILE_SPEED;
			VectorScale(firingDir,bolt->speed,bolt->s.pos.trDelta);
			SnapVector(bolt->s.pos.trDelta);
			if ( bolt->maxMissileTime < 12000 ) bolt->maxMissileTime = 12000;
			if ( bolt->splashDuration < 1000 ) bolt->splashDuration = 1000;
			if ( bolt->splashRadius < 96 ) bolt->splashRadius = 96;
		}

		// Set the lifespan of the weapon.
		bolt->missileSpawnTime = level.time;
		bolt->maxMissileTime = weaponInfo->physics_lifetime;
		if ( self->client->ps.persistant[PERS_ASC_TOURNAMENT]
			&& bolt->s.weapon == 2 && !altfire && bolt->maxMissileTime < 12000 ) {
			bolt->maxMissileTime = 12000;
		}
		break; // END OF MISSILE
	
		
	/* BEAMS */

	case WPT_BEAM:
		homingType = weaponInfo->homing_type;
		bolt = G_Spawn();
		bolt->classname = "user_beam";
		bolt->s.eType = ET_BEAMHEAD;
		bolt->r.svFlags = SVF_USE_CURRENT_ORIGIN;
		bolt->startTimer = level.time + 800;
		// Set the weapon number correct, depending on altfire status.
		if ( !altfire ) {
			bolt->s.weapon = self->s.weapon;
		} else {
			bolt->s.weapon = self->s.weapon + ALTWEAPON_OFFSET;
		}

		bolt->r.ownerNum = self->s.number;
		bolt->s.clientNum = self->s.number;	// <-- clientNum is free on all but ET_PLAYER so
		bolt->parent = self;				//     use it to store the owner for clientside.
		VectorCopy( self->client->ps.viewangles, bolt->s.angles ); // store the correct angles
		bolt->damage = weaponInfo->damage_damage;
		bolt->splashRadius = weaponInfo->damage_radius;
		bolt->splashDuration = weaponInfo->damage_radiusDuration;
		bolt->extraKnockback = weaponInfo->damage_extraKnockback;
		bolt->isSwattable = weaponInfo->physics_swat;
		bolt->isDrainable = weaponInfo->physics_drain;
		bolt->isBlindable = weaponInfo->physics_blind;
		if (altfire) {
			bolt->chargelvl = self->client->ps.stats[stChargePercentSecondary];
			self->client->ps.stats[stChargePercentSecondary] = 0;
		} else {
			bolt->chargelvl = self->client->ps.stats[stChargePercentPrimary];
			self->client->ps.stats[stChargePercentPrimary] = 0;
		}
		bolt->s.powerups = bolt->chargelvl;
		bolt->powerLevelCurrent = bolt->powerLevelTotal = bolt->damage * (1.0f+(float)bolt->chargelvl / 100.0f) * powerScale;
		bolt->s.dashDir[0] = self->client->ps.attackPowerTotal = bolt->powerLevelTotal; // Use this free field to transfer total power level
		// FIXME: Hack into the old mod style, since it's still needed for now
		bolt->takedamage = qtrue;
				
		bolt->clipmask = MASK_SHOT;
		bolt->target_ent = NULL;
		self->s.dashDir[2] = 0.0f;
		bolt->count = 0;
		{
			float radius;
			radius = weaponInfo->physics_radius + weaponInfo->physics_radiusMultiplier * (bolt->chargelvl / 100.0f);
			radius = sqrt((radius * radius) / 3); // inverse of Pythagoras
			bolt->radius = radius;
			radius = 1;
			VectorSet( bolt->r.mins, -radius, -radius, -radius );
			VectorSet( bolt->r.maxs, radius, radius, radius );
			VectorCopy( bolt->r.mins, bolt->r.absmin );
			VectorCopy( bolt->r.maxs, bolt->r.absmax );

			bolt->r.contents = CONTENTS_CORPSE; // So we can pass through a missile, but can still fire at it.

			bolt->die = G_DieUserWeapon;			
		}

		bolt->speed = weaponInfo->physics_speed;
		bolt->accel = 0;
		bolt->bounceFrac = 0;
		bolt->bouncesLeft = 0;
		bolt->gravity = 0;
		bolt->s.pos.trType = TR_LINEAR;
		
		VectorScale( dir, bolt->speed, bolt->s.pos.trDelta );
		// This saves network bandwidth.
		SnapVector( bolt->s.pos.trDelta );
		// move a bit on the very first frame
		bolt->s.pos.trTime = level.time - MISSILE_PRESTEP_TIME;
		VectorCopy( start, bolt->s.pos.trBase );
		VectorCopy( start, bolt->r.currentOrigin );
		VectorCopy( firingDir, bolt->movedir );
		VectorCopy( self->client->ps.viewangles, self->s.angles );
		VectorCopy( self->client->ps.viewangles, bolt->s.angles2 );
		if(self->client->ps.lockedTarget > 0){homingType = HOM_GUIDED;}
		// Set the correct think based on homing properties.
		switch (homingType) {
		case HOM_GUIDED:
			bolt->think = Think_Guided;
			bolt->nextthink = level.time + FRAMETIME;

			// Set guidetarget.
			bolt->s.eFlags |= EF_GUIDED;
			self->client->guidetarget = bolt;

			bolt->guided = qtrue;
			break;

		case HOM_ARCH:
		case HOM_PROX:			
		case HOM_REGULAR:
		case HOM_CYLINDER:
		case HOM_NONE:
			bolt->think = Think_NormalMissile;
			bolt->nextthink = level.time + FRAMETIME;
			self->client->guidetarget = bolt;
			bolt->guided = qtrue;			
			break;
		default:
			break;
		}
		bolt->missileSpawnTime = level.time;
		bolt->maxMissileTime = weaponInfo->physics_lifetime;
		break;
	/* HITSCAN */
	case WPT_HITSCAN:
		if ( !altfire ) {
			UserHitscan_Fire( self, weaponInfo, self->s.weapon, firingStart, firingDir );
			self->client->ps.stats[stChargePercentPrimary] = 0;
		} else {
			UserHitscan_Fire( self, weaponInfo, self->s.weapon + ALTWEAPON_OFFSET, firingStart, firingDir );
			self->client->ps.stats[stChargePercentSecondary] = 0;
		}
		break;
	/* GROUNDSKIMMER */
	case WPT_GROUNDSKIM:
		bolt = G_Spawn();
		bolt->classname = "user_groundskim";
		bolt->s.eType = ET_SKIMMER;
		bolt->onGround = qfalse;
		bolt->r.svFlags = SVF_USE_CURRENT_ORIGIN;
		// Set the weapon number correct, depending on altfire status.
		if ( !altfire ) {
			bolt->s.weapon = self->s.weapon;
		} else {
			bolt->s.weapon = self->s.weapon + ALTWEAPON_OFFSET;
		}
		bolt->r.ownerNum = self->s.number;
		bolt->s.clientNum = self->s.number;	// <-- clientNum is free on all but ET_PLAYER so
		bolt->parent = self;				//     use it to store the owner for clientside.
		bolt->damage = weaponInfo->damage_damage;
		bolt->splashRadius = weaponInfo->damage_radius;
		bolt->splashDuration = weaponInfo->damage_radiusDuration;
		bolt->extraKnockback = weaponInfo->damage_extraKnockback;
		if (altfire) {
			bolt->chargelvl = self->client->ps.stats[stChargePercentSecondary];
			bolt->s.powerups = bolt->chargelvl; // Use this free field to transfer chargelvl
			self->client->ps.stats[stChargePercentSecondary] = 0; // Only reset it here!
		} else {
			bolt->chargelvl = self->client->ps.stats[stChargePercentPrimary];
			bolt->s.powerups = bolt->chargelvl; // Use this free field to transfer chargelvl
			self->client->ps.stats[stChargePercentPrimary] = 0; // Only reset it here!
		}
				
		bolt->clipmask = MASK_SHOT;
		bolt->target_ent = NULL;

		bolt->speed = weaponInfo->physics_speed;
		bolt->accel = 0;
		bolt->s.pos.trType = TR_LINEAR;
		
		VectorScale( firingDir, bolt->speed, bolt->s.pos.trDelta );
		// This saves network bandwidth.
		SnapVector( bolt->s.pos.trDelta );
		// move a bit on the very first frame
		bolt->s.pos.trTime = level.time - MISSILE_PRESTEP_TIME;
		VectorCopy( firingStart, bolt->s.pos.trBase );
		VectorCopy( firingStart, bolt->r.currentOrigin );

		// Set the correct think, which for a groundskim is only regular think. 
		bolt->think = Think_NormalMissile;
		bolt->nextthink = level.time + FRAMETIME;

		// Set the lifespan of the weapon.
		bolt->missileSpawnTime = level.time;
		bolt->maxMissileTime = weaponInfo->physics_lifetime;
		break; // END OF MISSILE


	case WPT_FORCEFIELD:
//		bolt = G_Spawn();
//		bolt->classname = "user_forcefield";
//		bolt->s.eType = ET_FORCEFIELD;
		break;


	case WPT_TORCH:
		bolt = G_Spawn();
		bolt->classname = "user_torch";
		bolt->s.eType = ET_TORCH;

		// Set the properties we need for a torch
		bolt->clipmask = MASK_SHOT;
		bolt->target_ent = NULL;
		bolt->r.ownerNum = self->s.number;
		bolt->s.clientNum = self->s.number;

		// Set the weapon number correct, depending on altfire status.
		if ( !altfire ) {
			bolt->s.weapon = self->s.weapon;
		} else {
			bolt->s.weapon = self->s.weapon + ALTWEAPON_OFFSET;
		}

		// Make sure the entity is in the PVS if you should be able to spot part of the torch
		VectorSet( bolt->r.maxs,  weaponInfo->physics_range_max,  weaponInfo->physics_range_max,  weaponInfo->physics_range_max );
		VectorSet( bolt->r.mins, -weaponInfo->physics_range_max, -weaponInfo->physics_range_max, -weaponInfo->physics_range_max );

		// Hijack homRange and homAngle for the torch range and torch width angle.
		// The latter is built from the physics_radius parameter, which contains
		// the radius of the torch cone at the maximum distance, and the physics_range_max
		// parameter, which contains the maximum range of the torch attack.
		bolt->homRange = Q_fabs(weaponInfo->physics_range_max);
		bolt->homAngle = atan2( bolt->homRange, Q_fabs(weaponInfo->physics_radius) ); // NOTE: Keep this in radians

		// Set the movement type for the torch to interpolation.
		bolt->s.pos.trType = TR_INTERPOLATE;
		bolt->s.apos.trType = TR_INTERPOLATE;
		VectorCopy( start, bolt->s.pos.trBase );
		vectoangles( dir, bolt->s.apos.trBase );

		// Hijack trDelta for getting physics_range_max and physics_radius to the client
		bolt->s.pos.trDelta[0] = Q_fabs(weaponInfo->physics_range_max);
		bolt->s.pos.trDelta[1] = Q_fabs(weaponInfo->physics_radius);
	
		// Set the think function that will demolish the torch if it persists too long
		bolt->think = Think_Torch;
		bolt->nextthink = weaponInfo->physics_lifetime;
		break;

	case WPT_TRIGGER:
		{
			gentity_t		*trigTarget;
			trace_t			trace;
			vec3_t			newBase, newDir, traceEnd;
			int				pass_ent, i;
			float			traceDist;
			
			for ( i = 0; i < MAX_GENTITIES; i++ ) {
			
				// Select the entity
				trigTarget = &g_entities[i];
			
				// See if it is affected by the trigger
				if ( !trigTarget->inuse ) {
					continue;
				} else if ( trigTarget->s.eType != ET_MISSILE ) {
					continue;
				} else if ( !altfire && ( trigTarget->s.weapon != self->s.weapon + ALTWEAPON_OFFSET )) {
					continue;
				} else if ( altfire && ( trigTarget->s.weapon != self->s.weapon )) {
					continue;
				} else if (trigTarget->s.clientNum != self->s.number){
					continue;
				}

				// Get the target's current position
				BG_EvaluateTrajectory( &trigTarget->s, &trigTarget->s.pos, level.time, newBase );

				// Don't process any missiles beyond the maximum range of control
				if ( Distance(newBase, start) > weaponInfo->physics_range_max ) {
					continue;
				}

				// Set the target's new starting position and increase its trigger count
				VectorCopy( newBase, trigTarget->s.pos.trBase );
				trigTarget->timesTriggered++;
				 
				// Setup the new directional vector for the triggered weapon.
				VectorSubtract( start, newBase, newDir );
				traceDist = VectorLength( newDir ) + 100000;
	
				VectorScale( dir, traceDist, traceEnd );
				VectorAdd( traceEnd, start, traceEnd );
				
				pass_ent = self->s.number;
				trap_Trace( &trace, start, NULL, NULL, traceEnd, pass_ent, MASK_PLAYERSOLID );
				VectorSubtract( trace.endpos, start, traceEnd );

				VectorAdd( traceEnd, newDir, newDir );
				VectorNormalize( newDir );

				// Set the triggered weapon's new direction and speed
				VectorScale( newDir, weaponInfo->physics_speed, trigTarget->s.pos.trDelta );
				vectoangles( newDir, trigTarget->s.angles );
				trigTarget->s.pos.trTime = level.time;

				// Configure the type correctly if we're using gravity or acceleration
				// Gravity affection takes precedence over acceleration.
				// FIXME: Can we get both simultaneously?
				if (weaponInfo->physics_gravity > 0) {
					trigTarget->accel = 0;
					trigTarget->gravity = (weaponInfo->physics_gravity / 100) * 1000; 
					trigTarget->s.pos.trType = TR_MAPGRAVITY;
					trigTarget->s.pos.trDuration = trigTarget->gravity;
				} else if (weaponInfo->physics_acceleration != 0.0f) {
					trigTarget->gravity = 0;
					trigTarget->accel = weaponInfo->physics_acceleration;
					trigTarget->s.pos.trType = TR_ACCEL;
					trigTarget->s.pos.trDuration = trigTarget->accel;
				} else {
					trigTarget->accel = 0;
					trigTarget->gravity = 0;
					trigTarget->s.pos.trType = TR_LINEAR;
				}
			}
		}
		break;

	case WPT_NONE:
		// We don't need to generate any kind of attack
		break;
	default:
		// Something is not defined right, so don't fire anything as a precaution
		break;
	}
}
/*-----------------------------------------
 E X P L O S I O N   F U N C T I O N S
-----------------------------------------*/
void G_DieUserWeapon(gentity_t *self, gentity_t *inflictor,gentity_t *attacker, int damage, int mod ) {
	if (inflictor == self)
		return;
	self->takedamage = qfalse;
	self->think = G_ExplodeUserWeapon;
	self->nextthink = level.time;
}
void G_ExplodeUserWeapon( gentity_t *self ) {
	// Handles actual detonation of the weapon in question.
	vec3_t dir = { 0, 0, 1};
	vec3_t origin;
	if (self->s.eType==ET_EXPLOSION) return;
	self->clashTarget = NULL;
	G_ClearClashExtensions(self);
	G_ClearHeldPower(self);

	/*
	 * La victoria por impacto llega directamente a esta función y
	 * antes no liberaba a ninguno de los participantes.
	 */
	if ( self->strugglingAttack ) {
		G_EndBeamStruggle( self );
	}

	self->takedamage = qfalse;

	// Terminate guidance
	G_ClearGuidedWeaponState( self, G_UserWeaponOwnerSafe(self) );
	
	// Calculate current position
	BG_EvaluateTrajectory(&self->s,&self->s.pos,level.time,origin);
	SnapVector( origin ); // save net bandwith
	SnapVectorTowards( origin, self->s.pos.trBase ); // save net bandwidth
	G_SetOrigin( self, origin );
	self->s.eType = ET_EXPLOSION;
	self->splashEnd = level.time + self->splashDuration;
	self->splashTimer = level.time;
	if (self->ascEnergyKind) ASC_BeginUltimateWave(self);
	G_AddEvent( self, EV_MISSILE_MISS_AIR, DirToByte( dir ) );
	trap_LinkEntity( self );
}
static void G_BounceUserMissile( gentity_t *self, trace_t *trace ) {
	vec3_t	velocity;
	float	dot;
	int		hitTime;

	// reflect the velocity on the trace plane
	hitTime = level.previousTime + ( level.time - level.previousTime ) * trace->fraction;
	BG_EvaluateTrajectoryDelta( &self->s, &self->s.pos, hitTime, velocity );
	dot = DotProduct( velocity, trace->plane.normal );
	VectorMA( velocity, -2 * dot, trace->plane.normal, self->s.pos.trDelta );

	VectorScale( self->s.pos.trDelta, self->bounceFrac, self->s.pos.trDelta );
	
	// check for stop
	if ( trace->plane.normal[2] > 0.2 && VectorLength( self->s.pos.trDelta ) < 40 ) {
		G_ExplodeUserWeapon ( self );
		return;
	}
	
	VectorAdd( self->r.currentOrigin, trace->plane.normal, self->r.currentOrigin);
	VectorCopy( self->r.currentOrigin, self->s.pos.trBase );
	self->s.pos.trTime = level.time;
}

static void G_HoldUserMissile( gentity_t *self, gentity_t *other ) {
	vec3_t	velocity;
	vec3_t	dir;
	float	dot;
	int		hitTime;

	if(other->s.eType == ET_PLAYER){
		if(self->s.eType == ET_MISSILE){
			VectorCopy(self->s.angles,dir);
		}else{
			/* A beam head is not a client entity. Use the holding defender. */
			if ( !other->client ) return;
			AngleVectors(other->client->ps.viewangles,dir,NULL,NULL);
		}
		hitTime = level.previousTime + ( level.time - level.previousTime ) * 0;
		BG_EvaluateTrajectoryDelta( &self->s, &self->s.pos, hitTime, velocity );
		dot = DotProduct( velocity, dir );
		VectorMA( velocity, -2 * dot, dir, self->s.pos.trDelta );

		VectorScale( self->s.pos.trDelta, self->bounceFrac, self->s.pos.trDelta );

		VectorAdd( self->r.currentOrigin, dir, self->r.currentOrigin);
		VectorCopy( self->r.currentOrigin, self->s.pos.trBase );
	}

	self->s.pos.trTime = level.time;
}

static void G_PushUserMissile( gentity_t *self, gentity_t *other ) {
	vec3_t forward, right, up; 
	vec3_t muzzle;
	float dist;

	// Calculate based on the other player view angles.
	AngleVectors( other->client->ps.viewangles, forward, right, up );
	CalcMuzzlePoint( other, forward, right, up, muzzle );

	// Copy our starting position to the trajectory.
	VectorCopy( self->r.currentOrigin, self->s.pos.trBase );	

	// Setup the new directional vector for the fired weapon.
	VectorSubtract( muzzle, self->r.currentOrigin, muzzle );
	dist = VectorLength( muzzle ) + SOLID_ADD;

	VectorScale( forward, dist, forward );
	VectorAdd( forward, muzzle, muzzle );
	VectorNormalize( muzzle );

	// Set the weapon's direction and speed in the trajectory,
	// and set its angles.
	VectorScale( muzzle, self->speed, forward );
	VectorCopy( forward, self->s.pos.trDelta );
	VectorScale( self->s.pos.trDelta, self->bounceFrac, self->s.pos.trDelta );
	vectoangles( muzzle, self->s.angles );

	// This will save net bandwidth.
	SnapVector( self->s.pos.trDelta );

	self->s.pos.trType = TR_LINEAR;
	self->s.pos.trTime = level.time;
}

static void Think_NormalMissileStrugglePlayer( gentity_t *self ) {
	vec3_t fwd;
	gentity_t	*missileOwner = GetMissileOwnerEntity( self );
	if ( !self->enemy || !self->enemy->inuse || !self->enemy->client
		|| self->enemy->client->pers.connected != CON_CONNECTED
		|| (self->enemy->client->ps.bitFlags & (isDead | isUnconcious | isCrashed))
		|| !missileOwner || !missileOwner->client ) {
		self->strugglingPlayer = qfalse;
		if ( !missileOwner || !missileOwner->client ) self->guided = qfalse;
		G_ExplodeUserWeapon(self);
		return;
	}
	AngleVectors(self->enemy->r.currentAngles, fwd, NULL, NULL);
	VectorNormalize(fwd);
	G_HoldUserMissile(self,self->enemy);
	self->s.dashDir[1] = missileOwner->client->ps.attackPowerCurrent = self->powerLevelCurrent;
	self->bounceFrac = 0.0f;
	self->enemy->client->ps.timers[tmStruggleBlock] += 100;
	if(self->enemy->client->ps.timers[tmStruggleBlock] >= 3000){
		G_ExplodeUserWeapon(self);
		return;
		//if(self->s.eType == ET_MISSILE){self->think = Think_NormalMissileBurnPlayer;}
		//if(self->s.eType == ET_BEAMHEAD){self->think = Think_NormalMissileRidePlayer;}
	}
	self->powerLevelCurrent -= (self->enemy->client->ps.powerLevel[plFatigue] * 0.2) * 0.1;
	if(self->enemy->client->ps.powerLevel[plFatigue] * 0.5 >= (self->powerLevelCurrent)){
		self->s.eType = ET_MISSILE;
		self->think = Think_NormalMissile;
		self->bounceFrac = 0.75;
		G_PushUserMissile(self,self->enemy);
	}
	self->nextthink = level.time + FRAMETIME;
}
static void Think_NormalMissileBurnPlayer( gentity_t *self ) {
	vec3_t fwd;
	gentity_t	*missileOwner = GetMissileOwnerEntity( self );
	AngleVectors(self->enemy->r.currentAngles, fwd, NULL, NULL);
	VectorNormalize(fwd);
	G_HoldUserMissile(self,self->enemy);
	self->s.dashDir[1] = missileOwner->client->ps.attackPowerCurrent = self->powerLevelCurrent;
	self->bounceFrac = 0.0f;
	self->enemy->client->ps.states |= isBurning;
	self->enemy->client->ps.timers[tmBurning] += 100;
	G_UserWeaponDamage(self->enemy,self,missileOwner,fwd,self->s.origin,self->powerLevelCurrent / 15.0,0,self->extraKnockback);
	if(self->enemy->client->ps.timers[tmBurning] >= 1500){
		self->freeAfterEvent = qtrue;
		self->enemy->client->ps.states &= ~isBurning;
	}
	self->nextthink = level.time + FRAMETIME;
}
static void Think_NormalMissileRidePlayer( gentity_t *self ){
	vec3_t fwd;
	gentity_t	*missileOwner = GetMissileOwnerEntity( self );
	AngleVectors(self->enemy->r.currentAngles, fwd, NULL, NULL);
	VectorNormalize(fwd);
	self->s.dashDir[1] = missileOwner->client->ps.attackPowerCurrent = self->powerLevelCurrent;
	self->bounceFrac = 0.0f;
	self->enemy->client->ps.states |= isRiding;
	self->enemy->client->ps.timers[tmRiding] += 100;
	G_UserWeaponDamage(self->enemy,self,missileOwner,fwd,self->s.origin,self->powerLevelCurrent / 25.0,0,self->extraKnockback);
	if(self->enemy->client->ps.timers[tmRiding] >= 2500){
		self->freeAfterEvent = qtrue;
		self->enemy->client->ps.states &= ~isRiding;
		//self->enemy->client->ps.states |= canRideEscape;
	}
	self->nextthink = level.time + FRAMETIME;
}
/* 
============
G_LocationImpact
============
*/
void G_LocationImpact(vec3_t point, gentity_t* targ, gentity_t* attacker) {
	vec3_t attackPath;
	vec3_t attackAngle;
	int clientRotation;
	int attackRotation;	// Degrees rotation around client.
	int impactRotation;	// used to check back of head vs. face
	if ( !targ || !targ->client ) {
		return;
	}
	VectorSubtract(targ->r.currentOrigin, point, attackPath); 
	vectoangles(attackPath, attackAngle);
	clientRotation = targ->client->ps.viewangles[YAW];
	attackRotation = attackAngle[YAW];
	impactRotation = abs(clientRotation-attackRotation);
	impactRotation += 45; // just to make it easier to work with
	impactRotation = impactRotation % 360; // Keep it in the 0-359 range
	if (impactRotation < 90)
		targ->client->lasthurt_location = LOCATION_BACK;
	else if (impactRotation < 180)
		targ->client->lasthurt_location = LOCATION_RIGHT;
	else if (impactRotation < 270)
		targ->client->lasthurt_location = LOCATION_FRONT;
	else if (impactRotation < 360)
		targ->client->lasthurt_location = LOCATION_LEFT;
	else
		targ->client->lasthurt_location = LOCATION_NONE;
}

/* Held energy retains the existing broad test eligibility. Lifecycle cleanup
 * must not leave an orphaned hold pose after a real hit or entity removal. */
static void Think_ParriedBall( gentity_t *self ) {
	gentity_t *defender = self->enemy;
	gentity_t *original = ASC_HeldOriginalOwner(self);
	vec3_t forward, position, aim;
	trace_t trace;
	if ( !ASC_HeldCanContinue(self) ) {
		if (self->ascEnergyKind && ASC_UltimateOwner(self)) {
			G_ExplodeUserWeapon(self);
			return;
		}
		G_ClearHeldPower(self);
		G_FreeEntity(self);
		return;
	}
	AngleVectors(defender->client->ps.viewangles,forward,NULL,NULL);
	if (self->ascEnergyKind && (level.time>=self->timestamp
		|| !(defender->client->pers.cmd.buttons & BUTTON_BLOCK))) {
		G_ExplodeUserWeapon(self);
		return;
	}
	if ( defender->client->ps.timers[tmParryPose] < -250
		&& level.time >= self->timestamp ) {
		playerState_t *ps = &defender->client->ps;
		int damage = self->powerLevelCurrent > 0 ? self->powerLevelCurrent : 1;
		G_ClearHeldPower(self);
		ps->timers[tmParryPose] = 0;
		self->s.time2 = self->s.generic1 = 0;
		if (ps->powerups[PW_GUARD_CONTACT]>0) ps->powerups[PW_GUARD_CONTACT]=0;
		ps->bitFlags &= ~(usingBlock | usingMelee | isPreparing);
		VectorScale(forward,-1,aim);
		if ( original && original->inuse && original->client
			&& original->client->pers.connected == CON_CONNECTED ) {
			G_UserWeaponDamage(defender,self,original,aim,self->r.currentOrigin,damage,0,2500);
		} else {
			ps->powerLevel[plDamageFromEnergy] += damage;
			ps->persistant[PERS_ATTACKER] = ENTITYNUM_WORLD;
		}
		ps->timers[tmKnockback] = 2500;
		ps->knockBackDirection = 5;
		ps->powerups[PW_KNOCKBACK_SPEED] = 1000;
		self->strugglingPlayer = qfalse;
		/* Damage was applied once above; explosion is only the impact visual. */
		self->powerLevelCurrent = 0;
		G_ExplodeUserWeapon(self);
		return;
	}
	VectorCopy(defender->client->ps.origin,position);
	position[2] += defender->client->ps.viewheight;
	VectorMA(position,48,forward,aim);
	trap_Trace(&trace,position,NULL,NULL,aim,defender->s.number,MASK_SOLID);
	if ( trace.startsolid || trace.allsolid ) {
        if (self->ascEnergyKind) {
            G_ExplodeUserWeapon(self);
            return;
        }
		G_ClearHeldPower(self);
		G_FreeEntity(self);
		return;
	}
	VectorCopy(trace.endpos,position);
	G_SetOrigin(self,position);
	if ((self->ascEnergyKind && !ASC_UltimateReturnReady(self,defender))
		|| (!self->ascEnergyKind && level.time<self->timestamp
			&& defender->client->ps.timers[tmParryPose]<-250)) {
		self->nextthink = level.time + FRAMETIME;
		trap_LinkEntity(self);
		return;
	}
	if ( original && original != defender && original->inuse && original->client
		&& original->client->pers.connected == CON_CONNECTED
		&& original->client->sess.sessionTeam != TEAM_SPECTATOR
		&& original->client->ps.powerLevel[plHealth] > 0
		&& !ZEQ_AI_AreAllies(defender,original)
		&& !(original->client->ps.bitFlags & (isDead | isUnconcious | usingZanzoken)) ) {
		VectorCopy(original->client->ps.origin,aim);
		aim[2] += original->client->ps.viewheight;
		trap_Trace(&trace,position,NULL,NULL,aim,defender->s.number,MASK_SHOT);
		if ( trace.fraction >= 1 || trace.entityNum == original->s.number ) {
			VectorSubtract(aim,position,forward);
			VectorNormalize(forward);
		}
	}
	/* Ownership for damage/collision changes; clientNum stays the original
	 * graphics/weapon source so reflection never reads a different moveset. */
	G_ClearClashExtensions(self);
	G_ClearHeldPower(self);
	if (self->ascEnergyKind) {
		self->ascEnergyOwnerSession=defender->client->pers.ascendantAdminSession;
		self->s.time=self->s.otherEntityNum=self->s.otherEntityNum2=0;
		self->s.dashDir[2]=0;
		G_Printf("ASC ENERGY returned projectile=%d defenders=3\n",self->s.number);
	}
	/* One reward per defender even if this projectile is returned repeatedly. */
	if (!self->ascKiParryAwarded[defender->s.number]) {
		BG_KiReserveEarn(&defender->client->ps);
		self->ascKiParryAwarded[defender->s.number] = 1;
	}
	self->parent = defender;
	self->s.time2 = self->s.generic1 = 0;
	self->r.ownerNum = defender->s.number;
	if (self->ascEnergyKind) self->r.contents=CONTENTS_CORPSE;
	self->enemy = NULL;
	self->strugglingPlayer = qfalse;
	self->clipmask = MASK_SHOT;
	self->count = 0;
	self->s.pos.trType = TR_LINEAR;
	self->s.pos.trTime = level.time;
	VectorScale(forward,self->speed,self->s.pos.trDelta);
	vectoangles(forward,self->s.angles);
	SnapVector(self->s.pos.trDelta);
	self->think = Think_NormalMissile;
	self->nextthink = level.time + FRAMETIME;
	defender->client->ps.timers[tmParryPose] = -250;
	defender->client->ps.powerups[PW_KNOCKBACK_SPEED] = 0;
	BG_ApplyParryAnimation(&defender->client->ps);
	trap_LinkEntity(self);
}

static qboolean G_TryBallParry( gentity_t *self, gentity_t *defender ) {
	playerState_t *ps = &defender->client->ps;
	gentity_t *owner;
	int cost;
	/* Broad testing mode: any incoming projectile/beam head can be caught.
	 * Never steal an entity already participating in a beam-vs-beam struggle. */
	if ( (self->s.eType != ET_MISSILE && self->s.eType != ET_BEAMHEAD)
		|| self->clashTarget == defender
		|| self->strugglingAttack || self->strugglingPlayer
		|| ps->timers[tmParryPose] < 0
		|| !(ps->bitFlags & usingBlock) || ps->weaponstate != WEAPON_READY
		|| ps->timers[tmFreeze] > 0 || ps->timers[tmKnockback] > 0
		/* Do not charge/detach a hold that its first think must cancel. */
		|| ps->timers[tmImpede] > 0
		|| ps->powerLevel[plDamageFromMelee] > 0
		|| ps->powerLevel[plDamageFromEnergy] > 0
		|| ps->powerLevel[plDamageGeneric] > 0
		|| (ps->bitFlags & (usingMelee | isDead | isUnconcious | isCrashed |
			isStruggling | isTransforming | usingZanzoken | usingSoar)) ) return qfalse;
	/* Flat test cost, independent of the incoming attack's power. */
	cost = (int)(ps->powerLevel[plMaximum]*0.03f);
	if ( cost < 1 ) cost = 1;
	if ( ps->powerLevel[plFatigue]-ps->powerLevel[plUseFatigue] <= cost ) return qfalse;
	owner = ASC_HeldFindOwner(self);
	if ( !owner || !owner->client || (self->ascEnergyKind
		&& (owner==defender || ZEQ_AI_AreAllies(owner,defender) || !ASC_UltimateOwner(self)))) return qfalse;
	G_ClearGuidedWeaponState( self, owner );
	/* Detach beam/guidance before it can fight the captured trajectory. */
	self->guided = qfalse;
	self->s.eType = ET_MISSILE;
	self->gravity = self->accel = 0;
	if ( self->speed < 400 ) self->speed = 400;
	ps->powerLevel[plUseFatigue] += cost;
	ps->timers[tmParryWindow] = -900;
	ps->timers[tmParryPose] = self->ascEnergyKind ? -(ASC_ULTIMATE_HOLD_MS+300) : -4250;
	ps->powerups[PW_KNOCKBACK_SPEED] = (int)Com_Clamp(80,420,
		80.0f + (float)self->powerLevelCurrent * 280.0f /
		(ps->powerLevel[plMaximum] > 0 ? ps->powerLevel[plMaximum] : 1));
	BG_ApplyParryAnimation(ps);
	if (ps->powerups[PW_GUARD_CONTACT]>0) ps->powerups[PW_GUARD_CONTACT]=0;
	VectorClear(ps->velocity);
	self->enemy = defender;
	self->clashTarget = NULL;
	self->clashDamageMultiplier = 0;
	ASC_HeldRecord(self,defender,owner);
	self->s.time2 = ASC_HELD_POWER_VISUAL_TAG;
	self->s.generic1 = defender->s.number+1;
	self->strugglingPlayer = qtrue;
	self->clipmask = 0;
	if (self->ascEnergyKind) self->r.contents=0;
	self->s.pos.trType = TR_STATIONARY;
	VectorClear(self->s.pos.trDelta);
	self->timestamp = level.time + (self->ascEnergyKind ? ASC_ULTIMATE_HOLD_MS : 4000);
	G_Printf("ASC HOLD captured player=%d projectile=%d deadline=4000ms\n",
		defender->s.number,self->s.number);
	self->think = Think_ParriedBall;
	self->nextthink = level.time + FRAMETIME;
	return qtrue;
}

static void ASC_ImpactUltimateFighter(gentity_t *power,gentity_t *fighter,vec3_t contact) {
    gentity_t *owner=ASC_UltimateOwner(power);
    vec3_t toward, forward;
    if (!owner || !ASC_EnergyAlive(fighter) || !fighter->takedamage || fighter==owner
        || ZEQ_AI_AreAllies(owner,fighter) || BG_TournamentIsKnockedOut(&fighter->client->ps)
        || (fighter->client->ps.eFlags & EF_SPAWN_PROTECTED)
        || (fighter->client->ps.bitFlags & usingZanzoken)) return;
    VectorSubtract(contact,fighter->r.currentOrigin,toward);
    if (VectorNormalize(toward)<1) {
        VectorNormalize2(power->s.pos.trDelta,toward);
        VectorNegate(toward,toward);
    }
    AngleVectors(fighter->client->ps.viewangles,forward,NULL,NULL);
    G_SetOrigin(power,contact);
    if (DotProduct(toward,forward)>.25f && G_TryBallParry(power,fighter)) {
        trap_LinkEntity(power);
        return;
    }
    G_ExplodeUserWeapon(power);
    VectorNegate(toward,toward);
    ASC_DamageUltimate(power,owner,fighter,toward,1.0f,
        ASC_GuardsUltimate(&fighter->client->ps,toward));
}

/* Sweep the visible body of the ball without extending that hull into the
 * floor, the sky or its owner. World traces still occlude each candidate. */
static gentity_t *ASC_SweepUltimateFighters(gentity_t *power,const vec3_t start,
    const vec3_t end,vec3_t contact) {
    gentity_t *owner=ASC_UltimateOwner(power), *best=NULL;
    vec3_t segment, center, radial, point;
    float a, bestFraction=1;
    int i;
    VectorSubtract(end,start,segment);
    a=DotProduct(segment,segment);
    for (i=0;i<level.maxclients;i++) {
        gentity_t *fighter=&g_entities[i];
        float b,c,r,disc,fraction;
        if (!ASC_EnergyAlive(fighter) || !fighter->takedamage || fighter==owner
            || fighter->client->noclip || ZEQ_AI_AreAllies(owner,fighter)
            || BG_TournamentIsKnockedOut(&fighter->client->ps)
            || (fighter->client->ps.eFlags & EF_SPAWN_PROTECTED)
            || (fighter->client->ps.bitFlags & usingZanzoken)) continue;
        VectorAdd(fighter->r.absmin,fighter->r.absmax,center);
        VectorScale(center,.5f,center);
        r=Com_Clamp(96,1200,power->s.origin2[2])+24;
        VectorSubtract(start,center,radial);
        c=DotProduct(radial,radial)-r*r;
        if (c<=0) fraction=0;
        else {
            b=DotProduct(radial,segment);
            disc=b*b-a*c;
            if (a<1 || b>=0 || disc<0) continue;
            fraction=(-b-sqrt(disc))/a;
        }
        if (fraction<0 || fraction>=bestFraction) continue;
        VectorMA(start,fraction,segment,point);
        if (!CanDamage(fighter,point)) continue;
        bestFraction=fraction;
        best=fighter;
        VectorCopy(point,contact);
    }
    return best;
}

// Handles impact of the weapon with map geometry or entities.
static void ASC_DisperseTransformPower(gentity_t *power,vec3_t position) {
	gentity_t *effect;
	vec3_t up={0,0,1};
	G_ClearGuidedWeaponState(power,G_UserWeaponOwnerSafe(power));
	G_ClearHeldPower(power);
	effect=G_TempEntity(position,EV_MISSILE_MISS_AIR);
	effect->s.weapon=power->s.weapon;
	effect->s.clientNum=power->s.clientNum;
	effect->s.eventParm=DirToByte(up);
	G_FreeEntity(power);
}

/* Test the visible segment up to the regular world contact. The wave cannot
 * intercept a projectile on the other side of solid terrain. */
static qboolean ASC_TransformSweep(gentity_t *power,gentity_t *owner,
	const vec3_t start,const vec3_t end) {
	vec3_t step, toFighter, contact, best;
	float lengthSquared, along, earliest=2.0f;
	int i;
	trace_t sight;
	VectorSubtract(end,start,step);
	lengthSquared=VectorLengthSquared(step);
	for (i=0;i<level.maxclients;i++) {
		gentity_t *fighter=&g_entities[i];
		playerState_t *ps;
		if (!fighter->inuse || !fighter->client || fighter==owner
			|| (owner && ZEQ_AI_AreAllies(fighter,owner))) continue;
		ps=&fighter->client->ps;
		if (!(ps->eFlags & EF_TRANSFORM_WAVE) || ps->timers[tmTransform]<=1
			|| ps->powerLevel[plHealth]<=0) continue;
		VectorSubtract(ps->origin,start,toFighter);
		along=lengthSquared>0 ? Com_Clamp(0,1,DotProduct(toFighter,step)/lengthSquared) : 0;
		if (along>=earliest) continue;
		VectorMA(start,along,step,contact);
		if (DistanceSquared(contact,ps->origin)>=ASC_TRANSFORM_WAVE_RADIUS*ASC_TRANSFORM_WAVE_RADIUS) continue;
		trap_Trace(&sight,ps->origin,NULL,NULL,contact,i,MASK_SOLID);
		if (sight.startsolid || sight.fraction<1.0f) continue;
		VectorCopy(contact,best);
		earliest=along;
	}
	if (earliest>1.0f) return qfalse;
	ASC_DisperseTransformPower(power,best);
	return qtrue;
}

static void G_EnergyTerrainChips(trace_t *trace) {
	gentity_t *chips;
	if (trace->entityNum != ENTITYNUM_WORLD || (trace->surfaceFlags & (SURF_NOIMPACT | SURF_SKY))
		|| VectorLengthSquared(trace->plane.normal) < 0.5f) return;
	chips = G_TempEntity(trace->endpos,EV_ENERGY_TERRAIN_CHIPS);
	chips->s.eventParm = DirToByte(trace->plane.normal);
}

void G_ImpactUserWeapon(gentity_t *self,trace_t *trace){
	gentity_t		*other;
	qboolean		hitClient = qfalse;
	vec3_t	velocity;
	int radius;
	other = &g_entities[trace->entityNum];
    if(other->vehicleHull){
        float power=self->powerLevelCurrent>0 ? self->powerLevelCurrent : self->damage;
        if(self->clashDamageMultiplier>1)power*=self->clashDamageMultiplier;
        self->directVehicleHit=(other->s.time2==SKY_CLIP && other->parent?other->parent:other)->s.number+1;
        G_VehicleDamage(other,G_UserWeaponOwnerSafe(self),power);
        VectorMA(trace->endpos,2,trace->plane.normal,velocity);
        G_SetOrigin(self,velocity);
        G_ExplodeUserWeapon(self);
        return;
    }
	/*
	 * Normally CONTENTS_BODY prevents this trace from ever selecting an
	 * active Zanzoken user.  If activation and impact share a server frame,
	 * leave the attack alive so it can continue past the afterimage instead
	 * of exploding against an invisible target.
	 */
	if(other->client && ((other->client->ps.bitFlags & usingZanzoken)
		|| (other->client->ps.eFlags & EF_SPAWN_PROTECTED))){
		return;
	}
	if (other->client && ASC_TransformStopsEnergy(other->client,self,self->damage)) {
		ASC_DisperseTransformPower(self,trace->endpos);
		return;
	}
	if (self->ascEnergyKind && other->client) {
        ASC_ImpactUltimateFighter(self,other,trace->endpos);
        return;
    }
	G_LocationImpact(trace->endpos,other,GetMissileOwnerEntity(self));
	//G_Printf("Attack's power level is : %i\n",self->powerLevelCurrent);
	// Initiate Player Interaction
	if(other->s.eType == ET_PLAYER){
		SnapVectorTowards( trace->endpos, self->s.pos.trBase );
		G_SetOrigin( self, trace->endpos );
		/* Guard can still reduce damage, but the defeated fighter cannot
		 * turn the finishing hit into a second struggle or catch. */
		if(self->clashTarget != other && (other->client->ps.bitFlags & usingBlock)
			&& other->client->lasthurt_location == LOCATION_FRONT){
			if ( G_TryBallParry(self,other) ) return;
			if (self->ascEnergyKind) { G_ExplodeUserWeapon(self); return; }
			if(self->isSwattable){
				/* Eligible straight balls never silently use instant swat:
				 * capture succeeds, or ordinary blocked impact handles failure. */
				if ( self->s.eType == ET_MISSILE && !self->guided
					&& self->s.pos.trType == TR_LINEAR
					&& self->think == Think_NormalMissile ) {
					G_ExplodeUserWeapon(self);
					return;
				}
				/* A normal swat also has a throw pose, but no capture window. */
				other->client->ps.timers[tmParryPose] = -250;
				BG_ApplyParryAnimation(&other->client->ps);
				self->bounceFrac = 1.0f;
				G_PushUserMissile(self, other);
				return;
			}
			else{
				self->strugglingPlayer = qtrue;
				self->enemy = other;
				self->enemy->client->ps.timers[tmStruggleBlock] = 0;
				self->think = Think_NormalMissileStrugglePlayer;
				self->nextthink = level.time;
				if(!other->client->ps.lockedTarget){
					gentity_t *owner = GetMissileOwnerEntity(self);
					/* lockedTarget stores player index + 1, never a missile id. */
					if ( owner && owner != other && owner->inuse && owner->client
						&& owner->client->pers.connected == CON_CONNECTED
						&& !(owner->client->ps.bitFlags & (isDead | isUnconcious)) ) {
						other->client->ps.lockedTarget = (int)(owner-g_entities)+1;
						other->client->ps.lockedPlayer = &owner->client->ps;
						other->client->ps.lockedPosition = &owner->r.currentOrigin;
					}
				}
				return;
			}
		}
		else if(self->s.eType == ET_MISSILE){
			if(self->isSwattable){
				if(self->clashTarget != other && ((self->powerLevelCurrent * 10) < other->client->ps.powerLevel[plFatigue]) && other->client->ps.bitFlags & usingAlter){
					self->freeAfterEvent = qtrue;
					return;
				}
				//Do Explosion Below
			}
			else{
				/*self->enemy = other;
				self->enemy->client->ps.timers[tmBurning] = 0;
				self->think = Think_NormalMissileBurnPlayer;
				self->nextthink = level.time;
				return;*/
			}
		}
		else if(self->s.eType == ET_BEAMHEAD && !(other->client->ps.states & isRiding)){
			/*self->enemy = other;
			self->enemy->client->ps.timers[tmRiding] = 0;
			self->think = Think_NormalMissileRidePlayer;
			self->nextthink = level.time;
			return;*/
		}
	}
	// Initiate Attack Interaction
	else if (ASC_ClashProjectile(self) && ASC_ClashProjectile(other)) {
		if (!ASC_TryReinforce(self,other)) G_StartBeamStruggle(self,other,DirToByte(trace->plane.normal),trace->endpos);
		return;
	}
	else if (self->ascEnergyKind && other->s.eType==ET_MISSILE) {
		G_ExplodeUserWeapon(self);
		return;
	}
	else if(self->s.eType == ET_MISSILE){
		//G_Printf("I am definitely a missile!\n");
		if(other->s.eType == ET_BEAMHEAD){
			//G_Printf("Their Beam absorbed our missile!\n");
			other->powerLevelCurrent += self->powerLevelCurrent;
			self->freeAfterEvent = qtrue;
			return;
		}
		else if(other->s.eType == ET_MISSILE){
			if(other->isSwattable){
				if(!self->isSwattable){
					//G_Printf("Our missile absorbed their swattable!\n");
					self->powerLevelCurrent += other->powerLevelCurrent;
					other->freeAfterEvent = qtrue;
					return;
				}
				else{
					//G_Printf("Swattables collide explosion!\n");
				}
			}
			else{
				if(other->powerLevelCurrent >= self->powerLevelCurrent){
					//G_Printf("Our missile absorbed their weaker missile!\n");
					other->powerLevelCurrent += self->powerLevelCurrent;
					self->freeAfterEvent = qtrue;
				}
				return;
			}
		}
	}
	else if(self->s.eType == ET_BEAMHEAD){
		if(other->s.eType == ET_BEAMHEAD){
			G_StartBeamStruggle(
				self,
				other,
				DirToByte( trace->plane.normal ),
				trace->endpos
			);
			return;
		}
		else if(other->s.eType == ET_MISSILE){return;}
	}
	/* Solid map geometry detonates the shot at its contact point. */
	if (trace->entityNum == ENTITYNUM_WORLD) {
		G_EnergyTerrainChips(trace);
		if (self->ascEnergyKind && self->s.eType != ET_EXPLOSION &&
		    !(trace->surfaceFlags & (SURF_SKY | SURF_NOIMPACT))) {
			gentity_t *quake = G_TempEntity(trace->endpos,EV_EARTHQUAKE);
			quake->r.svFlags |= SVF_BROADCAST;
			quake->s.time = 1;
			VectorSet(quake->s.angles,1.2f,.08f,.9f);
			quake->s.angles2[0] = 720;
			quake->s.angles2[1] = Com_Clamp(3600,10000,2200+self->splashRadius*.5f);
		}
		VectorMA(trace->endpos,2,trace->plane.normal,velocity);
		G_SetOrigin(self,velocity);
		G_ExplodeUserWeapon(self);
		return;
	}
	// Bounce off the world
	if (self->ascEnergyKind && (other->client || !other->takedamage)) {
		VectorMA(trace->endpos,2,trace->plane.normal,velocity);
		G_SetOrigin(self,velocity);
		G_ExplodeUserWeapon(self);
		return;
	}
	if(self->bounceFrac && self->bouncesLeft && !other->takedamage){
		G_BounceUserMissile(self, trace);
		self->bouncesLeft--;
		return;
	}
	// Hit a player or the world
	else if(other->client || !other->takedamage){ 
		self->takedamage = qtrue;
		if(other->takedamage && self->damage) {
			BG_EvaluateTrajectoryDelta(&self->s, &self->s.pos, level.time, velocity);
			if(VectorLength( velocity ) == 0){
				velocity[2] = 1;
			}
			G_UserWeaponDamage(other,self,GetMissileOwnerEntity(self),velocity,self->s.origin,self->clashDamageMultiplier
				? self->clashDamageMultiplier*(int)Com_Clamp(0,536870880,self->powerLevelCurrent)
				: self->powerLevelCurrent,0,self->extraKnockback);
		}
	}
	// Explode
	if(!(other->takedamage) || (other->s.eType == ET_PLAYER)){
		if (self->ascEnergyKind) {
			G_SetOrigin(self,trace->endpos);
			G_ExplodeUserWeapon(self);
			return;
		}
		/*
		 * Esta es la ruta normal cuando el beam ganador alcanza al
		 * jugador. No llama a G_ExplodeUserWeapon, por lo que debe
		 * cerrar el choque explícitamente antes de cambiar de tipo.
		 */
		if ( self->strugglingAttack ) {
			G_EndBeamStruggle( self );
		}

		self->clashTarget = NULL;
		G_ClearGuidedWeaponState( self, G_UserWeaponOwnerSafe(self) );
		if(other->takedamage && other->client){
			G_AddEvent( self, EV_MISSILE_HIT, DirToByte( trace->plane.normal ) );
			self->s.otherEntityNum = other->s.number;
		}
		else if(trace->surfaceFlags & SURF_METALSTEPS){G_AddEvent( self, EV_MISSILE_MISS_METAL, DirToByte( trace->plane.normal ) );}
		else{G_AddEvent( self, EV_MISSILE_MISS, DirToByte( trace->plane.normal ) );}
		SnapVectorTowards( trace->endpos, self->s.pos.trBase );
		G_SetOrigin( self, trace->endpos );
		self->powerLevelCurrent *= 0.5;
		//G_Printf("It's explosion time!\n");
		self->s.eType = ET_EXPLOSION;
		self->splashEnd = level.time + self->splashDuration;
		self->splashTimer = level.time + 100;
		trap_LinkEntity(self);
	}
}
// Wrapper function to safely remove a user weapon, incase
// things like fading trails need to be handled.
void G_DetachUserWeapon (gentity_t *self) {
	if ( !self || !self->inuse ) {
		return;
	}

	if (self->ascClashLead) {
		G_FreeEntity(self);
		return;
	}

	/*
	 * Una detonación accidental no puede cortar la apertura del
	 * choque. Después del mínimo vuelve a permitirse cancelar.
	 */
	if (
		self->strugglingAttack
		&& level.time < self->timestamp
	) {
		return;
	}

	if ( self->strugglingAttack ) {
		G_EndBeamStruggle( self );
	}

	if (self->powerLevelCurrent > 0 && (self->s.eType == ET_BEAMHEAD
		|| (self->s.eType == ET_MISSILE && (self->s.eFlags & EF_GUIDED)))) {
		self->guided = qfalse;
		self->s.eFlags &= ~EF_GUIDED;
		G_ClearGuidedWeaponState( self, G_UserWeaponOwnerSafe(self) );
		self->s.eType = ET_MISSILE;
		self->think = Think_NormalMissile;
	}
}
void G_RemoveUserWeapon (gentity_t *self) {
	gentity_t *other;
	gentity_t *selfOwner;
	gentity_t *otherOwner;

	if ( !self || !self->inuse ) {
		return;
	}

	other = self->enemy;

	if (
		self->strugglingAttack
		|| (
			other
			&& other->inuse
			&& other->s.eType == ET_BEAMHEAD
			&& other->strugglingAttack
		)
	) {
		G_EndBeamStruggle( self );
	}

	selfOwner = G_UserWeaponOwnerSafe( self );
	otherOwner = G_UserWeaponOwnerSafe( other );

	if ( selfOwner && selfOwner->client ) {
		selfOwner->client->ps.bitFlags &=
			~isStruggling;
	}

	if ( otherOwner && otherOwner->client ) {
		otherOwner->client->ps.bitFlags &=
			~isStruggling;

		if (
			otherOwner->client->ps.lockedTarget
			>= MAX_CLIENTS
		) {
			otherOwner->client->ps.lockedPosition = NULL;
			otherOwner->client->ps.lockedTarget = 0;
		}
	}

	if ( other && other->inuse ) {
		other->strugglingAttack = qfalse;
		other->s.dashDir[2] = 0.0f;
	}

	self->strugglingAttack = qfalse;
	self->s.dashDir[2] = 0.0f;

	G_ClearGuidedWeaponState( self, G_UserWeaponOwnerSafe(self) );
	if (self->s.eType == ET_BEAMHEAD && self->powerLevelCurrent > 0 && (!self->strugglingAllyAttack || !self->strugglingAttack || !self->strugglingPlayer)) {
		G_ExplodeUserWeapon ( self );
		return;
	}
	G_FreeEntity( self );
}

void Missile_Smooth (gentity_t *ent, vec3_t origin, trace_t *tr) {
	int touch[MAX_GENTITIES];
	vec3_t mins, maxs;
	int num;

	num = trap_EntitiesInBox( mins, maxs, touch, MAX_GENTITIES);
	VectorAdd(origin,ent->r.mins, mins);
	VectorAdd(origin,ent->r.maxs, maxs);
	VectorCopy(origin,ent->s.pos.trBase);
	ent->s.pos.trTime = level.time;
}

/*
   -----------------------------------------
     R U N   F R A M E   F U N C T I O N S
   -----------------------------------------
*/
void G_RunUserExplosion(gentity_t *ent) {
	int radius,power;
	float step;
	if (ent->s.time2==ASC_ULTIMATE_WAVE_TAG) {
		ASC_RunUltimateWave(ent);
		return;
	}
	if(level.time > ent->splashTimer && ent->powerLevelCurrent > 0){
		ent->splashTimer = level.time + 100;
		step = (1.0 - ((float)ent->splashEnd - (float)level.time) / (float)ent->splashDuration);
		radius = step * ent->splashRadius;
		power = (ent->powerLevelCurrent * (100.0/(float)ent->splashDuration));
		if (ent->clashDamageMultiplier) power = ent->clashDamageMultiplier*(int)Com_Clamp(0,536870880,power);
		//G_Printf("Explosion power : %i\n",power);
		G_UserRadiusDamage(ent->r.currentOrigin,GetMissileOwnerEntity(ent),ent,power,radius,ent->extraKnockback);
	}
	if(level.time >= ent->splashEnd || ent->powerLevelCurrent <= 0){
		ent->freeAfterEvent = qtrue;
	}
}
/* The loser is free to move as soon as the clash ends. Aim each sweep at
 * the current collision box, with normal world/body collision and a finite
 * lifetime. A respawn, spectator switch or Zanzoken drops the tracking. */
static qboolean G_ClashFinisherStep(gentity_t *shot,gentity_t *owner,vec3_t end) {
	gentity_t *target = shot->clashTarget;
	vec3_t center, direction;
	float speed, distance, travel;
	if (!target) return qfalse;
	if (!ASC_EnergyAlive(target) || !target->takedamage || target->client->noclip
		|| target->client->pers.ascendantAdminSession != shot->clashTargetSession
		|| target->client->ps.persistant[PERS_SPAWN_COUNT] != shot->clashTargetSpawn
		|| (target->client->ps.eFlags & EF_SPAWN_PROTECTED)
		|| (target->client->ps.bitFlags & usingZanzoken)
		|| BG_TournamentIsKnockedOut(&target->client->ps) || ZEQ_AI_AreAllies(owner,target)) {
		shot->clashTarget = NULL;
		return qfalse;
	}
	G_ClashTargetCenter(target,center);
	VectorSubtract(center,shot->r.currentOrigin,direction);
	distance = VectorNormalize(direction);
	speed = Com_Clamp(800,4000,shot->speed);
	travel = Com_Clamp(0,distance,(level.time-shot->s.pos.trTime)*.001f*speed);
	VectorMA(shot->r.currentOrigin,travel,direction,end);
	VectorScale(direction,speed,shot->s.pos.trDelta);
	VectorCopy(direction,shot->movedir);
	vectoangles(direction,shot->s.angles);
	return qtrue;
}

void G_RunUserMissile( gentity_t *ent ) {
	vec3_t		origin;
	trace_t		trace;
	trace_t		beamTrace;
	int			pass_ent;
	int			beamKnockBack;
	gentity_t	*traceEnt;
	gentity_t	*beamOther;
	vec3_t		muzzle, forward, right, up;
	vec3_t		start,end;
	vec3_t		previousOrigin;
	vec3_t		beamMins,beamMaxs;
	vec3_t		selfDirection,otherDirection;
	vec3_t		clashPoint;
	trace_t		trace2;
	gentity_t	*traceEnt2;
	gentity_t	*missileOwner;
	qboolean finishingClash;
	int clipmask;

	/* Shared contact moves in the clash think. Tracing two overlapping
	 * projectiles against each other here used to pin them in place. */
	if (ent->strugglingAttack || ent->ascClashLead) { G_RunThink(ent); return; }
	if (ent->ascHeldPower.active) { G_RunThink(ent); return; }
	if (ent->ascEnergyKind && !ASC_UltimateOwner(ent)) { G_FreeEntity(ent); return; }
	missileOwner=ASC_HeldFindOwner(ent);
	if (!missileOwner) { G_FreeEntity(ent); return; }
	finishingClash = G_ClashFinisherStep(ent,missileOwner,origin);
	if (!finishingClash) BG_EvaluateTrajectory(&ent->s,&ent->s.pos,level.time,origin);
	clipmask = ent->clipmask;
	if (finishingClash) clipmask &= ~CONTENTS_CORPSE;

	// attacks that left the owner bbox will hit anything, even the owner
	if (finishingClash) {
		pass_ent = ent->r.ownerNum;
	} else if (ent->count) {
		pass_ent = ent->s.number;//ENTITYNUM_NONE;
	// if the attack is in any type of struggle, ignore interaction with the attacker but hit the owner.
	} else if (ent->strugglingPlayer || ent->strugglingAttack || ent->strugglingAllyAttack){
		pass_ent = ent->s.number;
	// ignore interactions with the missile owner
	} else {
		pass_ent = ent->r.ownerNum;
	}
	// trace a line from the previous position to the current position
	VectorCopy( ent->r.currentOrigin, previousOrigin );
	if (ent->ascEnergyKind)
        trap_Trace(&trace,previousOrigin,NULL,NULL,origin,pass_ent,clipmask & ~CONTENTS_BODY);
    else
        trap_Trace(&trace,previousOrigin,ent->r.mins,ent->r.maxs,origin,pass_ent,clipmask);

	if ( trace.startsolid || trace.allsolid ) {
		// make sure the trace.entityNum is set to the entity we're stuck in
		if (ent->ascEnergyKind)
            trap_Trace(&trace,previousOrigin,NULL,NULL,previousOrigin,pass_ent,clipmask & ~CONTENTS_BODY);
        else
            trap_Trace(&trace,previousOrigin,ent->r.mins,ent->r.maxs,previousOrigin,pass_ent,clipmask);
		trace.fraction = 0;
	}
	else {
		VectorCopy( trace.endpos, ent->r.currentOrigin );
	}
	if (finishingClash) {
		VectorCopy(ent->r.currentOrigin,ent->s.pos.trBase);
		ent->s.pos.trTime = level.time;
	}
	//Missile_Smooth(ent,origin,&trace);
	trap_LinkEntity(ent);
	//G_Printf("%i\n",ent->r.currentOrigin);

	if (ASC_TransformSweep(ent,missileOwner,previousOrigin,trace.endpos)) return;
	if (!finishingClash && ASC_TryContainWave(ent,previousOrigin,trace.endpos)) return;
    if (ent->ascEnergyKind && !ent->strugglingAttack) {
        gentity_t *fighter=ASC_SweepUltimateFighters(ent,previousOrigin,trace.endpos,clashPoint);
        if (fighter) {
            ASC_ImpactUltimateFighter(ent,fighter,clashPoint);
            return;
        }
    }
	if(trace.fraction != 1){
		// never explode or bounce on sky
		if ( trace.surfaceFlags & SURF_NOIMPACT ) {
            if (ent->ascEnergyKind) {
                VectorMA(trace.endpos,8,trace.plane.normal,origin);
                G_SetOrigin(ent,origin);
                G_ExplodeUserWeapon(ent);
                return;
            }
			G_RemoveUserWeapon( ent );
			return;
		}

		G_ImpactUserWeapon(ent, &trace);
		if (ent->strugglingAttack || ent->ascClashLead) return;

		if ((ent->s.eType != ET_MISSILE) && (ent->s.eType != ET_BEAMHEAD)){return;}
	}

	/*
	 * Ascendant: segundo trazado exclusivo contra CONTENTS_CORPSE.
	 * Los beamheads usan ese contenido, por lo que podemos ampliar
	 * su captura sin volver gigantes la colisión contra paredes o
	 * jugadores. Solo se aplica si el recorrido normal estaba libre.
	 */
	if (
		trace.fraction == 1 && !finishingClash
		&& ASC_ClashProjectile(ent)
		&& !ent->strugglingPlayer && !ent->ascClashLead
		&& !ent->strugglingAttack
	) {
		float capture=ent->ascEnergyKind ? 72 : ASCENDANT_BEAM_CLASH_CAPTURE_RADIUS;
		VectorSet(
			beamMins,
			-capture,
			-capture,
			-capture
		);
		VectorSet(
			beamMaxs,
			capture,
			capture,
			capture
		);

		trap_Trace(
			&beamTrace,
			previousOrigin,
			beamMins,
			beamMaxs,
			origin,
			ent->s.number,
			CONTENTS_CORPSE
		);

		beamOther =
			&g_entities[beamTrace.entityNum];

		if (
			beamTrace.fraction != 1
			&& beamOther->inuse
			&& ASC_ClashProjectile(beamOther)
			&& beamOther != ent
		) {
			if (ASC_TryReinforce(ent,beamOther)) return;
			VectorCopy(
				ent->s.pos.trDelta,
				selfDirection
			);
			VectorCopy(
				beamOther->s.pos.trDelta,
				otherDirection
			);

			VectorNormalize( selfDirection );
			VectorNormalize( otherDirection );

			/*
			 * Excluir beams paralelos que viajan juntos. Cualquier
			 * encuentro claramente frontal o cruzado sigue siendo
			 * candidato válido.
			 */
			if (
				DotProduct(
					selfDirection,
					otherDirection
				) < -0.10f
			) {
				VectorAdd(
					beamTrace.endpos,
					beamOther->r.currentOrigin,
					clashPoint
				);
				VectorScale(
					clashPoint,
					0.5f,
					clashPoint
				);

				if (
					G_StartBeamStruggle(
						ent,
						beamOther,
						DirToByte(
							beamTrace.plane.normal
						),
						clashPoint
					)
				) {
					G_RunThink( ent );
					return;
				}
			}
		}
	}
	// if the attack wasn't yet outside the player body
	if (!ent->count) {
		// check if the attack is outside the owner bbox
		trap_Trace( &trace, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, ent->r.currentOrigin, ENTITYNUM_NONE, ent->clipmask );
		if (!trace.startsolid || trace.entityNum != ent->r.ownerNum) {
			ent->count = 1;
		}
	}

	// Here we test if something entered a beam
	if(ent->s.eType == ET_BEAMHEAD && !(ent->s.eFlags & EF_GUIDED)){
		// Get player direction
		AngleVectors( missileOwner->client->ps.viewangles, forward, right, up );
		CalcMuzzlePoint( missileOwner, forward, right, up, muzzle );
		// Get player position and beam head position
		BG_EvaluateTrajectory( &missileOwner->s, &missileOwner->s.pos, level.time, start );
		BG_EvaluateTrajectory( &ent->s, &ent->s.pos, level.time, end );
		// Trace between the two positions
		trap_Trace (&trace2, start, ent->r.mins, ent->r.maxs, end, ent->s.number, MASK_SHOT);
		traceEnt2 = &g_entities[ trace2.entityNum ];
		// Snap the endpos to integers, but nudged towards the line
		SnapVectorTowards( trace2.endpos, muzzle );
		// If a player is holding block when he entered the beam, inititate push struggle.
		if (traceEnt2->client && traceEnt2->takedamage && trace2.fraction != 1 && (traceEnt2->client->ps.bitFlags & usingBlock)) {
			G_SetOrigin(ent,trace2.endpos);
			G_ImpactUserWeapon(ent,&trace2);
		// Else if a player that entered the beam isn't blocking, burn them and/or push them.
		}else if (traceEnt2->client && traceEnt2->takedamage && trace2.fraction != 1 && !(traceEnt2->client->ps.bitFlags & usingBlock)) {
		}
		if ((ent->s.eType != ET_MISSILE) && (ent->s.eType != ET_BEAMHEAD)) {
			return;	
		}
	}

	// check think function after bouncing
	G_RunThink( ent );
}


void G_RunUserSkimmer( gentity_t *ent ) {
	vec3_t		origin;
	trace_t		trace;
	trace_t		groundTrace;
	int			pass_ent;
	vec3_t		min_bounds = {0, 0, 0};
	vec3_t		max_bounds = {0, 0, 0};
	vec3_t		up = {0, 0, SKIM_MIN_GROUNDCLEARANCE};
	vec3_t		down = {0, 0, -SKIM_MAX_GROUNDCLEARANCE};
	vec3_t		floor_target, cross_temp;
	
	// extrapolate current position to get total required travel length
	BG_EvaluateTrajectory( &ent->s, &ent->s.pos, level.time, origin );

	// ignore interactions with the missile owner
	pass_ent = ent->r.ownerNum;

	// trace a line from the previous position to the current position
	trap_Trace( &trace, ent->r.currentOrigin, NULL, NULL, origin, pass_ent, ent->clipmask );
	if (ASC_TransformSweep(ent,G_UserWeaponOwnerSafe(ent),ent->r.currentOrigin,trace.endpos)) return;

	if ( trace.startsolid || trace.allsolid ) {
		// make sure the trace.entityNum is set to the entity we're stuck in
		trap_Trace( &trace, ent->r.currentOrigin, NULL, NULL, ent->r.currentOrigin, pass_ent, ent->clipmask );
		trace.fraction = -1;
	} else {
		// Place the endpoint of the trace backwards a small bit, using the calculated
		// bounds. This prevents a trace.startsolid from happening next time (we hope).
		VectorAdd( trace.endpos, up, ent->r.currentOrigin );
	}

	trap_LinkEntity( ent );
		
	if ( trace.fraction == -1 ) {
		// We were stuck in an entity.
			
		// A skimmer either is removed or explodes.
		if ( trace.surfaceFlags & SURF_NOIMPACT ) {
			G_RemoveUserWeapon( ent );
		} else {
			G_ImpactUserWeapon( ent, &trace );
		}
		
		return;
	}

	if ( trace.fraction < 1 ) {

		if ( trace.plane.normal[2] < MIN_SKIM_NORMAL ) {
			// The groundplane was too steep to land on

			if ( trace.surfaceFlags & SURF_NOIMPACT ) {
				G_RemoveUserWeapon( ent );
			} else {
				G_ImpactUserWeapon( ent, &trace );
			}

			return;
		}

		if (!ent->onGround) G_EnergyTerrainChips(&trace);
		// Place the currentOrigin on the new polygon.
		VectorAdd( trace.endpos, up, ent->r.currentOrigin );

		// Copy our collision point to the start position of the trajectory.
		VectorCopy( ent->r.currentOrigin, ent->s.pos.trBase );
	 
		// Setup the new direction for the skimmer.
		CrossProduct( ent->s.pos.trDelta, trace.plane.normal, cross_temp );
		CrossProduct( trace.plane.normal, cross_temp, ent->s.pos.trDelta );
		VectorNormalize( ent->s.pos.trDelta );
		VectorScale( ent->s.pos.trDelta, ent->speed, ent->s.pos.trDelta);
		vectoangles( ent->s.pos.trDelta, ent->s.angles);

		// Set the new type and time for the trajectory
		ent->s.pos.trType = TR_LINEAR;
		ent->s.pos.trTime = level.time;

		// This will save net bandwidth.
		SnapVector( ent->s.pos.trDelta );

		// Set the skimmer to have hit ground.
		ent->onGround = qtrue;

		trap_LinkEntity( ent );
		return;
	}

	// NOTE: Getting to this point means trace.fraction == 1

	VectorAdd( ent->r.currentOrigin, down, floor_target );
	trap_Trace( &groundTrace, ent->r.currentOrigin, NULL, NULL, floor_target, pass_ent, MASK_SOLID );
	
	if ( ( groundTrace.fraction == 1 ) && ent->onGround ) {
		// We didn't reach the ground within specified length.

		if ( groundTrace.surfaceFlags & SURF_NOIMPACT ) {
			G_RemoveUserWeapon( ent );
		} else {
			G_ImpactUserWeapon( ent, &trace );
		}

		return;
	}

	if ( groundTrace.fraction < 1 ) {

		if ( groundTrace.plane.normal[2] < MIN_SKIM_NORMAL ) {
			// The groundplane was too steep to land on

			if ( groundTrace.surfaceFlags & SURF_NOIMPACT ) {
				G_RemoveUserWeapon( ent );
			} else {
				G_ImpactUserWeapon( ent, &groundTrace );
			}

			return;
		}

		if (!ent->onGround) G_EnergyTerrainChips(&groundTrace);
		// Place the currentOrigin on the new ground polygon.
		VectorAdd( groundTrace.endpos, up, ent->r.currentOrigin );

		// Copy our collision point to the start position of the trajectory.
		VectorCopy( ent->r.currentOrigin, ent->s.pos.trBase );
	 
		// Setup the new direction for the skimmer.
		CrossProduct( ent->s.pos.trDelta, groundTrace.plane.normal, cross_temp );
		CrossProduct( groundTrace.plane.normal, cross_temp, ent->s.pos.trDelta );
		VectorNormalize( ent->s.pos.trDelta );
		VectorScale( ent->s.pos.trDelta, ent->speed, ent->s.pos.trDelta);
		vectoangles( ent->s.pos.trDelta, ent->s.angles);

		// Set the new type and time for the trajectory
		ent->s.pos.trType = TR_LINEAR;
		ent->s.pos.trTime = level.time;

		// This will save net bandwidth.
		SnapVector( ent->s.pos.trDelta );

		// Set the skimmer to have hit ground.
		ent->onGround = qtrue;

		trap_LinkEntity( ent );
	}
}


#define RIFT_MAX_GROUNDLEVEL_VARIATION 25 // Maximum fluctuation of 25 game units positive/negative in the height
#define RIFT_DEGRADE_TIME	1000 //msec
#define RIFT_HEIGHT			200
void G_RunRiftFrame( gentity_t *ent, int time ) {
	vec3_t		origin, traceTarget;	
	trace_t		trace;
	float		up;
	int			pass_ent;

	if ( time > level.time ) return;
	if ( time < (level.time - RIFT_DEGRADE_TIME)) return;

	pass_ent = ent->r.ownerNum;

	// get origin and target point
	BG_EvaluateTrajectory( &ent->s, &ent->s.pos, time, origin );
	VectorCopy( origin, traceTarget );
	traceTarget[2] -= RIFT_MAX_GROUNDLEVEL_VARIATION;
	origin[2] += RIFT_MAX_GROUNDLEVEL_VARIATION;

	// trace a line between the valid vertical margin for the rift
	trap_Trace( &trace, origin, NULL, NULL, traceTarget, ENTITYNUM_NONE, MASK_SOLID );

	if ( trace.allsolid ) {
		// The virtual piercing missile ended up staying inside a volume.
		// The missile is removed.
		G_RemoveUserWeapon( ent );
	}
	else if (time == level.time) {
		VectorCopy( origin, ent->r.currentOrigin );
		ent->r.currentOrigin[2] -= RIFT_MAX_GROUNDLEVEL_VARIATION;
	}

	// trace upwards from the point of origin to do damge,
	// trace length modified by timeframe using second degree polynomial
	VectorCopy( trace.endpos, origin );
	VectorAdd( origin, trace.plane.normal, origin );
	up = 2.0f * (float)(level.time - time ) / (float)RIFT_DEGRADE_TIME - 1;
	up = -1 * (up * up) + 1;
	up *= RIFT_HEIGHT; // FIXME: Must be replaced by weapon script based field...
	
	VectorCopy( origin, traceTarget );
	traceTarget[2] += up;
	trap_Trace( &trace, origin, NULL, NULL, traceTarget, pass_ent, ent->clipmask );

	if ( trace.startsolid || trace.allsolid ) {
		// make sure the trace.entityNum is set to the entity we're stuck in
		trap_Trace( &trace, ent->r.currentOrigin, NULL, NULL, ent->r.currentOrigin, pass_ent, ent->clipmask );
		trace.fraction = 0;
	}

	if ( trace.fraction != 1 ) {
		// we hit something, now see if we can damage it
		gentity_t	*traceEnt;
		vec3_t		upVec = { 0, 0, 1 };

		traceEnt = &g_entities[ trace.entityNum ];

		if ( traceEnt->takedamage) {

			G_UserWeaponDamage( traceEnt, &g_entities[ent->r.ownerNum], ent, upVec,
								trace.endpos, ent->damage, 0,0 );
		}
	}
}

void G_RunRiftWeaponClass( gentity_t *ent ) {
	int i;

	for ( i = level.time - RIFT_DEGRADE_TIME; i <= level.time; i += 100 ) {
		G_RunRiftFrame( ent, i );
	}
	
}


void G_RunUserTorch( gentity_t *ent ) {
	gentity_t	*owner, *target;
	vec3_t		forward, right, up, muzzle, targetDir, torchEnd;
	trace_t		trace;
	int			i;
	float		targetRange, torchRange, targetAngle;

	owner = &g_entities[ent->r.ownerNum];

	// If the owner no longer is firing the weapon
	if ( owner->client->ps.weaponstate != WEAPON_FIRING ) {
		G_FreeEntity( ent );
		return;
	}

	// Calculate where we are now aiming.
	AngleVectors( owner->client->ps.viewangles, forward, right, up );
	CalcMuzzlePoint( owner, forward, right, up, muzzle );

	// Give the entity the new aiming settings
	VectorCopy( muzzle, ent->s.pos.trBase );
	vectoangles( forward, ent->s.apos.trBase );

	// Get the new end point of the torch at the maximum distance
	VectorMA( ent->s.pos.trBase, ent->homRange, forward, torchEnd );

	// Clamp the end point, so we don't shoot torches straight through walls, but only locally.
	trap_Trace( &trace, muzzle, NULL, NULL, torchEnd, ent->r.ownerNum, MASK_SOLID );
	if (ASC_TransformSweep(ent,owner,muzzle,trace.endpos)) return;
	torchRange = Distance( trace.endpos, muzzle );
	
	// Do damage to any clients stuck inside the blast, not including the owner client.
	for ( i = 0; i < level.numConnectedClients; i++ ) {
		float dmgFrac;

		if ( ent->r.ownerNum == i ) {
			continue;
		}
		
		target = &g_entities[i];
		VectorSubtract( target->s.pos.trBase, muzzle, targetDir );
		targetRange = VectorNormalize( targetDir );
		if ( targetRange > torchRange ) {
			continue;
		}

		targetAngle = hack_acos( DotProduct( targetDir, forward ));
		if ( ent->homAngle < targetAngle ) {
			continue;
		}

		if ( ent->homAngle ) {
			dmgFrac = 1 - (targetAngle / ent->homAngle);

			// Making sure floating point rounding errors don't cause problems
			if ( dmgFrac < 0 ) {
				dmgFrac = 0;
			}
		} else {
			dmgFrac = 1;
		}
		
		G_UserWeaponDamage( target, owner, ent, forward, muzzle, dmgFrac * ent->damage,0,0);
	}

	// Round off stored vectors
	SnapVector( ent->s.pos.trBase );
	SnapVector( ent->s.apos.trBase );
}

#include "g_melee_power_interrupt.inc"
