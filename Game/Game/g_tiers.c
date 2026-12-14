#include "g_local.h"
#include "zeq_ai_team.h"
#include "zeq_ai_main.h"
#include "../ascendant_uniforms.h"
void G_SelectTierSkills(gclient_t *client);
void parseTier(char *path,tierConfig_g *tier);
void syncTier(gclient_t *client){
	tierConfig_g *tier;
	playerState_t *ps;
	ps = &client->ps;
	G_SelectTierSkills(client);
	tier = &client->tiers[ps->powerLevel[plTierCurrent]];
	ps->breakLimitRate = (float)tier->breakLimitRate * g_breakLimitRate.value;
	ps->states &= ~canBoost;
	ps->states &= ~canFly;
	ps->states &= ~canZanzoken;
	ps->states &= ~canJump;
	ps->states &= ~canBallFlip;
	if(tier->capableBoost){ps->states |= canBoost;}
	if(tier->capableFly){ps->states |= canFly;}
	if(tier->capableZanzoken){ps->states |= canZanzoken;}
	if(tier->capableJump){ps->states |= canJump;}
	if(tier->capableBallFlip){ps->states |= canBallFlip;}
	ps->stats[stSpeed] = tier->speed * 450.0;
	ps->stats[stTransformFirstDuration] = tier->transformFirstDuration;
	ps->stats[stTransformFirstEffectMaximum] = tier->transformFirstEffectMaximum;
	ps->stats[stTransformFirstHealth] = tier->transformFirstHealth;
	ps->stats[stTransformFirstFatigue] = tier->transformFirstFatigue;
	ps->stats[stTransformDuration] = tier->transformDuration;
	ps->stats[stTransformFatigue] = tier->transformFatigue;
	ps->stats[stTransformHealth] = tier->transformHealth;
	ps->stats[stTransformEffectMaximum] = tier->transformEffectMaximum;
	ps->stats[stZanzokenDistance] = tier->zanzokenDistance * 500.0;
	ps->stats[stZanzokenSpeed] = tier->zanzokenSpeed * 4000.0;
	ps->baseStats[stZanzokenCost] = tier->zanzokenCost;
	ps->baseStats[stBoostCost] = tier->boostCost;
	ps->baseStats[stFatigueRecovery] = tier->fatigueRecovery;
	ps->baseStats[stTransformSubsequentDuration] = tier->transformSubsequentDuration;
	ps->baseStats[stTransformSubsequentFatigueScale] = tier->transformSubsequentFatigueScale;
	ps->baseStats[stTransformSubsequentHealthScale] = tier->transformSubsequentHealthScale;
	ps->baseStats[stTransformSubsequentMaximumScale] = tier->transformSubsequentMaximumScale;
	ps->stats[stAirBrakeCost] = tier->airBrakeCost;
	ps->stats[stMeleeDefense] = tier->meleeDefense;
	ps->stats[stMeleeAttack] = tier->meleeAttack;
	ps->stats[stEnergyDefense] = tier->energyDefense;
	ps->stats[stEnergyAttack] = tier->energyAttackDamage;
	ps->baseStats[stEnergyAttackCost] = tier->energyAttackCost;
	ps->powerLevel[plDrainCurrent] = tier->effectCurrent;
	ps->powerLevel[plDrainFatigue] = tier->effectFatigue;
	ps->powerLevel[plDrainHealth] = tier->effectHealth;
	ps->powerLevel[plDrainMaximum] = tier->effectMaximum;
}

static qboolean G_TransformFighter(const gentity_t *ent) {
	return ent->inuse && ent->client && ent->client->pers.connected==CON_CONNECTED
		&& ent->client->sess.sessionTeam!=TEAM_SPECTATOR
		&& ent->client->ps.pm_type==PM_NORMAL
		&& ent->client->ps.powerLevel[plHealth]>0
		&& !(ent->client->ps.bitFlags & (isDead|isUnconcious|isCrashed));
}

/* Run after Pmove to publish an outward velocity and brace pose. In movement
 * prediction the same flag suppresses steering until the server clears it. */
