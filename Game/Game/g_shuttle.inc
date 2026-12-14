#include "zeq_ai_team.h"
#include "zeq_ai_dialogue.h"
#include "bg_shuttle.h"
#include "bg_airvehicle.h"
#include "g_vehicle_damage.inc"
static const vehicleProfile_t shuttleHull={120000,.35f,90000};

static const airVehicleProfile_t shuttleFlight = {
    16000,30000,6000, 6800,10200,4400, 8500,5100,18500, 105,245
};

/* Anchors are the cockpit floor. The BSP remains unchanged. */
static vec3_t shuttlePads[] = {
    {-16800,29880,2843}, {175200,-90120,2603}, {-40800,173880,11483},
    {-26208,-186612,1847}, {151200,77880,4283}, {-85800,66600,3227},
    {-216012,28788,2878}, {222300,-50760,5579}
};
#define SHIP_COUNT (sizeof(shuttlePads)/sizeof(shuttlePads[0]))
typedef struct {
    gentity_t *body;
    vehicleHull_t hull;
    int pilot, crew[4];
    float yaw,yawRate;
    vec3_t velocity;
} shuttle_t;
typedef struct {
    shuttle_t *ship;
    int nextUse, nextBot, boarded, inputTime;
    int escort, escortSession, nextEscort;
    qboolean held;
    float x,y,forward,right,vertical;
    qboolean boost,brake,soar;
} rider_t;
#include "g_mapstudio.inc"
static shuttle_t ships[SHIP_COUNT];
static rider_t riders[MAX_CLIENTS];
static int shuttleClock;
static qboolean shuttlesActive;

static void ShipLink(shuttle_t *s) {
    gentity_t *e=s->body;
    VectorCopy(e->r.currentOrigin,e->s.pos.trBase);
    /* TR_INTERPOLATE uses positions. Speed is telemetry for the cockpit. */
    e->s.angles2[0]=VectorLength(s->velocity);
    VectorSet(e->s.apos.trBase,0,s->yaw,0);
    trap_LinkEntity(e);
    /* Ordinary Q3 packs extents into bytes. Never emit SOLID_BMODEL;
       cgame restores the large box from the shuttle marker. */
    e->s.solid=0xfefefe;
}

void G_ShuttleInit(void) {
    char map[MAX_QPATH];
    int i,k;
    trap_Cvar_VariableStringBuffer("mapname",map,sizeof(map));
    shuttlesActive=StudioLoadFleet(map);
    memset(riders,0,sizeof(riders));
    if(!shuttlesActive)return;
    memset(ships,0,sizeof(ships));
    shuttleClock=level.time;
    for(i=0;i<numShips;i++){
        shuttle_t *s=&ships[i];
        gentity_t *e=G_Spawn();
        s->body=e;
        if(studioMode)s->yaw=studioShips[i].yaw;
        s->pilot=-1;
        for(k=0;k<4;k++)s->crew[k]=-1;
        VehicleReset(e,&s->hull,&shuttleHull,s->crew,4);
        e->classname="earth_shuttle";
        e->s.eType=ET_GENERAL;
        e->s.modelindex=G_ModelIndex("models/vehicles/ef_shuttle.md3");
        e->s.time2=SHUTTLE_MODEL;
        e->s.frame=0;
        e->s.otherEntityNum=i;
        e->s.pos.trType=e->s.apos.trType=TR_INTERPOLATE;
        VectorCopy(ShipPadAt(i),e->r.currentOrigin);
        VectorSet(e->r.mins,-SHUTTLE_WIDTH,-SHUTTLE_WIDTH,SHUTTLE_BOTTOM);
        VectorSet(e->r.maxs,SHUTTLE_WIDTH,SHUTTLE_WIDTH,SHUTTLE_TOP);
        e->r.contents=CONTENTS_SOLID;
        ShipLink(s);
    }
    G_Printf("EarthFrontiers: %i shuttles online\n",numShips);
}

static qboolean ShipAlive(gentity_t *p) {
    return p->inuse && p->client && p->client->pers.connected==CON_CONNECTED &&
        p->client->sess.sessionTeam!=TEAM_SPECTATOR && p->client->ps.powerLevel[plHealth]>0 &&
        !(p->client->ps.bitFlags & (isDead|isUnconcious));
}

