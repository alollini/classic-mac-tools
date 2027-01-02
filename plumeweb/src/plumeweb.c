/* plumeweb.c - PlumeWeb : la fenêtre, les onglets, les menus, les réglages.
 *
 * Une fenêtre : en haut une barre fine (< maison loupe adresse Go), à gauche la
 * colonne des onglets, la page, en bas une ligne d'état.
 *
 * Un seul onglet est en mémoire : celui qu'on regarde. Les autres sont des
 * fichiers du dossier « tabs », à côté de l'application (nav_onglet.c). Les
 * pages quittées par un lien vont dans le dossier temporaire : revenir en
 * arrière (<) est immédiat et ne redemande rien au réseau. */
#include <Appearance.h>
#include <AppleEvents.h>
#include <AERegistry.h>
#include <ControlDefinitions.h>
#include <Devices.h>
#include <Dialogs.h>
#include <Files.h>
#include <Folders.h>
#include <Fonts.h>
#include <Gestalt.h>
#include <Icons.h>
#include <LowMem.h>
#include <MacMemory.h>
#include <Menus.h>
#include <OpenTransport.h>
#include <Processes.h>
#include <Resources.h>
#include <Scrap.h>
#include <Script.h>
#include <Sound.h>
#include <StandardFile.h>
#include <TextEdit.h>
#include <TextUtils.h>
#include <ToolUtils.h>
#include <string.h>
#include <stdlib.h>
#include "nav_vue.h"
#include "nav_ff.h"
#include "glisser.h"
#include "menu_texte.h"
#include "fenetre.h"
#include "reseau.h"
#include "cv_core.h"
#include "image_mac.h"        /* reçue du web -> fichier Mac : commun avec Plume */
#include "../../plume/src/texte.h"
#include "../../plume/src/journal.h"

#define P(s) ((ConstStr255Param)(s))
#define CREATEUR 'PlWb'
#define TYPE_ONGLET 'PTab'

enum { mPomme = 128, mFichier, mEdition, mTaille, mHisto, mSignets, mRecents };
enum { iNouveau = 1, iOuvrir, iRecents, iArchiver = 5, iReglages = 7, iQuitter = 9 };
enum { iAnnuler = 1, iCouper = 3, iCopier, iColler, iTout, iRecharger = 8, iArreter, iAdresse };
enum { iEtatTitre = 6 };
enum { rAlerte = 129, rReglages = 128, rReglagesEn = 131, rIcRetour = 200, rIcMaison, rIcLoupe };

/* Tailles, en pixels */
#define H_BARRE 26
#define H_ETAT 15
#define H_RANG 14
#define L_SEP 5
#define COL_MIN 100
#define LISTE 20                         /* historique, signets, onglets récents */
#define RETOURS 12
#define TAMPON (32L * 1024)

static WindowPtr gF;
static NavPage gP;
static Boolean gQuitter, gDevant = true, gActif = true;
static MenuHandle gM[7];

/* --- Réglages : fichier texte « PlumeWeb Prefs » --- */
static char gAccueil[NAV_URL] = "https://www.espacelollini.com/", gNouveau[NAV_URL] = "plume:recherche", gRecherche[NAV_URL] = "plume:recherche";
static short gTaille = 10, gCol = 150, gEtatTitre = 0;
static Rect gFen;
static short gEcranL, gEcranH;                                   /* l'écran où elle était (0 : inconnu) */
typedef struct { char *url, *titre; } Entree;                  /* UTF-8 */
static Entree gHist[LISTE], gSign[LISTE];
static short gNHist, gNSign;

/* --- Onglets --- */
typedef struct { char *url; long no, defil; } Retour;          /* no : fichier temporaire, 0 aucun ; url NULL : même page, autre hauteur */
typedef struct {
    char *url, *titre;
    unsigned char nom[32];                                     /* fichier dans « tabs » ; vide : jamais enregistré */
    Retour r[RETOURS]; short nr;
    long ff;                                                   /* onglet de Firefox, chez l'hôte ; 0 : un onglet d'ici ; -1 : il naîtra chez lui à sa première adresse */
    long groupe;                                               /* groupe d'onglets de Firefox, 0 : aucun */
} Onglet;
static Onglet **gO; static short gCapO;                         /* autant qu'il en faut */
static short gNO, gA = -1, gHautCol;                           /* gA : onglet actif ; gHautCol : premier rang visible */
/* La colonne : un rang par onglet, et un par groupe de Firefox. Un groupe est fermé tant qu'on ne l'ouvre
 * pas ; l'onglet que l'on regarde reste visible, même dans un groupe fermé (Firefox fait de même). */
#define GROUPES 200
static struct { long id; char *nom; short nb; Boolean ouvert, la; } gGr[GROUPES]; static short gNGr;
static short *gRang; static short gNR, gCapR;                  /* >= 0 : numéro d'onglet ; sinon -1 - numéro de groupe */
static short gTabV; static long gTabD; static OSErr gTabE;     /* dossier « tabs » */
static unsigned long gEcrit;                                   /* gP.change au dernier enregistrement */
static Boolean gNoter = true;                                  /* la page quittée va dans la pile du retour */
static Boolean gErreur;                                        /* page d'erreur : pas dans l'historique */
static long gNoRetour;
/* Les onglets de Firefox (nav_ff.h) sont dans la même colonne, sous un trait, après ceux d'ici. Rien d'eux
 * ne va sur ce disque : ni page, ni adresse, ni historique ; Firefox garde tout cela. */
static unsigned long gCalme;                                   /* une action vient d'avoir lieu : sa page peut bouger jusque-là */
static long gFermes[8]; static short gNFermes;                 /* fermés ici : une liste déjà en route peut encore les citer */

/* --- Fenêtre --- */
static ControlHandle gB[3], gGo, gAscCol;
static Rect rUrl, rCol, rSep, rPage, rEtat;
static TEHandle gUrl;
static Boolean gUrlActif, gUrlTouche;                          /* touche : l'utilisateur y écrit, ne pas remplacer */
static Annul gAnnul;
static char gMot[300], gSurvol[300];                           /* dernier message ; adresse du lien survolé */
static short gTx, gRx; static unsigned long gTx0, gRx0;        /* témoins : position, et octets déjà montrés */
static Boolean gRefaire;                                       /* des tailles d'images sont arrivées */

static const RGBColor NOIR = {0,0,0}, BLANC = {0xFFFF,0xFFFF,0xFFFF}, GRIS = {0xDDDD,0xDDDD,0xDDDD};

unsigned long nav_ticks(void) { return TickCount(); }

/* --- Petits outils ------------------------------------------------------------------- */

static char *dup8(const char *s) { char *t = (char *)malloc(strlen(s) + 1); if (t) strcpy(t, s); return t; }
static void pstr(const char *u8, unsigned char *p) { size_t n = strlen(u8); p[0] = (unsigned char)nav_mr(u8, n > 240 ? 240 : n, p + 1, 250); }
static const char *nom_adresse(const char *u) { static char t[300]; nav_lisible(u, t, sizeof t); return t; }     /* « esa.int/Mars 2020 » : valable jusqu'au prochain appel */
static void pcopie(unsigned char *d, const unsigned char *s) { memcpy(d, s, (size_t)s[0] + 1); }
static void nombre(char *o, unsigned long v) { char t[12]; int k = 0; do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v); while (k) *o++ = t[--k]; *o = 0; }

static void alerte(const char *l1, const char *l2)
{
    unsigned char a[256], b[256];
    pstr(l1, a); pstr(l2, b);
    ParamText(a, b, P("\p"), P("\p"));
    InitCursor();
    Alert(rAlerte, NULL);
    if (gF) SetPort((GrafPtr)gF);
}

static void port(void)                                         /* port de la fenêtre, fond blanc */
{
    SetPort((GrafPtr)gF);
    PenNormal(); BackPat(&qd.white); RGBForeColor(&NOIR); RGBBackColor(&BLANC); TextMode(srcOr);
}
static void port_theme(void)                                   /* fond du thème, pour la barre et l'état */
{
    port();
    if (g_appearance) {
        SInt16 prof = (**(**GetMainDevice()).gdPMap).pixelSize;
        SetThemeBackground(gActif ? kThemeBrushModelessDialogBackgroundActive : kThemeBrushModelessDialogBackgroundInactive, prof, prof > 1);
    } else RGBBackColor(&GRIS);
}
static void tronquer(unsigned char *t, short l)                /* « Un titre bien trop lo… » */
{
    if (StringWidth(t) <= l) return;
    l = (short)(l - CharWidth(0xC9));
    while (t[0] && (StringWidth(t) > l || t[t[0]] == ' ')) t[0]--;
    t[++t[0]] = 0xC9;
}
static void clip_tout(void) { Rect r; SetRect(&r, -32000, -32000, 32000, 32000); ClipRect(&r); }

/* --- Fichiers par morceaux --------------------------------------------------------------- */

typedef struct { short ref; long n, p; Ptr t; } Tampon;

static int f_vider(Tampon *f) { long n = f->n; f->n = 0; return n && FSWrite(f->ref, &n, f->t) ? -1 : 0; }
static int f_ecrire(void *c, void *p, long n)
{
    Tampon *f = (Tampon *)c;
    if (f->n + n > TAMPON && f_vider(f)) return -1;
    if (n > TAMPON) return FSWrite(f->ref, &n, p) ? -1 : 0;     /* gros bloc : directement */
    memcpy(f->t + f->n, p, (size_t)n); f->n += n;
    return 0;
}
static int f_lire(void *c, void *p, long n)
{
    Tampon *f = (Tampon *)c;
    while (n) {
        long k = f->n - f->p;
        if (!k) {
            if (n >= TAMPON) { k = n; FSRead(f->ref, &k, p); return k == n ? 0 : -1; }
            f->n = TAMPON; f->p = 0;
            FSRead(f->ref, &f->n, f->t);
            if (f->n <= 0) { f->n = 0; return -1; }
            continue;
        }
        if (k > n) k = n;
        memcpy(p, f->t + f->p, (size_t)k);
        f->p += k; p = (char *)p + k; n -= k;
    }
    return 0;
}

static OSErr page_ecrire(const FSSpec *fs, OSType type)
{
    Tampon f; NavFlux x;
    long lg = 0;
    OSErr e = FSpCreate(fs, CREATEUR, type, smSystemScript);
    if (e && e != dupFNErr) return e;
    memset(&f, 0, sizeof f);
    if ((e = FSpOpenDF(fs, fsWrPerm, &f.ref)) != noErr) return e;
    f.t = (Ptr)cv_mem_malloc(TAMPON);
    x.io = f_ecrire; x.ctx = &f;
    if (!f.t) e = memFullErr;
    else if (nav_onglet_ecrire(&gP, &x) || f_vider(&f)) e = dskFulErr;
    cv_mem_free(f.t);
    if (!e) { GetFPos(f.ref, &lg); SetEOF(f.ref, lg); }
    FSClose(f.ref);
    if (e) FSpDelete(fs);
    return e;
}

static OSErr page_lire(const FSSpec *fs)                        /* remplace la page en mémoire */
{
    Tampon f; NavFlux x;
    OSErr e;
    memset(&f, 0, sizeof f);
    if ((e = FSpOpenDF(fs, fsRdPerm, &f.ref)) != noErr) return e;
    f.t = (Ptr)cv_mem_malloc(TAMPON);
    x.io = f_lire; x.ctx = &f;
    if (!f.t) e = memFullErr;
    else { int r = nav_onglet_lire(&gP, &x); e = r == -2 ? memFullErr : r ? paramErr : noErr; }
    cv_mem_free(f.t);
    FSClose(f.ref);
    return e;
}

/* Nom de fichier d'après un titre : 31 caractères au plus ; pris : « _02 », « _03 »... ; ext : « .jpg » ou "" */
static OSErr nom_libre(const char *titre, const char *ext, short v, long d, FSSpec *fs)
{
    unsigned char mr[256], nom[34];
    size_t n = nav_mr(titre, strlen(titre) > 200 ? 200 : strlen(titre), mr, sizeof mr), el = strlen(ext), k, o;
    int s;
    if (el > 6) el = 6;
    for (s = 1; s < 1000; s++) {
        size_t sl = s == 1 ? 0 : s < 100 ? 3 : 4;
        OSErr e;
        for (k = 0, o = 1; k < n && o <= 31 - el - sl; k++) {
            unsigned char c = mr[k];
            if (c == ':' || c == '/') c = '-';
            if (c < ' ' || (o == 1 && (c == '.' || c == ' '))) continue;
            nom[o++] = c;
        }
        while (o > 1 && nom[o - 1] == ' ') o--;
        if (o == 1) { memcpy(nom + 1, "page", 4); o = 5; }
        if (sl) { nom[o++] = '_'; if (sl == 4) nom[o++] = (unsigned char)('0' + s / 100); nom[o++] = (unsigned char)('0' + s / 10 % 10); nom[o++] = (unsigned char)('0' + s % 10); }
        for (k = 0; k < el; k++) nom[o++] = (unsigned char)ext[k];
        nom[0] = (unsigned char)(o - 1);
        e = FSMakeFSSpec(v, d, nom, fs);
        if (e) return e == fnfErr ? noErr : e;
    }
    return dupFNErr;
}

/* Dossier « tabs », à côté de l'application */
static void ouvrir_tabs(void)
{
    ProcessSerialNumber psn = { 0, kCurrentProcess };
    ProcessInfoRec info;
    CInfoPBRec pb;
    FSSpec app, fs;
    memset(&info, 0, sizeof info); memset(&app, 0, sizeof app);
    info.processInfoLength = sizeof info; info.processAppSpec = &app;
    gTabE = GetProcessInformation(&psn, &info);
    if (gTabE) return;
    gTabV = app.vRefNum;
    gTabE = FSMakeFSSpec(app.vRefNum, app.parID, P("\ptabs"), &fs);
    if (gTabE == fnfErr) { gTabE = FSpDirCreate(&fs, smSystemScript, &gTabD); return; }
    if (gTabE) return;
    memset(&pb, 0, sizeof pb);
    pb.dirInfo.ioNamePtr = fs.name; pb.dirInfo.ioVRefNum = fs.vRefNum; pb.dirInfo.ioDrDirID = fs.parID;
    gTabE = PBGetCatInfoSync(&pb);
    if (!gTabE && !(pb.dirInfo.ioFlAttrib & ioDirMask)) gTabE = dupFNErr;
    gTabD = pb.dirInfo.ioDrDirID;
}

