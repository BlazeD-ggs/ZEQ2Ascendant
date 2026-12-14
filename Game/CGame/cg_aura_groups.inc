/* Small complete grouped ki currents: each roof-shaped cluster is one
 * advected RGBA sprite, not an aura silhouette or a continuous shell. */
static void CG_AuraGroupedCurrentsRender(centity_t *player,auraState_t *state,auraConfig_t *config,int baseSpent){
 float distance;
 int client,count,i,allowance;
 static qhandle_t materials[3];
 if(!config->showAura||(!state->isActive&&state->modulate<=.01f)||cg_particlesQuality.integer<=0)return;
 client=player->currentState.clientNum;if(client<0||client>=MAX_CLIENTS)return;
 if(client==cg.predictedPlayerState.clientNum&&!cg.renderingThirdPerson)return;
 distance=Distance(cg.refdef.vieworg,player->lerpOrigin);if(distance>650)return;
 allowance=AM_BUDGET-amPolys;
 if(client!=cg.predictedPlayerState.clientNum&&amCrowd>0){
  i=(AM_BUDGET-628)/amCrowd-baseSpent;if(i<allowance)allowance=i;
 }
 count=allowance/6;if(count>8)count=8;if(count<=0)return;
 if(!materials[0])for(i=0;i<3;i++){
  char name[64];Com_sprintf(name,sizeof(name),"ascendant/auraGroupedCurrentV16_%i",i);
  materials[i]=trap_R_RegisterShader(name);
 }
 AN_GroupedCurrentsRender(materials, state->origin, state->bodyAxis, cg.refdef.vieworg,
  config->auraColor, AM_BodySize(player,state,config), Com_Clamp(0,1,state->modulate),
  cg.time, client, count, AM_Quad);
}
