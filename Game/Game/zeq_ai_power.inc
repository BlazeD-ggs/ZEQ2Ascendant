/* Tactical ranged fire uses the same input, charge and resource rules as players. */
typedef struct {
    int lastFire[MAX_PLAYERWEAPONS][2];
    int lastSkill, session, spawn;
    int skill;
    int target, commandTime;
    int direction;
    int blinkStart;
    int blinkMoveUntil;
    int nextAmbush;
    qboolean alternate;
    qboolean consideredAmbush;
} zeqAIPowerPlan_t;

static zeqAIPowerPlan_t zeqAIPowerPlans[MAX_CLIENTS];

static zeqAIPowerPlan_t *ZEQ_AI_PowerPlan(const gentity_t *bot) {
    zeqAIPowerPlan_t *plan = &zeqAIPowerPlans[bot->s.number];
    const gclient_t *client = bot->client;
    if (plan->session != client->pers.enterTime || plan->spawn != client->ps.persistant[PERS_SPAWN_COUNT]) {
        memset(plan, 0, sizeof(*plan));
        plan->session = client->pers.enterTime;
        plan->spawn = client->ps.persistant[PERS_SPAWN_COUNT];
        zeqAIKiAttackUntil[bot->s.number] = 0;
    }
    return plan;
}

void ZEQ_AI_CancelAbandonedPower(gentity_t *bot, usercmd_t *cmd) {
    const playerState_t *ps;
    zeqAIPowerPlan_t *plan;
    if (!bot || !bot->client || !cmd) return;
    plan = ZEQ_AI_PowerPlan(bot);
    if (!plan->skill) return;
    if (zeqAIKiAttackUntil[bot->s.number] > 0 && plan->commandTime == level.time) return;
    zeqAIKiAttackUntil[bot->s.number] = 0;
    ps = &bot->client->ps;
    if (ps->weapon == plan->skill && ps->weaponstate == (plan->alternate ? WEAPON_ALTCHARGING : WEAPON_CHARGING)) {
        cmd->weapon = WP_NONE;
        cmd->buttons &= ~(BUTTON_ATTACK | BUTTON_ALT_ATTACK);
        if (ps->bitFlags & usingZanzoken) return;
    }
    plan->skill = 0;
}

void ZEQ_AI_CombatRecordPowerFire(int clientNum, int skill, qboolean alternate) {
    zeqAIPowerPlan_t *plan;
    if (clientNum < 0 || clientNum >= MAX_CLIENTS || skill < 1 || skill > MAX_PLAYERWEAPONS) return;
    plan = ZEQ_AI_PowerPlan(&g_entities[clientNum]);
    plan->lastFire[skill - 1][alternate] = level.time;
    plan->lastSkill = skill;
    ZEQ_AI_DebugPrintf("ASC AI power bot=%d slot=%d alternate=%d\n",clientNum,skill,alternate);
    if (plan->skill == skill && plan->alternate == alternate) {
        zeqAIKiAttackUntil[clientNum] = 0;
        plan->skill = 0;
    }
}

static qboolean ZEQ_AI_PowerLine(const gentity_t *bot, const gentity_t *target, const vec3_t origin) {
    vec3_t start, end;
    trace_t trace;
    VectorCopy(origin, start);
    VectorCopy(target->client->ps.origin, end);
    start[2] += bot->client->ps.viewheight;
    end[2] += target->client->ps.viewheight * 0.6f;
    trap_Trace(&trace, start, NULL, NULL, end, bot->s.number, MASK_SHOT);
    return !trace.startsolid && (trace.fraction == 1.0f || trace.entityNum == target->s.number);
}

static float ZEQ_AI_PowerFacing(const playerState_t *enemy, const vec3_t point) {
    vec3_t forward, toBot;
    AngleVectors(enemy->viewangles, forward, NULL, NULL);
    VectorSubtract(point, enemy->origin, toBot);
    VectorNormalize(toBot);
    return DotProduct(forward, toBot);
}

static int ZEQ_AI_PowerChargeMs(const playerState_t *ps, const g_userWeapon_t *weapon, qboolean reserve) {
    int interval, steps, duration;
    if (!(weapon->general_bitflags & WPF_NEEDSCHARGE)) return 0;
    interval = weapon->costs_chargeTime > 0 ? weapon->costs_chargeTime : 1;
    steps = (int)Com_Clamp(1, 100, weapon->costs_chargeReady);
    if (ps->bitFlags & usingBoost) steps = (steps + 1) / 2;
    if (reserve) interval = 1 + (interval - 1) / ASC_KI_RESERVE_DIVISOR;
    duration = (int)Com_Clamp(0, 30000, (float)interval * steps);
    return reserve && duration < ASC_KI_RESERVE_MIN_MS ? ASC_KI_RESERVE_MIN_MS : duration;
}

