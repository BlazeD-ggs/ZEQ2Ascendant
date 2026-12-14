/* The admin edits a draft. The server atomically saves or starts it. */
enum {
 TL_SEAT=120, TL_VIEWER=140, TL_BENCH=148, TL_PREV, TL_NEXT,
 TL_SIZE, TL_LENGTH, TL_DELAY, TL_SAVE, TL_START, TL_RULES, TL_ADD_BOT, TL_MY_FIGHTER
};

static qboolean TL_Editable(void) {
 return sa.actualMode==7 && sa.schema>=3 && sa.bracketPhase==ASC_TOURNEY_CHECKIN
  && strcmp(sa.state,"waiting")!=0;
}

static void TL_CardName(int client,char *name,int size) {
 char data[MAX_INFO_STRING];
 if(client<0){Q_strncpyz(name,UI_SettingsText("OPEN SLOT"),size);return;}
 SA_Player(client,data,sizeof(data));
 if(client>=ASC_TOURNAMENT_ENTRY_BASE && data[0]){
  char owner[MAX_QPATH],model[MAX_QPATH],*slash;
  int person=atoi(Info_ValueForKey(data,"person"));
  if(person)Com_sprintf(owner,sizeof(owner),UI_SettingsText("Player %d"),person);
  else Q_strncpyz(owner,Info_ValueForKey(data,"name"),sizeof(owner));
  Q_strncpyz(model,Info_ValueForKey(data,"model"),sizeof(model));
  if((slash=strchr(model,'/'))!=NULL)*slash=0;
  Com_sprintf(name,size,"%s / %s",owner,model);
 }else Q_strncpyz(name,Info_ValueForKey(data,"n"),size);
 Q_CleanStr(name);
 if(!name[0])Q_strncpyz(name,UI_SettingsText("OPEN SLOT"),size);
}

static void TL_Pool(void) {
 char data[MAX_INFO_STRING];
 int client,i,cap;
 trap_GetConfigString(CS_ASCENDANT_TOURNAMENT,data,sizeof(data));
 cap=atoi(Info_ValueForKey(data,"cap"));
 sa.viewerCount=0;
 for(client=0;client<MAX_CLIENTS+(cap?ASC_TOURNAMENT_ENTRIES:0);client++){
  SA_Player(client,data,sizeof(data));
  if(!data[0] || (cap&&client<MAX_CLIENTS&&!atoi(Info_ValueForKey(data,"bot"))))continue;
  for(i=0;i<sa.bracketSize && sa.bracketSlots[i]!=client;i++){}
  if(i==sa.bracketSize)sa.viewers[sa.viewerCount++]=client;
 }
 if(sa.viewerPage*8>=sa.viewerCount)sa.viewerPage=sa.viewerCount?(sa.viewerCount-1)/8:0;
}

static int TL_Client(int id) {
 if(id>=TL_SEAT && id<TL_SEAT+sa.bracketSize)return sa.bracketSlots[id-TL_SEAT];
 if(id>=TL_VIEWER && id<TL_VIEWER+8 && sa.viewerPage*8+id-TL_VIEWER<sa.viewerCount)
  return sa.viewers[sa.viewerPage*8+id-TL_VIEWER];
 return -1;
}

static qboolean TL_Target(int id) {
 return (id>=TL_SEAT && id<TL_SEAT+sa.bracketSize) ||
        (id>=TL_VIEWER && id<TL_VIEWER+8) || id==TL_BENCH;
}

static void TL_KeepFocus(int id) {
 int i;
 SA_Build();
 for(i=0;i<sa.used;i++)if(sa.controls[i].generic.id==id){
  Menu_SetCursorToItem(&sa.menu,&sa.controls[i]);return;
 }
}

