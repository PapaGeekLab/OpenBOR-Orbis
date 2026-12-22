/*
 * OpenBOR PS4 : tas d'OpenBOR sur PS4.
 * Le malloc de la libc PacBrew réserve d'un coup 2,5 Go de mémoire « flexible système ».
 * Sur la console, la PS4 refuse ; malloc_init échoue en silence et chaque
 * malloc/realloc appelle sceLibcMspace*(NULL, …) -> plantage à l'adresse 0x38 (vu sur console,
 * pendant SDL_Init). Ici, tous les appels malloc/free/… sont redirigés (ld --wrap) vers un tas
 * dont la taille s'adapte à la mémoire flexible disponible.
 */
#ifdef OBPS4_PS4
#include <stddef.h>
#include <stdint.h>
#include <string.h>

void obps4_trace(const char *fmt, ...);

extern int sceKernelReserveVirtualRange(void **addr, size_t len, int flags, size_t align);
extern int sceKernelMapNamedFlexibleMemory(void **addr, size_t len, int prot, int flags, const char *name);
extern int sceKernelMapNamedSystemFlexibleMemory(void **addr, size_t len, int prot, int flags, const char *name);
extern int sceKernelAvailableFlexibleMemorySize(size_t *size);
extern int sceKernelMunmap(void *addr, size_t len);
extern size_t sceKernelGetDirectMemorySize(void);
extern int sceKernelAllocateDirectMemory(long searchStart, long searchEnd, size_t len, size_t align, int type, long *physAddr);
extern int sceKernelMapDirectMemory(void **addr, size_t len, int prot, int flags, long physAddr, size_t align);
extern int sceKernelReleaseDirectMemory(long physAddr, size_t len);
extern void *sceLibcMspaceCreate(const char *name, void *base, size_t size, unsigned flags);
extern void *sceLibcMspaceMalloc(void *msp, size_t size);
extern void  sceLibcMspaceFree(void *msp, void *ptr);
extern void *sceLibcMspaceCalloc(void *msp, size_t n, size_t size);
extern void *sceLibcMspaceRealloc(void *msp, void *ptr, size_t size);
extern void *sceLibcMspaceMemalign(void *msp, size_t align, size_t size);
extern int   sceLibcMspacePosixMemalign(void *msp, void **ptr, size_t align, size_t size);

#define MB (1024ull * 1024ull)
static void *volatile g_msp = NULL;
static volatile int g_state = 0;   // 0 rien, 1 en cours, 2 prêt, 3 échec
static size_t g_size = 0;
static int g_why = 0;              // 1 = mémoire flexible normale, 2 = système
static size_t g_avail = 0;
static int g_traced = 0;

// Mémoire directe (comme l'écran) : laisse la mémoire flexible au système (sortie vidéo, son, modules).
static int try_direct(size_t size)
{
	long off = 0;
	void *a = NULL;
	if (sceKernelAllocateDirectMemory(0, (long)sceKernelGetDirectMemorySize(), size, 0x200000, 0, &off) < 0) return 0;
	if (sceKernelMapDirectMemory(&a, size, 3, 0, off, 0x200000) < 0) { sceKernelReleaseDirectMemory(off, size); return 0; }
	void *m = sceLibcMspaceCreate("openbor", a, size, 0);
	if (!m) { sceKernelMunmap(a, size); sceKernelReleaseDirectMemory(off, size); return 0; }
	g_size = size;
	g_why = 3;
	g_msp = m;
	return 1;
}

static int try_map(size_t size)
{
	void *addr = NULL;
	if (sceKernelReserveVirtualRange(&addr, size, 0, 0x4000) < 0) return 0;
	void *a = addr;
	if (sceKernelMapNamedFlexibleMemory(&a, size, 3, 0x10, "openbor-tas") >= 0) g_why = 1;
	else
	{
		a = addr;
		if (sceKernelMapNamedSystemFlexibleMemory(&a, size, 3, 0x10, "openbor-tas") >= 0) g_why = 2;
		else { sceKernelMunmap(addr, size); return 0; }
	}
	void *m = sceLibcMspaceCreate("openbor", a, size, 0);
	if (!m) { sceKernelMunmap(a, size); return 0; }
	g_size = size;
	g_msp = m;
	return 1;
}

static void *heap(void)
{
	if (g_state == 2) return g_msp;
	if (g_state == 0)
	{
		g_state = 1;
		size_t avail = 0;
		if (sceKernelAvailableFlexibleMemorySize(&avail) >= 0) g_avail = avail;
		static const size_t sizes[] = { 1024 * MB, 768 * MB, 512 * MB, 384 * MB, 320 * MB, 256 * MB, 192 * MB, 128 * MB, 96 * MB, 64 * MB };
		int ok = 0;
		// 1) mémoire directe
		for (unsigned i = 0; !ok && i < sizeof sizes / sizeof sizes[0]; i++) ok = try_direct(sizes[i]);
		// 2) sinon mémoire flexible, en laissant au moins 160 Mo au système, et 256 Mo au plus
		if (!ok && avail > 224 * MB)
		{
			size_t s = (avail - 160 * MB) & ~(16 * MB - 1);
			if (s > 256 * MB) s = 256 * MB;
			ok = try_map(s);
		}
		for (unsigned i = 5; !ok && i < sizeof sizes / sizeof sizes[0]; i++) ok = try_map(sizes[i]);
		g_state = ok ? 2 : 3;
	}
	if (g_state == 2 && !g_traced)
	{
		g_traced = 1;
		obps4_trace("tas: %zu Mo (%s), memoire flexible annoncee %zu Mo", g_size / MB, g_why == 3 ? "memoire directe" : g_why == 1 ? "flexible" : "flexible systeme", g_avail / MB);
	}
	if (g_state == 3 && !g_traced)
	{
		g_traced = 1;
		obps4_trace("tas: IMPOSSIBLE (memoire flexible annoncee %zu Mo)", g_avail / MB);
	}
	return g_state == 2 ? g_msp : NULL;
}

void *__wrap_malloc(size_t n) { void *m = heap(); return m ? sceLibcMspaceMalloc(m, n ? n : 1) : NULL; }
void  __wrap_free(void *p) { if (p) { void *m = heap(); if (m) sceLibcMspaceFree(m, p); } }
void *__wrap_calloc(size_t a, size_t b) { void *m = heap(); return m ? sceLibcMspaceCalloc(m, a, b) : NULL; }
void *__wrap_realloc(void *p, size_t n)
{
	void *m = heap();
	if (!m) return NULL;
	if (!p) return sceLibcMspaceMalloc(m, n ? n : 1);
	if (!n) { sceLibcMspaceFree(m, p); return NULL; }
	return sceLibcMspaceRealloc(m, p, n);
}
void *__wrap_memalign(size_t al, size_t n) { void *m = heap(); return m ? sceLibcMspaceMemalign(m, al < 16 ? 16 : al, n) : NULL; }
void *__wrap___memalign(size_t al, size_t n) { return __wrap_memalign(al, n); }
void *__wrap_aligned_alloc(size_t al, size_t n) { return __wrap_memalign(al, n); }
int   __wrap_posix_memalign(void **out, size_t al, size_t n)
{
	void *m = heap();
	if (!m) return 12;
	return sceLibcMspacePosixMemalign(m, out, al < 16 ? 16 : al, n);
}
#endif