/* Normal exits restore flight. A KO must fall and be targetable for revive,
 * while a dead player stays non-solid as prescribed by EV_DEATH. */
static void VehiclePlaceOutside(gentity_t *p,const vec3_t dest) {
    playerState_t *ps=&p->client->ps;
    VectorCopy(dest,ps->origin);
    VectorCopy(dest,p->r.currentOrigin);
    VectorClear(ps->velocity);
    if(ShipAlive(p))ps->bitFlags|=usingFlight;
    else ps->bitFlags&=~usingFlight;
    ps->eFlags^=EF_TELEPORT_BIT;
    if((ShipAlive(p) || BG_TournamentIsKnockedOut(ps)) && !(ps->eFlags&EF_SPAWN_PROTECTED))
        p->r.contents=CONTENTS_BODY;
    else p->r.contents=0;
    trap_LinkEntity(p);
}

#include "g_attackpods.inc"
#include "g_skycars.inc"

/* Exposure follows the seat positions used by the storm HUD. Keep a clock
 * per hull so staggered boardings or several exposed riders cannot multiply
 * its damage. A frame without exposed crew resets the first pulse. */
void G_VehicleStormExposure(gentity_t *occupant) {
    int id=occupant->s.number;
    playerState_t *ps=&occupant->client->ps;
    gentity_t *body;
    vehicleHull_t *h;
    qboolean first;
    if(!shuttlesActive || !AIR_RIDING(ps))return;
    if(SHUTTLE_RIDING(ps)){
        if(!riders[id].ship)return;
        body=riders[id].ship->body;
    }else if(POD_RIDING(ps)){
        pod_t *pod=&pods[ps->stats[stVehicleType]-POD_SEAT];
        if(pod->pilot!=id)return;
        body=pod->body;
    }else{
        skycar_t *car=&cars[SKY_INDEX(ps)];
        if(car->crew[SKY_SLOT(ps)]!=id)return;
        body=car->body;
    }
    h=body->vehicleHull;
    if(h->readyAt || h->stormFrame==level.framenum)return;
    first=h->stormFrame!=level.framenum-1;
    h->stormFrame=level.framenum;
    if(!first && level.time<h->stormPulse)return;
    h->stormPulse=level.time+ASC_GENKI_PULSE_MS;
    VehicleHitHull(body,ASC_ENERGY_DAMAGE_SCALE*G_StormPulseDamage(first),ENTITYNUM_WORLD);
}

vec3_t *G_VehicleAim(gentity_t *occupant) {
    int n=occupant->s.number;
    if(shuttlesActive && n>=0 && n<level.maxclients){
        if(riders[n].ship)return &riders[n].ship->body->r.currentOrigin;
        if(SKY_RIDING(&level.clients[n].ps))
            return &cars[SKY_INDEX(&level.clients[n].ps)].body->r.currentOrigin;
    }
    return &occupant->r.currentOrigin;
}

static void ShipRelease(shuttle_t *s,int id) {
    if(s->pilot==id){
        s->pilot=-1;
        s->body->s.generic1&=~8;
        s->yawRate=0;
    }
}

static void ShipDetach(int id) {
    rider_t *r=&riders[id];
    playerState_t *ps=&level.clients[id].ps;
    int i;
    if(!r->ship)return;
    ShipRelease(r->ship,id);
    for(i=0;i<4;i++)if(r->ship->crew[i]==id)r->ship->crew[i]=-1;
    r->ship->body->s.generic1--;
    /* Keep a hull lock on the remaining crew if its representative exits. */
    for(i=0;i<level.maxclients;i++){
        playerState_t *watch=&level.clients[i].ps;
        if(watch->lockedTarget==id+1){
            int next=r->ship->hull.readyAt?-1:VehicleRepresentative(&r->ship->hull);
            watch->lockedTarget=next+1;
            watch->lockedPlayer=next<0?NULL:&level.clients[next].ps;
            watch->lockedPosition=next<0?NULL:&r->ship->body->r.currentOrigin;
            watch->timers[tmLockSightLoss]=0;
        }
    }
    r->ship=NULL;
    r->escort=0;
    r->nextBot=level.time+14000;
    if(SHUTTLE_RIDING(ps)){
        ps->stats[stVehicleType]=ps->stats[stVehicleYaw]=ps->stats[stVehicleSpeed]=0;
    }
}

