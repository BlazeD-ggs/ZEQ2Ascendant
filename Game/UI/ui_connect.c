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
#include "ui_local.h"
#define ASC_LOAD_LOCALIZE UI_SettingsText
#include "../ascendant_loading.h"
#undef ASC_LOAD_LOCALIZE

/*
===============================================================================

CONNECTION SCREEN

===============================================================================
*/

qboolean	passwordNeeded = qtrue;
menufield_s passwordField;

static connstate_t	lastConnState;
static char			lastLoadingText[MAX_INFO_VALUE];

static void UI_ReadableSize ( char *buf, int bufsize, int value )
{
	if (value > 1024*1024*1024 ) { // gigs
		Com_sprintf( buf, bufsize, "%d", value / (1024*1024*1024) );
		Com_sprintf( buf+strlen(buf), bufsize-strlen(buf), ".%02d GB", 
			(value % (1024*1024*1024))*100 / (1024*1024*1024) );
	} else if (value > 1024*1024 ) { // megs
		Com_sprintf( buf, bufsize, "%d", value / (1024*1024) );
		Com_sprintf( buf+strlen(buf), bufsize-strlen(buf), ".%02d MB", 
			(value % (1024*1024))*100 / (1024*1024) );
	} else if (value > 1024 ) { // kilos
		Com_sprintf( buf, bufsize, "%d KB", value / 1024 );
	} else { // bytes
		Com_sprintf( buf, bufsize, "%d bytes", value );
	}
}

// Assumes time is in msec
static void UI_PrintTime ( char *buf, int bufsize, int time ) {
	time /= 1000;  // change to seconds

	if (time > 3600) { // in the hours range
		Com_sprintf( buf, bufsize, UI_SettingsText("%d hr %d min"), time / 3600, (time % 3600) / 60 );
	} else if (time > 60) { // mins
		Com_sprintf( buf, bufsize, UI_SettingsText("%d min %d sec"), time / 60, time % 60 );
	} else  { // secs
		Com_sprintf( buf, bufsize, UI_SettingsText("%d sec"), time );
	}
}

static void UI_DisplayDownloadInfo( const char *downloadName ) {
	const char *dlText = UI_SettingsText("Downloading:");
	const char *etaText = UI_SettingsText("Estimated time left:");
	const char *xferText = UI_SettingsText("Transfer rate:");

	int downloadSize, downloadCount, downloadTime;
	char dlSizeBuf[64], totalSizeBuf[64], xferRateBuf[64], dlTimeBuf[64];
	int xferRate;
	int width, leftWidth;
	int style = UI_LEFT|UI_SMALLFONT|UI_DROPSHADOW;
	const char *s;

	downloadSize = trap_Cvar_VariableValue( "cl_downloadSize" );
	downloadCount = trap_Cvar_VariableValue( "cl_downloadCount" );
	downloadTime = trap_Cvar_VariableValue( "cl_downloadTime" );

	leftWidth = width = UI_ProportionalStringWidth( dlText ) * UI_ProportionalSizeScale( style );
	width = UI_ProportionalStringWidth( etaText ) * UI_ProportionalSizeScale( style );
	if (width > leftWidth) leftWidth = width;
	width = UI_ProportionalStringWidth( xferText ) * UI_ProportionalSizeScale( style );
	if (width > leftWidth) leftWidth = width;
	leftWidth += 16;

	UI_DrawProportionalString( 8, 128, dlText, style, color_white );
	UI_DrawProportionalString( 8, 160, etaText, style, color_white );
	UI_DrawProportionalString( 8, 224, xferText, style, color_white );

	if (downloadSize > 0) {
		s = va( "%s (%d%%)", downloadName, (int)( (float)downloadCount * 100.0f / downloadSize ) );
	} else {
		s = downloadName;
	}

	UI_DrawProportionalString( leftWidth, 128, s, style, color_white );

	UI_ReadableSize( dlSizeBuf,		sizeof dlSizeBuf,		downloadCount );
	UI_ReadableSize( totalSizeBuf,	sizeof totalSizeBuf,	downloadSize );

	if (downloadCount < 4096 || !downloadTime) {
		UI_DrawProportionalString( leftWidth, 160, UI_SettingsText("estimating"), style, color_white );
		UI_DrawProportionalString( leftWidth, 192, 
			va((char *)UI_SettingsText("(%s of %s copied)"), dlSizeBuf, totalSizeBuf), style, color_white );
	} else {
	  if ( (uis.realtime - downloadTime) / 1000) {
			xferRate = downloadCount / ((uis.realtime - downloadTime) / 1000);
		  //xferRate = (int)( ((float)downloadCount) / elapsedTime);
		} else {
			xferRate = 0;
		}

		UI_ReadableSize( xferRateBuf, sizeof xferRateBuf, xferRate );

		// Extrapolate estimated completion time
		if (downloadSize && xferRate) {
			int n = downloadSize / xferRate; // estimated time for entire d/l in secs

			// We do it in K (/1024) because we'd overflow around 4MB
			n = (n - (((downloadCount/1024) * n) / (downloadSize/1024))) * 1000;
			
			UI_PrintTime ( dlTimeBuf, sizeof dlTimeBuf, n );
				//(n - (((downloadCount/1024) * n) / (downloadSize/1024))) * 1000);

			UI_DrawProportionalString( leftWidth, 160, 
				dlTimeBuf, style, color_white );
			UI_DrawProportionalString( leftWidth, 192, 
				va((char *)UI_SettingsText("(%s of %s copied)"), dlSizeBuf, totalSizeBuf), style, color_white );
		} else {
			UI_DrawProportionalString( leftWidth, 160, 
				UI_SettingsText("estimating"), style, color_white );
			if (downloadSize) {
				UI_DrawProportionalString( leftWidth, 192, 
					va((char *)UI_SettingsText("(%s of %s copied)"), dlSizeBuf, totalSizeBuf), style, color_white );
			} else {
				UI_DrawProportionalString( leftWidth, 192, 
					va((char *)UI_SettingsText("(%s copied)"), dlSizeBuf), style, color_white );
			}
		}

		if (xferRate) {
			UI_DrawProportionalString( leftWidth, 224, 
				va((char *)UI_SettingsText("%s/Sec"), xferRateBuf), style, color_white );
		}
	}
}

