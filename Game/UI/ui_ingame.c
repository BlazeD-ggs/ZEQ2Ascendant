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

INGAME MENU

=======================================================================
*/

#include "ui_local.h"
#include "ui_remake.h"
#define ID_SETUP 13
#define ID_PLAYER 14
#define ID_CAMERA 15
#define ID_LEAVEARENA 16
#define ID_BOTS 17
#define ID_RESUME 19
#define ID_TEAMSELECT 20
#define ID_CHAT 23
#define ID_SERVER 26
#define ID_MATCH 24
#define ID_TOOLS 25
#define ID_MOVE_LIST 27
#include "ui_move_list.inc"
static struct {
 menuframework_s menu;menuaction_s tabs[2],actions[10];int page;
 char map[MAX_QPATH],mode[64];qhandle_t preview;
} s_ingame;
static const int ingameIds[]={ID_RESUME,ID_SETUP,ID_PLAYER,ID_TEAMSELECT,ID_LEAVEARENA,ID_CAMERA,ID_BOTS,ID_CHAT,ID_SERVER,ID_MOVE_LIST};
static const char *ingameLabels[]={"RESUME","OPTIONS","CHANGE CHARACTER","TEAM","Leave match","CAMERA","BOTS","GLOBAL CHAT","SERVER ADMIN","MOVE LIST"};
static void InGame_LoadPage(int page) {
 int i;s_ingame.page=page;
 for(i=0;i<ARRAY_LEN(ingameIds);i++) {
  if((page==0&&i<5)||(page==1&&i>=5))s_ingame.actions[i].generic.flags&=~(QMF_HIDDEN|QMF_INACTIVE);
  else s_ingame.actions[i].generic.flags|=QMF_HIDDEN|QMF_INACTIVE;
 }
}
static qboolean InGame_TournamentEntries(void){
 char info[MAX_INFO_STRING];
 if(Q_stricmp(s_ingame.mode,"Tournament"))return qfalse;
 trap_GetConfigString(CS_ASCENDANT_TOURNAMENT,info,sizeof(info));
 return atoi(Info_ValueForKey(info,"cap"))>0&&!atoi(Info_ValueForKey(info,"phase"));
}
void InGame_Event(void *ptr,int notification) {
 int id=((menucommon_s *)ptr)->id;char password[128];
 if(notification!=QM_ACTIVATED)return;
 switch(id) {
 case ID_MATCH:case ID_TOOLS:InGame_LoadPage(id-ID_MATCH);break;
 case ID_SETUP:UI_SystemSettingsMenu();break;
 case ID_MOVE_LIST:MoveList_Open();break;
 case ID_PLAYER:if(InGame_TournamentEntries())UI_TournamentEntriesMenu();else UI_PlayerModelMenu();break;
 case ID_TEAMSELECT:UI_TeamMainMenu();break;
 case ID_CAMERA:UI_CameraMenu();break;
 case ID_SERVER:UI_ServerAdminMenu();break;
 case ID_CHAT:UI_ForceMenuOff();trap_Cmd_ExecuteText(EXEC_APPEND,"messagemode\n");break;
 case ID_BOTS:
  if(!Q_stricmp(s_ingame.mode,"Tournament")){UI_ServerAdminMenu();break;}
  trap_Cvar_VariableStringBuffer("rconPassword",password,sizeof(password));
  if(trap_Cvar_VariableValue("sv_running")||password[0])UI_AscendantBotsMenu();break;
 case ID_LEAVEARENA:
#if MAPLENSFLARES
  trap_Cvar_Set("g_editmode","0");
#endif
  trap_Cmd_ExecuteText(EXEC_APPEND,"disconnect\n");break;
 case ID_RESUME:UI_PopMenu();break;
 }
}
static void InGame_ItemDraw(void *ptr) {
 menucommon_s *item=(menucommon_s *)ptr;int i=item->id;float x=item->left,y=item->top,w=item->right-x;
 qboolean tab=i==ID_MATCH||i==ID_TOOLS,focus=item->parent->cursor==item->menuPosition,active=tab&&s_ingame.page==i-ID_MATCH;
 vec4_t dim={.36f,.43f,.53f,1},red={.95f,.32f,.35f,1};const char *label;float *ink;
 if(tab)label=i==ID_MATCH?"MATCH":"TOOLS";else {for(i=0;i<ARRAY_LEN(ingameIds)&&ingameIds[i]!=item->id;i++);label=i<ARRAY_LEN(ingameIds)?ingameLabels[i]:"";}
 if(item->id==ID_PLAYER&&InGame_TournamentEntries())label="TOURNAMENT ENTRIES";
 if(item->id==ID_SERVER && !Q_stricmp(s_ingame.mode,"Tournament"))label="TOURNAMENT LOBBY";
 ink=(item->flags&QMF_GRAYED)?dim:focus?mrInk:mrCyan;
 MR_Slate(x,y,w,item->bottom-y,focus||active);
 if(tab){MR_Text(x+12,y+8,w-24,UI_SettingsText(label),.33f,active?mrInk:ink);return;}
 /* Small, distinct pictograms keep the text hierarchy quiet. */
 if(item->id==ID_RESUME){int r;for(r=0;r<12;r++)UI_FillRect(x+11,y+10+r,7-abs(5-r),1,ink);}
 else if(item->id==ID_LEAVEARENA){UI_DrawRect(x+11,y+10,7,12,red);MR_Text(x+17,y+10,10,">",.35f,red);}
 else if(item->id==ID_PLAYER||item->id==ID_TEAMSELECT){UI_DrawRect(x+13,y+8,6,6,ink);UI_FillRect(x+10,y+16,12,7,ink);if(item->id==ID_TEAMSELECT){UI_DrawRect(x+21,y+10,4,4,ink);UI_FillRect(x+23,y+17,3,6,ink);}}
 else if(item->id==ID_CHAT){UI_DrawRect(x+10,y+9,15,11,ink);UI_FillRect(x+12,y+20,3,3,ink);UI_FillRect(x+13,y+13,9,1,ink);}
 else if(item->id==ID_CAMERA){UI_DrawRect(x+10,y+11,15,10,ink);UI_DrawRect(x+15,y+14,5,4,ink);UI_FillRect(x+12,y+8,5,3,ink);}
 else if(item->id==ID_BOTS){UI_DrawRect(x+10,y+10,15,12,ink);UI_FillRect(x+13,y+14,3,3,ink);UI_FillRect(x+20,y+14,3,3,ink);UI_FillRect(x+17,y+7,1,3,ink);}
 else {UI_DrawRect(x+11,y+11,11,11,ink);UI_DrawRect(x+15,y+15,3,3,ink);UI_FillRect(x+15,y+8,3,3,ink);UI_FillRect(x+15,y+22,3,3,ink);}
 MR_Text(x+31,y+8,w-46,UI_SettingsText(label),.35f,ink);
 if(item->id==ID_RESUME)MR_Text(x+31,y+23,w-42,UI_SettingsText("Return to the battle"),.21f,mrCyan);
}
static void InGame_MenuDraw(void) {
 vec4_t shade={0,.015f,.035f,.28f};
 UI_FillScreen(shade);
 UI_BeginPanelEntranceLeft();
 MR_Slate(48,64,226,351,qfalse);
 UI_FillRect(70,64,25,2,mrGold);MR_Text(64,80,192,UI_SettingsText("MATCH MENU"),.57f,mrInk);
 MR_Text(65,104,180,"A S C E N D A N T",.22f,mrCyan);
 Menu_Draw(&s_ingame.menu);
 if(s_ingame.page==0){
  MR_Slate(62,371,198,29,qfalse);
  if(s_ingame.preview){UI_SetColor(NULL);UI_DrawHandlePic(205,373,52,25,s_ingame.preview);}
  MR_Text(70,375,125,s_ingame.map,.29f,mrInk);MR_Text(70,388,125,UI_SettingsText(s_ingame.mode),.21f,mrCyan);
 }
 MR_TabHints(52,421,226);
 {char family[16];const char *h;trap_Cvar_VariableStringBuffer("in_lastInputFamily",family,sizeof(family));
 h=!strcmp(family,"ps")?"Cross: Select   Circle: Back":!strcmp(family,"xbox")?"A: Select   B: Back":"Enter: Select   Esc: Back   Tab: Focus";
 MR_Text(64,403,198,UI_SettingsText(h),.21f,mrInk);}
}
static sfxHandle_t InGame_Key(int key) {
 menucommon_s *item=Menu_ItemAtCursor(&s_ingame.menu);int page=s_ingame.page;
 if(key==K_KP_LEFTARROW)key=K_LEFTARROW;if(key==K_KP_RIGHTARROW)key=K_RIGHTARROW;if(key==K_KP_UPARROW)key=K_UPARROW;if(key==K_KP_DOWNARROW)key=K_DOWNARROW;
 if(key==K_JOY5||key==K_JOY6){InGame_LoadPage(1-page);Menu_SetCursorToItem(&s_ingame.menu,&s_ingame.actions[s_ingame.page?5:0]);return menu_move_sound;}
 if(key==K_UPARROW&&item&&item->id==ID_RESUME){Menu_SetCursorToItem(&s_ingame.menu,&s_ingame.tabs[page]);return menu_move_sound;}
 if(key==K_DOWNARROW&&item&&(item->id==ID_MATCH||item->id==ID_TOOLS)){Menu_SetCursorToItem(&s_ingame.menu,&s_ingame.actions[page?5:0]);return menu_move_sound;}
 if(MR_Navigate(&s_ingame.menu,key))return menu_move_sound;
 return Menu_DefaultKey(&s_ingame.menu,key);
}
void InGame_MenuInit(void) {
 int i,row;char info[MAX_INFO_STRING],password[128],preview[192];
 memset(&s_ingame,0,sizeof(s_ingame));s_ingame.menu.wrapAround=qtrue;s_ingame.menu.draw=InGame_MenuDraw;s_ingame.menu.key=InGame_Key;
 trap_GetConfigString(CS_SERVERINFO,info,sizeof(info));
 Q_strncpyz(s_ingame.map,Info_ValueForKey(info,"mapname"),sizeof(s_ingame.map));
 if(atoi(Info_ValueForKey(info,"g_ascendantPowerTournament")))Q_strncpyz(s_ingame.mode,"Tournament of Power",sizeof(s_ingame.mode));
 else if(atoi(Info_ValueForKey(info,"g_ascendantBattleRoyale")))Q_strncpyz(s_ingame.mode,"Battle Royale",sizeof(s_ingame.mode));
 else if(atoi(Info_ValueForKey(info,"g_ascendantTournament")))Q_strncpyz(s_ingame.mode,"Tournament",sizeof(s_ingame.mode));
 else if(atoi(Info_ValueForKey(info,"g_ascendantTeamDuel")))Q_strncpyz(s_ingame.mode,"Team Duel (Shared Lives)",sizeof(s_ingame.mode));
 else if(atoi(Info_ValueForKey(info,"g_ascendantRounds")))Q_strncpyz(s_ingame.mode,"Team Rounds",sizeof(s_ingame.mode));
 else Q_strncpyz(s_ingame.mode,atoi(Info_ValueForKey(info,"g_gametype"))==GT_STRUGGLE?"Struggle":"Free For All",sizeof(s_ingame.mode));
 UI_MapPreviewPath(s_ingame.map,"",preview,sizeof(preview));s_ingame.preview=trap_R_RegisterShaderNoMip(preview);
 for(i=0;i<2;i++){MR_Button(&s_ingame.tabs[i].generic,62+i*101,123,97,26,i?"TOOLS":"MATCH");s_ingame.tabs[i].generic.id=ID_MATCH+i;s_ingame.tabs[i].generic.callback=InGame_Event;s_ingame.tabs[i].generic.ownerdraw=InGame_ItemDraw;Menu_AddItem(&s_ingame.menu,&s_ingame.tabs[i]);}
 for(i=0;i<ARRAY_LEN(ingameIds);i++){
  row=i<5?i:i-5;MR_Button(&s_ingame.actions[i].generic,62,159+row*40+(i==4?7:0),198,i==0?36:32,ingameLabels[i]);
  s_ingame.actions[i].generic.id=ingameIds[i];s_ingame.actions[i].generic.callback=InGame_Event;s_ingame.actions[i].generic.ownerdraw=InGame_ItemDraw;Menu_AddItem(&s_ingame.menu,&s_ingame.actions[i]);
 }
 trap_Cvar_VariableStringBuffer("rconPassword",password,sizeof(password));
 if(!trap_Cvar_VariableValue("sv_running")&&!password[0])s_ingame.actions[6].generic.flags|=QMF_GRAYED;
 if(!atoi(Info_ValueForKey(info,"g_ascendantRounds"))&&!atoi(Info_ValueForKey(info,"g_ascendantBattleRoyale"))&&atoi(Info_ValueForKey(info,"g_gametype"))!=GT_STRUGGLE)s_ingame.actions[3].generic.flags|=QMF_GRAYED;

 InGame_LoadPage(0);
}
void InGame_Cache(void) {}
void UI_InGameMenu(void) {
 uis.menusp=0;uis.cursorx=400;uis.cursory=240;InGame_MenuInit();UI_PushMenu(&s_ingame.menu);Menu_SetCursorToItem(&s_ingame.menu,&s_ingame.actions[0]);
}

#include "ui_adminmenu.inc"

#include "ui_tournament_entries.inc"
