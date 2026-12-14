/* Admin drafts share the existing preview assets and editor. Selection never
 * sends a server command until Apply is activated in the parent panel. */
static struct {
 menuframework_s menu;
 menuaction_s items[12];
 int count,page,indices[MAX_ARENAS],used;
 qboolean modes;
 char search[64];
 qhandle_t previews[MAX_ARENAS];
} saPicker;
static void SA_PickerBuild(void);
static void SA_PickerFilter(void) {
 int i;char name[64],query[64];
 Q_strncpyz(query,saPicker.search,sizeof(query));Q_strlwr(query);
 saPicker.count=0;saPicker.page=0;
 for(i=0;i<sa.count;i++) {
  if(!ASC_ModeMapAllowed(sa.mode,sa.maps[i]))continue;
  Q_strncpyz(name,sa.maps[i],sizeof(name));Q_strlwr(name);
  if(query[0]&&!strstr(name,query))continue;
  saPicker.indices[saPicker.count++]=i;
 }
 SA_PickerBuild();
}
static void SA_PickerEvent(void *ptr,int event) {
 int id=((menucommon_s*)ptr)->id;
 if(event!=QM_ACTIVATED)return;
 if(id==99){UI_PopMenu();return;}
 if(id==90){MR_EditOpenWithApply(saPicker.search,sizeof(saPicker.search),SA_PickerFilter);return;}
 if(id==91||id==92){saPicker.page+=id==91?-1:1;SA_PickerBuild();return;}
 if(saPicker.modes)SA_ModeSet(id);
 else sa.map=saPicker.indices[saPicker.page*6+id];
 UI_PopMenu();
}
static void SA_PickerItem(void *ptr) {
 menucommon_s *g=ptr;int id=g->id,index;char path[MAX_QPATH+32];
 qboolean focus=Menu_ItemAtCursor(g->parent)==ptr;
 const char *label=g->name;
 MR_Slate(g->left,g->top,g->right-g->left,g->bottom-g->top,focus);
 if(id<8 && saPicker.modes)label=saModes[id];
 else if(id<6){
  index=saPicker.indices[saPicker.page*6+id];
  if(!saPicker.previews[index]){
   UI_MapPreviewPath(sa.maps[index],"",path,sizeof(path));
   saPicker.previews[index]=trap_R_RegisterShaderNoMip(path);
   if(!saPicker.previews[index])saPicker.previews[index]=trap_R_RegisterShaderNoMip("menu/art/unknownmap");
  }
  UI_SetColor(NULL);UI_DrawHandlePic(g->left+5,g->top+5,g->right-g->left-10,72,saPicker.previews[index]);
  MR_Text(g->left+9,g->top+82,g->right-g->left-18,sa.maps[index],.3f,index==sa.map?mrGold:mrInk);
  return;
 }else if(id==90)label=saPicker.search[0]?saPicker.search:"Search arena...";
 MR_Text(g->left+10,g->top+9,g->right-g->left-20,UI_SettingsText(label),.3f,focus?mrCyan:mrInk);
}
static void SA_PickerAdd(int id,int x,int y,int w,int h,const char *label){
 menuaction_s *item=&saPicker.items[saPicker.used++];
 SF_Button(&item->generic,x,y,w,h,label);item->generic.name=label;
 item->generic.id=id;item->generic.callback=SA_PickerEvent;item->generic.ownerdraw=SA_PickerItem;
 Menu_AddItem(&saPicker.menu,item);
}
static void SA_PickerBuild(void){
 int i;
 saPicker.used=saPicker.menu.nitems=saPicker.menu.cursor=0;
 if(saPicker.modes){
  for(i=0;i<8;i++)SA_PickerAdd(i,78+(i%2)*246,150+(i/2)*54,238,42,saModes[i]);
 }else{
  SA_PickerAdd(90,78,122,484,30,"Search arena...");
  for(i=0;i<6&&saPicker.page*6+i<saPicker.count;i++)SA_PickerAdd(i,78+(i%3)*164,166+(i/3)*109,156,100,"");
  if(saPicker.page>0)SA_PickerAdd(91,78,393,120,28,"PREVIOUS");
  if((saPicker.page+1)*6<saPicker.count)SA_PickerAdd(92,208,393,120,28,"NEXT");
 }
 SA_PickerAdd(99,442,393,120,28,"BACK");
}
static sfxHandle_t SA_PickerKey(int key){
 if(MR_Navigate(&saPicker.menu,key))return menu_move_sound;
 return Menu_DefaultKey(&saPicker.menu,key);
}
static void SA_PickerDraw(void){
 vec4_t shade={0,.015f,.035f,.55f};
 UI_FillScreen(shade);MR_Slate(60,66,520,370,qfalse);
 MR_Text(78,85,484,UI_SettingsText(saPicker.modes?"Game Type":"Map"),.55f,mrInk);
 if(!saPicker.modes && saPicker.count)MR_Text(350,401,76,va("%d / %d",saPicker.page+1,(saPicker.count+5)/6),.28f,mrCyan);
 if(!saPicker.modes && !saPicker.count)MR_Text(78,200,484,UI_SettingsText("NO MAPS FOUND"),.4f,mrInk);
 Menu_Draw(&saPicker.menu);
}
static void SA_PickerOpen(qboolean modes){
 memset(&saPicker,0,sizeof(saPicker));saPicker.modes=modes;
 saPicker.menu.fullscreen=qfalse;saPicker.menu.wrapAround=qtrue;
 saPicker.menu.draw=SA_PickerDraw;saPicker.menu.key=SA_PickerKey;
 SA_PickerFilter();UI_PushMenu(&saPicker.menu);
}
