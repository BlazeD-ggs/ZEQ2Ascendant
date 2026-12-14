/* Registration uses the ordinary fighter selector without editing a profile. */
static struct {
 menuframework_s menu;
 menuaction_s controls[11];
 int person,owners,cap,shared,client,items[8];
} te;

static qboolean TE_ReadRules(void){
 char info[MAX_INFO_STRING];
 trap_GetConfigString(CS_ASCENDANT_TOURNAMENT,info,sizeof(info));
 te.cap=atoi(Info_ValueForKey(info,"cap"));
 te.owners=(int)Com_Clamp(1,16,atoi(Info_ValueForKey(info,"people")));
 te.shared=atoi(Info_ValueForKey(info,"shared"));
 return te.cap>0 && !atoi(Info_ValueForKey(info,"phase"));
}

static void TE_Event(void *ptr,int event){
 int id=((menucommon_s *)ptr)->id;
 if(event!=QM_ACTIVATED)return;
 if(id==10){UI_PopMenu();return;}
 if(!TE_ReadRules())return;
 if(id==0){te.person=te.person%te.owners+1;return;}
 if(id==9){UI_TournamentFighterPicker(te.shared?te.person:0);return;}
 if(id>=1 && id<=te.cap){
  if(te.items[id-1]<0)UI_TournamentFighterPicker(te.shared?te.person:0);
  else trap_Cmd_ExecuteText(EXEC_INSERT,va("cmd asctourneyentry remove %d\n",te.items[id-1]));
 }
}

static void TE_Draw(void){
 int i,count=0;
 char info[MAX_INFO_STRING],label[MAX_QPATH],*slash;
 static const vec4_t shade={.003f,.013f,.035f,.87f};
 qboolean open=TE_ReadRules();
 if(!open){UI_ForceMenuOff();return;}
 UI_FillScreen(shade);MR_Slate(125,51,390,382,qfalse);
 SF_Text(154,73,332,UI_SettingsText("TOURNAMENT ENTRIES"),.46f,mrInk);
 for(i=0;i<8;i++)te.items[i]=-1;
 for(i=0;i<ASC_TOURNAMENT_ENTRIES;i++){
  trap_GetConfigString(CS_ASCENDANT_TOURNAMENT_ENTRIES+i,info,sizeof(info));
  if(!info[0])continue;
  if(te.shared?atoi(Info_ValueForKey(info,"person"))!=te.person:
     atoi(Info_ValueForKey(info,"owner"))!=te.client)continue;
  if(count<8)te.items[count++]=i;
 }
 for(i=0;i<11;i++){
  menucommon_s *g=&te.controls[i].generic;
  const char *text=NULL;
  g->flags&=~(QMF_INACTIVE|QMF_HIDDEN|QMF_GRAYED);
  if(i==0 && te.shared)Com_sprintf(label,sizeof(label),UI_SettingsText("Player %d"),te.person);
  else if(i==0)Com_sprintf(label,sizeof(label),"%s  %d / %d",UI_SettingsText("Fighters registered"),count,te.cap);
  if(i==0){text=label;if(!te.shared)g->flags|=QMF_INACTIVE;}
  else if(i<=8 && te.items[i-1]>=0){
   trap_GetConfigString(CS_ASCENDANT_TOURNAMENT_ENTRIES+te.items[i-1],info,sizeof(info));
   Q_strncpyz(label,Info_ValueForKey(info,"model"),sizeof(label));
   if((slash=strchr(label,'/'))!=NULL)*slash=0;
   text=label;
  }else if(i>=1 && i<=te.cap){
   Com_sprintf(label,sizeof(label),UI_SettingsText("Choose fighter %d"),i);
   text=label;
  }else if(i==9){text=UI_SettingsText("ADD FIGHTER");if(!open||count>=te.cap)g->flags|=QMF_GRAYED;}
  else if(i==10)text=UI_SettingsText("BACK");
  if(!text){g->flags|=QMF_HIDDEN|QMF_INACTIVE;continue;}
  if(i>=1&&i<=8&&!open)g->flags|=QMF_GRAYED;
  MR_Slate(g->left,g->top,g->right-g->left,g->bottom-g->top,te.menu.cursor==i);
  SF_Text(g->left+10,g->top+7,g->right-g->left-20,text,.28f,mrInk);
  if(i>=1&&i<=8&&open&&te.items[i-1]>=0)SF_Text(g->right-94,g->top+8,88,UI_SettingsText("REMOVE"),.19f,mrCyan);
 }
 trap_Cvar_VariableStringBuffer("ui_tournamentEntryMessage",info,sizeof(info));
 if(!open)Q_strncpyz(info,"TOURNAMENT LOBBY CLOSED",sizeof(info));
 if(info[0])SF_Text(154,409,332,UI_SettingsText(info),.26f,mrGold);
 MR_Hints();
}

static sfxHandle_t TE_Key(int key){
 if(te.shared&&te.menu.cursor==0&&(key==K_LEFTARROW||key==K_RIGHTARROW)){
  te.person=(te.person+te.owners-1+(key==K_LEFTARROW?-1:1))%te.owners+1;
  return menu_move_sound;
 }
 if(MR_Navigate(&te.menu,key))return menu_move_sound;
 return Menu_DefaultKey(&te.menu,key);
}

void UI_TournamentEntriesMenu(void){
 uiClientState_t state;
 int i;
 memset(&te,0,sizeof(te));
 te.person=1;
 for(i=0;i<ARRAY_LEN(te.items);i++)te.items[i]=-1;
 trap_GetClientState(&state);te.client=state.clientNum;
 if(!TE_ReadRules())return;
 trap_Cvar_Set("ui_tournamentEntryMessage","");
 trap_Cvar_Set("cl_paused","0");
 te.menu.wrapAround=qtrue;te.menu.draw=TE_Draw;te.menu.key=TE_Key;
 for(i=0;i<11;i++){
  menucommon_s *g=&te.controls[i].generic;
  SF_Button(g,i==10?319:154,i==0?105:i<9?138+(i-1)*27:369,i<9?332:167,24,"");
  g->id=i;g->callback=TE_Event;Menu_AddItem(&te.menu,&te.controls[i]);
 }
 UI_PushMenu(&te.menu);
 Menu_SetCursorToItem(&te.menu,&te.controls[te.shared?0:1]);
}
