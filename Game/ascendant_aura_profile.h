/* Authored aura profiles shared by combat and the fighter selector. */
#ifndef ASC_AURA_PROFILE_H
#define ASC_AURA_PROFILE_H
#define SOAR_STROKE_STEPS 16
#define AURA_OBJECT_OUTLINE 12
#define AURA_REFERENCE_HEIGHT 58.0f
#define AURA_LAYER_GROUPS 1
#define AURA_LAYER_FLOW 2
#define AURA_LAYER_FLAMES 4
#define AURA_LAYER_BARS 8
#define AURA_LAYER_SPIKES 16
#define AURA_LAYER_TRAIL 32
typedef struct {
 float angle, start, length, radius, turn, width, opacity;
} soarStroke_t;

#define SOAR_CUSTOM_STROKES 64
typedef struct {
 soarStroke_t style;
 int count, kind;
 float vfx[6]; /* Fill: follow contour, custom color, RGB. */
 float fillSpeed, fillTurbulence;
 vec3_t offset, tint, turbulenceZones;
 qboolean useTint, useZones, hasFillMotion;
 float edgeFade;
 qboolean rotated, axisAlignedCage;
 vec3_t rotation[3];
 vec3_t points[SOAR_STROKE_STEPS+1];
} soarPath_t;
typedef struct {
 qboolean active;
 float lo[2], hi[2], shift[4][2];
} soarWarp_t;

typedef struct {
 float radius, nose, reach, footWidth, footReach;
 qboolean normal, hasGroup, hasWarp, flow, pressureFront;
 soarWarp_t warps[2];
 float groupScale;
 vec3_t groupOffset, groupRotation[3];
 enum { AURA_SIZE_LEGACY, AURA_SIZE_FIXED, AURA_SIZE_FIT } sizing;
 float sizeFactor, glowAlpha;
 vec3_t glowColor, color;
 qboolean hasColor;
 int legacyMask;
 int count;
 soarPath_t strokes[SOAR_CUSTOM_STROKES];
} soarProfile_t;

static float AuraProfileSize(const soarProfile_t *profile,float legacy,float height){
 if(profile->sizing==AURA_SIZE_FIXED)return profile->sizeFactor;
 if(profile->sizing==AURA_SIZE_FIT)return profile->sizeFactor*(height>1?Com_Clamp(.25f,4,height/AURA_REFERENCE_HEIGHT):1);
 return legacy;
}

static const float *AuraProfileColor(const soarProfile_t *profile,const vec3_t characterColor){
 return profile&&profile->hasColor?profile->color:characterColor;
}

static const float *AuraObjectColor(const soarPath_t *entry,const vec3_t fallback){
 return entry&&entry->useTint?entry->tint:fallback;
}
static float AuraObjectFade(const soarPath_t *entry,float opacity,float faded){
 return entry&&entry->edgeFade<1?opacity+(faded-opacity)*entry->edgeFade:faded;
}

static const soarPath_t *AuraFirstLayer(const soarProfile_t *profile,int kind){
 int i;
 for(i=0;i<profile->count;i++)if(profile->strokes[i].kind==kind)return &profile->strokes[i];
 return NULL;
}

static const soarPath_t *AuraVfxMotionSource(const soarProfile_t *profile,const soarPath_t *firstVfx){
 const soarPath_t *fill=AuraFirstLayer(profile,11);
 return fill&&fill->hasFillMotion&&(!firstVfx||fill<firstVfx)?fill:firstVfx;
}

static float AuraMotionPhase(const soarPath_t *motion,int time){
 return time*.001f*(motion->kind==11?motion->fillSpeed:motion->vfx[0]);
}

static qboolean SoarNumber(char **cursor,float low,float high,float *out) {
 const char *token=COM_Parse(cursor);
 const char *c=token;
 qboolean dot=qfalse,digit=qfalse;
 float v;
 if(*c=='-')c++;
 for(;*c;c++){
  if(*c>='0'&&*c<='9')digit=qtrue;
  else if(*c=='.'&&!dot)dot=qtrue;
  else return qfalse;
 }
 if(!digit||strlen(token)>16)return qfalse;
 v=atof(token);
 if(v<low||v>high)return qfalse;
 *out=v;
 return qtrue;
}