/* Trace the whole route, not just the endpoint. Ignore only this hull. */
static qboolean ShipExit(int id) {
    shuttle_t *s=riders[id].ship;
    gentity_t *p=&g_entities[id],*e=s->body;
    vec3_t out,mins={-17,-17,-25},maxs={17,17,34};
    trace_t tr;
    int i;
    for(i=0;i<10;i++){
        VectorCopy(e->r.currentOrigin,out);
        if(i<8){
            float a=s->yaw*M_PI/180 + M_PI + i*M_PI/4;
            out[0]+=2010*cos(a);
            out[1]+=2010*sin(a);
        }else out[2]+=i==8 ? 400 : -620;
        trap_Trace(&tr,e->r.currentOrigin,mins,maxs,out,e->s.number,MASK_PLAYERSOLID);
        if(!tr.startsolid && !tr.allsolid && tr.fraction==1)break;
    }
    if(i==10)return qfalse;
    ShipDetach(id);
    VehiclePlaceOutside(p,out);
    G_LogPrintf("Shuttle exit %i\n",id);
    return qtrue;
}

static qboolean ShipFreeSpot(shuttle_t *s,int id,float x,float y) {
    int k,n;
    for(k=0;k<4;k++){
        n=s->crew[k];
        if(n<0 || n==id)continue;
        if(fabs(riders[n].x-x)<36 && fabs(riders[n].y-y)<36)return qfalse;
    }
    return qtrue;
}

static void ShipPlace(int id) {
    rider_t *r=&riders[id];
    shuttle_t *s=r->ship;
    gentity_t *p=&g_entities[id];
    playerState_t *ps=&p->client->ps;
    float a=s->yaw*M_PI/180;
    vec3_t delta;
    VectorSet(delta,r->x*cos(a)-r->y*sin(a),r->x*sin(a)+r->y*cos(a),25);
    VectorAdd(s->body->r.currentOrigin,delta,ps->origin);
    VectorCopy(ps->origin,p->r.currentOrigin);
    VectorClear(ps->velocity);
    ps->groundEntityNum=ENTITYNUM_NONE;
    ps->stats[stVehicleType]=(s->pilot==id ? SHUTTLE_HELM : SHUTTLE_SEAT)+(int)(s-ships);
    ps->stats[stVehicleYaw]=(int)(AngleNormalize360(s->yaw)*10);
    ps->stats[stVehicleSpeed]=(int)(r->x-600)+512*(int)((r->y+67.5f)/3);
    ps->viewheight=DEFAULT_VIEWHEIGHT;
    p->r.contents=0;
    trap_LinkEntity(p);
}

static void ShipHelm(int id) {
    rider_t *r=&riders[id];
    shuttle_t *s=r->ship;
    vec3_t angles;
    if(s->pilot>=0 || !ShipFreeSpot(s,id,1060,0))return;
    r->x=1060;r->y=0;
    s->pilot=id;
    s->body->s.generic1|=8;
    VectorSet(angles,0,s->yaw,0);
    SetClientViewAngle(&g_entities[id],angles);
    G_LogPrintf("Shuttle helm %i\n",id);
}

