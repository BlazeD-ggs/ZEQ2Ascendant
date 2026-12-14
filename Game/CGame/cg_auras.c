// Copyright (C) 2003-2004 RiO
//
// cg_auras.c -- generates and displays auras
//

#include "cg_local.h"
#include "../ascendant_uniforms.h"

static auraState_t	auraStates[MAX_CLIENTS];
#include "cg_aura_modern.inc"
#include "cg_soar_aura.inc"
#include "cg_aura_normal.inc"
#include "cg_aura_groups.inc"
#include "cg_aura_mixed.inc"

/* The guard uses actual world-space ribbons on a sphere. Shape controls
 * work on the same eight-point cage as the other Aura Studio VFX layers. */
static void CG_BlastGuardRibbon(const soarProfile_t *profile,const soarPath_t *entry,
	const vec3_t center,int layer,int slices) {
	static const vec3_t blue={.32f,.66f,1};
	soarShape_t shape;
	polyVert_t strips[2][3], batch[40*8];
	const float *color=AuraObjectColor(entry,AuraProfileColor(profile,blue));
	const soarProfile_t *previous=soarProfile;
	float phase=cg.time*.001f*entry->vfx[0];
	float width=entry->style.width*.48f*entry->vfx[5];
	float bright=entry->style.opacity*entry->vfx[3];
	int ring, segment, across, count;
	soarProfile=profile;
	shape.reach=ASC_BLAST_GUARD_RADIUS*1.8f*profile->radius;
	shape.radius=ASC_BLAST_GUARD_RADIUS*profile->radius;
	for (ring=0;ring<5;ring++) {
		count=0;
		for (segment=0;segment<=slices;segment++) {
			int curr=segment&1, prev=1-curr;
			float theta=segment*2*M_PI/slices;
			float latitude=(ring-2)*.48f+.14f*sin(phase*1.7f+ring*2.3f+layer);
			float turb=AuraVfxTurbulence(entry,sin(latitude));
			float ribbon=.5f+.5f*sin(theta*5+phase*4+ring*1.7f+layer*3);
			float radius=shape.radius*(1+turb*(.09f*sin(theta*7-phase*5+ring)+.03f*ribbon));
			latitude+=turb*(.24f*sin(theta*3+phase*3+ring)+.065f*sin(theta*11-phase*5));
			for (across=0;across<3;across++) {
				polyVert_t *v=&strips[curr][across];
				vec3_t local;
				float lat=latitude+(across-1)*width;
				float alpha=across==1?bright*Com_Clamp(.1f,1,1-entry->vfx[2]*ribbon):0;
				VectorSet(local,shape.reach*.4f+radius*cos(lat)*cos(theta),
					radius*cos(lat)*sin(theta),radius*sin(lat)*profile->reach);
				SoarDomePoint(entry,&shape,local);
				if (profile->hasGroup || profile->hasWarp) SoarGroupPoint(local,shape.reach,shape.radius);
				local[0]-=shape.reach*.4f;
				VectorAdd(center,local,v->xyz);
				AM_Color(v,color,AuraObjectFade(entry,alpha,alpha*.70f),across==1?.28f:0);
				v->st[0]=v->st[1]=0;
			}
			if (segment) for (across=0;across<2;across++) {
				batch[count++]=strips[prev][across];
				batch[count++]=strips[prev][across+1];
				batch[count++]=strips[curr][across+1];
				batch[count++]=strips[curr][across];
			}
		}
		trap_R_AddPolysToScene(soarVfxMaterial,4,batch,count/4);
	}
	if (entry->vfx[4]>0 && bright>0)
		trap_R_AddLightToScene(center,entry->vfx[4],color[0]*bright,color[1]*bright,color[2]*bright);
	soarProfile=previous;
}

void CG_DrawBlastGuardVfx(centity_t *cent,float *classicOpacity) {
	/* A small cache keeps configuration IO off the draw path between refreshes. */
	typedef struct { int next, tier, client; qboolean found; char model[MAX_QPATH]; soarProfile_t profile; } guardAura_t;
	static guardAura_t cache[8];
	guardAura_t *guard;
	const char *model;
	vec3_t center;
	int i, layers=0, client=cent->currentState.clientNum, tier, interval, samples;
	float distance;
	qboolean studio=soarStudioPreview==3;
	if (client<0 || client>=MAX_CLIENTS || !soarVfxMaterial) return;
	model=cgs.clientinfo[client].modelName;
	tier=cent->currentState.tier+1;
	interval=studio?45:1600;
	guard=&cache[studio?7:client%7];
	if (!guard->next || cg.time>=guard->next || cg.time+interval<guard->next
		|| tier!=guard->tier || client!=guard->client || Q_stricmp(guard->model,model)) {
		guard->next=cg.time+interval;
		guard->client=client;
		guard->tier=tier;
		Q_strncpyz(guard->model,model,sizeof(guard->model));
		guard->found=studio?SoarReadProfile("studio/soar.cfg",&guard->profile):
			AuraReadUseProfile(model,"barrier",tier,&guard->profile);
	}
	if (!guard->found) return;
	*classicOpacity=guard->profile.glowAlpha;
	VectorCopy(cent->lerpOrigin,center);
	center[2]+=9;
	distance=Distance(cg.refdef.vieworg,center);
	samples=studio || distance<480?40:distance<1000?24:16;
	for (i=0;i<guard->profile.count && layers<(distance<700?4:2);i++) {
		const soarPath_t *entry=&guard->profile.strokes[i];
		if (entry->kind!=6 || entry->style.opacity<=0 || entry->vfx[3]<=0) continue;
		CG_BlastGuardRibbon(&guard->profile,entry,center,layers++,samples);
	}
}

