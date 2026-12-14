/* ToP primary-slot-1 telekinesis. Server owns the two life-checked links;
 * replicated power stats let prediction hold the pose without new buttons. */
typedef struct {
	int target, ownerSession, ownerSpawn, targetSession, targetSpawn;
	int health, damageEvent;
	int progressAt;
	int obstacleUntil;
	int detourUntil;
	vec3_t detour;
	vec3_t detourGoal,detourAnchor,detourSample,visited[4];
	int detourMovedAt,detourPauseUntil,failedChoices,detourChoice,visitedCount;
	qboolean placementBlocked;
	float bestDistance;
	qboolean route;
	vec3_t stand, outward;
} ascKiGrab_t;
static ascKiGrab_t ascKiGrabs[MAX_CLIENTS];
static qboolean ascKiGrabPressed[MAX_CLIENTS];
static int ascKiGrabRetryAfter[MAX_CLIENTS];
static int ascKiThrownUntil[MAX_CLIENTS],ascKiThrownSession[MAX_CLIENTS],ascKiThrownSpawn[MAX_CLIENTS];

static qboolean ASC_KiGrabBotCollectible(gentity_t *target) {
	int n=(int)(target-g_entities);
	if(n<0 || n>=level.maxclients || !target->client) return qfalse;
	if(level.time<ascKiThrownUntil[n] && target->client->pers.enterTime==ascKiThrownSession[n]
		&& target->client->ps.persistant[PERS_SPAWN_COUNT]==ascKiThrownSpawn[n]) return qfalse;
	/* Never chase a body beyond the border, nor a flying KO in the process
	 * of being thrown by another participant. Wait for a safe resting KO. */
	return ZEQ_AI_PowerRingSafePoint(target->client->ps.origin,384)
		&& VectorLength(target->client->ps.velocity)<300;
}

static qboolean ASC_KiGrabSameLife(gentity_t *owner, gentity_t *target, ascKiGrab_t *state) {
	return owner->inuse && target->inuse && owner->client && target->client
		&& owner->client->pers.connected==CON_CONNECTED && target->client->pers.connected==CON_CONNECTED
		&& owner->client->pers.enterTime==state->ownerSession
		&& owner->client->ps.persistant[PERS_SPAWN_COUNT]==state->ownerSpawn
		&& target->client->pers.enterTime==state->targetSession
		&& target->client->ps.persistant[PERS_SPAWN_COUNT]==state->targetSpawn;
}

static void ASC_KiGrabEnd(gentity_t *owner, qboolean throwTarget, const usercmd_t *cmd) {
	int index=(int)(owner-g_entities), axis;
	ascKiGrab_t *state=&ascKiGrabs[index];
	gentity_t *target=state->target>0 && state->target<=level.maxclients ? &g_entities[state->target-1] : NULL;
	if(target && target->inuse && target->client
		&& target->client->pers.enterTime==state->targetSession
		&& target->client->ps.persistant[PERS_SPAWN_COUNT]==state->targetSpawn) {
		if(target->client->ps.powerLevel[plKiGrabOwner]==index+1) {
			target->client->ps.powerLevel[plKiGrabOwner]=0;
			if(throwTarget && ASC_KiGrabSameLife(owner,target,state) && BG_TournamentIsKnockedOut(&target->client->ps)) {
				vec3_t angles, forward;
				for(axis=0;axis<3;axis++) angles[axis]=SHORT2ANGLE(cmd->angles[axis]+owner->client->ps.delta_angles[axis]);
				AngleVectors(angles,forward,NULL,NULL);
				VectorScale(forward,ASC_KI_THROW_SPEED,target->client->ps.velocity);
				ZEQ_AI_PowerRecordLaunch((int)(target-g_entities),index);
				axis=(int)(target-g_entities);
				ascKiThrownUntil[axis]=level.time+15000;
				ascKiThrownSession[axis]=target->client->pers.enterTime;
				ascKiThrownSpawn[axis]=target->client->ps.persistant[PERS_SPAWN_COUNT];
				target->client->ps.bitFlags &= ~(usingFlight|usingJump|atopGround|nearGround);
				target->client->ps.groundEntityNum=ENTITYNUM_NONE;
			}
		}
	}
	/* Do not overwrite a replacement life that reused the owner's slot. */
	if(owner->client->pers.enterTime==state->ownerSession
		&& owner->client->ps.persistant[PERS_SPAWN_COUNT]==state->ownerSpawn)
		owner->client->ps.powerLevel[plKiGrabTarget]=0;
	memset(state,0,sizeof(*state));
}

