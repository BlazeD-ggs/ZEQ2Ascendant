/* Lightweight three-dimensional energy envelope. Uses existing grayscale art,
 * tier colors and aura lifetime. No player/network/physics writes. */
#define AM_BUDGET 1152
#include "../ascendant_aura_wind.h"
typedef struct {
 int time,frame,teleport;
 vec3_t origin,axis,right;
 float flight,charge;
} amHistory_t;
static amHistory_t amHistory[MAX_CLIENTS];
static amHistory_t amTrailHistory[MAX_CLIENTS];
static int amFrame=-1,amPolys,amCrowd;
static qboolean amWindActive;
static vec3_t amWind,amWindOrigin,amWindHistory[MAX_CLIENTS];
static int amWindTime[MAX_CLIENTS];
static float amWindSize=1;
static void AM_WindPoint(vec3_t point){
 if(amWindActive)AW_Deform(amWindOrigin,amWind,amWindSize,point);
}
static qhandle_t amShell,amDetail,amFar,amSpark;
static void AM_BeginFrame(void){
 int i;
 if(amFrame==cg.clientFrame)return;
 amFrame=cg.clientFrame;amPolys=0;amCrowd=0;
 for(i=0;i<MAX_CLIENTS;i++)if(cg_entities[i].currentValid&&cg_entities[i].currentState.eType==ET_PLAYER
  &&((cg_entities[i].currentState.eFlags&EF_AURA)||auraStates[i].isActive||auraStates[i].modulate>.01f))amCrowd++;
}

static void AM_InitShaders(void) {
 if(amShell)return;
 amShell=trap_R_RegisterShader("ascendant/auraPlumeV8");
 amDetail=trap_R_RegisterShader("ascendant/auraDetailV8");
 amFar=trap_R_RegisterShader("ascendant/auraFarV8");
 amSpark=trap_R_RegisterShader("ascendant/auraSparkV8");
}
static qboolean AM_HistoryBroken(centity_t *player,amHistory_t *h) {
 return h->time<=0||cg.time<h->time||cg.time-h->time>250
  || h->teleport!=(player->currentState.eFlags&EF_TELEPORT_BIT)
  || DistanceSquared(h->origin,player->lerpOrigin)>200*200;
}
static qboolean AM_Discontinuous(centity_t *player) {return AM_HistoryBroken(player,&amHistory[player->currentState.clientNum]);}
static qboolean AM_TrailReset(centity_t *player) {
 amHistory_t *h=&amTrailHistory[player->currentState.clientNum];qboolean reset=AM_HistoryBroken(player,h);
 h->time=cg.time;h->teleport=player->currentState.eFlags&EF_TELEPORT_BIT;VectorCopy(player->lerpOrigin,h->origin);return reset;
}
#include "../ascendant_aura_normal.h"
static void AM_Quad(qhandle_t material,polyVert_t *v) {
 if(amPolys>=AM_BUDGET)return;
 {int k;for(k=0;k<4;k++)AM_WindPoint(v[k].xyz);}
 trap_R_AddPolyToScene(material,4,v);amPolys++;
}
/* World-space flow surface. No camera-facing outline or complete-aura image.
 * Shared angular/ring coordinates keep neighboring cells welded while the
 * silhouette, radius and axial height evolve independently around the body. */
static void AM_Point(const vec3_t origin,const vec3_t axis,const vec3_t right,const vec3_t forward,
 float t,float theta,float size,float flight,float phase,float inner,vec3_t out) {
 float profile,pulse,radius,length,tip,bend;
 t=Com_Clamp(0,1,t);
 profile=sqrt(Com_Clamp(0,1,sin(t*M_PI)));
 pulse=1+.12f*sin(theta*3-t*9+phase*.8f)+.07f*sin(theta*5+t*13-phase*1.3f);
 tip=sin(theta*3+phase*.7f)*5+sin(theta*7-phase*.9f)*3;
 radius=18*profile*pulse*inner*size*(1-flight*.52f*t);
 length=(-26+t*(64+flight*115)+tip*t*t)*size;
 VectorMA(origin,length,axis,out);
 bend=sin(t*M_PI)*size*(2+flight*9);
 VectorMA(out,cos(theta)*radius+bend*sin(t*5-phase*.7f),right,out);
 VectorMA(out,sin(theta)*radius+bend*cos(t*4-phase*.6f),forward,out);
}
/* Include the shorter branch layer when reserving a complete near aura. */
static int AM_GeometryCost(int lobes,int n,int rings,int fullRings){
 int cost=lobes*n*rings;
 if(lobes==12&&n==4&&rings==fullRings)cost+=lobes*4*(rings/2);
 return cost+4;
}
/* Advected parcels rise through the envelope. Each parcel is invisible at
 * rebirth, so changing its shape never pops a new image into the same place. */
