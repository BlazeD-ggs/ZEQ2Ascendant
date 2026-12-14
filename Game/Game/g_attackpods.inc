/* EarthFrontiers single-seat pods. One pilot per hull. Included from g_shuttle.inc.
 * MD3 local +X forward, origin at sphere center. Hatch frames 0..12. Use 13 when flying (closed, no contact shadow).
 * One persistent body per pad, including after hull destruction. */
static const struct {
    vec3_t origin;
    int yaw;
} attackPodPads[] = {
    {{-137910,6750,1410},315}, /* West City */
    {{-166920,-48750,2215},270}, /* Karin */
    {{53400,102210,4135},270}, /* Gizard */
    {{150750,-28230,1626},225}, /* Orange City */
    {{77400,174210,11095},270}, /* Norte nevado */
    {{8532,-176190,1219},270}, /* Island City */
    {{101400,-65790,2695},270}, /* Monte del sureste */
    {{-210600,126210,2995},270}, /* Nam */
};

typedef struct {
    gentity_t *body;
    vehicleHull_t hull;
    vec3_t velocity;
    int pilot,session,spawn,hatchStart,soarStart,driftEnd;
    qboolean exiting,thrust;
} pod_t;
static pod_t pods[POD_COUNT];
static const vehicleProfile_t podHull={42000,.35f,90000};

static void PodReset(int i,gentity_t *e){
    pod_t *p=&pods[i];
    memset(p,0,sizeof(*p));
    p->body=e;
    p->pilot=-1;
    VehicleReset(e,&p->hull,&podHull,&p->pilot,1);
    e->s.time2=POD_MODEL;
    e->s.otherEntityNum=i;
    e->s.frame=0;
    e->s.angles2[0]=0;
    e->s.eFlags^=EF_TELEPORT_BIT;
    e->s.pos.trType=e->s.apos.trType=TR_INTERPOLATE;
    VectorSet(e->s.apos.trBase,0,(studioMode?studioPods[i].yaw:attackPodPads[i].yaw),0);
    VectorCopy(e->s.apos.trBase,e->r.currentAngles);
    VectorCopy((studioMode?studioPods[i].origin:attackPodPads[i].origin),e->r.currentOrigin);
    VectorCopy(e->r.currentOrigin,e->s.pos.trBase);
    VectorCopy(e->r.currentOrigin,e->s.origin);
    VectorClear(e->s.pos.trDelta);
    /* The visual base touches the pad at -55. Exact brush contact counts
       as startsolid for swept boxes, so inset the physical floor by one. */
    VectorSet(e->r.mins,-52,-52,-54);
    VectorSet(e->r.maxs,52,52,54);
    e->r.contents=CONTENTS_SOLID;
    trap_LinkEntity(e);
}

void G_AttackPodInit(void){
    int i,model;
    if(!shuttlesActive)return;
    model=G_ModelIndex("models/vehicles/ef_attackpod.md3");
    for(i=0;i<numPods;i++){
        gentity_t *e=G_Spawn();
        e->classname="earth_attackpod";
        e->s.eType=ET_GENERAL;
        e->s.modelindex=model;
        PodReset(i,e);
    }
    G_Printf("EarthFrontiers: %i attack pods placed\n",i);
}

static void PodSeat(pod_t *p){
    int id=p->pilot;
    gentity_t *pilot=&g_entities[id],*e=p->body;
    playerState_t *ps=&pilot->client->ps;
    VectorCopy(e->r.currentOrigin,ps->origin);
    VectorCopy(ps->origin,pilot->r.currentOrigin);
    VectorClear(ps->velocity);
    ps->groundEntityNum=ENTITYNUM_NONE;
    ps->stats[stVehicleType]=POD_SEAT+e->s.otherEntityNum;
    ps->stats[stVehicleYaw]=(int)(AngleNormalize360(e->r.currentAngles[YAW])*10);
    ps->stats[stVehicleSpeed]=(int)VectorLength(p->velocity);
    ps->viewheight=DEFAULT_VIEWHEIGHT;
    pilot->r.contents=0;
    trap_LinkEntity(pilot);
    e->s.otherEntityNum2=id+1;
}

