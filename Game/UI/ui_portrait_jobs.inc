
#define PORTRAIT_JOBS 1024
typedef struct {
	char model[MAX_QPATH], path[MAX_QPATH];
	int tier, state;
	qhandle_t image;
} portraitJob_t;

static portraitJob_t portraitJobs[PORTRAIT_JOBS];
static int portraitCount;
static qboolean portraitCaptureUnavailable;

int UI_BuildCombatPortrait(int tier)
{
	static playerInfo_t fighter;
	char model[MAX_QPATH], path[MAX_QPATH];
	if (!trap_CombatPortraitJob(model, path)) return -1;
	if (!UI_PlayerInfo_StepModelTier(&fighter, model, tier)) return 0;
	if (!fighter.legsModel || !fighter.animations[0].numFrames || !trap_PortraitBegin())
		return -1;
	UI_DrawPortraitPlayer(&fighter);
	return trap_PortraitEnd(path) ? 1 : -1;
}

static portraitJob_t *Portrait_Job(const char *model, int tier)
{
	int i;
	portraitJob_t *job;
	if (!model[0] || strlen(model) >= MAX_QPATH) return NULL;
	for (i = 0; i < portraitCount; i++)
		if (portraitJobs[i].tier == tier && !Q_stricmp(portraitJobs[i].model, model))
			return &portraitJobs[i];
	if (portraitCount >= PORTRAIT_JOBS) return NULL;
	job = &portraitJobs[portraitCount++];
	Q_strncpyz(job->model, model, sizeof(job->model));
	job->tier = tier;
	return job;
}

static qboolean Portrait_RosterModel(int index, char *model)
{
	const char *entry, *slash;
	if (index < 0 || index >= s_playermodel.nummodels) return qfalse;
	entry = s_playermodel.modelnames[index] + strlen("players/");
	slash = strchr(entry, '/');
	if (!slash || slash-entry >= MAX_QPATH-10 || Q_stricmpn(slash+1, "icon_", 5)) return qfalse;
	Com_sprintf(model, MAX_QPATH, "%.*s/%s", (int)(slash-entry), entry, slash+6);
	return qtrue;
}

/* Resolve a visible cached image before the first draw of its card. Only
 * cache misses enter the staged render queue. */
static void Portrait_Resolve(portraitJob_t *job)
{
	int status;
	uiClientState_t client;
	if(!job || (job->state && job->state!=3)) return;
	trap_GetClientState(&client);
	if(client.connState!=CA_DISCONNECTED) return;
	if(!job->state) {
		status=trap_PortraitLookup(job->model,job->tier,job->path);
		if(status!=2) {
			job->state=status && !portraitCaptureUnavailable?1:2;
			return;
		}
		job->state=3;
	}
	if(!PlayerModel_IconSlot() || !PlayerModel_IconReady(job->path)) return;
	job->image=trap_R_RegisterShaderNoMip(job->path);
	job->state=job->image || portraitCaptureUnavailable?2:1;
}

static qhandle_t Portrait_Image(const char *model, int tier)
{
	static int lookupFrame = -1;
	portraitJob_t *job;
	if (s_playermodelBanning || s_playermodelSelectingBot) return 0;
	job = Portrait_Job(model, tier);
	if (job && (!job->state || job->state == 3) && lookupFrame != uis.realtime &&
		!s_playermodel.previewPending &&
		(!s_playermodel.carouselShift || uis.realtime - s_playermodel.carouselStart >= 150)) {
		lookupFrame = uis.realtime;
		Portrait_Resolve(job);
	}
	return job ? job->image : 0;
}

/* Capture only the settled, selected form. Reuse its loaded model so cache
 * maintenance cannot walk the roster and fill the renderer with hidden assets. */
static void Portrait_Tick(void)
{
	portraitJob_t *job;
	static playerInfo_t portraitPlayer;
	int tier = MR_PreviewTier();
	if (s_playermodelBanning || s_playermodelSelectingBot || portraitCaptureUnavailable
		|| uis.realtime < portraitDue || s_playermodel.previewPending
		|| s_playermodel.loadedPreviewTier != tier
		|| Q_stricmp(s_playermodel.loadedPreview, s_playermodel.modelskin)
		|| !s_playermodel.playerinfo.legsModel || !s_playermodel.playerinfo.animations[0].numFrames
		|| trap_MemoryRemaining() < 32*1024*1024) return;
	job = Portrait_Job(s_playermodel.modelskin, tier);
	Portrait_Resolve(job);
	if (!job || job->state != 1) return;
	job->state = 2;
	if (!trap_PortraitBegin()) {
		portraitCaptureUnavailable = qtrue;
		return;
	}
	portraitPlayer = s_playermodel.playerinfo;
	memset(&portraitPlayer.legs, 0, sizeof(portraitPlayer.legs));
	memset(&portraitPlayer.torso, 0, sizeof(portraitPlayer.torso));
	memset(&portraitPlayer.head, 0, sizeof(portraitPlayer.head));
	portraitPlayer.newModel = qtrue;
	UI_DrawPortraitPlayer(&portraitPlayer);
	if (trap_PortraitEnd(job->path)) {
		job->image = trap_R_RegisterShaderNoMip(job->path);
		if (trap_Cvar_VariableValue("developer"))
			Com_Printf("Portrait cache: %s tier %d -> %s\n", job->model, job->tier, job->path);
	}
	portraitDue = uis.realtime + 250;
}

