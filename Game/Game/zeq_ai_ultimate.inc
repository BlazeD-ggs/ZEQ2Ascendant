typedef struct {
    int threat, spawnTime, ownerSession, deadline;
    qboolean wave, alternate, released;
    int skill; /* 0 ignores the threat, -1 guards, positive selects a beam. */
} zeqAIUltimateResponse_t;

static zeqAIUltimateResponse_t zeqAIUltimateResponses[MAX_CLIENTS];

static int ZEQ_AI_UltimateThreatTime(gentity_t *bot,gentity_t *power) {
    playerState_t *ps = &bot->client->ps;
    vec3_t fromPower, future, step, closest;
    float length, t, radius, distance;
    int ownerNum = power->r.ownerNum;
    gentity_t *owner;
    if (!power->inuse || power->freeAfterEvent || !power->ascEnergyKind
        || ownerNum < 0 || ownerNum >= level.maxclients) return -1;
    owner = &g_entities[ownerNum];
    if (!owner->inuse || !owner->client || owner == bot
        || owner->client->pers.ascendantAdminSession != power->ascEnergyOwnerSession
        || ZEQ_AI_AreAllies(bot,owner)) return -1;
    VectorSubtract(ps->origin,power->r.currentOrigin,fromPower);
    if (power->s.eType == ET_EXPLOSION && power->s.time2 == ASC_ULTIMATE_WAVE_TAG) {
        distance = VectorLength(fromPower) - 24;
        if (distance <= power->ascWaveRadius) return 0;
        if (power->s.dashDir[2] > 0 || power->s.origin2[1] > 0
            || distance >= power->s.origin2[0]) return -1;
        return (int)((distance-power->ascWaveRadius)*power->splashDuration/power->s.origin2[0]);
    }
    if (power->s.eType != ET_MISSILE || power->strugglingPlayer
        || power->strugglingAttack || power->ascClashLead) return -1;
    radius = Com_Clamp(96,1200,power->s.origin2[2])+64;
    if (VectorLengthSquared(fromPower) < radius*radius) return 0;
    BG_EvaluateTrajectory(&power->s,&power->s.pos,level.time+2100,future);
    VectorSubtract(future,power->r.currentOrigin,step);
    length = VectorLengthSquared(step);
    if (length < 1) return -1;
    t = DotProduct(fromPower,step)/length;
    if (t < 0 || t > 1.0f) return -1;
    VectorMA(power->r.currentOrigin,t,step,closest);
    distance = DistanceSquared(ps->origin,closest);
    if (distance >= radius*radius) return -1;
    return (int)(2100*Com_Clamp(0,1,t-sqrt((radius*radius-distance)/length)));
}

static int ZEQ_AI_FindUltimateCounter(gentity_t *bot, int window, float distance, qboolean *alternate) {
    playerState_t *ps = &bot->client->ps;
    int best = 0, skill, alt, time;
    const g_userWeapon_t *primary, *weapon;
    for (skill=1;skill<=MAX_PLAYERWEAPONS;skill++) {
        primary = G_FindUserWeaponData(bot->s.number,skill);
        if (!primary || !(ps->powerups[PW_SKILLS] & (USABLE_SKILL1 << (skill-1)))) continue;
        for (alt=0;alt<=(!!(primary->general_bitflags & WPF_ALTWEAPONPRESENT));alt++) {
            weapon = alt ? G_FindUserAltWeaponData(bot->s.number,skill) : primary;
            if (!weapon || weapon->general_type != WPT_BEAM || weapon->physics_speed <= 0
                || !G_UserWeaponRequirements(ps,weapon)) continue;
            time = 220+(int)(distance*1000/weapon->physics_speed);
            if (weapon->general_bitflags & WPF_NEEDSCHARGE) {
                if (!BG_KiReserveCanRelease(ps)) continue;
                time += (int)(Com_Clamp(1,100,weapon->costs_chargeReady)
                    * Com_Clamp(1,10000,weapon->costs_chargeTime));
            }
            if (time >= window) continue;
            window = time;
            best = skill;
            *alternate = alt ? qtrue : qfalse;
        }
    }
    return best;
}

