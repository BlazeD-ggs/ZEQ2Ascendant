#ifndef CS_PLAYERS
#define CS_PLAYERS (32+MAX_MODELS+MAX_SOUNDS)
#endif
#include "ascendant_chat.h"
#define trap_Cvar_VariableStringBuffer Cvar_VariableStringBuffer
#include "ascendant_localization.h"
#undef trap_Cvar_VariableStringBuffer

/* Session-only disk spool: full received history without an ever-growing RAM
 * allocation. It is truncated on disconnect; map/renderer restarts keep it.
 * A bounded incremental scan keeps long-session searches off the frame path. */
#define ASC_CHAT_ROSTER_ROWS 11
#define ASC_CHAT_GAIN_FOCUS 6
#define ASC_CHAT_MIC_FOCUS 7
#define ASC_CHAT_MUTE_FOCUS 4
#define ASC_CHAT_PROFILE_FOCUS 5
typedef struct {int channel,sender,peer,group,time,relation,identity;char name[64],model[MAX_QPATH],portrait[MAX_QPATH*2],text[512];} ascChatRecord_t;
static struct {
	fileHandle_t writer,reader;
	int count,lastSequence,channel,recipient,scroll,scan,skip,loaded;
	int group,owner,invite,inviter,queryTime,focus,action,axisTime;
	int cacheVersion,version;
	int volumeOffset[MAX_CLIENTS];
	qboolean voiceMuted[MAX_CLIENTS];
	int playerIdentity[MAX_CLIENTS],muted[MAX_CLIENTS*2],nextIdentity;
	qboolean error,editing,editingSearch;
	char notice[128];
	float mx,my;
	field_t search;
	ascChatRecord_t cache[20];
} ascChat;
static qboolean ASC_ChatPadActive(void) {
	const char *family = Cvar_VariableString("in_lastInputFamily");
	return Cvar_VariableIntegerValue("in_padConnected") &&
		(!strcmp(family,"xbox") || !strcmp(family,"ps"));
}

static void ASC_ChatClearEditor(void) {
	ascChat.editing = qfalse;
	Cvar_Set("ui_chatEditorText","");
	Cvar_Set("ui_chatEditorState","");
	Cvar_Set("ui_chatEditorCapacity","0");
}

#define ASC_CHAT_SPOOL "chat/session-history.tmp"
void SCR_AscChatFrame(float x,float y,float w,float h);
void SCR_AscChatButton(float x,float y,float w,float h,qboolean selected);
void SCR_AscChatText(float x,float y,float size,const float *color,const char *text,float width);


static const char *ASC_ChatLabel(int channel) {
	static const char *keys[]={"GLOBAL CHAT","TEAM CHAT","PRIVATE CHAT","GROUP CHAT"};
	return Asc_LocalizedText(keys[(int)Com_Clamp(0,3,channel)]);
}
static const char *ASC_ChatPlayer(int client) {
	const char *p;
	if(client<0 || client>=MAX_CLIENTS) return Asc_LocalizedText("SELECT PLAYER");
	p=cl.gameState.stringData+cl.gameState.stringOffsets[CS_PLAYERS+client];
	return Info_ValueForKey(p,"n");
}
static void ASC_ChatInvalidate(void) {
	ascChat.version++;
	if(ascChat.reader) {FS_FCloseFile(ascChat.reader);ascChat.reader=0;}
}
void CL_AscChatReset(void) {
	fileHandle_t f;
	if(ascChat.reader) FS_FCloseFile(ascChat.reader);
	if(ascChat.writer) {
		FS_FCloseFile(ascChat.writer);
		/* Do not leave private messages in a previous session's scratch file. */
		f=FS_BaseDir_FOpenFileWrite_HomeData(ASC_CHAT_SPOOL);if(f) FS_FCloseFile(f);
	}
	if (ascChat.editing) ASC_ChatClearEditor();
	memset(&ascChat,0,sizeof(ascChat));ascChat.recipient=-1;ascChat.owner=-1;
	ascChat.version=1;ascChat.mx=320;ascChat.my=240;
}
void CL_AscChatPlayerLeft(int client) {
	if (client<0 || client>=MAX_CLIENTS) return;
	ascChat.playerIdentity[client]=0;
    ascChat.volumeOffset[client]=0;
    ascChat.voiceMuted[client]=qfalse;
	if (ascChat.recipient==client) ascChat.recipient=-1;
}

