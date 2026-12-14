/* Voice is optional, unreliable and isolated from the legacy voice queue.
 * One slot per speaker; new blocks replace old ones instead of growing a queue. */
#include "../asc_voice.h"
typedef struct {
    unsigned int serial, time, epoch, clientToken, next;
    int channel;
    byte block[ASC_PACKET];
    unsigned int delivered[MAX_CLIENTS];
} ascVoiceSlot_t;
static ascVoiceSlot_t avSlot[MAX_CLIENTS];
static unsigned int avCursor[MAX_CLIENTS];
static int AV_Channel(client_t *c){
    const char *value;
    if(!c || c->state!=CS_ACTIVE || c->netchan.remoteAddress.type==NA_BOT || c->downloadName[0])return 0;
    value=Info_ValueForKey(c->userinfo,"ascVoice");
    return value[0]>='1' && value[0]<='3' && !value[1]?value[0]-'0':0;
}
static void SV_ReadVoice(client_t *c,msg_t *msg) {
    int id=(int)(c-svs.clients),ch=MSG_ReadByte(msg);
    byte data[ASC_PACKET];
    unsigned int now=svs.time;
    ascVoiceSlot_t *v;
    MSG_ReadData(msg,data,sizeof(data));
    if(msg->readcount>msg->cursize || id<0 || id>=MAX_CLIENTS || data[2]>88 ||
       ch<1 || ch>3 || !Cvar_VariableIntegerValue("sv_ascVoice") || AV_Channel(c)!=ch)return;
    v=&avSlot[id];
    if(v->epoch!=(unsigned int)sv.serverId || v->clientToken!=(unsigned int)c->challenge){
        memset(v,0,sizeof(*v));v->next=now;
    }
    if((int)(v->next-now)>75)return;
    if((int)(now-v->next)>50)v->next=now;
    v->next+=50;
    v->time=now;v->epoch=sv.serverId;v->clientToken=c->challenge;
    v->channel=ch;
    memcpy(v->block,data,sizeof(data));
    if(!++v->serial)++v->serial;
}
void SV_WriteAscVoice(client_t *listener,msg_t *msg) {
    int id=(int)(listener-svs.clients),channel,check,n,sent=0,start;
    if(!sv_maxclients || sv_maxclients->integer<=0 || id<0 || id>=MAX_CLIENTS || !gvm || msg->overflowed ||
       !Cvar_VariableIntegerValue("sv_ascVoice") || !(channel=AV_Channel(listener)))return;
    start=avCursor[id]%sv_maxclients->integer;
    for(n=0;n<sv_maxclients->integer && n<MAX_CLIENTS && sent<3;n++){
        int src=(start+n)%sv_maxclients->integer;
        ascVoiceSlot_t *v;
        client_t *speaker;
        if(src==id || src>=MAX_CLIENTS)continue;
        v=&avSlot[src];speaker=svs.clients+src;
        if(!v->serial || v->serial==v->delivered[id] || v->epoch!=(unsigned int)sv.serverId ||
           (unsigned int)svs.time-v->time>140 || v->clientToken!=(unsigned int)speaker->challenge ||
           v->channel!=channel || AV_Channel(speaker)!=channel)continue;
        v->delivered[id]=v->serial;
        check=VM_Call(gvm,ASC_VOICE_RULE,src,id,channel);
        if(check<=0 || check>255)continue;
        /* Leave enough space for a worst-case Huffman expansion and EOF. */
        if(msg->cursize+ASC_PACKET*2+64>=msg->maxsize)break;
        MSG_WriteByte(msg,ASC_VOICE_CMD);MSG_WriteByte(msg,src);
        MSG_WriteByte(msg,channel);MSG_WriteByte(msg,check);
        MSG_WriteData(msg,v->block,ASC_PACKET);
        avCursor[id]=src+1;sent++;
    }
}
