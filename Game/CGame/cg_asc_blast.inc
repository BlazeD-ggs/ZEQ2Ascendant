/* Detonation and the server-driven front have separate lifetimes. Meshes use
 * vertex alpha so color remains legible against daylight and white scenery. */
#define ASC_BLAST_RING_SEGMENTS 40

static void CG_BlastPalette(int kind, const vec3_t source, vec3_t body, vec3_t edge) {
    if (kind==ASC_ENERGY_SUPERNOVA) {
        VectorSet(body,.94f,.23f,.055f);
        VectorSet(edge,1,.75f,.27f);
    } else if (kind==ASC_ENERGY_SPIRIT_BOMB) {
        VectorSet(body,.07f,.39f,.96f);
        VectorSet(edge,.36f,.91f,1);
    } else {
        if (source && VectorLengthSquared(source)>.02f) {
            float peak=source[0]>source[1]?source[0]:source[1];
            if (source[2]>peak) peak=source[2];
            VectorScale(source,1/peak,body);
        } else {
            VectorSet(body,1,.54f,.19f);
        }
        edge[0]=.56f+.44f*body[0];
        edge[1]=.56f+.44f*body[1];
        edge[2]=.56f+.44f*body[2];
    }
}

static void CG_BlastVert(polyVert_t *v,const vec3_t p,const vec3_t color,float alpha) {
    VectorCopy(p,v->xyz);
    v->st[0]=v->st[1]=0;
    v->modulate[0]=(byte)(255*Com_Clamp(0,1,color[0]));
    v->modulate[1]=(byte)(255*Com_Clamp(0,1,color[1]));
    v->modulate[2]=(byte)(255*Com_Clamp(0,1,color[2]));
    v->modulate[3]=(byte)(255*Com_Clamp(0,1,alpha));
}

/* A soft world-space disc for the ignition flash. Fade the edge with vertex
 * alpha instead of scaling an opaque sprite across the view. */
static void CG_BlastDisc(const vec3_t center,float radius,const vec3_t color,float alpha) {
    polyVert_t tris[24*3];
    vec3_t a,b,p;
    int i;
    if (alpha<=0 || radius<1) return;
    VectorMA(center,radius,cg.refdef.viewaxis[1],a);
    for (i=0;i<24;i++) {
        float theta=(i+1)*2*M_PI/24;
        VectorMA(center,cos(theta)*radius,cg.refdef.viewaxis[1],p);
        VectorMA(p,sin(theta)*radius,cg.refdef.viewaxis[2],b);
        CG_BlastVert(tris+i*3,center,color,alpha);
        CG_BlastVert(tris+i*3+1,a,color,0);
        CG_BlastVert(tris+i*3+2,b,color,0);
        VectorCopy(b,a);
    }
    trap_R_AddPolysToScene(cgs.media.blastEmission,3,tris,24);
}

static void CG_BlastRing(const vec3_t center,const vec3_t normal,float radius,float width,
    const vec3_t color,float alpha) {
    vec3_t right,up,p[4],a,b;
    polyVert_t quads[ASC_BLAST_RING_SEGMENTS*2*4];
    int i,side;
    if (radius<width || alpha<=0) return;
    MakeNormalVectors(normal,right,up);
    VectorCopy(right,a);
    for (i=0;i<ASC_BLAST_RING_SEGMENTS;i++) {
        float theta=(i+1)*2*M_PI/ASC_BLAST_RING_SEGMENTS;
        VectorScale(right,cos(theta),b);
        VectorMA(b,sin(theta),up,b);
        for (side=0;side<2;side++) {
            float inner=radius+(side-1)*width, outer=radius+side*width;
            polyVert_t *q=quads+(i*2+side)*4;
            VectorMA(center,inner,a,p[0]); VectorMA(center,inner,b,p[1]);
            VectorMA(center,outer,b,p[2]); VectorMA(center,outer,a,p[3]);
            CG_BlastVert(q,p[0],color,side?alpha:0);
            CG_BlastVert(q+1,p[1],color,side?alpha:0);
            CG_BlastVert(q+2,p[2],color,side?0:alpha);
            CG_BlastVert(q+3,p[3],color,side?0:alpha);
        }
        VectorCopy(b,a);
    }
    trap_R_AddPolysToScene(cgs.media.blastSurface,4,quads,ASC_BLAST_RING_SEGMENTS*2);
}

