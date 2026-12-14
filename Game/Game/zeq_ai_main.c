#include "g_local.h"
#include "bg_shuttle.h"

/* The immutable map entities vastly outnumber active projectiles on large
 * maps. Share candidates across bots, invalidating on same-tick spawns. */
static int missileSlots[MAX_GENTITIES], missileCount, missileFrame=-1;
void ZEQ_AI_InvalidateMissiles(void) { missileFrame=-1; }

static void ZEQ_AI_IndexMissiles(void) {
    int i;
    if(missileFrame==level.framenum)return;
    missileFrame=level.framenum;
    missileCount=0;
    for(i=MAX_CLIENTS;i<level.num_entities;i++){
        gentity_t *e=&g_entities[i];
        if(e->inuse && (e->s.eType==ET_MISSILE || e->s.eType==ET_EXPLOSION))
            missileSlots[missileCount++]=i;
    }
}

static qboolean ZEQ_AI_ProjectileParry( gentity_t *bot, usercmd_t *cmd, int chance ) {
    static int nextDecision[MAX_CLIENTS];
    int i, index;
    float distance, speed;
    vec3_t toward, velocity, forward;
    trace_t trace;
    gentity_t *missile;
    playerState_t *ps = &bot->client->ps;
    index = ps->clientNum;
    if ( index < 0 || index >= MAX_CLIENTS || level.time < nextDecision[index]
        || ps->timers[tmParryWindow] != 0 || ps->timers[tmParryPose] < 0
        || (ps->pm_flags & PMF_BLOCK_HELD) || ps->weaponstate != WEAPON_READY
        || ps->timers[tmFreeze] || ps->timers[tmKnockback]
        || (ps->bitFlags & (usingMelee | usingAlter | isDead | isUnconcious |
            isCrashed | isStruggling | usingSoar | usingZanzoken)) ) return qfalse;
    AngleVectors(ps->viewangles,forward,NULL,NULL);
    ZEQ_AI_IndexMissiles();
    for ( i=0; i<missileCount; i++ ) {
        missile = &g_entities[missileSlots[i]];
        if ( !missile->inuse || missile->s.eType != ET_MISSILE
            || !missile->isSwattable || missile->guided || missile->strugglingPlayer
            || missile->r.ownerNum == index || missile->s.pos.trType != TR_LINEAR ) continue;
        VectorSubtract(missile->r.currentOrigin,ps->origin,toward);
        distance = VectorNormalize(toward);
        VectorCopy(missile->s.pos.trDelta,velocity);
        speed = VectorNormalize(velocity);
        if ( speed <= 0 || distance > 900 || distance/speed > 0.15f
            || DotProduct(toward,velocity) > -0.85f || DotProduct(toward,forward) < 0.4f ) continue;
        trap_Trace(&trace,ps->origin,NULL,NULL,missile->r.currentOrigin,index,MASK_SHOT);
        if ( trace.fraction < 1 && trace.entityNum != missileSlots[i] ) continue;
        nextDecision[index] = level.time + 700;
        if ( (level.time/71 + index*37)%100 >= chance ) return qfalse;
        cmd->buttons = BUTTON_BLOCK;
        cmd->forwardmove = cmd->rightmove = cmd->upmove = 0;
        return qtrue;
    }
    return qfalse;
}

#include "zeq_ai_main.h"
#include "zeq_ai_follow.h"
#include "zeq_ai_combat.h"
#include "zeq_ai_personality.h"
#include "zeq_ai_difficulty.h"
#include "zeq_ai_memory.h"
#include "zeq_ai_dialogue.h"
#include "zeq_ai_team.h"

#define G_Printf ZEQ_AI_DebugPrintf

#define ZEQ_AI_POST_COMBAT_HEALTH_TARGET 1.00f
#define ZEQ_AI_POST_COMBAT_POWER_TARGET 0.01f
#define ZEQ_AI_POST_COMBAT_FATIGUE_TARGET 1.00f
#define ZEQ_AI_RETALIATION_DURATION 4500

/*
 * En r1536, recuperar vida consume aproximadamente
 * 0,833 puntos de fatiga por cada punto de vida.
 *
 * Se usa 0,86 para cubrir el redondeo del movimiento
 * y se conserva además una reserva del 8%.
 */
#define ZEQ_AI_HEAL_FATIGUE_COST_PER_HEALTH 0.86f
#define ZEQ_AI_HEAL_FATIGUE_RESERVE 0.08f
/*
 * El bot vuelve al combate con el Ki visualmente lleno.
 *
 * No se usa 1.00 porque mantener la carga justo al alcanzar
 * el máximo activa el "break limit" de r1536. Esa mecánica
 * vuelve a gastar fatiga y puede alterar la vida o el máximo.
 */
#define ZEQ_AI_POST_COMBAT_READY_POWER_TARGET 0.99f

/*
 * Después de recargar el Ki, también espera a tener
 * la fatiga completamente recuperada.
 */
#define ZEQ_AI_POST_COMBAT_READY_FATIGUE_MIN 1.00f

/*
 * La recuperación avanza en una sola dirección.
 * Ninguna fase posterior puede volver a bajar el Ki.
 */
typedef enum {
    ZEQ_AI_RECOVERY_IDLE = 0,
    ZEQ_AI_RECOVERY_HEAL,
    ZEQ_AI_RECOVERY_PREPARE_HEAL,
    ZEQ_AI_RECOVERY_LOWER_AFTER_HEAL,
    ZEQ_AI_RECOVERY_REST_AFTER_HEAL,
    ZEQ_AI_RECOVERY_RECHARGE_KI,
    ZEQ_AI_RECOVERY_FINAL_REST
} zeqAIRecoveryPhase_t;
/*
 * Indica qué bots están recuperándose.
 * No utiliza un límite temporal: solamente termina al cumplir
 * los objetivos o cuando alguien ataca al bot.
 */
static qboolean
    zeqAIPostCombatRecoveryActive[MAX_CLIENTS];

/*
 * Estas dos banderas conservan el estado interno de la curación.
 * La fase explícita es la que impide volver hacia atrás.
 */
static qboolean
    zeqAIPostCombatHealingFinished[MAX_CLIENTS];

static qboolean
    zeqAIPostCombatReadyToRecharge[MAX_CLIENTS];

/*
 * Evita iniciar otra recuperación mientras no haya
 * ocurrido un combate nuevo.
 */
static qboolean
    zeqAIPostCombatRecoveryCompleted[MAX_CLIENTS];

/*
 * Indica que el bot ya terminó de recuperar fatiga
 * y ahora puede volver a subir su Ki.
 */
static zeqAIRecoveryPhase_t
    zeqAIPostCombatRecoveryPhase[MAX_CLIENTS];

/* Retirada activa: crea distancia con Espacio y despues reutiliza la
 * recuperacion completa ya existente. */
#include "zeq_ai_retreat_policy.h"
static int zeqAIRetreatEvaluateAt[MAX_CLIENTS];
static int zeqAIRetreatDangerSince[MAX_CLIENTS];
static qboolean zeqAIReviveNeedsRecovery[MAX_CLIENTS];
static zeqAIRetreatChance_t zeqAIRetreatChance[MAX_CLIENTS];
static int zeqAIRetreatLastHealth[MAX_CLIENTS];
static int zeqAIRetreatDamageUntil[MAX_CLIENTS];
static int zeqAIRetreatRecentDamage[MAX_CLIENTS];
static int zeqAIRetreatEmergencyAt[MAX_CLIENTS];
static qboolean zeqAIFleeRecoveryActive[MAX_CLIENTS];
static qboolean zeqAIFleeRecoveryCommanded[MAX_CLIENTS];
static int zeqAIFleeRecoveryThreat[MAX_CLIENTS];
static int zeqAIFleeRecoverySafeSince[MAX_CLIENTS];
static int zeqAIFleeRecoveryStarted[MAX_CLIENTS];
static qboolean zeqAIFleePursuitOpened[MAX_CLIENTS];
static qboolean zeqAIFleeAfterPursuit[MAX_CLIENTS];
static int zeqAIFleeBlinkUntil[MAX_CLIENTS];
static int zeqAIFleeNextBlink[MAX_CLIENTS];
static int zeqAINextAutomaticFleeTime[MAX_CLIENTS];
static int zeqAIFleeBlockedUntil[MAX_CLIENTS];
static qboolean zeqAIFleeMeleeEscapeIssued[MAX_CLIENTS];
static int zeqAISoarPursuitTarget[MAX_CLIENTS];
static qboolean zeqAISoarPursuitSpared[MAX_CLIENTS];
static int zeqAISoarPursuitSpareUntil[MAX_CLIENTS];
/* Una decisión de Zanzoken por lanzamiento; las cargas del jugador siguen
 * siendo la autoridad y se recargan con el sistema normal del motor. */
static int zeqAIStunStartedAt[MAX_CLIENTS];
static qboolean zeqAIStunEscapeDecided[MAX_CLIENTS];

#define ZEQ_AI_FLEE_SAFE_DISTANCE 2600.0f
#define ZEQ_AI_FLEE_RESUME_DISTANCE 1800.0f
#define ZEQ_AI_ESCAPE_SAFE_DISTANCE 6500.0f
#define ZEQ_AI_ESCAPE_COVER_DISTANCE 3800.0f
#define ZEQ_AI_ESCAPE_MIN_TRAVEL_MS 3500
#define ZEQ_AI_FLEE_SAFE_TIME 1200
#define ZEQ_AI_FLEE_MAX_TIME 45000
#define ZEQ_AI_FLEE_RETRY_DELAY 15000
#define ZEQ_AI_CAPTURE_FLEE_COOLDOWN 5000

/*
 * Rival elegido durante la aproximacion previa al lock-on.
 * No se vuelve a calcular por distancia en cada frame.
 */
static int
    zeqAICommittedTargetClient[MAX_CLIENTS];

static qboolean
    zeqAICommittedTargetInitialized[MAX_CLIENTS];

/*
 * Conserva durante unos segundos al último agresor real.
 *
 * Esto evita que el bot ignore a quien lo está golpeando mientras
 * persigue a un rival anterior, pero también impide cambiar de
 * objetivo varias veces por segundo cuando hay una pelea grupal.
 */
static int
    zeqAIRecentAttackerClient[MAX_CLIENTS];

static int
    zeqAIRecentAttackerUntil[MAX_CLIENTS];

static qboolean
    zeqAIRecentAttackerInitialized[MAX_CLIENTS];

/*
 * WAIT conserva la orden social, pero permite una defensa propia
 * temporal si el bot recibe daño real. Fijarlo o apuntarle no basta
 * para abandonar la posición.
 */
static int
    zeqAIWaitDefenseUntil[MAX_CLIENTS];

static int
    zeqAIWaitDefenseAttacker[MAX_CLIENTS];

/*
==================
ZEQ_AI_HoldCurrentView

Conserva exactamente la orientación actual. Un usercmd vacío apunta
a los ángulos cero del mundo, por eso una orden WAIT hacía que el bot
girase aunque no hubiera recibido ninguna orden de mirar.
==================
*/
static void ZEQ_AI_HoldCurrentView(
    gentity_t *bot,
    usercmd_t *cmd
) {
    if ( !bot || !bot->client || !cmd ) {
        return;
    }

    cmd->angles[PITCH] =
        ANGLE2SHORT(
            bot->client->ps.viewangles[PITCH]
        ) - bot->client->ps.delta_angles[PITCH];

    cmd->angles[YAW] =
        ANGLE2SHORT(
            bot->client->ps.viewangles[YAW]
        ) - bot->client->ps.delta_angles[YAW];

    cmd->angles[ROLL] =
        ANGLE2SHORT(
            bot->client->ps.viewangles[ROLL]
        ) - bot->client->ps.delta_angles[ROLL];
}

/* During Zanzoken visual loss, bots keep the combat link but physically sweep
 * their view in yaw and pitch. Their playerstate viewangles are their visual
 * sensor; a separate camera entity would add no useful perception data. */
static qboolean zeqAISightSearchInitialized[MAX_CLIENTS];
static int zeqAISightSearchStarted[MAX_CLIENTS];
static vec3_t zeqAISightSearchBase[MAX_CLIENTS];
#include "bg_sight_search.inc"

static void ZEQ_AI_SearchLostTarget( gentity_t *bot, usercmd_t *cmd, int scanRate ) {
    int clientNum, elapsed, axis;
    vec3_t angles;
    if ( !bot || !bot->client || !cmd ) return;
    clientNum = (int)(bot-g_entities);
    if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) return;
    if ( !zeqAISightSearchInitialized[clientNum] ) {
        VectorCopy(bot->client->ps.viewangles,zeqAISightSearchBase[clientNum]);
        zeqAISightSearchStarted[clientNum] = level.time;
        zeqAISightSearchInitialized[clientNum] = qtrue;
    }
    elapsed = level.time - zeqAISightSearchStarted[clientNum];
    if ( elapsed < 0 ) elapsed = 0;

    if(g_ascendantBattleRoyale.integer || g_ascendantPowerTournament.integer){
        VectorCopy(zeqAISightSearchBase[clientNum],angles);
        angles[YAW]+=36*sin(elapsed*.004f);
        angles[PITCH]+=9*sin(elapsed*.005f);
    }else ASC_BlindSearchAngles(zeqAISightSearchBase[clientNum],elapsed*scanRate,angles);
    for(axis=0;axis<3;axis++) cmd->angles[axis]=ANGLE2SHORT(angles[axis])
        -bot->client->ps.delta_angles[axis];
}


/*
==================
ZEQ_AI_ApplyEliteCombatGuard

Fallback guard for Elite when the selected action leaves the fighter still.
Movement, attacks and explicit evasion own their own inputs.
==================
*/
static void ZEQ_AI_ApplyEliteCombatGuard(
    gentity_t *bot,
    usercmd_t *cmd
) {
    const zeqAIDifficulty_t *difficulty;
    int clientNum;

    if ( !bot || !bot->client || !cmd ) {
        return;
    }

    difficulty = ZEQ_AI_DifficultyGet( bot );

    if (
        difficulty->level
        != ZEQ_AI_DIFFICULTY_ELITE
    ) {
        return;
    }

    clientNum = (int)( bot - g_entities );

    if (
        clientNum < 0
        || clientNum >= MAX_CLIENTS
        || bot->client->ps.weaponstate != WEAPON_READY
        || bot->client->ps.timers[tmKnockback] != 0
        || bot->client->ps.timers[tmFreeze] > 0
        || bot->client->ps.timers[tmTransform] != 0
        || (
            bot->client->ps.bitFlags
            & (
                isStruggling
                | usingZanzoken
                | isPreparing
                | isCrashed
                | isUnconcious
                | isDead
            )
        )
        || (
            cmd->buttons
            & (
                BUTTON_TELEPORT
                | BUTTON_POWERLEVEL
                | BUTTON_ATTACK
                | BUTTON_ALT_ATTACK
            )
        )
        || cmd->forwardmove != 0 || cmd->rightmove != 0
        || bot->client->ps.powerups[PW_GUARD_CONTACT] < 0
    ) {
        return;
    }

    cmd->buttons |= BUTTON_BLOCK;
}

static qboolean ZEQ_AI_TargetUsableForBot(
    gentity_t *bot,
    gentity_t *target
) {
	int botNum;
	int targetNum;
	qboolean scheduledTournamentPair;
	qboolean struggleHumanOpponent;

	botNum = bot ? (int)( bot - g_entities ) : -1;
	targetNum = target ? (int)( target - g_entities ) : -1;
	scheduledTournamentPair =
		g_gametype.integer == GT_TOURNAMENT
		&& ASC_TournamentAllowedClient( botNum )
		&& ASC_TournamentAllowedClient( targetNum );
	struggleHumanOpponent =
		g_gametype.integer == GT_STRUGGLE && !ZEQ_AI_BlackHunter(bot)
		&& target && !( target->r.svFlags & SVF_BOT );

    if (
        !bot
        || !bot->client
        || !target
        || target == bot
        || !target->inuse
        || !target->client
        || target->client->pers.connected
            != CON_CONNECTED
        || target->client->sess.sessionTeam
            == TEAM_SPECTATOR
        || target->client->ps.pm_type
            == PM_DEAD
        || (
            target->client->ps.bitFlags
                & isDead
        )
        || target->client->ps.powerLevel[plHealth]
            <= 0
        || target->client->ps.powerups[PW_STATE]
            == -2
		|| ( ZEQ_AI_AreAllies( bot, target )
			&& !scheduledTournamentPair && !struggleHumanOpponent )
    ) {
        return qfalse;
    }

    return qtrue;
}


/*
==================
ZEQ_AI_FindTeamThreat

Busca un enemigo que ya este enfrentandose a otro miembro del equipo.
Esto permite que un bot en FOLLOW o HELP se incorpore a la pelea de un
companero, en lugar de continuar siguiendo pasivamente al jugador.
==================
*/
#include "g_ai_impact_memory.inc"

static gentity_t *ZEQ_AI_FindTeamThreat(
	gentity_t *bot
) {
	gentity_t *candidate;
	gentity_t *teammate;
	gentity_t *bestTarget;
	vec3_t difference;
	float distanceSquared;
	float bestDistanceSquared;
	int candidateNum;
	int teammateNum;
	qboolean teamEngagement;

	if ( !bot || !bot->client ) {
		return NULL;
	}

	bestTarget = NULL;
	bestDistanceSquared = 999999999.0f;

	for (
		candidateNum = 0;
		candidateNum < level.maxclients;
		candidateNum++
	) {
		candidate = &g_entities[candidateNum];

		if (
			!ZEQ_AI_TargetUsableForBot(
				bot,
				candidate
			)
		) {
			continue;
		}

		teamEngagement = qfalse;

		for (
			teammateNum = 0;
			teammateNum < level.maxclients;
			teammateNum++
		) {
			teammate = &g_entities[teammateNum];

			if (
				teammate == bot
				|| !teammate->inuse
				|| !teammate->client
				|| teammate->client->pers.connected
					!= CON_CONNECTED
				|| teammate->client->sess.sessionTeam
					== TEAM_SPECTATOR
				|| teammate->client->ps.pm_type
					== PM_DEAD
				|| teammate->client->ps.powerLevel[plHealth]
					<= 0
				|| !ZEQ_AI_AreAllies(
					bot,
					teammate
				)
			) {
				continue;
			}

			/*
			 * lockedTarget utiliza clientNum + 1 en r1536. Cualquiera
			 * de las dos direcciones demuestra una pelea activa:
			 * el enemigo fija al aliado o el aliado fija al enemigo.
			 */
			if (
				candidate->client->ps.lockedTarget
					== teammateNum + 1
				|| teammate->client->ps.lockedTarget
					== candidateNum + 1
			) {
				teamEngagement = qtrue;
				break;
			}
		}

		if ( !teamEngagement ) {
			continue;
		}

		VectorSubtract(
			candidate->client->ps.origin,
			bot->client->ps.origin,
			difference
		);

		distanceSquared =
			VectorLengthSquared( difference );

		if (
			!bestTarget
			|| distanceSquared < bestDistanceSquared
		) {
			bestTarget = candidate;
			bestDistanceSquared = distanceSquared;
		}
	}

	return bestTarget;
}

