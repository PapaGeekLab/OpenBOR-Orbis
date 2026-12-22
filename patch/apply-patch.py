#!/usr/bin/env python3
# Correctifs OpenBOR PS4 (OBPS4_PS4).
import sys, shutil, os
E = sys.argv[1]  # dossier engine/
HERE = os.path.dirname(os.path.abspath(__file__))

def rd(p): return open(os.path.join(E, p), encoding='utf-8', errors='surrogateescape').read()
def wr(p, s): open(os.path.join(E, p), 'w', encoding='utf-8', errors='surrogateescape').write(s)
def sub(s, a, b, n=1):
    c = s.count(a)
    if c != n: raise SystemExit("motif trouve %d fois (attendu %d): %r" % (c, n, a[:80]))
    return s.replace(a, b)

# ---------- video.c : affichage PS4 ----------
shutil.copy(os.path.join(HERE, 'video_ps4.c'), os.path.join(E, 'sdl', 'video_ps4.c'))
shutil.copy(os.path.join(HERE, 'obps4.h'), os.path.join(E, 'sdl', 'obps4.h'))
shutil.copy(os.path.join(HERE, 'obps4_piglet_stubs.c'), os.path.join(E, 'sdl', 'obps4_piglet_stubs.c'))
s = rd('sdl/video.c')
s = sub(s, '#if ANDROID\n', '#if defined(OBPS4_PS4)\n\n#include "video_ps4.c"\n\n#elif ANDROID\n')
wr('sdl/video.c', s)

# ---------- sdlport.c : lancement direct, dossiers, retour à l'appli ----------
s = rd('sdl/sdlport.c')
s = sub(s, '#undef usleep\n', '''#undef usleep

#ifdef OBPS4_PS4
#include <sys/stat.h>
#include <orbis/SystemService.h>
#include "obps4.h"
#define OBPS4_BASE OBPS4_DATA_DIR
// Fin d'OpenBOR (jamais exit sur PS4).
// Lanceur : retour à l'appli qui l'a démarré. Autonome : retour au menu des modules
// (on se relance), ou sortie propre de l'appli si « Quit » a été choisi dans le menu.
static void obps4_retour(void)
{
#ifdef OBPS4_AUTONOME
	if (obps4_quit_app)
	{
		obps4_trace("sortie de l'appli : LoadExec(exit)");
		sceSystemServiceLoadExec("exit", NULL);
		return;
	}
	static const char *args[] = { "menu=1", NULL };
	printf("[ps4] retour au menu des modules\\n");
	sceSystemServiceLoadExec("/app0/eboot.bin", args);
#else
	static const char *args[] = { "retour=openbor", NULL };
	printf("[ps4] retour a l'appli\\n");
	sceSystemServiceLoadExec("/app0/eboot.bin", args);
#endif
}
#endif
''')
s = sub(s, 'char paksDir[MAX_FILENAME_LEN] = {"Paks"};\nchar savesDir[MAX_FILENAME_LEN] = {"Saves"};\nchar logsDir[MAX_FILENAME_LEN] = {"Logs"};\nchar screenShotsDir[MAX_FILENAME_LEN] = {"ScreenShots"};',
'''#ifdef OBPS4_PS4
char paksDir[MAX_FILENAME_LEN] = {OBPS4_PAKS_DIR};
char savesDir[MAX_FILENAME_LEN] = {OBPS4_BASE "/Saves"};
char logsDir[MAX_FILENAME_LEN] = {OBPS4_BASE "/Logs"};
char screenShotsDir[MAX_FILENAME_LEN] = {OBPS4_BASE "/ScreenShots"};
#else
char paksDir[MAX_FILENAME_LEN] = {"Paks"};
char savesDir[MAX_FILENAME_LEN] = {"Saves"};
char logsDir[MAX_FILENAME_LEN] = {"Logs"};
char screenShotsDir[MAX_FILENAME_LEN] = {"ScreenShots"};
#endif''')
s = sub(s, '''	SDL_Delay(1000);
	SDL_Quit(); // call this instead of atexit(SDL_Quit); It's best practice!
    exit(reset);''', '''#ifdef OBPS4_PS4
	SDL_Quit();
	obps4_retour();
	exit(reset);
#else
	SDL_Delay(1000);
	SDL_Quit(); // call this instead of atexit(SDL_Quit); It's best practice!
    exit(reset);
#endif''')
s = sub(s, '''	setSystemRam();
	initSDL();
''', '''#ifdef OBPS4_PS4
	obps4_mkdirs(OBPS4_PAKS_DIR);
	mkdir(OBPS4_BASE, 0777);
	if(chdir(OBPS4_BASE) != 0) printf("[ps4] chdir %s impossible\\n", OBPS4_BASE);
	mkdir("Saves", 0777); mkdir("Logs", 0777); mkdir("ScreenShots", 0777);
#endif
	setSystemRam();
	initSDL();
''')
s = sub(s, '''   int romArg = 0;
   if(argc == 2) {
      memcpy(packfile, argv[1], strlen(argv[1]));
      if(fileExists(packfile)) {
         romArg = 1;
      }
   }

   if(!romArg) {
       Menu();
   }
''', '''   int romArg = 0;
#ifdef OBPS4_PS4
   // L'appli lanceuse passe « rom=<chemin du .pak> » (sa place dans argv varie).
   for(int a = 0; a < argc; a++) {
      if(argv[a] && strncmp(argv[a], "rom=", 4) == 0) {
         strncpy(packfile, argv[a] + 4, MAX_FILENAME_LEN - 1);
         packfile[MAX_FILENAME_LEN - 1] = 0;
         romArg = fileExists(packfile) ? 1 : 0;
         printf("[ps4] jeu demande : %s (%s)\\n", packfile, romArg ? "trouve" : "introuvable");
         break;
      }
   }
#ifdef OBPS4_AUTONOME
   if(!romArg) {
       obps4_trace("menu des modules");
       Menu();
   }
#else
   if(!romArg) {
       printf("[ps4] aucun jeu valable : retour a l'appli\\n");
       borExit(0);
   }
#endif
#else
   if(argc == 2) {
      memcpy(packfile, argv[1], strlen(argv[1]));
      if(fileExists(packfile)) {
         romArg = 1;
      }
   }

   if(!romArg) {
       Menu();
   }
#endif
''')
wr('sdl/sdlport.c', s)