static void CG_BlastSprite(qhandle_t shader,const vec3_t center,float radius,float angle,
    const vec3_t color,float alpha) {
    refEntity_t ent;
    if (alpha<=0 || radius<1 || !shader) return;
    memset(&ent,0,sizeof(ent));
    ent.reType=RT_SPRITE;
    ent.customShader=shader;
    ent.radius=radius;
    ent.rotation=angle;
    VectorCopy(center,ent.origin);
    ent.shaderRGBA[0]=(byte)(255*Com_Clamp(0,1,color[0]));
    ent.shaderRGBA[1]=(byte)(255*Com_Clamp(0,1,color[1]));
    ent.shaderRGBA[2]=(byte)(255*Com_Clamp(0,1,color[2]));
    ent.shaderRGBA[3]=(byte)(255*Com_Clamp(0,1,alpha));
    trap_R_AddRefEntityToScene(&ent);
}

void CG_SpawnAscBlast(const vec3_t origin,const vec3_t normal,float scale,
    int kind,const vec3_t color,qboolean inAir) {
    localEntity_t *le=CG_AllocLocalEntity();
    trace_t tr;
    vec3_t end, unused;
    le->leType=LE_ASC_BLAST;
    le->startTime=cg.time;
    le->endTime=cg.time+(kind?3100:1100+(int)Com_Clamp(0,850,scale));
    le->radius=scale;
    le->leFlags=kind;
    VectorCopy(origin,le->refEntity.origin);
    CG_BlastPalette(kind,color,le->color,unused);
    if (normal) VectorCopy(normal,le->pos.trDelta);
    if (VectorNormalize(le->pos.trDelta)<.1f) VectorSet(le->pos.trDelta,0,0,1);
    VectorCopy(origin,end);
    end[2]-=inAir?70:120;
    CG_Trace(&tr,origin,NULL,NULL,end,-1,MASK_SOLID);
    if (!tr.startsolid && tr.fraction<1 && tr.plane.normal[2]>.55f) {
        VectorMA(tr.endpos,5,tr.plane.normal,le->refEntity.oldorigin);
        VectorCopy(tr.plane.normal,le->pos.trDelta);
        le->fadeInTime=1; /* Grounded: dust rises from the impact plane. */
    } else {
        VectorCopy(origin,le->refEntity.oldorigin);
    }
    if (kind) {
        float flash=Com_Clamp(0,.30f,.33f-Distance(origin,cg.refdef.vieworg)/17000.0f);
        if (flash>0) {
            cg.screenFlashTime=cg.time;
            cg.screenFlastTimeTotal=cg.screenFlashFadeTime=330;
            cg.screenFlashFadeAmount=flash;
        }
        CG_AddEarthquake(origin,scale*3.0f,1.15f,.09f,.8f,8);
    }
}

