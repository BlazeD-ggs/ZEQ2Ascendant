/* Versioned, client-only power cinematics. No player state, input or physics writes. */
#define PC_PROFILE_COUNT (1+MAX_PLAYERWEAPONS*2)
#define PC_CHARGE_CAMERA_MS 2000
#define PC_AIM_TRANSITION_MS 420
typedef struct {float range,angle,height,focus,ahead,fov;} pcPose_t;
#define PC_MAX_KEYS 6
enum { PC_BODY, PC_FACE, PC_ORB, PC_RIVAL, PC_FOCUS_COUNT };
typedef struct { int at, focus; pcPose_t pose; } pcKey_t;
typedef struct {
 int enterMs,returnMs,fireMs,minChargeMs,enabled;
 pcPose_t start,charged,fire;
 int chargeCount,fireCount;
 pcKey_t chargeKeys[PC_MAX_KEYS],fireKeys[PC_MAX_KEYS];
} pcProfile_t;
typedef struct {
 int initialized,lastTime,client,weapon,chargeAt,endedAt,fireAt,wasCharging;
 float weight,charge,aimWeight;vec3_t origin;
 int focusTime,impactTarget;
 vec3_t trackedFocus;
} pcState_t;
static float PC_Ease(float t){t=Com_Clamp(0,1,t);return t*t*(3-2*t);}
static void PC_Default(pcProfile_t *p){
 memset(p,0,sizeof(*p));p->enabled=1;p->enterMs=340;p->returnMs=300;p->fireMs=520;p->minChargeMs=180;
 p->start.range=125;p->start.angle=120;p->start.height=16;p->start.focus=16;p->start.fov=62;
 p->charged.range=88;p->charged.angle=142;p->charged.height=10;p->charged.focus=20;p->charged.fov=48;
 p->fire.range=138;p->fire.angle=42;p->fire.height=24;p->fire.focus=18;p->fire.ahead=85;p->fire.fov=70;
}
static qboolean PC_Number(char **text,float lo,float hi,float *value){
 char *t=COM_Parse(text);int i,digits=0,dots=0;
 if(!t[0])return qfalse;
 for(i=0;t[i];i++){if(t[i]>='0'&&t[i]<='9')digits++;else if(t[i]=='.')dots++;else if((t[i]=='-'||t[i]=='+')&&i==0){}else return qfalse;}
 if(!digits||dots>1)return qfalse;*value=Com_Clamp(lo,hi,atof(t));return qtrue;
}
static qboolean PC_ReadPose(char **text,pcPose_t *p){
 return PC_Number(text,35,260,&p->range)&&PC_Number(text,-170,170,&p->angle)
  &&PC_Number(text,-30,100,&p->height)&&PC_Number(text,-24,80,&p->focus)
  &&PC_Number(text,0,160,&p->ahead)&&PC_Number(text,35,100,&p->fov);
}
static qboolean PC_ReadKey(char **text,pcKey_t *keys,int *count,int maxAt){
 pcKey_t key;float at;const char *focus;
 if(*count>=PC_MAX_KEYS||!PC_Number(text,-10000,10000,&at)||(int)at!=at||at<0||at>maxAt)return qfalse;
 if((!*count&&at!=0)||(*count&&at<=keys[*count-1].at))return qfalse;
 focus=COM_Parse(text);
 if(!strcmp(focus,"body"))key.focus=PC_BODY;
 else if(!strcmp(focus,"face"))key.focus=PC_FACE;
 else if(!strcmp(focus,"orb"))key.focus=PC_ORB;
 else if(!strcmp(focus,"rival"))key.focus=PC_RIVAL;
 else return qfalse;
 if(!PC_ReadPose(text,&key.pose))return qfalse;
 key.at=(int)at;keys[(*count)++]=key;return qtrue;
}
static qboolean PC_ReadBlock(char **text,pcProfile_t *p,int version){
 char key[32];float v;int i,chargeRead=0,fireRead=0;
 if(strcmp(COM_Parse(text),"{"))return qfalse;
 for(i=0;i<64;i++){
  Q_strncpyz(key,COM_Parse(text),sizeof(key));if(!strcmp(key,"}"))return qtrue;
  if(!strcmp(key,"start")){if(!PC_ReadPose(text,&p->start))return qfalse;}
  else if(!strcmp(key,"charged")){if(!PC_ReadPose(text,&p->charged))return qfalse;}
  else if(!strcmp(key,"fire")){if(!PC_ReadPose(text,&p->fire))return qfalse;}
  else if(!strcmp(key,"enabled")){if(!PC_Number(text,0,1,&v))return qfalse;p->enabled=(int)v;}
  else if(!strcmp(key,"enterMs")){if(!PC_Number(text,120,1200,&v))return qfalse;p->enterMs=(int)v;}
  else if(!strcmp(key,"returnMs")){if(!PC_Number(text,120,1200,&v))return qfalse;p->returnMs=(int)v;}
  else if(!strcmp(key,"fireMs")){if(!PC_Number(text,120,version==2?2500:1200,&v))return qfalse;p->fireMs=(int)v;}
  else if(version==2&&!strcmp(key,"chargeKey")){
   if(!chargeRead++)p->chargeCount=0;
   if(!PC_ReadKey(text,p->chargeKeys,&p->chargeCount,100))return qfalse;
  }
  else if(version==2&&!strcmp(key,"fireKey")){
   if(!fireRead++)p->fireCount=0;
   if(!PC_ReadKey(text,p->fireKeys,&p->fireCount,2500))return qfalse;
  }
  else if(!strcmp(key,"minChargeMs")){if(!PC_Number(text,100,1200,&v))return qfalse;p->minChargeMs=(int)v;}
  else return qfalse;
 }
 return qfalse;
}
/* Transactional parse: reject unsupported versions/malformed files as a whole. */
static qboolean PC_Parse(char *text,pcProfile_t profiles[PC_PROFILE_COUNT]){
 pcProfile_t staged[PC_PROFILE_COUNT];char *p=text,key[32];int i,n,version,seenWeapon=0;float v;
 memcpy(staged,profiles,sizeof(staged));
 if(strcmp(COM_Parse(&p),"version"))return qfalse;
 Q_strncpyz(key,COM_Parse(&p),sizeof(key));
 if(strcmp(key,"1")&&strcmp(key,"2"))return qfalse;
 version=atoi(key);
 for(i=0;i<PC_PROFILE_COUNT+1;i++){
  Q_strncpyz(key,COM_Parse(&p),sizeof(key));if(!key[0]){
   for(n=0;n<PC_PROFILE_COUNT;n++)
    if(staged[n].fireCount&&staged[n].fireKeys[staged[n].fireCount-1].at>staged[n].fireMs)return qfalse;
   memcpy(profiles,staged,sizeof(staged));return qtrue;
  }
  if(!strcmp(key,"default")){
   if(seenWeapon||!PC_ReadBlock(&p,&staged[0],version))return qfalse;
   for(n=1;n<PC_PROFILE_COUNT;n++)staged[n]=staged[0];
  }else if(!strcmp(key,"weapon")){
   seenWeapon=1;if(!PC_Number(&p,-100000,100000,&v)||(int)v!=v||v<1||v>MAX_PLAYERWEAPONS)return qfalse;n=(int)v;
   Q_strncpyz(key,COM_Parse(&p),sizeof(key));
   if(!strcmp(key,"alternate"))n+=ALTWEAPON_OFFSET;else if(strcmp(key,"primary"))return qfalse;
   if(!PC_ReadBlock(&p,&staged[n],version))return qfalse;
  }else return qfalse;
 }
 return qfalse;
}
static qboolean PC_Step(pcState_t *s,int now,int client,int weapon,int charging,float pct,
 const vec3_t origin,const pcProfile_t *p){
 float dt;int reset;
 reset=!s->initialized||s->client!=client||s->weapon!=weapon||now<s->lastTime
  ||now-s->lastTime>300||DistanceSquared(origin,s->origin)>256*256;
 if(reset){memset(s,0,sizeof(*s));s->initialized=1;s->client=client;s->weapon=weapon;s->lastTime=now;}
 dt=Com_Clamp(0,100,now-s->lastTime);s->lastTime=now;VectorCopy(origin,s->origin);
 if(charging){
  if(!s->wasCharging){s->chargeAt=now;s->fireAt=0;s->endedAt=0;s->impactTarget=0;s->aimWeight=(weapon==2||weapon==2+ALTWEAPON_OFFSET)?1:0;}
  s->charge=Com_Clamp(0,1,pct*.01f);
  if(now-s->chargeAt>=p->minChargeMs){
   s->weight=Com_Clamp(0,1,s->weight+dt/p->enterMs);
   if(now-s->chargeAt>=PC_CHARGE_CAMERA_MS)
    s->aimWeight=Com_Clamp(0,1,s->aimWeight+dt/PC_AIM_TRANSITION_MS);
  }
 }else{
  if(s->wasCharging)s->endedAt=now;
  if(s->fireAt>0&&now-s->fireAt<p->fireMs)s->weight=Com_Clamp(0,1,s->weight+dt/p->enterMs);
  else s->weight=Com_Clamp(0,1,s->weight-dt/p->returnMs);
 }
 s->wasCharging=charging;
 if(!charging&&s->weight<=0){s->chargeAt=s->fireAt=s->endedAt=0;s->aimWeight=0;}
 return s->weight>0;
}
static void PC_Fire(pcState_t *s,int now,int client,int weapon,const pcProfile_t *p){
 if(s->initialized&&s->client==client&&s->weapon==weapon&&s->chargeAt>0&&!s->fireAt
  &&now>=s->lastTime&&now-s->lastTime<150&&now-s->chargeAt>=p->minChargeMs
  &&(s->wasCharging||(s->endedAt>0&&now-s->endedAt<100)))s->fireAt=now;
}
static void PC_MixPose(const pcPose_t *a,const pcPose_t *b,float f,pcPose_t *out){
 out->range=a->range+(b->range-a->range)*f;out->angle=a->angle+AngleSubtract(b->angle,a->angle)*f;
 out->height=a->height+(b->height-a->height)*f;out->focus=a->focus+(b->focus-a->focus)*f;
 out->ahead=a->ahead+(b->ahead-a->ahead)*f;out->fov=a->fov+(b->fov-a->fov)*f;
}
/* Blend an orbit, never a chord through the fighter. All offsets follow the body. */
static void PC_Pose(const pcState_t *s,const pcProfile_t *p,int now,const vec3_t origin,
 const vec3_t aim,float size,const vec3_t baseEye,const vec3_t baseAngles,float baseFov,
 vec3_t eye,vec3_t angles,float *fov,vec3_t focus){
 static const pcPose_t shoulder={146,15,31,19,1500,67};
 static const pcPose_t shoulderFire={155,26,32,19,1500,70};
 pcPose_t pose,launch;vec3_t offset,forward,look;float weight,radius,yaw,a,phase,aimBlend,height;int i;
 aimBlend=PC_Ease(s->aimWeight);
 PC_MixPose(&p->start,&p->charged,PC_Ease(s->charge),&pose);
 PC_MixPose(&pose,&shoulder,aimBlend,&pose);
 pose.ahead=shoulder.ahead*aimBlend*aimBlend*aimBlend;
 if(s->fireAt){
  PC_MixPose(&p->fire,&shoulderFire,aimBlend,&launch);
  phase=PC_Ease((now-s->fireAt)/(float)p->fireMs);
  launch.range+=12*phase;launch.fov+=3*phase;
  PC_MixPose(&pose,&launch,PC_Ease((now-s->fireAt)/90.0f),&pose);
 }
 weight=PC_Ease(s->weight);size=Com_Clamp(.65f,1.6f,size);
 VectorSubtract(baseEye,origin,offset);radius=sqrt(offset[0]*offset[0]+offset[1]*offset[1]);
 a=atan2(offset[1],offset[0])*180/M_PI;yaw=aim[YAW]+180+pose.angle;
 yaw=(a+weight*AngleSubtract(yaw,a))*M_PI/180;radius+=weight*(pose.range*size-radius);
 AngleVectors(aim,forward,NULL,NULL);
 height=pose.height*size-radius*aimBlend*forward[2];
 pose.fov+=14*aimBlend*fabs(forward[2]);
 VectorSet(eye,origin[0]+cos(yaw)*radius,origin[1]+sin(yaw)*radius,
  origin[2]+offset[2]+weight*(height-offset[2]));
 /* Grow the aim lead late in the swing so the view first clears the fighter. */
 VectorMA(origin,pose.ahead*size,forward,focus);focus[2]+=pose.focus*size;
 VectorSubtract(focus,eye,look);vectoangles(look,look);
 for(i=0;i<3;i++)angles[i]=baseAngles[i]+weight*AngleSubtract(look[i],baseAngles[i]);
 *fov=baseFov+weight*(pose.fov-baseFov);
}
static void PC_Sample(const pcKey_t *keys,int count,float at,pcPose_t *pose,int *from,int *to,float *blend){
 int i;
 for(i=1;i<count&&at>keys[i].at;i++){}
 if(i==count){*pose=keys[i-1].pose;*from=*to=keys[i-1].focus;*blend=0;return;}
 *from=keys[i-1].focus;*to=keys[i].focus;
 *blend=PC_Ease((at-keys[i-1].at)/(keys[i].at-keys[i-1].at));
 PC_MixPose(&keys[i-1].pose,&keys[i].pose,*blend,pose);
}

