/* Essais de l'onglet Images hors Mac : images.c est compilé tel quel avec
 * une boîte à outils simulée (tests/stub_img), un réseau simulé (réponses de
 * Commons fabriquées) et un bureau en mémoire. Voir tests/images.sh.
 * Vérifie : la requête de recherche, l'ordre des résultats, le texte des
 * licences et auteurs, les vignettes réduites (transparence sur blanc),
 * la reprise après « HTTP 429 », le téléchargement (WebP converti, PNG tel
 * quel, SVG demandé en PNG, noms MacRoman de 31 caractères, doublons),
 * et que changer de page rend toutes les vignettes. */
#include "../src/images.c"
#include "Drag.h"
#include <stdio.h>

/* --- Boîte à outils simulée ------------------------------------------------ */
QDGlobals qd;
static unsigned long ticks = 1000;
static int gworlds_vivants;
static WindowRecord fenetre;
unsigned long TickCount(void) { return ticks; }
UInt32 GetDblTime(void) { return 30; }
void SetRect(Rect *r, short l, short t, short ri, short b) { r->left = l; r->top = t; r->right = ri; r->bottom = b; }
void InsetRect(Rect *r, short dh, short dv) { r->left += dh; r->right -= dh; r->top += dv; r->bottom -= dv; }
Boolean PtInRect(Point p, const Rect *r) { return p.h >= r->left && p.h < r->right && p.v >= r->top && p.v < r->bottom; }
void InvalRect(const Rect *r) { (void)r; }
void GetPort(GrafPtr *p) { *p = (GrafPtr)&fenetre; }
void SetPort(GrafPtr p) { (void)p; }
void BackPat(const Pattern *p) { (void)p; }
void RGBBackColor(const RGBColor *c) { (void)c; }
void RGBForeColor(const RGBColor *c) { (void)c; }
void PenNormal(void) {}
void PenSize(short h, short v) { (void)h; (void)v; }
void FrameRect(const Rect *r) { (void)r; }
void TextFont(short f) { (void)f; } void TextSize(short s) { (void)s; } void TextFace(short f) { (void)f; } void TextMode(short m) { (void)m; }
void MoveTo(short h, short v) { (void)h; (void)v; }
void DrawText(const void *t, short d, short n) { (void)t; (void)d; (void)n; }
void DrawString(const unsigned char *s) { (void)s; }
void DrawChar(short c) { (void)c; }
short TextWidth(const void *t, short d, short n) { (void)t; (void)d; return (short)(n * 6); }
short StringWidth(const unsigned char *s) { return (short)(s[0] * 6); }
void GetFontInfo(FontInfo *f) { f->ascent = 9; f->descent = 2; f->widMax = 9; f->leading = 0; }   /* Geneva 9 */
void LMGetHiliteRGB(RGBColor *c) { c->red = c->green = 0; c->blue = 0xFFFF; }
static PixMap ecran_pm = { 0, 0, { 0, 0, 0, 0 }, 32 }; static PixMapPtr ecran_pp = &ecran_pm;
static GDevice ecran_gd = { &ecran_pp }; static GDevice *ecran_gp = &ecran_gd;
GDHandle GetMainDevice(void) { return &ecran_gp; }
void SetThemeTextColor(short c, SInt16 p, Boolean k) { (void)c; (void)p; (void)k; }
PixMapHandle GetGWorldPixMap(GWorldPtr g) { return g->pm; }
Boolean LockPixels(PixMapHandle p) { (void)p; return true; }
void UnlockPixels(PixMapHandle p) { (void)p; }
Ptr GetPixBaseAddr(PixMapHandle p) { return (**p).baseAddr; }
OSErr NewGWorld(GWorldPtr *g, short prof, const Rect *r, void *ct, void *gd, long flags)
{
    GWorld *w = calloc(1, sizeof *w);
    PixMapPtr *h = malloc(sizeof *h);
    short rb = (short)((r->right - r->left) * 4 + 8);         /* rangées plus larges que l'image, comme sur Mac */
    (void)prof; (void)ct; (void)gd; (void)flags;
    *h = calloc(1, sizeof(PixMap));
    (**h).rowBytes = (short)(rb | 0x8000);
    (**h).bounds = *r;
    (**h).baseAddr = malloc((size_t)rb * (size_t)(r->bottom - r->top));
    w->pm = h;
    *g = w;
    gworlds_vivants++;
    return noErr;
}
void DisposeGWorld(GWorldPtr g) { free((**g->pm).baseAddr); free(*g->pm); free(g->pm); free(g); gworlds_vivants--; }
void CopyBits(const BitMap *s, const BitMap *d, const Rect *sr, const Rect *dr, short m, void *rgn)
{ (void)s; (void)d; (void)sr; (void)dr; (void)m; (void)rgn; }
static int nb_controles;
ControlHandle NewControl(WindowPtr w, const Rect *r, ConstStr255Param t, Boolean vis, short v, short mi, short ma, short proc, long ref)
{
    ControlRecord **h = malloc(sizeof *h);
    (void)w; (void)t; (void)vis; (void)v; (void)mi; (void)ma; (void)proc; (void)ref;
    *h = calloc(1, sizeof(ControlRecord));
    (**h).contrlRect = *r;
    (**h).actif = 1;
    nb_controles++;
    return h;
}
OSErr SetControlData(ControlHandle c, short p, long t, Size n, Ptr d) { (void)c; (void)p; (void)t; (void)n; (void)d; return 0; }
OSErr EmbedControl(ControlHandle c, ControlHandle d) { (void)c; (void)d; return 0; }
void MoveControl(ControlHandle c, short h, short v) { Rect *r = &(**c).contrlRect; r->right += h - r->left; r->bottom += v - r->top; r->left = h; r->top = v; }
void SizeControl(ControlHandle c, short w, short h) { Rect *r = &(**c).contrlRect; r->right = r->left + w; r->bottom = r->top + h; }
Boolean IsControlActive(ControlHandle c) { return (Boolean)(**c).actif; }
OSErr ActivateControl(ControlHandle c) { (**c).actif = 1; return 0; }
OSErr DeactivateControl(ControlHandle c) { (**c).actif = 0; return 0; }
void SetControlTitle(ControlHandle c, ConstStr255Param t) { memcpy((**c).titre, t, (size_t)t[0] + 1); }
short GetControlValue(ControlHandle c) { return (**c).valeur; }                       /* 1.0d22 : liste « Taille » */
void SetControlValue(ControlHandle c, short v) { (**c).valeur = v; }
static MenuRec menu_taille, *menu_taille_ptr = &menu_taille;
MenuHandle NewMenu(short id, ConstStr255Param t) { (void)id; (void)t; return &menu_taille_ptr; }
void AppendMenu(MenuHandle m, ConstStr255Param t) { (void)t; (**m).n++; }
void InsertMenu(MenuHandle m, short a) { (void)m; (void)a; }
void SetMenuItemText(MenuHandle m, short i, ConstStr255Param t) { if (i >= 1 && i <= 8) memcpy((**m).art[i - 1], t, (size_t)t[0] + 1); }
static short taille_gardee;
static void r_taille(short t) { taille_gardee = t; }

/* --- Bureau en mémoire ------------------------------------------------------ */
typedef struct { unsigned char nom[64]; OSType type, cre; unsigned char *d; long n, pos; int pris;
                 unsigned char *rsrc; long nr; } Fichier;