/* Upload all optional aura media while the loading screen is still active. */
void CG_PrecacheAuraMedia(void){
 int i;char name[64];
 AM_InitShaders();
 soarMaterial=trap_R_RegisterShader("ascendant/auraNormalBandsV12");
 soarSpikeMaterial=trap_R_RegisterShader("ascendant/auraStudioSpike");
 soarVfxMaterial=trap_R_RegisterShader("ascendant/auraStudioVfx");
 trap_R_RegisterShader("ascendant/auraNormalBandsV12");
 for(i=0;i<3;i++){
  Com_sprintf(name,sizeof(name),"ascendant/auraGroupedCurrentV16_%i",i);
  trap_R_RegisterShader(name);
 }
}


// =================================================
//
//    S E T T I N G   U P   C O N V E X   H U L L
//
// =================================================

/*
========================
CG_Aura_BuildTailPoint
========================
  Builds position of the aura's tail point, dependant on velocity vector of player entity
*/
static void CG_Aura_BuildTailPoint(centity_t *player, auraState_t *state, auraConfig_t *config){
	vec3_t			tailDir;

	// Modern hybrid keeps the silhouette attached to the body, even while strafing.
	if(cg_auraModern.integer || (player->currentState.playerBitFlags & usingFlight))
		VectorCopy(state->bodyAxis,tailDir);
	else if(VectorNormalize2( player->currentState.pos.trDelta, tailDir) < 180)
		VectorSet( tailDir, 0, 0, 1);
	else
		VectorInverse( tailDir);

	// Using the established direction, set up the tail's potential hull point.
	VectorMA( state->origin, config->auraScale * config->tailLength, tailDir, state->tailPos);
 if(cg_auraModern.integer)AM_FitPoint(state->origin,tailDir,AM_BodySize(player,state,config),state->tailPos);
}


#include "../ascendant_aura_hull.h"

/*
=======================
CG_Aura_GetHullPoints
=======================
  Reads and prepares the positions of the tags for a convex hull aura.
*/
#define MAX_AURATAGNAME 12
static void CG_Aura_GetHullPoints( centity_t *player, auraState_t *state, auraConfig_t *config){
	char		tagName[MAX_AURATAGNAME];
	int			i, j;
	clientInfo_t	*ci;
	ci = &cgs.clientinfo[player->currentState.clientNum];
	j = 0;
	
	if(ci->usingMD4)
	{
		
			//Com_Printf("Finding tags!\n");
		for (i = 0;i < config->numTags[0]+config->numTags[1]+config->numTags[2];i++){
			orientation_t tagOrient;
			
			// Lerp the tag's position
			Com_sprintf( tagName, sizeof(tagName), "tag_aura%i", i);
			
			if (!CG_GetTagOrientationFromPlayerEntityLegsModel( player, tagName, &tagOrient)) continue;
			VectorCopy( tagOrient.origin, state->convexHull[j].pos_world);
			//Com_Printf("Found aura tag bone - %s\n",tagName);
			if (CG_WorldCoordToScreenCoordVec( state->convexHull[j].pos_world, state->convexHull[j].pos_screen)){
				state->convexHull[j].is_tail = qfalse;
				j++;
			}
		}
	}
	else
	{
		for (i = 0;i < config->numTags[0];i++){
			orientation_t tagOrient;
			
			// Lerp the tag's position
			Com_sprintf( tagName, sizeof(tagName), "tag_aura%i", i);
			
			if (!CG_GetTagOrientationFromPlayerEntityHeadModel( player, tagName, &tagOrient)) continue;
			VectorCopy( tagOrient.origin, state->convexHull[j].pos_world);

			if (CG_WorldCoordToScreenCoordVec( state->convexHull[j].pos_world, state->convexHull[j].pos_screen)){
				state->convexHull[j].is_tail = qfalse;
				j++;
			}
		}

		for (i = 0;i < config->numTags[1];i++){
			orientation_t tagOrient;
			
			// Lerp the tag's position
			Com_sprintf( tagName, sizeof(tagName), "tag_aura%i", i);
			
			if(!CG_GetTagOrientationFromPlayerEntityTorsoModel( player, tagName, &tagOrient)) continue;
			VectorCopy( tagOrient.origin, state->convexHull[j].pos_world);

			if (CG_WorldCoordToScreenCoordVec( state->convexHull[j].pos_world, state->convexHull[j].pos_screen)){
				state->convexHull[j].is_tail = qfalse;
				j++;
			}
		}

		for (i = 0;i < config->numTags[2];i++){
			orientation_t tagOrient;
			
			// Lerp the tag's position
			Com_sprintf( tagName, sizeof(tagName), "tag_aura%i", i);
			
			if(!CG_GetTagOrientationFromPlayerEntityLegsModel( player, tagName, &tagOrient)) continue;
			VectorCopy( tagOrient.origin, state->convexHull[j].pos_world);

			if (CG_WorldCoordToScreenCoordVec( state->convexHull[j].pos_world, state->convexHull[j].pos_screen)){
				state->convexHull[j].is_tail = qfalse;
				j++;
			}
		}
	}
	// Normalize authored tag outliers only in the hybrid mode.
 if(cg_auraModern.integer){
  vec3_t axis;float size=AM_BodySize(player,state,config);
  VectorCopy(state->bodyAxis,axis);
  for(i=0;i<j;i++){
   AM_FitPoint(state->origin,axis,size,state->convexHull[i].pos_world);
   CG_WorldCoordToScreenCoordVec(state->convexHull[i].pos_world,state->convexHull[i].pos_screen);
  }
 }
 // Find the aura's tail point
 CG_Aura_BuildTailPoint( player, state, config);

	// Add the tail tip to the hull points, if it's visible
	VectorCopy( state->tailPos, state->convexHull[j].pos_world);
	if (CG_WorldCoordToScreenCoordVec( state->convexHull[j].pos_world, state->convexHull[j].pos_screen)){
		state->convexHull[j].is_tail = qtrue;
		j++;
	}

	// Get the total number of possible vertices to account for in the hull
	state->convexHullCount = j;

	// Mark the root point
	CG_Aura_MarkRootPoint( state);
}


