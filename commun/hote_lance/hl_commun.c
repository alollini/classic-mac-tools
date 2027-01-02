/* hl_commun.c - le contrat 'SSSl' (contrat.h), côté hôte : Linux, et tout système POSIX.
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2027 alollini (Espace Lollini), avec Claude.
 *
 * On se méfie du Mac : il ne donne qu'un nom, et ce nom ne sert qu'à choisir dans une liste
 * qu'il ne peut pas écrire. Tout ce qui décide de ce qui est lancé vient de l'hôte.
 * Windows : pas de porte pour l'instant (pas de .desktop là-bas). */
#include "hote_lance.h"

#ifdef _WIN32
int hl_brancher(const HlMac *m, const char *l, const char *const *p, int n) { (void)m; (void)l; (void)p; (void)n; return 0; }
int32_t hl_appel(uint32_t op, uint32_t a, uint32_t b, uint32_t c, uint32_t d) { (void)op; (void)a; (void)b; (void)c; (void)d; return HL_E_INCONNU; }
#else

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define FICHE_MAX 65536                      /* un .desktop traduit en 90 langues en fait 20 000 */
#define EXEC_MAX  4096
#define ARGS_MAX  64
extern char **environ;

static HlMac mac;
static char  liste[PATH_MAX];                /* vide : pas de porte */
static int   deja; static struct timespec dernier;

static void dire(const char *f, const char *a, const char *b)
{
    char t[PATH_MAX + 300];
    if (!mac.journal) return;
    snprintf(t, sizeof t, f, a, b);
    mac.journal(mac.ctx, t);
}

/* À root ou à nous, et personne d'autre ne peut le changer */
static int sur(const struct stat *s) { return (s->st_uid == 0 || s->st_uid == geteuid()) && !(s->st_mode & (S_IWGRP | S_IWOTH)); }

/* Chaque dossier au-dessus aussi : qui peut renommer un parent choisit la liste. (/tmp, à tous mais « collant » : admis.) */
static int chemin_sur(const char *c)
{
    char t[PATH_MAX]; struct stat s; size_t n;
    snprintf(t, sizeof t, "%s", c);
    for (;;) {
        if (stat(*t ? t : "/", &s) || !(sur(&s) || (strcmp(t, c) && s.st_uid == 0 && (s.st_mode & S_ISVTX)))) return 0;
        for (n = strlen(t); n && t[n - 1] != '/'; n--) ;
        if (!n) return 1;
        t[n - 1] = 0;
    }
}

static int dedans(const char *a, const char *b)      /* a est b, ou dans b */
{
    size_t n = strlen(b);
    if (n == 1) return 1;                            /* « / » partagé : tout y est */
    return !strncmp(a, b, n) && (!a[n] || a[n] == '/');
}

int hl_brancher(const HlMac *m, const char *l, const char *const *partages, int n)
{
    char p[PATH_MAX]; struct stat s; int i;
    mac = *m; liste[0] = 0; deja = 0;
    if (!l || !*l || !realpath(l, liste) || stat(liste, &s) || !S_ISDIR(s.st_mode)) { liste[0] = 0; return 0; }
    if (!chemin_sur(liste)) { dire("hote_lance : pas de porte, d'autres peuvent changer %s%s", liste, ""); liste[0] = 0; return 0; }
    for (i = 0; i < n; i++) {
        if (!partages[i] || !*partages[i] || !realpath(partages[i], p)) continue;
        if (dedans(liste, p) || dedans(p, liste)) { dire("hote_lance : pas de porte, le Mac voit %s par son dossier %s", liste, p); liste[0] = 0; return 0; }
    }
    dire("hote_lance : la liste est %s%s", liste, "");
    return 1;
}

static int nom_juste(const char *s)                  /* la règle 1 */
{
    size_t i, n = strlen(s);
    if (!n || n > HL_NOM_MAX || s[0] == ' ' || s[0] == '.' || s[n - 1] == ' ' || s[n - 1] == '.') return 0;
    for (i = 0; i < n; i++)
        if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= 'A' && s[i] <= 'Z') || (s[i] >= '0' && s[i] <= '9') || s[i] == ' ' || s[i] == '.' || s[i] == '-')) return 0;
    return 1;
}

