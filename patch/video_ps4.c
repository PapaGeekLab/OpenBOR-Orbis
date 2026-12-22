/*
 * OpenBOR PS4 : affichage d'OpenBOR sur PS4 sans SDL vidéo.
 * L'image d'OpenBOR (16 ou 32 bits) est convertie et agrandie dans deux
 * tampons 1920x1080 envoyés à sceVideoOut (méthode classique sceVideoOut).
 */
#include "sdlport.h"
#include <math.h>
#include <stdint.h>
#include "types.h"
#include "video.h"
#include "vga.h"
#include "screen.h"
#include "opengl.h"
#include "savedata.h"
#include "gfxtypes.h"
#include "gfx.h"
#include "videocommon.h"
#include "timer.h"

#include <orbis/libkernel.h>
#include <orbis/VideoOut.h>
extern int obps4_flex_libre(size_t *size) __asm__("sceKernelAvailableFlexibleMemorySize");

#define PS4_W 1920
#define PS4_H 1080

SDL_Window *window = NULL;            // jamais créé : gardé pour l'éditeur de liens
s_videomodes stored_videomodes;
yuv_video_mode stored_yuv_mode;
int yuv_mode = 0;
char windowTitle[MAX_LABEL_LEN] = {"OpenBOR"};
int stretch = 0;
int opengl = 0;
int nativeWidth = PS4_W, nativeHeight = PS4_H;
int brightness = 0;

static int g_vo = -1;
static uint32_t *g_fb[2];
static int g_cur = 0;
static int g_flipArg = 0;
static OrbisKernelEqueue g_flipQueue;
static int g_clear[2];                // le tampon doit être remis à noir (bandes)

static int g_srcW, g_srcH, g_srcBpp;  // image d'OpenBOR (après setupPreBlitProcessing)
static int g_dx, g_dy, g_dw, g_dh;    // rectangle de destination
static int g_xmap[PS4_W];
static int g_ymap[PS4_H];
static uint32_t *g_lut16;             // 65536 couleurs 16 bits -> 32 bits

/* ---- Fonctions de la sortie vidéo prises directement dans le module système ----
 * Essai v01.96 : le programme meurt à l'appel même de sceVideoOutOpen (sans signal).
 * On compare l'adresse de l'import (PLT/GOT) avec celle donnée par le module, puis on appelle
 * par le pointeur du module. */
