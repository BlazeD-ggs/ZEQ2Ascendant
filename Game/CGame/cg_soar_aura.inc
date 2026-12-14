extern vmCvar_t cg_mobileAura, cg_ascMobile;
#include "../ascendant_aura_profile.h"
#include "../ascendant_aura_glow.h"
#include "../ascendant_aura_outline.h"

static auraFillFrame_t *soarFillCapture;

/* Per-pass fade; shared by authored ribbons, spikes, dome and VFX layers. */
static float soarRenderOpacity=1;
static qboolean soarRenderLeaving;
static vec3_t soarRenderOrigin;
static vec3_t soarFitInspect[MAX_CLIENTS],soarNormalAxisInspect[MAX_CLIENTS];
typedef struct {int time; float normal,flight;} soarBlend_t;
static soarBlend_t soarBlend[MAX_CLIENTS];
static float SoarBlendStep(float value,float goal,float step){
 if(value<goal)return value+step<goal?value+step:goal;
 return value-step>goal?value-step:goal;
}
static void SoarBlendUpdate(int client,qboolean active,qboolean flying){
 soarBlend_t *b=&soarBlend[client];
 int elapsed=cg.time-b->time;
 if(elapsed<0||elapsed>1000){b->normal=b->flight=0;elapsed=16;}
 if(!b->time)elapsed=16;
 b->time=cg.time;
 b->normal=SoarBlendStep(b->normal,active&&!flying?1:0,elapsed/(active&&!flying?220.0f:320.0f));
 b->flight=SoarBlendStep(b->flight,active&&flying?1:0,elapsed/(active&&flying?220.0f:320.0f));
}
static void SoarFadeColor(polyVert_t *v,const vec3_t color,float alpha,float white){
 float scale=soarRenderLeaving?1+.18f*(1-soarRenderOpacity):.86f+.14f*soarRenderOpacity;
 vec3_t offset;
 VectorSubtract(v->xyz,soarRenderOrigin,offset);
 VectorMA(soarRenderOrigin,scale,offset,v->xyz);
 AM_WindPoint(v->xyz);
 AM_Color(v,color,alpha*soarRenderOpacity,white);
 if(soarFillCapture)AuraFillSample(soarFillCapture,v);
}
/* Each stroke follows a 3D path. Its narrow cross section rolls toward the
 * eye so the painted edge retains width as the camera orbits. */
#define SOAR_POLY_BUDGET 6144
#define SOAR_LOCAL_RESERVE 4096
#define SOAR_MIN_REMOTE_POLYS 84
#include "../ascendant_aura_emitters.h"
typedef struct {
 vec3_t nose, axis, wakeAxis, right, up, color;
 float radius, reach, phase, size;
 qboolean normal;
} soarShape_t;

static qhandle_t soarMaterial,soarSpikeMaterial,soarVfxMaterial;
static amHistory_t soarHistory[MAX_CLIENTS];
static int soarFrame=-1, soarPolys;
/* Keep a separate allowance for each nearby aura. The old absolute
 * remote cut-off also counted quads spent by the local fighter. */
static int soarRemoteShare,soarPlayerShare;
static int SoarActorLimit(int client){
 if(soarFrame!=cg.clientFrame){
  int i,others=0;
  int local=cg.predictedPlayerState.clientNum;
  qboolean own=qfalse;
  soarFrame=cg.clientFrame;
  soarPolys=0;
  for(i=0;i<MAX_CLIENTS;i++){
   const centity_t *p=&cg_entities[i];
   if(i!=client && (!p->currentValid || p->currentState.eType!=ET_PLAYER ||
      (!(p->currentState.eFlags&EF_AURA) && !(p->currentState.playerBitFlags&usingSoar) &&
       !auraStates[i].isActive && auraStates[i].modulate<=.001f &&
       !(soarBlend[i].flight>.001f && cg.time>=soarBlend[i].time && cg.time-soarBlend[i].time<250)) ||
      DistanceSquared(cg.refdef.vieworg,p->lerpOrigin)>2600.0f*2600.0f))continue;
   if(i==local)own=qtrue;
   else others++;
  }
  soarPlayerShare=others?SOAR_LOCAL_RESERVE:SOAR_POLY_BUDGET;
  /* A newly visible pod or a fighter entering range after interpolation
   * may not have been counted. Let it use the remaining frame budget. */
  soarRemoteShare=others?(SOAR_POLY_BUDGET-(own?soarPlayerShare:0))/others:
   SOAR_POLY_BUDGET-SOAR_LOCAL_RESERVE;
  if(soarRemoteShare>SOAR_POLY_BUDGET-SOAR_LOCAL_RESERVE)
   soarRemoteShare=SOAR_POLY_BUDGET-SOAR_LOCAL_RESERVE;
 }
 return (int)Com_Clamp(0,SOAR_POLY_BUDGET,soarPolys+
  (client==cg.predictedPlayerState.clientNum?soarPlayerShare:soarRemoteShare));
}

/* Both layers must survive the crossfade, even when the outgoing fill
 * would normally use every remaining quad. Unused room rolls forward. */
static int SoarNormalLimit(int end,float normal,float flight){
 float share;
 if(flight<=.001f||normal<=.001f)return end;
 share=Com_Clamp(.25f,.75f,normal/(normal+flight));
 return soarPolys+(int)((end-soarPolys)*share);
}

static polyVert_t soarBatch[SOAR_STROKE_STEPS*4*4];

static int soarStudioPreview;
/* Editor polling, the desktop path and its sampling remain independent. */
static qboolean SoarMobile(void){
 return cg_ascMobile.integer && !soarStudioPreview;
}

/* Callback-based emitters, fills and inherited bars can also use the existing
 * quad buffer. Flush before returning to the stroke and VFX writers. */
static qhandle_t soarPendingMaterial;
static int soarPendingVerts;
static void SoarFlushQuads(void){
 if(!soarPendingVerts)return;
 trap_R_AddPolysToScene(soarPendingMaterial,4,soarBatch,soarPendingVerts/4);
 soarPendingVerts=0;
}
static void SoarAddQuad(qhandle_t material,polyVert_t *v){
 if(!SoarMobile()){trap_R_AddPolyToScene(material,4,v);return;}
 if(soarPendingMaterial!=material || soarPendingVerts+4>ARRAY_LEN(soarBatch))SoarFlushQuads();
 soarPendingMaterial=material;
 /* Struct copies use VM block-copy instructions instead of a memcpy trap. */
 soarBatch[soarPendingVerts]=v[0];
 soarBatch[soarPendingVerts+1]=v[1];
 soarBatch[soarPendingVerts+2]=v[2];
 soarBatch[soarPendingVerts+3]=v[3];
 soarPendingVerts+=4;
}

static const soarStroke_t soarFlames[] = {
 { .02f, .02f, .84f, 1.00f,  .15f, .24f, .93f },
 { 1.55f, .01f, .93f, 1.03f, -.12f, .30f, .93f },
 { 3.12f, .05f, .79f, 1.05f,  .20f, .30f, .93f },
 { 4.73f, .00f, .94f, 1.02f, -.24f, .29f, .98f },
 { .82f, .16f, .85f, .84f,  .31f, .16f, .75f },
 { 2.41f, .12f, .78f, .88f, -.29f, .19f, .76f },
 { 3.85f, .17f, .83f, .88f,  .28f, .15f, .73f },
 { 5.42f, .14f, .78f, .94f, -.30f, .18f, .76f }
};

/* Long strokes curl outward through the wake, with fine detached wisps. */
static const soarStroke_t soarFilaments[] = {
 { .70f, .12f, 1.06f, 1.10f,  1.50f, .040f, .64f },
 { 4.43f, .11f, 1.11f, 1.08f, -1.55f, .051f, .72f },
 { 2.87f, .22f, .93f, 1.03f,  1.20f, .032f, .56f },
 { .28f, .30f, .87f, .72f,  .43f, .032f, .52f },
 { 1.84f, .39f, .96f, .79f,  .20f, .025f, .58f },
 { 3.27f, .48f, .81f, .63f, -.31f, .033f, .55f },
 { 5.07f, .34f, .92f, .81f, -.22f, .029f, .60f }
};

/* Forks leave the larger strokes at different points on the pressure arc. */
static const soarStroke_t soarForks[] = {
 { 1.55f, .29f, .51f, 1.01f,  .36f, .14f, .76f },
 { 3.20f, .22f, .48f, 1.07f, -.41f, .13f, .77f },
 { 4.73f, .38f, .54f, 1.06f,  .41f, .19f, .82f },
 { 6.20f, .28f, .46f, 1.01f, -.38f, .14f, .79f },
 { 2.22f, .84f, .20f, .95f, -.13f, .037f, .64f },
 { 5.32f, .96f, .18f, .86f,  .09f, .027f, .62f }
};

static const soarProfile_t *soarProfile;
static qboolean soarCustom, soarProfileValid[MAX_CLIENTS*2+1];
static qboolean soarPodPass;
static int soarProfileReadAt[MAX_CLIENTS*2+1];
static soarProfile_t auraProfiles[MAX_CLIENTS*2+1];
static char auraProfileModel[MAX_CLIENTS*2+1][MAX_QPATH];
static const soarPath_t *normalBands[SOAR_CUSTOM_STROKES];
static int normalBandCount;

void CG_SetSoarStudioPreview(int mode) {
 soarStudioPreview=mode;
}

/* Idle, SOAR and the isolated studio keep independent caches. */
static void SoarRefreshProfile(qboolean flying,int client,int tier) {
 static int profileTier[MAX_CLIENTS*2+1];
 static int remoteRefreshFrame=-1;
 qboolean remote, identityChanged, due;
 int index=soarStudioPreview?MAX_CLIENTS*2:client*2+(flying?1:0);
 int interval=soarStudioPreview?45:1500;
 const char *model=cgs.clientinfo[client].modelName;
 if(flying)tier=0;
 remote=!soarStudioPreview && client!=cg.predictedPlayerState.clientNum;
 identityChanged=!soarProfileReadAt[index] || profileTier[index]!=tier ||
   Q_stricmp(model,auraProfileModel[index]);
 /* The mobile game reads its packaged data once per model/form and VM.
  * There is no live file editor in this path. */
 due=!SoarMobile() && (cg.time>=soarProfileReadAt[index] || cg.time+interval<soarProfileReadAt[index]);
 /* A new outfit needs its profile immediately. Spread routine live-editor
  * polls for existing remote outfits over separate rendered frames. */
 if(identityChanged || (due && (!remote || remoteRefreshFrame!=cg.clientFrame ||
     cg.time-soarProfileReadAt[index]>interval))){
  if(remote)remoteRefreshFrame=cg.clientFrame;
  profileTier[index]=tier;
  soarProfileReadAt[index]=cg.time+interval;
  Q_strncpyz(auraProfileModel[index],model,sizeof(auraProfileModel[index]));
  soarProfileValid[index]=soarStudioPreview?SoarReadProfile("studio/soar.cfg",&auraProfiles[index]):
   AuraReadScopedProfile(model,flying,tier,&auraProfiles[index]);
 }
 soarCustom=soarProfileValid[index];
 if(soarCustom)soarProfile=&auraProfiles[index];
}