static gentity_t *ASC_KiGrabFindTarget(gentity_t *owner, const usercmd_t *cmd, float range) {
	vec3_t angles, forward, eye, direction, point;
	float best=0.70f, distance, score;
	int i, axis;
	gentity_t *selected=NULL;
	trace_t trace;
	for(axis=0;axis<3;axis++) angles[axis]=SHORT2ANGLE(cmd->angles[axis]+owner->client->ps.delta_angles[axis]);
	AngleVectors(angles,forward,NULL,NULL);
	VectorCopy(owner->client->ps.origin,eye); eye[2]+=owner->client->ps.viewheight;
	for(i=0;i<level.maxclients;i++) {
		gentity_t *target=&g_entities[i];
		if(target==owner || !target->inuse || !target->client
			|| target->client->pers.connected!=CON_CONNECTED
			|| target->client->sess.sessionTeam==TEAM_SPECTATOR
			|| !BG_TournamentIsKnockedOut(&target->client->ps)
			|| target->client->ps.powerLevel[plKiGrabOwner]>0 || ZEQ_AI_AreAllies(owner,target)) continue;
		if((owner->r.svFlags & SVF_BOT) && !ASC_KiGrabBotCollectible(target)) continue;
		VectorCopy(target->client->ps.origin,point);
		VectorSubtract(point,eye,direction); distance=VectorNormalize(direction);
		if(distance>range) continue;
		score=DotProduct(direction,forward)-distance/(range*20);
		if(score<=best) continue;
		trap_Trace(&trace,eye,NULL,NULL,point,owner->s.number,MASK_SOLID);
		if(trace.fraction<1 || trace.startsolid) continue;
		best=score; selected=target;
	}
	return selected;
}

static void ASC_KiGrabAim(gentity_t *bot,usercmd_t *cmd,const vec3_t direction) {
	vec3_t angles;
	int axis;
	vectoangles(direction,angles);
	for(axis=0;axis<3;axis++) cmd->angles[axis]=ANGLE2SHORT(angles[axis])-bot->client->ps.delta_angles[axis];
}

/* Local flying detour using the carrier's hull, not map-specific waypoints.
 * A roof is not a wall to climb: first test headroom, then escape laterally
 * (or descend) while keeping the victim and staying inside the arena. */
