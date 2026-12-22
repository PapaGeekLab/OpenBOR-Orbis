/*
 * OpenBOR PS4 : boîte noire.
 * - <OBPS4_DATA_DIR>/Logs/boot-trace.log : une ligne par étape, écrite tout de suite (write + fsync).
 *   Variante autonome : seulement si le fichier <OBPS4_DATA_DIR>/debug.txt existe (sinon silencieux).
 * - plantage : toujours écrit dans <OBPS4_DATA_DIR>/Logs/crash.log.
 * - plantage (SIGSEGV/SIGBUS/SIGILL/SIGABRT/SIGFPE) : signal, adresse fautive, registres et
 *   adresses de code trouvées sur la pile, en adresses ELF (llvm-symbolizer --obj=openbor.elf 0x..).
 * Méthode des ports PS4 existants ; valeurs FreeBSD ont été mesurées sur la console :
 * les en-têtes PacBrew portent des numéros Linux (SA_SIGINFO=4, SIGBUS=7), faux pour le noyau PS4.
 */
#ifdef OBPS4_PS4
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "obps4.h"
#define OBPS4_TRACE OBPS4_DATA_DIR "/Logs/boot-trace.log"
#define OBPS4_CRASH OBPS4_DATA_DIR "/Logs/crash.log"

int obps4_quit_app = 0;
int obps4_in_game = 0;

void obps4_mkdirs(const char *path)
{
	char buf[256];
	size_t n = strlen(path);
	if (n >= sizeof buf) return;
	memcpy(buf, path, n + 1);
	for (size_t i = 1; i < n; i++)
		if (buf[i] == '/') { buf[i] = 0; mkdir(buf, 0777); buf[i] = '/'; }
	mkdir(buf, 0777);
}

static int g_verbose = -1;
static int obps4_verbose(void)
{
#ifdef OBPS4_AUTONOME
	if (g_verbose < 0) g_verbose = access(OBPS4_DATA_DIR "/debug.txt", F_OK) == 0;
	return g_verbose;
#else
	return 1;
#endif
}

extern char __text_start[];   // début de .text (link.x OpenOrbis)

static int g_fd = -1;
static int g_probe[2] = {-1, -1};

static int obps4_fd(void)
{
	if (g_fd < 0)
	{
		obps4_mkdirs(OBPS4_DATA_DIR "/Logs");
		g_fd = open(OBPS4_TRACE, O_WRONLY | O_CREAT | O_APPEND, 0666);
	}
	return g_fd;
}

static void obps4_write_all(int fd, const char *s)
{
	size_t n = strlen(s);
	while (n > 0)
	{
		ssize_t w = write(fd, s, n);
		if (w <= 0) return;
		s += w; n -= (size_t)w;
	}
}

void obps4_trace(const char *fmt, ...)
{
	if (!obps4_verbose()) return;
	char line[400];
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	int len = snprintf(line, sizeof line, "[%5ld.%03ld] ", (long)ts.tv_sec, (long)(ts.tv_nsec / 1000000));
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(line + len, sizeof line - len - 2, fmt, ap);
	va_end(ap);
	strcat(line, "\n");
	int fd = obps4_fd();
	if (fd < 0) return;
	obps4_write_all(fd, line);
	fsync(fd);
}

/* ---------- plantages ---------- */
// Valeurs du noyau PS4 (FreeBSD)
#define K_SIGILL  4
#define K_SIGABRT 6
#define K_SIGFPE  8
#define K_SIGBUS  10
#define K_SIGSEGV 11
#define K_SA_ONSTACK 0x1
#define K_SA_SIGINFO 0x40
#define K_MCONTEXT_OFFSET 0x40   // mesuré sur console
#define K_RIP 20
#define K_RSP 23
#define TEXT_WINDOW 0x4000000

struct bsd_sigaction { void (*handler)(int, void *, void *); int flags; uint32_t mask[4]; };
struct bsd_stack { void *sp; size_t size; int flags; };
extern int obps4_sigaction(int, const struct bsd_sigaction *, struct bsd_sigaction *) __asm__("sigaction");
extern int obps4_sigaltstack(const struct bsd_stack *, struct bsd_stack *) __asm__("sigaltstack");

static int is_code(uint64_t a)
{
	uintptr_t b = (uintptr_t)__text_start;
	return a >= b && a < b + TEXT_WINDOW;
}

