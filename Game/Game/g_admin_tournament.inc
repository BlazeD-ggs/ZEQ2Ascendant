/* Lobby slots are bound to a connection identity, including bots. */
static int ascLobbyConnections[MAX_CLIENTS],ascLobbyBenched[MAX_CLIENTS];
static int ascLobbyBotPendingUntil;
static qboolean ascLobbyPendingAuto,ascLobbyManualOrder;
static char ascLobbyPendingModel[MAX_QPATH];

static void ASC_AdminTournamentClear(void) {
 ascAdminLiveRoster=qfalse;
 ASC_EntryClear();
 ascLobbyRevision=0;
 ascLobbyStartAt=ascLobbyDelay=0;
 memset(ascLobbyConnections,0,sizeof(ascLobbyConnections));
 memset(ascLobbyBenched,0,sizeof(ascLobbyBenched));
 ascLobbyBotPendingUntil=0;ascLobbyManualOrder=qfalse;
}

static int ASC_LobbySession(int id) {
 ascTournamentEntry_t *e=ASC_Entry(id);
 return e?e->session:(ASC_TournamentConnected(id)?level.clients[id].pers.ascendantAdminSession:0);
}

static qboolean ASC_LobbyIdentity(int slot,int session) {
 if(slot>=ASC_TOURNAMENT_ENTRY_BASE)return ASC_EntryConnected(slot)&&ASC_LobbySession(slot)==session;
 if(ascEntryCap && slot>=0 && slot<level.maxclients && !(g_entities[slot].r.svFlags&SVF_BOT))return qfalse;
 return slot>=0 && slot<level.maxclients && ASC_TournamentConnected(slot)
  && session>0 && level.clients[slot].pers.ascendantAdminSession==session;
}

static void ASC_LobbyLockDraft(void) {
 int i;
 if(ascAdminLiveRoster)return;
 for(i=0;i<ascTournamentSize;i++){
  ascAdminSlots[i]=ascTournamentEntrants[i];
  ascAdminSessions[i]=ASC_LobbySession(ascAdminSlots[i]);
 }
 ascAdminLiveRoster=qtrue;
}

static qboolean ASC_LobbySeatBot(int slot,qboolean automatic) {
 int i,open=-1;
 for(i=0;i<ascTournamentSize;i++){
  if(ascAdminSlots[i]==slot)return qfalse;
  if(ascAdminSlots[i]<0 && open<0)open=i;
 }
 if(open<0)return qfalse;
 ascAdminSlots[open]=slot;
 ascAdminSessions[open]=ASC_LobbySession(slot);
 ascLobbyAutoBotSession[slot]=automatic?ascAdminSessions[open]:0;
 return qtrue;
}

void ASC_TournamentBotJoined(int slot,const char *model) {
 if(!ascLobbyBotPendingUntil || !ASC_TournamentEnabled() || ascTournamentPhase!=ASC_TOURNEY_CHECKIN)return;
 if(ascLobbyPendingModel[0] && Q_stricmp(ascLobbyPendingModel,model))return;
 ASC_LobbySeatBot(slot,ascLobbyPendingAuto);
 ascLobbyBotPendingUntil=0;
}

static int ASC_LobbyRefresh(void) {
 int i,j,pass,count=0,draft[16];
 qboolean changed=qfalse,arrived[MAX_CLIENTS]={qfalse};
 for(i=0;i<level.maxclients;i++){
  int session=ASC_TournamentConnected(i)?level.clients[i].pers.ascendantAdminSession:0;
  if(ascLobbyConnections[i]!=session){
   ascLobbyConnections[i]=session;changed=qtrue;arrived[i]=session!=0;
  }
 }
 for(i=0;i<ASC_TOURNAMENT_ENTRIES;i++)if(ascEntries[i].model[0] &&
  !ASC_EntryConnected(i+ASC_TOURNAMENT_ENTRY_BASE))ASC_EntryRemove(i);
 for(i=0;i<16;i++)draft[i]=-1;
 if(ascAdminLiveRoster){
  for(i=0;i<ascTournamentSize;i++)if(ASC_LobbyIdentity(ascAdminSlots[i],ascAdminSessions[i])){
   draft[i]=ascAdminSlots[i];count++;
  }else{ascAdminSlots[i]=-1;ascAdminSessions[i]=0;}
  if(!ascEntryCap && !ascLobbyManualOrder && !g_ascendantTournamentManual.integer){
   for(i=0;i<level.maxclients;i++)if(arrived[i] && !(g_entities[i].r.svFlags&SVF_BOT)){
    for(j=0;j<ascTournamentSize && draft[j]!=i;j++){}
    if(j<ascTournamentSize)continue;
    for(j=0;j<ascTournamentSize && draft[j]>=0;j++){}
    if(j<ascTournamentSize){
     ascAdminSlots[j]=draft[j]=i;ascAdminSessions[j]=ASC_LobbySession(i);count++;
    }
   }
  }
 }else if(g_ascendantTournamentManual.integer){
  for(i=0;i<ascTournamentSize;i++){
   char seed[MAX_NETNAME],name[MAX_NETNAME];
   trap_Cvar_VariableStringBuffer(va("g_ascendantTournamentSeed%d",i+1),seed,sizeof(seed));
   if(!seed[0])continue;
   Q_CleanStr(seed);
   for(j=0;j<level.maxclients;j++)if(ASC_TournamentConnected(j)){
    int k;
    for(k=0;k<i && draft[k]!=j;k++){}
    if(k<i)continue;
    Q_strncpyz(name,level.clients[j].pers.netname,sizeof(name));
    Q_CleanStr(name);
    if(!Q_stricmp(name,seed)){draft[i]=j;count++;break;}
   }
  }
 }else{
  /* Seat humans first in a new lobby. Once edited, arrivals go to spectators. */
  for(pass=0;pass<2;pass++)for(i=0;i<level.maxclients && count<ascTournamentSize;i++)
   if(ASC_TournamentConnected(i) && ((g_entities[i].r.svFlags&SVF_BOT)!=0)==pass)
    draft[count++]=i;
 }
 for(i=0;i<16;i++)if(draft[i]!=ascTournamentEntrants[i]){
  ascTournamentEntrants[i]=draft[i];changed=qtrue;
 }
 if(changed)ascLobbyRevision++;
 return count;
}

