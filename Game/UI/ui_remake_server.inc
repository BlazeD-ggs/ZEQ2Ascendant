/* Server Creator settings exposed in-game. Drafts are applied explicitly. */
typedef struct {const char *label,*cvar,*fallback;int tab,type;float min,max;} mrOption_t;
/* type: text, number, boolean, secret, difficulty, dedicated, modes */
static const mrOption_t mrOptions[]={
 {"Server name","sv_hostname","Ascendant Server",0,0,0,0},
 {"Max Players:","ui_hr_maxclients","16",0,1,1,64},
 {"Dedicated:","dedicated","0",0,5,0,2},
 {"Welcome message","g_motd","",0,0,0,0},
 {"Time Limit:","ui_ffa_timelimit","0",0,1,0,999},
 {"Power Level:","ui_ffa_powerlevel","32767",0,1,1,32767},
 {"Maximum:","ui_ffa_powerlevelMaximum","32767",0,1,1,32767},
 {"Charge Speed:","ui_ffa_breakLimitRate","1",0,1,1,100},
 {"Allow running","g_running","0",0,2,0,1},
 {"Friendly fire","g_friendlyFire","0",0,2,0,1},
 {"Voice chat","sv_ascVoice","0",0,2,0,1},
 {"Weather","g_ascWeather","0",0,7,0,2},
 {"Autofill","g_ascendantAutoFill","0",1,2,0,1},
 {"Replace bots when players join","g_ascendantReplaceBots","1",1,2,0,1},
 {"Target population","g_ascendantAutoFillTarget","16",1,1,1,64},
 {"Bot difficulty","g_ascendantBotDifficulty","normal",1,4,0,4},
 {"Late join window (s)","g_ascendantTeamLateJoinTime","180",1,1,0,3600},
 {"Struggle: recruit bots","g_struggleOrders","0",1,2,0,1},
 {"Team balance","g_ascendantTeamBalance","0",1,2,0,1},
 {"Map rotation","g_ascendantRandomMaps","0",2,2,0,1},
 {"Sequential map order","g_ascendantMapRotationSequential","0",2,2,0,1},
 {"Map interval (rounds)","g_ascendantRandomMapInterval","1",2,1,1,99},
 {"Mode rotation","g_ascendantModeRotation","0",2,2,0,1},
 {"Selected modes","g_ascendantRotationModes","struggle",2,6,0,0},
 {"Struggle rounds","g_ascendantRotationStruggleRounds","1",2,1,1,99},
 {"Team rounds","g_ascendantRotationTeamRounds","1",2,1,1,99},
 {"Solo rounds","g_ascendantRotationBRSoloRounds","1",2,1,1,99},
 {"Duos rounds","g_ascendantRotationBRDuosRounds","1",2,1,1,99},
 {"Struggle duration (min)","g_ascendantStruggleTime","15",2,1,1,120},
 {"Server password","g_password","",3,3,0,0},
 {"RCON password","rconPassword","",3,3,0,0},
 {"Pure Server:","sv_pure","0",3,2,0,1},
 {"Allow Voting:","g_allowVote","1",3,2,0,1},
 {"Port","net_port","27960",3,1,1024,65535},
 {"Round limit","g_ascendantRoundLimit","3",4,1,1,99},
 {"Round duration (s)","g_ascendantRoundTime","180",4,1,30,3600},
 {"Round preparation (s)","g_ascendantRoundDelay","10",4,1,0,120},
 {"Match rest (s)","g_ascendantMatchDelay","10",4,1,0,120},
 {"Team lives","g_ascendantTeamLives","10",4,1,1,99},
 {"Battle Royale duration (s)","g_ascendantBattleRoyaleTime","1800",4,1,60,7200},
 {"Battle Royale lobby (s)","g_ascendantBattleRoyaleStartDelay","20",4,1,0,120},
 {"Tournament size","g_ascendantTournamentSize","8",4,1,8,16},
 {"Tournament duration (s)","g_ascendantTournamentTime","300",4,1,180,600},
 {"Manual tournament roster","g_ascendantTournamentManual","0",4,2,0,1},
 {"Tournament participant 1","g_ascendantTournamentSeed1","",4,0,0,0},
 {"Tournament participant 2","g_ascendantTournamentSeed2","",4,0,0,0},
 {"Tournament participant 3","g_ascendantTournamentSeed3","",4,0,0,0},
 {"Tournament participant 4","g_ascendantTournamentSeed4","",4,0,0,0},
 {"Tournament participant 5","g_ascendantTournamentSeed5","",4,0,0,0},
 {"Tournament participant 6","g_ascendantTournamentSeed6","",4,0,0,0},
 {"Tournament participant 7","g_ascendantTournamentSeed7","",4,0,0,0},
 {"Tournament participant 8","g_ascendantTournamentSeed8","",4,0,0,0},
 {"Tournament participant 9","g_ascendantTournamentSeed9","",4,0,0,0},
 {"Tournament participant 10","g_ascendantTournamentSeed10","",4,0,0,0},
 {"Tournament participant 11","g_ascendantTournamentSeed11","",4,0,0,0},
 {"Tournament participant 12","g_ascendantTournamentSeed12","",4,0,0,0},
 {"Tournament participant 13","g_ascendantTournamentSeed13","",4,0,0,0},
 {"Tournament participant 14","g_ascendantTournamentSeed14","",4,0,0,0},
 {"Tournament participant 15","g_ascendantTournamentSeed15","",4,0,0,0},
 {"Tournament participant 16","g_ascendantTournamentSeed16","",4,0,0,0}
};
#define MR_SERVER_ROWS 10
#define MR_OPTION_COUNT (sizeof(mrOptions)/sizeof(mrOptions[0]))
static const char *mrTabs[5]={"MATCH","BOTS","ROTATIONS","SECURITY","ADVANCED"};
static const char *mrDifficulties[5]={"easy","normal","hard","elite","random"};
static struct {
 menuaction_s tabs[5],rows[MR_SERVER_ROWS],back,go,prev,next,maps,bots,bans,profile;
 char values[MR_OPTION_COUNT][128],profileName[32],notice[128];int tab,page,indices[MR_SERVER_ROWS],total; qboolean advanced; menuaction_s advancedButton,less,more;
} mrServer;
static void MR_ServerBuild(void);
static struct {menuframework_s menu;menuaction_s rows[10],prev,next,back,up,down;int kind,page,selected;} mrSelection;
static const char *mrModeTokens[5]={"struggle","teamrounds","brsolo","brduos","teamduel"};
static const char *mrModeLabels[5]={"Struggle","Team Rounds","Battle Royale","Battle Royale (Duos)","Team Duel (Shared Lives)"};
static int MR_OptionIndex(const char *cvar) {int i;for(i=0;i<MR_OPTION_COUNT;i++)if(!strcmp(cvar,mrOptions[i].cvar))return i;return -1;}
static char *MR_OptionValue(const char *cvar){int i=MR_OptionIndex(cvar);return i<0?mrServer.notice:mrServer.values[i];}
static void MR_ServerNotice(const char *text){Q_strncpyz(mrServer.notice,UI_SettingsText(text),sizeof(mrServer.notice));}
static qboolean MR_ModeSelected(int id) {
 char text[128],*p,*token;Q_strncpyz(text,MR_OptionValue("g_ascendantRotationModes"),sizeof(text));p=text;
 while((token=COM_Parse(&p))[0])if(!strcmp(token,mrModeTokens[id]))return qtrue;return qfalse;
}
static void MR_SelectionBuild(void);
static void MR_SelectionEvent(void *ptr,int event) {
 int id=((menucommon_s *)ptr)->id,i,j;char result[128],temp[MAX_QPATH];const char *name;
 if(event==QM_GOTFOCUS && !mrSelection.kind && id>=0 && id<10 && mrSelection.page*10+id<UI_GetNumArenas()){
  i=MR_RotationIndex(Info_ValueForKey(UI_GetArenaInfoByNumber(mrSelection.page*10+id),"map"));if(i>=0)mrSelection.selected=i;
 }
 if(event!=QM_ACTIVATED)return;
 if(trap_Cvar_VariableValue("developer"))Com_Printf("UI MR server action: %d\n",id);
 if(id==100){UI_PopMenu();return;}
 if(id==101){if(mrSelection.page)mrSelection.page--;MR_SelectionBuild();return;}
 if(id==102){if((mrSelection.page+1)*10<(mrSelection.kind?5:UI_GetNumArenas()))mrSelection.page++;MR_SelectionBuild();return;}
 if(id==103 || id==104){i=mrSelection.selected;if(i>=0&&i<mrRotationCount){j=i+(id==103?-1:1);if(j>=0&&j<mrRotationCount){Q_strncpyz(temp,mrRotation[i],sizeof(temp));Q_strncpyz(mrRotation[i],mrRotation[j],MAX_QPATH);Q_strncpyz(mrRotation[j],temp,MAX_QPATH);mrSelection.selected=j;}}return;}
 i=mrSelection.page*10+id;if(mrSelection.kind){
  result[0]=0;for(j=0;j<5;j++)if(MR_ModeSelected(j)!=(i==j)){Q_strcat(result,sizeof(result),mrModeTokens[j]);Q_strcat(result,sizeof(result)," ");}
  Q_strncpyz(MR_OptionValue("g_ascendantRotationModes"),result,128);
 }else if(i<UI_GetNumArenas()){
  name=Info_ValueForKey(UI_GetArenaInfoByNumber(i),"map");MR_RotationToggle(name);mrSelection.selected=MR_RotationIndex(name);
 }
}
static void MR_SelectionRow(void *ptr) {
 menucommon_s *item=(menucommon_s *)ptr;int i=mrSelection.page*10+item->id,rank;const char *name;char value[128];
 SF_Control(ptr);
 if(mrSelection.kind){name=UI_SettingsText(mrModeLabels[i]);Com_sprintf(value,sizeof(value),"[%s] %s",MR_ModeSelected(i)?"X":" ",name);}
 else {name=Info_ValueForKey(UI_GetArenaInfoByNumber(i),"map");rank=MR_RotationIndex(name);Com_sprintf(value,sizeof(value),"[%s] %s%s",rank>=0?"X":" ",name,rank>=0?va("   #%d",rank+1):"");}
 SF_Text(item->left+10,item->top+7,item->right-item->left-20,value,.29f,mrInk);
}
static void MR_SelectionDraw(void){SF_Background(mrSelection.kind?"SELECT MODES":"SELECT ROTATION MAPS");SF_Panel(18,84,604,355,qfalse);Menu_Draw(&mrSelection.menu);SF_Text(24,442,580,UI_SettingsText("Select to toggle. Order follows the displayed numbers."),.26f,mrInk);}
static sfxHandle_t MR_SelectionKey(int key){
 menucommon_s *item=Menu_ItemAtCursor(&mrSelection.menu);int target;
 if(key==K_JOY2||key==K_ESCAPE){UI_PopMenu();return menu_out_sound;}
 if(key==K_JOY5||key==K_JOY6){MR_SelectionEvent(key==K_JOY5?&mrSelection.prev:&mrSelection.next,QM_ACTIVATED);return menu_move_sound;}
 if(item && item->id<10 && (key==K_UPARROW||key==K_DOWNARROW)){
  target=item->id+(key==K_UPARROW?-2:2);if(target>=0&&target<10&&mrSelection.page*10+target<(mrSelection.kind?5:UI_GetNumArenas()))Menu_SetCursorToItem(&mrSelection.menu,&mrSelection.rows[target]);else Menu_SetCursorToItem(&mrSelection.menu,&mrSelection.back);return menu_move_sound;}
 if(MR_Horizontal(&mrSelection.menu,key))return menu_move_sound;
 return Menu_DefaultKey(&mrSelection.menu,key);
}
static void MR_SelectionBuild(void) {
 int i,count=mrSelection.kind?5:UI_GetNumArenas();mrSelection.menu.nitems=0;mrSelection.menu.cursor=0;
 for(i=0;i<10 && mrSelection.page*10+i<count;i++){
  SF_Button(&mrSelection.rows[i].generic,28+(i%2)*296,100+(i/2)*53,284,40,"");mrSelection.rows[i].generic.id=i;mrSelection.rows[i].generic.callback=MR_SelectionEvent;mrSelection.rows[i].generic.ownerdraw=MR_SelectionRow;Menu_AddItem(&mrSelection.menu,&mrSelection.rows[i]);}
 SF_Button(&mrSelection.prev.generic,28,380,94,30,"PREVIOUS");mrSelection.prev.generic.id=101;
 SF_Button(&mrSelection.next.generic,130,380,94,30,"NEXT");mrSelection.next.generic.id=102;
 SF_Button(&mrSelection.up.generic,232,380,116,30,"MOVE UP");mrSelection.up.generic.id=103;
 SF_Button(&mrSelection.down.generic,356,380,116,30,"MOVE DOWN");mrSelection.down.generic.id=104;
 SF_Button(&mrSelection.back.generic,480,380,130,30,"DONE");mrSelection.back.generic.id=100;
 {menuaction_s *a[5]={&mrSelection.prev,&mrSelection.next,&mrSelection.up,&mrSelection.down,&mrSelection.back};for(i=0;i<5;i++){a[i]->generic.callback=MR_SelectionEvent;Menu_AddItem(&mrSelection.menu,a[i]);}}
 if(mrSelection.kind){mrSelection.up.generic.flags|=QMF_GRAYED;mrSelection.down.generic.flags|=QMF_GRAYED;}
}
static void MR_SelectionOpen(int kind){memset(&mrSelection,0,sizeof(mrSelection));mrSelection.kind=kind;mrSelection.selected=-1;mrSelection.menu.fullscreen=qtrue;mrSelection.menu.wrapAround=qtrue;mrSelection.menu.draw=MR_SelectionDraw;mrSelection.menu.key=MR_SelectionKey;MR_SelectionBuild();UI_PushMenu(&mrSelection.menu);}
static qboolean MR_RotationChunks(char chunks[4][MAX_CVAR_VALUE_STRING]) {
 int i,chunk=0;memset(chunks,0,4*MAX_CVAR_VALUE_STRING);
 for(i=0;i<mrRotationCount;i++){if(strlen(chunks[chunk])+strlen(mrRotation[i])+2>=MAX_CVAR_VALUE_STRING)chunk++;if(chunk>=4)return qfalse;Q_strcat(chunks[chunk],MAX_CVAR_VALUE_STRING,mrRotation[i]);Q_strcat(chunks[chunk],MAX_CVAR_VALUE_STRING," ");}return qtrue;
}
static qboolean MR_TournamentOption(const mrOption_t *option) {
 return s_serveroptions.gametype==GT_TOURNAMENT
  && !strcmp(option->cvar,"g_ascendantTournamentSize");
}

