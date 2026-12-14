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
//
// ui_team.c
//

#include "ui_local.h"
#include "ui_remake.h"


#define TEAMMAIN_FRAME	"interface/art/cut_frame"

#define ID_JOINRED		100
#define ID_JOINBLUE		101
#define ID_JOINGAME		102
#define ID_SPECTATE		103
#define ID_JOINGREEN		104
#define ID_TEAM_AUTO		105
#define ID_TEAM_BACK 106
#define ID_DUO_AUTO		119
#define ID_DUO_FIRST		120
#define DUO_TEAM_COUNT	8
#define ID_DUO_PREV 152
#define ID_DUO_NEXT 153
static int duoPage;
static const char *TeamMain_DuoSuffix(int i){
    return i<26?va("%c",'a'+i):va("a%c",'a'+i-26);
}
#define DUO_TEAM_ROWS	4


typedef struct
{
	menuframework_s	menu;
	menubitmap_s	frame;
	menutext_s		title;
	menutext_s		joinred;
	menutext_s		joinblue;
	menutext_s		joingame;
	menutext_s		spectate;
	menutext_s		joingreen;
	menutext_s		autoTeam;
	menutext_s		duoAuto;
 menutext_s back, pageBack, pageNext;
 int duoPages;
	menutext_s		duoTeams[DUO_TEAM_COUNT];
	char			duoLabels[DUO_TEAM_COUNT][40];
	qboolean		roundsMode;
	qboolean		teamDuelMode;
	qboolean		battleRoyaleMode;
	qboolean		battleRoyaleDuosMode;
	qboolean		struggleMode;
} teammain_t;

static teammain_t	s_teammain;

static void TeamMain_LocalizeLabel(menutext_s *item) {
	if (item->string) item->string=(char *)UI_SettingsText(item->string);
}


static void TeamMain_DrawItem(void *ptr){
 menutext_s *item=(menutext_s *)ptr;menucommon_s *g=&item->generic;
 qboolean selected=g->parent->cursor==g->menuPosition;
 vec4_t dim={.35f,.42f,.5f,1},red={1,.24f,.23f,1},blue={.18f,.55f,1,1},green={.23f,.9f,.45f,1};
 float *accent=g->id==ID_JOINRED?red:g->id==ID_JOINBLUE?blue:g->id==ID_JOINGREEN?green:mrCyan;
 float x=g->left,y=g->top,w=g->right-x,h=g->bottom-y;
 if(g->flags&QMF_GRAYED)accent=dim;
 MR_Slate(x,y,w,h,selected);
 UI_FillRect(x+10,y+8,3,h-16,accent);
 if(g->id>=ID_DUO_FIRST&&g->id<ID_DUO_FIRST+DUO_TEAM_COUNT){
  char badge[8];Com_sprintf(badge,sizeof(badge),"%d",1+duoPage*8+g->id-ID_DUO_FIRST);
  MR_Text(x+20,y+9,20,badge,.4f,selected?mrGold:accent);
  MR_Text(x+48,y+10,w-59,item->string,.25f,(g->flags&QMF_GRAYED)?dim:mrInk);
 }else MR_Text(x+25,y+10,w-43,item->string,.34f,(g->flags&QMF_GRAYED)?dim:(selected?mrInk:accent));
}
static void TeamMain_DrawModern(void){
 vec4_t shade={0,.015f,.035f,.32f};char family[16];const char *hint;
 UI_FillScreen(shade);MR_Slate(92,54,456,384,qfalse);
 UI_FillRect(112,54,35,2,mrGold);
 MR_Text(112,74,416,UI_SettingsText("CHOOSE TEAM"),.62f,mrInk);
 MR_Text(113,104,415,!strcmp(s_teammain.title.string,UI_SettingsText("CHOOSE TEAM"))?"A S C E N D A N T":s_teammain.title.string,.28f,mrCyan);
 Menu_Draw(&s_teammain.menu);
 if(s_teammain.battleRoyaleDuosMode)hint="Choose a team to continue";
 else {
  trap_Cvar_VariableStringBuffer("in_lastInputFamily",family,sizeof(family));
  hint=!strcmp(family,"ps")?"Cross: Select   Circle: Back":!strcmp(family,"xbox")?"A: Select   B: Back":"Enter: Select   Esc: Back   Tab: Focus";
 }
 MR_Text(112,418,416,UI_SettingsText(hint),.23f,mrInk);
}
static void TeamMain_DrawDuoFrame(void *self){(void)self;}
static sfxHandle_t TeamMain_MenuKey(int key){
 if(s_teammain.battleRoyaleDuosMode&&(key==K_ESCAPE||key==K_MOUSE2))return menu_buzz_sound;
 if(MR_Navigate(&s_teammain.menu,key))return menu_move_sound;
 return Menu_DefaultKey(&s_teammain.menu,key);
}

