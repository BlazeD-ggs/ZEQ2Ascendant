
/* Isolated preview target. The normal UI still draws to the window buffer. */
#ifdef USE_LOCAL_HEADERS
#include "../zlib/zlib.h"
#else
#include <zlib.h>
#endif

#define PORTRAIT_SIDE 256
#define PORTRAIT_FRAME "interface/ascendant/portrait-frame.png"
#define PORTRAIT_FRAMEBUFFER 0x8D40
#define PORTRAIT_RENDERBUFFER 0x8D41
#define PORTRAIT_COLOR 0x8CE0
#define PORTRAIT_DEPTH 0x8D00
#define PORTRAIT_COMPLETE 0x8CD5

static void (APIENTRY *portraitGenFbo)(GLsizei, GLuint *);
static void (APIENTRY *portraitGenDepth)(GLsizei, GLuint *);
static void (APIENTRY *portraitBindFbo)(GLenum, GLuint);
static void (APIENTRY *portraitBindDepth)(GLenum, GLuint);
static void (APIENTRY *portraitAttachColor)(GLenum, GLenum, GLenum, GLuint, GLint);
static void (APIENTRY *portraitAttachDepth)(GLenum, GLenum, GLenum, GLuint);
static void (APIENTRY *portraitDepthStorage)(GLenum, GLenum, GLsizei, GLsizei);
static void (APIENTRY *portraitDeleteFbo)(GLsizei, const GLuint *);
static void (APIENTRY *portraitDeleteDepth)(GLsizei, const GLuint *);
static GLenum (APIENTRY *portraitStatus)(GLenum);
static GLuint portraitFbo, portraitColor, portraitDepth;
static qboolean portraitActive, portraitUnavailable;
static GLint portraitDrawBuffer, portraitReadBuffer;
static byte *portraitFrame;

static void R_DeletePortrait(void)
{
	if (portraitFbo) portraitDeleteFbo(1, &portraitFbo);
	if (portraitDepth) portraitDeleteDepth(1, &portraitDepth);
	if (portraitColor) qglDeleteTextures(1, &portraitColor);
	if (portraitFrame) ri.Free(portraitFrame);
	portraitFbo = portraitColor = portraitDepth = 0;
	portraitFrame = NULL;
	portraitActive = portraitUnavailable = qfalse;
}

static void *R_PortraitProc(const char *core, const char *extension)
{
	void *proc = GLimp_GetProcAddress(core);
	return proc ? proc : GLimp_GetProcAddress(extension);
}

static qboolean R_CreatePortrait(void)
{
	int width, height;
#define PORTRAIT_PROC(fn, name) fn = R_PortraitProc("gl" #name, "gl" #name "EXT"); if (!fn) return qfalse
	PORTRAIT_PROC(portraitGenFbo, GenFramebuffers);
	PORTRAIT_PROC(portraitGenDepth, GenRenderbuffers);
	PORTRAIT_PROC(portraitBindFbo, BindFramebuffer);
	PORTRAIT_PROC(portraitBindDepth, BindRenderbuffer);
	PORTRAIT_PROC(portraitAttachColor, FramebufferTexture2D);
	PORTRAIT_PROC(portraitAttachDepth, FramebufferRenderbuffer);
	PORTRAIT_PROC(portraitDepthStorage, RenderbufferStorage);
	PORTRAIT_PROC(portraitDeleteFbo, DeleteFramebuffers);
	PORTRAIT_PROC(portraitDeleteDepth, DeleteRenderbuffers);
	PORTRAIT_PROC(portraitStatus, CheckFramebufferStatus);
#undef PORTRAIT_PROC
	R_LoadPNG(PORTRAIT_FRAME, &portraitFrame, &width, &height);
	if (!portraitFrame || width != PORTRAIT_SIDE || height != PORTRAIT_SIDE) return qfalse;

	portraitGenFbo(1, &portraitFbo);
	portraitBindFbo(PORTRAIT_FRAMEBUFFER, portraitFbo);
	qglGenTextures(1, &portraitColor);
	qglBindTexture(GL_TEXTURE_2D, portraitColor);
	qglTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, PORTRAIT_SIDE, PORTRAIT_SIDE, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	qglTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	qglTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	qglBindTexture(GL_TEXTURE_2D, glState.currenttextures[glState.currenttmu]);
	portraitAttachColor(PORTRAIT_FRAMEBUFFER, PORTRAIT_COLOR, GL_TEXTURE_2D, portraitColor, 0);
	portraitGenDepth(1, &portraitDepth);
	portraitBindDepth(PORTRAIT_RENDERBUFFER, portraitDepth);
	portraitDepthStorage(PORTRAIT_RENDERBUFFER, GL_DEPTH_COMPONENT24, PORTRAIT_SIDE, PORTRAIT_SIDE);
	portraitBindDepth(PORTRAIT_RENDERBUFFER, 0);
	portraitAttachDepth(PORTRAIT_FRAMEBUFFER, PORTRAIT_DEPTH, PORTRAIT_RENDERBUFFER, portraitDepth);
	portraitBindFbo(PORTRAIT_FRAMEBUFFER, 0);
	return qtrue;
}