#ifndef ASC_POWER_CAMERA_TEST
static pcProfile_t pcProfiles[PC_PROFILE_COUNT];
static pcState_t pcState;
static char pcModel[MAX_QPATH];
static int pcPreviewAt,pcPreviewSlot;

void CG_PowerCameraReload(void){
 char model[MAX_QPATH];
 Q_strncpyz(model,pcModel,sizeof(model));
 if(!model[0])return;
 pcModel[0]=0;
 CG_PrecachePowerCamera(model);
}

void CG_PowerCameraPreview(void){
 char value[16];
 int slot;
 trap_Cvar_VariableStringBuffer("developer",value,sizeof(value));
 if(!atoi(value)||!cgs.localServer)return;
 slot=atoi(CG_Argv(1));
 if(slot<1||slot>=PC_PROFILE_COUNT)return;
 CG_PowerCameraReload();
 memset(&pcState,0,sizeof(pcState));
 pcPreviewSlot=slot;
 pcPreviewAt=cg.time;
}
void CG_PrecachePowerCamera(const char *model){
 char path[MAX_QPATH],buffer[8192];fileHandle_t f;int i,n;
 if(!Q_stricmp(pcModel,model)&&pcModel[0])return;
 Q_strncpyz(pcModel,model,sizeof(pcModel));memset(&pcState,0,sizeof(pcState));
 PC_Default(&pcProfiles[0]);for(i=1;i<PC_PROFILE_COUNT;i++)pcProfiles[i]=pcProfiles[0];
 for(i=0;i<3;i++){
  if(i==2)Com_sprintf(path,sizeof(path),"cameras/user/%s.cfg",model);
  else if(i==1)Com_sprintf(path,sizeof(path),"players/%s/powercamera.cfg",model);
  else Q_strncpyz(path,"cameras/powers/default.cfg",sizeof(path));
  n=trap_FS_FOpenFile(path,&f,FS_READ);if(!f)continue;
  if(n<=0||n>=sizeof(buffer)){trap_FS_FCloseFile(f);continue;}
  trap_FS_Read(buffer,n,f);buffer[n]=0;trap_FS_FCloseFile(f);
  if(!PC_Parse(buffer,pcProfiles))CG_Printf(CG_LocalizedText("POWER CAMERA: ignored invalid profile %s\n"),path);
 }
}
void CG_PowerCameraFire(int client,int weapon,qboolean alternate){
 int slot=weapon+(alternate?ALTWEAPON_OFFSET:0);
 if(slot<1||slot>=PC_PROFILE_COUNT)return;
 PC_Fire(&pcState,cg.time,client,slot,&pcProfiles[slot]);
}
void CG_PowerCameraHit(int client,int slot,int victim){
 if(pcState.fireAt&&pcState.client==client&&pcState.weapon==slot
  &&victim>=0&&victim<MAX_CLIENTS&&victim!=client)
  pcState.impactTarget=victim+1;
}

