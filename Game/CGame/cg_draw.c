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
// cg_draw.c -- draw all of the graphical elements during
// active (after loading) gameplay

#include "cg_local.h"
#include "../Game/bg_shuttle.h"
#include "cg_top_notice.inc"

#ifdef MISSIONPACK
#include "../UI/ui_shared.h"

// used for scoreboard
extern displayContextDef_t cgDC;
menuDef_t *menuScoreboard = NULL;
#else
int drawTeamOverlayModificationCount = -1;
#endif

int sortedTeamPlayers[TEAM_MAXOVERLAY];
int	numSortedTeamPlayers;

char systemChat[256];
char teamChat1[256];
char teamChat2[256];

playerState_t lockedTargetPS;
static entityState_t *CG_HullFor(const playerState_t *ps);
static void CG_DrawHull(const entityState_t *s);

#define ASC_KILLFEED_COUNT 3
typedef struct {
	char attacker[24];
	char victim[24];
	qboolean worldAttacker;
	int time;
} ascKillFeedEntry_t;
static ascKillFeedEntry_t ascKillFeed[ASC_KILLFEED_COUNT];
static qhandle_t ascKillFeedIcon;

void CG_PrecacheKillFeed(void) {
	ascKillFeedIcon=trap_R_RegisterShaderNoMip("interface/ascendant/killfeed_impact");
}
static qhandle_t ascTournamentBackdrop;

void CG_AscendantKillFeedAdd( int attacker, int victim ) {
	ascKillFeedEntry_t *entry;
	if ( victim < 0 || victim >= cgs.maxclients
		|| !cgs.clientinfo[victim].infoValid ) return;
	memmove( &ascKillFeed[1], &ascKillFeed[0],
		( ASC_KILLFEED_COUNT - 1 ) * sizeof( ascKillFeed[0] ) );
	entry = &ascKillFeed[0];
	Q_strncpyz( entry->victim, cgs.clientinfo[victim].name,
		sizeof( entry->victim ) );
	Q_CleanStr( entry->victim );
	if ( attacker >= 0 && attacker < cgs.maxclients
		&& attacker != victim && cgs.clientinfo[attacker].infoValid ) {
		Q_strncpyz( entry->attacker, cgs.clientinfo[attacker].name,
			sizeof( entry->attacker ) );
		Q_CleanStr( entry->attacker );
		entry->worldAttacker = qfalse;
	} else {
		Q_strncpyz( entry->attacker, "WORLD", sizeof( entry->attacker ) );
		entry->worldAttacker = qtrue;
	}
	entry->time = cg.time;
}

static void CG_DrawAscendantKillFeed( void ) {
	int i;
	int y;
	int top;
	int attackerChars;
	int victimChars;
	int panelWidth;
	int panelX;
	int iconX;
	float alpha;
	const char *roundInfo;
	const char *attackerLabel;
	vec4_t panel = { 0.05f, 0.08f, 0.13f, 0.72f };
	vec4_t ink = { 1.0f, 1.0f, 1.0f, 1.0f };
	roundInfo = CG_ConfigString( CS_ASCENDANT_ROUNDS );
	top = (int)CG_CompactOverlayTop();
	for ( i = 0; i < ASC_KILLFEED_COUNT; i++ ) {
		if ( ascKillFeed[i].time <= 0
			|| cg.time - ascKillFeed[i].time > 5500 ) continue;
		alpha = 1.0f;
		if ( cg.time - ascKillFeed[i].time > 4500 ) {
			alpha = ( 5500 - ( cg.time - ascKillFeed[i].time ) ) / 1000.0f;
		}
		/* Translate only the environment label, never a player's name WORLD. */
		attackerLabel = ascKillFeed[i].worldAttacker
			? CG_LocalizedText("WORLD") : ascKillFeed[i].attacker;
		attackerChars = CG_DrawStrlen( attackerLabel );
		victimChars = CG_DrawStrlen( ascKillFeed[i].victim );
		if ( attackerChars > 12 ) attackerChars = 12;
		if ( victimChars > 16 ) victimChars = 16;
		panelWidth = 4 + attackerChars * 4 + 5 + 10 + 5
			+ victimChars * 4 + 4;
		panelX = 635 - panelWidth;
		iconX = panelX + 4 + attackerChars * 4 + 5;
		y = top + i * 11;
		panel[3] = 0.62f * alpha;
		ink[3] = alpha;
		CG_FillRect( panelX, y, panelWidth, 10, panel );
		CG_DrawStringExt( -1, panelX + 4, y + 2, attackerLabel,
			ink, qfalse, qtrue, 4, 6, 12 );
		CG_DrawPic( qfalse, iconX, y + 1, 8, 8, ascKillFeedIcon );
		CG_DrawStringExt( -1, iconX + 15, y + 2, ascKillFeed[i].victim,
			ink, qfalse, qtrue, 4, 6, 16 );
	}
}

#ifdef MISSIONPACK

int CG_Text_Width(const char *text, float scale, int limit) {
  int count,len;
	float out;
	glyphInfo_t *glyph;
	float useScale;
// FIXME: see ui_main.c, same problem
//	const unsigned char *s = text;
	const char *s = text;
	fontInfo_t *font = &cgDC.Assets.textFont;
	if (scale <= cg_smallFont.value) {
		font = &cgDC.Assets.smallFont;
	} else if (scale > cg_bigFont.value) {
		font = &cgDC.Assets.bigFont;
	}
	useScale = scale * font->glyphScale;
  out = 0;
  if (text) {
    len = strlen(text);
		if (limit > 0 && len > limit) {
			len = limit;
		}
		count = 0;
		while (s && *s && count < len) {
			if ( Q_IsColorString(s) ) {
				s += 2;
				continue;
			} else {
				glyph = &font->glyphs[(int)*s]; // TTimo: FIXME: getting nasty warnings without the cast, hopefully this doesn't break the VM build
				out += glyph->xSkip;
				s++;
				count++;
			}
    }
  }
  return out * useScale;
}

int CG_Text_Height(const char *text, float scale, int limit) {
  int len, count;
	float max;
	glyphInfo_t *glyph;
	float useScale;
// TTimo: FIXME
//	const unsigned char *s = text;
	const char *s = text;
	fontInfo_t *font = &cgDC.Assets.textFont;
	if (scale <= cg_smallFont.value) {
		font = &cgDC.Assets.smallFont;
	} else if (scale > cg_bigFont.value) {
		font = &cgDC.Assets.bigFont;
	}
	useScale = scale * font->glyphScale;
  max = 0;
  if (text) {
    len = strlen(text);
		if (limit > 0 && len > limit) {
			len = limit;
		}
		count = 0;
		while (s && *s && count < len) {
			if ( Q_IsColorString(s) ) {
				s += 2;
				continue;
			} else {
				glyph = &font->glyphs[(int)*s]; // TTimo: FIXME: getting nasty warnings without the cast, hopefully this doesn't break the VM build
	      if (max < glyph->height) {
		      max = glyph->height;
			  }
				s++;
				count++;
			}
    }
  }
  return max * useScale;
}

void CG_Text_PaintChar(float x, float y, float width, float height, float scale, float s, float t, float s2, float t2, qhandle_t hShader) {
  float w, h;
  w = width * scale;
  h = height * scale;
  CG_AdjustFrom640( &x, &y, &w, &h,qtrue);
  trap_R_DrawStretchPic( x, y, w, h, s, t, s2, t2, hShader );
}

void CG_Text_Paint(float x, float y, float scale, vec4_t color, const char *text, float adjust, int limit, int style) {
  int len, count;
	vec4_t newColor;
	glyphInfo_t *glyph;
	float useScale;
	fontInfo_t *font = &cgDC.Assets.textFont;
	if (scale <= cg_smallFont.value) {
		font = &cgDC.Assets.smallFont;
	} else if (scale > cg_bigFont.value) {
		font = &cgDC.Assets.bigFont;
	}
	useScale = scale * font->glyphScale;
  if (text) {
// TTimo: FIXME
//		const unsigned char *s = text;
		const char *s = text;
		trap_R_SetColor( color );
		memcpy(&newColor[0], &color[0], sizeof(vec4_t));
    len = strlen(text);
		if (limit > 0 && len > limit) {
			len = limit;
		}
		count = 0;
		while (s && *s && count < len) {
			glyph = &font->glyphs[(int)*s]; // TTimo: FIXME: getting nasty warnings without the cast, hopefully this doesn't break the VM build
      //int yadj = Assets.textFont.glyphs[text[i]].bottom + Assets.textFont.glyphs[text[i]].top;
      //float yadj = scale * (Assets.textFont.glyphs[text[i]].imageHeight - Assets.textFont.glyphs[text[i]].height);
			if ( Q_IsColorString( s ) ) {
				memcpy( newColor, g_color_table[ColorIndex(*(s+1))], sizeof( newColor ) );
				newColor[3] = color[3];
				trap_R_SetColor( newColor );
				s += 2;
				continue;
			} else {
				float yadj = useScale * glyph->top;
				if (style == ITEM_TEXTSTYLE_SHADOWED || style == ITEM_TEXTSTYLE_SHADOWEDMORE) {
					int ofs = style == ITEM_TEXTSTYLE_SHADOWED ? 1 : 2;
					colorBlack[3] = newColor[3];
					trap_R_SetColor( colorBlack );
					CG_Text_PaintChar(x + ofs, y - yadj + ofs, 
														glyph->imageWidth,
														glyph->imageHeight,
														useScale, 
														glyph->s,
														glyph->t,
														glyph->s2,
														glyph->t2,
														glyph->glyph);
					colorBlack[3] = 1.0;
					trap_R_SetColor( newColor );
				}
				CG_Text_PaintChar(x, y - yadj, 
													glyph->imageWidth,
													glyph->imageHeight,
													useScale, 
													glyph->s,
													glyph->t,
													glyph->s2,
													glyph->t2,
													glyph->glyph);
				// CG_DrawPic(qfalse,x, y - yadj, scale * cgDC.Assets.textFont.glyphs[text[i]].imageWidth, scale * cgDC.Assets.textFont.glyphs[text[i]].imageHeight, cgDC.Assets.textFont.glyphs[text[i]].glyph);
				x += (glyph->xSkip * useScale) + adjust;
				s++;
				count++;
			}
    }
	  trap_R_SetColor( NULL );
  }
}


#endif

/*
==============
CG_DrawField

Draws large numbers for status bar and powerups
==============
*/
#ifndef MISSIONPACK
static void CG_DrawField (int x, int y, int width, int value) {
	char	num[16], *ptr;
	int		l;
	int		frame;

	if ( width < 1 ) {
		return;
	}

	// draw number string
	if ( width > 5 ) {
		width = 5;
	}

	switch ( width ) {
	case 1:
		value = value > 9 ? 9 : value;
		value = value < 0 ? 0 : value;
		break;
	case 2:
		value = value > 99 ? 99 : value;
		value = value < -9 ? -9 : value;
		break;
	case 3:
		value = value > 999 ? 999 : value;
		value = value < -99 ? -99 : value;
		break;
	case 4:
		value = value > 9999 ? 9999 : value;
		value = value < -999 ? -999 : value;
		break;
	}

	Com_sprintf (num, sizeof(num), "%i", value);
	l = strlen(num);
	if (l > width)
		l = width;
	x += 2 + CHAR_WIDTH*(width - l);

	ptr = num;
	while (*ptr && l)
	{
		if (*ptr == '-')
			frame = STAT_MINUS;
		else
			frame = *ptr -'0';

		CG_DrawPic(qfalse, x,y, CHAR_WIDTH, CHAR_HEIGHT, cgs.media.numberShaders[frame] );
		x += CHAR_WIDTH;
		ptr++;
		l--;
	}
}
#endif // !MISSIONPACK


/*
=================
CG_DrawHorGauge

=================
*/
void CG_DrawHorGauge( float x, float y, float w, float h, vec4_t color_bar, vec4_t color_empty, int value, int maxvalue, qboolean reversed) {
	float pct;
	float bar_w;

	pct = (float)value / (float)maxvalue;
	bar_w = w * pct;

	if (color_empty[3]) {
		trap_R_SetColor( color_empty );
		if (!reversed) {
			CG_DrawPic(qfalse, x + bar_w, y, w - bar_w, h, cgs.media.whiteShader );
		} else {
			CG_DrawPic(qfalse, x - bar_w, y, w + bar_w, h, cgs.media.whiteShader );
		}
	}
	trap_R_SetColor( color_bar );

	if (bar_w > w) {
		bar_w = w;
	}

	if (bar_w == 0) {
		trap_R_SetColor( NULL );
		return;
	}

	if (!reversed) {
		CG_DrawPic(qfalse, x, y, bar_w, h, cgs.media.whiteShader );
	} else {
		CG_DrawPic(qfalse, x + w - bar_w, y, bar_w, h, cgs.media.whiteShader );
	}

	trap_R_SetColor( NULL );
}
void CG_DrawDiffGauge(float x,float y,float width,float height,vec4_t color,vec4_t empty,int base,int value,int maxValue,int direction){
	float percent;
	int newWidth,newX,difference;
	difference = base - value;
	if(difference > 0 && direction <= 0){return;}
	if(difference < 0 && direction >= 0){return;}
	percent = ((float)value / (float)maxValue);
	newX = x + ((float)(width * percent));
	newWidth = ((float)difference / (float)maxValue) * width;
	CG_DrawHorGauge(newX,y,newWidth,height,color,empty,1,1,qfalse);
}
void CG_DrawRightGauge(float x,float y,float width,float height,vec4_t color,vec4_t empty,int value,int maxValue){
	float percent;
	int newWidth,newX,change;
	percent = ((float)value / (float)maxValue);
	change = width * percent;
	newX = x + change;
	newWidth = width - change;
	CG_DrawHorGauge(newX,y,newWidth,height,color,empty,1,1,qfalse);
}
void CG_DrawReverseGauge(float x,float y,float width,float height,vec4_t color,vec4_t empty,int value,int maxValue){
	float percent;
	int newWidth,newHeight,newX,newY;
	percent = (float)value / (float)maxValue;
	newWidth = width * percent;
	newX = (x + width) - newWidth;
	newHeight = height * percent;
	newY = (y + height) - newHeight;
	CG_DrawHorGauge(newX,newY,newWidth,newHeight,color,empty,1,1,qfalse);
}

/*
==================
CG_DrawVertGauge

==================
*/
void CG_DrawVertGauge( float x, float y, float w, float h, vec4_t color_bar, vec4_t color_empty, int value, int maxvalue, qboolean reversed) {
	float pct;
	float bar_h;

	pct = (float)value / (float)maxvalue;
	bar_h = h * pct;

	if (color_empty[3]) {
		trap_R_SetColor( color_empty );
		if (reversed) {
			CG_DrawPic(qfalse, x, y + bar_h, w, h - bar_h, cgs.media.whiteShader );
		} else {
			CG_DrawPic(qfalse, x, y, w, h - bar_h, cgs.media.whiteShader );
		}
	}
	trap_R_SetColor( color_bar );

	if (bar_h > h) {
		bar_h = h;
	}

	if (bar_h == 0) {
		trap_R_SetColor( NULL );
		return;
	}

	if (reversed) {
		CG_DrawPic(qfalse, x, y, w, bar_h, cgs.media.whiteShader );
	} else {
		CG_DrawPic(qfalse, x, y + h - bar_h, w, bar_h, cgs.media.whiteShader );
	}

	trap_R_SetColor( NULL );
}



/*
================
CG_Draw3DModel

================
*/
void CG_Draw3DModel( float x, float y, float w, float h, qhandle_t model, qhandle_t skin, vec3_t origin, vec3_t angles ) {
	refdef_t		refdef;
	refEntity_t		ent;

	if ( !cg_draw3dIcons.integer || !cg_drawIcons.integer ) {
		return;
	}

	CG_AdjustFrom640( &x, &y, &w, &h,qtrue);

	memset( &refdef, 0, sizeof( refdef ) );

	memset( &ent, 0, sizeof( ent ) );
	AnglesToAxis( angles, ent.axis );
	VectorCopy( origin, ent.origin );
	ent.hModel = model;
	ent.customSkin = skin;
	ent.renderfx = RF_NOSHADOW;		// no stencil shadows

	refdef.rdflags = RDF_NOWORLDMODEL;

	AxisClear( refdef.viewaxis );

	refdef.fov_x = 30;
	refdef.fov_y = 30;

	refdef.x = x;
	refdef.y = y;
	refdef.width = w;
	refdef.height = h;

	refdef.time = cg.time;

	trap_R_ClearScene();
	trap_R_AddRefEntityToScene( &ent );
	trap_R_RenderScene( &refdef );
}

/*
================
CG_DrawHead

Used for both the status bar and the scoreboard
================
*/
void CG_DrawHead( float x, float y, float w, float h, int clientNum, vec3_t headAngles ) {
	clipHandle_t	cm;
	clientInfo_t	*ci;
	float			len;
	vec3_t			origin;
	vec3_t			mins, maxs;
	ci = &cgs.clientinfo[ clientNum ];
	CG_DrawPic(qfalse, x, y, w, h, CG_TierPortrait(ci,ci->tierCurrent));
/*
	if ( cg_draw3dIcons.integer ) {
		cm = ci->headModel[ci->tierCurrent];
		if ( !cm ) {
			return;
		}
		// offset the origin y and z to center the head
		trap_R_ModelBounds( cm, mins, maxs );

		origin[2] = -0.5 * ( mins[2] + maxs[2] );
		origin[1] = 0.5 * ( mins[1] + maxs[1] );

		// calculate distance so the head nearly fills the box
		// assume heads are taller than wide
		len = 0.7 * ( maxs[2] - mins[2] );		
		origin[0] = len / 0.268;	// len / tan( fov/2 )

		// allow per-model tweaking
		VectorAdd( origin, ci->headOffset, origin );

		CG_Draw3DModel( x, y, w, h, ci->headModel[ci->tierCurrent], ci->headSkin[ci->tierCurrent], origin, headAngles );
	} else if ( cg_drawIcons.integer ) {
		CG_DrawPic(qfalse, x, y, w, h, ci->modelIcon );
	}
*/
}

/*
================
CG_DrawFlagModel

Used for both the status bar and the scoreboard
================
*/
void CG_DrawFlagModel( float x, float y, float w, float h, int team, qboolean force2D ) {}

/*
================
CG_DrawStatusBarHead

================
*/
#ifndef MISSIONPACK

static void CG_DrawStatusBarHead( float x ) {
	vec3_t		angles;
	float		size, stretch;
	float		frac;

	VectorClear( angles );

	if ( cg.damageTime && cg.time - cg.damageTime < DAMAGE_TIME ) {
		frac = (float)(cg.time - cg.damageTime ) / DAMAGE_TIME;
		size = ICON_SIZE * 1.25 * ( 1.5 - frac * 0.5 );

		stretch = size - ICON_SIZE * 1.25;
		// kick in the direction of damage
		x -= stretch * 0.5 + cg.damageX * stretch * 0.5;

		cg.headStartYaw = 180 + cg.damageX * 45;

		cg.headEndYaw = 180 + 20 * cos( crandom()*M_PI );
		cg.headEndPitch = 5 * cos( crandom()*M_PI );

		cg.headStartTime = cg.time;
		cg.headEndTime = cg.time + 100 + random() * 2000;
	} else {
		if ( cg.time >= cg.headEndTime ) {
			// select a new head angle
			cg.headStartYaw = cg.headEndYaw;
			cg.headStartPitch = cg.headEndPitch;
			cg.headStartTime = cg.headEndTime;
			cg.headEndTime = cg.time + 100 + random() * 2000;

			cg.headEndYaw = 180 + 20 * cos( crandom()*M_PI );
			cg.headEndPitch = 5 * cos( crandom()*M_PI );
		}

		size = ICON_SIZE * 1.25;
	}

	// if the server was frozen for a while we may have a bad head start time
	if ( cg.headStartTime > cg.time ) {
		cg.headStartTime = cg.time;
	}

	frac = ( cg.time - cg.headStartTime ) / (float)( cg.headEndTime - cg.headStartTime );
	frac = frac * frac * ( 3 - 2 * frac );
	angles[YAW] = cg.headStartYaw + ( cg.headEndYaw - cg.headStartYaw ) * frac;
	angles[PITCH] = cg.headStartPitch + ( cg.headEndPitch - cg.headStartPitch ) * frac;

	CG_DrawHead( x, 480 - size, size, size, 
				cg.snap->ps.clientNum, angles );
}
#endif // MISSIONPACK