/* Default-skin portraits are consumed both by the live selector and by
 * older screens that enumerate players/.../icon_default.png. Backfill only
 * missing art, exact importer placeholders and our own previous output. */
#define PORTRAIT_BYTES 262488
#define PORTRAIT_FRAME_PATH "interface/ascendant/portrait-frame.png"
typedef struct {
    char path[MAX_QPATH];
    byte checksum[8]; /* Adler32 and IDAT CRC from the native single-IDAT PNG */
    int slots;
} portraitReceipt_t;
typedef struct {
    char receipt[128], files[4][128];
    int count, attempts;
    portraitReceipt_t old;
    portraitJob_t *job;
} portraitRepair_t;
static portraitRepair_t repair;
static byte portraitPng[PORTRAIT_BYTES], portraitOld[PORTRAIT_BYTES];

static int Portrait_Read(const char *path, void *data, int capacity) {
    fileHandle_t f=0;
    int len=trap_FS_FOpenFile(path,&f,FS_READ);
    if(!f)return -1;
    if(len>0 && len<=capacity)trap_FS_Read(data,len,f);
    trap_FS_FCloseFile(f);
    return len;
}
static qboolean Portrait_Write(const char *path,void *data,int len) {
    fileHandle_t f=0;
    trap_FS_FOpenFile(path,&f,FS_WRITE);
    if(!f)return qfalse;
    trap_FS_Write(data,len,f);
    trap_FS_FCloseFile(f);
    return qtrue;
}
static qboolean Portrait_Equal(const byte *a,const byte *b,int n) {
    int i;
    for(i=0;i<n;i++)if(a[i]!=b[i])return qfalse;
    return qtrue;
}
static qboolean Portrait_Placeholder(const byte *data,int len) {
    static byte frame[32768];
    static int size;
    if(!size)size=Portrait_Read(PORTRAIT_FRAME_PATH,frame,sizeof(frame));
    return len>0 && len<=sizeof(frame) && len==size && Portrait_Equal(data,frame,len);
}
static qboolean Portrait_CanFill(int i) {
    int n=Portrait_Read(repair.files[i],portraitOld,sizeof(portraitOld));
    if(n<=0 || Portrait_Placeholder(portraitOld,n))return qtrue;
    return (repair.old.slots & (1<<i)) && n==PORTRAIT_BYTES &&
        Portrait_Equal(portraitOld+n-20,repair.old.checksum,8);
}

static void Portrait_Publish(portraitJob_t *job) {
    portraitReceipt_t next;
    int i,changed=0;
    int n=Portrait_Read(job->path,portraitPng,sizeof(portraitPng));
    if(n!=PORTRAIT_BYTES || portraitPng[0]!=137 || portraitPng[1]!='P' ||
       portraitPng[2]!='N' || portraitPng[3]!='G' || portraitPng[n-8]!='I')return;
    memset(&next,0,sizeof(next));
    Q_strncpyz(next.path,job->path,sizeof(next.path));
    memcpy(next.checksum,portraitPng+n-20,8);
    for(i=0;i<repair.count;i++){
        if(!Portrait_CanFill(i))continue;
        if(!Portrait_Write(repair.files[i],portraitPng,n))continue;
        if(Portrait_Read(repair.files[i],portraitOld,sizeof(portraitOld))!=n ||
           !Portrait_Equal(portraitOld+n-20,next.checksum,8))continue;
        next.slots|=1<<i;
        changed++;
    }
    if(!changed)return;
    Portrait_Write(repair.receipt,&next,sizeof(next));
    if(trap_Cvar_VariableValue("developer"))
        Com_Printf("Portrait sync: %s tier %d -> %d files (%s)\n",job->model,job->tier,changed,job->path);
}

/* Check one directory or one tier at a time. Never load models which
 * already have their authored artwork. */
