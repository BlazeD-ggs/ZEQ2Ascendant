typedef struct {char name[64], iconPath[128], resolvedIcon[160];qhandle_t icon;qboolean exists, iconTried;} mrTier_t;
static struct {char model[64];mrTier_t tiers[8];int selected,count;menuaction_s cards[8];} mrStats;
static struct {menuaction_s button;char model[64],ids[32][17];int count,selected;} mrUniform;
static void MR_StatsLoad(void);
static void MR_UniformLoad(void){
 char model[64],path[128],dirs[2048],*slash,*p;int i,n;
 Q_strncpyz(model,s_playermodel.modelskin,sizeof(model));slash=strchr(model,'/');if(slash)*slash=0;
 if(!strcmp(model,mrUniform.model)){
  mrUniform.selected=0;
  if(slash && !Q_stricmpn(slash+1,"uniform_",8))
   for(i=1;i<mrUniform.count;i++)
    if(!strcmp(slash+9,mrUniform.ids[i]))mrUniform.selected=i;
  return;
 }
 mrUniform.button.generic.flags &= ~QMF_INACTIVE;
 Q_strncpyz(mrUniform.model,model,sizeof(mrUniform.model));mrUniform.count=1;mrUniform.selected=0;mrUniform.ids[0][0]=0;
 Com_sprintf(path,sizeof(path),"players/%s/uniforms",model);n=trap_FS_GetFileList(path,"/",dirs,sizeof(dirs));p=dirs;
 for(i=0;i<n&&mrUniform.count<32;i++){
  char id[32];int len;Q_strncpyz(id,p,sizeof(id));len=strlen(id);if(len&&id[len-1]=='/')id[len-1]=0;
  if(Asc_UniformId(id)){
   ascUniform_t uniform;
   int tier;
   qboolean found;
   Asc_ResolveUniform(&uniform,model,va("uniform_%s",id));
   found=uniform.linked || Asc_UniformRootFile(&uniform,"default.phys",path)
    || Asc_UniformRootFile(&uniform,"default.grfx",path);
   for(tier=1;!found && tier<=8;tier++)
    found=Asc_UniformTierFile(&uniform,tier,"default.skin",path)
     || Asc_UniformTierFile(&uniform,tier,"body.iqm",path)
     || Asc_UniformTierFile(&uniform,tier,"tier.cfg",path)
     || Asc_UniformPart(&uniform,tier,"lower",path)
     || Asc_UniformPart(&uniform,tier,"upper",path)
     || Asc_UniformPart(&uniform,tier,"head",path);
   if(found){
    Q_strncpyz(mrUniform.ids[mrUniform.count],id,17);
    if(slash&&!strcmp(slash+1,va("uniform_%s",id)))mrUniform.selected=mrUniform.count;
    mrUniform.count++;
   }
  }
  p+=strlen(p)+1;
 }
 if(mrUniform.count<2)mrUniform.button.generic.flags |= QMF_INACTIVE;
}
static void MR_UniformEvent(void *ptr,int event){
 int tier=mrStats.selected;
 if(event!=QM_ACTIVATED)return;MR_UniformLoad();if(mrUniform.count<2)return;
 mrUniform.selected=(mrUniform.selected+1)%mrUniform.count;
 Com_sprintf(s_playermodel.modelskin,sizeof(s_playermodel.modelskin),"%s/%s",mrUniform.model,mrUniform.selected?va("uniform_%s",mrUniform.ids[mrUniform.selected]):"default");
 MR_StatsLoad();
 if(tier<mrStats.count && mrStats.tiers[tier].exists)mrStats.selected=tier;
 s_playermodel.loadedPreview[0]=0;PlayerModel_UpdateModel();
}
static void MR_UniformDraw(void *ptr){
 menucommon_s *g=ptr;char id[24];MR_UniformLoad();Q_strncpyz(id,!Q_stricmp(mrUniform.model,"gokusuper")?"EMBLEM":mrUniform.selected?mrUniform.ids[mrUniform.selected]:"DEFAULT",sizeof(id));Q_strupr(id);
 MR_Slate(g->left,g->top,g->right-g->left,g->bottom-g->top,g->parent->cursor==g->menuPosition);
 MR_Text(g->left+8,g->top+8,g->right-g->left-16,va("%s: %s",UI_SettingsText("UNIFORM"),UI_SettingsText(id)),.27f,mrCyan);
}
static void MR_PlayerEmptyDraw(void *ptr){}
static void MR_PlayerPortraitFocus(void *ptr){menucommon_s *item=(menucommon_s *)ptr;if(item->parent->cursor==item->menuPosition)UI_DrawAscendantSelection(item->left,item->top,56,56,qtrue);}
static qboolean MR_TierParse(const char *path,mrTier_t *t) {
 fileHandle_t f;int n;char data[16384],*p,*token,key[64];
 n=trap_FS_FOpenFile(path,&f,FS_READ);if(n<=0||n>=sizeof(data)){if(f)trap_FS_FCloseFile(f);return qfalse;}
 trap_FS_Read(data,n,f);data[n]=0;trap_FS_FCloseFile(f);p=data;
 while((token=COM_Parse(&p))[0]){
  Q_strncpyz(key,token,sizeof(key));
  if(!Q_stricmp(key,"tierName")){token=COM_ParseExt(&p,qfalse);if(token[0]&&strcmp(token,":"))Q_strncpyz(t->name,token,sizeof(t->name));}
  else {while(*p && *p!='\n')p++;}
 }
 return qtrue;
}
static void MR_StatsLoad(void) {
 int i;char model[64],*slash,path[ASC_UNIFORM_PATH];mrTier_t defaults;ascUniform_t uniform;
 if(!strcmp(mrStats.model,s_playermodel.modelskin))return;
 Q_strncpyz(mrStats.model,s_playermodel.modelskin,sizeof(mrStats.model));mrStats.selected=mrStats.count=0;
 Q_strncpyz(model,s_playermodel.modelskin,sizeof(model));slash=strchr(model,'/');if(slash)*slash++=0;
 Asc_ResolveUniform(&uniform,model,slash?slash:"default");
 memset(&defaults,0,sizeof(defaults));Q_strncpyz(defaults.name,UI_SettingsText("Base"),sizeof(defaults.name));MR_TierParse("players/tierDefault.cfg",&defaults);
 for(i=0;i<8;i++){
  mrStats.tiers[i]=defaults;Com_sprintf(path,sizeof(path),"players/%s/tier%d/tier.cfg",uniform.character,i+1);
  mrStats.tiers[i].exists=MR_TierParse(path,&mrStats.tiers[i]);
  if(Asc_UniformTierFile(&uniform,i+1,"tier.cfg",path) && MR_TierParse(path,&mrStats.tiers[i]))
   mrStats.tiers[i].exists=qtrue;
  if(i==0)mrStats.tiers[i].exists=qtrue;
  if(mrStats.tiers[i].exists){
   mrStats.count=i+1;
   if(Asc_UniformTierFile(&uniform,i+1,"icon.png",path))
    Q_strncpyz(mrStats.tiers[i].iconPath,path,sizeof(mrStats.tiers[i].iconPath));
   else
    Com_sprintf(mrStats.tiers[i].iconPath,sizeof(mrStats.tiers[i].iconPath),"players/%s/tier%d/icon",uniform.character,i+1);
  }
 }
}
static int MR_PreviewTier(void){return !strcmp(mrStats.model,s_playermodel.modelskin)?mrStats.selected+1:1;}
static qboolean MR_SelectTier(int target) {
 if(target<0 || target>=mrStats.count || !mrStats.tiers[target].exists || target==mrStats.selected) return qfalse;
 mrStats.selected=target;
 PlayerModel_UpdateModel();
 return qtrue;
}
static void MR_TierEvent(void *ptr,int event) {
 if(event!=QM_ACTIVATED)return;
 MR_StatsLoad();
 MR_SelectTier(((menucommon_s *)ptr)->id-310);
}
static qboolean MR_IsTierCard(const menucommon_s *item) {
 return item && item->id>=310 && item->id<310+ARRAY_LEN(mrStats.cards);
}
static void MR_TierLayout(void) {
 int i,compact=mrStats.count>4;
 for(i=0;i<ARRAY_LEN(mrStats.cards);i++){
  menucommon_s *item=&mrStats.cards[i].generic;
  item->y=item->top=143+(i/2)*(compact?51:80);
  item->bottom=item->top+(compact?45:74);
  if(mrStats.tiers[i].exists) item->flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
  else item->flags |= QMF_HIDDEN|QMF_INACTIVE;
 }
}
static void MR_TierCard(void *ptr) {
 menucommon_s *item=(menucommon_s *)ptr;int i=item->id-310;mrTier_t *t;
 qhandle_t rendered;
 if(i>=mrStats.count||!mrStats.tiers[i].exists)return;t=&mrStats.tiers[i];
 rendered=Portrait_Image(s_playermodel.modelskin,i+1);
 /* The base portrait has already been requested by the carousel. Reuse
  * that handle while its capture is being repaired instead of loading a
  * second copy during the model draw. Uniforms keep their own art. */
 if(!rendered && !i && strstr(s_playermodel.modelskin,"/default") &&
    s_playermodel.selectedmodel>=0 && s_playermodel.selectedmodel<s_playermodel.nummodels &&
    s_playermodel.rosterIconTried[s_playermodel.selectedmodel])
  rendered=s_playermodel.rosterIcons[s_playermodel.selectedmodel];
 if(!rendered && !t->iconTried && PlayerModel_IconSlot()){
  if(!t->resolvedIcon[0])
   UI_PortraitPreviewPath(t->iconPath,t->resolvedIcon,sizeof(t->resolvedIcon));
  if(PlayerModel_IconReady(t->resolvedIcon)) {
   t->icon=PlayerModel_FallbackIcon(t->resolvedIcon);
   t->iconTried=qtrue;
  }
 }
 SF_Panel(item->left,item->top,item->right-item->left,item->bottom-item->top,i==mrStats.selected||item->parent->cursor==item->menuPosition);
 if(mrStats.count>4) {
  if(rendered || t->icon)UI_DrawHandlePic(item->left+6,item->top+4,38,37,rendered ? rendered : t->icon);
  SF_Text(item->left+49,item->top+15,46,va((char *)UI_SettingsText("Form %d"),i+1),.24f,i==mrStats.selected?mrGold:mrInk);
 } else {
  if(rendered || t->icon)UI_DrawHandlePic(item->left+24,item->top+4,53,46,rendered ? rendered : t->icon);
  SF_Text(item->left+8,item->top+54,87,va((char *)UI_SettingsText("Form %d"),i+1),.26f,i==mrStats.selected?mrGold:mrInk);
 }
}
static sfxHandle_t MR_PlayerTierKey(int key) {
 menucommon_s *item=Menu_ItemAtCursor(&s_playermodel.menu);
 if(key==K_JOY5 || key==K_JOY6) {
  int step=key==K_JOY5?-1:1,target;
  MR_StatsLoad();
  target=mrStats.selected;
  do { target+=step; } while(target>=0 && target<mrStats.count && !mrStats.tiers[target].exists);
  if(!MR_SelectTier(target))return menu_buzz_sound;
  if(MR_IsTierCard(item)) Menu_SetCursorToItem(&s_playermodel.menu,&mrStats.cards[target].generic);
  return menu_move_sound;
 }
 if(item&&item->id==317&&(key==K_LEFTARROW||key==K_RIGHTARROW)){
  MR_UniformLoad();if(mrUniform.count<2)return menu_buzz_sound;
  if(key==K_LEFTARROW)mrUniform.selected=(mrUniform.selected+mrUniform.count-2)%mrUniform.count;
  MR_UniformEvent(item,QM_ACTIVATED);return menu_move_sound;
 }
 return 0;
}
static qboolean MR_PlayerTierFocused(void) {
 return MR_IsTierCard(Menu_ItemAtCursor(&s_playermodel.menu));
}
static void MR_PlayerTierFocus(void) {
 menucommon_s *item=Menu_ItemAtCursor(&s_playermodel.menu);
 if (MR_IsTierCard(item)) MR_SelectTier(item->id-310);
}
static void MR_PlayerForms(void) {
 mrTier_t *tier;
 MR_StatsLoad();
 MR_TierLayout();
 tier=&mrStats.tiers[mrStats.selected];
 SF_Panel(18,92,172,245,qfalse);
 SF_Panel(392,92,230,60+((mrStats.count+1)/2)*(mrStats.count>4?51:80),qfalse);
 SF_Text(30,110,147,s_playermodel.modelname.string,.57f,mrInk);
 SF_Line(30,151,146);
 SF_Text(30,173,146,UI_SettingsText("PREVIEW FORM"),.31f,mrCyan);
 SF_Text(30,198,146,UI_SettingsText(tier->name),.45f,mrInk);
 SF_Text(30,232,146,va("%s %d / %d",UI_SettingsText("Tier"),mrStats.selected+1,mrStats.count),.31f,mrGold);
 SF_Text(404,107,206,UI_SettingsText("FORMS"),.51f,mrInk);
 SF_Line(404,134,206);
 if(s_playermodelBanning)CharacterLock_Draw(&s_playermodel.characterLock);
}
static void MR_PlayerLayout(void) {
 int i;s_playermodel.player.generic.x=189;s_playermodel.player.generic.y=66;s_playermodel.player.width=202;s_playermodel.player.height=296;
 s_playermodel.modelname.generic.flags|=QMF_HIDDEN|QMF_INACTIVE;
 if(s_playermodelBanning){s_playermodel.characterLock.generic.x=80;s_playermodel.characterLock.generic.y=290;s_playermodel.characterLock.generic.left=30;s_playermodel.characterLock.generic.right=170;s_playermodel.characterLock.generic.top=283;s_playermodel.characterLock.generic.bottom=334;s_playermodel.characterLock.generic.ownerdraw=MR_PlayerEmptyDraw;}
 for(i=0;i<8;i++){s_playermodel.pics[i].generic.y=376;s_playermodel.pics[i].width=56;s_playermodel.pics[i].height=56;s_playermodel.picbuttons[i].generic.y=360;s_playermodel.picbuttons[i].generic.top=376;s_playermodel.picbuttons[i].generic.bottom=432;s_playermodel.picbuttons[i].generic.ownerdraw=MR_PlayerPortraitFocus;}
 SF_Button(&s_playermodel.back.generic,18,437,(tournamentPickerPerson>=0||tournamentBotPicked)?151:112,25,tournamentBotPicked?"ADD TOURNAMENT BOT":tournamentPickerPerson>=0?"REGISTER FIGHTER":"BACK");
 s_playermodel.arrows.generic.flags|=QMF_HIDDEN|QMF_INACTIVE;
 SF_Button(&s_playermodel.left.generic,238,437,76,25,"PREVIOUS");SF_Button(&s_playermodel.right.generic,322,437,76,25,"NEXT");
 if(!s_playermodelBanning){mrUniform.model[0]=0;SF_Button(&mrUniform.button.generic,28,298,152,30,"UNIFORM");mrUniform.button.generic.id=317;mrUniform.button.generic.callback=MR_UniformEvent;mrUniform.button.generic.ownerdraw=MR_UniformDraw;Menu_AddItem(&s_playermodel.menu,&mrUniform.button);}
 for(i=0;i<ARRAY_LEN(mrStats.cards);i++){SF_Button(&mrStats.cards[i].generic,404+(i%2)*105,143+(i/2)*80,100,74,"");mrStats.cards[i].generic.id=310+i;mrStats.cards[i].generic.callback=MR_TierEvent;mrStats.cards[i].generic.ownerdraw=MR_TierCard;Menu_AddItem(&s_playermodel.menu,&mrStats.cards[i]);}
 MR_StatsLoad();
 MR_TierLayout();
}


