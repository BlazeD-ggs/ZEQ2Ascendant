/* Server-authoritative reinforcement, ultimate shock front and group catch. */
#define ASC_ULTIMATE_HOLD_MS 6000
#define ASC_ULTIMATE_GRIP_RADIUS 300
#define ASC_ULTIMATE_ASSIST_MS 650
#define ASC_ULTIMATE_DAMAGE_MULTIPLIER 3
#define ASC_ULTIMATE_WAVE_HIT_INTERVAL ASC_GENKI_PULSE_MS

static qboolean ASC_EnergyAlive(gentity_t *player) {
	return player && player->inuse && player->client
		&& player->client->pers.connected == CON_CONNECTED
		&& player->client->sess.sessionTeam != TEAM_SPECTATOR
		&& player->client->ps.powerLevel[plHealth] > 0
		&& !(player->client->ps.bitFlags & (isDead|isUnconcious));
}

static gentity_t *ASC_UltimateOwner(gentity_t *power) {
	gentity_t *owner = ASC_HeldFindOwner(power);
	if (!owner || owner->client->pers.connected != CON_CONNECTED
		|| owner->client->pers.ascendantAdminSession != power->ascEnergyOwnerSession) return NULL;
	return owner;
}

static void ASC_ClearUltimateGrip(ascUltimateGrip_t *grip) {
	gentity_t *player;
	if (!grip->clientPlusOne) return;
	player = &g_entities[grip->clientPlusOne-1];
	if (player->client && player->client->pers.enterTime == grip->session
		&& player->client->ps.persistant[PERS_SPAWN_COUNT] == grip->spawn) {
		playerState_t *ps = &player->client->ps;
		if (ps->timers[tmParryPose] < 0) ps->timers[tmParryPose] = 0;
		if (ps->timers[tmKnockback] <= 0) ps->powerups[PW_KNOCKBACK_SPEED] = 0;
	}
	memset(grip,0,sizeof(*grip));
}

static void ASC_RemoveSupport(gentity_t *beam) {
	gentity_t *lead=beam->ascClashLead, *owner;
	int i;
	if (!lead) return;
	beam->ascClashLead=NULL;
	for (i=0;i<ARRAY_LEN(lead->ascClashSupports);i++)
		if (lead->ascClashSupports[i]==beam) lead->ascClashSupports[i]=NULL;
	owner=ASC_HeldFindOwner(beam);
	G_EndClashPulse(beam,owner);
	if (owner && owner->client->guidetarget==beam) {
		owner->client->ps.bitFlags &= ~isStruggling;
		owner->client->ps.timers[tmFreeze]=0;
		G_ClearGuidedWeaponState(beam,owner);
	}
	beam->strugglingAllyAttack=qfalse;
	beam->s.dashDir[2]=0;
}

static void ASC_ClearSupports(gentity_t *lead) {
	int i;
	for (i=0;i<ARRAY_LEN(lead->ascClashSupports);i++) {
		gentity_t *beam=lead->ascClashSupports[i];
		if (beam && beam->inuse && beam->ascClashLead==lead) G_FreeEntity(beam);
	}
}

void G_ClearClashExtensions(gentity_t *power) {
	int i;
	if (power->s.time2==ASC_ULTIMATE_WAVE_TAG) {
		gentity_t **link;
		for (link=&level.ascWaveHead;*link;link=&(*link)->ascWaveNext) {
			if (*link!=power) continue;
			*link=power->ascWaveNext;
			power->ascWaveNext=NULL;
			break;
		}
	}
	ASC_RemoveSupport(power);
	if (power->strugglingAttack) G_EndBeamStruggle(power);
	ASC_ClearSupports(power);
	for (i=0;i<ARRAY_LEN(power->ascUltimateGrips);i++)
		ASC_ClearUltimateGrip(&power->ascUltimateGrips[i]);
}

