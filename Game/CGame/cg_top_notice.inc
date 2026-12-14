/* Reliable server events; copy names now so queued notices survive respawns. */
#define ASC_TOP_NOTICE_COUNT 16
typedef struct {
	char victim[MAX_NAME_LENGTH],attacker[MAX_NAME_LENGTH];
	int team,remaining;
} ascTopNotice_t;
static ascTopNotice_t ascTopNotices[ASC_TOP_NOTICE_COUNT];
static int ascTopNoticeHead,ascTopNoticeCount,ascTopNoticeUntil;
static int ascTopNoticeRoundStart;
static qhandle_t ascTopNoticeShader;

void CG_TopNoticeReset(void) {
	ascTopNoticeHead=ascTopNoticeCount=ascTopNoticeUntil=0;ascTopNoticeShader=0;
	ascTopNoticeRoundStart=0;
}

void CG_TopNoticeAdd(int victim,int attacker,int team,int remaining) {
	ascTopNotice_t *n;
	int slot,start;
	if(victim<0 || victim>=cgs.maxclients || attacker < -1 || attacker>=cgs.maxclients
		|| team<0 || team>=8 || remaining<0 || remaining>MAX_CLIENTS) return;
	start=atoi(Info_ValueForKey(CG_ConfigString(CS_ASCENDANT_BATTLE_ROYALE),"start"));
	if(start!=ascTopNoticeRoundStart) {
		ascTopNoticeHead=ascTopNoticeCount=ascTopNoticeUntil=0;ascTopNoticeRoundStart=start;
	}
	if(ascTopNoticeCount==ASC_TOP_NOTICE_COUNT) {
		ascTopNoticeHead=(ascTopNoticeHead+1)%ASC_TOP_NOTICE_COUNT;
		ascTopNoticeCount--;ascTopNoticeUntil=0;
	}
	slot=(ascTopNoticeHead+ascTopNoticeCount++)%ASC_TOP_NOTICE_COUNT;n=&ascTopNotices[slot];
	Q_strncpyz(n->victim,cgs.clientinfo[victim].name,sizeof(n->victim));Q_CleanStr(n->victim);
	if(attacker>=0) {Q_strncpyz(n->attacker,cgs.clientinfo[attacker].name,sizeof(n->attacker));Q_CleanStr(n->attacker);}
	else n->attacker[0]=0;
	n->team=team;n->remaining=remaining;
}

static void CG_TopNoticeLine(float y,const char *text,int cw,int ch,const float *color) {
	CG_DrawStringExt(-1,320-CG_DrawStrlen(text)*cw/2,y,text,color,qtrue,qtrue,cw,ch,0);
}

static void CG_DrawTopNotice(void) {
	ascTopNotice_t *n;
	char line[128];
	vec4_t gold={1,0.85f,0.3f,1};
	const char *battle;
	if(!cg.snap || !ascTopNoticeCount || cg.showScores) return;
	battle=CG_ConfigString(CS_ASCENDANT_BATTLE_ROYALE);
	if(!atoi(Info_ValueForKey(battle,"power"))) {CG_TopNoticeReset();return;}
	if(ascTopNoticeRoundStart!=atoi(Info_ValueForKey(battle,"start"))) {CG_TopNoticeReset();return;}
	if(ascTopNoticeUntil && cg.time>=ascTopNoticeUntil) {
		ascTopNoticeHead=(ascTopNoticeHead+1)%ASC_TOP_NOTICE_COUNT;
		ascTopNoticeCount--;ascTopNoticeUntil=0;
		if(!ascTopNoticeCount) return;
	}
	n=&ascTopNotices[ascTopNoticeHead];
	if(!ascTopNoticeUntil) ascTopNoticeUntil=cg.time+(n->remaining==0 ? 5500 : 3500);
	if(!ascTopNoticeShader) ascTopNoticeShader=trap_R_RegisterShader("interface/ascendant/top_zeno_elimination_v1");
	trap_R_SetColor(NULL);
	CG_DrawPic(qfalse,72,255,496,165,ascTopNoticeShader);
	if(n->remaining==0) Com_sprintf(line,sizeof(line),CG_LocalizedText("TEAM %c ELIMINATED"),'A'+n->team);
	else Q_strncpyz(line,CG_LocalizedText("PLAYER ELIMINATED"),sizeof(line));
	CG_TopNoticeLine(313,line,6,10,gold);
	CG_TopNoticeLine(329,n->victim,5,9,colorWhite);
	if(n->attacker[0]) Com_sprintf(line,sizeof(line),CG_LocalizedText("ELIMINATED BY %s"),n->attacker);
	else Q_strncpyz(line,CG_LocalizedText("OUT OF THE RING"),sizeof(line));
	CG_TopNoticeLine(344,line,4,8,colorWhite);
	if(n->remaining>0) {
		if(n->remaining==1) Com_sprintf(line,sizeof(line),CG_LocalizedText("TEAM %c: ONE REMAINING"),'A'+n->team);
		else Com_sprintf(line,sizeof(line),CG_LocalizedText("TEAM %c: %d REMAINING"),'A'+n->team,n->remaining);
		CG_TopNoticeLine(358,line,4,7,gold);
	}
}