static float SoarAuthoredSize(centity_t *p,auraState_t *state,auraConfig_t *cfg);

static float SoarFitRadius(centity_t *p,const vec3_t origin,const vec3_t axis,float size,
                           auraConfig_t *cfg) {
 int part,i,count;
 float radius=22*size;
 qboolean md4=cgs.clientinfo[p->currentState.clientNum].usingMD4;
 const refExtEntity_t *body=&p->pe.legsRef;
 orientation_t tag;
 vec3_t offset;
 char name[24];
 if(body->renderfx & RF_SKEL){
  /* Read exact bones: the general attachment lookup substitutes a hand
   * position for absent tags, which should not influence the aura size. */
  for(i=0;i<body->skel.numBones;i++){
   const skelBone_t *bone=&body->skel.bones[i];
   if(Q_strncmp(bone->name,"tag_aura",8) && Q_strncmp(bone->name,"head_tag_aura",13)
      && Q_strncmp(bone->name,"torso_tag_aura",14) && Q_strncmp(bone->name,"legs_tag_aura",13))continue;
   VectorSubtract(body->origin,origin,offset);
   VectorMA(offset,bone->origin[0],body->axis[0],offset);
   VectorMA(offset,bone->origin[1],body->axis[1],offset);
   VectorMA(offset,bone->origin[2],body->axis[2],offset);
   VectorMA(offset,-DotProduct(offset,axis),axis,offset);
   radius=Com_Clamp(radius,31*size,VectorLength(offset));
  }
 }else{
  for(part=0;part<(md4?1:3);part++){
   count=md4?cfg->numTags[0]+cfg->numTags[1]+cfg->numTags[2]:cfg->numTags[part];
   for(i=0;i<count && i<64;i++){
    qboolean found;
    Com_sprintf(name,sizeof(name),"tag_aura%i",i);
    if(md4 || part==2)found=CG_GetTagOrientationFromPlayerEntityLegsModel(p,name,&tag);
    else if(part==0)found=CG_GetTagOrientationFromPlayerEntityHeadModel(p,name,&tag);
    else found=CG_GetTagOrientationFromPlayerEntityTorsoModel(p,name,&tag);
    if(!found)continue;
    VectorSubtract(tag.origin,origin,offset);
    VectorMA(offset,-DotProduct(offset,axis),axis,offset);
    radius=Com_Clamp(radius,31*size,VectorLength(offset));
   }
  }
 }
 return Com_Clamp(22*size,31*size,radius);
}

/* A profile's group transform is evaluated after individual stroke authoring
 * and animation, in the same physical units as the studio's center handle. */
static float SoarAuthoredFlightRadius(centity_t *p,const vec3_t origin,const vec3_t axis,float size,auraConfig_t *cfg){
 if(soarCustom&&soarProfile->sizing!=AURA_SIZE_LEGACY)return 22*size;
 return SoarFitRadius(p,origin,axis,size,cfg);
}

static void SoarGroupPoint(vec3_t point,float reach,float radius){
 vec3_t rotated;
 int i,j;
 if(soarProfile->hasWarp){
  for(i=0;i<2;i++){
   const soarWarp_t *warp=&soarProfile->warps[i];
   int axis=2-i;
   float u,v,weights[4],dx=0,dy=0;
   if(!warp->active)continue;
   u=Com_Clamp(0,1,(point[0]/reach-warp->lo[0])/(warp->hi[0]-warp->lo[0]));
   v=Com_Clamp(0,1,(point[axis]/radius-warp->lo[1])/(warp->hi[1]-warp->lo[1]));
   weights[0]=(1-u)*(1-v);weights[1]=u*(1-v);
   weights[2]=(1-u)*v;weights[3]=u*v;
   for(j=0;j<4;j++){dx+=weights[j]*warp->shift[j][0];dy+=weights[j]*warp->shift[j][1];}
   point[0]+=reach*dx;point[axis]+=radius*dy;
  }
 }
 if(soarProfile->hasGroup){
  for(i=0;i<3;i++)rotated[i]=soarProfile->groupScale*DotProduct(soarProfile->groupRotation[i],point);
  VectorSet(point,rotated[0]+soarProfile->groupOffset[0]*reach,
   rotated[1]+soarProfile->groupOffset[1]*radius,rotated[2]+soarProfile->groupOffset[2]*radius);
 }
}

/* Whole auraSpike artwork, kept camera-facing around its authored anchor.
 * Project the chosen direction into the image plane so a front view cannot
 * collapse the sprite into an edge. The original length remains unchanged. */
static void SoarSpikeObject(const soarShape_t *shape,const soarPath_t *entry,
 const vec3_t base,const vec3_t tip) {
 polyVert_t quad[4];
 vec3_t center,view,up,right,direction;
 float length,width,pulse;
 int k;
 VectorSubtract(tip,base,direction);
 length=VectorLength(direction);
 if(length<.01f)return;
 VectorAdd(base,tip,center);VectorScale(center,.5f,center);
 VectorSubtract(cg.refdef.vieworg,center,view);
 if(VectorNormalize(view)<.01f)VectorCopy(shape->right,view);
 VectorMA(direction,-DotProduct(direction,view),view,up);
 if(VectorNormalize(up)<.1f){
  VectorMA(shape->axis,-DotProduct(shape->axis,view),view,up);
  if(VectorNormalize(up)<.1f)MakeNormalVectors(view,up,right);
 }
 CrossProduct(up,view,right);VectorNormalize(right);
 pulse=.92f+.08f*sin(shape->phase*1.4f+entry->points[0][0]*7);
 width=shape->radius*entry->style.width*pulse;
 if(soarProfile->hasGroup)width*=soarProfile->groupScale;
 for(k=0;k<4;k++){
  VectorMA(center,(k<2?-.5f:.5f)*length*pulse,up,quad[k].xyz);
  VectorMA(quad[k].xyz,(k==0||k==3?-1:1)*width,right,quad[k].xyz);
  quad[k].st[0]=k==0||k==3?0:1;
  quad[k].st[1]=k<2?1:0;
  SoarFadeColor(&quad[k],AuraObjectColor(entry,shape->color),AuraObjectFade(entry,entry->style.opacity,entry->style.opacity*pulse),entry->useTint?0:.15f);
 }
 trap_R_AddPolyToScene(soarSpikeMaterial,4,quad);
 soarPolys++;
}

