#ifndef ASCENDANT_AURA_NORMAL_H
#define ASCENDANT_AURA_NORMAL_H

static void AM_Color(polyVert_t *v,const vec3_t color,float alpha,float white) {
 int k;for(k=0;k<3;k++)v->modulate[k]=(byte)(255*Com_Clamp(0,1,color[k]*(1-white)+white));
 v->modulate[3]=(byte)(255*Com_Clamp(0,1,alpha));
}
static float AM_Parcel(float age,float *life){
 float f=age-(int)age,a=Com_Clamp(0,1,f*5),b=Com_Clamp(0,1,(1-f)*3);
 *life=a*a*(3-2*a)*b*b*(3-2*b);
 return f;
}
static void AN_Point(const vec3_t origin,const vec3_t axis,const vec3_t right,
 const vec3_t forward,float along,float angle,float size,float charge,vec3_t out){
 float t=Com_Clamp(0,1,(along+30)/102);
 float radius=(12+7*sin(t*M_PI))*(1-.78f*t*t)*(1+.14f*charge)*size;
 VectorMA(origin,along*size,axis,out);
 VectorMA(out,cos(angle)*radius,right,out);
 VectorMA(out,sin(angle)*radius,forward,out);
}
typedef void (*anBandEdit_t)(int lobe,int count,float t,float u,float size,
 const vec3_t origin,const vec3_t axis,const vec3_t right,const vec3_t forward,vec3_t point,float *alpha);

 /* Normal aura mesh shared by the live renderer and the character preview. */
static void AN_Render(qhandle_t material, const vec3_t origin, const vec3_t axis,
 const vec3_t camera, const vec3_t color, float size, float charge, float opacity,
 int time, int client, int lobes, int rings, qboolean coarse, qboolean fine,
 qboolean mixed, anBandEdit_t edit, void (*addQuad)(qhandle_t, polyVert_t *)){
 vec3_t right,forward,point,view;
 polyVert_t mesh[9][5],quad[4];
 float age,flow,life,angle,along,t,u,width,front,a;
 int i,j,lobe;
 MakeNormalVectors(axis,right,forward);
 /* No veil, shell or capsule: only the retained bars and discrete ki currents. */
 /* Energy strips are soft narrow sheets on the envelope, with separate
  * lifetimes. Front strips remain translucent across legs/torso. */
 for(lobe=0;lobe<lobes;lobe++){
  age=time*(.00075f+.00008f*(lobe%3))+lobe*.381966f+client*.217f;
  flow=AM_Parcel(age,&life);angle=lobe*2*M_PI/lobes+client*.71f;
  VectorSubtract(camera,origin,view);VectorNormalize(view);
  VectorScale(right,cos(angle),point);VectorMA(point,sin(angle),forward,point);
  front=DotProduct(point,view);
  for(j=0;j<=rings;j++){
   t=j/(float)rings;
   along=-52+flow*120+t*(18+14*(.5f+.5f*sin(lobe*2.1f)));
   /* Short energy bars actually travel from feet to above the hair.
    * Their radial attachment does not trail or stretch with locomotion. */
   width=(coarse?4:2.8f+1.4f*sin(lobe*1.7f))*sqrt(Com_Clamp(0,1,sin(t*M_PI)));
   for(i=0;i<=4;i++){
    u=i/4.0f;
    a=angle+(u-.5f)*width/15;
    AN_Point(origin,axis,right,forward,0,a,size,charge,mesh[j][i].xyz);
    VectorMA(mesh[j][i].xyz,along*size,axis,mesh[j][i].xyz);
    a=opacity*life*sin(u*M_PI)*Com_Clamp(0,1,t*7)*Com_Clamp(0,1,(1-t)*7);
    a*=front>0?.32f:.8f;
    a*=Com_Clamp(0,1,(along+30)/6)*Com_Clamp(0,1,(76-along)/14);
    /* Broad rear energy is bright; the front stays readable over the face. */
    if(front>.3f&&along>14)a*=.4f;
    if(edit)edit(lobe,lobes,t,u,size,origin,axis,right,forward,mesh[j][i].xyz,&a);
    AM_Color(&mesh[j][i],color,a,.18f);
    mesh[j][i].st[0]=.1f+u*.8f;mesh[j][i].st[1]=.1f+t*.8f;
   }
  }
  for(j=0;j<rings;j++)for(i=0;i<4;i++){
   quad[0]=mesh[j][i];quad[1]=mesh[j][i+1];quad[2]=mesh[j+1][i+1];quad[3]=mesh[j+1][i];addQuad(material,quad);
  }
 }
 /* Forty-eight short, fine streaks scattered throughout the interior.
  * These are independent of the twelve larger accepted bars above. */
 if(fine){
  vec3_t across,face,center;
  float spread,span,seed,fade;
  VectorSubtract(camera,origin,face);
  VectorMA(face,-DotProduct(face,axis),axis,face);
  if(VectorNormalize(face)<.1f)VectorCopy(right,face);
  CrossProduct(axis,face,across);VectorNormalize(across);
  for(lobe=0;lobe<(mixed?32:48);lobe++){
   seed=lobe*.61803399f;seed-=(int)seed;
   age=time*(.0011f+.0001f*(lobe%5))+lobe*.381966f+client*.217f;
   flow=AM_Parcel(age,&life);angle=lobe*2.399963f+client*.71f;
   spread=(6+13*sqrt(seed))*(1+.14f*charge)*size;
   span=(4+10*seed)*size;
   VectorMA(origin,cos(angle)*spread,right,center);
   VectorMA(center,sin(angle)*spread,forward,center);
   VectorSubtract(center,origin,point);VectorNormalize(point);
   front=DotProduct(point,face);
   width=(.18f+.4f*seed)*size;
   for(j=0;j<=2;j++)for(i=0;i<=2;i++){
    t=j*.5f;u=i*.5f;along=(-44+flow*112)*size+t*span;
    VectorMA(center,along,axis,mesh[j][i].xyz);
    VectorMA(mesh[j][i].xyz,(u*2-1)*width,across,mesh[j][i].xyz);
    fade=Com_Clamp(0,1,(along/size+30)/5)*Com_Clamp(0,1,(76-along/size)/12);
    a=opacity*life*fade*(i==1?1:0)*(j==1?1:.03f);
    a*=front>0?.6f:1.0f;
    if(front>0&&along/size>20)a*=.65f;
    AM_Color(&mesh[j][i],color,a,.25f);
    mesh[j][i].st[0]=.1f+u*.8f;mesh[j][i].st[1]=.1f+t*.8f;
   }
   for(j=0;j<2;j++)for(i=0;i<2;i++){
    quad[0]=mesh[j][i];quad[1]=mesh[j][i+1];quad[2]=mesh[j+1][i+1];quad[3]=mesh[j+1][i];addQuad(material,quad);
   }
  }
 }

}
static void AM_FitPoint(const vec3_t origin,const vec3_t axis,float size,vec3_t point){
 vec3_t offset,radial;float along,radius;
 VectorSubtract(point,origin,offset);along=DotProduct(offset,axis);
 VectorMA(offset,-along,axis,radial);radius=VectorLength(radial);
 if(radius>12*size)VectorScale(radial,12*size/radius,radial);
 VectorMA(origin,Com_Clamp(-30*size,45*size,along),axis,point);
 VectorAdd(point,radial,point);
}