/*
==================
ZEQ_AI_IsActivelyAttackingBot

Comprueba si el candidato está fijando y atacando al bot ahora.
Incluye melee, botones de ataque y las fases activas de técnicas.
==================
*/
static qboolean ZEQ_AI_IsActivelyAttackingBot(
    gentity_t *bot,
    gentity_t *candidate
) {
    int botClientNum;
    int weaponState;

    if (
        !bot
        || !bot->client
        || !candidate
        || !candidate->client
        || !ZEQ_AI_TargetUsableForBot(
            bot,
            candidate
        )
    ) {
        return qfalse;
    }

    botClientNum = (int)( bot - g_entities );

    if (
        botClientNum < 0
        || botClientNum >= MAX_CLIENTS
        || candidate->client->ps.lockedTarget
            != botClientNum + 1
    ) {
        return qfalse;
    }

    if (
        candidate->client->pers.cmd.buttons
            & (
                BUTTON_ATTACK
                | BUTTON_ALT_ATTACK
            )
    ) {
        return qtrue;
    }

    if (
        candidate->client->ps.bitFlags & usingMelee
        || candidate->client->ps.stats[stMeleeState]
    ) {
        return qtrue;
    }

    weaponState =
        candidate->client->ps.weaponstate;

    if (
        weaponState == WEAPON_CHARGING
        || weaponState == WEAPON_ALTCHARGING
        || weaponState == WEAPON_FIRING
        || weaponState == WEAPON_ALTFIRING
        || weaponState == WEAPON_GUIDING
        || weaponState == WEAPON_ALTGUIDING
    ) {
        return qtrue;
    }

    return qfalse;
}


/*
==================
ZEQ_AI_FindActiveAttacker

Prefiere al agresor ya recordado mientras siga atacando. Si dejó
de hacerlo, elige al atacante activo más cercano.
==================
*/
static gentity_t *ZEQ_AI_FindActiveAttacker(
    gentity_t *bot
) {
    gentity_t *candidate;
    gentity_t *bestAttacker;
    vec3_t difference;
    float distanceSquared;
    float bestDistanceSquared;
    int botClientNum;
    int rememberedClientNum;
    int i;

    if ( !bot || !bot->client ) {
        return NULL;
    }

    botClientNum = (int)( bot - g_entities );

    if (
        botClientNum < 0
        || botClientNum >= MAX_CLIENTS
    ) {
        return NULL;
    }

    if (
        zeqAIRecentAttackerInitialized[botClientNum]
    ) {
        rememberedClientNum =
            zeqAIRecentAttackerClient[botClientNum];

        if (
            rememberedClientNum >= 0
            && rememberedClientNum < MAX_CLIENTS
        ) {
            candidate =
                &g_entities[rememberedClientNum];

            if (
                ZEQ_AI_IsActivelyAttackingBot(
                    bot,
                    candidate
                )
            ) {
                return candidate;
            }
        }
    }

    bestAttacker = NULL;
    bestDistanceSquared = 999999999.0f;

    for ( i = 0; i < level.maxclients; i++ ) {
        candidate = &g_entities[i];

        if (
            !ZEQ_AI_IsActivelyAttackingBot(
                bot,
                candidate
            )
        ) {
            continue;
        }

        VectorSubtract(
            candidate->client->ps.origin,
            bot->client->ps.origin,
            difference
        );

        distanceSquared =
            VectorLengthSquared( difference );

        if (
            !bestAttacker
            || distanceSquared
                < bestDistanceSquared
        ) {
            bestAttacker = candidate;
            bestDistanceSquared =
                distanceSquared;
        }
    }

    return bestAttacker;
}


/*
==================
ZEQ_AI_GetReactiveAttacker

Actualiza y devuelve al agresor reciente. Un impacto de energía
tiene prioridad porque r1536 registra directamente a su autor.
Para melee se utiliza el lock-on y el estado ofensivo.
==================
*/
static gentity_t *ZEQ_AI_GetReactiveAttacker(
    gentity_t *bot
) {
    gentity_t *attacker;
    int attackerClientNum;
    int botClientNum;

    if ( !bot || !bot->client ) {
        return NULL;
    }

    botClientNum = (int)( bot - g_entities );

    if (
        botClientNum < 0
        || botClientNum >= MAX_CLIENTS
    ) {
        return NULL;
    }

    if (
        !zeqAIRecentAttackerInitialized[botClientNum]
    ) {
        zeqAIRecentAttackerInitialized[botClientNum] =
            qtrue;

        zeqAIRecentAttackerClient[botClientNum] =
            -1;

        zeqAIRecentAttackerUntil[botClientNum] =
            0;
    }

    attacker = ASC_AIRecentImpact(bot);

    /*
     * Los ataques de energía escriben lasthurt_client cuando
     * producen daño. El contador evita reutilizar un valor viejo.
     */
    if (
        !attacker && bot->client->ps.powerLevel[
            plDamageFromEnergy
        ] > 0
    ) {
        attackerClientNum =
            bot->client->lasthurt_client;

        if (
            attackerClientNum >= 0
            && attackerClientNum < MAX_CLIENTS
            && ZEQ_AI_TargetUsableForBot(
                bot,
                &g_entities[attackerClientNum]
            )
        ) {
            attacker =
                &g_entities[attackerClientNum];
        }
    }

    if ( !attacker ) {
        attacker =
            ZEQ_AI_FindActiveAttacker( bot );
    }

    if ( attacker ) {
        attackerClientNum =
            (int)( attacker - g_entities );

        if (
            zeqAIRecentAttackerClient[botClientNum]
                != attackerClientNum
            || zeqAIRecentAttackerUntil[botClientNum]
                <= level.time
        ) {
            G_Printf(
                "ZEQ AI DEFENSE: bot %d responde al atacante %d\n",
                botClientNum,
                attackerClientNum
            );
        }

        zeqAIRecentAttackerClient[botClientNum] =
            attackerClientNum;

        zeqAIRecentAttackerUntil[botClientNum] =
            level.time
            + ZEQ_AI_RETALIATION_DURATION;
    }

    if (
        zeqAIRecentAttackerUntil[botClientNum]
            <= level.time
    ) {
        zeqAIRecentAttackerClient[botClientNum] =
            -1;

        return NULL;
    }

    attackerClientNum =
        zeqAIRecentAttackerClient[botClientNum];

    if (
        attackerClientNum < 0
        || attackerClientNum >= MAX_CLIENTS
        || !ZEQ_AI_TargetUsableForBot(
            bot,
            &g_entities[attackerClientNum]
        )
    ) {
        zeqAIRecentAttackerClient[botClientNum] =
            -1;

        zeqAIRecentAttackerUntil[botClientNum] =
            0;

        return NULL;
    }

    return &g_entities[attackerClientNum];
}


static void ZEQ_AI_CommitTarget(
    gentity_t *bot,
    gentity_t *target
) {
    int clientNum;

    if (
        !bot
        || !ZEQ_AI_TargetUsableForBot(
            bot,
            target
        )
    ) {
        return;
    }

    clientNum = (int)( bot - g_entities );

    if (
        clientNum < 0
        || clientNum >= MAX_CLIENTS
    ) {
        return;
    }

    zeqAICommittedTargetClient[clientNum] =
        (int)( target - g_entities );

    zeqAICommittedTargetInitialized[clientNum] =
        qtrue;
}


static gentity_t *ZEQ_AI_GetCommittedTarget(
    gentity_t *bot
) {
    gentity_t *target;
    int clientNum;
    int targetClientNum;

    if ( !bot ) {
        return NULL;
    }

    clientNum = (int)( bot - g_entities );

    if (
        clientNum < 0
        || clientNum >= MAX_CLIENTS
        || !zeqAICommittedTargetInitialized[
            clientNum
        ]
    ) {
        return NULL;
    }

    targetClientNum =
        zeqAICommittedTargetClient[clientNum];

    if (
        targetClientNum < 0
        || targetClientNum >= MAX_CLIENTS
    ) {
        zeqAICommittedTargetInitialized[clientNum] =
            qfalse;
        return NULL;
    }

    target = &g_entities[targetClientNum];

    if (
        !ZEQ_AI_TargetUsableForBot(
            bot,
            target
        )
    ) {
        zeqAICommittedTargetInitialized[clientNum] =
            qfalse;
        zeqAICommittedTargetClient[clientNum] = -1;
        return NULL;
    }

	/*
	 * Un compromiso anterior no concede vision omnisciente. Mientras
	 * no exista lock-on, el bot debe volver a localizar al rival por
	 * radar de Ki o verlo directamente a corta distancia.
	 *
	 * Si ya lo tiene fijado, conserva el combate igual que un jugador.
	 */
	if (
		bot->client
		&& bot->client->ps.lockedTarget <= 0
		&& !ZEQ_AI_CanPerceiveTarget(
			bot,
			target
		)
	) {
		zeqAICommittedTargetInitialized[clientNum] =
			qfalse;

		zeqAICommittedTargetClient[clientNum] = -1;
		return NULL;
	}

    return target;
}


static void ZEQ_AI_ClearCommittedTarget(
    gentity_t *bot
) {
    int clientNum;

    if ( !bot ) {
        return;
    }

    clientNum = (int)( bot - g_entities );

    if (
        clientNum < 0
        || clientNum >= MAX_CLIENTS
    ) {
        return;
    }

    zeqAICommittedTargetInitialized[clientNum] =
        qfalse;

    zeqAICommittedTargetClient[clientNum] = -1;
}


static void ZEQ_AI_ClearUnexpectedLock(
    gentity_t *bot,
    gentity_t *lockedTarget
) {
    if ( !bot || !bot->client ) {
        return;
    }

    if ( lockedTarget && lockedTarget->client ) {
        lockedTarget->client->ps.bitFlags &=
            ~isTargeted;
    }

    bot->client->ps.lockedTarget = 0;
    bot->client->ps.lockedPosition = NULL;
    bot->client->ps.lockedPlayer = NULL;
}


#include "zeq_ai_ultimate.inc"

/*
==================
ZEQ_AI_TookDamageFrom

Considera impactos confirmados recientes o agresión real del frame actual. De este modo un jugador
puede fijar o mirar al bot detenido sin reactivar su combate.
==================
*/
static qboolean ZEQ_AI_TookDamageFrom(
    gentity_t *bot,
    gentity_t *attacker
) {
    int attackerClientNum;
	if (attacker && ASC_AIRecentImpact(bot)==attacker) return qtrue;

    if (
        !bot
        || !bot->client
        || !attacker
        || !attacker->client
    ) {
        return qfalse;
    }

    attackerClientNum =
        (int)( attacker - g_entities );

    if (
        attackerClientNum < 0
        || attackerClientNum >= MAX_CLIENTS
        || bot->client->lasthurt_client
            != attackerClientNum
    ) {
        return qfalse;
    }

    if (
        bot->client->damage_blood > 0
        || bot->client->damage_knockback > 0
        || bot->client->ps.powerLevel[plDamageFromMelee] > 0
        || bot->client->ps.powerLevel[
            plDamageFromEnergy
        ] > 0
    ) {
        return qtrue;
    }

    return qfalse;
}

qboolean ZEQ_AI_IsRecovering(
    const gentity_t *bot
) {
    int clientNum;

    if ( !bot ) {
        return qfalse;
    }

    clientNum = (int)( bot - g_entities );

    if (
        clientNum < 0
        || clientNum >= MAX_CLIENTS
    ) {
        return qfalse;
    }

    return zeqAIPostCombatRecoveryActive[clientNum];
}

void ZEQ_AI_ResetForSpawn(
    gentity_t *bot
) {
    int clientNum;

    if ( !bot || !bot->client ) {
        return;
    }

    clientNum = (int)( bot - g_entities );

    if (
        clientNum < 0
        || clientNum >= MAX_CLIENTS
    ) {
        return;
    }

    /*
     * ClientSpawn llena vida, fatiga y Ki. No se debe heredar
     * una recuperación que pertenecía a la vida anterior.
     */
    bot->client->pers.ascBotComboNext=0;
    bot->client->pers.aiKickUntil=bot->client->pers.aiSoarKickUntil=0;
    zeqAIStunStartedAt[clientNum] = 0;
    memset(&ascAIImpacts[clientNum],0,sizeof(ascAIImpacts[clientNum]));
    zeqAIStunEscapeDecided[clientNum] = qfalse;
    zeqAIPostCombatRecoveryActive[clientNum] =
        qfalse;

    zeqAIPostCombatHealingFinished[clientNum] =
        qfalse;

    zeqAIPostCombatReadyToRecharge[clientNum] =
        qfalse;

    zeqAIPostCombatRecoveryCompleted[clientNum] =
        qtrue;

    zeqAIPostCombatRecoveryPhase[clientNum] =
        ZEQ_AI_RECOVERY_IDLE;

	zeqAIFleeRecoveryActive[clientNum] = qfalse;
	zeqAIRetreatEvaluateAt[clientNum]=0;
	zeqAIRetreatDangerSince[clientNum]=0;
	zeqAIReviveNeedsRecovery[clientNum]=qfalse;
	memset(&zeqAIRetreatChance[clientNum],0,sizeof(zeqAIRetreatChance[clientNum]));
	zeqAIRetreatLastHealth[clientNum]=0;
	zeqAIRetreatDamageUntil[clientNum]=0;
	zeqAIRetreatRecentDamage[clientNum]=0;
	zeqAIRetreatEmergencyAt[clientNum]=0;
	zeqAIFleeRecoveryCommanded[clientNum] = qfalse;
	zeqAIFleeRecoveryThreat[clientNum] = -1;
	zeqAIFleeRecoverySafeSince[clientNum] = 0;
	zeqAIFleeRecoveryStarted[clientNum] = 0;
	zeqAIFleeMeleeEscapeIssued[clientNum] = qfalse;
	zeqAINextAutomaticFleeTime[clientNum] =
		level.time + 3000;
	zeqAIFleeBlockedUntil[clientNum] = 0;
	zeqAISoarPursuitTarget[clientNum] = -1;
	zeqAISoarPursuitSpared[clientNum] = qfalse;
	zeqAISoarPursuitSpareUntil[clientNum] = 0;
}


static int huntRecoveryStart[MAX_CLIENTS];
static qboolean ZEQ_AI_NeedsPostCombatRecovery(
    gentity_t *bot
) {
    int maximumPower;
    float healthRatio;
    float currentPowerRatio;
    float fatigueRatio;

    if ( !bot || !bot->client ) {
        return qfalse;
    }

    maximumPower =
        bot->client->ps.powerLevel[plMaximum];

    if ( maximumPower <= 0 ) {
        return qfalse;
    }

    healthRatio =
        (float)bot->client->ps.powerLevel[plHealth]
        / (float)maximumPower;

    fatigueRatio =
        (float)bot->client->ps.powerLevel[plFatigue]
        / (float)maximumPower;

    currentPowerRatio =
        (float)bot->client->ps.powerLevel[plCurrent]
        / (float)maximumPower;

    if(ZEQ_AI_ActiveHunter(bot))
        return (healthRatio<.80f && bot->client->ps.powerLevel[plHealthPool]>0)
            || fatigueRatio<.36f || currentPowerRatio<.50f;

    /*
     * Necesita recuperación si:
     *
     * - tiene vida recuperable y está por debajo del 100%;
     * - su fatiga está por debajo del 100%;
     * - o su Ki está por debajo del 100%.
     */
    if (
        (
            bot->client->ps.powerLevel[plHealthPool] > 0
            && healthRatio
                < ZEQ_AI_POST_COMBAT_HEALTH_TARGET
        )
        || fatigueRatio
            < ZEQ_AI_POST_COMBAT_FATIGUE_TARGET
        || currentPowerRatio
            < ZEQ_AI_POST_COMBAT_READY_POWER_TARGET
    ) {
        return qtrue;
    }

    return qfalse;
}


static void ZEQ_AI_StartPostCombatRecovery(
    gentity_t *bot
) {
    int clientNum;

    if ( !bot || !bot->client ) {
        return;
    }

    clientNum = (int)( bot - g_entities );

    if (
        clientNum < 0
        || clientNum >= MAX_CLIENTS
        || zeqAIPostCombatRecoveryActive[clientNum]
		|| zeqAIPostCombatRecoveryCompleted[clientNum]
        || !ZEQ_AI_NeedsPostCombatRecovery( bot )
    ) {
        return;
    }

    huntRecoveryStart[clientNum]=level.time;
    zeqAIPostCombatRecoveryActive[clientNum] =
        qtrue;

    zeqAIPostCombatRecoveryPhase[clientNum] =
        ZEQ_AI_RECOVERY_HEAL;

    zeqAIPostCombatReadyToRecharge[clientNum] =
        qfalse;

    zeqAIPostCombatHealingFinished[clientNum] =
        qfalse;

	G_Printf(
		"ZEQ AI RECOVERY: bot %d inicia recuperacion\n",
		clientNum
	);

}

/*==================
ZEQ_AI_GetLockedTarget

Devuelve el objetivo actualmente fijado.
Si el fijado dejó de ser válido, lo limpia.
==================
*/
static gentity_t *ZEQ_AI_GetLockedTarget(
    gentity_t *bot
) {
    int targetClientNum;
    gentity_t *target;

    if (
        !bot
        || !bot->client
        || bot->client->ps.lockedTarget <= 0
    ) {
        return NULL;
    }

    /*
     * lockedTarget almacena clientNum + 1.
     */
    targetClientNum =
        bot->client->ps.lockedTarget - 1;

    if (
        targetClientNum < 0
        || targetClientNum >= MAX_CLIENTS
    ) {
        bot->client->ps.lockedTarget = 0;
        bot->client->ps.lockedPosition = NULL;
        bot->client->ps.lockedPlayer = NULL;
        return NULL;
    }

    target = &g_entities[targetClientNum];

    /*
     * Una transformacion rompe el fijado, pero no significa que el
     * combate haya terminado. Conservar el objetivo comprometido
     * permite que el bot vuelva a buscarlo cuando acabe la animacion,
     * sin iniciar por error la recuperacion postcombate.
     */
    if (
        target->client
        && (
            target->client->ps.timers[tmTransform] != 0
            || (
                target->client->ps.bitFlags
                    & isTransforming
            )
        )
    ) {
        target->client->ps.bitFlags &=
            ~isTargeted;

        bot->client->ps.lockedTarget = 0;
        bot->client->ps.lockedPosition = NULL;
        bot->client->ps.lockedPlayer = NULL;

        return NULL;
    }


    if (
	!target->inuse
	|| !target->client
	|| target->client->pers.connected
		!= CON_CONNECTED
	|| target->client->sess.sessionTeam
		== TEAM_SPECTATOR
	|| target->client->ps.pm_type
		== PM_DEAD
	|| (
		target->client->ps.bitFlags
			& isDead
	)
	|| target->client->ps.powerLevel[plHealth] <= 0
	|| target->client->ps.powerups[PW_STATE] == -2
	|| ZEQ_AI_AreAllies( bot, target )
) {
	/*
	 * El antiguo rival deja de estar marcado.
	 */
	if ( target->client ) {
		target->client->ps.bitFlags &=
			~isTargeted;
	}

	/*
 * Si el bot necesita vida o fatiga, inicia
 * la recuperación automáticamente.
 */

	ZEQ_AI_StartPostCombatRecovery( bot );

	bot->client->ps.lockedTarget = 0;
	bot->client->ps.lockedPosition = NULL;
	bot->client->ps.lockedPlayer = NULL;

	return NULL;
}

/*
 * El objetivo sigue siendo valido.
 */
return target;
}