/* Per connection. Never match a new occupant by name or inherit a previous slot. */
int CL_AscVoiceVolume(int id) {
    if(id<0 || id>=MAX_CLIENTS || ascChat.voiceMuted[id])return 0;
    return 100+ascChat.volumeOffset[id];
}
static void ASC_VoiceAdjust(int step){
    int id=ascChat.recipient;
    if(id<0 || id>=MAX_CLIENTS || id==cl.snap.ps.clientNum || !ASC_ChatPlayer(id)[0])return;
    ascChat.focus=ASC_CHAT_GAIN_FOCUS;
    if(!step){
        if(ascChat.volumeOffset[id]==-100){
            ascChat.volumeOffset[id]=0;
            ascChat.voiceMuted[id]=qfalse;
        }else ascChat.voiceMuted[id]=!ascChat.voiceMuted[id];
        return;
    }
    ascChat.volumeOffset[id]=(int)Com_Clamp(-100,100,ascChat.volumeOffset[id]+step*10);
    ascChat.voiceMuted[id]=qfalse;
}
static void ASC_ToggleMic(void){
    extern void CL_AscVoiceStop(void);
    ascChat.focus=ASC_CHAT_MIC_FOCUS;
    CL_AscVoiceStop();
    Cvar_Set("ascMicMute",Cvar_VariableIntegerValue("ascMicMute")?"0":"1");
}

static int ASC_ChatIdentity(int client) {
	if (client<0 || client>=MAX_CLIENTS || !ASC_ChatPlayer(client)[0]) return 0;
	if (!ascChat.playerIdentity[client]) ascChat.playerIdentity[client]=++ascChat.nextIdentity;
	return ascChat.playerIdentity[client];
}

static qboolean ASC_ChatMuted(int identity) {
	int i;
	if (identity) for (i=0;i<ARRAY_LEN(ascChat.muted);i++)
		if (ascChat.muted[i]==identity) return qtrue;
	return qfalse;
}

static void ASC_ChatToggleMute(void) {
	int identity=ASC_ChatIdentity(ascChat.recipient),i,freeSlot=-1;
	if (!identity || ascChat.recipient==cl.snap.ps.clientNum) return;
	for (i=0;i<ARRAY_LEN(ascChat.muted);i++) {
		if (ascChat.muted[i]==identity) {
			ascChat.muted[i]=0;
			break;
		}
		if (!ascChat.muted[i] && freeSlot<0) freeSlot=i;
	}
	if (i==ARRAY_LEN(ascChat.muted) && freeSlot>=0) ascChat.muted[freeSlot]=identity;
	ascChat.scroll=0;
	ASC_ChatInvalidate();
}

static void ASC_ChatPortraitPath(const char *model,char *path,int size) {
	char base[MAX_QPATH],*skin;
	if (*model && !strstr(model,"..")) {
		Q_strncpyz(base,model,sizeof(base));
		skin=strchr(base,'/');
		if (skin) *skin++=0;
		if (skin && *skin) {
			Com_sprintf(path,size,"interface/portraits/%s/icon_%s.png",base,skin);
			Q_strlwr(path);
			if (FS_FOpenFileRead(path,NULL,qfalse)>0) return;
		}
		Com_sprintf(path,size,"interface/portraits/%s/icon_default.png",base);
		Q_strlwr(path);
		if (FS_FOpenFileRead(path,NULL,qfalse)>0) return;
		Com_sprintf(path,size,"players/%s/icon_default.png",base);
		if (FS_FOpenFileRead(path,NULL,qfalse)>0) return;
		Com_sprintf(path,size,"players/%s/tier1/icon.png",base);
		if (FS_FOpenFileRead(path,NULL,qfalse)>0) return;
	}
	Q_strncpyz(path,"interface/ascendant/server-flow-v2/icon-users.png",size);
}