void CG_DrawAscBlast(localEntity_t *le) {
    const float age=(cg.time-le->startTime)*.001f;
    const float phase=Com_Clamp(0,1,(cg.time-le->startTime)/(float)(le->endTime-le->startTime));
    const float life=1-phase;
    const float size=le->radius;
    const int kind=le->leFlags;
    vec3_t body,edge,hot={1,.96f,.84f},center,p,a,b,up,right,smoke;
    polyVert_t sparks[24*4];
    int i,sparkCount=kind?24:11;
    CG_BlastPalette(kind,le->color,body,edge);
    VectorCopy(le->refEntity.origin,center);
    center[2]+=le->fadeInTime?size*.12f:0;
    if (kind==ASC_ENERGY_SPIRIT_BOMB) VectorSet(hot,.82f,.96f,1);
    if (age<.52f) {
        float pulse=1-age/.52f;
        CG_BlastSprite(cgs.media.blastRays,center,size*(1.1f+age*1.9f),
            le->startTime%360+age*22,edge,pulse*.64f);
        CG_BlastDisc(center,size*(.80f+age*2.1f),edge,pulse*.64f);
        CG_BlastDisc(center,size*(.29f+age*.5f),hot,pulse*.91f);
        trap_R_AddLightToScene(center,Com_Clamp(85,1250,size*1.35f)*pulse,edge[0],edge[1],edge[2]);
    }
    MakeNormalVectors(le->pos.trDelta,right,up);
    if (le->fadeInTime || kind)
        CG_BlastRing(le->refEntity.oldorigin,le->pos.trDelta,size*(.32f+2.5f*phase),
            size*(.10f+.1f*phase),edge,life*life*(kind?.66f:.52f));
    if (kind && age>.12f)
        CG_BlastRing(le->refEntity.oldorigin,le->pos.trDelta,size*(.31f+1.55f*phase),
            size*.11f,body,life*life*.42f);
    if (le->fadeInTime || kind) {
        if (kind==ASC_ENERGY_SPIRIT_BOMB) VectorSet(smoke,.42f,.54f,.68f);
        else VectorSet(smoke,.58f,.46f,.40f);
        for (i=0;i<(kind?7:3);i++) {
            float angle=i*2.39996f, r=size*(.22f+(i%3)*.13f+phase*.86f);
            float alpha=Com_Clamp(0,1,age*7)*life*life;
            VectorMA(center,r*cos(angle),right,p);
            VectorMA(p,r*sin(angle),up,p);
            VectorMA(p,size*(.18f+.52f*phase)*(1+(i%3)*.39f),le->pos.trDelta,p);
            CG_BlastSprite(cgs.media.blastSmoke,p,size*(.24f+.50f*phase),
                i*61+age*(i%2?-18:18),smoke,alpha*(kind?.72f:.46f));
        }
    }
    for (i=0;i<sparkCount;i++) {
        float angle=i*2.39996f, drift=(i%7)*.075f, width=size*(.010f+(i%4)*.004f)*life;
        vec3_t direction,side,p0,p1,p2,p3;
        VectorScale(right,cos(angle),direction);
        VectorMA(direction,sin(angle),up,direction);
        VectorMA(direction,le->fadeInTime?.09f+drift:-.39f+drift*2,le->pos.trDelta,direction);
        VectorNormalize(direction);
        VectorMA(center,size*(.30f+phase*(1.7f+drift*4)),direction,a);
        VectorMA(a,-size*(.08f+life*.24f),direction,b);
        CrossProduct(direction,cg.refdef.viewaxis[0],side);
        VectorNormalize(side);
        VectorMA(a,width,side,p0); VectorMA(a,-width,side,p1);
        VectorMA(b,-width*.35f,side,p2); VectorMA(b,width*.35f,side,p3);
        CG_BlastVert(sparks+i*4,p0,hot,life*.86f);
        CG_BlastVert(sparks+i*4+1,p1,edge,life*.82f);
        CG_BlastVert(sparks+i*4+2,p2,body,0);
        CG_BlastVert(sparks+i*4+3,p3,body,0);
    }
    trap_R_AddPolysToScene(cgs.media.blastEmission,4,sparks,sparkCount);
}

/* Geometric tangent to the blast sphere. Bright crests sweep around the
 * edge while the translucent body leaves scenery and fighters visible. */