/*
==================
ZEQ_AI_RunPostCombatRecovery

Recupera vida despues de derrotar al rival.
Devuelve qtrue mientras controla el usercmd.
==================
*/
static qboolean ZEQ_AI_RunPostCombatRecovery(
    gentity_t *bot,
    usercmd_t *cmd
) {
    gentity_t *other;
    int maximumPower;
    int clientNum;
    int i;
    int recoverableHealthAmount;
    int requiredHealingFatigue;
    int healingFatigueReserve;
    float healthRatio;
    float currentPowerRatio;
    float fatigueRatio;
    qboolean hasRecoverableHealth;

    if ( !bot || !bot->client || !cmd ) {
        return qfalse;
    }

    clientNum = (int)( bot - g_entities );

    if (
        clientNum < 0
        || clientNum >= MAX_CLIENTS
    ) {
        return qfalse;
    }

    if (
        !zeqAIPostCombatRecoveryActive[clientNum]
    ) {
        return qfalse;
    }

    maximumPower =
        bot->client->ps.powerLevel[plMaximum];

    if ( maximumPower <= 0 ) {
        zeqAIPostCombatRecoveryActive[clientNum] =
            qfalse;

        zeqAIPostCombatRecoveryPhase[clientNum] =
            ZEQ_AI_RECOVERY_IDLE;

        return qfalse;
    }

    healthRatio =
        (float)bot->client->ps.powerLevel[plHealth]
        / (float)maximumPower;

    currentPowerRatio =
        (float)bot->client->ps.powerLevel[plCurrent]
        / (float)maximumPower;

    fatigueRatio =
        (float)bot->client->ps.powerLevel[plFatigue]
        / (float)maximumPower;

    if(ZEQ_AI_ActiveHunter(bot)){
        int elapsed=level.time-huntRecoveryStart[clientNum];
        if(elapsed>=3500)zeqAIPostCombatRecoveryPhase[clientNum]=ZEQ_AI_RECOVERY_RECHARGE_KI;
        if(elapsed>=7000 || (elapsed>=1200 && fatigueRatio>=.65f && currentPowerRatio>=.80f
            && (healthRatio>=.80f || !bot->client->ps.powerLevel[plHealthPool]))){
            zeqAIPostCombatRecoveryActive[clientNum]=qfalse;
            zeqAIPostCombatRecoveryCompleted[clientNum]=qtrue;
            zeqAIPostCombatRecoveryPhase[clientNum]=ZEQ_AI_RECOVERY_IDLE;
            return qfalse;
        }
    }

    /*
     * Protección adicional contra estados heredados o desfasados.
     * Si ya está completamente preparado, cancelar la recuperación
     * sin bajar el Ki ni ejecutar ninguna fase.
     */
    if (
        healthRatio
            >= ZEQ_AI_POST_COMBAT_HEALTH_TARGET
        && currentPowerRatio
            >= ZEQ_AI_POST_COMBAT_READY_POWER_TARGET
        && fatigueRatio
            >= ZEQ_AI_POST_COMBAT_READY_FATIGUE_MIN
    ) {
        zeqAIPostCombatRecoveryActive[clientNum] =
            qfalse;

        zeqAIPostCombatHealingFinished[clientNum] =
            qfalse;

        zeqAIPostCombatReadyToRecharge[clientNum] =
            qfalse;

        zeqAIPostCombatRecoveryCompleted[clientNum] =
            qtrue;

        zeqAIPostCombatRecoveryPhase[clientNum] =
            ZEQ_AI_RECOVERY_IDLE;

        return qfalse;
    }

    /*
     * Solo intentará curarse si todavía tiene vida recuperable
     * y su vida real permanece por debajo del 100%.
     */
    hasRecoverableHealth =
        bot->client->ps.powerLevel[plHealthPool] > 0
        && healthRatio
            < ZEQ_AI_POST_COMBAT_HEALTH_TARGET;

    /*
     * Calcular cuánta vida puede recuperar realmente.
     *
     * Nunca será superior a:
     *
     * - la vida que falta;
     * - o el contenido de plHealthPool.
     */
    recoverableHealthAmount =
        maximumPower
        - bot->client->ps.powerLevel[plHealth];

    if (
        recoverableHealthAmount
            > bot->client->ps.powerLevel[plHealthPool]
    ) {
        recoverableHealthAmount =
            bot->client->ps.powerLevel[plHealthPool];
    }

    if ( recoverableHealthAmount < 0 ) {
        recoverableHealthAmount = 0;
    }

    requiredHealingFatigue =
        (int)(
            (float)recoverableHealthAmount
            * ZEQ_AI_HEAL_FATIGUE_COST_PER_HEALTH
        );

    healingFatigueReserve =
        (int)(
            (float)maximumPower
            * ZEQ_AI_HEAL_FATIGUE_RESERVE
        );

    /*
     * Si alcanzó el 100% o agotó la vida recuperable,
     * terminar definitivamente la fase de curación.
     *
     * ReadyToRecharge vuelve a false para obligar al bot a:
     *
     * 1. bajar el Ki;
     * 2. recuperar toda la fatiga;
     * 3. y recién entonces efectuar la recarga final.
     */
    if (
        !hasRecoverableHealth
        && !zeqAIPostCombatHealingFinished[clientNum]
    ) {
        if (
            healthRatio
                < ZEQ_AI_POST_COMBAT_HEALTH_TARGET
            && bot->client->ps.powerLevel[plHealthPool]
                <= 0
        ) {
            G_Printf(
                "ZEQ AI RECOVERY: bot %d agoto la vida recuperable en %d/%d\n",
                clientNum,
                bot->client->ps.powerLevel[plHealth],
                maximumPower
            );
        }

        zeqAIPostCombatHealingFinished[clientNum] =
            qtrue;

        zeqAIPostCombatReadyToRecharge[clientNum] =
            qfalse;

        /*
         * Desde aquí la secuencia solamente puede avanzar:
         * bajar Ki -> descansar -> recargar -> finalizar.
         */
        zeqAIPostCombatRecoveryPhase[clientNum] =
            ZEQ_AI_RECOVERY_LOWER_AFTER_HEAL;
    }
    /*
     * Finalizar cuando:
     *
     * - ya alcanzó toda la vida posible;
     * - tiene el Ki al 100%;
     * - y tiene la fatiga al 100%.
     */
	if (
		!hasRecoverableHealth
		&& zeqAIPostCombatHealingFinished[clientNum]
		&& zeqAIPostCombatReadyToRecharge[clientNum]
        && zeqAIPostCombatRecoveryPhase[clientNum]
            == ZEQ_AI_RECOVERY_FINAL_REST
		&& currentPowerRatio
			>= ZEQ_AI_POST_COMBAT_READY_POWER_TARGET
		&& fatigueRatio
			>= ZEQ_AI_POST_COMBAT_READY_FATIGUE_MIN
	) {
        zeqAIPostCombatRecoveryActive[clientNum] =
            qfalse;

		zeqAIPostCombatReadyToRecharge[clientNum] =
    		qfalse;

		zeqAIPostCombatHealingFinished[clientNum] =
    		qfalse;

		zeqAIPostCombatRecoveryCompleted[clientNum] =
			qtrue;

        zeqAIPostCombatRecoveryPhase[clientNum] =
            ZEQ_AI_RECOVERY_IDLE;
   		

        G_Printf(
            "ZEQ AI RECOVERY: bot %d esta listo, vida %d/%d, fatiga %d/%d, Ki %d/%d\n",
            clientNum,
            bot->client->ps.powerLevel[plHealth],
            maximumPower,
            bot->client->ps.powerLevel[plFatigue],
            maximumPower,
            bot->client->ps.powerLevel[plCurrent],
            maximumPower
        );

        return qfalse;
    }

    /*
     * Si otro jugador fija al bot, abandonar el descanso
     * y responder al ataque.
     */
    for ( i = 0; i < level.maxclients; i++ ) {
        if ( i == clientNum ) {
            continue;
        }

        other = &g_entities[i];

        if (
            !other->inuse
            || !other->client
            || other->client->pers.connected
                != CON_CONNECTED
            || other->client->sess.sessionTeam
                == TEAM_SPECTATOR
            || other->client->ps.pm_type
                == PM_DEAD
            || (
                other->client->ps.bitFlags
                & isDead
            )
            || other->client->ps.powerLevel[plHealth]
                <= 0
        ) {
            continue;
        }

		if (
			other->client->ps.lockedTarget
				== clientNum + 1
			&& !ZEQ_AI_AreAllies(bot,other)
			&& (!zeqAIReviveNeedsRecovery[clientNum] || Distance(bot->client->ps.origin,other->client->ps.origin)<1200)
		) {
            zeqAIPostCombatRecoveryActive[clientNum] =
                qfalse;

            zeqAIPostCombatReadyToRecharge[clientNum] =
                qfalse;

            zeqAIPostCombatHealingFinished[clientNum] =
                qfalse;

            zeqAIPostCombatRecoveryCompleted[clientNum] =
                qfalse;

            zeqAIPostCombatRecoveryPhase[clientNum] =
                ZEQ_AI_RECOVERY_IDLE;

            G_Printf(
                "ZEQ AI RECOVERY: bot %d interrumpe el descanso para defenderse\n",
                clientNum
            );

            return qfalse;
        }
    }

    ZEQ_AI_CombatReset( bot );
    ZEQ_AI_MemoryClear( bot );

    /*
     * Permanecer quieto durante todas las fases.
     */
    cmd->forwardmove = 0;
    cmd->rightmove = 0;
    cmd->upmove = 0;

    /*
     * ============================================================
     * CURACIÓN COMPLETA
     *
     * Mientras exista vida recuperable y haya suficiente
     * fatiga, mantener la recarga hasta:
     *
     * - alcanzar el 100% de vida;
     * - o agotar plHealthPool.
     *
     * Si la fatiga actual no alcanza para completar la curación
     * de forma segura, pasa primero por el bloque de descanso.
     * ============================================================
     */
    if (
        zeqAIPostCombatRecoveryPhase[clientNum]
            == ZEQ_AI_RECOVERY_HEAL
        &&
        !zeqAIPostCombatHealingFinished[clientNum]
        && hasRecoverableHealth
        && bot->client->ps.powerLevel[plFatigue]
            >= (
                requiredHealingFatigue
                + healingFatigueReserve
            )
    ) {
        cmd->rightmove = 127;
        cmd->buttons |= BUTTON_POWERLEVEL;
        cmd->buttons |= BUTTON_BLOCK;

        return qtrue;
    }

    /*
     * La vida sigue incompleta, pero no existe suficiente
     * fatiga para curarla sin dañarse.
     *
     * Mantener ReadyToRecharge en false hace que el bot:
     *
     * 1. baje su Ki;
     * 2. recupere toda la fatiga;
     * 3. y regrese después a la curación.
     */
    if (
        zeqAIPostCombatRecoveryPhase[clientNum]
            == ZEQ_AI_RECOVERY_HEAL
        &&
        !zeqAIPostCombatHealingFinished[clientNum]
        && hasRecoverableHealth
    ) {
        zeqAIPostCombatReadyToRecharge[clientNum] =
            qfalse;

        zeqAIPostCombatRecoveryPhase[clientNum] =
            ZEQ_AI_RECOVERY_PREPARE_HEAL;
    }

    /*
 * ============================================================
 * PREPARAR LA RECUPERACIÓN DE FATIGA
 *
 * Mientras todavía no haya terminado de descansar:
 *
 * 1. bajar Ki aproximadamente al 1%;
 * 2. permanecer quieto y bloqueando;
 * 3. esperar hasta alcanzar 100% de fatiga.
 * ============================================================
 */
if (
    zeqAIPostCombatRecoveryPhase[clientNum]
        == ZEQ_AI_RECOVERY_PREPARE_HEAL
    || zeqAIPostCombatRecoveryPhase[clientNum]
        == ZEQ_AI_RECOVERY_LOWER_AFTER_HEAL
) {
    /*
     * Primero bajar el Ki.
     */
    if (
        currentPowerRatio
            > ZEQ_AI_POST_COMBAT_POWER_TARGET
    ) {
        cmd->rightmove = -127;
        cmd->buttons |= BUTTON_POWERLEVEL;
        cmd->buttons |= BUTTON_BLOCK;

        return qtrue;
    }

    /*
     * Descanso aéreo equivalente a F + C.
     *
     * Una vez que el Ki ya está bajo, si el bot continúa volando
     * y no está sobre el suelo, pulsar POWERLEVEL + descenso
     * durante un solo frame. bg_pmove.c ejecutará PM_StopFlight()
     * y el bot comenzará a caer.
     *
     * En los frames posteriores usingFlight ya estará apagado:
     * el bot no volverá a pulsar C, permanecerá quieto, bloqueará
     * y aprovechará la recuperación acelerada durante la caída.
     */
    if (
        ( bot->client->ps.bitFlags & usingFlight )
        && !( bot->client->ps.bitFlags & atopGround )
    ) {
        cmd->upmove = -127;
        cmd->buttons |= BUTTON_POWERLEVEL;
        cmd->buttons |= BUTTON_BLOCK;

        G_Printf(
            "ZEQ AI RECOVERY: bot %d desactiva el vuelo para descansar durante la caida\n",
            clientNum
        );

        return qtrue;
    }

    /*
     * Ya tiene el Ki bajo. Permanecer quieto y bloqueando
     * hasta recuperar toda la fatiga.
     */
    if (
        fatigueRatio
            < ZEQ_AI_POST_COMBAT_FATIGUE_TARGET
    ) {
        cmd->buttons |= BUTTON_BLOCK;

        return qtrue;
    }

    /*
     * La fatiga ya está completa. Si todavía queda vida por
     * recuperar, no comenzar la recarga final de Ki.
     *
     * El siguiente frame regresará a CURACIÓN COMPLETA, ahora
     * con suficiente reserva para terminarla sin perder vida.
     */
    if (
        zeqAIPostCombatRecoveryPhase[clientNum]
            == ZEQ_AI_RECOVERY_PREPARE_HEAL
        &&
        !zeqAIPostCombatHealingFinished[clientNum]
        && hasRecoverableHealth
    ) {
        cmd->buttons |= BUTTON_BLOCK;

        zeqAIPostCombatRecoveryPhase[clientNum] =
            ZEQ_AI_RECOVERY_HEAL;

        G_Printf(
            "ZEQ AI RECOVERY: bot %d ya tiene fatiga suficiente y comienza a curarse\n",
            clientNum
        );

        return qtrue;
    }

    /*
     * Fatiga recuperada: pasar a la recarga final de Ki.
     */
    zeqAIPostCombatReadyToRecharge[clientNum] =
        qtrue;

    zeqAIPostCombatRecoveryPhase[clientNum] =
        ZEQ_AI_RECOVERY_RECHARGE_KI;

    G_Printf(
        "ZEQ AI RECOVERY: bot %d recupero fatiga y comienza a recargar Ki\n",
        clientNum
    );
}

/*
 * ============================================================
 * RECARGA FINAL DE KI
 *
 * El bot ya descansó. Ahora eleva su Ki hasta el 100%.
 * ============================================================
 */

/*
 * Recargar Ki hasta el 100%.
 */
if (
    zeqAIPostCombatRecoveryPhase[clientNum]
        == ZEQ_AI_RECOVERY_RECHARGE_KI
    &&
    currentPowerRatio
        < ZEQ_AI_POST_COMBAT_READY_POWER_TARGET
) {
    cmd->rightmove = 127;
    cmd->buttons |= BUTTON_POWERLEVEL;
    cmd->buttons |= BUTTON_BLOCK;

    return qtrue;
}

/*
 * El Ki llegó al objetivo. A partir de aquí ya no se permite
 * volver a bajarlo, aunque algún valor cambie en el último tick.
 */
if (
    zeqAIPostCombatRecoveryPhase[clientNum]
        == ZEQ_AI_RECOVERY_RECHARGE_KI
) {
    zeqAIPostCombatRecoveryPhase[clientNum] =
        ZEQ_AI_RECOVERY_FINAL_REST;
}

/*
 * El Ki ya está al máximo. Si el último instante de recarga
 * consumió algo de fatiga, permanecer quieto y bloqueando hasta
 * volver al 100%. No regresar a la fase de bajar Ki.
 */
if (
    fatigueRatio
        < ZEQ_AI_POST_COMBAT_READY_FATIGUE_MIN
) {
    cmd->buttons |= BUTTON_BLOCK;

    return qtrue;
}

cmd->buttons |= BUTTON_BLOCK;

return qtrue;
}

/*
==================
ZEQ_AI_OnSoarCaptured

La captura cancela por completo la retirada y abre una ventana obligatoria
de combate. Se vuelve a llamar al conectar el golpe para que los cinco
segundos comiencen desde el final real de la persecucion.
==================
*/
void ZEQ_AI_OnSoarCaptured( gentity_t *bot ) {
	int clientNum;

	if ( !bot || !bot->client ) return;
	clientNum = (int)( bot - g_entities );
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) return;

	zeqAIFleeBlockedUntil[clientNum] =
		level.time + ZEQ_AI_CAPTURE_FLEE_COOLDOWN;
	zeqAINextAutomaticFleeTime[clientNum] =
		zeqAIFleeBlockedUntil[clientNum];
	zeqAIFleeRecoveryActive[clientNum] = qfalse;
	zeqAIFleeRecoveryCommanded[clientNum] = qfalse;
	zeqAIFleeRecoveryThreat[clientNum] = -1;
	zeqAIFleeRecoverySafeSince[clientNum] = 0;
	zeqAIFleeRecoveryStarted[clientNum] = 0;
	zeqAIFleeMeleeEscapeIssued[clientNum] = qfalse;

	zeqAIPostCombatRecoveryActive[clientNum] = qfalse;
	zeqAIPostCombatHealingFinished[clientNum] = qfalse;
	zeqAIPostCombatReadyToRecharge[clientNum] = qfalse;
	zeqAIPostCombatRecoveryCompleted[clientNum] = qfalse;
	zeqAIPostCombatRecoveryPhase[clientNum] = ZEQ_AI_RECOVERY_IDLE;

	if ( ZEQ_AI_DialogueGetOrder( bot, NULL )
		== ZEQ_AI_DIALOGUE_ORDER_FLEE_RECOVER ) {
		ZEQ_AI_DialogueClearOrder( bot );
	}
}

