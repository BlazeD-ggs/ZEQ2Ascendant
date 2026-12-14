/* A directional escape opens one blind read for the rival already in melee.
 * This state is authoritative. It never publishes the escape direction. */
#define ASC_Z_CHASE_READ_MS 800
#define ASC_Z_CHASE_ARRIVAL_MS 1400
#define ASC_Z_CHASE_PRESSURE_MS 240
#define ASC_Z_CHASE_RANGE 1400.0f

enum { ASC_Z_CHASE_LEFT = 1, ASC_Z_CHASE_RIGHT, ASC_Z_CHASE_UP, ASC_Z_CHASE_DOWN };

typedef struct {
	int runner, until, expected, guessed, botAt, pressureUntil;
	int spawn[2], session[2];
	vec3_t origin, axis;
} ascZChase_t;

static ascZChase_t ascZChase[MAX_CLIENTS];

static int ASC_ZChaseDirection(const usercmd_t *cmd) {
	if (cmd->forwardmove) return 0;
	if (cmd->rightmove < -32) return ASC_Z_CHASE_LEFT;
	if (cmd->rightmove > 32) return ASC_Z_CHASE_RIGHT;
	if (cmd->rightmove) return 0;
	if (cmd->upmove > 0) return ASC_Z_CHASE_UP;
	if (cmd->upmove < 0) return ASC_Z_CHASE_DOWN;
	return 0;
}

static int ASC_ZChaseOpposite(int direction) {
	if (direction == ASC_Z_CHASE_LEFT) return ASC_Z_CHASE_RIGHT;
	if (direction == ASC_Z_CHASE_RIGHT) return ASC_Z_CHASE_LEFT;
	return direction;
}

static qboolean ASC_ZChaseAvailable(int n) {
	const playerState_t *ps;
	if (!ASC_ZFighterValid(n) || ascZOwner[n] || ascSoarPursuitVictim[n]
		|| ascSoarCapturedBy[n] || ASC_TournamentInputLocked(n)) return qfalse;
	ps = &g_entities[n].client->ps;
	return ps->pm_type == PM_NORMAL && !ps->timers[tmKnockback]
		&& !(ps->eFlags & (EF_TRANSFORM_WAVE | EF_SPAWN_PROTECTED))
		&& !BG_TierWindupAura(ps)
		&& !(ps->bitFlags & (usingSoar | usingAlter | usingWeapon | isGuiding));
}

static int ASC_ZChaseWitness(gentity_t *runner, const usercmd_t *cmd) {
	playerState_t *ps = &runner->client->ps;
	int n = (int)(runner - g_entities), t = ps->lockedTarget - 1;
	playerState_t *rival;
	vec3_t delta, a, b;
	if (!(cmd->buttons & BUTTON_TELEPORT) || !ASC_ZChaseDirection(cmd)
		|| ps->timers[tmLockSightLoss] > 0 || (ps->bitFlags & usingZanzoken)
		|| t == n || !ASC_ZChaseAvailable(n) || !ASC_ZChaseAvailable(t)) return -1;
	rival = &g_entities[t].client->ps;
	if (rival->lockedTarget != n + 1 || rival->timers[tmLockSightLoss] > 0
		|| (rival->bitFlags & usingZanzoken) || ZEQ_AI_AreAllies(runner, &g_entities[t])
		|| (!(ps->bitFlags & usingMelee) && !(rival->bitFlags & usingMelee)
			&& ps->timers[tmImpede] <= 0 && ps->timers[tmCombatFlow] <= 0)) return -1;

	VectorSubtract(rival->origin, ps->origin, delta);
	if (VectorLengthSquared(delta) > 80.0f * 80.0f) return -1;
	delta[2] = 0;
	if (VectorNormalize(delta) < 1.0f) return -1;
	VectorSet(a, 0, ps->viewangles[YAW], 0);
	VectorSet(b, 0, rival->viewangles[YAW], 0);
	AngleVectors(a, a, NULL, NULL);
	AngleVectors(b, b, NULL, NULL);
	if (DotProduct(a, delta) < 0.35f || DotProduct(b, delta) > -0.35f) return -1;
	return t;
}

