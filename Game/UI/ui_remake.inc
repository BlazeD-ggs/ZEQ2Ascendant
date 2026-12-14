/* Shared visual language for the four approved Ascendant menu concepts.
 * All text and hit boxes are live; the background contains no labels. */
vec4_t mrInk={.88f,.94f,1,1},mrCyan={.05f,.75f,1,1},mrGold={1,.70f,.20f,1};
void MR_Text(float x,float y,float width,const char *text,float scale,float *color) {
	int w=UI_ProportionalStringWidth(text);
	if(w>0 && w*scale>width)scale=width/w;
	UI_DrawProportionalStringScale(x,y,text,UI_LEFT|UI_DROPSHADOW,color,scale);
}
void MR_Panel(float x,float y,float w,float h,qboolean selected) {
	vec4_t fill={.012f,.035f,.075f,.96f},inner={.03f,.17f,.26f,.8f};
	float *edge=selected?mrGold:mrCyan;
	UI_FillRect(x,y,w,h,fill);UI_DrawRect(x,y,w,h,inner);
	UI_FillRect(x+5,y,w-10,.6f,edge);UI_FillRect(x+5,y+h-.6f,w-10,.6f,edge);
	UI_FillRect(x,y+5,.6f,h-10,edge);UI_FillRect(x+w-.6f,y+5,.6f,h-10,edge);
	UI_FillRect(x+3,y+3,9,1.2f,edge);UI_FillRect(x+w-12,y+h-4,9,1.2f,edge);
}
/* Lightweight bevels shared by pause and Setup; no baked labels. */
void MR_Slate(float x,float y,float w,float h,qboolean selected) {
 qhandle_t skin;
 /* Reuse Ascendant's textured, language-neutral frames, like the main menu. */
 if (h>70) skin=trap_R_RegisterShaderNoMip("interface/ascendant/loading_card_v2");
 else skin=trap_R_RegisterShaderNoMip(selected
  ? "interface/ascendant/pill_focus"
  : "interface/ascendant/loading_pill_v2");
 UI_SetColor(NULL);UI_DrawHandlePic(x,y,w,h,skin);
}
void MR_SettingsBackdrop(void) {
 if (uis.activemenu->fullscreen) UI_DrawBackdrop(UI_MenuBackdrop());
}

void MR_SettingsFrame(const char *heading) {
	uis.menuamount=0;
	uis.hideEarth=qtrue;
	uis.showFrame=qfalse;
	MR_SettingsBackdrop();
	UI_BeginPanelEntrance();
	MR_Slate(126,70,400,370,qfalse);
	MR_Text(143,83,365,UI_SettingsText("SETTINGS"),.65f,mrInk);
	UI_FillRect(142,108,365,.7f,mrCyan);
	UI_FillRect(142,108,42,1.3f,mrGold);
	MR_Slate(140,154,106,237,qfalse);
	MR_Text(258,153,250,UI_SettingsText(heading),.43f,mrInk);
	MR_Hints();
	MR_TabHints(380,466,242);
	MR_Text(145,432,112,"v" ASCENDANT_VERSION,.22f,mrInk);
}

void MR_SettingsBox(menucommon_s *item,const char *label,qboolean active) {
	qboolean focus=Menu_ItemAtCursor(item->parent)==item;
	MR_Slate(item->left,item->top,item->right-item->left,item->bottom-item->top,focus);
	MR_Text(item->left+12,item->top+8,item->right-item->left-24,
		UI_SettingsText(label),.32f,mrInk);
	if(active) UI_FillRect(item->left+6,item->bottom-2,item->right-item->left-12,1.5f,mrGold);
}

void MR_SettingsTabs(menuframework_s *menu,menuaction_s *tabs,
		void (*event)(void *,int),void (*draw)(void *)) {
	static const char *labels[]={"CONTROLS","SYSTEM","GENERAL"};
	int i;
	for(i=0;i<3;i++){
		menucommon_s *item=&tabs[i].generic;
		MR_Button(item,142+i*122,119,118,26,labels[i]);
		item->id=600+i;
		item->callback=event;
		item->ownerdraw=draw;
		Menu_AddItem(menu,item);
	}
}