static void PC_SceneAnchors(const playerState_t *ps,int slot,qboolean fired,vec3_t anchors[PC_FOCUS_COUNT]){
 centity_t *self=&cg_entities[ps->clientNum],*rival;
 orientation_t marker;
 cg_userWeapon_t *fx=CG_FindUserWeaponGraphics(ps->clientNum,slot);
 vec3_t forward;
 int i,best=-1,bestTime=0,target=ps->lockedTarget-1;
 if(fired&&pcState.impactTarget)target=pcState.impactTarget-1;
 VectorCopy(ps->origin,anchors[PC_BODY]);
 VectorCopy(ps->origin,anchors[PC_FACE]);
 anchors[PC_FACE][2]+=ps->viewheight;
 if(!cgs.clientinfo[ps->clientNum].fullBodyIQM[CG_PlayerModelTier(self)]
  &&CG_GetTagOrientationFromPlayerEntityHeadModel(self,"tag_eyes",&marker))
  VectorCopy(marker.origin,anchors[PC_FACE]);
 AngleVectors(ps->viewangles,forward,NULL,NULL);
 VectorMA(anchors[PC_FACE],36,forward,anchors[PC_ORB]);
 if(fx&&fx->chargeTag[0][0]&&CG_GetTagOrientationFromPlayerEntity(self,fx->chargeTag[0],&marker))
  VectorCopy(marker.origin,anchors[PC_ORB]);
 if(cg.snap){
  for(i=0;i<cg.snap->numEntities;i++){
   const entityState_t *es=&cg.snap->entities[i];
   if((es->eType!=ET_MISSILE&&es->eType!=ET_BEAMHEAD)||es->weapon!=slot||es->clientNum!=ps->clientNum)continue;
   if(!fired&&es->time2!=ASC_HELD_POWER_VISUAL_TAG)continue;
   if(fired&&(es->time2==ASC_HELD_POWER_VISUAL_TAG||es->pos.trTime+150<pcState.fireAt))continue;
   if(best<0||es->pos.trTime>bestTime){best=es->number;bestTime=es->pos.trTime;}
  }
  if(best>=0&&best<MAX_GENTITIES&&cg_entities[best].currentValid)
   VectorCopy(cg_entities[best].lerpOrigin,anchors[PC_ORB]);
 }
 if(fired&&best>=0)VectorCopy(anchors[PC_ORB],anchors[PC_RIVAL]);
 else{
  VectorMA(ps->origin,180,forward,anchors[PC_RIVAL]);
  anchors[PC_RIVAL][2]+=ps->viewheight;
 }
 if(target>=0&&target<MAX_CLIENTS&&(pcState.impactTarget||ps->timers[tmLockSightLoss]<=0)){
  rival=&cg_entities[target];
  if(rival->currentValid&&rival->currentState.eType==ET_PLAYER&&
   !(rival->currentState.playerBitFlags&(usingZanzoken|isDead))){
   VectorCopy(rival->lerpOrigin,anchors[PC_RIVAL]);anchors[PC_RIVAL][2]+=22;
  }
 }
}

