/* iconizer.c - droplet « Iconizer » pour Mac OS 9.0.4 à 9.2.2, SheepShaver
 * et Classic sous Tiger (PowerPC, InterfaceLib). Suite de « Convertir WebP »
 * 1.3 pour PowerPC. d1 : toute la hiérarchie déposée est parcourue, avec
 * comptage, confirmation et barre d'avancement. d2 : icône personnalisée
 * 32 x 32 sur les JPG, PNG, GIF et les WebP convertis (variante A2, B1, C3
 * des essais : voir « Iconizer - recherche, essais, architecture.txt »).
 * d3 : JPEG justes sous SheepShaver (fusions AltiVec, voir cv_altivec.c),
 * encodeur contrôlé au démarrage, copie comparée à l'original avant que
 * le WebP soit effacé. d4 : JPEG progressifs lus en entier (stb_image
 * corrigé : certains étaient dits « illisibles », d'autres faussés en bas).
 * d5 : JPG et PNG gardent leur image et notre icône, rien d'autre (fourche
 * de ressources remplacée en entier, même si une icône y était déjà) ; GIF :
 * fourche gardée, icône ajoutée. d6 : image incomplète (téléchargement
 * coupé) dite comme telle, même si elle porte déjà une icône (avant : « déjà
 * conforme ») ; son icône montre la partie manquante en rouge pur.
 * d7 : un JPEG d'au moins 1024 px sur son grand côté est lu au 1/8 (la
 * moyenne de chaque bloc 8 x 8, sans le détail) : 64 fois moins de mémoire,
 * 2 à 3 fois plus vite (JPEG progressif : 9 à 18 fois), icône aussi juste
 * (mesuré : écart à une réduction idéale pas plus grand qu'en lecture
 * entière). Les très grands JPEG, refusés faute de mémoire, ont leur icône.
 * d8 : volume verrouillé (disque, image disque, CD-ROM) vu avant de
 * commencer : rien n'y est tenté, et c'est dit tout de suite (alerte et
 * rapport) ; partage où l'on ne peut rien changer : vu au premier fichier
 * de chaque dossier, les suivants laissés. Avant : chaque fichier tenté en
 * vain, sans rien dire (un type refusé passait en silence).
 * d9 : EPS. Au premier EPS dont l'aperçu se lit, une question (Non par
 * défaut) : Oui, et les EPS du dépôt reçoivent une icône 32 x 32 en millions
 * de couleurs faite d'après leur aperçu (PICT 256 de Photoshop : palette ou
 * JPEG ; TIFF d'un EPS DOS) ; l'aperçu, les autres ressources, le
 * PostScript, le nom et les dates restent tels quels. Non : comme avant.
 *
 * Mêmes règles que les versions macOS et Linux (voir cv_core.h) :
 *   WebP -> JPG qualité 99 4:4:4, ou PNG s'il y a de la transparence,
 *           original effacé après relecture de la copie (CRC de tout le
 *           fichier, plus décodage complet si la mémoire le permet) ;
 *   JPG, GIF, PNG -> nom corrigé (31 caractères au plus), icône ; un fichier
 *           illisible est signalé et laissé tel quel ; un fichier coupé
 *           (d6) : signalé, icône avec la partie manquante en rouge, ses
 *           données jamais réécrites ;
 *   TIFF, EPS -> type et créateur seulement (liés par leur chemin dans XPress) ;
 *   type et créateur Photoshop (8BIM).
 * L'AVIF n'est pas lu ici (décodeur trop lourd pour ces machines).
 *
 * Fonctionnement : le Finder envoie la liste des fichiers déposés
 * (Apple Event « odoc ») ; on la mémorise, on la traite dans la boucle
 * principale en rendant la main au système entre deux fichiers, puis on
 * affiche un résumé et on quitte.
 *
 * Mémoire (version 1.2) : image fixe décodée directement dans un seul
 * tampon (3 octets/pixel si opaque), JPG écrit sur le disque au fur et à
 * mesure, gros blocs pris dans la mémoire libre du Mac (cv_mem_mac.c).
 * Photo de 12 millions de pixels : 40 Mo au lieu de 142 Mo.
 */
#include <Quickdraw.h>
#include <Fonts.h>
#include <Windows.h>
#include <Menus.h>
#include <TextEdit.h>
#include <Dialogs.h>
#include <Events.h>
#include <AppleEvents.h>
#include <Files.h>
#include <Memory.h>
#include <ToolUtils.h>
#include <OSUtils.h>
#include <string.h>
#include <stdlib.h>
#include "cv_core.h"
#include "cv_jpeg.h"
#include "cv_mem_mac.h"
#include "cv_icone.h"
#include "cv_icone_mac.h"
#include "cv_apercu.h"
#include <Gestalt.h>
#include <Folders.h>
#include <Controls.h>
#include <ControlDefinitions.h>
#include <Appearance.h>
#include <DateTimeUtils.h>

#define LIMITE_FICHIER 0x40000000L           /* 1 Go : au-delà, refusé */
#define TAMPON (64L * 1024)                  /* écriture et relecture par morceaux */
#define ENTETE 512                           /* octets lus pour reconnaître le format */
#define ALERTE 128
#define CREATEUR 0x3842494DUL                /* '8BIM' : Photoshop */

static Boolean quitter = false, a_traiter = false;
static FSSpec *liste = NULL;
static long n_liste = 0;
static int n_conv = 0, n_renom = 0, n_conf = 0, n_echec = 0, n_type = 0, n_icone = 0, n_nettoye = 0, n_incomplet = 0;
static int n_sans_apercu = 0;                    /* d9 : EPS sans aperçu (pas d'icône possible) */
static int eps_reponse = 0;                      /* d9 : 0 pas encore demandé, 1 non, 2 oui (pour tout le dépôt) */
static int n_laisse = 0;                  /* d8 : fichiers laissés, volume ou dossier en lecture seule */
static long n_autres = 0;
static unsigned char echecs[256];            /* noms à revoir (échecs, sans icône), MacRoman */
static size_t echecs_len = 0;
static unsigned char vide[1] = { 0 };

static OSType ostype(const char *s)
{
    return ((OSType)(unsigned char)s[0] << 24) | ((OSType)(unsigned char)s[1] << 16) |
           ((OSType)(unsigned char)s[2] << 8)  |  (OSType)(unsigned char)s[3];
}

/* Texte UTF-8 du source -> chaîne Pascal MacRoman */
static void pstr(const char *utf8, unsigned char *p)
{
    p[0] = (unsigned char)cv_utf8_to_macroman(utf8, p + 1, 255);
}

/* d8 : ajouter au texte Pascal p, du UTF-8 (u8) ou du MacRoman (mr, n) */
static void pplus(unsigned char *p, const char *u8, const unsigned char *mr, size_t n)
{
    unsigned char t[256];
    if (u8) { n = cv_utf8_to_macroman(u8, t, sizeof t); mr = t; }
    if (n > (size_t)(255 - p[0])) n = (size_t)(255 - p[0]);
    memcpy(p + 1 + p[0], mr, n);
    p[0] = (unsigned char)(p[0] + n);
}

static void ajouter(const unsigned char *s, size_t n)
{
    if (echecs_len + n > 180) n = echecs_len < 180 ? 180 - echecs_len : 0;   /* place pour la fin */
    memcpy(echecs + echecs_len, s, n);
    echecs_len += n;
}

static void rapport(const FSSpec *fs, const char *quoi, const unsigned char *ancien);

/* Note un nom à revoir ; raison (UTF-8) facultative, entre parenthèses. */
static void noter(FSSpec *fs, const char *raison)
{
    char q[80] = "à revoir";
    if (raison) { strcat(q, " ("); strncat(q, raison, 60); strcat(q, ")"); }
    rapport(fs, q, NULL);
    if (echecs_len >= 180) return;
    if (echecs_len) ajouter((const unsigned char *)", ", 2);
    ajouter(fs->name + 1, fs->name[0]);
    if (raison) {
        unsigned char r[64];
        size_t n = cv_utf8_to_macroman(raison, r, sizeof r);
        ajouter((const unsigned char *)" (", 2);
        ajouter(r, n);
        ajouter((const unsigned char *)")", 1);
    }
}

static void echec(FSSpec *fs, const char *raison)
{
    n_echec++;
    noter(fs, raison);
}

/* « mémoire : il faut 145 Mo » (Ko arrondis au Mo supérieur), sans sprintf */
static void echec_memoire(FSSpec *fs, unsigned long ko)
{
    char r[40] = "mémoire : il faut ", c[12];
    unsigned long mo = (ko + 1023) / 1024;
    size_t o = strlen(r);
    int t = 0;
    do { c[t++] = (char)('0' + mo % 10); mo /= 10; } while (mo && t < 11);
    while (t) r[o++] = c[--t];
    strcpy(r + o, " Mo");
    echec(fs, r);
}

static void alerte(const unsigned char *ligne1, const unsigned char *ligne2)
{
    ParamText(ligne1, ligne2, vide, vide);
    InitCursor();
    NoteAlert(ALERTE, NULL);
}

/* ------------------------------------------------------------------------ */
/* Fichiers                                                                 */