static void ASC_KiGrabAvoidObstacle(gentity_t *bot,usercmd_t *cmd,ascKiGrab_t *s) {
	static const vec3_t choices[10]={{0,0,1},{1,0,0},{0,1,0},{-1,0,0},{0,-1,0},
		{.7071f,.7071f,0},{-.7071f,.7071f,0},{-.7071f,-.7071f,0},{.7071f,-.7071f,0},{0,0,-1}};
	vec3_t end,delta,bestGoal,above;
	trace_t tr;
	float score,best=-9999999,length;
	int i,j,selected=-1;
	cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
	if(level.time<s->detourPauseUntil) {VectorClear(bot->client->ps.velocity);return;}
	if(!s->detourChoice || Distance(s->detourAnchor,bot->client->ps.origin)>512) {
		VectorCopy(bot->client->ps.origin,s->detourAnchor);s->failedChoices=0;
	}
	VectorSubtract(s->stand,bot->client->ps.origin,delta);VectorNormalize(delta);
	for(i=0;i<10;i++) {
		if(s->failedChoices & (1<<i)) continue;
		length=i==0?256:512;
		VectorMA(bot->client->ps.origin,length,choices[i],end);
		trap_Trace(&tr,bot->client->ps.origin,bot->r.mins,bot->r.maxs,end,bot->s.number,MASK_DEADSOLID);
		if(tr.startsolid || tr.allsolid) continue;
		if(tr.fraction<1) length=length*tr.fraction-32;
		if(length<96) continue;
		VectorMA(bot->client->ps.origin,length,choices[i],end);
		if(ZEQ_AI_PowerRingAvailable() && !ZEQ_AI_PowerRingSafePoint(end,96)) continue;
		for(j=0;j<s->visitedCount && j<4;j++) if(Distance(end,s->visited[j])<128) break;
		if(j<s->visitedCount && j<4) continue;
		VectorCopy(end,above);above[2]+=192;
		trap_Trace(&tr,end,bot->r.mins,bot->r.maxs,above,bot->s.number,MASK_DEADSOLID);
		score=DotProduct(delta,choices[i])*2 + (tr.fraction==1&&!tr.startsolid?3:0);
		if(i==0) score+=2; /* Climb a wall only when there really is room. */
		if(i==9) score-=.8f;
		if(s->detourChoice) {
			length=DotProduct(s->detour,choices[i]);
			score+=length>.5f?.6f:(length<-.5f?-5:0);
		}
		if(score>best) {best=score;selected=i;VectorCopy(end,bestGoal);}
	}
	if(selected<0) {
		/* No local corridor: hover with the real grab intact, not turn twice
		 * per second or drop the KO because a wall touched it. */
		s->detourPauseUntil=level.time+2000;s->failedChoices=0;
		VectorClear(bot->client->ps.velocity);return;
	}
	VectorCopy(choices[selected],s->detour);VectorCopy(bestGoal,s->detourGoal);
	VectorCopy(bot->client->ps.origin,s->detourSample);s->detourMovedAt=level.time;
	s->detourChoice=selected+1;s->detourUntil=level.time+3500;
	if(selected==0) cmd->upmove=127;
	else {ASC_KiGrabAim(bot,cmd,s->detour);cmd->forwardmove=70;}
}

static qboolean ASC_KiGrabNavigate(gentity_t *bot,usercmd_t *cmd,ascKiGrab_t *s) {
	vec3_t direction,end;float remaining;trace_t tr;
	if(s->detourPauseUntil) {
		if(level.time<s->detourPauseUntil) {VectorClear(bot->client->ps.velocity);return qtrue;}
		s->detourPauseUntil=0;ASC_KiGrabAvoidObstacle(bot,cmd,s);return qtrue;
	}
	if(!s->detourUntil) return qfalse;
	VectorSubtract(s->detourGoal,bot->client->ps.origin,direction);remaining=VectorNormalize(direction);
	if(remaining<56) {
		if(s->visitedCount<4) {VectorCopy(s->detourGoal,s->visited[s->visitedCount]);s->visitedCount++;} else {
			VectorCopy(s->visited[1],s->visited[0]);VectorCopy(s->visited[2],s->visited[1]);
			VectorCopy(s->visited[3],s->visited[2]);VectorCopy(s->detourGoal,s->visited[3]);
		}
		s->detourUntil=0;s->bestDistance=1e30f;s->progressAt=level.time;return qfalse;
	}
	if(Distance(bot->client->ps.origin,s->detourSample)>24) {
		VectorCopy(bot->client->ps.origin,s->detourSample);
		s->detourMovedAt=s->progressAt=level.time;
	}
	VectorMA(bot->client->ps.origin,remaining<128?remaining:128,direction,end);
	trap_Trace(&tr,bot->client->ps.origin,bot->r.mins,bot->r.maxs,end,bot->s.number,MASK_DEADSOLID);
	if(tr.startsolid || tr.fraction<1 || (ZEQ_AI_PowerRingAvailable() && !ZEQ_AI_PowerRingSafePoint(end,96))
		|| level.time-s->detourMovedAt>1200) {
		s->failedChoices|=1<<(s->detourChoice-1);s->detourUntil=0;
		ASC_KiGrabAvoidObstacle(bot,cmd,s);return qtrue;
	}
	/* A slow but advancing detour is not a reason to reverse its heading. */
	if(level.time>=s->detourUntil) s->detourUntil=level.time+1500;
	if(s->detourChoice==1) cmd->upmove=127;
	else {ASC_KiGrabAim(bot,cmd,direction);cmd->forwardmove=(int)Com_Clamp(12,70,remaining*.22f);}
	if(remaining<256 && VectorLength(bot->client->ps.velocity)>300) {
		VectorNormalize(bot->client->ps.velocity);VectorScale(bot->client->ps.velocity,300,bot->client->ps.velocity);
	}
	return qtrue;
}