static OSErr fichier_retour(long no, FSSpec *fs)
{
    short v; long d;
    unsigned char t[256];
    OSErr e = FindFolder(kOnSystemDisk, kTemporaryFolderType, kCreateFolder, &v, &d);
    if (e) return e;
    NumToString(no, t);
    memmove(t + 11, t + 1, t[0]); memcpy(t + 1, "Plume page", 10); t[0] = (unsigned char)(t[0] + 10);
    e = FSMakeFSSpec(v, d, t, fs);
    return e == fnfErr ? noErr : e;
}

/* --- Ligne d'état, titre de la fenêtre ----------------------------------------------------------- */

static const char ROUE[] = "-\\|/";
static void titre_court(unsigned char *t);

static void texte_etat(char *o, size_t cap)
{
    if (gSurvol[0]) { strncpy(o, gSurvol, cap - 1); o[cap - 1] = 0; return; }
    if (nav_page_occupee(&gP)) { nav_page_etape(&gP, o, cap); if (o[0]) return; }
    strncpy(o, gMot, cap - 1); o[cap - 1] = 0;
}

static void titre_page(char *o, size_t cap) { nav_lisible(gP.titre[0] ? gP.titre : gP.url, o, cap); }   /* titre brut possible : onglet gardé par la b2 */

/* Redessine ce qui a changé ; tout : tout */
static void etat_maj(Boolean tout)
{
    static unsigned char avant[256]; static unsigned long quand;
    unsigned char t[256];
    char u[300];
    Boolean bouge = false;
    if (nav_tx != gTx0 || nav_rx != gRx0) {                     /* les témoins tournent quand des octets passent */
        if (!tout && TickCount() - quand < 5) return;
        quand = TickCount();
        if (nav_tx != gTx0) gTx = (short)((gTx + 1) & 3);
        if (nav_rx != gRx0) gRx = (short)((gRx + 1) & 3);
        gTx0 = nav_tx; gRx0 = nav_rx;
        bouge = true;
    }
    texte_etat(u, sizeof u);
    if (gEtatTitre) {
        static unsigned char titre[256]; static unsigned long tq;
        char v[600];
        if (!tout && TickCount() - tq < 10) return;             /* six fois par seconde au plus : la barre de titre scintille sinon */
        strcpy(v, "PlumeWeb   Tx "); { size_t k = strlen(v); v[k] = ROUE[gTx]; strcpy(v + k + 1, " Rx "); k = strlen(v); v[k] = ROUE[gRx]; strcpy(v + k + 1, "   "); }
        if (u[0]) strcat(v, u); else titre_page(v + strlen(v), 200);
        pstr(v, t);
        titre_court(t);
        if (tout || t[0] != titre[0] || memcmp(t, titre, (size_t)t[0] + 1)) { pcopie(titre, t); SetWTitle(gF, t); tq = TickCount(); }
        return;
    }
    pstr(u, t);
    if (!tout && !bouge && t[0] == avant[0] && !memcmp(t, avant, (size_t)t[0] + 1)) return;
    port_theme(); clip_tout();
    TextFont(kFontIDGeneva); TextSize(9); TextFace(0);
    {
        Rect r = rEtat;
        short y = (short)(rEtat.top + 11);
        r.right = (short)(r.right - 15);                        /* case d'agrandissement */
        ClipRect(&r);
        if (tout) { EraseRect(&r); MoveTo(4, y); DrawString(P("\pTx")); MoveTo(30, y); DrawString(P("\pRx")); }
        if (tout || bouge) {
            Rect q;
            SetRect(&q, 17, (short)(rEtat.top + 1), 28, rEtat.bottom); EraseRect(&q); MoveTo(18, y); DrawChar(ROUE[gTx]);
            SetRect(&q, 44, (short)(rEtat.top + 1), 55, rEtat.bottom); EraseRect(&q); MoveTo(45, y); DrawChar(ROUE[gRx]);
        }
        if (tout || t[0] != avant[0] || memcmp(t, avant, (size_t)t[0] + 1)) {
            Rect q = r;
            q.left = 58; q.top = (short)(q.top + 1);
            EraseRect(&q);
            tronquer(t, (short)(q.right - q.left - 4));
            MoveTo(60, y); DrawString(t);
            pstr(u, avant);
        }
        clip_tout();
    }
    port();
}

void app_etat(const char *u8) { if (!strncmp(u8, "plume:clic", 10)) u8 = ""; strncpy(gSurvol, u8, sizeof gSurvol - 1); etat_maj(false); }
static void dire(const char *u8) { strncpy(gMot, u8, sizeof gMot - 1); etat_maj(false); }

static void titre_court(unsigned char *t)                       /* ce qui tient dans la barre de titre, « … » au bout */
{
    short l = (short)(gF->portRect.right - gF->portRect.left - 90);
    port(); TextFont(0); TextSize(12); TextFace(0);
    tronquer(t, l);
}

static void titre_fenetre(void)                                  /* « PlumeWeb:titre de la page » (choix d'Alex : court) */
{
    char u[320];
    unsigned char t[256];
    if (gEtatTitre) { etat_maj(true); return; }
    strcpy(u, "PlumeWeb");
    if (gP.url[0]) { strcat(u, ":"); titre_page(u + strlen(u), 200); }
    pstr(u, t);
    titre_court(t);
    SetWTitle(gF, t);
}

/* --- Colonne des onglets ------------------------------------------------------------------------------- */

static short rangs_visibles(void) { return (short)((rCol.bottom - rCol.top) / H_RANG); }

static short groupe_de(long id) { short k; for (k = 0; id && k < gNGr; k++) if (gGr[k].id == id) return k; return -1; }

static void rangs_faire(void)
{
    short k, g, avant = -1;
    if (gCapR < gNO + gNGr + 1) {
        short *q = (short *)realloc(gRang, (size_t)(gNO + gNGr + 65) * sizeof *q);
        if (!q) { gNR = 0; return; }
        gRang = q; gCapR = (short)(gNO + gNGr + 65);
    }
    for (g = 0; g < gNGr; g++) gGr[g].nb = 0;
    for (gNR = 0, k = 0; k < gNO; k++) {
        g = groupe_de(gO[k]->groupe);
        if (g >= 0) { if (g != avant && !gGr[g].nb) gRang[gNR++] = (short)(-1 - g); gGr[g].nb++; }
        avant = g;
        if (g < 0 || gGr[g].ouvert || k == gA) gRang[gNR++] = k;
    }
}

static void triangle(short x, short y, Boolean ouvert)            /* celui du thème ; sans Appearance, un petit triangle plein */
{
    Rect r;
    SetRect(&r, x, y, (short)(x + 12), (short)(y + 12));
    if (g_appearance) {
        ThemeButtonDrawInfo i;
        i.state = gActif ? kThemeStateActive : kThemeStateInactive; i.value = ouvert ? kThemeDisclosureDown : kThemeDisclosureRight; i.adornment = kThemeAdornmentNone;
        DrawThemeButton(&r, kThemeDisclosureButton, &i, NULL, NULL, NULL, 0);
    } else {
        PolyHandle p = OpenPoly();
        if (ouvert) { MoveTo((short)(x + 1), (short)(y + 3)); LineTo((short)(x + 11), (short)(y + 3)); LineTo((short)(x + 6), (short)(y + 9)); LineTo((short)(x + 1), (short)(y + 3)); }
        else { MoveTo((short)(x + 3), (short)(y + 1)); LineTo((short)(x + 3), (short)(y + 11)); LineTo((short)(x + 9), (short)(y + 6)); LineTo((short)(x + 3), (short)(y + 1)); }
        ClosePoly();
        if (p) { PaintPoly(p); KillPoly(p); }
    }
}

static void dessiner_ligne(short n0)                              /* le rang n0 de la colonne */
{
    Rect r;
    unsigned char t[256];
    short y = (short)(rCol.top + (n0 - gHautCol) * H_RANG), large, n, l, k, g, x;
    if (n0 < gHautCol || y + H_RANG > rCol.bottom) return;
    port(); ClipRect(&rCol);
    SetRect(&r, rCol.left, y, (short)(rCol.right - (gAscCol && (**gAscCol).contrlVis ? 15 : 0)), (short)(y + H_RANG));
    EraseRect(&r);
    if (n0 >= gNR) { clip_tout(); return; }
    k = gRang[n0]; g = k < 0 ? (short)(-1 - k) : groupe_de(gO[k]->groupe);
    if (k < 0) {
        char m[8];
        pstr(gGr[g].nom && gGr[g].nom[0] ? gGr[g].nom : L("Groupe", "Group"), t);
        if (t[0] > 200) t[0] = 200;
        t[++t[0]] = ' '; t[++t[0]] = '('; nombre(m, (unsigned long)gGr[g].nb); memcpy(t + 1 + t[0], m, strlen(m)); t[0] = (unsigned char)(t[0] + strlen(m)); t[++t[0]] = ')';
        triangle((short)(r.left + 2), (short)(y + 1), gGr[g].ouvert);
        port(); ClipRect(&rCol);
        x = 16;
    } else {
        pstr(gO[k]->titre && gO[k]->titre[0] ? gO[k]->titre : gO[k]->url ? gO[k]->url : "", t);
        x = g >= 0 ? 16 : 4;
    }
    TextFont(kFontIDGeneva); TextSize(9); TextFace(0);
    large = (short)(r.right - r.left - x - 4);
    n = t[0]; l = TextWidth(t, 1, n);
    MoveTo((short)(r.left + x), (short)(y + 10));
    if ((k == gA && k >= 0) || l > large) {                      /* les deux derniers signes : « -> » (actif) ou « … » */
        const unsigned char *fin = k == gA ? P("\p->") : P("\p\311 ");
        short lf = StringWidth(fin);
        while (n && l > large - lf) l = (short)(l - CharWidth(t[n--]));
        DrawText(t, 1, n);
        if (k == gA) MoveTo((short)(r.right - 4 - lf), (short)(y + 10));
        DrawString(fin);
    } else DrawText(t, 1, n);
    {   /* le trait entre les onglets d'ici et ceux de Firefox */
        const short q = k >= 0 ? k : n0 + 1 < gNR && gRang[n0 + 1] >= 0 ? gRang[n0 + 1] : -1, p = n0 ? gRang[n0 - 1] : -1;
        if (n0 && k != gA && p >= 0 && p != gA && !gO[p]->ff && (k < 0 || gO[q]->ff)) { MoveTo(r.left, r.top); RGBForeColor(&GRIS); LineTo(r.right, r.top); RGBForeColor(&NOIR); }
    }
    if (k == gA) { LMSetHiliteMode((UInt8)(LMGetHiliteMode() & 0x7F)); InvertRect(&r); }
    clip_tout();
}
static short rang_de(short k) { short n; for (n = 0; n < gNR; n++) if (gRang[n] == k) return n; return -1; }
static void dessiner_rang(short k) { const short n = rang_de(k); if (n >= 0) dessiner_ligne(n); }       /* l'onglet k */

static void dessiner_colonne(void)
{
    short k, v = rangs_visibles();
    Rect r;
    for (k = gHautCol; k < gHautCol + v; k++) dessiner_ligne(k);
    port();
    r = rCol; r.top = (short)(rCol.top + v * H_RANG); EraseRect(&r);
    if (gAscCol && (**gAscCol).contrlVis) Draw1Control(gAscCol);
    r = rSep;                                                    /* le bord à tirer */
    MoveTo(r.left, r.top); LineTo(r.left, (short)(r.bottom - 1));
    MoveTo((short)(r.right - 1), r.top); LineTo((short)(r.right - 1), (short)(r.bottom - 1));
    InsetRect(&r, 1, 0); RGBForeColor(&GRIS); PaintRect(&r); RGBForeColor(&NOIR);
}

static void colonne_maj(Boolean suivre)                          /* ascenseur seulement s'il en faut un ; suivre : amener l'onglet actif sous les yeux */
{
    short v = rangs_visibles(), m, a;
    rangs_faire();
    m = (short)(gNR > v ? gNR - v : 0); a = rang_de(gA);
    if (suivre && a >= 0 && a < gHautCol) gHautCol = a;
    if (suivre && a >= gHautCol + v) gHautCol = (short)(a - v + 1);
    if (gHautCol > m) gHautCol = m;
    if (gHautCol < 0) gHautCol = 0;
    port(); clip_tout();
    if (gAscCol) {
        if (m) { SetControlMaximum(gAscCol, m); SetControlValue(gAscCol, gHautCol); if (!(**gAscCol).contrlVis) ShowControl(gAscCol); }
        else if ((**gAscCol).contrlVis) HideControl(gAscCol);
    }
    dessiner_colonne();
}

static void colonne_montrer(void) { colonne_maj(true); }

static pascal void col_action(ControlHandle c, short part)
{
    short v = GetControlValue(c), pas = part == kControlPageUpPart || part == kControlPageDownPart ? (short)(rangs_visibles() - 1) : 1;
    if (part == kControlUpButtonPart || part == kControlPageUpPart) SetControlValue(c, (short)(v - pas));
    else if (part == kControlDownButtonPart || part == kControlPageDownPart) SetControlValue(c, (short)(v + pas));
    if (GetControlValue(c) != gHautCol) { gHautCol = GetControlValue(c); dessiner_colonne(); }
}

/* --- Barre du haut ----------------------------------------------------------------------------------------- */

static void url_montrer(const char *u8)
{
    unsigned char *m = (unsigned char *)malloc(strlen(u8) + 8);
    Rect v = (**gUrl).viewRect;
    if (!m) return;
    port(); ClipRect(&v);
    TESetText(m, (long)nav_mr(u8, strlen(u8), m, strlen(u8) + 8), gUrl);
    free(m);
    (**gUrl).destRect.left = v.left; (**gUrl).destRect.right = (short)(v.left + 6000);
    if (gUrlActif) TESetSelect(0, 32767, gUrl); else TESetSelect(0, 0, gUrl);
    EraseRect(&v); TEUpdate(&v, gUrl);
    clip_tout();
    gUrlTouche = false;
    annul_oublier(&gAnnul);
}

static void url_activer(Boolean oui)
{
    Rect v = (**gUrl).viewRect;
    if (oui == gUrlActif) return;
    port(); ClipRect(&v);
    gUrlActif = oui;
    if (oui) { vue_champ_quitter(); port(); ClipRect(&v); TEActivate(gUrl); TESetSelect(0, 32767, gUrl); }
    else {
        TESetSelect(0, 0, gUrl); TEDeactivate(gUrl);
        (**gUrl).destRect.left = v.left; (**gUrl).destRect.right = (short)(v.left + 6000);      /* on relit l'adresse depuis son début */
        EraseRect(&v); TEUpdate(&v, gUrl);
    }
    clip_tout();
}

