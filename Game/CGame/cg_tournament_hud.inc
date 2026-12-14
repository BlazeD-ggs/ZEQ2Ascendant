#include "../../Shared/ascendant_tournament.h"

static const vec4_t tourneyPanel={.018f,.048f,.092f,.96f};
static const vec4_t tourneyEdge={.20f,.44f,.62f,.82f};
static const vec4_t tourneyDim={.47f,.59f,.70f,1};
static const vec4_t tourneyShade={.004f,.012f,.028f,.77f};
static const vec4_t tourneyBlue={.08f,.52f,.78f,1};

static const char *CG_TourneyInfo(void) {
	const char *info;
	if(cgs.gametype!=GT_TOURNAMENT)return NULL;
	info=CG_ConfigString(CS_ASCENDANT_TOURNAMENT);
	return atoi(Info_ValueForKey(info,"active"))?info:NULL;
}

static int CG_TourneyInt(const char *info,const char *key) {
	const char *value=Info_ValueForKey(info,key);
	return value[0]?atoi(value):-1;
}

static void CG_TourneyText(float x,float y,float h,float w,int centered,const char *text,const float *ink) {
	CH_Text(x*cgs.screenXScale,y*cgs.screenYScale,h*cgs.screenYScale,
		w*cgs.screenXScale,centered,text,ink);
}

static void CG_TourneyPanel(float x,float y,float w,float h,const float *edge) {
	CG_FillRect(x,y,w,h,tourneyPanel);
	CG_DrawRect(x,y,w,h,.65f,edge);
	CG_FillRect(x,y,w,2,edge);
	CG_FillRect(x+w-11,y+h-2,11,2,edge);
}

static qhandle_t CG_TourneyIcon(const char *name) {
	return trap_R_RegisterShaderNoMip(va("interface/ascendant/server-flow-v2/icon-%s.png",name));
}

static const char *CG_TourneyEntry(int id) {
 if(id<ASC_TOURNAMENT_ENTRY_BASE||id>=ASC_TOURNAMENT_ENTRY_BASE+ASC_TOURNAMENT_ENTRIES)return NULL;
 return CG_ConfigString(CS_ASCENDANT_TOURNAMENT_ENTRIES+id-ASC_TOURNAMENT_ENTRY_BASE);
}

static void CG_TourneyName(int client,char *name,int size) {
 const char *entry=CG_TourneyEntry(client);
 if(entry && entry[0]){
  char model[MAX_QPATH],owner[MAX_QPATH],*slash;
  int person=atoi(Info_ValueForKey(entry,"person"));
  Q_strncpyz(model,Info_ValueForKey(entry,"model"),sizeof(model));
  if((slash=strchr(model,'/'))!=NULL)*slash=0;
  if(person)Com_sprintf(owner,sizeof(owner),CG_LocalizedText("Player %d"),person);
  else Q_strncpyz(owner,Info_ValueForKey(entry,"name"),sizeof(owner));
  Com_sprintf(name,size,"%s / %s",owner,model);
 }else if(client>=0&&client<cgs.maxclients&&cgs.clientinfo[client].infoValid) {
  Q_strncpyz(name,cgs.clientinfo[client].name,size);
  Q_CleanStr(name);
 }else Q_strncpyz(name,"--",size);
}