/*
========================
UI_DrawConnectScreen

This will also be overlaid on the cgame info screen during loading
to prevent it from blinking away too rapidly on local or lan games.
========================
*/
/* Strip line endings for dictionary lookup only. Unknown server text is untouched. */
static const char *UI_ConnectionMessage(const char *message) {
	char key[MAX_STRING_CHARS];
	const char *translated;
	int length;
	if (!message) return "";
	if (strlen(message) >= sizeof(key)) return message;
	Q_strncpyz(key, message, sizeof(key));
	length = strlen(key);
	while (length > 0 && (key[length-1] == '\n' || key[length-1] == '\r')) key[--length] = 0;
	translated = UI_SettingsText(key);
	if (!strcmp(translated, key)) return message;
	return translated;
}

void UI_DrawConnectScreen( qboolean overlay ) {
 ascLoadData_t d;
 uiClientState_t state;
 char info[MAX_INFO_STRING],message[MAX_STRING_CHARS],download[MAX_QPATH],map[MAX_QPATH];
 const char *status;
 int count,total;
 /* During CA_LOADING/CA_PRIMED the CGame VM owns the whole screen. */
 if(overlay) return;
 trap_GetClientState(&state);
 if(state.connState>=CA_LOADING) return;
 Menu_Cache();
 memset(&d,0,sizeof(d));
 info[0]=0;message[0]=0;map[0]=0;
 trap_GetConfigString(CS_SERVERINFO,info,sizeof(info));
 AscLoad_Copy(map,sizeof(map),Info_ValueForKey(info,"mapname"));
 trap_GetConfigString(CS_MESSAGE,message,sizeof(message));
 AscLoad_Copy(d.map,sizeof(d.map),message[0]?message:map);
 if(!Q_stricmpn(d.map,"ZEQ2 - ",7)) memmove(d.map,d.map+7,strlen(d.map+7)+1);
 AscLoad_Copy(d.server,sizeof(d.server),Info_ValueForKey(info,"sv_hostname"));
 if(!d.server[0]) AscLoad_Copy(d.server,sizeof(d.server),state.servername);
 AscLoad_Copy(d.notice,sizeof(d.notice),Info_ValueForKey(state.updateInfoString,"motd"));
 if(map[0]) d.background=trap_R_RegisterShaderNoMip(va("maps/%s.jpg",map));
 d.phase=0;d.now=trap_Milliseconds();
 d.maxPlayers=atoi(Info_ValueForKey(info,"sv_maxclients"));
 d.players=atoi(Info_ValueForKey(info,"clients"));
 status="CONNECTING";
 if(state.connState==CA_CONNECTING) status="Awaiting challenge...";
 else if(state.connState==CA_CHALLENGING) status="Awaiting connection...";
 else if(state.connState==CA_CONNECTED) status="Awaiting gamestate...";
 AscLoad_Copy(d.status,sizeof(d.status),UI_SettingsText(status));
 if(state.connState<CA_CONNECTED && state.messageString[0])
  AscLoad_Copy(d.error,sizeof(d.error),UI_ConnectionMessage(state.messageString));
 trap_Cvar_VariableStringBuffer("cl_downloadName",download,sizeof(download));
 if(state.connState==CA_CONNECTED && download[0]) {
  count=(int)trap_Cvar_VariableValue("cl_downloadCount")/1024;
  total=(int)trap_Cvar_VariableValue("cl_downloadSize")/1024;
  Com_sprintf(d.status,sizeof(d.status),UI_SettingsText("Downloading %s: %d / %d KiB"),download,count,total);
 }
 AscLoad_Draw(&d,uis.glconfig.vidWidth,uis.glconfig.vidHeight);
}


/*
===================
UI_KeyConnect
===================
*/
void UI_KeyConnect( int key ) {
	if ( key == K_ESCAPE ) {
		trap_Cmd_ExecuteText( EXEC_APPEND, "disconnect\n" );
		return;
	}
}
