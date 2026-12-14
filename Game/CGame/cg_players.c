/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Quake III Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
//
// cg_players.c -- handle the media and animation for player entities
#include "cg_local.h"
#include "../ascendant_uniforms.h"
#include "../ascendant_tier_skills.h"

static ascTierSkills_t tierSkills[MAX_CLIENTS];
void CG_SelectTierSkills(int n,int tier) {
 char path[ASC_UNIFORM_PATH];
 if (n<0 || n>=MAX_CLIENTS || !cgs.clientinfo[n].infoValid ||
     !Asc_SelectTierSkills(&tierSkills[n],tier,"grfx",path)) return;
 CG_ClearTierWeaponGraphics(n);
 if (!CG_weapGfx_Parse(path,n)) {
  Com_sprintf(path,sizeof(path),"%s/default.grfx",tierSkills[n].directory);
  CG_weapGfx_Parse(path,n);
 }
}

int CG_PlayerModelTier(const centity_t *cent) {
 int tier=cent->currentState.tier;
 return cent->currentState.number==cent->currentState.clientNum && tier>=0 && tier<8 ? tier : 0;
}


char	*cg_customSoundNames[MAX_CUSTOM_SOUNDS] = {
	"death",
	"jump",
	"highjump",
	"ballFlip",
	"pain",
	"falling",
	"gasp",
	"drown",
	"fall",
	"fallSoft",
	"fallHard",
	"taunt",
	"idleBanter",
	"idleWinningBanter",
	"idleLosingBanter",
	"struggleBanter",
};

// HACK: We have to copy the entire playerEntity_t information
//       because otherwise Q3 finds that all previously set information
//       regarding frames and refEntities are nulled out on certain occassions.
//       WTF is up with this stupid bug anyway?! Same thing happened when adding
//       certain fields to centity_t...
// Attachment queries index this cache by client number, including queries for corpses.
static playerEntity_t playerInfoDuplicate[MAX_CLIENTS];
static void CG_CacheAttachmentRef(refExtEntity_t *dst,const refExtEntity_t *src) {
	if (src->renderfx & RF_SKEL) {
		memcpy(dst,src,sizeof(*dst));
	} else {
		memcpy(dst,src,sizeof(refEntity_t));
		dst->skel.numBones=0;
	}
}
static void CG_CachePlayerPose(const centity_t *cent) {
	int client=cent->currentState.clientNum;
	playerEntity_t *dst;
	if (cent->currentState.number!=client) return;
	dst=&playerInfoDuplicate[client];
	dst->legs=cent->pe.legs; dst->torso=cent->pe.torso; dst->head=cent->pe.head;
	CG_CacheAttachmentRef(&dst->headRef,&cent->pe.headRef);
	CG_CacheAttachmentRef(&dst->torsoRef,&cent->pe.torsoRef);
	CG_CacheAttachmentRef(&dst->legsRef,&cent->pe.legsRef);
}
/*================
CG_CustomSound
================*/
sfxHandle_t	CG_CustomSound( int clientNum, const char *soundName ) {
	clientInfo_t *ci;
	int	i;
	int nextIndex;
	nextIndex = (fabs(crandom()) * 8)+1;
	if(nextIndex > 9){nextIndex = 9;}
	if(nextIndex < 1){nextIndex = 1;}
	if(clientNum < 0 || clientNum >= MAX_CLIENTS){clientNum = 0;}
	ci = &cgs.clientinfo[clientNum];
	if(!ci->infoValid){return cgs.media.nullSound;}
	for(i = 0 ; i < MAX_CUSTOM_SOUNDS; i++){
		if(!strcmp(soundName,cg_customSoundNames[i]) && ci->sounds[ci->tierCurrent][(i*9)+nextIndex]){
			return ci->sounds[ci->tierCurrent][(i*9)+nextIndex];
		}
	}
	CG_Printf(CG_LocalizedText("Client %i [%s] could not find sound : %s%i\n"),clientNum,ci->name,soundName,nextIndex);
	return cgs.media.nullSound;
}
/*=============================================================================
CLIENT INFO
=============================================================================*/

/*======================
CG_ParseAnimationFile

Read a configuration file containing animation counts and rates
players/visor/animation.cfg, etc
======================*/
// static qboolean CG_ParseAnimationFile( const char *filename, clientInfo_t *ci ) {
// FIXME: Needs to lose static to use it in cg_tiers.c
qboolean CG_ParseAnimationFile( const char *filename, clientInfo_t *ci ) {
	char		*text_p, *prev;
	int			len;
	int			i;
	char		*token;
	float		fps;
	int			skip;
	char		text[32000];
	fileHandle_t	f;
	animation_t *animations;
	qboolean doneMeshType;
	animations = ci->animations;
	// load the file
	len = trap_FS_FOpenFile( filename, &f, FS_READ );
	if ( len <= 0 ) {
		return qfalse;
	}
	if ( len >= sizeof( text ) - 1 ) {
		CG_Printf( CG_LocalizedText("File %s too long\n"), filename );
		trap_FS_FCloseFile( f );
		return qfalse;
	}
	trap_FS_Read( text, len, f );
	text[len] = 0;
	trap_FS_FCloseFile( f );
	// parse the text
	text_p = text;
	skip = 0;	// quiet the compiler warning
	ci->footsteps = FOOTSTEP_NORMAL;
	VectorClear( ci->headOffset );
	ci->gender = GENDER_MALE;
	ci->fixedlegs = qfalse;
	ci->fixedtorso = qfalse;
	ci->overrideHead = qfalse;
	// Alex Adding For MD4 Handling
	ci->usingMD4 = qfalse;
	doneMeshType = qfalse;
	//Alex End Adding 
	// read optional parameters
	while ( 1 ) {
		prev = text_p;	// so we can unget
		token = COM_Parse( &text_p );
		if ( !*token ) {
			break;
		}
		//Alex Adding For MD4 Handling...
		if(!Q_stricmp( token, "mesh_type") && doneMeshType != qtrue){
			token = COM_Parse( &text_p );
			//Com_Printf("Parsing MeshType: %s\n", token);
			if( !Q_stricmp( token, "md4" ) || !Q_stricmp( token, "skeletalanimation")){
				doneMeshType = qtrue;
				ci->usingMD4 = qtrue;
				//Com_Printf("Setting ci->usingMD4 = %i\n", ci->usingMD4);
				continue;
			}
			else if( !Q_stricmp( token, "md3") || !Q_stricmp( token, "vertexanimation"))
			{
				doneMeshType = qtrue;
				ci->usingMD4 = qfalse;
				//Com_Printf("Setting ci->usingMD4 = %i\n", ci->usingMD4);
				continue;
			}
			else{
				doneMeshType = qtrue;
				ci->usingMD4 = qfalse;
				Com_Printf( "Bad MESH_TYPE param in %s: %s\n", filename, token );
				continue;
			}
		}
		//Alex end adding
		if ( !Q_stricmp( token, "footsteps" ) ) {
			token = COM_Parse( &text_p );
			if ( !*token ) {
				break;
			}
			if ( !Q_stricmp( token, "default" ) || !Q_stricmp( token, "normal" ) ) {
				ci->footsteps = FOOTSTEP_NORMAL;
			} else if ( !Q_stricmp( token, "boot" ) ) {
				ci->footsteps = FOOTSTEP_BOOT;
			} else if ( !Q_stricmp( token, "flesh" ) ) {
				ci->footsteps = FOOTSTEP_FLESH;
			} else if ( !Q_stricmp( token, "mech" ) ) {
				ci->footsteps = FOOTSTEP_MECH;
			} else if ( !Q_stricmp( token, "energy" ) ) {
				ci->footsteps = FOOTSTEP_ENERGY;
			} else {
				CG_Printf( CG_LocalizedText("Bad footsteps parm in %s: %s\n"), filename, token );
			}
			continue;
		} else if ( !Q_stricmp( token, "headoffset" ) ) {
			for ( i = 0 ; i < 3 ; i++ ) {
				token = COM_Parse( &text_p );
				if ( !*token ) {
					break;
				}
				ci->headOffset[i] = atof( token );
			}
			continue;
		} else if ( !Q_stricmp( token, "sex" ) ) {
			token = COM_Parse( &text_p );
			if ( !*token ) {
				break;
			}
			if ( token[0] == 'f' || token[0] == 'F' ) {
				ci->gender = GENDER_FEMALE;
			} else if ( token[0] == 'n' || token[0] == 'N' ) {
				ci->gender = GENDER_NEUTER;
			} else {
				ci->gender = GENDER_MALE;
			}
			continue;
		} else if ( !Q_stricmp( token, "fixedlegs" ) ) {
			ci->fixedlegs = qtrue;
			continue;
		} else if ( !Q_stricmp( token, "fixedtorso" ) ) {
			ci->fixedtorso = qtrue;
			continue;
		} else if ( !Q_stricmp( token, "overrideHead" ) ) {
			ci->overrideHead = qtrue;
			continue;
		}
		// if it is a number, start parsing animations
		if ( token[0] >= '0' && token[0] <= '9' ) {
			text_p = prev;	// unget the token
			break;
		}
		Com_Printf( "unknown token '%s' in %s\n", token, filename );
	}
	if(doneMeshType!=qtrue) ci->usingMD4 = qfalse;
	// read information for each frame
	for ( i = 0 ; i < MAX_ANIMATIONS ; i++ ) {
		token = COM_Parse( &text_p );
		if ( !*token ) {

// ADDING FOR ZEQ2
	// until we include optional extra taunts, this block will remain turned off.
/*			if( i >= ANIM_GETFLAG && i <= ANIM_NEGATIVE ) {
				animations[i].firstFrame = animations[ANIM_GESTURE].firstFrame;
				animations[i].frameLerp = animations[ANIM_GESTURE].frameLerp;
				animations[i].initialLerp = animations[ANIM_GESTURE].initialLerp;
				animations[i].loopFrames = animations[ANIM_GESTURE].loopFrames;
				animations[i].numFrames = animations[ANIM_GESTURE].numFrames;
				animations[i].reversed = qfalse;
				animations[i].flipflop = qfalse;
				continue;
			}
*/			
// END ADDING

			break;
		}
		animations[i].firstFrame = atoi( token );


// ADDING FOR ZEQ2

// Don't do this as it is a retarded fix for an error in the ORIGINAL animation.cfg files,
// which ZEQ2 won't have in its animation.cfg files.

/*		// leg only frames are adjusted to not count the upper body only frames
		if ( i == ANIM_WALKCR ) {
			skip = animations[ANIM_WALKCR].firstFrame - animations[ANIM_GESTURE].firstFrame;
		}
		if ( i >= ANIM_WALKCR && i<ANIM_GETFLAG) {
			animations[i].firstFrame -= skip;
		}
*/
// END ADDING

		token = COM_Parse( &text_p );
		if(!*token){break;}
		animations[i].numFrames = atoi( token );
		animations[i].reversed = qfalse;
		animations[i].flipflop = qfalse;
		// if numFrames is negative the animation is reversed
		if (animations[i].numFrames < 0) {
			animations[i].numFrames = -animations[i].numFrames;
			animations[i].reversed = qtrue;
		}
		token = COM_Parse( &text_p );
		if ( !*token ) {
			break;
		}
		animations[i].loopFrames = atoi( token );
		token = COM_Parse( &text_p );
		if ( !*token ) {
			break;
		}
		fps = atof( token );
		if ( fps == 0 ) {
			fps = 1;
		}
		animations[i].frameLerp = 1000 / fps;
		animations[i].initialLerp = 1000 / fps;
		// ADDING FOR ZEQ2
		// Read the continuous flag for ki attack animations
		if ( i >= ANIM_KI_ATTACK1_FIRE &&
			 i <= ANIM_KI_ATTACK6_ALT_FIRE &&
			 (i - ANIM_KI_ATTACK1_FIRE) % 2 == 0 ) {
			token = COM_Parse( &text_p );
			if ( !*token ) {
				break;
			}
			animations[i].continuous = atoi( token );
		}
	}

	/* The original ZEQ2 animation set is still mandatory. */
	if ( i < ANIM_BATTLE_READY_HOVER ) {
		Com_Printf( "Error parsing animation file: %s\n", filename );
		return qfalse;
	}

	/*
	 * Ascendant states are optional.  Legacy characters inherit equivalent
	 * stock animations, while newer characters can append entries 94..100.
	 */
	if ( i <= ANIM_BATTLE_READY_HOVER ) {
		memcpy( &animations[ANIM_BATTLE_READY_HOVER], &animations[ANIM_FLY_IDLE], sizeof( animation_t ) );
	}
	if ( i <= ANIM_BATTLE_READY_IDLE ) {
		memcpy( &animations[ANIM_BATTLE_READY_IDLE], &animations[ANIM_IDLE_LOCKED], sizeof( animation_t ) );
	}
	if ( i <= ANIM_FATIGUE_LOW ) {
		memcpy( &animations[ANIM_FATIGUE_LOW], &animations[ANIM_IDLE_LOCKED], sizeof( animation_t ) );
	}
	if ( i <= ANIM_FATIGUE_MEDIUM ) {
		memcpy( &animations[ANIM_FATIGUE_MEDIUM], &animations[ANIM_IDLE_LOCKED], sizeof( animation_t ) );
	}
	if ( i <= ANIM_FATIGUE_HIGH ) {
		memcpy( &animations[ANIM_FATIGUE_HIGH], &animations[ANIM_IDLE_LOCKED], sizeof( animation_t ) );
	}
	if ( i <= ANIM_FATIGUE_HIGH_ALT ) {
		memcpy( &animations[ANIM_FATIGUE_HIGH_ALT], &animations[ANIM_IDLE_LOCKED], sizeof( animation_t ) );
	}
	if ( i <= ANIM_FATIGUE_AIR ) {
		memcpy( &animations[ANIM_FATIGUE_AIR], &animations[ANIM_FLY_IDLE], sizeof( animation_t ) );
	}

	memcpy(&animations[ANIM_BACKWALK], &animations[ANIM_WALK], sizeof(animation_t));
	animations[ANIM_BACKWALK].reversed = qtrue;
	memcpy(&animations[ANIM_BACKRUN], &animations[ANIM_RUN], sizeof(animation_t));
	animations[ANIM_BACKRUN].reversed = qtrue;
	return qtrue;
}

/*
==========================
CG_FileExists
==========================
*/
static qboolean	CG_FileExists(const char *filename) {
	int len;

	len = trap_FS_FOpenFile( filename, NULL, FS_READ );
	if (len>0) {
		return qtrue;
	}
	return qfalse;
}

/*
==========================
CG_FindClientModelFile
==========================
*/
static qboolean	CG_FindClientModelFile( char *filename, int length, clientInfo_t *ci, const char *teamName, const char *modelName, const char *skinName, const char *base, const char *ext ) {
	char *team, *charactersFolder;
	int i;
	if ( cgs.gametype >= GT_TEAM ) {
		switch ( ci->team ) {
			case TEAM_BLUE: {
				team = "blue";
				break;
			}
			default: {
				team = "red";
				break;
			}
		}
	}
	else {
		team = "default";
	}
	charactersFolder = "";
	while(1) {
		for ( i = 0; i < 2; i++ ) {
			if ( i == 0 && teamName && *teamName ) {
				//								"players/characters/james/stroggs/lower_lily_red.skin"
				Com_sprintf( filename, length, "players/%s%s/%s%s_%s_%s.%s", charactersFolder, modelName, teamName, base, skinName, team, ext );
			}
			else {
				//								"players/characters/james/lower_lily_red.skin"
				Com_sprintf( filename, length, "players/%s%s/%s_%s_%s.%s", charactersFolder, modelName, base, skinName, team, ext );
			}
			if ( CG_FileExists( filename ) ) {
				return qtrue;
			}
			if ( cgs.gametype >= GT_TEAM ) {
				if ( i == 0 && teamName && *teamName ) {
					//								"players/characters/james/stroggs/lower_red.skin"
					Com_sprintf( filename, length, "players/%s%s/%s%s_%s.%s", charactersFolder, modelName, teamName, base, team, ext );
				}
				else {
					//								"players/characters/james/lower_red.skin"
					Com_sprintf( filename, length, "players/%s%s/%s_%s.%s", charactersFolder, modelName, base, team, ext );
				}
			}
			else {
				if ( i == 0 && teamName && *teamName ) {
					//								"players/characters/james/stroggs/lower_lily.skin"
					Com_sprintf( filename, length, "players/%s%s/%s%s_%s.%s", charactersFolder, modelName, teamName, base, skinName, ext );
				}
				else {
					//								"players/characters/james/lower_lily.skin"
					Com_sprintf( filename, length, "players/%s%s/%s_%s.%s", charactersFolder, modelName, base, skinName, ext );
				}
			}
			if ( CG_FileExists( filename ) ) {
				return qtrue;
			}
			if ( !teamName || !*teamName ) {
				break;
			}
		}
		// if tried the heads folder first
		if ( charactersFolder[0] ) {
			break;
		}
		charactersFolder = "characters/";
	}

	return qfalse;
}

/*
==========================
CG_FindClientHeadFile
==========================
*/
static qboolean	CG_FindClientHeadFile( char *filename, int length, clientInfo_t *ci, const char *teamName, const char *headModelName, const char *headSkinName, const char *base, const char *ext ) {
	return qfalse;
}