# ---------- control.c : stick gauche = croix, R3 = menu, double appui pavé tactile = retour ----------
s = rd('sdl/control.c')
s = sub(s, '''			joysticks[i].Data = joysticks[i].Buttons;''', '''#ifdef OBPS4_PS4
			// Manette PS4 (SDL PacBrew) : boutons 11..14 = croix haut/bas/gauche/droite.
			// Le stick gauche (axes 0 et 1) commande aussi la croix.
			if(joysticks[i].NumButtons > 14 && joysticks[i].NumAxes >= 2)
			{
				int ax = SDL_JoystickGetAxis(joystick[i], 0), ay = SDL_JoystickGetAxis(joystick[i], 1);
				if(ax < -1*T_AXIS*2) joysticks[i].Buttons |= (u64)1 << 13;
				if(ax >    T_AXIS*2) joysticks[i].Buttons |= (u64)1 << 14;
				if(ay < -1*T_AXIS*2) joysticks[i].Buttons |= (u64)1 << 11;
				if(ay >    T_AXIS*2) joysticks[i].Buttons |= (u64)1 << 12;
			}
#endif
			joysticks[i].Data = joysticks[i].Buttons;''')
s = sub(s, '''int keyboard_getlastkey()''', '''#ifdef OBPS4_PS4
// Bouton 6 = pavé tactile, bouton 8 = R3 (SDL PacBrew).
// La PS4 ne signale que des appuis brefs : deux appuis en moins de 1,5 s = retour à l'appli.
static void obps4_pad_extra(Uint8* keystate)
{
	static int last[JOY_LIST_TOTAL];
	static Uint32 lastTap = 0;
	int i, esc = 0;
	for(i = 0; i < JOY_LIST_TOTAL; i++)
	{
		if(joystick[i] == NULL) { last[i] = 0; continue; }
		int t = SDL_JoystickGetButton(joystick[i], 6);
		if(t && !last[i])
		{
			Uint32 now = SDL_GetTicks();
			printf("[ps4] pave tactile (manette %d)\\n", i);
			if(lastTap && now - lastTap < 1500
#ifdef OBPS4_AUTONOME
			   && obps4_in_game
#endif
			   )
			{
				printf("[ps4] double appui : retour a l'appli\\n");
				borShutdown(0, DEFAULT_SHUTDOWN_MESSAGE);
			}
			lastTap = now;
		}
		last[i] = t;
		if(SDL_JoystickGetButton(joystick[i], 8)) esc = 1;
	}
	if(keystate) keystate[SDL_SCANCODE_ESCAPE] = esc;
}
#endif

int keyboard_getlastkey()''')
s = sub(s, '''	getPads(keystate,keystate_def);
''', '''	getPads(keystate,keystate_def);
#ifdef OBPS4_PS4
	obps4_pad_extra(keystate);
#endif
''')
wr('sdl/control.c', s)

