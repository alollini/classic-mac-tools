/* webpconv_unix.c - enveloppe Unix (Linux, macOS) du convertisseur WebP.
 *
 * Usage : webpconv [-c] fichier_ou_dossier...
 *   -c      résumé compact (pour le droplet macOS : 15 lignes au plus)
 *   --aide  texte d'aide
 * Un dossier est parcouru au premier niveau.
 *   WebP, AVIF            -> convertis (JPG q99 4:4:4, ou PNG si transparence)
 *   JPG, GIF, PNG         -> seul le nom est corrigé
 *   TIFF, EPS             -> type et créateur seulement, nom intouché
 *                            (XPress retrouve ces images par leur chemin)
 *   autres fichiers       -> laissés tels quels
 * Sur macOS : l'AVIF passe d'abord par sips (intégré au système), et chaque
 * fichier traité reçoit le type Mac OS et le créateur Photoshop (8BIM).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#ifdef __APPLE__
#include <spawn.h>
#include <stdint.h>
extern char **environ;
/* Déclarées dans <sys/xattr.h> (absent des en-têtes fournis par zig) ;
 * présentes dans libSystem depuis Mac OS X 10.4. */
ssize_t getxattr(const char *path, const char *name, void *value, size_t size,
                 uint32_t position, int options);
int     setxattr(const char *path, const char *name, const void *value, size_t size,
                 uint32_t position, int options);
#endif
#include "cv_core.h"

#define TAILLE_MAX ((size_t)512 * 1024 * 1024)   /* conversion refusée au-delà */
#define ENTETE 512                                /* octets lus pour reconnaître le format */

static int compact = 0, n_lignes = 0;
static int n_conv = 0, n_renom = 0, n_conf = 0, n_echec = 0;

static void dire(const char *fmt, const char *a, const char *b)
{
    if (compact && ++n_lignes > 15) return;
    printf(fmt, a, b);
}

/* Lit tout le fichier (max octets au plus si max != 0). */
static int lire(const char *chemin, unsigned char **buf, size_t *len, size_t max)
{
    struct stat st;
    unsigned char *p;
    size_t lu = 0, a_lire;
    int fd = open(chemin, O_RDONLY);
    if (fd < 0) return -1;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode)) { close(fd); return -1; }
    a_lire = (size_t)st.st_size;
    if (max && a_lire > max) a_lire = max;
    if (!max && a_lire > TAILLE_MAX) { close(fd); return -1; }
    p = (unsigned char *)malloc(a_lire ? a_lire : 1);
    if (!p) { close(fd); return -1; }
    while (lu < a_lire) {
        ssize_t r = read(fd, p + lu, a_lire - lu);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) break;
        lu += (size_t)r;
    }
    close(fd);
    *buf = p; *len = lu;
    return 0;
}

static int ecrire_tout(const char *chemin, const unsigned char *p, size_t n)
{
    int fd = open(chemin, O_WRONLY | O_CREAT | O_EXCL, 0666);
    size_t ec = 0;
    if (fd < 0) return -1;
    while (ec < n) {
        ssize_t r = write(fd, p + ec, n - ec);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) { close(fd); unlink(chemin); return -1; }
        ec += (size_t)r;
    }
    if (close(fd)) { unlink(chemin); return -1; }
    return 0;
}

/* Type Mac OS + créateur Photoshop : utiles une fois le fichier copié vers
 * Tiger ou Mac OS 9 (double-clic -> Photoshop). Rien à faire sous Linux. */
static void type_createur(const char *chemin, const char *type)
{
#ifdef __APPLE__
    unsigned char fi[32];
    memset(fi, 0, sizeof fi);
    if (getxattr(chemin, "com.apple.FinderInfo", fi, sizeof fi, 0, 0) < 0)
        memset(fi, 0, sizeof fi);              /* garde les autres réglages Finder */
    memcpy(fi, type, 4);
    memcpy(fi + 4, "8BIM", 4);
    setxattr(chemin, "com.apple.FinderInfo", fi, sizeof fi, 0, 0);
#else
    (void)chemin; (void)type;
#endif
}

