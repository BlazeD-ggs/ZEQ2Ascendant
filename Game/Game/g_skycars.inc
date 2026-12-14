/* EarthFrontiers flyable four-seat convertibles. MD3 nose +X, 1:1.
 * Each parked model has two invisible collision boxes on its
 * chain. Remove these via SkycarClearParking when taking control.
 * Frame 0 includes ground shadow. Frame 1 is for free flight. */
static const struct {
    vec3_t origin;
    int yaw, paint;
} skycarPads[] = {
    {{-125960,18980,1398},180,0}, /* West City */
    {{-185120,66980,1974},180,1}, /* Ginger Town */
    {{-196940,138240,2983},180,2}, /* Nam */
    {{-144620,-70920,2203},180,3}, /* Karin */
    {{-4940,42240,2203},180,0}, /* Jingron */
    {{67060,114240,4123},180,1}, /* Gizard */
    {{148940,77880,3643},0,2}, /* Olive */
    {{149960,-42040,1614},0,3}, /* Orange City */
    {{187060,-77760,1963},180,0}, /* Sureste */
    {{-28940,186240,10843},180,1}, /* North Pass */
    {{-28468,-186612,1207},0,2}, /* Island City */
    {{211060,42240,2203},180,3}, /* Lucca */
};

static void SkycarClearParking(gentity_t *car) {
    while(car->chain){
        gentity_t *part=car->chain;
        car->chain=part->chain;
        G_FreeEntity(part);
    }
}

static void SkycarPark(gentity_t *car) {
    int sign;
    vec3_t forward;
    SkycarClearParking(car);
    AngleVectors(car->s.apos.trBase,forward,NULL,NULL);
    /* Network bbox encoding uses the same horizontal extent on both axes.
       Use two cubes so prediction agrees with server collision on the long body. */
    for(sign=-1;sign<=1;sign+=2){
        gentity_t *box=G_Spawn();
        vec3_t pos;
        box->classname="skycar_park_clip";
        box->s.eType=ET_GENERAL;
        box->chain=car->chain;
        car->chain=box;
        box->parent=car;
        VectorMA(car->r.currentOrigin,sign*50,forward,pos);
        G_SetOrigin(box,pos);
        VectorSet(box->r.mins,-50,-50,-30);
        VectorSet(box->r.maxs,50,50,20);
        box->r.contents=CONTENTS_SOLID;
        trap_LinkEntity(box);
    }
}


typedef struct {
    gentity_t *body;
    vehicleHull_t hull;
    int crew[4],session[4],spawn[4];
    vec3_t velocity;
    float yawRate;
    qboolean mobile;
} skycar_t;
static skycar_t cars[SKY_COUNT];
static const vehicleProfile_t carHull={62000,.35f,90000};
static const airVehicleProfile_t carFlight={
    7200,13800,3600, 8100,12500,5400, 7200,5900,17500, 160,410
};

