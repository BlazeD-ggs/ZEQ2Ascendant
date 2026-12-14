typedef struct {
 int owner, session, person, connection;
 char model[MAX_QPATH];
} ascTournamentEntry_t;

static ascTournamentEntry_t ascEntries[ASC_TOURNAMENT_ENTRIES];
static int ascEntryCap,ascEntryPeople,ascEntryBotRetry;
static int ascEntryFill;
static int ascLobbyAutoBotSession[MAX_CLIENTS];
static qboolean ascEntryShared,ascEntryStartRequested;
static int ascDuelClients[2],ascDuelSessions[2];

static ascTournamentEntry_t *ASC_Entry(int id) {
 int index=id-ASC_TOURNAMENT_ENTRY_BASE;
 if(index<0||index>=ASC_TOURNAMENT_ENTRIES||!ascEntries[index].model[0])return NULL;
 return &ascEntries[index];
}

static qboolean ASC_EntryConnected(int id) {
 ascTournamentEntry_t *e=ASC_Entry(id);
 if(!e)return ASC_TournamentConnected(id);
 return e->person>0 || (ASC_TournamentConnected(e->owner) &&
  level.clients[e->owner].pers.ascendantAdminSession==e->connection);
}

static void ASC_EntryPublish(int i) {
 ascTournamentEntry_t *e=&ascEntries[i];
 char info[MAX_INFO_STRING],name[MAX_NETNAME];
 info[0]=0;
 if(e->model[0]){
  Info_SetValueForKey(info,"model",e->model);
  Info_SetValueForKey(info,"person",va("%d",e->person));
  Info_SetValueForKey(info,"owner",va("%d",e->owner));
  Info_SetValueForKey(info,"session",va("%d",e->session));
  if(!e->person && ASC_EntryConnected(i+ASC_TOURNAMENT_ENTRY_BASE)){
   int j;
   Q_strncpyz(name,level.clients[e->owner].pers.netname,sizeof(name));
   Q_CleanStr(name);
   for(j=0;name[j];j++)if(name[j]=='"'||name[j]=='\\'||name[j]==';')name[j]='_';
   Info_SetValueForKey(info,"name",name);
  }
 }
 trap_SetConfigstring(CS_ASCENDANT_TOURNAMENT_ENTRIES+i,info);
}

static void ASC_EntryResetDuel(void) {
 ascDuelClients[0]=ascDuelClients[1]=-1;
 ascDuelSessions[0]=ascDuelSessions[1]=0;
}

static void ASC_EntryClear(void) {
 int i;
 memset(ascEntries,0,sizeof(ascEntries));
 memset(ascLobbyAutoBotSession,0,sizeof(ascLobbyAutoBotSession));
 for(i=0;i<ASC_TOURNAMENT_ENTRIES;i++)ASC_EntryPublish(i);
 ascEntryCap=0;ascEntryPeople=1;ascEntryBotRetry=0;
 ascEntryShared=ascEntryFill=ascEntryStartRequested=qfalse;
 ASC_EntryResetDuel();
}

static int ASC_EntryStations(int stations[2]) {
 int i,count=0;
 for(i=0;i<level.maxclients&&count<2;i++)
  if(ASC_TournamentConnected(i)&&!(g_entities[i].r.svFlags&SVF_BOT))stations[count++]=i;
 return count;
}

static int ASC_EntryOwner(int id) {
 ascTournamentEntry_t *e=ASC_Entry(id);
 return e?e->owner:id;
}

static int ASC_DuelClient(int side) {
 if(!ascEntryCap)return ascTournamentCurrent[ascTournamentMatch*2+side];
 if(!ASC_TournamentConnected(ascDuelClients[side]))return -1;
 if(level.clients[ascDuelClients[side]].pers.ascendantAdminSession!=ascDuelSessions[side])return -1;
 return ascDuelClients[side];
}

static qboolean ASC_EntrySetDuel(int first,int second) {
 ascTournamentEntry_t *a=ASC_Entry(first),*b=ASC_Entry(second);
 int i,stations[2],count,slots[2];
 if(!ascEntryCap)return qtrue;
 ASC_EntryResetDuel();
 slots[0]=a?a->owner:first;slots[1]=b?b->owner:second;
 if(ascEntryShared && (a||b)){
  count=ASC_EntryStations(stations);
  if(count<(a&&b?2:1))return qfalse;
  if(a)slots[0]=stations[0];
  if(b)slots[1]=stations[a?1:0];
 }else if(a && b && slots[0]==slots[1]){
  /* Online, when one person owns both characters, a spare CPU runs the
   * lower bracket seed. Shared controllers always assign two human stations. */
  for(i=0;i<level.maxclients;i++)
   if(ASC_TournamentConnected(i)&&(g_entities[i].r.svFlags&SVF_BOT))break;
  if(i>=level.maxclients){
   if(level.time>=ascEntryBotRetry){
    ascEntryBotRetry=level.time+1500;
    ZEQ_AI_QueueTournamentBot(NULL);
   }
   return qfalse;
  }
  slots[1]=i;
 }
 for(i=0;i<2;i++){
  if(!ASC_TournamentConnected(slots[i]))return qfalse;
  ascDuelClients[i]=slots[i];
  ascDuelSessions[i]=level.clients[slots[i]].pers.ascendantAdminSession;
 }
 return qtrue;
}

