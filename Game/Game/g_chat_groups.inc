#include "../../Shared/ascendant_chat.h"
typedef struct {
	int id,session;
	int members[MAX_CLIENTS],invited[MAX_CLIENTS],expires[MAX_CLIENTS];
} ascChatGroup_t;
static ascChatGroup_t ascChatGroups[MAX_CLIENTS];
static int ascChatNextGroup,ascChatNextCommand[MAX_CLIENTS];
static int ascChatStateTime[MAX_CLIENTS];
/* Recipient-relative, never inferred from a player-selected name color. */
static int ASC_ChatRelation(gentity_t *sender,gentity_t *recipient) {
	if(sender==recipient) return 1;
	if(sender->client->sess.sessionTeam==TEAM_SPECTATOR || recipient->client->sess.sessionTeam==TEAM_SPECTATOR) return 0;
	return ZEQ_AI_AreAllies(sender,recipient)?2:3;
}
static qboolean ASC_ChatConnected(int c) {
	return c>=0 && c<level.maxclients && g_entities[c].inuse && g_entities[c].client
		&& level.clients[c].pers.connected==CON_CONNECTED;
}
static int ASC_ChatMember(int c) {
	int i;for(i=0;i<level.maxclients;i++)
		if(ascChatGroups[i].id && ascChatGroups[i].members[c]==level.clients[c].pers.enterTime+1) return i;
	return -1;
}
static void ASC_ChatState(int c) {
	int owner=ASC_ChatMember(c),i,invite=-1;
	for(i=0;i<level.maxclients;i++) if(ascChatGroups[i].id
		&& ascChatGroups[i].invited[c]==level.clients[c].pers.enterTime+1
		&& ascChatGroups[i].expires[c]>level.time) invite=i;
	trap_SendServerCommand(c,va("asc_group %d %d %d %d",
		owner<0?0:ascChatGroups[owner].id,owner,
		invite<0?0:ascChatGroups[invite].id,invite));
}
static void ASC_ChatGroupsPrune(void) {
	int i,c;ascChatGroup_t *g;
	for(i=0;i<level.maxclients;i++) {
		g=&ascChatGroups[i];if(!g->id) continue;
		if(!ASC_ChatConnected(i) || g->session!=level.clients[i].pers.enterTime+1) {
			memset(g,0,sizeof(*g));
			for(c=0;c<level.maxclients;c++) if(ASC_ChatConnected(c)) ASC_ChatState(c);
			continue;
		}
		for(c=0;c<level.maxclients;c++) {
			if(!ASC_ChatConnected(c) || g->members[c]!=level.clients[c].pers.enterTime+1) g->members[c]=0;
			if(!ASC_ChatConnected(c) || g->invited[c]!=level.clients[c].pers.enterTime+1
				|| g->expires[c]<=level.time) g->invited[c]=g->expires[c]=0;
		}
	}
}
static void ASC_ChatGroupCommand(gentity_t *ent) {
	int client=(int)(ent-g_entities),owner,target,id,i;
	char action[32],arg[32],text[MAX_SAY_TEXT],name[64];ascChatGroup_t *g;
	if(!ASC_ChatConnected(client)) return;
	trap_Argv(1,action,sizeof(action));
	if(!Q_stricmp(action,"state")) {
		if(ascChatStateTime[client] && level.time-ascChatStateTime[client]>=0 && level.time-ascChatStateTime[client]<500) return;
		ascChatStateTime[client]=level.time;ASC_ChatGroupsPrune();ASC_ChatState(client);return;
	}
	if(level.time<ascChatNextCommand[client] && ascChatNextCommand[client]-level.time<1000) return;
	ascChatNextCommand[client]=level.time+500;
	ASC_ChatGroupsPrune();
	owner=ASC_ChatMember(client);
	trap_Argv(2,arg,sizeof(arg));id=Asc_ChatId(arg);
	if(!Q_stricmp(action,"create")) {
		if(owner>=0) {ASC_ChatState(client);return;}
		g=&ascChatGroups[client];memset(g,0,sizeof(*g));
		if(++ascChatNextGroup>10000000) ascChatNextGroup=1;
		g->id=ascChatNextGroup;g->session=g->members[client]=ent->client->pers.enterTime+1;
	} else if(!Q_stricmp(action,"invite")) {
		if(owner!=client || !ASC_ChatConnected(id) || id==client) return;
		g=&ascChatGroups[owner];g->invited[id]=level.clients[id].pers.enterTime+1;
		g->expires[id]=level.time+60000;ASC_ChatState(id);
	} else if(!Q_stricmp(action,"accept")) {
		if(owner>=0) return;
		for(i=0;i<level.maxclients;i++) if(ascChatGroups[i].id==id) break;
		if(i==level.maxclients) return;g=&ascChatGroups[i];
		if(g->invited[client]!=ent->client->pers.enterTime+1 || g->expires[client]<=level.time) return;
		g->members[client]=ent->client->pers.enterTime+1;g->invited[client]=g->expires[client]=0;
	} else if(!Q_stricmp(action,"leave")) {
		if(owner<0) return;g=&ascChatGroups[owner];
		if(owner==client) memset(g,0,sizeof(*g));else g->members[client]=0;
	} else if(!Q_stricmp(action,"send")) {
		if(owner<0 || ascChatGroups[owner].id!=id) return;
		Asc_ChatClean(text,sizeof(text),ConcatArgs(3));
		if(!text[0]) return;
		Asc_ChatClean(name,sizeof(name),ent->client->pers.netname);
		Q_CleanStr(name);
		g=&ascChatGroups[owner];
		for(i=0;i<level.maxclients;i++) if(ASC_ChatConnected(i)
			&& g->members[i]==level.clients[i].pers.enterTime+1)
			trap_SendServerCommand(i,va("chat \"^%c%s^7 [%s]: ^5%s\" 3 %d -1 %d %d \"%s\" \"%s\"",
				ASC_ChatRelation(ent,&g_entities[i])==2?'2':ASC_ChatRelation(ent,&g_entities[i])==3?'1':'7',
				Asc_ChatBadge(ASC_ChatRelation(ent,&g_entities[i])),name,text,client,g->id,ASC_ChatRelation(ent,&g_entities[i]),name,text));
		return;
	} else return;
	for(i=0;i<level.maxclients;i++) if(ASC_ChatConnected(i)) ASC_ChatState(i);
}

/* Evaluated at delivery time. Reject non-members, spectators, stale group
 * owners and disconnected slots even if a frame was previously accepted. */
int G_AscVoiceGain(int sender,int listener,int mode){
 int owner;float distance;
 if(sender==listener || !ASC_ChatConnected(sender) || !ASC_ChatConnected(listener))return 0;
 if(mode==3){
    owner=ASC_ChatMember(sender);
    return owner>=0 && owner==ASC_ChatMember(listener) && ASC_ChatConnected(owner)
      && ascChatGroups[owner].session==level.clients[owner].pers.enterTime+1 ? 255 : 0;
 }
 if(level.clients[sender].sess.sessionTeam==TEAM_SPECTATOR ||
    level.clients[listener].sess.sessionTeam==TEAM_SPECTATOR)return 0;
 if(mode==2)return ZEQ_AI_AreAllies(&g_entities[sender],&g_entities[listener])?255:0;
 if(mode!=1)return 0;
 distance=Distance(level.clients[sender].ps.origin,level.clients[listener].ps.origin);
 if(!(distance<2200))return 0;
 if(distance<=280)return 255;
 return (int)(255*(2200-distance)/1920);
}