/* Lit le fichier (ou ses max premiers octets). *len reçoit la taille même
 * si la mémoire manque, pour le dire à l'utilisateur. Bloc à rendre par
 * cv_mem_free. */
static OSErr lire(FSSpec *fs, unsigned char **buf, long *len, long max)
{
    short ref;
    long eof = 0, n;
    unsigned char *p;
    OSErr e = FSpOpenDF(fs, fsRdPerm, &ref);
    if (e) return e;
    GetEOF(ref, &eof);
    if (max && eof > max) eof = max;
    *len = eof;
    if (!max && eof > LIMITE_FICHIER) { FSClose(ref); return fileBoundsErr; }
    p = (unsigned char *)cv_mem_malloc(eof ? (size_t)eof : 1);
    if (!p) { FSClose(ref); return memFullErr; }
    n = eof;
    e = FSRead(ref, &n, p);
    FSClose(ref);
    if (e && e != eofErr) { cv_mem_free(p); return e; }
    *buf = p; *len = n;
    return noErr;
}

/* Sortie de l'encodeur vers un fichier, par morceaux de 64 Ko */
typedef struct { cv_sortie s; short ref; unsigned char *t; long n; OSErr e; } sortie_fichier;

static OSErr vider(sortie_fichier *o)
{
    long c = o->n;
    if (!o->n || o->e) return o->e;
    o->e = FSWrite(o->ref, &c, o->t);
    if (!o->e && c != o->n) o->e = ioErr;
    o->n = 0;
    return o->e;
}

static int vers_fichier(cv_sortie *s, const unsigned char *p, size_t n)
{
    sortie_fichier *o = (sortie_fichier *)s;
    while (n) {
        long k = TAMPON - o->n;
        if ((size_t)k > n) k = (long)n;
        memcpy(o->t + o->n, p, (size_t)k);
        o->n += k; p += k; n -= (size_t)k;
        if (o->n == TAMPON && vider(o)) return -1;
    }
    return 0;
}

/* Crée fs et y écrit l'image encodée ; rend le CRC et la longueur pour la
 * relecture. 0, CV_MEMOIRE ou une erreur disque (OSErr, négative). */
static int ecrire_image(FSSpec *fs, const cv_image *img, int png,
                        unsigned long *crc, unsigned long *total)
{
    sortie_fichier o;
    int r;
    OSErr e;
    memset(&o, 0, sizeof o);
    o.t = (unsigned char *)cv_mem_malloc(TAMPON);
    if (!o.t) return CV_MEMOIRE;
    e = FSpCreate(fs, CREATEUR, ostype(png ? "PNGf" : "JPEG"), smSystemScript);
    if (e) { cv_mem_free(o.t); return e; }
    e = FSpOpenDF(fs, fsRdWrPerm, &o.ref);
    if (e) { FSpDelete(fs); cv_mem_free(o.t); return e; }
    o.s.ecrire = vers_fichier;
    r = cv_encode_vers(img, png, &o.s);
    if (!r && vider(&o)) r = CV_ERREUR;
    if (!r && SetEOF(o.ref, (long)o.s.total)) r = CV_ERREUR;
    FSClose(o.ref);
    cv_mem_free(o.t);
    if (r) {
        FSpDelete(fs);
        if (r == CV_MEMOIRE) return CV_MEMOIRE;
        return o.e ? o.e : ioErr;
    }
    FlushVol(NULL, fs->vRefNum);
    *crc = o.s.crc; *total = o.s.total;
    return 0;
}

/* Relit tout le fichier par morceaux : CRC et longueur */
static OSErr relire_crc(FSSpec *fs, unsigned long *crc, unsigned long *total)
{
    short ref;
    long n;
    OSErr e;
    unsigned char *t = (unsigned char *)cv_mem_malloc(TAMPON);
    if (!t) return memFullErr;
    *crc = CV_CRC_DEPART; *total = 0;
    e = FSpOpenDF(fs, fsRdPerm, &ref);
    if (e) { cv_mem_free(t); return e; }
    do {
        n = TAMPON;
        e = FSRead(ref, &n, t);
        if (n > 0) { *crc = cv_crc32(*crc, t, (size_t)n); *total += (unsigned long)n; }
    } while (e == noErr);
    FSClose(ref);
    cv_mem_free(t);
    return e == eofErr ? noErr : e;
}

/* Dates de l'original (modification, et création dans *creation),
 * reposées sur la copie convertie */
static unsigned long date_creation;
static unsigned long date_modif(FSSpec *fs)
{
    CInfoPBRec pb;
    Str63 nom;
    memcpy(nom, fs->name, fs->name[0] + 1);
    memset(&pb, 0, sizeof pb);
    pb.hFileInfo.ioNamePtr = nom;
    pb.hFileInfo.ioVRefNum = fs->vRefNum;
    pb.hFileInfo.ioDirID = fs->parID;
    if (PBGetCatInfoSync(&pb)) return 0;
    date_creation = pb.hFileInfo.ioFlCrDat;
    return pb.hFileInfo.ioFlMdDat;
}

static void poser_date(FSSpec *fs, unsigned long d)
{
    CInfoPBRec pb;
    Str63 nom;
    if (!d) return;
    memcpy(nom, fs->name, fs->name[0] + 1);
    memset(&pb, 0, sizeof pb);
    pb.hFileInfo.ioNamePtr = nom;
    pb.hFileInfo.ioVRefNum = fs->vRefNum;
    pb.hFileInfo.ioDirID = fs->parID;
    if (PBGetCatInfoSync(&pb)) return;
    pb.hFileInfo.ioDirID = fs->parID;        /* écrasé par la lecture */
    pb.hFileInfo.ioFlMdDat = d;
    if (date_creation) pb.hFileInfo.ioFlCrDat = date_creation;
    PBSetCatInfoSync(&pb);
}

/* Nom temporaire libre dans le même dossier : « webpconv-tmp01 »... */
static OSErr nom_temp(FSSpec *fs, FSSpec *tmp)
{
    int i;
    for (i = 1; i < 100; i++) {
        Str63 n;
        OSErr e;
        memcpy(n + 1, "webpconv-tmp", 12);
        n[13] = (unsigned char)('0' + i / 10);
        n[14] = (unsigned char)('0' + i % 10);
        n[0] = 14;
        e = FSMakeFSSpec(fs->vRefNum, fs->parID, n, tmp);
        if (e == fnfErr) return noErr;
        if (e) return e;
    }
    return dupFNErr;
}

/* ------------------------------------------------------------------------ */
/* Noms                                                                     */

/* Longueur de la racine : extension retirée si elle en a l'air
 * (1 à 5 caractères, lettres/chiffres, au moins une lettre). */
static int racine(const unsigned char *n, int len)
{
    int i, pt = -1, lettre = 0;
    for (i = len - 1; i > 0; i--) if (n[i] == '.') { pt = i; break; }
    if (pt < 1 || len - pt - 1 < 1 || len - pt - 1 > 5) return len;
    for (i = pt + 1; i < len; i++) {
        unsigned char c = n[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) lettre = 1;
        else if (!(c >= '0' && c <= '9')) return len;
    }
    return lettre ? pt : len;
}

/* Classic sous Tiger abrège les noms longs : « Nom tronqu#1A2F.webp ».
 * Sur un nom de 31 caractères, on retire ce « #hexa » (3 à 8 chiffres) final. */
static int sans_abreviation(const unsigned char *s, int sl, int nom_len)
{
    int i = sl;
    if (nom_len != 31) return sl;
    while (i > 0 && ((s[i - 1] >= '0' && s[i - 1] <= '9') || (s[i - 1] >= 'A' && s[i - 1] <= 'F'))) i--;
    if (i > 0 && sl - i >= 3 && sl - i <= 8 && s[i - 1] == '#') return i - 1;
    return sl;
}

/* Choisit le nom final ; *meme = vrai si c'est le nom de l'original
 * (à la casse près : sur HFS, c'est alors le même fichier). */
static OSErr nom_final(FSSpec *fs, const char *ext, Str63 out, Boolean *meme)
{
    int sl = racine(fs->name + 1, fs->name[0]), suffixe;
    sl = sans_abreviation(fs->name + 1, sl, fs->name[0]);
    for (suffixe = 1; suffixe < 1000; suffixe++) {
        unsigned char nom[32];
        FSSpec t;
        OSErr e;
        size_t n = cv_name31(fs->name + 1, (size_t)sl, suffixe, ext, nom);
        out[0] = (unsigned char)n;
        memcpy(out + 1, nom, n);
        if (EqualString(out, fs->name, false, true)) { *meme = true; return noErr; }
        e = FSMakeFSSpec(fs->vRefNum, fs->parID, out, &t);
        if (e == fnfErr) { *meme = false; return noErr; }
        if (e) return e;
    }
    return dupFNErr;
}

static Boolean memes_octets(const unsigned char *a, const unsigned char *b)
{
    return a[0] == b[0] && memcmp(a + 1, b + 1, a[0]) == 0;
}

