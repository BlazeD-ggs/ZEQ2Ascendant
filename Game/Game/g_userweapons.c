#include "g_local.h"

static int					weaponPhysicsMasks[MAX_CLIENTS];
static g_userWeapon_t		weaponPhysicsDatabase[MAX_CLIENTS][ALTSPAWN_OFFSET + MAX_PLAYERWEAPONS];
							// NOTE: SPAWN_OFFSET is the upper bound because it is the first
							//       element after the alternate fires!

/*
======================
G_FindUserWeaponMask
======================
*/
int *G_FindUserWeaponMask( int clientNum ) {
	return &weaponPhysicsMasks[clientNum];
}

/*
======================
G_FindUserWeaponData
======================
*/
g_userWeapon_t *G_FindUserWeaponData( int clientNum, int weaponNum ) {
	return &weaponPhysicsDatabase[clientNum][weaponNum - 1];
}

/*
===========================
G_FindUserWeaponSpawnData
===========================
*/
g_userWeapon_t *G_FindUserWeaponSpawnData( int clientNum, int weaponNum ) {
	return &weaponPhysicsDatabase[clientNum][weaponNum - 1 + SPAWN_OFFSET];
}

/*
=========================
G_FindUserAltWeaponData
=========================
*/
g_userWeapon_t *G_FindUserAltWeaponData( int clientNum, int weaponNum ) {
	return &weaponPhysicsDatabase[clientNum][weaponNum - 1 + ALTWEAPON_OFFSET];
}

/*
==============================
G_FindUserAltWeaponSpawnData
==============================
*/
g_userWeapon_t *G_FindUserAltWeaponSpawnData( int clientNum, int weaponNum ) {
	return &weaponPhysicsDatabase[clientNum][weaponNum - 1 + ALTSPAWN_OFFSET];
}

/*======================
G_CheckSkills
======================*/
qboolean G_UserWeaponRequirements( const playerState_t *ps, const g_userWeapon_t *weapon ) {
	if(weapon->require_maximum && ps->powerLevel[plMaximum] < weapon->require_maximum)return qfalse;
	if(weapon->require_minPowerLevel && ps->powerLevel[plCurrent] < weapon->require_minPowerLevel)return qfalse;
	if(weapon->require_maxPowerLevel && ps->powerLevel[plCurrent] > weapon->require_maxPowerLevel)return qfalse;
	if(weapon->require_minFatigue && ps->powerLevel[plFatigue] < weapon->require_minFatigue)return qfalse;
	if(weapon->require_maxFatigue && ps->powerLevel[plFatigue] > weapon->require_maxFatigue)return qfalse;
	if(weapon->require_minHealth && ps->powerLevel[plHealth] < weapon->require_minHealth)return qfalse;
	if(weapon->require_maxHealth && ps->powerLevel[plHealth] > weapon->require_maxHealth)return qfalse;
	if(weapon->require_minTier && ps->powerLevel[plTierCurrent] < weapon->require_minTier-1)return qfalse;
	if(weapon->require_maxTier && ps->powerLevel[plTierCurrent] > weapon->require_maxTier-1)return qfalse;
	if(weapon->require_minTotalTier && ps->powerLevel[plTierTotal] < weapon->require_minTotalTier-1)return qfalse;
	if(weapon->require_maxTotalTier && ps->powerLevel[plTierTotal] > weapon->require_maxTotalTier-1)return qfalse;
	if(weapon->require_ground && !(ps->bitFlags & atopGround))return qfalse;
	if(weapon->require_flight && !(ps->bitFlags & usingFlight))return qfalse;
	if(weapon->require_water && !(ps->bitFlags & underWater))return qfalse;
	return qtrue;
}

qboolean G_KiReserveEligible( const g_userWeapon_t *weapon ) {
	if (!(weapon->general_bitflags & WPF_NEEDSCHARGE)
		|| (weapon->general_type != WPT_MISSILE && weapon->general_type != WPT_BEAM)) return qfalse;
	return weapon->ascEnergyKind
		|| weapon->costs_chargeTime * Com_Clamp(1, 100, weapon->costs_chargeReady) >= 4500.0f;
}