/* Use the rendered torso line, including lean authored into flight clips.
 * This rotates every layer about the same player origin without trail lag. */
static void AM_BodyAxis(centity_t *player,vec3_t axis){
 const refExtEntity_t *legs=&player->pe.legsRef;
 const skelBone_t *neck=NULL,*hips=NULL;
 vec3_t torso,posed;
 int i, anim=player->currentState.legsAnim & ~ANIM_TOGGLEBIT;
 int flags=player->currentState.playerBitFlags;
 VectorSet(axis,0,0,1);
 if(flags&usingSoar){
  AngleVectors(player->lerpAngles,axis,NULL,NULL);VectorInverse(axis);
  return;
 }
 if(!(flags&usingFlight) || (flags&atopGround)
  || (anim!=ANIM_FLY_FORWARD && anim!=ANIM_FLY_BACKWARD && anim!=ANIM_FLY_UP
   && anim!=ANIM_FLY_DOWN && (anim<ANIM_DASH_RIGHT || anim>ANIM_DASH_BACKWARD))) return;
 if(legs->renderfx&RF_SKEL){
  for(i=0;i<legs->skel.numBones && (!neck||!hips);i++){
   const skelBone_t *bone=&legs->skel.bones[i];
   if(!Q_stricmp(bone->name,"tag_head")) neck=bone;
   else if(!Q_stricmp(bone->name,"tag_torso")) hips=bone;
  }
  if(neck&&hips){
   VectorSubtract(neck->origin,hips->origin,torso);
   VectorScale(legs->axis[0],torso[0],posed);
   VectorMA(posed,torso[1],legs->axis[1],posed);
   VectorMA(posed,torso[2],legs->axis[2],posed);
   if(VectorNormalize(posed)>1){VectorCopy(posed,axis);return;}
  }
 }else{
  VectorSubtract(player->pe.headRef.origin,player->pe.torsoRef.origin,posed);
  if(VectorNormalize(posed)>1){VectorCopy(posed,axis);return;}
 }
 VectorCopy(legs->axis[2],axis);
 if(VectorNormalize(axis)<.1f)VectorSet(axis,0,0,1);
}
/* Authored aura tags can extend far beyond a small character. Bound the
 * hybrid hull relative to the rendered body, preserving tier scaling. */
static void AM_SoarBodyEnvelope(centity_t *player,auraState_t *state) {
 orientation_t head,hips;
 vec3_t axis;
 float length;
 state->soarBodySize=0;
 if (!(player->currentState.playerBitFlags & usingSoar)) return;
 state->soarBodySize=1.5f;
 if (CG_GetTagOrientationFromPlayerEntity(player,"tag_head",&head)) {
  if (CG_GetTagOrientationFromPlayerEntity(player,"tag_torso",&hips))
   VectorSubtract(head.origin,hips.origin,axis);
  else
   VectorSubtract(head.origin,player->pe.legsRef.origin,axis);
  length=VectorNormalize(axis);
  if (length>6 && length<140) {
   VectorCopy(axis,state->bodyAxis);
   VectorMA(head.origin,-length*.68f,axis,state->origin);
   state->soarBodySize=Com_Clamp(1.5f,2.55f,(length+42)/47);
   return;
  }
 }
 VectorMA(player->lerpOrigin,10,state->bodyAxis,state->origin);
}

