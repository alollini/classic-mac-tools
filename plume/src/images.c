/* images.c - onglet Images de Plume : recherche sur Wikimedia Commons,
 * vignettes en pages de 4 x 3, téléchargement de l'original vers le bureau.
 *
 * Pourquoi les vignettes du serveur, et pas les originaux :
 * une vignette de Commons (250 px de large, taille standard du serveur)
 * pèse 5 à 30 Ko ; un original 0,5 à 50 Mo. Douze originaux par page, ce
 * serait jusqu'à 600 Mo à recevoir et à décoder sur un G4 pour n'en montrer
 * que 160 x 160. Les vignettes, réduites ici à 160 x 160 au plus, tiennent
 * en 1,2 Mo de mémoire par page, rendue à chaque changement de page :
 * rien n'est écrit sur le disque avant « Télécharger ».
 *
 * Télécharger : l'original (JPEG, PNG, GIF, TIFF) arrive tel quel sur le
 * bureau, avec type et créateur Mac (8BIM : Photoshop) et un nom MacRoman
 * de 31 caractères au plus ; un WebP est converti comme le fait Convertir
 * WebP (JPG qualité 99, ou PNG s'il a de la transparence) ; un SVG (ou un
 * autre format) est demandé à Commons en PNG de 1920 px de large.
 * d13 : icône 32 x 32 comme celles d'Iconizer (cv_icone.c), faite d'après
 * la vignette déjà affichée : rien de plus à décoder, même pour un original
 * de 50 Mo. Pas d'icône sur un TIFF (règle d'Iconizer : fourche intouchée).
 *
 * Réseau : une demande à la fois pour l'onglet (gR), indépendante de celle
 * du chat, menée pas à pas depuis la boucle d'événements.
 *
 * d19 : images de la page web filtrées par leur taille réelle (petit côté
 * > 123 pixels, grand côté > 219) : une image trop petite quitte la grille
 * et la suivante de la liste prend sa place ; chaque page compte 12 images
 * assez grandes. Taille connue par Commons (Wikipédia), par srcset (largeur
 * de l'original), ou par l'en-tête de l'image reçue. Visite complète
 * (espacelollini.com) : toutes les images de la liste sont demandées.
 * d15 : images de la page affichée dans l'onglet Web (img_page). Wikipédia :
 * ses fichiers sont demandés à Commons par leur titre (licence et auteur
 * compris ; un fichier propre à un seul Wikipédia, absent de Commons, est
 * laissé de côté). Autres sites : l'adresse de l'image et sa vignette
 * (srcset), sans licence connue ; droits à voir sur le site.
 */
#include <Quickdraw.h>
#include <QDOffscreen.h>
#include <Controls.h>
#include <ControlDefinitions.h>
#include <Appearance.h>
#include <Events.h>
#include <Files.h>
#include <Folders.h>
#include <Fonts.h>
#include <LowMem.h>
#include <MacMemory.h>
#include <Script.h>
#include <string.h>
#include <stdlib.h>
#include "images.h"
#include "requete.h"
#include "texte.h"
#include "journal.h"
#include "cv_core.h"
#include "cv_mem_mac.h"
#include "cv_icone.h"
#include "cv_icone_mac.h"
#include "cv_jpeg.h"          /* cv_jpeg_faux */
#define JSMN_STATIC
#include "jsmn.h"
#include "api.h"

#define COLS      4
#define LIGNES    3
#define PAR_PAGE  (COLS * LIGNES)
#define BOITE     192                 /* vignette affichée : 192 x 192 au plus (d17 : 160 + 20 %) */
#define LEGENDE   12                  /* « 1024 x 768 · JPG » : 1 pixel sous l'image, Geneva 9 */
#define MARGE     2                   /* autour de la case : la place du cadre de sélection */
#define HOTE_API  "commons.wikimedia.org"
#define TAMPON    (64L * 1024)
#define CREATEUR  '8BIM'              /* double-clic : Photoshop */
#define PIXELS_MAX 4000000L           /* vignette reçue : 4 Mpx au plus */
#define PIXELS_PAGE 9000000L          /* image d'un site sans vignette : 9 Mpx (3000 x 3000) */

/* Largeurs : tailles standard de Commons (les autres sont freinées depuis 2026) */
#define LARG_VIGNETTE "250"
#define MENU_TAILLE   204                 /* 1.0d22 : liste « Taille » (203 : sources de l'onglet Web) */
static const long PAS_COMMONS[] = { 120, 250, 330, 500, 960, 1280, 1920, 3840 };   /* largeurs standard */

typedef struct {
    char *titre;                /* UTF-8, sans « File: » */
    char *url;                  /* original */
    char *vign;                 /* vignette */
    char *licence, *auteur;     /* UTF-8, ou NULL */
    char  mime[32];
    long  w, h, octets;
    GWorldPtr gw;               /* vignette réduite, 32 bits */
    short tw, th;
    signed char etat;           /* 0 à charger, 1 prête, -1 échec */
    signed char essais;
    int   li;                   /* page web : rang dans la liste (gListe) */
} Img;

enum { E_LIBRE = 0, E_RECHERCHE, E_VIGNETTE, E_RENDU, E_ORIGINAL, E_SONDE };
enum { M_COMMONS = 0, M_WIKI, M_DIRECT };     /* recherche ; images d'une page web */

static Img   gI[PAR_PAGE];
static int   gN, gPage, gSel = -1, gT = -1;   /* gT : image en téléchargement */
static Boolean gSuite, gAucune, gAnnonce;
static char *gCherche;                    /* texte cherché, UTF-8, avec le filtre */
static Requete gR;
static int   gEtape;
static unsigned long gPause, gDernier;
static long  gRenduW, gRenduH;
static int   gClicK = -1;
static unsigned long gClicT;
static WindowPtr gFen;
static ControlHandle gGrille, gNote, gBtnChercher, gBtnPrec, gBtnSuiv, gBtnTelech, gPopTaille;
static MenuHandle gMenuTaille;
static short gTaille = IMG_MAX;           /* 1.0d22 : taille choisie */
static int   gReduite;                    /* 1.0d22 : téléchargement en cours : version réduite par Commons */
static Rect  gZone;
static ImgRappels gRap;
static char  gErreurVign[160];            /* dernière vignette refusée : pourquoi */
static int   gMode;                       /* M_COMMONS, ou images de la page web */
static char **gListe;                     /* page web : titres (M_WIKI) ; grand, petit (M_DIRECT) */
static int   gLN, gListeM;                /* nombre d'images de la page ; chaînes par image */
static char  gNomPage[100];               /* titre de la page web, UTF-8 */
static Boolean gVisible, gEnAttente;      /* onglet montré ; liste arrivée pendant un téléchargement */
/* d19 : tri par la taille (images d'une page web) */
#define PAGES_LISTE 301
static int   gDrap;                       /* IMG_FILTRE, IMG_TOUT */
static long *gLarg;                       /* largeur de l'original par entrée (voir WebImage) */
static signed char *gVu;                  /* par entrée : 0 pas encore vue, 1 assez grande, -1 trop petite,
                                             2 taille inconnue (échec), -2 absente de Commons */
static int   gDebP[PAGES_LISTE + 1];      /* début de chaque page dans la liste */
static int   gCur;                        /* prochaine entrée de la liste à examiner */
static int   gEcartees;                   /* entrées vues trop petites */
static int   gSondeK = -1;                /* IMG_TOUT : entrée demandée hors de la page montrée */
static const unsigned char VIDE[1] = { 0 };

/* --- Petits outils ------------------------------------------------------- */

static void nombre(char *d, unsigned long v)
{
    char t[12]; int k = 0;
    do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 11);
    while (k) *d++ = t[--k];
    *d = 0;
}

/* « 345 Ko », « 2,3 Mo » ; en anglais « 345 KB », « 2.3 MB » */
static void poids(char *d, unsigned long o)
{
    if (o < 1024UL * 1024) {
        nombre(d, (o + 1023) / 1024);
        strcat(d, L(" Ko", " KB"));
    } else {
        unsigned long dix = (o + 52429UL) / 104858UL;       /* dixièmes de Mo */
        char c[2];
        nombre(d, dix / 10);
        strcat(d, L(",", "."));
        c[0] = (char)('0' + dix % 10); c[1] = 0;
        strcat(d, c);
        strcat(d, L(" Mo", " MB"));
    }
}

static void dimensions(char *d, long w, long h)
{
    nombre(d, (unsigned long)w);
    strcat(d, " x ");                     /* MacRoman n'a pas le signe « × » */
    nombre(d + strlen(d), (unsigned long)h);
}

/* d19 : assez grande pour être utile ? petit côté > 123 pixels, grand > 219 */
static Boolean assez_grande(long w, long h)
{
    long a = w < h ? w : h, b = w < h ? h : w;
    return a > 123 && b > 219;
}

/* Largeur et hauteur d'après l'en-tête (JPEG, PNG, GIF, WebP) ; 0 si lues */
static int taille_entete(const unsigned char *buf, size_t n, int *w, int *h)
{
    int type = cv_detect(buf, n);
    *w = *h = 0;
    if (type == CV_WEBP) {
        cv_infos inf;
        if (cv_webp_infos(buf, n, &inf)) return -1;
        *w = inf.w; *h = inf.h;
        return 0;
    }
    if (type != CV_JPEG && type != CV_PNG && type != CV_GIF) return -1;
    return cv_dimensions(buf, n, w, h) || *w <= 0 || *h <= 0 ? -1 : 0;
}

/* Encodage pour l'URL (UTF-8) : tout sauf A-Z a-z 0-9 - _ . ~ ; d : 3 octets par octet */
static char *encoder(char *d, const char *s)
{
    static const char hex[] = "0123456789ABCDEF";
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') *d++ = (char)c;
        else { *d++ = '%'; *d++ = hex[c >> 4]; *d++ = hex[c & 15]; }
    }
    *d = 0;
    return d;
}

static OSType ostype(const char *s)
{
    return ((OSType)(unsigned char)s[0] << 24) | ((OSType)(unsigned char)s[1] << 16) |
           ((OSType)(unsigned char)s[2] << 8) | (OSType)(unsigned char)s[3];
}

static void titre_bouton(ControlHandle b, const char *u8)
{
    unsigned char p[64];
    p[0] = (unsigned char)utf8_vers_mr(u8, strlen(u8), p + 1, 62);
    SetControlTitle(b, p);
}

static void etat(const char *u8) { if (gRap.etat) gRap.etat(u8); }

/* d19 : images d'une page web triées par leur taille */
static Boolean filtre(void) { return (gDrap & IMG_FILTRE) && gMode != M_COMMONS && gVu; }
/* reste-t-il, à partir de i, des entrées pas encore jugées trop petites ? */
static Boolean reste_apres(int i)
{
    for (; i < gLN; i++) if (!gVu || gVu[i] >= 0) return true;
    return false;
}
/* nombre d'images assez grandes de la liste, ou -1 tant qu'il n'est pas sûr */
static int total_sur(void)
{
    int i, n = 0;
    if (!filtre()) return gLN;
    for (i = 0; i < gLN; i++) { if (gVu[i] == 0) return -1; n += gVu[i] > 0; }
    return n;
}

/* Chargement d'une page d'images : la ligne d'état n'est prise que si
 * l'onglet est montré (sinon elle appartient à l'onglet Web). */
static Boolean a_moi(void) { return gVisible || gMode == M_COMMONS; }
static void etat_page(const char *u8) { if (a_moi()) etat(u8); }

/* Texte d'une page de Commons (auteur, licence) : balises HTML retirées,
 * entités courantes décodées, blancs réduits, 80 octets au plus. */