static int ZEQ_AI_PowerSelect(const gentity_t *bot, const gentity_t *target,
                             float distance, qboolean opening, qboolean threatening,
                             qboolean blocking, zeqAIPowerPlan_t *plan) {
    const playerState_t *ps = &bot->client->ps;
    int skill, alt, bestTime = -1;
    float bestScore = -9999.0f;
    float maxWindup = distance * 1.35f + (opening ? 1450 : 350);
    float fatigueBudget = ps->powerLevel[plFatigue] - ps->powerLevel[plMaximum] * 0.17f;
    float energyScale = (float)ps->powerLevel[plCurrent] / ps->powerLevel[plMaximum];
    if (!ZEQ_AI_PowerLine(bot, target, ps->origin)) return -1;
    for (skill = 1; skill <= MAX_PLAYERWEAPONS; ++skill) {
        const g_userWeapon_t *primary;
        if (!ZEQ_AI_BeamSkillUsable(bot, skill)) continue;
        primary = G_FindUserWeaponData(bot->s.number, skill);
        for (alt = 0; alt <= ((primary->general_bitflags & WPF_ALTWEAPONPRESENT) != 0); ++alt) {
            const g_userWeapon_t *weapon = alt ? G_FindUserAltWeaponData(bot->s.number, skill) : primary;
            int type = weapon->general_type, chargeMs, steps, last;
            qboolean reserve = skill > 2 && ps->powerLevel[plKiReserve] >= ASC_KI_RESERVE_MAX && G_KiReserveEligible(weapon);
            float range, travel, cost, score;
            if (type != WPT_MISSILE && type != WPT_BEAM && type != WPT_HITSCAN
                && type != WPT_GROUNDSKIM && type != WPT_TORCH) continue;
            if (!G_UserWeaponRequirements(ps, weapon) || weapon->damage_damage <= 0) continue;
            range = type == WPT_TORCH ? 420 : 2800;
            if ((type == WPT_MISSILE || type == WPT_GROUNDSKIM)
                && weapon->physics_speed > 0 && weapon->physics_lifetime > 0)
                range = Com_Clamp(0, range, weapon->physics_speed * (weapon->physics_lifetime / 1000.0f));
            if (distance > range) continue;
            travel = weapon->physics_speed > 0 && type != WPT_HITSCAN
                ? distance / weapon->physics_speed : 0;
            chargeMs = ZEQ_AI_PowerChargeMs(ps, weapon, reserve);
            if (chargeMs > maxWindup || (threatening && chargeMs > 750)
                || (weapon->ascEnergyKind && distance < 750)) continue;
            steps = chargeMs ? (int)Com_Clamp(1, 100, weapon->costs_chargeReady) : 1;
            if (chargeMs && (ps->bitFlags & usingBoost)) steps = (steps + 1) / 2;
            cost = (float)weapon->costs_powerLevel * steps * ps->baseStats[stEnergyAttackCost] * energyScale;
            if (cost > fatigueBudget) continue;
            if (chargeMs && (float)weapon->costs_health * steps * ps->powerLevel[plMaximum] * 0.0001f
                > ps->powerLevel[plHealth] * 0.32f) continue;
            score = Com_Clamp(0, 24, weapon->damage_damage / 24.0f)
                - Com_Clamp(0, 22, travel * (opening ? 3.0f : 8.0f))
                - chargeMs * (opening ? 0.0035f : 0.008f)
                - Com_Clamp(0, 18, cost * 18 / ps->powerLevel[plMaximum])
                + (type == WPT_BEAM && opening ? 5 : 0)
                + (weapon->damage_ignoreDefense && blocking ? 9 : 0)
                + (reserve && opening ? 21 : 0) + random() * 9.0f;
            last = plan->lastFire[skill - 1][alt];
            if (last > 0) score -= Com_Clamp(0, 37, (16000 - (level.time - last)) * 0.0023f);
            if (skill == plan->lastSkill) score -= 5;
            if (score > bestScore) {
                bestScore = score;
                bestTime = chargeMs;
                plan->skill = skill;
                plan->alternate = alt != 0;
            }
        }
    }
    return bestTime;
}

