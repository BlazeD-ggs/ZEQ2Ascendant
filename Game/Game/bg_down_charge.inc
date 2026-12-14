/* Included by bg_pmove.c. Down + fresh primary selects a physical
 * charge before weapon dispatch. Once selected, only a real release can rearm
 * the power button, including interruption/target-loss and multi-step Pmove.
 * While active, existing melee timers hold charge age, target id and spawn id;
 * legacy melee dispatch is skipped, so it cannot reinterpret those fields. */
static void PM_ClearDownCharge(void) {
	pm->ps->stats[stAnimState] = 0;
	pm->ps->stats[stMeleeState] = stMeleeInactive;
	pm->ps->timers[tmMeleeCharge] = 0;
	pm->ps->timers[tmMeleeIdle] = 0;
	pm->ps->timers[tmMeleeBreaker] = 0;
	pm->ps->timers[tmMeleeBreakerWait] = 0;
	pm->ps->bitFlags &= ~usingMelee;
	pm->ps->torsoTimer=pm->ps->legsTimer=0;
	PM_StartLegsAnim((pm->ps->bitFlags & atopGround) ? ANIM_IDLE : ANIM_FLY_IDLE);
	PM_StartTorsoAnim((pm->ps->bitFlags & atopGround) ? ANIM_IDLE : ANIM_FLY_IDLE);
}

static void PM_RejectDownChargePress(void) {
	/* A recognized but unavailable physical action must not fall through
	 * to the selected ki power (for example when fatigue is exhausted). */
	pm->ps->pm_flags |= PMF_DOWN_ATTACK_HELD;
	BG_UpdateCombatAttackLatches(pm->ps,pmRawAttackButtons,qtrue);
	pm->cmd.buttons &= ~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
}

/* The charge's release strike can cover its normal reach plus the bounded
 * lunge used by the server impact. Stop forward approach at that envelope so
 * holding W cannot carry the fighter through the target and start orbiting. */
static void PM_DownChargeStopAtRange(void) {
	if ( !BG_DownChargeActive(pm->ps) || pm->cmd.forwardmove <= 0
		|| pm->ps->lockedTarget <= 0 || !pm->ps->lockedPosition ) return;
	{
		vec3_t direction;
		float distance, speed;
		VectorSubtract(*pm->ps->lockedPosition,pm->ps->origin,direction);
		distance=VectorNormalize(direction);
		speed=VectorLength(pm->ps->velocity);
		if (distance<=ASC_DOWN_APPROACH_RANGE) speed=0;
		else if (pml.frametime>0) speed=Com_Clamp(0,(distance-ASC_DOWN_APPROACH_RANGE)/pml.frametime,speed);
		VectorScale(direction,speed,pm->ps->velocity);
		pm->cmd.rightmove=0;
		if (!(pm->ps->bitFlags & usingBallFlip)) pm->cmd.upmove=0;
		if (distance<=ASC_DOWN_APPROACH_RANGE) pm->cmd.forwardmove=0;
	}
}

static qboolean PM_DownChargeOwnsAttackInput( const playerState_t *ps ) {
	return BG_DownChargeActive(ps)
		|| ((ps->pm_flags & PMF_DOWN_ATTACK_HELD)
			&& (pmRawAttackButtons & BUTTON_ATTACK));
}

/* Both air inputs commit the same kick. The server checks the lock and
 * owns the sweep; an unavailable or distant target leaves a visible whiff. */