static void dessiner_barre(void)
{
    Rect r;
    int k;
    port_theme(); clip_tout();
    SetRect(&r, 0, 0, gF->portRect.right, H_BARRE - 1); EraseRect(&r);
    for (k = 0; k < 3; k++) {
        Draw1Control(gB[k]);
        if (!g_appearance) { Rect q = (**gB[k]).contrlRect; InsetRect(&q, 4, 2); PlotIconID(&q, kAlignAbsoluteCenter, kTransformNone, (short)(rIcRetour + k)); }
    }
    Draw1Control(gGo);
    port();
    MoveTo(0, H_BARRE - 1); LineTo(gF->portRect.right, H_BARRE - 1);
    r = rUrl; EraseRect(&r);
    if (g_appearance) { InsetRect(&r, 2, 2); DrawThemeEditTextFrame(&r, gActif ? kThemeStateActive : kThemeStateInactive); } else FrameRect(&r);
    port();
    r = (**gUrl).viewRect; ClipRect(&r); TEUpdate(&r, gUrl);
    clip_tout();
}

static void boutons_maj(void)
{
    short h = (short)(gA >= 0 && (gO[gA]->nr || gO[gA]->ff) && gActif ? 0 : 255);
    port_theme(); clip_tout();
    if ((**gB[0]).contrlHilite != h) {
        HiliteControl(gB[0], h);
        if (!g_appearance) { Rect q = (**gB[0]).contrlRect; InsetRect(&q, 4, 2); PlotIconID(&q, kAlignAbsoluteCenter, kTransformNone, rIcRetour); }
    }
    port();
}

static void placer(void)
{
    Rect f = gF->portRect, q;
    short bas = (short)(f.bottom - (gEtatTitre ? 0 : H_ETAT)), max = (short)((f.right - f.left) / 2);
    if (gCol > max) gCol = max;
    if (gCol < COL_MIN) gCol = COL_MIN;
    SetRect(&rUrl, 88, 3, (short)(f.right - 50), 23);
    SetRect(&rCol, 0, H_BARRE, gCol, bas);
    SetRect(&rSep, gCol, H_BARRE, (short)(gCol + L_SEP), bas);
    SetRect(&rPage, (short)(gCol + L_SEP), H_BARRE, f.right, bas);
    SetRect(&rEtat, 0, bas, f.right, f.bottom);
    port(); SetRect(&q, 0, 0, 0, 0); ClipRect(&q);
    MoveControl(gGo, (short)(f.right - 44), 3);
    if (gAscCol) { MoveControl(gAscCol, (short)(gCol - 15), (short)(H_BARRE - 1)); SizeControl(gAscCol, 16, (short)(bas - H_BARRE + 2)); }
    clip_tout();
    q = rUrl; InsetRect(&q, 4, 0); q.top = 7; q.bottom = 20;
    (**gUrl).viewRect = q; (**gUrl).destRect.top = 7; (**gUrl).destRect.bottom = 20;
    vue_placer(&rPage);
}

static void dessiner(void)
{
    dessiner_barre();
    dessiner_colonne();
    vue_dessiner(gF->visRgn);
    if (!gEtatTitre) { port(); MoveTo(0, rEtat.top); LineTo(rEtat.right, rEtat.top); etat_maj(true); }
    port();
    { Rect g; RgnHandle c = NewRgn(); SetRect(&g, (short)(gF->portRect.right - 15), (short)(gF->portRect.bottom - 15), gF->portRect.right, gF->portRect.bottom); RectRgn(c, &g); SetClip(c); DisposeRgn(c); DrawGrowIcon(gF); clip_tout(); }
}

/* --- Listes de pages (historique, signets) ------------------------------------------------------------------------ */

static void entree_ajouter(Entree *l, short *n, const char *url, const char *titre)
{
    short k;
    Entree e;
    for (k = 0; k < *n; k++) if (!strcmp(l[k].url, url)) { free(l[k].url); free(l[k].titre); (*n)--; memmove(&l[k], &l[k + 1], (size_t)(*n - k) * sizeof *l); break; }
    if (*n == LISTE) { (*n)--; free(l[*n].url); free(l[*n].titre); }       /* la plus ancienne est oubliée */
    e.url = dup8(url); e.titre = dup8(titre[0] ? titre : nom_adresse(url));
    if (!e.url || !e.titre) { free(e.url); free(e.titre); return; }
    memmove(&l[1], &l[0], (size_t)*n * sizeof *l);
    l[0] = e; (*n)++;
}

/* --- Onglets --------------------------------------------------------------------------------------------------------------- */

static void onglet_nommer(Onglet *o, const char *url, const char *titre)
{
    char v[256], *u = dup8(url), *t;
    nav_lisible(titre, v, sizeof v); t = dup8(v);                 /* les onglets gardés par la b2 : « %20 » compris */
    if (u) { free(o->url); o->url = u; }
    if (t) { free(o->titre); o->titre = t; }
}

static void retours_oublier(Onglet *o)
{
    while (o->nr) {
        Retour *r = &o->r[--o->nr];
        FSSpec fs;
        if (r->no && !fichier_retour(r->no, &fs)) FSpDelete(&fs);
        free(r->url);
    }
}

/* La page qui va disparaître entre dans la pile du retour, sur le disque */
static void retour_noter(void)
{
    Onglet *o = gO[gA];
    Retour r;
    FSSpec fs;
    if (!strncmp(gP.url, "plume:vide", 10)) return;
    r.url = dup8(gP.url); r.no = 0; r.defil = gP.defil;
    if (gP.octets < 8UL * 1024 * 1024 && !fichier_retour(++gNoRetour, &fs)) {
        FSpDelete(&fs);
        if (!page_ecrire(&fs, 'PTmp')) r.no = gNoRetour;
    }
    if (o->nr == RETOURS) {                                       /* la plus ancienne est oubliée */
        FSSpec v;
        if (o->r[0].no && !fichier_retour(o->r[0].no, &v)) FSpDelete(&v);
        free(o->r[0].url);
        memmove(&o->r[0], &o->r[1], sizeof o->r - sizeof o->r[0]); o->nr--;
    }
    o->r[o->nr++] = r;
}

void app_page_change(NavPage *p, int nouvelle)
{
    (void)p;
    vue_quitter_page();
    if (!nouvelle) return;
    if (gNoter && !gErreur && gA >= 0 && !gO[gA]->ff) retour_noter();
    gErreur = false;                                              /* la page d'erreur s'en va : la suivante est une vraie page */
}

static Boolean place_onglets(long n)
{
    Onglet **q;
    if (n <= gCapO) return true;
    if (n > 30000 || !(q = (Onglet **)realloc(gO, (size_t)(n + 64) * sizeof *q))) return false;
    gO = q; gCapO = (short)(n + 64);
    return true;
}

static Onglet *onglet_ajouter(short ou, const char *url, const char *titre)
{
    Onglet *o;
    if (!place_onglets((long)gNO + 1) || !(o = (Onglet *)calloc(1, sizeof *o))) { SysBeep(1); return NULL; }
    onglet_nommer(o, url, titre);
    if (ou > gNO) ou = gNO;
    memmove(&gO[ou + 1], &gO[ou], (size_t)(gNO - ou) * sizeof gO[0]);
    gO[ou] = o; gNO++;
    if (gA >= ou) gA++;
    return o;
}

/* Enregistre l'onglet actif dans « tabs » ; rien n'est réécrit si rien n'a changé */
static OSErr onglet_ecrire(void)
{
    Onglet *o = gO[gA];
    FSSpec fs;
    OSErr e;
    vue_quitter_page();
    if (o->ff) return noErr;                                      /* chez Firefox */
    if (!gP.doc.nop || gErreur || !strncmp(gP.url, "plume:", 6)) return noErr;      /* page interne ou vide : rien à garder */
    if (gTabE) return gTabE;
    if (o->nom[0] && gP.change == gEcrit) {                       /* seul le défilement a pu bouger */
        unsigned char t[4]; short ref; long n = 4;
        if (!FSMakeFSSpec(gTabV, gTabD, o->nom, &fs) && !FSpOpenDF(&fs, fsRdWrPerm, &ref)) {
            SetFPos(ref, fsFromStart, nav_onglet_defil(&gP, t)); FSWrite(ref, &n, t); FSClose(ref);
            return noErr;
        }
    }
    if (o->nom[0] && !FSMakeFSSpec(gTabV, gTabD, o->nom, &fs)) FSpDelete(&fs);        /* le nom suit le titre */
    o->nom[0] = 0;
    e = nom_libre(gP.titre[0] ? gP.titre : nom_adresse(gP.url), "", gTabV, gTabD, &fs);
    if (!e) e = page_ecrire(&fs, TYPE_ONGLET);
    if (e) {
        char m[160];
        strcpy(m, L("L'onglet n'a pas pu être enregistré (erreur -", "The tab could not be saved (error -")); nombre(m + strlen(m), (unsigned long)-e); strcat(m, ").");
        dire(m); journal(m);
        return e;
    }
    pcopie(o->nom, fs.name);
    gEcrit = gP.change;
    FlushVol(NULL, gTabV);
    return noErr;
}

static void page_montrer(void)                                    /* la page est en mémoire : tout remettre d'accord */
{
    vue_page();
    if (!gUrlTouche) url_montrer(gP.url);
    titre_fenetre();
    boutons_maj();
}

static void demander(const char *url, char *corps, const char *origine)
{
    gMot[0] = 0;
    nav_page_aller(&gP, url, corps, origine);
    etat_maj(false);
}

static void firefox_demander(const char *op, const char *reste, char *corps, const char *vers, Boolean relire)
{
    gMot[0] = 0;
    gCalme = TickCount() + 12 * 60;
    nav_page_ff(&gP, gO[gA]->ff, op, reste, corps, vers, relire);
    etat_maj(false);
}
static char *vide(void) { return (char *)calloc(1, 1); }          /* un POST sans données */

/* Adresse, lien, bouton ou formulaire dans un onglet de Firefox : c'est lui qui le fait. false : à faire ici */
static Boolean firefox_aller(const char *url, char *corps)
{
    char v[NAV_URL * 2];
    char *t;
    if (!gO[gA]->ff) return false;
    if (gO[gA]->ff > 0 && !strncmp(url, "plume:remplir/", 14)) { strcpy(v, gP.url); firefox_demander("remplir", url + 14, corps ? corps : vide(), v, true); return true; }
    if (gO[gA]->ff > 0 && !strncmp(url, "plume:clic/", 11)) {
        if (!(t = (char *)malloc(strlen(url)))) return true;
        strcpy(t, "n="); strcat(t, url + 11); strcpy(v, gP.url);
        firefox_demander("clic", NULL, t, v, true);
        return true;
    }
    if (strncmp(url, "http", 4) || ff_fichier(url)) return false;            /* page interne, ou fichier à recevoir sur ce Mac */
    free(corps);
    if (!(t = (char *)malloc(strlen(url) * 3 + 8))) return true;
    strcpy(t, "u="); nav_url_ajout(t, strlen(url) * 3 + 8, url);
    firefox_demander(gO[gA]->ff > 0 ? "aller" : "ouvrir", NULL, t, url, false);
    return true;
}

/* L'onglet k devient l'actif (l'ancien est déjà rangé) */
static void onglet_montrer(short k)
{
    Onglet *o;
    FSSpec fs;
    OSErr e = fnfErr;
    char *u;
    gA = k; o = gO[k];
    gErreur = false; gUrlTouche = false; gMot[0] = 0;
    colonne_montrer();
    if (o->nom[0]) {
        e = FSMakeFSSpec(gTabV, gTabD, o->nom, &fs);
        if (!e) e = page_lire(&fs);
        if (!e) { gEcrit = gP.change; page_montrer(); etat_maj(false); return; }
        o->nom[0] = 0;                                            /* fichier disparu ou illisible : la page est redemandée */
    }
    nav_page_vider(&gP);
    u = dup8(o->url ? o->url : gNouveau);
    page_montrer();
    if (u) { url_montrer(u); gNoter = false; if (o->ff > 0) firefox_demander("voir", NULL, vide(), u, false); else demander(u, NULL, NULL); free(u); }
}

static void ranger(void)                                          /* avant de quitter l'onglet actif */
{
    char u[NAV_URL * 2];
    strcpy(u, gP.vers);
    nav_page_arreter(&gP);
    if (gP.doc.nop && !gErreur) onglet_nommer(gO[gA], gP.url, gO[gA]->titre ? gO[gA]->titre : "");
    else if (u[0]) onglet_nommer(gO[gA], u, nom_adresse(u));      /* rien d'affiché encore : l'adresse demandée */
    onglet_ecrire();
    nav_page_vider(&gP);
}

static void onglet_activer(short k)
{
    if (k == gA || k < 0 || k >= gNO) return;
    ranger();
    url_activer(false);
    onglet_montrer(k);
}

static short apres_actif(void)                                    /* place d'un nouvel onglet d'ici : après l'actif, avant ceux de Firefox */
{
    short k = (short)(gA + 1);
    while (k > 0 && gO[k - 1]->ff) k--;
    return k;
}

/* Un nouvel onglet est du même côté que celui d'où il vient : d'un onglet de Firefox, il naîtra dans Firefox */
static void onglet_nouveau(const char *url, Boolean chez_firefox)
{
    const Boolean f = chez_firefox && ff_la;
    short k;
    Onglet *o;
    if (gA >= 0) ranger();
    k = f ? gNO : apres_actif();
    if ((o = onglet_ajouter(k, url, L("Nouvel onglet", "New tab"))) != NULL) { if (f) o->ff = -1; onglet_montrer(k); }
}

static void firefox_fermer(const Onglet *o)
{
    if (o->ff <= 0) return;
    ff_poster("fermer", o->ff, "");
    gFermes[gNFermes++ & 7] = o->ff;
}

/* Ferme l'onglet actif ; archiver : son fichier reste dans « tabs » (Fichier > Ouvrir récent) */
static void onglet_fermer(Boolean archiver)
{
    Onglet *o = gO[gA];
    FSSpec fs;
    if (o->ff && archiver) { SysBeep(1); return; }
    firefox_fermer(o);
    nav_page_arreter(&gP);
    if (archiver) {
        if (gErreur || !gP.doc.nop || !strncmp(gP.url, "plume:", 6)) { SysBeep(1); return; }     /* rien à archiver */
        if (onglet_ecrire()) { SysBeep(1); vue_page(); return; }
    } else { vue_quitter_page(); if (o->nom[0] && !FSMakeFSSpec(gTabV, gTabD, o->nom, &fs)) FSpDelete(&fs); }
    nav_page_vider(&gP);
    retours_oublier(o);
    free(o->url); free(o->titre); free(o);
    gNO--; memmove(&gO[gA], &gO[gA + 1], (size_t)(gNO - gA) * sizeof gO[0]);
    if (gNO) { short k = gA < gNO ? gA : (short)(gNO - 1); onglet_montrer(k); }
    else { gA = -1; onglet_nouveau(gNouveau, false); }
}