/*
==========================
CG_RegisterClientSkin
==========================
*/
static qboolean	CG_RegisterClientSkin( clientInfo_t *ci, const char *teamName, const char *modelName, const char *skinName, const char *headModelName, const char *headSkinName ) {
	return qtrue;
}

/*
==========================
CG_RegisterClientModelname
==========================
*/
static qboolean CG_RegisterClientModelname( clientInfo_t *ci, const char *modelName, const char *skinName, const char *headModelName, const char *headSkinName, const char *teamName ) {
	if (!CG_RegisterClientModelnameWithTiers( ci, modelName, skinName ) ) {
		return qfalse;
	}
	return qtrue;
}

/*
====================
CG_ColorFromString
====================
*/
static void CG_ColorFromString( const char *v, vec3_t color ) {
	int val;

	VectorClear( color );

	val = atoi( v );

	if ( val < 1 || val > 7 ) {
		VectorSet( color, 1, 1, 1 );
		return;
	}

	if ( val & 1 ) {
		color[2] = 1.0f;
	}
	if ( val & 2 ) {
		color[1] = 1.0f;
	}
	if ( val & 4 ) {
		color[0] = 1.0f;
	}
}

/*
===================
CG_LoadClientInfo

Load it now, taking the disk hits.
This will usually be deferred to a safe time
===================
*/
static void CG_LoadClientInfo( clientInfo_t *ci ) {
	const char	*dir, *fallback;
	int			i,tier,count,currentIndex,soundIndex,loopIndex,modelloaded;
	char		soundPath[MAX_QPATH];
	char		singlePath[MAX_QPATH];
	char		loopPath[MAX_QPATH];
	char		failedModel[MAX_QPATH];
	char		failedSkin[MAX_QPATH];
	int			clientNum;
	char		teamname[MAX_QPATH];
	teamname[0] = 0;

	modelloaded = qtrue;
	ci->usingMD4 = qfalse;
	//Com_Printf("LoadClientInfo pre CG_RegisterClientModelname\n");
	if (!CG_RegisterClientModelname(ci,ci->modelName,ci->skinName, ci->headModelName,ci->headSkinName,teamname)){
		Q_strncpyz( failedModel, ci->modelName, sizeof( failedModel ) );
		Q_strncpyz( failedSkin, ci->skinName, sizeof( failedSkin ) );
		CG_Printf("%s%s", S_COLOR_YELLOW, va((char *)CG_LocalizedText(
			"WARNING: model '%s/%s' failed to register; using %s/default.\n"),
			failedModel,
			failedSkin,
			DEFAULT_MODEL
		));

		/*
		 * A bot supplies model, headmodel and legsmodel independently.  The old
		 * fallback only replaced model/headmodel, so a broken legacy package
		 * could retry Goku with the failed character's legs and crash again.
		 * Clear every partially registered tier and make all four model fields
		 * point at the known-good default before retrying.
		 */
		Q_strncpyz( ci->modelName, DEFAULT_MODEL, sizeof( ci->modelName ) );
		Q_strncpyz( ci->headModelName, DEFAULT_MODEL, sizeof( ci->headModelName ) );
		Q_strncpyz( ci->legsModelName, DEFAULT_MODEL, sizeof( ci->legsModelName ) );
		Q_strncpyz( ci->skinName, "default", sizeof( ci->skinName ) );
		Q_strncpyz( ci->headSkinName, "default", sizeof( ci->headSkinName ) );
		Q_strncpyz( ci->legsSkinName, "default", sizeof( ci->legsSkinName ) );
		memset( ci->legsModel, 0, sizeof( ci->legsModel ) );
		memset( ci->legsSkin, 0, sizeof( ci->legsSkin ) );
		memset( ci->torsoModel, 0, sizeof( ci->torsoModel ) );
		memset( ci->torsoSkin, 0, sizeof( ci->torsoSkin ) );
		memset( ci->headModel, 0, sizeof( ci->headModel ) );
		memset( ci->headSkin, 0, sizeof( ci->headSkin ) );
		memset( ci->modelDamageState, 0, sizeof( ci->modelDamageState ) );
		memset( ci->skinDamageState, 0, sizeof( ci->skinDamageState ) );
		memset( ci->tierConfig, 0, sizeof( ci->tierConfig ) );
		if ( cg_buildScript.integer ) {
			CG_Error( "CG_RegisterClientModelname( %s, %s, %s, %s %s ) failed", ci, ci->modelName, ci->skinName, ci->headModelName, ci->headSkinName,teamname);
		}
		if (!CG_RegisterClientModelname(ci,DEFAULT_MODEL,"default",DEFAULT_MODEL,"default",teamname) ) {
			CG_Error("DEFAULT_MODEL (%s) failed to register",DEFAULT_MODEL);
		}
		modelloaded = qfalse;
	}
	ci->newAnims = qfalse;
	// sounds
	dir = ci->resolvedModelName;
	fallback = DEFAULT_MODEL;
	for (tier = 0 ; tier < 9 ; tier++ ){
		for(i = 0 ; i < MAX_CUSTOM_SOUNDS ; i++){
			ci->sounds[tier][i] = cgs.media.nullSound;
		}
	}
	for (tier = 0 ; tier < 9 ; tier++ ){
		for(i = 0 ; i < MAX_CUSTOM_SOUNDS ; i++){
			if(!cg_customSoundNames[i]){continue;}
			loopIndex = 0;
			currentIndex = 1;
			for(count = 1;count <= 9;count++){
				soundIndex = (i*9)+(count-1);
				if(tier == 0){
					Com_sprintf(singlePath,sizeof(singlePath),"players/%s/%s.ogg",dir,cg_customSoundNames[i]);
					Com_sprintf(soundPath,sizeof(soundPath),"players/%s/%s%i.ogg",dir,cg_customSoundNames[i],count);
					Com_sprintf(loopPath,sizeof(loopPath),"players/%s/%s%i.ogg",dir,cg_customSoundNames[i],currentIndex);
				}
				else{
					Com_sprintf(singlePath,sizeof(singlePath),"players/%s/tier%i/%s.ogg",dir,tier,cg_customSoundNames[i]);
					Com_sprintf(soundPath,sizeof(soundPath),"players/%s/tier%i/%s.ogg",dir,tier,cg_customSoundNames[i],count);
					Com_sprintf(loopPath,sizeof(loopPath),"players/%s/tier%i/%s.ogg",dir,tier,cg_customSoundNames[i],currentIndex);
				}
				ci->sounds[tier][soundIndex] = 0;
				if(trap_FS_FOpenFile(singlePath,0,FS_READ)>0){
					ci->sounds[tier][soundIndex] = trap_S_RegisterSound(singlePath,qfalse);
					continue;
				}
				else if(trap_FS_FOpenFile(soundPath,0,FS_READ)>0){
					ci->sounds[tier][soundIndex] = trap_S_RegisterSound(soundPath,qfalse);
					loopIndex = count;
				}
				else if(loopIndex && trap_FS_FOpenFile(loopPath,0,FS_READ)>0){
					ci->sounds[tier][soundIndex] = trap_S_RegisterSound(loopPath,qfalse);
					currentIndex += 1;
					if(currentIndex > loopIndex){currentIndex = 1;}
				}
				else if(ci->sounds[0][soundIndex]){
					ci->sounds[tier][soundIndex] = ci->sounds[0][soundIndex];
				}
			}
		}
	}
	ci->deferred = qfalse;
	// reset any existing players and bodies, because they might be in bad
	// frames for this new model
	clientNum = ci - cgs.clientinfo;
	for ( i = 0 ; i < MAX_GENTITIES ; i++ ) {
		if ( cg_entities[i].currentState.clientNum == clientNum
			&& (cg_entities[i].currentState.eType == ET_INVISIBLE
			|| cg_entities[i].currentState.eType == ET_PLAYER) ) {
			CG_ResetPlayerEntity( &cg_entities[i] );
		}
	}
	// REFPOINT: Load the additional tiers' clientInfo here
	CG_RegisterClientAura(clientNum,ci);
	{
		char filename[ASC_UNIFORM_PATH];
		ascUniform_t uniform;
		Asc_ResolveUniform(&uniform,ci->modelName,ci->skinName);
		if(!Asc_UniformRootFile(&uniform,"default.grfx",filename))
			Com_sprintf(filename,sizeof(filename),"players/%s/%s.grfx",ci->resolvedModelName,
				!Q_stricmpn(ci->skinName,"uniform_",8)?"default":ci->skinName);
		CG_weapGfx_Parse( filename, clientNum );
		Asc_InitTierSkills(&tierSkills[clientNum],filename);
	}
}

/*
======================
CG_CopyClientInfoModel
======================
*/
static void CG_CopyClientInfoModel( clientInfo_t *from, clientInfo_t *to ) {
	// ADDING FOR ZEQ2
	int fromIndex, toIndex, i;

	fromIndex = from - cgs.clientinfo;
	toIndex = to - cgs.clientinfo;
	// END ADDING

	VectorCopy( from->headOffset, to->headOffset );
	to->footsteps = from->footsteps;
	to->gender = from->gender;

	for ( i = 0; i < 8; i++ ) {
		to->legsModel[i] = from->legsModel[i];
		to->legsSkin[i] = from->legsSkin[i];
		to->torsoModel[i] = from->torsoModel[i];
		to->torsoSkin[i] = from->torsoSkin[i];
		to->headModel[i] = from->headModel[i];
		to->fullBodyIQM[i] = from->fullBodyIQM[i];
		to->headSkin[i] = from->headSkin[i];
	}
	Q_strncpyz(to->resolvedModelName,from->resolvedModelName,sizeof(to->resolvedModelName));
	to->modelIcon = from->modelIcon;

	to->newAnims = from->newAnims;

	// ADDING FOR ZEQ2
	// Copy over the weapon graphics settings!
	CG_CopyUserWeaponGraphics( fromIndex, toIndex );
	tierSkills[toIndex]=tierSkills[fromIndex];
	// END ADDING

	memcpy( to->animations, from->animations, sizeof( to->animations ) );
	memcpy( to->sounds, from->sounds, sizeof( to->sounds ) );

	
}

/*
======================
CG_ScanForExistingClientInfo
======================
*/
static qboolean CG_ScanForExistingClientInfo( clientInfo_t *ci ) {
	int		i;
	clientInfo_t	*match;

	for ( i = 0 ; i < cgs.maxclients ; i++ ) {
		match = &cgs.clientinfo[ i ];
		if ( !match->infoValid ) {
			continue;
		}
		if ( match->deferred ) {
			continue;
		}
		if ( !Q_stricmp( ci->modelName, match->modelName )
			&& !Q_stricmp( ci->skinName, match->skinName )
			&& !Q_stricmp( ci->legsModelName, match->legsModelName )
			&& !Q_stricmp( ci->legsSkinName, match->legsSkinName )
			&& !Q_stricmp( ci->headModelName, match->headModelName )
			&& !Q_stricmp( ci->headSkinName, match->headSkinName ) 
			&& !Q_stricmp( ci->blueTeam, match->blueTeam ) 
			&& !Q_stricmp( ci->redTeam, match->redTeam )
			&& (cgs.gametype < GT_TEAM || ci->team == match->team) ) {
			// this clientinfo is identical, so use it's handles

			ci->deferred = qfalse;

			CG_CopyClientInfoModel( match, ci );

			return qtrue;
		}
	}

	// nothing matches, so defer the load
	return qfalse;
}

/*
======================
CG_SetDeferredClientInfo

We aren't going to load it now, so grab some other
client's info to use until we have some spare time.
======================
*/
static void CG_SetDeferredClientInfo( clientInfo_t *ci ) {
	int		i;
	clientInfo_t	*match;

	// JUHOX: don't care about client models in lens flare editor
#if MAPLENSFLARES
	if (cgs.editMode == EM_mlf) return;
#endif

	// if someone else is already the same models and skins we
	// can just load the client info
	for ( i = 0 ; i < cgs.maxclients ; i++ ) {
		match = &cgs.clientinfo[ i ];
		if ( !match->infoValid || match->deferred ) {
			continue;
		}
		if ( Q_stricmp( ci->skinName, match->skinName ) ||
			 Q_stricmp( ci->modelName, match->modelName ) ||
			 Q_stricmp( ci->legsModelName, match->legsModelName ) ||
			 Q_stricmp( ci->legsSkinName, match->legsSkinName ) ||
			 Q_stricmp( ci->headModelName, match->headModelName ) ||
			 Q_stricmp( ci->headSkinName, match->headSkinName ) ||
			 (cgs.gametype >= GT_TEAM && ci->team != match->team) ) {
			continue;
		}
		// just load the real info cause it uses the same models and skins
		CG_LoadClientInfo( ci );
		return;
	}

	// if we are in teamplay, only grab a model if the skin is correct
	if ( cgs.gametype >= GT_TEAM ) {
		for ( i = 0 ; i < cgs.maxclients ; i++ ) {
			match = &cgs.clientinfo[ i ];
			if ( !match->infoValid || match->deferred ) {
				continue;
			}
			if ( Q_stricmp( ci->skinName, match->skinName ) ||
				(cgs.gametype >= GT_TEAM && ci->team != match->team) ) {
				continue;
			}
			ci->deferred = qtrue;
			CG_CopyClientInfoModel( match, ci );
			return;
		}
		// load the full model, because we don't ever want to show
		// an improper team skin.  This will cause a hitch for the first
		// player, when the second enters.  Combat shouldn't be going on
		// yet, so it shouldn't matter
		CG_LoadClientInfo( ci );
		return;
	}

	// find the first valid clientinfo and grab its stuff
	for ( i = 0 ; i < cgs.maxclients ; i++ ) {
		match = &cgs.clientinfo[ i ];
		if ( !match->infoValid ) {
			continue;
		}

		ci->deferred = qtrue;
		CG_CopyClientInfoModel( match, ci );
		return;
	}

	// we should never get here...
	CG_Printf( CG_LocalizedText("CG_SetDeferredClientInfo: no valid clients!\n") );

	CG_LoadClientInfo( ci );
}


/*======================
CG_NewClientInfo
======================*/
static void CG_ParseClientModel( const char *value, char *model, char *skin ) {
	char path[MAX_QPATH];
	char *separator;

	Q_strncpyz( path, value, sizeof(path) );
	separator = strchr( path, '/' );
	if ( separator ) {
		*separator++ = 0;
	}
	Q_strncpyz( model, path, MAX_QPATH );
	Q_strncpyz( skin, separator ? separator : "default", MAX_QPATH );
}

static void CG_ApplyClientInfo( int clientNum, const char *configstring ) {
	clientInfo_t *ci = &cgs.clientinfo[clientNum];
	clientInfo_t newInfo;
	char model[MAX_QPATH];
	const char *value;

	CG_UpdateRadarTeam(clientNum,configstring);
	if ( !configstring[0] ) {
		memset( ci, 0, sizeof(*ci) );
		return;
	}
	memset( &newInfo, 0, sizeof(newInfo) );
	Q_strncpyz( newInfo.name, Info_ValueForKey(configstring, "n"), sizeof(newInfo.name) );
	Q_strncpyz( model, Info_ValueForKey(configstring, "model"), sizeof(model) );
	CG_ParseClientModel( model, newInfo.modelName, newInfo.skinName );
	value = Info_ValueForKey( configstring, "hmodel" );
	CG_ParseClientModel( value[0] ? value : model, newInfo.headModelName, newInfo.headSkinName );
	value = Info_ValueForKey( configstring, "lmodel" );
	CG_ParseClientModel( value[0] ? value : model, newInfo.legsModelName, newInfo.legsSkinName );
	/* The handshake may resend userinfo with a public profile or name.
	 * Keep the registered media and the current tier when the outfit matches. */
	if (ci->infoValid && !ci->deferred
		&& !Q_stricmp(ci->modelName,newInfo.modelName)
		&& !Q_stricmp(ci->skinName,newInfo.skinName)
		&& !Q_stricmp(ci->headModelName,newInfo.headModelName)
		&& !Q_stricmp(ci->headSkinName,newInfo.headSkinName)
		&& !Q_stricmp(ci->legsModelName,newInfo.legsModelName)
		&& !Q_stricmp(ci->legsSkinName,newInfo.legsSkinName)) {
		Q_strncpyz(ci->name,newInfo.name,sizeof(ci->name));
		return;
	}
	newInfo.infoValid = qtrue;
	*ci = newInfo;
	CG_LoadClientInfo( ci );
	if(cgs.maxclients>16 && cg_debugAnim.integer)
		CG_Printf("Roster %d: %s -> %s, remaining %d MB\n",clientNum,newInfo.modelName,ci->resolvedModelName,trap_MemoryRemaining()/1048576);
	if(clientNum==cg.clientNum)CG_PrecachePowerCamera(ci->resolvedModelName);
}

void CG_NewClientInfo( int clientNum ) {
	CG_ApplyClientInfo( clientNum, CG_ConfigString( CS_PLAYERS + clientNum ) );
}

