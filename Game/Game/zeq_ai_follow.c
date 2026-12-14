#include "g_local.h"
#include "zeq_ai_follow.h"
#include "zeq_ai_personality.h"
#include "zeq_ai_difficulty.h"
#include "zeq_ai_dialogue.h"
#include "zeq_ai_team.h"

#define G_Printf ZEQ_AI_DebugPrintf



/*
 * Estado de exploracion independiente para cada bot.
 */
static qboolean zeqAIExploreInitialized[MAX_CLIENTS];
static float zeqAIExploreYaw[MAX_CLIENTS];
static float zeqAIExploreCurrentYaw[MAX_CLIENTS];
static float zeqAIExploreCurrentVerticalMove[MAX_CLIENTS];
static int zeqAINextExploreTurnTime[MAX_CLIENTS];
static int zeqAIExploreVerticalDirection[MAX_CLIENTS];
static vec3_t zeqAIExploreLastOrigin[MAX_CLIENTS];
static int zeqAINextExploreProgressCheck[MAX_CLIENTS];
static int zeqAIExploreEscapeUntil[MAX_CLIENTS];
static int zeqAIExploreStrafeDirection[MAX_CLIENTS];
static int zeqAIExploreLastRunTime[MAX_CLIENTS];
static int zeqAIExploreSoarUntil[MAX_CLIENTS];
static int zeqAINextExploreSoarTime[MAX_CLIENTS];
/*
 * Navegacion durante el seguimiento previo al lock-on.
 */
static qboolean
	zeqAIFollowNavigationInitialized[MAX_CLIENTS];

static vec3_t
	zeqAIFollowLastOrigin[MAX_CLIENTS];

static int
	zeqAIFollowNextProgressCheck[MAX_CLIENTS];

static int
	zeqAIFollowAvoidUntil[MAX_CLIENTS];

static int
	zeqAIFollowAvoidDirection[MAX_CLIENTS];

/*
 * Movilidad durante la aproximación previa al lock-on.
 */
static int
	zeqAIFollowTeleportUntil[MAX_CLIENTS];

static int
	zeqAIFollowNextTeleportDecisionTime[MAX_CLIENTS];

static int
	zeqAIFollowTeleportTarget[MAX_CLIENTS];

/*
 * Seguimiento social en tierra.
 *
 * Cuando el jugador acompañado aterriza, el bot usa F + C para
 * desactivar su vuelo y continuar a pie. El siguiente intento se
 * retrasa para que la pulsación tenga un frame de liberación.
 */
static int
	zeqAIFollowNextLandingAttempt[MAX_CLIENTS];


/*
 * Percepcion equivalente al radar de r1536.
 *
 * El radar original cubre 15000 unidades. Un Ki reducido al minimo
 * sigue existiendo numericamente, pero su icono queda practicamente
 * transparente. Para la IA se considera oculto por debajo del 8%.
 */
#define ZEQ_AI_RADAR_RANGE 15000.0f
#define ZEQ_AI_RADAR_MIN_SIGNAL 0.08f

/*
 * Un rival oculto del radar todavia puede descubrirse a simple vista,
 * pero solamente de frente, cerca y sin una pared entre ambos.
 */
#define ZEQ_AI_VISUAL_RANGE 900.0f
#define ZEQ_AI_VISUAL_MIN_DOT 0.65f




/*
==================
ZEQ_AI_IsValidCombatant

Comprueba si una entidad puede ser seleccionada como rival.
==================
*/
static qboolean ZEQ_AI_IsValidCombatant(
	gentity_t *entity
) {
	if ( !entity || !entity->inuse || !entity->client ) {
		return qfalse;
	}

	if (
		entity->client->pers.connected
		!= CON_CONNECTED
	) {
		return qfalse;
	}

	if (
		entity->client->sess.sessionTeam
		== TEAM_SPECTATOR
	) {
		return qfalse;
	}

		/*
	* En r1536 la muerte se representa principalmente mediante
	* plHealth e PW_STATE. PM_DEAD no siempre se activa.
	*/
	if (
		entity->client->ps.pm_type == PM_DEAD
		|| (
			entity->client->ps.bitFlags
			& isDead
		)
		|| entity->client->ps.powerLevel[plHealth] <= 0
		|| entity->client->ps.powerups[PW_STATE] == -2
	) {
		return qfalse;
	}

	return qtrue;
}


/*
==================
ZEQ_AI_TargetVisibleNearby

Vision directa para rivales que ocultaron su Ki.
==================
*/
static qboolean ZEQ_AI_TargetVisibleNearby(
	gentity_t *bot,
	gentity_t *target
) {
	trace_t trace;
	vec3_t difference;
	vec3_t direction;
	vec3_t forward;
	vec3_t sightStart;
	vec3_t sightEnd;
	float distanceSquared;
	float facingDot;

	VectorSubtract(
		target->client->ps.origin,
		bot->client->ps.origin,
		difference
	);

	distanceSquared =
		VectorLengthSquared( difference );

	if (
		distanceSquared
			> ( ZEQ_AI_VISUAL_RANGE * ZEQ_AI_VISUAL_RANGE )
	) {
		return qfalse;
	}

	VectorCopy( difference, direction );

	if ( VectorNormalize( direction ) <= 0.0f ) {
		return qtrue;
	}

	AngleVectors(
		bot->client->ps.viewangles,
		forward,
		NULL,
		NULL
	);

	facingDot = DotProduct( forward, direction );

	if ( facingDot < ZEQ_AI_VISUAL_MIN_DOT ) {
		return qfalse;
	}

	VectorCopy(
		bot->client->ps.origin,
		sightStart
	);

	VectorCopy(
		target->client->ps.origin,
		sightEnd
	);

	sightStart[2] += bot->client->ps.viewheight;
	sightEnd[2] += target->client->ps.viewheight;

	trap_Trace(
		&trace,
		sightStart,
		vec3_origin,
		vec3_origin,
		sightEnd,
		bot->s.number,
		MASK_SOLID
	);

	return
		!trace.startsolid
		&& !trace.allsolid
		&& trace.fraction >= 1.0f;
}


/*
==================
ZEQ_AI_CanPerceiveTarget

Combina radar de Ki y vision cercana. Esta funcion no decide si el
personaje es aliado o enemigo; solamente si el bot puede localizarlo.
==================
*/
qboolean ZEQ_AI_CanPerceiveTarget(
	gentity_t *bot,
	gentity_t *target
) {
	vec3_t difference;
	float distanceSquared;
	float signalRatio;
	int maximumPower;
	int currentPower;

	if (
		!bot
		|| !bot->client
		|| !target
		|| !target->client
	) {
		return qfalse;
	}

	/* A successful escape suppresses Ki radar for its authoritative lifetime,
	 * including aura/charge signals. It is not physical invisibility: the
	 * ordinary near/front/unobstructed visual check still applies. */
	if ( G_SoarRadarHidden( target ) ) {
		return ZEQ_AI_TargetVisibleNearby( bot, target );
	}

	VectorSubtract(
		target->client->ps.origin,
		bot->client->ps.origin,
		difference
	);

	distanceSquared =
		VectorLengthSquared( difference );

	maximumPower =
		target->client->ps.powerLevel[plMaximum];

	currentPower =
		target->client->ps.powerLevel[plCurrent];

	signalRatio = 0.0f;

	if ( maximumPower > 0 && currentPower > 0 ) {
		signalRatio =
			(float)currentPower
			/ (float)maximumPower;
	}

	/*
	 * Aura, boost o un poder cargandose delatan la posicion aunque el
	 * personaje hubiese reducido antes su Ki.
	 */
	if (
		distanceSquared
			<= ( ZEQ_AI_RADAR_RANGE * ZEQ_AI_RADAR_RANGE )
		&& (
			signalRatio >= ZEQ_AI_RADAR_MIN_SIGNAL
			|| ( target->client->ps.eFlags & EF_AURA )
			|| ( target->client->ps.bitFlags & usingBoost )
			|| target->client->ps.powerups[PW_BOOST]
			|| target->client->ps.stats[stChargePercentPrimary]
				>= 10
			|| target->client->ps.stats[stChargePercentSecondary]
				>= 10
		)
	) {
		return qtrue;
	}

	/* An unobstructed nearby human is a valid Struggle rival even with
	 * little Ki. Keep radar-hidden escape behavior above. */
	if (g_gametype.integer==GT_STRUGGLE && !(target->r.svFlags & SVF_BOT)
		&& distanceSquared<900*900) {
		trace_t sight;
		vec3_t start,end;
		VectorCopy(bot->client->ps.origin,start);
		VectorCopy(target->client->ps.origin,end);
		start[2]+=bot->client->ps.viewheight;
		end[2]+=target->client->ps.viewheight;
		trap_Trace(&sight,start,NULL,NULL,end,bot->s.number,MASK_SOLID);
		if (!sight.startsolid && sight.fraction>=1) return qtrue;
	}
	return ZEQ_AI_TargetVisibleNearby( bot, target );
}


