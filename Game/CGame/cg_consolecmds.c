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
// cg_consolecmds.c -- text commands typed in at the local console, or
// executed by a key binding

#include "cg_local.h"
#include "../Game/bg_shuttle.h"
#include "../UI/ui_shared.h"
#ifdef MISSIONPACK
extern menuDef_t *menuScoreboard;
#endif



void CG_TargetCommand_f( void ) {
	int		targetNum;
	char	test[4];

	targetNum = CG_CrosshairPlayer();
	if (!targetNum ) {
		return;
	}

	trap_Argv( 1, test, 4 );
	trap_SendConsoleCommand( va( "gc %i %i", targetNum, atoi( test ) ) );
}



/*
=================
CG_SizeUp_f

Keybinding command
=================
*/
static void CG_SizeUp_f (void) {
	trap_Cvar_Set("cg_viewsize", va("%i",(int)(cg_viewsize.integer+10)));
}


/*
=================
CG_SizeDown_f

Keybinding command
=================
*/
static void CG_SizeDown_f (void) {
	trap_Cvar_Set("cg_viewsize", va("%i",(int)(cg_viewsize.integer-10)));
}


/*
=============
CG_Viewpos_f

Debugging command to print the current position
=============
*/
static void CG_Viewpos_f (void) {
	CG_Printf ("(%i %i %i) : %i\n", (int)cg.refdef.vieworg[0],
		(int)cg.refdef.vieworg[1], (int)cg.refdef.vieworg[2], 
		(int)cg.refdefViewAngles[YAW]);
}


static void CG_ScoresDown_f( void ) {

	// JUHOX: toggle lens flare editor move mode
#if MAPLENSFLARES
	if (cgs.editMode == EM_mlf) {
		if (
			cg.lfEditor.selectedLFEnt &&
			cg.lfEditor.cmdMode == LFECM_main &&
			cg.lfEditor.editMode > LFEEM_none
		) {
			CG_SetLFEdMoveMode(!cg.lfEditor.moveMode);
		}
		return;
	}
#endif

#ifdef MISSIONPACK
		CG_BuildSpectatorString();
#endif
	if ( cg.scoresRequestTime == 0 || cg.time < cg.scoresRequestTime
		|| cg.scoresRequestTime + 2000 < cg.time ) {
		// the scores are more than two seconds out of data,
		// so request new ones
		cg.scoresRequestTime = cg.time;
		trap_SendClientCommand( "score" );

		// leave the current scores up if they were already
		// displayed, but if this is the first hit, clear them out
		if ( !cg.showScores ) {
			cg.showScores = qtrue;
		}
	} else {
		// show the cached contents even if they just pressed if it
		// is within two seconds
		cg.showScores = qtrue;
	}
	if (cg.showScores) trap_Cvar_Set("cl_ascScoreInput","1");
}

static void CG_ScoresUp_f( void ) {
	trap_Cvar_Set("cl_ascScoreInput","0");
	if ( cg.showScores ) {
		cg.showScores = qfalse;
		cg.scoreFadeTime = cg.time;
	}
}


/*
=================
JUHOX: CG_SaveLensFlareEntities_f
=================
*/
#if MAPLENSFLARES
static void CG_SaveLensFlareEntities_f(void) {
	char mapname[256];
	char name[256];
	fileHandle_t f;
	int i;
	int n;

	if (cgs.editMode != EM_mlf) return;

	trap_Cvar_VariableStringBuffer("mapname", mapname, sizeof(mapname));
	Com_sprintf(name, sizeof(name), "maps/%s.lfe", mapname);

	trap_FS_FOpenFile(name, &f, FS_WRITE);
	if (!f) {
		CG_Printf(CG_LocalizedText("Could not create '%s'\n"), name);
		return;
	}
	CG_Printf(CG_LocalizedText("writing '%s'...\n"), name);

	n = 0;
	for (i = 0; i < cgs.numLensFlareEntities; i++) {
		const lensFlareEntity_t* lfent;
		char buf[512];
		char lockOption[16];
		char lightRadius[16];

		lfent = &cgs.lensFlareEntities[i];
		if (!lfent->lfeff) continue;

		if (lfent->lock) {
			Com_sprintf(lockOption, sizeof(lockOption), "mv %d ", lfent->lock->currentState.number);
		}
		else {
			lockOption[0] = 0;
		}

		if (lfent->lightRadius > 1) {
			Com_sprintf(lightRadius, sizeof(lightRadius), "lr %f ", lfent->lightRadius);
		}
		else {
			lightRadius[0] = 0;
		}

		Com_sprintf(
			buf, sizeof(buf), "{ %s %f %f %f %f %f %f %f %f %s%s}\n",
			lfent->lfeff->name,
			lfent->origin[0], lfent->origin[1], lfent->origin[2],
			lfent->radius,
			lfent->dir[0], lfent->dir[1], lfent->dir[2],
			lfent->angle,
			lockOption, lightRadius
		);
		trap_FS_Write(buf, strlen(buf), f);

		n++;
	}
	trap_FS_FCloseFile(f);

	CG_Printf(CG_LocalizedText("%d lens flare entities saved\n"), n);
}
#endif