/* Ctrl-clic (bouton droit) sur la colonne : le seul endroit où un onglet se ferme (Alex, 31 déc. : ni Pomme-W, ni
 * rien d'autre ; une frappe malheureuse fermerait un onglet de Firefox). La fenêtre de Firefox, elle, ne se ferme jamais d'ici. */
static void colonne_contexte(short n, Point ou)
{
    const short k = n < gNR ? gRang[n] : (short)-32000;
    Onglet *o = k >= 0 ? gO[k] : NULL;
    const Boolean chez = o ? o->ff != 0 : k > -32000 || gO[gA]->ff != 0;
    menu_ctx_debut();
    if (o) menu_ctx_article('f', L("Fermer cet onglet", "Close This Tab"));
    menu_ctx_article('n', L("Nouvel onglet", "New Tab"));
    if (o && o->ff >= 0) menu_ctx_article('d', L("Dupliquer cet onglet", "Duplicate This Tab"));
    switch (menu_ctx_choisir(ou)) {
    case 'f':
        if (k == gA) { url_activer(false); onglet_fermer(false); break; }
        firefox_fermer(o);
        { FSSpec fs; if (o->nom[0] && !FSMakeFSSpec(gTabV, gTabD, o->nom, &fs)) FSpDelete(&fs); }
        retours_oublier(o);
        free(o->url); free(o->titre); free(o);
        gNO--; memmove(&gO[k], &gO[k + 1], (size_t)(gNO - k) * sizeof gO[0]);
        if (gA > k) gA--;
        colonne_maj(false);
        break;
    case 'n': onglet_nouveau(gNouveau, chez); url_activer(true); break;
    case 'd':
        if (o->ff) { ff_poster("dupliquer", o->ff, ""); break; }   /* il viendra avec la prochaine liste */
        if (onglet_ajouter((short)(k + 1), o->url ? o->url : gNouveau, o->titre ? o->titre : "")) colonne_maj(false);
        break;
    }
}

static void onglet_fichier(const FSSpec *fs)                      /* fichier d'onglet choisi, ou déposé sur l'application */
{
    short k;
    FInfo inf;
    Boolean ici = !gTabE && fs->vRefNum == gTabV && fs->parID == gTabD;
    if (ici) for (k = 0; k < gNO; k++) if (EqualString(gO[k]->nom, fs->name, false, true)) { onglet_activer(k); return; }
    if (FSpGetFInfo(fs, &inf) || inf.fdType != TYPE_ONGLET) { alerte(L("Ce fichier n'est pas un onglet de PlumeWeb.", "This file is not a PlumeWeb tab."), ""); return; }
    if (gA >= 0) ranger();
    { short ou = apres_actif(); if (!onglet_ajouter(ou, "", "")) return; gA = ou; }
    {
        Onglet *o = gO[gA];
        OSErr e = page_lire(fs);
        gErreur = false; gUrlTouche = false; gMot[0] = 0;
        if (e) {
            alerte(e == memFullErr ? L("Pas assez de mémoire pour cet onglet.", "Not enough memory for this tab.") : L("Ce fichier d'onglet est illisible.", "This tab file cannot be read."), "");
            onglet_fermer(false); return;
        }
        onglet_nommer(o, gP.url, gP.titre);
        if (ici) { pcopie(o->nom, fs->name); gEcrit = gP.change; }
        else gEcrit = gP.change - 1;                              /* venu d'ailleurs : sera recopié dans « tabs » */
    }
    colonne_montrer();
    page_montrer();
}

/* --- Aller quelque part ---------------------------------------------------------------------------------------------------------- */

static void aller(const char *url, char *corps, const char *origine)
{
    const char *f = strchr(url, '#');
    if (f && !corps && gP.doc.nop && nav_memes_pages(url, gP.url)) {     /* dans la même page */
        Onglet *o = gO[gA];
        if (o->nr < RETOURS) { Retour r; r.url = NULL; r.no = 0; r.defil = gP.defil; o->r[o->nr++] = r; boutons_maj(); }
        vue_ancre(f + 1);
        return;
    }
    if (firefox_aller(url, corps)) return;
    gNoter = true;
    demander(url, corps, origine);
}

static void retour(void)
{
    Onglet *o = gO[gA];
    Retour r;
    FSSpec fs;
    if (!o->nr && o->ff > 0) {                                        /* d'une page interne : à celle de Firefox ; sinon il recule */
        char v[NAV_URL * 2];
        strcpy(v, gP.ff ? gP.url : o->url ? o->url : "");
        firefox_demander(gP.ff ? "retour" : "voir", NULL, vide(), v, false);
        return;
    }
    if (!o->nr) { SysBeep(1); return; }
    r = o->r[--o->nr];
    boutons_maj();
    if (!r.url) { vue_defiler(r.defil); return; }
    nav_page_arreter(&gP);
    gErreur = false; gUrlTouche = false; gMot[0] = 0;
    if (r.no && !fichier_retour(r.no, &fs)) {
        OSErr e;
        vue_quitter_page();
        e = page_lire(&fs);
        FSpDelete(&fs);
        if (!e) { onglet_nommer(o, gP.url, gP.titre); gEcrit = gP.change - 1; dessiner_rang(gA); page_montrer(); etat_maj(false); free(r.url); return; }
        vue_page();
    }
    gNoter = false;
    demander(r.url, NULL, NULL);
    free(r.url);
}

static void recharger(void)
{
    char u[NAV_URL * 2];
    strcpy(u, gP.vers[0] ? gP.vers : gP.url);
    if (!u[0]) return;
    if (gO[gA]->ff > 0 && strncmp(u, "plume:", 6)) { firefox_demander("recharger", NULL, vide(), u, true); return; }
    gNoter = false;
    demander(u, NULL, NULL);
}

static void aller_saisie(void)
{
    char u[NAV_URL * 2], *s;
    long n = (**gUrl).teLength;
    int http;
    s = (char *)malloc((size_t)MR_VERS_UTF8_MAX(n) + 1);
    if (!s) return;
    HLock((**gUrl).hText); mr_vers_utf8((unsigned char *)*(**gUrl).hText, (size_t)n, s, (size_t)MR_VERS_UTF8_MAX(n) + 1); HUnlock((**gUrl).hText);
    http = strncmp(s, "http", 4) != 0;
    gUrlTouche = false;
    if (!nav_saisie(s, u, sizeof u)) { nav_recherche(s, u, sizeof u); http = 0; }
    free(s);
    if (!u[0]) return;
    url_activer(false);
    aller(u, NULL, NULL);
    if (!gO[gA]->ff) gP.essai_http = http;                                         /* « site.fr » : https d'abord, http sinon */
}

void app_suivre(const char *url, char *corps, Boolean nouvel_onglet)
{
    char o[NAV_URL * 2];
    url_activer(false);
    if (nouvel_onglet) {                                          /* Cmd-clic : dans la colonne, chargé quand on y va */
        free(corps);
        if (gP.ff && !strncmp(url, "http", 4)) {
            char *t = (char *)malloc(strlen(url) * 3 + 8);
            if (!t) return;
            strcpy(t, "u="); nav_url_ajout(t, strlen(url) * 3 + 8, url);
            ff_poster("nouveau", 0, t); free(t);
            dire(L("Nouvel onglet dans Firefox.", "New tab in Firefox."));
            return;
        }
        if (!strncmp(url, "plume:", 6)) return;                   /* un bouton de la page : pas une adresse */
        onglet_ajouter(apres_actif(), url, nom_adresse(url));
        colonne_montrer();
        return;
    }
    strcpy(o, gP.url);
    aller(url, corps, o);
}

static void page_erreur(void)
{
    static char h[NAV_URL * 2 + 700];
    char v[NAV_URL * 2], *p = h;
    const char *s;
    strcpy(v, gP.vers); gP.vers[0] = 0;
    if (!v[0]) { dire(gP.erreur); SysBeep(1); return; }
    strcpy(h, L("<title>Page non affichée</title><h2>La page n'a pas pu être affichée</h2><p>", "<title>Page not shown</title><h2>The page could not be shown</h2><p>"));
    strcat(h, gP.erreur); strcat(h, "</p><p>");
    for (p = h + strlen(h), s = v; *s && p < h + sizeof h - 200; s++) { if (*s == '&') { strcpy(p, "&amp;"); p += 5; } else if (*s == '<') { strcpy(p, "&lt;"); p += 4; } else *p++ = *s; }
    strcpy(p, L("</p><p>Pomme-R pour réessayer.</p>", "</p><p>Command-R to try again.</p>"));
    nav_page_poser(&gP, v, h, strlen(h), "utf-8");                /* la page d'avant est à un clic sur < */
    gErreur = true;
}

/* --- Les onglets de Firefox ------------------------------------------------------------------------------------------------------------- */

static void firefox_relire(void) { char v[NAV_URL * 2]; strcpy(v, gP.url); nav_page_ff(&gP, gP.ff, "page", NULL, NULL, v, true); }

/* La liste reçue devient la colonne : les onglets d'ici d'abord, puis les siens, dans son ordre.
 * revenu : Firefox a redémarré, il a renuméroté ses onglets ; on les reconnaît à leur adresse. */
static void firefox_onglets(Boolean revenu)
{
    Onglet **neuf, *actif = gA >= 0 ? gO[gA] : NULL;
    short n = 0, k, a = gA, d = 0, g;
    long i;
    Boolean parti = false;
    if (!place_onglets((long)gNO + ff_n) || !(neuf = (Onglet **)malloc((size_t)(gNO + ff_n + 1) * sizeof *neuf))) return;
    if (revenu) memset(gFermes, 0, sizeof gFermes);
    for (g = 0; g < gNGr; g++) gGr[g].la = false;
    for (k = 0; k < gNO; k++) if (!gO[k]->ff) { neuf[n++] = gO[k]; gO[k] = NULL; }
    for (i = 0; i < ff_n; i++) {
        const FfOnglet *f = &ff_liste[i];
        Onglet *o = NULL;
        short j;
        if (!f->id) {                                             /* un groupe : gardé ouvert ou fermé, comme on l'a laissé */
            g = groupe_de(f->groupe);
            if (g < 0 && gNGr < GROUPES) { g = gNGr++; memset(&gGr[g], 0, sizeof gGr[g]); gGr[g].id = f->groupe; }
            if (g >= 0) { char *t = dup8(f->titre); if (t) { free(gGr[g].nom); gGr[g].nom = t; } gGr[g].la = true; }
            continue;
        }
        for (k = 0; k < 8 && gFermes[k] != f->id; k++) ;
        if (k < 8) continue;
        for (j = 0; j < gNO; j++) {                               /* dans le même ordre que la fois d'avant : trouvé du premier coup */
            k = (short)((d + j) % gNO);
            if (gO[k] && (revenu ? gO[k]->url && f->url[0] && !strcmp(gO[k]->url, f->url) : gO[k]->ff == f->id)) { o = gO[k]; gO[k] = NULL; d = (short)(k + 1); break; }
        }
        if (!o && !(o = (Onglet *)calloc(1, sizeof *o))) break;
        o->ff = f->id; o->groupe = f->groupe;
        onglet_nommer(o, f->url, f->titre[0] ? f->titre : nom_adresse(f->url));
        neuf[n++] = o;
    }
    for (k = 0; k < gNO; k++) if (gO[k] && gO[k]->ff == -1) { neuf[n++] = gO[k]; gO[k] = NULL; }      /* pas encore nés */
    for (k = 0; k < gNO; k++) if (gO[k]) {                        /* fermés dans Firefox */
        if (gO[k] == actif) parti = true;
        free(gO[k]->url); free(gO[k]->titre); free(gO[k]);
    }
    memcpy(gO, neuf, (size_t)n * sizeof gO[0]); gNO = n;
    free(neuf);
    for (g = 0; g < gNGr; ) if (gGr[g].la) g++; else { free(gGr[g].nom); gGr[g] = gGr[--gNGr]; }
    if (!parti) { for (k = 0; k < n; k++) if (gO[k] == actif) gA = k; colonne_maj(false); return; }
    nav_page_arreter(&gP); vue_quitter_page(); nav_page_vider(&gP);
    if (n) onglet_montrer(a < n ? a : (short)(n - 1)); else { gA = -1; onglet_nouveau(gNouveau, false); }
}

/* L'onglet demandé à Firefox (« ouvrir ») est né : il prend son numéro ; la liste l'avait peut-être déjà ajouté */
static void firefox_naissance(void)
{
    short k;
    gO[gA]->ff = gP.ff;
    for (k = 0; k < gNO; k++) if (k != gA && gO[k]->ff == gP.ff) {
        free(gO[k]->url); free(gO[k]->titre); free(gO[k]);
        gNO--; memmove(&gO[k], &gO[k + 1], (size_t)(gNO - k) * sizeof gO[0]);
        if (gA > k) gA--;
        break;
    }
    colonne_maj(true);
}

static void firefox_suivre(void)
{
    static Boolean la;
    const long vu = gA >= 0 && gP.ff == gO[gA]->ff ? gP.ff : 0;   /* la page montrée est bien la sienne */
    int e = ff_pomper(vu, gDevant);
    long k, nb = 0;
    if (e & FF_PARTI) { la = false; dire(L("Firefox ne répond plus. Ses onglets restent dans la colonne ; ils serviront à son retour.", "Firefox no longer answers. Its tabs stay in the column; they will work when it is back.")); }
    /* b9 (Alex, 2 janv. : « plus simple, et du premier coup ») : ce qui manque, en une phrase ; elle reste sur la page de recherche */
    if (e & FF_ABSENT) {
        nav_page_avis = L("Pas d'onglets de Firefox : il est fermé, ou l'extension Plume n'y est pas. PlumeWeb marche sans.", "No Firefox tabs: it is closed, or it lacks the Plume extension. PlumeWeb works without them.");
        dire(nav_page_avis);
    }
    if (!(e & FF_LISTE)) return;
    nav_page_avis = NULL;
    firefox_onglets(!la);
    if (!la) {
        char m[80], v[NAV_URL * 2];
        if (gA >= 0 && gO[gA]->ff > 0 && !gP.page) { gErreur = false; strcpy(v, gO[gA]->url ? gO[gA]->url : ""); firefox_demander("voir", NULL, vide(), v, true); }
        la = true;
        for (k = 0; k < ff_n; k++) nb += ff_liste[k].id != 0;
        nombre(m, (unsigned long)nb); strcat(m, nb > 1 ? L(" onglets de Firefox.", " Firefox tabs.") : L(" onglet de Firefox.", " Firefox tab."));
        dire(m);
    }
    if (!vu || gP.ff != vu || gP.page || gP.etat != PG_PRETE) return;
    for (k = 0; k < ff_n; k++) if (ff_liste[k].id == vu && ff_liste[k].version && (unsigned long)ff_liste[k].version != gP.version) {
        /* Juste après un clic, la page se met en place : la suivre. Plus tard, ne pas bouger ce qu'on lit. */
        if (!nav_memes_pages(ff_liste[k].url, gP.url) || (TickCount() < gCalme && !vue_champ_actif())) firefox_relire();
        else dire(L("La page a changé dans Firefox : Pomme-R pour la relire.", "The page has changed in Firefox: Command-R to read it again."));
    }
}