/* Bots use the same press/hold/release path as humans. They prefer defending
 * from a nearby live threat over walking past it to collect a KO. */
static void ASC_KiGrabBotInput(gentity_t *bot,usercmd_t *cmd) {
	int i, index=(int)(bot-g_entities);
	playerState_t *ps=&bot->client->ps;
	ascKiGrab_t *state=&ascKiGrabs[index];
	vec3_t direction, toward, forward, end;
	gentity_t *target=NULL;
	trace_t trace;
	float best=1500, distance, edgeRemaining, lateral;
	if(!(bot->r.svFlags & SVF_BOT) || !ps->persistant[PERS_ASC_TOURNAMENT]
		|| ps->bitFlags & (isDead|isUnconcious|isCrashed|isTransforming|usingZanzoken|usingMelee|isStruggling)
		|| ps->timers[tmFreeze]>0 || ps->timers[tmKnockback]>0) return;
	if(!state->target && !ZEQ_AI_PowerRingAvailable()) return;
	if(!state->target && ps->powerLevel[plHealthPool]>0 && ps->powerLevel[plHealth]<ps->powerLevel[plMaximum]/2) return;
	/* Defensive AI keeps its own command; carrying must never override it. */
	for(i=0;i<level.maxclients;i++) {
		gentity_t *threat=&g_entities[i];
		if(threat==bot || !threat->inuse || !threat->client
			|| threat->client->pers.connected!=CON_CONNECTED || ZEQ_AI_AreAllies(bot,threat)
			|| threat->client->ps.bitFlags & (isDead|isUnconcious)
			|| threat->client->ps.lockedTarget!=index+1 || Distance(ps->origin,threat->client->ps.origin)>700) continue;
		if(state->target) ASC_KiGrabEnd(bot,qfalse,cmd);
		ascKiGrabRetryAfter[index]=level.time+2500;
		return;
	}
	if(level.time<ascKiGrabRetryAfter[index]) return;
	if(state->target) {
		cmd->buttons=BUTTON_ATTACK; cmd->weapon=1;
		cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
		if(!state->route) { cmd->buttons=0; return; }
		VectorSubtract(state->stand,ps->origin,direction);
		if(direction[2]<0) direction[2]=0; /* Keep obstacle-clearing altitude. */
		distance=VectorLength(direction);
		if(distance+64<state->bestDistance) {state->bestDistance=distance;state->progressAt=level.time;}
		if(!state->detourUntil && !state->detourPauseUntil && level.time-state->progressAt>3000) {
			ASC_KiGrabEnd(bot,qfalse,cmd);
			ascKiGrabRetryAfter[index]=level.time+3000;
			cmd->buttons=0;
			return;
		}
		edgeRemaining=direction[0]*state->outward[0]+direction[1]*state->outward[1];
		lateral=direction[0]*state->outward[1]-direction[1]*state->outward[0];
		/* Arrival is a safe horizontal zone, not an exact 3-D point that a
		 * high-speed fighter can overshoot every frame. Stay above ring level. */
		if(edgeRemaining<=768 && fabs(lateral)<768
			&& ZEQ_AI_PowerRingSafePoint(ps->origin,32)
			&& ps->origin[2]>=state->stand[2]-180) {
			/* Launch across a corridor, not a tiny point behind a curved stand.
			 * Probe past the true edge and lift the throw so gravity cannot
			 * ground the KO on the inner lip before it crosses the boundary. */
			VectorCopy(state->outward,forward);forward[2]=0.30f;VectorNormalize(forward);
			VectorMA(ps->origin,edgeRemaining+1024,forward,end);
			trap_Trace(&trace,ps->origin,bot->r.mins,bot->r.maxs,end,index,MASK_DEADSOLID);
			if(trace.fraction==1 && !trace.startsolid && state->target<=level.maxclients) {
				gentity_t *carried=&g_entities[state->target-1];
				VectorMA(carried->client->ps.origin,edgeRemaining+1024,forward,end);
				trap_Trace(&trace,carried->client->ps.origin,carried->r.mins,carried->r.maxs,
					end,carried->s.number,MASK_SOLID);
			}
			if(trace.fraction==1 && !trace.startsolid) {
				ASC_KiGrabAim(bot,cmd,forward);
				VectorClear(ps->velocity); /* brake the carrier, never throw it too */
			cmd->buttons=0; /* release toward the outside, standing inside */
			return;
			}
			/* The edge can contain raised stands/walls. Climb above the lip
			 * instead of diving back to the original floor-height waypoint. */
			ps->bitFlags|=usingFlight;
			if(ASC_KiGrabNavigate(bot,cmd,state)) return;
			ASC_KiGrabAvoidObstacle(bot,cmd,state);
			state->obstacleUntil=level.time+500;
			return;
		}
		ps->bitFlags|=usingFlight;
		if(ASC_KiGrabNavigate(bot,cmd,state)) return;
		ASC_KiGrabAim(bot,cmd,direction);
		cmd->forwardmove=(int)Com_Clamp(12,127,distance*127/1800);
		if(distance<1800 && VectorLength(ps->velocity)>600) {
			VectorNormalize(ps->velocity);VectorScale(ps->velocity,600,ps->velocity);
		}
		/* Climb when a pillar blocks the direct route; do not push forever
		 * against geometry or teleport a carried victim through it. */
		VectorNormalize(direction); VectorMA(ps->origin,180,direction,end);
		trap_Trace(&trace,ps->origin,bot->r.mins,bot->r.maxs,end,index,MASK_DEADSOLID);
		if(trace.fraction<1 || state->placementBlocked) {
			ASC_KiGrabAvoidObstacle(bot,cmd,state);
			state->obstacleUntil=level.time+500;
		}
		return;
	}
	if(ps->weaponstate!=WEAPON_READY && ps->weaponstate!=WEAPON_COOLING) return;
	for(i=0;i<level.maxclients;i++) {
		gentity_t *other=&g_entities[i];
		if(other==bot || !other->inuse || !other->client || other->client->pers.connected!=CON_CONNECTED
			|| other->client->sess.sessionTeam==TEAM_SPECTATOR || ZEQ_AI_AreAllies(bot,other)) continue;
		distance=Distance(ps->origin,other->client->ps.origin);
		if(!(other->client->ps.bitFlags & (isDead|isUnconcious)) && distance<512
			&& other->client->ps.lockedTarget==index+1) return;
		if(!BG_TournamentIsKnockedOut(&other->client->ps) || other->client->ps.powerLevel[plKiGrabOwner]>0
			|| !ASC_KiGrabBotCollectible(other) || distance>=best) continue;
		/* Nearby KO can be sensed on radar through an obstruction. Actual
		 * acquisition still requires the shared visible, short-range grab. */
		best=distance; target=other;
	}
	if(!target || !ZEQ_AI_PowerRingThrowRoute(ps->origin,toward,forward)) return;
	ps->bitFlags &= ~usingSoar; /* A nearby KO outranks voluntary FOLLOW travel. */
	VectorSubtract(target->client->ps.origin,ps->origin,direction);
	cmd->weapon=1; cmd->buttons=0; cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
	ASC_KiGrabAim(bot,cmd,direction);
	ps->lockedTarget=0; ps->lockedPlayer=NULL; ps->lockedPosition=NULL;
	trap_Trace(&trace,ps->origin,NULL,NULL,target->client->ps.origin,index,MASK_SOLID);
	if(best<ASC_KI_GRAB_RANGE-40 && trace.fraction==1 && !trace.startsolid) cmd->buttons=BUTTON_ATTACK;
	else {
		ps->bitFlags|=usingFlight;
		cmd->forwardmove=trace.fraction==1 && !trace.startsolid?127:0;
		if(trace.fraction<1 || trace.startsolid) cmd->upmove=127;
	}
}

