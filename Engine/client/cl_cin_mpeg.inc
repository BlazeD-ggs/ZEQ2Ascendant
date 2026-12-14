/* Optional HD MPEG-PS backend. Uses the engine VFS and audio mixer; no
 * subprocess, platform codec or new DLL is needed. Legacy RoQ remains intact. */
static void CIN_MPEGLoad(plm_buffer_t *buffer, void *user) {
	fileHandle_t *file = user;
	byte bytes[32768];
	int n = FS_Read(bytes, sizeof(bytes), *file);
	if(n > 0) plm_buffer_write(buffer, bytes, n);
	else plm_buffer_signal_end(buffer);
}
static void CIN_MPEGSeek(plm_buffer_t *buffer, size_t offset, void *user) {
	FS_Seek(*(fileHandle_t *)user, (long)offset, FS_SEEK_SET);
}
static size_t CIN_MPEGTell(plm_buffer_t *buffer, void *user) {
	return FS_FTell(*(fileHandle_t *)user);
}
static void CIN_MPEGVideo(plm_t *decoder, plm_frame_t *frame, void *user) {
	cin_cache *c = user;
	if(frame->width != c->CIN_WIDTH || frame->height != c->CIN_HEIGHT) return;
	plm_frame_to_rgba(frame, c->buf, c->CIN_WIDTH * 4);
	c->dirty = qtrue;
}
static void CIN_MPEGAudio(plm_t *decoder, plm_samples_t *samples, void *user) {
	short pcm[PLM_AUDIO_SAMPLES_PER_FRAME * 2];
	cin_cache *c = user;
	int i;
	if(c->silent) return;
	for(i=0; i<(int)samples->count*2; i++)
		pcm[i] = (short)Com_Clamp(-32768, 32767, samples->interleaved[i]*32767.0f);
	S_RawSamples(0, samples->count, plm_get_samplerate(decoder), 2, 2, (byte *)pcm, 1.0f);
}
/* Cache short startup tracks for independent playback. Other videos keep the
 * streaming decoder and its existing audio path. */
static short *CIN_MPEGCacheAudio(const char *name, int *frames, int *rate) {
	fileHandle_t file;
	int size = FS_FOpenFileRead(name, &file, qtrue);
	int capacity, i;
	short *pcm = NULL;
	plm_t *decoder;
	plm_samples_t *samples;
	if (size <= 0) {
		if (file) FS_FCloseFile(file);
		return NULL;
	}
	decoder = plm_create_with_buffer(plm_buffer_create_with_callbacks(
		CIN_MPEGLoad, CIN_MPEGSeek, CIN_MPEGTell, size, &file), 1);
	if (!decoder) goto done;
	plm_set_video_enabled(decoder, 0);
	*rate = plm_get_samplerate(decoder);
	if (*rate < 8000 || *rate > 48000) goto done;
	capacity = *rate * 30;
	pcm = malloc(capacity * 2 * sizeof(*pcm));
	if (!pcm) goto done;
	while ((samples = plm_decode_audio(decoder)) != NULL) {
		if (*frames + samples->count > capacity) {
			*frames=0;
			break;
		}
		for (i=0; i<(int)samples->count*2; i++)
			pcm[*frames*2+i] = (short)Com_Clamp(-32768, 32767, samples->interleaved[i]*32767.0f);
		*frames += samples->count;
	}
done:
	if (decoder) plm_destroy(decoder);
	FS_FCloseFile(file);
	if (!*frames) {
		free(pcm);
		return NULL;
	}
	return pcm;
}
static qboolean CIN_MPEGOpen(cin_cache *c) {
	short *pcm = NULL;
	int frames = 0, rate = 0;
	plm_buffer_t *buffer = plm_buffer_create_with_callbacks(
		CIN_MPEGLoad, CIN_MPEGSeek, CIN_MPEGTell, c->ROQSize, &c->iFile);
	c->mpeg = plm_create_with_buffer(buffer, 1);
	if(!c->mpeg || !plm_has_headers(c->mpeg)) goto failed;
	c->CIN_WIDTH = plm_get_width(c->mpeg);
	c->CIN_HEIGHT = plm_get_height(c->mpeg);
	if(c->CIN_WIDTH<16 || c->CIN_HEIGHT<16 || c->CIN_WIDTH>1920
		|| c->CIN_HEIGHT>1088 || c->CIN_WIDTH>cls.glconfig.maxTextureSize
		|| c->CIN_HEIGHT>cls.glconfig.maxTextureSize) goto failed;
	c->buf = malloc(c->CIN_WIDTH*c->CIN_HEIGHT*4);
	if(!c->buf) goto failed;
	memset(c->buf, 255, c->CIN_WIDTH*c->CIN_HEIGHT*4);
	c->drawX=c->CIN_WIDTH; c->drawY=c->CIN_HEIGHT;
	plm_set_video_decode_callback(c->mpeg, CIN_MPEGVideo, c);
	plm_set_audio_decode_callback(c->mpeg, CIN_MPEGAudio, c);
	if (c->alterGameState && !c->silent && S_CinematicPCMAvailable())
		pcm = CIN_MPEGCacheAudio(c->fileName, &frames, &rate);
	c->independentAudio = pcm != NULL;
	plm_set_audio_enabled(c->mpeg, !c->silent && !c->independentAudio);
	plm_set_audio_lead_time(c->mpeg, .18);
	plm_set_loop(c->mpeg, c->looping);
	c->status=FMV_PLAY;
	if (!c->independentAudio && !c->silent) s_rawend[0]=s_soundtime;
	plm_decode(c->mpeg, .001);
	c->startTime=c->lastTime=CL_ScaledMilliseconds()*com_timescale->value;
	if (pcm) S_StartCinematicPCM(pcm, frames, rate, c->looping);
	Com_Printf("HD cinematic: %s %dx%d %.2f fps (MPEG-1/MP2)\n",
		c->fileName,c->CIN_WIDTH,c->CIN_HEIGHT,plm_get_framerate(c->mpeg));
	return qtrue;
failed:
	if(c->mpeg) plm_destroy(c->mpeg);
	c->mpeg=NULL;
	if(c->iFile) FS_FCloseFile(c->iFile);
	c->iFile=0; c->fileName[0]=0;
	return qfalse;
}
