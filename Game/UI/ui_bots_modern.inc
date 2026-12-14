/* Presentation only: existing population, difficulty and admin commands remain authoritative. */
static void AB_Card(void *ptr){
 menucommon_s *g=ptr;const char *label=g->name,*value="";int selected=g->parent->cursor==g->menuPosition;
 float x=g->left,y=g->top,w=g->right-x;vec4_t dim={.35f,.42f,.5f,1};
 if(g->type==MTYPE_PTEXT)label=((menutext_s *)ptr)->string;
 if(g->type==MTYPE_FIELD)value=((menufield_s *)ptr)->field.buffer;
 if(g->type==MTYPE_SPINCONTROL){menulist_s *l=ptr;if(l->itemnames&&l->curvalue>=0&&l->curvalue<l->numitems)value=l->itemnames[l->curvalue];}
 MR_Slate(x,y,w,g->bottom-y,selected);
 MR_Text(x+9,y+(g->type==MTYPE_PTEXT?(g->bottom-y-11)/2:3),w-18,label?label:"",g->type==MTYPE_PTEXT?.29f:.20f,(g->flags&QMF_GRAYED)?dim:g->type==MTYPE_PTEXT?mrInk:mrCyan);
 if(g->type==MTYPE_FIELD||g->type==MTYPE_SPINCONTROL)MR_Text(x+9,y+15,w-30,value,.27f,(g->flags&QMF_GRAYED)?dim:mrInk);
 if(g->type==MTYPE_SPINCONTROL&&!(g->flags&QMF_GRAYED))MR_Text(x+w-20,y+12,13,"<>",.23f,mrGold);
}
static void AB_Box(menucommon_s *g,int x,int y,int w,int h){g->x=g->left=x;g->y=g->top=y;g->right=x+w;g->bottom=y+h;g->ownerdraw=AB_Card;}
static sfxHandle_t AB_Key(int key){
 menuframework_s *m=&s_ascendantBots.menu;menucommon_s *g=Menu_ItemAtCursor(m);
 if(MR_WantsPadEditor()&&g==&s_ascendantBots.name.generic&&key==K_ENTER){MR_EditOpen(s_ascendantBots.name.field.buffer,32,qfalse);return menu_move_sound;}
 if(g&&g->type==MTYPE_SPINCONTROL&&(key==K_LEFTARROW||key==K_RIGHTARROW))return Menu_DefaultKey(m,key);
 if(MR_Navigate(m,key))return menu_move_sound;
 return Menu_DefaultKey(m,key);
}
static sfxHandle_t AB_ManagerKey(int key){
 menucommon_s *g=Menu_ItemAtCursor(&s_ascendantBotManager.menu);
 if(g&&g->type==MTYPE_SPINCONTROL&&(key==K_LEFTARROW||key==K_RIGHTARROW))return Menu_DefaultKey(&s_ascendantBotManager.menu,key);
 if(MR_Navigate(&s_ascendantBotManager.menu,key))return menu_move_sound;
 return Menu_DefaultKey(&s_ascendantBotManager.menu,key);
}
static void AscendantBots_ModernLayout(qboolean manager){
 int i,row=0,actions=0;menuframework_s *m=manager?&s_ascendantBotManager.menu:&s_ascendantBots.menu;
 for(i=0;i<m->nitems;i++){
  menucommon_s *g=m->items[i];
  if(g->type==MTYPE_BITMAP||g->type==MTYPE_BTEXT){g->flags|=QMF_HIDDEN|QMF_INACTIVE;continue;}
  if(manager){
   if(g->type==MTYPE_SPINCONTROL)AB_Box(g,193,182,254,34);
   else {AB_Box(g,193+(actions%2)*132,252+(actions/2)*39,122,30);actions++;}
  }else if(g->type==MTYPE_FIELD||g->type==MTYPE_SPINCONTROL){AB_Box(g,272,158+row*34,212,30);row++;}
  else {
   if(actions<3)AB_Box(g,150+actions*113,314,108,29);
   else AB_Box(g,150+(actions-3)*170,349,164,26);
   actions++;
  }
 }
 m->key=manager?AB_ManagerKey:AB_Key;
 if(!manager&&!s_ascendantBots.name.field.buffer[0])AscendantBots_ModelName(s_ascendantBots.selectedModel,s_ascendantBots.name.field.buffer,sizeof(s_ascendantBots.name.field.buffer));
}
static void AB_Backdrop(const char *title, qboolean manager){
 vec4_t shade={0,.015f,.035f,.24f};
 int x=manager?178:135, y=manager?125:98, w=manager?284:370;
 UI_FillScreen(shade);
 UI_BeginPanelEntrance();
 MR_Slate(x,y,w,manager?211:291,qfalse);
 MR_Text(x+15,y+14,w-30,UI_SettingsText(title),.46f,mrInk);
 UI_FillRect(x+15,y+35,w-30,.7f,mrCyan);
 UI_FillRect(x+15,y+35,45,1.2f,mrGold);
}
static void AscendantBots_ModernDraw(void){
 int n,bots;char counter[128];
 AscendantBots_SelectInitialModel();AB_Backdrop("ASCENDANT BOTS",qfalse);
 AscendantBots_ServerPopulation(&bots,NULL,NULL);
 Com_sprintf(counter,sizeof(counter),UI_SettingsText("BOTS: %d   ADDED / ANADIDOS: %d"),bots,s_ascendantBots.addedCount);
 MR_Text(150,140,330,counter,.25f,mrCyan);
 n=s_ascendantBots.selectedModel;if(n<0||n>=ascendantBotModelCount)n=0;
 if(ascendantBotModelCount&&ascendantBotModelShaders[n]){UI_SetColor(NULL);UI_DrawHandlePic(155,160,105,111,ascendantBotModelShaders[n]);}
 MR_Text(155,276,105,ascendantBotModelCount?ascendantBotModelLabels[n]:UI_SettingsText("NO INSTALLED MODELS WERE FOUND"),.25f,mrInk);
 Menu_Draw(&s_ascendantBots.menu);
 if(s_ascendantBots.status[0])MR_Text(150,296,334,UI_SettingsText(s_ascendantBots.status),.24f,mrGold);
}
static void AscendantBots_ModernManagerDraw(void){
 AB_Backdrop("MANAGE BOTS",qtrue);
 MR_Text(193,167,254,va("%d %s",ascendantConnectedBotCount,UI_SettingsText("BOTS")),.3f,mrCyan);
 Menu_Draw(&s_ascendantBotManager.menu);
 if(s_ascendantBotManager.status[0])MR_Text(193,229,254,UI_SettingsText(s_ascendantBotManager.status),.27f,mrGold);
}