static void SoarStroke(soarShape_t *shape,const soarStroke_t *stroke,int steps,const soarPath_t *entry,int limit){
 vec3_t path[SOAR_STROKE_STEPS+1],tangent,eye,side,previousSide,pivot;
 polyVert_t rows[2][5];
 float t,travel,angle,radial,sweep,width,alpha,flare,crest,front,viewAngle,life=1,rise=0;
 int j,k,cur,prev,count=0;
 qboolean line=entry&&entry->count;
 qboolean group=entry&&soarCustom&&(soarProfile->hasGroup||soarProfile->hasWarp);
 qboolean flame=stroke->width>.1f;
 const int across=steps>=12?4:2;
 if(soarPolys+steps*across>limit)return;
 if(shape->normal&&line&&!entry->kind)rise=(.5f-AM_Parcel(shape->phase*.075f+entry->points[0][0],&life))*.88f;
 if(entry&&entry->rotated){
  travel=stroke->start+stroke->length*.5f;
  angle=stroke->angle+stroke->turn*.25f;
  radial=stroke->radius*(.12f+.94f*sin(Com_Clamp(0,1,travel/.53f)*M_PI*.5f))*shape->radius;
  VectorSet(pivot,shape->reach*travel*(.34f+.66f*travel),cos(angle)*radial,sin(angle)*radial);
 }
 for(j=0;j<=steps;j++){
  t=(float)j/steps;
  if(line){
   vec3_t point;
   float at=t*(entry->count-1);
   int node=(int)at;
   int next=node+1<entry->count?node+1:node;
   float flow=shape->phase*.72f-t*16+entry->points[0][0]*5;
   float envelope=.26f+.74f*sin(t*M_PI);
   VectorSubtract(entry->points[next],entry->points[node],point);
   VectorMA(entry->points[node],at-node,point,point);
   /* Energy flows down the authored path without changing its resting shape. */
   point[0]+=rise+.029f*envelope*sin(flow-1.1f);
   point[1]+=.10f*envelope*sin(flow);
   point[2]+=.13f*envelope*cos(flow+.4f);
   VectorSet(point,point[0]*shape->reach,point[1]*shape->radius,point[2]*shape->radius);
   if(group)SoarGroupPoint(point,shape->reach,shape->radius);
   VectorCopy(shape->nose,path[j]);
   VectorMA(path[j],-point[0]*(1-.3f*t),shape->axis,path[j]);
   VectorMA(path[j],-point[0]*.3f*t,shape->wakeAxis,path[j]);
   VectorMA(path[j],point[1],shape->right,path[j]);
   VectorMA(path[j],point[2],shape->up,path[j]);
   continue;
  }
  travel=stroke->start+stroke->length*t;
  sweep=travel*(.34f+.66f*travel);
  radial=shape->radius*stroke->radius
   *(.12f+.94f*sin(Com_Clamp(0,1,travel/.53f)*M_PI*.5f));
  radial*=1+.05f*sin(shape->phase-t*7+stroke->angle*3);
  angle=stroke->angle+stroke->turn*t*t+.11f*sin(shape->phase*.55f-t*6+stroke->angle)*t;
  {
   vec3_t point,delta;
   VectorSet(point,shape->reach*sweep,cos(angle)*radial,sin(angle)*radial);
   if(entry&&entry->rotated){
    VectorSubtract(point,pivot,delta);
    for(k=0;k<3;k++)point[k]=pivot[k]+DotProduct(entry->rotation[k],delta);
   }
   if(group){
    point[0]+=shape->reach*entry->offset[0];
    point[1]+=shape->radius*entry->offset[1];
    point[2]+=shape->radius*entry->offset[2];
    SoarGroupPoint(point,shape->reach,shape->radius);
   }
   VectorCopy(shape->nose,path[j]);
   VectorMA(path[j],-point[0]*(1-travel*.45f),shape->axis,path[j]);
   VectorMA(path[j],-point[0]*travel*.45f,shape->wakeAxis,path[j]);
   VectorMA(path[j],point[1],shape->right,path[j]);
   VectorMA(path[j],point[2],shape->up,path[j]);
  }
  if(entry&&!group){
   VectorMA(path[j],-shape->reach*entry->offset[0],shape->axis,path[j]);
   VectorMA(path[j],shape->radius*entry->offset[1],shape->right,path[j]);
   VectorMA(path[j],shape->radius*entry->offset[2],shape->up,path[j]);
  }
 }
 if(entry&&entry->kind==2){
  SoarSpikeObject(shape,entry,path[0],path[steps]);
  return;
 }
 for(j=0;j<=steps;j++){
  cur=j&1;prev=1-cur;
  t=(float)j/steps;
  VectorSubtract(path[j<steps?j+1:j],path[j>0?j-1:j],tangent);
  VectorSubtract(cg.refdef.vieworg,path[j],eye);
  VectorNormalize(eye);
  CrossProduct(tangent,eye,side);
  if(VectorNormalize(side)<.01f)VectorCopy(shape->right,side);
  if(line){
   if(j && DotProduct(side,previousSide)<0)VectorInverse(side);
   VectorCopy(side,previousSide);
  }
  /* Serrate one edge more strongly so consecutive strokes look like flame
   * tips. Phase travels downstream and the root and tip fade independently. */
  flare=sin(shape->phase-t*21+stroke->angle*3);
  crest=Com_Clamp(0,1,(.70f-t)*2.3f);
  width=shape->radius*stroke->width*Com_Clamp(0,1,t*11)
   *(1-t)*(.76f+.63f*sin(t*M_PI)+.48f*crest);
  if(line){
   width=shape->radius*stroke->width*sin(t*M_PI)*(.88f+.12f*flare);
   if(entry->kind==1 || entry->kind==2)
    width=shape->radius*stroke->width*(.22f+.78f*sin(Com_Clamp(0,1,t*2.4f)*M_PI*.5f))*(1-t)*(.88f+.12f*flare);
   if(entry->kind==2)width=shape->radius*stroke->width*(.90f+.10f*sin(shape->phase*1.8f-t*8));
  }
  else if(flame)width*=1+.21f*flare+.13f*sin(shape->phase*.85f-t*39+stroke->angle*4);
  if(group&&soarProfile->hasGroup){
   vec3_t localSide, scaledSide;
   VectorSet(localSide,-DotProduct(side,shape->axis),DotProduct(side,shape->right),DotProduct(side,shape->up));
   for(k=0;k<3;k++)scaledSide[k]=soarProfile->groupRotation[0][k]*localSide[0]
    +soarProfile->groupRotation[1][k]*localSide[1]+soarProfile->groupRotation[2][k]*localSide[2];
   width*=soarProfile->groupScale*VectorLength(scaledSide);
  }
  alpha=life*.84f*stroke->opacity*Com_Clamp(0,1,t*10)*Com_Clamp(0,1,(1-t)*4)
   *(.93f+.07f*flare);
  /* A strand passing in front of the torso stays less opaque. */
  travel=stroke->start+stroke->length*t;
  viewAngle=DotProduct(shape->axis,eye);
  front=DotProduct(shape->right,eye)*cos(stroke->angle)+DotProduct(shape->up,eye)*sin(stroke->angle);
  if(travel>.24f && travel<.58f)
   alpha*=1-.69f*Com_Clamp(0,1,front)*Com_Clamp(0,1,1-fabs(viewAngle)*2);
  for(k=0;k<=across;k++){
   float edge=2.0f*k/across-1.0f;
   float opacity=1-fabs(edge);
   polyVert_t *v=&rows[cur][k];
   if(flame && across==4 && (k==1 || k==3)){
    edge*=1.56f;
    opacity=.64f;
   }
   if(edge>0 && flame)edge*=1+.48f*flare*(1-t);
   VectorMA(path[j],width*edge,side,v->xyz);
   SoarFadeColor(v,AuraObjectColor(entry,shape->color),AuraObjectFade(entry,stroke->opacity*life,alpha*sqrt(opacity)),entry&&entry->useTint?0:.32f+.59f*opacity);
   v->st[0]=entry&&entry->kind==2?(float)k/across:0;
   v->st[1]=entry&&entry->kind==2?1-t:0;
  }
  if(j)for(k=0;k<across;k++){
   soarBatch[count++]=rows[prev][k];soarBatch[count++]=rows[prev][k+1];
   soarBatch[count++]=rows[cur][k+1];soarBatch[count++]=rows[cur][k];
  }
 }
 trap_R_AddPolysToScene(entry&&entry->kind==2?soarSpikeMaterial:soarMaterial,4,soarBatch,count/4);
 soarPolys+=count/4;
}

/* Anchor the central wake in the rendered flight pose. Older models
 * without foot attachments use the end of their posed body axis. */
static void SoarFeet(centity_t *p,auraState_t *state,float size,vec3_t feet) {
 const refExtEntity_t *body=&p->pe.legsRef;
 const skelBone_t *bone;
 vec3_t sum;
 orientation_t tag;
 int i,axis,count=0;
 VectorClear(sum);
 if(body->renderfx&RF_SKEL){
  for(i=0;i<body->skel.numBones;i++){
   bone=&body->skel.bones[i];
   if(Q_stricmp(bone->name,"lower_foot.L") && Q_stricmp(bone->name,"lower_foot.R")
    && Q_stricmp(bone->name,"foot.L") && Q_stricmp(bone->name,"foot.R"))continue;
   VectorAdd(sum,bone->origin,sum);
   count++;
  }
  if(count){
   VectorCopy(body->origin,feet);
   for(axis=0;axis<3;axis++)VectorMA(feet,sum[axis]/count,body->axis[axis],feet);
   return;
  }
 }else{
  if(CG_GetTagOrientationFromPlayerEntityLegsModel(p,"tag_foot_l",&tag)){
   VectorAdd(sum,tag.origin,sum);
   count++;
  }
  if(CG_GetTagOrientationFromPlayerEntityLegsModel(p,"tag_foot_r",&tag)){
   VectorAdd(sum,tag.origin,sum);
   count++;
  }
  if(count){
   VectorScale(sum,1.0f/count,feet);
   return;
  }
 }
 VectorMA(state->origin,-26*size,state->bodyAxis,feet);
}

static void SoarHead(centity_t *player,auraState_t *state,const vec3_t axis,vec3_t head){
 const refExtEntity_t *body=&player->pe.legsRef;
 int bone,k;
 VectorMA(state->origin,30,axis,head);
 if(body->renderfx&RF_SKEL){
  for(bone=0;bone<body->skel.numBones;bone++){
   if(Q_stricmp(body->skel.bones[bone].name,"tag_head"))continue;
   VectorCopy(body->origin,head);
   for(k=0;k<3;k++)VectorMA(head,body->skel.bones[bone].origin[k],body->axis[k],head);
   break;
  }
 }else{
  orientation_t tag;
  if(CG_GetTagOrientationFromPlayerEntityHeadModel(player,"tag_eyes",&tag))VectorCopy(tag.origin,head);
 }
}

static float SoarModelHeight(centity_t *p,auraState_t *state){
 vec3_t feet,head;
 SoarFeet(p,state,1,feet);
 SoarHead(p,state,state->bodyAxis,head);
 return Distance(head,feet)+8;
}

static float SoarAuthoredSize(centity_t *p,auraState_t *state,auraConfig_t *cfg){
 if(!soarCustom||soarProfile->sizing==AURA_SIZE_LEGACY)return AM_BodySize(p,state,cfg);
 return AuraProfileSize(soarProfile,1,soarProfile->sizing==AURA_SIZE_FIT?SoarModelHeight(p,state):0);
}

static void SoarFootWake(const soarShape_t *shape,const vec3_t feet,float size,float widthScale,float reachScale,int steps,int limit) {
 polyVert_t rows[2][5];
 vec3_t center,eye,tangent,side;
 float t,width,length,alpha,wave,edge;
 int j,k,cur,prev,count=0;
 int across=steps>=12?4:2;
 if(soarPolys+steps*across>limit)return;
 length=shape->reach*1.12f*reachScale;
 for(j=0;j<=steps;j++){
  t=(float)j/steps;
  cur=j&1;prev=1-cur;
  /* The root leaves the boots along current motion. The end follows the
   * recent heading and breaks up into a taper during a turn. */
  VectorMA(feet,-length*t*(1-.70f*t),shape->axis,center);
  VectorMA(center,-length*t*t*.70f,shape->wakeAxis,center);
  wave=sin(shape->phase-t*13);
  VectorMA(center,3*size*t*wave,shape->right,center);
  VectorSubtract(cg.refdef.vieworg,center,eye);
  VectorScale(shape->axis,1-.70f*t,tangent);
  VectorMA(tangent,.70f*t,shape->wakeAxis,tangent);
  CrossProduct(tangent,eye,side);
  if(VectorNormalize(side)<.01f)VectorCopy(shape->right,side);
  width=size*widthScale*(2.7f+6.4f*sin(t*M_PI))*(1-t)*(.91f+.09f*wave);
  alpha=(.74f+.08f*wave)*Com_Clamp(0,1,(1-t)*2.4f);
  for(k=0;k<=across;k++){
   polyVert_t *v=&rows[cur][k];
   edge=2.0f*k/across-1.0f;
   VectorMA(center,width*edge,side,v->xyz);
   SoarFadeColor(v,shape->color,alpha*(1-fabs(edge)),.90f-.46f*fabs(edge));
   v->st[0]=v->st[1]=0;
  }
  if(j)for(k=0;k<across;k++){
   soarBatch[count++]=rows[prev][k];soarBatch[count++]=rows[prev][k+1];
   soarBatch[count++]=rows[cur][k+1];soarBatch[count++]=rows[cur][k];
  }
 }
 trap_R_AddPolysToScene(soarMaterial,4,soarBatch,count/4);
 soarPolys+=count/4;
}