/*
=========================
CG_Aura_BuildConvexHull
=========================
  Calls all relevant functions to build up the aura's convex hull.
  Returns false if no hull can be made.
*/
static qboolean CG_Aura_BuildConvexHull( centity_t *player, auraState_t *state, auraConfig_t *config){

	// Retrieve hull points
	CG_Aura_GetHullPoints( player, state, config);

	// Arrange hull. Don't continue if there aren't enough points to form a hull.
	if(!CG_Aura_ArrangeConvexHull( state->convexHull, &state->convexHullCount)){
		return qfalse;
	}

	// Set hull's attributes
	CG_Aura_SetHullAttributes(state, cg.refdef.vieworg);

	// Hull building completed succesfully
	return qtrue;
}




// =================================
//
//    A U R A   R E N D E R I N G
//
// =================================

/*
==========================
CG_Aura_ConvexHullRender
==========================
*/
static const soarPath_t *auraGameObject;
static soarShape_t auraGameFrame;

static void CG_Aura_GameObjectQuad(qhandle_t material,polyVert_t *vertices) {
 polyVert_t quad[4];
 vec3_t delta,point;
 int i;
 for(i=0;i<4;i++){
  quad[i]=vertices[i];
  VectorSubtract(vertices[i].xyz,auraGameFrame.nose,delta);
  VectorSet(point,-DotProduct(delta,auraGameFrame.axis),
   DotProduct(delta,auraGameFrame.right),DotProduct(delta,auraGameFrame.up));
  point[1]*=auraGameObject->style.width/.26f;
  point[2]*=auraGameObject->style.width/.26f;
  SoarDomePoint(auraGameObject,&auraGameFrame,point);
  if(soarProfile->hasGroup||soarProfile->hasWarp)
   SoarGroupPoint(point,auraGameFrame.reach,auraGameFrame.radius);
  VectorMA(auraGameFrame.nose,-point[0],auraGameFrame.axis,quad[i].xyz);
  VectorMA(quad[i].xyz,point[1],auraGameFrame.right,quad[i].xyz);
  VectorMA(quad[i].xyz,point[2],auraGameFrame.up,quad[i].xyz);
  {
   float scale=soarRenderLeaving?1+.18f*(1-soarRenderOpacity):.86f+.14f*soarRenderOpacity;
   VectorSubtract(quad[i].xyz,soarRenderOrigin,delta);
   VectorMA(soarRenderOrigin,scale,delta,quad[i].xyz);
  }
  AM_WindPoint(quad[i].xyz);
  if(auraGameObject->useTint)
   AM_Color(&quad[i],auraGameObject->tint,quad[i].modulate[3]/255.0f,0);
  quad[i].modulate[3]=(byte)(AuraObjectFade(auraGameObject,soarRenderOpacity,quad[i].modulate[3]/255.0f)
   *255*auraGameObject->style.opacity);
 }
 /* The authored base uses the original spike art with a two-sided material. */
 trap_R_AddPolyToScene(soarSpikeMaterial,4,quad);
}

static void CG_Aura_GameObjects(centity_t *player,auraState_t *state,auraConfig_t *config){
 int i,j,count=0;
 float size,speed;
 if(!soarCustom||state->modulate<=.001f||!config->showAura)return;
 for(i=0;i<soarProfile->count;i++)if(soarProfile->strokes[i].kind==5)count++;
 if(!count||!CG_Aura_BuildConvexHull(player,state,config))return;
 size=SoarAuthoredSize(player,state,config);
 if(soarProfile->normal){
  VectorCopy(state->bodyAxis,auraGameFrame.axis);
  MakeNormalVectors(auraGameFrame.axis,auraGameFrame.right,auraGameFrame.up);
  auraGameFrame.radius=20*size*soarProfile->radius;
  auraGameFrame.reach=116*size*soarProfile->reach;
  VectorMA(state->origin,(70*soarProfile->reach+soarProfile->nose-46)*size,auraGameFrame.axis,auraGameFrame.nose);
 }else{
  speed=VectorNormalize2(player->currentState.pos.trDelta,auraGameFrame.axis);
  if(speed<10)AngleVectors(player->lerpAngles,auraGameFrame.axis,NULL,NULL);
  MakeNormalVectors(auraGameFrame.axis,auraGameFrame.right,auraGameFrame.up);
  /* Use the same orientation as the flight editor's exported model frame. */
  AngleVectors(player->lerpAngles,NULL,auraGameFrame.right,NULL);
  VectorMA(auraGameFrame.right,-DotProduct(auraGameFrame.right,auraGameFrame.axis),auraGameFrame.axis,auraGameFrame.right);
  if(VectorNormalize(auraGameFrame.right)<.1f)MakeNormalVectors(auraGameFrame.axis,auraGameFrame.right,auraGameFrame.up);
  else CrossProduct(auraGameFrame.right,auraGameFrame.axis,auraGameFrame.up);
  auraGameFrame.radius=SoarAuthoredFlightRadius(player,state->origin,auraGameFrame.axis,size,config)*1.30f*soarProfile->radius;
  auraGameFrame.reach=size*(124+Com_Clamp(0,1,speed/4400)*54)*soarProfile->reach;
  VectorMA(state->origin,soarProfile->nose*size,auraGameFrame.axis,auraGameFrame.nose);
 }
 for(i=0;i<soarProfile->count;i++){
  auraGameObject=&soarProfile->strokes[i];
  if(auraGameObject->kind!=5)continue;
  for(j=0;j<NR_AURASPIKES&&j<2304/count;j++)
   CG_LerpSpike(state,config,j,state->modulate,cg.refdef.vieworg,cg.time,
    cg_auraModern.integer!=0,CG_Aura_GameObjectQuad);
 }
}

