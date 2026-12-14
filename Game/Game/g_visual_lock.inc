/* Manual lock acquisition uses a view cone, not a fixed-width world-space
 * box whose angular tolerance shrinks to almost zero at long distance. */
static void ASC_TryVisualLock(gentity_t *ent, const usercmd_t *cmd) {
	playerState_t *ps = &ent->client->ps;
	vec3_t angles, forward, eye, point, direction;
	float score, bestScore = 0.9781476f; /* 12 degrees around the cursor */
	int i, axis, best = -1;
	trace_t trace;
	if (!(cmd->buttons & BUTTON_GESTURE) || (ps->pm_flags & PMF_LOCK_HELD)
		|| ps->lockedTarget || (ps->bitFlags & (isDead|isUnconcious|usingSoar|usingZanzoken))
		|| ps->timers[tmFreeze] > 0 || ps->powerLevel[plKiGrabTarget] > 0) return;
	for (axis=0;axis<3;axis++) angles[axis]=SHORT2ANGLE(cmd->angles[axis]+ps->delta_angles[axis]);
	AngleVectors(angles,forward,NULL,NULL);
	VectorCopy(ps->origin,eye); eye[2]+=ps->viewheight;
	for(i=0;i<level.maxclients;i++) {
		gentity_t *target=&g_entities[i];
		if(target==ent || !target->inuse || !target->client
			|| target->client->pers.connected!=CON_CONNECTED
			|| target->client->sess.sessionTeam==TEAM_SPECTATOR
			|| (target->client->ps.bitFlags & (isDead|isUnconcious|usingZanzoken))
			|| ZEQ_AI_AreAllies(ent,target)) continue;
		VectorCopy(target->client->ps.origin,point); point[2]+=target->client->ps.viewheight*0.5f;
		VectorSubtract(point,eye,direction);
		if(VectorNormalize(direction)>131072) continue;
		score=DotProduct(forward,direction);
		if(score<=bestScore) continue;
		trap_Trace(&trace,eye,NULL,NULL,point,ps->clientNum,MASK_SOLID);
		if(trace.fraction<1 || trace.startsolid) continue;
		best=i; bestScore=score;
	}
	if(best<0) return;
	ps->lockedTarget=best+1;
	ps->lockedPlayer=&g_entities[best].client->ps;
	ps->lockedPosition=&g_entities[best].r.currentOrigin;
	ps->pm_flags|=PMF_LOCK_HELD;
	BG_AddPredictableEventToPlayerstate(EV_LOCKON_START,0,ps);
}