static void MR_TournamentSlots(int slots) {
 const char *value=slots==16?"16":"8";
 if(atoi(MR_OptionValue("ui_hr_maxclients"))<slots)Q_strncpyz(MR_OptionValue("ui_hr_maxclients"),value,128);
 Q_strncpyz(MR_OptionValue("g_ascendantTournamentSize"),value,128);
}

static void MR_TournamentStep(int step) {
 int slots=atoi(MR_OptionValue("g_ascendantTournamentSize"));
 MR_TournamentSlots(step==0?(slots==8?16:8):step>0?16:8);
}

static qboolean MR_ServerValidate(void) {
 int i,j;char chunks[4][MAX_CVAR_VALUE_STRING];
 if(s_serveroptions.gametype==GT_TOURNAMENT)
  MR_TournamentSlots(atoi(MR_OptionValue("g_ascendantTournamentSize"))>=16?16:8);

 for(i=0;i<MR_OPTION_COUNT;i++){
  char *s=mrServer.values[i];if(mrOptions[i].type!=3)for(j=0;s[j];j++)if((unsigned char)s[j]<32 || s[j]=='"'||s[j]=='\\'||s[j]==';'){MR_ServerNotice("Remove quotes, semicolons and control characters.");return qfalse;}
  if(mrOptions[i].type==1){if(!s[0]){MR_ServerNotice("A numeric value is required.");return qfalse;}for(j=0;s[j];j++)if(s[j]<'0'||s[j]>'9'){MR_ServerNotice("A numeric value is required.");return qfalse;}
   if(atof(s)<mrOptions[i].min || atof(s)>mrOptions[i].max){MR_ServerNotice("Value outside allowed range.");return qfalse;}}
 }
 if(atoi(MR_OptionValue("g_ascendantAutoFillTarget"))>atoi(MR_OptionValue("ui_hr_maxclients")))Q_strncpyz(MR_OptionValue("g_ascendantAutoFillTarget"),MR_OptionValue("ui_hr_maxclients"),128);
 if(atoi(MR_OptionValue("g_ascendantTournamentSize"))!=8&&atoi(MR_OptionValue("g_ascendantTournamentSize"))!=16){MR_ServerNotice("Tournament size must be 8 or 16.");return qfalse;}
 if(atoi(MR_OptionValue("g_ascendantRandomMaps")) && !mrRotationCount){MR_ServerNotice("Select at least one rotation map.");return qfalse;}
 if(atoi(MR_OptionValue("g_ascendantModeRotation"))&&!MR_OptionValue("g_ascendantRotationModes")[0]){MR_ServerNotice("Select at least one mode.");return qfalse;}
 if(trap_Cvar_VariableValue("g_ascendantPowerTournament")&&atoi(MR_OptionValue("g_ascendantModeRotation"))){MR_ServerNotice("Mode rotation is unavailable in Tournament of Power.");return qfalse;}
 if(trap_Cvar_VariableValue("g_ascendantTournament")&&(atoi(MR_OptionValue("g_ascendantModeRotation"))||atoi(MR_OptionValue("g_ascendantRandomMaps")))){MR_ServerNotice("Rotation is unavailable during a tournament bracket.");return qfalse;}
 if(trap_Cvar_VariableValue("g_ascendantPowerTournament"))for(i=0;i<mrRotationCount;i++)if(!ASC_ModeMapAllowed(ASC_MAP_TOP,mrRotation[i])){MR_ServerNotice("MODE DOES NOT SUPPORT THIS MAP");return qfalse;}

 if(!MR_RotationChunks(chunks)){MR_ServerNotice("Rotation list is too long.");return qfalse;}return qtrue;
}
static void MR_ServerApply(void) {
 int i;char chunks[4][MAX_CVAR_VALUE_STRING];
 if(s_serveroptions.gametype==GT_TOURNAMENT)Q_strncpyz(MR_OptionValue("g_ascendantTournamentManual"),"0",128);
 for(i=0;i<MR_OPTION_COUNT;i++)if(strcmp(mrOptions[i].cvar,"dedicated"))trap_Cvar_Set(mrOptions[i].cvar,mrServer.values[i]);
 MR_RotationChunks(chunks);for(i=0;i<4;i++)trap_Cvar_Set(i?va("g_ascendantRotationMaps%d",i+1):"g_ascendantRotationMaps",chunks[i]);
 trap_Cvar_Set("ui_ffa_fraglimit","0");
 trap_Cvar_Set("g_ascendantRotationProgress","0");trap_Cvar_Set("g_ascendantRandomMapProgress","0");
 Q_strncpyz(s_serveroptions.hostname.field.buffer,MR_OptionValue("sv_hostname"),sizeof(s_serveroptions.hostname.field.buffer));
 Q_strncpyz(s_serveroptions.maxclients.field.buffer,MR_OptionValue("ui_hr_maxclients"),sizeof(s_serveroptions.maxclients.field.buffer));
 Q_strncpyz(s_serveroptions.fraglimit.field.buffer,"0",sizeof(s_serveroptions.fraglimit.field.buffer));
 Q_strncpyz(s_serveroptions.timelimit.field.buffer,MR_OptionValue("ui_ffa_timelimit"),sizeof(s_serveroptions.timelimit.field.buffer));
 Q_strncpyz(s_serveroptions.powerlevel.field.buffer,MR_OptionValue("ui_ffa_powerlevel"),sizeof(s_serveroptions.powerlevel.field.buffer));
 Q_strncpyz(s_serveroptions.powerlevelMaximum.field.buffer,MR_OptionValue("ui_ffa_powerlevelMaximum"),sizeof(s_serveroptions.powerlevelMaximum.field.buffer));
 Q_strncpyz(s_serveroptions.breakLimitRate.field.buffer,MR_OptionValue("ui_ffa_breakLimitRate"),sizeof(s_serveroptions.breakLimitRate.field.buffer));
 s_serveroptions.pure.curvalue=atoi(MR_OptionValue("sv_pure"));s_serveroptions.allowvote.curvalue=atoi(MR_OptionValue("g_allowVote"));s_serveroptions.friendlyfire.curvalue=atoi(MR_OptionValue("g_friendlyFire"));s_serveroptions.dedicated.curvalue=atoi(MR_OptionValue("dedicated"));
 if(trap_Cvar_VariableValue("g_ascendantTournament")){Q_strncpyz(s_serveroptions.fraglimit.field.buffer,MR_OptionValue("g_ascendantTournamentSize"),sizeof(s_serveroptions.fraglimit.field.buffer));Q_strncpyz(s_serveroptions.timelimit.field.buffer,MR_OptionValue("g_ascendantTournamentTime"),sizeof(s_serveroptions.timelimit.field.buffer));}
 if(trap_Cvar_VariableValue("g_ascendantTeamDuel"))Q_strncpyz(s_serveroptions.fraglimit.field.buffer,MR_OptionValue("g_ascendantTeamLives"),sizeof(s_serveroptions.fraglimit.field.buffer));
}
#define MR_LAST_SERVER_PROFILE "ui_lastServerProfile"
static qboolean MR_ProfileNameSafe(const char *name) {
 const char *p;
 if(!name[0] || strlen(name)>=sizeof(mrServer.profileName) || name[0]==' ' || name[strlen(name)-1]==' ')return qfalse;
 for(p=name;*p;p++)
  if(!Q_isalpha(*p) && (*p<'0'||*p>'9') && *p!='_' && *p!='-' && *p!=' ')return qfalse;
 return qtrue;
}