/* ------------------------------------------------------------------------ */
/* Rapport : « Iconizer - rapport » sur le bureau (TEXT, SimpleText),        */
/* complété à chaque passage. Une ligne par fichier changé ou à revoir,     */
/* sous le chemin de son dossier ; rien pour les fichiers déjà conformes.   */

static short rap_ref = 0, rap_vol = 0;
static long rap_dir = 0;
static Boolean rap_utilise = false;

static void rap_octets(const void *p, long n) { if (rap_ref && n > 0) FSWrite(rap_ref, &n, p); }
static void rap_texte(const char *u8)
{
    unsigned char t[256];
    rap_octets(t, (long)cv_utf8_to_macroman(u8, t, sizeof t));
}

/* « Disque:Dossier:Sous-dossier », en remontant les parents */
static void rap_chemin(short vref, long dir)
{
    unsigned char ch[600], nom[64];
    int deb = sizeof ch, k;
    for (k = 0; k < 40 && dir > 1; k++) {
        CInfoPBRec pb;
        memset(&pb, 0, sizeof pb);
        pb.dirInfo.ioNamePtr = nom;
        pb.dirInfo.ioVRefNum = vref;
        pb.dirInfo.ioDrDirID = dir;
        pb.dirInfo.ioFDirIndex = -1;
        if (PBGetCatInfoSync(&pb) || deb < nom[0] + 1) break;
        if (deb < (int)sizeof ch) ch[--deb] = ':';
        deb -= nom[0];
        memcpy(ch + deb, nom + 1, nom[0]);
        dir = pb.dirInfo.ioDrParID;
    }
    rap_octets(ch + deb, (long)sizeof ch - deb);
}

static void rapport(const FSSpec *fs, const char *quoi, const unsigned char *ancien)
{
    if (!rap_ref) return;
    if (fs->parID != rap_dir || fs->vRefNum != rap_vol) {
        rap_octets("\r", 1);
        rap_chemin(fs->vRefNum, fs->parID);
        rap_octets("\r", 1);
        rap_dir = fs->parID; rap_vol = fs->vRefNum;
    }
    rap_texte("  ");
    rap_texte(quoi);
    rap_texte(" : ");
    rap_octets(fs->name + 1, fs->name[0]);
    if (ancien && !memes_octets(ancien, fs->name)) {
        rap_texte(" (était : ");
        rap_octets(ancien + 1, ancien[0]);
        rap_texte(")");
    }
    rap_octets("\r", 1);
    rap_utilise = true;
}

/* deux chiffres, puis le séparateur */
static void deux(char *d, int v, char sep)
{
    d += strlen(d);
    d[0] = (char)('0' + v / 10 % 10); d[1] = (char)('0' + v % 10); d[2] = sep; d[3] = 0;
}

static void rap_ouvrir(void)
{
    short v;
    long d;
    FSSpec fs;
    OSErr e;
    unsigned long maint;
    DateTimeRec t;
    char l[64];
    static const unsigned char nom[] = "\022Iconizer - rapport";      /* 18 caractères */
    if (FindFolder(kOnSystemDisk, kDesktopFolderType, kCreateFolder, &v, &d)) return;
    e = FSMakeFSSpec(v, d, nom, &fs);
    if (e == fnfErr) e = FSpCreate(&fs, 'ttxt', 'TEXT', smSystemScript);
    if (e || FSpOpenDF(&fs, fsRdWrPerm, &rap_ref)) { rap_ref = 0; return; }
    SetFPos(rap_ref, fsFromLEOF, 0);
    GetDateTime(&maint);
    SecondsToDate(maint, &t);                  /* « === Iconizer d9, 8/12/2026 09:30 === » */
    strcpy(l, "\r=== Iconizer d9, ");
    deux(l, t.day, '/'); deux(l, t.month, '/'); deux(l, t.year / 100, 0);
    deux(l, t.year, ' '); deux(l, t.hour, ':'); deux(l, t.minute, ' ');
    strcat(l, "===\r");
    rap_texte(l);
    rap_dir = 0;
}

static void rap_fermer(const char *resume_u8)
{
    if (!rap_ref) return;
    rap_texte("\r");
    rap_texte(resume_u8);
    rap_texte("\r");
    FSClose(rap_ref);
    rap_ref = 0;
    FlushVol(NULL, 0);
}

static Boolean refus_note(FSSpec *fs, OSErr e);

/* Renvoie 1 si le type ou le créateur a changé, 0 si rien à faire, -1 si
 * refusé (noté ; d8 : avant, un refus passait en silence) */
static int type_createur(FSSpec *fs, OSType type)
{
    FInfo fi;
    OSErr e;
    if (FSpGetFInfo(fs, &fi)) return 0;
    if (fi.fdType == type && fi.fdCreator == CREATEUR) return 0;
    fi.fdType = type;
    fi.fdCreator = CREATEUR;
    e = FSpSetFInfo(fs, &fi);
    if (e == noErr) return 1;
    if (!refus_note(fs, e)) echec(fs, e == fLckdErr || e == permErr ? "verrouillé" : "type");
    return -1;
}

/* ------------------------------------------------------------------------ */
/* Traitements                                                              */

/* Nom corrigé (31 caractères MacRoman, bonne extension), type et créateur
 * Photoshop ; *fs suit le fichier. Renvoie -1 en cas d'échec (noté), sinon
 * 1 si renommé + 2 si le type a changé (0 : rien à faire). */
static int renommer(FSSpec *fs, const char *ext, const char *tmac)
{
    Str63 dest;
    Boolean meme = false;
    FSSpec cible = *fs;
    int r = 0;
    if (nom_final(fs, ext, dest, &meme)) { echec(fs, "nom"); return -1; }
    if (!memes_octets(dest, fs->name)) {
        OSErr e;
        if (meme) {            /* changement de casse seul : via un nom temporaire */
            FSSpec t;
            e = nom_temp(fs, &t);
            if (!e) e = FSpRename(fs, t.name);
            if (!e) { FSMakeFSSpec(fs->vRefNum, fs->parID, t.name, &t); e = FSpRename(&t, dest); }
        } else {
            e = FSpRename(fs, dest);
        }
        if (e) { if (!refus_note(fs, e)) echec(fs, "renommage"); return -1; }
        FSMakeFSSpec(fs->vRefNum, fs->parID, dest, &cible);
        n_renom++;
        r = 1;
    }
    {
        int t = type_createur(&cible, ostype(tmac));
        if (t < 0) { *fs = cible; return -1; }       /* d8 : refus dit (avant : silence) */
        if (t) { n_type++; r |= 2; }
    }
    *fs = cible;
    return r;
}

/* JPG, PNG, GIF : le fichier est lu en entier et vérifié (structure complète
 * jusqu'à sa marque de fin) avant tout changement ; illisible ou trop gros
 * pour être lu : signalé, rien n'est touché. Puis nom et type, puis icône.
 * Mémoire trop juste pour décoder l'image : nom et type seulement.
 * d6 : coupé (téléchargement interrompu) : nom, type et icône quand même,
 * la partie manquante de l'image en rouge pur (JPEG : décodé jusqu'où il va ;
 * PNG, GIF, ou JPEG trop grand pour la mémoire : rectangle rouge) ; signalé
 * « incomplet ». Ses données ne sont jamais réécrites. */
/* Ligne du rapport : « icône, renommé, type : nouveau (était : ancien) » */
static void rapport_changements(const FSSpec *fs, const unsigned char *ancien, int r, Boolean icone, Boolean nettoye)
{
    char q[64] = "";
    if (icone) strcat(q, "icône, ");
    if (nettoye) strcat(q, "fourche nettoyée, ");
    if (r > 0 && (r & 1)) strcat(q, "renommé, ");
    if (r > 0 && (r & 2)) strcat(q, "type, ");
    if (!q[0]) return;
    q[strlen(q) - 2] = 0;
    rapport(fs, q, ancien);
}

/* d5 : JPG et PNG gardent l'image et notre icône, rien d'autre : leur
 * fourche est remplacée en entier (aperçus, vignettes et réglages laissés
 * par d'autres logiciels s'en vont ; ils pèsent parfois plus que l'image).
 * GIF : fourche gardée, l'icône y est ajoutée (ou remplacée). */
/* d6 : les derniers octets du fichier montrent-ils une image coupée ? (lus
 * seuls : rapide, avant le raccourci « déjà fait ») */
static Boolean queue_incomplete(FSSpec *fs, int type)
{
    unsigned char q[CV_QUEUE];
    short ref;
    long eof = 0, n;
    OSErr e;
    Boolean r = false;
    if (FSpOpenDF(fs, fsRdPerm, &ref)) return false;
    if (GetEOF(ref, &eof) == noErr) {
        n = eof < (long)sizeof q ? eof : (long)sizeof q;
        if (SetFPos(ref, fsFromStart, eof - n) == noErr) {
            e = FSRead(ref, &n, q);
            if (e == noErr || e == eofErr) r = cv_queue_incomplete(q, (size_t)n, type) != 0;
        }
    }
    FSClose(ref);
    return r;
}