/* --- Images et fichiers enregistrés ---------------------------------------------------------------------------------------------------- */

#define DEPOTS 4
/* Grande version en route. pose : son fichier existe déjà (glissée : le Finder l'a placé), vide */
static struct { NavReq *r; FSSpec fs; Boolean pose; char nom[200]; } gDep[DEPOTS];
/* Image glissée. entiere : fichier complet dès le lâcher ; cree : fichier vide, à remplir */
static struct { long i; FSSpec fs; char nom[200], ext[8]; OSType type; unsigned long octets; } gTire;

static OSErr fichier_remplir(const FSSpec *fs, const void *p, long n)
{
    short ref;
    long k = n;
    OSErr e = FSpOpenDF(fs, fsRdWrPerm, &ref);
    if (e) return e;
    SetEOF(ref, 0);
    e = FSWrite(ref, &k, p);
    if (!e && k != n) e = ioErr;
    FSClose(ref);
    FlushVol(NULL, fs->vRefNum);
    return e;
}

/* Nom de fichier d'une image d'après son adresse, ou son texte de remplacement */
static void nom_image(const char *url, const char *alt, char *o, size_t cap)
{
    nav_nom_image(url, alt, o, cap);
    if (!o[0]) strcpy(o, "image");
}

/* Ce qu'il y a à enregistrer pour l'image i : grande version à demander (1), ou celle de la page (0) ; -1 rien */
static int image_source(long i, char *url, size_t cap)
{
    const NavImg *im = &gP.doc.img[i];
    if (im->grande && strcmp(gP.doc.pool + im->grande, gP.doc.pool + im->src) && !nav_page_lien(&gP, gP.doc.pool + im->grande, url, cap)) return 1;
    if (nav_page_lien(&gP, gP.doc.pool + im->src, url, cap)) url[0] = 0;
    return gP.pix[i].b ? 0 : url[0] ? 1 : -1;
}

static void image_preparer(long i, const char *url)               /* nom et type annoncés au Finder */
{
    const char *ext = "jpg", *mac = "JPEG";
    int ty = gP.pix[i].b ? gP.pix[i].type : CV_JPEG;
    if (ty == CV_WEBP) ty = CV_JPEG;
    cv_format_accepte(ty, &ext, &mac);
    gTire.i = i;
    nom_image(url, gP.doc.img[i].alt ? gP.doc.pool + gP.doc.img[i].alt : "", gTire.nom, sizeof gTire.nom);
    strcpy(gTire.ext, ext);
    memcpy(&gTire.type, mac, 4);
    gTire.octets = gP.pix[i].b ? (unsigned long)gP.pix[i].n : 0;      /* au moins ; la grande version est vérifiée à l'écriture */
}

/* Octets reçus -> fichier Mac : le même traitement que l'onglet Images de Plume et
 * qu'Iconizer (commun/image_mac.c) : nom, format, icône, type et créateur, relecture.
 * nom NULL : le fichier existe déjà, vide ; sinon il est créé dans le dossier de fs. */
static OSErr image_finir(FSSpec *fs, const char *nom, const unsigned char *b, size_t n, int coupee, long attendu)
{
    ImageMac im;
    char m[300];
    OSErr e;
    int r = image_lire(&im, b, n, coupee, attendu);
    if (r) {
        if (!nom) FSpDelete(fs);
        e = r == IMG_MEMOIRE ? memFullErr : paramErr;
        strcpy(m, r == IMG_COUPEE ? L("Image incomplète (liaison coupée) : rien n'est enregistré. Réessayez.", "Incomplete image (connection cut): nothing saved. Try again.")
                : r == IMG_MEMOIRE ? L("Pas assez de mémoire pour convertir cette image.", "Not enough memory to convert this image.")
                                   : L("Ce n'est pas une image que Mac OS 9 sait lire.", "This is not a picture Mac OS 9 can read."));
    } else {
        e = nom ? image_nom(nom, im.ext, fs->vRefNum, fs->parID, fs) : noErr;
        if (!e) e = image_ecrire(&im, fs, !nom, NULL, 0, 0);     /* effacé en cas d'échec */
        if (e) {
            strcpy(m, e == dskFulErr ? L("Disque plein : l'image n'est pas enregistrée.", "Disk full: the picture is not saved.")
                    : e == memFullErr ? L("Pas assez de mémoire pour convertir cette image.", "Not enough memory to convert this image.")
                                      : L("L'image n'a pas pu être enregistrée.", "The image could not be saved."));
            journal_n("Image, erreur", (long)e);
        } else {
            strcpy(m, im.incomplet ? L("Image INCOMPLÈTE enregistrée (rouge sur son icône) : ", "INCOMPLETE picture saved (red on its icon): ") : L("Image enregistrée : ", "Image saved: "));
            mr_vers_utf8(fs->name + 1, fs->name[0], m + strlen(m), 120);
            if (im.converti) strcat(m, im.converti == 2 ? L(" (WebP converti en PNG)", " (WebP converted to PNG)") : L(" (WebP converti en JPG)", " (WebP converted to JPG)"));
        }
        image_rendre(&im);
    }
    if (e) SysBeep(1);
    dire(m); journal(m);
    return e;
}

/* La grande version : demandée au site, écrite quand elle est là. pose : gTire.fs l'attend déjà */
static void image_demander(const char *url, Boolean pose)
{
    int k;
    for (k = 0; k < DEPOTS && gDep[k].r; k++) ;
    if (k == DEPOTS || !(gDep[k].r = (NavReq *)calloc(1, sizeof(NavReq)))) {
        if (pose) FSpDelete(&gTire.fs);
        dire(L("Trop d'images en route : attendez la fin des premières.", "Too many pictures on their way: wait for the first ones."));
        SysBeep(1);
        return;
    }
    if (gP.ff && !ff_adresse(gDep[k].r->url, sizeof gDep[k].r->url, "image", gP.ff, url)) gDep[k].r->direct = 1;      /* avec les droits de Firefox */
    else { strcpy(gDep[k].r->url, url); strncpy(gDep[k].r->origine, gP.url, NAV_URL - 1); }
    gDep[k].r->accepte = "image/jpeg,image/png,image/gif,image/webp;q=0.8";
    gDep[k].fs = gTire.fs; gDep[k].pose = pose; strcpy(gDep[k].nom, gTire.nom);
    nav_net_demander(gDep[k].r);
    dire(L("Téléchargement de l'image en pleine taille", "Downloading the full-size image"));
}

static Boolean depots_suivre(void)
{
    int k;
    Boolean reste = false;
    for (k = 0; k < DEPOTS; k++) {
        NavReq *r = gDep[k].r;
        if (!r) continue;
        if (r->etat != NR_FINIE && r->etat != NR_ERREUR) { reste = true; continue; }
        if (r->etat == NR_FINIE && r->statut >= 300 && r->statut < 400 && r->lieu[0]) {      /* redirection */
            char u[NAV_URL * 2];
            if (!nav_absolue(r->url, r->lieu, u, sizeof u) && strcmp(u, r->url)) { nav_net_oublier(r); strcpy(r->url, u); nav_net_demander(r); reste = true; continue; }
        }
        if (r->etat == NR_FINIE && r->statut == 200 && r->recu_n) image_finir(&gDep[k].fs, gDep[k].pose ? NULL : gDep[k].nom, (unsigned char *)r->recu, r->recu_n, r->incomplet, r->annonce);
        else {
            if (gDep[k].pose) FSpDelete(&gDep[k].fs);
            dire(L("Le site ne donne pas l'image en pleine taille.", "The site does not give the full-size image.")); SysBeep(1);
        }
        nav_net_oublier(r); free(r); gDep[k].r = NULL;
    }
    return reste;
}

/* Image tirée : le geste est dans commun/glisser.c, le même que dans l'onglet Images de Plume.
 * Celle de la page est écrite dès le lâcher ; une grande version à télécharger remplit ensuite
 * le fichier vide qui l'attend. */
static OSErr tiree_ecrire(FSSpec *fs) { return image_finir(fs, gTire.nom, gP.pix[gTire.i].b, gP.pix[gTire.i].n, 0, 0); }

void app_deposer(long i, const EventRecord *ev, const Rect *r)
{
    char url[NAV_URL * 2];
    int src = image_source(i, url, sizeof url), k;
    GlisserImage g;
    Rect q = *r;
    OSErr e;
    if (src < 0) { SysBeep(1); return; }
    image_preparer(i, url);
    g.nom = gTire.nom; g.ext = gTire.ext; g.type = gTire.type; g.octets = gTire.octets; g.ecrire = src ? NULL : tiree_ecrire;
    port();
    LocalToGlobal((Point *)&q.top); LocalToGlobal((Point *)&q.bottom);
    k = glisser_image(&g, ev, &q, &gTire.fs, &e);
    port();
    if (k == GLISSER_ATTENDUE) image_demander(url, true);
    else if (e && (src || e == vLckdErr || e == dskFulErr)) dire(glisser_refus(e));      /* sinon image_finir l'a déjà dit */
}

static void image_sur_bureau(long i)
{
    char url[NAV_URL * 2];
    int src = image_source(i, url, sizeof url), d;
    OSErr e;
    if (src < 0) { SysBeep(1); return; }
    image_preparer(i, url);
    e = FindFolder(kOnSystemDisk, kDesktopFolderType, kCreateFolder, &gTire.fs.vRefNum, &gTire.fs.parID);
    d = e ? 1 : image_disque(gTire.fs.vRefNum, gTire.octets, NULL);
    if (d) {                                                      /* dit avant tout téléchargement, comme dans Plume */
        alerte(d == 1 ? L("Le bureau est sur un disque verrouillé (lecture seule).", "The desktop is on a locked (read-only) disk.") : L("Pas assez de place sur le disque du bureau.", "Not enough room on the desktop's disk."),
               L("Rien ne peut y être enregistré.", "Nothing can be saved there."));
        return;
    }
    if (src == 0) image_finir(&gTire.fs, gTire.nom, gP.pix[i].b, gP.pix[i].n, 0, 0); else image_demander(url, false);
}

/* Fichier qui n'est pas une page (.sit, .pdf...) : sur le bureau */
static void fichier_recu(void)
{
    static const struct { const char *ext; OSType type, cre; } T[] = {
        {".sit", 'SIT!', 'SIT!'}, {".hqx", 'TEXT', 'SITx'}, {".bin", 'BINA', 'SITx'}, {".sea", 'APPL', 'aust'}, {".zip", 'ZIP ', 'SITx'}, {".gz", 'Gzip', 'SITx'},
        {".pdf", 'PDF ', 'CARO'}, {".mp3", 'MPG3', 'hook'}, {".mov", 'MooV', 'TVOD'}, {".tif", 'TIFF', '8BIM'}, {".tiff", 'TIFF', '8BIM'}, {".doc", 'W8BN', 'MSWD'}, {".xls", 'XLS8', 'XCEL'} };
    char racine[128], ext[8], m[300], *q;
    OSType type = 0x3F3F3F3F, cre = 0x3F3F3F3F;                    /* '????' */
    FSSpec fs;
    short v; long d; size_t k;
    OSErr e;
    strcpy(racine, gP.nom_fichier); ext[0] = 0;
    q = strrchr(racine, '.');
    if (q && strlen(q) <= 5) { strcpy(ext, q); *q = 0; for (q = ext; *q; q++) if (*q >= 'A' && *q <= 'Z') *q = (char)(*q + 32); }
    for (k = 0; k < sizeof T / sizeof T[0]; k++) if (!strcmp(ext, T[k].ext)) { type = T[k].type; cre = T[k].cre; }
    e = FindFolder(kOnSystemDisk, kDesktopFolderType, kCreateFolder, &v, &d);
    if (!e) e = nom_libre(racine[0] ? racine : "fichier", ext, v, d, &fs);
    if (!e) e = FSpCreate(&fs, cre, type, smSystemScript);
    if (!e) { e = fichier_remplir(&fs, gP.fichier, (long)gP.fichier_n); if (e) FSpDelete(&fs); }
    if (e) { strcpy(m, L("Fichier non enregistré (erreur -", "File not saved (error -")); nombre(m + strlen(m), (unsigned long)-e); strcat(m, ")."); SysBeep(1); }
    else { strcpy(m, L("Enregistré sur le bureau : ", "Saved on the desktop: ")); mr_vers_utf8(fs.name + 1, fs.name[0], m + strlen(m), 120); }
    cv_mem_free(gP.fichier); gP.fichier = NULL; gP.fichier_n = 0;
    dire(m); journal(m);
}

void app_autre_lien(const char *ref)
{
    char m[300];
    if (!strncmp(ref, "mailto:", 7)) {                            /* adresse électronique : dans le presse-papiers */
        size_t n = strcspn(ref + 7, "?");
        if (n > 200) n = 200;
        memcpy(m, ref + 7, n); m[n] = 0;
        presse_papiers(m);
        memmove(m + 40, m, n + 1);
        { const char *t = L("Adresse copiée : ", "Address copied: "); size_t l = strlen(t); memcpy(m, t, l); memmove(m + l, m + 40, n + 1); }
    } else strcpy(m, L("Ce lien demande du JavaScript, ou une autre application.", "This link needs JavaScript, or another application."));
    gSurvol[0] = 0;
    dire(m);
}

void app_contexte(long i, const char *lien, Point ou)               /* Ctrl-clic dans la page ; ses champs : nav_vue.c */
{
    char url[NAV_URL * 2];
    menu_ctx_debut();
    menu_ctx_texte(vue_peut('c'), false);                         /* du texte est sélectionné : Copier d'abord, où que l'on clique */
    menu_ctx_groupe();
    if (lien[0]) { menu_ctx_article('o', L("Ouvrir dans un nouvel onglet", "Open in a New Tab")); menu_ctx_article('l', L("Copier l'adresse du lien", "Copy Link Address")); }
    menu_ctx_groupe();
    if (i >= 0) { menu_ctx_article('b', L("Enregistrer l'image sur le bureau", "Save Image to the Desktop")); menu_ctx_article('i', L("Copier l'adresse de l'image", "Copy Image Address")); }
    menu_ctx_groupe();
    if (!lien[0] && i < 0) { menu_ctx_article('<', L("Page précédente", "Back")); menu_ctx_article('r', L("Recharger", "Reload")); }
    menu_ctx_tout(vue_peut('a'));
    switch (menu_ctx_choisir(ou)) {
    case 'o': app_suivre(lien, NULL, true); break;
    case 'l': presse_papiers(lien); break;
    case 'b': image_sur_bureau(i); break;
    case 'i': image_source(i, url, sizeof url); presse_papiers(url); break;
    case '<': retour(); break;
    case 'r': recharger(); break;
    case 'c': vue_edition('c'); break;
    case 'a': vue_edition('a'); break;
    }
}

