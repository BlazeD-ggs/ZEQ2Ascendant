#define ASC_UNIFORM_ENGINE
#include "../../Game/ascendant_uniforms.inc"
#undef ASC_UNIFORM_ENGINE

static unsigned CL_PortraitHash(unsigned hash, const char *name)
{
	while (*name) hash = (hash ^ (unsigned char)*name++) * 16777619u;
	return hash;
}

static unsigned CL_PortraitFolder(const char *folder, int depth)
{
	int i, count;
	unsigned stamp = 0;
	char path[MAX_OSPATH];
	char **files = FS_ListFiles(folder, "", &count);
	for (i = 0; i < count; i++) {
		const char *ext = COM_GetExtension(files[i]);
		/* The flight and transformation geometry is only drawn by CGame.
		 * Outfit shaders have their own per-model fingerprints below. */
		if (!Q_stricmp(folder, "scripts") &&
			(!Q_stricmp(files[i], "ascendantFlightTransform.shader") ||
			!Q_stricmpn(files[i], "ascendant_uniform_local_", sizeof("ascendant_uniform_local_")-1)))
			continue;
		if (!ext[0] || !Q_stricmpn(files[i], "icon", 4)
			|| !Q_stricmp(ext, "ogg") || !Q_stricmp(ext, "wav")) continue;
		Com_sprintf(path, sizeof(path), "%s/%s", folder, files[i]);
		stamp += CL_PortraitHash(FS_FileStamp(path) ^ 2166136261u, files[i]);
	}
	FS_FreeFileList(files);
	if (depth <= 0) return stamp;
	files = FS_ListFiles(folder, "/", &count);
	for (i = 0; i < count; i++) {
		if (files[i][0] == '.' || !Q_stricmpn(files[i], "tier", 4)
			|| !Q_stricmpn(files[i], "uniforms", 8)) continue;
		Com_sprintf(path, sizeof(path), "%s/%s", folder, files[i]);
		if (path[strlen(path)-1] == '/') path[strlen(path)-1] = 0;
		stamp += CL_PortraitHash(CL_PortraitFolder(path, depth-1), files[i]);
	}
	FS_FreeFileList(files);
	return stamp;
}

#define PORTRAIT_CACHE "interface/autoportraits/"

static qboolean CL_PortraitCachePath(const char *path)
{
	int i;
	if (!path || Q_strncmp(path, PORTRAIT_CACHE, sizeof(PORTRAIT_CACHE)-1)) return qfalse;
	path += sizeof(PORTRAIT_CACHE)-1;
	for (i = 0; i < 17 && path[i]; i++) {
		if (i == 8) {
			if (path[i] != '_') return qfalse;
		} else if (!strchr("0123456789abcdef", path[i])) return qfalse;
	}
	return i == 17 && !strcmp(path+i, ".png");
}

static int CL_PortraitLookup(const char *identity, int tier, char *path)
{
	char name[MAX_QPATH], canonical[MAX_QPATH], folder[MAX_OSPATH], *skin, *c;
	unsigned key, stamp;
	static unsigned shared, baseStamp;
	static char baseModel[MAX_QPATH];
	static int fsChecksum;
	fileHandle_t image;
	int length;
	if (!path) return 0;
	*path = 0;
	if (!identity || !*identity || strlen(identity) >= sizeof(name)
		|| tier < 1 || tier > 8) return 0;
	Q_strncpyz(name, identity, sizeof(name));
	skin = strchr(name, '/');
	if (!skin || skin == name || !skin[1]) return 0;
	for (c = name; *c; c++)
		if (c != skin && !Q_isalpha(*c) && (*c < '0' || *c > '9') && *c != '_' && *c != '-') return 0;
	*skin++ = 0;

	/* Unchanged assets hit the same file on the next launch. Existing shipped
	 * portraits are independent of this cache and can always serve as fallback. */
	if (!shared || fsChecksum != clc.checksumFeed) {
		fsChecksum = clc.checksumFeed;
		baseModel[0] = 0;
		shared = CL_PortraitFolder("scripts", 0) + FS_FileStamp("players/tierDefault.cfg")
			+ FS_FileStamp("interface/ascendant/portrait-frame.png")
			+ CL_PortraitFolder("effects/aura", 0) + 8u;
	}
	Q_strncpyz(canonical, identity, sizeof(canonical));
	Q_strlwr(canonical);
	key = CL_PortraitHash(2166136261u + tier, canonical);
	if (strcmp(baseModel, name)) {
		Q_strncpyz(baseModel, name, sizeof(baseModel));
		Com_sprintf(folder, sizeof(folder), "players/%s", name);
		baseStamp = CL_PortraitFolder(folder, 2);
		Com_sprintf(folder, sizeof(folder), "players/%s/tier1", name);
		baseStamp += CL_PortraitFolder(folder, 2);
	}
	stamp = shared + baseStamp;
	Com_sprintf(folder,sizeof(folder),"scripts/ascendant_uniform_local_%s_default.shader",name);
	Q_strlwr(folder);
	stamp += FS_FileStamp(folder);
	/* Refresh the corrected Kaioken preview without invalidating the roster. */
	if (tier == 2 && !Q_stricmp(name, "goku")) stamp += 1u;
	if (tier > 1) {
		Com_sprintf(folder, sizeof(folder), "players/%s/tier%d", name, tier);
		stamp += CL_PortraitFolder(folder, 2);
	}
	if (!Q_stricmpn(skin, "uniform_", 8) || !Q_stricmp(name, "gokusuper")) {
		ascUniform_t uniform;
		const char *id = !Q_stricmp(name, "gokusuper") ? "emblem" : skin+8;
		Asc_ResolveUniform(&uniform,name,va("uniform_%s",id));
		if(uniform.folder[0]) {
			Com_sprintf(folder,sizeof(folder),"%s/tier%d",uniform.folder,tier);
			stamp += CL_PortraitFolder(folder,2);
			stamp += CL_PortraitFolder(uniform.folder,1);
			Com_sprintf(folder,sizeof(folder),"scripts/ascendant_uniform_local_%s_%s.shader",name,id);
			Q_strlwr(folder);
			stamp += FS_FileStamp(folder);
			if(uniform.linked) {
				Com_sprintf(folder,sizeof(folder),"players/%s",uniform.character);
				stamp += CL_PortraitFolder(folder,2);
				Com_sprintf(folder,sizeof(folder),"players/%s/tier1",uniform.character);
				stamp += CL_PortraitFolder(folder,2);
				if(tier>1) {
					Com_sprintf(folder,sizeof(folder),"players/%s/tier%d",uniform.character,tier);
					stamp += CL_PortraitFolder(folder,2);
				}
			}
		}
	}
	Com_sprintf(path, MAX_QPATH, PORTRAIT_CACHE "%08x_%08x.png", key, stamp);
	length = FS_FOpenFileRead(path, &image, qfalse);
	if (image) FS_FCloseFile(image);
	/* The capture writer has a fixed size. An interrupted write is a miss. */
	return length == 262488 ? 2 : 1;
}


