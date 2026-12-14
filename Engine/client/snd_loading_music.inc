/* Independent loading music, not a map/UI-owned background track. Keep only
 * compressed OGG in zone memory so hunk/VFS reloads cannot invalidate playback.
 * Raw stream 127 is outside the 64-client VoIP range. No full PCM preload. */
#ifdef USE_CODEC_VORBIS
#include <../ogg_vorbis/vorbis/vorbisfile.h>
static struct {
	byte *data;int length,position,started,fadeAt,queuedUntil;
	qboolean attempted,fading,pending,menu;
	OggVorbis_File decoder;
	char intro[MAX_QPATH],loop[MAX_QPATH];
	short pcm[4096];
	int frames,index,rate,channels;
	int menuLastCallback, menuMaxGap, menuSamples;
	double phase;
	float volume;
} loadingMusic;
static char lastLoadingTrack[MAX_QPATH];
static qboolean menuStreamAfterCinematic;
static qboolean S_LoadingDMA(void) {
	return s_backend && !Q_stricmp(s_backend->string,"base") && dma.buffer;
}
static qboolean S_LoadingMusicScreen(void) {
	return cls.state>=CA_CONNECTING && cls.state<=CA_PRIMED;
}
static size_t S_LoadingRead(void *out,size_t size,size_t count,void *source) {
	size_t available;
	if(!size || !count) return 0;
	available=(loadingMusic.length-loadingMusic.position)/size;
	if(count>available) count=available;
	memcpy(out,loadingMusic.data+loadingMusic.position,count*size);
	loadingMusic.position+=count*size;return count;
}
static int S_LoadingSeek(void *source,ogg_int64_t offset,int origin) {
	ogg_int64_t position=offset;
	if(origin==SEEK_CUR) position+=loadingMusic.position;
	else if(origin==SEEK_END) position+=loadingMusic.length;
	else if(origin!=SEEK_SET) return -1;
	if(position<0 || position>loadingMusic.length) return -1;
	loadingMusic.position=(int)position;return 0;
}
static long S_LoadingTell(void *source) {return loadingMusic.position;}
static void S_LoadingMusicClose(void) {
	if(loadingMusic.data) {ov_clear(&loadingMusic.decoder);Z_Free(loadingMusic.data);loadingMusic.data=NULL;}
}
static void S_LoadingMusicResetUnlocked(void) {
	S_LoadingMusicClose();memset(&loadingMusic,0,sizeof(loadingMusic));
}
static void S_LoadingMusicReset(void) {
	qboolean lock=S_LoadingDMA();
	if(lock) SNDDMA_BeginPainting();
	S_LoadingMusicResetUnlocked();
	if(lock) SNDDMA_Submit();
}
static void S_LoadingMusicFlush(void) {loadingMusic.queuedUntil=Sys_Milliseconds();}
static qboolean S_LoadingMusicDefer(const char *intro,const char *loop) {
	if(!loadingMusic.data && !S_LoadingMusicScreen()) return qfalse;
	Q_strncpyz(loadingMusic.intro,intro?intro:"",sizeof(loadingMusic.intro));
	Q_strncpyz(loadingMusic.loop,loop?loop:"",sizeof(loadingMusic.loop));loadingMusic.pending=qtrue;
	return qtrue;
}
static qboolean S_OpenLoadingTrack(const char *path) {
	fileHandle_t file;
	int length;
	vorbis_info *info;
	ov_callbacks callbacks={S_LoadingRead,S_LoadingSeek,NULL,S_LoadingTell};
	length=FS_FOpenFileRead(path,&file,qtrue);
	if (length<0 || !file) return qfalse;
	if (!length || length>16*1024*1024) {
		FS_FCloseFile(file);
		return qfalse;
	}
	loadingMusic.data=Z_Malloc(length);
	loadingMusic.length=length;
	loadingMusic.position=0;
	if (FS_Read(loadingMusic.data,length,file)!=length) {
		FS_FCloseFile(file);
		Z_Free(loadingMusic.data);
		loadingMusic.data=NULL;
		return qfalse;
	}
	FS_FCloseFile(file);
	if (ov_open_callbacks(&loadingMusic,&loadingMusic.decoder,NULL,0,callbacks)<0) {
		Z_Free(loadingMusic.data);
		loadingMusic.data=NULL;
		return qfalse;
	}
	info=ov_info(&loadingMusic.decoder,-1);
	if (!info || info->channels<1 || info->channels>2 || info->rate<8000 || info->rate>96000) {
		S_LoadingMusicClose();
		return qfalse;
	}
	loadingMusic.frames=loadingMusic.index=loadingMusic.rate=0;
	loadingMusic.phase=0;
	Com_DPrintf("Ascendant loading music: %s\n",path);
	return qtrue;
}

