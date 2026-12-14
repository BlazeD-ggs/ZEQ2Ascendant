#include "g_local.h"
#include "zeq_ai_combat.h"
#include "zeq_ai_personality.h"
#include "zeq_ai_difficulty.h"
#include "zeq_ai_memory.h"

#define G_Printf ZEQ_AI_DebugPrintf

/*
 * Estados del primer ciclo de combate.
 */
typedef enum {
    ZEQ_AI_COMBAT_ATTACK = 0,
    ZEQ_AI_COMBAT_RETREAT,
    ZEQ_AI_COMBAT_PAUSE
} zeqAICombatState_t;

/*
 * Cada cliente artificial conserva su propio estado.
 */
static zeqAICombatState_t
    zeqAICombatState[MAX_CLIENTS];

/*
 * Movimiento lateral de combate. Los niveles altos cambian de
 * flanco para no entrar y salir siempre por la misma linea.
 */
static int
    zeqAICombatStrafeDirection[MAX_CLIENTS];

static int
    zeqAINextCombatStrafeChangeTime[MAX_CLIENTS];


static int
    zeqAISustainedGuardRetreatUntil[MAX_CLIENTS];

static int
    zeqAISustainedGuardCooldownUntil[MAX_CLIENTS];

/*
 * Defensa reactiva de cada bot.
 */
static int
    zeqAIDefenseUntil[MAX_CLIENTS];

static int
    zeqAINextDefenseDecisionTime[MAX_CLIENTS];

static int zeqAIChargeThreatTarget[MAX_CLIENTS];
static int zeqAIChargeThreatSince[MAX_CLIENTS];
static int zeqAIChargeDefenseUntil[MAX_CLIENTS];
static int zeqAIChargeDefenseNext[MAX_CLIENTS];
static int zeqAIChargeDefenseSide[MAX_CLIENTS];

/*
 * Memoria de una defensa exitosa y su posible contraataque.
 */
static qboolean
    zeqAIWasTargetAttacking[MAX_CLIENTS];

/*
 * Momento en que comenzó la ofensiva que el bot está observando.
 * Se mantiene separado de la memoria de contraataque para que cada
 * dificultad tenga una demora defensiva real antes de reaccionar.
 */
static int
    zeqAIDefenseAttackTarget[MAX_CLIENTS];

static int
    zeqAIDefenseAttackStartTime[MAX_CLIENTS];

static qboolean
    zeqAIDefendedCurrentAttack[MAX_CLIENTS];

static int
    zeqAICounterAttackUntil[MAX_CLIENTS];

/*
 * Zanzoken defensivo controlado por teleportChance.
 */
static int
    zeqAITeleportUntil[MAX_CLIENTS];

static int
    zeqAINextTeleportDecisionTime[MAX_CLIENTS];

static int
    zeqAITeleportDirection[MAX_CLIENTS];

/*
 * Golpe cargado utilizado para lanzar al enemigo.
 */
static int
    zeqAIPowerAttackUntil[MAX_CLIENTS];

static int
    zeqAINextPowerAttackDecisionTime[MAX_CLIENTS];

/*
 * Lectura avanzada del triángulo melee de r1536:
 *
 * clic izquierdo > W
 * W > clic derecho
 * clic derecho > clic izquierdo
 */
typedef enum {
    ZEQ_AI_TRIANGLE_NONE = 0,
    ZEQ_AI_TRIANGLE_BAIT_POWER,
    ZEQ_AI_TRIANGLE_LEFT_HOLD,
    ZEQ_AI_TRIANGLE_LEFT_RELEASE,
    ZEQ_AI_TRIANGLE_LEFT_WAIT_SECOND,
    ZEQ_AI_TRIANGLE_LEFT_HOLD_SECOND,
    ZEQ_AI_TRIANGLE_LEFT_RELEASE_SECOND,
    ZEQ_AI_TRIANGLE_RIGHT_HOLD,
    ZEQ_AI_TRIANGLE_CADENCE_W,
    ZEQ_AI_TRIANGLE_W_COUNTER,
    ZEQ_AI_TRIANGLE_W_FINISHER
} zeqAITriangleState_t;

static zeqAITriangleState_t
    zeqAITriangleState[MAX_CLIENTS];

static int
    zeqAITriangleTarget[MAX_CLIENTS];

static int
    zeqAITriangleUntil[MAX_CLIENTS];

static int
    zeqAITriangleCooldownUntil[MAX_CLIENTS];

/*
 * Plan tactico que Elite construye observando varios intercambios.
 * No representa una pulsacion concreta: resume el habito rival que
 * debe explotar hasta que nuevas observaciones cambien la lectura.
 */
typedef enum {
    ZEQ_AI_ELITE_PLAN_OBSERVE = 0,
    ZEQ_AI_ELITE_PLAN_RIGHT_PRESSURE,
    ZEQ_AI_ELITE_PLAN_PUNISH_W,
    ZEQ_AI_ELITE_PLAN_PUNISH_LEFT,
    ZEQ_AI_ELITE_PLAN_PUNISH_EVADE
} zeqAIElitePlan_t;

static zeqAIElitePlan_t
    zeqAIElitePlan[MAX_CLIENTS];

static int zeqAIEliteModelTarget[MAX_CLIENTS];
static int zeqAIEliteWScore[MAX_CLIENTS];
static int zeqAIEliteLeftScore[MAX_CLIENTS];
static int zeqAIEliteRightScore[MAX_CLIENTS];
static int zeqAIEliteEvadeScore[MAX_CLIENTS];
static int zeqAIEliteLastModelSampleTime[MAX_CLIENTS];
static int zeqAIEliteLastModelDecayTime[MAX_CLIENTS];
static int zeqAIEliteLastRightPressTime[MAX_CLIENTS];
static int zeqAIEliteRightInterval[MAX_CLIENTS];
static int zeqAIEliteRightThreatUntil[MAX_CLIENTS];
static qboolean zeqAIEliteRightWasPressed[MAX_CLIENTS];

/*
 * Memoria breve para detectar objetivos pasivos y vulnerables.
 */
static int
    zeqAIVulnerableTarget[MAX_CLIENTS];

static int
    zeqAIVulnerableSince[MAX_CLIENTS];

/*
 * Persecución ofensiva de un objetivo lanzado.
 */
static int
    zeqAIOffensiveChaseTarget[MAX_CLIENTS];

static int
    zeqAIOffensiveChaseUntil[MAX_CLIENTS];

static int
    zeqAIOffensiveStrikeUntil[MAX_CLIENTS];

static qboolean
    zeqAIOffensiveChaseUsesZanzoken[MAX_CLIENTS];

/* La captura aérea lanza hacia abajo y puede terminar tmKnockback al tocar
 * suelo antes de que el bot recupere el control. Esta ventana conserva el
 * combo independientemente de ese temporizador físico. */
static int
    zeqAIOffensiveCaptureComboUntil[MAX_CLIENTS];

static int zeqAIComboObservedTarget[MAX_CLIENTS];
static int zeqAIComboObservedKnockback[MAX_CLIENTS];
static int zeqAIComboObservedDirection[MAX_CLIENTS];
static qboolean zeqAIComboObservedCrash[MAX_CLIENTS];
static int zeqAIComboDownTarget[MAX_CLIENTS];
static int zeqAIComboDownUntil[MAX_CLIENTS];
static qboolean zeqAIPowerThrowDown[MAX_CLIENTS];
static int zeqAIGroundFinisherLogAt[MAX_CLIENTS];
static int zeqAIGroundFinisherLogReason[MAX_CLIENTS];
static int zeqAIDownCrashOwner[MAX_CLIENTS];
static int zeqAIDownCrashUntil[MAX_CLIENTS];

void ZEQ_AI_RecordCrashDirection( int victimNum, int attackerNum, int direction ) {
    if ( victimNum < 0 || victimNum >= MAX_CLIENTS ) return;
    zeqAIDownCrashOwner[victimNum] = -1;
    zeqAIDownCrashUntil[victimNum] = 0;
    if ( direction != 2 || attackerNum < 0 || attackerNum >= MAX_CLIENTS
        || attackerNum == victimNum ) return;
    zeqAIDownCrashOwner[victimNum] = attackerNum;
    zeqAIDownCrashUntil[victimNum] = level.time + 6500;
    ZEQ_AI_ImportantPrintf( "ASC FINISHER impact victim=%d attacker=%d downward=1\n",
        victimNum, attackerNum );
}

void ZEQ_AI_ClearCrashHistory( int clientNum ) {
    int i;
    if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) return;
    for ( i = 0; i < MAX_CLIENTS; i++ ) {
        if ( i == clientNum || zeqAIDownCrashOwner[i] == clientNum ) {
            zeqAIDownCrashOwner[i] = -1;
            zeqAIDownCrashUntil[i] = 0;
        }
    }
}

static qboolean ZEQ_AI_IsOwnDownCrash( gentity_t *bot, gentity_t *target ) {
    int victimNum, attackerNum;
    if ( !bot || !target || !target->client ) return qfalse;
    victimNum = (int)( target - g_entities );
    attackerNum = (int)( bot - g_entities );
    return victimNum >= 0 && victimNum < MAX_CLIENTS
        && zeqAIDownCrashUntil[victimNum] > level.time
        && zeqAIDownCrashOwner[victimNum] == attackerNum;
}

/*
 * Transformaciones tácticas.
 */
static int
    zeqAINextTransformDecisionTime[MAX_CLIENTS];

static int
    zeqAITransformTargetTier[MAX_CLIENTS];

static int
    zeqAITransformPrepareUntil[MAX_CLIENTS];

/*
 * Ventana de cobertura obligatoria al terminar una transformación.
 * Evita que el primer frame disponible se convierta inmediatamente
 * en otro ataque y deje una apertura gratuita.
 */
static int
    zeqAIPostTransformGuardUntil[MAX_CLIENTS];

/*
 * Memoria de la transformación del objetivo.
 */
static int
    zeqAIObservedTargetClient[MAX_CLIENTS];

static int
    zeqAIObservedTargetTier[MAX_CLIENTS];

/*
 * Ventana durante la cual el bot puede responder
 * a la transformación del rival.
 */
static int
    zeqAIRivalTransformResponseUntil[MAX_CLIENTS];

/*
 * Momento a partir del cual el bot comprende y puede responder
 * a la transformacion observada. La dificultad controla esta
 * demora sin modificar las estadisticas del personaje.
 */
static int
    zeqAIRivalTransformResponseReadyTime[MAX_CLIENTS];

    /*
 * Ataques básicos de Ki a distancia.
 */
static int
    zeqAIKiAttackUntil[MAX_CLIENTS];

static int
    zeqAINextKiAttackDecisionTime[MAX_CLIENTS];

/*
 * Uso táctico del aura/boost.
 */
static int
    zeqAIBoostUntil[MAX_CLIENTS];

static int
    zeqAINextBoostTime[MAX_CLIENTS];

static int
    zeqAINextBoostTime[MAX_CLIENTS];

/*
 * Gestión de poder y fatiga.
 */
typedef enum {
    ZEQ_AI_ENERGY_NORMAL = 0,
    ZEQ_AI_ENERGY_RECOVER_FATIGUE,
    ZEQ_AI_ENERGY_CHARGE_POWER
} zeqAIEnergyState_t;

static zeqAIEnergyState_t
    zeqAIEnergyState[MAX_CLIENTS];

/* La fatiga baja ya no suspende el combate. Esta memoria aplica histéresis:
 * entra en conservación con la reserva crítica y sale tras recuperarse. */
static qboolean zeqAIFatigueConservation[MAX_CLIENTS];

/*
 * Si el rival alcanza a Elite mientras descansaba, esta ventana evita
 * que vuelva a elegir S en el frame siguiente y le permite defenderse.
 */
static int zeqAIEnergyCombatOverrideUntil[MAX_CLIENTS];

typedef enum {
    ZEQ_AI_GUARD_NONE = 0,
    ZEQ_AI_GUARD_PRESSURE,
    ZEQ_AI_GUARD_RETREAT,
    ZEQ_AI_GUARD_WAIT
} zeqAIGuardState_t;

static int
    zeqAICombatStateUntil[MAX_CLIENTS];

/*
 * Último estado de bloqueo observado en el objetivo.
 */
static qboolean
    zeqAITargetBlocking[MAX_CLIENTS];

static qboolean
    zeqAITargetBlockingKnown[MAX_CLIENTS];
/*
 * Control del ataque secundario contra una guardia.
 */
static int
    zeqAINextGuardAttackTime[MAX_CLIENTS];

static int
    zeqAIGuardAttackUntil[MAX_CLIENTS];

/*
 * Botones elegidos durante la presion desordenada de un bot facil.
 * Se conservan durante una pulsacion corta para evitar cambiar de
 * boton en cada frame.
 */
static int
    zeqAIGuardNoviceButtons[MAX_CLIENTS];

static zeqAIGuardState_t
    zeqAIGuardState[MAX_CLIENTS];

static int
    zeqAIGuardStateUntil[MAX_CLIENTS];

/*
 * Coordinación de beams y choques de poderes.
 *
 * La revisión 1536 crea el choque cuando colisionan dos
 * entidades ET_BEAMHEAD. Esas entidades proceden de técnicas
 * cuyo tipo efectivo es WPT_BEAM; la ranura concreta puede ser
 * distinta para cada personaje.
 */
typedef enum {
    ZEQ_AI_BEAM_MODE_NONE = 0,
    ZEQ_AI_BEAM_MODE_CHALLENGE,
    ZEQ_AI_BEAM_MODE_SOCIAL_INITIATOR,
    ZEQ_AI_BEAM_MODE_COMBAT_RESPONSE,
    ZEQ_AI_BEAM_MODE_COMBAT_INITIATOR,
    ZEQ_AI_BEAM_MODE_FINISHER
} zeqAIBeamMode_t;

typedef enum {
    ZEQ_AI_BEAM_STATE_IDLE = 0,
    ZEQ_AI_BEAM_STATE_WAIT_TARGET,
    ZEQ_AI_BEAM_STATE_SELECT,
    ZEQ_AI_BEAM_STATE_CHARGE,
    ZEQ_AI_BEAM_STATE_FIRED
} zeqAIBeamState_t;

typedef enum {
    ZEQ_AI_TARGET_BEAM_NONE = 0,
    ZEQ_AI_TARGET_BEAM_CHARGING,
    ZEQ_AI_TARGET_BEAM_FIRED
} zeqAITargetBeamPhase_t;

/*
 * Respuesta defensiva cuando el bot decide no aceptar
 * un choque de poderes.
 */
typedef enum {
    ZEQ_AI_BEAM_DEFENSE_NONE = 0,
    ZEQ_AI_BEAM_DEFENSE_EVADE_LEFT,
    ZEQ_AI_BEAM_DEFENSE_EVADE_RIGHT,
    ZEQ_AI_BEAM_DEFENSE_BLOCK,
    ZEQ_AI_BEAM_DEFENSE_ZANZOKEN_LEFT,
    ZEQ_AI_BEAM_DEFENSE_ZANZOKEN_RIGHT
} zeqAIBeamDefenseState_t;

static zeqAIBeamDefenseState_t
    zeqAIBeamDefenseState[MAX_CLIENTS];

static int
    zeqAIBeamDefenseTarget[MAX_CLIENTS];

static int
    zeqAIBeamDefenseUntil[MAX_CLIENTS];

/*
 * Después de bloquear un beam, el proyectil puede quedar detenido
 * delante del defensor durante unos instantes en r1536. Esta salida
 * lateral evita que el bot avance accidentalmente contra él.
 */
static int
    zeqAIBeamPostBlockEscapeUntil[MAX_CLIENTS];

static int
    zeqAIBeamPostBlockTeleportUntil[MAX_CLIENTS];

static int
    zeqAIBeamPostBlockDirection[MAX_CLIENTS];

static zeqAIBeamMode_t
    zeqAIBeamMode[MAX_CLIENTS];

static zeqAIBeamState_t
    zeqAIBeamState[MAX_CLIENTS];

static int
    zeqAIBeamTarget[MAX_CLIENTS];

static int
    zeqAIBeamSkill[MAX_CLIENTS];

static qboolean
    zeqAIBeamUsesAlt[MAX_CLIENTS];

static int
    zeqAIBeamSequenceUntil[MAX_CLIENTS];

static int
    zeqAIBeamReleaseNotBefore[MAX_CLIENTS];

static int
    zeqAIBeamFiredTime[MAX_CLIENTS];

static int
    zeqAIBeamDesiredCharge[MAX_CLIENTS];

static qboolean
    zeqAIBeamTargetFired[MAX_CLIENTS];

static int
    zeqAINextBeamDecisionTime[MAX_CLIENTS];

static int
    zeqAINextBeamInitiationTime[MAX_CLIENTS];

static int
    zeqAINextBeamResponseTime[MAX_CLIENTS];

/*
 * Impide que Elite intente convertir cada lanzamiento en un beam.
 * El remate energético es una decisión táctica, no un reemplazo del
 * combo de persecución con Zanzoken.
 */
static int
    zeqAINextEliteKnockbackBeamTime[MAX_CLIENTS];

/*
 * Decisión previa al choque de poderes.
 *
 * r1536 no permite encender ni apagar el aura después de que
 * isStruggling queda activo. Por eso el bot decide durante la
 * preparación si comprometerá fatiga adicional para potenciar
 * su beam durante todo el choque.
 */
static qboolean
    zeqAIBeamBoostDecisionMade[MAX_CLIENTS];

static qboolean
    zeqAIBeamCommitBoost[MAX_CLIENTS];

static qboolean
    zeqAIBeamStruggleAnnounced[MAX_CLIENTS];

/*
 * Memoria independiente de la secuencia del beam. Permite
 * reconocer el primer frame posterior a un choque aunque el
 * proyectil ya haya desaparecido.
 */
static qboolean
    zeqAIWasStruggling[MAX_CLIENTS];

//==================
//ZEQ_AI_CombatClientIndex
//==================
//
static int ZEQ_AI_CombatClientIndex(
    const gentity_t *bot
) {
    int clientNum;

    if ( !bot ) {
        return -1;
    }

    clientNum = (int)( bot - g_entities );

    if (
        clientNum < 0
        || clientNum >= MAX_CLIENTS
    ) {
        return -1;
    }

    return clientNum;
}


/*
==================
ZEQ_AI_TargetIsBlocking
==================
*/
static qboolean ZEQ_AI_TargetIsBlocking(
    const gentity_t *target
) {
    if (
        !target
        || !target->client
    ) {
        return qfalse;
    }

    if (
        target->client->ps.bitFlags
        & usingBlock
    ) {
        return qtrue;
    }

    return qfalse;
}


/* Ordinary evasion keeps one charge in reserve. Stun or a serious launch
 * may use it, but every defensive path shares a cooldown. */
qboolean ZEQ_AI_CanSpendDefensiveZ(gentity_t *bot, qboolean emergency) {
    const playerState_t *ps = &bot->client->ps;
    int skill = ZEQ_AI_DifficultyGet(bot)->level;
    /* Less experienced bots keep their reserve unless the danger is real. */
    int reserve = emergency ? 0 : skill <= ZEQ_AI_DIFFICULTY_NORMAL ? 2 : 1;
    return bot->client->aiDefensiveTeleportReadyAt <= level.time
        && (ps->states & canZanzoken)
        && ps->stats[stZanzokenCharges] > reserve
        && ps->powerLevel[plFatigue] > 1
        && !(ps->bitFlags & (isDead | isUnconcious | isCrashed | usingZanzoken));
}

void ZEQ_AI_MarkDefensiveZ(gentity_t *bot) {
    static const int cooldown[] = { 12500, 8000, 5500, 4500 };
    bot->client->aiDefensiveTeleportReadyAt = level.time + cooldown[ZEQ_AI_DifficultyGet(bot)->level];
}

static qboolean ZEQ_AI_AttackPointsAt(const gentity_t *bot, const gentity_t *target) {
    const playerState_t *attacker = &target->client->ps;
    vec3_t towardBot, forward;
    if (attacker->lockedTarget > 0) return attacker->lockedTarget == (int)(bot - g_entities) + 1;
    VectorSubtract(bot->client->ps.origin, attacker->origin, towardBot);
    if (VectorNormalize(towardBot) <= 1.0f) return qtrue;
    AngleVectors(attacker->viewangles, forward, NULL, NULL);
    return DotProduct(forward, towardBot) >= 0.78f;
}

static qboolean ZEQ_AI_HeavyStrikeThreat(const gentity_t *bot, const gentity_t *target) {
    const playerState_t *ps = &target->client->ps;
    int melee = ps->stats[stMeleeState];
    return (melee == stMeleeUsingPower
            || (melee == stMeleeChargingPower && ps->timers[tmMeleeCharge] >= 380)
            || (BG_DownChargeActive(ps) && ps->timers[tmMeleeCharge] >= ASC_DOWN_CHARGE_MS))
        && ZEQ_AI_AttackPointsAt(bot, target);
}

/*
==================
ZEQ_AI_TargetIsAttacking

Detecta estados melee ofensivos del rival.
==================
*/
static qboolean ZEQ_AI_TargetIsAttacking(
    const gentity_t *target
) {
    int meleeState;

    if (
        !target
        || !target->client
    ) {
        return qfalse;
    }

    meleeState =
        target->client->ps.stats[
            stMeleeState
        ];

    switch ( meleeState ) {
        case stMeleeAggressing:
        case stMeleeStartPower:
        case stMeleeStartAttack:
        case stMeleeUsingSpeed:
        case stMeleeUsingPower:
        case stMeleeUsingStun:
        case stMeleeUsingSpeedBreaker:
        case stMeleeUsingChargeBreaker:
        case stMeleeChargingPower:
        case stMeleeChargingDown:
        case stMeleeDownRelease:
        case stMeleeChargingStun:
            return qtrue;

        default:
            break;
    }

    return qfalse;
}


/*
==================
ZEQ_AI_TargetIsPassive

Detecta un objetivo que permanece quieto, descubierto
y sin realizar una acción ofensiva o evasiva.
==================
*/
static qboolean ZEQ_AI_TargetIsPassive(
    const gentity_t *target,
    qboolean targetBlocking,
    qboolean targetAttacking
) {
    const usercmd_t *targetCmd;

    if (
        !target
        || !target->client
        || targetBlocking
        || targetAttacking
    ) {
        return qfalse;
    }

    /*
     * El lanzamiento tendrá su propia estrategia.
     */
    if (
        target->client->ps.timers[tmKnockback]
        != 0
    ) {
        return qfalse;
    }

    /*
     * No confundir estados especiales con inactividad.
     */
    if (
        target->client->ps.bitFlags
        & (
            isCrashed
            | isUnconcious
            | isDead
            | isStruggling
            | isPreparing
            | usingZanzoken
        )
    ) {
        return qfalse;
    }

    targetCmd = &target->client->pers.cmd;

    /*
     * Cualquier movimiento indica que el rival está reaccionando.
     */
    if (
        targetCmd->forwardmove != 0
        || targetCmd->rightmove != 0
        || targetCmd->upmove != 0
    ) {
        return qfalse;
    }

    /*
     * Ataque, bloqueo, salto, impulso o evasión también
     * cancelan el estado de vulnerabilidad.
     */
    if (
        targetCmd->buttons
        & (
            BUTTON_ATTACK
            | BUTTON_ALT_ATTACK
            | BUTTON_BLOCK
            | BUTTON_TELEPORT
            | BUTTON_BOOST
            | BUTTON_JUMP
            | BUTTON_ROLL_LEFT
            | BUTTON_ROLL_RIGHT
            | BUTTON_GESTURE
        )
    ) {
        return qfalse;
    }

    /*
     * BUTTON_POWERLEVEL no se excluye deliberadamente:
     * cargar energía quieto es una oportunidad que el bot
     * también debería castigar.
     */
    return qtrue;
}


/*
==================
ZEQ_AI_TargetIsFleeingUnprotected

Detecta a un rival que aumenta distancia sin atacar ni protegerse. Bajo
lock-on, S es la señal más directa; la velocidad permite reconocer también
a quien se gira y escapa con W/aura.
==================
*/
static qboolean ZEQ_AI_TargetIsFleeingUnprotected(
    const gentity_t *target,
    qboolean targetBlocking,
    qboolean targetAttacking,
    const vec3_t direction
) {
    const usercmd_t *targetCmd;
    vec3_t awayDirection;

    if (
        !target
        || !target->client
        || targetBlocking
        || targetAttacking
        || target->client->ps.timers[tmKnockback] != 0
        || (
            target->client->ps.bitFlags
            & (
                isCrashed
                | isUnconcious
                | isDead
                | isStruggling
                | isPreparing
                | usingZanzoken
            )
        )
    ) {
        return qfalse;
    }

    targetCmd = &target->client->pers.cmd;

    /* Una acción defensiva real impide considerarlo una presa libre. */
    if (
        targetCmd->buttons
        & (
            BUTTON_ATTACK
            | BUTTON_ALT_ATTACK
            | BUTTON_BLOCK
            | BUTTON_TELEPORT
            | BUTTON_ROLL_LEFT
            | BUTTON_ROLL_RIGHT
        )
    ) {
        return qfalse;
    }

    /* Con lock-on, S sostenida representa retirada directa. */
    if ( targetCmd->forwardmove < -20 ) {
        return qtrue;
    }

    /*
     * Sin lock-on puede darse vuelta y escapar con W. Comparar su
     * velocidad con el vector bot->objetivo permite reconocerlo.
     */
    VectorCopy( direction, awayDirection );

    if ( VectorNormalize( awayDirection ) <= 0.0f ) {
        return qfalse;
    }

    return (
        DotProduct(
            target->client->ps.velocity,
            awayDirection
        ) > 90.0f
    );
}

/*
==================
ZEQ_AI_CombatScaleTime

Convierte un valor entre 0.0 y 1.0
en un tiempo entre minimum y maximum.
==================
*/
static int ZEQ_AI_CombatScaleTime(
    float value,
    int minimum,
    int maximum
) {
    float result;

    if ( value < 0.0f ) {
        value = 0.0f;
    }

    if ( value > 1.0f ) {
        value = 1.0f;
    }

    result =
        (float)minimum
        + value
        * (float)( maximum - minimum );

    return (int)result;
}


static int ZEQ_AI_EliteClampScore( int score ) {
    if ( score < 0 ) {
        return 0;
    }

    if ( score > 24 ) {
        return 24;
    }

    return score;
}


static void ZEQ_AI_ResetEliteOpponentModel(
    int clientNum,
    int targetClientNum
) {
    if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
        return;
    }

    zeqAIEliteModelTarget[clientNum] = targetClientNum;
    zeqAIElitePlan[clientNum] = ZEQ_AI_ELITE_PLAN_OBSERVE;
    zeqAIEliteWScore[clientNum] = 0;
    zeqAIEliteLeftScore[clientNum] = 0;
    zeqAIEliteRightScore[clientNum] = 0;
    zeqAIEliteEvadeScore[clientNum] = 0;
    zeqAIEliteLastModelSampleTime[clientNum] = 0;
    zeqAIEliteLastModelDecayTime[clientNum] = level.time;
    zeqAIEliteLastRightPressTime[clientNum] = 0;
    zeqAIEliteRightInterval[clientNum] = 0;
    zeqAIEliteRightThreatUntil[clientNum] = 0;
    zeqAIEliteRightWasPressed[clientNum] = qfalse;
}


/*
 * Aprende el patron dominante del rival. El muestreo y la decadencia
 * impiden que un solo boton aislado dicte toda la pelea: Elite necesita
 * observar varios intercambios y puede cambiar de plan si cambia el rival.
 */
