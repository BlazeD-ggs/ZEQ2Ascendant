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
// cl_scrn.c -- master for refresh, status bar, console, chat, notify, etc

#include "client.h"

static fontInfo_t consoleTextFont;
static qboolean consoleTextMode;
static fontInfo_t ascChatFont;
static qhandle_t ascChatFrameShader,ascChatPillShader;
void SCR_AscChatFrame(float x,float y,float w,float h) {
	qhandle_t shader=ascChatFrameShader;
	float sx[4]={0,24.0f/512,488.0f/512,1},sy[4]={0,24.0f/256,232.0f/256,1};
	float dx[4],dy[4],ax,ay,aw,ah;int r,c;vec4_t tint={1,1,1,1};
	dx[0]=x;dx[1]=x+14;dx[2]=x+w-14;dx[3]=x+w;
	dy[0]=y;dy[1]=y+14;dy[2]=y+h-14;dy[3]=y+h;
	re.SetColor(tint);
	for(r=0;r<3;r++) for(c=0;c<3;c++) {
		ax=dx[c];ay=dy[r];aw=dx[c+1]-ax;ah=dy[r+1]-ay;
		SCR_AdjustFrom640(&ax,&ay,&aw,&ah);
		re.DrawStretchPic(ax,ay,aw,ah,sx[c],sy[r],sx[c+1],sy[r+1],shader);
	}
	re.SetColor(NULL);
}
/* Draw the same pill as the pause menu, preserving its bevels at each width. */
void SCR_AscChatButton(float x,float y,float w,float h,qboolean selected) {
	static const float uv[]={0,.0625f,.9375f,1};
	static const vec4_t glow={.02f,.58f,1,.16f};
	static const vec4_t cyan={.05f,.75f,1,1},gold={1,.70f,.20f,1};
	float ax=x,ay=y,aw=w,ah=h,cap,stop[4];
	int i;
	SCR_AdjustFrom640(&ax,&ay,&aw,&ah);
	cap=Com_Clamp(0,aw*.5f,ah*.5f);
	stop[0]=ax;stop[1]=ax+cap;stop[2]=ax+aw-cap;stop[3]=ax+aw;
	re.SetColor(NULL);
	for (i=0;i<3;i++)
		re.DrawStretchPic(stop[i],ay,stop[i+1]-stop[i],ah,uv[i],0,uv[i+1],1,ascChatPillShader);
	if (selected && w>16 && h>10) {
		SCR_FillRect(x+6,y+3,w-12,h-6,glow);
		SCR_FillRect(x+3,y+5,1.5f,h-10,cyan);
		SCR_FillRect(x+7,y+h-2,w-14,1,gold);
	}
}

void SCR_AscChatFont(void) {
	re.RegisterFont("interface/fonts/Oxanium-SemiBold.ttf",96,&ascChatFont);
	ascChatFrameShader=re.RegisterShaderNoMip("interface/ascendant/loading_card_v2.png");
	ascChatPillShader=re.RegisterShaderNoMip("interface/ascendant/loading_pill_v2.png");
}
void SCR_AscChatText(float x,float y,float size,const float *color,const char *text,float width) {
	float scale,ax,ay,aw,ah,start=x;glyphInfo_t *g;unsigned char c;
	re.SetColor(color);
	while(*text && x<start+width) {
		if(Q_IsColorString(text)) {text+=2;continue;}
		c=(unsigned char)*text++;g=&ascChatFont.glyphs[c];
		if(g->glyph && ascChatFont.glyphs['M'].height>0) {
			scale=size*1.45f/ascChatFont.glyphs['M'].height;
			if(x+g->xSkip*scale>start+width) break;
			ax=x;ay=y+size*1.45f-g->top*scale;aw=g->imageWidth*scale;ah=g->imageHeight*scale;
			SCR_AdjustFrom640(&ax,&ay,&aw,&ah);
			re.DrawStretchPic(ax,ay,aw,ah,g->s,g->t,g->s2,g->t2,g->glyph);
			x+=g->xSkip*scale;
		} else x+=size;
	}
	re.SetColor(NULL);
}
void SCR_ConsoleTextMode(qboolean enabled) {
    consoleTextMode=enabled;
    if(enabled) re.RegisterFont("interface/fonts/Oxanium-SemiBold.ttf",96,&consoleTextFont);
}

qboolean	scr_initialized;		// ready to draw

cvar_t		*cl_timegraph;
cvar_t		*cl_debuggraph;
cvar_t		*cl_graphheight;
cvar_t		*cl_graphscale;
cvar_t		*cl_graphshift;

