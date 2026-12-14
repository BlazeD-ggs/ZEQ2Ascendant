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
// cg_info.c -- display information while data is being loading

#include "cg_local.h"
#include "../ascendant_localization.h"
const char *CG_LocalizedText(const char *text) {
	static const char *aliases[][2] = {
		{"Coche Capsule cerca. Usa /vehicle o bind f vehicle para entrar y salir.", "Capsule car nearby. Use /vehicle or bind f vehicle to enter and exit."},
		{"vehicle_call requiere /devmap WestCity.", "vehicle_call requires /devmap WestCity."},
		{"No hay espacio seguro para salir.", "No safe space to exit."},
		{"Acercate al coche Capsule para entrar.", "Approach the Capsule car to enter."},
		{"El coche ya tiene conductor.", "The car already has a driver."}
	};
	int i;
	if (text) {
		for (i = 0; i < sizeof(aliases)/sizeof(aliases[0]); i++) {
			if (!strcmp(text, aliases[i][0])) {
				text = aliases[i][1];
				break;
			}
		}
	}
	/* Legacy server notices use Spanish protocol text; display canonical English. */
	if (text && !strcmp(text, "AI team actual: %s. Uso: /aiteam auto|red|blue|green|free"))
		text = "Current AI team: %s. Usage: /aiteam auto|red|blue|green|free";
	if (text && !strcmp(text, "Ahora perteneces al equipo AI '%s'."))
		text = "You now belong to AI team '%s'.";
	if (text && !strcmp(text, "Equipo no valido para este modo. Usa auto, red, blue o green (si esta disponible)."))
		text = "Invalid team for this mode. Use auto, red, blue or green (if available).";
	return Asc_LocalizedText(text);
}

/* The legacy QVM sscanf does not match literal text or return a useful count. */
static int CG_MatchNoticeNumbers(const char *text, const char *format, int *first, int *second) {
	int count, negative, value, digit;
	count = 0;
	while (*format) {
		if (*format != '%') {
			if (*text++ != *format++) return 0;
			continue;
		}
		format++;
		if ((*format != 'd' && *format != 'i') || count >= 2) return 0;
		format++;
		negative = *text == '-';
		if (negative) text++;
		if (*text < '0' || *text > '9') return 0;
		value = 0;
		while (*text >= '0' && *text <= '9') {
			digit = *text++ - '0';
			if (value > 214748364 || (value == 214748364 && digit > 7)) return 0;
			value = value * 10 + digit;
		}
		if (negative) value = -value;
		if (count++ == 0) *first = value;
		else *second = value;
	}
	return *text ? 0 : count;
}

