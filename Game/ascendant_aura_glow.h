/* A soft field, placed on the far side of the fighter. Shader depth testing
 * keeps opaque parts of the fighter in front even when the camera orbits. */
static void AuraDrawGlow(const soarProfile_t *profile,const vec3_t origin,const vec3_t axis,
 const refdef_t *view,float radius,float reach,float opacity,qhandle_t material,
 void (*addQuad)(qhandle_t,polyVert_t *)){
 vec3_t eye,up,right,center;
 polyVert_t rows[2][3],quad[4];
 static const float ring[]={0,.46f,1};
 static const float alpha[]={.62f,.35f,0};
 int i,j,side;
 float angle;
 if(profile->glowAlpha<=0||opacity<=0)return;
 VectorSubtract(view->vieworg,origin,eye);
 if(VectorNormalize(eye)<.01f)return;
 VectorMA(axis,-DotProduct(axis,eye),eye,up);
 if(VectorNormalize(up)<.01f)VectorCopy(view->viewaxis[2],up);
 CrossProduct(up,eye,right);
 VectorMA(origin,-(40+radius*.8f),eye,center);
 for(i=0;i<=16;i++){
  side=i&1;angle=i*(2*M_PI/16);
  for(j=0;j<3;j++){
   polyVert_t *v=&rows[side][j];
   VectorMA(center,cos(angle)*radius*1.65f*ring[j],right,v->xyz);
   VectorMA(v->xyz,sin(angle)*reach*.33f*ring[j],up,v->xyz);
   AM_Color(v,profile->glowColor,opacity*profile->glowAlpha*alpha[j],0);
   v->st[0]=v->st[1]=0;
  }
  if(i)for(j=0;j<2;j++){
   quad[0]=rows[1-side][j];quad[1]=rows[1-side][j+1];quad[2]=rows[side][j+1];quad[3]=rows[side][j];
   addQuad(material,quad);
  }
 }
}

/* The normal fill samples the visible authored boundary in camera space.
 * The sampled rays continue behind the model, retaining their screen positions. */
#define AURA_FILL_SLICES 64
typedef struct {
 vec3_t origin, eye, right, up, camera, groundNormal;
 float radius, reach, distance, depth, groundDist, cameraClearance;
 int sliceStep; /* A power-of-two divisor, zero selects full detail. */
 float contour[AURA_FILL_SLICES];
 qboolean sampled;
} auraFillFrame_t;

static qboolean AuraHasFill(const soarProfile_t *profile,qboolean includeLegacy){
 int i;
 if(includeLegacy&&profile->glowAlpha>0)return qtrue;
 for(i=0;i<profile->count;i++)if(profile->strokes[i].kind==11)return qtrue;
 return qfalse;
}

static void AuraFillBegin(auraFillFrame_t *f,const vec3_t origin,const vec3_t axis,
 const refdef_t *view,float radius,float reach){
 memset(f,0,sizeof(*f));
 VectorCopy(origin,f->origin);
 VectorCopy(view->vieworg,f->camera);
 VectorSubtract(view->vieworg,origin,f->eye);
 f->distance=VectorNormalize(f->eye);
 if(f->distance<1)VectorNegate(view->viewaxis[0],f->eye);
 VectorMA(axis,-DotProduct(axis,f->eye),f->eye,f->up);
 if(VectorNormalize(f->up)<.01f)VectorCopy(view->viewaxis[2],f->up);
 CrossProduct(f->up,f->eye,f->right);
 f->radius=radius;
 f->reach=reach;
 f->depth=40+radius*.8f;
}

static void AuraFillSetFloor(auraFillFrame_t *f,const vec3_t point,const vec3_t normal){
 f->groundDist=DotProduct(point,normal)+1.5f;
 f->cameraClearance=DotProduct(f->camera,normal)-f->groundDist;
 VectorCopy(normal,f->groundNormal);
}

static void AuraFillKeepAboveFloor(const auraFillFrame_t *f,vec3_t point){
 float clearance;
 vec3_t ray;
 if(f->cameraClearance<=0)return;
 clearance=DotProduct(point,f->groundNormal)-f->groundDist;
 if(clearance>=0)return;
 /* Shift only in depth, preserving the sampled contour in screen space. */
 VectorSubtract(point,f->camera,ray);
 VectorMA(f->camera,f->cameraClearance/(f->cameraClearance-clearance),ray,point);
}

static void AuraFillSample(auraFillFrame_t *f,const polyVert_t *v){
 vec3_t delta;
 float x,y,length,perspective;
 int slot;
 if(!f||v->modulate[3]<9)return;
 VectorSubtract(v->xyz,f->origin,delta);
 perspective=f->distance-DotProduct(delta,f->eye);
 if(perspective<1)return;
 perspective=f->distance/perspective;
 x=DotProduct(f->right,delta)*perspective/f->radius;
 y=DotProduct(f->up,delta)*perspective/(f->reach*.33f);
 length=sqrt(x*x+y*y);
 slot=(int)floor(atan2(y,x)*(AURA_FILL_SLICES/(2*M_PI))+.5f);
 slot=(slot+AURA_FILL_SLICES)%AURA_FILL_SLICES;
 if(length>f->contour[slot])f->contour[slot]=length;
 f->sampled=qtrue;
}

