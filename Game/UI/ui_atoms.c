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
/**********************************************************************
	UI_ATOMS.C

	User interface building blocks and support functions.
**********************************************************************/
#include "ui_local.h"
#include "ui_remake.h"
#include "ui_remake.inc"
#include "ui_serverflow.inc"
#include "ui_textentry.inc"
#define ASC_FONT_INIT UI_InitRuntimeFont
#define ASC_FONT_SCALE_X uis.scaleX
#define ASC_FONT_SCALE_Y uis.scaleY
#include "../font_runtime.h"

uiStatic_t		uis;
qboolean		m_entersound;		// after a frame, so caching won't disrupt the sound

void QDECL Com_Error( int level, const char *error, ... ) {
	va_list		argptr;
	char		text[1024];

	va_start (argptr, error);
	Q_vsnprintf (text, sizeof(text), error, argptr);
	va_end (argptr);

	trap_Error( va("%s", text) );
}

void QDECL Com_Printf( const char *msg, ... ) {
	va_list		argptr;
	char		text[1024];

	va_start (argptr, msg);
	Q_vsnprintf (text, sizeof(text), msg, argptr);
	va_end (argptr);

	trap_Print( va("%s", text) );
}

/*
=================
UI_ClampCvar
=================
*/
float UI_ClampCvar( float min, float max, float value )
{
	if ( value < min ) return min;
	if ( value > max ) return max;
	return value;
}

/*
=================
UI_StartDemoLoop
=================
*/
void UI_StartDemoLoop( void ) {
	trap_Cmd_ExecuteText( EXEC_APPEND, "d1\n" );
}

/*
=================
UI_PushMenu
=================
*/
static int panelEntranceStarted[MAX_MENUDEPTH];
static float panelScale = 1.0f;
static float panelX, panelY;
static float menuCanvasLeft;
static qboolean drawingPanel;

void UI_ResetPanelTransform(void) {
 panelScale = 1.0f;
 panelX = panelY = 0.0f;
 drawingPanel = qfalse;
}

void UI_BeginPanelEntranceScaled(float scale) {
 int *started;
 float progress, remaining;
 if (uis.menusp <= 0) return;
 started = &panelEntranceStarted[uis.menusp-1];
 if (*started < 0) *started = uis.realtime;
 progress = Com_Clamp(0.0f,1.0f,(uis.realtime-*started)/250.0f);
 remaining = 1.0f-progress;
 remaining *= remaining;
 panelScale = scale*(1.0f-.075f*remaining);
 panelX = 320.0f*(1.0f-panelScale);
 panelY = 240.0f*(1.0f-panelScale)+10.0f*remaining;
 drawingPanel = qtrue;
}

void UI_BeginPanelEntrance(void) {
 UI_BeginPanelEntranceScaled(1.0f);
}

void UI_BeginPanelEntranceLeft(void) {
 UI_BeginPanelEntrance();
 panelX -= menuCanvasLeft/uis.scaleX;
}

qboolean UI_HasLiveBackdrop(void) {
 uiClientState_t state;
 trap_GetClientState(&state);
 return state.connState == CA_ACTIVE;
}

static qboolean UI_DrawPanelFont(float x, float y, const char *text, const float *color, float size) {
 if (drawingPanel) {
  x = x*panelScale+panelX;
  y = y*panelScale+panelY;
  size *= panelScale;
 }
 return Asc_FontDraw(x+menuCanvasLeft/uis.scaleX,y,text,color,size);
}

float UI_PanelCursorX(void) { return (uis.cursorx-panelX)/panelScale; }
float UI_PanelCursorY(void) { return (uis.cursory-panelY)/panelScale; }

static void UI_UpdateCanvas(void) {
 float width = uis.glconfig.vidWidth;
 float safeWidth = (float)uis.glconfig.vidHeight*(16.0f/9.0f);
 if (safeWidth > width) safeWidth = width;
 uis.scaleX = safeWidth/640.0f;
 uis.scaleY = uis.glconfig.vidHeight/480.0f;
 menuCanvasLeft = (width-safeWidth)*.5f;
}

void UI_FillScreen(const float *color) {
 trap_R_SetColor(color);
 trap_R_DrawStretchPic(0,0,uis.glconfig.vidWidth,uis.glconfig.vidHeight,0,0,0,0,uis.whiteShader);
 trap_R_SetColor(NULL);
}

typedef struct {
 float aspect;
 const char *backdrop;
 const char *destination;
 const char *idle;
 const char *play;
 const char *reverse;
} menuPanorama_t;

static int menuCinemaWidth, menuCinemaHeight;

static const menuPanorama_t menuPanoramas[] = {
 {16.0f/9.0f,"menuback","video/ascendant-veyrath-destination.jpg",
  "video/ascendant-veyrath-menu.mpg","video/ascendant-veyrath-play.mpg","video/ascendant-veyrath-return.mpg"},
 {1920.0f/804.0f,"ascendantVeyrath21","video/ascendant-veyrath-destination-21.jpg",
  "video/ascendant-veyrath-menu-21.mpg","video/ascendant-veyrath-play-21.mpg","video/ascendant-veyrath-return-21.mpg"},
 {32.0f/9.0f,"ascendantVeyrath32","video/ascendant-veyrath-destination-32.jpg",
  "video/ascendant-veyrath-menu-32.mpg","video/ascendant-veyrath-play-32.mpg","video/ascendant-veyrath-return-32.mpg"}
};

static float UI_ViewportAspect(void) {
 return (float)uis.glconfig.vidWidth/uis.glconfig.vidHeight;
}

static int UI_PanoramaIndex(void) {
 static int available[3];
 float aspect=UI_ViewportAspect();
 int index=aspect>=2.85f?2:aspect>1.80f?1:0;
 for(;index>0;index--){
  if(!available[index]){
   const menuPanorama_t *p=&menuPanoramas[index];
   available[index]=trap_FS_FOpenFile(p->idle,NULL,FS_READ)>0
    &&trap_FS_FOpenFile(p->play,NULL,FS_READ)>0
    &&trap_FS_FOpenFile(p->reverse,NULL,FS_READ)>0
    &&trap_FS_FOpenFile(p->destination,NULL,FS_READ)>0 ? 1 : -1;
  }
  if(available[index]>0) break;
 }
 return index;
}

/* Scale the camera view to cover the screen without changing its proportions. */
static void UI_MenuCover(int panorama,float *width,float *height) {
 float aspect=UI_ViewportAspect();
 float source=menuPanoramas[panorama].aspect;
 *width=*height=1.0f;
 if(aspect<=1.80f) return;
 if(source>aspect) *width=source/aspect;
 else *height=aspect/source;
}

void UI_DrawBackdrop(qhandle_t shader) {
 float width,height,u,v;
 UI_MenuCover(UI_PanoramaIndex(),&width,&height);
 u=.5f/width;
 v=.5f/height;
 trap_R_SetColor(NULL);
 trap_R_DrawStretchPic(0,0,uis.glconfig.vidWidth,uis.glconfig.vidHeight,
  .5f-u,.5f-v,.5f+u,.5f+v,shader);
}

int UI_PlayMenuCinematic(qboolean returning,int *panorama) {
 int handle;
 const menuPanorama_t *p;
 menuCinemaWidth=menuCinemaHeight=0;
 *panorama=UI_PanoramaIndex();
 p=&menuPanoramas[*panorama];
 handle=trap_CIN_PlayCinematic(returning?p->reverse:p->play,0,0,640,480,CIN_silent);
 if(handle<0 && *panorama){
  *panorama=0;
  p=&menuPanoramas[0];
  handle=trap_CIN_PlayCinematic(returning?p->reverse:p->play,0,0,640,480,CIN_silent);
 }
 return handle;
}

void UI_DrawMenuCinematic(int handle,int panorama) {
 float width,height;
 int x,y;
 UI_MenuCover(panorama,&width,&height);
 x=-(int)((width-1.0f)*320.0f+.5f);
 y=-(int)((height-1.0f)*240.0f+.5f);
 if(menuCinemaWidth!=640-2*x || menuCinemaHeight!=480-2*y){
  menuCinemaWidth=640-2*x;
  menuCinemaHeight=480-2*y;
  trap_CIN_SetExtents(handle,x,y,menuCinemaWidth,menuCinemaHeight);
 }
 trap_CIN_DrawCinematic(handle);
}

qhandle_t UI_MenuBackdrop(void) {
 int index=UI_PanoramaIndex();
 const menuPanorama_t *p=&menuPanoramas[index];
 if(UI_ServerSceneActive()){
  qhandle_t destination=trap_R_RegisterShaderNoMip(p->destination);
  if(destination) return destination;
 }
 return index ? trap_R_RegisterShaderNoMip(p->backdrop) : uis.menuBackShader;
}