static void CG_BlastWaveLip(const vec3_t origin,float radius,const vec3_t color,float fade,
    float time,qboolean held) {
    vec3_t normal,center,right,up,previous,current,p;
    polyVert_t quads[ASC_BLAST_RING_SEGMENTS*4];
    float distance, offset, ring, width, intensity[2];
    int i;
    VectorSubtract(cg.refdef.vieworg,origin,normal);
    distance=VectorNormalize(normal);
    if (distance<radius*1.08f) return;
    offset=radius*radius/distance;
    ring=sqrt(radius*radius-offset*offset);
    width=Com_Clamp(4,150,ring*.047f);
    VectorMA(origin,offset,normal,center);
    MakeNormalVectors(normal,right,up);
    VectorCopy(right,previous);
    intensity[0]=.38f+.29f*sin(-time*3);
    for (i=0;i<ASC_BLAST_RING_SEGMENTS;i++) {
        float angle=(i+1)*2*M_PI/ASC_BLAST_RING_SEGMENTS;
        float tail=.04f+.06f*sin(angle*3-time);
        polyVert_t *quad=quads+i*4;
        VectorScale(right,cos(angle),current);
        VectorMA(current,sin(angle),up,current);
        intensity[1]=.38f+.29f*sin(5*angle-time*3);
        VectorMA(center,ring-width,previous,p); CG_BlastVert(quad,p,color,0);
        VectorMA(center,ring-width,current,p); CG_BlastVert(quad+1,p,color,0);
        VectorMA(center,ring,current,p); CG_BlastVert(quad+2,p,color,fade*(intensity[1]+tail)*(held?1.22f:1));
        VectorMA(center,ring,previous,p); CG_BlastVert(quad+3,p,color,fade*(intensity[0]+tail)*(held?1.22f:1));
        VectorCopy(current,previous);
        intensity[0]=intensity[1];
    }
    trap_R_AddPolysToScene(cgs.media.blastSurface,4,quads,ASC_BLAST_RING_SEGMENTS);
}

void CG_AddSpiritBlastDust(void) {
    const vec3_t dust={.49f,.62f,.73f};
    float strength=cg.spiritBlastInterior;
    int i;
    if (strength<=0) return;
    for (i=0;i<10;i++) {
        vec3_t point;
        float phase=cg.time*.00072f+i*.618034f;
        float drift=phase-floor(phase);
        float depth=90+250*(i%4)/3.0f;
        VectorMA(cg.refdef.vieworg,depth,cg.refdef.viewaxis[0],point);
        VectorMA(point,(drift*2-1)*depth*1.45f,cg.refdef.viewaxis[1],point);
        VectorMA(point,depth*.55f*sin(i*2.4f+phase),cg.refdef.viewaxis[2],point);
        CG_BlastSprite(cgs.media.blastSmoke,point,depth*(.32f+.07f*(i%3)),
            i*61+cg.time*.012f,dust,strength*.22f*sin(drift*M_PI));
    }
}

void CG_DrawBlastGuard(centity_t *cent) {
    refEntity_t shield;
    int i;
    float classicOpacity=1;
    if (!(cent->currentState.eFlags & EF_BLAST_GUARD)
        || !(cent->currentState.playerBitFlags & usingBlock)) return;
    CG_DrawBlastGuardVfx(cent,&classicOpacity);
    if (classicOpacity<=0 || !cgs.media.classicBlastModel) return;
    memset(&shield,0,sizeof(shield));
    shield.reType=RT_MODEL;
    shield.renderfx=RF_NOSHADOW;
    shield.hModel=cgs.media.classicBlastModel;
    shield.customSkin=cgs.media.classicBlastBlue;
    shield.nonNormalizedAxes=qtrue;
    VectorCopy(cent->lerpOrigin,shield.origin);
    shield.origin[2]+=9;
    VectorCopy(shield.origin,shield.oldorigin);
    AxisClear(shield.axis);
    for (i=0;i<3;i++) VectorScale(shield.axis[i],2.65f,shield.axis[i]);
    shield.shaderRGBA[0]=105;
    shield.shaderRGBA[1]=194;
    shield.shaderRGBA[2]=255;
    shield.shaderRGBA[3]=(100+(int)(28*sin(cg.time*.009f)))*classicOpacity;
    trap_R_AddRefEntityToScene(&shield);
}

/* Sample the moving front near the viewer so a very large wave does not
 * spend the particle budget on distant parts of its circumference. */