static void ASC_ZChaseOpen(gentity_t *runner, int hunter, int direction,
	const vec3_t origin, float yaw) {
	int n = (int)(runner - g_entities);
	gclient_t *h = g_entities[hunter].client;
	ascZChase_t *s = &ascZChase[hunter];
	vec3_t angles;
	if (s->guessed && s->until >= level.time && s->runner == n + 1) return;
	memset(s, 0, sizeof(*s));
	s->runner = n + 1;
	s->until = level.time + ASC_Z_CHASE_READ_MS;
	s->expected = ASC_ZChaseOpposite(direction);
	s->spawn[0] = h->ps.persistant[PERS_SPAWN_COUNT];
	s->spawn[1] = runner->client->ps.persistant[PERS_SPAWN_COUNT];
	s->session[0] = h->pers.enterTime;
	s->session[1] = runner->client->pers.enterTime;
	VectorCopy(origin, s->origin);
	if (direction == ASC_Z_CHASE_UP || direction == ASC_Z_CHASE_DOWN) {
		s->axis[2] = direction == ASC_Z_CHASE_UP ? 1 : -1;
	} else {
		VectorSet(angles, 0, yaw, 0);
		AngleVectors(angles, NULL, s->axis, NULL);
		if (direction == ASC_Z_CHASE_LEFT) VectorScale(s->axis, -1, s->axis);
	}
	if (g_entities[hunter].r.svFlags & SVF_BOT) {
		static const int attemptChance[]={7,16,65,90};
		int difficulty = ZEQ_AI_DifficultyGet(&g_entities[hunter])->level;
		if (ASC_BotComboReady(hunter) && rand() % 100 < attemptChance[difficulty])
			s->botAt = level.time + 280 - difficulty * 35 + rand() % 90;
	}
}

static qboolean ASC_ZChasePair(int n) {
	ascZChase_t *s = &ascZChase[n];
	int t = s->runner - 1;
	gclient_t *h = g_entities[n].client, *r;
	if (!s->runner || !ASC_ZChaseAvailable(n) || !ASC_ZChaseAvailable(t)) return qfalse;
	r = g_entities[t].client;
	return h->ps.lockedTarget == s->runner
		&& h->ps.persistant[PERS_SPAWN_COUNT] == s->spawn[0] && h->pers.enterTime == s->session[0]
		&& r->ps.persistant[PERS_SPAWN_COUNT] == s->spawn[1] && r->pers.enterTime == s->session[1]
		&& !ZEQ_AI_AreAllies(&g_entities[n], &g_entities[t]);
}

static void ASC_ZChaseBotInput(int n, usercmd_t *cmd) {
	ascZChase_t *s = &ascZChase[n];
	int guess;
	if ((s->guessed || s->pressureUntil > level.time) && ASC_ZChasePair(n)) {
		cmd->buttons &= ~(BUTTON_TELEPORT | BUTTON_ATTACK | BUTTON_ALT_ATTACK
			| BUTTON_MELEE_ENTRY | BUTTON_JUMP | BUTTON_BLOCK | BUTTON_POWERLEVEL);
		cmd->forwardmove = cmd->rightmove = cmd->upmove = 0;
		cmd->weapon = WP_NONE;
		return;
	}
	if (!s->botAt || level.time < s->botAt || !ASC_BotComboReady(n)) return;
	s->botAt = 0;
	if (level.time > s->until || !ASC_ZChasePair(n) || ascZKeyHeld[n]
		|| !(g_entities[s->runner - 1].client->ps.bitFlags & usingZanzoken)
		|| (cmd->buttons & (BUTTON_TELEPORT | BUTTON_ALT_ATTACK | BUTTON_TALK | BUTTON_BLOCK))) return;
	/* The guess is independent of both the direction and hidden position. */
	guess = rand() % 4 + 1;
	cmd->buttons |= BUTTON_TELEPORT;
	cmd->buttons &= ~(BUTTON_ATTACK | BUTTON_MELEE_ENTRY);
	cmd->forwardmove = cmd->rightmove = cmd->upmove = 0;
	if (guess == ASC_Z_CHASE_LEFT) cmd->rightmove = -127;
	if (guess == ASC_Z_CHASE_RIGHT) cmd->rightmove = 127;
	if (guess == ASC_Z_CHASE_UP) cmd->upmove = 127;
	if (guess == ASC_Z_CHASE_DOWN) cmd->upmove = -127;
}

static int ASC_ZChaseCost(const playerState_t *ps) {
	int cost = ps->powerLevel[plMaximum] * 0.096f * ps->baseStats[stZanzokenCost];
	return cost > 0 ? cost : 1;
}

static qboolean ASC_ZChaseReady(const playerState_t *ps) {
	return (ps->states & canZanzoken) && ps->stats[stZanzokenCharges] > 0
		&& ps->powerLevel[plFatigue] - ps->powerLevel[plUseFatigue] >= ASC_ZChaseCost(ps)
		&& ps->weaponstate == WEAPON_READY && ps->timers[tmFreeze] <= 0 && ps->timers[tmImpede] <= 0
		&& !(ps->bitFlags & (usingZanzoken | isPreparing))
		&& !BG_DownChargeActive(ps);
}

static qboolean ASC_ZChaseGuess(int n, usercmd_t *cmd) {
	ascZChase_t *s = &ascZChase[n];
	int guess = ASC_ZChaseDirection(cmd);
	if (!guess || s->guessed || level.time > s->until || !ASC_ZChasePair(n)) return qfalse;
	s->botAt = 0;
	if (guess != s->expected || !ASC_ZChaseReady(&g_entities[n].client->ps)) {
		s->until = 0;
		return qfalse;
	}
	s->guessed = guess;
	s->until = level.time + ASC_Z_CHASE_ARRIVAL_MS;
	ascZConsumedHeld[n] = qtrue;
	cmd->buttons &= ~BUTTON_TELEPORT;
	return qtrue;
}

