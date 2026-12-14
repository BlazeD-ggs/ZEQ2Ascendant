/* ToP rescue requests are life/team checked, independent of social FOLLOW.
 * Chat supplies an allied location, never permission to see through a wall
 * or revive by changing HP directly. One free bot claims each KO request. */
typedef struct {
	int until,session,spawn,team,nextAssign;
	int helper,helperSession,helperSpawn;
	int nextProgress,lastHelper,retryAfter;
	vec3_t helperOrigin;
	int energy;
	qboolean knockout;
} ascTopHelp_t;
static ascTopHelp_t ascTopHelp[MAX_CLIENTS];

qboolean G_TopHelpActive(gentity_t *ent) {
	int n=(int)(ent-g_entities);
	ascTopHelp_t *s;
	if(n<0 || n>=level.maxclients || !ent->client) return qfalse;
	s=&ascTopHelp[n];
	if(!s->until)return qfalse;
	if(!ent->inuse || ent->client->pers.connected!=CON_CONNECTED
		|| ent->client->sess.sessionTeam==TEAM_SPECTATOR
		|| !ent->client->ps.persistant[PERS_ASC_TOURNAMENT]
		|| ent->client->ps.bitFlags & isDead || level.time>=s->until
		|| s->session!=ent->client->pers.enterTime
		|| s->spawn!=ent->client->ps.persistant[PERS_SPAWN_COUNT]
		|| s->team!=(int)ZEQ_AI_TeamGet(ent)
		|| (s->knockout && !BG_TournamentIsKnockedOut(&ent->client->ps))) {
		memset(s,0,sizeof(*s));return qfalse;
	}
	return qtrue;
}

/* Navigation intent survives AI ticks. Keep trying a tested waypoint until
 * reached or until the body stops advancing, then try a different exit. */
typedef struct {
	int session,spawn,goalSession,goalSpawn,goal,lastTime;
	int leg,planAfter,sampleTime,recheck;
	vec3_t corner[2],plannedGoal,sample;
	ascKiGrab_t route;
} ascTravel_t;
static ascTravel_t ascTopTravel[2][MAX_CLIENTS];

static qboolean ASC_TravelClear(gentity_t *bot,const vec3_t start,const vec3_t end) {
	trace_t trace;
	trap_Trace(&trace,start,bot->r.mins,bot->r.maxs,end,bot->s.number,MASK_DEADSOLID);
	return !trace.startsolid && !trace.allsolid && trace.fraction==1;
}

/* Test the whole diversion, including the way out beyond the obstacle.
 * A series of short unobstructed climbs alone cannot establish that. */
static void ASC_PlanTopDiversion(gentity_t *bot,const vec3_t target,ascTravel_t *travel) {
	vec3_t goal,dir[5],a[5],b[5],start;
	qboolean startOK[5],endOK[5],ring;
	float cost,best;
	int reach,i,j;
	ring=ZEQ_AI_PowerRingAvailable();
	VectorCopy(bot->client->ps.origin,start);
	VectorCopy(target,goal);goal[2]+=48;
	VectorSubtract(goal,start,dir[3]);dir[3][2]=0;
	if(VectorNormalize(dir[3])<.01f) VectorSet(dir[3],1,0,0);
	VectorSet(dir[0],0,0,1);
	VectorSet(dir[1],-dir[3][1],dir[3][0],0);
	VectorNegate(dir[1],dir[2]);VectorNegate(dir[3],dir[4]);
	for(reach=256;reach<=32768;reach*=2) {
		for(i=0;i<5;i++) {
			VectorMA(start,reach,dir[i],a[i]);VectorMA(goal,reach,dir[i],b[i]);
			if(i==0) a[i][2]=b[i][2]=(start[2]>goal[2]?start[2]:goal[2])+reach;
			startOK[i]=(!ring || ZEQ_AI_PowerRingSafePoint(a[i],96)) &&
				ASC_TravelClear(bot,start,a[i]);
			endOK[i]=(!ring || ZEQ_AI_PowerRingSafePoint(b[i],96)) &&
				ASC_TravelClear(bot,b[i],goal);
		}
		best=1e30f;
		for(i=0;i<5;i++) if(startOK[i]) {
			for(j=0;j<5;j++) if(endOK[j]) {
				cost=Distance(a[i],b[j]);
				if(cost>=best || !ASC_TravelClear(bot,a[i],b[j])) continue;
				best=cost;VectorCopy(a[i],travel->corner[0]);VectorCopy(b[j],travel->corner[1]);
			}
		}
		if(best<1e30f) {
			VectorCopy(target,travel->plannedGoal);
			travel->leg=1;travel->sampleTime=level.time;
			VectorCopy(start,travel->sample);
			return;
		}
	}
}

