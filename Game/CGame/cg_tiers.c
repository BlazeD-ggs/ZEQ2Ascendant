#include "cg_local.h"
#include "../ascendant_uniforms.inc"
void parseTier(char *path,tierConfig_cg *tier);

qhandle_t CG_TierPortrait(const clientInfo_t *ci, int index) {
	qhandle_t portrait;
	if (index < 0 || index >= ARRAY_LEN(ci->tierConfig)) return 0;
	portrait=trap_CombatPortrait(ci->modelName,ci->skinName,index+1);
	if(portrait) return portrait;
	if(!ci->deferred && ci->tierConfig[index].icon) return ci->tierConfig[index].icon;
	return trap_R_RegisterShaderNoMip("interface/ascendant/server-flow-v2/icon-users.png");
}
static qhandle_t CG_RegisterTierSegment(const char *model, const char *part, int tier,
 const qhandle_t *models, const qboolean *fullBodies) {
 char path[ASC_UNIFORM_PATH];
 int previous;
 Com_sprintf(path,sizeof(path),"players/%s/tier%d/%s.iqm",model,tier,part);
 if(Asc_UniformExists(path))return trap_R_RegisterModel(path);
 Com_sprintf(path,sizeof(path),"players/%s/tier%d/%s.md3",model,tier,part);
 if(Asc_UniformExists(path))return trap_R_RegisterModel(path);
 for(previous=tier-2;previous>=0;previous--)
  if(!fullBodies[previous] && models[previous])return models[previous];
 if(tier>1)return CG_RegisterTierSegment(model,part,1,models,fullBodies);
 return 0;
}