static qboolean ASC_SupportOwner(gentity_t *power,gentity_t *owner) {
	if (!ASC_EnergyAlive(owner)) return qfalse;
	if (power->s.eType==ET_BEAMHEAD) return owner->client->guidetarget==power;
	return power->s.eType==ET_MISSILE && power->ascEnergyKind && ASC_UltimateOwner(power)==owner;
}

static qboolean ASC_CanSupport(gentity_t *beam,gentity_t *owner) {
	return !beam->ascClashLead && !beam->freeAfterEvent
		&& !beam->strugglingAttack && !beam->strugglingPlayer
		&& ASC_SupportOwner(beam,owner)
		&& !(owner->client->ps.bitFlags & isStruggling) && beam->powerLevelCurrent>0;
}

static void Think_ClashSupport(gentity_t *beam) {
	gentity_t *lead=beam->ascClashLead, *owner=ASC_HeldFindOwner(beam);
	vec3_t point,start;
	trace_t trace;
	float distance,contactRadius;
	if (!lead || !lead->inuse || lead->freeAfterEvent || !ASC_SupportOwner(beam,owner)
		|| G_GuidedWeaponExpired(beam)
		|| (lead->s.eType!=ET_EXPLOSION && !lead->strugglingAttack)) {
		G_FreeEntity(beam);
		return;
	}
	VectorCopy(lead->r.currentOrigin,point);
	if (lead->s.eType==ET_EXPLOSION) {
		VectorCopy(owner->r.currentOrigin,start);
		start[2]+=owner->client->ps.viewheight;
        distance=Distance(start,point);
        contactRadius=lead->ascWaveRadius;
        if (distance<48 || (beam->s.eType!=ET_BEAMHEAD && distance<contactRadius)) {
            G_FreeEntity(beam);
            return;
        }
        /* An active beam keeps a narrow protected lane as the wave passes
         * to either side. Its visible contact stays in front of the caster. */
        if (contactRadius>distance-42) contactRadius=distance-42;
        VectorMA(point,contactRadius,beam->movedir,point);
		trap_Trace(&trace,start,NULL,NULL,point,owner->s.number,MASK_SOLID);
		if (trace.fraction<1) {
			G_FreeEntity(beam);
			return;
		}
	}
	G_SetOrigin(beam,point);
	trap_LinkEntity(beam);
	beam->nextthink=level.time+FRAMETIME;
}

static qboolean ASC_AttachSupport(gentity_t *beam,gentity_t *lead,vec3_t point) {
	gentity_t *owner=ASC_HeldFindOwner(beam);
	int i,slot=-1;
	if (!ASC_CanSupport(beam,owner)) return qfalse;
	for (i=0;i<ARRAY_LEN(lead->ascClashSupports);i++) {
		gentity_t *support=lead->ascClashSupports[i];
		if (!support && slot<0) slot=i;
		if (support && ASC_HeldFindOwner(support)==owner) return qfalse;
	}
	if (slot<0) return qfalse;
	lead->ascClashSupports[slot]=beam;
	beam->ascClashLead=lead;
	beam->strugglingAllyAttack=qtrue;
	beam->s.dashDir[2]=1;
	beam->s.eFlags &= ~EF_GUIDED;
	beam->clipmask=0;
	beam->r.contents=0;
	beam->takedamage=qfalse;
	beam->think=Think_ClashSupport;
	beam->nextthink=level.time+FRAMETIME;
	if (beam->s.eType==ET_BEAMHEAD) {
		owner->client->ps.bitFlags |= isStruggling;
		G_BeginClashPulse(owner,beam);
	}
	G_SetOrigin(beam,point);
	trap_LinkEntity(beam);
	G_Printf("ASC ENERGY support owner=%d front=%d kind=%d\n",
		owner->s.number,lead->s.number,lead->s.eType==ET_EXPLOSION);
	return qtrue;
}