static menucommon_s *mouseHoverItem;
static qboolean handlingActivationKey;
static qboolean poppedOnActivation;

static void UI_ClearMouseHover(void)
{
	if (mouseHoverItem) {
		mouseHoverItem->flags &= ~QMF_HASMOUSEFOCUS;
		mouseHoverItem = NULL;
	}
}

void UI_PushMenu( menuframework_s *menu )
{
	int				i;
	menucommon_s*	item;

	// avoid stacking menus invoked by hotkeys
	UI_ClearMouseHover();
	UI_EndSliderDrag();
	for (i=0 ; i<uis.menusp ; i++)
	{
		if (uis.stack[i] == menu)
		{
			uis.menusp = i;
			break;
		}
	}

	if (i == uis.menusp)
	{
		if (uis.menusp >= MAX_MENUDEPTH)
			trap_Error("UI_PushMenu: menu stack overflow");

		uis.stack[uis.menusp++] = menu;
	}

	uis.activemenu = menu;
	panelEntranceStarted[uis.menusp-1] = -1;
	UI_ResetPanelTransform();

	// default cursor position
	menu->cursor      = 0;
	menu->cursor_prev = 0;

	m_entersound = qtrue;

	trap_Key_SetCatcher( KEYCATCH_UI );

	// force first available item to have focus
	for (i=0; i<menu->nitems; i++)
	{
		item = (menucommon_s *)menu->items[i];
		if (!(item->flags & (QMF_GRAYED|QMF_MOUSEONLY|QMF_INACTIVE)))
		{
			menu->cursor_prev = -1;
			Menu_SetCursor( menu, i );
			break;
		}
	}

	uis.firstdraw = qtrue;
}

/* Settings tabs occupy the same stack slot and share their panel entrance. */
void UI_ReplaceSettingsTab(void (*open)(void)) {
 int started = -1;
 if (uis.menusp > 0) started = panelEntranceStarted[--uis.menusp];
 open();
 if (uis.menusp > 0) panelEntranceStarted[uis.menusp-1] = started;
}

/*
=================
UI_PopMenu
=================
*/
void UI_PopMenu (void)
{
	qboolean leavingServers = UI_ServerSceneActive();
	UI_CameraMenuClosed(qfalse);
	UI_EndSliderDrag();
	if(uis.menusp<=0) {
		UI_ForceMenuOff();
		return;
	}
	UI_ClearMouseHover();
	if (handlingActivationKey)
		poppedOnActivation = qtrue;
	else
		trap_S_StartLocalSound( menu_out_sound, CHAN_LOCAL_SOUND );

	uis.menusp--;

	if (uis.menusp < 0)
		trap_Error ("UI_PopMenu: menu stack underflow");

	if (uis.menusp) {
		uis.activemenu = uis.stack[uis.menusp-1];
		UI_ResetPanelTransform();
		if (leavingServers && !UI_ServerSceneActive()) MainMenu_ReturnFromPlay();
		uis.firstdraw = qtrue;
	}
	else {
		UI_ForceMenuOff ();
	}
}

void UI_ForceMenuOff (void)
{
	UI_ClearMouseHover();
	UI_ResetPanelTransform();
	MainMenu_StopPlayTransition();
	UI_CameraMenuClosed(qtrue);
	UI_EndSliderDrag();
	uis.menusp     = 0;
	uis.activemenu = NULL;

	trap_Key_SetCatcher( trap_Key_GetCatcher() & ~KEYCATCH_UI );
	trap_Key_ClearStates();
	trap_Cvar_Set( "cl_paused", "0" );
}

/*
=================
UI_LerpColor
=================
*/
void UI_LerpColor(vec4_t a, vec4_t b, vec4_t c, float t)
{
	int i;

	// lerp and clamp each component
	for (i=0; i<4; i++)
	{
		c[i] = a[i] + t*(b[i]-a[i]);
		if (c[i] < 0)
			c[i] = 0;
		else if (c[i] > 1.0)
			c[i] = 1.0;
	}
}

/*
=================
UI_DrawProportionalString2
=================
*/
static int	propMap[128][3] = {
{0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1},
{0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1},

{0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1},
{0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1},

{0, 0, PROP_SPACE_WIDTH},		// SPACE
{11, 122, 7},	// !
{154, 181, 14},	// "
{55, 122, 17},	// #
{79, 122, 18},	// $
{101, 122, 23},	// %
{153, 122, 18},	// &
{9, 93, 7},		// '
{207, 122, 8},	// (
{230, 122, 9},	// )
{177, 122, 18},	// *
{30, 152, 18},	// +
{85, 181, 7},	// ,
{34, 93, 11},	// -
{110, 181, 6},	// .
{130, 152, 14},	// /

{22, 64, 17},	// 0
{41, 64, 12},	// 1
{58, 64, 17},	// 2
{78, 64, 18},	// 3
{98, 64, 19},	// 4
{120, 64, 18},	// 5
{141, 64, 18},	// 6
{204, 64, 16},	// 7
{162, 64, 17},	// 8
{182, 64, 18},	// 9
{59, 181, 7},	// :
{35,181, 7},	// ;
{203, 152, 14},	// <
{56, 93, 14},	// =
{228, 152, 14},	// >
{177, 181, 18},	// ?

{28, 122, 22},	// @
{5, 4, 18},		// A
{27, 4, 18},	// B
{48, 4, 18},	// C
{69, 4, 17},	// D
{90, 4, 13},	// E
{106, 4, 13},	// F
{121, 4, 18},	// G
{143, 4, 17},	// H
{164, 4, 8},	// I
{175, 4, 16},	// J
{195, 4, 18},	// K
{216, 4, 12},	// L
{230, 4, 23},	// M
{6, 34, 18},	// N
{27, 34, 18},	// O

{48, 34, 18},	// P
{68, 34, 18},	// Q
{90, 34, 17},	// R
{110, 34, 18},	// S
{130, 34, 14},	// T
{146, 34, 18},	// U
{166, 34, 19},	// V
{185, 34, 29},	// W
{215, 34, 18},	// X
{234, 34, 18},	// Y
{5, 64, 14},	// Z
{60, 152, 7},	// [
{106, 151, 13},	// '\'
{83, 152, 7},	// ]
{128, 122, 17},	// ^
{4, 152, 21},	// _

{134, 181, 5},	// '
{5, 4, 18},		// A
{27, 4, 18},	// B
{48, 4, 18},	// C
{69, 4, 17},	// D
{90, 4, 13},	// E
{106, 4, 13},	// F
{121, 4, 18},	// G
{143, 4, 17},	// H
{164, 4, 8},	// I
{175, 4, 16},	// J
{195, 4, 18},	// K
{216, 4, 12},	// L
{230, 4, 23},	// M
{6, 34, 18},	// N
{27, 34, 18},	// O

{48, 34, 18},	// P
{68, 34, 18},	// Q
{90, 34, 17},	// R
{110, 34, 18},	// S
{130, 34, 14},	// T
{146, 34, 18},	// U
{166, 34, 19},	// V
{185, 34, 29},	// W
{215, 34, 18},	// X
{234, 34, 18},	// Y
{5, 64, 14},	// Z
{153, 152, 13},	// {
{11, 181, 5},	// |
{180, 152, 13},	// }
{79, 93, 17},	// ~
{0, 0, -1}		// DEL
};

static int propMapB[26][3] = {
{11, 12, 33},
{49, 12, 31},
{85, 12, 31},
{120, 12, 30},
{156, 12, 21},
{183, 12, 21},
{207, 12, 32},

{13, 55, 30},
{49, 55, 13},
{66, 55, 29},
{101, 55, 31},
{135, 55, 21},
{158, 55, 40},
{204, 55, 32},

{12, 97, 31},
{48, 97, 31},
{82, 97, 30},
{118, 97, 30},
{153, 97, 30},
{185, 97, 25},
{213, 97, 30},

{11, 139, 32},
{42, 139, 51},
{93, 139, 32},
{126, 139, 31},
{158, 139, 25},
};

#define PROPB_GAP_WIDTH		4
#define PROPB_SPACE_WIDTH	12
#define PROPB_HEIGHT		36