#define SOAR_FLOW_SAMPLES 16
#define SOAR_FLOW_LIFE 320
typedef struct {
 int time;
 vec3_t roots[2];
} soarFlowSample_t;

typedef struct {
 int next, count, lastFrameTime;
 soarFlowSample_t samples[SOAR_FLOW_SAMPLES];
} soarFlow_t;

static soarFlow_t soarFlow[MAX_CLIENTS];

static void SoarFlowWake(int client,const soarShape_t *shape,const vec3_t feet,
 float size,float speed,qboolean reset,int limit) {
 soarFlow_t *history=&soarFlow[client];
 soarFlowSample_t current,*latest;
 polyVert_t rows[2][3];
 vec3_t tangent,view,side,previousSide;
 int rail,age,i,k,slot,row,back,quads=0;
 float strength,fade,width;
 if(reset||cg.time-history->lastFrameTime>120||cg.time<history->lastFrameTime)
  history->count=0;
 history->lastFrameTime=cg.time;
 if(speed<180&&!soarStudioPreview){
  history->count=0;
  return;
 }
 current.time=cg.time;
 for(rail=0;rail<2;rail++){
  VectorMA(feet,(rail?1:-1)*shape->radius*.49f,shape->right,current.roots[rail]);
  VectorMA(current.roots[rail],(rail?1:-1)*2*size,shape->up,current.roots[rail]);
 }
 if(!soarStudioPreview){
  slot=(history->next+SOAR_FLOW_SAMPLES-1)%SOAR_FLOW_SAMPLES;
  latest=&history->samples[slot];
  if(!history->count||cg.time-latest->time>=22){
   history->samples[history->next]=current;
   history->next=(history->next+1)%SOAR_FLOW_SAMPLES;
   if(history->count<SOAR_FLOW_SAMPLES)history->count++;
  }
 }
 strength=soarStudioPreview ? 1 : Com_Clamp(.25f,1,speed/850);
 for(rail=0;rail<2;rail++){
  vec3_t previous;
  VectorCopy(current.roots[rail],previous);
  back=0;
  for(i=0;i<=(soarStudioPreview ? 12 : history->count);i++){
   vec3_t center;
   if(!i){
    VectorCopy(current.roots[rail],center);
    age=0;
    VectorCopy(shape->axis,tangent);
   }else if(soarStudioPreview){
    VectorMA(current.roots[rail],-i*23*size,shape->axis,center);
    VectorMA(center,sin(i*.24f)*i*size,shape->right,center);
    VectorSubtract(previous,center,tangent);
    age=i*24;
   }else{
    slot=(history->next+SOAR_FLOW_SAMPLES-i)%SOAR_FLOW_SAMPLES;
    age=cg.time-history->samples[slot].time;
    if(age>=SOAR_FLOW_LIFE)break;
    VectorCopy(history->samples[slot].roots[rail],center);
    VectorSubtract(previous,center,tangent);
    if(VectorLengthSquared(tangent)<1)continue;
   }
   if(back && (soarPolys+quads+2>limit || quads+2>ARRAY_LEN(soarBatch)/4))break;
   VectorSubtract(cg.refdef.vieworg,center,view);
   CrossProduct(tangent,view,side);
   if(VectorNormalize(side)<.01f)VectorCopy(shape->right,side);
   if(back && DotProduct(side,previousSide)<0)VectorScale(side,-1,side);
   VectorCopy(side,previousSide);
   fade=1-(float)age/SOAR_FLOW_LIFE;
   width=size*(1.1f+1.5f*fade)*(.12f+.88f*Com_Clamp(0,1,age/65.0f));
   row=back&1;
   for(k=0;k<3;k++){
    polyVert_t *v=&rows[row][k];
    VectorMA(center,(k-1)*width,side,v->xyz);
    SoarFadeColor(v,shape->color,k==1 ? .84f*strength*fade*fade*Com_Clamp(0,1,age/65.0f) : 0,.88f);
    v->st[0]=v->st[1]=0;
   }
   if(back)for(k=0;k<2;k++){
    polyVert_t *quad=&soarBatch[quads*4];
    quad[0]=rows[1-row][k];
    quad[1]=rows[1-row][k+1];
    quad[2]=rows[row][k+1];
    quad[3]=rows[row][k];
    quads++;
   }
   VectorCopy(center,previous);
   back++;
  }
 }
 if(quads){
  trap_R_AddPolysToScene(soarMaterial,4,soarBatch,quads);
  soarPolys+=quads;
 }
}

/* Overlapping, open 3D sheets. Both ends of every sheet fade; the swept
 * tips trail the pressure edge and leave gaps instead of enclosing the body. */
static void SoarDomePoint(const soarPath_t *entry,const soarShape_t *shape,vec3_t point) {
 vec3_t uvw,result;
 uvw[0]=(point[0]/shape->reach+.2f)/1.2f;
 uvw[1]=(point[1]/shape->radius+1.3f)/2.6f;
 uvw[2]=(point[2]/shape->radius+1.3f)/2.6f;
 AuraCagePoint(entry,uvw,result);
 VectorSet(point,result[0]*shape->reach,result[1]*shape->radius,result[2]*shape->radius);
}

/* Polar aura mask with two independently advected flow fields.
 * Camera-facing contour, translucent center, emission bands and dynamic light. */
static int soarEmitterLimit;
static vec3_t soarEmitterColor;
static void SoarEmitterQuad(qhandle_t material,polyVert_t *v){
 int k;if(soarPolys>=soarEmitterLimit)return;
 for(k=0;k<4;k++)SoarFadeColor(&v[k],soarEmitterColor,v[k].modulate[3]/255.0f,0);
 SoarAddQuad(material,v);soarPolys++;
}
static void SoarGlowQuad(qhandle_t material,polyVert_t *v){
 if(soarPolys>=soarEmitterLimit)return;
 SoarAddQuad(material,v);
 soarPolys++;
}

static void SoarInnerGlow(const auraState_t *state,const soarShape_t *shape,int limit){
 if(!soarCustom||soarProfile->glowAlpha<=0)return;
 soarEmitterLimit=limit;
 AuraDrawGlow(soarProfile,state->origin,shape->axis,&cg.refdef,shape->radius,shape->reach,soarRenderOpacity,
  soarVfxMaterial,SoarGlowQuad);
 SoarFlushQuads();
}

static void SoarEmitter(const soarShape_t *shape,const soarPath_t *entry,int index,int limit){
 vec3_t points[3],local;int i;
 soarEmitterLimit=limit;VectorCopy(AuraObjectColor(entry,shape->color),soarEmitterColor);
 for(i=0;i<3;i++){
  VectorSet(local,entry->points[i][0]*shape->reach,entry->points[i][1]*shape->radius,entry->points[i][2]*shape->radius);
  if(soarProfile->hasGroup||soarProfile->hasWarp)SoarGroupPoint(local,shape->reach,shape->radius);
  VectorMA(shape->nose,-local[0],shape->axis,points[i]);
  VectorMA(points[i],local[1],shape->right,points[i]);VectorMA(points[i],local[2],shape->up,points[i]);
 }
 AA_EmitterRender(entry->kind,entry->style.width,entry->style.opacity,entry->vfx[0],points,cg.refdef.vieworg,shape->color,cg.time,index,entry,SoarEmitterQuad);
 SoarFlushQuads();
}
static qboolean SoarCrowdDetail(const centity_t *player) {
 int client=player->currentState.clientNum;
 return !soarStudioPreview && CG_SecondaryFighter(client);
}

/* An axis-aligned cage followed by group scale, rotation and translation
 * is affine. Transform three points once per layer, then interpolate before
 * the nonlinear wind and floor effects. Warped cages keep the full path. */
static void SoarVfxTransform(const soarPath_t *entry,const soarShape_t *shape,
 const vec3_t referenceCenter,const vec3_t center,const vec3_t up,const vec3_t right,
 float fitUp,float fitRight,vec3_t point){
 vec3_t delta,local;
 VectorSubtract(point,shape->nose,delta);
 VectorSet(local,-DotProduct(delta,shape->axis),DotProduct(delta,shape->right),DotProduct(delta,shape->up));
 SoarDomePoint(entry,shape,local);
 if(soarProfile->hasGroup||soarProfile->hasWarp)SoarGroupPoint(local,shape->reach,shape->radius);
 VectorMA(shape->nose,-local[0],shape->axis,point);
 VectorMA(point,local[1],shape->right,point);
 VectorMA(point,local[2],shape->up,point);
 VectorSubtract(point,referenceCenter,delta);
 VectorMA(point,DotProduct(delta,up)*fitUp,up,point);
 VectorMA(point,DotProduct(delta,right)*fitRight,right,point);
 VectorSubtract(center,referenceCenter,delta);VectorAdd(point,delta,point);
}

/* Several shipped outlines use identical dynamic lights, including their
 * origin. One copy per pass avoids repeated world lighting on mobile. */
static float soarLightRadius;
static vec3_t soarLightPosition,soarLightColor;
static void SoarSetFillDetail(auraFillFrame_t *fill,const centity_t *player){
 if(SoarCrowdDetail(player))fill->sliceStep=4;
 else if(SoarMobile()){
  int step=cg_mobileAura.integer>=2?1:cg_mobileAura.integer==1?2:4;
  if(player->currentState.clientNum!=cg.predictedPlayerState.clientNum&&step<4)step*=2;
  fill->sliceStep=step;
 }
}

