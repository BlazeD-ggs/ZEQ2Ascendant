/* Head Revision bot roster. Uses the existing menu framework and assets. */
#include "ui_local.h"
#include "ui_remake.h"
#include "ui_mode_context.h"
#define HR_MODELS 256
#define HR_SLOTS 64
#define HR_ROWS 6
#define HR_PICS 12
#define HR_ROW 100
#define HR_PREV 200
#define HR_NEXT 201
#define HR_BACK 202
#define HR_TYPE 203
#define HR_MODEL 204
#define HR_SKILL 205
#define HR_ADD 206
#define HR_CLEAR 207
#define HR_TEAM 208
#define HR_GLOBAL 209
#define HR_ALL 210
#define HR_NAME 211
#define HR_PIC 300
static const char *skills[]={"Easy","Normal","Hard","Elite"};
static const char *skillValues[]={"easy","normal","hard","elite"};
static const char *types[]={"Open","Bot","Closed"};

/* Small translucent controls keep the Ascendant menu art visible. */
static vec4_t card={0.025f,0.06f,0.13f,0.56f};
static vec4_t active={0.10f,0.28f,0.46f,0.77f};
static vec4_t accent={0.4f,0.85f,1,1};
static struct {
    menuframework_s menu;
    menuaction_s rows[HR_ROWS],prev,next,back,type,model,skill,team,add,clear,global,all,nameButton;
    menufield_s name;
    int page,selected,total,numModels,mode,powerTeams,bracketSize;
    int state[HR_SLOTS],modelIndex[HR_SLOTS],difficulty[HR_SLOTS],teamIndex[HR_SLOTS],inherit[HR_SLOTS],bracketPosition[HR_SLOTS];
    char general[16],*generalDraft;
    char names[HR_SLOTS][24],models[HR_MODELS][MAX_QPATH],icons[HR_MODELS][MAX_QPATH];
    qhandle_t shaders[HR_MODELS];
    qboolean shaderLoaded[HR_MODELS];
    qboolean ingame;
    int previousMenuamount;
    qboolean previousHideBack,previousHideEarth,previousShowFrame,previousShowSide;
} hr;
static struct {
    menuframework_s menu;
    menuaction_s pics[HR_PICS],prev,next,back;
    int page;
} pick;
static const char *hrGeneralValues[]={"easy","normal","hard","elite","random"};
static const char *HR_Difficulty(int slot){return hr.inherit[slot]?va("%s: %s",UI_SettingsText("General"),UI_SettingsText(hr.general)):va("%s (%s)",UI_SettingsText(skills[hr.difficulty[slot]]),UI_SettingsText("Custom"));}
static void HR_Refresh(void);
static void HR_OpenPicker(void);
static void HR_RestoreChrome(void) {
    uis.menuamount=hr.previousMenuamount;
    uis.hideBack=hr.previousHideBack;
    uis.hideEarth=hr.previousHideEarth;
    uis.showFrame=hr.previousShowFrame;
    uis.showSide=hr.previousShowSide;
}