static void S_LoadingMusicVolume(void) {
	loadingMusic.volume=(s_musicVolume?s_musicVolume->value:0)
		*(s_volume?s_volume->value:1)*(s_muted && s_muted->integer?0:1);
}

static qboolean S_StartMenuStream(const char *intro,const char *loop) {
	vorbis_info *info;
	qboolean opened;
	if (!S_LoadingDMA() || !intro || !loop ||
		Q_stricmp(intro,"music/menu.ogg") || Q_stricmp(loop,intro)) return qfalse;
	if (cls.state==CA_CINEMATIC) {
		menuStreamAfterCinematic=qtrue;
		return qtrue;
	}
	if (cls.state!=CA_DISCONNECTED) return qfalse;
	menuStreamAfterCinematic=qfalse;
	SNDDMA_BeginPainting();
	if (loadingMusic.menu && loadingMusic.data) {
		SNDDMA_Submit();
		return qtrue;
	}
	S_LoadingMusicResetUnlocked();
	SNDDMA_Submit();
	if(si.StopBackgroundTrack) si.StopBackgroundTrack();

	/* Publish the decoder only once initialized. The callback ignores it
	 * while rate is zero, and the SDL lock protects close and publication. */
	SNDDMA_BeginPainting();
	opened=S_OpenLoadingTrack(intro);
	if (opened) {
		info=ov_info(&loadingMusic.decoder,-1);
		loadingMusic.rate=info->rate;
		loadingMusic.channels=info->channels;
		loadingMusic.started=Sys_Milliseconds()-600;
		loadingMusic.menuLastCallback=0;
		loadingMusic.menu=qtrue;
		S_LoadingMusicVolume();
	}
	SNDDMA_Submit();
	return opened;
}

static void S_StopMenuStream(void) {
	menuStreamAfterCinematic=qfalse;
	if(!loadingMusic.menu) return;
	S_LoadingMusicReset();
}

static qboolean S_ChooseLoadingTrack(void) {
	char **files, path[MAX_QPATH];
	int count,i,start;
	qboolean played=qfalse, repeat=qfalse;
	files=FS_ListFiles("music/loading",".ogg",&count);
	start=count ? rand()%count : 0;
	for (i=0;i<count;i++) {
		const char *name=files[(start+i)%count];
		if (strchr(name,'/') || strchr(name,'\\') || strlen(name)>=sizeof(path)-sizeof("music/loading/")+1) continue;
		Com_sprintf(path,sizeof(path),"music/loading/%s",name);
		if (!Q_stricmp(lastLoadingTrack,path)) { repeat=qtrue; continue; }
		if (S_OpenLoadingTrack(path)) {
			Q_strncpyz(lastLoadingTrack,path,sizeof(lastLoadingTrack));
			played=qtrue;
			break;
		}
	}
	if (files) FS_FreeFileList(files);
	if (played) return qtrue;
	if (repeat && S_OpenLoadingTrack(lastLoadingTrack)) return qtrue;
	lastLoadingTrack[0]=0;
	return qfalse;
}