static void TL_Select(int id) {
 int client=TL_Client(id),from=-1,to=-1,i;
 char data[MAX_INFO_STRING];
 if(!TL_Editable() || !TL_Target(id))return;
 if(sa.picked<0){sa.picked=client;return;}
 if(sa.picked==client){sa.picked=-1;return;}
 for(i=0;i<sa.bracketSize;i++){
  if(sa.bracketSlots[i]==sa.picked)from=i;
  if(client>=0 && sa.bracketSlots[i]==client)to=i;
 }
 if(id>=TL_SEAT && id<TL_SEAT+sa.bracketSize)to=id-TL_SEAT;
 if(from<0 && to<0)return;
 if(to>=0){
  if(from>=0){sa.bracketSlots[from]=sa.bracketSlots[to];sa.bracketSessions[from]=sa.bracketSessions[to];}
  SA_Player(sa.picked,data,sizeof(data));
  sa.bracketSlots[to]=sa.picked;
  sa.bracketSessions[to]=atoi(Info_ValueForKey(data,"session"));
 }else{
  sa.bracketSlots[from]=client;
  SA_Player(client,data,sizeof(data));
  sa.bracketSessions[from]=client<0?0:atoi(Info_ValueForKey(data,"session"));
 }
 sa.picked=-1;sa.bracketDirty=qtrue;
 TL_KeepFocus(id);
}

static int TL_SeatedCount(void) {
 int i,count=0;
 for(i=0;i<sa.bracketSize;i++)if(sa.bracketSlots[i]>=0)count++;
 return count;
}

static void TL_Submit(qboolean start) {
 char roster[384],info[MAX_INFO_STRING];int i;
 trap_GetConfigString(CS_ASCENDANT_TOURNAMENT,info,sizeof(info));
 roster[0]=0;
 for(i=0;i<sa.bracketSize;i++){
  Q_strcat(roster,sizeof(roster),va("%s%d:%d",i?",":"",sa.bracketSlots[i],sa.bracketSessions[i]));
 }
 if(start && TL_SeatedCount()<2 && !atoi(Info_ValueForKey(info,"fill"))){trap_Cvar_Set("ui_adminMessage","TOURNAMENT NEEDS TWO FIGHTERS");return;}
 sa.picked=-1;
 SA_Request("lobby",va("%s %d %d %d %d %d",roster,sa.bracketSize,sa.bracketRevision,
  sa.bracketSeconds,sa.bracketDelay,start));
}

enum { TR_CAP,TR_PEOPLE,TR_SHARED,TR_FILL,TR_SAVE,TR_NEXT,TR_BACK,TR_MINUS,TR_PLUS=TR_MINUS+3 };
static struct {
 menuframework_s menu;
 menuaction_s fields[13];
 int cap,people,shared,fill,originalCap;
} tournamentRules;

static char tournamentNumber[12];
static int tournamentNumberId;
static const int tournamentNumericRows[]={TR_CAP,TR_PEOPLE,TR_FILL};

static int *TL_RuleValue(int id){
 if(id==TR_CAP)return &tournamentRules.cap;
 if(id==TR_PEOPLE)return &tournamentRules.people;
 return &tournamentRules.fill;
}

static void TL_SetRuleValue(int id,int value){
 int minimum=id==TR_PEOPLE?1:0;
 int maximum=id==TR_CAP?ASC_TOURNAMENT_MAX_TURN_ENTRIES:id==TR_PEOPLE?16:17;
 *TL_RuleValue(id)=id==TR_CAP && value<=1?0:(int)Com_Clamp(minimum,maximum,value);
}

static void TL_NumberApply(void){
 int value=0,i;
 for(i=0;tournamentNumber[i];i++){
  if(tournamentNumber[i]<'0'||tournamentNumber[i]>'9')return;
  value=(int)Com_Clamp(0,10000,value*10+tournamentNumber[i]-'0');
 }
 if(!i)return;
 if(tournamentNumberId==TL_LENGTH)sa.bracketSeconds=(int)Com_Clamp(180,600,value);
 else if(tournamentNumberId==TL_DELAY)sa.bracketDelay=(int)Com_Clamp(0,600,value);
 else {TL_SetRuleValue(tournamentNumberId,value);return;}
 sa.bracketDirty=qtrue;
}

static void TL_EditNumber(int id,int value){
 tournamentNumberId=id;
 Com_sprintf(tournamentNumber,sizeof(tournamentNumber),"%d",value);
 MR_EditOpenWithApply(tournamentNumber,sizeof(tournamentNumber),TL_NumberApply);
}

