#ifndef ZEQ_AI_FOLLOW_H
#define ZEQ_AI_FOLLOW_H

gentity_t *AI_FindNearestTarget( gentity_t *bot );

qboolean ZEQ_AI_CanPerceiveTarget(
	gentity_t *bot,
	gentity_t *target
);

void AI_AimAtTarget(
	gentity_t *bot,
	gentity_t *target,
	usercmd_t *cmd,
	vec3_t direction
);

void AI_RunFollow(
	gentity_t *bot,
	gentity_t *target,
	usercmd_t *cmd,
	const vec3_t direction,
	qboolean allowLock
);

void ZEQ_AI_HuntFlight(gentity_t *bot,usercmd_t *cmd,const vec3_t course,qboolean urgent);
void ZEQ_AI_RunExplore(
	gentity_t *bot,
	usercmd_t *cmd
);

#endif