static void S_LoadingMusicUpdateUnlocked(void) {
	int now=Sys_Milliseconds(),bytes,part,frames,i,tries,rate,channels,limit,resampled;
	short pcm[4096];float gain,t;vorbis_info *info;
	if(!cls.soundStarted || !si.RawSamples) return;
	if(loadingMusic.menu) {
		if(cls.state==CA_DISCONNECTED) {
			S_LoadingMusicVolume();
			return;
		}
		S_LoadingMusicResetUnlocked();
	}
	if(!S_LoadingMusicScreen() && cls.state!=CA_ACTIVE) {S_LoadingMusicResetUnlocked();return;}
	if(S_LoadingMusicScreen()) {
		loadingMusic.fading=qfalse;
		if(!loadingMusic.data && !loadingMusic.attempted) {
			loadingMusic.attempted=qtrue;
			if (!S_ChooseLoadingTrack()) return;
			loadingMusic.started=loadingMusic.queuedUntil=now;
			if(si.StopBackgroundTrack) si.StopBackgroundTrack();
		}
	} else if(loadingMusic.data && !loadingMusic.fading) {loadingMusic.fading=qtrue;loadingMusic.fadeAt=now;}
	if(!loadingMusic.data) {
		if(cls.state==CA_ACTIVE) {
			loadingMusic.attempted=qfalse;
			if(loadingMusic.pending && si.StartBackgroundTrack) si.StartBackgroundTrack(loadingMusic.intro,loadingMusic.loop);
			loadingMusic.pending=qfalse;
		}
		return;
	}
	if(loadingMusic.fading && now-loadingMusic.fadeAt>=500) {
		S_LoadingMusicClose();loadingMusic.attempted=qfalse;loadingMusic.fading=qfalse;
		if(loadingMusic.pending && si.StartBackgroundTrack) si.StartBackgroundTrack(loadingMusic.intro,loadingMusic.loop);
		loadingMusic.pending=qfalse;Com_DPrintf("Ascendant loading music finished\n");return;
	}
	info=ov_info(&loadingMusic.decoder,-1);rate=info->rate;channels=info->channels;
	loadingMusic.rate=rate;loadingMusic.channels=channels;
	S_LoadingMusicVolume();
	/* SDL consumes an independent stream even while loading blocks the main
	 * thread and game sound registration has muted/cleared its DMA mixer. */
	if(S_LoadingDMA()) return;
	if(loadingMusic.queuedUntil<now || loadingMusic.queuedUntil>now+300) loadingMusic.queuedUntil=now;
	for(tries=0;tries<16 && loadingMusic.queuedUntil<now+120;tries++) {
		/* Loading/GPU work may stall the DMA clock relative to wall time.
		 * Back-pressure from the real mixer prevents overwriting its ring. */
		if(s_backend && !Q_stricmp(s_backend->string,"base") && dma.speed>0) {
			resampled=(2048*dma.speed+rate-1)/rate+16;
			limit=dma.speed*240/1000;
			if(limit>MAX_RAW_SAMPLES-resampled) limit=MAX_RAW_SAMPLES-resampled;
			if(s_rawend[MAX_RAW_STREAMS-1]-s_soundtime>=limit) break;
		}
		bytes=(int)ov_read(&loadingMusic.decoder,(char *)pcm,sizeof(pcm),0,2,1,&part);
		if(bytes==0) {if(ov_pcm_seek(&loadingMusic.decoder,0)<0) break;continue;}
		if(bytes<0) continue;
		frames=bytes/(2*channels);
		for(i=0;i<frames;i++) {
			t=loadingMusic.queuedUntil+i*1000.0f/rate;
			gain=loadingMusic.fading?Com_Clamp(0,1,1-(t-loadingMusic.fadeAt)/500):Com_Clamp(0,1,(t-loadingMusic.started)/600);
			pcm[i*channels]=(short)(pcm[i*channels]*gain);
			if(channels==2) pcm[i*2+1]=(short)(pcm[i*2+1]*gain);
		}
		si.RawSamples(MAX_RAW_STREAMS-1,frames,rate,2,channels,(byte *)pcm,s_musicVolume?s_musicVolume->value:0);
		loadingMusic.queuedUntil+=(frames*1000+rate-1)/rate;
	}
}
static void S_LoadingMusicUpdate(void) {
	static int lastTrace;
	int samples=0,gap=0, now=Sys_Milliseconds();
	qboolean trace=com_developer && com_developer->integer
		&& Cvar_VariableIntegerValue("s_menuStreamTrace") && now-lastTrace>=1000;
	qboolean lock=S_LoadingDMA();
	if (menuStreamAfterCinematic && cls.state!=CA_CINEMATIC) {
		menuStreamAfterCinematic=qfalse;
		if (cls.state==CA_DISCONNECTED && !S_StartMenuStream("music/menu.ogg","music/menu.ogg")
			&& si.StartBackgroundTrack)
			si.StartBackgroundTrack("music/menu.ogg","music/menu.ogg");
	}
	if(lock) SNDDMA_BeginPainting();
	S_LoadingMusicUpdateUnlocked();
	if (trace && loadingMusic.menu) {
		lastTrace=now;
		samples=loadingMusic.menuSamples;
		gap=loadingMusic.menuMaxGap;
		loadingMusic.menuSamples=loadingMusic.menuMaxGap=0;
	}
	if(lock) SNDDMA_Submit();
	if(samples) Com_DPrintf("UI MUSIC: %d frames, max callback gap %d ms\n",samples,gap);
}