static qboolean HR_Safe(const char *s) {
    if(!s || !*s || strstr(s,"..")) return qfalse;
    while(*s) {
        if(!((*s>='a'&&*s<='z')||(*s>='A'&&*s<='Z')||(*s>='0'&&*s<='9')||*s=='_'||*s=='-'||*s=='/')) return qfalse;
        s++;
    }
    return qtrue;
}
static void HR_Models(void) {
    char dirs[8192],files[8192],skin[MAX_QPATH],model[MAX_QPATH];
    char *d,*f;
    int nd,nf,i,j,dl,fl,k;
    nd=trap_FS_GetFileList("players","/",dirs,sizeof(dirs)); d=dirs;
    for(i=0;i<nd && hr.numModels<HR_MODELS;i++,d+=dl+1) {
        dl=strlen(d); if(dl && d[dl-1]=='/') d[dl-1]=0;
        if(!HR_Safe(d)) continue;
        nf=trap_FS_GetFileList(va("players/%s",d),"png",files,sizeof(files)); f=files;
        for(j=0;j<nf && hr.numModels<HR_MODELS;j++,f+=fl+1) {
            fl=strlen(f); COM_StripExtension(f,skin,sizeof(skin));
            if(Q_stricmpn(skin,"icon_",5)||!skin[5]) continue;
            if(strlen(d)+strlen(skin)+10>=MAX_QPATH) continue;
            Com_sprintf(model,sizeof(model),"%s/%s",d,skin+5);
            if(!HR_Safe(model)) continue;
            for(k=0;k<hr.numModels;k++) if(!Q_stricmp(model,hr.models[k])) break;
            if(k<hr.numModels) continue;
            Q_strncpyz(hr.models[k],model,sizeof(hr.models[k]));
            Com_sprintf(hr.icons[k],sizeof(hr.icons[k]),"players/%s/%s",d,skin);
            /* Enumerate identities only. Portraits load when actually drawn. */
            hr.shaders[k]=0; hr.shaderLoaded[k]=qfalse; hr.numModels++;
        }
    }
}
static qhandle_t HR_Portrait(int index) {
    char path[192];
    int started;
    if(index<0 || index>=hr.numModels) return 0;
    if(!hr.shaderLoaded[index]) {
        started=trap_Milliseconds();
        UI_PortraitPreviewPath(hr.icons[index],path,sizeof(path));
        hr.shaders[index]=trap_R_RegisterShaderNoMip(path);
        hr.shaderLoaded[index]=qtrue;
        UI_ProfileMenuLoad("bot-roster-portrait",path,started);
    }
    return hr.shaders[index];
}
static void HR_Save(void) {
    int i;
    Q_strncpyz(hr.names[hr.selected],hr.name.field.buffer,sizeof(hr.names[0]));
    if(hr.ingame) return;
    for(i=0;i<hr.total;i++) {
        trap_Cvar_SetValue(va("ui_hrslot_type%d",i),hr.state[i]);
        trap_Cvar_SetValue(va("ui_hrslot_skill%d",i),hr.difficulty[i]);
        trap_Cvar_SetValue(va("ui_hrslot_inherit%d",i),hr.inherit[i]);
        trap_Cvar_SetValue(va("ui_hrslot_team%d",i),hr.teamIndex[i]);
        trap_Cvar_SetValue(va("ui_hrslot_bracket%d",i),hr.bracketPosition[i]);
        trap_Cvar_Set(va("ui_hrslot_name%d",i),hr.names[i]);
        if(hr.numModels) trap_Cvar_Set(va("ui_hrslot_model%d",i),hr.models[hr.modelIndex[i]]);
    }
}
/* Quotes and separators are removed before passing optional names to commands. */
static void HR_CleanName(char *dst,int size,const char *src) {
    int n=0;
    while(*src && n<size-1) {
        if((unsigned char)*src>=32 && *src!='"' && *src!=';' && *src!='\\') dst[n++]=*src;
        src++;
    }
    dst[n]=0;
}
static void HR_AddBot(const char *model,int skill,const char *name,int teamIndex,int mode,int powerTeams) {
    char clean[32];
    if(!HR_Safe(model)) return;
    HR_CleanName(clean,sizeof(clean),name);
    if(!clean[0]) { Q_strncpyz(clean,model,sizeof(clean)); if(strchr(clean,'/')) *strchr(clean,'/')=0; }
    trap_Cmd_ExecuteText(EXEC_APPEND,va("addbot \"%s\" \"%s\" %s %s\n",clean,model,skillValues[(int)Com_Clamp(0,3,skill)],ASC_TeamToken(ASC_ModeTeamAt(mode,powerTeams,ASC_ModeTeamChoice(mode,powerTeams,teamIndex)))));
}
int UI_HeadBotsMaxClients(int maximum,qboolean dedicated) {
    int i,closed=0,total=maximum-(dedicated?0:1);
    for(i=0;i<total;i++) if((int)trap_Cvar_VariableValue(va("ui_hrslot_type%d",i))==2) closed++;
    return maximum-closed>0?maximum-closed:1;
}
void UI_HeadBotsQueue(int maximum,qboolean dedicated) {
    char model[MAX_QPATH],name[32];
    int i,total=maximum-(dedicated?0:1),skill,team,mode=UI_ModeContext(qfalse),teams=UI_PowerTeamContext(qfalse,maximum);
    if(mode==6)for(i=0;i<total;i++)if(trap_Cvar_VariableValue(va("ui_hrslot_type%d",i))==1 && trap_Cvar_VariableValue(va("ui_hrslot_team%d",i))>=5){trap_Cvar_SetValue("g_ascendantPowerTournamentTeams",teams);break;}
    for(i=0;i<total;i++) {
        if((int)trap_Cvar_VariableValue(va("ui_hrslot_type%d",i))!=1) continue;
        trap_Cvar_VariableStringBuffer(va("ui_hrslot_model%d",i),model,sizeof(model));
        trap_Cvar_VariableStringBuffer(va("ui_hrslot_name%d",i),name,sizeof(name));
        skill=(int)trap_Cvar_VariableValue(va("ui_hrslot_skill%d",i));
        team=(int)trap_Cvar_VariableValue(va("ui_hrslot_team%d",i));
        {char setting[16],inherit[8];trap_Cvar_VariableStringBuffer(va("ui_hrslot_inherit%d",i),inherit,sizeof(inherit));
         if(atoi(inherit)){int k;trap_Cvar_VariableStringBuffer("g_ascendantBotDifficulty",setting,sizeof(setting));for(k=0;k<4;k++)if(!Q_stricmp(setting,skillValues[k]))break;skill=k<4?k:(!Q_stricmp(setting,"random")?rand()%4:1);}}
        HR_AddBot(model,skill,name,team,mode,teams);
    }
}
/* Build seeds only when the user has chosen explicit pre-match seats. */
int UI_HeadBotsTournamentSeeds(int maximum,qboolean dedicated,int size,char seeds[16][36]){
 int i,j,position,explicitSeats=0,total=maximum-(dedicated?0:1);char name[64],model[MAX_QPATH];
 memset(seeds,0,16*36);
 for(i=0;i<total;i++)if(trap_Cvar_VariableValue(va("ui_hrslot_type%d",i))==1&&trap_Cvar_VariableValue(va("ui_hrslot_bracket%d",i))>0)explicitSeats++;
 if(!explicitSeats)return 0;
 for(i=0;i<total;i++){
  if(trap_Cvar_VariableValue(va("ui_hrslot_type%d",i))!=1)continue;
  position=(int)trap_Cvar_VariableValue(va("ui_hrslot_bracket%d",i));if(!position)continue;
  if(position<1||position>size||seeds[position-1][0])return -1;
  trap_Cvar_VariableStringBuffer(va("ui_hrslot_name%d",i),name,sizeof(name));
  if(!name[0]){trap_Cvar_VariableStringBuffer(va("ui_hrslot_model%d",i),model,sizeof(model));Q_strncpyz(name,model,sizeof(name));if(strchr(name,'/'))*strchr(name,'/')=0;}
  HR_CleanName(seeds[position-1],36,name);Q_CleanStr(seeds[position-1]);if(!seeds[position-1][0])return -1;
 }
 if(!dedicated){for(j=0;j<size&&seeds[j][0];j++);if(j<size){UI_ProfileDisplayName(name,sizeof(name));Q_CleanStr(name);Q_strncpyz(seeds[j],name,36);if(!seeds[j][0])return -1;}}
 for(i=0;i<total;i++){
  if(trap_Cvar_VariableValue(va("ui_hrslot_type%d",i))!=1||trap_Cvar_VariableValue(va("ui_hrslot_bracket%d",i))>0)continue;
  for(j=0;j<size&&seeds[j][0];j++);if(j>=size)break;
  trap_Cvar_VariableStringBuffer(va("ui_hrslot_name%d",i),name,sizeof(name));
  if(!name[0]){trap_Cvar_VariableStringBuffer(va("ui_hrslot_model%d",i),model,sizeof(model));Q_strncpyz(name,model,sizeof(name));if(strchr(name,'/'))*strchr(name,'/')=0;}
  HR_CleanName(seeds[j],36,name);Q_CleanStr(seeds[j]);
 }
 for(i=0;i<size;i++)if(!seeds[i][0])return -1;
 return 1;
}
static void HR_ButtonDraw(void *ptr) {
    menucommon_s *item=ptr;
    if(item->id==HR_ADD){SF_Art(item->left,item->top,item->right-item->left,item->bottom-item->top,"outline",NULL);SF_Text(item->left+9,item->top+9,item->right-item->left-18,item->name,.31f,mrInk);}else SF_Control(ptr);
}
static void HR_RowDraw(void *ptr){
 menucommon_s *b=ptr;int slot=hr.page*HR_ROWS+b->id-HR_ROW;char name[64];
 if(slot>=hr.total)return;
 SF_Art(b->left,b->top,b->right-b->left,b->bottom-b->top,slot==hr.selected?"selected":"row",NULL);
 SF_Text(b->left+7,b->top+12,18,va("%02d",slot+1),.28f,mrInk);
 if(hr.state[slot]==1&&hr.numModels){
 UI_DrawHandlePic(b->left+29,b->top+3,30,30,HR_Portrait(hr.modelIndex[slot]));
 Q_strncpyz(name,hr.names[slot][0]?hr.names[slot]:hr.models[hr.modelIndex[slot]],sizeof(name));if(!hr.names[slot][0]&&strchr(name,'/'))*strchr(name,'/')=0;
 SF_Text(b->left+65,b->top+9,92,name,.31f,mrInk);
 SF_Text(b->left+65,b->top+24,94,HR_Difficulty(slot),.20f,mrCyan);
 SF_Text(b->left+199,b->top+13,59,hr.mode==7?(hr.bracketPosition[slot]?va("#%d",hr.bracketPosition[slot]):UI_SettingsText("AUTO")):UI_SettingsText(ASC_TeamLabel(hr.teamIndex[slot])),.26f,mrInk);
 }else SF_Text(b->left+65,b->top+13,190,UI_SettingsText(types[hr.state[slot]]),.3f,mrInk);
}
static void HR_Action(menuframework_s *menu,menuaction_s *b,int id,int x,int y,int w,int h,const char *name,void(*callback)(void*,int)) {
    b->generic.type=MTYPE_ACTION;
    b->generic.flags=QMF_NODEFAULTINIT|QMF_PULSEIFFOCUS;
    b->generic.id=id; b->generic.x=x; b->generic.y=y;
    b->generic.left=x; b->generic.top=y; b->generic.right=x+w; b->generic.bottom=y+h;
    b->generic.name=UI_SettingsText(name); b->generic.callback=callback; b->generic.ownerdraw=HR_ButtonDraw;
    Menu_AddItem(menu,b);
}
static void HR_Event(void *ptr,int event) {
    int id,i;
    id=((menucommon_s *)ptr)->id;
    if(event==QM_GOTFOCUS && id>=HR_ROW && id<HR_ROW+HR_ROWS){HR_Save();hr.selected=hr.page*HR_ROWS+id-HR_ROW;HR_Refresh();return;}
    if(event!=QM_ACTIVATED) return;
    id=((menucommon_s *)ptr)->id; HR_Save();
    if(id>=HR_ROW && id<HR_ROW+HR_ROWS) hr.selected=hr.page*HR_ROWS+id-HR_ROW;
    else if(id==HR_PREV && hr.page>0) hr.page--;
    else if(id==HR_NEXT && (hr.page+1)*HR_ROWS<hr.total) hr.page++;
    else if(id==HR_BACK) { HR_RestoreChrome(); UI_PopMenu(); return; }
    else if(id==HR_TYPE) hr.state[hr.selected]=(hr.state[hr.selected]+1)%3;
    else if(id==HR_SKILL){if(hr.inherit[hr.selected]){hr.inherit[hr.selected]=0;hr.difficulty[hr.selected]=0;}else if(hr.difficulty[hr.selected]==3)hr.inherit[hr.selected]=1;else hr.difficulty[hr.selected]++;}
    else if(id==HR_GLOBAL){for(i=0;i<5;i++)if(!Q_stricmp(hr.general,hrGeneralValues[i]))break;Q_strncpyz(hr.general,hrGeneralValues[(i+1)%5],sizeof(hr.general));if(hr.generalDraft)Q_strncpyz(hr.generalDraft,hr.general,128);else trap_Cvar_Set("g_ascendantBotDifficulty",hr.general);}
    else if(id==HR_ALL){for(i=0;i<hr.total;i++)hr.inherit[i]=1;}
    else if(id==HR_NAME){MR_EditOpen(hr.name.field.buffer,sizeof(hr.names[0]),qfalse);return;}
    else if(id==HR_TEAM && hr.mode==7&&!hr.ingame)hr.bracketPosition[hr.selected]=(hr.bracketPosition[hr.selected]+1)%(hr.bracketSize+1);
    else if(id==HR_TEAM) hr.teamIndex[hr.selected]=ASC_ModeTeamAt(hr.mode,hr.powerTeams,(ASC_ModeTeamChoice(hr.mode,hr.powerTeams,hr.teamIndex[hr.selected])+1)%ASC_ModeTeamCount(hr.mode,hr.powerTeams));
    else if(id==HR_MODEL) { HR_OpenPicker(); return; }
    else if(id==HR_CLEAR) for(i=0;i<hr.total;i++) hr.state[i]=0;
    else if(id==HR_ADD) {
        if(hr.ingame && hr.numModels){int level=hr.difficulty[0];if(hr.inherit[0]){for(i=0;i<4;i++)if(!Q_stricmp(hr.general,skillValues[i]))break;level=i<4?i:(!Q_stricmp(hr.general,"random")?rand()%4:1);}HR_AddBot(hr.models[hr.modelIndex[0]],level,hr.names[0],hr.teamIndex[0],hr.mode,hr.powerTeams);}
        else for(i=0;i<hr.total;i++) if(hr.state[i]!=1) {hr.state[i]=1;hr.inherit[i]=1;hr.selected=i;hr.page=i/HR_ROWS;break;}
    }
    HR_Refresh(); HR_Save();
}
static void HR_Refresh(void) {
    int i,slot;
    for(i=0;i<HR_ROWS;i++) {
        slot=hr.page*HR_ROWS+i;
        if(slot>=hr.total) hr.rows[i].generic.flags|=QMF_HIDDEN|QMF_INACTIVE;
        else hr.rows[i].generic.flags&=~(QMF_HIDDEN|QMF_INACTIVE);
    }
    /* va() storage is transient: dynamic labels are set in the draw callback. */
    Q_strncpyz(hr.name.field.buffer,hr.names[hr.selected],sizeof(hr.name.field.buffer));
    hr.name.field.cursor=strlen(hr.name.field.buffer);
}
static void HR_Draw(void) {
 int i,bots=0,closed=0;char summary[128],type[80],skill[100],team[80],general[80],name[80];
 Q_strncpyz(hr.names[hr.selected],hr.name.field.buffer,sizeof(hr.names[0]));
 for(i=0;i<hr.total;i++){if(hr.state[i]==1)bots++;if(hr.state[i]==2)closed++;}
 if(hr.ingame){vec4_t shade={0,.015f,.035f,.35f};UI_FillScreen(shade);SF_Text(164,25,450,UI_SettingsText("ADD BOTS"),.66f,mrInk);MR_Hints();}else SF_Background("CONFIGURE BOTS");SF_Panel(66,106,282,310,qfalse);SF_Panel(356,106,216,275,qfalse);
 SF_Art(66,72,184,24,"outline",NULL);SF_Text(77,79,162,UI_ModeContextLabel(hr.mode),.28f,mrGold);
 SF_Text(78,119,255,UI_SettingsText("Bot roster"),.42f,mrInk);SF_Line(76,143,262);
 hr.all.generic.name=UI_SettingsText("APPLY TO ALL");hr.model.generic.name=UI_SettingsText("CHANGE CHARACTER");hr.prev.generic.name="<";hr.next.generic.name=">";hr.add.generic.name=UI_SettingsText(hr.ingame?"ADD BOT":"+ ADD BOT");hr.back.generic.name=UI_SettingsText("BACK");
 Com_sprintf(general,sizeof(general),"%s: %s",UI_SettingsText("General difficulty"),UI_SettingsText(hr.general));hr.global.generic.name=general;
 Com_sprintf(type,sizeof(type),UI_SettingsText("Slot: %s"),UI_SettingsText(types[hr.state[hr.selected]]));hr.type.generic.name=type;
 Com_sprintf(skill,sizeof(skill),UI_SettingsText("Difficulty: %s"),HR_Difficulty(hr.selected));hr.skill.generic.name=skill;
 Com_sprintf(team,sizeof(team),UI_SettingsText("Team: %s"),UI_SettingsText(ASC_TeamLabel(hr.teamIndex[hr.selected])));hr.team.generic.name=team;if(hr.mode==7&&!hr.ingame){Com_sprintf(team,sizeof(team),"%s: %s",UI_SettingsText("Bracket slot"),hr.bracketPosition[hr.selected]?va("%d",hr.bracketPosition[hr.selected]):UI_SettingsText("AUTO"));}
 Com_sprintf(name,sizeof(name),"%s: %s",UI_SettingsText("Name"),hr.name.field.buffer[0]?hr.name.field.buffer:UI_SettingsText("Character name"));hr.nameButton.generic.name=name;
 if(hr.numModels){UI_DrawHandlePic(435,137,58,58,HR_Portrait(hr.modelIndex[hr.selected]));Q_strncpyz(summary,hr.models[hr.modelIndex[hr.selected]],sizeof(summary));if(strchr(summary,'/'))*strchr(summary,'/')=0;SF_Text(369,119,192,summary,.40f,mrInk);}
 SF_Text(368,365,192,UI_SettingsText(hr.mode==7?"Adjacent slots form each match":ASC_ModeTeamCount(hr.mode,hr.powerTeams)==1?"Individual mode: no teams":"Teams follow the selected mode."),.22f,mrCyan);
 
 Menu_Draw(&hr.menu);
 Com_sprintf(summary,sizeof(summary),UI_SettingsText(hr.ingame?"Choose a character, name and difficulty":"%d bots  /  %d open  /  %d closed"),bots,hr.total-bots-closed,closed);SF_Text(78,426,490,summary,.24f,mrCyan);
 if(!hr.ingame)SF_Text(196,397,72,va("%d / %d",hr.page+1,hr.total?(hr.total+HR_ROWS-1)/HR_ROWS:1),.3f,mrInk);
}
static sfxHandle_t HR_Key(int key) {
 menucommon_s *item=Menu_ItemAtCursor(&hr.menu);int i,delta;
 if(key==K_ESCAPE||key==K_MOUSE2){HR_Save();HR_RestoreChrome();return Menu_DefaultKey(&hr.menu,key);}
 if(key==K_JOY5||key==K_JOY6){if(!hr.ingame){HR_Save();hr.page=(int)Com_Clamp(0,(hr.total>0?(hr.total-1)/HR_ROWS:0),hr.page+(key==K_JOY5?-1:1));HR_Refresh();Menu_SetCursorToItem(&hr.menu,&hr.rows[0]);}return menu_move_sound;}
 if(item&&(key==K_LEFTARROW||key==K_RIGHTARROW)&&(item->id==HR_SKILL||item->id==HR_TEAM||item->id==HR_TYPE||item->id==HR_GLOBAL)){
  delta=key==K_LEFTARROW?-1:1;
  if(delta>0){HR_Event(item,QM_ACTIVATED);return menu_move_sound;}
  if(item->id==HR_SKILL){if(hr.inherit[hr.selected]){hr.inherit[hr.selected]=0;hr.difficulty[hr.selected]=3;}else if(hr.difficulty[hr.selected]==0)hr.inherit[hr.selected]=1;else hr.difficulty[hr.selected]--;}
  else if(item->id==HR_TEAM&&hr.mode==7&&!hr.ingame)hr.bracketPosition[hr.selected]=(hr.bracketPosition[hr.selected]+hr.bracketSize)%(hr.bracketSize+1);
  else if(item->id==HR_TEAM)hr.teamIndex[hr.selected]=ASC_ModeTeamAt(hr.mode,hr.powerTeams,(ASC_ModeTeamChoice(hr.mode,hr.powerTeams,hr.teamIndex[hr.selected])+ASC_ModeTeamCount(hr.mode,hr.powerTeams)-1)%ASC_ModeTeamCount(hr.mode,hr.powerTeams));
  else if(item->id==HR_TYPE)hr.state[hr.selected]=(hr.state[hr.selected]+2)%3;
  else {for(i=0;i<5;i++)if(!Q_stricmp(hr.general,hrGeneralValues[i]))break;Q_strncpyz(hr.general,hrGeneralValues[(i+4)%5],sizeof(hr.general));if(hr.generalDraft)Q_strncpyz(hr.generalDraft,hr.general,128);else trap_Cvar_Set("g_ascendantBotDifficulty",hr.general);}
  HR_Save();return menu_move_sound;
 }
 if(MR_Navigate(&hr.menu,key))return menu_move_sound;
 return Menu_DefaultKey(&hr.menu,key);
}
static void HR_PicDraw(void *ptr) {
    menucommon_s *b=(menucommon_s*)ptr;
    int m=pick.page*HR_PICS+b->id-HR_PIC;
    char text[24];
    if(m>=hr.numModels) return;
    UI_FillRect(b->left,b->top,b->right-b->left,b->bottom-b->top,b->parent->cursor==b->menuPosition?active:card);
    UI_DrawHandlePic(b->left+27,b->top+3,54,54,HR_Portrait(m));
    Q_strncpyz(text,hr.models[m],sizeof(text));text[15]=0;
    SF_Text(b->left+5,b->top+65,b->right-b->left-10,text,.27f,mrInk);
}
static void HR_PickRefresh(void) {
    int i;
    for(i=0;i<HR_PICS;i++) {
        if(pick.page*HR_PICS+i>=hr.numModels) pick.pics[i].generic.flags|=QMF_HIDDEN|QMF_INACTIVE;
        else pick.pics[i].generic.flags&=~(QMF_HIDDEN|QMF_INACTIVE);
    }
}
static void HR_PickEvent(void *ptr,int event) {
    int id;
    if(event!=QM_ACTIVATED) return;
    id=((menucommon_s*)ptr)->id;
    if(id>=HR_PIC && id<HR_PIC+HR_PICS) {
        hr.modelIndex[hr.selected]=pick.page*HR_PICS+id-HR_PIC;
        hr.state[hr.selected]=1;
        HR_Save(); UI_PopMenu(); HR_Refresh(); return;
    }
    if(id==HR_PREV && pick.page>0) pick.page--;
    if(id==HR_NEXT && (pick.page+1)*HR_PICS<hr.numModels) pick.page++;
    if(id==HR_BACK) {UI_PopMenu();return;}
    HR_PickRefresh();
}
static void HR_PickDraw(void) {
    SF_Background("CHOOSE CHARACTER");
    Menu_Draw(&pick.menu);
}
static sfxHandle_t HR_PickKey(int key){if(key==K_JOY5||key==K_JOY6){HR_PickEvent(key==K_JOY5?&pick.prev:&pick.next,QM_ACTIVATED);return menu_move_sound;}if(MR_Navigate(&pick.menu,key))return menu_move_sound;return Menu_DefaultKey(&pick.menu,key);}
static void HR_OpenPicker(void) {
    int i;
    memset(&pick,0,sizeof(pick)); pick.menu.fullscreen=qtrue;pick.menu.wrapAround=qtrue;pick.menu.draw=HR_PickDraw;pick.menu.key=HR_PickKey;
    pick.page=hr.modelIndex[hr.selected]/HR_PICS;
    for(i=0;i<HR_PICS;i++) {
        HR_Action(&pick.menu,&pick.pics[i],HR_PIC+i,78+(i%4)*122,100+(i/4)*96,108,84,"",HR_PickEvent);
        pick.pics[i].generic.ownerdraw=HR_PicDraw;
    }
    HR_Action(&pick.menu,&pick.prev,HR_PREV,78,401,100,26,"< PREVIOUS",HR_PickEvent);
    HR_Action(&pick.menu,&pick.next,HR_NEXT,188,401,100,26,"NEXT >",HR_PickEvent);
    HR_Action(&pick.menu,&pick.back,HR_BACK,459,401,100,26,"BACK",HR_PickEvent);
    HR_PickRefresh(); UI_PushMenu(&pick.menu);
}
void UI_HeadBotsMenuWithDifficulty(qboolean ingame,char *difficultyDraft) {
    int i,j,maximum;
    char model[MAX_QPATH];
    memset(&hr,0,sizeof(hr));hr.ingame=ingame;hr.generalDraft=difficultyDraft;if(difficultyDraft)Q_strncpyz(hr.general,difficultyDraft,sizeof(hr.general));else trap_Cvar_VariableStringBuffer("g_ascendantBotDifficulty",hr.general,sizeof(hr.general));if(!hr.general[0])Q_strncpyz(hr.general,"normal",sizeof(hr.general));
    hr.previousMenuamount=uis.menuamount;
    hr.previousHideBack=uis.hideBack;
    hr.previousHideEarth=uis.hideEarth;
    hr.previousShowFrame=uis.showFrame;
    hr.previousShowSide=uis.showSide;
    uis.menuamount=0;
    uis.hideBack=qfalse;
    uis.hideEarth=qtrue;
    uis.showFrame=qfalse;
    uis.showSide=qfalse;
    HR_Models();
    maximum=(int)Com_Clamp(1,64,trap_Cvar_VariableValue("ui_hr_maxclients"));
    trap_Cvar_Register(NULL,"ui_hr_mode","1",CVAR_ARCHIVE);hr.mode=UI_ModeContext(ingame);hr.powerTeams=UI_PowerTeamContext(ingame,maximum);hr.bracketSize=trap_Cvar_VariableValue("ui_hr_tournamentSize")>=16?16:8;
    hr.total=ingame?1:maximum-(trap_Cvar_VariableValue("ui_hr_dedicated")?0:1);
    if(hr.total<0) hr.total=0;
    for(i=0;i<hr.total;i++) {
        trap_Cvar_Register(NULL,va("ui_hrslot_type%d",i),"0",CVAR_ARCHIVE);
        trap_Cvar_Register(NULL,va("ui_hrslot_skill%d",i),"1",CVAR_ARCHIVE);
        trap_Cvar_Register(NULL,va("ui_hrslot_team%d",i),"0",CVAR_ARCHIVE);
        trap_Cvar_Register(NULL,va("ui_hrslot_model%d",i),"",CVAR_ARCHIVE);
        trap_Cvar_Register(NULL,va("ui_hrslot_bracket%d",i),"0",CVAR_ARCHIVE);hr.bracketPosition[i]=(int)Com_Clamp(0,hr.bracketSize,trap_Cvar_VariableValue(va("ui_hrslot_bracket%d",i)));
        trap_Cvar_Register(NULL,va("ui_hrslot_name%d",i),"",CVAR_ARCHIVE);
        hr.state[i]=(int)Com_Clamp(0,2,trap_Cvar_VariableValue(va("ui_hrslot_type%d",i)));trap_Cvar_Register(NULL,va("ui_hrslot_inherit%d",i),hr.state[i]==1?"0":"1",CVAR_ARCHIVE);hr.inherit[i]=(int)trap_Cvar_VariableValue(va("ui_hrslot_inherit%d",i));
        hr.difficulty[i]=(int)Com_Clamp(0,3,trap_Cvar_VariableValue(va("ui_hrslot_skill%d",i)));
        if(hr.mode==1 && !trap_Cvar_VariableValue(va("ui_hrslot_type%d",i)))hr.teamIndex[i]=4;
        else hr.teamIndex[i]=ASC_ModeTeamAt(hr.mode,hr.powerTeams,ASC_ModeTeamChoice(hr.mode,hr.powerTeams,(int)trap_Cvar_VariableValue(va("ui_hrslot_team%d",i))));
        trap_Cvar_VariableStringBuffer(va("ui_hrslot_name%d",i),hr.names[i],sizeof(hr.names[i]));
        trap_Cvar_VariableStringBuffer(va("ui_hrslot_model%d",i),model,sizeof(model));
        hr.modelIndex[i]=hr.numModels?i%hr.numModels:0;
        for(j=0;j<hr.numModels;j++) if(!Q_stricmp(model,hr.models[j])) hr.modelIndex[i]=j;
    }
    hr.menu.fullscreen=qtrue;hr.menu.wrapAround=qtrue;hr.menu.draw=HR_Draw;hr.menu.key=HR_Key;
    HR_Action(&hr.menu,&hr.global,HR_GLOBAL,262,72,190,24,"General difficulty",HR_Event);
    HR_Action(&hr.menu,&hr.all,HR_ALL,462,72,110,24,"APPLY TO ALL",HR_Event);
    if(!ingame){
      for(i=0;i<HR_ROWS;i++){HR_Action(&hr.menu,&hr.rows[i],HR_ROW+i,74,154+i*38,266,36,"",HR_Event);hr.rows[i].generic.ownerdraw=HR_RowDraw;}
      HR_Action(&hr.menu,&hr.prev,HR_PREV,165,392,26,23,"<",HR_Event);
      HR_Action(&hr.menu,&hr.next,HR_NEXT,267,392,26,23,">",HR_Event);
      HR_Action(&hr.menu,&hr.type,HR_TYPE,366,329,196,27,"Slot",HR_Event);
    }
    HR_Action(&hr.menu,&hr.model,HR_MODEL,366,213,196,27,"CHANGE CHARACTER",HR_Event);
    HR_Action(&hr.menu,&hr.nameButton,HR_NAME,366,242,196,27,"Name",HR_Event);
    HR_Action(&hr.menu,&hr.skill,HR_SKILL,366,271,196,27,"Difficulty",HR_Event);
    HR_Action(&hr.menu,&hr.team,HR_TEAM,366,300,196,27,"Team: AUTO",HR_Event);
    hr.name.field.maxchars=22;
    HR_Action(&hr.menu,&hr.add,HR_ADD,362,390,124,29,ingame?"ADD BOT":"+ ADD BOT",HR_Event);
    HR_Action(&hr.menu,&hr.back,HR_BACK,494,390,78,29,"BACK",HR_Event);
    if(!hr.numModels) {hr.model.generic.flags|=QMF_GRAYED;hr.add.generic.flags|=QMF_GRAYED;}
    if(!hr.total) {
        hr.model.generic.flags|=QMF_GRAYED;hr.add.generic.flags|=QMF_GRAYED;
        hr.skill.generic.flags|=QMF_GRAYED;hr.type.generic.flags|=QMF_GRAYED;hr.team.generic.flags|=QMF_GRAYED;
        hr.name.generic.flags|=QMF_GRAYED;
    }
    if(ingame) {hr.state[0]=1;trap_Cvar_Set("ui_headBotStatus","");}
    if(ASC_ModeTeamCount(hr.mode,hr.powerTeams)==1&&(hr.mode!=7||hr.ingame))hr.team.generic.flags|=QMF_GRAYED;
    HR_Refresh();UI_PushMenu(&hr.menu);
}

void UI_HeadBotsMenu(qboolean ingame){UI_HeadBotsMenuWithDifficulty(ingame,NULL);}