void CG_PrecacheLocalClientInfo( void ) {
	char info[MAX_INFO_STRING];
	char value[MAX_QPATH];

	if ( CG_ConfigString( CS_PLAYERS + cg.clientNum )[0] ) {
		CG_NewClientInfo( cg.clientNum );
		return;
	}

	/* The local server may publish this configstring with the first snapshot.
	 * Register the selected outfit during loading, then accept the server's
	 * model and name when that configstring arrives. */
	trap_Cvar_VariableStringBuffer( "model", value, sizeof(value) );
	if ( !value[0] ) {
		return;
	}
	info[0] = '\0';
	Info_SetValueForKey( info, "model", value );
	trap_Cvar_VariableStringBuffer( "headmodel", value, sizeof(value) );
	Info_SetValueForKey( info, "hmodel", value );
	trap_Cvar_VariableStringBuffer( "legsmodel", value, sizeof(value) );
	Info_SetValueForKey( info, "lmodel", value );
	CG_ApplyClientInfo( cg.clientNum, info );
}



/*
======================
CG_LoadDeferredPlayers

Called each frame when a player is dead
and the scoreboard is up
so deferred players can be loaded
======================
*/
void CG_LoadDeferredPlayers( void ) {
	int		i;
	clientInfo_t	*ci;

	// scan for a deferred player to load
	for ( i = 0, ci = cgs.clientinfo ; i < cgs.maxclients ; i++, ci++ ) {
		if ( ci->infoValid && ci->deferred ) {
			// if we are low on memory, leave it deferred
			if ( trap_MemoryRemaining() < 4000000 ) {
				CG_Printf( CG_LocalizedText("Memory is low.  Using deferred model.\n") );
				// ADDING FOR ZEQ2
				// REFPOINT: Add dialogbox to initiate vid_restart for cache purge here!

				// END ADDING
				ci->deferred = qfalse;
				continue;
			}
			CG_LoadClientInfo( ci );
//			break;
		}
	}
}

/*
=============================================================================

PLAYER ANIMATION

=============================================================================
*/


/*
===============
CG_SetLerpFrameAnimation

may include ANIM_TOGGLEBIT
===============
*/
static void CG_SetLerpFrameAnimation( clientInfo_t *ci, lerpFrame_t *lf, int newAnimation ) {
	animation_t	*anim;

	lf->animationNumber = newAnimation;
	newAnimation &= ~ANIM_TOGGLEBIT;

	if ( newAnimation < 0 || newAnimation >= MAX_TOTALANIMATIONS ) {
		CG_Error( "Bad animation number: %i", newAnimation );
	}

	anim = &ci->animations[ newAnimation ];

	lf->animation = anim;
	lf->animationTime = lf->frameTime + anim->initialLerp;

	if ( cg_debugAnim.integer ) {
		CG_Printf( "Anim: %i\n", newAnimation );
	}
}

/*
===============
CG_RunLerpFrame

Sets cg.snap, cg.oldFrame, and cg.backlerp
cg.time should be between oldFrameTime and frameTime after exit
===============
*/
static void CG_RunLerpFrame( clientInfo_t *ci, lerpFrame_t *lf, int newAnimation, float speedScale ) {
	int			f, numFrames;
	animation_t	*anim;

	// debugging tool to get no animations
	if ( cg_animSpeed.integer == 0 ) {
		lf->oldFrame = lf->frame = lf->backlerp = 0;
		return;
	}	

	// see if the animation sequence is switching
	if ( !lf->animation ) {
		CG_SetLerpFrameAnimation( ci, lf, newAnimation );
	}
	if ( newAnimation != lf->animationNumber ) {
		// If the only difference is the togglebit, and the animation is supposed to be
		// continuous.
		if ( (newAnimation & ~ANIM_TOGGLEBIT) == (lf->animationNumber & ~ANIM_TOGGLEBIT) &&
			lf->animation->continuous ) {
			// do nothing, animation should continue to loop
		} else {
			CG_SetLerpFrameAnimation( ci, lf, newAnimation );
		}
	}

	/*
	// see if the animation sequence is switching
	if ( newAnimation != lf->animationNumber || !lf->animation ) {
		CG_SetLerpFrameAnimation( ci, lf, newAnimation );
	}
	*/

	// if we have passed the current frame, move it to
	// oldFrame and calculate a new frame
	if ( cg.time >= lf->frameTime ) {
		lf->oldFrame = lf->frame;
		lf->oldFrameTime = lf->frameTime;

		// get the next frame based on the animation
		anim = lf->animation;
		if ( !anim->frameLerp ) {
			return;		// shouldn't happen
		}
		if ( cg.time < lf->animationTime ) {
			lf->frameTime = lf->animationTime;		// initial lerp
		} else {
			lf->frameTime = lf->oldFrameTime + anim->frameLerp;
		}
		f = ( lf->frameTime - lf->animationTime ) / anim->frameLerp;
		f *= speedScale;		// adjust for haste, etc

		numFrames = anim->numFrames;
		if (anim->flipflop) {
			numFrames *= 2;
		}
		if ( f >= numFrames ) {
			f -= numFrames;
			if ( anim->loopFrames ) {
				f %= anim->loopFrames;
				f += anim->numFrames - anim->loopFrames;
			} else {
				f = numFrames - 1;
				// the animation is stuck at the end, so it
				// can immediately transition to another sequence
				lf->frameTime = cg.time;
			}
		}
		if ( anim->reversed ) {
			lf->frame = anim->firstFrame + anim->numFrames - 1 - f;
		}
		else if (anim->flipflop && f>=anim->numFrames) {
			lf->frame = anim->firstFrame + anim->numFrames - 1 - (f%anim->numFrames);
		}
		else {
			lf->frame = anim->firstFrame + f;
		}
		if ( cg.time > lf->frameTime ) {
			lf->frameTime = cg.time;
			if ( cg_debugAnim.integer ) {
				CG_Printf( "Clamp lf->frameTime\n");
			}
		}
	}

	if ( lf->frameTime > cg.time + 200 ) {
		lf->frameTime = cg.time;
	}

	if ( lf->oldFrameTime > cg.time ) {
		lf->oldFrameTime = cg.time;
	}
	// calculate current lerp value
	if ( lf->frameTime == lf->oldFrameTime ) {
		lf->backlerp = 0;
	} else {
		lf->backlerp = 1.0 - (float)( cg.time - lf->oldFrameTime ) / ( lf->frameTime - lf->oldFrameTime );
	}
}


/*
===============
CG_ClearLerpFrame
===============
*/
static void CG_ClearLerpFrame( clientInfo_t *ci, lerpFrame_t *lf, int animationNumber ) {
	lf->frameTime = lf->oldFrameTime = cg.time;
	CG_SetLerpFrameAnimation( ci, lf, animationNumber );
	lf->oldFrame = lf->frame = lf->animation->firstFrame;
}


/*
===============
CG_PlayerAnimation
===============
*/
qboolean CG_TierQuickActive(const centity_t *cent) {
	const entityState_t *es = &cent->currentState;
	return es->number >= 0 && es->number < MAX_CLIENTS && es->number == es->clientNum
		&& cg_entities[es->number].tierQuickUntil > cg.time
		&& !(es->playerBitFlags & (isDead | isUnconcious | isCrashed | isTransforming | keyTierDown));
}

static void CG_PlayerAnimation( centity_t *cent,
								int *legsOld, int *legs, float *legsBackLerp,
								int *torsoOld, int *torso, float *torsoBackLerp,
								int *headOld, int *head, float *headBackLerp ) {
	clientInfo_t	*ci;
	int				clientNum, tier;
	float			speedScale;
	qboolean		onBodyQue;
	int legsAnim, torsoAnim, torsoPose;


	clientNum = cent->currentState.clientNum;
	if ( cg.snap && cent->currentState.number == cg.snap->ps.clientNum
		&& cg.predictedPlayerState.timers[tmKnockback] <= 0
		&& cg.predictedPlayerState.timers[tmParryPose] < 0 ) {
		int pose = cg.predictedPlayerState.timers[tmParryPose] < -250 ? ANIM_PUSH : ANIM_DEFLECT;
		cent->currentState.legsAnim = pose | (cg.predictedPlayerState.legsAnim & ANIM_TOGGLEBIT);
		cent->currentState.torsoAnim = pose | (cg.predictedPlayerState.torsoAnim & ANIM_TOGGLEBIT);
	}
	if ( cg_noPlayerAnims.integer ) {
		*legsOld = *legs = *torsoOld = *torso = 0;
		return;
	}

	// <-- MDave:  Check if we're dealing with the actual client entity (and not
	//           a dead body from the body queue)
	onBodyQue = (cent->currentState.number != cent->currentState.clientNum);
	// -->

	if (onBodyQue) {
		tier = 0;
	} else {
		tier = cent->currentState.tier;
	}
	speedScale = 1;

	ci = &cgs.clientinfo[ clientNum ];

	legsAnim = cent->currentState.legsAnim;
	torsoAnim = cent->currentState.torsoAnim;
	torsoPose = torsoAnim & ~ANIM_TOGGLEBIT;
	/* Enter the server-selected melee pose on its first frame. Subsequent
	 * frames retain normal interpolation across each fighter's animation. */
	if (torsoPose == ANIM_KNOCKBACK ||
	    (torsoPose >= ANIM_SPEED_MELEE_ATTACK && torsoPose <= ANIM_POWER_MELEE_6_HIT)) {
		if ((cent->pe.legs.animationNumber & ~ANIM_TOGGLEBIT) != (legsAnim & ~ANIM_TOGGLEBIT))
			CG_ClearLerpFrame(ci, &cent->pe.legs, legsAnim);
		if ((cent->pe.torso.animationNumber & ~ANIM_TOGGLEBIT) != torsoPose)
			CG_ClearLerpFrame(ci, &cent->pe.torso, torsoAnim);
	}
	/* The flourish is rendered only. An attack, guard or reaction can
	 * immediately replace the pose, and moving players retain their footwork. */
	if (!(cent->currentState.powerups & (1 << PW_MELEE_CONTACT)) && CG_TierQuickActive(cent) && cent->currentState.weaponstate == WEAPON_READY
		&& !(cent->currentState.playerBitFlags & (usingMelee | usingWeapon | usingBlock
			| usingSoar | usingZanzoken | isPreparing | isStruggling | isGuiding))
		&& (torsoAnim & ~ANIM_TOGGLEBIT) != ANIM_KNOCKBACK) {
		torsoAnim = ASC_TIER_WINDUP_POSE | (torsoAnim & ANIM_TOGGLEBIT);
		if (VectorLengthSquared(cent->currentState.pos.trDelta) < 900) {
			legsAnim = ASC_TIER_WINDUP_POSE | (legsAnim & ANIM_TOGGLEBIT);
		}
	}

	// do the shuffle turn frames locally
	if ( cent->pe.legs.yawing && ( legsAnim & ~ANIM_TOGGLEBIT ) == ANIM_IDLE ) {
		CG_RunLerpFrame( ci, &cent->pe.legs, ANIM_TURN, speedScale );
	} else {
		CG_RunLerpFrame( ci, &cent->pe.legs, legsAnim, speedScale );
	}

	*legsOld = cent->pe.legs.oldFrame;
	*legs = cent->pe.legs.frame;
	*legsBackLerp = cent->pe.legs.backlerp;

	CG_RunLerpFrame( ci, &cent->pe.torso, torsoAnim, speedScale );

	*torsoOld = cent->pe.torso.oldFrame;
	*torso = cent->pe.torso.frame;
	*torsoBackLerp = cent->pe.torso.backlerp;

	// ADDING FOR ZEQ2
	{
		int				torsoAnimNum;
		int				legsAnimNum;

		// NOTE: Torso animations take precedence over leg animations when deciding which
		//       head animation to play.
		torsoAnimNum = torsoAnim & ~ANIM_TOGGLEBIT;

		if (
			( cg.predictedPlayerState.bitFlags & usingBoost )
				&& ci->overrideHead
			) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_TRANS_UP, speedScale );
		} else if ( cent->currentState.eFlags & EF_AURA && ci->overrideHead) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_KI_CHARGE, speedScale );
		} else if ( ci->auraConfig[tier]->auraAlways && ci->overrideHead) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_KI_CHARGE, speedScale );
		} else if ( ANIM_FLY_UP == torsoAnimNum && ci->overrideHead ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_KI_CHARGE, speedScale );
		} else if ( ANIM_FLY_DOWN == torsoAnimNum && ci->overrideHead ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_KI_CHARGE, speedScale );
		} else if ( ANIM_FLOOR_RECOVER == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_FLOOR_RECOVER, speedScale );
		} else if ( ANIM_WALK == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_WALK, speedScale );
		} else if ( ANIM_RUN == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_RUN, speedScale );
		} else if ( ANIM_BACKRUN == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_BACKRUN, speedScale );
		} else if ( ANIM_JUMP_UP == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_JUMP_UP, speedScale );
		} else if ( ANIM_LAND_UP == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_LAND_UP, speedScale );
		} else if ( ANIM_JUMP_FORWARD == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_JUMP_FORWARD, speedScale );
		} else if ( ANIM_LAND_FORWARD == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_LAND_FORWARD, speedScale );
		} else if ( ANIM_JUMP_BACK == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_JUMP_BACK, speedScale );
		} else if ( ANIM_LAND_BACK == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_LAND_BACK, speedScale );
		} else if ( ANIM_SWIM_IDLE == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_SWIM_IDLE, speedScale );
		} else if ( ANIM_SWIM == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_SWIM, speedScale );
		} else if ( ANIM_DASH_RIGHT == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_DASH_RIGHT, speedScale );
		} else if ( ANIM_DASH_LEFT == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_DASH_LEFT, speedScale );
		} else if ( ANIM_DASH_FORWARD == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_DASH_FORWARD, speedScale );
		} else if ( ANIM_DASH_BACKWARD == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_DASH_BACKWARD, speedScale );
		} else if ( ANIM_KI_CHARGE == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_TRANS_UP, speedScale );
		} else if ( ANIM_PL_DOWN == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_PL_DOWN, speedScale );
		} else if ( ANIM_PL_UP == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_TRANS_UP, speedScale );
		} else if ( ANIM_TRANS_UP == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_TRANS_UP, speedScale );
		} else if ( ANIM_TRANS_BACK == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_TRANS_BACK, speedScale );
		} else if ( ANIM_FLY_IDLE == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_FLY_IDLE, speedScale );
		} else if ( ANIM_FLY_START == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_FLY_START, speedScale );
		} else if ( ANIM_FLY_FORWARD == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_FLY_FORWARD, speedScale );
		} else if ( ANIM_FLY_BACKWARD == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_FLY_BACKWARD, speedScale );
		} else if ( ANIM_FLY_UP == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_FLY_UP, speedScale );
		} else if ( ANIM_FLY_DOWN == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_FLY_DOWN, speedScale );
		} else if ( ANIM_STUNNED == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_STUNNED, speedScale );
		} else if ( ANIM_PUSH == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_TRANS_UP, speedScale );
		} else if ( ANIM_DEATH_GROUND == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_DEATH_GROUND, speedScale );
		} else if ( ANIM_DEATH_AIR == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_DEATH_AIR, speedScale );
		} else if ( ANIM_DEATH_AIR_LAND == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_DEATH_AIR_LAND, speedScale );
		} else if ( ANIM_STUN == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_STUN, speedScale );
		} else if ( ANIM_DEFLECT == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_DEFLECT, speedScale );
		} else if ( ANIM_BLOCK == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_BLOCK, speedScale );
		} else if ( ANIM_SPEED_MELEE_ATTACK == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_SPEED_MELEE_ATTACK, speedScale );
		} else if ( ANIM_SPEED_MELEE_DODGE == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_SPEED_MELEE_DODGE, speedScale );
		} else if ( ANIM_SPEED_MELEE_BLOCK == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_SPEED_MELEE_BLOCK, speedScale );
		} else if ( ANIM_SPEED_MELEE_HIT == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_SPEED_MELEE_HIT, speedScale );
		} else if ( ANIM_BREAKER_MELEE_ATTACK1 == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_BREAKER_MELEE_ATTACK1, speedScale );
		} else if ( ANIM_BREAKER_MELEE_ATTACK2 == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_BREAKER_MELEE_ATTACK2, speedScale );
		} else if ( ANIM_BREAKER_MELEE_ATTACK3 == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_BREAKER_MELEE_ATTACK3, speedScale );
		} else if ( ANIM_BREAKER_MELEE_ATTACK4 == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_BREAKER_MELEE_ATTACK4, speedScale );
		} else if ( ANIM_BREAKER_MELEE_ATTACK5 == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_BREAKER_MELEE_ATTACK5, speedScale );
		} else if ( ANIM_BREAKER_MELEE_ATTACK6 == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_BREAKER_MELEE_ATTACK6, speedScale );
		} else if ( ANIM_BREAKER_MELEE_HIT1 == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_BREAKER_MELEE_HIT1, speedScale );
		} else if ( ANIM_BREAKER_MELEE_HIT2 == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_BREAKER_MELEE_HIT2, speedScale );
		} else if ( ANIM_BREAKER_MELEE_HIT3 == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_BREAKER_MELEE_HIT3, speedScale );
		} else if ( ANIM_BREAKER_MELEE_HIT4 == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_BREAKER_MELEE_HIT4, speedScale );
		} else if ( ANIM_BREAKER_MELEE_HIT5 == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_BREAKER_MELEE_HIT5, speedScale );
		} else if ( ANIM_BREAKER_MELEE_HIT6 == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_BREAKER_MELEE_HIT6, speedScale );
		} else if ( ANIM_POWER_MELEE_1_CHARGE == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_POWER_MELEE_1_CHARGE, speedScale );
		} else if ( ANIM_POWER_MELEE_2_CHARGE == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_POWER_MELEE_2_CHARGE, speedScale );
		} else if ( ANIM_POWER_MELEE_3_CHARGE == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_POWER_MELEE_3_CHARGE, speedScale );
		} else if ( ANIM_POWER_MELEE_4_CHARGE == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_POWER_MELEE_4_CHARGE, speedScale );
		} else if ( ANIM_POWER_MELEE_5_CHARGE == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_POWER_MELEE_5_CHARGE, speedScale );
		} else if ( ANIM_POWER_MELEE_6_CHARGE == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_POWER_MELEE_6_CHARGE, speedScale );
		} else if ( ANIM_POWER_MELEE_1_HIT == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_POWER_MELEE_1_HIT, speedScale );
		} else if ( ANIM_POWER_MELEE_2_HIT == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_POWER_MELEE_2_HIT, speedScale );
		} else if ( ANIM_POWER_MELEE_3_HIT == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_POWER_MELEE_3_HIT, speedScale );
		} else if ( ANIM_POWER_MELEE_4_HIT == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_POWER_MELEE_4_HIT, speedScale );
		} else if ( ANIM_POWER_MELEE_5_HIT == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_POWER_MELEE_5_HIT, speedScale );
		} else if ( ANIM_POWER_MELEE_6_HIT == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_POWER_MELEE_6_HIT, speedScale );
		} else if ( ANIM_STUNNED_MELEE == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_STUNNED_MELEE, speedScale );
		} else if ( ANIM_KNOCKBACK == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_KNOCKBACK, speedScale );
		} else if ( ANIM_KNOCKBACK_HIT_WALL == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_KNOCKBACK_HIT_WALL, speedScale );
		} else if ( ANIM_KNOCKBACK_RECOVER_1 == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_KNOCKBACK_RECOVER_1, speedScale );
		} else if ( ANIM_KNOCKBACK_RECOVER_2 == torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, ANIM_KNOCKBACK_RECOVER_2, speedScale );
		} else if ( ANIM_KI_ATTACK1_PREPARE <= torsoAnimNum && ANIM_KI_ATTACK6_ALT_FIRE >= torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, torsoAnimNum - ANIM_KI_ATTACK1_PREPARE + ANIM_KI_ATTACK1_PREPARE, speedScale );
		} else if ( ANIM_BATTLE_READY_HOVER <= torsoAnimNum && ANIM_FATIGUE_AIR >= torsoAnimNum ) {
			CG_RunLerpFrame( ci, &cent->pe.head, torsoAnimNum, speedScale );
		} else {
			legsAnimNum = cent->currentState.legsAnim & ~ANIM_TOGGLEBIT;
			if (cg.predictedPlayerState.lockedTarget >0) {
				CG_RunLerpFrame( ci, &cent->pe.head, ANIM_IDLE_LOCKED, speedScale );
			} else {
				CG_RunLerpFrame( ci, &cent->pe.head, ANIM_IDLE, speedScale );
			}
		}
	}

	*headOld = cent->pe.head.oldFrame;
	*head = cent->pe.head.frame;
	*headBackLerp = cent->pe.head.backlerp;

	// END ADDING
}

