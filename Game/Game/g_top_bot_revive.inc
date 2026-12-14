/* Rescue with the same slot-2 primary projectile as a player, never direct HP. */
static qboolean ASC_TopBotRevive(gentity_t *bot,usercmd_t *cmd) {
	playerState_t *ps=&bot->client->ps;
	gentity_t *ally=NULL;
	gentity_t *requested;
	vec3_t eye,point,delta,aim,muzzle;
	float best=6000,distance,horizontal,disc,tangent,scale;
	trace_t tr;
	int i,iteration,index=(int)(bot-g_entities);
	if(!(bot->r.svFlags & SVF_BOT) || !ps->persistant[PERS_ASC_TOURNAMENT]
		|| ps->powerLevel[plKiGrabTarget]>0 || ps->timers[tmKnockback]>0 || ps->timers[tmFreeze]>0
		|| ps->bitFlags & (isDead|isUnconcious|isCrashed|usingZanzoken|usingMelee|isStruggling|isTransforming|usingSoar)
		|| ps->powerLevel[plDamageFromEnergy]>0 || ps->powerLevel[plDamageFromMelee]>0) return qfalse;
	requested=ASC_TopHelpTarget(bot);
	if(requested) best=1e30f;
	if(!requested && ps->powerLevel[plHealthPool]>0 && ps->powerLevel[plHealth]<ps->powerLevel[plMaximum]/2) return qfalse;
	if(ps->weaponstate!=WEAPON_READY && ps->weaponstate!=WEAPON_COOLING
		&& ps->weaponstate!=WEAPON_DROPPING && ps->weaponstate!=WEAPON_RAISING
		&& !(ps->weapon==2 && ps->weaponstate==WEAPON_CHARGING)) return qfalse;
	VectorCopy(ps->origin,eye);eye[2]+=ps->viewheight;
	for(i=0;i<level.maxclients;i++) {
		gentity_t *e=&g_entities[i];
		if(requested && e!=requested) continue;
		if(e==bot || !e->inuse || !e->client || e->client->pers.connected!=CON_CONNECTED
			|| e->client->sess.sessionTeam==TEAM_SPECTATOR || !BG_TournamentIsKnockedOut(&e->client->ps)
			|| !ZEQ_AI_AreAllies(bot,e) || e->client->ps.powerLevel[plKiGrabOwner]>0
			|| (ZEQ_AI_PowerRingAvailable() && !ZEQ_AI_PowerRingSafePoint(e->client->ps.origin,0))) continue;
		distance=Distance(ps->origin,e->client->ps.origin);if(distance>=best) continue;
		VectorCopy(e->client->ps.origin,point);point[2]+=8;
		trap_Trace(&tr,eye,NULL,NULL,point,index,MASK_SOLID);
		if(tr.startsolid || tr.fraction<1) continue;
		best=distance;ally=e;
	}
	if(!ally) return qfalse;
	/* A distant lock is not an immediate threat. Nearby live attackers are. */
	for(i=0;i<level.maxclients;i++) {
		gentity_t *e=&g_entities[i];
		if(e==bot || !e->inuse || !e->client || e->client->pers.connected!=CON_CONNECTED
			|| e->client->sess.sessionTeam==TEAM_SPECTATOR || e->client->ps.bitFlags & (isDead|isUnconcious)
			|| ZEQ_AI_AreAllies(bot,e)) continue;
		if(ASC_TopVisibleThreat(bot,e)) return qfalse;
	}

	ps->lockedTarget=0;ps->lockedPlayer=NULL;ps->lockedPosition=NULL;
	cmd->buttons=0;cmd->weapon=2;cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
	VectorCopy(ally->client->ps.origin,point);point[2]+=8;
	VectorSubtract(point,eye,delta);VectorCopy(delta,aim);
	if(best>900) {
		ASC_KiGrabAim(bot,cmd,aim);ps->bitFlags|=usingFlight;
		cmd->forwardmove=100;
		G_TopBotDetour(bot,ally,cmd);
		return qtrue;
	}
	VectorClear(ps->velocity);
	/* Solve from the actual muzzle (24 units along aim), not just the eye.
	 * Re-evaluate its offset so close/reclining allies are not overshot. */
	VectorNormalize(aim);
	for(iteration=0;iteration<4;iteration++) {
	VectorMA(eye,24,aim,muzzle);
	VectorSubtract(point,muzzle,delta);
	horizontal=sqrt(delta[0]*delta[0]+delta[1]*delta[1]);
	if(horizontal>1) {
		disc=ASC_REVIVE_PROJECTILE_SPEED*ASC_REVIVE_PROJECTILE_SPEED*ASC_REVIVE_PROJECTILE_SPEED*ASC_REVIVE_PROJECTILE_SPEED
			-ASC_REVIVE_PROJECTILE_GRAVITY*(ASC_REVIVE_PROJECTILE_GRAVITY*horizontal*horizontal
			+2*delta[2]*ASC_REVIVE_PROJECTILE_SPEED*ASC_REVIVE_PROJECTILE_SPEED);
		if(disc<0) return qtrue;
		tangent=(ASC_REVIVE_PROJECTILE_SPEED*ASC_REVIVE_PROJECTILE_SPEED-sqrt(disc))/(ASC_REVIVE_PROJECTILE_GRAVITY*horizontal);
		scale=1/sqrt(1+tangent*tangent);
		VectorSet(aim,delta[0]/horizontal*scale,delta[1]/horizontal*scale,tangent*scale);
	}
	else { VectorCopy(delta,aim);VectorNormalize(aim); }
	}
	ASC_KiGrabAim(bot,cmd,aim);
	if(ps->weapon==2 && (ps->weaponstate==WEAPON_READY || ps->weaponstate==WEAPON_CHARGING)) {
		if(ps->weaponstate==WEAPON_READY || !(ps->currentSkill[WPSTAT_BITFLAGS]&WPF_READY)) cmd->buttons=BUTTON_ATTACK;
	}
	return qtrue;
}