static void ASC_ChatRecord(int sequence) {
	ascChatRecord_t r;int mode;const char *message=Cmd_Argv(1);
	if(sequence<=ascChat.lastSequence) return;
	ascChat.lastSequence=sequence;
	memset(&r,0,sizeof(r));
	mode=Cmd_Argc()>2?atoi(Cmd_Argv(2)):(!strcmp(Cmd_Argv(0),"tchat")?1:0);
	r.channel=(int)Com_Clamp(0,3,mode);
	r.sender=Cmd_Argc()>3?atoi(Cmd_Argv(3)):-1;
	r.identity=ASC_ChatIdentity(r.sender);
	if (r.identity) {
		const char *info=cl.gameState.stringData+cl.gameState.stringOffsets[CS_PLAYERS+r.sender];
		Q_strncpyz(r.model,Info_ValueForKey(info,"model"),sizeof(r.model));
		ASC_ChatPortraitPath(r.model,r.portrait,sizeof(r.portrait));
	}
	r.peer=Cmd_Argc()>4?atoi(Cmd_Argv(4)):-1;
	r.group=Cmd_Argc()>5?atoi(Cmd_Argv(5)):0;r.time=cls.realtime;
	r.relation=Cmd_Argc()>6?(int)Com_Clamp(0,3,atoi(Cmd_Argv(6))):(r.sender==cl.snap.ps.clientNum?1:0);
	Q_strncpyz(r.name,Cmd_Argc()>8?Cmd_Argv(7):(r.sender>=0?ASC_ChatPlayer(r.sender):""),sizeof(r.name));
	Q_CleanStr(r.name);Asc_ChatClean(r.name,sizeof(r.name),r.name);
	if(Cmd_Argc()>8) message=Cmd_Argv(8);
	if(r.channel==ASC_CHAT_PRIVATE && r.sender==cl.snap.ps.clientNum && r.peer>=0)
		Com_sprintf(r.text,sizeof(r.text),"[%s] %s",ASC_ChatPlayer(r.peer),message);
	else Q_strncpyz(r.text,message,sizeof(r.text));
	Q_CleanStr(r.text);
	/* Legacy chat delimiters are nonprinting; retain no control characters. */
	Asc_ChatClean(r.text,sizeof(r.text),r.text);
	if(!ascChat.writer && !ascChat.error) ascChat.writer=FS_BaseDir_FOpenFileWrite_HomeData(ASC_CHAT_SPOOL);
	if(!ascChat.writer || ascChat.count>2000000000/(int)sizeof(r)
		|| FS_Write(&r,sizeof(r),ascChat.writer)!=sizeof(r)) {ascChat.error=qtrue;return;}
	FS_Flush(ascChat.writer);ascChat.count++;
	if(ascChat.scroll==0) ASC_ChatInvalidate();
}
qboolean CL_AscChatServerCommand(int sequence) {
	const char *cmd=Cmd_Argv(0);
	if(!strcmp(cmd,"chat") || !strcmp(cmd,"tchat")) {
		ASC_ChatRecord(sequence);
		return Cmd_Argc()>3 && ASC_ChatMuted(ASC_ChatIdentity(atoi(Cmd_Argv(3))));
	}
	if(!strcmp(cmd,"asc_group")) {
		ascChat.group=atoi(Cmd_Argv(1));ascChat.owner=atoi(Cmd_Argv(2));
		ascChat.invite=atoi(Cmd_Argv(3));ascChat.inviter=atoi(Cmd_Argv(4));return qtrue;
	}
	return qfalse;
}
static void ASC_ChatOpenEditor(qboolean force);

void CL_AscChatOpen(int channel,int recipient) {
	if(clc.state!=CA_ACTIVE) return;
	if(Key_GetCatcher() & KEYCATCH_MESSAGE) {Key_SetCatcher(Key_GetCatcher() & ~KEYCATCH_MESSAGE);return;}
	ascChat.channel=channel;ascChat.recipient=recipient;
	ascChat.focus=0;ascChat.scroll=0;
	Field_Clear(&chatField);chatField.widthInChars=76;
	Field_Clear(&ascChat.search);ascChat.search.widthInChars=28;
	Key_SetCatcher(Key_GetCatcher() | KEYCATCH_MESSAGE);
	CL_AddReliableCommand("asc_chat state",qfalse);
	ASC_ChatInvalidate();
	ASC_ChatOpenEditor(qfalse);
}
static void ASC_ChatScan(void) {
	int budget=256, count, i;
	ascChatRecord_t records[16], *r;
	if(ascChat.cacheVersion!=ascChat.version) {
		ascChat.loaded=0;ascChat.scan=ascChat.count-1;ascChat.skip=ascChat.scroll;
		ascChat.cacheVersion=ascChat.version;
		if(ascChat.count) FS_BaseDir_FOpenFileRead(ASC_CHAT_SPOOL,&ascChat.reader);
	}
	while(ascChat.reader && budget>0 && ascChat.scan>=0 && ascChat.loaded<20) {
		count=ascChat.scan+1;
		if(count>ARRAY_LEN(records)) count=ARRAY_LEN(records);
		FS_Seek(ascChat.reader,(long)(ascChat.scan+1-count)*sizeof(records[0]),FS_SEEK_SET);
		if(FS_Read(records,count*sizeof(records[0]),ascChat.reader)!=count*sizeof(records[0])) {
			FS_FCloseFile(ascChat.reader);ascChat.reader=0;break;
		}
		budget-=count;
		for(i=count-1;i>=0 && ascChat.loaded<20;i--,ascChat.scan--) {
			r=&records[i];
			if(r->channel!=ascChat.channel || ASC_ChatMuted(r->identity) ||
				(ascChat.search.buffer[0] && !Q_stristr(r->text,ascChat.search.buffer) && !Q_stristr(r->name,ascChat.search.buffer))) continue;
			if(ascChat.skip>0) {ascChat.skip--;continue;}
			ascChat.cache[ascChat.loaded++]=*r;
		}
	}
	if(ascChat.reader && (ascChat.scan<0 || ascChat.loaded==20)) {FS_FCloseFile(ascChat.reader);ascChat.reader=0;}
}
static void ASC_ChatScroll(int amount) {
	ascChat.scroll=(int)Com_Clamp(0,ascChat.count>0?ascChat.count-1:0,ascChat.scroll+amount);
	ASC_ChatInvalidate();
}
static void ASC_ChatSelect(int direction) {
	int i,c=ascChat.recipient;
	for(i=0;i<MAX_CLIENTS;i++) {
		c=(c+direction+MAX_CLIENTS)%MAX_CLIENTS;
		if(c!=cl.snap.ps.clientNum && ASC_ChatPlayer(c)[0]) {ascChat.recipient=c;break;}
	}
}
static int ASC_ChatRosterFirst(void) {
	int i,n=0;
	for(i=0;i<MAX_CLIENTS;i++) if(i!=cl.snap.ps.clientNum && ASC_ChatPlayer(i)[0]) {
		if(i==ascChat.recipient) return (n/ASC_CHAT_ROSTER_ROWS)*ASC_CHAT_ROSTER_ROWS;n++;
	}
	return 0;
}
static void ASC_ChatSend(void) {
	char text[MAX_SAY_TEXT],command[MAX_STRING_CHARS];
	Asc_ChatClean(text,sizeof(text),chatField.buffer);
	if(!text[0] || clc.state!=CA_ACTIVE || ascChat.focus==3) return;
	if(ascChat.channel==ASC_CHAT_PRIVATE) {
		if(ascChat.recipient<0 || !ASC_ChatPlayer(ascChat.recipient)[0]) return;
		Com_sprintf(command,sizeof(command),"tell %d \"%s\"",ascChat.recipient,text);
	} else if(ascChat.channel==ASC_CHAT_GROUP) {
		if(!ascChat.group) return;
		Com_sprintf(command,sizeof(command),"asc_chat send %d \"%s\"",ascChat.group,text);
	} else Com_sprintf(command,sizeof(command),"%s \"%s\"",ascChat.channel==ASC_CHAT_TEAM?"say_team":"say",text);
	CL_AddReliableCommand(command,qfalse);Field_Clear(&chatField);chatField.widthInChars=76;
	ascChat.scroll=0;ASC_ChatInvalidate();
}
static qboolean ASC_ChatCanGroupAction(int action) {
	switch (action) {
	case 0: return !ascChat.group;
	case 1: return ascChat.group && ascChat.owner==cl.snap.ps.clientNum && ascChat.recipient>=0;
	case 2: return ascChat.invite && !ascChat.group;
	case 3: return ascChat.group!=0;
	}
	return qfalse;
}