static void CG_Aura_HullQuad(qhandle_t material, polyVert_t *vertices) {
	trap_R_AddPolyToScene(material, 4, vertices);
}

static void CG_Aura_ConvexHullRender( centity_t *player, auraState_t *state, auraConfig_t *config){
	int i;

	// Don't draw the aura if it isn't active and the modulation is zero
	if(!( state->isActive ||(state->modulate > 0.0f))){
		return;
	}

	// Don't draw the aura if configuration says we shouldn't.
	if(!config->showAura){
		return;
	}

	// Build the hull. Don't continue if it can't be built.
	if(!CG_Aura_BuildConvexHull( player, state, config)){
		return;
	}

	// Clear the poly buffer
	
	// For each spike add it to the poly buffer
	// FIXME: Uses old style direct adding with trap call until buffer system is built
	for(i = 0;i < ((cg_auraModern.integer&&player->currentState.clientNum!=cg.predictedPlayerState.clientNum
  &&(amCrowd>10||SoarCrowdDetail(player)||Distance(cg.refdef.vieworg,player->lerpOrigin)>650))?8:NR_AURASPIKES);i++){
		CG_LerpSpike(state, config, i, state->modulate, cg.refdef.vieworg, cg.time,
			cg_auraModern.integer != 0, CG_Aura_HullQuad);		
	}
}
// ===================================
//
//    A U R A   M A N A G E M E N T
//
// ===================================
/*==================
CG_Aura_AddTrail
==================*/
static void CG_Aura_AddTrail( centity_t *player, auraState_t *state, auraConfig_t *config){
	static qboolean lastPressureFront[MAX_CLIENTS];
	int client=player->currentState.clientNum;
	qboolean pressureFront=soarCustom&&soarProfile->pressureFront
		&& (player->currentState.playerBitFlags&usingSoar);
	qboolean modernReset=qfalse;
	// Don't draw a trail if the aura isn't active
	if(!state->isActive){
		return;
	}

	// Don't draw a trail if configuration says we shouldn't.
	if(!config->showTrail){
		return;
	}

	// Legacy uses boost only; modern styles also trail while the active aura moves.
	if(!(player->currentState.powerups &(1 << PW_BOOST))
		&& !(cg_auraModern.integer&&VectorLength(player->currentState.pos.trDelta)>80)){
		return;
	}

	// If we didn't draw the tail last frame, this is a new instantiation
	// of the entity and we will have to reset the tail positions.
	// NOTE: Give 1.5 second leeway for 'snapping' the tail
	//       incase we (almost) immediately restart boosting.
	if(cg_auraModern.integer)modernReset=AM_TrailReset(player);
	if(!player->lastTrailTime||player->lastTrailTime < (cg.time - cg.frametime - 1500)||modernReset||lastPressureFront[client]!=pressureFront){
		CG_ResetTrail( player->currentState.clientNum, player->lerpOrigin, 1000,
			config->trailWidth*(pressureFront?.36f:1), config->trailShader, config->trailColor);
	}
	
	CG_UpdateTrailHead( player->currentState.clientNum, player->lerpOrigin);

	lastPressureFront[client]=pressureFront;
	player->lastTrailTime = cg.time;
}


/*===================
CG_Aura_AddDebris
===================*/
static void CG_Aura_AddDebris( centity_t *player, auraState_t *state, auraConfig_t *config){
	qboolean boostAura;

	// Don't add aura effects if the aura isn't active.
	if(!state->isActive){
		state->auraParticlesActive = qfalse;
		return;
	}

	boostAura = (player->currentState.powerups & (1 << PW_BOOST)) ? qtrue : qfalse;

	// A tier can opt into its own aura particle system from tier.cfg. Spawn it
	// once when boost aura starts; auraLink keeps it tied to the aura lifetime.
	if(boostAura){
		if(config->hasAuraParticles && config->auraParticleSystem[0]){
			if(!state->auraParticlesActive){
				PSys_SpawnCachedSystem( config->auraParticleSystem, player->lerpOrigin, NULL, player, NULL, qtrue, qfalse);
			}
			state->auraParticlesActive = qtrue;
			CG_FrameHist_SetAura( player->currentState.number);
		} else {
			state->auraParticlesActive = qfalse;
		}
		return;
	}

	state->auraParticlesActive = qfalse;

	// Preserve the stock charge-aura debris behavior for tiers that enable it.
	if(config->generatesDebris){
		if(!CG_FrameHist_HadAura( player->currentState.number)){
			PSys_SpawnCachedSystem( "AuraDebris", player->lerpOrigin, NULL, player, NULL, qtrue, qfalse);
		}
		CG_FrameHist_SetAura( player->currentState.number);
	}
}


/*===================
CG_Aura_AddSounds
===================*/
static void CG_Aura_AddSounds(centity_t *player,auraState_t *state,auraConfig_t *config){
	sfxHandle_t loop;
	qboolean soaring=(player->currentState.playerBitFlags&usingSoar)!=0;
	if(!state->isActive)return;
	if(!soaring && CG_TierQuickActive(player) && !(player->currentState.eFlags&EF_AURA) && !config->auraAlways)return;
	if(soaring || (player->currentState.powerups&(1<<PW_BOOST))){
		loop=config->boostLoopSound;
		if(!loop && soaring)loop=cgs.media.soarAuraLoop;
	} else loop=config->chargeLoopSound;
	if(loop)trap_S_AddLoopingSound(player->currentState.number,player->lerpOrigin,vec3_origin,loop);
}