// Pas de tuyau de sonde (pipe/fcntl peuvent être des appels musl non sûrs ici) :
// on se limite à la page courante de la pile et aux 3 suivantes.
static int readable(const void *p) { (void)p; return 1; }

static void obps4_crash(int sig, void *info, void *ctx)
{
	static volatile int depth = 0;
	if (depth++ > 0) _exit(128 + sig);
	char line[256];
	obps4_mkdirs(OBPS4_DATA_DIR "/Logs");
	int fd = open(OBPS4_CRASH, O_WRONLY | O_CREAT | O_APPEND, 0666);
	if (fd < 0) _exit(128 + sig);

	const uint64_t *regs = (const uint64_t *)((char *)ctx + K_MCONTEXT_OFFSET);
	uint64_t rip = regs[K_RIP], rsp = regs[K_RSP];
	uint64_t addr = *(const uint64_t *)((char *)info + 24);
	int code = *(const int *)((char *)info + 8);
	snprintf(line, sizeof line, "\n=== PLANTAGE signal %d (code %d), adresse fautive 0x%llx\n", sig, code, (unsigned long long)addr);
	obps4_write_all(fd, line);
	snprintf(line, sizeof line, "rip 0x%llx%s elf 0x%llx, rsp 0x%llx, text a %p\n",
	         (unsigned long long)rip, is_code(rip) ? "" : " (hors eboot)",
	         (unsigned long long)(rip - (uintptr_t)__text_start), (unsigned long long)rsp, (void *)__text_start);
	obps4_write_all(fd, line);
	static const char *names[] = {"rdi","rsi","rdx","rcx","r8","r9","rax","rbx","rbp","r10","r11","r12","r13","r14","r15"};
	for (int i = 0; i < 15; i++)
	{
		snprintf(line, sizeof line, "%s 0x%llx%s", names[i], (unsigned long long)regs[1 + i], i % 4 == 3 ? "\n" : "  ");
		obps4_write_all(fd, line);
	}
	if (addr < rsp && rsp - addr < 0x10000) obps4_write_all(fd, "\n=> faute juste sous la pile : pile epuisee\n");
	obps4_write_all(fd, "\nadresses de code sur la pile (elf) :\n");
	const uint64_t *st = (const uint64_t *)rsp;
	int found = 0;
	for (int i = 0; i < 1536 && found < 40; i++)
	{
		if (is_code(st[i]))
		{
			snprintf(line, sizeof line, "  [rsp+0x%x] 0x%llx\n", i * 8, (unsigned long long)(st[i] - (uintptr_t)__text_start));
			obps4_write_all(fd, line);
			found++;
		}
	}
	obps4_write_all(fd, "=== fin\n");
	fsync(fd);
	_exit(128 + sig);
}

static void obps4_set(int sig)
{
	struct bsd_sigaction a;
	memset(&a, 0, sizeof a);
	a.handler = obps4_crash;
	a.flags = K_SA_SIGINFO | K_SA_ONSTACK;
	obps4_sigaction(sig, &a, NULL);
}

static char g_altstack[64 * 1024] __attribute__((aligned(16)));

// Appelée en tête de main (libc prête) : chaque étape tracée, pour voir laquelle tue le programme.
void obps4_install_crash(void)
{
	obps4_trace("main: entree, pose des gestionnaires de plantage");
	struct bsd_stack st = { g_altstack, sizeof g_altstack, 0 };
	int r = obps4_sigaltstack(&st, NULL);
	obps4_trace("sigaltstack = %d", r);
	static const int sigs[] = { K_SIGSEGV, K_SIGBUS, K_SIGILL, K_SIGABRT, K_SIGFPE };
	for (int i = 0; i < 5; i++)
	{
		struct bsd_sigaction act;
		memset(&act, 0, sizeof act);
		act.handler = obps4_crash;
		act.flags = K_SA_SIGINFO | (r == 0 ? K_SA_ONSTACK : 0);
		int rs = obps4_sigaction(sigs[i], &act, NULL);
		obps4_trace("sigaction(%d) = %d", sigs[i], rs);
	}
	obps4_trace("gestionnaires de plantage installes");
}

// Constructeur minimal : seulement prouver que le programme est chargé.
__attribute__((constructor)) static void obps4_early(void)
{
	obps4_trace("==== OpenBOR PS4 : initialisation statique (text a %p)", (void *)__text_start);
	obps4_trace("constructeur fini");
}
#endif