/* --- Réglages ------------------------------------------------------------------------------------------------------------------------------ */

static OSErr fichier_reglages(FSSpec *fs, ConstStr255Param nom)
{
    short v; long d;
    OSErr e = FindFolder(kOnSystemDisk, kPreferencesFolderType, kCreateFolder, &v, &d);
    if (!e) e = FSMakeFSSpec(v, d, nom, fs);
    return e == fnfErr ? noErr : e;
}
#define REGLAGES P("\pPlumeWeb Prefs")

typedef struct { char *t; long n, cap; } Texte;
static void tx(Texte *x, const char *s)
{
    long l = (long)strlen(s);
    if (x->n + l + 1 > x->cap) { char *q = (char *)realloc(x->t, (size_t)(x->cap * 2 + l + 1)); if (!q) return; x->t = q; x->cap = x->cap * 2 + l + 1; }
    memcpy(x->t + x->n, s, (size_t)l + 1); x->n += l;
}
static void tx_mr(Texte *x, const char *u8) { char t[256]; size_t n = nav_mr(u8, strlen(u8) > 200 ? 200 : strlen(u8), (unsigned char *)t, 250); t[n] = 0; tx(x, t); }
static void tx_n(Texte *x, long v) { char t[14]; if (v < 0) { tx(x, "-"); v = -v; } nombre(t, (unsigned long)v); tx(x, t); }

static void reglages_ecrire(void)
{
    Texte x = { NULL, 0, 4000 };
    FSSpec fs;
    short ref, k;
    Rect r = gFen;
    if (!(x.t = (char *)malloc(4001))) return;
    x.t[0] = 0;
    tx(&x, "Plume Browser 1\raccueil="); tx(&x, gAccueil);
    tx(&x, "\rnouvel onglet="); tx(&x, gNouveau);
    tx(&x, "\rloupe="); tx(&x, gRecherche);
    tx(&x, "\rmoteur="); tx(&x, nav_page_recherche);
    tx(&x, "\rlangue="); tx(&x, g_langue == LANGUE_EN ? "en" : "fr");
    tx(&x, "\rfirefox="); tx(&x, ff_hote);
    tx(&x, "\rtaille="); tx_n(&x, gTaille);
    tx(&x, "\rcolonne="); tx_n(&x, gCol);
    tx(&x, "\retat dans le titre="); tx_n(&x, gEtatTitre);
    tx(&x, "\rfenetre="); tx_n(&x, r.top); tx(&x, " "); tx_n(&x, r.left); tx(&x, " "); tx_n(&x, r.bottom); tx(&x, " "); tx_n(&x, r.right);
    tx(&x, "\recran="); tx_n(&x, gEcranL); tx(&x, " "); tx_n(&x, gEcranH);
    for (k = 0; k < gNSign; k++) { tx(&x, "\rsignet="); tx(&x, gSign[k].url); tx(&x, "\t"); tx_mr(&x, gSign[k].titre); }
    for (k = 0; k < gNHist; k++) { tx(&x, "\rhistorique="); tx(&x, gHist[k].url); tx(&x, "\t"); tx_mr(&x, gHist[k].titre); }
    for (k = 0; k < gNO; k++) {                                    /* onglets ouverts, retrouvés au prochain lancement */
        char nom[34];
        if (!gO[k]->url || gO[k]->ff) continue;
        memcpy(nom, gO[k]->nom + 1, gO[k]->nom[0]); nom[gO[k]->nom[0]] = 0;
        tx(&x, k == gA ? "\ronglet actif=" : "\ronglet="); tx(&x, nom); tx(&x, "\t"); tx(&x, gO[k]->url); tx(&x, "\t"); tx_mr(&x, gO[k]->titre ? gO[k]->titre : "");
    }
    tx(&x, "\r");
    if (!fichier_reglages(&fs, REGLAGES)) {
        FSpCreate(&fs, 'ttxt', 'TEXT', smSystemScript);
        if (!FSpOpenDF(&fs, fsRdWrPerm, &ref)) { long n = x.n; SetEOF(ref, 0); FSWrite(ref, &n, x.t); FSClose(ref); FlushVol(NULL, fs.vRefNum); }
    }
    free(x.t);
}

static char *champ(char **p)                                       /* jusqu'à la tabulation suivante */
{
    char *d = *p, *q = strchr(d, '\t');
    if (q) { *q = 0; *p = q + 1; } else *p = d + strlen(d);
    return d;
}
static char *mr8(const char *mr) { static char u[700]; size_t n = strlen(mr); mr_vers_utf8((const unsigned char *)mr, n > 200 ? 200 : n, u, sizeof u); return u; }
static void copie(char *d, const char *s) { if (strlen(s) < NAV_URL) strcpy(d, s); }

static short reglages_lire(void)                                   /* renvoie l'onglet actif, ou -1 */
{
    FSSpec fs;
    short ref, actif = -1;
    long n = 0;
    char *b, *l, *f;
    if ((fichier_reglages(&fs, REGLAGES) || FSpOpenDF(&fs, fsRdPerm, &ref)) &&
        (fichier_reglages(&fs, P("\pPlume Browser Prefs")) || FSpOpenDF(&fs, fsRdPerm, &ref))) return -1;      /* la b2 : ses signets et ses onglets suivent */
    GetEOF(ref, &n);
    if (n <= 0 || n > 400000L || !(b = (char *)malloc((size_t)n + 1))) { FSClose(ref); return -1; }
    FSRead(ref, &n, b); FSClose(ref);
    b[n] = 0;
    for (l = b; l < b + n; l = f + 1) {
        char *v;
        for (f = l; *f && *f != '\r' && *f != '\n'; f++) ;
        *f = 0;
        v = strchr(l, '=');
        if (!v) continue;
        *v++ = 0;
        if (!strcmp(l, "accueil")) copie(gAccueil, v);
        else if (!strcmp(l, "nouvel onglet")) copie(gNouveau, v);
        else if (!strcmp(l, "loupe")) copie(gRecherche, v);
        else if (!strcmp(l, "moteur")) copie(nav_page_recherche, v);
        else if (!strcmp(l, "firefox")) { if (strlen(v) < sizeof ff_hote) strcpy(ff_hote, v); }
        else if (!strcmp(l, "langue")) g_langue = !strcmp(v, "en") ? LANGUE_EN : LANGUE_FR;
        else if (!strcmp(l, "taille")) { short t = (short)atoi(v); if (t == 9 || t == 10 || t == 12 || t == 14) gTaille = t; }
        else if (!strcmp(l, "colonne")) gCol = (short)atoi(v);
        else if (!strcmp(l, "etat dans le titre")) gEtatTitre = v[0] == '1';
        else if (!strcmp(l, "fenetre")) { char *q = v; gFen.top = (short)strtol(q, &q, 10); gFen.left = (short)strtol(q, &q, 10); gFen.bottom = (short)strtol(q, &q, 10); gFen.right = (short)strtol(q, &q, 10); }
        else if (!strcmp(l, "ecran")) { char *q = v; gEcranL = (short)strtol(q, &q, 10); gEcranH = (short)strtol(q, &q, 10); }
        else if ((!strcmp(l, "signet") || !strcmp(l, "historique")) && v[0]) {
            Entree *e = l[0] == 's' ? gSign : gHist; short *ne = l[0] == 's' ? &gNSign : &gNHist;
            char *u = champ(&v);
            if (*ne < LISTE) { e[*ne].url = dup8(u); e[*ne].titre = dup8(nom_adresse(mr8(v))); if (e[*ne].url && e[*ne].titre) (*ne)++; }
        } else if (!strncmp(l, "onglet", 6)) {
            char *nom = champ(&v), *u = champ(&v);
            Onglet *o;
            FSSpec t;
            if (!u[0] || strlen(u) >= NAV_URL * 2 || strlen(nom) > 31) continue;
            o = onglet_ajouter(gNO, u, mr8(v));
            if (!o) continue;
            o->nom[0] = (unsigned char)strlen(nom); memcpy(o->nom + 1, nom, o->nom[0]);
            if (o->nom[0] && (gTabE || FSMakeFSSpec(gTabV, gTabD, o->nom, &t))) o->nom[0] = 0;       /* fichier parti : l'adresse suffira */
            if (l[6]) actif = (short)(gNO - 1);
        }
    }
    free(b);
    return actif;
}

/* --- Menus ------------------------------------------------------------------------------------------------------------------------------------- */

static void article(MenuHandle m, const char *u8, char touche)
{
    unsigned char t[256];
    pstr(u8, t);
    if (t[0] > 60) { t[0] = 60; t[60] = 0xC9; }
    AppendMenu(m, P("\pX"));
    SetMenuItemText(m, CountMenuItems(m), t);                      /* posé ensuite : rien n'est interprété */
    if (touche) SetItemCmd(m, CountMenuItems(m), touche);
}
static void ligne(MenuHandle m) { AppendMenu(m, P("\p(-")); }

static void creer_menus(void)
{
    static const char *const FR[] = { NULL, "Fichier", "Édition", "Taille", "Historique", "Signets", "Récents" };
    static const char *const EN[] = { NULL, "File", "Edit", "Size", "History", "Bookmarks", "Recent" };
    unsigned char t[64];
    int k;
    for (k = 0; k < 7; k++) {
        if (gM[k]) { DeleteMenu((short)(mPomme + k)); DisposeMenu(gM[k]); }
        if (k) pstr(L(FR[k], EN[k]), t); else { t[0] = 1; t[1] = 0x14; }
        gM[k] = NewMenu((short)(mPomme + k), t);
    }
    article(gM[0], L("À propos de PlumeWeb…", "About PlumeWeb…"), 0); ligne(gM[0]); AppendResMenu(gM[0], 'DRVR');
    article(gM[1], L("Nouvel onglet", "New Tab"), 'N');
    article(gM[1], L("Ouvrir un onglet…", "Open Tab…"), 'O');
    article(gM[1], L("Ouvrir récent", "Open Recent"), 0);
    SetItemCmd(gM[1], iRecents, hMenuCmd); SetItemMark(gM[1], iRecents, (CharParameter)mRecents);
    ligne(gM[1]);
    article(gM[1], L("Archiver l'onglet", "Archive Tab"), 'S');
    ligne(gM[1]);
    article(gM[1], L("Préférences…", "Preferences…"), ';');
    ligne(gM[1]);
    article(gM[1], L("Quitter", "Quit"), 'Q');
    article(gM[2], L("Annuler", "Undo"), 'Z'); ligne(gM[2]);
    article(gM[2], L("Couper", "Cut"), 'X'); article(gM[2], L("Copier", "Copy"), 'C'); article(gM[2], L("Coller", "Paste"), 'V');
    article(gM[2], L("Tout sélectionner", "Select All"), 'A'); ligne(gM[2]);
    article(gM[2], L("Recharger la page", "Reload Page"), 'R');
    article(gM[2], L("Arrêter", "Stop"), '.');
    article(gM[2], L("Adresse", "Address"), 'L');
    article(gM[3], "9 points", 0); article(gM[3], "10 points", 0); article(gM[3], "12 points", 0); article(gM[3], "14 points", 0); ligne(gM[3]);
    article(gM[3], L("État dans la barre de titre", "Status in the Title Bar"), 0);
    for (k = 0; k < 6; k++) InsertMenu(gM[k], 0);
    InsertMenu(gM[6], -1);
    DrawMenuBar();
}

static void vider_menu(MenuHandle m) { short k; for (k = CountMenuItems(m); k > 0; k--) DeleteMenuItem(m, k); }
static void permettre(short m, short i, Boolean oui) { if (oui) EnableItem(gM[m], i); else DisableItem(gM[m], i); }

/* Onglets rangés dans « tabs » et pas ouverts, le plus récent d'abord */
static void menu_recents(void)
{
    struct { unsigned long d; Str31 n; } l[LISTE];
    short n = 0, i, k;
    Str31 nom;
    CInfoPBRec pb;
    vider_menu(gM[6]);
    for (i = 1; !gTabE && i < 2000; i++) {
        memset(&pb, 0, sizeof pb);
        pb.hFileInfo.ioNamePtr = nom; pb.hFileInfo.ioVRefNum = gTabV; pb.hFileInfo.ioDirID = gTabD; pb.hFileInfo.ioFDirIndex = i;
        if (PBGetCatInfoSync(&pb)) break;
        if ((pb.hFileInfo.ioFlAttrib & ioDirMask) || pb.hFileInfo.ioFlFndrInfo.fdType != TYPE_ONGLET) continue;
        for (k = 0; k < gNO && !EqualString(gO[k]->nom, nom, false, true); k++) ;
        if (k < gNO) continue;
        for (k = n; k > 0 && l[k - 1].d < pb.hFileInfo.ioFlMdDat; k--) if (k < LISTE) l[k] = l[k - 1];
        if (k < LISTE) { l[k].d = pb.hFileInfo.ioFlMdDat; pcopie(l[k].n, nom); if (n < LISTE) n++; }
    }
    for (k = 0; k < n; k++) { AppendMenu(gM[6], P("\pX")); SetMenuItemText(gM[6], (short)(k + 1), l[k].n); }
    permettre(1, iRecents, n > 0);
}

static void menus_maj(void)                                          /* juste avant de dérouler un menu */
{
    static const short T[] = { 9, 10, 12, 14 };
    short k;
    Boolean url = gUrlActif, sel = url && (**gUrl).selEnd > (**gUrl).selStart;
    for (k = 0; k < 4; k++) CheckItem(gM[3], (short)(k + 1), gTaille == T[k]);
    CheckItem(gM[3], iEtatTitre, gEtatTitre);
    permettre(2, iAnnuler, url ? gAnnul.t != NULL : vue_peut('z'));
    permettre(2, iCouper, url ? sel : vue_peut('x'));
    permettre(2, iCopier, url ? sel : vue_peut('c'));
    permettre(2, iColler, url || vue_peut('v'));
    permettre(2, iTout, url || vue_peut('a'));
    permettre(2, iArreter, nav_page_occupee(&gP));
    permettre(1, iArchiver, gP.doc.nop && !gErreur && !gP.ff && strncmp(gP.url, "plume:", 6));
    menu_recents();
    vider_menu(gM[4]); vider_menu(gM[5]);
    for (k = 0; k < gNHist; k++) article(gM[4], gHist[k].titre, 0);
    article(gM[5], L("Ajouter un signet", "Add Bookmark"), 'D');
    permettre(5, 1, gP.doc.nop && !gErreur);
    if (gNSign) ligne(gM[5]);
    for (k = 0; k < gNSign; k++) article(gM[5], gSign[k].titre, 0);
}