/*
=============================================================================

PLAYER ANGLES

=============================================================================
*/

/*
==================
CG_SwingAngles
==================
*/
static void CG_SwingAngles( float destination, float swingTolerance, float clampTolerance,
					float speed, float *angle, qboolean *swinging ) {
	float	swing;
	float	move;
	float	scale;

	if ( !*swinging ) {
		// see if a swing should be started
		swing = AngleSubtract( *angle, destination );
		if ( swing > swingTolerance || swing < -swingTolerance ) {
			*swinging = qtrue;
		}
	}

	if ( !*swinging ) {
		return;
	}
	
	// modify the speed depending on the delta
	// so it doesn't seem so linear
	swing = AngleSubtract( destination, *angle );
	scale = fabs( swing );
	if ( scale < swingTolerance * 0.5 ) {
		scale = 0.5;
	} else if ( scale < swingTolerance ) {
		scale = 1.0;
	} else {
		scale = 2.0;
	}

	// swing towards the destination angle
	if ( swing >= 0 ) {
		move = cg.frametime * scale * speed;
		if ( move >= swing ) {
			move = swing;
			*swinging = qfalse;
		}
		*angle = AngleMod( *angle + move );
	} else if ( swing < 0 ) {
		move = cg.frametime * scale * -speed;
		if ( move <= swing ) {
			move = swing;
			*swinging = qfalse;
		}
		*angle = AngleMod( *angle + move );
	}

	// clamp to no more than tolerance
	swing = AngleSubtract( destination, *angle );
	if ( swing > clampTolerance ) {
		*angle = AngleMod( destination - (clampTolerance - 1) );
	} else if ( swing < -clampTolerance ) {
		*angle = AngleMod( destination + (clampTolerance - 1) );
	}
}

/*
=================
CG_AddPainTwitch
=================
*/
static void CG_AddPainTwitch( centity_t *cent, vec3_t torsoAngles ) {
	int		t;
	float	f;

	t = cg.time - cent->pe.painTime;
	if ( t >= PAIN_TWITCH_TIME ) {
		return;
	}

	f = 1.0 - (float)t / PAIN_TWITCH_TIME;

	if ( cent->pe.painDirection ) {
		torsoAngles[ROLL] += 20 * f;
	} else {
		torsoAngles[ROLL] -= 20 * f;
	}
}


/*
===============
CG_PlayerAngles

Handles seperate torso motion

  legs pivot based on direction of movement

  head always looks exactly at cent->lerpAngles

  if motion < 20 degrees, show in head only
  if < 45 degrees, also show in torso
===============
*/
static qboolean CG_IQMIsAiming(centity_t *cent) {
	int anim=cent->currentState.torsoAnim & ~ANIM_TOGGLEBIT;
	int state=cent->currentState.weaponstate;
	return (anim>=ANIM_KI_ATTACK1_PREPARE && anim<=ANIM_KI_ATTACK6_ALT_FIRE) ||
		state==WEAPON_CHARGING || state==WEAPON_ALTCHARGING ||
		state==WEAPON_FIRING || state==WEAPON_ALTFIRING ||
		state==WEAPON_GUIDING || state==WEAPON_ALTGUIDING;
}

/* Visual pose only: never change the view/cursor angles used to fire. */
static qboolean CG_NeutralRestPose(centity_t *cent) {
	int flags = cent->currentState.playerBitFlags;
	if ( flags & (isDead | isUnconcious | isCrashed | usingMelee | usingSoar
		| usingZanzoken | isStruggling | isTransforming) ) return qfalse;
	if ( CG_IQMIsAiming(cent) ) return qfalse;
	return (flags & atopGround) || VectorLengthSquared(cent->currentState.pos.trDelta) < 400;
}

/* The full-body rig has a stable attack pelvis and two independently skinned
 * leg branches. Re-anchor only those branches to the attack pelvis so dash
 * articulation survives without bringing back the dash's body bank. */
static void CG_IQMMixMovingLegs(skel_t *attack, const skel_t *moving) {
	vec3_t shift;
	int pelvis = -1, i, j, ancestor;
	if(attack->numBones != moving->numBones) return;
	for(i=0; i<attack->numBones; i++) {
		if(!Q_stricmp(attack->bones[i].name, "lower_pelvis") &&
		   !Q_stricmp(moving->bones[i].name, "lower_pelvis")) {
			pelvis = i;
			break;
		}
	}
	if(pelvis < 0) return;
	VectorSubtract(attack->bones[pelvis].origin, moving->bones[pelvis].origin, shift);
	for(i=0; i<attack->numBones; i++) {
		for(ancestor=i; ancestor>=0 && ancestor<attack->numBones;
		    ancestor=attack->bones[ancestor].parent) {
			if(!Q_stricmp(attack->bones[ancestor].name, "lower_thigh.L") ||
			   !Q_stricmp(attack->bones[ancestor].name, "lower_thigh.R")) {
				VectorAdd(moving->bones[i].origin, shift, attack->bones[i].origin);
				for(j=0; j<3; j++)
					VectorCopy(moving->bones[i].axis[j], attack->bones[i].axis[j]);
				break;
			}
			/* IQM parents precede children. Reject a malformed cycle. */
			if(attack->bones[ancestor].parent >= ancestor) break;
		}
	}
}

/* Active aerial melee includes hit/guard clips whose usingMelee flag may
 * already have been released by a launch. Grounded stances remain upright. */
static qboolean CG_AerialCombatPose(centity_t *cent) {
 int anim=cent->currentState.torsoAnim & ~ANIM_TOGGLEBIT;
 int flags=cent->currentState.playerBitFlags;
 if(flags & (atopGround|isDead|isUnconcious|isCrashed|usingSoar|usingZanzoken)) return qfalse;
 return (flags & usingMelee) || (anim>=ANIM_SPEED_MELEE_ATTACK && anim<=ANIM_STUNNED_MELEE);
}

static void CG_CombatGuardAxis(centity_t *cent,vec3_t axis[3]) {
 vec3_t angles;
 VectorClear(angles);angles[YAW]=cent->lerpAngles[YAW];
 if ((cent->currentState.eFlags & EF_TRANSFORM_BRACE)
  && VectorLengthSquared(cent->currentState.pos.trDelta)>1) {
  vec3_t toward;
  VectorScale(cent->currentState.pos.trDelta,-1,toward);
  vectoangles(toward,angles);
  angles[PITCH]=0;
 } else if(CG_AerialCombatPose(cent)) angles[PITCH]=AngleNormalize180(cent->lerpAngles[PITCH]);
 AnglesToAxis(angles,axis);
}

/* Free look sets the movement heading as soon as the player presses a
 * direction. The visible body catches up without delaying movement or aim. */
static qboolean CG_UpdateFreeMoveYaw(centity_t *cent) {
	const playerState_t *ps = &cg.predictedPlayerState;
	playerEntity_t *visual = &cent->pe;
	int flags = cent->currentState.playerBitFlags | ps->bitFlags;
	int elapsed = cg.time - visual->freeMoveYawTime;
	int teleport = cent->currentState.eFlags & EF_TELEPORT_BIT;
	int spawn = ps->persistant[PERS_SPAWN_COUNT];
	float target = cent->lerpAngles[YAW];

	if (cent->currentState.number != ps->clientNum || !cg.renderingThirdPerson
		|| cg_ascendantCameraMode.integer != 1 || ps->pm_type != PM_NORMAL
		|| (ps->pm_flags & (PMF_FOLLOW | PMF_CAPSULE)) || ps->lockedTarget > 0
		|| (flags & (usingSoar | usingZanzoken | usingMelee | usingBlock | usingWeapon |
			usingAlter | isPreparing | isGuiding | isStruggling | isTransforming |
			isDead | isUnconcious | isCrashed | usingBallFlip))
		|| ps->timers[tmKnockback] || ps->timers[tmImpede] || ps->timers[tmTransform]
		|| ps->stats[stSoarPursuitTime] > 0 || BG_DownChargeActive(ps)
		|| CG_AerialCombatPose(cent) || CG_IQMIsAiming(cent)) {
		visual->freeMoveYawValid = qfalse;
		return qfalse;
	}

	if (!visual->freeMoveYawValid || elapsed < 0 || elapsed > 200
		|| teleport != visual->freeMoveYawTeleport || spawn != visual->freeMoveYawSpawn) {
		visual->freeMoveYaw = target;
	} else {
		float difference = AngleSubtract(target, visual->freeMoveYaw);
		float degreesPerSecond = Com_Clamp(120, 900, fabs(difference) * 12.0f);
		float step = degreesPerSecond * elapsed * .001f;
		visual->freeMoveYaw = AngleNormalize180(visual->freeMoveYaw + Com_Clamp(-step, step, difference));
	}
	visual->freeMoveYawTime = cg.time;
	visual->freeMoveYawTeleport = teleport;
	visual->freeMoveYawSpawn = spawn;
	visual->freeMoveYawValid = qtrue;
	return qtrue;
}

static void CG_PlayerAngles( centity_t *cent, vec3_t legs[3], vec3_t torso[3], vec3_t head[3] ) {
	vec3_t		legsAngles, torsoAngles, headAngles;
	float		dest, modelPitch;
	qboolean freeMoveYaw;
	static	int	movementOffsets[8] = { 0, 22, 45, -22, 0, 22, -45, -22 };
//	vec3_t		velocity;
//	float		speed;
	int			dir, clientNum;
	int legPose, torsoPose;
	clientInfo_t	*ci;
	
	if (cent->currentState.eFlags & EF_TRANSFORM_BRACE) {
		cent->pe.freeMoveYawValid = qfalse;
		CG_CombatGuardAxis(cent,legs);
		AxisClear(torso);
		AxisClear(head);
		return;
	}
	clientNum = cent->currentState.clientNum;
	if ( clientNum < 0 || clientNum > MAX_CLIENTS ) {
		CG_Error( "Bad clientNum on player entity" );
		return;
	}
	ci = &cgs.clientinfo[ clientNum ];
	
	freeMoveYaw = CG_UpdateFreeMoveYaw(cent);
	VectorCopy( cent->lerpAngles, headAngles );
	headAngles[YAW] = AngleMod(freeMoveYaw ? cent->pe.freeMoveYaw : headAngles[YAW]);
	VectorClear( legsAngles );
	VectorClear( torsoAngles );

	// --------- yaw -------------

	// allow yaw to drift a bit
	legPose = cent->currentState.legsAnim & ~ANIM_TOGGLEBIT;
	torsoPose = cent->currentState.torsoAnim & ~ANIM_TOGGLEBIT;
	if ( (legPose != ANIM_IDLE && legPose != ANIM_IDLE_LOCKED)
		|| (torsoPose != ANIM_IDLE && torsoPose != ANIM_IDLE_LOCKED) ) {
		// if not standing still, always point all in the same direction
		cent->pe.torso.yawing = qtrue;	// always center
		cent->pe.torso.pitching = qtrue;	// always center
		cent->pe.legs.yawing = qtrue;	// always center
	}

	// adjust legs for movement dir
	if ( cent->currentState.eFlags & EF_DEAD ) {
		// don't let dead bodies twitch
		dir = 0;
	} else if ( (( cent->currentState.legsAnim & ~ANIM_TOGGLEBIT ) >= ANIM_DASH_RIGHT ) &&
				(( cent->currentState.legsAnim & ~ANIM_TOGGLEBIT ) <= ANIM_DASH_BACKWARD ) ) {
		// don't let these animations adjust angles.
		dir = 0;
	} else {
		dir = cent->currentState.angles2[YAW];
		if ( dir < 0 || dir > 7 ) {
			CG_Error( "Bad player movement angle" );
		}
	}
	legsAngles[YAW] = headAngles[YAW] + movementOffsets[ dir ];
	torsoAngles[YAW] = headAngles[YAW] + 0.25 * movementOffsets[ dir ];

	if (freeMoveYaw) {
		cent->pe.torso.yawAngle = torsoAngles[YAW];
		cent->pe.legs.yawAngle = legsAngles[YAW];
		/* Free look supplies its own turn. Do not play the legacy leg
		 * shuffle based on a stale swing flag while standing idle. */
		cent->pe.torso.yawing = cent->pe.legs.yawing = qfalse;
	} else {
		CG_SwingAngles( torsoAngles[YAW], 25, 90, cg_swingSpeed.value, &cent->pe.torso.yawAngle, &cent->pe.torso.yawing );
		CG_SwingAngles( legsAngles[YAW], 40, 90, cg_swingSpeed.value, &cent->pe.legs.yawAngle, &cent->pe.legs.yawing );
	}

	torsoAngles[YAW] = cent->pe.torso.yawAngle;
	legsAngles[YAW] = cent->pe.legs.yawAngle;
	if ( headAngles[PITCH] > 180 ) {
		dest = (-360 + headAngles[PITCH]) * 0.75f;
	} else {
		dest = headAngles[PITCH] * 0.75f;
	}
	CG_SwingAngles( dest, 15, 30, 0.1f, &cent->pe.torso.pitchAngle, &cent->pe.torso.pitching );
	torsoAngles[PITCH] = cent->pe.torso.pitchAngle;
	if ( ci->fixedtorso || cent->currentState.weaponstate == WEAPON_CHARGING || cent->currentState.weaponstate == WEAPON_ALTCHARGING || 
				( cent->currentState.legsAnim & ~ANIM_TOGGLEBIT ) == ANIM_DEATH_GROUND || 
				( cent->currentState.legsAnim & ~ANIM_TOGGLEBIT ) == ANIM_DEATH_AIR || 
				( cent->currentState.legsAnim & ~ANIM_TOGGLEBIT ) == ANIM_DEATH_AIR_LAND ||
				( cent->currentState.legsAnim & ~ANIM_TOGGLEBIT ) == ANIM_KNOCKBACK_HIT_WALL ||
				( cent->currentState.legsAnim & ~ANIM_TOGGLEBIT ) == ANIM_FLOOR_RECOVER ) {
		headAngles[PITCH] = 0.0f;
		torsoAngles[PITCH] = 0.0f;
	}
	if ( ci->fixedlegs ) {
		legsAngles[YAW] = torsoAngles[YAW];
		legsAngles[PITCH] = 0.0f;
		legsAngles[ROLL] = 0.0f;
	}
	// ADDING FOR ZEQ2
	// We're flying, so we change the entire body's directions altogether.
	if(CG_AerialCombatPose(cent) || cent->currentState.playerBitFlags & usingFlight ||
		(cent->currentState.number == cg.predictedPlayerState.clientNum &&
		 (cg.predictedPlayerState.bitFlags & usingFlight))){
		VectorCopy( cent->lerpAngles, headAngles );
		VectorCopy( cent->lerpAngles, torsoAngles );
		VectorCopy( cent->lerpAngles, legsAngles );
		if (freeMoveYaw) {
			headAngles[YAW] = torsoAngles[YAW] = legsAngles[YAW] = cent->pe.freeMoveYaw;
			cent->pe.torso.yawAngle = cent->pe.legs.yawAngle = cent->pe.freeMoveYaw;
		}
		/* A single-piece IQM should not roll onto its back when the camera looks down. */
		if(ci->fullBodyIQM[CG_PlayerModelTier(cent)] && !CG_AerialCombatPose(cent)) {
			modelPitch = headAngles[PITCH];
			if(modelPitch > 180.0f) modelPitch -= 360.0f;
			if(modelPitch > 35.0f) modelPitch = 35.0f;
			else if(modelPitch < -35.0f) modelPitch = -35.0f;
			headAngles[PITCH] = modelPitch;
			torsoAngles[PITCH] = modelPitch;
			legsAngles[PITCH] = modelPitch;
			/* During IQM power aiming, the character faces the crosshair, not
			 * the travel vector. The velocity still moves the player normally. */
		}
	}
	// END ADDING

	/* Reset the standing body's root independently of the cursor/shot aim. */
	if ( (cent->currentState.playerBitFlags & atopGround)
		&& !(cent->currentState.playerBitFlags & (isDead | isUnconcious | isCrashed)) ) {
		legsAngles[PITCH] = legsAngles[ROLL] = 0;
		torsoAngles[ROLL] = 0;
		cent->pe.legs.pitchAngle = 0;
		if ( ci->fullBodyIQM[CG_PlayerModelTier(cent)] || !CG_IQMIsAiming(cent) ) {
			torsoAngles[PITCH] = 0;
			cent->pe.torso.pitchAngle = 0;
		}
	}
	// pain twitch
	if ( CG_NeutralRestPose(cent) && !CG_AerialCombatPose(cent) ) {
		headAngles[PITCH] = headAngles[ROLL] = 0;
		torsoAngles[PITCH] = torsoAngles[ROLL] = 0;
		legsAngles[PITCH] = legsAngles[ROLL] = 0;
		cent->pe.torso.pitchAngle = cent->pe.legs.pitchAngle = 0;
		cent->pe.torso.pitching = cent->pe.legs.pitching = qfalse;
	}
	CG_AddPainTwitch( cent, torsoAngles );

	// pull the angles back out of the hierarchial chain
	AnglesSubtract( headAngles, torsoAngles, headAngles );
	AnglesSubtract( torsoAngles, legsAngles, torsoAngles );
	AnglesToAxis( legsAngles, legs );
	AnglesToAxis( torsoAngles, torso );
	AnglesToAxis( headAngles, head );
}