static Fichier bureau[64];
static long dossier_de[64];                     /* d25 : où chaque fichier a été créé */
static int cherche(const unsigned char *nom)
{
    int i;
    for (i = 0; i < 64; i++) if (bureau[i].pris && !memcmp(bureau[i].nom, nom, (size_t)nom[0] + 1)) return i;
    return -1;
}
OSErr FindFolder(short v, OSType t, Boolean c, short *vr, long *dir) { (void)v; (void)t; (void)c; *vr = -1; *dir = 2; return 0; }
static unsigned short vol_attributs = 0;         /* 1.0d23 : disque du bureau simulé */
static unsigned short vol_libres = 60000;        /* blocs de 4 Ko libres : 234 Mo */
OSErr PBHGetVInfoSync(HParamBlockRec *pb)
{
    if (pb->volumeParam.ioVRefNum != -1) return -35;   /* nsvErr */
    pb->volumeParam.ioVAtrb = vol_attributs; pb->volumeParam.ioVFrBlk = vol_libres; pb->volumeParam.ioVAlBlkSiz = 4096;
    return 0;
}
OSErr FSMakeFSSpec(short vref, long dir, ConstStr255Param nom, FSSpec *fs)
{
    fs->vRefNum = vref; fs->parID = dir; memcpy(fs->name, nom, (size_t)nom[0] + 1);
    return cherche(nom) >= 0 ? noErr : fnfErr;
}
OSErr FSpCreate(const FSSpec *fs, OSType cre, OSType type, short s)
{
    int i;
    (void)s;
    if (cherche(fs->name) >= 0) return dupFNErr;
    for (i = 0; i < 64 && bureau[i].pris; i++) ;
    if (i == 64) { printf("bureau d'essai plein\n"); exit(2); }
    memset(&bureau[i], 0, sizeof bureau[i]);
    dossier_de[i] = fs->parID;
    memcpy(bureau[i].nom, fs->name, (size_t)fs->name[0] + 1);
    bureau[i].type = type; bureau[i].cre = cre; bureau[i].pris = 1;
    return noErr;
}
OSErr FSpOpenDF(const FSSpec *fs, char p, short *ref) { int i = cherche(fs->name); (void)p; if (i < 0) return fnfErr; bureau[i].pos = 0; *ref = (short)(i + 1); return 0; }
OSErr FSWrite(short ref, long *n, const void *p)
{
    Fichier *f = &bureau[ref - 1];
    if (f->pos + *n > f->n) { f->d = realloc(f->d, (size_t)(f->pos + *n)); f->n = f->pos + *n; }
    memcpy(f->d + f->pos, p, (size_t)*n); f->pos += *n;
    return 0;
}
OSErr FSRead(short ref, long *n, void *p)
{
    Fichier *f = &bureau[ref - 1];
    long reste = f->n - f->pos;
    if (*n > reste) *n = reste;
    memcpy(p, f->d + f->pos, (size_t)*n); f->pos += *n;
    return f->pos >= f->n ? eofErr : 0;
}
OSErr FSClose(short ref) { (void)ref; return 0; }
OSErr SetEOF(short ref, long n) { bureau[ref - 1].n = n; return 0; }
OSErr FlushVol(void *n, short v) { (void)n; (void)v; return 0; }
OSErr FSpDelete(const FSSpec *fs) { int i = cherche(fs->name); if (i >= 0) { free(bureau[i].d); free(bureau[i].rsrc); bureau[i].pris = 0; } return 0; }
OSErr FSpGetFInfo(const FSSpec *fs, FInfo *f) { int i = cherche(fs->name); if (i < 0) return fnfErr; memset(f, 0, sizeof *f); f->fdType = bureau[i].type; f->fdCreator = bureau[i].cre; return 0; }
OSErr FSpSetFInfo(const FSSpec *fs, const FInfo *f) { int i = cherche(fs->name); if (i < 0) return fnfErr; bureau[i].type = f->fdType; bureau[i].cre = f->fdCreator; return 0; }
OSErr FSpRename(const FSSpec *fs, ConstStr255Param nom) { int i = cherche(fs->name); if (i < 0) return fnfErr; if (cherche(nom) >= 0) return dupFNErr; memcpy(bureau[i].nom, nom, (size_t)nom[0] + 1); return 0; }
/* --- menu contextuel simulé (d25 ; le vrai : test_menu.c) --------------------- */
static char menu_vu[200], menu_choix, presse_vu[600];
void menu_ctx_debut(void) { menu_vu[0] = 0; }
void menu_ctx_article(char c, const char *u8) { (void)c; if (menu_vu[0]) strcat(menu_vu, "|"); strcat(menu_vu, u8); }
char menu_ctx_choisir(Point p) { (void)p; return menu_choix; }
void presse_papiers(const char *u8) { strncpy(presse_vu, u8, sizeof presse_vu - 1); }

/* --- Drag Manager simulé (d25) : le vrai commun/glisser.c tourne ici ----------- */
static int lacher;                               /* où tombe l'image : 0 ailleurs, 1 un dossier (55), 2 un fichier, 3 geste abandonné */
static int bouge;                                /* la souris part-elle, bouton tenu ? */
static int regions, descs;
struct Glisse { DragSendDataUPP envoi; PromiseHFSFlavor promesse; Rect contour; FSSpec rendu; int demandes; };
static struct Glisse gl;
static Rect contour_vu; static FSSpec rendu; static PromiseHFSFlavor promesse_vue;
void LocalToGlobal(Point *p) { p->h += 100; p->v += 40; }
RgnHandle NewRgn(void) { RgnHandle r = malloc(sizeof *r); *r = calloc(1, sizeof(Rect)); regions++; return r; }
void DisposeRgn(RgnHandle r) { free(*r); free(r); regions--; }
void RectRgn(RgnHandle r, const Rect *q) { **r = *q; }
void DiffRgn(RgnHandle a, RgnHandle b, RgnHandle c) { (void)b; **c = **a; }
OSErr AECoerceDesc(const AEDesc *a, OSType t, AEDesc *b)
{
    if (a->descriptorType != 'alis' || t != typeFSS) return -1700;
    b->descriptorType = t; b->dataHandle = malloc(sizeof(Ptr)); *b->dataHandle = malloc(sizeof(FSSpec));
    memcpy(*b->dataHandle, *a->dataHandle, sizeof(FSSpec)); descs++;
    return 0;
}
OSErr AEDisposeDesc(AEDesc *a) { if (a->dataHandle) { free(*a->dataHandle); free(a->dataHandle); a->dataHandle = NULL; descs--; } return 0; }
OSErr PBGetCatInfoSync(CInfoPBRec *p) { p->dirInfo.ioFlAttrib = lacher == 2 ? 0 : ioDirMask; p->dirInfo.ioDrDirID = 55; return 0; }
static OSErr f_nouveau(DragReference *d) { memset(&gl, 0, sizeof gl); *d = &gl; return 0; }
static OSErr f_jeter(DragReference d) { (void)d; return 0; }
static OSErr f_saveur(DragReference d, ItemReference i, FlavorType t, const void *p, Size n, FlavorFlags f) { (void)i; (void)f; if (t == 'phfs' && n == sizeof d->promesse) memcpy(&d->promesse, p, (size_t)n); return 0; }
static OSErr f_envoi(DragReference d, DragSendDataUPP u, void *r) { (void)r; d->envoi = u; return 0; }
static OSErr f_bords(DragReference d, ItemReference i, const Rect *r) { (void)i; d->contour = *r; return 0; }
static OSErr f_lieu(DragReference d, AEDesc *a)
{
    FSSpec dos = { -1, 2, "\007Dossier" };
    (void)d; a->descriptorType = 'alis'; a->dataHandle = malloc(sizeof(Ptr)); *a->dataHandle = malloc(sizeof dos); memcpy(*a->dataHandle, &dos, sizeof dos); descs++;
    return 0;
}
static OSErr f_donner(DragReference d, ItemReference i, FlavorType t, const void *p, Size n, UInt32 o) { (void)i; (void)o; if (t == 'fssP' && n == sizeof d->rendu) memcpy(&d->rendu, p, (size_t)n); return 0; }
static OSErr f_suivre(DragReference d, const EventRecord *ev, RgnHandle r)
{
    OSErr e;
    (void)ev; (void)r;
    contour_vu = d->contour; promesse_vue = d->promesse;
    if (lacher == 0) return dragNotAcceptedErr;
    if (lacher == 3) return userCanceledErr;
    if (d->envoi('zzzz', NULL, 1, d) != badDragFlavorErr) return -1;
    if ((e = d->envoi(d->promesse.promisedFlavor, NULL, 1, d)) != 0) return e;      /* le Finder réclame le fichier, */
    if ((e = d->envoi(d->promesse.promisedFlavor, NULL, 1, d)) != 0) return e;      /* parfois deux fois */
    rendu = d->rendu;
    return 0;
}
static Boolean f_partie(Point p) { (void)p; return (Boolean)bouge; }
OSErr GetSharedLibrary(ConstStr63Param n, int a, int b, CFragConnectionID *c, Ptr *p, Str255 e) { (void)n; (void)a; (void)b; (void)p; (void)e; *c = &gl; return 0; }
OSErr FindSymbol(CFragConnectionID c, ConstStr255Param n, Ptr *p, CFragSymbolClass *k)
{
    static const struct { const char *nom; void *f; } T[] = { {"NewDrag", f_nouveau}, {"DisposeDrag", f_jeter}, {"AddDragItemFlavor", f_saveur}, {"SetDragSendProc", f_envoi},
        {"SetDragItemBounds", f_bords}, {"TrackDrag", f_suivre}, {"GetDropLocation", f_lieu}, {"SetDragItemFlavorData", f_donner}, {"WaitMouseMoved", f_partie} };
    size_t i;
    (void)c; (void)k;
    for (i = 0; i < sizeof T / sizeof T[0]; i++) if (!strcmp((const char *)n + 1, T[i].nom)) { *p = (Ptr)T[i].f; return 0; }     /* « \p » : un octet, ici comme là-bas */
    return -1;
}
short Gestalt(unsigned long s, long *r) { *r = 1; return s == gestaltDragMgrAttr ? 0 : -5551; }

