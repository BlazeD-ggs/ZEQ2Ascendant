/* Rhythm belongs to the owner of each live clash projectile. The existing
 * time fields carry the next beat and its tag; generic1 carries HUD flags. */
typedef struct {
    gentity_t *power;
    int center, previousButtons, result, feedbackUntil, lastCommand;
    int botCenter, botPressAt, botButtons;
    float effort;
    qboolean scored, auraArmed;
} ascClashPulse_t;

static ascClashPulse_t ascClashPulses[MAX_CLIENTS];

static int G_ClashAuraCost(const playerState_t *ps) {
    int cost = ps->powerLevel[plMaximum] / (100 / ASC_CLASH_AURA_COST_PERCENT);
    return cost > 0 ? cost : 1;
}

static ascClashPulse_t *G_ClashPulse(gentity_t *owner) {
    ascClashPulse_t *pulse;
    if (!owner || !owner->client || owner->s.number<0 || owner->s.number>=MAX_CLIENTS)
        return NULL;
    pulse = &ascClashPulses[owner->s.number];
    if (!(owner->client->ps.bitFlags & isStruggling) || !pulse->power
        || !pulse->power->inuse || pulse->power->s.time2!=ASC_CLASH_PULSE_TAG
        || pulse->power->s.otherEntityNum2!=owner->s.number+1) return NULL;
    return pulse;
}

static void G_ClashPublish(gentity_t *owner, ascClashPulse_t *pulse) {
    const playerState_t *ps = &owner->client->ps;
    gentity_t *power;
    const gentity_t *lead;
    if (!pulse) return;
    power = pulse->power;
    lead = power->ascClashLead ? power->ascClashLead : power;
    power->s.time = pulse->center;
    /* Tagged projectiles reuse dormant angular timing fields for the HUD. */
    power->s.apos.trTime = lead->struggleEndTime;
    power->s.apos.trDuration = (int)(lead->clashPressure*1000/ASC_CLASH_PRESSURE_MAX);
    power->s.otherEntityNum = lead->strugglingAttack && lead->enemy
        ? lead->enemy->r.ownerNum+1 : 0;
    pulse->power->s.generic1 = level.time<pulse->feedbackUntil ? pulse->result : ASC_CLASH_READY;
    if (pulse->previousButtons & BUTTON_ALT_ATTACK) pulse->power->s.generic1 |= ASC_CLASH_DEFENDING;
    if (ps->powerLevel[plCurrent] - ps->powerLevel[plUseCurrent] > G_ClashAuraCost(ps))
        pulse->power->s.generic1 |= ASC_CLASH_AURA_READY;
    if (pulse->scored) pulse->power->s.generic1 |= ASC_CLASH_COMMITTED;
    if (pulse->auraArmed) pulse->power->s.generic1 |= ASC_CLASH_AURA_ARMED;
    if (pulse->power->ascClashLead) pulse->power->s.generic1 |= ASC_CLASH_SUPPORT;
}

static void G_BeginClashPulse(gentity_t *owner, gentity_t *power) {
    ascClashPulse_t *pulse = &ascClashPulses[owner->s.number];
    memset(pulse,0,sizeof(*pulse));
    pulse->power = power;
    pulse->center = level.time + ASC_CLASH_OPENING_MS;
    pulse->previousButtons = owner->client->pers.cmd.buttons;
    /* Cinematic eyes can leave either fighter's PVS. Publish the shared
     * contact and its beat while this projectile participates. */
    power->clashOwnBroadcast=!(power->r.svFlags&SVF_BROADCAST);
    power->r.svFlags|=SVF_BROADCAST;
    power->s.time2 = ASC_CLASH_PULSE_TAG;
    power->s.otherEntityNum2 = owner->s.number+1;
    G_ClashPublish(owner,pulse);
}

static void G_EndClashPulse(gentity_t *power, gentity_t *owner) {
    if (power->s.time2 != ASC_CLASH_PULSE_TAG) return;
    if (owner && owner->client && owner->s.number>=0 && owner->s.number<MAX_CLIENTS
        && ascClashPulses[owner->s.number].power==power)
        ascClashPulses[owner->s.number].power = NULL;
    if(power->clashOwnBroadcast)power->r.svFlags&=~SVF_BROADCAST;
    power->clashOwnBroadcast=qfalse;
    power->s.time = power->s.time2 = power->s.generic1 = 0;
    power->s.apos.trTime = power->s.apos.trDuration = 0;
    power->s.otherEntityNum = power->s.otherEntityNum2 = 0;
}

static void G_ClashScore(ascClashPulse_t *pulse,int result,float effort) {
    pulse->scored = qtrue;
    pulse->result = result;
    pulse->effort = effort;
    pulse->feedbackUntil = level.time+380;
}