/*
=================
UI_DrawBannerString
=================
*/
static void UI_DrawBannerString2( int x, int y, const char* str, vec4_t color )
{
	const char* s;
	unsigned char	ch;
	float	ax;
	float	ay;
	float sx = 1.0f, sy = 1.0f;
	float	aw;
	float	ah;
	float	frow;
	float	fcol;
	float	fwidth;
	float	fheight;

	// draw the colored text
	trap_R_SetColor( color );
	
	if(UI_DrawPanelFont(x,y,str,color,1.0f)) return;
	// MDave: apply the new scaling
#if 0
	ax = x * uis.scale + uis.bias;
	ay = y * uis.scale;
#else
	ax = x;
	ay = y;
	UI_AdjustFrom640(&ax,&ay,&sx,&sy);
#endif

	s = str;
	while ( *s )
	{
		ch = *s & 127;
		if ( ch == ' ' ) {
			// MDave: apply the new scaling
#if 0
			ax += ((float)PROPB_SPACE_WIDTH + (float)PROPB_GAP_WIDTH)* uis.scale;
#else
			ax += ((float)PROPB_SPACE_WIDTH + (float)PROPB_GAP_WIDTH)* sx;
#endif
		}
		else if ( ch >= 'A' && ch <= 'Z' ) {
			ch -= 'A';
			fcol = (float)propMapB[ch][0] / 256.0f;
			frow = (float)propMapB[ch][1] / 256.0f;
			fwidth = (float)propMapB[ch][2] / 256.0f;
			fheight = (float)PROPB_HEIGHT / 256.0f;
			// MDave: apply the new scaling
#if 0
			aw = (float)propMapB[ch][2] * uis.scale;
			ah = (float)PROPB_HEIGHT * uis.scale;
#else
			aw = (float)propMapB[ch][2] * sx;
			ah = (float)PROPB_HEIGHT * sy;
#endif
			trap_R_DrawStretchPic( ax, ay, aw, ah, fcol, frow, fcol+fwidth, frow+fheight, uis.charsetPropB );
			// MDave: apply the new scaling
#if 0
			ax += (aw + (float)PROPB_GAP_WIDTH * uis.scale);
#else
			ax += (aw + (float)PROPB_GAP_WIDTH * sx);
#endif
		}
		s++;
	}

	trap_R_SetColor( NULL );
}

void UI_DrawBannerString( int x, int y, const char* str, int style, vec4_t color ) {
	const char *	s;
	int				ch;
	int				width;
	vec4_t			drawcolor;

	// find the width of the drawn text
	s = str;
	width = 0;
	while ( *s ) {
		ch = *s;
		if ( ch == ' ' ) {
			width += PROPB_SPACE_WIDTH;
		}
		else if ( ch >= 'A' && ch <= 'Z' ) {
			width += propMapB[ch - 'A'][2] + PROPB_GAP_WIDTH;
		}
		s++;
	}
	width -= PROPB_GAP_WIDTH;
	if(ascRuntimeFont.glyphs['M'].glyph) width=Asc_FontWidth(str);

	switch( style & UI_FORMATMASK ) {
		case UI_CENTER:
			x -= width / 2;
			break;

		case UI_RIGHT:
			x -= width;
			break;

		case UI_LEFT:
		default:
			break;
	}

	if ( style & UI_DROPSHADOW ) {
		drawcolor[0] = drawcolor[1] = drawcolor[2] = 0;
		drawcolor[3] = 0.7;
		UI_DrawBannerString2( x+1, y+1, str, drawcolor );
	}

	UI_DrawBannerString2( x, y, str, color );
}


int UI_ProportionalStringWidth( const char* str ) {
	const char *	s;
	int				ch;
	int				charWidth;
	int				width;

	if(ascRuntimeFont.glyphs['M'].glyph) return Asc_FontWidth(str);
	s = str;
	width = 0;
	while ( *s ) {
		ch = *s & 127;
		charWidth = propMap[ch][2];
		if ( charWidth != -1 ) {
			width += charWidth;
			width += PROP_GAP_WIDTH;
		}
		s++;
	}

	width -= PROP_GAP_WIDTH;
	return width;
}

static void UI_DrawProportionalString2( int x, int y, const char* str, vec4_t color, float sizeScale, qhandle_t charset )
{
	const char* s;
	unsigned char	ch;
	float	ax;
	float	ay;
	float sx = 1.0f, sy = 1.0f;
	float	aw = 0;
	float	ah;
	float	frow;
	float	fcol;
	float	fwidth;
	float	fheight;

	if(UI_DrawPanelFont(x,y,str,color,sizeScale)) return;
	// draw the colored text
	trap_R_SetColor( color );
	
	// JUHOX: apply the new scaling
#if 0	
	ax = x * uis.scale + uis.bias;
	ay = y * uis.scale;
#else
	ax = x;
	ay = y;
	UI_AdjustFrom640(&ax,&ay,&sx,&sy);
#endif

	s = str;
	while ( *s )
	{
		ch = *s & 127;
		if ( ch == ' ' ) {
			// JUHOX: apply the new scaling
#if 0
			aw = (float)PROP_SPACE_WIDTH * uis.scale * sizeScale;
#else
			aw = (float)PROP_SPACE_WIDTH * sx * sizeScale;
#endif
		}
		else if ( propMap[ch][2] != -1 ) {
			fcol = (float)propMap[ch][0] / 256.0f;
			frow = (float)propMap[ch][1] / 256.0f;
			fwidth = (float)propMap[ch][2] / 256.0f;
			fheight = (float)PROP_HEIGHT / 256.0f;
			// JUHOX: apply the new scaling
#if 0
			aw = (float)propMap[ch][2] * uis.scale * sizeScale;
			ah = (float)PROP_HEIGHT * uis.scale * sizeScale;
#else
			aw = (float)propMap[ch][2] * sx * sizeScale;
			ah = (float)PROP_HEIGHT * sy * sizeScale;
#endif
			if ( ch == ':' ) {
				trap_R_DrawStretchPic(ax+aw*0.3f,ay+ah*0.3f,aw*0.4f,ah*0.12f,0,0,1,1,uis.whiteShader);
				trap_R_DrawStretchPic(ax+aw*0.3f,ay+ah*0.65f,aw*0.4f,ah*0.12f,0,0,1,1,uis.whiteShader);
			} else {
				trap_R_DrawStretchPic( ax, ay, aw, ah, fcol, frow, fcol+fwidth, frow+fheight, charset );
			}
		}
		// JUHOX: apply the new scaling
#if 0
		ax += (aw + (float)PROP_GAP_WIDTH * uis.scale * sizeScale);
#else
		ax += (aw + (float)PROP_GAP_WIDTH * sx * sizeScale);
#endif
		s++;
	}

	trap_R_SetColor( NULL );
}

/*
=================
UI_ProportionalSizeScale
=================
*/
float UI_ProportionalSizeScale( int style ) {
	if(  style & UI_SMALLFONT ) {
		return PROP_SMALL_SIZE_SCALE;
	}
	if(  style & UI_TINYFONT ) {
		return 0.6;
	}

	return 1.00;
}


/*
=================
UI_DrawProportionalString
=================
*/
void UI_DrawProportionalString( int x, int y, const char* str, int style, vec4_t color ) {
	UI_DrawProportionalStringScale(x,y,str,style,color,UI_ProportionalSizeScale(style));
}

void UI_DrawProportionalStringScale(int x,int y,const char *str,int style,vec4_t color,float sizeScale) {
	vec4_t	drawcolor;
	int		width;

	switch( style & UI_FORMATMASK ) {
		case UI_CENTER:
			width = UI_ProportionalStringWidth( str ) * sizeScale;
			x -= width / 2;
			break;

		case UI_RIGHT:
			width = UI_ProportionalStringWidth( str ) * sizeScale;
			x -= width;
			break;

		case UI_LEFT:
		default:
			break;
	}

	if ( style & UI_DROPSHADOW ) {
		drawcolor[0] = drawcolor[1] = drawcolor[2] = 0;
		drawcolor[3] = 0.7;
		UI_DrawProportionalString2( x+1, y+1, str, drawcolor, sizeScale, uis.charsetProp );
	}

	if ( style & UI_INVERSE ) {
		drawcolor[0] = color[0] * 0.7;
		drawcolor[1] = color[1] * 0.7;
		drawcolor[2] = color[2] * 0.7;
		drawcolor[3] = 0.7;
		UI_DrawProportionalString2( x, y, str, drawcolor, sizeScale, uis.charsetProp );
		return;
	}

	if ( style & UI_PULSE ) {
		drawcolor[0] = color[0] * 0.7;
		drawcolor[1] = color[1] * 0.7;
		drawcolor[2] = color[2] * 0.7;
		drawcolor[3] = 0.7;
		UI_DrawProportionalString2( x, y, str, color, sizeScale, uis.charsetProp );

		drawcolor[0] = color[0];
		drawcolor[1] = color[1];
		drawcolor[2] = color[2];
		drawcolor[3] = 0.7;
		UI_DrawProportionalString2( x, y, str, drawcolor, sizeScale, uis.charsetPropGlow );
		return;
	}

	UI_DrawProportionalString2( x, y, str, color, sizeScale, uis.charsetProp );
}