static void SoarVfxAura(centity_t *player,auraState_t *state,const soarShape_t *shape,const soarPath_t *entry,const soarPath_t *motion,int detail,int limit,int layersLeft){
 vec3_t point,view,light,feet,head,delta;
 const refExtEntity_t *body=&player->pe.legsRef;
 int k;
 float lo,hi,headAt,feetAt;
 int prev,cur,slices;
 float phase=AuraMotionPhase(motion,cg.time),alpha,width;
 if(soarPolys+6>limit)return;
 width=entry->style.width/.26f;
 if(soarPodPass){
  VectorMA(state->origin,58,shape->axis,head);
  VectorMA(state->origin,-58,shape->axis,feet);
 }else if(SoarMobile()&&soarProfile->sizing!=AURA_SIZE_LEGACY){
  /* Already measured for this pose, including the fallback for missing tags. */
  float height=AURA_REFERENCE_HEIGHT*shape->size;
  VectorMA(state->origin,height*.45f,shape->axis,head);
  VectorMA(state->origin,-height*.55f,shape->axis,feet);
 }else{
 SoarFeet(player,state,AM_BodySize(player,state,&state->configurations[cgs.clientinfo[player->currentState.clientNum].tierCurrent]),feet);
 SoarHead(player,state,shape->normal?shape->axis:state->bodyAxis,head);
 if(soarProfile->sizing!=AURA_SIZE_LEGACY){
  float height=AURA_REFERENCE_HEIGHT*SoarAuthoredSize(player,state,&state->configurations[cgs.clientinfo[player->currentState.clientNum].tierCurrent]);
  VectorMA(state->origin,height*.45f,shape->axis,head);
  VectorMA(state->origin,-height*.55f,shape->axis,feet);
 }
 }
 VectorSubtract(head,shape->nose,delta);headAt=-DotProduct(delta,shape->axis)/shape->reach;
 VectorSubtract(feet,shape->nose,delta);feetAt=-DotProduct(delta,shape->axis)/shape->reach;
 lo=(headAt<feetAt?headAt:feetAt)-.075f;
 hi=(headAt>feetAt?headAt:feetAt)+.065f;
 if(hi-lo<.15f){lo=.20f;hi=.85f;}
 {
  vec3_t center,referenceCenter,up,right,direction,base,radialX,radialY;
  qboolean mobile=SoarMobile();
  qboolean affine=mobile && entry->axisAlignedCage && !soarProfile->hasWarp;
  float fitUp,fitRight,bandAt[6];
  int n=0;
  const float *ink=auraVfxInk;
  polyVert_t edgeRows[2][6];
  float length,halfHeight,halfWidth,theta,spike,r,vertical,horizontal,strength,band;
  static const int crowdBands[]={0,2,3,5};
  int segment,across,slot,bandCount=ARRAY_LEN(auraVfxBands);
  qboolean secondary=SoarCrowdDetail(player);
  slices=AuraVfxSlices(limit-soarPolys,layersLeft,detail);
  /* Retain every authored contour, both bright peaks and the two soft
   * edges. In the compact gradient the outer stops preserve integrated
   * opacity of the six-stop profile. Custom fade floors keep all stops. */
  if(mobile){
   int cap=cg_mobileAura.integer>=2?80:cg_mobileAura.integer==1?48:28;
   if(player->currentState.clientNum!=cg.predictedPlayerState.clientNum)cap/=2;
   if(slices>cap)slices=cap;
   if(cg_mobileAura.integer<2 && entry->edgeFade==1)bandCount=ARRAY_LEN(crowdBands);
  }
  if(secondary){if(slices>20)slices=20;bandCount=ARRAY_LEN(crowdBands);}
  for(slot=0;slot<bandCount;slot++){
   across=bandCount==ARRAY_LEN(crowdBands)?crowdBands[slot]:slot;
   if(affine){
    polyVert_t *sample=&edgeRows[0][slot];
    AM_Color(sample,AuraObjectColor(entry,shape->color),1,entry->useTint?0:across<3?.05f:.15f);
    sample->st[0]=sample->st[1]=0;
    VectorClear(sample->xyz);
    edgeRows[1][slot]=*sample;
   }
   bandAt[slot]=AuraVfxBand(across,entry->vfx[5]);
   if(mobile&&!secondary&&bandCount==ARRAY_LEN(crowdBands)){
    if(!slot)bandAt[slot]=1-.07366667f*entry->vfx[5];
    if(slot==3)bandAt[slot]=1+.0925f*entry->vfx[5];
   }
  }
  VectorAdd(head,feet,center);VectorScale(center,.5f,center);
  VectorCopy(center,referenceCenter);
  VectorSubtract(head,feet,direction);length=VectorLength(direction);
  if(shape->normal)VectorSet(direction,0,0,length);
  if(length<1)return;
  VectorSubtract(cg.refdef.vieworg,center,view);VectorNormalize(view);
  VectorMA(direction,-DotProduct(direction,view),view,up);
  if(VectorNormalize(up)<length*.12f){
   VectorMA(shape->up,-DotProduct(shape->up,view),view,up);
   if(VectorNormalize(up)<.01f)MakeNormalVectors(view,up,right);
  }
  CrossProduct(up,view,right);VectorNormalize(right);
  if(soarPodPass){
   halfHeight=78;
   halfWidth=72*Com_Clamp(.94f,1.25f,width);
  }else if(soarProfile->sizing!=AURA_SIZE_LEGACY){
   halfHeight=length*.64f;
   halfWidth=halfHeight*.68f*width;
   VectorSet(soarFitInspect[player->currentState.clientNum],length,halfHeight,halfWidth);
  }else
  /* Fit the animated silhouette in this view, not the unprojected
   * head-to-foot length: leaning and foreshortening otherwise enlarge it. */
  {
   static const char *fitBones[]={"tag_head","upper_spine.02","lower_pelvis",
    "lower_shin.L","lower_shin.R","lower_foot.L","lower_foot.R",
    "upper_forearm.L","upper_forearm.R","upper_hand.L","upper_hand.R"};
   typedef struct {int time; float height,width;vec3_t offset;} fit_t;
   static fit_t fits[MAX_CLIENTS];
   fit_t *fit=&fits[player->currentState.clientNum];
   vec3_t posed,offset;
   float minU,maxU,minR,maxR,a,b,blend;
   int i,j,elapsed;
   VectorSubtract(head,center,delta);
   minU=maxU=DotProduct(delta,up);minR=maxR=DotProduct(delta,right);
   VectorSubtract(feet,center,delta);
   a=DotProduct(delta,up);b=DotProduct(delta,right);
   if(a<minU)minU=a;if(a>maxU)maxU=a;
   if(b<minR)minR=b;if(b>maxR)maxR=b;
   if(body->renderfx&RF_SKEL)for(i=0;i<body->skel.numBones;i++){
    for(j=0;j<ARRAY_LEN(fitBones);j++)if(!Q_stricmp(body->skel.bones[i].name,fitBones[j]))break;
    if(j==ARRAY_LEN(fitBones))continue;
    VectorCopy(body->origin,posed);
    for(k=0;k<3;k++)VectorMA(posed,body->skel.bones[i].origin[k],body->axis[k],posed);
    VectorSubtract(posed,center,delta);a=DotProduct(delta,up);b=DotProduct(delta,right);
    if(a<minU)minU=a;if(a>maxU)maxU=a;
    if(b<minR)minR=b;if(b>maxR)maxR=b;
   }
   halfHeight=(maxU-minU)*.60f+length*.10f;
   halfWidth=(maxR-minR)*.60f+length*.17f;
   if(shape->normal&&halfHeight<length*.64f)halfHeight=length*.64f;
   if(halfHeight<length*.20f)halfHeight=length*.20f;
   if(halfWidth<length*.22f)halfWidth=length*.22f;
   VectorMA(center,(minU+maxU)*.5f,up,center);
   VectorMA(center,(minR+maxR)*.5f,right,center);
   VectorSubtract(center,state->origin,offset);
   elapsed=cg.time-fit->time;
   blend=Com_Clamp(0,1,elapsed/90.0f);
   if(!fit->time||elapsed<0||elapsed>200)blend=1;
   fit->height+=(halfHeight-fit->height)*blend;
   fit->width+=(halfWidth-fit->width)*blend;
   for(k=0;k<3;k++)fit->offset[k]+=(offset[k]-fit->offset[k])*blend;
   fit->time=cg.time;
   VectorAdd(state->origin,fit->offset,center);
   halfHeight=fit->height;halfWidth=fit->width*width;
   VectorSet(soarFitInspect[player->currentState.clientNum],length,halfHeight,halfWidth);
  }
  /* Place the image behind the fighter; the body retains correct depth. */
  VectorMA(center,-length*.10f,view,center);
  VectorMA(referenceCenter,-length*.10f,view,referenceCenter);
  fitUp=halfHeight/(length*.64f)-1;
  fitRight=halfWidth/(length*.64f*.68f*width)-1;
  if(affine){
   float scale=soarRenderLeaving?1+.18f*(1-soarRenderOpacity):.86f+.14f*soarRenderOpacity;
   VectorCopy(referenceCenter,base);
   VectorMA(referenceCenter,length*.64f*.68f*width,right,radialX);
   VectorMA(referenceCenter,length*.64f,up,radialY);
   SoarVfxTransform(entry,shape,referenceCenter,center,up,right,fitUp,fitRight,base);
   SoarVfxTransform(entry,shape,referenceCenter,center,up,right,fitUp,fitRight,radialX);
   SoarVfxTransform(entry,shape,referenceCenter,center,up,right,fitUp,fitRight,radialY);
   VectorSubtract(radialX,base,radialX);
   VectorSubtract(radialY,base,radialY);
   VectorScale(radialX,scale,radialX);
   VectorScale(radialY,scale,radialY);
   VectorSubtract(base,soarRenderOrigin,delta);
   VectorMA(soarRenderOrigin,scale,delta,base);
  }
  for(segment=0;segment<=slices;segment++){
   cur=segment&1;prev=1-cur;
   theta=segment*2*M_PI/slices;
   AuraVfxSample(theta,phase,entry,motion,&spike,&strength);
   vertical=cos(theta);
   horizontal=sin(theta)*(1-.30f*Com_Clamp(0,1,vertical));
   for(slot=0;slot<bandCount;slot++){
    polyVert_t *v=&edgeRows[cur][slot];
    across=bandCount==ARRAY_LEN(crowdBands)?crowdBands[slot]:slot;
    band=bandAt[slot];r=band+spike*(.25f+.75f*band);
    /* Apply authored cage deformation in its original reference frame.
     * Fitting first would extrapolate small user warps into huge spikes. */
    if(affine){
     VectorMA(base,horizontal*r,radialX,v->xyz);
     VectorMA(v->xyz,vertical*r+spike*.7f*band,radialY,v->xyz);
    }else{
     VectorMA(referenceCenter,horizontal*length*.64f*.68f*width*r,right,v->xyz);
     VectorMA(v->xyz,(vertical*r+spike*.7f*band)*length*.64f,up,v->xyz);
     SoarVfxTransform(entry,shape,referenceCenter,center,up,right,fitUp,fitRight,v->xyz);
    }
    alpha=entry->style.opacity*ink[across]*strength*entry->vfx[3]*Com_Clamp(0,1,(vertical+1)*6);
    if(affine){
     if(amWindActive)AM_WindPoint(v->xyz);
     alpha=AuraObjectFade(entry,entry->style.opacity,alpha)*soarRenderOpacity;
     v->modulate[3]=(byte)(255*Com_Clamp(0,1,alpha));
     if(soarFillCapture)AuraFillSample(soarFillCapture,v);
    }else{
     SoarFadeColor(v,AuraObjectColor(entry,shape->color),AuraObjectFade(entry,entry->style.opacity,alpha),entry->useTint?0:across<3?.05f:.15f);
     v->st[0]=0;v->st[1]=0;
    }
   }
   if(segment){
    if(soarPolys+bandCount-1>limit)break;
    if(n+4*(bandCount-1)>ARRAY_LEN(soarBatch)){
     trap_R_AddPolysToScene(soarVfxMaterial,4,soarBatch,n/4);
     n=0;
    }
    for(across=0;across<bandCount-1;across++){
     soarBatch[n++]=edgeRows[prev][across];
     soarBatch[n++]=edgeRows[prev][across+1];
     soarBatch[n++]=edgeRows[cur][across+1];
     soarBatch[n++]=edgeRows[cur][across];
    }
    soarPolys+=bandCount-1;
    if(!mobile){trap_R_AddPolysToScene(soarVfxMaterial,4,soarBatch,n/4);n=0;}
   }
  }
  if(n)trap_R_AddPolysToScene(soarVfxMaterial,4,soarBatch,n/4);
 }
 if(entry->vfx[4]>0&&entry->vfx[3]>0){
  const float *color=AuraObjectColor(entry,shape->color);
  VectorSet(point,shape->reach*(lo+hi)*.5f,0,0);
  SoarDomePoint(entry,shape,point);
  if(soarProfile->hasGroup||soarProfile->hasWarp)SoarGroupPoint(point,shape->reach,shape->radius);
  VectorMA(shape->nose,-point[0],shape->axis,light);
  VectorMA(light,point[1],shape->right,light);
  VectorMA(light,point[2],shape->up,light);
  if(SoarMobile() && cg_mobileAura.integer<2){
   vec3_t rgb;
   VectorScale(color,entry->vfx[3]*soarRenderOpacity,rgb);
   if(soarLightRadius==entry->vfx[4] && DistanceSquared(light,soarLightPosition)<.0001f
    && DistanceSquared(rgb,soarLightColor)<.000001f)return;
   VectorCopy(light,soarLightPosition);
   VectorCopy(rgb,soarLightColor);
   soarLightRadius=entry->vfx[4];
  }
  trap_R_AddLightToScene(light,entry->vfx[4],color[0]*entry->vfx[3]*soarRenderOpacity,
   color[1]*entry->vfx[3]*soarRenderOpacity,color[2]*entry->vfx[3]*soarRenderOpacity);
 }
}