/*
=================
JUHOX: CG_RevertLensFlareEntities_f
=================
*/
#if MAPLENSFLARES
static void CG_RevertLensFlareEntities_f(void) {
	if (cgs.editMode != EM_mlf) return;

	CG_LoadLensFlareEntities();
}
#endif

/*
=================
JUHOX: CG_UpdateLensFlares_f
=================
*/
#if MAPLENSFLARES
static void CG_UpdateLensFlares_f(void) {
	if (cgs.editMode != EM_mlf) return;

	CG_SaveLensFlareEntities_f();
	CG_LoadLensFlares();
	CG_LoadLensFlareEntities();
}
#endif

#ifdef MISSIONPACK
extern menuDef_t *menuScoreboard;
void Menu_Reset( void );			// FIXME: add to right include file

static void CG_LoadHud_f( void) {
  char buff[1024];
	const char *hudSet;
  memset(buff, 0, sizeof(buff));

	String_Init();
	Menu_Reset();
	
	trap_Cvar_VariableStringBuffer("cg_hudFiles", buff, sizeof(buff));
	hudSet = buff;
	if (hudSet[0] == '\0') {
		hudSet = "ui/hud.txt";
	}

	CG_LoadMenus(hudSet);
  menuScoreboard = NULL;
}


static void CG_scrollScoresDown_f( void) {
	if (menuScoreboard && cg.scoreBoardShowing) {
		Menu_ScrollFeeder(menuScoreboard, FEEDER_SCOREBOARD, qtrue);
		Menu_ScrollFeeder(menuScoreboard, FEEDER_REDTEAM_LIST, qtrue);
		Menu_ScrollFeeder(menuScoreboard, FEEDER_BLUETEAM_LIST, qtrue);
	}
}


static void CG_scrollScoresUp_f( void) {
	if (menuScoreboard && cg.scoreBoardShowing) {
		Menu_ScrollFeeder(menuScoreboard, FEEDER_SCOREBOARD, qfalse);
		Menu_ScrollFeeder(menuScoreboard, FEEDER_REDTEAM_LIST, qfalse);
		Menu_ScrollFeeder(menuScoreboard, FEEDER_BLUETEAM_LIST, qfalse);
	}
}


static void CG_spWin_f( void) {
	trap_Cvar_Set("cg_cameraOrbit", "2");
	trap_Cvar_Set("cg_cameraOrbitDelay", "35");
	trap_Cvar_Set("cg_thirdPerson", "1");
	trap_Cvar_Set("cg_thirdPersonAngle", "0");
	trap_Cvar_Set("cg_thirdPersonRange", "100");
	CG_AddBufferedSound(cgs.media.winnerSound);
	//trap_S_StartLocalSound(cgs.media.winnerSound, CHAN_ANNOUNCER);
	CG_CenterPrint(CG_LocalizedText("YOU WIN!"), SCREEN_HEIGHT * .30, 0);
}

static void CG_spLose_f( void) {
	trap_Cvar_Set("cg_cameraOrbit", "2");
	trap_Cvar_Set("cg_cameraOrbitDelay", "35");
	trap_Cvar_Set("cg_thirdPerson", "1");
	trap_Cvar_Set("cg_thirdPersonAngle", "0");
	trap_Cvar_Set("cg_thirdPersonRange", "100");
	CG_AddBufferedSound(cgs.media.loserSound);
	//trap_S_StartLocalSound(cgs.media.loserSound, CHAN_ANNOUNCER);
	CG_CenterPrint(CG_LocalizedText("YOU LOSE..."), SCREEN_HEIGHT * .30, 0);
}

