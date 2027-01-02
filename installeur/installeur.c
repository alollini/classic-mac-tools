/* installeur.c - Classic Mac Tools : l'installeur unique
 *
 * Alexandre Lollini (alollini), 2026, avec Claude. GNU GPL 2 ou suivante
 * (nettoyeur/COPYING) : il part de System Folder Cleaner.
 *
 * Demande d'Alex, 28 déc. 2026 (doc/Installeur.txt) : un seul programme 68k, le
 * même sous Mac OS 8.1, 9 et dans Classic ; il reconnaît le système et met chaque
 * partie à sa place.
 * Alex, 29 déc. 2026 : les outils sont en clair, chacun dans son dossier, à côté
 * de l'installeur, avec son Lisez-moi : on peut s'en servir sans lui. Il n'a donc
 * plus rien dans le ventre, que leur liste : noms, places, types, dates, et un
 * CRC-32 par fourche (outils/faire_installeur.py). Une seule copie de chaque outil.
 *
 * Ce qui le rend sûr, dans cet ordre, pour chaque fichier :
 *   1. écrit sous un nom provisoire, dans le bon dossier, puis relu ;
 *   2. l'ancienne version va dans « Old versions » ;
 *   3. le nouveau prend son nom.
 * Une erreur au milieu : l'ancienne revient, le provisoire s'en va. Rien n'est
 * écrasé ni effacé.
 * Chaque geste est noté AVANT d'être fait, dans Préférences, « Classic Mac Tools »,
 * un texte lisible. « Tout retirer » le relit à l'envers, et saute ce qui n'est pas
 * ou plus là : le relire deux fois, ou après une panne de courant, est sans danger.
 * Un fichier n'est à nous que si sa date de création, ou ses longueurs, sont celles
 * qui sont notées.
 *
 * Sans personne (ORCHESTRE 008, c4), pour le script d'un labo : un texte « Installer orders » posé à côté de lui, et il
 * travaille seul dès qu'on l'ouvre, comme si l'on avait cliqué. Dedans, « install » (ce qui est coché d'office) ou
 * « remove » ; puis « quit », « restart » ou « shut down ». Son compte rendu va à côté de lui, pas sur le disque qu'il
 * équipe ; la ligne « result = » dit done ou failed. Sans ce texte, rien ne change.
 *
 * Textes : anglais puis français, écrits ici en UTF-8 ; le compilateur les met en
 * MacRoman (-fexec-charset=MACINTOSH).
 */
#include <Multiverse.h>
#include <string.h>

#define DIT(english, francais) (francais_ ? francais : english)

/* ------------------------------------------------------------ la liste : la fourche de données */

typedef unsigned int u32;                               /* 32 bits, ici et à l'essai */
typedef struct { OSType code; Str31 nom; } Partie;     /* son nom est aussi celui de son dossier, à côté de l'installeur */
typedef struct {
    OSType partie;
    short lieu, drapeaux;
    OSType type, createur;
    long n[2];                                          /* données, ressources */
    u32 crc[2];
    unsigned long cree, modifie;
    Str31 nom, source;                                  /* le nom posé ; le nom dans son dossier */
} Fichier;
typedef struct { OSType marque; short nparties, nfichiers; Str31 numero; } Entete;

enum { POUR_68K = 0x100, POUR_PPC = 0x200 };            /* avec le lieu : seulement là (GaiaBench a une application pour chacun) */
enum { PANNEAUX, OUTILS, GUIDES, THEMES, TIGER, ANCIENNES, PANNEAUX_OFF, EXTENSIONS, EXTENSIONS_OFF, APPLIS, NLIEUX };
static const char *const mots[NLIEUX] = {               /* leurs noms dans la note ; outils/faire_installeur.py a les cinq premiers */
    "Control Panels", "Classic Mac Tools", "Guides", "Kaleidoscope Schemes", "Tiger Applications",
    "Old versions", "Control Panels (Disabled)", "Extensions", "Extensions (Disabled)", "Applications" };

/* Ce qu'on sait d'une partie avant de l'ouvrir */
static const struct { OSType code; const char *quoi[2]; } connues[] = {
    { 'uxfx', { "Windows move with their contents; show the desktop", "Fenêtres déplacées avec leur contenu ; voir le bureau" } },
    { 'plum', { "Claude on Mac OS 9: chat, translation, web, pictures", "Claude sur Mac OS 9 : chat, traduction, web, images" } },
    { 'plwb', { "A light web browser (trial version)", "Navigateur web léger (version d'essai)" } },
    { 'icnz', { "Icons for pictures; WebP turned into JPG and PNG", "Icônes des images ; WebP convertis en JPG et PNG" } },
    { 'clea', { "Tells what the System Folder lacks; repairs, tidies", "Dit ce qui manque au Dossier Système ; répare, range" } },
    { 'grey', { "Kaleidoscope scheme: a quiet grey Platinum", "Thème de Kaleidoscope : Platinum gris, sans rayures" } },
    { 'clpr', { "First aid from Tiger when Classic no longer starts", "Secours, depuis Tiger, quand Classic ne démarre plus" } },
    { 'gaia', { "Is this Mac, or its emulator, right and fast?", "Ce Mac, ou son émulateur, calcule-t-il juste ? Vite ?" } } };

typedef struct { short vol; long dir; } Lieu;
enum { ABIME = 1, RELU = 2, PLEIN = 3, ABSENT = 4 };                /* nos erreurs, à côté de celles de Mac OS */
enum { TAMPON = 32768, PARTIES = 12, NOTE = 32000 };

static short francais_, ppc, classic, note_faite;
static long systeme;
static Entete tete;
static Lieu chez_nous;                                  /* le dossier de l'installeur, et de ceux des outils */
static Partie *parties;
static Fichier *fichiers;
static Boolean coche[PARTIES], ici[PARTIES];            /* ici : déjà là, la même version */
static const char *refus[PARTIES];                      /* pourquoi une partie est grisée ; 0 : elle va */
static char etat[256], ou[80];
static Ptr tampon;
static u32 table[256];
static WindowPtr fen;
static ControlHandle cases[PARTIES], bouton[3];
enum { RETIRER, ANNULER, INSTALLER };
static enum { AVANT, FAIT, REDEMARRER } etape;
static Boolean fini, tout_seul, rate;                   /* tout_seul : sans personne ; rate : un geste a échoué */

/* ------------------------------------------------------------ textes */

static void c2p(const char *c, unsigned char *p)
{
    short n = strlen(c);
    BlockMoveData(c, p + 1, n);
    p[0] = n;
}
static void plus(char *t, const char *c, short place) { strncat(t, c, place - 1 - strlen(t)); }
static void plus_p(char *t, const unsigned char *p, short place)
{
    char c[256];
    BlockMoveData(p + 1, c, p[0]);
    c[p[0]] = 0;
    plus(t, c, place);
}
static void plus_n(char *t, long n, short place) { Str255 s; NumToString(n, s); plus_p(t, s, place); }
static void plus_u(char *t, u32 n, short place)         /* sans signe : une date du Mac dépasse 2 milliards */
{
    char c[12];
    short i = 11;
    c[11] = 0;
    do c[--i] = '0' + n % 10; while (n /= 10);
    plus(t, c + i, place);
}

/* ------------------------------------------------------------ dossiers et fichiers */

static Boolean info(const Lieu *l, short index, unsigned char *nom, CInfoPBRec *c)
{
    memset(c, 0, sizeof(*c));
    c->hFileInfo.ioNamePtr = nom;
    c->hFileInfo.ioVRefNum = l->vol;
    c->hFileInfo.ioDirID = l->dir;
    c->hFileInfo.ioFDirIndex = index;
    return PBGetCatInfoSync(c) == noErr;
}
static Boolean dossier(const Lieu *dans, const char *nom, Lieu *l)
{
    CInfoPBRec c;
    Str255 n;
    c2p(nom, n);
    if (!info(dans, 0, n, &c) || !(c.hFileInfo.ioFlAttrib & 0x10)) return false;
    l->vol = dans->vol;
    l->dir = c.dirInfo.ioDrDirID;
    return true;
}

static OSErr noter(const char *quoi, short k, const unsigned char *nom, short k2, const unsigned char *nom2, const Fichier *f);

/* Chaque dossier créé est d'abord noté : « Tout retirer » l'enlèvera, s'il est vide */
static Boolean nouveau_dossier(const Lieu *dans, short k, Lieu *l)        /* (déjà noté) */
{
    HParamBlockRec p;
    Str63 n;
    memset(&p, 0, sizeof(p));
    c2p(mots[k], n);
    p.fileParam.ioNamePtr = n;
    p.fileParam.ioVRefNum = dans->vol;
    p.fileParam.ioDirID = dans->dir;
    if (PBDirCreateSync(&p)) return false;
    l->vol = dans->vol;
    l->dir = p.fileParam.ioDirID;
    return true;
}