const char *ASC_TournamentMatchModel(int slot) {
 int i,id;
 ascTournamentEntry_t *e;
 if(!ASC_TournamentEnabled()||!ascEntryCap||slot<0||
    level.clients[slot].sess.sessionTeam==TEAM_SPECTATOR)return NULL;
 if(ascTournamentPhase==ASC_TOURNEY_CHECKIN||ascTournamentPhase==ASC_TOURNEY_HANDOFF)return NULL;
 for(i=0;i<2;i++)if(ASC_DuelClient(i)==slot){
  id=ascTournamentPhase==ASC_TOURNEY_CHAMPION?ascTournamentChampion:ascTournamentCurrent[ascTournamentMatch*2+i];
  e=ASC_Entry(id);return e?e->model:NULL;
 }
 return NULL;
}

static int ascEntrySequence;
static void ASC_EntryRemove(int index);
static void ASC_EntryReply(gentity_t *ent,const char *message) {
 trap_SendServerCommand(ent-g_entities,va("ascentry \"%s\"",message));
}

const char *ASC_TournamentRules(int cap,int people,qboolean shared,int fill) {
 int i,j,count,participants=0;
 if(!ASC_TournamentEnabled()||ascTournamentPhase!=ASC_TOURNEY_CHECKIN)return "TOURNAMENT LOBBY CLOSED";
 if(cap<0||cap>ASC_TOURNAMENT_MAX_TURN_ENTRIES||people<1||people>16)return "INVALID TOURNAMENT ROSTER";
 if(!cap && ascEntryCap)
  for(i=0;i<ASC_TOURNAMENT_ENTRIES;i++)if(ascEntries[i].model[0])ASC_EntryRemove(i);
 for(i=0;i<ASC_TOURNAMENT_ENTRIES;i++)if(ascEntries[i].model[0]){
  const ascTournamentEntry_t *e=&ascEntries[i];
  if(ascEntryShared!=shared||e->person>people)return "Remove fighter entries before changing these rules";
  count=0;
  for(j=0;j<ASC_TOURNAMENT_ENTRIES;j++)if(ascEntries[j].model[0]&&
   (shared?ascEntries[j].person==e->person:ascEntries[j].owner==e->owner))count++;
  if(count>cap)return "Remove fighter entries before changing these rules";
  for(j=0;j<i;j++)if(ascEntries[j].model[0]&&
   (shared?ascEntries[j].person==e->person:ascEntries[j].owner==e->owner))break;
  if(j==i)participants++;
 }
 if(participants>people)return "Remove fighter entries before changing these rules";
 if(cap && !ascEntryCap){
  qboolean preserveBots=ascAdminLiveRoster;
  ascAdminLiveRoster=qtrue;
  for(i=0;i<ascTournamentSize;i++){
   int slot=ascTournamentEntrants[i];
   if(preserveBots && slot>=0 && (g_entities[slot].r.svFlags&SVF_BOT)){
    ascAdminSlots[i]=slot;ascAdminSessions[i]=level.clients[slot].pers.ascendantAdminSession;
   }else{ascAdminSlots[i]=-1;ascAdminSessions[i]=0;}
  }
 }
 if(!cap&&ascEntryCap)ascAdminLiveRoster=qfalse;
 ascEntryCap=cap;ascEntryPeople=people;ascEntryShared=cap&&shared;ascEntryFill=fill;ascEntryBotRetry=0;
 ascLobbyRevision++;
 return NULL;
}

static void ASC_EntryRemove(int index) {
 int i,id=ASC_TOURNAMENT_ENTRY_BASE+index;
 memset(&ascEntries[index],0,sizeof(ascEntries[index]));
 for(i=0;i<ascTournamentSize;i++)if(ascAdminSlots[i]==id){
  ascAdminSlots[i]=-1;ascAdminSessions[i]=0;
 }
 ASC_EntryPublish(index);
 ascLobbyRevision++;
}