/*
==================
ZEQ_AI_StartFleeRecovery

Inicia una retirada sin convertirla en teletransporte artificial. El bot
debe generar cada entrada de movimiento mediante su usercmd normal.
==================
*/
static void ZEQ_AI_StartFleeRecovery(
	gentity_t *bot,
	gentity_t *threat,
	qboolean commanded
) {
	int clientNum;
	int threatNum;

	if ( !bot || !bot->client || ASC_TournamentEnabled() || g_ascendantPowerTournament.integer ) {
		return;
	}

	clientNum = (int)( bot - g_entities );
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
		return;
	}
	if ( level.time < zeqAIFleeBlockedUntil[clientNum] ) {
		if ( ZEQ_AI_DialogueGetOrder( bot, NULL )
			== ZEQ_AI_DIALOGUE_ORDER_FLEE_RECOVER ) {
			ZEQ_AI_DialogueClearOrder( bot );
		}
		return;
	}

	threatNum = threat ? (int)( threat - g_entities ) : -1;
	if ( threatNum < 0 || threatNum >= MAX_CLIENTS ) {
		threatNum = -1;
	}

	zeqAIFleeRecoveryActive[clientNum] = qtrue;
	zeqAIFleeRecoveryCommanded[clientNum] = commanded;
	zeqAIFleeRecoveryThreat[clientNum] = threatNum;
	zeqAIFleeRecoverySafeSince[clientNum] = 0;
	zeqAIFleeRecoveryStarted[clientNum] = level.time;
	zeqAIFleePursuitOpened[clientNum]=qfalse;
	zeqAIFleeAfterPursuit[clientNum]=qfalse;
	zeqAIFleeBlinkUntil[clientNum]=zeqAIFleeNextBlink[clientNum]=0;
	zeqAIFleeMeleeEscapeIssued[clientNum] = qfalse;

	zeqAIPostCombatRecoveryActive[clientNum] = qfalse;
	zeqAIPostCombatRecoveryCompleted[clientNum] = qfalse;
	zeqAIPostCombatHealingFinished[clientNum] = qfalse;
	zeqAIPostCombatReadyToRecharge[clientNum] = qfalse;
	zeqAIPostCombatRecoveryPhase[clientNum] =
		ZEQ_AI_RECOVERY_IDLE;

	G_Printf(
		"ZEQ AI FLEE: bot %d se retira del cliente %d para recuperarse\n",
		clientNum,
		threatNum
	);
}

qboolean ZEQ_AI_IsFleeing( const gentity_t *bot ) {
	int clientNum;
	if ( !bot || !bot->client || !( bot->r.svFlags & SVF_BOT ) ) return qfalse;
	clientNum = (int)( bot - g_entities );
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) return qfalse;
	return zeqAIFleeRecoveryActive[clientNum];
}

/* Keep an escaped bot moving before the ordinary safe-distance recovery. */
void ZEQ_AI_OnSoarPursuitExpired( gentity_t *bot, gentity_t *pursuer ) {
	int n;
	if (!bot || !bot->client || !(bot->r.svFlags & SVF_BOT)) return;
	n=bot-g_entities;
	if (!ZEQ_AI_TargetUsableForBot(bot,pursuer)) pursuer=NULL;
	zeqAIFleeBlockedUntil[n]=0;
	ZEQ_AI_StartFleeRecovery(bot,pursuer,qfalse);
	zeqAIFleePursuitOpened[n]=qtrue;
	zeqAIFleeAfterPursuit[n]=qtrue;
	ZEQ_AI_ClearUnexpectedLock(bot,pursuer);
	bot->client->ps.timers[tmLockSightLoss]=0;
}


/*
==================
ZEQ_AI_RunFleeRecovery

Primero mantiene Espacio en direccion opuesta al perseguidor. Al conservar
una distancia segura durante un instante, se detiene y ejecuta la misma
curacion, descanso y recarga que usa despues de un combate.
==================
*/
#include "g_flee_route.inc"

static void ZEQ_AI_TryTacticalRetreat(gentity_t *bot, gentity_t *threat,
	const zeqAIPersonality_t *personality, const zeqAIDifficulty_t *difficulty) {
	gentity_t *candidate;
	int clientNum,i,health,maximum,aggressors,reason,delay;
	float healthRatio,fatigueRatio,powerRatio,distanceSquared;
	vec3_t delta;
	clientNum=(int)(bot-g_entities);
	if (level.time<zeqAIRetreatEvaluateAt[clientNum]) return;
	zeqAIRetreatEvaluateAt[clientNum]=level.time+150;
	health=bot->client->ps.powerLevel[plHealth];
	maximum=bot->client->ps.powerLevel[plMaximum];
	if (level.time>zeqAIRetreatDamageUntil[clientNum]) zeqAIRetreatRecentDamage[clientNum]=0;
	if (zeqAIRetreatLastHealth[clientNum]>health && health>0) {
		if (!zeqAIRetreatRecentDamage[clientNum]) zeqAIRetreatDamageUntil[clientNum]=level.time+2000;
		zeqAIRetreatRecentDamage[clientNum]+=zeqAIRetreatLastHealth[clientNum]-health;
	}
	zeqAIRetreatLastHealth[clientNum]=health;
	if (maximum<=0 || health<=0 || bot->client->ps.stats[stSoarRecovery]>0
		|| level.time<zeqAIFleeBlockedUntil[clientNum]
		|| !(bot->client->ps.states & canFly)
		|| (bot->client->ps.bitFlags & (isDead|isUnconcious|isCrashed
			|usingZanzoken|usingWeapon|isStruggling|isTransforming))) {
		zeqAIRetreatDangerSince[clientNum]=0;return;
	}
	aggressors=0;powerRatio=0;
	if (threat && threat->inuse && threat->client
		&& threat->client->pers.connected==CON_CONNECTED
		&& threat->client->sess.sessionTeam!=TEAM_SPECTATOR
		&& !(threat->client->ps.bitFlags & (isDead|isUnconcious|isCrashed))
		&& !ZEQ_AI_AreAllies(bot,threat)
		&& ZEQ_AI_CanPerceiveTarget(bot,threat))
		powerRatio=(float)threat->client->ps.powerLevel[plCurrent]
			/(bot->client->ps.powerLevel[plCurrent]>0?bot->client->ps.powerLevel[plCurrent]:1);
	else threat=NULL;
	for(i=0;i<level.maxclients;i++) {
		candidate=&g_entities[i];
		if (candidate==bot || !candidate->inuse || !candidate->client
			|| candidate->client->pers.connected!=CON_CONNECTED
			|| candidate->client->sess.sessionTeam==TEAM_SPECTATOR
			|| (candidate->client->ps.bitFlags & (isDead|isUnconcious|isCrashed))
			|| candidate->client->ps.lockedTarget!=clientNum+1
			|| ZEQ_AI_AreAllies(bot,candidate)) continue;
		VectorSubtract(candidate->client->ps.origin,bot->client->ps.origin,delta);
		distanceSquared=VectorLengthSquared(delta);
		if(distanceSquared>900.0f*900.0f || !ZEQ_AI_CanPerceiveTarget(bot,candidate)) continue;
		if (!(candidate->client->ps.bitFlags & (usingMelee|usingWeapon))
			&& !(candidate->client->pers.cmd.buttons & (BUTTON_ATTACK|BUTTON_ALT_ATTACK))) continue;
		aggressors++;
		/* If several actors qualify, prefer the human player so a fleeing bot
		 * opens the pursuit UI for the person who is testing the retreat. */
		if (!threat || (!(candidate->r.svFlags&SVF_BOT)
			&& (threat->r.svFlags&SVF_BOT))) threat=candidate;
		if ((float)candidate->client->ps.powerLevel[plCurrent]
			/(bot->client->ps.powerLevel[plCurrent]>0?bot->client->ps.powerLevel[plCurrent]:1)>powerRatio)
			powerRatio=(float)candidate->client->ps.powerLevel[plCurrent]
				/(bot->client->ps.powerLevel[plCurrent]>0?bot->client->ps.powerLevel[plCurrent]:1);
	}
	healthRatio=(float)health/maximum;
	fatigueRatio=(float)bot->client->ps.powerLevel[plFatigue]/maximum;
	reason=threat?ZEQ_AI_RetreatReason(healthRatio,fatigueRatio,powerRatio,aggressors,
		(float)zeqAIRetreatRecentDamage[clientNum]/maximum,personality->aggression,personality->retreat):0;
	if (reason!=1 && reason!=4) reason=0;
	if (!ZEQ_AI_RetreatChanceReady(&zeqAIRetreatChance[clientNum],reason,level.time)
		|| (level.time<zeqAINextAutomaticFleeTime[clientNum]
		&& (reason!=4 || level.time<zeqAIRetreatEmergencyAt[clientNum]))) {
		zeqAIRetreatDangerSince[clientNum]=0;return;
	}
	if (!zeqAIRetreatDangerSince[clientNum]) zeqAIRetreatDangerSince[clientNum]=level.time;
	delay=difficulty->level==ZEQ_AI_DIFFICULTY_ELITE?250:
		(difficulty->level==ZEQ_AI_DIFFICULTY_HARD?350:550);
	if (level.time-zeqAIRetreatDangerSince[clientNum]<delay) return;
	if (!ZEQ_AI_RetreatChanceRoll(&zeqAIRetreatChance[clientNum],rand()%100)) {
		zeqAIRetreatDangerSince[clientNum]=0;
		return;
	}
	ZEQ_AI_StartFleeRecovery(bot,threat,qfalse);
	if ( threat ) G_BeginSoarPursuit(bot,threat);
	if(bot->client->ps.stats[stSoarPursuitTime]>0)zeqAIFleePursuitOpened[clientNum]=qtrue;
	zeqAIRetreatDangerSince[clientNum]=0;
	zeqAINextAutomaticFleeTime[clientNum]=level.time+ZEQ_AI_FLEE_RETRY_DELAY;
	if(reason==4) zeqAIRetreatEmergencyAt[clientNum]=level.time+60000;
}

static qboolean ZEQ_AI_RunFleeRecovery(
	gentity_t *bot,
	usercmd_t *cmd
) {
	gentity_t *threat;
	zeqAIDialogueOrder_t currentOrder;
	vec3_t away;
	vec3_t awayAngles;
	float distanceSquared;
	float horizontalDistance;
	int clientNum;
	int threatNum;
	qboolean threatValid;
	qboolean mustResumeFlight, escapeSafe;
	float safeDistance;
	int nearbyNum;
	gentity_t *nearby;
	vec3_t nearbyDelta;
	float nearbyDistance;

	if ( !bot || !bot->client || !cmd ) {
		return qfalse;
	}

	clientNum = (int)( bot - g_entities );
	if (
		clientNum < 0
		|| clientNum >= MAX_CLIENTS
		|| !zeqAIFleeRecoveryActive[clientNum]
	) {
		return qfalse;
	}

	currentOrder = ZEQ_AI_DialogueGetOrder( bot, NULL );
	if (
		zeqAIFleeRecoveryCommanded[clientNum]
		&& currentOrder != ZEQ_AI_DIALOGUE_ORDER_FLEE_RECOVER
	) {
		zeqAIFleeRecoveryActive[clientNum] = qfalse;
		zeqAIFleeRecoveryCommanded[clientNum] = qfalse;
		zeqAINextAutomaticFleeTime[clientNum] =
			level.time + ZEQ_AI_FLEE_RETRY_DELAY;
		return qfalse;
	}

	if (
		bot->client->ps.pm_type == PM_DEAD
		|| bot->client->ps.powerLevel[plHealth] <= 0
		|| ( bot->client->ps.bitFlags & ( isDead | isUnconcious ) )
	) {
		zeqAIFleeRecoveryActive[clientNum] = qfalse;
		zeqAIFleeRecoveryCommanded[clientNum] = qfalse;
		return qfalse;
	}

	threatNum = zeqAIFleeRecoveryThreat[clientNum];
	threat =
		threatNum >= 0 && threatNum < level.maxclients
			? &g_entities[threatNum]
			: NULL;

	threatValid =
		threat
		&& threat->inuse
		&& threat->client
		&& threat->client->pers.connected == CON_CONNECTED
		&& threat->client->sess.sessionTeam != TEAM_SPECTATOR
		&& threat->client->ps.pm_type != PM_DEAD
		&& threat->client->ps.powerLevel[plHealth] > 0
		&& !( threat->client->ps.bitFlags & isDead );

	if(threatValid && !zeqAIFleePursuitOpened[clientNum]
		&& level.time-zeqAIFleeRecoveryStarted[clientNum]<=6000) {
		G_BeginSoarPursuit(bot,threat);
		if(bot->client->ps.stats[stSoarPursuitTime]>0)
			zeqAIFleePursuitOpened[clientNum]=qtrue;
	}
	distanceSquared = 999999999.0f;
	if ( threatValid ) {
		VectorSubtract(
			bot->client->ps.origin,
			threat->client->ps.origin,
			away
		);
		distanceSquared = VectorLengthSquared( away );
	}

	/* Separation from one pursuer is not safety if another visible aggressor
	 * remains closer. Do not use hidden players or unrelated bystanders. */
	if (!zeqAIFleeRecoveryCommanded[clientNum]) {
		for (nearbyNum=0;nearbyNum<level.maxclients;nearbyNum++) {
			nearby=&g_entities[nearbyNum];
			if (nearby==bot || !nearby->inuse || !nearby->client
				|| nearby->client->pers.connected!=CON_CONNECTED
				|| nearby->client->sess.sessionTeam==TEAM_SPECTATOR
				|| (nearby->client->ps.bitFlags & (isDead|isUnconcious|isCrashed))
				|| nearby->client->ps.lockedTarget!=clientNum+1
				|| ZEQ_AI_AreAllies(bot,nearby)) continue;
			VectorSubtract(bot->client->ps.origin,nearby->client->ps.origin,nearbyDelta);
			nearbyDistance=VectorLengthSquared(nearbyDelta);
			if (nearbyDistance>=distanceSquared || nearbyDistance>=ZEQ_AI_FLEE_SAFE_DISTANCE*ZEQ_AI_FLEE_SAFE_DISTANCE
				|| !ZEQ_AI_CanPerceiveTarget(bot,nearby)) continue;
			threat=nearby;threatValid=qtrue;distanceSquared=nearbyDistance;
			VectorCopy(nearbyDelta,away);
			zeqAIFleeRecoveryThreat[clientNum]=nearbyNum;
		}
	}
	mustResumeFlight =
		threatValid
		&& (
			distanceSquared
				< ZEQ_AI_FLEE_RESUME_DISTANCE
					* ZEQ_AI_FLEE_RESUME_DISTANCE
			|| ZEQ_AI_TookDamageFrom( bot, threat )
		);

	if (
		zeqAIPostCombatRecoveryActive[clientNum]
		&& mustResumeFlight
	) {
		zeqAIPostCombatRecoveryActive[clientNum] = qfalse;
		zeqAIPostCombatHealingFinished[clientNum] = qfalse;
		zeqAIPostCombatReadyToRecharge[clientNum] = qfalse;
		zeqAIPostCombatRecoveryCompleted[clientNum] = qfalse;
		zeqAIPostCombatRecoveryPhase[clientNum] =
			ZEQ_AI_RECOVERY_IDLE;
		zeqAIFleeRecoverySafeSince[clientNum] = 0;
	}

	/* Compatibilidad con estados iniciados antes de separar retirada y
	 * recuperacion. Las transiciones nuevas ya no conservan FLEE activo. */
	if ( zeqAIPostCombatRecoveryActive[clientNum] ) {
		if ( ZEQ_AI_RunPostCombatRecovery( bot, cmd ) ) {
			return qtrue;
		}

		if ( !ZEQ_AI_NeedsPostCombatRecovery( bot ) ) {
			zeqAIFleeRecoveryActive[clientNum] = qfalse;
			zeqAIFleeRecoveryCommanded[clientNum] = qfalse;
			zeqAIFleeRecoveryThreat[clientNum] = -1;
			zeqAINextAutomaticFleeTime[clientNum] =
				level.time + ZEQ_AI_FLEE_RETRY_DELAY;

			if (
				currentOrder
					== ZEQ_AI_DIALOGUE_ORDER_FLEE_RECOVER
			) {
				ZEQ_AI_DialogueClearOrder( bot );
			}

			G_Printf(
				"ZEQ AI FLEE: bot %d termino de recuperarse\n",
				clientNum
			);
			return qfalse;
		}
	}

	/* At critical health an interrupted retreat can spend an escape. */
	if ( bot->client->ps.bitFlags & usingMelee ) {
		/* Start a legal defensive escape instead of cancelling the decision
		 * before the bot ever has an opportunity to leave melee. */
		if (!zeqAIFleeMeleeEscapeIssued[clientNum]
			&& bot->client->ps.powerLevel[plHealth] <= bot->client->ps.powerLevel[plMaximum] / 3
			&& bot->client->ps.timers[tmZanzoken] == -1
			&& ZEQ_AI_CanSpendDefensiveZ(bot, qtrue)) {
			cmd->buttons=BUTTON_TELEPORT;
			cmd->forwardmove=-127;
			cmd->rightmove=cmd->upmove=0;
			ZEQ_AI_HoldCurrentView(bot,cmd);
			ZEQ_AI_MarkDefensiveZ(bot);
			zeqAIFleeMeleeEscapeIssued[clientNum]=qtrue;
			return qtrue;
		}
		zeqAIFleeRecoveryActive[clientNum] = qfalse;
		zeqAIFleeRecoveryCommanded[clientNum] = qfalse;
		zeqAIFleeRecoveryThreat[clientNum] = -1;
		zeqAIFleeRecoverySafeSince[clientNum] = 0;
		zeqAIFleeMeleeEscapeIssued[clientNum] = qfalse;
		zeqAINextAutomaticFleeTime[clientNum] =
			level.time + ZEQ_AI_FLEE_RETRY_DELAY;
		if ( currentOrder == ZEQ_AI_DIALOGUE_ORDER_FLEE_RECOVER ) {
			ZEQ_AI_DialogueClearOrder( bot );
		}
		return qfalse;
	}
	zeqAIFleeMeleeEscapeIssued[clientNum] = qfalse;

	if ( bot->client->ps.lockedTarget > 0 ) {
		ZEQ_AI_ClearUnexpectedLock( bot, threat );
	}
	ZEQ_AI_ClearCommittedTarget( bot );
	ZEQ_AI_CombatReset( bot );
	ZEQ_AI_MemoryClear( bot );

	safeDistance=zeqAIFleeAfterPursuit[clientNum]
		? ZEQ_AI_ESCAPE_SAFE_DISTANCE : ZEQ_AI_FLEE_SAFE_DISTANCE;
	escapeSafe=distanceSquared>=safeDistance*safeDistance;
	if (zeqAIFleeAfterPursuit[clientNum] && threatValid && !escapeSafe
		&& distanceSquared>=ZEQ_AI_ESCAPE_COVER_DISTANCE*ZEQ_AI_ESCAPE_COVER_DISTANCE) {
		trace_t sight;
		trap_Trace(&sight,bot->client->ps.origin,NULL,NULL,threat->client->ps.origin,
			clientNum,MASK_SOLID);
		escapeSafe=sight.fraction<1.0f;
	}
	/* Failed automatic retreats return to combat, never heal under pursuit. */
	if (!zeqAIFleeRecoveryCommanded[clientNum] && threatValid
		&& !escapeSafe
		&& level.time-zeqAIFleeRecoveryStarted[clientNum]>=
			(zeqAIFleeAfterPursuit[clientNum] ? 20000 : 8000)) {
		zeqAIFleeRecoveryActive[clientNum]=qfalse;
		zeqAIFleeRecoveryThreat[clientNum]=-1;
		zeqAIFleeRecoverySafeSince[clientNum]=0;
		zeqAINextAutomaticFleeTime[clientNum]=level.time+ZEQ_AI_FLEE_RETRY_DELAY;
		return qfalse;
	}
	/*
	 * Dos condiciones permiten detener la huida: distancia segura estable
	 * o un limite de seguridad para mapas pequeños sin espacio suficiente.
	 */
	if (
		!threatValid
		|| (escapeSafe && (!zeqAIFleeAfterPursuit[clientNum]
			|| level.time-zeqAIFleeRecoveryStarted[clientNum]>=ZEQ_AI_ESCAPE_MIN_TRAVEL_MS))
	) {
		if ( !zeqAIFleeRecoverySafeSince[clientNum] ) {
			zeqAIFleeRecoverySafeSince[clientNum] = level.time;
		}
	} else {
		zeqAIFleeRecoverySafeSince[clientNum] = 0;
	}

	if (
		(
			zeqAIFleeRecoverySafeSince[clientNum]
			&& level.time - zeqAIFleeRecoverySafeSince[clientNum]
				>= ZEQ_AI_FLEE_SAFE_TIME
		)
		|| level.time - zeqAIFleeRecoveryStarted[clientNum]
			>= ZEQ_AI_FLEE_MAX_TIME
	) {
		cmd->forwardmove = 0;
		cmd->rightmove = 0;
		cmd->upmove = 0;
		cmd->buttons = 0;

		zeqAIPostCombatRecoveryCompleted[clientNum] = qfalse;
		ZEQ_AI_StartPostCombatRecovery( bot );

		/* Desde aqui ya no esta huyendo: entra al modo de recuperacion
		 * ordinario. Si el rival lo fija o golpea, esa rutina se interrumpe
		 * y el bot vuelve al combate, sin teletransportarse ni rehuir. */
		zeqAIFleeRecoveryActive[clientNum] = qfalse;
		zeqAIFleeRecoveryCommanded[clientNum] = qfalse;
		zeqAIFleeRecoveryThreat[clientNum] = -1;
		zeqAIFleeRecoverySafeSince[clientNum] = 0;
		zeqAIFleeMeleeEscapeIssued[clientNum] = qfalse;
		zeqAINextAutomaticFleeTime[clientNum] =
			level.time + ZEQ_AI_FLEE_RETRY_DELAY;
		if ( currentOrder == ZEQ_AI_DIALOGUE_ORDER_FLEE_RECOVER ) {
			ZEQ_AI_DialogueClearOrder( bot );
		}

		if ( !zeqAIPostCombatRecoveryActive[clientNum] ) {
			/* Ya estaba completamente recuperado: la orden termino. */
			return qfalse;
		}

		return qtrue;
	}

	/* Mirar en direccion opuesta, con una ligera subida para salvar terreno. */
	if ( threatValid ) {
		horizontalDistance =
			sqrt( away[0] * away[0] + away[1] * away[1] );
		away[2] += horizontalDistance * 0.18f;
	} else {
		AngleVectors(
			bot->client->ps.viewangles,
			away,
			NULL,
			NULL
		);
	}

	if ( VectorNormalize( away ) <= 0.0f ) {
		away[0] = 1.0f;
	}
	if(!ASC_FleeRoute(bot,away,
		zeqAIFleeAfterPursuit[clientNum] && threatValid ? threat : NULL)) {
		cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
		cmd->buttons &= ~(BUTTON_JUMP|BUTTON_BOOST|BUTTON_ATTACK|BUTTON_ALT_ATTACK);
		return qtrue;
	}
	vectoangles( away, awayAngles );

	cmd->angles[PITCH] =
		ANGLE2SHORT( awayAngles[PITCH] )
		- bot->client->ps.delta_angles[PITCH];
	cmd->angles[YAW] =
		ANGLE2SHORT( awayAngles[YAW] )
		- bot->client->ps.delta_angles[YAW];
	cmd->angles[ROLL] =
		-bot->client->ps.delta_angles[ROLL];

	cmd->forwardmove = 127;
	cmd->rightmove = 0;
	cmd->buttons &=
		~(
			BUTTON_ATTACK
			| BUTTON_ALT_ATTACK
			| BUTTON_BLOCK
			| BUTTON_WALKING
			| BUTTON_POWERLEVEL
			| BUTTON_TELEPORT
		);

	/* A completed pursuit buys time to get behind terrain. Use a brief,
	 * legal blink before resuming Soar; keep route collision authoritative. */
	if (zeqAIFleeAfterPursuit[clientNum] && threatValid && !escapeSafe
		&& (bot->client->ps.bitFlags & usingFlight)
		&& level.time>=zeqAIFleeNextBlink[clientNum]
		&& (bot->client->ps.states & canZanzoken)
		&& bot->client->ps.timers[tmZanzoken]==-1
		&& bot->client->ps.stats[stZanzokenCharges]>0
		&& bot->client->ps.powerLevel[plFatigue]>bot->client->ps.powerLevel[plMaximum]/4) {
		vec3_t end;
		trace_t route;
		VectorMA(bot->client->ps.origin,800,away,end);
		trap_Trace(&route,bot->client->ps.origin,bot->r.mins,bot->r.maxs,end,clientNum,MASK_SOLID);
		if (route.fraction==1.0f && ((bot->client->ps.persistant[PERS_ASC_TOURNAMENT]!=1)
			|| ZEQ_AI_PowerRingSafePoint(end,512))) {
			zeqAIFleeBlinkUntil[clientNum]=level.time+220;
			zeqAIFleeNextBlink[clientNum]=level.time+2300;
		}
	}
	if (level.time<zeqAIFleeBlinkUntil[clientNum]) {
		cmd->upmove=0;
		cmd->buttons |= BUTTON_TELEPORT;
		return qtrue;
	}

	/* R despega una vez; despues Espacio sostiene usingSoar. */
	if ( bot->client->ps.bitFlags & usingFlight ) {
		cmd->upmove = 0;
		cmd->buttons |= BUTTON_JUMP;
	} else if ( bot->client->ps.states & canFly ) {
		cmd->upmove = 127;
	} else if ( bot->client->ps.states & canJump ) {
		cmd->upmove = 0;
		cmd->buttons |= BUTTON_JUMP;
	}

	return qtrue;
}