static void SoarPressureFront(const soarShape_t *shape,int detail,int limit,const soarPath_t *entry,int layersLeft) {
 static const float start[]={.05f,.74f,1.50f,2.42f,3.25f,4.08f,4.96f,5.68f};
 static const float span[]={.63f,.52f,.65f,.70f,.48f,.73f,.52f,.45f};
 static const float axial[]={.015f,-.15f,-.05f,-.020f,-.17f,-.04f,-.11f,-.085f};
 static const float radii[]={.82f,1.02f,1.10f,.97f,.76f,1.15f,1.01f,1.08f};
 static const float ring[]={0,.24f,.35f,.46f,.60f,1};
 static const float ink[]={0,.31f,.96f,.41f,.13f,0};
 vec3_t radial,normal,toEye,sample;
 polyVert_t rows[2][ARRAY_LEN(ring)];
 int ringQuads=ARRAY_LEN(ring)-1;
 int slices=detail>=12 ? 10 : 5;
 int sheet,column,i,side,count,sheets=ARRAY_LEN(start);
 int allowance=(limit-soarPolys)/(layersLeft>0?layersLeft:1);
 float progress,angle,edge,t,bend,spread,rim,alpha,tip;
 slices=(int)Com_Clamp(1,slices,allowance/(sheets*ringQuads));
 sheets=(int)Com_Clamp(1,sheets,allowance/(slices*ringQuads));
 for(sheet=0;sheet<sheets;sheet++){
  if(soarPolys+slices*ringQuads>limit)break;
  count=0;
  for(column=0;column<=slices;column++){
   progress=(float)column/slices;
   angle=start[sheet]+span[sheet]*progress+.12f*sin(shape->phase*.32f+sheet*1.8f);
   edge=sin(progress*M_PI);
   tip=sin(progress*M_PI)*(.82f+.18f*cos(progress*22+sheet));
   /* Fine ridges travel around each surface, and the back fans into tips. */
   bend=.105f*sin(progress*20-shape->phase*1.4f+sheet)
       +.045f*sin(progress*35+shape->phase);
   side=column&1;
   VectorScale(shape->right,cos(angle),radial);
   VectorMA(radial,sin(angle),shape->up,radial);
   for(i=0;i<ARRAY_LEN(ring);i++){
    polyVert_t *v=&rows[side][i];
    t=ring[i];
    /* Widen within the original parameter domain. Extrapolating t below
     * zero folded the front across its nose and outside its control cage. */
    if(entry){
     float ratio=entry->style.width/.26f;
     if(t<.35f){
      float q=t/.35f;
      t=.35f*q/(ratio+(1-ratio)*q);
     }else{
      float q=(t-.35f)/.65f;
      t=.35f+.65f*ratio*q/(1+(ratio-1)*q);
     }
    }
    spread=radii[sheet]*(.29f+.78f*sin(t*1.70f)+bend*t);
    VectorSet(sample,shape->reach*(-axial[sheet]+t*t*(.27f+.43f*tip+bend)),0,0);
    sample[1]=shape->radius*spread*cos(angle);
    sample[2]=shape->radius*spread*sin(angle);
    if(entry)SoarDomePoint(entry,shape,sample);
    if(soarProfile->hasGroup||soarProfile->hasWarp)
     SoarGroupPoint(sample,shape->reach,shape->radius);
    VectorMA(shape->nose,-sample[0],shape->axis,v->xyz);
    VectorMA(v->xyz,sample[1],shape->right,v->xyz);
    VectorMA(v->xyz,sample[2],shape->up,v->xyz);
    VectorMA(radial,1.05f-t,shape->axis,normal);
    VectorNormalize(normal);
    VectorSubtract(cg.refdef.vieworg,v->xyz,toEye);
    VectorNormalize(toEye);
    rim=1-fabs(DotProduct(normal,toEye));
    alpha=ink[i]*edge*(.32f+.68f*rim)*(.83f+.17f*sin(shape->phase*1.3f+sheet));
    if(t>.35f)alpha*=.55f+.45f*tip;
    if(entry)alpha*=entry->style.opacity;
    SoarFadeColor(v,AuraObjectColor(entry,shape->color),AuraObjectFade(entry,entry?entry->style.opacity:alpha,alpha),entry&&entry->useTint?0:.55f+.35f*rim);
    v->st[0]=v->st[1]=0;
   }
   if(column)for(i=0;i<ringQuads;i++){
    soarBatch[count++]=rows[1-side][i];
    soarBatch[count++]=rows[1-side][i+1];
    soarBatch[count++]=rows[side][i+1];
    soarBatch[count++]=rows[side][i];
   }
  }
  trap_R_AddPolysToScene(soarMaterial,4,soarBatch,count/4);
  soarPolys+=count/4;
 }
}

/* The editor projects the currently posed fighter in the same coordinates
 * as its stroke grid. This is only written by the isolated studio scene. */
static void SoarStudioBody(centity_t *p,auraState_t *state,const soarShape_t *shape,float size){
 static const char *names[]={
  "tag_head","upper_spine.02","lower_pelvis",
  "lower_shin.L","lower_shin.R","lower_foot.L","lower_foot.R",
  "upper_forearm.L","upper_forearm.R","upper_hand.L","upper_hand.R"
 };
 static int nextWrite;
 vec3_t points[ARRAY_LEN(names)],feet,d;
 const refExtEntity_t *body=&p->pe.legsRef;
 fileHandle_t file;
 char data[768];
 int i,j,k;
 if(cg.time<nextWrite&&cg.time+250>=nextWrite)return;
 nextWrite=cg.time+200;
 SoarFeet(p,state,size,feet);
 VectorMA(state->origin,22*size,state->bodyAxis,points[0]);
 VectorMA(state->origin,13*size,state->bodyAxis,points[1]);
 VectorCopy(state->origin,points[2]);
 for(i=3;i<7;i++){
  VectorMA(feet,i<5?10*size:0,state->bodyAxis,points[i]);
  VectorMA(points[i],(i%2?-1:1)*5*size,shape->right,points[i]);
 }
 for(i=7;i<11;i++){
  VectorMA(state->origin,(i<9?1:-9)*size,state->bodyAxis,points[i]);
  VectorMA(points[i],(i%2?-1:1)*11*size,shape->right,points[i]);
 }
 if(body->renderfx&RF_SKEL)for(i=0;i<body->skel.numBones;i++){
  const skelBone_t *bone=&body->skel.bones[i];
  for(j=0;j<ARRAY_LEN(names);j++){
   if(Q_stricmp(bone->name,names[j]))continue;
   VectorCopy(body->origin,points[j]);
   for(k=0;k<3;k++)VectorMA(points[j],bone->origin[k],body->axis[k],points[j]);
   break;
  }
 }
 Com_sprintf(data,sizeof(data),"body3 %s %d %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f\n",
  cgs.clientinfo[p->currentState.clientNum].modelName,CG_PlayerModelTier(p),
  size/shape->reach,size/shape->radius,size,
  -shape->axis[0],-shape->axis[1],-shape->axis[2],
  shape->right[0],shape->right[1],shape->right[2],
  shape->up[0],shape->up[1],shape->up[2],SoarModelHeight(p,state));
 for(i=0;i<ARRAY_LEN(names);i++){
  VectorSubtract(points[i],shape->nose,d);
  Q_strcat(data,sizeof(data),va("%.4f %.4f %.4f\n",-DotProduct(d,shape->axis)/shape->reach,
   DotProduct(d,shape->right)/shape->radius,DotProduct(d,shape->up)/shape->radius));
 }
 trap_FS_FOpenFile("studio/soar-body.cfg",&file,FS_WRITE);
 if(file){trap_FS_Write(data,strlen(data),file);trap_FS_FCloseFile(file);}
}

