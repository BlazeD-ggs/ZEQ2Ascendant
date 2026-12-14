static qboolean CG_IsKOCarryCamera(void) {
	playerState_t *ps=&cg.predictedPlayerState;
	int holder=ps->powerLevel[plKiGrabOwner]-1;
	return BG_TournamentIsKnockedOut(ps) && !(ps->bitFlags & isDead)
		&& ps->persistant[PERS_TEAM]!=TEAM_SPECTATOR && !(ps->pm_flags & PMF_FOLLOW)
		&& holder>=0 && holder<cgs.maxclients && holder!=ps->clientNum
		&& cg_entities[holder].currentValid && cg_entities[holder].currentState.eType==ET_PLAYER;
}
static void CG_KOCarryCamera(void) {
	static vec3_t previous;
	static int lastTime,lastHolder=-1;
	playerState_t *ps=&cg.predictedPlayerState;
	int holder=ps->powerLevel[plKiGrabOwner]-1;
	vec3_t focus,axis,side,desired,resolved,delta;
	float separation,range,blend;
	VectorSubtract(cg_entities[holder].lerpOrigin,ps->origin,axis);
	separation=VectorNormalize(axis);axis[2]=0;
	if(VectorNormalize(axis)<.01f) VectorSet(axis,1,0,0);
	VectorSet(side,-axis[1],axis[0],0);
	VectorAdd(cg_entities[holder].lerpOrigin,ps->origin,focus);VectorScale(focus,.5f,focus);focus[2]+=18;
	range=Com_Clamp(260,500,separation*1.4f);
	VectorMA(focus,range,side,desired);VectorMA(desired,-60,axis,desired);desired[2]+=35;
	ASC_ResolveCameraClip(ps->origin,desired,ps->clientNum,resolved);
	if(lastHolder!=holder || cg.time-lastTime>200 || cg.time<lastTime || Distance(previous,resolved)>1500)
		VectorCopy(resolved,previous);
	else {
		blend=Com_Clamp(0,200,cg.time-lastTime);
		blend=blend/(100.0f+blend);
		VectorSubtract(resolved,previous,delta);VectorMA(previous,blend,delta,previous);
	}
	ASC_ResolveCameraClip(ps->origin,previous,ps->clientNum,cg.refdef.vieworg);
	VectorSubtract(focus,cg.refdef.vieworg,delta);vectoangles(delta,cg.refdefViewAngles);
	cg.refdefViewAngles[ROLL]=0;cg.ascendantActiveCamera=6;
	lastHolder=holder;lastTime=cg.time;
}