/*
================
SCR_DrawNamedPic

Coordinates are 640*480 virtual values
=================
*/
void SCR_DrawNamedPic( float x, float y, float width, float height, const char *picname ) {
	qhandle_t	hShader;

	assert( width != 0 );

	hShader = re.RegisterShader( picname );
	SCR_AdjustFrom640( &x, &y, &width, &height );
	re.DrawStretchPic( x, y, width, height, 0, 0, 1, 1, hShader );
}


/*
================
SCR_AdjustFrom640

Adjusted for resolution and screen aspect ratio
================
*/
void SCR_AdjustFrom640( float *x, float *y, float *w, float *h ) {
	float	xscale;
	float	yscale;

#if 0
		// adjust for wide screens
		if ( cls.glconfig.vidWidth * 480 > cls.glconfig.vidHeight * 640 ) {
			*x += 0.5 * ( cls.glconfig.vidWidth - ( cls.glconfig.vidHeight * 640 / 480 ) );
		}
#endif

	// scale for screen sizes
	xscale = cls.glconfig.vidWidth / 640.0;
	yscale = cls.glconfig.vidHeight / 480.0;
	if ( x ) {
		*x *= xscale;
	}
	if ( y ) {
		*y *= yscale;
	}
	if ( w ) {
		*w *= xscale;
	}
	if ( h ) {
		*h *= yscale;
	}
}

/*
================
SCR_FillRect

Coordinates are 640*480 virtual values
=================
*/
void SCR_FillRect( float x, float y, float width, float height, const float *color ) {
	re.SetColor( color );

	SCR_AdjustFrom640( &x, &y, &width, &height );
	re.DrawStretchPic( x, y, width, height, 0, 0, 0, 0, cls.whiteShader );

	re.SetColor( NULL );
}


/*
================
SCR_DrawPic

Coordinates are 640*480 virtual values
=================
*/
void SCR_DrawPic( float x, float y, float width, float height, qhandle_t hShader ) {
	SCR_AdjustFrom640( &x, &y, &width, &height );
	re.DrawStretchPic( x, y, width, height, 0, 0, 1, 1, hShader );
}



/*
** SCR_DrawChar
** chars are drawn at 640*480 virtual screen size
*/
static void SCR_DrawChar( int x, int y, float size, int ch ) {
	int row, col;
	float frow, fcol;
	float	ax, ay, aw, ah;

	ch &= 255;

	if ( ch == ' ' ) {
		return;
	}

	if ( y < -size ) {
		return;
	}

	ax = x;
	ay = y;
	aw = size;
	ah = size;
	SCR_AdjustFrom640( &ax, &ay, &aw, &ah );

	row = ch>>4;
	col = ch&15;

	frow = row*0.0625;
	fcol = col*0.0625;
	size = 0.0625;

	re.DrawStretchPic( ax, ay, aw, ah,
					   fcol, frow, 
					   fcol + size, frow + size, 
					   cls.charSetShader );
}

/*
** SCR_DrawSmallChar
** small chars are drawn at native screen resolution
*/
void SCR_DrawSmallChar( int x, int y, int ch ) {
	int row, col;
	float frow, fcol;
	float size;

	ch &= 255;
	if(consoleTextMode && consoleTextFont.glyphs['M'].height>0) {
		glyphInfo_t *g=&consoleTextFont.glyphs[ch==10 ? '|' : (ch==11 ? '_' : ch)];
		float scale=12.0f/consoleTextFont.glyphs['M'].height;
		float sx=0.65f*cls.glconfig.vidWidth/640.0f,sy=0.65f*cls.glconfig.vidHeight/480.0f;
		if(g->imageWidth*scale>7.0f) scale=7.0f/g->imageWidth;
		if(g->glyph && g->imageWidth && g->imageHeight)
			re.DrawStretchPic(x*sx,(y+13-g->top*scale)*sy,g->imageWidth*scale*sx,g->imageHeight*scale*sy,g->s,g->t,g->s2,g->t2,g->glyph);
		return;
	}

	if ( ch == ' ' ) {
		return;
	}

	if ( y < -SMALLCHAR_HEIGHT ) {
		return;
	}

	row = ch>>4;
	col = ch&15;

	frow = row*0.0625;
	fcol = col*0.0625;
	size = 0.0625;

	re.DrawStretchPic( x, y, SMALLCHAR_WIDTH, SMALLCHAR_HEIGHT,
					   fcol, frow, 
					   fcol + size, frow + size, 
					   cls.charSetShader );
}


