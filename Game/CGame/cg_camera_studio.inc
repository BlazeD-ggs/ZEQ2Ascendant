/* Isolated local viewport. The editor supplies a bounded pose, not commands. */
typedef struct {
 char model[46];
 int slot, tier, fired, rival, from, to;
 int aura;
 float auraRoll;
 float progress, blend, motion;
 pcPose_t pose;
} studioPose_t;

static studioPose_t studioPose;
static int studioReadAt;
static qboolean studioReady,studioAnnounced;
static char studioRequested[46];

static qboolean CG_StudioInteger(char **cursor,int maximum,int *out) {
 float v;
 if(!PC_Number(cursor,-1000,1000,&v)||v<0||v>maximum||(int)v!=v)return qfalse;
 *out=(int)v;
 return qtrue;
}

static qboolean CG_StudioRead(studioPose_t *out) {
 studioPose_t next;
 char data[512],*read=data,*s;
 fileHandle_t handle;
 int i,len;
 len=trap_FS_FOpenFile("studio/preview.cam.cfg",&handle,FS_READ);
 if(!handle)return qfalse;
 if(len<=0||len>=sizeof(data)){trap_FS_FCloseFile(handle);return qfalse;}
 trap_FS_Read(data,len,handle);trap_FS_FCloseFile(handle);data[len]=0;
 if(strcmp(COM_Parse(&read),"studio1"))return qfalse;
 s=COM_Parse(&read);
 if(!s[0]||strlen(s)>=sizeof(next.model)||!strcmp(s,".")||strstr(s,".."))return qfalse;
 for(i=0;s[i];i++)
  if(!((s[i]>='a'&&s[i]<='z')||(s[i]>='A'&&s[i]<='Z')||(s[i]>='0'&&s[i]<='9')
    ||s[i]=='_'||s[i]=='-'||s[i]=='('||s[i]==')'||s[i]=='.'))return qfalse;
 Q_strncpyz(next.model,s,sizeof(next.model));
 if(!CG_StudioInteger(&read,PC_PROFILE_COUNT-1,&next.slot)||!next.slot
  ||!CG_StudioInteger(&read,7,&next.tier)
  ||!CG_StudioInteger(&read,1,&next.fired)||!CG_StudioInteger(&read,1,&next.rival)
  ||!CG_StudioInteger(&read,PC_FOCUS_COUNT-1,&next.from)||!CG_StudioInteger(&read,PC_FOCUS_COUNT-1,&next.to)
  ||!PC_Number(&read,0,100,&next.progress)||!PC_Number(&read,0,1,&next.blend)
  ||!PC_Number(&read,0,1,&next.motion)||!PC_ReadPose(&read,&next.pose))return qfalse;
 s=COM_Parse(&read);
 next.aura=!strcmp(s,"aura")?1:!strcmp(s,"idleAura")?2:!strcmp(s,"guardAura")?3:0;
 next.auraRoll=0;
 if(s[0]&&!next.aura)return qfalse;
 if(next.aura){
  char *extra=read;
  if(COM_Parse(&extra)[0]){
   if(!PC_Number(&read,0,1800,&next.pose.range))return qfalse;
   extra=read;
   if(COM_Parse(&extra)[0] && !PC_Number(&read,-180,180,&next.pose.angle))return qfalse;
   extra=read;
   if(COM_Parse(&extra)[0] && !PC_Number(&read,-1200,1200,&next.pose.height))return qfalse;
   extra=read;
   if(COM_Parse(&extra)[0] && !PC_Number(&read,-180,180,&next.auraRoll))return qfalse;
  }
 }
 if(COM_Parse(&read)[0])return qfalse;
 *out=next;
 return qtrue;
}