static void TL_RulesAction(void *ptr,int event){
 int id=((menucommon_s *)ptr)->id;
 if(event!=QM_ACTIVATED)return;
 if(id>=TR_MINUS){
  int row=tournamentNumericRows[(id-TR_MINUS)%3];
  TL_SetRuleValue(row,(row==TR_CAP && !tournamentRules.cap?1:*TL_RuleValue(row))+(id<TR_PLUS?-1:1));
  return;
 }
 switch(id){
 case TR_CAP:TL_EditNumber(id,tournamentRules.cap?tournamentRules.cap:1);break;
 case TR_PEOPLE:case TR_FILL:TL_EditNumber(id,*TL_RuleValue(id));break;
 case TR_SHARED:tournamentRules.shared=!tournamentRules.shared;break;
 case TR_NEXT:case TR_SAVE:
  sa.entriesAfterRules=id==TR_NEXT;
  trap_Cvar_Set("ui_adminMessage","");
  SA_Request("lobbyrules",va("%d %d %d %d",tournamentRules.cap,tournamentRules.people,tournamentRules.shared,tournamentRules.fill));
  UI_PopMenu();break;
 case TR_BACK:UI_PopMenu();break;
 }
}

static void TL_RulesDraw(void){
 int i;
 char values[4][48];
 static const char *labels[]={"Fighters per person","Human player limit","Shared controllers","Autofill bots"};
 static const vec4_t shade={.003f,.013f,.035f,.90f};
 Com_sprintf(values[0],sizeof(values[0]),"%d",tournamentRules.cap?tournamentRules.cap:1);
 Com_sprintf(values[1],sizeof(values[1]),"%d",tournamentRules.people);
 Q_strncpyz(values[2],UI_SettingsText(tournamentRules.shared?"ON":"OFF"),sizeof(values[2]));
 if(tournamentRules.fill==17)Q_strncpyz(values[3],UI_SettingsText("All open slots"),sizeof(values[3]));
 else Com_sprintf(values[3],sizeof(values[3]),"%d",tournamentRules.fill);
 UI_FillScreen(shade);
 MR_Slate(110,60,420,358,qfalse);
 SF_Text(134,80,372,UI_SettingsText("Tournament entry rules"),.43f,mrInk);
 for(i=0;i<4;i++)
  SF_Text(135,128+i*45,180,UI_SettingsText(labels[i]),.27f,mrInk);
 for(i=0;i<ARRAY_LEN(tournamentRules.fields);i++){
  menucommon_s *g=&tournamentRules.fields[i].generic;
  const char *label;
  if(i<4)label=values[i];
  else if(i==TR_SAVE)label=UI_SettingsText(!tournamentRules.cap&&tournamentRules.originalCap?"CLEAR AND DISABLE":"SAVE");
  else if(i==TR_NEXT)label=UI_SettingsText("Save and choose fighters");
  else if(i==TR_BACK)label=UI_SettingsText("BACK");
  else label=i<TR_PLUS?"-":"+";
  MR_Slate(g->left,g->top,g->right-g->left,g->bottom-g->top,tournamentRules.menu.cursor==g->menuPosition);
  SF_Text(g->left+8,g->top+8,g->right-g->left-16,label,.27f,i==TR_NEXT?mrGold:mrInk);
 }
 SF_Text(135,312,370,UI_SettingsText("Select a number to type it."),.22f,mrCyan);
 if(!tournamentRules.cap)
  SF_Text(135,332,370,UI_SettingsText("One fighter per connection"),.22f,mrInk);
 else if(tournamentRules.shared)
  SF_Text(135,332,370,UI_SettingsText("The first two human connections are the shared stations."),.22f,mrInk);
 MR_Hints();
}

static sfxHandle_t TL_RulesKey(int key){
 if(MR_Navigate(&tournamentRules.menu,key))return menu_move_sound;
 return Menu_DefaultKey(&tournamentRules.menu,key);
}

