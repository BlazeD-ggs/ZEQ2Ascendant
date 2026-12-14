#include "g_local.h"

/* Spawn patrol graph. World geometry is checked when planning and moving;
 * other players are handled locally and never permanently remove an edge. */
#define PN 384
#define PE 1536
#define PR 64
typedef struct { vec3_t pos; int goal; } patrolNode_t;
typedef struct { int a,b,blockedUntil; float cost; } patrolEdge_t;
typedef struct {
    int active,spawn,lastTime,goal,route[PR],length,cursor;
    int nextPlan,nextProbe,nextProgress,stalls,escapeUntil;
    int visited[PN]; vec3_t lastOrigin,steer,entry; float yaw; int entryActive;
    float altitude,targetAltitude,turnRate;int nextAltitude,soarDistance;
} patrolBot_t;
static patrolNode_t nodes[PN];
static patrolEdge_t edges[PE];
static patrolBot_t bots[MAX_CLIENTS];
static int nodeCount,edgeCount;
static vmCvar_t enabled,debug;
static char navText[65536];
static vec3_t navMins={-18,-18,-24},navMaxs={18,18,32};

static void PatrolTrace(trace_t *tr,const vec3_t a,const vec3_t b,int ignore,int mask) {
    vec3_t upA,upB;
    trap_Trace(tr,a,navMins,navMaxs,b,ignore,mask);
    /* The movement engine can step 18 units. A low curb must not be treated
     * like a building wall by the look-ahead, or a walking bot would stop. */
    if(!tr->startsolid && !tr->allsolid && tr->fraction<1 && ignore>=0 && ignore<MAX_CLIENTS
        && g_entities[ignore].client && !(g_entities[ignore].client->ps.bitFlags&usingFlight)) {
        VectorCopy(a,upA);VectorCopy(b,upB);upA[2]+=18;upB[2]+=18;
        trap_Trace(tr,upA,navMins,navMaxs,upB,ignore,mask);
    }
}
static qboolean PatrolClear(const vec3_t a,const vec3_t b,int ignore) {
    trace_t tr;
    /* Static navigation ignores bodies; players are temporary obstacles. */
    PatrolTrace(&tr,a,b,ignore,MASK_SOLID);
    return !tr.startsolid && !tr.allsolid && tr.fraction==1;
}
static qboolean PatrolSupported(const vec3_t a) {
    vec3_t down;trace_t tr;
    VectorCopy(a,down);down[2]-=256;
    trap_Trace(&tr,a,NULL,NULL,down,ENTITYNUM_NONE,MASK_SOLID);
    return !tr.startsolid && !tr.allsolid && tr.fraction<1 && tr.plane.normal[2]>.65f;
}
static void PatrolAddEdge(int a,int b) {
    vec3_t d;
    if(edgeCount>=PE || a==b)return;
    edges[edgeCount].a=a;edges[edgeCount].b=b;edges[edgeCount].blockedUntil=0;
    VectorSubtract(nodes[a].pos,nodes[b].pos,d);
    edges[edgeCount++].cost=VectorLength(d);
}
void ZEQ_AI_PatrolInit(void) {
    char map[MAX_QPATH],path[MAX_QPATH+24],*p,*t;
    fileHandle_t f=0;int bytes,i,a,b,n,e;gentity_t *spot=NULL;
    nodeCount=edgeCount=0;memset(bots,0,sizeof(bots));
    trap_Cvar_Register(&enabled,"g_botSpawnPatrol","1",0);
    trap_Cvar_Register(&debug,"g_botPatrolDebug","0",0);
    trap_Cvar_VariableStringBuffer("mapname",map,sizeof(map));
    Com_sprintf(path,sizeof(path),"maps/%s.patrol",map);
    bytes=trap_FS_FOpenFile(path,&f,FS_READ);
    if(bytes>0 && bytes<(int)sizeof(navText)-1) {
        trap_FS_Read(navText,bytes,f);navText[bytes]=0;trap_FS_FCloseFile(f);p=navText;
        t=COM_Parse(&p);
        if(!strcmp(t,"zeqpatrol1")) {
            n=atoi(COM_Parse(&p));e=atoi(COM_Parse(&p));
            if(n>0 && n<=PN && e>=0 && e<=PE) {
                nodeCount=n;
                for(i=0;i<n;i++) {
                    nodes[i].pos[0]=atof(COM_Parse(&p));nodes[i].pos[1]=atof(COM_Parse(&p));nodes[i].pos[2]=atof(COM_Parse(&p));
                    nodes[i].goal=atoi(COM_Parse(&p));
                    if(!p || fabs(nodes[i].pos[0])>1000000 || fabs(nodes[i].pos[1])>1000000 || fabs(nodes[i].pos[2])>1000000)break;
                }
                if(i!=n){nodeCount=edgeCount=0;e=-1;}
                else for(i=0;i<e;i++) {
                    a=atoi(COM_Parse(&p));b=atoi(COM_Parse(&p));
                    if(!p || a<0 || a>=n || b<0 || b>=n || a==b)break;
                    PatrolAddEdge(a,b);
                }
                if(i!=e)nodeCount=edgeCount=0;
            }
        }
    } else if(f)trap_FS_FCloseFile(f);
    if(!nodeCount) {
        /* Other maps get a conservative graph of actual spawn positions. */
        while((spot=G_Find(spot,FOFS(classname),"info_player_deathmatch"))!=NULL && nodeCount<PN) {
            VectorCopy(spot->s.origin,nodes[nodeCount].pos);nodes[nodeCount++].goal=1;
        }
        for(a=0;a<nodeCount;a++)for(b=a+1;b<nodeCount;b++) {
            vec3_t mid;VectorAdd(nodes[a].pos,nodes[b].pos,mid);VectorScale(mid,.5f,mid);
            if(PatrolClear(nodes[a].pos,nodes[b].pos,ENTITYNUM_NONE) && PatrolSupported(mid))PatrolAddEdge(a,b);
        }
    }
    G_Printf("Spawn patrol: %s, %d nodes, %d connections\n",map,nodeCount,edgeCount);
}