qboolean G_TopBotDetour(gentity_t *bot,gentity_t *target,usercmd_t *cmd) {
	playerState_t *ps=&bot->client->ps;
	ascTravel_t *travel;
	ascKiGrab_t *route;
	vec3_t direction,end;
	trace_t trace;
	float distance;
	if(!ps->persistant[PERS_ASC_TOURNAMENT] || !target || !target->client
		|| ps->timers[tmKnockback] || ps->timers[tmFreeze]>0
		|| ps->bitFlags & (usingMelee|isCrashed|isUnconcious|isDead|isStruggling|isTransforming|usingZanzoken)
		|| ps->powerLevel[plKiGrabOwner] || ps->powerLevel[plKiGrabTarget]) return qfalse;
	travel=&ascTopTravel[ZEQ_AI_AreAllies(bot,target)?1:0][bot->s.number];
	route=&travel->route;
	if(travel->session!=bot->client->pers.enterTime || travel->spawn!=ps->persistant[PERS_SPAWN_COUNT]
		|| travel->goal!=target->s.number+1 || travel->goalSession!=target->client->pers.enterTime
		|| travel->goalSpawn!=target->client->ps.persistant[PERS_SPAWN_COUNT]
		|| level.time-travel->lastTime>1200) {
		memset(travel,0,sizeof(*travel));
		travel->session=bot->client->pers.enterTime;travel->spawn=ps->persistant[PERS_SPAWN_COUNT];
		travel->goal=target->s.number+1;travel->goalSession=target->client->pers.enterTime;
		travel->goalSpawn=target->client->ps.persistant[PERS_SPAWN_COUNT];
	}
	travel->lastTime=level.time;
	VectorCopy(target->client->ps.origin,route->stand);
	VectorSubtract(route->stand,ps->origin,direction);
	distance=VectorNormalize(direction);
	/* Give combat ownership back as soon as the target can be approached.
	 * Aim the hull above the floor; a prone target's origin can sit lower
	 * than the standing rescuer's collision hull. */
	if((travel->leg || distance<900) && level.time>=travel->recheck) {
		vec3_t clearPoint;
		VectorCopy(route->stand,clearPoint);clearPoint[2]+=48;
		if(ASC_TravelClear(bot,ps->origin,clearPoint)) {
			travel->leg=0;memset(route,0,sizeof(*route));
			return qfalse;
		}
		travel->recheck=level.time+250;
	}
	if(!travel->leg && !route->detourUntil && !route->detourPauseUntil) {
		if(distance<64) return qfalse;
		VectorMA(ps->origin,distance<256?distance:256,direction,end);
		trap_Trace(&trace,ps->origin,bot->r.mins,bot->r.maxs,end,bot->s.number,MASK_DEADSOLID);
		if(!trace.startsolid && trace.fraction==1) return qfalse;
	}
	ps->bitFlags=(ps->bitFlags & ~usingSoar)|usingFlight;
	ps->lockedTarget=0;ps->lockedPlayer=NULL;ps->lockedPosition=NULL;
	cmd->buttons=0;cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
	if(travel->leg && Distance(target->client->ps.origin,travel->plannedGoal)>600)
		travel->leg=0;
	if(!travel->leg && level.time>=travel->planAfter) {
		ASC_PlanTopDiversion(bot,route->stand,travel);
		travel->planAfter=level.time+2000;
	}
	if(travel->leg) {
		vec3_t step;
		float remaining;
		VectorSubtract(travel->corner[travel->leg-1],ps->origin,step);
		remaining=VectorNormalize(step);
		if(remaining<80) {
			if(++travel->leg>2) travel->leg=0;
			return qtrue;
		}
		if(level.time-travel->sampleTime>=1000) {
			if(Distance(ps->origin,travel->sample)<32) travel->leg=0;
			VectorCopy(ps->origin,travel->sample);travel->sampleTime=level.time;
		}
		VectorMA(ps->origin,remaining<144?remaining:144,step,end);
		if(travel->leg && ASC_TravelClear(bot,ps->origin,end)) {
			int speed=(int)Com_Clamp(15,127,remaining*.26f);
			if(fabs(step[2])>.99f) cmd->upmove=step[2]>0?speed:-speed;
			else {ASC_KiGrabAim(bot,cmd,step);cmd->forwardmove=speed;}
			return qtrue;
		}
		travel->leg=0;
	}
	if(!ASC_KiGrabNavigate(bot,cmd,route)) {
		/* Finishing a waypoint gives the direct route another chance. */
		if(distance<64) return qfalse;
		VectorMA(ps->origin,distance<256?distance:256,direction,end);
		trap_Trace(&trace,ps->origin,bot->r.mins,bot->r.maxs,end,bot->s.number,MASK_DEADSOLID);
		if(!trace.startsolid && trace.fraction==1) return qfalse;
		ASC_KiGrabAvoidObstacle(bot,cmd,route);
	}
	return qtrue;
}

