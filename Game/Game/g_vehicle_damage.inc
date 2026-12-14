/* Reusable destructible vehicle component. The owner supplies a persistent
 * crew array (-1 for vacant) and drives ejection/repair in its own frame. */
typedef struct {
    float durability,crewFraction;
    int respawnMs;
} vehicleProfile_t;

typedef struct vehicleHull_s {
    const vehicleProfile_t *profile;
    int *crew,capacity;
    float remaining;
    int destroyedAt,readyAt;
    int stormFrame,stormPulse;
} vehicleHull_t;

static void VehicleReset(gentity_t *body,vehicleHull_t *h,const vehicleProfile_t *profile,
                         int *crew,int capacity) {
    body->vehicleHull=h;
    h->profile=profile;
    h->crew=crew;
    h->capacity=capacity;
    h->remaining=profile->durability;
    h->destroyedAt=h->readyAt=0;
    h->stormFrame=-1;h->stormPulse=0;
    body->s.angles2[1]=100;
    body->s.time=0;
    body->s.otherEntityNum2=0;
}

static int VehicleRepresentative(vehicleHull_t *h) {
    int i;
    for(i=h->capacity-1;i>=0;i--){
        int n=h->crew[i];
        if(n>=0 && n<level.maxclients && g_entities[n].inuse &&
           level.clients[n].pers.connected==CON_CONNECTED)return n;
    }
    return -1;
}

/* -1 means ordinary targeting. MAX_CLIENTS consumes an invalid hull lock. */
int G_VehicleLock(int viewer,const vec3_t start,const vec3_t end) {
    trace_t tr;
    vehicleHull_t *h;
    int id;
    trap_Trace(&tr,start,NULL,NULL,end,viewer,MASK_SHOT);
    if(tr.entityNum<MAX_CLIENTS || tr.entityNum>=ENTITYNUM_WORLD)return -1;
    h=g_entities[tr.entityNum].vehicleHull;
    if(!h)return -1;
    id=VehicleRepresentative(h);
    if(h->readyAt || id<0 || id==viewer || ZEQ_AI_AreAllies(&g_entities[viewer],&g_entities[id]))return MAX_CLIENTS;
    return id;
}

/* Called once per occupied seat per server frame, even without usercmds.
 * Incoming energy includes the BR storm and any hit pending at boarding. */
static void VehicleResolveDamage(gentity_t *p) {
    playerState_t *ps=&p->client->ps;
    int seq;
    if(ps->bitFlags&(isDead|isUnconcious))return;
    if((ps->eFlags&EF_TRANSFORM_WAVE) && ps->timers[tmTransform]<=1 &&
       level.time>=p->client->pers.ascTransformGraceUntil)ps->eFlags&=~EF_TRANSFORM_WAVE;
    if(ps->powerLevel[plHealth]>0 && !ps->powerLevel[plDamageFromMelee] &&
       !ps->powerLevel[plDamageFromEnergy] && !ps->powerLevel[plDamageGeneric])return;
    seq=ps->eventSequence;
    if(PM_ApplyRiderDamage(ps))p->client->pers.profileTookDamage=qtrue;
    if(seq!=ps->eventSequence){
        p->eventTime=level.time;
        ClientEvents(p,seq);
    }
}

/* Both sources use the same replicated integrity, wreck and repair state.
 * Only enemy fire transmits a fraction of the loss to the crew. */
static float VehicleHitHull(gentity_t *body,float energy,int source) {
    vehicleHull_t *h=body->vehicleHull;
    float loss;
    loss=Com_Clamp(0,h->remaining,energy);
    h->remaining-=loss;
    body->s.angles2[1]=h->remaining>0 ? Com_Clamp(1,100,100*h->remaining/h->profile->durability) : 0;
    if(h->remaining<=0){
        h->destroyedAt=level.time;
        h->readyAt=level.time+h->profile->respawnMs;
        body->s.time=level.time;
        body->r.contents=0;
        body->s.solid=0;
        trap_LinkEntity(body);
        G_LogPrintf("Vehicle destroyed %i by %i\n",body->s.number,source);
    }
    return loss;
}

void G_VehicleDamage(gentity_t *body,gentity_t *attacker,float energy) {
    vehicleHull_t *h=body->vehicleHull;
    int i,id;
    float loss;
    if(body->s.time2==SKY_CLIP && body->parent)body=body->parent;
    if(!h || h->readyAt || energy<=0 || level.intermissionQueued || level.intermissiontime ||
       !attacker || !attacker->inuse || !attacker->client)return;
    id=VehicleRepresentative(h);
    if(id<0 || attacker==&g_entities[id] || ZEQ_AI_AreAllies(attacker,&g_entities[id]) ||
       ZEQ_AI_RoundsInputLocked(attacker) || ASC_TournamentInputLocked(attacker->s.number))return;
    loss=VehicleHitHull(body,energy,attacker->s.number);
    for(i=0;i<h->capacity;i++){
        int n=h->crew[i],damage;
        gentity_t *p;
        playerState_t *ps;
        if(n<0 || n>=level.maxclients)continue;
        p=&g_entities[n];
        if(!p->inuse || !p->client || (p->flags&FL_GODMODE) || p->client->noclip ||
           p==attacker || ZEQ_AI_AreAllies(p,attacker))continue;
        ps=&p->client->ps;
        if((ps->eFlags&(EF_SPAWN_PROTECTED|EF_TRANSFORM_WAVE)) ||
           (ps->bitFlags&(isDead|isUnconcious)) || ps->powerLevel[plHealth]<=0)continue;
        damage=(int)(ps->powerLevel[plMaximum]*h->profile->crewFraction*(loss/h->profile->durability)+.5f);
        if(damage<1)continue;
        ps->persistant[PERS_ATTACKER]=attacker->s.number;
        p->client->lasthurt_client=attacker->s.number;
        p->client->pers.profileTookDamage=qtrue;
        ps->bitFlags|=isUnsafe;ps->timers[tmSafe]=0;
        ZEQ_AI_RoundsRecordDamageSource(n,attacker->s.number);
        ps->powerLevel[plHealth]=damage>=ps->powerLevel[plHealth]?0:ps->powerLevel[plHealth]-damage;
        if(!ps->powerLevel[plHealth])VehicleResolveDamage(p);
    }
}

static qboolean VehiclePadClear(gentity_t *body,const vec3_t pad) {
    trace_t tr;
    int i;
    trap_Trace(&tr,pad,body->r.mins,body->r.maxs,pad,body->s.number,MASK_PLAYERSOLID);
    if(tr.startsolid || tr.allsolid || tr.fraction<1)return qfalse;
    for(i=0;i<level.maxclients;i++){
        vec3_t d;
        if(!g_entities[i].inuse || level.clients[i].pers.connected!=CON_CONNECTED ||
           level.clients[i].sess.sessionTeam==TEAM_SPECTATOR)continue;
        VectorSubtract(level.clients[i].ps.origin,pad,d);
        if(d[0]>=body->r.mins[0]-32 && d[0]<=body->r.maxs[0]+32 &&
           d[1]>=body->r.mins[1]-32 && d[1]<=body->r.maxs[1]+32 &&
           d[2]>=body->r.mins[2]-48 && d[2]<=body->r.maxs[2]+48)return qfalse;
    }
    return qtrue;
}