#endif

static void CG_TellTarget_f( void ) {
	int		clientNum;
	char	command[128];
	char	message[128];

	clientNum = CG_CrosshairPlayer();
	if ( clientNum == -1 ) {
		return;
	}

	trap_Args( message, 128 );
	Com_sprintf( command, 128, "tell %i %s", clientNum, message );
	trap_SendClientCommand( command );
}

static void CG_TellAttacker_f( void ) {
	int		clientNum;
	char	command[128];
	char	message[128];

	clientNum = CG_LastAttacker();
	if ( clientNum == -1 ) {
		return;
	}

	trap_Args( message, 128 );
	Com_sprintf( command, 128, "tell %i %s", clientNum, message );
	trap_SendClientCommand( command );
}

static void CG_VoiceTellTarget_f( void ) {
	int		clientNum;
	char	command[128];
	char	message[128];

	clientNum = CG_CrosshairPlayer();
	if ( clientNum == -1 ) {
		return;
	}

	trap_Args( message, 128 );
	Com_sprintf( command, 128, "vtell %i %s", clientNum, message );
	trap_SendClientCommand( command );
}

static void CG_VoiceTellAttacker_f( void ) {
	int		clientNum;
	char	command[128];
	char	message[128];

	clientNum = CG_LastAttacker();
	if ( clientNum == -1 ) {
		return;
	}

	trap_Args( message, 128 );
	Com_sprintf( command, 128, "vtell %i %s", clientNum, message );
	trap_SendClientCommand( command );
}

#ifdef MISSIONPACK
static void CG_NextTeamMember_f( void ) {
  CG_SelectNextPlayer();
}

static void CG_PrevTeamMember_f( void ) {
  CG_SelectPrevPlayer();
}

// ASS U ME's enumeration order as far as task specific orders, OFFENSE is zero, CAMP is last
//
static void CG_NextOrder_f( void ) {
	clientInfo_t *ci = cgs.clientinfo + cg.snap->ps.clientNum;
	if (ci) {
		if (!ci->teamLeader && sortedTeamPlayers[cg_currentSelectedPlayer.integer] != cg.snap->ps.clientNum) {
			return;
		}
	}
	if (cgs.currentOrder < TEAMTASK_CAMP) {
		cgs.currentOrder++;

		if (cgs.currentOrder == TEAMTASK_RETRIEVE) {
			if (!CG_OtherTeamHasFlag()) {
				cgs.currentOrder++;
			}
		}

		if (cgs.currentOrder == TEAMTASK_ESCORT) {
			if (!CG_YourTeamHasFlag()) {
				cgs.currentOrder++;
			}
		}

	} else {
		cgs.currentOrder = TEAMTASK_OFFENSE;
	}
	cgs.orderPending = qtrue;
	cgs.orderTime = cg.time + 3000;
}


static void CG_ConfirmOrder_f (void ) {
	trap_SendConsoleCommand(va("cmd vtell %d %s\n", cgs.acceptLeader, VOICECHAT_YES));
	trap_SendConsoleCommand("+button5; wait; -button5");
	if (cg.time < cgs.acceptOrderTime) {
		trap_SendClientCommand(va("teamtask %d\n", cgs.acceptTask));
		cgs.acceptOrderTime = 0;
	}
}

static void CG_DenyOrder_f (void ) {
	trap_SendConsoleCommand(va("cmd vtell %d %s\n", cgs.acceptLeader, VOICECHAT_NO));
	trap_SendConsoleCommand("+button6; wait; -button6");
	if (cg.time < cgs.acceptOrderTime) {
		cgs.acceptOrderTime = 0;
	}
}

static void CG_TaskOffense_f (void ) {
	if (cgs.gametype == GT_CTF || cgs.gametype == GT_1FCTF) {
		trap_SendConsoleCommand(va("cmd vsay_team %s\n", VOICECHAT_ONGETFLAG));
	} else {
		trap_SendConsoleCommand(va("cmd vsay_team %s\n", VOICECHAT_ONOFFENSE));
	}
	trap_SendClientCommand(va("teamtask %d\n", TEAMTASK_OFFENSE));
}