void G_CheckSkills(playerState_t *ps){
	int	weapon;
	weapon = 1;
	ps->powerups[PW_SKILLS] &= ~ USABLE_SKILL1;
	ps->powerups[PW_SKILLS] &= ~ USABLE_SKILL2;
	ps->powerups[PW_SKILLS] &= ~ USABLE_SKILL3;
	ps->powerups[PW_SKILLS] &= ~ USABLE_SKILL4;
	ps->powerups[PW_SKILLS] &= ~ USABLE_SKILL5;
	ps->powerups[PW_SKILLS] &= ~ USABLE_SKILL6;
	while(weapon < 7){
		g_userWeapon_t	*weaponSettings;
		weaponSettings = G_FindUserWeaponData(ps->clientNum,weapon);
		// ========================= 
		// REQUIREMENTS 
		// ========================= 
		if(G_UserWeaponRequirements(ps, weaponSettings)){ 
			if(weapon == 1){ps->powerups[PW_SKILLS] |= USABLE_SKILL1;}
			if(weapon == 2){ps->powerups[PW_SKILLS] |= USABLE_SKILL2;}
			if(weapon == 3){ps->powerups[PW_SKILLS] |= USABLE_SKILL3;}
			if(weapon == 4){ps->powerups[PW_SKILLS] |= USABLE_SKILL4;}
			if(weapon == 5){ps->powerups[PW_SKILLS] |= USABLE_SKILL5;}
			if(weapon == 6){ps->powerups[PW_SKILLS] |= USABLE_SKILL6;}
		}
		weapon += 1;
	}
}