static qboolean ZEQ_AI_PowerAmbush(const gentity_t *bot, const gentity_t *target,
                                  zeqAIPowerPlan_t *plan, float distance, float chance) {
    const playerState_t *ps = &bot->client->ps, *enemy = &target->client->ps;
    vec3_t right, direction, end;
    trace_t trace;
    float speed, reach, facing, best, fatigueCost;
    int i, travelMs;
    plan->consideredAmbush = qtrue;
    if (level.time < plan->nextAmbush || (g_gametype.integer == GT_TOURNAMENT || ps->persistant[PERS_ASC_TOURNAMENT])
        || !(ps->states & canZanzoken) || ps->stats[stZanzokenCharges] < 2
        || ps->timers[tmZanzoken] > 0 || distance < 380 || distance > 1700
        || ps->powerLevel[plFatigue] < ps->powerLevel[plMaximum] * 0.42f
        || random() >= chance) return qfalse;
    fatigueCost = ps->powerLevel[plMaximum] * 0.12f * ps->baseStats[stZanzokenCost];
    if (ps->lockedTarget > 0) fatigueCost *= 0.8f;
    if (ps->powerLevel[plFatigue] - ps->powerLevel[plUseFatigue] - fatigueCost
        < ps->powerLevel[plMaximum] * 0.25f) return qfalse;
    speed = ((ps->powerLevel[plCurrent] / 13.1f) + ps->stats[stZanzokenSpeed]) * (ps->lockedTarget > 0 ? 1.5f : 1.0f);
    travelMs = (int)Com_Clamp(50, 280, 220000.0f / Com_Clamp(1, 20000, speed));
    reach = speed * (travelMs + 35) * 0.001f;
    if (reach < 125 || reach > 1750) return qfalse;
    facing = ZEQ_AI_PowerFacing(enemy, ps->origin);
    best = facing - 0.10f;
    AngleVectors(ps->viewangles, NULL, right, NULL);
    for (i = 0; i < 3; ++i) {
        float angle; vec3_t halfway;
        if (i == 2 && !(ps->bitFlags & usingFlight)) continue;
        if (i == 2) VectorSet(direction, 0, 0, 1);
        else VectorScale(right, i == 0 ? -1 : 1, direction);
        VectorMA(ps->origin, reach, direction, end);
        trap_Trace(&trace, ps->origin, bot->r.mins, bot->r.maxs, end, bot->s.number, MASK_PLAYERSOLID);
        if (trace.startsolid || trace.fraction < 1.0f || !ZEQ_AI_PowerLine(bot, target, end)) continue;
        VectorMA(ps->origin, reach * 0.6f, direction, halfway);
        if (!ZEQ_AI_PowerLine(bot, target, halfway)) continue;
        angle = ZEQ_AI_PowerFacing(enemy, halfway);
        if (angle >= best || angle > 0.72f) continue;
        best = angle;
        plan->direction = i + 1;
    }
    if (!plan->direction) return qfalse;
    if (g_ascendantAIDebug.integer)
        G_Printf("ASC AI power reposition bot=%d slot=%d direction=%d\n",bot->s.number,plan->skill,plan->direction);
    plan->blinkStart = level.time;
    plan->blinkMoveUntil = level.time + travelMs;
    plan->nextAmbush = level.time + 12000 + (int)(random() * 7000);
    zeqAIKiAttackUntil[bot->s.number] += (int)(ps->powerLevel[plFatigue] / 93.62f)
        + ps->stats[stZanzokenDistance] + 150;
    return qtrue;
}

static qboolean ZEQ_AI_DrivePower(const gentity_t *bot, const gentity_t *target, usercmd_t *cmd,
                                 int clientNum, float distance, qboolean threat, float ambushChance) {
    playerState_t *ps = &bot->client->ps;
    zeqAIPowerPlan_t *plan = &zeqAIPowerPlans[clientNum];
    int state = plan->alternate ? WEAPON_ALTCHARGING : WEAPON_CHARGING;
    int button = plan->alternate ? BUTTON_ALT_ATTACK : BUTTON_ATTACK;
    int flags = ps->currentSkill[plan->alternate ? WPSTAT_ALT_BITFLAGS : WPSTAT_BITFLAGS];
    qboolean charging = ps->weapon == plan->skill && ps->weaponstate == state;
    qboolean blink = plan->direction && (level.time - plan->blinkStart < 120
        || (ps->bitFlags & usingZanzoken));
    qboolean visible = !blink && ZEQ_AI_PowerLine(bot, target, ps->origin);
    cmd->buttons &= ~(BUTTON_ATTACK | BUTTON_ALT_ATTACK | BUTTON_TELEPORT);
    if (!blink && (plan->target != target->s.number || threat || distance < 250
        || distance > 2950 || !visible || level.time >= zeqAIKiAttackUntil[clientNum]
        || (ps->bitFlags & (usingMelee | usingSoar | isPreparing)))) {
        if (charging) cmd->weapon = WP_NONE;
        if (threat) cmd->buttons |= BUTTON_BLOCK;
        plan->skill = 0;
        zeqAIKiAttackUntil[clientNum] = 0;
        return qtrue;
    }
    plan->commandTime = level.time;
    cmd->weapon = plan->skill;
    cmd->forwardmove = cmd->rightmove = cmd->upmove = 0;
    if (charging && (flags & WPF_READY) && !plan->consideredAmbush)
        blink = ZEQ_AI_PowerAmbush(bot, target, plan, distance, ambushChance);
    if (blink) {
        cmd->buttons |= button | BUTTON_TELEPORT;
        if (level.time < plan->blinkMoveUntil) {
            if (plan->direction == 3) cmd->upmove = 127;
            else cmd->rightmove = plan->direction == 1 ? -127 : 127;
        }
        return qtrue;
    }
    if (charging && (flags & WPF_READY)) {
        plan->skill = 0; /* An intentional release, not an abandoned charge. */
        zeqAIKiAttackUntil[clientNum] = 0;
        return qtrue;
    }
    if (ps->weapon == plan->skill && !(ps->pm_flags & (plan->alternate ? PMF_ATTACK2_HELD : PMF_ATTACK1_HELD)))
        cmd->buttons |= button;
    return qtrue;
}