/*
===============
TeamMain_MenuEvent
===============
*/
void TeamMain_MenuInit(void);
static void TeamMain_MenuEvent( void* ptr, int event ) {
	int id;
	char command[64];
	if( event != QM_ACTIVATED ) {
		return;
	}

	id = ((menucommon_s*)ptr)->id;
 if(id==ID_DUO_PREV||id==ID_DUO_NEXT){
  duoPage=(duoPage+(id==ID_DUO_NEXT?1:-1)+s_teammain.duoPages)%s_teammain.duoPages;
  TeamMain_MenuInit();Menu_SetCursorToItem(&s_teammain.menu,id==ID_DUO_NEXT?(void*)&s_teammain.pageNext:(void*)&s_teammain.pageBack);return;
 }
 if(id==ID_TEAM_BACK){UI_PopMenu();return;}
	if ( id == ID_TEAM_AUTO ) {
		trap_Cmd_ExecuteText( EXEC_APPEND, "cmd aiteam auto\n" );
		UI_ForceMenuOff();
		return;
	}
	if ( id == ID_DUO_AUTO ) {
		trap_Cmd_ExecuteText( EXEC_APPEND, "cmd aiteam auto\n" );
		UI_ForceMenuOff();
		return;
	}
	if ( id >= ID_DUO_FIRST && id < ID_DUO_FIRST + DUO_TEAM_COUNT ) {
		Com_sprintf( command, sizeof( command ), "cmd aiteam team_%s\n", TeamMain_DuoSuffix(duoPage*8+id-ID_DUO_FIRST) );
		trap_Cmd_ExecuteText( EXEC_APPEND, command );
		UI_ForceMenuOff();
		return;
	}

	switch( id ) {
	case ID_JOINRED:
		trap_Cmd_ExecuteText( EXEC_APPEND,
			( s_teammain.roundsMode || s_teammain.struggleMode || s_teammain.battleRoyaleMode )
				? "cmd aiteam red\n" : "cmd team red\n" );
		UI_ForceMenuOff();
		break;

	case ID_JOINBLUE:
		trap_Cmd_ExecuteText( EXEC_APPEND,
			( s_teammain.roundsMode || s_teammain.struggleMode || s_teammain.battleRoyaleMode )
				? "cmd aiteam blue\n" : "cmd team blue\n" );
		UI_ForceMenuOff();
		break;

	case ID_JOINGREEN:
		trap_Cmd_ExecuteText( EXEC_APPEND, "cmd aiteam green\n" );
		UI_ForceMenuOff();
		break;

	case ID_JOINGAME:
		trap_Cmd_ExecuteText(
			EXEC_APPEND,
			s_teammain.battleRoyaleMode
				? "cmd aiteam free\n"
				: s_teammain.struggleMode
				? "cmd aiteam free\ncmd team free\n"
				: "cmd team free\n"
		);
		UI_ForceMenuOff();
		break;

	case ID_SPECTATE:
		/* The short engine form is accepted by every game type, including
		 * Struggle, where the long form was being swallowed by the AI team path. */
		trap_Cmd_ExecuteText( EXEC_APPEND, "cmd team s\n" );
		UI_ForceMenuOff();
		break;
	}
}