/*
==================
ZEQ_AI_TargetIsEngaged

Devuelve qtrue si el personaje ya tiene un rival fijado
o si otro personaje lo tiene fijado.
==================
*/
static qboolean ZEQ_AI_TargetIsEngaged(
	gentity_t *candidate
) {
	gentity_t *other;
	int candidateClientNum;
	int lockedClientNum;
	int i;

	if ( !ZEQ_AI_IsValidCombatant( candidate ) ) {
		return qfalse;
	}

	candidateClientNum =
		(int)( candidate - g_entities );

	/*
	 * El candidato ya tiene un rival valido fijado.
	 */
	if ( candidate->client->ps.lockedTarget > 0 ) {
		lockedClientNum =
			candidate->client->ps.lockedTarget - 1;

		if (
			lockedClientNum >= 0
			&& lockedClientNum < level.maxclients
			&& lockedClientNum != candidateClientNum
			&& ZEQ_AI_IsValidCombatant(
				&g_entities[lockedClientNum]
			)
		) {
			return qtrue;
		}
	}

	/*
	 * Comprobar si otro personaje tiene fijado
	 * al candidato.
	 */
	for ( i = 0; i < level.maxclients; i++ ) {
		if ( i == candidateClientNum ) {
			continue;
		}

		other = &g_entities[i];

		if ( !ZEQ_AI_IsValidCombatant( other ) ) {
			continue;
		}

		if (
			other->client->ps.lockedTarget
			== candidateClientNum + 1
		) {
			return qtrue;
		}
	}

	return qfalse;
}


/*
==================
ZEQ_AI_ThreatensRememberedAlly

Comprueba si el candidato tiene fijado a un jugador que el bot
recuerda como aliado. No considera al propio bot, porque defenderse
a sí mismo ya forma parte de la selección normal de combate.
==================
*/
static qboolean ZEQ_AI_ThreatensRememberedAlly(
	gentity_t *bot,
	gentity_t *candidate
) {
	gentity_t *protectedPlayer;
	int botClientNum;
	int protectedClientNum;

	if ( g_ascendantBattleRoyale.integer ) {
		return qfalse;
	}

	if (
		!bot
		|| !bot->client
		|| !candidate
		|| !candidate->client
		|| candidate->client->ps.lockedTarget <= 0
	) {
		return qfalse;
	}

	botClientNum = (int)( bot - g_entities );

	protectedClientNum =
		candidate->client->ps.lockedTarget - 1;

	if (
		protectedClientNum < 0
		|| protectedClientNum >= level.maxclients
		|| protectedClientNum == botClientNum
	) {
		return qfalse;
	}

	protectedPlayer =
		&g_entities[protectedClientNum];

	if (
		!ZEQ_AI_IsValidCombatant( protectedPlayer )
	) {
		return qfalse;
	}

	return
		ZEQ_AI_DialogueRelationshipScore(
			bot,
			protectedPlayer
		)
		>= ZEQ_AI_DIALOGUE_ALLY_SCORE;
}