/* Un dossier à nous, dans un autre ; créé s'il le faut */
static Boolean sous_dossier(const Lieu *dans, short k, Boolean creer, Lieu *l)
{
    if (dossier(dans, mots[k], l)) return true;
    return creer && !noter("folder", k, 0, 0, 0, 0) && nouveau_dossier(dans, k, l);
}

/* Tiger : le disque qui a System:Library:CoreServices ; d'abord celui de Classic, puis les autres */
static Boolean tiger(Lieu *l)
{
    Lieu racine, x;
    short v, premier;
    if (!classic || FindFolder((short)0x8000, 'macs', false, &racine.vol, &racine.dir)) return false;
    premier = racine.vol;
    for (v = 0; ; v++) {
        HParamBlockRec p;
        memset(&p, 0, sizeof(p));
        p.volumeParam.ioVolIndex = v;
        if (v && PBHGetVInfoSync(&p)) return false;
        racine.vol = v ? p.volumeParam.ioVRefNum : premier;
        racine.dir = 2;                                 /* la racine du disque */
        if (dossier(&racine, ":System:Library:CoreServices", &x) && dossier(&racine, "Applications", l)) return true;
    }
}

/* Le dossier des thèmes de Kaleidoscope, dans le Dossier Système. Son nom suit la langue de Kaleidoscope (2.3.1F, sous
   8.1 français : pas « Kaleidoscope Schemes ») : c'est donc le dossier qui contient déjà un thème (type 'Colr', créateur
   'Acid'). Cherché une fois par regard, car il faut tout parcourir. Aucun thème nulle part : le nom anglais */
static Lieu themes_ou;
static short themes_vus;                                /* 0 : pas cherché ; 1 : trouvé ; 2 : il n'y en a pas */

static Boolean themes(Boolean creer, Lieu *l)
{
    Lieu s, d;
    CInfoPBRec c, f;
    Str63 nom, n2;
    short i, j;
    if (FindFolder((short)0x8000, 'macs', false, &s.vol, &s.dir)) return false;
    if (!themes_vus) {
        themes_vus = dossier(&s, mots[THEMES], &themes_ou) ? 1 : 2;
        for (i = 1; themes_vus == 2 && info(&s, i, nom, &c); i++) {
            if (!(c.hFileInfo.ioFlAttrib & 0x10)) continue;
            d.vol = s.vol;
            d.dir = c.dirInfo.ioDrDirID;
            for (j = 1; themes_vus == 2 && info(&d, j, n2, &f); j++)
                if (!(f.hFileInfo.ioFlAttrib & 0x10) && f.hFileInfo.ioFlFndrInfo.fdType == 'Colr' && f.hFileInfo.ioFlFndrInfo.fdCreator == 'Acid') {
                    themes_ou = d;
                    themes_vus = 1;
                }
        }
    }
    if (themes_vus == 2 && (!creer || !sous_dossier(&s, THEMES, true, &themes_ou))) return false;
    themes_vus = 1;
    *l = themes_ou;
    return true;
}

/* Par FindFolder, jamais par leur nom : il rend « Tableaux de bord » ou « Applications (Mac OS 9) ». Un dossier que le
   système crée à notre demande est noté comme les nôtres */
static Boolean lieu(short k, Boolean creer, Lieu *l)
{
    static const OSType types[NLIEUX] = { 'ctrl', 0, 0, 0, 0, 0, 'ctrD', 'extn', 'extD', 'apps' };
    Lieu p;
    if (k == TIGER) return tiger(l);
    if (k == THEMES) return themes(creer, l);
    if (k == OUTILS) return lieu(APPLIS, creer, &p) && sous_dossier(&p, k, creer, l);
    if (k == GUIDES || k == ANCIENNES) return lieu(OUTILS, creer, &p) && sous_dossier(&p, k, creer, l);
    if (!FindFolder((short)0x8000, types[k], false, &l->vol, &l->dir) && l->dir) return true;
    if (k == APPLIS) {                                  /* Mac OS 8.1 ne connaît pas 'apps' (labo de SSS) : le dossier de ce nom, à la racine */
        if (FindFolder((short)0x8000, 'macs', false, &p.vol, &p.dir)) return false;
        p.dir = 2;
        if (dossier(&p, mots[APPLIS], l)) return true;
        if (!creer || noter("folder", k, 0, 0, 0, 0)) return false;
        if (!FindFolder((short)0x8000, 'apps', true, &l->vol, &l->dir) && l->dir) return true;      /* Mac OS 9 le crée, au nom de sa langue */
        return nouveau_dossier(&p, k, l);
    }
    if (!creer || k == PANNEAUX || k == EXTENSIONS || noter("folder", k, 0, 0, 0, 0)) return false;
    return !FindFolder((short)0x8000, types[k], true, &l->vol, &l->dir) && l->dir;
}

/* Un nom libre à l'arrivée : le sien, ou suivi d'un numéro. Rien n'est jamais recouvert */
static Boolean nom_libre(const Lieu *de, const unsigned char *nom, const Lieu *vers, unsigned char *nouveau)
{
    CInfoPBRec c;
    short k;
    const short n = nom[0] < 28 ? nom[0] : 28;
    BlockMoveData(nom, nouveau, nom[0] + 1);
    for (k = 2; info(vers, 0, nouveau, &c) || (k > 2 && info(de, 0, nouveau, &c)); k++) {
        if (k > 99) return false;
        BlockMoveData(nom, nouveau, n + 1);
        nouveau[n + 1] = ' ';
        if (k > 9) nouveau[n + 2] = '0' + k / 10, nouveau[n + 3] = '0' + k % 10, nouveau[0] = n + 3;
        else nouveau[n + 2] = '0' + k, nouveau[0] = n + 2;
    }
    return true;
}

/* Le déplacer sous ce nom-là, libre des deux côtés */
static OSErr deplacer(const Lieu *de, const unsigned char *nom, const Lieu *vers, const unsigned char *nouveau)
{
    CMovePBRec m;
    const Boolean renomme = !EqualString(nom, nouveau, true, true);
    OSErr e;
    if (de->vol != vers->vol) return badMovErr;
    if (renomme && (e = HRename(de->vol, de->dir, nom, nouveau)) != noErr) return e;
    if (de->dir == vers->dir) return noErr;
    memset(&m, 0, sizeof(m));
    m.ioNamePtr = (StringPtr)nouveau;
    m.ioVRefNum = de->vol;
    m.ioDirID = de->dir;
    m.ioNewDirID = vers->dir;
    e = PBCatMoveSync(&m);
    if (e && renomme) HRename(de->vol, de->dir, nouveau, nom);
    return e;
}

/* Remettre un fichier d'où il vient, sous son nom ; il ne recouvre rien non plus */
static OSErr rendre(const Lieu *de, const unsigned char *nom, const Lieu *vers, const unsigned char *ancien)
{
    CInfoPBRec c;
    Str63 n;
    OSErr e;
    BlockMoveData(ancien, n, ancien[0] + 1);
    if (info(vers, 0, n, &c)) return dupFNErr;
    if (de->dir == vers->dir) return HRename(vers->vol, vers->dir, nom, ancien);
    if (!nom_libre(de, nom, vers, n)) return dupFNErr;
    if ((e = deplacer(de, nom, vers, n)) != noErr || EqualString(n, ancien, true, true)) return e;
    if ((e = HRename(vers->vol, vers->dir, n, ancien)) != noErr) deplacer(vers, n, de, nom);
    return e;
}