int MR_PadFamily(void) {
 char family[16];
 trap_Cvar_VariableStringBuffer("in_lastInputFamily",family,sizeof(family));
 if(!strcmp(family,"ps"))return 2;
 return !strcmp(family,"xbox");
}
void MR_TabHints(float x,float y,float width) {
 char family[16];trap_Cvar_VariableStringBuffer("in_lastInputFamily",family,sizeof(family));
 if(!strcmp(family,"ps"))MR_Text(x,y,width,va("L1 / R1: %s",UI_SettingsText("Tabs")),.24f,mrCyan);
 else if(!strcmp(family,"xbox"))MR_Text(x,y,width,va("LB / RB: %s",UI_SettingsText("Tabs")),.24f,mrCyan);
 else MR_Text(x,y,width,UI_SettingsText("Left / Right: Change   Enter: Select"),.23f,mrCyan);
}
void MR_Hints(void) {
	char family[16];const char *hints;
	trap_Cvar_VariableStringBuffer("in_lastInputFamily",family,sizeof(family));
	if(!strcmp(family,"ps"))hints="Cross: Select   Circle: Back";
	else if(!strcmp(family,"xbox"))hints="A: Select   B: Back";
	else hints="Enter: Select   Esc: Back   Tab: Focus";
	MR_Text(18,466,600,UI_SettingsText(hints),.25f,mrInk);
}
void MR_Background(const char *title) {
	char family[16];
	/* The same animated menuback shader as the main menu, including both auras. */
	UI_DrawBackdrop(UI_MenuBackdrop());
	UI_BeginPanelEntrance();
	/* The original background already contains its logo; do not draw it twice. */
	MR_Text(164,26,458,UI_SettingsText(title),.65f,mrInk);
	UI_FillRect(164,65,458,.7f,mrCyan);UI_FillRect(164,65,58,1.5f,mrGold);
	MR_Hints();
	trap_Cvar_VariableStringBuffer("in_lastInputFamily",family,sizeof(family));
	if((!strcmp(family,"xbox") || !strcmp(family,"ps")) && strcmp(title,"ON-SCREEN KEYBOARD") && strcmp(title,"SELECT MODE")){
		const char *topic=!strcmp(title,"SERVERS")?"Sources":(!strcmp(title,"CHOOSE ARENA")||!strcmp(title,"CONFIGURE BOTS")||!strcmp(title,"CHOOSE CHARACTER")||!strcmp(title,"SELECT ROTATION MAPS"))?"Pages":!strcmp(title,"CHOOSE YOUR FIGHTER")?"Characters":"Tabs";
		MR_Text(330,466,290,va("%s: %s",!strcmp(family,"ps")?"L1 / R1":"LB / RB",UI_SettingsText(topic)),.25f,mrCyan);
	}
}
void MR_Control(void *ptr) {
	menucommon_s *item=(menucommon_s *)ptr;
	qboolean focus=item->parent && item->parent->cursor==item->menuPosition;
	vec4_t dim={.36f,.42f,.5f,1};
	int width=item->right-item->left;
	MR_Panel(item->left,item->top,width,item->bottom-item->top,focus);
	MR_Text(item->left+10,item->top+9,width-20,item->name?item->name:"",.32f,
		(item->flags&(QMF_GRAYED|QMF_INACTIVE))?dim:(focus?mrGold:mrInk));
}
void MR_Button(menucommon_s *item,int x,int y,int w,int h,const char *label) {
	item->type=MTYPE_ACTION;item->name=UI_SettingsText(label);
	item->flags=QMF_NODEFAULTINIT|QMF_PULSEIFFOCUS;
	item->x=item->left=x;item->y=item->top=y;item->right=x+w;item->bottom=y+h;
	item->ownerdraw=MR_Control;
}
qboolean MR_Horizontal(menuframework_s *menu,int key) {
	menucommon_s *from=Menu_ItemAtCursor(menu),*to,*best=NULL;int i,distance=99999,delta;
	if((key!=K_LEFTARROW&&key!=K_RIGHTARROW)||!from||from->type!=MTYPE_ACTION)return qfalse;
	for(i=0;i<menu->nitems;i++){to=(menucommon_s *)menu->items[i];if(to==from||to->type!=MTYPE_ACTION||(to->flags&(QMF_HIDDEN|QMF_INACTIVE|QMF_GRAYED))||abs(to->top-from->top)>3)continue;
		delta=to->left-from->left;if((key==K_LEFTARROW&&delta>=0)||(key==K_RIGHTARROW&&delta<=0))continue;if(abs(delta)<distance){best=to;distance=abs(delta);}}
	if(best){Menu_SetCursorToItem(menu,best);return qtrue;}return qfalse;
}
static int MR_DirectionKey(int key) {
	switch (key) {
	case K_JOY29: case K_KP_UPARROW: return K_UPARROW;
	case K_JOY30: case K_KP_RIGHTARROW: return K_RIGHTARROW;
	case K_JOY31: case K_KP_DOWNARROW: return K_DOWNARROW;
	case K_JOY32: case K_KP_LEFTARROW: return K_LEFTARROW;
	default: return key;
	}
}
qboolean MR_Contains(const char *value,const char *query) {
	int n=strlen(query);if(!n)return qtrue;
	for(;*value;value++)if(!Q_stricmpn(value,query,n))return qtrue;
	return qfalse;
}
/* Geometry-based focus, independent of item insertion order. */
qboolean MR_Navigate(menuframework_s *menu,int key) {
 menucommon_s *from=Menu_ItemAtCursor(menu),*to,*best=NULL;int i,dx,dy,forward,side,score,bestScore=2147483647; qboolean horizontal;
 if(key==K_KP_LEFTARROW)key=K_LEFTARROW;if(key==K_KP_RIGHTARROW)key=K_RIGHTARROW;if(key==K_KP_UPARROW)key=K_UPARROW;if(key==K_KP_DOWNARROW)key=K_DOWNARROW;
 if(!from || (key!=K_LEFTARROW&&key!=K_RIGHTARROW&&key!=K_UPARROW&&key!=K_DOWNARROW))return qfalse;
 horizontal=key==K_LEFTARROW||key==K_RIGHTARROW;
 for(i=0;i<menu->nitems;i++){to=(menucommon_s *)menu->items[i];if(to==from||(to->flags&(QMF_HIDDEN|QMF_INACTIVE|QMF_GRAYED|QMF_MOUSEONLY)))continue;
  dx=(to->left+to->right-from->left-from->right)/2;dy=(to->top+to->bottom-from->top-from->bottom)/2;
  forward=horizontal?dx:dy;if(key==K_LEFTARROW||key==K_UPARROW)forward=-forward;if(forward<=2)continue;
  side=horizontal?abs(dy):abs(dx);if(horizontal&&side>forward)continue;score=forward*4+side*2;
  if(horizontal && to->top<from->bottom && to->bottom>from->top)score=forward*4-1000000;
  if(!horizontal && to->left<from->right && to->right>from->left)score=forward*4;
  if(score<bestScore){best=to;bestScore=score;}
 }
 if(best)Menu_SetCursorToItem(menu,best);return qtrue;
}