static void iconiser(FSSpec *fs, int type, const char *ext, const char *tmac)
{
    static unsigned char f[CV_ICONE_MAX];
    unsigned char *buf = NULL;
    long len = 0, nf = 0, avant, manque = -1;
    cv_image img;
    int w, h, r;
    OSErr e;
    Str63 ancien;
    Boolean garder = (type == CV_GIF), nettoye, incomplet;

    memcpy(ancien, fs->name, fs->name[0] + 1);
    incomplet = queue_incomplete(fs, type);          /* d6 : coupé -> jamais « déjà conforme » */
    if (!incomplet && (garder ? cv_icone_deja(fs) : cv_icone_seule_mac(fs)) &&
        !cv_icone_marquee_mac(fs)) {                  /* déjà fait : le nom seul, au besoin (d6 : sauf icône
                                                         marquée incomplète : relu, redit) */
        r = renommer(fs, ext, tmac);
        if (r == 0) n_conf++;
        rapport_changements(fs, ancien, r, false, false);
        return;
    }
    e = lire(fs, &buf, &len, 0);
    if (e == memFullErr) { echec_memoire(fs, (unsigned long)len / 1024 + 1024); return; }
    if (e == fileBoundsErr) { echec(fs, "plus de 1 Go"); return; }
    if (e) { echec(fs, "lecture"); return; }
    if (!cv_complet(buf, (size_t)len, type)) incomplet = true;
    if (cv_dimensions(buf, (size_t)len, &w, &h)) { cv_mem_free(buf); echec(fs, incomplet ? "incomplet, illisible" : "illisible"); return; }
    r = CV_MEMOIRE;                                   /* au-delà de 16383 px : calcul en 32 bits impossible (sauf au 1/8) */
    if ((cv_huitieme(type, w, h) || (w <= 16383 && h <= 16383)) &&
        cv_besoin_icone(type, w, h, (size_t)len) - (unsigned long)len / 1024 <= cv_mem_libre_ko()) {
        if (type == CV_JPEG) r = cv_decode_icone(buf, (size_t)len, type, &img, &manque);   /* d6 : jusqu'où il va ;
                                                                                           d7 : au 1/8 dès 1024 px */
        else r = incomplet ? CV_ERREUR : cv_decode(buf, (size_t)len, type, &img);
    }
    cv_mem_free(buf);
    if (manque >= 0) incomplet = true;               /* coupé, même refermé par une marque de fin */
    if (r == CV_ERREUR && !incomplet) { echec(fs, "illisible"); return; }
    if (r == 0) {
        nf = (long)(incomplet ? cv_icone_incomplete_forme(img.px, img.w, img.h, img.comp, w, h, manque >= 0 ? manque : img.h, f)
                              : cv_icone_forme(img.px, img.w, img.h, img.comp, w, h, f));   /* d7 : forme vraie (1/8) */
        cv_free(&img);
    } else if (incomplet) nf = (long)cv_icone_rouge(w, h, f);   /* rien de lisible : rectangle rouge */
    if ((r = renommer(fs, ext, tmac)) < 0) return;
    avant = cv_fourche_longueur(fs);
    nettoye = !garder && avant > 0 && !cv_icone_seule_mac(fs);   /* autre chose que notre icône : nettoyée */
    if (!nf) {                                        /* pas d'icône (mémoire) : l'image seule pour un JPG, un PNG */
        nettoye = nettoye && cv_fourche_vider(fs) == noErr;
        if (nettoye) n_nettoye++;
        rapport_changements(fs, ancien, r, false, nettoye);
        noter(fs, "sans icône : mémoire");
        return;
    }
    if (!garder && cv_fourche_egale(fs, f, nf)) {    /* d6 : même icône déjà là (coupé, 2e passage) : rien à écrire */
        if (r == 0 && !incomplet) n_conf++;
        rapport_changements(fs, ancien, r, false, false);
    } else if ((e = garder ? cv_icone_ajouter(fs, f, nf) : cv_icone_poser(fs, f, nf)) != noErr) {
        rapport_changements(fs, ancien, r, false, false);
        if (!refus_note(fs, e))
            echec(fs, e == fLckdErr || e == permErr ? "verrouillé" : garder && e == paramErr ? "fourche illisible, gardée" : "icône");
    } else {
        n_icone++;
        if (nettoye) n_nettoye++;
        rapport_changements(fs, ancien, r, true, nettoye);
    }
    if (incomplet) {                                  /* d6 : dit, au rapport et dans la liste à revoir */
        n_incomplet++;
        noter(fs, manque >= 0 && manque < h ? "incomplet, bas en rouge" : "incomplet");
    }
}

/* La copie relue montre-t-elle la même image que l'original ? Elle est
 * décodée, réduite en 32 x 32 comme l'icône, et comparée au carré de
 * l'original : écart moyen au-delà de SEUIL_ECART (centièmes de niveau),
 * ou un point au-delà de SEUIL_POINT (niveaux) -> copie refusée, original
 * gardé. Encodeur juste : au plus 0,82 et 5, même sur des images faites
 * pour gêner ; encodeur faussé comme par SheepShaver (novembre 2026) : 14
 * à 38 en moyenne, et toujours plus de 10 sur un point dès que l'image
 * change (tests/ecart.sh). Sans mémoire pour décoder : restent le CRC de
 * la relecture et le contrôle de l'encodeur au démarrage. */
#define SEUIL_ECART 150
#define SEUIL_POINT 8

static int verifier_copie(const unsigned char *b, long n, int png, int w, int h, const unsigned char *carre)
{
    cv_image c;
    unsigned char cc[32 * 32 * 3];
    int r = cv_decode(b, (size_t)n, png ? CV_PNG : CV_JPEG, &c);
    if (r == CV_MEMOIRE) return 0;
    if (r) return CV_ERREUR;
    if (c.w != w || c.h != h) r = CV_ERREUR;
    else if (carre && cv_icone_reduire(c.px, c.w, c.h, c.comp, cc) == 0) {
        int point, moyen = cv_icone_ecart(carre, cc, &point);
        if (moyen > SEUIL_ECART || point > SEUIL_POINT) r = CV_ERREUR;
    }
    cv_free(&c);
    return r;
}

static void convertir(FSSpec *fs)
{
    unsigned char *buf = NULL, *relu = NULL;
    long len = 0, rlen = 0;
    cv_image img;
    cv_infos inf;
    FSSpec tmp, cible;
    Str63 dest;
    Boolean meme = false;
    unsigned long date, crc = 0, total = 0, crc2, total2;
    static unsigned char icone[CV_ICONE_MAX], carre[32 * 32 * 3];
    long nf = 0;
    int w, h, png, r, a_carre;
    OSErr e;

    memset(&img, 0, sizeof img);
    e = lire(fs, &buf, &len, 0);
    if (e == memFullErr) { echec_memoire(fs, (unsigned long)len / 1024 + 1024); return; }
    if (e == fileBoundsErr) { echec(fs, "plus de 1 Go"); return; }
    if (e) { echec(fs, "lecture"); return; }

    /* assez de mémoire ? estimation d'après l'en-tête, avant de décoder */
    if (cv_webp_infos(buf, (size_t)len, &inf)) { cv_mem_free(buf); echec(fs, "illisible"); return; }
    if (cv_besoin_decodage(&inf, (size_t)len) - (unsigned long)len / 1024 > cv_mem_libre_ko()) {
        cv_mem_free(buf); echec_memoire(fs, cv_besoin_decodage(&inf, (size_t)len)); return;
    }
    r = cv_decode(buf, (size_t)len, CV_WEBP, &img);
    cv_mem_free(buf); buf = NULL;
    if (r == CV_MEMOIRE) { echec_memoire(fs, cv_besoin_decodage(&inf, (size_t)len)); return; }
    if (r) { echec(fs, "illisible"); return; }
    png = img.alpha; w = img.w; h = img.h;
    if (!png && cv_jpeg_faux) { echec(fs, "codage JPEG faux sur ce Mac"); goto fin; }
    a_carre = cv_icone_reduire(img.px, w, h, img.comp, carre) == 0;     /* icône, et témoin */
    nf = a_carre ? (long)cv_icone_fourche(carre, icone) : 0;

    /* copie sous un nom temporaire, écrite au fur et à mesure */
    date = date_modif(fs);
    if (nom_temp(fs, &tmp)) { echec(fs, "écriture"); goto fin; }
    r = ecrire_image(&tmp, &img, png, &crc, &total);
    if (r == CV_MEMOIRE) { echec_memoire(fs, cv_besoin_encodage(w, h, png)); goto fin; }
    if (r == dskFulErr) { echec(fs, "disque plein"); goto fin; }
    if (r) { echec(fs, "écriture"); goto fin; }
    cv_free(&img);                 /* image rendue avant la relecture */

    /* relecture de tout le fichier : mêmes octets que ceux produits */
    if (relire_crc(&tmp, &crc2, &total2) || crc2 != crc || total2 != total) {
        FSpDelete(&tmp); echec(fs, "vérification"); goto fin;
    }
    /* et décodage complet, comparé à l'original, si la mémoire le permet */
    if (cv_besoin_verification(w, h, png, (size_t)total) <= cv_mem_libre_ko()) {
        e = lire(&tmp, &relu, &rlen, 0);
        if (!e) {
            r = verifier_copie(relu, rlen, png, w, h, a_carre ? carre : NULL);
            cv_mem_free(relu); relu = NULL;
            if (r == CV_ERREUR) { FSpDelete(&tmp); echec(fs, "copie différente, original gardé"); goto fin; }
        } else if (e != memFullErr && e != fileBoundsErr) {
            FSpDelete(&tmp); echec(fs, "vérification"); goto fin;
        }
    }
    if (nom_final(fs, png ? "png" : "jpg", dest, &meme)) { FSpDelete(&tmp); echec(fs, "nom"); goto fin; }

    if (meme) {                /* même nom : l'original part d'abord */
        if (FSpDelete(fs)) { FSpDelete(&tmp); echec(fs, "verrouillé"); goto fin; }
        if (FSpRename(&tmp, dest)) { echec(fs, "copie restée en webpconv-tmp"); goto fin; }
    } else {
        if (FSpRename(&tmp, dest)) { FSpDelete(&tmp); echec(fs, "renommage"); goto fin; }
        FSpDelete(fs);
    }
    if (FSMakeFSSpec(fs->vRefNum, fs->parID, dest, &cible) == noErr) {
        Boolean ok = nf && cv_icone_poser(&cible, icone, nf) == noErr;
        if (ok) n_icone++;
        poser_date(&cible, date);
        rapport(&cible, ok ? "converti, icône" : "converti", fs->name);
        if (!ok) noter(&cible, nf ? "sans icône" : "sans icône : mémoire");
    }
    n_conv++;
fin:
    cv_mem_free(buf); cv_mem_free(relu);
    cv_free(&img);
}