static qboolean PC_KeyedPose(const playerState_t *ps,const pcProfile_t *p,int slot,
 float baseFov,vec3_t eye,vec3_t angles,float *lens,vec3_t focus){
 pcPose_t pose,prior;int from,to,oldFrom,oldTo,age,i;
 float alpha,oldAlpha,transition,weight,scale,radius,yaw,baseYaw,tracking;
 vec3_t anchors[PC_FOCUS_COUNT],delta,forward,previous,view;
 qboolean fired=pcState.fireAt>0;
 age=cg.time-pcState.fireAt;
 if(fired&&p->fireCount)PC_Sample(p->fireKeys,p->fireCount,age,&pose,&from,&to,&alpha);
 else if(p->chargeCount)PC_Sample(p->chargeKeys,p->chargeCount,pcState.charge*100,&pose,&from,&to,&alpha);
 else return qfalse;
 PC_SceneAnchors(ps,slot,fired,anchors);
 VectorSubtract(anchors[to],anchors[from],delta);VectorMA(anchors[from],alpha,delta,focus);
 if(fired&&p->fireCount&&p->chargeCount&&age<130){
  PC_Sample(p->chargeKeys,p->chargeCount,pcState.charge*100,&prior,&oldFrom,&oldTo,&oldAlpha);
  VectorSubtract(anchors[oldTo],anchors[oldFrom],delta);
  VectorMA(anchors[oldFrom],oldAlpha,delta,previous);
  transition=PC_Ease(age/130.0f);
  VectorSubtract(focus,previous,delta);VectorMA(previous,transition,delta,focus);
  PC_MixPose(&prior,&pose,transition,&pose);
 }
 scale=Com_Clamp(.65f,1.6f,ps->viewheight/26.0f);
 AngleVectors(ps->viewangles,forward,NULL,NULL);
 VectorMA(focus,pose.ahead*scale,forward,focus);
 focus[2]+=pose.focus*scale;
 if(pcState.focusTime&&cg.time>=pcState.focusTime&&cg.time-pcState.focusTime<=150){
  tracking=Com_Clamp(0,1,(cg.time-pcState.focusTime)/85.0f);
  VectorSubtract(focus,pcState.trackedFocus,delta);
  VectorMA(pcState.trackedFocus,tracking,delta,focus);
 }
 VectorCopy(focus,pcState.trackedFocus);pcState.focusTime=cg.time;
 weight=PC_Ease(pcState.weight);
 VectorSubtract(cg.refdef.vieworg,ps->origin,delta);
 baseYaw=atan2(delta[1],delta[0])*180/M_PI;
 yaw=(baseYaw+weight*AngleSubtract(ps->viewangles[YAW]+180+pose.angle,baseYaw))*M_PI/180;
 radius=sqrt(delta[0]*delta[0]+delta[1]*delta[1]);
 radius+=weight*(pose.range*scale-radius);
 VectorSet(eye,ps->origin[0]+cos(yaw)*radius,ps->origin[1]+sin(yaw)*radius,
  ps->origin[2]+delta[2]+weight*(pose.height*scale-delta[2]));
 VectorSubtract(focus,eye,view);
 if(VectorLengthSquared(view)<1)return qfalse;
 vectoangles(view,view);
 for(i=0;i<3;i++)angles[i]=cg.refdefViewAngles[i]+weight*AngleSubtract(view[i],cg.refdefViewAngles[i]);
 *lens=baseFov+weight*(pose.fov-baseFov);
 return qtrue;
}