static qboolean MR_ProfileValuesSafe(void) {
 int i;
 for(i=0;i<MR_OPTION_COUNT;i++) {
  const char *p;
  if(mrOptions[i].type==3)continue;
  for(p=mrServer.values[i];*p;p++)if((unsigned char)*p<32 || *p=='"' || *p=='\\' || *p==';') {
   MR_ServerNotice("Remove quotes, semicolons and control characters.");
   return qfalse;
  }
 }
 return qtrue;
}

static qboolean MR_ServerProfile(const char *name,qboolean save) {
 fileHandle_t f=0;int i,j,len;char path[MAX_QPATH],line[512],chunks[4][MAX_CVAR_VALUE_STRING];static char text[16384];char *p,*token,key[96],value[256];
 if(!MR_ProfileNameSafe(name)){MR_ServerNotice("Use letters, digits, spaces, dash or underscore for the profile.");return qfalse;}
 Com_sprintf(path,sizeof(path),"configs/ascendant_%s.cfg",name);
 if(save){if(!MR_ProfileValuesSafe())return qfalse;
  if(!MR_RotationChunks(chunks)){MR_ServerNotice("Rotation list is too long.");return qfalse;}if(trap_FS_FOpenFile(path,&f,FS_WRITE)<0||!f){MR_ServerNotice("Could not write profile.");return qfalse;}
  Q_strncpyz(line,"// Ascendant menu profile. Passwords are not stored.\n",sizeof(line));trap_FS_Write(line,strlen(line),f);
  for(i=0;i<MR_OPTION_COUNT;i++)if(mrOptions[i].type!=3){Com_sprintf(line,sizeof(line),"set %s \"%s\"\n",mrOptions[i].cvar,mrServer.values[i]);trap_FS_Write(line,strlen(line),f);}
  for(i=0;i<4;i++){Com_sprintf(line,sizeof(line),"set g_ascendantRotationMaps%s \"%s\"\n",i?va("%d",i+1):"",chunks[i]);trap_FS_Write(line,strlen(line),f);}trap_FS_FCloseFile(f);MR_ServerNotice("Profile saved. Passwords are not stored.");
 }else{len=trap_FS_FOpenFile(path,&f,FS_READ);if(len<=0||len>=sizeof(text)){if(f)trap_FS_FCloseFile(f);MR_ServerNotice("Profile not found or too large.");return qfalse;}trap_FS_Read(text,len,f);text[len]=0;trap_FS_FCloseFile(f);p=text;mrRotationCount=0;
  while((token=COM_Parse(&p))[0]){if(strcmp(token,"set")){while(p&&*p&&*p!='\n')p++;continue;}Q_strncpyz(key,COM_Parse(&p),sizeof(key));Q_strncpyz(value,COM_Parse(&p),sizeof(value));i=MR_OptionIndex(key);if(i>=0 && mrOptions[i].type!=3)Q_strncpyz(mrServer.values[i],value,128);
   for(j=0;j<4;j++)if(!strcmp(key,j?va("g_ascendantRotationMaps%d",j+1):"g_ascendantRotationMaps")){char *s=value;while((token=COM_Parse(&s))[0])if(MR_MapSafe(token)&&MR_RotationIndex(token)<0&&mrRotationCount<128)Q_strncpyz(mrRotation[mrRotationCount++],token,MAX_QPATH);}}
  if(s_serveroptions.gametype==GT_TOURNAMENT)MR_TournamentSlots(atoi(MR_OptionValue("g_ascendantTournamentSize"))>=16?16:8);
  MR_ServerNotice("Profile loaded into draft.");}
 if(name!=mrServer.profileName) Q_strncpyz(mrServer.profileName,name,sizeof(mrServer.profileName));
 trap_Cvar_Set(MR_LAST_SERVER_PROFILE,name);
 return qtrue;
}
#define MR_PROFILE_ROWS 6
#define MR_PROFILE_LIMIT 128
static struct {
 menuframework_s menu;
 menuaction_s rows[MR_PROFILE_ROWS],name,save,back,prev,next;
 char names[MR_PROFILE_LIMIT][32],draftName[32];
 int count,page;
} mrServerProfiles;
static void MR_ServerProfilesBuild(void);
static void MR_ServerSavedProfileRow(void *ptr) {
 menucommon_s *item=ptr;
 qboolean active=!Q_stricmp(item->name,mrServer.profileName);
 SF_ButtonFace(item,active);
 SF_Text(item->left+10,item->top+9,item->right-item->left-20,item->name,.30f,
         active||SF_Focused(item)?mrInk:mrCyan);
}