extern int obps4_load_module(const char *path, size_t args, const void *argp, uint32_t flags, void *opt, int *res) __asm__("sceKernelLoadStartModule");
extern int obps4_dlsym(int handle, const char *sym, void **addr) __asm__("sceKernelDlsym");
typedef int (*f_open)(int, int, int, const void *);
typedef int (*f_addflip)(void *, int, void *);
typedef void (*f_setattr)(void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
typedef int (*f_regbuf)(int, int, void **, int, void *);
typedef int (*f_fliprate)(int, int);
typedef int (*f_submit)(int, int, int, int64_t);
typedef int (*f_status)(int, void *);
static f_open p_open; static f_addflip p_addflip; static f_setattr p_setattr; static f_regbuf p_regbuf;
static f_fliprate p_fliprate; static f_submit p_submit; static f_status p_status;

static void *obps4_got_target(void *plt)
{
	const unsigned char *c = (const unsigned char *)plt;
	if (c[0] == 0xFF && c[1] == 0x25)
	{
		int32_t d; memcpy(&d, c + 2, 4);
		return *(void **)(c + 6 + d);
	}
	return (void *)-1;
}

static void *obps4_sym(int h, const char *name, void *imp)
{
	void *a = NULL;
	int r = h >= 0 ? obps4_dlsym(h, name, &a) : -1;
	obps4_trace("video: %s import=%p (GOT -> %p), module -> %p (dlsym 0x%x)", name, imp, obps4_got_target(imp), a, r);
	return (r == 0 && a) ? a : imp;
}

static void obps4_video_resolve(void)
{
	int res = 0;
	int h = obps4_load_module("libSceVideoOut.sprx", 0, NULL, 0, NULL, &res);
	obps4_trace("video: LoadStartModule(libSceVideoOut.sprx) = 0x%x (res %d)", h, res);
	if (h < 0)
	{
		h = obps4_load_module("/system/common/lib/libSceVideoOut.sprx", 0, NULL, 0, NULL, &res);
		obps4_trace("video: LoadStartModule(/system/common/lib/libSceVideoOut.sprx) = 0x%x (res %d)", h, res);
	}
	p_open     = (f_open)    obps4_sym(h, "sceVideoOutOpen", (void *)sceVideoOutOpen);
	p_addflip  = (f_addflip) obps4_sym(h, "sceVideoOutAddFlipEvent", (void *)sceVideoOutAddFlipEvent);
	p_setattr  = (f_setattr) obps4_sym(h, "sceVideoOutSetBufferAttribute", (void *)sceVideoOutSetBufferAttribute);
	p_regbuf   = (f_regbuf)  obps4_sym(h, "sceVideoOutRegisterBuffers", (void *)sceVideoOutRegisterBuffers);
	p_fliprate = (f_fliprate)obps4_sym(h, "sceVideoOutSetFlipRate", (void *)sceVideoOutSetFlipRate);
	p_submit   = (f_submit)  obps4_sym(h, "sceVideoOutSubmitFlip", (void *)sceVideoOutSubmitFlip);
	p_status   = (f_status)  obps4_sym(h, "sceVideoOutGetFlipStatus", (void *)sceVideoOutGetFlipStatus);
}

static void obps4_video_open(void)
{
	if (g_vo >= 0) return;
	int r0;
	{ size_t fl = 0; obps4_flex_libre(&fl); obps4_trace("video: memoire flexible libre %zu Mo, directe totale %zu Mo", fl >> 20, (size_t)sceKernelGetDirectMemorySize() >> 20); }
	obps4_video_resolve();
	obps4_trace("video: sceVideoOutOpen (par %p)...", (void *)p_open);
	g_vo = p_open(ORBIS_VIDEO_USER_MAIN, ORBIS_VIDEO_OUT_BUS_MAIN, 0, 0);
	obps4_trace("video: sceVideoOutOpen = 0x%x", g_vo);
	if (g_vo < 0) { printf("[ps4] sceVideoOutOpen a echoue: %x\n", g_vo); return; }

	r0 = sceKernelCreateEqueue(&g_flipQueue, "obor flip");
	obps4_trace("video: CreateEqueue = 0x%x", r0);
	r0 = p_addflip(g_flipQueue, g_vo, 0);
	obps4_trace("video: AddFlipEvent = 0x%x", r0);

	const size_t fbSize = (size_t)PS4_W * PS4_H * 4;
	const size_t align = 0x200000;
	const size_t total = (fbSize * 2 + align - 1) / align * align;
	off_t off;
	void *mem = NULL;
	int r = sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), total, align, 3, &off);
	obps4_trace("video: AllocateDirectMemory(%zu) = 0x%x", total, r);
	if (r < 0) { printf("[ps4] memoire video impossible\n"); g_vo = -1; return; }
	r = sceKernelMapDirectMemory(&mem, total, 0x33, 0, off, align);
	obps4_trace("video: MapDirectMemory = 0x%x (%p)", r, mem);
	if (r < 0) { printf("[ps4] mapping video impossible\n"); g_vo = -1; return; }
	g_fb[0] = (uint32_t *)mem;
	g_fb[1] = (uint32_t *)((char *)mem + fbSize);
	memset(mem, 0, fbSize * 2);

	OrbisVideoOutBufferAttribute attr;
	p_setattr(&attr, 0x80000000, 1, 0, PS4_W, PS4_H, PS4_W);
	r = p_regbuf(g_vo, 0, (void **)g_fb, 2, &attr);
	obps4_trace("video: RegisterBuffers = 0x%x", r);
	if (r != 0) { printf("[ps4] enregistrement des tampons impossible\n"); g_vo = -1; return; }
	r0 = p_fliprate(g_vo, 0);
	obps4_trace("video: SetFlipRate = 0x%x", r0);

	g_lut16 = (uint32_t *)malloc(65536 * sizeof(uint32_t));
	for (int p = 0; p < 65536; p++)
	{
		// BGR565 d'OpenBOR : rouge dans les bits bas
		int r = p & 0x1F, g = (p >> 5) & 0x3F, b = (p >> 11) & 0x1F;
		r = (r << 3) | (r >> 2); g = (g << 2) | (g >> 4); b = (b << 3) | (b >> 2);
		g_lut16[p] = 0x80000000u | (r << 16) | (g << 8) | b;
	}
	printf("[ps4] ecran PS4 pret (1920x1080)\n");
	obps4_trace("video: ecran pret");
}

