/* Cooperative orders are team authority, never inferred from friendliness.
 * POWER_STRUGGLE is an offensive challenge and remains usable with rivals. */
static qboolean ZEQ_AI_OrderNeedsAlly(zeqAIDialogueOrder_t order) {
	return order==ZEQ_AI_DIALOGUE_ORDER_FOLLOW || order==ZEQ_AI_DIALOGUE_ORDER_HELP
		|| order==ZEQ_AI_DIALOGUE_ORDER_WAIT || order==ZEQ_AI_DIALOGUE_ORDER_TRANSFORM
		|| order==ZEQ_AI_DIALOGUE_ORDER_FLEE_RECOVER;
}