static void ASC_ChatAction(int action) {
	char command[96];command[0]=0;
	
	if(action==0 && !ascChat.group) Q_strncpyz(command,"asc_chat create",sizeof(command));
	if(action==1 && ascChat.group && ascChat.owner==cl.snap.ps.clientNum && ascChat.recipient>=0)
		Com_sprintf(command,sizeof(command),"asc_chat invite %d",ascChat.recipient);
	if(action==2 && ascChat.invite && !ascChat.group)
		Com_sprintf(command,sizeof(command),"asc_chat accept %d",ascChat.invite);
	if(action==3 && ascChat.group) Q_strncpyz(command,"asc_chat leave",sizeof(command));
	if(command[0]) {
		CL_AddReliableCommand(command,qfalse);
		Q_strncpyz(ascChat.notice,Asc_LocalizedText("GROUP REQUEST SENT"),sizeof(ascChat.notice));
		ascChat.queryTime=cls.realtime;
	} else Q_strncpyz(ascChat.notice,Asc_LocalizedText(
		action==2?"AN INVITATION IS REQUIRED":
		action==1?"CREATE A GROUP AND SELECT A PLAYER":"GROUP ACTION UNAVAILABLE"),sizeof(ascChat.notice));
}
static void ASC_ChatChannel(int channel) {
	ascChat.channel=(channel+4)%4;ascChat.scroll=0;
	if (ascChat.focus==ASC_CHAT_MUTE_FOCUS && ascChat.channel!=ASC_CHAT_GLOBAL) ascChat.focus=1;
	ASC_ChatInvalidate();
}
void CL_AscChatMouse(int dx,int dy) {
	ascChat.mx=Com_Clamp(0,639,ascChat.mx+dx*640.0f/cls.glconfig.vidWidth);
	ascChat.my=Com_Clamp(0,479,ascChat.my+dy*480.0f/cls.glconfig.vidHeight);
}
void CL_AscChatMousePosition(int x,int y) {
	ascChat.mx=Com_Clamp(0,639,x*640.0f/cls.glconfig.vidWidth);
	ascChat.my=Com_Clamp(0,479,y*480.0f/cls.glconfig.vidHeight);
}
static void ASC_ChatViewProfile(void) {
	if (ascChat.recipient<0 || !ASC_ChatPlayer(ascChat.recipient)[0]) return;
	Cbuf_ExecuteText(EXEC_APPEND,va("ui_profile chat %d\n",ascChat.recipient));
}

