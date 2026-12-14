#ifndef UI_MODE_CONTEXT_H
#define UI_MODE_CONTEXT_H
#include "../ascendant_team_options.h"
int UI_ModeSetting(qboolean ingame,const char *name);
int UI_ModeContext(qboolean ingame);
int UI_PowerTeamContext(qboolean ingame,int maximum);
const char *UI_ModeContextLabel(int mode);
#ifdef UI_MODE_CONTEXT_IMPLEMENTATION
int UI_ModeSetting(qboolean ingame,const char *name){
 char info[MAX_INFO_STRING];if(!ingame)return (int)trap_Cvar_VariableValue(name);
 trap_GetConfigString(CS_SERVERINFO,info,sizeof(info));return atoi(Info_ValueForKey(info,name));
}
int UI_ModeContext(qboolean ingame){
 if(!ingame)return (int)Com_Clamp(0,7,trap_Cvar_VariableValue("ui_hr_mode"));
 if(UI_ModeSetting(ingame,"g_ascendantTournament"))return 7;
 if(UI_ModeSetting(ingame,"g_ascendantPowerTournament"))return 6;
 if(UI_ModeSetting(ingame,"g_ascendantBattleRoyaleDuos"))return 5;
 if(UI_ModeSetting(ingame,"g_ascendantBattleRoyale"))return 4;
 if(UI_ModeSetting(ingame,"g_ascendantTeamDuel"))return 3;
 if(UI_ModeSetting(ingame,"g_ascendantRounds"))return 2;
 return UI_ModeSetting(ingame,"g_gametype")==GT_STRUGGLE?1:0;
}
int UI_PowerTeamContext(qboolean ingame,int maximum){
 char info[MAX_INFO_STRING];int n=UI_ModeSetting(ingame,"g_ascendantPowerTournamentTeams");
 if(ingame){trap_GetConfigString(CS_ASCENDANT_BATTLE_ROYALE,info,sizeof(info));n=atoi(Info_ValueForKey(info,"teamcount"));}
 if(n<=0)n=(maximum+9)/10;return (int)Com_Clamp(2,8,n);
}
const char *UI_ModeContextLabel(int mode){
 static const char *names[]={"Free For All","Struggle","Team Rounds","Team Duel (Shared Lives)","Battle Royale","Battle Royale Duos","Tournament of Power","Tournament"};
 return UI_SettingsText(names[(int)Com_Clamp(0,7,mode)]);
}
#endif
#endif