/* F is contextual. Reserve the single seat before animating the hatch. */
static qboolean PodUse(int id){
    rider_t *r=&riders[id];
    gentity_t *pilot=&g_entities[id];
    playerState_t *ps=&pilot->client->ps;
    int i;
    if(POD_RIDING(ps)){
        pod_t *p=&pods[ps->stats[stVehicleType]-POD_SEAT];
        if(p->pilot==id && !p->hatchStart){
            p->exiting=qtrue;
            p->hatchStart=level.time;
            VectorClear(p->velocity);
            p->body->r.currentAngles[PITCH]=0;
            p->soarStart=p->driftEnd=p->thrust=0;
        }
        return qtrue;
    }
    if(!ShipAlive(pilot) || ps->pm_type!=PM_NORMAL || (ps->pm_flags&PMF_CAPSULE) ||
       ps->timers[tmFreeze] || ps->timers[tmKnockback] || BG_TournamentIsKnockedOut(ps) ||
       ps->weaponstate!=WEAPON_READY || (ps->bitFlags&(usingMelee|usingZanzoken|isTransforming|
       isStruggling|isGuiding|isCrashed|isPreparing|usingWeapon)) ||
       ZEQ_AI_RoundsInputLocked(pilot) || ASC_TournamentInputLocked(id))return qfalse;
    for(i=0;i<numPods;i++){
        pod_t *p=&pods[i];
        gentity_t *e=p->body;
        trace_t tr;
        if(p->hull.readyAt || p->pilot>=0 || p->hatchStart ||
           DistanceSquared(ps->origin,e->r.currentOrigin)>210*210)continue;
        trap_Trace(&tr,ps->origin,NULL,NULL,e->r.currentOrigin,id,MASK_PLAYERSOLID);
        if(tr.entityNum!=e->s.number)continue;
        p->pilot=id;
        p->session=pilot->client->pers.enterTime;
        p->spawn=ps->persistant[PERS_SPAWN_COUNT];
        p->hatchStart=level.time;
        r->nextUse=level.time+1250;
        r->forward=r->right=r->vertical=0;
        r->boost=r->brake=r->soar=qfalse;
        ps->bitFlags&=~(usingFlight|usingSoar|usingBoost|usingBlock|isCharging|usingJump|atopGround|
            nearGround|lockedPitch|lockedYaw|lockedSpin|locked360|lockedRoll|usingAlter);
        ps->eFlags&=~EF_AURA;
        ps->eFlags^=EF_TELEPORT_BIT;
        ps->lockedTarget=0;ps->lockedPosition=NULL;ps->lockedPlayer=NULL;
        ps->timers[tmSoar]=ps->powerLevel[plZanzokenDrift]=0;
        ps->legsAnim=ps->torsoAnim=ANIM_IDLE;
        SetClientViewAngle(pilot,e->r.currentAngles);
        PodSeat(p);
        G_LogPrintf("Pod board %i on %i tier %i\n",id,i,ps->powerLevel[plTierCurrent]);
        return qtrue;
    }
    return qfalse;
}

static void PodDetach(pod_t *p){
    p->pilot=-1;
    p->body->r.currentAngles[PITCH]=0;
    p->body->s.otherEntityNum2=0;
    p->hatchStart=p->soarStart=p->driftEnd=p->exiting=p->thrust=0;
    VectorClear(p->velocity);
}

