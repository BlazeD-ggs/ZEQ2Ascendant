#include "../Game/bg_brstorm.h"
static qboolean brInsideRoom;
static qboolean CG_BRFrame(brStormFrame_t *frame) {
    const char *value=CG_ConfigString(CS_BR_STORM);
    static char cached[160];
    static brStormPlan_t plan;
    if(!*value)return qfalse;
    if(strcmp(value,cached)){
        int i;
        char buf[160],*p=buf;
        Q_strncpyz(cached,value,sizeof(cached));Q_strncpyz(buf,value,sizeof(buf));
        plan.start=atoi(COM_Parse(&p));plan.end=atoi(COM_Parse(&p));
        plan.x=atoi(COM_Parse(&p));plan.y=atoi(COM_Parse(&p));plan.radius=atoi(COM_Parse(&p));
        plan.goalX=atoi(COM_Parse(&p));plan.goalY=atoi(COM_Parse(&p));plan.lastRadius=atoi(COM_Parse(&p));
        for(i=0;i<3;i++)plan.room[i]=atoi(COM_Parse(&p));
        for(i=0;i<3;i++)plan.palace[i]=atoi(COM_Parse(&p));
    }
    if(plan.end<=plan.start || plan.lastRadius<=0 || cg.time<plan.start || cg.time>plan.end)return qfalse;
    BG_StormFrame(&plan,cg.time,frame);
    brInsideRoom=BG_BRInsideRoom(&plan,cg.predictedPlayerState.origin);
    if(brInsideRoom){
        frame->x+=cg.predictedPlayerState.origin[0]-plan.palace[0];
        frame->y+=cg.predictedPlayerState.origin[1]-plan.palace[1];
    }
    return qtrue;
}
static void CG_BRCloud(void) {
    brStormFrame_t f;
    static qhandle_t material;
    static polyVert_t wall[96*4];
    static vec3_t unit[97];
    static qboolean prepared;
    float z=cg.refdef.vieworg[2];
    int i,k;
    if(!CG_BRFrame(&f) || brInsideRoom)return;
    if(!material)material=trap_R_RegisterShader("effects/brToxicFront");
    if(!prepared){
        for(i=0;i<=96;i++){
            float angle=i*(2*M_PI/96);
            unit[i][0]=cos(angle);unit[i][1]=sin(angle);
        }
        prepared=qtrue;
    }
    for(i=0;i<96;i++){
        for(k=0;k<4;k++){
            polyVert_t *v=&wall[4*i+k];
            int side=i+(k==1||k==2);
            VectorSet(v->xyz,f.x+unit[side][0]*f.radius,f.y+unit[side][1]*f.radius,z+(k<2?-24000:24000));
            v->st[0]=(float)(i+(k==1||k==2))/8;
            v->st[1]=v->xyz[2]/4096;
            v->modulate[0]=163;v->modulate[1]=90;v->modulate[2]=233;v->modulate[3]=100;
        }
    }
    trap_R_AddPolysToScene(material,4,wall,96);
}
static void CG_BRStormHUD(void) {
    brStormFrame_t f;
    float x,y,d,angle;
    vec4_t purple={.81f,.65f,1,1},wash={.30f,.04f,.38f,.11f};
    char label[128];
    if(!CG_BRFrame(&f))return;
    x=f.x-cg.predictedPlayerState.origin[0];y=f.y-cg.predictedPlayerState.origin[1];
    d=sqrt(x*x+y*y);
    if(d>f.radius)CG_FillRect(0,0,640,480,wash);
    Com_sprintf(label,sizeof(label),"%s %d/5   %s   %d:%02d",CG_LocalizedText("Circle"),f.phase+1,
        CG_LocalizedText(f.moving?"Closing":"Safe zone"),f.seconds/60,f.seconds%60);
    CG_DrawHudText(320,52,8,260,1,label,purple);
    if(d>f.radius){
        /* Head-relative bearing to safety, including when the center is behind. */
        angle=atan2(y,x)*180/M_PI-cg.refdefViewAngles[YAW];
        angle=AngleNormalize180(angle);
        Com_sprintf(label,sizeof(label),"%s  %s  %d",CG_LocalizedText("Toxic cloud"),
            CG_LocalizedText(fabs(angle)<30?"Ahead":fabs(angle)>150?"Behind":angle>0?"Left":"Right"),(int)(d-f.radius));
        CG_DrawHudText(320,64,8,240,1,label,colorWhite);
    }
}