static qboolean ASC_ZChaseFront(gentity_t *hunter, gentity_t *runner, vec3_t result) {
	vec3_t forward, right, angles;
	vec3_t mins = { -15, -15, MINS_Z }, maxs = { 15, 15, 32 };
	playerState_t *rival = &runner->client->ps;
	int n = (int)(hunter - g_entities), i;
	int pathMask = MASK_SOLID | ((hunter->r.svFlags & SVF_BOT) ? CONTENTS_BOTCLIP : 0);
	trace_t tr;

	VectorSet(angles, 0, rival->viewangles[YAW], 0);
	AngleVectors(angles, forward, right, NULL);
	for (i = 0; i < 3; i++) {
		VectorMA(rival->origin, 55, forward, result);
		VectorMA(result, i == 0 ? 0 : i == 1 ? -22 : 22, right, result);
		trap_Trace(&tr, result, mins, maxs, result, n, MASK_PLAYERSOLID | pathMask);
		if (tr.startsolid || tr.allsolid) continue;
		trap_Trace(&tr, hunter->client->ps.origin, mins, maxs, result, n, pathMask);
		if (tr.startsolid || tr.allsolid || tr.fraction < 1.0f) continue;
		trap_Trace(&tr, result, NULL, NULL, rival->origin, n, MASK_SOLID);
		if (!tr.startsolid && tr.fraction == 1.0f) return qtrue;
	}
	return qfalse;
}

static void ASC_ZChaseMove(int n, usercmd_t *cmd) {
	ascZChase_t *s = &ascZChase[n];
	gentity_t *hunter = &g_entities[n], *runner;
	playerState_t *ps = &hunter->client->ps, *rival;
	vec3_t position, delta, angles;
	int direction = ASC_ZChaseDirection(cmd);
	if ((!s->guessed && !s->pressureUntil) || !ASC_ZChasePair(n)
		|| (cmd->buttons & (BUTTON_BLOCK | BUTTON_TALK | BUTTON_ATTACK | BUTTON_ALT_ATTACK
			| BUTTON_POWERLEVEL | BUTTON_TELEPORT | BUTTON_JUMP))
		|| cmd->forwardmove < 0 || (direction && direction != s->expected)) {
		s->guessed = s->pressureUntil = 0;
		return;
	}
	runner = &g_entities[s->runner - 1];
	rival = &runner->client->ps;
	if (s->guessed) {
		if (level.time > s->until || !ASC_ZChaseReady(ps) || !ASC_BotComboReady(n)) {
			s->guessed = s->until = 0;
			return;
		}
		if (rival->bitFlags & usingZanzoken) {
			if (direction == s->expected) cmd->rightmove = cmd->upmove = 0;
			return;
		}
		s->guessed = s->until = 0;
		VectorSubtract(rival->origin, s->origin, delta);
		if (DotProduct(delta, s->axis) < 12.0f
			|| DotProduct(delta, s->axis) < VectorLength(delta) * 0.65f
			|| DistanceSquared(ps->origin, rival->origin) > ASC_Z_CHASE_RANGE * ASC_Z_CHASE_RANGE
			|| !ASC_ZChaseFront(hunter, runner, position)) return;
		ps->powerLevel[plUseFatigue] += ASC_ZChaseCost(ps);
		ps->stats[stZanzokenCharges]--;
		ASC_BotComboSpent(n);
		if (ps->timers[tmZanzokenRecharge] <= 0)
			ps->timers[tmZanzokenRecharge] = ASC_ZANZOKEN_RECHARGE_MS;
		ASC_ZBlinkTo(hunter, position);
		ASC_ZLockPair(hunter, runner);
		ps->lockedPosition = &rival->origin;
		ascSightLossTarget[n] = ascSightLossSince[n] = 0;
		VectorSubtract(rival->origin, position, delta);
		vectoangles(delta, angles);
		angles[ROLL] = 0;
		SetClientViewAngle(hunter, angles);
		ps->timers[tmCombatFlow] = 6000;
		ps->timers[tmMeleeSpeed] = 100;
		s->pressureUntil = level.time + ASC_Z_CHASE_PRESSURE_MS;
	}
	if (level.time >= s->pressureUntil || (rival->bitFlags & usingZanzoken)) {
		s->pressureUntil = 0;
		return;
	}
	/* Feed ordinary speed melee. The defender's own guard and dodge rules
	 * still decide the outcome, and deliberate hunter input cancels the aid. */
	cmd->buttons &= ~BUTTON_MELEE_ENTRY;
	cmd->forwardmove = 127;
	cmd->rightmove = cmd->upmove = 0;
}
