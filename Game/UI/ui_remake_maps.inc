/* Map gallery, favourites and a shared, staged rotation selection. */
static struct {menufield_s search;menuaction_s filter,star,rotation;int source[MAX_ARENAS],count;char query[64];qboolean favorites;} mrMaps;
#define MR_MAP_SLIDE_MS 240
#define MR_MAP_LEFT 60
#define MR_MAP_RIGHT 404
static struct {
 int direction,start,previousPage,previousSelection;
 qhandle_t previews[MAX_ARENAS];
} mrMapCarousel;
static char mrRotation[128][MAX_QPATH];static int mrRotationCount;static qboolean mrRotationLoaded;
static menuaction_s mrMapMode;
#define MR_MODE_COUNT 7
static struct {
 menuframework_s menu;
 menuaction_s cards[3], back;
 int selected, slideStart, direction;
 qhandle_t art;
} mrModePicker;
static qboolean MR_MapSafe(const char *name) {
	const char *p;if(!name[0] || strlen(name)>=MAX_QPATH)return qfalse;
	for(p=name;*p;p++)if(!((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='_'||*p=='-'))return qfalse;
	return qtrue;
}
static int MR_RotationIndex(const char *map) {int i;for(i=0;i<mrRotationCount;i++)if(!Q_stricmp(map,mrRotation[i]))return i;return -1;}
static void MR_RotationLoad(void) {
	int chunk;char text[MAX_CVAR_VALUE_STRING],*p,*token;
	if(mrRotationLoaded)return;mrRotationCount=0;mrRotationLoaded=qtrue;
	for(chunk=0;chunk<4;chunk++) {
		trap_Cvar_VariableStringBuffer(chunk?va("g_ascendantRotationMaps%d",chunk+1):"g_ascendantRotationMaps",text,sizeof(text));p=text;
		while((token=COM_Parse(&p))[0] && mrRotationCount<128)if(MR_MapSafe(token)&&MR_RotationIndex(token)<0)Q_strncpyz(mrRotation[mrRotationCount++],token,MAX_QPATH);
	}
}
static qboolean MR_RotationToggle(const char *map) {
	int i=MR_RotationIndex(map),j;
	if(i>=0){for(j=i;j<mrRotationCount-1;j++)Q_strncpyz(mrRotation[j],mrRotation[j+1],MAX_QPATH);mrRotationCount--;return qtrue;}
	if(mrRotationCount>=128 || !MR_MapSafe(map))return qfalse;
	Q_strncpyz(mrRotation[mrRotationCount++],map,MAX_QPATH);return qtrue;
}
static qboolean MR_MapFavorite(const char *map) {
	char list[MAX_CVAR_VALUE_STRING],*p,*token;trap_Cvar_VariableStringBuffer("ui_mrMapFavorites",list,sizeof(list));p=list;
	while((token=COM_Parse(&p))[0])if(!Q_stricmp(token,map))return qtrue;return qfalse;
}
static void MR_MapFavoriteToggle(const char *map) {
	char list[MAX_CVAR_VALUE_STRING],result[MAX_CVAR_VALUE_STRING],*p,*token;qboolean had=qfalse;
	trap_Cvar_VariableStringBuffer("ui_mrMapFavorites",list,sizeof(list));p=list;result[0]=0;
	while((token=COM_Parse(&p))[0]){if(!Q_stricmp(map,token)){had=qtrue;continue;}if(strlen(result)+strlen(token)+2<sizeof(result)){Q_strcat(result,sizeof(result),token);Q_strcat(result,sizeof(result)," ");}}
	if(!had && strlen(result)+strlen(map)+2<sizeof(result)){Q_strcat(result,sizeof(result),map);Q_strcat(result,sizeof(result)," ");}
	trap_Cvar_Set("ui_mrMapFavorites",result);
}
static void MR_MapFilter(void) {
	int i;const char *info;
	s_startserver.nummaps=0;
	for(i=0;i<mrMaps.count;i++){info=UI_GetArenaInfoByNumber(mrMaps.source[i]);
		if(!MR_Contains(Info_ValueForKey(info,"map"),mrMaps.search.field.buffer)&&!MR_Contains(Info_ValueForKey(info,"longname"),mrMaps.search.field.buffer))continue;
		if(mrMaps.favorites&&!MR_MapFavorite(Info_ValueForKey(info,"map")))continue;
		s_startserver.maplist[s_startserver.nummaps++]=mrMaps.source[i];}
	mrMapCarousel.direction=0;
	s_startserver.page=s_startserver.currentmap=0;s_startserver.maxpages=(s_startserver.nummaps+5)/6;StartServer_Update();
}
static void MR_MapSource(void) {
	StartServer_GametypeEvent(NULL,QM_ACTIVATED);
	mrMaps.count=s_startserver.nummaps;memcpy(mrMaps.source,s_startserver.maplist,mrMaps.count*sizeof(int));MR_MapFilter();
}
static void MR_MapEvent(void *ptr,int event) {
	int id=((menucommon_s *)ptr)->id;const char *name;
	if(event!=QM_ACTIVATED)return;
	if(id==90){mrMaps.favorites=!mrMaps.favorites;MR_MapFilter();return;}
	if(!s_startserver.nummaps || MR_MapSliding())return;
	name=Info_ValueForKey(UI_GetArenaInfoByNumber(s_startserver.maplist[s_startserver.currentmap]),"map");
	if(id==91)MR_MapFavoriteToggle(name);else if(id==92)MR_RotationToggle(name);
}
static void MR_MapModeEvent(void *ptr,int event){if(event==QM_ACTIVATED)MR_MapSource();}
static const char *mrModeDescriptions[MR_MODE_COUNT] = {
 "Fight freely and score knockouts. Return to the fight after a defeat.",
 "Fight in teams and win rounds to take the match.",
 "Fight alone. The last fighter standing wins.",
 "Fight in pairs. The last duo standing wins.",
 "Win by exhausting the opposing team's shared lives.",
 "Advance through the bracket by winning one-on-one matches.",
 "Fight as a team on a floating arena. Knock rivals out of the ring."
};

static int MR_ModeAtOffset(int offset) {
 return (mrModePicker.selected+offset+MR_MODE_COUNT)%MR_MODE_COUNT;
}

static void MR_ModeArt(float x,float y,float w,float h,int mode) {
 float u=(mode%2)*.5f+.25f,v=(mode/2)*.25f+.125f;
 float halfU,halfV;
 UI_AdjustFrom640(&x,&y,&w,&h);
 trap_R_SetColor(NULL);
 halfU=Com_Clamp(0,.248f,.123f*w/h);
 halfV=Com_Clamp(0,.123f,.248f*h/w);
 if (mode==MR_MODE_COUNT-1) v-=.123f-halfV;
 trap_R_DrawStretchPic(x,y,w,h,u-halfU,v-halfV,u+halfU,v+halfV,mrModePicker.art);
}

static void MR_ModeChevron(float x,float y,int direction,const float *color) {
 int i;
 for (i=0;i<5;i++) {
  UI_FillRect(x-i,y+i*direction,2,2,color);
  UI_FillRect(x+i,y+i*direction,2,2,color);
 }
}

static void MR_ModeCard(void *ptr) {
 menucommon_s *item=ptr;
 int offset=item->id-1,mode=MR_ModeAtOffset(offset);
 float y=item->top, w=item->right-item->left, h=item->bottom-item->top;
 float slide=Com_Clamp(0,1,(uis.realtime-mrModePicker.slideStart)/180.0f);
 qboolean focus=Menu_ItemAtCursor(&mrModePicker.menu)==item;
 if (mrModePicker.direction) y+=12*mrModePicker.direction*(1-slide)*(1-slide);
 if (offset==0) {
  MR_Slate(item->left,y,w,h,qtrue);
  MR_ModeArt(item->left+8,y+9,w-16,128,mode);
  UI_FillRect(item->left+10,y+140,w-20,.8f,mrGold);
  MR_Text(item->left+14,y+147,w-28,gametype_items[mode],.36f,mrGold);
 } else {
  MR_Slate(item->left,y,w,h,focus);
  MR_ModeArt(item->left+11,y+6,66,33,mode);
  MR_Text(item->left+87,y+14,w-117,gametype_items[mode],.30f,focus?mrInk:mrCyan);
  MR_ModeChevron(item->right-17,y+h*.5f+offset*2,-offset,focus?mrGold:mrCyan);
 }
}

static void MR_ModeDescription(const char *text) {
 char line[192];
 int y=181;
 while (*text && y<254) {
  int n=0,lastSpace=0;
  while (text[n] && n<(int)sizeof(line)-1) {
   line[n]=text[n];
   if (text[n]==' ') lastSpace=n;
   line[++n]='\0';
   if (UI_ProportionalStringWidth(line)*.33f>165) {
    if (lastSpace) n=lastSpace;
    break;
   }
  }
  line[n]='\0';
  MR_Text(384,y,165,line,.33f,mrInk);
  text+=n;
  while (*text==' ') ++text;
  y+=16;
 }
}

static void MR_ModeDraw(void) {
 int mode=mrModePicker.selected;
 SF_Background("SELECT MODE");
 MR_Slate(44,82,552,359,qfalse);
 MR_Slate(366,114,202,244,qfalse);
 MR_Text(384,137,165,gametype_items[mode],.43f,mrInk);
 UI_FillRect(384,164,165,.7f,mrCyan);
 MR_ModeDescription(UI_SettingsText(mrModeDescriptions[mode]));
 MR_Text(384,279,165,va("%d / %d",mode+1,MR_MODE_COUNT),.32f,mrCyan);
 Menu_Draw(&mrModePicker.menu);
}

static void MR_ModeShift(int direction) {
 mrModePicker.selected=MR_ModeAtOffset(direction);
 mrModePicker.slideStart=uis.realtime;
 mrModePicker.direction=direction;
 Menu_SetCursorToItem(&mrModePicker.menu,&mrModePicker.cards[1]);
}

static void MR_ModeBack(void) {
 if (s_startserver.gametype.curvalue!=mrModePicker.selected) {
  s_startserver.gametype.curvalue=mrModePicker.selected;
  MR_MapSource();
 }
 UI_PopMenu();
}

static sfxHandle_t MR_ModeKey(int key) {
 if (key==K_ESCAPE || key==K_MOUSE2 || key==K_JOY2) {
  MR_ModeBack();
  return menu_null_sound;
 }
 if (key==K_UPARROW || key==K_KP_UPARROW || key==K_JOY29 || key==K_MWHEELUP) {
  MR_ModeShift(-1);
  return menu_move_sound;
 }
 if (key==K_DOWNARROW || key==K_KP_DOWNARROW || key==K_JOY31 || key==K_MWHEELDOWN) {
  MR_ModeShift(1);
  return menu_move_sound;
 }
 return Menu_DefaultKey(&mrModePicker.menu,key);
}

static void MR_ModeChoose(void *ptr,int event) {
 int id=((menucommon_s *)ptr)->id;
 if (event!=QM_ACTIVATED) return;
 if (id==0 || id==2) {
  MR_ModeShift(id-1);
  return;
 }
 if (id==10) MR_ModeBack();
}

static void MR_ModeOpen(void *ptr,int event) {
 static const int tops[3]={106,158,345}, heights[3]={45,180,45};
 int i;
 if (event!=QM_ACTIVATED) return;
 memset(&mrModePicker,0,sizeof(mrModePicker));
 mrModePicker.selected=(int)Com_Clamp(0,MR_MODE_COUNT-1,s_startserver.gametype.curvalue);
 mrModePicker.art=trap_R_RegisterShaderNoMip("interface/ascendant/mode_carousel_atlas.png");
 mrModePicker.menu.fullscreen=qtrue;
 mrModePicker.menu.wrapAround=qtrue;
 mrModePicker.menu.draw=MR_ModeDraw;
 mrModePicker.menu.key=MR_ModeKey;
 for (i=0;i<3;i++) {
  menucommon_s *card=&mrModePicker.cards[i].generic;
  SF_Button(card,72,tops[i],282,heights[i],"");
  card->id=i;
  if (i!=1) card->callback=MR_ModeChoose;
  card->ownerdraw=MR_ModeCard;
  Menu_AddItem(&mrModePicker.menu,&mrModePicker.cards[i]);
 }
 SF_Button(&mrModePicker.back.generic,376,397,180,26,"BACK");
 mrModePicker.back.generic.id=10;
 mrModePicker.back.generic.callback=MR_ModeChoose;
 Menu_AddItem(&mrModePicker.menu,&mrModePicker.back);
 UI_PushMenu(&mrModePicker.menu);
 Menu_SetCursorToItem(&mrModePicker.menu,&mrModePicker.cards[1]);
}
static void MR_ModeControl(void *ptr){
 menucommon_s *item=(menucommon_s*)ptr;
 SF_ButtonFace(item,qfalse);
 SF_Text(item->left+11,item->top+8,79,UI_SettingsText("Game Type"),.24f,mrCyan);
 SF_Text(item->left+96,item->top+7,item->right-item->left-122,
         gametype_items[s_startserver.gametype.curvalue],.30f,mrInk);
 SF_Icon(item->right-21,item->top+6,12,"chevron",mrGold);
}
static void MR_EmptyDraw(void *ptr){}
static void MR_MapSearchDraw(void *ptr) {
	SF_Art(60,140,220,26,Menu_ItemAtCursor(&s_startserver.menu)==ptr?"selected":"input",NULL);SF_Icon(67,148,12,"search",mrInk);SF_Text(83,148,189,mrMaps.search.field.buffer[0]?mrMaps.search.field.buffer:UI_SettingsText("Search arena..."),.28f,mrInk);
}
static qboolean MR_MapSearchKey(int key) {
	if(MR_WantsPadEditor() && Menu_ItemAtCursor(&s_startserver.menu)==&mrMaps.search && (key==K_ENTER||key==K_JOY1)){MR_EditOpen(mrMaps.search.field.buffer,sizeof(mrMaps.search.field.buffer),qfalse);return qtrue;}return qfalse;
}
static qboolean MR_MapSliding(void) {
 return mrMapCarousel.direction && (mrMapCarousel.start<0 || uis.realtime-mrMapCarousel.start<MR_MAP_SLIDE_MS);
}

static qboolean MR_MapPage(int direction,int focusSlot) {
 int slot;
 if(s_startserver.maxpages<2 || MR_MapSliding())return qfalse;
 mrMapCarousel.previousPage=s_startserver.page;
 mrMapCarousel.previousSelection=s_startserver.currentmap;
 mrMapCarousel.direction=direction;
 mrMapCarousel.start=-1;
 s_startserver.page=(s_startserver.page+direction+s_startserver.maxpages)%s_startserver.maxpages;
 slot=s_startserver.page*MAX_MAPSPERPAGE;
 if(focusSlot>0)slot+=focusSlot;
 if(slot>=s_startserver.nummaps)slot=s_startserver.nummaps-1;
 s_startserver.currentmap=slot;
 StartServer_Update();
 if(focusSlot>=0)
  Menu_SetCursorToItem(&s_startserver.menu,&s_startserver.mapbuttons[slot%MAX_MAPSPERPAGE]);
 return qtrue;
}

static void MR_MapQuad(float x,float y,float w,float h,qhandle_t shader) {
 SF_ClipQuad(x,y,w,h,0,0,1,1,shader,MR_MAP_LEFT,MR_MAP_RIGHT);
}

static void MR_MapDrawPage(int page,int selected,float offset,qboolean current) {
 int slot,n,arena;
 float x,y;
 char path[MAX_QPATH+16];
 const char *name;
 qboolean focus;
 qhandle_t panel=trap_R_RegisterShaderNoMip("interface/ascendant/server-flow-v2/panel.png");
 qhandle_t highlight=trap_R_RegisterShaderNoMip("interface/ascendant/server-flow-v2/card-selected.png");
 qhandle_t check=trap_R_RegisterShaderNoMip("interface/ascendant/server-flow-v2/icon-check.png");
 for(slot=0;slot<MAX_MAPSPERPAGE;slot++){
  n=page*MAX_MAPSPERPAGE+slot;
  if(n>=s_startserver.nummaps)break;
  x=62+(slot%3)*116+offset;
  y=180+(slot/3)*108;
  if(x-2>=MR_MAP_RIGHT || x+110<=MR_MAP_LEFT)continue;
  arena=s_startserver.maplist[n];
  name=Info_ValueForKey(UI_GetArenaInfoByNumber(arena),"map");
  if(!mrMapCarousel.previews[arena]){
   UI_MapPreviewPath(name,"",path,sizeof(path));
   mrMapCarousel.previews[arena]=trap_R_RegisterShaderNoMip(path);
   if(!mrMapCarousel.previews[arena])
    mrMapCarousel.previews[arena]=trap_R_RegisterShaderNoMip(GAMESERVER_UNKNOWNMAP);
  }
  focus=current && Menu_ItemAtCursor(&s_startserver.menu)==&s_startserver.mapbuttons[slot];
  MR_MapQuad(x-2,y-2,112,104,n==selected||focus?highlight:panel);
  MR_MapQuad(x,y,108,74,mrMapCarousel.previews[arena]);
  SF_ClipText(x+5,y+83,101,name,.32f,focus?mrGold:mrInk,MR_MAP_LEFT,MR_MAP_RIGHT);
  if(n==selected){
   trap_R_SetColor(sfGreen);
   MR_MapQuad(x+5,y+5,13*uis.scaleY/uis.scaleX,13,check);
   trap_R_SetColor(NULL);
  }
 }
}

static void MR_MapDrawCarousel(void) {
 float distance,progress;
 if(!MR_MapSliding()){
  MR_MapDrawPage(s_startserver.page,s_startserver.currentmap,0,qtrue);
  return;
 }
 if(mrMapCarousel.start<0)mrMapCarousel.start=uis.realtime;
 progress=(float)(uis.realtime-mrMapCarousel.start)/MR_MAP_SLIDE_MS;
 progress=progress*progress*(3-2*progress);
 distance=mrMapCarousel.direction*348;
 MR_MapDrawPage(mrMapCarousel.previousPage,mrMapCarousel.previousSelection,-distance*progress,qfalse);
 MR_MapDrawPage(s_startserver.page,s_startserver.currentmap,distance*(1-progress),qtrue);
}
static void SF_MapStar(void *ptr){menucommon_s *item=ptr;if(Menu_ItemAtCursor(&s_startserver.menu)==ptr)UI_DrawRect(item->left,item->top,18,18,mrGold);SF_Icon(item->left+2,item->top+3,13,"star",mrGold);}
static void MR_MapDraw(void) {
 const char *info,*name;char pic[MAX_QPATH+16];
 if(strcmp(mrMaps.query,mrMaps.search.field.buffer)){Q_strncpyz(mrMaps.query,mrMaps.search.field.buffer,sizeof(mrMaps.query));MR_MapFilter();}
 SF_Background("CREATE MATCH");SF_Steps(1);SF_Panel(48,130,544,292,qfalse);SF_Line(414,141,166);
 s_startserver.next.generic.flags&=~QMF_GRAYED;if(!s_startserver.nummaps)s_startserver.next.generic.flags|=QMF_GRAYED;
 mrMaps.filter.generic.name=UI_SettingsText(mrMaps.favorites?"Favorites only":"All maps");
 if(s_startserver.maxpages>1){
  s_startserver.prevpage.generic.flags&=~(QMF_HIDDEN|QMF_INACTIVE);
  s_startserver.nextpage.generic.flags&=~(QMF_HIDDEN|QMF_INACTIVE);
 }else{
  s_startserver.prevpage.generic.flags|=QMF_HIDDEN|QMF_INACTIVE;
  s_startserver.nextpage.generic.flags|=QMF_HIDDEN|QMF_INACTIVE;
 }
 Menu_Draw(&s_startserver.menu);
 MR_MapDrawCarousel();
 if(s_startserver.maxpages>1)SF_Text(220,400,90,va("%d / %d",s_startserver.page+1,s_startserver.maxpages?s_startserver.maxpages:1),.30f,mrCyan);
 if(!s_startserver.nummaps){SF_Text(60,260,340,UI_SettingsText("NO MAPS FOUND"),.4f,mrInk);return;}
 info=UI_GetArenaInfoByNumber(s_startserver.maplist[s_startserver.currentmap]);name=Info_ValueForKey(info,"map");UI_MapPreviewPath(name,"",pic,sizeof(pic));
 SF_Text(420,143,156,UI_SettingsText("SELECTED ARENA"),.25f,mrCyan);
 UI_DrawHandlePic(420,166,160,103,trap_R_RegisterShaderNoMip(pic));
 SF_Text(420,279,160,name,.47f,mrInk);
 SF_Line(420,337,160);
 if(MR_PadFamily()) {
  const char *button=MR_PadFamily()==2?"OPTIONS":"START";
  UI_DrawRect(420,350,43,16,mrCyan);
  SF_Text(424,354,35,button,.24f,mrInk);
  SF_Text(469,354,111,UI_SettingsText("CONTINUE"),.28f,mrCyan);
 }
}
static void MR_MapsInit(void) {
	int i,x,y;menucommon_s *hidden[]={&s_startserver.arrows.generic,&s_startserver.item_null.generic,&s_startserver.mapname.generic};
	memset(&mrMaps,0,sizeof(mrMaps));memset(&mrMapCarousel,0,sizeof(mrMapCarousel));MR_RotationLoad();trap_Cvar_Register(NULL,"ui_mrMapFavorites","",CVAR_ARCHIVE);
	for(i=0;i<3;i++)hidden[i]->flags|=QMF_HIDDEN|QMF_INACTIVE;
	s_startserver.menu.draw=MR_MapDraw;
	for(i=0;i<6;i++){x=62+(i%3)*116;y=180+(i/3)*108;
		s_startserver.mappics[i].generic.x=x;s_startserver.mappics[i].generic.y=y;s_startserver.mappics[i].width=108;s_startserver.mappics[i].height=74;s_startserver.mappics[i].generic.ownerdraw=MR_EmptyDraw;
		s_startserver.mapbuttons[i].generic.x=s_startserver.mapbuttons[i].generic.left=x-2;s_startserver.mapbuttons[i].generic.y=s_startserver.mapbuttons[i].generic.top=y-2;
		s_startserver.mapbuttons[i].generic.right=x+110;s_startserver.mapbuttons[i].generic.bottom=y+102;s_startserver.mapbuttons[i].generic.ownerdraw=MR_EmptyDraw;}
	s_startserver.gametype.generic.flags|=QMF_HIDDEN|QMF_INACTIVE;
	SF_Button(&mrMapMode.generic,60,103,246,25,"");mrMapMode.generic.id=93;mrMapMode.generic.callback=MR_ModeOpen;mrMapMode.generic.ownerdraw=MR_ModeControl;Menu_AddItem(&s_startserver.menu,&mrMapMode);
	SF_Button(&s_startserver.back.generic,22,410,84,25,"BACK");SF_Button(&s_startserver.next.generic,420,379,160,30,"CONTINUE");
	SF_Button(&s_startserver.prevpage.generic,184,395,22,22,"<");SF_Button(&s_startserver.nextpage.generic,300,395,22,22,">");
	SF_Button(&mrMaps.filter.generic,292,140,112,26,"Favorites");mrMaps.filter.generic.id=90;mrMaps.filter.generic.callback=MR_MapEvent;Menu_AddItem(&s_startserver.menu,&mrMaps.filter);
	SF_Button(&mrMaps.star.generic,562,144,18,18,"*");mrMaps.star.generic.ownerdraw=SF_MapStar;mrMaps.star.generic.id=91;mrMaps.star.generic.callback=MR_MapEvent;Menu_AddItem(&s_startserver.menu,&mrMaps.star);
	SF_Button(&mrMaps.rotation.generic,440,377,172,23,"ADD / REMOVE ROTATION");mrMaps.rotation.generic.flags|=QMF_HIDDEN|QMF_INACTIVE;mrMaps.rotation.generic.id=92;mrMaps.rotation.generic.callback=MR_MapEvent;Menu_AddItem(&s_startserver.menu,&mrMaps.rotation);
	mrMaps.search.generic.type=MTYPE_FIELD;mrMaps.search.generic.flags=QMF_NODEFAULTINIT;mrMaps.search.generic.x=83;mrMaps.search.generic.y=148;mrMaps.search.generic.left=60;mrMaps.search.generic.right=280;mrMaps.search.generic.top=140;mrMaps.search.generic.bottom=166;
	mrMaps.search.generic.ownerdraw=MR_MapSearchDraw;mrMaps.search.field.widthInChars=25;mrMaps.search.field.maxchars=32;Menu_AddItem(&s_startserver.menu,&mrMaps.search);
	mrMaps.count=s_startserver.nummaps;memcpy(mrMaps.source,s_startserver.maplist,mrMaps.count*sizeof(int));
}
