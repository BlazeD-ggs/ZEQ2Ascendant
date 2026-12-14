/* Art and typography dedicated to the approved server-flow concepts. */
typedef struct {int left,top,width,height,advance,x,y;} sfGlyph_t;
#include "ui_serverflow_font.inc"
vec4_t sfGreen={.36f,1,.2f,1};
static vec4_t sfWhite={.94f,.97f,1,1},sfMuted={.62f,.71f,.79f,1};
static vec4_t sfCyan={.09f,.90f,.96f,1},sfGold={1,.83f,.35f,1};
void SF_Art(float x,float y,float w,float h,const char *name,const float *color) {
 qhandle_t shader=trap_R_RegisterShaderNoMip(va("interface/ascendant/server-flow-v2/%s.png",name));
 trap_R_SetColor(color);UI_DrawHandlePic(x,y,w,h,shader);trap_R_SetColor(NULL);
}
static float SF_TextWidthMode(const char *text,float size,qboolean colorCodes){
 const sfGlyph_t *font=size>=.38f?sfBold:sfMedium;const char *p;float measure=0,scale=size*32/(size>=.38f?SF_CAP_BOLD:SF_CAP_MEDIUM);
 if(!text)return 0;for(p=text;*p;p++){if(colorCodes && Q_IsColorString(p)){p++;continue;}measure+=font[*p&255].advance/64.0f*scale*uis.scaleY/uis.scaleX;}return measure;
}
float SF_TextWidth(const char *text,float size){
 return SF_TextWidthMode(text,size,qtrue);
}
/* Crop a textured quad horizontally, keeping its original texture coordinates. */
void SF_ClipQuad(float x,float y,float w,float h,float s1,float t1,float s2,float t2,
                 qhandle_t shader,float left,float right) {
 float start,end,width,span;
 if(w<=0 || x>=right || x+w<=left)return;
 start=x<left?left:x;
 end=x+w>right?right:x+w;
 width=end-start;
 span=s2-s1;
 s2=s1+span*(end-x)/w;
 s1+=span*(start-x)/w;
 UI_AdjustFrom640(&start,&y,&width,&h);
 trap_R_DrawStretchPic(start,y,width,h,s1,t1,s2,t2,shader);
}

static void SF_TextInRange(float x,float y,float width,const char *text,float size,float *color,qboolean colorCodes,float left,float right) {
 float height=size*32,scale,measure=0,ratio=uis.scaleY/uis.scaleX;
 const char *p;const sfGlyph_t *g,*font=size>=.38f?sfBold:sfMedium;
 qhandle_t shader=trap_R_RegisterShaderNoMip(size>=.38f?"interface/ascendant/server-flow-v2/font-bold.png":"interface/ascendant/server-flow-v2/font-medium.png");
 if(!text||!text[0])return;
 scale=height/(size>=.38f?SF_CAP_BOLD:SF_CAP_MEDIUM);
 for(p=text;*p;p++){if(colorCodes && Q_IsColorString(p)){p++;continue;}measure+=font[*p&255].advance/64.0f*scale*ratio;}
 if(measure>width&&width>0){scale*=width/measure;height*=width/measure;}
 trap_R_SetColor(color);
 for(p=text;*p;p++){
  if(colorCodes && Q_IsColorString(p)){p++;continue;}g=&font[*p&255];
  if(g->width&&g->height)SF_ClipQuad(x+g->left*scale*ratio,y+height+g->top*scale,
   g->width*scale*ratio,g->height*scale,g->x/1024.0f,g->y/1024.0f,(g->x+g->width)/1024.0f,(g->y+g->height)/1024.0f,shader,left,right);
  x+=g->advance/64.0f*scale*ratio;
 }
 trap_R_SetColor(NULL);
}

static void SF_TextMode(float x,float y,float width,const char *text,float size,float *color,qboolean colorCodes) {
 SF_TextInRange(x,y,width,text,size,color,colorCodes,-4096,4096);
}

void SF_ClipText(float x,float y,float width,const char *text,float size,float *color,float left,float right) {
 SF_TextInRange(x,y,width,text,size,color,qtrue,left,right);
}

void SF_Text(float x,float y,float width,const char *text,float size,float *color) {
 SF_TextMode(x,y,width,text,size,color,qtrue);
}

