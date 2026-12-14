#include "../../Shared/ascendant_tournament.h"

static qboolean CG_TournamentFighterOrigin(int client,vec3_t origin,float *yaw) {
	const playerState_t *ps=&cg.predictedPlayerState;
	centity_t *actor;
	if(client<0||client>=cgs.maxclients||!cgs.clientinfo[client].infoValid) return qfalse;
	if(client==ps->clientNum) {
		VectorCopy(ps->origin,origin);
		if(yaw)*yaw=ps->viewangles[YAW];
		return qtrue;
	}
	actor=&cg_entities[client];
	if(!actor->currentValid||actor->currentState.eType!=ET_PLAYER) return qfalse;
	VectorCopy(actor->lerpOrigin,origin);
	if(yaw)*yaw=actor->lerpAngles[YAW];
	if(DistanceSquared(origin,actor->currentState.pos.trBase)>512*512)
		VectorCopy(actor->currentState.pos.trBase,origin);
	return qtrue;
}

static qboolean CG_TournamentSetShot(const vec3_t focus,const vec3_t eye,int actor,float fov) {
	vec3_t look;
	ASC_ResolveCameraClip(focus,eye,actor,cg.refdef.vieworg);
	VectorSubtract(focus,cg.refdef.vieworg,look);
	if(VectorLengthSquared(look)<1)return qfalse;
	vectoangles(look,cg.refdefViewAngles);
	cg.ascendantCameraFov=fov;
	cg.renderingThirdPerson=qtrue;
	cg.ascendantActiveCamera=11;
	return qtrue;
}

static qboolean CG_TournamentVictoryView(const char *info) {
	vec3_t origin,focus,eye;
	int champ,elapsed,start;
	float yaw,angle,t,range,height,fov;
	champ=atoi(Info_ValueForKey(info,"champ"));
	start=atoi(Info_ValueForKey(info,"cstart"));
	elapsed=cg.time-start;
	if(start<=0||elapsed<0||elapsed>=ASC_TOURNAMENT_VICTORY_SHOTS
		|| !CG_TournamentFighterOrigin(champ,origin,&yaw))return qfalse;

	VectorCopy(origin,focus);
	if(elapsed<3600) {
		t=elapsed/3600.0f;
		angle=-35+28*t;
		range=102-16*t;
		height=4+2*t;
		focus[2]+=36;
		fov=60;
	}else if(elapsed<8200) {
		t=(elapsed-3600)/4600.0f;
		angle=40+110*t;
		range=128+26*t;
		height=-8+28*t;
		focus[2]+=14;
		fov=60;
	}else {
		t=(elapsed-8200)/(float)(ASC_TOURNAMENT_VICTORY_SHOTS-8200);
		angle=175+62*t;
		range=186+138*t;
		height=35+82*t;
		focus[2]+=5;
		fov=69;
	}
	angle=DEG2RAD(yaw+angle);
	VectorSet(eye,focus[0]+cos(angle)*range,focus[1]+sin(angle)*range,focus[2]+height);
	return CG_TournamentSetShot(focus,eye,champ,fov);
}

static qboolean CG_TournamentPresentationView(void) {
	const char *info;
	vec3_t a,b,axis,side,focus,eye;
	int phase,first,second,elapsed,shot,start;
	float separation,t,range,fov;
	qboolean spectator=CG_IsSpectating();
	if(cgs.gametype!=GT_TOURNAMENT||CG_IsPhotoCamera())return qfalse;
	if(spectator&&cg.ascendantSpectatorCameraMode!=1)return qfalse;
	info=CG_ConfigString(CS_ASCENDANT_TOURNAMENT);
	if(!atoi(Info_ValueForKey(info,"active")))return qfalse;
	phase=atoi(Info_ValueForKey(info,"phase"));
	if(phase==ASC_TOURNEY_CHAMPION)return CG_TournamentVictoryView(info);
	first=atoi(Info_ValueForKey(info,"a"));
	second=atoi(Info_ValueForKey(info,"b"));
	if(phase==ASC_TOURNEY_INTRO) {
		elapsed=ASC_TOURNAMENT_COUNTDOWN-(atoi(Info_ValueForKey(info,"end"))-cg.time);
		if(!spectator&&cg.predictedPlayerState.clientNum!=first
			&&cg.predictedPlayerState.clientNum!=second)return qfalse;
	}else if(phase==ASC_TOURNEY_FIGHT&&spectator) {
		start=atoi(Info_ValueForKey(info,"start"));
		if(start<=0||cg.time-start>=ASC_TOURNAMENT_OPENING_SHOT)return qfalse;
		elapsed=ASC_TOURNAMENT_COUNTDOWN+cg.time-start;
	}else return qfalse;
	if(!CG_TournamentFighterOrigin(first,a,NULL)||!CG_TournamentFighterOrigin(second,b,NULL))return qfalse;
	VectorSubtract(b,a,axis);
	axis[2]=0;
	separation=VectorNormalize(axis);
	if(separation<32) {
		VectorSet(axis,1,0,0);
	}
	VectorSet(side,-axis[1],axis[0],0);
	shot=elapsed<3500?0:elapsed<7000?1:2;
	if(shot<2) {
		t=Com_Clamp(0,1,(elapsed-shot*3500)/3500.0f);
		if(shot==0) VectorCopy(a,focus); else VectorCopy(b,focus);
		focus[2]+=20;
		VectorMA(focus,(shot==0?1:-1)*(68-14*t),axis,eye);
		VectorMA(eye,28-12*t,side,eye);
		eye[2]+=4;
		fov=57;
	}else {
		t=Com_Clamp(0,1,(elapsed-7000)/4800.0f);
		VectorAdd(a,b,focus);
		VectorScale(focus,.5f,focus);
		focus[2]+=12;
		range=Com_Clamp(108,1200,separation*.94f+32);
		VectorMA(focus,range+18*t,side,eye);
		VectorMA(eye,-22+38*t,axis,eye);
		eye[2]+=24+14*t;
		fov=72;
	}
	return CG_TournamentSetShot(focus,eye,cg.predictedPlayerState.clientNum,fov);
}