static qboolean RE_BeginPortrait(void)
{
	if (!tr.registered || glConfig.smpActive || glConfig.vidHeight < PORTRAIT_SIDE ||
		glConfig.stereoEnabled || portraitUnavailable || portraitActive ||
		tr.numImages >= MAX_DRAWIMAGES - 64) return qfalse;
	R_SyncRenderThread();
	if (tess.numIndexes) RB_EndSurface();
	if (!portraitFbo && !R_CreatePortrait()) {
		R_DeletePortrait();
		portraitUnavailable = qtrue;
		return qfalse;
	}
	qglGetIntegerv(GL_DRAW_BUFFER, &portraitDrawBuffer);
	qglGetIntegerv(GL_READ_BUFFER, &portraitReadBuffer);
	portraitBindFbo(PORTRAIT_FRAMEBUFFER, portraitFbo);
	qglDrawBuffer(PORTRAIT_COLOR);
	qglReadBuffer(PORTRAIT_COLOR);
	if (portraitStatus(PORTRAIT_FRAMEBUFFER) != PORTRAIT_COMPLETE) {
		portraitBindFbo(PORTRAIT_FRAMEBUFFER, 0);
		qglDrawBuffer(portraitDrawBuffer);
		qglReadBuffer(portraitReadBuffer);
		R_DeletePortrait();
		portraitUnavailable = qtrue;
		return qfalse;
	}
	qglScissor(0, 0, PORTRAIT_SIDE, PORTRAIT_SIDE);
	qglClearColor(.025f, .060f, .113f, 1);
	qglColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	qglClear(GL_COLOR_BUFFER_BIT);
	portraitActive = qtrue;
	return qtrue;
}

static void R_PortraitBE32(byte *dst, unsigned n)
{
	dst[0] = n >> 24;
	dst[1] = n >> 16;
	dst[2] = n >> 8;
	dst[3] = n;
}

static void R_PortraitChunk(byte **out, const char *type, const byte *data, unsigned size)
{
	byte *chunk = *out;
	R_PortraitBE32(chunk, size);
	memcpy(chunk+4, type, 4);
	if (size && data != chunk+8) memcpy(chunk+8, data, size);
	R_PortraitBE32(chunk+8+size, crc32(0, chunk+4, size+4));
	*out += size+12;
}

static qboolean R_PortraitRoundedRect(int x, int y, int inset, int radius)
{
	int lower = inset + radius, upper = PORTRAIT_SIDE-1-lower;
	int dx = x < lower ? lower-x : x > upper ? x-upper : 0;
	int dy = y < lower ? lower-y : y > upper ? y-upper : 0;
	return dx*dx+dy*dy <= radius*radius;
}