/*
=================
UI_DrawString2
=================
*/
static void UI_DrawString2( int x, int y, const char* str, vec4_t color, int charw, int charh )
{
	const char* s;
	int	ch;
	int forceColor = qfalse; //APSFIXME;
	vec4_t	tempcolor;
	float	ax;
	float	ay;
	float sx = 1.0f, sy = 1.0f;
	float	aw;
	float	ah;
	float	frow;
	float	fcol;

	if (y < -charh)
		// offscreen
		return;

	// draw the colored text
	trap_R_SetColor( color );
	// JUHOX: apply the new scaling
#if 0	
	ax = x * uis.scale + uis.bias;
	ay = y * uis.scale;
	aw = charw * uis.scale;
	ah = charh * uis.scale;
#else
	ax = x;
	ay = y;
	UI_AdjustFrom640(&ax,&ay,&sx,&sy);
	aw = charw * sx;
	ah = charh * sy;
#endif

	s = str;
	while ( *s )
	{
		if ( Q_IsColorString( s ) )
		{
			if ( !forceColor )
			{
				memcpy( tempcolor, g_color_table[ColorIndex(s[1])], sizeof( tempcolor ) );
				tempcolor[3] = 0.7;
				trap_R_SetColor( tempcolor );
			}
			s += 2;
			continue;
		}

		ch = *s & 255;
		if (ch != ' ')
		{
			frow = (ch>>4)*0.0625;
			fcol = (ch&15)*0.0625;
			/* Fixed-column server data retains the approved narrow atlas. */
			if ( ch == ':' ) {
				trap_R_DrawStretchPic(ax+aw*0.4f,ay+ah*0.3f,aw*0.18f,ah*0.14f,0,0,1,1,uis.whiteShader);
				trap_R_DrawStretchPic(ax+aw*0.4f,ay+ah*0.65f,aw*0.18f,ah*0.14f,0,0,1,1,uis.whiteShader);
			} else {
				trap_R_DrawStretchPic( ax, ay, aw, ah, fcol, frow, fcol + 0.0625, frow + 0.0625, uis.charset );
			}
		}

		ax += (charw*0.7) * sx;
		s++;
	}

	trap_R_SetColor( NULL );
}

/*
=================
JUHOX: UI_DrawStrlen

Returns character count, skiping color escape codes
Exact copy of CG_DrawStrlen()
=================
*/
int UI_DrawStrlen(const char *str) {
	const char *s = str;
	int count = 0;

	while (*s) {
		if (Q_IsColorString(s)) {
			s += 2;
		} else {
			count++;
			s++;
		}
	}

	return count;
}

/*
=================
UI_DrawString
=================
*/
void UI_DrawString( int x, int y, const char* str, int style, vec4_t color )
{
	int		len;
	int		charw;
	int		charh;
	vec4_t	newcolor;
	vec4_t	lowlight;
	float	*drawcolor;
	vec4_t	dropcolor;

	if( !str ) {
		return;
	}

	if ((style & UI_BLINK) && ((uis.realtime/BLINK_DIVISOR) & 1))
		return;

	if (style & UI_SMALLFONT)
	{
		charw =	SMALLCHAR_WIDTH;
		charh =	SMALLCHAR_HEIGHT;
	}
	else if (style & UI_TINYFONT)
	{
		charw =	6;
		charh =	12;
	}
	else if (style & UI_GIANTFONT)
	{
		charw =	GIANTCHAR_WIDTH;
		charh =	GIANTCHAR_HEIGHT;
	}
	else
	{
		charw =	BIGCHAR_WIDTH;
		charh =	BIGCHAR_HEIGHT;
	}

	if (style & UI_PULSE)
	{
		lowlight[0] = 0.8*color[0]; 
		lowlight[1] = 0.8*color[1];
		lowlight[2] = 0.8*color[2];
		lowlight[3] = 0.8*color[3];
		UI_LerpColor(color,lowlight,newcolor,0.5+0.5*sin(uis.realtime/PULSE_DIVISOR));
		drawcolor = newcolor;
	}	
	else
		drawcolor = color;

	switch (style & UI_FORMATMASK)
	{
		case UI_CENTER:
			// center justify at x
			// JUHOX: use UI_DrawStrlen() instead of strlen
#if 0
			len = strlen(str);
#else
			len = UI_DrawStrlen(str);
#endif
			x   = x - len*(charw*0.7)/2;
			break;

		case UI_RIGHT:
			// right justify at x
			// JUHOX: use UI_DrawStrlen() instead of strlen
#if 0
			len = strlen(str);
#else
			len = UI_DrawStrlen(str);
#endif
			x   = x - len*(charw*0.7);
			break;

		default:
			// left justify at x
			break;
	}

	if ( style & UI_DROPSHADOW )
	{
		dropcolor[0] = dropcolor[1] = dropcolor[2] = 0;
		dropcolor[3] = 0.7;
		UI_DrawString2(x+1,y+1,str,dropcolor,charw,charh);
	}

	UI_DrawString2(x,y,str,drawcolor,charw,charh);
}

/*
=================
UI_DrawChar
=================
*/
void UI_DrawChar( int x, int y, int ch, int style, vec4_t color )
{
	char	buff[2];

	buff[0] = ch;
	buff[1] = '\0';

	UI_DrawString( x, y, buff, style, color );
}

qboolean UI_IsFullscreen( void ) {
	if ( uis.activemenu && ( trap_Key_GetCatcher() & KEYCATCH_UI ) ) {
		return uis.activemenu->fullscreen;
	}

	return qfalse;
}

static void NeedCDAction( qboolean result ) {
	if ( !result ) {
		trap_Cmd_ExecuteText( EXEC_APPEND, "quit\n" );
	}
}

static void NeedCDKeyAction( qboolean result ) {
	if ( !result ) {
		trap_Cmd_ExecuteText( EXEC_APPEND, "quit\n" );
	}
}

void UI_SetActiveMenu( uiMenuCommand_t menu ) {
	// this should be the ONLY way the menu system is brought up
	// enusure minumum menu data is cached
	Menu_Cache();

	switch ( menu ) {
	case UIMENU_CHAT_EDITOR:
		MR_ChatEditorOpen();
		return;
	case UIMENU_NONE:
		UI_ForceMenuOff();
		return;
	case UIMENU_MAIN:
		UI_MainMenu();
		return;
	case UIMENU_NEED_CD:
		return;
	case UIMENU_BAD_CD_KEY:
		return;
	case UIMENU_INGAME:
		trap_Cvar_Set( "cl_paused", "1" );
		UI_InGameMenu();
		return;
		
	case UIMENU_TEAM:
	case UIMENU_POSTGAME:
	default:
#ifndef NDEBUG
	  Com_Printf("UI_SetActiveMenu: bad enum %d\n", menu );
#endif
	  break;
	}
}