static qboolean SoarReadProfile(const char *path,soarProfile_t *profile) {
 static char data[65536];
 char *cursor=data;
 const char *token;
 fileHandle_t file;
 int i,j,length=trap_FS_FOpenFile(path,&file,FS_READ);
 if(!file)return qfalse;
 if(length<=0||length>=sizeof(data)){trap_FS_FCloseFile(file);return qfalse;}
 trap_FS_Read(data,length,file);trap_FS_FCloseFile(file);data[length]=0;
 token=COM_Parse(&cursor);
 profile->normal=!strcmp(token,"normal1");
 if(!profile->normal&&strcmp(token,"soar1"))return qfalse;
 if(!SoarNumber(&cursor,.25f,2.5f,&profile->radius)
  || !SoarNumber(&cursor,-10,90,&profile->nose)
  || !SoarNumber(&cursor,.25f,2.5f,&profile->reach)
  || !SoarNumber(&cursor,0,3,&profile->footWidth)
  || !SoarNumber(&cursor,.1f,3,&profile->footReach))return qfalse;
 profile->count=0;
 profile->legacyMask=32;
 profile->sizing=AURA_SIZE_LEGACY;
 profile->sizeFactor=1;
 profile->glowAlpha=0;
 VectorClear(profile->glowColor);
 profile->hasColor=qfalse;
 profile->hasGroup=qfalse;
 profile->hasWarp=qfalse;
 profile->flow=qfalse;
 profile->pressureFront=qfalse;
 memset(profile->warps,0,sizeof(profile->warps));
 while((token=COM_Parse(&cursor))[0]){
  soarPath_t *entry;
  soarStroke_t *stroke;
  qboolean line=!strcmp(token,"line")||!strcmp(token,"flame")||!strcmp(token,"spike")||!strcmp(token,"sheet")||!strcmp(token,"dome")||!strcmp(token,"gameaura")||!strcmp(token,"vfx")||!strcmp(token,"kigroup")||!strcmp(token,"kiflame")||!strcmp(token,"kiflow")||!strcmp(token,"kibar")||!strcmp(token,"fill"), moved=!strcmp(token,"moved"), rotated=!strcmp(token,"rotated");
  if(!strcmp(token,"paint")||!strcmp(token,"zones")){
   soarPath_t *last;
   if(!profile->count)return qfalse;
   last=&profile->strokes[profile->count-1];
   if(!strcmp(token,"paint")){
    float custom;
    if(!SoarNumber(&cursor,0,1,&custom)||(int)custom!=custom
     ||!SoarNumber(&cursor,0,1,&last->edgeFade))return qfalse;
    last->useTint=custom!=0;
    for(i=0;i<3;i++)if(!SoarNumber(&cursor,0,1,&last->tint[i]))return qfalse;
   }else{
    if(last->kind!=6&&last->kind!=11)return qfalse;
    for(i=0;i<3;i++)if(!SoarNumber(&cursor,0,1,&last->turbulenceZones[i]))return qfalse;
    last->useZones=qtrue;
   }
   continue;
  }
  if(!strcmp(token,"fillmotion")){
   soarPath_t *last;
   if(!profile->count)return qfalse;
   last=&profile->strokes[profile->count-1];
   if(last->kind!=11||!SoarNumber(&cursor,0,5,&last->fillSpeed)
    ||!SoarNumber(&cursor,0,1,&last->fillTurbulence))return qfalse;
   last->hasFillMotion=qtrue;
   continue;
  }
  if(!strcmp(token,"speed")||!strcmp(token,"thickness")){
   float value;soarPath_t *last;
   if(!profile->count)return qfalse;
   last=&profile->strokes[profile->count-1];
   if(!strcmp(token,"speed")){
    if(last->kind<7||last->kind>10||!SoarNumber(&cursor,0,5,&value))return qfalse;
    last->vfx[0]=value;
   }else{
    if(last->kind!=6||!SoarNumber(&cursor,.05f,2,&value))return qfalse;
    last->vfx[5]=value;
   }
   continue;
  }
  if(!strcmp(token,"flow")||!strcmp(token,"front3d")){
   if(profile->normal||profile->flow||profile->count)return qfalse;
   profile->flow=qtrue;
   profile->pressureFront=!strcmp(token,"front3d");
   continue;
  }
  if(!strcmp(token,"sizing")){
   if(profile->count||profile->sizing!=AURA_SIZE_LEGACY)return qfalse;
   token=COM_Parse(&cursor);
   if(!strcmp(token,"fixed"))profile->sizing=AURA_SIZE_FIXED;
   else if(!strcmp(token,"fit"))profile->sizing=AURA_SIZE_FIT;
   else return qfalse;
   if(!SoarNumber(&cursor,.05f,16,&profile->sizeFactor))return qfalse;
   continue;
  }
  if(!strcmp(token,"glow")){
   if(profile->count||!SoarNumber(&cursor,0,1,&profile->glowAlpha))return qfalse;
   for(i=0;i<3;i++)if(!SoarNumber(&cursor,0,1,&profile->glowColor[i]))return qfalse;
   continue;
  }
  if(!strcmp(token,"color")){
   if(profile->count||profile->hasColor)return qfalse;
   for(i=0;i<3;i++)if(!SoarNumber(&cursor,0,1,&profile->color[i]))return qfalse;
   profile->hasColor=qtrue;
   continue;
  }
  if(!strcmp(token,"layers")){
   float mask;
   if(profile->count||!SoarNumber(&cursor,0,63,&mask)||(int)mask!=mask)return qfalse;
   profile->legacyMask=(int)mask;continue;
  }
  if(!strcmp(token,"group")){
   vec3_t cross;
   if(profile->count||profile->hasGroup)return qfalse;
   if(!SoarNumber(&cursor,.125f,8,&profile->groupScale))return qfalse;
   for(i=0;i<3;i++)if(!SoarNumber(&cursor,-12,12,&profile->groupOffset[i]))return qfalse;
   for(i=0;i<3;i++)for(j=0;j<3;j++)
    if(!SoarNumber(&cursor,-16,16,&profile->groupRotation[i][j]))return qfalse;
   CrossProduct(profile->groupRotation[1],profile->groupRotation[2],cross);
   if(DotProduct(profile->groupRotation[0],cross)<.0001f)return qfalse;
   profile->hasGroup=qtrue;
   continue;
  }
  if(!strcmp(token,"warp")){
   float plane;
   soarWarp_t *warp;
   if(profile->count||!SoarNumber(&cursor,1,2,&plane)||(int)plane!=plane)return qfalse;
   warp=&profile->warps[2-(int)plane];
   if(warp->active)return qfalse;
   for(i=0;i<2;i++){
    if(!SoarNumber(&cursor,-24,24,&warp->lo[i])
     || !SoarNumber(&cursor,-24,24,&warp->hi[i])
     || warp->hi[i]-warp->lo[i]<.005f)return qfalse;
   }
   for(i=0;i<4;i++)for(j=0;j<2;j++)
    if(!SoarNumber(&cursor,-18,18,&warp->shift[i][j]))return qfalse;
   warp->active=qtrue;
   profile->hasWarp=qtrue;
   continue;
  }
  if(!strcmp(token,"outline")){
   if(profile->count>=SOAR_CUSTOM_STROKES)return qfalse;
   entry=&profile->strokes[profile->count++];
   memset(entry,0,sizeof(*entry));
   entry->kind=AURA_OBJECT_OUTLINE;
   entry->edgeFade=1;
   if(!SoarNumber(&cursor,.01f,.55f,&entry->style.width)||!SoarNumber(&cursor,0,1,&entry->style.opacity))return qfalse;
   /* Flicker strength, turbulence strength, rate, custom color switch, and RGB. */
   for(i=0;i<6;i++)
    if(!SoarNumber(&cursor,0,i==2?12:1,&entry->vfx[i])||(i==3&&(int)entry->vfx[i]!=entry->vfx[i]))return qfalse;
   if(!SoarNumber(&cursor,0,1,&entry->offset[0]))return qfalse;
   continue;
  }
  if((!line&&!moved&&!rotated&&strcmp(token,"stroke"))||profile->count>=SOAR_CUSTOM_STROKES)return qfalse;
  entry=&profile->strokes[profile->count++];
  memset(entry,0,sizeof(*entry));
  entry->edgeFade=1;
  stroke=&entry->style;
  memset(entry->vfx,0,sizeof(entry->vfx));entry->vfx[0]=1;entry->vfx[5]=1;
  entry->kind=!strcmp(token,"flame")?1:!strcmp(token,"spike")?2:!strcmp(token,"sheet")?3:!strcmp(token,"dome")?4:!strcmp(token,"gameaura")?5:!strcmp(token,"vfx")?6:!strcmp(token,"kigroup")?7:!strcmp(token,"kiflame")?8:!strcmp(token,"kiflow")?9:!strcmp(token,"kibar")?10:!strcmp(token,"fill")?11:0;
  entry->rotated=rotated;
  VectorClear(entry->offset);
  if(line){
   float count;
   if(!SoarNumber(&cursor,.01f,.55f,&stroke->width)
    || !SoarNumber(&cursor,0,1,&stroke->opacity))return qfalse;
   if(entry->kind==6){
    if(!SoarNumber(&cursor,0,5,&entry->vfx[0])
     ||!SoarNumber(&cursor,0,1,&entry->vfx[1])
     ||!SoarNumber(&cursor,0,1,&entry->vfx[2])
     ||!SoarNumber(&cursor,0,3,&entry->vfx[3])
     ||!SoarNumber(&cursor,0,200,&entry->vfx[4]))return qfalse;
   }
   if(entry->kind==11){
    for(i=0;i<5;i++)if(!SoarNumber(&cursor,0,1,&entry->vfx[i])||(i<2&&(int)entry->vfx[i]!=entry->vfx[i]))return qfalse;
   }
   if(!SoarNumber(&cursor,2,SOAR_STROKE_STEPS+1,&count)||(int)count!=count)return qfalse;
   stroke->start=stroke->length=stroke->angle=0;
   entry->count=(int)count;
   if((entry->kind==4||entry->kind==5||entry->kind==6||entry->kind==11)&&entry->count!=8)return qfalse;
   if(entry->kind>=7&&entry->kind<=10&&entry->count!=3)return qfalse;
   for(i=0;i<entry->count;i++){
    if(!SoarNumber(&cursor,-5,6,&entry->points[i][0])
     || !SoarNumber(&cursor,-5,5,&entry->points[i][1])
     || !SoarNumber(&cursor,-5,5,&entry->points[i][2]))return qfalse;
   }
   if(entry->count==8){
    entry->axisAlignedCage=qtrue;
    for(i=0;i<8;i++)for(j=0;j<3;j++){
     int corner=(i&(4>>j))?7:0;
     if(entry->points[i][j]!=entry->points[corner][j])entry->axisAlignedCage=qfalse;
    }
   }
   continue;
  }
  if(!SoarNumber(&cursor,-6.29f,6.29f,&stroke->angle)
   || !SoarNumber(&cursor,0,1.5f,&stroke->start)
   || !SoarNumber(&cursor,.03f,1.5f,&stroke->length)
   || !SoarNumber(&cursor,0,2,&stroke->radius)
   || !SoarNumber(&cursor,-3.2f,3.2f,&stroke->turn)
   || !SoarNumber(&cursor,.01f,.55f,&stroke->width)
   || !SoarNumber(&cursor,0,1,&stroke->opacity))return qfalse;
  if(moved||rotated)for(i=0;i<3;i++)if(!SoarNumber(&cursor,-2.2f,2.2f,&entry->offset[i]))return qfalse;
  if(rotated)for(i=0;i<3;i++)for(j=0;j<3;j++)
   if(!SoarNumber(&cursor,-1,1,&entry->rotation[i][j]))return qfalse;
 }
 return qtrue;
}