/*
==================
ZEQ_AI_RunSoarPursuit

Detecta a un rival que intenta escapar con Espacio y hace que el bot use la
misma mecanica para perseguirlo. Una decision de misericordia ocurre solo al
comenzar el episodio y es deliberadamente rara (5 por ciento).
==================
*/
static int zeqAISoarApproachUntil[MAX_CLIENTS];
static qboolean ZEQ_AI_RunSoarEscape(gentity_t *bot, usercmd_t *cmd) {
	gentity_t *pursuer;
	vec3_t away,angles;
	int pursuerNum,i;
	float fatigueRatio;
	if (bot->client->ps.stats[stSoarPursuitTime]<=0
		|| bot->client->ps.stats[stSoarPursuitTarget]>=0
		|| bot->client->ps.stats[stSoarRecovery]>0
		|| (bot->client->ps.bitFlags & (isDead|isUnconcious|isCrashed
			|usingMelee|usingZanzoken|isStruggling|isTransforming|usingWeapon))) return qfalse;
	pursuerNum=-bot->client->ps.stats[stSoarPursuitTarget]-1;
	if (pursuerNum<0 || pursuerNum>=level.maxclients) return qfalse;
	pursuer=&g_entities[pursuerNum];
	if (!pursuer->client || pursuer->client->pers.connected!=CON_CONNECTED
		|| ZEQ_AI_AreAllies(bot,pursuer)) return qfalse;
	VectorSubtract(bot->client->ps.origin,pursuer->client->ps.origin,away);
	away[2]+=VectorLength(away)*0.15f;
	if (VectorNormalize(away)<=0) return qfalse;
	if (!ASC_FleeRoute(bot,away,NULL)) {
		cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
		cmd->buttons &= ~(BUTTON_JUMP|BUTTON_BOOST|BUTTON_ATTACK|BUTTON_ALT_ATTACK);
		return qtrue;
	}
	vectoangles(away,angles);
	ZEQ_AI_ClearUnexpectedLock(bot,pursuer);
	for(i=0;i<3;i++) cmd->angles[i]=ANGLE2SHORT(angles[i])-bot->client->ps.delta_angles[i];
	cmd->forwardmove=127;cmd->rightmove=0;cmd->upmove=0;
	cmd->buttons &= ~(BUTTON_ATTACK|BUTTON_ALT_ATTACK|BUTTON_BLOCK
		|BUTTON_POWERLEVEL|BUTTON_TELEPORT|BUTTON_WALKING|BUTTON_BOOST|BUTTON_JUMP);
	if (bot->client->ps.bitFlags & usingFlight) cmd->buttons |= BUTTON_JUMP;
	else if (bot->client->ps.states & canFly) cmd->upmove=127;
	fatigueRatio=bot->client->ps.powerLevel[plMaximum]>0
		? (float)bot->client->ps.powerLevel[plFatigue]/bot->client->ps.powerLevel[plMaximum] : 0;
	if (fatigueRatio>0.45f && (bot->client->ps.states & canBoost)) cmd->buttons |= BUTTON_BOOST;
	return qtrue;
}

static qboolean ZEQ_AI_RunSoarPursuit(
	gentity_t *bot,
	gentity_t *target,
	usercmd_t *cmd
) {
	vec3_t direction;
	int clientNum;
	int targetNum;
	qboolean newPursuit;
	qboolean activePursuit;
	float fatigueRatio;
	float distanceSquared;

	if ( !bot || !bot->client || !target || !target->client || !cmd ) {
		return qfalse;
	}

	clientNum = (int)( bot - g_entities );
	targetNum = (int)( target - g_entities );
	/* Human escape is detected authoritatively in ClientThink, independently
	 * of late AI follow branches and transient loss of the combat lock. */
	activePursuit=bot->client->ps.stats[stSoarPursuitTime]>0
		&& bot->client->ps.stats[stSoarPursuitTarget]==targetNum+1;
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS
		|| targetNum < 0 || targetNum >= level.maxclients
		|| ZEQ_AI_AreAllies( bot, target )
		|| bot->client->ps.stats[stSoarRecovery]>0
		|| (bot->client->ps.stats[stSoarCharges]<=0 && !activePursuit)
		|| (!( target->client->ps.bitFlags & usingSoar ) && !activePursuit)
		|| target->client->ps.bitFlags & ( isDead | isUnconcious | isCrashed ) ) {
		if ( clientNum >= 0 && clientNum < MAX_CLIENTS ) {
			zeqAISoarPursuitTarget[clientNum] = -1;
			zeqAISoarPursuitSpared[clientNum] = qfalse;
			zeqAISoarPursuitSpareUntil[clientNum] = 0;
		}
		return qfalse;
	}

    /* Soar is travel, not proof of escape. Reciprocal high-speed pursuit
     * overshoots the combat range and produces endless circular chasing. */
    VectorSubtract(target->client->ps.origin,bot->client->ps.origin,direction);
    distanceSquared=VectorLengthSquared(direction);
    if (!activePursuit && (!ZEQ_AI_CanPerceiveTarget(bot,target)
        || DotProduct(target->client->ps.velocity,direction)<=0)) return qfalse;
    if(!activePursuit && (distanceSquared<2400.0f*2400.0f ||
       ((target->r.svFlags&SVF_BOT) && zeqAISoarPursuitTarget[targetNum]==clientNum))
       )
        zeqAISoarApproachUntil[clientNum]=level.time+2500;
    if(!activePursuit && level.time<zeqAISoarApproachUntil[clientNum]) {
        cmd->buttons&=~(BUTTON_JUMP|BUTTON_BOOST);
        zeqAISoarPursuitTarget[clientNum]=-1;
        return qfalse; /* normal aiming, follow, lock-on and combat */
    }
	newPursuit = zeqAISoarPursuitTarget[clientNum] != targetNum;
	if ( newPursuit ) {
		zeqAISoarPursuitTarget[clientNum] = targetNum;
		zeqAISoarPursuitSpared[clientNum] =
			( ( level.time + clientNum * 37 + targetNum * 101 ) % 20 ) == 0;
		zeqAISoarPursuitSpareUntil[clientNum] =
			zeqAISoarPursuitSpared[clientNum] ? level.time + 8000 : 0;
		ZEQ_AI_DialogueAnnounceFleePursuit(
			bot,
			zeqAISoarPursuitSpared[clientNum]
		);
	}

	if ( !activePursuit && zeqAISoarPursuitSpared[clientNum]
		&& level.time < zeqAISoarPursuitSpareUntil[clientNum] ) {
		cmd->forwardmove = 0;
		cmd->rightmove = 0;
		cmd->upmove = 0;
		cmd->buttons &= ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK | BUTTON_BLOCK
			| BUTTON_BOOST | BUTTON_JUMP );
		bot->client->ps.bitFlags &= ~( usingSoar | usingBoost | usingBlock );
		ZEQ_AI_HoldCurrentView( bot, cmd );
		return qtrue;
	}

	/* Al terminar la espera excepcional, el bot vuelve a reaccionar si el
	 * rival sigue huyendo. Normalmente entra aqui desde el primer frame. */
	zeqAISoarPursuitSpared[clientNum] = qfalse;
	AI_AimAtTarget( bot, target, cmd, direction );
	VectorSubtract( target->client->ps.origin,
		bot->client->ps.origin, direction );
	distanceSquared = VectorLengthSquared( direction );
	cmd->forwardmove = 127;
	cmd->rightmove = 0;
	cmd->buttons &= ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK | BUTTON_BLOCK );
	if (activePursuit) {
		/* Recovery/charging/walk inputs from a prior AI task must not suppress
		 * the native Space-flight action during this authoritative chase. */
		cmd->buttons &= ~(BUTTON_POWERLEVEL|BUTTON_WALKING|BUTTON_TELEPORT|BUTTON_GESTURE);
		cmd->upmove=0;
	}
	/* Formal pursuit must not turn boost off just before capture. Preserve a
	 * twenty-percent reserve; ordinary non-combat follow keeps its old policy. */
	fatigueRatio = bot->client->ps.powerLevel[plMaximum] > 0
		? (float)bot->client->ps.powerLevel[plFatigue]
			/ (float)bot->client->ps.powerLevel[plMaximum]
		: 0.0f;
	if ( (activePursuit || distanceSquared > ( 1000.0f * 1000.0f ))
		&& fatigueRatio > (activePursuit ? 0.20f : 0.45f)
		&& ( bot->client->ps.states & canBoost ) ) {
		cmd->buttons |= BUTTON_BOOST;
	} else {
		cmd->buttons &= ~BUTTON_BOOST;
	}

	if ( bot->client->ps.bitFlags & usingFlight ) {
		cmd->upmove = 0;
		cmd->buttons |= BUTTON_JUMP;
	} else if ( bot->client->ps.states & canFly ) {
		cmd->upmove = 127;
	}

	return qtrue;
}

/*
==================
AI_RunClient
==================
*/
#include "zeq_ai_down_charge.inc"
#include "zeq_ai_tactical.inc"

/* Temporary targeting pact. This leaves team membership and friendly fire alone. */
static gentity_t *ZEQ_AI_TruceTarget(gentity_t *bot,gentity_t *rival) {
    gclient_t *client=bot->client;
    gentity_t *threat,*best=NULL;
    int i, power;
    float bestDistance=1400*1400;
    if (g_gametype.integer!=GT_STRUGGLE || g_ascendantRounds.integer
        || g_ascendantBattleRoyale.integer || g_ascendantPowerTournament.integer) return NULL;
    if (client->aiTruceTarget>0 && client->aiTruceTarget<=level.maxclients
        && level.time<client->aiTruceUntil) {
        threat=&g_entities[client->aiTruceTarget-1];
        if (ZEQ_AI_TargetUsableForBot(bot,threat)
            && threat->client->pers.enterTime==client->aiTruceSession
            && threat->client->ps.persistant[PERS_SPAWN_COUNT]==client->aiTruceSpawn) return threat;
    }
    if (!rival || !(rival->r.svFlags & SVF_BOT) || !ZEQ_AI_TargetUsableForBot(bot,rival)
        || rival->client->ps.lockedTarget!=bot->s.number+1
        || client->ps.lockedTarget!=rival->s.number+1
        || level.time<client->aiTruceRetry || level.time<rival->client->aiTruceRetry) return NULL;
    power=client->ps.powerLevel[plCurrent];
    if (rival->client->ps.powerLevel[plCurrent]>power) power=rival->client->ps.powerLevel[plCurrent];
    for (i=0;i<level.maxclients;i++) {
        float distance;
        threat=&g_entities[i];
        if (threat==rival || !ZEQ_AI_TargetUsableForBot(bot,threat)
            || !ZEQ_AI_TargetUsableForBot(rival,threat)
            || (threat->client->ps.lockedTarget!=bot->s.number+1
                && threat->client->ps.lockedTarget!=rival->s.number+1)
            || threat->client->ps.powerLevel[plCurrent]<power*1.20f) continue;
        distance=DistanceSquared(bot->r.currentOrigin,threat->r.currentOrigin);
        if (distance>=bestDistance || !ZEQ_AI_CanPerceiveTarget(bot,threat)
            || !ZEQ_AI_CanPerceiveTarget(rival,threat)) continue;
        best=threat;
        bestDistance=distance;
    }
    if (!best) return NULL;
    client->aiTruceRetry=rival->client->aiTruceRetry=level.time+16000;
    if (rand()%2) return NULL;
    client->aiTruceTarget=rival->client->aiTruceTarget=best->s.number+1;
    client->aiTruceSession=rival->client->aiTruceSession=best->client->pers.enterTime;
    client->aiTruceSpawn=rival->client->aiTruceSpawn=best->client->ps.persistant[PERS_SPAWN_COUNT];
    client->aiTruceUntil=rival->client->aiTruceUntil=level.time+10000;
    ZEQ_AI_DialogueTruceAlert(bot);
    return best;
}