static void CG_StudioPower(const cg_userWeapon_t *power,const vec3_t origin) {
 refEntity_t effect;
 qhandle_t model,skin,shader;
 float size,fraction,light;
 vec3_t color,mins,maxs,bounds;
 float radius;
 int j;
 if(!power)return;
 if(studioPose.fired){
  model=power->missileModel;skin=power->missileSkin;shader=power->missileShader;
  size=power->missileSize;light=power->missileDlightRadius;
  VectorCopy(power->missileDlightColor,color);
 }else{
  model=power->chargeModel;skin=power->chargeSkin;shader=power->chargeShader;
  fraction=power->chargeGrowth?Com_Clamp(0,1,(studioPose.progress-power->chargeStartPct)
   / Com_Clamp(1,100,power->chargeEndPct-power->chargeStartPct)):0;
  size=power->chargeStartsize+fraction*(power->chargeEndsize-power->chargeStartsize);
  light=power->chargeDlightStartRadius+fraction*(power->chargeDlightEndRadius-power->chargeDlightStartRadius);
  VectorCopy(power->chargeDlightColor,color);
 }
 if(!model&&!shader)return;
 memset(&effect,0,sizeof(effect));
 VectorCopy(origin,effect.origin);
 VectorCopy(origin,effect.oldorigin);
 AxisClear(effect.axis);
 if(model){
  effect.reType=RT_MODEL;effect.hModel=model;effect.customSkin=skin;
  effect.nonNormalizedAxes=qtrue;size=Com_Clamp(.05f,12,size);
  /* Keep the authored asset readable at studio scale, including ultimates
   * designed to fill a battlefield. Live game dimensions are untouched. */
  trap_R_ModelBounds(model,mins,maxs);
  VectorSubtract(maxs,mins,bounds);
  radius=VectorLength(bounds)*.5f;
  if(radius>0&&radius*size>32)size=32/radius;
  for(j=0;j<3;j++)VectorScale(effect.axis[j],size,effect.axis[j]);
 }else{
  effect.reType=RT_SPRITE;effect.customShader=shader;
  effect.radius=Com_Clamp(6,32,4*size);
 }
 memset(effect.shaderRGBA,255,sizeof(effect.shaderRGBA));
 trap_R_AddRefEntityToScene(&effect);
 if(light>0)trap_R_AddLightToScene(origin,Com_Clamp(12,160,light),color[0],color[1],color[2]);
}