static int ASC_SupportPower(gentity_t *lead) {
	int i,total=0;
	for(i=0;i<ARRAY_LEN(lead->ascClashSupports);i++) {
		gentity_t *beam=lead->ascClashSupports[i], *owner;
		if (!beam || !beam->inuse || beam->ascClashLead!=lead) continue;
		owner=ASC_HeldFindOwner(beam);
		if (!ASC_SupportOwner(beam,owner)) continue;
		total+=(int)(Com_Clamp(1,32000,beam->powerLevelCurrent)
			*(.65f+(beam->s.eType==ET_BEAMHEAD ? .22f*G_ClashEffort(owner) : 0)));
	}
	return total;
}

static qboolean ASC_TryReinforce(gentity_t *beam,gentity_t *contact) {
	gentity_t *owner, *sideOwner, *rival;
	if (!contact || !contact->strugglingAttack || !contact->enemy) return qfalse;
	owner=ASC_HeldFindOwner(beam);
	sideOwner=ASC_HeldFindOwner(contact);
	rival=contact->enemy;
	if (!ZEQ_AI_AreAllies(owner,sideOwner)) {
		if (!rival->inuse || !rival->strugglingAttack
			|| !ZEQ_AI_AreAllies(owner,ASC_HeldFindOwner(rival))) return qfalse;
		contact=rival;
	}
	return ASC_AttachSupport(beam,contact,contact->r.currentOrigin);
}

static qboolean ASC_UltimateGripReady(gentity_t *player,gentity_t *lead,gentity_t *power) {
	vec3_t toPower,forward;
	playerState_t *ps;
	if (!ASC_EnergyAlive(player) || player==lead || player==ASC_UltimateOwner(power)
		|| !(player->client->pers.cmd.buttons & BUTTON_BLOCK)
		|| DistanceSquared(player->r.currentOrigin,lead->r.currentOrigin)>ASC_ULTIMATE_GRIP_RADIUS*ASC_ULTIMATE_GRIP_RADIUS)
		return qfalse;
	if (!ZEQ_AI_AreAllies(player,lead) && (g_gametype.integer>=GT_TEAM
		|| g_ascendantTeamDuel.integer || g_ascendantBattleRoyaleDuos.integer
		|| g_ascendantPowerTournament.integer)) return qfalse;
	ps=&player->client->ps;
	if (ps->timers[tmKnockback]>0 || ps->timers[tmFreeze]>0 || ps->timers[tmImpede]>0
		|| ps->bitFlags & (usingZanzoken|usingSoar|isTransforming|usingMelee|isStruggling|isCrashed)
		|| ps->powerLevel[plDamageFromEnergy]>0 || ps->powerLevel[plDamageGeneric]>0
		|| ps->powerLevel[plDamageFromMelee]>0 || ps->weaponstate!=WEAPON_READY) return qfalse;
	VectorSubtract(power->r.currentOrigin,player->r.currentOrigin,toPower);
	toPower[2]-=ps->viewheight;
	VectorNormalize(toPower);
	AngleVectors(ps->viewangles,forward,NULL,NULL);
	return DotProduct(forward,toPower)>.3f && CanDamage(player,power->r.currentOrigin);
}

/* A lead catches the attack with the existing guard. Two others must face
 * the ball and keep guarding for a shared window before jump can return it. */