static qboolean ZEQ_AI_RollKickInput(gentity_t *bot,gentity_t *target,usercmd_t *cmd) {
	static int nextAttempt[MAX_CLIENTS];
	clientPersistant_t *pers=&bot->client->pers;
	playerState_t *ps=&bot->client->ps;
	static const int chance[]={3,9,44,62};
	int n=bot-g_entities,skill=ZEQ_AI_DifficultyGet(bot)->level;
	int targetNum=target-g_entities+1;
	int fatigue=ps->powerLevel[plFatigue]-ps->powerLevel[plUseFatigue];
	int soarCost=ps->powerLevel[plMaximum]*ASC_SOAR_KICK_FATIGUE_PERCENT/100;
	int rollCost=ps->powerLevel[plMaximum]*ASC_ROLL_KICK_FATIGUE_PERCENT/100;
	float distance=Distance(ps->origin,target->client->ps.origin);
	if (ps->lockedTarget!=targetNum || ps->timers[tmLockSightLoss]>0
		|| ps->stats[stSoarCharges]<=0
		|| ps->timers[tmFreeze] || ps->timers[tmKnockback] || BG_DownChargeActive(ps)
		|| ps->weaponstate!=WEAPON_READY
		|| (ps->bitFlags & (isDead|isUnconcious|isCrashed|usingZanzoken|isTransforming))) {
		pers->aiSoarKickUntil=0;
		return qfalse;
	}
	if (pers->aiSoarKickUntil>level.time && pers->aiSoarKickTarget==targetNum
		&& distance>=ASC_SOAR_KICK_MIN_RANGE && distance<=ASC_AIR_KICK_RANGE
		&& !ps->stats[stSoarRecovery] && !ps->stats[stSoarPursuitTime]
		&& fatigue>=soarCost) {
		cmd->weapon=WP_NONE;
		cmd->buttons=BUTTON_JUMP;
		cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
		if ((ps->bitFlags&usingSoar) && !(ps->pm_flags&PMF_ATTACK1_HELD)) {
			cmd->buttons|=BUTTON_ATTACK;
			pers->aiSoarKickUntil=0;
		}
		return qtrue;
	}
	pers->aiSoarKickUntil=0;
	if ((ps->bitFlags&usingSoar) || fatigue<rollCost)
		return qfalse;
	if (ps->bitFlags & usingBallFlip) {
		cmd->weapon=WP_NONE;
		cmd->buttons=distance<=ASC_AIR_KICK_RANGE ? BUTTON_ATTACK : 0;
		cmd->forwardmove=127;cmd->rightmove=0;cmd->upmove=-127;
		return qtrue;
	}
	if (ps->bitFlags & usingJump) {
		cmd->buttons=0;cmd->forwardmove=127;cmd->rightmove=0;cmd->upmove=-127;
		return qtrue;
	}
	if ((ps->bitFlags & usingFlight) && !(ps->bitFlags & atopGround)) {
		if (distance < ASC_SOAR_KICK_MIN_RANGE+320 || distance > ASC_AIR_KICK_RANGE
			|| level.time < nextAttempt[n] || ps->stats[stSoarRecovery]>0
			|| ps->stats[stSoarPursuitTime] > 0
			|| fatigue<soarCost)
			return qfalse;
		nextAttempt[n]=level.time+5000+(3-skill)*1500;
		if (rand()%100>=chance[skill]) return qfalse;
		pers->aiSoarKickTarget=targetNum;
		pers->aiSoarKickUntil=level.time+1350;
		cmd->weapon=WP_NONE;
		cmd->buttons=BUTTON_JUMP;
		cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
		return qtrue;
	}
	if (!(ps->bitFlags & atopGround) || !(ps->states & canJump) || !(ps->states & canBallFlip)
		|| distance<60 || distance>ASC_AIR_KICK_RANGE || level.time<nextAttempt[n]) return qfalse;
	nextAttempt[n]=level.time+5000+(3-skill)*1500;
	if (rand()%100>=chance[skill]) return qfalse;
	cmd->buttons=BUTTON_JUMP;cmd->forwardmove=0;cmd->rightmove=cmd->upmove=0;
	return qtrue;
}

static qboolean ASC_SparringAlive(const gentity_t *ent) {
	return ent->inuse && ent->client && ent->client->pers.connected==CON_CONNECTED
		&& ent->client->sess.sessionTeam!=TEAM_SPECTATOR
		&& !(ent->client->ps.bitFlags&(isDead|isUnconcious))
		&& !BG_TournamentIsKnockedOut(&ent->client->ps);
}

gentity_t *G_SparringPartner(gentity_t *ent) {
	int slot=ent->client->pers.ascSparringPartner-1;
	gentity_t *other;
	if(slot<0 || slot>=level.maxclients || !ASC_SparringAlive(ent))return NULL;
	other=&g_entities[slot];
	if(!ASC_SparringAlive(other) || other->client->pers.ascendantAdminSession!=ent->client->pers.ascSparringSession
		|| other->client->pers.ascSparringPartner!=ent-g_entities+1
		|| other->client->pers.ascSparringSession!=ent->client->pers.ascendantAdminSession)return NULL;
	return other;
}

qboolean G_SetSparring(gentity_t *bot,gentity_t *player,qboolean rest) {
	gentity_t *partner=G_SparringPartner(bot),*playerPartner=G_SparringPartner(player);
	if(g_gametype.integer!=GT_STRUGGLE || g_ascendantBattleRoyale.integer
		|| g_ascendantRounds.integer || g_ascendantPowerTournament.integer
		|| !ASC_SparringAlive(bot) || !ASC_SparringAlive(player))return qfalse;
	if(rest && partner!=player)return qfalse;
	if((partner && partner!=player) || (playerPartner && playerPartner!=bot))return qfalse;
	bot->client->pers.ascSparringPartner=player-g_entities+1;
	bot->client->pers.ascSparringSession=player->client->pers.ascendantAdminSession;
	player->client->pers.ascSparringPartner=bot-g_entities+1;
	player->client->pers.ascSparringSession=bot->client->pers.ascendantAdminSession;
	bot->client->pers.ascSparringPause=rest;
	bot->client->pers.ascSparringOrder=ZEQ_AI_DIALOGUE_ORDER_NONE;
	bot->client->pers.ascSparringReady=qfalse;
	bot->client->pers.ascSparringReadyAt=0;
	if (!rest) {
		bot->client->ps.lockedTarget=0;
		bot->client->ps.lockedPlayer=NULL;
		bot->client->ps.lockedPosition=NULL;
	}
	if(!rest)ZEQ_AI_DialogueClearOrder(bot);
	return qtrue;
}

qboolean G_SparringOrder(gentity_t *bot,gentity_t *player,int order) {
	if (!bot || !bot->client || !(bot->r.svFlags & SVF_BOT) || G_SparringPartner(bot)!=player)
		return qfalse;
	if (order!=ZEQ_AI_DIALOGUE_ORDER_WAIT && order!=ZEQ_AI_DIALOGUE_ORDER_FOLLOW
		&& order!=ZEQ_AI_DIALOGUE_ORDER_NONE) return qfalse;
	bot->client->pers.ascSparringOrder=order;
	bot->client->pers.ascSparringPause=0;
	bot->client->pers.ascSparringReady=qfalse;
	bot->client->pers.ascSparringReadyAt=0;
	bot->client->ps.lockedTarget=0;
	bot->client->ps.lockedPlayer=NULL;
	bot->client->ps.lockedPosition=NULL;
	return qtrue;
}

float G_SparringDamage(int victim,int attacker,float damage) {
	if(victim>=0 && victim<level.maxclients && attacker>=0 && attacker<level.maxclients
		&& g_entities[victim].client && G_SparringPartner(&g_entities[victim])==&g_entities[attacker])
		return damage*.25f;
	return damage;
}

/* Use the same inputs as players for the kick, its stationary guard,
 * and the reply. Only the difficulty changes timing and frequency. */
static qboolean ASC_BotAuraKick(gentity_t *bot,gentity_t *target,usercmd_t *cmd) {
	gclient_t *cl=bot->client;
	playerState_t *ps=&cl->ps,*rival=&target->client->ps;
	int n=target-g_entities+1;
	static const int kickChance[]={2,19,47,56};
	static const int guardChance[]={7,50,86,100};
	static const int directionalChance[]={9,18,58,82};
	int skill=ZEQ_AI_DifficultyGet(bot)->level;
	int state=rival->stats[stMeleeState];
	int charge=rival->timers[tmMeleeCharge];
	float distance=DistanceSquared(ps->origin,rival->origin);
	qboolean kickThreat=rival->lockedTarget==ps->clientNum+1
		&& ((state==stMeleeChargingPower && (rival->bitFlags&usingBoost) && ps->knockBackDirection==5)
			|| state==stMeleeChargingDirection || state==stMeleeReleaseDirection);
	if(cl->pers.aiKickTarget!=n || ps->lockedTarget!=n || distance>64*64
		|| ps->timers[tmKnockback] || (ps->bitFlags&(isStruggling|usingZanzoken|usingSoar|isTransforming))
		|| BG_KiEmissionActive(ps) || ps->weaponstate==WEAPON_CHARGING || ps->weaponstate==WEAPON_ALTCHARGING){
		cl->pers.aiKickTarget=n;cl->pers.aiKickUntil=cl->pers.aiKickGuardUntil=cl->pers.aiKickDirection=0;
		return qfalse;
	}
	if(ps->timers[tmFreeze]>0 || BG_DownChargeActive(ps)
		|| (ps->stats[stMeleeState]==stMeleeChargingPower && cl->pers.aiKickUntil<=level.time))return qfalse;
	if(skill>=ZEQ_AI_DIFFICULTY_NORMAL && cl->pers.aiKickGuardUntil>level.time
		&& ps->powerups[PW_GUARD_CONTACT]>0 && state==stMeleeUsingPower && rival->timers[tmFreeze]>0){
		cl->pers.aiKickGuardUntil=0;
		cl->pers.aiKickDirection=0;
		cl->pers.aiKickUntil=level.time+720;
		cl->pers.aiKickNext=level.time+3400;
	}
	if(ps->stats[stMeleeState]==stMeleeReleaseDirection
		|| (cl->pers.aiKickDirection && ps->stats[stMeleeState]==stMeleeChargingDirection
			&& ps->timers[tmMeleeCharge]>=ASC_MELEE_HEAVY_CHARGE_MS)){
		cmd->weapon=WP_NONE;
		cmd->buttons=BUTTON_BOOST;
		cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
		return qtrue;
	}
	if(cl->pers.aiKickUntil>level.time && ps->stats[stMeleeState]!=stMeleeUsingPower){
		int direction=cl->pers.aiKickDirection;
		cmd->weapon=WP_NONE;
		cmd->buttons=BUTTON_ALT_ATTACK|BUTTON_BOOST;
		cmd->forwardmove=0;
		cmd->rightmove=direction==3?127:direction==4?-127:0;
		cmd->upmove=direction==1?127:direction==2?-127:0;
		return qtrue;
	}
	if(kickThreat && ps->powerups[PW_GUARD_CONTACT]>=0
		&& (cl->pers.aiKickGuardUntil>level.time || ((state==stMeleeReleaseDirection || charge>=480-60*skill)
			&& ((level.time-charge)/103+ps->clientNum*31)%100 < guardChance[skill]))){
		cl->pers.aiKickGuardUntil=level.time+400;
		cmd->weapon=WP_NONE;
		cmd->buttons=BUTTON_BLOCK;
		cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
		return qtrue;
	}
	if(!kickThreat && level.time>=cl->pers.aiKickNext && (ps->states&canBoost)
		&& ps->powerLevel[plFatigue]>ps->powerLevel[plMaximum]*.25f && rival->timers[tmKnockback]==0
		&& !(rival->bitFlags&(usingBlock|usingZanzoken|isTransforming|isStruggling))){
		cl->pers.aiKickNext=level.time+1400+550*(3-skill);
		if (rand()%100 < kickChance[skill]+(state==stMeleeUsingSpeed ? (skill+1)*4 : 0)){
			int direction=rand()%100<directionalChance[skill]?1+rand()%4:0;
			cl->pers.aiKickDirection=direction;
			cl->pers.aiKickUntil=level.time+850;
			cl->pers.aiKickNext=level.time+4300-410*skill;
			cmd->weapon=WP_NONE;
			cmd->buttons=BUTTON_ALT_ATTACK|BUTTON_BOOST;
			cmd->forwardmove=0;
			cmd->rightmove=direction==3?127:direction==4?-127:0;
			cmd->upmove=direction==1?127:direction==2?-127:0;
			return qtrue;
		}
	}
	return qfalse;
}

static void ASC_SparringApproach(gentity_t *bot,gentity_t *partner,usercmd_t *cmd,const vec3_t direction) {
	AI_RunFollow(bot,partner,cmd,direction,qfalse);
	cmd->buttons &= ~(BUTTON_ATTACK|BUTTON_ALT_ATTACK|BUTTON_MELEE_ENTRY|BUTTON_GESTURE|BUTTON_BOOST);
	if (cmd->buttons & BUTTON_POWERLEVEL) {
		/* Friendly navigation can request F+C to land. Neutralize the
		 * lateral axis so this input cannot accidentally alter ki. */
		if (cmd->upmove<0) cmd->rightmove=0;
		else cmd->buttons &= ~BUTTON_POWERLEVEL;
	}
}

static qboolean ASC_RunSparring(gentity_t *bot,usercmd_t *cmd) {
	gentity_t *partner=G_SparringPartner(bot);
	clientPersistant_t *pers=&bot->client->pers;
	playerState_t *ps=&bot->client->ps,*rival;
	vec3_t direction;
	float partnerKi;
	int maximum, targetKi;
	qboolean lowKi, sparringAttack;
	if(!partner) { pers->ascSparringPartner=0; return qfalse; }
	rival=&partner->client->ps;
	maximum=ps->powerLevel[plMaximum];
	if (ps->timers[tmKnockback]) {
		cmd->buttons=BUTTON_ALT_ATTACK;
		return qtrue;
	}
	AI_AimAtTarget(bot,partner,cmd,direction);
	if (pers->ascSparringOrder==ZEQ_AI_DIALOGUE_ORDER_WAIT) return qtrue;
	if (pers->ascSparringOrder==ZEQ_AI_DIALOGUE_ORDER_FOLLOW) {
		ASC_SparringApproach(bot,partner,cmd,direction);
		return qtrue;
	}
	if (ps->powerLevel[plHealth]<maximum*.25f && !pers->ascSparringPause) {
		pers->ascSparringPause=1;
		pers->ascSparringReady=qfalse;
		pers->ascSparringReadyAt=0;
		ZEQ_AI_SparringRestReply(bot,partner);
	}
	if (pers->ascSparringPause) {
		if (ps->powerLevel[plHealth]<maximum && ps->powerLevel[plFatigue]>maximum*.20f) {
			cmd->buttons=BUTTON_POWERLEVEL;
			cmd->rightmove=127;
		}
		return qtrue;
	}

	partnerKi=rival->powerLevel[plMaximum]>0
		? (float)rival->powerLevel[plCurrent]/rival->powerLevel[plMaximum] : 1;
	lowKi=partnerKi<.67f;
	targetKi=(int)(maximum*partnerKi);
	if ((partner->client->pers.cmd.buttons & BUTTON_POWERLEVEL) && partner->client->pers.cmd.rightmove<0) {
		pers->ascSparringReady=qfalse;
		pers->ascSparringReadyAt=0;
	}
	if (lowKi && ps->powerLevel[plCurrent]>targetKi+(int)(maximum*.05f) && !pers->ascSparringReady) {
		/* No combat decision can raise ki while matching the partner. The
		 * deadband absorbs the normal one-percent key step and passive drain. */
		pers->ascSparringReadyAt=0;
		cmd->buttons=BUTTON_POWERLEVEL;
		cmd->rightmove=-127;
		return qtrue;
	}
	sparringAttack=(partner->client->pers.cmd.buttons & (BUTTON_ATTACK|BUTTON_ALT_ATTACK))
		&& rival->lockedTarget==ps->clientNum+1
		&& DistanceSquared(ps->origin,rival->origin)<180*180;
	if (!pers->ascSparringReady) {
		if (!lowKi && !sparringAttack) {
			pers->ascSparringReadyAt=0;
			ASC_SparringApproach(bot,partner,cmd,direction);
			return qtrue;
		}
		if (!pers->ascSparringReadyAt) pers->ascSparringReadyAt=level.time+450;
		if (level.time<pers->ascSparringReadyAt) return qtrue;
		pers->ascSparringReady=qtrue;
	}
	if (ps->lockedTarget>0 && ps->lockedTarget!=partner-g_entities+1) {
		ps->lockedTarget=0;
		ps->lockedPlayer=NULL;
		ps->lockedPosition=NULL;
	}
	if (!ps->lockedTarget) AI_RunFollow(bot,partner,cmd,direction,qtrue);
	else if (!G_BotChargedFollowInput(bot,partner,cmd) && !ASC_BotAuraKick(bot,partner,cmd)
		&& !ZEQ_AI_RollKickInput(bot,partner,cmd)) ZEQ_AI_RunCombat(bot,partner,cmd,direction);
	if (cmd->buttons & BUTTON_POWERLEVEL) {
		cmd->buttons &= ~BUTTON_POWERLEVEL;
		cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
	}
	return qtrue;
}

