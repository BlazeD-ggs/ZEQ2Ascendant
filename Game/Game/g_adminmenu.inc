/* Authenticated connected-client admin API. No public configstrings contain IPs. */
static void AA_Reply(gentity_t *e,int nonce,const char *kind,const char *data){trap_SendServerCommand(e-g_entities,va("ascadmin %d %s \"%s\"",nonce,kind,data));}
static qboolean AA_Token(const char *s){int i;if(!s[0]||strstr(s,".."))return qfalse;for(i=0;s[i];i++)if(!((s[i]>='a'&&s[i]<='z')||(s[i]>='A'&&s[i]<='Z')||(s[i]>='0'&&s[i]<='9')||s[i]=='_'||s[i]=='-'||s[i]=='/'))return qfalse;return qtrue;}
static void AA_Safe(char *s){int i;for(i=0;s[i];i++)if(s[i]=='"'||s[i]=='\\'||s[i]==';'||(unsigned char)s[i]<32)s[i]='_';}
#define ASC_TEAM_OPTIONS_IMPLEMENTATION
#include "../ascendant_team_options.h"
#include "../../Shared/ascendant_map_modes.h"
#include "g_admin_apply.inc"
static void AA_Snapshot(gentity_t *e,int nonce){
 int i,mode,pending=-1;char data[MAX_INFO_STRING],user[MAX_INFO_STRING],name[64],ip[64],model[64],first[MAX_INFO_STRING];
 data[0]=0;Info_SetValueForKey(data,"max",va("%d",g_maxclients.integer));
 Info_SetValueForKey(data,"time",va("%d",g_timelimit.integer));
 Info_SetValueForKey(data,"replaceBots",trap_Cvar_VariableIntegerValue("g_ascendantReplaceBots")?"1":"0");
 trap_Cvar_VariableStringBuffer("mapname",model,sizeof(model));Info_SetValueForKey(data,"map",model);
 mode=AA_Mode();Info_SetValueForKey(data,"mode",va("%d",mode));
 {int minutes=g_timelimit.integer;char battle[MAX_INFO_STRING];
 if(mode==2||mode==3)minutes=(g_ascendantRoundTime.integer+59)/60;
 if(mode==4||mode==5)minutes=(g_ascendantBattleRoyaleTime.integer+59)/60;
 if(mode==6)minutes=30;
 if(mode==7)minutes=(trap_Cvar_VariableIntegerValue("g_ascendantTournamentTime")+59)/60;
 Info_SetValueForKey(data,"time",va("%d",minutes));Info_SetValueForKey(data,"schema","5");
 trap_GetConfigstring(CS_ASCENDANT_BATTLE_ROYALE,battle,sizeof(battle));Info_SetValueForKey(data,"teams",Info_ValueForKey(battle,"teamcount"));}
 if(mode==7)ASC_TournamentAdminSnapshot(data);
 AA_Reply(e,nonce,"begin",data);
 for(i=0;i<level.maxclients;i++){
  gclient_t *cl=&level.clients[i];if(cl->pers.connected!=CON_CONNECTED)continue;
  trap_GetUserinfo(i,user,sizeof(user));Q_strncpyz(name,cl->pers.netname,sizeof(name));AA_Safe(name);
  Q_strncpyz(ip,Info_ValueForKey(user,"ip"),sizeof(ip));AA_Safe(ip);
  Q_strncpyz(model,Info_ValueForKey(user,"model"),sizeof(model));AA_Safe(model);
  data[0]=0;Info_SetValueForKey(data,"n",name);Info_SetValueForKey(data,"ip",ip);
  Info_SetValueForKey(data,"model",model);Info_SetValueForKey(data,"session",va("%d",cl->pers.ascendantAdminSession));
  Info_SetValueForKey(data,"seconds",va("%d",(level.time-cl->pers.ascendantAdminConnectedAt)/1000));
  Info_SetValueForKey(data,"team",va("%d",cl->sess.sessionTeam));
  if(g_entities[i].r.svFlags&SVF_BOT)Info_SetValueForKey(data,"bot","1");
  trap_GetConfigstring(CS_PLAYERS+i,user,sizeof(user));Info_SetValueForKey(data,"ait",Info_ValueForKey(user,"ait"));
  /* Two bounded rows per reliable command: 64 players need34 slots, not66. */
  if(pending<0){pending=i;Q_strncpyz(first,data,sizeof(first));}
  else {trap_SendServerCommand(e-g_entities,va("ascadmin %d rows %d \"%s\" %d \"%s\"",nonce,pending,first,i,data));pending=-1;}
 }
 if(pending>=0)AA_Reply(e,nonce,va("row%d",pending),first);
 AA_Reply(e,nonce,"done","");
}
static void ASC_AdminCommand(gentity_t *e){
 char pass[128],actual[128],op[24],a[64],b[32],c[32],map[64],cmd[512];
 int nonce,slot,session,n,time,count,i;static int nextQuery[MAX_CLIENTS];
 trap_Argv(1,pass,sizeof(pass));trap_Argv(2,a,sizeof(a));nonce=atoi(a);
 trap_Argv(3,op,sizeof(op));trap_Cvar_VariableStringBuffer("rconPassword",actual,sizeof(actual));
 if(!e->client->pers.localClient&&(!actual[0]||strcmp(pass,actual))){
  if(level.time>=e->client->pers.ascendantAdminDeniedAt){
   e->client->pers.ascendantAdminDeniedAt=level.time+900;
   AA_Reply(e,nonce,"error","ADMIN PASSWORD REJECTED");
  }
  return;
 }
 if(!strcmp(op,"query")){
  slot=e-g_entities;if(level.time<nextQuery[slot]&&nextQuery[slot]-level.time<1000)return;
  nextQuery[slot]=level.time+300;AA_Snapshot(e,nonce);return;
 }
 if(level.time<e->client->pers.ascendantAdminEditAt)return;
 e->client->pers.ascendantAdminEditAt=level.time+275;
 trap_Argv(4,a,sizeof(a));trap_Argv(5,b,sizeof(b));trap_Argv(6,c,sizeof(c));
 if(!strcmp(op,"lobbybot")){
  char model[MAX_QPATH];
  const char *error;
  trap_Argv(4,model,sizeof(model));
  error=ASC_TournamentAddBot(model);
  if(error){AA_Reply(e,nonce,"lobbyerror",error);return;}
  AA_Reply(e,nonce,"message","A tournament bot is joining");
  return;
 }
 if(!strcmp(op,"replacebots")){
  if(strcmp(a,"0")&&strcmp(a,"1"))return;
  trap_Cvar_Set("g_ascendantReplaceBots",a);
  AA_Reply(e,nonce,"message","ADMIN REQUEST SENT");
  return;
 }
 if(!strcmp(op,"apply")){char duration[32];trap_Argv(7,duration,sizeof(duration));AA_ApplyAll(e,nonce,a,b,c,duration);return;}
 if(!strcmp(op,"lobby")){AA_Lobby(e,nonce);return;}
 if(!strcmp(op,"lobbyrules")){
  char value[16];
  const char *error;
  int cap,people,shared,fill;
  trap_Argv(7,value,sizeof(value));
  if(!AA_Int(a,0,8,&cap)||!AA_Int(b,1,16,&people)||!AA_Int(c,0,1,&shared)||!AA_Int(value,0,17,&fill))return;
  error=ASC_TournamentRules(cap,people,shared!=0,fill);
  if(error){AA_Reply(e,nonce,"lobbyerror",error);return;}
  AA_Snapshot(e,nonce);
  AA_Reply(e,nonce,"message","TOURNAMENT LOBBY SAVED");
  return;
 }
 if(!strcmp(op,"tournament")){char roster[384];trap_Argv(4,roster,sizeof(roster));AA_ApplyRoster(e,nonce,roster,b);return;}

 if(!strcmp(op,"kick")||!strcmp(op,"ban")||!strcmp(op,"team")){
  slot=atoi(a);session=atoi(b);
  if(slot<0||slot>=level.maxclients||level.clients[slot].pers.connected!=CON_CONNECTED||level.clients[slot].pers.ascendantAdminSession!=session){AA_Reply(e,nonce,"error","PLAYER LIST CHANGED - REFRESH");return;}
  if(level.clients[slot].pers.localClient&&!(g_entities[slot].r.svFlags&SVF_BOT)&&strcmp(op,"team")){AA_Reply(e,nonce,"error","HOST CANNOT BE REMOVED");return;}
  if(!strcmp(op,"team")){
   static const char *teams[]={"free","red","blue","green","auto","team_a","team_b","team_c","team_d","team_e","team_f","team_g","team_h","spectator"};
   n=atoi(c);if(n<0||n>=14)return;
   if(n==13){if(ASC_TournamentAdminSpectator(slot)){AA_Reply(e,nonce,"message","ADMIN REQUEST SENT");return;}}
   else {int mode=AA_Mode(),stored=n==0?4:n==4?0:n,teams=2;char battle[MAX_INFO_STRING];trap_GetConfigstring(CS_ASCENDANT_BATTLE_ROYALE,battle,sizeof(battle));teams=atoi(Info_ValueForKey(battle,"teamcount"));
    if(ASC_ModeTeamAt(mode,teams,ASC_ModeTeamChoice(mode,teams,stored))!=stored){AA_Reply(e,nonce,"error","TEAM UNAVAILABLE IN THIS MODE");return;}}

   Com_sprintf(cmd,sizeof(cmd),n==13?"forceteam %d spectator\n":"aiteamset %d %s\n",slot,teams[n]);
  }else Com_sprintf(cmd,sizeof(cmd),!strcmp(op,"ban")?"banaddr %d\nclientkick %d\n":"clientkick %d\n",slot,slot);
  trap_SendConsoleCommand(EXEC_INSERT,cmd);AA_Reply(e,nonce,"message","ADMIN REQUEST SENT");return;
 }
 trap_Cvar_VariableStringBuffer("mapname",map,sizeof(map));if(!AA_Token(map))return;
 if(!strcmp(op,"restart")){trap_SendConsoleCommand(EXEC_INSERT,"map_restart 0\n");return;}
 if(!strcmp(op,"map")){
  if(!AA_Token(a)||trap_FS_FOpenFile(va("maps/%s.bsp",a),NULL,FS_READ)<=0){AA_Reply(e,nonce,"error","MAP NOT AVAILABLE");return;}
  if(!ASC_ModeMapAllowed(AA_Mode(),a)){AA_Reply(e,nonce,"error","MODE DOES NOT SUPPORT THIS MAP");return;}
  trap_SendConsoleCommand(EXEC_INSERT,va("map %s\n",a));return;
 }
 if(!strcmp(op,"limits")){
  n=atoi(a);time=atoi(b);count=0;for(i=0;i<level.maxclients;i++)if(level.clients[i].pers.connected!=CON_DISCONNECTED)count++;
  if(n<1||n>MAX_CLIENTS||n<count||time<0||time>180){AA_Reply(e,nonce,"error","INVALID SERVER LIMITS");return;}
  if(ASC_TournamentEnabled()){AA_ApplyAll(e,nonce,map,"7",a,b);return;}
  trap_SendConsoleCommand(EXEC_INSERT,va("sv_maxclients %d\ntimelimit %d\nmap %s\n",n,time,map));return;
 }
 if(!strcmp(op,"mode")){
  static const char *flags[]={"","","g_ascendantRounds 1\n","g_ascendantRounds 1\ng_ascendantTeamDuel 1\n","g_ascendantBattleRoyale 1\n","g_ascendantBattleRoyale 1\ng_ascendantBattleRoyaleDuos 1\n","g_ascendantBattleRoyale 1\ng_ascendantPowerTournament 1\n","g_ascendantTournament 1\n"};
  n=atoi(a);if(n<0||n>=8)return;
  if(n==7){AA_ApplyAll(e,nonce,map,"7",level.maxclients>8?"16":"8",va("%d",(int)Com_Clamp(3,10,(trap_Cvar_VariableIntegerValue("g_ascendantTournamentTime")+59)/60)));return;}
  if(!ASC_ModeMapAllowed(n,map)){AA_Reply(e,nonce,"error","MODE DOES NOT SUPPORT THIS MAP");return;}
  Com_sprintf(cmd,sizeof(cmd),"g_ascendantRounds 0\ng_ascendantTeamDuel 0\ng_ascendantBattleRoyale 0\ng_ascendantBattleRoyaleDuos 0\ng_ascendantPowerTournament 0\ng_ascendantTournament 0\ng_gametype %d\n%smap %s\n",n==0?GT_FFA:n==7?GT_TOURNAMENT:GT_STRUGGLE,flags[n],map);
  trap_SendConsoleCommand(EXEC_INSERT,cmd);return;
 }
 AA_Reply(e,nonce,"error","UNKNOWN ADMIN ACTION");
}
