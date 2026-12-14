/* Bots select the same down/secondary gesture as humans. This is a visible
 * approach option, not a remote strike or an extra privileged combat action. */
typedef struct { int session, spawn, nextTry; } ascAIDownCharge_t;
static ascAIDownCharge_t ascAIDownCharges[MAX_CLIENTS];

static qboolean ZEQ_AI_RunDownCharge(gentity_t *bot,gentity_t *target,usercmd_t *cmd) {
	playerState_t *ps=&bot->client->ps;
	int n=(int)(bot-g_entities), chance;
	float distance;
	ascAIDownCharge_t *decision;
	const zeqAIDifficulty_t *difficulty;
	if (n<0 || n>=MAX_CLIENTS || !target || !target->client
		|| ps->lockedTarget!=(int)(target-g_entities)+1
		|| !ZEQ_AI_CanPerceiveTarget(bot,target)
		|| ps->stats[stSoarPursuitTime]>0 || ps->timers[tmLockSightLoss]>0
		|| ps->timers[tmFreeze]>0 || ps->timers[tmKnockback]>0 || ps->timers[tmImpede]>0
		|| ps->weaponstate!=WEAPON_READY || ps->weaponTime>0
		|| (ps->bitFlags & (isDead|isUnconcious|isCrashed|isTransforming|isStruggling|
			usingZanzoken|usingSoar|isPreparing|usingWeapon|isGuiding|usingAlter))) return qfalse;
	distance=Distance(ps->origin,target->client->ps.origin);
	if (BG_DownChargeActive(ps)) {
		cmd->buttons=0; cmd->upmove=cmd->rightmove=0;
		cmd->forwardmove=distance>ASC_DOWN_APPROACH_RANGE ? 127 : 0;
		if (ps->stats[stMeleeState]==stMeleeChargingDown
			&& (ps->timers[tmMeleeCharge]<ASC_DOWN_CHARGE_MS
				|| distance>ASC_DOWN_APPROACH_RANGE))
			cmd->buttons=BUTTON_ATTACK;
		return qtrue;
	}
	if (ps->stats[stSoarCharges]<=0 || distance<150 || distance>550 || (ps->pm_flags & PMF_ATTACK1_HELD)
		|| ps->powerLevel[plFatigue]<ps->powerLevel[plMaximum]/4
		|| target->client->ps.powerLevel[plHealth]<=0
		|| (target->client->ps.bitFlags & (isDead|isUnconcious|isCrashed|usingZanzoken))) return qfalse;
	decision=&ascAIDownCharges[n];
	if (decision->session!=bot->client->pers.enterTime
		|| decision->spawn!=ps->persistant[PERS_SPAWN_COUNT]) {
		decision->session=bot->client->pers.enterTime;
		decision->spawn=ps->persistant[PERS_SPAWN_COUNT]; decision->nextTry=0;
	}
	if (level.time<decision->nextTry) return qfalse;
	difficulty=ZEQ_AI_DifficultyGet(bot);
	decision->nextTry=level.time+7000+rand()%4000+(3-difficulty->level)*900;
	{
		static const int chargeChance[]={6,23,45,55};
		chance=chargeChance[difficulty->level];
	}
	if (rand()%100>=chance) return qfalse;
	cmd->weapon=WP_NONE;
	cmd->buttons=BUTTON_ATTACK; cmd->upmove=-127;
	cmd->rightmove=0; cmd->forwardmove=127;
	return qtrue;
}