/* Format reconnu à son contenu (signature), jamais à son nom :
 *   WebP              converti (JPG 99 ou PNG), original effacé après
 *                     vérification, icône
 *   JPG, PNG, GIF     vérifié complet, nom corrigé (31 caractères MacRoman,
 *                     bonne extension), type et créateur Photoshop, icône
 *                     (fourche de ressources remplacée)
 *   TIFF, EPS         type et créateur Photoshop SEULEMENT : ni le nom, ni
 *                     l'extension, ni la fourche de ressources (XPress les
 *                     retrouve par leur chemin ; aperçu PICT 256 intact)
 *   AVIF              signalé, laissé en place
 *   tout le reste     ignoré (XPress, Illustrator, Omnis, texte, PDF...) */
static void poser_type(FSSpec *fs, OSType type)
{
    FInfo fi;
    if (FSpGetFInfo(fs, &fi)) { echec(fs, "lecture"); return; }
    if (fi.fdType == type && fi.fdCreator == CREATEUR) { n_conf++; return; }
    fi.fdType = type;
    fi.fdCreator = CREATEUR;
    {
        OSErr e = FSpSetFInfo(fs, &fi);
        if (e) { if (!refus_note(fs, e)) echec(fs, "type"); return; }
    }
    n_type++;
    rapport(fs, "type", NULL);
}

/* --- d8 : lecture seule ------------------------------------------------ */
/* Disque ou image disque verrouillé, CD-ROM, partage où l'on ne peut rien
 * changer : Iconizer y changerait noms, types, créateurs et icônes, en vain.
 * Un volume verrouillé se voit à ses attributs, avant de commencer
 * (tout_traiter) ; sinon une sonde, au premier fichier de chaque dossier :
 * l'ouvrir en écriture (rien n'est écrit). Refus du volume : tout le volume
 * est laissé ; refus d'un partage (droits) : ce dossier seulement. */
#define FERMES_MAX 32
static struct { short v; long dir; } fermes[FERMES_MAX];   /* dir 0 : tout le volume */
static int n_fermes = 0;
static short sonde_v = 0;
static long sonde_dir = 0;
static unsigned char noms_verrous[120];          /* « CD Essai », « Partage » (MacRoman) */
static int n_verrous = 0;                        /* volumes verrouillés vus avant de commencer */

static Boolean volume_ferme(short v)
{
    int i;
    for (i = 0; i < n_fermes; i++) if (fermes[i].v == v && fermes[i].dir == 0) return true;
    return false;
}

static Boolean ferme(const FSSpec *fs)
{
    int i;
    for (i = 0; i < n_fermes; i++)
        if (fermes[i].v == fs->vRefNum && (fermes[i].dir == 0 || fermes[i].dir == fs->parID)) return true;
    return false;
}

static void fermer(short v, long dir)
{
    if (n_fermes < FERMES_MAX) { fermes[n_fermes].v = v; fermes[n_fermes].dir = dir; n_fermes++; }
}

/* Nom du volume v (Pascal, 27 caractères au plus) ; 1 s'il est verrouillé
 * (verrou matériel : disque protégé, CD-ROM ; ou logiciel : image disque
 * verrouillée, volume monté en lecture seule) */
static Boolean volume_verrouille(short v, unsigned char *nom)
{
    HParamBlockRec pb;
    Str255 n;
    memset(&pb, 0, sizeof pb);
    n[0] = 0;
    pb.volumeParam.ioNamePtr = n;
    pb.volumeParam.ioVRefNum = v;
    pb.volumeParam.ioVolIndex = 0;                 /* le volume v, son nom en retour */
    if (nom) nom[0] = 0;
    if (PBHGetVInfoSync(&pb) != noErr) return false;
    if (nom) { nom[0] = n[0] > 27 ? 27 : n[0]; memcpy(nom + 1, n + 1, nom[0]); }
    return (pb.volumeParam.ioVAtrb & (kioVAtrbHardwareLockedMask | kioVAtrbSoftwareLockedMask)) != 0;
}

/* Refus d'écrire venu du volume (et non du fichier : fLckdErr, permErr) */
static int refus(OSErr e)
{
    if (e == vLckdErr || e == wPrErr || e == afpVolLocked) return 2;      /* tout le volume */
    if (e == afpAccessDenied) return 1;                                    /* ce dossier (droits du partage) */
    return 0;
}

/* Note un refus d'écrire ; vrai s'il venait du volume ou du dossier */
static Boolean refus_note(FSSpec *fs, OSErr e)
{
    int r = refus(e);
    if (!r) return false;
    fermer(fs->vRefNum, r == 2 ? 0 : fs->parID);
    echec(fs, r == 2 ? "volume verrouillé" : "dossier en lecture seule");
    return true;
}

/* Laisser ce fichier ? (volume ou dossier en lecture seule) */
static Boolean lecture_seule(FSSpec *fs)
{
    short ref;
    OSErr e;
    if (ferme(fs)) { n_laisse++; return true; }
    if (fs->vRefNum == sonde_v && fs->parID == sonde_dir) return false;
    e = FSpOpenDF(fs, fsWrPerm, &ref);               /* sonde : ouvert en écriture, rien d'écrit */
    if (e == noErr) FSClose(ref);
    if (refus_note(fs, e)) return true;
    if (e == noErr) { sonde_v = fs->vRefNum; sonde_dir = fs->parID; }   /* sinon (fichier verrouillé,
                                                                          ouvert ailleurs) : au suivant */
    return false;
}

/* --- d9 : EPS ------------------------------------------------------------ */
/* Au premier EPS du dépôt qui n'a pas encore notre icône, Iconizer demande
 * s'il peut leur en poser une (Non par défaut, Retour comme Échap : comme
 * avant, type et créateur seulement). Oui : l'icône est faite d'après
 * l'aperçu que l'EPS porte déjà (PICT 256 de sa fourche : Photoshop ; sinon
 * TIFF d'un EPS DOS : epstool, biconv.sh, Windows). Cet aperçu, que XPress
 * montre à l'écran, et toutes les autres ressources restent tels quels ; une
 * ancienne icône (Photoshop : icl8, ICN#...) est remplacée ; le PostScript
 * n'est ni lu ni réécrit ; le nom ne change jamais ; la date de modification
 * est remise. */

/* Partie du fichier (fourche de données) : n octets dès off */
static OSErr lire_partie(FSSpec *fs, unsigned long off, unsigned long n, unsigned char **buf)
{
    short ref;
    long eof = 0, k = (long)n;
    OSErr e = FSpOpenDF(fs, fsRdPerm, &ref);
    *buf = NULL;
    if (e) return e;
    GetEOF(ref, &eof);
    if (off > (unsigned long)eof || n > (unsigned long)eof - off || n > LIMITE_FICHIER) { FSClose(ref); return eofErr; }
    *buf = (unsigned char *)cv_mem_malloc(n ? (size_t)n : 1);
    if (!*buf) { FSClose(ref); return memFullErr; }
    e = SetFPos(ref, fsFromStart, (long)off);
    if (!e) e = FSRead(ref, &k, *buf);
    FSClose(ref);
    if ((e && e != eofErr) || k != (long)n) { cv_mem_free(*buf); *buf = NULL; return e ? e : eofErr; }
    return noErr;
}

