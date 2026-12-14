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

MAIN MENU

=======================================================================
*/


#include "ui_local.h"
#include "ui_remake.h"
static void MainMenu_DrawLogo(void) {
 float x=0,y=0,w=145,h=97;
 qhandle_t logo=trap_R_RegisterShaderNoMip("interface/menu/zeq2litelogo.png");
 if (!logo) return;
 UI_AdjustFrom640(&x,&y,&w,&h);
 trap_R_SetColor(NULL);
 trap_R_DrawStretchPic(x,y,w,h,.095f,.14f,.905f,.87f,logo);
}
#include "ui_profile.inc"
#define ID_MULTIPLAYER 11
#define ID_SETUP 12
#define ID_EXIT 17
#define ID_MODEL 18
#define ID_PROFILE 19

typedef struct {
 menuframework_s menu;
 menuaction_s play,setup,exit,fighter,profile;
 char playerName[32],syncedName[32];
 int primaryFocus;
} mainmenu_t;
static mainmenu_t s_main;
static struct {
 playerInfo_t info;
 char model[MAX_QPATH];
 int firstDraw, arrival;
 qboolean arrivalReady;
 qboolean pending;
 qhandle_t effect;
 sfxHandle_t sound;
} s_fighter;
static int s_playCinematic = -1, s_playPanorama;
static qboolean s_returningFromPlay;

qboolean MainMenu_PlayTransitionActive(void) {
 return s_playCinematic >= 0 && uis.activemenu == &s_main.menu;
}

void MainMenu_StopPlayTransition(void) {
 if (s_playCinematic < 0) return;
 trap_CIN_StopCinematic(s_playCinematic);
 s_playCinematic = -1;
}

void MainMenu_ReturnFromPlay(void) {
 if (uis.activemenu != &s_main.menu) return;
 if(trap_Cvar_VariableValue("com_ascMobile"))return;
 s_returningFromPlay = qtrue;
 s_playCinematic = UI_PlayMenuCinematic(qtrue,&s_playPanorama);
}

static void MainMenu_Play(void) {
 if (s_playCinematic >= 0) return;
 s_returningFromPlay = qfalse;
 if(trap_Cvar_VariableValue("com_ascMobile")){UI_ArenaServersMenu();return;}
 s_playCinematic = UI_PlayMenuCinematic(qfalse,&s_playPanorama);
 if (s_playCinematic < 0) UI_ArenaServersMenu();
}
static struct {menuframework_s menu;char message[4096];} s_errorMessage;

static void MainMenu_SyncName(void) {
 char current[32];
 if(strcmp(s_main.playerName,s_main.syncedName))trap_Cvar_Set("name",s_main.playerName);
 trap_Cvar_VariableStringBuffer("name",current,sizeof(current));
 Q_strncpyz(s_main.playerName,current,sizeof(s_main.playerName));
 Q_strncpyz(s_main.syncedName,current,sizeof(s_main.syncedName));
}
void MainMenu_Save(void){MainMenu_SyncName();}
void MainMenu_Cache(void){}
static void MainMenu_ExitAction(qboolean result){if(result){UI_PopMenu();UI_CreditMenu();}}
void Main_MenuEvent(void *ptr,int event) {
 if(event!=QM_ACTIVATED)return;
 MainMenu_Save();
 switch(((menucommon_s *)ptr)->id){
 case ID_MULTIPLAYER:MainMenu_Play();break;
 case ID_SETUP:UI_SystemSettingsMenu();break;
 case ID_EXIT:UI_ConfirmMenu(UI_SettingsText("Quit?"),0,MainMenu_ExitAction);break;
 case ID_MODEL:UI_PlayerModelMenu();break;
 case ID_PROFILE:UI_ProfileMenu();break;
 }
}
static void MainMenu_FighterPose(int animation) {
 vec3_t angles;
 VectorSet(angles,3,180,0);
 UI_PlayerInfo_SetInfo(&s_fighter.info,animation,animation,angles,vec3_origin,WP_NONE,qfalse);
}

