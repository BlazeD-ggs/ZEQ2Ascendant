#include "../../Shared/asc_profile.h"
#include "../../Shared/asc_profile_goals.h"
#include "../../Shared/asc_profile_rank.h"
#include "../../Shared/asc_clan_tag.h"

#define PROFILE_VISIBLE_REWARDS 5

enum { PROFILE_OVERVIEW, PROFILE_REWARDS, PROFILE_STATS, PROFILE_PLAYERS, PROFILE_FLAGS, PROFILE_AVATARS, PROFILE_STYLES };
enum { PF_EDIT=10, PF_COUNTRY, PF_AVATAR, PF_CHARACTER, PF_PREVIOUS, PF_NEXT, PF_BACK, PF_AVPREV, PF_AVNEXT, PF_RPREV, PF_RNEXT, PF_FPREV, PF_FNEXT, PF_STYLES, PF_STYLE_BG, PF_STYLE_FRAME, PF_SEARCH, PF_SPREV, PF_SNEXT, PF_CLAN, PF_FILTER=40, PF_REWARD=50, PF_FLAG=120, PF_ICON=150, PF_STYLE=180 };
static struct {
	menuframework_s menu;
	menuaction_s tabs[4], actions[8], cards[6], filters[3], back;
	int page, player, filter, returnPage, avatarPage, flagPage, rewardOffset, rewardCount, styleKind, stylePage, countryCount, countryLanguage;
	qboolean inMatch, editing, fromChat, fromScore, searching;

	char editName[32], editClan[ASC_CLAN_MAX+3], countryQuery[40];
	int countries[AP_MAX_COUNTRY+1];
	

} profile;

void UI_ProfileDisplayName(char *out,int size){
 char name[ASC_DISPLAY_NAME_SIZE],clan[64];
 trap_Cvar_VariableStringBuffer("name",name,sizeof(name));
 trap_Cvar_VariableStringBuffer(ASC_CLAN_KEY,clan,sizeof(clan));
 Asc_FormatClanName(name,clan,out,size);
}

static void Profile_SaveClan(void){
 char tag[ASC_CLAN_MAX+1];
 Asc_CleanClanTag(profile.editClan,tag);
 trap_Cvar_Set(ASC_CLAN_KEY,tag);
}

#include "ui_profile_countries.inc"
#define PROFILE_MAX_COUNTRY (ARRAY_LEN(profileCountries)-1)

static int Profile_CountryLanguage(void) {
	char language[8];
	trap_Cvar_VariableStringBuffer("cl_gameLanguage",language,sizeof(language));
	return !Q_stricmp(language,"es")?2:!Q_stricmp(language,"pt")?3:1;
}

static void Profile_DrawFlag(int country,float x,float y,float scale) {
	qhandle_t image;
	float w,h;
	if (!country) return;
	image=trap_R_RegisterShaderNoMip(va("interface/ascendant/profile-flags/%s.png",profileCountries[country][0]));
	h=16*scale;
	w=h*profileCountryAspect[country]*uis.scaleY/uis.scaleX;
	if (w>24*scale) {
		h*=24*scale/w;
		w=24*scale;
	}
	if (image) UI_DrawHandlePic(x+(24*scale-w)*.5f,y+(16*scale-h)*.5f,w,h,image);
}

#include "../../Shared/asc_profile_titles.h"
static const char *profileModes[]={"ARENA","TOURNAMENT","BATTLE ROYALE","TOURNAMENT OF POWER"};

static int Profile_Cvar(const char *name, int max) {
	return (int)Com_Clamp(0,max,trap_Cvar_VariableValue(name));
}

static void Profile_ReadProgress(int *values) {
	char buffer[160];
	const char *cursor;
	int i;
	trap_Cvar_VariableStringBuffer(AP_PROGRESS,buffer,sizeof(buffer));
	cursor=buffer;
	for (i=0;i<AP_PROGRESS_COUNT;i++) {
		values[i]=(int)Com_Clamp(0,i?AP_MAX_COUNT:AP_MAX_XP,atoi(cursor));
		while (*cursor && *cursor!=' ') cursor++;
		if (*cursor) cursor++;
	}
	values[AP_PROGRESS_COUNT]=trap_Cvar_VariableValue(AP_SECRET)==1;
}

static qboolean avatarCatalogReady;
static int Profile_StoredAvatar(void);
static void Profile_LoadAvatarCatalog(void);
void UI_ProfileInit(void) {
	int values[AP_PROGRESS_COUNT+1], title;
	if (!avatarCatalogReady) Profile_LoadAvatarCatalog();
	trap_Cvar_Register(NULL,AP_SECRET,"0",CVAR_ARCHIVE);
	trap_Cvar_Register(NULL,AP_PROGRESS,"0 0 0 0 0 0 0 0 0",CVAR_ARCHIVE);
	trap_Cvar_Register(NULL,AP_AVATAR,"0",CVAR_ARCHIVE);
	trap_Cvar_Register(NULL,AP_FLAG,"0",CVAR_ARCHIVE);
	trap_Cvar_Register(NULL,AP_TITLE,"0",CVAR_ARCHIVE);
	trap_Cvar_Register(NULL,AP_BACKGROUND,"0",CVAR_ARCHIVE);
	trap_Cvar_Register(NULL,AP_FRAME,"0",CVAR_ARCHIVE);
	trap_Cvar_Register(NULL,AP_PUBLIC,"",CVAR_USERINFO);
	Profile_ReadProgress(values);
	title=Profile_Cvar(AP_TITLE,AP_MAX_TITLE);
	if (!AP_HasTitle(title,values)) title=0;
	trap_Cvar_Set(AP_PUBLIC,va("%d %d %d %d %d %d %d %d %d %d %d %d",Profile_Cvar(AP_FLAG,PROFILE_MAX_COUNTRY),
		1+values[0]/AP_XP_PER_LEVEL,title,values[6],values[7],values[8],Profile_StoredAvatar(),AP_RewardPoints(values),
		AP_StyleSelection(0,Profile_Cvar(AP_BACKGROUND,AP_STYLE_COUNT-1),values),
		AP_StyleSelection(1,Profile_Cvar(AP_FRAME,AP_STYLE_COUNT-1),values),AP_GoalProgress(4,values),AP_GoalProgress(7,values)));
}

static qboolean Profile_PlayerInfo(int index,char *info) {
	return trap_GetConfigString(CS_PLAYERS+index,info,MAX_INFO_STRING) &&
		*Info_ValueForKey(info,"n");
}

static void Profile_SelectPlayer(int step) {
	int i;
	char info[MAX_INFO_STRING];
	for (i=0;i<MAX_CLIENTS;i++) {
		profile.player=(profile.player+step+MAX_CLIENTS)%MAX_CLIENTS;
		if (Profile_PlayerInfo(profile.player,info)) return;
	}
	profile.player=-1;
}


static const char *avatarNames[]={"STAR","FIGHTER","WORLD","SQUAD"};
/* Published avatar IDs are stable. Append future portraits to the end. */
static const char *avatarPortraits[]={ "a17","android18","babyvegeta","bardock","Beerus","BlackGoku","BrolyNormal2","Coola","CoolerDBZ","CoolerFinalForm","dbkrillin","frieza","FutureGohan","futureTrunks","GinyuGoku","gogeta","GogetaSSJ4","gohanbojack","gohanBroly","gohansan","gohanTeen(CellGames)","goku","GokuArmorS","gokuGT","gokukaio","gokukaio10","gokuSSJ4","gokusuper","gokusuperz","goten","gotenks","janemba","KidBuu","kidGohan","KingPiccolo","kiwi","krillinSaiyan","kvegeta","majinboogohan","MajinVegeta","nappa","PerfectCell","piccolo","piccoloTurban","pikkon","raditz","Reecome","SuperAndroide13","superbuu","tarble","TeenGohan","tien","tora","trunksCell","trunksCellFuture","trunksCellGames","TrunksKid","turles","vegetaBuu","vegetaCell","vegetaGT","vegetaNamek","vegetaSaiyan","VegetaSSJ3","vegetaSuper","vegetto","videl","Yamcha" };
static const char *avatarIcons[]={"star","swords","globe","users"};
static const char *rewardIcons[]={"star","swords","users","check","refresh","star","swords","star","star","star","swords","users","refresh","star","check","swords","star","star","star","star","swords","users","check","swords","check","swords","star","swords","star","check","star","users","star","users","refresh","swords","refresh","swords","lock","refresh","star","star","star"};
static const char *rewardGoals[]={"Win 5 tournaments","Win a Battle Royale","Win a Tournament of Power","Complete a match","Complete 10 matches","Complete 50 matches","Win 10 matches","Earn 2,500 XP","Earn 10,000 XP","Win 10 tournaments","Win 5 Battle Royales","Win 5 Power Tournaments","Complete 25 matches","Complete 100 matches","Win 25 matches","Win 50 matches","Earn 25,000 XP","Earn 50,000 XP","Win a tournament","Win 25 tournaments","Win 10 Battle Royales","Win 10 Power Tournaments","Win an arena match","Win 25 arena matches","Complete 5 matches","Win 5 matches","Win 3 Battle Royales","Win 3 tournaments","Win 15 Battle Royales","Win an arena match without damage","Earn 9,000 XP","Earn 15,000 XP","Win 7 tournaments","Win 3 Power Tournaments","Complete 75 matches","Win 15 matches","Earn 35,000 XP","Win 50 arena matches","Secret achievement","Complete 150 matches","Win 20 Battle Royales","Win 20 Power Tournaments","Secret achievement"};
static const char *filterNames[]={"ALL","UNLOCKED REWARDS","LOCKED REWARDS"};
static vec4_t profileDark={.015f,.04f,.075f,.49f};
static vec4_t profileMuted={.55f,.70f,.82f,1};

