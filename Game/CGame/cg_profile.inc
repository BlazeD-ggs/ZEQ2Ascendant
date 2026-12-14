#include "../../Shared/asc_profile_goals.h"
#include "../../Shared/asc_profile_titles.h"

typedef struct {
	int type,value;
} profileNotice_t;
enum { PN_LEVEL, PN_ACHIEVEMENT, PN_MEDAL };
static profileNotice_t profileNotices[AP_MAX_TITLE+4];
static int profileNoticeHead,profileNoticeCount,profileNoticeStart;

static void CG_AddProfileNotice(int type,int value) {
	int slot;
	if (profileNoticeCount>=ARRAY_LEN(profileNotices)) return;
	slot=(profileNoticeHead+profileNoticeCount)%ARRAY_LEN(profileNotices);
	profileNotices[slot].type=type;
	profileNotices[slot].value=value;
	if (!profileNoticeCount) profileNoticeStart=0;
	profileNoticeCount++;
}

void CG_DrawProfileNotice(void (*drawText)(float,float,float,float,int,const char *,const float *)) {
	const profileNotice_t *notice;
	const char *label,*detail;
	int elapsed,now=trap_Milliseconds();
	float x=18,y=65;
	vec4_t ink={.89f,.95f,1,1},cyan={.12f,.76f,1,1};
	if (!profileNoticeCount) return;
	if (!profileNoticeStart || now<profileNoticeStart) profileNoticeStart=now;
	elapsed=now-profileNoticeStart;
	if (elapsed>=3200) {
		profileNoticeHead=(profileNoticeHead+1)%ARRAY_LEN(profileNotices);
		profileNoticeCount--;
		profileNoticeStart=now;
		elapsed=0;
		if (!profileNoticeCount) return;
	}
	notice=&profileNotices[profileNoticeHead];
	if (notice->type==PN_LEVEL) {
		label=CG_LocalizedText("LEVEL UP");
		detail=va((char *)CG_LocalizedText("LEVEL %d"),notice->value);
	} else if (notice->type==PN_MEDAL) {
		static const char *modes[]={"TOURNAMENT","BATTLE ROYALE","TOURNAMENT OF POWER"};
		label=CG_LocalizedText("MEDAL EARNED");
		detail=CG_LocalizedText(modes[notice->value-AP_TOURNAMENT]);
	} else {
		label=CG_LocalizedText("ACHIEVEMENT UNLOCKED");
		detail=CG_LocalizedText(profileTitles[notice->value]);
	}
	CG_DrawPic(qfalse,x,y,158,33,trap_R_RegisterShaderNoMip("interface/ascendant/server-flow-v2/panel.png"));
	drawText(x+9,y+6,7,140,0,label,cyan);
	drawText(x+9,y+17,9,140,0,detail,ink);
	CG_FillRect(x+9,y+30,140*(1-elapsed/3200.0f),.8f,cyan);
}

static void CG_ProfileReward(void) {
    char value[192];
    const char *field;
    int mode,won,i,title,pointsBefore,avatar,banner,frame,before[AP_PROGRESS_COUNT+1],progress[AP_PROGRESS_COUNT+1]={0};
    if (!cgs.localServer || cg.demoPlayback || (trap_Argc()!=3 && trap_Argc()!=4)) return;
    mode=atoi(CG_Argv(1));
    won=atoi(CG_Argv(2));
    if (mode<0 || mode>=AP_MODE_COUNT || (won!=0 && won!=1)) return;
    trap_Cvar_VariableStringBuffer(AP_PROGRESS,value,sizeof(value));
    field=value;
    for (i=0;i<AP_PROGRESS_COUNT;i++) {
        progress[i]=(int)Com_Clamp(0,i?AP_MAX_COUNT:AP_MAX_XP,atoi(field));
        while (*field && *field!=' ') field++;
        if (*field) field++;
    }
    trap_Cvar_VariableStringBuffer(AP_SECRET,value,sizeof(value));
    progress[AP_PROGRESS_COUNT]=atoi(value)==1;
    memcpy(before,progress,sizeof(before));
    pointsBefore=AP_RewardPoints(progress);
    CG_CenterPrint(va((char *)CG_LocalizedText(won
        ? (mode==AP_MATCH?"+%d XP | Match won":"+%d XP | Victory medal earned")
        : "+%d XP | Match complete"),100+won*150),SCREEN_HEIGHT*0.36f,BIGCHAR_WIDTH);
    progress[0]=(int)Com_Clamp(0,AP_MAX_XP,progress[0]+100+won*150);
    if (progress[1+mode]<AP_MAX_COUNT) progress[1+mode]++;
    if (won && progress[5+mode]<AP_MAX_COUNT) progress[5+mode]++;
    if (won && mode==AP_MATCH && trap_Argc()==4 && !strcmp(CG_Argv(3),"1") && progress[AP_CLEAN_WINS]<AP_MAX_COUNT)
        progress[AP_CLEAN_WINS]++;
    if (progress[0]/AP_XP_PER_LEVEL>before[0]/AP_XP_PER_LEVEL)
        CG_AddProfileNotice(PN_LEVEL,1+progress[0]/AP_XP_PER_LEVEL);
    for (i=1;i<=AP_MAX_TITLE;i++)
        if (!AP_HasTitle(i,before) && AP_HasTitle(i,progress))
            CG_AddProfileNotice(PN_ACHIEVEMENT,i);
    if (won && mode!=AP_MATCH) CG_AddProfileNotice(PN_MEDAL,mode);
    if (AP_RewardPoints(progress)>pointsBefore)
        CG_Printf((char *)CG_LocalizedText("Achievements: +%d reward points\n"),AP_RewardPoints(progress)-pointsBefore);
    trap_Cvar_Set(AP_PROGRESS,va("%d %d %d %d %d %d %d %d %d %d",
        progress[0],progress[1],progress[2],progress[3],progress[4],
        progress[5],progress[6],progress[7],progress[8],progress[AP_CLEAN_WINS]));
    trap_Cvar_VariableStringBuffer(AP_FLAG,value,sizeof(value));
    i=(int)Com_Clamp(0,AP_MAX_COUNTRY,atoi(value));
    trap_Cvar_VariableStringBuffer(AP_TITLE,value,sizeof(value));
    title=(int)Com_Clamp(0,AP_MAX_TITLE,atoi(value));
    if (!AP_HasTitle(title,progress)) title=0;
    trap_Cvar_VariableStringBuffer(AP_AVATAR,value,sizeof(value));
    avatar=atoi(value)>0?atoi(value):0;
    trap_Cvar_VariableStringBuffer(AP_BACKGROUND,value,sizeof(value));
    banner=AP_StyleSelection(0,atoi(value),progress);
    trap_Cvar_VariableStringBuffer(AP_FRAME,value,sizeof(value));
    frame=AP_StyleSelection(1,atoi(value),progress);
    trap_Cvar_Set(AP_PUBLIC,va("%d %d %d %d %d %d %d %d %d %d %d %d",i,
        1+progress[0]/AP_XP_PER_LEVEL,title,
        progress[6],progress[7],progress[8],avatar,AP_RewardPoints(progress),banner,frame,AP_GoalProgress(4,progress),AP_GoalProgress(7,progress)));
}





