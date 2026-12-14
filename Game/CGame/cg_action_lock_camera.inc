/* Dynamic arena lock camera; presentation never changes the combat aim. */
typedef struct {
 int lastTime,client,target;
 vec3_t eye,focus,origin;
 float heading,fovOffset,boost,orbitSide;
} ascActionLock_t;
static void ASC_ActionLockFrame(ascActionLock_t *s,int now,int client,int target,
 const vec3_t self,const vec3_t rival,float orbit,float pitch,float range,
 float height,float slide,qboolean soaring,vec3_t eye,vec3_t focus) {
 vec3_t direction,forward,right,goal,look,angles;
 float distance,yaw,blend,back,dt,horizontal,speed,tilt,lens,lateral;
 qboolean reset;
 VectorSubtract(rival,self,direction);distance=VectorNormalize(direction);
 reset=!s->lastTime || s->client!=client || s->target!=target
  || now<s->lastTime || now-s->lastTime>200
  || DistanceSquared(self,s->origin)>256*256;
 dt=Com_Clamp(0,100,now-s->lastTime)*.009241962f;
 blend=reset?1:1-(1-dt*.5f+dt*dt/12)/(1+dt*.5f+dt*dt/12);
 speed=reset || now==s->lastTime ? 0 : Distance(self,s->origin)*1000/(now-s->lastTime);
 horizontal=sqrt(direction[0]*direction[0]+direction[1]*direction[1]);
 /* Retain yaw through the vertical pole instead of flipping180 degrees. */
 yaw=horizontal>.025f ? RAD2DEG(atan2(direction[1],direction[0])) : (reset?0:s->heading);
 if(reset)s->heading=yaw;
 else s->heading=AngleNormalize180(s->heading+blend*AngleNormalize180(yaw-s->heading));
 tilt=-RAD2DEG(atan2(direction[2],horizontal));
 VectorSet(angles,Com_Clamp(-55,55,tilt+pitch),s->heading+Com_Clamp(-12,12,orbit),0);
 AngleVectors(angles,forward,right,NULL);VectorScale(right,-1,right);
 /* Keep the arm attached to the fighter while damping orbit and lens. */
 s->boost=reset ? (float)soaring : s->boost+blend*((float)soaring-s->boost);
 lateral=reset || now==s->lastTime ? 0 :
  DotProduct(self,right)-DotProduct(s->origin,right);
 if(!reset && now!=s->lastTime)
  lateral=Com_Clamp(-1,1,lateral*2.0f/(now-s->lastTime));
 s->orbitSide=reset ? 0 : s->orbitSide+blend*(lateral*s->boost-s->orbitSide);
 VectorCopy(rival,look);look[2]+=12;
 VectorMA(look,-s->boost*Com_Clamp(0,180,distance*.20f),direction,look);
 back=Com_Clamp(80,600,range+45+Com_Clamp(0,78,distance*.08f)+Com_Clamp(0,26,speed*.012f)+s->boost*78);
 VectorMA(self,-back,forward,goal);
 /* A small shoulder offset reveals a rival directly behind our fighter's
  * silhouette. Keep the user slide and the SOAR strafe offset additive. */
 VectorMA(goal,22*Com_Clamp(.4f,1,1.25f-distance*.0012f)
  +Com_Clamp(-24,24,slide*.25f)-s->orbitSide*65,right,goal);
 goal[2]+=Com_Clamp(-100,150,height)+24+s->boost*14;
 VectorSubtract(s->eye,s->origin,eye);VectorAdd(self,eye,eye);
 VectorSubtract(goal,eye,goal);VectorMA(eye,blend,goal,eye);
 VectorSubtract(s->focus,s->origin,focus);VectorAdd(self,focus,focus);
 VectorSubtract(look,focus,look);VectorMA(focus,blend,look,focus);
 lens=Com_Clamp(-5,8,(distance-180)*.016f)+Com_Clamp(0,2,speed*.001f)+s->boost*12;
 s->fovOffset=reset?lens:s->fovOffset+blend*(lens-s->fovOffset);
 VectorCopy(eye,s->eye);VectorCopy(focus,s->focus);VectorCopy(self,s->origin);
 s->lastTime=now;s->client=client;s->target=target;
}