static void faire_table(void)
{
    short i, k;
    for (i = 0; i < 256; i++) {
        u32 c = i;
        for (k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xEDB88320 : c >> 1;
        table[i] = c;
    }
}

/* Le CRC-32 d'une fourche ouverte ; si vers n'est pas 0, elle y est recopiée. Fourche de ressources : sans ses octets
   16 à 255, réservés ; Mac OS 8.1 y écrit de lui-même le nom, le type et le créateur du fichier (vu par le labo de
   ShapeShiftShaver : tout était refusé à la relecture). faire_installeur.py compte de même */
static OSErr parcourir(short rn, short fourche, long reste, short vers, u32 *crc)
{
    u32 c = 0xFFFFFFFF;
    OSErr e = noErr;
    Boolean tete = fourche;
    while (reste > 0 && !e) {
        long k = reste < TAMPON ? reste : TAMPON, k2 = k, i;
        const unsigned char *p = (const unsigned char *)tampon;
        e = FSRead(rn, &k, tampon);
        for (i = 0; i < k && !e; i++) if (!tete || i < 16 || i > 255) c = table[(c ^ p[i]) & 255] ^ c >> 8;
        tete = false;
        if (!e && vers) e = FSWrite(vers, &k2, tampon);
        reste -= k;
    }
    *crc = ~c;
    return e;
}

static OSErr ouvrir(const Lieu *l, const unsigned char *nom, short fourche, char droit, short *rn)
{
    OSErr e = fourche ? HOpenRF(l->vol, l->dir, nom, droit, rn) : HOpen(l->vol, l->dir, nom, droit, rn);
    if (e) *rn = 0;
    return e;
}

/* Ce fichier du disque est-il celui de la liste ? a_fond : relu en entier */
static OSErr comparer(const Lieu *l, const unsigned char *nom, const Fichier *f)
{
    short k, rn;
    OSErr e = noErr;
    for (k = 0; k < 2 && !e; k++) {
        u32 crc;
        if (!f->n[k]) continue;
        if ((e = ouvrir(l, nom, k, fsRdPerm, &rn)) != noErr) break;
        e = parcourir(rn, k, f->n[k], 0, &crc);
        FSClose(rn);
        if (!e && crc != f->crc[k]) e = RELU;
    }
    return e;
}
static Boolean pareil(const Lieu *l, const Fichier *f, Boolean a_fond)
{
    CInfoPBRec c;
    Str63 n;
    BlockMoveData(f->nom, n, f->nom[0] + 1);
    return info(l, 0, n, &c) && !(c.hFileInfo.ioFlAttrib & 0x10) && c.hFileInfo.ioFlLgLen == f->n[0] && c.hFileInfo.ioFlRLgLen == f->n[1]
        && c.hFileInfo.ioFlFndrInfo.fdType == f->type && c.hFileInfo.ioFlFndrInfo.fdCreator == f->createur
        && (!a_fond || comparer(l, n, f) == noErr);
}

/* Une ancienne version : dans les Tableaux de bord et chez les applications, même type et même créateur, quel que
   soit son nom ; ailleurs (guides, thèmes), le même nom ; et le guide d'avant, quand il a changé de nom (c3 : « UX fixer -
   Lisez-moi.txt », devenu « UX fixer - Read Me ») : même début, jusqu'au tiret, et plus dans notre liste */
static Boolean ancienne(const Lieu *l, const Fichier *f, unsigned char *nom)
{
    CInfoPBRec c;
    short i;
    if ((f->lieu != PANNEAUX && f->lieu != OUTILS) || f->type == 'TEXT') {
        short t, k;
        BlockMoveData(f->nom, nom, f->nom[0] + 1);
        if (info(l, 0, nom, &c)) return true;
        for (t = 1; t + 2 <= f->nom[0] && memcmp(f->nom + t, " - ", 3); t++) ;
        if (f->lieu != GUIDES || t + 2 > f->nom[0]) return false;
        for (i = 1; info(l, i, nom, &c); i++) {
            if ((c.hFileInfo.ioFlAttrib & 0x10) || c.hFileInfo.ioFlFndrInfo.fdType != 'TEXT' || nom[0] < t + 2 || memcmp(nom + 1, f->nom + 1, t + 2)) continue;
            for (k = 0; k < tete.nfichiers && !(fichiers[k].lieu == GUIDES && EqualString(nom, fichiers[k].nom, false, true)); k++) ;
            if (k == tete.nfichiers) return true;
        }
        return false;
    }
    for (i = 1; info(l, i, nom, &c); i++)
        if (!(c.hFileInfo.ioFlAttrib & 0x10) && ((c.hFileInfo.ioFlFndrInfo.fdType == f->type && c.hFileInfo.ioFlFndrInfo.fdCreator == f->createur)
                || EqualString(nom, f->nom, false, true))) return true;
    return false;
}

/* ------------------------------------------------------------ la note, dans Préférences */

static const unsigned char note_nom[] = "\pClassic Mac Tools";
static const char note_tete[] = "Classic Mac Tools: what its installer did, in order. \"Remove All\" reads it backwards.\r";

static Boolean note_lieu(Lieu *l) { return FindFolder((short)0x8000, 'pref', true, &l->vol, &l->dir) == noErr; }

static OSErr noter(const char *quoi, short k, const unsigned char *nom, short k2, const unsigned char *nom2, const Fichier *f)
{
    char t[200] = "";
    enum { P = sizeof(t) };
    Lieu l;
    short rn;
    long n, a = 0;
    CInfoPBRec c;
    OSErr e;
    Str63 fichier;
    plus(t, quoi, P); plus(t, "\t", P); plus(t, mots[k], P);
    if (nom) { plus(t, "\t", P); plus_p(t, nom, P); }
    if (nom2) { plus(t, "\t", P); plus(t, mots[k2], P); plus(t, "\t", P); plus_p(t, nom2, P); }
    if (f) { plus(t, "\t", P); plus_u(t, f->cree, P); plus(t, "\t", P); plus_u(t, f->n[0], P); plus(t, "\t", P); plus_u(t, f->n[1], P); }
    plus(t, "\r", P);
    n = strlen(t);
    BlockMoveData(note_nom, fichier, note_nom[0] + 1);
    if (!note_lieu(&l)) return dirNFErr;
    if (info(&l, 0, fichier, &c)) a = c.hFileInfo.ioFlLgLen;
    else if ((e = HCreate(l.vol, l.dir, fichier, 'ttxt', 'TEXT')) != noErr) return e;
    if ((e = HOpen(l.vol, l.dir, fichier, fsRdWrPerm, &rn)) != noErr) return e;
    if (!a) {
        long k0 = strlen(note_tete);
        e = FSWrite(rn, &k0, note_tete);
    } else
        e = SetFPos(rn, 1 /* fsFromStart */, a);
    if (!e) e = FSWrite(rn, &n, t);
    if (FSClose(rn) && !e) e = ioErr;
    FlushVol(0, l.vol);
    note_faite = true;
    return e;
}

static char *note_lire(void)                            /* à rendre par DisposePtr ; 0 : rien n'est noté */
{
    Lieu l;
    short rn;
    long n = NOTE;
    char *t = 0;
    if (note_lieu(&l) && !HOpen(l.vol, l.dir, note_nom, fsRdPerm, &rn)) {
        if ((t = (char *)NewPtrClear(NOTE + 1)) != 0) FSRead(rn, &n, t);
        FSClose(rn);
    }
    return t;
}

/* ------------------------------------------------------------ installer */

static const unsigned char provisoire[] = "\pClassic Mac Tools (temporary)";

static void effacer_provisoire(const Lieu *l)           /* seulement s'il est de nous */
{
    CInfoPBRec c;
    Str63 n;
    BlockMoveData(provisoire, n, provisoire[0] + 1);
    if (info(l, 0, n, &c) && c.hFileInfo.ioFlFndrInfo.fdType == 'CMTt' && c.hFileInfo.ioFlFndrInfo.fdCreator == 'CMTi')
        HDelete(l->vol, l->dir, n);
}

static short partie(OSType code) { short p; for (p = 0; p < tete.nparties && parties[p].code != code; p++) ; return p; }

/* Le dossier d'une partie, à côté de l'installeur */
static Boolean source(short p, Lieu *l)
{
    CInfoPBRec c;
    Str63 n;
    BlockMoveData(parties[p].nom, n, parties[p].nom[0] + 1);
    if (!info(&chez_nous, 0, n, &c) || !(c.hFileInfo.ioFlAttrib & 0x10)) return false;
    l->vol = chez_nous.vol;
    l->dir = c.dirInfo.ioDrDirID;
    return true;
}

/* Le nouveau fichier, entier, sous le nom provisoire, relu sur le disque */
static OSErr ecrire(const Lieu *l, const Fichier *f)
{
    OSErr e;
    short k, rn, de;
    Lieu s;
    if (!source(partie(f->partie), &s)) return ABSENT;
    effacer_provisoire(l);
    if ((e = HCreate(l->vol, l->dir, provisoire, 'CMTi', 'CMTt')) != noErr) return e;
    for (k = 0; k < 2 && !e; k++) {
        u32 crc;
        if (f->n[k]) {
            if ((e = ouvrir(l, provisoire, k, fsRdWrPerm, &rn)) != noErr) break;
            if ((e = ouvrir(&s, f->source, k, fsRdPerm, &de)) == noErr) {
                e = parcourir(de, k, f->n[k], rn, &crc);
                FSClose(de);
                if (e == eofErr || (!e && crc != f->crc[k])) e = ABIME;
            } else if (e == fnfErr) e = ABSENT;
            if (FSClose(rn) && !e) e = ioErr;
        }
    }
    FlushVol(0, l->vol);
    return e ? e : comparer(l, provisoire, f);
}

/* change : ce fichier n'était pas déjà là */
static OSErr poser(const Fichier *f, Boolean *change)
{
    enum { RANGES = 8 };
    Str63 avant[RANGES], apres[RANGES], n;
    short k = 0;
    const short chez = f->lieu == TIGER ? TIGER : ANCIENNES;
    Lieu l, vieux;
    CInfoPBRec c;
    OSErr e;
    if (!lieu(f->lieu, true, &l)) return dirNFErr;
    if (pareil(&l, f, true)) return noErr;
    e = ecrire(&l, f);
    while (!e && k < RANGES && ancienne(&l, f, avant[k])) {
        if (chez == TIGER) vieux = l;                   /* peut-être un autre disque : elle y reste, renommée */
        else if (!lieu(ANCIENNES, true, &vieux)) { e = dirNFErr; break; }
        if (!nom_libre(&l, avant[k], &vieux, apres[k])) { e = dupFNErr; break; }
        if ((e = noter("moved", f->lieu, avant[k], chez, apres[k], 0)) == noErr && (e = deplacer(&l, avant[k], &vieux, apres[k])) == noErr) k++;
    }
    if (!e) e = noter("new", f->lieu, f->nom, 0, 0, f);
    if (!e) {
        BlockMoveData(provisoire, n, provisoire[0] + 1);
        if (!info(&l, 0, n, &c)) e = fnfErr;
        else {
            c.hFileInfo.ioFlFndrInfo.fdType = f->type;
            c.hFileInfo.ioFlFndrInfo.fdCreator = f->createur;
            c.hFileInfo.ioFlFndrInfo.fdFlags = f->drapeaux & ~0x0100;     /* pas encore vu par le Finder */
            c.hFileInfo.ioFlCrDat = f->cree;
            c.hFileInfo.ioFlMdDat = f->modifie;
            c.hFileInfo.ioDirID = l.dir;
            e = PBSetCatInfoSync(&c);
        }
        if (!e && (e = HRename(l.vol, l.dir, provisoire, f->nom)) != noErr) {
            c.hFileInfo.ioFlFndrInfo.fdType = 'CMTt';   /* encore provisoire : reconnu, il pourra partir */
            c.hFileInfo.ioFlFndrInfo.fdCreator = 'CMTi';
            c.hFileInfo.ioDirID = l.dir;
            PBSetCatInfoSync(&c);
        }
    }
    if (e) {                                            /* tout comme avant */
        while (k--) rendre(&vieux, apres[k], &l, avant[k]);
        effacer_provisoire(&l);
    } else
        *change = true;
    FlushVol(0, l.vol);
    return e;
}

/* UX fixer remplace Power Windows : les deux ensemble se gênent. Il va où le Gestionnaire d'extensions met ce qu'il coupe */
static Boolean est_power_windows(const unsigned char *nom, const CInfoPBRec *c)      /* à son créateur, ou à son nom s'il l'a perdu */
{
    Str63 debut;
    BlockMoveData(nom, debut, 14);
    if (debut[0] > 13) debut[0] = 13;
    return !(c->hFileInfo.ioFlAttrib & 0x10) && (c->hFileInfo.ioFlFndrInfo.fdCreator == 'pWin' || EqualString(debut, "\pPower Windows", false, false));
}
static Boolean power_windows_actif(void)
{
    static const short ou[2] = { PANNEAUX, EXTENSIONS };
    short k, i;
    Lieu l;
    CInfoPBRec c;
    Str63 nom;
    for (k = 0; k < 2; k++)
        if (lieu(ou[k], false, &l))
            for (i = 1; info(&l, i, nom, &c); i++) if (est_power_windows(nom, &c)) return true;
    return false;
}
static OSErr power_windows(Boolean *change)
{
    static const short de[2] = { PANNEAUX, EXTENSIONS }, vers[2] = { PANNEAUX_OFF, EXTENSIONS_OFF };
    short k, i, ou_va;
    for (k = 0; k < 2; k++) {
        Lieu a, b;
        CInfoPBRec c;
        Str63 nom, fin;
        OSErr e;
        if (!lieu(de[k], false, &a)) continue;
        for (i = 1; info(&a, i, nom, &c); i++) {
            if (!est_power_windows(nom, &c)) continue;
            ou_va = vers[k];
            if (!lieu(ou_va, true, &b) && !lieu(ou_va = ANCIENNES, true, &b)) return dirNFErr;     /* un système sans « (Disabled) » */
            if (!nom_libre(&a, nom, &b, fin)) return dupFNErr;
            if ((e = noter("moved", de[k], nom, ou_va, fin, 0)) != noErr || (e = deplacer(&a, nom, &b, fin)) != noErr) return e;
            *change = true;
            i--;                                        /* la suite a glissé d'un rang */
        }
    }
    return noErr;
}

static void raison(char *t, OSErr e)                    /* une phrase, puis le numéro pour nous */
{
    enum { P = sizeof(etat) };
    plus(t, e == ABIME ? DIT("its copy, beside this installer, is not whole: open the .sit again with StuffIt Expander", "sa copie, à côté de cet installeur, n'est pas entière : ouvrez à nouveau le .sit avec StuffIt Expander")
        : e == ABSENT ? DIT("its folder, beside this installer, is not whole: open the .sit again", "son dossier, à côté de cet installeur, n'est pas entier : ouvrez à nouveau le .sit")
        : e == RELU ? DIT("what was written does not read back the same: the disk may be failing", "ce qui est écrit ne se relit pas pareil : le disque est peut-être fatigué")
        : e == PLEIN || e == dskFulErr ? DIT("the disk is full", "le disque est plein")
        : e == wPrErr || e == vLckdErr ? DIT("the disk is locked", "le disque est verrouillé")
        : e == fBsyErr || e == opWrErr ? DIT("the file is in use: quit that program first", "le fichier est ouvert : quittez d'abord ce programme")
        : e == -5000 ? DIT("an administrator account is needed for this folder", "il faut un compte administrateur pour ce dossier")     /* Tiger, sous Classic */
        : e == permErr ? DIT("this folder may not be changed from here", "ce dossier ne se laisse pas modifier d'ici")
        : e == dirNFErr ? DIT("its folder cannot be found", "son dossier est introuvable")
        : DIT("Mac OS refused", "Mac OS a refusé"), P);
    if (e < 0) { plus(t, " (", P); plus_n(t, e, P); plus(t, ")", P); }
}

static long besoin(void)                                /* octets à écrire pour ce qui est coché */
{
    long n = 0;
    short i;
    for (i = 0; i < tete.nfichiers; i++) {
        const short p = partie(fichiers[i].partie);
        if (p < tete.nparties && coche[p]) n += fichiers[i].n[0] + fichiers[i].n[1] + 16384;   /* les blocs entamés */
    }
    return n;
}
static Boolean assez_de_place(void)
{
    HParamBlockRec p;
    Lieu l;
    if (FindFolder((short)0x8000, 'macs', false, &l.vol, &l.dir)) return true;
    memset(&p, 0, sizeof(p));
    p.volumeParam.ioVRefNum = l.vol;
    return PBHGetVInfoSync(&p) || (unsigned long)(unsigned short)p.volumeParam.ioVFrBlk >= (unsigned long)besoin() / p.volumeParam.ioVAlBlkSiz + 1;
}

static void dessiner_etat(void);

/* Le dossier « Classic Mac Tools » d'Applications porte l'icône de ce qu'on y pose sur ce Mac : M68K ou PPC (Alex, 30 déc. ;
   c4). La ressource 'CMTf' 1 ou 2 est la fourche entière du fichier « Icon » + retour, mise là par faire_installeur.py. Une
   icône que quelqu'un a choisie reste. Un échec ne se dit pas : ce n'est qu'une image */
static const unsigned char icone_nom[] = "\pIcon\r";
static void drapeau_du_dossier(const Lieu *l, Boolean mis)
{
    CInfoPBRec c;
    Str63 n;
    if (!info(l, -1, n, &c)) return;
    if (mis) c.dirInfo.ioDrUsrWds.frFlags |= 0x0400;    /* il a son icône */
    else c.dirInfo.ioDrUsrWds.frFlags &= ~0x0400;
    c.dirInfo.ioDrDirID = c.dirInfo.ioDrParID;          /* pour l'écrire : son nom, dans son parent */
    PBSetCatInfoSync(&c);
    FlushVol(0, l->vol);
}
static void habiller(void)
{
    Lieu l;
    CInfoPBRec c;
    Str63 n;
    Handle h;
    short rn;
    long k;
    OSErr e;
    BlockMoveData(icone_nom, n, icone_nom[0] + 1);
    if (!lieu(OUTILS, false, &l) || info(&l, 0, n, &c) || !(h = GetResource('CMTf', ppc ? 2 : 1))) return;
    if (noter("icon", OUTILS, 0, 0, 0, 0) || HCreate(l.vol, l.dir, icone_nom, 'MACS', 'icon')) return;
    k = GetHandleSize(h);
    HLock(h);
    if ((e = HOpenRF(l.vol, l.dir, icone_nom, fsRdWrPerm, &rn)) == noErr) {
        e = FSWrite(rn, &k, *h);
        if (FSClose(rn) && !e) e = ioErr;
    }
    HUnlock(h);
    if (e || !info(&l, 0, n, &c)) { HDelete(l.vol, l.dir, icone_nom); return; }
    c.hFileInfo.ioFlFndrInfo.fdFlags |= 0x4000;         /* invisible */
    c.hFileInfo.ioDirID = l.dir;
    PBSetCatInfoSync(&c);
    drapeau_du_dossier(&l, true);
}
/* La nôtre, encore ? Relue ; sans ses octets 16 à 255, où Mac OS 8.1 écrit. Celle d'un autre reste, et le dossier avec */
static OSErr deshabiller(const Lieu *l)
{
    short k, rn;
    long n = TAMPON;
    OSErr e = HOpenRF(l->vol, l->dir, icone_nom, fsRdPerm, &rn);
    if (e) return e == fnfErr ? noErr : e;
    e = FSRead(rn, &n, tampon);
    FSClose(rn);
    if (e && e != eofErr) return e;
    for (k = 1; k <= 2; k++) {
        Handle h = GetResource('CMTf', k);
        if (!h || GetHandleSize(h) != n || memcmp(*h, tampon, 16) || memcmp(*h + 256, tampon + 256, n - 256)) continue;
        if ((e = HDelete(l->vol, l->dir, icone_nom)) == noErr) drapeau_du_dossier(l, false);
        return e;
    }
    return noErr;
}

static void installer(void)
{
    enum { P = sizeof(etat) };
    short i, p, poses = 0;
    Boolean ux = false;
    OSErr e = assez_de_place() ? noErr : PLEIN;
    etat[0] = 0;
    themes_vus = 0;
    if (e) { plus(etat, DIT("Nothing was changed: ", "Rien n'a été changé : "), P); raison(etat, e); plus(etat, ".", P); return; }
    for (p = 0; p < tete.nparties; p++) {
        Boolean change = false;
        if (!coche[p]) continue;
        etat[0] = 0; plus_p(etat, parties[p].nom, P); plus(etat, "...", P); dessiner_etat();
        for (i = 0; i < tete.nfichiers && !e; i++)
            if (fichiers[i].partie == parties[p].code) e = poser(&fichiers[i], &change);
        etat[0] = 0;
        if (e) {
            plus_p(etat, parties[p].nom, P); plus(etat, DIT(" is not installed: ", " n'est pas installé : "), P);
            raison(etat, e); plus(etat, DIT(". Nothing was lost.", ". Rien n'est perdu."), P);
            if (parties[p].code == 'clpr')              /* un compte ordinaire n'écrit pas dans Applications de Tiger (labo de PP) : dire quoi faire */
                plus(etat, DIT(" Its folder, beside this installer, works from where it is.", " Son dossier, à côté de cet installeur, marche d'où il est."), P);
            return;
        }
        if (parties[p].code == 'uxfx') {
            e = power_windows(&change);
            ux = change;
            if (e) {
                plus(etat, DIT("UX fixer is installed, but Power Windows is still there: take it out of the Control Panels. The reason: ",
                    "UX fixer est installé, mais Power Windows est encore là : ôtez-le des Tableaux de bord. La raison : "), P);
                raison(etat, e); plus(etat, ".", P);
                return;
            }
        }
        poses += change;
    }
    if (poses) habiller();
    etat[0] = 0;
    if (!poses) plus(etat, DIT("All of it was there already.", "Tout y était déjà."), P);
    else {
        plus(etat, DIT("Installed.", "C'est installé."), P);
        if (ux) plus(etat, classic ? DIT(" UX fixer works from Classic's next start (System Preferences, Classic, Restart).",
                " UX fixer agira au prochain démarrage de Classic (Préférences Système, Classic, Redémarrer).")
            : DIT(" UX fixer works from the next start.", " UX fixer agira au prochain démarrage."), P);
    }
    etape = ux && !classic ? REDEMARRER : FAIT;
}

/* ------------------------------------------------------------ tout retirer : la note, à l'envers */

static short mot(const char *t) { short k; for (k = 0; k < NLIEUX && strcmp(t, mots[k]); k++) ; return k; }

static OSErr a_la_corbeille(const Lieu *l, const unsigned char *nom)     /* rien n'est effacé */
{
    Lieu c;
    Str63 n;
    OSErr e = FindFolder(l->vol, 'trsh', true, &c.vol, &c.dir);
    return e ? e : nom_libre(l, nom, &c, n) ? deplacer(l, nom, &c, n) : dupFNErr;
}

static u32 nombre(const char *t)                        /* (« - » : les notes de la première c1, qui écrivait ses dates avec un signe) */
{
    const Boolean moins = *t == '-';
    u32 n = 0;
    for (t += moins; *t >= '0' && *t <= '9'; t++) n = n * 10 + (*t - '0');
    return moins ? 0 - n : n;
}

/* Le fichier noté, ou un autre du même nom ? Sa date de création le dit ; HFS+ la compte en heure universelle : lue après un
   changement d'heure, elle a glissé d'une heure juste. Un disque qui ne la garde pas : ses longueurs */
static Boolean a_nous(const CInfoPBRec *c, char *const *m)
{
    int d = (int)((u32)c->hFileInfo.ioFlCrDat - nombre(m[3]));
    if (d < 0) d = -d;
    return (d <= 26 * 3600L && d % 900 == 0) || ((u32)c->hFileInfo.ioFlLgLen == nombre(m[4]) && (u32)c->hFileInfo.ioFlRLgLen == nombre(m[5]));
}

static OSErr defaire(char *ligne, Boolean *ux)          /* une ligne de la note ; rien à faire = c'est fait */
{
    char *m[6], *p = ligne;
    short n = 0, k, k2;
    Str63 nom, nom2;
    Lieu l, l2;
    CInfoPBRec c;
    while (n < 6) {
        m[n++] = p;
        while (*p && *p != '\t') p++;
        if (!*p) break;
        *p++ = 0;
    }
    if (n < 2 || (k = mot(m[1])) == NLIEUX || !lieu(k, false, &l)) return noErr;
    if (!strcmp(m[0], "folder")) {                      /* HDelete refuse un dossier qui n'est pas vide : il reste */
        OSErr e = info(&l, -1, nom, &c) ? HDelete(l.vol, c.dirInfo.ioDrParID, nom) : noErr;
        themes_vus = 0;
        return e == fBsyErr ? noErr : e;
    }
    if (!strcmp(m[0], "icon")) return deshabiller(&l);
    if (n < 3 || strlen(m[2]) > 31) return noErr;
    c2p(m[2], nom);
    if (!strcmp(m[0], "new")) {
        if (n < 6 || !info(&l, 0, nom, &c) || (c.hFileInfo.ioFlAttrib & 0x10) || !a_nous(&c, m)) return noErr;
        if (k == PANNEAUX) *ux = true;
        return a_la_corbeille(&l, nom);
    }
    if (strcmp(m[0], "moved") || n < 5 || strlen(m[4]) > 31 || (k2 = mot(m[3])) == NLIEUX || !lieu(k2, false, &l2)) return noErr;
    c2p(m[4], nom2);
    if (!info(&l2, 0, nom2, &c)) return noErr;
    if (k == PANNEAUX || k == EXTENSIONS) *ux = true;
    return rendre(&l2, nom2, &l, nom);
}

static void retirer(void)
{
    enum { P = sizeof(etat) };
    char *t = note_lire(), *fin;
    Boolean ux = false;
    OSErr e = noErr, x;
    Lieu l;
    etat[0] = 0;
    themes_vus = 0;
    if (!t) { plus(etat, DIT("There is not enough memory.", "Il n'y a pas assez de mémoire."), P); return; }
    for (fin = t + strlen(t); fin > t; ) {              /* la dernière ligne d'abord */
        char *d, copie[200] = "";
        while (fin > t && fin[-1] == '\r') fin--;
        *fin = 0;
        for (d = fin; d > t && d[-1] != '\r'; d--) ;
        if (d == t) break;                              /* la première ligne dit ce qu'est ce fichier */
        plus(copie, d, sizeof(copie));
        if ((x = defaire(copie, &ux)) != noErr) e = x;
        fin = d;
    }
    DisposePtr(t);
    if (!e && note_lieu(&l)) {                          /* une erreur : la note reste, entière ; la relire est sans danger */
        e = HDelete(l.vol, l.dir, note_nom);
        FlushVol(0, l.vol);
    }
    if (!e) note_faite = false;
    plus(etat, e ? DIT("Not all could be put back: ", "Tout n'a pas pu être remis : ") : DIT("All is as it was before; what was installed is in the Trash.",
        "Tout est comme avant ; ce qui était installé est dans la Corbeille."), P);
    if (e) { raison(etat, e); plus(etat, DIT(". Try Remove All again.", ". Refaites « Tout retirer »."), P); }
    etape = e ? AVANT : ux && !classic ? REDEMARRER : FAIT;
}

/* ------------------------------------------------------------ ce qui va sur ce Mac */

static Boolean kaleidoscope(void)                       /* son tableau de bord, reconnu à son créateur (en français : « Kaléidoscope »), ou ses thèmes */
{
    Lieu l;
    CInfoPBRec c;
    Str63 nom;
    short i;
    if (lieu(PANNEAUX, false, &l))
        for (i = 1; info(&l, i, nom, &c); i++)
            if (!(c.hFileInfo.ioFlAttrib & 0x10) && c.hFileInfo.ioFlFndrInfo.fdCreator == 'Acid') return true;
    return lieu(THEMES, false, &l);
}

static const char *pourquoi_pas(OSType code)
{
    Lieu l;
    const long il_faut = code == 'icnz' ? 0x0900 : code == 'uxfx' || code == 'plum' || code == 'plwb' ? 0x0850 : 0x0810;
    if (il_faut >= 0x0850 && !ppc) return DIT("For a PowerPC with Mac OS 8.5 or later.", "Pour un PowerPC, avec Mac OS 8.5 ou plus récent.");
    if (systeme < il_faut) return il_faut == 0x0900 ? DIT("For Mac OS 9.", "Pour Mac OS 9.") : il_faut == 0x0850 ? DIT("For Mac OS 8.5 or later.", "Pour Mac OS 8.5 ou plus récent.")
        : DIT("For Mac OS 8.1 or later.", "Pour Mac OS 8.1 ou plus récent.");
    if (!source(partie(code), &l)) return DIT("Not here: keep its folder beside this installer.", "Absent : gardez son dossier à côté de cet installeur.");
    if (code == 'uxfx' && !lieu(PANNEAUX, false, &l)) return DIT("The Control Panels folder is not found.", "Le dossier Tableaux de bord est introuvable.");
    if (code == 'grey' && !kaleidoscope()) return DIT("For Kaleidoscope 2, which is not here.", "Pour Kaleidoscope 2, qui n'est pas ici.");
    if (code == 'clpr' && !classic) return DIT("For Classic, in Mac OS X Tiger.", "Pour Classic, dans Mac OS X Tiger.");
    if (code == 'clpr' && !tiger(&l)) return DIT("The disk of Mac OS X is not found.", "Le disque de Mac OS X est introuvable.");
    return 0;
}

/* Un tableau de bord qu'on ouvre change de taille : Mac OS et lui y écrivent (labo de SSS : l'installeur le recochait, et le
   rangeait parmi les anciens). Sa date de création dit encore que c'est cette version : chaque tirage a la sienne */
static Boolean ouvert_depuis(const Lieu *l, const Fichier *f)
{
    CInfoPBRec c;
    Str63 n;
    int d;
    BlockMoveData(f->nom, n, f->nom[0] + 1);
    if (f->lieu != PANNEAUX || !info(l, 0, n, &c) || (c.hFileInfo.ioFlAttrib & 0x10) || c.hFileInfo.ioFlFndrInfo.fdType != f->type
        || c.hFileInfo.ioFlFndrInfo.fdCreator != f->createur || c.hFileInfo.ioFlRLgLen < f->n[1] / 2) return false;
    d = (int)((u32)c.hFileInfo.ioFlCrDat - f->cree);
    return (d < 0 ? -d : d) <= 26 * 3600L && d % 900 == 0;   /* (HFS+ la compte en heure universelle : voir a_nous) */
}

static void regarder(Boolean cocher)
{
    short p, i;
    themes_vus = 0;
    for (p = 0; p < tete.nparties; p++) {
        short vus = 0, la = 0;
        refus[p] = pourquoi_pas(parties[p].code);
        for (i = 0; i < tete.nfichiers; i++) {
            Lieu l;
            if (fichiers[i].partie != parties[p].code || fichiers[i].lieu == GUIDES) continue;
            vus++;
            la += lieu(fichiers[i].lieu, false, &l) && (pareil(&l, &fichiers[i], false) || ouvert_depuis(&l, &fichiers[i]));
        }
        ici[p] = vus && la == vus && !(parties[p].code == 'uxfx' && power_windows_actif());     /* là, mais Power Windows aussi : encore à faire (c3) */
        if (cocher || refus[p] || ici[p]) coche[p] = etape == AVANT && !refus[p] && !ici[p];       /* ce qui est installé n'est plus coché */
    }
}

static void nom_du_dossier(const Lieu *l, char *t, short place)
{
    CInfoPBRec c;
    Str63 n;
    if (info(l, -1, n, &c)) plus_p(t, n, place);
}

/* La deuxième ligne d'une partie : la raison d'un refus, ou ce qui va se passer */
static void ligne(short p, char *t, short place)
{
    short i;
    t[0] = 0;
    if (refus[p]) { plus(t, refus[p], place); return; }
    if (ici[p]) { plus(t, DIT("Installed.", "Installé."), place); return; }
    for (i = 0; i < tete.nfichiers; i++) {
        const Fichier *f = &fichiers[i];
        Str63 vieux;
        Lieu l;
        if (f->partie != parties[p].code || f->lieu == GUIDES) continue;
        if (f->partie == 'uxfx' && lieu(f->lieu, false, &l) && (pareil(&l, f, false) || ouvert_depuis(&l, f))) {        /* là, mais voir regarder() */
            plus(t, DIT("Installed. Power Windows, still on, will be turned off.", "Installé. Power Windows, encore actif, sera désactivé."), place);
            return;
        }
        plus(t, DIT("Goes to: ", "Va dans : "), place);
        if (f->lieu != OUTILS && lieu(f->lieu, false, &l)) nom_du_dossier(&l, t, place);       /* le nom qu'il a sur ce Mac */
        else plus(t, mots[f->lieu], place);
        if (f->lieu == TIGER) plus(t, DIT(", of Mac OS X", ", de Mac OS X"), place);
        if (lieu(f->lieu, false, &l) && ancienne(&l, f, vieux)) {
            plus(t, DIT("; \"", " ; « "), place); plus_p(t, vieux, place); plus(t, f->lieu == TIGER ? DIT("\" is kept, renamed", " » est gardé, renommé") : DIT("\" is kept in Old versions", " » est gardé dans Old versions"), place);
        }
        return;
    }
}

/* ------------------------------------------------------------ la fenêtre */

enum { LARGE = 592, HAUT = 58, RANG = 34, BAS = 98, BOUTON = 100, TEXTE = 204 };

static short hauteur(void) { return HAUT + tete.nparties * RANG + BAS; }
static void texte(short x, short y, const char *c) { MoveTo(x, y); DrawText((Ptr)c, 0, strlen(c)); }

static void dessiner_etat(void)
{
    Rect r;
    SetRect(&r, 16, hauteur() - BAS + 8, LARGE - 16, hauteur() - 46);
    TextFont(1); TextSize(10); TextFace(0);
    EraseRect(&r);
    TETextBox(etat, strlen(etat), &r, 0);
}

static void dessiner(void)
{
    static const RGBColor noir = { 0, 0, 0 }, gris = { 0x7777, 0x7777, 0x7777 };
    char t[200] = "";
    short p;
    EraseRect(&fen->portRect);
    TextFont(1); TextSize(12); TextFace(bold);
    plus(t, "Classic Mac Tools ", sizeof(t)); plus_p(t, tete.numero, sizeof(t));
    texte(16, 22, t);
    TextSize(10); TextFace(0);
    t[0] = 0; plus(t, DIT("This Mac: ", "Ce Mac : "), sizeof(t)); plus(t, ou, sizeof(t));
    texte(16, 38, t);
    MoveTo(16, HAUT - 10); LineTo(LARGE - 17, HAUT - 10);
    for (p = 0; p < tete.nparties; p++) {
        const short y = HAUT + p * RANG;
        unsigned k;
        for (k = 0; k < sizeof(connues) / sizeof(connues[0]); k++)
            if (connues[k].code == parties[p].code) {
                if (refus[p]) RGBForeColor((RGBColor *)&gris);
                texte(TEXTE, y + 11, connues[k].quoi[francais_]);
            }
        RGBForeColor((RGBColor *)&gris);
        ligne(p, t, sizeof(t));
        texte(TEXTE, y + 24, t);
        RGBForeColor((RGBColor *)&noir);
    }
    dessiner_etat();
    DrawControls(fen);
    if ((*bouton[INSTALLER])->contrlHilite != 255) {    /* le bouton de Retour */
        Rect b = (*bouton[INSTALLER])->contrlRect;
        PenSize(3, 3);
        InsetRect(&b, -4, -4);
        FrameRoundRect(&b, 16, 16);
        PenNormal();
    }
}

static void titre(short b, const char *t) { Str63 s; c2p(t, s); SetControlTitle(bouton[b], s); }

static void montrer(void)                               /* cases et boutons, d'après l'étape */
{
    short p, n = 0;
    for (p = 0; p < tete.nparties; p++) {
        SetControlValue(cases[p], coche[p]);
        HiliteControl(cases[p], refus[p] || etape != AVANT ? 255 : 0);
        n += coche[p];
    }
    /* Cachés pendant qu'ils changent de nom, puis montrés : ils se redessinent en entier. (Labo de SSS, 9.0.4 avec
       Kaleidoscope : renommé à vue, celui du milieu restait sans titre.) */
    for (p = 0; p < 3; p++) HideControl(bouton[p]);
    titre(INSTALLER, etape == AVANT ? DIT("Install", "Installer") : etape == FAIT ? DIT("Quit", "Quitter") : DIT("Restart", "Redémarrer"));
    titre(ANNULER, etape == REDEMARRER ? DIT("Later", "Plus tard") : DIT("Cancel", "Annuler"));
    HiliteControl(bouton[INSTALLER], etape == AVANT && !n ? 255 : 0);
    HiliteControl(bouton[RETIRER], etape == AVANT && note_faite ? 0 : 255);
    for (p = 0; p < 3; p++) if (p != ANNULER || etape != FAIT) ShowControl(bouton[p]);
    InvalRect(&fen->portRect);
}

static void redemarrer(OSType quoi)                     /* par le Finder : il fait quitter les programmes, qui demandent d'enregistrer ; 'rest', ou 'shut' : éteindre */
{
    static const OSType finder = 'MACS';
    AEDesc a;
    AppleEvent ae, r;
    OSErr e = AECreateDesc(typeApplSignature, &finder, 4, &a);
    if (!e && (e = AECreateAppleEvent('FNDR', quoi, &a, -1, 0, &ae)) == noErr) {
        e = AESend(&ae, &r, kAENoReply, 0, kAEDefaultTimeout, 0, 0);
        AEDisposeDesc(&ae);
    }
    if (!e) { fini = true; return; }
    etat[0] = 0;
    plus(etat, DIT("Choose Restart in the Finder's Special menu.", "Choisissez Redémarrer dans le menu Spécial du Finder."), sizeof(etat));
    dessiner_etat();
}

static void appuyer(short b)
{
    if ((*bouton[b])->contrlHilite == 255) return;
    if (b == ANNULER || (b == INSTALLER && etape == FAIT)) { fini = true; return; }
    if (b == INSTALLER && etape == REDEMARRER) { redemarrer('rest'); return; }
    SetCursor(*GetCursor(4 /* la montre */));
    if (b == INSTALLER) installer(); else retirer();
    regarder(etape != AVANT);
    montrer();
    InitCursor();
}

/* ------------------------------------------------------------ le compte rendu, pour les labos et pour Alex */

enum { RAPPORT = 12000 };

static void chemin(const Lieu *l, char *t)
{
    Lieu x = *l;
    char c[300] = "", d[300];
    short k;
    for (k = 0; k < 12; k++) {
        CInfoPBRec i;
        Str63 n;
        if (!info(&x, -1, n, &i)) break;
        strcpy(d, c); c[0] = 0;
        plus_p(c, n, sizeof(c)); plus(c, ":", sizeof(c)); plus(c, d, sizeof(c));
        if (x.dir == 2) break;
        x.dir = i.dirInfo.ioDrParID;
    }
    plus(t, c, RAPPORT);
}

static char *rapport(void)
{
    char *t = (char *)NewPtrClear(RAPPORT), s[200], *n;
    short k, p;
    Lieu l;
    if (!t) return 0;
    plus(t, "Classic Mac Tools ", RAPPORT); plus_p(t, tete.numero, RAPPORT); plus(t, "\r", RAPPORT);
    if (tout_seul) plus(t, rate ? "result = failed\r" : "result = done\r", RAPPORT);
    plus(t, ou, RAPPORT); plus(t, "\r\r", RAPPORT);
    for (k = 0; k < NLIEUX; k++) {
        plus(t, mots[k], RAPPORT); plus(t, " = ", RAPPORT);
        if (lieu(k, false, &l)) chemin(&l, t); else plus(t, "-", RAPPORT);
        plus(t, "\r", RAPPORT);
    }
    for (p = 0; p < tete.nparties; p++) {
        plus(t, coche[p] ? "\rx " : "\ro ", RAPPORT); plus_p(t, parties[p].nom, RAPPORT); plus(t, ": ", RAPPORT);
        ligne(p, s, sizeof(s)); plus(t, s, RAPPORT);
    }
    plus(t, "\r\r", RAPPORT); plus(t, etat, RAPPORT); plus(t, "\r\r", RAPPORT);
    if ((n = note_lire()) != 0) { plus(t, n, RAPPORT); DisposePtr(n); }
    return t;
}

static void copier_rapport(void)
{
    char *t = rapport();
    if (!t) return;
    ZeroScrap();
    PutScrap(strlen(t), 'TEXT', t);
    DisposePtr(t);
}

static void enregistrer_rapport(void)                   /* dossier « debug » d'un dossier partagé, sinon le bureau */
{
    Lieu l = { 0, 0 }, r;
    Str63 nom = "\pInstaller-report.txt", n;
    char *t = rapport();
    short v, rn;
    OSErr e = memFullErr;
    if (tout_seul) l = chez_nous;
    for (v = 1; !l.dir; v++) {
        HParamBlockRec p;
        memset(&p, 0, sizeof(p));
        p.volumeParam.ioVolIndex = v;
        if (PBHGetVInfoSync(&p)) break;
        r.vol = p.volumeParam.ioVRefNum; r.dir = 2;
        dossier(&r, "debug", &l);
    }
    if (!l.dir) FindFolder((short)0x8000, 'desk', true, &l.vol, &l.dir);
    if (t) {
        long k = strlen(t);
        CInfoPBRec c;
        for (v = 2; v < 100 && info(&l, 0, nom, &c); v++) {     /* jamais par-dessus un autre */
            char s[40] = "Installer-report ";
            plus_n(s, v, sizeof(s)); plus(s, ".txt", sizeof(s));
            c2p(s, nom);
        }
        if ((e = HCreate(l.vol, l.dir, nom, 'ttxt', 'TEXT')) == noErr && (e = HOpen(l.vol, l.dir, nom, fsRdWrPerm, &rn)) == noErr) {
            e = FSWrite(rn, &k, t);
            FSClose(rn);
        }
        FlushVol(0, l.vol);
        DisposePtr(t);
    }
    if (e && tout_seul) { tout_seul = false; enregistrer_rapport(); return; }      /* un disque verrouillé : où l'on peut */
    etat[0] = 0;
    if (e) { plus(etat, DIT("The report is not written: ", "Le compte rendu n'est pas écrit : "), sizeof(etat)); raison(etat, e); }
    else {
        CInfoPBRec c;
        plus(etat, DIT("Report: ", "Compte rendu : "), sizeof(etat)); plus_p(etat, nom, sizeof(etat));
        if (info(&l, -1, n, &c)) { plus(etat, DIT(", in ", ", dans "), sizeof(etat)); plus_p(etat, n, sizeof(etat)); }
        plus(etat, ".", sizeof(etat));
    }
    dessiner_etat();
}

/* ------------------------------------------------------------ sans personne */

static void sans_personne(void)
{
    char t[256];
    long n = sizeof(t) - 1, k;
    short rn;
    if (HOpen(chez_nous.vol, chez_nous.dir, "\pInstaller orders", fsRdPerm, &rn)) return;
    FSRead(rn, &n, t);                                  /* un texte court : la fin du fichier n'est pas une erreur ; n dit ce qui est lu */
    FSClose(rn);
    for (k = 0; k < n; k++) if (t[k] >= 'A' && t[k] <= 'Z') t[k] += 32;
    t[n] = 0;
    if (!strstr(t, "install") && !strstr(t, "remove")) return;
    tout_seul = true;
    dessiner();
    if (!strstr(t, "remove")) { installer(); rate = etape == AVANT; }
    else if (note_faite) { retirer(); rate = etape == AVANT; }
    regarder(etape != AVANT);
    montrer();
    enregistrer_rapport();
    if (strstr(t, "shut down")) redemarrer('shut');
    else if (strstr(t, "restart")) redemarrer('rest');
    fini = true;
}

/* ------------------------------------------------------------ menus, démarrage */

static void menu(long choix)
{
    const short m = choix >> 16, i = choix & 0xffff;
    if (m == 128 && i == 1) {
        Str255 a, b;
        c2p(DIT("Tools for Mac OS 8.1 to 9.2.2 and Classic. Nothing is overwritten or deleted.",
            "Des outils pour Mac OS 8.1 à 9.2.2 et Classic. Rien n'est écrasé ni effacé."), a);
        c2p(DIT("Alexandre Lollini, 2026, with Claude. This installer: free software, GNU GPL 2 or later.",
            "Alexandre Lollini, 2026, avec Claude. Cet installeur : logiciel libre, GNU GPL 2 ou suivante."), b);
        ParamText(a, b, tete.numero, "\p");
        Alert(128, 0);
    } else if (m == 128) { Str255 n; GetMenuItemText(GetMenuHandle(128), i, n); OpenDeskAcc(n); }
    else if (m == 129 && i == 1) enregistrer_rapport();
    else if (m == 129) fini = true;
    else if (m == 130 && i == 4) copier_rapport();
    HiliteMenu(0);
}

static pascal OSErr ae_quitter(const AppleEvent *e, AppleEvent *r, long x) { fini = true; return noErr; }
static pascal OSErr ae_autre(const AppleEvent *e, AppleEvent *r, long x) { return noErr; }
static pascal OSErr ae_depot(const AppleEvent *e, AppleEvent *r, long x)     /* UX guidelines, 6 : refusé, avec la raison */
{
    etat[0] = 0;
    plus(etat, DIT("Nothing is to be dropped here: this installer takes what is in the folders beside it.", "Il n'y a rien à déposer ici : l'installeur prend ce qui est dans les dossiers à côté de lui."), sizeof(etat));
    if (fen) dessiner_etat();
    return noErr;
}

static void machine(void)                               /* où sommes-nous, et en quelle langue ? */
{
    long r = GetScriptManagerVariable(40 /* smRegionCode */);
    const char *s = 0;
    short i;
    francais_ = r == 1 || r == 6 || r == 11 || r == 18 || r == 98;       /* France, Belgique, Canada, Suisse */
#ifdef FRANCAIS
    francais_ = FRANCAIS;                               /* (essais) */
#endif
    systeme = !Gestalt('sysv', &r) ? r : 0;
    ppc = !Gestalt('sysa', &r) && r == 2;
    classic = !Gestalt('bbox', &r) && (r & 1);
#ifdef FEINT_PPC
    ppc = 1;                                            /* (essais : Executor se dit 68k) */
#endif
    ou[0] = 0;
    plus(ou, "Mac OS ", sizeof(ou)); plus_n(ou, (systeme >> 12) * 10 + (systeme >> 8 & 15), sizeof(ou)); plus(ou, ".", sizeof(ou)); plus_n(ou, systeme >> 4 & 15, sizeof(ou));
    if (systeme & 15) { plus(ou, ".", sizeof(ou)); plus_n(ou, systeme & 15, sizeof(ou)); }
    if (!Gestalt('SSSi', &r) && r) s = (const char *)r;                   /* nos émulateurs : une ligne qui commence par leur nom */
    if (s) {
        plus(ou, DIT(" in ", " dans "), sizeof(ou));
        for (i = 0; s[i] && !(s[i] == ' ' && s[i + 1] == ';') && i < 40; i++) { const char c[2] = { s[i], 0 }; plus(ou, c, sizeof(ou)); }
    } else if (classic) plus(ou, DIT(" in Classic", " dans Classic"), sizeof(ou));
    plus(ou, ppc ? ", PowerPC" : ", 68k", sizeof(ou));
}

static Boolean lire_liste(void)                         /* dans notre propre fourche de données : le fichier d'où viennent nos ressources */
{
    FCBPBRec p;
    Str63 nom;
    long n = sizeof(tete), k;
    short rn, i;
    Boolean bon;
    const short pas_ici = ppc && systeme >= 0x0850 ? POUR_68K : POUR_PPC;     /* GaiaBench pour PowerPC veut Mac OS 8.5 */
    memset(&p, 0, sizeof(p));
    p.ioNamePtr = nom;
    p.ioRefNum = CurResFile();
    if (PBGetFCBInfoSync(&p) || HOpen(p.ioFCBVRefNum, p.ioFCBParID, nom, fsRdPerm, &rn)) return false;
    chez_nous.vol = p.ioFCBVRefNum;
    chez_nous.dir = p.ioFCBParID;
    if (FSRead(rn, &n, &tete) || tete.marque != 'CMT2' || tete.nparties > PARTIES) { FSClose(rn); return false; }
    k = tete.nparties * sizeof(Partie);
    n = tete.nfichiers * sizeof(Fichier);
    parties = (Partie *)NewPtr(k);
    fichiers = (Fichier *)NewPtr(n);
    tampon = NewPtr(TAMPON);
    bon = parties && fichiers && tampon && !FSRead(rn, &k, parties) && !FSRead(rn, &n, fichiers);
    FSClose(rn);
    for (n = i = 0; bon && i < tete.nfichiers; i++)     /* ceux de l'autre processeur : oubliés */
        if (!(fichiers[i].lieu & pas_ici)) { fichiers[n] = fichiers[i]; fichiers[n++].lieu &= 255; }
    tete.nfichiers = n;
    return bon;
}

static void fenetre(void)
{
    static const RGBColor gris = { 0xdddd, 0xdddd, 0xdddd };
    Rect r;
    short i, y;
    SetRect(&r, 0, 0, LARGE, hauteur());
    y = (qd.screenBits.bounds.bottom - 40 - hauteur()) / 3 + 40;
    OffsetRect(&r, (qd.screenBits.bounds.right - LARGE) / 2, y < 42 ? 42 : y);
    fen = NewCWindow(0, &r, "\pClassic Mac Tools", false, noGrowDocProc, (WindowPtr)-1, true, 0);
    SetPort(fen);
    RGBBackColor((RGBColor *)&gris);
    for (i = 0; i < tete.nparties; i++) {
        SetRect(&r, 14, HAUT + i * RANG - 1, TEXTE - 6, HAUT + i * RANG + 17);
        cases[i] = NewControl(fen, &r, parties[i].nom, true, 0, 0, 1, checkBoxProc, 0);
    }
    for (i = 0; i < 3; i++) {                           /* ce qui défait est à part, à gauche */
        const short x = i == RETIRER ? 16 : i == ANNULER ? LARGE - 20 - 2 * BOUTON - 16 : LARGE - 20 - BOUTON;
        SetRect(&r, x, hauteur() - 34, x + BOUTON + (i == RETIRER ? 10 : 0), hauteur() - 14);
        bouton[i] = NewControl(fen, &r, "\p", true, 0, 0, 1, pushButProc, 0);
    }
    titre(RETIRER, DIT("Remove All", "Tout retirer"));
}

static void clic(EventRecord *e)
{
    WindowPtr w;
    ControlHandle c;
    Point p = e->where;
    short i;
    switch (FindWindow(e->where, &w)) {
    case inMenuBar: menu(MenuSelect(e->where)); break;
    case inSysWindow: SystemClick(e, w); break;
    case inDrag: { Rect tout = qd.screenBits.bounds; DragWindow(w, e->where, &tout); break; }
    case inGoAway: if (TrackGoAway(w, e->where)) fini = true; break;
    case inContent:
        if (w != FrontWindow()) { SelectWindow(w); break; }     /* le premier clic ne fait que l'amener devant */
        GlobalToLocal(&p);
        if (!FindControl(p, w, &c) || !TrackControl(c, p, 0)) break;
        for (i = 0; i < 3; i++) if (c == bouton[i]) { appuyer(i); return; }
        for (i = 0; i < tete.nparties; i++) if (c == cases[i]) { coche[i] = !coche[i]; montrer(); }
    }
}

int main(void)
{
    MenuHandle m;
    InitGraf(&qd.thePort); InitFonts(); InitWindows(); InitMenus(); TEInit(); InitDialogs(0); InitCursor();
    machine();
    faire_table();
    m = NewMenu(128, "\001\024");
    AppendMenu(m, francais_ ? "\pÀ propos de Classic Mac Tools…;(-" : "\pAbout Classic Mac Tools…;(-");
    AppendResMenu(m, 'DRVR'); InsertMenu(m, 0);
    m = NewMenu(129, francais_ ? "\pFichier" : "\pFile");
    AppendMenu(m, francais_ ? "\pEnregistrer le compte rendu/S;(-;Fermer/W;Quitter/Q" : "\pSave Report/S;(-;Close/W;Quit/Q"); InsertMenu(m, 0);
    m = NewMenu(130, francais_ ? "\pÉdition" : "\pEdit");
    AppendMenu(m, francais_ ? "\p(Annuler/Z;(-;(Couper/X;Copier le compte rendu/C;(Coller/V" : "\p(Undo/Z;(-;(Cut/X;Copy Report/C;(Paste/V"); InsertMenu(m, 0);
    DrawMenuBar();
    AEInstallEventHandler('aevt', 'quit', NewAEEventHandlerUPP(ae_quitter), 0, false);
    AEInstallEventHandler('aevt', 'oapp', NewAEEventHandlerUPP(ae_autre), 0, false);
    AEInstallEventHandler('aevt', 'odoc', NewAEEventHandlerUPP(ae_depot), 0, false);
    if (!lire_liste()) {
        Str255 a;
        c2p(DIT("This installer is not whole. Download it again, and open the archive on this Mac with StuffIt Expander.",
            "Cet installeur n'est pas entier. Téléchargez-le à nouveau, et ouvrez l'archive sur ce Mac avec StuffIt Expander."), a);
        ParamText(a, "\p", "\p", "\p");
        Alert(128, 0);
        return 0;
    }
    { char *t = note_lire(); note_faite = t != 0; if (t) DisposePtr(t); }
    regarder(true);
    fenetre();
    montrer();
    ShowWindow(fen);
    sans_personne();
    while (!fini) {
        EventRecord e;
        if (!WaitNextEvent(everyEvent, &e, 60, 0)) continue;
        SetPort(fen);                                   /* une retouche du système peut en laisser un autre (labo de SSS) */
        switch (e.what) {
        case mouseDown: clic(&e); break;
        case keyDown: {
            const char k = e.message & 255;
            if (e.modifiers & cmdKey) { if (k == '.') appuyer(ANNULER); else menu(MenuKey(k)); }
            else if (k == '\r' || k == 3) appuyer(INSTALLER);
            else if (k == 27) fini = true;
            break; }
        case updateEvt: BeginUpdate(fen); dessiner(); EndUpdate(fen); break;
        case kHighLevelEvent: AEProcessAppleEvent(&e); break;
        }
    }
    return 0;
}