# ---------- openbor.c : réglages par défaut PS4 ----------
s = rd('openbor.c')
s = sub(s, '''void clearbuttons(int player)
{''', '''#ifdef OBPS4_PS4
// Manette PS4 (numéros SDL PacBrew) : 0 Croix, 1 Rond, 2 Carré, 3 Triangle,
// 4 OPTIONS, 9 L1, 10 R1, 11..14 croix haut/bas/gauche/droite.
static void obps4_default_pad(int player)
{
#define OBPS4_JB(b) (JOY_LIST_FIRST + 1 + player * JOY_MAX_INPUTS + (b))
    savedata.keys[player][SDID_MOVEUP]    = OBPS4_JB(11);
    savedata.keys[player][SDID_MOVEDOWN]  = OBPS4_JB(12);
    savedata.keys[player][SDID_MOVELEFT]  = OBPS4_JB(13);
    savedata.keys[player][SDID_MOVERIGHT] = OBPS4_JB(14);
    savedata.keys[player][SDID_ATTACK]    = OBPS4_JB(2);
    savedata.keys[player][SDID_ATTACK2]   = OBPS4_JB(1);
    savedata.keys[player][SDID_ATTACK3]   = OBPS4_JB(9);
    savedata.keys[player][SDID_ATTACK4]   = OBPS4_JB(10);
    savedata.keys[player][SDID_JUMP]      = OBPS4_JB(0);
    savedata.keys[player][SDID_SPECIAL]   = OBPS4_JB(3);
    savedata.keys[player][SDID_START]     = OBPS4_JB(4);
    savedata.keys[player][SDID_SCREENSHOT] = CONTROL_NONE;
#undef OBPS4_JB
}
#endif

void clearbuttons(int player)
{''')
# appel à la fin de clearbuttons : juste avant la fonction suivante
i = s.index('void clearbuttons(int player)\n{')
j = s.index('\n}\n', i)
s = s[:j] + '\n#ifdef OBPS4_PS4\n    if (player >= 0 && player < 4) obps4_default_pad(player);\n#endif' + s[j:]
s = sub(s, '''    #ifdef SDL
    savedata.usegl = 1;
    savedata.hwfilter = 1;''', '''    #ifdef SDL
    savedata.usegl = 1;
    savedata.hwfilter = 1;
    #ifdef OBPS4_PS4
    savedata.usegl = 0;
    savedata.fullscreen = 1;
    #endif''')
wr('openbor.c', s)

# ---------- ram.c : pas de sysinfo sur PS4 ----------
s = rd('source/ramlib/ram.c')
s = sub(s, '#elif LINUX\n#include <sys/sysinfo.h>', '#elif defined(OBPS4_PS4)\n#include <unistd.h>\n#elif LINUX\n#include <sys/sysinfo.h>')
s = sub(s, '''#elif LINUX
    struct sysinfo info;
    sysinfo(&info);
    return ((u64)info.freeram) * info.mem_unit;''', '''#elif defined(OBPS4_PS4)
    return ((u64)2048 << 20) / byte_size;
#elif LINUX
    struct sysinfo info;
    sysinfo(&info);
    return ((u64)info.freeram) * info.mem_unit;''')
s = sub(s, '''#elif LINUX
    struct sysinfo info;
    sysinfo(&info);
    systemRam = ((u64)info.totalram) * info.mem_unit;''', '''#elif defined(OBPS4_PS4)
    systemRam = (u64)4608 << 20;
#elif LINUX
    struct sysinfo info;
    sysinfo(&info);
    systemRam = ((u64)info.totalram) * info.mem_unit;''')
s = sub(s, '''#elif LINUX
    unsigned long vm = 0;''', '''#elif defined(OBPS4_PS4)
    return 0;
#elif LINUX
    unsigned long vm = 0;''')
wr('source/ramlib/ram.c', s)

# ---------- utils.c : pas de mallinfo2 ----------
s = rd('source/utils.c')
s = sub(s, '#if LINUX && !DARWIN && !ANDROID\n        writeToLogFile("Memory usage at exit: %u\\n", mallinfo2().arena);',
        '#if LINUX && !DARWIN && !ANDROID && !defined(OBPS4_PS4)\n        writeToLogFile("Memory usage at exit: %u\\n", mallinfo2().arena);')