static void url_edition(char q)
{
    Rect v = (**gUrl).viewRect;
    port(); ClipRect(&v);
    if (q != 'c' && q != 'a') gUrlTouche = true;
    switch (q) {
    case 'z': annul_faire(&gAnnul, gUrl); EraseRect(&v); TEUpdate(&v, gUrl); break;
    case 'x': annul_noter(&gAnnul, gUrl, false); TECut(gUrl); ZeroScrap(); TEToScrap(); break;
    case 'c': TECopy(gUrl); ZeroScrap(); TEToScrap(); break;
    case 'v': TEFromScrap(); if (TEGetScrapLength() < NAV_URL) { annul_noter(&gAnnul, gUrl, false); te_coller_ligne(gUrl, true); } else SysBeep(1); break;
    case 'a': TESetSelect(0, 32767, gUrl); break;
    }
    clip_tout();
}

/* Ctrl-clic dans le champ d'adresse */
static void url_contexte(Point p, Point ou)
{
    Rect v = (**gUrl).viewRect;
    char q;
    if (!gUrlActif) url_activer(true);                                 /* toute l'adresse est alors choisie */
    port(); ClipRect(&v); te_viser(gUrl, p); clip_tout();
    menu_ctx_debut();
    menu_ctx_texte((**gUrl).selEnd > (**gUrl).selStart, true);
    menu_ctx_tout((**gUrl).teLength > 0);
    if ((q = menu_ctx_choisir(ou)) != 0) url_edition(q);
}

static void changer_taille(short t) { gTaille = t; vue_taille(t); reglages_ecrire(); }

/* --- Préférences --- */

enum { dOK = 1, dAnnuler, dAccueil = 4, dNouveau = 6, dLoupe = 8, dMoteur = 10, dFr = 12, dEn, dActuelle, dChiffre };

static void d_texte(DialogPtr d, short i, char *u, Boolean lire)
{
    short ty; Handle h; Rect r;
    unsigned char t[256];
    GetDialogItem(d, i, &ty, &h, &r);
    if (lire) { GetDialogItemText(h, t); memcpy(u, t + 1, t[0]); u[t[0]] = 0; while (u[0] == ' ') memmove(u, u + 1, strlen(u)); }
    else { size_t n = strlen(u); if (n > 255) n = 255; t[0] = (unsigned char)n; memcpy(t + 1, u, n); SetDialogItemText(h, t); }
}
static ControlHandle d_controle(DialogPtr d, short i) { short ty; Handle h; Rect r; GetDialogItem(d, i, &ty, &h, &r); return (ControlHandle)h; }

static pascal Boolean d_filtre(DialogPtr d, EventRecord *ev, DialogItemIndex *i)
{
    if (dialogue_texte(d, ev)) { *i = 0; return true; }                /* Cmd-X, C, V, A et Ctrl-clic */
    if (ev->what == updateEvt && (WindowPtr)ev->message == gF) {       /* dialogue déplacé : ce qu'il découvre est redessiné */
        GrafPtr p; GetPort(&p); BeginUpdate(gF); port(); dessiner(); EndUpdate(gF); SetPort(p);
        return false;
    }
    return StdFilterProc(d, ev, i);
}

/* Une adresse de réglage : complétée si « http » manque ; vide : la valeur d'origine */
static void d_adresse(DialogPtr d, short i, char *u, const char *defaut)
{
    char t[NAV_URL * 2];
    d_texte(d, i, u, true);
    if (!u[0]) strcpy(u, defaut);
    else if (nav_saisie(u, t, sizeof t) && strlen(t) < NAV_URL) strcpy(u, t);
}

static void preferences(void)
{
    DialogPtr d = GetNewDialog(g_langue == LANGUE_EN ? rReglagesEn : rReglages, NULL, (WindowPtr)-1);
    ModalFilterUPP f = NewModalFilterUPP(d_filtre);
    DialogItemIndex i = 0;
    short l = g_langue;
    if (!d) { SysBeep(1); return; }
    SetDialogDefaultItem(d, dOK); SetDialogCancelItem(d, dAnnuler); SetDialogTracksCursor(d, true);
    d_texte(d, dAccueil, gAccueil, false); d_texte(d, dNouveau, gNouveau, false); d_texte(d, dLoupe, gRecherche, false); d_texte(d, dMoteur, nav_page_recherche, false);
    SetControlValue(d_controle(d, dFr), l == LANGUE_FR); SetControlValue(d_controle(d, dEn), l == LANGUE_EN);
    {   /* qui fait le chiffrement : ce Mac, ou l'ordinateur hôte de l'émulateur */
        char u[200]; unsigned char t[256];
        short ty; Handle h; Rect r;
        strcpy(u, L("Chiffrement : ", "Encryption: ")); reseau_qui(u + strlen(u), 160);
        pstr(u, t);
        GetDialogItem(d, dChiffre, &ty, &h, &r); SetDialogItemText(h, t);
    }
    SelectDialogItemText(d, dAccueil, 0, 32767);
    ShowWindow((WindowPtr)d);
    InitCursor();
    do {
        ModalDialog(f, &i);
        if (i == dFr || i == dEn) { l = i == dEn ? LANGUE_EN : LANGUE_FR; SetControlValue(d_controle(d, dFr), i == dFr); SetControlValue(d_controle(d, dEn), i == dEn); }
        if (i == dActuelle && strlen(gP.url) < 255) { d_texte(d, dAccueil, gP.url, false); SelectDialogItemText(d, dAccueil, 0, 32767); }
    } while (i != dOK && i != dAnnuler);
    if (i == dOK) {
        d_adresse(d, dAccueil, gAccueil, "https://www.espacelollini.com/");
        d_adresse(d, dNouveau, gNouveau, "plume:recherche");
        d_adresse(d, dLoupe, gRecherche, "plume:recherche");
        d_texte(d, dMoteur, nav_page_recherche, true);
    }
    DisposeDialog(d); DisposeModalFilterUPP(f);
    port();
    if (i == dOK) {
        if (l != g_langue) { g_langue = l; creer_menus(); etat_maj(true); }
        reglages_ecrire();
    }
}

static void ouvrir_onglet(void)
{
    StandardFileReply rep;
    SFTypeList types;
    types[0] = TYPE_ONGLET;
    if (!gTabE) { LMSetCurDirStore(gTabD); LMSetSFSaveDisk((SInt16)-gTabV); }
    StandardGetFile(NULL, 1, types, &rep);
    port();
    if (rep.sfGood) onglet_fichier(&rep.sfFile);
}

static void etat_titre(void)                                           /* passe l'état de la ligne du bas au titre, ou l'inverse */
{
    gEtatTitre = !gEtatTitre;
    placer();
    port(); InvalRect(&gF->portRect);
    titre_fenetre();
    reglages_ecrire();
}

static void a_propos(void)
{
    alerte("PlumeWeb " NAV_VERSION, L("Le web moderne, réduit à ce qui se lit, pour Mac OS 9. Libre (licence MIT). Espace Lollini, www.espacelollini.com",
                                      "The modern web, reduced to what can be read, for Mac OS 9. Free software (MIT licence). Espace Lollini, www.espacelollini.com"));
}

static void commande(long r)
{
    short m = (short)(r >> 16), i = (short)(r & 0xFFFF);
    char *u;
    switch (m) {
    case mPomme:
        if (i == 1) a_propos();
        else { unsigned char t[256]; GetMenuItemText(gM[0], i, t); OpenDeskAcc(t); }
        break;
    case mFichier:
        switch (i) {
        case iNouveau: onglet_nouveau(gNouveau, gO[gA]->ff != 0); url_activer(true); break;
        case iOuvrir: ouvrir_onglet(); break;
        case iArchiver: onglet_fermer(true); break;
        case iReglages: preferences(); break;
        case iQuitter: gQuitter = true; break;
        }
        break;
    case mEdition: {
        static const char Q[] = "?z?xcva";
        if (i >= iAnnuler && i <= iTout) { if (gUrlActif) url_edition(Q[i]); else vue_edition(Q[i]); }
        else if (i == iRecharger) recharger();
        else if (i == iArreter) { nav_page_arreter(&gP); dire(L("Arrêté.", "Stopped.")); }
        else if (i == iAdresse) { url_activer(true); TESetSelect(0, 32767, gUrl); }
        break;
    }
    case mTaille: if (i <= 4) { static const short T[] = { 9, 10, 12, 14 }; changer_taille(T[i - 1]); } else etat_titre(); break;
    case mHisto: if (i <= gNHist && (u = dup8(gHist[i - 1].url)) != NULL) { url_activer(false); aller(u, NULL, NULL); free(u); } break;
    case mSignets:
        if (i == 1) { entree_ajouter(gSign, &gNSign, gP.url, gP.titre); reglages_ecrire(); dire(L("Signet ajouté.", "Bookmark added.")); }
        else if (i - 3 < gNSign && (u = dup8(gSign[i - 3].url)) != NULL) { url_activer(false); aller(u, NULL, NULL); free(u); }
        break;
    case mRecents: {
        FSSpec fs; unsigned char t[256];
        GetMenuItemText(gM[6], i, t);
        if (!FSMakeFSSpec(gTabV, gTabD, t, &fs)) onglet_fichier(&fs);
        break;
    }
    }
    HiliteMenu(0);
}

/* --- Événements ------------------------------------------------------------------------------------------------------------------------------------- */

static void tirer_bord(Point p)                                        /* largeur de la colonne, mise en page au lâcher */
{
    Rect lim, axe;
    RgnHandle r = NewRgn();
    long d;
    SetRect(&lim, COL_MIN, H_BARRE, (short)(gF->portRect.right / 2), rSep.bottom);
    axe = lim; InsetRect(&axe, -200, -100);
    port(); clip_tout();
    RectRgn(r, &rSep);
    d = DragGrayRgn(r, p, &lim, &axe, hAxisOnly, NULL);
    DisposeRgn(r);
    if ((short)(d & 0xFFFF) == (short)0x8000 || !(short)(d & 0xFFFF)) return;
    gCol = (short)(gCol + (short)(d & 0xFFFF));
    placer();
    port(); { Rect q = gF->portRect; q.top = H_BARRE; InvalRect(&q); }
    reglages_ecrire();
}

static short gZoneC = -1;                                             /* où est le curseur : voir curseur() */

static void clic(const EventRecord *ev)
{
    Point p = ev->where;
    ControlHandle c;
    short k;
    port(); clip_tout();
    GlobalToLocal(&p);
    if (ev->modifiers & controlKey) { Point q = { -1, -1 }; vue_curseur(q); gZoneC = -1; }      /* la flèche pour le menu ; le bon curseur ensuite */
    if (p.v < H_BARRE) {
        if (PtInRect(p, &rUrl)) {
            Rect v = (**gUrl).viewRect;
            if (ev->modifiers & controlKey) { url_contexte(p, ev->where); return; }
            if (!gUrlActif) { url_activer(true); while (StillDown()) ; }        /* premier clic : toute l'adresse */
            else { port(); ClipRect(&v); TEClick(p, (ev->modifiers & shiftKey) != 0, gUrl); clip_tout(); gAnnul.frappe = false; }
            return;
        }
        port_theme();
        if (!FindControl(p, gF, &c)) { port(); return; }
        if (!TrackControl(c, p, NULL)) c = NULL;
        port();
        if (!g_appearance && c && c != gGo) dessiner_barre();
        if (c == gB[0]) retour();
        else if (c == gB[1]) { url_activer(false); aller(gAccueil, NULL, NULL); }
        else if (c == gB[2]) { url_activer(false); aller(gRecherche, NULL, NULL); }
        else if (c && c == gGo) aller_saisie();
        return;
    }
    if (PtInRect(p, &rSep)) { tirer_bord(p); return; }
    if (PtInRect(p, &rCol)) {
        if (gAscCol && (**gAscCol).contrlVis && PtInRect(p, &(**gAscCol).contrlRect)) {
            static ControlActionUPP a;
            if (!a) a = NewControlActionUPP(col_action);
            if (TestControl(gAscCol, p) == kControlIndicatorPart) { TrackControl(gAscCol, p, NULL); col_action(gAscCol, 0); }
            else TrackControl(gAscCol, p, a);
            return;
        }
        k = (short)((p.v - rCol.top) / H_RANG + gHautCol);
        if (ev->modifiers & controlKey) { colonne_contexte(k, ev->where); return; }
        if (k >= gNR) return;
        if (gRang[k] >= 0) { onglet_activer(gRang[k]); return; }
        k = (short)(-1 - gRang[k]); gGr[k].ouvert = !gGr[k].ouvert; colonne_maj(false);      /* tout le rang vaut le triangle */
        return;
    }
    if (gUrlActif) url_activer(false);
    if (FindControl(p, gF, &c) && c && vue_controle(c, p, ev)) return;
    vue_clic(p, ev);
}

static void touche(const EventRecord *ev)
{
    char c = (char)(ev->message & charCodeMask);
    Rect v;
    if (ev->modifiers & cmdKey) {
        if (!gUrlActif && !vue_champ_actif()) {
            if (c == 28 || c == '[') { retour(); return; }
            if (vue_touche(c, ev)) return;                              /* Cmd-flèches : haut et bas de page */
        }
        menus_maj();
        commande(MenuKey(c));
        return;
    }
    if (gUrlActif) {
        if (c == '\r' || c == 3) { aller_saisie(); return; }
        if (c == 27) { gUrlTouche = false; url_montrer(gP.url); url_activer(false); return; }
        if (c == '\t') { url_activer(false); vue_touche(c, ev); return; }
        v = (**gUrl).viewRect;
        port(); ClipRect(&v);
        if (c < 28 || c > 31) { annul_noter(&gAnnul, gUrl, true); gUrlTouche = true; } else gAnnul.frappe = false;
        if ((**gUrl).teLength < NAV_URL * 2 - 20 || c == 8 || (c >= 28 && c <= 31)) TEKey(c, gUrl); else SysBeep(1);
        clip_tout();
        return;
    }
    if (vue_touche(c, ev)) return;
    if (c == 8) retour();
    else if (c == 27 && nav_page_occupee(&gP)) nav_page_arreter(&gP);
}