/* Draw the same ascending ki clusters in combat and the selector. */
static void AN_GroupedCurrentsRender(const qhandle_t materials[3], const vec3_t origin,
 const vec3_t axis, const vec3_t camera, const vec3_t color, float size, float opacity,
 int time, int client, int count, void (*addQuad)(qhandle_t, polyVert_t *)){
 vec3_t right,forward,face,across,center,radial;
 polyVert_t mesh[4][3],quad[4];
 float age,flow,life,angle,seed,spread,width,height,t,u,along,alpha,front;
 int group,i,j,variant;
MakeNormalVectors(axis,right,forward);
 VectorSubtract(camera,origin,face);
 VectorMA(face,-DotProduct(face,axis),axis,face);
 if(VectorNormalize(face)<.1f)VectorCopy(right,face);
 CrossProduct(axis,face,across);VectorNormalize(across);
 for(group=0;group<count;group++){
  seed=group*.61803399f;seed-=(int)seed;
  age=time*(.00065f+.00008f*(group%3))+group*.381966f+client*.217f;
  flow=AM_Parcel(age,&life);variant=((int)age+group)%3;
  angle=group*2.399963f+client*.71f;spread=(7+10*seed)*size;
  VectorMA(origin,cos(angle)*spread,right,center);
  VectorMA(center,sin(angle)*spread,forward,center);
  VectorSubtract(center,origin,radial);VectorNormalize(radial);front=DotProduct(radial,face);
  /* Every vertex translates at the same speed: the whole drawn cluster
   * retains its internal roof structure throughout its visible lifetime. */
  width=(7+5*seed)*size;height=width*(variant==0?1:(variant==1?1.05f:1.15f));
  for(j=0;j<=3;j++)for(i=0;i<=2;i++){
   t=j/3.0f;u=i*.5f;along=(-50+flow*120)*size+t*height;
   VectorMA(center,along,axis,mesh[j][i].xyz);
   VectorMA(mesh[j][i].xyz,(u-.5f)*width,across,mesh[j][i].xyz);
   alpha=opacity*life*(front>0?.32f:.66f);
   alpha*=Com_Clamp(0,1,(along/size+30)/6)*Com_Clamp(0,1,(78-along/size)/12);
   if(front>0&&along/size>20)alpha*=.55f;
   AM_Color(&mesh[j][i],color,alpha,0);
   mesh[j][i].st[0]=.003f+.994f*u;
   mesh[j][i].st[1]=.003f+.994f*(1-t);
  }
  for(j=0;j<3;j++)for(i=0;i<2;i++){
   quad[0]=mesh[j][i];quad[1]=mesh[j][i+1];quad[2]=mesh[j+1][i+1];quad[3]=mesh[j+1][i];addQuad(materials[variant],quad);
  }
 }
}

#endif