static qboolean ShipBoard(int id,qboolean autoPilot,int leader) {
    int i,k,slot,n;
    vec3_t delta,angles;
    trace_t tr;
    gentity_t *p=&g_entities[id];
    playerState_t *ps=&p->client->ps;
    rider_t *r=&riders[id];
    if(r->ship || !ShipAlive(p) || (ps->pm_flags&PMF_CAPSULE) ||
        (ps->bitFlags&(usingMelee|usingZanzoken|isTransforming|isStruggling|isGuiding|isCrashed)))return qfalse;
    for(i=0;i<numShips;i++){
        shuttle_t *s=&ships[i];
        VectorSubtract(ps->origin,s->body->r.currentOrigin,delta);
        if(s->hull.readyAt || (leader>=0 && riders[leader].ship!=s))continue;
        if(autoPilot || leader>=0){
            if((autoPilot && s->pilot>=0) || VectorLength(delta)>2400)continue;
        }else if(!SHUTTLE_NEAR(delta))continue;
        slot=-1;
        for(k=0;k<4;k++){
            n=s->crew[k];
            if(n<0){slot=k;continue;}
            if(autoPilot || !ZEQ_AI_AreAllies(p,&g_entities[n]))break;
        }
        if(k<4 || slot<0)continue;
        trap_Trace(&tr,ps->origin,NULL,NULL,s->body->r.currentOrigin,id,MASK_PLAYERSOLID);
        if(tr.entityNum!=s->body->s.number)continue;
        for(k=0;k<8;k++){
            /* Park escorts along one wall first, keeping the aisle and helm free. */
            r->x=leader>=0 ? 908-62*(k%4) : 997-62*(k/2);
            r->y=leader>=0 ? (k<4?-48:48) : ((k&1)?-48:48);
            if(ShipFreeSpot(s,id,r->x,r->y))break;
        }
        if(k==8)continue;
        s->crew[slot]=id;
        s->body->s.generic1++;
        r->ship=s;r->boarded=level.time;r->nextUse=level.time+240;
        r->forward=r->right=r->vertical=0;r->boost=r->brake=qfalse;
        ps->bitFlags&=~(usingFlight|usingSoar|usingBoost|usingWeapon|usingBlock|isCharging|usingJump|atopGround|nearGround|lockedPitch|lockedYaw|lockedSpin|locked360|lockedRoll);
        ps->lockedTarget=0;ps->lockedPosition=NULL;ps->lockedPlayer=NULL;
        ps->movementDir=0;
        ps->weaponstate=WEAPON_READY;
        ps->stats[stChargePercentPrimary]=ps->stats[stChargePercentSecondary]=0;
        ps->eFlags^=EF_TELEPORT_BIT;
        ps->legsAnim=ps->torsoAnim=ANIM_IDLE;
        VectorSet(angles,0,s->yaw,0);
        SetClientViewAngle(p,angles);
        G_LogPrintf("Shuttle board %i on %i\n",id,i);
        r->escort=leader+1;
        if(leader>=0)r->escortSession=level.clients[leader].pers.enterTime;
        if(autoPilot)ShipHelm(id);
        ShipPlace(id);
        return qtrue;
    }
    return qfalse;
}

/* BUTTON_POWERLEVEL is +button12 (F / JOY4). Only consume it here when
 * boarding succeeds or while in the cabin. Held buttons never retrigger. */
qboolean G_ShuttleInput(gentity_t *p,usercmd_t *cmd) {
    int id=p->s.number,i;
    rider_t *r;
    playerState_t *ps=&p->client->ps;
    qboolean pressed;
    if(id<0 || id>=level.maxclients)return qfalse;
    r=&riders[id];
    if(!shuttlesActive){
        /* WestCity uses the same interaction on a short tap. Holding charge
           remains available, and /vehicle still works independently. */
        if(capsule && !(p->r.svFlags&SVF_BOT)){
            pressed=(cmd->buttons&BUTTON_POWERLEVEL)!=0;
            if(pressed && !r->held)r->inputTime=level.time;
            if(!pressed && r->held && level.time-r->inputTime<260 &&
               !(cmd->buttons&BUTTON_TALK) && ShipAlive(p) &&
               !ZEQ_AI_RoundsInputLocked(p) && !ASC_TournamentInputLocked(id) &&
               ((ps->pm_flags&PMF_CAPSULE) || (capsule->s.otherEntityNum==ENTITYNUM_NONE &&
                Distance(ps->origin,capsule->r.currentOrigin)<=380)))
                G_CapsuleVehicleCommand(p,qfalse);
            r->held=pressed;
        }
        return qfalse;
    }
    if(SKY_RIDING(ps) && cars[SKY_INDEX(ps)].crew[SKY_SLOT(ps)]!=id){
        ps->stats[stVehicleType]=ps->stats[stVehicleYaw]=ps->stats[stVehicleSpeed]=0;
    }
    if(POD_RIDING(ps) && pods[ps->stats[stVehicleType]-POD_SEAT].pilot!=id){
        ps->stats[stVehicleType]=ps->stats[stVehicleYaw]=ps->stats[stVehicleSpeed]=0;
    }
    if(r->ship && (!SHUTTLE_RIDING(ps) || !ShipAlive(p))){
        if(!SHUTTLE_RIDING(ps) || !ShipExit(id))ShipDetach(id);
    }
    pressed=(cmd->buttons&BUTTON_POWERLEVEL) && !(cmd->buttons&BUTTON_TALK) && !(p->r.svFlags&SVF_BOT);
    if(pressed && !r->held && level.time>=r->nextUse){
        if(!r->ship){if(!CarUse(id,-1) && !PodUse(id))ShipBoard(id,qfalse,-1);}
        else {
            r->nextUse=level.time+240;
            if(r->ship->pilot==id){
                ShipRelease(r->ship,id);
                if(ShipFreeSpot(r->ship,id,1000,0))r->x=1000;
            }
            else if(r->x<=SHUTTLE_DOOR){
                if(!ShipExit(id))trap_SendServerCommand(id,"print \"No safe space to exit.\\n\"");
            }else if(r->x>=SHUTTLE_CONSOLE)ShipHelm(id);
        }
    }
    r->held=pressed;
    if(!r->ship && !POD_RIDING(ps) && !SKY_RIDING(ps)){
        if(r->nextUse>level.time)cmd->buttons&=~BUTTON_POWERLEVEL;
        return qfalse;
    }
    ps->commandTime=cmd->serverTime;
    if(p->r.svFlags&SVF_BOT)return qtrue;
    for(i=0;i<2;i++){
        int a=(short)(cmd->angles[i]+ps->delta_angles[i]);
        if(i==PITCH){
            if(a>15500)a=15500;
            if(a< -15500)a=-15500;
            ps->delta_angles[i]=a-cmd->angles[i];
        }
        ps->viewangles[i]=SHORT2ANGLE(a);
    }
    ps->viewangles[ROLL]=0;
    r->inputTime=level.time;
    r->forward=cmd->forwardmove/127.0f;
    r->right=cmd->rightmove/127.0f;
    r->vertical=cmd->upmove/127.0f;
    r->soar=(cmd->buttons&BUTTON_JUMP)!=0;
    r->boost=(cmd->buttons&BUTTON_BOOST)!=0;
    r->brake=(cmd->buttons&BUTTON_BLOCK)!=0;
    return qtrue;
}