static float CG_TourneyPortrait(float x,float y,float h,int client) {
	qhandle_t icon=0;
	float w=h*cgs.screenYScale/cgs.screenXScale;
	const char *entry=CG_TourneyEntry(client);
	if(entry && entry[0]){
		char model[MAX_QPATH],*slash;
		Q_strncpyz(model,Info_ValueForKey(entry,"model"),sizeof(model));
		if((slash=strchr(model,'/'))!=NULL)*slash=0;
		icon=trap_R_RegisterShaderNoMip(va("players/%s/tier1/icon.png",model));
	}
	if(client>=0&&client<cgs.maxclients&&cgs.clientinfo[client].infoValid) {
		clientInfo_t *ci=&cgs.clientinfo[client];
		int tier=(int)Com_Clamp(0,ARRAY_LEN(ci->tierConfig)-1,ci->tierCurrent);
		/* Spectators may still have a placeholder model loaded. Its icon belongs
		 * to a different fighter, so use the selected roster model's art. */
		if(!ci->deferred){
			icon=CG_TierPortrait(ci,tier);
			if(!icon)icon=ci->modelIcon;
		}
		if(!icon && ci->modelName[0]){
			icon=trap_R_RegisterShaderNoMip(va("players/%s/tier%d/icon.png",ci->modelName,tier+1));
			if(!icon)icon=trap_R_RegisterShaderNoMip(va("players/%s/icon_default.png",ci->modelName));
		}
	}
	if(!icon)icon=CG_TourneyIcon("users");
	if(icon)CG_DrawPic(qfalse,x,y,w,h,icon);
	return w;
}

static void CG_TourneyCard(float x,float y,float w,float h,int client,qboolean active,int result) {
	char name[MAX_QPATH];
	float portrait;
	const float *edge=result>0?ascHudGold:active?ascHudCyan:tourneyEdge;
	const float *ink=client<0||result==0?tourneyDim:result>0?ascHudGold:ascHudInk;
	CG_TourneyName(client,name,sizeof(name));
	CG_TourneyPanel(x,y,w,h,edge);
	CG_ScoreRow(client,x,y,w,h);
	portrait=CG_TourneyPortrait(x+4,y+3,h-6,client);
	if(result>0&&w>=80) {
		float size=(h-8)*cgs.screenYScale/cgs.screenXScale;
		CG_DrawPic(qfalse,x+w-size-4,y+4,size,h-8,CG_TourneyIcon("check"));
		w-=size+2;
	}
	CG_TourneyText(x+portrait+8,y+h*.29f,h*.39f,w-portrait-12,0,name,ink);
}

static void CG_TourneyPath(float x1,float y1,float x2,float y2,const float *color) {
	float middle=(x1+x2)*.5f;
	CG_FillRect(x1<middle?x1:middle,y1,fabs(x1-middle),.8f,color);
	CG_FillRect(middle,y1<y2?y1:y2,.8f,fabs(y2-y1)+.8f,color);
	CG_FillRect(x2<middle?x2:middle,y2,fabs(x2-middle),.8f,color);
}

