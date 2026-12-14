#include "g_local.h"


static gentity_t *capsule;
static vec3_t carMins = {-152,-152,-48}, carMaxs = {152,152,80};

static qboolean fleetSpawned;
static vmCvar_t profileCvar;
static void FleetSpawn(void) {
    char map[MAX_QPATH];int i;
    trap_Cvar_VariableStringBuffer("mapname",map,sizeof(map));
    if(fleetSpawned || Q_stricmp(map,"WestCity"))return;
    fleetSpawned=qtrue;
    for(i=0;i<6;i++) {
        gentity_t *ship=G_Spawn();char model[MAX_QPATH];
        Com_sprintf(model,sizeof(model),"models/freezer_ship/part%d.md3",i);
        ship->classname="freezer_spaceship";ship->s.eType=ET_GENERAL;
        ship->s.modelindex=G_ModelIndex(model);ship->s.time2=27491;ship->s.generic1=2250;
        ship->s.pos.trType=TR_STATIONARY;VectorSet(ship->s.pos.trBase,247000,0,0);
        VectorCopy(ship->s.pos.trBase,ship->r.currentOrigin);
        VectorSet(ship->r.mins,-9000,-9000,0);VectorSet(ship->r.maxs,9000,9000,9000);
        ship->r.contents=0;trap_LinkEntity(ship);
    }
}

void G_CapsuleVehicleInit(void) { capsule=NULL;fleetSpawned=qfalse;trap_Cvar_Register(&profileCvar,"g_vehicleProfile","0",0);FleetSpawn(); }
static qboolean CapsuleMap(void) {
    char map[MAX_QPATH];
    trap_Cvar_VariableStringBuffer("mapname",map,sizeof(map));
    if (!map[0]) trap_Cvar_VariableStringBuffer("sv_mapname",map,sizeof(map));
    return !Q_stricmp(map,"WestCity");
}

static qboolean CapsuleExit(gentity_t *driver, qboolean force) {
    vec3_t pos, end, mins={-15,-15,-24}, maxs={15,15,32};
    trace_t tr;
    int i;
    if (!capsule || capsule->s.otherEntityNum != driver->s.number) return qfalse;
    for(i=0;i<8;i++) {
        VectorCopy(capsule->r.currentOrigin,pos);
        pos[0]+=250*cos(i*M_PI/4); pos[1]+=250*sin(i*M_PI/4);
        trap_Trace(&tr,capsule->r.currentOrigin,mins,maxs,pos,driver->s.number,MASK_PLAYERSOLID);
        if(tr.startsolid || tr.allsolid || tr.fraction<1) continue;
        VectorCopy(pos,end); end[2]-=256;
        trap_Trace(&tr,pos,mins,maxs,end,driver->s.number,MASK_PLAYERSOLID);
        if(tr.startsolid || tr.allsolid) continue;
        VectorCopy(tr.endpos,pos); pos[2]+=1;
        break;
    }
    if(i==8 && !force) return qfalse;
    if(i==8) {VectorCopy(capsule->r.currentOrigin,pos);pos[2]+=128;}
    driver->client->ps.pm_flags &= ~PMF_CAPSULE;
    driver->client->ps.eFlags &= ~EF_NODRAW;
    driver->client->ps.stats[stVehicleSpeed]=0;
    VectorCopy(pos,driver->client->ps.origin);
    VectorClear(driver->client->ps.velocity);
    driver->client->ps.eFlags ^= EF_TELEPORT_BIT;
    VectorCopy(mins,driver->r.mins);VectorCopy(maxs,driver->r.maxs);
    VectorCopy(pos,driver->r.currentOrigin);trap_LinkEntity(driver);
    capsule->s.otherEntityNum=ENTITYNUM_NONE;
    capsule->r.contents=CONTENTS_SOLID;trap_LinkEntity(capsule);
    return qtrue;
}

static void CapsuleThink(gentity_t *car) {
    int id=car->s.otherEntityNum;
    if(id>=0 && id<level.maxclients) {
        gentity_t *driver=&g_entities[id];
        if(!driver->client || driver->client->pers.connected!=CON_CONNECTED) {
            car->s.otherEntityNum=ENTITYNUM_NONE;car->r.contents=CONTENTS_SOLID;trap_LinkEntity(car);
        } else if(driver->client->sess.sessionTeam==TEAM_SPECTATOR ||
                  (driver->client->ps.bitFlags & (isDead|isUnconcious)) ||
                  !(driver->client->ps.pm_flags & PMF_CAPSULE)) CapsuleExit(driver,qtrue);
    }
    car->nextthink=level.time+50;
}

