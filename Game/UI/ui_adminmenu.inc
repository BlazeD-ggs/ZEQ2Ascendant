#define ASC_TEAM_OPTIONS_IMPLEMENTATION
#define UI_MODE_CONTEXT_IMPLEMENTATION
#include "ui_mode_context.h"
#define ASC_TOURNAMENT_MAP_RULES
#define ASC_MAP_MODES_IMPLEMENTATION
#include "../../Shared/ascendant_map_modes.h"
/* Server validates every request; UI presence of a password grants no authority. */
static struct {
 menuframework_s menu;menuaction_s controls[40];int used,page,requestAt,nonce,snapshotNonce;
 int map,count,mode,actualMode,powerTeams,schema,slots,minutes,playerPage,selected,team,pending;
 int bracketSize,bracketSlots[16],bracketSessions[16],bracketRevision,bracketPhase;
 int bracketSeconds,bracketDelay,bracketReceived,bracketRemaining,serverCapacity,picked,dragId;
 int viewers[MAX_CLIENTS+ASC_TOURNAMENT_ENTRIES],viewerCount,viewerPage;
 qboolean bracketDirty,dragging,entriesAfterRules;
 float dragX,dragY; qboolean capable; qboolean localPause,botPolicyAvailable,replaceBots;
 char password[128],maps[MAX_ARENAS][MAX_QPATH],state[24];
} sa;
static void SA_Build(void);
static void SA_Add(int id,int x,int y,int w,const char *text);
static const char *saModes[]={"Free For All","Struggle","Team Rounds","Team Duel (Shared Lives)","Battle Royale","Battle Royale Duos","Tournament of Power","Tournament"};
static const char *saTeams[]={"FREE","RED","BLUE","GREEN","AUTO","TEAM A","TEAM B","TEAM C","TEAM D","TEAM E","TEAM F","TEAM G","TEAM H","SPECTATE"};
static void SA_Player(int slot,char *out,int size){
 out[0]=0;
 if(slot>=0&&slot<MAX_CLIENTS)trap_Cvar_VariableStringBuffer(va("ui_adminPlayer%d",slot),out,size);
 else if(slot>=ASC_TOURNAMENT_ENTRY_BASE&&slot<ASC_TOURNAMENT_ENTRY_BASE+ASC_TOURNAMENT_ENTRIES)
  trap_GetConfigString(CS_ASCENDANT_TOURNAMENT_ENTRIES+slot-ASC_TOURNAMENT_ENTRY_BASE,out,size);
}
static qboolean SA_PasswordSafe(void){int i;for(i=0;sa.password[i];i++)if(sa.password[i]=='"'||sa.password[i]=='\\'||sa.password[i]==';'||(unsigned char)sa.password[i]<32)return qfalse;return qtrue;}
static void SA_Request(const char *op,const char *args){
 char command[768];
 if(!sa.capable){trap_Cvar_Set("ui_adminMessage","SERVER UPDATE REQUIRED FOR ADMIN PANEL");return;}
 if(!SA_PasswordSafe()){trap_Cvar_Set("ui_adminMessage","PASSWORD CONTAINS UNSUPPORTED CHARACTERS");return;}
 if(!sa.password[0]&&!trap_Cvar_VariableValue("sv_running")){trap_Cvar_Set("ui_adminMessage","ENTER RCON PASSWORD");return;}
 sa.nonce++;if(sa.nonce<=0)sa.nonce=1;trap_Cvar_SetValue("ui_adminNonce",sa.nonce);
 Com_sprintf(command,sizeof(command),"cmd ascadmin \"%s\" %d %s %s\n",sa.password[0]?sa.password:"-",sa.nonce,op,args?args:"");
 trap_Cmd_ExecuteText(EXEC_INSERT,command);
 if(!strcmp(op,"query")||!strcmp(op,"lobby")||!strcmp(op,"lobbyrules")){trap_Cvar_Set("ui_adminState","waiting");Q_strncpyz(sa.state,"waiting",sizeof(sa.state));sa.requestAt=uis.realtime;}
}
static void SA_MapStep(int delta){
 int i,index=sa.map;
 if(!sa.count)return;
 for(i=0;i<sa.count;i++){
  index=(index+sa.count+delta)%sa.count;
  if(ASC_ModeMapAllowed(sa.mode,sa.maps[index])){sa.map=index;return;}
 }
}
static void SA_ModeSet(int mode){
 sa.mode=(mode+8)%8;
 if(sa.mode==6)sa.minutes=30;
 if(sa.mode==7&&(sa.minutes<3||sa.minutes>10))sa.minutes=5;
 if(sa.mode==2||sa.mode==3)sa.minutes=(int)Com_Clamp(1,60,sa.minutes);
 if(sa.mode==4||sa.mode==5)sa.minutes=(int)Com_Clamp(1,120,sa.minutes);
 if(sa.mode==7)sa.slots=(int)Com_Clamp(8,64,sa.slots);
 if(sa.count&&!ASC_ModeMapAllowed(sa.mode,sa.maps[sa.map]))SA_MapStep(1);
}
static void SA_TimeStep(int delta){
 int low=0,high=180;
 if(sa.mode==6)return;
 if(sa.mode==2||sa.mode==3){low=1;high=60;}
 if(sa.mode==4||sa.mode==5){low=1;high=120;}
 if(sa.mode==7){low=3;high=10;}
 sa.minutes=(int)Com_Clamp(low,high,sa.minutes+delta);
}
static void SA_TeamStep(int delta){
 int stored=sa.team==0?4:sa.team==4?0:sa.team,count=ASC_ModeTeamCount(sa.actualMode,sa.powerTeams);
 int choice=sa.team==13?count:ASC_ModeTeamChoice(sa.actualMode,sa.powerTeams,stored);
 choice=(choice+count+1+delta)%(count+1);
 if(choice==count)sa.team=13;
 else {stored=ASC_ModeTeamAt(sa.actualMode,sa.powerTeams,choice);sa.team=stored==0?4:stored==4?0:stored;}
}
#include "ui_tournament_lobby.inc"
#include "ui_admin_picker.inc"
static char saNumber[16];
static int saNumberId;
static void SA_NumberApply(void) {
 int i,value;
 for(i=0;saNumber[i];i++) if(saNumber[i]<'0'||saNumber[i]>'9')return;
 if(!i)return;
 value=0;
 for(i=0;saNumber[i];i++)value=(int)Com_Clamp(0,10000,value*10+saNumber[i]-'0');
 if(saNumberId==15)sa.slots=(int)Com_Clamp(sa.mode==7?8:1,64,value);
 else {sa.minutes=(int)Com_Clamp(0,180,value);SA_TimeStep(0);}
}
static void SA_Event(void *ptr,int event){
 int id=((menucommon_s *)ptr)->id;char data[MAX_INFO_STRING],args[512];
 if(event!=QM_ACTIVATED)return;
 if(id==99){if(sa.localPause)trap_Cvar_Set("cl_paused","1");UI_PopMenu();return;}
 if(id==1){MR_EditOpen(sa.password,sizeof(sa.password),qtrue);return;}
 if(id==2||id==35){sa.picked=-1;SA_Request("query","");return;}
 if(id>=100&&id<=102){sa.page=id-99;sa.pending=0;sa.picked=-1;SA_Build();return;}
 if(id==10){SA_PickerOpen(qfalse);return;}
 if(id==13){SA_PickerOpen(qtrue);return;}
 if(id==15||id==16){
  if(id==16 && sa.mode==6)return;
  saNumberId=id;Com_sprintf(saNumber,sizeof(saNumber),"%d",id==15?sa.slots:sa.minutes);
  MR_EditOpenWithApply(saNumber,sizeof(saNumber),SA_NumberApply);return;
 }
 if(id==36||id==37){sa.playerPage=(sa.playerPage+(id==36?7:1))%8;SA_Build();return;}
 if(id>=80&&id<88){sa.selected=sa.playerPage*8+id-80;sa.pending=0;return;}
 if(id==30||id==31){sa.pending=id;SA_Build();return;}
 if(id==32){SA_TeamStep(1);return;}
 if(id==34||id==33){
  SA_Player(sa.selected,data,sizeof(data));if(!data[0])return;
  Com_sprintf(args,sizeof(args),"%d %s %d",sa.selected,Info_ValueForKey(data,"session"),sa.team);
  SA_Request(id==33?"team":sa.pending==30?"kick":"ban",args);sa.pending=0;SA_Build();return;
 }
 if(sa.page==3 && id>=TL_SEAT){TL_Action(id,0);return;}
 if(id==11 && ASC_ModeMapAllowed(sa.mode,sa.maps[sa.map]))SA_Request("map",sa.maps[sa.map]);
 if(id==12)SA_Request("restart","");
 if(id==14)SA_Request("mode",va("%d",sa.mode));
 if(id==18 && sa.botPolicyAvailable){sa.replaceBots=!sa.replaceBots;SA_Request("replacebots",sa.replaceBots?"1":"0");}
 if(id==17){if(!ASC_ModeMapAllowed(sa.mode,sa.maps[sa.map]))return;if(sa.schema<2){trap_Cvar_Set("ui_adminMessage","SERVER UPDATE REQUIRED FOR ADMIN PANEL");return;}SA_Request("apply",va("%s %d %d %d",sa.maps[sa.map],sa.mode,sa.slots,sa.minutes));}
}
static void SA_Item(void *ptr){
 menucommon_s *g=ptr;char label[160],data[MAX_INFO_STRING];const char *text=g->name;int id=g->id;vec4_t muted={.42f,.52f,.60f,1};
 if(id==1)text=sa.password[0]?"RCON: ********":"ENTER RCON PASSWORD";
 if(id==10)text=va("%s: %s",UI_SettingsText("Map"),ASC_ModeMapAllowed(sa.mode,sa.maps[sa.map])?sa.maps[sa.map]:UI_SettingsText("NO MAPS FOUND"));
 if(id==13)text=va("%s: %s",UI_SettingsText("Game Type"),UI_SettingsText(saModes[sa.mode]));
 if(id==15)text=va("%s: %d",UI_SettingsText("Max Players"),sa.slots);
 if(id==18)text=va("%s   %s",UI_SettingsText("Replace bots when players join"),UI_SettingsText(sa.replaceBots?"ON":"OFF"));
 if(id==16)text=va("%s: %d min",UI_SettingsText(sa.mode==2||sa.mode==3||sa.mode==7?"Round duration":"Time Limit"),sa.minutes);
 if(id>=TL_SEAT && id<TL_VIEWER+8){
  int client=TL_Client(id);
  TL_CardName(client,label,sizeof(label));text=label;
  if(client>=0){
   SA_Player(client,data,sizeof(data));
  }
 }
 if(id==TL_SIZE)text=va("%s  %d",UI_SettingsText("Bracket size"),sa.bracketSize);
 if(id==TL_LENGTH)text=va("%s  %d:%02d",UI_SettingsText("Duel"),sa.bracketSeconds/60,sa.bracketSeconds%60);
 if(id==TL_DELAY)text=sa.bracketDelay?va("%s  %d:%02d",UI_SettingsText("Start timer"),sa.bracketDelay/60,sa.bracketDelay%60):UI_SettingsText("Manual start");
 if(id==32)text=va("%s: %s",UI_SettingsText("Team"),UI_SettingsText(saTeams[sa.team]));
 if(id>=80&&id<88){int slot=sa.playerPage*8+id-80;SA_Player(slot,data,sizeof(data));Com_sprintf(label,sizeof(label),"%02d  %.31s",slot,data[0]?Info_ValueForKey(data,"n"):"-");text=label;}
 MR_Slate(g->left,g->top,g->right-g->left,g->bottom-g->top,
  Menu_ItemAtCursor(g->parent)==ptr || (id>=100&&id<=102&&sa.page==id-99)
  || (id>=80&&id<88&&sa.selected==sa.playerPage*8+id-80)
  || (sa.picked>=0 && TL_Target(id) && TL_Client(id)==sa.picked));
 if(id>=TL_SEAT && id<TL_VIEWER+8 && TL_Client(id)>=0 && atoi(Info_ValueForKey(data,"bot"))){
  SF_Text(g->right-31,g->top+6,22,"BOT",.17f,mrCyan);
  SF_Text(g->left+9,g->top+5,g->right-g->left-43,text,.27f,mrInk);
  return;
 }
 SF_Text(g->left+10,g->top+(id>=TL_SEAT && id<TL_VIEWER+8?5:9),g->right-g->left-20,UI_SettingsText(text),.28f,(g->flags&QMF_GRAYED)||(id==16&&sa.mode==6)?muted:mrInk);
}
static void SA_Add(int id,int x,int y,int w,const char *text){
 menuaction_s *a=&sa.controls[sa.used++];SF_Button(&a->generic,x,y,w,(id>=80&&id<88)?23:(id>=TL_SEAT&&id<TL_VIEWER+8)?20:(sa.page==3?25:31),text);a->generic.name=text;a->generic.id=id;a->generic.callback=SA_Event;a->generic.ownerdraw=SA_Item;Menu_AddItem(&sa.menu,a);
}
static void SA_Build(void){
 int i;sa.menu.nitems=0;sa.used=0;
 if(!sa.page){SA_Add(1,92,177,456,"ENTER RCON PASSWORD");SA_Add(2,92,221,456,"CONNECT ADMIN");}
 else if(sa.page==3){
  UI_ResetPanelTransform();
  SA_Add(100,338,49,100,"SERVER SETTINGS");
  SA_Add(101,446,49,76,"PLAYERS");
  SA_Add(99,530,49,79,"BACK");
  TL_Build();
  SA_Add(35,503,79,106,"REFRESH");
 }else {
  SA_Add(100,72,123,158,"SERVER SETTINGS");SA_Add(101,238,123,158,"PLAYERS");SA_Add(102,404,123,164,"TOURNAMENT BRACKET");
  if(sa.page==1){
   SA_Add(10,72,171,496,"Map");
   SA_Add(13,72,215,496,"Game Type");
   SA_Add(15,72,259,242,"Max Players");SA_Add(16,326,259,242,"Time Limit");
   SA_Add(17,72,307,242,"APPLY ALL SETTINGS");SA_Add(12,326,307,242,"RESTART MAP");
   if(sa.botPolicyAvailable)SA_Add(18,72,351,496,"Replace bots when players join");
  }else if(sa.page==2){
   for(i=0;i<8;i++)SA_Add(80+i,72,165+i*25,234,"");
   SA_Add(36,72,373,112,"PREVIOUS");SA_Add(37,194,373,112,"NEXT");
   if(sa.actualMode!=7)SA_Add(32,326,263,242,"Team");else sa.team=13;SA_Add(33,326,300,242,sa.actualMode==7?"SEND TO SPECTATOR":"CHANGE TEAM");
   SA_Add(30,326,337,116,"KICK");SA_Add(31,452,337,116,"BAN");
   if(sa.pending)SA_Add(34,326,374,242,sa.pending==30?"CONFIRM KICK":"CONFIRM BAN");
  }
  SA_Add(35,72,412,242,"REFRESH");
 }
 if(sa.page!=3)SA_Add(99,326,412,242,"BACK");
 for(i=0;i<sa.used;i++){
  int id=sa.controls[i].generic.id;
  if((id==17&&sa.schema<2) || (sa.page==3&&id>=TL_SEAT&&id!=TL_PREV&&id!=TL_NEXT&&
     (!TL_Editable() || (id==TL_SIZE&&sa.serverCapacity<16))))
   sa.controls[i].generic.flags|=QMF_GRAYED;
 }
 sa.menu.cursor=0;
}
static sfxHandle_t SA_Key(int key){
 menucommon_s *g=Menu_ItemAtCursor(&sa.menu);int d=key==K_LEFTARROW?-1:key==K_RIGHTARROW?1:0;
 if(sa.page==3 && key==K_ESCAPE && sa.picked>=0){sa.picked=-1;return menu_move_sound;}
 if(key==K_ESCAPE || key==K_MOUSE2 || key==K_JOY2){if(sa.localPause)trap_Cvar_Set("cl_paused","1");}
 if(d&&g){
  if(g->id==10){SA_MapStep(d);return menu_move_sound;}
  if(g->id==13){SA_ModeSet(sa.mode+d);return menu_move_sound;}
  if(g->id==15){sa.slots=(int)Com_Clamp(sa.mode==7?8:1,64,sa.slots+d);return menu_move_sound;}
  if(g->id==16){SA_TimeStep(d);return menu_move_sound;}
  if(sa.page==3 && g->id>=TL_SIZE && g->id<=TL_DELAY){TL_Action(g->id,d);return menu_move_sound;}
  if(g->id==32){SA_TeamStep(d);return menu_move_sound;}
 }
 if(key==K_JOY5||key==K_JOY6){if(sa.page){sa.page=1+(sa.page-1+(key==K_JOY5?2:1))%3;SA_Build();}return menu_move_sound;}
 if(MR_Navigate(&sa.menu,key))return menu_move_sound;
 return Menu_DefaultKey(&sa.menu,key);
}
static void SA_Draw(void){
 char state[24],snapshotNonce[24],data[MAX_INFO_STRING],message[160];int count=0,i;
 vec4_t shade={0,.015f,.035f,.35f};
 trap_Cvar_VariableStringBuffer("ui_adminState",state,sizeof(state));
 trap_Cvar_VariableStringBuffer("ui_adminSnapshotNonce",snapshotNonce,sizeof(snapshotNonce));
 if(!strcmp(state,"ready")&&atoi(snapshotNonce)!=sa.snapshotNonce){
  sa.snapshotNonce=atoi(snapshotNonce);
  if(!trap_Cvar_VariableValue("sv_running")&&sa.password[0])trap_Cvar_Set("rconPassword",sa.password);
  s_ingame.actions[6].generic.flags&=~QMF_GRAYED;
  trap_Cvar_VariableStringBuffer("ui_adminSnapshot",data,sizeof(data));
  sa.botPolicyAvailable=Info_ValueForKey(data,"replaceBots")[0]!=0;
  sa.replaceBots=atoi(Info_ValueForKey(data,"replaceBots"))!=0;
  sa.serverCapacity=sa.slots=atoi(Info_ValueForKey(data,"max"));sa.minutes=atoi(Info_ValueForKey(data,"time"));sa.mode=(int)Com_Clamp(0,7,atoi(Info_ValueForKey(data,"mode")));sa.actualMode=sa.mode;sa.powerTeams=atoi(Info_ValueForKey(data,"teams"));sa.schema=atoi(Info_ValueForKey(data,"schema"));
  if(sa.page==3 && sa.schema>=3 && sa.bracketPhase==ASC_TOURNEY_CHECKIN &&
     atoi(Info_ValueForKey(data,"tphase"))!=ASC_TOURNEY_CHECKIN){
   UI_ForceMenuOff();
   return;
  }
  sa.bracketRevision=atoi(Info_ValueForKey(data,"trev"));sa.bracketPhase=atoi(Info_ValueForKey(data,"tphase"));
  sa.bracketDelay=atoi(Info_ValueForKey(data,"tdelay"));sa.bracketSeconds=(int)Com_Clamp(180,600,atoi(Info_ValueForKey(data,"tseconds")));
  sa.bracketReceived=uis.realtime;sa.bracketRemaining=atoi(Info_ValueForKey(data,"tleft"));
  sa.picked=-1;sa.bracketDirty=qfalse;
  sa.bracketSize=atoi(Info_ValueForKey(data,"tsize"))==16?16:8;for(i=0;i<16;i++){const char *value=Info_ValueForKey(data,va("b%d",i));sa.bracketSlots[i]=value[0]?atoi(value):-1;sa.bracketSessions[i]=atoi(Info_ValueForKey(data,va("e%d",i)));}
  for(i=0;i<sa.count;i++)if(!Q_stricmp(sa.maps[i],Info_ValueForKey(data,"map"))){sa.map=i;break;}
  Q_strncpyz(sa.state,state,sizeof(sa.state));
  if(!sa.page)sa.page=sa.actualMode==7?3:1;SA_Build();
 }
 if(!strcmp(state,"waiting")&&uis.realtime-sa.requestAt>6000){trap_Cvar_Set("ui_adminState","error");trap_Cvar_Set("ui_adminMessage","ADMIN SERVER DID NOT RESPOND");}
 if(!strcmp(state,"error")&&strcmp(sa.state,"error")){trap_Cvar_VariableStringBuffer("ui_adminMessage",message,sizeof(message));if(!strcmp(message,"ADMIN PASSWORD REJECTED"))sa.page=0;SA_Build();}
 if(sa.page==3 && sa.schema>=3 && !strcmp(state,"ready")){
  trap_GetConfigString(CS_ASCENDANT_TOURNAMENT,data,sizeof(data));
  if(((!sa.bracketDirty && !sa.dragging && sa.picked<0) || atoi(Info_ValueForKey(data,"phase"))!=sa.bracketPhase)
     && atoi(Info_ValueForKey(data,"rev"))!=sa.bracketRevision
     && uis.realtime-sa.requestAt>800)SA_Request("query","");
  if(!strcmp(sa.state,"waiting")){Q_strncpyz(sa.state,state,sizeof(sa.state));TL_KeepFocus(TL_SAVE);}
 }
 Q_strncpyz(sa.state,state,sizeof(sa.state));
 if(sa.entriesAfterRules && strcmp(state,"waiting")){
  trap_Cvar_VariableStringBuffer("ui_adminMessage",message,sizeof(message));
  if(message[0]){
   sa.entriesAfterRules=qfalse;
   if(!strcmp(message,"TOURNAMENT LOBBY SAVED")){TL_MyFighter();return;}
  }
 }
 if(sa.page==3){
  qhandle_t art=trap_R_RegisterShaderNoMip("interface/ascendant/tournament_arena_lobby.jpg");
  float aspect=(float)uis.glconfig.vidWidth/uis.glconfig.vidHeight;
  float sx=aspect<1.7778f?aspect/1.7778f:1,sy=aspect>1.7778f?1.7778f/aspect:1;
  trap_R_SetColor(NULL);
  if(art)trap_R_DrawStretchPic(0,0,uis.glconfig.vidWidth,uis.glconfig.vidHeight,
   (1-sx)*.5f,(1-sy)*.5f,(1+sx)*.5f,(1+sy)*.5f,art);
  UI_FillScreen(shade);
  SF_Text(28,47,306,UI_SettingsText("TOURNAMENT LOBBY"),.48f,mrInk);
  UI_FillRect(29,76,580,1,mrCyan);
  TL_Draw();
  Menu_Draw(&sa.menu);
  if(sa.dragging && TL_Client(sa.dragId)>=0 &&
     (fabs(UI_PanelCursorX()-sa.dragX)>3 || fabs(UI_PanelCursorY()-sa.dragY)>3)){
   char name[80];
   float x=Com_Clamp(20,461,UI_PanelCursorX()+10), y=Com_Clamp(32,450,UI_PanelCursorY()-11);
   TL_CardName(TL_Client(sa.dragId),name,sizeof(name));
   MR_Slate(x,y,148,24,qtrue);
   SF_Text(x+10,y+7,128,name,.26f,mrInk);
  }
  trap_Cvar_VariableStringBuffer("ui_adminMessage",message,sizeof(message));
  if(message[0])SF_Text(32,466,570,UI_SettingsText(message),.21f,mrGold);
  else MR_Hints();
  return;
 }
 UI_FillScreen(shade);UI_BeginPanelEntrance();MR_Slate(48,60,544,388,qfalse);
 UI_FillRect(72,116,496,.7f,mrCyan);UI_FillRect(72,116,48,1.3f,mrGold);
 SF_Text(72,78,496,UI_SettingsText("SERVER ADMIN"),.55f,mrInk);
 for(i=0;i<64;i++){SA_Player(i,data,sizeof(data));if(data[0])count++;}
 SF_Text(72,104,496,sa.page?va("%s: %d",UI_SettingsText("PLAYERS"),count):UI_SettingsText("ADMIN AUTHENTICATION"),.26f,mrCyan);
 Menu_Draw(&sa.menu);
 if(sa.page==2){
  SA_Player(sa.selected,data,sizeof(data));
  SF_Text(326,166,242,Info_ValueForKey(data,"n"),.37f,mrGold);
  SF_Text(326,192,242,va("IP: %s",Info_ValueForKey(data,"ip")),.27f,mrInk);
  SF_Text(326,215,242,va("%s: %s s",UI_SettingsText("PLAY TIME"),Info_ValueForKey(data,"seconds")),.27f,mrInk);
  SF_Text(326,239,242,Info_ValueForKey(data,"model"),.25f,mrCyan);
 }
 trap_Cvar_VariableStringBuffer("ui_adminMessage",message,sizeof(message));
 if(message[0])SF_Text(72,451,496,UI_SettingsText(message),.25f,mrGold);
 else if(!strcmp(state,"waiting"))SF_Text(72,451,496,UI_SettingsText("CONNECTING ADMIN"),.25f,mrCyan);
 MR_Hints();
}
void UI_ServerAdminMenu(void){
 int i; char serverInfo[MAX_INFO_STRING];memset(&sa,0,sizeof(sa));sa.slots=16;sa.minutes=30;sa.bracketSize=8;sa.picked=-1;for(i=0;i<16;i++)sa.bracketSlots[i]=-1;sa.nonce=(uis.realtime%1000000)+1;
 sa.menu.fullscreen=qfalse;sa.menu.draw=SA_Draw;sa.menu.key=SA_Key;sa.menu.wrapAround=qtrue;
 trap_Cvar_VariableStringBuffer("rconPassword",sa.password,sizeof(sa.password));
 sa.count=UI_CopyAdminMaps(sa.maps);
 if(trap_Cvar_VariableValue("developer")>=2){
  for(i=0;i<sa.count;i++)trap_Print(va("Admin map: %s\n",sa.maps[i]));
 }
 trap_GetConfigString(CS_SERVERINFO,serverInfo,sizeof(serverInfo));sa.capable=atoi(Info_ValueForKey(serverInfo,"g_ascendantAdminUI"))==1;
 trap_Cvar_Set("ui_adminState","");trap_Cvar_Set("ui_adminMessage",sa.capable?"":"SERVER UPDATE REQUIRED FOR ADMIN PANEL");SA_Build();UI_PushMenu(&sa.menu);
 if(trap_Cvar_VariableValue("sv_running")){
  sa.localPause=trap_Cvar_VariableValue("cl_paused")!=0 && !atoi(Info_ValueForKey(serverInfo,"g_ascendantTournament"));
  trap_Cvar_Set("cl_paused","0");SA_Request("query","");
 }
}