static void CG_TourneyBracket(const char *info,int size,int phase,int round,int match,int seconds) {
	static const float x8[]={22,164,267},w8[]={119,91,106};
	static const float x16[]={20,125,214,288},w16[]={92,76,65,64};
	const float *xs=size==16?x16:x8,*widths=size==16?w16:w8;
	static const char *stageLabels[]={"ROUND OF 16","QUARTERS","SEMIS","FINAL"};
	int fighters[16],winners[15],side,stage,i,j,count,offset,index,client,next,previous,stages=size==16?3:2;
	int finalA=CG_TourneyInt(info,"f0"),finalB=CG_TourneyInt(info,"f1");
	float top=100,span=290,unit=span/(size*.5f),height=size==16?22:31;
	float x,goalX,goalY,y,centers[2]={224,263};
	qboolean active;
	char label[128],detail[36],name[MAX_QPATH];
	const char *status;
	for(i=0;i<size;i++)fighters[i]=CG_TourneyInt(info,va("p%d",i));
	for(i=0;i<size-1;i++)winners[i]=CG_TourneyInt(info,va("w%d",i));

	if(!ascTournamentBackdrop)
		ascTournamentBackdrop=trap_R_RegisterShaderNoMip("interface/ascendant/tournament_arena_lobby.jpg");
	if(!cg.showScores && ascTournamentBackdrop){
		float aspect=(float)cgs.glconfig.vidWidth/cgs.glconfig.vidHeight;
		float sx=aspect<1.7778f?aspect/1.7778f:1,sy=aspect>1.7778f?1.7778f/aspect:1;
		trap_R_SetColor(NULL);
		trap_R_DrawStretchPic(0,0,cgs.glconfig.vidWidth,cgs.glconfig.vidHeight,
			(1-sx)*.5f,(1-sy)*.5f,(1+sx)*.5f,(1+sy)*.5f,ascTournamentBackdrop);
	}
	if(cg.showScores)CG_ScorePanel(12,21,616,420);
	else CG_FillRect(12,21,616,437,tourneyShade);
	CG_FillRect(12,21,616,2,tourneyBlue);
	CG_TourneyText(320,34,20,438,1,CG_LocalizedText("ASCENDANT TOURNAMENT"),ascHudInk);
	status=phase==ASC_TOURNEY_CHECKIN?"TOURNAMENT LOBBY":phase==ASC_TOURNEY_BREAK?"MATCH BREAK":
		phase==ASC_TOURNEY_CHAMPION?"TOURNAMENT COMPLETE":
		phase==ASC_TOURNEY_HANDOFF?"Waiting for a tournament controller":"LIVE BRACKET";
	Com_sprintf(detail,sizeof(detail),CG_LocalizedText("%d FIGHTERS"),size);
	Com_sprintf(label,sizeof(label),"%s   /   %s",CG_LocalizedText(status),detail);
	CG_TourneyText(320,62,9,330,1,label,ascHudGold);

	for(side=0;side<2;side++) {
		for(stage=0;stage<stages;stage++) {
			count=size>>(stage+1);
			offset=stage?size-(size>>(stage-1)):0;
			x=side?640-xs[stage]-widths[stage]:xs[stage];
			CG_TourneyText(x+widths[stage]*.5f,86,9,widths[stage],1,
				CG_LocalizedText(stageLabels[stage+3-stages]),tourneyDim);
			for(i=0;i<count;i++) {
				index=i+side*count;
				client=stage?winners[offset+index]:fighters[index];
				next=winners[size-(size>>stage)+index/2];
				y=top+(i+.5f)*unit*(1<<stage);
				if(stage+1==stages) {
					goalX=side?xs[stages]+widths[stages]:xs[stages];
					goalY=centers[side];
				} else {
					goalX=side?640-xs[stage+1]:xs[stage+1];
					goalY=top+(i/2+.5f)*unit*(1<<(stage+1));
				}
				CG_TourneyPath(side?x:x+widths[stage],y,goalX,goalY,
					next>=0&&client==next?ascHudGold:tourneyEdge);
				active=phase==ASC_TOURNEY_INTRO||phase==ASC_TOURNEY_FIGHT;
				CG_TourneyCard(x,y-height*.5f,widths[stage],height,client,
					active&&round==stage&&match==index/2,next<0||client<0?-1:next==client);
			}
		}
	}
	x=xs[stages]; j=widths[stages];
	CG_TourneyPanel(x-4,188,j+8,110,round==stages?ascHudGold:tourneyEdge);
	CG_TourneyText(320,195,11,j,1,CG_LocalizedText("FINAL"),ascHudGold);
	for(side=0;side<2;side++){
		previous=winners[size-4+side];
		CG_TourneyCard(x,centers[side]-11,j,22,previous,round==stages, winners[size-2]<0?-1:previous==winners[size-2]);
	}
	CG_TourneyText(320,280,9,j,1,va("%d  -  %d",finalA,finalB),ascHudInk);
	if(winners[size-2]>=0){
		CG_TourneyName(winners[size-2],name,sizeof(name));
		CG_TourneyPanel(241,362,158,46,ascHudGold);
		CG_TourneyText(320,370,8,150,1,CG_LocalizedText("WINNER"),ascHudGold);
		CG_TourneyText(320,385,12,146,1,name,ascHudInk);
	}

	if(phase==ASC_TOURNEY_CHECKIN){
		count=0;
		for(i=0;i<size;i++)if(fighters[i]>=0)count++;
		if(seconds>0)Com_sprintf(label,sizeof(label),CG_LocalizedText("Tournament starts in %d:%02d"),seconds/60,seconds%60);
		else Com_sprintf(label,sizeof(label),"%s   %d/%d",CG_LocalizedText(count<2?
		 "WAITING FOR PARTICIPANTS":"Waiting for tournament start"),count,size);
	}else if(phase==ASC_TOURNEY_BREAK) {
		Com_sprintf(label,sizeof(label),CG_LocalizedText("NEXT MATCH IN %d"),seconds);
	}else if(phase==ASC_TOURNEY_CHAMPION) {
		Com_sprintf(label,sizeof(label),CG_LocalizedText("NEXT TOURNAMENT IN %d:%02d"),seconds/60,seconds%60);
	}else Com_sprintf(label,sizeof(label),CG_LocalizedText("ROUND %d  MATCH %d"),round+1,match+1);
	CG_TourneyPanel(182,415,276,26,tourneyEdge);
	CG_TourneyText(320,422,10,252,1,label,ascHudInk);
}