#define PROFILE_CATALOG_MAX 512
#define PROFILE_AVATARS_PER_PAGE 6
static struct {
	char models[PROFILE_CATALOG_MAX][MAX_QPATH];
	int keys[PROFILE_CATALOG_MAX], count;
} avatarCatalog;

static int Profile_PortraitKey(const char *model) {
	unsigned int hash=5381;
	while (*model) {
		int c=(unsigned char)*model++;
		if (c>='A' && c<='Z') c+='a'-'A';
		hash=hash*33+c;
	}
	return 1000+(hash&0x3fffffff);
}

static void Profile_PortraitPath(const char *model,char *path,int size) {
	char source[128];
	Com_sprintf(source,sizeof(source),"players/%s/icon_default",model);
	UI_PortraitPreviewPath(source,path,size);
	if (trap_FS_FOpenFile(path,NULL,FS_READ)>0) return;
	Com_sprintf(path,size,"%s.png",source);
	if (trap_FS_FOpenFile(path,NULL,FS_READ)>0) return;
	Com_sprintf(path,size,"players/%s/tier1/icon.png",model);
}

static void Profile_LoadAvatarCatalog(void) {
	static char dirs[32768];
	char path[128],*entry;
	int i,count;
	avatarCatalogReady=qtrue;
	avatarCatalog.count=0;
	count=trap_FS_GetFileList("players","/",dirs,sizeof(dirs));
	for (i=0,entry=dirs;i<count && avatarCatalog.count<PROFILE_CATALOG_MAX;i++) {
		int len=strlen(entry),slot=avatarCatalog.count;
		if (len>1 && entry[len-1]=='/') entry[len-1]=0;
		if (*entry!='.' && *entry && strlen(entry)<MAX_QPATH) {
			Profile_PortraitPath(entry,path,sizeof(path));
			if (trap_FS_FOpenFile(path,NULL,FS_READ)>0) {
				Q_strncpyz(avatarCatalog.models[slot],entry,MAX_QPATH);
				avatarCatalog.keys[slot]=Profile_PortraitKey(entry);
				avatarCatalog.count++;
			}
		}
		entry+=len+1;
	}
}

static int Profile_AvatarPages(void) {
	return (AP_EMBLEM_COUNT+avatarCatalog.count+PROFILE_AVATARS_PER_PAGE-1)/PROFILE_AVATARS_PER_PAGE;
}

static int Profile_AvatarAt(int index) {
	return index<AP_EMBLEM_COUNT?index:avatarCatalog.keys[index-AP_EMBLEM_COUNT];
}

static int Profile_StoredAvatar(void) {
	char value[32];
	trap_Cvar_VariableStringBuffer(AP_AVATAR,value,sizeof(value));
	return atoi(value);
}

static void Profile_Avatar(float x,float y,float w,float h,int avatar) {
	float size=h*.62f;
	float iconWidth=size*uis.scaleY/uis.scaleX;
	if (avatar<0) avatar=0;
	if (avatar>=AP_EMBLEM_COUNT) {
		char path[128];
		qhandle_t portrait=0;
		const char *model=NULL;
		int i;
		if (avatar<AP_AVATAR_COUNT) model=avatarPortraits[avatar-AP_EMBLEM_COUNT];
		else {
			for (i=0;i<avatarCatalog.count;i++)
				if (avatarCatalog.keys[i]==avatar) { model=avatarCatalog.models[i]; break; }
		}
		if (model) {
			Profile_PortraitPath(model,path,sizeof(path));
			if (trap_FS_FOpenFile(path,NULL,FS_READ)>0) portrait=trap_R_RegisterShaderNoMip(path);
		}
		if (portrait) {
			float side=Com_Clamp(0,w,h*uis.scaleY/uis.scaleX);
			SF_Panel(x,y,w,h,qfalse);
			UI_DrawHandlePic(x+(w-side)*.5f,y+2,side,h-4,portrait);
			return;
		}
		avatar=0;
	}
	if (iconWidth>w*.72f) {
		iconWidth=w*.72f;
		size=iconWidth*uis.scaleX/uis.scaleY;
	}
	SF_Panel(x,y,w,h,avatar==0);
	SF_Icon(x+(w-iconWidth)*.5f,y+(h-size)*.5f,size,avatarIcons[avatar],avatar==0?mrGold:mrCyan);
}

#define PROFILE_SCALE .80f
#define PROFILE_INSET_X (320.0f*(1.0f-PROFILE_SCALE))
#define PROFILE_INSET_Y (240.0f*(1.0f-PROFILE_SCALE))

static void Profile_Panel(float x,float y,float w,float h,qboolean selected) {
	SF_Panel(PROFILE_INSET_X+x*PROFILE_SCALE,PROFILE_INSET_Y+y*PROFILE_SCALE,w*PROFILE_SCALE,h*PROFILE_SCALE,selected);
}

static void Profile_Art(float x,float y,float w,float h,const char *name,const float *color) {
	SF_Art(PROFILE_INSET_X+x*PROFILE_SCALE,PROFILE_INSET_Y+y*PROFILE_SCALE,w*PROFILE_SCALE,h*PROFILE_SCALE,name,color);
}

static void Profile_Text(float x,float y,float w,const char *text,float size,float *color) {
	SF_Text(PROFILE_INSET_X+x*PROFILE_SCALE,PROFILE_INSET_Y+y*PROFILE_SCALE,w*PROFILE_SCALE,text,size*PROFILE_SCALE,color);
}

static void Profile_Icon(float x,float y,float size,const char *name,float *color) {
	SF_Icon(PROFILE_INSET_X+x*PROFILE_SCALE,PROFILE_INSET_Y+y*PROFILE_SCALE,size*PROFILE_SCALE,name,color);
}

static void Profile_Rect(float x,float y,float w,float h,const float *color) {
	UI_FillRect(PROFILE_INSET_X+x*PROFILE_SCALE,PROFILE_INSET_Y+y*PROFILE_SCALE,w*PROFILE_SCALE,h*PROFILE_SCALE,color);
}

static void Profile_AvatarInPanel(float x,float y,float w,float h,int avatar) {
	Profile_Avatar(PROFILE_INSET_X+x*PROFILE_SCALE,PROFILE_INSET_Y+y*PROFILE_SCALE,w*PROFILE_SCALE,h*PROFILE_SCALE,avatar);
}

/* Hit boxes use menu coordinates. Owner draws compose in the panel's layout coordinates. */
static void Profile_ItemBounds(const menucommon_s *item,float *x,float *y,float *w,float *h) {
	*x=(item->left-PROFILE_INSET_X)/PROFILE_SCALE;
	*y=(item->top-PROFILE_INSET_Y)/PROFILE_SCALE;
	*w=(item->right-item->left)/PROFILE_SCALE;
	*h=(item->bottom-item->top)/PROFILE_SCALE;
}

static void Profile_Centered(float x,float y,float w,const char *text,float size,float *color) {
	float measured=SF_TextWidth(text,size*PROFILE_SCALE)/PROFILE_SCALE;
	Profile_Text(x+(w-Com_Clamp(0,w,measured))*.5f,y,w,text,size,color);
}

static const char *profileStyleNames[2][AP_STYLE_COUNT];
static void Profile_Banner(float x,float y,float w,float h,int id);