static qboolean PodExit(pod_t *p){
    int k,id=p->pilot;
    gentity_t *pilot=&g_entities[id],*e=p->body;
    playerState_t *ps=&pilot->client->ps;
    vec3_t dest,mins={-17,-17,-24},maxs={17,17,34};
    trace_t tr;
    /* tag_exit first. Test swept alternatives near cliffs and buildings. */
    for(k=0;k<9;k++){
        float a=(e->r.currentAngles[YAW]+k*45)*M_PI/180;
        VectorCopy(e->r.currentOrigin,dest);
        if(k==8)dest[2]+=110;
        else{
            dest[0]+=150*cos(a);
            dest[1]+=150*sin(a);
            dest[2]-=30;
        }
        trap_Trace(&tr,e->r.currentOrigin,mins,maxs,dest,e->s.number,MASK_PLAYERSOLID);
        if(!tr.startsolid&&!tr.allsolid&&tr.fraction==1)break;
    }
    if(k==9){
        if(!p->hull.readyAt && ShipAlive(pilot) && !BG_TournamentIsKnockedOut(ps))return qfalse;
        VectorCopy(e->r.currentOrigin,dest);
    }
    PodDetach(p);
    riders[id].nextUse=level.time+750;
    ps->stats[stVehicleType]=ps->stats[stVehicleYaw]=ps->stats[stVehicleSpeed]=0;
    VehiclePlaceOutside(pilot,dest);
    G_LogPrintf("Pod exit %i from %i at Z %i\n",id,e->s.otherEntityNum,(int)e->r.currentOrigin[2]);
    return qtrue;
}

static void PodDrive(pod_t *p,float dt){
    rider_t *r=&riders[p->pilot];
    gentity_t *pilot=&g_entities[p->pilot],*e=p->body;
    playerState_t *ps=&pilot->client->ps;
    vec3_t forward,right,wish,delta;
    float speed,amount,remaining;
    int j;
    qboolean soar;
    if(ZEQ_AI_RoundsInputLocked(pilot)||ASC_TournamentInputLocked(p->pilot)){
        VectorClear(p->velocity);p->soarStart=p->driftEnd=p->thrust=0;return;
    }
    if(level.time-r->inputTime>350){
        r->soar=r->boost=r->brake=qfalse;
        r->forward=r->right=r->vertical=0;
    }
    AngleVectors(ps->viewangles,forward,right,NULL);
    soar=r->soar&&!r->brake;
    if(soar&&!p->soarStart)p->soarStart=level.time;
    if(!soar)p->soarStart=0;
    /* SOAR uses the pilot's actual tier speed, power and health. */
    if(soar && level.time-p->soarStart>=700){
        speed=(ps->powerLevel[plCurrent]/60.0f+ps->stats[stSpeed])*BG_SoarHealthScale(ps);
        speed=Com_Clamp(1,30000,speed*5.8f*(r->boost?1.5f:1));
        VectorScale(forward,speed,wish);
        p->thrust=qtrue;
        p->driftEnd=0;
    }else{
        if(p->thrust){
            speed=VectorLength(p->velocity);
            if(speed>ASC_ZANZOKEN_DRIFT_SPEED)VectorScale(p->velocity,ASC_ZANZOKEN_DRIFT_SPEED/speed,p->velocity);
            p->thrust=qfalse;
            p->driftEnd=level.time+ASC_SOAR_RELEASE_DRIFT_MS;
        }
        VectorScale(forward,r->forward,wish);
        VectorMA(wish,r->right,right,wish);
        wish[2]+=r->vertical;
        if(VectorLengthSquared(wish)>1)VectorNormalize(wish);
        VectorScale(wish,r->boost?1550:780,wish);
        if(r->brake || VectorLengthSquared(wish)>0)p->driftEnd=0;
        if(r->brake)VectorClear(wish);
    }
    if(p->driftEnd>level.time){
        VectorScale(p->velocity,1-Com_Clamp(0,1,dt*1000/(p->driftEnd-level.time)),p->velocity);
    }else{
        VectorSubtract(wish,p->velocity,delta);
        amount=Com_Clamp(0,1,dt*(r->brake?24:p->thrust?15:8));
        VectorMA(p->velocity,amount,delta,p->velocity);
    }
    if(VectorLengthSquared(p->velocity)<4)VectorClear(p->velocity);
    if(VectorLengthSquared(wish)>1){
        e->r.currentAngles[YAW]+=AngleSubtract(ps->viewangles[YAW],e->r.currentAngles[YAW])*Com_Clamp(0,1,dt*14);
        e->r.currentAngles[YAW]=AngleNormalize360(e->r.currentAngles[YAW]);
    }
    e->r.currentAngles[PITCH]+=AngleSubtract(p->thrust?ps->viewangles[PITCH]:0,e->r.currentAngles[PITCH])*Com_Clamp(0,1,dt*12);
    remaining=dt;
    for(j=0;j<3 && remaining>0 && VectorLengthSquared(p->velocity)>1;j++){
        trace_t tr;
        vec3_t end;
        float inward;
        VectorMA(e->r.currentOrigin,remaining,p->velocity,end);
        trap_Trace(&tr,e->r.currentOrigin,e->r.mins,e->r.maxs,end,e->s.number,MASK_PLAYERSOLID);
        if(tr.startsolid||tr.allsolid){VectorClear(p->velocity);break;}
        VectorCopy(tr.endpos,e->r.currentOrigin);
        if(tr.fraction>=1)break;
        inward=DotProduct(p->velocity,tr.plane.normal);
        VectorMA(p->velocity,-inward,tr.plane.normal,p->velocity);
        remaining*=1-tr.fraction;
    }
}