static qboolean CL_EndPortrait(const char *path)
{
	char **files, old[MAX_QPATH];
	int i, count;
	if (!re.EndPortrait) return qfalse;
	if (!CL_PortraitCachePath(path)) return re.EndPortrait(NULL);
	if (!re.EndPortrait(path)) return qfalse;
	files = FS_ListFiles("interface/autoportraits", ".png", &count);
	for (i = 0; i < count; i++) {
		if (Q_strncmp(files[i], path+sizeof(PORTRAIT_CACHE)-1, 9)) continue;
		Com_sprintf(old, sizeof(old), PORTRAIT_CACHE "%s", files[i]);
		if (CL_PortraitCachePath(old) && strcmp(path, old)) FS_HomeRemove(old);
	}
	FS_FreeFileList(files);
	return qtrue;
}

/* Combat requests only portraits actually drawn. Render one work item outside
 * CGame's scene, reusing the selector's staged model loading and framing. */
typedef struct {
	char identity[MAX_QPATH];
	char path[MAX_QPATH];
	int tier;
	qhandle_t image;
	qboolean resolved;
} clPortraitJob_t;

static clPortraitJob_t clPortraitJobs[512];
static int clPortraitCount, clPortraitNext, clPortraitDue, clPortraitStarted;
static clPortraitJob_t *clPortraitWork;

static void CL_ResetPortraitJobs(void)
{
	clPortraitCount = clPortraitNext = clPortraitDue = clPortraitStarted = 0;
	clPortraitWork = NULL;
}

qhandle_t CL_CombatPortrait(const char *model, const char *skin, int tier)
{
	char identity[MAX_QPATH];
	clPortraitJob_t *job;
	int i;
	if (cls.state != CA_ACTIVE || cl_connectedToPureServer || !model || !*model ||
		tier < 1 || tier > 8) return 0;
	if (!skin || !*skin) skin = "default";
	if (strlen(model) + strlen(skin) + 1 >= sizeof(identity)) return 0;
	Com_sprintf(identity, sizeof(identity), "%s/%s", model, skin);
	for (i = 0; i < clPortraitCount; ++i) {
		job = &clPortraitJobs[i];
		if (job->tier == tier && !Q_stricmp(job->identity, identity)) return job->image;
	}
	if (clPortraitCount == ARRAY_LEN(clPortraitJobs)) return 0;
	job = &clPortraitJobs[clPortraitCount++];
	memset(job, 0, sizeof(*job));
	Q_strncpyz(job->identity, identity, sizeof(job->identity));
	job->tier = tier;
	return 0;
}

void CL_ServiceCombatPortraits(void)
{
	clPortraitJob_t *job;
	int status;
	if (!uivm || cls.state != CA_ACTIVE || cl_connectedToPureServer ||
		(Key_GetCatcher() & KEYCATCH_UI) || clPortraitNext >= clPortraitCount ||
		cls.realtime < clPortraitDue || Hunk_MemoryRemaining() < 32 * 1024 * 1024)
		return;
	job = &clPortraitJobs[clPortraitNext];
	if (!job->resolved) {
		job->resolved = qtrue;
		status = CL_PortraitLookup(job->identity, job->tier, job->path);
		if (status == 2) job->image = re.RegisterShaderNoMip(job->path);
		clPortraitStarted = cls.realtime;
	}
	if (*job->path && !job->image && cls.realtime - clPortraitStarted < 5000) {
		clPortraitWork = job;
		status = VM_Call(uivm, UI_BUILD_COMBAT_PORTRAIT, job->tier);
		clPortraitWork = NULL;
		if (!status) return;
		if (status == 1) {
			job->image = re.RegisterShaderNoMip(job->path);
			Com_DPrintf("Combat portrait: %s tier %d -> %s\n", job->identity, job->tier, job->path);
		}
	}
	clPortraitNext++;
	clPortraitDue = cls.realtime + (job->image ? 75 : 250);
}
