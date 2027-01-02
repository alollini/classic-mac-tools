/* essai.c - hl_commun.c, sans émulateur : une mémoire de Mac inventée, une vraie liste, de vrais programmes.
 * SPDX-License-Identifier: MIT      sh essais/essai.sh */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <dirent.h>
#include "../hote_lance.h"
#define BASE 0x1000u
static unsigned char ram[4096]; static char journal[200000]; static int fautes, essais; static char T[300];
static unsigned char *adr(void *x, uint32_t a, uint32_t *n, int e) { (void)x; (void)e; if (a < BASE || a - BASE >= sizeof ram) return NULL; if (*n > sizeof ram - (a - BASE)) *n = (uint32_t)(sizeof ram - (a - BASE)); return ram + (a - BASE); }
static void jo(void *x, const char *l) { (void)x; strcat(journal, l); strcat(journal, "\n"); }
static void ok(int v, const char *q) { essais++; if (!v) { fautes++; printf("FAUTE : %s\n%s", q, journal); } }
static char *ch(const char *f) { static char t[4][600]; static int k; k = (k + 1) & 3; snprintf(t[k], sizeof t[k], "%s/%s", T, f); return t[k]; }
static void ecrire(const char *f, const char *s, int mode) { FILE *h = fopen(ch(f), "w"); fputs(s, h); fclose(h); chmod(ch(f), (mode_t)mode); }
static char *lire(const char *f) { static char t[20000]; FILE *h; int i; t[0] = 0; for (i = 0; i < 100; i++) { if ((h = fopen(ch(f), "r"))) { size_t n = fread(t, 1, sizeof t - 1, h); t[n] = 0; fclose(h); if (n && strstr(t, "FIN")) return t; } usleep(20000); } return t; }
static int32_t lance(const char *n) { usleep(1050000); strcpy((char *)ram, n); journal[0] = 0; return hl_appel(HL_LANCE, BASE, 0, 0, 0); }
int main(int c, char **v)
{
    static const HlMac m = { adr, jo, NULL }; const char *p[2]; char t[2000]; int i; (void)c;
    snprintf(T, sizeof T, "%s", v[1]); umask(022);
    mkdir(ch("liste"), 0755); mkdir(ch("partage"), 0755); mkdir(ch("partage/dedans"), 0755);
    p[0] = ch("partage"); p[0] = strdup(p[0]); p[1] = strdup(ch("absent"));
    ok(!hl_brancher(&m, ch("rien"), p, 2) && !journal[0], "pas de liste : pas de porte, pas un mot");
    ok(hl_appel(HL_VERSION, 0, 0, 0, 0) == HL_E_INCONNU, "porte fermee : tout est refuse");
    ok(!hl_brancher(&m, ch("partage/dedans"), p, 2), "liste dans un dossier partage");
    ok(!hl_brancher(&m, ch("partage"), p, 2), "liste = dossier partage");
    { const char *q[1]; q[0] = T; ok(!hl_brancher(&m, ch("liste"), q, 1), "dossier partage au-dessus de la liste"); q[0] = "/"; ok(!hl_brancher(&m, ch("liste"), q, 1), "le disque entier partage"); }
    symlink(ch("liste"), ch("partage/lien")); ok(!hl_brancher(&m, ch("liste"), (const char *const *)(const char *[]){ strdup(ch("partage/lien")) }, 1), "par un lien"); unlink(ch("partage/lien"));
    chmod(ch("liste"), 0777); ok(!hl_brancher(&m, ch("liste"), p, 2), "liste que d'autres peuvent ecrire"); chmod(ch("liste"), 0755);
    ecrire("temoin", "#!/bin/sh\n{ for a in \"$0\" \"$@\"; do echo \"[$a]\"; done; echo \"LD=$LD_LIBRARY_PATH\"; ls -l /proc/self/fd | grep -c 'secret'; grep SigBlk /proc/self/status; ps -o pid=,ppid=,sid= -p $$; pwd; echo FIN; } > \"$SORTIE\"\n", 0755);
    snprintf(t, sizeof t, "[Desktop Entry]\nName=x\n[Autre]\nExec=/bin/false\n[Desktop Entry]\nExec=%s/temoin %%u \"deux mots\" a%%%%b ; $(touch %s/pirate) \"\\\\$HOME\" --x=%%f\n", T, T); ecrire("liste/Bon essai.desktop", t, 0644);
    snprintf(t, sizeof t, "[Desktop Entry]\nExec=%s/temoin change\nX-HoteLance-Mac=eteindre\n", T); ecrire("liste/Changer de session.desktop", t, 0644);
    ecrire("liste/Vide.desktop", "[Desktop Entry]\nName=Vide\n", 0644); ecrire("liste/Absent.desktop", "[Desktop Entry]\nExec=ce-programme-n-existe-pas\n", 0644);
    ecrire("liste/Relatif.desktop", "[Desktop Entry]\nExec=../temoin\n", 0644); ecrire("liste/Ouvert.desktop", "[Desktop Entry]\nExec=/bin/true\n", 0666);
    ecrire("liste/Terminal.desktop", "[Desktop Entry]\nExec=/bin/true\nTerminal=true\n", 0644); ecrire("liste/Guillemet.desktop", "[Desktop Entry]\nExec=/bin/true \"a\n", 0644);
    ecrire("liste/Casse.desktop", "[Desktop Entry]\nExec=/etc/passwd\n", 0644); ecrire("liste/\303\211t\303\251.desktop", "[Desktop Entry]\nExec=/bin/true\n", 0644);
    ecrire("ailleurs", "[Desktop Entry]\nExec=/bin/true\n", 0644); symlink(ch("ailleurs"), ch("liste/Lien.desktop")); mkdir(ch("liste/Dossier.desktop"), 0755); mkfifo(ch("liste/Tuyau.desktop"), 0644);
    setenv("SORTIE", ch("sortie"), 1); setenv("LD_LIBRARY_PATH", "/la/notre", 1); setenv("HOME", T, 1); if (!freopen(ch("secret"), "w+", stdin)) return 9;
    fopen(ch("secret"), "r");
    journal[0] = 0; ok(hl_brancher(&m, ch("liste"), p, 2) == 1, "la porte s'ouvre"); ok(hl_appel(HL_VERSION, 0, 0, 0, 0) == 1, "version");
    i = hl_appel(HL_NOMBRE, 0, 0, 0, 0); ok(i == 8, "nombre : ni lien, ni dossier, ni tuyau, ni accent, ni fichier ouvert a tous"); if (i != 8) printf("  %d\n", i);
    ok(hl_appel(HL_NOM, 1, BASE + 100, 32, 0) == 9 && !strcmp((char *)ram + 100, "Bon essai"), "nom, en ordre"); ok(hl_appel(HL_NOM, 99, BASE, 32, 0) == HL_E_NOM, "rang trop grand");
    ok(hl_appel(HL_NOM, 1, BASE + 4090, 32, 0) == HL_E_ADRESSE, "place hors du Mac"); ok(hl_appel(HL_NOM, 1, 0xFFFFFFFCu, 32, 0) == HL_E_ADRESSE, "adresse qui deborde"); ok(hl_appel(HL_NOM, 1, BASE, 9, 0) == HL_E_ADRESSE, "trop petite");
    ok(hl_appel(HL_ICONE, 0, 0, 0, 0) == HL_E_INCONNU && hl_appel(77, 0, 0, 0, 0) == HL_E_INCONNU, "operations inconnues");
    ok(lance("Bon essai") == 0, "lance"); { char *s = lire("sortie"); pid_t a = 0, b = 0, d = 0; const char *q = strstr(s, "SigBlk"); snprintf(t, sizeof t, "[%s/temoin]\n[deux mots]\n[a%%b]\n[;]\n[$(touch]\n[%s/pirate)]\n[$HOME]\n[--x=]\nLD=\n0\n", T, T);
        ok(!strncmp(s, t, strlen(t)), "arguments justes, sans nos bibliotheques ni nos fichiers"); if (strncmp(s, t, strlen(t))) printf("%s", s); ok(q && strstr(q, "0000000000000000"), "signaux libres"); if (q && (q = strchr(q, '\n'))) sscanf(q, "%d %d %d", &a, &b, &d);
        ok(a && b != getpid() && d != getsid(0), "detache de nous"); ok(access(ch("pirate"), F_OK) != 0, "aucun interprete"); ok(strstr(journal, "lance Bon essai") != NULL, "note au journal"); }
    ok(hl_appel(HL_LANCE, BASE, 0, 0, 0) == HL_E_PLEIN, "pas deux par seconde");
    ok(lance("Changer de session") == HL_R_ETEINDRE, "demande d'eteindre");
    { static const char *N[] = { "", " Bon essai", "Bon essai ", ".Bon", "Bon essai.", "../liste/Bon essai", "/bin/sh", "Bon;essai", "Bon\nessai", "\216t\216", "Un nom beaucoup trop long pour la regle", "Bon essai -rf %u", "Bon_essai" };
      for (i = 0; i < (int)(sizeof N / sizeof N[0]); i++) { strcpy((char *)ram, N[i]); journal[0] = 0; ok(hl_appel(HL_LANCE, BASE, 0, 0, 0) == HL_E_NOM && journal[0], N[i]); } }
    { static const char *N[] = { "bon essai", "Inconnu", "Lien", "Dossier", "Tuyau", "Ouvert" }; for (i = 0; i < 6; i++) ok(lance(N[i]) == HL_E_NOM, N[i]); }
    { static const char *N[] = { "Vide", "Absent", "Relatif", "Terminal", "Guillemet", "Casse" }; for (i = 0; i < 6; i++) ok(lance(N[i]) == HL_E_ECHEC, N[i]); }
    ok(hl_appel(HL_LANCE, 0, 0, 0, 0) == HL_E_ADRESSE && hl_appel(HL_LANCE, BASE + 4095, 0, 0, 0) != 0, "adresses"); memset(ram, 'a', sizeof ram); ok(hl_appel(HL_LANCE, BASE + 4090, 0, 0, 0) == HL_E_ADRESSE, "nom sans fin au bord");
    { unsigned g = 7; for (i = 0; i < 300000; i++) { int k; if (!(i % 1000)) journal[0] = 0; for (k = 0; k < 40; k++) { g = g * 1103515245u + 12345; ram[k] = (unsigned char)(g >> 16); } g = g * 1103515245u + 12345; hl_appel(g >> 28, g & 1 ? BASE + (g >> 8) % 5000 : g, BASE + (g >> 12) % 5000, g >> 20, 0); } }
    { DIR *d = opendir("/proc"); struct dirent *e; int z = 0; while ((e = readdir(d))) { char f[300], s[400]; FILE *h; int pp; char et; snprintf(f, sizeof f, "/proc/%s/stat", e->d_name); if ((h = fopen(f, "r"))) { if (fgets(s, sizeof s, h) && strrchr(s, ')') && sscanf(strrchr(s, ')') + 1, " %c %d", &et, &pp) == 2 && pp == getpid() && et == 'Z') z++; fclose(h); } } closedir(d); ok(!z, "aucun zombie"); }
    printf("hote_lance : %d essais, %d fautes\n", essais, fautes); return fautes != 0;
}