/* Capture real mouse release. Keyboard and pad use the same pick/drop action. */
qboolean UI_TournamentLobbyMouse(int key,int down){
 int i,id=-1,origin;
 float x,y;
 if(key!=K_MOUSE1 || uis.activemenu!=&sa.menu || sa.page!=3)return qfalse;
 x=UI_PanelCursorX();y=UI_PanelCursorY();
 if(TL_Editable())for(i=0;i<sa.used;i++){
  menucommon_s *item=&sa.controls[i].generic;
  if(TL_Target(item->id) && x>=item->left && x<=item->right && y>=item->top && y<=item->bottom){
   id=item->id;break;
  }
 }
 if(down){
  if(sa.dragging)return qtrue;
  if(id<0)return qfalse;
  sa.dragging=qtrue;sa.dragId=id;sa.dragX=x;sa.dragY=y;
  return qtrue;
 }
 if(!sa.dragging)return qfalse;
 sa.dragging=qfalse;origin=sa.dragId;
 if(id<0)return qtrue;
 if(id!=origin && (fabs(x-sa.dragX)>3 || fabs(y-sa.dragY)>3)){
  sa.picked=TL_Client(origin);
  if(sa.picked>=0)TL_Select(id);
 }else if(id==origin)TL_Select(id);
 return qtrue;
}