/*===================
CG_Aura_AddDLight
===================*/
static void CG_Aura_AddDLight( centity_t *player, auraState_t *state, auraConfig_t *config){
 vec3_t lightPos, color;
 float radius;
 int k;
 if(state->isActive || state->lightAmt > config->lightMin){
  VectorAdd(player->lerpOrigin,cg.refdef.viewaxis[0],lightPos);
  radius=state->lightAmt;
  VectorCopy(config->lightColor,color);
  if(cg_auraModern.integer){
   /* The modern white flame must not inherit a large yellow ground wash.
    * Keep tier-specific hue and dimming while containing its spill. */
   radius*=.48f;
   for(k=0;k<3;k++)color[k]=.65f*(config->auraColor[k]*.95f+config->lightColor[k]*.05f);
  }
  trap_R_AddLightToScene(lightPos,radius,color[0]*state->modulate,
   color[1]*state->modulate,color[2]*state->modulate);
 }
}


/*==================
CG_Aura_DimLight
==================*/
static void CG_Aura_DimLight( centity_t *player, auraState_t *state, auraConfig_t *config){

	if(state->isActive){

		if (state->lightAmt < config->lightMax){

			state->lightAmt += config->lightGrowthRate *(cg.frametime / 25.0f);
			if(state->lightAmt > config->lightMax){
				state->lightAmt = config->lightMax;
			}

			state->lightDev = state->lightAmt / 10;
		}

	} else{

		if (state->lightAmt > config->lightMin){
			state->lightAmt -= config->lightGrowthRate *(cg.frametime / 50.0f);
			if(state->lightAmt < config->lightMin){
				state->lightAmt = config->lightMin;
			}
		}
	}

	state->modulate = config->lightMax>config->lightMin
  ? (float)(state->lightAmt - config->lightMin) / (float)(config->lightMax - config->lightMin)
  : (state->isActive?1:0);
	if(state->modulate < 0   ) state->modulate = 0;
	if(state->modulate > 1.0f) state->modulate = 1.0f;
}


static void CG_AuraLegacyQuad(qhandle_t material,polyVert_t *v){
 int k;
 if(!SoarMobile()){AM_Quad(material,v);return;}
 if(amPolys>=AM_BUDGET)return;
 if(amWindActive)for(k=0;k<4;k++)AM_WindPoint(v[k].xyz);
 SoarAddQuad(material,v);
 amPolys++;
}

/* Optional inherited layers remain independent of the authored silhouette. */
static void CG_AuraLegacyLayers(centity_t *player,auraState_t *state,auraConfig_t *config){
 int mask=soarProfile->legacyMask;
 float size;
 static qhandle_t material;
 if(!config->showAura||(SoarMobile()&&!(mask&~AURA_LAYER_TRAIL)))return;
 size=SoarAuthoredSize(player,state,config);
 if(!material)material=trap_R_RegisterShader("ascendant/auraNormalBandsV12");
 if(mask&AURA_LAYER_GROUPS){
  static qhandle_t groups[3];int i;
  if(!groups[0])for(i=0;i<3;i++)groups[i]=trap_R_RegisterShader(va("ascendant/auraGroupedCurrentV16_%d",i));
  AN_GroupedCurrentsRender(groups,state->origin,state->bodyAxis,cg.refdef.vieworg,config->auraColor,
   size,state->modulate,cg.time,player->currentState.clientNum,cg_particlesQuality.integer<=0?3:8,CG_AuraLegacyQuad);
 }
 if(mask&(AURA_LAYER_BARS|AURA_LAYER_FLOW))
  AN_Render(material,state->origin,state->bodyAxis,cg.refdef.vieworg,config->auraColor,
   size,0,state->modulate,cg.time,player->currentState.clientNum,
   mask&AURA_LAYER_BARS?6:0,SoarMobile()&&cg_mobileAura.integer<2?2:4,qfalse,
   (mask&AURA_LAYER_FLOW)!=0,qfalse,(anBandEdit_t)0,CG_AuraLegacyQuad);
 SoarFlushQuads();

 if(mask&AURA_LAYER_FLAMES)CG_AuraModernRender(player,state,config);
 if(mask&AURA_LAYER_SPIKES)CG_Aura_ConvexHullRender(player,state,config);
}

