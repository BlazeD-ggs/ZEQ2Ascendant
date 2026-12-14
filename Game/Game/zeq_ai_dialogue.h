#ifndef ZEQ_AI_DIALOGUE_H
#define ZEQ_AI_DIALOGUE_H

typedef enum {
	ZEQ_AI_DIALOGUE_ORDER_NONE = 0,
	ZEQ_AI_DIALOGUE_ORDER_FOLLOW,
	ZEQ_AI_DIALOGUE_ORDER_WAIT,
	ZEQ_AI_DIALOGUE_ORDER_HELP,
	ZEQ_AI_DIALOGUE_ORDER_POWER_STRUGGLE,
	ZEQ_AI_DIALOGUE_ORDER_TRANSFORM,
	ZEQ_AI_DIALOGUE_ORDER_FLEE_RECOVER
} zeqAIDialogueOrder_t;

/*
 * Umbrales usados por la memoria social durante la selección
 * automática de objetivos.
 */
#define ZEQ_AI_DIALOGUE_ALLY_SCORE 25
#define ZEQ_AI_DIALOGUE_HOSTILE_SCORE -8

/*
 * Recibe un mensaje escrito por un jugador humano.
 * Si menciona a un bot, programa una respuesta social.
 */
void ZEQ_AI_DialogueOnPlayerChat(
	gentity_t *speaker,
	const char *text
);

/*
 * Ejecuta las respuestas pendientes del bot.
 * Debe llamarse una vez por frame desde ZEQ_AI_RunClient().
 */
void ZEQ_AI_DialogueRun(
	gentity_t *bot
);

/*
 * Sustituye una respuesta local pendiente por texto generado por el
 * puente LLM externo. La solicitud y el cliente deben coincidir con
 * una petición todavía vigente; el texto nunca puede ejecutar acciones.
 */
qboolean ZEQ_AI_DialogueQueueExternalReply(
	int requestId,
	int botClientNum,
	const char *text,
	int delayMs
);

/*
 * Permite que un bot herido solicite apoyo a sus aliados cuando
 * detecta a un agresor real.
 */
void ZEQ_AI_DialogueConsiderHelpRequest(
	gentity_t *bot,
	gentity_t *attacker
);

/* Anuncia una persecucion por vuelo o la rara decision de perdonar al rival. */
void ZEQ_AI_DialogueAnnounceFleePursuit(
	gentity_t *bot,
	qboolean spare
);

/*
 * Devuelve al jugador que desafio directamente al bot.
 * El resultado solo es valido mientras el desafio siga vigente.
 */
gentity_t *ZEQ_AI_DialogueRequestedTarget(
	gentity_t *bot
);

/*
 * Devuelve una orden social vigente.
 * En FOLLOW, issuer recibe al jugador que debe acompañar.
 */
zeqAIDialogueOrder_t ZEQ_AI_DialogueGetOrder(
	gentity_t *bot,
	gentity_t **issuer
);

/*
 * Finaliza solamente la orden social vigente. La memoria,
 * relación e idioma del jugador se conservan.
 */
void ZEQ_AI_DialogueClearOrder(
	gentity_t *bot
);

/*
 * Devuelve la relación persistente del perfil del bot con el
 * jugador indicado, en el rango -100 a 100.
 *
 * Esta consulta restaura la memoria desde disco cuando sea
 * necesario, pero no cuenta como una interacción nueva.
 */
int ZEQ_AI_DialogueRelationshipScore(
	gentity_t *bot,
	gentity_t *player
);

/*
 * Limpia el estado social almacenado para un cliente.
 */
void ZEQ_AI_DialogueClear(
	gentity_t *bot
);

void ZEQ_AI_DialogueUltimateAlert(gentity_t *bot);
void ZEQ_AI_DialogueTruceAlert(gentity_t *bot);
qboolean ZEQ_AI_DialogueSocialIdle(gentity_t *bot);
qboolean ZEQ_AI_DialogueHelpActive(gentity_t *bot);
#endif
