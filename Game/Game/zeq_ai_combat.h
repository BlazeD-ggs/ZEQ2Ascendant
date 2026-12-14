#ifndef ZEQ_AI_COMBAT_H
#define ZEQ_AI_COMBAT_H

void ZEQ_AI_RecordCrashDirection( int victimNum, int attackerNum, int direction );
void ZEQ_AI_ClearCrashHistory( int clientNum );

qboolean ZEQ_AI_CanSpendDefensiveZ(gentity_t *bot, qboolean emergency);
void ZEQ_AI_MarkDefensiveZ(gentity_t *bot);

void ZEQ_AI_CombatRecordPowerFire( int clientNum, int skill, qboolean alternate );
void ZEQ_AI_CancelAbandonedPower( gentity_t *bot, usercmd_t *cmd );

qboolean ZEQ_AI_ChargeNextTier(const playerState_t *ps, usercmd_t *cmd);

void ZEQ_AI_CombatReset(
    gentity_t *bot
);

qboolean ZEQ_AI_TryGroundFinisher(
    gentity_t *bot, gentity_t *target, usercmd_t *cmd
);

void ZEQ_AI_RunCombat(
    gentity_t *bot,
    gentity_t *target,
    usercmd_t *cmd,
    const vec3_t direction
);

/* Enlaza la captura de vuelo con Zanzoken + persecución aunque la víctima
 * toque el suelo y su contador normal de knockback termine inmediatamente. */
void ZEQ_AI_BeginSoarCaptureCombo(
    gentity_t *bot,
    gentity_t *target
);

/*
 * Ejecuta una invitación social a choque de poderes.
 *
 * Devuelve qtrue mientras la secuencia consume el frame.
 * Devuelve qfalse cuando terminó, expiró o el bot no dispone
 * de una técnica compatible.
 */
qboolean ZEQ_AI_RunPowerStruggleChallenge(
    gentity_t *bot,
    gentity_t *partner,
    usercmd_t *cmd
);

/*
 * Cancela únicamente un desafío social pendiente. Las
 * oportunidades espontáneas de combate no se modifican.
 */
void ZEQ_AI_CancelPowerStruggleChallenge(
    gentity_t *bot
);

#endif
