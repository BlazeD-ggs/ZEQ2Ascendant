static void CG_ManualTierCamera(void) {
	const playerState_t *ps = &cg.predictedPlayerState;
	int duration = abs(ps->powerLevel[plTierShot]);
	int remaining = ps->timers[tmTransform];
	float phase, blend, bodyYaw, eyeYaw, targetYaw, range, height, facing, normalFov;
	vec3_t anchor, oldEye, desired, forward, focus, look, angles;

	if (!duration || remaining <= 1 || CG_IsSpectating() || CG_IsPhotoCamera()
		|| ps->bitFlags & (isDead | isUnconcious | isCrashed)) return;
	phase = Com_Clamp(0, 1, 1.0f - (float)remaining / duration);
	blend = (duration - remaining) / 480.0f;
	if (remaining / 300.0f < blend) blend = remaining / 300.0f;
	blend = Com_Clamp(0, 1, blend);
	blend = blend * blend * (3.0f - 2.0f * blend);
	if (blend <= 0) return;

	VectorCopy(ps->origin, anchor);
	anchor[2] += 8;
	VectorSubtract(cg.refdef.vieworg, anchor, oldEye);
	range = sqrt(oldEye[0] * oldEye[0] + oldEye[1] * oldEye[1]);
	bodyYaw = ps->viewangles[YAW];
	eyeYaw = range > 1 ? atan2(oldEye[1], oldEye[0]) * (180.0f / M_PI) : bodyYaw;
	/* Arc around the fighter rather than linearly passing through the model.
	 * Preserve a front-facing player's side of the orbit. */
	facing = AngleSubtract(eyeYaw, bodyYaw);
	targetYaw = bodyYaw + (facing < 0 ? -1 : 1) * (28.0f - 23.0f * phase);
	VectorSet(angles, 0, eyeYaw + blend * AngleSubtract(targetYaw, eyeYaw), 0);
	AngleVectors(angles, forward, NULL, NULL);
	range = range + blend * (98.0f - 18.0f * phase - range);
	height = oldEye[2] + blend * (22.0f + 10.0f * phase - oldEye[2]);
	VectorMA(anchor, range, forward, desired);
	desired[2] += height;
	ASC_ResolveCameraClip(anchor, desired, ps->clientNum, cg.refdef.vieworg);
	VectorCopy(ps->origin, focus);
	focus[2] += 12 + ps->viewheight * 0.55f;
	VectorSubtract(focus, cg.refdef.vieworg, look);
	if (VectorLengthSquared(look) > 1) {
		vectoangles(look, angles);
		cg.refdefViewAngles[PITCH] += blend * AngleSubtract(angles[PITCH], cg.refdefViewAngles[PITCH]);
		cg.refdefViewAngles[YAW] += blend * AngleSubtract(angles[YAW], cg.refdefViewAngles[YAW]);
		cg.refdefViewAngles[ROLL] *= 1 - blend;
	}
	normalFov = cg_ascendantCameraMode.integer == 0 ? cg_ascendantFirstPersonFov.value
		: ps->lockedTarget > 0 ? cg_lockedFov.value : cg_thirdPersonFov.value;
	cg.ascendantCameraFov = Com_Clamp(25, 145, normalFov + blend * (52 - normalFov));
	cg.ascendantActiveCamera = 10;
}
