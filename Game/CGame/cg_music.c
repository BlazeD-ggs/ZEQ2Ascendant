#include "cg_local.h"

#define MUSIC_FOLDER_TRACKS 128
#define MUSIC_FIGHT_RELEASE_MS 2500
#define MUSIC_AMBIENT_GAP_MS 12000
#define MUSIC_AMBIENT_GAP_RANGE 13001

int trap_S_MusicDuration(const char *path);

typedef struct {
	char path[MAX_QPATH];
	int duration;
} folderTrack_t;

typedef struct {
	folderTrack_t tracks[MUSIC_FOLDER_TRACKS];
	int count, last;
} musicFolder_t;

enum { MUSIC_LEGACY, MUSIC_FIGHT, MUSIC_AMBIENT };
static struct {
	musicFolder_t fight, ambient;
	int mode, until, combatUntil, lastFrame;
	qboolean playing;
} folderMusic;

static int CG_LegacyMusicType(const playerState_t *ps) {
	qboolean low = ps->powerLevel[plHealth] < ps->powerLevel[plMaximum]*.4f;
	if (ps->bitFlags & isTransforming) return transform;
	if (ps->bitFlags & isStruggling) return struggle;
	if (ps->bitFlags & isUnsafe) return battle;
	if ((ps->bitFlags & isTargeted) || ps->lockedTarget > 0) return low ? standoffDanger : standoff;
	if (low) return idleDanger;
	return (ps->bitFlags & underWater) ? idleWater : idle;
}

static int CG_PlayLegacyTrack(int now) {
	int index, type = cgs.music.currentType;
	int size = cgs.music.typeSize[type];
	const char *path;
	if (size <= 0) {
		trap_S_StopBackgroundTrack();
		return now+5000;
	}
	index = cgs.music.random ? rand()%size : (cgs.music.lastTrack[type]+1)%size;
	if (index == cgs.music.lastTrack[type]) index = (index+1)%size;
	cgs.music.lastTrack[type] = index;
	path = va("music/%s",cgs.music.playlist[type][index]);
	trap_S_StartBackgroundTrack(path,path);
	return now+(int)Com_Clamp(1000,300000,cgs.music.trackLength[type][index]);
}

static int CG_MusicMilliseconds(const char *value) {
	const char *seconds = strchr(value,':');
	int prefix = atoi(value);
	if (!seconds) return (int)Com_Clamp(0,3600,prefix)*1000;
	return ((int)Com_Clamp(0,60,prefix)*60+(int)Com_Clamp(0,59,atoi(seconds+1)))*1000;
}

static void CG_ParsePlaylist(void) {
	fileHandle_t file;
	char *token,*parse;
	int length,type=-1,track;
	qboolean section=qfalse;
	static char contents[32000],paths[MUSICTYPES][32][MAX_QPATH];
	cgs.music.started = qtrue;
	cgs.music.currentType = -1;
	for (track=0;track<MUSICTYPES;track++) cgs.music.lastTrack[track] = -1;
	length = trap_FS_FOpenFile("music/playlist.cfg",&file,FS_READ);
	if (!file) return;
	if (length <= 0 || length >= sizeof(contents)) {
		trap_FS_FCloseFile(file);
		return;
	}
	trap_FS_Read(contents,length,file);
	trap_FS_FCloseFile(file);
	contents[length] = 0;
	parse = contents;
	while ((token=COM_Parse(&parse))[0]) {
		if (!Q_stricmp(token,"type")) cgs.music.random = !Q_stricmp(COM_Parse(&parse),"random");
		else if (!Q_stricmp(token,"fade")) cgs.music.fadeAmount = CG_MusicMilliseconds(COM_Parse(&parse));
		else if (token[strlen(token)-1] == '{') {
			if (++type >= MUSICTYPES) break;
			section = qtrue;
		} else if (token[0] == '}') section = qfalse;
		else if (section) {
			track = cgs.music.typeSize[type];
			if (track < ARRAY_LEN(paths[type]) && strlen(token)+sizeof("music/")<=MAX_QPATH) {
				Q_strncpyz(paths[type][track],token,sizeof(paths[type][track]));
				cgs.music.playlist[type][track] = paths[type][track];
				cgs.music.trackLength[type][track] = CG_MusicMilliseconds(COM_Parse(&parse));
				cgs.music.typeSize[type]++;
			} else COM_Parse(&parse);
		}
	}
}