static void TL_OpenRules(void){
 char info[MAX_INFO_STRING];int i,x,y,w;
 memset(&tournamentRules,0,sizeof(tournamentRules));
 trap_GetConfigString(CS_ASCENDANT_TOURNAMENT,info,sizeof(info));
 tournamentRules.originalCap=tournamentRules.cap=atoi(Info_ValueForKey(info,"cap"));
 tournamentRules.people=(int)Com_Clamp(1,16,atoi(Info_ValueForKey(info,"people")));
 tournamentRules.shared=atoi(Info_ValueForKey(info,"shared"));
 tournamentRules.fill=atoi(Info_ValueForKey(info,"fill"));
 tournamentRules.menu.draw=TL_RulesDraw;tournamentRules.menu.key=TL_RulesKey;tournamentRules.menu.wrapAround=qtrue;
 for(i=0;i<ARRAY_LEN(tournamentRules.fields);i++){
  menucommon_s *g=&tournamentRules.fields[i].generic;
  if(i<4){x=343;y=119+i*45;w=124;}
  else if(i>=TR_MINUS){x=i<TR_PLUS?306:474;y=119+tournamentNumericRows[(i-TR_MINUS)%3]*45;w=32;}
  else {x=i==TR_BACK?133:i==TR_SAVE?224:340;y=370;w=i==TR_BACK?86:i==TR_SAVE?110:170;}
  SF_Button(g,x,y,w,30,"");
  g->id=i;g->callback=TL_RulesAction;
  Menu_AddItem(&tournamentRules.menu,&tournamentRules.fields[i]);
 }
 UI_PushMenu(&tournamentRules.menu);
}

static void TL_AddBot(const char *model) {
 SA_Request("lobbybot",va("\"%s\"",model));
}

static void TL_MyFighter(void) {
 char info[MAX_INFO_STRING];
 trap_GetConfigString(CS_ASCENDANT_TOURNAMENT,info,sizeof(info));
 if(atoi(Info_ValueForKey(info,"cap"))>0)UI_TournamentEntriesMenu();
 else UI_PlayerModelMenu();
}

static void TL_Action(int id,int direction) {
 static const int delays[]={0,30,60,120,300,600};
 int i;
 if(id==TL_PREV || id==TL_NEXT){
  int pages=(sa.viewerCount+7)/8;
  if(pages>1){sa.viewerPage=(sa.viewerPage+pages+(id==TL_PREV?-1:1))%pages;TL_KeepFocus(id);}
  return;
 }
 if(!TL_Editable())return;
 if(TL_Target(id)){TL_Select(id);return;}
 if(id==TL_RULES||id==TL_ADD_BOT){
  if(sa.bracketDirty){trap_Cvar_Set("ui_adminMessage","Save your bracket changes first");return;}
  if(id==TL_RULES)TL_OpenRules();
  else if(TL_SeatedCount()>=sa.bracketSize)trap_Cvar_Set("ui_adminMessage","Move a fighter to spectators first");
  else UI_TournamentBotPicker(TL_AddBot);
  return;
 }
 if(id==TL_MY_FIGHTER){TL_MyFighter();return;}
 if(!direction && (id==TL_LENGTH||id==TL_DELAY)){
  TL_EditNumber(id,id==TL_LENGTH?sa.bracketSeconds:sa.bracketDelay);return;
 }
 if(!direction)direction=1;
 if(id==TL_SAVE||id==TL_START){TL_Submit(id==TL_START);return;}
 if(id==TL_SIZE){
  if(sa.serverCapacity<16)return;
  sa.bracketSize=sa.bracketSize==8?16:8;
  for(i=sa.bracketSize;i<16;i++){sa.bracketSlots[i]=-1;sa.bracketSessions[i]=0;}
 }else if(id==TL_LENGTH)sa.bracketSeconds=(int)Com_Clamp(180,600,sa.bracketSeconds+60*direction);
 else if(id==TL_DELAY){
  for(i=0;i<ARRAY_LEN(delays)-1 && delays[i]<sa.bracketDelay;i++){}
  sa.bracketDelay=delays[(i+ARRAY_LEN(delays)+direction)%ARRAY_LEN(delays)];
 }else return;
 sa.bracketDirty=qtrue;
 TL_KeepFocus(id);
}