static void SoarModelOutline(centity_t *p,const soarPath_t *entry,const vec3_t color,float distance);

static void SoarBeginFill(auraFillFrame_t *fill,const auraState_t *state,const soarShape_t *shape){
 AuraFillBegin(fill,state->origin,shape->axis,&cg.refdef,shape->radius,shape->reach);
 if(!soarStudioPreview && fill->eye[2]>.12f){
  vec3_t ground;
  trace_t tr;
  VectorCopy(state->origin,ground);
  ground[2]-=fill->depth+shape->reach*.55f;
  trap_CM_BoxTrace(&tr,state->origin,ground,NULL,NULL,0,CONTENTS_SOLID);
  if(!tr.startsolid && tr.fraction<1 && tr.plane.normal[2]>.35f)
   AuraFillSetFloor(fill,tr.endpos,tr.plane.normal);
 }
 soarFillCapture=fill;
}

static void SoarFinishFill(auraFillFrame_t *fill,const soarShape_t *shape,int limit,qboolean includeLegacy,const soarPath_t *firstVfx,const soarPath_t *motion){
 int i;
 soarFillCapture=NULL;
 soarEmitterLimit=limit;
 if(includeLegacy)AuraDrawFill(fill,NULL,qtrue,soarProfile->glowColor,soarProfile->glowAlpha*soarRenderOpacity,
  shape->axis,shape->right,shape->up,soarVfxMaterial,NULL,cg.time,qfalse,SoarGlowQuad);
 for(i=0;i<soarProfile->count;i++){
  const soarPath_t *entry=&soarProfile->strokes[i];
  if(entry->kind!=11||soarPolys>=limit)continue;
  AuraDrawFill(fill,entry,entry->vfx[0]!=0,entry->vfx[1]?&entry->vfx[2]:shape->color,
   entry->style.opacity*soarRenderOpacity,shape->axis,shape->right,shape->up,soarVfxMaterial,
   firstVfx?motion:entry,cg.time,firstVfx!=NULL,SoarGlowQuad);
 }
 SoarFlushQuads();
}

static void SoarAura(centity_t *p,auraState_t *s,auraConfig_t *cfg,qboolean flightPass,int limit){
 soarShape_t shape;
 auraFillFrame_t fill;
 const soarPath_t *firstVfx,*motion;
 qboolean hasFill;
 vec3_t feet;
 int client=p->currentState.clientNum;
 amHistory_t *h=&soarHistory[client];
 float distance,speed,size,blend;
 int flames,lines,steps,forks,i;
 qboolean local=client==cg.predictedPlayerState.clientNum;
 qboolean flow=soarCustom&&soarProfile->flow;
 qboolean reset;
 if(!cfg->showAura || (local&&!cg.renderingThirdPerson))return;
 distance=Distance(cg.refdef.vieworg,p->lerpOrigin);
 if(distance>2600)return;
 if(soarPolys>=limit)return;
 shape.normal=qfalse;
 if(local&&!soarStudioPreview&&!soarPodPass)speed=VectorNormalize2(cg.predictedPlayerState.velocity,shape.axis);
 else speed=VectorNormalize2(p->currentState.pos.trDelta,shape.axis);
 if(speed<10)AngleVectors(p->lerpAngles,shape.axis,NULL,NULL);
 reset=AM_HistoryBroken(p,h);
 if(reset)VectorCopy(shape.axis,h->axis);
 else if(cg.time>h->time){
  blend=Com_Clamp(0,1,(cg.time-h->time)/100.0f);
  VectorScale(h->axis,1-blend,h->axis);
  VectorMA(h->axis,blend,shape.axis,h->axis);
  if(VectorNormalize(h->axis)<.1f)VectorCopy(shape.axis,h->axis);
 }
 h->time=cg.time;h->teleport=p->currentState.eFlags&EF_TELEPORT_BIT;
 VectorCopy(p->lerpOrigin,h->origin);
 VectorCopy(h->axis,shape.wakeAxis);
 AngleVectors(p->lerpAngles,NULL,shape.right,NULL);
 VectorMA(shape.right,-DotProduct(shape.right,shape.axis),shape.axis,shape.right);
 if(VectorNormalize(shape.right)<.1f)MakeNormalVectors(shape.axis,shape.right,shape.up);
 else CrossProduct(shape.right,shape.axis,shape.up);
 size=soarPodPass?2.5f:SoarAuthoredSize(p,s,cfg);
 shape.size=size;
 shape.radius=soarPodPass?83:SoarAuthoredFlightRadius(p,s->origin,shape.axis,size,cfg)*1.30f;
 VectorMA(s->origin,(soarCustom?soarProfile->nose:46)*size,shape.axis,shape.nose);
 shape.reach=size*(124+Com_Clamp(0,1,speed/4400)*54);
 if(soarCustom){shape.radius*=soarProfile->radius;shape.reach*=soarProfile->reach;}
 shape.phase=cg.time*.011f+client*1.9f;
 if(soarStudioPreview)SoarStudioBody(p,s,&shape,size);
 VectorCopy(cfg->auraColor,shape.color);
 /* Neutral ki reads white. Colored forms keep their tint at the edge. */

 if(shape.color[0]>.76f && shape.color[1]>.76f && shape.color[2]>.76f)VectorSet(shape.color,.93f,.96f,1.0f);
 flames=ARRAY_LEN(soarFlames);lines=ARRAY_LEN(soarFilaments);forks=ARRAY_LEN(soarForks);steps=SOAR_STROKE_STEPS;
 if(distance>620 || cg_particlesQuality.integer<1){flames=6;lines=4;forks=0;steps=9;}
 if(distance>1350 || (!local && soarPolys+1040>limit)){
  flames=4;lines=2;forks=0;steps=6;
 }
 SoarInnerGlow(s,&shape,soarPolys+(limit-soarPolys)/4);
 soarLightRadius=0;
 firstVfx=soarCustom?AuraFirstLayer(soarProfile,6):NULL;
 motion=firstVfx?AuraVfxMotionSource(soarProfile,firstVfx):NULL;
 hasFill=soarCustom&&AuraHasFill(soarProfile,qfalse);
 if(hasFill){SoarBeginFill(&fill,s,&shape);SoarSetFillDetail(&fill,p);}
 if(firstVfx)soarFillCapture=NULL;
 if(flow && soarProfile->pressureFront)
  SoarPressureFront(&shape,steps,limit,NULL,1);
 soarFillCapture=NULL;
 if((p->currentState.playerBitFlags&usingSoar)||soarRenderLeaving||(flow&&soarStudioPreview)){
  if((!firstVfx||limit-soarPolys>=SOAR_MIN_REMOTE_POLYS+100)&&(flow||!soarCustom||soarProfile->footWidth>0)){
   if(soarPodPass)VectorMA(s->origin,-54,shape.axis,feet);
   else SoarFeet(p,s,size,feet);
   VectorMA(feet,-3.5f*size,shape.axis,feet);
   if(!soarCustom||soarProfile->footWidth>0)
    SoarFootWake(&shape,feet,size,soarCustom?soarProfile->footWidth:1,
     soarCustom?soarProfile->footReach:1,steps,limit);
   if(flow)
    SoarFlowWake(client,&shape,feet,size,speed,reset,firstVfx?limit-SOAR_MIN_REMOTE_POLYS:limit);
  }
 }
 if(soarCustom){
  int stride=steps>=12?1:(steps>=9?2:4);
  if(steps>=12 && soarProfile->count>22)steps=11;
  else if(steps>=12 && soarProfile->count>16)steps=12;
  if(soarProfile->count>0){
   int available=(limit-soarPolys)/soarProfile->count;
   if(steps>=12&&available<steps*4)steps=11;
   if(steps*2>available)steps=available/2;
   if(steps<2)steps=2;
  }
  for(i=0;i<soarProfile->count;i++){
   const soarPath_t *entry=&soarProfile->strokes[i];
   const soarStroke_t *stroke=&entry->style;
   if(entry->kind==AURA_OBJECT_OUTLINE){
    if(!soarPodPass&&(flightPass||!(p->currentState.playerBitFlags&usingSoar)))SoarModelOutline(p,entry,shape.color,distance);
    continue;
   }
   if(entry->kind==5||entry->kind==11)continue;
   soarFillCapture=hasFill&&(!firstVfx||entry==firstVfx)&&entry->kind<7?&fill:NULL;
   if(entry->kind>=7){
    SoarEmitter(&shape,entry,i,limit);
    continue;
   }
   if(entry->kind==6){
    if(entry!=firstVfx && SoarCrowdDetail(p))continue;
    SoarVfxAura(p,s,&shape,entry,entry==firstVfx?motion:entry,steps,limit,soarProfile->count-i);
    continue;
   }
   if(entry->kind==4){
    SoarPressureFront(&shape,steps,limit,entry,soarProfile->count-i);
    continue;
   }
   if(soarPolys+steps*(steps>=12?4:2)>limit)break;
   SoarStroke(&shape,stroke,steps,entry,limit);
  }
 }else{
  for(i=0;i<flames;i++)SoarStroke(&shape,&soarFlames[i],steps,NULL,limit);
  for(i=0;i<lines;i++)SoarStroke(&shape,&soarFilaments[i],steps,NULL,limit);
  for(i=0;i<forks;i++)SoarStroke(&shape,&soarForks[i],12,NULL,limit);
 }
 if(hasFill)SoarFinishFill(&fill,&shape,limit,qfalse,firstVfx,motion);
}

/* Transform the retained normal bands in their original renderer. Motion,
 * material, fine currents and tier tint come from the game's normal aura. */