static void ZEQ_AI_RunClientFrame( gentity_t *bot ) {
	usercmd_t *cmd;
	gentity_t *target;
	gentity_t *committedTarget;
	gentity_t *reactiveAttacker;
	gentity_t *requestedTarget;
	gentity_t *orderIssuer;
	gentity_t *teamThreat;
	vec3_t direction;
    const zeqAIPersonality_t *personality;
	const zeqAIDifficulty_t *difficulty;
	zeqAIDialogueOrder_t socialOrder;
	int clientNum;
	int currentTier;
    int knockbackTime;
	qboolean canRaiseTier;
	qboolean interruptedHelp;

	if ( !bot || !bot->client ) {
		return;
	}
	clientNum = (int)( bot - g_entities );
	cmd = &bot->client->pers.cmd;
	interruptedHelp = qfalse;

	memset( cmd, 0, sizeof( *cmd ) );
	cmd->serverTime = level.time;
	if(BG_TournamentIsKnockedOut(&bot->client->ps)) {
		if(!zeqAIReviveNeedsRecovery[clientNum]) ZEQ_AI_DialogueClearOrder(bot);
		zeqAIReviveNeedsRecovery[clientNum]=qtrue;
		zeqAIPostCombatRecoveryCompleted[clientNum]=qfalse;
		zeqAIPostCombatRecoveryActive[clientNum]=qfalse;
		return;
	}
	/*
 	* Inicializa la personalidad una sola vez.
 	*/
	personality =
    ZEQ_AI_PersonalityGet( bot );

	/*
	 * Difficulty is cached independently from personality. During this
	 * foundation step it is initialized and exposed to all AI modules.
	 */
	difficulty = ZEQ_AI_DifficultyGet( bot );

	/*
	 * Las respuestas sociales utilizan un temporizador propio
	 * y no interfieren con el usercmd de combate.
	 */
	ZEQ_AI_DialogueRun( bot );
    if(SHUTTLE_RIDING(&bot->client->ps))return;
	/* ClientThink supplies the rescue movement/shot every physics tick.
	 * Keep the normal combat decision from starting a competing attack. */
	if(G_TopBotRescuePending(bot)) return;
	if(ASC_RunSparring(bot,cmd))return;
	/* Once the player-input windup has started, keep ownership until its
	 * real checkpoint and release. A confirmed interruption still resets it. */
	if (bot->client->ps.powerLevel[plTierCharge]>0) {
		if (ZEQ_AI_ChargeNextTier(&bot->client->ps,cmd)
			&& ZEQ_AI_DialogueGetOrder(bot,NULL)==ZEQ_AI_DIALOGUE_ORDER_TRANSFORM)
			ZEQ_AI_DialogueClearOrder(bot);
		ZEQ_AI_HoldCurrentView(bot,cmd);
		return;
	}
	/* Captured energy uses the same Space command for bots. Less experienced
	 * bots hold longer; none gets an automatic server-side return. */
	if ( bot->client->ps.timers[tmParryPose] < -250 ) {
		cmd->buttons = BUTTON_BLOCK;
		if ( bot->client->ps.timers[tmParryPose] >
			(difficulty->level == ZEQ_AI_DIFFICULTY_ELITE ? -3550 :
			 difficulty->level == ZEQ_AI_DIFFICULTY_HARD ? -3150 : -2050) )
			cmd->buttons |= BUTTON_JUMP;
		cmd->forwardmove = cmd->rightmove = cmd->upmove = 0;
		ZEQ_AI_HoldCurrentView(bot,cmd);
		return;
	}
    if (ZEQ_AI_ReactToUltimate(bot,cmd,difficulty->level)) return;
	if ( !bot->client->ps.timers[tmLockSightLoss]
		&& ZEQ_AI_ProjectileParry(bot,cmd,
			difficulty->level == ZEQ_AI_DIFFICULTY_ELITE ? 60 :
			difficulty->level == ZEQ_AI_DIFFICULTY_HARD ? 40 :
			difficulty->level == ZEQ_AI_DIFFICULTY_NORMAL ? 14 : 1) ) {
		ZEQ_AI_HoldCurrentView(bot,cmd);
		return;
	}

	/* Observe confirmed impacts before visual-search/stun early returns. A
	 * new interceptor must not leave the bot searching for its old rival. */
	reactiveAttacker=ZEQ_AI_GetReactiveAttacker(bot);
	if (reactiveAttacker && ZEQ_AI_TookDamageFrom(bot,reactiveAttacker)
		&& bot->client->ps.lockedTarget!=(int)(reactiveAttacker-g_entities)+1) {
		ZEQ_AI_ClearUnexpectedLock(bot,ZEQ_AI_GetLockedTarget(bot));
		bot->client->ps.timers[tmLockSightLoss]=0;
	}

	/* Cancel support intent before search/stun/knockback can return. Otherwise
	 * a long launch outlives impact memory and the old HELP order wins again.
	 * This changes intent only; physical recovery and its costs stay intact. */
	orderIssuer = NULL;
	socialOrder = ZEQ_AI_DialogueGetOrder( bot, &orderIssuer );
	if ( (socialOrder == ZEQ_AI_DIALOGUE_ORDER_HELP
			|| socialOrder == ZEQ_AI_DIALOGUE_ORDER_FOLLOW)
		&& reactiveAttacker
		&& ( ZEQ_AI_TookDamageFrom( bot, reactiveAttacker )
			|| ZEQ_AI_IsActivelyAttackingBot( bot, reactiveAttacker ) ) ) {
		ZEQ_AI_DialogueClearOrder( bot );
		ZEQ_AI_ClearCommittedTarget( bot );
		ZEQ_AI_CombatReset( bot );
		ZEQ_AI_MemoryClear( bot );
		if ( bot->client->ps.lockedTarget != (int)(reactiveAttacker-g_entities)+1 )
			ZEQ_AI_ClearUnexpectedLock( bot, ZEQ_AI_GetLockedTarget(bot) );
		ZEQ_AI_CommitTarget( bot, reactiveAttacker );
		socialOrder = ZEQ_AI_DIALOGUE_ORDER_NONE;
		orderIssuer = NULL;
		interruptedHelp = qtrue;
	}

    /* Retain the combat commitment/HUD during defensive visual loss, but
     * do not aim at hidden coordinates or issue attacks until sight returns. */
    if ( bot->client->ps.timers[tmLockSightLoss] > 0 ) {
        const zeqAIDifficulty_t *searchDifficulty=ZEQ_AI_DifficultyGet(bot);
        cmd->buttons = BUTTON_BLOCK;
        ZEQ_AI_SearchLostTarget( bot, cmd, searchDifficulty->level>=ZEQ_AI_DIFFICULTY_HARD
			? searchDifficulty->level==ZEQ_AI_DIFFICULTY_ELITE ? 3 : 2 : 1 );
        if (searchDifficulty->level>=ZEQ_AI_DIFFICULTY_HARD) {
            int elapsed=level.time-zeqAISightSearchStarted[clientNum];
            cmd->rightmove=(elapsed/300+clientNum)%2 ? 94 : -94;
            cmd->upmove=(bot->client->ps.bitFlags & usingFlight) && elapsed>250 ? 55 : 0;
            if (bot->client->ps.powerups[PW_GUARD_CONTACT]<0) cmd->buttons=0;
        }
        return;
    }
    if ( bot && bot->client ) {
        int sightSearchClient = (int)(bot-g_entities);
        if ( sightSearchClient >= 0 && sightSearchClient < MAX_CLIENTS )
            zeqAISightSearchInitialized[sightSearchClient] = qfalse;
    }

	/*
	 * Registrar al agresor incluso durante un lanzamiento. Aunque
	 * el bot todavía no pueda actuar, lo enfrentará al recuperarse.
	 */
	/*
	 * Un bot herido puede pedir ayuda a la escuadra antes de que
	 * knockback, recuperacion u otro estado suspenda su combate.
	 */
	ZEQ_AI_DialogueConsiderHelpRequest(
		bot,
		reactiveAttacker ? reactiveAttacker : ZEQ_AI_GetLockedTarget(bot)
	);

	/*
	 * Corrección del bloqueo de recuperación de r1536.
	 */
	if (
		( bot->client->ps.bitFlags & isCrashed )
		&& bot->client->ps.timers[tmCrash] == 0
		&& bot->client->ps.powerups[PW_STATE] != -1
	) {
		bot->client->ps.powerups[PW_STATE] = -1;
	}

    /*
 * ============================================================
 * RECUPERACIÓN DURANTE KNOCKBACK
 *
 * Mientras el bot está siendo lanzado, suspender la IA normal.
 * reaction determina qué tan pronto intenta recuperarse.
 * ============================================================
 */
knockbackTime =
    bot->client->ps.timers[tmKnockback];

/* Ki impede without knockback: send only legal player input, never clear
 * stun here. Exclude the movement restriction of the bot's own weapon. */
if ( knockbackTime == 0 && bot->client->ps.timers[tmImpede] > 0
    && bot->client->ps.weaponstate == WEAPON_READY
    && !( bot->client->ps.bitFlags & ( usingWeapon | usingMelee
        | isPreparing | isTransforming | isDead | isUnconcious | isCrashed ) ) ) {
    int stunDelay, stunChance, stunRoll;
    int remaining = bot->client->ps.timers[tmImpede];
    qboolean lowHealth = bot->client->ps.powerLevel[plHealth] <= bot->client->ps.powerLevel[plMaximum] / 3;
    if ( !zeqAIStunStartedAt[clientNum] ) {
        zeqAIStunStartedAt[clientNum] = level.time;
        zeqAIStunEscapeDecided[clientNum] = qfalse;
    }
    switch ( difficulty->level ) {
        case ZEQ_AI_DIFFICULTY_EASY: stunDelay = 760; stunChance = 15; break;
        case ZEQ_AI_DIFFICULTY_HARD: stunDelay = 250; stunChance = 72; break;
        case ZEQ_AI_DIFFICULTY_ELITE: stunDelay = 140; stunChance = 88; break;
        default: stunDelay = 380; stunChance = 55; break;
    }
    cmd->buttons |= BUTTON_BLOCK;
    if ( !zeqAIStunEscapeDecided[clientNum]
        && level.time - zeqAIStunStartedAt[clientNum] >= stunDelay ) {
        zeqAIStunEscapeDecided[clientNum] = qtrue;
        stunRoll = ( level.time / 37 + clientNum * 71 ) % 100;
        if ( stunRoll < stunChance
            && (remaining >= 500 || (lowHealth && remaining >= 200))
            && ZEQ_AI_CanSpendDefensiveZ(bot, qtrue)) {
            cmd->buttons |= BUTTON_TELEPORT;
            cmd->rightmove = ( clientNum & 1 ) ? 127 : -127;
            ZEQ_AI_MarkDefensiveZ(bot);
        }
    }
    return;
}
zeqAIStunStartedAt[clientNum] = 0;
zeqAIStunEscapeDecided[clientNum] = qfalse;
if (knockbackTime != 0) {
    ZEQ_AI_CombatReset(bot);
    ZEQ_AI_MemoryClear(bot);
    ZEQ_AI_HoldCurrentView(bot,cmd);
    cmd->buttons=BUTTON_ALT_ATTACK;
    return;
}

		/*
	* Mientras exista un lock-on válido, conservar ese objetivo.
	* Solamente buscar otro cuando no haya nadie fijado.
	*/
	if(g_ascendantBattleRoyale.integer && !g_ascendantPowerTournament.integer){
		playerState_t *ps=&bot->client->ps;
		vec3_t course;
		if(!(ps->bitFlags&(isDead|isCrashed|isUnconcious|usingMelee|usingWeapon|isGuiding|isTransforming|isStruggling|usingZanzoken))
			&& !ps->timers[tmFreeze] && !ps->powerLevel[plKiGrabTarget] && !ps->powerLevel[plKiGrabOwner]
			&& ps->weaponstate==WEAPON_READY && G_BRStormEscape(bot,course)){
			gentity_t *enemy=ZEQ_AI_GetLockedTarget(bot);
			if((!enemy || DistanceSquared(ps->origin,enemy->client->ps.origin)>900*900)
				&& (!reactiveAttacker || DistanceSquared(ps->origin,reactiveAttacker->client->ps.origin)>900*900)){
				if(ps->lockedTarget>0)ZEQ_AI_ClearUnexpectedLock(bot,enemy);
				ZEQ_AI_ClearCommittedTarget(bot);
				ZEQ_AI_HuntFlight(bot,cmd,course,qtrue);
				return;
			}
		}
	}
	if(zeqAIReviveNeedsRecovery[clientNum]) {
		int i; qboolean threatened=bot->client->ps.powerLevel[plDamageFromEnergy]>0
			|| bot->client->ps.powerLevel[plDamageFromMelee]>0;
		for(i=0;i<level.maxclients;i++) {
			gentity_t *e=&g_entities[i];
			if(e==bot || !e->inuse || !e->client || e->client->pers.connected!=CON_CONNECTED
				|| e->client->sess.sessionTeam==TEAM_SPECTATOR || e->client->ps.bitFlags & (isDead|isUnconcious)
				|| ZEQ_AI_AreAllies(bot,e)) continue;
			if(Distance(bot->client->ps.origin,e->client->ps.origin)<1200
				&& (e->client->ps.lockedTarget==clientNum+1 || e->client->ps.bitFlags & (usingMelee|usingWeapon))) threatened=qtrue;
		}
		if(!threatened) {
			ZEQ_AI_ClearCommittedTarget(bot);
			bot->client->ps.lockedTarget=0;bot->client->ps.lockedPlayer=NULL;bot->client->ps.lockedPosition=NULL;
			ZEQ_AI_StartPostCombatRecovery(bot);
			if(ZEQ_AI_RunPostCombatRecovery(bot,cmd)) return;
			if(!ZEQ_AI_NeedsPostCombatRecovery(bot)) zeqAIReviveNeedsRecovery[clientNum]=qfalse;
		}
	}
	if(!ZEQ_AI_ActiveHunter(bot) && socialOrder==ZEQ_AI_DIALOGUE_ORDER_NONE && !reactiveAttacker
		&& bot->client->ps.lockedTarget<=0 && !ZEQ_AI_NeedsPostCombatRecovery(bot)
		&& ZEQ_AI_DialogueSocialIdle(bot)) return;
	target = ZEQ_AI_GetLockedTarget( bot );
	committedTarget =
		ZEQ_AI_GetCommittedTarget( bot );
	if ( interruptedHelp && reactiveAttacker ) {
		if ( target && target != reactiveAttacker )
			ZEQ_AI_ClearUnexpectedLock( bot, target );
		target = NULL;
		committedTarget = NULL;
	}

	/*
	 * El lock-on de r1536 puede fijar a un personaje que se cruzó
	 * delante del bot. Si ya había elegido rival, rechazar ese
	 * cambio accidental y conservar el compromiso anterior.
	 */
	if ( target ) {
		if (
			committedTarget
			&& committedTarget != target
		) {
			ZEQ_AI_ClearUnexpectedLock(
				bot,
				target
			);

			target = NULL;
		} else {
			ZEQ_AI_CommitTarget(
				bot,
				target
			);
		}
	}

	/*
	 * Una amenaza registrada no obliga a abandonar un duelo valido.
	 * Alerta y ayuda ya registraron al agresor arriba. Solo adoptar
	 * otro rival si GetCommittedTarget libero el compromiso o si este
	 * agresor realmente impacto al bot; un lock ajeno por si solo no basta.
	 */
	if ( reactiveAttacker
		&& ( !committedTarget || committedTarget == reactiveAttacker
			|| ZEQ_AI_TookDamageFrom(bot,reactiveAttacker) ) ) {
		if (
			target
			&& target != reactiveAttacker
		) {
			ZEQ_AI_ClearUnexpectedLock(
				bot,
				target
			);
		}

		if (
			committedTarget
			!= reactiveAttacker
		) {
			ZEQ_AI_CombatReset( bot );
			ZEQ_AI_MemoryClear( bot );
		}

		target = reactiveAttacker;
		committedTarget = reactiveAttacker;

		ZEQ_AI_CommitTarget(
			bot,
			reactiveAttacker
		);

		/*
		 * Ser atacado interrumpe inmediatamente cualquier descanso
		 * postcombate. El bot podrá reiniciarlo cuando quede libre.
		 */
		if (
			clientNum >= 0
			&& clientNum < MAX_CLIENTS
		) {
			zeqAIPostCombatRecoveryActive[clientNum] =
				qfalse;

			zeqAIPostCombatReadyToRecharge[clientNum] =
				qfalse;

			zeqAIPostCombatHealingFinished[clientNum] =
				qfalse;

			zeqAIPostCombatRecoveryCompleted[clientNum] =
				qfalse;

			zeqAIPostCombatRecoveryPhase[clientNum] =
				ZEQ_AI_RECOVERY_IDLE;

			/* Si el perseguidor sigue atacando, exigir otra ventana segura
			 * completa antes de intentar curarse de nuevo. */
			if ( zeqAIFleeRecoveryActive[clientNum]
				&& (!zeqAIFleeAfterPursuit[clientNum]
					|| ZEQ_AI_TookDamageFrom(bot,reactiveAttacker)) ) {
				zeqAIFleeRecoverySafeSince[clientNum] = 0;
			}
		}
	}

	/* Re-read social intent after recovery/target selection. Support has
	 * already yielded to the interceptor before any recovery early return. */
	orderIssuer = NULL;
	socialOrder =
		ZEQ_AI_DialogueGetOrder(
			bot,
			&orderIssuer
		);
	/* Competitive duels must not inherit persistent FOLLOW/WAIT chat orders. */
	if ( g_ascendantRounds.integer && g_ascendantTeamDuel.integer
		&& (
			socialOrder == ZEQ_AI_DIALOGUE_ORDER_FOLLOW
			|| socialOrder == ZEQ_AI_DIALOGUE_ORDER_WAIT
		) ) {
		ZEQ_AI_DialogueClearOrder( bot );
		socialOrder = ZEQ_AI_DIALOGUE_ORDER_NONE;
		orderIssuer = NULL;
	}

	if (ASC_TournamentEnabled() || g_ascendantPowerTournament.integer) {
		zeqAIFleeRecoveryActive[clientNum]=qfalse;
		if (socialOrder==ZEQ_AI_DIALOGUE_ORDER_FLEE_RECOVER) {
			ZEQ_AI_DialogueClearOrder(bot);
			socialOrder=ZEQ_AI_DIALOGUE_ORDER_NONE;
		}
	} else {
		if (ZEQ_AI_RunSoarEscape(bot,cmd)) return;
		if (bot->client->ps.stats[stSoarPursuitTime]>0
			&& bot->client->ps.stats[stSoarPursuitTarget]>0
			&& bot->client->ps.stats[stSoarPursuitTarget]<=level.maxclients
			&& ZEQ_AI_RunSoarPursuit(bot,
				&g_entities[bot->client->ps.stats[stSoarPursuitTarget]-1],cmd)) return;
		if (!zeqAIFleeRecoveryActive[clientNum]
			&& socialOrder!=ZEQ_AI_DIALOGUE_ORDER_WAIT)
			ZEQ_AI_TryTacticalRetreat(bot,target?target:reactiveAttacker,personality,difficulty);

		/* Explicit retreat orders remain available independently of automatic policy. */
		if (
			!zeqAIFleeRecoveryActive[clientNum]
			&& socialOrder == ZEQ_AI_DIALOGUE_ORDER_FLEE_RECOVER
		) {
			ZEQ_AI_StartFleeRecovery(
				bot,
				target ? target : ( reactiveAttacker ? reactiveAttacker : orderIssuer ),
				qtrue
			);
		}

		if ( ZEQ_AI_RunFleeRecovery( bot, cmd ) ) {
			return;
		}
	}

	/*
	 * Las órdenes de transformación usan exactamente la entrada nativa
	 * del jugador. No se cambia el tier directamente: checkTier()
	 * conserva requisitos, costes, animaciones y límites del modelo.
	 */
	if (
		socialOrder == ZEQ_AI_DIALOGUE_ORDER_TRANSFORM
		&& clientNum >= 0
		&& clientNum < MAX_CLIENTS
	) {
		currentTier =
			bot->client->ps.powerLevel[plTierCurrent];

		canRaiseTier =
			currentTier >= 0
			&& currentTier < 7
			&& bot->client->tiers[currentTier + 1].exists
			&& bot->client->ps.powerLevel[plCurrent]
				>= bot->client->tiers[currentTier + 1].requirementCurrent
			&& bot->client->ps.powerLevel[plFatigue]
				>= bot->client->tiers[currentTier + 1].requirementFatigue
			&& bot->client->ps.powerLevel[plHealth]
				>= bot->client->tiers[currentTier + 1].requirementHealth
			&& bot->client->ps.powerLevel[plMaximum]
				>= bot->client->tiers[currentTier + 1].requirementMaximum
			&& bot->client->ps.powerLevel[plCurrent]
				>= bot->client->tiers[currentTier + 1].sustainCurrent
			&& bot->client->ps.powerLevel[plFatigue]
				>= bot->client->tiers[currentTier + 1].sustainFatigue
			&& bot->client->ps.powerLevel[plHealth]
				>= bot->client->tiers[currentTier + 1].sustainHealth
			&& bot->client->ps.powerLevel[plMaximum]
				>= bot->client->tiers[currentTier + 1].sustainMaximum;

		if (
			canRaiseTier
			&& bot->client->ps.timers[tmTransform] == 0
			&& bot->client->ps.weaponstate == WEAPON_READY
			&& !(
				bot->client->ps.bitFlags
					& (
						isDead
						| isUnconcious
						| isCrashed
						| isStruggling
						| usingZanzoken
						| usingMelee
					)
			)
		) {
			if (!bot->client->ps.powerLevel[plTierCharge]) {
				ZEQ_AI_CancelPowerStruggleChallenge(bot);
				ZEQ_AI_CombatReset(bot);
				ZEQ_AI_MemoryClear(bot);
			}
			if (ZEQ_AI_ChargeNextTier(&bot->client->ps,cmd))
				ZEQ_AI_DialogueClearOrder(bot);
			ZEQ_AI_HoldCurrentView(bot, cmd);
			return;
		}

		/*
		 * Mientras descarga una técnica, esperar a que el arma vuelva
		 * a READY. Si no existe un tier válido, devolver la autonomía.
		 */
		if ( !canRaiseTier ) {
			ZEQ_AI_DialogueClearOrder( bot );
			socialOrder = ZEQ_AI_DIALOGUE_ORDER_NONE;
			orderIssuer = NULL;
		} else {
			ZEQ_AI_HoldCurrentView( bot, cmd );
			return;
		}
	}

	if (
		socialOrder == ZEQ_AI_DIALOGUE_ORDER_HELP
		&& clientNum >= 0
		&& clientNum < MAX_CLIENTS
	) {
		zeqAIPostCombatRecoveryActive[clientNum] =
			qfalse;
		zeqAIPostCombatReadyToRecharge[clientNum] =
			qfalse;
		zeqAIPostCombatHealingFinished[clientNum] =
			qfalse;
		zeqAIPostCombatRecoveryCompleted[clientNum] =
			qfalse;
		zeqAIPostCombatRecoveryPhase[clientNum] =
			ZEQ_AI_RECOVERY_IDLE;
	}


/*
 * Si el rival anterior acaba de ser derrotado, intentar
 * recuperar vida antes de seleccionar al siguiente.
 */
if (
	socialOrder != ZEQ_AI_DIALOGUE_ORDER_HELP
	&&
	ZEQ_AI_RunPostCombatRecovery(
		bot,
		cmd
	)
) {
	return;
}

/*
 * ============================================================
 * ORDENES SOCIALES POR CHAT
 *
 * La recuperacion y el knockback tienen prioridad. Una vez que
 * el bot esta disponible puede seguir al jugador o esperar.
 * Ninguna de estas ordenes convierte al jugador en enemigo.
 * ============================================================
 */
teamThreat = NULL;

if (
	(
		socialOrder == ZEQ_AI_DIALOGUE_ORDER_FOLLOW
		|| socialOrder == ZEQ_AI_DIALOGUE_ORDER_HELP
	)
	&& orderIssuer
	&& ZEQ_AI_AreAllies( bot, orderIssuer )
) {
	teamThreat = ZEQ_AI_FindTeamThreat( bot );
}

/*
 * FOLLOW y HELP permiten abandonar temporalmente la formacion para
 * respaldar a cualquier companero que ya este en combate.
 */
if ( teamThreat ) {
	if ( target && target != teamThreat ) {
		ZEQ_AI_ClearUnexpectedLock(
			bot,
			target
		);
	}

	if ( committedTarget != teamThreat ) {
		ZEQ_AI_CombatReset( bot );
		ZEQ_AI_MemoryClear( bot );
	}

	target = teamThreat;
	committedTarget = teamThreat;

	ZEQ_AI_CommitTarget(
		bot,
		teamThreat
	);
}

/*
 * Una orden distinta cancela cualquier invitación social de
 * choque que haya quedado esperando la carga del jugador.
 */
if (
	socialOrder
		!= ZEQ_AI_DIALOGUE_ORDER_POWER_STRUGGLE
) {
	ZEQ_AI_CancelPowerStruggleChallenge( bot );
}

if (
	socialOrder != ZEQ_AI_DIALOGUE_ORDER_NONE
) {
	/*
	 * WAIT es una orden persistente y prioritaria. Un lock-on, una
	 * aproximación o un estado de arma no deben cancelarla.
	 *
	 * Si el bot recibe daño real, se defiende durante unos segundos
	 * y después vuelve automáticamente al lugar de espera.
	 */
	if (
		socialOrder == ZEQ_AI_DIALOGUE_ORDER_WAIT
	) {
		if (
			reactiveAttacker
			&& ZEQ_AI_TookDamageFrom(
				bot,
				reactiveAttacker
			)
		) {
			zeqAIWaitDefenseUntil[clientNum] =
				level.time
				+ ZEQ_AI_RETALIATION_DURATION;

			zeqAIWaitDefenseAttacker[clientNum] =
				(int)(
					reactiveAttacker
					- g_entities
				);
		}

		if (
			zeqAIWaitDefenseUntil[clientNum]
				<= level.time
			|| !reactiveAttacker
			|| zeqAIWaitDefenseAttacker[clientNum]
				!= (int)(
					reactiveAttacker
					- g_entities
				)
		) {
			if ( target ) {
				ZEQ_AI_ClearUnexpectedLock(
					bot,
					target
				);
			}

			ZEQ_AI_ClearCommittedTarget( bot );
			ZEQ_AI_CombatReset( bot );
			ZEQ_AI_MemoryClear( bot );

			zeqAIRecentAttackerClient[clientNum] =
				-1;

			zeqAIRecentAttackerUntil[clientNum] =
				0;

			zeqAIWaitDefenseUntil[clientNum] =
				0;

			zeqAIWaitDefenseAttacker[clientNum] =
				-1;

			cmd->forwardmove = 0;
			cmd->rightmove = 0;
			cmd->upmove = 0;
			cmd->buttons &=
				~(
					BUTTON_ATTACK
					| BUTTON_ALT_ATTACK
					| BUTTON_GESTURE
					| BUTTON_TELEPORT
					| BUTTON_BOOST
					| BUTTON_BLOCK
				);

			ZEQ_AI_HoldCurrentView(
				bot,
				cmd
			);
			return;
		}
	}

	/*
	 * Durante una invitación a choque, el lock-on, el movimiento,
	 * WEAPON_CHARGING, WEAPON_FIRING e incluso la aproximación melee
	 * del participante forman parte de la preparación esperada.
	 *
	 * Solamente el daño real cancela la invitación y permite que el
	 * bot pase a la defensa reactiva normal.
	 */
	if (
		socialOrder
			== ZEQ_AI_DIALOGUE_ORDER_POWER_STRUGGLE
		&& orderIssuer
		&& reactiveAttacker
		&& ZEQ_AI_TookDamageFrom(
			bot,
			reactiveAttacker
		)
	) {
		ZEQ_AI_CancelPowerStruggleChallenge( bot );
		ZEQ_AI_DialogueClearOrder( bot );
		socialOrder = ZEQ_AI_DIALOGUE_ORDER_NONE;
		orderIssuer = NULL;
	}

	/*
	 * FOLLOW conserva la conducta anterior: una agresión activa
	 * puede interrumpirlo para defenderse.
	 *
	 * WAIT con defensa activa también continúa hacia el combate,
	 * pero sin borrar al agresor que acaba de causar daño.
	 *
	 * POWER_STRUGGLE continúa cuando el único atacante detectado es
	 * el propio invitante y todavía no ha causado daño.
	 */
	if (
		socialOrder != ZEQ_AI_DIALOGUE_ORDER_WAIT
		&& !teamThreat
		&& (
			!reactiveAttacker
			|| (
				socialOrder
					== ZEQ_AI_DIALOGUE_ORDER_POWER_STRUGGLE
				&& orderIssuer
				&& reactiveAttacker == orderIssuer
			)
		)
	) {
	if ( target ) {
		ZEQ_AI_ClearUnexpectedLock(
			bot,
			target
		);

		target = NULL;
	}

	ZEQ_AI_CombatReset( bot );
	ZEQ_AI_MemoryClear( bot );

	if (
		socialOrder
			== ZEQ_AI_DIALOGUE_ORDER_POWER_STRUGGLE
		&& orderIssuer
	) {
		/*
		 * La invitación necesita una línea de tiro precisa. Fijar
		 * al jugador que emitió la orden sobre este bot, sin hacer
		 * que el bot lo trate como enemigo ni iniciar melee.
		 *
		 * lockedTarget usa clientNum + 1 en r1536.
		 */
		if (
			orderIssuer->client
			&& orderIssuer->client->sess.sessionTeam
				!= TEAM_SPECTATOR
			&& clientNum >= 0
			&& clientNum < MAX_CLIENTS
		) {
			orderIssuer->client->ps.lockedTarget =
				clientNum + 1;

			orderIssuer->client->ps.lockedPosition =
				&bot->r.currentOrigin;

			orderIssuer->client->ps.lockedPlayer =
				&bot->client->ps;

			bot->client->ps.bitFlags |= isTargeted;
		}

		/*
		 * El bot continúa apuntando manualmente para evitar que el
		 * lock-on social active por accidente el combate cuerpo a cuerpo.
		 */
		AI_AimAtTarget(
			bot,
			orderIssuer,
			cmd,
			direction
		);

		cmd->buttons &= ~BUTTON_GESTURE;

		if (
			ZEQ_AI_RunPowerStruggleChallenge(
				bot,
				orderIssuer,
				cmd
			)
		) {
			return;
		}

		/*
		 * La secuencia terminó, expiró o el personaje no tenía
		 * un beam utilizable. Recuperar autonomía en el próximo
		 * frame sin perder la memoria social.
		 */
		ZEQ_AI_CancelPowerStruggleChallenge( bot );
		ZEQ_AI_DialogueClearOrder( bot );
		return;
	}

	if (
		(
			socialOrder == ZEQ_AI_DIALOGUE_ORDER_FOLLOW
			|| socialOrder == ZEQ_AI_DIALOGUE_ORDER_HELP
		)
		&& orderIssuer
	) {
		AI_AimAtTarget(
			bot,
			orderIssuer,
			cmd,
			direction
		);

		/*
		 * Reutilizar navegacion, aura, obstaculos y Zanzoken,
		 * pero retirar el intento de lock-on al acompañante.
		 */
		AI_RunFollow(
			bot,
			orderIssuer,
			cmd,
			direction,
			qfalse
		);

		cmd->buttons &= ~BUTTON_GESTURE;
		cmd->buttons &= ~BUTTON_ATTACK;
		cmd->buttons &= ~BUTTON_ALT_ATTACK;
		return;
	}
	}
}

	/*
 * Encontrar un nuevo rival abre una nueva sesión de combate.
 * Cuando termine, el bot podrá recuperarse otra vez.
 */
if (
    target
    && clientNum >= 0
    && clientNum < MAX_CLIENTS
) {
    zeqAIPostCombatRecoveryCompleted[clientNum] =
        qfalse;
}

if ( !target ) {
	requestedTarget =
		ZEQ_AI_DialogueRequestedTarget( bot );

	if (
		requestedTarget
		&& ZEQ_AI_TargetUsableForBot(
			bot,
			requestedTarget
		)
	) {
		target = requestedTarget;

		/*
		 * Un desafío directo puede cambiar la elección previa
		 * mientras el bot todavía no tiene un lock-on válido.
		 */
		ZEQ_AI_CommitTarget(
			bot,
			target
		);
	}
}

if ( !target && bot->client->ps.lockedTarget > 0 ) {
	int lockedClientNum = bot->client->ps.lockedTarget - 1;
	if ( lockedClientNum >= 0 && lockedClientNum < level.maxclients ) {
		gentity_t *locked = &g_entities[lockedClientNum];
		if ( ZEQ_AI_TargetUsableForBot( bot, locked ) ) target = locked;
	}
}

if ( !target ) {
	target =
		ZEQ_AI_GetCommittedTarget( bot );
}

if ( !target ) {
	target = AI_FindNearestTarget( bot );

	if ( target ) {
		ZEQ_AI_CommitTarget(
			bot,
			target
		);
	}
}

{
    gentity_t *threat=ZEQ_AI_TruceTarget(bot,target);
    if (threat && threat!=target) {
        ZEQ_AI_ClearUnexpectedLock(bot,ZEQ_AI_GetLockedTarget(bot));
        ZEQ_AI_CombatReset(bot);
        ZEQ_AI_MemoryClear(bot);
        ZEQ_AI_CommitTarget(bot,threat);
        target=threat;
    }
}

/*
 * Ultima barrera de seguridad: ninguna ruta de seleccion, orden social
 * o lock-on residual puede convertir a un companero en enemigo.
 */
if (
	target
	&& ZEQ_AI_AreAllies( bot, target )
	&& !( g_gametype.integer == GT_STRUGGLE && !ZEQ_AI_BlackHunter(bot)
		&& !( target->r.svFlags & SVF_BOT ) )
	&& !( g_gametype.integer == GT_TOURNAMENT
		&& ASC_TournamentAllowedClient( (int)( bot - g_entities ) )
		&& ASC_TournamentAllowedClient( (int)( target - g_entities ) ) )
) {
	ZEQ_AI_ClearUnexpectedLock(
		bot,
		target
	);

	ZEQ_AI_ClearCommittedTarget( bot );
	ZEQ_AI_CombatReset( bot );
	ZEQ_AI_MemoryClear( bot );
	target = NULL;
}

	if ( !target ) {
    /*
     * Si el combate terminó porque el jugador murió,
     * desconectó o pasó a espectador, recuperarse antes
     * de comenzar a explorar.
     */
    ZEQ_AI_StartPostCombatRecovery( bot );

    if (
        ZEQ_AI_RunPostCombatRecovery(
            bot,
            cmd
        )
    ) {
        return;
    }

    ZEQ_AI_CombatReset( bot );
    ZEQ_AI_MemoryClear( bot );

    if(!ZEQ_AI_ActiveHunter(bot) && ZEQ_AI_DialogueSocialIdle(bot)) return;
    ZEQ_AI_RunExplore(
        bot,
        cmd
    );

    return;
}

	/*
 * Mantener actualizadas las referencias usadas por
 * el sistema de melee de r1536.
 */
if ( bot->client->ps.lockedTarget > 0 ) {
    bot->client->ps.lockedPosition =
        &target->r.currentOrigin;

    bot->client->ps.lockedPlayer =
        &target->client->ps;

    target->client->ps.bitFlags |=
        isTargeted;
}

	/* La huida con Espacio tiene prioridad sobre la seleccion normal de
	 * ataques. El golpe final lo ejecuta el servidor al entrar en la ventana
	 * de captura por proximidad. */
	if ( G_TopBotDetour(bot,target,cmd) ) return;
	if ( ZEQ_AI_RunSoarPursuit( bot, target, cmd ) ) {
		return;
	}

	AI_AimAtTarget(
		bot,
		target,
		cmd,
		direction
	);

    if ( G_BotChargedFollowInput(bot,target,cmd) ) return;
    if ( ASC_BotAuraKick(bot,target,cmd) ) return;
    if ( ZEQ_AI_RollKickInput(bot,target,cmd) ) return;
    if ( BG_DownChargeActive(&bot->client->ps) && ZEQ_AI_RunDownCharge(bot,target,cmd) ) return;
    if ( ZEQ_AI_ReactToPressure(bot,target,cmd) ) return;
    if ( ZEQ_AI_RunDownCharge(bot,target,cmd) ) return;
    if ( ZEQ_AI_TryGroundFinisher( bot, target, cmd ) ) return;

	/*
 * Sin fijado, seguir al objetivo e intentar fijarlo.
 */
if ( bot->client->ps.lockedTarget <= 0 ) {
    /* EV_MELEE_CHECK drops locks on crashed fighters. A visible, owned
     * downward knockdown can still be aimed at using ordinary free-view
     * weapon input; do not erase the finisher state while trying to relock. */
    if ( target->client->ps.knockBackDirection == 2
        && target->client->ps.persistant[PERS_ATTACKER] == clientNum
        && ( target->client->ps.bitFlags & isCrashed )
        && ZEQ_AI_CanPerceiveTarget( bot, target ) ) {
        ZEQ_AI_RunCombat( bot, target, cmd, direction );
        return;
    }
    /*
     * Todavía está siguiendo al objetivo.
     * La memoria de combate debe comenzar solamente
     * cuando exista un lock-on.
     */
    ZEQ_AI_CombatReset( bot );
    ZEQ_AI_MemoryClear( bot );

    AI_RunFollow(
        bot,
        target,
        cmd,
        direction,
        qtrue
    );

    /*
     * Cover a stationary reacquisition window if follow left no input.
     */
    ZEQ_AI_ApplyEliteCombatGuard(
        bot,
        cmd
    );

    return;
}

	/*
	* Con un objetivo fijado, entregar el control
	* al módulo de combate.
	*/
	if (difficulty->level == ZEQ_AI_DIFFICULTY_ELITE
        && ZEQ_AI_RespondToRepeatedLaunch(bot,target,cmd)) return;
	ZEQ_AI_RunCombat(
		bot,
		target,
		cmd,
		direction
	);

	ZEQ_AI_ApplyEliteCombatGuard(
		bot,
		cmd
	);
}

void ZEQ_AI_RunClient( gentity_t *bot ) {
	if (bot && bot->client && G_ClashBotInput(bot,&bot->client->pers.cmd)) return;
	ZEQ_AI_RunClientFrame(bot);
	if (bot && bot->client) {
		ZEQ_AI_CancelAbandonedPower(bot, &bot->client->pers.cmd);
	}
}
