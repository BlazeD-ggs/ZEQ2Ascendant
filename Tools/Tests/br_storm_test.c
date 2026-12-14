#include "../../Game/Game/g_local.h"
#include "../../Game/Game/zeq_ai_team.h"
#include "../../Game/Game/bg_shuttle.h"
#include <assert.h>
level_locals_t level;
gentity_t g_entities[MAX_GENTITIES];
vmCvar_t g_ascendantBattleRoyale,g_ascendantPowerTournament;
static gclient_t clients[2];
static qboolean zeqAIRoundParticipant[MAX_CLIENTS],zeqAIRoundEliminated[MAX_CLIENTS],zeqAIRoundActive=qtrue;
static int zeqAIRoundFinishTime,pulses,deaths;
void QDECL Com_Error(int code,const char *fmt,...){abort();}
void QDECL Com_Printf(const char *fmt,...){}
void QDECL G_Printf(const char *fmt,...){}
void trap_SetConfigstring(int i,const char *s){}
static int seatExposures;
void G_VehicleStormExposure(gentity_t *e){if(AIR_RIDING(&e->client->ps))seatExposures++;}
void G_StormUltimatePulse(gentity_t *e,qboolean first){pulses++;}
qboolean ZEQ_AI_RoundsHandleDeath(gentity_t *e){deaths++;zeqAIRoundEliminated[e-g_entities]=qtrue;return qtrue;}
static int blocked,evacuations;
void trap_Trace(trace_t *tr,const vec3_t start,const vec3_t mins,const vec3_t maxs,const vec3_t end,int pass,int mask){
    memset(tr,0,sizeof(*tr));tr->fraction=1;tr->startsolid=blocked;
}
void TeleportPlayer(gentity_t *e,vec3_t dest,vec3_t angles){
    VectorCopy(dest,e->client->ps.origin);evacuations++;
}
gentity_t *G_Find(gentity_t *from,int offset,const char *key){
    int i=from?(int)(from-g_entities)+1:2;
    if(offset==FOFS(targetname))return NULL;
    return i<9?&g_entities[i]:NULL;
}
#include "../../Game/Game/g_brstorm.inc"
int main(void){
    brStormFrame_t frame,prev;
    int i,t,seen=0,last=-1;
    playerState_t *ps=&clients[0].ps;
    level.clients=clients;level.maxclients=2;
    g_ascendantBattleRoyale.integer=1;
    for(i=2;i<9;i++)VectorSet(g_entities[i].s.origin,i*9000,(i%3)*7100,0);
    for(i=0;i<100;i++){
        BR_StartStorm(1000,61000);assert(brPrevious!=last);last=brPrevious;
        seen|=1<<brPrevious;
        for(t=1000;t<55000;t+=10800){
            int m;
            brStormFrame_t end;
            BG_StormFrame(&brPlan,t,&prev);
            BG_StormFrame(&brPlan,t+3600,&frame);
            assert(frame.moving && frame.radius==prev.radius && frame.x==prev.x && frame.y==prev.y);
            BG_StormFrame(&brPlan,t+10800,&end);
            for(m=3700;m<10800;m+=100){
                BG_StormFrame(&brPlan,t+m,&frame);
                assert(frame.moving && frame.radius<prev.radius && frame.radius>end.radius);
                prev=frame;
            }
        }
        BG_StormFrame(&brPlan,1000,&prev);
        for(t=1100;t<62000;t+=100){
            float dx,dy;
            BG_StormFrame(&brPlan,t,&frame);
            dx=frame.x-prev.x;dy=frame.y-prev.y;
            assert(sqrt(dx*dx+dy*dy)+frame.radius<=prev.radius+.05f);
            prev=frame;
        }
        assert(frame.x==brPlan.goalX && frame.y==brPlan.goalY);
    }
    t=0;for(i=0;i<7;i++)if(seen&(1<<i))t++;
    assert(t>=5);
    zeqAIRoundParticipant[0]=1;g_entities[0].client=&clients[0];g_entities[0].inuse=1;
    clients[0].pers.connected=CON_CONNECTED;g_entities[0].takedamage=1;
    ps->persistant[PERS_ASC_TOURNAMENT]=2;ps->powerLevel[plHealth]=ps->powerLevel[plMaximum]=30000;
    {
        vec3_t course;
        level.time=1000;
        BG_StormFrame(&brPlan,11800,&frame);
        VectorSet(ps->origin,frame.x,frame.y,0);
        assert(!G_BRStormEscape(g_entities,course));
        ps->origin[0]+=frame.radius*.96f;
        assert(G_BRStormEscape(g_entities,course) && course[0]<0 && fabs(course[1])<1);
        zeqAIRoundEliminated[0]=qtrue;assert(!G_BRStormEscape(g_entities,course));
        zeqAIRoundEliminated[0]=qfalse;
        puts("PASS: bot heads for next disk before motion and stops escape inside");
    }
    VectorSet(ps->origin,900000,0,0);
    ps->stats[stVehicleType]=SHUTTLE_HELM;
    level.time=1100;G_BRUpdateStorm();assert(pulses==1);
    level.time=1999;G_BRUpdateStorm();assert(pulses==1);
    level.time=2000;G_BRUpdateStorm();assert(pulses==2);
    assert(seatExposures==3); /* Hull clock runs between personal pulses. */
    ps->stats[stVehicleType]=0;
    BG_TournamentBeginKnockout(ps);
    level.time=2100;G_BRUpdateStorm();
    level.time=12099;G_BRUpdateStorm();assert(!deaths);
    BG_StormFrame(&brPlan,12100,&frame);VectorSet(ps->origin,frame.x,frame.y,0);
    level.time=12100;G_BRUpdateStorm();assert(!deaths);
    assert(BG_TournamentApplyReviveEnergy(ps,ASC_TOURNAMENT_REVIVE_REQUIRED_MS));
    assert(!BG_TournamentIsKnockedOut(ps) && ps->powerLevel[plHealth]>0);
    BG_TournamentBeginKnockout(ps);ps->origin[0]=900000;
    level.time=12500;G_BRUpdateStorm();level.time=22499;G_BRUpdateStorm();assert(!deaths);
    level.time=22500;G_BRUpdateStorm();assert(deaths==1 && ps->bitFlags&isDead);
    level.time++;G_BRUpdateStorm();assert(deaths==1);
    assert(!G_BRPortalBlocked("kami_t2"));
    zeqAIRoundEliminated[0]=0;ps->bitFlags=0;ps->powerups[PW_STATE]=0;
    ps->persistant[PERS_ASC_TOURNAMENT]=0;ps->powerLevel[plHealth]=30000;
    BR_StartStorm(1000,61000);
    VectorSet(brPlan.room,0,607,-28579);
    VectorSet(brPlan.palace,-156000,-56909,49720);
    brPlan.x=brPlan.goalX=-155000;brPlan.y=brPlan.goalY=-56909;
    brPlan.radius=2000;brPlan.lastRadius=240;
    VectorCopy(brPlan.room,ps->origin);
    pulses=0;level.time=2000;G_BRUpdateStorm();
    assert(!evacuations && !pulses && !G_BRPortalBlocked("kami_t2"));
    level.time=56000;blocked=1;
    assert(G_BRPortalBlocked("kami_t2") && !G_BRPortalBlocked("kami_t1"));
    G_BRUpdateStorm();assert(!evacuations && pulses==1);
    blocked=0;level.time++;G_BRUpdateStorm();
    assert(evacuations==1 && ps->origin[0]==-156000 && pulses==1);
    BR_ClearStorm();assert(!G_BRPortalBlocked("kami_t2"));
    puts("PASS: room tracks palace, blocked exit still toxic, evacuation, one-way lock and reset");
    g_ascendantPowerTournament.integer=1;BR_StartStorm(1000,61000);assert(!brPlan.end);
    puts("PASS: nested circles, five distinct finals, cooldown, KO 9999/10000, safe reentry, revive, single elimination, ToP exclusion");
    return 0;
}