static float AM_BodySize(centity_t *player,const auraState_t *state,auraConfig_t *config){
 float height=Distance(player->pe.headRef.origin,player->pe.legsRef.origin);
 float body=height>1?Com_Clamp(.75f,1.4f,(height+24)/64):1;
 float scale=sqrt(Com_Clamp(.5f,2.2f,config->auraScale/1.5f));
 if (state->soarBodySize>0) return state->soarBodySize*Com_Clamp(1,1.42f,scale);
 return body*scale;
}
static void AM_WindUpdate(centity_t *player,const auraState_t *state,auraConfig_t *config){
 int client=player->currentState.clientNum,elapsed=cg.time-amWindTime[client],k;
 vec3_t velocity,target;float blend;
 VectorCopy(state->origin,amWindOrigin);amWindSize=AM_BodySize(player,state,config);
 VectorCopy(player->currentState.pos.trDelta,velocity);
 if(client==cg.predictedPlayerState.clientNum)VectorCopy(cg.predictedPlayerState.velocity,velocity);
 AW_Target(velocity,target);
 blend=Com_Clamp(0,1,elapsed/140.0f);
 if(!amWindTime[client]||elapsed<0||elapsed>500)blend=1;
 for(k=0;k<3;k++)amWindHistory[client][k]+=(target[k]-amWindHistory[client][k])*blend;
 amWindTime[client]=cg.time;VectorCopy(amWindHistory[client],amWind);
}
static void CG_AuraModernRender(centity_t *player,auraState_t *state,auraConfig_t *config) {
 amHistory_t *h;vec3_t origin,axis,right,forward,view,normal;
 float distance,size,phase,opacity,flight,charge,t,theta,facing,alpha,axial;
 float ac[9],as[9],nr[9],nt[9],edge[9];
 vec3_t renderColor;
 int n,rings,i,j,k,lobe,client,lobes,variant,baseN,baseRings,baseLobes,fullRings,remoteBudget,reserved;polyVert_t v[4],mesh[13][9];qboolean charging,crowded,coarse,branching,secondary,dense;
 if(amFrame!=cg.clientFrame){amFrame=cg.clientFrame;amPolys=0;amCrowd=0;
  for(i=0;i<MAX_CLIENTS;i++)if(cg_entities[i].currentValid&&cg_entities[i].currentState.eType==ET_PLAYER
   && ((cg_entities[i].currentState.eFlags&EF_AURA)||auraStates[i].isActive||auraStates[i].modulate>.01f))amCrowd++;
 }
 if(!config->showAura||(!state->isActive&&state->modulate<=.01f))return;
 client=player->currentState.clientNum;if(client<0||client>=MAX_CLIENTS)return;
 distance=Distance(cg.refdef.vieworg,player->lerpOrigin);if(distance>2600)return;
 if(client==cg.predictedPlayerState.clientNum&&!cg.renderingThirdPerson)return;
 AM_InitShaders();h=&amHistory[client];
 charging=(player->currentState.playerBitFlags&usingAlter)!=0;
 VectorCopy(state->bodyAxis,axis);MakeNormalVectors(axis,right,forward);
 VectorCopy(axis,h->axis);h->flight=0;h->charge=charging?1:0;
 h->time=cg.time;h->teleport=player->currentState.eFlags&EF_TELEPORT_BIT;
 VectorCopy(player->lerpOrigin,h->origin);
 flight=config->showTrail?h->flight:0;charge=h->charge;VectorCopy(state->origin,origin);
 size=AM_BodySize(player,state,config);
 phase=cg.time*.009f+client*2.39996f;opacity=.28f*Com_Clamp(0,1,state->modulate);
 VectorCopy(config->auraColor,renderColor);
 if(renderColor[0]>.95f&&renderColor[1]>.95f&&renderColor[2]>.95f){renderColor[0]=.98f;renderColor[1]=.99f;}
 crowded=(amCrowd>10&&client!=cg.predictedPlayerState.clientNum) || CG_SecondaryFighter(client);
 /* Broad open flame leaves with a curved cross-section, not closed tubes.
  * The independent leaves overlap in world space and have soft open edges.
  * Remote LOD retains its inexpensive closed cross-section. */
 /* Vertical curvature needs enough segments even at the normal preset;
  * four long sections exposed diagonal facets through the dense fire. */
 fullRings=cg_particlesQuality.integer>=2?9:8;
 lobes=12;n=4;rings=fullRings;
 if(distance>650){lobes=4;n=4;rings=6;}
 if(distance>1400||cg_particlesQuality.integer<=0||crowded){lobes=1;n=4;rings=2;}
 coarse=crowded||distance>1400||cg_particlesQuality.integer<=0;
 /* Reserve the largest local aura and share the remainder among every
  * visible active/fading aura. A local client drawn last must not disappear
  * when several other nearby fighters have high-quality effects. */
 if(client!=cg.predictedPlayerState.clientNum&&!coarse&&amCrowd>0){
  reserved=cg_particlesQuality.integer>=2?628:580;
  remoteBudget=(AM_BUDGET-reserved)/amCrowd;
  if(remoteBudget<20){lobes=1;n=4;rings=2;coarse=qtrue;}
  else while(AM_GeometryCost(lobes,n,rings,fullRings)>remoteBudget){
   if(n>4)n-=2;
   else if(rings>4)rings--;
   else if(lobes>2)lobes--;
   else if(rings>2)rings--;
   else break;
  }
 }

 if(config->auraStyle==2&&!coarse){lobes=6;n=4;rings=4;}

 /* More individual, slender flames form a continuous body without a large
  * opaque sheet. Lower tessellation per tongue contains the shared budget. */
 branching=!coarse&&distance<=650&&lobes==12&&n==4&&rings==fullRings;
 baseN=n;baseRings=rings;baseLobes=lobes;
 n=baseN;
 for(lobe=0;lobe<baseLobes*(branching?2:1);lobe++){
  float a,root,length,age,flow,life;
  secondary=branching&&lobe>=baseLobes;
  dense=!secondary&&(lobe%3==0||coarse);
  /* Each flame uses a whole isolated atlas tongue, never a crop of a dense
   * field. Change the variation only while this flame fades at rebirth. */
  age=cg.time*(secondary?.0011f:.0008f)+lobe*.381966f+client*.217f;
  flow=AM_Parcel(age,&life);if(coarse)life=1;
  variant=coarse?client%4:((int)age+lobe+client)%4;
  if(lobe==baseLobes){n=4;rings=baseRings/2;}
  if(lobe==0||lobe==baseLobes)for(i=0;i<=n;i++){
   float magnitude;
   theta=coarse?(i==n?0:i)*2*M_PI/n:(-.5f*M_PI+i*M_PI/n);
   ac[i]=cos(theta);as[i]=sin(theta);
   if(!coarse&&(i==0||i==n))ac[i]=0;
   nr[i]=ac[i]/(coarse?.75f:.32f);nt[i]=as[i]/(coarse?1.3f:1.5f);
   magnitude=sqrt(nr[i]*nr[i]+nt[i]*nt[i]);nr[i]/=magnitude;nt[i]/=magnitude;
   edge[i]=coarse?1:sqrt(Com_Clamp(0,1,ac[i]));
  }
  a=((lobe%baseLobes)+(secondary?.5f:0))*2*M_PI/baseLobes+.10f*sin(phase*.45f+lobe);
  root=-30+3*(1+sin(lobe*1.7f));
  root+=flow*(secondary?49:43)*(1-flight);
  root+=flow*(secondary?58:38)*flight;
  length=44+8*sin(lobe*2.4f+(int)age*1.7f);
  length*=1+.12f*charge*(1-flight);
  length+=flight*(62+14*sin(lobe*2.1f+(int)age*.7f));
  if(secondary)length*=.68f+.12f*flight;
  for(j=0;j<=rings;j++){
   float width,radial,turn,sway,profile,along,travel,envelope;
   vec3_t center,radialAxis,tangent,faceAxis,faceTangent,past;
   t=j/(float)rings;t=t*(1-flight)+flight*t*sqrt(t);
   along=root+t*length;
   travel=along*.10f-phase*.7f;
   envelope=Com_Clamp(0,1,(along+28)/82);
   turn=a+(.13f-.07f*flight)*sin(travel+lobe)*sin(t*M_PI);
   VectorScale(right,cos(turn),radialAxis);VectorMA(radialAxis,sin(turn),forward,radialAxis);
   VectorScale(right,-sin(turn),tangent);VectorMA(tangent,cos(turn),forward,tangent);
   /* Root flames hug the fighter; their upper centers converge above the
    * head instead of forming two detached vertical walls. Flight retains
    * the wider wake behind the shoulders. */
   radial=(10+3*sin(envelope*M_PI)+sin(travel+lobe))*(1-.48f*envelope*envelope)*(1-flight);
   radial+=(6+10*sin(envelope*M_PI)+sin(travel+lobe))*flight;
   radial*=1.5f;
   radial*=1+.35f*charge*(1-flight);
   if(secondary)radial*=1.03f;
   if(coarse)radial=0;
   VectorMA(origin,along*size,axis,center);
   VectorMA(center,radial*size,radialAxis,center);
   sway=sin(t*M_PI)*(sin(travel+lobe)*1.8f+sin(travel*1.7f+lobe*2)*.6f)*(1-flight)*size;
   if(coarse)sway=0;
   VectorMA(center,sway,tangent,center);
   if(!coarse)VectorMA(center,(1-flight)*t*t*2.5f*sin(travel+lobe*2.7f)*size,tangent,center);
   VectorMA(center,flight*t*t*6*sin(t*3-phase*.35f)*size,right,center);
   VectorMA(center,flight*t*t*3*cos(t*3-phase*.3f)*size,forward,center);
   profile=sqrt(Com_Clamp(0,1,sin(t*M_PI)));
   /* Do not squeeze the texture into a pointed geometric leaf. Its own
    * transparent torn silhouette defines the flame at every height. */
   width=(9.0f+1.0f*sin(lobe*1.8f+(int)age))*(1-.30f*t)*size;
   width*=1+.09f*sin(travel+lobe*2.5f)*sin(t*M_PI);
   width*=1.45f*(.80f+.38f*flow);
   width*=1+.35f*charge*(1-flight);
   if(secondary)width*=.95f;
   if(coarse)width=22*profile*size*(1-.6f*flight*t);
   VectorCopy(radialAxis,faceAxis);VectorCopy(tangent,faceTangent);
   if(!coarse){
    /* Each curved flame presents its own cross-section to the view. Its
     * centerline/root remains in world space; side flames cannot vanish
     * edge-on as a radially oriented flat leaf would. */
    VectorSubtract(cg.refdef.vieworg,center,faceAxis);
    VectorMA(faceAxis,-DotProduct(faceAxis,axis),axis,faceAxis);
    if(VectorNormalize(faceAxis)<.1f)VectorCopy(radialAxis,faceAxis);
    CrossProduct(axis,faceAxis,faceTangent);VectorNormalize(faceTangent);
   }
   for(i=0;i<=n;i++){
    float u,v,fade;
    polyVert_t *point=&mesh[j][i];
    VectorMA(center,ac[i]*width*(coarse?.75f:.32f),faceAxis,point->xyz);
    VectorMA(point->xyz,as[i]*width*(coarse?1.3f:1.5f),faceTangent,point->xyz);
    VectorScale(faceAxis,nr[i],normal);VectorMA(normal,nt[i],faceTangent,normal);
    VectorSubtract(cg.refdef.vieworg,point->xyz,view);VectorNormalize(view);
    facing=fabs(DotProduct(normal,view));axial=fabs(DotProduct(axis,view));
    facing=facing*facing;if(axial*.75f>facing)facing=axial*.75f;
    fade=coarse?profile*profile:Com_Clamp(0,1,t*8)*Com_Clamp(0,1,(1-t)*8);
    /* Fade the base before it intersects the support plane; a dense plume
     * must not expose a straight opaque cut across the fighter's feet. */
    fade*=flight+(1-flight)*Com_Clamp(0,1,(root+t*length+25)/10);
    alpha=opacity*(coarse?.90f:1.0f)*fade*edge[i]*(1-.10f*flight*t)*(.40f+.60f*facing);
    /* Attenuate the actual front surface, including a side plume whose
     * curved width crosses in front of the face. Root angle alone missed it. */
    VectorSubtract(point->xyz,origin,normal);
    VectorMA(normal,-DotProduct(normal,axis),axis,normal);VectorNormalize(normal);
    axial=DotProduct(normal,view);
    if(axial>0)alpha*=1-.97f*(1-flight*.05f)*sqrt(axial);
    if(secondary)alpha*=.85f;
    alpha*=life;
    AM_Color(point,renderColor,alpha,.08f);
    u=coarse?.5f+ac[i]*.45f:i/(float)n;v=1-t;
    if(!coarse){
     u+=.045f*sin(travel+lobe)*sin(u*M_PI)*sin(t*M_PI);
     v+=.025f*sin(travel+lobe*.7f)*sin(t*M_PI);
    }
    /* The fine secondary tongues had large empty side margins in V7.
     * Sample their actual painted width, not the empty half of every cell. */
    if(!dense)u=.24f+.58f*u;
    point->st[0]=(variant%2)*.5f+.004f+.492f*u;
    point->st[1]=(variant/2)*.5f+.004f+.492f*v;
   }
  }
  for(j=0;j<rings;j++)for(i=0;i<n;i++){
   v[0]=mesh[j][i];v[1]=mesh[j][i+1];v[2]=mesh[j+1][i+1];v[3]=mesh[j+1][i];
   AM_Quad(coarse?amFar:(dense?amShell:amDetail),v);
  }
 }
 /* Restrained sparks are the only billboards; they do not define the aura. */
 if(cg_particlesQuality.integer>0&&distance<800&&!crowded)for(i=0;i<4;i++){
  float cycle=cg.time*.00065f+i*.251f+client*.117f,f=cycle-(int)cycle,a=i*2.4f+phase*.1f;
  vec3_t p;AM_Point(origin,axis,right,forward,.1f+.82f*f,a,size,flight,phase,1.1f,p);
  for(k=0;k<4;k++){
   VectorMA(p,(k==0||k==3?-1:1)*.6f*size,cg.refdef.viewaxis[1],v[k].xyz);
   VectorMA(v[k].xyz,(k<2?-1:1)*1.6f*size,cg.refdef.viewaxis[2],v[k].xyz);
   v[k].st[0]=(k==1||k==2)?1:0;v[k].st[1]=k>=2?0:1;
   AM_Color(&v[k],config->auraColor,opacity*sin(f*M_PI)*.4f,.4f);
  }AM_Quad(amSpark,v);
 }
}

