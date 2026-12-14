#ifndef ASCENDANT_LOADING_H
#define ASCENDANT_LOADING_H
/* One renderer shared by UI connection and CGame loading. Coordinates use a
 * 900-high canvas, uniform physical scaling, and a width derived from aspect.
 * It deliberately bypasses legacy 640x480 font styles. Include once per VM. */
typedef struct {
 char map[128],server[128],mode[80],notice[512],status[256],error[512];
 int phase,players,maxPlayers,portraitCount,now;
 qboolean powerTournament;
 qhandle_t background,portraits[4];
} ascLoadData_t;

static struct {
 fontInfo_t heading,body;
 qhandle_t white,logo,shade,card,footer,portrait,pill,ring,bulb,fallback;
 qboolean ready;
 int started;
 float scale,width;
} ascLoad;
static vec4_t ascLoadWhite={0.94f,0.98f,1,1};
static vec4_t ascLoadMuted={0.61f,0.74f,0.85f,1};
static vec4_t ascLoadCyan={0.08f,0.84f,1,1};
static vec4_t ascLoadGold={1,0.69f,0.22f,1};
static vec4_t ascLoadDim={0.27f,0.36f,0.47f,1};

static void AscLoad_Init(void) {
 if(ascLoad.ready) return;
 trap_R_RegisterFont("interface/fonts/Oxanium-SemiBold.ttf",96,&ascLoad.heading);
 {
  char mobile[4];
  trap_Cvar_VariableStringBuffer("com_ascMobile",mobile,sizeof(mobile));
  if(mobile[0]=='1')ascLoad.body=ascLoad.heading;
  else trap_R_RegisterFont("interface/fonts/Rajdhani-SemiBold.ttf",96,&ascLoad.body);
 }
 ascLoad.white=trap_R_RegisterShaderNoMip("white");
 ascLoad.logo=trap_R_RegisterShaderNoMip("interface/menu/zeq2litelogo.png");
 ascLoad.shade=trap_R_RegisterShaderNoMip("interface/ascendant/loading_shade_v2.png");
 ascLoad.card=trap_R_RegisterShaderNoMip("interface/ascendant/loading_card_v2.png");
 ascLoad.footer=trap_R_RegisterShaderNoMip("interface/ascendant/loading_footer_v2.png");
 ascLoad.portrait=trap_R_RegisterShaderNoMip("interface/ascendant/loading_portrait_v2.png");
 ascLoad.pill=trap_R_RegisterShaderNoMip("interface/ascendant/loading_pill_v2.png");
 ascLoad.ring=trap_R_RegisterShaderNoMip("interface/ascendant/loading_ring_v2.png");
 ascLoad.bulb=trap_R_RegisterShaderNoMip("interface/ascendant/loading_bulb_v2.png");
 ascLoad.started=trap_Milliseconds();
 ascLoad.ready=qtrue;
}

static void AscLoad_Copy(char *out,int size,const char *text) {
 int i;
 Q_strncpyz(out,text?text:"",size);
 Q_CleanStr(out);
 for(i=0;out[i];i++) if((out[i]&255)<32) out[i]=' ';
}

static void AscLoad_Pic(float x,float y,float w,float h,qhandle_t shader) {
 if(!shader) return;
 trap_R_SetColor(NULL);
 trap_R_DrawStretchPic(x*ascLoad.scale,y*ascLoad.scale,w*ascLoad.scale,h*ascLoad.scale,0,0,1,1,shader);
}

static void AscLoad_Rect(float x,float y,float w,float h,const float *color) {
 trap_R_SetColor(color);
 trap_R_DrawStretchPic(x*ascLoad.scale,y*ascLoad.scale,w*ascLoad.scale,h*ascLoad.scale,0,0,1,1,ascLoad.white);
 trap_R_SetColor(NULL);
}

static float AscLoad_Measure(const char *text,float height,int body) {
 fontInfo_t *font=body?&ascLoad.body:&ascLoad.heading;
 float width=0,scale;
 int ch;
 if(font->glyphs['M'].height<=0) return strlen(text)*height*0.6f;
 scale=height/font->glyphs['M'].height;
 while(*text) {
  if(Q_IsColorString(text)) {text+=2;continue;}
  ch=(*text++ & 255);width+=font->glyphs[ch].xSkip*scale;
 }
 return width;
}