static qboolean ASC_UltimateReturnReady(gentity_t *power,gentity_t *lead) {
	int i,j,filled=0;
	playerState_t *ps=&lead->client->ps;
	for(i=0;i<ARRAY_LEN(power->ascUltimateGrips);i++) {
		ascUltimateGrip_t *grip=&power->ascUltimateGrips[i];
		if (grip->clientPlusOne) {
			gentity_t *helper=&g_entities[grip->clientPlusOne-1];
			if (!helper->client || helper->client->pers.enterTime!=grip->session
				|| helper->client->ps.persistant[PERS_SPAWN_COUNT]!=grip->spawn
				|| helper->client->ps.timers[tmParryPose]>=-250
				|| !ASC_UltimateGripReady(helper,lead,power)) ASC_ClearUltimateGrip(grip);
		}
		if (!grip->clientPlusOne) {
			for(j=0;j<level.maxclients;j++) {
				gentity_t *helper=&g_entities[j];
				playerState_t *other;
				int cost;
				if (!ASC_UltimateGripReady(helper,lead,power)) continue;
				other=&helper->client->ps;
				cost=(int)Com_Clamp(1,32000,other->powerLevel[plMaximum]*.035f);
				if (other->timers[tmParryPose]<0 || other->powerLevel[plFatigue]-other->powerLevel[plUseFatigue]<=cost) continue;
				grip->clientPlusOne=j+1;
				grip->session=helper->client->pers.enterTime;
				grip->spawn=other->persistant[PERS_SPAWN_COUNT];
				other->powerLevel[plUseFatigue]+=cost;
				other->timers[tmParryPose]=-6600;
				other->powerups[PW_KNOCKBACK_SPEED]=60;
				BG_ApplyParryAnimation(other);
				G_Printf("ASC ENERGY grip helper=%d projectile=%d\n",j,power->s.number);
				break;
			}
		}
		if (grip->clientPlusOne) filled++;
	}
	power->s.dashDir[2]=filled+1;
	power->s.otherEntityNum=power->ascUltimateGrips[0].clientPlusOne;
	power->s.otherEntityNum2=power->ascUltimateGrips[1].clientPlusOne;
	if (filled<ARRAY_LEN(power->ascUltimateGrips)) power->ascGripReadyAt=0;
	else if (!power->ascGripReadyAt) power->ascGripReadyAt=level.time+ASC_ULTIMATE_ASSIST_MS;
	power->s.time=power->ascGripReadyAt && level.time>=power->ascGripReadyAt;
	if (power->s.time && ps->timers[tmParryPose]>=-250)
		return qtrue;
	if (ps->timers[tmParryPose]>=-250) ps->timers[tmParryPose]=-251;
	return qfalse;
}

/* Sweep the beam against the current front. The ordinary map trace already
 * truncated this segment, so an intervention cannot pass through a wall. */
static qboolean ASC_TryContainWave(gentity_t *beam,vec3_t start,vec3_t end) {
	gentity_t *owner=ASC_HeldFindOwner(beam), *nearest=NULL, *wave, *source;
	vec3_t step,radial,point,rayStart,nearestPoint;
    trace_t trace;
    float a,b,c,disc,t,best=1,travel;
	if (!level.ascWaveHead || !ASC_CanSupport(beam,owner)) return qfalse;
    for(wave=level.ascWaveHead;wave;wave=wave->ascWaveNext) {
		if (!wave->inuse || wave->freeAfterEvent || wave->s.eType!=ET_EXPLOSION
			|| wave->s.time2!=ASC_ULTIMATE_WAVE_TAG || wave->ascWaveRadius<=0) continue;
		source=ASC_UltimateOwner(wave);
        if (!source || ZEQ_AI_AreAllies(owner,source)) continue;
        VectorCopy(start,rayStart);
        if (beam->s.eType==ET_BEAMHEAD && DistanceSquared(rayStart,wave->r.currentOrigin)
            <=wave->ascWaveRadius*wave->ascWaveRadius) {
            VectorCopy(owner->r.currentOrigin,rayStart);
            rayStart[2]+=owner->client->ps.viewheight;
        }
        VectorSubtract(end,rayStart,step);
        a=DotProduct(step,step);
        if (a<1) continue;
        VectorSubtract(rayStart,wave->r.currentOrigin,radial);
		b=DotProduct(radial,step);
		c=DotProduct(radial,radial)-wave->ascWaveRadius*wave->ascWaveRadius;
		disc=b*b-a*c;
		if (c<0 || b>=0 || disc<0) continue;
		t=(-b-sqrt(disc))/a;
        if (t<0 || t>1) continue;
        VectorMA(rayStart,t,step,point);
        trap_Trace(&trace,rayStart,NULL,NULL,point,owner->s.number,MASK_SOLID);
        if (trace.fraction<1) continue;
        travel=DistanceSquared(point,owner->r.currentOrigin);
        if (nearest && travel>=best) continue;
        best=travel;
        nearest=wave;
        VectorCopy(point,nearestPoint);
	}
	if (!nearest) return qfalse;
    if (!ASC_AttachSupport(beam,nearest,nearestPoint)) return qfalse;
    VectorSubtract(nearestPoint,nearest->r.currentOrigin,beam->movedir);
	VectorNormalize(beam->movedir);
	return qtrue;
}