static void NormalBandEdit(int lobe,int count,float t,float u,float size,const vec3_t origin,
 const vec3_t axis,const vec3_t right,const vec3_t forward,vec3_t point,float *alpha) {
 const soarPath_t *entry=normalBands[lobe*normalBandCount/count];
 const soarStroke_t *stroke=&entry->style;
 vec3_t delta,local,pivot,rotated;
 float defaultAngle=lobe*2*M_PI/count;
 float defaultLength=18+14*(.5f+.5f*sin(lobe*2.1f));
 float angle,spread,reach=116*size*soarProfile->reach,radius=20*size*soarProfile->radius;
 int i;
 VectorSubtract(point,origin,delta);
 local[0]=-DotProduct(delta,axis);
 local[1]=DotProduct(delta,right);local[2]=DotProduct(delta,forward);
 spread=sqrt(local[1]*local[1]+local[2]*local[2])*stroke->radius*soarProfile->radius;
 angle=defaultAngle+AngleSubtract(atan2(local[2],local[1])*180/M_PI,defaultAngle*180/M_PI)*M_PI/180;
 angle=angle-defaultAngle+stroke->angle+stroke->turn*t*t
  +(u-.5f)*(2.8f+1.4f*sin(lobe*1.7f))*sqrt(Com_Clamp(0,1,sin(t*M_PI)))/15*(stroke->width/.095f-1);
 local[0]=(local[0]+t*defaultLength*size)*soarProfile->reach
  +((stroke->start-.4f)-t*stroke->length)*reach;
 local[1]=cos(angle)*spread;local[2]=sin(angle)*spread;
 if(entry->rotated){
  float center=stroke->angle+stroke->turn*.25f;
  VectorSet(pivot,((stroke->start-.4f)-8.0f/116-stroke->length*.5f)*reach,
   cos(center)*radius*stroke->radius*.84f,sin(center)*radius*stroke->radius*.84f);
  VectorSubtract(local,pivot,delta);
  for(i=0;i<3;i++)rotated[i]=pivot[i]+DotProduct(entry->rotation[i],delta);
  VectorCopy(rotated,local);
 }
 if(soarProfile->hasGroup||soarProfile->hasWarp){
  float above=70*size*soarProfile->reach;
  local[0]+=above+entry->offset[0]*reach;
  local[1]+=entry->offset[1]*radius;local[2]+=entry->offset[2]*radius;
  SoarGroupPoint(local,reach,radius);
  local[0]-=above;
 }else{
  local[0]+=entry->offset[0]*reach;
  local[1]+=entry->offset[1]*radius;local[2]+=entry->offset[2]*radius;
 }
 VectorMA(origin,-local[0]+(soarProfile->nose-46)*size,axis,point);
 VectorMA(point,local[1],right,point);
 VectorMA(point,local[2],forward,point);
 *alpha*=stroke->opacity;
}

static void SoarOutlinePart(const refExtEntity_t *part,const auraOutlinePass_t *pass){
 static refExtEntity_t posed;
 refEntity_t mesh;
 if(!part->hModel)return;
 memcpy(&mesh,part,sizeof(mesh));
 AuraOutlineMaterial(&mesh,pass);
 if(part->renderfx&RF_SKEL){
  posed=*part;
  memcpy(&posed,&mesh,sizeof(mesh));
  trap_R_AddRefExtendedEntityToScene(&posed);
 }else trap_R_AddRefEntityToScene(&mesh);
}

static void SoarModelOutline(centity_t *p,const soarPath_t *entry,const vec3_t color,float distance){
 auraOutlinePass_t passes[2];
 int i,count;
 const clientInfo_t *ci=&cgs.clientinfo[p->currentState.clientNum];
 if(SoarCrowdDetail(p) || distance>1200 || (ci->usingMD4&&!(p->pe.legsRef.renderfx&RF_SKEL)))return;
 count=AuraOutlinePasses(entry,color,cg.time,p->currentState.clientNum,soarRenderOpacity,
  distance<720 && (!SoarMobile() || cg_mobileAura.integer>=2),trap_R_RegisterShader,passes);
 for(i=0;i<count;i++){
  SoarOutlinePart(&p->pe.legsRef,&passes[i]);
  if(!(p->pe.legsRef.renderfx&RF_SKEL)){
   SoarOutlinePart(&p->pe.torsoRef,&passes[i]);
   SoarOutlinePart(&p->pe.headRef,&passes[i]);
  }
 }
}

static void SoarNormalExtra(centity_t *p,auraState_t *state,auraConfig_t *cfg,qboolean flightPass,int limit) {
 soarShape_t shape;
 auraFillFrame_t fill;
 const soarPath_t *firstVfx,*motion;
 qboolean hasFill;
 float size=soarPodPass?3.65f:SoarAuthoredSize(p,state,cfg);
 int i,client=p->currentState.clientNum,steps;
 int emitters[4]={0,0,0,0};
 qboolean secondary=SoarCrowdDetail(p);
 qboolean authored=soarCustom&&soarProfile->normal;
 float distance=Distance(cg.refdef.vieworg,p->lerpOrigin);
 if(!cfg->showAura||(!state->isActive&&state->modulate<=.01f)||distance>2600)return;
 if(!cg.renderingThirdPerson&&client==cg.predictedPlayerState.clientNum)return;
 VectorCopy(state->bodyAxis,shape.axis);VectorCopy(shape.axis,shape.wakeAxis);
 MakeNormalVectors(shape.axis,shape.right,shape.up);
 shape.normal=qtrue;
 VectorCopy(shape.axis,soarNormalAxisInspect[client]);
 shape.size=size;
 shape.radius=20*size*(authored?soarProfile->radius:1);
 shape.reach=116*size*(authored?soarProfile->reach:1);
 VectorMA(state->origin,70*size*(authored?soarProfile->reach:1)+(authored?(soarProfile->nose-46)*size:0),shape.axis,shape.nose);
 VectorCopy(cfg->auraColor,shape.color);
 shape.phase=cg.time*.011f+client*1.9f;
 if(soarStudioPreview)SoarStudioBody(p,state,&shape,size);
 if(!authored)return;
 if(soarPolys>=limit)return;
 soarLightRadius=0;
 firstVfx=AuraFirstLayer(soarProfile,6);
 motion=firstVfx?AuraVfxMotionSource(soarProfile,firstVfx):NULL;
 hasFill=AuraHasFill(soarProfile,!flightPass);
 if(hasFill){SoarBeginFill(&fill,state,&shape);SoarSetFillDetail(&fill,p);}
 if(firstVfx)soarFillCapture=NULL;
 if(flightPass)SoarInnerGlow(state,&shape,soarPolys+(limit-soarPolys)/4);
 steps=distance>700?6:12;
 for(i=0;i<soarProfile->count;i++){
  const soarPath_t *entry=&soarProfile->strokes[i];
  if(entry->kind==AURA_OBJECT_OUTLINE){
   if(!soarPodPass&&(flightPass||!(p->currentState.playerBitFlags&usingSoar)))SoarModelOutline(p,entry,shape.color,distance);
   continue;
  }
  if(!entry->count)continue;
  if(entry->kind==5||entry->kind==11)continue;
  soarFillCapture=hasFill&&(!firstVfx||entry==firstVfx)&&entry->kind<7?&fill:NULL;
  if(entry->kind>=7){
   if(secondary && entry->kind<=10 && ++emitters[entry->kind-7]>2)continue;
   SoarEmitter(&shape,entry,i,limit);continue;}
  if(entry->kind==6){
   if(entry!=firstVfx && SoarCrowdDetail(p))continue;
   SoarVfxAura(p,state,&shape,entry,entry==firstVfx?motion:entry,steps,limit,soarProfile->count-i);
   continue;
  }
  if(entry->kind==4){
   SoarPressureFront(&shape,steps,limit,entry,soarProfile->count-i);
   continue;
  }
  if(soarPolys+steps*(steps>=12?4:2)>limit)break;
  SoarStroke(&shape,&entry->style,steps,entry,limit);
 }
 if(hasFill)SoarFinishFill(&fill,&shape,limit,!flightPass,firstVfx,motion);
}


static void SoarInspectProfile(centity_t *p){
 if(SoarMobile())CG_Printf("Aura mobile: detail=%d authored=%d inherited=%d\n",cg_mobileAura.integer,
   soarFrame==cg.clientFrame?soarPolys:0,amFrame==cg.clientFrame?amPolys:0);
 CG_Printf("Aura profile: custom=%d source=%s objects=%d firstKind=%d anim=%d normalFade=%.3f soarFade=%.3f\n",
  soarCustom,(p->currentState.playerBitFlags&usingSoar)?"soar":"normal",
  soarCustom?soarProfile->count:0,
  soarCustom&&soarProfile->count?soarProfile->strokes[0].kind:-1,
  p->currentState.legsAnim&~ANIM_TOGGLEBIT,
  soarBlend[p->currentState.clientNum].normal,soarBlend[p->currentState.clientNum].flight);
 CG_Printf("Aura authored: model=%s axis=%.2f %.2f %.2f wind=%.2f %.2f %.2f speed=%.2f thickness=%.2f\n",
  cgs.clientinfo[p->currentState.clientNum].modelName,
  soarNormalAxisInspect[p->currentState.clientNum][0],soarNormalAxisInspect[p->currentState.clientNum][1],soarNormalAxisInspect[p->currentState.clientNum][2],
  amWindHistory[p->currentState.clientNum][0],amWindHistory[p->currentState.clientNum][1],amWindHistory[p->currentState.clientNum][2],
  soarCustom&&soarProfile->count?soarProfile->strokes[0].vfx[0]:1,
  soarCustom&&soarProfile->count?soarProfile->strokes[0].vfx[5]:1);
 if(p->currentState.clientNum==cg.predictedPlayerState.clientNum)
  CG_Printf("Zanzoken drift: remaining=%d position=%.1f %.1f %.1f wind=%d\n",
   cg.predictedPlayerState.powerLevel[plZanzokenDrift],cg.predictedPlayerState.origin[0],
   cg.predictedPlayerState.origin[1],cg.predictedPlayerState.origin[2],(p->currentState.eFlags&EF_ZANZOKEN_DRIFT)!=0);
 if(p->currentState.clientNum==cg.predictedPlayerState.clientNum)
  CG_Printf("Air dash glide: remaining=%d speed=%.1f\n",
   cg.predictedPlayerState.powerLevel[plAirDashDrift],VectorLength(cg.predictedPlayerState.velocity));
 CG_Printf("Aura fit: body=%.2f halfHeight=%.2f halfWidth=%.2f\n",soarFitInspect[p->currentState.clientNum][0],soarFitInspect[p->currentState.clientNum][1],soarFitInspect[p->currentState.clientNum][2]);
}