static void CG_TaskDefense_f (void ) {
	trap_SendConsoleCommand(va("cmd vsay_team %s\n", VOICECHAT_ONDEFENSE));
	trap_SendClientCommand(va("teamtask %d\n", TEAMTASK_DEFENSE));
}

static void CG_TaskPatrol_f (void ) {
	trap_SendConsoleCommand(va("cmd vsay_team %s\n", VOICECHAT_ONPATROL));
	trap_SendClientCommand(va("teamtask %d\n", TEAMTASK_PATROL));
}

static void CG_TaskCamp_f (void ) {
	trap_SendConsoleCommand(va("cmd vsay_team %s\n", VOICECHAT_ONCAMPING));
	trap_SendClientCommand(va("teamtask %d\n", TEAMTASK_CAMP));
}

static void CG_TaskFollow_f (void ) {
	trap_SendConsoleCommand(va("cmd vsay_team %s\n", VOICECHAT_ONFOLLOW));
	trap_SendClientCommand(va("teamtask %d\n", TEAMTASK_FOLLOW));
}

static void CG_TaskRetrieve_f (void ) {
	trap_SendConsoleCommand(va("cmd vsay_team %s\n", VOICECHAT_ONRETURNFLAG));
	trap_SendClientCommand(va("teamtask %d\n", TEAMTASK_RETRIEVE));
}

static void CG_TaskEscort_f (void ) {
	trap_SendConsoleCommand(va("cmd vsay_team %s\n", VOICECHAT_ONFOLLOWCARRIER));
	trap_SendClientCommand(va("teamtask %d\n", TEAMTASK_ESCORT));
}

static void CG_TaskOwnFlag_f (void ) {
	trap_SendConsoleCommand(va("cmd vsay_team %s\n", VOICECHAT_IHAVEFLAG));
}

static void CG_TauntKillInsult_f (void ) {
	trap_SendConsoleCommand("cmd vsay kill_insult\n");
}

static void CG_TauntPraise_f (void ) {
	trap_SendConsoleCommand("cmd vsay praise\n");
}

static void CG_TauntTaunt_f (void ) {
	trap_SendConsoleCommand("cmd vtaunt\n");
}

static void CG_TauntDeathInsult_f (void ) {
	trap_SendConsoleCommand("cmd vsay death_insult\n");
}

static void CG_TauntGauntlet_f (void ) {
	trap_SendConsoleCommand("cmd vsay kill_guantlet\n");
}

static void CG_TaskSuicide_f (void ) {
	int		clientNum;
	char	command[128];

	clientNum = CG_CrosshairPlayer();
	if ( clientNum == -1 ) {
		return;
	}

	Com_sprintf( command, 128, "tell %i suicide", clientNum );
	trap_SendClientCommand( command );
}



/*
==================
CG_TeamMenu_f
==================
*/
/*
static void CG_TeamMenu_f( void ) {
  if (trap_Key_GetCatcher() & KEYCATCH_CGAME) {
    CG_EventHandling(CGAME_EVENT_NONE);
    trap_Key_SetCatcher(0);
  } else {
    CG_EventHandling(CGAME_EVENT_TEAMMENU);
    //trap_Key_SetCatcher(KEYCATCH_CGAME);
  }
}
*/

/*
==================
CG_EditHud_f
==================
*/
/*
static void CG_EditHud_f( void ) {
  //cls.keyCatchers ^= KEYCATCH_CGAME;
  //VM_Call (cgvm, CG_EVENT_HANDLING, (cls.keyCatchers & KEYCATCH_CGAME) ? CGAME_EVENT_EDITHUD : CGAME_EVENT_NONE);
}
*/

#endif

/*
==================
CG_StartOrbit_f
==================
*/

static void CG_StartOrbit_f( void ) {
	char var[MAX_TOKEN_CHARS];

	trap_Cvar_VariableStringBuffer( "developer", var, sizeof( var ) );
	if ( !atoi(var) ) {
		return;
	}
	if (cg_cameraOrbit.value != 0) {
		trap_Cvar_Set ("cg_cameraOrbit", "0");
		trap_Cvar_Set("cg_thirdPerson", "0");
	} else {
		trap_Cvar_Set("cg_cameraOrbit", "5");
		trap_Cvar_Set("cg_thirdPerson", "1");
		trap_Cvar_Set("cg_thirdPersonAngle", "0");
		trap_Cvar_Set("cg_thirdPersonRange", "100");
	}
}