wr('source/utils.c', s)
# ---------- datetime.c : gettimeofday existe sur PS4 ----------
s = rd('source/openborscript/datetime.c')
s = sub(s, "#elif defined(__linux__) || defined(__ANDROID__) || defined(__APPLE__)\n#include <sys/time.h>",
        "#elif defined(__linux__) || defined(__ANDROID__) || defined(__APPLE__) || defined(OBPS4_PS4)\n#include <sys/time.h>")
wr('source/openborscript/datetime.c', s)
# ---------- boîte noire (boot-trace.log + plantages) ----------
shutil.copy(os.path.join(HERE, 'obps4_trace.c'), os.path.join(E, 'sdl', 'obps4_trace.c'))
shutil.copy(os.path.join(HERE, 'obps4_malloc.c'), os.path.join(E, 'sdl', 'obps4_malloc.c'))
s = rd('source/globals.h')
s = sub(s, '#ifndef PP_TEST\n#define printf writeToLogFile\n', '#ifndef PP_TEST\n#ifdef OBPS4_PS4\n#include \"obps4.h\"\n#endif\n#define printf writeToLogFile\n')
wr('source/globals.h', s)

s = rd('sdl/sdlport.c')
s = sub(s, '''	printf("[ps4] retour a l'appli\\n");
	sceSystemServiceLoadExec("/app0/eboot.bin", args);
#endif''', '''	printf("[ps4] retour a l'appli\\n");
	obps4_trace("retour: LoadExec(/app0/eboot.bin, retour=openbor)...");
	int r = sceSystemServiceLoadExec("/app0/eboot.bin", args);
	obps4_trace("retour: LoadExec = 0x%x (ne devrait pas revenir)", r);
#endif''')
s = sub(s, '''#ifdef OBPS4_PS4
	SDL_Quit();
	obps4_retour();''', '''#ifdef OBPS4_PS4
	obps4_trace("borExit(%d)", reset);
	SDL_Quit();
	obps4_retour();''')
s = sub(s, '''#ifdef OBPS4_PS4
	obps4_mkdirs(OBPS4_PAKS_DIR);''', '''#ifdef OBPS4_PS4
	obps4_trace("main: argc=%d", argc);
	for(int a = 0; a < argc; a++) obps4_trace("main: argv[%d] = %s", a, argv[a] ? argv[a] : "(null)");
	obps4_mkdirs(OBPS4_PAKS_DIR);''')
s = sub(s, '''	if(chdir(OBPS4_BASE) != 0) printf("[ps4] chdir %s impossible\\n", OBPS4_BASE);''', '''	{ int cr = chdir(OBPS4_BASE); obps4_trace("chdir(%s) = %d", OBPS4_BASE, cr); }''')
s = sub(s, '''	setSystemRam();
	initSDL();
''', '''#ifdef OBPS4_PS4
	obps4_trace("setSystemRam...");
#endif
	setSystemRam();
#ifdef OBPS4_PS4
	obps4_trace("initSDL...");
#endif
	initSDL();
#ifdef OBPS4_PS4
	obps4_trace("initSDL fini");
#endif
''')
s = sub(s, '''	dirExists(screenShotsDir, 1);
''', '''	dirExists(screenShotsDir, 1);
#ifdef OBPS4_PS4
	obps4_trace("dossiers prets");
#endif
''')
s = sub(s, '''   if(!romArg) {
       printf("[ps4] aucun jeu valable : retour a l'appli\\n");''', '''   obps4_trace("jeu : %s (%s)", packfile, romArg ? "trouve" : "INTROUVABLE");
   if(!romArg) {
       printf("[ps4] aucun jeu valable : retour a l'appli\\n");''')
s = sub(s, '''	openborMain(argc, argv);''', '''#ifdef OBPS4_PS4
	obps4_trace("openborMain...");
	obps4_in_game = 1;
#endif
	openborMain(argc, argv);''')
s = sub(s, 'int main(int argc, char *argv[])\n{\n', 'int main(int argc, char *argv[])\n{\n#ifdef OBPS4_PS4\n\tobps4_install_crash();\n#endif\n')
wr('sdl/sdlport.c', s)