static float AuraFillRadius(const auraFillFrame_t *f,int slot){
 int before,after;
 float a,b;
 if(f->contour[slot]>0)return f->contour[slot];
 for(before=1;before<AURA_FILL_SLICES;before++)
  if(f->contour[(slot-before+AURA_FILL_SLICES)%AURA_FILL_SLICES]>0)break;
 if(before==AURA_FILL_SLICES)return 1.38f;
 for(after=1;after<AURA_FILL_SLICES;after++)
  if(f->contour[(slot+after)%AURA_FILL_SLICES]>0)break;
 a=f->contour[(slot-before+AURA_FILL_SLICES)%AURA_FILL_SLICES];
 b=f->contour[(slot+after)%AURA_FILL_SLICES];
 return (a*after+b*before)/(before+after);
}

static void AuraFillTransform(const soarPath_t *entry,const vec3_t axis,const vec3_t right,const vec3_t up,
 float radius,float reach,vec3_t delta){
 vec3_t box,point;
 VectorSet(box,(.4f-DotProduct(delta,axis)/reach+.2f)/1.2f,
  (DotProduct(delta,right)/radius+1.3f)/2.6f,(DotProduct(delta,up)/radius+1.3f)/2.6f);
 AuraCagePoint(entry,box,point);
 VectorScale(axis,(.4f-point[0])*reach,delta);
 VectorMA(delta,point[1]*radius,right,delta);
 VectorMA(delta,point[2]*radius,up,delta);
}

static void AuraDrawFill(const auraFillFrame_t *f,const soarPath_t *entry,qboolean follow,const vec3_t color,
 float opacity,const vec3_t axis,const vec3_t right,const vec3_t up,qhandle_t material,
 const soarPath_t *motion,int time,qboolean capturedVfx,
 void (*addQuad)(qhandle_t,polyVert_t *)){
 static const float rings[]={0,.40f,.72f,1};
 static const float alpha[]={.72f,.48f,.18f,0};
 polyVert_t rows[2][4],quad[4];
 vec3_t delta,center;
 float boundary[AURA_FILL_SLICES],theta,span,perspective;
 int i,j,side,step=f->sliceStep ? f->sliceStep : 1;
 if(opacity<=0)return;
 VectorMA(f->origin,-f->depth,f->eye,center);
 perspective=1+f->depth/(f->distance>1?f->distance:1);
 for(i=0;i<AURA_FILL_SLICES;i++)boundary[i]=follow?AuraFillRadius(f,i):1.38f;
 for(i=0;i<=AURA_FILL_SLICES;i+=step){
  int slot=i%AURA_FILL_SLICES;
  side=(i/step)&1;theta=i*(2*M_PI/AURA_FILL_SLICES);
  span=(boundary[slot]*.7f+boundary[(slot+1)%AURA_FILL_SLICES]*.15f
        +boundary[(slot+AURA_FILL_SLICES-1)%AURA_FILL_SLICES]*.15f)*.95f;
  if(motion&&(!follow||!capturedVfx||!f->sampled)){
   float spike,unused;
   AuraVfxSample(M_PI*.5f-theta,AuraMotionPhase(motion,time),motion,motion,&spike,&unused);
   span*=1+spike;
  }
  { float x=cos(theta)*span*f->radius*(entry?entry->style.width/.26f:1);
    float y=sin(theta)*span*f->reach*.33f;
  for(j=0;j<ARRAY_LEN(rings);j++){
   polyVert_t *v=&rows[side][j];
   VectorScale(f->right,x*rings[j],delta);
   VectorMA(delta,y*rings[j],f->up,delta);
   if(entry)AuraFillTransform(entry,axis,right,up,f->radius,f->reach,delta);
   VectorMA(delta,-DotProduct(delta,f->eye),f->eye,delta);
   VectorMA(center,perspective,delta,v->xyz);
   AuraFillKeepAboveFloor(f,v->xyz);
   AM_Color(v,AuraObjectColor(entry,color),AuraObjectFade(entry,opacity,opacity*alpha[j]),0);
   v->st[0]=v->st[1]=0;
  }
  }
  if(i)for(j=0;j<ARRAY_LEN(rings)-1;j++){
   quad[0]=rows[1-side][j];quad[1]=rows[1-side][j+1];quad[2]=rows[side][j+1];quad[3]=rows[side][j];
   addQuad(material,quad);
  }
 }
}