static void CG_TourneyFaceOff(const char *info,int phase,int round,int match,int seconds) {
	char label[64];
	int multi=CG_TourneyInt(info,"cap")>0;
	int first=CG_TourneyInt(info,multi?"ea":"a"),second=CG_TourneyInt(info,multi?"eb":"b");
	int start=CG_TourneyInt(info,"start"),end=CG_TourneyInt(info,"end");
	qboolean intro=phase==ASC_TOURNEY_INTRO;
	float progress=Com_Clamp(0,1,(end-cg.time)/(float)ASC_TOURNAMENT_COUNTDOWN);
	if(intro){
		CG_FillRect(0,0,640,25,tourneyShade);
		CG_FillRect(0,455,640,25,tourneyShade);
		Com_sprintf(label,sizeof(label),CG_LocalizedText("ROUND %d  MATCH %d"),round+1,match+1);
		CG_TourneyPanel(219,335,202,20,tourneyEdge);
		CG_TourneyText(320,340,9,184,1,label,ascHudCyan);
		CG_TourneyCard(89,363,192,44,first,qtrue,-1);
		CG_TourneyCard(359,363,192,44,second,qfalse,-1);
		if(CG_TourneyInt(info,"shared")>0){
			if(CG_TourneyEntry(first))CG_TourneyText(185,420,10,192,1,CG_LocalizedText("Controller 1"),ascHudCyan);
			if(CG_TourneyEntry(second))CG_TourneyText(455,420,10,192,1,
			 CG_LocalizedText(CG_TourneyEntry(first)?"Controller 2":"Controller 1"),ascHudCyan);
		}
		CG_TourneyPanel(286,358,68,54,ascHudGold);
		CG_TourneyText(320,365,10,58,1,"VS",ascHudGold);
		CG_TourneyText(320,380,22,56,1,va("%02d",seconds),ascHudInk);
		CG_FillRect(89,415,462,2,tourneyPanel);
		CG_FillRect(89,415,462*progress,2,ascHudGold);
	} else {
		float top=multi?64:9;
		CG_TourneyCard(188,top,106,25,first,qtrue,-1);
		CG_TourneyCard(346,top,106,25,second,qfalse,-1);
		CG_TourneyPanel(296,top,48,25,ascHudGold);
		if(start>0&&cg.time-start<1250)Q_strncpyz(label,CG_LocalizedText("FIGHT NOW"),sizeof(label));
		else Com_sprintf(label,sizeof(label),"%d:%02d",seconds/60,seconds%60);
		CG_TourneyText(320,top+7,10,42,1,label,ascHudGold);
		if(round==(CG_TourneyInt(info,"size")==16?3:2)) {
			CG_TourneyPanel(296,top+27,48,15,tourneyEdge);
			CG_TourneyText(320,top+30,8,42,1,va("%d - %d",CG_TourneyInt(info,"f0"),CG_TourneyInt(info,"f1")),ascHudInk);
		}
	}
}