/* An axis-aligned edit box is separable. Freeform corner edits use the
 * same trilinear weights as the studio, including outside the unit box. */
static void AuraCagePoint(const soarPath_t *entry,const vec3_t uvw,vec3_t out){
 int i;
 if(entry->axisAlignedCage){
  for(i=0;i<3;i++)out[i]=entry->points[0][i]+uvw[i]*(entry->points[7][i]-entry->points[0][i]);
  return;
 }
 VectorClear(out);
 for(i=0;i<8;i++){
  float w=(i&4?uvw[0]:1-uvw[0])*(i&2?uvw[1]:1-uvw[1])*(i&1?uvw[2]:1-uvw[2]);
  VectorMA(out,w,entry->points[i],out);
 }
}

/* Model override first, then the global profile. Names cannot escape this folder. */
static qboolean AuraModelUsePath(const char *model,const char *use,char *path,int capacity){
 const char *c=model;
 if(!c||!c[0]||strlen(c)>=MAX_QPATH||strstr(c,".."))return qfalse;
 for(;*c;c++)if(!((*c>='a'&&*c<='z')||(*c>='A'&&*c<='Z')||(*c>='0'&&*c<='9')
  ||*c=='_'||*c=='-'||*c=='('||*c==')'||*c=='.'))return qfalse;
 Com_sprintf(path,capacity,"effects/aura/models/%s/%s-user.cfg",model,use);return qtrue;
}
static qboolean AuraModelPath(const char *model,qboolean flying,char *path,int capacity){
 return AuraModelUsePath(model,flying?"soar":"idle",path,capacity);
}
static qboolean AuraReadUseProfile(const char *model,const char *use,int tier,soarProfile_t *profile){
 char path[MAX_QPATH*2];
 if(AuraModelUsePath(model,use,path,sizeof(path))){
  if(tier>=1&&tier<=8){
   char formPath[MAX_QPATH*2];
   Com_sprintf(formPath,sizeof(formPath),"effects/aura/models/%s/tier%d/%s-user.cfg",model,tier,use);
   if(SoarReadProfile(formPath,profile))return qtrue;
  }
  if(SoarReadProfile(path,profile))return qtrue;
 }
 Com_sprintf(path,sizeof(path),"effects/aura/%s-user.cfg",use);
 return SoarReadProfile(path,profile);
}
static qboolean AuraReadScopedProfile(const char *model,qboolean flying,int tier,soarProfile_t *profile){
 return AuraReadUseProfile(model,flying?"soar":"idle",flying?0:tier,profile);
}

