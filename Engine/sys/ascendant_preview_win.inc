/* Only the system file cache is touched off-thread. Renderer registrations,
 * pak decompression, and engine allocators still run on the game thread. */
#include <process.h>

#define PREVIEW_WARM_ROOTS 4
#define PREVIEW_WARM_DONE 32
#define PREVIEW_WARM_IMAGES 48
#define PREVIEW_WARM_BUDGET (128*1024*1024)
#define PREVIEW_WARM_FILE (32*1024*1024)

typedef struct {
	HANDLE thread;
	volatile LONG cancelled;
	char key[MAX_QPATH*3];
	char roots[PREVIEW_WARM_ROOTS][MAX_OSPATH];
	char pack[MAX_OSPATH], gameRoots[2][MAX_OSPATH];
	char images[PREVIEW_WARM_IMAGES][MAX_QPATH];
	int imageCount;
	char done[PREVIEW_WARM_DONE][MAX_QPATH*3];
	unsigned next;
	int tier;
} previewWarm_t;

static previewWarm_t previewWarm[3];
static previewWarm_t previewWarmAuraGroups[3];

static previewWarm_t *PreviewWarmJob(const char *path,int tier) {
	static const char prefix[]="effects/aura/ascendantKiGroup_v16_";
	if(tier) return &previewWarm[0];
	if(!Q_stricmpn(path,prefix,sizeof(prefix)-1)) {
		const char *suffix=path+sizeof(prefix)-1;
		if(suffix[0]>='0' && suffix[0]<='2' && !Q_stricmp(suffix+1,".png"))
			return &previewWarmAuraGroups[suffix[0]-'0'];
	}
	return &previewWarm[!Q_stricmpn(path,"effects/",8) ? 2 : 1];
}

static qboolean PreviewWarmStop(previewWarm_t *job) {
	return InterlockedCompareExchange(&job->cancelled,0,0)!=0;
}

static qboolean PreviewWarmAsset(const char *name, qboolean hasMaterials) {
	const char *ext=COM_GetExtension(name);
	if (!Q_stricmp(ext,"md3") || !Q_stricmp(ext,"iqm")) {
		char part[MAX_QPATH];
		COM_StripExtension(name,part,sizeof(part));
		return !Q_stricmp(part,"body") || !Q_stricmp(part,"lower") ||
		       !Q_stricmp(part,"upper") || !Q_stricmp(part,"head");
	}
	if (!Q_stricmp(ext,"zmesh") || !Q_stricmp(ext,"zanimation")) return qtrue;
	if (!Q_stricmp(ext,"skin") || !Q_stricmp(ext,"cfg")) return qtrue;
	if (hasMaterials || !Q_stricmpn(name,"icon",4)) return qfalse;
	return !Q_stricmp(ext,"png") || !Q_stricmp(ext,"jpg") || !Q_stricmp(ext,"tga") ||
	       !Q_stricmp(ext,"bmp") || !Q_stricmp(ext,"dds");
}

static void PreviewWarmRead(previewWarm_t *job,const char *path,byte *buffer,DWORD *budget,DWORD cap) {
	HANDLE file;
	DWORD length,read,want;
	LARGE_INTEGER size;

	if(!*budget || PreviewWarmStop(job)) return;
	file=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
		NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
	if(file==INVALID_HANDLE_VALUE) return;
	if(GetFileSizeEx(file,&size) && size.QuadPart>0 && size.QuadPart <= cap) {
		length=(DWORD)size.QuadPart;
		while(length && *budget && !PreviewWarmStop(job)) {
			want=length<128*1024?length:128*1024;
			if(want>*budget) want=*budget;
			if(!ReadFile(file,buffer,want,&read,NULL) || !read) break;
			length-=read;
			*budget-=read;
		}
	}
	CloseHandle(file);
}