void ASC_TournamentEntryCommand(gentity_t *ent) {
 char op[16],arg[16],model[MAX_QPATH];
 int i,j,slot=ent-g_entities,person,stations[2],seats,entry=-1,count=0,people=0;
 if(!ASC_TournamentEnabled() || !ascEntryCap || ascTournamentPhase!=ASC_TOURNEY_CHECKIN ||
    (ent->r.svFlags&SVF_BOT)){ASC_EntryReply(ent,"TOURNAMENT LOBBY CLOSED");return;}
 seats=ASC_EntryStations(stations);
 if(ascEntryShared && (seats<1 || (slot!=stations[0] && (seats<2||slot!=stations[1])))){
  ASC_EntryReply(ent,"Use a shared station to register");return;
 }
 if(level.time<ent->client->pers.ascendantEntryCommandAt)return;
 ent->client->pers.ascendantEntryCommandAt=level.time+250;
 trap_Argv(1,op,sizeof(op));
 trap_Argv(2,arg,sizeof(arg));
 for(i=0;arg[i];i++)if(arg[i]<'0'||arg[i]>'9')return;
 person=atoi(arg);
 if(i<1||i>2||person>16)return;
 if(!strcmp(op,"remove")){
  if(person>=ASC_TOURNAMENT_ENTRIES || !ascEntries[person].model[0])return;
  if(!ascEntryShared && (ascEntries[person].owner!=slot ||
     !ASC_EntryConnected(ASC_TOURNAMENT_ENTRY_BASE+person)))return;
  ASC_EntryRemove(person);
  ASC_EntryReply(ent,"Fighter removed");
  return;
 }
 if(strcmp(op,"add") || (ascEntryShared && (person<1||person>ascEntryPeople)))return;
 if(!ascEntryShared)person=0;
 trap_Argv(3,model,sizeof(model));
 if(!model[0]||strstr(model,".."))return;
 for(i=0;model[i];i++)if(!((model[i]>='a'&&model[i]<='z')||(model[i]>='A'&&model[i]<='Z')||(model[i]>='0'&&model[i]<='9'))&&model[i]!='_'&&
  model[i]!='-'&&model[i]!='/'&&model[i]!='('&&model[i]!=')')return;
 if(!ASC_TournamentModelAvailable(model)){ASC_EntryReply(ent,"Fighter unavailable");return;}
 for(i=0;i<ASC_TOURNAMENT_ENTRIES;i++){
  ascTournamentEntry_t *e=&ascEntries[i];
  if(!ASC_EntryConnected(ASC_TOURNAMENT_ENTRY_BASE+i)){if(entry<0)entry=i;continue;}
  if(person?e->person==person:e->owner==slot){
   count++;
   if(!Q_stricmp(e->model,model)){ASC_EntryReply(ent,"Fighter already registered");return;}
  }
  for(j=0;j<i;j++)if(ASC_EntryConnected(ASC_TOURNAMENT_ENTRY_BASE+j)&&
   (person?ascEntries[j].person==e->person:ascEntries[j].owner==e->owner))break;
  if(j==i)people++;
 }
 if(count>=ascEntryCap || (!count&&people>=ascEntryPeople) || entry<0){
  ASC_EntryReply(ent,"Tournament entry limit reached");return;
 }
 if(ascEntries[entry].model[0])ASC_EntryRemove(entry);
 ascEntries[entry].owner=slot;ascEntries[entry].session=++ascEntrySequence;
 /* In online play the connection owns the entry. Keep its identity separate
  * from the registration token, including when an index is reused. */
 ascEntries[entry].connection=ent->client->pers.ascendantAdminSession;
 ascEntries[entry].person=person;
 Q_strncpyz(ascEntries[entry].model,model,sizeof(ascEntries[entry].model));
 for(i=0;i<ascTournamentSize&&ascAdminSlots[i]>=0;i++){}
 if(i==ascTournamentSize) {
  /* Early autofill is provisional. A human registration may take an
   * automatically filled seat, while explicit admin placements stay put. */
  for(i=ascTournamentSize-1;i>=0;i--){
   int bot=ascAdminSlots[i];
   if(bot>=0&&bot<MAX_CLIENTS&&ascLobbyAutoBotSession[bot]&&ascLobbyAutoBotSession[bot]==ascAdminSessions[i])break;
  }
 }
 if(i>=0&&i<ascTournamentSize){
  ascAdminSlots[i]=ASC_TOURNAMENT_ENTRY_BASE+entry;ascAdminSessions[i]=ascEntries[entry].session;
 }
 ASC_EntryPublish(entry);
 ascLobbyRevision++;
 ASC_EntryReply(ent,"Fighter registered");
}
