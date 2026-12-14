/* Optional mixture; normal and special keep their existing density/behavior. */
static void CG_AuraEnhancedLayersRender(centity_t *player,auraState_t *state,auraConfig_t *config){
 int base,quota,reserve,spent;
 if(config->auraStyle==1){CG_AuraModernRender(player,state,config);return;}
 base=amFrame==cg.clientFrame?amPolys:0;
 CG_AuraNormalRender(player,state,config);
 quota=AM_BUDGET;
 if(player->currentState.clientNum!=cg.predictedPlayerState.clientNum&&amCrowd>0)quota=(AM_BUDGET-628)/amCrowd;
 reserve=config->auraStyle==2&&quota>=120?100:0;
 spent=amPolys-base;
 CG_AuraGroupedCurrentsRender(player,state,config,spent+reserve);
 if(reserve&&quota-(amPolys-base)>=100)CG_AuraModernRender(player,state,config);
}
