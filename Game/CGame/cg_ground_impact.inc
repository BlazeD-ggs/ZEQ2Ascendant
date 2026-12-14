/* Terrain-only cosmetic crash effects. No damage, collision or camera writes.
 * Marks are clipped once and stored locally; the legacy disabled mark renderer
 * is intentionally not re-enabled. Pools/particles have fixed upper bounds. */
#define GI_SLOTS 8
#define GI_POLYS 64
#define GI_VERTS 8
#define GI_LIFE 9000
typedef struct {int count;qboolean textured;polyVert_t vertices[GI_VERTS];} giPoly_t;
typedef struct {
 int started,count; qboolean active; float strength,radius;
 vec3_t origin,normal,right,forward;giPoly_t polygons[GI_POLYS];
} groundImpact_t;
static groundImpact_t giImpacts[GI_SLOTS];
static struct {qboolean active;int queued,magnitude,last;vec3_t origin;} giPending[MAX_CLIENTS];
static qhandle_t giSolid,giCrater,giDust,giRockMaterial,giRocks[3];
static int giClock;

static float GI_Strength(int magnitude) {
 return Com_Clamp(.15f,1,((magnitude-1)*16-400)/2000.0f);
}
static qboolean GI_Ground(const trace_t *tr,const vec3_t sample) {
 return !tr->startsolid && !tr->allsolid && tr->fraction<1
  && tr->entityNum==ENTITYNUM_WORLD && tr->plane.normal[2]>=.55f
  && !(tr->surfaceFlags&(SURF_SKY|SURF_NODRAW))
  && !(trap_CM_PointContents(sample,0)&(CONTENTS_WATER|CONTENTS_SLIME|CONTENTS_LAVA|CONTENTS_NODROP));
}
void CG_InitGroundImpacts(void) {
 int i;memset(giImpacts,0,sizeof(giImpacts));memset(giPending,0,sizeof(giPending));giClock=cg.time;
 giSolid=trap_R_RegisterShader("ascendant/groundImpactSolid");
 giCrater=trap_R_RegisterShader("ascendant/groundImpactCrater");
 giDust=trap_R_RegisterShader("celSmokeShader");
 giRockMaterial=trap_R_RegisterShader("ascendant/groundImpactRock");
 for(i=0;i<3;i++)giRocks[i]=trap_R_RegisterModel(va("effects/explosion/rock%d.md3",i+1));
}
static void GI_Point(groundImpact_t *fx,float angle,float radius,vec3_t result) {
 VectorMA(fx->origin,cos(angle)*radius,fx->right,result);
 VectorMA(result,sin(angle)*radius,fx->forward,result);
}
static void GI_Clip(groundImpact_t *fx,int n,vec3_t *points,float shade,float alpha,qboolean textured) {
 vec3_t projected[64],projection,reversed[4],start,end,sample,delta;trace_t tr;markFragment_t fragments[8];int count,i,j;giPoly_t *out;
 if(fx->count>=GI_POLYS)return;
 VectorScale(fx->normal,-24,projection);
 for(i=0;i<n;i++)VectorCopy(points[n-1-i],reversed[i]);
 count=trap_CM_MarkFragments(n,(const vec3_t *)reversed,projection,64,projected[0],8,fragments);
 /* Triangle-mesh marks are disabled by default in the legacy renderer.
  * Project this small facet with collision traces as a local fallback;
  * reject unsupported vertices instead of bridging a ledge or a wall. */
 if(!count) {
  for(i=0;i<n;i++) {
   VectorMA(reversed[i],20,fx->normal,start);VectorMA(reversed[i],-30,fx->normal,end);
   CG_Trace(&tr,start,NULL,NULL,end,-1,MASK_SOLID);VectorMA(tr.endpos,4,tr.plane.normal,sample);
   if(!GI_Ground(&tr,sample)||(tr.surfaceFlags&SURF_NOMARKS)||DotProduct(tr.plane.normal,fx->normal)<.9f)return;
   VectorCopy(tr.endpos,projected[i]);
  }
  fragments[0].firstPoint=0;fragments[0].numPoints=n;count=1;
 }

 for(i=0;i<count && fx->count<GI_POLYS;i++) {
  if(fragments[i].numPoints<3||fragments[i].numPoints>GI_VERTS)continue;
  out=&fx->polygons[fx->count++];out->count=fragments[i].numPoints;out->textured=textured;
  for(j=0;j<out->count;j++) {
   VectorMA(projected[fragments[i].firstPoint+j],.25f,fx->normal,out->vertices[j].xyz);
   VectorSubtract(projected[fragments[i].firstPoint+j],fx->origin,delta);
   out->vertices[j].st[0]=.5f+DotProduct(delta,fx->right)/(2*fx->radius);
   out->vertices[j].st[1]=.5f+DotProduct(delta,fx->forward)/(2*fx->radius);
   out->vertices[j].modulate[0]=(byte)(shade*255);
   out->vertices[j].modulate[1]=(byte)(shade*(textured?1:.92f)*255);
   out->vertices[j].modulate[2]=(byte)(shade*(textured?1:.78f)*255);
   out->vertices[j].modulate[3]=(byte)(alpha*255);
  }
 }
}
static void GI_Crater(groundImpact_t *fx) {
 vec3_t quad[4];int i;float a,b,r=fx->radius,noise;
 for(i=0;i<16;i++) {
  a=i*M_PI/8;b=(i+1)*M_PI/8;noise=.90f+.1f*sin(i*13.7f);
  VectorCopy(fx->origin,quad[0]);GI_Point(fx,a,r*.73f*noise,quad[1]);GI_Point(fx,b,r*.73f,quad[2]);
  GI_Clip(fx,3,quad,1,.85f,qtrue);
  GI_Point(fx,a,r*.73f*noise,quad[0]);GI_Point(fx,a,r*noise,quad[1]);
  GI_Point(fx,b,r*(1+.06f*sin(i*3.8f)),quad[2]);GI_Point(fx,b,r*.73f,quad[3]);
  GI_Clip(fx,4,quad,1,.85f,qtrue);
  if(!(i%2)) {
   GI_Point(fx,a-.010f,r*.90f,quad[0]);GI_Point(fx,a+.035f-.001f,r*(1.10f+.15f*noise),quad[1]);
   GI_Point(fx,a+.035f+.001f,r*(1.10f+.15f*noise),quad[2]);GI_Point(fx,a+.010f,r*.90f,quad[3]);
   GI_Clip(fx,4,quad,.12f,.55f,qfalse);
  }
 }
}
static void GI_Particles(groundImpact_t *fx) {
 int i,count,detail=cg_particlesQuality.integer;float a,s=fx->strength,scale;vec3_t p,v;localEntity_t *le;
 if(detail<=0)return;
 count=detail>1?18:10;
 for(i=0;i<count;i++) {
  a=i*2*M_PI/count;GI_Point(fx,a,fx->radius*(.25f+random()*.45f),p);VectorMA(p,7,fx->normal,p);
  VectorScale(fx->right,cos(a)*(65+80*s),v);VectorMA(v,sin(a)*(65+80*s),fx->forward,v);VectorMA(v,20+random()*30,fx->normal,v);
  CG_SmokePuff(p,v,16+25*s,.60f,.55f,.46f,.28f+.09f*s,1100+random()*500,cg.time,0,0,giDust);
 }
 count=detail>1?10:6;
 for(i=0;i<count;i++) {
  a=i*2*M_PI/count;GI_Point(fx,a,fx->radius*.35f,p);VectorMA(p,8,fx->normal,p);
  VectorScale(fx->right,cos(a)*(90+110*s),v);VectorMA(v,sin(a)*(90+110*s),fx->forward,v);VectorMA(v,170+random()*150,fx->normal,v);
  le=CG_AllocLocalEntity();le->leType=LE_FRAGMENT;le->startTime=cg.time;le->endTime=cg.time+1000+(int)(random()*700);
  le->pos.trType=TR_GRAVITY;le->pos.trTime=cg.time;
  VectorCopy(p,le->pos.trBase);VectorCopy(v,le->pos.trDelta);le->bounceFactor=.22f;
  le->refEntity.reType=RT_MODEL;le->refEntity.hModel=giRocks[i%3];le->refEntity.customShader=giRockMaterial;VectorCopy(p,le->refEntity.origin);
  AxisClear(le->refEntity.axis);scale=.6f+random()*(.7f+s);
  VectorScale(le->refEntity.axis[0],scale,le->refEntity.axis[0]);VectorScale(le->refEntity.axis[1],scale,le->refEntity.axis[1]);VectorScale(le->refEntity.axis[2],scale,le->refEntity.axis[2]);
  le->refEntity.nonNormalizedAxes=qtrue;memset(le->refEntity.shaderRGBA,255,4);
 }
}
static void GI_Spawn(const trace_t *tr,int magnitude) {
 groundImpact_t *fx;int i,slot=0;
 if(DistanceSquared(cg.refdef.vieworg,tr->endpos)>2200.0f*2200.0f)return;
 for(i=0;i<GI_SLOTS;i++){if(!giImpacts[i].active){slot=i;break;}if(giImpacts[i].started<giImpacts[slot].started)slot=i;}
 fx=&giImpacts[slot];memset(fx,0,sizeof(*fx));fx->active=qtrue;fx->started=cg.time;
 fx->strength=GI_Strength(magnitude);fx->radius=36+56*fx->strength;
 VectorMA(tr->endpos,1,tr->plane.normal,fx->origin);VectorCopy(tr->plane.normal,fx->normal);
 PerpendicularVector(fx->right,fx->normal);CrossProduct(fx->normal,fx->right,fx->forward);
 if(cg_addMarks.integer && !(tr->surfaceFlags&SURF_NOMARKS))GI_Crater(fx);
 GI_Particles(fx);
}
void CG_QueueGroundImpact(centity_t *cent,int magnitude) {
 int n=cent->currentState.number;
 if(n<0||n>=MAX_CLIENTS||magnitude<1||magnitude>255)return;
 if(giPending[n].last>0 && cg.time>=giPending[n].last && cg.time-giPending[n].last<600)return;
 giPending[n].active=qtrue;giPending[n].queued=cg.time;giPending[n].last=cg.time;
 giPending[n].magnitude=magnitude;VectorCopy(cent->lerpOrigin,giPending[n].origin);
}
static void GI_Ring(groundImpact_t *fx,int age) {
 polyVert_t verts[4];vec3_t p;float r,t,alpha,a,b;int i,j;
 if(age<0||age>650)return;
 t=age/650.0f;r=18+t*(135+105*fx->strength);alpha=(1-t)*(.4f+.15f*fx->strength);
 for(i=0;i<32;i++) {
  a=i*M_PI/16;b=(i+1)*M_PI/16;
  for(j=0;j<4;j++) {
   GI_Point(fx,j<2?a:b,(j==0||j==3)?r:r+5+5*fx->strength,p);
   VectorMA(p,1.5f,fx->normal,verts[j].xyz);verts[j].st[0]=verts[j].st[1]=.5f;
   verts[j].modulate[0]=205;verts[j].modulate[1]=190;verts[j].modulate[2]=160;
   verts[j].modulate[3]=(byte)(alpha*255);
  }
  trap_R_AddPolyToScene(giSolid,4,verts);
 }
}
void CG_AddGroundImpacts(void) {
 int i,j,k,age;float alpha;vec3_t start,end,sample;trace_t tr;polyVert_t verts[GI_VERTS];centity_t *cent;
 if(cg.time<giClock)CG_InitGroundImpacts();giClock=cg.time;
 for(i=0;i<MAX_CLIENTS;i++)if(giPending[i].active) {
  if(cg.time-giPending[i].queued>700){giPending[i].active=qfalse;continue;}
  cent=(cg.snap && cg.predictedPlayerState.clientNum==i)?&cg.predictedPlayerEntity:&cg_entities[i];
  if((cent!=&cg.predictedPlayerEntity && !cent->currentValid)||cent->currentState.eType!=ET_PLAYER||DistanceSquared(cent->lerpOrigin,giPending[i].origin)>256*256){giPending[i].active=qfalse;continue;}
  VectorCopy(cent->lerpOrigin,start);start[2]+=8;VectorCopy(start,end);end[2]-=128;
  CG_Trace(&tr,start,NULL,NULL,end,i,MASK_SOLID);VectorMA(tr.endpos,4,tr.plane.normal,sample);
  /* Crash acquisition looks ahead. Wait for the body to reach the floor,
   * rather than painting terrain 64 units under an airborne fighter. */
  if(GI_Ground(&tr,sample)&&cent->lerpOrigin[2]-tr.endpos[2]<=-MINS_Z+14){GI_Spawn(&tr,giPending[i].magnitude);giPending[i].active=qfalse;}
 }
 for(i=0;i<GI_SLOTS;i++)if(giImpacts[i].active) {
  groundImpact_t *fx=&giImpacts[i];age=cg.time-fx->started;
  if(age<0||age>=GI_LIFE){fx->active=qfalse;continue;}
  if(DistanceSquared(cg.refdef.vieworg,fx->origin)>2600.0f*2600.0f)continue;
  GI_Ring(fx,age);alpha=age<6500?1:(GI_LIFE-age)/2500.0f;
  if(!cg_addMarks.integer)continue;
  for(j=0;j<fx->count;j++){
   memcpy(verts,fx->polygons[j].vertices,sizeof(verts));
   for(k=0;k<fx->polygons[j].count;k++)verts[k].modulate[3]=(byte)(verts[k].modulate[3]*alpha);
   trap_R_AddPolyToScene(fx->polygons[j].textured?giCrater:giSolid,fx->polygons[j].count,verts);
  }
 }
}
/* Developer + cheats only. Preview uses the same world/material/scale checks,
 * but deliberately does not claim to be a real combat collision. */