static void ASC_KiGrabInput(gentity_t *owner, usercmd_t *cmd) {
	int index=(int)(owner-g_entities);
	ascKiGrab_t *state=&ascKiGrabs[index];
	playerState_t *ps=&owner->client->ps;
	gentity_t *target;
	qboolean pressed=(cmd->buttons & BUTTON_ATTACK)!=0;
	/* A disconnected/replaced holder may never run ClientThink again. Let the
	 * victim release its stale link instead of remaining suspended forever. */
	if(ps->powerLevel[plKiGrabOwner]>0) {
		int holder=ps->powerLevel[plKiGrabOwner]-1;
		if(holder>=level.maxclients || ascKiGrabs[holder].target!=index+1
			|| !ASC_KiGrabSameLife(&g_entities[holder],owner,&ascKiGrabs[holder]))
			ps->powerLevel[plKiGrabOwner]=0;
	}
	if(state->target) {
		target=state->target<=level.maxclients ? &g_entities[state->target-1] : NULL;
		if(!ps->persistant[PERS_ASC_TOURNAMENT] || owner->client->sess.sessionTeam==TEAM_SPECTATOR
			|| !target || !ASC_KiGrabSameLife(owner,target,state)
			|| !BG_TournamentIsKnockedOut(&target->client->ps)
			|| target->client->ps.powerLevel[plKiGrabOwner]!=index+1
			|| ps->bitFlags & (isDead|isUnconcious|isCrashed|isTransforming|usingZanzoken|usingSoar|isStruggling|usingMelee)
			|| ps->timers[tmFreeze]>0 || ps->timers[tmKnockback]>0 || cmd->weapon!=1
			|| ps->damageEvent!=state->damageEvent || ps->powerLevel[plHealth]<state->health
			|| ps->powerLevel[plDamageFromEnergy]>0 || ps->powerLevel[plDamageFromMelee]>0
			|| (cmd->buttons & (BUTTON_ALT_ATTACK|BUTTON_BLOCK|BUTTON_GESTURE|BUTTON_TELEPORT))) {
			ASC_KiGrabEnd(owner,qfalse,cmd);
		} else if(!pressed) ASC_KiGrabEnd(owner,qtrue,cmd);
		else {
			ps->lockedTarget=0; ps->lockedPlayer=NULL; ps->lockedPosition=NULL;
			ps->weaponstate=WEAPON_READY;
		}
	} else if(pressed && (!ascKiGrabPressed[index] || (owner->r.svFlags & SVF_BOT))
		&& ps->persistant[PERS_ASC_TOURNAMENT] && ps->weapon==1 && cmd->weapon==1
		&& ps->weaponstate==WEAPON_READY && ps->timers[tmFreeze]<=0 && ps->timers[tmKnockback]<=0
		&& !(ps->bitFlags & (isDead|isUnconcious|isCrashed|isTransforming|usingZanzoken|usingSoar|isStruggling)) ) {
		target=ASC_KiGrabFindTarget(owner,cmd,ASC_KI_GRAB_RANGE);
		if(target) {
			ZEQ_AI_PowerCancelLaunch((int)(target-g_entities));
			state->target=(int)(target-g_entities)+1;
			state->ownerSession=owner->client->pers.enterTime; state->ownerSpawn=ps->persistant[PERS_SPAWN_COUNT];
			state->targetSession=target->client->pers.enterTime; state->targetSpawn=target->client->ps.persistant[PERS_SPAWN_COUNT];
			state->health=ps->powerLevel[plHealth]; state->damageEvent=ps->damageEvent;
			state->progressAt=level.time; state->bestDistance=1e30f;
			state->route=ZEQ_AI_PowerRingThrowRoute(ps->origin,state->stand,state->outward);
			ps->powerLevel[plKiGrabTarget]=state->target;
			target->client->ps.powerLevel[plKiGrabOwner]=index+1;
			ps->stats[stMeleeState]=0; ps->bitFlags &= ~usingMelee;
			ps->lockedTarget=0; ps->lockedPosition=NULL; ps->lockedPlayer=NULL;
			ps->stats[stChargePercentPrimary]=ps->stats[stChargePercentSecondary]=0;
		}
	}
	ascKiGrabPressed[index]=pressed;
}