void G_ClashInput(gentity_t *owner,const usercmd_t *cmd) {
    ascClashPulse_t *pulse = G_ClashPulse(owner);
    playerState_t *ps;
    int buttons, pressed, offset, cost;
    float effort;
    if (!pulse || owner->client->pers.connected!=CON_CONNECTED || level.intermissiontime
        || level.intermissionQueued || cmd->serverTime <= pulse->lastCommand) return;
    pulse->lastCommand = cmd->serverTime;
    buttons = cmd->buttons & BUTTON_TALK ? 0 : cmd->buttons;
    pressed = buttons & ~pulse->previousButtons;
    if (pressed & BUTTON_BOOST) pulse->auraArmed = qtrue;
    if (cmd->buttons & BUTTON_TALK) pulse->auraArmed = qfalse;
    pulse->previousButtons = buttons;
    if ((pressed & BUTTON_ATTACK) && !pulse->scored) {
        offset = (int)Com_Clamp(level.time-175,level.time+40,cmd->serverTime)-pulse->center;
        /* Before the marker begins closing, a tap is harmless. Inside that
         * approach the first press commits the beat, including a bad one. */
        if (offset >= -ASC_CLASH_TELEGRAPH_MS && offset <= ASC_CLASH_WINDOW_MS) {
            if (abs(offset)>ASC_CLASH_WINDOW_MS) {
                G_ClashScore(pulse,ASC_CLASH_MISS,-.66f);
            } else {
                qboolean perfect = abs(offset)<=ASC_CLASH_PERFECT_MS;
                ps = &owner->client->ps;
                effort = perfect ? 1.0f : .62f;
                if (buttons & BUTTON_ALT_ATTACK) {
                    G_ClashScore(pulse,perfect?ASC_CLASH_PERFECT:ASC_CLASH_HIT,effort*.55f);
                } else {
                    cost = G_ClashAuraCost(ps);
                    if (pulse->auraArmed
                        && ps->powerLevel[plCurrent]-ps->powerLevel[plUseCurrent]>cost) {
                        ps->powerLevel[plCurrent] -= cost;
                        pulse->auraArmed = qfalse;
                        G_ClashScore(pulse,ASC_CLASH_SURGE,effort+.50f);
                    } else {
                        G_ClashScore(pulse,perfect?ASC_CLASH_PERFECT:ASC_CLASH_HIT,effort);
                    }
                }
            }
        }
    }
    G_ClashPublish(owner,pulse);
}

static float G_ClashEffort(gentity_t *owner) {
    ascClashPulse_t *pulse = G_ClashPulse(owner);
    if (!pulse) return 0;
    /* Keep the old beat briefly for commands already in transit. */
    if (level.time > pulse->center+ASC_CLASH_WINDOW_MS+85) {
        if (!pulse->scored) {
            if (pulse->previousButtons & BUTTON_ALT_ATTACK)
                G_ClashScore(pulse,ASC_CLASH_HELD,0);
            else G_ClashScore(pulse,ASC_CLASH_MISS,-.66f);
        }
        pulse->center += ASC_CLASH_PERIOD_MS;
        pulse->scored = qfalse;
    }
    G_ClashPublish(owner,pulse);
    return pulse->effort;
}

static qboolean G_ClashDefending(gentity_t *owner) {
    ascClashPulse_t *pulse = G_ClashPulse(owner);
    return pulse && (pulse->previousButtons & BUTTON_ALT_ATTACK);
}

qboolean G_ClashBotInput(gentity_t *owner,usercmd_t *cmd) {
    ascClashPulse_t *pulse = G_ClashPulse(owner);
    int difficulty;
    if (!pulse) return qfalse;
    cmd->serverTime = level.time;
    cmd->forwardmove = cmd->rightmove = cmd->upmove = 0;
    cmd->buttons = 0;
    if (pulse->botCenter != pulse->center) {
        difficulty = ZEQ_AI_DifficultyGet(owner)->level;
        pulse->botCenter = pulse->center;
        pulse->botButtons = 0;
        if (rand()%100 < 42+difficulty*15) {
            int spread = 122-difficulty*22;
            pulse->botPressAt = pulse->center+rand()%(2*spread+1)-spread;
            pulse->botButtons = BUTTON_ATTACK;
            if (difficulty >= ZEQ_AI_DIFFICULTY_HARD && rand()%100<24)
                pulse->botButtons |= BUTTON_BOOST;
        } else if (rand()%100 < 62) pulse->botButtons = BUTTON_ALT_ATTACK;
    }
    if (pulse->botButtons == BUTTON_ALT_ATTACK) cmd->buttons = BUTTON_ALT_ATTACK;
    else if (!pulse->scored && level.time>=pulse->botPressAt)
        cmd->buttons = pulse->botButtons;
    return qtrue;
}