#define ASC_GENKIDAMA_CORE_RADIUS 600.0f

static void ASC_DamageUltimate(gentity_t *wave,gentity_t *owner,gentity_t *victim,
    vec3_t dir,float strength,qboolean guarded);

static qboolean ASC_GuardsUltimate(const playerState_t *ps,const vec3_t outward) {
    vec3_t facing;
    if (!(ps->bitFlags & usingBlock) || ps->timers[tmKnockback] || ps->timers[tmFreeze]
        || (ps->bitFlags & isCrashed)) return qfalse;
    AngleVectors(ps->viewangles,facing,NULL,NULL);
    return VectorLengthSquared(outward)<.01f || DotProduct(facing,outward)<-.25f;
}

/* A real guard protects its own team in the sphere or briefly behind it.
 * Verify this against the same wave each pulse, independent of entity order. */
static qboolean ASC_UltimateSheltered(gentity_t *wave,gentity_t *owner,gentity_t *victim,float radius) {
	vec3_t outward, towardAlly, lateral;
	int i;
	for (i=0;i<level.maxclients;i++) {
		gentity_t *shield=&g_entities[i];
		playerState_t *ps;
		trace_t route;
		float depth;
		if (shield==victim || shield==owner || !ASC_EnergyAlive(shield)
			|| !shield->takedamage || shield->client->noclip || (shield->flags & FL_GODMODE)
			|| !ZEQ_AI_AreAllies(shield,victim) || ZEQ_AI_AreAllies(shield,owner))
			continue;
		ps=&shield->client->ps;
		if (ps->bitFlags&usingZanzoken || BG_TournamentIsKnockedOut(ps)) continue;
		VectorSubtract(shield->r.currentOrigin,wave->r.currentOrigin,outward);
		if (VectorNormalize(outward)>radius+32 || !ASC_GuardsUltimate(ps,outward)) continue;
		VectorSubtract(victim->r.currentOrigin,shield->r.currentOrigin,towardAlly);
		if (VectorLengthSquared(towardAlly)>ASC_BLAST_GUARD_RADIUS*ASC_BLAST_GUARD_RADIUS) {
			depth=DotProduct(towardAlly,outward);
			if (depth<=0 || depth>2*ASC_BLAST_GUARD_RADIUS) continue;
			VectorMA(towardAlly,-depth,outward,lateral);
			if (VectorLengthSquared(lateral)>.68f*ASC_BLAST_GUARD_RADIUS*ASC_BLAST_GUARD_RADIUS) continue;
		}
		if (!CanDamage(shield,wave->r.currentOrigin)) continue;
		trap_Trace(&route,shield->r.currentOrigin,NULL,NULL,victim->r.currentOrigin,i,MASK_SOLID);
		if (route.startsolid || route.fraction<1) continue;
		/* The guardian remains responsible for the chip damage from the
		 * wave. An ally's own guard still has priority in their own pass. */
		return qtrue;
	}
	return qfalse;
}