void SF_Panel(float x,float y,float w,float h,qboolean selected){SF_Art(x,y,w,h,selected?"card-selected":"panel",NULL);}
void SF_Line(float x,float y,float width){vec4_t line={.25f,.42f,.51f,.7f};UI_FillRect(x,y,width,.5f,line);}
void SF_Icon(float x,float y,float size,const char *name,float *ink){SF_Art(x,y,size*uis.scaleY/uis.scaleX,size,va("icon-%s",name),ink);}
qboolean SF_Focused(const menucommon_s *item) {
 return item->parent && item->parent->cursor==item->menuPosition;
}
void SF_ButtonFace(const menucommon_s *item,qboolean active) {
 qboolean disabled=(item->flags&(QMF_GRAYED|QMF_INACTIVE))!=0;
 MR_Slate(item->left,item->top,item->right-item->left,item->bottom-item->top,
          !disabled && (active || SF_Focused(item)));
}
void SF_Toggle(float x,float y,qboolean on) {
 SF_Art(x,y,35,23,on?"toggle":"toggleoff",NULL);
}
static void SF_CompactControl(const menucommon_s *item, char symbol, float *ink) {
 float w=item->right-item->left,h=item->bottom-item->top;
 float x=item->left+w*.5f,y=item->top+h*.5f,ratio=uis.scaleY/uis.scaleX;
 qboolean focus=SF_Focused(item) && !(item->flags&(QMF_GRAYED|QMF_INACTIVE));
 static const vec4_t base={.025f,.062f,.11f,.98f};
 static const vec4_t focused={.04f,.16f,.26f,1};
 static const vec4_t edge={.23f,.48f,.62f,1};
 UI_FillRect(item->left,item->top,w,h,focus?focused:base);
 UI_DrawRect(item->left,item->top,w,h,focus?sfCyan:edge);
 if(symbol=='<' || symbol=='>') {
  qhandle_t arrow=trap_R_RegisterShaderNoMip("interface/ascendant/server-flow-v2/icon-chevron.png");
  trap_R_SetColor(ink);
  UI_DrawHandlePic(x-5*ratio,y-5,(symbol=='<'?-10:10)*ratio,10,arrow);
  trap_R_SetColor(NULL);
 } else {
  UI_FillRect(x-3.5f*ratio,y-.65f,7*ratio,1.3f,ink);
  if(symbol=='+')UI_FillRect(x-.65f*ratio,y-3.5f,1.3f*ratio,7,ink);
 }
}
void SF_Control(void *ptr){
 menucommon_s *item=(menucommon_s*)ptr;
 float w=item->right-item->left,h=item->bottom-item->top;
 const char *label=item->name?item->name:"";
 float *ink=(item->flags&(QMF_GRAYED|QMF_INACTIVE))?sfMuted:SF_Focused(item)?sfWhite:mrCyan;
 if(label[0] && !label[1] && strchr("<>-+",label[0])) {
  SF_CompactControl(item,label[0],ink);
  return;
 }
 SF_ButtonFace(item,qfalse);
 SF_Text(item->left+(w<50?6:10),item->top+(h-11)/2,w-(w<50?12:20),label,h>29?.37f:.30f,ink);
}
void SF_Button(menucommon_s *item,int x,int y,int w,int h,const char *label){MR_Button(item,x,y,w,h,label);item->ownerdraw=SF_Control;}
void SF_Background(const char *title){
 char family[16];const char *hint;
 UI_DrawBackdrop(UI_MenuBackdrop());
 UI_BeginPanelEntranceScaled(UI_ServerSceneActive() ? .91f : 1.0f);
 SF_Text(164,25,450,UI_SettingsText(title),.66f,sfWhite);
 UI_FillRect(164,60,450,.6f,sfCyan);UI_FillRect(164,60,60,1,sfGold);
 SF_Line(22,442,596);
 trap_Cvar_VariableStringBuffer("in_lastInputFamily",family,sizeof(family));
 hint=!strcmp(family,"ps")?"Cross: Select   Circle: Back":!strcmp(family,"xbox")?"A: Select   B: Back":"Enter: Select   Esc: Back   Tab: Focus";
 SF_Text(24,453,590,UI_SettingsText(hint),.28f,sfWhite);
}
void SF_Steps(int active){
 char family[16];
 SF_Text(218,83,86,UI_SettingsText("1 ARENA"),.29f,active==1?sfGold:sfWhite);
 SF_Text(341,83,112,UI_SettingsText("2 PREPARATION"),.29f,active==2?sfGold:sfWhite);
 SF_Line(316,88,10);
 trap_Cvar_VariableStringBuffer("in_lastInputFamily",family,sizeof(family));
 if(!strcmp(family,"ps")||!strcmp(family,"xbox")){
 const char *hint=active==2?UI_SettingsText(!strcmp(family,"ps")?"Options: Start match":"Start: Start match"):va("%s: %s",!strcmp(family,"ps")?"L1 / R1":"LB / RB",UI_SettingsText("Pages"));
 SF_Text(414,453,192,hint,.26f,mrCyan);}

}