/* Two swept volumes follow the long axis. Only the visual parent owns HP. */
static void CarLink(skycar_t *s){
    gentity_t *e=s->body,*box;
    vec3_t forward,point;
    int sign=1,k;
    AngleVectors(e->r.currentAngles,forward,NULL,NULL);
    VectorCopy(e->r.currentOrigin,e->s.pos.trBase);
    VectorCopy(e->r.currentOrigin,e->s.origin);
    VectorCopy(e->r.currentAngles,e->s.apos.trBase);
    e->s.angles2[0]=VectorLength(s->velocity);
    e->s.otherEntityNum2=VehicleRepresentative(&s->hull)+1;
    e->s.generic1=s->crew[0]+1;
    for(k=1;k<4;k++)e->s.origin2[k-1]=s->crew[k]+1;
    trap_LinkEntity(e);
    for(box=e->chain;box;box=box->chain){
        box->r.ownerNum=e->s.number;
        box->s.time2=SKY_CLIP;
        box->s.otherEntityNum=e->s.number;
        box->vehicleHull=&s->hull;
        VectorMA(e->r.currentOrigin,sign*46,forward,point);
        VectorCopy(point,box->r.currentOrigin);
        VectorCopy(point,box->s.pos.trBase);
        VectorSet(box->r.mins,-62,-62,-30);
        VectorSet(box->r.maxs,62,62,42);
        trap_LinkEntity(box);
        sign=-1;
    }
}
static void CarReset(int i,gentity_t *e){
    skycar_t *s=&cars[i];
    int k;
    memset(s,0,sizeof(*s));
    s->body=e;
    for(k=0;k<4;k++)s->crew[k]=-1;
    VehicleReset(e,&s->hull,&carHull,s->crew,4);
    e->s.time2=SKY_MODEL;
    e->s.otherEntityNum=i;
    e->s.pos.trType=e->s.apos.trType=TR_INTERPOLATE;
    e->s.eFlags^=EF_TELEPORT_BIT;
    e->s.frame=0;
    VectorSet(e->r.currentAngles,0,(studioMode?studioCars[i].yaw:skycarPads[i].yaw),0);
    VectorCopy(e->r.currentAngles,e->s.apos.trBase);
    VectorCopy((studioMode?studioCars[i].origin:skycarPads[i].origin),e->r.currentOrigin);
    VectorSet(e->r.mins,-111,-67,-30);
    VectorSet(e->r.maxs,111,67,43);
    SkycarPark(e);
    CarLink(s);
}
void G_SkycarInit(void){
    int i,models[4];
    if(!shuttlesActive)return;
    models[0]=G_ModelIndex("models/vehicles/ef_sky_red.md3");
    models[1]=G_ModelIndex("models/vehicles/ef_sky_blue.md3");
    models[2]=G_ModelIndex("models/vehicles/ef_sky_yellow.md3");
    models[3]=G_ModelIndex("models/vehicles/ef_sky_green.md3");
    for(i=0;i<numCars;i++){
        gentity_t *e=G_Spawn();
        e->classname="earth_skycar";
        e->s.eType=ET_GENERAL;
        e->s.modelindex=models[(studioMode?studioCars[i].paint:skycarPads[i].paint)];
        CarReset(i,e);
    }
    G_Printf("EarthFrontiers: %i skycars placed\n",i);
}
static void CarPlace(skycar_t *s,int k){
    int id=s->crew[k];
    gentity_t *e=s->body,*p=&g_entities[id];
    playerState_t *ps=&p->client->ps;
    vec3_t axis[3];
    AnglesToAxis(e->r.currentAngles,axis);
    VectorMA(e->r.currentOrigin,k<2?6:-40,axis[0],ps->origin);
    VectorMA(ps->origin,(k&1)?-20:20,axis[1],ps->origin);
    ps->origin[2]+=12;
    VectorCopy(ps->origin,p->r.currentOrigin);
    VectorClear(ps->velocity);
    ps->groundEntityNum=ENTITYNUM_NONE;
    ps->stats[stVehicleType]=SKY_SEAT+4*e->s.otherEntityNum+k;
    ps->stats[stVehicleYaw]=(int)(e->r.currentAngles[YAW]*10);
    ps->stats[stVehicleSpeed]=(int)VectorLength(s->velocity);
    p->r.contents=0;
    trap_LinkEntity(p);
}
static void CarDetach(skycar_t *s,int k){
    int id=s->crew[k];
    playerState_t *ps=&level.clients[id].ps;
    int i;
    s->crew[k]=-1;
    for(i=0;i<level.maxclients;i++){
        playerState_t *watch=&level.clients[i].ps;
        if(watch->lockedTarget==id+1 && watch->lockedPosition==&s->body->r.currentOrigin){
            int next=s->hull.readyAt?-1:VehicleRepresentative(&s->hull);
            watch->lockedTarget=next+1;
            watch->lockedPlayer=next<0?NULL:&level.clients[next].ps;
            watch->lockedPosition=next<0?NULL:&s->body->r.currentOrigin;
            watch->timers[tmLockSightLoss]=0;
        }
    }
    if(ps->stats[stVehicleType]==SKY_SEAT+4*s->body->s.otherEntityNum+k)
        ps->stats[stVehicleType]=ps->stats[stVehicleSpeed]=ps->stats[stVehicleYaw]=0;
    riders[id].nextUse=level.time+500;
    riders[id].escort=0;
    if(!k)s->yawRate=0;
}
static qboolean CarExit(skycar_t *s,int k){
    int id=s->crew[k],j;
    gentity_t *e=s->body,*p=&g_entities[id];
    playerState_t *ps=&p->client->ps;
    vec3_t axis[3],dest,mins={-18,-18,-25},maxs={18,18,34};
    trace_t tr;
    AnglesToAxis(e->r.currentAngles,axis);
    for(j=0;j<9;j++){
        float side=((k^j)&1)?-1:1;
        VectorCopy(e->r.currentOrigin,dest);
        if(j==8)dest[2]+=104;
        else{
            VectorMA(dest,side*(j<2?100:158),axis[1],dest);
            if(j>=4)VectorMA(dest,j>=6?65:-65,axis[0],dest);
            dest[2]-=18;
            if(!e->s.frame)dest[2]+=16;
        }
        trap_Trace(&tr,ps->origin,mins,maxs,dest,e->s.number,MASK_PLAYERSOLID);
        if(tr.startsolid||tr.allsolid||tr.fraction<1)continue;
        /* Include our own hull for the endpoint, especially on diagonals. */
        trap_Trace(&tr,dest,mins,maxs,dest,id,MASK_PLAYERSOLID);
        if(!tr.startsolid&&!tr.allsolid)break;
    }
    if(j==9){
        if(!s->hull.readyAt && ShipAlive(p) && !BG_TournamentIsKnockedOut(ps))return qfalse;
        VectorCopy(e->r.currentOrigin,dest);
    }
    CarDetach(s,k);
    VehiclePlaceOutside(p,dest);
    G_LogPrintf("Skycar exit %i from %i seat %i at Z %i\n",id,e->s.otherEntityNum,k,(int)e->r.currentOrigin[2]);
    return qtrue;
}
static qboolean CarUse(int id,int leader){
    gentity_t *p=&g_entities[id];
    playerState_t *ps=&p->client->ps;
    rider_t *r=&riders[id];
    int i,k,j;
    if(SKY_RIDING(ps)){
        CarExit(&cars[SKY_INDEX(ps)],SKY_SLOT(ps));
        return qtrue;
    }
    if(!ShipAlive(p)||ps->pm_type!=PM_NORMAL || AIR_RIDING(ps)||(ps->pm_flags&PMF_CAPSULE)||
       BG_TournamentIsKnockedOut(ps)||ps->timers[tmFreeze]||ps->timers[tmKnockback]||
       (ps->bitFlags&(usingMelee|usingZanzoken|isTransforming|isStruggling|isGuiding|isCrashed|usingWeapon))||
       ZEQ_AI_RoundsInputLocked(p)||ASC_TournamentInputLocked(id))return qfalse;
    for(i=0;i<numCars;i++){
        skycar_t *s=&cars[i];
        gentity_t *e=s->body;
        trace_t tr;
        float reach=leader>=0?1350:222;
        if(s->hull.readyAt || DistanceSquared(ps->origin,e->r.currentOrigin)>reach*reach)continue;
        if(leader>=0 && s->crew[0]!=leader)continue;
        k=-1;
        for(j=0;j<4;j++){
            if(s->crew[j]<0){if(k<0)k=j;continue;}
            if(!ZEQ_AI_AreAllies(p,&g_entities[s->crew[j]]))break;
        }
        if(j<4 || k<0)continue;
        trap_Trace(&tr,ps->origin,NULL,NULL,e->r.currentOrigin,id,MASK_SOLID);
        if(tr.fraction<1 && g_entities[tr.entityNum].parent!=e)continue;
        if(!s->mobile){
            SkycarClearParking(e);
            s->mobile=qtrue;
            /* Replace the parked pair once, never allocate in the flight loop. */
            for(j=0;j<2;j++){
                gentity_t *box=G_Spawn();
                box->classname="skycar_flight_clip";
                box->s.eType=ET_GENERAL;
                box->s.pos.trType=TR_INTERPOLATE;
                box->parent=e;
                box->chain=e->chain;
                e->chain=box;
                box->r.contents=CONTENTS_SOLID;
            }
        }
        s->crew[k]=id;
        s->session[k]=p->client->pers.enterTime;
        s->spawn[k]=ps->persistant[PERS_SPAWN_COUNT];
        r->nextUse=level.time+450;
        r->escort=leader+1;
        if(leader>=0)r->escortSession=level.clients[leader].pers.enterTime;
        r->forward=r->right=r->vertical=0;
        r->boost=r->brake=r->soar=qfalse;
        ps->bitFlags&=~(usingFlight|usingSoar|usingBoost|usingBlock|isCharging|usingJump|atopGround|
            nearGround|lockedPitch|lockedYaw|lockedSpin|locked360|lockedRoll|usingAlter|isPreparing);
        ps->eFlags&=~EF_AURA;
        ps->eFlags^=EF_TELEPORT_BIT;
        ps->lockedTarget=0;ps->lockedPosition=NULL;ps->lockedPlayer=NULL;
        ps->timers[tmSoar]=ps->powerLevel[plZanzokenDrift]=0;
        ps->weaponstate=WEAPON_READY;
        ps->legsAnim=ps->torsoAnim=ANIM_IDLE;
        SetClientViewAngle(p,e->r.currentAngles);
        CarPlace(s,k);
        CarLink(s);
        G_LogPrintf("Skycar board %i on %i seat %i\n",id,i,k);
        return qtrue;
    }
    return qfalse;
}