void CG_GroundImpactPreview(int speed) {
 vec3_t start,end,forward,sample;trace_t tr;
 VectorCopy(cg.refdef.viewaxis[0],forward);forward[2]=0;VectorNormalize(forward);
 VectorMA(cg.refdef.vieworg,200,forward,start);start[2]+=70;VectorCopy(start,end);end[2]-=600;
 CG_Trace(&tr,start,NULL,NULL,end,cg.clientNum,MASK_SOLID);VectorMA(tr.endpos,4,tr.plane.normal,sample);
 CG_Printf("Ground impact preview: time=%d speed=%d fraction=%.2f entity=%d normal=%.2f flags=%d contents=%d distance=%.1f\n",cg.time,speed,tr.fraction,tr.entityNum,tr.plane.normal[2],tr.surfaceFlags,trap_CM_PointContents(sample,0),Distance(cg.refdef.vieworg,tr.endpos));
 if(GI_Ground(&tr,sample)) {
  GI_Spawn(&tr,1+(int)Com_Clamp(25,254,speed/16));
  CG_Printf("Ground impact spawned: polygons=%d origin=%.0f %.0f %.0f viewer=%.0f %.0f %.0f\n",giImpacts[0].count,tr.endpos[0],tr.endpos[1],tr.endpos[2],cg.refdef.vieworg[0],cg.refdef.vieworg[1],cg.refdef.vieworg[2]);
 }
}