static qboolean ASC_TopVisibleThreat(gentity_t *bot,gentity_t *enemy) {
	trace_t trace;
	if(Distance(bot->client->ps.origin,enemy->client->ps.origin)>1000) return qfalse;
	if(enemy->client->ps.lockedTarget!=bot->s.number+1 ||
		!(enemy->client->ps.bitFlags & (usingMelee|usingWeapon))) return qfalse;
	trap_Trace(&trace,bot->client->ps.origin,NULL,NULL,enemy->client->ps.origin,bot->s.number,MASK_SOLID);
	return trace.fraction==1 && !trace.startsolid;
}

static qboolean ASC_TopRescueThreatened(gentity_t *bot) {
	int i;
	playerState_t *ps=&bot->client->ps;
	if(ps->timers[tmFreeze]>0 || ps->timers[tmKnockback]>0
		|| ps->powerLevel[plDamageFromEnergy]>0 || ps->powerLevel[plDamageFromMelee]>0
		|| ps->bitFlags & (usingMelee|usingWeapon|usingZanzoken|isStruggling|isTransforming)) return qtrue;
	for(i=0;i<level.maxclients;i++) {
		gentity_t *e=&g_entities[i];
		if(e==bot || !e->inuse || !e->client || e->client->pers.connected!=CON_CONNECTED
			|| e->client->ps.powerLevel[plHealth]<=0 || ZEQ_AI_AreAllies(bot,e)) continue;
		if(ASC_TopVisibleThreat(bot,e)) return qtrue;
	}
	return qfalse;
}

void G_TopRequestHelp(gentity_t *speaker) {
	int n=(int)(speaker-g_entities);
	ascTopHelp_t *s;
	if(n<0 || n>=level.maxclients || !speaker->client || !speaker->inuse
		|| speaker->client->pers.connected!=CON_CONNECTED
		|| speaker->client->sess.sessionTeam==TEAM_SPECTATOR
		|| !speaker->client->ps.persistant[PERS_ASC_TOURNAMENT]
		|| speaker->client->ps.bitFlags & isDead) return;
	s=&ascTopHelp[n];
	/* Repeated messages refresh the beacon, not the selected responder. */
	if(!G_TopHelpActive(speaker)) memset(s,0,sizeof(*s));
	s->session=speaker->client->pers.enterTime;
	s->spawn=speaker->client->ps.persistant[PERS_SPAWN_COUNT];
	s->team=(int)ZEQ_AI_TeamGet(speaker);
	s->knockout=BG_TournamentIsKnockedOut(&speaker->client->ps);
	s->until=level.time+60000;
}

