// Copyright (C) 2003-2004 RiO
//
// cg_userweapons.c -- Clientside custom weapons database and parser functions.
//                     Contains the actual loading of the clientside files, and
//                     of the both games files. Passes the pointer to the loaded
//                     string of the latter to bg_userweapons.c. 

#include "cg_local.h"


static cg_userWeapon_t		weaponGraphicsDatabase[MAX_CLIENTS][ALTSPAWN_OFFSET + MAX_PLAYERWEAPONS];
							// * 2 because we also have alternate fires possible for each
							// weapon!

static cg_userWeapon_t invalidWeaponGraphics;
static qboolean warnedInvalidWeaponGraphics;

void CG_ClearTierWeaponGraphics(int n) {
 memset(weaponGraphicsDatabase[n],0,sizeof(weaponGraphicsDatabase[n]));
}

cg_userWeapon_t *CG_FindUserWeaponGraphics( int clientNum, int index ) {
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS
		|| index < 1 || index > ALTSPAWN_OFFSET + MAX_PLAYERWEAPONS ) {
		if ( !warnedInvalidWeaponGraphics ) {
			CG_Printf( "%s%s", S_COLOR_YELLOW, va((char *)CG_LocalizedText(
				"WARNING: invalid weapon graphics index %d for client %d\n"),
				index, clientNum) );
			warnedInvalidWeaponGraphics = qtrue;
		}
		return &invalidWeaponGraphics;
	}
	return &weaponGraphicsDatabase[clientNum][index - 1];
}

void CG_CopyUserWeaponGraphics( int from, int to ) {
	memcpy(&weaponGraphicsDatabase[to], &weaponGraphicsDatabase[from], sizeof(cg_userWeapon_t)*(ALTSPAWN_OFFSET+MAX_PLAYERWEAPONS));
}