/* Audio callback owns the decoder while SDL's audio lock is held.
 * Bounded compressed cache + 8 KB PCM; no VFS/hunk/game/renderer calls. */
void S_LoadingMusicMix(byte *out,int bytes,int rate,int channels,int bits) {
	int i,c,n,part,value,sample,attempts;
	float gain,t;
	if(!loadingMusic.data || !loadingMusic.rate || rate<=0
		|| (channels!=1 && channels!=2) || (bits!=8 && bits!=16)) return;
	n=bytes/(channels*(bits/8));t=Sys_Milliseconds();
	if (loadingMusic.menu) {
		int now=(int)t;
		int gap=now-loadingMusic.menuLastCallback;
		if(loadingMusic.menuLastCallback && gap>loadingMusic.menuMaxGap)
			loadingMusic.menuMaxGap=gap;
		loadingMusic.menuLastCallback=now;
	}
	gain=loadingMusic.fading?Com_Clamp(0,1,1-(t-loadingMusic.fadeAt)/500)
		:Com_Clamp(0,1,(t-loadingMusic.started)/600);
	gain*=loadingMusic.volume;
	for(i=0;i<n;i++) {
		attempts=0;
		while(loadingMusic.index>=loadingMusic.frames) {
			int got;
			if(++attempts>8) return;
			got=ov_read(&loadingMusic.decoder,(char *)loadingMusic.pcm,sizeof(loadingMusic.pcm),0,2,1,&part);
			if(!got) {if(ov_pcm_seek(&loadingMusic.decoder,0)<0)return;continue;}
			if(got<0) continue;
			loadingMusic.index-=loadingMusic.frames;
			loadingMusic.frames=got/(2*loadingMusic.channels);
		}
		for(c=0;c<channels;c++) {
			sample=loadingMusic.pcm[loadingMusic.index*loadingMusic.channels
				+(loadingMusic.channels==2?c:0)];
			if(channels==1 && loadingMusic.channels==2)
				sample=(sample+loadingMusic.pcm[loadingMusic.index*2+1])/2;
			value=(int)(sample*gain);
			if(bits==16) {
				value+=((short *)out)[i*channels+c];
				((short *)out)[i*channels+c]=(short)Com_Clamp(-32768,32767,value);
			} else {
				value=value/256+out[i*channels+c];
				out[i*channels+c]=(byte)Com_Clamp(0,255,value);
			}
		}
		loadingMusic.phase+=(double)loadingMusic.rate/rate;
		loadingMusic.index+=(int)loadingMusic.phase;
		loadingMusic.phase-=(int)loadingMusic.phase;
	}
	if(loadingMusic.menu && loadingMusic.menuSamples<1000000000) loadingMusic.menuSamples+=n;
}
#else
void S_LoadingMusicMix(byte *out,int bytes,int rate,int channels,int bits) {}
static void S_LoadingMusicReset(void) {}
static qboolean S_StartMenuStream(const char *intro,const char *loop) { return qfalse; }
static void S_StopMenuStream(void) {}
static void S_LoadingMusicFlush(void) {}
static void S_LoadingMusicUpdate(void) {}
static qboolean S_LoadingMusicDefer(const char *intro,const char *loop) {return qfalse;}
#endif