static void CG_PowerCamera(void){
 playerState_t *ps=&cg.predictedPlayerState;pcProfile_t *p;
 vec3_t eye,angles,focus,anchor,resolved;float lens,baseFov,pct;int slot,charging,previewAge;
 qboolean active;
 if(!cg_powerCamera.integer||!cg.renderingThirdPerson||CG_IsSpectating()||CG_IsPhotoCamera()
  ||(cg.ascendantActiveCamera!=1&&cg.ascendantActiveCamera!=2&&cg.ascendantActiveCamera!=9)
  ||cg_ascendantCameraMode.integer==0||cg.zoomed
  ||CG_IsSoarCamera()||CG_IsTransformOpponentCamera()||BG_ZCounterRole(ps)
  ||CG_CameraSettingsPreviewActive()||BG_TournamentIsKnockedOut(ps)
  ||ps->pm_type!=PM_NORMAL||ps->timers[tmTransform]>1||ps->timers[tmKnockback]>0||ps->timers[tmFreeze]>0
  ||ps->powerLevel[plCurrent]<=0||ps->bitFlags&(usingMelee|usingZanzoken|isDead|isUnconcious|isStruggling|isCrashed)){
  memset(&pcState,0,sizeof(pcState));pcPreviewAt=0;return;
 }
 charging=ps->weaponstate==WEAPON_CHARGING||ps->weaponstate==WEAPON_ALTCHARGING;
 slot=ps->weapon+((ps->weaponstate==WEAPON_ALTCHARGING||ps->weaponstate==WEAPON_ALTGUIDING||ps->weaponstate==WEAPON_ALTFIRING)?ALTWEAPON_OFFSET:0);
 /* Cooling state loses the alt marker: keep the event's slot through the return. */
 if(!charging&&pcState.initialized&&ps->weapon==((pcState.weapon-1)%MAX_PLAYERWEAPONS)+1)slot=pcState.weapon;
 previewAge=cg.time-pcPreviewAt;
 if(pcPreviewAt&&(previewAge<0||previewAge>2200+pcProfiles[pcPreviewSlot].fireMs+pcProfiles[pcPreviewSlot].returnMs+100))
  pcPreviewAt=0;
 if(pcPreviewAt){slot=pcPreviewSlot;charging=previewAge<2200;}
 if(slot<1||slot>=PC_PROFILE_COUNT)return;
 p=&pcProfiles[slot];if(!p->enabled){memset(&pcState,0,sizeof(pcState));return;}
 pct=pcPreviewAt?Com_Clamp(0,100,previewAge/22.0f):ps->stats[slot>MAX_PLAYERWEAPONS?stChargePercentSecondary:stChargePercentPrimary];
 if(pcPreviewAt&&!charging&&!pcState.fireAt)PC_Fire(&pcState,cg.time,ps->clientNum,slot,p);
 active=PC_Step(&pcState,cg.time,ps->clientNum,slot,charging,pct,ps->origin,p);
 if(!active)return;
 baseFov=cg.ascendantActiveCamera==2?cg.ascendantCameraFov:
  ps->lockedTarget>0?cg_lockedFov.value:cg_thirdPersonFov.value;
 if(!PC_KeyedPose(ps,p,slot,baseFov,eye,angles,&lens,focus))
  PC_Pose(&pcState,p,cg.time,ps->origin,ps->viewangles,ps->viewheight/26.0f,cg.refdef.vieworg,cg.refdefViewAngles,baseFov,eye,angles,&lens,focus);
 VectorCopy(ps->origin,anchor);anchor[2]+=8;
 if(ASC_ResolveCameraClip(anchor,eye,ps->clientNum,resolved)){
  if(Distance(resolved,anchor)<20)return;
  VectorCopy(resolved,eye);VectorSubtract(focus,eye,angles);vectoangles(angles,angles);angles[ROLL]=0;
 }
 VectorCopy(eye,cg.refdef.vieworg);VectorCopy(angles,cg.refdefViewAngles);
 cg.ascendantActiveCamera=8;cg.ascendantCameraFov=lens;
}
void CG_PowerCameraInspect(void){
 char value[16];trap_Cvar_VariableStringBuffer("developer",value,sizeof(value));if(!atoi(value))return;
 CG_Printf("Power camera: model=%s client=%d weapon=%d state=%d charge=%d/%d weight=%.3f shoulder=%.3f fireAge=%d camera=%d director=%d fov=%.2f eye=%.1f,%.1f,%.1f aim=%.1f,%.1f\n",pcModel,cg.predictedPlayerState.clientNum,cg.predictedPlayerState.weapon,cg.predictedPlayerState.weaponstate,cg.predictedPlayerState.stats[stChargePercentPrimary],cg.predictedPlayerState.stats[stChargePercentSecondary],pcState.weight,pcState.aimWeight,pcState.fireAt?cg.time-pcState.fireAt:-1,cg.ascendantActiveCamera,cg.ascendantDirectorFraming,cg.refdef.fov_x,cg.refdef.vieworg[0],cg.refdef.vieworg[1],cg.refdef.vieworg[2],cg.predictedPlayerState.viewangles[0],cg.predictedPlayerState.viewangles[1]);
}
#endif
