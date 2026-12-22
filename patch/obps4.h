/*
 * OpenBOR PS4 : réglages communs du portage.
 * Deux variantes de compilation :
 *  - autonome (OBPS4_AUTONOME) : appli à part entière, menu de choix des modules d'OpenBOR,
 *    données dans /data/OpenBOR (Paks, Saves, Logs, ScreenShots).
 *  - lanceur : démarré par une autre appli avec « rom=<chemin du .pak> », y revient en quittant
 *    (OBPS4_DATA_DIR / OBPS4_PAKS_DIR donnés à la compilation).
 */
#ifndef OBPS4_PS4_H
#define OBPS4_PS4_H

#ifndef OBPS4_DATA_DIR
#define OBPS4_DATA_DIR "/data/OpenBOR"
#endif
#ifndef OBPS4_PAKS_DIR
#define OBPS4_PAKS_DIR OBPS4_DATA_DIR "/Paks"
#endif

void obps4_trace(const char *fmt, ...);
void obps4_install_crash(void);
void obps4_mkdirs(const char *path);   // comme « mkdir -p »
extern int obps4_quit_app;             // autonome : 1 = quitter l'appli (et non revenir au menu)
extern int obps4_in_game;              // 1 une fois un module lancé

#endif