static void SoarInspectProfile(centity_t *p);
void CG_AuraModernInspect(void) {
 char flag[16];int client=cg.predictedPlayerState.clientNum;centity_t *p=&cg.predictedPlayerEntity;
 trap_Cvar_VariableStringBuffer("developer",flag,sizeof(flag));if(!atoi(flag))return;
 trap_Cvar_VariableStringBuffer("sv_cheats",flag,sizeof(flag));if(!atoi(flag))return;
 if(client<0||client>=MAX_CLIENTS)return;
 CG_Printf("Aura inspect: scale=%.2f flags=%d soar=%d charge=%d speed=%.1f polys=%d crowd=%d frameMs=%d\n",
 auraStates[client].configurations[cgs.clientinfo[client].tierCurrent].auraScale,p->currentState.playerBitFlags,
 (p->currentState.playerBitFlags&usingSoar)!=0,(p->currentState.playerBitFlags&usingAlter)!=0,
 VectorLength(p->currentState.pos.trDelta),amPolys,amCrowd,cg.frametime);
 CG_Printf("Aura config: style=%d active=%d trail=%d shader=%d width=%.1f lastUpdate=%d now=%d\n",
 auraStates[client].configurations[cgs.clientinfo[client].tierCurrent].auraStyle,auraStates[client].isActive,
 auraStates[client].configurations[cgs.clientinfo[client].tierCurrent].showTrail,
 auraStates[client].configurations[cgs.clientinfo[client].tierCurrent].trailShader,
 auraStates[client].configurations[cgs.clientinfo[client].tierCurrent].trailWidth,p->lastTrailTime,cg.time);
 SoarInspectProfile(p);
 CG_InspectTrail(client);
 CG_Printf("Character inspect: model=%s skin=%s tier=%d health=%d current=%d weapon=%d\n",
 cgs.clientinfo[client].modelName,cgs.clientinfo[client].skinName,cg.predictedPlayerState.powerLevel[plTierCurrent],
 cg.predictedPlayerState.powerLevel[plHealth],cg.predictedPlayerState.powerLevel[plCurrent],cg.predictedPlayerState.weapon);
}