static int ShipEnemy(int id,float *range) {
    int n,best=-1;
    float d;
    *range=1000000;
    for(n=0;n<level.maxclients;n++){
        if(n==id || !ShipAlive(&g_entities[n]) || ZEQ_AI_AreAllies(&g_entities[id],&g_entities[n]))continue;
        d=Distance(level.clients[n].ps.origin,level.clients[id].ps.origin);
        if(d<*range){*range=d;best=n;}
    }
    return best;
}

static void ShipBotSearch(void) {
    int n,i;
    float d;
    for(n=0;n<level.maxclients;n++){
        gentity_t *p=&g_entities[n];
        rider_t *r=&riders[n];
        gentity_t *leader=NULL;
        zeqAIDialogueOrder_t order;
        if(!(p->r.svFlags&SVF_BOT) || r->ship || AIR_RIDING(&p->client->ps) || level.time<r->nextEscort || !ShipAlive(p))continue;
        r->nextEscort=level.time+150;
        if(ZEQ_AI_RoundsInputLocked(p) || ASC_TournamentInputLocked(n))continue;
        order=ZEQ_AI_DialogueGetOrder(p,&leader);
        if(order==ZEQ_AI_DIALOGUE_ORDER_FOLLOW){
            if(leader && ShipAlive(leader) && SKY_RIDING(&leader->client->ps))
                CarUse(n,leader->s.number);
            else if(leader && riders[leader->s.number].ship && ShipAlive(leader))
                ShipBoard(n,qfalse,leader->s.number);
            continue;
        }
        if(order!=ZEQ_AI_DIALOGUE_ORDER_NONE || level.time<r->nextBot)continue;
        r->nextBot=level.time+600+n*5;
        for(i=0;i<numShips;i++){
            if(ships[i].pilot>=0 || Distance(p->client->ps.origin,ships[i].body->r.currentOrigin)>2400)continue;
            if(ShipEnemy(n,&d)>=0 && d>11000)ShipBoard(n,qtrue,-1);
            break;
        }
    }
}