static char *sans_html(char *s)
{
    char *r = s, *w = s;
    int dans = 0, blanc = 1;
    if (!s) return NULL;
    while (*r) {
        unsigned long c = (unsigned char)*r++;
        if (c == '<') { dans = 1; continue; }
        if (dans) { if (c == '>') dans = 0; continue; }
        if (c == '&') {
            static const char *const nom[] = { "amp;", "lt;", "gt;", "quot;", "#39;", "apos;", "nbsp;" };
            static const char val[] = "&<>\"'' ";
            int k;
            for (k = 0; k < 7; k++)
                if (!strncmp(r, nom[k], strlen(nom[k]))) { c = (unsigned char)val[k]; r += strlen(nom[k]); break; }
            if (k == 7 && *r == '#') {                    /* &#233; ou &#xE9; */
                unsigned long v = 0;
                const char *q = r + 1;
                int hexa = (*q == 'x' || *q == 'X');
                if (hexa) q++;
                while ((*q >= '0' && *q <= '9') || (hexa && ((*q | 32) >= 'a' && (*q | 32) <= 'f')))
                    v = v * (hexa ? 16 : 10) + (unsigned long)(*q <= '9' ? *q - '0' : (*q | 32) - 'a' + 10), q++;
                if (*q == ';' && v > 0 && v < 0x110000UL) {
                    r = (char *)q + 1;
                    if (v >= 0x80) {                      /* UTF-8 : jamais plus long que l'entité */
                        if (v < 0x800) { *w++ = (char)(0xC0 | (v >> 6)); }
                        else if (v < 0x10000) { *w++ = (char)(0xE0 | (v >> 12)); *w++ = (char)(0x80 | ((v >> 6) & 0x3F)); }
                        else { *w++ = (char)(0xF0 | (v >> 18)); *w++ = (char)(0x80 | ((v >> 12) & 0x3F));
                               *w++ = (char)(0x80 | ((v >> 6) & 0x3F)); }
                        *w++ = (char)(0x80 | (v & 0x3F));
                        blanc = 0;
                        continue;
                    }
                    c = v;
                }
            }
        }
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
        if (c == ' ') { if (blanc) continue; blanc = 1; } else blanc = 0;
        *w++ = (char)c;
    }
    while (w > s && w[-1] == ' ') w--;
    *w = 0;
    if (w - s > 80) {                                     /* coupé sur un début de caractère */
        char *f = s + 77;
        while (f > s && ((unsigned char)*f & 0xC0) == 0x80) f--;
        strcpy(f, "\xE2\x80\xA6");                        /* « … » */
    }
    return s;
}

/* --- Couleurs ------------------------------------------------------------ */

static void blanc(void)
{
    RGBColor b = { 0xFFFF, 0xFFFF, 0xFFFF }, n = { 0, 0, 0 };
    BackPat(&qd.white);
    RGBBackColor(&b);
    RGBForeColor(&n);
    PenNormal();
}

static SInt16 profondeur(void)
{
    GDHandle gd = GetMainDevice();
    return (**(**gd).gdPMap).pixelSize;
}

static void texte_theme(Boolean discret)
{
    SInt16 p = profondeur();
    Boolean actif = ((WindowPeek)gFen)->hilited;
    SetThemeTextColor(actif && !discret ? kThemeTextColorModelessDialogActive
                                        : kThemeTextColorModelessDialogInactive, p, p > 1);
}

/* --- Géométrie de la grille --------------------------------------------- */

/* Case k : cellule entière, et boîte de l'image : toute la cellule moins la
 * marge du cadre et la légende (pas carrée : une photo en largeur y gagne) */
static void cellule(int k, Rect *cel, Rect *boite)
{
    short cw = (short)((gZone.right - gZone.left) / COLS), ch = (short)((gZone.bottom - gZone.top) / LIGNES);
    short x = (short)(gZone.left + (k % COLS) * cw), y = (short)(gZone.top + (k / COLS) * ch);
    short bw = cw - 2 * MARGE, bh = ch - 2 * MARGE - LEGENDE;
    if (bw > BOITE) bw = BOITE;
    if (bh > BOITE) bh = BOITE;
    if (bw < 16) bw = 16;
    if (bh < 16) bh = 16;
    SetRect(cel, x, y, x + cw, y + ch);
    boite->left = (short)(x + (cw - bw) / 2);
    boite->top = (short)(y + (ch - LEGENDE - bh) / 2);
    boite->right = boite->left + bw;
    boite->bottom = boite->top + bh;
}

/* Rectangle de l'image dans sa boîte, proportions gardées (jamais agrandie),
 * posée sur le bas de la boîte : légendes d'une rangée sur une même ligne,
 * chacune juste sous son image */
static void dans_boite(const Rect *boite, long w, long h, Rect *r)
{
    long bw = boite->right - boite->left, bh = boite->bottom - boite->top, tw = w, th = h;
    if (tw < 1 || th < 1) tw = th = 1;
    if (tw > bw) { th = th * bw / tw; tw = bw; }
    if (th > bh) { tw = tw * bh / th; th = bh; }
    if (tw < 1) tw = 1;
    if (th < 1) th = 1;
    r->left = (short)(boite->left + (bw - tw) / 2);
    r->top = (short)(boite->bottom - th);
    r->right = (short)(r->left + tw);
    r->bottom = (short)(r->top + th);
}

static void invalider(int k)
{
    Rect cel, boite;
    GrafPtr av;
    if (k < 0 || k >= PAR_PAGE || !gFen) return;
    GetPort(&av);
    SetPort((GrafPtr)gFen);
    cellule(k, &cel, &boite);
    InvalRect(&cel);
    SetPort(av);
}

static void invalider_tout(void)
{
    GrafPtr av;
    if (!gFen) return;
    GetPort(&av);
    SetPort((GrafPtr)gFen);
    InvalRect(&gZone);
    InvalRect(&(**gNote).contrlRect);
    SetPort(av);
}

/* --- Dessin -------------------------------------------------------------- */

static const char *format_court(const char *mime)
{
    if (!strcmp(mime, "image/jpeg")) return "JPG";
    if (!strcmp(mime, "image/png")) return "PNG";
    if (!strcmp(mime, "image/webp")) return "WEBP";
    if (!strcmp(mime, "image/gif")) return "GIF";
    if (!strcmp(mime, "image/tiff")) return "TIFF";
    if (!strncmp(mime, "image/svg", 9)) return "SVG";
    return "?";
}

/* Texte centré, coupé aux espaces, sur plusieurs lignes ; srcOr, sans effacer */
static void texte_centre(const char *u8, const Rect *z)
{
    unsigned char mr[600];
    size_t n = utf8_vers_mr(u8, strlen(u8), mr, sizeof mr), d = 0;
    short larg = z->right - z->left, y = z->top + 12;
    while (d < n && y <= z->bottom) {
        size_t f = d, dernier = 0;
        while (f < n && mr[f] != '\r') {
            if (mr[f] == ' ') dernier = f;
            if (TextWidth(mr, (short)d, (short)(f + 1 - d)) > larg) break;
            f++;
        }
        if (f < n && mr[f] != '\r' && dernier > d) f = dernier;   /* coupe au dernier espace */
        if (f == d) f = d + 1;
        MoveTo((short)(z->left + (larg - TextWidth(mr, (short)d, (short)(f - d))) / 2), y);
        DrawText(mr, (short)d, (short)(f - d));
        d = f;
        while (d < n && (mr[d] == ' ' || mr[d] == '\r')) d++;
        y += 14;
    }
}

static void dessiner_case(int k)
{
    Img *im = &gI[k];
    Rect cel, boite, r;
    char leg[48];
    unsigned char p[64];
    cellule(k, &cel, &boite);
    if (im->etat == 1 && im->gw) {
        PixMapHandle pm = GetGWorldPixMap(im->gw);
        Rect src;
        dans_boite(&boite, im->tw, im->th, &r);
        if (LockPixels(pm)) {
            SetRect(&src, 0, 0, im->tw, im->th);
            blanc();                                         /* CopyBits : noir sur blanc, sans teinte */
            CopyBits((BitMap *)*pm, &((GrafPtr)gFen)->portBits, &src, &r,
                     profondeur() <= 8 ? srcCopy + ditherCopy : srcCopy, NULL);
            UnlockPixels(pm);
        }
    } else {                                                 /* en attente ou en échec : la forme seule */
        RGBColor gris = { 0x9999, 0x9999, 0x9999 };
        dans_boite(&boite, im->w, im->h, &r);
        RGBForeColor(&gris);
        FrameRect(&r);
        if (im->etat < 0) {
            TextFont(kFontIDGeneva); TextSize(12); TextFace(bold);
            MoveTo((short)((r.left + r.right) / 2 - 3), (short)((r.top + r.bottom) / 2 + 5));
            DrawChar('?');
        }
    }
    leg[0] = 0;
    if (im->w > 0) { dimensions(leg, im->w, im->h); strcat(leg, " \xC2\xB7 "); }   /* « · » */
    strcat(leg, format_court(im->mime));
    p[0] = (unsigned char)utf8_vers_mr(leg, strlen(leg), p + 1, 62);
    TextFont(kFontIDGeneva); TextSize(9); TextFace(0);
    TextMode(srcOr);
    {
        FontInfo fi;
        short lw = StringWidth(p), x = (short)((cel.left + cel.right - lw) / 2);
        GetFontInfo(&fi);
        if (k == gSel) {                     /* sélection : un cadre autour de l'image et de sa légende */
            RGBColor h;
            Rect u = r;
            if (x < u.left) u.left = x;
            if (x + lw > u.right) u.right = (short)(x + lw);
            u.bottom = (short)(boite.bottom + 1 + fi.ascent + fi.descent);
            LMGetHiliteRGB(&h);
            RGBForeColor(&h);
            PenSize(MARGE, MARGE);
            InsetRect(&u, -MARGE, -MARGE);
            FrameRect(&u);
            PenNormal();
        }
        texte_theme(k != gSel);
        MoveTo(x, (short)(boite.bottom + 1 + fi.ascent));
        DrawString(p);
    }
}

static pascal void dessin_grille(ControlHandle c, SInt16 part)
{
    int k;
    (void)c; (void)part;
    for (k = 0; k < gN; k++) dessiner_case(k);
    if (!gN && gEtape != E_RECHERCHE) {
        Rect z = gZone;
        InsetRect(&z, 40, 0);
        z.top += (z.bottom - z.top) / 2 - 30;
        texte_theme(true);
        TextFont(kFontIDGeneva); TextSize(10); TextFace(0);
        TextMode(srcOr);
        texte_centre(gAucune && gMode != M_COMMONS && filtre() ?
                         L("Aucune image assez grande sur cette page : celles de moins de 124 pixels "
                           "sur leur petit côté, ou de 220 sur leur grand côté, sont écartées.",
                           "No image large enough on this page: images under 124 pixels on their short "
                           "side, or under 220 on their long side, are left out.") :
                     gAucune && gMode != M_COMMONS ? L("Aucune image utilisable sur cette page.",
                                                       "No usable image on this page.") :
                     gAucune ? L("Aucune image trouvée. Essayez d'autres mots, de préférence en anglais.",
                                 "No image found. Try other words.")
                             : L("Tapez quelques mots en haut (en anglais, la recherche est plus riche : "
                                 "« crew-12 patch »), puis Chercher.\r"
                                 "Les images viennent de Wikimedia Commons, avec leur licence. "
                                 "Télécharger les pose sur le bureau, prêtes pour Photoshop et XPress.",
                                 "Type a few words at the top (for example “crew-12 patch”), then Search.\r"
                                 "The images come from Wikimedia Commons, with their license. "
                                 "Download puts them on the desktop, ready for Photoshop and XPress."), &z);
    }
    blanc();
}

