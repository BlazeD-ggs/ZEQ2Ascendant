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
static void CIN_MPEGAudio(plm_t *decoder, plm_samples_t *samples, void *user) {
	short pcm[PLM_AUDIO_SAMPLES_PER_FRAME * 2];
	cin_cache *c = user;
	int i;
	if(c->silent) return;
	for(i=0; i<(int)samples->count*2; i++)
		pcm[i] = (short)Com_Clamp(-32768, 32767, samples->interleaved[i]*32767.0f);
	S_RawSamples(0, samples->count, plm_get_samplerate(decoder), 2, 2, (byte *)pcm, 1.0f, -1);
}

/* GL1 mobile accepts power-of-two cinematic textures. The UI supplies the final aspect ratio. */
static void CIN_MPEGVideo(plm_t *decoder, plm_frame_t *frame, void *user) {
    cin_cache *c = user;
    int x, y;
    unsigned *destination = (unsigned *)c->buf;
    if (frame->width != c->mpegWidth || frame->height != c->mpegHeight) return;
    plm_frame_to_rgba(frame, (byte *)c->mpegFrame, frame->width * 4);
    for (y = 0; y < c->CIN_HEIGHT; ++y) {
        unsigned *row = c->mpegFrame + (y * c->mpegHeight / c->CIN_HEIGHT) * c->mpegWidth;
        for (x = 0; x < c->CIN_WIDTH; ++x) *destination++ = row[x * c->mpegWidth / c->CIN_WIDTH];
    }
    c->dirty = qtrue;
}

static void CIN_FreeMPEG(cin_cache *c) {
    if (c->mpeg) plm_destroy(c->mpeg);
    c->mpeg = NULL;
    free(c->mpegFrame); c->mpegFrame = NULL;
    free(c->buf); c->buf = NULL;
}

static qboolean CIN_MPEGOpen(cin_cache *c) {
    plm_buffer_t *buffer = plm_buffer_create_with_callbacks(CIN_MPEGLoad, CIN_MPEGSeek,
            CIN_MPEGTell, c->ROQSize, &c->iFile);
    c->buf = NULL;
    c->mpeg = plm_create_with_buffer(buffer, 1);
    if (!c->mpeg || !plm_has_headers(c->mpeg)) goto failed;
    c->mpegWidth = plm_get_width(c->mpeg);
    c->mpegHeight = plm_get_height(c->mpeg);
    if (c->mpegWidth < 16 || c->mpegHeight < 16 || c->mpegWidth > 1920 || c->mpegHeight > 1088) goto failed;
    c->drawX = c->CIN_WIDTH = 512;
    c->drawY = c->CIN_HEIGHT = 256;
    c->mpegFrame = malloc(c->mpegWidth * c->mpegHeight * 4);
    c->buf = calloc(c->CIN_WIDTH * c->CIN_HEIGHT, 4);
    if (!c->mpegFrame || !c->buf) goto failed;
    plm_set_video_decode_callback(c->mpeg, CIN_MPEGVideo, c);
    plm_set_audio_decode_callback(c->mpeg, CIN_MPEGAudio, c);
    plm_set_audio_enabled(c->mpeg, !c->silent);
    plm_set_loop(c->mpeg, c->looping);
    c->status = FMV_PLAY;
    if (!c->silent) s_rawend[0] = s_soundtime;
    plm_decode(c->mpeg, .001);
    c->startTime = c->lastTime = CL_ScaledMilliseconds();
    Com_Printf("Ascendant cinematic: %s %dx%d\n", c->fileName, c->mpegWidth, c->mpegHeight);
    return qtrue;
failed:
    CIN_FreeMPEG(c);
    FS_FCloseFile(c->iFile);
    c->iFile = 0; c->fileName[0] = 0;
    return qfalse;
}