static qboolean ASC_LobbyReady(int count) {
 return count>=2 && ascLobbyStartAt && level.time>=ascLobbyStartAt;
}

static void ASC_LobbyBegin(void) {
 int i;
 for(i=0;i<ascTournamentSize;i++)ascTournamentCurrent[i]=ascTournamentEntrants[i];
 ascLobbyStartAt=ascLobbyDelay=0;
 ascEntryStartRequested=qfalse;
 ascLobbyRevision++;
 ASC_TournamentPrepareMatch();
}

static qboolean ASC_LobbyQueueBot(const char *model) {
 if(!ZEQ_AI_QueueTournamentBot(model))return qfalse;
 Q_strncpyz(ascLobbyPendingModel,model?model:"",sizeof(ascLobbyPendingModel));
 ascLobbyPendingAuto=model==NULL;
 ascLobbyBotPendingUntil=level.time+2600;
 return qtrue;
}

const char *ASC_TournamentAddBot(const char *model) {
 int i,count;
 if(!ASC_TournamentEnabled()||ascTournamentPhase!=ASC_TOURNEY_CHECKIN)return "TOURNAMENT LOBBY CLOSED";
 count=ASC_LobbyRefresh();
 if(count>=ascTournamentSize)return "Move a fighter to spectators first";
 for(i=0;model[i];i++)if(!((model[i]>='a'&&model[i]<='z')||(model[i]>='A'&&model[i]<='Z')||
    (model[i]>='0'&&model[i]<='9')||strchr("/_-()",model[i])))return "Fighter unavailable";
 if(!model[0]||!ASC_TournamentModelAvailable(model))return "Fighter unavailable";
 if(ascLobbyBotPendingUntil>level.time)return "A tournament bot is joining";
 ASC_LobbyLockDraft();
 if(!ASC_LobbyQueueBot(model))return "The server could not add a bot";
 return NULL;
}

static qboolean ASC_LobbyFillBots(int count) {
 int i,bots=0,humans=0,connected=0,reserve;
 if(ascLobbyBotPendingUntil>level.time)return qtrue;
 if(!ascEntryFill || count>=ascTournamentSize)return qfalse;
 ASC_LobbyLockDraft();
 for(i=0;i<ascTournamentSize;i++)
  if(ascAdminSlots[i]>=0 && ascAdminSlots[i]<MAX_CLIENTS &&
     (g_entities[ascAdminSlots[i]].r.svFlags&SVF_BOT))bots++;
 if(bots>=ascEntryFill)return qfalse;
 for(i=0;i<level.maxclients;i++){
  if(level.clients[i].pers.connected!=CON_DISCONNECTED){
   connected++;
   if(!(g_entities[i].r.svFlags&SVF_BOT))humans++;
  }
  if(!ASC_TournamentConnected(i)||!(g_entities[i].r.svFlags&SVF_BOT)||
     ascLobbyBenched[i]==ASC_LobbySession(i))continue;
  if(ASC_LobbySeatBot(i,qtrue)){
   bots++;count++;
   if(count>=ascTournamentSize || bots>=ascEntryFill){ASC_LobbyRefresh();return qfalse;}
  }
 }
 reserve=(int)Com_Clamp(0,level.maxclients,(ascEntryShared?2:ascEntryCap?ascEntryPeople:1)-humans);
 if(connected>=level.maxclients-reserve)return qfalse;
 if(level.time<ascEntryBotRetry)return qtrue;
 ascEntryBotRetry=level.time+1200;
 return ASC_LobbyQueueBot(NULL);
}