static void MR_ServerProfilesList(void) {
 static char files[8192];
 const char *prefix="ascendant_";
 char *file=files,name[32];
 int i,j,count,length;
 count=trap_FS_GetFileList("configs","cfg",files,sizeof(files));
 mrServerProfiles.count=0;
 for(i=0;i<count && mrServerProfiles.count<MR_PROFILE_LIMIT;i++,file+=length+1){
  length=strlen(file);
  if(length<=14 || length>=14+sizeof(name) || Q_stricmpn(file,prefix,10) ||
     Q_stricmp(file+length-4,".cfg"))continue;
  Q_strncpyz(name,file+10,length-13);
  if(!MR_ProfileNameSafe(name))continue;
  for(j=mrServerProfiles.count;j>0 && Q_stricmp(name,mrServerProfiles.names[j-1])<0;j--)
   Q_strncpyz(mrServerProfiles.names[j],mrServerProfiles.names[j-1],sizeof(name));
  Q_strncpyz(mrServerProfiles.names[j],name,sizeof(name));
  mrServerProfiles.count++;
 }
}
static void MR_ServerCreateProfile(void) {
 char path[MAX_QPATH];
 char *name=mrServerProfiles.draftName,*end;
 while(*name==' ')name++;
 end=name+strlen(name);
 while(end>name && end[-1]==' ')*--end=0;
 if(MR_ProfileNameSafe(name)){
  Com_sprintf(path,sizeof(path),"configs/ascendant_%s.cfg",name);
  if(trap_FS_FOpenFile(path,NULL,FS_READ)){
   MR_ServerNotice("A profile with that name already exists.");
   return;
  }
 }
 if(MR_ServerProfile(name,qtrue)){
  int i;
  MR_ServerProfilesList();
  for(i=0;i<mrServerProfiles.count;i++)if(!Q_stricmp(mrServerProfiles.names[i],mrServer.profileName))break;
  mrServerProfiles.page=i/MR_PROFILE_ROWS;
  MR_ServerProfilesBuild();
  if(i<mrServerProfiles.count)Menu_SetCursorToItem(&mrServerProfiles.menu,&mrServerProfiles.rows[i%MR_PROFILE_ROWS]);
 }
}
static void MR_ServerProfilesEvent(void *ptr,int event) {
 menucommon_s *item=ptr;
 if(event!=QM_ACTIVATED)return;
 switch(item->id){
 case 100:UI_PopMenu();break;
 case 101:
  mrServerProfiles.draftName[0]=0;
  MR_EditOpenWithApply(mrServerProfiles.draftName,sizeof(mrServerProfiles.draftName),MR_ServerCreateProfile);
  break;
 case 102:
  if(mrServer.profileName[0])MR_ServerProfile(mrServer.profileName,qtrue);
  break;
 case 103:case 104:
  mrServerProfiles.page+=item->id==103?-1:1;
  MR_ServerProfilesBuild();
  break;
 default:
  if(MR_ServerProfile(mrServerProfiles.names[mrServerProfiles.page*MR_PROFILE_ROWS+item->id],qfalse)){
   MR_ServerBuild();
   UI_PopMenu();
  }
  break;
 }
}
static void MR_ServerProfilesDraw(void) {
 SF_Background("SERVER PROFILES");
 SF_Panel(106,85,428,346,qfalse);
 SF_Text(124,106,386,UI_SettingsText("Saved profiles"),.33f,mrInk);
 if(!mrServerProfiles.count)
  SF_Text(124,143,392,UI_SettingsText("No saved profiles"),.28f,mrInk);
 SF_Line(124,325,392);
 if(mrServer.notice[0])SF_Text(124,377,392,mrServer.notice,.26f,mrGold);
 Menu_Draw(&mrServerProfiles.menu);
}
static sfxHandle_t MR_ServerProfilesKey(int key) {
 if(key==K_ESCAPE||key==K_JOY2){UI_PopMenu();return menu_out_sound;}
 if(MR_Navigate(&mrServerProfiles.menu,key))return menu_move_sound;
 return Menu_DefaultKey(&mrServerProfiles.menu,key);
}
static void MR_ServerProfilesAdd(menuaction_s *action,int id,int x,int y,int w,int h,const char *label) {
 SF_Button(&action->generic,x,y,w,h,label);
 action->generic.id=id;
 action->generic.callback=MR_ServerProfilesEvent;
 Menu_AddItem(&mrServerProfiles.menu,action);
}
static void MR_ServerProfilesBuild(void) {
 int i,index,start;
 menuframework_s *menu=&mrServerProfiles.menu;
 menu->nitems=0;menu->cursor=0;
 mrServerProfiles.page=(int)Com_Clamp(0,mrServerProfiles.count?(mrServerProfiles.count-1)/MR_PROFILE_ROWS:0,mrServerProfiles.page);
 start=mrServerProfiles.page*MR_PROFILE_ROWS;
 for(i=0;i<MR_PROFILE_ROWS && start+i<mrServerProfiles.count;i++){
  index=start+i;
  MR_ServerProfilesAdd(&mrServerProfiles.rows[i],i,124,131+i*31,392,28,"");
  mrServerProfiles.rows[i].generic.name=mrServerProfiles.names[index];
  mrServerProfiles.rows[i].generic.ownerdraw=MR_ServerSavedProfileRow;
 }
 if(start>0)MR_ServerProfilesAdd(&mrServerProfiles.prev,103,430,98,38,26,"<");
 if(start+MR_PROFILE_ROWS<mrServerProfiles.count)MR_ServerProfilesAdd(&mrServerProfiles.next,104,478,98,38,26,">");
 MR_ServerProfilesAdd(&mrServerProfiles.name,101,124,336,238,32,"NEW PROFILE");
 if(mrServer.profileName[0])MR_ServerProfilesAdd(&mrServerProfiles.save,102,373,336,143,32,"SAVE PROFILE");
 MR_ServerProfilesAdd(&mrServerProfiles.back,100,408,397,108,25,"BACK");
}
static void MR_ServerProfilesOpen(void) {
 memset(&mrServerProfiles,0,sizeof(mrServerProfiles));
 mrServer.notice[0]=0;
 mrServerProfiles.menu.fullscreen=qtrue;
 mrServerProfiles.menu.wrapAround=qtrue;
 mrServerProfiles.menu.draw=MR_ServerProfilesDraw;
 mrServerProfiles.menu.key=MR_ServerProfilesKey;
 MR_ServerProfilesList();
 MR_ServerProfilesBuild();
 UI_PushMenu(&mrServerProfiles.menu);
}
static void MR_ServerEvent2(void *ptr,int event) {
 int id=((menucommon_s *)ptr)->id,i,type,v;const mrOption_t *option;
 if(event!=QM_ACTIVATED)return;
 if(trap_Cvar_VariableValue("developer"))Com_Printf("UI MR settings action: %d\n",id);
 if(id==312||id==313){int count=atoi(MR_OptionValue("ui_hr_maxclients"));Com_sprintf(MR_OptionValue("ui_hr_maxclients"),128,"%d",(int)Com_Clamp(1,64,count+(id==312?-1:1)));return;}
 if(id==310){mrServer.advanced=!mrServer.advanced;mrServer.page=0;MR_ServerBuild();return;}
 if(id>=100 && id<105){mrServer.tab=id-100;mrServer.page=0;MR_ServerBuild();return;}
 if(id>=200 && id<200+MR_SERVER_ROWS){i=mrServer.indices[id-200];option=&mrOptions[i];type=option->type;
  mrServer.notice[0]=0;
  if(MR_TournamentOption(option)){MR_TournamentStep(0);return;}
  if(type==2){
   if(!atoi(mrServer.values[i]) && ((!strcmp(option->cvar,"g_ascendantModeRotation")&&trap_Cvar_VariableValue("g_ascendantPowerTournament")) || ((!strcmp(option->cvar,"g_ascendantModeRotation")||!strcmp(option->cvar,"g_ascendantRandomMaps"))&&trap_Cvar_VariableValue("g_ascendantTournament")))){MR_ServerNotice("Rotation is unavailable during a tournament bracket.");return;}
   Com_sprintf(mrServer.values[i],128,"%d",!atoi(mrServer.values[i]));
   if(!strcmp(option->cvar,"g_ascendantTournamentManual")){
    MR_ServerBuild();
    Menu_SetCursorToItem(&s_serveroptions.menu,ptr);
   }
   return;}
  if(type==5||type==7){Com_sprintf(mrServer.values[i],128,"%d",(atoi(mrServer.values[i])+1)%3);return;}
  if(type==4){for(v=0;v<5;v++)if(!strcmp(mrServer.values[i],mrDifficulties[v]))break;Q_strncpyz(mrServer.values[i],mrDifficulties[(v+1)%5],128);return;}
  if(type==6){MR_SelectionOpen(1);return;}
  MR_EditOpen(mrServer.values[i],type==1?7:128,type==3);return;
 }
 switch(id){
 case 300:if(mrServer.advanced){mrServer.advanced=qfalse;MR_ServerBuild();}else UI_PopMenu();break;
 case 301:if(MR_ServerValidate()){if(!MR_OptionValue("sv_hostname")[0])Q_strncpyz(MR_OptionValue("sv_hostname"),"Ascendant Server",128);MR_ServerApply();ServerOptions_Start();}break;
 case 304:if(mrServer.page>0)mrServer.page--;MR_ServerBuild();break;
 case 305:if((mrServer.page+1)*MR_SERVER_ROWS<mrServer.total)mrServer.page++;MR_ServerBuild();break;
 case 306:MR_SelectionOpen(0);break;
 case 307:trap_Cvar_SetValue("ui_hr_tournamentSize",atoi(MR_OptionValue("g_ascendantTournamentSize")));trap_Cvar_SetValue("ui_hr_maxclients",atoi(MR_OptionValue("ui_hr_maxclients")));trap_Cvar_SetValue("ui_hr_dedicated",atoi(MR_OptionValue("dedicated"))!=0);UI_HeadBotsMenuWithDifficulty(qfalse,MR_OptionValue("g_ascendantBotDifficulty"));break;
 case 308:Ban_Open();break;
 case 309:MR_ServerProfilesOpen();break;
 }
}
static void MR_ServerRow(void *ptr) {
 menucommon_s *item=(menucommon_s *)ptr;int i=mrServer.indices[item->id-200];char value[160];const mrOption_t *o=&mrOptions[i];qboolean focus=SF_Focused(item);
Q_strncpyz(value,mrServer.values[i],sizeof(value));
 if(o->type==3){int n;for(n=0;value[n];n++)value[n]='*';}
 if(o->type==7)Q_strncpyz(value,UI_SettingsText(atoi(value)==0?"OFF":atoi(value)==1?"Automatic rain":"Continuous rain"),sizeof(value));
 if(o->type==5)Q_strncpyz(value,UI_SettingsText(atoi(value)==0?"NO":atoi(value)==1?"LAN":"Internet"),sizeof(value));
 if(o->type==4)Q_strncpyz(value,UI_SettingsText(mrServer.values[i]),sizeof(value));
 if(o->type==6){int j,count=0;for(j=0;j<5;j++)if(MR_ModeSelected(j))count++;Com_sprintf(value,sizeof(value),"%d %s",count,UI_SettingsText("MODES SELECTED"));}
 if(!mrServer.advanced){
  const char *label=o->label;
  if(item->id==200)label="PLAYERS";
  if(item->id==202)label="Difficulty";
  if(item->parent->cursor==item->menuPosition)UI_FillRect(82,item->top+6,1,item->bottom-item->top-12,mrGold);
  SF_Line(82,item->bottom,272);
  SF_Text(86,item->top+10,item->id==203?132:142,UI_SettingsText(label),.34f,mrInk);
  if(o->type==2){SF_Toggle(313,item->top+5,atoi(value)!=0);return;}
  if(o->type==1){SF_Art(289,item->top+6,35,22,"mini",NULL);SF_Text(298,item->top+11,25,value,.34f,mrInk);return;}
  if(o->type==4){SF_Text(264,item->top+10,14,"<",.4f,mrCyan);SF_Text(280,item->top+10,54,value,.34f,mrInk);SF_Text(340,item->top+10,12,">",.4f,mrCyan);return;}
  SF_Art(225,item->top+5,125,24,"input",NULL);SF_Text(232,item->top+11,111,value,.30f,mrInk);
  if(uis.scaleX/uis.scaleY<1.15f)SF_Text(86,item->top+27,130,UI_SettingsText("Optional"),.20f,mrInk);
  else SF_Text(199,item->top+12,24,va("(%s)",UI_SettingsText("Optional")),.20f,mrInk);return;
 }
 if(focus)SF_ButtonFace(item,qfalse);
 SF_Line(item->left+8,item->bottom,item->right-item->left-16);
 SF_Text(item->left+10,item->top+6,166,UI_SettingsText(o->label),.29f,focus?mrInk:mrInk);
 if(o->type==2)SF_Toggle(item->right-45,item->top+1,atoi(value)!=0);
 else SF_Text(item->left+180,item->top+6,item->right-item->left-196,value[0]?value:UI_SettingsText("Not set"),.29f,focus?mrInk:mrCyan);
}
static void SF_ModeInfo(void){
 SF_Text(86,169,140,UI_SettingsText("Game Type:"),.34f,mrInk);
 SF_Text(232,169,119,gametype_items[s_startserver.gametype.curvalue],.34f,mrInk);
 SF_Line(82,190,272);
}
static void SF_AdvancedRow(void *ptr){
 menucommon_s *item=(menucommon_s*)ptr;
 SF_ButtonFace(item,qfalse);SF_Icon(87,351,16,"gear",mrCyan);
 SF_Text(108,350,216,UI_SettingsText("Advanced settings"),.35f,mrInk);
 SF_Text(108,371,230,UI_SettingsText("Rules - Rotation - Security - Profiles"),.23f,mrInk);
 SF_Icon(340,354,13,"chevron",mrInk);
}
static void SF_StartRow(void *ptr){
 menucommon_s *item=(menucommon_s*)ptr;char family[16];
 SF_ButtonFace(item,qfalse);
 SF_Text(item->left+12,item->top+13,124,UI_SettingsText("START MATCH"),.36f,mrInk);
 trap_Cvar_VariableStringBuffer("in_lastInputFamily",family,sizeof(family));
 if(!strcmp(family,"xbox")||!strcmp(family,"ps")){
 SF_Art(item->right-40,item->top+9,31,20,"input",NULL);SF_Text(item->right-36,item->top+15,23,!strcmp(family,"ps")?"OPTIONS":"START",.22f,mrInk);}
}
static void MR_ServerDraw(void) {
 SF_Background("CREATE MATCH");if(!mrServer.advanced)SF_Steps(2);
 if(!mrServer.advanced){
  SF_Panel(70,115,296,280,qfalse);SF_Panel(372,115,198,280,qfalse);
  SF_Text(86,130,130,UI_SettingsText("Basic settings"),.40f,mrInk);
  SF_Line(82,153,272);
  SF_ModeInfo();
  SF_Text(385,132,173,s_serveroptions.mapnamebuffer,.52f,mrInk);
  SF_Text(385,151,173,gametype_items[s_startserver.gametype.curvalue],.30f,mrInk);
  UI_DrawHandlePic(382,170,178,110,trap_R_RegisterShaderNoMip(s_serveroptions.mappic.generic.name));
  Menu_Draw(&s_serveroptions.menu);
  if(mrServer.notice[0])SF_Text(70,417,500,mrServer.notice,.27f,mrGold);
  return;
 }

SF_Panel(18,122,166,282,qfalse);SF_Panel(196,122,426,282,qfalse);
 UI_DrawHandlePic(25,132,152,96,trap_R_RegisterShaderNoMip(s_serveroptions.mappic.generic.name));
 SF_Text(26,239,148,MR_OptionValue("sv_hostname"),.34f,mrInk);SF_Text(26,264,148,s_serveroptions.mapnamebuffer,.3f,mrCyan);
 SF_Text(26,287,148,va("%s: %s",UI_SettingsText("PLAYERS"),MR_OptionValue("ui_hr_maxclients")),.26f,mrInk);
 if(atoi(MR_OptionValue("g_ascendantAutoFill")))SF_Text(26,310,148,UI_SettingsText("Autofill"),.25f,mrCyan);
 if(mrRotationCount)SF_Text(26,333,148,va("%s: %d",UI_SettingsText("Rotation maps"),mrRotationCount),.25f,mrInk);
 if(mrServer.tab!=1 && trap_Cvar_VariableValue("g_ascendantPowerTournament"))SF_Text(26,357,148,UI_SettingsText("Tournament of Power: 30 min"),.26f,mrGold);
 Menu_Draw(&s_serveroptions.menu);
 if(mrServer.total>MR_SERVER_ROWS)SF_Text(205,389,230,va("%d / %d",mrServer.page+1,(mrServer.total+MR_SERVER_ROWS-1)/MR_SERVER_ROWS),.25f,mrCyan);
 if(mrServer.notice[0])SF_Text(196,405,426,mrServer.notice,.25f,mrGold);
 else {menucommon_s *item=Menu_ItemAtCursor(&s_serveroptions.menu);char line[128];
  line[0]=0;
  if(item&&item->id>=200&&item->id<200+MR_SERVER_ROWS){const mrOption_t *o=&mrOptions[mrServer.indices[item->id-200]];if(o->type==1)Com_sprintf(line,sizeof(line),"%s: %d - %d",UI_SettingsText("Allowed range"),(int)o->min,(int)o->max);}
  SF_Text(196,405,426,line,.25f,mrCyan);}
}
static sfxHandle_t MR_ServerKey(int key) {
 menucommon_s *item=Menu_ItemAtCursor(&s_serveroptions.menu);int i,type,delta,v;
 if(mrServer.advanced && (key==K_JOY5 || key==K_JOY6)){mrServer.tab=(mrServer.tab+(key==K_JOY5?4:1))%5;mrServer.page=0;MR_ServerBuild();return menu_move_sound;}
 if(key==K_JOY8){MR_ServerEvent2(&mrServer.go,QM_ACTIVATED);return menu_move_sound;}
 if(key==K_JOY2 || key==K_ESCAPE){MR_ServerEvent2(&mrServer.back,QM_ACTIVATED);return menu_out_sound;}
 if(key==K_JOY10){Menu_SetCursorToItem(&s_serveroptions.menu,&mrServer.go);return menu_move_sound;}
 if(mrServer.advanced&&item&&item->id==200&&key==K_UPARROW){Menu_SetCursorToItem(&s_serveroptions.menu,&mrServer.tabs[mrServer.tab]);return menu_move_sound;}
 if(item&&item->id>=100&&item->id<105&&key==K_DOWNARROW){Menu_SetCursorToItem(&s_serveroptions.menu,&mrServer.rows[0]);return menu_move_sound;}
 if(item&&item->id>=200&&item->id<200+MR_SERVER_ROWS&&(key==K_LEFTARROW||key==K_RIGHTARROW)){
  i=mrServer.indices[item->id-200];type=mrOptions[i].type;delta=key==K_LEFTARROW?-1:1;
  if(MR_TournamentOption(&mrOptions[i])){MR_TournamentStep(delta);return menu_move_sound;}
  if(type==1){v=atoi(mrServer.values[i])+delta;if(!strcmp(mrOptions[i].cvar,"g_ascendantTournamentSize"))v=delta>0?16:8;Com_sprintf(mrServer.values[i],128,"%d",(int)Com_Clamp(mrOptions[i].min,mrOptions[i].max,v));return menu_move_sound;}
  if(type==4){for(v=0;v<5;v++)if(!strcmp(mrServer.values[i],mrDifficulties[v]))break;Q_strncpyz(mrServer.values[i],mrDifficulties[(v+delta+5)%5],128);return menu_move_sound;}
  if(type==5||type==7){Com_sprintf(mrServer.values[i],128,"%d",(atoi(mrServer.values[i])+delta+3)%3);return menu_move_sound;}
  if(type==2){MR_ServerEvent2(item,QM_ACTIVATED);return menu_move_sound;}
 }
 if(MR_Navigate(&s_serveroptions.menu,key))return menu_move_sound;
 return Menu_DefaultKey(&s_serveroptions.menu,key);
}
static void MR_ServerTabDraw(void *ptr) {
 menucommon_s *item=ptr;
 SF_ButtonFace(item,item->id==100+mrServer.tab);
 SF_Text(item->left+10,item->top+10,item->right-item->left-20,item->name,.33f,
         item->id==100+mrServer.tab||SF_Focused(item)?mrInk:mrCyan);
}
static qboolean MR_ServerOptionVisible(const mrOption_t *option) {
 if(option->tab!=mrServer.tab)return qfalse;
 if(!Q_stricmpn(option->cvar,"g_ascendantTournamentSeed",25)||
    !strcmp(option->cvar,"g_ascendantTournamentManual"))return qfalse;
 return qtrue;
}
static void MR_ServerBuild(void) {
 int i,n=0,row=0;menuframework_s *menu=&s_serveroptions.menu;menu->nitems=0;menu->cursor=0;
 if(!mrServer.advanced){
  const char *basic[]={"ui_hr_maxclients","g_ascendantAutoFill","g_ascendantBotDifficulty","sv_hostname"};
  SF_Button(&mrServer.less.generic,267,200,19,22,"-");mrServer.less.generic.id=312;mrServer.less.generic.callback=MR_ServerEvent2;Menu_AddItem(menu,&mrServer.less);
  SF_Button(&mrServer.more.generic,329,200,19,22,"+");mrServer.more.generic.id=313;mrServer.more.generic.callback=MR_ServerEvent2;Menu_AddItem(menu,&mrServer.more);
  for(row=0;row<4;row++){mrServer.indices[row]=MR_OptionIndex(basic[row]);SF_Button(&mrServer.rows[row].generic,82,194+row*34,272,row==3?40:34,"");mrServer.rows[row].generic.id=200+row;mrServer.rows[row].generic.callback=MR_ServerEvent2;mrServer.rows[row].generic.ownerdraw=MR_ServerRow;Menu_AddItem(menu,&mrServer.rows[row]);}
  SF_Button(&mrServer.advancedButton.generic,82,344,272,44,"");mrServer.advancedButton.generic.id=310;mrServer.advancedButton.generic.callback=MR_ServerEvent2;mrServer.advancedButton.generic.ownerdraw=SF_AdvancedRow;Menu_AddItem(menu,&mrServer.advancedButton);
  SF_Button(&mrServer.go.generic,382,341,178,39,"START MATCH");mrServer.go.generic.id=301;mrServer.go.generic.callback=MR_ServerEvent2;mrServer.go.generic.ownerdraw=SF_StartRow;Menu_AddItem(menu,&mrServer.go);
  SF_Button(&mrServer.back.generic,22,410,84,25,"BACK");mrServer.back.generic.id=300;mrServer.back.generic.callback=MR_ServerEvent2;Menu_AddItem(menu,&mrServer.back);
  Menu_SetCursorToItem(menu,&mrServer.go);return;
 }
 for(i=0;i<5;i++){SF_Button(&mrServer.tabs[i].generic,18+i*122,80,116,32,mrTabs[i]);mrServer.tabs[i].generic.ownerdraw=MR_ServerTabDraw;mrServer.tabs[i].generic.id=100+i;mrServer.tabs[i].generic.callback=MR_ServerEvent2;Menu_AddItem(menu,&mrServer.tabs[i]);}
 for(i=0;i<MR_OPTION_COUNT;i++)if(MR_ServerOptionVisible(&mrOptions[i])){if(n>=mrServer.page*MR_SERVER_ROWS && n<(mrServer.page+1)*MR_SERVER_ROWS){mrServer.indices[row]=i;SF_Button(&mrServer.rows[row].generic,204,130+row*24,410,24,"");mrServer.rows[row].generic.id=200+row;mrServer.rows[row].generic.callback=MR_ServerEvent2;mrServer.rows[row].generic.ownerdraw=MR_ServerRow;Menu_AddItem(menu,&mrServer.rows[row]);row++;}n++;}
 mrServer.total=n;
 {menuaction_s *actions[]={&mrServer.back,&mrServer.go,&mrServer.prev,&mrServer.next,&mrServer.maps,&mrServer.bots,&mrServer.bans,&mrServer.profile};
 const char *labels[]={"BASIC SETTINGS","START MATCH","<",">","SELECT MAPS","CONFIGURE BOTS","BAN CHARACTERS","SERVER PROFILES"};
 const int ids[]={300,301,304,305,306,307,308,309};
 const int xs[]={18,482,530,576,26,26,26,136},ys[]={416,416,374,374,365,342,374,416};
 const int widths[]={110,140,38,38,150,150,150,140};
 for(i=0;i<8;i++){
  if((i==2 && !mrServer.page)||(i==3 && (mrServer.page+1)*MR_SERVER_ROWS>=n)||
     (i==4 && mrServer.tab!=2)||((i==5||i==6)&&mrServer.tab!=1))continue;
  SF_Button(&actions[i]->generic,xs[i],ys[i],widths[i],i==2||i==3?23:30,labels[i]);
  actions[i]->generic.id=ids[i];actions[i]->generic.callback=MR_ServerEvent2;
  Menu_AddItem(menu,actions[i]);
 }}
 Menu_SetCursorToItem(menu,row?&mrServer.rows[0]:&mrServer.tabs[mrServer.tab]);
}
static void MR_ServerInit(void) {
 char lastProfile[32];
 int i;static const int modes[]={1,2,4,5,3,7,6};trap_Cvar_SetValue("ui_hr_mode",modes[(int)Com_Clamp(0,6,s_startserver.gametype.curvalue)]);memset(&mrServer,0,sizeof(mrServer));MR_RotationLoad();
 for(i=0;i<MR_OPTION_COUNT;i++){trap_Cvar_VariableStringBuffer(mrOptions[i].cvar,mrServer.values[i],128);if(!mrServer.values[i][0]&&mrOptions[i].type!=3)Q_strncpyz(mrServer.values[i],mrOptions[i].fallback,128);}
 for(i=0;i<MR_OPTION_COUNT;i++)if(mrOptions[i].type==1)Com_sprintf(mrServer.values[i],128,"%d",(int)Com_Clamp(mrOptions[i].min,mrOptions[i].max,atof(mrServer.values[i])));
 trap_Cvar_Register(NULL,MR_LAST_SERVER_PROFILE,"",CVAR_ARCHIVE);
 trap_Cvar_VariableStringBuffer(MR_LAST_SERVER_PROFILE,lastProfile,sizeof(lastProfile));
 if(lastProfile[0]){
  if(!MR_ServerProfile(lastProfile,qfalse))trap_Cvar_Set(MR_LAST_SERVER_PROFILE,"");
  mrServer.notice[0]=0;
 }
 if(trap_Cvar_VariableValue("g_ascendantPowerTournament"))Q_strncpyz(MR_OptionValue("ui_ffa_timelimit"),"30",128);
 if(trap_Cvar_VariableValue("g_ascendantPowerTournament") || trap_Cvar_VariableValue("g_ascendantTournament"))Q_strncpyz(MR_OptionValue("g_ascendantModeRotation"),"0",128);
 if(trap_Cvar_VariableValue("g_ascendantTournament"))Q_strncpyz(MR_OptionValue("g_ascendantRandomMaps"),"0",128);
 if(s_serveroptions.gametype==GT_TOURNAMENT)MR_TournamentSlots(atoi(MR_OptionValue("g_ascendantTournamentSize"))>=16?16:8);
 s_serveroptions.menu.adaptiveSideButtons=qfalse;s_serveroptions.menu.draw=MR_ServerDraw;s_serveroptions.menu.key=MR_ServerKey;MR_ServerBuild();
}
void UI_MenuRemakeReview(int page) {
 UI_StartServerMenu(qtrue);if(page<0){MR_ModeOpen(NULL,QM_ACTIVATED);return;}if(page && s_startserver.nummaps){UI_ServerOptionsMenu(qtrue);mrServer.tab=(int)Com_Clamp(0,4,page-1);MR_ServerBuild();}
}