void G_ApplyTransformPressure(gentity_t *target) {
	playerState_t *ps=&target->client->ps;
	int i, targetNum=target-g_entities, word=targetNum>>5;
	unsigned int mask=1u<<(targetNum&31);
	vec3_t direction, pushDirection;
	float distance, nearest=ASC_TRANSFORM_PUSH_RADIUS, radius;
	trace_t sight;
	qboolean wave;
	ps->eFlags &= ~EF_TRANSFORM_BRACE;
	if (!G_TransformFighter(target) || ps->eFlags & (EF_SPAWN_PROTECTED|EF_TRANSFORM_WAVE)
		|| BG_TierWindupAura(ps) || ps->timers[tmTransform] || ps->timers[tmKnockback]
		|| ps->timers[tmFreeze] || ps->timers[tmImpede] || BG_ZCounterRole(ps)
		|| ps->powerLevel[plKiGrabOwner] || ps->powerLevel[plKiGrabTarget]
		|| (ps->bitFlags & (usingZanzoken|isStruggling))) return;

	for (i=0;i<level.maxclients;i++) {
		gentity_t *source=&g_entities[i];
		playerState_t *origin;
		if (i==targetNum || !G_TransformFighter(source) || ZEQ_AI_AreAllies(source,target)) continue;
		origin=&source->client->ps;
		wave=(origin->eFlags & EF_TRANSFORM_WAVE) && origin->timers[tmTransform]>1;
		if (!wave && !BG_TierWindupAura(origin)) continue;
		if (wave && (source->client->pers.transformWaveVictims[word] & mask)) continue;
		radius=wave ? ASC_TRANSFORM_WAVE_RADIUS : nearest;
		VectorSubtract(ps->origin,origin->origin,direction);
		distance=VectorNormalize(direction);
		if (distance>=radius) continue;
		trap_Trace(&sight,origin->origin,NULL,NULL,ps->origin,i,MASK_SOLID);
		if (sight.startsolid || sight.fraction<1.0f) continue;
		if (distance<1.0f) VectorSet(direction,1,0,0);
		if (wave) {
			int damage=ps->powerLevel[plHealth]>1
				? Com_Clamp(1,ps->powerLevel[plHealth]-1,ps->powerLevel[plMaximum]/100) : 0;
			float strength=1.0f-distance/ASC_TRANSFORM_WAVE_RADIUS;
			source->client->pers.transformWaveVictims[word] |= mask;
			G_InterruptPowerForMelee(target);
			ps->bitFlags &= ~(usingMelee|usingSoar|isPreparing);
			ps->stats[stMeleeState]=stMeleeInactive;
			/* Ordinary melee defense can absorb a light hit completely.
			 * The wave always chips a small amount of recoverable life. */
			ps->powerLevel[plHealth]-=damage;
			ps->powerLevel[plHealthPool]+=damage/2;
			ps->bitFlags |= isUnsafe;
			ps->timers[tmSafe]=0;
			target->client->damage_blood+=damage;
			target->client->damage_fromWorld=qfalse;
			VectorCopy(direction,target->client->damage_from);
			if (damage) target->client->pers.profileTookDamage=qtrue;
			ps->persistant[PERS_ATTACKER]=i;
			ps->timers[tmKnockback]=ASC_TRANSFORM_KNOCKBACK_MS;
			ps->knockBackDirection=ASC_KNOCKBACK_TRANSFORM;
			VectorScale(direction,640+400*strength,ps->velocity);
			ps->velocity[2]+=200*strength;
			ps->legsAnim=ps->torsoAnim=ANIM_KNOCKBACK;
			ZEQ_AI_RoundsRecordDamageSource(targetNum,i);
			return;
		}
		nearest=distance;
		VectorCopy(direction,pushDirection);
	}
	if (nearest<ASC_TRANSFORM_PUSH_RADIUS) {
		float speed=85+240*(1.0f-nearest/ASC_TRANSFORM_PUSH_RADIUS);
		if (!(ps->bitFlags & usingFlight)) pushDirection[2]=0;
		if (VectorNormalize(pushDirection)>0) VectorScale(pushDirection,speed,ps->velocity);
		ps->bitFlags &= ~(usingSoar|isPreparing|usingMelee);
		ps->eFlags |= EF_TRANSFORM_BRACE;
		ps->legsAnim=ps->torsoAnim=ANIM_PUSH;
	}
}

static qboolean G_TierSustained(const playerState_t *ps, const tierConfig_g *tier) {
	return ps->powerLevel[plCurrent] >= tier->sustainCurrent
		&& ps->powerLevel[plHealth] >= tier->sustainHealth
		&& ps->powerLevel[plFatigue] >= tier->sustainFatigue
		&& ps->powerLevel[plMaximum] >= tier->sustainMaximum;
}