static void CapsuleCreate(gentity_t *player) {
    vec3_t forward,angles,start,end;
    trace_t tr;
    int i;
    if(!CapsuleMap() || capsule || (player->r.svFlags & SVF_BOT)) return;
    for(i=0;i<4;i++) {
        VectorSet(angles,0,player->client->ps.viewangles[YAW]+i*90,0);
        AngleVectors(angles,forward,NULL,NULL);
        VectorMA(player->client->ps.origin,320,forward,start);start[2]+=256;
        trap_Trace(&tr,start,carMins,carMaxs,start,player->s.number,MASK_PLAYERSOLID);
        if(tr.startsolid || tr.allsolid) continue;
        VectorCopy(start,end);end[2]-=4096;
        trap_Trace(&tr,start,carMins,carMaxs,end,player->s.number,MASK_PLAYERSOLID);
        if(!tr.startsolid && !tr.allsolid && tr.fraction<1 && tr.plane.normal[2]>.7) break;
    }
    if(i==4) return;
    capsule=G_Spawn();capsule->classname="capsule_vehicle";
    capsule->s.eType=ET_GENERAL;
    capsule->s.modelindex=G_ModelIndex("models/vehicles/capsule_car.md3");
    capsule->s.otherEntityNum=ENTITYNUM_NONE;
    capsule->s.pos.trType=TR_INTERPOLATE;
    VectorCopy(tr.endpos,capsule->s.pos.trBase);capsule->s.pos.trBase[2]+=1;
    VectorCopy(capsule->s.pos.trBase,capsule->r.currentOrigin);
    capsule->s.apos.trType=TR_INTERPOLATE;
    VectorSet(capsule->s.apos.trBase,0,player->client->ps.viewangles[YAW],0);
    VectorCopy(carMins,capsule->r.mins);VectorCopy(carMaxs,capsule->r.maxs);
    capsule->r.contents=CONTENTS_SOLID;
    capsule->think=CapsuleThink;capsule->nextthink=level.time+50;
    trap_LinkEntity(capsule);
}

void G_CapsuleVehiclePrepare(gentity_t *player) {
    if(!(player->client->ps.bitFlags & (isDead|isUnconcious)) &&
       !level.intermissiontime) CapsuleCreate(player);
}
void G_CapsuleVehicleUpdate(gentity_t *driver) {
    if(!capsule || capsule->s.otherEntityNum!=driver->s.number) return;
    if(!(driver->client->ps.pm_flags & PMF_CAPSULE)) {CapsuleExit(driver,qtrue);return;}
    VectorCopy(driver->client->ps.origin,capsule->r.currentOrigin);
    VectorCopy(driver->client->ps.origin,capsule->s.pos.trBase);
    VectorSet(capsule->s.apos.trBase,0,driver->client->ps.stats[stVehicleYaw]*.1f,0);
    capsule->r.contents=0;trap_LinkEntity(capsule);
}
void G_CapsuleVehicleCommand(gentity_t *player, qboolean recall) {
    vec3_t angles;
    trace_t tr;
    if(!CapsuleMap() || player->client->sess.sessionTeam==TEAM_SPECTATOR ||
       (player->client->ps.bitFlags & (isDead|isUnconcious|isTransforming)) ||
       level.intermissiontime) return;
    if(recall) {
        if(!g_cheats.integer) {trap_SendServerCommand(player->s.number,"print \"vehicle_call requiere /devmap WestCity.\n\"");return;}
        if(capsule && capsule->s.otherEntityNum!=ENTITYNUM_NONE) return;
        if(capsule) {G_FreeEntity(capsule);capsule=NULL;}
        CapsuleCreate(player);return;
    }
    if(player->client->ps.pm_flags & PMF_CAPSULE) {
        if(!CapsuleExit(player,qfalse)) trap_SendServerCommand(player->s.number,"print \"No hay espacio seguro para salir.\n\"");
        return;
    }
    CapsuleCreate(player);
    if(!capsule || Distance(player->client->ps.origin,capsule->r.currentOrigin)>380) {
        trap_SendServerCommand(player->s.number,"print \"Acercate al coche Capsule para entrar.\n\"");return;
    }
    if(capsule->s.otherEntityNum!=ENTITYNUM_NONE) {
        trap_SendServerCommand(player->s.number,"print \"El coche ya tiene conductor.\n\"");return;
    }
    capsule->r.contents=0;trap_LinkEntity(capsule);
    trap_Trace(&tr,capsule->r.currentOrigin,carMins,carMaxs,capsule->r.currentOrigin,player->s.number,MASK_PLAYERSOLID);
    if(tr.startsolid || tr.allsolid) {capsule->r.contents=CONTENTS_SOLID;trap_LinkEntity(capsule);return;}
    capsule->s.otherEntityNum=player->s.number;
    player->client->ps.pm_flags|=PMF_CAPSULE;
    player->client->ps.eFlags|=EF_NODRAW;
    player->client->ps.bitFlags&=~(usingFlight|usingSoar|usingBoost|usingZanzoken|usingMelee);
    player->client->ps.lockedTarget=0;
    player->client->ps.stats[stChargePercentPrimary]=0;
    player->client->ps.stats[stChargePercentSecondary]=0;
    player->client->ps.stats[stVehicleYaw]=(int)(AngleNormalize360(capsule->s.apos.trBase[YAW])*10);
    player->client->ps.stats[stVehicleSpeed]=0;
    player->client->ps.stats[stVehicleType]=(int)Com_Clamp(0,2,trap_Cvar_VariableIntegerValue("g_vehicleProfile"));
    VectorCopy(capsule->r.currentOrigin,player->client->ps.origin);
    VectorClear(player->client->ps.velocity);
    VectorSet(angles,0,capsule->s.apos.trBase[YAW],0);SetClientViewAngle(player,angles);
    player->client->ps.eFlags^=EF_TELEPORT_BIT;
    VectorCopy(carMins,player->r.mins);VectorCopy(carMaxs,player->r.maxs);
    VectorCopy(capsule->r.currentOrigin,player->r.currentOrigin);trap_LinkEntity(player);
}


#include "g_shuttle.inc"