static void ASC_ChatClick(void) {
	int i,n=0,first=ASC_ChatRosterFirst();float x=ascChat.mx,y=ascChat.my;
	if(x>=442 && x<568 && y>=45 && y<68){ASC_ToggleMic();return;}
    if(x>=450 && x<590 && y>=294 && y<317){ASC_VoiceAdjust(x<478?-1:x>=562?1:0);return;}
    if(x>=574 && x<592 && y>=48 && y<66) {Key_SetCatcher(Key_GetCatcher() & ~KEYCATCH_MESSAGE);return;}
	if(y>=73 && y<99 && x>=48 && x<592) {ASC_ChatChannel((int)(x-48)/136);return;}
	if(y>=111 && y<133 && ascChat.channel==ASC_CHAT_GROUP && x>=48 && x<592) {
		int action=(int)(x-48)/136;
		if (ASC_ChatCanGroupAction(action)) ASC_ChatAction(action);
		return;
	}
	if (x>=450 && x<592 && y>=318 && y<336) {
		ascChat.focus=ASC_CHAT_PROFILE_FOCUS;ASC_ChatViewProfile();return;
	}
	if (x>=450 && x<592 && y>=336 && y<355 && ascChat.channel==ASC_CHAT_GLOBAL) {
		ascChat.focus=ASC_CHAT_MUTE_FOCUS;ASC_ChatToggleMute();return;
	}
	if(x>=450 && x<592 && y>=162 && y<162+ASC_CHAT_ROSTER_ROWS*12) {
		for(i=0;i<MAX_CLIENTS;i++) if(i!=cl.snap.ps.clientNum && ASC_ChatPlayer(i)[0]) {
			if(n++==first+(int)(y-162)/12) {ascChat.recipient=i;ascChat.focus=1;return;}
		}
	}
	if(y>=139 && y<157 && x<440) {ascChat.focus=3;return;}
	if(y>=370 && y<392) {ascChat.focus=0;ASC_ChatOpenEditor(qtrue);}
}
void CL_AscChatChar(int ch) {
	if(ascChat.focus!=3) ascChat.focus=0;
	if(ch>=32 && strlen(ascChat.focus==3?ascChat.search.buffer:chatField.buffer)>=(ascChat.focus==3?48:MAX_SAY_TEXT-1)) return;
	Field_CharEvent(ascChat.focus==3?&ascChat.search:&chatField,ch);
	if(ascChat.focus==3) {ascChat.scroll=0;ASC_ChatInvalidate();}
}
static void ASC_ChatOpenEditor(qboolean force) {
	if (!uivm || ascChat.editing || (!force && !ASC_ChatPadActive())) return;
	ascChat.editingSearch = ascChat.focus == 3;
	if (!ascChat.editingSearch) ascChat.focus = 0;
	Cvar_Set("ui_chatEditorText",ascChat.editingSearch ? ascChat.search.buffer : chatField.buffer);
	Cvar_SetValue("ui_chatEditorCapacity",ascChat.editingSearch ? 49 : MAX_SAY_TEXT);
	Cvar_Set("ui_chatEditorState","");
	VM_Call(uivm,UI_SET_ACTIVE_MENU,7);
	ascChat.editing = !strcmp(Cvar_VariableString("ui_chatEditorState"),"open");
	Cvar_Set("ui_chatEditorText","");
	if (!ascChat.editing) ASC_ChatClearEditor();
}

static void ASC_ChatFinishEditor(void) {
	if (!ascChat.editing || (Key_GetCatcher() & KEYCATCH_UI)) return;
	if (!strcmp(Cvar_VariableString("ui_chatEditorState"),"commit")) {
		field_t *field = ascChat.editingSearch ? &ascChat.search : &chatField;
		Cvar_VariableStringBuffer("ui_chatEditorText",field->buffer,
			ascChat.editingSearch ? 49 : MAX_SAY_TEXT);
		field->cursor = strlen(field->buffer);
		field->scroll = 0;
		if (ascChat.editingSearch) {
			ascChat.scroll = 0;
			ASC_ChatInvalidate();
		} else {
			ASC_ChatSend();
		}
	}
	ASC_ChatClearEditor();
}