static void ASC_GenkidamaCore(gentity_t *power) {
    gentity_t *owner=ASC_UltimateOwner(power);
    int i;
    if (!owner) return;
    for (i=0;i<level.maxclients;i++) {
        gentity_t *victim=&g_entities[i];
        vec3_t direction;
        playerState_t *ps;
        qboolean guarded;
        if (!ASC_EnergyAlive(victim) || !victim->takedamage || victim==owner
            || ZEQ_AI_AreAllies(owner,victim)) continue;
        ps=&victim->client->ps;
        if ((ps->bitFlags & usingZanzoken) || BG_TournamentIsKnockedOut(ps)
            || DistanceSquared(power->r.currentOrigin,victim->r.currentOrigin)
                > ASC_GENKIDAMA_CORE_RADIUS*ASC_GENKIDAMA_CORE_RADIUS
            || !CanDamage(victim,power->r.currentOrigin)) continue;
        VectorSubtract(victim->r.currentOrigin,power->r.currentOrigin,direction);
        VectorNormalize(direction);
        guarded=ASC_GuardsUltimate(ps,direction);
        if (!guarded && ASC_UltimateSheltered(power,owner,victim,ASC_GENKIDAMA_CORE_RADIUS)) continue;
        if (VectorLengthSquared(direction)<.01f) VectorSet(direction,0,0,1);
        ASC_DamageUltimate(power,owner,victim,direction,1,guarded);
        if (!guarded && power->ascWaveNextHit[i] > level.time && ps->powerLevel[plUltimateDamageFloor] < ps->powerLevel[plHealth])
            ps->powerLevel[plUltimateDamageFloor]=ps->powerLevel[plHealth];
    }
}

static void ASC_BeginUltimateWave(gentity_t *power) {


    vec3_t ground;
    trace_t trace;
    VectorCopy(power->r.currentOrigin,ground);
    ground[2]-=112;
    trap_Trace(&trace,power->r.currentOrigin,NULL,NULL,ground,ENTITYNUM_NONE,MASK_SOLID);
    power->s.origin2[2]=0;
    if (!trace.startsolid && trace.fraction<1 && trace.plane.normal[2]>.65f)
        power->s.origin2[2]=1+112*trace.fraction;
    power->s.origin2[0]=Com_Clamp(700,36000,power->splashRadius*1.5f)
        * (.7f+.3f*Com_Clamp(0,1,power->chargelvl*.01f));
    power->s.origin2[1]=0;
	power->s.time2=ASC_ULTIMATE_WAVE_TAG;
	power->ascWaveNext=level.ascWaveHead;
	level.ascWaveHead=power;
	power->s.time=level.time;
	power->s.otherEntityNum=power->s.otherEntityNum2=0;
	power->s.dashDir[0]=0;
	power->s.dashDir[1]=power->ascEnergyKind;
	power->s.dashDir[2]=0;
	power->r.contents=0;
	power->r.svFlags |= SVF_BROADCAST;
	power->splashDuration=(int)Com_Clamp(4800,8500,power->splashDuration);
	power->splashDuration=power->splashDuration*5/2;
	power->splashEnd=level.time+power->splashDuration*3;
	power->splashTimer=level.time;
	power->ascWaveLastTime=level.time;
	ASC_GenkidamaCore(power);
	G_Printf("ASC ENERGY wave entity=%d kind=%d radius=%d duration=%d\n",
		power->s.number,power->ascEnergyKind,(int)power->s.origin2[0],power->splashDuration);
}