static void CG_ScanMusicFolder(const char *directory,musicFolder_t *folder) {
	int count,i;
	char *name;
	static char files[16384];
	folder->last = -1;
	count = trap_FS_GetFileList(directory,".ogg",files,sizeof(files));
	for (name=files,i=0;i<count && folder->count<MUSIC_FOLDER_TRACKS;i++,name+=strlen(name)+1) {
		if (strchr(name,'/') || strchr(name,'\\') || strlen(directory)+strlen(name)+2>MAX_QPATH) continue;
		Com_sprintf(folder->tracks[folder->count++].path,MAX_QPATH,"%s/%s",directory,name);
	}
}

static int CG_PlayFolderTrack(musicFolder_t *folder) {
	int start;
	int i,index;
	folderTrack_t *track;
	if (!folder->count) return 5000;
	start = rand()%folder->count;
	for (i=0;i<=folder->count;i++) {
		if (i == folder->count) {
			if (folder->last < 0) break;
			index = folder->last;
		} else {
			index = (start+i)%folder->count;
			if (index == folder->last) continue;
		}
		track = &folder->tracks[index];
		if (!track->duration) {
			track->duration = trap_S_MusicDuration(track->path);
			if (track->duration <= 0) track->duration = -1;
		}
		if (track->duration < 0) continue;
		trap_S_StartBackgroundTrack(track->path,track->path);
		folder->last = index;
		return track->duration;
	}
	folder->count = 0;
	trap_S_StopBackgroundTrack();
	return 5000;
}

static qboolean CG_MusicCombat(const playerState_t *ps) {
	int target = ps->lockedTarget-1;
	if (ps->persistant[PERS_TEAM]==TEAM_SPECTATOR && !(ps->pm_flags & PMF_FOLLOW)) return qfalse;
	if (ps->bitFlags & (isUnsafe|usingMelee|isStruggling|isTargeted)) return qtrue;
	return target>=0 && target<MAX_CLIENTS && target!=ps->clientNum
		&& cgs.clientinfo[target].infoValid && cgs.clientinfo[target].team!=TEAM_SPECTATOR
		&& (cgs.gametype<GT_TEAM || cgs.clientinfo[target].team!=ps->persistant[PERS_TEAM]);
}

void CG_PrepareMatchMusic(void) {
	if (cgs.music.started) return;
	CG_ParsePlaylist();
	memset(&folderMusic,0,sizeof(folderMusic));
	folderMusic.mode = -1;
	CG_ScanMusicFolder("music/fight",&folderMusic.fight);
	CG_ScanMusicFolder("music/ambient",&folderMusic.ambient);
}

void CG_CheckMusic(void) {
	const playerState_t *ps = &cg.predictedPlayerState;
	int mode,type,now,duration;
	qboolean combat;
	CG_PrepareMatchMusic();
	type = CG_LegacyMusicType(ps);
	now = trap_Milliseconds();
	if (now == folderMusic.lastFrame) return;
	folderMusic.lastFrame = now;
	if (CG_MusicCombat(ps)) folderMusic.combatUntil = now+MUSIC_FIGHT_RELEASE_MS;
	combat = now<folderMusic.combatUntil;
	mode = type==transform ? MUSIC_LEGACY : combat ? MUSIC_FIGHT : MUSIC_AMBIENT;
	if (mode != folderMusic.mode) {
		folderMusic.mode = mode;
		folderMusic.playing = qfalse;
		folderMusic.until = now;
		if (mode == MUSIC_AMBIENT) {
			trap_S_StopBackgroundTrack();
			folderMusic.until = now+MUSIC_AMBIENT_GAP_MS+rand()%MUSIC_AMBIENT_GAP_RANGE;
		}
	}
	if (mode == MUSIC_LEGACY && type != cgs.music.currentType) folderMusic.until = now;
	if (now < folderMusic.until) return;
	if (mode == MUSIC_FIGHT) {
		if (!folderMusic.fight.count) trap_S_StopBackgroundTrack();
		duration = CG_PlayFolderTrack(&folderMusic.fight);
	}
	else if (mode == MUSIC_AMBIENT) {
		if (folderMusic.playing) {
			trap_S_StopBackgroundTrack();
			folderMusic.playing = qfalse;
			duration = MUSIC_AMBIENT_GAP_MS+rand()%MUSIC_AMBIENT_GAP_RANGE;
		} else {
			duration = CG_PlayFolderTrack(&folderMusic.ambient);
			folderMusic.playing = folderMusic.ambient.count>0;
		}
	} else {
		cgs.music.currentType = type;
		duration = CG_PlayLegacyTrack(now)-now;
	}
	folderMusic.until = now+duration;
}