static void ASC_KiGrabPlace(gentity_t *owner) {
	int index=(int)(owner-g_entities);
	ascKiGrab_t *state=&ascKiGrabs[index];
	gentity_t *target;
	vec3_t angles, forward, desired;
	trace_t trace;
	if(!state->target || state->target>level.maxclients) return;
	target=&g_entities[state->target-1];
	if(!ASC_KiGrabSameLife(owner,target,state) || !BG_TournamentIsKnockedOut(&target->client->ps)) return;
	VectorSet(angles,0,owner->client->ps.viewangles[YAW],0); AngleVectors(angles,forward,NULL,NULL);
	VectorMA(owner->client->ps.origin,140,forward,desired); desired[2]+=90;
	trap_Trace(&trace,target->client->ps.origin,target->r.mins,target->r.maxs,desired,target->s.number,MASK_SOLID);
	if(Distance(owner->client->ps.origin,target->client->ps.origin)>1024
		&& level.time>=state->obstacleUntil && !trace.startsolid && !trace.allsolid && trace.fraction==1) {
		ASC_KiGrabEnd(owner,qfalse,&owner->client->pers.cmd); return;
	}
	state->placementBlocked=trace.startsolid || trace.allsolid || trace.fraction<1;
	if(state->placementBlocked) state->obstacleUntil=level.time+500;
	if(trace.startsolid || trace.allsolid) {
		/* Recover a contact/startsolid from a safe holder-side sweep. A wall
		 * is not an attack or a released button: keep both life-checked links. */
		trap_Trace(&trace,owner->client->ps.origin,target->r.mins,target->r.maxs,
			desired,target->s.number,MASK_SOLID);
		if(trace.startsolid || trace.allsolid) {
			VectorClear(target->client->ps.velocity);
			return;
		}
	}
	if(trace.fraction<1) VectorMA(trace.endpos,2,trace.plane.normal,trace.endpos);
	VectorCopy(trace.endpos,target->client->ps.origin);
	VectorCopy(trace.endpos,target->r.currentOrigin);
	VectorCopy(trace.endpos,target->s.pos.trBase);
	VectorClear(target->s.pos.trDelta);
	VectorClear(target->client->ps.velocity);
	target->client->ps.bitFlags &= ~(atopGround|nearGround|usingFlight);
	target->client->ps.groundEntityNum=ENTITYNUM_NONE;
	BG_ApplyKiGrabAnimation(&target->client->ps);
	target->s.legsAnim=target->client->ps.legsAnim; target->s.torsoAnim=target->client->ps.torsoAnim;
	BG_ApplyKiGrabAnimation(&owner->client->ps);
	trap_LinkEntity(target);
}