/*
=================
UI_KeyEvent
=================
*/
static qboolean padFocusNavigation,padMouseHeld;
static qboolean mobileMenus;
static qboolean UI_UsePadCursor(void) {
 return trap_Cvar_VariableValue(mobileMenus ? "com_ascPadConnected" : "ui_padCursor") != 0;
}
static qboolean UI_CursorVisible(void) {
 return !mobileMenus || UI_UsePadCursor() || trap_Cvar_VariableValue("ui_touchCursor") != 0;
}
static void UI_UpdatePadCursor(void) {
 static float remainderX,remainderY;
 float x,y,rate;
 int dx,dy;
 qboolean usePad=UI_UsePadCursor();
 if(mobileMenus && !usePad && padMouseHeld) {
  /* Disconnect while holding A must not leave a slider or touch locked. */
  padMouseHeld=qfalse;
  UI_EndSliderDrag();
 }
 if (!uis.activemenu || !usePad ||
     uis.activemenu==&mrEditor.menu || UI_GamepadTestActive()) {
  remainderX=remainderY=0;
  return;
 }
 x=trap_Cvar_VariableValue("in_menuStickX")/127.0f;
 y=trap_Cvar_VariableValue("in_menuStickY")/127.0f;
 if(!x && !y){remainderX=remainderY=0;return;}
 rate=.49f*Com_Clamp(0,50,uis.frametime);
 remainderX+=x*(.22f+.78f*fabs(x))*rate;
 remainderY+=y*(.22f+.78f*fabs(y))*rate;
 dx=(int)remainderX;dy=(int)remainderY;
 if(dx || dy) {
  remainderX-=dx;remainderY-=dy;
  padFocusNavigation=qfalse;
  UI_MouseEvent(dx,dy);
 }
}
void UI_KeyEvent( int key, int down ) {
	sfxHandle_t		s;
	if(!down) {
        UI_CameraReleaseArrow(MR_DirectionKey(key));
        UI_RosterReleaseArrow(MR_DirectionKey(key));
    }
    if(down && ((key>=K_JOY29 && key<=K_JOY32) || key==K_JOY5 || key==K_JOY6 ||
       key==K_JOY10 || key==K_UPARROW || key==K_DOWNARROW || key==K_LEFTARROW || key==K_RIGHTARROW))
        padFocusNavigation=qtrue;
    if(key==K_JOY1 && !down && padMouseHeld) {key=K_MOUSE1;padMouseHeld=qfalse;}
    else if(key==K_JOY1 && down && uis.activemenu && !padFocusNavigation &&
        UI_UsePadCursor() && uis.activemenu!=&mrEditor.menu && !UI_GamepadTestActive()) {
        menucommon_s *hover;
        UI_MouseEvent(0,0);
        hover=Menu_ItemAtCursor(uis.activemenu);
        key=(hover && hover->type==MTYPE_FIELD && (hover->flags&QMF_HASMOUSEFOCUS))?K_ENTER:K_MOUSE1;
        padMouseHeld=(key==K_MOUSE1);
    }
	if(key==K_MOUSE1 && !down) UI_EndSliderDrag();

	if (!uis.activemenu) {
		return;
	}

	if (UI_TournamentLobbyMouse(key,down)) return;
	if (!down) {
		if (uis.activemenu == &mrEditor.menu && mrEditor.repeatKey == key) mrEditor.repeatKey = 0;
		return;
	}

	if (uis.activemenu != &mrEditor.menu && !UI_GamepadTestActive()) key = MR_DirectionKey(key);
	/* Standard Xbox menu behavior: A accepts and B goes back. */
	if ( key == K_JOY1 && !UI_GamepadTestActive() ) {
		key = K_ENTER;
	} else if ( key == K_JOY2 && !UI_GamepadTestActive() ) {
		key = K_ESCAPE;
	}

	if(key==K_MOUSE1 && panelScale!=1.0f) UI_MouseEvent(0,0);
	if(key!=K_MOUSE1) UI_EndSliderDrag();
	if(key==K_MOUSE1 && UI_BeginSliderDrag()) return;

	handlingActivationKey = key == K_ENTER || key == K_KP_ENTER ||
	                        key == K_MOUSE1 || key == K_MOUSE3;
	poppedOnActivation = qfalse;
	if (uis.activemenu->key)
		s = uis.activemenu->key( key );
	else
		s = Menu_DefaultKey( uis.activemenu, key );

	// Legacy handlers use the move sound for clicks as well as navigation.
	if (handlingActivationKey &&
	    (s == menu_move_sound || s == menu_out_sound ||
	     (poppedOnActivation && (s == 0 || s == menu_null_sound))))
		s = menu_confirm_sound;
	if (handlingActivationKey && s == menu_confirm_sound)
		m_entersound = qfalse;
	handlingActivationKey = qfalse;

	if ((s > 0) && (s != menu_null_sound))
		trap_S_StartLocalSound( s, CHAN_LOCAL_SOUND );
}

/*
=================
UI_MouseEvent
=================
*/
void UI_MouseEvent( int dx, int dy )
{
	int				i;
	menucommon_s*	m;
	menuframework_s *menu;
	float panelCursorX, panelCursorY;

	if (!uis.activemenu)
		return;

	// update mouse screen position
	uis.cursorx = Com_Clamp(-menuCanvasLeft/uis.scaleX,
		SCREEN_WIDTH+menuCanvasLeft/uis.scaleX,uis.cursorx+dx);

	uis.cursory += dy;
	if (uis.cursory < 0)
		uis.cursory = 0;
	else if (uis.cursory > SCREEN_HEIGHT)
		uis.cursory = SCREEN_HEIGHT;

	// region test the active menu items
	if(UI_UpdateSliderDrag()) return;
	panelCursorX = UI_PanelCursorX();
	panelCursorY = UI_PanelCursorY();
	menu = uis.activemenu;
	for (i=0; i<menu->nitems; i++)
	{
		m = (menucommon_s*)menu->items[i];

		if (m->flags & (QMF_GRAYED|QMF_INACTIVE|QMF_HIDDEN))
			continue;

		if ((panelCursorX < m->left) ||
			(panelCursorX > m->right) ||
			(panelCursorY < m->top) ||
			(panelCursorY > m->bottom))
		{
			// cursor out of item bounds
			continue;
		}

		if (menu->cursor != i)
			Menu_SetCursor( menu, i );
		if (uis.activemenu != menu)
			return;

		if (mouseHoverItem != m) {
			UI_ClearMouseHover();
			mouseHoverItem = m;
			if ((dx || dy) && m->callback && !(m->flags & QMF_SILENT) &&
			    m->type != MTYPE_FIELD && m->type != MTYPE_SLIDER &&
			    m->type != MTYPE_SCROLLLIST)
				trap_S_StartLocalSound( menu_hover_sound, CHAN_LOCAL_SOUND );
		}

		m->flags |= QMF_HASMOUSEFOCUS;
		return;
	}

	UI_ClearMouseHover();
}

/* Android reports 640x480 coordinates over the whole screen. Convert through
 * the same safe canvas and panel transform used to draw the current menu. */
void UI_TouchEvent(int x,int y,int step) {
 menuframework_s *menu=uis.activemenu;
 float canvasX,px,py;
 qboolean handled;
 if(!mobileMenus || trap_Cvar_VariableValue("ui_touchCursor") ||
    !menu || uis.firstdraw || MainMenu_PlayTransitionActive() ||
    !(trap_Key_GetCatcher() & KEYCATCH_UI) || uis.scaleX<=0 || panelScale<=0 ||
    x<0 || x>=SCREEN_WIDTH || y<0 || y>=SCREEN_HEIGHT || step < -1 || step > 1) return;
 canvasX=(x*(float)uis.glconfig.vidWidth/SCREEN_WIDTH-menuCanvasLeft)/uis.scaleX;
 px=(canvasX-panelX)/panelScale;
 py=(y-panelY)/panelScale;
 /* A swipe only pages a carousel. A tap on a moving card is consumed. */
 handled=UI_TouchMapCarousel(px,py,step) || UI_TouchRosterCarousel(px,py,step);
 if(step || handled) {
  if(step && handled && menu_move_sound>0 && menu_move_sound!=menu_null_sound)
   trap_S_StartLocalSound(menu_move_sound,CHAN_LOCAL_SOUND);
  return;
 }
 if(padMouseHeld) return;
 uis.cursorx=(int)floor(canvasX+.5f);
 uis.cursory=y;
 UI_MouseEvent(0,0);
 /* Empty space must never click the last focused button or spin control. */
 if(uis.activemenu!=menu || (!mouseHoverItem && !UI_GamepadDiagramHit(px,py))) return;
 UI_KeyEvent(K_MOUSE1,qtrue);
 UI_KeyEvent(K_MOUSE1,qfalse);
}

char *UI_Argv( int arg ) {
	static char	buffer[MAX_STRING_CHARS];

	trap_Argv( arg, buffer, sizeof( buffer ) );

	return buffer;
}


char *UI_Cvar_VariableString( const char *var_name ) {
	static char	buffer[MAX_STRING_CHARS];

	trap_Cvar_VariableStringBuffer( var_name, buffer, sizeof( buffer ) );

	return buffer;
}


/*
=================
UI_Cache
=================
*/
void UI_Cache_f( void ) {
	MainMenu_Cache();
	InGame_Cache();
	ConfirmMenu_Cache();
	PlayerModel_Cache();
	Controls_Cache();
	Preferences_Cache();
	ServerInfo_Cache();
	SpecifyServer_Cache();
	ArenaServers_Cache();
	StartServer_Cache();
	ServerOptions_Cache();
	SystemSettings_Cache();
}

/*
=================
JUHOX: UI_LFEdit_f
=================
*/
#if MAPLENSFLARES
static void UI_LFEdit_f(void) {
	const char* mapname;

	if (trap_Argc() != 2) return;

	mapname = UI_Argv(1);
	if (!mapname) return;
	if (!mapname[0]) return;

	trap_Cvar_SetValue("sv_maxclients", 1);
	trap_Cvar_SetValue("dedicated", 0);
	trap_Cvar_SetValue("sv_pure", 0);
	trap_Cvar_SetValue("g_editmode", EM_mlf);
	trap_Cvar_SetValue("g_gametype", 0);

	// the wait commands will allow the dedicated to take effect
	trap_Cmd_ExecuteText(EXEC_APPEND, va( "wait ; wait ; devmap %s\n", mapname));
}
#endif