static void AscLoad_Text(float x,float y,float height,float maxWidth,int align,int body,
 const char *text,const float *color) {
 fontInfo_t *font=body?&ascLoad.body:&ascLoad.heading;
 float width,scale;
 int ch;
 glyphInfo_t *g;
 if(!text || !text[0] || font->glyphs['M'].height<=0) return;
 width=AscLoad_Measure(text,height,body);
 if(maxWidth>0 && width>maxWidth) {height*=maxWidth/width;width=maxWidth;}
 if(align==1) x-=width*0.5f;
 else if(align==2) x-=width;
 scale=height/font->glyphs['M'].height;
 trap_R_SetColor(color);
 while(*text) {
  if(Q_IsColorString(text)) {text+=2;continue;}
  ch=(*text++ & 255);g=&font->glyphs[ch];
  if(g->glyph && g->imageWidth && g->imageHeight)
   trap_R_DrawStretchPic(x*ascLoad.scale,(y+height-g->top*scale)*ascLoad.scale,
    g->imageWidth*scale*ascLoad.scale,g->imageHeight*scale*ascLoad.scale,
    g->s,g->t,g->s2,g->t2,g->glyph);
  x+=g->xSkip*scale;
 }
 trap_R_SetColor(NULL);
}

/* Two bounded lines, splitting words rather than shrinking a paragraph. */
static void AscLoad_Wrap(float x,float y,float height,float width,const char *text,const float *color) {
 char line[512];
 int i,n=0,lastSpace=-1,row;
 const char *p=text;
 for(row=0;row<2 && *p;row++) {
  n=0;lastSpace=-1;
  while(p[n] && n<sizeof(line)-5) {
   line[n]=p[n];line[n+1]=0;
   if(AscLoad_Measure(line,height,1)>width) break;
   if(p[n]==' ') lastSpace=n;
   n++;
  }
  if(p[n] && lastSpace>0) n=lastSpace;
  if(n==0) n=1;
  for(i=0;i<n;i++) line[i]=p[i];
  line[n]=0;p+=n;while(*p==' ') p++;
  if(row==1 && *p) {while(n>0 && AscLoad_Measure(line,height,1)>width-20) line[--n]=0;Q_strcat(line,sizeof(line),"...");}
  AscLoad_Text(x,y+row*(height+8),height,width,0,1,line,color);
 }
}