static pascal void dessin_note(ControlHandle c, SInt16 part)
{
    Rect r = (**c).contrlRect;
    char u[180];
    unsigned char p[128];
    (void)part;
    if (gN) {
        strcpy(u, "Page ");
        nombre(u + strlen(u), (unsigned long)gPage + 1);
        strcat(u, L(" \xC2\xB7 images ", " \xC2\xB7 images "));
        nombre(u + strlen(u), (unsigned long)gPage * PAR_PAGE + 1);
        strcat(u, L(" à ", " to "));
        nombre(u + strlen(u), (unsigned long)gPage * PAR_PAGE + (unsigned long)gN);
        if (gMode != M_COMMONS && total_sur() >= 0) {
            strcat(u, L(" sur ", " of "));
            nombre(u + strlen(u), (unsigned long)total_sur());
        }
        strcat(u, " \xC2\xB7 ");
        if (gMode != M_COMMONS) strncat(u, gNomPage, 40); else strcat(u, "Wikimedia Commons");
    } else strcpy(u, gMode != M_COMMONS ? gNomPage : "Wikimedia Commons");
    if (gMode != M_COMMONS && filtre() && gEcartees) {
        strcat(u, L(" \xC2\xB7 petites écartées : ", " \xC2\xB7 small ones left out: "));
        nombre(u + strlen(u), (unsigned long)gEcartees);
    }
    p[0] = (unsigned char)utf8_vers_mr(u, strlen(u), p + 1, 126);
    texte_theme(true);
    TextFont(kFontIDGeneva); TextSize(10); TextFace(0);
    TextMode(srcOr);
    MoveTo((short)((r.left + r.right - StringWidth(p)) / 2), (short)(r.top + 11));
    DrawString(p);
    blanc();
}

/* --- Boutons ------------------------------------------------------------- */

static Boolean telechargement(void) { return gEtape == E_ORIGINAL || gEtape == E_RENDU; }

static void activer(ControlHandle c, Boolean oui)
{
    if (oui == IsControlActive(c)) return;
    if (oui) ActivateControl(c); else DeactivateControl(c);
}

static int vignette_en_cours(void);
/* d19 : page web finie (tri compris) : la suivante sait où commencer */
static Boolean page_prete(void) { return gMode == M_COMMONS || (gEtape != E_RECHERCHE && vignette_en_cours() < 0); }

static void boutons_maj(void)
{
    activer(gBtnPrec, gPage > 0 && !telechargement());
    activer(gBtnSuiv, gSuite && !telechargement() && page_prete() && gPage + 1 < PAGES_LISTE);
    activer(gBtnTelech, telechargement() || (gSel >= 0 && gSel < gN));
    titre_bouton(gBtnTelech, telechargement() ? L("Annuler", "Cancel") : L("Télécharger", "Download"));
    activer(gPopTaille, gMode != M_DIRECT && !telechargement());   /* autres sites : l'original seul */
}

static void article_taille(short i, const char *u8)
{
    unsigned char p[64];
    p[0] = (unsigned char)utf8_vers_mr(u8, strlen(u8), p + 1, 62);
    SetMenuItemText(gMenuTaille, i, p);
}

void img_langue(void)
{
    titre_bouton(gBtnChercher, L("Chercher", "Search"));
    titre_bouton(gBtnPrec, L("< Précédente", "< Previous"));
    titre_bouton(gBtnSuiv, L("Suivante >", "Next >"));
    titre_bouton(gPopTaille, L("Taille :", "Size:"));
    article_taille(IMG_MAX, "Max");
    article_taille(IMG_GRANDE, L("Grande 3840", "Large 3840"));
    article_taille(IMG_MOYENNE, L("Moyenne 1920", "Medium 1920"));
    SetControlValue(gPopTaille, gTaille);         /* le texte affiché suit le menu */
    boutons_maj();
}

void img_taille(short t)
{
    gTaille = t >= IMG_MAX && t <= IMG_MOYENNE ? t : IMG_MAX;
    if (gPopTaille) SetControlValue(gPopTaille, gTaille);
}

void img_creer(WindowPtr fen, ControlHandle panneau, const ImgRappels *r)
{
    Rect zero = { 0, 0, 20, 20 };
    Boolean oui = true;
    ControlUserPaneDrawUPP dg = NewControlUserPaneDrawUPP(dessin_grille);
    ControlUserPaneDrawUPP dn = NewControlUserPaneDrawUPP(dessin_note);
    gFen = fen;
    gRap = *r;
    gGrille = NewControl(fen, &zero, VIDE, true, 0, 0, 0, kControlUserPaneProc, 0);
    gNote = NewControl(fen, &zero, VIDE, true, 0, 0, 0, kControlUserPaneProc, 0);
    SetControlData(gGrille, kControlEntireControl, kControlUserPaneDrawProcTag, sizeof dg, (Ptr)&dg);
    SetControlData(gNote, kControlEntireControl, kControlUserPaneDrawProcTag, sizeof dn, (Ptr)&dn);
    gBtnChercher = NewControl(fen, &zero, VIDE, true, 0, 0, 1, kControlPushButtonProc, 0);
    gBtnPrec = NewControl(fen, &zero, VIDE, true, 0, 0, 1, kControlPushButtonProc, 0);
    gBtnSuiv = NewControl(fen, &zero, VIDE, true, 0, 0, 1, kControlPushButtonProc, 0);
    gBtnTelech = NewControl(fen, &zero, VIDE, true, 0, 0, 1, kControlPushButtonProc, 0);
    gMenuTaille = NewMenu(MENU_TAILLE, VIDE);    /* 1.0d22 : textes posés par img_langue */
    AppendMenu(gMenuTaille, (ConstStr255Param)"\001x");
    AppendMenu(gMenuTaille, (ConstStr255Param)"\001x");
    AppendMenu(gMenuTaille, (ConstStr255Param)"\001x");
    InsertMenu(gMenuTaille, -1);                 /* liste déroulante, hors barre des menus */
    gPopTaille = NewControl(fen, &zero, VIDE, true, popupTitleLeftJust, MENU_TAILLE, 46, kControlPopupButtonProc, 0);
    SetControlData(gBtnChercher, kControlEntireControl, kControlPushButtonDefaultTag, sizeof oui, (Ptr)&oui);
    EmbedControl(gGrille, panneau);
    EmbedControl(gNote, panneau);
    EmbedControl(gBtnChercher, panneau);
    EmbedControl(gBtnPrec, panneau);
    EmbedControl(gBtnSuiv, panneau);
    EmbedControl(gBtnTelech, panneau);
    EmbedControl(gPopTaille, panneau);
    img_langue();
}

void img_placer(const Rect *c)
{
    short y = c->bottom - 20;
    MoveControl(gBtnChercher, c->right - IMG_LARG_CHERCHER, c->top + 1);
    SizeControl(gBtnChercher, IMG_LARG_CHERCHER, 20);
    SetRect(&gZone, c->left, c->top + 32, c->right, c->bottom - 28);
    MoveControl(gGrille, gZone.left, gZone.top);
    SizeControl(gGrille, gZone.right - gZone.left, gZone.bottom - gZone.top);
    MoveControl(gBtnPrec, c->left, y);         SizeControl(gBtnPrec, 120, 20);
    MoveControl(gBtnSuiv, c->left + 128, y);   SizeControl(gBtnSuiv, 120, 20);
    MoveControl(gBtnTelech, c->right - 130, y); SizeControl(gBtnTelech, 130, 20);
    MoveControl(gPopTaille, c->right - 130 - 8 - IMG_LARG_TAILLE, y); SizeControl(gPopTaille, IMG_LARG_TAILLE, 20);
    MoveControl(gNote, c->left + 256, y + 3);
    SizeControl(gNote, c->right - 130 - 8 - IMG_LARG_TAILLE - 8 - (c->left + 256), 16);
}

/* --- Page : données et mémoire ------------------------------------------ */

static void liberer(Img *im)
{
    free(im->titre); free(im->url); free(im->vign); free(im->licence); free(im->auteur);
    if (im->gw) DisposeGWorld(im->gw);
    memset(im, 0, sizeof *im);
}

/* Vignettes et textes de la page rendus (« fichiers temporaires effacés ») */
static void vider_page(void)
{
    int k;
    for (k = 0; k < PAR_PAGE; k++) liberer(&gI[k]);
    gN = 0;
    gSel = -1;
    gT = -1;
    gClicK = -1;
}

/* --- Réseau -------------------------------------------------------------- */

/* GET d'une adresse https://hote/chemin (ou //hote/chemin) */
static int lancer_url(const char *url)
{
    char hote[96];
    const char *p;
    size_t n;
    if (!url) return -1;
    int clair = 0;
    if (!strncmp(url, "https://", 8)) p = url + 8;
    else if (!strncmp(url, "http://", 7)) { p = url + 7; clair = 1; }   /* d19 : sites en http */
    else if (!strncmp(url, "//", 2)) p = url + 2;
    else return -1;
    n = strcspn(p, "/");
    if (n == 0 || n >= sizeof hote || !p[n]) return -1;
    memcpy(hote, p, n);
    hote[n] = 0;
    if (strchr(hote, ':') || strchr(hote, '@')) return -1;      /* autre port, identifiants : refusés */
    return req_demarrer_http(&gR, hote, p + n, clair);
}

static int lancer_api(const char *requete)
{
    int r = req_demarrer_get(&gR, HOTE_API, requete);
    gR.max = 1024L * 1024;                       /* réponse JSON : 1 Mo au plus */
    return r;
}

static void message_page(void)
{
    char m[200];
    if (!gN) return;
    strcpy(m, "Page ");
    nombre(m + strlen(m), (unsigned long)gPage + 1);
    strcat(m, L(" : cliquez une image pour sa licence et sa taille ; double-clic ou Télécharger : "
                "l'original va sur le bureau.",
                ": click an image for its license and size; double-click or Download: "
                "the original goes to the desktop."));
    etat(m);
}

static void page_web(void);
static void sonder(void);

static void chercher_page(void)
{
    char *chemin, *d, n[12];
    req_liberer(&gR);
    gSondeK = -1;
    vider_page();
    gSuite = false;
    gAucune = false;
    gAnnonce = true;
    gErreurVign[0] = 0;
    if (gMode != M_COMMONS) { page_web(); return; }
    chemin = (char *)malloc(600 + 3 * strlen(gCherche));
    if (!chemin) { etat(L("Mémoire insuffisante.", "Not enough memory.")); gEtape = E_LIBRE; return; }
    strcpy(chemin, "/w/api.php?action=query&format=json&formatversion=2"
                   "&generator=search&gsrnamespace=6&gsrlimit=12&gsroffset=");
    nombre(n, (unsigned long)gPage * PAR_PAGE);
    strcat(chemin, n);
    strcat(chemin, "&gsrsearch=");
    d = encoder(chemin + strlen(chemin), gCherche);
    strcpy(d, "&prop=imageinfo&iiprop=url%7Csize%7Cmime%7Cextmetadata"
              "&iiextmetadatafilter=LicenseShortName%7CArtist&iiurlwidth=" LARG_VIGNETTE
              "&iiextmetadatalanguage=");
    strcat(d, L("fr", "en"));
    gEtape = E_RECHERCHE;
    lancer_api(chemin);
    free(chemin);
    etat(L("Recherche sur Wikimedia Commons…", "Searching Wikimedia Commons…"));
    invalider_tout();
    boutons_maj();
}

/* Format d'après l'extension de l'adresse (images d'un site) */
static void mime_de(const char *url, char *mime)
{
    static const char *const ext[] = { ".jpg", ".jpeg", ".png", ".gif", ".webp", ".tif", ".tiff" };
    static const char *const typ[] = { "image/jpeg", "image/jpeg", "image/png", "image/gif", "image/webp",
                                       "image/tiff", "image/tiff" };
    size_t n = strcspn(url, "?#"), k;
    strcpy(mime, "?");
    for (k = 0; k < 7; k++) {
        size_t l = strlen(ext[k]), i;
        if (n < l) continue;
        for (i = 0; i < l && (url[n - l + i] | 32) == ext[k][i]; i++) ;
        if (i == l) { strcpy(mime, typ[k]); return; }
    }
}