static void Profile_Texture(float x,float y,float w,float h,const char *name,const float *tint) {
	qhandle_t shader=trap_R_RegisterShaderNoMip(va("interface/ascendant/profile-ranks/%s.png",name));
	if (!shader) return;
	trap_R_SetColor(tint);
	UI_DrawHandlePic(PROFILE_INSET_X+x*PROFILE_SCALE,PROFILE_INSET_Y+y*PROFILE_SCALE,w*PROFILE_SCALE,h*PROFILE_SCALE,shader);
	trap_R_SetColor(NULL);
}

static void Profile_Emblem(float x,float y,float w,float h,const char *name,const float *tint) {
	float width=h*uis.scaleY/uis.scaleX;
	Profile_Texture(x+(w-width)*.5f,y,width,h,name,tint);
}

static const char *Profile_RewardEmblem(int id) {
	static const char *art[]={"ki","arena","arena","arena","arena","arena","trophy","last","power","arena","arena","power","ki"};
	if (id>AP_MAX_TITLE) return "banner";
	return art[AP_Goals[id].stat];
}

static void Profile_RewardDraw(void *ptr) {
	menucommon_s *item=ptr;
	int values[AP_PROGRESS_COUNT+1], id=item->id-PF_REWARD;
	float x,y,w,h;
	int banner=id>AP_MAX_TITLE?id-AP_MAX_TITLE:0;
	int goalId=banner?AP_StyleGoals[0][banner]:id;
	int goal=AP_Goals[goalId].goal, progress;
	qboolean unlocked, equipped, focused;
	char count[32];
	static const vec4_t lockedArt={.62f,.76f,.91f,.82f};
	static const vec4_t bannerShade={.015f,.04f,.09f,.47f};
	static const vec4_t progressTrack={.06f,.21f,.31f,1};
	Profile_ItemBounds(item,&x,&y,&w,&h);
	Profile_ReadProgress(values);
	progress=AP_GoalProgress(goalId,values);
	unlocked=progress>=goal;
	equipped=unlocked && (banner?Profile_Cvar(AP_BACKGROUND,AP_STYLE_COUNT-1)==banner:Profile_Cvar(AP_TITLE,AP_MAX_TITLE)==id);
	focused=item->parent->cursor==item->menuPosition;
	Profile_Texture(x,y,w,h,equipped?"reward-gold":focused?"reward-focus":unlocked?"reward-blue":"reward-locked",NULL);
	if (banner) {
		Profile_Banner(x+5,y+6,w-10,66,banner);
		Profile_Rect(x+5,y+6,w-10,66,bannerShade);
	}
	Profile_Emblem(x,y+6,w,66,Profile_RewardEmblem(id),unlocked?NULL:lockedArt);
	if (!unlocked) Profile_Icon(x+w-15,y+7,10,"lock",profileMuted);
	Profile_Centered(x+5,y+77,w-10,UI_SettingsText(item->name),.31f,mrInk);
	if (equipped) Q_strncpyz(count,UI_SettingsText("EQUIPPED"),sizeof(count));
	else if (!banner && unlocked && id<=3) Com_sprintf(count,sizeof(count),"x%d",progress);
	else if (unlocked) Q_strncpyz(count,UI_SettingsText("UNLOCKED"),sizeof(count));
	else Com_sprintf(count,sizeof(count),"%d / %d",progress,goal);
	if (unlocked) {
		Profile_Texture(x+9,y+96,w-18,16,equipped?"tab-gold":"tab-blue",NULL);
		Profile_Centered(x+11,y+99,w-22,count,.25f,equipped?mrGold:mrCyan);
	} else {
		Profile_Rect(x+8,y+101,w-48,5,progressTrack);
		Profile_Rect(x+8,y+101,(w-48)*progress/goal,5,mrCyan);
		Profile_Centered(x+w-40,y+98,35,count,.23f,mrInk);
	}
	Profile_Centered(x+5,y+118,w-10,UI_SettingsText(goalId?rewardGoals[goalId-1]:"STARTER BANNER"),.25f,mrInk);
	Profile_Centered(x+5,y+133,w-10,banner?UI_SettingsText("BANNER"):va((char *)UI_SettingsText("%d reward points"),AP_Goals[id].points),.21f,banner?mrCyan:profileMuted);
}

static void Profile_ChoiceDraw(void *ptr) {
	menucommon_s *item=ptr;
	float x,y,w,h;
	qboolean flag=profile.page==PROFILE_FLAGS;
	int id=item->id-(flag?PF_FLAG:PF_ICON);
	int selected=flag?Profile_Cvar(AP_FLAG,PROFILE_MAX_COUNTRY):Profile_StoredAvatar();
	Profile_ItemBounds(item,&x,&y,&w,&h);
	if (flag) id=profile.countries[profile.flagPage*6+id];
	if (!flag) {
		if (selected>=AP_EMBLEM_COUNT && selected<AP_AVATAR_COUNT)
			selected=Profile_PortraitKey(avatarPortraits[selected-AP_EMBLEM_COUNT]);
		id=Profile_AvatarAt(profile.avatarPage*PROFILE_AVATARS_PER_PAGE+id);
	}
	Profile_Panel(x,y,w,h,id==selected || item->parent->cursor==item->menuPosition);
	if (flag) {
		Profile_DrawFlag(id,PROFILE_INSET_X+(x+w/2-23)*PROFILE_SCALE,PROFILE_INSET_Y+(y+10)*PROFILE_SCALE,1.9f*PROFILE_SCALE);
	} else {
		Profile_AvatarInPanel(x+w/2-24,y+8,48,42,id);
	}
	Profile_Centered(x+6,y+54,w-12,UI_SettingsText(item->name),.35f,mrInk);
}

static const char *profileStyleNames[2][AP_STYLE_COUNT]={
	{"Original","Desert","Namek","Cell Arena","Frozen Wasteland","World Tournament","West City","Kami Lookout","Planet Vegeta","King Kai World","Tournament Ruins","Kame House","Namek at Dusk","Last Stand","Island City","Raditz Landing","Power Arena","Afterlife Stadium"},
	{"Original","Cyan","Ember","Amethyst","Champion Gold","Jade","Silver","Rose","Solar","Royal Blue","Platinum","Scouter Green","Capsule Blue","Ghost White","Saiyan Aura","Crimson","Divine Violet","Senzu Green"}
};
static const char *profileStyleCvars[]={AP_BACKGROUND,AP_FRAME};
static const char *profileBackgrounds[]={
	NULL,"interface/mapthumbs/desert.png","interface/mapthumbs/daggernamek.png",
	"interface/mapthumbs/cellarena.png","interface/mapthumbs/frostwasteland.png",
	"interface/mapthumbs/worldtournament.png","interface/mapthumbs/westcity.png",
	"interface/mapthumbs/kami.png","interface/mapthumbs/planet_vegeta.png",
	"interface/mapthumbs/northkingkai.png","interface/mapthumbs/tournamentofpowerruins.png",
	"interface/mapthumbs/kamehb1.png","interface/mapthumbs/namek.png","interface/mapthumbs/laststand.png",
	"interface/mapthumbs/islandcity.png","interface/mapthumbs/raditzlanding.png",
	"interface/mapthumbs/tournamentofpower.png","interface/mapthumbs/other_world_sta.png"
};
static vec4_t profileFrameColors[AP_STYLE_COUNT]={
	{0,0,0,0},{.07f,.85f,1,1},{1,.34f,.23f,1},{.73f,.41f,1,1},{1,.74f,.27f,1},
	{.14f,.92f,.60f,1},{.72f,.84f,.92f,1},{1,.44f,.73f,1},
	{1,.62f,.16f,1},{.25f,.40f,1,1},{.83f,.92f,1,1},
	{.34f,.98f,.36f,1},{.16f,.65f,.95f,1},{.98f,.98f,.98f,1},
	{1,.86f,.40f,1},{.88f,.13f,.29f,1},{.68f,.33f,.95f,1},{.35f,.84f,.25f,1}
};
static vec4_t profileBannerShade={.015f,.045f,.085f,.76f};

static void Profile_DrawBanner(float x,float y,float w,float h,int id) {
	qhandle_t texture=trap_R_RegisterShaderNoMip(profileBackgrounds[id]);
	float ratio=(w*uis.scaleX)/(h*uis.scaleY);
	float u=.5f*Com_Clamp(0,1,ratio/(16.0f/9.0f));
	float v=.5f*Com_Clamp(0,1,(16.0f/9.0f)/ratio);
	if (!texture) return;
	trap_R_SetColor(NULL);
	UI_AdjustFrom640(&x,&y,&w,&h);
	trap_R_DrawStretchPic(x,y,w,h,
		.5f-u,.5f-v,.5f+u,.5f+v,texture);
}

