/* Only submitted geometry moves. Keep the snapshot origin and the camera
 * anchor unchanged for prediction, aim, attachments used by physics and HUD. */
static void CG_AirRibbon(const vec3_t start,const vec3_t end,const vec3_t side,
	float width,int startAlpha,int endAlpha) {
	polyVert_t verts[4];
	int i;
	VectorMA(start,width,side,verts[0].xyz);
	VectorMA(start,-width,side,verts[1].xyz);
	VectorMA(end,-width,side,verts[2].xyz);
	VectorMA(end,width,side,verts[3].xyz);
	for (i=0;i<4;i++) {
		verts[i].st[0]=verts[i].st[1]=0;
		verts[i].modulate[0]=182;
		verts[i].modulate[1]=221;
		verts[i].modulate[2]=255;
		verts[i].modulate[3]=i<2 ? startAlpha : endAlpha;
	}
	trap_R_AddPolyToScene(cgs.media.ascAirRibbonShader,4,verts);
}

static void CG_TransformWave(centity_t *cent) {
	float progress, radius;
	vec3_t a,b,side;
	int segment, opacity;
	if (!(cent->currentState.eFlags & EF_TRANSFORM_WAVE)) {
		cent->pe.ascWaveVisible=qfalse;
		return;
	}
	if (!cent->pe.ascWaveVisible) {
		cent->pe.ascWaveStarted=cg.time;
		cent->pe.ascWaveVisible=qtrue;
	}
	progress=(cg.time-cent->pe.ascWaveStarted)/650.0f;
	if (progress<0 || progress>=1 || !cgs.media.ascAirRibbonShader) return;
	radius=40+(ASC_TRANSFORM_WAVE_RADIUS-40)*progress;
	opacity=(int)(130*(1-progress));
	VectorSet(side,0,0,1);
	for (segment=0;segment<32;segment++) {
		float angle=segment*(2*M_PI/32.0f), next=(segment+1)*(2*M_PI/32.0f);
		VectorCopy(cent->lerpOrigin,a);
		VectorCopy(a,b);
		a[0]+=cos(angle)*radius;
		a[1]+=sin(angle)*radius;
		b[0]+=cos(next)*radius;
		b[1]+=sin(next)*radius;
		CG_AirRibbon(a,b,side,3+3*progress,opacity,opacity);
	}
}

static void CG_FlightAppearance(centity_t *cent,refEntity_t *body,qboolean firstPerson,qboolean corpse) {
	entityState_t *state=&cent->currentState;
	int flags=state->playerBitFlags, i, count;
 qboolean arrival=(state->eFlags & EF_ZANZOKEN_DRIFT)!=0;
	int pose=state->legsAnim & ~ANIM_TOGGLEBIT;
	qboolean kiPose=(flags & usingAlter) &&
		(pose==ANIM_KI_CHARGE || pose==ANIM_PL_UP || pose==ANIM_IDLE);
	float speed, hoverGoal=0, gain, phase;
	vec3_t velocity, right, up, start, middle, end, side, tangent, view;

	if (corpse) return;
	CG_TransformWave(cent);
	VectorCopy(state->pos.trDelta,velocity);
	speed=VectorNormalize(velocity);
	if (!(flags & usingFlight) || flags & (atopGround|isDead|isUnconcious|isCrashed|usingZanzoken|isStruggling)) {
		cent->pe.ascHoverBlend=0;
		return;
	}
	if (!(flags & (usingSoar|usingWeapon|isTransforming|isPreparing|keyTierUp|keyTierDown))
		&& !(state->eFlags & EF_TRANSFORM_BRACE)
		&& state->weaponstate==WEAPON_READY
		&& ((flags & usingBlock) || (!(flags & usingMelee)
			&& (pose==ANIM_FLY_IDLE || pose==ANIM_IDLE_LOCKED || pose==ANIM_BATTLE_READY_IDLE || pose==ANIM_BATTLE_READY_HOVER || kiPose))))
		hoverGoal=1-Com_Clamp(0,1,(speed-20)/90);
	gain=Com_Clamp(0,1,cg.frametime*.007f);
	cent->pe.ascHoverBlend+=gain*(hoverGoal-cent->pe.ascHoverBlend);
	if (!firstPerson) {
		phase=cg.time*.0021f+state->clientNum*.73f;
		body->origin[2]+=cent->pe.ascHoverBlend*(sin(phase)*3.8f+sin(phase*.5f)*.7f);
	}
	if (speed<(arrival?15:175) || !cgs.media.ascAirRibbonShader || (flags & isTransforming)) return;
	gain=arrival?Com_Clamp(0,1,speed/ASC_ZANZOKEN_DRIFT_SPEED):Com_Clamp(0,1,(speed-175)/700);
	PerpendicularVector(right,velocity);
	CrossProduct(velocity,right,up);
	count=arrival || (flags & usingSoar) ? 10 : 7;
	for (i=0;i<count;i++) {
		float angle=i*2.39996f, dist=24+9*(i%4), length=25+62*gain;
		float travel=((cg.time+i*83)%560)/560.0f;
		int alpha=(int)((arrival?(35+90*gain)*Com_Clamp(0,1,speed/100):(22+54*gain))*sin(travel*M_PI));
		VectorMA(cent->lerpOrigin,32-(58+length)*travel,velocity,start);
		VectorMA(start,cos(angle)*dist,right,start);
		VectorMA(start,sin(angle)*dist,up,start);
		VectorMA(start,-length*.38f,velocity,middle);
		VectorMA(middle,4*cos(angle),right,middle);
		VectorMA(middle,4*sin(angle),up,middle);
		VectorMA(middle,-length*.62f,velocity,end);
		VectorSubtract(end,start,tangent);
		VectorSubtract(cg.refdef.vieworg,start,view);
		CrossProduct(tangent,view,side);
		if (VectorNormalize(side)==0) VectorCopy(right,side);
		CG_AirRibbon(start,middle,side,.65f+gain,0,alpha);
		CG_AirRibbon(middle,end,side,.65f+gain,alpha,0);
	}
}