//==========================================================================

/*
===============
CG_BubblesTrail
===============
*/
static void CG_BubblesTrail( centity_t *cent, refEntity_t *head) {
	clientInfo_t *ci;
	vec3_t up, origin;
	int contents;
	entityState_t	*s1;
	float			xyzspeed;
	int r1,r2,r3,r4,r5,r6;
	if ( cent->currentState.eFlags & EF_DEAD ) {return;}
	s1 = &cent->currentState;
	// Measure the objects velocity
	xyzspeed = sqrt( cent->currentState.pos.trDelta[0] * cent->currentState.pos.trDelta[0] +
					cent->currentState.pos.trDelta[1] * cent->currentState.pos.trDelta[1] + 
					cent->currentState.pos.trDelta[2] * cent->currentState.pos.trDelta[2]);
	ci = &cgs.clientinfo[ cent->currentState.number ];
	contents = trap_CM_PointContents( head->origin, 0 );
	if ( (cent->currentState.eFlags & EF_AURA) || xyzspeed ){
		if ( contents & ( CONTENTS_WATER ) ) {
			r1 = random() * 32;
			r2 = random() * 32;
			r3 = random() * 32;
			r4 = random() * 32;
			r5 = random() * 32;
			r6 = random() * 48;
			VectorSet( up, 0, 0, 8 );
			VectorMA(head->origin, 0, head->axis[0], origin);
			VectorMA(origin, -8, head->axis[2], origin);
			origin[0] += r1;
			origin[1] += r2;
			origin[2] += r3;
			origin[0] -= r4;
			origin[1] -= r5;
			origin[2] -= r6;
			if (cent->currentState.eFlags & EF_AURA) {
				CG_WaterBubble( origin, up, 1, 1, 1, 1, 1.0f, 1000, cg.time, cg.time + 500, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleTinyShader );
				CG_WaterBubble( origin, up, 1, 1, 1, 1, 1.0f, 1000, cg.time, cg.time + 500, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleTinyShader );
				CG_WaterBubble( origin, up, 1, 1, 1, 1, 1.0f, 1000, cg.time, cg.time + 500, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleTinyShader );
				CG_WaterBubble( origin, up, 1, 1, 1, 1, 1.0f, 1000, cg.time, cg.time + 500, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleTinyShader );
				CG_WaterBubble( origin, up, 1, 1, 1, 1, 1.0f, 1000, cg.time, cg.time + 500, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleTinyShader );
				CG_WaterBubble( origin, up, 1, 1, 1, 1, 1.0f, 1000, cg.time, cg.time + 500, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleTinyShader );
				CG_WaterBubble( origin, up, 1, 1, 1, 1, 1.0f, 1000, cg.time, cg.time + 500, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleSmallShader );
				CG_WaterBubble( origin, up, 1, 1, 1, 1, 1.0f, 1000, cg.time, cg.time + 500, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleSmallShader );
				CG_WaterBubble( origin, up, 1, 1, 1, 1, 1.0f, 1000, cg.time, cg.time + 500, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleSmallShader );
				CG_WaterBubble( origin, up, 1, 1, 1, 1, 1.0f, 1000, cg.time, cg.time + 500, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleSmallShader );
				CG_WaterBubble( origin, up, 1, 1, 1, 1, 1.0f, 750, cg.time, cg.time + 375, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleMediumShader );
				CG_WaterBubble( origin, up, 1, 1, 1, 1, 1.0f, 750, cg.time, cg.time + 375, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleMediumShader );
				CG_WaterBubble( origin, up, 1, 1, 1, 1, 1.0f, 750, cg.time, cg.time + 375, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleMediumShader );
				CG_WaterBubble( origin, up, 1, 1, 1, 1, 1.0f, 500, cg.time, cg.time + 250, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleLargeShader );
				CG_WaterBubble( origin, up, 1, 1, 1, 1, 1.0f, 500, cg.time, cg.time + 250, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleLargeShader );
			} else {
				CG_WaterBubble( origin, up, 2, 1, 1, 1, 1.0f, 500, cg.time, cg.time + 250, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleTinyShader );
				CG_WaterBubble( origin, up, 2, 1, 1, 1, 1.0f, 500, cg.time, cg.time + 250, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleTinyShader );
				CG_WaterBubble( origin, up, 2, 1, 1, 1, 1.0f, 500, cg.time, cg.time + 250, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleTinyShader );
				CG_WaterBubble( origin, up, 2, 1, 1, 1, 1.0f, 500, cg.time, cg.time + 250, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleTinyShader );
				CG_WaterBubble( origin, up, 2, 1, 1, 1, 1.0f, 750, cg.time, cg.time + 375, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleSmallShader );
				CG_WaterBubble( origin, up, 2, 1, 1, 1, 1.0f, 750, cg.time, cg.time + 375, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleSmallShader );
				CG_WaterBubble( origin, up, 2, 1, 1, 1, 1.0f, 1000, cg.time, cg.time + 500, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleMediumShader );
				CG_WaterBubble( origin, up, 2, 1, 1, 1, 1.0f, 1000, cg.time, cg.time + 500, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleLargeShader );
			}
		}
	}
}

/*
===============
CG_BreathPuffs
Used only for player breathing bubbles under water
===============
*/
static void CG_BreathPuffs( centity_t *cent, refEntity_t *head) {
	clientInfo_t *ci;
	vec3_t up, origin;
	int contents;
	ci = &cgs.clientinfo[ cent->currentState.number ];
	contents = trap_CM_PointContents( head->origin, 0 );
	if ( cent->currentState.eFlags & EF_DEAD ) {return;}
	if ( ci->breathPuffTime > cg.time ) {return;}
	if ( contents & ( CONTENTS_WATER ) ) {
		VectorSet( up, 0, 0, 8 );
		VectorMA(head->origin, 6, head->axis[0], origin);
		VectorMA(origin, -2, head->axis[2], origin);
		CG_WaterBubble( origin, up, 3, 1, 1, 1, 0.66f, 3000, cg.time, cg.time + 2500, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleTinyShader );
		CG_WaterBubble( origin, up, 3, 1, 1, 1, 0.66f, 3000, cg.time, cg.time + 2500, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleTinyShader );
		CG_WaterBubble( origin, up, 3, 1, 1, 1, 0.66f, 3000, cg.time, cg.time + 2500, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleTinyShader );
		CG_WaterBubble( origin, up, 3, 1, 1, 1, 0.66f, 3000, cg.time, cg.time + 2500, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleTinyShader );
		CG_WaterBubble( origin, up, 3, 1, 1, 1, 0.66f, 2500, cg.time, cg.time + 2000, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleSmallShader );
		CG_WaterBubble( origin, up, 3, 1, 1, 1, 0.66f, 2500, cg.time, cg.time + 2000, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleSmallShader );
		CG_WaterBubble( origin, up, 3, 1, 1, 1, 0.66f, 2000, cg.time, cg.time + 1500, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleMediumShader );
		CG_WaterBubble( origin, up, 3, 1, 1, 1, 0.66f, 1000, cg.time, cg.time + 500, LEF_PUFF_DONT_SCALE, cgs.media.waterBubbleLargeShader );
		ci->breathPuffTime = cg.time + 2500;
	}
}

/*
===============
CG_TrailItem
===============
*/
static void CG_TrailItem( centity_t *cent, qhandle_t hModel ) {
	refEntity_t		ent;
	vec3_t			angles;
	vec3_t			axis[3];

	VectorCopy( cent->lerpAngles, angles );
	angles[PITCH] = 0;
	angles[ROLL] = 0;
	AnglesToAxis( angles, axis );

	memset( &ent, 0, sizeof( ent ) );
	VectorMA( cent->lerpOrigin, -16, axis[0], ent.origin );
	ent.origin[2] += 16;
	angles[YAW] += 90;
	AnglesToAxis( angles, ent.axis );

	ent.hModel = hModel;
	trap_R_AddRefEntityToScene( &ent );
}


/*
===============
CG_PlayerFlag
===============
*/
static void CG_PlayerFlag( centity_t *cent, qhandle_t hSkin, refEntity_t *torso ) {}


/*===============
CG_PlayerPowerups
===============*/
static void CG_PlayerPowerups( centity_t *cent, refEntity_t *torso ) {
	int		powerups;
	clientInfo_t	*ci;
	powerups = cent->currentState.powerups;
	if ( !powerups ) {
		return;
	}
	ci = &cgs.clientinfo[ cent->currentState.clientNum ];
}


/*===============
CG_PlayerFloatSprite
Float a sprite over the player's head
===============*/
static void CG_PlayerFloatSprite( centity_t *cent, qhandle_t shader ) {
	int				rf;
	refEntity_t		ent;

	if ( cent->currentState.number == cg.snap->ps.clientNum && !cg.renderingThirdPerson ) {
		rf = RF_THIRD_PERSON;		// only show in mirrors
	} else {
		rf = 0;
	}

	memset( &ent, 0, sizeof( ent ) );
	VectorCopy( cent->lerpOrigin, ent.origin );
	ent.origin[2] += 48;
	ent.reType = RT_SPRITE;
	ent.customShader = shader;
	ent.radius = 10;
	ent.renderfx = rf;
	ent.shaderRGBA[0] = 255;
	ent.shaderRGBA[1] = 255;
	ent.shaderRGBA[2] = 255;
	ent.shaderRGBA[3] = 255;
	trap_R_AddRefEntityToScene( &ent );
}



/*
===============
CG_PlayerSprites

Float sprites over the player's head
===============
*/
static void CG_PlayerSprites( centity_t *cent ) {
	if(cent->currentState.eFlags & EF_CONNECTION){
		CG_PlayerFloatSprite( cent, cgs.media.connectionShader );
		return;
	}
	if ( cent->currentState.eFlags & EF_TALK ) {
		CG_PlayerFloatSprite( cent, cgs.media.chatBubble );
		return;
	}
	/* Ally indicators are drawn by the team-aware, independently toggled HUD. */
}

/*
===============
CG_PlayerShadow

Returns the Z component of the surface being shadowed

  should it return a full plane instead of a Z?
===============
*/
#define	SHADOW_DISTANCE		128
static qboolean CG_PlayerShadow( centity_t *cent, float *shadowPlane, qboolean secondary ) {
	vec3_t		end, mins = {-15, -15, 0}, maxs = {15, 15, 2};
	trace_t		trace;
	float		alpha;
	*shadowPlane = 0;
	if ( cg_shadows.integer == 0 || (secondary && cg_shadows.integer != 1) ) {
		return qfalse;
	}
	// send a trace down from the player to the ground
	VectorCopy( cent->lerpOrigin, end );
	end[2] -= SHADOW_DISTANCE;

	trap_CM_BoxTrace( &trace, cent->lerpOrigin, end, mins, maxs, 0, MASK_PLAYERSOLID );

	// no shadow if too high
	if ( trace.fraction == 1.0 || trace.startsolid || trace.allsolid ) {
		return qfalse;
	}

	*shadowPlane = trace.endpos[2] + 1;

	if ( cg_shadows.integer != 1 ) {	// no mark for stencil or projection shadows
		return qtrue;
	}

	// fade the shadow out with height
	alpha = 1.0 - trace.fraction;

	// hack / FPE - bogus planes?
	//assert( DotProduct( trace.plane.normal, trace.plane.normal ) != 0.0f ) 

	// add the mark as a temporary, so it goes directly to the renderer
	// without taking a spot in the cg_marks array
	CG_ImpactMark( cgs.media.shadowMarkShader, trace.endpos, trace.plane.normal, 
		cent->pe.legs.yawAngle, alpha,alpha,alpha,1, qfalse, 24, qtrue );

	return qtrue;
}


/*
===============
CG_PlayerSplash

Draw a mark at the water surface
===============
*/
void CG_PlayerSplash( centity_t *cent, int scale ) {
	vec3_t			start, end;
	trace_t			trace;
	polyVert_t		verts[4];
	int				contents;
	int				powerBoost;
	float			xyzspeed;

	// Measure the objects velocity
	xyzspeed = sqrt( cent->currentState.pos.trDelta[0] * cent->currentState.pos.trDelta[0] +
	cent->currentState.pos.trDelta[1] * cent->currentState.pos.trDelta[1] + 
	cent->currentState.pos.trDelta[2] * cent->currentState.pos.trDelta[2]);


	VectorCopy( cent->lerpOrigin, end );
	VectorCopy( cent->lerpOrigin, start );

	if (xyzspeed && cent->currentState.eFlags & EF_AURA) {
		powerBoost = 1;
		start[2] += 128;
		end[2] -= 128;
	} else if (!xyzspeed && cent->currentState.eFlags & EF_AURA) {
		powerBoost = 6;
		start[2] += 512;
		end[2] -= 512;
	} else if (xyzspeed) {
		powerBoost = 1;
		start[2] += 64;
		end[2] -= 48;
	} else {
		powerBoost = 1;
		start[2] += 32;
		end[2] -= 24;
	}


	// if the feet aren't in liquid, don't make a mark
	// this won't handle moving water brushes, but they wouldn't draw right anyway...
	contents = trap_CM_PointContents( end, 0 );
	if ( !( contents & ( CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA ) ) ) {
		return;
	}

	// if the head isn't out of liquid, don't make a mark
	contents = trap_CM_PointContents( start, 0 );
	if ( contents & ( CONTENTS_SOLID | CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA ) ) {
		return;
	}

	trap_CM_BoxTrace( &trace, start, end, NULL, NULL, 0, ( CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA ) );
	if ( trace.fraction == 1.0 ) {
		return;
	}

	if (xyzspeed || (cent->currentState.eFlags & EF_AURA)) {

		if (powerBoost == 1) {
			CG_WaterSplash(trace.endpos,powerBoost+(xyzspeed/scale));
		}

		if ( cent->trailTime > cg.time ) {
			return;
		}

		cent->trailTime += 250;

		if ( cent->trailTime < cg.time ) {
			cent->trailTime = cg.time;
		}

		if (!xyzspeed && cent->currentState.eFlags & EF_AURA) {
			CG_WaterRipple(trace.endpos,scale/20,qtrue);
		}else{
			CG_WaterRipple(trace.endpos,powerBoost+(xyzspeed/scale),qfalse);
		}
	}

	// create a mark polygon
	VectorCopy( trace.endpos, verts[0].xyz );
	verts[0].xyz[0] -= 32;
	verts[0].xyz[1] -= 32;
	verts[0].st[0] = 0;
	verts[0].st[1] = 0;
	verts[0].modulate[0] = 255;
	verts[0].modulate[1] = 255;
	verts[0].modulate[2] = 255;
	verts[0].modulate[3] = 255;

	VectorCopy( trace.endpos, verts[1].xyz );
	verts[1].xyz[0] -= 32;
	verts[1].xyz[1] += 32;
	verts[1].st[0] = 0;
	verts[1].st[1] = 1;
	verts[1].modulate[0] = 255;
	verts[1].modulate[1] = 255;
	verts[1].modulate[2] = 255;
	verts[1].modulate[3] = 255;

	VectorCopy( trace.endpos, verts[2].xyz );
	verts[2].xyz[0] += 32;
	verts[2].xyz[1] += 32;
	verts[2].st[0] = 1;
	verts[2].st[1] = 1;
	verts[2].modulate[0] = 255;
	verts[2].modulate[1] = 255;
	verts[2].modulate[2] = 255;
	verts[2].modulate[3] = 255;

	VectorCopy( trace.endpos, verts[3].xyz );
	verts[3].xyz[0] += 32;
	verts[3].xyz[1] -= 32;
	verts[3].st[0] = 1;
	verts[3].st[1] = 0;
	verts[3].modulate[0] = 255;
	verts[3].modulate[1] = 255;
	verts[3].modulate[2] = 255;
	verts[3].modulate[3] = 255;

	trap_R_AddPolyToScene( cgs.media.wakeMarkShader, 4, verts );
}