/* Icône : la fourche posée est gardée pour être examinée */
OSErr cv_icone_poser(const FSSpec *fs, const unsigned char *f, long n)
{
    int i = cherche(fs->name);
    if (i < 0) return fnfErr;
    free(bureau[i].rsrc);
    bureau[i].rsrc = malloc((size_t)n); memcpy(bureau[i].rsrc, f, (size_t)n); bureau[i].nr = n;
    return 0;
}
/* Pixel (x, y) de l'il32 de la fourche, couche c : -1 si absent */
static int pixel_icone(const Fichier *f, int x, int y, int c)
{
    unsigned char plan[1024];
    const unsigned char *p = NULL, *fin;
    long i;
    int k, o = 0;
    if (!f->rsrc || !cv_icone_presente(f->rsrc, (size_t)f->nr)) return -1;
    for (i = 0; i + 8 < f->nr; i++) if (!memcmp(f->rsrc + i, "il32", 4)) { p = f->rsrc + i + 8; break; }
    if (!p) return -1;
    fin = f->rsrc + f->nr;
    for (k = 0; k <= c; k++)
        for (o = 0; o < 1024 && p < fin; ) {
            int n = *p++;
            if (n < 0x80) { memcpy(plan + o, p, (size_t)n + 1); o += n + 1; p += n + 1; }
            else { memset(plan + o, *p++, (size_t)n - 125); o += n - 125; }
        }
    return plan[y * 32 + x];
}

/* --- Reste de Plume -------------------------------------------------------- */
void journal(const char *u8) { (void)u8; }
void journal_n(const char *u8, long n) { (void)u8; (void)n; }
unsigned long cv_mem_libre_ko(void) { return 500000; }

/* --- Réseau simulé : réponses selon l'adresse demandée ------------------- */
static char dir_jeu[512];
static char hote_dem[128], chemin_dem[4096];
static int nb_demandes, statut_429_restants;
static unsigned char *lire_jeu(const char *nom, size_t *n)
{
    char p[700]; FILE *f; unsigned char *d; long t;
    snprintf(p, sizeof p, "%s/%s", dir_jeu, nom);
    f = fopen(p, "rb");
    if (!f) { fprintf(stderr, "fichier d'essai absent : %s\n", p); exit(2); }
    fseek(f, 0, SEEK_END); t = ftell(f); fseek(f, 0, SEEK_SET);
    d = malloc((size_t)t + 1); if (fread(d, 1, (size_t)t, f) != (size_t)t) exit(2); fclose(f);
    *n = (size_t)t;
    return d;
}
int req_demarrer_http(Requete *r, const char *h, const char *c, int clair)
{
    req_liberer(r);
    r->clair = clair;
    strcpy(hote_dem, h); strcpy(chemin_dem, c);
    nb_demandes++;
    r->etat = REQ_EN_COURS;
    r->actif = 1;
    return 0;
}
int req_demarrer_get(Requete *r, const char *h, const char *c) { return req_demarrer_http(r, h, c, 0); }
/* d19 : liste des chemins demandés ; réponse de Commons pour des titres
 * « File:Taille LxH nK.png » (taille dans le titre) */
static char demandes[200000];
static size_t demandes_n;
static int compte(const char *motif) { int k = 0; const char *p = demandes; while ((p = strstr(p, motif)) != NULL) { k++; p++; } return k; }
static char *titres_taille(const char *chemin, size_t *n)
{
    char *o = malloc(100000), t[300];
    const char *p = strstr(chemin, "&titles=") + 8;
    size_t k = 0;
    int premier = 1;
    *n = (size_t)sprintf(o, "{\"batchcomplete\":true,\"query\":{\"pages\":[");
    while (1) {
        int w = 0, h = 0;
        if (!*p || !strncmp(p, "%7C", 3)) {
            t[k] = 0;
            if (sscanf(t, "File:Taille %dx%d", &w, &h) == 2)
                *n += (size_t)sprintf(o + *n, "%s{\"ns\":6,\"title\":\"%s\",\"imageinfo\":[{\"size\":1000,\"width\":%d,"
                    "\"height\":%d,\"thumburl\":\"https://upload.wikimedia.org/wikipedia/commons/thumb/a/ab/t/250px-taille.jpg\","
                    "\"url\":\"https://upload.wikimedia.org/wikipedia/commons/a/ab/t.png\",\"mime\":\"image/png\"}]}",
                    premier ? "" : ",", t, w, h);
            premier = 0;
            k = 0;
            if (!*p) break;
            p += 3;
            continue;
        }
        if (*p == '%' && p[1] && p[2]) { unsigned v; sscanf(p + 1, "%2x", &v); t[k++] = (char)v; p += 3; }
        else t[k++] = *p++;
    }
    *n += (size_t)sprintf(o + *n, "]}}");
    return o;
}
static const char *suffixe(const char *s, const char *f) { size_t a = strlen(s), b = strlen(f); return a >= b && !strcmp(s + a - b, f) ? s : NULL; }
EtatReq req_pomper(Requete *r)
{
    const char *nom = NULL;
    unsigned char *d; size_t n;
    if (r->etat != REQ_EN_COURS) return r->etat;
    r->statut = 200;
    demandes_n += strlen(chemin_dem) + 2 < sizeof demandes - demandes_n ?
                  (size_t)sprintf(demandes + demandes_n, "%s\n", chemin_dem) : 0;
    if (!strcmp(hote_dem, "commons.wikimedia.org") && strstr(chemin_dem, "&titles=File%3ATaille")) {
        d = (unsigned char *)titres_taille(chemin_dem, &n);         /* d19 : réponse fabriquée */
        r->recu = (char *)d; r->recu_n = n;
        r->corps = r->recu; r->corps_n = n;
        r->etat = REQ_FINIE; r->actif = 0;
        return r->etat;
    }
    if (!strcmp(hote_dem, "petites.fr")) {                          /* d19 : tailles autour de la règle */
        static const char *const f[] = { "p100", "bande", "large", "c220", "c219", "l124", "l123", "vign150", "mini", "ok-", "coupe",
                                          "coupure", "coupweb" };
        static const char *const j[] = { "p100.jpg", "bande.jpg", "large.jpg", "c220.png", "c219.gif", "l124.png",
                                          "l123.jpg", "vign150.jpg", "mini.webp", "large.jpg", "coupe.jpg", "large.jpg", "mini.webp" };
        int q;
        for (q = 0; q < 13 && !strstr(chemin_dem, f[q]); q++) ;
        if (q < 13) nom = j[q];
    } else
    if (!strcmp(hote_dem, "commons.wikimedia.org") && strstr(chemin_dem, "iiurlwidth=") && !strstr(chemin_dem, "iiurlwidth=250&")
        && !(strstr(chemin_dem, "iiurlwidth=1920") && strstr(chemin_dem, "insignia"))) {   /* 1.0d22 : version réduite */
        long l = atol(strstr(chemin_dem, "iiurlwidth=") + 11);
        char *o = malloc(600);
        n = (size_t)sprintf(o, "{\"batchcomplete\":true,\"query\":{\"pages\":[{\"ns\":6,\"title\":\"File:X\",\"imageinfo\":[{"
                            "\"thumburl\":\"https://upload.wikimedia.org/wikipedia/commons/thumb/e/eq/Equipage.jpg/%ldpx-Equipage.jpg\","
                            "\"thumbwidth\":%ld,\"thumbheight\":%ld,\"url\":\"https://upload.wikimedia.org/wikipedia/commons/e/eq/Equipage.jpg\"}]}]}}",
                            l, l, l * 2 / 3);
        r->recu = o; r->recu_n = n; r->corps = r->recu; r->corps_n = n;
        r->etat = REQ_FINIE; r->actif = 0;
        return r->etat;
    }
    if (!strcmp(hote_dem, "commons.wikimedia.org")) {
        if (strstr(chemin_dem, "iiurlwidth=1920")) nom = "rendu.json";
        else if (strstr(chemin_dem, "&titles=")) nom = "titres.json";
        else if (strstr(chemin_dem, "gsroffset=0&")) nom = "recherche.json";
        else nom = "vide.json";
    } else if (!strcmp(hote_dem, "upload.wikimedia.org")) {
        if (strstr(chemin_dem, "/thumb/") && suffixe(chemin_dem, "250px-Crew-12_SpaceX_patch.webp.jpg") && statut_429_restants > 0) {
            statut_429_restants--;
            r->statut = 429; nom = "vide.json";
        }
        else if (suffixe(chemin_dem, "250px-SpaceX_Crew-12_mission_patch.png")) nom = "vign_alpha.png";
        else if (suffixe(chemin_dem, "250px-Crew-12_SpaceX_patch.webp.jpg")) nom = "vign.jpg";
        else if (suffixe(chemin_dem, "250px-Crew-12_insignia.svg.png")) nom = "vign_svg.png";
        else if (suffixe(chemin_dem, "250px-Equipage.jpg")) nom = "vign.webp";
        else if (suffixe(chemin_dem, "250px-Logo_transparent.webp")) nom = "vign_alpha.png";
        else if (suffixe(chemin_dem, "/SpaceX_Crew-12_mission_patch.png")) nom = "original.png";
        else if (suffixe(chemin_dem, "/Crew-12_SpaceX_patch.webp")) nom = "original.webp";
        else if (suffixe(chemin_dem, "/Equipage.jpg")) nom = "original.jpg";
        else if (suffixe(chemin_dem, "/Logo_transparent.webp")) nom = "original_alpha.webp";
        else if (suffixe(chemin_dem, "1920px-Crew-12_insignia.svg.png")) nom = "rendu.png";
        else if (strstr(chemin_dem, "/thumb/") && suffixe(chemin_dem, "px-Equipage.jpg")) nom = "original.jpg";
        else if (suffixe(chemin_dem, "250px-taille.jpg")) nom = "vign.jpg";
    }
    else if (!strcmp(hote_dem, "spaceflightnow.com")) {        /* images d'une page web */
        if (suffixe(chemin_dem, "-300x200.jpg")) nom = "vign.jpg";
        else if (strstr(chemin_dem, "/photo-")) nom = "original.jpg";
    }
    if (!nom) { r->statut = 404; nom = "vide.json"; }
    d = lire_jeu(nom, &n);
    r->recu = (char *)d; r->recu_n = n; r->recu[n] = 0;
    r->corps = r->recu; r->corps_n = n;
    r->etat = REQ_FINIE;
    r->actif = 0;
    if (strstr(chemin_dem, "coupure") || strstr(chemin_dem, "coupweb")) {   /* 1.0d21 : liaison coupée à 60 % */
        r->attendu = (long)n; r->incomplet = 1;
        r->corps_n = r->recu_n = n * 6 / 10; r->recu[r->recu_n] = 0;
        strcpy((char *)r->erreur, "Reponse incomplete du serveur.");
        r->etat = REQ_ERREUR;
    }
    return r->etat;
}
void req_liberer(Requete *r) { free(r->recu); memset(r, 0, sizeof *r); }