static qboolean G_TierAvailable(const playerState_t *ps, const tierConfig_g *tier) {
	return tier->exists && G_TierSustained(ps, tier)
		&& ps->powerLevel[plCurrent] >= tier->requirementCurrent
		&& ps->powerLevel[plFatigue] >= tier->requirementFatigue
		&& ps->powerLevel[plHealth] >= tier->requirementHealth
		&& ps->powerLevel[plMaximum] >= tier->requirementMaximum;
}

/* An intermediate tier need not be entered. Its power gate still applies. */
static int G_LastReachableTier(const gclient_t *client) {
	const playerState_t *ps = &client->ps;
	int current = ps->powerLevel[plTierCurrent];
	int next;
	if (current < 0 || current >= ASC_TIER_COUNT) return 0;
	for (next = current + 1; next < ASC_TIER_COUNT; ++next) {
		if (!G_TierAvailable(ps, &client->tiers[next])) break;
	}
	return next - 1;
}

static int G_FirstReachableTier(const gclient_t *client) {
	int tier = client->ps.powerLevel[plTierCurrent];
	if (tier < 0 || tier >= ASC_TIER_COUNT) return 0;
	while (tier > 0 && !client->tiers[tier].permanent) --tier;
	return tier;
}

static void G_BeginTier(gclient_t *client, int target, qboolean manual) {
	playerState_t *ps = &client->ps;
	int current = ps->powerLevel[plTierCurrent];
	qboolean first = target > current && target > ps->powerLevel[plTierTotal];
	qboolean quick = manual && target > current && !first;
	int duration = first ? client->tiers[target].transformTime : 1;

	ps->powerLevel[plTierCurrent] = target;
	G_SelectTierSkills(client);
	ps->powerLevel[plTierCharge] = 0;
	ps->powerLevel[plTierShot] = 0;
	ps->stats[stTransformState] = target < current ? -1 : first ? 2 : quick ? 3 : 1;
	if (first) ps->powerLevel[plTierTotal] = target;

	if (manual && duration <= 1) {
		/* Previously reached tiers (including tiers skipped below the record)
		 * apply their stats immediately, without a camera or movement lock. */
		ps->timers[tmTransform] = 0;
		syncTier(client);
		if (quick) {
			/* A presentation-only pulse. Keep combat state and lock-on live. */
			BG_AddPredictableEventToPlayerstate(EV_TIERUP, ASC_TIER_QUICK_EVENT, ps);
		}
	} else {
		ps->timers[tmTransform] = target < current ? -1 : duration;
		if (manual) ps->powerLevel[plTierShot] = duration;
	}

	if (client->pers.ascTransformGraceUntil<=level.time) ps->eFlags &= ~EF_TRANSFORM_WAVE;
	if (first && duration>1) {
		ps->eFlags |= EF_TRANSFORM_WAVE;
		client->pers.ascTransformGraceUntil=0;
		memset(client->pers.transformWaveVictims,0,sizeof(client->pers.transformWaveVictims));
	}
}

void G_RefreshTierSelection(gclient_t *client, qboolean enabled) {
	client->ps.powerLevel[plTierSelectLimit] = enabled ? G_LastReachableTier(client) + 1 : 0;
	client->ps.powerLevel[plTierSelectFloor] = enabled ? G_FirstReachableTier(client) : 0;
}

void G_CommitTierSelection(gclient_t *client) {
	playerState_t *ps = &client->ps;
	int elapsed, steps, target, current = ps->powerLevel[plTierCurrent];
	qboolean descending;
	if (ps->powerLevel[plTierCharge] >= -1) return;
	elapsed = -ps->powerLevel[plTierCharge] - 1;
	descending = (ps->bitFlags & keyTierDown) != 0;
	ps->powerLevel[plTierCharge] = 0;
	ps->bitFlags &= ~(keyTierUp | keyTierDown);
	if (!BG_TierChargeAllowed(ps)) return;
	steps = BG_TierReachedSteps(elapsed, descending);
	if (!steps) return;
	target = current + (descending ? -steps : steps);
	if (descending ? target < G_FirstReachableTier(client) : target > G_LastReachableTier(client)) return;
	if (g_debugMove.integer) {
		G_Printf("Tier selection: %d -> %d after %d ms (%s)\n",
			current + 1, target + 1, elapsed, descending ? "descent"
			: target <= ps->powerLevel[plTierTotal] ? "quick"
			: client->tiers[target].transformTime > 1 ? "cinematic" : "instant");
	}
	G_BeginTier(client, target, qtrue);
}