static qboolean PM_AirKick(void) {
	playerState_t *ps = pm->ps;
	int cost;
	qboolean roll = (ps->bitFlags & usingBallFlip) != 0;
	if (BG_DownChargeActive(ps)) {
		if (ps->stats[stAnimState] != ASC_AIR_KICK_ANIM_STATE) return qfalse;
		ps->timers[tmMeleeCharge] -= pml.msec;
		if (ps->timers[tmMeleeCharge] <= 0) PM_ClearDownCharge();
	} else {
		if (pm->cmd.weapon != WP_NONE || !pmFreshPrimary
			|| (pmRawAttackButtons & BUTTON_ALT_ATTACK)
			|| (pm->cmd.buttons & (BUTTON_TALK|BUTTON_TELEPORT|BUTTON_POWERLEVEL|BUTTON_GESTURE))
			|| !(roll || ((ps->bitFlags & usingFlight) && (pm->cmd.buttons & BUTTON_JUMP)))
			|| (ps->bitFlags & atopGround)
			|| ps->pm_type != PM_NORMAL || (ps->eFlags & EF_TRANSFORM_BRACE)
			|| ps->timers[tmFreeze] > 0 || ps->timers[tmKnockback] != 0
			|| ps->timers[tmImpede] > 0 || ps->timers[tmParryPose] < 0
			|| (ps->stats[stSoarPursuitTime] > 0 && !BG_ZCounterFreeDefender(ps))
			|| ps->weaponstate != WEAPON_READY || ps->weaponTime > 0
			|| (ps->bitFlags & (isDead|isUnconcious|isCrashed|isStruggling
				|isTransforming|usingZanzoken|usingWeapon|isGuiding|usingAlter))) return qfalse;

		/* Space and attack together are not a shortcut past SOAR startup.
		 * Block fallback to melee on this press and preserve normal flight. */
		if (!roll && (!(ps->bitFlags & usingSoar) || !ps->lockedTarget
			|| !ps->lockedPlayer || !ps->lockedPosition || ps->timers[tmLockSightLoss]>0
			|| ps->lockedPlayer->powerLevel[plHealth]<=0
			|| (ps->lockedPlayer->bitFlags&(isDead|isUnconcious|isCrashed))
			|| DistanceSquared(ps->origin,*ps->lockedPosition)<ASC_SOAR_KICK_MIN_RANGE*ASC_SOAR_KICK_MIN_RANGE
			|| DistanceSquared(ps->origin,*ps->lockedPosition)>ASC_AIR_KICK_RANGE*ASC_AIR_KICK_RANGE)) {
			BG_UpdateCombatAttackLatches(ps,pmRawAttackButtons,qtrue);
			pm->cmd.buttons &= ~(BUTTON_ATTACK|BUTTON_MELEE_ENTRY);
			return qtrue;
		}
		/* A roll takes precedence when the two inputs overlap. */
		cost = ps->powerLevel[plMaximum] * (roll ? ASC_ROLL_KICK_FATIGUE_PERCENT : ASC_SOAR_KICK_FATIGUE_PERCENT) / 100;
		if (cost < 1) cost = 1;
		if (ps->stats[stSoarCharges] <= 0 || ps->powerLevel[plFatigue] - ps->powerLevel[plUseFatigue] < cost) {
			BG_UpdateCombatAttackLatches(ps,pmRawAttackButtons,qtrue);
			pm->cmd.buttons &= ~(BUTTON_ATTACK|BUTTON_MELEE_ENTRY);
			return qtrue;
		}
		BG_SpendSpecialCharge(ps);
		ps->powerLevel[plUseFatigue] += cost;
		PM_StopJump();
		PM_StopSoar();
		PM_StopDash();
		PM_EndDrift();
		VectorClear(ps->velocity);
		ps->bitFlags &= ~(usingMelee|usingBlock);
		ps->bitFlags |= usingFlight;
		ps->weapon = WP_NONE;
		ps->stats[stMeleeState] = stMeleeDownRelease;
		ps->stats[stAnimState] = ASC_AIR_KICK_ANIM_STATE;
		ps->timers[tmMeleeCharge] = 300;
		ps->gravity[2] = 800;
		ps->timers[tmMeleeBreaker] = ps->lockedTarget;
		ps->timers[tmMeleeBreakerWait] =
			ps->lockedPlayer ? ps->lockedPlayer->persistant[PERS_SPAWN_COUNT] : 0;
	}
	BG_UpdateCombatAttackLatches(ps,pmRawAttackButtons,qtrue);
	pm->cmd.buttons &= ~(BUTTON_ATTACK|BUTTON_ALT_ATTACK|BUTTON_MELEE_ENTRY|BUTTON_JUMP);
	pm->cmd.upmove = pm->cmd.forwardmove = pm->cmd.rightmove = 0;
	return qtrue;
}