/*
================
CG_DrawStatusBarFlag

================
*/
#ifndef MISSIONPACK
static void CG_DrawStatusBarFlag( float x, int team ) {
	CG_DrawFlagModel( x, 480 - ICON_SIZE, ICON_SIZE, ICON_SIZE, team, qfalse );
}
#endif // MISSIONPACK

/*
================
CG_DrawTeamBackground

================
*/
void CG_DrawTeamBackground( int x, int y, int w, int h, float alpha, int team )
{
	vec4_t		hcolor;

	hcolor[3] = alpha;
	if ( team == TEAM_RED ) {
		hcolor[0] = 1;
		hcolor[1] = 0;
		hcolor[2] = 0;
	} else if ( team == TEAM_BLUE ) {
		hcolor[0] = 0;
		hcolor[1] = 0;
		hcolor[2] = 1;
	} else {
		return;
	}
	trap_R_SetColor( hcolor );
	trap_R_SetColor( NULL );
}


/*================
CG_DRAWCHAT
================*/
void strrep(char *str, char old, char new)  {
    char *pos;
    while (1)  {
        pos = strchr(str, old);
        if (pos == NULL)  {
            break;
        }
        *pos = new;
    }
}
extern vmCvar_t cg_ascMobile;
void CG_DrawSmallStringCustom(int x,int y,int w,int h,const char *s,float alpha,int spacing);

/* Count visible cells, never breaking a Quake color escape. Prefer a word
 * boundary unless the first word is wider than the notification. */
static int CG_MobileChatCut(const char *text,int columns,qboolean wrap) {
	int i=0,visible=0,space=0;
	while(text[i] && visible<columns){
		if(Q_IsColorString(text+i)){i+=2;continue;}
		if(text[i]==' ' && visible>=columns/2) space=i;
		++visible;
		++i;
	}
	if(wrap && space && text[i] && text[i]!=' ') return space;
	return i;
}

static void CG_DrawMobileChat(int index,int top,vec3_t angles) {
	const char *text=cgs.messages[index];
	const int columns=49;
	int cut,i,y=top+34*index;
	char line[sizeof(cgs.messages[0])+6];
	/* The chatBox art contains transparent margins above and below. */
	CG_DrawPic(qfalse,1,y-15,410,62,cgs.media.chatBackgroundShader);
	CG_DrawHead(7,y+3,28,28,cgs.messageClient[index],angles);
	if(CG_DrawStrlen(text)<=columns){
		CG_DrawSmallStringCustom(39,y+10,12,14,text,1.0f,6);
		return;
	}
	cut=CG_MobileChatCut(text,columns,qtrue);
	Q_strncpyz(line,text,cut+1);
	CG_DrawSmallStringCustom(39,y+3,12,14,line,1.0f,6);
	/* The atlas resets to white per draw. Carry over the last active color. */
	line[0]=0;
	for(i=0;i<cut;++i){
		if(Q_IsColorString(text+i)){
			line[0]=Q_COLOR_ESCAPE;
			line[1]=text[++i];
			line[2]=0;
		}
	}
	text+=cut;
	while(*text==' ') ++text;
	Q_strcat(line,sizeof(line),text);
	if(CG_DrawStrlen(line)>columns){
		line[CG_MobileChatCut(line,columns-3,qfalse)]=0;
		Q_strcat(line,sizeof(line),"...");
	}
	CG_DrawSmallStringCustom(39,y+17,12,14,line,1.0f,6);
}

static void CG_CheckChat(float tierSelectionTop){
	int index;
	vec3_t angles;
	int yStart = cg.predictedPlayerState.lockedTarget ? 330 : 0;
	int yOffset = cg.predictedPlayerState.lockedTarget ? -40 : 40;
	if (yOffset < 0 && tierSelectionTop > 0) {
		/* Keep the lowest notification clear of the transformation rail. */
		int limit = (int)(tierSelectionTop / cgs.screenYScale) - 64;
		if (limit < yStart) yStart = limit;
	}
	/* History already renders these messages; do not ghost the notification
	 * portraits/text through its transparent title and tabs. */
	if(trap_Key_GetCatcher() & KEYCATCH_MESSAGE) return;
	if(cg.time < cgs.chatTimer){
		if(cg_ascMobile.integer){
			/* Stay below touch utilities and the target frame, above the
			 * movement stick, transformation rail and combat controls. */
			int enemyBottom=(int)(84.0f*CG_CompactHUDScale()/cgs.screenYScale)+1;
			yStart=cg.predictedPlayerState.lockedTarget && enemyBottom>76 ? enemyBottom : 76;
			for(index=0;index<3;++index){
				if(cgs.messageClient[index]>=0) CG_DrawMobileChat(index,yStart,angles);
			}
			return;
		}
		for(index=0;index<3;++index){
			if(cgs.messageClient[index] >= 0){
				CG_DrawPic(qfalse,-15,-15+yStart+(yOffset*index),369,75,cgs.media.chatBackgroundShader);
				CG_DrawHead(7,7+yStart+(yOffset*index),32,32,cgs.messageClient[index],angles);
				CG_DrawSmallStringCustom(45,16+yStart+(yOffset*index),8,8,cgs.messages[index],1.0,4);
			}
		}
	}
	else{
		for(index=0;index<3;++index){
			cgs.messageClient[index] = -1;
			strcpy(cgs.messages[index],"");
		}
	}
}
void CG_DrawChat(const char *text,int sender){
	int clientNum,index,safeIndex;
	char cleaned[256];
	char parsed[256];
	char name[MAX_NAME_LENGTH];
	char *safe;
	char find = ':';
	char find2[] = "^7";
	char replace = ' ';
	/* Preserve punctuation in displayed text; only parse a separate copy. */
	Q_strncpyz(cleaned, text, sizeof(cleaned));
	Q_strncpyz(parsed, text, sizeof(parsed));
	safe = parsed;
	strrep(safe, find, replace);
	strrep(safe, *find2, replace);
	cgs.chatTimer = cg.time + cg_chatTime.integer;
	Q_strncpyz(name,COM_Parse(&safe),sizeof(name));
	for(safeIndex=0; safeIndex<3; ++safeIndex){if(!strcmp(cgs.messages[safeIndex],"")){break;}}
	/* A private/group/unknown sender may have no portrait. Occupancy is
	 * determined by the text, never by a successful name lookup. */
	if(safeIndex>=3){
		safeIndex = 2;
		cgs.messageClient[0] = cgs.messageClient[1];
		cgs.messageClient[1] = cgs.messageClient[2];
		strcpy(cgs.messages[0],cgs.messages[1]);
		strcpy(cgs.messages[1],cgs.messages[2]);
	}
	cgs.messageClient[safeIndex]=-1;
	if(sender>=0 && sender<MAX_CLIENTS && cgs.clientinfo[sender].infoValid)
		cgs.messageClient[safeIndex]=sender;
	else for(clientNum=0;clientNum<MAX_CLIENTS;++clientNum){
		if(cgs.clientinfo[clientNum].infoValid && !strcmp(name,cgs.clientinfo[clientNum].name)){
			cgs.messageClient[safeIndex] = clientNum;
			break;
		}
	}
	Q_strncpyz(cgs.messages[safeIndex],cleaned,sizeof(cgs.messages[safeIndex]));
}
/*================
CG_HUD
================*/
#include "cg_power_charge.inc"

#include "cg_hud_compact.inc"
#include "../../Engine/client/keycodes.h"
#include "cg_score_picker.inc"
#include "cg_tier_select.inc"
void CG_DrawHUD(playerState_t *ps,int clientNum,int x,int y,qboolean flipped) {
 CG_DrawCompactHUD(ps,clientNum,flipped);
}
static void CG_DrawAdditionalCombatBars( playerState_t *ps ) {
	static int visibleUntil[MAX_CLIENTS];
	static int lastTime;
	int i, rows, id;
	entityState_t *s;
	vec3_t delta, forward;
	trace_t trace;
	float ratio, y;
	ascHudLayout_t layout = CG_CompactLayout(0);
	float scale = layout.scale;
	if ( cg.time < lastTime ) memset(visibleUntil,0,sizeof(visibleUntil));
	lastTime = cg.time;
	if ( ps->pm_type == PM_SPECTATOR || (ps->bitFlags & (isDead | isUnconcious)) ) return;
	for ( i = 0; i < cg.snap->numEntities; i++ ) {
		s = &cg.snap->entities[i];
		id = s->number;
		if ( s->eType != ET_PLAYER || id < 0 || id >= MAX_CLIENTS || id == ps->clientNum
			|| !cgs.clientinfo[id].infoValid || (s->playerBitFlags & (isDead | isCrashed | usingZanzoken)) ) continue;
		if ( cgs.clientinfo[id].team != TEAM_FREE
			&& cgs.clientinfo[id].team == ps->persistant[PERS_TEAM] ) continue;
		VectorSubtract(ps->origin,s->pos.trBase,delta);
		if ( VectorNormalize(delta) > 120 ) continue;
		if ( !(s->playerBitFlags & usingMelee)
			|| (s->torsoAnim & ~ANIM_TOGGLEBIT) != ANIM_SPEED_MELEE_ATTACK ) continue;
		AngleVectors(s->apos.trBase,forward,NULL,NULL);
		if ( DotProduct(forward,delta) < 0.45f ) continue;
		CG_Trace(&trace,ps->origin,NULL,NULL,s->pos.trBase,ps->clientNum,MASK_SHOT);
		if ( trace.fraction >= 1 || trace.entityNum == id ) visibleUntil[id] = cg.time+1200;
	}
	rows = 0;
	for ( i = 0; i < cg.snap->numEntities && rows < 3; i++ ) {
		s = &cg.snap->entities[i]; id = s->number;
		if ( s->eType != ET_PLAYER || id < 0 || id >= MAX_CLIENTS
			|| id == ps->lockedTarget-1 || visibleUntil[id] <= cg.time
			|| !cgs.clientinfo[id].infoValid || s->attackPowerTotal <= 0
			|| (s->playerBitFlags & (isDead | isUnconcious | isCrashed | usingZanzoken)) ) continue;
		ratio = Com_Clamp(0,1,(float)s->attackPowerCurrent/s->attackPowerTotal);
		y = layout.enemy.y + layout.enemy.h + (12+rows*36)*scale;
		{
			clientInfo_t *ci = &cgs.clientinfo[id];
			float x = layout.enemy.x;
			ascHudRect_t card;
			card.x=x; card.y=y; card.w=192*scale; card.h=32*scale;
			CH_Pic(card.x,card.y,card.w,card.h,ascHudPlayerStatus);
			CH_Pic(x+3*scale,y+3*scale,26*scale,26*scale,CG_TierPortrait(ci,ci->tierCurrent));
			CH_Text(x+37*scale,y+5*scale,11*scale,145*scale,0,ci->name,ascHudInk);
			CH_Fill(x+37*scale,y+21*scale,140*scale,5*scale,ascHudEmpty);
			CH_Fill(x+37*scale,y+21*scale,140*scale*ratio,5*scale,ascHudCyan);
		}
		rows++;
	}
}

static void CG_DrawSoarPursuit(playerState_t *ps){
 int remaining=ps->stats[stSoarPursuitTime],role=ps->stats[stSoarPursuitTarget],opponent;
 qboolean approach=role>=ASC_SOAR_APPROACH_CAMERA_BASE+1&&role<=ASC_SOAR_APPROACH_CAMERA_BASE+MAX_CLIENTS;
 float ratio;vec3_t headAngles={0,180,0};vec4_t cyan={.05f,.75f,1,1},gold={1,.7f,.2f,1},ink={.9f,.95f,1,1},rail={.01f,.035f,.07f,1};static qhandle_t frame;
 if(remaining<=0||!role||(role>MAX_CLIENTS&&!approach)||role< -MAX_CLIENTS||(ps->bitFlags&(isDead|isUnconcious)))return;
 opponent=approach?role-ASC_SOAR_APPROACH_CAMERA_BASE-1:(role>0?role-1:-role-1);
 ratio=approach?1:Com_Clamp(0,1,(float)remaining/ASC_SOAR_PURSUIT_WINDOW_MS);
 if(!frame)frame=trap_R_RegisterShaderNoMip("interface/ascendant/pursuit_card_v1.png");
 trap_R_SetColor(NULL);CG_DrawPic(qfalse,184,389,272,84,frame);
 if(opponent>=0&&opponent<MAX_CLIENTS&&cgs.clientinfo[opponent].infoValid){
  CG_DrawHead(197,406,45,44,opponent,headAngles);
  CG_DrawStringExt(-1,259,427,cgs.clientinfo[opponent].name,ink,qtrue,qtrue,5,9,24);
 }
 CG_DrawStringExt(-1,259,407,CG_LocalizedText(role<0?"YOU ARE BEING CHASED":"PURSUING"),role<0?gold:cyan,qtrue,qtrue,5,9,28);
 CG_DrawStringExt(-1,408,426,va("%d s",(remaining+999)/1000),ink,qtrue,qtrue,5,9,0);
 CG_FillRect(261,451,180,3,rail);CG_FillRect(261,451,180*ratio,3,role<0?gold:cyan);
}

/* During pursuit, replace the regular combat HUD with a compact rival cue. */
static void CG_DrawPursuitOnlyHUD(playerState_t *ps){CG_DrawSoarPursuit(ps);}

/* A fresh Z press is useful only in the brief server-authoritative window.
 * Keep this cue below the action without restoring the pursuit HUD. */
static void CG_DrawZCounterWindow(playerState_t *ps) {
	int remaining;
	char key[32];
	const char *label;
	float ratio,pulse;
	vec4_t panel={0.005f,0.018f,0.045f,0.82f};
	vec4_t ready={1.0f,0.78f,0.02f,1.0f};
	vec4_t cyan={0.02f,0.72f,1.0f,0.9f};
	if ( ps->clientNum == cg.predictedPlayerState.clientNum
		&& BG_ZCounterRole( &cg.predictedPlayerState ) )
		ps = &cg.predictedPlayerState;
	if ( BG_ZCounterRole( ps ) != -1
		|| ( ps->bitFlags & (isDead|isUnconcious|isCrashed) ) ) return;
	remaining = ps->stats[stSoarPursuitTime] - ASC_ZCOUNTER_RECOVERY_MS;
	if ( remaining <= 0 ) return;
	ratio=Com_Clamp(0,1,(float)remaining/ASC_ZCOUNTER_WINDUP_MS);
	pulse=0.7f+0.3f*sin(cg.time*.025f);
	ready[3]=pulse;
	label=CG_LocalizedText(remaining<=ASC_ZCOUNTER_PARRY_MS?"COUNTER NOW":"HEAVY STRIKE INCOMING");
	trap_Cvar_VariableStringBuffer("in_hintZanzoken",key,sizeof(key));
	CG_FillRect(218,354,204,39,panel);
	CG_DrawRect(218,354,204,39,.6f,cyan);
	/* Cyan corner brackets, gold active timing rail, restrained pulse.
	 * All language and actual binding labels remain live renderer text. */
	CG_FillRect(216,352,22,2,cyan);CG_FillRect(402,352,22,2,cyan);
	CG_FillRect(216,352,2,12,cyan);CG_FillRect(422,352,2,12,cyan);
	CG_DrawHudText(320,359,8,190,1,label,remaining<=ASC_ZCOUNTER_PARRY_MS?ready:cyan);
	CG_DrawHudText(320,372,11,160,1,CG_LocalizedText(key[0]?key:"--"),colorWhite);
	CG_FillRect(224,388,192*ratio,2,remaining<=ASC_ZCOUNTER_PARRY_MS?ready:cyan);
}

static void CG_DrawSoarRecovery(playerState_t *ps) {
	int remaining;
	float ratio;
	const char *label;
	vec4_t empty={0.01f,0.03f,0.07f,0.85f};
	vec4_t recovery={0.25f,0.85f,0.65f,1};
	vec4_t textColor={1,1,1,1};
	remaining=ps->stats[stSoarRecovery];
	if (remaining<=0 || (ps->bitFlags & (isDead|isUnconcious))) return;
	ratio=Com_Clamp(0,1,1.0f-(float)remaining/ASC_SOAR_RECOVERY_MS);
	label=CG_LocalizedText(ps->stats[stSoarRecoveryBoost]>0?"RECOVERY x2":"RECOVERING");
	CG_DrawStringExt(-1,320-CG_DrawStrlen(label)*5/2,112,label,textColor,qtrue,qtrue,5,8,0);
	CG_FillRect(220,124,200,8,empty);
	CG_FillRect(221,125,198*ratio,6,recovery);
}

static void CG_DrawStatusBar( void ) {
	centity_t		*cent;
	playerState_t	*ps;
	float			tierLast,tierNext,tier;
	int				base;
	clientInfo_t	*ci;
	cg_userWeapon_t	*weaponGraphics;
	tierConfig_cg	*activeTier;

	ci = &cgs.clientinfo[cg.snap->ps.clientNum];
	ps = &cg.snap->ps;
	if((ci->lockStartTimer > cg.time) /*(&& cg.time > ci->lockStartTimer - 500)*/){
		CG_DrawPic(qfalse,0,0,640,480,cgs.media.speedLineSpinShader);
	}
	if((ps->bitFlags & usingBoost) ||
	   (cg.ascendantActiveCamera==12 && (ps->bitFlags & usingSoar))){
		CG_DrawPic(qfalse,0,0,640,480,cgs.media.speedLineShader);
	}
	if(cg_drawStatus.integer == 0){return;}
	cent = &cg_entities[cg.snap->ps.clientNum];
	tier = (float)ps->powerLevel[plTierCurrent];
	CG_CheckChat(cg.predictedPlayerState.powerLevel[plTierCharge] > 0
		? CG_TierSelectionFrame(CG_CompactLayout(0)).y : 0);
	if ( BG_ZCounterRole( ps ) ) {

		if (!BG_ZCounterNormalStrike(ps)) return;
	}
	if (ps->stats[stSoarPursuitTime]>0 && !BG_ZCounterNormalStrike(ps)
		&& !(ps->stats[stSoarPursuitTarget]>ASC_TRANSFORM_CAMERA_BASE
			&& ps->stats[stSoarPursuitTarget]<=ASC_TRANSFORM_CAMERA_BASE+MAX_CLIENTS)) {
		if (ps->stats[stSoarPursuitTarget]==ASC_SOAR_CAPTURE_CAMERA_SENTINEL) return;
		CG_DrawPursuitOnlyHUD(ps);
		return;
	}
	CG_DrawAdditionalCombatBars(ps);
	CG_DrawSoarPursuit(ps);
	/* No redundant central recovery overlay; keep the mobility HUD visible. */
	if(ps->lockedTarget > 0 && cgs.clientinfo[ps->lockedTarget-1].infoValid){
		lockedTargetPS.clientNum = ps->lockedTarget-1;
		lockedTargetPS.powerLevel[plCurrent] = ps->lockedPlayerData[lkPowerCurrent];
		lockedTargetPS.powerLevel[plHealth] = ps->lockedPlayerData[lkPowerHealth];
		lockedTargetPS.powerLevel[plMaximum] = ps->lockedPlayerData[lkPowerMaximum];
		lockedTargetPS.powerLevel[plFatigue] = lockedTargetPS.powerLevel[plMaximum];
		lockedTargetPS.powerLevel[plTierCurrent] = cgs.clientinfo[lockedTargetPS.clientNum].tierCurrent;
		CG_DrawHUD(ps,ps->clientNum,0,0,qfalse);
		{
            entityState_t *hull=CG_HullFor(ps);
            if(hull)CG_DrawHull(hull);
            else CG_DrawHUD(&lockedTargetPS,lockedTargetPS.clientNum,320,0,qtrue);
        }
	}
	else CG_DrawHUD(ps,ps->clientNum,0,408,qfalse);
}