/*
==================
SCR_DrawBigString[Color]

Draws a multi-colored string with a drop shadow, optionally forcing
to a fixed color.

Coordinates are at 640 by 480 virtual resolution
==================
*/

void SCR_DrawCustomString(int spacing,int x, int y, const char *string) {
	vec4_t		color,shadow;
	const char	*s;
	int			xx;
	int size = 10;
	shadow[0] = shadow[1] = shadow[2] = 0;
	shadow[3] = 0.7;
	color[0] = color[1] = color[2] = color[3] = 1.0;
	re.SetColor(shadow);
	s = string;
	xx = x;
	while ( *s ) {
		if (Q_IsColorString( s ) ) {
			s += 2;
			continue;
		}
		SCR_DrawChar( xx+1, y+1, size, *s );
		xx += spacing;
		s++;
	}
	// draw the colored text
	s = string;
	xx = x;
	re.SetColor(color );
	while ( *s ) {
		if (Q_IsColorString( s ) ) {
			Com_Memcpy(shadow, g_color_table[ColorIndex(*(s+1))], sizeof( shadow ) );
			shadow[3] = 0.7;
			re.SetColor(shadow);
			s += 2;
			continue;
		}
		SCR_DrawChar( xx, y, size, *s );
		xx += spacing;
		s++;
	}
	re.SetColor(NULL);
}

void SCR_DrawStringExt( int x, int y, float size, const char *string, float *setColor, qboolean forceColor,
		qboolean noColorEscape ) {
	vec4_t		color;
	const char	*s;
	int			xx;

	// draw the drop shadow
	color[0] = color[1] = color[2] = 0;
	color[3] = 0.7;
	re.SetColor( color );
	s = string;
	xx = x;
	while ( *s ) {
		if ( !noColorEscape && Q_IsColorString( s ) ) {
			s += 2;
			continue;
		}
		SCR_DrawChar( xx+2, y+2, size, *s );
		xx += size;
		s++;
	}


	// draw the colored text
	s = string;
	xx = x;
	re.SetColor( setColor );
	while ( *s ) {
		if ( !noColorEscape && Q_IsColorString( s ) ) {
			if ( !forceColor ) {
				Com_Memcpy( color, g_color_table[ColorIndex(*(s+1))], sizeof( color ) );
				color[3] = setColor[3];
				re.SetColor( color );
			}
			s += 2;
			continue;
		}
		SCR_DrawChar( xx, y, size, *s );
		xx += size;
		s++;
	}
	re.SetColor( NULL );
}


void SCR_DrawBigString( int x, int y, const char *s, float alpha, qboolean noColorEscape ) {
	float	color[4];

	color[0] = color[1] = color[2] = 1.0;
	color[3] = alpha;
	SCR_DrawStringExt( x, y, BIGCHAR_WIDTH, s, color, qfalse, noColorEscape );
}

void SCR_DrawBigStringColor( int x, int y, const char *s, vec4_t color, qboolean noColorEscape ) {
	SCR_DrawStringExt( x, y, BIGCHAR_WIDTH, s, color, qtrue, noColorEscape );
}


/*
==================
SCR_DrawSmallString[Color]

Draws a multi-colored string with a drop shadow, optionally forcing
to a fixed color.
==================
*/
void SCR_DrawSmallStringExt( int x, int y, const char *string, float *setColor, qboolean forceColor,
		qboolean noColorEscape ) {
	vec4_t		color;
	const char	*s;
	int			xx;

	// draw the colored text
	s = string;
	xx = x;
	re.SetColor( setColor );
	while ( *s ) {
		if ( Q_IsColorString( s ) ) {
			if ( !forceColor ) {
				Com_Memcpy( color, g_color_table[ColorIndex(*(s+1))], sizeof( color ) );
				color[3] = setColor[3];
				re.SetColor( color );
			}
			if ( !noColorEscape ) {
				s += 2;
				continue;
			}
		}
		SCR_DrawSmallChar( xx, y, *s );
		xx += SMALLCHAR_WIDTH;
		s++;
	}
	re.SetColor( NULL );
}


/*
** SCR_Strlen -- skips color escape codes
*/
static int SCR_Strlen( const char *str ) {
	const char *s = str;
	int count = 0;

	while ( *s ) {
		if ( Q_IsColorString( s ) ) {
			s += 2;
		} else {
			count++;
			s++;
		}
	}

	return count;
}