static void TeamMain_SetCard(menutext_s *item,int x,int y,int width,int height){
 menucommon_s *g=&item->generic;
 g->x=g->left=x;g->y=g->top=y;g->right=x+width;g->bottom=y+height;g->ownerdraw=TeamMain_DrawItem;
}
static void TeamMain_ModernLayout(void){
 int i,row=0;menutext_s *item;
 s_teammain.menu.draw=TeamMain_DrawModern;
 s_teammain.frame.generic.flags|=QMF_HIDDEN|QMF_INACTIVE;
 s_teammain.title.generic.flags|=QMF_HIDDEN|QMF_INACTIVE;
 if(!s_teammain.battleRoyaleDuosMode){
  memset(&s_teammain.back,0,sizeof(s_teammain.back));
  s_teammain.back.generic.type=MTYPE_PTEXT;s_teammain.back.generic.flags=QMF_NODEFAULTINIT;
  s_teammain.back.generic.id=ID_TEAM_BACK;s_teammain.back.generic.callback=TeamMain_MenuEvent;
  s_teammain.back.string=(char *)UI_SettingsText("BACK");
  Menu_AddItem(&s_teammain.menu,&s_teammain.back);
 }
 for(i=0;i<s_teammain.menu.nitems;i++){
  item=(menutext_s *)s_teammain.menu.items[i];
  if(item->generic.flags&QMF_HIDDEN)continue;
  if(item->generic.type!=MTYPE_PTEXT)continue;
  if(s_teammain.battleRoyaleDuosMode){
   int id=item->generic.id;
   if(id==ID_DUO_AUTO)TeamMain_SetCard(item,112,134,416,33);
   else if(id==ID_SPECTATE)TeamMain_SetCard(item,s_teammain.duoPages>1?196:112,370,s_teammain.duoPages>1?248:416,33);
   else if(id==ID_DUO_PREV||id==ID_DUO_NEXT)TeamMain_SetCard(item,id==ID_DUO_PREV?112:452,370,76,33);
   else if(id>=ID_DUO_FIRST&&id<ID_DUO_FIRST+8){
    int n=id-ID_DUO_FIRST;
    TeamMain_SetCard(item,112+(n/4)*212,180+(n%4)*45,204,36);
   }
  }else TeamMain_SetCard(item,112,134+row++*45,416,37);
 }
}