static void Portrait_CheckTier(const char *name,int tier) {
    int i,status;
    qboolean missing=qfalse;
    char base[128];
    fileHandle_t f;
    int n;
    portraitJob_t *job;
    Com_sprintf(base,sizeof(base),"players/%s/tier%d",name,tier);
    memset(&repair,0,sizeof(repair));
    Com_sprintf(repair.receipt,sizeof(repair.receipt),"interface/autoportraits/%s_t%d.sync",name,tier);
    Q_strlwr(repair.receipt);
    if(Portrait_Read(repair.receipt,&repair.old,sizeof(repair.old))!=sizeof(repair.old))
        memset(&repair.old,0,sizeof(repair.old));
    repair.old.path[MAX_QPATH-1]=0;
    Com_sprintf(repair.files[0],128,"%s/icon.png",base);
    Com_sprintf(repair.files[1],128,"interface/portraits/%s/tier%d/icon.png",name,tier);
    Q_strlwr(repair.files[1]);
    repair.count=tier==1?4:2;
    if(tier==1){
        Com_sprintf(repair.files[2],128,"players/%s/icon_default.png",name);
        Com_sprintf(repair.files[3],128,"interface/portraits/%s/icon_default.png",name);
        Q_strlwr(repair.files[3]);
    }
    for(i=0;i<repair.count;i++){
        /* A separate tier thumbnail is optional on legacy rosters. */
        if(i==1 && !repair.old.slots)continue;
        f=0;
        n=trap_FS_FOpenFile(repair.files[i],&f,FS_READ);
        if(f)trap_FS_FCloseFile(f);
        if(n<=0 || (n<=32768 && Portrait_CanFill(i))){missing=qtrue;break;}
    }
    if(!missing && !repair.old.slots)return;
    job=Portrait_Job(va("%s/default",name),tier);
    if(!job)return;
    status=trap_PortraitLookup(job->model,tier,job->path);
    if(!status || (status==2 && !missing && !strcmp(job->path,repair.old.path)))return;
    if(status==2){
        Portrait_Publish(job);
        if(!job->image)job->state=3;
    }else repair.job=job;
}

void UI_PortraitMaintenance(void) {
    static char dirs[16384],name[MAX_QPATH];
    static int started,remaining,offset,tier,due;
    static playerInfo_t fighter;
    portraitJob_t *job;
    uiClientState_t state;
    int i,n;
    if(portraitCaptureUnavailable || uis.realtime<due)return;
    if(started && !remaining && !tier && !repair.job)return;
    trap_GetClientState(&state);
    if(state.connState!=CA_DISCONNECTED)return;
    if(!started){
        started=1;
        remaining=trap_FS_GetFileList("players/","/",dirs,sizeof(dirs));
        return;
    }
    job=repair.job;
    if(job){
        /* The selector may have finished this same portrait in the meantime. */
        if(job->image || job->state==3){
            Portrait_Publish(job);
            repair.job=NULL;
            return;
        }
        if(trap_MemoryRemaining()<48*1024*1024)return;
        if(!UI_PlayerInfo_StepModelTier(&fighter,job->model,job->tier)){
            if(++repair.attempts>600)repair.job=NULL;
            return;
        }
        repair.job=NULL;
        due=uis.realtime+130;
        if(!fighter.legsModel || !fighter.animations[0].numFrames || !trap_PortraitBegin())return;
        UI_DrawPortraitPlayer(&fighter);
        if(trap_PortraitEnd(job->path)){
            Portrait_Publish(job);
            job->state=3;
        }
        return;
    }
    if(!tier){
        if(!remaining)return;
        remaining--;
        n=strlen(dirs+offset);
        Q_strncpyz(name,dirs+offset,sizeof(name));
        offset+=n+1;
        if(!n || n>=MAX_QPATH-10)return;
        if(name[n-1]=='/')name[--n]=0;
        if(!n || !Q_stricmp(name,"ascendant_template"))return;
        for(i=0;i<n;i++)
            if(!Q_isalpha(name[i]) && (name[i]<'0'||name[i]>'9') && name[i]!='_' && name[i]!='-')return;
        if(!trap_FS_FOpenFile(va("players/%s/tier1/default.skin",name),NULL,FS_READ) ||
           (!trap_FS_FOpenFile(va("players/%s/animation.cfg",name),NULL,FS_READ) &&
            !trap_FS_FOpenFile(va("players/characters/%s/animation.cfg",name),NULL,FS_READ)))return;
        tier=1;
    }
    /* One real tier per frame. Skip gaps without waiting eight frames per fighter. */
    while(tier<=8){
        int current=tier++;
        if(!trap_FS_FOpenFile(va("players/%s/tier%d/tier.cfg",name,current),NULL,FS_READ))continue;
        Portrait_CheckTier(name,current);
        break;
    }
    if(tier>8)tier=0;
}