static void TL_Build(void) {
 int i,x,y,pairs=sa.bracketSize/2;
 TL_Pool();
 if(sa.actualMode!=7 || sa.schema<3)return;
 for(i=0;i<sa.bracketSize;i++){
  int match=i/2;
  x=29+(match/(pairs/2))*191;
  y=144+(match%(pairs/2))*(sa.bracketSize==16?61:122)+(i%2)*22;
  SA_Add(TL_SEAT+i,x,y,170,"");
 }
 for(i=0;i<8 && sa.viewerPage*8+i<sa.viewerCount;i++)
  SA_Add(TL_VIEWER+i,423,137+i*25,185,"");
 SA_Add(TL_BENCH,423,343,185,"Move to spectators");
 if(sa.viewerCount>8){SA_Add(TL_PREV,423,368,30,"<");SA_Add(TL_NEXT,578,368,30,">");}
 SA_Add(TL_SIZE,29,404,95,"Bracket size");
 SA_Add(TL_LENGTH,132,404,112,"Round duration");
 SA_Add(TL_DELAY,252,404,155,"Start timer");
 SA_Add(TL_SAVE,423,405,89,"SAVE");
 SA_Add(TL_START,519,405,89,"START NOW");
 if(sa.schema>=4)SA_Add(TL_RULES,29,79,180,"Tournament entry rules");
 if(sa.schema>=5){
  SA_Add(TL_ADD_BOT,218,79,122,"ADD BOT");
  SA_Add(TL_MY_FIGHTER,349,79,145,"My tournament fighters");
 }
}

static void TL_Draw(void) {
 int i,pairs=sa.bracketSize/2;
 vec4_t rail={.10f,.41f,.61f,.8f};
 char name[80];
 if(sa.actualMode!=7 || sa.schema<3){
  SF_Text(32,157,576,UI_SettingsText(sa.actualMode!=7?
   "TOURNAMENT MODE REQUIRED":"SERVER UPDATE REQUIRED FOR ADMIN PANEL"),.37f,mrGold);
  return;
 }
 MR_Slate(19,106,391,290,qfalse);
 MR_Slate(413,106,205,290,qfalse);
 SF_Text(33,115,368,UI_SettingsText("OPENING MATCHES"),.28f,mrCyan);
 SF_Text(428,115,165,UI_SettingsText("SPECTATORS"),.28f,mrCyan);
 for(i=0;i<pairs;i++){
  float x=29+(i/(pairs/2))*191;
  float y=144+(i%(pairs/2))*(sa.bracketSize==16?61:122);
  SF_Text(x+2,y-11,155,va("%s %02d",UI_SettingsText("Match"),i+1),.20f,mrCyan);
  UI_FillRect(x+170,y+11,8,1,rail);
  UI_FillRect(x+170,y+33,8,1,rail);
  UI_FillRect(x+177,y+11,1,23,rail);
  UI_FillRect(x+177,y+22,7,1,rail);
 }
 if(!sa.viewerCount)SF_Text(428,144,171,UI_SettingsText("No spectators"),.27f,mrInk);
 if(sa.viewerCount>8)SF_Text(488,372,65,va("%d / %d",sa.viewerPage+1,(sa.viewerCount+7)/8),.23f,mrInk);
 if(sa.bracketPhase!=ASC_TOURNEY_CHECKIN)
  SF_Text(32,442,570,UI_SettingsText("TOURNAMENT LOBBY CLOSED"),.28f,mrGold);
 else if(sa.picked>=0){
  TL_CardName(sa.picked,name,sizeof(name));
  SF_Text(32,442,570,va("%s  /  %s",name,UI_SettingsText("Choose a destination")),.27f,mrGold);
 }else if(sa.bracketDirty)
  SF_Text(32,442,570,UI_SettingsText("Unsaved tournament changes"),.25f,mrGold);
 else if(sa.bracketDelay){
  int left=sa.bracketRemaining-(uis.realtime-sa.bracketReceived);
  int seconds=left>0?(left+999)/1000:0;
  if(seconds)Com_sprintf(name,sizeof(name),UI_SettingsText("Tournament starts in %d:%02d"),seconds/60,seconds%60);
  else Q_strncpyz(name,UI_SettingsText(TL_SeatedCount()<2?
   "TOURNAMENT NEEDS TWO FIGHTERS":"Preparing tournament start"),sizeof(name));
  SF_Text(32,442,570,name,.25f,mrGold);
 }else SF_Text(32,442,570,UI_SettingsText("Drag a fighter or select a fighter and a destination"),.23f,mrCyan);
}
