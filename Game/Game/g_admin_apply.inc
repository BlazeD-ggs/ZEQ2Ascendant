/* Validate a complete draft before queuing its single map transition. */
#include "../../Shared/ascendant_tournament.h"
static int AA_Mode(void){
 if(trap_Cvar_VariableIntegerValue("g_ascendantTournament"))return 7;
 if(trap_Cvar_VariableIntegerValue("g_ascendantPowerTournament"))return 6;
 if(trap_Cvar_VariableIntegerValue("g_ascendantBattleRoyaleDuos"))return 5;
 if(trap_Cvar_VariableIntegerValue("g_ascendantBattleRoyale"))return 4;
 if(trap_Cvar_VariableIntegerValue("g_ascendantTeamDuel"))return 3;
 if(trap_Cvar_VariableIntegerValue("g_ascendantRounds"))return 2;
 return trap_Cvar_VariableIntegerValue("g_gametype")==GT_STRUGGLE?1:0;
}
static qboolean AA_ReadInt(const char **cursor,int *result){
 const char *p=*cursor;unsigned int n=0,limit=2147483647u;int negative=0,digit;
 if(*p=='-'){negative=1;limit=2147483648u;p++;}
 if(*p<'0'||*p>'9')return qfalse;
 while(*p>='0'&&*p<='9'){
  digit=*p++-'0';if(n>(limit-digit)/10)return qfalse;n=n*10+digit;
 }
 *result=negative?(n==2147483648u?(-2147483647-1):-(int)n):(int)n;*cursor=p;return qtrue;
}
static qboolean AA_Int(const char *text,int minimum,int maximum,int *result){
 return AA_ReadInt(&text,result)&&!*text&&*result>=minimum&&*result<=maximum;
}
static void AA_ApplyAll(gentity_t *e,int nonce,const char *map,const char *modeText,const char *slotsText,const char *timeText){
 int mode,slots,time,i,count=0;char cmd[1024],extra[128];
 static const char *flags[]={"","","g_ascendantRounds 1\n","g_ascendantRounds 1\ng_ascendantTeamDuel 1\n","g_ascendantBattleRoyale 1\n","g_ascendantBattleRoyale 1\ng_ascendantBattleRoyaleDuos 1\n","g_ascendantBattleRoyale 1\ng_ascendantPowerTournament 1\n","g_ascendantTournament 1\n"};
 if(!AA_Token(map)||trap_FS_FOpenFile(va("maps/%s.bsp",map),NULL,FS_READ)<=0){AA_Reply(e,nonce,"error","MAP NOT AVAILABLE");return;}
 if(!AA_Int(modeText,0,7,&mode)||!AA_Int(slotsText,1,MAX_CLIENTS,&slots)||!AA_Int(timeText,0,180,&time)){AA_Reply(e,nonce,"error","INVALID SERVER LIMITS");return;}
 for(i=0;i<level.maxclients;i++)if(level.clients[i].pers.connected!=CON_DISCONNECTED)count++;
 if(slots<count){AA_Reply(e,nonce,"error","INVALID SERVER LIMITS");return;}
 if(!ASC_ModeMapAllowed(mode,map)){AA_Reply(e,nonce,"error","MODE DOES NOT SUPPORT THIS MAP");return;}
 if(((mode==2||mode==3)&&(time<1||time>60))||((mode==4||mode==5)&&(time<1||time>120))||(mode==7&&(time<3||time>10))){AA_Reply(e,nonce,"error","INVALID MODE DURATION");return;}
 if(mode==7&&slots<8){AA_Reply(e,nonce,"error","Tournament size must be 8 or 16.");return;}
 extra[0]=0;
 if(mode==2||mode==3)Com_sprintf(extra,sizeof(extra),"g_ascendantRoundTime %d\n",time*60);
 if(mode==4||mode==5)Com_sprintf(extra,sizeof(extra),"g_ascendantBattleRoyaleTime %d\n",time*60);
 if(mode==6)time=30;
 if(mode==7){Com_sprintf(extra,sizeof(extra),"g_ascendantTournamentTime %d\ng_ascendantTournamentSize %d\n",time*60,(slots>=16 && trap_Cvar_VariableIntegerValue("g_ascendantTournamentSize")>=16)?16:8);time=0;}
 Com_sprintf(cmd,sizeof(cmd),"g_ascendantRounds 0\ng_ascendantTeamDuel 0\ng_ascendantBattleRoyale 0\ng_ascendantBattleRoyaleDuos 0\ng_ascendantPowerTournament 0\ng_ascendantTournament 0\ng_gametype %d\n%ssv_maxclients %d\ntimelimit %d\n%smap %s\n",mode==0?GT_FFA:mode==7?GT_TOURNAMENT:GT_STRUGGLE,flags[mode],slots,time,extra,map);
 AA_Reply(e,nonce,"message","SERVER SETTINGS APPLIED");trap_SendConsoleCommand(EXEC_INSERT,cmd);
}
static void AA_ApplyRoster(gentity_t *e,int nonce,const char *text,const char *sizeText){
 int count,i,slots[16],sessions[16];
 if(!AA_Int(sizeText,8,16,&count)||(count!=8&&count!=16)){AA_Reply(e,nonce,"error","INVALID TOURNAMENT ROSTER");return;}
 for(i=0;i<count;i++){
  if(!AA_ReadInt(&text,&slots[i])||*text++!=':'||!AA_ReadInt(&text,&sessions[i])||(i<count-1&&*text++!=',')){AA_Reply(e,nonce,"error","INVALID TOURNAMENT ROSTER");return;}
 }
 if(*text||!ASC_TournamentAdminRoster(slots,sessions,count)){AA_Reply(e,nonce,"error","INVALID TOURNAMENT ROSTER");return;}
 AA_Reply(e,nonce,"message","TOURNAMENT BRACKET APPLIED");
}

static void AA_Snapshot(gentity_t *e,int nonce);

static void AA_Lobby(gentity_t *e,int nonce){
 char roster[384],value[32];
 const char *p,*error;
 int i,size,revision,seconds,delay,start,slots[16],sessions[16];
 trap_Argv(4,roster,sizeof(roster));p=roster;
 trap_Argv(5,value,sizeof(value));if(!AA_Int(value,8,16,&size)||(size!=8&&size!=16))goto invalid;
 trap_Argv(6,value,sizeof(value));if(!AA_Int(value,0,2147483647,&revision))goto invalid;
 trap_Argv(7,value,sizeof(value));if(!AA_Int(value,180,600,&seconds))goto invalid;
 trap_Argv(8,value,sizeof(value));if(!AA_Int(value,0,600,&delay))goto invalid;
 trap_Argv(9,value,sizeof(value));if(!AA_Int(value,0,1,&start))goto invalid;
 for(i=0;i<size;i++){
  if(!AA_ReadInt(&p,&slots[i])||*p!=':')goto invalid;
  p++;
  if(!AA_ReadInt(&p,&sessions[i]))goto invalid;
  if(i<size-1){if(*p!=',')goto invalid;p++;}
 }
 if(*p)goto invalid;
 error=ASC_TournamentAdminLobby(slots,sessions,size,revision,seconds,delay,start!=0);
 if(error){AA_Reply(e,nonce,"lobbyerror",error);return;}
 AA_Snapshot(e,nonce);
 AA_Reply(e,nonce,"message",start?"Preparing tournament start":"TOURNAMENT LOBBY SAVED");
 return;
invalid:
 AA_Reply(e,nonce,"lobbyerror","INVALID TOURNAMENT ROSTER");
}