/*
=================
UI_ConsoleCommand
=================
*/
qboolean UI_ConsoleCommand( int realTime ) {
	char	*cmd;

	cmd = UI_Argv( 0 );
	if(!Q_stricmp(cmd,"ui_profile")){UI_ProfileMenu();return qtrue;}
	if(!Q_stricmp(cmd,"ui_mr_finish") && trap_Cvar_VariableValue("developer")){trap_Cmd_ExecuteText(EXEC_APPEND,!Q_stricmp(UI_Argv(1),"options")?"wait 60; exec review-apply-after.cfg\n":"wait 240; screenshotJPEG final-struggle-running; quit\n");return qtrue;}

	// ensure minimum menu data is available
	Menu_Cache();
 if(!Q_stricmp(cmd,"ui_mr_family") && trap_Cvar_VariableValue("developer")) {
  char family[16];trap_Argv(1,family,sizeof(family));
  if(!strcmp(family,"keyboard")||!strcmp(family,"xbox")||!strcmp(family,"ps"))trap_Cvar_Set("in_lastInputFamily",family);
  return qtrue;
 }
	/* Native pointer path for developer-only hitbox/drag regression checks. */
 if(!Q_stricmp(cmd,"ui_mr_point") && trap_Cvar_VariableValue("developer")) {
  int x=atoi(UI_Argv(1)),y=atoi(UI_Argv(2));char action[16];trap_Argv(3,action,sizeof(action));
  UI_MouseEvent(x-(int)uis.cursorx,y-(int)uis.cursory);
  if(!strcmp(action,"click")){UI_KeyEvent(K_MOUSE1,qtrue);UI_KeyEvent(K_MOUSE1,qfalse);}
  else if(!strcmp(action,"down"))UI_KeyEvent(K_MOUSE1,qtrue);
  else if(!strcmp(action,"up"))UI_KeyEvent(K_MOUSE1,qfalse);
  if(uis.activemenu){menucommon_s *item=Menu_ItemAtCursor(uis.activemenu);Com_Printf("UI MR pointer %d %d: focus %d\n",x,y,item?item->id:-1);}return qtrue;
 }
	/* Scripted native menu-input regression checks; no gameplay bindings. */
	if(!Q_stricmp(cmd,"ui_mr_key") && trap_Cvar_VariableValue("developer")){
		int i,j;char arg[20];static const char *names[]={"up","down","left","right","enter","back","lb","rb","r3","start","lt","ls","x","y","delete","home","end","padup","paddown","padleft","padright","padconfirm","padback"};static const int keys[]={K_UPARROW,K_DOWNARROW,K_LEFTARROW,K_RIGHTARROW,K_ENTER,K_ESCAPE,K_JOY5,K_JOY6,K_JOY10,K_JOY8,K_JOY16,K_JOY9,K_JOY3,K_JOY4,K_BACKSPACE,K_HOME,K_END,K_JOY29,K_JOY31,K_JOY32,K_JOY30,K_JOY1,K_JOY2};
		for(i=1;i<trap_Argc()&&i<17;i++){trap_Argv(i,arg,sizeof(arg));if(!Q_stricmpn(arg,"char:",5)){int ch=atoi(arg+5);if(ch>0&&ch<256)UI_KeyEvent(K_CHAR_FLAG|ch,qtrue);continue;}for(j=0;j<ARRAY_LEN(names);j++)if(!strcmp(arg,names[j])){menucommon_s *from=uis.activemenu?Menu_ItemAtCursor(uis.activemenu):NULL;Com_Printf("UI MR input key: %s item %d flags %d callback %d\n",arg,from?from->id:-1,from?from->flags:0,from&&from->callback?1:0);UI_KeyEvent(keys[j],qtrue);break;}}
		if(uis.activemenu){menucommon_s *item=Menu_ItemAtCursor(uis.activemenu);Com_Printf("UI MR input focus: %d\n",item?item->id:-1);}return qtrue;
	}
	/* Developer shortcut for validating both legacy and full-body previews. */
	if(!Q_stricmp(cmd,"ui_mr_review") && trap_Cvar_VariableValue("developer")) {
		char page[16];trap_Argv(1,page,sizeof(page));
		UI_ForceMenuOff();
		if(!Q_stricmp(page,"pause"))UI_SetActiveMenu(UIMENU_INGAME);
        else if(!Q_stricmp(page,"admin"))UI_ServerAdminMenu();
        else if(!Q_stricmp(page,"livebots"))UI_AscendantBotsMenu();
        else if(!Q_stricmp(page,"direct"))UI_SpecifyServerMenu();
        else if(!Q_stricmp(page,"controller"))UI_GamepadMenu();
		else if(!Q_stricmp(page,"options"))UI_SystemSettingsMenu();
		else if(!Q_stricmp(page,"general"))UI_PreferencesMenu();
		else if(!Q_stricmp(page,"main"))UI_MainMenu();
		else if(!Q_stricmp(page,"servers"))UI_ArenaServersMenu();
		else if(!Q_stricmp(page,"character"))UI_PlayerModelMenu();
		else if(!Q_stricmp(page,"bots"))UI_HeadBotsMenu(qfalse);
		else if(!Q_stricmp(page,"mode"))UI_MenuRemakeReview(-1);
		else UI_MenuRemakeReview(!Q_stricmp(page,"setup")?1+(int)Com_Clamp(0,4,atoi(UI_Argv(2))):0);
		return qtrue;
	}
	if ( Q_stricmp(cmd,"ui_playermodel") == 0 && trap_Cvar_VariableValue("developer") ) {
		UI_PlayerModelMenu();
		return qtrue;
	}
	if ( Q_stricmp (cmd, "ui_cache") == 0 ) {
		UI_Cache_f();
		return qtrue;
	}
	if ( !Q_stricmp( cmd, "ui_camera" ) ) {
		UI_CameraMenu();
		return qtrue;
	}
	if ( !Q_stricmp( cmd, "ui_gamepad" ) ) {
		UI_GamepadMenu();
		return qtrue;
	}
	if ( Q_stricmp( cmd, "ui_ascendant_team" ) == 0 ) {
		UI_TeamMainMenu();
		return qtrue;
	}
#if MAPLENSFLARES	// JUHOX: commands for map lens flares
	if (Q_stricmp(cmd, "lfedit") == 0) {
		UI_LFEdit_f();
		return qtrue;
	}
#endif
	return qfalse;
}

/*
=================
UI_Shutdown
=================
*/
void UI_Shutdown( void ) {
	MainMenu_StopPlayTransition();
	trap_Cvar_SetValue("ui_padTestUntil",0);
}

/*
=================
UI_Init
=================
*/
/* CGame can read cvars but cannot enumerate bindings for each device. */
void UI_ControlKeyLabel(int key,qboolean sony,char *label,int size) {
    static const char *padNames[2][32] = {
        {"A","B","X","Y","LB","RB","View","Menu","LS","RS",NULL,NULL,NULL,NULL,NULL,"LT","RT",
         NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,"D-pad Up","D-pad Right","D-pad Down","D-pad Left"},
        {"Cross","Circle","Square","Triangle","L1","R1","Share","Options","L3","R3",NULL,NULL,NULL,NULL,NULL,"L2","R2",
         NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,"D-pad Up","D-pad Right","D-pad Down","D-pad Left"}
    };
    const char *pad = key>=K_JOY1 && key<=K_JOY32 ? padNames[sony][key-K_JOY1] : NULL;
    if (pad) Q_strncpyz(label,pad,size);
    else {
        trap_Key_KeynumToStringBuf(key,label,size);
        Q_strupr(label);
    }
}

static void UI_UpdateClashBindings(void) {
    static const char *names[2][3] = {
        {"ui_clashKeyPush","ui_clashKeyGuard","ui_clashKeyAura"},
        {"ui_clashPadPush","ui_clashPadGuard","ui_clashPadAura"}
    };
    static const char *actions[3][2] = {
        {"+attack","+button0"},{"+button10",NULL},{"+button7","+asc_aura"}
    };
    char binding[64], label[32], values[2][3][32];
    int key, action, family, pass;
    qboolean sony = trap_Cvar_VariableValue("ui_padStyle")>0 || trap_Cvar_VariableValue("in_xinput")==2;
    memset(values,0,sizeof(values));
    for (pass=0;pass<2;pass++) for (key=0;key<256;key++) {
        /* Mouse buttons take priority when a keyboard action has two binds. */
        if ((key>=K_MOUSE1 && key<=K_MOUSE5) != (pass==0)) continue;
        family = key>=K_JOY1 && key<=K_JOY32;
        trap_Key_GetBindingBuf(key,binding,sizeof(binding));
        if (!binding[0]) continue;
        for (action=0;action<3;action++) {
            if (values[family][action][0] || (Q_stricmp(binding,actions[action][0])
                && (!actions[action][1] || Q_stricmp(binding,actions[action][1])))) continue;
            UI_ControlKeyLabel(key,sony,label,sizeof(label));
            Q_strncpyz(values[family][action],label,sizeof(values[family][action]));
        }
    }
    for (family=0;family<2;family++) for (action=0;action<3;action++)
        trap_Cvar_Set(names[family][action],values[family][action]);
}