/*
===============
TeamMain_MenuInit
===============
*/
void TeamMain_MenuInit( void ) {
	int		y;
	int		gametype;
	int		duoIndex;
	int		clientNum;
	int		duoPopulation[DUO_TEAM_COUNT];
	int		duoHumans[DUO_TEAM_COUNT];
	char		playerInfo[MAX_INFO_STRING];
	const char *teamValue;
	qboolean localSpectator;
	uiClientState_t cstate;
	char	info[MAX_INFO_STRING];
	char localClient[16];

	memset( &s_teammain, 0, sizeof(s_teammain) );

	TeamMain_Cache();

	s_teammain.menu.wrapAround = qtrue;
	s_teammain.menu.fullscreen = qfalse;
	s_teammain.menu.key = TeamMain_MenuKey;

	s_teammain.frame.generic.type   = MTYPE_BITMAP;
	s_teammain.frame.generic.flags	= QMF_INACTIVE;
	s_teammain.frame.generic.name   = TEAMMAIN_FRAME;
	s_teammain.frame.generic.x		= 142;
	s_teammain.frame.generic.y		= 118;
	s_teammain.frame.width			= 359;
	s_teammain.frame.height			= 256;

	s_teammain.title.generic.type = MTYPE_PTEXT;
	s_teammain.title.generic.flags = QMF_CENTER_JUSTIFY|QMF_INACTIVE;
	s_teammain.title.generic.x = 320;
	s_teammain.title.generic.y = 158;
	s_teammain.title.string = "CHOOSE TEAM";
	s_teammain.title.style = UI_CENTER|UI_SMALLFONT|UI_DROPSHADOW;
	s_teammain.title.color = colorWhite;

	y = 194;

	s_teammain.joinred.generic.type     = MTYPE_PTEXT;
	s_teammain.joinred.generic.flags    = QMF_CENTER_JUSTIFY|QMF_PULSEIFFOCUS;
	s_teammain.joinred.generic.id       = ID_JOINRED;
	s_teammain.joinred.generic.callback = TeamMain_MenuEvent;
	s_teammain.joinred.generic.x        = 320;
	s_teammain.joinred.generic.y        = y;
	s_teammain.joinred.string           = "JOIN RED";
	s_teammain.joinred.style            = UI_CENTER|UI_SMALLFONT|UI_DROPSHADOW;
	s_teammain.joinred.color            = colorWhite;
	y += 20;

	s_teammain.joinblue.generic.type     = MTYPE_PTEXT;
	s_teammain.joinblue.generic.flags    = QMF_CENTER_JUSTIFY|QMF_PULSEIFFOCUS;
	s_teammain.joinblue.generic.id       = ID_JOINBLUE;
	s_teammain.joinblue.generic.callback = TeamMain_MenuEvent;
	s_teammain.joinblue.generic.x        = 320;
	s_teammain.joinblue.generic.y        = y;
	s_teammain.joinblue.string           = "JOIN BLUE";
	s_teammain.joinblue.style            = UI_CENTER|UI_SMALLFONT|UI_DROPSHADOW;
	s_teammain.joinblue.color            = colorWhite;
	y += 20;

	s_teammain.joingreen.generic.type = MTYPE_PTEXT;
	s_teammain.joingreen.generic.flags = QMF_CENTER_JUSTIFY|QMF_PULSEIFFOCUS;
	s_teammain.joingreen.generic.id = ID_JOINGREEN;
	s_teammain.joingreen.generic.callback = TeamMain_MenuEvent;
	s_teammain.joingreen.generic.x = 320;
	s_teammain.joingreen.generic.y = y;
	s_teammain.joingreen.string = "JOIN GREEN";
	s_teammain.joingreen.style = UI_CENTER|UI_SMALLFONT|UI_DROPSHADOW;
	s_teammain.joingreen.color = colorWhite;
	y += 20;

	s_teammain.joingame.generic.type     = MTYPE_PTEXT;
	s_teammain.joingame.generic.flags    = QMF_CENTER_JUSTIFY|QMF_PULSEIFFOCUS;
	s_teammain.joingame.generic.id       = ID_JOINGAME;
	s_teammain.joingame.generic.callback = TeamMain_MenuEvent;
	s_teammain.joingame.generic.x        = 320;
	s_teammain.joingame.generic.y        = y;
	s_teammain.joingame.string           = "JOIN GAME";
	s_teammain.joingame.style            = UI_CENTER|UI_SMALLFONT|UI_DROPSHADOW;
	s_teammain.joingame.color            = colorWhite;
	y += 20;

	s_teammain.spectate.generic.type     = MTYPE_PTEXT;
	s_teammain.spectate.generic.flags    = QMF_CENTER_JUSTIFY|QMF_PULSEIFFOCUS;
	s_teammain.spectate.generic.id       = ID_SPECTATE;
	s_teammain.spectate.generic.callback = TeamMain_MenuEvent;
	s_teammain.spectate.generic.x        = 320;
	s_teammain.spectate.generic.y        = y;
	s_teammain.spectate.string           = "SPECTATE";
	s_teammain.spectate.style            = UI_CENTER|UI_SMALLFONT|UI_DROPSHADOW;
	s_teammain.spectate.color            = colorWhite;
	y += 20;

	trap_GetConfigString(CS_SERVERINFO, info, MAX_INFO_STRING);   
	gametype = atoi( Info_ValueForKey( info,"g_gametype" ) );
	s_teammain.roundsMode =
		atoi( Info_ValueForKey( info, "g_ascendantRounds" ) ) != 0;
	s_teammain.teamDuelMode =
		atoi( Info_ValueForKey( info, "g_ascendantTeamDuel" ) ) != 0;
	s_teammain.battleRoyaleMode =
		atoi( Info_ValueForKey( info, "g_ascendantBattleRoyale" ) ) != 0;
	s_teammain.battleRoyaleDuosMode =
		atoi( Info_ValueForKey( info, "g_ascendantBattleRoyaleDuos" ) ) != 0;
	s_teammain.struggleMode = gametype == GT_STRUGGLE;
	localSpectator = qfalse;
	trap_GetClientState( &cstate );
	clientNum = cstate.clientNum;
	trap_Cvar_VariableStringBuffer( "ui_matchLocalClient", localClient, sizeof( localClient ) );
	if ( localClient[0] ) clientNum = atoi( localClient );
	if ( clientNum >= 0 && clientNum < MAX_CLIENTS
		&& trap_GetConfigString( CS_PLAYERS + clientNum, playerInfo, sizeof( playerInfo ) ) ) {
		localSpectator = atoi( Info_ValueForKey( playerInfo, "t" ) ) == TEAM_SPECTATOR;
	}
	if ( s_teammain.battleRoyaleDuosMode ) {
		s_teammain.title.string = "BATTLE ROYALE DUOS - CHOOSE TEAM";
		s_teammain.title.generic.y = 76;
		s_teammain.frame.generic.name = NULL;
		s_teammain.frame.generic.ownerdraw = TeamMain_DrawDuoFrame;
		s_teammain.frame.generic.x = 48;
		s_teammain.frame.generic.y = 60;
		s_teammain.frame.width = 544;
		s_teammain.frame.height = 390;
		s_teammain.joinred.generic.flags |= QMF_HIDDEN | QMF_INACTIVE;
		s_teammain.joinblue.generic.flags |= QMF_HIDDEN | QMF_INACTIVE;
		s_teammain.joingreen.generic.flags |= QMF_HIDDEN | QMF_INACTIVE;
		s_teammain.joingame.generic.flags |= QMF_HIDDEN | QMF_INACTIVE;
		s_teammain.spectate.generic.y = 418;
		s_teammain.spectate.string = "SPECTATE";
	} else if ( s_teammain.battleRoyaleMode ) {
		s_teammain.title.string = "BATTLE ROYALE";
		/* Solo Battle Royale assigns FREE automatically on connect.  Keep the
		 * menu useful only as an explicit spectator control if it is opened. */
		s_teammain.joinred.generic.flags |= QMF_HIDDEN | QMF_INACTIVE;
		s_teammain.joinblue.generic.flags |= QMF_HIDDEN | QMF_INACTIVE;
		s_teammain.joingreen.generic.flags |= QMF_HIDDEN | QMF_INACTIVE;
		s_teammain.joingame.generic.flags |= QMF_HIDDEN | QMF_INACTIVE;
		s_teammain.spectate.generic.y = 234;
	} else if ( s_teammain.roundsMode ) {
		s_teammain.title.string = s_teammain.teamDuelMode
			? "TEAM DUEL" : "TEAM ROUNDS";
		s_teammain.joinred.string = "RED";
		s_teammain.joinblue.string = "BLUE";
		s_teammain.joingreen.string = "GREEN";
		s_teammain.joingreen.generic.y = 254;
		if ( s_teammain.teamDuelMode )
			s_teammain.joingreen.generic.flags |= QMF_HIDDEN | QMF_INACTIVE;
		s_teammain.joingame.generic.flags |= QMF_HIDDEN | QMF_INACTIVE;
		s_teammain.autoTeam.generic.type = MTYPE_PTEXT;
		s_teammain.autoTeam.generic.flags = QMF_CENTER_JUSTIFY|QMF_PULSEIFFOCUS;
		s_teammain.autoTeam.generic.id = ID_TEAM_AUTO;
		s_teammain.autoTeam.generic.callback = TeamMain_MenuEvent;
		s_teammain.autoTeam.generic.x = 320;
		s_teammain.autoTeam.generic.y = s_teammain.teamDuelMode ? 254 : 282;
		s_teammain.autoTeam.string = "AUTO";
		s_teammain.autoTeam.style = UI_CENTER|UI_SMALLFONT|UI_DROPSHADOW;
		s_teammain.autoTeam.color = colorWhite;
	} else if ( s_teammain.struggleMode ) {
		s_teammain.joinred.string = "RED";
		s_teammain.joinblue.string = "BLUE";
		s_teammain.joingreen.string = "GREEN";
		s_teammain.joingreen.generic.y = 254;
		s_teammain.joingame.string = "FREE";
		s_teammain.joingame.generic.y = 274;
		s_teammain.spectate.generic.y = 304;
	} else {
		s_teammain.joingreen.generic.flags |= QMF_GRAYED;
	}
	if ( localSpectator && s_teammain.struggleMode
		&& !s_teammain.roundsMode && !s_teammain.battleRoyaleMode ) {
		/* Opening TEAM while already spectating is a respawn/team choice menu;
		 * showing SPECTATE again only overlaps the real choices. */
		s_teammain.spectate.generic.flags |= QMF_HIDDEN | QMF_INACTIVE;
	}
	/* One evenly spaced column inside the frame; colors precede AUTO. */
	if ( !s_teammain.battleRoyaleMode ) {
		s_teammain.title.generic.x = 304;
		s_teammain.title.generic.y = 159;
		s_teammain.joinred.generic.x = 304;
		s_teammain.joinblue.generic.x = 304;
		s_teammain.joingreen.generic.x = 304;
		s_teammain.joingame.generic.x = 304;
		s_teammain.spectate.generic.x = 304;
		s_teammain.autoTeam.generic.x = 304;
		s_teammain.joinred.generic.y = 182;
		s_teammain.joinblue.generic.y = 206;
		s_teammain.joingreen.generic.y = 230;
		s_teammain.joingame.generic.y = 254;
		s_teammain.spectate.generic.y = 278;
		if ( s_teammain.roundsMode ) {
			s_teammain.autoTeam.generic.y = s_teammain.teamDuelMode ? 230 : 254;
			s_teammain.spectate.generic.y = s_teammain.teamDuelMode ? 254 : 278;
		}
	}
			      
	// Team Rounds always exposes its three Ascendant teams.
	if ( !s_teammain.roundsMode && !s_teammain.struggleMode && !s_teammain.battleRoyaleMode ) {
		switch( gametype ) {
		case GT_SINGLE_PLAYER:
		case GT_FFA:
		case GT_STRUGGLE:
		case GT_TOURNAMENT:
			s_teammain.joinred.generic.flags  |= QMF_GRAYED;
			s_teammain.joinblue.generic.flags |= QMF_GRAYED;
			break;

		default:
		case GT_TEAM:
		case GT_CTF:
			s_teammain.joingame.generic.flags |= QMF_GRAYED;
			break;
		}
	}

	/* Translate before Menu_AddItem computes text bounds; commands remain canonical. */
	TeamMain_LocalizeLabel(&s_teammain.title);
	TeamMain_LocalizeLabel(&s_teammain.joinred);
	TeamMain_LocalizeLabel(&s_teammain.joinblue);
	TeamMain_LocalizeLabel(&s_teammain.joingreen);
	TeamMain_LocalizeLabel(&s_teammain.joingame);
	TeamMain_LocalizeLabel(&s_teammain.spectate);
	TeamMain_LocalizeLabel(&s_teammain.autoTeam);
	Menu_AddItem( &s_teammain.menu, (void*) &s_teammain.frame );
	Menu_AddItem( &s_teammain.menu, (void*) &s_teammain.title );
	Menu_AddItem( &s_teammain.menu, (void*) &s_teammain.joinred );
	Menu_AddItem( &s_teammain.menu, (void*) &s_teammain.joinblue );
	Menu_AddItem( &s_teammain.menu, (void*) &s_teammain.joingreen );
	if ( s_teammain.roundsMode ) {
		Menu_AddItem( &s_teammain.menu, (void*) &s_teammain.autoTeam );
	}
	Menu_AddItem( &s_teammain.menu, (void*) &s_teammain.joingame );
	Menu_AddItem( &s_teammain.menu, (void*) &s_teammain.spectate );

	if ( s_teammain.battleRoyaleDuosMode ) {
		s_teammain.duoPages=(atoi(Info_ValueForKey(info,"sv_maxclients"))+15)/16;
        s_teammain.duoPages=Com_Clamp(1,4,s_teammain.duoPages);
        if(duoPage>=s_teammain.duoPages)duoPage=0;
        memset( duoPopulation, 0, sizeof( duoPopulation ) );
		memset( duoHumans, 0, sizeof( duoHumans ) );
		for ( clientNum = 0; clientNum < MAX_CLIENTS; clientNum++ ) {
			playerInfo[0] = '\0';
			if ( !trap_GetConfigString( CS_PLAYERS + clientNum, playerInfo, sizeof( playerInfo ) )
				|| !playerInfo[0] ) continue;
			teamValue = Info_ValueForKey( playerInfo, "ait" );
			for(duoIndex=0;duoIndex<8;duoIndex++){
                if(Q_stricmpn(teamValue,"team_",5) || Q_stricmp(teamValue+5,TeamMain_DuoSuffix(duoPage*8+duoIndex)))continue;
                duoPopulation[duoIndex]++;
                if(!atoi(Info_ValueForKey(playerInfo,"bot")))duoHumans[duoIndex]++;
            }
		}

		s_teammain.duoAuto.generic.type = MTYPE_PTEXT;
		s_teammain.duoAuto.generic.flags = QMF_CENTER_JUSTIFY | QMF_PULSEIFFOCUS;
		s_teammain.duoAuto.generic.id = ID_DUO_AUTO;
		s_teammain.duoAuto.generic.callback = TeamMain_MenuEvent;
		s_teammain.duoAuto.generic.x = 320;
		s_teammain.duoAuto.generic.y = 118;
		s_teammain.duoAuto.string = (char *)UI_SettingsText("AUTO ASSIGN");
		s_teammain.duoAuto.style = UI_CENTER | UI_TINYFONT | UI_DROPSHADOW;
		s_teammain.duoAuto.color = colorWhite;
		Menu_AddItem( &s_teammain.menu, (void *)&s_teammain.duoAuto );

        if(s_teammain.duoPages>1){
            s_teammain.pageBack=s_teammain.duoAuto;s_teammain.pageNext=s_teammain.duoAuto;
            s_teammain.pageBack.generic.id=ID_DUO_PREV;s_teammain.pageNext.generic.id=ID_DUO_NEXT;
            s_teammain.pageBack.string="<";s_teammain.pageNext.string=">";
            Menu_AddItem(&s_teammain.menu,&s_teammain.pageBack);Menu_AddItem(&s_teammain.menu,&s_teammain.pageNext);
        }
		for ( duoIndex = 0; duoIndex < DUO_TEAM_COUNT; duoIndex++ ) {
			Com_sprintf( s_teammain.duoLabels[duoIndex], sizeof( s_teammain.duoLabels[duoIndex] ),
				UI_SettingsText("TEAM %d   %d/2%s"), 1+duoPage*8+duoIndex, duoPopulation[duoIndex],
				duoHumans[duoIndex] >= 2 ? UI_SettingsText("  FULL") :
				duoPopulation[duoIndex] >= 2 ? UI_SettingsText("  BOT SLOT") : "" );
			s_teammain.duoTeams[duoIndex].generic.type = MTYPE_PTEXT;
			s_teammain.duoTeams[duoIndex].generic.flags = QMF_CENTER_JUSTIFY | QMF_PULSEIFFOCUS;
			if ( duoHumans[duoIndex] >= 2 ) s_teammain.duoTeams[duoIndex].generic.flags |= QMF_GRAYED;
			s_teammain.duoTeams[duoIndex].generic.id = ID_DUO_FIRST + duoIndex;
			s_teammain.duoTeams[duoIndex].generic.callback = TeamMain_MenuEvent;
			s_teammain.duoTeams[duoIndex].generic.x = duoIndex < DUO_TEAM_ROWS ? 192 : 448;
			s_teammain.duoTeams[duoIndex].generic.y = 177 + ( duoIndex % DUO_TEAM_ROWS ) * 45;
			s_teammain.duoTeams[duoIndex].string = s_teammain.duoLabels[duoIndex];
			s_teammain.duoTeams[duoIndex].style = UI_CENTER | UI_TINYFONT | UI_DROPSHADOW;
			s_teammain.duoTeams[duoIndex].color = colorWhite;
			Menu_AddItem( &s_teammain.menu, (void *)&s_teammain.duoTeams[duoIndex] );
		}
	}
 TeamMain_ModernLayout();
}


/*
===============
TeamMain_Cache
===============
*/
void TeamMain_Cache( void ) {
	trap_R_RegisterShaderNoMip( TEAMMAIN_FRAME );
}


/*
===============
UI_TeamMainMenu
===============
*/
void UI_TeamMainMenu( void ) {
	duoPage=0;
	TeamMain_MenuInit();
	UI_PushMenu ( &s_teammain.menu );
	if ( s_teammain.battleRoyaleDuosMode ) {
		Menu_SetCursorToItem( &s_teammain.menu, &s_teammain.duoAuto );
	}
}