/*
===============
CG_PlayerDirtPush
===============
*/
qboolean CG_IsTierChargePose(const entityState_t *state) {
	return (state->playerBitFlags & keyTierUp)
		&& (state->legsAnim & ~ANIM_TOGGLEBIT) == ASC_TIER_WINDUP_POSE;
}

void CG_PlayerDirtPush( centity_t *cent, int scale, qboolean once ) {
	vec3_t			start, end;
	trace_t			trace;
	qboolean tierCharge = !once && CG_IsTierChargePose(&cent->currentState);

	if (!once){
		if ( cent->dustTrailTime > cg.time ) {
			return;
		}

		if (tierCharge) {
			cent->dustTrailTime = cg.time + 165;
		} else {
			cent->dustTrailTime += cg_auraModern.integer ? 500 : 250;
			if (cent->dustTrailTime < cg.time) cent->dustTrailTime = cg.time;
		}
	}

	VectorCopy( cent->lerpOrigin, end );
	VectorCopy( cent->lerpOrigin, start );

	if(once){
		end[2] -= 4096;
	}else{
		end[2] -= tierCharge ? 80 : 512;
	}

	CG_Trace(&trace, start, NULL, NULL, end, cent->currentState.number,
		tierCharge ? MASK_SOLID : MASK_PLAYERSOLID);

	if (trace.fraction == 1.0f){
		return;
	}

	VectorCopy( trace.endpos, end );
	end[2] += 8;
	if (tierCharge) {
		int i;
		qhandle_t dust;
		if (trace.startsolid || trace.plane.normal[2] < 0.55f) return;
		dust = trap_R_RegisterShader("celSmokeShader");
		for (i = 0; i < 3; ++i) {
			float angle = random() * 2 * M_PI;
			vec3_t direction, origin, velocity;
			VectorSet(direction, cos(angle), sin(angle), 0);
			VectorMA(end, 12 + random() * 12, direction, origin);
			VectorScale(direction, 32 + random() * 22, velocity);
			velocity[2] = 20 + random() * 18;
			CG_SmokePuff(origin, velocity, 13 + random() * 10,
				0.70f, 0.60f, 0.49f, 0.36f, 610 + random() * 160,
				cg.time, 0, 0, dust);
		}
		return;
	}

	/* Only the repeated aura ground pulse is reduced; one-shot impact and
   landing effects keep their original scale. */
 if(cg_auraModern.integer&&!once)scale=(int)Com_Clamp(1,100,scale*.45f);
 CG_DirtPush(end,trace.plane.normal,scale);
}

/*
===============
CG_AddRefExtEntityWithPowerups

Adds a piece with modifications or duplications for powerups
Also called by CG_Missile for quad rockets, but nobody can tell...
===============
*/
// Prioritize the local fighter and the locked opponent (nearest opponent when unlocked).
qboolean CG_SecondaryFighter(int client) {
	static int frame=-1, count, nearest;
	int i,local=cg.predictedPlayerState.clientNum;
	if (!cg.snap || client<0 || client>=MAX_CLIENTS || cg_largeMapDetail.integer<2 || client==local ||
	    client+1==cg.predictedPlayerState.lockedTarget) return qfalse;
	if (DistanceSquared(cg.refdef.vieworg,cg_entities[client].lerpOrigin)>6000.0f*6000.0f) return qtrue;
    if (frame!=cg.clientFrame) {
		float closest=1e30f;
		frame=cg.clientFrame; count=0; nearest=-1;
		for (i=0;i<cg.snap->numEntities;i++) {
			entityState_t *e=&cg.snap->entities[i];
			vec3_t delta; float d;
			if (e->eType!=ET_PLAYER || e->number!=e->clientNum || e->number==local ||
			    (e->eFlags&EF_NODRAW)) continue;
			VectorSubtract(e->pos.trBase,cg.refdef.vieworg,delta);
			d=DotProduct(delta,delta);
			if (d>2400.0f*2400.0f) continue;
			count++;
			if (d<closest) {closest=d;nearest=e->number;}
		}
	}
	return count>=3 && (cg.predictedPlayerState.lockedTarget>0 || client!=nearest);
}

void CG_AddRefExtEntityWithPowerups( refExtEntity_t *ent, entityState_t *state, int team, qboolean auraAlways ) {
	trap_R_AddRefExtendedEntityToScene( ent );
	if(!auraAlways && !(ent->renderfx & RF_CROWD_LOD)){
		ent->customShader = cgs.media.globalCelLighting;
		trap_R_AddRefExtendedEntityToScene( ent );
	}
}

/*
===============
CG_AddRefEntityWithPowerups

Adds a piece with modifications or duplications for powerups
Also called by CG_Missile for quad rockets, but nobody can tell...
===============
*/
void CG_AddRefEntityWithPowerups( refEntity_t *ent, entityState_t *state, int team, qboolean auraAlways ) {
	trap_R_AddRefEntityToScene( ent );
	if(!auraAlways && !(ent->renderfx & RF_CROWD_LOD)){
		ent->customShader = cgs.media.globalCelLighting;
		trap_R_AddRefEntityToScene( ent );
	}
}


/*
=================
CG_LightVerts
=================
*/
int CG_LightVerts( vec3_t normal, int numVerts, polyVert_t *verts )
{
	int				i, j;
	float			incoming;
	vec3_t			ambientLight;
	vec3_t			lightDir;
	vec3_t			directedLight;

	trap_R_LightForPoint( verts[0].xyz, ambientLight, directedLight, lightDir );

	for (i = 0; i < numVerts; i++) {
		incoming = DotProduct (normal, lightDir);
		if ( incoming <= 0 ) {
			verts[i].modulate[0] = ambientLight[0];
			verts[i].modulate[1] = ambientLight[1];
			verts[i].modulate[2] = ambientLight[2];
			verts[i].modulate[3] = 255;
			continue;
		}
		j = ( ambientLight[0] + incoming * directedLight[0] );
		if ( j > 255 ) {
			j = 255;
		}
		verts[i].modulate[0] = j;

		j = ( ambientLight[1] + incoming * directedLight[1] );
		if ( j > 255 ) {
			j = 255;
		}
		verts[i].modulate[1] = j;

		j = ( ambientLight[2] + incoming * directedLight[2] );
		if ( j > 255 ) {
			j = 255;
		}
		verts[i].modulate[2] = j;

		verts[i].modulate[3] = 255;
	}
	return qtrue;
}

/*
===============
CG_Player
===============
*/
#include "cg_flight_appearance.inc"

/* Avoid building three interpolated meshes and their aura tags for distant
 * fighters outside the view. Events and audio origins run in CG_AddCEntity.
 * Portal/mirror views and weapon attachment poses need all their models. */
static qboolean CG_SkipDistantFighter(const centity_t *cent) {
    static int lastFrame=-1;
    static qboolean portal;
    static float slopeX,slopeY;
    const entityState_t *state=&cent->currentState;
    vec3_t delta;
    float depth;
    int i;
    if(cg_largeMapDetail.integer<2 || !cg_largeMapActive.integer ||
        state->number==cg.snap->ps.clientNum || state->clientNum+1==cg.snap->ps.lockedTarget ||
        state->weaponstate!=WEAPON_READY) return qfalse;
    VectorSubtract(cent->lerpOrigin,cg.refdef.vieworg,delta);
    if(VectorLengthSquared(delta)<6000.0f*6000.0f) return qfalse;
    if(lastFrame!=cg.clientFrame){
        lastFrame=cg.clientFrame;portal=qfalse;
        for(i=0;i<cg.snap->numEntities;i++)
            if(cg.snap->entities[i].eType==ET_PORTAL){portal=qtrue;break;}
        slopeX=tan(cg.refdef.fov_x*M_PI/360.0f);
        slopeY=tan(cg.refdef.fov_y*M_PI/360.0f);
    }
    if(portal || slopeX<=0 || slopeY<=0) return qfalse;
    depth=DotProduct(delta,cg.refdef.viewaxis[0])+2048;
    return depth<0 || fabs(DotProduct(delta,cg.refdef.viewaxis[1]))>depth*slopeX+2048 ||
        fabs(DotProduct(delta,cg.refdef.viewaxis[2]))>depth*slopeY+2048;
}