void UI_Init( void ) {
	/* Reacquire all renderer handles after a UI/video restart. */
	uis.menuAssetsCached = qfalse;
	UI_RegisterCvars();
	mobileMenus = trap_Cvar_VariableValue("com_ascMobile") != 0;
	if (mobileMenus) trap_Cvar_Register(NULL,"ui_touchCursor","0",CVAR_ARCHIVE);
	UI_ProfileInit();
	UI_UpdateClashBindings();
	UI_InitGameinfo();

	// cache redundant calulations
	trap_GetGlconfig( &uis.glconfig );

	// for 640x480 virtualized screen
	// JUHOX: wide screen option not very helpful; instead scale X & Y independent from each other
#if 0
	uis.scale = uis.glconfig.vidHeight * (1.0/480.0);
	if ( uis.glconfig.vidWidth * 480 > uis.glconfig.vidHeight * 640 ) {
		// wide screen
		uis.bias = 0.5 * ( uis.glconfig.vidWidth - ( uis.glconfig.vidHeight * (640.0/480.0) ) );
	}
	else {
		// no wide screen
		uis.bias = 0;
	}
#else
	UI_UpdateCanvas();
#endif

	// initialize the menu system
	Menu_Cache();
	MainMenu_PreloadFighter();

	uis.activemenu = NULL;
	uis.menusp     = 0;
}

/*
================
UI_AdjustFrom640

Adjusted for resolution and screen aspect ratio
================
*/
void UI_AdjustFrom640( float *x, float *y, float *w, float *h ) {
	if (drawingPanel) {
		*x = *x * panelScale + panelX;
		*y = *y * panelScale + panelY;
		*w *= panelScale;
		*h *= panelScale;
	}
	// expect valid pointers
	// JUHOX: apply the new scaling
#if 0
	*x = *x * uis.scale + uis.bias;
	*y *= uis.scale;
	*w *= uis.scale;
	*h *= uis.scale;
#else
	*x = *x * uis.scaleX + menuCanvasLeft;
	*y *= uis.scaleY;
	*w *= uis.scaleX;
	*h *= uis.scaleY;
#endif
}

void UI_DrawNamedPic( float x, float y, float width, float height, const char *picname ) {
	qhandle_t	hShader;

	hShader = trap_R_RegisterShaderNoMip( picname );
	UI_AdjustFrom640( &x, &y, &width, &height );
	trap_R_DrawStretchPic( x, y, width, height, 0, 0, 1, 1, hShader );
}

void UI_DrawHandlePic( float x, float y, float w, float h, qhandle_t hShader ) {
	float	s0;
	float	s1;
	float	t0;
	float	t1;

	if( w < 0 ) {	// flip about vertical
		w  = -w;
		s0 = 1;
		s1 = 0;
	}
	else {
		s0 = 0;
		s1 = 1;
	}

	if( h < 0 ) {	// flip about horizontal
		h  = -h;
		t0 = 1;
		t1 = 0;
	}
	else {
		t0 = 0;
		t1 = 1;
	}
	
	UI_AdjustFrom640( &x, &y, &w, &h );
	trap_R_DrawStretchPic( x, y, w, h, s0, t0, s1, t1, hShader );
}

/*
================
UI_FillRect

Coordinates are 640*480 virtual values
=================
*/
void UI_FillRect( float x, float y, float width, float height, const float *color ) {
	trap_R_SetColor( color );

	UI_AdjustFrom640( &x, &y, &width, &height );
	trap_R_DrawStretchPic( x, y, width, height, 0, 0, 0, 0, uis.whiteShader );

	trap_R_SetColor( NULL );
}

/*
================
UI_DrawRect

Coordinates are 640*480 virtual values
=================
*/
void UI_DrawRect( float x, float y, float width, float height, const float *color ) {
	trap_R_SetColor( color );

	UI_AdjustFrom640( &x, &y, &width, &height );

	trap_R_DrawStretchPic( x, y, width, 1, 0, 0, 0, 0, uis.whiteShader );
	trap_R_DrawStretchPic( x, y, 1, height, 0, 0, 0, 0, uis.whiteShader );
	trap_R_DrawStretchPic( x, y + height - 1, width, 1, 0, 0, 0, 0, uis.whiteShader );
	trap_R_DrawStretchPic( x + width - 1, y, 1, height, 0, 0, 0, 0, uis.whiteShader );

	trap_R_SetColor( NULL );
}

void UI_SetColor( const float *rgba ) {
	trap_R_SetColor( rgba );
}

void UI_UpdateScreen( void ) {
	trap_UpdateScreen();
}

/*
===============
UI_MenuScene
===============
*/
void UI_MenuScene( void ) {
	refdef_t		refdef;
	refEntity_t		ent;
	vec3_t			origin;
	vec3_t			angles;
	float			adjust;
	float			x, y, w, h;
	float			xx;
	vec3_t			mins = {-128, -128, -128};
	vec3_t			maxs = {128, 128, 128};
	float			len;

	// setup the refdef

	memset( &refdef, 0, sizeof( refdef ) );

	refdef.rdflags = RDF_NOWORLDMODEL;

	AxisClear( refdef.viewaxis );

	x = 0;
	y = 0;
	w = 640;
	h = 480;
	UI_AdjustFrom640( &x, &y, &w, &h );
	refdef.x = x;
	refdef.y = y;
	refdef.width = w;
	refdef.height = h;

	//adjust = 1.0f * sin( (float)uis.realtime / 5000 );

	refdef.fov_x = (int)((float)refdef.width / 640.0f * 35.0f);
	xx = refdef.width / tan( refdef.fov_x / 360 * M_PI );
	refdef.fov_y = atan2( refdef.height, xx );
	refdef.fov_y *= ( 360 / M_PI );

	/*
	refdef.fov_x = 20 + adjust;
	refdef.fov_y = 15 + adjust;
	*/
	refdef.time = uis.realtime;

	// calculate distance so the scene fills the box
	len = 0.5 * ( maxs[2] - mins[2] );		
	origin[0] = len / tan( DEG2RAD(refdef.fov_x) * 0.5 );
	origin[1] = 0.5 * ( mins[1] + maxs[1] );
	origin[2] = -0.5 * ( mins[2] + maxs[2] );
/*
	origin[0] = 640; //z depth
	origin[1] = 0; //x depth
	origin[2] = 0; //y depth
*/
	trap_R_ClearScene();

	// add the model

	memset( &ent, 0, sizeof(ent) );

	adjust = 2.5f * sin( (float)uis.realtime / 5000 );
	VectorSet( angles, 0, 180 + adjust, 0 );
	AnglesToAxis( angles, ent.axis );
	ent.hModel = uis.sceneModel;
	VectorCopy( origin, ent.origin );
	VectorCopy( origin, ent.lightingOrigin );
	ent.renderfx = RF_LIGHTING_ORIGIN | RF_NOSHADOW;
	VectorCopy( ent.origin, ent.oldorigin );

	trap_R_AddRefEntityToScene( &ent );
	trap_R_RenderScene( &refdef );
}

/*
===============
UI_MenuLogo
===============
*/
void UI_MenuLogo( void ) {
	refdef_t		refdef;
	refEntity_t		ent;
	vec3_t			origin;
	vec3_t			angles;
	float			adjust;
	float			x, y, w, h;
	float			xx;
	vec3_t			mins = {-128, -128, -128};
	vec3_t			maxs = {128, 128, 128};
	float			len;

	// setup the refdef

	memset( &refdef, 0, sizeof( refdef ) );

	refdef.rdflags = RDF_NOWORLDMODEL;

	AxisClear( refdef.viewaxis );

	x = -19;
	y = -28;
	w = 205;
	h = 153;
	UI_AdjustFrom640( &x, &y, &w, &h );
	refdef.x = x;
	refdef.y = y;
	refdef.width = w;
	refdef.height = h;

	//adjust = 1.0f * sin( (float)uis.realtime / 5000 );

	refdef.fov_x = (int)((float)refdef.width / 640.0f * 35.0f);
	xx = refdef.width / tan( refdef.fov_x / 360 * M_PI );
	refdef.fov_y = atan2( refdef.height, xx );
	refdef.fov_y *= ( 360 / M_PI );

	/*
	refdef.fov_x = 20 + adjust;
	refdef.fov_y = 15 + adjust;
	*/
	refdef.time = uis.realtime;

	// calculate distance so the scene fills the box
	len = 0.5 * ( maxs[2] - mins[2] );		
	origin[0] = len / tan( DEG2RAD(refdef.fov_x) * 0.5 );
	origin[1] = 0.5 * ( mins[1] + maxs[1] );
	origin[2] = -0.5 * ( mins[2] + maxs[2] );
/*
	origin[0] = 640; //z depth
	origin[1] = 0; //x depth
	origin[2] = 0; //y depth
*/
	trap_R_ClearScene();

	// add the model

	memset( &ent, 0, sizeof(ent) );

	adjust = -2.5f * sin( (float)uis.realtime / 5000 );
	VectorSet( angles, 0, 180 + adjust, 0 );
	AnglesToAxis( angles, ent.axis );
	ent.hModel = uis.logoModel;
	VectorCopy( origin, ent.origin );
	VectorCopy( origin, ent.lightingOrigin );
	ent.renderfx = RF_LIGHTING_ORIGIN | RF_NOSHADOW;
	VectorCopy( ent.origin, ent.oldorigin );

	trap_R_AddRefEntityToScene( &ent );
	trap_R_RenderScene( &refdef );
}