void MainMenu_PreloadFighter(void) {
 uiClientState_t state;
 trap_GetClientState(&state);
 if(state.connState>CA_DISCONNECTED || trap_Cvar_VariableValue("ui_menuArrivalPlayed")) return;
 if(trap_MemoryRemaining()<=5*1024*1024) return;
 trap_Cvar_VariableStringBuffer("model",s_fighter.model,sizeof(s_fighter.model));
 if(!s_fighter.model[0]) return;
 /* Start reading the selected fighter before the intro. Register it in menu frames. */
 s_fighter.pending=!UI_PlayerInfo_StepModelTier(&s_fighter.info,s_fighter.model,1);
 if(!s_fighter.pending) MainMenu_FighterPose(ANIM_IDLE_LOCKED);
 s_fighter.effect=trap_R_RegisterShaderNoMip("teleportEffect");
 s_fighter.sound=trap_S_RegisterSound("effects/zanzoken/zanzoken1.ogg",qfalse);
}

static void MainMenu_UpdateModel(void) {
 char model[MAX_QPATH];
 trap_Cvar_VariableStringBuffer("model",model,sizeof(model));
 if(strcmp(model,s_fighter.model)) {
  Q_strncpyz(s_fighter.model,model,sizeof(s_fighter.model));
  s_fighter.pending=qtrue;
  s_fighter.arrival=0;
 }
 if(!s_fighter.pending || trap_MemoryRemaining()<=5*1024*1024) return;
 if(!UI_PlayerInfo_StepModelTier(&s_fighter.info,model,1)) return;
 s_fighter.pending=qfalse;
 MainMenu_FighterPose(ANIM_IDLE);
}
static void MainMenu_ActionDraw(void *ptr) {
 menucommon_s *item=(menucommon_s *)ptr;float x=item->left,y=item->top,w=item->right-x,h=item->bottom-y;
 qboolean focus=item->parent->cursor==item->menuPosition;
 const char *label=item->id==ID_MULTIPLAYER?"PLAY":item->id==ID_SETUP?"SETUP":"EXIT";
 MR_Slate(x,y,w,h,focus);
 MR_Text(x+14,y+9,w-28,UI_SettingsText(label),item->id==ID_MULTIPLAYER?.52f:.40f,focus?mrInk:mrCyan);
}
static void MainMenu_ProfileDraw(void *ptr) {
 menucommon_s *item=(menucommon_s *)ptr;int x=item->left,y=item->top;
 char name[ASC_DISPLAY_NAME_SIZE];
 UI_ProfileDisplayName(name,sizeof(name));
 MR_Slate(x,y,item->right-x,item->bottom-y,item->parent->cursor==item->menuPosition);
 Profile_Avatar(x+4,y+4,34,34,Profile_StoredAvatar());
 MR_Text(x+44,y+8,92,name,.32f,mrInk);
 {
  int progress[AP_PROGRESS_COUNT+1];
  Profile_ReadProgress(progress);
  MR_Text(x+44,y+25,92,va((char *)UI_SettingsText("LEVEL %d"),1+progress[0]/AP_XP_PER_LEVEL),.24f,mrCyan);
 }
}
static void MainMenu_Floor(void) {
 int row;float span,pulse=.5f+.5f*sin(uis.realtime*.002f);vec4_t blue={.03f,.55f,1,.12f};
 /* A low, world-like ellipse beneath the actual model; no extra scene/assets. */
 for(row=-8;row<=8;row++){span=70*sqrt(1-(row*row)/81.0f);blue[3]=.045f+.025f*pulse;UI_FillRect(452-span,345+row,span*2,1,blue);}
 blue[3]=.35f+.12f*pulse;
 for(row=-8;row<=8;row++){span=70*sqrt(1-(row*row)/81.0f);UI_FillRect(452-span,345+row,1.1f,1,blue);UI_FillRect(452+span,345+row,1.1f,1,blue);}
}
static void MainMenu_FighterDraw(void *ptr) {
 menucommon_s *item=ptr;
 qboolean focused=item->parent->cursor==item->menuPosition;
 MainMenu_Floor();
 if(focused) {
  UI_FillRect(430,350,44,1,mrGold);
 }
 if(!s_fighter.pending && s_fighter.info.legsModel) {
  int age;
  if(!trap_Cvar_VariableValue("ui_menuArrivalPlayed")){
   uiClientState_t state;
   trap_GetClientState(&state);
   if(state.connState==CA_CINEMATIC) return;
   if(!s_fighter.arrivalReady) {
    s_fighter.firstDraw=uis.realtime;
    s_fighter.arrivalReady=qtrue;
    if(trap_Cvar_VariableValue("developer")) Com_Printf("UI: main fighter pad ready\n");
   }
   if(uis.realtime-s_fighter.firstDraw<650) return;
   trap_Cvar_Set("ui_menuArrivalPlayed","1");
   s_fighter.arrival=uis.realtime;
   s_fighter.info.newModel=qtrue;
   MainMenu_FighterPose(ANIM_IDLE_LOCKED);
   if(!s_fighter.effect)s_fighter.effect=trap_R_RegisterShaderNoMip("teleportEffect");
   if(!s_fighter.sound)s_fighter.sound=trap_S_RegisterSound("effects/zanzoken/zanzoken1.ogg",qfalse);
   trap_S_StartLocalSound(s_fighter.sound,CHAN_LOCAL_SOUND);
   if(trap_Cvar_VariableValue("developer")) Com_Printf("UI: main fighter arrival\n");
  }
  age=uis.realtime-s_fighter.arrival;
  if(s_fighter.arrival && age>=1320) {
   MainMenu_FighterPose(ANIM_IDLE);
   s_fighter.arrival=0;
   if(trap_Cvar_VariableValue("developer")) Com_Printf("UI: main fighter idle\n");
  }
  UI_DrawArrivingPlayer(362,76,180,294,&s_fighter.info,uis.realtime/PLAYER_MODEL_SPEED,
   s_fighter.effect,s_fighter.arrival ? age : -1);
 }
}
static void MainMenu_ErrorDraw(void) {
 char line[160];const char *p=s_errorMessage.message;int n,row=0;
 MR_Panel(96,142,448,200,qfalse);
 while(*p && row<10){n=0;while(*p && *p!='\n' && n<110){line[n++]=*p++;line[n]=0;if(UI_ProportionalStringWidth(line)*.30f>402)break;}line[n]=0;if(*p=='\n')p++;MR_Text(116,158+row++*17,408,line,.30f,mrInk);}
}
static void Main_MenuDraw(void) {
 uis.menuamount=0;uis.hideEarth=qtrue;uis.showFrame=qfalse;
 if (MainMenu_PlayTransitionActive()) {
  if (trap_CIN_RunCinematic(s_playCinematic) != FMV_EOF) {
   UI_DrawMenuCinematic(s_playCinematic,s_playPanorama);
   return;
  }
  MainMenu_StopPlayTransition();
  if (!s_returningFromPlay) {
   UI_ArenaServersMenu();
   if (uis.activemenu && uis.activemenu->draw) uis.activemenu->draw();
   return;
  }
 }
 UI_DrawBackdrop(UI_MenuBackdrop());
 MainMenu_DrawLogo();
 if(s_errorMessage.message[0]){MainMenu_ErrorDraw();return;}
 MainMenu_SyncName();MainMenu_UpdateModel();
 if(!s_fighter.pending && !s_fighter.arrival && trap_Cvar_VariableValue("ui_menuArrivalPlayed"))UI_PortraitMaintenance();
 Menu_Draw(&s_main.menu);
 Profile_DrawSecretNotice();
}
sfxHandle_t ErrorMessage_Key(int key){trap_Cvar_Set("com_errorMessage","");UI_MainMenu();return menu_null_sound;}
static sfxHandle_t MainMenu_Key(int key) {
 int cursor = s_main.menu.cursor;
 int target;
 int primaryCount = s_main.exit.generic.menuPosition + 1;
 qboolean primary = cursor < primaryCount;

 if (MainMenu_PlayTransitionActive()) {
  if (key == K_ESCAPE || key == K_JOY2) MainMenu_StopPlayTransition();
  return menu_null_sound;
 }
 if (Profile_SecretKey(key)) return menu_null_sound;
 if (key == K_ESCAPE || key == K_JOY2) return menu_null_sound;
 if (primary) s_main.primaryFocus = cursor;

 switch (key) {
 case K_UPARROW:
  target = primary ? (cursor + primaryCount - 1) % primaryCount : s_main.primaryFocus;
  break;
 case K_DOWNARROW:
  target = primary ? (cursor + 1) % primaryCount : s_main.primaryFocus;
  break;
 case K_LEFTARROW:
  if (primary) target = s_main.profile.generic.menuPosition;
  else if (cursor == s_main.fighter.generic.menuPosition) target = s_main.primaryFocus;
  else target = s_main.fighter.generic.menuPosition;
  break;
 case K_RIGHTARROW:
  if (primary) target = s_main.fighter.generic.menuPosition;
  else if (cursor == s_main.fighter.generic.menuPosition) target = s_main.profile.generic.menuPosition;
  else target = s_main.primaryFocus;
  break;
 default:
  return Menu_DefaultKey(&s_main.menu,key);
 }
 Menu_SetCursor(&s_main.menu,target);
 return menu_move_sound;
}
static void MainMenu_Button(menuaction_s *button,int id,int x,int y,int w,int h,void (*draw)(void *)){
 MR_Button(&button->generic,x,y,w,h,"");button->generic.id=id;button->generic.callback=Main_MenuEvent;button->generic.ownerdraw=draw;Menu_AddItem(&s_main.menu,button);
}
void UI_MainMenu(void) {
 MainMenu_StopPlayTransition();
 trap_S_StartBackgroundTrack("music/menu.ogg","music/menu.ogg");
 trap_Cvar_Set("sv_killserver","1");
 uis.cursorx=320;uis.cursory=240;
#if MAPLENSFLARES
 trap_Cvar_Set("g_editmode","0");
#endif
 memset(&s_main,0,sizeof(s_main));memset(&s_errorMessage,0,sizeof(s_errorMessage));
 trap_Cvar_VariableStringBuffer("com_errorMessage",s_errorMessage.message,sizeof(s_errorMessage.message));
 trap_Key_SetCatcher(KEYCATCH_UI);uis.menusp=0;uis.menuamount=0;
 if(s_errorMessage.message[0]){
  s_errorMessage.menu.draw=Main_MenuDraw;s_errorMessage.menu.key=ErrorMessage_Key;s_errorMessage.menu.fullscreen=qtrue;UI_PushMenu(&s_errorMessage.menu);return;
 }
 s_main.menu.draw=Main_MenuDraw;s_main.menu.key=MainMenu_Key;s_main.menu.fullscreen=qtrue;s_main.menu.wrapAround=qtrue;
 trap_Cvar_VariableStringBuffer("name",s_main.playerName,sizeof(s_main.playerName));Q_strncpyz(s_main.syncedName,s_main.playerName,sizeof(s_main.syncedName));
 MainMenu_Button(&s_main.play,ID_MULTIPLAYER,24,177,150,40,MainMenu_ActionDraw);
 MainMenu_Button(&s_main.setup,ID_SETUP,24,223,150,36,MainMenu_ActionDraw);
 MainMenu_Button(&s_main.exit,ID_EXIT,24,265,150,36,MainMenu_ActionDraw);
 MainMenu_Button(&s_main.fighter,ID_MODEL,380,94,144,257,MainMenu_FighterDraw);
 MainMenu_Button(&s_main.profile,ID_PROFILE,478,16,144,42,MainMenu_ProfileDraw);
 UI_PushMenu(&s_main.menu);
}