/* Nom de fichier d'une adresse : dernier segment, %XX décodés, malloc */
static char *nom_url(const char *url)
{
    size_t n = strcspn(url, "?#"), a = n, i, o = 0;
    char *r;
    while (a > 0 && url[a - 1] != '/') a--;
    r = (char *)malloc(n - a + 8);
    if (!r) return NULL;
    for (i = a; i < n; i++) {
        int h1, h2;
        if (url[i] == '%' && i + 2 < n &&
            (h1 = (url[i + 1] <= '9' ? url[i + 1] - '0' : (url[i + 1] | 32) - 'a' + 10)) >= 0 && h1 < 16 &&
            (h2 = (url[i + 2] <= '9' ? url[i + 2] - '0' : (url[i + 2] | 32) - 'a' + 10)) >= 0 && h2 < 16 &&
            (h1 || h2)) { r[o++] = (char)(h1 * 16 + h2); i += 2; }
        else r[o++] = url[i];
    }
    if (!o) { strcpy(r, "image"); o = 5; }
    r[o] = 0;
    return r;
}

/* d19 : entrées de la liste posées dans la grille à partir de gCur (autres
 * sites), jusqu'à 12, sans celles déjà vues trop petites */
static void ajouter_direct(void)
{
    while (gN < PAR_PAGE && gCur < gLN) {
        int k = gCur++;
        Img *im = &gI[gN];
        if (gVu && gVu[k] < 0) continue;
        memset(im, 0, sizeof *im);
        im->li = k;
        im->url = (char *)malloc(strlen(gListe[2 * k]) + 1);
        im->vign = (char *)malloc(strlen(gListe[2 * k + 1]) + 1);
        im->titre = nom_url(gListe[2 * k]);
        im->licence = (char *)malloc(40);
        if (!im->url || !im->vign || !im->titre || !im->licence) { liberer(im); continue; }
        strcpy(im->url, gListe[2 * k]);
        strcpy(im->vign, gListe[2 * k + 1]);
        strcpy(im->licence, L("droits : voir le site", "rights: see the site"));
        mime_de(im->url, im->mime);
        gN++;
    }
}

/* Page finie (tri compris) : la suivante commencera à gCur */
static void page_finie(void)
{
    if (gMode == M_COMMONS) return;
    if (gPage + 1 <= PAGES_LISTE) gDebP[gPage + 1] = gCur;
    gSuite = reste_apres(gCur);
    boutons_maj();
    invalider_tout();
}

static int gLot0, gLotFin;                /* titres demandés à Commons : [gLot0, gLotFin) */

/* Wikipédia : les 12 titres suivants (sans ceux déjà vus trop petits) demandés à Commons */
static void lancer_titres(void)
{
    size_t l = 600;
    int k, nb = 0;
    char *chemin, *d;
    for (k = gCur; k < gLN && nb < PAR_PAGE; k++) if (!gVu || gVu[k] >= 0) { l += 3 * strlen(gListe[k]) + 3; nb++; }
    if (!nb) {                                   /* liste épuisée : la page est ce qu'elle est */
        gCur = gLN;
        gAucune = (gN == 0);
        gEtape = gN ? E_VIGNETTE : E_LIBRE;
        gPause = 0;
        page_finie();
        return;
    }
    chemin = (char *)malloc(l);
    if (!chemin) { gEtape = E_LIBRE; return; }
    strcpy(chemin, "/w/api.php?action=query&format=json&formatversion=2&prop=imageinfo"
                   "&iiprop=url%7Csize%7Cmime%7Cextmetadata&iiextmetadatafilter=LicenseShortName%7CArtist"
                   "&iiurlwidth=" LARG_VIGNETTE "&iiextmetadatalanguage=");
    strcat(chemin, L("fr", "en"));
    strcat(chemin, "&titles=");
    d = chemin + strlen(chemin);
    gLot0 = gCur;
    for (k = gCur, nb = 0; k < gLN && nb < PAR_PAGE; k++) {
        if (gVu && gVu[k] < 0) continue;
        if (nb++) { strcpy(d, "%7C"); d += 3; }
        d = encoder(d, gListe[k]);
    }
    gLotFin = k;
    gEtape = E_RECHERCHE;
    lancer_api(chemin);
    free(chemin);
    etat_page(L("Images de la page : demande à Wikimedia Commons…", "Page images: asking Wikimedia Commons…"));
}

/* Page d'images de la page web : titres demandés à Commons (Wikipédia), ou
 * adresses posées telles quelles (autres sites) ; d19 : à partir du début
 * de la page (gDebP), les trop petites remplacées par les suivantes */
static void page_web(void)
{
    gAnnonce = true;
    gSuite = false;                              /* connu quand la page est finie */
    gCur = gDebP[gPage];
    if (gMode == M_DIRECT) {
        ajouter_direct();
        gAucune = (gN == 0);
        gEtape = gN ? E_VIGNETTE : E_LIBRE;
        gPause = 0;
        if (!gN) page_finie();
    } else lancer_titres();
    invalider_tout();
    boutons_maj();
}

static void liste_liberer(void)
{
    int k;
    for (k = 0; gListe && k < gLN * gListeM; k++) free(gListe[k]);
    free(gListe);
    free(gLarg);
    free(gVu);
    gListe = NULL;
    gLarg = NULL;
    gVu = NULL;
    gLN = 0;
    gEcartees = 0;
    gSondeK = -1;
}

void img_page(const char *nom_u8, int drapeaux, const char *const *grand, const char *const *petit,
              const long *larg, int n)
{
    int k, wiki = (drapeaux & IMG_WIKI) != 0, m = wiki ? 1 : 2;
    if (n <= 0) return;                          /* page sans image : la grille reste */
    liste_liberer();
    gListe = (char **)calloc((size_t)n * m, sizeof(char *));
    gVu = (signed char *)calloc((size_t)n, 1);
    if (!wiki && larg) gLarg = (long *)malloc((size_t)n * sizeof(long));
    if (!gListe || !gVu) { free(gListe); free(gVu); free(gLarg); gListe = NULL; gVu = NULL; gLarg = NULL; return; }
    if (gLarg) memcpy(gLarg, larg, (size_t)n * sizeof(long));
    gDrap = drapeaux;
    gDebP[0] = 0;
    gMode = wiki ? M_WIKI : M_DIRECT;
    gListeM = m;
    for (k = 0; k < n; k++) {
        const char *g = grand[k], *pt = (!wiki && petit && petit[k]) ? petit[k] : g;
        char *a = (char *)malloc(strlen(g) + 1), *b = wiki ? NULL : (char *)malloc(strlen(pt) + 1);
        if (!a || (!wiki && !b)) { free(a); free(b); break; }
        strcpy(a, g);
        gListe[gLN * m] = a;
        if (!wiki) { strcpy(b, pt); gListe[gLN * m + 1] = b; }
        gLN++;
    }
    gNomPage[0] = 0;
    if (nom_u8) {
        strncpy(gNomPage, nom_u8, sizeof gNomPage - 4);
        gNomPage[sizeof gNomPage - 4] = 0;
        {   /* coupé sur un début de caractère */
            size_t l = strlen(gNomPage);
            while (l && ((unsigned char)gNomPage[l] & 0xC0) == 0x80) l--;
            if (strlen(nom_u8) > l) gNomPage[l] = 0;
        }
    }
    gPage = 0;
    if (telechargement()) { gEnAttente = true; return; }   /* l'original en cours d'abord */
    gEnAttente = false;
    chercher_page();
}

void img_visible(Boolean oui)
{
    gVisible = oui;
    if (oui && gMode != M_COMMONS && gEtape != E_RECHERCHE && !telechargement()) {
        char m[200];
        strcpy(m, L("Images de la page « ", "Images of the page “"));
        strncat(m, gNomPage, 60);
        strcat(m, L(" »", "”"));
        if (total_sur() >= 0) { strcat(m, " : "); nombre(m + strlen(m), (unsigned long)total_sur()); }
        if (filtre()) strcat(m, L(" (petites écartées)", " (small ones left out)"));
        strcat(m, L(". Double-clic ou Télécharger : l'image va sur le bureau.",
                    ". Double-click or Download: the image goes to the desktop."));
        etat(m);
    }
}

void img_lancer(void)
{
    char u[260];
    size_t n = gRap.texte ? gRap.texte(u, sizeof u) : 0;
    if (!n) {
        etat(L("Tapez d'abord ce que vous cherchez, par exemple : crew-12 patch.",
               "First type what you are looking for, for example: crew-12 patch."));
        return;
    }
    if (telechargement()) {                      /* un téléchargement à la fois */
        etat(L("Téléchargement en cours : Annuler d'abord, ou attendre la fin.",
               "Download in progress: Cancel it first, or wait for the end."));
        return;
    }
    free(gCherche);
    gCherche = (char *)malloc(n + 32);
    if (!gCherche) return;
    gMode = M_COMMONS;                           /* la recherche reprend la main sur la page web */
    gEnAttente = false;
    strcpy(gCherche, u);
    strcat(gCherche, " filetype:bitmap|drawing");   /* images seulement (pas de PDF, de son, de vidéo) */
    gPage = 0;
    journal("Images : recherche.");
    chercher_page();
}

/* Remplit im d'après un élément de query.pages ; 0 si inutilisable */
static int remplir(Img *im, const char *js, const jsmntok_t *t, int nt, int pg)
{
    int x, ii, em;
    memset(im, 0, sizeof *im);
    x = json_cle(js, t, nt, pg, "title");
    ii = json_cle(js, t, nt, pg, "imageinfo");
    if (x < 0 || ii < 0 || t[ii].type != JSMN_ARRAY || t[ii].size < 1) return 0;
    im->titre = json_texte(js, &t[x]);
    ii++;                                        /* premier (seul) élément */
    if ((x = json_cle(js, t, nt, ii, "url")) >= 0)      im->url = json_texte(js, &t[x]);
    if ((x = json_cle(js, t, nt, ii, "thumburl")) >= 0) im->vign = json_texte(js, &t[x]);
    if ((x = json_cle(js, t, nt, ii, "width")) >= 0)    im->w = json_entier(js, &t[x]);
    if ((x = json_cle(js, t, nt, ii, "height")) >= 0)   im->h = json_entier(js, &t[x]);
    if ((x = json_cle(js, t, nt, ii, "size")) >= 0)     im->octets = json_entier(js, &t[x]);
    if ((x = json_cle(js, t, nt, ii, "mime")) >= 0) {
        char *mi = json_texte(js, &t[x]);
        if (mi) { strncpy(im->mime, mi, sizeof im->mime - 1); free(mi); }
    }
    em = json_cle(js, t, nt, ii, "extmetadata");
    if (em >= 0) {
        int v = json_cle(js, t, nt, em, "LicenseShortName");
        if (v >= 0 && (x = json_cle(js, t, nt, v, "value")) >= 0) im->licence = sans_html(json_texte(js, &t[x]));
        v = json_cle(js, t, nt, em, "Artist");
        if (v >= 0 && (x = json_cle(js, t, nt, v, "value")) >= 0) im->auteur = sans_html(json_texte(js, &t[x]));
    }
    if (!im->titre || !im->url) { liberer(im); return 0; }
    if (!strncmp(im->titre, "File:", 5)) memmove(im->titre, im->titre + 5, strlen(im->titre + 5) + 1);
    return 1;
}

/* Analyse du JSON ; renvoie un nombre de jetons > 0, et *t (malloc) */
static int analyser(const char *js, size_t n, jsmntok_t **t)
{
    jsmn_parser p;
    int nt;
    *t = NULL;
    jsmn_init(&p);
    nt = jsmn_parse(&p, js, n, NULL, 0);
    if (nt <= 0) return 0;
    *t = (jsmntok_t *)malloc((size_t)nt * sizeof(jsmntok_t));
    if (!*t) return 0;
    jsmn_init(&p);
    if (jsmn_parse(&p, js, n, *t, (unsigned int)nt) < 0 || (*t)[0].type != JSMN_OBJECT) {
        free(*t); *t = NULL; return 0;
    }
    return nt;
}