void CG_Player( centity_t *cent ) {
	clientInfo_t	*ci;
	refEntity_t		legs,torso,head;
	refExtEntity_t	altLegs, altTorso;
	playerState_t	*ps;
	int				clientNum;
	int				renderfx;
	qboolean		shadow;
	float			shadowPlane;
	int				oframes[3],nframes[3];
	float			lerps[3];
	vec3_t			angles[3];
	qboolean		onBodyQue;
	qboolean		firstPersonLocal;
	qboolean		firstPersonCombat;
	qboolean		firstPersonShowLegs;
	qboolean		firstPersonShowTorso;
	qboolean		tierDescending;
	int				tier,health,damageState,damageTextureState,damageModelState;
	int				state,enemyState;
	int				scale;
	float			xyzspeed;
	if(cent->currentState.eFlags & EF_NODRAW) return;
	ps = &cg.snap->ps;
	clientNum = cent->currentState.clientNum;
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ){CG_Error( "Bad clientNum on player entity" );}
	ci = &cgs.clientinfo[clientNum];
	if (cent->currentState.number==clientNum && cg.seatedRider[clientNum])return;
	if (!ci->infoValid || CG_SkipDistantFighter(cent)){return;}
	tierDescending = (cent->currentState.playerBitFlags & keyTierDown)
		&& (cent->currentState.legsAnim & ~ANIM_TOGGLEBIT) == ASC_TIER_WINDUP_POSE;
	if(cg.resetValues){
		ci->damageModelState = 0;
		ci->damageTextureState = 0;
		cg.resetValues = qfalse;
	}
	if(!ci->cameraBackup[2]){
		ci->cameraBackup[0] = cg_thirdPersonAngle.value;
		ci->cameraBackup[1] = cg_thirdPersonHeight.value;
		ci->cameraBackup[2] = cg_thirdPersonRange.value;
		ci->cameraBackup[3] = cg_thirdPersonSlide.value;
	}
	onBodyQue = (cent->currentState.number != cent->currentState.clientNum);
	if(onBodyQue){tier = 0;}
	else{
		tier = cent->currentState.tier;
		ci->tierCurrent = tier;
	}
	if(ci->tierCurrent > ci->tierMax){
		ci->tierMax = ci->tierCurrent;
	}
	renderfx = 0;
	firstPersonLocal =
		cent->currentState.number == ps->clientNum
		&& !cg.renderingThirdPerson;

	firstPersonCombat =
		ps->lockedTarget > 0
		|| ( ps->bitFlags & usingMelee )
		|| ( ps->bitFlags & usingBlock )
		|| ps->weaponstate != WEAPON_READY;

	firstPersonShowLegs =
		!firstPersonLocal
		|| ps->groundEntityNum != ENTITYNUM_NONE
		|| firstPersonCombat;

	firstPersonShowTorso =
		!firstPersonLocal
		|| firstPersonCombat;
	// Measure the players velocity
	xyzspeed = sqrt( cent->currentState.pos.trDelta[0] * cent->currentState.pos.trDelta[0] +
	cent->currentState.pos.trDelta[1] * cent->currentState.pos.trDelta[1] + 
	cent->currentState.pos.trDelta[2] * cent->currentState.pos.trDelta[2]);
	if((cent->currentState.number == ps->clientNum) && ps->powerLevel[plCurrent] <= 1000){scale = 5;
	}else if((cent->currentState.number == ps->clientNum) && ps->powerLevel[plCurrent] <= 5462){scale = 6;
	}else if((cent->currentState.number == ps->clientNum) && ps->powerLevel[plCurrent] <= 10924){scale = 7;
	}else if((cent->currentState.number == ps->clientNum) && ps->powerLevel[plCurrent] <= 16386){scale = 8;
	}else if((cent->currentState.number == ps->clientNum) && ps->powerLevel[plCurrent] <= 21848){scale = 9;
	}else if((cent->currentState.number == ps->clientNum) && ps->powerLevel[plCurrent] <= 27310){scale = 10;
	}else{scale = 11;
	}
	/* Surface ripples have a small footprint even when a distant fighter
     * stays visible. The nearby fighter and lock target retain full effects. */
    if (!CG_SecondaryFighter(clientNum) || DistanceSquared(cg.refdef.vieworg,cent->lerpOrigin)<2400.0f*2400.0f)
        CG_PlayerSplash(cent,10*scale);
	/*
	 * Primera persona corporal: piernas, pies, torso y brazos continúan
	 * visibles. La cabeza se oculta por separado para no envolver la
	 * cámara con cara, pelo o casco.
	 */
	//else if(cg_cameraMode.integer){return;}
	if ((cent->currentState.playerBitFlags & usingZanzoken) || ((cent->currentState.number == ps->clientNum) && (ps->bitFlags & usingZanzoken) && !(ps->bitFlags & isUnconcious) && !(ps->bitFlags & isDead) && !(ps->bitFlags & isCrashed))) {
		return;
	}
	health = ((float)cent->currentState.attackPowerCurrent / (float)cent->currentState.attackPowerTotal) * 100;
	if(health <= 100){damageState = 9;}
	if(health <= 90){damageState = 8;}
	if(health <= 80){damageState = 7;}
	if(health <= 70){damageState = 6;}
	if(health <= 60){damageState = 5;}
	if(health <= 50){damageState = 4;}
	if(health <= 40){damageState = 3;}
	if(health <= 30){damageState = 2;}
	if(health <= 20){damageState = 1;}
	if(health <= 10){damageState = 0;}
	damageModelState = damageTextureState = damageState;
	if(ci->damageModelState && damageModelState > (ci->damageModelState-1) && !ci->tierConfig[tier].damageModelsRevertHealed){
		damageModelState = ci->damageModelState - 1;
	}
	if(ci->damageTextureState && damageTextureState > (ci->damageTextureState-1) && !ci->tierConfig[tier].damageTexturesRevertHealed){
		damageTextureState = ci->damageTextureState - 1;
	}
	ci->damageTextureState = damageTextureState + 1;
	ci->damageModelState = damageModelState + 1;
	CG_PlayerSprites(cent);
	memset( &legs, 0, sizeof(legs) );
	memset( &torso, 0, sizeof(torso) );
	memset( &head, 0, sizeof(head) );
	CG_PlayerAngles( cent, legs.axis, torso.axis, head.axis );
	CG_PlayerAnimation( cent, &legs.oldframe, &legs.frame, &legs.backlerp,
							  &torso.oldframe, &torso.frame, &torso.backlerp,
							  &head.oldframe, &head.frame, &head.backlerp );
	if (!onBodyQue && CG_SecondaryFighter(clientNum)) renderfx |= RF_CROWD_LOD | RF_NOSHADOW;
	shadow = CG_PlayerShadow(cent,&shadowPlane,(renderfx & RF_CROWD_LOD)!=0);
	if (cg_shadows.integer == 3 && shadow && !(renderfx & RF_CROWD_LOD)){
		renderfx |= RF_SHADOW_PLANE;
	}
	renderfx |= RF_LIGHTING_ORIGIN;			// use the same origin for all
	if (cent->currentState.eFlags & EF_ASC_KO_EYES) renderfx |= RF_ASC_KO_EYES;
	legs.hModel = ci->modelDamageState[tier][2][damageModelState];
	legs.customSkin = ci->skinDamageState[tier][2][damageTextureState];
	VectorCopy(cent->lerpOrigin,legs.origin);
	CG_FlightAppearance(cent,&legs,firstPersonLocal,onBodyQue);
	VectorCopy(cent->lerpOrigin,legs.lightingOrigin);
	legs.shadowPlane = shadowPlane;
	legs.renderfx = renderfx;
	if (
		firstPersonLocal
		&& !firstPersonShowLegs
	) {
		legs.renderfx |= RF_THIRD_PERSON;
	}
	VectorCopy (legs.origin, legs.oldorigin);	// don't positionally lerp at all
	memcpy(&altLegs, &legs, sizeof(legs));
	if (!legs.hModel){return;}
	if(ci->fullBodyIQM[tier]){
		int movingOldFrame, movingFrame;
		float movingLerp;
		qboolean charging, blocking, firing, running;
		static skel_t movingLegPose;
		oframes[0]=legs.oldframe; nframes[0]=legs.frame; lerps[0]=1-legs.backlerp;
		oframes[1]=torso.oldframe; nframes[1]=torso.frame; lerps[1]=1-torso.backlerp;
		oframes[2]=head.oldframe; nframes[2]=head.frame; lerps[2]=1-head.backlerp;
		movingOldFrame=oframes[0]; movingFrame=nframes[0]; movingLerp=lerps[0];
		charging=(cent->currentState.weaponstate == WEAPON_CHARGING ||
		          cent->currentState.weaponstate == WEAPON_ALTCHARGING);
		/* Burst fire must retain the stable attack pelvis after charging ends. */
		/* Repeated projectiles use COOLING between shots while the attack
		 * animation continues. State-only detection misses that interval. */
		firing=CG_IQMIsAiming(cent) && !charging;
		blocking=((cent->currentState.torsoAnim & ~ANIM_TOGGLEBIT) == ANIM_BLOCK ||
		          (cent->currentState.torsoAnim & ~ANIM_TOGGLEBIT) == ANIM_SPEED_MELEE_BLOCK ||
		          (cent->currentState.torsoAnim & ~ANIM_TOGGLEBIT) == ANIM_PUSH ||
		          (cent->currentState.torsoAnim & ~ANIM_TOGGLEBIT) == ANIM_DEFLECT);
		running=!blocking && !firing && !charging
			&& (cent->currentState.legsAnim & ~ANIM_TOGGLEBIT) == ANIM_RUN
			&& (cent->currentState.torsoAnim & ~ANIM_TOGGLEBIT) == ANIM_RUN;
		if(running) {
			oframes[1]=oframes[0];
			nframes[1]=nframes[0];
			lerps[1]=lerps[0];
		}
		if(blocking) {
			CG_CombatGuardAxis(cent,legs.axis);
			AxisCopy(legs.axis,altLegs.axis);
		}
		if(firing && !blocking) {
			vec3_t fireAngles;
			VectorClear(fireAngles);
			fireAngles[YAW]=cent->lerpAngles[YAW];
			AnglesToAxis(fireAngles,legs.axis);
			AxisCopy(legs.axis,altLegs.axis);
		}
		/* Dash clips bank and turn the pelvis. While charging a power, use
		 * the authored attack pose for the lower channel as well as the upper
		 * one. This is the same stable stance seen when moving with Shift,
		 * without changing movement speed or the shared gameplay state. */
		if(charging || firing || blocking) {
			oframes[0]=oframes[1]; nframes[0]=nframes[1]; lerps[0]=lerps[1];
		}
		VectorClear(angles[0]); VectorClear(angles[1]); VectorClear(angles[2]);
		/* Aim in the actual body's space, including flight pitch. Stale walking
		 * yaw state must not twist a flying full-body skeleton. */
		{
			vec3_t bodyAngles, aimAngles;
			vec3_t aimAxis[3], inverseBody[3], relativeAxis[3];
			int r, c;
			qboolean attacking;
			attacking = CG_IQMIsAiming(cent);
			vectoangles(legs.axis[0], bodyAngles);
			VectorCopy(bodyAngles, aimAngles);
			if(blocking) {
				/* Do not reapply the movement-derived torso yaw to a guard
				 * whose entire body already faces the aiming direction. */
				aimAngles[YAW]=cent->lerpAngles[YAW];
				aimAngles[PITCH]=bodyAngles[PITCH];
			} else if(attacking) {
				aimAngles[YAW] = cent->lerpAngles[YAW];
				aimAngles[PITCH] = cent->lerpAngles[PITCH];
			} else if(!(cent->currentState.playerBitFlags & usingFlight)) {
				aimAngles[YAW] = cent->pe.torso.yawAngle;
			}
			AnglesToAxis(aimAngles, aimAxis);
			for(r=0;r<3;r++) for(c=0;c<3;c++) inverseBody[r][c]=legs.axis[c][r];
			MatrixMultiply(aimAxis,inverseBody,relativeAxis);
			vectoangles(relativeAxis[0],angles[1]);
			angles[1][YAW]=AngleSubtract(angles[1][YAW],0);
			angles[1][PITCH]=AngleSubtract(angles[1][PITCH],0);
			if(angles[1][YAW]>70) angles[1][YAW]=70;
			if(angles[1][YAW]<-70) angles[1][YAW]=-70;
			if(angles[1][PITCH]>50) angles[1][PITCH]=50;
			if(angles[1][PITCH]<-50) angles[1][PITCH]=-50;
			angles[1][ROLL]=0;
			if(blocking || running) {
				VectorClear(angles[1]);
				VectorClear(cent->pe.iqmAimAngles);
				cent->pe.iqmAimInitialized=qtrue;
			} else if(!cent->pe.iqmAimInitialized) {
				VectorCopy(angles[1],cent->pe.iqmAimAngles);
				cent->pe.iqmAimInitialized=qtrue;
			} else {
				float fraction=cg.frametime*0.015f;
				if(fraction>1) fraction=1;
				if(fraction<0) fraction=0;
				for(r=0;r<3;r++) cent->pe.iqmAimAngles[r]+=fraction*AngleSubtract(angles[1][r],cent->pe.iqmAimAngles[r]);
			}
			VectorCopy(cent->pe.iqmAimAngles,angles[1]);
			{
				static int nextLog[MAX_CLIENTS];
				char debug[8];
				trap_Cvar_VariableStringBuffer("cg_iqmAimDebug",debug,sizeof(debug));
				if(atoi(debug) && cg.time>=nextLog[clientNum]) {
					nextLog[clientNum]=cg.time+500;
					CG_Printf("IQM_AIM client=%d active=%d weapon=%d anim=%d/%d frames=%d/%d body=%.1f,%.1f aim=%.1f,%.1f correction=%.1f,%.1f velocity=%.1f,%.1f\n",
						clientNum,attacking,cent->currentState.weaponstate,
						cent->currentState.legsAnim & ~ANIM_TOGGLEBIT,cent->currentState.torsoAnim & ~ANIM_TOGGLEBIT,
						legs.frame,torso.frame,bodyAngles[PITCH],bodyAngles[YAW],
						aimAngles[PITCH],aimAngles[YAW],angles[1][PITCH],angles[1][YAW],
						cent->currentState.pos.trDelta[0],cent->currentState.pos.trDelta[1]);
				}
			}
		}
		angles[2][PITCH]=0;
		/* Keep the full-body IQM head aligned with the torso in yaw. */
		angles[2][YAW]=0;
		if(!trap_R_SetBlendPose(&altLegs.skel,altLegs.hModel,oframes,nframes,lerps,angles)) return;
		if(charging && !blocking && (movingOldFrame!=oframes[0] || movingFrame!=nframes[0] ||
		                movingLerp!=lerps[0])) {
			/* Sample the original movement clip separately. Its pelvis is
			 * deliberately discarded; only the thigh subtrees are transferred. */
			oframes[0]=movingOldFrame; nframes[0]=movingFrame; lerps[0]=movingLerp;
			if(trap_R_SetBlendPose(&movingLegPose,altLegs.hModel,oframes,nframes,lerps,angles))
				CG_IQMMixMovingLegs(&altLegs.skel,&movingLegPose);
		}
		altLegs.renderfx |= RF_SKEL;
		/* A continuous mesh cannot hide just the head in first person yet. */
		if(firstPersonLocal) altLegs.renderfx |= RF_THIRD_PERSON;
		cent->pe.legsRef=altLegs;
		cent->pe.torsoRef=altLegs;
		cent->pe.headRef=altLegs;
		CG_CachePlayerPose(cent);
		CG_AddRefExtEntityWithPowerups(&altLegs,&cent->currentState,ci->team,ci->auraConfig[tier]->auraAlways);
		{
			orientation_t pivot;
			if(CG_GetTagOrientationFromPlayerEntity(cent,"tag_head",&pivot)) {
				VectorCopy(pivot.origin,head.origin);
				AxisCopy(pivot.axis,head.axis);
				CG_BreathPuffs(cent,&head);
				CG_BubblesTrail(cent,&head);
			}
		}
		if(onBodyQue) return;
		CG_AddPlayerWeapon(&legs,NULL,cent,ci->team);
		CG_PlayerPowerups(cent,&legs);
	}
	else if(ci->usingMD4==qtrue){
		memcpy(&altTorso, &torso, sizeof(torso));
		oframes[0] = altLegs.oldframe;
		oframes[1] = altTorso.oldframe;
		oframes[2] = oframes[1];
		nframes[0] = altLegs.frame;
		nframes[1] = altTorso.frame;
		nframes[2] = nframes[1];
		lerps[0] = 1.0 - altLegs.backlerp;
		lerps[1] = 1.0 - altTorso.backlerp;
		lerps[2] = lerps[1];
		angles[0][PITCH] = 0;
		angles[0][YAW] = 0;
		angles[0][ROLL] = 0;
		angles[1][PITCH] = cent->pe.torso.pitchAngle - cent->pe.legs.pitchAngle;
		angles[1][YAW] = cent->pe.torso.yawAngle - cent->pe.legs.yawAngle;
		angles[1][ROLL] = 0;
		angles[2][PITCH] = cent->lerpAngles[PITCH];
		if ( CG_NeutralRestPose(cent) ) angles[2][PITCH] = 0;
		angles[2][YAW] = AngleSubtract(cent->pe.freeMoveYawValid ? cent->pe.freeMoveYaw : cent->lerpAngles[YAW], cent->pe.legs.yawAngle);
		angles[2][ROLL] = 0;
		trap_R_SetBlendPose(&altLegs.skel,altLegs.hModel,oframes,nframes,lerps,angles);
		altLegs.renderfx |= RF_SKEL;
		memcpy( &(cent->pe.legsRef ), &legs , sizeof(refEntity_t));
		CG_CachePlayerPose(cent);
		CG_BreathPuffs(cent,&legs);
		CG_BubblesTrail(cent,&legs);
		CG_AddRefExtEntityWithPowerups( &altLegs, &cent->currentState, ci->team, ci->auraConfig[tier]->auraAlways );
		CG_AddPlayerWeaponMD4(&altLegs,NULL,cent,ci->team);
		CG_PlayerPowerups(cent,&legs);
	}
	else{
		torso.hModel = ci->modelDamageState[tier][1][damageModelState];
		torso.customSkin = ci->skinDamageState[tier][1][damageTextureState];
		if(!torso.hModel){return;}
		VectorCopy( cent->lerpOrigin, torso.lightingOrigin );
		//CG_PositionRotatedEntityOnTag( &torso, &legs, ci->legsModel, "tag_torso");
		CG_PositionRotatedEntityOnTag( &torso, &legs, legs.hModel, "tag_torso");
		torso.shadowPlane = shadowPlane;
		torso.renderfx = renderfx;
		if (
			firstPersonLocal
			&& !firstPersonShowTorso
		) {
			torso.renderfx |= RF_THIRD_PERSON;
		}
		head.hModel = ci->modelDamageState[tier][0][damageModelState];
		head.customSkin = ci->skinDamageState[tier][0][damageTextureState];
		if(!head.hModel){return;}
		VectorCopy( cent->lerpOrigin, head.lightingOrigin );
		CG_PositionRotatedEntityOnTag( &head, &torso, torso.hModel, "tag_head");
		head.shadowPlane = shadowPlane;
		head.renderfx = renderfx;
		if ( firstPersonLocal ) {
			head.renderfx |= RF_THIRD_PERSON;
		}
		CG_AddRefEntityWithPowerups( &legs, &cent->currentState, ci->team, ci->auraConfig[tier]->auraAlways );
		CG_AddRefEntityWithPowerups( &torso, &cent->currentState, ci->team, ci->auraConfig[tier]->auraAlways );
		CG_AddRefEntityWithPowerups( &head, &cent->currentState, ci->team, ci->auraConfig[tier]->auraAlways );
		CG_BreathPuffs(cent,&head);
		CG_BubblesTrail(cent,&head);
		memcpy( &(cent->pe.headRef ), &head , sizeof(refEntity_t));
		memcpy( &(cent->pe.torsoRef), &torso, sizeof(refEntity_t));
		memcpy( &(cent->pe.legsRef ), &legs , sizeof(refEntity_t));
		CG_CachePlayerPose(cent);
		if(onBodyQue){return;}
		CG_AddPlayerWeapon(&torso,NULL,cent,ci->team);
		CG_PlayerPowerups(cent,&torso);
	}
	/* A descent stays quiet even on forms with an always-on aura. */
	if (!tierDescending
		&& ((cent->currentState.eFlags & EF_AURA) || (cent->currentState.playerBitFlags & usingSoar)
			|| CG_TierQuickActive(cent)
			|| (ci->auraConfig[tier]->auraAlways
				&& (tier != 0 || !CG_IsTierChargePose(&cent->currentState))))) {
		CG_AuraStart(cent);
		if(!xyzspeed && (!(renderfx & RF_CROWD_LOD) || DistanceSquared(cg.refdef.vieworg,cent->lerpOrigin)<2400.0f*2400.0f))
            CG_PlayerDirtPush(cent,scale,qfalse);
		if(ps->powerLevel[plCurrent] == ps->powerLevel[plMaximum] && ps->bitFlags & usingAlter){
			CG_AddEarthquake(cent->lerpOrigin, 400, 1, 1, 1, 25);
		}
	}
	else{CG_AuraEnd(cent);}
	CG_AddAuraToScene(cent);
	CG_DrawBlastGuard(cent);
	if(ps->timers[tmKnockback]){
		if(ps->timers[tmKnockback] > 0){
			trap_S_StartSound(cent->lerpOrigin,ENTITYNUM_NONE,CHAN_BODY,cgs.media.knockbackSound);
			trap_S_AddLoopingSound(cent->currentState.number,cent->lerpOrigin,vec3_origin,cgs.media.knockbackLoopSound);
		}
		return;
	}
	if(!tierDescending && ci->auraConfig[tier]->showLightning){CG_LightningEffect(cent->lerpOrigin, ci, tier);}
	if(!tierDescending && ci->auraConfig[tier]->showLightning && ps->bitFlags & usingMelee){CG_BigLightningEffect(cent->lerpOrigin);}
}
qboolean CG_GetTagOrientationFromPlayerEntityHeadModel( centity_t *cent, char *tagName, orientation_t *tagOrient ) {
	int				i, clientNum;
	orientation_t	lerped;
	vec3_t			tempAxis[3];
	playerEntity_t	*pe;

	if ( cent->currentState.eType != ET_PLAYER ) {
		return qfalse;
	}

	if ( !tagName[0] ) {
		return qfalse;
	}

	// The client number is stored in clientNum.  It can't be derived
	// from the entity number, because a single client may have
	// multiple corpses on the level using the same clientinfo
	clientNum = cent->currentState.clientNum;
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
		CG_Error( "Bad clientNum on player entity" );
	}
	
	// It is possible to see corpses from disconnected players that may
	// not have valid clientinfo
	if ( !cgs.clientinfo[clientNum].infoValid ) {
		return qfalse;
	}

	// HACK: Use this copy, which is sure to be stored correctly, unlike
	//       reading it from cg_entities, which tends to clear out its
	//       fields every now and then. WTF?!
	pe = &playerInfoDuplicate[clientNum];
	if(cgs.clientinfo[clientNum].fullBodyIQM[CG_PlayerModelTier(cent)]) {
		char fullTag[32];
		if(!Q_strncmp(tagName,"tag_aura",8)) Com_sprintf(fullTag,sizeof(fullTag),"head_%s",tagName);
		else Q_strncpyz(fullTag,tagName,sizeof(fullTag));
		return CG_GetTagOrientationFromPlayerEntity(cent,fullTag,tagOrient);
	}
	
	// Prepare the destination orientation_t
	AxisClear( tagOrient->axis );
	/*
	if(cgs.clientinfo[clientNum].usingMD4) {
		Com_Printf("Trying to get an zMesh Tag called %s!\n", tagName);
	}
	*/

	// Try to find the tag and return its coordinates
	if ( trap_R_LerpTag( &lerped, pe->headRef.hModel, pe->head.oldFrame, pe->head.frame, 1.0 - pe->head.backlerp, tagName ) ) {
		VectorCopy( pe->headRef.origin, tagOrient->origin );
		for ( i = 0 ; i < 3 ; i++ ) {
			VectorMA( tagOrient->origin, lerped.origin[i], pe->headRef.axis[i], tagOrient->origin );
		}
		//Com_Printf("Found tag %s\n", tagName);
		MatrixMultiply( tagOrient->axis, lerped.axis, tempAxis );
		MatrixMultiply( tempAxis, pe->headRef.axis, tagOrient->axis );

		return qtrue;
	} else if(pe->legsRef.renderfx & RF_SKEL) {
		//Com_Printf("Trying to get an zMesh Tag\n");
		/*for(i=0;i<pe->legsRef.skel.numBones;i++)
		{
			if(!strcmp(pe->headRef.skel.bones[i].name,tagName))
			{
				VectorCopy(pe->headRef.skel.bones[i].origin,lerped.origin);
				VectorCopy(pe->headRef.skel.bones[i].axis[0],lerped.axis[0]);
				VectorCopy(pe->headRef.skel.bones[i].axis[1],lerped.axis[1]);
				VectorCopy(pe->headRef.skel.bones[i].axis[2],lerped.axis[2]);
			}
		}
		VectorCopy( pe->headRef.origin, tagOrient->origin );
		for ( i = 0 ; i < 3 ; i++ ) {
			VectorMA( tagOrient->origin, lerped.origin[i], pe->headRef.axis[i], tagOrient->origin );
		}

		MatrixMultiply( tagOrient->axis, lerped.axis, tempAxis );
		MatrixMultiply( tempAxis, pe->headRef.axis, tagOrient->axis );
		return qtrue;*/
	}

	// If we didn't find the tag, return false
	return qfalse;
}