s = rd('openbor.c')
s = sub(s, '''    printf("Game Selected: %s\\n\\n", packfile);
    loadsettings();
    startup();''', '''    printf("Game Selected: %s\\n\\n", packfile);
#ifdef OBPS4_PS4
    obps4_trace("openborMain: loadsettings...");
#endif
    loadsettings();
#ifdef OBPS4_PS4
    obps4_trace("openborMain: startup...");
#endif
    startup();
#ifdef OBPS4_PS4
    obps4_trace("openborMain: startup fini, boucle principale");
#endif''')
s = sub(s, '''    loadHighScoreFile();
    clearSavedGame();

    init_videomodes(1);''', '''#ifdef OBPS4_PS4
    obps4_trace("startup: pak_init fait");
#endif
    loadHighScoreFile();
    clearSavedGame();

#ifdef OBPS4_PS4
    obps4_trace("startup: init_videomodes...");
#endif
    init_videomodes(1);''')
s = sub(s, '''    printf("Initialize Sound.............\\t");
    if(sound_init())''', '''    printf("Initialize Sound.............\\t");
#ifdef OBPS4_PS4
    obps4_trace("startup: sound_init...");
#endif
    if(sound_init())''')
s = sub(s, '''    startup_done = 1;
''', '''    startup_done = 1;
#ifdef OBPS4_PS4
    obps4_trace("startup: termine");
#endif
''')
wr('openbor.c', s)

s = rd('sdl/control.c')
s = sub(s, '''void control_init(int joy_enable)
{
	int i;
''', '''void control_init(int joy_enable)
{
	int i;
#ifdef OBPS4_PS4
	obps4_trace("control_init(%d), manettes SDL=%d", joy_enable, SDL_NumJoysticks());
#endif
''')
wr('sdl/control.c', s)

s = rd('sdl/sblaster.c')
s = sub(s, '''	if (!(audio_dev = SDL_OpenAudioDevice(NULL, 0, &spec, &cspec, 0))) return 0;''', '''	audio_dev = SDL_OpenAudioDevice(NULL, 0, &spec, &cspec, 0);
#ifdef OBPS4_PS4
	obps4_trace("son: SDL_OpenAudioDevice(%d Hz) = %d %s", samplerate, (int)audio_dev, audio_dev ? "" : SDL_GetError());
#endif
	if (!audio_dev) return 0;''')
wr('sdl/sblaster.c', s)

# ---------- chemins absolus (ne pas dépendre de chdir sur PS4) ----------
s = rd('source/utils.c')
s = sub(s, '#if ANDROID\n//msmalik681', '''#if defined(OBPS4_PS4)
#include "obps4.h"
#define OBPS4_DATA OBPS4_DATA_DIR
#define CHECK_LOGFILE(type)  type ? fileExists(OBPS4_DATA "/Logs/OpenBorLog.txt") : fileExists(OBPS4_DATA "/Logs/ScriptLog.txt")
#define OPEN_LOGFILE(type)   type ? fopen(OBPS4_DATA "/Logs/OpenBorLog.txt", "wt") : fopen(OBPS4_DATA "/Logs/ScriptLog.txt", "wt")
#define APPEND_LOGFILE(type) type ? fopen(OBPS4_DATA "/Logs/OpenBorLog.txt", "at") : fopen(OBPS4_DATA "/Logs/ScriptLog.txt", "at")
#define READ_LOGFILE(type)   type ? fopen(OBPS4_DATA "/Logs/OpenBorLog.txt", "rt") : fopen(OBPS4_DATA "/Logs/ScriptLog.txt", "rt")
#define COPY_ROOT_PATH(buf, name) strcpy(buf, OBPS4_DATA "/"); strcat(buf, name); strcat(buf, "/");
#define COPY_PAKS_PATH(buf, name) strcpy(buf, paksDir); strcat(buf, "/"); strcat(buf, name);
#elif ANDROID
//msmalik681''')
wr('source/utils.c', s)
s = rd('openborscript.c')
s = sub(s, '''        write_length = snprintf(path, path_capacity, "./%s%s", pathname, filename);''', '''#ifdef OBPS4_PS4
        write_length = snprintf(path, path_capacity, OBPS4_DATA_DIR "/%s%s", pathname, filename);
#else
        write_length = snprintf(path, path_capacity, "./%s%s", pathname, filename);
#endif''')
wr('openborscript.c', s)