static int ASC_UltimatePulseDamage(float power,float strength,float pulseScale) {
    return (int)(ASC_ULTIMATE_DAMAGE_MULTIPLIER*pulseScale*(int)Com_Clamp(5,40000,power*.65f*strength));
}
static int ASC_UltimatePulseFloor(playerState_t *ps,float strength,float pulseScale,float selfScale) {
    return (int)(ASC_ULTIMATE_DAMAGE_MULTIPLIER*pulseScale*(int)Com_Clamp(1,2600,ps->powerLevel[plMaximum]*.066f*strength*selfScale));
}
static float ASC_StormPulseScale(qboolean first) {
    return .70f*(first?1.0f:.25f);
}
int G_StormPulseDamage(qboolean first) {
    /* Full-charge 4000 base Spirit Bomb at match starting power. */
    return ASC_UltimatePulseDamage(4.0f*g_powerlevel.value,1,ASC_StormPulseScale(first));
}
void G_StormUltimatePulse(gentity_t *victim,qboolean first) {
    playerState_t *ps=&victim->client->ps;
    float scale=ASC_StormPulseScale(first);
    ps->powerLevel[plDamageFromEnergy]+=G_StormPulseDamage(first);
    ps->powerLevel[plUltimateDamageFloor]+=ASC_UltimatePulseFloor(ps,1,scale,1);
    ps->persistant[PERS_ATTACKER]=ENTITYNUM_WORLD;
    victim->client->lasthurt_client=ENTITYNUM_WORLD;
}
static void ASC_DamageUltimate(gentity_t *wave,gentity_t *owner,gentity_t *victim,
    vec3_t dir,float strength,qboolean guarded) {
    playerState_t *ps=&victim->client->ps;
    int i=victim->s.number;
    qboolean firstHit = wave->ascWaveNextHit[i] == 0;
    float pulseScale = firstHit ? 1.0f : .25f;
    int damage, knockback, floorDamage;
    if (level.intermissionQueued || level.time < wave->ascWaveNextHit[i] || !victim->takedamage
        || (victim->flags&FL_GODMODE) || victim->client->noclip
        || (ps->eFlags & (EF_SPAWN_PROTECTED|EF_TRANSFORM_WAVE))) return;
    if (guarded) {
        ps->eFlags |= EF_BLAST_GUARD;
        victim->client->blastGuardUntil=level.time+150;
    }
    wave->ascWaveNextHit[i] = level.time + ASC_ULTIMATE_WAVE_HIT_INTERVAL;
    if (guarded) {
        int chip=(int)Com_Clamp(1,2600,ps->powerLevel[plMaximum]*.004f*strength);
        G_UserWeaponDamage(victim,wave,owner,dir,wave->r.currentOrigin,chip,0,0);
        ps->powerLevel[plUltimateDamageFloor]+=(int)G_SparringDamage(i,owner->s.number,chip);
        return;
    }
    damage=ASC_UltimatePulseDamage(wave->powerLevelCurrent,strength,pulseScale);
    knockback = firstHit && victim!=owner && !(victim->flags&FL_NO_KNOCKBACK)
        ? (int)(550+850*strength) : 0;
    floorDamage=ASC_UltimatePulseFloor(ps,strength,pulseScale,victim==owner?.33f:1);
    if (wave->clashDamageMultiplier) {
        damage *= wave->clashDamageMultiplier;
        floorDamage *= wave->clashDamageMultiplier;
    }
    G_UserWeaponDamage(victim,wave,owner,dir,wave->r.currentOrigin,damage>0?damage:1,0,knockback);
    ps->powerLevel[plUltimateDamageFloor] += (int)G_SparringDamage(i,owner->s.number,floorDamage>0?floorDamage:1);
    if (knockback) {
        float force=850+1050*strength;
        dir[2]+=.27f;
        VectorNormalize(dir);
        VectorScale(dir,force,ps->velocity);
        ps->powerups[PW_KNOCKBACK_SPEED]=(int)force;
    }
    if (firstHit) G_Printf("ASC ENERGY wave hit entity=%d client=%d damage=%d knock=%d floor=%d\n",
        wave->s.number,i,damage,knockback,floorDamage);
}