static qboolean ZEQ_AI_ReactToUltimate(gentity_t *bot,usercmd_t *cmd,zeqAIDifficultyLevel_t difficulty) {
    playerState_t *ps = &bot->client->ps;
    zeqAIUltimateResponse_t *response = &zeqAIUltimateResponses[bot->s.number];
    gentity_t *power, *nearest = NULL;
    trace_t trace;
    vec3_t aim, direction, forward;
    float distance;
    int i, time, best = 2101, chargeState, readyFlag, button, held, threatTime;
    qboolean same, wave;
    qboolean chargingCounter = response->skill > 0 && !response->released
        && ps->weapon == response->skill
        && ps->weaponstate == (response->alternate ? WEAPON_ALTCHARGING : WEAPON_CHARGING);
    if (ps->timers[tmFreeze] || ps->timers[tmKnockback]
        || (ps->timers[tmImpede] && !chargingCounter)
        || ps->powerLevel[plTierCharge] > 0 || ps->powerLevel[plTierCharge] < -1
        || (ps->bitFlags & (isStruggling|isTransforming|isDead|isUnconcious|isCrashed
            |usingSoar|usingZanzoken|usingAlter))) return qfalse;
    ZEQ_AI_IndexMissiles();
    for (i=0;i<missileCount;i++) {
        power = &g_entities[missileSlots[i]];
        time = ZEQ_AI_UltimateThreatTime(bot,power);
        if (time < 0 || time >= best) continue;
        trap_Trace(&trace,ps->origin,NULL,NULL,power->r.currentOrigin,bot->s.number,MASK_SOLID);
        if (trace.fraction < 1) continue;
        nearest = power;
        best = time;
    }
    if (!nearest) {
        if (chargingCounter) {
            cmd->weapon = WP_NONE;
            response->deadline = 0;
            return qtrue;
        }
        return qfalse;
    }
    wave = nearest->s.eType == ET_EXPLOSION;
    threatTime = wave ? nearest->s.time : nearest->startTimer;
    same = response->threat == nearest->s.number && response->spawnTime == threatTime
        && response->ownerSession == nearest->ascEnergyOwnerSession && response->wave == wave;
    VectorSubtract(nearest->r.currentOrigin,ps->origin,direction);
    distance = VectorNormalize(direction);
    if (distance < 1) AngleVectors(ps->viewangles,direction,NULL,NULL);
    if (!same) {
        int chance = difficulty == ZEQ_AI_DIFFICULTY_ELITE ? 84 :
            difficulty == ZEQ_AI_DIFFICULTY_HARD ? 67 : 48;
        AngleVectors(ps->viewangles,forward,NULL,NULL);
        if (best > 650 && DotProduct(forward,direction) < -.25f) return qfalse;
        if (ps->weaponstate != WEAPON_READY || (ps->bitFlags & (usingWeapon|isGuiding))) return qfalse;
        response->threat = nearest->s.number;
        response->spawnTime = threatTime;
        response->ownerSession = nearest->ascEnergyOwnerSession;
        response->wave = wave;
        response->released = qfalse;
        response->deadline = wave ? nearest->splashEnd : level.time+best+750;
        response->skill = 0;
        if (rand()%100 >= chance) return qfalse;
        response->skill = -1;
        if (best > 330 && rand()%100 < (difficulty == ZEQ_AI_DIFFICULTY_ELITE ? 55 : 34)) {
            i = ZEQ_AI_FindUltimateCounter(bot,best,wave ? distance-nearest->ascWaveRadius : distance,
                &response->alternate);
            if (i) response->skill = i;
        }
        if (ps->lockedTarget > 0 && rand()%100 < 28) ZEQ_AI_DialogueUltimateAlert(bot);
    }
    if (!response->skill || (!wave && level.time >= response->deadline)) return qfalse;
    if (response->skill > 0 && !response->released && best < 120 && !chargingCounter)
        response->skill = -1;
    if (response->skill < 0 && !wave && best > 520) return qfalse;
    /* A target lock would steer both the character and its beam back to the duel. */
    if (ps->lockedTarget > 0 && ps->lockedTarget <= level.maxclients)
        ZEQ_AI_ClearUnexpectedLock(bot,&g_entities[ps->lockedTarget-1]);
    vectoangles(direction,aim);
    for (i=0;i<3;i++) cmd->angles[i] = ANGLE2SHORT(aim[i])-ps->delta_angles[i];
    cmd->forwardmove = cmd->rightmove = cmd->upmove = 0;
    cmd->buttons = 0;
    if (response->skill < 0) {
        cmd->buttons = BUTTON_BLOCK;
        return qtrue;
    }
    cmd->weapon = response->skill;
    chargeState = response->alternate ? WEAPON_ALTCHARGING : WEAPON_CHARGING;
    readyFlag = response->alternate ? WPSTAT_ALT_BITFLAGS : WPSTAT_BITFLAGS;
    button = response->alternate ? BUTTON_ALT_ATTACK : BUTTON_ATTACK;
    held = response->alternate ? PMF_ATTACK2_HELD : PMF_ATTACK1_HELD;
    if (ps->weapon == response->skill && !response->released) {
        if (ps->weaponstate == chargeState) {
            if (ps->currentSkill[readyFlag] & WPF_READY) response->released = qtrue;
            else cmd->buttons = button;
        } else if (ps->weaponstate == WEAPON_READY && !(ps->pm_flags & held)) {
            const g_userWeapon_t *weapon = response->alternate
                ? G_FindUserAltWeaponData(bot->s.number,response->skill)
                : G_FindUserWeaponData(bot->s.number,response->skill);
            if (!weapon || !G_UserWeaponRequirements(ps,weapon)) {
                response->skill = -1;
                cmd->buttons = BUTTON_BLOCK;
                return qtrue;
            }
            cmd->buttons = button;
            if (!(weapon->general_bitflags & WPF_NEEDSCHARGE)) response->released = qtrue;
        }
    }
    return qtrue;
}