/* Erreur de l'API (« error.info ») dans m, s'il y en a une */
static int erreur_api(const char *js, const jsmntok_t *t, int nt, char *m, size_t cap)
{
    int e = json_cle(js, t, nt, 0, "error"), x;
    char *info;
    if (e < 0) return 0;
    strcpy(m, "Commons : ");
    x = json_cle(js, t, nt, e, "info");
    info = x >= 0 ? json_texte(js, &t[x]) : NULL;
    if (info) { strncat(m, info, cap - strlen(m) - 1); free(info); }
    return 1;
}

static void fin_recherche(EtatReq e)
{
    jsmntok_t *t;
    int nt, q, pages, i, k, m = 0;
    struct { long index; int tok; } ordre[PAR_PAGE];
    char msg[200];

    gEtape = E_LIBRE;
    if (e != REQ_FINIE || gR.statut != 200) {
        if (e == REQ_FINIE) {
            strcpy(msg, L("Wikimedia Commons a répondu HTTP ", "Wikimedia Commons replied HTTP "));
            nombre(msg + strlen(msg), (unsigned long)gR.statut);
            strcat(msg, gR.statut == 429 ? L(" (trop de demandes : réessayez dans une minute).",
                                             " (too many requests: try again in a minute).") : ".");
        } else mr_vers_utf8(gR.erreur, strlen((const char *)gR.erreur), msg, sizeof msg);
        req_liberer(&gR);
        etat_page(msg);
        invalider_tout();
        boutons_maj();
        return;
    }
    nt = analyser(gR.corps, gR.corps_n, &t);
    if (!nt) {
        req_liberer(&gR);
        etat_page(L("Réponse illisible de Wikimedia Commons.", "Unreadable reply from Wikimedia Commons."));
        boutons_maj();
        return;
    }
    if (erreur_api(gR.corps, t, nt, msg, sizeof msg)) {
        free(t); req_liberer(&gR); etat_page(msg); boutons_maj(); return;
    }
    if (gMode == M_COMMONS) gSuite = json_cle(gR.corps, t, nt, 0, "continue") >= 0;
    q = json_cle(gR.corps, t, nt, 0, "query");
    pages = q >= 0 ? json_cle(gR.corps, t, nt, q, "pages") : -1;
    if (pages >= 0 && t[pages].type == JSMN_ARRAY) {
        i = pages + 1;
        for (k = 0; k < t[pages].size && i < nt; k++) {
            int x = json_cle(gR.corps, t, nt, i, "index");
            if (m < PAR_PAGE) {                  /* « index » : rang de la recherche (les pages
                                                    arrivent dans l'ordre de leur numéro) */
                ordre[m].index = x >= 0 ? json_entier(gR.corps, &t[x]) : 1000 + k;
                if (gMode == M_WIKI && (x = json_cle(gR.corps, t, nt, i, "title")) >= 0) {
                    char *ti = json_texte(gR.corps, &t[x]);     /* page web : ordre de la page */
                    int j;
                    for (j = gLot0; ti && j < gLN && j < gLotFin; j++)
                        if (!strcmp(ti, gListe[j])) { ordre[m].index = j; break; }
                    free(ti);
                }
                ordre[m].tok = i;
                m++;
            }
            i = json_sauter(t, i, nt);
        }
    }
    for (i = 1; i < m; i++) {                    /* tri par insertion : 12 éléments */
        long v = ordre[i].index; int tk = ordre[i].tok;
        for (k = i - 1; k >= 0 && ordre[k].index > v; k--) ordre[k + 1] = ordre[k];
        ordre[k + 1].index = v; ordre[k + 1].tok = tk;
    }
    for (i = 0; i < m; i++) {
        long j = ordre[i].index;                 /* page web : rang dans la liste */
        Img *im = &gI[gN];
        if (gMode == M_WIKI && gN >= PAR_PAGE) { /* page pleine : la suivante reprend ici */
            if (j >= gLot0 && j < gLotFin) gLotFin = (int)j;
            break;
        }
        if (!remplir(im, gR.corps, t, nt, ordre[i].tok)) continue;
        im->li = gMode == M_WIKI && j >= 0 && j < gLN ? (int)j : -1;
        if (gMode == M_WIKI && filtre() && im->w > 0 && im->h > 0 && !assez_grande(im->w, im->h)) {
            if (im->li >= 0) gVu[im->li] = -1;   /* d19 : trop petite (taille donnée par Commons) */
            gEcartees++;
            liberer(im);
            continue;
        }
        if (gMode == M_WIKI && im->li >= 0 && gVu) gVu[im->li] = 1;
        gN++;
    }
    free(t);
    req_liberer(&gR);
    if (gMode == M_WIKI) {
        int k;
        for (k = gLot0; gVu && k < gLotFin; k++) if (!gVu[k]) gVu[k] = -2;  /* absents de Commons : écartés */
        gCur = gLotFin;
        if (gN < PAR_PAGE && reste_apres(gCur)) { lancer_titres(); return; }   /* d19 : page à compléter */
        page_finie();
    }
    gAucune = (gN == 0);
    if (gN) {
        gEtape = E_VIGNETTE;                     /* img_tache lance les vignettes une à une */
        gPause = 0;
        etat_page(L("Vignettes…", "Thumbnails…"));
    } else
        etat_page(gPage ? L("Plus d'autres images.", "No more images.")
                        : L("Aucune image trouvée.", "No image found."));
    invalider_tout();
    boutons_maj();
}

/* Vignette décodée -> GWorld de 192 x 192 au plus (moyenne des pixels
 * couverts : nette, sans crénelage ; transparence posée sur du blanc) */
static int reduire(Img *im, const cv_image *s)
{
    long W = s->w, H = s->h, tw, th, x, y;
    int comp = s->comp;
    Rect r;
    GWorldPtr gw = NULL;
    PixMapHandle pm;
    unsigned char *base;
    long rb;
    if (W >= H) { tw = W < BOITE ? W : BOITE; th = H * tw / W; }
    else        { th = H < BOITE ? H : BOITE; tw = W * th / H; }
    if (tw < 1) tw = 1;
    if (th < 1) th = 1;
    SetRect(&r, 0, 0, (short)tw, (short)th);
    if (NewGWorld(&gw, 32, &r, NULL, NULL, useTempMem) != noErr &&
        NewGWorld(&gw, 32, &r, NULL, NULL, 0) != noErr) return 0;
    pm = GetGWorldPixMap(gw);
    if (!LockPixels(pm)) { DisposeGWorld(gw); return 0; }
    base = (unsigned char *)GetPixBaseAddr(pm);
    rb = (**pm).rowBytes & 0x3FFF;
    for (y = 0; y < th; y++) {
        long y0 = y * H / th, y1 = (y + 1) * H / th;
        unsigned char *d = base + y * rb;
        if (y1 <= y0) y1 = y0 + 1;
        for (x = 0; x < tw; x++) {
            long x0 = x * W / tw, x1 = (x + 1) * W / tw, yy, xx;
            unsigned long sr = 0, sg = 0, sb = 0, sa = 0, nb = 0;
            if (x1 <= x0) x1 = x0 + 1;
            for (yy = y0; yy < y1; yy++) {
                const unsigned char *p = s->px + (yy * W + x0) * comp;
                for (xx = x0; xx < x1; xx++, p += comp) {
                    if (comp == 4) {
                        unsigned long a = p[3];
                        sr += p[0] * a; sg += p[1] * a; sb += p[2] * a; sa += a;
                    } else { sr += p[0]; sg += p[1]; sb += p[2]; }
                    nb++;
                }
            }
            d[0] = 0;
            if (comp == 4) {                       /* (somme c·a + 255·(255·n − somme a)) / (255·n) */
                unsigned long fond = 255UL * (255UL * nb - sa), div = 255UL * nb;
                d[1] = (unsigned char)((sr + fond) / div);
                d[2] = (unsigned char)((sg + fond) / div);
                d[3] = (unsigned char)((sb + fond) / div);
            } else {
                d[1] = (unsigned char)(sr / nb); d[2] = (unsigned char)(sg / nb); d[3] = (unsigned char)(sb / nb);
            }
            d += 4;
        }
    }
    UnlockPixels(pm);
    im->gw = gw;
    im->tw = (short)tw;
    im->th = (short)th;
    return 1;
}

/* d19 : taille de l'original d'une entrée de page web, d'après l'en-tête de
 * sa vignette reçue (w x h) : srcset donne la largeur de l'original ; un
 * original lié à part (larg -1) reste inconnu (0) */
static void taille_vraie(int li, int w, int h, long *W, long *H)
{
    long lg = gLarg && li >= 0 ? gLarg[li] : 0;
    *W = *H = 0;
    if (w <= 0 || h <= 0 || lg < 0) return;
    *W = lg > 0 ? lg : w;
    *H = lg > 0 ? (long)h * lg / w : h;
}

/* 1 : vignette prête ; 0 : illisible ; 2 (d19) : image trop petite, laissée */
static int vignette_decodee(Img *im, const unsigned char *buf, size_t n)
{
    cv_image img;
    int type = cv_detect(buf, n), ok;
    long lim = gMode == M_DIRECT ? PIXELS_PAGE : PIXELS_MAX;
    if (gMode == M_DIRECT) {                     /* taille lue dans l'en-tête, avant de décoder */
        int w, h;
        long W, H;
        if (!taille_entete(buf, n, &w, &h)) {
            taille_vraie(im->li, w, h, &W, &H);
            im->w = W; im->h = H;
            if (W && filtre() && !assez_grande(W, H)) return 2;
        }
    }
    if (type == CV_WEBP) {
        cv_infos inf;
        if (cv_webp_infos(buf, n, &inf) || (long)inf.w * inf.h > lim) return 0;
    } else if (type != CV_JPEG && type != CV_PNG && type != CV_GIF) return 0;
    if (cv_decode(buf, n, type, &img)) return 0;
    if (!strcmp(im->mime, "?")) {                /* format vu dans les octets (adresse sans extension) */
        static const char *const nom[] = { "image/jpeg", "image/png", "image/gif", "image/webp" };
        int q = type == CV_JPEG ? 0 : type == CV_PNG ? 1 : type == CV_GIF ? 2 : 3;
        strcpy(im->mime, nom[q]);
    }
    ok = (long)img.w * img.h <= lim && reduire(im, &img);
    cv_free(&img);
    return ok;
}

/* Prochaine vignette à charger ; aucune : l'onglet est libre */
static void vignette_suivante(void)
{
    int k;
    for (k = 0; k < gN; k++) {
        if (gI[k].etat != 0) continue;
        if (!gI[k].vign || lancer_url(gI[k].vign)) {
            req_liberer(&gR);
            gI[k].etat = -1;
            invalider(k);
            continue;
        }
        gR.max = gMode == M_DIRECT ? 8L * 1024 * 1024 : 4L * 1024 * 1024;
        gEtape = E_VIGNETTE;
        gDernier = 0;
        {   /* « Vignettes : 4 sur 12… » */
            char m[80];
            strcpy(m, L("Vignettes : ", "Thumbnails: "));
            nombre(m + strlen(m), (unsigned long)k + 1);
            strcat(m, L(" sur ", " of "));
            nombre(m + strlen(m), (unsigned long)gN);
            strcat(m, "\xE2\x80\xA6");
            if (gAnnonce && a_moi()) etat(m);
        }
        return;                                  /* la vignette en cours : la première « 0 » */
    }
    gEtape = E_LIBRE;
    if (gMode != M_COMMONS) page_finie();
    if (gAnnonce) {
        int ok = 0;
        for (k = 0; k < gN; k++) ok += (gI[k].etat == 1);
        gAnnonce = false;
        if (a_moi()) {
            if (!ok && gErreurVign[0]) etat(gErreurVign);
            else if (!gN && gMode != M_COMMONS && filtre())
                etat(L("Aucune image assez grande sur cette page web.", "No image large enough on this web page."));
            else message_page();
        }
    }
    sonder();                                    /* d19 : visite complète, le reste de la liste */
}