void CL_AscChatKey(int key) {
	if(key==K_JOY8) {ASC_ChatSend();return;}
	if(key==K_JOY5) {ASC_ChatChannel(ascChat.channel-1);return;}
	if(key==K_JOY6) {ASC_ChatChannel(ascChat.channel+1);return;}
	if(key==K_JOY3) {ASC_ChatOpenEditor(qtrue);return;}
	if(key==K_JOY4) key=K_TAB;
	if(key==K_JOY1) {
		if(ascChat.focus==0 || ascChat.focus==3) {ASC_ChatOpenEditor(qtrue);return;}
		key=K_ENTER;
	}
	if(key==K_JOY2) key=K_ESCAPE;
	if(key==K_JOY29) key=K_UPARROW;if(key==K_JOY30) key=K_RIGHTARROW;
	if(key==K_JOY31) key=K_DOWNARROW;if(key==K_JOY32) key=K_LEFTARROW;
	if(key==K_ESCAPE) {
		Key_SetCatcher(Key_GetCatcher() & ~KEYCATCH_MESSAGE);
		ASC_ChatClearEditor();
		return;
	}
	if(key==K_TAB) {
		do {ascChat.focus=(ascChat.focus+(Key_IsDown(K_SHIFT)?7:1))%8;}
		while((ascChat.focus==2 && ascChat.channel!=ASC_CHAT_GROUP)
			|| (ascChat.focus==ASC_CHAT_MUTE_FOCUS && ascChat.channel!=ASC_CHAT_GLOBAL)
            || (ascChat.recipient<0 && ascChat.focus>=4 && ascChat.focus<=6));
		return;
	}
	if(ascChat.focus==ASC_CHAT_GAIN_FOCUS && (key==K_LEFTARROW || key==K_RIGHTARROW)){
        ASC_VoiceAdjust(key==K_LEFTARROW?-1:1);return;
    }
    if(key==K_ENTER || key==K_KP_ENTER) {
        if(ascChat.focus==ASC_CHAT_MIC_FOCUS){ASC_ToggleMic();return;}
        if(ascChat.focus==ASC_CHAT_GAIN_FOCUS){ASC_VoiceAdjust(0);return;}
		if(ascChat.focus==2 && ascChat.channel==3) {
			int i;
			if (!ASC_ChatCanGroupAction(ascChat.action))
				for(i=0;i<4;i++) if (ASC_ChatCanGroupAction(i)) { ascChat.action=i; break; }
			ASC_ChatAction(ascChat.action);
		}
		else if(ascChat.focus==ASC_CHAT_MUTE_FOCUS) ASC_ChatToggleMute();
		else if(ascChat.focus==1 || ascChat.focus==ASC_CHAT_PROFILE_FOCUS) ASC_ChatViewProfile();
		else ASC_ChatSend();
		return;
	}
	if(key==K_MOUSE1) {ASC_ChatClick();return;}
	if(key==K_MWHEELUP || key==K_MWHEELDOWN) {
		if(ascChat.mx>=448 && ascChat.my>=139 && ascChat.my<356) ASC_ChatSelect(key==K_MWHEELUP?-1:1);
		else ASC_ChatScroll(key==K_MWHEELUP?3:-3);return;
	}
	if(key==K_PGUP) {ASC_ChatScroll(3);return;}
	if(key==K_PGDN) {ASC_ChatScroll(-3);return;}
	if(key==K_UPARROW || key==K_DOWNARROW) {
		if(ascChat.focus==1) ASC_ChatSelect(key==K_UPARROW?-1:1);
		else ASC_ChatScroll(key==K_UPARROW?1:-1);return;
	}
	if(ascChat.focus==2 && (key==K_LEFTARROW || key==K_RIGHTARROW)) {
		int i;
		for(i=0;i<4;i++) {
			ascChat.action=(ascChat.action+(key==K_RIGHTARROW?1:3))%4;
			if (ASC_ChatCanGroupAction(ascChat.action)) break;
		}
		return;
	}
	Field_KeyDownEvent(ascChat.focus==3?&ascChat.search:&chatField,key);
	if(ascChat.focus==3) ASC_ChatInvalidate();
}
static void ASC_ChatBox(float x,float y,float w,float h,qboolean selected) {
	SCR_DrawPic(x,y,w,h,re.RegisterShaderNoMip(selected
		?"interface/ascendant/server-flow-v2/card-selected.png"
		:"interface/ascendant/server-flow-v2/panel.png"));
}

static void ASC_ChatText(float x,float y,float size,const char *text,float width) {
	vec4_t ink={0.83f,0.93f,1,1};SCR_AscChatText(x,y,size,ink,text,width);
}
static void ASC_ChatDrawAction(float x,float y,float w,float h,const char *label,qboolean selected) {
	static const vec4_t normal={.12f,.80f,1,1},active={.88f,.95f,1,1};
	float inset=w<=26?5:8;
	SCR_AscChatButton(x,y,w,h,selected);
	SCR_AscChatText(x+inset,y+(h-10)*.5f,5.5f,selected?active:normal,label,w-2*inset);
}