/* Swept box even at turbo speed. A blocked axis still permits sliding or climbing. */
static void ShipSweep(shuttle_t *s,float dt,qboolean bot) {
    int i;
    gentity_t *e=s->body;
    trace_t tr;
    vec3_t end;
    {
        float remaining=dt;
        for(i=0;i<3 && remaining>0;i++){
            float inward;
            if(VectorLength(s->velocity)<1)break;
            VectorMA(e->r.currentOrigin,remaining,s->velocity,end);
            trap_Trace(&tr,e->r.currentOrigin,e->r.mins,e->r.maxs,end,e->s.number,MASK_PLAYERSOLID);
            if(tr.startsolid || tr.allsolid){VectorClear(s->velocity);break;}
            VectorCopy(tr.endpos,e->r.currentOrigin);
            if(tr.fraction==1)break;
            remaining*=1-tr.fraction;
            inward=DotProduct(s->velocity,tr.plane.normal);
            VectorMA(s->velocity,-inward,tr.plane.normal,s->velocity);
            if(bot && fabs(tr.plane.normal[2])<.6f)s->velocity[2]=AirApproach(s->velocity[2],shuttleFlight.lift,shuttleFlight.liftThrust*dt);
        }
    }
    ShipLink(s);
}

static void ShipDrive(shuttle_t *s,float dt) {
    int id=s->pilot,i,target;
    rider_t *r=&riders[id];
    gentity_t *e=s->body;
    playerState_t *ps=&level.clients[id].ps;
    vec3_t wish,angles,forward,right;
    float yaw,turn,d,scale;
    qboolean bot=(g_entities[id].r.svFlags&SVF_BOT)!=0;
    if(ZEQ_AI_RoundsInputLocked(&g_entities[id]) || ASC_TournamentInputLocked(id)){
        VectorClear(s->velocity);s->yawRate=0;ShipLink(s);return;
    }
    if(bot){
        target=ShipEnemy(id,&d);
        if(target<0 || d<4100 || level.time-r->boarded>26000){
            if(!ShipExit(id))VectorClear(s->velocity);
            return;
        }
        VectorSubtract(level.clients[target].ps.origin,e->r.currentOrigin,wish);
        vectoangles(wish,angles);
        yaw=angles[YAW];
        wish[2]+=1800;
        scale=Com_Clamp(1800,23000,d*1.4f);
        VectorNormalize(wish);
        VectorScale(wish,scale/shuttleFlight.turbo,wish);
        wish[2]=Com_Clamp(-1,1,wish[2]*shuttleFlight.turbo/shuttleFlight.lift);
    }else{
        if(level.time-r->inputTime>350)r->forward=r->right=r->vertical=0;
        yaw=ps->viewangles[YAW];
        VectorSet(angles,0,s->yaw,0);
        AngleVectors(angles,forward,right,NULL);
        VectorScale(forward,r->forward,wish);
        VectorMA(wish,r->right,right,wish);
        wish[2]=r->vertical;
        if(VectorLength(wish)>1)VectorNormalize(wish);
    }
    turn=AirSteer(&shuttleFlight,&s->yawRate,AngleSubtract(yaw,s->yaw),dt);
    s->yaw=AngleNormalize360(s->yaw+turn);
    if(bot)VectorSet(ps->viewangles,0,s->yaw,0);
    for(i=0;i<4;i++){
        int n=s->crew[i];
        if(n<0 || n==id)continue;
        level.clients[n].ps.delta_angles[YAW]=(short)(level.clients[n].ps.delta_angles[YAW]+ANGLE2SHORT(turn));
        level.clients[n].ps.viewangles[YAW]=AngleNormalize360(level.clients[n].ps.viewangles[YAW]+turn);
    }
    AirAccelerate(&shuttleFlight,s->velocity,wish,bot || r->boost,!bot && r->brake,dt);
    ShipSweep(s,dt,bot);
}

static void ShipWalk(int id,float dt) {
    rider_t *r=&riders[id];
    playerState_t *ps=&level.clients[id].ps;
    float a=(ps->viewangles[YAW]-r->ship->yaw)*M_PI/180;
    float dx,dy,x,y;
    ps->legsAnim=ps->torsoAnim=ANIM_IDLE;
    if(r->ship->pilot==id || level.time-r->inputTime>350)return;
    dx=r->forward*cos(a)+r->right*sin(a);
    dy=r->forward*sin(a)-r->right*cos(a);
    x=Com_Clamp(604,1090,r->x+dx*215*dt);
    y=Com_Clamp(-62,62,r->y+dy*215*dt);
    if(ShipFreeSpot(r->ship,id,x,r->y))r->x=x;
    if(ShipFreeSpot(r->ship,id,r->x,y))r->y=y;
    if(fabs(dx)+fabs(dy)>.05f)ps->legsAnim=ANIM_WALK;
}