/*========================
CG_AddAuraToScene
========================*/
void CG_AddAuraToScene( centity_t *player){
	auraConfig_t preview;
	qboolean flying;
	int				clientNum, tier;
	auraState_t		*state;
	auraConfig_t	*config;

 if(soarStudioPreview==3)return;
 AM_BeginFrame();
	// Get the aura system corresponding to the player
	clientNum = player->currentState.clientNum;
	if(clientNum < 0 || clientNum >= MAX_CLIENTS){
		CG_Error( "Bad clientNum on player entity");
		return;
	}
	state = &auraStates[ clientNum ];
	tier = cgs.clientinfo[clientNum].tierCurrent;
	config = &(state->configurations[tier]);
	flying=(player->currentState.playerBitFlags&usingSoar)!=0;
 SoarBlendUpdate(clientNum,state->isActive,flying);
 /* An inactive modern aura has no sounds, particles, light or geometry
  * left after its two fades. Avoid looking up its profile and body tags. */
 if(cg_auraModern.integer && !soarStudioPreview && !state->isActive &&
    soarBlend[clientNum].flight<=.001f && soarBlend[clientNum].normal<=.001f &&
    state->lightAmt<=config->lightMin) {
  state->modulate=0;
  state->auraParticlesActive=qfalse;
  soarFlow[clientNum].count=0;
  VectorCopy(player->lerpOrigin,state->origin);
  return;
 }
 if(soarStudioPreview || cg_auraModern.integer)SoarRefreshProfile(flying,clientNum,CG_PlayerModelTier(player)+1);
 else soarCustom=qfalse;
	if(soarBlend[clientNum].flight<=.001f)soarFlow[clientNum].count=0;
	if(soarStudioPreview || soarCustom){
		preview=*config;
		if(soarCustom&&soarProfile->hasColor){
			VectorCopy(soarProfile->color,preview.auraColor);
			VectorCopy(soarProfile->color,preview.trailColor);
		}
		if(!soarStudioPreview||soarCustom)preview.auraStyle=0;
  if(soarCustom)preview.showTrail=config->showTrail&&(soarProfile->legacyMask&AURA_LAYER_TRAIL);
		if(soarStudioPreview)preview.showAura=qtrue;
		config=&preview;
	}
	
	
	// Update origin
	VectorCopy( player->lerpOrigin, state->origin);
 /* Apply the existing 2600-unit aura drawing range before generating
  * hulls, authored emitters and skeletal tag transforms for small fighters.
  * Sound attenuation and trail history still use the real player position. */
 if(cg_auraModern.integer && !soarStudioPreview && CG_SecondaryFighter(clientNum) &&
    DistanceSquared(cg.refdef.vieworg,state->origin)>2600.0f*2600.0f) {
  CG_Aura_DimLight(player,state,config);
  CG_Aura_AddSounds(player,state,config);
  CG_Aura_AddTrail(player,state,config);
  state->auraParticlesActive=qfalse;
  return;
 }
 AM_BodyAxis(player,state->bodyAxis);
 AM_SoarBodyEnvelope(player,state);

	// Calculate modulation for dimming
	CG_Aura_DimLight( player, state, config);
	if(cg_auraModern.integer&&config->lightMax<=config->lightMin)
		state->modulate=state->isActive?1:0;
 if(cg_auraModern.integer){
  float n=soarBlend[clientNum].normal,f=soarBlend[clientNum].flight;
  state->modulate=n>f?n:f;
 }

	// Add aura effects
	CG_Aura_AddSounds( player, state, config);
	CG_Aura_AddTrail( player, state, config);
	CG_Aura_AddDebris( player, state, config);
	CG_Aura_AddDLight( player, state, config);

	// Render the aura
 if(cg_auraModern.integer){
  int pass,limit=0,actorLimit=-1;
  float savedModulate=state->modulate;
  for(pass=0;pass<2;pass++){
   vec3_t savedAxis;
   auraConfig_t renderConfig;
   float weight=pass?soarBlend[clientNum].flight:soarBlend[clientNum].normal;
   if(soarStudioPreview)weight=(pass==flying)?1:0;
   if(weight<=.001f)continue;
   if(actorLimit<0)actorLimit=SoarActorLimit(clientNum);
   limit=(pass||soarStudioPreview)?actorLimit:SoarNormalLimit(actorLimit,weight,soarBlend[clientNum].flight);
   SoarRefreshProfile(pass!=0,clientNum,CG_PlayerModelTier(player)+1);
   renderConfig=*config;
   /* Idle and SOAR can each supply their own color during a crossfade. */
   VectorCopy(AuraProfileColor(soarCustom?soarProfile:NULL,state->configurations[tier].auraColor),
    renderConfig.auraColor);
   VectorCopy(state->bodyAxis,savedAxis);
   amWindActive=soarCustom&&soarProfile->normal;
   if(amWindActive)VectorSet(state->bodyAxis,0,0,1);
   AM_WindUpdate(player,state,config);
   state->modulate=weight*weight*(3-2*weight);
   soarRenderOpacity=state->modulate;
   VectorCopy(state->origin,soarRenderOrigin);
   soarRenderLeaving=!state->isActive||(pass!=flying);
   CG_Aura_GameObjects(player,state,&renderConfig);
   if((pass&&(!soarCustom||!soarProfile->normal))||(soarCustom&&!soarProfile->normal)){
    SoarAura(player,state,&renderConfig,pass!=0,limit);
   }else if((soarCustom&&soarProfile->normal)||soarStudioPreview){
    int i;
    SoarNormalExtra(player,state,&renderConfig,pass!=0,limit);
    for(i=0;soarCustom&&i<soarProfile->count;i++)if(!soarProfile->strokes[i].count&&soarProfile->strokes[i].kind!=AURA_OBJECT_OUTLINE){
     CG_AuraNormalRender(player,state,&renderConfig);break;
    }
   }else{
    CG_AuraEnhancedLayersRender(player,state,&renderConfig);
    if((clientNum!=cg.predictedPlayerState.clientNum||cg.renderingThirdPerson)
     &&Distance(cg.refdef.vieworg,player->lerpOrigin)<=2600)
     CG_Aura_ConvexHullRender(player,state,&renderConfig);
   }
   if(soarCustom)CG_AuraLegacyLayers(player,state,&renderConfig);
   VectorCopy(savedAxis,state->bodyAxis);amWindActive=qfalse;
  }
  soarRenderOpacity=1;soarRenderLeaving=qfalse;
  state->modulate=savedModulate;
  SoarRefreshProfile(flying,clientNum,CG_PlayerModelTier(player)+1);
 }
	else CG_Aura_ConvexHullRender( player, state, config);
}