/* Le texte d'un .desktop, à libérer ; NULL : absent, lien, trop gros, ou à d'autres. Ouvert d'abord,
 * vérifié ensuite sur ce qui est ouvert : rien ne peut changer entre les deux. */
static char *fiche(const char *nom)
{
    char f[HL_NOM_MAX + 12], *t = NULL; struct stat s; ssize_t k; size_t n = 0;
    int d = open(liste, O_RDONLY | O_DIRECTORY | O_CLOEXEC), h;
    if (d < 0) return NULL;
    snprintf(f, sizeof f, "%s.desktop", nom);
    h = openat(d, f, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (h >= 0 && !fstat(h, &s) && S_ISREG(s.st_mode) && sur(&s) && s.st_size > 0 && s.st_size < FICHE_MAX && (t = malloc((size_t)s.st_size + 1))) {
        while (n < (size_t)s.st_size && (k = read(h, t + n, (size_t)s.st_size - n)) > 0) n += (size_t)k;
        t[n] = 0;
    }
    if (h >= 0) close(h);
    close(d);
    return t;
}

/* La valeur d'une ligne « cle=... » du groupe [Desktop Entry], recopiée ; 0 : absente */
static int valeur(const char *t, const char *cle, char *o, size_t cap)
{
    size_t n = strlen(cle), l; int ici = 0;
    for (; *t; t += l + (t[l] == '\n')) {
        l = strcspn(t, "\n");
        if (*t == '[') ici = !strncmp(t, "[Desktop Entry]", 15);
        else if (ici && l > n && !strncmp(t, cle, n)) {
            const char *v = t + n; size_t m;
            while (*v == ' ' || *v == '\t') v++;
            if (*v++ != '=') continue;
            while (*v == ' ' || *v == '\t') v++;
            m = (size_t)(t + l - v);
            while (m && (v[m - 1] == ' ' || v[m - 1] == '\r')) m--;
            if (m >= cap) return 0;
            memcpy(o, v, m); o[m] = 0;
            return 1;
        }
    }
    return 0;
}

/* Exec= -> arguments, sur place, d'après la norme de freedesktop.org : guillemets, \ devant " ` $ \, et
 * les codes %f %u... ôtés. Aucun interprète : un « ; » ou un « $( » n'est qu'une lettre. -1 : mal écrit */
static int decouper(char *e, char **v)
{
    char brut[EXEC_MAX], *s = brut, *d = e, *o; int n = 0, g, plein;
    for (o = e; *o; o++) {                           /* d'abord l'écriture des valeurs : \s \\ ... */
        if (*o == '\\' && o[1]) {
            static const char CE[] = "s n\nt\tr\r\\\\";          /* la lettre, puis ce qu'elle vaut */
            int k = 0;
            for (o++; CE[k] && CE[k] != *o; k += 2) ;
            if (CE[k]) *s++ = CE[k + 1]; else { *s++ = '\\'; *s++ = *o; }
        }
        else *s++ = *o;
    }
    *s = 0;
    for (s = brut; ; ) {
        while (*s == ' ' || *s == '\t') s++;
        if (!*s) break;
        if (n == ARGS_MAX) return -1;
        for (v[n] = d, plein = 0, g = 0; *s && (g || (*s != ' ' && *s != '\t')); s++) {
            if (*s == '"') { g = !g; plein = 1; }
            else if (g && *s == '\\' && s[1] && strchr("\"`$\\", s[1])) { *d++ = *++s; plein = 1; }
            else if (*s == '%' && s[1] == '%') { *d++ = '%'; s++; plein = 1; }
            else if (*s == '%') { if (s[1] && s[1] != ' ') s++; }
            else { *d++ = *s; plein = 1; }
        }
        if (g) return -1;
        if (!plein) { d = v[n]; continue; }          /* il n'y avait que « %u » */
        if (*s) s++;
        *d++ = 0; n++;
    }
    v[n] = NULL;
    return n;
}

static int trouver(const char *prog, char *o, size_t cap)        /* le programme, par PATH : avant fork, qui n'aime que peu d'appels */
{
    const char *p = getenv("PATH"); struct stat s;
    if (strchr(prog, '/')) return prog[0] == '/' && (size_t)snprintf(o, cap, "%s", prog) < cap && !access(o, X_OK);
    if (!p || !*p) p = "/usr/local/bin:/usr/bin:/bin";
    while (*p) {
        size_t l = strcspn(p, ":");
        if (l && *p == '/' && (size_t)snprintf(o, cap, "%.*s/%s", (int)l, p, prog) < cap && !access(o, X_OK) && !stat(o, &s) && S_ISREG(s.st_mode)) return 1;
        p += l; if (*p) p++;
    }
    return 0;
}

/* Détaché de nous : un petit-fils, adopté par le système, donc jamais un zombie ; sa session, ni nos
 * fichiers, ni nos signaux, ni nos bibliothèques (conseils de SSS). 0, ou l'erreur de exec. */
static int lancer(const char *prog, char **v)
{
    char **env; int k, n, t[2], e = 0, zero; pid_t p; long maxi = sysconf(_SC_OPEN_MAX); const char *maison = getenv("HOME");
    sigset_t aucun;
    for (n = 0; environ[n]; n++) ;
    if (!(env = malloc((size_t)(n + 1) * sizeof *env))) return ENOMEM;
    for (k = n = 0; environ[k]; k++) if (strncmp(environ[k], "LD_LIBRARY_PATH=", 16) && strncmp(environ[k], "LD_PRELOAD=", 11)) env[n++] = environ[k];
    env[n] = NULL;
    if (maxi < 0 || maxi > 65536) maxi = 65536;
    if (pipe(t)) { free(env); return errno; }
    fcntl(t[0], F_SETFD, FD_CLOEXEC); fcntl(t[1], F_SETFD, FD_CLOEXEC);      /* un exec réussi le ferme : rien à lire */
    p = fork();
    if (!p) {
        if (setsid() < 0 || (p = fork()) < 0) { e = errno; if (write(t[1], &e, sizeof e) < 0) _exit(1); _exit(1); }
        if (p) _exit(0);
        for (k = 1; k < NSIG; k++) if (k != SIGKILL && k != SIGSTOP) signal(k, SIG_DFL);
        sigemptyset(&aucun); sigprocmask(SIG_SETMASK, &aucun, NULL);
        if ((zero = open("/dev/null", O_RDWR)) >= 0) { dup2(zero, 0); dup2(zero, 1); dup2(zero, 2); }
        for (k = 3; k < maxi; k++) if (k != t[1]) close(k);
        if (!maison || chdir(maison)) { if (chdir("/")) _exit(1); }
        execve(prog, v, env);
        e = errno; if (write(t[1], &e, sizeof e) < 0) _exit(1);
        _exit(127);
    }
    if (p < 0) e = errno;
    close(t[1]);
    if (p > 0) {
        while (waitpid(p, NULL, 0) < 0 && errno == EINTR) ;      /* le fils, parti aussitôt */
        while ((k = (int)read(t[0], &e, sizeof e)) < 0 && errno == EINTR) ;
        if (k != (int)sizeof e) e = 0;
    }
    close(t[0]); free(env);
    return e;
}

/* --- Les noms ------------------------------------------------------------------------ */

static int par_nom(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }
static int noms(char n[HL_LISTE_MAX][HL_NOM_MAX + 1])
{
    DIR *d = opendir(liste); struct dirent *e; int k = 0;
    if (!d) return 0;
    while (k < HL_LISTE_MAX && (e = readdir(d))) {
        size_t l = strlen(e->d_name); char *t;
        if (l < 9 || l - 8 > HL_NOM_MAX || strcmp(e->d_name + l - 8, ".desktop")) continue;
        memcpy(n[k], e->d_name, l - 8); n[k][l - 8] = 0;
        if (nom_juste(n[k]) && (t = fiche(n[k]))) { free(t); k++; }
    }
    closedir(d);
    qsort(n, (size_t)k, sizeof n[0], par_nom);
    return k;
}

static int lire_nom(uint32_t a, char *o)             /* chaîne C du Mac, 32 octets au plus ; -1 : hors de sa mémoire */
{
    int i;
    for (i = 0; i <= HL_NOM_MAX; i++) {
        uint32_t n = 1; unsigned char *p = a > 0xFFFFFFFFu - (uint32_t)i ? NULL : mac.adresse(mac.ctx, a + (uint32_t)i, &n, 0);
        if (!p || !n) return -1;
        if (!(o[i] = (char)*p)) return i;
    }
    o[i] = 0;                                        /* trop long : la règle 1 le refusera */
    return i;
}

static int32_t demande(uint32_t a)
{
    char nom[HL_NOM_MAX + 2], vu[4 * HL_NOM_MAX + 8], exec[EXEC_MAX], prog[PATH_MAX], x[32], *t, *v[ARGS_MAX + 1], *q = vu;
    struct timespec m; int i, e, eteindre;
    if (lire_nom(a, nom) < 0) { dire("hote_lance : refus, adresse hors du Mac%s%s", "", ""); return HL_E_ADRESSE; }
    for (i = 0; nom[i]; i++) q += sprintf(q, nom[i] >= ' ' && nom[i] < 127 ? "%c" : "<%02X>", (unsigned char)nom[i]);
    *q = 0;
    if (!nom_juste(nom)) { dire("hote_lance : refus, nom hors de la regle : %s%s", vu, ""); return HL_E_NOM; }
    clock_gettime(CLOCK_MONOTONIC, &m);
    if (deja && (m.tv_sec - dernier.tv_sec) * 1000 + (m.tv_nsec - dernier.tv_nsec) / 1000000 < 1000) { dire("hote_lance : refus, moins d'une seconde apres l'autre : %s%s", vu, ""); return HL_E_PLEIN; }
    if (!(t = fiche(nom))) { dire("hote_lance : refus, pas dans la liste (ou pas sur) : %s%s", vu, ""); return HL_E_NOM; }
    deja = 1; dernier = m;
    eteindre = valeur(t, "X-HoteLance-Mac", x, sizeof x) && !strcmp(x, "eteindre");
    i = valeur(t, "Terminal", x, sizeof x) && !strcmp(x, "true") ? -1 : valeur(t, "Exec", exec, sizeof exec) ? decouper(exec, v) : 0;
    free(t);
    if (i <= 0) { dire("hote_lance : %s : Exec= absent ou mal ecrit, ou Terminal=true%s", vu, ""); return HL_E_ECHEC; }
    if (!trouver(v[0], prog, sizeof prog)) { dire("hote_lance : %s : programme introuvable : %s", vu, v[0]); return HL_E_ECHEC; }
    if ((e = lancer(prog, v))) { dire("hote_lance : %s : %s", vu, strerror(e)); return HL_E_ECHEC; }
    dire("hote_lance : lance %s : %s", vu, prog);
    return eteindre ? HL_R_ETEINDRE : 0;
}

int32_t hl_appel(uint32_t op, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    char n[HL_LISTE_MAX][HL_NOM_MAX + 1]; int k; uint32_t i, l;
    (void)d;
    if (!liste[0]) return HL_E_INCONNU;
    switch (op) {
    case HL_VERSION: return HL_INTERFACE;
    case HL_NOMBRE:  return noms(n);
    case HL_NOM:
        k = noms(n);
        if (a >= (uint32_t)k) return HL_E_NOM;
        l = (uint32_t)strlen(n[a]);
        if (c < l + 1) return HL_E_ADRESSE;
        for (i = 0; i <= l; i++) {                   /* d'abord toute la place, puis les octets */
            uint32_t u = 1;
            if (b > 0xFFFFFFFFu - i || !mac.adresse(mac.ctx, b + i, &u, 1) || !u) return HL_E_ADRESSE;
        }
        for (i = 0; i <= l; i++) { uint32_t u = 1; *mac.adresse(mac.ctx, b + i, &u, 1) = (unsigned char)n[a][i]; }
        return (int32_t)l;
    case HL_LANCE:   return demande(a);
    }
    return HL_E_INCONNU;
}
#endif