static void ZEQ_AI_UpdateEliteOpponentModel(
    gentity_t *target,
    int clientNum,
    int targetClientNum,
    qboolean targetUsingW,
    qboolean targetUsingLeft,
    qboolean targetUsingRight,
    qboolean targetUsingEvade
) {
    int interval;
    int bestScore;

    if (
        !target
        || !target->client
        || clientNum < 0
        || clientNum >= MAX_CLIENTS
    ) {
        return;
    }

    if (
        zeqAIEliteModelTarget[clientNum]
        != targetClientNum
    ) {
        ZEQ_AI_ResetEliteOpponentModel(
            clientNum,
            targetClientNum
        );
    }

    /* Registrar el ritmo real de cada clic derecho, no cada frame. */
    if (
        targetUsingRight
        && !zeqAIEliteRightWasPressed[clientNum]
    ) {
        if ( zeqAIEliteLastRightPressTime[clientNum] > 0 ) {
            interval =
                level.time
                - zeqAIEliteLastRightPressTime[clientNum];

            if ( interval >= 450 && interval <= 2600 ) {
                if ( zeqAIEliteRightInterval[clientNum] > 0 ) {
                    zeqAIEliteRightInterval[clientNum] =
                        (
                            zeqAIEliteRightInterval[clientNum]
                            + interval
                        ) / 2;
                } else {
                    zeqAIEliteRightInterval[clientNum] = interval;
                }
            }
        }

        zeqAIEliteLastRightPressTime[clientNum] = level.time;
        zeqAIEliteRightThreatUntil[clientNum] =
            level.time + 2400;
    }

    zeqAIEliteRightWasPressed[clientNum] =
        targetUsingRight;

    /* Perder gradualmente una lectura antigua. */
    if (
        level.time
        - zeqAIEliteLastModelDecayTime[clientNum]
        >= 2200
    ) {
        zeqAIEliteWScore[clientNum] =
            zeqAIEliteWScore[clientNum] * 2 / 3;
        zeqAIEliteLeftScore[clientNum] =
            zeqAIEliteLeftScore[clientNum] * 2 / 3;
        zeqAIEliteRightScore[clientNum] =
            zeqAIEliteRightScore[clientNum] * 2 / 3;
        zeqAIEliteEvadeScore[clientNum] =
            zeqAIEliteEvadeScore[clientNum] * 2 / 3;
        zeqAIEliteLastModelDecayTime[clientNum] = level.time;
    }

    if (
        level.time
        - zeqAIEliteLastModelSampleTime[clientNum]
        >= 110
    ) {
        /* El derecho tiene prioridad sobre W cuando ambos coinciden. */
        if ( targetUsingRight ) {
            zeqAIEliteRightScore[clientNum] += 3;
        } else if ( targetUsingLeft ) {
            zeqAIEliteLeftScore[clientNum] += 2;
        } else if ( targetUsingEvade ) {
            zeqAIEliteEvadeScore[clientNum] += 2;
        } else if ( targetUsingW ) {
            zeqAIEliteWScore[clientNum] += 1;
        }

        zeqAIEliteWScore[clientNum] =
            ZEQ_AI_EliteClampScore(
                zeqAIEliteWScore[clientNum]
            );
        zeqAIEliteLeftScore[clientNum] =
            ZEQ_AI_EliteClampScore(
                zeqAIEliteLeftScore[clientNum]
            );
        zeqAIEliteRightScore[clientNum] =
            ZEQ_AI_EliteClampScore(
                zeqAIEliteRightScore[clientNum]
            );
        zeqAIEliteEvadeScore[clientNum] =
            ZEQ_AI_EliteClampScore(
                zeqAIEliteEvadeScore[clientNum]
            );
        zeqAIEliteLastModelSampleTime[clientNum] = level.time;
    }

    /* Elegir un plan estable a partir del patron acumulado. */
    bestScore = zeqAIEliteWScore[clientNum];
    zeqAIElitePlan[clientNum] = ZEQ_AI_ELITE_PLAN_OBSERVE;

    if (
        (
            zeqAIEliteRightScore[clientNum] >= 4
            || (
                zeqAIEliteRightInterval[clientNum] >= 700
                && zeqAIEliteRightInterval[clientNum] <= 2300
            )
        )
        && (
            zeqAIEliteRightScore[clientNum] >= bestScore
            || zeqAIEliteRightThreatUntil[clientNum]
                > level.time
        )
    ) {
        zeqAIElitePlan[clientNum] =
            ZEQ_AI_ELITE_PLAN_RIGHT_PRESSURE;
        bestScore = zeqAIEliteRightScore[clientNum];
    }

    if (
        zeqAIEliteLeftScore[clientNum] >= 4
        && zeqAIEliteLeftScore[clientNum] > bestScore
    ) {
        zeqAIElitePlan[clientNum] =
            ZEQ_AI_ELITE_PLAN_PUNISH_LEFT;
        bestScore = zeqAIEliteLeftScore[clientNum];
    }

    if (
        zeqAIEliteEvadeScore[clientNum] >= 4
        && zeqAIEliteEvadeScore[clientNum] > bestScore
    ) {
        zeqAIElitePlan[clientNum] =
            ZEQ_AI_ELITE_PLAN_PUNISH_EVADE;
        bestScore = zeqAIEliteEvadeScore[clientNum];
    }

    if (
        zeqAIEliteWScore[clientNum] >= 4
        && zeqAIEliteWScore[clientNum] >= bestScore
        && zeqAIEliteRightThreatUntil[clientNum]
            <= level.time
    ) {
        zeqAIElitePlan[clientNum] =
            ZEQ_AI_ELITE_PLAN_PUNISH_W;
    }
}


/*
==================
ZEQ_AI_RunEliteMeleeTriangle

Elite no elige botones al azar cuando reconoce el estado melee rival.
Ejecuta la respuesta que corresponde al triángulo de r1536 y conserva
la pulsación/release el tiempo necesario para que PM_Melee la procese.
==================
*/
static qboolean ZEQ_AI_RunEliteMeleeTriangle(
    gentity_t *bot,
    gentity_t *target,
    usercmd_t *cmd,
    const vec3_t direction,
    float distanceSquared,
    const zeqAIDifficulty_t *difficulty,
    int clientNum
) {
    int targetClientNum;
    int targetMeleeState;
    int ownMeleeState;
    qboolean targetUsingW;
    qboolean targetUsingLeft;
    qboolean targetUsingRight;
    qboolean targetUsingEvade;
    int predictedRightTime;
    int predictedRightLead;

    if (
        !bot
        || !bot->client
        || !target
        || !target->client
        || !cmd
        || !difficulty
        || clientNum < 0
        || clientNum >= MAX_CLIENTS
    ) {
        return qfalse;
    }

    targetClientNum = (int)( target - g_entities );

    targetMeleeState =
        target->client->ps.stats[stMeleeState];
    ownMeleeState =
        bot->client->ps.stats[stMeleeState];

    targetUsingRight =
        targetMeleeState == stMeleeChargingPower
        || targetMeleeState == stMeleeUsingPower
        || targetMeleeState == stMeleeStartPower
        || targetMeleeState == stMeleeUsingChargeBreaker
        || targetMeleeState == stMeleeChargingDown
        || targetMeleeState == stMeleeDownRelease;

    targetUsingLeft =
        targetMeleeState == stMeleeChargingStun
        || targetMeleeState == stMeleeUsingStun
        || targetMeleeState == stMeleeUsingSpeedBreaker;

    targetUsingEvade =
        targetMeleeState == stMeleeDegressing
        || targetMeleeState == stMeleeUsingEvade;

    targetUsingW =
        targetMeleeState == stMeleeAggressing
        || targetMeleeState == stMeleeStartAttack
        || targetMeleeState == stMeleeUsingSpeed;

    if (
        difficulty->level
        == ZEQ_AI_DIFFICULTY_ELITE
    ) {
        ZEQ_AI_UpdateEliteOpponentModel(
            target,
            clientNum,
            targetClientNum,
            targetUsingW,
            targetUsingLeft,
            targetUsingRight,
            targetUsingEvade
        );
    }

    if (
        difficulty->level
            != ZEQ_AI_DIFFICULTY_ELITE
        || distanceSquared > ( 82.0f * 82.0f )
        || target->client->ps.timers[tmKnockback] != 0
        || bot->client->ps.timers[tmKnockback] != 0
        || bot->client->ps.timers[tmFreeze] > 0
        || bot->client->ps.weaponstate != WEAPON_READY
        || (
            bot->client->ps.bitFlags
            & (
                isStruggling
                | usingZanzoken
                | isPreparing
                | usingAlter
            )
        )
    ) {
        if (
            zeqAITriangleTarget[clientNum]
                != targetClientNum
        ) {
            zeqAITriangleState[clientNum] =
                ZEQ_AI_TRIANGLE_NONE;
            zeqAITriangleTarget[clientNum] =
                targetClientNum;
            zeqAITriangleUntil[clientNum] = 0;
        }

        return qfalse;
    }

    if (
        zeqAITriangleTarget[clientNum]
            != targetClientNum
    ) {
        zeqAITriangleState[clientNum] =
            ZEQ_AI_TRIANGLE_NONE;
        zeqAITriangleTarget[clientNum] =
            targetClientNum;
        zeqAITriangleUntil[clientNum] = 0;
        zeqAITriangleCooldownUntil[clientNum] = 0;
    }

    /*
     * Respuesta de máxima prioridad contra la táctica competitiva más
     * fuerte de r1536: mantener W y cargar clic derecho periódicamente.
     *
     * Antes Elite reconocía el patrón, pero se quedaba quieto con CTRL.
     * Eso permitía que el rival siguiera cobrando daño a la guardia. En
     * cuanto aparece W + clic derecho, Elite mantiene CTRL y entra con W
     * durante toda la ventana de carga para arrebatar la ofensiva.
     */
    if (
        targetUsingW
        && targetUsingRight
        && zeqAITriangleState[clientNum]
            != ZEQ_AI_TRIANGLE_W_FINISHER
    ) {
        zeqAITriangleState[clientNum] =
            ZEQ_AI_TRIANGLE_CADENCE_W;
        zeqAITriangleUntil[clientNum] =
            level.time + 760;

        cmd->forwardmove = 127;
        cmd->rightmove = 0;

        if ( direction[2] > 50.0f ) {
            cmd->upmove = 127;
        } else if ( direction[2] < -50.0f ) {
            cmd->upmove = -127;
        }

        cmd->buttons &=
            ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
        cmd->buttons |= BUTTON_BLOCK;
        return qtrue;
    }

    /*
     * Después de observar dos pulsaciones, anticipar el siguiente clic
     * derecho. Elite entra con W un poco antes del momento calculado;
     * así no depende de recibir primero el golpe para reaccionar.
     */
    if (
        zeqAITriangleState[clientNum]
            == ZEQ_AI_TRIANGLE_NONE
        && targetUsingW
        && zeqAIEliteLastRightPressTime[clientNum] > 0
        && zeqAIEliteRightInterval[clientNum] >= 700
        && zeqAIEliteRightInterval[clientNum] <= 2300
        && (
            zeqAIElitePlan[clientNum]
                == ZEQ_AI_ELITE_PLAN_RIGHT_PRESSURE
            || zeqAIEliteRightThreatUntil[clientNum]
                > level.time
        )
    ) {
        predictedRightTime =
            zeqAIEliteLastRightPressTime[clientNum]
            + zeqAIEliteRightInterval[clientNum];

        while ( predictedRightTime + 280 < level.time ) {
            predictedRightTime +=
                zeqAIEliteRightInterval[clientNum];
        }

        predictedRightLead =
            predictedRightTime - level.time;

        if (
            predictedRightLead <= 190
            && predictedRightLead >= -280
        ) {
            zeqAITriangleState[clientNum] =
                ZEQ_AI_TRIANGLE_CADENCE_W;
            zeqAITriangleUntil[clientNum] =
                level.time + 760;

            cmd->forwardmove = 127;
            cmd->rightmove = 0;
            cmd->buttons &=
                ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
            cmd->buttons |= BUTTON_BLOCK;
            return qtrue;
        }
    }

    switch ( zeqAITriangleState[clientNum] ) {
        case ZEQ_AI_TRIANGLE_BAIT_POWER:
            /*
             * Permanecer quieto con CTRL frente a una patada cargada.
             * Si la patada termina contra la guardia, aprovechar el
             * freeze del atacante para entrar con W y contrapatada.
             */
            if (
                (
                    targetMeleeState == stMeleeUsingPower
                    || targetMeleeState == stMeleeStartPower
                    || targetMeleeState
                        == stMeleeUsingChargeBreaker
                )
                && target->client->ps.timers[tmFreeze] > 0
            ) {
                zeqAITriangleState[clientNum] =
                    ZEQ_AI_TRIANGLE_W_COUNTER;
                zeqAITriangleUntil[clientNum] =
                    level.time + 60;
                cmd->forwardmove = 127;
                cmd->rightmove = 0;
                cmd->buttons &=
                    ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
                cmd->buttons |= BUTTON_BLOCK;
                return qtrue;
            }

            if (
                targetMeleeState == stMeleeChargingPower
            ) {
                zeqAITriangleUntil[clientNum] =
                    level.time + 220;
                cmd->forwardmove = 0;
                cmd->rightmove = 0;
                cmd->upmove = 0;
                cmd->buttons &=
                    ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
                cmd->buttons |= BUTTON_BLOCK;
                return qtrue;
            }

            if (
                zeqAITriangleUntil[clientNum]
                > level.time
            ) {
                cmd->forwardmove = 0;
                cmd->rightmove = 0;
                cmd->buttons &=
                    ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
                cmd->buttons |= BUTTON_BLOCK;
                return qtrue;
            }

            zeqAITriangleState[clientNum] =
                ZEQ_AI_TRIANGLE_NONE;
            break;

        case ZEQ_AI_TRIANGLE_LEFT_HOLD:
            /*
             * Si aparece el clic derecho mientras Elite preparaba el
             * breaker contra W, abortar el izquierdo en este mismo
             * frame. Continuarlo regalaría exactamente la apertura del
             * triángulo melee que el rival está intentando explotar.
             */
            if (
                targetMeleeState == stMeleeChargingPower
            ) {
                zeqAITriangleState[clientNum] =
                    ZEQ_AI_TRIANGLE_BAIT_POWER;
                zeqAITriangleUntil[clientNum] =
                    level.time + 220;
                cmd->forwardmove = 0;
                cmd->rightmove = 0;
                cmd->upmove = 0;
                cmd->buttons &=
                    ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
                cmd->buttons |= BUTTON_BLOCK;
                return qtrue;
            }

            if (
                zeqAITriangleUntil[clientNum]
                > level.time
            ) {
                cmd->forwardmove = 0;
                cmd->rightmove = 0;
                cmd->buttons &= ~BUTTON_ALT_ATTACK;
                cmd->buttons |= BUTTON_ATTACK;
                return qtrue;
            }

            /* Soltar el clic crea el speed breaker. */
            zeqAITriangleState[clientNum] =
                ZEQ_AI_TRIANGLE_LEFT_RELEASE;
            zeqAITriangleUntil[clientNum] =
                level.time + 70;
            cmd->forwardmove = 0;
            cmd->rightmove = 0;
            cmd->buttons &=
                ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
            return qtrue;

        case ZEQ_AI_TRIANGLE_LEFT_RELEASE:
            if (
                targetMeleeState == stMeleeChargingPower
            ) {
                zeqAITriangleState[clientNum] =
                    ZEQ_AI_TRIANGLE_BAIT_POWER;
                zeqAITriangleUntil[clientNum] =
                    level.time + 220;
                cmd->forwardmove = 0;
                cmd->rightmove = 0;
                cmd->upmove = 0;
                cmd->buttons &=
                    ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
                cmd->buttons |= BUTTON_BLOCK;
                return qtrue;
            }

            if (
                zeqAITriangleUntil[clientNum]
                > level.time
            ) {
                cmd->forwardmove = 0;
                cmd->rightmove = 0;
                cmd->buttons &=
                    ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
                return qtrue;
            }

            /*
             * PM_Melee impone tmMeleeBreakerWait = 500 después del
             * primer speed breaker. No iniciar el segundo clic durante
             * ese bloqueo interno: el motor lo descartaría por completo.
             */
            zeqAITriangleState[clientNum] =
                ZEQ_AI_TRIANGLE_LEFT_WAIT_SECOND;
            zeqAITriangleUntil[clientNum] =
                level.time + 720;
            cmd->forwardmove = 0;
            cmd->rightmove = 0;
            cmd->buttons &=
                ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
            cmd->buttons |= BUTTON_BLOCK;
            return qtrue;

        case ZEQ_AI_TRIANGLE_LEFT_WAIT_SECOND:
            /* Una patada rival tiene prioridad sobre el segundo toque. */
            if (
                targetMeleeState == stMeleeChargingPower
            ) {
                zeqAITriangleState[clientNum] =
                    ZEQ_AI_TRIANGLE_BAIT_POWER;
                zeqAITriangleUntil[clientNum] =
                    level.time + 220;
                cmd->forwardmove = 0;
                cmd->rightmove = 0;
                cmd->upmove = 0;
                cmd->buttons &=
                    ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
                cmd->buttons |= BUTTON_BLOCK;
                return qtrue;
            }

            /* Si ya no insiste con W/S, no desperdiciar otro breaker. */
            if ( !targetUsingW && !targetUsingEvade ) {
                zeqAITriangleState[clientNum] =
                    ZEQ_AI_TRIANGLE_NONE;
                zeqAITriangleCooldownUntil[clientNum] =
                    level.time + 80;
                break;
            }

            if (
                bot->client->ps.timers[tmMeleeBreakerWait] > 0
                && zeqAITriangleUntil[clientNum] > level.time
            ) {
                cmd->forwardmove = 0;
                cmd->rightmove = 0;
                cmd->buttons &=
                    ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
                cmd->buttons |= BUTTON_BLOCK;
                return qtrue;
            }

            if (
                bot->client->ps.timers[tmMeleeBreakerWait] <= 0
            ) {
                zeqAITriangleState[clientNum] =
                    ZEQ_AI_TRIANGLE_LEFT_HOLD_SECOND;
                zeqAITriangleUntil[clientNum] =
                    level.time + 120;
                cmd->forwardmove = 0;
                cmd->rightmove = 0;
                cmd->buttons &= ~BUTTON_ALT_ATTACK;
                cmd->buttons |= BUTTON_ATTACK;
                return qtrue;
            }

            zeqAITriangleState[clientNum] =
                ZEQ_AI_TRIANGLE_NONE;
            zeqAITriangleCooldownUntil[clientNum] =
                level.time + 80;
            break;

        case ZEQ_AI_TRIANGLE_LEFT_HOLD_SECOND:
            if (
                zeqAITriangleUntil[clientNum]
                > level.time
            ) {
                cmd->forwardmove = 0;
                cmd->rightmove = 0;
                cmd->buttons &= ~BUTTON_ALT_ATTACK;
                cmd->buttons |= BUTTON_ATTACK;
                return qtrue;
            }

            zeqAITriangleState[clientNum] =
                ZEQ_AI_TRIANGLE_LEFT_RELEASE_SECOND;
            zeqAITriangleUntil[clientNum] =
                level.time + 70;
            cmd->forwardmove = 0;
            cmd->rightmove = 0;
            cmd->buttons &=
                ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
            return qtrue;

        case ZEQ_AI_TRIANGLE_LEFT_RELEASE_SECOND:
            if (
                zeqAITriangleUntil[clientNum]
                > level.time
            ) {
                cmd->forwardmove = 0;
                cmd->rightmove = 0;
                cmd->buttons &=
                    ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
                return qtrue;
            }

            zeqAITriangleState[clientNum] =
                ZEQ_AI_TRIANGLE_NONE;
            zeqAITriangleCooldownUntil[clientNum] =
                level.time + 80;
            break;

        case ZEQ_AI_TRIANGLE_RIGHT_HOLD:
            if (
                zeqAITriangleUntil[clientNum]
                > level.time
            ) {
                cmd->forwardmove = 0;
                cmd->rightmove = 0;
                cmd->buttons &= ~BUTTON_ATTACK;
                cmd->buttons |= BUTTON_ALT_ATTACK;
                return qtrue;
            }

            zeqAITriangleState[clientNum] =
                ZEQ_AI_TRIANGLE_NONE;
            zeqAITriangleCooldownUntil[clientNum] =
                level.time + 300;
            break;

        case ZEQ_AI_TRIANGLE_CADENCE_W:
            /*
             * Mantener el contraavance durante toda la carga rival. El
             * bloqueo permanece activo para que un cambio de plan del
             * jugador no abra una ventana gratuita contra Elite.
             */
            if (
                zeqAITriangleUntil[clientNum]
                > level.time
            ) {
                cmd->forwardmove = 127;
                cmd->rightmove = 0;

                if ( direction[2] > 50.0f ) {
                    cmd->upmove = 127;
                } else if ( direction[2] < -50.0f ) {
                    cmd->upmove = -127;
                }

                cmd->buttons &=
                    ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
                cmd->buttons |= BUTTON_BLOCK;
                return qtrue;
            }

            /*
             * Tras arrebatar el clic derecho, convertir la apertura en
             * una patada cargada. No retrocede ni devuelve la iniciativa.
             */
            zeqAITriangleState[clientNum] =
                ZEQ_AI_TRIANGLE_W_FINISHER;
            zeqAITriangleUntil[clientNum] =
                level.time + 620;
            cmd->forwardmove = 0;
            cmd->rightmove = 0;
            cmd->buttons &= ~BUTTON_ATTACK;
            cmd->buttons |=
                BUTTON_ALT_ATTACK | BUTTON_BLOCK;
            return qtrue;

        case ZEQ_AI_TRIANGLE_W_COUNTER:
            if (
                zeqAITriangleUntil[clientNum]
                > level.time
            ) {
                cmd->forwardmove = 127;

                if ( direction[2] > 50.0f ) {
                    cmd->upmove = 127;
                } else if ( direction[2] < -50.0f ) {
                    cmd->upmove = -127;
                }

                cmd->buttons &=
                    ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
                cmd->buttons |= BUTTON_BLOCK;
                return qtrue;
            }

            /* Convertir la apertura de W en un lanzamiento. */
            zeqAITriangleState[clientNum] =
                ZEQ_AI_TRIANGLE_W_FINISHER;
            zeqAITriangleUntil[clientNum] =
                level.time + 580;
            cmd->forwardmove = 0;
            cmd->rightmove = 0;
            cmd->buttons &= ~BUTTON_ATTACK;
            cmd->buttons |= BUTTON_ALT_ATTACK;
            return qtrue;

        case ZEQ_AI_TRIANGLE_W_FINISHER:
            if (
                zeqAITriangleUntil[clientNum]
                > level.time
            ) {
                cmd->forwardmove = 0;
                cmd->rightmove = 0;
                cmd->buttons &= ~BUTTON_ATTACK;
                cmd->buttons |= BUTTON_ALT_ATTACK;
                return qtrue;
            }

            zeqAITriangleState[clientNum] =
                ZEQ_AI_TRIANGLE_NONE;
            zeqAITriangleCooldownUntil[clientNum] =
                level.time + 350;
            break;

        case ZEQ_AI_TRIANGLE_NONE:
        default:
            break;
    }

    if (
        zeqAITriangleCooldownUntil[clientNum]
        > level.time
        && !targetUsingRight
        && !targetUsingLeft
        && !targetUsingEvade
    ) {
        return qfalse;
    }

    /* No interrumpir un golpe cargado que el propio bot ya inició. */
    if (
        ownMeleeState == stMeleeChargingPower
        || ownMeleeState == stMeleeChargingStun
        || ownMeleeState == stMeleeUsingPower
        || ownMeleeState == stMeleeUsingStun
    ) {
        return qfalse;
    }

    /*
     * Una patada ya resuelta tiene prioridad absoluta. Si choco con
     * CTRL, el atacante queda congelado y se abre la contrapatada.
     */
    if (
        (
            targetMeleeState == stMeleeUsingPower
            || targetMeleeState == stMeleeStartPower
            || targetMeleeState
                == stMeleeUsingChargeBreaker
        )
        && target->client->ps.timers[tmFreeze] > 0
    ) {
        zeqAITriangleState[clientNum] =
            ZEQ_AI_TRIANGLE_W_COUNTER;
            zeqAITriangleUntil[clientNum] =
                level.time + 60;

        cmd->forwardmove = 127;
        cmd->buttons &=
            ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
        cmd->buttons |= BUTTON_BLOCK;
        return qtrue;
    }

    /*
     * No intentar clic izquierdo contra W si el mismo frame contiene
     * clic derecho. Elite se queda quieto con CTRL y hace fallar la
     * patada antes de contraatacar.
     */
    if (
        targetMeleeState == stMeleeChargingPower
    ) {
        zeqAITriangleState[clientNum] =
            ZEQ_AI_TRIANGLE_BAIT_POWER;
        zeqAITriangleUntil[clientNum] =
            level.time + 220;
        cmd->forwardmove = 0;
        cmd->rightmove = 0;
        cmd->upmove = 0;
        cmd->buttons &=
            ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
        cmd->buttons |= BUTTON_BLOCK;
        return qtrue;
    }

    /* Clic izquierdo corta S, igual que corta una evasión sostenida. */
    if (
        targetUsingEvade
        || (
            zeqAIElitePlan[clientNum]
                == ZEQ_AI_ELITE_PLAN_PUNISH_EVADE
            && targetMeleeState == stMeleeDegressing
        )
    ) {
        if (
            bot->client->ps.timers[tmMeleeBreakerWait] > 0
        ) {
            cmd->forwardmove = 0;
            cmd->rightmove = 0;
            cmd->buttons &=
                ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
            cmd->buttons |= BUTTON_BLOCK;
            return qtrue;
        }

        zeqAITriangleState[clientNum] =
            ZEQ_AI_TRIANGLE_LEFT_HOLD;
        zeqAITriangleUntil[clientNum] =
            level.time + 120;
        cmd->forwardmove = 0;
        cmd->rightmove = 0;
        cmd->buttons &= ~BUTTON_ALT_ATTACK;
        cmd->buttons |= BUTTON_ATTACK;
        return qtrue;
    }

    /* Clic derecho castiga el clic izquierdo repetido. */
    if ( targetUsingLeft ) {
        zeqAITriangleState[clientNum] =
            ZEQ_AI_TRIANGLE_RIGHT_HOLD;
        zeqAITriangleUntil[clientNum] =
            level.time + 650;
        cmd->forwardmove = 0;
        cmd->rightmove = 0;
        cmd->buttons &= ~BUTTON_ATTACK;
        cmd->buttons |= BUTTON_ALT_ATTACK;
        return qtrue;
    }

    if ( targetUsingW ) {
        if (targetMeleeState == stMeleeUsingSpeed && distanceSquared <= 64.0f * 64.0f
            && bot->client->ps.powerLevel[plFatigue] < bot->client->ps.powerLevel[plMaximum] / 2
            && zeqAIEliteRightThreatUntil[clientNum] <= level.time) {
            cmd->forwardmove = -127;
            cmd->rightmove = cmd->upmove = 0;
            cmd->buttons &= ~(BUTTON_ATTACK | BUTTON_ALT_ATTACK | BUTTON_BLOCK);
            return qtrue;
        }
        /*
         * Si ya reconoció clic derecho periódico, no muerde el cebo de
         * W: conserva CTRL inmóvil y espera la siguiente patada.
         */
        if (
            zeqAIElitePlan[clientNum]
                == ZEQ_AI_ELITE_PLAN_RIGHT_PRESSURE
            || zeqAIEliteRightThreatUntil[clientNum]
                > level.time
        ) {
            cmd->forwardmove = 0;
            cmd->rightmove = 0;
            cmd->buttons &=
                ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
            cmd->buttons |= BUTTON_BLOCK;
            return qtrue;
        }

        /*
         * Contra W puro responde desde la primera muestra. El doble
         * toque termina de frenar incluso el avance acelerado con aura.
         */
        if (
            zeqAIElitePlan[clientNum]
                == ZEQ_AI_ELITE_PLAN_PUNISH_W
            || zeqAIEliteWScore[clientNum] >= 1
        ) {
            if (
                bot->client->ps.timers[tmMeleeBreakerWait] > 0
            ) {
                cmd->forwardmove = 0;
                cmd->rightmove = 0;
                cmd->buttons &=
                    ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
                cmd->buttons |= BUTTON_BLOCK;
                return qtrue;
            }

            zeqAITriangleState[clientNum] =
                ZEQ_AI_TRIANGLE_LEFT_HOLD;
            zeqAITriangleUntil[clientNum] =
                level.time + 120;
            cmd->forwardmove = 0;
            cmd->rightmove = 0;
            cmd->buttons &= ~BUTTON_ALT_ATTACK;
            cmd->buttons |= BUTTON_ATTACK;
            return qtrue;
        }

        cmd->forwardmove = 0;
        cmd->rightmove = 0;
        cmd->buttons &=
            ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
        cmd->buttons |= BUTTON_BLOCK;
        return qtrue;
    }

    return qfalse;
}


/*
==================
ZEQ_AI_UpdateStruggleAftermath

Al terminar un choque, el bot no vuelve ciegamente al ciclo
normal. Con poca fatiga se retira para recuperarla; con una
reserva saludable aprovecha el momento y vuelve a presionar.
==================
*/
static void ZEQ_AI_UpdateStruggleAftermath(
    gentity_t *bot,
    int clientNum
) {
    const zeqAIPersonality_t *personality;
    float fatigueRatio;
    float recoveryThreshold;
    int maximumPower;
    int pressureDuration;

    if (
        !bot
        || !bot->client
        || clientNum < 0
        || clientNum >= MAX_CLIENTS
    ) {
        return;
    }

    /*
     * No conservar una transición antigua después de morir.
     */
    if (
        bot->client->ps.pm_type == PM_DEAD
        || (
            bot->client->ps.bitFlags
            & isDead
        )
    ) {
        zeqAIWasStruggling[clientNum] =
            qfalse;
        return;
    }

    if (
        bot->client->ps.bitFlags
        & isStruggling
    ) {
        zeqAIWasStruggling[clientNum] =
            qtrue;
        return;
    }

    if ( !zeqAIWasStruggling[clientNum] ) {
        return;
    }

    zeqAIWasStruggling[clientNum] =
        qfalse;

    personality =
        ZEQ_AI_PersonalityGet( bot );

    maximumPower =
        bot->client->ps.powerLevel[plMaximum];

    if ( maximumPower > 0 ) {
        fatigueRatio =
            (float)bot->client->ps.powerLevel[
                plFatigue
            ] / (float)maximumPower;
    } else {
        fatigueRatio = 1.0f;
    }

    /*
     * Los perfiles pacientes exigen una reserva mayor antes de
     * volver a entrar en combate.
     *
     * retreat 0.00 -> 42%
     * retreat 1.00 -> 60%
     */
    recoveryThreshold =
        0.42f + personality->retreat * 0.18f;

    if ( fatigueRatio < recoveryThreshold ) {
        zeqAIEnergyState[clientNum] = ZEQ_AI_ENERGY_NORMAL;
        zeqAIFatigueConservation[clientNum] = qtrue;

        zeqAIBoostUntil[clientNum] = 0;

        G_Printf(
            "ZEQ AI STRUGGLE: bot %d termina agotado (%d%%) y adopta combate defensivo\n",
            clientNum,
            (int)( fatigueRatio * 100.0f )
        );

        return;
    }

    pressureDuration =
        ZEQ_AI_CombatScaleTime(
            personality->aggression,
            650,
            1450
        );

    zeqAICombatState[clientNum] =
        ZEQ_AI_COMBAT_ATTACK;

    zeqAICombatStateUntil[clientNum] =
        level.time + pressureDuration;

    G_Printf(
        "ZEQ AI STRUGGLE: bot %d conserva %d%% de fatiga y presiona durante %d ms\n",
        clientNum,
        (int)( fatigueRatio * 100.0f ),
        pressureDuration
    );
}


