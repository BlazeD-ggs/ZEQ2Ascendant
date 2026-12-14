/* Render the server's timing window as a wave at the actual collision. */
void CG_DrawClashPulse(void) {
	const playerState_t *ps=&cg.snap->ps;
	entityState_t *shot;
	refEntity_t ring;
	int elapsed;
	float phase,distance;
	if (!(ps->bitFlags & isStruggling) || (ps->pm_flags & PMF_FOLLOW)
		|| ps->persistant[PERS_TEAM]==TEAM_SPECTATOR) return;
	shot=CG_LocalClashShot(ps);
	if(!shot) return;
	elapsed=cg.time-(shot->time-ASC_CLASH_WINDOW_MS);
	if(elapsed<0 || elapsed>2*ASC_CLASH_WINDOW_MS) return;
	phase=elapsed/(2.0f*ASC_CLASH_WINDOW_MS);
	memset(&ring,0,sizeof(ring));
	ring.reType=RT_SPRITE;
	ring.customShader=cgs.media.powerStruggleShockwaveEffectShader;
	BG_EvaluateTrajectory(shot,&shot->pos,cg.time,ring.origin);
	distance=Distance(cg.refdef.vieworg,ring.origin);
	/* Keep the same angular prominence across near and wide cuts. */
	ring.radius=Com_Clamp(28,1600,distance*.026f)+phase*Com_Clamp(132,3700,distance*.068f);
	ring.shaderRGBA[0]=185; ring.shaderRGBA[1]=230; ring.shaderRGBA[2]=255;
	ring.shaderRGBA[3]=255*(1-phase);
	trap_R_AddRefEntityToScene(&ring);
}