/*
===========================================================================================

  UPPER RIGHT CORNER

===========================================================================================
*/

/*
==================
CG_DrawSnapshot
==================
*/
static float CG_DrawSnapshot( float y ) {
	char		*s;
	int			w;

	s = va( "time:%i snap:%i cmd:%i", cg.snap->serverTime, 
		cg.latestSnapshotNum, cgs.serverCommandSequence );
	w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH;

	CG_DrawBigString( 635 - w, y + 2, s, 1.0F);

	return y + BIGCHAR_HEIGHT + 4;
}

/*
==================
CG_DrawFPS
==================
*/
#define	FPS_FRAMES	16
static float CG_DrawFPS( float y ) {
	char		*s;
	int			w;
	static int	previousTimes[FPS_FRAMES];
	static int	index;
	int			i, total;
	int			fps;
	static	int	previous, lastupdate;
	int			t, frameTime;
	const int	xOffset = 0;

	// don't use serverTime, because that will be drifting to
	// correct for internet lag changes, timescales, timedemos, etc
	t = trap_Milliseconds();
	frameTime = t - previous;
	previous = t;
	if (t - lastupdate > 50)	//don't sample faster than this
	{
		lastupdate = t;
		previousTimes[index % FPS_FRAMES] = frameTime;
		index++;
	}
	// average multiple frames together to smooth changes out a bit
	total = 0;
	for ( i = 0 ; i < FPS_FRAMES ; i++ ) {
		total += previousTimes[i];
	}
	if ( !total ) {
		total = 1;
	}
	fps = 1000 * FPS_FRAMES / total;

	s = va( "%ifps", fps );
	w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH;

	CG_DrawBigString( 635 - w + xOffset, y + 2, s, 1.0F);

	return y + BIGCHAR_HEIGHT + 4;
}

/*
=================
CG_DrawTimer
=================
*/
static float CG_DrawTimer( float y ) {
	char		*s;
	int			w;
	int			mins, seconds, tens;
	int			msec;

	msec = cg.time - cgs.levelStartTime;

	seconds = msec / 1000;
	mins = seconds / 60;
	seconds -= mins * 60;
	tens = seconds / 10;
	seconds -= tens * 10;

	s = va( "%i:%i%i", mins, tens, seconds );
	w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH;

	CG_DrawBigString( 635 - w, y + 2, s, 1.0F);

	return y + BIGCHAR_HEIGHT + 4;
}


/*
=================
CG_DrawTeamOverlay
=================
*/

static float CG_DrawTeamOverlay( float y, qboolean right, qboolean upper ) {
	int x, w, h, xx;
	int i, j, len;
	const char *p;
	vec4_t		hcolor;
	int pwidth, lwidth;
	int plyrs;
	char st[16];
	clientInfo_t *ci;
	int ret_y, count;

	if ( !cg_drawTeamOverlay.integer){
		return y;
	}

	if ( cg.snap->ps.persistant[PERS_TEAM] != TEAM_RED && cg.snap->ps.persistant[PERS_TEAM] != TEAM_BLUE ) {
		return y; // Not on any team
	}

	plyrs = 0;

	// max player name width
	pwidth = 0;
	count = (numSortedTeamPlayers > 8) ? 8 : numSortedTeamPlayers;
	for (i = 0; i < count; i++) {
		ci = cgs.clientinfo + sortedTeamPlayers[i];
		if ( ci->infoValid && ci->team == cg.snap->ps.persistant[PERS_TEAM]) {
			plyrs++;
			len = CG_DrawStrlen(ci->name);
			if (len > pwidth)
				pwidth = len;
		}
	}

	if (!plyrs)
		return y;

	if (pwidth > TEAM_OVERLAY_MAXNAME_WIDTH)
		pwidth = TEAM_OVERLAY_MAXNAME_WIDTH;

	// max location name width
	lwidth = 0;
	for (i = 1; i < MAX_LOCATIONS; i++) {
		p = CG_ConfigString(CS_LOCATIONS + i);
		if (p && *p) {
			len = CG_DrawStrlen(p);
			if (len > lwidth)
				lwidth = len;
		}
	}

	if (lwidth > TEAM_OVERLAY_MAXLOCATION_WIDTH)
		lwidth = TEAM_OVERLAY_MAXLOCATION_WIDTH;

	w = (pwidth + lwidth + 4 + 7) * TINYCHAR_WIDTH;

	if ( right )
		x = 640 - w;
	else
		x = 0;

	h = plyrs * TINYCHAR_HEIGHT;

	if ( upper ) {
		ret_y = y + h;
	} else {
		y -= h;
		ret_y = y;
	}

	if ( cg.snap->ps.persistant[PERS_TEAM] == TEAM_RED ) {
		hcolor[0] = 1.0f;
		hcolor[1] = 0.0f;
		hcolor[2] = 0.0f;
		hcolor[3] = 0.33f;
	} else { // if ( cg.snap->ps.persistant[PERS_TEAM] == TEAM_BLUE )
		hcolor[0] = 0.0f;
		hcolor[1] = 0.0f;
		hcolor[2] = 1.0f;
		hcolor[3] = 0.33f;
	}
	trap_R_SetColor( hcolor );
	trap_R_SetColor( NULL );

	for (i = 0; i < count; i++) {
		ci = cgs.clientinfo + sortedTeamPlayers[i];
		if ( ci->infoValid && ci->team == cg.snap->ps.persistant[PERS_TEAM]) {

			hcolor[0] = hcolor[1] = hcolor[2] = hcolor[3] = 1.0;

			xx = x + TINYCHAR_WIDTH;

			CG_DrawStringExt(-1, xx, y,
				ci->name, hcolor, qfalse, qfalse,
				TINYCHAR_WIDTH, TINYCHAR_HEIGHT, TEAM_OVERLAY_MAXNAME_WIDTH);

			if (lwidth) {
				p = CG_ConfigString(CS_LOCATIONS + ci->location);
				if (!p || !*p)
					p = CG_LocalizedText("unknown");
				len = CG_DrawStrlen(p);
				if (len > lwidth)
					len = lwidth;

//				xx = x + TINYCHAR_WIDTH * 2 + TINYCHAR_WIDTH * pwidth + 
//					((lwidth/2 - len/2) * TINYCHAR_WIDTH);
				xx = x + TINYCHAR_WIDTH * 2 + TINYCHAR_WIDTH * pwidth;
				CG_DrawStringExt(-1, xx, y,
					p, hcolor, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT,
					TEAM_OVERLAY_MAXLOCATION_WIDTH);
			}

			CG_GetColorForHealth( ci->powerLevel, ci->armor, hcolor );

			Com_sprintf (st, sizeof(st), "%3i %3i", ci->powerLevel,	ci->armor);

			xx = x + TINYCHAR_WIDTH * 3 + 
				TINYCHAR_WIDTH * pwidth + TINYCHAR_WIDTH * lwidth;

			CG_DrawStringExt(-1, xx, y,
				st, hcolor, qfalse, qfalse,
				TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0 );

			// draw weapon icon
			xx += TINYCHAR_WIDTH * 3;

//			if ( cg_weapons[ci->curWeapon].weaponIcon ) {
//				CG_DrawPic(qfalse, xx, y, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 
//					cg_weapons[ci->curWeapon].weaponIcon );
//			} else {
//				CG_DrawPic(qfalse, xx, y, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 
//					cgs.media.deferShader );
//			}

			// Draw powerup icons
			if (right) {
				xx = x;
			} else {
				xx = x + w - TINYCHAR_WIDTH;
			}
			for (j = 0; j <= PW_NUM_POWERUPS; j++) {
				if (ci->powerups & (1 << j)) {}
			}

			y += TINYCHAR_HEIGHT;
		}
	}

	return ret_y;
//#endif
}


/*
=====================
CG_DrawUpperRight

=====================
*/
static void CG_DrawUpperRight( void ) {
	float	y;

	y = 0;

#if MAPLENSFLARES	// JUHOX: draw lens flare editor title
	if (cgs.editMode == EM_mlf) {
		CG_DrawBigString(640 - 17 * BIGCHAR_WIDTH, y, CG_LocalizedText("lens flare editor"), 1);
		y += BIGCHAR_HEIGHT;
	}
#endif

	if ( cgs.gametype >= GT_TEAM && cg_drawTeamOverlay.integer == 1 ) {
		y = CG_DrawTeamOverlay( y, qtrue, qtrue );
	} 
	if ( cg_drawSnapshot.integer ) {
		y = CG_DrawSnapshot( y );
	}
	if ( cg_drawFPS.integer ) {
		y = CG_DrawFPS( y );
	}
	if ( cg_drawTimer.integer ) {
		y = CG_DrawTimer( y );
	}
}

/*
===========================================================================================

  LOWER RIGHT CORNER

===========================================================================================
*/

/*
=================
CG_DrawScores

Draw the small two score display
=================
*/
#ifndef MISSIONPACK
static float CG_DrawScores( float y ) {
	const char	*s;
	int			s1, s2, score;
	int			x, w;
	int			v;
	vec4_t		color;
	float		y1;

	s1 = cgs.scores1;
	s2 = cgs.scores2;

	y -=  BIGCHAR_HEIGHT + 8;

	y1 = y;

	// draw from the right side to left
	if ( cgs.gametype >= GT_TEAM ) {
		x = 640;
		color[0] = 0.0f;
		color[1] = 0.0f;
		color[2] = 1.0f;
		color[3] = 0.33f;
		s = va( "%2i", s2 );
		w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH + 8;
		x -= w;
		CG_FillRect( x, y-4,  w, BIGCHAR_HEIGHT+8, color );
		if ( cg.snap->ps.persistant[PERS_TEAM] == TEAM_BLUE ) {
			CG_DrawPic(qfalse, x, y-4, w, BIGCHAR_HEIGHT+8, cgs.media.selectShader );
		}
		CG_DrawBigString( x + 4, y, s, 1.0F);
		color[0] = 1.0f;
		color[1] = 0.0f;
		color[2] = 0.0f;
		color[3] = 0.33f;
		s = va( "%2i", s1 );
		w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH + 8;
		x -= w;
		CG_FillRect( x, y-4,  w, BIGCHAR_HEIGHT+8, color );
		if ( cg.snap->ps.persistant[PERS_TEAM] == TEAM_RED ) {
			CG_DrawPic(qfalse, x, y-4, w, BIGCHAR_HEIGHT+8, cgs.media.selectShader );
		}
		CG_DrawBigString( x + 4, y, s, 1.0F);
		if ( cgs.gametype >= GT_CTF ) {
			v = cgs.capturelimit;
		} else {
			v = cgs.fraglimit;
		}
		if ( v ) {
			s = va( "%2i", v );
			w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH + 8;
			x -= w;
			CG_DrawBigString( x + 4, y, s, 1.0F);
		}

	} else {
		qboolean	spectator;

		x = 640;
		score = cg.snap->ps.persistant[PERS_SCORE];
		spectator = ( cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR );

		// always show your score in the second box if not in first place
		if ( s1 != score ) {
			s2 = score;
		}
		if ( s2 != SCORE_NOT_PRESENT ) {
			s = va( "%2i", s2 );
			w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH + 8;
			x -= w;
			if ( !spectator && score == s2 && score != s1 ) {
				color[0] = 1.0f;
				color[1] = 0.0f;
				color[2] = 0.0f;
				color[3] = 0.33f;
				CG_FillRect( x, y-4,  w, BIGCHAR_HEIGHT+8, color );
				CG_DrawPic(qfalse, x, y-4, w, BIGCHAR_HEIGHT+8, cgs.media.selectShader );
			} else {
				color[0] = 0.5f;
				color[1] = 0.5f;
				color[2] = 0.5f;
				color[3] = 0.33f;
				CG_FillRect( x, y-4,  w, BIGCHAR_HEIGHT+8, color );
			}	
			CG_DrawBigString( x + 4, y, s, 1.0F);
		}

		// first place
		if ( s1 != SCORE_NOT_PRESENT ) {
			s = va( "%2i", s1 );
			w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH + 8;
			x -= w;
			if ( !spectator && score == s1 ) {
				color[0] = 0.0f;
				color[1] = 0.0f;
				color[2] = 1.0f;
				color[3] = 0.33f;
				CG_FillRect( x, y-4,  w, BIGCHAR_HEIGHT+8, color );
				CG_DrawPic(qfalse, x, y-4, w, BIGCHAR_HEIGHT+8, cgs.media.selectShader );
			} else {
				color[0] = 0.5f;
				color[1] = 0.5f;
				color[2] = 0.5f;
				color[3] = 0.33f;
				CG_FillRect( x, y-4,  w, BIGCHAR_HEIGHT+8, color );
			}	
			CG_DrawBigString( x + 4, y, s, 1.0F);
		}

		if ( cgs.fraglimit ) {
			s = va( "%2i", cgs.fraglimit );
			w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH + 8;
			x -= w;
			CG_DrawBigString( x + 4, y, s, 1.0F);
		}

	}

	return y1 - 8;
}
#endif // ! MISSIONPACK

/*
================
CG_DrawPowerups
================
*/
#ifndef MISSIONPACK
static float CG_DrawPowerups( float y ) {
	int		sorted[MAX_POWERUPS];
	int		sortedTime[MAX_POWERUPS];
	int		i, j, k;
	int		active;
	playerState_t	*ps;
	int		t;
	int		x;
	int		color;
	float	size;
	float	f;
	static float colors[2][4] = { 
    { 0.2f, 1.0f, 0.2f, 1.0f } , 
    { 1.0f, 0.2f, 0.2f, 1.0f } 
  };

	ps = &cg.snap->ps;

	if ( ps->powerLevel[plCurrent] <= 0 ) {
		return y;
	}

	// sort the list by time remaining
	active = 0;
	for ( i = 0 ; i < MAX_POWERUPS ; i++ ) {
		if ( !ps->powerups[ i ] ) {
			continue;
		}
		t = ps->powerups[ i ] - cg.time;
		// ZOID--don't draw if the power up has unlimited time (999 seconds)
		// This is true of the CTF flags
		if ( t < 0 || t > 999000) {
			continue;
		}

		// insert into the list
		for ( j = 0 ; j < active ; j++ ) {
			if ( sortedTime[j] >= t ) {
				for ( k = active - 1 ; k >= j ; k-- ) {
					sorted[k+1] = sorted[k];
					sortedTime[k+1] = sortedTime[k];
				}
				break;
			}
		}
		sorted[j] = i;
		sortedTime[j] = t;
		active++;
	}

	// draw the icons and timers
	x = 640 - ICON_SIZE - CHAR_WIDTH * 2;
	for ( i = 0 ; i < active ; i++ ) {}
	trap_R_SetColor( NULL );

	return y;
}
#endif // MISSIONPACK

/*
=====================
CG_DrawLowerRight

=====================
*/
#ifndef MISSIONPACK
static void CG_DrawLowerRight( void ) {
	float	y;

	// JUHOX: don't draw scores in lens flare editor
#if MAPLENSFLARES
	if (cgs.editMode == EM_mlf) return;
#endif

	y = 480 - ICON_SIZE;

	if ( cgs.gametype >= GT_TEAM && cg_drawTeamOverlay.integer == 2 ) {
		y = CG_DrawTeamOverlay( y, qtrue, qfalse );
	} 

	//y = CG_DrawScores( y );
	//y = CG_DrawPowerups( y );
}
#endif // MISSIONPACK


//===========================================================================================

/*
=================
CG_DrawTeamInfo
=================
*/
#ifndef MISSIONPACK
static void CG_DrawTeamInfo( void ) {
	int w, h;
	int i, len;
	vec4_t		hcolor;
	int		chatHeight;

#define CHATLOC_Y 420 // bottom end
#define CHATLOC_X 0

	if (cg_teamChatHeight.integer < TEAMCHAT_HEIGHT)
		chatHeight = cg_teamChatHeight.integer;
	else
		chatHeight = TEAMCHAT_HEIGHT;
	if (chatHeight <= 0)
		return; // disabled

	if (cgs.teamLastChatPos != cgs.teamChatPos) {
		if (cg.time - cgs.teamChatMsgTimes[cgs.teamLastChatPos % chatHeight] > cg_teamChatTime.integer) {
			cgs.teamLastChatPos++;
		}

		h = (cgs.teamChatPos - cgs.teamLastChatPos) * TINYCHAR_HEIGHT;

		w = 0;

		for (i = cgs.teamLastChatPos; i < cgs.teamChatPos; i++) {
			len = CG_DrawStrlen(cgs.teamChatMsgs[i % chatHeight]);
			if (len > w)
				w = len;
		}
		w *= TINYCHAR_WIDTH;
		w += TINYCHAR_WIDTH * 2;

		if ( cg.snap->ps.persistant[PERS_TEAM] == TEAM_RED ) {
			hcolor[0] = 1.0f;
			hcolor[1] = 0.0f;
			hcolor[2] = 0.0f;
			hcolor[3] = 0.33f;
		} else if ( cg.snap->ps.persistant[PERS_TEAM] == TEAM_BLUE ) {
			hcolor[0] = 0.0f;
			hcolor[1] = 0.0f;
			hcolor[2] = 1.0f;
			hcolor[3] = 0.33f;
		} else {
			hcolor[0] = 0.0f;
			hcolor[1] = 1.0f;
			hcolor[2] = 0.0f;
			hcolor[3] = 0.33f;
		}

		trap_R_SetColor( hcolor );
		trap_R_SetColor( NULL );

		hcolor[0] = hcolor[1] = hcolor[2] = 1.0f;
		hcolor[3] = 1.0f;

		if(cg_ascMobile.integer && (trap_Key_GetCatcher() & KEYCATCH_MESSAGE)) return;
		for (i = cgs.teamChatPos - 1; i >= cgs.teamLastChatPos; i--) {
			if(cg_ascMobile.integer){
				CG_DrawSmallStringCustom(7,364-(cgs.teamChatPos-i)*15,12,14,
					cgs.teamChatMsgs[i % chatHeight],1.0f,6);
				continue;
			}
			CG_DrawStringExt(-1,CHATLOC_X + TINYCHAR_WIDTH, 
				CHATLOC_Y - (cgs.teamChatPos - i)*TINYCHAR_HEIGHT, 
				cgs.teamChatMsgs[i % chatHeight], hcolor, qfalse, qfalse,
				TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0 );
		}
	}
}
#endif // !MISSIONPACK

