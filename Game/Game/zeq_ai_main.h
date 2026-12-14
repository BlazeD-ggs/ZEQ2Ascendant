#ifndef ZEQ_AI_MAIN_H
#define ZEQ_AI_MAIN_H

void ZEQ_AI_RunClient( gentity_t *bot );
void ZEQ_AI_NotifyDamageImpact( int victimNum, int attackerNum );
void ZEQ_AI_RecordMeleeLaunch(int victim,int attacker);

/*
 * Reinicia la recuperación temporal al aparecer o reaparecer.
 * Un bot recién creado ya tiene vida, fatiga y Ki completos.
 */
void ZEQ_AI_ResetForSpawn( gentity_t *bot );

/*
 * Permite que otros modulos consulten si el bot se encuentra
 * dentro de la secuencia de recuperacion postcombate.
 */
qboolean ZEQ_AI_IsRecovering(
	const gentity_t *bot
);

/* Cancela una retirada activa y obliga al bot capturado a combatir durante
 * al menos cinco segundos antes de poder volver a huir. */
void ZEQ_AI_OnSoarCaptured( gentity_t *bot );
void ZEQ_AI_OnSoarPursuitExpired( gentity_t *bot, gentity_t *pursuer );
qboolean ZEQ_AI_IsFleeing( const gentity_t *bot );
void G_BeginSoarPursuit( gentity_t *fugitive, gentity_t *pursuer );

#endif