static void zone_ideale(void)                                             /* case de zoom : la taille utile, le bureau reste accessible */
{
    Rect e = qd.screenBits.bounds;
    WStateData *w;
    short l = (short)(e.right - 90);
    if (l > 1000) l = 1000;
    if (!((WindowPeek)gF)->dataHandle) return;
    w = *(WStateData **)((WindowPeek)gF)->dataHandle;
    SetRect(&w->stdState, 6, 42, (short)(6 + l), (short)(e.bottom - 40));
}

static void evenement(EventRecord *ev)
{
    WindowPtr w;
    short part;
    switch (ev->what) {
    case mouseDown:
        part = FindWindow(ev->where, &w);
        switch (part) {
        case inMenuBar: menus_maj(); commande(MenuSelect(ev->where)); break;
        case inSysWindow: SystemClick(ev, w); break;
        case inDrag: DragWindow(w, ev->where, &qd.screenBits.bounds); break;
        case inGoAway: if (TrackGoAway(w, ev->where)) gQuitter = true; break;
        case inGrow: {
            Rect lim; long t;
            SetRect(&lim, 420, 240, 4000, 4000);
            t = GrowWindow(w, ev->where, &lim);
            if (t) { port(); SizeWindow(w, (short)(t & 0xFFFF), (short)(t >> 16), true); placer(); port(); InvalRect(&w->portRect); }
            break;
        }
        case inZoomIn: case inZoomOut:
            zone_ideale();
            if (TrackBox(w, ev->where, part)) { port(); EraseRect(&w->portRect); ZoomWindow(w, part, false); placer(); port(); InvalRect(&w->portRect); }
            break;
        case inContent: if (w != FrontWindow()) SelectWindow(w); else if (w == gF) clic(ev); break;      /* premier clic : activer, c'est tout */
        }
        break;
    case keyDown: case autoKey: touche(ev); break;
    case updateEvt:
        w = (WindowPtr)ev->message;
        BeginUpdate(w);
        if (w == gF) dessiner();
        EndUpdate(w);
        break;
    case activateEvt:
        if ((WindowPtr)ev->message != gF) break;
        gActif = (ev->modifiers & activeFlag) != 0;
        port_theme();
        { int k; for (k = 1; k < 3; k++) HiliteControl(gB[k], (short)(gActif ? 0 : 255)); HiliteControl(gGo, (short)(gActif ? 0 : 255)); }
        boutons_maj();
        vue_activer(gActif);
        port();
        if (gUrlActif) { Rect v = (**gUrl).viewRect; ClipRect(&v); if (gActif) TEActivate(gUrl); else TEDeactivate(gUrl); clip_tout(); }
        InvalRect(&gF->portRect);
        break;
    case osEvt:
        if (((ev->message >> 24) & 0xFF) == suspendResumeMessage) { gDevant = (ev->message & resumeFlag) != 0; if (gDevant) TEFromScrap(); }
        break;
    case kHighLevelEvent: AEProcessAppleEvent(ev); break;
    }
}

/* Ce que la page annonce */
static void suite(int e)
{
    if (e & NP_NOUVELLE) {
        const char *f = strchr(gP.url, '#');
        gRefaire = false;
        gNoter = true;
        gUrlTouche = gUrlTouche && gUrlActif;
        if (gO[gA]->ff == -1 && gP.ff > 0) firefox_naissance();
        onglet_nommer(gO[gA], gP.url, gP.titre[0] && !gErreur ? gP.titre : nom_adresse(gP.url));
        dessiner_rang(gA);
        journal("Page lue, mise en page...");
        page_montrer();
        if (f) vue_ancre(f + 1);
        if (!gErreur && !gP.ff && !strncmp(gP.url, "http", 4)) entree_ajouter(gHist, &gNHist, gP.url, gP.titre);
        journal_n("Page affichée, instructions :", gP.doc.nop);
        journal_n("  mémoire libre (Ko) :", (long)(TempFreeMem() / 1024));
    } else if (e & NP_CONTENU) {
        const char *f = strchr(gP.url, '#');
        if (gP.ff) { onglet_nommer(gO[gA], gP.url, gP.titre[0] ? gP.titre : nom_adresse(gP.url)); dessiner_rang(gA); page_montrer(); }
        else vue_page();
        if (f && !gP.defil) vue_ancre(f + 1);
    }
    if (e & NP_TAILLES) gRefaire = true;
    if ((e & NP_IMAGE) && !gRefaire) vue_image(gP.image_venue);
    if (e & NP_FICHIER) { gP.vers[0] = 0; fichier_recu(); }
    if (e & NP_ERREUR) page_erreur();
}

static void curseur(void)
{
    Point p;
    short z;
    if (!gDevant || FrontWindow() != gF) { gZoneC = -1; return; }
    port();
    GetMouse(&p);
    if (!PtInRgn(p, gF->visRgn)) z = 0;
    else if (PtInRect(p, &rPage)) { vue_curseur(p); gZoneC = 9; return; }
    else z = PtInRect(p, &rSep) ? 1 : PtInRect(p, &rUrl) ? 2 : 0;
    if (gZoneC == 9) vue_curseur(p);                                      /* sorti de la page : plus de lien survolé */
    if (z == gZoneC) return;
    gZoneC = z;
    if (z == 2) SetCursor(*GetCursor(iBeamCursor));
    else if (z == 1 && g_appearance) SetThemeCursor(kThemeResizeLeftRightCursor);
    else SetCursor(&qd.arrow);
}

/* --- Apple events ----------------------------------------------------------------------------------------------------------------------------------------- */

static pascal OSErr ae_quitter(const AppleEvent *a, AppleEvent *r, long c) { (void)a; (void)r; (void)c; gQuitter = true; return noErr; }
static pascal OSErr ae_rien(const AppleEvent *a, AppleEvent *r, long c) { (void)a; (void)r; (void)c; return noErr; }
static pascal OSErr ae_ouvrir(const AppleEvent *a, AppleEvent *r, long c)   /* fichiers d'onglets ouverts depuis le Finder */
{
    AEDescList l;
    long n = 0, k;
    (void)r; (void)c;
    if (AEGetParamDesc(a, keyDirectObject, typeAEList, &l)) return noErr;
    AECountItems(&l, &n);
    for (k = 1; k <= n; k++) { FSSpec fs; AEKeyword w; DescType t; Size s; if (!AEGetNthPtr(&l, k, typeFSS, &w, &t, &fs, sizeof fs, &s) && gF) onglet_fichier(&fs); }
    AEDisposeDesc(&l);
    return noErr;
}
static pascal OSErr ae_adresse(const AppleEvent *a, AppleEvent *r, long c)  /* adresse envoyée par une autre application */
{
    char u[NAV_URL], v[NAV_URL * 2];
    DescType t; Size n = 0;
    OSErr e = AEGetParamPtr(a, keyDirectObject, typeChar, &t, u, sizeof u - 1, &n);
    (void)r; (void)c;
    if (e) return e;
    u[n < (Size)sizeof u ? n : (Size)sizeof u - 1] = 0;
    if (gF && nav_saisie(u, v, sizeof v) && !strncmp(v, "http", 4)) onglet_nouveau(v, false);
    return noErr;
}

/* --- Lancement ------------------------------------------------------------------------------------------------------------------------------------------------ */

static ControlHandle bouton(short x, short l, short ic)
{
    Rect r;
    SetRect(&r, x, 3, (short)(x + l), 23);
    if (ic && g_appearance) return NewControl(gF, &r, P("\p"), true, 0, kControlContentIconSuiteRes, ic, kControlBevelButtonSmallBevelProc, 0);
    return NewControl(gF, &r, ic ? P("\p") : P("\pGo"), true, 0, 0, 1, pushButProc, 0);
}

/* Au journal : la machine, le système, ce qui est là */
static void machine_noter(void)
{
    long v = 0, c = 0;
    char m[120];
    Gestalt(gestaltSystemVersion, &v);
    strcpy(m, "Mac OS "); nombre(m + strlen(m), (unsigned long)(((v >> 12) & 15) * 10 + ((v >> 8) & 15)));
    strcat(m, "."); nombre(m + strlen(m), (unsigned long)((v >> 4) & 15)); strcat(m, "."); nombre(m + strlen(m), (unsigned long)(v & 15));
    if (Gestalt(gestaltMacOSCompatibilityBoxAttr, &c) == noErr && (c & (1L << gestaltMacOSCompatibilityBoxPresent))) strcat(m, " (Classic)");
    if (Gestalt(gestaltNativeCPUtype, &v) == noErr) { strcat(m, ", processeur "); nombre(m + strlen(m), (unsigned long)v); }
    strcat(m, g_appearance ? ", Appearance" : ", sans Appearance");
    journal(m);
}

static void creer_fenetre(void)
{
    Rect e = qd.screenBits.bounds, r, z;
    short k;
    SetRect(&z, 0, 0, 100, 13);
    if (fenetre_remettre(&gFen, &e, gEcranL, gEcranH, 420, 240)) journal("Écran plus petit : fenêtre ramenée dedans.");
    gEcranL = e.right; gEcranH = e.bottom;
    if (gFen.right - gFen.left < 420 || gFen.bottom - gFen.top < 240 || gFen.left > e.right - 60 || gFen.top > e.bottom - 40 || gFen.top < 20 || gFen.right < 60)
        SetRect(&gFen, 6, 42, (short)(e.right - 100 > 950 ? 950 : e.right - 100), (short)(e.bottom - 50));
    r = gFen;
    gF = NewCWindow(NULL, &r, P("\pPlumeWeb"), false, zoomDocProc, (WindowPtr)-1, true, 0);
    port();
    for (k = 0; k < 3; k++) gB[k] = bouton((short)(4 + 27 * k), 25, (short)(rIcRetour + k));
    gGo = bouton(0, 40, 0);
    SetRect(&r, 0, 0, 16, 60);
    gAscCol = NewControl(gF, &r, P("\p"), false, 0, 0, 0, g_appearance ? kControlScrollBarProc : scrollBarProc, 0);
    TextFont(kFontIDGeneva); TextSize(10);
    gUrl = TENew(&z, &z);
    (**gUrl).crOnly = -1; TEAutoView(true, gUrl);
    vue_creer(gF, &gP, gTaille);
    placer();
    ShowWindow(gF);
}

int main(void)
{
    EventRecord ev;
    long g = 0;
    int k;
    short actif;
    long reseau;
    SetApplLimit((Ptr)((char *)GetApplLimit() - 160L * 1024));            /* pile : chiffrement et images */
    MaxApplZone();
    for (k = 0; k < 16; k++) MoreMasters();
    journal_pile_peindre();
    InitGraf(&qd.thePort); InitFonts(); InitWindows(); InitMenus(); TEInit(); InitDialogs(NULL); InitCursor();
    FlushEvents(everyEvent, 0);
    g_appearance = Gestalt(gestaltAppearanceAttr, &g) == noErr && (g & 1);
    if (g_appearance) RegisterAppearanceClient();
    AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, NewAEEventHandlerUPP(ae_rien), 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, NewAEEventHandlerUPP(ae_ouvrir), 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEPrintDocuments, NewAEEventHandlerUPP(ae_rien), 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, NewAEEventHandlerUPP(ae_quitter), 0, false);
    AEInstallEventHandler('GURL', 'GURL', NewAEEventHandlerUPP(ae_adresse), 0, false);

    g_langue = GetScriptVariable(smRoman, smScriptLang) == langFrench ? LANGUE_FR : LANGUE_EN;
    nav_page_init(&gP);
    ouvrir_tabs();
    actif = reglages_lire();
    journal_ouvrir();                                                     /* chaque étape y laisse une ligne, écrite aussitôt : la dernière dit où ça s'est arrêté */
    machine_noter();
    glisser_ouvrir();
    creer_menus();
    TEFromScrap();
    reseau = reseau_ouvrir();                                             /* avant la fenêtre, comme Plume */
    creer_fenetre();
    journal("Fenêtre ouverte.");
    if (reseau) alerte(L("Le réseau (Open Transport) n'a pas pu démarrer.", "The network (Open Transport) could not start."),
                                 L("Les onglets enregistrés restent lisibles.", "Saved tabs can still be read."));
    if (gTabE) { char m[200]; strcpy(m, L("Dossier « tabs » impossible à créer : les onglets ne seront pas gardés (disque verrouillé ?).", "Cannot create the \"tabs\" folder: tabs will not be kept (locked disk?).")); dire(m); journal_n("Dossier tabs, erreur", gTabE); }
    if (gNO) onglet_montrer(actif >= 0 && actif < gNO ? actif : 0);
    else onglet_nouveau(gAccueil, false);

    while (!gQuitter) {
        Boolean depots = depots_suivre(), occupe = depots || nav_page_occupee(&gP) || gP.etat == PG_STYLES, travail = vue_travail();
        long attente = occupe || travail ? 1 : gDevant ? 12 : 60;
        static Boolean bouge;
        if (bouge) attente = 0;
        port();
        if (WaitNextEvent(everyEvent, &ev, attente, NULL)) evenement(&ev);
        else if (gUrlActif && gActif) { Rect v = (**gUrl).viewRect; port(); ClipRect(&v); TEIdle(gUrl); clip_tout(); }
        {   /* le réseau, 1/20 s au plus par tour */
            unsigned long t0 = TickCount();
            int b = 0, e;
            do { e = nav_page_pomper(&gP, vue_hauteur(), &b); if (e) suite(e); } while (b && !e && TickCount() - t0 < 3);
            bouge = b != 0;
        }
        if (gRefaire && !StillDown()) {                                   /* images de taille inconnue : une mise en page pour plusieurs */
            static unsigned long quand;
            if (TickCount() - quand > 20) { gRefaire = false; vue_refaire(); quand = TickCount(); }
        }
        firefox_suivre();
        vue_repos();
        etat_maj(false);
        curseur();
    }
    {   /* au revoir : l'onglet actif sur le disque, les pages temporaires effacées */
        Point p = { 0, 0 };
        port(); LocalToGlobal(&p);
        gFen = (**GetMainDevice()).gdRect; gEcranL = gFen.right; gEcranH = gFen.bottom;                  /* il a pu changer depuis le lancement */
        gFen = gF->portRect; OffsetRect(&gFen, p.h, p.v);
        if (gA >= 0) ranger();
        for (k = 0; k < gNO; k++) retours_oublier(gO[k]);
        reglages_ecrire();
    }
    for (k = 0; k < DEPOTS; k++) if (gDep[k].r) { nav_net_oublier(gDep[k].r); if (gDep[k].pose) FSpDelete(&gDep[k].fs); }
    ff_fermer();
    nav_net_fermer();
    reseau_fermer();
    journal_bilan();
    journal("Fin normale.");
    return 0;
}