static void PodFrame(float dt){
    int i;
    for(i=0;i<numPods;i++){
        pod_t *p=&pods[i];
        gentity_t *e=p->body;
        int id=p->pilot;
        if(id>=0){
            gentity_t *pilot=&g_entities[id];
            playerState_t *ps=&level.clients[id].ps;
            if(!pilot->inuse || !pilot->client || level.clients[id].pers.enterTime!=p->session ||
               ps->persistant[PERS_SPAWN_COUNT]!=p->spawn || ps->stats[stVehicleType]!=POD_SEAT+i ||
               level.clients[id].sess.sessionTeam==TEAM_SPECTATOR || level.clients[id].pers.connected!=CON_CONNECTED){
                if(ps->stats[stVehicleType]==POD_SEAT+i)
                    ps->stats[stVehicleType]=ps->stats[stVehicleYaw]=ps->stats[stVehicleSpeed]=0;
                PodDetach(p);
            }else if(p->hull.readyAt || !ShipAlive(pilot) || BG_TournamentIsKnockedOut(ps)){
                if(!PodExit(p))PodDetach(p);
            }
        }
        if(p->hull.readyAt){
            if(level.time>=p->hull.readyAt){
                if(VehiclePadClear(e,(studioMode?studioPods[i].origin:attackPodPads[i].origin)))PodReset(i,e);
                else p->hull.readyAt=level.time+1000;
            }
            continue;
        }
        if(p->pilot<0 && !p->hatchStart && !e->s.otherEntityNum2 && (e->s.frame==0 || e->s.frame==13) && !e->s.angles2[0])continue;
        if(p->hatchStart){
            int start=p->hatchStart,step=(level.time-start)/50;
            if(step>=12 && p->exiting){
                if(!PodExit(p))p->exiting=qfalse;
                p->hatchStart=start;
            }
            if(step<24)e->s.frame=step<=12?step:24-step;
            else {p->hatchStart=0;e->s.frame=0;}
        }
        if(!p->hatchStart){
            trace_t floor;
            vec3_t down;
            if(p->pilot>=0)PodDrive(p,dt);
            VectorCopy(e->r.currentOrigin,down);down[2]-=3;
            trap_Trace(&floor,e->r.currentOrigin,e->r.mins,e->r.maxs,down,e->s.number,MASK_PLAYERSOLID);
            e->s.frame=floor.fraction<1?0:13;
        }
        VectorCopy(e->r.currentOrigin,e->s.pos.trBase);
        VectorCopy(e->r.currentOrigin,e->s.origin);
        VectorCopy(e->r.currentAngles,e->s.apos.trBase);
        VectorCopy(p->velocity,e->s.pos.trDelta);
        e->s.angles2[0]=VectorLength(p->velocity);
        trap_LinkEntity(e);
        if(p->pilot>=0)PodSeat(p);
    }
}