/* Translate complete known system notices, never chat or arbitrary fragments. */
const char *CG_LocalizedServerMessage(const char *text) {
	static char output[4][MAX_STRING_CHARS];
	static int index;
	char key[MAX_STRING_CHARS];
	const char *translated;
	int length;
	qboolean newline;
	static const char *suffixes[][2] = {
		{" Dropped due to inactivity", "%s Dropped due to inactivity"},
		{" was kicked", "%s was kicked"},
		{" disconnected", "%s disconnected"},
		{" broken download", "%s broken download"},
		{" Lost reliable commands", "%s Lost reliable commands"},
		{" Server command overflow", "%s Server command overflow"},
		{" Unpure client detected. Invalid .PK3 files referenced!", "%s Unpure client detected. Invalid .PK3 files referenced!"},
		{" Cannot validate pure client!", "%s Cannot validate pure client!"},
		{" userinfo string length exceeded", "%s userinfo string length exceeded"},
		{" Human player has priority", "%s Human player has priority"},
		{" bot slot released for player", "%s bot slot released for player"},
		{" bot removed", "%s bot removed"},
		{" called a vote.", "%s called a vote."},
		{" called a team vote.", "%s called a team vote."},
		{" joined the red team.", "%s joined the red team."},
		{" joined the blue team.", "%s joined the blue team."},
		{" joined the spectators.", "%s joined the spectators."},
		{" joined the battle.", "%s joined the battle."},
		{" is not connected", "%s is not connected"},
		{" is not on the team anymore", "%s is not on the team anymore"},
		{" is the new team leader", "%s is the new team leader"},
		{" connected", "%s connected"},
		{" entered the game", "%s entered the game"},
		{"^7 Was Put Knock Out", "%s^7 was knocked out"}
	};
	int i, suffixLength;
	static const char *numeric[] = {
		"TOURNAMENT - ROUND %d / MATCH %d - GET READY",
		"SERVER RESTART IN %d / REINICIO DEL SERVIDOR EN %d",
		"Bad client slot: %i", "Client %i is not active"
	};
	static const char *modes[] = {"struggle", "teamrounds", "teamduel", "brsolo", "brduos"};
	int first, second, count;
	char canonical[MAX_STRING_CHARS];
	char mapName[64];
	const char *mapStart, *mapEnd;
	int mapLength;
	static const char *stringNotices[] = {
		"User %s is not on the server",
		"%s is not a valid player on your team.",
		"unknown cmd %s",
		"AI team actual: %s. Uso: /aiteam auto|red|blue|green|free",
		"Ahora perteneces al equipo AI '%s'."
	};
	const char *field;
	int prefixLength, fieldLength;
	if (!text) return "";
	if (strlen(text) >= sizeof(key)) return text;
	Q_strncpyz(key, text, sizeof(key));
	length = strlen(key);
	newline = qfalse;
	while (length > 0 && (key[length-1] == '\n' || key[length-1] == '\r')) {
		key[--length] = 0;
		newline = qtrue;
	}
	if (length >= 2 && key[length-2] == '\\' && key[length-1] == 'n') {
		key[length-2] = 0;
		newline = qtrue;
	}
	/* FIGHT! in the server protocol starts combat, unlike the browser button. */
	if(strstr(key," WINS TOURNAMENT OF POWER / EQUIPO ") && key[0]=='T') {
		char a,b;
		field=strstr(key," / EQUIPO ");
		a=key[5];b=field[10];
		Com_sprintf(canonical,sizeof(canonical),"TEAM %c WINS TOURNAMENT OF POWER / EQUIPO %c GANA EL TORNEO DEL PODER",a,b);
		if(!strcmp(key,canonical) && a==b && a>='A' && a<='H') {
			index=(index+1)&3;
			Com_sprintf(output[index],sizeof(output[index]),CG_LocalizedText("TEAM %c WINS TOURNAMENT OF POWER"),a);
			if(newline) Q_strcat(output[index],sizeof(output[index]),"\n");
			return output[index];
		}
	}
	translated = CG_LocalizedText(!strcmp(key, "FIGHT!") ? "FIGHT START!" : key);
	if (!strcmp(key, translated)) {
		for (i = 0; i < sizeof(stringNotices)/sizeof(stringNotices[0]); i++) {
			field = strstr(stringNotices[i], "%s");
			prefixLength = field - stringNotices[i];
			suffixLength = strlen(field + 2);
			fieldLength = strlen(key) - prefixLength - suffixLength;
			if (fieldLength <= 0) continue;
			memcpy(canonical, stringNotices[i], prefixLength);
			canonical[prefixLength] = 0;
			if (strstr(key, canonical) != key) continue;
			if (strcmp(key + prefixLength + fieldLength, field + 2)) continue;
			memcpy(canonical, key + prefixLength, fieldLength);
			canonical[fieldLength] = 0;
			index = (index + 1) & 3;
			Com_sprintf(output[index], sizeof(output[index]), CG_LocalizedText(stringNotices[i]), canonical);
			if (newline) Q_strcat(output[index], sizeof(output[index]), "\n");
			return output[index];
		}
		for (i = 0; i < sizeof(numeric)/sizeof(numeric[0]); i++) {
			first = second = 0;
			count = CG_MatchNoticeNumbers(key, numeric[i], &first, &second);
			if (count != (i < 2 ? 2 : 1)) continue;
			Com_sprintf(canonical, sizeof(canonical), numeric[i], first, second);
			if (strcmp(canonical, key)) continue;
			if (i == 1 && first != second) continue;
			index = (index + 1) & 3;
			Com_sprintf(output[index], sizeof(output[index]), CG_LocalizedText(i == 1 ? "SERVER RESTART IN %d SECONDS" : numeric[i]), first, second);
			if (newline) Q_strcat(output[index], sizeof(output[index]), "\n");
			return output[index];
		}
		for (i = 0; i < sizeof(modes)/sizeof(modes[0]); i++) {
			/* Accept only the complete server-generated bilingual notice. */
			Com_sprintf(canonical, sizeof(canonical), "ROTATING TO %s ON ", modes[i]);
			if (strstr(key, canonical) == key) {
				mapStart = key + strlen(canonical);
				mapEnd = strstr(mapStart, " / CAMBIANDO A ");
				mapLength = mapEnd ? mapEnd - mapStart : 0;
				if (mapLength > 0 && mapLength < sizeof(mapName)) {
					memcpy(mapName, mapStart, mapLength);
					mapName[mapLength] = 0;
					Com_sprintf(canonical, sizeof(canonical), "ROTATING TO %s ON %s / CAMBIANDO A %s EN %s", modes[i], mapName, modes[i], mapName);
					if (!strcmp(canonical, key)) {
						index = (index + 1) & 3;
						Com_sprintf(output[index], sizeof(output[index]), CG_LocalizedText("ROTATING TO %s ON %s"), modes[i], mapName);
						if (newline) Q_strcat(output[index], sizeof(output[index]), "\n");
						return output[index];
					}
				}
			}
			Com_sprintf(canonical, sizeof(canonical), "NEXT MODE: %s IN %%d SECONDS", modes[i]);
			if (CG_MatchNoticeNumbers(key, canonical, &first, &second) != 1) continue;
			Com_sprintf(canonical, sizeof(canonical), "NEXT MODE: %s IN %d SECONDS", modes[i], first);
			if (strcmp(canonical, key)) continue;
			index = (index + 1) & 3;
			Com_sprintf(output[index], sizeof(output[index]), CG_LocalizedText("NEXT MODE: %s IN %d SECONDS"), modes[i], first);
			if (newline) Q_strcat(output[index], sizeof(output[index]), "\n");
			return output[index];
		}
		length = strlen(key);
		for (i = 0; i < sizeof(suffixes)/sizeof(suffixes[0]); i++) {
			suffixLength = strlen(suffixes[i][0]);
			if (length <= suffixLength || strcmp(key + length - suffixLength, suffixes[i][0])) continue;
			key[length - suffixLength] = 0;
			index = (index + 1) & 3;
			Com_sprintf(output[index], sizeof(output[index]), CG_LocalizedText(suffixes[i][1]), key);
			if (newline) Q_strcat(output[index], sizeof(output[index]), "\n");
			return output[index];
		}
		return text;
	}
	index = (index + 1) & 3;
	Com_sprintf(output[index], sizeof(output[index]), "%s%s", translated, newline ? "\n" : "");
	return output[index];
}