/*
======================
G_LinkUserWeaponData
======================
NOTE: This needs to be called on the server by the EV_CHANGE_WEAPON event.
There is currently not a case statement included for it.
*/
void G_LinkUserWeaponData( playerState_t *ps ) {
	g_userWeapon_t	*weaponSettings;
	g_userWeapon_t	*alt_weaponSettings;
	// Prevent reading below bound of array pointed to by weaponSettings.
	if ( ps->weapon == WP_NONE ) {
		memset(ps->currentSkill, 0, sizeof(ps->currentSkill) );
		return;
	}

	// NOTE: This function will NEVER be able to be called with a weapon that
	//       was not defined, so the next statement is SAFE.
	weaponSettings = G_FindUserWeaponData( ps->clientNum, ps->weapon );
	ps->currentSkill[WPSTAT_NUMCHECK] = ps->weapon;
	ps->currentSkill[WPSTAT_POWERLEVELCOST] = weaponSettings->costs_powerLevel;
	ps->currentSkill[WPSTAT_MAXIMUMCOST] = weaponSettings->costs_maximum;
	ps->currentSkill[WPSTAT_HEALTHCOST] = weaponSettings->costs_health;
	ps->currentSkill[WPSTAT_FATIGUECOST] = weaponSettings->costs_fatigue;
	ps->currentSkill[WPSTAT_CHRGTIME] = weaponSettings->costs_chargeTime;
	ps->currentSkill[WPSTAT_COOLTIME] = weaponSettings->costs_cooldownTime;
	ps->currentSkill[WPSTAT_RESTRICT_MOVEMENT] = weaponSettings->restrict_movement;
	ps->currentSkill[WPSTAT_BITFLAGS] = weaponSettings->general_bitflags;
	if (ps->weapon > 2 && G_KiReserveEligible(weaponSettings)) ps->currentSkill[WPSTAT_BITFLAGS] |= WPF_KI_RESERVE;
	ps->currentSkill[WPSTAT_RESTRICT_MOVEMENT] = weaponSettings->restrict_movement;	
	// Set the ready state of a charged weapon
	if ( BG_KiReserveCanRelease(ps) && ( ps->stats[stChargePercentPrimary] >= weaponSettings->costs_chargeReady ) && ( ps->currentSkill[WPSTAT_BITFLAGS] & WPF_NEEDSCHARGE ) ) {
		ps->currentSkill[WPSTAT_BITFLAGS] |= WPF_READY;
	} else {
		ps->currentSkill[WPSTAT_BITFLAGS] &= ~WPF_READY;
	}

	// Torch attacks are implicitly continuous and can't be charged.
	if ( weaponSettings->general_type == WPT_TORCH ) {
		ps->currentSkill[WPSTAT_BITFLAGS] |= WPF_CONTINUOUS;
		ps->currentSkill[WPSTAT_BITFLAGS] &= ~WPF_NEEDSCHARGE;
	}

	// Guided trajectories and beams should use WEAPON_GUIDING state
	if ( weaponSettings->homing_type == HOM_GUIDED || weaponSettings->general_type == WPT_BEAM ) {
		ps->currentSkill[WPSTAT_BITFLAGS] |= WPF_GUIDED;
	}

	// Only attempt to link altfire weapon when it exists.
	if (ps->currentSkill[WPSTAT_BITFLAGS] & WPF_ALTWEAPONPRESENT) {
		alt_weaponSettings = G_FindUserAltWeaponData( ps->clientNum, ps->weapon );
	
		ps->currentSkill[WPSTAT_ALT_POWERLEVELCOST] = alt_weaponSettings->costs_powerLevel;
		ps->currentSkill[WPSTAT_ALT_MAXIMUMCOST] = alt_weaponSettings->costs_maximum;
		ps->currentSkill[WPSTAT_ALT_HEALTHCOST] = alt_weaponSettings->costs_health;
		ps->currentSkill[WPSTAT_ALT_FATIGUECOST] = alt_weaponSettings->costs_fatigue;
		ps->currentSkill[WPSTAT_ALT_CHRGTIME] = alt_weaponSettings->costs_chargeTime;
		ps->currentSkill[WPSTAT_ALT_COOLTIME] = alt_weaponSettings->costs_cooldownTime;
		ps->currentSkill[WPSTAT_ALT_RESTRICT_MOVEMENT] = alt_weaponSettings->restrict_movement;
		ps->currentSkill[WPSTAT_ALT_BITFLAGS] = alt_weaponSettings->general_bitflags;
		if (ps->weapon > 2 && G_KiReserveEligible(alt_weaponSettings)) ps->currentSkill[WPSTAT_ALT_BITFLAGS] |= WPF_KI_RESERVE;
		ps->currentSkill[WPSTAT_ALT_RESTRICT_MOVEMENT] = alt_weaponSettings->restrict_movement;
		// Torch attacks are implicitly continuous and can't be charged.
		if ( alt_weaponSettings->general_type == WPT_TORCH ) {
			ps->currentSkill[WPSTAT_ALT_BITFLAGS] |= WPF_CONTINUOUS;
			ps->currentSkill[WPSTAT_ALT_BITFLAGS] &= ~WPF_NEEDSCHARGE;
		}

		// Guided trajectories and beams should use WEAPON_GUIDING state
		if ( alt_weaponSettings->homing_type == HOM_GUIDED || alt_weaponSettings->general_type == WPT_BEAM ) {
			ps->currentSkill[WPSTAT_ALT_BITFLAGS] |= WPF_GUIDED;
		}

		// Set the ready state of a charged altfire weapon
		if ( BG_KiReserveCanRelease(ps) && ( ps->stats[stChargePercentSecondary] >= alt_weaponSettings->costs_chargeReady ) && ( ps->currentSkill[WPSTAT_ALT_BITFLAGS] & WPF_NEEDSCHARGE ) ) {
			ps->currentSkill[WPSTAT_ALT_BITFLAGS] |= WPF_READY;
		} else {
			ps->currentSkill[WPSTAT_ALT_BITFLAGS] &= ~WPF_READY;
		}
	}

}