/* d19 : visite complète (IMG_TOUT) : les entrées pas encore vues sont
 * demandées une à une, comme le ferait un navigateur, et jugées d'après leur
 * en-tête ; rien n'est gardé. Le total des images assez grandes devient sûr. */
static void sonder(void)
{
    int j;
    if (!(gDrap & IMG_TOUT) || gMode != M_DIRECT || !gVu || telechargement()) return;
    for (j = 0; j < gLN; j++) {
        if (gVu[j] != 0) continue;
        if (lancer_url(gListe[2 * j + 1])) { req_liberer(&gR); gVu[j] = 2; continue; }
        gR.max = 8L * 1024 * 1024;
        gSondeK = j;
        gEtape = E_SONDE;
        return;
    }
}

static void fin_sonde(EtatReq e)
{
    int j = gSondeK;
    gSondeK = -1;
    if (j >= 0 && j < gLN && gVu) {
        int w, h;
        long W, H;
        gVu[j] = 2;
        if (e == REQ_FINIE && gR.statut == 200 &&
            !taille_entete((const unsigned char *)gR.corps, gR.corps_n, &w, &h)) {
            taille_vraie(j, w, h, &W, &H);
            if (W && filtre() && !assez_grande(W, H)) { gVu[j] = -1; gEcartees++; }
            else gVu[j] = 1;
        }
    }
    req_liberer(&gR);
    gEtape = E_VIGNETTE;                         /* vignette_suivante : rien en attente -> la suivante */
    gPause = 0;
    page_finie();
}

static int vignette_en_cours(void)
{
    int k;
    for (k = 0; k < gN; k++) if (gI[k].etat == 0) return k;
    return -1;
}

/* d19 : case k trop petite : rendue, les suivantes avancent, et la prochaine
 * entrée de la liste vient en dernière place */
static void ecarter(int k)
{
    if (gVu && gI[k].li >= 0) gVu[gI[k].li] = -1;
    gEcartees++;
    liberer(&gI[k]);
    memmove(&gI[k], &gI[k + 1], (size_t)(gN - k - 1) * sizeof(Img));
    memset(&gI[gN - 1], 0, sizeof(Img));
    gN--;
    if (gSel == k) gSel = -1; else if (gSel > k) gSel--;
    if (gT > k) gT--;
    if (gClicK == k) gClicK = -1; else if (gClicK > k) gClicK--;
    ajouter_direct();
    gAucune = (gN == 0);
    invalider_tout();
    boutons_maj();
}

static void fin_vignette(EtatReq e)
{
    int k = vignette_en_cours();
    Img *im = k >= 0 ? &gI[k] : NULL;
    if (!im) { req_liberer(&gR); return; }
    if (e == REQ_FINIE && gR.statut == 200) {
        int v = vignette_decodee(im, (const unsigned char *)gR.corps, gR.corps_n);
        if (v == 2) { req_liberer(&gR); ecarter(k); return; }
        im->etat = v ? 1 : -1;
        if (gMode != M_COMMONS && gVu && im->li >= 0) gVu[im->li] = v ? 1 : 2;
    }
    else if (e == REQ_FINIE && (gR.statut == 429 || gR.statut == 503) && im->essais < 3) {
        im->essais++;                            /* serveur chargé : on attend un peu, puis on réessaie */
        gPause = TickCount() + 120UL * (unsigned long)im->essais;
    } else {
        im->etat = -1;
        if (e == REQ_FINIE) {
            strcpy(gErreurVign, L("Vignettes refusées par Commons : HTTP ", "Thumbnails refused by Commons: HTTP "));
            nombre(gErreurVign + strlen(gErreurVign), (unsigned long)gR.statut);
            journal_n("Images : vignette refusée, HTTP", (long)gR.statut);
        } else {
            strcpy(gErreurVign, L("Vignettes impossibles : ", "Thumbnails failed: "));
            mr_vers_utf8(gR.erreur, strlen((const char *)gR.erreur),
                         gErreurVign + strlen(gErreurVign), sizeof gErreurVign - strlen(gErreurVign));
        }
    }
    req_liberer(&gR);
    invalider(k);
}

/* --- Téléchargement de l'original ---------------------------------------- */

static Boolean direct(const char *mime)
{
    return !strcmp(mime, "image/jpeg") || !strcmp(mime, "image/png") || !strcmp(mime, "image/gif") ||
           !strcmp(mime, "image/tiff") || !strcmp(mime, "image/webp");
}

static void reprendre_vignettes(void)
{
    if (gEnAttente) {                            /* page web changée pendant le téléchargement */
        gEnAttente = false;
        chercher_page();
        return;
    }
    {   /* vignettes à finir, ou visite complète à poursuivre ; sinon rien */
        int j = 0;
        if ((gDrap & IMG_TOUT) && gMode == M_DIRECT && gVu) for (j = 0; j < gLN && gVu[j]; j++) ;
        gEtape = vignette_en_cours() >= 0 || (gVu && j < gLN && (gDrap & IMG_TOUT) && gMode == M_DIRECT) ? E_VIGNETTE : E_LIBRE;
    }
    gPause = 0;
    boutons_maj();
}

static void memoire_manque(unsigned long ko)
{
    char m[120];
    strcpy(m, L("Il faudrait environ ", "About "));
    nombre(m + strlen(m), ko / 1024 + 1);
    strcat(m, L(" Mo de mémoire libre.", " MB of free memory would be needed."));
    if (gRap.alerte) gRap.alerte(L("Pas assez de mémoire pour cette image.", "Not enough memory for this image."), m);
}

/* 1.0d23 : le bureau peut-il recevoir l'image, avant tout téléchargement ?
 * Disque verrouillé (disque ou image disque verrouillés, CD-ROM, disque en
 * lecture seule) ou trop plein pour octets (0 : taille inconnue, non
 * vérifiée) : dit par une alerte et dans la ligne d'état, rien n'est lancé. */
static Boolean bureau_pret(unsigned long octets)
{
    HParamBlockRec pb;
    short vref;
    long dir;
    char m[160];
    if (FindFolder(kOnSystemDisk, kDesktopFolderType, kCreateFolder, &vref, &dir)) return true;   /* nom_libre le dira */
    memset(&pb, 0, sizeof pb);
    pb.volumeParam.ioVRefNum = vref;
    pb.volumeParam.ioVolIndex = 0;
    if (PBHGetVInfoSync(&pb)) return true;
    if (pb.volumeParam.ioVAtrb & 0x8080) {          /* bit 7 : verrou matériel ; bit 15 : verrou logiciel */
        journal("Images : bureau sur un disque verrouille, telechargement non lance.");
        etat(L("Le bureau est sur un disque verrouillé : rien ne peut y être enregistré. Téléchargement non lancé.",
               "The desktop is on a locked disk: nothing can be saved there. Download not started."));
        if (gRap.alerte) gRap.alerte(L("Le bureau est sur un disque verrouillé (lecture seule).",
                                       "The desktop is on a locked (read-only) disk."),
                                     L("Rien ne peut y être enregistré : le téléchargement n'est pas lancé.",
                                       "Nothing can be saved there: the download is not started."));
        return false;
    }
    if (octets && (unsigned long)pb.volumeParam.ioVFrBlk * (unsigned long)pb.volumeParam.ioVAlBlkSiz < octets + 512UL * 1024) {
        journal_n("Images : disque du bureau trop plein, Ko libres", (long)((unsigned long)pb.volumeParam.ioVFrBlk * (unsigned long)pb.volumeParam.ioVAlBlkSiz / 1024));
        strcpy(m, L("Il faudrait environ ", "About "));
        nombre(m + strlen(m), octets / 1048576UL + 1);
        strcat(m, L(" Mo libres sur le disque du bureau : téléchargement non lancé.", " MB free on the desktop's disk would be needed: download not started."));
        etat(m);
        if (gRap.alerte) gRap.alerte(L("Pas assez de place sur le disque du bureau.", "Not enough room on the desktop's disk."), m);
        return false;
    }
    return true;
}

/* 1.0d22 : largeur standard de Commons pour un grand côté de cote pixels au
 * plus (la plus grande qui tient ; une image très haute peut être plus
 * étroite). Commons ne fait que des largeurs : pour une image en hauteur, la
 * largeur se déduit de ses proportions. */
static long largeur_pas(long w, long h, long cote)
{
    long cible = w >= h ? cote : (long)((double)cote * (double)w / (double)h), l = PAS_COMMONS[0];
    unsigned k;
    for (k = 0; k < sizeof PAS_COMMONS / sizeof PAS_COMMONS[0]; k++) if (PAS_COMMONS[k] <= cible) l = PAS_COMMONS[k];
    return l;
}

/* Version réduite d'une image de w x h pour la taille t : sa largeur, ou 0
 * pour l'original (Max, ou image déjà assez petite). */
static long largeur_reduite(long w, long h, short t)
{
    long cote = t == IMG_MOYENNE ? 1920 : t == IMG_GRANDE ? 3840 : 0, l;
    if (!cote || w <= 0 || h <= 0 || (w > h ? w : h) <= cote) return 0;
    l = largeur_pas(w, h, cote);
    return l < w ? l : 0;
}

static void telecharger(void)
{
    Img *im;
    long lr = 0;
    if (gSel < 0 || gSel >= gN || telechargement() || gEtape == E_RECHERCHE) return;
    im = &gI[gSel];
    req_liberer(&gR);                            /* vignette en cours : reprise après */
    gSondeK = -1;                                /* d19 : visite complète, reprise après aussi */
    gT = gSel;
    gAnnonce = false;
    if (gMode != M_DIRECT && direct(im->mime)) lr = largeur_reduite(im->w, im->h, gTaille);
    if (!bureau_pret(lr > 0 ? (unsigned long)((double)lr * ((double)lr * im->h / im->w))      /* 1.0d23 */
                            : (direct(im->mime) || gMode == M_DIRECT) && im->octets > 0 ? (unsigned long)im->octets : 0)) {
        gT = -1;
        reprendre_vignettes();
        return;
    }
    gReduite = lr > 0;
    if (gReduite) {                              /* 1.0d22 : mémoire pour la version réduite (1 octet par pixel, large) */
        unsigned long besoin = (unsigned long)((double)lr * ((double)lr * im->h / im->w) / 1024.0) + 1024;
        if (besoin > cv_mem_libre_ko()) { memoire_manque(besoin); reprendre_vignettes(); return; }
        journal_n("Images : version reduite par Commons, largeur", lr);
    }
    if (gMode == M_DIRECT || (direct(im->mime) && !gReduite)) {
        unsigned long besoin = (unsigned long)im->octets / 1024 + 1024;
        if (besoin > cv_mem_libre_ko()) { memoire_manque(besoin); reprendre_vignettes(); return; }
        gEtape = E_ORIGINAL;
        gRenduW = gRenduH = 0;
        if (lancer_url(im->url)) { etat(L("Adresse de l'image illisible.", "Unreadable image address.")); req_liberer(&gR); reprendre_vignettes(); return; }
        if (im->octets > 0) { gR.prevu = (size_t)im->octets; gR.max = (size_t)im->octets + 262144UL; }
    } else {                                     /* SVG et autres : rendu PNG par Commons ; 1.0d22 : ou version
                                                    réduite d'une image, à une largeur standard */
        char *chemin = (char *)malloc(300 + 3 * strlen(im->titre)), *d, *t;
        long l = gReduite ? lr : largeur_pas(im->w > 0 ? im->w : 1, im->h > 0 ? im->h : 1, gTaille == IMG_MOYENNE ? 1920 : 3840);
        if (!chemin) return;
        t = (char *)malloc(strlen(im->titre) + 6);
        if (!t) { free(chemin); return; }
        strcpy(t, "File:");
        strcat(t, im->titre);
        strcpy(chemin, "/w/api.php?action=query&format=json&formatversion=2&prop=imageinfo"
                       "&iiprop=url&iiurlwidth=");
        nombre(chemin + strlen(chemin), (unsigned long)l);
        strcat(chemin, "&titles=");
        d = encoder(chemin + strlen(chemin), t);
        (void)d;
        gEtape = E_RENDU;
        lancer_api(chemin);
        free(chemin); free(t);
    }
    gDernier = 0;
    etat(L("Téléchargement…", "Downloading…"));
    boutons_maj();
}