/*
==================
ZEQ_AI_BeamResetSequence
==================
*/
static void ZEQ_AI_BeamResetSequence(
    int clientNum
) {
    if (
        clientNum < 0
        || clientNum >= MAX_CLIENTS
    ) {
        return;
    }

    zeqAIBeamMode[clientNum] =
        ZEQ_AI_BEAM_MODE_NONE;

    zeqAIBeamState[clientNum] =
        ZEQ_AI_BEAM_STATE_IDLE;

    zeqAIBeamTarget[clientNum] = -1;
    zeqAIBeamSkill[clientNum] = 0;
    zeqAIBeamUsesAlt[clientNum] = qfalse;
    zeqAIBeamSequenceUntil[clientNum] = 0;
    zeqAIBeamReleaseNotBefore[clientNum] = 0;
    zeqAIBeamFiredTime[clientNum] = 0;
    zeqAIBeamDesiredCharge[clientNum] = 0;
    zeqAIBeamTargetFired[clientNum] = qfalse;
    zeqAIBeamBoostDecisionMade[clientNum] = qfalse;
    zeqAIBeamCommitBoost[clientNum] = qfalse;
    zeqAIBeamStruggleAnnounced[clientNum] = qfalse;
}


/*
==================
ZEQ_AI_BeamEntityAlive
==================
*/
static qboolean ZEQ_AI_BeamEntityAlive(
    const gentity_t *entity,
    qboolean allowCrashTarget
) {
    if (
        !entity
        || !entity->inuse
        || !entity->client
        || entity->client->pers.connected
            != CON_CONNECTED
        || entity->client->sess.sessionTeam
            == TEAM_SPECTATOR
        || entity->client->ps.pm_type == PM_DEAD
        || (
            entity->client->ps.bitFlags
            & (
                isDead
                | isUnconcious
                | ( allowCrashTarget ? 0 : isCrashed )
            )
        )
    ) {
        return qfalse;
    }

    return qtrue;
}


/*
==================
ZEQ_AI_BeamSkillUsable

Comprueba que la ranura exista y que G_CheckSkills() la
considere utilizable en el estado actual del personaje.
==================
*/
static qboolean ZEQ_AI_BeamSkillUsable(
    const gentity_t *bot,
    int skill
) {
    int definedMask;
    int usableMask;

    if (
        !bot
        || !bot->client
        || skill < 1
        || skill > MAX_PLAYERWEAPONS
    ) {
        return qfalse;
    }

    definedMask = 1 << skill;
    usableMask = 1 << ( skill - 1 );

    if (
        !( bot->client->ps.stats[stSkills]
            & definedMask )
        || !( bot->client->ps.powerups[PW_SKILLS]
            & usableMask )
    ) {
        return qfalse;
    }

    return qtrue;
}


#include "zeq_ai_power.inc"

/*
==================
ZEQ_AI_BeamCandidateScore

Evalúa cada beam según su potencia, velocidad, coste, reservas
actuales y personalidad. No exige la misma ranura que utiliza
el rival porque cada personaje puede tener su técnica de choque
característica en un lugar diferente.
==================
*/
static int ZEQ_AI_BeamCandidateScore(
    const gentity_t *bot,
    const zeqAIPersonality_t *personality,
    const g_userWeapon_t *settings,
    int skill,
    int preferredSkill,
    qboolean alternate
) {
    const zeqAIDifficulty_t *difficulty;
    int score;
    int clientNum;
    int maximumPower;
    int damageValue;
    int damageWeight;
    int chargeReady;
    int chargeWork;
    int chargePenalty;
    int costChargeUnits;
    int costUnits;
    int conservationWeight;
    int resourcePenalty;
    int variation;
    float currentPowerRatio;
    float fatigueRatio;

    if (
        !bot
        || !bot->client
        || !personality
        || !settings
        || settings->general_type != WPT_BEAM
    ) {
        return -999999999;
    }

    difficulty = ZEQ_AI_DifficultyGet(
        (gentity_t *)bot
    );

    maximumPower =
        bot->client->ps.powerLevel[plMaximum];

    if ( maximumPower > 0 ) {
        currentPowerRatio =
            (float)bot->client->ps.powerLevel[
                plCurrent
            ] / (float)maximumPower;

        fatigueRatio =
            (float)bot->client->ps.powerLevel[
                plFatigue
            ] / (float)maximumPower;
    } else {
        currentPowerRatio = 1.0f;
        fatigueRatio = 1.0f;
    }

    damageValue =
        settings->damage_damage
        + settings->damage_multiplier;

    /*
     * Los perfiles agresivos y aficionados al Ki valoran más
     * el daño bruto. El resultado sigue siendo útil para perfiles
     * pacientes, pero deja de ser el único criterio.
     */
    damageWeight =
        55
        + (int)( personality->aggression * 25.0f )
        + (int)( personality->kiUsage * 20.0f );

    score =
        ( damageValue * damageWeight ) / 100;

    /*
     * canStruggle conserva una prioridad muy alta: un beam fuerte
     * que no pueda participar correctamente en el choque no debe
     * desplazar fácilmente a una técnica compatible.
     */
    if ( settings->canStruggle ) {
        score += 16000;
    }

    if (
        settings->general_bitflags
        & WPF_NEEDSCHARGE
    ) {
        score += 1200;
    }

    if (
        preferredSkill > 0
        && skill == preferredSkill
    ) {
        /*
         * Durante una respuesta, la misma ranura representa la
         * equivalencia temática configurada por el personaje:
         * Kamehameha y Gallit Gun, por ejemplo, ocupan la ranura 4.
         * La bonificación debe superar el ahorro de un beam básico.
         */
        score += 30000;
    }

    if ( !alternate ) {
        score += 150;
    }

    /*
     * Cuanto mayor sea reaction, más importancia tiene alcanzar
     * rápidamente el porcentaje mínimo de disparo.
     */
    chargeReady = settings->costs_chargeReady;

    if ( chargeReady <= 0 ) {
        chargeReady = 1;
    }

    chargeWork =
        settings->costs_chargeTime
        * chargeReady;

    chargePenalty =
        (
            chargeWork
            * (
                45
                + (int)(
                    personality->reaction
                    * 55.0f
                )
            )
        ) / 800;

    score -= chargePenalty;

    if (
        settings->general_bitflags
        & WPF_NEEDSCHARGE
    ) {
        costChargeUnits = chargeReady;
    } else {
        costChargeUnits = 1;
    }

    /*
     * Estimación del coste hasta que la técnica queda lista.
     * Los costes de vida y poder máximo reciben una penalización
     * mayor porque comprometen el resto del combate.
     */
    costUnits =
        settings->costs_powerLevel
            * costChargeUnits
        + settings->costs_fatigue * 40
        + settings->costs_health * 120
        + settings->costs_maximum * 180;

    conservationWeight =
        45
        + (int)(
            ( 1.0f - personality->kiUsage )
            * 35.0f
        )
        + (int)( personality->retreat * 20.0f );

    switch ( difficulty->level ) {
        case ZEQ_AI_DIFFICULTY_EASY:
            conservationWeight =
                ( conservationWeight * 55 ) / 100;
            break;

        case ZEQ_AI_DIFFICULTY_HARD:
            conservationWeight =
                ( conservationWeight * 120 ) / 100;
            break;

        case ZEQ_AI_DIFFICULTY_ELITE:
            conservationWeight =
                ( conservationWeight * 145 ) / 100;
            break;

        case ZEQ_AI_DIFFICULTY_NORMAL:
        default:
            break;
    }

    resourcePenalty =
        ( costUnits * conservationWeight ) / 100;

    /*
     * Con reservas bajas, la misma técnica deja de ser una buena
     * elección aunque siga siendo técnicamente utilizable.
     */
    if ( currentPowerRatio < 0.45f ) {
        resourcePenalty *= 2;
    } else if ( currentPowerRatio < 0.65f ) {
        resourcePenalty =
            ( resourcePenalty * 3 ) / 2;
    }

    if ( fatigueRatio < 0.40f ) {
        resourcePenalty =
            ( resourcePenalty * 3 ) / 2;
    }

    score -= resourcePenalty;

    /*
     * Pequeña variación determinista: técnicas de valor parecido
     * pueden alternarse sin producir decisiones completamente
     * aleatorias ni ignorar diferencias importantes.
     */
    clientNum = (int)( bot - g_entities );

    variation =
        (
            level.time / 1000
            + clientNum * 29
            + skill * 37
            + ( alternate ? 83 : 0 )
        ) % 251;

    score += variation;

    return score;
}


/*
==================
ZEQ_AI_FindBeamSkill

Busca dinámicamente en las seis ranuras primarias y secundarias.
La compatibilidad real de r1536 es WPT_BEAM, porque solamente
ese tipo genera ET_BEAMHEAD y puede entrar en beam struggle.
==================
*/
static qboolean ZEQ_AI_FindBeamSkill(
    gentity_t *bot,
    int preferredSkill,
    int *selectedSkill,
    qboolean *selectedAlt
) {
    g_userWeapon_t *primary;
    g_userWeapon_t *alternate;
    int clientNum;
    int skill;
    int score;
    int bestScore;
    int bestSkill;
    qboolean bestAlt;
    const zeqAIPersonality_t *personality;

    if ( selectedSkill ) {
        *selectedSkill = 0;
    }

    if ( selectedAlt ) {
        *selectedAlt = qfalse;
    }

    clientNum =
        ZEQ_AI_CombatClientIndex( bot );

    if ( clientNum < 0 ) {
        return qfalse;
    }

    personality =
        ZEQ_AI_PersonalityGet( bot );

    if ( !personality ) {
        return qfalse;
    }

    bestScore = -999999999;
    bestSkill = 0;
    bestAlt = qfalse;

    for (
        skill = 1;
        skill <= MAX_PLAYERWEAPONS;
        skill++
    ) {
        if (
            !ZEQ_AI_BeamSkillUsable(
                bot,
                skill
            )
        ) {
            continue;
        }

        primary =
            G_FindUserWeaponData(
                clientNum,
                skill
            );

        score =
            ZEQ_AI_BeamCandidateScore(
                bot,
                personality,
                primary,
                skill,
                preferredSkill,
                qfalse
            );

        if ( score > bestScore ) {
            bestScore = score;
            bestSkill = skill;
            bestAlt = qfalse;
        }

        if (
            !primary
            || !( primary->general_bitflags
                & WPF_ALTWEAPONPRESENT )
        ) {
            continue;
        }

        alternate =
            G_FindUserAltWeaponData(
                clientNum,
                skill
            );

        score =
            ZEQ_AI_BeamCandidateScore(
                bot,
                personality,
                alternate,
                skill,
                preferredSkill,
                qtrue
            );

        if ( score > bestScore ) {
            bestScore = score;
            bestSkill = skill;
            bestAlt = qtrue;
        }
    }

    if ( bestSkill <= 0 ) {
        return qfalse;
    }

    if ( selectedSkill ) {
        *selectedSkill = bestSkill;
    }

    if ( selectedAlt ) {
        *selectedAlt = bestAlt;
    }

    G_Printf(
        "ZEQ AI BEAM SELECT: bot %d elige ranura %d %s, valor tactico %d\n",
        clientNum,
        bestSkill,
        bestAlt ? "secundaria" : "primaria",
        bestScore
    );

    return qtrue;
}


/*
==================
ZEQ_AI_TargetBeamPhase

Reconoce únicamente una técnica WPT_BEAM real. De este modo
misiles, discos, campos y otros poderes no provocan respuestas
falsas aunque estén cargándose.
==================
*/
/* Ground contact for a crashed fighter can precede atopGround while the
 * shared movement still has usingFlight. Verify nearby walkable geometry. */
static qboolean ZEQ_AI_DownVictimOnFloor( gentity_t *target ) {
    vec3_t start, end;
    trace_t trace;
    if ( target->client->ps.bitFlags & atopGround ) return qtrue;
    VectorCopy( target->client->ps.origin, start );
    start[2] += target->r.mins[2] + 4.0f;
    VectorCopy( start, end );
    end[2] -= 16.0f;
    trap_Trace( &trace, start, NULL, NULL, end,
        (int)( target - g_entities ), MASK_SOLID );
    return !trace.startsolid && trace.fraction < 1.0f
        && trace.plane.normal[2] >= 0.70f;
}

/* Finisher impact budget, independent of the 900 ms duel invitation. */
static qboolean ZEQ_AI_FindTimedFinisher(
    gentity_t *bot, gentity_t *target, int *selectedSkill,
    qboolean *selectedAlt, int *selectedCharge
) {
    g_userWeapon_t *settings, *primary;
    vec3_t start, end, delta;
    trace_t trace;
    int clientNum, window, skill, alt, charge, chargeMs, arrivalMs;
    int score, bestScore;
    float distance, awaySpeed, closingSpeed;
    clientNum = ZEQ_AI_CombatClientIndex( bot );
    if ( clientNum < 0 ) return qfalse;
    if ( target->client->ps.bitFlags & isCrashed ) {
        window = abs( target->client->ps.timers[tmCrash] );
        /* Floor recovery follows impact, rather than ending at tmCrash=0. */
        if ( target->client->ps.powerups[PW_STATE] == -1 ) {
            window += target->client->ps.timers[tmRecover] > 0
                ? target->client->ps.timers[tmRecover] : 2000;
        }
    } else {
        window = target->client->ps.timers[tmKnockback];
        /* Left attack halves the timer; right attack can recover below 4 s. */
        window = window > 4000 ? ( window - 4000 ) / 2 + 500 : 500;
    }
    if ( window <= 250 ) return qfalse;
    VectorCopy( bot->client->ps.origin, start );
    VectorCopy( target->client->ps.origin, end );
    start[2] += bot->client->ps.viewheight;
    end[2] += target->client->ps.viewheight;
    trap_Trace( &trace, start, NULL, NULL, end, clientNum, MASK_SHOT );
    if ( trace.fraction < 1.0f && trace.entityNum != (int)( target - g_entities ) )
        return qfalse;
    VectorSubtract( end, start, delta );
    distance = VectorNormalize( delta );
    awaySpeed = DotProduct( target->client->ps.velocity, delta );
    if ( awaySpeed < 0 ) awaySpeed = 0;
    bestScore = -999999999;
    *selectedSkill = 0;
    for ( skill = 1; skill <= MAX_PLAYERWEAPONS; skill++ ) {
        if ( !ZEQ_AI_BeamSkillUsable( bot, skill ) ) continue;
        primary = G_FindUserWeaponData( clientNum, skill );
        for ( alt = 0; alt < 2; alt++ ) {
            if ( alt && ( !primary || !( primary->general_bitflags & WPF_ALTWEAPONPRESENT ) ) ) continue;
            settings = alt ? G_FindUserAltWeaponData( clientNum, skill ) : primary;
            if ( !settings || ( settings->general_type != WPT_BEAM
                    && settings->general_type != WPT_MISSILE )
                || settings->physics_speed <= 0 || settings->physics_gravity != 0
                || settings->physics_acceleration != 0
                || settings->homing_type == HOM_ARCH
                || settings->homing_type == HOM_DRUNKEN ) continue;
            charge = settings->costs_chargeReady;
            if ( charge < 1 ) charge = 1;
            if ( charge > 100 || settings->costs_chargeTime < 0
                || settings->costs_chargeTime > 10000 ) continue;
            chargeMs = ( settings->general_bitflags & WPF_NEEDSCHARGE )
                ? settings->costs_chargeTime * charge : 0;
            if ( chargeMs < 0 ) continue;
            closingSpeed = settings->physics_speed - awaySpeed;
            if ( closingSpeed <= 1 ) continue;
            arrivalMs = chargeMs + (int)( distance * 1000.0f / closingSpeed ) + 150;
            if ( arrivalMs >= window ) continue;
            /* Damage at actual selected charge, not full-power/struggle value. */
            score = ( settings->damage_damage
                + settings->damage_multiplier * charge / 100 ) * 10 - arrivalMs;
            if ( score > bestScore ) {
                bestScore = score;
                *selectedSkill = skill;
                *selectedAlt = alt ? qtrue : qfalse;
                *selectedCharge = charge;
            }
        }
    }
    return *selectedSkill > 0;
}

static zeqAITargetBeamPhase_t
ZEQ_AI_TargetBeamPhase(
    const gentity_t *target,
    int *skill
) {
    const playerState_t *ps;
    g_userWeapon_t *settings;
    int targetNum;
    qboolean alternate;

    if ( skill ) {
        *skill = 0;
    }

    if (
        !target
        || !target->client
    ) {
        return ZEQ_AI_TARGET_BEAM_NONE;
    }

    ps = &target->client->ps;
    targetNum = (int)( target - g_entities );

    if (
        targetNum < 0
        || targetNum >= MAX_CLIENTS
        || ps->weapon < 1
        || ps->weapon > MAX_PLAYERWEAPONS
    ) {
        return ZEQ_AI_TARGET_BEAM_NONE;
    }

    alternate = qfalse;

    if (
        ps->weaponstate == WEAPON_ALTCHARGING
        || ps->weaponstate == WEAPON_ALTGUIDING
    ) {
        alternate = qtrue;
    } else if (
        ps->weaponstate != WEAPON_CHARGING
        && ps->weaponstate != WEAPON_GUIDING
    ) {
        return ZEQ_AI_TARGET_BEAM_NONE;
    }

    settings =
        alternate
        ? G_FindUserAltWeaponData(
            targetNum,
            ps->weapon
        )
        : G_FindUserWeaponData(
            targetNum,
            ps->weapon
        );

    if (
        !settings
        || settings->general_type != WPT_BEAM
    ) {
        return ZEQ_AI_TARGET_BEAM_NONE;
    }

    if ( skill ) {
        *skill = ps->weapon;
    }

    if (
        ps->weaponstate == WEAPON_CHARGING
        || ps->weaponstate == WEAPON_ALTCHARGING
    ) {
        return ZEQ_AI_TARGET_BEAM_CHARGING;
    }

    return ZEQ_AI_TARGET_BEAM_FIRED;
}


/*
==================
ZEQ_AI_BeamOwnReady
==================
*/
static qboolean ZEQ_AI_BeamOwnReady(
    const gentity_t *bot,
    qboolean alternate
) {
    int flags;

    if (
        !bot
        || !bot->client
    ) {
        return qfalse;
    }

    flags =
        bot->client->ps.currentSkill[
            alternate
            ? WPSTAT_ALT_BITFLAGS
            : WPSTAT_BITFLAGS
        ];

    return ( flags & WPF_READY )
        ? qtrue
        : qfalse;
}


/*
==================
ZEQ_AI_BeamDecideBoost

Decide una sola vez si el bot encenderá el aura antes del choque.
La decisión considera personalidad, fatiga disponible y si el
rival ya está usando aura.
==================
*/
static void ZEQ_AI_BeamDecideBoost(
    gentity_t *bot,
    const gentity_t *target,
    int clientNum
) {
    const zeqAIPersonality_t *personality;
    const zeqAIDifficulty_t *difficulty;
    float commitment;
    float fatigueRatio;
    float minimumFatigueRatio;
    int maximumPower;
    int chance;
    int roll;
    int targetNum;

    if (
        !bot
        || !bot->client
        || clientNum < 0
        || clientNum >= MAX_CLIENTS
        || zeqAIBeamBoostDecisionMade[clientNum]
    ) {
        return;
    }

    zeqAIBeamBoostDecisionMade[clientNum] =
        qtrue;
    zeqAIBeamCommitBoost[clientNum] =
        qfalse;

    if (
        !( bot->client->ps.states & canBoost )
    ) {
        return;
    }

    maximumPower =
        bot->client->ps.powerLevel[plMaximum];

    if ( maximumPower <= 0 ) {
        return;
    }

    personality =
        ZEQ_AI_PersonalityGet( bot );

    difficulty =
        ZEQ_AI_DifficultyGet( bot );

    fatigueRatio =
        (float)bot->client->ps.powerLevel[
            plFatigue
        ] / (float)maximumPower;

    /*
     * retreat alto vuelve al bot más conservador con su reserva.
     */
    minimumFatigueRatio =
        0.35f + personality->retreat * 0.15f;

    switch ( difficulty->level ) {
        case ZEQ_AI_DIFFICULTY_EASY:
            minimumFatigueRatio -= 0.18f;
            break;

        case ZEQ_AI_DIFFICULTY_HARD:
            minimumFatigueRatio += 0.05f;
            break;

        case ZEQ_AI_DIFFICULTY_ELITE:
            minimumFatigueRatio += 0.10f;
            break;

        case ZEQ_AI_DIFFICULTY_NORMAL:
        default:
            break;
    }

    commitment =
        personality->aggression * 0.35f
        + personality->kiUsage * 0.40f
        + personality->reaction * 0.25f;

    chance =
        30 + (int)( commitment * 60.0f );

    /*
     * Si el rival ya encendió el aura, es más probable que el bot
     * responda para no entrar al choque con desventaja.
     */
    if (
        target
        && target->client
        && (
            target->client->ps.bitFlags
            & usingBoost
        )
    ) {
        chance += 20;
    }

    if ( chance > 95 ) {
        chance = 95;
    }

    targetNum =
        target
        ? (int)( target - g_entities )
        : 0;

    roll =
        (
            level.time / 127
            + clientNum * 31
            + targetNum * 17
        ) % 100;

    if (
        fatigueRatio >= minimumFatigueRatio
        && roll < chance
    ) {
        zeqAIBeamCommitBoost[clientNum] =
            qtrue;
    }

    G_Printf(
        "ZEQ AI STRUGGLE: bot %d prepara el choque %s aura, fatiga %d%%\n",
        clientNum,
        zeqAIBeamCommitBoost[clientNum]
            ? "con"
            : "sin",
        (int)( fatigueRatio * 100.0f )
    );
}


/*
==================
ZEQ_AI_BeamBegin
==================
*/
static void ZEQ_AI_BeamBegin(
    int clientNum,
    int targetNum,
    zeqAIBeamMode_t mode,
    zeqAIBeamState_t state,
    int skill,
    qboolean alternate,
    int duration,
    int desiredCharge
) {
    if (
        clientNum < 0
        || clientNum >= MAX_CLIENTS
    ) {
        return;
    }

    zeqAIBeamMode[clientNum] = mode;
    zeqAIBeamState[clientNum] = state;
    zeqAIBeamTarget[clientNum] = targetNum;
    zeqAIBeamSkill[clientNum] = skill;
    zeqAIBeamUsesAlt[clientNum] = alternate;
    zeqAIBeamSequenceUntil[clientNum] =
        level.time + duration;
    zeqAIBeamReleaseNotBefore[clientNum] = 0;
    zeqAIBeamFiredTime[clientNum] = 0;
    zeqAIBeamDesiredCharge[clientNum] =
        desiredCharge;
    zeqAIBeamTargetFired[clientNum] = qfalse;
    zeqAIBeamBoostDecisionMade[clientNum] = qfalse;
    zeqAIBeamCommitBoost[clientNum] = qfalse;
    zeqAIBeamStruggleAnnounced[clientNum] = qfalse;
}


/*
==================
ZEQ_AI_RunBeamSequence

Máquina de estados común para el reto social y las decisiones
espontáneas. Separa selección, carga y liberación para respetar
el manejo de botones de r1536.
==================
*/
static qboolean ZEQ_AI_RunBeamSequence(
    gentity_t *bot,
    gentity_t *target,
    usercmd_t *cmd
) {
    zeqAITargetBeamPhase_t targetPhase;
    weaponstate_t ownWeaponState;
    int clientNum;
    int targetNum;
    int targetSkill;
    int selectedSkill;
    int chargePercent;
    qboolean selectedAlt;
    qboolean ownReady;
    qboolean releaseBeam;

    if (
        !bot
        || !bot->client
        || !cmd
        || !ZEQ_AI_BeamEntityAlive( target, qtrue )
    ) {
        return qfalse;
    }

    clientNum =
        ZEQ_AI_CombatClientIndex( bot );
    targetNum = (int)( target - g_entities );

    if (
        clientNum < 0
        || zeqAIBeamMode[clientNum]
            == ZEQ_AI_BEAM_MODE_NONE
        || zeqAIBeamTarget[clientNum]
            != targetNum
    ) {
        return qfalse;
    }

    ZEQ_AI_UpdateStruggleAftermath(
        bot,
        clientNum
    );

    if (
        zeqAIBeamSequenceUntil[clientNum]
            <= level.time
        && !(
            bot->client->ps.bitFlags
            & isStruggling
        )
    ) {
        G_Printf(
            "ZEQ AI BEAM: bot %d cancela la secuencia por tiempo maximo\n",
            clientNum
        );

        ZEQ_AI_BeamResetSequence( clientNum );
        return qfalse;
    }

    cmd->forwardmove = 0;
    cmd->rightmove = 0;
    cmd->upmove = 0;

    cmd->buttons &= ~BUTTON_ATTACK;
    cmd->buttons &= ~BUTTON_ALT_ATTACK;
    cmd->buttons &= ~BUTTON_TELEPORT;
    cmd->buttons &= ~BUTTON_GESTURE;
    cmd->buttons &= ~BUTTON_BLOCK;

    targetSkill = 0;
    targetPhase =
        ZEQ_AI_TargetBeamPhase(
            target,
            &targetSkill
        );

    /*
     * Tomar la decisión de aura una única vez por secuencia.
     * Durante WAIT_TARGET todavía no se activa para no consumir
     * fatiga mientras el jugador prepara su técnica.
     */
    if (
        zeqAIBeamState[clientNum]
            != ZEQ_AI_BEAM_STATE_WAIT_TARGET
        || targetPhase
            != ZEQ_AI_TARGET_BEAM_NONE
    ) {
        ZEQ_AI_BeamDecideBoost(
            bot,
            target,
            clientNum
        );
    }

    if (
        zeqAIBeamState[clientNum]
            != ZEQ_AI_BEAM_STATE_WAIT_TARGET
        && zeqAIBeamCommitBoost[clientNum]
        && ( bot->client->ps.states & canBoost )
        && bot->client->ps.powerLevel[
            plFatigue
        ] > (
            bot->client->ps.powerLevel[
                plMaximum
            ] * 0.25f
        )
    ) {
        /*
         * Mantener el aura tanto durante la carga como después de
         * liberar el beam. Soltar BUTTON_BOOST al disparar apagaba
         * el aura justo antes de la colisión.
         */
        cmd->buttons |= BUTTON_BOOST;
    }

    if (
        targetPhase
            == ZEQ_AI_TARGET_BEAM_FIRED
        || (
            target->client->ps.bitFlags
            & isStruggling
        )
    ) {
        zeqAIBeamTargetFired[clientNum] =
            qtrue;
    }

    /*
     * En un desafío social, esperar a que el jugador enseñe
     * qué beam está cargando. La selección se hace entonces,
     * favoreciendo la misma ranura solamente si también es
     * compatible para el personaje del bot.
     */
    if (
        zeqAIBeamState[clientNum]
            == ZEQ_AI_BEAM_STATE_WAIT_TARGET
    ) {
        if (
            targetPhase
                == ZEQ_AI_TARGET_BEAM_NONE
        ) {
            cmd->buttons |= BUTTON_BLOCK;
            return qtrue;
        }

        if (
            !ZEQ_AI_FindBeamSkill(
                bot,
                targetSkill,
                &selectedSkill,
                &selectedAlt
            )
        ) {
            G_Printf(
                "ZEQ AI BEAM: bot %d no tiene un beam utilizable\n",
                clientNum
            );

            ZEQ_AI_BeamResetSequence(
                clientNum
            );
            return qfalse;
        }

        zeqAIBeamSkill[clientNum] =
            selectedSkill;
        zeqAIBeamUsesAlt[clientNum] =
            selectedAlt;
        zeqAIBeamState[clientNum] =
            ZEQ_AI_BEAM_STATE_SELECT;

        G_Printf(
            "ZEQ AI BEAM: bot %d responde con ranura %d %s\n",
            clientNum,
            selectedSkill,
            selectedAlt
                ? "secundaria"
                : "primaria"
        );
    }

    if ( zeqAIBeamSkill[clientNum] <= 0 ) {
        ZEQ_AI_BeamResetSequence( clientNum );
        return qfalse;
    }

    cmd->weapon =
        zeqAIBeamSkill[clientNum];

    /*
     * Un choque ya iniciado debe continuar sin detonar el beam.
     */
    if (
        bot->client->ps.bitFlags
        & isStruggling
    ) {
        zeqAIBeamState[clientNum] =
            ZEQ_AI_BEAM_STATE_FIRED;

        if ( zeqAIBeamFiredTime[clientNum] <= 0 ) {
            zeqAIBeamFiredTime[clientNum] =
                level.time;
        }

        /*
         * PM_CheckBoost no permite cambiar el aura durante
         * isStruggling. Conservar el botón expresa la intención,
         * pero la ventaja real depende de haber entrado al choque
         * con usingBoost ya activo.
         */
        if (
            bot->client->ps.bitFlags
            & usingBoost
        ) {
            cmd->buttons |= BUTTON_BOOST;
        }

        G_ClashBotInput(bot,cmd);

        if (
            !zeqAIBeamStruggleAnnounced[
                clientNum
            ]
        ) {
            zeqAIBeamStruggleAnnounced[
                clientNum
            ] = qtrue;

            G_Printf(
                "ZEQ AI STRUGGLE: bot %d entra al choque %s aura\n",
                clientNum,
                (
                    bot->client->ps.bitFlags
                    & usingBoost
                )
                    ? "con"
                    : "sin"
            );
        }

        /*
         * No permitir que el temporizador general cancele una
         * secuencia mientras el choque siga físicamente activo.
         */
        zeqAIBeamSequenceUntil[clientNum] =
            level.time + 1000;

        return qtrue;
    }

    if (
        zeqAIBeamState[clientNum]
            == ZEQ_AI_BEAM_STATE_SELECT
    ) {
        if (
            bot->client->ps.weapon
                != zeqAIBeamSkill[clientNum]
            || bot->client->ps.currentSkill[
                WPSTAT_NUMCHECK
            ] != zeqAIBeamSkill[clientNum]
            || bot->client->ps.weaponstate
                != WEAPON_READY
        ) {
            return qtrue;
        }

        zeqAIBeamState[clientNum] =
            ZEQ_AI_BEAM_STATE_CHARGE;

        if (
            zeqAIBeamMode[clientNum]
                == ZEQ_AI_BEAM_MODE_COMBAT_INITIATOR
            || zeqAIBeamMode[clientNum]
                == ZEQ_AI_BEAM_MODE_SOCIAL_INITIATOR
        ) {
            zeqAIBeamReleaseNotBefore[clientNum] =
                level.time + 900;
        }

        return qtrue;
    }

    ownWeaponState =
        bot->client->ps.weaponstate;

    if (
        zeqAIBeamState[clientNum]
            == ZEQ_AI_BEAM_STATE_CHARGE
    ) {
        /*
         * Una técnica sin carga puede pasar directamente a
         * cooling después del único frame de pulsación.
         */
        if (
            ownWeaponState == WEAPON_GUIDING
            || ownWeaponState
                == WEAPON_ALTGUIDING
            || ownWeaponState == WEAPON_COOLING
        ) {
            zeqAIBeamState[clientNum] =
                ZEQ_AI_BEAM_STATE_FIRED;

            zeqAIBeamFiredTime[clientNum] =
                level.time;
            return qtrue;
        }

        if (
            zeqAIBeamMode[clientNum]
                == ZEQ_AI_BEAM_MODE_COMBAT_INITIATOR
            && targetPhase
                == ZEQ_AI_TARGET_BEAM_CHARGING
        ) {
            /*
             * El rival aceptó la invitación espontánea.
             * Esperar su disparo en lugar de soltar antes.
             */
            zeqAIBeamMode[clientNum] =
                ZEQ_AI_BEAM_MODE_COMBAT_RESPONSE;

            G_Printf(
                "ZEQ AI BEAM: bot %d detecta que el rival acepta el choque\n",
                clientNum
            );
        }

        if (
            ownWeaponState == WEAPON_CHARGING
            || ownWeaponState
                == WEAPON_ALTCHARGING
        ) {
            ownReady =
                ZEQ_AI_BeamOwnReady(
                    bot,
                    zeqAIBeamUsesAlt[
                        clientNum
                    ]
                );

            chargePercent =
                bot->client->ps.stats[
                    zeqAIBeamUsesAlt[clientNum]
                    ? stChargePercentSecondary
                    : stChargePercentPrimary
                ];

            releaseBeam = qfalse;

            if (
                (
                    zeqAIBeamMode[clientNum]
                        == ZEQ_AI_BEAM_MODE_CHALLENGE
                    || zeqAIBeamMode[clientNum]
                        == ZEQ_AI_BEAM_MODE_COMBAT_RESPONSE
                )
                && zeqAIBeamTargetFired[clientNum]
                && ownReady
            ) {
                releaseBeam = qtrue;
            } else if (
                (
                    zeqAIBeamMode[clientNum]
                        == ZEQ_AI_BEAM_MODE_COMBAT_INITIATOR
                    || zeqAIBeamMode[clientNum]
                        == ZEQ_AI_BEAM_MODE_SOCIAL_INITIATOR
                    || zeqAIBeamMode[clientNum]
                        == ZEQ_AI_BEAM_MODE_FINISHER
                )
                && ownReady
                && chargePercent
                    >= zeqAIBeamDesiredCharge[
                        clientNum
                    ]
                && level.time
                    >= zeqAIBeamReleaseNotBefore[
                        clientNum
                    ]
            ) {
                releaseBeam = qtrue;
            }

            if ( releaseBeam ) {
                zeqAIBeamState[clientNum] =
                    ZEQ_AI_BEAM_STATE_FIRED;

                zeqAIBeamFiredTime[clientNum] =
                    level.time;

                G_Printf(
                    "ZEQ AI BEAM: bot %d libera el beam para buscar el choque\n",
                    clientNum
                );

                return qtrue;
            }

            if ( zeqAIBeamUsesAlt[clientNum] ) {
                cmd->buttons |= BUTTON_ALT_ATTACK;
            } else {
                cmd->buttons |= BUTTON_ATTACK;
            }

            /*
             * El aura acelera la carga. No se fuerza cuando la
             * fatiga está comprometida.
             */
            if (
                zeqAIBeamCommitBoost[clientNum]
                &&
                ( bot->client->ps.states & canBoost )
                && bot->client->ps.powerLevel[
                    plFatigue
                ] > (
                    bot->client->ps.powerLevel[
                        plMaximum
                    ] * 0.25f
                )
            ) {
                cmd->buttons |= BUTTON_BOOST;
            }

            return qtrue;
        }

        if ( ownWeaponState == WEAPON_READY ) {
            if ( zeqAIBeamUsesAlt[clientNum] ) {
                cmd->buttons |= BUTTON_ALT_ATTACK;
            } else {
                cmd->buttons |= BUTTON_ATTACK;
            }

            return qtrue;
        }

        return qtrue;
    }

    if (
        zeqAIBeamState[clientNum]
            == ZEQ_AI_BEAM_STATE_FIRED
    ) {
        /*
         * Mientras guía el beam, no volver a pulsar ataque:
         * después de dos segundos ese botón lo detonaría.
         */
        if (
            ownWeaponState == WEAPON_GUIDING
            || ownWeaponState
                == WEAPON_ALTGUIDING
        ) {
            if (
                zeqAIBeamFiredTime[clientNum] > 0
                && level.time
                    - zeqAIBeamFiredTime[clientNum]
                    > 4500
            ) {
                if (
                    ownWeaponState
                        == WEAPON_ALTGUIDING
                ) {
                    cmd->buttons |=
                        BUTTON_ALT_ATTACK;
                } else {
                    cmd->buttons |= BUTTON_ATTACK;
                }

                ZEQ_AI_BeamResetSequence(
                    clientNum
                );
            }

            return qtrue;
        }

        if (
            zeqAIBeamFiredTime[clientNum] > 0
            && level.time
                - zeqAIBeamFiredTime[clientNum]
                > 250
        ) {
            ZEQ_AI_BeamResetSequence(
                clientNum
            );
            return qfalse;
        }

        return qtrue;
    }

    return qfalse;
}


