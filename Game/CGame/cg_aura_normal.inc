/* Normal anime aura: retained large bars and separate fine ascending currents.
 * World-space body attachment; no position history or velocity deformation.
 * The approved V11 special renderer in cg_aura_modern.inc stays unchanged. */
static int AM_ParseStyle(const char *token){
 return !Q_stricmp(token,"mixed")||!Q_stricmp(token,"2")?2:(!Q_stricmp(token,"special")||!Q_stricmp(token,"1")?1:0);
}
static void CG_AuraNormalRender(centity_t *player,auraState_t *state,auraConfig_t *config){
 float distance,size,charge,opacity;
 int i,lobes,rings,client,remoteBudget;
 qboolean authored=soarCustom&&soarProfile->normal;
 qboolean coarse;
 static qhandle_t material;
 if(amFrame!=cg.clientFrame){amFrame=cg.clientFrame;amPolys=0;amCrowd=0;
  for(i=0;i<MAX_CLIENTS;i++)if(cg_entities[i].currentValid&&cg_entities[i].currentState.eType==ET_PLAYER
   &&((cg_entities[i].currentState.eFlags&EF_AURA)||auraStates[i].isActive||auraStates[i].modulate>.01f))amCrowd++;
 }
 if(!config->showAura||(!state->isActive&&state->modulate<=.01f))return;
 client=player->currentState.clientNum;if(client<0||client>=MAX_CLIENTS)return;
 if(client==cg.predictedPlayerState.clientNum&&!cg.renderingThirdPerson)return;
 distance=Distance(cg.refdef.vieworg,player->lerpOrigin);if(distance>2600)return;
 if(!material)material=trap_R_RegisterShader("ascendant/auraNormalBandsV12");
 size=SoarAuthoredSize(player,state,config);charge=(player->currentState.playerBitFlags&usingAlter)?1:0;
 opacity=Com_Clamp(0,1,state->modulate);
 coarse=distance>1400||cg_particlesQuality.integer<=0||(amCrowd>10&&client!=cg.predictedPlayerState.clientNum);
 normalBandCount=0;
 if(authored)for(i=0;i<soarProfile->count;i++)if(!soarProfile->strokes[i].count)
  normalBands[normalBandCount++]=&soarProfile->strokes[i];
 lobes=authored?normalBandCount:(config->auraStyle==2?8:12);rings=8;
 if(distance>650){if(lobes>4)lobes=4;rings=4;}
 if(!soarStudioPreview && CG_SecondaryFighter(client)){if(lobes>3)lobes=3;if(rings>3)rings=3;}
 if(coarse){if(lobes>1)lobes=1;rings=2;}
 if(lobes>12)rings=4;
 if(client!=cg.predictedPlayerState.clientNum&&amCrowd>0){
  /* Reserve enough for a special local aura even in a mixed-style match. */
  remoteBudget=(AM_BUDGET-628)/amCrowd;
  if(config->auraStyle==2&&remoteBudget>=120)remoteBudget-=100;
  while(lobes*rings*4>remoteBudget&&lobes>1)lobes--;
  if(lobes*rings*4>remoteBudget){lobes=1;rings=2;coarse=qtrue;}
 }
 AN_Render(material, state->origin, state->bodyAxis, cg.refdef.vieworg,
  config->auraColor, size, charge, opacity, cg.time, client, lobes, rings, coarse,
  !authored&&!coarse&&distance<=650&&(client==cg.predictedPlayerState.clientNum||amCrowd<=1),
  config->auraStyle==2, authored?NormalBandEdit:(anBandEdit_t)0, AM_Quad);
}