/* No triangles reach the center: only the luminous perimeter is meshed. */
static const float auraVfxBands[]={.86f,.93f,.97f,1.01f,1.06f,1.14f};
static float AuraVfxBand(int index,float thickness){return 1+(auraVfxBands[index]-1)*thickness;}
static const float auraVfxInk[]={0,.03f,.90f,.72f,.18f,0};
static int AuraVfxSlices(int available,int layersLeft,int detail){
 return (int)Com_Clamp(4,detail>=12?128:64,available/((layersLeft>0?layersLeft:1)*(ARRAY_LEN(auraVfxBands)-1)));
}
static float AuraVfxTurbulence(const soarPath_t *entry,float height){
 float t=fabs(height);
 int end=height<0?0:2;
 if(!entry->useZones)return entry->kind==11?entry->fillTurbulence:entry->vfx[1];
 t=t*t*(3-2*t);
 return entry->turbulenceZones[1]+t*(entry->turbulenceZones[end]-entry->turbulenceZones[1]);
}
static void AuraVfxSample(float theta,float phase,const soarPath_t *entry,const soarPath_t *motion,float *spike,float *strength){
 const float *vfx=entry->vfx;
 float u,n1,n2;
 u=theta*3.8197186f+.65f*sin(theta*5-phase*.3f)+.28f*sin(theta*11+phase*.7f)-phase*1.8f;
 u-=floor(u);n1=1-fabs(u*2-1);
 n2=.5f+.25f*sin(theta*9+phase*4)+.25f*sin(theta*17-phase*6);
 *spike=AuraVfxTurbulence(motion,cos(theta))*(.04f+.65f*n1*n1*n1*(.3f+.7f*n2)+.20f*n2*n2*n2);
 *strength=Com_Clamp(.05f,1,1-vfx[2]*(.35f+.65f*n2));
}
#endif