void ASC_TournamentAdminSnapshot(char *data) {
 int i,slot;
 if(ascTournamentPhase==ASC_TOURNEY_CHECKIN)ASC_LobbyRefresh();
 Info_SetValueForKey(data,"tsize",va("%d",ascTournamentSize));
 Info_SetValueForKey(data,"trev",va("%d",ascLobbyRevision));
 Info_SetValueForKey(data,"tphase",va("%d",ascTournamentPhase));
 Info_SetValueForKey(data,"tdelay",va("%d",ascLobbyDelay));
 Info_SetValueForKey(data,"tleft",va("%d",ascLobbyStartAt>level.time?ascLobbyStartAt-level.time:0));
 Info_SetValueForKey(data,"tseconds",va("%d",g_ascendantTournamentTime.integer));
 for(i=0;i<ascTournamentSize;i++){
  slot=ascTournamentEntrants[i];
  if(!ASC_EntryConnected(slot))slot=-1;
  Info_SetValueForKey(data,va("b%d",i),va("%d",slot));
  Info_SetValueForKey(data,va("e%d",i),va("%d",ASC_LobbySession(slot)));
 }
}

const char *ASC_TournamentAdminLobby(const int *slots,const int *sessions,int size,
 int revision,int seconds,int delay,qboolean start) {
 int i,j,count=0;
 if(!ASC_TournamentEnabled() || ascTournamentPhase!=ASC_TOURNEY_CHECKIN)
  return "TOURNAMENT LOBBY CLOSED";
 ASC_LobbyRefresh();
 if(revision>=0 && revision!=ascLobbyRevision)return "TOURNAMENT ROSTER CHANGED";
 if((size!=8 && size!=16) || size>level.maxclients || seconds<180 || seconds>600 ||
    delay<0 || delay>600)return "INVALID TOURNAMENT ROSTER";
 for(i=0;i<size;i++){
  if(slots[i]==-1 && sessions[i]==0)continue;
  if(!ASC_LobbyIdentity(slots[i],sessions[i]))return "TOURNAMENT ROSTER CHANGED";
  for(j=0;j<i;j++)if(slots[j]==slots[i])return "INVALID TOURNAMENT ROSTER";
  count++;
 }
 if(start && count<2 && !ascEntryFill)return "TOURNAMENT NEEDS TWO FIGHTERS";

 ascTournamentSize=ascTournamentRoundSize=size;
 trap_Cvar_Set("g_ascendantTournamentSize",va("%d",size));
 trap_Cvar_Set("g_ascendantTournamentTime",va("%d",seconds));
 trap_Cvar_Update(&g_ascendantTournamentSize);
 trap_Cvar_Update(&g_ascendantTournamentTime);
 for(i=0;i<ascTournamentSize;i++){
  int slot=ascTournamentEntrants[i];
  if(slot<0||slot>=MAX_CLIENTS||!(g_entities[slot].r.svFlags&SVF_BOT))continue;
  if(i<size && slots[i]==slot)continue;
  for(j=0;j<size&&slots[j]!=slot;j++){}
  if(j==size)ascLobbyBenched[slot]=ASC_LobbySession(slot);
  else ascLobbyAutoBotSession[slot]=0;
 }
 ascAdminLiveRoster=ascLobbyManualOrder=qtrue;
 for(i=0;i<16;i++){
  ascAdminSlots[i]=ascTournamentEntrants[i]=i<size?slots[i]:-1;
  ascAdminSessions[i]=i<size?sessions[i]:0;
  if(i<size&&slots[i]>=0&&slots[i]<MAX_CLIENTS)ascLobbyBenched[slots[i]]=0;
 }
 if(delay!=ascLobbyDelay || (delay && !ascLobbyStartAt))
  ascLobbyStartAt=delay?level.time+delay*1000:0;
 ascLobbyDelay=delay;
 ascTournamentDeadline=ascLobbyStartAt;
 ascLobbyRevision++;
 if(start && !ascEntryFill && ascLobbyBotPendingUntil<=level.time)ASC_LobbyBegin();
 else {
  ascEntryStartRequested=start;
  ASC_TournamentPublish();
 }
 return NULL;
}

qboolean ASC_TournamentAdminRoster(const int *slots,const int *sessions,int count) {
 return ASC_TournamentAdminLobby(slots,sessions,count,-1,
  (int)Com_Clamp(180,600,g_ascendantTournamentTime.integer),0,qfalse)==NULL;
}

qboolean ASC_TournamentAdminSpectator(int slot) {
 int i;
 if(!ASC_TournamentEnabled() || !ASC_TournamentConnected(slot))return qfalse;
 if(ascTournamentPhase==ASC_TOURNEY_CHECKIN){
  ASC_LobbyRefresh();
  ASC_LobbyLockDraft();
  if(g_entities[slot].r.svFlags&SVF_BOT)ascLobbyBenched[slot]=ASC_LobbySession(slot);
  for(i=0;i<ascTournamentSize;i++)if(ascAdminSlots[i]==slot ||
   (!ascEntryShared&&ASC_EntryOwner(ascAdminSlots[i])==slot)){
   ascAdminSlots[i]=-1;ascAdminSessions[i]=0;
  }
  ASC_LobbyRefresh();
  ASC_TournamentPublish();
 }else{
  ASC_TournamentClientDisconnected(slot);
  SetTeam(&g_entities[slot],"spectator");
 }
 return qtrue;
}