static void ShipWreck(shuttle_t *s,int pad) {
    int i,id;
    gentity_t *body=s->body;
    VectorClear(s->velocity);
    s->yawRate=0;
    for(i=0;i<4;i++){
        id=s->crew[i];
        if(id<0)continue;
        if(!g_entities[id].inuse || !SHUTTLE_RIDING(&level.clients[id].ps))ShipDetach(id);
        else if(!ShipExit(id)){
            /* The deck is clear even if all outside traces failed. The
               wreck has no solid hull, so release in place. */
            ShipDetach(id);
            VehiclePlaceOutside(&g_entities[id],level.clients[id].ps.origin);
        }
    }
    body->s.otherEntityNum2=0;
    if(level.time-s->hull.destroyedAt>1500 && body->r.linked)trap_UnlinkEntity(body);
    if(level.time<s->hull.readyAt)return;
    if(!VehiclePadClear(body,ShipPadAt(pad))){
        s->hull.readyAt=level.time+1000;
        return;
    }
    VehicleReset(body,&s->hull,&shuttleHull,s->crew,4);
    s->yaw=studioMode?studioShips[pad].yaw:0;
    body->s.generic1=0;
    body->r.contents=CONTENTS_SOLID;
    VectorCopy(ShipPadAt(pad),body->r.currentOrigin);
    ShipLink(s);
    G_LogPrintf("Vehicle respawn %i\n",body->s.number);
}

void G_ShuttleFrame(void) {
    int i,k,id,first;
    float dt;
    if(!shuttlesActive || level.intermissiontime)return;
    dt=Com_Clamp(0,.1f,(level.time-shuttleClock)*.001f);
    shuttleClock=level.time;
    /* Apply damage before each family's regular ejection/pilot handover. */
    for(id=0;id<level.maxclients;id++){
        gentity_t *p=&g_entities[id];
        if(p->inuse && p->client && p->client->pers.connected==CON_CONNECTED &&
           p->client->sess.sessionTeam!=TEAM_SPECTATOR && AIR_RIDING(&p->client->ps))
            VehicleResolveDamage(p);
    }
    PodFrame(dt);
    CarFrame(dt);
    for(i=0;i<numShips;i++){
        shuttle_t *s=&ships[i];
        if(s->hull.readyAt){ShipWreck(s,i);continue;}
        first=-1;
        for(k=0;k<4;k++){
            id=s->crew[k];
            if(id<0)continue;
            if(!ShipAlive(&g_entities[id]) || !SHUTTLE_RIDING(&level.clients[id].ps)){
                if(!SHUTTLE_RIDING(&level.clients[id].ps) || !g_entities[id].inuse ||
                    level.clients[id].sess.sessionTeam==TEAM_SPECTATOR || !ShipExit(id))ShipDetach(id);
                continue;
            }
            if(first<0 || riders[id].boarded<riders[first].boarded)first=id;
        }
        /* A late arrival who switches team cannot eject the existing crew. */
        for(k=0;k<4 && first>=0;k++){
            id=s->crew[k];
            if(id>=0 && id!=first && !ZEQ_AI_AreAllies(&g_entities[first],&g_entities[id]))ShipExit(id);
        }
        if(s->pilot>=0)ShipDrive(s,dt);
        else if(VectorLengthSquared(s->velocity)>0){
            AirAccelerate(&shuttleFlight,s->velocity,vec3_origin,qfalse,qtrue,dt);
            ShipSweep(s,dt,qfalse);
        }
        for(k=0;k<4;k++){
            id=s->crew[k];
            if(id<0)continue;
            if(riders[id].escort){
                int leader=riders[id].escort-1;
                /* Releasing the controls is not disembarking. If no exit
                   is clear, stay aboard and retry rather than clipping. */
                if(riders[leader].ship!=s || !ShipAlive(&g_entities[leader]) ||
                    level.clients[leader].pers.enterTime!=riders[id].escortSession){
                    if(ShipExit(id))continue;
                }
            }
            ShipWalk(id,dt);
            ShipPlace(id);
        }
        s->body->s.otherEntityNum2=VehicleRepresentative(&s->hull)+1;
    }
    ShipBotSearch();
}