static void Profile_Banner(float x,float y,float w,float h,int id) {
	Profile_DrawBanner(PROFILE_INSET_X+x*PROFILE_SCALE,PROFILE_INSET_Y+y*PROFILE_SCALE,
		w*PROFILE_SCALE,h*PROFILE_SCALE,id);
}

static void Profile_Frame(float x,float y,float w,float h,int id) {
	float *color=profileFrameColors[id];
	Profile_Rect(x,y,w,2,color);
	Profile_Rect(x,y+h-2,w,2,color);
	Profile_Rect(x,y,2,h,color);
	Profile_Rect(x+w-2,y,2,h,color);
}

static void Profile_StyleDraw(void *ptr) {
	menucommon_s *item=ptr;
	int id=item->id-PF_STYLE,kind=profile.styleKind,values[AP_PROGRESS_COUNT+1],goal=AP_StyleGoals[kind][id];
	float x,y,w,h;
	qboolean unlocked,equipped;
	Profile_ReadProgress(values);
	Profile_ItemBounds(item,&x,&y,&w,&h);
	unlocked=AP_HasTitle(goal,values);
	equipped=id==AP_StyleSelection(kind,Profile_Cvar(profileStyleCvars[kind],AP_STYLE_COUNT-1),values);
	Profile_Panel(x,y,w,h,equipped || item->parent->cursor==item->menuPosition);
	if (id && kind==0) Profile_Banner(x+5,y+4,w-10,30,id);
	if (id && kind==1) Profile_Frame(x+23,y+7,w-46,25,id);
	if (!id) Profile_Icon(x+w*.5f-9,y+8,18,"star",mrCyan);
	if (!unlocked) Profile_Icon(x+w-24,y+8,15,"lock",mrGold);
	Profile_Centered(x+5,y+37,w-10,UI_SettingsText(profileStyleNames[kind][id]),.34f,mrInk);
	Profile_Centered(x+5,y+54,w-10,UI_SettingsText(equipped?"EQUIPPED":unlocked?"UNLOCKED":profileTitles[goal]),.26f,unlocked?mrCyan:mrGold);
}

static vec4_t profileRankColor[AP_RANK_FAMILIES]={
	{1,.70f,.48f,1},{.81f,.91f,1,1},{1,.79f,.30f,1},{.68f,1,.90f,1},{.52f,.88f,1,1}
};

static const char *Profile_RankName(int rank) {
	static const char *families[AP_RANK_FAMILIES]={"Bronze","Silver","Gold","Platinum","Diamond"};
	static const char *divisions[AP_RANK_DIVISIONS]={"I","II","III","IV"};
	return va("%s %s",UI_SettingsText(families[rank/AP_RANK_DIVISIONS]),divisions[rank%AP_RANK_DIVISIONS]);
}

static void Profile_Header(qhandle_t background,const char *name,int country,int title,int level,int xp,int avatar,const char *botModel,int banner,int frame) {
	int rank=AP_RankForLevel(level);
	qboolean overview=profile.page==PROFILE_OVERVIEW;
	if (!profile.inMatch) {
		UI_DrawBackdrop(background);
		MainMenu_DrawLogo();
	}
	UI_FillRect(0,0,640,480,profileDark);
	UI_BeginPanelEntrance();
	Profile_Texture(13,10,614,overview?368:451,"shell",NULL);
	Profile_Text(32,19,300,UI_SettingsText("PLAYER PROFILE"),.43f,mrInk);
	Profile_Rect(32,39,568,.65f,mrCyan);
	Profile_Texture(24,45,592,144,"header",NULL);
	if (banner) {
		Profile_Banner(27,48,586,138,banner);
		Profile_Rect(27,48,586,138,profileBannerShade);
	}
	if (botModel) {
		char path[128];
		qhandle_t portrait;
		Profile_PortraitPath(botModel,path,sizeof(path));
		portrait=trap_FS_FOpenFile(path,NULL,FS_READ)>0?trap_R_RegisterShaderNoMip(path):0;
		if (portrait) {
			float w=121*uis.scaleY/uis.scaleX;
			Profile_Panel(33,52,160,129,qfalse);
			UI_DrawHandlePic(PROFILE_INSET_X+(113-w/2)*PROFILE_SCALE,
				PROFILE_INSET_Y+56*PROFILE_SCALE,w*PROFILE_SCALE,121*PROFILE_SCALE,portrait);
		} else Profile_AvatarInPanel(33,52,160,129,0);
	} else Profile_AvatarInPanel(32,48,166,138,avatar);
	if (frame) Profile_Frame(32,48,166,138,frame);
	Profile_Text(210,57,235,name,.60f,mrInk);
	Profile_DrawFlag(country,PROFILE_INSET_X+484*PROFILE_SCALE,PROFILE_INSET_Y+60*PROFILE_SCALE,PROFILE_SCALE);
	if (!botModel && title)
		Profile_Text(210,91,265,UI_SettingsText(profileTitles[title]),.32f,mrGold);
	if (botModel) {
		Profile_Text(204,128,255,UI_SettingsText("AI FIGHTER"),.41f,mrCyan);
		return;
	}
	Profile_Text(204,123,77,va((char *)UI_SettingsText("LEVEL %d"),level),.37f,mrCyan);
	if (xp>=0) {
		int inLevel=xp%AP_XP_PER_LEVEL;
		Profile_Rect(278,127,102,7,profileDark);
		Profile_Rect(278,127,102.0f*inLevel/AP_XP_PER_LEVEL,7,mrCyan);
		Profile_Text(386,124,84,va("%d / %d XP",inLevel,AP_XP_PER_LEVEL),.26f,mrInk);
	}
	Profile_Rect(206,142,262,.5f,profileMuted);
	Profile_Emblem(205,145,42,39,va("rank-%d",rank),NULL);
	Profile_Text(252,150,210,Profile_RankName(rank),.38f,profileRankColor[rank/AP_RANK_DIVISIONS]);
	Profile_Text(252,169,210,UI_SettingsText("PROGRESSION RANK"),.23f,profileMuted);
}

static void Profile_PublicCard(const char *name,const int *summary,qboolean available,const char *botModel) {
	int rank=AP_RankForLevel(summary[1]);
	int i,avatar=summary[6],country=(int)Com_Clamp(0,PROFILE_MAX_COUNTRY,summary[0]);
	int title=(int)Com_Clamp(0,AP_MAX_TITLE,summary[2]);
	int banner=(int)Com_Clamp(0,AP_STYLE_COUNT-1,summary[8]);
	int frame=(int)Com_Clamp(0,AP_STYLE_COUNT-1,summary[9]);
	const char *stats[]={"PLAYED","WINS","WIN RATE"};
	SF_Panel(344,48,264,382,qfalse);
	SF_Text(362,60,231,UI_SettingsText("PUBLIC PROFILE"),.41f,mrInk);
	SF_Line(362,80,226);
	SF_Panel(352,87,247,126,qfalse);
	if (banner && !botModel) {
		Profile_DrawBanner(354,89,243,122,banner);
		UI_FillRect(354,89,243,122,profileBannerShade);
	}
	if (botModel) {
		char path[128];
		qhandle_t icon;
		Profile_PortraitPath(botModel,path,sizeof(path));
		icon=trap_FS_FOpenFile(path,NULL,FS_READ)>0?trap_R_RegisterShaderNoMip(path):0;
		if (icon) UI_DrawHandlePic(359,98,72,77,icon);
		else Profile_Avatar(359,98,72,77,0);
	} else Profile_Avatar(359,98,72,77,avatar);
	if (frame && !botModel) UI_DrawRect(359,98,72,77,profileFrameColors[frame]);
	SF_Text(439,101,125,name,.49f,mrInk);
	Profile_DrawFlag(country,572,101,.80f);
	if (botModel || !available) {
		SF_Text(439,134,150,UI_SettingsText(botModel?"AI FIGHTER":"PROFILE UNAVAILABLE"),.28f,mrCyan);
		if (botModel) SF_Text(362,234,225,UI_SettingsText("AI fighters do not earn player rewards."),.28f,profileMuted);
		return;
	}
	if (title) SF_Text(439,133,151,UI_SettingsText(profileTitles[title]),.30f,mrGold);
	SF_Text(439,161,145,va((char *)UI_SettingsText("LEVEL %d"),(int)Com_Clamp(1,1+AP_MAX_XP/AP_XP_PER_LEVEL,summary[1])),.36f,mrCyan);
	UI_DrawHandlePic(439,177,29*uis.scaleY/uis.scaleX,29,trap_R_RegisterShaderNoMip(va(AP_RANK_IMAGE,rank)));
	SF_Text(465,185,122,Profile_RankName(rank),.32f,profileRankColor[rank/AP_RANK_DIVISIONS]);
	SF_Panel(352,221,247,87,qfalse);
	SF_Text(362,229,225,UI_SettingsText("FEATURED MEDALS"),.35f,mrInk);
	for (i=0;i<3;i++) {
		int x=362+i*78;
		UI_DrawHandlePic(x+25-16*uis.scaleY/uis.scaleX,244,32*uis.scaleY/uis.scaleX,32,
			trap_R_RegisterShaderNoMip(va("interface/ascendant/profile-ranks/%s.png",Profile_RewardEmblem(i+1))));
		SF_Text(x,276,73,UI_SettingsText(profileModes[i+1]),.21f,mrCyan);
		SF_Text(x,290,73,va("x%d",(int)Com_Clamp(0,AP_MAX_COUNT,summary[i+3])),.26f,mrInk);
	}
	SF_Panel(352,315,247,76,qfalse);
	SF_Text(362,322,228,UI_SettingsText("STATISTICS"),.34f,mrInk);
	for (i=0;i<3;i++) {
		int x=362+i*78;
		int played=(int)Com_Clamp(0,AP_MAX_COUNT*4,summary[10]);
		int wins=(int)Com_Clamp(0,played,summary[11]);
		SF_Text(x,347,72,UI_SettingsText(stats[i]),.25f,mrCyan);
		SF_Text(x,365,72,!played?"--":i==2?va("%d%%",wins*100/played):va("%d",i==0?played:wins),.36f,mrInk);
	}
}

