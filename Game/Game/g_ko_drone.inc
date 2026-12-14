/* A private portal expands only the KO owner's snapshot PVS. The physical
 * fighter never moves or becomes spectator/invulnerable. */
typedef struct {
	gentity_t *portal;
	int session, spawn, lastRequest;
} ascKODrone_t;
static ascKODrone_t ascKODrones[MAX_CLIENTS];

static qboolean ASC_KODroneAllowed(gentity_t *ent) {
	return ent && ent->inuse && ent->client
		&& ent->client->pers.connected == CON_CONNECTED
		&& ent->client->sess.sessionTeam != TEAM_SPECTATOR
		&& !(ent->client->ps.pm_flags & PMF_FOLLOW)
		&& BG_TournamentIsKnockedOut(&ent->client->ps)
		&& !(ent->client->ps.bitFlags & isDead)
		&& ent->client->ps.powerLevel[plKiGrabOwner] <= 0;
}
static void ASC_KODroneClear(int client) {
	ascKODrone_t *s=&ascKODrones[client];
	if(s->portal && s->portal->inuse && s->portal->classname
		&& !strcmp(s->portal->classname,"asc_ko_drone")) G_FreeEntity(s->portal);
	memset(s,0,sizeof(*s));
}
void G_KODroneInit(void) {memset(ascKODrones,0,sizeof(ascKODrones));}
void G_KODroneFrame(void) {
	int i;ascKODrone_t *s;
	for(i=0;i<level.maxclients;i++) {
		s=&ascKODrones[i];if(!s->portal) continue;
		if(!ASC_KODroneAllowed(&g_entities[i])
			|| s->session!=level.clients[i].pers.enterTime
			|| s->spawn!=level.clients[i].ps.persistant[PERS_SPAWN_COUNT]
			|| level.time-s->lastRequest>1500 || level.time<s->lastRequest) {
			ASC_KODroneClear(i);continue;
		}
		G_SetOrigin(s->portal,level.clients[i].ps.origin);
		trap_LinkEntity(s->portal);
	}
}
void G_KODroneCommand(gentity_t *ent) {
	char arg[64];int i,client=(int)(ent-g_entities);
	vec3_t requested,start,delta;float step;trace_t tr;
	static vec3_t mins={-4,-4,-4},maxs={4,4,4};
	ascKODrone_t *s;
	if(client<0 || client>=level.maxclients) return;
	s=&ascKODrones[client];trap_Argv(1,arg,sizeof(arg));
	if(strcmp(arg,"1") || !ASC_KODroneAllowed(ent)) {ASC_KODroneClear(client);return;}
	if(trap_Argc()!=5) return;
	if(s->portal && level.time-s->lastRequest<100) return;
	for(i=0;i<3;i++) {
		trap_Argv(i+2,arg,sizeof(arg));requested[i]=atof(arg);
		if(Q_isnan(requested[i])) return;
	}
	VectorSubtract(requested,ent->client->ps.origin,delta);
	if(VectorLengthSquared(delta)>4000.0f*4000.0f) return;
	if(!s->portal) {
		VectorCopy(ent->client->ps.origin,start);start[2]+=24;
		s->portal=G_Spawn();s->portal->classname="asc_ko_drone";
		s->portal->s.eType=ET_GENERAL;
		s->portal->r.svFlags=SVF_PORTAL|SVF_SINGLECLIENT;
		s->portal->r.singleClient=client;
		s->session=ent->client->pers.enterTime;
		s->spawn=ent->client->ps.persistant[PERS_SPAWN_COUNT];
		s->lastRequest=level.time;
	} else VectorCopy(s->portal->s.origin2,start);
	/* Bound snapshot travel by this fighter's fastest normal flight. The
	 * owner/body radius above remains authoritative on maps of any size. */
	step=Com_Clamp(100,500,level.time-s->lastRequest)*0.001f
		*BG_FighterMoveSpeed(&ent->client->ps)*BG_FlightSpeedFactor(qtrue,0)+32;
	VectorSubtract(requested,start,delta);
	if(VectorLength(delta)>step) {VectorNormalize(delta);VectorMA(start,step,delta,requested);}
	trap_Trace(&tr,start,mins,maxs,requested,client,MASK_DEADSOLID);
	if(tr.startsolid || tr.allsolid) VectorCopy(start,tr.endpos);
	VectorCopy(tr.endpos,s->portal->s.origin2);
	G_SetOrigin(s->portal,ent->client->ps.origin);
	s->lastRequest=level.time;trap_LinkEntity(s->portal);
}