static const float *ASC_ChatBadgeColor(int relation) {
	static vec4_t colors[4]={{.7f,.75f,.8f,1},{.7f,.75f,.8f,1},{.45f,.75f,.60f,1},{.85f,.5f,.48f,1}};
	return colors[(int)Com_Clamp(0,3,relation)];
}
static void ASC_ChatDrawLog(void) {
	int i,j,n,k,len,start,end;float y=351;char wrapped[12][74],header[96];ascChatRecord_t *r;
	ASC_ChatScan();
	for(i=0;i<ascChat.loaded && y>169;i++) {
		const char *badge;
		char model[MAX_QPATH],*skin;
		qhandle_t portrait;
		r=&ascChat.cache[i];len=strlen(r->text);n=0;start=0;
		badge=Asc_ChatChannelBadge(r->channel,r->relation);
		while(start<len && n<12) {
			end=start+68;if(end>len) end=len;
			if(end<len) {for(k=end;k>start+35;k--) if(r->text[k]==' ') {end=k;break;}}
			Com_sprintf(wrapped[n++],74,"%.*s",end-start,r->text+start);
			start=end;while(r->text[start]==' ') start++;
		}
		Com_sprintf(header,sizeof(header),"%s%s%s   %02d:%02d",badge,*badge?" ":"",r->name,r->time/60000%100,r->time/1000%60);
		y-=n*10+13;
		if(y<164) break;
		Q_strncpyz(model,r->model,sizeof(model));
		skin=strchr(model,'/');
		if(skin) *skin++=0;
		portrait=0;
		if(!portrait) portrait=re.RegisterShaderNoMip(r->portrait[0]?r->portrait:"interface/ascendant/server-flow-v2/icon-users.png");
		SCR_DrawPic(55,y,20.0f*640.0f*cls.glconfig.vidHeight/(480.0f*cls.glconfig.vidWidth),20,portrait);
		SCR_AscChatText(80,y,5.6f,ASC_ChatBadgeColor(r->relation),header,350);
		for(j=0;j<n;j++) ASC_ChatText(80,y+11+10*j,5.4f,wrapped[j],350);
		y-=5;
	}
	if(!ascChat.loaded) ASC_ChatText(54,182,6,Asc_LocalizedText(ascChat.reader?"SEARCHING HISTORY...":"NO MESSAGES IN THIS CHANNEL"),378);
}
void CL_AscChatDraw(void) {
	int i,n,key,axis,first;char text[192];const char *family;
	vec4_t cyan={0.05f,0.7f,1,1};
	static const char *actions[]={"CREATE GROUP","INVITE","ACCEPT","LEAVE GROUP"};
	if(!(Key_GetCatcher() & KEYCATCH_MESSAGE) || clc.state!=CA_ACTIVE) return;
	ASC_ChatFinishEditor();
	if(cls.realtime-ascChat.queryTime>1000 || cls.realtime<ascChat.queryTime) {
		CL_AddReliableCommand("asc_chat state",qfalse);ascChat.queryTime=cls.realtime;
	}
	family=Cvar_VariableString("in_lastInputFamily");
	if(!(Key_GetCatcher() & KEYCATCH_UI) && !ascChat.editing && ASC_ChatPadActive() && cls.realtime>ascChat.axisTime) {
		axis=(int)Com_Clamp(0,MAX_JOYSTICK_AXIS-1,Cvar_VariableIntegerValue("j_forward_axis"));
		key=cl.joystickAxis[axis]>64?K_UPARROW:(cl.joystickAxis[axis]<-64?K_DOWNARROW:0);
		axis=(int)Com_Clamp(0,MAX_JOYSTICK_AXIS-1,Cvar_VariableIntegerValue("j_side_axis"));
		if(!key) key=cl.joystickAxis[axis]>64?K_RIGHTARROW:(cl.joystickAxis[axis]<-64?K_LEFTARROW:0);
		if(key) {CL_AscChatKey(key);ascChat.axisTime=cls.realtime+170;}
	}

	SCR_AscChatFrame(36,40,568,ascChat.channel==ASC_CHAT_GLOBAL?366:397);
	ASC_ChatText(50,46,8,Asc_LocalizedText("COMMUNICATIONS"),320);
    ASC_ChatDrawAction(442,45,126,22,Cvar_VariableIntegerValue("ascMicMute")?
        "MIC OFF":"MIC  /  PTT",ascChat.focus==ASC_CHAT_MIC_FOCUS);
	if (ascChat.channel==ASC_CHAT_GROUP) {
		if (ascChat.invite && !ascChat.group)
			Com_sprintf(text,sizeof(text),"%s: %s",Asc_LocalizedText("GROUP INVITATION"),ASC_ChatPlayer(ascChat.inviter));
		else if (ascChat.group)
			Com_sprintf(text,sizeof(text),"%s #%d",Asc_LocalizedText("GROUP READY"),ascChat.group);
		else Q_strncpyz(text,Asc_LocalizedText("CREATE A GROUP OR ACCEPT AN INVITATION"),sizeof(text));
		ASC_ChatText(54,103,4.6f,text,532);
	}
	ASC_ChatDrawAction(574,48,18,18,"X",qfalse);
	for(i=0;i<4;i++) ASC_ChatDrawAction(48+i*136,73,132,24,ASC_ChatLabel(i),i==ascChat.channel);
	if(ascChat.channel==3) for(i=0;i<4;i++) {
		if (!ASC_ChatCanGroupAction(i)) continue;
		ASC_ChatDrawAction(48+i*136,111,132,21,Asc_LocalizedText(actions[i]),ascChat.focus==2&&ascChat.action==i);
	} else {
		Com_sprintf(text,sizeof(text),"%s: %s",Asc_LocalizedText("SEND TO"),ascChat.channel==2?ASC_ChatPlayer(ascChat.recipient):ASC_ChatLabel(ascChat.channel));
		if (ascChat.channel==ASC_CHAT_PRIVATE) ASC_ChatText(54,117,5.5f,text,532);
	}
	SCR_AscChatButton(48,139,390,18,ascChat.focus==3);
	Com_sprintf(text,sizeof(text),"%s: %s%s",Asc_LocalizedText("SEARCH"),ascChat.search.buffer+ascChat.search.scroll,ascChat.focus==3?"_":"");
	ASC_ChatText(54,144,5.5f,text,378);
	ASC_ChatBox(48,161,390,195,qfalse);
	ASC_ChatBox(448,139,144,217,ascChat.focus==1);
	ASC_ChatText(454,145,6,Asc_LocalizedText("PLAYERS"),132);
	n=0;first=ASC_ChatRosterFirst();
	for(i=0;i<MAX_CLIENTS && n<first+ASC_CHAT_ROSTER_ROWS;i++) if(i!=cl.snap.ps.clientNum && ASC_ChatPlayer(i)[0]) {
		float y;
		qboolean muted;
		if(n++<first) continue;
		y=162+(n-first-1)*12;
		muted=ASC_ChatMuted(ascChat.playerIdentity[i]);
		if(i==ascChat.recipient) ASC_ChatBox(450,y,140,12,qtrue);
		ASC_ChatText(456,y+2,5.5f,ASC_ChatPlayer(i),(muted || !CL_AscVoiceVolume(i))?83:128);
		if(!CL_AscVoiceVolume(i)) ASC_ChatText(548,y+3,4,"VOL 0",41);
        else if(muted) ASC_ChatText(541,y+3,4,Asc_LocalizedText("MUTED"),45);
	}
	if (ascChat.recipient>=0) {
		int vol=CL_AscVoiceVolume(ascChat.recipient);
        const char *language=Cvar_VariableString("cl_gameLanguage");
        const char *label=(!Q_stricmp(language,"es") || !Q_stricmp(language,"pt"))?"VOZ":"VOL";
        Com_sprintf(text,sizeof(text),"%s  %d%%",label,vol);
        ASC_ChatDrawAction(451,294,26,22,"-",qfalse);
        ASC_ChatDrawAction(479,294,82,22,vol?text:(label[2]=='Z'?"VOZ OFF":"VOL OFF"),ascChat.focus==ASC_CHAT_GAIN_FOCUS || !vol);
        ASC_ChatDrawAction(563,294,26,22,"+",qfalse);
        ASC_ChatDrawAction(451,318,138,18,Asc_LocalizedText("VIEW PROFILE"),ascChat.focus==ASC_CHAT_PROFILE_FOCUS);
	}
	if (ascChat.channel==ASC_CHAT_GLOBAL) {
		if (ascChat.recipient>=0)
			ASC_ChatDrawAction(451,336,138,18,
                ASC_ChatMuted(ascChat.playerIdentity[ascChat.recipient])?"TEXT OFF":"TEXT ON",
				ascChat.focus==ASC_CHAT_MUTE_FOCUS);
		else ASC_ChatText(459,342,5,Asc_LocalizedText("SELECT PLAYER"),123);
	}
	ASC_ChatDrawLog();
	SCR_AscChatButton(48,369,544,23,ascChat.focus==0);
	Com_sprintf(text,sizeof(text),"%s%s",chatField.buffer+chatField.scroll,ascChat.focus==0?"_":"");
	ASC_ChatText(54,376,6,text,532);
	if(ascChat.channel!=ASC_CHAT_GLOBAL) {
		if(!ASC_ChatPadActive()) Q_strncpyz(text,Asc_LocalizedText("Tap message field for keyboard    /    Enter to send    /    X to close"),sizeof(text));
		else Com_sprintf(text,sizeof(text),Asc_LocalizedText("%s/%s: tabs | %s: focus | %s: keyboard | %s: back"),!strcmp(family,"ps")?"L1":"LB",!strcmp(family,"ps")?"R1":"RB",Asc_LocalizedText(!strcmp(family,"ps")?"Triangle":"Y"),Asc_LocalizedText(!strcmp(family,"ps")?"Square":"X"),Asc_LocalizedText(!strcmp(family,"ps")?"Circle":"B"));
		{
	        const char *lang=Cvar_VariableString("cl_gameLanguage");
	        const char *tips=!Q_stricmp(lang,"es")?"MIC silencia tu micro   /   Elige un jugador   /   -  y  + volumen   /   Pulsa VOZ para silenciar":
	            !Q_stricmp(lang,"pt")?"MIC silencia seu microfone   /   Selecione um jogador   /   -  e  + volume   /   Toque em VOZ para silenciar":
	            "MIC mutes your microphone   /   Select player   /   -  and  + volume   /   Press VOL to mute";
	        ASC_ChatText(54,403,4.5f,tips,532);
	    }
	    ASC_ChatText(54,422,4.5f,text,532);
	}

	if(ascChat.error) ASC_ChatText(54,101,5,Asc_LocalizedText("HISTORY DISK ERROR"),532);
	if(!strcmp(family,"mouse")) {SCR_FillRect(ascChat.mx-3,ascChat.my,7,1,cyan);SCR_FillRect(ascChat.mx,ascChat.my-3,1,7,cyan);}
}