/*
==================
CG_AscendantCamera_f

Cambia entre las camaras creativas de Ascendant:

0 = primera persona
1 = tercera persona
2 = cinematografica 1 (jugando)
Espectador: 0 = cinematografica 1, 1 = cinematografica 2, 2 = libre
==================
*/
static void CG_AscendantCamera_f( void ) {
	int mode, previous;
    if(!CG_IsSpectating() && AIR_RIDING(&cg.predictedPlayerState) &&
       cg.predictedPlayerState.stats[stVehicleType]>=SHUTTLE_HELM){
        cg.shuttleCockpit=!cg.shuttleCockpit;
        return;
    }
	if ( CG_IsSpectating() ) {
		previous=cg.ascendantSpectatorCameraMode;
		mode = ( cg.ascendantSpectatorCameraMode + 1 ) % 4;
		if ( trap_Argc() > 1 ) mode = (int)Com_Clamp( 0, 3, atoi( CG_Argv( 1 ) ) );
		cg.ascendantSpectatorCameraMode = mode;
		if ( !cg.demoPlayback ) {
			/* Standard follow commands also work on older public servers. */
			if ( mode == 2 && ( cg.snap->ps.pm_flags & PMF_FOLLOW ) )
				trap_SendClientCommand( "follow" );
			else if ( mode != 2 && !( cg.snap->ps.pm_flags & PMF_FOLLOW ) )
				trap_SendClientCommand( "follownext" );
			trap_SendClientCommand( va( "asc_spec_camera %d", mode ) );
		}
		CG_Printf( (char *)CG_LocalizedText("CAMERA: %s\n"), CG_LocalizedText(mode == 0 ? "CINEMATIC 1"
			: ( mode == 1 ? "CINEMATIC 2"
				: mode == 3 ? "NORMAL CAMERA" : "FREE / DRONE" )) );
	} else {
		previous=cg_ascendantCameraMode.integer;
		mode = ( cg_ascendantCameraMode.integer + 1 ) % 3;
		if ( trap_Argc() > 1 ) mode = (int)Com_Clamp( 0, 2, atoi( CG_Argv( 1 ) ) );
		trap_Cvar_Set( "cg_ascendantCameraMode", va( "%d", mode ) );
		trap_Cvar_Update( &cg_ascendantCameraMode );
		trap_Cvar_Set( "cg_thirdPerson", mode == 0 ? "0" : "1" );
		CG_Printf( (char *)CG_LocalizedText("CAMERA: %s\n"), CG_LocalizedText(mode == 0 ? "FIRST PERSON"
			: ( mode == 1 ? "NORMAL CAMERA" : "CINEMATIC 1" )) );
	}
	if (mode!=previous) {
		static const int spectatorLabels[]={2,3,4,1};
		cg.ascendantCameraLabelMode=CG_IsSpectating()?spectatorLabels[mode]:mode;
		cg.ascendantCameraLabelTime=cg.time;
		cg.ascendantCameraLabelInitialized=qtrue;
	}
	cg.ascendantDirectorCameraInitialized = qfalse;
	cg.ascendantDroneInitialized = qfalse;
}

static void CG_AscendantPhoto_f( void ) {
	trap_Cvar_Set( "cg_photoMode", cg_photoMode.integer ? "0" : "1" );
	trap_Cvar_Update( &cg_photoMode );
	cg.ascendantCameraLabelMode=cg_photoMode.integer?5:cg_ascendantCameraMode.integer;
	cg.ascendantCameraLabelTime=cg.time;
	cg.ascendantCameraLabelInitialized=qtrue;
	cg.ascendantDirectorCameraInitialized = qfalse;
	cg.ascendantDroneInitialized = qfalse;
}

static void CG_AscendantShot_f( void ) {
	cg.ascendantDirectorShotTime = 0;
	trap_Cvar_Set( "cg_directorHold", "0" );
	trap_Cvar_Update( &cg_directorHold );
}