#define DIALOGUE_EPS 130
static void eps_demander(const FSSpec *fs)
{
    unsigned char l1[256], l2[256];
    DialogPtr d;
    short item = 1;
    pstr("Premier EPS rencontré : « ", l1);
    pplus(l1, NULL, fs->name + 1, fs->name[0]);
    pplus(l1, " ».", NULL, 0);
    pstr("Modifier un EPS peut le faire voir « modifié » par XPress. Lui poser quand même une "
         "nouvelle icône, et aux autres EPS de ce dépôt ? Leur aperçu pour XPress reste tel quel. "
         "Non (Retour) : type et créateur seulement, comme avant.", l2);
    ParamText(l1, l2, vide, vide);
    InitCursor();
    d = GetNewDialog(DIALOGUE_EPS, NULL, (WindowPtr)-1L);
    if (d) {
        SetDialogDefaultItem(d, 1);               /* Non : Retour, Entrée */
        SetDialogCancelItem(d, 1);                /* Non : Échap, Cmd-point */
        do ModalDialog(NULL, &item); while (item != 1 && item != 2);
        DisposeDialog(d);
    }
    eps_reponse = item == 2 ? 2 : 1;
}

/* Aperçu de l'EPS décodé dans *img : 0 ; SANS_APERCU ; CV_ERREUR (aperçu
 * illisible : dessin vectoriel, forme inconnue, abîmé) ; CV_MEMOIRE. fo :
 * la fourche, déjà lue. */
#define SANS_APERCU 1
static int apercu_eps(FSSpec *fs, const unsigned char *fo, long nfo, cv_image *img)
{
    const unsigned char *p;
    unsigned char *h = NULL, *tif = NULL;
    unsigned long lp = 0, off, lg;
    long lh = 0;
    int r = SANS_APERCU;
    OSErr e;
    memset(img, 0, sizeof *img);
    p = cv_fourche_ressource(fo, (size_t)nfo, "PICT", 256, &lp);
    if (!p) p = cv_fourche_ressource(fo, (size_t)nfo, "PICT", CV_RES_PREMIERE, &lp);
    if (p) r = cv_pict_decode(p, (size_t)lp, img);
    else if (lire(fs, &h, &lh, 30) == noErr && cv_eps_tiff(h, (size_t)lh, &off, &lg)) {
        e = lire_partie(fs, off, lg, &tif);
        r = e == memFullErr ? CV_MEMOIRE : e ? CV_ERREUR : cv_tiff_decode(tif, (size_t)lg, img);
    }
    cv_mem_free(h); cv_mem_free(tif);
    return r;
}

/* Oui, et l'aperçu est lu : type, créateur et icône */
static void iconiser_eps(FSSpec *fs, OSType type, cv_image *img)
{
    static unsigned char f[CV_ICONE_MAX];
    long nf;
    int t;
    OSErr e;
    Str63 ancien;
    memcpy(ancien, fs->name, fs->name[0] + 1);
    nf = (long)cv_icone_forme(img->px, img->w, img->h, 3, img->w, img->h, f);
    if ((t = type_createur(fs, type)) < 0) return;    /* refus déjà noté */
    if (t > 0) n_type++;
    if (!nf) { rapport_changements(fs, ancien, t > 0 ? 2 : 0, false, false); echec(fs, "icône"); return; }
    if ((e = cv_icone_ajouter(fs, f, nf)) != noErr) {
        rapport_changements(fs, ancien, t > 0 ? 2 : 0, false, false);
        if (!refus_note(fs, e))
            echec(fs, e == fLckdErr || e == permErr ? "verrouillé" : e == paramErr ? "fourche illisible, gardée" : "icône");
        return;
    }
    n_icone++;
    rapport_changements(fs, ancien, t > 0 ? 2 : 0, true, false);
}

/* La question n'est posée que pour un EPS qui pourrait vraiment recevoir une
 * icône : aperçu lu, pas encore notre icône. Sans aperçu utilisable : type et
 * créateur, comme avant (dit au rapport si la réponse a été Oui). */
static void eps(FSSpec *fs, OSType type)
{
    unsigned char *fo = NULL;
    long nfo = 0;
    cv_image img;
    int r;
    if (eps_reponse == 1 || cv_fourche_lire(fs, &fo, &nfo) != noErr) { poser_type(fs, type); return; }
    if (cv_icone_exacte(fo, (size_t)nfo)) { cv_mem_free(fo); poser_type(fs, type); return; }   /* notre icône déjà */
    r = apercu_eps(fs, fo, nfo, &img);
    cv_mem_free(fo);
    if (r) {
        int t;
        if (eps_reponse != 2) { poser_type(fs, type); return; }   /* pas (encore) de Oui : comme avant */
        if ((t = type_createur(fs, type)) < 0) return;
        if (t > 0) { n_type++; rapport(fs, "type", NULL); }
        if (r == SANS_APERCU) { n_sans_apercu++; rapport(fs, "EPS sans aperçu, pas d'icône", NULL); }
        else echec(fs, r == CV_MEMOIRE ? "mémoire pour l'aperçu" : "aperçu illisible");
        return;
    }
    if (!eps_reponse) eps_demander(fs);
    if (eps_reponse == 2) iconiser_eps(fs, type, &img);
    else poser_type(fs, type);
    cv_free(&img);
}

static void traiter(FSSpec *fs)
{
    unsigned char *buf = NULL;
    long len = 0;
    int type;
    const char *ext, *tmac;
    OSErr e;
    if (lecture_seule(fs)) return;
    e = lire(fs, &buf, &len, ENTETE);
    if (e) { echec(fs, "lecture"); return; }
    type = cv_detect(buf, (size_t)len);
    cv_mem_free(buf);
    switch (type) {
    case CV_WEBP: convertir(fs); break;
    case CV_JPEG: case CV_PNG: case CV_GIF:
        if (cv_format_accepte(type, &ext, &tmac)) iconiser(fs, type, ext, tmac);
        break;
    case CV_TIFF:
        if (cv_format_accepte(type, &ext, &tmac)) poser_type(fs, ostype(tmac));
        break;
    case CV_EPS:                                  /* d9 : icône si on le veut bien */
        if (cv_format_accepte(type, &ext, &tmac)) eps(fs, ostype(tmac));
        break;
    case CV_AVIF: echec(fs, "AVIF"); break;
    default: n_autres++;
    }
}

/* ------------------------------------------------------------------------ */
/* Fenêtre d'avancement (au-delà de 10 fichiers) et touche Cmd-point        */

#define SEUIL_FENETRE 10
static WindowPtr fen = NULL;
static ControlHandle barre = NULL, bouton = NULL;
static Boolean arreter = false, comptage = true;
static long n_total = 0, n_fait = 0, n_dossiers = 0;
static unsigned char dossier_cours[64];
static unsigned long dernier_dessin = 0;

static void ajouter_nombre(char *d, unsigned long v);

/* Deux lignes : « Comptage : 1234 fichiers… » ou « 123 sur 1234 fichiers »,
 * puis le dossier en cours. */
static void dessiner_texte(void)
{
    Rect r;
    char u[96];
    unsigned char p[256];
    GrafPtr av;
    if (!fen) return;
    GetPort(&av);
    SetPort(fen);
    SetRect(&r, 16, 10, 364, 50);
    EraseRect(&r);
    if (comptage) { strcpy(u, "Comptage : "); ajouter_nombre(u, (unsigned long)n_total); strcat(u, " fichiers…"); }
    else {
        u[0] = 0;
        ajouter_nombre(u, (unsigned long)n_fait);
        strcat(u, " sur ");
        ajouter_nombre(u, (unsigned long)n_total);
        strcat(u, " fichiers");
    }
    pstr(u, p);
    TextFont(0); TextSize(12);
    MoveTo(20, 26);
    DrawString(p);
    MoveTo(20, 44);
    TextFont(kFontIDGeneva); TextSize(10);
    DrawString(dossier_cours);
    TextFont(0); TextSize(12);
    SetPort(av);
}

static void fenetre_ouvrir(void)
{
    Rect r, ecran = qd.screenBits.bounds;
    unsigned char t[64];
    Boolean oui = true;
    if (fen) return;
    SetRect(&r, 0, 0, 380, 108);
    OffsetRect(&r, (ecran.right - ecran.left - 380) / 2, 90);
    pstr("Iconizer d9", t);
    fen = NewCWindow(NULL, &r, t, true, movableDBoxProc, (WindowPtr)-1, false, 0);
    if (!fen) return;
    SetPort(fen);
    SetThemeWindowBackground(fen, kThemeBrushDialogBackgroundActive, true);
    SetRect(&r, 20, 56, 360, 70);
    barre = NewControl(fen, &r, vide, true, 0, 0, 1000, kControlProgressBarProc, 0);
    if (barre && comptage)
        SetControlData(barre, kControlEntireControl, kControlProgressBarIndeterminateTag, sizeof oui, (Ptr)&oui);
    SetRect(&r, 272, 78, 360, 98);
    pstr("Arrêter", t);
    bouton = NewControl(fen, &r, t, true, 0, 0, 1, kControlPushButtonProc, 0);
    dessiner_texte();
}

static void fenetre_fermer(void)
{
    if (fen) DisposeWindow(fen);
    fen = NULL; barre = bouton = NULL;
}