/*
=================
JUHOX: UI_DrawBackPic
=================
*/
void UI_DrawBackPic(qboolean drawPic) {
	float x, y, w, h;
	if (!drawPic) {
		UI_FillRect(0, 0, 640, 480, colorBlack);
	}
	else {
		x = 0;
		y = 0;
		w = 640;
		h = 480;
		UI_AdjustFrom640(&x, &y, &w, &h);
		trap_R_DrawStretchPic(x, y, w, h, 0, 0, 1, 768.0/1024.0, uis.menuBackShader);
	}
}

/*
=================
UI_Refresh
=================
*/
static struct {
	menuframework_s menu;
	menuaction_s back;
	const char *heading;
	const char *body;
	char detail[448];
} modResult;

static void UI_ModResultBack(void *item,int event) {
	if(event==QM_ACTIVATED) UI_PopMenu();
}

static void UI_ModResultButton(void *ptr) {
	menucommon_s *item=ptr;
	MR_SettingsBox(item,item->name,qfalse);
}

static void UI_ModResultDraw(void) {
	vec4_t shade={0,0,0,.48f};
	const char *p=modResult.detail;
	int row=0;
	UI_FillScreen(shade);
	UI_BeginPanelEntrance();
	MR_Slate(116,124,408,220,qfalse);
	MR_Text(144,147,352,UI_SettingsText(modResult.heading),.55f,mrInk);
	UI_FillRect(144,172,352,.7f,mrCyan);
	if(modResult.body) MR_Text(144,187,352,UI_SettingsText(modResult.body),.36f,mrInk);
	while(*p && row<5) {
		char line[192];
		int n=0,lastSpace=0;
		while(p[n] && n<(int)sizeof(line)-1) {
			line[n]=p[n];
			if(p[n]==' ') lastSpace=n;
			line[++n]='\0';
			if(UI_ProportionalStringWidth(line)*.29f>352) {
				n=lastSpace?lastSpace:n-1;
				break;
			}
		}
		line[n]='\0';
		MR_Text(144,(modResult.body?216:192)+row*14,352,line,.29f,mrCyan);
		p+=n;
		while(*p==' ') p++;
		row++;
	}
	Menu_Draw(&modResult.menu);
}

static void UI_ReadModResultDetail(void) {
	static const char *prefixes[]={
		"Unsafe ZIP path:", "Unsafe RAR path:", "Missing shader or texture:",
		"Missing texture:", "Missing animation.cfg:", "Missing roster icon:",
		"Missing tier1 IQM or full MD3 set:"
	};
	char detail[448];
	int i,length;
	trap_Cvar_VariableStringBuffer("ui_ascendantModDetail",detail,sizeof(detail));
	for(i=0;i<ARRAY_LEN(prefixes);i++) {
		length=strlen(prefixes[i]);
		if(!Q_strncmp(detail,prefixes[i],length)) {
			Com_sprintf(modResult.detail,sizeof(modResult.detail),"%s%s",UI_SettingsText(prefixes[i]),detail+length);
			return;
		}
	}
	Q_strncpyz(modResult.detail,detail,sizeof(modResult.detail));
}

static void UI_CheckModsResult(void) {
	char status[32];
	if(!uis.activemenu || uis.activemenu==&modResult.menu ||
		!trap_Cvar_VariableValue("ui_ascendantMods")) return;
	trap_Cvar_VariableStringBuffer("ui_ascendantModStatus",status,sizeof(status));
	if(!*status) return;
	trap_Cvar_Set("ui_ascendantModStatus","");
	memset(&modResult,0,sizeof(modResult));
	modResult.menu.fullscreen=uis.activemenu->fullscreen;
	modResult.menu.draw=UI_ModResultDraw;
	if(!strcmp(status,"installed")) {
		modResult.heading="Mod installed";
		modResult.body="Restart Ascendant to use the new content.";
	} else if(!strcmp(status,"unchanged")) {
		modResult.heading="Mod already installed";
		modResult.body="This pack has no new files.";
	} else {
		modResult.heading="Mod import failed";
		modResult.body="The mod importer could not start or finish.";
	}
	if(!strcmp(status,"installed") || !strcmp(status,"failed"))
		UI_ReadModResultDetail();
	if(!strcmp(status,"failed") && modResult.detail[0]) modResult.body=NULL;
	trap_Cvar_Set("ui_ascendantModDetail","");
	MR_Button(&modResult.back.generic,358,303,138,27,"BACK");
	modResult.back.generic.callback=UI_ModResultBack;
	modResult.back.generic.ownerdraw=UI_ModResultButton;
	Menu_AddItem(&modResult.menu,&modResult.back);
	UI_PushMenu(&modResult.menu);
}

void UI_Refresh( int realtime )
{
 int drawStarted;
 static int lastClashHints, displayRevision=-1;
 int revision=(int)trap_Cvar_VariableValue("cl_videoRevision");
 if (!lastClashHints || realtime-lastClashHints >= 350 || realtime<lastClashHints) {
    lastClashHints=realtime;
    UI_UpdateClashBindings();
 }
 if(revision!=displayRevision){displayRevision=revision;trap_GetGlconfig(&uis.glconfig);UI_UpdateCanvas();}

	uis.frametime = realtime - uis.realtime;
	uis.realtime  = realtime;

	if ( !( trap_Key_GetCatcher() & KEYCATCH_UI ) ) {
		return;
	}

	UI_UpdateCvars();
	UI_UpdatePadCursor();
	UI_CheckModsResult();

	if ( uis.activemenu )
	{
		if (uis.activemenu->fullscreen)
		{
			// draw the background
			if(!uis.hideBack && !MainMenu_PlayTransitionActive()){UI_DrawBackdrop(UI_MenuBackdrop());}
			if(!uis.hideEarth){UI_MenuScene();}
			if(uis.showFrame){Menu_Frame();}
			if(uis.showSide){Menu_Side();}
			Menu_Common(uis.menuamount);
		}

		drawStarted=trap_Milliseconds();
		if (uis.activemenu->draw)
			uis.activemenu->draw();
		else
			Menu_Draw( uis.activemenu );
		drawingPanel = qfalse;
		UI_ProfileMenuLoad("menu-draw","active-menu",drawStarted);

		if( uis.firstdraw ) {
			char family[16];trap_Cvar_VariableStringBuffer("in_lastInputFamily",family,sizeof(family));
			/* Do not let the stationary mouse steal a newly opened controller menu. */
			if(UI_CursorVisible()&&strcmp(family,"xbox")&&strcmp(family,"ps"))UI_MouseEvent(0,0);
			uis.firstdraw = qfalse;
		}
	}

	if (MainMenu_PlayTransitionActive()) return;

	// draw cursor
	UI_SetColor( NULL );
	if (UI_CursorVisible()) UI_DrawHandlePic( uis.cursorx-16, uis.cursory-16, 32, 32, uis.cursor);

#ifndef NDEBUG
	if (uis.debug)
	{
		// cursor coordinates
		UI_DrawString( 0, 0, va("(%d,%d)",uis.cursorx,uis.cursory), UI_LEFT|UI_SMALLFONT|UI_DROPSHADOW, colorRed );
	}
#endif

	// delay playing the enter sound until after the
	// menu has been drawn, to avoid delay while
	// caching images
	if (m_entersound)
	{
		trap_S_StartLocalSound( menu_in_sound, CHAN_LOCAL_SOUND );
		m_entersound = qfalse;
	}
}

void UI_DrawTextBox (int x, int y, int width, int lines)
{
	UI_FillRect( x + BIGCHAR_WIDTH/2, y + BIGCHAR_HEIGHT/2, ( width + 1 ) * BIGCHAR_WIDTH, ( lines + 1 ) * BIGCHAR_HEIGHT, colorBlack );
	UI_DrawRect( x + BIGCHAR_WIDTH/2, y + BIGCHAR_HEIGHT/2, ( width + 1 ) * BIGCHAR_WIDTH, ( lines + 1 ) * BIGCHAR_HEIGHT, colorWhite );
}

qboolean UI_CursorInRect (int x, int y, int width, int height)
{
	float cursorX = UI_PanelCursorX();
	float cursorY = UI_PanelCursorY();
	if (cursorX < x ||
		cursorY < y ||
		cursorX > x+width ||
		cursorY > y+height)
		return qfalse;

	return qtrue;
}
