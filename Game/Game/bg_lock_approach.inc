/* Remove residual tangential velocity only for deliberate straight approach.
 * Shared by prediction and server/bots; collisions still use StepSlideMove. */
static void PM_LockApproach(void) {
 vec3_t d;float distance,speed,limit,z=pm->ps->velocity[2];qboolean ground;
 if(pm->ps->pm_type!=PM_NORMAL||pm->cmd.forwardmove<=0||pm->cmd.rightmove||pm->cmd.upmove
  ||pm->ps->lockedTarget<=0||!pm->ps->lockedPosition||pm->ps->timers[tmLockSightLoss]>0
  ||pm->ps->timers[tmKnockback]>0||pm->ps->timers[tmFreeze]>0||pm->ps->timers[tmImpede]>0
  ||pm->ps->timers[tmTransform]
  ||(pm->ps->bitFlags&(usingSoar|usingZanzoken|isGuiding|usingWeapon|isDead|isUnconcious|isCrashed|isStruggling)))return;
 if((pm->ps->bitFlags&usingMelee)&&pm->ps->powerups[PW_DRIFTING]!=1 && !BG_DownChargeActive(pm->ps))return;
 VectorSubtract(*pm->ps->lockedPosition,pm->ps->origin,d);
 ground=!(pm->ps->bitFlags&usingFlight);
 if(ground){if(fabs(d[2])>64)return;d[2]=0;}
 distance=VectorNormalize(d);if((distance>256 && !BG_DownChargeActive(pm->ps))||distance<1||pml.frametime<=0)return;
 speed=ground?sqrt(pm->ps->velocity[0]*pm->ps->velocity[0]+pm->ps->velocity[1]*pm->ps->velocity[1]):VectorLength(pm->ps->velocity);
 limit=(distance-60)*.45f/pml.frametime;if(limit<0)limit=0;if(speed>limit)speed=limit;
 VectorScale(d,speed,pm->ps->velocity);if(ground)pm->ps->velocity[2]=z;
}