static void PreviewWarmFolder(previewWarm_t *job,const char *path,byte *buffer,DWORD *budget) {
	WIN32_FIND_DATAA entry;
	HANDLE search;
	char pattern[MAX_OSPATH],file[MAX_OSPATH];

	if(strlen(path)+4>=sizeof(pattern)) return;
	_snprintf(pattern,sizeof(pattern),"%s\\*",path);
	search=FindFirstFileA(pattern,&entry);
	if(search==INVALID_HANDLE_VALUE) return;
	do {
		if(!*budget || PreviewWarmStop(job)) break;
		if(entry.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) continue;
		if(!PreviewWarmAsset(entry.cFileName,job->imageCount > 0) ||
			strlen(path)+strlen(entry.cFileName)+2>sizeof(file)) continue;
		_snprintf(file,sizeof(file),"%s\\%s",path,entry.cFileName);
		PreviewWarmRead(job,file,buffer,budget,PREVIEW_WARM_FILE);
	} while(FindNextFileA(search,&entry));
	FindClose(search);
}

static void PreviewWarmImages(previewWarm_t *job,byte *buffer,DWORD *budget) {
	static const char *extensions[]={".png",".tga",".jpg",".dds",".bmp"};
	char file[MAX_OSPATH];
	int image,root,ext;
	for(image=0;image<job->imageCount && *budget && !PreviewWarmStop(job);image++) {
		const char *name=job->images[image];
		qboolean suppliedExt=COM_GetExtension(name)[0]!=0;
		for(root=0;root<2 && job->gameRoots[root][0];root++) {
			if(strlen(job->gameRoots[root])+strlen(name)+6>=sizeof(file)) continue;
			for(ext=0;ext<(suppliedExt?1:ARRAY_LEN(extensions));ext++) {
				_snprintf(file,sizeof(file),"%s\\%s%s",job->gameRoots[root],name,suppliedExt?"":extensions[ext]);
				PreviewWarmRead(job,file,buffer,budget,PREVIEW_WARM_FILE);
			}
		}
	}
}

static unsigned WINAPI PreviewWarmWorker(void *context) {
	previewWarm_t *job=context;
	byte *buffer=malloc(128*1024);
	DWORD budget=PREVIEW_WARM_BUDGET;
	int i;
	char tierPath[MAX_OSPATH];
	if(!buffer) return 0;
	if(job->pack[0]) PreviewWarmRead(job,job->pack,buffer,&budget,PREVIEW_WARM_BUDGET);
	for(i=0;i<PREVIEW_WARM_ROOTS && job->roots[i][0] && !PreviewWarmStop(job);i++) {
		const char *root=job->roots[i];
		if(!job->tier) {
			PreviewWarmRead(job,root,buffer,&budget,PREVIEW_WARM_FILE);
			continue;
		}
		if(strlen(root)+9>=sizeof(tierPath)) continue;
		_snprintf(tierPath,sizeof(tierPath),"%s\\tier%d",root,job->tier);
		PreviewWarmFolder(job,tierPath,buffer,&budget);
		if(job->tier!=1) {
			_snprintf(tierPath,sizeof(tierPath),"%s\\tier1",root);
			PreviewWarmFolder(job,tierPath,buffer,&budget);
		}
		PreviewWarmFolder(job,root,buffer,&budget);
	}
	PreviewWarmImages(job,buffer,&budget);
	free(buffer);
	return 0;
}

static qboolean PreviewWarmPathValid(const char *path) {
	if(!path || !path[0] || strlen(path)>=MAX_QPATH*2 || strstr(path,"..")) return qfalse;
	return !strpbrk(path,"\\:*?\"");
}