/* Draw the actual tier profile around the pod without changing the fighter pose. */
void CG_PodAura(centity_t *player,centity_t *pod,vec3_t anchor,int tier){
 static centity_t proxy;
 static int lastPodTrail[MAX_CLIENTS];
 static auraState_t shell;
 auraConfig_t cfg;
 int id=player->currentState.clientNum;
 float speed=VectorLength(pod->currentState.pos.trDelta);
 qboolean active=speed>10;
 SoarBlendUpdate(id,active,qtrue);
 if(soarBlend[id].flight<=.001f || DistanceSquared(cg.refdef.vieworg,anchor)>2600*2600 ||
    (id==cg.predictedPlayerState.clientNum&&!cg.renderingThirdPerson)){
  soarFlow[id].count=0;
  return;
 }
 AM_BeginFrame();
 SoarRefreshProfile(qtrue,id,tier+1);
 proxy.currentState=player->currentState;
 proxy.currentState.playerBitFlags|=usingSoar;
 VectorCopy(pod->currentState.pos.trDelta,proxy.currentState.pos.trDelta);
 VectorCopy(anchor,proxy.lerpOrigin);
 VectorCopy(pod->lerpAngles,proxy.lerpAngles);
 VectorCopy(anchor,shell.origin);
 if(speed>10)VectorNormalize2(proxy.currentState.pos.trDelta,shell.bodyAxis);
 else AngleVectors(pod->lerpAngles,shell.bodyAxis,NULL,NULL);
 shell.isActive=active;
 shell.modulate=soarBlend[id].flight;
 cfg=auraStates[id].configurations[tier];
 VectorCopy(AuraProfileColor(soarCustom?soarProfile:NULL,auraStates[id].configurations[tier].auraColor),cfg.auraColor);
 cfg.showAura=qtrue;
 soarRenderOpacity=shell.modulate;
 soarRenderLeaving=!active;
 VectorCopy(anchor,soarRenderOrigin);
 amWindActive=qfalse;
 if(soarCustom){
  cfg.showTrail=cfg.showTrail&&(soarProfile->legacyMask&AURA_LAYER_TRAIL);
  if(soarProfile->hasColor)VectorCopy(soarProfile->color,cfg.trailColor);
 }
 proxy.lastTrailTime=lastPodTrail[id];
 CG_Aura_AddTrail(&proxy,&shell,&cfg);
 lastPodTrail[id]=proxy.lastTrailTime;
 soarPodPass=qtrue;
 if(soarCustom&&soarProfile->normal)SoarNormalExtra(&proxy,&shell,&cfg,qtrue,SoarActorLimit(id));
 else SoarAura(&proxy,&shell,&cfg,qtrue,SoarActorLimit(id));
 soarPodPass=qfalse;
 soarRenderOpacity=1;
 soarRenderLeaving=qfalse;
}

/*==============
CG_AuraStart
==============*/
void CG_AuraStart( centity_t *player){
	int				clientNum, tier;
	auraState_t		*state;
	auraConfig_t	*config;

	vec3_t			groundPoint;
	trace_t			trace;

 AM_BeginFrame();
	// Get the aura system corresponding to the player
	clientNum = player->currentState.clientNum;
	if(clientNum < 0 || clientNum >= MAX_CLIENTS){
		CG_Error( "Bad clientNum on player entity");
		return;
	}
	state = &auraStates[ clientNum ];
	tier = cgs.clientinfo[clientNum].tierCurrent;
	config = &(state->configurations[tier]);	
	

	// If the aura is already active, don't continue activating it again.
	if(state->isActive){
		return;
	}

	// Initialize the system
	state->isActive = qtrue;
	state->lightAmt = config->lightMin;

	/* The selector has its own low dust at the feet. Skip the large aura
	 * startup burst and camera shake so the preview stays readable. */
	if (CG_IsTierChargePose(&player->currentState) || CG_TierQuickActive(player)) return;

	// create a small camerashake
	CG_AddEarthquake( player->lerpOrigin, 1000, 1, 0, 1, 200);

	// We don't want smoke jets if this is a boost aura instead of a charge aura.
	if(!(player->currentState.powerups &(1 << PW_BOOST))){
		// Check if we're on, or near ground level
		VectorCopy( player->lerpOrigin, groundPoint);
		groundPoint[2] -= 48;
		CG_Trace( &trace, player->lerpOrigin, NULL, NULL, groundPoint, player->currentState.number, CONTENTS_SOLID);
		if(trace.allsolid || trace.startsolid){
			trace.fraction = 1.0f;
		}
		if(trace.fraction < 1.0f){
			vec3_t tempAxis[3];

			// Place the explosion just a bit off the surface
			VectorNormalize2(trace.plane.normal, groundPoint);
			VectorMA( trace.endpos, 5, groundPoint, groundPoint);

			VectorNormalize2( trace.plane.normal, tempAxis[0]);
			MakeNormalVectors( tempAxis[0], tempAxis[1], tempAxis[2]);
			PSys_SpawnCachedSystem( "AuraSmokeBurst", groundPoint, tempAxis, NULL, NULL, qfalse, qfalse);
		}
	}
}


/*============
CG_AuraEnd
============*/
void CG_AuraEnd( centity_t *player){
	int			clientNum;
	auraState_t	*state;

	clientNum = player->currentState.clientNum;
	if(clientNum < 0 || clientNum >= MAX_CLIENTS){
		CG_Error( "Bad clientNum on player entity");
	}

	state = &auraStates[ clientNum ];

	// If the aura is already deactivated, don't continue deactivating it again.
	if(!state->isActive){
		return;
	}

	state->isActive = qfalse;
}