/* Événements en attente : déplacer la fenêtre, Arrêter, Cmd-point. Les
 * Apple Events restent en file (aucun dépôt ajouté en cours de route). */
static void pomper(void)
{
    EventRecord ev;
    while (WaitNextEvent(everyEvent & ~highLevelEventMask, &ev, 0, NULL)) {
        WindowPtr w;
        short part;
        switch (ev.what) {
        case mouseDown:
            part = FindWindow(ev.where, &w);
            if (w != fen || !fen) break;
            if (part == inDrag) DragWindow(fen, ev.where, &qd.screenBits.bounds);
            else if (part == inContent) {
                Point p = ev.where;
                ControlHandle c;
                SetPort(fen);
                GlobalToLocal(&p);
                if (FindControl(p, fen, &c) && c == bouton && TrackControl(c, p, NULL)) arreter = true;
            }
            break;
        case keyDown:
            if ((ev.modifiers & cmdKey) && (ev.message & charCodeMask) == '.') arreter = true;
            break;
        case updateEvt:
            if ((WindowPtr)ev.message == fen) {
                BeginUpdate(fen);
                EraseRect(&fen->portRect);
                UpdateControls(fen, fen->visRgn);
                dessiner_texte();
                EndUpdate(fen);
            }
            break;
        }
    }
    if (fen) IdleControls(fen);
}

/* Après chaque fichier : la barre avance (redessinée 4 fois par seconde au plus) */
static void avancer(void)
{
    n_fait++;
    if (!fen && n_total > SEUIL_FENETRE) fenetre_ouvrir();
    if (fen && TickCount() - dernier_dessin >= 15) {
        dernier_dessin = TickCount();
        if (barre) SetControlValue(barre, (short)(n_total ? n_fait * 1000L / n_total : 0));
        dessiner_texte();
    }
    pomper();
}

/* ------------------------------------------------------------------------ */
/* Parcours de toute la hiérarchie, en profondeur                            */

typedef struct { long *ids; long n, cap; } Pile;
static Pile pile;
static short vref_systeme = 0;
static long dir_systeme = 0;

static Boolean empiler(long id)
{
    if (pile.n == pile.cap) {
        long nc = pile.cap ? pile.cap * 2 : 256;
        long *t = (long *)cv_mem_realloc(pile.ids, (size_t)nc * sizeof(long));
        if (!t) return false;
        pile.ids = t;
        pile.cap = nc;
    }
    pile.ids[pile.n++] = id;
    return true;
}

static void nom_dossier(short vref, long dir)
{
    CInfoPBRec pb;
    memset(&pb, 0, sizeof pb);
    pb.dirInfo.ioNamePtr = dossier_cours;
    pb.dirInfo.ioVRefNum = vref;
    pb.dirInfo.ioDrDirID = dir;
    pb.dirInfo.ioFDirIndex = -1;
    if (PBGetCatInfoSync(&pb)) dossier_cours[0] = 0;
}

/* Un dossier : sous-dossiers visibles empilés (sauf le Dossier Système),
 * fichiers visibles comptés, ou relevés dans *l (la liste est relevée
 * avant tout renommage, qui décalerait les index). */
static long lister(short vref, long dir, FSSpec **l, long *cap)
{
    long i, n = 0;
    for (i = 1; i <= 32767 && !arreter; i++) {
        CInfoPBRec pb;
        Str63 nom;
        memset(&pb, 0, sizeof pb);
        pb.hFileInfo.ioNamePtr = nom;
        pb.hFileInfo.ioVRefNum = vref;
        pb.hFileInfo.ioDirID = dir;
        pb.hFileInfo.ioFDirIndex = (short)i;
        if (PBGetCatInfoSync(&pb)) break;
        if ((i & 255) == 0) pomper();
        if (pb.hFileInfo.ioFlAttrib & 0x10) {                       /* dossier */
            if (pb.dirInfo.ioDrUsrWds.frFlags & 0x4000) continue;   /* invisible */
            if (vref == vref_systeme && pb.dirInfo.ioDrDirID == dir_systeme) continue;
            if (!empiler(pb.dirInfo.ioDrDirID)) arreter = true;
            if (!l) n_dossiers++;
            continue;
        }
        if (pb.hFileInfo.ioFlFndrInfo.fdFlags & 0x4000) continue;   /* invisible */
        if (!l) { n++; continue; }
        if (n == *cap) {
            long nc = *cap ? *cap * 2 : 512;
            FSSpec *t = (FSSpec *)cv_mem_realloc(*l, (size_t)nc * sizeof(FSSpec));
            if (!t) { arreter = true; break; }
            *l = t;
            *cap = nc;
        }
        if (FSMakeFSSpec(vref, dir, nom, &(*l)[n]) == noErr) n++;
    }
    return n;
}

static Boolean est_dossier(FSSpec *fs, long *dir)
{
    CInfoPBRec pb;
    Str63 nom;
    memcpy(nom, fs->name, fs->name[0] + 1);
    memset(&pb, 0, sizeof pb);
    pb.hFileInfo.ioNamePtr = nom;
    pb.hFileInfo.ioVRefNum = fs->vRefNum;
    pb.hFileInfo.ioDirID = fs->parID;
    if (PBGetCatInfoSync(&pb)) return false;
    if (!(pb.hFileInfo.ioFlAttrib & 0x10)) return false;
    *dir = pb.dirInfo.ioDrDirID;
    return true;
}

/* Comptage (pour la barre), puis traitement : même parcours. */
static void parcourir(Boolean traiter_vraiment)
{
    long i, dir, k, n, cap = 0;
    FSSpec *l = NULL;
    for (i = 0; i < n_liste && !arreter; i++) {
        if (n_verrous && volume_ferme(liste[i].vRefNum)) {     /* d8 : volume verrouillé, vu avant */
            if (traiter_vraiment) noter(&liste[i], "volume verrouillé");
            continue;
        }
        if (!est_dossier(&liste[i], &dir)) {
            if (traiter_vraiment) { traiter(&liste[i]); avancer(); }
            else n_total++;
            continue;
        }
        if (!traiter_vraiment) n_dossiers++;
        pile.n = 0;
        empiler(dir);
        while (pile.n && !arreter) {
            long d = pile.ids[--pile.n];
            short v = liste[i].vRefNum;
            if (!traiter_vraiment) {
                n_total += lister(v, d, NULL, NULL);
                if (!fen && TickCount() - dernier_dessin > 60) fenetre_ouvrir();   /* comptage long */
                if (fen && TickCount() - dernier_dessin >= 15) { dernier_dessin = TickCount(); dessiner_texte(); }
                continue;
            }
            n = lister(v, d, &l, &cap);
            if (fen) { nom_dossier(v, d); dessiner_texte(); }
            for (k = 0; k < n && !arreter; k++) { traiter(&l[k]); avancer(); }
        }
    }
    cv_mem_free(l);
}

/* AltiVec (G4, G5) : oui si le processeur en a, sauf touche Option
 * enfoncée au dépôt (pour comparer). Puis contrôle de l'encodeur JPEG sur
 * une image d'essai : un AltiVec qui calcule faux (émulateur) est écarté
 * de lui-même ; si même le calcul ordinaire est faux, aucun JPEG n'est fait. */
static int controle_jpeg = 0;

static void choisir_altivec(void)
{
    long r = 0;
    KeyMap km;
    GetKeys(km);
    cv_altivec = Gestalt(gestaltPowerPCProcessorFeatures, &r) == noErr &&
                 (r & (1L << gestaltPowerPCHasVectorInstructions)) &&
                 !(((unsigned char *)km)[0x3A >> 3] & (1 << (0x3A & 7)));
    controle_jpeg = cv_jpeg_controler();
}

static void ajouter_nombre(char *d, unsigned long v)
{
    char t[12];
    int k = 0;
    d += strlen(d);
    do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 11);
    while (k) *d++ = t[--k];
    *d = 0;
}

/* Gros dépôt (dossiers, plus de 10 fichiers) : confirmer avant de toucher */
static Boolean confirmer(void)
{
    char u[200];
    unsigned char l1[256], l2[256];
    if (!n_dossiers || n_total <= SEUIL_FENETRE) return true;
    strcpy(u, "Iconizer va examiner ");
    ajouter_nombre(u, (unsigned long)n_total);
    strcat(u, " fichiers dans ");
    ajouter_nombre(u, (unsigned long)n_dossiers);
    strcat(u, " dossiers (et leurs sous-dossiers).");
    pstr(u, l1);
    pstr("WebP convertis ; JPG, PNG, GIF : icône, nom corrigé si besoin ; TIFF et EPS : "
         "type et créateur seulement (EPS : icône si vous l'acceptez, demandé au premier). "
         "Le reste n'est pas touché. Arrêt possible à tout moment (Cmd-point).", l2);
    ParamText(l1, l2, vide, vide);
    InitCursor();
    return CautionAlert(129, NULL) == 1;
}

/* d8 : tout ce qui a été déposé est sur un volume verrouillé : rien n'est
 * fait, et c'est dit tout de suite (avant : chaque fichier tenté en vain) */

