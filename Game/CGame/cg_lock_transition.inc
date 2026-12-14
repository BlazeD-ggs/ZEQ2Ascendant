/* Only normal third-person free/lock changes blend; special shots own cuts. */
static void CG_BlendLockTransition(void) {
 static int lastTime,lastClient=-1,lastLock,start;static qboolean valid,blending;
 static vec3_t previous,previousAngles,from,fromAngles,origin;
 static float previousFov,fromFov;
 vec3_t anchor,resolved;float t;int i,lock=cg.predictedPlayerState.lockedTarget;
 qboolean normal=cg.renderingThirdPerson&&(cg.ascendantActiveCamera==1||cg.ascendantActiveCamera==9||cg.ascendantActiveCamera==12)
  &&cg.predictedPlayerState.pm_type==PM_NORMAL&&!CG_IsSoarCamera()&&!CG_IsPhotoCamera();
 if(!normal||!valid||lastClient!=cg.predictedPlayerState.clientNum||cg.time<lastTime||cg.time-lastTime>200
  ||DistanceSquared(origin,cg.predictedPlayerState.origin)>256*256){blending=qfalse;}
 else if((lock>0)!=(lastLock>0)){
  VectorCopy(previous,from);VectorCopy(previousAngles,fromAngles);fromFov=previousFov;start=cg.time;blending=qtrue;
 }
 ascLockTransitionLens=normal&&blending;
 if(normal&&cg.ascendantActiveCamera==1)cg.ascendantCameraFov=lock>0?cg_lockedFov.value:cg_thirdPersonFov.value;
 if(normal&&blending){
  t=Com_Clamp(0,1,(cg.time-start)/360.0f);t=t*t*(3-2*t);
  for(i=0;i<3;i++){
   cg.refdef.vieworg[i]=from[i]+(cg.refdef.vieworg[i]-from[i])*t;
   cg.refdefViewAngles[i]=fromAngles[i]+AngleNormalize180(cg.refdefViewAngles[i]-fromAngles[i])*t;
  }
  cg.ascendantCameraFov=fromFov+(cg.ascendantCameraFov-fromFov)*t;
  VectorCopy(cg.predictedPlayerState.origin,anchor);anchor[2]+=12;
  ASC_ResolveCameraClip(anchor,cg.refdef.vieworg,cg.predictedPlayerState.clientNum,resolved);
  VectorCopy(resolved,cg.refdef.vieworg);if(t>=1)blending=qfalse;
 }
 valid=normal;lastTime=cg.time;lastClient=cg.predictedPlayerState.clientNum;lastLock=lock;
 VectorCopy(cg.refdef.vieworg,previous);VectorCopy(cg.refdefViewAngles,previousAngles);
 VectorCopy(cg.predictedPlayerState.origin,origin);previousFov=cg.ascendantCameraFov;
}