static void ZEQ_AI_GroundFinisherLog(
    gentity_t *bot, gentity_t *target, int reason, const char *message
) {
    int clientNum;
    clientNum = ZEQ_AI_CombatClientIndex( bot );
    if ( clientNum < 0 ) return;
    if ( zeqAIGroundFinisherLogReason[clientNum] == reason
        && zeqAIGroundFinisherLogAt[clientNum] > level.time ) return;
    zeqAIGroundFinisherLogReason[clientNum] = reason;
    zeqAIGroundFinisherLogAt[clientNum] = level.time + 1500;
    ZEQ_AI_ImportantPrintf(
        "ASC FINISHER bot=%d target=%d: %s (lock=%d weapon=%d crash=%d recover=%d botFlags=%d targetFlags=%d skills=%d)\n",
        clientNum, (int)( target - g_entities ), message,
        bot->client->ps.lockedTarget, bot->client->ps.weaponstate,
        target->client->ps.timers[tmCrash], target->client->ps.timers[tmRecover],
        bot->client->ps.bitFlags, target->client->ps.bitFlags,
        bot->client->ps.powerups[PW_SKILLS] );
}

/* A grounded own knockdown is an opportunity, not a melee/follow state.
 * Called after free-view aiming, before follow/guard/normal combat. */
qboolean ZEQ_AI_TryGroundFinisher(
    gentity_t *bot, gentity_t *target, usercmd_t *cmd
) {
    const zeqAIDifficulty_t *difficulty;
    vec3_t delta;
    int clientNum, skill, charge;
    qboolean alternate;
    float distanceSquared;
    if ( !bot || !bot->client || !target || !target->client || !cmd
        || !ZEQ_AI_BeamEntityAlive( target, qtrue )
        || !ZEQ_AI_IsOwnDownCrash( bot, target )
        || !( target->client->ps.bitFlags & isCrashed ) ) return qfalse;
    clientNum = ZEQ_AI_CombatClientIndex( bot );
    if ( clientNum < 0 ) return qfalse;
    difficulty = ZEQ_AI_DifficultyGet( bot );
    if ( difficulty->level != ZEQ_AI_DIFFICULTY_HARD
        && difficulty->level != ZEQ_AI_DIFFICULTY_ELITE ) return qfalse;
    VectorSubtract( target->client->ps.origin, bot->client->ps.origin, delta );
    distanceSquared = VectorLengthSquared( delta );
    if ( distanceSquared > 1600.0f * 1600.0f ) return qfalse;
    if ( !ZEQ_AI_DownVictimOnFloor( target ) ) {
        ZEQ_AI_GroundFinisherLog( bot, target, 7, "waiting for floor contact" );
        return qfalse;
    }
    /* Preserve game rules: release incompatible input, never erase states. */
    cmd->buttons &= ~( BUTTON_BLOCK | BUTTON_ATTACK | BUTTON_ALT_ATTACK
        | BUTTON_TELEPORT | BUTTON_JUMP | BUTTON_GESTURE );
    cmd->forwardmove = cmd->rightmove = cmd->upmove = 0;
    if ( zeqAIBeamMode[clientNum] == ZEQ_AI_BEAM_MODE_FINISHER
        && zeqAIBeamTarget[clientNum] == (int)( target - g_entities ) ) {
        ZEQ_AI_GroundFinisherLog( bot, target, 1, "running weapon sequence" );
        if ( ZEQ_AI_RunBeamSequence( bot, target, cmd ) ) return qtrue;
        ZEQ_AI_BeamResetSequence( clientNum );
    }
    if ( bot->client->ps.timers[tmFreeze] > 0
        || bot->client->ps.timers[tmKnockback] != 0
        || bot->client->ps.timers[tmTransform] != 0
        || ( bot->client->ps.bitFlags & ( usingMelee | usingZanzoken
            | usingSoar | isPreparing | isCrashed | isDead | isUnconcious | isStruggling ) ) ) {
        ZEQ_AI_GroundFinisherLog( bot, target, 2, "waiting for legal mobility/melee recovery" );
        return qtrue;
    }
    if ( distanceSquared < 80.0f * 80.0f ) {
        cmd->forwardmove = -127;
        ZEQ_AI_GroundFinisherLog( bot, target, 3, "creating firing space" );
        return qtrue;
    }
    if ( bot->client->ps.weaponstate != WEAPON_READY
        || bot->client->ps.weaponTime > 0 ) {
        ZEQ_AI_GroundFinisherLog( bot, target, 4, "waiting for weapon cooldown" );
        return qtrue;
    }
    if ( zeqAINextEliteKnockbackBeamTime[clientNum] > level.time ) {
        ZEQ_AI_GroundFinisherLog( bot, target, 5, "waiting for finisher decision cooldown" );
        return qtrue;
    }
    zeqAINextEliteKnockbackBeamTime[clientNum] = level.time + 250;
    if ( !ZEQ_AI_FindTimedFinisher( bot, target, &skill, &alternate, &charge ) ) {
        ZEQ_AI_GroundFinisherLog( bot, target, 6, "no enabled visible technique fits recovery window" );
        return qtrue;
    }
    ZEQ_AI_BeamResetSequence( clientNum );
    zeqAIOffensiveChaseTarget[clientNum] = -1;
    zeqAIOffensiveCaptureComboUntil[clientNum] = 0;
    zeqAIOffensiveStrikeUntil[clientNum] = 0;
    zeqAIKiAttackUntil[clientNum] = 0;
    ZEQ_AI_BeamBegin( clientNum, (int)( target - g_entities ),
        ZEQ_AI_BEAM_MODE_FINISHER, ZEQ_AI_BEAM_STATE_SELECT,
        skill, alternate, 5000, charge );
    zeqAINextEliteKnockbackBeamTime[clientNum] = level.time + 3000;
    ZEQ_AI_ImportantPrintf( "ASC FINISHER bot=%d target=%d selected=%d alternate=%d charge=%d\n",
        clientNum, (int)( target - g_entities ), skill, alternate, charge );
    ZEQ_AI_RunBeamSequence( bot, target, cmd );
    return qtrue;
}

qboolean ZEQ_AI_RunPowerStruggleChallenge(
    gentity_t *bot,
    gentity_t *partner,
    usercmd_t *cmd
) {
    int clientNum;
    int partnerNum;
    int testSkill;
    qboolean testAlt;
    qboolean botInitiator;
    zeqAIBeamMode_t expectedMode;

    clientNum =
        ZEQ_AI_CombatClientIndex( bot );

    if (
        clientNum < 0
        || !ZEQ_AI_BeamEntityAlive( partner, qfalse )
        || !cmd
    ) {
        return qfalse;
    }

    partnerNum = (int)( partner - g_entities );

	/*
	 * En un choque entre dos bots, el de menor clientNum inicia.
	 * El otro conserva el flujo de respuesta y adapta su técnica al
	 * beam que vea cargar. Esto evita que ambos esperen para siempre.
	 */
	botInitiator =
		( partner->r.svFlags & SVF_BOT )
		&& clientNum < partnerNum;

	expectedMode =
		botInitiator
			? ZEQ_AI_BEAM_MODE_SOCIAL_INITIATOR
			: ZEQ_AI_BEAM_MODE_CHALLENGE;

    if (
        zeqAIBeamMode[clientNum]
            != expectedMode
        || zeqAIBeamTarget[clientNum]
            != partnerNum
    ) {
        ZEQ_AI_BeamResetSequence( clientNum );

        if (
            !ZEQ_AI_FindBeamSkill(
                bot,
                0,
                &testSkill,
                &testAlt
            )
        ) {
            G_Printf(
                "ZEQ AI BEAM: bot %d no dispone de un poder compatible con choque\n",
                clientNum
            );
            return qfalse;
        }

        ZEQ_AI_BeamBegin(
            clientNum,
            partnerNum,
            expectedMode,
            botInitiator
                ? ZEQ_AI_BEAM_STATE_SELECT
                : ZEQ_AI_BEAM_STATE_WAIT_TARGET,
            botInitiator ? testSkill : 0,
            botInitiator ? testAlt : qfalse,
            25000,
            100
        );

        if ( botInitiator ) {
            G_Printf(
                "ZEQ AI BEAM: bot %d inicia el choque coordinado con bot %d\n",
                clientNum,
                partnerNum
            );
        } else {
            G_Printf(
                "ZEQ AI BEAM: bot %d espera que el participante %d cargue un beam\n",
                clientNum,
                partnerNum
            );
        }
    }

    return ZEQ_AI_RunBeamSequence(
        bot,
        partner,
        cmd
    );
}


void ZEQ_AI_CancelPowerStruggleChallenge(
    gentity_t *bot
) {
    int clientNum;

    clientNum =
        ZEQ_AI_CombatClientIndex( bot );

    if (
        clientNum >= 0
        && (
            zeqAIBeamMode[clientNum]
                == ZEQ_AI_BEAM_MODE_CHALLENGE
            || zeqAIBeamMode[clientNum]
                == ZEQ_AI_BEAM_MODE_SOCIAL_INITIATOR
        )
    ) {
        ZEQ_AI_BeamResetSequence( clientNum );
    }
}


/*
==================
ZEQ_AI_ClearBeamDefense
==================
*/
static void ZEQ_AI_ClearBeamDefense(
    int clientNum
) {
    if (
        clientNum < 0
        || clientNum >= MAX_CLIENTS
    ) {
        return;
    }

    zeqAIBeamDefenseState[clientNum] =
        ZEQ_AI_BEAM_DEFENSE_NONE;

    zeqAIBeamDefenseTarget[clientNum] = -1;
    zeqAIBeamDefenseUntil[clientNum] = 0;
}


/*
==================
ZEQ_AI_RunPostBeamBlockEscape

Se aparta del punto donde un beam bloqueado puede permanecer
flotando. Zanzoken se pulsa primero y después continúa el movimiento
lateral para no regresar inmediatamente al peligro.
==================
*/
static qboolean ZEQ_AI_RunPostBeamBlockEscape(
    gentity_t *bot,
    usercmd_t *cmd,
    int clientNum
) {
    int maximumPower;
    float fatigueRatio;

    if (
        !bot
        || !bot->client
        || !cmd
        || clientNum < 0
        || clientNum >= MAX_CLIENTS
        || zeqAIBeamPostBlockEscapeUntil[clientNum]
            <= level.time
    ) {
        return qfalse;
    }

    maximumPower =
        bot->client->ps.powerLevel[plMaximum];

    if ( maximumPower > 0 ) {
        fatigueRatio =
            (float)bot->client->ps.powerLevel[
                plFatigue
            ] / (float)maximumPower;
    } else {
        fatigueRatio = 1.0f;
    }

    cmd->forwardmove = -48;
    cmd->rightmove =
        zeqAIBeamPostBlockDirection[clientNum] * 127;
    cmd->upmove = 0;

    cmd->buttons &= ~BUTTON_ATTACK;
    cmd->buttons &= ~BUTTON_ALT_ATTACK;
    cmd->buttons &= ~BUTTON_BLOCK;

    if (
        zeqAIBeamPostBlockTeleportUntil[clientNum]
            > level.time
        && ( bot->client->ps.states & canZanzoken )
        && fatigueRatio > 0.25f
    ) {
        cmd->buttons |= BUTTON_TELEPORT;
    } else if (
        ( bot->client->ps.states & canBoost )
        && fatigueRatio > 0.35f
    ) {
        cmd->buttons |= BUTTON_BOOST;
    }

    return qtrue;
}


/*
==================
ZEQ_AI_RunBeamDefense

Si el bot no responde con otro beam, elige una defensa según
teleportChance, defense, retreat, reaction y fatiga disponible.
==================
*/
static qboolean ZEQ_AI_RunBeamDefense(
    gentity_t *bot,
    gentity_t *target,
    usercmd_t *cmd,
    zeqAITargetBeamPhase_t targetPhase,
    const zeqAIPersonality_t *personality
) {
    zeqAIBeamDefenseState_t state;
    int clientNum;
    int targetNum;
    int maximumPower;
    int decisionRoll;
    int teleportChance;
    int blockChance;
    int duration;
    float fatigueRatio;

    if (
        !bot
        || !bot->client
        || !target
        || !target->client
        || !cmd
        || !personality
    ) {
        return qfalse;
    }

    clientNum =
        ZEQ_AI_CombatClientIndex( bot );
    targetNum = (int)( target - g_entities );

    if (
        clientNum < 0
        || targetNum < 0
        || targetNum >= MAX_CLIENTS
    ) {
        return qfalse;
    }

    /*
     * Si el rival está fijando a otra persona, su beam no es una
     * amenaza directa para este bot. Sin lock-on todavía puede
     * estar apuntándolo manualmente, así que no se descarta.
     */
    if (targetPhase == ZEQ_AI_TARGET_BEAM_NONE || !ZEQ_AI_AttackPointsAt(bot, target)) {
        ZEQ_AI_ClearBeamDefense( clientNum );
        return qfalse;
    }

    maximumPower =
        bot->client->ps.powerLevel[plMaximum];

    if ( maximumPower > 0 ) {
        fatigueRatio =
            (float)bot->client->ps.powerLevel[
                plFatigue
            ] / (float)maximumPower;
    } else {
        fatigueRatio = 1.0f;
    }

    /*
     * No bloquear repetidamente el mismo beam hasta quedar delante
     * de él. Cuando termina el intervalo de bloqueo, iniciar una
     * salida lateral aunque el beam todavía siga activo.
     */
    if (
        zeqAIBeamDefenseTarget[clientNum] == targetNum
        && zeqAIBeamDefenseState[clientNum]
            == ZEQ_AI_BEAM_DEFENSE_BLOCK
        && zeqAIBeamDefenseUntil[clientNum] <= level.time
    ) {
        zeqAIBeamPostBlockDirection[clientNum] =
            (
                (
                    level.time / 83
                    + clientNum
                    + targetNum
                ) % 2
            )
            ? 1
            : -1;

        zeqAIBeamPostBlockEscapeUntil[clientNum] =
            level.time + 1100;

        zeqAIBeamPostBlockTeleportUntil[clientNum] = 0;
        if (targetPhase == ZEQ_AI_TARGET_BEAM_FIRED && ZEQ_AI_CanSpendDefensiveZ(bot, qfalse)) {
            zeqAIBeamPostBlockTeleportUntil[clientNum] = level.time + 220;
            ZEQ_AI_MarkDefensiveZ(bot);
        }

        ZEQ_AI_ClearBeamDefense( clientNum );

        G_Printf(
            "ZEQ AI BEAM DEFENSE: bot %d se aparta del beam bloqueado\n",
            clientNum
        );

        return ZEQ_AI_RunPostBeamBlockEscape(
            bot,
            cmd,
            clientNum
        );
    }

    /*
     * Elegir una maniobra nueva al cambiar de rival o cuando
     * termina la anterior y el beam continúa siendo una amenaza.
     */
    if (
        zeqAIBeamDefenseTarget[clientNum]
            != targetNum
        || zeqAIBeamDefenseUntil[clientNum]
            <= level.time
        || zeqAIBeamDefenseState[clientNum]
            == ZEQ_AI_BEAM_DEFENSE_NONE
    ) {
        decisionRoll =
            (
                level.time / 43
                + clientNum * 61
                + targetNum * 31
            ) % 100;

        teleportChance =
            (int)(
                personality->teleportChance
                * 70.0f
            )
            + (int)(
                personality->reaction
                * 20.0f
            );

        if (
            targetPhase
            == ZEQ_AI_TARGET_BEAM_FIRED
        ) {
            teleportChance += 10;
        }

        if ( teleportChance > 90 ) {
            teleportChance = 90;
        }

        if (
            targetPhase == ZEQ_AI_TARGET_BEAM_FIRED
            && ZEQ_AI_CanSpendDefensiveZ(bot, qfalse)
            && fatigueRatio > 0.30f
            && decisionRoll < teleportChance
        ) {
            state =
                (
                    (
                        level.time / 97
                        + clientNum
                        + targetNum
                    ) % 2
                )
                ? ZEQ_AI_BEAM_DEFENSE_ZANZOKEN_RIGHT
                : ZEQ_AI_BEAM_DEFENSE_ZANZOKEN_LEFT;

            duration =
                340
                + (
                    (
                        level.time
                        + clientNum * 89
                    ) % 141
                );

            ZEQ_AI_MarkDefensiveZ(bot);
            G_Printf(
                "ZEQ AI BEAM DEFENSE: bot %d rechaza el choque y usa Zanzoken\n",
                clientNum
            );
        } else {
            decisionRoll =
                (
                    decisionRoll
                    + 37
                    + targetNum * 13
                ) % 100;

            blockChance =
                (int)(
                    personality->defense
                    * 65.0f
                )
                + (int)(
                    personality->retreat
                    * 20.0f
                );

            /*
             * Con poca fatiga, conservar energía y bloquear resulta
             * más razonable que intentar una evasión acelerada.
             */
            if ( fatigueRatio < 0.30f ) {
                blockChance += 20;
            }

            if ( blockChance > 90 ) {
                blockChance = 90;
            }

            if ( decisionRoll < blockChance ) {
                state =
                    ZEQ_AI_BEAM_DEFENSE_BLOCK;

                duration =
                    ZEQ_AI_CombatScaleTime(
                        personality->defense,
                        650,
                        1050
                    );

                G_Printf(
                    "ZEQ AI BEAM DEFENSE: bot %d rechaza el choque y bloquea\n",
                    clientNum
                );
            } else {
                state =
                    (
                        (
                            level.time / 71
                            + clientNum
                            + targetNum
                        ) % 2
                    )
                    ? ZEQ_AI_BEAM_DEFENSE_EVADE_RIGHT
                    : ZEQ_AI_BEAM_DEFENSE_EVADE_LEFT;

                duration =
                    ZEQ_AI_CombatScaleTime(
                        personality->reaction,
                        750,
                        1250
                    );

                G_Printf(
                    "ZEQ AI BEAM DEFENSE: bot %d rechaza el choque y se aparta\n",
                    clientNum
                );
            }
        }

        zeqAIBeamDefenseState[clientNum] = state;
        zeqAIBeamDefenseTarget[clientNum] = targetNum;
        zeqAIBeamDefenseUntil[clientNum] =
            level.time + duration;
    }

    state = zeqAIBeamDefenseState[clientNum];

    /*
     * Cancelar ataques pendientes y dedicar este frame a evitar
     * el beam. La nueva orden se mantiene varios frames para que
     * r1536 reconozca correctamente Zanzoken y bloqueo.
     */
    cmd->forwardmove = 0;
    cmd->rightmove = 0;
    cmd->upmove = 0;
    cmd->buttons &= ~BUTTON_ATTACK;
    cmd->buttons &= ~BUTTON_ALT_ATTACK;

    if (
        state == ZEQ_AI_BEAM_DEFENSE_ZANZOKEN_LEFT
        || state
            == ZEQ_AI_BEAM_DEFENSE_ZANZOKEN_RIGHT
    ) {
        cmd->rightmove =
            state
                == ZEQ_AI_BEAM_DEFENSE_ZANZOKEN_RIGHT
            ? 127
            : -127;

        cmd->buttons |= BUTTON_TELEPORT;
        return qtrue;
    }

    if ( state == ZEQ_AI_BEAM_DEFENSE_BLOCK ) {
        cmd->forwardmove = -64;
        cmd->buttons |= BUTTON_BLOCK;
        return qtrue;
    }

    cmd->forwardmove = -32;
    cmd->rightmove =
        state == ZEQ_AI_BEAM_DEFENSE_EVADE_RIGHT
        ? 127
        : -127;

    /*
     * La evasión lateral usa aura solamente con una reserva segura.
     */
    if (
        ( bot->client->ps.states & canBoost )
        && fatigueRatio > 0.35f
    ) {
        cmd->buttons |= BUTTON_BOOST;
    }

    return qtrue;
}