static void Profile_DrawSecretNotice(void);
static void Profile_Build(void);
static void Profile_Draw(void) {
	int values[AP_PROGRESS_COUNT+1],i,country,title,level,avatar,xp,banner,frame,summary[12]={0};
	char name[ASC_DISPLAY_NAME_SIZE], info[MAX_INFO_STRING],botModel[MAX_QPATH],*slash;
	qboolean public=profile.page==PROFILE_PLAYERS, available=qfalse,bot=qfalse;
	const char *field;
	if (profile.searching) {
		profile.searching=qfalse;
		profile.flagPage=0;
		Profile_Build();
	}
	if (profile.editing) {
		profile.editing=qfalse;
		Q_CleanStr(profile.editName);
		if (profile.editName[0]) trap_Cvar_Set("name",profile.editName);
	}
	Profile_ReadProgress(values);
	UI_ProfileDisplayName(name,sizeof(name));
	country=Profile_Cvar(AP_FLAG,PROFILE_MAX_COUNTRY);
	title=Profile_Cvar(AP_TITLE,AP_MAX_TITLE);
	if (!AP_HasTitle(title,values)) title=0;
	avatar=Profile_StoredAvatar();
	banner=AP_StyleSelection(0,Profile_Cvar(AP_BACKGROUND,AP_STYLE_COUNT-1),values);
	frame=AP_StyleSelection(1,Profile_Cvar(AP_FRAME,AP_STYLE_COUNT-1),values);
	xp=values[0];
	level=1+xp/AP_XP_PER_LEVEL;
	if (public) {
		name[0]=0;
		xp=-1;
		if (profile.player<0 || !Profile_PlayerInfo(profile.player,info)) {
			if (!profile.fromChat && !profile.fromScore) Profile_SelectPlayer(1);
		}
		if (profile.player>=0 && Profile_PlayerInfo(profile.player,info)) {
			Q_strncpyz(name,Info_ValueForKey(info,"n"),sizeof(name));
			bot=atoi(Info_ValueForKey(info,"bot"))!=0;
			if (bot) {
				Q_strncpyz(botModel,Info_ValueForKey(info,"model"),sizeof(botModel));
				slash=strchr(botModel,'/');
				if (slash) *slash=0;
			}
			field=Info_ValueForKey(info,"ap");
			available=*field!=0;
			for (i=0;i<12;i++) {
				summary[i]=atoi(field);
				while (*field && *field!=' ') field++;
				if (*field) field++;
			}
		}
		country=(int)Com_Clamp(0,PROFILE_MAX_COUNTRY,summary[0]);
		level=(int)Com_Clamp(1,1+AP_MAX_XP/AP_XP_PER_LEVEL,summary[1]);
		title=(int)Com_Clamp(0,AP_MAX_TITLE,summary[2]);
		avatar=summary[6]>=0?summary[6]:0;
		banner=bot?0:(int)Com_Clamp(0,AP_STYLE_COUNT-1,summary[8]);
		frame=bot?0:(int)Com_Clamp(0,AP_STYLE_COUNT-1,summary[9]);
	}
	if (public && (profile.fromChat || profile.fromScore)) {
		UI_FillRect(0,0,640,480,profileDark);
		Profile_PublicCard(name,summary,available,bot?botModel:NULL);
		Menu_Draw(&profile.menu);
		MR_Hints();
		return;
	}
	Profile_Header(UI_MenuBackdrop(),name,country,title,level,xp,avatar,bot?botModel:NULL,banner,frame);
	Profile_Texture(24,235,592,profile.page==PROFILE_OVERVIEW?127:189,"header",NULL);
	switch (profile.page) {
	case PROFILE_OVERVIEW:
		Profile_Text(38,251,440,UI_SettingsText("NATIONALITY"),.32f,mrCyan);
		Profile_Text(38,273,265,profileCountries[country][profile.countryLanguage],.50f,mrInk);
		Profile_Text(330,251,242,UI_SettingsText("REWARD POINTS"),.32f,mrCyan);
		Profile_Text(330,273,242,va("%d",AP_RewardPoints(values)),.50f,mrGold);
		for (i=0;i<3;i++) {
			int x=38+i*191;
			Profile_Panel(x,305,180,48,qfalse);
			Profile_Icon(x+8,316,20,rewardIcons[i],values[6+i]?mrGold:profileMuted);
			Profile_Text(x+39,313,132,UI_SettingsText(profileModes[i+1]),.27f,mrCyan);
			Profile_Text(x+39,329,130,va("x%d",values[6+i]),.33f,mrInk);
		}
		break;
	case PROFILE_REWARDS:
		Profile_Text(36,248,59,UI_SettingsText("SHOW"),.28f,mrCyan);
		if (!profile.rewardCount)
			Profile_Text(38,322,550,UI_SettingsText(profile.filter==1?"NO UNLOCKED REWARDS":"NO LOCKED REWARDS"),.38f,profileMuted);
		else Profile_Centered(251,435,138,va("%d-%d / %d",profile.rewardOffset+1,
			(int)Com_Clamp(0,profile.rewardCount,profile.rewardOffset+PROFILE_VISIBLE_REWARDS),profile.rewardCount),.28f,mrInk);
		break;
	case PROFILE_STATS:
		Profile_Text(38,251,245,UI_SettingsText("MODE"),.33f,mrCyan);
		Profile_Text(420,251,177,UI_SettingsText("PLAYED / WON"),.33f,mrCyan);
		for (i=0;i<AP_MODE_COUNT;i++) {
			Profile_Rect(38,273+i*31,560,.5f,profileMuted);
			Profile_Text(38,281+i*31,360,UI_SettingsText(profileModes[i]),.38f,mrInk);
			Profile_Text(420,281+i*31,177,va("%d / %d",values[1+i],values[5+i]),.38f,mrInk);
		}
		break;
	case PROFILE_PLAYERS:
		if (bot) {
			Profile_Text(38,258,560,UI_SettingsText("AI fighters do not earn player rewards."),.38f,mrInk);
		} else if (available) {
			Profile_Text(38,258,330,UI_SettingsText("Progress shared by this player"),.38f,mrInk);
			Profile_Text(406,258,170,va((char *)UI_SettingsText("%d reward points"),(int)Com_Clamp(0,AP_RewardPoints(NULL),summary[7])),.32f,mrGold);
			for (i=0;i<3;i++) {
				Profile_Text(38,306+29*i,300,UI_SettingsText(profileModes[i+1]),.36f,mrCyan);
				Profile_Text(406,306+29*i,170,va("x%d",(int)Com_Clamp(0,AP_MAX_COUNT,summary[3+i])),.39f,mrInk);
			}
		} else {
			Profile_Text(38,258,560,UI_SettingsText(name[0]?"PROFILE UNAVAILABLE":"NO PLAYERS AVAILABLE"),.38f,mrInk);
		}
		break;
	case PROFILE_STYLES:
		Profile_Text(38,252,226,UI_SettingsText("CUSTOMIZE PROFILE"),.34f,mrCyan);
		Profile_Text(438,431,82,va("%d / %d",profile.stylePage+1,(AP_STYLE_COUNT+5)/6),.33f,mrInk);
		break;
	case PROFILE_FLAGS:
	case PROFILE_AVATARS:
		if (profile.page==PROFILE_FLAGS) {
			Profile_Text(438,431,82,va("%d / %d",profile.countryCount?profile.flagPage+1:0,(profile.countryCount+5)/6),.33f,mrInk);
			if (!profile.countryCount) Profile_Text(38,308,500,UI_SettingsText("NO COUNTRIES FOUND"),.37f,mrInk);
		}
		if (profile.page==PROFILE_AVATARS)
			Profile_Text(280,247,78,va("%d / %d",profile.avatarPage+1,Profile_AvatarPages()),.31f,mrInk);
		Profile_Text(38,246,560,UI_SettingsText(profile.page==PROFILE_FLAGS?"CHOOSE FLAG":"CHOOSE AVATAR"),.37f,mrCyan);
		break;
	}
	Menu_Draw(&profile.menu);
	Profile_DrawSecretNotice();
	MR_Hints();
}
static void Profile_Build(void);
static void Profile_Close(void) {
	UI_PopMenu();
	if (profile.fromChat) trap_Key_SetCatcher(KEYCATCH_MESSAGE);
}