static qboolean PM_DownCharge(void) {
	playerState_t *ps = pm->ps;
	qboolean active = BG_DownChargeActive(ps);
	qboolean promote = ps->stats[stMeleeState]==stMeleeChargingStun
		&& ps->timers[tmMeleeCharge]>=ASC_DOWN_CHARGE_MS
		&& pm->cmd.weapon==WP_NONE && (pmRawAttackButtons&BUTTON_ATTACK)
		&& ps->stats[stSoarCharges]>0;
	qboolean descending = pmFreshPrimary && pm->cmd.upmove<0 && pm->cmd.weapon==WP_NONE;
	int age = ps->timers[tmMeleeCharge];
	int cost;
	qboolean valid = ps->pm_type == PM_NORMAL && !(ps->pm_flags & PMF_CAPSULE)
		&& ps->lockedTarget > 0 && ps->lockedPlayer && ps->lockedPosition
		&& ps->lockedPlayer->powerLevel[plHealth] > 0
		&& !(ps->lockedPlayer->eFlags & (EF_SPAWN_PROTECTED|EF_TRANSFORM_WAVE))
		&& !BG_TierWindupAura(ps->lockedPlayer)
		&& !(ps->lockedPlayer->bitFlags & (isDead|isUnconcious|isCrashed|usingZanzoken))
		&& ps->timers[tmLockSightLoss] <= 0 && ps->timers[tmFreeze] <= 0
		&& ps->timers[tmKnockback] <= 0 && ps->timers[tmImpede] <= 0
		&& ps->timers[tmParryPose] >= 0
		&& (ps->stats[stSoarPursuitTime] <= 0 || BG_ZCounterFreeDefender(ps))
		&& ps->weaponstate == WEAPON_READY && ps->weaponTime <= 0
		&& !(ps->bitFlags & (isDead|isUnconcious|isCrashed|isStruggling|
			isTransforming|usingZanzoken|usingSoar|isPreparing|usingWeapon|isGuiding|usingAlter))
		&& !(pm->cmd.buttons & (BUTTON_TELEPORT|BUTTON_POWERLEVEL))
		&& (!(pm->cmd.buttons & BUTTON_JUMP) || (ps->bitFlags & usingBallFlip)
			|| ps->stats[stMeleeState]==stMeleeDownRelease)
		&& ps->powerLevel[plDamageFromMelee] <= 0
		&& ps->powerLevel[plDamageFromEnergy] <= 0;
	if (active && (!valid || ps->lockedTarget != ps->timers[tmMeleeBreaker]
		|| ps->lockedPlayer->persistant[PERS_SPAWN_COUNT] != ps->timers[tmMeleeBreakerWait])) {
		PM_ClearDownCharge();
		BG_UpdateCombatAttackLatches(ps,pmRawAttackButtons,qtrue);
		pm->cmd.buttons &= ~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
		return qtrue;
	}
	/* A roll owns its attack buttons. If a fresh primary can kick, it
	 * was already handled by PM_AirKick. */
	if (!active && (ps->bitFlags & usingBallFlip)) {
		BG_UpdateCombatAttackLatches(ps,pmRawAttackButtons,qtrue);
		pm->cmd.buttons &= ~(BUTTON_ATTACK|BUTTON_ALT_ATTACK|BUTTON_MELEE_ENTRY);
		return qtrue;
	}
	if (active && ps->stats[stMeleeState] == stMeleeChargingDown
		&& age < ASC_DOWN_CHARGE_MS && (pm->cmd.buttons & BUTTON_BLOCK)) {
		ps->stats[stMeleeState] = stMeleeDownMiss;
		ps->stats[stAnimState] = 0;
		ps->timers[tmMeleeCharge] = 220;
	}
	if (!active) {
		if ((!descending && !promote) || ps->lockedTarget<=0 || ps->weaponstate!=WEAPON_READY)
			return qfalse;
		/* When both buttons are pressed, the regular secondary retains
		 * priority over a fresh or not-yet-promoted primary. */
		if (pmRawAttackButtons & BUTTON_ALT_ATTACK) return qfalse;
		if (!valid || (pm->cmd.buttons & BUTTON_BLOCK)) {
			PM_RejectDownChargePress();
			return qtrue;
		}
		/* Do not interrupt a committed hit, but allow neutral/speed pressure
		 * to transition to a deliberately prepared heavy attack. */
		if (!promote && (ps->bitFlags & usingMelee) && ps->stats[stMeleeState] != stMeleeIdle
			&& ps->stats[stMeleeState] != stMeleeUsingSpeed
			&& ps->stats[stMeleeState] != stMeleeUsingBlock
			&& ps->stats[stMeleeState] != stMeleeUsingEvade) {
			PM_RejectDownChargePress(); return qtrue;
		}
		PM_EndDrift();
		ps->bitFlags &= ~usingMelee;
		ps->stats[stMeleeState] = stMeleeChargingDown;
		ps->stats[stAnimState] = 2;
		ps->pm_flags |= PMF_DOWN_ATTACK_HELD;
		ps->timers[tmMeleeBreaker] = ps->lockedTarget;
		ps->timers[tmMeleeBreakerWait] = ps->lockedPlayer->persistant[PERS_SPAWN_COUNT];
		age = promote ? ASC_DOWN_CHARGE_MS : 0;
	}
	BG_UpdateCombatAttackLatches(ps,pmRawAttackButtons,qtrue);
	pm->cmd.buttons &= ~(BUTTON_ATTACK|BUTTON_ALT_ATTACK|BUTTON_MELEE_ENTRY);
	pm->cmd.rightmove = 0;
	if (!(ps->bitFlags & usingBallFlip)) pm->cmd.upmove = 0;
	if (pm->cmd.buttons & BUTTON_BLOCK) {
		ps->bitFlags &= ~usingBlock;
		if (ps->timers[tmParryWindow] > 0) ps->timers[tmParryWindow] = -700;
	}
	if (ps->stats[stMeleeState] == stMeleeDownMiss) {
		ps->timers[tmMeleeCharge] -= pml.msec;
		if (ps->timers[tmMeleeCharge] <= 0) PM_ClearDownCharge();
		return qtrue;
	}
	if (ps->stats[stMeleeState] == stMeleeDownRelease) {
		pm->cmd.buttons &= ~BUTTON_JUMP;
		pm->cmd.upmove=pm->cmd.forwardmove=pm->cmd.rightmove=0;
		ps->timers[tmMeleeCharge]+=pml.msec;
		if (ps->timers[tmMeleeCharge]>300) PM_ClearDownCharge();
		return qtrue;
	}
	if (!(pmRawAttackButtons & BUTTON_ATTACK)) {
		if (age < ASC_DOWN_CHARGE_MS) {
			PM_ClearDownCharge();
			return qtrue;
		}
		cost = ps->powerLevel[plMaximum] * ASC_CHARGED_MELEE_FATIGUE;
		if (cost < 1) cost = 1;
		if (ps->stats[stSoarCharges] > 0 && ps->powerLevel[plFatigue] - ps->powerLevel[plUseFatigue] >= cost) {
			BG_SpendSpecialCharge(ps);
			ps->powerLevel[plUseFatigue] += cost;
			ps->stats[stMeleeState] = stMeleeDownRelease;
			ps->timers[tmMeleeCharge]=0;
			return qtrue; /* Server owns reach, collision, damage and parry. */
		}
		ps->stats[stMeleeState] = stMeleeDownMiss;
		ps->timers[tmMeleeCharge] = 200;
		return qtrue;
	}
	age += pml.msec;
	if (age >= ASC_DOWN_CHARGE_MS + ASC_DOWN_HOLD_MS) {
		ps->stats[stMeleeState] = stMeleeDownMiss;
		ps->timers[tmMeleeCharge] = 300;
	} else {
		ps->timers[tmMeleeCharge] = age;
		if (ps->stats[stSoarCharges]>0 && age >= ASC_DOWN_CHARGE_MS && age-pml.msec < ASC_DOWN_CHARGE_MS)
			PM_AddEvent(EV_DOWN_CHARGE_READY);
	}
	return qtrue;
}