static qboolean R_WritePortrait(const char *path)
{
	static const byte signature[8] = {137, 80, 78, 71, 13, 10, 26, 10};
	byte header[13] = {0};
	byte *pixels = ri.Malloc(PORTRAIT_SIDE*PORTRAIT_SIDE*4);
	byte *rows = ri.Malloc(PORTRAIT_SIDE*(1+4*PORTRAIT_SIDE));
	const unsigned rowBytes = PORTRAIT_SIDE*(1+4*PORTRAIT_SIDE);
	byte *png = ri.Malloc(rowBytes+128), *out = png+8, *zlib;
	qboolean ok;
	int x, y, c;
	unsigned offset, block;

	qglReadPixels(0, 0, PORTRAIT_SIDE, PORTRAIT_SIDE, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
	for (y = 0; y < PORTRAIT_SIDE; y++) {
		byte *dst = rows + y*(1+4*PORTRAIT_SIDE);
		*dst++ = 0;
		for (x = 0; x < PORTRAIT_SIDE; x++, dst+=4) {
			const byte *scene = pixels + 4*((PORTRAIT_SIDE-1-y)*PORTRAIT_SIDE+x);
			const byte *frame = portraitFrame + 4*(y*PORTRAIT_SIDE+x);
			static const byte matte[3] = {6, 15, 29};
			/* The inset follows the inside of the cyan trim. Mask the
			 * entire scene, including any additive translucent effects. */
			if (!R_PortraitRoundedRect(x, y, 13, 21)) scene = matte;
			for (c = 0; c < 3; c++)
				dst[c] = (frame[c]*frame[3]+scene[c]*(255-frame[3])+127)/255;
			dst[3] = R_PortraitRoundedRect(x, y, 0, 28) ? 255 : 0;
		}
	}
	ri.Free(pixels);
	memcpy(png, signature, sizeof(signature));
	R_PortraitBE32(header, PORTRAIT_SIDE);
	R_PortraitBE32(header+4, PORTRAIT_SIDE);
	header[8] = 8;
	header[9] = 6;
	R_PortraitChunk(&out, "IHDR", header, sizeof(header));
	/* Stored DEFLATE blocks keep PNG writing self-contained with the
	 * inflate-only zlib shipped alongside this renderer. */
	zlib = out+8;
	*zlib++ = 0x78;
	*zlib++ = 0x01;
	for (offset = 0; offset < rowBytes; offset += block) {
		block = rowBytes-offset;
		if (block > 65535) block = 65535;
		*zlib++ = offset+block == rowBytes;
		*zlib++ = block;
		*zlib++ = block >> 8;
		*zlib++ = ~block;
		*zlib++ = (~block) >> 8;
		memcpy(zlib, rows+offset, block);
		zlib += block;
	}
	R_PortraitBE32(zlib, adler32(1, rows, rowBytes));
	zlib += 4;
	ri.Free(rows);
	R_PortraitChunk(&out, "IDAT", out+8, zlib-(out+8));
	R_PortraitChunk(&out, "IEND", NULL, 0);
	ri.FS_WriteFile(path, png, out-png);
	ok = ri.FS_ReadFile(path, NULL) == out-png;
	ri.Free(png);
	return ok;
}

static qboolean RE_EndPortrait(const char *path)
{
	qboolean saved;
	if (!portraitActive) return qfalse;
	R_SyncRenderThread();
	saved = path && R_WritePortrait(path);
	portraitBindFbo(PORTRAIT_FRAMEBUFFER, 0);
	qglDrawBuffer(portraitDrawBuffer);
	qglReadBuffer(portraitReadBuffer);
	qglClearColor(0, 0, 0, 1);
	backEnd.projection2D = qfalse;
	portraitActive = qfalse;
	return saved;
}