/*==============
CG_DrawDisconnect
Should we draw something differnet for long lag vs no packets?
==============*/
static void CG_DrawDisconnect( void ) {
	float		x, y;
	int			cmdNum;
	usercmd_t	cmd;
	const char		*s;
	int			w;

	// draw the phone jack if we are completely past our buffers
	cmdNum = trap_GetCurrentCmdNumber() - CMD_BACKUP + 1;
	trap_GetUserCmd( cmdNum, &cmd );
	if ( cmd.serverTime <= cg.snap->ps.commandTime
		|| cmd.serverTime > cg.time ) {	// special check for map_restart
		return;
	}

	// also add text in center of screen
	s = (char *)CG_LocalizedText("Connection Interrupted");
	w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH;
	CG_DrawBigString( 320 - w/2, 100, s, 1.0F);

	// blink the icon
	if ( ( cg.time >> 9 ) & 1 ) {
		return;
	}

	x = 640 - 48;
	y = 480 - 48;

	CG_DrawPic(qfalse, x, y, 48, 48, trap_R_RegisterShader("gfx/2d/net.tga" ) );
}

/*
===============================================================================

CENTER PRINTING

===============================================================================
*/


/*
==============
CG_CenterPrint

Called for important messages that should stay in the center of the screen
for a few moments
==============
*/
void CG_CenterPrint( const char *str, int y, int charWidth ) {
	char	*s;

	Q_strncpyz( cg.centerPrint, str, sizeof(cg.centerPrint) );

	cg.centerPrintTime = cg.time;
	cg.centerPrintY = y;
	cg.centerPrintCharWidth = charWidth;

	// count the number of lines for centering
	cg.centerPrintLines = 1;
	s = cg.centerPrint;
	while( *s ) {
		if (*s == '\n')
			cg.centerPrintLines++;
		s++;
	}
}


/*
===================
CG_DrawCenterString
===================
*/
static void CG_DrawCenterString( void ) {
	char	*start;
	int		l;
	int		x, y, w;
#ifdef MISSIONPACK
	int h;
#endif
	float	*color;

	if ( !cg.centerPrintTime ) {
		return;
	}

	color = CG_FadeColor( cg.centerPrintTime, 1000 * cg_centertime.value, 200 );
	if ( !color ) {
		return;
	}

	trap_R_SetColor( color );

	start = cg.centerPrint;

	y = cg.centerPrintY - cg.centerPrintLines * BIGCHAR_HEIGHT / 2;

	while ( 1 ) {
		char linebuffer[1024];

		for ( l = 0; l < 50; l++ ) {
			if ( !start[l] || start[l] == '\n' ) {
				break;
			}
			linebuffer[l] = start[l];
		}
		linebuffer[l] = 0;

#ifdef MISSIONPACK
		w = CG_Text_Width(linebuffer, 0.5, 0);
		h = CG_Text_Height(linebuffer, 0.5, 0);
		x = (SCREEN_WIDTH - w) / 2;
		CG_Text_Paint(x, y + h, 0.5, color, linebuffer, 0, 0, ITEM_TEXTSTYLE_SHADOWEDMORE);
		y += h + 6;
#else
		w = cg.centerPrintCharWidth * CG_DrawStrlen( linebuffer );

		x = ( SCREEN_WIDTH - w ) / 2;

		CG_DrawStringExt(-1, x, y, linebuffer, color, qfalse, qtrue,
			cg.centerPrintCharWidth, (int)(cg.centerPrintCharWidth * 1.5), 0 );

		y += cg.centerPrintCharWidth * 1.5;
#endif
		while ( *start && ( *start != '\n' ) ) {
			start++;
		}
		if ( !*start ) {
			break;
		}
		start++;
	}

	trap_R_SetColor( NULL );
}



/*
================================================================================

CROSSHAIR

================================================================================
*/

// NOTE: Prototype so it's known
static void CG_DrawCrosshairChargeBars( float x_cross, float y_cross );

/* Free third-person camera angles differ from the authoritative body angles
 * while the fighter is stationary. Aim queries must follow the visible orbit. */
static void CG_GetCrosshairAimAngles( vec3_t angles ) {
	playerState_t *ps;

	ps = &cg.predictedPlayerState;
	VectorCopy( ps->viewangles, angles );
	if ( cg_ascendantCameraMode.integer == 1
		&& ps->lockedTarget <= 0
		&& !( ps->bitFlags & usingSoar )
		&& !( ps->pm_flags & PMF_FOLLOW ) ) {
		trap_Cvar_Update( &cg_freeLookYaw );
		trap_Cvar_Update( &cg_freeLookPitch );
		angles[YAW] = cg_freeLookYaw.value;
		angles[PITCH] = cg_freeLookPitch.value;
	}
}

/*
=================
CG_DrawCrosshair
=================
*/
static qboolean CG_VehicleView(void) {
    playerState_t *ps=&cg.predictedPlayerState;
    return AIR_RIDING(ps) || (ps->pm_flags & PMF_CAPSULE);
}

static void CG_DrawCrosshair(void) {
	float			w, h;
	qhandle_t		hShader;
	float			f;
	float			x, y;
	int				ca;
	int				i;
	trace_t			trace;
	playerState_t	*ps;
	vec3_t			aimAngles;
	vec3_t			muzzle, forward, up;
	vec3_t			start, end;
	vec4_t			lockOnEnemyColor	= {1.0f,0.0f,0.0f,1.0f};
	vec4_t			lockOnAllyColor		= {0.0f,1.0f,0.0f,1.0f};
	vec4_t			chargeColor			= {0.5f,0.5f,1.0f,1.0f};

	radar_t			cg_playerOrigins[MAX_CLIENTS];

	if ( CG_VehicleView() || !cg_drawCrosshair.integer || cg.snap->ps.lockedTarget > 0
		|| BG_ZCounterRole( &cg.snap->ps ) ) {
		return;
	}

	if ( cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR) {
		return;
	}

	ps = &cg.predictedPlayerState;

	if(ps->bitFlags & (usingMelee | usingSoar)){return;}

	CG_GetCrosshairAimAngles( aimAngles );
	AngleVectors( aimAngles, forward, NULL, up );
	VectorCopy( ps->origin, muzzle );
	VectorMA( muzzle, ps->viewheight, up, muzzle );
	VectorMA( muzzle, 14, forward, muzzle );
		
	VectorCopy( muzzle, start );
	VectorMA( start, 131072, forward, end );

	CG_Trace( &trace, start, NULL, NULL, end, cg.snap->ps.clientNum, CONTENTS_SOLID|CONTENTS_BODY );	
	if ( !CG_WorldCoordToScreenCoordFloat( trace.endpos, &x, &y ) ) {
		return;
	}

	w = h = (cg_crosshairSize.value * 8 + 8);

	// pulse the size of the crosshair when picking up items
	f = cg.time - cg.itemPickupBlendTime;
	if ( f > 0 && f < ITEM_BLOB_TIME ) {
		f /= ITEM_BLOB_TIME;
		w *= ( 1 + f );
		h *= ( 1 + f );
	}

	if ( cg_crosshairHealth.integer ) {
		vec4_t		hcolor;

		CG_ColorForHealth( hcolor );
		trap_R_SetColor( hcolor );
	} else {
		trap_R_SetColor( NULL );
	}

	ca = cg_drawCrosshair.integer;

	if (ca < 0) {
		ca = 0;
	}

	hShader = cgs.media.crosshairShader[ ca % NUM_CROSSHAIRS ];

	if ( cg.snap->ps.currentSkill[WPSTAT_BITFLAGS] & WPF_READY || cg.snap->ps.currentSkill[WPSTAT_ALT_BITFLAGS] & WPF_READY) {
		trap_R_SetColor( chargeColor );
	}
	else if ((ps->lockedTarget > 0 && ps->lockedTarget <= cgs.maxclients && ps->lockedTarget <= MAX_CLIENTS)
		|| (!ps->lockedTarget && cg.crosshairClientTime && cg.crosshairClientNum >= 0
			&& cg.crosshairClientNum < cgs.maxclients && cg.crosshairClientNum < MAX_CLIENTS)) {
		int target = ps->lockedTarget ? ps->lockedTarget-1 : cg.crosshairClientNum;
		if (cgs.clientinfo[target].team == cg.snap->ps.persistant[PERS_TEAM] && cgs.clientinfo[target].team != TEAM_FREE) {
			trap_R_SetColor( lockOnAllyColor );
		}
		else{
			trap_R_SetColor( lockOnEnemyColor );
		}
	}
	else{
		trap_R_SetColor( NULL );
	}
	if (cgs.glconfig.vidWidth*9 > cgs.glconfig.vidHeight*16)
		w *= (16.0f/9.0f)*cgs.glconfig.vidHeight/cgs.glconfig.vidWidth;
	CG_DrawPic(qfalse, x - 0.5f * w, y - 0.5f * h, w, h, hShader );
	trap_R_SetColor( NULL );
	CG_DrawCrosshairChargeBars( x, y );	
}



/*
=================
CG_ScanForCrosshairEntity
=================
*/
static void CG_ScanForCrosshairEntity(void) {
	trace_t			trace,trace2;
	vec3_t			start,end,muzzle,forward,up,minSize,maxSize;
	playerState_t	*ps;
	vec3_t		aimAngles;

	ps = &cg.predictedPlayerState;

	CG_GetCrosshairAimAngles( aimAngles );
	AngleVectors(aimAngles,forward,NULL,up);
	VectorCopy(ps->origin, muzzle );
	VectorMA(muzzle,ps->viewheight,up,muzzle);
	VectorMA(muzzle,14,forward,muzzle);
	VectorCopy(muzzle,start);
	VectorMA(start,131072,forward,end);

	minSize[0] = -(float)cg_lockonDistance.value;
	minSize[1] = -(float)cg_lockonDistance.value;
	minSize[2] = -(float)cg_lockonDistance.value;
	maxSize[0] = -minSize[0];
	maxSize[1] = -minSize[1];
	maxSize[2] = -minSize[2];
	
	CG_Trace(&trace,start,minSize,maxSize,end,cg.snap->ps.clientNum,CONTENTS_BODY);

	if (trace.entityNum < 0 || trace.entityNum >= MAX_CLIENTS || trace.entityNum >= cgs.maxclients
		|| !cgs.clientinfo[trace.entityNum].infoValid) {
		cg.crosshairClientNum = -1;
		cg.crosshairClientTime = 0;
		return;
	}

	cg.crosshairClientNum=trace.entityNum;
	cg.crosshairClientTime=cg.time;
}


/*
=====================
CG_DrawCrosshairNames
=====================
*/
static void CG_DrawCrosshairNames( void ) {
	float		*color;
	char		*name;
	float		w;
	if ( cg.snap && BG_ZCounterRole( &cg.snap->ps ) ) return;

	if ( CG_VehicleView() || !cg_drawCrosshair.integer ) {
		return;
	}

	// scan the known entities to see if the crosshair is sighted on one
	CG_ScanForCrosshairEntity();
	if (cg.crosshairClientNum < 0 || cg.crosshairClientNum >= MAX_CLIENTS || cg.crosshairClientNum >= cgs.maxclients) return;

	if ( (cg_drawStatus.integer && cg.snap && cg.snap->ps.lockedTarget>0) || !cg_drawCrosshairNames.integer ) {
		return;
	}

	// draw the name of the player being looked at
	color = CG_FadeColor( cg.crosshairClientTime, 1000, 200 );
	if ( !color ) {
		trap_R_SetColor( NULL );
		return;
	}

	name = cgs.clientinfo[ cg.crosshairClientNum ].name;

#ifdef MISSIONPACK
	color[3] *= 0.5f;
	w = CG_Text_Width(name, 0.3f, 0);
	CG_Text_Paint( 320 - w / 2, 190, 0.3f, color, name, 0, 0, ITEM_TEXTSTYLE_SHADOWED);

#else
	w = CG_DrawStrlen( name ) * BIGCHAR_WIDTH;
	CG_DrawBigString( 320 - w / 2, 170, name, color[3] * 0.5f );
#endif

	trap_R_SetColor( NULL );
}



/*
==========================
CG_DrawCrosshairChargeBars
==========================
*/
static void CG_DrawCrosshairChargeBars( float x_cross, float y_cross ) {}

//==============================================================================