static gentity_t *ASC_TopHelpTarget(gentity_t *bot) {
	int i,j,k,n=(int)(bot-g_entities),chosen;
	float best,distance;
	for(i=0;i<level.maxclients;i++) {
		gentity_t *ally=&g_entities[i];
		ascTopHelp_t *s=&ascTopHelp[i];
		if(!s->until || !G_TopHelpActive(ally) || !s->knockout) continue;
		if(s->helper>0) {
			gentity_t *helper=&g_entities[s->helper-1];
			if(!helper->inuse || !helper->client || helper->client->pers.connected!=CON_CONNECTED
				|| helper->client->ps.powerLevel[plHealth]<=0
				|| helper->client->ps.bitFlags & (isDead|isUnconcious|isCrashed)
				|| helper->client->pers.enterTime!=s->helperSession
				|| helper->client->ps.persistant[PERS_SPAWN_COUNT]!=s->helperSpawn
				|| !ZEQ_AI_AreAllies(helper,ally)) s->helper=0;
			else if(level.time>=s->nextProgress) {
				if(Distance(helper->client->ps.origin,s->helperOrigin)<64 &&
					s->energy==ally->client->ps.powerLevel[plTournamentReviveProgress] &&
					(helper->client->ps.weaponstate!=WEAPON_CHARGING || helper->client->ps.weapon!=2)) {
					s->lastHelper=s->helper;s->retryAfter=level.time+8000;s->helper=0;
				} else {
					s->until=level.time+60000;
				}
				VectorCopy(helper->client->ps.origin,s->helperOrigin);
				s->energy=ally->client->ps.powerLevel[plTournamentReviveProgress];
				s->nextProgress=level.time+6000;
			}
		}
		if(!s->helper && level.time>=s->nextAssign) {
			s->nextAssign=level.time+500;chosen=-1;best=999999999;
			for(j=0;j<level.maxclients;j++) {
				gentity_t *candidate=&g_entities[j];
				if(candidate==ally || !candidate->inuse || !candidate->client
					|| !(candidate->r.svFlags & SVF_BOT) || candidate->client->pers.connected!=CON_CONNECTED
					|| candidate->client->sess.sessionTeam==TEAM_SPECTATOR
					|| candidate->client->ps.powerLevel[plHealth]<=0
					|| candidate->client->ps.bitFlags & (isDead|isUnconcious|isCrashed)
					|| candidate->client->ps.powerLevel[plKiGrabTarget]>0
					|| !candidate->client->ps.persistant[PERS_ASC_TOURNAMENT]
					|| !ZEQ_AI_AreAllies(candidate,ally) || ASC_TopRescueThreatened(candidate)) continue;
				for(k=0;k<level.maxclients;k++) if(k!=i && ascTopHelp[k].helper==j+1
					&& G_TopHelpActive(&g_entities[k])) break;
				if(k<level.maxclients) continue;
				distance=Distance(candidate->client->ps.origin,ally->client->ps.origin);
				if(j+1==s->lastHelper && level.time<s->retryAfter) distance+=1000000;
				if(distance<best) {best=distance;chosen=j;}
			}
			if(chosen>=0) {
				s->nextProgress=level.time+6000;
				VectorCopy(g_entities[chosen].client->ps.origin,s->helperOrigin);
				s->energy=ally->client->ps.powerLevel[plTournamentReviveProgress];
				s->helper=chosen+1;s->helperSession=g_entities[chosen].client->pers.enterTime;
				s->helperSpawn=g_entities[chosen].client->ps.persistant[PERS_SPAWN_COUNT];
			}
		}
		if(s->helper==n+1 && ZEQ_AI_AreAllies(bot,ally)) return ally;
	}
	return NULL;
}