static qboolean CG_TourneyChampion(const char *info,int seconds) {
	char name[MAX_QPATH],timer[96];
	int client=CG_TourneyInt(info,CG_TourneyInt(info,"cap")>0?"ec":"champ");
	int elapsed=cg.time-CG_TourneyInt(info,"cstart");
	float w;
	CG_TourneyName(client,name,sizeof(name));
	Com_sprintf(timer,sizeof(timer),CG_LocalizedText("NEXT TOURNAMENT IN %d:%02d"),seconds/60,seconds%60);
	if(elapsed>=ASC_TOURNAMENT_VICTORY_SHOTS){
		CG_TourneyPanel(202,9,236,37,ascHudGold);
		CG_TourneyText(320,15,11,216,1,name,ascHudGold);
		CG_TourneyText(320,30,8,216,1,timer,ascHudInk);
		return qfalse;
	}
	CG_FillRect(0,0,640,25,tourneyShade);
	CG_FillRect(0,455,640,25,tourneyShade);
	CG_TourneyPanel(151,340,338,87,ascHudGold);
	CG_FillRect(155,344,3,79,ascHudGold);
	w=CG_TourneyPortrait(165,352,60,client);
	CG_TourneyText(180+w,351,9,285-w,0,CG_LocalizedText("ASCENDANT TOURNAMENT CHAMPION"),ascHudGold);
	CG_TourneyText(180+w,369,22,276-w,0,name,ascHudInk);
	CG_TourneyText(180+w,404,9,271-w,0,timer,tourneyDim);
	w=22*cgs.screenYScale/cgs.screenXScale;
	trap_R_SetColor(ascHudGold);
	CG_DrawPic(qfalse,476-w,395,w,22,CG_TourneyIcon("star"));
	trap_R_SetColor(NULL);
	return qtrue;
}

/* Close over the arena and open on the result, independent of frame rate. */
static void CG_TourneyBracketCurtain(float coverage) {
	static const vec4_t ink={.009f,.025f,.052f,1};
	float edge;
	coverage=Com_Clamp(0,1,coverage);
	if(coverage<=0)return;
	edge=240*coverage*coverage*(3-2*coverage);
	CG_FillRect(0,0,640,edge,ink);
	CG_FillRect(0,480-edge,640,edge,ink);
	CG_FillRect(0,edge-1,640,1,tourneyBlue);
	CG_FillRect(0,480-edge,640,1,tourneyBlue);
	CG_FillRect(276,edge-1,88,1,ascHudGold);
	CG_FillRect(276,480-edge,88,1,ascHudGold);
}

static qboolean CG_DrawTournamentBracket(void) {
	const char *info=CG_TourneyInfo();
	int size,phase,round,match,seconds,end;
	if(!info)return qfalse;
	size=CG_TourneyInt(info,"size");
	if(size!=8&&size!=16)return qfalse;
	phase=CG_TourneyInt(info,"phase");
	round=CG_TourneyInt(info,"round");
	match=CG_TourneyInt(info,"match");
	end=CG_TourneyInt(info,"end");
	seconds=end>cg.time?(end-cg.time+999)/1000:0;
	if(!cg.showScores){
		if(phase==ASC_TOURNEY_DEFEAT) {
			if(end<=0||end-cg.time>=320)return qfalse;
			CG_TourneyBracketCurtain(1-(end-cg.time)/320.0f);
			return qtrue;
		}
		if(phase==ASC_TOURNEY_CHAMPION)return CG_TourneyChampion(info,seconds);
		if(phase==ASC_TOURNEY_FIGHT||phase==ASC_TOURNEY_INTRO){
			CG_TourneyFaceOff(info,phase,round,match,seconds);
			return phase==ASC_TOURNEY_INTRO;
		}
	}
	CG_TourneyBracket(info,size,phase,round,match,seconds);
	if(phase==ASC_TOURNEY_BREAK&&end>0)
		CG_TourneyBracketCurtain(1-(cg.time-(end-ASC_TOURNAMENT_BRACKET_HOLD))/540.0f);
	return qtrue;
}