#define MAX_LOADING_PLAYER_ICONS	16
#define LOADING_VISIBLE_PORTRAITS 4

static int			loadingPlayerIconCount;
static qhandle_t	loadingPlayerIcons[MAX_LOADING_PLAYER_ICONS];
static qboolean loadingPlayersPhase;
#define ASC_LOAD_LOCALIZE CG_LocalizedText
#include "../ascendant_loading.h"
#undef ASC_LOAD_LOCALIZE

static void CG_DrawLoadingPanel(void) {
 ascLoadData_t d;
 const char *info,*value;
 char map[MAX_QPATH];
 int i;
 memset(&d,0,sizeof(d));
 info=CG_ConfigString(CS_SERVERINFO);
 AscLoad_Copy(map,sizeof(map),Info_ValueForKey(info,"mapname"));
 AscLoad_Copy(d.map,sizeof(d.map),CG_ConfigString(CS_MESSAGE));
 if(!d.map[0]) AscLoad_Copy(d.map,sizeof(d.map),map);
 if(!Q_stricmpn(d.map,"ZEQ2 - ",7)) memmove(d.map,d.map+7,strlen(d.map+7)+1);
 AscLoad_Copy(d.server,sizeof(d.server),Info_ValueForKey(info,"sv_hostname"));
 if(!d.server[0]) Q_strncpyz(d.server,"ZEQ2 Ascendant",sizeof(d.server));
 AscLoad_Copy(d.notice,sizeof(d.notice),CG_ConfigString(CS_MOTD));
 /* Loading precedes the first complete CGame server-info parse. Read the
  * actual advertised capacity, not its provisional MAX_CLIENTS fallback. */
 d.maxPlayers=atoi(Info_ValueForKey(info,"sv_maxclients"));
 if(d.maxPlayers<1 || d.maxPlayers>MAX_CLIENTS) d.maxPlayers=cgs.maxclients;
 for(i=0;i<MAX_CLIENTS;i++) if(CG_ConfigString(CS_PLAYERS+i)[0]) d.players++;
 d.powerTournament=atoi(Info_ValueForKey(info,"g_ascendantPowerTournament"))!=0;
 value="Unknown Gametype";
 switch(cgs.gametype) {
  case GT_FFA:value="Free For All";break;
  case GT_SINGLE_PLAYER:value="Single Player";break;
  case GT_TOURNAMENT:value="Tournament";break;
  case GT_TEAM:value="Team Deathmatch";break;
  case GT_CTF:value="Capture The Flag";break;
  case GT_STRUGGLE:
   if(d.powerTournament) value="Tournament of Power";
   else if(atoi(Info_ValueForKey(info,"g_ascendantBattleRoyaleDuos"))) value="Battle Royale (Duos)";
   else if(atoi(Info_ValueForKey(info,"g_ascendantBattleRoyale"))) value="Battle Royale";
   else if(atoi(Info_ValueForKey(info,"g_ascendantRounds"))) value="Team Rounds";
   else value="Struggle";
   break;
 }
 AscLoad_Copy(d.mode,sizeof(d.mode),CG_LocalizedText(value));
 d.phase=loadingPlayersPhase?2:1;
 if(!cg.infoScreenText[0]) {
  d.phase=3;
  AscLoad_Copy(d.status,sizeof(d.status),CG_LocalizedText("Awaiting snapshot..."));
 } else if(loadingPlayersPhase) {
  Com_sprintf(d.status,sizeof(d.status),CG_LocalizedText("Preparing fighter: %s"),cg.infoScreenText);
 } else {
  value=!Q_stricmp(cg.infoScreenText,"sounds")?"Preparing sounds...":"Preparing scene and effects...";
  AscLoad_Copy(d.status,sizeof(d.status),CG_LocalizedText(value));
 }
 d.portraitCount=loadingPlayerIconCount<4?loadingPlayerIconCount:4;
 for(i=0;i<d.portraitCount;i++) d.portraits[i]=loadingPlayerIcons[i];
 if(map[0]) d.background=trap_R_RegisterShaderNoMip(va("maps/%s.jpg",map));
 d.now=trap_Milliseconds();
 if(cg_loadingPreview.integer && cg.snap) {
  d.phase=cg_loadingPreview.integer-1;
  AscLoad_Copy(d.status,sizeof(d.status),CG_LocalizedText("Preview - real match data"));
 }
 AscLoad_Draw(&d,cgs.glconfig.vidWidth,cgs.glconfig.vidHeight);
}
/*
======================
CG_LoadingString

======================
*/
void CG_LoadingString( const char *s ) {
	Q_strncpyz( cg.infoScreenText, s, sizeof( cg.infoScreenText ) );

	trap_UpdateScreen();
}