static void AscLoad_Draw(ascLoadData_t *d,int screenWidth,int screenHeight) {
 static const char *labels[]={"CONNECTION","MAP","CHARACTERS","READY"};
 static const char *pills[]={"CONNECTING","LOADING MAP","LOADING PLAYERS","WAITING FOR GAME STATE"};
 const char *tipTitle,*tipBody;
 char count[64];
 int i,phase,tip;
 float x,step,w;
 vec4_t color;
 AscLoad_Init();
 ascLoad.scale=screenHeight/900.0f;
 if(ascLoad.scale<=0) return;
 ascLoad.width=screenWidth/ascLoad.scale;w=ascLoad.width;
 phase=d->phase;if(phase<0) phase=0;if(phase>3) phase=3;
 if(!d->background && !ascLoad.fallback)
  ascLoad.fallback=trap_R_RegisterShaderNoMip("interface/ascendant/loading_fallback_v2.png");
 AscLoad_Pic(0,0,w,900,d->background?d->background:ascLoad.fallback);
 AscLoad_Pic(0,0,680,680,ascLoad.shade);
 /* Crop only transparent margins in UVs; original logo pixels stay intact. */
 trap_R_SetColor(NULL);
 trap_R_DrawStretchPic(40*ascLoad.scale,8*ascLoad.scale,250*ascLoad.scale,170*ascLoad.scale,
  0.095f,0.14f,0.905f,0.87f,ascLoad.logo);
 AscLoad_Pic(w-320,28,282,42,ascLoad.pill);
 AscLoad_Text(w-179,41,14,244,1,0,ASC_LOAD_LOCALIZE(pills[phase]),ascLoadMuted);
 AscLoad_Text(42,194,15,470,0,0,ASC_LOAD_LOCALIZE("NEXT ARENA"),ascLoadGold);
 AscLoad_Text(40,228,40,490,0,0,d->map[0]?d->map:ASC_LOAD_LOCALIZE("CONNECTING"),ascLoadWhite);
 AscLoad_Rect(40,279,455,1,ascLoadCyan);
 AscLoad_Pic(40,300,404,174,ascLoad.card);
 AscLoad_Text(60,320,20,362,0,1,d->server[0]?d->server:"Ascendant",ascLoadWhite);
 AscLoad_Text(60,363,14,90,0,0,ASC_LOAD_LOCALIZE("MODE"),ascLoadMuted);
 AscLoad_Text(160,360,18,260,0,1,d->mode[0]?d->mode:"--",ascLoadWhite);
 AscLoad_Text(60,395,14,90,0,0,ASC_LOAD_LOCALIZE("PLAYERS"),ascLoadMuted);
 if(d->maxPlayers>0) Com_sprintf(count,sizeof(count),"%d / %d",d->players,d->maxPlayers);
 else if(d->players>0) Com_sprintf(count,sizeof(count),"%d",d->players);
 else Q_strncpyz(count,"--",sizeof(count));
 AscLoad_Text(160,391,18,260,0,1,count,ascLoadCyan);
 AscLoad_Wrap(60,429,13,360,d->notice,ascLoadMuted);
 AscLoad_Text(40,495,14,440,0,0,ASC_LOAD_LOCALIZE("PREPARING FIGHTERS"),ascLoadCyan);
 for(i=0;i<d->portraitCount && i<4;i++) {
  x=40+i*112;
  AscLoad_Pic(x+6,526,92,92,d->portraits[i]);
  AscLoad_Pic(x,520,104,104,ascLoad.portrait);
 }
 if(d->players>d->portraitCount && d->portraitCount>0) {
  Com_sprintf(count,sizeof(count),"+%d",d->players-d->portraitCount);
  AscLoad_Text(44+d->portraitCount*112,559,23,76,0,0,count,ascLoadMuted);
 }
 AscLoad_Pic(0,650,w,250,ascLoad.footer);
 AscLoad_Pic(53,682,38,46,ascLoad.bulb);
 AscLoad_Rect(114,682,1,76,ascLoadDim);
 tip=((unsigned)(d->now-ascLoad.started)/8000)%3;
 tipTitle="Keep your rival in sight.";
 tipBody="After a Zanzoken, find your rival before attacking again.";
 if(d->powerTournament) {
  if(tip==0) {tipTitle="A knockout is not an elimination.";tipBody="In the Tournament of Power, knockouts do not eliminate. Ring them out.";}
  else if(tip==1) {tipTitle="Help a fallen ally.";tipBody="A knocked-out ally can still return to the fight.";}
  else {tipTitle="Stay with your team.";tipBody="Protect an ally while they carry a knocked-out rival.";}
 } else {
  if(tip==1) {tipTitle="Read your opponent.";tipBody="Watch their movements before committing to an attack.";}
  else if(tip==2) {tipTitle="Read the clash wave.";tipBody="Push as the wave expands. Find more in Pause > Tools > Move List.";}
 }
 AscLoad_Text(142,682,14,w-190,0,0,ASC_LOAD_LOCALIZE(d->error[0]?"CONNECTION STATUS":"COMBAT TIP"),ascLoadGold);
 if(d->error[0]) AscLoad_Wrap(142,715,21,w-190,d->error,ascLoadWhite);
 else {
  AscLoad_Text(142,714,23,w-190,0,1,ASC_LOAD_LOCALIZE(tipTitle),ascLoadWhite);
  AscLoad_Text(142,748,18,w-190,0,1,ASC_LOAD_LOCALIZE(tipBody),ascLoadMuted);
 }
 AscLoad_Text(200,790,15,w-400,0,1,d->status,ascLoadMuted);
 step=(w-400)/3;
 AscLoad_Rect(200,823,w-400,2,ascLoadDim);
 if(phase>0) AscLoad_Rect(200,823,step*phase,2,ascLoadCyan);
 for(i=0;i<4;i++) {
  x=200+step*i;
  Vector4Copy(i<phase?ascLoadCyan:(i==phase?ascLoadGold:ascLoadDim),color);
  if(i==phase) color[3]=0.8f+0.2f*sin(d->now*0.004f);
  trap_R_SetColor(color);
  trap_R_DrawStretchPic((x-14)*ascLoad.scale,810*ascLoad.scale,28*ascLoad.scale,28*ascLoad.scale,0,0,1,1,ascLoad.ring);
  trap_R_SetColor(NULL);
  AscLoad_Text(x,852,13,step-28,1,0,ASC_LOAD_LOCALIZE(labels[i]),i<phase?ascLoadCyan:(i==phase?ascLoadGold:ascLoadMuted));
 }
}
#endif