/*
==================
ZEQ_AI_RunNaturalPowerStruggle

Permite responder a un beam rival o iniciar ocasionalmente una
invitación durante combate. kiUsage regula la frecuencia y
reaction mejora la probabilidad de aceptar un beam ya cargándose.
==================
*/
static qboolean ZEQ_AI_RunNaturalPowerStruggle(
    gentity_t *bot,
    gentity_t *target,
    usercmd_t *cmd,
    float distanceSquared,
    qboolean targetAttacking,
    qboolean targetBlocking,
    const zeqAIPersonality_t *personality
) {
    zeqAITargetBeamPhase_t targetPhase;
    const zeqAIDifficulty_t *difficulty;
    int clientNum;
    int targetNum;
    int targetSkill;
    int selectedSkill;
    int roll;
    int chance;
    int cooldown;
    int desiredCharge;
    float minimumBeamPowerRatio;
    float minimumBeamFatigueRatio;
    qboolean selectedAlt;
    qboolean canBeamRespond;

    if (
        !bot
        || !bot->client
        || !target
        || !target->client
        || !cmd
        || !personality
    ) {
        return qfalse;
    }

    clientNum =
        ZEQ_AI_CombatClientIndex( bot );
    targetNum = (int)( target - g_entities );

    if ( clientNum < 0 ) {
        return qfalse;
    }

    difficulty = ZEQ_AI_DifficultyGet( bot );

    minimumBeamPowerRatio = 0.30f;
    minimumBeamFatigueRatio = 0.25f;

    switch ( difficulty->level ) {
        case ZEQ_AI_DIFFICULTY_EASY:
            minimumBeamPowerRatio = 0.18f;
            minimumBeamFatigueRatio = 0.15f;
            break;

        case ZEQ_AI_DIFFICULTY_HARD:
            minimumBeamPowerRatio = 0.38f;
            minimumBeamFatigueRatio = 0.35f;
            break;

        case ZEQ_AI_DIFFICULTY_ELITE:
            minimumBeamPowerRatio = 0.45f;
            minimumBeamFatigueRatio = 0.42f;
            break;

        case ZEQ_AI_DIFFICULTY_NORMAL:
        default:
            break;
    }

    if (
        zeqAIBeamMode[clientNum]
            == ZEQ_AI_BEAM_MODE_COMBAT_RESPONSE
        || zeqAIBeamMode[clientNum]
            == ZEQ_AI_BEAM_MODE_COMBAT_INITIATOR
    ) {
        if (
            zeqAIBeamTarget[clientNum]
                != targetNum
        ) {
            ZEQ_AI_BeamResetSequence(
                clientNum
            );
        } else if (
            zeqAIBeamMode[clientNum]
                == ZEQ_AI_BEAM_MODE_COMBAT_INITIATOR
            && difficulty->level
                == ZEQ_AI_DIFFICULTY_ELITE
            && target->client->ps.timers[tmKnockback] <= 0
            && !( bot->client->ps.bitFlags & isStruggling )
            && bot->client->ps.weaponstate
                != WEAPON_FIRING
            && (
                distanceSquared < ( 360.0f * 360.0f )
                || (
                    targetAttacking
                    && distanceSquared
                        < ( 460.0f * 460.0f )
                )
            )
        ) {
            /*
             * El rival cerró la distancia antes del disparo. Elite no
             * se queda cargando indefenso: abandona la iniciativa y
             * devuelve el control al bloque/melee de este mismo frame.
             */
            ZEQ_AI_BeamResetSequence( clientNum );
            cmd->buttons &=
                ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
            zeqAINextBeamInitiationTime[clientNum] =
                level.time + 1800;
        } else {
            return ZEQ_AI_RunBeamSequence(
                bot,
                target,
                cmd
            );
        }
    }

    /*
     * Una invitación social queda bajo control de ai_main.c.
     */
    if (
        zeqAIBeamMode[clientNum]
            == ZEQ_AI_BEAM_MODE_CHALLENGE
    ) {
        return qfalse;
    }

    if (
        bot->client->ps.bitFlags
        & isStruggling
    ) {
        cmd->forwardmove = 0;
        cmd->rightmove = 0;
        cmd->upmove = 0;
        cmd->buttons &= ~BUTTON_ATTACK;
        cmd->buttons &= ~BUTTON_ALT_ATTACK;
        return qtrue;
    }

    targetSkill = 0;
    targetPhase =
        ZEQ_AI_TargetBeamPhase(
            target,
            &targetSkill
        );

    /*
     * Si el rival dejó de guiar el beam mientras el bot todavía
     * bloqueaba, el proyectil puede continuar suspendido delante.
     * Iniciar la misma salida segura sin esperar otro ataque.
     */
    if (
        targetPhase == ZEQ_AI_TARGET_BEAM_NONE
        && zeqAIBeamDefenseTarget[clientNum]
            == targetNum
        && zeqAIBeamDefenseState[clientNum]
            == ZEQ_AI_BEAM_DEFENSE_BLOCK
    ) {
        zeqAIBeamPostBlockDirection[clientNum] =
            (
                (
                    level.time / 83
                    + clientNum
                    + targetNum
                ) % 2
            )
            ? 1
            : -1;

        zeqAIBeamPostBlockEscapeUntil[clientNum] =
            level.time + 1100;

        zeqAIBeamPostBlockTeleportUntil[clientNum] = 0;

        ZEQ_AI_ClearBeamDefense( clientNum );

        G_Printf(
            "ZEQ AI BEAM DEFENSE: bot %d evita el beam que quedo detenido\n",
            clientNum
        );
    }

    if (
        ZEQ_AI_RunPostBeamBlockEscape(
            bot,
            cmd,
            clientNum
        )
    ) {
        return qtrue;
    }

    if (
        zeqAIBeamPostBlockEscapeUntil[clientNum] > 0
        && zeqAIBeamPostBlockEscapeUntil[clientNum]
            <= level.time
    ) {
        zeqAIBeamPostBlockEscapeUntil[clientNum] = 0;
        zeqAIBeamPostBlockTeleportUntil[clientNum] = 0;
    }

    /*
     * La amenaza se detecta incluso cuando el bot no puede lanzar
     * otro beam. En ese caso aún debe defenderse.
     */
    canBeamRespond =
        (
            bot->client->ps.weaponstate
                == WEAPON_READY
            && bot->client->ps.powerLevel[plCurrent]
                > (
                    bot->client->ps.powerLevel[
                        plMaximum
                    ] * minimumBeamPowerRatio
                )
            && bot->client->ps.powerLevel[plFatigue]
                > (
                    bot->client->ps.powerLevel[
                        plMaximum
                    ] * minimumBeamFatigueRatio
                )
            && !( bot->client->ps.bitFlags
                & (
                    usingMelee
                    | usingZanzoken
                    | isPreparing
                )
            )
        )
        ? qtrue
        : qfalse;

    /*
     * Responder a un beam que el rival ya está cargando.
     * No se acepta siempre: la personalidad y un enfriamiento
     * impiden que cada poder termine en choque.
     */
    if (
        targetPhase
            == ZEQ_AI_TARGET_BEAM_CHARGING
        && (
            target->client->ps.lockedTarget <= 0
            || target->client->ps.lockedTarget
                == clientNum + 1
        )
        && canBeamRespond
        && zeqAINextBeamResponseTime[clientNum]
            <= level.time
    ) {
        roll =
            (
                level.time / 53
                + clientNum * 71
                + targetNum * 29
            ) % 100;

        chance =
            50
            + (int)(
                personality->kiUsage * 30.0f
            )
            + (int)(
                personality->reaction * 20.0f
            );

        switch ( difficulty->level ) {
            case ZEQ_AI_DIFFICULTY_EASY:
                chance =
                    20
                    + (int)(
                        personality->kiUsage * 18.0f
                    );
                break;

            case ZEQ_AI_DIFFICULTY_HARD:
                chance += 10;
                break;

            case ZEQ_AI_DIFFICULTY_ELITE:
                chance = 98;
                break;

            case ZEQ_AI_DIFFICULTY_NORMAL:
            default:
                break;
        }

        if ( chance > 95 ) {
            chance = 95;
        }

        zeqAINextBeamResponseTime[clientNum] =
            level.time + 1200;

        if (
            roll < chance
            && ZEQ_AI_FindBeamSkill(
                bot,
                targetSkill,
                &selectedSkill,
                &selectedAlt
            )
        ) {
            cooldown =
                ZEQ_AI_CombatScaleTime(
                    1.0f
                        - personality->kiUsage,
                    9000,
                    16000
                );

            cooldown = (int)(
                (float)cooldown
                * difficulty->decisionTimeScale
            );

            desiredCharge =
                difficulty->level
                    == ZEQ_AI_DIFFICULTY_EASY
                ? 65
                : 100;

            zeqAINextBeamResponseTime[clientNum] =
                level.time + cooldown;

            ZEQ_AI_BeamBegin(
                clientNum,
                targetNum,
                ZEQ_AI_BEAM_MODE_COMBAT_RESPONSE,
                ZEQ_AI_BEAM_STATE_SELECT,
                selectedSkill,
                selectedAlt,
                10000,
                desiredCharge
            );

            G_Printf(
                "ZEQ AI BEAM: bot %d (%s) acepta el beam rival con ranura %d %s y carga %d%%\n",
                clientNum,
                difficulty->displayName,
                selectedSkill,
                selectedAlt
                    ? "secundaria"
                    : "primaria",
                desiredCharge
            );

            return ZEQ_AI_RunBeamSequence(
                bot,
                target,
                cmd
            );
        }
    }

    /*
     * Si no aceptó el choque, no ignorar el beam: mantener una
     * maniobra defensiva durante la carga y el disparo.
     */
    if ( targetPhase != ZEQ_AI_TARGET_BEAM_NONE ) {
        return ZEQ_AI_RunBeamDefense(
            bot,
            target,
            cmd,
            targetPhase,
            personality
        );
    }

    ZEQ_AI_ClearBeamDefense( clientNum );

    /*
     * A partir de aquí solo se consideran beams iniciados por el
     * propio bot, que requieren estar completamente disponible.
     */
    if ( !canBeamRespond ) {
        return qfalse;
    }

    /*
     * Iniciar ocasionalmente una oportunidad épica a distancia.
     * La decisión es poco frecuente y tiene un enfriamiento
     * largo; el combate melee continúa siendo la conducta base.
     */
    if (
        distanceSquared
            > ( 450.0f * 450.0f )
        && distanceSquared
            < ( 1400.0f * 1400.0f )
        && !targetAttacking
        && !targetBlocking
        && zeqAINextBeamDecisionTime[clientNum]
            <= level.time
        && zeqAINextBeamInitiationTime[clientNum]
            <= level.time
    ) {
        zeqAINextBeamDecisionTime[clientNum] =
            level.time + 1800;

        roll =
            (
                level.time / 79
                + clientNum * 47
                + targetNum * 31
            ) % 100;

        chance =
            12
            + (int)(
                personality->kiUsage * 24.0f
            );

        switch ( difficulty->level ) {
            case ZEQ_AI_DIFFICULTY_EASY:
                chance = 5;
                break;

            case ZEQ_AI_DIFFICULTY_HARD:
                chance += 8;
                break;

        case ZEQ_AI_DIFFICULTY_ELITE:
            /*
             * Elite no inicia beams contra un rival libre: son fáciles
             * de esquivar y la carga regala la iniciativa. Todavía
             * responde a beams rivales y conserva el remate específico
             * contra objetivos lanzados.
             */
            chance = 0;
            break;

            case ZEQ_AI_DIFFICULTY_NORMAL:
            default:
                break;
        }

        if (
            roll < chance
            && ZEQ_AI_FindBeamSkill(
                bot,
                0,
                &selectedSkill,
                &selectedAlt
            )
        ) {
            desiredCharge =
                60
                + (int)(
                    personality->kiUsage
                    * 30.0f
                );

            if (
                difficulty->level
                == ZEQ_AI_DIFFICULTY_EASY
            ) {
                desiredCharge =
                    40
                    + (int)(
                        personality->kiUsage * 15.0f
                    );
            } else if (
                difficulty->level
                == ZEQ_AI_DIFFICULTY_HARD
                && desiredCharge < 82
            ) {
                desiredCharge = 82;
            } else if (
                difficulty->level
                == ZEQ_AI_DIFFICULTY_ELITE
            ) {
                desiredCharge = 95;
            }

            cooldown =
                ZEQ_AI_CombatScaleTime(
                    1.0f
                        - personality->kiUsage,
                    10000,
                    18000
                );

            cooldown = (int)(
                (float)cooldown
                * difficulty->decisionTimeScale
            );

            zeqAINextBeamInitiationTime[
                clientNum
            ] = level.time + cooldown;

            ZEQ_AI_BeamBegin(
                clientNum,
                targetNum,
                ZEQ_AI_BEAM_MODE_COMBAT_INITIATOR,
                ZEQ_AI_BEAM_STATE_SELECT,
                selectedSkill,
                selectedAlt,
                10000,
                desiredCharge
            );

            G_Printf(
                "ZEQ AI BEAM: bot %d (%s) inicia un choque con ranura %d %s y carga %d%%\n",
                clientNum,
                difficulty->displayName,
                selectedSkill,
                selectedAlt
                    ? "secundaria"
                    : "primaria",
                desiredCharge
            );

            return ZEQ_AI_RunBeamSequence(
                bot,
                target,
                cmd
            );
        }
    }

    return qfalse;
}


/*
==================
ZEQ_AI_CanTransformToNextTier

Comprueba los mismos requisitos que checkTier() antes
de pedir una transformación.
==================
*/
/* The server commits on release after the same checkpoint as a human. */
qboolean ZEQ_AI_ChargeNextTier(const playerState_t *ps, usercmd_t *cmd) {
    int elapsed = ps->powerLevel[plTierCharge];
    cmd->buttons = 0;
    cmd->forwardmove = cmd->rightmove = cmd->upmove = 0;
    if (elapsed >= BG_TierCheckpointTime(1, qfalse)) return qtrue;
    if (elapsed >= 0 && ps->powerLevel[plTierSelectLimit]>ps->powerLevel[plTierCurrent]+1
        && BG_TierChargeAllowed(ps)) {
        cmd->buttons = BUTTON_POWERLEVEL;
        cmd->forwardmove = 127;
    }
    return qfalse;
}

static qboolean ZEQ_AI_CanTransformToNextTier(
    const gentity_t *bot
) {
    const playerState_t *ps;
    const tierConfig_g *nextTier;
    int currentTier;

    if (
        !bot
        || !bot->client
    ) {
        return qfalse;
    }

    ps = &bot->client->ps;

    currentTier =
        ps->powerLevel[plTierCurrent];

    /*
     * Existen como máximo ocho tiers: 0 a 7.
     */
    if (
        currentTier < 0
        || currentTier >= 7
    ) {
        return qfalse;
    }

    nextTier =
        &bot->client->tiers[currentTier + 1];

    if ( !nextTier->exists ) {
        return qfalse;
    }

    if (
        ps->powerLevel[plCurrent]
            < nextTier->requirementCurrent
        || ps->powerLevel[plFatigue]
            < nextTier->requirementFatigue
        || ps->powerLevel[plHealth]
            < nextTier->requirementHealth
        || ps->powerLevel[plMaximum]
            < nextTier->requirementMaximum
        || ps->powerLevel[plCurrent]
            < nextTier->sustainCurrent
        || ps->powerLevel[plFatigue]
            < nextTier->sustainFatigue
        || ps->powerLevel[plHealth]
            < nextTier->sustainHealth
        || ps->powerLevel[plMaximum]
            < nextTier->sustainMaximum
    ) {
        return qfalse;
    }

    return qtrue;
}

/*
==================
ZEQ_AI_CombatReset
==================
*/
/* A visible charge aimed toward the bot, not knowledge of hidden skills. */
static qboolean ZEQ_AI_DefendVisibleCharge(
    gentity_t *bot, gentity_t *target, usercmd_t *cmd, int clientNum,
    float distanceSquared, const zeqAIDifficulty_t *difficulty,
    float reaction, float defense
) {
    vec3_t towardBot, aim, botAim, start, end;
    trace_t trace;
    int delay, chance, roll;
    qboolean charging;

    charging = target->client->ps.weaponstate == WEAPON_CHARGING
        || target->client->ps.weaponstate == WEAPON_ALTCHARGING;
    if ( !charging || distanceSquared < 180.0f * 180.0f
        || distanceSquared > 3000.0f * 3000.0f ) {
        zeqAIChargeThreatSince[clientNum] = 0;
        zeqAIChargeDefenseUntil[clientNum] = 0;
        return qfalse;
    }
    VectorSubtract( bot->client->ps.origin, target->client->ps.origin, towardBot );
    VectorNormalize( towardBot );
    AngleVectors( target->client->ps.viewangles, aim, NULL, NULL );
    AngleVectors( bot->client->ps.viewangles, botAim, NULL, NULL );
    if ( DotProduct( aim, towardBot ) < 0.80f
        || DotProduct( botAim, towardBot ) > -0.35f ) {
        zeqAIChargeThreatSince[clientNum] = 0;
        zeqAIChargeDefenseUntil[clientNum] = 0;
        return qfalse;
    }
    VectorCopy( bot->client->ps.origin, start );
    VectorCopy( target->client->ps.origin, end );
    start[2] += bot->client->ps.viewheight;
    end[2] += target->client->ps.viewheight;
    trap_Trace( &trace, start, NULL, NULL, end, clientNum, MASK_SHOT );
    if ( trace.fraction < 1.0f && trace.entityNum != (int)( target - g_entities ) ) {
        zeqAIChargeThreatSince[clientNum] = 0;
        zeqAIChargeDefenseUntil[clientNum] = 0;
        return qfalse;
    }
    if ( !zeqAIChargeThreatSince[clientNum]
        || zeqAIChargeThreatTarget[clientNum] != (int)( target - g_entities ) ) {
        zeqAIChargeThreatTarget[clientNum] = (int)( target - g_entities );
        zeqAIChargeThreatSince[clientNum] = level.time;
    }
    /* Never release the bot's own charged weapon or bypass mobility states. */
    if ( bot->client->ps.weaponstate != WEAPON_READY
        || bot->client->ps.timers[tmImpede] > 0
        || bot->client->ps.timers[tmFreeze] > 0
        || bot->client->ps.timers[tmKnockback] != 0
        || ( bot->client->ps.bitFlags & ( usingMelee | usingWeapon
            | usingZanzoken | usingSoar | isPreparing | isGuiding
            | isStruggling | isDead | isUnconcious | isCrashed ) ) ) return qfalse;
    delay = (int)( ZEQ_AI_CombatScaleTime( 1.0f - reaction, 120, 420 )
        * difficulty->decisionTimeScale );
    if ( difficulty->level == ZEQ_AI_DIFFICULTY_EASY ) delay += 200;
    if ( zeqAIChargeDefenseUntil[clientNum] <= level.time
        && level.time - zeqAIChargeThreatSince[clientNum] >= delay
        && zeqAIChargeDefenseNext[clientNum] <= level.time ) {
        chance = 15 + (int)( defense * 65.0f );
        if ( difficulty->level == ZEQ_AI_DIFFICULTY_EASY ) chance /= 2;
        roll = ( level.time / 43 + clientNum * 61 ) % 100;
        zeqAIChargeDefenseNext[clientNum] = level.time + 1400;
        if ( roll < chance ) {
            zeqAIChargeDefenseUntil[clientNum] = level.time + 400;
            zeqAIChargeDefenseSide[clientNum] = ( roll & 1 ) ? 1 : -1;
        }
    }
    if ( zeqAIChargeDefenseUntil[clientNum] <= level.time ) return qfalse;
    cmd->buttons &= ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK );
    cmd->buttons |= BUTTON_BLOCK;
    cmd->forwardmove = 0;
    cmd->rightmove = zeqAIChargeDefenseSide[clientNum] * 127;
    cmd->upmove = 0;
    return qtrue;
}

void ZEQ_AI_CombatReset(
    gentity_t *bot
) {
    int clientNum;

    clientNum =
        ZEQ_AI_CombatClientIndex( bot );

    if ( clientNum < 0 ) {
        return;
    }

    zeqAICombatState[clientNum] =
        ZEQ_AI_COMBAT_ATTACK;

    zeqAICombatStateUntil[clientNum] = 0;

    zeqAIChargeThreatTarget[clientNum] = -1;
    zeqAIChargeThreatSince[clientNum] = 0;
    zeqAIChargeDefenseUntil[clientNum] = 0;
    zeqAIChargeDefenseNext[clientNum] = 0;
    zeqAIChargeDefenseSide[clientNum] = 1;

    zeqAICombatStrafeDirection[clientNum] =
        ( clientNum % 2 ) ? 1 : -1;

    zeqAINextCombatStrafeChangeTime[clientNum] = 0;

    zeqAITargetBlocking[clientNum] =
        qfalse;

    zeqAITargetBlockingKnown[clientNum] =
        qfalse;
    
    zeqAINextGuardAttackTime[clientNum] = 0;
    
    zeqAIGuardAttackUntil[clientNum] = 0;

    zeqAIGuardNoviceButtons[clientNum] = 0;

    zeqAIGuardState[clientNum] =
    ZEQ_AI_GUARD_NONE;

    zeqAIGuardStateUntil[clientNum] = 0;

    zeqAISustainedGuardRetreatUntil[clientNum] = 0;

    zeqAISustainedGuardCooldownUntil[clientNum] = 0;

    zeqAIDefenseUntil[clientNum] = 0;

    zeqAINextDefenseDecisionTime[clientNum] = 0;

    zeqAIWasTargetAttacking[clientNum] = qfalse;
    zeqAIDefenseAttackTarget[clientNum] = -1;
    zeqAIDefenseAttackStartTime[clientNum] = 0;
    zeqAIDefendedCurrentAttack[clientNum] = qfalse;
    zeqAICounterAttackUntil[clientNum] = 0;

    zeqAITeleportUntil[clientNum] = 0;

    zeqAINextTeleportDecisionTime[clientNum] = 0;

    zeqAITeleportDirection[clientNum] = 1;

    ZEQ_AI_ClearBeamDefense( clientNum );

    zeqAIBeamPostBlockEscapeUntil[clientNum] = 0;

    zeqAIBeamPostBlockTeleportUntil[clientNum] = 0;

    zeqAIBeamPostBlockDirection[clientNum] = 1;

    zeqAIPowerAttackUntil[clientNum] = 0;

    zeqAITriangleState[clientNum] =
        ZEQ_AI_TRIANGLE_NONE;

    zeqAITriangleTarget[clientNum] = -1;
    zeqAITriangleUntil[clientNum] = 0;
    zeqAITriangleCooldownUntil[clientNum] = 0;

    ZEQ_AI_ResetEliteOpponentModel( clientNum, -1 );

    zeqAIVulnerableTarget[clientNum] = -1;

    zeqAIVulnerableSince[clientNum] = 0;

    zeqAIOffensiveChaseTarget[clientNum] = -1;

    zeqAIOffensiveChaseUntil[clientNum] = 0;

    zeqAIOffensiveStrikeUntil[clientNum] = 0;

    zeqAIOffensiveChaseUsesZanzoken[clientNum] =
        qfalse;

    zeqAIOffensiveCaptureComboUntil[clientNum] = 0;

    zeqAIComboObservedTarget[clientNum] = -1;
    zeqAIComboObservedKnockback[clientNum] = 0;
    zeqAIComboObservedDirection[clientNum] = 0;
    zeqAIComboObservedCrash[clientNum] = qfalse;
    zeqAIComboDownTarget[clientNum] = -1;
    zeqAIComboDownUntil[clientNum] = 0;
    zeqAIPowerThrowDown[clientNum] = qfalse;

    zeqAIKiAttackUntil[clientNum] = 0;

    zeqAINextEliteKnockbackBeamTime[clientNum] =
        level.time + 1200;

    zeqAINextKiAttackDecisionTime[clientNum] =
        level.time + 1200;

    zeqAIBoostUntil[clientNum] = 0;

    zeqAINextBoostTime[clientNum] =
        level.time + 800;

    zeqAIEnergyState[clientNum] =
    ZEQ_AI_ENERGY_NORMAL;

    zeqAIFatigueConservation[clientNum] = qfalse;

    zeqAIEnergyCombatOverrideUntil[clientNum] = 0;

    zeqAITransformTargetTier[clientNum] = -1;

    zeqAITransformPrepareUntil[clientNum] = 0;

    zeqAIObservedTargetClient[clientNum] = -1;

    zeqAIObservedTargetTier[clientNum] = -1;

    zeqAIRivalTransformResponseUntil[clientNum] = 0;

    zeqAIRivalTransformResponseReadyTime[clientNum] = 0;

    /*
    * No considerar una transformación inmediatamente
    * después de entrar al combate.
    */
    zeqAINextTransformDecisionTime[clientNum] =
        level.time + 4500;
    /*
    * Esperar dos segundos después de entrar en combate
    * antes de considerar el primer lanzamiento.
    */
    zeqAINextPowerAttackDecisionTime[clientNum] =
        level.time + 2000;;
}

void ZEQ_AI_BeginSoarCaptureCombo(
    gentity_t *bot,
    gentity_t *target
) {
    int clientNum;
    int targetClientNum;

    if ( !bot || !bot->client || !target || !target->client
        || !( bot->r.svFlags & SVF_BOT ) ) {
        return;
    }

    clientNum = (int)( bot - g_entities );
    targetClientNum = (int)( target - g_entities );
    if ( clientNum < 0 || clientNum >= MAX_CLIENTS
        || targetClientNum < 0 || targetClientNum >= MAX_CLIENTS ) {
        return;
    }

    zeqAIOffensiveChaseTarget[clientNum] = targetClientNum;
    zeqAIOffensiveStrikeUntil[clientNum] = 0;
    zeqAIOffensiveCaptureComboUntil[clientNum] = level.time + 2800;
    zeqAIOffensiveChaseUntil[clientNum] =
        zeqAIOffensiveCaptureComboUntil[clientNum];
    zeqAIOffensiveChaseUsesZanzoken[clientNum] =
        ( bot->client->ps.states & canZanzoken )
        && bot->client->ps.powerLevel[plMaximum] > 0
        && bot->client->ps.powerLevel[plFatigue] * 100
            >= bot->client->ps.powerLevel[plMaximum] * 30
        ? qtrue : qfalse;

    zeqAITeleportUntil[clientNum] = 0;
    zeqAIDefenseUntil[clientNum] = 0;
    zeqAIGuardAttackUntil[clientNum] = 0;
    zeqAIPowerAttackUntil[clientNum] = 0;

    G_Printf(
        "ZEQ AI COMBO: bot %d enlaza captura aerea con Zanzoken hacia %d\n",
        clientNum,
        targetClientNum
    );
}

