/* Weather timing uses the server clock, including for late joiners. */
static float CG_RainIntensity(void) {
    int t, cycle, seed, start, duration, wet;
    if(cgs.weatherMode==2)return 1;
    if(cgs.weatherMode!=1)return 0;
    t=cg.time-cgs.levelStartTime;
    if(t<0)return 0;
    cycle=t/180000;
    seed=(cgs.levelStartTime&32767)+cycle*137;
    start=12000+(seed*251)%60000;
    duration=35000+(seed*83)%60000;
    wet=t%180000-start;
    if(wet<=0 || wet>=duration)return 0;
    return Com_Clamp(0,1,(wet<duration-wet?wet:duration-wet)/2000.0f);
}

/* Fixed, world-anchored columns, submitted together in one renderer call. */
static void CG_DrawRain(int contents) {
    static qhandle_t shader;
    static polyVert_t verts[121*4];
    static int nextTrace;
    static vec3_t checkedAt;
    static qboolean outdoors;
    const float *eye=cg.refdef.vieworg;
    vec3_t end,delta,tip;
    trace_t trace;
    int cx,cy,x,y,i,n=0;
    unsigned int hash;
    float intensity,z,side;
    if(!cg_rainEffects.integer || (contents&MASK_WATER))return;
    intensity=CG_RainIntensity();
    if(intensity<=0)return;
    VectorSubtract(eye,checkedAt,delta);
    if(cg.time>=nextTrace || nextTrace>cg.time+200 || DotProduct(delta,delta)>48*48) {
        VectorCopy(eye,end);
        end[2]+=2048;
        trap_CM_BoxTrace(&trace,eye,end,NULL,NULL,0,CONTENTS_SOLID);
        outdoors=!trace.startsolid && (trace.fraction==1 || (trace.surfaceFlags&SURF_SKY));
        VectorCopy(eye,checkedAt);
        nextTrace=cg.time+200;
    }
    if(!outdoors)return;
    if(!shader)shader=trap_R_RegisterShader("effects/ascendantRain");
    cx=(int)floor(eye[0]/48);
    cy=(int)floor(eye[1]/48);
    for(y=cy-5;y<=cy+5;y++)for(x=cx-5;x<=cx+5;x++) {
        hash=(unsigned int)x*73856093u ^ (unsigned int)y*19349663u;
        hash^=hash>>13;
        tip[0]=x*48+(hash&31)+8;
        tip[1]=y*48+((hash>>5)&31)+8;
        z=((hash>>10)&255)-(cg.time%25600)*.35f;
        tip[2]=z+256*floor((eye[2]+128-z)/256);
        VectorSubtract(tip,eye,delta);
        if(DotProduct(delta,cg.refdef.viewaxis[0])<4)continue;
        for(i=0;i<4;i++) {
            polyVert_t *v=&verts[n*4+i];
            side=(i==0 || i==3)?-.45f:.45f;
            VectorMA(tip,side,cg.refdef.viewaxis[1],v->xyz);
            if(i>=2){v->xyz[0]+=1.2f;v->xyz[2]-=15;}
            v->st[0]=v->st[1]=0;
            v->modulate[0]=186;v->modulate[1]=207;v->modulate[2]=226;
            v->modulate[3]=(byte)((i<2?35:150)*intensity);
        }
        n++;
    }
    if(n)trap_R_AddPolysToScene(shader,4,verts,n);
}