/*
==================
CG_AscendantHud_f

Oculta o restaura todo el HUD 2D. Funciona jugando, siguiendo a
otro jugador y en camara libre de espectador.
==================
*/
static void CG_AscendantHud_f( void ) {
	qboolean showHud;

	showHud = cg_draw2D.integer == 0;

	trap_Cvar_Set(
		"cg_draw2D",
		showHud ? "1" : "0"
	);
	trap_Cvar_Update( &cg_draw2D );

	CG_Printf(
		"%s\n",
		CG_LocalizedText(showHud ? "HUD: VISIBLE" : "HUD: HIDDEN")
	);

	if ( showHud ) {
		CG_CenterPrint(
			CG_LocalizedText("HUD: VISIBLE"),
			SCREEN_HEIGHT * 0.22f,
			BIGCHAR_WIDTH
		);
	}
}

typedef struct {
	char	*cmd;
	void	(*function)(void);
} consoleCommand_t;

static void CG_GroundImpactTest_f(void) {
 char value[16];
 trap_Cvar_VariableStringBuffer("developer",value,sizeof(value));if(!atoi(value))return;
 trap_Cvar_VariableStringBuffer("sv_cheats",value,sizeof(value));if(!atoi(value))return;
 if(!Q_stricmp(CG_Argv(2),"event")) {
  CG_QueueGroundImpact(&cg.predictedPlayerEntity,1+(int)Com_Clamp(25,254,atoi(CG_Argv(1))/16));
  return;
 }
 CG_GroundImpactPreview(atoi(CG_Argv(1)));
}
static consoleCommand_t	commands[] = {
	{ "cg_aurainspect", CG_AuraModernInspect },
	{ "cg_powerinspect", CG_PowerCameraInspect },
	{ "cg_powercamera_reload", CG_PowerCameraReload },
	{ "cg_powercamera_preview", CG_PowerCameraPreview },
	{ "cg_groundimpact_test", CG_GroundImpactTest_f },
	{ "testgun", CG_TestGun_f },
	{ "testmodel", CG_TestModel_f },
	{ "nextframe", CG_TestModelNextFrame_f },
	{ "prevframe", CG_TestModelPrevFrame_f },
	{ "nextskin", CG_TestModelNextSkin_f },
	{ "prevskin", CG_TestModelPrevSkin_f },
	{ "viewpos", CG_Viewpos_f },
	{ "+scores", CG_ScoresDown_f },
	{ "-scores", CG_ScoresUp_f },
	{ "+zoom", CG_ZoomDown_f },
	{ "-zoom", CG_ZoomUp_f },
	{ "sizeup", CG_SizeUp_f },
	{ "sizedown", CG_SizeDown_f },
	{ "weapnext", CG_NextWeapon_f },
	{ "weapprev", CG_PrevWeapon_f },
	{ "weapon", CG_Weapon_f },
	{ "tell_target", CG_TellTarget_f },
	{ "tell_attacker", CG_TellAttacker_f },
	{ "vtell_target", CG_VoiceTellTarget_f },
	{ "vtell_attacker", CG_VoiceTellAttacker_f },
	{ "tcmd", CG_TargetCommand_f },
#if MAPLENSFLARES
	{ "lfsave", CG_SaveLensFlareEntities_f },
	{ "lfrevert", CG_RevertLensFlareEntities_f },
	{ "lfupdate", CG_UpdateLensFlares_f },
#endif
	{ "startOrbit", CG_StartOrbit_f },
	{ "asc_camera", CG_AscendantCamera_f },
	{ "asc_photo", CG_AscendantPhoto_f },
	{ "asc_nextshot", CG_AscendantShot_f },
	{ "asc_hud", CG_AscendantHud_f },
	//{ "camera", CG_Camera_f },
	{ "loaddeferred", CG_LoadDeferredPlayers }
};


/*
=================
CG_ConsoleCommand

The string has been tokenized and can be retrieved with
Cmd_Argc() / Cmd_Argv()
=================
*/
qboolean CG_ConsoleCommand( void ) {
	const char	*cmd;
	int		i;

	cmd = CG_Argv(0);

	for ( i = 0 ; i < sizeof( commands ) / sizeof( commands[0] ) ; i++ ) {
		if ( !Q_stricmp( cmd, commands[i].cmd ) ) {
			commands[i].function();
			return qtrue;
		}
	}

	return qfalse;
}