static void Profile_Event(void *item,int event) {
	int id=((menucommon_s *)item)->id;
	int cursor=((menucommon_s *)item)->menuPosition;
	int values[AP_PROGRESS_COUNT+1],title;
	if (event!=QM_ACTIVATED) return;
	if (id<=PROFILE_PLAYERS) {
		profile.page=id;
	} else if (id>=PF_STYLE) {
		int style=id-PF_STYLE;
		Profile_ReadProgress(values);
		if (!AP_HasTitle(AP_StyleGoals[profile.styleKind][style],values)) return;
		trap_Cvar_Set(profileStyleCvars[profile.styleKind],va("%d",style));
		UI_ProfileInit();
		return;
	} else if (id>=PF_ICON) {
		trap_Cvar_Set(AP_AVATAR,va("%d",Profile_AvatarAt(profile.avatarPage*PROFILE_AVATARS_PER_PAGE+id-PF_ICON)));
		UI_ProfileInit();
		profile.page=profile.returnPage;
	} else if (id>=PF_FLAG) {
		trap_Cvar_Set(AP_FLAG,va("%d",profile.countries[profile.flagPage*6+id-PF_FLAG]));
		UI_ProfileInit();
		profile.page=profile.returnPage;
	} else if (id>=PF_REWARD) {
		title=id-PF_REWARD;
		Profile_ReadProgress(values);
		if (title>AP_MAX_TITLE) {
			int banner=title-AP_MAX_TITLE;
			if (!AP_StyleSelection(0,banner,values)) return;
			trap_Cvar_Set(AP_BACKGROUND,va("%d",banner));
			UI_ProfileInit();
			return;
		}
		if (!AP_HasTitle(title,values)) return;
		trap_Cvar_Set(AP_TITLE,va("%d",Profile_Cvar(AP_TITLE,AP_MAX_TITLE)==title?0:title));
		UI_ProfileInit();
		return;
	} else if (id>=PF_FILTER) {
		profile.filter=id-PF_FILTER;
		profile.rewardOffset=0;
	} else switch(id) {
	case PF_STYLES:
		profile.returnPage=profile.page;
		profile.page=PROFILE_STYLES;
		break;
	case PF_STYLE_BG: case PF_STYLE_FRAME:
		profile.styleKind=id==PF_STYLE_FRAME;
		profile.stylePage=0;
		break;
	case PF_EDIT:
		trap_Cvar_VariableStringBuffer("name",profile.editName,sizeof(profile.editName));
		profile.editing=qtrue;
		MR_EditOpen(profile.editName,16,qfalse);
		return;
	case PF_CLAN:
		trap_Cvar_VariableStringBuffer(ASC_CLAN_KEY,profile.editClan,sizeof(profile.editClan));
		MR_EditOpenWithApply(profile.editClan,sizeof(profile.editClan),Profile_SaveClan);
		return;
	case PF_COUNTRY:
	case PF_AVATAR:
		profile.returnPage=profile.page;
		profile.page=id==PF_COUNTRY?PROFILE_FLAGS:PROFILE_AVATARS;
		if (id==PF_COUNTRY) {
			profile.countryQuery[0]=0;
			profile.flagPage=Profile_Cvar(AP_FLAG,PROFILE_MAX_COUNTRY)/6;
		}
		if (id==PF_AVATAR) {
			int selected=Profile_StoredAvatar(),index;
			if (selected>=AP_EMBLEM_COUNT && selected<AP_AVATAR_COUNT)
				selected=Profile_PortraitKey(avatarPortraits[selected-AP_EMBLEM_COUNT]);
			profile.avatarPage=0;
			for (index=0;index<avatarCatalog.count;index++)
				if (avatarCatalog.keys[index]==selected) {
					profile.avatarPage=(index+AP_EMBLEM_COUNT)/PROFILE_AVATARS_PER_PAGE;
					break;
				}
		}
		break;
	case PF_CHARACTER: UI_PlayerModelMenu(); return;
	case PF_RPREV: case PF_RNEXT:
		profile.rewardOffset+=id==PF_RNEXT?1:-1;
		break;
	case PF_SPREV: case PF_SNEXT:
		profile.stylePage=(profile.stylePage+(AP_STYLE_COUNT+5)/6+(id==PF_SNEXT?1:-1))%((AP_STYLE_COUNT+5)/6);
		break;
	case PF_SEARCH:
		profile.searching=qtrue;
		MR_EditOpen(profile.countryQuery,sizeof(profile.countryQuery),qfalse);
		return;
	case PF_FPREV: case PF_FNEXT:
		if (profile.countryCount>0) {
			int pages=(profile.countryCount+5)/6;
			profile.flagPage=(profile.flagPage+pages+(id==PF_FNEXT?1:-1))%pages;
		}
		break;
	case PF_AVPREV:
	case PF_AVNEXT:
		profile.avatarPage=(profile.avatarPage+Profile_AvatarPages()+(id==PF_AVNEXT?1:-1))%Profile_AvatarPages();
		break;
	case PF_PREVIOUS: Profile_SelectPlayer(-1); return;
	case PF_NEXT: Profile_SelectPlayer(1); return;
	case PF_BACK:
		if (profile.page<PROFILE_FLAGS) { Profile_Close(); return; }
		profile.page=profile.returnPage;
		break;

	}
	Profile_Build();
	if (id>=PF_FILTER && id<PF_REWARD) Menu_SetCursor(&profile.menu,cursor);
	if (((id==PF_RNEXT || id==PF_RPREV) && !(((menucommon_s *)item)->flags&QMF_GRAYED)) ||
		id==PF_FNEXT || id==PF_FPREV || id==PF_SNEXT || id==PF_SPREV)
		Menu_SetCursorToItem(&profile.menu,item);
}

static int profileSecretUntil, profileSecretMatch, profileSecretLastKey;

static qboolean Profile_SecretKey(int key) {
	static const char phrase[]="senzu bean";
	int ch=key&~K_CHAR_FLAG;
	if (!(key&K_CHAR_FLAG) || ch<32 || ch>126) return qfalse;
	if (trap_Cvar_VariableValue(AP_SECRET)) return qfalse;
	if (uis.realtime-profileSecretLastKey>2300) profileSecretMatch=0;
	profileSecretLastKey=uis.realtime;
	if ((ch|32)==phrase[profileSecretMatch]) profileSecretMatch++;
	else profileSecretMatch=(ch|32)==phrase[0];
	if (!phrase[profileSecretMatch]) {
		profileSecretMatch=0;
		trap_Cvar_Set(AP_SECRET,"1");
		UI_ProfileInit();
		profileSecretUntil=uis.realtime+4000;
	}
	return qtrue;
}