/* Sweep the front and back together, including the yaw arc. */
static void CarDrive(skycar_t *s,float dt){
    int id=s->crew[0],k,sign,it;
    gentity_t *e=s->body;
    vec3_t wish,axis[3],oldForward,delta,from,to,down;
    float turn=0,remaining=dt;
    qboolean boost=qfalse,brake=qfalse;
    trace_t tr,hit;
    VectorClear(wish);
    AngleVectors(e->r.currentAngles,oldForward,NULL,NULL);
    if(id>=0){
        rider_t *r=&riders[id];
        playerState_t *ps=&level.clients[id].ps;
        if(ZEQ_AI_RoundsInputLocked(&g_entities[id])||ASC_TournamentInputLocked(id)){
            VectorClear(s->velocity);s->yawRate=0;return;
        }
        if(level.time-r->inputTime<=350){
            if(r->forward||r->right||r->vertical||VectorLengthSquared(s->velocity)>100)
                turn=AirSteer(&carFlight,&s->yawRate,AngleSubtract(ps->viewangles[YAW],e->r.currentAngles[YAW]),dt);
            else s->yawRate=0;
            boost=r->boost;brake=r->brake;
            VectorScale(oldForward,r->forward,wish);
            wish[0]+=oldForward[1]*r->right;
            wish[1]-=oldForward[0]*r->right;
            wish[2]=r->vertical;
            if(VectorLengthSquared(wish)>1)VectorNormalize(wish);
        }
    }
    AirAccelerate(&carFlight,s->velocity,wish,boost,brake,dt);
    e->r.currentAngles[YAW]=AngleNormalize360(e->r.currentAngles[YAW]+turn);
    AnglesToAxis(e->r.currentAngles,axis);
    if(turn){
        for(sign=-1;sign<=1;sign+=2){
            VectorMA(e->r.currentOrigin,sign*46,oldForward,from);
            VectorMA(e->r.currentOrigin,sign*46,axis[0],to);
            trap_Trace(&tr,from,e->chain->r.mins,e->chain->r.maxs,to,e->s.number,MASK_PLAYERSOLID);
            if(tr.startsolid||tr.fraction<1){
                e->r.currentAngles[YAW]=AngleNormalize360(e->r.currentAngles[YAW]-turn);
                turn=s->yawRate=0;
                AnglesToAxis(e->r.currentAngles,axis);
                break;
            }
        }
    }
    for(k=1;k<4;k++)if(s->crew[k]>=0 && turn){
        playerState_t *ps=&level.clients[s->crew[k]].ps;
        ps->delta_angles[YAW]=(short)(ps->delta_angles[YAW]+ANGLE2SHORT(turn));
        ps->viewangles[YAW]=AngleNormalize360(ps->viewangles[YAW]+turn);
    }
    for(it=0;it<3 && remaining>0 && VectorLengthSquared(s->velocity)>1;it++){
        float inward;
        VectorScale(s->velocity,remaining,delta);
        hit.fraction=1;
        for(sign=-1;sign<=1;sign+=2){
            VectorMA(e->r.currentOrigin,sign*46,axis[0],from);
            VectorAdd(from,delta,to);
            trap_Trace(&tr,from,e->chain->r.mins,e->chain->r.maxs,to,e->s.number,MASK_PLAYERSOLID);
            if(tr.allsolid||tr.startsolid){VectorClear(s->velocity);return;}
            if(tr.fraction<hit.fraction)hit=tr;
        }
        VectorMA(e->r.currentOrigin,hit.fraction,delta,e->r.currentOrigin);
        if(hit.fraction>=1)break;
        inward=DotProduct(s->velocity,hit.plane.normal);
        VectorMA(s->velocity,-inward,hit.plane.normal,s->velocity);
        remaining*=1-hit.fraction;
    }
    VectorCopy(e->r.currentOrigin,down);down[2]-=4;
    trap_Trace(&tr,e->r.currentOrigin,e->chain->r.mins,e->chain->r.maxs,down,e->s.number,MASK_SOLID);
    e->s.frame=tr.fraction>=1||VectorLengthSquared(s->velocity)>25;
}
static void CarFrame(float dt){
    int i,k;
    for(i=0;i<numCars;i++){
        skycar_t *s=&cars[i];
        gentity_t *e=s->body;
        if(s->hull.readyAt){
            if(e->chain){
                SkycarClearParking(e);
                for(k=0;k<4;k++)if(s->crew[k]>=0)CarExit(s,k);
                VectorClear(s->velocity);
                CarLink(s);
            }
            if(level.time>=s->hull.readyAt){
                if(VehiclePadClear(e,(studioMode?studioCars[i].origin:skycarPads[i].origin)))CarReset(i,e);
                else s->hull.readyAt=level.time+1000;
            }
            continue;
        }
        if(!s->mobile)continue;
        if(!e->s.otherEntityNum2 && !e->s.angles2[0])continue;
        for(k=0;k<4;k++){
            int id=s->crew[k];
            playerState_t *ps;
            rider_t *r;
            if(id<0)continue;
            ps=&level.clients[id].ps;
            r=&riders[id];
            if(!g_entities[id].inuse||!g_entities[id].client||level.clients[id].pers.enterTime!=s->session[k]||
               ps->persistant[PERS_SPAWN_COUNT]!=s->spawn[k]||ps->stats[stVehicleType]!=SKY_SEAT+i*4+k||
               level.clients[id].sess.sessionTeam==TEAM_SPECTATOR||level.clients[id].pers.connected!=CON_CONNECTED){
                CarDetach(s,k);
            }else if(!ShipAlive(&g_entities[id])||BG_TournamentIsKnockedOut(ps)||
               (r->escort && (s->crew[0]!=r->escort-1||s->session[0]!=r->escortSession))||
               (k && s->crew[0]>=0 && !ZEQ_AI_AreAllies(&g_entities[s->crew[0]],&g_entities[id])))CarExit(s,k);
        }
        /* A human passenger can continue the trip if the driver disconnects. */
        if(s->crew[0]<0)for(k=1;k<4;k++){
            int rider=s->crew[k];
            if(rider<0 || (g_entities[rider].r.svFlags&SVF_BOT))continue;
            s->crew[0]=rider;
            s->crew[k]=-1;
            s->session[0]=s->session[k];
            s->spawn[0]=s->spawn[k];
            riders[rider].inputTime=0;
            riders[rider].forward=riders[rider].right=riders[rider].vertical=0;
            break;
        }
        CarDrive(s,dt);
        CarLink(s);
        for(k=0;k<4;k++)if(s->crew[k]>=0)CarPlace(s,k);
    }
}