/*
=================
JUHOX: CG_DrawLensFlareEffectList
=================
*/
#if MAPLENSFLARES
static void CG_DrawLensFlareEffectList(void) {
	int firstEffect;
	int y;
	int i;

	y = 480 - 12 * TINYCHAR_HEIGHT;

	firstEffect = cg.lfEditor.selectedEffect - 5;
	for (i = 0; i < 12; i++) {
		int effectNum;

		effectNum = firstEffect + i;
		if (effectNum >= 0 && effectNum < cgs.numLensFlareEffects) {
			lensFlareEffect_t* lfeff;
			int width;
			const float* color;

			lfeff = &cgs.lensFlareEffects[effectNum];
			width = CG_DrawStrlen(lfeff->name) * TINYCHAR_WIDTH;
			color = i == 5? colorWhite : colorMdGrey;
			CG_DrawStringExt(-1,640 - width, y, lfeff->name, color, qtrue, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
		}
		y += TINYCHAR_HEIGHT;
	}
}
#endif

/*
=================
JUHOX: CG_DrawCopyOptions
=================
*/
#if MAPLENSFLARES
static void CG_DrawCopyOptions(void) {
	int y;
	char buf[256];

	y = 480;

	y -= TINYCHAR_HEIGHT;	// 9
	y -= TINYCHAR_HEIGHT;	// 8
	y -= TINYCHAR_HEIGHT;	// 7

	y -= TINYCHAR_HEIGHT;
	Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[6] paste entity angle = %s"), cg.lfEditor.copyOptions & LFECO_SPOT_ANGLE? CG_LocalizedText("on") : CG_LocalizedText("off"));
	CG_DrawStringExt(-1,0, y, buf, colorWhite, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);

	y -= TINYCHAR_HEIGHT;
	Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[5] paste direction    = %s"), cg.lfEditor.copyOptions & LFECO_SPOT_DIR? CG_LocalizedText("on") : CG_LocalizedText("off"));
	CG_DrawStringExt(-1,0, y, buf, colorWhite, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);

	y -= TINYCHAR_HEIGHT;
	Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[4] paste light radius = %s"), cg.lfEditor.copyOptions & LFECO_LIGHTRADIUS? CG_LocalizedText("on") : CG_LocalizedText("off"));
	CG_DrawStringExt(-1,0, y, buf, colorWhite, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);

	y -= TINYCHAR_HEIGHT;
	Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[3] paste vis radius   = %s"), cg.lfEditor.copyOptions & LFECO_VISRADIUS? CG_LocalizedText("on") : CG_LocalizedText("off"));
	CG_DrawStringExt(-1,0, y, buf, colorWhite, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);

	y -= TINYCHAR_HEIGHT;
	Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[2] paste effect       = %s"), cg.lfEditor.copyOptions & LFECO_EFFECT? CG_LocalizedText("on") : CG_LocalizedText("off"));
	CG_DrawStringExt(-1,0, y, buf, colorWhite, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);

	y -= TINYCHAR_HEIGHT;
	Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[1] done"));
	CG_DrawStringExt(-1,0, y, buf, colorWhite, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
}
#endif

/*
=================
CG_DrawSpectator
=================
*/
static void CG_DrawSpectator(void) {

#if MAPLENSFLARES
	if (cgs.editMode == EM_mlf) {
		static const vec4_t backFillColor = {
			0.0, 0.0, 0.0, 0.6
		};
		static const vec4_t colorDkGreen = {
			0.0, 0.5, 0.0, 1.0
		};
		static const vec4_t colorLtGreen = {
			0.5, 1.0, 0.5, 1.0
		};
		static const char* const drawModes[] = {
			"normal", "marks", "none"
		};
		static const char* const cursorSize[] = {
			"small", "light radius", "vis radius"
		};
		static const char* const moveModes[] = {
			"coarse", "fine"
		};
		char buf[256];
		int y;

		// crosshair
		if (!cg.lfEditor.selectedLFEnt || cg.lfEditor.editMode != LFEEM_pos) {
			CG_DrawPic(qfalse,320 - 12, 240 - 12, 24, 24, cgs.media.crosshairShader[0]);
		}

		CG_FillRect(0, 480 - 12 * TINYCHAR_HEIGHT, 640, 12 * TINYCHAR_HEIGHT, backFillColor);

		CG_DrawLensFlareEffectList();

		if (cg.lfEditor.cmdMode == LFECM_copyOptions) {
			CG_DrawCopyOptions();
			return;
		}

		y = 480;

		y -= TINYCHAR_HEIGHT;
		if (cg.lfEditor.oldButtons & BUTTON_WALKING) {
			Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[9] cursor size = %s"), CG_LocalizedText(cursorSize[cg.lfEditor.cursorSize]));
			CG_DrawStringExt(-1,0, y, buf, cg.lfEditor.selectedLFEnt? colorLtGreen : colorDkGreen, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
		}
		else {
			Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[9] draw mode = %s"), CG_LocalizedText(drawModes[cg.lfEditor.drawMode]));
			CG_DrawStringExt(-1,0, y, buf, colorWhite, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
		}

		y -= TINYCHAR_HEIGHT;
		if (cg.lfEditor.oldButtons & BUTTON_WALKING) {
			Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[8] copy entity data"));
			CG_DrawStringExt(-1,0, y, buf, cg.lfEditor.selectedLFEnt? colorLtGreen : colorDkGreen, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
		}
		else {
			const char* name;

			name = "";
			if (cg.lfEditor.selectedLFEnt && cg.lfEditor.selectedLFEnt->lfeff) {
				name = cg.lfEditor.selectedLFEnt->lfeff->name;
			}
			Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[8] note effect %s"), name);
			CG_DrawStringExt(-1,0, y, buf, name[0]? colorWhite : colorMdGrey, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
		}

		y -= TINYCHAR_HEIGHT;
		if (cg.lfEditor.oldButtons & BUTTON_WALKING) {
			Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[7] paste entity data"));
			CG_DrawStringExt(-1,0, y, buf, cg.lfEditor.selectedLFEnt? colorLtGreen : colorDkGreen, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
		}
		else {
			Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[7] assign effect %s"), cgs.lensFlareEffects[cg.lfEditor.selectedEffect].name);
			CG_DrawStringExt(-1,0, y, buf, cg.lfEditor.selectedLFEnt? colorWhite : colorMdGrey, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
		}

		y -= TINYCHAR_HEIGHT;
		if (cg.lfEditor.oldButtons & BUTTON_WALKING) {
			Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[6] paste options"));
			CG_DrawStringExt(-1,0, y, buf, colorLtGreen, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
		}
		else {
			Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[6] %sedit light size f+b / vis radius l+r"), cg.lfEditor.editMode == LFEEM_radius? "^3" : "");
			CG_DrawStringExt(-1,0, y, buf, cg.lfEditor.selectedLFEnt? colorWhite : colorMdGrey, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
		}

		y -= TINYCHAR_HEIGHT;
		if (cg.lfEditor.oldButtons & BUTTON_WALKING) {
			Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[5] find entity using %s"), cgs.lensFlareEffects[cg.lfEditor.selectedEffect].name);
			CG_DrawStringExt(-1,0, y, buf, colorLtGreen, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
		}
		else {
			Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[5] %sedit spotlight target"), cg.lfEditor.editMode == LFEEM_target? "^3" : "");
			CG_DrawStringExt(-1,0, y, buf, cg.lfEditor.selectedLFEnt? colorWhite : colorMdGrey, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
		}

		y -= TINYCHAR_HEIGHT;
		if (cg.lfEditor.oldButtons & BUTTON_WALKING) {
			if (cg.lfEditor.selectedLFEnt) {
				if (cg.lfEditor.selectedLFEnt->lock) {
					CG_DrawStringExt(-1,0, y, CG_LocalizedText("[4] unlock from mover"), colorLtGreen, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
				}
				else {
					CG_DrawStringExt(-1,0, y, CG_LocalizedText("[4] lock to selected mover"), cg.lfEditor.selectedMover? colorLtGreen : colorDkGreen, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
				}
			}
			else {
				CG_DrawStringExt(-1,0, y, CG_LocalizedText("[4] lock to selected mover"), colorDkGreen, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
			}
		}
		else {
			Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[4] %sedit position & vis radius"), cg.lfEditor.editMode == LFEEM_pos? "^3" : "");
			CG_DrawStringExt(-1,0, y, buf, cg.lfEditor.selectedLFEnt? colorWhite : colorMdGrey, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
		}

		y -= TINYCHAR_HEIGHT;
		if (cg.lfEditor.oldButtons & BUTTON_WALKING) {
			Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[3] find mover %s"), cg.lfEditor.moversStopped? "" : CG_LocalizedText("(need to be stopped)"));
			CG_DrawStringExt(-1,0, y, buf, cg.lfEditor.moversStopped? colorLtGreen : colorDkGreen, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
		}
		else {
			Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[3] %sdelete flare entity"), cg.lfEditor.delAck? CG_LocalizedText("^1really^7 ") : "");
			CG_DrawStringExt(-1,0, y, buf, cg.lfEditor.selectedLFEnt? colorWhite : colorMdGrey, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
		}

		y -= TINYCHAR_HEIGHT;
		if (cg.lfEditor.oldButtons & BUTTON_WALKING) {
			Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[2] %s movers"), cg.lfEditor.moversStopped? CG_LocalizedText("release") : CG_LocalizedText("stop"));
			CG_DrawStringExt(-1,0, y, buf, colorLtGreen, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
		}
		else {
			Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[2] %s flare entity"), cg.lfEditor.selectedLFEnt? CG_LocalizedText("duplicate") : CG_LocalizedText("create"));
			CG_DrawStringExt(-1,0, y, buf, cg.lfEditor.editMode == LFEEM_none? colorWhite : colorMdGrey, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
		}

		y -= TINYCHAR_HEIGHT;
		Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[1] cancel"));
		CG_DrawStringExt(-1,0, y, buf, cg.lfEditor.selectedLFEnt? NULL : colorMdGrey, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);

		y -= TINYCHAR_HEIGHT;
		Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[TAB] move mode = %s"), CG_LocalizedText(moveModes[cg.lfEditor.moveMode]));
		CG_DrawStringExt(-1,0, y, buf, cg.lfEditor.selectedLFEnt && cg.lfEditor.editMode > LFEEM_none? colorWhite : colorMdGrey, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);

		y -= TINYCHAR_HEIGHT;
		Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[WALK] alternate command set"));
		CG_DrawStringExt(-1,0, y, buf, (cg.lfEditor.oldButtons & BUTTON_WALKING)? colorLtGreen : colorWhite, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);

		y -= TINYCHAR_HEIGHT;
		if (!cg.lfEditor.selectedLFEnt) {
			if (cg.lfEditor.markedLFEnt >= 0) {
				Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[ATTACK] select flare entity"));
				CG_DrawStringExt(-1,0, y, buf, NULL, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
			}
		}
		else {
			switch (cg.lfEditor.editMode) {
			case LFEEM_none:
				Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[ATTACK] accept changes"));
				break;
			case LFEEM_pos:
				if (cg.lfEditor.moveMode == LFEMM_coarse) {
					Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[ATTACK] switch to tune mode"));
				}
				else {
					Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[ATTACK] modify view dist (f+b) or vis radius (l+r)"));
				}
				break;
			case LFEEM_target:
				if (cg.lfEditor.editTarget) {
					Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[ATTACK] set target"));
				}
				else if (DistanceSquared(cg.refdef.vieworg, cg.lfEditor.targetPosition) < 1) {
					Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[ATTACK] remove target & leave editing mode"));
				}
				else {
					Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[ATTACK] set angle & leave editing mode"));
				}
				break;
			case LFEEM_radius:
				Com_sprintf(buf, sizeof(buf), CG_LocalizedText("[ATTACK] modify view distance (f+b)"));
				break;
			default:
				buf[0] = 0;
				break;
			}
			CG_DrawStringExt(-1,0, y, buf, NULL, qfalse, qfalse, TINYCHAR_WIDTH, TINYCHAR_HEIGHT, 0);
		}
	}
	else
#endif

	CG_DrawBigString(320 - CG_DrawStrlen(CG_LocalizedText("SPECTATOR"))*BIGCHAR_WIDTH/2, 440, CG_LocalizedText("SPECTATOR"), 1.0F);
	if ( cgs.gametype == GT_TOURNAMENT ) {
		CG_DrawBigString(320 - CG_DrawStrlen(CG_LocalizedText("waiting to play"))*BIGCHAR_WIDTH/2, 460, CG_LocalizedText("waiting to play"), 1.0F);
	}
	else if ( cgs.gametype >= GT_TEAM ) {
		CG_DrawBigString(320 - CG_DrawStrlen(CG_LocalizedText("press ESC and use the JOIN menu to play"))*BIGCHAR_WIDTH/2, 460, CG_LocalizedText("press ESC and use the JOIN menu to play"), 1.0F);
	}
}

/*
=================
CG_DrawVote
=================
*/
static void CG_DrawVote(void) {
	char	*s;
	int		sec;

	if ( !cgs.voteTime ) {
		return;
	}

	// play a talk beep whenever it is modified
	if ( cgs.voteModified ) {
		cgs.voteModified = qfalse;
		trap_S_StartLocalSound( cgs.media.talkSound, CHAN_LOCAL_SOUND );
	}

	sec = ( VOTE_TIME - ( cg.time - cgs.voteTime ) ) / 1000;
	if ( sec < 0 ) {
		sec = 0;
	}
#ifdef MISSIONPACK
	s = va((char *)CG_LocalizedText("VOTE(%i):%s yes:%i no:%i"), sec, cgs.voteString, cgs.voteYes, cgs.voteNo);
	CG_DrawSmallString( 0, 58, s, 1.0F );
	s = CG_LocalizedText("or press ESC then click Vote");
	CG_DrawSmallString( 0, 58 + SMALLCHAR_HEIGHT + 2, s, 1.0F );
#else
	s = va((char *)CG_LocalizedText("VOTE(%i):%s yes:%i no:%i"), sec, cgs.voteString, cgs.voteYes, cgs.voteNo );
	CG_DrawSmallString( 0, 58, s, 1.0F );
#endif
}

/*
=================
CG_DrawTeamVote
=================
*/
static void CG_DrawTeamVote(void) {
	char	*s;
	int		sec, cs_offset;

	if ( cgs.clientinfo->team == TEAM_RED )
		cs_offset = 0;
	else if ( cgs.clientinfo->team == TEAM_BLUE )
		cs_offset = 1;
	else
		return;

	if ( !cgs.teamVoteTime[cs_offset] ) {
		return;
	}

	// play a talk beep whenever it is modified
	if ( cgs.teamVoteModified[cs_offset] ) {
		cgs.teamVoteModified[cs_offset] = qfalse;
		trap_S_StartLocalSound( cgs.media.talkSound, CHAN_LOCAL_SOUND );
	}

	sec = ( VOTE_TIME - ( cg.time - cgs.teamVoteTime[cs_offset] ) ) / 1000;
	if ( sec < 0 ) {
		sec = 0;
	}
	s = va((char *)CG_LocalizedText("TEAMVOTE(%i):%s yes:%i no:%i"), sec, cgs.teamVoteString[cs_offset],
							cgs.teamVoteYes[cs_offset], cgs.teamVoteNo[cs_offset] );
	CG_DrawSmallString( 0, 90, s, 1.0F );
}


/*
=================
CG_DrawFollow
=================
*/
static qboolean CG_DrawFollow( void ) {
	float		x;
	vec4_t		color;
	const char	*name;

	if ( !(cg.snap->ps.pm_flags & PMF_FOLLOW) ) {
		return qfalse;
	}
	color[0] = 1;
	color[1] = 1;
	color[2] = 1;
	color[3] = 1;


	CG_DrawBigString( 320 - CG_DrawStrlen(CG_LocalizedText("following")) * BIGCHAR_WIDTH / 2, CG_ConfigString(CS_BR_STORM)[0] ? 78 : 24, CG_LocalizedText("following"), 1.0F );

	name = cgs.clientinfo[ cg.snap->ps.clientNum ].name;

	x = 0.5 * ( 640 - GIANT_WIDTH * CG_DrawStrlen( name ) );

	CG_DrawStringExt(-1, x, CG_ConfigString(CS_BR_STORM)[0] ? 94 : 40, name, color, qtrue, qtrue, GIANT_WIDTH, GIANT_HEIGHT, 0 );

	return qtrue;
}



/*
=================
CG_DrawAmmoWarning
=================
*/
static void CG_DrawAmmoWarning( void ) {
	const char	*s;
	int			w;

	if ( cg_drawAmmoWarning.integer == 0 ) {
		return;
	}

	if ( !cg.lowAmmoWarning ) {
		return;
	}

	if ( cg.lowAmmoWarning == 2 ) {
	} else {
		s = (char *)CG_LocalizedText("LOW POWER");
	}
	w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH;
	CG_DrawBigString(320 - w / 2, 64, s, 1.0F);
}


#ifdef MISSIONPACK
/*
=================
CG_DrawProxWarning
=================
*/
static void CG_DrawProxWarning( void ) {
	char s [32];
	int			w;
  static int proxTime;
  static int proxCounter;
  static int proxTick;

	if( !(cg.snap->ps.eFlags & EF_TICKING ) ) {
    proxTime = 0;
		return;
	}

  if (proxTime == 0) {
    proxTime = cg.time + 5000;
    proxCounter = 5;
    proxTick = 0;
  }

  if (cg.time > proxTime) {
    proxTick = proxCounter--;
    proxTime = cg.time + 1000;
  }

  if (proxTick != 0) {
    Com_sprintf(s, sizeof(s), CG_LocalizedText("INTERNAL COMBUSTION IN: %i"), proxTick);
  } else {
    Com_sprintf(s, sizeof(s), "%s", CG_LocalizedText("YOU HAVE BEEN MINED"));
  }

	w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH;
	CG_DrawBigStringColor( 320 - w / 2, 64 + BIGCHAR_HEIGHT, s, g_color_table[ColorIndex(COLOR_RED)] );
}
#endif


/*
=================
CG_DrawWarmup
=================
*/
static void CG_DrawWarmup( void ) {
	int			w;
	int			sec;
	int			i;
	float scale;
	clientInfo_t	*ci1, *ci2;
	int			cw;
	const char	*s;

	sec = cg.warmup;
	if ( !sec ) {
		return;
	}

	if ( sec < 0 ) {
		s = CG_LocalizedText("Waiting for players");
		w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH;
		CG_DrawBigString(320 - w / 2, 24, s, 1.0F);
		cg.warmupCount = 0;
		return;
	}

	if (cgs.gametype == GT_TOURNAMENT) {
		// find the two active players
		ci1 = NULL;
		ci2 = NULL;
		for ( i = 0 ; i < cgs.maxclients ; i++ ) {
			if ( cgs.clientinfo[i].infoValid && cgs.clientinfo[i].team == TEAM_FREE ) {
				if ( !ci1 ) {
					ci1 = &cgs.clientinfo[i];
				} else {
					ci2 = &cgs.clientinfo[i];
				}
			}
		}

		if ( ci1 && ci2 ) {
			s = va( "%s vs %s", ci1->name, ci2->name );
			w = CG_DrawStrlen( s );
			if ( w > 640 / GIANT_WIDTH ) {
				cw = 640 / w;
			} else {
				cw = GIANT_WIDTH;
			}
			CG_DrawStringExt(-1, 320 - w * cw/2, 20,s, colorWhite, 
					qfalse, qtrue, cw, (int)(cw * 1.5f), 0 );
		}
	} else {
		if ( cgs.gametype == GT_FFA ) {
			s = "Free For All";
		} else if ( cgs.gametype == GT_STRUGGLE ) {
			s = "Struggle";
		} else if ( cgs.gametype == GT_TEAM ) {
			s = "Team Deathmatch";
		} else if ( cgs.gametype == GT_CTF ) {
			s = "Capture the Flag";
		} else {
			s = "";
		}
		s = CG_LocalizedText(s);
		w = CG_DrawStrlen( s );
		if ( w > 640 / GIANT_WIDTH ) {
			cw = 640 / w;
		} else {
			cw = GIANT_WIDTH;
		}
		CG_DrawStringExt(-1, 320 - w * cw/2, 25,s, colorWhite, 
				qfalse, qtrue, cw, (int)(cw * 1.1f), 0 );
	}

	sec = ( sec - cg.time ) / 1000;
	if ( sec < 0 ) {
		cg.warmup = 0;
		sec = 0;
	}
	s = va( (char *)CG_LocalizedText("Starts in: %i"), sec + 1 );
	if ( sec != cg.warmupCount ) {
		cg.warmupCount = sec;
	}
	scale = 0.45f;
	switch ( cg.warmupCount ) {
	case 0:
		cw = 28;
		scale = 0.54f;
		break;
	case 1:
		cw = 24;
		scale = 0.51f;
		break;
	case 2:
		cw = 20;
		scale = 0.48f;
		break;
	default:
		cw = 16;
		scale = 0.45f;
		break;
	}

#ifdef MISSIONPACK
		w = CG_Text_Width(s, scale, 0);
		CG_Text_Paint(320 - w / 2, 125, scale, colorWhite, s, 0, 0, ITEM_TEXTSTYLE_SHADOWEDMORE);
#else
	w = CG_DrawStrlen( s );
	CG_DrawStringExt(-1, 320 - w * cw/2, 70, s, colorWhite, 
			qfalse, qtrue, cw, (int)(cw * 1.5), 0 );
#endif
}

//==================================================================================
#ifdef MISSIONPACK
/* 
=================
CG_DrawTimedMenus
=================
*/
void CG_DrawTimedMenus() {
	if (cg.voiceTime) {
		int t = cg.time - cg.voiceTime;
		if ( t > 2500 ) {
			Menus_CloseByName("voiceMenu");
			trap_Cvar_Set("cl_conXOffset", "0");
			cg.voiceTime = 0;
		}
	}
}
#endif

/*
=================
CG_AscendantClientTeam

Lee el equipo Ascendant publicado en el configstring del jugador.
=================
*/
static int CG_AscendantClientTeam( int clientNum ) {
	const char *playerInfo;
	const char *teamName;

	if ( clientNum < 0 || clientNum >= cgs.maxclients ) {
		return 0;
	}

	playerInfo = CG_ConfigString( CS_PLAYERS + clientNum );
	teamName = Info_ValueForKey( playerInfo, "ait" );

	if ( !Q_stricmp( teamName, "red" ) ) {
		return 1;
	}
	if ( !Q_stricmp( teamName, "blue" ) ) {
		return 2;
	}
	if ( !Q_stricmp( teamName, "green" ) ) {
		return 3;
	}
	if (!Q_stricmpn(teamName,"team_a",6) && teamName[6]>='a' && teamName[6]<='f' && !teamName[7]) return 30+teamName[6]-'a';
	if ( !Q_stricmpn( teamName, "team_", 5 )
		&& teamName[5] >= 'a' && teamName[5] <= 'z' && !teamName[6] ) {
		return 4 + teamName[5] - 'a';
	}

	return 0;
}


static int CG_AscendantClientScore(
	int clientNum,
	int *ping,
	int *deaths,
	int *assists
) {
	const char *stats;
	int offset;
	int value;
	int digit;
	int field;
	int scoreIndex;
	int statsLength;

	if ( ping ) {
		*ping = 0;
	}
	if ( deaths ) {
		*deaths = 0;
	}
	if ( assists ) {
		*assists = 0;
	}

	/*
	 * Team Rounds publica K/D/A continuamente en CS_ASCENDANT_STATS.
	 * Esta es la fuente autoritativa; el paquete Quake 3 "scores" queda
	 * debajo como respaldo para servidores o demos anteriores.
	 */
	stats = CG_ConfigString( CS_ASCENDANT_STATS );
	statsLength = strlen( stats );
	offset = clientNum * 15;
	if ( clientNum >= 0 && clientNum < MAX_CLIENTS
		&& statsLength % 15 == 0 && statsLength >= offset + 15 ) {
		for ( field = 0; field < 3; field++ ) {
			value = 0;
			for ( digit = 0; digit < 4; digit++ ) {
				char character;

				character = stats[offset + field * 4 + digit];
				value <<= 4;
				if ( character >= '0' && character <= '9' ) {
					value += character - '0';
				} else if ( character >= 'a' && character <= 'f' ) {
					value += character - 'a' + 10;
				} else if ( character >= 'A' && character <= 'F' ) {
					value += character - 'A' + 10;
				} else {
					value = 0;
					break;
				}
			}

			if ( field == 0 ) {
				scoreIndex = value;
			} else if ( field == 1 && deaths ) {
				*deaths = value;
			} else if ( field == 2 && assists ) {
				*assists = value;
			}
		}

		value = 0;
		for ( digit = 0; digit < 3; digit++ ) {
			char character;
			character = stats[offset + 12 + digit];
			value <<= 4;
			if ( character >= '0' && character <= '9' ) value += character - '0';
			else if ( character >= 'a' && character <= 'f' ) value += character - 'a' + 10;
			else if ( character >= 'A' && character <= 'F' ) value += character - 'A' + 10;
		}
		if ( ping ) *ping = value == 0xfff ? -1 : value;
		return scoreIndex;
	}

	for ( scoreIndex = 0; scoreIndex < cg.numScores; scoreIndex++ ) {
		if ( cg.scores[scoreIndex].client == clientNum ) {
			if ( ping ) {
				*ping = cg.scores[scoreIndex].ping;
			}
			if ( deaths ) {
				*deaths = cg.scores[scoreIndex].scoreFlags;
			}
			if ( assists ) {
				*assists = cg.scores[scoreIndex].assistCount;
			}
			return cg.scores[scoreIndex].score;
		}
	}

	return 0;
}


static qboolean CG_AscendantRoundMaskBit(
	const char *roundInfo,
	const char *prefix,
	int clientNum
) {
	char key[8];
	int segment;
	int mask;
	int bit;

	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
		return qfalse;
	}

	segment = clientNum / 16;
	Com_sprintf( key, sizeof( key ), "%s%d", prefix, segment );
	mask = atoi( Info_ValueForKey( roundInfo, key ) );
	bit = 1 << ( clientNum % 16 );

	return ( mask & bit ) ? qtrue : qfalse;
}


/*
=================
CG_DrawAscendantDuoTeamGrid

Private-lobby style team overview for Battle Royale Duos. Teams stay in fixed
A-H positions so players can read the lobby state without interpreting an
individual ranking.
=================
*/
static void CG_DrawAscendantDuoTeamGrid(
	int teamLimit,
	int count,
	const int *clients,
	const int *kills,
	const int *deaths,
	const int *playerTeams,
	const qboolean *playerOut
) {
	int teamClients[8][10];
	int teamPlayerKills[8][10];
	int teamPlayerDeaths[8][10];
	int teamKills[8];
	int teamDeaths[8];
	int teamCount[8];
	int teamAlive[8];
	qboolean teamPlayerOut[8][10];
	vec4_t cardColor;
	vec4_t headerColor;
	vec4_t borderColor;
	vec4_t mutedColor;
	vec4_t aliveColor;
	vec4_t outColor;
	char teamLabel[24];
	char kdText[24];
	char slotText[40];
	const char *statusText;
	clientInfo_t *clientInfo;
	int localTeam;
	int index;
	int team;
	int slot;
	int column;
	int row;
	int x;
	int y;
	int columns;
	int cardWidth;
	int cardHeight;
	int rowHeight;
	int nameScaleX;
	int nameScaleY;

	memset( teamClients, -1, sizeof( teamClients ) );
	memset( teamPlayerKills, 0, sizeof( teamPlayerKills ) );
	memset( teamPlayerDeaths, 0, sizeof( teamPlayerDeaths ) );
	memset( teamKills, 0, sizeof( teamKills ) );
	memset( teamDeaths, 0, sizeof( teamDeaths ) );
	memset( teamCount, 0, sizeof( teamCount ) );
	memset( teamAlive, 0, sizeof( teamAlive ) );
	memset( teamPlayerOut, 0, sizeof( teamPlayerOut ) );

	for ( index = 0; index < count; index++ ) {
		team = playerTeams[index] - 4;
		if ( team < 0 || team >= 8 ) {
			continue;
		}
		slot = teamCount[team];
		if ( slot < 10 ) {
			teamClients[team][slot] = clients[index];
			teamPlayerOut[team][slot] = playerOut[index];
			teamPlayerKills[team][slot] = kills[index];
			teamPlayerDeaths[team][slot] = deaths[index];
		}
		teamCount[team]++;
		teamKills[team] += kills[index];
		teamDeaths[team] += deaths[index];
		if ( !playerOut[index] ) {
			teamAlive[team]++;
		}
	}

	localTeam = -1;
	if ( cg.snap ) {
		localTeam = CG_AscendantClientTeam( cg.snap->ps.clientNum ) - 4;
	}

	cardColor[0] = 0.015f; cardColor[1] = 0.030f;
	cardColor[2] = 0.055f; cardColor[3] = 0.88f;
	mutedColor[0] = 0.42f; mutedColor[1] = 0.48f;
	mutedColor[2] = 0.55f; mutedColor[3] = 1.0f;
	aliveColor[0] = 0.12f; aliveColor[1] = 0.78f;
	aliveColor[2] = 1.0f; aliveColor[3] = 1.0f;
	outColor[0] = 1.0f; outColor[1] = 0.32f;
	outColor[2] = 0.08f; outColor[3] = 1.0f;

	if ( teamLimit < 2 ) teamLimit = 2;
	if ( teamLimit > 8 ) teamLimit = 8;
	columns = teamLimit <= 2 ? 2 : ( teamLimit <= 4 ? 2 : 4 );
	cardWidth = ( 600 - ( columns - 1 ) * 6 ) / columns;
	cardHeight = teamLimit <= 2 ? 340 : 175;
	rowHeight = ( cardHeight - 42 ) / 10;
	nameScaleX = cardWidth >= 250 ? 5 : 4;
	nameScaleY = cardWidth >= 250 ? 8 : 7;
	for ( team = 0; team < teamLimit; team++ ) {
		column = team % columns;
		row = team / columns;
		x = 20 + column * ( cardWidth + 6 );
		y = 78 + row * ( cardHeight + 8 );

		if ( teamCount[team] <= 0 ) {
			headerColor[0] = 0.08f; headerColor[1] = 0.10f;
			headerColor[2] = 0.14f; headerColor[3] = 0.96f;
			borderColor[0] = 0.25f; borderColor[1] = 0.30f;
			borderColor[2] = 0.36f; borderColor[3] = 0.85f;
			statusText = CG_LocalizedText("EMPTY/VACIO");
		} else if ( teamAlive[team] > 0 ) {
			headerColor[0] = 0.02f; headerColor[1] = 0.22f;
			headerColor[2] = 0.36f; headerColor[3] = 0.98f;
			borderColor[0] = 0.05f; borderColor[1] = 0.68f;
			borderColor[2] = 1.0f; borderColor[3] = 0.95f;
			statusText = CG_LocalizedText("ALIVE/VIVO");
		} else {
			headerColor[0] = 0.30f; headerColor[1] = 0.07f;
			headerColor[2] = 0.025f; headerColor[3] = 0.98f;
			borderColor[0] = 0.90f; borderColor[1] = 0.22f;
			borderColor[2] = 0.05f; borderColor[3] = 0.95f;
			statusText = CG_LocalizedText("OUT/FUERA");
		}

		CG_ScorePanel(x,y,cardWidth,cardHeight);
		CG_FillRect( x, y, cardWidth, 20, headerColor );
		CG_DrawRect( x, y, cardWidth, cardHeight, team == localTeam ? 2.0f : 1.0f,
			team == localTeam ? aliveColor : borderColor );

		Com_sprintf( teamLabel, sizeof( teamLabel ), "TEAM %c", 'A' + team );
		CG_DrawStringExt( -1, x + 7, y + 5, teamLabel, colorWhite,
			qtrue, qtrue, 5, 8, 0 );
		CG_DrawStringExt( -1, x + cardWidth - ( cardWidth >= 250 ? 90 : 57 ), y + 5, statusText,
			teamCount[team] <= 0 ? mutedColor
				: teamAlive[team] > 0 ? aliveColor : outColor,
			qtrue, qtrue, cardWidth >= 250 ? 4 : 3, 7, 0 );

		for ( slot = 0; slot < teamCount[team] && slot < 10; slot++ ) {
			if ( teamClients[team][slot] >= 0 ) {
				CG_ScoreRow(teamClients[team][slot],x+4,y+24+slot*rowHeight,cardWidth-8,rowHeight);
				clientInfo = &cgs.clientinfo[teamClients[team][slot]];
				Com_sprintf( slotText, sizeof( slotText ), "%d %s %d/%d",
					slot + 1, clientInfo->name,
					teamPlayerKills[team][slot], teamPlayerDeaths[team][slot] );
				CG_DrawStringExt( -1, x + 8, y + 26 + slot * rowHeight,
					slotText, teamPlayerOut[team][slot] ? mutedColor : colorWhite,
					qfalse, qtrue, nameScaleX, nameScaleY,
					cardWidth >= 250 ? 46 : 32 );
			} else {
				Com_sprintf( slotText, sizeof( slotText ), "%d -", slot + 1 );
				CG_DrawStringExt( -1, x + 8, y + 26 + slot * rowHeight,
					slotText, mutedColor, qtrue, qtrue,
					nameScaleX, nameScaleY, 0 );
			}
		}

		Com_sprintf( kdText, sizeof( kdText ), "TEAM K/D %d/%d",
			teamKills[team], teamDeaths[team] );
		CG_DrawStringExt( -1, x + 8, y + cardHeight - 17, kdText,
			teamCount[team] > 0 ? aliveColor : mutedColor,
			qtrue, qtrue, cardWidth >= 250 ? 5 : 4, 7, 0 );
	}
}


/* Solo Battle Royale uses the same compact card language as Duos, but each
 * fighter owns a card. This makes eliminations and placement readable at a
 * glance instead of looking like a lightly renamed Struggle table. */
static void CG_DrawAscendantSoloGrid(
	int count, const int *clients, const int *kills, const int *deaths,
	const int *pings, const qboolean *playerOut
) {
	vec4_t cardColor = { 0.015f, 0.030f, 0.055f, 0.90f };
	vec4_t aliveColor = { 0.12f, 0.78f, 1.0f, 1.0f };
	vec4_t outColor = { 1.0f, 0.30f, 0.08f, 1.0f };
	vec4_t localBorder = { 1.0f, 0.78f, 0.12f, 1.0f };
	char text[64];
	clientInfo_t *ci;
	int index,column,row,x,y,height,columns;

	columns=count>36?8:count>20?6:4;
	height=count>20?38:59;
	for (index=0;index<count;index++) {
		int width=600/columns-5;
		column = index % columns;
		row = index / columns;
		x = 20+column*(600/columns);
		y = 82+row*(height+6);
		ci = &cgs.clientinfo[clients[index]];
		CG_ScorePanel(x,y,width,height);
		CG_ScoreRow(clients[index],x+1,y+1,width-2,height-2);
		CG_ScorePortrait(clients[index],x+4,y+16,height==38?10:16);
		CG_FillRect( x,y,width,13,
			playerOut[index] ? outColor : aliveColor );
		CG_DrawRect( x,y,width,height,
			cg.snap && clients[index] == cg.snap->ps.clientNum ? 2.0f : 1.0f,
			cg.snap && clients[index] == cg.snap->ps.clientNum
				? localBorder : ( playerOut[index] ? outColor : aliveColor ) );
		Com_sprintf( text, sizeof( text ), "#%d  %s", index + 1,
			playerOut[index] ? CG_LocalizedText("OUT") : CG_LocalizedText("ALIVE") );
		CG_DrawStringExt( -1, x + 5, y + 3, text, colorWhite,
			qtrue, qtrue, 4, 7, 0 );
		CG_DrawStringExt( -1, x+(height==38?15:25),y+(height==38?16:20), ci->name, colorWhite,
			qfalse,qtrue,height==38?4:5,8,height==38?14:18 );
		Com_sprintf( text, sizeof( text ), "K/D %d/%d    PING %s",
			kills[index], deaths[index], pings[index] < 0 ? "BOT" : va( "%d", pings[index] ) );
		CG_DrawStringExt( -1, x+5,y+(height==38?28:42), text,
			playerOut[index] ? outColor : aliveColor,
			qtrue,qtrue,4,7,width/4-1 );
	}
}


/*
=================
CG_DrawAscendantStruggleScoreboard

Clasificacion persistente de Struggle. El servidor conserva K/D durante
toda su ejecucion y lo publica en CS_ASCENDANT_STATS.
=================
*/
static qboolean CG_DrawAscendantStruggleScoreboard( void ) {
	clientInfo_t *clientInfo;
	vec4_t backdrop;
	vec4_t localColor;
	vec4_t accentColor;
	int clients[MAX_CLIENTS];
	int kills[MAX_CLIENTS];
	int deaths[MAX_CLIENTS];
	int pings[MAX_CLIENTS];
	int playerTeams[MAX_CLIENTS];
	qboolean playerOut[MAX_CLIENTS];
	int duoTeamAlive[8];
	int count;
	int clientNum;
	int index;
	int insert;
	int swap;
	int column;
	int row, columns, rowsPerColumn, rowHeight, width;
	int x;
	int y;
	int participantMask;
	const char *battleInfo;
	qboolean battleRoyale;
	qboolean battleRoyaleDuos;
	qboolean powerTournament;
	qboolean battleRoyaleTeams;
	char timeText[64];
	int roundStartTime;
	int roundEndTime;
	int elapsedSeconds;
	int totalSeconds;
	int teamLimit;

	if ( !cg.showScores ) {
		return qfalse;
	}
	battleInfo = CG_ConfigString( CS_ASCENDANT_BATTLE_ROYALE );
	battleRoyale =
		battleInfo[0]
		&& atoi( Info_ValueForKey( battleInfo, "enabled" ) ) != 0;
	battleRoyaleDuos = battleRoyale
		&& atoi( Info_ValueForKey( battleInfo, "duos" ) ) != 0;
	powerTournament = battleRoyale
		&& atoi( Info_ValueForKey( battleInfo, "power" ) ) != 0;
	battleRoyaleTeams = battleRoyaleDuos || powerTournament;
	teamLimit = battleRoyaleDuos ? 8
		: atoi( Info_ValueForKey( battleInfo, "teamcount" ) );
	if ( teamLimit < 2 ) teamLimit = 2;
	if ( teamLimit > 8 ) teamLimit = 8;

	count = 0;
	memset( duoTeamAlive, 0, sizeof( duoTeamAlive ) );
	for ( clientNum = 0; clientNum < cgs.maxclients; clientNum++ ) {
		clientInfo = &cgs.clientinfo[clientNum];
		if ( !clientInfo->infoValid ) {
			continue;
		}
		if ( battleRoyale ) {
			participantMask = atoi( Info_ValueForKey(
				battleInfo,
				va( "p%d", clientNum / 16 )
			) );
			if ( !( participantMask & ( 1 << ( clientNum % 16 ) ) ) ) {
				continue;
			}
		}

		clients[count] = clientNum;
		playerTeams[count] = CG_AscendantClientTeam( clientNum );
		playerOut[count] = battleRoyale
			? CG_AscendantRoundMaskBit( battleInfo, "e", clientNum ) : qfalse;
		if ( battleRoyaleTeams && playerTeams[count] >= 4
			&& playerTeams[count] < 12 && !playerOut[count] ) {
			duoTeamAlive[playerTeams[count] - 4]++;
		}
		kills[count] = CG_AscendantClientScore(
			clientNum, &pings[count], &deaths[count], NULL
		);
		count++;
	}

	/* Kills descendente; a igualdad, menos muertes y luego clientNum. */
	for ( index = 1; index < count; index++ ) {
		insert = index;
		while ( insert > 0 ) {
			if ( kills[insert - 1] > kills[insert] ) {
				break;
			}
			if (
				kills[insert - 1] == kills[insert]
				&& deaths[insert - 1] < deaths[insert]
			) {
				break;
			}
			if (
				kills[insert - 1] == kills[insert]
				&& deaths[insert - 1] == deaths[insert]
				&& clients[insert - 1] < clients[insert]
			) {
				break;
			}

			swap = clients[insert - 1];
			clients[insert - 1] = clients[insert];
			clients[insert] = swap;
			swap = kills[insert - 1];
			kills[insert - 1] = kills[insert];
			kills[insert] = swap;
			swap = deaths[insert - 1];
			deaths[insert - 1] = deaths[insert];
			deaths[insert] = swap;
			swap = pings[insert - 1];
			pings[insert - 1] = pings[insert];
			pings[insert] = swap;
			swap = playerTeams[insert - 1];
			playerTeams[insert - 1] = playerTeams[insert];
			playerTeams[insert] = swap;
			swap = playerOut[insert - 1];
			playerOut[insert - 1] = playerOut[insert];
			playerOut[insert] = swap;
			insert--;
		}
	}

	backdrop[0] = 0.005f;
	backdrop[1] = 0.012f;
	backdrop[2] = 0.025f;
	backdrop[3] = 0.36f;
	CG_FillRect( 0, 0, 640, 480, backdrop );
	if (battleRoyale) CG_ScorePanel(14,22,612,415);
	else CG_ScorePanel(count<=24?108:14,22,count<=24?424:612,(int)Com_Clamp(153,415,90+((count<24?count:count>48?32:24)*(count<=12?22:count>48?10:13))));

	accentColor[0] = 0.20f;
	accentColor[1] = 0.72f;
	accentColor[2] = 1.00f;
	accentColor[3] = 1.00f;
	CG_DrawHudText(320,33,15,555,1,
		powerTournament ? CG_LocalizedText("TOURNAMENT OF POWER")
			: battleRoyaleDuos ? CG_LocalizedText("ASCENDANT BATTLE ROYALE DUOS")
			: battleRoyale ? "ASCENDANT BATTLE ROYALE" : cgs.gametype==GT_TOURNAMENT
			? CG_LocalizedText("TOURNAMENT") : cgs.gametype>=GT_TEAM ? CG_LocalizedText("TEAM")
			: cgs.gametype==GT_STRUGGLE ? "ASCENDANT STRUGGLE" : CG_LocalizedText("FREE FOR ALL"),ascHudInk);
	CG_DrawHudText(320,56,7,530,1,CG_LocalizedText(battleRoyaleTeams?"TEAMS / EQUIPOS - K/D":battleRoyale?"KILLS / DEATHS":"SERVER RANKING"),ascHudCyan);
	if ( battleRoyale ) {
		roundStartTime = atoi( Info_ValueForKey( battleInfo, "start" ) );
		roundEndTime = atoi( Info_ValueForKey( battleInfo, "end" ) );
		if ( roundStartTime > 0 && roundEndTime > roundStartTime ) {
			totalSeconds = ( roundEndTime - roundStartTime ) / 1000;
			elapsedSeconds = cg.time > roundStartTime
				? ( cg.time - roundStartTime ) / 1000 : 0;
			if ( elapsedSeconds > totalSeconds ) elapsedSeconds = totalSeconds;
			Com_sprintf(
				timeText, sizeof( timeText ),
				CG_LocalizedText("TIME / TIEMPO  %02d:%02d / %02d:%02d"),
				elapsedSeconds / 60, elapsedSeconds % 60,
				totalSeconds / 60, totalSeconds % 60
			);
			CG_DrawStringExt(
				-1, ( 640 - CG_DrawStrlen( timeText ) * 5 ) / 2, 68,
				timeText, colorWhite, qtrue, qtrue, 5, 7, 0
			);
		}
	}
	if (battleRoyaleDuos) {
        int last=0,i;
        for(i=0;i<count;i++)if(playerTeams[i]-3>last)last=playerTeams[i]-3;
        if(last>8){
            int t,member;
            for(t=0;t<last && t<32;t++){
                int tx=18+(t%4)*152,ty=76+(t/4)*46;
                int line=0;
                CG_ScorePanel(tx,ty,148,44);
                CG_DrawHudText(tx+5,ty+2,7,136,0,va("%s %d",CG_LocalizedText("TEAM"),t+1),ascHudCyan);
                for(member=0;member<count && line<2;member++)if(playerTeams[member]==t+4){
                    CG_DrawHudText(tx+5,ty+15+line*13,8,138,0,cgs.clientinfo[clients[member]].name,playerOut[member]?ascHudGold:colorWhite);
                    line++;
                }
            }
            return qtrue;
        }
    }
	if ( battleRoyaleTeams ) {
		CG_DrawAscendantDuoTeamGrid(
			teamLimit, count, clients, kills, deaths, playerTeams, playerOut
		);
	
		return qtrue;
	}
	if ( battleRoyale ) {
		if (!count) CG_DrawHudText(320,112,10,460,1,CG_LocalizedText("WAITING FOR PLAYERS"),ascHudInk);
		CG_DrawAscendantSoloGrid(
			count, clients, kills, deaths, pings, playerOut
		);
	
		return qtrue;
	}

	localColor[0] = 0.12f;
	localColor[1] = 0.45f;
	localColor[2] = 0.72f;
	localColor[3] = 0.22f;

	columns=count<=24?1:2;
	width=columns==1?400:288;
	rowsPerColumn=count>48?32:24;
	rowHeight=count<=12?22:count>48?10:13;
	for (column=0;column<columns;column++) {
		x=columns==1?120:column==0?24:328;
		CG_ScorePanel(x,74,width,19);
		CG_DrawHudText(x+7,79,7,20,0,"#",ascHudCyan);
		CG_DrawHudText(x+45,79,7,width-155,0,CG_LocalizedText("SCORE PLAYER"),ascHudInk);
		CG_DrawHudText(x+width-105,79,7,30,0,"KO",ascHudCyan);
		CG_DrawHudText(x+width-72,79,7,40,0,CG_LocalizedText("FALLS"),ascHudInk);
		CG_DrawHudText(x+width-30,79,7,27,0,"PING",ascHudInk);
	}
	for (index=0;index<count;index++) {
		float size=rowHeight>=20?9:7;
		column=index/rowsPerColumn;
		row=index%rowsPerColumn;
		x=columns==1?120:column==0?24:328;
		y=96+row*rowHeight;
		clientNum=clients[index];
		clientInfo=&cgs.clientinfo[clientNum];
		if (cg.snap && clientNum==cg.snap->ps.clientNum)
			CG_FillRect(x,y,width,rowHeight-1,localColor);
		CG_ScoreRow(clientNum,x,y,width,rowHeight-1);
		CG_ScorePortrait(clientNum,x+27,y+1,rowHeight-3);
		CG_DrawHudText(x+7,y+(rowHeight-size)*.5f,size,20,0,va("%d",index+1),ascHudCyan);
		CG_DrawHudText(x+45,y+(rowHeight-size)*.5f,size,width-155,0,clientInfo->name,ascHudInk);
		CG_DrawHudText(x+width-105,y+(rowHeight-size)*.5f,size,30,0,va("%d",kills[index]),ascHudCyan);
		CG_DrawHudText(x+width-72,y+(rowHeight-size)*.5f,size,30,0,va("%d",deaths[index]),ascHudInk);
		CG_DrawHudText(x+width-30,y+(rowHeight-size)*.5f,size,27,0,pings[index]<0?"BOT":va("%d",pings[index]),ascHudInk);
	}
	return qtrue;
}


/*
=================
CG_DrawAscendantScoreboard

Marcador de Team Rounds mostrado mientras se mantiene TAB.
=================
*/
static qboolean CG_DrawAscendantScoreboard( void ) {
	const char *roundInfo;
	const char *teamName;
	const char *stateName;
	clientInfo_t *clientInfo;
	vec4_t backdrop;
	vec4_t teamColor;
	vec4_t stateColor;
	vec4_t localColor;
	vec4_t duelPanel;
	char title[96];
	char winsText[32];
	char rosterText[32];
	char phaseText[96];
	char summaryText[160];
	char scoreText[16];
	char pingText[16];
	int teamWins[4];
	int teamAlive[4];
	int teamTotal[4];
	int teamColumns[4];
	int teamRows[4];
	int roundNumber;
	int roundLimit;
	int countdownUntil;
	int countdownSeconds;
	int roundEndTime;
	int roundSecondsLeft;
	int breakUntil;
	int breakSeconds;
	int winnerTeam;
	int matchWinner;
	int mvpClient;
	int mvpKills;
	int matchMVPClient;
	int matchMVPKills;
	int matchMVPDeaths;
	int matchMVPAssists;
	int finalKiller;
	int finalVictim;
	int clientNum;
	int team;
	int x;
	int y;
	int score;
	int deaths;
	int assists;
	int ping;
	int duelLives[4];
	int teamCount;
	int sortedClients[MAX_CLIENTS];
	int sortedCount;
	int sortIndex;
	int previousClient;
	int candidateKills;
	int previousKills;
	int candidateDeaths;
	int previousDeaths;
	qboolean duelMode;
	qboolean participant;
	qboolean eliminated;

	if ( !cg.showScores ) {
		return qfalse;
	}

	roundInfo = CG_ConfigString( CS_ASCENDANT_ROUNDS );

	if (
		!roundInfo[0]
		|| atoi( Info_ValueForKey( roundInfo, "active" ) ) == 0
	) {
		return CG_DrawAscendantStruggleScoreboard();
	}

	teamWins[1] = atoi( Info_ValueForKey( roundInfo, "red" ) );
	teamWins[2] = atoi( Info_ValueForKey( roundInfo, "blue" ) );
	teamWins[3] = atoi( Info_ValueForKey( roundInfo, "green" ) );
	duelMode = atoi( Info_ValueForKey( roundInfo, "duel" ) ) ? qtrue : qfalse;
	teamCount = duelMode ? 2 : 3;
	duelLives[1] = atoi( Info_ValueForKey( roundInfo, "lr" ) );
	duelLives[2] = atoi( Info_ValueForKey( roundInfo, "lb" ) );
	roundNumber = atoi( Info_ValueForKey( roundInfo, "round" ) );
	roundLimit = atoi( Info_ValueForKey( roundInfo, "limit" ) );
	countdownUntil = atoi( Info_ValueForKey( roundInfo, "start" ) );
	roundEndTime = atoi( Info_ValueForKey( roundInfo, "end" ) );
	breakUntil = atoi( Info_ValueForKey( roundInfo, "break" ) );
	winnerTeam = atoi( Info_ValueForKey( roundInfo, "winner" ) );
	matchWinner = atoi( Info_ValueForKey( roundInfo, "match" ) );
	mvpClient = atoi( Info_ValueForKey( roundInfo, "mvp" ) );
	mvpKills = atoi( Info_ValueForKey( roundInfo, "mvpk" ) );
	matchMVPClient = atoi( Info_ValueForKey( roundInfo, "mmvp" ) );
	matchMVPKills = atoi( Info_ValueForKey( roundInfo, "mmk" ) );
	matchMVPDeaths = atoi( Info_ValueForKey( roundInfo, "mmd" ) );
	matchMVPAssists = atoi( Info_ValueForKey( roundInfo, "mma" ) );
	finalKiller = atoi( Info_ValueForKey( roundInfo, "fk" ) );
	finalVictim = atoi( Info_ValueForKey( roundInfo, "fv" ) );

	teamColumns[1] = duelMode ? 42 : 25;
	teamColumns[2] = duelMode ? 330 : 225;
	teamColumns[3] = 425;
	teamRows[1] = 0;
	teamRows[2] = 0;
	teamRows[3] = 0;
	teamAlive[1] = teamAlive[2] = teamAlive[3] = 0;
	teamTotal[1] = teamTotal[2] = teamTotal[3] = 0;

	/* Contar el plantel real de esta ronda antes de dibujar cabeceras. */
	for ( clientNum = 0; clientNum < cgs.maxclients; clientNum++ ) {
		clientInfo = &cgs.clientinfo[clientNum];
		if ( !clientInfo->infoValid ) {
			continue;
		}

		team = CG_AscendantClientTeam( clientNum );
		if ( team < 1 || team > teamCount ) {
			continue;
		}

		participant = CG_AscendantRoundMaskBit(
			roundInfo, "p", clientNum
		);
		eliminated = CG_AscendantRoundMaskBit(
			roundInfo, "e", clientNum
		);
		if ( participant ) {
			teamTotal[team]++;
			if ( !eliminated ) {
				teamAlive[team]++;
			}
		}
	}

	backdrop[0] = 0.005f;
	backdrop[1] = 0.012f;
	backdrop[2] = 0.025f;
	backdrop[3] = 0.36f;
	CG_FillRect( 0, 0, 640, 480, backdrop );
	CG_ScorePanel(14,22,612,415);
	for (team=1;team<=teamCount;team++)
		CG_ScorePanel(teamColumns[team]-9,80,duelMode?278:193,350);
	if ( duelMode ) {
		duelPanel[0] = 0.16f;
		duelPanel[1] = 0.025f;
		duelPanel[2] = 0.025f;
		duelPanel[3] = 0.48f;
		CG_FillRect( 34, 80, 275, 350, duelPanel );
		duelPanel[0] = 0.02f;
		duelPanel[1] = 0.055f;
		duelPanel[2] = 0.18f;
		CG_FillRect( 325, 80, 275, 350, duelPanel );
	}

	Com_sprintf(
		title,
		sizeof( title ),
		duelMode ? CG_LocalizedText("ASCENDANT TEAM DUEL   ROUND %02d   FIRST TO %d")
			: CG_LocalizedText("ASCENDANT TEAM ROUNDS   ROUND %02d   FIRST TO %d"),
		roundNumber,
		roundLimit
	);
	CG_DrawHudText(320,34,12,550,1,title,ascHudInk);

	phaseText[0] = '\0';
	countdownSeconds = ( countdownUntil - cg.time + 999 ) / 1000;
	breakSeconds = ( breakUntil - cg.time + 999 ) / 1000;
	if ( breakSeconds < 0 ) {
		breakSeconds = 0;
	}
	if ( matchWinner >= 1 && matchWinner <= 3 ) {
		Com_sprintf(
			phaseText, sizeof( phaseText ),
			CG_LocalizedText("PUBLIC CHAT  %02d   MATCH WON BY %s TEAM"),
			breakSeconds,
			CG_LocalizedText(matchWinner == 1 ? "RED" :
			( matchWinner == 2 ? "BLUE" : "GREEN" ))
		);
	} else if ( winnerTeam >= 1 && winnerTeam <= 3 ) {
		Com_sprintf(
			phaseText, sizeof( phaseText ),
			CG_LocalizedText("ROUND BREAK  %02d   WON BY %s TEAM"),
			breakSeconds,
			CG_LocalizedText(winnerTeam == 1 ? "RED" :
			( winnerTeam == 2 ? "BLUE" : "GREEN" ))
		);
	} else if ( countdownSeconds > 0 ) {
		Com_sprintf(
			phaseText, sizeof( phaseText ), CG_LocalizedText("PREPARING  %d"),
			countdownSeconds
		);
	} else {
		roundSecondsLeft = ( roundEndTime - cg.time + 999 ) / 1000;
		if ( roundSecondsLeft < 0 ) {
			roundSecondsLeft = 0;
		}
		Com_sprintf(
			phaseText, sizeof( phaseText ), CG_LocalizedText("ROUND LIVE  %02d:%02d"),
			roundSecondsLeft / 60,
			roundSecondsLeft % 60
		);
	}
	CG_DrawStringExt(
		-1, 320 - CG_DrawStrlen( phaseText ) * 3, 55,
		phaseText, colorWhite, qtrue, qtrue, 6, 8, 0
	);

	summaryText[0] = '\0';
	if (
		matchWinner >= 1
		&& matchMVPClient >= 0
		&& matchMVPClient < cgs.maxclients
		&& cgs.clientinfo[matchMVPClient].infoValid
	) {
		Com_sprintf(
			summaryText,
			sizeof( summaryText ),
			CG_LocalizedText("MATCH MVP  %s   %d/%d/%d  K/D/A"),
			cgs.clientinfo[matchMVPClient].name,
			matchMVPKills,
			matchMVPDeaths,
			matchMVPAssists
		);
	} else if (
		( winnerTeam >= 1 || matchWinner >= 1 )
		&& mvpClient >= 0
		&& mvpClient < cgs.maxclients
		&& cgs.clientinfo[mvpClient].infoValid
	) {
		if (
			finalKiller >= 0
			&& finalKiller < cgs.maxclients
			&& finalVictim >= 0
			&& finalVictim < cgs.maxclients
			&& cgs.clientinfo[finalKiller].infoValid
			&& cgs.clientinfo[finalVictim].infoValid
		) {
			Com_sprintf(
				summaryText,
				sizeof( summaryText ),
				CG_LocalizedText("MVP  %s  %d KILLS   |   FINAL K.O.  %s > %s"),
				cgs.clientinfo[mvpClient].name,
				mvpKills,
				cgs.clientinfo[finalKiller].name,
				cgs.clientinfo[finalVictim].name
			);
		} else {
			Com_sprintf(
				summaryText,
				sizeof( summaryText ),
				CG_LocalizedText("MVP  %s  %d KILLS"),
				cgs.clientinfo[mvpClient].name,
				mvpKills
			);
		}

	}

	if ( summaryText[0] ) {
		CG_DrawStringExt(
			-1, 320 - CG_DrawStrlen( summaryText ) * 2, 68,
			summaryText, colorWhite, qtrue, qtrue, 4, 6, 0
		);
	}

	for ( team = 1; team <= teamCount; team++ ) {
		x = teamColumns[team];
		if ( team == 1 ) {
			teamName = CG_LocalizedText("RED TEAM");
			teamColor[0] = 1.00f;
			teamColor[1] = 0.18f;
			teamColor[2] = 0.14f;
		} else if ( team == 2 ) {
			teamName = CG_LocalizedText("BLUE TEAM");
			teamColor[0] = 0.18f;
			teamColor[1] = 0.52f;
			teamColor[2] = 1.00f;
		} else {
			teamName = CG_LocalizedText("GREEN TEAM");
			teamColor[0] = 0.18f;
			teamColor[1] = 1.00f;
			teamColor[2] = 0.30f;
		}
		teamColor[3] = 1.00f;

		CG_DrawStringExt(
			-1, x, 82, teamName, teamColor,
			qtrue, qtrue, 10, 14, 0
		);
		if ( duelMode ) {
			Com_sprintf( winsText, sizeof( winsText ),
				CG_LocalizedText("LIVES %d   WINS %d"), duelLives[team], teamWins[team] );
		} else {
			Com_sprintf( winsText, sizeof( winsText ),
				CG_LocalizedText("WINS %d"), teamWins[team] );
		}
		CG_DrawStringExt(
			-1, x + ( duelMode ? 134 : 128 ), 85, winsText, colorWhite,
			qtrue, qtrue, 6, 8, 0
		);
		Com_sprintf(
			rosterText, sizeof( rosterText ), CG_LocalizedText("ALIVE %d/%d"),
			teamAlive[team], teamTotal[team]
		);
		CG_DrawStringExt(
			-1, x, 96, rosterText, teamColor,
			qtrue, qtrue, 5, 7, 0
		);
		CG_FillRect( x, 106, duelMode ? 265 : 180, 2, teamColor );
		CG_DrawStringExt(
			-1, x, 114, CG_LocalizedText("NAME"), colorWhite,
			qtrue, qtrue, 6, 8, 0
		);
		CG_DrawStringExt(
			-1, x + ( duelMode ? 139 : 88 ), 114, CG_LocalizedText("STATE"), colorWhite,
			qtrue, qtrue, 4, 7, 0
		);
		CG_DrawStringExt(
			-1, x + ( duelMode ? 181 : 116 ), 114, "K/D/A", colorWhite,
			qtrue, qtrue, 4, 7, 0
		);
		CG_DrawStringExt(
			-1, x + ( duelMode ? 230 : 158 ), 114, "PING", colorWhite,
			qtrue, qtrue, 4, 7, 0
		);
	}

	localColor[0] = 0.12f;
	localColor[1] = 0.45f;
	localColor[2] = 0.72f;
	localColor[3] = 0.20f;

	sortedCount = 0;
	for ( clientNum = 0; clientNum < cgs.maxclients; clientNum++ ) {
		if ( !cgs.clientinfo[clientNum].infoValid ) continue;
		candidateKills = CG_AscendantClientScore(
			clientNum, NULL, &candidateDeaths, NULL );
		for ( sortIndex = 0; sortIndex < sortedCount; sortIndex++ ) {
			previousClient = sortedClients[sortIndex];
			previousKills = CG_AscendantClientScore(
				previousClient, NULL, &previousDeaths, NULL );
			if ( candidateKills > previousKills
				|| ( candidateKills == previousKills
					&& candidateDeaths < previousDeaths ) ) break;
		}
		if ( sortIndex < sortedCount ) {
			memmove( &sortedClients[sortIndex + 1],
				&sortedClients[sortIndex],
				( sortedCount - sortIndex ) * sizeof( sortedClients[0] ) );
		}
		sortedClients[sortIndex] = clientNum;
		sortedCount++;
	}
	for ( sortIndex = 0; sortIndex < sortedCount; sortIndex++ ) {
		clientNum = sortedClients[sortIndex];
		clientInfo = &cgs.clientinfo[clientNum];
		if ( !clientInfo->infoValid ) {
			continue;
		}

		team = CG_AscendantClientTeam( clientNum );
		if ( team < 1 || team > teamCount || teamRows[team] >= 16 ) {
			continue;
		}

		x = teamColumns[team];
		y = 131 + teamRows[team] * 18;
		teamRows[team]++;

		if ( clientNum == cg.snap->ps.clientNum ) {
			CG_FillRect( x - 3, y - 2, duelMode ? 269 : 184, 15, localColor );
		}
		CG_ScoreRow(clientNum,x-3,y-2,duelMode?269:184,16);
		CG_ScorePortrait(clientNum,x,y-1,11);

		participant = CG_AscendantRoundMaskBit(
			roundInfo, "p", clientNum
		);
		eliminated = CG_AscendantRoundMaskBit(
			roundInfo, "e", clientNum
		);
		if ( eliminated ) {
			stateName = duelMode && duelLives[team] > 0
				? CG_LocalizedText("RESPAWN") : CG_LocalizedText("OUT");
			stateColor[0] = 1.00f;
			stateColor[1] = 0.28f;
			stateColor[2] = 0.22f;
		} else if ( participant ) {
			stateName = CG_LocalizedText("ALIVE");
			stateColor[0] = 0.30f;
			stateColor[1] = 1.00f;
			stateColor[2] = 0.42f;
		} else {
			stateName = CG_LocalizedText("WAIT");
			stateColor[0] = 1.00f;
			stateColor[1] = 0.78f;
			stateColor[2] = 0.24f;
		}
		stateColor[3] = 1.00f;

		score = CG_AscendantClientScore(
			clientNum,
			&ping,
			&deaths,
			&assists
		);
		Com_sprintf(
			scoreText,
			sizeof( scoreText ),
			"%d/%d/%d",
			score,
			deaths,
			assists
		);
		if ( ping < 0 ) {
			Q_strncpyz( pingText, "BOT", sizeof( pingText ) );
		} else {
			Com_sprintf( pingText, sizeof( pingText ), "%d", ping );
		}

		CG_DrawStringExt(
			-1, x+12, y, clientInfo->name, colorWhite,
			qfalse, qtrue, 6, 8, duelMode ? 19 : 12
		);
		CG_DrawStringExt(
			-1, x + ( duelMode ? 139 : 88 ), y, stateName, stateColor,
			qtrue, qtrue, 4, 7, 0
		);
		CG_DrawStringExt(
			-1, x + ( duelMode ? 181 : 116 ), y, scoreText, colorWhite,
			qtrue, qtrue, 4, 7, 0
		);
		CG_DrawStringExt(
			-1, x + ( duelMode ? 230 : 158 ), y, pingText, colorWhite,
			qtrue, qtrue, 4, 7, 0
		);
	}



	return qtrue;
}

#include "cg_tournament_hud.inc"

/*
=================
CG_Draw2D
=================
*/
static void CG_DrawCameraIndicator( void ) {
	static const char *names[] = {
		"FIRST PERSON", "NORMAL CAMERA", "CINEMATIC 1",
		"CINEMATIC 2", "FREE / DRONE", "PHOTO MODE"
	};
	vec4_t panel = { 0.015f, 0.035f, 0.08f, 0.8f };
	vec4_t accent = { 0.0f, 0.78f, 1.0f, 1.0f };
	int mode;
	int elapsed;
	float alpha;
	if ( !cg.ascendantCameraLabelInitialized || !cg_cameraIndicator.integer ) return;
	mode = cg.ascendantCameraLabelMode;
	if (mode<0 || mode>5 || cg.time<cg.ascendantCameraLabelTime) return;
	elapsed = cg.time - cg.ascendantCameraLabelTime;
	if ( elapsed >= 1600 ) return;
	alpha = elapsed <= 1050 ? 1.0f : (1600-elapsed)/550.0f;
	panel[3] *= alpha;
	accent[3] *= alpha;
	/* Below the tier selector and between the status and technique HUDs. */
	CG_FillRect(266, 450, 108, 12, panel);
	CG_FillRect(266, 461, 108, 1, accent);
	CG_DrawHudText(320, 453, 6, 101, 1, CG_LocalizedText(names[mode]), accent);
}

static void CG_DrawAllyIndicators(void) {
	int i,team,other,row;
	float x,y;
	vec3_t point,delta;
	vec4_t blue={0.05f,0.65f,1.0f,1.0f};
	trace_t trace;
	centity_t *cent;
	if(!cg.snap || CG_IsSpectating() || cg.showScores
		|| cg.snap->ps.bitFlags & (isDead | isUnconcious)
		|| (!cg_allyArrow.integer && !cg_allyNames.integer)) return;
	team=CG_AscendantClientTeam(cg.snap->ps.clientNum);
	if(team<=0 && cgs.gametype>=GT_TEAM) team=cg.snap->ps.persistant[PERS_TEAM]+20;
	if(team<=0) return;
	for(i=0;i<cgs.maxclients;i++) {
		if(i==cg.snap->ps.clientNum || !cgs.clientinfo[i].infoValid
			|| cgs.clientinfo[i].team==TEAM_SPECTATOR) continue;
		if(SKY_RIDING(&cg.snap->ps) && cg.seatedRider[i]==SKY_INDEX(&cg.snap->ps)+2)continue;
		other=CG_AscendantClientTeam(i);
		if(other<=0 && cgs.gametype>=GT_TEAM) other=cgs.clientinfo[i].team+20;
		if(other!=team) continue;
		cent=&cg_entities[i];
		if(!cent->currentValid || cent->currentState.eType!=ET_PLAYER
			|| cent->currentState.playerBitFlags & (isDead | isUnconcious)) continue;
		VectorCopy(cent->lerpOrigin,point);point[2]+=64;
		VectorSubtract(point,cg.refdef.vieworg,delta);
		if(VectorLength(delta)>15000) continue;
		CG_Trace(&trace,cg.refdef.vieworg,NULL,NULL,point,cg.snap->ps.clientNum,MASK_SOLID);
		if(trace.fraction<1.0f) continue;
		if(!CG_WorldCoordToScreenCoordFloat(point,&x,&y) || x<40 || x>600 || y<30 || y>450) continue;
		if(cg_allyArrow.integer) for(row=0;row<7;row++) CG_FillRect(x-7+row,y+row,14-row*2,1,blue);
		if(cg_allyNames.integer) {
			char name[25];
			Q_strncpyz(name,cgs.clientinfo[i].name,sizeof(name));Q_CleanStr(name);
			CG_DrawStringExt(7,x-CG_DrawStrlen(name)*7/2,y-16,name,colorWhite,qtrue,qtrue,7,14,0);
		}
	}
}

static void CG_DrawUltimateGrip(void) {
	static const vec4_t panel={.01f,.04f,.09f,.90f};
	int i;
	if (cg.showScores || CG_IsSpectating() || cg.predictedPlayerState.timers[tmParryPose]>=-250) return;
	for (i=0;i<cg.snap->numEntities;i++) {
		const entityState_t *power=&cg.snap->entities[i];
		int holders=(int)power->dashDir[2];
		int client=cg.predictedPlayerState.clientNum+1;
		if (power->eType!=ET_MISSILE || power->time2!=ASC_HELD_POWER_VISUAL_TAG
			|| holders<1 || holders>3 || (power->generic1!=client
			&& power->otherEntityNum!=client && power->otherEntityNum2!=client)) continue;
		CG_FillRect(222,392,196,23,panel);
		CG_FillRect(222,414,196,1,power->time ? ascHudGold : ascHudCyan);
		CG_DrawHudText(320,399,10,181,1,power->time ? CG_LocalizedText("POWER READY TO RETURN")
			: va("%s  %d/3",CG_LocalizedText("HOLDING POWER"),holders),ascHudInk);
		return;
	}
}


void CG_DrawProfileNotice(void (*drawText)(float,float,float,float,int,const char *,const float *));

#include "cg_brstorm.inc"

static void CG_DrawMapCoordinates(void) {
	const float *origin=cg.predictedPlayerState.origin;
    ascHudLayout_t layout=CG_CompactLayout(0);
    float x=layout.radar.x+layout.radar.w*.5f;
    float y=layout.radar.y+layout.radar.h+3*layout.scale;
    float h=9*layout.scale, w=layout.radar.w;
    char text[72];
    int i;
    static const int outline[4][2]={{-1,0},{1,0},{0,-1},{0,1}};
    Com_sprintf(text,sizeof(text),"X %d  Y %d  Z %d",
        (int)floor(origin[0]),(int)floor(origin[1]),(int)floor(origin[2]));
    for(i=0;i<4;i++)
        CH_Text(x+outline[i][0],y+outline[i][1],h,w,1,text,colorBlack);
    CH_Text(x,y,h,w,1,text,colorWhite);
}

static entityState_t *CG_HullFor(const playerState_t *ps){
    int i,seat=ps->stats[stVehicleType];
    if(!cg.snap || (!AIR_RIDING(ps) && !ps->lockedTarget))return NULL;
    for(i=0;i<cg.snap->numEntities;i++){
        entityState_t *s=&cg.snap->entities[i];
        if(s->eType!=ET_GENERAL || (s->time2!=SHUTTLE_MODEL && s->time2!=POD_MODEL && s->time2!=SKY_MODEL) || s->angles2[1]<=0)continue;
        if(AIR_RIDING(ps)){
            if(SKY_RIDING(ps)){
                if(s->time2==SKY_MODEL && s->otherEntityNum==SKY_INDEX(ps))return s;
                continue;
            }
            if(s->time2!=(POD_RIDING(ps)?POD_MODEL:SHUTTLE_MODEL))continue;
            if(s->otherEntityNum==seat-(POD_RIDING(ps)?POD_SEAT:(seat>=SHUTTLE_HELM?SHUTTLE_HELM:SHUTTLE_SEAT)))return s;
        }else if(s->otherEntityNum2==ps->lockedTarget)return s;
    }
    return NULL;
}

static void CG_DrawHull(const entityState_t *s){
    float hp=Com_Clamp(0,100,s->angles2[1]);
    vec4_t panel={.01f,.04f,.09f,.83f},cold={.1f,.85f,1,1},hot={1,.37f,.12f,1};
    CG_FillRect(12,12,144,25,panel);
    CG_DrawStringExt(6,18,15,va("%s   %d%%",CG_LocalizedText("HULL"),(int)hp),
                     colorWhite,qtrue,qtrue,6,10,0);
    CG_FillRect(18,28,132,4,colorBlack);
    CG_FillRect(18,28,1.32f*hp,4,hp<30?hot:cold);
}

/* Match the standing player scale (approximately 32 world units/m). */
static void CG_VehicleSpeed(void) {
    playerState_t *ps=&cg.predictedPlayerState;
    float speed;
    char label[32];
    if(AIR_RIDING(ps) && ps->stats[stVehicleType]>=SHUTTLE_HELM)
        speed=cg.shuttleSpeed;
    else if(ps->pm_flags&PMF_CAPSULE)speed=abs(ps->stats[stVehicleSpeed]);
    else return;
    Com_sprintf(label,sizeof(label),"%d km/h",(int)(speed*.1125f+.5f));
    CG_DrawStringExt(6,320-4*strlen(label),365,label,colorWhite,qtrue,qtrue,8,12,0);
}

static void CG_Draw2D( void ) {
	char previewMode[8],developerMode[8],cheatsMode[8];
	static qboolean hudEntryMeasured;
	int hudBegin, hudStatus, hudRadar, hudMode;
	qboolean measureHud;
	trap_Cvar_VariableStringBuffer("cg_pursuitHudPreview",previewMode,sizeof(previewMode));
	trap_Cvar_VariableStringBuffer("developer",developerMode,sizeof(developerMode));
	trap_Cvar_VariableStringBuffer("sv_cheats",cheatsMode,sizeof(cheatsMode));
	measureHud=!hudEntryMeasured && atoi(developerMode);
	hudBegin=measureHud ? trap_Milliseconds() : 0;
	hudStatus=hudRadar=hudMode=hudBegin;
	/* Opt-in developer artwork preview; copies state and never changes gameplay. */
	if(cg.snap&&atoi(developerMode)&&atoi(cheatsMode)&&atoi(previewMode)){
		playerState_t preview;preview=cg.snap->ps;
		preview.stats[stSoarPursuitTime]=2400;preview.stats[stSoarPursuitTarget]=cg.predictedPlayerState.clientNum+1;
		CG_DrawPursuitOnlyHUD(&preview);return;
	}
    if(cg.snap && cg_draw2D.integer && AIR_RIDING(&cg.predictedPlayerState)){
        entityState_t *hull=CG_HullFor(&cg.predictedPlayerState);
        if(hull)CG_DrawHull(hull);
    }
    if(cg.snap && cg_draw2D.integer)CG_VehicleSpeed();
	/* Recover roster cache after reconnect/restart. Configstrings are the
	 * authority for membership, not whether a score reply has arrived. */
	if ( cg.showScores && ( cg.ascendantRosterRefreshTime == 0
		|| cg.time < cg.ascendantRosterRefreshTime
		|| cg.time - cg.ascendantRosterRefreshTime >= 1000 ) ) {
		int client;
		cg.ascendantRosterRefreshTime = cg.time;
		trap_GetGameState( &cgs.gameState );
		for ( client = 0; client < MAX_CLIENTS; client++ ) {
			if ( CG_ConfigString( CS_PLAYERS + client )[0]
				&& !cgs.clientinfo[client].infoValid ) CG_NewClientInfo( client );
		}
	}
	if ( cg.showScores && ( cg.scoresRequestTime == 0
		|| cg.time < cg.scoresRequestTime
		|| cg.time - cg.scoresRequestTime >= 2000 ) ) {
		cg.scoresRequestTime = cg.time;
		trap_SendClientCommand( "score" );
	}
	// if we are taking a levelshot for the menu, don't draw anything
	if ( cg.levelShot ) {
		return;
	}
	/* Photo orbit leaves the in-game HUD out of screenshots; the UI menu and
	 * console are drawn separately, so they remain available to turn it off. */
	if ( CG_PhotoCameraActive() ) {
		if ( cg_draw2D.integer ) CG_DrawCameraIndicator();
		return;
	}
	if ( cg_draw2D.integer == 0 ) {
		return;
	}
	if ( cg.snap->ps.pm_type == PM_INTERMISSION && !cg.showScores ) {
		return;
	}
	CG_DrawCameraIndicator();
	if(BG_TournamentIsKnockedOut(&cg.predictedPlayerState)
		&& cg.predictedPlayerState.powerLevel[plKiGrabOwner]<=0) {
		char key[32],hint[192];vec4_t panel={0.005f,0.025f,0.06f,0.75f};
		trap_Cvar_VariableStringBuffer("in_hintExplore",key,sizeof(key));
		Com_sprintf(hint,sizeof(hint),CG_LocalizedText(CG_KOExploring()?"%s: RETURN TO BODY | CHAT AVAILABLE":"%s: EXPLORE | CHAT AVAILABLE"),CG_LocalizedText(key[0]?key:"--"));
		CG_FillRect(140,397,360,22,panel);
		CG_DrawHudText(320,403,10,342,1,hint,colorWhite);
	}
	scorePicker.count=0;
	scorePicker.selectedValid=qfalse;
	if ( CG_DrawTournamentBracket() ) { CG_ScorePickerFooter(); return; }
	CG_DrawUltimateGrip();
	if ( CG_DrawAscendantScoreboard() ) {
		CG_ScorePickerFooter();
		return;
	}
	if (measureHud) hudMode=trap_Milliseconds();
	if ( cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR ) {
		CG_DrawSpectator();
		CG_DrawCrosshair();
		CG_DrawCrosshairNames();
		CG_DrawRadar();
	} else {
		// don't draw any status if dead or the scoreboard is being explicitly shown
		if (!(cg.snap->ps.timers[tmTransform] > 1) && !(cg.snap->ps.powerups[PW_STATE] < 0)){
		

			playerState_t	*ps;
			clientInfo_t *ci;
			ci = &cgs.clientinfo[cg.snap->ps.clientNum];
			ps = &cg.snap->ps;
			CG_DrawStatusBar();
			if (measureHud) hudStatus=trap_Milliseconds();
			CG_DrawTierSelection();
			CG_DrawAmmoWarning();  
			CG_DrawCrosshair();
			CG_DrawCrosshairNames();
			CG_DrawRadar();
			if (measureHud) hudRadar=trap_Milliseconds();
			if (!BG_ZCounterRole(ps) && ps->stats[stSoarPursuitTime]<=0) CG_DrawWeaponSelect();
		}
		if ( cgs.gametype >= GT_TEAM ) {
			CG_DrawTeamInfo();
		}
	}
	if (measureHud && hudStatus>=hudMode) {
		CG_Printf("Match HUD: mode %d ms, status %d ms, radar/aim %d ms, carousel %d ms\n",
			hudMode-hudBegin,hudStatus-hudMode,hudRadar-hudStatus,trap_Milliseconds()-hudRadar);
		hudEntryMeasured=qtrue;
	}
	CG_DrawVote();
	CG_DrawAllyIndicators();
	CG_DrawTopNotice();
	CG_DrawAscendantKillFeed();
	CG_DrawTeamVote();
	CG_DrawUpperRight();
	CG_DrawLowerRight();
	CG_BRStormHUD();
	if (cg_mapCoordinates.integer) CG_DrawMapCoordinates();
	if (!CG_TourneyInfo() && !CG_DrawFollow()){
		CG_DrawWarmup();
	}
}



void CG_DrawScreenFlash ( void ) {
	float		*color;
	vec4_t		white = {1.0f,1.0f,1.0f,0.5f};
	vec4_t		black = {0.0f,0.0f,0.0f,0.5f};

	color = CG_FadeColor( cg.screenFlashTime, cg.screenFlastTimeTotal, cg.screenFlashFadeTime );

	if ( !color ) {
		return;
	}

	if ( cg.snap->ps.timers[tmBlind] > 0 ){

		trap_R_SetColor( color );

		white[3] = color[3] * cg.screenFlashFadeAmount * 0.5f;
		CG_DrawRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_WIDTH*SCREEN_HEIGHT, white);

		trap_R_SetColor( NULL );

	}
}

/*
=====================
CG_DrawActive

Perform all drawing needed to completely fill the screen
=====================
*/
#include "cg_camera_settings_preview.inc"
#include "cg_weather.inc"

void CG_DrawActive( stereoFrame_t stereoView ) {
	vec4_t		water = {0.25f,0.5f,1.0f,0.1f};
	vec4_t		slime = {0.25f,1.0f,0.25f,0.1f};
	vec4_t		lava = {1.0f,0.5f,0.0f,0.1f};
		int			contents;
	static qboolean entryDrawLogged;
	int worldStart=0, hudStart=0, before2d=0, after2d=0;
	char developer[8];
	// optionally draw the info screen instead
	if ( !cg.snap || cg_loadingPreview.integer ) {
		CG_DrawInformation();
		return;
	}
	// clear around the rendered view if sized down
	CG_TileClear();

#if MAPLENSFLARES	// JUHOX: add lens flare editor cursor
	if (
		cgs.editMode == EM_mlf &&
		!(
			cg.lfEditor.moversStopped &&
			cg.lfEditor.selectedMover
		)
	) {
		CG_AddLFEditorCursor();
	}
#endif

	CG_MotionBlur();

	// draw 3D view
	if(CG_CameraSettingsPreviewActive()) {
		CG_DrawCameraSettingsPreview();CG_LoadDeferredPlayers();return;
	}
	if (!entryDrawLogged) {
		trap_Cvar_VariableStringBuffer("developer",developer,sizeof(developer));
		if (atoi(developer)) worldStart=trap_Milliseconds();
	}
	{
		char fog[8];
		contents = CG_PointContents(cg.refdef.vieworg,-1);
		trap_Cvar_VariableStringBuffer("cg_distanceFog",fog,sizeof(fog));
		if (contents & CONTENTS_WATER) trap_R_AddFogToScene(0,5000,0,0,0,1,2,2);
		else if (contents & CONTENTS_SLIME) trap_R_AddFogToScene(0,3000,.5f,.5f,.5f,1,2,2);
		else if (contents & CONTENTS_LAVA) trap_R_AddFogToScene(0,2000,1,1,1,1,2,2);
		else if (atoi(fog)>0) {
			int setting=atoi(fog);
			float end=setting==2?98304.0f:(setting==3?30720.0f:55296.0f);
			trap_R_AddFogToScene(end*0.18f,end,0.46f,0.68f,0.84f,1,2,2);
		}
		else trap_R_AddFogToScene(0,0,0,0,0,0,2,2);
		CG_BRCloud();
		CG_DrawRain(contents);
		CG_DrawClashPulse();
		trap_R_RenderScene(&cg.refdef);
	}
	if (worldStart) hudStart=trap_Milliseconds();

#if MAPLENSFLARES	// JUHOX: mark selected mover for lens flare editor
	if (
		cgs.editMode == EM_mlf &&
		cg.lfEditor.moversStopped &&
		cg.lfEditor.selectedMover
	) {
		static const vec4_t darkening = { 0.2, 0, 0, 0.7 };

		CG_FillRect(0, 0, 640, 480, darkening);
		trap_R_ClearScene();
		CG_Mover(cg.lfEditor.selectedMover);
		CG_AddLFEditorCursor();
		cg.refdef.rdflags |= RDF_NOWORLDMODEL;
		trap_R_RenderScene(&cg.refdef);
	}
#endif
	// draw screen tinting and flashing

	contents = CG_PointContents( cg.refdef.vieworg, -1 );

	if ( contents & CONTENTS_WATER ){
		float phase = cg.time / 1000.0 * 0.2f * M_PI * 2;
		water[3] = 0.1f + (0.02f*sin( phase ));
		CG_DrawRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_WIDTH*SCREEN_HEIGHT, water);
	} else if ( contents & CONTENTS_SLIME ){
		float phase = cg.time / 1000.0 * 0.2f * M_PI * 2;
		slime[3] = 0.1f + (0.02f*sin( phase ));
		CG_DrawRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_WIDTH*SCREEN_HEIGHT, slime);
	} else if ( contents & CONTENTS_LAVA ){
		float phase = cg.time / 1000.0 * 0.2f * M_PI * 2;
		lava[3] = 0.1f + (0.02f*sin( phase ));
		CG_DrawRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_WIDTH*SCREEN_HEIGHT, lava);
	}

	if (cg.spiritBlastInterior>0) {
		vec4_t haze={.53f,.70f,.83f,0};
		haze[3]=.34f*cg.spiritBlastInterior;
		CG_FillRect(0,0,SCREEN_WIDTH,SCREEN_HEIGHT,haze);
	}
	CG_DrawScreenFlash();

	// draw status bar and other floating elements
	if (worldStart) before2d=trap_Milliseconds();
	CG_Draw2D();
	if (worldStart) after2d=trap_Milliseconds();
	if (cg_draw2D.integer && !cg.levelShot && !cg.showScores)
		CG_DrawProfileNotice(CG_DrawHudText);

	// ADDING FOR ZEQ2
	// HACK: We don't support deferring, so until it can REALLY be removed,
	// always issue a CG_LoadDeferredPlayers() call.
	CG_LoadDeferredPlayers();
	if (worldStart) {
		CG_Printf("Match entry draw: world %d ms, fog/flash %d ms, HUD %d ms, post %d ms\n",
			hudStart-worldStart,before2d-hudStart,after2d-before2d,trap_Milliseconds()-after2d);
		entryDrawLogged=qtrue;
	}
	// END ADDING
}