static void obps4_flip(void)
{
	if (g_vo < 0) return;
	int arg = ++g_flipArg;
	p_submit(g_vo, g_cur, ORBIS_VIDEO_OUT_FLIP_VSYNC, arg);
	for (;;)
	{
		OrbisVideoOutFlipStatus st;
		p_status(g_vo, &st);
		if ((int)st.flipArg == arg) break;
		OrbisKernelEvent ev; int n;
		if (sceKernelWaitEqueue(g_flipQueue, &ev, 1, &n, 0) != 0) break;
	}
	g_cur ^= 1;
}

static void obps4_compute_rect(void)
{
	if (g_srcW <= 0 || g_srcH <= 0) return;
	if (stretch)
	{
		g_dw = PS4_W; g_dh = PS4_H;
	}
	else
	{
		// on garde les proportions, l'image remplit l'écran au maximum
		double s = fmin((double)PS4_W / g_srcW, (double)PS4_H / g_srcH);
		g_dw = (int)(g_srcW * s + 0.5); g_dh = (int)(g_srcH * s + 0.5);
		if (g_dw > PS4_W) g_dw = PS4_W;
		if (g_dh > PS4_H) g_dh = PS4_H;
	}
	g_dx = (PS4_W - g_dw) / 2; g_dy = (PS4_H - g_dh) / 2;
	for (int x = 0; x < g_dw; x++) { int sx = (int)((long long)x * g_srcW / g_dw); g_xmap[x] = sx < g_srcW ? sx : g_srcW - 1; }
	for (int y = 0; y < g_dh; y++) { int sy = (int)((long long)y * g_srcH / g_dh); g_ymap[y] = sy < g_srcH ? sy : g_srcH - 1; }
	g_clear[0] = g_clear[1] = 1;
}

void initSDL()
{
	// L'écran d'abord, avant le son et la manette.
	obps4_video_open();
	obps4_trace("SDL_Init(TIMER)...");
	int r = SDL_Init(SDL_INIT_TIMER);
	obps4_trace("SDL_Init(TIMER) = %d %s", r, r < 0 ? SDL_GetError() : "");
	obps4_trace("SDL_InitSubSystem(JOYSTICK)...");
	r = SDL_InitSubSystem(SDL_INIT_JOYSTICK);
	obps4_trace("SDL_InitSubSystem(JOYSTICK) = %d %s, manettes=%d", r, r < 0 ? SDL_GetError() : "", SDL_NumJoysticks());
	obps4_trace("SDL_InitSubSystem(AUDIO)...");
	r = SDL_InitSubSystem(SDL_INIT_AUDIO);
	obps4_trace("SDL_InitSubSystem(AUDIO) = %d %s, pilote=%s", r, r < 0 ? SDL_GetError() : "", SDL_GetCurrentAudioDriver() ? SDL_GetCurrentAudioDriver() : "aucun");
}

void video_set_window_title(const char* title)
{
	strncpy(windowTitle, title, sizeof(windowTitle)-1);
}

int SetVideoMode(int w, int h, int bpp, bool gl)
{
	(void)w; (void)h; (void)bpp; (void)gl;
	return g_vo >= 0;
}

int video_set_mode(s_videomodes videomodes)
{
	stored_videomodes = videomodes;
	yuv_mode = 0;
	if (videomodes.hRes == 0 && videomodes.vRes == 0) return 0;

	videomodes = setupPreBlitProcessing(videomodes);
	assert(videomodes.pixel == 2 || videomodes.pixel == 4);
	opengl = 0;
	g_srcW = videomodes.hRes; g_srcH = videomodes.vRes; g_srcBpp = videomodes.pixel;
	obps4_compute_rect();
	printf("[ps4] mode %dx%d %d octets -> %dx%d\n", g_srcW, g_srcH, g_srcBpp, g_dw, g_dh);
	obps4_trace("video_set_mode %dx%d %d octets -> %dx%d (ecran %s)", g_srcW, g_srcH, g_srcBpp, g_dw, g_dh, g_vo >= 0 ? "ok" : "ABSENT");
	return g_vo >= 0;
}

int video_restore_mode(void)
{
	return video_set_mode(stored_videomodes);
}

void video_fullscreen_flip()
{
	// toujours plein écran sur PS4
}