/*
=================
CG_InitConsoleCommands

Let the client system know about all of our commands
so it can perform tab completion
=================
*/
void CG_InitConsoleCommands( void ) {
	int		i;

	for ( i = 0 ; i < sizeof( commands ) / sizeof( commands[0] ) ; i++ ) {
		trap_AddCommand( commands[i].cmd );
	}

	/*
	 * Instala los controles una sola vez. El cvar archivado evita
	 * sobrescribir cambios personales en ejecuciones posteriores.
	 */
	if ( cg_ascendantBindsVersion.integer < 6 ) {
		trap_SendConsoleCommand( "bind j asc_camera\n" );
		trap_SendConsoleCommand( "bind h asc_hud\n" );
		trap_SendConsoleCommand( "bind TAB +scores\n" );
	}

	if ( cg_ascendantBindsVersion.integer < 7 ) {
		/*
		 * Ascendant Xbox profile. JOY bindings coexist with keyboard and
		 * mouse bindings because each physical key has its own binding.
		 */
		trap_SendConsoleCommand( "bind JOY1 +asc_flight\n" );
		trap_SendConsoleCommand( "bind JOY2 +button10\n" );
		trap_SendConsoleCommand( "bind JOY3 +attack\n" );
		trap_SendConsoleCommand( "bind JOY4 +button12\n" );
		trap_SendConsoleCommand( "bind JOY5 +button13\n" );
		trap_SendConsoleCommand( "bind JOY6 +moveup\n" );
		trap_SendConsoleCommand( "bind JOY7 asc_camera\n" );
		trap_SendConsoleCommand( "bind JOY8 togglemenu\n" );
		trap_SendConsoleCommand( "bind JOY9 +asc_aura\n" );
		trap_SendConsoleCommand( "bind JOY10 asc_hud\n" );

		/* Ascendant's confirmed XInput trigger order: JOY16 then JOY17. */
		trap_SendConsoleCommand( "bind JOY16 +button9\n" );
		trap_SendConsoleCommand( "bind JOY17 +movedown\n" );

		trap_SendConsoleCommand( "bind JOY29 +scores\n" );
		trap_SendConsoleCommand( "bind JOY30 weapnext\n" );
		trap_SendConsoleCommand( "bind JOY31 +button3\n" );
		trap_SendConsoleCommand( "bind JOY32 weapprev\n" );

		/* Enable the same controller path used by Ascendant Split Screen. */
		trap_Cvar_Set( "in_joystick", "1" );
		trap_Cvar_Set( "in_xinput", "1" );
		trap_Cvar_Set( "in_joystickThreshold", "0.15" );

		/* Slightly calmer camera defaults, applied once for this profile. */
		trap_Cvar_Set( "joy_yawSensitivity", "1.20" );
		trap_Cvar_Set( "joy_pitchSensitivity", "1.00" );

		trap_Cvar_Set( "cg_ascendantBindsVersion", "7" );
		trap_Cvar_Update( &cg_ascendantBindsVersion );
	}

	//
	// the game server will interpret these commands, which will be automatically
	// forwarded to the server after they are not recognized locally
	//
	trap_AddCommand ("vehicle");
	trap_AddCommand ("vehicle_call");
	trap_AddCommand ("kill");
	trap_AddCommand ("say");
	trap_AddCommand ("say_team");
	trap_AddCommand ("tell");
	trap_AddCommand ("vsay");
	trap_AddCommand ("vsay_team");
	trap_AddCommand ("vtell");
	trap_AddCommand ("vtaunt");
	trap_AddCommand ("vosay");
	trap_AddCommand ("vosay_team");
	trap_AddCommand ("votell");
	trap_AddCommand ("give");
	trap_AddCommand ("god");
	trap_AddCommand ("notarget");
	trap_AddCommand ("noclip");
	trap_AddCommand ("team");
	trap_AddCommand ("follow");
	trap_AddCommand ("levelshot");
	trap_AddCommand ("addbot");
	trap_AddCommand ("setviewpos");
	trap_AddCommand ("callvote");
	trap_AddCommand ("vote");
	trap_AddCommand ("callteamvote");
	trap_AddCommand ("teamvote");
	trap_AddCommand ("stats");
	trap_AddCommand ("teamtask");
	trap_AddCommand ("loaddefered");	// spelled wrong, but not changing for demo
}
