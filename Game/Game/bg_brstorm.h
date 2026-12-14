/* A plan is published once at deployment. Clients and server evaluate it
 * against the same match clock. Each new disk lies inside the previous one. */
typedef struct {
    int start,end,x,y,radius,goalX,goalY,lastRadius;
    vec3_t room, palace;
} brStormPlan_t;

/* EarthFrontiers places the chamber below the playable landscape.
 * Offsets cover its separate BSP shell relative to the arrival marker. */
static qboolean BG_BRInsideRoom(const brStormPlan_t *p,const vec3_t pos) {
    return p->palace[2]>p->room[2] && pos[2]>p->room[2]-600 && pos[2]<p->room[2]+14500
        && fabs(pos[0]-p->room[0])<17400 && fabs(pos[1]-p->room[1])<18000;
}
typedef struct {float x,y,radius;int phase,seconds; qboolean moving;} brStormFrame_t;
static void BG_StormFrame(const brStormPlan_t *p,int now,brStormFrame_t *f) {
    static const float sizes[6]={1,.68f,.43f,.23f,.10f,0};
    int span=(p->end-p->start)*9/50, elapsed=now-p->start,local,hold;
    float step,remaining;
    if(span<1)span=1;
    if(elapsed<0)elapsed=0;
    f->phase=(int)Com_Clamp(0,4,elapsed/span);
    local=elapsed-f->phase*span;
    hold=span/3;
    f->moving=local>=hold && local<span;
    f->seconds=(int)Com_Clamp(0,9999,((local<hold?hold:span)-local+999)/1000);
    /* Keep the disk stationary until the countdown ends. Ease both
     * endpoints without increasing peak speed over the old half-span. */
    if(local<=hold)step=0;
    else if(local>=span)step=1;
    else {
        step=(float)(local-hold)/(float)(span-hold);
        step=step*(.65f+.35f*step*(3.0f-2.0f*step));
    }
    remaining=sizes[f->phase]+step*(sizes[f->phase+1]-sizes[f->phase]);
    f->x=p->goalX+(p->x-p->goalX)*remaining;
    f->y=p->goalY+(p->y-p->goalY)*remaining;
    /* Spend part of the slack on a lateral bend. Its maximum slope is
     * bounded by the unused shrink distance, so disks remain nested. */
    {
        float dx=p->goalX-p->x,dy=p->goalY-p->y,len=sqrt(dx*dx+dy*dy);
        float slack=p->radius-p->lastRadius-len;
        if(len>1 && slack>0){
            float offset=.24f*slack*(1-fabs(2*remaining-1));
            if((p->goalX^p->goalY)&1)offset=-offset;
            f->x+=dy/len*offset;f->y-=dx/len*offset;
        }
    }
    if(local>=span)f->seconds=(int)Com_Clamp(0,9999,(p->end-now+999)/1000);
    f->radius=p->lastRadius+(p->radius-p->lastRadius)*remaining;
}