/*=======================
CG_RegisterClientAura
=======================*/
#define MAX_AURA_FILELEN 32000
void parseAura(char *path,auraConfig_t *aura);
void CG_RegisterClientAura(int clientNum,clientInfo_t *ci){
	int	i;
	char filename[MAX_QPATH * 2];
	ascUniform_t uniform;
	Asc_ResolveUniform(&uniform,ci->modelName,ci->skinName);
	memset(&amHistory[clientNum],0,sizeof(amHistory[clientNum]));
	memset(&amTrailHistory[clientNum],0,sizeof(amTrailHistory[clientNum]));
	memset(&(auraStates[clientNum]), 0, sizeof(auraState_t));
	for(i = 0;i < 8;i++){ 
		ci->auraConfig[i] = &(auraStates[clientNum].configurations[i]);
		memset(ci->auraConfig[i],0,sizeof(auraConfig_t));
		Com_sprintf(filename,sizeof(filename),"players/tierDefault.cfg",ci->modelName,i+1);
		parseAura(filename,ci->auraConfig[i]);
		Com_sprintf(filename,sizeof(filename),"players/%s/tier%i/tier.cfg",uniform.character,i+1);
		parseAura(filename,ci->auraConfig[i]);
		if(Asc_UniformTierFile(&uniform,i+1,"tier.cfg",filename))
			parseAura(filename,ci->auraConfig[i]);
	}
}
void parseAura(char *path,auraConfig_t *aura){
	fileHandle_t auraCFG;
	int i;
	char *token,*parse;
	int fileLength;
	char fileContents[32000];
	if(trap_FS_FOpenFile(path,0,FS_READ)>0){
		fileLength = trap_FS_FOpenFile(path,&auraCFG,FS_READ);
		if(fileLength<=0 || fileLength>=sizeof(fileContents)) {
			if(auraCFG)trap_FS_FCloseFile(auraCFG);
			return;
		}
		trap_FS_Read(fileContents,fileLength,auraCFG);
		fileContents[fileLength] = 0;
		trap_FS_FCloseFile(auraCFG);
		parse = fileContents;
		while(1){
			token = COM_Parse(&parse);
			if(!token[0]){break;}
			else if(!Q_stricmp(token,"auraExists")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				aura->showAura = strlen(token) == 4 ? qtrue : qfalse;
			}
			else if(!Q_stricmp(token,"auraAlways")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				aura->auraAlways = strlen(token) == 4 ? qtrue : qfalse;
			}
			else if(!Q_stricmp(token,"hasAuraLight")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				aura->showLight = strlen(token) == 4 ? qtrue : qfalse;
			}
			else if(!Q_stricmp(token,"hasAuraTrail")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				aura->showTrail = strlen(token) == 4 ? qtrue : qfalse;
			}
			else if(!Q_stricmp(token,"hasAuraDebris")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				aura->generatesDebris = strlen(token) == 4 ? qtrue : qfalse;
			}
			else if(!Q_stricmp(token,"hasAuraParticles")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				aura->hasAuraParticles = strlen(token) == 4 ? qtrue : qfalse;
			}
			else if(!Q_stricmp(token,"auraParticleSystem")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				Q_strncpyz(aura->auraParticleSystem, token, sizeof(aura->auraParticleSystem));
			}
			else if(!Q_stricmp( token, "auraTagCount")){
				for(i = 0;i < 3;i++){
					token = COM_Parse(&parse);
					if(!token[0]){break;}
					aura->numTags[i] = atoi( token);
				}
			}
            else if(!Q_stricmp(token,"auraStyle")){
                token=COM_Parse(&parse);if(!token[0])break;
                aura->auraStyle=AM_ParseStyle(token);
            }
			else if(!Q_stricmp( token, "auraShader")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				aura->auraShader = trap_R_RegisterShader(token);
			}
			else if(!Q_stricmp( token, "auraTrailShader")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				aura->trailShader = trap_R_RegisterShader(token);
			}
			else if(!Q_stricmp( token, "auraTrailWidth")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				aura->trailWidth = atoi(token);
			}
			else if(!Q_stricmp( token, "auraChargeLoop")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				aura->chargeLoopSound = trap_S_RegisterSound(token,qfalse);
			}
			else if(!Q_stricmp( token, "auraChargeStart")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				aura->chargeStartSound = trap_S_RegisterSound(token,qfalse);
			}
			else if(!Q_stricmp( token, "auraBoostLoop")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				aura->boostLoopSound = trap_S_RegisterSound(token,qfalse);
			}
			else if(!Q_stricmp( token, "auraBoostStart")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				aura->boostStartSound = trap_S_RegisterSound(token,qfalse);
			}
			else if (!Q_stricmp( token, "auraColor")){
				for(i = 0;i < 3;i++){
					token = COM_Parse(&parse);
					if(!token[0]){break;}
					aura->auraColor[i] = atof( token);
					if(aura->auraColor[i] < 0) aura->auraColor[i] = 0;
					if(aura->auraColor[i] > 1) aura->auraColor[i] = 1;
				}
			}
			else if(!Q_stricmp( token, "auraLightColor")){
				for(i = 0;i < 3;i++){
					token = COM_Parse(&parse);
					if(!token[0]){break;}
					aura->lightColor[i] = atof( token);
					if(aura->lightColor[i] < 0) aura->lightColor[i] = 0;
					if(aura->lightColor[i] > 1) aura->lightColor[i] = 1;
				}
			}
			else if(!Q_stricmp( token, "auraTrailColor")){
				for(i = 0;i < 3;i++){
					token = COM_Parse(&parse);
					if(!token[0]){break;}
					aura->trailColor[i] = atof( token);
					if(aura->trailColor[i] < 0) aura->trailColor[i] = 0;
					if(aura->trailColor[i] > 1) aura->trailColor[i] = 1;
				}
			}
			else if(!Q_stricmp( token, "auraScale")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				aura->auraScale = atof(token);
			}
			else if(!Q_stricmp( token, "auraLength")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				aura->tailLength = atoi(token);
			}
			else if(!Q_stricmp( token, "auraLightMin")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				aura->lightMin = atoi(token);
			}
			else if(!Q_stricmp( token, "auraLightMax")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				aura->lightMax = atoi(token);
			}
			else if(!Q_stricmp( token, "auraLightGrowthRate")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				aura->lightGrowthRate = atoi(token);
			}
			else if(!Q_stricmp(token,"showLightning")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				aura->showLightning = strlen(token) == 4 ? qtrue : qfalse;
			}
			else if(!Q_stricmp(token,"lightningShader")){
				token = COM_Parse(&parse);
				if(!token[0]){break;}
				aura->lightningShader = trap_R_RegisterShaderNoMip(token);
			}
		}
	}
}
void CG_CopyClientAura( int from, int to){
	memcpy(&auraStates[to], &auraStates[from], sizeof(auraState_t));
}