static void pas_de_rendu(void)
{
    etat(gReduite ? L("Commons n'a pas fourni de version réduite de cette image. Taille « Max » : l'original.",
                      "Commons gave no reduced version of this image. Size \"Max\": the original.")
                  : L("Commons n'a pas fourni de version PNG de cette image.", "Commons gave no PNG version of this image."));
    gT = -1;
    gRenduW = gRenduH = 0;
    gReduite = 0;
    reprendre_vignettes();
}

static void fin_rendu(EtatReq e)
{
    jsmntok_t *t;
    int nt, q, p, ii, x;
    char *url = NULL, msg[200];
    if (e != REQ_FINIE || gR.statut != 200 || !(nt = analyser(gR.corps, gR.corps_n, &t))) {
        req_liberer(&gR);
        pas_de_rendu();
        return;
    }
    if (erreur_api(gR.corps, t, nt, msg, sizeof msg)) {
        free(t); req_liberer(&gR); etat(msg);
        gT = -1; gRenduW = gRenduH = 0; gReduite = 0;
        reprendre_vignettes(); return;
    }
    q = json_cle(gR.corps, t, nt, 0, "query");
    p = q >= 0 ? json_cle(gR.corps, t, nt, q, "pages") : -1;
    if (p >= 0 && t[p].type == JSMN_ARRAY && t[p].size > 0) {
        ii = json_cle(gR.corps, t, nt, p + 1, "imageinfo");
        if (ii >= 0 && t[ii].type == JSMN_ARRAY && t[ii].size > 0) {
            if ((x = json_cle(gR.corps, t, nt, ii + 1, "thumburl")) >= 0) url = json_texte(gR.corps, &t[x]);
            if ((x = json_cle(gR.corps, t, nt, ii + 1, "thumbwidth")) >= 0) gRenduW = json_entier(gR.corps, &t[x]);
            if ((x = json_cle(gR.corps, t, nt, ii + 1, "thumbheight")) >= 0) gRenduH = json_entier(gR.corps, &t[x]);
        }
    }
    free(t);
    req_liberer(&gR);
    gEtape = E_ORIGINAL;
    if (!url || lancer_url(url)) {
        free(url);
        req_liberer(&gR);
        pas_de_rendu();
        return;
    }
    free(url);
    gR.max = 32L * 1024 * 1024;
}

/* Sortie de l'encodeur vers un fichier, par morceaux de 64 Ko (comme Convertir WebP) */
typedef struct { cv_sortie s; short ref; unsigned char *t; long n; OSErr e; } SortieFichier;

static OSErr vider(SortieFichier *o)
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
    SortieFichier *o = (SortieFichier *)s;
    while (n) {
        long k = TAMPON - o->n;
        if ((size_t)k > n) k = (long)n;
        memcpy(o->t + o->n, p, (size_t)k);
        o->n += k; p += k; n -= (size_t)k;
        if (o->n == TAMPON && vider(o)) return -1;
    }
    return 0;
}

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

/* Crée le fichier et y écrit : l'image encodée (img) ou les octets reçus (buf),
 * suivis de suite (ns octets, 0 : rien). Puis relit tout : mêmes octets,
 * sinon le fichier est effacé. */
static int ecrire(FSSpec *fs, OSType type, const cv_image *img, int png,
                  const unsigned char *buf, size_t n, const unsigned char *suite, size_t ns)
{
    SortieFichier o;
    unsigned long crc = 0, total = 0, crc2, total2;
    int r = 0;
    OSErr e;
    memset(&o, 0, sizeof o);
    e = FSpCreate(fs, CREATEUR, type, smSystemScript);
    if (e) return e;
    e = FSpOpenDF(fs, fsRdWrPerm, &o.ref);
    if (e) { FSpDelete(fs); return e; }
    if (img) {
        o.t = (unsigned char *)cv_mem_malloc(TAMPON);
        if (!o.t) r = CV_MEMOIRE;
        else {
            o.s.ecrire = vers_fichier;
            r = cv_encode_vers(img, png, &o.s);
            if (!r && vider(&o)) r = CV_ERREUR;
            crc = o.s.crc; total = o.s.total;
        }
    } else {
        long c = (long)n, c2 = (long)ns;
        e = FSWrite(o.ref, &c, buf);
        if (e || c != (long)n) r = CV_ERREUR;
        else if (ns && (FSWrite(o.ref, &c2, suite) || c2 != (long)ns)) r = CV_ERREUR;   /* 1.0d21 : fin ajoutée */
        crc = cv_crc32(cv_crc32(CV_CRC_DEPART, buf, n), suite, ns); total = (unsigned long)(n + ns);
    }
    if (!r && SetEOF(o.ref, (long)total)) r = CV_ERREUR;
    FSClose(o.ref);
    cv_mem_free(o.t);
    if (!r) {
        FlushVol(NULL, fs->vRefNum);
        if (relire_crc(fs, &crc2, &total2) || crc2 != crc || total2 != total) r = CV_ERREUR;
    }
    if (r) FSpDelete(fs);
    return r == CV_MEMOIRE ? CV_MEMOIRE : (r ? (o.e ? o.e : ioErr) : 0);
}

/* Nom libre sur le bureau : titre sans son extension, MacRoman, 31 caractères */
static OSErr nom_libre(const char *titre, const char *ext, FSSpec *fs)
{
    unsigned char mr[256], nom[32], p[33];
    const char *point = strrchr(titre, '.');
    size_t lg = strlen(titre), n, l;
    short vref;
    long dir;
    int s;
    OSErr e = FindFolder(kOnSystemDisk, kDesktopFolderType, kCreateFolder, &vref, &dir);
    if (e) return e;
    if (point && lg - (size_t)(point - titre) <= 6) lg = (size_t)(point - titre);   /* « .jpeg », « .svg »... */
    {
        char *racine = (char *)malloc(lg + 1);
        if (!racine) return memFullErr;
        memcpy(racine, titre, lg);
        racine[lg] = 0;
        n = cv_utf8_to_macroman(racine, mr, sizeof mr);
        free(racine);
    }
    for (s = 1; s < 100; s++) {
        l = cv_name31(mr, n, s, ext, nom);
        p[0] = (unsigned char)l;
        memcpy(p + 1, nom, l);
        e = FSMakeFSSpec(vref, dir, p, fs);
        if (e == fnfErr) return noErr;
        if (e) return e;
    }
    return dupFNErr;
}

/* Icône d'après la vignette (GWorld 32 bits xRVB, 160 px au plus) ; sinon
 * d'après l'image décodée (WebP converti). 1.0d21 : image incomplète
 * (rouge >= 0) : rouge pur à partir de rouge millièmes de la hauteur (1000 :
 * les deux dernières lignes de l'icône seulement) ; sans vignette, un
 * rectangle rouge. Renvoie la taille de la fourche, 0 si rien n'a pu être
 * fait. */
static long icone_pour(Img *im, const cv_image *img, unsigned char *f, long rouge, long w, long h)
{
    long n = 0;
    if (im->gw) {
        PixMapHandle pm = GetGWorldPixMap(im->gw);
        unsigned char *rvb = (unsigned char *)cv_mem_malloc((size_t)im->tw * im->th * 3);
        if (rvb && LockPixels(pm)) {
            const unsigned char *base = (const unsigned char *)GetPixBaseAddr(pm);
            long rb = (**pm).rowBytes & 0x3FFF, x, y;
            unsigned char *d = rvb;
            for (y = 0; y < im->th; y++)
                for (x = 0; x < im->tw; x++, d += 3) {
                    const unsigned char *p = base + y * rb + x * 4;
                    d[0] = p[1]; d[1] = p[2]; d[2] = p[3];
                }
            UnlockPixels(pm);
            n = (long)(rouge < 0 ? cv_icone(rvb, im->tw, im->th, 3, f)
                                 : cv_icone_incomplete(rvb, im->tw, im->th, 3, rouge * im->th / 1000, f));
        }
        cv_mem_free(rvb);
    }
    if (!n && img && img->px) n = (long)cv_icone(img->px, img->w, img->h, img->comp, f);
    if (!n && rouge >= 0 && w > 0 && h > 0 && w < 100000L && h < 100000L) n = (long)cv_icone_rouge((int)w, (int)h, f);
    return n;
}

/* 1.0d21 : où commence la partie manquante d'une image reçue en partie, en
 * millièmes de sa hauteur ; 1000 : rien ne manque visiblement (fin seule).
 * JPEG ordinaire, PNG, GIF : les octets vont à peu près ligne par ligne ;
 * JPEG progressif : son premier balayage (couleurs moyennes de toute
 * l'image) est-il entier ? Sans longueur annoncée : 1000. */
static long rouge_millieme(const unsigned char *b, size_t n, int type, long attendu)
{
    if (type == CV_JPEG) {
        size_t i = 2;
        int prog = 0;
        while (i + 4 <= n && b[i] == 0xFF) {             /* segments jusqu'au premier balayage */
            unsigned m = b[i + 1];
            if (m == 0xFF) { i++; continue; }
            if (m == 0xC2) prog = 1;
            if (m == 0xDA) {
                const unsigned char *q = b + i + 2, *fin = b + n - 1;
                if (!prog) break;
                while (q < fin && (q = (const unsigned char *)memchr(q, 0xFF, (size_t)(fin - q))) != NULL) {
                    if (q[1] == 0xDA) return 1000;       /* 2e balayage commencé : toutes les lignes sont là */
                    q++;
                }
                return 0;                                /* 1er balayage coupé : presque tout manque */
            }
            i += 2 + (((size_t)b[i + 2] << 8) | b[i + 3]);
        }
    }
    if (attendu <= 0 || (long)n >= attendu) return 1000;
    return (long)((double)n * 1000.0 / (double)attendu);
}

