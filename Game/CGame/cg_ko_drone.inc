static struct {
	qboolean active, held, eligible;
	int time, sent, spawn;
	vec3_t origin, angles;
} ascKODrone;
qboolean CG_KOExploring(void) {return ascKODrone.active;}
static qboolean CG_UpdateKODrone(void) {
	playerState_t *ps=&cg.predictedPlayerState;
	usercmd_t cmd;trace_t tr;vec3_t forward,right,move,end,delta;
	float seconds,speed;int axis,inputMax,up; qboolean eligible,held;
	static vec3_t mins={-4,-4,-4},maxs={4,4,4};
	if(ascKODrone.time==cg.time) return ascKODrone.active;
	trap_GetUserCmd(trap_GetCurrentCmdNumber(),&cmd);
	held=(cmd.buttons & BUTTON_POWERLEVEL)!=0;
	eligible=BG_TournamentIsKnockedOut(ps) && !(ps->bitFlags & isDead)
		&& ps->persistant[PERS_TEAM]!=TEAM_SPECTATOR && !(ps->pm_flags & PMF_FOLLOW)
		&& ps->powerLevel[plKiGrabOwner]<=0 && !CG_IsPhotoCamera();
	if(!eligible || cg.time<ascKODrone.time || ascKODrone.spawn!=ps->persistant[PERS_SPAWN_COUNT]) {
		if(ascKODrone.active) trap_SendClientCommand("asc_ko_drone 0");
		ascKODrone.active=qfalse;
	}
	if(eligible && ascKODrone.eligible && held && !ascKODrone.held && !(cmd.buttons & BUTTON_TALK)) {
		ascKODrone.active=!ascKODrone.active;
		if(ascKODrone.active) {
			VectorCopy(ps->origin,ascKODrone.origin);ascKODrone.origin[2]+=24;
			ascKODrone.sent=0;cg.ascendantDroneInitialized=qfalse;
		} else trap_SendClientCommand("asc_ko_drone 0");
	}
	ascKODrone.held=held;ascKODrone.eligible=eligible;
	seconds=Com_Clamp(0,200,cg.time-ascKODrone.time)*0.001f;
	ascKODrone.spawn=ps->persistant[PERS_SPAWN_COUNT];ascKODrone.time=cg.time;
	if(!ascKODrone.active) return qfalse;
	for(axis=0;axis<2;axis++) ascKODrone.angles[axis]=SHORT2ANGLE(cmd.angles[axis]+ps->delta_angles[axis]);
	ascKODrone.angles[PITCH]=Com_Clamp(-89,89,AngleNormalize180(ascKODrone.angles[PITCH]));
	ascKODrone.angles[ROLL]=0;
	AngleVectors(ascKODrone.angles,forward,right,NULL);
	VectorScale(forward,cmd.forwardmove,move);VectorMA(move,cmd.rightmove,right,move);
	up=(int)Com_Clamp(-127,127,cmd.upmove+((cmd.buttons & BUTTON_JUMP)?127:0));
	move[2]+=up;
	inputMax=abs(cmd.forwardmove);
	if(abs(cmd.rightmove)>inputMax) inputMax=abs(cmd.rightmove);
	if(abs(up)>inputMax) inputMax=abs(up);
	if(cmd.buttons & BUTTON_TALK) inputMax=0;
	VectorNormalize(move);
	speed=BG_FighterMoveSpeed(ps)*BG_FlightSpeedFactor((cmd.buttons & BUTTON_BOOST)!=0,cmd.buttons);
	VectorMA(ascKODrone.origin,seconds*speed*inputMax/127,move,end);
	VectorSubtract(end,ps->origin,delta);
	if(VectorLength(delta)>3900) {VectorNormalize(delta);VectorMA(ps->origin,3900,delta,end);}
	CG_Trace(&tr,ascKODrone.origin,mins,maxs,end,ps->clientNum,MASK_CAMERACLIP);
	if(!tr.startsolid && !tr.allsolid) {
		VectorCopy(tr.endpos,ascKODrone.origin);
		if(tr.fraction<1) {
			/* Keep the tangential movement when looking partly into a floor or wall. */
			VectorSubtract(end,tr.endpos,delta);
			VectorMA(end,-DotProduct(delta,tr.plane.normal),tr.plane.normal,end);
			VectorSubtract(end,ps->origin,delta);
			if(VectorLength(delta)>3900) {VectorNormalize(delta);VectorMA(ps->origin,3900,delta,end);}
			CG_Trace(&tr,ascKODrone.origin,mins,maxs,end,ps->clientNum,MASK_CAMERACLIP);
			if(!tr.startsolid && !tr.allsolid) VectorCopy(tr.endpos,ascKODrone.origin);
		}
	}
	if(!ascKODrone.sent || cg.time-ascKODrone.sent>=200) {
		trap_SendClientCommand(va("asc_ko_drone 1 %.1f %.1f %.1f",ascKODrone.origin[0],ascKODrone.origin[1],ascKODrone.origin[2]));
		ascKODrone.sent=cg.time;
	}
	return qtrue;
}
static void CG_KODroneCamera(void) {
	VectorCopy(ascKODrone.origin,cg.refdef.vieworg);
	/* CG_AscendantDroneCamera supplies the existing damping/FOV/collision.
 	 * Cancel its height offset: origin is already a collision-tested eye. */
	cg.refdef.vieworg[2]-=Com_Clamp(-100,100,cg_droneSettings[4].value);
	VectorCopy(ascKODrone.angles,cg.refdefViewAngles);
	CG_AscendantDroneCamera();
}