static void Profile_DrawSecretNotice(void) {
	if (profileSecretUntil<=uis.realtime) return;
	SF_Panel(18,45,162,35,qfalse);
	SF_Text(26,50,146,UI_SettingsText("SECRET TITLE UNLOCKED"),.27f,mrCyan);
	SF_Text(26,64,146,UI_SettingsText("Bean Emergency"),.32f,mrInk);
}

static void Profile_IdentityDraw(void *ptr) {
	menucommon_s *item=ptr;
	float x,y,w,h;
	qboolean focus=item->parent->cursor==item->menuPosition;
	Profile_ItemBounds(item,&x,&y,&w,&h);
	if (focus) {
		Profile_Rect(x+3,y+h-2,w-6,1,mrGold);
		Profile_Text(340,21,220,UI_SettingsText(item->name),.29f,mrCyan);
	}
	if (item->id==PF_CLAN) {
		char input[64],tag[ASC_CLAN_MAX+1];
		trap_Cvar_VariableStringBuffer(ASC_CLAN_KEY,input,sizeof(input));
		Asc_CleanClanTag(input,tag);
		Profile_Panel(x,y,w,h,focus);
		Profile_Text(x+8,y+4,w-16,UI_SettingsText("CLAN TAG"),.24f,mrCyan);
		Profile_Text(x+8,y+17,w-16,tag[0]?va("[%s]",tag):UI_SettingsText("ADD CLAN TAG"),.27f,mrInk);
	}
	else if (item->id==PF_BACK) Profile_Text(x+8,y+6,w-8,"X",.40f,mrCyan);
	else if (item->id==PF_AVATAR)
		Profile_Icon(178,156,16,"gear",focus?mrGold:mrCyan);
	else if (item->id==PF_COUNTRY)
		Profile_Icon(516,61,13,Profile_Cvar(AP_FLAG,PROFILE_MAX_COUNTRY)?"chevron":"globe",focus?mrGold:mrCyan);
	else if (item->id==PF_STYLES) {
		static const int knob[]={7,18,11};
		float left=x+10,top=y+9;
		float *ink=focus?mrGold:mrCyan;
		int row;
		for (row=0;row<3;row++) {
			Profile_Rect(left,top+row*7,26,1.2f,ink);
			Profile_Rect(left+knob[row],top+row*7-2,4,5.2f,ink);
		}
	}
	else Profile_Icon(x+w-18,y+5,13,"gear",focus?mrGold:mrCyan);
}

static void Profile_ButtonDraw(void *ptr) {
	menucommon_s *item=ptr;
	float x,y,w,h;
	qboolean focus=item->parent->cursor==item->menuPosition;
	qboolean category=item->id==PF_STYLE_BG || item->id==PF_STYLE_FRAME;
	qboolean active=item->id<=PROFILE_PLAYERS?item->id==profile.page:
		item->id>=PF_FILTER && item->id<PF_REWARD && item->id-PF_FILTER==profile.filter;
	const char *icon=NULL;
	if (category)
		active=item->id==PF_STYLE_BG+profile.styleKind;
	Profile_ItemBounds(item,&x,&y,&w,&h);
	if (item->id==PF_EDIT) icon="gear";
	else if (item->id==PF_COUNTRY) icon="globe";
	else if (item->id==PF_AVATAR) icon="star";
	if (category || item->id<=PROFILE_PLAYERS || icon || (item->id>=PF_FILTER && item->id<PF_REWARD))
		Profile_Texture(x,y,w,h,(category||item->id<=PROFILE_PLAYERS)&&active?"tab-gold":focus||active?"tab-focus":"tab-blue",NULL);
	else Profile_Art(x,y,w,h,focus?"card-selected":"input",NULL);
	if (icon) Profile_Icon(x+8,y+5,h-10,icon,mrCyan);
	Profile_Centered(x+(icon?29:6),y+(h-11)/2,w-(icon?35:12),UI_SettingsText(item->name),
		item->id<=PROFILE_PLAYERS?.43f:.32f,active&&(category||item->id<=PROFILE_PLAYERS)?mrGold:mrInk);
}

static void Profile_PublicBackDraw(void *ptr) {
	menucommon_s *item=ptr;
	float w=item->right-item->left,h=item->bottom-item->top;
	qboolean focus=item->parent->cursor==item->menuPosition;
	const char *label=UI_SettingsText(item->name);
	float labelWidth=Com_Clamp(0,w-16,SF_TextWidth(label,.30f));
	MR_Slate(item->left,item->top,w,h,focus);
	SF_Text(item->left+(w-labelWidth)*.5f,item->top+(h-10)*.5f,
		w-16,label,.30f,focus?mrInk:mrCyan);
}

static void Profile_Button(menuaction_s *button,int id,int x,int y,int w,int h,const char *label,void (*draw)(void *)) {
	MR_Button(&button->generic,(int)(PROFILE_INSET_X+x*PROFILE_SCALE+.5f),
		(int)(PROFILE_INSET_Y+y*PROFILE_SCALE+.5f),(int)(w*PROFILE_SCALE+.5f),
		(int)(h*PROFILE_SCALE+.5f),label);
	button->generic.name=label;
	button->generic.id=id;
	button->generic.callback=Profile_Event;
	button->generic.ownerdraw=draw;
	Menu_AddItem(&profile.menu,button);
}

static sfxHandle_t Profile_Key(int key) {
	if (!profile.fromChat && !profile.fromScore && profile.page<=PROFILE_STATS && Profile_SecretKey(key)) return menu_null_sound;
	if ((profile.fromChat || profile.fromScore) && key==K_ESCAPE) {
		Profile_Close();
		return menu_null_sound;
	}
	if (key==K_ESCAPE && profile.page>=PROFILE_FLAGS) {
		profile.page=profile.returnPage;
		Profile_Build();
		return menu_move_sound;
	}
	if (profile.page==PROFILE_FLAGS && (key==K_PGUP || key==K_PGDN || key==K_MWHEELUP || key==K_MWHEELDOWN || key==K_JOY5 || key==K_JOY6)) {
		Profile_Event(&profile.actions[(key==K_PGDN || key==K_MWHEELDOWN || key==K_JOY6)?1:0],QM_ACTIVATED);
		return menu_move_sound;
	}
	if (profile.page==PROFILE_AVATARS && (key==K_PGUP || key==K_PGDN || key==K_MWHEELUP || key==K_MWHEELDOWN || key==K_JOY5 || key==K_JOY6)) {
		Profile_Event(&profile.actions[(key==K_PGDN || key==K_MWHEELDOWN || key==K_JOY6)?1:0],QM_ACTIVATED);
		return menu_move_sound;
	}
	if (profile.page==PROFILE_REWARDS && profile.rewardCount>PROFILE_VISIBLE_REWARDS && (key==K_PGUP || key==K_PGDN || key==K_MWHEELUP || key==K_MWHEELDOWN || key==K_LEFTARROW || key==K_RIGHTARROW)) {
		Profile_Event(&profile.actions[(key==K_PGDN || key==K_MWHEELDOWN || key==K_RIGHTARROW)?6:5],QM_ACTIVATED);
		return menu_move_sound;
	}
	if ((key==K_JOY5 || key==K_JOY6) && !profile.fromChat && !profile.fromScore && profile.page<PROFILE_FLAGS) {
		int count=profile.inMatch?4:3;
		profile.page=(profile.page+count+(key==K_JOY5?-1:1))%count;
		Profile_Build();
		return menu_move_sound;
	}
	if (MR_Navigate(&profile.menu,key)) return menu_move_sound;
	return Menu_DefaultKey(&profile.menu,key);
}