static qboolean CG_CameraStudioFrame(void) {
 static centity_t caster,partner;
 cg_userWeapon_t *power;
 playerState_t *ps=&cg.predictedPlayerState;
 vec3_t anchors[PC_FOCUS_COUNT],eye,focus,delta,angles,muzzle;
 orientation_t marker;
 refdef_t shot;
 char enabled[8];
 static const vec4_t background={.025f,.052f,.087f,1};
 float yaw,aspect;
 int slot,tier,i,anim;
 if(!cgs.localServer)return qfalse;
 trap_Cvar_VariableStringBuffer("cg_cameraStudio",enabled,sizeof(enabled));
 if(!atoi(enabled))return qfalse;
 if(cg.time>=studioReadAt||cg.time+150<studioReadAt){
  studioReadAt=cg.time+45;
  if(CG_StudioRead(&studioPose))studioReady=qtrue;
 }
 if(!studioReady)return qfalse;
 if(Q_stricmp(studioRequested,studioPose.model)){
  Q_strncpyz(studioRequested,studioPose.model,sizeof(studioRequested));
  trap_SendConsoleCommand(va("model %s/default\nheadmodel %s/default\n",studioRequested,studioRequested));
 }
 cg.renderingThirdPerson=qtrue;
 memset(&shot,0,sizeof(shot));
 shot.width=cgs.glconfig.vidWidth;shot.height=cgs.glconfig.vidHeight;
 shot.time=cg.time;shot.rdflags=RDF_NOWORLDMODEL;
 if(shot.width<1||shot.height<1)return qtrue;
 slot=(studioPose.slot-1)%MAX_PLAYERWEAPONS+1;
 anim=studioPose.fired?ANIM_KI_ATTACK1_FIRE:ANIM_KI_ATTACK1_PREPARE;
 if(studioPose.slot>MAX_PLAYERWEAPONS)
  anim=studioPose.fired?ANIM_KI_ATTACK1_ALT_FIRE:ANIM_KI_ATTACK1_ALT_PREPARE;
 anim+=(slot-1)*2;
 caster.currentState.eType=ET_PLAYER;
 caster.currentState.clientNum=caster.currentState.number=ps->clientNum;
 caster.currentState.tier=cgs.clientinfo[ps->clientNum].legsModel[studioPose.tier]?studioPose.tier:0;
 if(studioPose.aura)anim=studioPose.aura==1?ANIM_FLY_FORWARD:studioPose.aura==3?ANIM_PUSH:ANIM_IDLE;
 caster.currentState.playerBitFlags=studioPose.aura==1?(usingFlight|usingSoar):atopGround;
 caster.currentState.eFlags=studioPose.aura?EF_AURA:0;
 if (studioPose.aura==3) {
  caster.currentState.eFlags=EF_BLAST_GUARD;
  caster.currentState.playerBitFlags=usingBlock|usingFlight;
 }
 VectorSet(caster.currentState.pos.trDelta,studioPose.aura==1?3200:0,0,0);
 caster.currentState.attackPowerCurrent=caster.currentState.attackPowerTotal=32767;
 caster.currentState.legsAnim=caster.currentState.torsoAnim=anim;
 caster.currentState.weapon=slot;
 caster.currentState.weaponstate=WEAPON_READY;
 /* Keep a stable stage near the local spawn so the renderer can sample light. */
 VectorCopy(ps->origin,caster.lerpOrigin);VectorClear(caster.lerpAngles);
 VectorCopy(caster.lerpOrigin,caster.currentState.pos.trBase);
 VectorCopy(caster.lerpOrigin,anchors[PC_BODY]);
 VectorCopy(caster.lerpOrigin,anchors[PC_FACE]);anchors[PC_FACE][2]+=26;
 VectorCopy(caster.lerpOrigin,anchors[PC_ORB]);anchors[PC_ORB][0]+=30;anchors[PC_ORB][2]+=26;
 VectorCopy(caster.lerpOrigin,anchors[PC_RIVAL]);anchors[PC_RIVAL][0]+=190;anchors[PC_RIVAL][2]+=24;
 yaw=(180+studioPose.pose.angle)*M_PI/180;
 VectorSet(eye,anchors[PC_BODY][0]+cos(yaw)*studioPose.pose.range,
  anchors[PC_BODY][1]+sin(yaw)*studioPose.pose.range,
  anchors[PC_BODY][2]+studioPose.pose.height);
 VectorCopy(eye,cg.refdef.vieworg);
 if(cgs.clientinfo[ps->clientNum].infoValid){
  /* Avoid broadcasting or altering animation and input on the local server. */
  CG_SetSoarStudioPreview(studioPose.aura);
  CG_Player(&caster);
  CG_SetSoarStudioPreview(0);
  tier=CG_PlayerModelTier(&caster);
  if(!cgs.clientinfo[ps->clientNum].fullBodyIQM[tier]
   &&CG_GetTagOrientationFromPlayerEntityHeadModel(&caster,"tag_eyes",&marker))
   VectorCopy(marker.origin,anchors[PC_FACE]);
 }
 power=studioPose.aura?NULL:CG_FindUserWeaponGraphics(ps->clientNum,studioPose.slot);
 if(power&&power->chargeTag[0][0]
  &&CG_GetTagOrientationFromPlayerEntity(&caster,power->chargeTag[0],&marker))
  VectorCopy(marker.origin,anchors[PC_ORB]);
 VectorCopy(anchors[PC_ORB],muzzle);
 if(studioPose.fired){
  anchors[PC_ORB][0]+=32+studioPose.motion*160;
  if(power&&power->missileTrailShader&&power->missileTrailRadius>0)
   CG_DrawLine(muzzle,anchors[PC_ORB],Com_Clamp(2,12,power->missileTrailRadius),power->missileTrailShader,1);
 }
 if(studioPose.rival){
  for(i=0;i<MAX_CLIENTS;i++){
   if(i==ps->clientNum||!cgs.clientinfo[i].infoValid)continue;
   partner.currentState=caster.currentState;
   partner.currentState.clientNum=partner.currentState.number=i;
   partner.currentState.tier=0;
   partner.currentState.legsAnim=partner.currentState.torsoAnim=ANIM_IDLE;
   VectorCopy(anchors[PC_RIVAL],partner.lerpOrigin);partner.lerpOrigin[2]-=24;
   VectorSet(partner.lerpAngles,0,180,0);
   VectorCopy(partner.lerpOrigin,partner.currentState.pos.trBase);
   CG_Player(&partner);
   break;
  }
 }
 CG_StudioPower(power,anchors[PC_ORB]);
 VectorSubtract(anchors[studioPose.to],anchors[studioPose.from],delta);
 VectorMA(anchors[studioPose.from],studioPose.blend,delta,focus);
 focus[0]+=studioPose.pose.ahead;focus[2]+=studioPose.pose.focus;
 VectorSubtract(focus,eye,delta);
 if(VectorLengthSquared(delta)<1)VectorSet(delta,1,0,0);
 vectoangles(delta,angles);angles[ROLL]=studioPose.auraRoll;AnglesToAxis(angles,shot.viewaxis);
 VectorCopy(eye,shot.vieworg);
 shot.fov_x=studioPose.pose.fov;
 aspect=(float)shot.width/shot.height;
 shot.fov_y=atan2(tan(shot.fov_x*M_PI/360),aspect)*360/M_PI;
 trap_R_SetColor(background);
 trap_R_DrawStretchPic(0,0,shot.width,shot.height,0,0,1,1,cgs.media.whiteShader);
 trap_R_SetColor(NULL);
 trap_R_RenderScene(&shot);
 if(!studioAnnounced){
  fileHandle_t signal;
  trap_FS_FOpenFile("studio/ready.cfg",&signal,FS_WRITE);
  if(signal){trap_FS_Write("ready\n",6,signal);trap_FS_FCloseFile(signal);studioAnnounced=qtrue;}
 }
 return qtrue;
}