qboolean CG_GetTagOrientationFromPlayerEntityTorsoModel( centity_t *cent, char *tagName, orientation_t *tagOrient ) {
	int				i, clientNum;
	orientation_t	lerped;
	vec3_t			tempAxis[3];
	playerEntity_t	*pe;

	if ( cent->currentState.eType != ET_PLAYER ) {
		return qfalse;
	}

	if ( !tagName[0] ) {
		return qfalse;
	}

	// The client number is stored in clientNum.  It can't be derived
	// from the entity number, because a single client may have
	// multiple corpses on the level using the same clientinfo
	clientNum = cent->currentState.clientNum;
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
		CG_Error( "Bad clientNum on player entity" );
	}
	
	// It is possible to see corpses from disconnected players that may
	// not have valid clientinfo
	if ( !cgs.clientinfo[clientNum].infoValid ) {
		return qfalse;
	}

	// HACK: Use this copy, which is sure to be stored correctly, unlike
	//       reading it from cg_entities, which tends to clear out its
	//       fields every now and then. WTF?!
	pe = &playerInfoDuplicate[clientNum];
	if(cgs.clientinfo[clientNum].fullBodyIQM[CG_PlayerModelTier(cent)])
		return CG_GetTagOrientationFromPlayerEntity(cent,tagName,tagOrient);
	
	// Prepare the destination orientation_t
	AxisClear( tagOrient->axis );

	// Try to find the tag and return its coordinates
	if ( trap_R_LerpTag( &lerped, pe->torsoRef.hModel, pe->torso.oldFrame, pe->torso.frame, 1.0 - pe->torso.backlerp, tagName ) ) {
		VectorCopy( pe->torsoRef.origin, tagOrient->origin );
		for ( i = 0 ; i < 3 ; i++ ) {
			VectorMA( tagOrient->origin, lerped.origin[i], pe->torsoRef.axis[i], tagOrient->origin );
		}

		MatrixMultiply( tagOrient->axis, lerped.axis, tempAxis );
		MatrixMultiply( tempAxis, pe->torsoRef.axis, tagOrient->axis );

		return qtrue;
	}/* else if(pe->torsoRef.renderfx & RF_SKEL) {
		for(i=0;i<pe->torsoRef.skel.numBones;i++)
		{
			if(!strcmp(pe->torsoRef.skel.bones[i].name,tagName))
			{
				VectorCopy(pe->torsoRef.skel.bones[i].origin,lerped.origin);
				VectorCopy(pe->torsoRef.skel.bones[i].axis[0],lerped.axis[0]);
				VectorCopy(pe->torsoRef.skel.bones[i].axis[1],lerped.axis[1]);
				VectorCopy(pe->torsoRef.skel.bones[i].axis[2],lerped.axis[2]);
			}
		}
		VectorCopy( pe->headRef.origin, tagOrient->origin );
		for ( i = 0 ; i < 3 ; i++ ) {
			VectorMA( tagOrient->origin, lerped.origin[i], pe->headRef.axis[i], tagOrient->origin );
		}

		MatrixMultiply( tagOrient->axis, lerped.axis, tempAxis );
		MatrixMultiply( tempAxis, pe->headRef.axis, tagOrient->axis );
		return qtrue;
	}*/

	// If we didn't find the tag, return false
	return qfalse;
}

qboolean CG_GetTagOrientationFromPlayerEntityLegsModel( centity_t *cent, char *tagName, orientation_t *tagOrient ) {
	int				i, clientNum;
	orientation_t	lerped;
	vec3_t			tempAxis[3];
	playerEntity_t	*pe;

	if ( cent->currentState.eType != ET_PLAYER ) {
		return qfalse;
	}

	if ( !tagName[0] ) {
		return qfalse;
	}

	// The client number is stored in clientNum.  It can't be derived
	// from the entity number, because a single client may have
	// multiple corpses on the level using the same clientinfo
	clientNum = cent->currentState.clientNum;
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
		CG_Error( "Bad clientNum on player entity" );
	}
	
	// It is possible to see corpses from disconnected players that may
	// not have valid clientinfo
	if ( !cgs.clientinfo[clientNum].infoValid ) {
		return qfalse;
	}

	// HACK: Use this copy, which is sure to be stored correctly, unlike
	//       reading it from cg_entities, which tends to clear out its
	//       fields every now and then. WTF?!
	pe = &playerInfoDuplicate[clientNum];
	if(cgs.clientinfo[clientNum].fullBodyIQM[CG_PlayerModelTier(cent)]) {
		char fullTag[32];
		if(!Q_strncmp(tagName,"tag_aura",8)) Com_sprintf(fullTag,sizeof(fullTag),"lower_%s",tagName);
		else Q_strncpyz(fullTag,tagName,sizeof(fullTag));
		return CG_GetTagOrientationFromPlayerEntity(cent,fullTag,tagOrient);
	}
	
	// Prepare the destination orientation_t
	AxisClear( tagOrient->axis );

	// Try to find the tag and return its coordinates
	if ( trap_R_LerpTag( &lerped, pe->legsRef.hModel, pe->legs.oldFrame, pe->legs.frame, 1.0 - pe->legs.backlerp, tagName ) ) {
		VectorCopy( pe->legsRef.origin, tagOrient->origin );
		for ( i = 0 ; i < 3 ; i++ ) {
			VectorMA( tagOrient->origin, lerped.origin[i], pe->legsRef.axis[i], tagOrient->origin );
		}

		MatrixMultiply( tagOrient->axis, lerped.axis, tempAxis );
		MatrixMultiply( tempAxis, pe->legsRef.axis, tagOrient->axis );

		return qtrue;
	}/* else if(pe->legsRef.renderfx & RF_SKEL) {
		for(i=0;i<pe->legsRef.skel.numBones;i++)
		{
			if(!strcmp(pe->legsRef.skel.bones[i].name,tagName))
			{
				VectorCopy(pe->legsRef.skel.bones[i].origin,lerped.origin);
				VectorCopy(pe->legsRef.skel.bones[i].axis[0],lerped.axis[0]);
				VectorCopy(pe->legsRef.skel.bones[i].axis[1],lerped.axis[1]);
				VectorCopy(pe->legsRef.skel.bones[i].axis[2],lerped.axis[2]);
			}
		}
		VectorCopy( pe->headRef.origin, tagOrient->origin );
		for ( i = 0 ; i < 3 ; i++ ) {
			VectorMA( tagOrient->origin, lerped.origin[i], pe->headRef.axis[i], tagOrient->origin );
		}

		MatrixMultiply( tagOrient->axis, lerped.axis, tempAxis );
		MatrixMultiply( tempAxis, pe->headRef.axis, tagOrient->axis );
		return qtrue;
	}*/

	// If we didn't find the tag, return false
	return qfalse;
}

/*
===============
CG_GetTagOrientationFromPlayerEntity

If the entity in question is of the type CT_PLAYER, this gets the orientation of a tag on the player's model
and stores it in tagOrient. If the entity is of a different type, the tag is not found, or the model is on
the bodyQue and belongs to a disconnected client with invalid clientInfo, false is returned. In other cases
true is returned.
===============
*/
qboolean CG_GetTagOrientationFromPlayerEntity( centity_t *cent, char *tagName, orientation_t *tagOrient ) {
	int client, bone, axis;
	refExtEntity_t *ref;
	client=cent->currentState.clientNum;
	if(client>=0 && client<MAX_CLIENTS && cgs.clientinfo[client].fullBodyIQM[CG_PlayerModelTier(cent)]) {
		if(cent->currentState.eType!=ET_PLAYER || !cgs.clientinfo[client].infoValid) return qfalse;
		/* Use the preserved render copy first. CG_Player keeps the IQM skeleton
		 * here specifically because cent->pe can be cleared between entity and
		 * effect passes; the charge orb and beam must resolve the same tag. */
		ref=&playerInfoDuplicate[client].legsRef;
		if(!(ref->renderfx & RF_SKEL)) ref=&cent->pe.legsRef;
		/* One-piece IQMs often do not contain the legacy tag_flash/tag_hand
		 * attachment requested by weapon graphics. Prefer the requested bone,
		 * then the common IQM weapon attachment. Some render paths query the
		 * snapshot entity while the skinned refEntity is on the predicted copy;
		 * in that case use a stable hand-area point relative to the player. */
		if(ref->renderfx & RF_SKEL) {
			for(bone=0;bone<ref->skel.numBones;bone++) {
				if(!tagName || Q_stricmp(ref->skel.bones[bone].name,tagName)) continue;
				VectorCopy(ref->origin,tagOrient->origin);
				for(axis=0;axis<3;axis++) VectorMA(tagOrient->origin,ref->skel.bones[bone].origin[axis],ref->axis[axis],tagOrient->origin);
				MatrixMultiply(ref->skel.bones[bone].axis,ref->axis,tagOrient->axis);
				return qtrue;
			}
			if(tagName && Q_stricmp(tagName,"tag_weapon")) {
				for(bone=0;bone<ref->skel.numBones;bone++) {
					if(Q_stricmp(ref->skel.bones[bone].name,"tag_weapon")) continue;
					VectorCopy(ref->origin,tagOrient->origin);
					for(axis=0;axis<3;axis++) VectorMA(tagOrient->origin,ref->skel.bones[bone].origin[axis],ref->axis[axis],tagOrient->origin);
					MatrixMultiply(ref->skel.bones[bone].axis,ref->axis,tagOrient->axis);
					return qtrue;
				}
			}
		}
		/* Keep beam/charge visuals alive even when the refEntity is not skinned
		 * yet (or the IQM has no conventional weapon tag). The origin is feet-
		 * based in this engine, so offset to the character's forward hand area. */
		VectorCopy(cent->lerpOrigin,tagOrient->origin);
		AnglesToAxis(cent->lerpAngles,tagOrient->axis);
		VectorMA(tagOrient->origin,20.0f,tagOrient->axis[2],tagOrient->origin);
		VectorMA(tagOrient->origin,12.0f,tagOrient->axis[0],tagOrient->origin);
		return qtrue;
	}
	if ( CG_GetTagOrientationFromPlayerEntityTorsoModel( cent, tagName, tagOrient ))
		return qtrue;
	if ( CG_GetTagOrientationFromPlayerEntityHeadModel( cent, tagName, tagOrient ))
		return qtrue;
	if ( CG_GetTagOrientationFromPlayerEntityLegsModel( cent, tagName, tagOrient ))
		return qtrue;

	return qfalse;

/*
	int				i, clientNum;
	orientation_t	lerped;
	vec3_t			tempAxis[3];
	playerEntity_t	*pe;

	if ( cent->currentState.eType != ET_PLAYER ) {
		return qfalse;
	}

	if ( !tagName[0] ) {
		return qfalse;
	}

	// The client number is stored in clientNum.  It can't be derived
	// from the entity number, because a single client may have
	// multiple corpses on the level using the same clientinfo
	clientNum = cent->currentState.clientNum;
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
		CG_Error( "Bad clientNum on player entity" );
	}
	
	// It is possible to see corpses from disconnected players that may
	// not have valid clientinfo
	if ( !cgs.clientinfo[clientNum].infoValid ) {
		return qfalse;
	}

	// HACK: Use this copy, which is sure to be stored correctly, unlike
	//       reading it from cg_entities, which tends to clear out its
	//       fields every now and then. WTF?!
	pe = &playerInfoDuplicate[clientNum];
	
	// Prepare the destination orientation_t
	AxisClear( tagOrient->axis );

	// Step through the sections of the model to find which one holds the tag, and calculate the orientation_t
	if ( trap_R_LerpTag( &lerped, pe->torsoRef.hModel, pe->torso.oldFrame, pe->torso.frame, 1.0 - pe->torso.backlerp, tagName ) ) {
		VectorCopy( pe->torsoRef.origin, tagOrient->origin );
		for ( i = 0 ; i < 3 ; i++ ) {
			VectorMA( tagOrient->origin, lerped.origin[i], pe->torsoRef.axis[i], tagOrient->origin );
		}

		MatrixMultiply( tagOrient->axis, lerped.axis, tempAxis );
		MatrixMultiply( tempAxis, pe->torsoRef.axis, tagOrient->axis );

		return qtrue;
	}
	if ( trap_R_LerpTag( &lerped, pe->headRef.hModel, pe->head.oldFrame, pe->head.frame, 1.0 - pe->head.backlerp, tagName ) ) {
		VectorCopy( pe->headRef.origin, tagOrient->origin );
		for ( i = 0 ; i < 3 ; i++ ) {
			VectorMA( tagOrient->origin, lerped.origin[i], pe->headRef.axis[i], tagOrient->origin );
		}

		MatrixMultiply( tagOrient->axis, lerped.axis, tempAxis );
		MatrixMultiply( tempAxis, pe->headRef.axis, tagOrient->axis );

		return qtrue;
	}
	if ( trap_R_LerpTag( &lerped, pe->legsRef.hModel, pe->legs.oldFrame, pe->legs.frame, 1.0 - pe->legs.backlerp, tagName ) ) {
		VectorCopy( pe->legsRef.origin, tagOrient->origin );
		for ( i = 0 ; i < 3 ; i++ ) {
			VectorMA( tagOrient->origin, lerped.origin[i], pe->legsRef.axis[i], tagOrient->origin );
		}

		MatrixMultiply( tagOrient->axis, lerped.axis, tempAxis );
		MatrixMultiply( tempAxis, pe->legsRef.axis, tagOrient->axis );

		return qtrue;
	}

	// If we didn't find the tag in any of the model's parts, return false
	return qfalse;
*/

}


//=====================================================================

/*
===============
CG_ResetPlayerEntity

A player just came into view or teleported, so reset all animation info
===============
*/
void CG_ResetPlayerEntity( centity_t *cent ) {
	cent->tierQuickUntil = 0;
	cent->pe.freeMoveYawValid = qfalse;
	cent->errorTime = -99999;		// guarantee no error decay added
	cent->extrapolated = qfalse;	

	CG_ClearLerpFrame( &cgs.clientinfo[ cent->currentState.clientNum ], &cent->pe.legs, cent->currentState.legsAnim );
	CG_ClearLerpFrame( &cgs.clientinfo[ cent->currentState.clientNum ], &cent->pe.torso, cent->currentState.torsoAnim );

	BG_EvaluateTrajectory( &cent->currentState, &cent->currentState.pos, cg.time, cent->lerpOrigin );
	BG_EvaluateTrajectory( &cent->currentState, &cent->currentState.apos, cg.time, cent->lerpAngles );

	VectorCopy( cent->lerpOrigin, cent->rawOrigin );
	VectorCopy( cent->lerpAngles, cent->rawAngles );

	memset( &cent->pe.legs, 0, sizeof( cent->pe.legs ) );
	cent->pe.legs.yawAngle = cent->rawAngles[YAW];
	cent->pe.legs.yawing = qfalse;
	cent->pe.legs.pitchAngle = 0;
	cent->pe.legs.pitching = qfalse;

	memset( &cent->pe.torso, 0, sizeof( cent->pe.legs ) );
	cent->pe.torso.yawAngle = cent->rawAngles[YAW];
	cent->pe.torso.yawing = qfalse;
	cent->pe.torso.pitchAngle = cent->rawAngles[PITCH];
	cent->pe.torso.pitching = qfalse;

	if ( cg_debugPosition.integer ) {
		CG_Printf("%i ResetPlayerEntity yaw=%i\n", cent->currentState.number, cent->pe.torso.yawAngle );
	}
}

void CG_SpawnLightSpeedGhost( centity_t *cent ) {
	if (random() < 0.2){
		trap_S_StartSound( cent->lerpOrigin, ENTITYNUM_NONE, CHAN_BODY, cgs.media.lightspeedSound1 );
	}else if (random() < 0.4){
		trap_S_StartSound( cent->lerpOrigin, ENTITYNUM_NONE, CHAN_BODY, cgs.media.lightspeedSound2 );
	}else if (random() < 0.6){
		trap_S_StartSound( cent->lerpOrigin, ENTITYNUM_NONE, CHAN_BODY, cgs.media.lightspeedSound3 );
	}else if ( random() < 0.8){
		trap_S_StartSound( cent->lerpOrigin, ENTITYNUM_NONE, CHAN_BODY, cgs.media.lightspeedSound4 );
	} else {
		trap_S_StartSound( cent->lerpOrigin, ENTITYNUM_NONE, CHAN_BODY, cgs.media.lightspeedSound5 );
	}
}