/* Le fichier reçu (dans gR) va sur le bureau ; gR est libérée ici */
static void enregistrer(void)
{
    static unsigned char icone[CV_ICONE_MAX];
    long ni = 0;
    Img *im = &gI[gT];
    const unsigned char *buf = (const unsigned char *)gR.corps;
    size_t n = gR.corps_n;
    int type = cv_detect(buf, n), r = CV_ERREUR, converti = 0;
    long w = gRenduW ? gRenduW : im->w, h = gRenduW ? gRenduH : im->h;
    const char *ext = NULL, *tmac = NULL;
    cv_image img;
    FSSpec fs;
    char m[300], t[40];
    int incomplet = gR.incomplet, coupee = gR.incomplet;   /* 1.0d21 : liaison coupée avant la longueur annoncée */
    long attendu = gR.attendu, rouge = -1;
    unsigned char note[CV_NOTE_MAX];
    size_t nn = 0;

    memset(&img, 0, sizeof img);
    if (incomplet && (type == CV_WEBP || type == CV_NONE || n < 64)) {   /* rien d'utilisable */
        journal_n("Images : image incomplete, octets recus", (long)n);
        req_liberer(&gR);
        etat(L("Image incomplète (liaison coupée) : rien n'est enregistré. Réessayez.",
               "Incomplete image (connection cut): nothing saved. Try again."));
        return;
    }
    if (type == CV_WEBP) {                       /* comme Convertir WebP : JPG 99 ou PNG */
        cv_infos inf;
        unsigned long besoin;
        if (cv_webp_infos(buf, n, &inf)) { req_liberer(&gR); etat(L("WebP illisible.", "Unreadable WebP.")); return; }
        besoin = cv_besoin_decodage(&inf, n);
        if (besoin - n / 1024 > cv_mem_libre_ko()) { req_liberer(&gR); memoire_manque(besoin); return; }
        r = cv_decode(buf, n, CV_WEBP, &img);
        req_liberer(&gR);                        /* le WebP reçu n'est plus utile */
        if (r == CV_MEMOIRE) { memoire_manque(besoin); return; }
        if (r) { etat(L("WebP illisible.", "Unreadable WebP.")); return; }
        w = img.w; h = img.h;
        converti = img.alpha || cv_jpeg_faux ? 2 : 1;    /* PNG si l'encodeur JPEG est faux ici */
        ext = converti == 2 ? "png" : "jpg";
        tmac = converti == 2 ? "PNGf" : "JPEG";
    } else if (type == CV_EPS || !cv_format_accepte(type, &ext, &tmac)) {
        req_liberer(&gR);
        etat(L("Format d'image non pris en charge.", "Image format not supported."));
        return;
    } else if (incomplet || !cv_complet(buf, n, type)) {
        /* 1.0d21 : JPEG sans sa fin, PNG sans IEND, GIF coupé : enregistré
         * quand même, et dit (1.0d20 : refusé) ; icône rouge en bas ; JPEG
         * refermé par une note et sa marque de fin (cv_note_incomplet) */
        incomplet = 1;
        rouge = rouge_millieme(buf, n, type, attendu);
        if (type == CV_JPEG && !(n >= 2 && buf[n - 2] == 0xFF && buf[n - 1] == 0xD9))
            nn = cv_note_incomplet((unsigned long)n, attendu > 0 ? (unsigned long)attendu : 0, note);
        journal_n("Images : image incomplete, octets recus", (long)n);
        if (attendu > 0) journal_n("  octets annonces", attendu);
    }
    if (nom_libre(im->titre, ext, &fs)) {
        req_liberer(&gR); cv_free(&img);
        etat(L("Bureau introuvable ou nom impossible.", "Desktop not found, or no usable name."));
        return;
    }
    if (type != CV_TIFF) ni = icone_pour(im, converti ? &img : NULL, icone, rouge, w, h);
    if (converti) {
        unsigned long t0 = TickCount();
        r = ecrire(&fs, ostype(tmac), &img, converti == 2, NULL, 0, NULL, 0);
        journal_n("Images : WebP converti, ms", (long)((TickCount() - t0) * 1000 / 60));
        if (r == CV_MEMOIRE) memoire_manque(cv_besoin_encodage(img.w, img.h, converti == 2));
        cv_free(&img);
    } else {
        r = ecrire(&fs, ostype(tmac), NULL, 0, buf, n, note, nn);
        req_liberer(&gR);
    }
    if (r) {
        if (r != CV_MEMOIRE)
            etat(r == dskFulErr ? L("Disque plein : rien n'a été enregistré.", "Disk full: nothing was saved.")
                                : L("Écriture sur le bureau impossible.", "Could not write to the desktop."));
        return;
    }
    if (ni) journal(cv_icone_poser(&fs, icone, ni) ? "Images : icône impossible." : "Images : icône posée.");
    {   /* « Sur le bureau : Crew-12 patch.png (2000 x 2000, PNG rendu par Commons) — CC BY-SA 4.0, NASA » */
        char nom[100];
        mr_vers_utf8(fs.name + 1, fs.name[0], nom, sizeof nom);
        strcpy(m, L("Sur le bureau : ", "On the desktop: "));
        strcat(m, nom);
        strcat(m, " (");
        if (w && h) { dimensions(t, w, h); strcat(m, t); strcat(m, ", "); }
        if (converti == 1) strcat(m, L("WebP converti en JPG", "WebP converted to JPG"));
        else if (converti == 2) strcat(m, L("WebP converti en PNG", "WebP converted to PNG"));
        else if (gReduite && im->w > 0) {        /* 1.0d22 */
            strcat(m, L("réduite par Commons ; originale ", "reduced by Commons; original "));
            dimensions(t, im->w, im->h); strcat(m, t);
        }
        else if (gRenduW) strcat(m, L("PNG rendu par Commons", "PNG rendered by Commons"));
        else strcat(m, "original");
        strcat(m, ")");
        if (im->licence) { strcat(m, " \xE2\x80\x94 "); strncat(m, im->licence, 60); }
        if (im->auteur) { strcat(m, ", "); strncat(m, im->auteur, 60); }
        if (incomplet) {                         /* 1.0d21 : dit, et redit par une alerte */
            char l1[200], l2[400];
            strcpy(m, L("INCOMPLÈTE, sur le bureau : ", "INCOMPLETE, on the desktop: "));
            strcat(m, nom);
            strcpy(l1, L("Image incomplète enregistrée sur le bureau : ", "Incomplete image saved on the desktop: "));
            strcat(l1, nom);
            strcpy(l2, L("Reçu ", "Received "));
            poids(t, (unsigned long)n); strcat(l2, t);
            if (attendu > 0) { strcat(l2, L(" sur ", " of ")); poids(t, (unsigned long)attendu); strcat(l2, t); }
            strcat(l2, coupee ? L(" : liaison coupée. ", ": connection cut. ")
                              : L(" : fichier coupé (sur le serveur ?). ", ": file cut short (on the server?). "));
            strcat(l2, rouge < 1000 ? L("Le bas de l'image manque (en rouge sur son icône). ",
                                        "The bottom of the picture is missing (red on its icon). ")
                     : attendu > 0 ? L("L'image est là, mais moins nette (JPEG progressif). ",
                                       "The picture is there, but less sharp (progressive JPEG). ")
                     : L("La fin manque, on ne sait pas combien. ", "The end is missing, how much is unknown. "));
            strcat(l2, L("Téléchargez-la de nouveau.", "Download it again."));
            etat(m);
            if (gRap.alerte) gRap.alerte(l1, l2);
        } else etat(m);
    }
    journal(incomplet ? "Images : image INCOMPLETE enregistree sur le bureau." : "Images : image enregistrée sur le bureau.");
}

static void fin_original(EtatReq e)
{
    if ((e == REQ_FINIE || (e == REQ_ERREUR && gR.incomplet)) && gR.statut == 200 && gT >= 0 && gT < gN)
        enregistrer();                           /* 1.0d21 : reçue en partie : enregistrée, et dit */
    else {
        char m[160];
        if (e == REQ_FINIE) {
            strcpy(m, gReduite ? L("Version réduite refusée par Commons : HTTP ", "Reduced version refused by Commons: HTTP ")
                               : L("Téléchargement refusé : HTTP ", "Download refused: HTTP "));
            nombre(m + strlen(m), (unsigned long)gR.statut);
            strcat(m, gReduite ? L(". Taille « Max » : l'original.", ". Size \"Max\": the original.") : ".");
        } else mr_vers_utf8(gR.erreur, strlen((const char *)gR.erreur), m, sizeof m);
        etat(m);
    }
    req_liberer(&gR);
    gT = -1;
    gRenduW = gRenduH = 0;
    gReduite = 0;
    reprendre_vignettes();
}

/* --- Boucle -------------------------------------------------------------- */

static void avancement(void)
{
    unsigned long s = TickCount() / 60;
    char m[120], t[24];
    if (gEtape != E_ORIGINAL || s == gDernier || gT < 0) return;
    gDernier = s;
    strcpy(m, L("Téléchargement : ", "Downloading: "));
    poids(t, (unsigned long)gR.recu_n); strcat(m, t);
    if (gI[gT].octets > 0 && !gRenduW) {
        strcat(m, L(" sur ", " of "));
        poids(t, (unsigned long)gI[gT].octets); strcat(m, t);
    }
    strcat(m, L("… (Cmd-point : annuler)", "… (Cmd-period: cancel)"));
    etat(m);
}

void img_tache(void)
{
    EtatReq e;
    if (gEtape == E_LIBRE) return;
    if (gR.etat == REQ_LIBRE) {                  /* entre deux demandes */
        if (gEtape == E_VIGNETTE && TickCount() >= gPause) vignette_suivante();
        else if (gEtape != E_VIGNETTE) gEtape = E_LIBRE;
        return;
    }
    e = req_pomper(&gR);
    if (e == REQ_EN_COURS) { avancement(); return; }
    switch (gEtape) {
    case E_RECHERCHE: fin_recherche(e); break;
    case E_VIGNETTE:  fin_vignette(e); break;
    case E_RENDU:     fin_rendu(e); break;
    case E_ORIGINAL:  fin_original(e); break;
    case E_SONDE:     fin_sonde(e); break;
    }
}

Boolean img_occupe(void) { return gEtape != E_LIBRE; }
Boolean img_actif(void) { return gR.etat == REQ_EN_COURS && gR.actif; }

void img_annuler(void)
{
    int etape = gEtape;
    req_liberer(&gR);
    if (etape == E_ORIGINAL || etape == E_RENDU) {
        gT = -1;
        gRenduW = gRenduH = 0;
        gReduite = 0;
        etat(L("Téléchargement annulé.", "Download cancelled."));
        reprendre_vignettes();
    } else if (etape != E_LIBRE) {
        gEtape = E_LIBRE;
        etat(L("Arrêté. Chercher relance la page.", "Stopped. Search loads the page again."));
        boutons_maj();
        invalider_tout();
    }
}

/* --- Clics --------------------------------------------------------------- */

static void selectionner(int k)
{
    Img *im;
    char m[300], t[40];
    if (k != gSel) {
        invalider(gSel);
        gSel = k;
        invalider(k);
        boutons_maj();
    }
    gAnnonce = false;                            /* la suite des vignettes n'écrase pas ce texte */
    im = &gI[k];
    strcpy(m, im->titre);
    if (strlen(m) > 70) { char *f = m + 67; while (f > m && ((unsigned char)*f & 0xC0) == 0x80) f--; strcpy(f, "\xE2\x80\xA6"); }
    strcat(m, " \xE2\x80\x94 ");
    if (im->w > 0) { dimensions(t, im->w, im->h); strcat(m, t); strcat(m, ", "); }
    strcat(m, format_court(im->mime));
    if (im->octets > 0) { strcat(m, ", "); poids(t, (unsigned long)im->octets); strcat(m, t); }
    if (im->licence) { strcat(m, " \xE2\x80\x94 "); strncat(m, im->licence, 60); }
    if (im->auteur) { strcat(m, ", "); strncat(m, im->auteur, 60); }
    etat(m);
}

Boolean img_clic_grille(Point pt, const EventRecord *ev)
{
    Rect cel, boite;
    int k;
    if (!PtInRect(pt, &gZone)) return false;
    for (k = 0; k < gN; k++) {
        cellule(k, &cel, &boite);
        if (PtInRect(pt, &cel)) break;
    }
    if (k >= gN) return true;
    if (k == gClicK && ev->when - gClicT <= (unsigned long)GetDblTime()) {
        gClicK = -1;
        selectionner(k);
        telecharger();
        return true;
    }
    gClicK = k;
    gClicT = ev->when;
    selectionner(k);
    return true;
}

Boolean img_bouton(ControlHandle c)
{
    if (c == gBtnChercher) { img_lancer(); return true; }
    if (c == gBtnPrec || c == gBtnSuiv) {
        if ((gMode == M_COMMONS && !gCherche) || telechargement()) return true;
        if (c == gBtnPrec && gPage > 0) gPage--;
        else if (c == gBtnSuiv && gSuite) gPage++;
        else return true;
        chercher_page();                         /* vignettes de l'ancienne page rendues d'abord */
        return true;
    }
    if (c == gBtnTelech) {
        if (telechargement()) img_annuler(); else telecharger();
        return true;
    }
    if (c == gPopTaille) {                       /* 1.0d22 : vaut pour les téléchargements suivants */
        gTaille = GetControlValue(c);
        if (gTaille < IMG_MAX || gTaille > IMG_MOYENNE) gTaille = IMG_MAX;
        if (gRap.taille) gRap.taille(gTaille);
        return true;
    }
    return false;
}

void img_fin(void)
{
    req_liberer(&gR);
    vider_page();
    liste_liberer();
    free(gCherche);
    gCherche = NULL;
    gEtape = E_LIBRE;
}