# ---------- anciens modules : images .gif/.pcx/.bmp ----------
shutil.copy(os.path.join(HERE, 'obps4_loadimg_2024.c'), os.path.join(E, 'source', 'gamelib', 'loadimg.c'))
s = rd('openbor.c')
s = sub(s, """        if(testpackfile(sprite_load->path, packfile) >= 0) {
            *sprite_load->sprite = loadsprite(sprite_load->path,
                                              sprite_load->x_offset,
                                              sprite_load->y_offset,
                                              pixelformat);
        }""", """        if(testpackfile(sprite_load->path, packfile) >= 0) {
            *sprite_load->sprite = loadsprite(sprite_load->path,
                                              sprite_load->x_offset,
                                              sprite_load->y_offset,
                                              pixelformat);
        }
#ifdef OBPS4_PS4
        else {
            /* anciens modules : même sprite en .gif */
            char obps4_gif[MAX_BUFFER_LEN];
            size_t obps4_n = strlen(sprite_load->path);
            snprintf(obps4_gif, sizeof(obps4_gif), "%.*s.gif", (int)(obps4_n - 4), sprite_load->path);
            if(testpackfile(obps4_gif, packfile) >= 0) {
                *sprite_load->sprite = loadsprite(obps4_gif,
                                                  sprite_load->x_offset,
                                                  sprite_load->y_offset,
                                                  pixelformat);
            }
        }
#endif""")
wr('openbor.c', s)


# ---------- menu.c : menu des modules de la variante autonome (manette PS4) ----------
s = rd('sdl/menu.c')
s = sub(s, """		case FLAG_START:
		case FLAG_ATTACK:
			// Start Engine!
			status = 1;
			break;
""", """#ifdef OBPS4_AUTONOME
		// Manette PS4 : Croix ou OPTIONS = lancer, Carré = journaux, Rond = musique, Triangle = quitter
		case FLAG_START:
		case FLAG_JUMP:
			status = 1;
			break;
		case FLAG_ATTACK:
			status = 3;
			break;
#else
		case FLAG_START:
		case FLAG_ATTACK:
			// Start Engine!
			status = 1;
			break;
#endif
""")
s = sub(s, """		case FLAG_JUMP:
			//drawLogs();
			status = 3;
			break;
""", """#ifndef OBPS4_AUTONOME
		case FLAG_JUMP:
			//drawLogs();
			status = 3;
			break;
#endif
""")
s = sub(s, """	if(dListTotal < 1) printText((isWide ? 30 : 8), (isWide ? 33 : 24), RED, 0, 0, "No modules In Paks Folder!");""",
"""#ifdef OBPS4_AUTONOME
	if(dListTotal < 1)
	{
		printText(8, 24, RED, 0, 0, "Aucun module (.pak) dans");
		printText(8, 35, RED, 0, 0, "No module (.pak) found in");
		printText(8, 50, WHITE, 0, 0, "%s", paksDir);
		printText(8, 66, GRAY, 0, 0, "Triangle : quitter / quit");
	}
#else
	if(dListTotal < 1) printText((isWide ? 30 : 8), (isWide ? 33 : 24), RED, 0, 0, "No modules In Paks Folder!");
#endif""")
s = sub(s, """#else
	//Kratus (13-03-21) changed the function "control_getkeyname" (Windows) to a direct string, because it will always use the default keys and can't be changed
	printText((isWide ? 23 : 4),(isWide ? 251 : 226), WHITE, 0, 0, "A: Start Game");""", """#elif defined(OBPS4_AUTONOME)
	printText(4, 226, WHITE, 0, 0, "X: Start");
	printText(84, 226, WHITE, 0, 0, "O: Music");
	printText(164, 226, WHITE, 0, 0, "[]: Logs");
	printText(244, 226, WHITE, 0, 0, "/\\\\: Quit");
#else
	//Kratus (13-03-21) changed the function "control_getkeyname" (Windows) to a direct string, because it will always use the default keys and can't be changed
	printText((isWide ? 23 : 4),(isWide ? 251 : 226), WHITE, 0, 0, "A: Start Game");""")
s = sub(s, """	if((dListTotal = findPaks()) != 1)""", """#ifdef OBPS4_AUTONOME
	if((dListTotal = findPaks()) >= 0)   // toujours le menu, même avec un seul module
#else
	if((dListTotal = findPaks()) != 1)
#endif""")
s = sub(s, """		if(ctrl == 2)
		{""", """		if(ctrl == 2)
		{
#ifdef OBPS4_AUTONOME
			obps4_quit_app = 1;
#endif""")
wr('sdl/menu.c', s)

print("correctifs OpenBOR PS4 appliques")