static void Profile_Build(void) {
	static const char *tabs[]={"PROFILE","REWARDS","STATS","PLAYERS"};
	int i,count=profile.inMatch?4:3,values[AP_PROGRESS_COUNT+1],card=0,total=0,visible[AP_MAX_TITLE+AP_STYLE_COUNT-1];
	memset(&profile.menu,0,sizeof(profile.menu));
	profile.menu.fullscreen=!profile.inMatch;
	profile.menu.wrapAround=qtrue;
	profile.menu.draw=Profile_Draw;
	profile.menu.key=Profile_Key;
	if (!profile.fromChat && !profile.fromScore && profile.page<PROFILE_FLAGS) {
		for (i=0;i<count;i++)
			Profile_Button(&profile.tabs[i],i,24+i*(592/count),197,592/count-3,33,tabs[i],Profile_ButtonDraw);
		profile.menu.cursor=profile.page;
	}
	if (profile.fromChat || profile.fromScore) {
		Profile_Button(&profile.back,PF_BACK,552,441,105,27,"BACK",Profile_PublicBackDraw);
		return;
	}
	if (profile.page==PROFILE_OVERVIEW)
		Profile_Button(&profile.back,PF_BACK,582,13,30,26,"BACK",Profile_IdentityDraw);
	else Profile_Button(&profile.back,PF_BACK,521,430,95,24,"BACK",Profile_ButtonDraw);
	switch (profile.page) {
	case PROFILE_OVERVIEW:
		Profile_Button(&profile.actions[0],PF_EDIT,204,51,260,30,"EDIT NAME",Profile_IdentityDraw);
		Profile_Button(&profile.actions[1],PF_COUNTRY,478,51,60,30,"CHOOSE FLAG",Profile_IdentityDraw);
		Profile_Button(&profile.actions[2],PF_AVATAR,33,49,164,137,"CHOOSE AVATAR",Profile_IdentityDraw);
		Profile_Button(&profile.actions[3],PF_CLAN,479,107,124,36,"EDIT CLAN TAG",Profile_IdentityDraw);
		Profile_Button(&profile.actions[7],PF_STYLES,562,51,46,34,"CUSTOMIZE PROFILE",Profile_IdentityDraw);
		break;
	case PROFILE_REWARDS:
		Profile_ReadProgress(values);
		for (i=0;i<3;i++)
			Profile_Button(&profile.filters[i],PF_FILTER+i,100+i*110,240,103,25,filterNames[i],Profile_ButtonDraw);
		for (i=1;i<AP_MAX_TITLE+AP_STYLE_COUNT;i++) {
			int id=i;
			int goal;
			qboolean unlocked;
			/* Put the two starter banners beside the first three medals. */
			if (i==5 || i==6) id=AP_MAX_TITLE+i-4;
			else if (i>6 && i<=AP_MAX_TITLE+2) id=i-2;
			goal=id>AP_MAX_TITLE?AP_StyleGoals[0][id-AP_MAX_TITLE]:id;
			unlocked=AP_HasTitle(goal,values);
			if ((goal==39 || goal==43) && !unlocked) continue;
			if ((profile.filter==1 && !unlocked) || (profile.filter==2 && unlocked)) continue;
			visible[total++]=id;
		}
		profile.rewardCount=total;
		profile.rewardOffset=(int)Com_Clamp(0,total>PROFILE_VISIBLE_REWARDS?total-PROFILE_VISIBLE_REWARDS:0,profile.rewardOffset);
		for (i=profile.rewardOffset;i<total && card<PROFILE_VISIBLE_REWARDS;i++,card++) {
			int id=visible[i];
			const char *label=id>AP_MAX_TITLE?profileStyleNames[0][id-AP_MAX_TITLE]:profileTitles[id];
			Profile_Button(&profile.cards[card],PF_REWARD+id,34+card*115,269,111,148,label,Profile_RewardDraw);
		}
		if (total>PROFILE_VISIBLE_REWARDS) {
			Profile_Button(&profile.actions[5],PF_RPREV,34,430,38,24,"<",Profile_ButtonDraw);
			Profile_Button(&profile.actions[6],PF_RNEXT,77,430,38,24,">",Profile_ButtonDraw);
			if (!profile.rewardOffset) profile.actions[5].generic.flags|=QMF_GRAYED;
			if (profile.rewardOffset+PROFILE_VISIBLE_REWARDS>=total) profile.actions[6].generic.flags|=QMF_GRAYED;
		}
		break;
	case PROFILE_PLAYERS:
		if (profile.fromChat || profile.fromScore) break;
		Profile_Button(&profile.actions[0],PF_PREVIOUS,35,430,105,24,"PREVIOUS",Profile_ButtonDraw);
		Profile_Button(&profile.actions[1],PF_NEXT,146,430,105,24,"NEXT",Profile_ButtonDraw);
		break;
	case PROFILE_STYLES:
		Profile_Button(&profile.actions[0],PF_STYLE_BG,276,246,158,26,"PROFILE BANNERS",Profile_ButtonDraw);
		Profile_Button(&profile.actions[1],PF_STYLE_FRAME,442,246,158,26,"AVATAR FRAMES",Profile_ButtonDraw);
		for (i=0;i<6 && profile.stylePage*6+i<AP_STYLE_COUNT;i++) {
			int id=profile.stylePage*6+i;
			int goal=AP_StyleGoals[profile.styleKind][id];
			Profile_ReadProgress(values);
			if ((goal==39 || goal==43) && !AP_HasTitle(goal,values)) continue;
			Profile_Button(&profile.cards[i],PF_STYLE+id,38+(i%3)*190,279+(i/3)*70,178,66,
				profileStyleNames[profile.styleKind][id],Profile_StyleDraw);
		}
		Profile_Button(&profile.actions[5],PF_SPREV,36,430,120,24,"PREVIOUS",Profile_ButtonDraw);
		Profile_Button(&profile.actions[6],PF_SNEXT,164,430,120,24,"NEXT",Profile_ButtonDraw);
		profile.menu.cursor=profile.styleKind+1;
		break;
	case PROFILE_FLAGS:
		profile.countryCount=0;
		for (i=0;i<=PROFILE_MAX_COUNTRY;i++) {
			if (!profile.countryQuery[0]
				|| Q_stristr(profileCountries[i][profile.countryLanguage],profile.countryQuery)
				|| !Q_stricmp(profileCountries[i][0],profile.countryQuery))
				profile.countries[profile.countryCount++]=i;
		}
		if (profile.flagPage*6>=profile.countryCount) profile.flagPage=0;
		for (i=0;i<6 && profile.flagPage*6+i<profile.countryCount;i++) {
			int id=profile.countries[profile.flagPage*6+i];
			Profile_Button(&profile.cards[i],PF_FLAG+i,38+(i%3)*190,279+(i/3)*70,178,66,
				profileCountries[id][profile.countryLanguage],Profile_ChoiceDraw);
		}
		Profile_Button(&profile.actions[0],PF_FPREV,36,430,120,24,"PREVIOUS",Profile_ButtonDraw);
		Profile_Button(&profile.actions[1],PF_FNEXT,164,430,120,24,"NEXT",Profile_ButtonDraw);
		Profile_Button(&profile.actions[2],PF_SEARCH,314,239,276,25,
			profile.countryQuery[0]?profile.countryQuery:"SEARCH COUNTRY",Profile_ButtonDraw);
		profile.menu.cursor=1;
		break;
	case PROFILE_AVATARS:
		for (i=0;i<PROFILE_AVATARS_PER_PAGE && profile.avatarPage*PROFILE_AVATARS_PER_PAGE+i<AP_EMBLEM_COUNT+avatarCatalog.count;i++) {
			int id=profile.avatarPage*PROFILE_AVATARS_PER_PAGE+i;
			Profile_Button(&profile.cards[i],PF_ICON+i,38+(i%3)*190,279+(i/3)*70,178,66,
				id<AP_EMBLEM_COUNT?avatarNames[id]:avatarCatalog.models[id-AP_EMBLEM_COUNT],Profile_ChoiceDraw);
		}
		Profile_Button(&profile.actions[0],PF_AVPREV,360,239,115,24,"PREVIOUS",Profile_ButtonDraw);
		Profile_Button(&profile.actions[1],PF_AVNEXT,486,239,115,24,"NEXT",Profile_ButtonDraw);
		profile.menu.cursor=1;
		break;
	}
}

void UI_ProfileMenu(void) {
	uiClientState_t state;
	trap_GetClientState(&state);
	Profile_LoadAvatarCatalog();
	memset(&profile,0,sizeof(profile));
	profile.countryLanguage=Profile_CountryLanguage();
	profile.inMatch=state.connState==CA_ACTIVE;

	if (profile.inMatch && !Q_stricmp(UI_Argv(1),"players")) profile.page=PROFILE_PLAYERS;
	profile.player=-1;
	if (profile.inMatch && trap_Argc()==3 && (!Q_stricmp(UI_Argv(1),"chat") || !Q_stricmp(UI_Argv(1),"score"))) {
		const char *slot=UI_Argv(2);
		int index=atoi(slot);
		char info[MAX_INFO_STRING];
		if (index>=0 && index<MAX_CLIENTS && *slot && Profile_PlayerInfo(index,info)) {
			profile.fromChat=!Q_stricmp(UI_Argv(1),"chat");
			profile.fromScore=!profile.fromChat;
			profile.page=PROFILE_PLAYERS;
			profile.player=index;
		}
	}
	Profile_Build();
	UI_PushMenu(&profile.menu);
}


