void FramerateDelay()
{
	static u64 last_time = 0;
	if (savedata.fpslimit < 2 || savedata.fpslimit > 3) return;
	int fps_limit = savedata.fpslimit == 3 ? 500 : 200;
	u64 target_time = last_time + 1000000/fps_limit;
	u64 current_time = timer_uticks();
	while (current_time < target_time)
	{
		usleep(target_time - current_time);
		current_time = timer_uticks();
	}
	last_time = current_time;
}

int video_copy_screen(s_screen* src)
{
	if (g_vo < 0) return 0;
	s_videosurface *surface = getVideoSurface(src);
	if (!surface || !surface->data) return 0;
	if (surface->width != g_srcW || surface->height != g_srcH)
	{
		g_srcW = surface->width; g_srcH = surface->height;
		obps4_compute_rect();
	}

	uint32_t *fb = g_fb[g_cur];
	if (g_clear[g_cur]) { memset(fb, 0, (size_t)PS4_W * PS4_H * 4); g_clear[g_cur] = 0; }

	int lastSy = -1;
	uint32_t *lastRow = NULL;
	for (int y = 0; y < g_dh; y++)
	{
		int sy = g_ymap[y];
		uint32_t *drow = fb + (size_t)(g_dy + y) * PS4_W + g_dx;
		if (sy == lastSy && lastRow) { memcpy(drow, lastRow, (size_t)g_dw * 4); continue; }
		const u8 *srow = (const u8 *)surface->data + (size_t)sy * surface->pitch;
		if (g_srcBpp == 2)
		{
			const uint16_t *s16 = (const uint16_t *)srow;
			for (int x = 0; x < g_dw; x++) drow[x] = g_lut16[s16[g_xmap[x]]];
		}
		else
		{
			const uint32_t *s32 = (const uint32_t *)srow;
			for (int x = 0; x < g_dw; x++)
			{
				uint32_t p = s32[g_xmap[x]];   // R dans l'octet bas
				drow[x] = 0x80000000u | ((p & 0xFF) << 16) | (p & 0xFF00) | ((p >> 16) & 0xFF);
			}
		}
		lastSy = sy; lastRow = drow;
	}

	if (brightness != 0)
	{
		// assombrir / éclaircir (réglage de luminosité d'OpenBOR)
		int a = brightness > 0 ? brightness - 1 : -brightness - 1;
		if (a > 255) a = 255;
		for (int y = 0; y < g_dh; y++)
		{
			uint32_t *drow = fb + (size_t)(g_dy + y) * PS4_W + g_dx;
			for (int x = 0; x < g_dw; x++)
			{
				uint32_t p = drow[x];
				int r = (p >> 16) & 0xFF, g = (p >> 8) & 0xFF, b = p & 0xFF;
				if (brightness > 0) { r += ((255 - r) * a) >> 8; g += ((255 - g) * a) >> 8; b += ((255 - b) * a) >> 8; }
				else { r -= (r * a) >> 8; g -= (g * a) >> 8; b -= (b * a) >> 8; }
				drow[x] = 0x80000000u | (r << 16) | (g << 8) | b;
			}
		}
	}

	obps4_flip();
	{
		static unsigned frames = 0;
		frames++;
		if (frames == 1 || frames == 60 || frames % 3600 == 0) obps4_trace("image %u affichee", frames);
	}
	if (savedata.fpslimit >= 2) FramerateDelay();
	return 1;
}

void video_clearscreen()
{
	if (g_vo < 0) return;
	memset(g_fb[g_cur], 0, (size_t)PS4_W * PS4_H * 4);
	g_clear[g_cur] = 0;
	obps4_flip();
}

void video_stretch(int enable)
{
	stretch = enable;
	obps4_compute_rect();
}

void video_set_color_correction(int gm, int br)
{
	(void)gm;
	brightness = br;
}

int video_setup_yuv_overlay(const yuv_video_mode *mode)
{
	stored_yuv_mode = *mode;
	return 0;   // pas de vidéo WebM sur PS4
}

int video_prepare_yuv_frame(yuv_frame *src)
{
	(void)src;
	return 0;
}

int video_display_yuv_frame(void)
{
	return 0;
}

int video_current_refresh_rate()
{
	return 60;
}

void vga_vwait(void)
{
	static int prevtick = 0;
	int now = SDL_GetTicks();
	int wait = 1000/60 - (now - prevtick);
	if (wait > 0) SDL_Delay(wait);
	else SDL_Delay(1);
	prevtick = now;
}