/*
** SCR_GetBigStringWidth
*/ 
int	SCR_GetBigStringWidth( const char *str ) {
	return SCR_Strlen( str ) * 16;
}


//===============================================================================

/*
=================
SCR_DrawDemoRecording
=================
*/
void SCR_DrawDemoRecording( void ) {
	char	string[1024];
	int		pos;

	if ( !clc.demorecording ) {
		return;
	}
	if ( clc.spDemoRecording ) {
		return;
	}

	pos = FS_FTell( clc.demofile );
	sprintf( string, "RECORDING %s: %ik", clc.demoName, pos / 1024 );

	SCR_DrawStringExt( 320 - strlen( string ) * 4, 20, 8, string, g_color_table[7], qtrue, qfalse );
}


#ifdef USE_VOIP
/*
=================
SCR_DrawVoipMeter
=================
*/
void SCR_DrawVoipMeter( void ) {
	char	buffer[16];
	char	string[256];
	int limit, i;

	if (!cl_voipShowMeter->integer)
		return;  // player doesn't want to show meter at all.
	else if (!cl_voipSend->integer)
		return;  // not recording at the moment.
	else if (cls.state != CA_ACTIVE)
		return;  // not connected to a server.
	else if (!cl_connectedToVoipServer)
		return;  // server doesn't support VoIP.
	else if (clc.demoplaying)
		return;  // playing back a demo.
	else if (!cl_voip->integer)
		return;  // client has VoIP support disabled.

	limit = (int) (clc.voipPower * 10.0f);
	if (limit > 10)
		limit = 10;

	for (i = 0; i < limit; i++)
		buffer[i] = '*';
	while (i < 10)
		buffer[i++] = ' ';
	buffer[i] = '\0';

	sprintf( string, "VoIP: [%s]", buffer );
	SCR_DrawStringExt( 320 - strlen( string ) * 4, 10, 8, string, g_color_table[7], qtrue, qfalse );
}
#endif




/*
===============================================================================

DEBUG GRAPH

===============================================================================
*/

typedef struct
{
	float	value;
	int		color;
} graphsamp_t;

static	int			current;
static	graphsamp_t	values[1024];

/*
==============
SCR_DebugGraph
==============
*/
void SCR_DebugGraph (float value, int color)
{
	values[current&1023].value = value;
	values[current&1023].color = color;
	current++;
}

/*
==============
SCR_DrawDebugGraph
==============
*/
void SCR_DrawDebugGraph (void)
{
	int		a, x, y, w, i, h;
	float	v;
	int		color;

	//
	// draw the graph
	//
	w = cls.glconfig.vidWidth;
	x = 0;
	y = cls.glconfig.vidHeight;
	re.SetColor( g_color_table[0] );
	re.DrawStretchPic(x, y - cl_graphheight->integer, 
		w, cl_graphheight->integer, 0, 0, 0, 0, cls.whiteShader );
	re.SetColor( NULL );

	for (a=0 ; a<w ; a++)
	{
		i = (current-1-a+1024) & 1023;
		v = values[i].value;
		color = values[i].color;
		v = v * cl_graphscale->integer + cl_graphshift->integer;
		
		if (v < 0)
			v += cl_graphheight->integer * (1+(int)(-v / cl_graphheight->integer));
		h = (int)v % cl_graphheight->integer;
		re.DrawStretchPic( x+w-1-a, y - h, 1, h, 0, 0, 0, 0, cls.whiteShader );
	}
}

//=============================================================================

/*
==================
SCR_Init
==================
*/
void SCR_Init( void ) {
	cl_timegraph = Cvar_Get ("timegraph", "0", CVAR_CHEAT);
	cl_debuggraph = Cvar_Get ("debuggraph", "0", CVAR_CHEAT);
	cl_graphheight = Cvar_Get ("graphheight", "32", CVAR_CHEAT);
	cl_graphscale = Cvar_Get ("graphscale", "1", CVAR_CHEAT);
	cl_graphshift = Cvar_Get ("graphshift", "0", CVAR_CHEAT);

	scr_initialized = qtrue;
}


//=======================================================