qboolean CG_RegisterClientModelnameWithTiers(clientInfo_t *ci, const char *modelName, const char *skinName){
	int i,partIndex,damageIndex,lastSkinIndex,lastModelIndex;
	ascUniform_t uniform;
	qboolean baseIQM;
	char filename[MAX_QPATH * 2];
	char tierPath[ASC_UNIFORM_PATH];
	char tempPath[MAX_QPATH];
	char legsPath[MAX_QPATH];
	char headPath[MAX_QPATH];
	char headPrefix[8],upperPrefix[8],lowerPrefix[8];
	Asc_ResolveUniform(&uniform,modelName,skinName);
	modelName=uniform.character;
	Q_strncpyz(ci->resolvedModelName,modelName,sizeof(ci->resolvedModelName));
	if(!Q_stricmpn(skinName,"uniform_",8))skinName="default";
	strcpy(headPrefix,"head_");
	strcpy(lowerPrefix,"lower_");
	strcpy(upperPrefix,"upper_");
	Com_sprintf(filename,sizeof(filename),"players/%s/iqm_fullbody.cfg",modelName);
	baseIQM = trap_FS_FOpenFile(filename,0,FS_READ)>0;
	Com_sprintf(legsPath,sizeof(legsPath),"%s",modelName);
	Com_sprintf(headPath,sizeof(headPath),"%s",modelName);
	Com_sprintf(tempPath,sizeof(tempPath),"players/%s/animation.cfg",ci->legsModelName);
	if(ci->legsModelName && trap_FS_FOpenFile(tempPath,0,FS_READ)>0){Com_sprintf(legsPath,sizeof(legsPath),"%s",ci->legsModelName);}
	Com_sprintf(tempPath,sizeof(tempPath),"players/%s/animation.cfg",ci->headModelName);
	if(ci->headModelName && trap_FS_FOpenFile(tempPath,0,FS_READ)>0){Com_sprintf(headPath,sizeof(headPath),"%s",ci->headModelName);}
	if(baseIQM || uniform.linked) {
		Q_strncpyz(legsPath,modelName,sizeof(legsPath));
		Q_strncpyz(headPath,modelName,sizeof(headPath));
	}
	//Com_Printf("RegisterClientModelnameWithTiers: before animation load ci->usingMD4 = %i\n", ci->usingMD4);
	if(!Asc_UniformRootFile(&uniform,"animation.cfg",filename) || !CG_ParseAnimationFile(filename,ci)){
		Com_sprintf(filename,sizeof(filename),"players/%s/animation.cfg",modelName);
		if(!CG_ParseAnimationFile(filename,ci)){
		Com_sprintf(filename,sizeof(filename),"players/characters/%s/animation.cfg",modelName);
		if(!CG_ParseAnimationFile(filename,ci)){
			//Com_Printf("Failed to load animation file %s\n",filename);
			return qfalse;
		}
	}
	}
	//Com_Printf("RegisterClientModelnameWithTiers: after animation load ci->usingMD4 = %i\n", ci->usingMD4);
	if(ci->usingMD4 == qtrue) // Alex Adding
	{
		//Com_Printf("MD4 Part of RegisterClientModelnameWithTiers\n");
		// TODO: MD4 Specific set up later on if needed...
	}
	for(i=0;i<8;++i){
		qhandle_t uniformBody=0, uniformParts[3]={0,0,0};
		qboolean tierOverride;
		int part;
		const char *parts[3]={"head","upper","lower"};
		// ===================================
		// Config
		// ===================================
		Com_sprintf(tierPath,sizeof(tierPath),"players/%s/tier%d/tier.cfg",modelName,i+1);
		tierOverride=Asc_UniformTierFile(&uniform,i+1,"tier.cfg",filename);
		if(i>0 && !tierOverride && !Asc_UniformExists(tierPath)) {
			Com_sprintf(tierPath,sizeof(tierPath),"players/%s/tier%d/icon.png",modelName,i+1);
			if(!Asc_UniformExists(tierPath)) continue;
		}
		memset(&ci->tierConfig[i],0,sizeof(tierConfig_cg));
		if(Asc_UniformTierFile(&uniform,i+1,"icon.png",tierPath))
			ci->tierConfig[i].icon=trap_R_RegisterShaderNoMip(tierPath);
		if(!ci->tierConfig[i].icon) {
			Com_sprintf(tierPath,sizeof(tierPath),"players/%s/tier%d/icon",modelName,i+1);
			ci->tierConfig[i].icon=trap_R_RegisterShaderNoMip(tierPath);
		}
		if(!ci->tierConfig[i].icon) {
			Com_sprintf(tierPath,sizeof(tierPath),"players/%s/icon_%s",modelName,skinName);
			ci->tierConfig[i].icon=trap_R_RegisterShaderNoMip(tierPath);
		}
		if(!ci->tierConfig[i].icon) {
			Com_sprintf(tierPath,sizeof(tierPath),"players/%s/icon_default",modelName);
			ci->tierConfig[i].icon=trap_R_RegisterShaderNoMip(tierPath);
		}
		if(!ci->tierConfig[i].icon)
			ci->tierConfig[i].icon=trap_R_RegisterShaderNoMip("interface/ascendant/server-flow-v2/icon-users.png");
		Com_sprintf(tierPath,sizeof(tierPath),"players/%s/tier%i/",modelName,i+1);
		if(trap_FS_FOpenFile(strcat(tierPath,"transformFirst.ogg"),0,FS_READ)>0){
			Com_sprintf(tierPath,sizeof(tierPath),"players/%s/tier%i/",modelName,i+1);
			ci->tierConfig[i].soundTransformFirst = trap_S_RegisterSound(strcat(tierPath,"transformFirst.ogg"),qfalse);
		}
		Com_sprintf(tierPath,sizeof(tierPath),"players/%s/tier%i/",modelName,i+1);
		if(trap_FS_FOpenFile(strcat(tierPath,"transformUp.ogg"),0,FS_READ)>0){
			Com_sprintf(tierPath,sizeof(tierPath),"players/%s/tier%i/",modelName,i+1);
			ci->tierConfig[i].soundTransformUp = trap_S_RegisterSound(strcat(tierPath,"transformUp.ogg"),qfalse);
		}
		Com_sprintf(tierPath,sizeof(tierPath),"players/%s/tier%i/",modelName,i+1);
		if(trap_FS_FOpenFile(strcat(tierPath,"transformDown.ogg"),0,FS_READ)>0){
			Com_sprintf(tierPath,sizeof(tierPath),"players/%s/tier%i/",modelName,i+1);
			ci->tierConfig[i].soundTransformDown = trap_S_RegisterSound(strcat(tierPath,"transformDown.ogg"),qfalse);
		}
		Com_sprintf(tierPath,sizeof(tierPath),"players/%s/tier%i/",modelName,i+1);
		if(trap_FS_FOpenFile(strcat(tierPath,"poweringUp.ogg"),0,FS_READ)>0){
			Com_sprintf(tierPath,sizeof(tierPath),"players/%s/tier%i/",modelName,i+1);
			ci->tierConfig[i].soundPoweringUp = trap_S_RegisterSound(strcat(tierPath,"poweringUp.ogg"),qfalse);
		}
		Com_sprintf(filename,sizeof(filename),"players/tierDefault.cfg",modelName,i+1);
		parseTier(filename,&ci->tierConfig[i]);
		Com_sprintf(filename,sizeof(filename),"players/%s/tier%i/tier.cfg",modelName,i+1);
		parseTier(filename,&ci->tierConfig[i]);
		if(tierOverride && Asc_UniformTierFile(&uniform,i+1,"tier.cfg",filename))
			parseTier(filename,&ci->tierConfig[i]);
		// ===================================
		// Models
		// ===================================
		if(Asc_UniformTierFile(&uniform,i+1,"body.iqm",filename))
			uniformBody=trap_R_RegisterModel(filename);
		if(!uniformBody && uniform.folder[0] && (!baseIQM || Asc_UniformSegmented(&uniform,i+1))) {
			for(part=0;part<3;part++)
				if(Asc_UniformPart(&uniform,i+1,parts[part],filename))
					uniformParts[part]=trap_R_RegisterModel(filename);
		}
		ci->fullBodyIQM[i]=uniformBody || (baseIQM && !(uniformParts[0] && uniformParts[1] && uniformParts[2]));
		Com_sprintf(filename,sizeof(filename),"players/%s/tier%d/body.zMesh",modelName,i+1);
		if(uniformBody) {
			ci->legsModel[i]=ci->torsoModel[i]=ci->headModel[i]=uniformBody;
		}
		else if(ci->fullBodyIQM[i]){
			Com_sprintf(filename,sizeof(filename),"players/%s/tier%i/body.iqm",modelName,i+1);
			ci->legsModel[i] = trap_R_RegisterModel(filename);
			if(!ci->legsModel[i] && i>0) {
				Com_sprintf(filename,sizeof(filename),"players/%s/tier1/body.iqm",modelName);
				ci->legsModel[i]=trap_R_RegisterModel(filename);
			}
			if(!ci->legsModel[i]) return qfalse;
			ci->torsoModel[i] = ci->headModel[i] = ci->legsModel[i];
		}
		else if(ci->usingMD4 && !uniformParts[0] && !uniformParts[1] && !uniformParts[2] && trap_FS_FOpenFile(filename,0,FS_READ)>0){
			ci->legsModel[i] = trap_R_RegisterModel(filename);
		}
		else {
			ci->legsModel[i]=uniformParts[2] ? uniformParts[2] :
				CG_RegisterTierSegment(legsPath,"lower",i+1,ci->legsModel,ci->fullBodyIQM);
			ci->torsoModel[i]=uniformParts[1] ? uniformParts[1] :
				CG_RegisterTierSegment(modelName,"upper",i+1,ci->torsoModel,ci->fullBodyIQM);
			ci->headModel[i]=uniformParts[0] ? uniformParts[0] :
				CG_RegisterTierSegment(headPath,"head",i+1,ci->headModel,ci->fullBodyIQM);
			if(!ci->legsModel[i] || !ci->torsoModel[i] || !ci->headModel[i])return qfalse;
		}
		// ===================================
		// Skins
		// ===================================
		/* An IQM uniform replaces the complete tier skin. Register it first so
		 * the renderer only decodes the chosen outfit and its damage states. */
		if (ci->fullBodyIQM[i] && Asc_UniformTierFile(&uniform,i+1,"default.skin",filename)) {
			qhandle_t skin;
			skin = trap_R_RegisterSkin(filename);
			if (skin) {
				ci->legsSkin[i] = ci->torsoSkin[i] = ci->headSkin[i] = skin;
				for (damageIndex=9;damageIndex>=0;damageIndex--) {
					if (Asc_UniformTierFile(&uniform,i+1,va("default_percent%d.skin",(damageIndex+1)*10),filename)) {
						qhandle_t damageSkin = trap_R_RegisterSkin(filename);
						if (damageSkin) skin = damageSkin;
					}
					for (partIndex=0;partIndex<3;partIndex++) {
						ci->modelDamageState[i][partIndex][damageIndex] = ci->legsModel[i];
						ci->skinDamageState[i][partIndex][damageIndex] = skin;
					}
				}
				continue;
			}
		}
		Com_sprintf(filename,sizeof(filename),"players/%s/tier%i/%s.skin",legsPath,i+1,skinName);
		if(trap_FS_FOpenFile(filename,0,FS_READ)>0){
			strcpy(headPrefix,"");
			strcpy(lowerPrefix,"");
			strcpy(upperPrefix,"");
		}
		Com_sprintf(filename,sizeof(filename),"players/%s/tier%i/%s%s.skin",legsPath,i+1,skinName,lowerPrefix);
		if(trap_FS_FOpenFile(filename,0,FS_READ)>0){ci->legsSkin[i] = trap_R_RegisterSkin(filename);}
		else if(i!=0){ci->legsSkin[i] = ci->legsSkin[i - 1];}
		else{return qfalse;}
		Com_sprintf(filename,sizeof(filename),"players/%s/tier%i/%s%s.skin",modelName,i+1,skinName,upperPrefix);
		if(trap_FS_FOpenFile(filename,0,FS_READ)>0){ci->torsoSkin[i] = trap_R_RegisterSkin(filename);}
		else if(i!=0){ci->torsoSkin[i] = ci->torsoSkin[i - 1];}	
		else{return qfalse;}
		Com_sprintf(filename, sizeof(filename), "players/%s/tier%i/%s%s.skin", headPath, i+1,skinName,headPrefix);
		if(trap_FS_FOpenFile(filename,0,FS_READ)>0){ci->headSkin[i] = trap_R_RegisterSkin(filename);}
		else if(i!=0){ci->headSkin[i] = ci->headSkin[i - 1];}
		else{return qfalse;}
		// ===================================
		// Damage States
		// ===================================
		for(partIndex=0;partIndex<3;++partIndex){
			lastSkinIndex = -1;
			lastModelIndex = -1;
			for(damageIndex=9;damageIndex>=0;--damageIndex){
				if(cgs.maxclients>16 && ci!=&cgs.clientinfo[cg.clientNum] && trap_MemoryRemaining()<320*1024*1024){
                    ci->modelDamageState[i][partIndex][damageIndex]=ci->fullBodyIQM[i]?ci->legsModel[i]:
                        partIndex==0?ci->headModel[i]:partIndex==1?ci->torsoModel[i]:ci->legsModel[i];
                    ci->skinDamageState[i][partIndex][damageIndex]=ci->fullBodyIQM[i]?ci->legsSkin[i]:
                        partIndex==0?ci->headSkin[i]:partIndex==1?ci->torsoSkin[i]:ci->legsSkin[i];
                    continue;
                }
                if(ci->fullBodyIQM[i]){
					ci->modelDamageState[i][partIndex][damageIndex] = ci->legsModel[i];
					Com_sprintf(filename, sizeof(filename), "players/%s/tier%i/%s_percent%i.skin",modelName,i+1,skinName,(damageIndex+1)*10);
					if(trap_FS_FOpenFile(filename,0,FS_READ)>0){
						ci->skinDamageState[i][partIndex][damageIndex] = trap_R_RegisterSkin(filename);
						lastSkinIndex = damageIndex;
					}
					else{ci->skinDamageState[i][partIndex][damageIndex] = lastSkinIndex != -1 ? ci->skinDamageState[i][partIndex][lastSkinIndex] : ci->legsSkin[i];}
					continue;
				}
				if(partIndex==0){
					Com_sprintf(filename, sizeof(filename), "players/%s/tier%i/head_percent%i.md3",headPath,i+1,(damageIndex+1)*10);
					if(!uniformParts[0] && Asc_UniformExists(filename)){
						ci->modelDamageState[i][partIndex][damageIndex] = trap_R_RegisterModel(filename);
						lastModelIndex = damageIndex;
					}
					else{ci->modelDamageState[i][partIndex][damageIndex] = lastModelIndex != -1? ci->modelDamageState[i][partIndex][lastModelIndex] : ci->headModel[i];}
					Com_sprintf(filename, sizeof(filename), "players/%s/tier%i/%s%s_percent%i.skin",headPath,i+1,headPrefix,skinName,(damageIndex+1)*10);
					if(trap_FS_FOpenFile(filename,0,FS_READ)>0){
						ci->skinDamageState[i][partIndex][damageIndex] = trap_R_RegisterSkin(filename);
						lastSkinIndex = damageIndex;
					}
					else{ci->skinDamageState[i][partIndex][damageIndex] = lastSkinIndex != -1 ? ci->skinDamageState[i][partIndex][lastSkinIndex] : ci->headSkin[i];}
				}
				else if(partIndex==1){
					Com_sprintf(filename, sizeof(filename), "players/%s/tier%i/upper_percent%i.md3",modelName,i+1,(damageIndex+1)*10);
					if(!uniformParts[1] && Asc_UniformExists(filename)){
						ci->modelDamageState[i][partIndex][damageIndex] = trap_R_RegisterModel(filename);
						lastModelIndex = damageIndex;
					}
					else{ci->modelDamageState[i][partIndex][damageIndex] = lastModelIndex != -1? ci->modelDamageState[i][partIndex][lastModelIndex] : ci->torsoModel[i];}
					Com_sprintf(filename, sizeof(filename), "players/%s/tier%i/%s%s_percent%i.skin",modelName,i+1,upperPrefix,skinName,(damageIndex+1)*10);
					if(trap_FS_FOpenFile(filename,0,FS_READ)>0){
						ci->skinDamageState[i][partIndex][damageIndex] = trap_R_RegisterSkin(filename);
						lastSkinIndex = damageIndex;
					}
					else{ci->skinDamageState[i][partIndex][damageIndex] = lastSkinIndex != -1 ? ci->skinDamageState[i][partIndex][lastSkinIndex] : ci->torsoSkin[i];}
				}
				else if(partIndex==2){
					Com_sprintf(filename, sizeof(filename), "players/%s/tier%i/lower_percent%i.md3",legsPath,i+1,(damageIndex+1)*10);
					if(!uniformParts[2] && Asc_UniformExists(filename)){
						ci->modelDamageState[i][partIndex][damageIndex] = trap_R_RegisterModel(filename);
						lastModelIndex = damageIndex;
					}
					else{ci->modelDamageState[i][partIndex][damageIndex] = lastModelIndex != -1? ci->modelDamageState[i][partIndex][lastModelIndex] : ci->legsModel[i];}
					Com_sprintf(filename, sizeof(filename), "players/%s/tier%i/%s%s_percent%i.skin",legsPath,i+1,lowerPrefix,skinName,(damageIndex+1)*10);
					if(trap_FS_FOpenFile(filename,0,FS_READ)>0){
						ci->skinDamageState[i][partIndex][damageIndex] = trap_R_RegisterSkin(filename);
						lastSkinIndex = damageIndex;
					}
					else{ci->skinDamageState[i][partIndex][damageIndex] = lastSkinIndex != -1 ? ci->skinDamageState[i][partIndex][lastSkinIndex] : ci->legsSkin[i];}
				}
			}
		}
	}
	/* Uniforms are optional replacement skins; default tiers remain the fallback. */
 if(uniform.folder[0]){
  qhandle_t uniformHandle;
  for(i=0;i<8;i++){
   if(ci->fullBodyIQM[i] || !Asc_UniformTierFile(&uniform,i+1,"default.skin",filename))continue;
   uniformHandle=trap_R_RegisterSkin(filename);if(!uniformHandle)continue;
   ci->legsSkin[i]=ci->torsoSkin[i]=ci->headSkin[i]=uniformHandle;
   for(partIndex=0;partIndex<3;partIndex++)for(damageIndex=0;damageIndex<10;damageIndex++)ci->skinDamageState[i][partIndex][damageIndex]=uniformHandle;
  }
 }
 return qtrue;
}
void parseTier(char *path,tierConfig_cg *tier){
	fileHandle_t tierCFG;
	int i;
	char *token,*parse;
	int fileLength;
	char fileContents[32000];
	if(trap_FS_FOpenFile(path,0,FS_READ)>0){
		fileLength = trap_FS_FOpenFile(path,&tierCFG,FS_READ);
		if(fileLength<=0 || fileLength>=sizeof(fileContents)) {
			if(tierCFG)trap_FS_FCloseFile(tierCFG);
			return;
		}
		trap_FS_Read(fileContents,fileLength,tierCFG);
		fileContents[fileLength] = 0;
		trap_FS_FCloseFile(tierCFG);
		parse = fileContents;
		while(1){
			token = COM_Parse(&parse);
			if(!token[0]){break;}
			else if(!Q_stricmp(token,"tierName")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				Q_strncpyz(tier->name, token, sizeof(tier->name));
			}
			else if(!Q_stricmp(token,"tierIcon")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->icon = trap_R_RegisterShaderNoMip(token);
			}
			else if(!Q_stricmp(token,"powerLevelHudMultiplier")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->hudMultiplier = atof(token);
			}
			else if(!Q_stricmp(token,"transformCameraDefault")){
				for(i=0;i<3;i++){
					token = COM_Parse(&parse);
					if(!token[0]){break;}
					tier->transformCameraDefault[i] = atoi(token);
				}
			}
			else if(!Q_stricmp(token,"transformCameraOrbit")){
				for(i=0;i<2;i++){
					token = COM_Parse(&parse);
					if(!token[0]){break;}
					tier->transformCameraOrbit[i] = atoi(token);
				}
			}
			else if(!Q_stricmp(token,"transformCameraZoom")){
				for(i=0;i<2;i++){
					token = COM_Parse(&parse);
					if(!token[0]){break;}
					tier->transformCameraZoom[i] = atoi(token);
				}
			}
			else if(!Q_stricmp(token,"transformCameraPan")){
				for(i=0;i<2;i++){
					token = COM_Parse(&parse);
					if(!token[0]){break;}
					tier->transformCameraPan[i] = atoi(token);
				}
			}
			else if(!Q_stricmp(token,"sustainCurrent")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->sustainCurrent = atoi(token);
			}
			else if(!Q_stricmp(token,"sustainMaximum")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->sustainMaximum = atoi(token);
			}
			else if(!Q_stricmp(token,"sustainFatigue")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->sustainFatigue = atoi(token);
			}
			else if(!Q_stricmp(token,"sustainHealth")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->sustainHealth = atoi(token);
			}
			else if(!Q_stricmp(token,"requirementCurrent")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->requirementCurrent = atoi(token);
			}
			else if(!Q_stricmp(token,"requirementFatigue")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->requirementFatigue = atoi(token);
			}
			else if(!Q_stricmp(token,"requirementMaximum")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->requirementMaximum = atoi(token);
			}
			else if(!Q_stricmp(token,"requirementHealth")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->requirementHealth = atoi(token);
			}
			else if(!Q_stricmp(token,"transformSoundFirst")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->soundTransformFirst = trap_S_RegisterSound(token,qfalse);
			}
			else if(!Q_stricmp(token,"transformSoundUp")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->soundTransformUp = trap_S_RegisterSound(token,qfalse);
			}
			else if(!Q_stricmp(token,"transformSoundDown")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->soundTransformDown = trap_S_RegisterSound(token,qfalse);
			}
			else if(!Q_stricmp(token,"poweringUpSound")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->soundPoweringUp = trap_S_RegisterSound(token,qfalse);
			}
			else if(!Q_stricmp(token,"damageFeatures")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->damageFeatures = strlen(token) == 4 ? qtrue : qfalse;
			}
			else if(!Q_stricmp(token,"damageModelsRevertHealed")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->damageModelsRevertHealed = strlen(token) == 4 ? qtrue : qfalse;
			}
			else if(!Q_stricmp(token,"damageTexturesRevertHealed")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				tier->damageTexturesRevertHealed = strlen(token) == 4 ? qtrue : qfalse;
			}
		}
	}
}