/* --- Rappels -------------------------------------------------------------- */
static char dernier_etat[400];
static void r_etat(const char *u8) { strncpy(dernier_etat, u8, sizeof dernier_etat - 1); }
static char derniere_alerte[700];
static void r_alerte(const char *a, const char *b)
{
    printf("    alerte : %s / %s\n", a, b ? b : "");
    snprintf(derniere_alerte, sizeof derniere_alerte, "%s / %s", a, b ? b : "");
}
static const char *saisie = "crew-12 SpaceX patch";
static size_t r_texte(char *u8, size_t cap) { strncpy(u8, saisie, cap - 1); return strlen(saisie); }

static int echecs;
#define VERIFIE(c, m) do { if (c) printf("ok   : %s\n", m); else { printf("ÉCHEC : %s\n", m); echecs++; } } while (0)

static void tourner(void) { int k = 0; while (img_occupe() && k++ < 1000) { ticks += 30; img_tache(); } }

static Fichier *fichier(const char *nom_mr)
{
    unsigned char p[64]; p[0] = (unsigned char)strlen(nom_mr); memcpy(p + 1, nom_mr, p[0]);
    return cherche(p) >= 0 ? &bureau[cherche(p)] : NULL;
}

static int pixel(int k, int x, int y, int c)
{
    PixMapHandle pm = gI[k].gw->pm;
    unsigned char *b = (unsigned char *)(**pm).baseAddr;
    return b[y * ((**pm).rowBytes & 0x3FFF) + x * 4 + 1 + c];
}