qboolean Sys_PreviewWarmReady(const char *path,const char *alternate,int tier,
	int (*skinImages)(const char *,char [][MAX_QPATH],int,int)) {
	previewWarm_t *job=PreviewWarmJob(path,tier);
	const char *home,*base,*game;
	char key[sizeof(job->key)],pakEntry[MAX_QPATH*2];
	int i,n=0,r=0;
	if(!PreviewWarmPathValid(path) || (alternate[0] && !PreviewWarmPathValid(alternate)))
		return qtrue;
	if((tier && (Q_stricmpn(path,"players/",8) ||
	   (alternate[0] && Q_stricmpn(alternate,"players/",8)))) ||
		(!tier && Q_stricmpn(path,"players/",8) && Q_stricmpn(path,"interface/",10) && Q_stricmpn(path,"effects/",8)))
		return qtrue;
	Com_sprintf(key,sizeof(key),"%d:%s:%s",tier,path,alternate);
	if(job->thread && WaitForSingleObject(job->thread,0)!=WAIT_TIMEOUT) {
		CloseHandle(job->thread);
		job->thread=NULL;
		if(!PreviewWarmStop(job)) {
			Q_strncpyz(job->done[job->next++%PREVIEW_WARM_DONE],job->key,sizeof(job->done[0]));
		}
	}
	for(i=0;i<PREVIEW_WARM_DONE;i++) {
		if(!Q_stricmp(key,job->done[i])) return qtrue;
	}
	if(job->thread) {
		/* Let queued icons finish instead of cancelling them every time a page changes. */
		if(tier && Q_stricmp(key,job->key)) InterlockedExchange(&job->cancelled,1);
		return qfalse;
	}
	Q_strncpyz(job->key,key,sizeof(job->key));
	memset(job->roots,0,sizeof(job->roots));
	memset(job->gameRoots,0,sizeof(job->gameRoots));
	job->imageCount=0;
	job->pack[0]='\0';
	job->tier=tier;
	InterlockedExchange(&job->cancelled,0);
	base=Cvar_VariableString("fs_basepath");
	home=Cvar_VariableString("fs_homepath");
	game=Cvar_VariableString("fs_game");
	if(!*game) game=BASEGAME;
	if(tier && skinImages) {
		char skin[MAX_QPATH*2];
		if(*home && Q_stricmp(home,base))
			Q_strncpyz(job->gameRoots[r++],FS_BuildOSPath(home,game,""),sizeof(job->gameRoots[0]));
		Q_strncpyz(job->gameRoots[r],FS_BuildOSPath(base,game,""),sizeof(job->gameRoots[0]));
		Com_sprintf(skin,sizeof(skin),"%s/tier%d/default.skin",alternate[0]?alternate:path,tier);
		job->imageCount=skinImages(skin,job->images,0,PREVIEW_WARM_IMAGES);
		if(!job->imageCount && alternate[0]) {
			Com_sprintf(skin,sizeof(skin),"%s/tier%d/default.skin",path,tier);
			job->imageCount=skinImages(skin,job->images,0,PREVIEW_WARM_IMAGES);
		}
		if(!job->imageCount && tier!=1) {
			Com_sprintf(skin,sizeof(skin),"%s/tier1/default.skin",path);
			job->imageCount=skinImages(skin,job->images,0,PREVIEW_WARM_IMAGES);
		}
	}
	if(*home && Q_stricmp(base,home)) {
		Q_strncpyz(job->roots[n++],FS_BuildOSPath(home,game,path),sizeof(job->roots[0]));
		if(alternate[0])
			Q_strncpyz(job->roots[n++],FS_BuildOSPath(home,game,alternate),sizeof(job->roots[0]));
	}
	Q_strncpyz(job->roots[n++],FS_BuildOSPath(base,game,path),sizeof(job->roots[0]));
	if(alternate[0])
		Q_strncpyz(job->roots[n++],FS_BuildOSPath(base,game,alternate),sizeof(job->roots[0]));
	if(tier) {
		Com_sprintf(pakEntry,sizeof(pakEntry),"%s/animation.cfg",path);
		FS_PreviewPackPath(pakEntry,job->pack,sizeof(job->pack));
	} else FS_PreviewPackPath(path,job->pack,sizeof(job->pack));
	job->thread=(HANDLE)_beginthreadex(NULL,0,PreviewWarmWorker,job,0,NULL);
	if(!job->thread) return qtrue;
	SetThreadPriority(job->thread,THREAD_PRIORITY_BELOW_NORMAL);
	return qfalse;
}
