#include "bg_brstorm.h"
static brStormPlan_t brPlan;
static vec3_t brExitAngles;
static qboolean brDoorClosed;
static int brPulse[MAX_CLIENTS],brKOAt[MAX_CLIENTS],brSession[MAX_CLIENTS],brPrevious=-1;

static void BR_ClearStorm(void) {
    brPlan.end=0;
    brDoorClosed=qfalse;
    trap_SetConfigstring(CS_BR_STORM,"");
}
static float BR_Dist2(const float *a,const float *b) {
    float x=a[0]-b[0],y=a[1]-b[1];return x*x+y*y;
}
static void BR_FindRoom(void) {
    gentity_t *inside=G_Find(NULL,FOFS(targetname),"kami_t2");
    gentity_t *outside=G_Find(NULL,FOFS(targetname),"kami_t1");
    brDoorClosed=qfalse;
    VectorClear(brPlan.room);
    VectorClear(brPlan.palace);
    if(!inside || !outside || outside->s.origin[2]<=inside->s.origin[2])return;
    VectorCopy(inside->s.origin,brPlan.room);
    VectorCopy(outside->s.origin,brPlan.palace);
    VectorCopy(outside->s.angles,brExitAngles);
}
static qboolean BR_ClosedAt(const brStormFrame_t *f) {
    float x=brPlan.palace[0]-f->x,y=brPlan.palace[1]-f->y;
    return brPlan.palace[2]>brPlan.room[2] && x*x+y*y>=f->radius*f->radius;
}
qboolean G_BRPortalBlocked(const char *target) {
    brStormFrame_t f;
    if(!target || !brPlan.end || level.time<brPlan.start || !zeqAIRoundActive || zeqAIRoundFinishTime
       || !g_ascendantBattleRoyale.integer || g_ascendantPowerTournament.integer || Q_stricmp(target,"kami_t2"))return qfalse;
    BG_StormFrame(&brPlan,level.time,&f);
    return brDoorClosed || BR_ClosedAt(&f);
}
/* Reserve space for other evacuees. Do not teleport through a wall. */
static qboolean BR_Evacuate(gentity_t *e) {
    trace_t tr;
    vec3_t dest,base;
    int i;
    VectorCopy(brPlan.palace,base);
    base[2]+=1;
    for(i=0;i<25;i++){
        VectorCopy(base,dest);
        dest[0]+=((i%5+2)%5-2)*64;
        dest[1]-=(i/5)*64;
        trap_Trace(&tr,base,NULL,NULL,dest,e->s.number,MASK_SOLID);
        if(tr.startsolid || tr.allsolid || tr.fraction<1)continue;
        trap_Trace(&tr,dest,e->r.mins,e->r.maxs,dest,e->s.number,MASK_PLAYERSOLID);
        if(tr.startsolid || tr.allsolid || tr.fraction<1)continue;
        dest[2]-=1;
        TeleportPlayer(e,dest,brExitAngles);
        return qtrue;
    }
    return qfalse;
}
static void BR_StartStorm(int start,int end) {
    gentity_t *spot=NULL;
    static vec3_t positions[MAX_GENTITIES];
    vec3_t center,low,high;
    int chosen[5],count=0,n,i,j,k,goal;
    float nearest,best,radius;
    if(g_ascendantPowerTournament.integer){BR_ClearStorm();return;}
    while((spot=G_Find(spot,FOFS(classname),"info_player_deathmatch"))!=NULL && count<MAX_GENTITIES){
        VectorCopy(spot->s.origin,positions[count]);count++;
    }
    if(!count)for(i=0;i<level.maxclients;i++)if(zeqAIRoundParticipant[i]){
        VectorCopy(level.clients[i].ps.origin,positions[count]);count++;
    }
    if(!count){BR_ClearStorm();return;}
    VectorCopy(positions[0],low);VectorCopy(low,high);
    for(i=1;i<count;i++)for(j=0;j<2;j++){
        if(positions[i][j]<low[j])low[j]=positions[i][j];
        if(positions[i][j]>high[j])high[j]=positions[i][j];
    }
    VectorAdd(low,high,center);VectorScale(center,.5f,center);
    radius=2048;
    for(i=0;i<count;i++){
        float d=sqrt(BR_Dist2(center,positions[i]));
        if(d>radius)radius=d;
    }
    /* Five dispersed playable landmarks, independent of spawn ordering/density. */
    chosen[0]=0;
    for(n=1;n<5 && n<count;n++){
        best=0;
        for(i=0;i<count;i++){
            nearest=1e30f;
            for(j=0;j<n;j++){float d=BR_Dist2(positions[i],positions[chosen[j]]);if(d<nearest)nearest=d;}
            if(nearest>best){best=nearest;k=i;}
        }
        if(best<1)break;
        chosen[n]=k;
    }
    goal=rand()%n;
    if(n>1 && chosen[goal]==brPrevious)goal=(goal+1+rand()%(n-1))%n;
    brPrevious=chosen[goal];
    brPlan.start=start;brPlan.end=end;brPlan.x=(int)center[0];brPlan.y=(int)center[1];
    brPlan.goalX=(int)positions[brPrevious][0];brPlan.goalY=(int)positions[brPrevious][1];
    brPlan.lastRadius=(int)Com_Clamp(240,1200,radius*.045f);
    brPlan.radius=(int)(radius*1.08f)+brPlan.lastRadius+8;
    memset(brPulse,0,sizeof(brPulse));memset(brKOAt,0,sizeof(brKOAt));
    BR_FindRoom();
    trap_SetConfigstring(CS_BR_STORM,va("%d %d %d %d %d %d %d %d %d %d %d %d %d %d",start,end,brPlan.x,brPlan.y,brPlan.radius,brPlan.goalX,brPlan.goalY,brPlan.lastRadius,
        (int)brPlan.room[0],(int)brPlan.room[1],(int)brPlan.room[2],(int)brPlan.palace[0],(int)brPlan.palace[1],(int)brPlan.palace[2]));
    G_Printf("BR storm: %d candidate zones, final center %d %d, radius %d\n",n,brPlan.goalX,brPlan.goalY,brPlan.lastRadius);
}
void G_BRUpdateStorm(void) {
    int i;
    brStormFrame_t f;
    if(!brPlan.end)return;
    if(!zeqAIRoundActive || zeqAIRoundFinishTime || !g_ascendantBattleRoyale.integer || g_ascendantPowerTournament.integer){
        BR_ClearStorm();return;
    }
    if(level.time<brPlan.start)return;
    BG_StormFrame(&brPlan,level.time,&f);
    if(BR_ClosedAt(&f))brDoorClosed=qtrue;
    for(i=0;i<level.maxclients;i++){
        gentity_t *e=&g_entities[i];
        playerState_t *ps=&level.clients[i].ps;
        qboolean inside;
        float x,y;
        if(!zeqAIRoundParticipant[i] || zeqAIRoundEliminated[i] || !e->inuse || !e->client
            || e->client->pers.connected!=CON_CONNECTED || e->client->sess.sessionTeam==TEAM_SPECTATOR
            || (ps->bitFlags&isDead) || brSession[i]!=e->client->pers.enterTime){
            brKOAt[i]=brPulse[i]=0;
            if(e->client)brSession[i]=e->client->pers.enterTime;
            continue;
        }
        inside=BG_BRInsideRoom(&brPlan,ps->origin);
        if(inside && brDoorClosed && BR_Evacuate(e))inside=qfalse;
        x=ps->origin[0]-f.x;y=ps->origin[1]-f.y;
        if(inside ? !brDoorClosed : x*x+y*y<=f.radius*f.radius){
            brKOAt[i]=brPulse[i]=0;
            continue;
        }
        if(BG_TournamentIsKnockedOut(ps)){
            if(!brKOAt[i])brKOAt[i]=level.time;
            if(level.time-brKOAt[i]<10000)continue;
            ps->bitFlags&=~(isUnconcious|isCrashed|isStruggling);
            ps->bitFlags|=isDead;ps->powerups[PW_STATE]=-2;
            ps->persistant[PERS_ATTACKER]=ENTITYNUM_WORLD;e->client->lasthurt_client=ENTITYNUM_WORLD;
            BG_AddPredictableEventToPlayerstate(EV_DEATH,0,ps);
            ZEQ_AI_RoundsHandleDeath(e);
        }else{
            brKOAt[i]=0;
            if(ps->powerLevel[plHealth]<=0 || !e->takedamage || e->client->noclip || (e->flags&FL_GODMODE)
                || (ps->eFlags&(EF_SPAWN_PROTECTED|EF_TRANSFORM_WAVE)))continue;
            G_VehicleStormExposure(e);
            if(level.time<brPulse[i])continue;
            G_StormUltimatePulse(e,!brPulse[i]);
            brPulse[i]=level.time+ASC_GENKI_PULSE_MS;
        }
    }
}
/* Navigate by the public circle schedule, never by hidden player positions. */
qboolean G_BRStormEscape(gentity_t *e,vec3_t direction) {
    brStormFrame_t current,next;
    int span;
    float distance;
    VectorClear(direction);
    if(!brPlan.end || level.time<brPlan.start || !zeqAIRoundActive || zeqAIRoundFinishTime
       || !g_ascendantBattleRoyale.integer || g_ascendantPowerTournament.integer
       || !zeqAIRoundParticipant[e->s.number] || zeqAIRoundEliminated[e->s.number])return qfalse;
    if(BG_BRInsideRoom(&brPlan,e->client->ps.origin))return qfalse;
    BG_StormFrame(&brPlan,level.time,&current);
    span=(brPlan.end-brPlan.start)*9/50;
    BG_StormFrame(&brPlan,brPlan.start+(current.phase+1)*span,&next);
    VectorSet(direction,next.x-e->client->ps.origin[0],next.y-e->client->ps.origin[1],0);
    distance=VectorLength(direction);
    /* Leave margin to brake. Within the interior, sweep rather than pile up. */
    if(distance>next.radius*.84f)return qtrue;
    if(distance<next.radius*.55f)VectorClear(direction);
    return qfalse;
}