typedef struct {
    int opponent, opponentSession, spawn, session, lastHit, count;
    int decisionAt, maneuverEnd, side;
} zeqAIApproachDefense_t;
static zeqAIApproachDefense_t zeqAIApproachDefense[MAX_CLIENTS];

void ZEQ_AI_RecordMeleeLaunch(int victim,int attacker) {
    zeqAIApproachDefense_t *memory;
    gclient_t *client;
    int opponentSession;
    if (victim < 0 || victim >= level.maxclients || attacker < 0 || attacker >= level.maxclients
        || victim == attacker || !(g_entities[victim].r.svFlags & SVF_BOT)
        || !g_entities[attacker].client) return;
    memory = &zeqAIApproachDefense[victim];
    client = g_entities[victim].client;
    if (!client) return;
    opponentSession = g_entities[attacker].client->pers.ascendantAdminSession;
    if (memory->opponent != attacker || memory->opponentSession != opponentSession
        || memory->session != client->pers.ascendantAdminSession
        || memory->spawn != client->ps.persistant[PERS_SPAWN_COUNT]
        || level.time-memory->lastHit > 13500) {
        memset(memory,0,sizeof(*memory));
        memory->opponent = attacker;
        memory->opponentSession = opponentSession;
        memory->session = client->pers.ascendantAdminSession;
        memory->spawn = client->ps.persistant[PERS_SPAWN_COUNT];
    }
    if (!memory->count || level.time-memory->lastHit >= 600) {
        if (memory->count < 4) memory->count++;
        memory->lastHit = level.time;
    }
}

static qboolean ZEQ_AI_RespondToRepeatedLaunch(gentity_t *bot,gentity_t *target,usercmd_t *cmd) {
    zeqAIApproachDefense_t *memory = &zeqAIApproachDefense[bot->s.number];
    playerState_t *ps = &bot->client->ps, *enemy = &target->client->ps;
    vec3_t towardBot;
    float distance;
    if (memory->count < 2 || memory->opponent != target->s.number
        || memory->opponentSession != target->client->pers.ascendantAdminSession
        || memory->session != bot->client->pers.ascendantAdminSession
        || memory->spawn != ps->persistant[PERS_SPAWN_COUNT] || level.time-memory->lastHit > 13500
        || ps->weaponstate != WEAPON_READY || ps->timers[tmFreeze] || ps->timers[tmKnockback]
        || (ps->bitFlags & (isCrashed|isStruggling|isTransforming|usingSoar|usingZanzoken|usingAlter|usingWeapon)))
        return qfalse;
    VectorSubtract(ps->origin,enemy->origin,towardBot);
    distance = VectorNormalize(towardBot);
    if (distance > 320 || (enemy->bitFlags & (isCrashed|usingSoar|usingZanzoken))) return qfalse;
    if (level.time >= memory->maneuverEnd) {
        if (level.time < memory->decisionAt || distance < 1
            || DotProduct(enemy->velocity,towardBot) < 60) return qfalse;
        memory->decisionAt = level.time+1250;
        if (rand()%100 >= 42+memory->count*10) return qfalse;
        memory->side = (rand()%3)-1;
        memory->maneuverEnd = level.time+(memory->side ? 330 : 245);
    }
    cmd->buttons = BUTTON_BLOCK;
    cmd->forwardmove = memory->side ? -28 : 0;
    cmd->rightmove = memory->side*110;
    cmd->upmove = 0;
    return qtrue;
}