/*
==================
SCR_DrawScreenField

This will be called twice if rendering in stereo mode
==================
*/
void SCR_DrawScreenField( stereoFrame_t stereoFrame ) {
	re.BeginFrame( stereoFrame );

	// wide aspect ratio screens need to have the sides cleared
	// unless they are displaying game renderings
	if ( cls.state != CA_ACTIVE && cls.state != CA_CINEMATIC ) {
		if ( cls.glconfig.vidWidth * 480 > cls.glconfig.vidHeight * 640 ) {
			re.SetColor( g_color_table[0] );
			re.DrawStretchPic( 0, 0, cls.glconfig.vidWidth, cls.glconfig.vidHeight, 0, 0, 0, 0, cls.whiteShader );
			re.SetColor( NULL );
		}
	}

	// if the menu is going to cover the entire screen, we
	// don't need to render anything under it
	if ( uivm && !VM_Call( uivm, UI_IS_FULLSCREEN )) {
		switch( cls.state ) {
		default:
			Com_Error( ERR_FATAL, "SCR_DrawScreenField: bad cls.state" );
			break;
		case CA_CINEMATIC:
			SCR_DrawCinematic();
			break;
		case CA_DISCONNECTED:
			// force menu up
			S_StopAllSounds();
			VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_MAIN );
			break;
		case CA_CONNECTING:
		case CA_CHALLENGING:
		case CA_CONNECTED:
			// connecting clients will only show the connection dialog
			// refresh to update the time
			VM_Call( uivm, UI_REFRESH, cls.realtime );
			VM_Call( uivm, UI_DRAW_CONNECT_SCREEN, qfalse );
			break;
		case CA_LOADING:
		case CA_PRIMED:
			// draw the game information screen and loading progress
			CL_CGameRendering(stereoFrame);

			// also draw the connection information, so it doesn't
			// flash away too briefly on local or lan games
			// refresh to update the time
			VM_Call( uivm, UI_REFRESH, cls.realtime );
			VM_Call( uivm, UI_DRAW_CONNECT_SCREEN, qtrue );
			break;
		case CA_ACTIVE:
			if (stereoFrame == STEREO_CENTER) CL_ServiceCombatPortraits();
			// always supply STEREO_CENTER as vieworg offset is now done by the engine.
			CL_CGameRendering(stereoFrame);
			SCR_DrawDemoRecording();
#ifdef USE_VOIP
			SCR_DrawVoipMeter();
#endif
			break;
		}
	}

	if (Key_GetCatcher() & KEYCATCH_MESSAGE) CL_AscChatDraw();

	// the menu draws next
	if ( Key_GetCatcher( ) & KEYCATCH_UI && uivm ) {
		VM_Call( uivm, UI_REFRESH, cls.realtime );
	}

	// console draws next
	Con_DrawConsole ();

	// debug graph can be drawn on top of anything
	if ( cl_debuggraph->integer || cl_timegraph->integer || cl_debugMove->integer ) {
		SCR_DrawDebugGraph ();
	}
}

/*
==================
SCR_UpdateScreen

This is called every frame, and can also be called explicitly to flush
text to the screen.
==================
*/
void SCR_UpdateScreen( void ) {
	static int recursive, entryFrames;
	int entryStart=0, entrySubmit=0;

	if ( !scr_initialized ) {
		return;				// not initialized yet
	}

	if ( ++recursive > 2 ) {
		Com_Error( ERR_FATAL, "SCR_UpdateScreen: recursively called" );
	}
	recursive = 1;
	if(cls.state!=CA_ACTIVE)entryFrames=0;
	else if(com_developer->integer && entryFrames<5)entryStart=Sys_Milliseconds();
	/* Asset loading can block CL_Frame for seconds. Its progress screens must
	 * also feed/mix audio; ordinary active frames retain their normal update. */
	if(cls.state>=CA_CONNECTING && cls.state<=CA_PRIMED) S_Update();

	// If there is no VM, there are also no rendering commands issued. Stop the renderer in
	// that case.
	if( uivm || com_dedicated->integer )
	{
		// XXX
		extern cvar_t* r_anaglyphMode;
		// if running in stereo, we need to draw the frame twice
		if ( cls.glconfig.stereoEnabled || r_anaglyphMode->integer) {
			SCR_DrawScreenField( STEREO_LEFT );
			SCR_DrawScreenField( STEREO_RIGHT );
		} else {
			SCR_DrawScreenField( STEREO_CENTER );
		}

		if(entryStart)entrySubmit=Sys_Milliseconds();
		if ( com_speeds->integer ) {
			re.EndFrame( &time_frontend, &time_backend );
		} else {
			re.EndFrame( NULL, NULL );
		}
	}
	
	if(entryStart)
		Com_DPrintf("Match entry: active frame %d rendered in %d ms (scene %d ms, submit %d ms)\n",
			++entryFrames,Sys_Milliseconds()-entryStart,entrySubmit-entryStart,Sys_Milliseconds()-entrySubmit);
	recursive = 0;
}