/*
===================
CG_LoadingItem
===================
*/
void CG_LoadingItem( int itemNum ) {}

/*
===================
CG_LoadingClient
===================
*/
void CG_LoadingClient( int clientNum ) {
	const char		*info;
	char			*skin;
	char			personality[MAX_QPATH];
	char			model[MAX_QPATH];
	char			iconName[MAX_QPATH];

	info = CG_ConfigString( CS_PLAYERS + clientNum );
	loadingPlayersPhase=qtrue;

	if ( loadingPlayerIconCount < MAX_LOADING_PLAYER_ICONS ) {
		Q_strncpyz( model, Info_ValueForKey( info, "model" ), sizeof( model ) );
		skin = Q_strrchr( model, '/' );
		if ( skin ) {
			*skin++ = '\0';
		} else {
			skin = "default";
		}

		Com_sprintf( iconName, MAX_QPATH, "players/%s/icon_%s", model, skin );
		
		loadingPlayerIcons[loadingPlayerIconCount] = trap_R_RegisterShaderNoMip( iconName );
		if ( !loadingPlayerIcons[loadingPlayerIconCount] ) {
			Com_sprintf( iconName, MAX_QPATH, "players/characters/%s/icon_%s", model, skin );
			loadingPlayerIcons[loadingPlayerIconCount] = trap_R_RegisterShaderNoMip( iconName );
		}
		if ( !loadingPlayerIcons[loadingPlayerIconCount] ) {
			Com_sprintf( iconName, MAX_QPATH, "players/%s/tier1/icon", model );
			loadingPlayerIcons[loadingPlayerIconCount] = trap_R_RegisterShaderNoMip( iconName );
		}
		if ( !loadingPlayerIcons[loadingPlayerIconCount] ) {
			loadingPlayerIcons[loadingPlayerIconCount] =
				trap_R_RegisterShaderNoMip("interface/ascendant/server-flow-v2/icon-users.png");
		}
		if ( loadingPlayerIcons[loadingPlayerIconCount] ) {
			loadingPlayerIconCount++;
		}
	}

	Q_strncpyz( personality, Info_ValueForKey( info, "n" ), sizeof(personality) );
	Q_CleanStr( personality );

	if( cgs.gametype == GT_SINGLE_PLAYER ) {
		trap_S_RegisterSound( va( "sound/player/announce/%s.ogg", personality ), qtrue );
	}

	CG_LoadingString( personality );
}


/*
====================
CG_DrawInformation

Draw all the status / pacifier stuff during level loading
====================
*/
void CG_DrawInformation( void ) {
	CG_DrawLoadingPanel();
}
