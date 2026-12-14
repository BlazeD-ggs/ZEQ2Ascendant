#ifndef ASCENDANT_MAP_MODES_H
#define ASCENDANT_MAP_MODES_H

#include "ascendant_tournament.h"

enum {
	ASC_MAP_FFA, ASC_MAP_STRUGGLE, ASC_MAP_TEAMROUNDS, ASC_MAP_TEAMDUEL,
	ASC_MAP_BRSOLO, ASC_MAP_BRDUOS, ASC_MAP_TOP, ASC_MAP_TOURNAMENT, ASC_MAP_MODE_COUNT
};

#ifdef ASC_MAP_MODES_IMPLEMENTATION
int ASC_MapModeNumber(const char *name) {
	static const char *names[] = {
		"ffa", "struggle", "teamrounds", "teamduel", "brsolo", "brduos", "top", "tournament"
	};
	int i;
	for (i=0; i<ARRAY_LEN(names); i++) if (!Q_stricmp(name,names[i])) return i;
	return -1;
}

/* Read data, not console commands. In modes that list maps, the file replaces
 * the default allowlist. An absent/empty mode keeps its built-in behavior. */
qboolean ASC_ModeMapAllowed(int mode,const char *map) {
	static char contents[16384];
	static qboolean loaded;
	char modeName[24], *cursor, *token;
	qboolean hasList=qfalse;
	if (mode<0 || mode>=ASC_MAP_MODE_COUNT || !map || !map[0]) return qfalse;
	if (mode==ASC_MAP_STRUGGLE) return qtrue;
	if (!loaded) {
		fileHandle_t file=0;
		int length=trap_FS_FOpenFile("ascendant_map_modes.cfg",&file,FS_READ);
		if (file) {
			if (length>0 && length<(int)sizeof(contents)) trap_FS_Read(contents,length,file);
			trap_FS_FCloseFile(file);
		}
		loaded=qtrue;
	}
	cursor=contents;
	while ((token=COM_ParseExt(&cursor,qtrue))[0]) {
		Q_strncpyz(modeName,token,sizeof(modeName));
		token=COM_ParseExt(&cursor,qfalse);
		if (!token[0]) continue;
		if (ASC_MapModeNumber(modeName)==mode) {
			hasList=qtrue;
			if (!Q_stricmp(token,map) || !strcmp(token,"*")) return qtrue;
		}
	}
	if (hasList) return qfalse;
	if (mode==ASC_MAP_TOURNAMENT) return ASC_TournamentArena(map);
	if (mode==ASC_MAP_TOP) return !Q_stricmp(map,"TournamentOfPower") || !Q_stricmp(map,"TournamentOfPowerRuins");
	return qtrue;
}
#else
int ASC_MapModeNumber(const char *name);
qboolean ASC_ModeMapAllowed(int mode,const char *map);
#endif
#endif