/*
==================
ZEQ_AI_RunCombat
==================
*/
void ZEQ_AI_RunCombat(
    gentity_t *bot,
    gentity_t *target,
    usercmd_t *cmd,
    const vec3_t direction
) {
    int clientNum;
    int variation;
    int guardVariation;
    int attackDuration;
    int retreatDuration;
    int retreatChance;
    int retreatRoll;
    int pauseDuration;
    int guardInterval;
    int guardPressureDuration;
    int guardRetreatDuration;
    int guardWaitDuration;
    int targetBlockingDuration;
    int sustainedGuardLimit;
    int sustainedRetreatDuration;
    int defenseRoll;
    int defenseDuration;
    int defenseDecisionDelay;
    int defenseReactionDelay;
    int counterRoll;
    int counterChance;
    int counterDuration;
    int teleportRoll;
    int teleportDuration;
    int teleportRetryDelay;
    float distanceSquared;
    int powerAttackRoll;
    int powerAttackChance;
    int powerAttackCooldown;
    int powerAttackRetryDelay;
    int targetClientNum;
    int vulnerableDuration;
    int vulnerableThreshold;
    int targetKnockbackTime;
    int offensiveTeleportChance;
    int offensiveStrikeDuration;
    float boostPreference;
    int boostDuration;
    int boostCooldown;
    float currentPowerRatio;
    float fatigueRatio;
    float powerChargeStartRatio;
    float powerChargeStopRatio;
    float fatigueRecoveryStartRatio;
    float fatigueRecoveryStopRatio;
    float energySafeDistance;
    float boostMinimumFatigueRatio;
    float minimumKiAttackPowerRatio;
    float teleportMinimumFatigueRatio;
    float effectiveTeleportChance;
    int maximumPower;
    int currentTier;
    int transformRoll;
    int transformChance;
    int transformRetryDelay;
    int transformCooldown;
    int transformPrepareDuration;
    int transformResponseDelay;
    float healthRatio;
    float transformSafeDistance;
    int targetTier;
    qboolean respondingToRivalTransformation;
    qboolean targetPassive;
    qboolean targetFleeing;
    qboolean targetVulnerable;
    qboolean targetBlocking;
    const zeqAIPersonality_t *personality;
    const zeqAIDifficulty_t *difficulty;
    qboolean targetAttacking;
    qboolean defenseReactionReady;
    float effectiveReaction;
    float effectiveDefense;
    int mistakeRoll;
    int selectedFinisherSkill;
    int selectedFinisherCharge;
    int eliteFinisherRoll;
    qboolean selectedFinisherAlt;
    qboolean conservingFatigue;
    qboolean fatiguePressureTurn;

    if (
        !bot
        || !bot->client
        || !target
        || !target->client
        || !cmd
    ) {
        return;
    }

    clientNum =
        ZEQ_AI_CombatClientIndex( bot );

    if ( clientNum < 0 ) {
        return;
    }
personality =
    ZEQ_AI_PersonalityGet( bot );

difficulty =
    ZEQ_AI_DifficultyGet( bot );

effectiveReaction =
    personality->reaction
    * difficulty->reactionScale;

if ( effectiveReaction > 1.0f ) {
    effectiveReaction = 1.0f;
}

effectiveDefense =
    personality->defense
    * difficulty->defenseScale;

if ( effectiveDefense > 1.0f ) {
    effectiveDefense = 1.0f;
}

    /*
     * Detectar también choques que no hayan comenzado mediante
     * la máquina de estados de beams de la IA.
     */
    ZEQ_AI_UpdateStruggleAftermath(
        bot,
        clientNum
    );

    /*
     * Un choque físicamente activo tiene prioridad absoluta sobre
     * defensa, recuperación, melee y navegación. Antes esta
     * comprobación ocurría mucho más abajo, por lo que otra rama
     * podía ordenar bloquear o esquivar y abandonar el beam.
     */
    if (
        bot->client->ps.bitFlags
        & isStruggling
    ) {
        cmd->forwardmove = 0;
        cmd->rightmove = 0;
        cmd->upmove = 0;

        cmd->buttons &= ~BUTTON_ATTACK;
        cmd->buttons &= ~BUTTON_ALT_ATTACK;
        cmd->buttons &= ~BUTTON_TELEPORT;
        cmd->buttons &= ~BUTTON_GESTURE;
        cmd->buttons &= ~BUTTON_BLOCK;
        cmd->buttons &= ~BUTTON_POWERLEVEL;

        /*
         * El aura no puede activarse por primera vez durante el
         * choque, pero sí debe conservarse si ya estaba encendida.
         */
        if (
            bot->client->ps.bitFlags
            & usingBoost
        ) {
            cmd->buttons |= BUTTON_BOOST;
        }

        G_ClashBotInput(bot,cmd);

        zeqAIKiAttackUntil[clientNum] = 0;
        zeqAIDefenseUntil[clientNum] = 0;
        zeqAITeleportUntil[clientNum] = 0;

        return;
    }

        /*
    * Leer el bloqueo real del objetivo.
    */
    targetBlocking =
        ZEQ_AI_TargetIsBlocking( target );
     /*
    * Leer la ofensiva del objetivo.
    */
    targetAttacking =
    ZEQ_AI_TargetIsAttacking( target );

targetClientNum =
    (int)( target - g_entities );

/*
 * Registrar el comienzo de cada ofensiva. Antes Easy podía bloquear o
 * usar Zanzoken en el mismo frame que Elite porque ambos evaluaban el
 * peligro inmediatamente. Esta memoria introduce una reacción visible.
 */
if (
    zeqAIDefenseAttackTarget[clientNum]
        != targetClientNum
) {
    zeqAIDefenseAttackTarget[clientNum] =
        targetClientNum;

    zeqAIDefenseAttackStartTime[clientNum] =
        targetAttacking
        ? level.time
        : 0;
} else if (
    targetAttacking
    && !zeqAIWasTargetAttacking[clientNum]
) {
    zeqAIDefenseAttackStartTime[clientNum] =
        level.time;
} else if ( !targetAttacking ) {
    zeqAIDefenseAttackStartTime[clientNum] = 0;
}

/*
 * reaction y decisionTimeScale determinan cuánto tarda en reconocer
 * la ofensiva. El margen adicional de Easy representa vacilación;
 * Elite puede responder casi inmediatamente, pero nunca en tiempo cero.
 */
defenseReactionDelay =
    ZEQ_AI_CombatScaleTime(
        1.0f - effectiveReaction,
        60,
        300
    );

defenseReactionDelay = (int)(
    (float)defenseReactionDelay
    * difficulty->decisionTimeScale
);

switch ( difficulty->level ) {
    case ZEQ_AI_DIFFICULTY_EASY:
        defenseReactionDelay += 260;
        break;

    case ZEQ_AI_DIFFICULTY_NORMAL:
        defenseReactionDelay += 70;
        break;

    case ZEQ_AI_DIFFICULTY_HARD:
        defenseReactionDelay += 20;
        break;

    case ZEQ_AI_DIFFICULTY_ELITE:
    default:
        break;
}

defenseReactionReady = qfalse;

if (
    targetAttacking
    && zeqAIDefenseAttackStartTime[clientNum] > 0
    && level.time
        - zeqAIDefenseAttackStartTime[clientNum]
        >= defenseReactionDelay
) {
    defenseReactionReady = qtrue;
}

/*
 * Detectar el final de una ofensiva rival. El bot solamente puede
 * considerarla una apertura si bloqueó o evadió parte del ataque.
 */
if (
    zeqAIVulnerableTarget[clientNum]
    != targetClientNum
) {
    zeqAIWasTargetAttacking[clientNum] =
        targetAttacking;
    zeqAIDefendedCurrentAttack[clientNum] =
        qfalse;
    zeqAICounterAttackUntil[clientNum] = 0;
} else if ( targetAttacking ) {
    if ( !zeqAIWasTargetAttacking[clientNum] ) {
        zeqAIDefendedCurrentAttack[clientNum] =
            qfalse;
        zeqAICounterAttackUntil[clientNum] = 0;
    }

    zeqAIWasTargetAttacking[clientNum] =
        qtrue;
} else if ( zeqAIWasTargetAttacking[clientNum] ) {
    zeqAIWasTargetAttacking[clientNum] =
        qfalse;

    if ( zeqAIDefendedCurrentAttack[clientNum] ) {
        switch ( difficulty->level ) {
            case ZEQ_AI_DIFFICULTY_EASY:
                counterChance = 4;
                counterDuration = 300;
                break;

            case ZEQ_AI_DIFFICULTY_HARD:
                counterChance = 75;
                counterDuration = 650;
                break;

            case ZEQ_AI_DIFFICULTY_ELITE:
                counterChance = 95;
                counterDuration = 800;
                break;

            case ZEQ_AI_DIFFICULTY_NORMAL:
            default:
                counterChance = 35;
                counterDuration = 480;
                break;
        }

        counterRoll =
            (
                level.time / 43
                + clientNum * 157
                + targetClientNum * 83
            ) % 100;

        if ( counterRoll < counterChance ) {
            zeqAICounterAttackUntil[clientNum] =
                level.time + counterDuration;

            /*
             * Soltar la guardia y permitir que el sistema de
             * lanzamiento cargado evalúe esta apertura ahora.
             */
            zeqAIDefenseUntil[clientNum] = 0;
            zeqAINextPowerAttackDecisionTime[clientNum] =
                level.time;

            G_Printf(
                "ZEQ AI COUNTER: bot %d (%s) castiga el final del ataque\n",
                clientNum,
                difficulty->displayName
            );
        }
    }

    zeqAIDefendedCurrentAttack[clientNum] =
        qfalse;
}

targetFleeing =
    ZEQ_AI_TargetIsFleeingUnprotected(
        target,
        targetBlocking,
        targetAttacking,
        direction
    );

targetPassive =
    ZEQ_AI_TargetIsPassive(
        target,
        targetBlocking,
        targetAttacking
    )
    || targetFleeing;

/*
 * Al cambiar de rival, comenzar una memoria nueva.
 */
if (
    zeqAIVulnerableTarget[clientNum]
    != targetClientNum
) {
    zeqAIVulnerableTarget[clientNum] =
        targetClientNum;

    zeqAIVulnerableSince[clientNum] =
        targetPassive
        ? level.time
        : 0;
} else if ( targetPassive ) {
    if (
        zeqAIVulnerableSince[clientNum]
        <= 0
    ) {
        zeqAIVulnerableSince[clientNum] =
            level.time;
    }
} else {
    zeqAIVulnerableSince[clientNum] = 0;
}

/*
 * reaction alta permite reconocer antes la oportunidad.
 *
 * reaction 1.00 -> aproximadamente 250 ms
 * reaction 0.50 -> aproximadamente 450 ms
 * reaction 0.00 -> aproximadamente 650 ms
 */
vulnerableThreshold =
    ZEQ_AI_CombatScaleTime(
        1.0f - effectiveReaction,
        250,
        650
    );

vulnerableThreshold =
    (int)(
        (float)vulnerableThreshold
        * difficulty->decisionTimeScale
    );

/* Huir descubierto es más evidente que permanecer quieto. */
if ( targetFleeing ) {
    vulnerableThreshold /= 2;

    if ( vulnerableThreshold < 120 ) {
        vulnerableThreshold = 120;
    }
}

vulnerableDuration = 0;

if (
    zeqAIVulnerableSince[clientNum] > 0
) {
    vulnerableDuration =
        level.time
        - zeqAIVulnerableSince[clientNum];
}

targetVulnerable =
    targetPassive
    && vulnerableDuration
        >= vulnerableThreshold;

    distanceSquared =
    VectorLengthSquared( direction );

    /* Use the same close-entry command as a player, not a forced interrupt.
     * Higher difficulties are more likely to punish a point-blank ki charge. */
    if ( distanceSquared <= 80.0f*80.0f
        && (target->client->ps.weaponstate == WEAPON_CHARGING
            || target->client->ps.weaponstate == WEAPON_ALTCHARGING)
        && bot->client->ps.weaponstate == WEAPON_READY
        && !bot->client->ps.timers[tmFreeze]
        && !bot->client->ps.timers[tmKnockback]
        && !bot->client->ps.timers[tmLockSightLoss]
        && !(bot->client->ps.pm_flags & PMF_ENTRY_HELD)
        && ((level.time/200 + clientNum*17)%100)
            < (difficulty->level == ZEQ_AI_DIFFICULTY_ELITE ? 60 :
                difficulty->level == ZEQ_AI_DIFFICULTY_HARD ? 40 :
                difficulty->level == ZEQ_AI_DIFFICULTY_EASY ? 5 : 20) ) {
        cmd->buttons &= ~(BUTTON_BLOCK | BUTTON_ATTACK | BUTTON_ALT_ATTACK | BUTTON_POWERLEVEL);
        cmd->buttons |= BUTTON_MELEE_ENTRY;
        cmd->forwardmove = 127;
        cmd->rightmove = cmd->upmove = 0;
        return;
    }

/*
 * ============================================================
 * GESTIÓN DE ENERGÍA
 *
 * plCurrent:
 *     poder actual utilizado por técnicas y daño.
 *
 * plFatigue:
 *     resistencia utilizada por aura, Zanzoken y otras acciones.
 *
 * plFatigue se recupera automáticamente al permanecer quieto.
 * plCurrent se aumenta con BUTTON_POWERLEVEL + rightmove.
 * ============================================================
 */

maximumPower =
    bot->client->ps.powerLevel[plMaximum];

if ( maximumPower > 0 ) {
    currentPowerRatio =
        (float)bot->client->ps.powerLevel[plCurrent]
        / (float)maximumPower;

    fatigueRatio =
        (float)bot->client->ps.powerLevel[plFatigue]
        / (float)maximumPower;
} else {
    currentPowerRatio = 1.0f;
    fatigueRatio = 1.0f;
}

/*
 * Los personajes que usan mucho Ki comienzan a cargar antes
 * y buscan recuperar una cantidad mayor.
 *
 * kiUsage 0.00:
 *     comienza al 20%, termina al 70%.
 *
 * kiUsage 1.00:
 *     comienza al 40%, termina al 95%.
 */
powerChargeStartRatio =
    0.20f
    + personality->kiUsage * 0.20f;

powerChargeStopRatio =
    0.70f
    + personality->kiUsage * 0.25f;

/*
 * Los personajes agresivos consumen más aura, por lo que
 * también protegen más su reserva de fatiga.
 */
fatigueRecoveryStartRatio =
    0.14f
    + personality->aggression * 0.06f;

/*
 * retreat alto hace que el personaje sea más paciente
 * recuperando resistencia antes de volver.
 */
fatigueRecoveryStopRatio =
    0.28f
    + personality->retreat * 0.08f;

/*
 * Distancia que el bot intenta obtener antes de descansar
 * o comenzar a cargar.
 *
 * retreat 0.00 -> 180 unidades.
 * retreat 1.00 -> 280 unidades.
 *
 * Antes llegaba hasta 440 y el bot parecía abandonar la pelea cada vez
 * que administraba energía.
 */
energySafeDistance =
    180.0f
    + personality->retreat * 100.0f;

boostMinimumFatigueRatio = 0.25f;
minimumKiAttackPowerRatio = 0.15f;
teleportMinimumFatigueRatio = 0.18f;

effectiveTeleportChance =
    personality->teleportChance
    * difficulty->reactionScale;
if (difficulty->level == ZEQ_AI_DIFFICULTY_EASY) effectiveTeleportChance *= 0.12f;
if (difficulty->level == ZEQ_AI_DIFFICULTY_NORMAL) effectiveTeleportChance *= 0.62f;

if ( effectiveTeleportChance > 1.0f ) {
    effectiveTeleportChance = 1.0f;
}

/*
 * La personalidad conserva el estilo. La dificultad determina
 * cuanta reserva deja antes de comprometer nuevos recursos.
 */
switch ( difficulty->level ) {
    case ZEQ_AI_DIFFICULTY_EASY:
        powerChargeStartRatio -= 0.07f;
        powerChargeStopRatio -= 0.12f;
        fatigueRecoveryStartRatio -= 0.04f;
        fatigueRecoveryStopRatio -= 0.04f;
        energySafeDistance -= 50.0f;
        boostMinimumFatigueRatio = 0.12f;
        minimumKiAttackPowerRatio = 0.10f;
        teleportMinimumFatigueRatio = 0.08f;
        break;

    case ZEQ_AI_DIFFICULTY_HARD:
        powerChargeStartRatio += 0.03f;
        powerChargeStopRatio += 0.02f;
        fatigueRecoveryStartRatio += 0.03f;
        fatigueRecoveryStopRatio += 0.03f;
        energySafeDistance += 30.0f;
        boostMinimumFatigueRatio = 0.35f;
        minimumKiAttackPowerRatio = 0.23f;
        teleportMinimumFatigueRatio = 0.28f;
        break;

    case ZEQ_AI_DIFFICULTY_ELITE:
        powerChargeStartRatio += 0.05f;
        powerChargeStopRatio += 0.03f;
        fatigueRecoveryStartRatio += 0.05f;
        fatigueRecoveryStopRatio += 0.04f;
        energySafeDistance += 50.0f;
        boostMinimumFatigueRatio = 0.42f;
        minimumKiAttackPowerRatio = 0.30f;
        teleportMinimumFatigueRatio = 0.35f;
        break;

    case ZEQ_AI_DIFFICULTY_NORMAL:
    default:
        break;
}

if ( powerChargeStartRatio < 0.10f ) {
    powerChargeStartRatio = 0.10f;
}

if ( powerChargeStopRatio > 0.98f ) {
    powerChargeStopRatio = 0.98f;
}

if (
    powerChargeStopRatio
    < powerChargeStartRatio + 0.20f
) {
    powerChargeStopRatio =
        powerChargeStartRatio + 0.20f;
}

if ( fatigueRecoveryStartRatio < 0.10f ) {
    fatigueRecoveryStartRatio = 0.10f;
}

if ( fatigueRecoveryStopRatio > 0.95f ) {
    fatigueRecoveryStopRatio = 0.95f;
}

if (
    fatigueRecoveryStopRatio
    < fatigueRecoveryStartRatio + 0.20f
) {
    fatigueRecoveryStopRatio =
        fatigueRecoveryStartRatio + 0.20f;
}

if ( fatigueRatio <= fatigueRecoveryStartRatio ) {
    zeqAIFatigueConservation[clientNum] = qtrue;
} else if ( fatigueRatio >= fatigueRecoveryStopRatio ) {
    zeqAIFatigueConservation[clientNum] = qfalse;
}
conservingFatigue = zeqAIFatigueConservation[clientNum];

if ( conservingFatigue ) {
    /* No cargar poder ni mantener acciones costosas durante la reserva
     * crítica. La IA continuará combatiendo mediante el turno defensivo. */
    zeqAIEnergyState[clientNum] = ZEQ_AI_ENERGY_NORMAL;
    zeqAIBoostUntil[clientNum] = 0;
    zeqAIKiAttackUntil[clientNum] = 0;
    zeqAIPowerAttackUntil[clientNum] = 0;
    cmd->buttons &= ~( BUTTON_BOOST | BUTTON_POWERLEVEL );

    effectiveDefense += 0.22f;
    if ( effectiveDefense > 1.0f ) effectiveDefense = 1.0f;
}

if (zeqAIKiAttackUntil[clientNum] > 0
    && ZEQ_AI_DrivePower(bot, target, cmd, clientNum, sqrt(distanceSquared),
        targetAttacking && distanceSquared < 480.0f * 480.0f,
        Com_Clamp(0.04f, 0.21f, 0.05f + personality->teleportChance * 0.20f))) return;

/* El antiguo estado de descanso inmovilizaba o hacía caminar lateralmente al
 * bot. La conservación nueva ocurre dentro del combate, nunca en un estado
 * separado que pueda quedarse atascado entre dos rivales agotados. */
if ( zeqAIEnergyState[clientNum] == ZEQ_AI_ENERGY_RECOVER_FATIGUE ) {
    zeqAIEnergyState[clientNum] = ZEQ_AI_ENERGY_NORMAL;
}

/*
 * ============================================================
 * TRANSFORMACIÓN TÁCTICA
 * ============================================================
 */

currentTier =
    bot->client->ps.powerLevel[plTierCurrent];


if ( maximumPower > 0 ) {
    healthRatio =
        (float)bot->client->ps.powerLevel[plHealth]
        / (float)maximumPower;
} else {
    healthRatio = 1.0f;
}


targetTier =
    target->client->ps.powerLevel[plTierCurrent];

/*
 * Un novato tarda en reconocer la escalada. Los niveles altos
 * reaccionan con rapidez, pero siguen usando las mismas reglas
 * y requisitos de transformacion del juego.
 */
switch ( difficulty->level ) {
    case ZEQ_AI_DIFFICULTY_EASY:
        transformResponseDelay = 2200;
        break;

    case ZEQ_AI_DIFFICULTY_HARD:
        transformResponseDelay = 450;
        break;

    case ZEQ_AI_DIFFICULTY_ELITE:
        transformResponseDelay = 180;
        break;

    case ZEQ_AI_DIFFICULTY_NORMAL:
    default:
        transformResponseDelay = 900;
        break;
}

/*
 * ============================================================
 * DETECCIÓN DE ESCALADA DE PODER
 *
 * Recordar el tier del rival para detectar cuándo se transforma.
 * ============================================================
 */

/*
 * El bot cambió de objetivo.
 */
if (
    zeqAIObservedTargetClient[clientNum]
        != targetClientNum
) {
    zeqAIObservedTargetClient[clientNum] =
        targetClientNum;

    zeqAIObservedTargetTier[clientNum] =
        targetTier;

    /*
     * El nuevo objetivo ya estaba transformado y supera
     * el tier actual del bot.
     */
    if ( targetTier > currentTier ) {
        zeqAIRivalTransformResponseReadyTime[clientNum] =
            level.time + transformResponseDelay;

        zeqAINextTransformDecisionTime[clientNum] =
            zeqAIRivalTransformResponseReadyTime[clientNum];

        zeqAIRivalTransformResponseUntil[clientNum] =
            level.time + transformResponseDelay + 4000;

        G_Printf(
            "ZEQ AI TRANSFORM: bot %d detecto que su nuevo rival esta en tier %d\n",
            clientNum,
            targetTier
        );
    }
}
/*
 * El objetivo actual cambió de tier.
 */
else if (
    targetTier
        != zeqAIObservedTargetTier[clientNum]
) {
    /*
     * Solamente reaccionar si el rival subió y ahora
     * se encuentra por encima del bot.
     */
    if (
        targetTier
            > zeqAIObservedTargetTier[clientNum]
        && targetTier > currentTier
    ) {
        zeqAIRivalTransformResponseReadyTime[clientNum] =
            level.time + transformResponseDelay;

        zeqAINextTransformDecisionTime[clientNum] =
            zeqAIRivalTransformResponseReadyTime[clientNum];

        zeqAIRivalTransformResponseUntil[clientNum] =
            level.time + transformResponseDelay + 4000;

        G_Printf(
            "ZEQ AI TRANSFORM: bot %d detecto que el rival subio al tier %d\n",
            clientNum,
            targetTier
        );
    }

    /*
     * También actualizar la memoria si el rival descendió
     * o perdió su transformación.
     */
    zeqAIObservedTargetTier[clientNum] =
        targetTier;
}

/*
 * Esta variable será verdadera durante cinco segundos después
 * de detectar la escalada.
 */
respondingToRivalTransformation =
    (
        zeqAIRivalTransformResponseUntil[clientNum]
            > level.time
        && zeqAIRivalTransformResponseReadyTime[clientNum]
            <= level.time
        && targetTier > currentTier
    );
/*
 * Si el motor ya está ejecutando una transformación,
 * suspender completamente el resto de la IA.
 */
if (
    bot->client->ps.timers[tmTransform] != 0
) {
    if (
        difficulty->level
            == ZEQ_AI_DIFFICULTY_ELITE
    ) {
        zeqAIPostTransformGuardUntil[clientNum] =
            level.time + 1400;
    }

    zeqAIBoostUntil[clientNum] = 0;

    cmd->forwardmove = 0;
    cmd->rightmove = 0;
    cmd->upmove = 0;

    cmd->buttons &= ~BUTTON_BOOST;
    cmd->buttons &= ~BUTTON_ATTACK;
    cmd->buttons &= ~BUTTON_ALT_ATTACK;
    cmd->buttons &= ~BUTTON_TELEPORT;

    return;
}

/*
 * Comprobar si terminó una transformación solicitada.
 */
if (
    zeqAITransformTargetTier[clientNum] >= 0
    && currentTier
        >= zeqAITransformTargetTier[clientNum]
) {
    G_Printf(
        "ZEQ AI TRANSFORM: bot %d alcanzo el tier %d\n",
        clientNum,
        currentTier
    );

    zeqAITransformTargetTier[clientNum] = -1;
    zeqAITransformPrepareUntil[clientNum] = 0;

    /*
     * transformation alto permite considerar el siguiente
     * tier más pronto.
     */
    transformCooldown =
        ZEQ_AI_CombatScaleTime(
            1.0f - personality->transformation,
            5000,
            12000
        );

    transformCooldown = (int)(
        (float)transformCooldown
        * difficulty->decisionTimeScale
    );

    zeqAINextTransformDecisionTime[clientNum] =
        level.time + transformCooldown;
}

/*
 * Considerar una nueva transformación.
 */
if (
    zeqAITransformTargetTier[clientNum] < 0
    && (
    zeqAINextTransformDecisionTime[clientNum]
        <= level.time
    || respondingToRivalTransformation
)
    && zeqAIEnergyState[clientNum]
        == ZEQ_AI_ENERGY_NORMAL
    && ZEQ_AI_CanTransformToNextTier( bot )
    && !( bot->client->ps.bitFlags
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
    transformRoll =
        (
            level.time / 101
            + clientNum * 43
        ) % 100;

    /*
     * Probabilidad base entre 15% y 75%.
     */
    transformChance =
        15
        + (int)(
            personality->transformation
            * 60.0f
        );

        /*
 * Un rival en un tier superior aumenta el deseo de responder.
 *
 * transformation 0.00 -> +10%
 * transformation 1.00 -> +30%
 */
if ( respondingToRivalTransformation ) {
    transformChance +=
        10
        + (int)(
            personality->transformation
            * 20.0f
        );
}

    /*
     * Recibir bastante daño aumenta el deseo
     * de transformarse.
     */
    if ( healthRatio < 0.70f ) {
        transformChance += 15;
    }

    /*
     * Si el rival tiene más poder actual, la transformación
     * se vuelve más urgente.
     */
    if (
        target->client->ps.powerLevel[plCurrent]
        > bot->client->ps.powerLevel[plCurrent]
    ) {
        transformChance += 15;
    }

    /*
     * La personalidad decide cuanto desea transformarse; la
     * dificultad determina la calidad de esa decision.
     */
    switch ( difficulty->level ) {
        case ZEQ_AI_DIFFICULTY_EASY:
            transformChance =
                ( transformChance * 55 ) / 100;

            if (
                respondingToRivalTransformation
                && transformChance > 55
            ) {
                transformChance = 55;
            }
            break;

        case ZEQ_AI_DIFFICULTY_HARD:
            transformChance += 12;

            if (
                respondingToRivalTransformation
                && transformChance < 82
            ) {
                transformChance = 82;
            }
            break;

        case ZEQ_AI_DIFFICULTY_ELITE:
            transformChance += 20;

            if (
                respondingToRivalTransformation
                && transformChance < 95
            ) {
                transformChance = 95;
            }
            break;

        case ZEQ_AI_DIFFICULTY_NORMAL:
        default:
            break;
    }

    /*
 * La escalada concede una sola decisión anticipada.
 *
 * Si rechaza transformarse, tendrá que esperar el tiempo
 * normal antes de reconsiderarlo. Esto evita que tire
 * la probabilidad cada frame hasta obtener éxito.
 */
if ( respondingToRivalTransformation ) {
    zeqAIRivalTransformResponseUntil[clientNum] = 0;
}

    if ( transformChance > 95 ) {
        transformChance = 95;
    }

    if ( transformRoll < transformChance ) {
        zeqAITransformTargetTier[clientNum] =
            currentTier + 1;

        /*
         * Los personajes que usan mucho las transformaciones
         * necesitan menos tiempo para tomar distancia.
         */
        transformPrepareDuration =
            ZEQ_AI_CombatScaleTime(
                1.0f
                    - personality->transformation,
                700,
                1600
            );

        transformPrepareDuration = (int)(
            (float)transformPrepareDuration
            * difficulty->decisionTimeScale
        );

        zeqAITransformPrepareUntil[clientNum] =
            level.time + transformPrepareDuration;

        if ( respondingToRivalTransformation ) {
    G_Printf(
        "ZEQ AI TRANSFORM: bot %d (%s) responde a la escalada y prepara el tier %d\n",
        clientNum,
        difficulty->displayName,
        currentTier + 1
    );
} else {
    G_Printf(
        "ZEQ AI TRANSFORM: bot %d prepara el tier %d\n",
        clientNum,
        currentTier + 1
    );
}
    } else {
        /*
         * Si rechaza la transformación, reaction determina
         * cuándo reconsiderará la decisión.
         */
        transformRetryDelay =
            ZEQ_AI_CombatScaleTime(
                1.0f - personality->reaction,
                1800,
                4200
            );

        transformRetryDelay = (int)(
            (float)transformRetryDelay
            * difficulty->decisionTimeScale
        );

        zeqAINextTransformDecisionTime[clientNum] =
            level.time + transformRetryDelay;
    }
}

/*
 * Ejecutar una transformación que ya fue decidida.
 */
if (
    zeqAITransformTargetTier[clientNum] >= 0
) {
    /*
     * Si perdió los requisitos antes de transformarse,
     * cancelar el intento.
     */
    if (bot->client->ps.powerLevel[plTierCharge] < 0 ||
        !ZEQ_AI_CanTransformToNextTier(bot)) {
        zeqAITransformTargetTier[clientNum] = -1;
        zeqAITransformPrepareUntil[clientNum] = 0;

        zeqAINextTransformDecisionTime[clientNum] =
            level.time + 2500;
    } else {
        /*
         * Apagar aura y cancelar acciones incompatibles.
         */
        zeqAIBoostUntil[clientNum] = 0;
        zeqAIKiAttackUntil[clientNum] = 0;
        zeqAIPowerAttackUntil[clientNum] = 0;
        zeqAITeleportUntil[clientNum] = 0;
        zeqAIDefenseUntil[clientNum] = 0;

        cmd->buttons &= ~BUTTON_BOOST;
        cmd->buttons &= ~BUTTON_ATTACK;
        cmd->buttons &= ~BUTTON_ALT_ATTACK;
        cmd->buttons &= ~BUTTON_TELEPORT;

        transformSafeDistance =
            260.0f
            + personality->retreat * 180.0f;

        if (
            difficulty->level
                == ZEQ_AI_DIFFICULTY_EASY
        ) {
            transformSafeDistance += 100.0f;
        } else if (
            difficulty->level
                == ZEQ_AI_DIFFICULTY_HARD
        ) {
            transformSafeDistance -= 40.0f;
        } else if (
            difficulty->level
                == ZEQ_AI_DIFFICULTY_ELITE
        ) {
            transformSafeDistance -= 70.0f;
        }

        /* Open space before committing. If cornered, return to combat
         * and reconsider later rather than transforming under pressure. */
        if (bot->client->ps.powerLevel[plTierCharge] <= 0 &&
            distanceSquared < transformSafeDistance * transformSafeDistance &&
            target->client->ps.timers[tmKnockback] < ASC_TIER_FIRST_CHECKPOINT_MS) {
            if (level.time >= zeqAITransformPrepareUntil[clientNum]) {
                zeqAITransformTargetTier[clientNum] = -1;
                zeqAINextTransformDecisionTime[clientNum] = level.time + 2500;
            }
            cmd->buttons = 0;
            cmd->forwardmove = -127;
            cmd->rightmove = 0;

            if (
                difficulty->level
                    == ZEQ_AI_DIFFICULTY_ELITE
            ) {
                cmd->buttons |= BUTTON_BLOCK;
            }

            if ( direction[2] > 80.0f ) {
                cmd->upmove = 127;
            } else if ( direction[2] < -80.0f ) {
                cmd->upmove = -127;
            } else {
                cmd->upmove = 0;
            }

            return;
        }

        ZEQ_AI_ChargeNextTier(&bot->client->ps,cmd);
        return;
    }
}
    /*
 * Comenzar una recuperación cuando el bot todavía estaba
 * combatiendo normalmente.
 *
 * Se prioriza la fatiga, porque cargar plCurrent mediante
 * usingAlter detiene la recuperación automática de plFatigue.
 */
if (
    zeqAIEnergyState[clientNum]
        == ZEQ_AI_ENERGY_NORMAL
    && zeqAIEnergyCombatOverrideUntil[clientNum]
        <= level.time
) {
    if (
        !conservingFatigue
        &&
        currentPowerRatio
        <= powerChargeStartRatio
    ) {
        zeqAIEnergyState[clientNum] =
            ZEQ_AI_ENERGY_CHARGE_POWER;

        G_Printf(
            "ZEQ AI ENERGY: bot %d se retira para cargar poder\n",
            clientNum
        );
    }
}

/*
 * Mientras carga poder, si la fatiga cae demasiado,
 * detener la carga y descansar primero.
 */
if (
    zeqAIEnergyState[clientNum]
        == ZEQ_AI_ENERGY_CHARGE_POWER
    && fatigueRatio
        <= fatigueRecoveryStartRatio
) {
    zeqAIEnergyState[clientNum] =
        ZEQ_AI_ENERGY_NORMAL;

    G_Printf(
        "ZEQ AI ENERGY: bot %d interrumpe la carga y combate defensivamente\n",
        clientNum
    );
}

/*
 * Poder suficiente: volver al combate.
 */
if (
    zeqAIEnergyState[clientNum]
        == ZEQ_AI_ENERGY_CHARGE_POWER
    && currentPowerRatio
        >= powerChargeStopRatio
) {
    zeqAIEnergyState[clientNum] =
        ZEQ_AI_ENERGY_NORMAL;

    G_Printf(
        "ZEQ AI ENERGY: bot %d termino de cargar y vuelve al combate\n",
        clientNum
    );
}

/*
 * Mientras administra energía, suspender temporalmente
 * las demás acciones de combate.
 */
if (
    zeqAIEnergyState[clientNum]
        != ZEQ_AI_ENERGY_NORMAL
) {
    /*
     * Apagar el aura y cancelar acciones incompatibles.
     */
    zeqAIBoostUntil[clientNum] = 0;
    zeqAIKiAttackUntil[clientNum] = 0;
    zeqAIPowerAttackUntil[clientNum] = 0;
    zeqAITeleportUntil[clientNum] = 0;
    zeqAIDefenseUntil[clientNum] = 0;

    cmd->buttons &= ~BUTTON_BOOST;
    cmd->buttons &= ~BUTTON_ATTACK;
    cmd->buttons &= ~BUTTON_ALT_ATTACK;
    cmd->buttons &= ~BUTTON_TELEPORT;

    /*
     * Conseguir una distancia segura antes de detenerse.
     */
    if (
        distanceSquared
        < (
            energySafeDistance
            * energySafeDistance
        )
    ) {
        cmd->forwardmove = -127;
        cmd->rightmove = 0;

        /*
         * Mantener una diferencia vertical razonable
         * mientras se retira.
         */
        if ( direction[2] > 80.0f ) {
            cmd->upmove = 127;
        } else if ( direction[2] < -80.0f ) {
            cmd->upmove = -127;
        } else {
            cmd->upmove = 0;
        }

        return;
    }

    /*
     * Ya consiguió espacio.
     */
    cmd->forwardmove = 0;
    cmd->rightmove = 0;
    cmd->upmove = 0;

    /*
     * Cargar plCurrent.
     *
     * En r1536 es obligatorio usar simultáneamente:
     *
     * BUTTON_POWERLEVEL + rightmove positivo.
     */
    if (
        zeqAIEnergyState[clientNum]
            == ZEQ_AI_ENERGY_CHARGE_POWER
    ) {
        cmd->rightmove = 127;
        cmd->buttons |= BUTTON_POWERLEVEL;
        return;
    }
}

    /*
 * ============================================================
 * AURA / BOOST
 *
 * Se combina aggression y kiUsage:
 *
 * - aggression alta favorece el aura en combate melee;
 * - kiUsage alto favorece el aura para cargar poderes.
 * ============================================================
 */

boostPreference =
    personality->aggression
        > personality->kiUsage
    ? personality->aggression
    : personality->kiUsage;

/*
 * Duración aproximada del aura:
 *
 * preferencia 0.00 -> 1200 ms
 * preferencia 1.00 -> 3200 ms
 */
boostDuration =
    ZEQ_AI_CombatScaleTime(
        boostPreference,
        1200,
        3200
    );

/*
 * Descanso entre usos:
 *
 * preferencia alta -> descanso corto
 * preferencia baja -> descanso largo
 */
boostCooldown =
    ZEQ_AI_CombatScaleTime(
        1.0f - boostPreference,
        2200,
        5200
    );

switch ( difficulty->level ) {
    case ZEQ_AI_DIFFICULTY_EASY:
        /* Mantiene el aura demasiado y vuelve a encenderla pronto. */
        boostDuration =
            ( boostDuration * 130 ) / 100;
        boostCooldown =
            ( boostCooldown * 60 ) / 100;
        break;

    case ZEQ_AI_DIFFICULTY_HARD:
        boostDuration =
            ( boostDuration * 110 ) / 100;
        boostCooldown =
            ( boostCooldown * 90 ) / 100;
        break;

    case ZEQ_AI_DIFFICULTY_ELITE:
        boostDuration =
            ( boostDuration * 115 ) / 100;
        boostCooldown =
            ( boostCooldown * 80 ) / 100;
        break;

    case ZEQ_AI_DIFFICULTY_NORMAL:
    default:
        break;
}

/*
 * Comenzar una nueva ráfaga de aura cuando:
 *
 * - terminó el descanso;
 * - el personaje puede usar boost;
 * - conserva más del 25% de fatiga;
 * - no está incapacitado.
 */
if (
    zeqAIBoostUntil[clientNum] <= level.time
    && zeqAINextBoostTime[clientNum]
        <= level.time
    && (
        bot->client->ps.states
        & canBoost
    )
    && bot->client->ps.powerLevel[plFatigue]
        > (
            bot->client->ps.powerLevel[plMaximum]
            * boostMinimumFatigueRatio
        )
    && !( bot->client->ps.bitFlags
        & (
            isDead
            | isUnconcious
            | isCrashed
            | isStruggling
        )
    )
) {
    zeqAIBoostUntil[clientNum] =
        level.time + boostDuration;

    zeqAINextBoostTime[clientNum] =
        zeqAIBoostUntil[clientNum]
        + boostCooldown;

    G_Printf(
        "ZEQ AI AURA: bot %d activa su aura durante %d ms\n",
        clientNum,
        boostDuration
    );
}

/*
 * Mantener pulsado BUTTON_BOOST durante toda la ráfaga.
 */
if (
    zeqAIBoostUntil[clientNum] > level.time
    && (
        bot->client->ps.states
        & canBoost
    )
    && bot->client->ps.powerLevel[plFatigue]
        > (
            bot->client->ps.powerLevel[plMaximum]
            * boostMinimumFatigueRatio
        )
) {
    cmd->buttons |= BUTTON_BOOST;
} else {
    /*
     * Al dejar de enviar BUTTON_BOOST, PM_CheckBoost()
     * desactiva automáticamente el aura.
     */
    zeqAIBoostUntil[clientNum] = 0;
}

    ZEQ_AI_MemoryUpdateBlocking(
            bot,
            target,
            targetBlocking
    );

    targetBlockingDuration =
        ZEQ_AI_MemoryBlockingDuration(
            bot,
            target
        );
            

/*
 * Primera observación del objetivo.
 */
if (
    !zeqAITargetBlockingKnown[clientNum]
) {
    zeqAITargetBlockingKnown[clientNum] =
        qtrue;

    zeqAITargetBlocking[clientNum] =
        targetBlocking;

    /*
     * Solo informar inicialmente si ya estaba bloqueando.
     */
    if ( targetBlocking ) {
        G_Printf(
            "ZEQ AI: bot %d detecto que el objetivo %d esta bloqueando\n",
            clientNum,
            (int)( target - g_entities )
        );
    }
}
/*
 * Informar únicamente cuando cambia el estado.
 */
else if (
    zeqAITargetBlocking[clientNum]
    != targetBlocking
) {
    zeqAITargetBlocking[clientNum] =
        targetBlocking;

    if ( targetBlocking ) {
        G_Printf(
            "ZEQ AI: bot %d detecto que el objetivo %d esta bloqueando\n",
            clientNum,
            (int)( target - g_entities )
        );
    } else {
        G_Printf(
            "ZEQ AI: bot %d detecto que el objetivo %d dejo de bloquear\n",
            clientNum,
            (int)( target - g_entities )
        );
    }
}

/*
 * ============================================================
 * PERSECUCIÓN OFENSIVA DESPUÉS DE UN LANZAMIENTO
 * ============================================================
 */
targetKnockbackTime =
    target->client->ps.timers[tmKnockback];

/* Observe actual shared-engine hits, not merely an attempted combo input. */
if ( zeqAIComboObservedTarget[clientNum] != targetClientNum ) {
    zeqAIComboObservedTarget[clientNum] = targetClientNum;
    zeqAIComboObservedKnockback[clientNum] = 0;
    zeqAIComboObservedDirection[clientNum] = 0;
    zeqAIComboObservedCrash[clientNum] = qfalse;
    zeqAIComboDownUntil[clientNum] = 0;
}
/* A real downward throw qualifies regardless of combo/teleport history.
 * Also catch an impact occurring between two AI observations. */
if ( target->client->ps.knockBackDirection == 2
    && target->client->ps.persistant[PERS_ATTACKER] == clientNum
    && ( ( targetKnockbackTime > 0
            && ( targetKnockbackTime > zeqAIComboObservedKnockback[clientNum] + 50
                || zeqAIComboObservedDirection[clientNum] != 2 ) )
        || ( ( target->client->ps.bitFlags & isCrashed )
            && !zeqAIComboObservedCrash[clientNum] ) ) ) {
    zeqAIComboDownTarget[clientNum] = targetClientNum;
    zeqAIComboDownUntil[clientNum] = level.time + 5000;
    zeqAIPowerThrowDown[clientNum] = qfalse;
    zeqAIOffensiveChaseTarget[clientNum] = -1;
    zeqAIOffensiveChaseUntil[clientNum] = 0;
    zeqAIOffensiveStrikeUntil[clientNum] = 0;
    zeqAIOffensiveCaptureComboUntil[clientNum] = 0;
    zeqAIOffensiveChaseUsesZanzoken[clientNum] = qfalse;
}
zeqAIComboObservedKnockback[clientNum] = targetKnockbackTime;
zeqAIComboObservedDirection[clientNum] = target->client->ps.knockBackDirection;
zeqAIComboObservedCrash[clientNum] =
    ( target->client->ps.bitFlags & isCrashed ) ? qtrue : qfalse;

/* Continue a selected finisher before throw pursuit can overwrite its input. */
if ( zeqAIBeamMode[clientNum] == ZEQ_AI_BEAM_MODE_FINISHER ) {
    if ( zeqAIBeamTarget[clientNum] == targetClientNum
        && ZEQ_AI_RunBeamSequence( bot, target, cmd ) ) return;
    ZEQ_AI_BeamResetSequence( clientNum );
}

/*
 * Una secuencia energética ya comprometida tiene prioridad sobre la
 * persecución automática del lanzamiento. Sin esto, el frame siguiente
 * volvía a activar Zanzoken + W y dejaba de mantener el beam elegido.
 */
if (
    !conservingFatigue
    &&
    zeqAIBeamMode[clientNum]
        == ZEQ_AI_BEAM_MODE_COMBAT_INITIATOR
    && zeqAIBeamTarget[clientNum]
        == targetClientNum
    && ZEQ_AI_RunNaturalPowerStruggle(
        bot,
        target,
        cmd,
        distanceSquared,
        targetAttacking,
        targetBlocking,
        personality
    )
) {
    zeqAIKiAttackUntil[clientNum] = 0;
    return;
}

/* Una reserva crítica cancela una persecución costosa pendiente. El bot sigue
 * combatiendo, pero no intenta pagar Zanzoken o boost sin energía suficiente. */
if ( conservingFatigue
    && zeqAIOffensiveChaseTarget[clientNum] == targetClientNum ) {
    zeqAIOffensiveChaseTarget[clientNum] = -1;
    zeqAIOffensiveChaseUntil[clientNum] = 0;
    zeqAIOffensiveStrikeUntil[clientNum] = 0;
    zeqAIOffensiveCaptureComboUntil[clientNum] = 0;
    zeqAIOffensiveChaseUsesZanzoken[clientNum] = qfalse;
}

/*
 * Cubrir el primer intervalo utilizable tras transformarse. Se envía
 * CTRL incluso si usingAlter tarda en desaparecer algunos frames; el
 * motor lo aplicará en cuanto vuelva a permitir el bloqueo.
 */
if (
    difficulty->level == ZEQ_AI_DIFFICULTY_ELITE
    && zeqAIPostTransformGuardUntil[clientNum]
        > level.time
) {
    cmd->forwardmove = 0;
    cmd->rightmove = 0;
    cmd->upmove = 0;
    cmd->buttons &=
        ~(
            BUTTON_ATTACK
            | BUTTON_ALT_ATTACK
            | BUTTON_TELEPORT
            | BUTTON_POWERLEVEL
            | BUTTON_BOOST
        );
    cmd->buttons |= BUTTON_BLOCK;
    return;
}

/*
 * El lanzamiento terminó o el rival comenzó su recuperación.
 */
if (
    targetKnockbackTime <= 0
    && zeqAIOffensiveCaptureComboUntil[clientNum]
        <= level.time
    && zeqAIOffensiveChaseTarget[clientNum]
        == targetClientNum
) {
    zeqAIOffensiveChaseTarget[clientNum] = -1;
    zeqAIOffensiveChaseUntil[clientNum] = 0;
    zeqAIOffensiveStrikeUntil[clientNum] = 0;

    zeqAIOffensiveChaseUsesZanzoken[clientNum] =
        qfalse;

    zeqAIOffensiveCaptureComboUntil[clientNum] = 0;
}

/*
 * Hard y Elite pueden convertir un lanzamiento largo o crash en remate.
 * El selector descarta beams cuya carga/vuelo no caben en una ventana
 * conservadora de recuperacion. Sin tecnica viable conserva el combo.
 */
if (
    ( difficulty->level == ZEQ_AI_DIFFICULTY_ELITE
        || difficulty->level == ZEQ_AI_DIFFICULTY_HARD )
    && zeqAIComboDownTarget[clientNum] == targetClientNum
    && zeqAIComboDownUntil[clientNum] > level.time
    && ( target->client->ps.bitFlags & isCrashed )
    && ZEQ_AI_DownVictimOnFloor( target )
    && distanceSquared > ( 64.0f * 64.0f )
    && distanceSquared < ( 1600.0f * 1600.0f )
    && currentPowerRatio >= 0.25f
    && fatigueRatio >= 0.25f
    && bot->client->ps.weaponstate == WEAPON_READY
    && zeqAIBeamMode[clientNum] == ZEQ_AI_BEAM_MODE_NONE
    && zeqAINextEliteKnockbackBeamTime[clientNum]
        <= level.time
    && !( target->client->ps.bitFlags
        & ( isUnconcious | isDead ) )
) {
    eliteFinisherRoll =
        (
            level.time / 53
            + clientNum * 149
            + targetClientNum * 83
        ) % 100;

    /* Retry later as the target lands, not on every frame. Failed feasibility
     * must not consume the long successful-finisher cooldown. */
    zeqAINextEliteKnockbackBeamTime[clientNum] =
        level.time + 450;

    if (
        eliteFinisherRoll < ( difficulty->level == ZEQ_AI_DIFFICULTY_ELITE ? 80 : 50 )
        && ZEQ_AI_FindTimedFinisher(
            bot,
            target,
            &selectedFinisherSkill,
            &selectedFinisherAlt,
            &selectedFinisherCharge
        )
    ) {
        zeqAINextEliteKnockbackBeamTime[clientNum] = level.time + 4000;
        zeqAIComboDownUntil[clientNum] = 0;
        zeqAIOffensiveChaseTarget[clientNum] = -1;
        zeqAIOffensiveChaseUntil[clientNum] = 0;
        zeqAIOffensiveStrikeUntil[clientNum] = 0;
        zeqAIOffensiveChaseUsesZanzoken[clientNum] =
            qfalse;

        ZEQ_AI_BeamBegin(
            clientNum,
            targetClientNum,
            ZEQ_AI_BEAM_MODE_FINISHER,
            ZEQ_AI_BEAM_STATE_SELECT,
            selectedFinisherSkill,
            selectedFinisherAlt,
            7500,
            selectedFinisherCharge
        );

        G_Printf(
            "ZEQ AI FINISHER: bot %d remata con poder %d %s\n",
            clientNum,
            selectedFinisherSkill,
            selectedFinisherAlt
                ? "secundario"
                : "primario"
        );

        if (
            ZEQ_AI_RunBeamSequence(
                bot,
                target,
                cmd
            )
        ) {
            return;
        }

        ZEQ_AI_BeamResetSequence( clientNum );
    }
}

/*
 * Wait for the confirmed downward hit to reach the ground before shooting.
 */
if ( zeqAIComboDownTarget[clientNum] == targetClientNum
    && zeqAIComboDownUntil[clientNum] > level.time
    && ( targetKnockbackTime > 0 || ( target->client->ps.bitFlags & isCrashed ) ) ) {
    cmd->buttons &= ~( BUTTON_ATTACK | BUTTON_ALT_ATTACK | BUTTON_TELEPORT );
    cmd->buttons |= BUTTON_BLOCK;
    cmd->forwardmove = distanceSquared < 100.0f * 100.0f ? -127 : 0;
    cmd->rightmove = 0;
    cmd->upmove = 0;
    return;
}

/*
 * Ejecutar la persecución mientras el rival sigue lanzado.
 */
if (
    ( targetKnockbackTime > 0
        || zeqAIOffensiveCaptureComboUntil[clientNum]
            > level.time )
    && zeqAIOffensiveChaseTarget[clientNum]
        == targetClientNum
) {
    /*
     * Fase final: Zanzoken ya fue liberado y ahora W
     * intenta conectar el golpe de continuación.
     */
    if (
        zeqAIOffensiveStrikeUntil[clientNum]
        > level.time
    ) {
        cmd->forwardmove = 127;

        if ( direction[2] > 55.0f ) {
            cmd->upmove = 127;
        } else if ( direction[2] < -55.0f ) {
            cmd->upmove = -127;
        }

        zeqAICombatState[clientNum] =
            ZEQ_AI_COMBAT_ATTACK;

        zeqAICombatStateUntil[clientNum] =
            zeqAIOffensiveStrikeUntil[clientNum];

        return;
    }

    /*
 * El golpe cargado congela al atacante durante aproximadamente
 * un segundo. Mientras dure ese congelamiento, el objetivo todavía
 * está separándose y no debemos cancelar la persecución por estar
 * aparentemente cerca.
 *
 * También dejamos todos los botones liberados para preparar
 * correctamente la pulsación posterior de Zanzoken.
 */
if (
    bot->client->ps.timers[tmFreeze] > 0
) {
    cmd->forwardmove = 0;
    cmd->rightmove = 0;
    cmd->upmove = 0;

    cmd->buttons &= ~BUTTON_TELEPORT;

    return;
}

    /*
     * Perseguir hasta acercarse o hasta agotar
     * el tiempo máximo de persecución.
     */
    if (
        distanceSquared > ( 150.0f * 150.0f )
        && zeqAIOffensiveChaseUntil[clientNum]
            > level.time
    ) {
        cmd->forwardmove = 127;

        if ( direction[2] > 55.0f ) {
            cmd->upmove = 127;
        } else if ( direction[2] < -55.0f ) {
            cmd->upmove = -127;
        }

        if (
    zeqAIOffensiveChaseUsesZanzoken[
        clientNum
    ]
    && (
        bot->client->ps.states
        & canZanzoken
    )
    && bot->client->ps.powerLevel[
        plFatigue
    ] > 1
) {
    /*
     * FASE 1:
     *
     * Esperar a que termine el congelamiento obligatorio
     * producido por el golpe cargado.
     */
    

    /*
     * FASE 2:
     *
     * Zanzoken necesita que tmZanzoken tenga el valor -1.
     * Si todavía vale 0, enviar un frame sin el botón para
     * que PM_CheckZanzoken lo rearme.
     */
    if (
        !( bot->client->ps.bitFlags
            & usingZanzoken )
        && bot->client->ps.timers[
            tmZanzoken
        ] >= 0
    ) {
        cmd->forwardmove = 0;
        cmd->rightmove = 0;
        cmd->upmove = 0;

        /*
         * No pulsar BUTTON_TELEPORT durante este frame.
         */
        return;
    }

    /*
     * FASE 3:
     *
     * Zanzoken todavía no está activo, pero ya está rearmado.
     * Pulsar Z + W para sembrar desde el primer frame la velocidad hacia
     * el rival lanzado.
     */
    if (
        !( bot->client->ps.bitFlags
            & usingZanzoken )
    ) {
        cmd->forwardmove = 127;
        cmd->rightmove = 0;
        cmd->upmove = 0;

        cmd->buttons |= BUTTON_TELEPORT;

        return;
    }

    /*
     * FASE 4:
     *
     * El motor confirmó usingZanzoken.
     * Ahora sí mantener Z + W simultáneamente.
     *
     * cmd->forwardmove ya contiene 127 porque fue asignado
     * al comienzo de la fase de persecución.
     */
    cmd->buttons |= BUTTON_TELEPORT;
}

        return;
    }

    /*
     * Está suficientemente cerca o terminó el tiempo:
     * liberar Zanzoken y pasar al golpe con W.
     */
    zeqAIOffensiveChaseUntil[clientNum] = 0;

    zeqAIOffensiveChaseUsesZanzoken[clientNum] =
        qfalse;

    switch ( difficulty->level ) {
        case ZEQ_AI_DIFFICULTY_EASY:
            offensiveStrikeDuration = 380;
            break;

        case ZEQ_AI_DIFFICULTY_HARD:
            offensiveStrikeDuration = 760;
            break;

        case ZEQ_AI_DIFFICULTY_ELITE:
            offensiveStrikeDuration = 900;
            break;

        case ZEQ_AI_DIFFICULTY_NORMAL:
        default:
            offensiveStrikeDuration = 650;
            break;
    }

    zeqAIOffensiveStrikeUntil[clientNum] =
        level.time + offensiveStrikeDuration;

    if ( zeqAIOffensiveCaptureComboUntil[clientNum] > level.time ) {
        zeqAIOffensiveCaptureComboUntil[clientNum] =
            zeqAIOffensiveStrikeUntil[clientNum];
    }

    cmd->forwardmove = 127;

    if ( direction[2] > 55.0f ) {
        cmd->upmove = 127;
    } else if ( direction[2] < -55.0f ) {
        cmd->upmove = -127;
    }

    G_Printf(
        "ZEQ AI COMBO: bot %d (%s) intenta continuar el lanzamiento con W\n",
        clientNum,
        difficulty->displayName
    );

    return;
}

/*
 * ============================================================
 * BEAMS Y CHOQUES DE PODER ESPONTÁNEOS
 *
 * Esta decisión tiene prioridad sobre la ráfaga básica de Ki,
 * pero se evalúa después de transformaciones, recuperación de
 * energía y persecuciones de lanzamiento ya comprometidas.
 * ============================================================
 */
if ( ZEQ_AI_DefendVisibleCharge( bot, target, cmd, clientNum,
        distanceSquared, difficulty, effectiveReaction, effectiveDefense ) ) {
    zeqAIKiAttackUntil[clientNum] = 0;
    return;
}

if (
    !conservingFatigue
    &&
    ZEQ_AI_RunNaturalPowerStruggle(
        bot,
        target,
        cmd,
        distanceSquared,
        targetAttacking,
        targetBlocking,
        personality
    )
) {
    zeqAIKiAttackUntil[clientNum] = 0;
    return;
}

/* Choose across the current tier's primary and alternate moves. */
if (!conservingFatigue && distanceSquared > 275.0f * 275.0f
    && distanceSquared < 2800.0f * 2800.0f
    && zeqAINextKiAttackDecisionTime[clientNum] <= level.time
    && bot->client->ps.weaponstate == WEAPON_READY
    && bot->client->ps.powerLevel[plMaximum] > 0
    && bot->client->ps.powerLevel[plCurrent] > bot->client->ps.powerLevel[plMaximum] * minimumKiAttackPowerRatio
    && !(bot->client->ps.bitFlags & (usingMelee | usingZanzoken | usingSoar | isPreparing | isTransforming))) {
    qboolean opening = targetVulnerable || targetFleeing || targetKnockbackTime > 0
        || target->client->ps.lockedTarget != clientNum + 1;
    float chance = personality->kiUsage + (opening ? 0.25f : 0.0f);
    if (difficulty->level == ZEQ_AI_DIFFICULTY_EASY) {
        chance *= 0.48f;
        zeqAINextKiAttackDecisionTime[clientNum] = level.time + 1450;
    } else zeqAINextKiAttackDecisionTime[clientNum] = level.time + 700;
    if (random() < Com_Clamp(0.08f, 0.90f, chance)) {
        zeqAIPowerPlan_t *plan = ZEQ_AI_PowerPlan(bot);
        int windup = ZEQ_AI_PowerSelect(bot, target, sqrt(distanceSquared), opening,
            targetAttacking && !opening, targetBlocking, plan);
        if (windup >= 0) {
            plan->target = target->s.number;
            plan->direction = 0;
            plan->consideredAmbush = qfalse;
            zeqAIKiAttackUntil[clientNum] = level.time + windup + 1300;
            zeqAINextKiAttackDecisionTime[clientNum] = level.time + windup
                + ZEQ_AI_CombatScaleTime(1.0f - personality->kiUsage, 1500, 3600)
                + (difficulty->level == ZEQ_AI_DIFFICULTY_EASY ? 1200 : 0);
            ZEQ_AI_DrivePower(bot, target, cmd, clientNum, sqrt(distanceSquared), qfalse, 0);
            return;
        }
    }
}

/*
 * ============================================================
 * RECUPERACIÓN DE DISTANCIA
 *
 * Un objetivo fijado puede continuar siendo válido aunque esté
 * muy lejos. En ese caso, suspender combate y volver a acercarse.
 * ============================================================
 */
if (
    targetKnockbackTime <= 0
    && distanceSquared > ( 180.0f * 180.0f )
) {
    /*
     * Cancelar acciones que podrían hacer que siga esperando
     * o retrocediendo a demasiada distancia.
     */
    zeqAIDefenseUntil[clientNum] = 0;
    zeqAITeleportUntil[clientNum] = 0;
    zeqAIGuardAttackUntil[clientNum] = 0;
    zeqAIPowerAttackUntil[clientNum] = 0;

    zeqAIGuardState[clientNum] =
        ZEQ_AI_GUARD_NONE;

    zeqAIGuardStateUntil[clientNum] = 0;

    zeqAISustainedGuardRetreatUntil[
        clientNum
    ] = 0;

    /*
     * Volver al ataque para evitar que conserve
     * un estado RETREAT antiguo.
     */
    zeqAICombatState[clientNum] =
        ZEQ_AI_COMBAT_ATTACK;

    zeqAICombatStateUntil[clientNum] =
        level.time + 300;

    cmd->forwardmove = 127;

    /*
     * Acercarse también verticalmente.
     */
    if ( direction[2] > 60.0f ) {
        cmd->upmove = 127;
    } else if ( direction[2] < -60.0f ) {
        cmd->upmove = -127;
    }

    return;
}

/*
 * Antes de aplicar la defensa genérica, Elite interpreta el estado
 * melee exacto del rival y responde con el vértice correcto del
 * triángulo: izquierdo contra W, derecho contra izquierdo y W contra
 * la apertura posterior al derecho.
 */
if (
    (!targetAttacking || defenseReactionReady)
    && ZEQ_AI_RunEliteMeleeTriangle(
        bot,
        target,
        cmd,
        direction,
        distanceSquared,
        difficulty,
        clientNum
    )
) {
    zeqAIDefenseUntil[clientNum] = 0;
    zeqAITeleportUntil[clientNum] = 0;
    return;
}

/*
 * Hard y Elite no permanecen cubiertos después de defender una
 * secuencia completa. Avanzan durante una ventana corta; el resto
 * del sistema todavía puede convertirla en patada cargada.
 */
if (
    !targetAttacking
    && zeqAICounterAttackUntil[clientNum]
        > level.time
) {
    zeqAICombatState[clientNum] =
        ZEQ_AI_COMBAT_ATTACK;

    zeqAICombatStateUntil[clientNum] =
        zeqAICounterAttackUntil[clientNum];

    cmd->forwardmove = 127;

    if ( direction[2] > 60.0f ) {
        cmd->upmove = 127;
    } else if ( direction[2] < -60.0f ) {
        cmd->upmove = -127;
    }
}

/*
 * ============================================================
 * ZANZOKEN DEFENSIVO
 *
 * teleportChance decide la probabilidad de evadir un ataque
 * cercano mediante Zanzoken.
 * ============================================================
 */

/*
 * Mantener pulsado el botón mientras dura el Zanzoken.
 * r1536 necesita mantener BUTTON_TELEPORT durante varios frames.
 */
if (
    zeqAITeleportUntil[clientNum]
    > level.time
) {
    if (
        ( bot->client->ps.states & canZanzoken )
        && bot->client->ps.powerLevel[plFatigue] > 1
    ) {
        cmd->forwardmove = 0;

        cmd->rightmove =
            zeqAITeleportDirection[clientNum] > 0
            ? 127
            : -127;

        if ( direction[2] > 70.0f ) {
            cmd->upmove = 127;
        } else if ( direction[2] < -70.0f ) {
            cmd->upmove = -127;
        }

        cmd->buttons |= BUTTON_TELEPORT;
        return;
    }

    /*
     * El personaje no puede continuar el Zanzoken.
     */
    zeqAITeleportUntil[clientNum] = 0;
}

/*
 * Considerarlo solamente ante ataques cercanos.
 */
if (
    defenseReactionReady
    && !zeqAIDefendedCurrentAttack[clientNum]
    && distanceSquared < ASC_DOWN_APPROACH_RANGE * ASC_DOWN_APPROACH_RANGE
    && zeqAINextTeleportDecisionTime[clientNum] <= level.time
    && fatigueRatio >= teleportMinimumFatigueRatio
    && ZEQ_AI_CanSpendDefensiveZ(bot, qfalse)
    && ZEQ_AI_HeavyStrikeThreat(bot, target)
) {
    teleportRoll =
        (
            level.time / 41
            + clientNum * 59
        ) % 100;

    /*
     * reaction alta permite volver a evaluar el peligro antes.
     */
    teleportRetryDelay =
        ZEQ_AI_CombatScaleTime(
            1.0f - effectiveReaction,
            700,
            1600
        );

    teleportRetryDelay = (int)(
        (float)teleportRetryDelay
        * difficulty->decisionTimeScale
    );

    if (
        teleportRoll
        < (int)(
            effectiveTeleportChance
            * 100.0f
        )
    ) {
        /*
         * Mantener el botón entre 240 y 360 ms.
         */
        teleportDuration =
            240
            + (
                (
                    level.time
                    + clientNum * 83
                ) % 121
            );

        zeqAITeleportDirection[clientNum] =
            (
                (
                    level.time / 97
                    + clientNum
                ) % 2
            )
            ? 1
            : -1;

        zeqAITeleportUntil[clientNum] =
            level.time + teleportDuration;

        zeqAIDefendedCurrentAttack[clientNum] =
            qtrue;


        ZEQ_AI_MarkDefensiveZ(bot);

        /*
         * Interrumpir defensa y rompeguardia pendientes.
         */
        zeqAIDefenseUntil[clientNum] = 0;
        zeqAIGuardAttackUntil[clientNum] = 0;

        cmd->forwardmove = 0;

        cmd->rightmove =
            zeqAITeleportDirection[clientNum] > 0
            ? 127
            : -127;

        cmd->buttons |= BUTTON_TELEPORT;

        G_Printf(
            "ZEQ AI MOBILITY: bot %d usa Zanzoken defensivo\n",
            clientNum
        );

        return;
    }

    /*
     * Falló la tirada. No volver a comprobar en cada frame.
     */
    zeqAINextTeleportDecisionTime[clientNum] =
        level.time + teleportRetryDelay;
}

/*
 * ============================================================
 * DEFENSA REACTIVA
 * ============================================================
 */

/*
 * Mantener una defensa que ya fue iniciada.
 */
if (
    zeqAIDefenseUntil[clientNum]
    > level.time
    && difficulty->level
        != ZEQ_AI_DIFFICULTY_ELITE
) {
    cmd->forwardmove = 0;
    cmd->rightmove = 0;
    cmd->buttons |= BUTTON_BLOCK;

    /*
     * No ejecutar ataque ni reacción contra guardia
     * durante este frame.
     */
    return;
}

/*
 * Evaluar una nueva defensa cuando el rival ataca.
 */
if (
    difficulty->level
        != ZEQ_AI_DIFFICULTY_ELITE
    && targetAttacking
    && defenseReactionReady
    && zeqAINextDefenseDecisionTime[clientNum]
        <= level.time
) {
    /*
     * Tirada determinista entre 0 y 99.
     */
    defenseRoll =
        (
            level.time / 37
            + clientNum * 43
        ) % 100;

    mistakeRoll =
        (
            level.time / 113
            + clientNum * 61
        ) % 100;

    /*
     * defense 0.80 equivale aproximadamente
     * a una probabilidad del 80%.
     */
    if (
        defenseRoll
        < (int)( effectiveDefense * 100.0f )
        && mistakeRoll
            >= (int)( difficulty->mistakeChance * 100.0f )
    ) {
        /*
         * Una defensa alta también mantiene el bloqueo
         * durante algo más de tiempo.
         */
        defenseDuration =
            ZEQ_AI_CombatScaleTime(
                effectiveDefense,
                300,
                850
            );

        zeqAIDefenseUntil[clientNum] =
            level.time + defenseDuration;

        zeqAIDefendedCurrentAttack[clientNum] =
            qtrue;

        cmd->forwardmove = 0;
        cmd->rightmove = 0;
        cmd->buttons |= BUTTON_BLOCK;

        /*
         * Evitar volver a decidir inmediatamente.
         */
        zeqAINextDefenseDecisionTime[clientNum] =
            level.time
            + defenseDuration
            + (int)(
                200.0f
                * difficulty->decisionTimeScale
            );

        return;
    }

    /*
     * Si decide no bloquear, reaction controla
     * cuándo volverá a evaluar el peligro.
     *
     * Reacción alta produce un intervalo menor.
     */
    defenseDecisionDelay =
        ZEQ_AI_CombatScaleTime(
            1.0f - effectiveReaction,
            120,
            450
        );

    defenseDecisionDelay =
        (int)(
            (float)defenseDecisionDelay
            * difficulty->decisionTimeScale
        );

    zeqAINextDefenseDecisionTime[clientNum] =
        level.time + defenseDecisionDelay;
}

    /*
 * ============================================================
 * REACCIÓN CONTRA BLOQUEO
 *
 * Este bloque debe estar fuera de la condición que imprime
 * los mensajes. Así se ejecuta durante todos los frames en
 * los que el objetivo mantiene la guardia.
 * ============================================================
 */
if ( targetBlocking ) {
    /*
 * Continuar una retirada táctica que ya comenzó.
 */
    if (
    zeqAISustainedGuardRetreatUntil[clientNum]
    > level.time
) {
    if (
        distanceSquared
        < ( 150.0f * 150.0f )
    ) {
        cmd->forwardmove = -127;
    } else {
        cmd->forwardmove = 0;
    }

    zeqAIGuardAttackUntil[clientNum] = 0;
    return;
}

    /*
    * Los perfiles de presión alta no atacarán eternamente
    * una misma guardia.
    */
    sustainedGuardLimit =
        ZEQ_AI_CombatScaleTime(
            personality->pressure,
            3500,
            7000
        );

    if (
        difficulty->level
            != ZEQ_AI_DIFFICULTY_EASY
        && difficulty->level
            != ZEQ_AI_DIFFICULTY_ELITE
        &&
        personality->pressure >= 0.75f
        && targetBlockingDuration
            >= sustainedGuardLimit
        && zeqAISustainedGuardCooldownUntil[
            clientNum
        ] <= level.time
    ) {
        /*
        * La retirada debe durar suficiente para que termine
        * la animación melee actual y el desplazamiento sea visible.
        */
        sustainedRetreatDuration =
            ZEQ_AI_CombatScaleTime(
                personality->retreat,
                1400,
                2400
            );
        G_Printf(
        "ZEQ AI MEMORY: bot %d abandona guardia tras %d ms; retirada %d ms\n",
        clientNum,
        targetBlockingDuration,
        sustainedRetreatDuration
    );

    zeqAIGuardAttackUntil[clientNum] = 0;

    zeqAISustainedGuardRetreatUntil[
        clientNum
    ] =
        level.time
        + sustainedRetreatDuration;

    /*
     * Evitar repetir inmediatamente esta decisión.
     */
    zeqAISustainedGuardCooldownUntil[
        clientNum
    ] =
        level.time
        + sustainedGuardLimit;

    cmd->forwardmove = -127;
    return;
}

/* Con fatiga crítica el bot no abandona la pelea. Uno de los dos rivales toma
 * la iniciativa por turnos mientras el otro bloquea o gana distancia corta;
 * así dos bots cansados no quedan quietos a la vez ni derivan lateralmente. */
if ( conservingFatigue ) {
    fatiguePressureTurn =
        ( ( level.time / 1400 ) & 1 )
        == ( clientNum < targetClientNum ? 0 : 1 );

    cmd->buttons &= ~( BUTTON_BOOST | BUTTON_POWERLEVEL
        | BUTTON_ATTACK | BUTTON_ALT_ATTACK );
    cmd->rightmove = 0;

    if ( !targetAttacking && fatiguePressureTurn ) {
        cmd->buttons &= ~BUTTON_BLOCK;
        if ( distanceSquared > ( 135.0f * 135.0f ) ) {
            cmd->forwardmove = 72;
        } else if ( distanceSquared < ( 55.0f * 55.0f ) ) {
            cmd->forwardmove = -32;
        } else {
            cmd->forwardmove = 56;
        }
    } else {
        cmd->buttons |= BUTTON_BLOCK;
        if ( distanceSquared < ( 85.0f * 85.0f ) ) {
            cmd->forwardmove = -40;
        } else if ( distanceSquared > ( 180.0f * 180.0f ) ) {
            cmd->forwardmove = 36;
        } else {
            cmd->forwardmove = 0;
        }
    }

    if ( direction[2] > 70.0f ) {
        cmd->upmove = 80;
    } else if ( direction[2] < -70.0f ) {
        cmd->upmove = -80;
    } else {
        cmd->upmove = 0;
    }
    return;
}

    /*
     * =========================================================
     * FACIL: PRESION IMPRECISA Y DESORDENADA
     *
     * Un novato suele mantener W y alternar clic izquierdo,
     * derecho o ambos sin respetar el intervalo tactico del
     * rompeguardia. Algunas ventanas contienen solamente W.
     * =========================================================
     */
    if (
        difficulty->level
        == ZEQ_AI_DIFFICULTY_EASY
    ) {
        /* Break off periodically against a guard, staggered per bot. */
        if(distanceSquared < 95.0f*95.0f &&
           (level.time + clientNum*383)%1600 < 760) {
            cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
            cmd->buttons &= ~(BUTTON_ATTACK | BUTTON_ALT_ATTACK | BUTTON_BOOST);
            return;
        }
        cmd->forwardmove = 127;

        if ( direction[2] > 85.0f ) {
            cmd->upmove = 127;
        } else if ( direction[2] < -85.0f ) {
            cmd->upmove = -127;
        }

        if (
            zeqAINextGuardAttackTime[clientNum]
                <= level.time
            && zeqAIGuardAttackUntil[clientNum]
                <= level.time
        ) {
            guardVariation =
                (
                    level.time / 37
                    + clientNum * 179
                ) % 100;

            if ( guardVariation < 9 ) {
                zeqAIGuardNoviceButtons[clientNum] =
                    BUTTON_ATTACK;
            } else if ( guardVariation < 20 ) {
                zeqAIGuardNoviceButtons[clientNum] =
                    BUTTON_ALT_ATTACK;
            } else {
                zeqAIGuardNoviceButtons[clientNum] = 0;
            }

            zeqAIGuardAttackUntil[clientNum] =
                level.time
                + 70
                + ( guardVariation % 111 );

            zeqAINextGuardAttackTime[clientNum] =
                level.time
                + 420
                + (
                    (
                        level.time / 19
                        + clientNum * 257
                    ) % 1800
                );
        }

        if (
            zeqAIGuardAttackUntil[clientNum]
            > level.time
        ) {
            cmd->buttons |=
                zeqAIGuardNoviceButtons[clientNum];
        }

        zeqAIGuardState[clientNum] =
            ZEQ_AI_GUARD_PRESSURE;

        zeqAICombatState[clientNum] =
            ZEQ_AI_COMBAT_ATTACK;

        zeqAICombatStateUntil[clientNum] =
            level.time + 180;

        return;
    }


    /*
     * =========================================================
     * PRESIÓN ALTA
     *
     * Goku, Vegeta y perfiles muy insistentes.
     * =========================================================
     */
    if ( personality->pressure >= 0.75f ) {
        cmd->forwardmove = 127;

        if ( direction[2] > 70.0f ) {
            cmd->upmove = 127;
        } else if ( direction[2] < -70.0f ) {
            cmd->upmove = -127;
        }

        /*
         * Mayor pressure produce ataques secundarios
         * más frecuentes.
         */
        guardInterval =
            ZEQ_AI_CombatScaleTime(
                1.0f - personality->pressure,
                650,
                1500
            );

        if (
            difficulty->level
            == ZEQ_AI_DIFFICULTY_ELITE
        ) {
            /* Ritmo experto: una apertura cada 1,38-1,50 s. */
            guardInterval = 1380;
        } else {
            guardInterval = (int)(
                (float)guardInterval
                * difficulty->decisionTimeScale
            );
        }

        if (
            zeqAINextGuardAttackTime[clientNum]
                <= level.time
            && zeqAIGuardAttackUntil[clientNum]
                <= level.time
        ) {
            guardVariation =
                ( level.time + clientNum * 131 )
                % 201;

            if (
                difficulty->level
                == ZEQ_AI_DIFFICULTY_ELITE
            ) {
                guardVariation %= 121;
            }

            zeqAIGuardAttackUntil[clientNum] =
                level.time
                + 70
                + ( guardVariation % 31 );

            zeqAINextGuardAttackTime[clientNum] =
                level.time
                + guardInterval
                + guardVariation;
        }

        if (
            zeqAIGuardAttackUntil[clientNum]
            > level.time
        ) {
            cmd->buttons |= BUTTON_ALT_ATTACK;
        }

        zeqAIGuardState[clientNum] =
            ZEQ_AI_GUARD_PRESSURE;

        /*
         * Preparar la reentrada al combate normal.
         */
        zeqAICombatState[clientNum] =
            ZEQ_AI_COMBAT_ATTACK;

        zeqAICombatStateUntil[clientNum] =
            level.time + 150;

        return;
    }

    /*
     * =========================================================
     * PRESIÓN MEDIA
     *
     * Alterna entre presionar y retirarse.
     * =========================================================
     */
    if ( personality->pressure >= 0.45f ) {
        guardPressureDuration =
            ZEQ_AI_CombatScaleTime(
                personality->pressure,
                350,
                750
            );

        guardRetreatDuration =
            ZEQ_AI_CombatScaleTime(
                personality->retreat,
                250,
                550
            );

        if (
            zeqAIGuardStateUntil[clientNum]
            <= level.time
        ) {
            if (
                zeqAIGuardState[clientNum]
                == ZEQ_AI_GUARD_PRESSURE
            ) {
                zeqAIGuardState[clientNum] =
                    ZEQ_AI_GUARD_RETREAT;

                zeqAIGuardStateUntil[clientNum] =
                    level.time
                    + guardRetreatDuration;
            } else {
                zeqAIGuardState[clientNum] =
                    ZEQ_AI_GUARD_PRESSURE;

                zeqAIGuardStateUntil[clientNum] =
                    level.time
                    + guardPressureDuration;
            }
        }

        if (
            zeqAIGuardState[clientNum]
            == ZEQ_AI_GUARD_PRESSURE
        ) {
            cmd->forwardmove = 127;

            guardInterval =
                ZEQ_AI_CombatScaleTime(
                    1.0f - personality->pressure,
                    1200,
                    2200
                );

            guardInterval = (int)(
                (float)guardInterval
                * difficulty->decisionTimeScale
            );

            if (
                zeqAINextGuardAttackTime[clientNum]
                    <= level.time
                && zeqAIGuardAttackUntil[clientNum]
                    <= level.time
            ) {
                guardVariation =
                    ( level.time + clientNum * 173 )
                    % 251;

                zeqAIGuardAttackUntil[clientNum] =
                    level.time
                    + 70
                    + ( guardVariation % 31 );

                zeqAINextGuardAttackTime[clientNum] =
                    level.time
                    + guardInterval
                    + guardVariation;
            }

            if (
                zeqAIGuardAttackUntil[clientNum]
                > level.time
            ) {
                cmd->buttons |= BUTTON_ALT_ATTACK;
            }
        } else {
            /*
            * No seguir alejándose de una guardia
            * una vez conseguida suficiente distancia.
            */
            if (
                distanceSquared
                < ( 140.0f * 140.0f )
            ) {
                cmd->forwardmove = -127;
            } else {
                cmd->forwardmove = 0;
            }

        zeqAIGuardAttackUntil[clientNum] = 0;
    }

        return;
    }

    /*
     * =========================================================
     * PRESIÓN BAJA
     *
     * Piccolo, Freezer y perfiles pacientes.
     * Alternan retirada y espera.
     * =========================================================
     */
    guardRetreatDuration =
        ZEQ_AI_CombatScaleTime(
            personality->retreat,
            350,
            750
        );

    guardWaitDuration =
        ZEQ_AI_CombatScaleTime(
            1.0f - personality->reaction,
            300,
            800
        );

    if (
        zeqAIGuardStateUntil[clientNum]
        <= level.time
    ) {
        if (
            zeqAIGuardState[clientNum]
            == ZEQ_AI_GUARD_RETREAT
        ) {
            zeqAIGuardState[clientNum] =
                ZEQ_AI_GUARD_WAIT;

            zeqAIGuardStateUntil[clientNum] =
                level.time + guardWaitDuration;
        } else {
            zeqAIGuardState[clientNum] =
                ZEQ_AI_GUARD_RETREAT;

            zeqAIGuardStateUntil[clientNum] =
                level.time
                + guardRetreatDuration;
        }
    }

    if (
        zeqAIGuardState[clientNum]
        == ZEQ_AI_GUARD_RETREAT
    ) {
        if (
            distanceSquared
            < ( 140.0f * 140.0f )
        ) {
            cmd->forwardmove = -127;
        } else {
            cmd->forwardmove = 0;
        }
    } else {
        cmd->forwardmove = 0;
    }

    /*
     * Los perfiles pacientes no usan rompeguardia
     * cuerpo a cuerpo en esta primera versión.
     */
    zeqAIGuardAttackUntil[clientNum] = 0;

    return;
}

        /*
    * El objetivo dejó de bloquear.
    * Regresar al ciclo de combate normal.
    */
    zeqAIGuardAttackUntil[clientNum] = 0;
    zeqAINextGuardAttackTime[clientNum] = 0;
    zeqAIGuardNoviceButtons[clientNum] = 0;

    zeqAIGuardState[clientNum] =
        ZEQ_AI_GUARD_NONE;

    zeqAIGuardStateUntil[clientNum] = 0;

    zeqAISustainedGuardRetreatUntil[clientNum] = 0;

    zeqAISustainedGuardCooldownUntil[clientNum] = 0;


    /*
 * ============================================================
 * GOLPE CARGADO DE LANZAMIENTO
 * ============================================================
 */

/*
 * Si el golpe ya lanzó al rival, dejar de mantener
 * inmediatamente el clic derecho.
 */
if (
    target->client->ps.timers[tmKnockback]
    != 0
) {
    zeqAIPowerAttackUntil[clientNum] = 0;
}

/*
 * Continuar cargando un lanzamiento que ya comenzó.
 */
if (
    zeqAIPowerAttackUntil[clientNum]
    > level.time
) {
    cmd->forwardmove = 0;
    cmd->rightmove = 0;
    cmd->upmove = zeqAIPowerThrowDown[clientNum] ? -127 : 0;

    /*
     * Mantener clic derecho.
     *
     * PM_Melee ejecutará automáticamente el golpe
     * cuando tmMeleeCharge alcance aproximadamente 550 ms.
     */
    cmd->buttons |= BUTTON_ALT_ATTACK;

    return;
}

/*
 * La posibilidad de intentar el lanzamiento se obtiene
 * combinando pressure y comboLength.
 *
 * Rango aproximado: entre 10% y 55%.
 */
powerAttackChance =
    10
    + (int)(
        (
            personality->pressure * 0.60f
            + personality->comboLength * 0.40f
        )
        * 45.0f
    );

/*
 * La dificultad decide si el bot reconoce y castiga de verdad la
 * apertura. Elite casi siempre convierte un rival pasivo en un
 * lanzamiento; Facil suele continuar con W o pulsaciones al azar.
 */
if ( targetVulnerable ) {
    switch ( difficulty->level ) {
        case ZEQ_AI_DIFFICULTY_EASY:
            powerAttackChance = 4;
            break;

        case ZEQ_AI_DIFFICULTY_HARD:
            powerAttackChance = 78;
            break;

        case ZEQ_AI_DIFFICULTY_ELITE:
            powerAttackChance = 99;
            break;

        case ZEQ_AI_DIFFICULTY_NORMAL:
        default:
            powerAttackChance = 40;
            break;
    }
} else {
    if (
        difficulty->level
        == ZEQ_AI_DIFFICULTY_EASY
    ) {
        powerAttackChance /= 5;
    } else if (difficulty->level == ZEQ_AI_DIFFICULTY_NORMAL) {
        powerAttackChance = powerAttackChance * 3 / 4;
    } else if (
        difficulty->level
        == ZEQ_AI_DIFFICULTY_HARD
    ) {
        powerAttackChance += 10;
    } else if (
        difficulty->level
        == ZEQ_AI_DIFFICULTY_ELITE
    ) {
        powerAttackChance += 18;
    }
}

if ( powerAttackChance > 99 ) {
    powerAttackChance = 99;
}

/*
 * Considerar el lanzamiento únicamente cuando:
 *
 * - el rival no bloquea;
 * - el rival no está atacando;
 * - ambos están a distancia melee;
 * - el rival todavía no está siendo lanzado;
 * - terminó el enfriamiento anterior.
 */
if (
    !targetBlocking
    && !targetAttacking
    && distanceSquared < ( 64.0f * 64.0f )
    && target->client->ps.timers[tmKnockback] == 0
    && zeqAINextPowerAttackDecisionTime[clientNum]
        <= level.time
) {
    powerAttackRoll =
        (
            level.time / 53
            + clientNum * 67
        ) % 100;

    /*
     * reaction alta permite reconsiderar una apertura
     * con mayor rapidez si esta tirada falla.
     */
    powerAttackRetryDelay =
        ZEQ_AI_CombatScaleTime(
            1.0f - personality->reaction,
            1200,
            2600
        );

    powerAttackRetryDelay = (int)(
        (float)powerAttackRetryDelay
        * difficulty->decisionTimeScale
    );

    if (
        powerAttackRoll
        < powerAttackChance
    ) {
        /*
         * 650 ms son suficientes para superar
         * los aproximadamente 550 ms requeridos por r1536.
         */
        zeqAIPowerAttackUntil[clientNum] =
            level.time + 650;

        /*
         * aggression alta permite intentar otro
         * lanzamiento antes.
         */
        powerAttackCooldown =
            ZEQ_AI_CombatScaleTime(
                1.0f - personality->aggression,
                4500,
                8500
            );

        powerAttackCooldown = (int)(
            (float)powerAttackCooldown
            * difficulty->decisionTimeScale
        );

        zeqAINextPowerAttackDecisionTime[clientNum] =
            zeqAIPowerAttackUntil[clientNum]
            + powerAttackCooldown;

        /*
         * Cancelar el ciclo normal durante la carga.
         */
        zeqAIPowerThrowDown[clientNum] =
            !( target->client->ps.bitFlags & atopGround )
            && ( ( level.time / 61 + clientNum * 89 ) % 100 )
                < ( difficulty->level == ZEQ_AI_DIFFICULTY_ELITE ? 85
                    : difficulty->level == ZEQ_AI_DIFFICULTY_HARD ? 70
                    : difficulty->level == ZEQ_AI_DIFFICULTY_EASY ? 8 : 50 );
        cmd->forwardmove = 0;
        cmd->rightmove = 0;
        cmd->upmove = zeqAIPowerThrowDown[clientNum] ? -127 : 0;
        cmd->buttons |= BUTTON_ALT_ATTACK;

        G_Printf(
            "ZEQ AI OFFENSE: bot %d prepara lanzamiento cargado (%s, oportunidad %d%%)\n",
            clientNum,
            difficulty->displayName,
            powerAttackChance
        );

        return;
    }

    /*
     * No ganó la tirada. Esperar antes de volver
     * a evaluar otra apertura.
     */
    zeqAINextPowerAttackDecisionTime[clientNum] =
        level.time + powerAttackRetryDelay;
}   
/*
 * ============================================================
 * CASTIGO DE VULNERABILIDAD
 *
 * Si el rival permanece quieto y descubierto, abandonar
 * inmediatamente RETREAT o PAUSE y mantener la ofensiva.
 * ============================================================
 */
/* A novice finishes the current pause even against a stationary player. */
if (targetVulnerable && difficulty->level != ZEQ_AI_DIFFICULTY_EASY) {
    zeqAICombatState[clientNum] =
        ZEQ_AI_COMBAT_ATTACK;

    /*
     * Se renueva cada frame mientras continúe vulnerable.
     * Cuando reaccione, el ciclo normal podrá continuar
     * después de unos 250 ms.
     */
    zeqAICombatStateUntil[clientNum] =
        level.time + 250;
}
    /*
     * Cambiar de estado cuando termina
     * el periodo actual.
     */
    if (
        zeqAICombatStateUntil[clientNum]
        <= level.time
    ) {
        variation =
            ( level.time + clientNum * 137 )
            % 151;

                    /*
        * comboLength alto:
        * ataques más prolongados.
        */
        attackDuration =
            ZEQ_AI_CombatScaleTime(
                personality->comboLength,
                400,
                1050
            );

        attackDuration += variation;
        if (difficulty->level == ZEQ_AI_DIFFICULTY_EASY)
            attackDuration = attackDuration * 55 / 100;

        /*
        * retreat alto aumenta moderadamente la retirada. Ya no existen
        * retrocesos largos obligatorios después de cada ofensiva.
        */
        retreatDuration =
            ZEQ_AI_CombatScaleTime(
                personality->retreat,
                120,
                360
            );

        retreatDuration += variation / 2;


        /*
        * aggression alta:
        * pausas más breves.
        */
        pauseDuration =
            ZEQ_AI_CombatScaleTime(
                1.0f - personality->aggression,
                100,
                700
            );

        pauseDuration += variation;

        pauseDuration =
            (int)(
                (float)pauseDuration
                * difficulty->decisionTimeScale
            );

        switch (
            zeqAICombatState[clientNum]
        ) {
            case ZEQ_AI_COMBAT_ATTACK:
                /*
                 * Retirarse es ahora una decisión ocasional, no el paso
                 * obligatorio de cada combo. Con poca vida el bot pelea
                 * todavía más compacto en vez de huir indefinidamente.
                 */
                retreatChance =
                    8
                    + (int)( personality->retreat * 22.0f );

                switch ( difficulty->level ) {
                    case ZEQ_AI_DIFFICULTY_EASY:
                        retreatChance += 14;
                        break;

                    case ZEQ_AI_DIFFICULTY_HARD:
                        retreatChance -= 6;
                        break;

                    case ZEQ_AI_DIFFICULTY_ELITE:
                        retreatChance = 0;
                        break;

                    case ZEQ_AI_DIFFICULTY_NORMAL:
                    default:
                        break;
                }

                if ( healthRatio < 0.35f ) {
                    retreatChance /= 3;
                }

                if ( targetVulnerable || targetFleeing ) {
                    retreatChance = 0;
                }

                if ( retreatChance < 0 ) {
                    retreatChance = 0;
                }

                retreatRoll =
                    (
                        level.time / 79
                        + clientNum * 61
                        + targetClientNum * 37
                    ) % 100;

                if ( retreatRoll < retreatChance ) {
                    zeqAICombatState[clientNum] =
                        ZEQ_AI_COMBAT_RETREAT;
                    zeqAICombatStateUntil[clientNum] =
                        level.time + retreatDuration;
                } else if (
                    difficulty->level
                        == ZEQ_AI_DIFFICULTY_ELITE
                    || (targetVulnerable && difficulty->level != ZEQ_AI_DIFFICULTY_EASY)
                    || targetFleeing
                ) {
                    /*
                     * Elite y cualquier bot frente a una presa descubierta
                     * conservan por completo la iniciativa.
                     */
                    zeqAICombatState[clientNum] =
                        ZEQ_AI_COMBAT_ATTACK;
                    zeqAICombatStateUntil[clientNum] =
                        level.time + attackDuration;
                } else {
                    zeqAICombatState[clientNum] =
                        ZEQ_AI_COMBAT_PAUSE;
                    zeqAICombatStateUntil[clientNum] =
                        level.time + pauseDuration;
                }
                break;

            case ZEQ_AI_COMBAT_RETREAT:
                zeqAICombatState[clientNum] =
                    ZEQ_AI_COMBAT_PAUSE;

                zeqAICombatStateUntil[clientNum] =
                    level.time + pauseDuration;
                break;

            case ZEQ_AI_COMBAT_PAUSE:
            default:
                mistakeRoll =
                    (
                        level.time / 127
                        + clientNum * 47
                    ) % 100;

                if (
                    mistakeRoll
                    < (int)(
                        difficulty->mistakeChance
                        * 100.0f
                    )
                ) {
                    /*
                     * Una vacilacion breve, no un cambio de
                     * personalidad ni una retirada permanente.
                     */
                    zeqAICombatState[clientNum] =
                        ZEQ_AI_COMBAT_PAUSE;

                    zeqAICombatStateUntil[clientNum] =
                        level.time
                        + (int)(
                            260.0f
                            * difficulty->decisionTimeScale
                        );
                } else {
                    zeqAICombatState[clientNum] =
                        ZEQ_AI_COMBAT_ATTACK;

                    zeqAICombatStateUntil[clientNum] =
                        level.time + attackDuration;
                }
                break;
        }
    }

    /* Normal presses during pauses. Easy now releases W. */
    if (difficulty->level==ZEQ_AI_DIFFICULTY_NORMAL &&
        distanceSquared<110.0f*110.0f &&
        zeqAICombatState[clientNum]==ZEQ_AI_COMBAT_PAUSE &&
        (level.time/550+clientNum*17)%4!=0) {
        cmd->forwardmove=127;
        cmd->rightmove=cmd->upmove=0;
        return;
    }

    /*
     * Hard y Elite cambian de lateral periódicamente. Easy avanza
     * de frente, por lo que es más sencillo anticipar su trayectoria.
     */
    if (
        difficulty->level
            >= ZEQ_AI_DIFFICULTY_HARD
        && zeqAINextCombatStrafeChangeTime[clientNum]
            <= level.time
    ) {
        zeqAICombatStrafeDirection[clientNum] =
            -zeqAICombatStrafeDirection[clientNum];

        if (
            zeqAICombatStrafeDirection[clientNum]
            == 0
        ) {
            zeqAICombatStrafeDirection[clientNum] = 1;
        }

        zeqAINextCombatStrafeChangeTime[clientNum] =
            level.time
            + (
                difficulty->level
                    == ZEQ_AI_DIFFICULTY_ELITE
                ? 520
                : 760
            );
    }

    /*
     * Ejecutar el estado actual.
     *
     * En ZEQ2 Lite, estando fijado al rival,
     * W inicia la ofensiva cuerpo a cuerpo.
     */
    switch (
        zeqAICombatState[clientNum]
    ) {
        case ZEQ_AI_COMBAT_ATTACK:
            cmd->forwardmove = 127;

            if (
                !targetVulnerable
                && zeqAICounterAttackUntil[clientNum]
                    <= level.time
            ) {
                if (
                    difficulty->level
                    == ZEQ_AI_DIFFICULTY_HARD
                ) {
                    cmd->rightmove =
                        28
                        * zeqAICombatStrafeDirection[
                            clientNum
                        ];
                } else if (
                    difficulty->level
                    == ZEQ_AI_DIFFICULTY_ELITE
                ) {
                    cmd->rightmove =
                        48
                        * zeqAICombatStrafeDirection[
                            clientNum
                        ];
                }
            }
            break;

        case ZEQ_AI_COMBAT_RETREAT:
    /*
     * Retroceder solamente mientras continúa cerca.
     * Si ya consiguió suficiente espacio, volver a entrar.
     */
    if (
        distanceSquared
        < ( 115.0f * 115.0f )
    ) {
        cmd->forwardmove = -127;

        if (
            difficulty->level
            == ZEQ_AI_DIFFICULTY_HARD
        ) {
            cmd->rightmove =
                64
                * zeqAICombatStrafeDirection[clientNum];
        } else if (
            difficulty->level
            == ZEQ_AI_DIFFICULTY_ELITE
        ) {
            cmd->rightmove =
                90
                * zeqAICombatStrafeDirection[clientNum];
        }
    } else {
        zeqAICombatState[clientNum] =
            ZEQ_AI_COMBAT_ATTACK;

        zeqAICombatStateUntil[clientNum] =
            level.time + 300;

        cmd->forwardmove = 127;
    }
    break;

        case ZEQ_AI_COMBAT_PAUSE:
        default:
            cmd->forwardmove = 0;

            if (
                difficulty->level
                == ZEQ_AI_DIFFICULTY_EASY
            ) {
                cmd->rightmove =
                    24
                    * zeqAICombatStrafeDirection[clientNum];
            } else if (
                difficulty->level
                == ZEQ_AI_DIFFICULTY_NORMAL
            ) {
                cmd->rightmove =
                    48
                    * zeqAICombatStrafeDirection[clientNum];
            } else if (
                difficulty->level
                == ZEQ_AI_DIFFICULTY_HARD
            ) {
                cmd->rightmove =
                    90
                    * zeqAICombatStrafeDirection[clientNum];
            } else if (
                difficulty->level
                == ZEQ_AI_DIFFICULTY_ELITE
            ) {
                cmd->rightmove =
                    127
                    * zeqAICombatStrafeDirection[clientNum];
            }
            break;
    }

    /* An attacking Elite must close the contact gap, not spend its forward
     * speed circling an evading target just outside the melee threshold. */
    if ( difficulty->level == ZEQ_AI_DIFFICULTY_ELITE
        && cmd->forwardmove > 0
        && (target->client->ps.stats[stMeleeState] == stMeleeUsingEvade
            || (target->client->ps.stats[stMeleeState] == stMeleeDegressing
                && target->client->ps.timers[tmCombatFlow] > 0))
        && distanceSquared < 180.0f * 180.0f
        && !(cmd->buttons & (BUTTON_ATTACK | BUTTON_ALT_ATTACK | BUTTON_BLOCK)) ) {
        cmd->rightmove = 0;
        cmd->forwardmove = 127;
        if ( distanceSquared > 80.0f * 80.0f && fatigueRatio > 0.30f )
            cmd->buttons |= BUTTON_BOOST;
    }

    /*
     * Mantener aproximadamente la altura
     * del rival durante el combate.
     */
    if ( direction[2] > 70.0f ) {
        cmd->upmove = 127;
    } else if ( direction[2] < -70.0f ) {
        cmd->upmove = -127;
    }
}