static void CG_SpiritWaveDebris(const vec3_t origin,float radius,float fade) {
    const vec3_t dust={.60f,.50f,.41f};
    const vec3_t rock={.30f,.24f,.18f};
    vec3_t horizontal;
    float angle;
    int i;
    VectorSubtract(cg.refdef.vieworg,origin,horizontal);
    angle=atan2(horizontal[1],horizontal[0]);
    for (i=0;i<12;i++) {
        vec3_t point, start, end;
        trace_t trace;
        polyVert_t shard[3];
        float bearing=angle+(i-5.5f)*Com_Clamp(.04f,.45f,420/radius);
        float cycle=cg.time*.0011f+i*.618f;
        float age=cycle-floor(cycle);
        float scale=16+13*(i%4);
        VectorSet(point,origin[0]+radius*cos(bearing),origin[1]+radius*sin(bearing),cg.refdef.vieworg[2]);
        if (DistanceSquared(point,cg.refdef.vieworg)>3300*3300) continue;
        VectorCopy(point,start);
        VectorCopy(point,end);
        start[2]+=160;
        end[2]-=700;
        CG_Trace(&trace,start,NULL,NULL,end,-1,MASK_SOLID);
        if (trace.startsolid || trace.fraction>=1 || trace.plane.normal[2]<.45f) continue;
        VectorCopy(trace.endpos,point);
        point[2]+=35+140*age;
        CG_BlastSprite(cgs.media.blastSmoke,point,100+200*age,i*41,
            dust,fade*.66f*sin(age*M_PI));
        point[2]+=130*sin(age*M_PI);
        VectorMA(point,-scale,cg.refdef.viewaxis[1],start);
        VectorMA(point,scale,cg.refdef.viewaxis[1],end);
        CG_BlastVert(shard,start,rock,fade*(1-age));
        CG_BlastVert(shard+1,end,rock,fade*(1-age));
        VectorMA(point,scale*.85f,cg.refdef.viewaxis[2],start);
        CG_BlastVert(shard+2,start,rock,fade*(1-age));
        trap_R_AddPolyToScene(cgs.media.blastSurface,3,shard);
    }
}

void CG_DrawAscWave(const vec3_t origin,float radius,float fade,int kind,qboolean held,float groundDepth) {
    /* HPE's original outer shell has radius 20.06. Its inner shell
     * and the separately shaded rim stay within the same damage volume. */
    refEntity_t shell;
    vec3_t body,edge;
    float distance,brightness,alpha;
    int i;
    if (radius<6 || fade<=0) return;
    distance=Distance(cg.refdef.vieworg,origin);
    if (kind) {
        float interior=fade*Com_Clamp(0,1,(radius-distance)/Com_Clamp(60,240,radius*.12f));
        if (interior>cg.spiritBlastInterior) cg.spiritBlastInterior=interior;
        if (!held && groundDepth>0 && radius>groundDepth+30)
            CG_SpiritWaveDebris(origin,sqrt(radius*radius-groundDepth*groundDepth),fade);
    }
    if (!cgs.media.classicBlastModel) return;
    CG_BlastPalette(kind,NULL,body,edge);
    alpha=Com_Clamp(.30f,.94f,.30f+.64f*(distance/radius-.85f)*5.0f)*fade;
    brightness=(held?1:.91f)*fade;
    memset(&shell,0,sizeof(shell));
    shell.reType=RT_MODEL;
    shell.renderfx=RF_NOSHADOW;
    shell.hModel=cgs.media.classicBlastModel;
    shell.customSkin=kind==ASC_ENERGY_SUPERNOVA ? cgs.media.classicBlastOrange : cgs.media.classicBlastBlue;
    shell.nonNormalizedAxes=qtrue;
    VectorCopy(origin,shell.origin);
    VectorCopy(origin,shell.oldorigin);
    AxisClear(shell.axis);
    for (i=0;i<3;i++) VectorScale(shell.axis[i],radius/20.06f,shell.axis[i]);
    shell.shaderRGBA[0]=shell.shaderRGBA[1]=shell.shaderRGBA[2]=(byte)(255*brightness);
    shell.shaderRGBA[3]=(byte)(255*alpha);
    trap_R_AddRefEntityToScene(&shell);
    CG_BlastWaveLip(origin,radius,edge,fade*.82f,cg.time*.001f,held);
    if (groundDepth>0 && radius>groundDepth+30) {
        const vec3_t up={0,0,1};
        vec3_t ground;
        float rise=14-groundDepth;
        float contact=sqrt(radius*radius-rise*rise);
        float strength=fade;
        VectorCopy(origin,ground);
        ground[2]+=rise;
        CG_BlastRing(ground,up,contact,Com_Clamp(20,150,radius*.028f),edge,strength*.60f);
    }
}