/*
==================
AI_FindNearestTarget

Prefiere al jugador o bot libre mas cercano.
Si todos estan combatiendo, selecciona al mas cercano.
==================
*/
gentity_t *AI_FindNearestTarget(
	gentity_t *bot
) {
	gentity_t *candidate;
	gentity_t *bestAllyThreatTarget;
	gentity_t *bestHostileFreeTarget;
	gentity_t *bestHostileAnyTarget;
	gentity_t *bestFreeTarget;
	gentity_t *bestAnyTarget;
	gentity_t *bestStruggleHumanTarget;
	vec3_t difference;
	float distanceSquared;
	float candidateScore;
	float candidateHealthRatio;
	float candidateFatigueRatio;
	float bestAllyThreatDistanceSquared;
	float bestHostileFreeDistanceSquared;
	float bestHostileAnyDistanceSquared;
	float bestFreeDistanceSquared;
	float bestAnyDistanceSquared;
	float bestStruggleHumanDistanceSquared;
	qboolean candidateEngaged, blackHunter;
	const zeqAIDifficulty_t *difficulty;
	int botClientNum;
	int i;
	int relationshipScore;
	int candidateMaximumPower;

	if ( !bot || !bot->client ) {
		return NULL;
	}

	botClientNum = (int)( bot - g_entities );
	difficulty = ZEQ_AI_DifficultyGet( bot );

	blackHunter = ZEQ_AI_BlackHunter(bot);
	bestAllyThreatTarget = NULL;
	bestHostileFreeTarget = NULL;
	bestHostileAnyTarget = NULL;
	bestFreeTarget = NULL;
	bestAnyTarget = NULL;
	bestStruggleHumanTarget = NULL;

	bestAllyThreatDistanceSquared = 1.0e30f;
	bestHostileFreeDistanceSquared = 1.0e30f;
	bestHostileAnyDistanceSquared = 1.0e30f;
	bestFreeDistanceSquared = 1.0e30f;
	bestAnyDistanceSquared = 1.0e30f;
	bestStruggleHumanDistanceSquared = 1.0e30f;

	for ( i = 0; i < level.maxclients; i++ ) {
		candidate = &g_entities[i];

		if ( i == botClientNum ) {
			continue;
		}

		if ( !ZEQ_AI_IsValidCombatant( candidate ) ) {
			continue;
		}
        /* Outside both detection ranges, no friendship or visibility queries are needed. */
        if (DistanceSquared(bot->client->ps.origin,candidate->client->ps.origin)
            > ZEQ_AI_RADAR_RANGE * ZEQ_AI_RADAR_RANGE) continue;

		/*
		 * En modos por equipos, nunca elegir a un compañero.
		 */
		if ( ZEQ_AI_AreAllies( bot, candidate )
			&& !( !blackHunter && g_gametype.integer == GT_STRUGGLE
				&& !( candidate->r.svFlags & SVF_BOT ) ) ) {
			continue;
		}

		/*
		 * No utilizar informacion omnisciente del servidor. El rival
		 * debe emitir suficiente Ki para aparecer en el radar o estar
		 * claramente visible, cerca y delante del bot.
		 */
		if (
			!ZEQ_AI_CanPerceiveTarget(
				bot,
				candidate
			)
		) {
			continue;
		}

		relationshipScore =
			ZEQ_AI_DialogueRelationshipScore(
				bot,
				candidate
			);

		/*
		 * Fuera de Team Rounds, una relación de aliado impide que
		 * el jugador sea seleccionado automáticamente como rival.
		 *
		 * En Team Rounds el equipo explícito tiene prioridad absoluta:
		 * si el candidato llegó hasta aquí ya sabemos que no pertenece
		 * al mismo equipo, por lo tanto debe considerarse enemigo aunque
		 * exista una amistad guardada de partidas anteriores.
		 *
		 * Las órdenes explícitas de combate se resuelven en
		 * zeq_ai_main.c antes de llegar a esta búsqueda, por
		 * lo que todavía es posible solicitar un entrenamiento.
		 */
		if (
			!g_ascendantRounds.integer
			&& !g_ascendantBattleRoyale.integer
			&& relationshipScore
			>= ZEQ_AI_DIALOGUE_ALLY_SCORE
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
		if ( g_gametype.integer == GT_STRUGGLE
			&& !( candidate->r.svFlags & SVF_BOT )
			&& distanceSquared < bestStruggleHumanDistanceSquared ) {
			bestStruggleHumanDistanceSquared = distanceSquared;
			bestStruggleHumanTarget = candidate;
		}

		/*
		 * La distancia sigue siendo la base. Hard y Elite también
		 * reconocen a un rival herido, fatigado o todavía indefenso
		 * por un lanzamiento como una oportunidad táctica.
		 *
		 * No se altera ninguna estadística del rival: solamente cambia
		 * la elección entre objetivos que ya eran válidos.
		 */
		candidateScore = distanceSquared;
		candidateHealthRatio = 1.0f;
		candidateFatigueRatio = 1.0f;

		candidateMaximumPower =
			candidate->client->ps.powerLevel[plMaximum];

		if ( candidateMaximumPower > 0 ) {
			candidateHealthRatio =
				(float)candidate->client->ps.powerLevel[plHealth]
				/ (float)candidateMaximumPower;

			candidateFatigueRatio =
				(float)candidate->client->ps.powerLevel[plFatigue]
				/ (float)candidateMaximumPower;
		}

		if ( candidateHealthRatio < 0.0f ) {
			candidateHealthRatio = 0.0f;
		} else if ( candidateHealthRatio > 1.0f ) {
			candidateHealthRatio = 1.0f;
		}

		if ( candidateFatigueRatio < 0.0f ) {
			candidateFatigueRatio = 0.0f;
		} else if ( candidateFatigueRatio > 1.0f ) {
			candidateFatigueRatio = 1.0f;
		}

		switch ( difficulty->level ) {
			case ZEQ_AI_DIFFICULTY_HARD:
				candidateScore *=
					0.78f
					+ candidateHealthRatio * 0.22f;

				candidateScore *=
					0.90f
					+ candidateFatigueRatio * 0.10f;

				if (
					candidate->client->ps.timers[tmKnockback]
					!= 0
				) {
					candidateScore *= 0.82f;
				}
				break;

			case ZEQ_AI_DIFFICULTY_ELITE:
				candidateScore *=
					0.55f
					+ candidateHealthRatio * 0.45f;

				candidateScore *=
					0.78f
					+ candidateFatigueRatio * 0.22f;

				if (
					candidate->client->ps.timers[tmKnockback]
					!= 0
				) {
					candidateScore *= 0.62f;
				}
				break;

			case ZEQ_AI_DIFFICULTY_EASY:
			case ZEQ_AI_DIFFICULTY_NORMAL:
			default:
				break;
		}

		/* Do not wait for a free duel or prefer humans. All candidates
		 * still pass team, perception, relationship and difficulty checks. */
		if ( blackHunter ) {
			if ( candidateScore < bestAnyDistanceSquared ) {
				bestAnyDistanceSquared = candidateScore;
				bestAnyTarget = candidate;
			}
			continue;
		}

		candidateEngaged =
			ZEQ_AI_TargetIsEngaged( candidate );

		/*
		 * Una amenaza que está atacando a un aliado recordado
		 * se convierte en objetivo de protección prioritario.
		 */
		if (
			ZEQ_AI_ThreatensRememberedAlly(
				bot,
				candidate
			)
			&& distanceSquared
				< bestAllyThreatDistanceSquared
		) {
			bestAllyThreatDistanceSquared =
				distanceSquared;

			bestAllyThreatTarget = candidate;
		}

		/*
		 * Guardar siempre al rival mas cercano.
		 * Se utilizará si todos estan ocupados.
		 */
		if (
			candidateScore
			< bestAnyDistanceSquared
		) {
			bestAnyDistanceSquared =
				candidateScore;

			bestAnyTarget = candidate;
		}

		/*
		 * Un enemigo recordado tiene prioridad al comenzar
		 * una batalla. Se conservan dos opciones para seguir
		 * prefiriendo rivales libres cuando sea posible.
		 */
		if (
			relationshipScore
			<= ZEQ_AI_DIALOGUE_HOSTILE_SCORE
		) {
			if (
				candidateScore
				< bestHostileAnyDistanceSquared
			) {
				bestHostileAnyDistanceSquared =
					candidateScore;

				bestHostileAnyTarget = candidate;
			}

			if (
				!candidateEngaged
				&& candidateScore
					< bestHostileFreeDistanceSquared
			) {
				bestHostileFreeDistanceSquared =
					candidateScore;

				bestHostileFreeTarget = candidate;
			}
		}

		/*
		 * Guardar separadamente al rival libre
		 * mas cercano.
		 */
		if (
			!candidateEngaged
			&& candidateScore
				< bestFreeDistanceSquared
		) {
			bestFreeDistanceSquared =
				candidateScore;

			bestFreeTarget = candidate;
		}
	}

	/*
	 * Easy no organiza el combate: entra contra el rival válido que
	 * tenga más cerca, aunque ya esté ocupado. Los demás niveles
	 * conservan la jerarquía de aliados, enemigos recordados y rivales
	 * libres que aparece a continuación.
	 */
	if ( blackHunter ) return bestAnyTarget;
	if ( g_gametype.integer == GT_STRUGGLE && bestStruggleHumanTarget ) {
		return bestStruggleHumanTarget;
	}
	if (
		difficulty->level
		== ZEQ_AI_DIFFICULTY_EASY
	) {
		return bestAnyTarget;
	}

	if ( bestAllyThreatTarget ) {
		return bestAllyThreatTarget;
	}

	if ( bestHostileFreeTarget ) {
		return bestHostileFreeTarget;
	}

	if ( bestFreeTarget ) {
		return bestFreeTarget;
	}

	if ( bestHostileAnyTarget ) {
		return bestHostileAnyTarget;
	}

	return bestAnyTarget;
}
/*
==================
AI_AimAtTarget
==================
*/
void AI_AimAtTarget(
	gentity_t *bot,
	gentity_t *target,
	usercmd_t *cmd,
	vec3_t direction
) {
	vec3_t targetAngles;
	const zeqAIDifficulty_t *difficulty;
	float errorRange;
	float yawError;
	float pitchError;
	int clientNum;
	int aimStep;

	VectorSubtract(
		target->client->ps.origin,
		bot->client->ps.origin,
		direction
	);

	vectoangles( direction, targetAngles );

	/*
	 * La personalidad decide la estrategia; la dificultad decide
	 * con cuanta precision logra ejecutarla. Antes del lock-on se
	 * conserva la punteria exacta para no impedir que encuentre al
	 * rival. Durante el combate se aplica un error suave que cambia
	 * cada 450 ms, evitando vibraciones en cada frame.
	 */
	if ( bot->client->ps.lockedTarget > 0 ) {
		difficulty = ZEQ_AI_DifficultyGet( bot );
		clientNum = (int)( bot - g_entities );
		aimStep = level.time / 450;

		errorRange =
			( 1.0f - difficulty->aimPrecision )
			* 12.0f;

		yawError =
			(float)(
				(
					aimStep * 37
					+ clientNum * 53
				) % 201
				- 100
			)
			* errorRange
			/ 100.0f;

		pitchError =
			(float)(
				(
					aimStep * 23
					+ clientNum * 29
				) % 201
				- 100
			)
			* errorRange
			/ 180.0f;

		targetAngles[YAW] += yawError;
		targetAngles[PITCH] += pitchError;
	} else {
		/*
		 * Antes del lock-on no girar instantaneamente hacia una señal
		 * recién descubierta. Limitar el giro elimina el flick de un solo
		 * frame y hace visible que el bot primero orienta la mirada.
		 */
		yawError = AngleSubtract(
			targetAngles[YAW],
			bot->client->ps.viewangles[YAW]
		);

		pitchError = AngleSubtract(
			targetAngles[PITCH],
			bot->client->ps.viewangles[PITCH]
		);

		if ( yawError > 9.0f ) {
			yawError = 9.0f;
		} else if ( yawError < -9.0f ) {
			yawError = -9.0f;
		}

		if ( pitchError > 6.0f ) {
			pitchError = 6.0f;
		} else if ( pitchError < -6.0f ) {
			pitchError = -6.0f;
		}

		targetAngles[YAW] =
			bot->client->ps.viewangles[YAW]
			+ yawError;

		targetAngles[PITCH] =
			bot->client->ps.viewangles[PITCH]
			+ pitchError;
	}

	cmd->angles[PITCH] =
		ANGLE2SHORT( targetAngles[PITCH] )
		- bot->client->ps.delta_angles[PITCH];

	cmd->angles[YAW] =
		ANGLE2SHORT( targetAngles[YAW] )
		- bot->client->ps.delta_angles[YAW];

	cmd->angles[ROLL] =
		-bot->client->ps.delta_angles[ROLL];
}

/*
==================
AI_RunFollow

Sigue al objetivo y evita obstaculos antes del lock-on.
==================
*/
void AI_RunFollow(
	gentity_t *bot,
	gentity_t *target,
	usercmd_t *cmd,
	const vec3_t direction,
	qboolean allowLock
) {
	trace_t obstacleTrace;
	trace_t visibilityTrace;

	vec3_t pathDirection;
	vec3_t obstacleEnd;
	vec3_t sightStart;
	vec3_t sightEnd;
	vec3_t movement;

	float horizontalDistanceSquared;
	float distanceSquared;
	float targetDistance;
	float traceDistance;
	float movedDistanceSquared;

	qboolean obstacleAhead;
	qboolean targetOnGround;
	qboolean targetWalking;
	qboolean targetUsingBoost;
	qboolean targetVisible;

	const zeqAIPersonality_t *personality;

	int clientNum;
	int targetClientNum;
	int teleportRoll;
	int teleportRetryDelay;
	int maximumPower;

	if (
		!bot
		|| !bot->client
		|| !target
		|| !target->client
		|| !cmd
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

	targetClientNum =
		(int)( target - g_entities );

	personality =
		ZEQ_AI_PersonalityGet( bot );

	maximumPower =
		bot->client->ps.powerLevel[plMaximum];

	targetUsingBoost =
		( target->client->ps.bitFlags & usingBoost )
		|| (
			target->client->pers.cmd.buttons
			& BUTTON_BOOST
		);

	targetOnGround =
		( target->client->ps.bitFlags & atopGround )
			? qtrue
			: qfalse;

	targetWalking =
		(
			target->client->pers.cmd.buttons
			& BUTTON_WALKING
		)
			? qtrue
			: qfalse;

	horizontalDistanceSquared =
		direction[0] * direction[0]
		+ direction[1] * direction[1];

	distanceSquared =
		VectorLengthSquared( direction );

	/*
	 * Inicializar el control de progreso.
	 */
	if (
		!zeqAIFollowNavigationInitialized[clientNum]
	) {
		zeqAIFollowNavigationInitialized[clientNum] =
			qtrue;

		VectorCopy(
			bot->client->ps.origin,
			zeqAIFollowLastOrigin[clientNum]
		);

		zeqAIFollowNextProgressCheck[clientNum] =
			level.time + 1000;

		zeqAIFollowAvoidUntil[clientNum] = 0;

		zeqAIFollowAvoidDirection[clientNum] =
			( clientNum % 2 ) ? 127 : -127;

		zeqAIFollowTeleportUntil[clientNum] = 0;

		zeqAIFollowNextTeleportDecisionTime[clientNum] =
			level.time + 2600;

		zeqAIFollowTeleportTarget[clientNum] = -1;

		zeqAIFollowNextLandingAttempt[clientNum] =
			0;
	}

	/*
	 * Aproximarse a un enemigo con el aura activa desde el primer
	 * encuentro.
	 *
	 * Durante una orden social FOLLOW, allowLock es falso. En ese
	 * caso el acompañante copia el aura del jugador: camina si el
	 * jugador camina y activa el aura solamente cuando él la usa.
	 */
	if (
		bot->client->ps.lockedTarget <= 0
		&& (
			allowLock
			|| targetUsingBoost
		)
		&& ( bot->client->ps.states & canBoost )
		&& maximumPower > 0
		&& bot->client->ps.powerLevel[plFatigue]
			> ( maximumPower * 0.45f )
		&& distanceSquared > ( 600.0f * 600.0f )
	) {
		cmd->buttons |= BUTTON_BOOST;
	}

	/*
	 * Trazar unas 260 unidades hacia el objetivo usando
	 * el tamaño real del bot.
	 */
	VectorCopy(
		direction,
		pathDirection
	);

	targetDistance =
		VectorNormalize( pathDirection );

	traceDistance = targetDistance;

	if ( traceDistance > 260.0f ) {
		traceDistance = 260.0f;
	}

	VectorMA(
		bot->client->ps.origin,
		traceDistance,
		pathDirection,
		obstacleEnd
	);

	trap_Trace(
		&obstacleTrace,
		bot->client->ps.origin,
		bot->r.mins,
		bot->r.maxs,
		obstacleEnd,
		bot->s.number,
		MASK_SOLID
	);

	obstacleAhead =
		obstacleTrace.startsolid
		|| obstacleTrace.allsolid
		|| obstacleTrace.fraction < 1.0f;

	/*
	 * Comprobar tambien si existe vision directa.
	 * Esto evita fijar enemigos a traves de una pared.
	 */
	VectorCopy(
		bot->client->ps.origin,
		sightStart
	);

	VectorCopy(
		target->client->ps.origin,
		sightEnd
	);

	sightStart[2] +=
		bot->client->ps.viewheight;

	sightEnd[2] +=
		target->client->ps.viewheight;

	trap_Trace(
		&visibilityTrace,
		sightStart,
		vec3_origin,
		vec3_origin,
		sightEnd,
		bot->s.number,
		MASK_SOLID
	);

	targetVisible =
		!visibilityTrace.startsolid
		&& !visibilityTrace.allsolid
		&& visibilityTrace.fraction >= 1.0f;

	/*
	 * Comprobar si el bot realmente ha avanzado.
	 */
	if (
		zeqAIFollowNextProgressCheck[clientNum]
		<= level.time
	) {
		VectorSubtract(
			bot->client->ps.origin,
			zeqAIFollowLastOrigin[clientNum],
			movement
		);

		movedDistanceSquared =
			VectorLengthSquared( movement );

		if (
			horizontalDistanceSquared
				> ( 220.0f * 220.0f )
			&& movedDistanceSquared
				< ( 48.0f * 48.0f )
			&& zeqAIFollowAvoidUntil[clientNum]
				<= level.time
		) {
			zeqAIFollowAvoidUntil[clientNum] =
				level.time + 1200;

			zeqAIFollowAvoidDirection[clientNum] =
				-zeqAIFollowAvoidDirection[clientNum];
		}

		VectorCopy(
			bot->client->ps.origin,
			zeqAIFollowLastOrigin[clientNum]
		);

		zeqAIFollowNextProgressCheck[clientNum] =
			level.time + 1000;
	}

	/*
	 * Iniciar una maniobra lateral al detectar una pared.
	 */
	if (
		obstacleAhead
		&& zeqAIFollowAvoidUntil[clientNum]
			<= level.time
	) {
		zeqAIFollowAvoidUntil[clientNum] =
			level.time + 900;

		zeqAIFollowAvoidDirection[clientNum] =
			(
				(
					level.time / 900
					+ clientNum
				) % 2
			)
			? 127
			: -127;
	}

	/*
	 * Fijar solamente si el objetivo esta visible
	 * y el camino inmediato no esta bloqueado.
	 */
	if (
		allowLock
		&& bot->client->ps.lockedTarget <= 0
		&& distanceSquared
			< ( 700.0f * 700.0f )
		&& targetVisible
		&& !obstacleAhead
		&& targetClientNum >= 0
		&& targetClientNum < MAX_CLIENTS
		&& targetClientNum != clientNum
		&& target->client->ps.timers[tmTransform] == 0
		&& !(
			target->client->ps.bitFlags
				& isTransforming
		)
	) {
		bot->client->ps.lockedTarget =
			targetClientNum + 1;

		bot->client->ps.lockedPosition =
			&target->r.currentOrigin;

		bot->client->ps.lockedPlayer =
			&target->client->ps;

		target->client->ps.bitFlags |=
			isTargeted;

		return;
	}

	/*
	 * ============================================================
	 * ZANZOKEN DE APROXIMACIÓN
	 *
	 * Solamente se usa antes del lock-on, con visión directa y
	 * cuando el rival todavía está lejos. teleportChance decide
	 * la probabilidad; un temporizador evita repetir la decisión
	 * continuamente.
	 *
	 * r1536 necesita esta secuencia:
	 *
	 * 1. un frame sin Z para rearmar tmZanzoken en -1;
	 * 2. pulsar Z sin ninguna dirección;
	 * 3. cuando usingZanzoken esté activo, mantener Z + W.
	 * ============================================================
	 */

	/*
	 * Cancelar una aproximación que pertenecía a otro objetivo.
	 */
	if (
		zeqAIFollowTeleportUntil[clientNum] > level.time
		&& zeqAIFollowTeleportTarget[clientNum]
			!= targetClientNum
	) {
		zeqAIFollowTeleportUntil[clientNum] = 0;
		zeqAIFollowTeleportTarget[clientNum] = -1;
	}

	/*
	 * Continuar una aproximación ya iniciada.
	 */
	if (
		zeqAIFollowTeleportUntil[clientNum] > level.time
	) {
		if (
			!( bot->client->ps.states & canZanzoken )
			|| maximumPower <= 0
			|| bot->client->ps.powerLevel[plFatigue]
				<= ( maximumPower * 0.15f )
		) {
			zeqAIFollowTeleportUntil[clientNum] = 0;
			zeqAIFollowTeleportTarget[clientNum] = -1;
		} else if (
			!( bot->client->ps.bitFlags & usingZanzoken )
			&& bot->client->ps.timers[tmZanzoken] >= 0
		) {
			/*
			 * Liberar Z durante un frame para rearmarlo.
			 */
			cmd->forwardmove = 0;
			cmd->rightmove = 0;
			cmd->upmove = 0;
			cmd->buttons &= ~BUTTON_TELEPORT;

			return;
		} else if (
			!( bot->client->ps.bitFlags & usingZanzoken )
		) {
			/*
			 * Z primero, todavía sin W.
			 */
			cmd->forwardmove = 0;
			cmd->rightmove = 0;
			cmd->upmove = 0;
			cmd->buttons |= BUTTON_TELEPORT;

			return;
		} else {
			/*
			 * El motor confirmó el Zanzoken: mantener Z + W.
			 */
			cmd->forwardmove = 127;

			if ( direction[2] > 70.0f ) {
				cmd->upmove = 127;
			} else if ( direction[2] < -70.0f ) {
				cmd->upmove = -127;
			}

			cmd->buttons |= BUTTON_TELEPORT;

			return;
		}
	}

	/*
	 * Evaluar una nueva aproximación solamente a distancia media
	 * o larga, con el camino despejado.
	 */
	if (
		allowLock && bot->client->ps.lockedTarget <= 0
		&& bot->client->ps.stats[stZanzokenCharges] > 1
		&& DotProduct(target->client->ps.velocity, direction) > 180.0f * sqrt(distanceSquared)
		&& distanceSquared > ( 850.0f * 850.0f )
		&& distanceSquared < ( 3500.0f * 3500.0f )
		&& targetVisible
		&& !obstacleAhead
		&& zeqAIFollowNextTeleportDecisionTime[clientNum]
			<= level.time
		&& ( bot->client->ps.states & canZanzoken )
		&& maximumPower > 0
		&& bot->client->ps.powerLevel[plFatigue]
			> ( maximumPower * 0.35f )
		&& !( bot->client->ps.bitFlags
			& (
				usingMelee
				| usingZanzoken
				| usingSoar
				| isPreparing
			)
		)
	) {
		teleportRoll =
			(
				level.time / 53
				+ clientNum * 71
				+ targetClientNum * 17
			) % 100;

		/*
		 * Perfiles con teleportChance alto vuelven a considerar
		 * esta opción con mayor frecuencia.
		 */
		teleportRetryDelay =
			4500
			+ (int)(
				( 1.0f - personality->teleportChance )
				* 3500.0f
			);

		zeqAIFollowNextTeleportDecisionTime[clientNum] =
			level.time + teleportRetryDelay;

		if (
			teleportRoll
			< (int)(
				personality->teleportChance
				* 100.0f
			)
		) {
			zeqAIFollowTeleportUntil[clientNum] =
				level.time + 1200;

			zeqAIFollowTeleportTarget[clientNum] =
				targetClientNum;

			/*
			 * Primer frame sin Z: arma la secuencia y evita
			 * el pequeño congelamiento de usar W demasiado pronto.
			 */
			cmd->forwardmove = 0;
			cmd->rightmove = 0;
			cmd->upmove = 0;
			cmd->buttons &= ~BUTTON_TELEPORT;

			G_Printf(
				"ZEQ AI APPROACH: bot %d usa Zanzoken para acercarse al objetivo %d\n",
				clientNum,
				targetClientNum
			);

			return;
		}
	}

	/*
	 * Maniobra para rodear o superar la pared.
	 */
	if (
		zeqAIFollowAvoidUntil[clientNum]
		> level.time
	) {
		cmd->forwardmove = 64;

		cmd->rightmove =
			zeqAIFollowAvoidDirection[clientNum];

		if (
			!allowLock
			&& targetOnGround
		) {
			/*
			 * El acompañante no debe sobrevolar una pared mientras
			 * el jugador continúa a pie.
			 */
			if (
				bot->client->ps.bitFlags
					& usingFlight
			) {
				cmd->upmove = -127;
				cmd->buttons |= BUTTON_POWERLEVEL;
			} else if (
				bot->client->ps.states & canJump
			) {
				cmd->buttons |= BUTTON_JUMP;
			}
		} else if (
			bot->client->ps.states & canFly
		) {
			/*
			 * Volar hacia arriba permite superar la mayoria
			 * de paredes, columnas y desniveles.
			 */
			cmd->upmove = 127;
		} else if (
			bot->client->ps.states & canJump
		) {
			cmd->buttons |= BUTTON_JUMP;
		}

		return;
	}

	/*
	 * Seguimiento normal.
	 */
	if (
		bot->client->ps.lockedTarget <= 0
		&& horizontalDistanceSquared
			> ( 140.0f * 140.0f )
	) {
		cmd->forwardmove = 127;
	}

	/*
	 * En seguimiento amistoso se copia también el modo de
	 * locomoción. Si el jugador está en tierra, aterrizar mediante
	 * F + C y después avanzar a pie; si vuela, conservar el
	 * seguimiento vertical normal.
	 */
	if (
		!allowLock
		&& targetOnGround
	) {
		if (
			bot->client->ps.bitFlags & usingFlight
			&& zeqAIFollowNextLandingAttempt[clientNum]
				<= level.time
		) {
			cmd->upmove = -127;
			cmd->buttons |= BUTTON_POWERLEVEL;

			zeqAIFollowNextLandingAttempt[clientNum] =
				level.time + 500;
		} else if (
			!( bot->client->ps.bitFlags & atopGround )
		) {
			cmd->upmove = -127;
		} else {
			cmd->upmove = 0;
		}

		if ( targetWalking ) {
			cmd->buttons |= BUTTON_WALKING;
		}
	} else {
		if ( direction[2] > 60.0f ) {
			cmd->upmove = 127;
		} else if ( direction[2] < -60.0f ) {
			cmd->upmove = -127;
		}
	}
}

typedef enum { EXPLORE_WATCH, EXPLORE_LAND, EXPLORE_WALK } exploreBreakMode_t;

typedef struct {
 int session, spawn, lastRun, nextBreak, start, end, nextProbe;
 float yaw;
 exploreBreakMode_t mode;
 qboolean walkAfterLanding, routeSafe;
} exploreBreak_t;

static exploreBreak_t exploreBreaks[MAX_CLIENTS];

static qboolean ZEQ_AI_ExploreFloor(gentity_t *bot, const vec3_t start, float depth) {
 vec3_t end;
 trace_t trace;
 VectorCopy(start,end);
 end[2]-=depth;
 trap_Trace(&trace,start,NULL,NULL,end,bot->s.number,MASK_SOLID);
 return !trace.startsolid && !trace.allsolid && trace.fraction<1
  && trace.plane.normal[2]>=.7f
  && ((bot->client->ps.persistant[PERS_ASC_TOURNAMENT]!=1)
      || ZEQ_AI_PowerRingSafePoint(trace.endpos,1200));
}

static qboolean ZEQ_AI_ExploreClear(gentity_t *bot, const vec3_t forward, float distance) {
 vec3_t end, mins={-15,-15,MINS_Z}, maxs={15,15,32};
 trace_t trace;
 VectorMA(bot->client->ps.origin,distance,forward,end);
 trap_Trace(&trace,bot->client->ps.origin,mins,maxs,end,bot->s.number,MASK_PLAYERSOLID|CONTENTS_BOTCLIP);
 return !trace.startsolid && !trace.allsolid && trace.fraction>.98f
  && ((bot->client->ps.persistant[PERS_ASC_TOURNAMENT]!=1)
      || !ZEQ_AI_PowerRingAvailable() || ZEQ_AI_PowerRingSafePoint(end,1200));
}

/* Keep one course for several seconds. Probe at a lower rate than movement
 * and keep a diversion long enough to clear a wall instead of yawing in place. */
typedef struct {
    int last,spawn,session,turnAt,probeAt,detourUntil;
    float heading,offset;
    vec3_t progress;
    int checkAt,evadeUntil,side;
    qboolean clear,climb;
} ascHuntFlight_t;
static ascHuntFlight_t huntFlight[MAX_CLIENTS];

void ZEQ_AI_HuntFlight(gentity_t *bot,usercmd_t *cmd,const vec3_t course,qboolean urgent) {
    playerState_t *ps=&bot->client->ps;
    int id=bot->s.number,dt,i;
    ascHuntFlight_t *s=&huntFlight[id];
    vec3_t angles,forward;
    float desired,yaw,delta,pitch,distance,step;
    qboolean flying=(ps->bitFlags&usingFlight)!=0;
    dt=level.time-s->last;
    if(!s->turnAt || dt>300 || dt<0 || s->spawn!=ps->persistant[PERS_SPAWN_COUNT]
        || s->session!=bot->client->pers.enterTime){
        memset(s,0,sizeof(*s));
        s->spawn=ps->persistant[PERS_SPAWN_COUNT];s->session=bot->client->pers.enterTime;
        s->checkAt=level.time+1350;VectorCopy(ps->origin,s->progress);
        s->heading=ps->viewangles[YAW];s->turnAt=level.time+2000+(id*137)%1800;
        dt=50;
    }
    s->last=level.time;
    distance=VectorLength(course);
    if(distance>1){
        s->heading=atan2(course[1],course[0])*180/M_PI;
        s->turnAt=level.time+800;
    }else if(level.time>=s->turnAt){
        s->heading=AngleNormalize180(s->heading+((id+level.time/1000)%2?1:-1)*(42+rand()%62));
        s->turnAt=level.time+2600+rand()%2600;
    }
    if(level.time>=s->checkAt){
        if(DistanceSquared(ps->origin,s->progress)<80*80){
            s->side=s->side?-s->side:(id%2?1:-1);
            s->evadeUntil=level.time+900;
            s->detourUntil=0;
        }
        VectorCopy(ps->origin,s->progress);
        s->checkAt=level.time+1350;
    }
    if(level.time>=s->probeAt){
        s->probeAt=level.time+150+id%5*10;
        if(level.time>=s->detourUntil)s->offset=0;
        VectorSet(angles,0,s->heading+s->offset,0);
        AngleVectors(angles,forward,NULL,NULL);
        s->clear=ZEQ_AI_ExploreClear(bot,forward,2000);
        s->climb=qfalse;
        if(!s->clear && !ZEQ_AI_ExploreClear(bot,forward,550)){
            int sign=(id&1)?1:-1;
            for(i=1;i<=6;i++){
                float offset=sign*(i%2?1:-1)*((i+1)/2)*52;
                angles[YAW]=s->heading+offset;
                AngleVectors(angles,forward,NULL,NULL);
                if(ZEQ_AI_ExploreClear(bot,forward,670)){
                    s->offset=offset;s->detourUntil=level.time+850;
                    if(distance<=1){s->heading+=offset;s->offset=0;s->turnAt=level.time+2200;}
                    break;
                }
            }
            s->climb=i>6 || (urgent && !g_ascendantPowerTournament.integer);
        }
    }
    desired=s->heading+s->offset;
    delta=AngleSubtract(desired,ps->viewangles[YAW]);
    step=Com_Clamp(1,100,dt)*(urgent?.24f:.16f);
    yaw=ps->viewangles[YAW]+Com_Clamp(-step,step,delta);
    pitch=AngleNormalize180(ps->viewangles[PITCH]);
    pitch-=Com_Clamp(-step,step,pitch);
    cmd->angles[YAW]=ANGLE2SHORT(yaw)-ps->delta_angles[YAW];
    cmd->angles[PITCH]=ANGLE2SHORT(pitch)-ps->delta_angles[PITCH];
    cmd->angles[ROLL]=-ps->delta_angles[ROLL];
    cmd->buttons=0;cmd->rightmove=0;
    cmd->forwardmove=fabs(delta)<75?127:0;
    cmd->upmove=(ps->states&canFly) && (!flying || s->climb)?100:0;
    if(level.time<s->evadeUntil){
        cmd->forwardmove=-65;
        cmd->rightmove=100*s->side;
        if(ps->states&canFly)cmd->upmove=127;
        return;
    }
    if(flying && !cmd->upmove && fabs(delta)<15 && fabs(pitch)<12 && ps->powerLevel[plMaximum]>0){
        if(s->clear && (!distance || distance>2600) && (urgent || (level.time+id*811)%7200<4350)
           && ps->powerLevel[plFatigue]>ps->powerLevel[plMaximum]*.26f && ps->stats[stSoarRecovery]<=0)
            cmd->buttons|=BUTTON_JUMP;
        else if((ps->states&canBoost) && ps->powerLevel[plFatigue]>ps->powerLevel[plMaximum]*.35f)
            cmd->buttons|=BUTTON_BOOST;
    }
}

/* Target acquisition happens before exploration and interrupts the break. */
static qboolean ZEQ_AI_ExploreBreak(gentity_t *bot,usercmd_t *cmd,int clientNum) {
 playerState_t *ps=&bot->client->ps;
 exploreBreak_t *pause=&exploreBreaks[clientNum];
 float yaw;
 int elapsed;
 if (!pause->nextBreak || pause->session!=bot->client->pers.enterTime
  || pause->spawn!=ps->persistant[PERS_SPAWN_COUNT] || pause->lastRun>level.time
  || level.time-pause->lastRun>500) {
  memset(pause,0,sizeof(*pause));
  pause->session=bot->client->pers.enterTime;
  pause->spawn=ps->persistant[PERS_SPAWN_COUNT];
  pause->nextBreak=level.time+3800+rand()%4600;
  if ((ps->bitFlags&atopGround) && rand()%3==0) pause->nextBreak=level.time;
 }
 pause->lastRun=level.time;
 if (level.time>=pause->end) {
  int roll;
  if (level.time<pause->nextBreak) return qfalse;
  if ((ps->persistant[PERS_ASC_TOURNAMENT]==1) && !ZEQ_AI_PowerRingSafePoint(ps->origin,1400)) {
   pause->nextBreak=level.time+2500;
   return qfalse;
  }
  roll=rand()%100;
  pause->start=level.time;
  pause->yaw=ps->viewangles[YAW];
  pause->walkAfterLanding=roll>=68;
  pause->mode=EXPLORE_WATCH;
  if (ps->bitFlags&atopGround) {
   if (roll>=45) pause->mode=EXPLORE_WALK;
  } else if (roll>=42 && (ps->bitFlags&usingFlight)
   && ZEQ_AI_ExploreFloor(bot,ps->origin,2400)) {
   pause->mode=EXPLORE_LAND;
  }
  pause->nextProbe=0;
  pause->end=level.time+(pause->mode==EXPLORE_LAND ? 7400 : 1600+rand()%2300);
  pause->nextBreak=pause->end+5200+rand()%6700;
 }
 elapsed=level.time-pause->start;
 if (pause->mode==EXPLORE_LAND && (ps->bitFlags&atopGround)) {
  pause->mode=pause->walkAfterLanding ? EXPLORE_WALK : EXPLORE_WATCH;
  pause->start=level.time;
  pause->end=level.time+1700+rand()%2400;
  pause->nextBreak=pause->end+5200+rand()%6700;
  pause->nextProbe=0;
  elapsed=0;
 }
 cmd->buttons&=~(BUTTON_BOOST|BUTTON_JUMP|BUTTON_WALKING|BUTTON_TELEPORT);
 cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
 yaw=pause->yaw+sin(elapsed*.002f)*(pause->mode==EXPLORE_WATCH ? 35 : 12);
 cmd->angles[YAW]=ANGLE2SHORT(yaw)-ps->delta_angles[YAW];
 cmd->angles[PITCH]=-ps->delta_angles[PITCH];
 cmd->angles[ROLL]=-ps->delta_angles[ROLL];
 if (pause->mode==EXPLORE_LAND && elapsed>=350) {
  if (level.time>=pause->nextProbe) {
   pause->routeSafe=ZEQ_AI_ExploreFloor(bot,ps->origin,2450);
   pause->nextProbe=level.time+180;
  }
  if (pause->routeSafe) cmd->upmove=-70;
 } else if (pause->mode==EXPLORE_WALK && (ps->bitFlags&atopGround)) {
  if (level.time>=pause->nextProbe) {
   vec3_t angles,forward,point;
   VectorSet(angles,0,yaw,0);
   AngleVectors(angles,forward,NULL,NULL);
   pause->routeSafe=ZEQ_AI_ExploreClear(bot,forward,96);
   VectorMA(ps->origin,48,forward,point);
   pause->routeSafe=pause->routeSafe && ZEQ_AI_ExploreFloor(bot,point,64);
   VectorMA(ps->origin,96,forward,point);
   pause->routeSafe=pause->routeSafe && ZEQ_AI_ExploreFloor(bot,point,64);
   pause->nextProbe=level.time+200;
   if (!pause->routeSafe) pause->yaw=AngleNormalize180(pause->yaw+60);
  }
  if (pause->routeSafe) {
   cmd->forwardmove=55;
   cmd->buttons|=BUTTON_WALKING;
  }
 }
 return qtrue;
}

/*
==================
ZEQ_AI_RunExplore

Patrulla el mapa cuando no existe ningun objetivo valido.
Tambien intenta escapar si deja de avanzar.
==================
*/
void ZEQ_AI_RunExplore(
	gentity_t *bot,
	usercmd_t *cmd
) {
	int clientNum;
	int frameMsec;
	int turnChoice;
	vec3_t movement;
	float desiredVerticalMove;
	float maxVerticalStep;
	float maxYawStep;
	float movedDistanceSquared;
	float yawDifference;

	if ( !bot || !bot->client || !cmd ) {
		return;
	}

	clientNum = (int)( bot - g_entities );

	if (
		clientNum < 0
		|| clientNum >= MAX_CLIENTS
	) {
		return;
	}

	frameMsec =
		level.time
		- zeqAIExploreLastRunTime[clientNum];

	if ( frameMsec < 1 || frameMsec > 100 ) {
		frameMsec = 16;
	}

	/*
	 * No explorar durante estados que impiden el movimiento.
	 */
	if (
		bot->client->ps.pm_type == PM_DEAD
		|| (
			bot->client->ps.bitFlags
			& (
				isDead
				| isUnconcious
				| isCrashed
				| isStruggling
				| isTransforming
			)
		)
	) {
		return;
	}

	/* Favor connected spawn routes on large maps. Without a graph,
	 * keep flying and scanning until an enemy is actually detected. */
	if (ZEQ_AI_BlackHunter(bot) && ZEQ_AI_RunSpawnPatrol(bot,cmd)) return;
	if(ZEQ_AI_ActiveHunter(bot)){
		vec3_t course;
		qboolean urgent;
		VectorClear(course);
		urgent=g_ascendantBattleRoyale.integer && G_BRStormEscape(bot,course);
		ZEQ_AI_HuntFlight(bot,cmd,course,urgent);
		return;
	}
	if (ZEQ_AI_ExploreBreak(bot,cmd,clientNum) || ZEQ_AI_RunSpawnPatrol(bot,cmd)) return;

/*
 * Explorar usando el aura para recorrer el mapa rapidamente.
 *
 * Se desactiva cuando queda menos del 20% de resistencia,
 * evitando agotar completamente al bot.
 */
if (
	( bot->client->ps.states & canBoost )
	&& bot->client->ps.powerLevel[plMaximum] > 0
	&& bot->client->ps.powerLevel[plFatigue]
		> (
			bot->client->ps.powerLevel[plMaximum]
			* 0.20f
		)
) {
	cmd->buttons |= BUTTON_BOOST;
	cmd->buttons &= ~BUTTON_WALKING;
}


	/*
	 * Inicializar cuando comienza la exploracion.
	 *
	 * Tambien se reinicia si el bot estuvo combatiendo durante
	 * varios frames y vuelve posteriormente a explorar.
	 */
	if (
		!zeqAIExploreInitialized[clientNum]
		|| zeqAIExploreLastRunTime[clientNum] > level.time
		|| level.time
			- zeqAIExploreLastRunTime[clientNum] > 250
	) {
		zeqAIExploreInitialized[clientNum] = qtrue;

		zeqAIExploreYaw[clientNum] =
			bot->client->ps.viewangles[YAW];

		zeqAIExploreCurrentYaw[clientNum] =
			bot->client->ps.viewangles[YAW];

		zeqAIExploreCurrentVerticalMove[clientNum] =
			0.0f;

		zeqAINextExploreTurnTime[clientNum] =
			level.time
			+ 2500
			+ ( clientNum * 173 ) % 1500;

		zeqAIExploreVerticalDirection[clientNum] =
			( clientNum % 3 ) - 1;

		VectorCopy(
			bot->client->ps.origin,
			zeqAIExploreLastOrigin[clientNum]
		);

		zeqAINextExploreProgressCheck[clientNum] =
			level.time + 1200;

		zeqAIExploreEscapeUntil[clientNum] = 0;

		zeqAIExploreStrafeDirection[clientNum] =
			( clientNum % 2 ) ? 127 : -127;

		zeqAIExploreSoarUntil[clientNum] = 0;

		zeqAINextExploreSoarTime[clientNum] =
			level.time + 4000 + ( clientNum * 379 ) % 4000;

		frameMsec = 16;
	}

	zeqAIExploreLastRunTime[clientNum] = level.time;

	/*
	 * Durante una patrulla larga, usar de vez en cuando el mismo vuelo
	 * rapido que un jugador activa manteniendo Espacio. Los intervalos
	 * escalonados evitan que todos los bots despeguen a la vez.
	 */
	if (
		zeqAINextExploreSoarTime[clientNum] <= level.time
		&& zeqAIExploreEscapeUntil[clientNum] <= level.time
		&& ( bot->client->ps.states & canFly )
		&& bot->client->ps.powerLevel[plMaximum] > 0
		&& bot->client->ps.powerLevel[plFatigue]
			> bot->client->ps.powerLevel[plMaximum] * 0.25f
	) {
		zeqAIExploreSoarUntil[clientNum] =
			level.time + 1800 + ( clientNum * 157 ) % 1400;

		zeqAINextExploreSoarTime[clientNum] =
			level.time + 10000 + ( clientNum * 421 ) % 8000;
	}

	/*
	 * Cambiar periodicamente la direccion y la altura.
	 */
	if (
		zeqAINextExploreTurnTime[clientNum]
		<= level.time
	) {
		turnChoice =
			(
				level.time / 173
				+ clientNum * 37
			) % 5;

		switch ( turnChoice ) {
			case 0:
				zeqAIExploreYaw[clientNum] -= 90.0f;
				break;

			case 1:
				zeqAIExploreYaw[clientNum] -= 45.0f;
				break;

			case 2:
				zeqAIExploreYaw[clientNum] += 45.0f;
				break;

			case 3:
				zeqAIExploreYaw[clientNum] += 90.0f;
				break;

			case 4:
			default:
				zeqAIExploreYaw[clientNum] += 135.0f;
				break;
		}

		while ( zeqAIExploreYaw[clientNum] >= 360.0f ) {
			zeqAIExploreYaw[clientNum] -= 360.0f;
		}

		while ( zeqAIExploreYaw[clientNum] < 0.0f ) {
			zeqAIExploreYaw[clientNum] += 360.0f;
		}

		zeqAIExploreVerticalDirection[clientNum] =
			(
				level.time / 257
				+ clientNum * 11
			) % 3 - 1;

		zeqAINextExploreTurnTime[clientNum] =
			level.time
			+ 2500
			+ (
				level.time
				+ clientNum * 211
			) % 2501;
	}

	/*
	 * Comprobar cada 1,2 segundos si realmente avanzo.
	 */
	if (
		zeqAINextExploreProgressCheck[clientNum]
		<= level.time
	) {
		VectorSubtract(
			bot->client->ps.origin,
			zeqAIExploreLastOrigin[clientNum],
			movement
		);

		movedDistanceSquared =
			VectorLengthSquared( movement );

		/*
		 * Si avanzo menos de 48 unidades, probablemente encontro
		 * una pared o quedo atrapado.
		 */
		if (
			movedDistanceSquared
			< ( 48.0f * 48.0f )
		) {
			zeqAIExploreEscapeUntil[clientNum] =
				level.time + 1000;

			zeqAIExploreStrafeDirection[clientNum] =
				(
					(
						level.time / 199
						+ clientNum
					) % 2
				)
				? 127
				: -127;

			if (
				zeqAIExploreStrafeDirection[clientNum] > 0
			) {
				zeqAIExploreYaw[clientNum] += 90.0f;
			} else {
				zeqAIExploreYaw[clientNum] -= 90.0f;
			}

			while (
				zeqAIExploreYaw[clientNum] >= 360.0f
			) {
				zeqAIExploreYaw[clientNum] -= 360.0f;
			}

			while (
				zeqAIExploreYaw[clientNum] < 0.0f
			) {
				zeqAIExploreYaw[clientNum] += 360.0f;
			}
		}

		VectorCopy(
			bot->client->ps.origin,
			zeqAIExploreLastOrigin[clientNum]
		);

		zeqAINextExploreProgressCheck[clientNum] =
			level.time + 1200;
	}

	/*
	 * Girar progresivamente hacia la nueva direccion de exploracion.
	 * Antes se aplicaban saltos instantaneos de hasta 135 grados, lo
	 * que producia flicks y hacia perder impulso durante el boost.
	 */
	yawDifference = AngleSubtract(
		zeqAIExploreYaw[clientNum],
		zeqAIExploreCurrentYaw[clientNum]
	);

	maxYawStep =
		( zeqAIExploreEscapeUntil[clientNum] > level.time
			? 0.20f
			: 0.12f )
		* (float)frameMsec;

	if ( yawDifference > maxYawStep ) {
		yawDifference = maxYawStep;
	} else if ( yawDifference < -maxYawStep ) {
		yawDifference = -maxYawStep;
	}

	zeqAIExploreCurrentYaw[clientNum] +=
		yawDifference;

	while (
		zeqAIExploreCurrentYaw[clientNum] >= 360.0f
	) {
		zeqAIExploreCurrentYaw[clientNum] -= 360.0f;
	}

	while (
		zeqAIExploreCurrentYaw[clientNum] < 0.0f
	) {
		zeqAIExploreCurrentYaw[clientNum] += 360.0f;
	}

	cmd->angles[PITCH] =
		ANGLE2SHORT( 0.0f )
		- bot->client->ps.delta_angles[PITCH];

	cmd->angles[YAW] =
		ANGLE2SHORT(
			zeqAIExploreCurrentYaw[clientNum]
		)
		- bot->client->ps.delta_angles[YAW];

	cmd->angles[ROLL] =
		-bot->client->ps.delta_angles[ROLL];

	/*
	 * Maniobra de escape cuando queda atascado.
	 */
	if (
		zeqAIExploreEscapeUntil[clientNum]
		> level.time
	) {
		cmd->forwardmove = 127;
		cmd->rightmove =
			zeqAIExploreStrafeDirection[clientNum];

		if ( bot->client->ps.states & canFly ) {
			cmd->upmove = 127;
		} else if (
			bot->client->ps.states & canJump
		) {
			cmd->buttons |= BUTTON_JUMP;
		}

		return;
	}

	/*
	 * Patrulla normal. La entrada vertical tambien se interpola para
	 * que el vuelo no salte bruscamente entre subir, bajar y nivelarse.
	 */
	cmd->forwardmove = 127;

	if ( bot->client->ps.states & canFly ) {
		if (
			!( bot->client->ps.bitFlags & usingFlight )
		) {
			/* Despegar antes de comenzar la patrulla tridimensional. */
			desiredVerticalMove = 64.0f;
		} else {
			desiredVerticalMove =
				(float)(
					zeqAIExploreVerticalDirection[clientNum]
					* 64
				);
		}

		maxVerticalStep =
			0.22f * (float)frameMsec;

		if (
			zeqAIExploreCurrentVerticalMove[clientNum]
				< desiredVerticalMove
		) {
			zeqAIExploreCurrentVerticalMove[clientNum] +=
				maxVerticalStep;

			if (
				zeqAIExploreCurrentVerticalMove[clientNum]
					> desiredVerticalMove
			) {
				zeqAIExploreCurrentVerticalMove[clientNum] =
					desiredVerticalMove;
			}
		} else if (
			zeqAIExploreCurrentVerticalMove[clientNum]
				> desiredVerticalMove
		) {
			zeqAIExploreCurrentVerticalMove[clientNum] -=
				maxVerticalStep;

			if (
				zeqAIExploreCurrentVerticalMove[clientNum]
					< desiredVerticalMove
			) {
				zeqAIExploreCurrentVerticalMove[clientNum] =
					desiredVerticalMove;
			}
		}

		cmd->upmove =
			(int)zeqAIExploreCurrentVerticalMove[clientNum];

		if ( zeqAIExploreSoarUntil[clientNum] > level.time ) {
			/* Primero despegar; desde el frame siguiente, mantener Espacio. */
			if ( bot->client->ps.bitFlags & usingFlight ) {
				vec3_t heading,forward;
				VectorSet(heading,0,zeqAIExploreCurrentYaw[clientNum],0);
				AngleVectors(heading,forward,NULL,NULL);
				if (ZEQ_AI_ExploreClear(bot,forward,1800)) {
					cmd->upmove = 0;
					cmd->buttons |= BUTTON_JUMP;
				} else zeqAIExploreSoarUntil[clientNum]=0;
			} else {
				cmd->upmove = 127;
			}
		}
	}
}