int main(int argc, char **argv)
{
    ImgRappels r;
    Rect zone = { 42, 20, 700, 1000 };
    Point pt;
    EventRecord ev;
    Fichier *f;
    cv_image img;
    unsigned long avant;
    int k;

    if (argc < 2) return 2;
    strcpy(dir_jeu, argv[1]);
    g_langue = LANGUE_FR;
    r.etat = r_etat; r.alerte = r_alerte; r.texte = r_texte; r.taille = r_taille;
    fenetre.hilited = 1;
    img_creer((WindowPtr)&fenetre, NULL, &r);
    img_placer(&zone);
    VERIFIE(nb_controles == 7, "sept contrôles créés (grille, note, quatre boutons, liste « Taille »)");
    VERIFIE(GetControlValue(gPopTaille) == IMG_MAX && menu_taille.n == 3 && !memcmp(menu_taille.art[2], "\014Moyenne 1920", 13) &&
            !memcmp((**gPopTaille).titre, "\010Taille :", 9) && (**gPopTaille).contrlRect.right == 1000 - 138 &&
            (**gNote).contrlRect.right <= (**gPopTaille).contrlRect.left - 8,
            "liste « Taille » : Max au départ, trois tailles, juste à gauche de Télécharger, la note avant elle");
    {   /* largeurs standard de Commons (1.0d22) : grand côté au plus 1920 ou 3840 */
        VERIFIE(largeur_reduite(6000, 4000, IMG_MOYENNE) == 1920 && largeur_reduite(4000, 6000, IMG_MOYENNE) == 1280 &&
                largeur_reduite(3000, 4000, IMG_MOYENNE) == 1280 && largeur_reduite(6000, 4000, IMG_GRANDE) == 3840 &&
                largeur_reduite(1800, 1200, IMG_MOYENNE) == 0 && largeur_reduite(2000, 1000, IMG_GRANDE) == 0 &&
                largeur_reduite(9000, 6000, IMG_MAX) == 0 && largeur_reduite(1000, 30000, IMG_MOYENNE) == 120 &&
                largeur_reduite(1930, 1000, IMG_MOYENNE) == 1920,
                "largeur demandée : 1920 / 3840 en paysage, la largeur standard qui tient en hauteur, 0 si rien à réduire");
    }
    VERIFIE(!IsControlActive(gBtnTelech) && !IsControlActive(gBtnPrec), "Télécharger et Précédente inactifs au départ");

    /* recherche */
    statut_429_restants = 2;
    img_lancer();
    VERIFIE(!strcmp(hote_dem, "commons.wikimedia.org"), "recherche envoyée à commons.wikimedia.org");
    VERIFIE(strstr(chemin_dem, "&gsrsearch=crew-12%20SpaceX%20patch%20filetype%3Abitmap%7Cdrawing&") != NULL,
            "texte cherché encodé, filtre « images » ajouté");
    VERIFIE(strstr(chemin_dem, "gsroffset=0&") && strstr(chemin_dem, "gsrlimit=12&") &&
            strstr(chemin_dem, "iiurlwidth=250&") && strstr(chemin_dem, "formatversion=2"),
            "12 par page, vignettes à 250 px (taille standard de Commons)");
    img_tache();                                       /* réponse de la recherche */
    VERIFIE(gN == 5, "5 images lues");
    VERIFIE(gSuite, "page suivante annoncée (continue)");
    VERIFIE(!strcmp(gI[0].titre, "SpaceX Crew-12 mission patch.png") && !strcmp(gI[1].titre, "Crew-12 SpaceX patch.webp") &&
            !strcmp(gI[2].titre, "Crew-12 insignia.svg"), "rangées selon « index », pas selon l'ordre reçu ; « File: » retiré");
    VERIFIE(!strncmp(gI[3].titre, "\xC3\x89quipage", 9), "titre \\u00c9 déséchappé en UTF-8");
    VERIFIE(gI[0].auteur && !strcmp(gI[0].auteur, "Example & NASA"), "auteur : balises HTML retirées, &amp; décodé");
    VERIFIE(gI[1].auteur && !strcmp(gI[1].auteur, "NASA/Kim Shiflett"), "auteur : « \\/ » déséchappé");
    VERIFIE(gI[0].licence && !strcmp(gI[0].licence, "CC BY-SA 4.0"), "licence lue");
    VERIFIE(!strcmp(gI[2].mime, "image/svg+xml") && gI[0].w == 1000 && gI[0].octets == 81234, "type, dimensions, poids");
    VERIFIE(gI[4].auteur && strlen(gI[4].auteur) <= 80 && suffixe(gI[4].auteur, "\xE2\x80\xA6"), "auteur trop long coupé à 80 octets, « … »");

    /* vignettes */
    avant = (unsigned long)nb_demandes;
    tourner();
    for (k = 0; k < gN; k++) if (gI[k].etat != 1) printf("    vignette %d : état %d\n", k, gI[k].etat);
    VERIFIE(gI[0].etat == 1 && gI[1].etat == 1 && gI[2].etat == 1 && gI[3].etat == 1 && gI[4].etat == 1, "5 vignettes prêtes");
    VERIFIE(nb_demandes - avant == 7, "deux réponses HTTP 429, puis la vignette arrive (7 demandes pour 5)");
    VERIFIE(gI[0].tw == 192 && gI[0].th == 192, "PNG 250 x 250 réduit à 192 x 192");
    VERIFIE(gI[1].tw == 192 && gI[1].th == 144, "JPEG 250 x 188 réduit à 192 x 144");
    VERIFIE(gI[3].tw == 192 && gI[3].th == 144, "WebP 250 x 188 réduit à 192 x 144");
    VERIFIE(pixel(0, 2, 2, 0) == 255 && pixel(0, 2, 2, 1) == 255 && pixel(0, 2, 2, 2) == 255,
            "transparence posée sur du blanc");
    VERIFIE(pixel(0, 80, 80, 0) > 200 && pixel(0, 80, 80, 1) < 40 && pixel(0, 80, 80, 2) < 40,
            "centre opaque rouge gardé");
    VERIFIE(gworlds_vivants == 5, "5 vignettes en mémoire");
    VERIFIE(strstr(dernier_etat, "Page 1") != NULL, "ligne d'état : page prête");

    /* clic, double-clic : téléchargement du WebP (converti en JPG) */
    pt.h = (short)(gZone.left + (gZone.right - gZone.left) / 4 + 10); pt.v = (short)(gZone.top + 10);
    ev.when = 5000;
    img_clic_grille(pt, &ev);
    VERIFIE(gSel == 1 && IsControlActive(gBtnTelech), "clic : image 2 choisie, Télécharger actif");
    VERIFIE(strstr(dernier_etat, "Public domain") && strstr(dernier_etat, "400 x 300"), "ligne d'état : taille et licence");
    ev.when = 5010;
    img_clic_grille(pt, &ev);
    VERIFIE(telechargement() && !IsControlActive(gBtnSuiv), "double-clic : téléchargement, pages bloquées");
    tourner();
    f = fichier("Crew-12 SpaceX patch.jpg");
    VERIFIE(f && f->type == 'JPEG' && f->cre == '8BIM', "WebP -> « Crew-12 SpaceX patch.jpg », JPEG/8BIM, sur le bureau");
    VERIFIE(f && f->nr > 0 && f->nr <= CV_ICONE_MAX && cv_icone_presente(f->rsrc, (size_t)f->nr),
            "icône posée (icns ICN# + il32 + l8mk)");
    VERIFIE(f && pixel_icone(f, 16, 16, 0) > 200 && pixel_icone(f, 16, 16, 2) < 60 &&
            pixel_icone(f, 1, 6, 2) > 150 && pixel_icone(f, 1, 6, 0) < 80 && pixel_icone(f, 16, 1, 1) == 255,
            "icône d'après la vignette : centre rouge, bord bleu, marges blanches (couches dans l'ordre)");
    VERIFIE(f && f->n > 3 && f->d[0] == 0xFF && f->d[1] == 0xD8 && !cv_decode(f->d, (size_t)f->n, CV_JPEG, &img) &&
            img.w == 400 && img.h == 300, "JPG lisible, 400 x 300");
    cv_free(&img);
    VERIFIE(strstr(dernier_etat, "WebP converti en JPG") != NULL, "ligne d'état : converti");

    /* PNG tel quel, puis une 2e fois : nom « -2 » */
    gSel = 0; telecharger(); tourner();
    f = fichier("SpaceX Crew-12 mission patc.png");          /* 31 caractères */
    {
        size_t n; unsigned char *o = lire_jeu("original.png", &n);
        VERIFIE(f && f->type == 'PNGf' && f->n == (long)n && !memcmp(f->d, o, n), "PNG gardé octet pour octet, type PNGf");
        free(o);
    }
    gSel = 0; telecharger(); tourner();
    VERIFIE(fichier("SpaceX Crew-12 mission pa-2.png") != NULL, "deuxième téléchargement : « -2 », toujours 31 caractères");

    {   /* 1.0d23 : bureau sur un disque verrouillé, puis trop plein : rien n'est lancé, c'est dit */
        size_t avant = demandes_n;
        vol_attributs = 0x0080;                  /* verrou matériel (CD-ROM, image disque verrouillée) */
        derniere_alerte[0] = 0;
        gSel = 0; telecharger();
        VERIFIE(demandes_n == avant && !gND && !telechargement() && strstr(dernier_etat, "verrouillé") &&
                strstr(derniere_alerte, "verrouillé"), "bureau verrouillé : téléchargement non lancé, dit (alerte, ligne d'état)");
        vol_attributs = 0x8000;                  /* verrou logiciel */
        gSel = 0; telecharger();
        VERIFIE(demandes_n == avant && strstr(dernier_etat, "verrouillé"), "verrou logiciel : de même");
        vol_attributs = 0; vol_libres = 100;     /* 400 Ko libres : moins que l'image (81 Ko) + 512 Ko */
        gSel = 0; telecharger();
        VERIFIE(demandes_n == avant && strstr(dernier_etat, "Mo libres"), "disque du bureau trop plein : non lancé, dit");
        vol_libres = 60000;
    }

    /* SVG : version PNG demandée à Commons ; 1.0d22 : 3840 px en Max, 1920 en Moyenne */
    gSel = 2; telecharger();
    VERIFIE(strstr(chemin_dem, "iiurlwidth=3840&titles=File%3ACrew-12%20insignia.svg") != NULL, "SVG en Max : rendu PNG de 3840 px");
    img_annuler();
    SetControlValue(gPopTaille, IMG_MOYENNE);
    VERIFIE(img_bouton(gPopTaille) && gTaille == IMG_MOYENNE && taille_gardee == IMG_MOYENNE,
            "liste « Taille » : Moyenne choisie, gardée dans les réglages");
    gSel = 2; telecharger();
    VERIFIE(strstr(chemin_dem, "iiurlwidth=1920&titles=File%3ACrew-12%20insignia.svg") != NULL,
            "SVG en Moyenne : rendu PNG demandé (1920 px)");
    tourner();
    f = fichier("Crew-12 insignia.png");
    VERIFIE(f && f->type == 'PNGf', "SVG -> « Crew-12 insignia.png »");
    VERIFIE(f && cv_icone_presente(f->rsrc, (size_t)f->nr), "SVG : icône posée");

    {   /* 1.0d22 : JPEG de 6000 x 4000 en Moyenne : version de 1920 px demandée à Commons */
        long w0 = gI[3].w, h0 = gI[3].h;
        gI[3].w = 6000; gI[3].h = 4000;
        gSel = 3; telecharger();
        VERIFIE(strstr(chemin_dem, "iiurlwidth=1920&titles=File%3A%C3%89quipage") != NULL, "6000 x 4000 en Moyenne : largeur 1920 demandée");
        tourner();
        VERIFIE(strstr(demandes, "/thumb/e/eq/Equipage.jpg/1920px-Equipage.jpg") != NULL && strstr(dernier_etat, "1920 x 1280") &&
                strstr(dernier_etat, "réduite par Commons ; originale 6000 x 4000"),
                "version réduite reçue et enregistrée ; la ligne d'état le dit, avec la taille de l'original");
        gI[3].w = 4000; gI[3].h = 6000;          /* en hauteur : 1280 de large (1920 de haut) */
        gSel = 3; telecharger();
        VERIFIE(strstr(chemin_dem, "iiurlwidth=1280&") != NULL, "4000 x 6000 en Moyenne : largeur 1280 demandée");
        img_annuler();
        SetControlValue(gPopTaille, IMG_GRANDE); img_bouton(gPopTaille);
        gI[3].w = 6000; gI[3].h = 4000;
        gSel = 3; telecharger();
        VERIFIE(strstr(chemin_dem, "iiurlwidth=3840&") != NULL, "6000 x 4000 en Grande : largeur 3840 demandée");
        img_annuler();
        gI[3].w = 1800; gI[3].h = 1200;          /* déjà sous 3840 : l'original */
        gSel = 3; telecharger();
        VERIFIE(gEtape == E_ORIGINAL && suffixe(chemin_dem, "/Equipage.jpg") && !gReduite, "1800 x 1200 en Grande : l'original, rien à réduire");
        img_annuler();
        SetControlValue(gPopTaille, IMG_MAX); img_bouton(gPopTaille);
        gI[3].w = w0; gI[3].h = h0;
        for (k = 0; k < 32; k++)                 /* place nette pour le test suivant */
            if (bureau[k].pris && bureau[k].nom[1] == 0x83) { free(bureau[k].d); free(bureau[k].rsrc); bureau[k].pris = 0; }
    }

    /* titre long accentué : 31 caractères MacRoman */
    gSel = 3; telecharger(); tourner();
    for (k = 0, f = NULL; k < 32; k++)
        if (bureau[k].pris && bureau[k].nom[1] == 0x83) f = &bureau[k];      /* « É » en MacRoman */
    VERIFIE(f && f->nom[0] <= 31 && !memcmp(f->nom + f->nom[0] - 2, "jpg", 3) && f->type == 'JPEG',
            "titre long accentué : 31 caractères au plus, « É » MacRoman, .jpg");

    /* WebP transparent -> PNG */
    gSel = 4; telecharger(); tourner();
    f = fichier("Logo transparent.png");
    VERIFIE(f && f->type == 'PNGf', "WebP transparent -> PNG");

    /* page suivante : vignettes rendues, nouvelle recherche à 12 */
    VERIFIE(IsControlActive(gBtnSuiv), "Suivante active");
    img_bouton(gBtnSuiv);
    VERIFIE(gworlds_vivants == 0 && gN == 0, "page suivante : toutes les vignettes rendues");
    VERIFIE(strstr(chemin_dem, "gsroffset=12&") != NULL, "page 2 : gsroffset=12");
    tourner();
    VERIFIE(gN == 0 && gAucune && !gSuite && IsControlActive(gBtnPrec), "page vide : Précédente active, Suivante non");

    /* retour page 1 ; téléchargement pendant que les vignettes arrivent */
    img_bouton(gBtnPrec);
    img_tache();                                       /* résultats */
    img_tache();                                       /* 1re vignette demandée */
    VERIFIE(gEtape == E_VIGNETTE && gR.etat == REQ_EN_COURS, "vignettes en cours");
    gSel = 1; telecharger();
    VERIFIE(gEtape == E_ORIGINAL, "Télécharger passe devant les vignettes");
    tourner();
    VERIFIE(fichier("Crew-12 SpaceX patch-2.jpg") != NULL, "fichier arrivé (« -2 »)");
    for (k = 0; k < gN && gI[k].etat == 1; k++) ;
    VERIFIE(k == gN && gN == 5, "puis les vignettes reprennent et arrivent toutes");

    /* annulation (Cmd-point) pendant un téléchargement */
    gSel = 0; telecharger();
    img_annuler();
    VERIFIE(!telechargement() && gEtape == E_LIBRE && strstr(dernier_etat, "annulé"), "Cmd-point : téléchargement annulé");

    /* d15 : images de la page de l'onglet Web ----------------------------- */
    {
        const char *t[3] = { "File:SpaceX Crew-12 mission patch.png", "File:Absent.jpg", "File:Crew-12 SpaceX patch.webp" };
        strcpy(dernier_etat, "(Web)");
        img_visible(false);
        img_page("Falcon 9", IMG_WIKI | IMG_FILTRE, t, NULL, NULL, 3);
        VERIFIE(!strcmp(hote_dem, "commons.wikimedia.org") &&
                strstr(chemin_dem, "&titles=File%3ASpaceX%20Crew-12%20mission%20patch.png%7CFile%3AAbsent.jpg"
                                   "%7CFile%3ACrew-12%20SpaceX%20patch.webp") != NULL,
                "page Wikipédia : ses fichiers demandés à Commons par leur titre");
        tourner();
        VERIFIE(gN == 2 && !strcmp(gI[0].titre, "SpaceX Crew-12 mission patch.png") &&
                !strcmp(gI[1].titre, "Crew-12 SpaceX patch.webp"), "ordre de la page ; fichier absent de Commons écarté");
        VERIFIE(gI[0].etat == 1 && gI[1].etat == 1 && gI[0].licence && !strcmp(gI[0].licence, "CC BY-SA 4.0"),
                "vignettes et licences");
        VERIFIE(!strcmp(dernier_etat, "(Web)"), "onglet caché : la ligne d'état reste à l'onglet Web");
        VERIFIE(!gSuite, "3 images : une seule page");
        img_visible(true);
        VERIFIE(strstr(dernier_etat, "Falcon 9") && strstr(dernier_etat, " : 2 (petites"),
                "onglet montré : images de la page annoncées (absente de Commons non comptée)");
    }
    {
        static char u[14][100], v[14][100];
        const char *g[14], *p[14];
        for (k = 0; k < 14; k++) {
            sprintf(u[k], "https://spaceflightnow.com/wp-content/uploads/2026/11/photo-%d.jpg", k);
            sprintf(v[k], "https://spaceflightnow.com/wp-content/uploads/2026/11/photo-%d-300x200.jpg", k);
            g[k] = u[k];
            p[k] = k == 1 ? NULL : v[k];         /* sans srcset : l'image elle-même */
        }
        avant = (unsigned long)nb_demandes;
        img_page("Live coverage", IMG_FILTRE, g, p, NULL, 14);
        VERIFIE(gN == 12 && !gSuite && gR.etat == REQ_LIBRE && (unsigned long)nb_demandes == avant,
                "page d'un site : 12 images posées sans demande à Commons (Suivante : quand la page est finie)");
        tourner();
        VERIFIE(gSuite && IsControlActive(gBtnSuiv), "page finie : Suivante permise");
        for (k = 0; k < gN && gI[k].etat == 1; k++) ;
        VERIFIE(k == 12 && strstr(chemin_dem, "-300x200.jpg"), "vignettes du site (srcset), ou l'image elle-même");
        VERIFIE(!strcmp(gI[0].mime, "image/jpeg") && gI[0].w == 250 && !strcmp(gI[0].titre, "photo-0.jpg") &&
                gI[0].licence && strstr(gI[0].licence, "droits"), "nom, format, droits à voir sur le site");
        img_bouton(gBtnSuiv);
        tourner();
        VERIFIE(gN == 2 && gPage == 1 && !gSuite, "page 2 des images du site");
        gSel = 0;
        telecharger();
        tourner();
        VERIFIE(fichier("photo-12.jpg") != NULL, "téléchargement direct depuis le site");
        /* page web changée pendant un téléchargement : la grille suit après */
        gSel = 1;
        telecharger();
        img_page("Autre page", IMG_FILTRE, g, p, NULL, 3);
        VERIFIE(gEnAttente && telechargement(), "pendant un téléchargement : nouvelle page mise en attente");
        tourner();
        VERIFIE(fichier("photo-13.jpg") != NULL && gN == 3 && !gEnAttente, "puis le fichier arrive et la grille suit");
        img_lancer();
        VERIFIE(gMode == M_COMMONS && strstr(chemin_dem, "gsrsearch=") != NULL, "Chercher : retour à Commons");
        tourner();
    }

    /* d19 : tri des images d'une page web par leur taille --------------- */
    {
        static char u[20][80];
        const char *g[20], *pt[20];
        static const char *const n0[8] = { "p100", "large", "bande", "c220", "c219", "l124", "l123", "mini" };
        size_t avant_p;
        img_visible(true);
        for (k = 0; k < 20; k++) {
            if (k < 8) sprintf(u[k], "https://petites.fr/%s-%d.%s", n0[k], k, k == 7 ? "webp" : "jpg");
            else sprintf(u[k], "https://petites.fr/ok-%d.jpg", k);
            g[k] = pt[k] = u[k];
        }
        printf("  tri par la taille (d19)\n");
        img_page("Timbres", IMG_FILTRE, g, pt, NULL, 20);
        tourner();
        VERIFIE(gN == 12 && gEcartees == 5 && gI[0].li == 1 && gI[1].li == 3 && gI[2].li == 5 && gI[3].li == 8 &&
                gI[11].li == 16, "trop petites écartées (100x100, 600x100, 219x219, 123x300, 80x60), la suite prend leur place");
        VERIFIE(gI[0].w == 300 && gI[0].h == 150 && gI[1].w == 220 && gI[2].w == 124 && gI[2].h == 220,
                "gardées : 300x150, 220x220, 124x220 (la limite)");
        VERIFIE(gSuite && gDebP[1] == 17 && IsControlActive(gBtnSuiv), "page 2 commencera à la 18e image de la liste");
        avant_p = (size_t)compte("p100-0");
        img_bouton(gBtnSuiv);
        tourner();
        VERIFIE(gN == 3 && !gSuite && total_sur() == 15, "page 2 : les 3 dernières ; 15 images assez grandes en tout");
        img_bouton(gBtnPrec);
        tourner();
        VERIFIE(gN == 12 && gI[0].li == 1 && (size_t)compte("p100-0") == avant_p,
                "retour à la page 1 : mêmes images, les petites déjà vues ne sont plus demandées");
    }
    {   /* srcset : largeur de l'original ; original lié à part : taille inconnue, gardé */
        const char *g[3] = { "https://petites.fr/orig-a.jpg", "https://petites.fr/big-b.jpg", "https://petites.fr/p100-c.jpg" };
        const char *pt[3] = { "https://petites.fr/vign150-a.jpg", "https://petites.fr/p100-b.jpg", "https://petites.fr/p100-c.jpg" };
        long lg[3] = { 600, -1, 0 };
        img_page("Srcset", IMG_FILTRE, g, pt, lg, 3);
        tourner();
        VERIFIE(gN == 2 && gI[0].w == 600 && gI[0].h == 400 && gI[1].w == 0 && gEcartees == 1,
                "vignette 150x100 d'un original de 600 px : gardée (600x400) ; original lié : gardé ; 100x100 seule : écartée");
    }
    {   /* 1.0d21 : original coupé (JPEG sans sa fin), reçu en entier : enregistré
         * quand même, dit (ligne d'état, alerte), refermé par la note de Plume
         * et FF D9 ; icône : ses deux dernières lignes en rouge pur (on ne sait
         * pas où la coupure commence) ; d20 : rien n'était enregistré */
        const char *g[1] = { "https://petites.fr/coupe-1.jpg" }, *pt[1] = { "https://petites.fr/large-1.jpg" };
        long lg[1] = { 0 };
        Fichier *f;
        img_page("Coupée", IMG_FILTRE, g, pt, lg, 1);
        tourner();
        derniere_alerte[0] = 0;
        gSel = 0; telecharger(); tourner();
        f = fichier("coupe-1.jpg");
        VERIFIE(gN == 1 && f && strstr(dernier_etat, "INCOMPL") && strstr(derniere_alerte, "Image incompl") &&
                strstr(derniere_alerte, "La fin manque"), "JPEG coupé à la source : enregistré, dit (ligne d'état, alerte)");
        VERIFIE(f && f->n > 10 && f->d[f->n - 2] == 0xFF && f->d[f->n - 1] == 0xD9 &&
                cv_queue_incomplete(f->d + f->n - 60, 60, CV_JPEG) && !cv_complet(f->d, (size_t)f->n - 70, CV_JPEG),
                "refermé : note « Plume: incomplete download » et marque de fin ; vu incomplet par Iconizer");
        VERIFIE(f && pixel_icone(f, 2, 23, 0) == 255 && pixel_icone(f, 2, 23, 1) == 0 && pixel_icone(f, 2, 22, 0) == 255 &&
                pixel_icone(f, 2, 21, 2) > 150 && pixel_icone(f, 2, 21, 0) < 100,
                "icône : les deux dernières lignes de l'image en rouge pur, le reste intact");
    }
    {   /* 1.0d21 : liaison coupée à 60 % (Content-Length non atteint) : la partie
         * reçue enregistrée, dite ; icône rouge à partir d'environ 60 % */
        const char *g[2] = { "https://petites.fr/coupure-1.jpg", "https://petites.fr/coupweb-2.webp" };
        const char *pt[2] = { "https://petites.fr/large-1.jpg", "https://petites.fr/large-2.jpg" };
        long lg[2] = { 0, 0 };
        Fichier *f;
        size_t n0;
        unsigned char *orig = lire_jeu("large.jpg", &n0);
        img_page("Coupure", IMG_FILTRE, g, pt, lg, 2);
        tourner();
        derniere_alerte[0] = 0;
        gSel = 0; telecharger(); tourner();
        f = fichier("coupure-1.jpg");
        VERIFIE(f && f->n > (long)(n0 * 6 / 10) && !memcmp(f->d, orig, n0 * 6 / 10) && f->d[f->n - 1] == 0xD9 &&
                strstr(derniere_alerte, "liaison coup") && strstr(derniere_alerte, " sur ") && strstr(derniere_alerte, "rouge"),
                "liaison coupée : les octets reçus enregistrés, refermés ; alerte « Reçu ... sur ... », bas en rouge");
        VERIFIE(f && pixel_icone(f, 2, 23, 0) == 255 && pixel_icone(f, 2, 23, 1) == 0 && pixel_icone(f, 2, 18, 0) == 255 &&
                pixel_icone(f, 2, 18, 1) == 0 && pixel_icone(f, 2, 15, 2) > 150 && pixel_icone(f, 2, 15, 0) < 100,
                "icône : rouge pur à partir d'environ 60 % de la hauteur, le haut intact");
        {   /* JPEG progressif : son 1er balayage (couleurs moyennes) entier -> tout est là, moins net */
            size_t np, k2, sos2 = 0;
            unsigned char *pg = lire_jeu("prog.jpg", &np);
            for (k2 = 0; k2 + 1 < np; k2++) if (pg[k2] == 0xFF && pg[k2 + 1] == 0xDA) { if (sos2) { sos2 = k2; break; } sos2 = 1; }
            VERIFIE(sos2 > 1 && image_rouge(pg, sos2 + 40, CV_JPEG, (long)np) == 1000 &&
                    image_rouge(pg, sos2 - 40, CV_JPEG, (long)np) == 0 &&
                    labs(image_rouge(orig, n0 / 2, CV_JPEG, (long)n0) - 500) <= 1,
                    "partie manquante : JPEG progressif, 2e balayage commencé : rien en rouge (fin seule) ; 1er coupé : tout ; ordinaire : à 50 %");
            free(pg);
        }
        gSel = 1; telecharger(); tourner();
        VERIFIE(fichier("coupweb-2.jpg") == NULL && fichier("coupweb-2.png") == NULL && fichier("coupweb-2.webp") == NULL &&
                strstr(dernier_etat, "incompl"), "WebP reçu en partie : rien d'enregistré (illisible), dit");
        free(orig);
    }
    {   /* visite complète : toute la liste demandée, total sûr */
        static char u[20][80];
        const char *g[20];
        static const char *const n0[8] = { "p100", "large", "bande", "c220", "c219", "l124", "l123", "mini" };
        for (k = 0; k < 20; k++) {
            if (k < 8) sprintf(u[k], "https://petites.fr/%s-t%d.%s", n0[k], k, k == 7 ? "webp" : "jpg");
            else sprintf(u[k], "https://petites.fr/ok-t%d.jpg", k);
            g[k] = u[k];
        }
        img_page("Espace Lollini", IMG_FILTRE | IMG_TOUT, g, g, NULL, 20);
        tourner();
        for (k = 0; k < 20 && compte(u[k] + 18) == 1; k++) ;
        VERIFIE(k == 20 && total_sur() == 15 && gEtape == E_LIBRE && gN == 12,
                "visite complète : les 20 images demandées une fois chacune, total sûr (15)");
    }
    {   /* Wikipédia : tailles données par Commons, page complétée par d'autres titres */
        static char u[30][60];
        const char *t[30];
        int c0 = compte("&titles=");
        for (k = 0; k < 30; k++) { sprintf(u[k], "File:Taille %s n%d.png", k < 14 ? "80x60" : "300x200", k); t[k] = u[k]; }
        img_page("Article", IMG_WIKI | IMG_FILTRE, t, NULL, NULL, 30);
        tourner();
        VERIFIE(gN == 12 && gEcartees == 14 && compte("&titles=") == c0 + 3 && !strcmp(gI[0].titre, "Taille 300x200 n14.png") &&
                !strcmp(gI[11].titre, "Taille 300x200 n25.png") && gDebP[1] == 26,
                "Wikipédia : 14 petites écartées sans être téléchargées, page complétée en 3 demandes à Commons");
        img_bouton(gBtnSuiv);
        tourner();
        VERIFIE(gN == 4 && !gSuite && strstr(chemin_dem, "n26") == NULL, "page 2 : les 4 dernières");
    }

    {   /* image glissée hors de PlumeWeb : le fichier vide est promis d'abord, puis rempli par le même module */
        static const struct { const char *jeu, *promis, *fini; OSType type; } G[] = {
            { "original.webp",       "\014Fus\216e un.jpg", "\014Fus\216e un.jpg", 'JPEG' },
            { "original_alpha.webp", "\010logo.jpg", "\010logo.png", 'PNGf' },
            { "original.png",        "\012patch.jpeg", "\011patch.png", 'PNGf' },
            { "large.jpg",           "\005bande", "\011bande.jpg", 'JPEG' },
            { "coupe.jpg",           "\011coupe.jpg", "\011coupe.jpg", 'JPEG' } };
        for (k = 0; k < 5; k++) {
            size_t n; unsigned char *b = lire_jeu(G[k].jeu, &n);
            ImageMac m; FSSpec fs; OSErr e;
            FSMakeFSSpec(-1, 2, (const unsigned char *)G[k].promis, &fs);
            FSpCreate(&fs, '8BIM', 'JPEG', smSystemScript);
            VERIFIE(image_lire(&m, b, n, 0, 0) == IMG_BONNE, G[k].jeu);
            e = image_ecrire(&m, &fs, 1, NULL, 0, 0);
            image_rendre(&m);
            f = bureau + (cherche((const unsigned char *)G[k].fini) < 0 ? 31 : cherche((const unsigned char *)G[k].fini));
            VERIFIE(!e && !memcmp(fs.name, G[k].fini, (size_t)G[k].fini[0] + 1) && f->type == G[k].type && f->cre == '8BIM' && f->n > 64 &&
                    cv_detect(f->d, (size_t)f->n) == (G[k].type == 'JPEG' ? CV_JPEG : CV_PNG),
                    "  promis puis rempli : format, extension, type et créateur justes");
            VERIFIE(f->rsrc && cv_icone_presente(f->rsrc, (size_t)f->nr) &&
                    (k != 4 || (m.incomplet && pixel_icone(f, 16, 23, 0) == 255 && pixel_icone(f, 16, 23, 1) == 0)),
                    "  icône posée (incomplète : le bas en rouge)");
            FSpDelete(&fs); free(b);
        }
        {
            FSSpec fs;
            image_nom("Une image au nom vraiment tr\xC3\xA8s long : F\xC3\xA9vrier 2026.jpeg", "jpg", -1, 2, &fs);
            VERIFIE(fs.name[0] == 31 && !memcmp(fs.name + 28, ".jpg", 4) && !memchr(fs.name + 1, ':', 31), "nom : 31 caractères au plus, MacRoman, sans « : »");
            image_nom("Version 1.2", "png", -1, 2, &fs);
            VERIFIE(!memcmp(fs.name, "\017Version 1.2.png", 16), "nom : « 1.2 » n'est pas une extension");
        }
    }

    {   /* d25 : images tirées vers un dossier du Finder */
        const char *g[3] = { "https://petites.fr/large-g1.jpg", "https://petites.fr/perdue.jpg", "https://petites.fr/coupure-g3.jpg" };
        const char *pt[3] = { "https://petites.fr/large-g1.jpg", "https://petites.fr/large-g2.jpg", "https://petites.fr/large-g3.jpg" };
        Point c[5];
        int n0, i;
        printf("  images tirées, menu contextuel (d25)\n");
        for (i = 0; i < 64; i++) if (bureau[i].pris) { free(bureau[i].d); free(bureau[i].rsrc); bureau[i].pris = 0; }
        saisie = "crew-12 SpaceX patch";
        img_lancer(); tourner();
        VERIFIE(gN == 5 && !gND, "page de Commons prête");
        for (i = 0; i < 5; i++) { Rect cel, b; cellule(i, &cel, &b); c[i].h = (short)(b.left + 20); c[i].v = (short)(b.bottom - 20); }
        memset(&ev, 0, sizeof ev); ev.when = 90000;

        ev.modifiers = 4096; menu_choix = 'c'; n0 = nb_demandes;  /* Ctrl-clic */
        img_clic_grille(c[0], &ev);
        VERIFIE(gSel == 0 && nb_demandes == n0 && !strcmp(menu_vu, "Enregistrer l'image sur le bureau|Copier le titre, la licence et l'auteur"), "Ctrl-clic : l'image est choisie, le menu s'ouvre");
        VERIFIE(!strcmp(presse_vu, "SpaceX Crew-12 mission patch.png \xE2\x80\x94 1000 x 1000, PNG, 80 Ko \xE2\x80\x94 CC BY-SA 4.0, Example & NASA"), "Copier : titre entier, taille, licence, auteur, prêts pour la légende");
        menu_choix = 0; img_clic_grille(c[1], &ev);
        VERIFIE(gSel == 1 && nb_demandes == n0 && !gND, "menu fermé sans choisir : rien");
        menu_choix = 'b'; img_clic_grille(c[1], &ev); tourner();
        VERIFIE(fichier("Crew-12 SpaceX patch.jpg") && fichier("Crew-12 SpaceX patch.jpg")->n > 64, "Enregistrer : sur le bureau, comme Télécharger");
        for (i = 0; i < 64; i++) if (bureau[i].pris) { free(bureau[i].d); free(bureau[i].rsrc); bureau[i].pris = 0; }
        ev.modifiers = 0;

        bouge = 1; lacher = 1; n0 = nb_demandes;                 /* avant glisser_ouvrir : pas de Drag Manager */
        img_clic_grille(c[1], &ev);
        VERIFIE(gSel == 1 && !gND && nb_demandes == n0, "sans Drag Manager : un simple clic");
        glisser_ouvrir();

        bouge = 0; ev.when += 1000; img_clic_grille(c[1], &ev);
        VERIFIE(!gND && !fichier("Crew-12 SpaceX patch.jpg"), "bouton relâché sur place : un clic, rien n'est tiré");
        bouge = 1; lacher = 0; ev.when += 1000; strcpy(dernier_etat, "(avant)");
        img_clic_grille(c[1], &ev);
        VERIFIE(!gND && !fichier("Crew-12 SpaceX patch.jpg") && !strstr(dernier_etat, "pas pu"), "lâchée ailleurs que dans le Finder : rien, et rien n'est dit");
        lacher = 3; ev.when += 1000; img_clic_grille(c[1], &ev);
        VERIFIE(!gND && !strstr(dernier_etat, "pas pu"), "geste abandonné : rien");
        lacher = 2; ev.when += 1000; img_clic_grille(c[1], &ev);
        VERIFIE(!gND && strstr(dernier_etat, "pas pu"), "lâchée sur un fichier : dit");

        lacher = 1; ev.when += 1000; img_clic_grille(c[1], &ev);
        f = fichier("Crew-12 SpaceX patch.jpg");
        VERIFIE(f && f->n == 0 && f->type == 'JPEG' && f->cre == '8BIM' && dossier_de[f - bureau] == 55 && telechargement() && gND == 1,
                "tirée : un fichier vide l'attend dans le dossier où elle est tombée, l'original est demandé");
        VERIFIE(promesse_vue.fileType == 'JPEG' && promesse_vue.fileCreator == '8BIM' && !memcmp(rendu.name, "\030Crew-12 SpaceX patch.jpg", 25) && rendu.parID == 55,
                "le Finder reçoit le nom et l'endroit du fichier promis");
        VERIFIE(contour_vu.right - contour_vu.left == gI[1].tw && contour_vu.bottom - contour_vu.top == gI[1].th && contour_vu.left >= 100, "contour : celui de l'image, en coordonnées de l'écran");
        ev.when += 1000; img_clic_grille(c[4], &ev);             /* deux autres pendant ce temps : elles attendent leur tour */
        gTaille = IMG_MOYENNE; ev.when += 1000; img_clic_grille(c[2], &ev); gTaille = IMG_MAX;      /* la taille est celle du moment du geste */
        VERIFIE(gND == 3 && fichier("Logo transparent.jpg") && fichier("Crew-12 insignia.png"), "deux autres tirées pendant ce temps : trois en route, chacune son fichier");
        gR.recu_n = 0; gDernier = 0; avancement();
        VERIFIE(strstr(dernier_etat, ", puis 2 autres"), "l'avancement dit combien attendent");
        tourner();
        f = fichier("Crew-12 SpaceX patch.jpg");
        VERIFIE(f && f->n > 64 && !cv_decode(f->d, (size_t)f->n, CV_JPEG, &img) && img.w == 400 && f->rsrc && pixel_icone(f, 16, 16, 0) > 200, "remplie : WebP converti en JPG, icône d'après la vignette");
        cv_free(&img);
        f = fichier("Logo transparent.png");
        VERIFIE(f && f->type == 'PNGf' && f->n > 64 && f->rsrc && !fichier("Logo transparent.jpg"), "WebP transparent : devenu PNG, nom et type corrigés");
        f = fichier("Crew-12 insignia.png");
        VERIFIE(f && f->type == 'PNGf' && f->n > 64 && f->rsrc && strstr(dernier_etat, "Enregistrée : Crew-12 insignia.png"), "SVG : le PNG rendu par Commons ; ligne d'état « Enregistrée »");
        VERIFIE(!gND && gEtape == E_LIBRE, "plus rien en attente");

        n0 = nb_demandes; vol_attributs = 0x0080;                /* disque verrouillé */
        ev.when += 1000; img_clic_grille(c[0], &ev);
        VERIFIE(!gND && nb_demandes == n0 && strstr(dernier_etat, "verrouillé"), "dossier d'un disque verrouillé : rien n'est demandé, c'est dit");
        vol_attributs = 0; vol_libres = 100;
        ev.when += 1000; img_clic_grille(c[0], &ev);
        VERIFIE(!gND && nb_demandes == n0 && strstr(dernier_etat, "place"), "disque trop plein : de même");
        vol_libres = 60000;

        for (i = 0; i < 3; i++) { ev.when += 1000; img_clic_grille(c[0], &ev); }
        VERIFIE(gND == 3 && fichier("SpaceX Crew-12 mission patc.png") && fichier("SpaceX Crew-12 mission pa-2.png") && fichier("SpaceX Crew-12 mission pa-3.png"), "la même trois fois : trois noms");
        img_annuler();
        VERIFIE(!gND && !fichier("SpaceX Crew-12 mission patc.png") && !fichier("SpaceX Crew-12 mission pa-2.png") && !fichier("SpaceX Crew-12 mission pa-3.png"), "annuler : aucun fichier vide ne reste");
        for (i = 0; i < 13; i++) { ev.when += 1000; img_clic_grille(c[0], &ev); }
        for (i = 0, n0 = 0; i < 64; i++) n0 += bureau[i].pris && bureau[i].n == 0;
        VERIFIE(gND == 12 && n0 == 12 && strstr(dernier_etat, "attente"), "treize de suite : douze en attente, la dernière refusée sans laisser de fichier");
        img_annuler();
        tourner();

        img_page("Site", IMG_FILTRE, g, pt, NULL, 3);            /* images d'un site : adresse perdue, liaison coupée */
        tourner();
        VERIFIE(gN == 3, "page d'un site");
        ev.when += 1000; img_clic_grille(c[1], &ev);
        VERIFIE(gND == 1 && fichier("perdue.jpg"), "tirée");
        tourner();
        VERIFIE(!fichier("perdue.jpg") && strstr(dernier_etat, "404"), "le site refuse l'original : le fichier vide s'en va, c'est dit");
        derniere_alerte[0] = 0;
        ev.when += 1000; img_clic_grille(c[2], &ev);
        ev.when += 1000; img_clic_grille(c[0], &ev);
        img_page("Autre page", IMG_FILTRE, g, pt, NULL, 1);      /* la page change : les deux images arrivent quand même */
        VERIFIE(gEnAttente && gND == 2, "page changée pendant ce temps");
        tourner();
        f = fichier("coupure-g3.jpg");
        VERIFIE(f && f->n > 64 && pixel_icone(f, 2, 23, 0) == 255 && strstr(derniere_alerte, "Image incomplète enregistrée : coupure-g3.jpg"), "liaison coupée : gardée, le bas en rouge, dit");
        VERIFIE(fichier("large-g1.jpg") && fichier("large-g1.jpg")->n > 64 && gN == 1 && !gEnAttente, "l'autre est arrivée aussi, puis la nouvelle page");
        ev.when += 1000; img_clic_grille(c[0], &ev);
        VERIFIE(gND == 1 && fichier("large-g1-2.jpg"), "tirée juste avant de quitter");
    }

    img_fin();
    VERIFIE(!gND && !fichier("large-g1-2.jpg"), "quitter : pas de fichier vide derrière soi");
    VERIFIE(regions == 0 && descs == 0, "régions et descripteurs rendus");
    VERIFIE(gworlds_vivants == 0, "fin : rien ne reste");
    printf(echecs ? "\n%d ÉCHEC(S)\n" : "\nTOUT EST BON (0 échec)\n", echecs);
    return echecs != 0;
}
