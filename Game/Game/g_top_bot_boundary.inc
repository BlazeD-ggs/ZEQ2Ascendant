/* Voluntary ToP bot movement only: never rescue a fighter under knockback. */
static void ASC_TopBotBoundary(gentity_t *bot,usercmd_t *cmd) {
	playerState_t *ps=&bot->client->ps;
	vec3_t predicted,stand,outward,inward,forward,right,intent;
	float speed,horizon;
	if(!(bot->r.svFlags & SVF_BOT) || (ps->persistant[PERS_ASC_TOURNAMENT]!=1)
		|| ps->powerLevel[plKiGrabTarget]>0 || ps->timers[tmKnockback]>0 || ps->timers[tmFreeze]>0
		|| ps->powerLevel[plDamageFromMelee]>0 || ps->powerLevel[plDamageFromEnergy]>0
		|| (ps->bitFlags & (isDead|isUnconcious|isCrashed|usingZanzoken|usingMelee|isStruggling))) return;
	/* A stationary rescuer can shoot toward the edge without walking off it. */
	if(!ZEQ_AI_PowerRingAvailable()) return;
	if(VectorLengthSquared(ps->velocity)<1 && !cmd->forwardmove && !cmd->rightmove) return;
	AngleVectors(ps->viewangles,forward,right,NULL);
	VectorScale(forward,cmd->forwardmove,intent);
	VectorMA(intent,cmd->rightmove,right,intent);
	intent[2]=0;
	VectorNormalize(intent);
	speed=VectorLength(ps->velocity);
	horizon=Com_Clamp(1.2f,3.0f,speed/1800.0f);
	VectorMA(ps->origin,horizon,ps->velocity,predicted);
	VectorMA(predicted,600,intent,predicted);
	if(ZEQ_AI_PowerRingSafePoint(predicted,1200)) return;
	if(!ZEQ_AI_PowerRingThrowRoute(ps->origin,stand,outward)) {
		cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
		cmd->buttons &= ~(BUTTON_JUMP|BUTTON_BOOST);
		return;
	}
	VectorScale(outward,-1,inward);ASC_KiGrabAim(bot,cmd,inward);
	cmd->forwardmove=127;cmd->rightmove=0;
	cmd->buttons &= ~(BUTTON_JUMP|BUTTON_BOOST);
}