static void PatrolFlightPoint(gentity_t *bot,patrolBot_t *s,int node,vec3_t point) {
    VectorCopy(nodes[node].pos,point);
    if(bot->client->ps.states&canFly) {
        point[2]=s->altitude;
        /* Validate the complete raised leg. Fall back to the known graph
         * height when an overhang or rock occupies the selected air lane. */
        if(!PatrolClear(bot->client->ps.origin,point,bot->s.number))VectorCopy(nodes[node].pos,point);
    }
}
static int PatrolNearest(gentity_t *bot,patrolBot_t *s) {
    int i,j,best=-1;float dist,bestDist;vec3_t d;int candidates[8];float ds[8];
    for(i=0;i<8;i++){candidates[i]=-1;ds[i]=1e30f;}
    for(i=0;i<nodeCount;i++) {
        VectorSubtract(bot->client->ps.origin,nodes[i].pos,d);dist=VectorLengthSquared(d);
        for(j=0;j<8;j++)if(dist<ds[j]) {
            int k;for(k=7;k>j;k--){ds[k]=ds[k-1];candidates[k]=candidates[k-1];}
            ds[j]=dist;candidates[j]=i;break;
        }
    }
    bestDist=1e30f;s->entryActive=0;
    for(j=0;j<8;j++)if(candidates[j]>=0 && ds[j]<bestDist && PatrolClear(bot->client->ps.origin,nodes[candidates[j]].pos,bot->s.number)) {
        best=candidates[j];bestDist=ds[j];
    }
    if(best<0 && (bot->client->ps.states&canFly)) {
        /* Rejoin from a rooftop or after aerial combat in two safe legs:
         * horizontal to a street at current height, then descend there. */
        for(j=0;j<8;j++)if(candidates[j]>=0) {
            vec3_t entry;int n=candidates[j];
            VectorCopy(nodes[n].pos,entry);entry[2]=bot->client->ps.origin[2];
            if(PatrolClear(bot->client->ps.origin,entry,bot->s.number) && PatrolClear(entry,nodes[n].pos,bot->s.number)) {
                best=n;s->entryActive=1;VectorCopy(entry,s->entry);break;
            }
        }
    }
    return best;
}
static qboolean PatrolPlan(gentity_t *bot,patrolBot_t *s) {
    float dist[PN],score,bestScore=-1e30f;int parent[PN],done[PN],rev[PR];
    int start,u,v,i,j,best=-1,length=0,client=bot->s.number;float lowest,cost;
    start=PatrolNearest(bot,s);
    if(start<0)return qfalse;
    for(i=0;i<nodeCount;i++){dist[i]=1e30f;parent[i]=-1;done[i]=0;}
    dist[start]=0;
    for(j=0;j<nodeCount;j++) {
        lowest=1e29f;u=-1;
        for(i=0;i<nodeCount;i++)if(!done[i] && dist[i]<lowest){lowest=dist[i];u=i;}
        if(u<0)break;done[u]=1;
        for(i=0;i<edgeCount;i++) {
            if(edges[i].blockedUntil>level.time)continue;
            v=edges[i].a==u ? edges[i].b : (edges[i].b==u ? edges[i].a : -1);
            if(v<0 || done[v])continue;
            cost=dist[u]+edges[i].cost;
            if(cost<dist[v]){dist[v]=cost;parent[v]=u;}
        }
    }
    /* Reservoir sampling picks uniformly among reachable spawn goals.
     * Exclude the previous destination when another goal is available. */
    {
        int count=0;
        for(i=0;i<nodeCount;i++)if(nodes[i].goal && i!=start && i!=s->goal && dist[i]<1e29f) {
            count++;if(rand()%count==0)best=i;
        }
        if(best<0)for(i=0;i<nodeCount;i++)if(nodes[i].goal && i!=start && dist[i]<1e29f) {
            count++;if(rand()%count==0)best=i;
        }
    }
    if(best<0)return qfalse;
    u=best;
    while(u>=0 && length<PR){rev[length++]=u;if(u==start)break;u=parent[u];}
    if(u!=start)return qfalse;
    s->goal=best;s->length=length;s->cursor=0;
    for(i=0;i<length;i++)s->route[i]=rev[length-1-i];
    VectorCopy(bot->client->ps.origin,s->lastOrigin);s->nextProgress=level.time+2000;
    if(debug.integer)G_Printf("Patrol bot %d: spawn node %d, %d waypoints\n",client,best,length);
    return qtrue;
}
static void PatrolBlock(patrolBot_t *s) {
    int i,a,b;
    if(s->cursor>0 && s->cursor<s->length) {
        a=s->route[s->cursor-1];b=s->route[s->cursor];
        for(i=0;i<edgeCount;i++)if((edges[i].a==a && edges[i].b==b)||(edges[i].a==b && edges[i].b==a))edges[i].blockedUntil=level.time+15000;
    }
    s->length=0;s->nextPlan=level.time+250;
}
qboolean ZEQ_AI_RunSpawnPatrol(gentity_t *bot,usercmd_t *cmd) {
    patrolBot_t *s;vec3_t d,angles,forward,probe,end;trace_t tr;
    float horizontal,yaw,difference,step,dt;int client,i; qboolean safe;
    trap_Cvar_Update(&enabled);trap_Cvar_Update(&debug);
    if(!enabled.integer || !nodeCount || !edgeCount || !bot || !bot->client || !cmd)return qfalse;
    client=(int)(bot-g_entities);if(client<0 || client>=MAX_CLIENTS)return qfalse;
    s=&bots[client];
    if(bot->client->ps.pm_type==PM_DEAD || bot->client->ps.bitFlags&(isDead|isUnconcious|isCrashed|isStruggling|isTransforming) || bot->client->ps.pm_flags&PMF_CAPSULE)return qtrue;
    dt=level.time-s->lastTime;if(dt<1 || dt>100)dt=16;
    if(!s->active || s->spawn!=bot->client->ps.persistant[PERS_SPAWN_COUNT] || s->lastTime>level.time || level.time-s->lastTime>1000) {
        s->active=1;s->spawn=bot->client->ps.persistant[PERS_SPAWN_COUNT];s->length=0;s->nextPlan=level.time+(client*37)%800;s->nextProbe=0;s->stalls=0;
        s->yaw=bot->client->ps.viewangles[YAW];s->goal=-1;
        s->altitude=s->targetAltitude=(bot->client->ps.states&canFly) ? 1000+rand()%4501 : nodes[0].pos[2];
        s->nextAltitude=level.time+7000+rand()%17001;
        s->turnRate=.12f+(rand()%81)*.001f;s->soarDistance=1800+rand()%3001;
    }
    s->lastTime=level.time;
    if((bot->client->ps.states&canFly) && level.time>=s->nextAltitude) {
        s->targetAltitude=1000+rand()%4501;
        s->nextAltitude=level.time+7000+rand()%17001;
    }
    s->altitude+=Com_Clamp(-dt*.15f,dt*.15f,s->targetAltitude-s->altitude);
    cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
    cmd->buttons &= ~(BUTTON_JUMP|BUTTON_BOOST);
    /* Gain safe cruising height before joining the aerial graph. */
    if(bot->client->ps.states&canFly) {
        float height=s->altitude;
        if(!(bot->client->ps.bitFlags&usingFlight) || (!s->length && bot->client->ps.origin[2]<height-160)) {
            VectorCopy(bot->client->ps.origin,end);end[2]+=160;
            if(PatrolClear(bot->client->ps.origin,end,client)) {
                cmd->upmove=127;
                cmd->angles[PITCH]=-bot->client->ps.delta_angles[PITCH];
                cmd->angles[YAW]=ANGLE2SHORT(s->yaw)-bot->client->ps.delta_angles[YAW];
                return qtrue;
            }
        }
    }
    if(!s->length && level.time>=s->nextPlan) {
        if(!PatrolPlan(bot,s)) {
            /* A bot returning from combat may be behind a roof edge. Rise
             * only when the swept volume overhead is free, then retry. */
            VectorCopy(bot->client->ps.origin,end);end[2]+=128;
            if((bot->client->ps.states&canFly) && PatrolClear(bot->client->ps.origin,end,client))cmd->upmove=40;
            /* Do not spend every failed plan hovering at the same position.
             * Probe bounded directions and move only through a free volume. */
            if(bot->client->ps.bitFlags&usingFlight) {
                for(i=0;i<8;i++) {
                    VectorSet(angles,0,s->yaw+i*45,0);AngleVectors(angles,forward,NULL,NULL);
                    VectorMA(bot->client->ps.origin,400,forward,probe);
                    if(PatrolClear(bot->client->ps.origin,probe,client)) {
                        cmd->forwardmove=60;cmd->upmove=0;
                        cmd->angles[YAW]=ANGLE2SHORT(s->yaw+i*45)-bot->client->ps.delta_angles[YAW];
                        cmd->angles[PITCH]=-bot->client->ps.delta_angles[PITCH];
                        s->yaw+=i*45;s->escapeUntil=level.time+500;break;
                    }
                }
            }
            s->nextPlan=level.time+500;return qtrue;
        }
    }
    if(!s->length) {
        if(s->escapeUntil>level.time && (bot->client->ps.bitFlags&usingFlight)) {
            VectorSet(angles,0,s->yaw,0);AngleVectors(angles,forward,NULL,NULL);
            VectorMA(bot->client->ps.origin,320,forward,probe);
            if(PatrolClear(bot->client->ps.origin,probe,client))cmd->forwardmove=60;
            cmd->angles[YAW]=ANGLE2SHORT(s->yaw)-bot->client->ps.delta_angles[YAW];
            cmd->angles[PITCH]=-bot->client->ps.delta_angles[PITCH];
        }
        return qtrue;
    }
    /* Travel speed varies; a swept look-ahead and advance distance avoid
     * tunnelling across waypoints or overshooting a corner under boost. */
    if(s->entryActive) {
        VectorSubtract(s->entry,bot->client->ps.origin,d);
        if(d[0]*d[0]+d[1]*d[1]<180*180 && fabs(d[2])<160)s->entryActive=0;
        else if(!(bot->client->ps.bitFlags&usingFlight)){cmd->upmove=40;return qtrue;}
    }
    for(i=0;!s->entryActive && i<PR && s->cursor<s->length;i++) {
        PatrolFlightPoint(bot,s,s->route[s->cursor],end);
        VectorSubtract(end,bot->client->ps.origin,d);
        horizontal=sqrt(d[0]*d[0]+d[1]*d[1]);
        if(horizontal>240 || fabs(d[2])>240)break;
        if(nodes[s->route[s->cursor]].goal)s->visited[s->route[s->cursor]]=level.time;
        s->cursor++;
    }
    if(s->cursor>=s->length){s->length=0;s->nextPlan=level.time+300;return qtrue;}
    PatrolFlightPoint(bot,s,s->route[s->cursor],end);
    VectorSubtract(s->entryActive ? s->entry : end,bot->client->ps.origin,d);
    horizontal=sqrt(d[0]*d[0]+d[1]*d[1]);
    if(level.time>=s->nextProgress) {
        vec3_t moved;VectorSubtract(bot->client->ps.origin,s->lastOrigin,moved);
        if(VectorLengthSquared(moved)<64*64) {
            s->stalls++;s->escapeUntil=level.time+800;
            if(s->stalls>=2){PatrolBlock(s);s->stalls=0;return qtrue;}
        } else s->stalls=0;
        VectorCopy(bot->client->ps.origin,s->lastOrigin);s->nextProgress=level.time+2000;
    }
    if(level.time>=s->nextProbe) {
        VectorCopy(d,forward);forward[2]=0;VectorNormalize(forward);
        VectorMA(bot->client->ps.origin,horizontal<320 ? horizontal : 320,forward,probe);
        safe=PatrolClear(bot->client->ps.origin,probe,client);
        VectorCopy(forward,s->steer);
        if(!safe) {
            /* Choose a collision-free local detour that still approaches the
             * next waypoint. Never continue pushing into a wall blindly. */
            float best=-1e30f;vec3_t candidate,ca;int found=0;
            yaw=atan2(d[1],d[0])*180/M_PI;
            for(i=0;i<8;i++) {
                float offset=(i/2+1)*35.0f*(i%2 ? -1 : 1),value;
                VectorSet(ca,0,yaw+offset,0);AngleVectors(ca,candidate,NULL,NULL);
                VectorMA(bot->client->ps.origin,240,candidate,probe);
                if(!PatrolClear(bot->client->ps.origin,probe,client) || (!(bot->client->ps.bitFlags&usingFlight) && !PatrolSupported(probe)))continue;
                value=DotProduct(candidate,forward);
                if(value>best){best=value;VectorCopy(candidate,s->steer);found=1;}
            }
            if(!found){PatrolBlock(s);return qtrue;}
        } else if(!PatrolSupported(probe) && !(bot->client->ps.bitFlags&usingFlight)) {
            PatrolBlock(s);return qtrue;
        }
        s->nextProbe=level.time+150;
    }
    yaw=atan2(s->steer[1],s->steer[0])*180/M_PI;
    difference=AngleSubtract(yaw,s->yaw);step=dt*s->turnRate;
    s->yaw+=Com_Clamp(-step,step,difference);
    VectorSet(angles,0,s->yaw,0);AngleVectors(angles,forward,NULL,NULL);
    VectorMA(bot->client->ps.origin,128,forward,probe);
    PatrolTrace(&tr,bot->client->ps.origin,probe,client,MASK_PLAYERSOLID);
    if(!tr.startsolid && !tr.allsolid && tr.fraction>.95f && fabs(difference)<55 && horizontal>24)cmd->forwardmove=horizontal<500 ? 40 : 100;
    if(s->escapeUntil>level.time) {
        VectorSet(angles,0,s->yaw+90*(client%2 ? 1 : -1),0);AngleVectors(angles,forward,NULL,NULL);
        VectorMA(bot->client->ps.origin,96,forward,end);
        if(PatrolClear(bot->client->ps.origin,end,client) && PatrolSupported(end))cmd->rightmove=client%2 ? -80 : 80;
    }
    if(bot->client->ps.bitFlags&usingFlight) {
        cmd->upmove=d[2]>48 ? 40 : (d[2]<-48 ? -40 : 0);
    } else if(fabs(d[2])>96 && bot->client->ps.states&canFly)cmd->upmove=d[2]>0 ? 40 : -40;
    /* Space-flight follows camera direction in this engine. Engage only
     * on a long, aligned and swept-clear leg; release before turns/arrival. */
    if((bot->client->ps.bitFlags&usingFlight) && fabs(difference)<15 && horizontal>s->soarDistance
       && bot->client->ps.powerLevel[plMaximum]>0
       && bot->client->ps.powerLevel[plFatigue]>bot->client->ps.powerLevel[plMaximum]*.25f) {
        VectorCopy(d,forward);VectorNormalize(forward);
        VectorMA(bot->client->ps.origin,1600,forward,probe);
        if(PatrolClear(bot->client->ps.origin,probe,client)) {
            vectoangles(d,angles);cmd->buttons|=BUTTON_JUMP;cmd->upmove=0;
            cmd->angles[PITCH]=ANGLE2SHORT(angles[PITCH])-bot->client->ps.delta_angles[PITCH];
        } else cmd->angles[PITCH]=-bot->client->ps.delta_angles[PITCH];
    } else cmd->angles[PITCH]=-bot->client->ps.delta_angles[PITCH];
    if (!(cmd->buttons&BUTTON_JUMP) && (bot->client->ps.bitFlags&usingFlight)
        && (bot->client->ps.states&canBoost) && cmd->forwardmove>0 && horizontal>850
        && fabs(difference)<18 && (level.time+client*1100)%5700<2300
        && bot->client->ps.powerLevel[plFatigue]>bot->client->ps.powerLevel[plMaximum]*.35f) {
        VectorSet(angles,0,s->yaw,0);AngleVectors(angles,forward,NULL,NULL);
        VectorMA(bot->client->ps.origin,450,forward,probe);
        if(PatrolClear(bot->client->ps.origin,probe,client))cmd->buttons|=BUTTON_BOOST;
    }
    cmd->angles[YAW]=ANGLE2SHORT(s->yaw)-bot->client->ps.delta_angles[YAW];
    cmd->angles[ROLL]=-bot->client->ps.delta_angles[ROLL];
    return qtrue;
}
