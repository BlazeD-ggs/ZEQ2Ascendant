/* Selector preview reads exactly the applied normal aura profile. */
#include "../ascendant_aura_profile.h"
#include "../ascendant_aura_emitters.h"
#include "../ascendant_aura_glow.h"
#include "../ascendant_aura_outline.h"
typedef struct {vec3_t nose,axis,right,up;float reach,radius;} uiAuraFrame_t;
static soarProfile_t uiAuthoredProfile;
static qboolean uiAuthoredValid;
static int uiAuthoredReadAt;
static char uiAuthoredModel[MAX_QPATH];
static int uiAuthoredTier;
static auraFillFrame_t *uiFillCapture;
static const soarPath_t *uiAuthoredEntry;
static uiAuraFrame_t uiAuthoredFrame;

static void UI_AuraMap(const soarPath_t *entry,vec3_t point){
 const soarProfile_t *p=&uiAuthoredProfile;
 const uiAuraFrame_t *f=&uiAuthoredFrame;
 vec3_t uvw,result;float u,v,weights[4],dx,dy;
 int i,j;
 if(entry&&(entry->kind==4||entry->kind==5||entry->kind==6)){
  VectorSet(uvw,(point[0]/f->reach+.2f)/1.2f,(point[1]/f->radius+1.3f)/2.6f,(point[2]/f->radius+1.3f)/2.6f);
  AuraCagePoint(entry,uvw,result);
  VectorSet(point,result[0]*f->reach,result[1]*f->radius,result[2]*f->radius);
 }
 for(i=0;i<2;i++)if(p->warps[i].active){
  const soarWarp_t *w=&p->warps[i];int axis=2-i;
  u=Com_Clamp(0,1,(point[0]/f->reach-w->lo[0])/(w->hi[0]-w->lo[0]));
  v=Com_Clamp(0,1,(point[axis]/f->radius-w->lo[1])/(w->hi[1]-w->lo[1]));
  weights[0]=(1-u)*(1-v);weights[1]=u*(1-v);weights[2]=(1-u)*v;weights[3]=u*v;
  dx=dy=0;for(j=0;j<4;j++){dx+=weights[j]*w->shift[j][0];dy+=weights[j]*w->shift[j][1];}
  point[0]+=f->reach*dx;point[axis]+=f->radius*dy;
 }
 if(p->hasGroup){
  for(i=0;i<3;i++)result[i]=p->groupScale*DotProduct(p->groupRotation[i],point);
  VectorSet(point,result[0]+p->groupOffset[0]*f->reach,result[1]+p->groupOffset[1]*f->radius,result[2]+p->groupOffset[2]*f->radius);
 }
}
static void UI_AuraWorld(const soarPath_t *entry,const vec3_t local,vec3_t world){
 vec3_t point;VectorCopy(local,point);UI_AuraMap(entry,point);
 VectorMA(uiAuthoredFrame.nose,-point[0],uiAuthoredFrame.axis,world);
 VectorMA(world,point[1],uiAuthoredFrame.right,world);
 VectorMA(world,point[2],uiAuthoredFrame.up,world);
}
static void UI_AuraWorldWarp(const soarPath_t *entry,vec3_t point){
 vec3_t delta,local;
 VectorSubtract(point,uiAuthoredFrame.nose,delta);
 VectorSet(local,-DotProduct(delta,uiAuthoredFrame.axis),DotProduct(delta,uiAuthoredFrame.right),DotProduct(delta,uiAuthoredFrame.up));
 UI_AuraWorld(entry,local,point);
}
static void UI_AuthoredHullQuad(qhandle_t material,polyVert_t *vertices){
 polyVert_t quad[4];int i;
 for(i=0;i<4;i++){
  quad[i]=vertices[i];UI_AuraWorldWarp(uiAuthoredEntry,quad[i].xyz);
  if(uiAuthoredEntry->useTint)
   AM_Color(&quad[i],uiAuthoredEntry->tint,quad[i].modulate[3]/255.0f,0);
  quad[i].modulate[3]=(byte)(AuraObjectFade(uiAuthoredEntry,1,quad[i].modulate[3]/255.0f)
   *255*uiAuthoredEntry->style.opacity);
 }
 UI_PreviewAuraQuad(trap_R_RegisterShaderNoMip("ascendant/auraStudioSpike"),quad);
}
static void UI_AuraVfx(const soarPath_t *e,const soarPath_t *motion,const vec3_t center,const vec3_t axis,
 const refdef_t *view,const vec3_t color,float height,int time,int objects){
 vec3_t eye,up,right;polyVert_t rows[2][6],quad[4];
 float theta,phase=AuraMotionPhase(motion,time),spike,strength,r,y,x,band;int n,k,side,slices;
 qhandle_t material=trap_R_RegisterShaderNoMip("ascendant/auraStudioVfx");
 VectorSubtract(view->vieworg,center,eye);VectorNormalize(eye);
 VectorMA(axis,-DotProduct(axis,eye),eye,up);
 if(VectorNormalize(up)<.1f)VectorCopy(view->viewaxis[2],up);
 CrossProduct(up,eye,right);VectorNormalize(right);
 slices=AuraVfxSlices(4096,objects,16);
 for(n=0;n<=slices;n++){
  theta=n*2*M_PI/slices;side=n&1;
  AuraVfxSample(theta,phase,e,motion,&spike,&strength);
  y=cos(theta);x=sin(theta)*(1-.30f*Com_Clamp(0,1,y));
  for(k=0;k<ARRAY_LEN(auraVfxBands);k++){
   polyVert_t *v=&rows[side][k];
   band=AuraVfxBand(k,e->vfx[5]);r=band+spike*(.25f+.75f*band);
   VectorMA(center,x*height*.64f*.68f*(e->style.width/.26f)*r,right,v->xyz);
   VectorMA(v->xyz,(y*r+spike*.7f*band)*height*.64f,up,v->xyz);
   VectorMA(v->xyz,-height*.1f,eye,v->xyz);
   UI_AuraWorldWarp(e,v->xyz);
   AM_Color(v,color,AuraObjectFade(e,e->style.opacity,e->style.opacity*auraVfxInk[k]*strength*e->vfx[3]*Com_Clamp(0,1,(y+1)*6)),e->useTint?0:k<3?.05f:.15f);
   v->st[0]=v->st[1]=0;
   if(uiFillCapture)AuraFillSample(uiFillCapture,v);
  }
  if(n)for(k=0;k<ARRAY_LEN(auraVfxBands)-1;k++){
   quad[0]=rows[1-side][k];quad[1]=rows[1-side][k+1];quad[2]=rows[side][k+1];quad[3]=rows[side][k];
   UI_PreviewAuraQuad(material,quad);
  }
 }
}
static void UI_AuraRibbon(const vec3_t a,const vec3_t b,const refdef_t *view,
 const vec3_t color,float width,float opacity,qboolean tinted){
 vec3_t direction,toEye,side;polyVert_t quad[4];int k;
 VectorSubtract(b,a,direction);VectorSubtract(view->vieworg,a,toEye);
 CrossProduct(direction,toEye,side);if(VectorNormalize(side)<.001f)return;
 for(k=0;k<4;k++){
  VectorMA(k<2?a:b,(k==0||k==3?1:-1)*width,side,quad[k].xyz);
  AM_Color(&quad[k],color,opacity,tinted?0:.15f);quad[k].st[0]=quad[k].st[1]=0;
  if(uiFillCapture)AuraFillSample(uiFillCapture,&quad[k]);
 }
 UI_PreviewAuraQuad(trap_R_RegisterShaderNoMip("ascendant/auraStudioVfx"),quad);
}
static void UI_AuraPath(const soarPath_t *e,const refdef_t *view,const vec3_t color,int time){
 vec3_t a,b,point,previous;float t,angle,width,opacity;int i,count;
 const uiAuraFrame_t *f=&uiAuthoredFrame;
 if(e->kind==4){
  for(i=0;i<64;i++){
   t=i*2*M_PI/64;angle=(i+1)*2*M_PI/64;
   VectorSet(a,0,cos(t)*f->radius,sin(t)*f->radius);
   VectorSet(b,0,cos(angle)*f->radius,sin(angle)*f->radius);
   UI_AuraWorld(e,a,a);UI_AuraWorld(e,b,b);
   UI_AuraRibbon(a,b,view,color,f->radius*e->style.width,AuraObjectFade(e,e->style.opacity,e->style.opacity*.6f),e->useTint);
  }
  return;
 }
 count=e->count?e->count:17;
 for(i=0;i<count;i++){
  t=i/(float)(count-1);
  if(e->count)VectorCopy(e->points[i],point);
  else{
   angle=e->style.angle+e->style.turn*t*t;
   VectorSet(point,.535f+e->style.start-.4f-e->style.length*t,.84f*e->style.radius*cos(angle),.84f*e->style.radius*sin(angle));
   VectorAdd(point,e->offset,point);
  }
  VectorSet(point,point[0]*f->reach,point[1]*f->radius,point[2]*f->radius);
  UI_AuraWorld(NULL,point,b);
  if(i){
   width=f->radius*e->style.width;
   opacity=e->style.opacity;
   if(e->kind==1||e->kind==3){width*=sin(t*M_PI);opacity*=.85f+.15f*sin(time*.008f+i);}
   opacity=AuraObjectFade(e,e->style.opacity,opacity);
   if(e->kind==2){
    vec3_t center,up,right,eye;polyVert_t quad[4];float length;int k;
    VectorAdd(previous,b,center);VectorScale(center,.5f,center);
    VectorSubtract(b,previous,up);length=VectorNormalize(up);
    VectorSubtract(view->vieworg,center,eye);VectorNormalize(eye);
    VectorMA(up,-DotProduct(up,eye),eye,up);if(VectorNormalize(up)<.01f)VectorCopy(view->viewaxis[2],up);
    CrossProduct(up,eye,right);VectorNormalize(right);
    for(k=0;k<4;k++){
     VectorMA(center,(k<2?-.5f:.5f)*length,up,quad[k].xyz);
     VectorMA(quad[k].xyz,(k==0||k==3?-1:1)*width,right,quad[k].xyz);
     quad[k].st[0]=k==0||k==3?0:1;quad[k].st[1]=k<2?1:0;
     AM_Color(&quad[k],color,opacity,e->useTint?0:.15f);
     if(uiFillCapture)AuraFillSample(uiFillCapture,&quad[k]);
    }
    UI_PreviewAuraQuad(trap_R_RegisterShaderNoMip("ascendant/auraStudioSpike"),quad);
   }else UI_AuraRibbon(previous,b,view,color,width,opacity,e->useTint);
  }
  VectorCopy(b,previous);
 }
}
static void UI_AuraBounds(const refEntity_t *parts[3],const vec3_t axis,float size,vec3_t center,float *height){
 vec3_t low,high,mins,maxs,point;int p,i,k,j;float a,b;
 VectorSet(low,999999,999999,999999);VectorSet(high,-999999,-999999,-999999);
 for(p=0;p<3;p++)if(parts[p]&&parts[p]->hModel){
  trap_R_ModelBounds(parts[p]->hModel,mins,maxs);
  for(i=0;i<8;i++){
   VectorCopy(parts[p]->origin,point);
   for(k=0;k<3;k++)VectorMA(point,i&(1<<k)?maxs[k]:mins[k],parts[p]->axis[k],point);
   for(j=0;j<3;j++){if(point[j]<low[j])low[j]=point[j];if(point[j]>high[j])high[j]=point[j];}
  }
 }
 VectorAdd(low,high,center);VectorScale(center,.5f,center);
 VectorSubtract(high,low,point);*height=fabs(DotProduct(point,axis));
 if(*height<10||*height>250){VectorCopy(parts[2]->origin,center);*height=58*size;}
}
static void UI_DrawAuthoredAura(const playerInfo_t *pi,const refEntity_t *parts[3],
 const refdef_t *view,const vec3_t axis,float size,int time){
 vec3_t center,bodyAxis;float height;int i,mask;
 const float *color;
 const soarPath_t *firstVfx,*motion;
 auraFillFrame_t fill;
 qhandle_t fillMaterial=0;
 if(uiAuthoredTier!=pi->previewAuraTier||time>=uiAuthoredReadAt||time+500<uiAuthoredReadAt||Q_stricmp(uiAuthoredModel,pi->previewAuraModel)){
  Q_strncpyz(uiAuthoredModel,pi->previewAuraModel,sizeof(uiAuthoredModel));
  uiAuthoredTier=pi->previewAuraTier;
  uiAuthoredValid=AuraReadScopedProfile(pi->previewAuraModel,qfalse,uiAuthoredTier,&uiAuthoredProfile);
  uiAuthoredReadAt=time+500;
 }
 if(!uiAuthoredValid)return;
 firstVfx=AuraFirstLayer(&uiAuthoredProfile,6);
 motion=firstVfx?AuraVfxMotionSource(&uiAuthoredProfile,firstVfx):NULL;
 color=AuraProfileColor(&uiAuthoredProfile,pi->previewAuraColor);
 VectorCopy(axis,bodyAxis);
 if(uiAuthoredProfile.normal)VectorCopy(axis,uiAuthoredFrame.axis);
 else VectorCopy(parts[2]->axis[0],uiAuthoredFrame.axis);
 MakeNormalVectors(uiAuthoredFrame.axis,uiAuthoredFrame.right,uiAuthoredFrame.up);
 UI_AuraBounds(parts,bodyAxis,size,center,&height);
 if(uiAuthoredProfile.sizing!=AURA_SIZE_LEGACY){
  size=AuraProfileSize(&uiAuthoredProfile,size,height);
  height=AURA_REFERENCE_HEIGHT*size;
  VectorMA(parts[2]->origin,-height*.05f,uiAuthoredFrame.axis,center);
 }
 uiAuthoredFrame.radius=20*size*uiAuthoredProfile.radius;
 uiAuthoredFrame.reach=116*size*uiAuthoredProfile.reach;
 VectorMA(parts[2]->origin,(70*uiAuthoredProfile.reach+uiAuthoredProfile.nose-46)*size,uiAuthoredFrame.axis,uiAuthoredFrame.nose);
 if(AuraHasFill(&uiAuthoredProfile,uiAuthoredProfile.normal)){
  fillMaterial=trap_R_RegisterShaderNoMip("ascendant/auraStudioVfx");
  AuraFillBegin(&fill,center,bodyAxis,view,uiAuthoredFrame.radius,uiAuthoredFrame.reach);
 }else if(!uiAuthoredProfile.normal)
  AuraDrawGlow(&uiAuthoredProfile,center,uiAuthoredFrame.axis,view,uiAuthoredFrame.radius,uiAuthoredFrame.reach,1,
   trap_R_RegisterShaderNoMip("ascendant/auraStudioVfx"),UI_PreviewAuraQuad);
 for(i=0;i<uiAuthoredProfile.count;i++){
  const soarPath_t *e=&uiAuthoredProfile.strokes[i];
  if(e->kind==AURA_OBJECT_OUTLINE){
   auraOutlinePass_t passes[2];
   int j,k,count=AuraOutlinePasses(e,color,view->time,0,1,qtrue,trap_R_RegisterShaderNoMip,passes);
   for(j=0;j<count;j++)for(k=0;k<3;k++)if(parts[k]&&parts[k]->hModel){
    refEntity_t mesh=*parts[k];
    AuraOutlineMaterial(&mesh,&passes[j]);
    trap_R_AddRefEntityToScene(&mesh);
   }
   continue;
  }
  if(e->kind==5||e->kind==11)continue;
  uiFillCapture=fillMaterial&&(!firstVfx||e==firstVfx)&&e->kind<7?&fill:NULL;
  if(e->kind>=7){
   vec3_t points[3],local;int j;
   for(j=0;j<3;j++){
    VectorSet(local,e->points[j][0]*uiAuthoredFrame.reach,e->points[j][1]*uiAuthoredFrame.radius,e->points[j][2]*uiAuthoredFrame.radius);
    UI_AuraWorld(NULL,local,points[j]);
   }
   AA_EmitterRender(e->kind,e->style.width,e->style.opacity,e->vfx[0],points,view->vieworg,AuraObjectColor(e,color),time,i,e,UI_PreviewAuraQuad);
   continue;
  }
  if(e->kind==6)UI_AuraVfx(e,e==firstVfx?motion:e,center,bodyAxis,view,AuraObjectColor(e,color),height,time,uiAuthoredProfile.count);
  else UI_AuraPath(e,view,AuraObjectColor(e,color),time);
 }
 uiFillCapture=NULL;
 if(fillMaterial){
  if(uiAuthoredProfile.normal)AuraDrawFill(&fill,NULL,qtrue,uiAuthoredProfile.glowColor,uiAuthoredProfile.glowAlpha,uiAuthoredFrame.axis,
   uiAuthoredFrame.right,uiAuthoredFrame.up,fillMaterial,NULL,time,qfalse,UI_PreviewAuraQuad);
  for(i=0;i<uiAuthoredProfile.count;i++){
   const soarPath_t *e=&uiAuthoredProfile.strokes[i];
   if(e->kind==11)AuraDrawFill(&fill,e,e->vfx[0]!=0,e->vfx[1]?&e->vfx[2]:color,
    e->style.opacity,uiAuthoredFrame.axis,uiAuthoredFrame.right,uiAuthoredFrame.up,fillMaterial,firstVfx?motion:e,time,firstVfx!=NULL,UI_PreviewAuraQuad);
  }
 }
 mask=uiAuthoredProfile.legacyMask;
 if(mask&(AURA_LAYER_FLOW|AURA_LAYER_BARS|AURA_LAYER_FLAMES))
  AN_Render(pi->previewAuraShader,parts[2]->origin,axis,view->vieworg,color,size,0,1,time,0,
   mask&(AURA_LAYER_BARS|AURA_LAYER_FLAMES)?12:0,8,qfalse,(mask&AURA_LAYER_FLOW)!=0,qfalse,(anBandEdit_t)0,UI_PreviewAuraQuad);
 if(mask&AURA_LAYER_GROUPS)
  AN_GroupedCurrentsRender(pi->previewAuraGroups,parts[2]->origin,axis,view->vieworg,color,size,1,time,0,8,UI_PreviewAuraQuad);
}