qboolean G_TopBotRescuePending(gentity_t *bot) {
	gentity_t *ally;
	if(!bot->client->ps.persistant[PERS_ASC_TOURNAMENT]
		|| bot->client->ps.powerLevel[plKiGrabTarget]>0) return qfalse;
	ally=ASC_TopHelpTarget(bot);
	return ally && ally->client->ps.powerLevel[plKiGrabOwner]<=0 && !ASC_TopRescueThreatened(bot);
}

static qboolean ASC_TopHelpBotInput(gentity_t *bot,usercmd_t *cmd) {
	gentity_t *ally,*holder;
	playerState_t *ps=&bot->client->ps;
	vec3_t direction;
	trace_t tr;
	int h;
	if(!(bot->r.svFlags & SVF_BOT) || !ps->persistant[PERS_ASC_TOURNAMENT]
		|| ps->powerLevel[plHealth]<=0 || ps->powerLevel[plKiGrabTarget]>0
		|| ps->bitFlags & (isDead|isUnconcious|isCrashed)
		) return qfalse;
	ally=ASC_TopHelpTarget(bot);if(!ally || ASC_TopRescueThreatened(bot)) return qfalse;
	h=ally->client->ps.powerLevel[plKiGrabOwner]-1;
	if(h>=0 && h<level.maxclients) {
		holder=&g_entities[h];
		if(!holder->inuse || !holder->client || holder->client->pers.connected!=CON_CONNECTED
			|| holder->client->ps.powerLevel[plKiGrabTarget]!=(int)(ally-g_entities)+1
			|| holder->client->ps.powerLevel[plHealth]<=0 || ZEQ_AI_AreAllies(bot,holder)) return qfalse;
		/* Only a real visible carrier becomes a combat target. Normal AI
		 * then owns its fighting decisions; damage releases the real grab. */
		trap_Trace(&tr,ps->origin,NULL,NULL,holder->client->ps.origin,bot->s.number,MASK_SOLID);
		if(tr.fraction==1 && !tr.startsolid) {
			if(ps->lockedTarget==h+1) return qtrue; /* preserve normal combat input, skip collection */
			ps->bitFlags &= ~usingSoar;
			ps->lockedTarget=h+1;ps->lockedPlayer=&holder->client->ps;ps->lockedPosition=&holder->client->ps.origin;
			ZEQ_AI_DialogueClearOrder(bot);
			VectorSubtract(holder->client->ps.origin,ps->origin,direction);
			ASC_KiGrabAim(bot,cmd,direction);
			cmd->buttons=0;cmd->weapon=1;cmd->forwardmove=100;cmd->rightmove=cmd->upmove=0;
			return qtrue;
		}
	}
	/* Ask the existing revive path to prefer this request once visible.
	 * Until then travel to the explicitly shared allied location, with hull
	 * traces. Never fire a revive projectile through an obstacle. */
	VectorSubtract(ally->client->ps.origin,ps->origin,direction);
	trap_Trace(&tr,ps->origin,NULL,NULL,ally->client->ps.origin,bot->s.number,MASK_SOLID);
	if(h<0 && tr.fraction==1 && !tr.startsolid) {ps->bitFlags &= ~usingSoar;return qfalse;}
	cmd->buttons=0;cmd->weapon=2;cmd->forwardmove=100;cmd->rightmove=cmd->upmove=0;
	ps->bitFlags=(ps->bitFlags & ~usingSoar)|usingFlight;
	ps->lockedTarget=0;ps->lockedPlayer=NULL;ps->lockedPosition=NULL;
	ASC_KiGrabAim(bot,cmd,direction);
	G_TopBotDetour(bot,ally,cmd);
	return qtrue;
}
