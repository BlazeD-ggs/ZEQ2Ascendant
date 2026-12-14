/* An inverted, depth-tested shell around the current animated model. */
typedef struct {
 qhandle_t material;
 byte rgba[4];
 float shaderTime;
} auraOutlinePass_t;

static int AuraOutlinePasses(const soarPath_t *entry,const vec3_t auraColor,int time,int seed,
 float fade,qboolean halo,qhandle_t (*shader)(const char *),auraOutlinePass_t passes[2]){
 static const float widths[]={.23f,.39f,.62f,.94f,1.38f,2,2.9f,4.2f};
 static qhandle_t materials[8][3];
 vec3_t color;
 float width=entry->style.width*5.4f;
 float phase=time*.001f*entry->vfx[2]*2*M_PI+seed*1.94f;
 float alpha=entry->style.opacity*fade*(1-entry->vfx[0]*(.51f+.30f*sin(phase)+.19f*sin(phase*1.67f+.8f)));
 int core=0,noise=(int)(entry->vfx[1]*2.99f),i,j,count=halo?2:1;
 if(alpha<.004f)return 0;
 while(core<ARRAY_LEN(widths)-1&&width>(widths[core]+widths[core+1])*.5f)core++;
 VectorCopy(auraColor,color);
 if(entry->vfx[3])VectorSet(color,entry->vfx[4],entry->vfx[5],entry->offset[0]);
 if(entry->useTint)VectorCopy(entry->tint,color);
 for(i=0;i<count;i++){
  int band=i?(core<6?core+2:7):core;
  if(!materials[band][noise])
   materials[band][noise]=shader(va("ascendant/auraOutline_%d_%d",band,noise));
  passes[i].material=materials[band][noise];
  for(j=0;j<3;j++)passes[i].rgba[j]=(byte)(255*Com_Clamp(0,1,color[j]));
  passes[i].rgba[3]=(byte)(255*Com_Clamp(0,1,AuraObjectFade(entry,alpha,alpha*(i?.22f:.86f))));
  passes[i].shaderTime=time*.001f*(1-entry->vfx[2]/4)-seed*.19f;
 }
 return count;
}

static void AuraOutlineMaterial(refEntity_t *mesh,const auraOutlinePass_t *pass){
 mesh->customShader=pass->material;
 mesh->renderfx=(mesh->renderfx&~(RF_DEPTHHACK|RF_SHADOW_PLANE|RF_ASC_KO_EYES))|RF_NOSHADOW;
 memcpy(mesh->shaderRGBA,pass->rgba,sizeof(mesh->shaderRGBA));
 mesh->shaderTime=pass->shaderTime;
}
