/* Short defensive decisions use visible melee posture and recent pressure.
 * Persist through a few commands so the bot finishes an input before picking
 * another one, and forget the read when the opponent/session changes. */
typedef struct {
	int target, session, spawn, observedUntil, pressure, reactAt, until, next;
	int side;
	qboolean pressuring;
} zeqAITacticalMove_t;
static zeqAITacticalMove_t zeqAITacticalMoves[MAX_CLIENTS];

static qboolean ZEQ_AI_ReactToPressure(gentity_t *bot,gentity_t *target,usercmd_t *cmd) {
	int n=bot-g_entities, t=target-g_entities;
	playerState_t *ps=&bot->client->ps, *opponent=&target->client->ps;
	zeqAITacticalMove_t *move=&zeqAITacticalMoves[n];
	const zeqAIDifficulty_t *difficulty=ZEQ_AI_DifficultyGet(bot);
	int state=opponent->stats[stMeleeState];
	float distance=DistanceSquared(ps->origin,opponent->origin);
	qboolean heavy=state==stMeleeChargingPower || state==stMeleeChargingDown
		|| state==stMeleeDownRelease;
	qboolean pressuring=state==stMeleeStartAttack || state==stMeleeAggressing
		|| state==stMeleeUsingSpeed || state==stMeleeChargingStun;
	if (difficulty->level<ZEQ_AI_DIFFICULTY_HARD
		|| ps->lockedTarget!=t+1 || distance>420.0f*420.0f
		|| ps->weaponstate!=WEAPON_READY || ps->weaponTime>0
		|| ps->timers[tmFreeze]>0 || ps->timers[tmKnockback]>0 || ps->timers[tmImpede]>0
		|| ps->stats[stMeleeState]==stMeleeChargingPower
		|| ps->stats[stMeleeState]==stMeleeChargingStun
		|| BG_ZCounterRole(ps) || BG_DownChargeActive(ps)
		|| (ps->bitFlags & (usingWeapon|usingZanzoken|usingSoar|isPreparing|usingAlter|isStruggling))
		|| !ZEQ_AI_CanPerceiveTarget(bot,target)) return qfalse;
	if (move->target!=t || move->session!=bot->client->pers.enterTime
		|| move->spawn!=ps->persistant[PERS_SPAWN_COUNT]) {
		memset(move,0,sizeof(*move));
		move->target=t;
		move->session=bot->client->pers.enterTime;
		move->spawn=ps->persistant[PERS_SPAWN_COUNT];
	}
	if (level.time>=move->observedUntil) move->pressure=0;
	if (pressuring && (!move->pressuring || level.time>=move->observedUntil)) {
		if (move->pressure<3) move->pressure++;
		move->observedUntil=level.time+2100;
	}
	move->pressuring=pressuring;
	if (level.time>=move->until) {
		if (level.time<move->next || (!heavy && !pressuring)) {
			move->reactAt=0;
			return qfalse;
		}
		if (!heavy && ps->powerups[PW_GUARD_CONTACT]>=0 && move->pressure<2) return qfalse;
		if (!move->reactAt) move->reactAt=level.time+
			(difficulty->level==ZEQ_AI_DIFFICULTY_ELITE ? 85+rand()%80 : 145+rand()%90);
		if (level.time<move->reactAt) return qfalse;
		move->reactAt=0;
		move->until=level.time+250+rand()%200;
		move->next=move->until+300+rand()%300;
		move->side=rand()%2 ? 96 : -96;
	}
	cmd->buttons=0;
	cmd->forwardmove=-127;
	cmd->rightmove=distance>85.0f*85.0f ? move->side : 0;
	cmd->upmove=0;
	return qtrue;
}
