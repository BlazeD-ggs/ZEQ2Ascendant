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
/*
=======================================================================

CREDITS

=======================================================================
*/


#include "ui_local.h"


typedef struct {
	menuframework_s	menu;
	int frame;
} creditsmenu_t;

static creditsmenu_t	s_credits;


/*
=================
UI_CreditMenu_Key
=================
*/
static sfxHandle_t UI_CreditMenu_Key( int key ) {
	if( key & K_CHAR_FLAG ) {
		return 0;
	}

	trap_Cmd_ExecuteText( EXEC_APPEND, "quit\n" );
	return 0;
}


/*
===============
UI_CreditMenu_Draw
===============
*/
static void UI_CreditMenu_Draw( void ) {
	int		x,y;

	y = 105;
	x = 30;

	UI_DrawProportionalString( x, y, UI_SettingsText("Design/Management"), UI_LEFT|UI_SMALLFONT|UI_DROPSHADOW, color_white );
	y += PROP_HEIGHT * PROP_SMALL_SIZE_SCALE;
	UI_DrawProportionalString( x, y, "Zeth, MDave", UI_LEFT|UI_TINYFONT|UI_DROPSHADOW, color_white );

	y += 1.42 * PROP_HEIGHT * PROP_SMALL_SIZE_SCALE;
	UI_DrawProportionalString( x, y, UI_SettingsText("Programming"), UI_LEFT|UI_SMALLFONT|UI_DROPSHADOW, color_white );
	y += PROP_HEIGHT * PROP_SMALL_SIZE_SCALE;
	UI_DrawProportionalString( x, y, "RiO, Zeth, MDave", UI_LEFT|UI_TINYFONT|UI_DROPSHADOW, color_white );

	y += 1.42 * PROP_HEIGHT * PROP_SMALL_SIZE_SCALE;
	UI_DrawProportionalString( x, y, UI_SettingsText("2D/3D Animation"), UI_LEFT|UI_SMALLFONT|UI_DROPSHADOW, color_white );
	y += PROP_HEIGHT * PROP_SMALL_SIZE_SCALE;
	UI_DrawProportionalString( x, y, "MDave", UI_LEFT|UI_TINYFONT|UI_DROPSHADOW, color_white );

	y += 1.42 * PROP_HEIGHT * PROP_SMALL_SIZE_SCALE;
	UI_DrawProportionalString( x, y, UI_SettingsText("2D Artists"), UI_LEFT|UI_SMALLFONT|UI_DROPSHADOW, color_white );
	y += PROP_HEIGHT * PROP_SMALL_SIZE_SCALE;
	UI_DrawProportionalString( x, y, "Super Vegetto, MDave", UI_LEFT|UI_TINYFONT|UI_DROPSHADOW, color_white );

	y += 1.42 * PROP_HEIGHT * PROP_SMALL_SIZE_SCALE;
	UI_DrawProportionalString( x, y, UI_SettingsText("3D Artists"), UI_LEFT|UI_SMALLFONT|UI_DROPSHADOW, color_white );
	y += PROP_HEIGHT * PROP_SMALL_SIZE_SCALE;
	UI_DrawProportionalString( x, y, "Blaize, MDave, Super Vegetto, DarkLink", UI_LEFT|UI_TINYFONT|UI_DROPSHADOW, color_white );

	y += 1.42 * PROP_HEIGHT * PROP_SMALL_SIZE_SCALE;
	UI_DrawProportionalString( x, y, UI_SettingsText("Mappers"), UI_LEFT|UI_SMALLFONT|UI_DROPSHADOW, color_white );
	y += PROP_HEIGHT * PROP_SMALL_SIZE_SCALE;
	UI_DrawProportionalString( x, y, "MDave, Zeth", UI_LEFT|UI_TINYFONT|UI_DROPSHADOW, color_white );

	y += 1.42 * PROP_HEIGHT * PROP_SMALL_SIZE_SCALE;
	UI_DrawProportionalString( x, y, UI_SettingsText("Sounds/Music"), UI_LEFT|UI_SMALLFONT|UI_DROPSHADOW, color_white );
	y += PROP_HEIGHT * PROP_SMALL_SIZE_SCALE;
	UI_DrawProportionalString( x, y, "Circlerun", UI_LEFT|UI_TINYFONT|UI_DROPSHADOW, color_white );

	/* Ascendant contributions are separate from the original ZEQ2 credits. */
	x = 480;
	y = 105;
	UI_DrawProportionalString( x, y, "Ascendant", UI_CENTER|UI_TINYFONT|UI_DROPSHADOW, color_white );
	y += 14;
	UI_DrawProportionalString( x, y, UI_SettingsText("Direction & Integration"), UI_CENTER|UI_TINYFONT|UI_DROPSHADOW, color_white );
	y += 14;
	UI_DrawProportionalStringScale( x, y, "BlazeD_ggs", UI_CENTER|UI_TINYFONT|UI_DROPSHADOW, color_white, 0.51f );
}


/*===============
UI_CreditMenu
===============*/
void UI_CreditMenu( void ) {

	uis.menuamount = 0;
	trap_S_StopBackgroundTrack();
	trap_S_StartBackgroundTrack("music/credits.ogg", "music/credits.ogg");
	trap_S_StartLocalSound( menu_exit_sound, CHAN_LOCAL_SOUND );


	memset( &s_credits, 0 ,sizeof(s_credits) );

	s_credits.menu.draw = UI_CreditMenu_Draw;
	s_credits.menu.key = UI_CreditMenu_Key;
	s_credits.menu.fullscreen = qtrue;
	UI_PushMenu ( &s_credits.menu );
}