static int ASC_WaveBeamPressure(gentity_t *wave) {
    int i, count=0;
    for (i=0;i<ARRAY_LEN(wave->ascClashSupports);i++) {
        gentity_t *beam=wave->ascClashSupports[i];
        gentity_t *owner;
        float distance, effort;
        if (!beam || !beam->inuse || beam->ascClashLead!=wave
            || beam->s.eType!=ET_BEAMHEAD || G_GuidedWeaponExpired(beam)) continue;
        owner=ASC_HeldFindOwner(beam);
        if (!ASC_SupportOwner(beam,owner)) continue;
        distance=Distance(owner->r.currentOrigin,wave->r.currentOrigin);
        if (distance<=wave->ascWaveRadius) {
            G_FreeEntity(beam);
            continue;
        }
        effort=G_ClashEffort(owner);
        if (effort<=0) continue;
        count++;
        owner->client->ps.eFlags |= EF_WAVE_BEAM;
        owner->client->blastGuardUntil=level.time+150;
    }
    return count;
}

static void ASC_RunUltimateWave(gentity_t *wave) {
	gentity_t *owner=ASC_UltimateOwner(wave);
	float maximum,rate,step,distance,strength;
	int i,elapsed, supporters;
	vec3_t dir;
	playerState_t *ps;
	if (!owner || level.time>=wave->splashEnd || wave->powerLevelCurrent<=0) {
		G_FreeEntity(wave);
		return;
	}
    maximum=wave->s.origin2[0];
    if (wave->s.origin2[1]<=0) {
        elapsed=level.time-wave->ascWaveLastTime;
        wave->ascWaveLastTime=level.time;
        supporters=ASC_WaveBeamPressure(wave);
        rate=supporters>=2 ? -.65f : supporters==1 ? Com_Clamp(.42f,1,180*wave->splashDuration/(1000.0f*maximum)) : 1.0f;
        step=maximum*elapsed/wave->splashDuration*rate;
        wave->ascWaveRadius=Com_Clamp(0,maximum,wave->ascWaveRadius+step);
        wave->s.dashDir[0]=wave->ascWaveRadius;
        wave->s.dashDir[2]=supporters>=2;
        if (wave->ascWaveRadius<=0 && rate<0) {
            G_Printf("ASC ENERGY wave suppressed entity=%d\n",wave->s.number);
            G_FreeEntity(wave);
            return;
        }
    }
	for(i=0;i<level.maxclients;i++) {
		gentity_t *victim=&g_entities[i];
        qboolean guarded;
		if (!ASC_EnergyAlive(victim) || !victim->takedamage
			|| victim->flags&FL_GODMODE || victim->client->noclip || ZEQ_AI_AreAllies(victim,owner)) continue;
		ps=&victim->client->ps;
		if (BG_TournamentIsKnockedOut(ps) || (ps->bitFlags & usingZanzoken)) continue;
		VectorSubtract(victim->r.currentOrigin,wave->r.currentOrigin,dir);
		distance=VectorNormalize(dir);
        
        guarded=ASC_GuardsUltimate(ps,dir);

		{
            vec3_t closest;
            int axis;
            for (axis=0;axis<3;axis++)
                closest[axis]=Com_Clamp(victim->r.absmin[axis],victim->r.absmax[axis],wave->r.currentOrigin[axis]);
            if (DistanceSquared(closest,wave->r.currentOrigin)>wave->ascWaveRadius*wave->ascWaveRadius
                || !CanDamage(victim,wave->r.currentOrigin)) continue;
        }
        if (guarded && !(ps->eFlags & EF_SPAWN_PROTECTED)) {
            ps->eFlags |= EF_BLAST_GUARD;
            victim->client->blastGuardUntil=level.time+150;
        }
        if (!guarded && ASC_UltimateSheltered(wave,owner,victim,wave->ascWaveRadius)) continue;
        strength=Com_Clamp(.20f,1,1-distance/maximum);
        if (distance<1) VectorSet(dir,0,0,1);
        ASC_DamageUltimate(wave,owner,victim,dir,strength,guarded);
	}
	if (wave->ascWaveRadius>=maximum && wave->s.origin2[1]<=0) {
        wave->s.origin2[1]=level.time;
        wave->splashEnd=level.time+ASC_ULTIMATE_WAVE_TAIL_MS;
        wave->s.dashDir[2]=0;
    }
}