static void tout_verrouille(void)
{
    unsigned char l1[256], l2[256];
    long i;
    rap_ouvrir();
    for (i = 0; i < n_liste; i++) rapport(&liste[i], "laissé : volume verrouillé", NULL);
    rap_fermer("Rien n'a été fait : volume verrouillé (lecture seule).");
    pstr("Rien n'a été fait : ", l1);
    pplus(l1, NULL, noms_verrous + 1, noms_verrous[0]);
    pplus(l1, n_verrous > 1 ? " sont verrouillés (lecture seule)." : " est verrouillé (lecture seule).", NULL, 0);
    pstr("Iconizer y changerait noms, types, créateurs et icônes : copiez les images sur un disque "
         "modifiable, puis déposez-les de nouveau.", l2);
    if (rap_utilise) pplus(l2, " Détail : « Iconizer - rapport », sur le bureau.", NULL, 0);
    alerte(l1, l2);
    n_verrous = 0;
}

static void tout_traiter(void)
{
    unsigned char l1[256], l2[256];
    char resume[300];
    size_t o = 0;
    unsigned long debut;

    eps_reponse = 0;                              /* d9 : question des EPS posée à chaque dépôt */
    /* d8 : volumes verrouillés, vus avant de commencer : rien n'y est tenté */
    n_fermes = 0; sonde_v = 0; sonde_dir = 0; n_laisse = 0;
    noms_verrous[0] = 0; n_verrous = 0;
    {
        long i, gardes = 0;
        for (i = 0; i < n_liste; i++) {
            unsigned char nv[28];
            FSSpec vol;
            if (!volume_verrouille(liste[i].vRefNum, nv)) { gardes++; continue; }
            vol.vRefNum = liste[i].vRefNum; vol.parID = 0;
            if (ferme(&vol)) continue;                 /* volume déjà noté */
            fermer(liste[i].vRefNum, 0);
            if (noms_verrous[0]) pplus(noms_verrous, ", ", NULL, 0);
            pplus(noms_verrous, "« ", NULL, 0);
            pplus(noms_verrous, NULL, nv + 1, nv[0]);
            pplus(noms_verrous, " »", NULL, 0);
            n_verrous++;
        }
        if (n_liste && !gardes) { tout_verrouille(); return; }
    }

    choisir_altivec();
    FindFolder(kOnSystemDisk, kSystemFolderType, false, &vref_systeme, &dir_systeme);
    SetCursor(*GetCursor(watchCursor));
    dernier_dessin = TickCount();
    comptage = true;
    parcourir(false);                         /* 1. compter */
    if (arreter || !confirmer()) { fenetre_fermer(); return; }
    comptage = false;
    if (fen && barre) {
        Boolean non = false;
        SetControlData(barre, kControlEntireControl, kControlProgressBarIndeterminateTag, sizeof non, (Ptr)&non);
        SetControlValue(barre, 0);
    }
    SetCursor(*GetCursor(watchCursor));
    rap_ouvrir();
    debut = TickCount();
    parcourir(true);                          /* 2. traiter */
    fenetre_fermer();

    /* résumé, sans sprintf : quelques nombres suffisent */
    {
        static const char *mots[9] = { " converti(s), ", " icône(s) posée(s), ", " fourche(s) nettoyée(s), ",
                                       " renommé(s), ", " type corrigé(s), ", " déjà conforme(s), ", " incomplet(s), ",
                                       " EPS sans aperçu, ", " échec(s), " };
        int vals[9], k;
        vals[0] = n_conv; vals[1] = n_icone; vals[2] = n_nettoye; vals[3] = n_renom; vals[4] = n_type;
        vals[5] = n_conf; vals[6] = n_incomplet; vals[7] = n_sans_apercu; vals[8] = n_echec;
        for (k = 0; k < 9; k++) {
            char chiffres[12];
            int t = 0, v = vals[k];
            if (!v) continue;
            while (v && t < 11) { chiffres[t++] = (char)('0' + v % 10); v /= 10; }
            while (t) resume[o++] = chiffres[--t];
            strcpy(resume + o, mots[k]);
            o += strlen(mots[k]);
        }
        resume[o] = 0;
    }
    if (o) resume[o - 2] = 0;
    else strcpy(resume, "Aucune image reconnue");
    if (n_laisse) {                                /* d8 */
        strcat(resume, " ; ");
        ajouter_nombre(resume, (unsigned long)n_laisse);
        strcat(resume, " laissé(s) : lecture seule");
    }
    if (arreter) {
        strcat(resume, " ; arrêté après ");
        ajouter_nombre(resume, (unsigned long)n_fait);
        strcat(resume, " fichiers sur ");
        ajouter_nombre(resume, (unsigned long)n_total);
    }
    if (n_conv || n_total > SEUIL_FENETRE) {      /* durée et calcul, pour comparer les machines */
        strcat(resume, " ; ");
        ajouter_nombre(resume, (unsigned long)n_total);
        strcat(resume, " examiné(s) en ");
        ajouter_nombre(resume, (TickCount() - debut + 30) / 60);
        strcat(resume, cv_altivec ? " s (AltiVec)." : (controle_jpeg & 1) ?
               " s (AltiVec écarté : il calcule faux sur ce Mac)." : " s (sans AltiVec).");
    } else strcat(resume, ".");
    rap_fermer(resume);
    pstr(resume, l1);
    l2[0] = 0;
    if (echecs_len) {                         /* « À revoir : a.jpg (incomplet), b.png (icône) » */
        size_t d = cv_utf8_to_macroman("À revoir : ", l2 + 1, 32);
        memcpy(l2 + 1 + d, echecs, echecs_len);
        l2[0] = (unsigned char)(d + echecs_len);
        if (echecs_len >= 180) { l2[++l2[0]] = 0xC9; }          /* « … » MacRoman : liste coupée */
        l2[++l2[0]] = '.'; l2[++l2[0]] = ' ';
    }
    if (rap_utilise) {
        unsigned char t[80];
        size_t d = cv_utf8_to_macroman("Détail : « Iconizer - rapport », sur le bureau.", t, sizeof t);
        if (l2[0] + d <= 255) { memcpy(l2 + 1 + l2[0], t, d); l2[0] = (unsigned char)(l2[0] + d); }
    }
    alerte(l1, l2);
}

/* ------------------------------------------------------------------------ */
/* Apple Events                                                             */

static pascal OSErr ae_ouvrir(const AppleEvent *evt, AppleEvent *reply, long refcon)
{
    AEDescList docs;
    long n, i;
    (void)reply; (void)refcon;
    if (AEGetParamDesc((AppleEvent *)evt, keyDirectObject, typeAEList, &docs)) return noErr;
    if (AECountItems(&docs, &n) == noErr) {
        FSSpec *l = (FSSpec *)realloc(liste, (size_t)(n_liste + n) * sizeof(FSSpec));
        if (l) {
            liste = l;
            for (i = 1; i <= n; i++) {
                AEKeyword cle;
                DescType type;
                Size taille;
                if (AEGetNthPtr(&docs, i, typeFSS, &cle, &type, &liste[n_liste],
                                sizeof(FSSpec), &taille) == noErr)
                    n_liste++;
            }
        }
    }
    AEDisposeDesc(&docs);
    a_traiter = true;
    return noErr;
}

static pascal OSErr ae_lancer(const AppleEvent *evt, AppleEvent *reply, long refcon)
{
    unsigned char l1[256], l2[256];
    (void)evt; (void)reply; (void)refcon;
    pstr("Iconizer d9 : déposez sur cette icône des images, ou des dossiers "
         "(tous les sous-dossiers sont parcourus).", l1);
    pstr("WebP : converti en JPG 99 (PNG si transparence) avec icône. JPG, PNG, GIF : "
         "icône, nom corrigé. TIFF, EPS : type et créateur, nom intouché ; EPS : icône "
         "d'après l'aperçu si vous le voulez. Créateur Photoshop. Le reste n'est pas touché.", l2);
    alerte(l1, l2);
    quitter = true;
    return noErr;
}

static pascal OSErr ae_quitter(const AppleEvent *evt, AppleEvent *reply, long refcon)
{
    (void)evt; (void)reply; (void)refcon;
    quitter = true;
    return noErr;
}

int main(void)
{
    int i;
    /* pile agrandie de 256 Ko (décodage d'images) avant de fixer le tas */
    SetApplLimit((Ptr)((char *)GetApplLimit() - 256L * 1024));
    MaxApplZone();
    for (i = 0; i < 8; i++) MoreMasters();
    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitMenus();
    TEInit();
    InitDialogs(NULL);
    InitCursor();
    FlushEvents(everyEvent, 0);

    AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments,
                          NewAEEventHandlerUPP(ae_ouvrir), 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEOpenApplication,
                          NewAEEventHandlerUPP(ae_lancer), 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication,
                          NewAEEventHandlerUPP(ae_quitter), 0, false);

    while (!quitter) {
        EventRecord ev;
        if (WaitNextEvent(everyEvent, &ev, 20, NULL) && ev.what == kHighLevelEvent)
            AEProcessAppleEvent(&ev);
        if (a_traiter) {
            a_traiter = false;
            tout_traiter();
            quitter = true;
        }
    }
    return 0;
}
