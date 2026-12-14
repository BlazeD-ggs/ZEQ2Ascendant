/* Animated authored sources, shared by combat, native studio and selector.
 * Three handles define birth position, travel destination and sprite width. */
#ifndef ASC_AURA_EMITTERS_H
#define ASC_AURA_EMITTERS_H
static void AA_EmitterRender(int kind,float width,float opacity,float speed,vec3_t points[3],
 const vec3_t camera,const vec3_t color,int time,int seed,const soarPath_t *entry,
 void (*addQuad)(qhandle_t,polyVert_t *)){
 vec3_t direction,across,eye,center,widthAxis,up;
 polyVert_t mesh[5][3],quad[4];
 static qhandle_t groups[3],flame,bands;
 qhandle_t material;
 float length,span,baseSpan,height,age,flow,life,t,u,a,sway;
 int i,j,piece,count,rows,variant;
 if(!groups[0])for(i=0;i<3;i++)groups[i]=trap_R_RegisterShaderNoMip(va("ascendant/auraGroupedCurrentV16_%d",i));
 if(!flame)flame=trap_R_RegisterShaderNoMip("ascendant/auraPlumeV8");
 if(!bands)bands=trap_R_RegisterShaderNoMip("ascendant/auraNormalBandsV12");
 VectorSubtract(points[1],points[0],direction);length=VectorNormalize(direction);
 VectorSubtract(points[2],points[0],widthAxis);
 span=VectorLength(widthAxis)*width/.26f;
 if(length<.01f||span<.001f)return;
 baseSpan=span;
 count=kind==9?3:1;
 for(piece=0;piece<count;piece++){
  span=baseSpan;
  age=(speed<=0?.35f:time*(kind==9?.0010f:.00065f)*speed)+seed*.381966f+piece*.333333f;
  flow=AM_Parcel(age,&life);variant=((int)age+seed)%3;
  material=kind==7?groups[variant]:kind==8?flame:bands;
  VectorMA(points[0],flow*length,direction,center);
  VectorSubtract(camera,center,eye);VectorNormalize(eye);
  CrossProduct(direction,eye,across);
  if(VectorNormalize(across)<.01f)MakeNormalVectors(direction,across,up);
  VectorCopy(direction,up);
  height=span*(kind==8?3.0f:kind==9?2.0f:kind==10?2.6f:1.1f);
  if(kind==9)span*=.12f;
  if(kind==10)span*=.40f;
  rows=kind==8?4:3;
  for(j=0;j<=rows;j++)for(i=0;i<3;i++){
   polyVert_t *v=&mesh[j][i];
   t=j/(float)rows;u=i*.5f;
   sway=kind==8?sin(t*M_PI)*sin(time*.006f+seed+t*3)*span*.14f:0;
   VectorMA(center,t*height,up,v->xyz);
   VectorMA(v->xyz,(u-.5f)*span+sway,across,v->xyz);
   a=opacity*life;
   if(kind>=9)a*=sin(u*M_PI)*sin(t*M_PI);
   AM_Color(v,AuraObjectColor(entry,color),AuraObjectFade(entry,opacity*life,a),entry&&entry->useTint?0:kind>=9?.18f:0);
   v->st[0]=.003f+.994f*u;v->st[1]=.003f+.994f*(1-t);
   if(kind==8){
    int atlas=((int)age+seed)%4;
    v->st[0]=(atlas%2)*.5f+.004f+.492f*u;
    v->st[1]=(atlas/2)*.5f+.004f+.492f*(1-t);
   }
  }
  for(j=0;j<rows;j++)for(i=0;i<2;i++){
   quad[0]=mesh[j][i];quad[1]=mesh[j][i+1];quad[2]=mesh[j+1][i+1];quad[3]=mesh[j+1][i];
   addQuad(material,quad);
  }
 }
}
#endif