void checkTier(gclient_t *client) {
	playerState_t *ps = &client->ps;
	int tier = ps->powerLevel[plTierCurrent];
	qboolean legacy = !ps->powerLevel[plTierSelectLimit];
	qboolean bot = (g_entities[ps->clientNum].r.svFlags & SVF_BOT) != 0;
	tierConfig_g *baseTier, *nextTier;

	if (ps->timers[tmTransform] || tier < 0 || tier >= ASC_TIER_COUNT) return;
	/* A manual release may already have switched tiers in this user command.
	 * Keep its pending event and do not cascade into an automatic switch. */
	if (!legacy && ps->stats[stTransformState]) return;
	if (!bot && tier + 1 < ASC_TIER_COUNT && !ps->powerLevel[plTierCharge]) {
		nextTier = &client->tiers[tier + 1];
		if ((!nextTier->requirementButton || (legacy && (ps->bitFlags & keyTierUp)))
			&& G_TierAvailable(ps, nextTier)) {
			G_BeginTier(client, tier + 1, qfalse);
			return;
		}
	}
	if (tier <= 0) return;
	baseTier = &client->tiers[tier];
	if (!G_TierSustained(ps, baseTier)
		|| (!bot && !baseTier->permanent && !baseTier->requirementButton)) {
		G_BeginTier(client, tier - 1, qfalse);
	} else if (legacy && !baseTier->permanent && (ps->bitFlags & keyTierDown)) {
		G_BeginTier(client, tier - 1, qfalse);
	}
}
void setupTiers(gclient_t *client, const ascUniform_t *uniform) {
	int i;
	char path[ASC_UNIFORM_PATH];
	for(i=0;i<8;i++) {
		tierConfig_g *tier=&client->tiers[i];
		memset(tier,0,sizeof(*tier));
		parseTier("players/tierDefault.cfg",tier);
		Com_sprintf(path,sizeof(path),"players/%s/tier%d/tier.cfg",uniform->character,i+1);
		parseTier(path,tier);
		if(Asc_UniformTierFile(uniform,i+1,"tier.cfg",path))
			parseTier(path,tier);
	}
	syncTier(client);
}
void parseTier(char *path,tierConfig_g *tier){
	fileHandle_t tierCFG;
	int i;
	char *token,*parse;
	int fileLength;
	char fileContents[32000];
	tier->exists = qfalse;
	if(trap_FS_FOpenFile(path,0,FS_READ)>0){
		tier->exists = qtrue;
		fileLength = trap_FS_FOpenFile(path,&tierCFG,FS_READ);
		if(fileLength<=0 || fileLength>=sizeof(fileContents)) {
			if(tierCFG)trap_FS_FCloseFile(tierCFG);
			tier->exists=qfalse;
			return;
		}
		trap_FS_Read(fileContents,fileLength,tierCFG);
		fileContents[fileLength] = 0;
		trap_FS_FCloseFile(tierCFG);
		parse = fileContents;
		while(1){
			token = COM_Parse(&parse);
			if(!token[0]){break;}
			else if(!Q_stricmp(token,"speed")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->speed = atof(token);
			}
			else if(!Q_stricmp(token,"percentMeleeAttack")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->meleeAttack = atof(token);
			}
			else if(!Q_stricmp(token,"percentMeleeDefense")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->meleeDefense = atoi(token);
			}
			else if(!Q_stricmp(token,"percentEnergyDefense")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->energyDefense = atoi(token);
			}
			else if(!Q_stricmp(token,"percentEnergyAttackDamage")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->energyAttackDamage = atof(token);
			}
			else if(!Q_stricmp(token,"percentEnergyAttackCost")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->energyAttackCost = atof(token);
			}
			else if(!Q_stricmp(token,"knockBackPower")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->knockBackPower = atof(token);
			}
			else if(!Q_stricmp(token,"airBrakeCost")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->airBrakeCost = atof(token);
			}
			else if(!Q_stricmp(token,"fatigueRecovery")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->fatigueRecovery = atof(token);
			}
			else if(!Q_stricmp(token,"boostCost")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->boostCost = atof(token);
			}
			else if(!Q_stricmp(token,"zanzokenCost")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->zanzokenCost = atof(token);
			}
			else if(!Q_stricmp(token,"zanzokenSpeed")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->zanzokenSpeed = atof(token);
			}
			else if(!Q_stricmp(token,"zanzokenDistance")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->zanzokenDistance = atof(token);
			}
			else if(!Q_stricmp(token,"breakLimitRate")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->breakLimitRate = atof(token);
			}
			else if(!Q_stricmp(token,"effectCurrent")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->effectCurrent = atoi(token);
			}
			else if(!Q_stricmp(token,"effectMaximum")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->effectMaximum = atoi(token);
			}
			else if(!Q_stricmp(token,"effectFatigue")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->effectFatigue = atoi(token);
			}
			else if(!Q_stricmp(token,"effectHealth")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->effectHealth = atoi(token);
			}
			else if(!Q_stricmp(token,"requirementCurrent")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->requirementCurrent = atoi(token);
			}
			else if(!Q_stricmp(token,"requirementMaximum")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->requirementMaximum = atoi(token);
			}
			else if(!Q_stricmp(token,"requirementHealth")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->requirementHealth = atoi(token);
			}
			else if(!Q_stricmp(token,"requirementFatigue")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->requirementFatigue = atoi(token);
			}
			else if(!Q_stricmp(token,"sustainCurrent")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->sustainCurrent = atoi(token);
			}
			else if(!Q_stricmp(token,"sustainHealth")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->sustainHealth = atoi(token);
			}
			else if(!Q_stricmp(token,"sustainFatigue")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->sustainFatigue = atoi(token);
			}
			else if(!Q_stricmp(token,"sustainMaximum")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->sustainMaximum = atoi(token);
			}
			else if(!Q_stricmp(token,"transformFirstDuration")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->transformFirstDuration = atof(token);
			}
			else if(!Q_stricmp(token,"transformFirstHealth")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->transformFirstHealth = atof(token);
			}
			else if(!Q_stricmp(token,"transformFirstFatigue")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->transformFirstFatigue = atof(token);
			}
			else if(!Q_stricmp(token,"transformFirstEffectMaximum")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->transformFirstEffectMaximum = atof(token);
			}
			else if(!Q_stricmp(token,"transformDuration")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->transformDuration = atof(token);
			}
			else if(!Q_stricmp(token,"transformHealth")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->transformHealth = atof(token);
			}
			else if(!Q_stricmp(token,"transformFatigue")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->transformFatigue = atof(token);
			}
			else if(!Q_stricmp(token,"transformEffectMaximum")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->transformEffectMaximum = atof(token);
			}
			else if(!Q_stricmp(token,"transformSubsequentDuration")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->transformSubsequentDuration = atof(token);
			}
			else if(!Q_stricmp(token,"transformEffectSubsequentHealthScale")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->transformSubsequentHealthScale = atof(token);
			}
			else if(!Q_stricmp(token,"transformEffectSubsequentFatigueScale")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->transformSubsequentFatigueScale = atof(token);
			}
			else if(!Q_stricmp(token,"transformEffectSubsequentMaximumScale")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->transformSubsequentMaximumScale = atof(token);
			}
			else if(!Q_stricmp(token,"transformTime")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->transformTime = atoi(token);
			}
			else if(!Q_stricmp(token,"requirementUseSkill")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->requirementUseSkill = atoi(token);
			}
			else if(!Q_stricmp(token,"requirementButton")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->requirementButton = strlen(token) == 4 ? qtrue : qfalse;
			}
			else if(!Q_stricmp(token,"tierPermanent")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->permanent = strlen(token) == 4 ? qtrue : qfalse;
			}
			else if(!Q_stricmp(token,"tierCustomWeapons")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->customWeapons = strlen(token) == 4 ? qtrue : qfalse;
			}
			else if(!Q_stricmp(token,"canBoost")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->capableBoost = strlen(token) == 4 ? qtrue : qfalse;
			}
			else if(!Q_stricmp(token,"canFly")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->capableFly = strlen(token) == 4 ? qtrue : qfalse;
			}
			else if(!Q_stricmp(token,"canJump")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->capableJump = strlen(token) == 4 ? qtrue : qfalse;
			}
			else if(!Q_stricmp(token,"canZanzoken")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->capableZanzoken = strlen(token) == 4 ? qtrue : qfalse;
			}
			else if(!Q_stricmp(token,"canBallFlip")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->capableBallFlip = strlen(token) == 4 ? qtrue : qfalse;
			}
		}
	}
}