#ifdef __APPLE__
/* AVIF -> PNG temporaire avec /usr/bin/sips (sans passer par un shell). */
static int avif_par_sips(const char *src, const char *png)
{
    char *argv[] = { "/usr/bin/sips", "-s", "format", "png",
                     (char *)src, "--out", (char *)png, NULL };
    posix_spawn_file_actions_t fa;
    pid_t pid;
    int st = 0, r;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addopen(&fa, 1, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
    r = posix_spawn(&pid, argv[0], &fa, NULL, argv, environ);
    posix_spawn_file_actions_destroy(&fa);
    if (r) return -1;
    while (waitpid(pid, &st, 0) < 0 && errno == EINTR) ;
    return (WIFEXITED(st) && WEXITSTATUS(st) == 0) ? 0 : -1;
}
#endif

/* Même fichier ? (disques insensibles à la casse : Photo.PNG / Photo.png) */
static int meme_fichier(const char *a, const struct stat *sa)
{
    struct stat sb;
    return stat(a, &sb) == 0 && sb.st_dev == sa->st_dev && sb.st_ino == sa->st_ino;
}

/* Racine du nom : on retire l'extension seulement si elle en a l'air
 * (1 à 5 caractères, lettres/chiffres, au moins une lettre). */
static size_t racine(const char *base)
{
    const char *pt = strrchr(base, '.'), *q;
    int lettre = 0;
    size_t el;
    if (!pt || pt == base) return strlen(base);
    el = strlen(pt + 1);
    if (el < 1 || el > 5) return strlen(base);
    for (q = pt + 1; *q; q++) {
        if ((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z')) lettre = 1;
        else if (!(*q >= '0' && *q <= '9')) return strlen(base);
    }
    return lettre ? (size_t)(pt - base) : strlen(base);
}

/* Choisit le nom final (31 caractères MacRoman, jamais d'écrasement).
 * *meme = 1 si ce nom désigne déjà le fichier d'origine. 0 si trouvé. */
static int choisir_nom(const char *f, const char *prefixe, const char *base,
                       const char *ext, const struct stat *st,
                       char *dest, size_t dl, char *nom8, size_t nl, int *meme)
{
    char r8[1024];
    unsigned char mr[256], nom[32];
    size_t rl = racine(base), mrl;
    int suffixe = 1;
    if (rl >= sizeof r8) rl = sizeof r8 - 1;
    memcpy(r8, base, rl); r8[rl] = 0;
    mrl = cv_utf8_to_macroman(r8, mr, sizeof mr);
    *meme = 0;
    for (;;) {
        size_t n = cv_name31(mr, mrl, suffixe, ext, nom);
        cv_macroman_to_utf8(nom, n, nom8, nl);
        snprintf(dest, dl, "%s%s", prefixe, nom8);
        if (strcmp(dest, f) == 0 || meme_fichier(dest, st)) { *meme = 1; return 0; }
        if (access(dest, F_OK) != 0) return 0;
        if (++suffixe > 999) return -1;
    }
}

static void traiter(const char *f, int signaler_autres)
{
    unsigned char *buf = NULL, *sortie = NULL, *relu = NULL;
    size_t len = 0, slen = 0, rlen = 0;
    char prefixe[4096], dest[4096 + 128], tmp[4096 + 64], nom8[128];
    const char *base, *ext, *tmac;
    size_t pl;
    struct stat st;
    struct timeval tv[2];
    cv_image img;
    int type, meme = 0;

    memset(&img, 0, sizeof img);
    if (stat(f, &st) || !S_ISREG(st.st_mode)) return;
    base = strrchr(f, '/');
    base = base ? base + 1 : f;
    pl = (size_t)(base - f);
    if (pl >= sizeof prefixe) return;
    memcpy(prefixe, f, pl); prefixe[pl] = 0;

    /* téléchargement en cours (Firefox) : on n'y touche pas */
    snprintf(tmp, sizeof tmp, "%s.part", f);
    if (access(tmp, F_OK) == 0) return;

    /* on ne lit d'abord que l'en-tête : suffit pour les formats acceptés */
    if (lire(f, &buf, &len, ENTETE)) { dire("Illisible : %s%s\n", base, ""); n_echec++; return; }
    type = cv_detect(buf, len);
    free(buf); buf = NULL;

    /* --- TIFF, EPS : liés par leur chemin dans XPress, le nom ne change pas */
    if ((type == CV_TIFF || type == CV_EPS) && cv_format_accepte(type, &ext, &tmac)) {
        type_createur(f, tmac);
        n_conf++;
        return;
    }

    /* --- Formats acceptés : seul le nom (et le type/créateur) change ----- */
    if (cv_format_accepte(type, &ext, &tmac)) {
        if (choisir_nom(f, prefixe, base, ext, &st, dest, sizeof dest, nom8, sizeof nom8, &meme)) {
            dire("Nom impossible à corriger : %s%s\n", base, ""); n_echec++; return;
        }
        if (strcmp(dest, f) != 0) {             /* y compris simple changement de casse */
            if (rename(f, dest)) { dire("Renommage impossible : %s%s\n", base, ""); n_echec++; return; }
            dire("renommé : %s -> %s\n", base, nom8);
            n_renom++;
        } else {
            n_conf++;
        }
        type_createur(dest, tmac);
        return;
    }

    if (type != CV_WEBP && type != CV_AVIF) {
        if (signaler_autres) dire("Ignoré (format non reconnu) : %s%s\n", base, "");
        return;
    }

    /* --- WebP, AVIF : conversion -------------------------------------- */
    if (type == CV_AVIF) {
#ifdef __APPLE__
        snprintf(tmp, sizeof tmp, "%s.webpconv-%ld-avif.png", prefixe, (long)getpid());
        if (avif_par_sips(f, tmp) || lire(tmp, &buf, &len, 0)) {
            unlink(tmp);
            dire("AVIF illisible sur ce Mac (macOS 13 minimum), laissé en place : %s%s\n", base, "");
            n_echec++; return;
        }
        unlink(tmp);
        if (cv_decode(buf, len, CV_PNG, &img)) goto illisible;
#else
        dire("AVIF non pris en charge ici, laissé en place : %s%s\n", base, "");
        n_echec++; return;
#endif
    } else {
        if (lire(f, &buf, &len, 0) || cv_decode(buf, len, CV_WEBP, &img)) goto illisible;
    }
    free(buf); buf = NULL;

    if (cv_encode(&img, img.alpha, &sortie, &slen)) goto echec;
    ext  = img.alpha ? "png"  : "jpg";
    tmac = img.alpha ? "PNGf" : "JPEG";
    if (choisir_nom(f, prefixe, base, ext, &st, dest, sizeof dest, nom8, sizeof nom8, &meme))
        goto echec;

    /* écriture dans un fichier caché, relecture complète, puis mise en place */
    snprintf(tmp, sizeof tmp, "%s.webpconv-%ld.tmp", prefixe, (long)getpid());
    unlink(tmp);
    if (ecrire_tout(tmp, sortie, slen)) goto echec;
    if (lire(tmp, &relu, &rlen, 0) || rlen != slen || cv_verify(relu, rlen, img.w, img.h)) {
        unlink(tmp); goto echec;
    }
    tv[0].tv_sec = st.st_atime; tv[0].tv_usec = 0;
    tv[1].tv_sec = st.st_mtime; tv[1].tv_usec = 0;
    utimes(tmp, tv);                                   /* garde la date d'origine */
    type_createur(tmp, tmac);
    if (rename(tmp, dest)) { unlink(tmp); goto echec; }
    if (!meme) unlink(f);               /* original effacé : la copie est vérifiée */
    dire(type == CV_AVIF ? "avif -> %s : %s\n" : "webp -> %s : %s\n", ext, nom8);
    n_conv++;
    goto fin;

illisible:
    dire("Illisible, laissé en place : %s%s\n", base, "");
    n_echec++;
    goto fin;
echec:
    dire("Échec de conversion, original conservé : %s%s\n", base, "");
    n_echec++;
fin:
    free(buf); free(sortie); free(relu); cv_free(&img);
}

static void dossier(const char *d)
{
    DIR *dp = opendir(d);
    struct dirent *e;
    char chemin[4096];
    if (!dp) return;
    while ((e = readdir(dp)) != NULL) {
        size_t l = strlen(e->d_name);
        if (e->d_name[0] == '.') continue;
        if (l > 5 && !strcmp(e->d_name + l - 5, ".part")) continue;
        if (l > 11 && !strcmp(e->d_name + l - 11, ".crdownload")) continue;
        snprintf(chemin, sizeof chemin, "%s/%s", d, e->d_name);
        traiter(chemin, 0);
    }
    closedir(dp);
}

static void resume(void)
{
    char ligne[256];
    size_t o = 0;
    if (n_conv)  o += (size_t)snprintf(ligne + o, sizeof ligne - o, "%d converti(s), ", n_conv);
    if (n_renom) o += (size_t)snprintf(ligne + o, sizeof ligne - o, "%d renommé(s), ", n_renom);
    if (n_conf)  o += (size_t)snprintf(ligne + o, sizeof ligne - o, "%d déjà conforme(s), ", n_conf);
    if (n_echec) o += (size_t)snprintf(ligne + o, sizeof ligne - o, "%d échec(s), ", n_echec);
    if (o == 0) { printf("Aucune image reconnue.\n"); return; }
    ligne[o - 2] = '.'; ligne[o - 1] = 0;
    printf("%s\n", ligne);
}

int main(int argc, char **argv)
{
    int i;
    struct stat st;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--aide")) {
            printf("Déposez sur cette icône des images, ou un dossier.\n\n"
                   "WebP, AVIF : convertis (JPG qualité 99, ou PNG s'il y a de la transparence), "
                   "original effacé après vérification.\n"
                   "JPG, GIF, PNG : seul le nom est corrigé.\n"
                   "TIFF, EPS : nom jamais changé (liens de XPress).\n\n"
                   "Noms de 31 caractères au plus, compatibles Mac OS 9. "
                   "Type et créateur Photoshop (8BIM).");
            return 0;
        }
        if (!strcmp(argv[i], "-c")) { compact = 1; continue; }
        if (stat(argv[i], &st)) continue;
        if (S_ISDIR(st.st_mode)) dossier(argv[i]);
        else traiter(argv[i], 1);
    }
    if (compact && n_lignes > 15) printf("... et %d autre(s) ligne(s)\n", n_lignes - 15);
    resume();
    return n_echec ? 1 : 0;
}
