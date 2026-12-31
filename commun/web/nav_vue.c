/* nav_vue.c - voir nav_vue.h
 *
 * Vitesse : rien n'est dessiné hors de l'écran, et faire défiler ne redessine
 * que la bande découverte (ScrollRect déplace le reste). Chaque bande est
 * d'abord peinte hors écran, puis copiée d'un coup : pas de clignotement.
 *
 * Boutons, cases et listes sont de vrais contrôles du système (donc au look
 * du thème), créés quand ils arrivent à l'écran et rendus quand ils en
 * sortent. Le champ de texte où l'on écrit est un TextEdit ; les autres
 * champs ne sont que dessinés. */
#include <Appearance.h>
#include <ControlDefinitions.h>
#include <Fonts.h>
#include <Gestalt.h>
#include <LowMem.h>
#include <MacMemory.h>
#include <Menus.h>
#include <QDOffscreen.h>
#include <Resources.h>
#include <Scrap.h>
#include <Sound.h>
#include <TextEdit.h>
#include <ToolUtils.h>
#include <string.h>
#include <stdlib.h>
#include "nav_vue.h"
#include "glisser.h"
#include "menu_texte.h"
#include "cv_core.h"
#include "../../plume/src/texte.h"

#define MARGE 8                          /* blanc à gauche et à droite du texte */
#define HAUT 6                           /* blanc en haut de page */
#define BAS 30                           /* et en bas */
#define BANDE 96                         /* hauteur peinte d'un coup hors écran */
#define VUES_MAX (20L * 1024 * 1024)     /* images prêtes à l'écran, toutes ensemble */

#define P(s) ((ConstStr255Param)(s))

Boolean g_appearance = false;

static WindowPtr gF;
static NavPage *gP;
static NavPolices gPol;
static Rect gR;                          /* zone de la page, sans l'ascenseur */
static ControlHandle gAsc;
static Boolean gLive;                    /* l'ascenseur suit la souris (Appearance) */
static long gUnite = 1;                  /* pixels par cran d'ascenseur (valeurs sur 16 bits) */
static GWorldPtr gBande;
static Boolean gActif = true;
static ControlActionUPP gAction;
static long gVues;                       /* octets des images prêtes */
static const RGBColor NOIR = {0,0,0}, BLANC = {0xFFFF,0xFFFF,0xFFFF}, GRIS = {0x8888,0x8888,0x8888}, CLAIR = {0xCCCC,0xCCCC,0xCCCC};

/* sélection dans la page : décalages dans doc.t, gSelA <= gSelB */
static long gSelA, gSelB;

/* contrôles visibles */
#define CTL 96
static struct { long ch; ControlHandle c; int liste, fond; } gC[CTL];      /* liste : numéro dans gPop, -1 : autre contrôle */
static int gNC;
/* Listes déroulantes : cachées puis resservies, jamais détruites (à qui
 * appartient le menu d'une liste détruite dépend de la version du système). */
static struct { ControlHandle c; MenuHandle m; Boolean pris; } gPop[CTL];
static int gNPop;

/* champ où l'on écrit */
static long gChamp = -1;
static TEHandle gTE;
static unsigned char gSecret[256]; static short gSecretN;
static Annul gAnnul;

static void pstr(const char *u8, unsigned char *p) { p[0] = (unsigned char)nav_mr(u8, strlen(u8) > 240 ? 240 : strlen(u8), p + 1, 250); }
static short hauteur(void) { return (short)(gR.bottom - gR.top); }
short vue_hauteur(void) { return hauteur(); }
static long defil_max(void) { long m = gP->mise.haut + HAUT + BAS - hauteur(); return m > 0 ? m : 0; }
static short ecran_y(long y) { return (short)(gR.top + HAUT + (y - gP->defil)); }

static void teinte(int k, unsigned long defaut, RGBColor *c)          /* couleur numéro k de la page */
{
    const unsigned long v = k ? gP->doc.coul[k] : defaut;
    c->red = (unsigned short)((v >> 16 & 255) * 257); c->green = (unsigned short)((v >> 8 & 255) * 257); c->blue = (unsigned short)((v & 255) * 257);
}

static void port_page(void)
{
    SetPort((GrafPtr)gF);
    PenNormal();
    BackPat(&qd.white);
    RGBForeColor(&NOIR); RGBBackColor(&BLANC);
}
static void clip_page(void) { ClipRect(&gR); }
static void clip_tout(void) { Rect r; SetRect(&r, -32000, -32000, 32000, 32000); ClipRect(&r); }
static void clip_rien(void) { Rect r; SetRect(&r, 0, 0, 0, 0); ClipRect(&r); }

/* --- Polices : mesurées une fois par corps ------------------------------------------ */

static void poser_police(int k)
{
    int mono, corps, gras, ital;
    if (k == POL_SYSTEME) { TextFont(0); TextSize(12); TextFace(0); return; }
    nav_police_details(k, gPol.taille, &mono, &corps, &gras, &ital);
    TextFont(mono ? kFontIDMonaco : kFontIDGeneva);
    TextSize((short)corps);
    TextFace((Style)((gras ? bold : 0) | (ital ? italic : 0)));
}

static void mesurer(short taille)
{
    unsigned char t[256];
    short x[257];
    int k, i;
    FontInfo f;
    port_page();
    SetFractEnable(false);                          /* largeurs entières : celles que DrawText emploiera */
    gPol.taille = taille;
    for (i = 0; i < 256; i++) t[i] = (unsigned char)i;
    for (k = 0; k < NAV_POLICES; k++) {
        poser_police(k);
        GetFontInfo(&f);
        gPol.p[k].asc = f.ascent; gPol.p[k].desc = f.descent; gPol.p[k].inter = (short)(f.leading > 0 ? f.leading : 1);
        MeasureText(256, t, x);
        for (i = 0; i < 256; i++) { short l = (short)(x[i + 1] - x[i]); gPol.p[k].l[i] = (unsigned char)(l < 0 ? 0 : l > 255 ? 255 : l); }
    }
    poser_police(0);
}

/* --- Images ------------------------------------------------------------------------------ */

void nav_pix_rendre(NavPix *x)
{
    if (x->vue) { gVues -= (long)x->vl * x->vh * 4; DisposeGWorld((GWorldPtr)x->vue); x->vue = NULL; }
}

/* Réduit src (RVB ou RVBA) à l x h par moyenne des pixels couverts, sur le fond
 * de la page (0xRRVVBB), dans des pixels 32 bits : net et sans crénelage, en entiers. */
static void reduire(const cv_image *s, unsigned char *d, long rb, int l, int h, unsigned long fond)
{
    unsigned long *acc = (unsigned long *)malloc((size_t)l * 3 * sizeof *acc);
    unsigned short *x0 = (unsigned short *)malloc((size_t)(l + 1) * sizeof *x0);
    int x, y, c = s->comp;
    const unsigned fr = (unsigned)(fond >> 16 & 255), fv = (unsigned)(fond >> 8 & 255), fb = (unsigned)(fond & 255);
    if (acc && x0) {
        for (x = 0; x <= l; x++) x0[x] = (unsigned short)((long)x * s->w / l);
        for (y = 0; y < h; y++, d += rb) {
            long ya = (long)y * s->h / h, yb = (long)(y + 1) * s->h / h, j;
            if (yb <= ya) yb = ya + 1;
            memset(acc, 0, (size_t)l * 3 * sizeof *acc);
            for (j = ya; j < yb; j++) {
                const unsigned char *p = s->px + j * s->w * c;
                unsigned long *a = acc;
                for (x = 0; x < l; x++, a += 3) {
                    int i = x0[x], f = x0[x + 1] > i ? x0[x + 1] : i + 1;
                    const unsigned char *q = p + (long)i * c;
                    for (; i < f; i++, q += c) {
                        if (c == 4 && q[3] != 255) {
                            unsigned t = q[3], b = 255 - t;
                            a[0] += (q[0] * t + fr * b) / 255; a[1] += (q[1] * t + fv * b) / 255; a[2] += (q[2] * t + fb * b) / 255;
                        } else { a[0] += q[0]; a[1] += q[1]; a[2] += q[2]; }
                    }
                }
            }
            for (x = 0; x < l; x++) {
                unsigned long n = (unsigned long)(x0[x + 1] > x0[x] ? x0[x + 1] - x0[x] : 1) * (unsigned long)(yb - ya);
                unsigned char *o = d + 4L * x;
                o[0] = 0;
                o[1] = (unsigned char)((acc[3 * x] + n / 2) / n); o[2] = (unsigned char)((acc[3 * x + 1] + n / 2) / n); o[3] = (unsigned char)((acc[3 * x + 2] + n / 2) / n);
            }
        }
    }
    free(acc); free(x0);
}

/* Fait la place : les vues montrées il y a le plus longtemps sont rendues (elles se referont) */
static void alleger(long besoin)
{
    while (gVues + besoin > VUES_MAX) {
        long k, v = -1;
        for (k = 0; k < gP->doc.ni; k++) if (gP->pix[k].vue && (v < 0 || gP->pix[k].age < gP->pix[v].age)) v = k;
        if (v < 0) break;
        nav_pix_rendre(&gP->pix[v]);
    }
}

/* Décode l'image i et la réduit à l x h. Le fichier d'origine reste intact. */
static Boolean preparer(long i, short l, short h, int fond)
{
    NavPix *x = &gP->pix[i];
    cv_image im;
    GWorldPtr g = NULL;
    Rect r;
    long manque;
    int e;
    if (!x->b || l < 1 || h < 1) return false;
    if (x->type == CV_JPEG && gP->doc.img[i].nw / 8 >= l) e = cv_decode_icone(x->b, x->n, x->type, &im, &manque);  /* immense : lue au 1/8 */
    else e = cv_decode(x->b, x->n, x->type, &im);
    if (e == CV_ERREUR) e = cv_decode_tronque(x->b, x->n, x->type, &im, &manque);                                 /* coupée : ce qu'il y a */
    if (e) { gP->doc.img[i].etat = IE_ECHEC; return false; }
    alleger((long)l * h * 4);
    SetRect(&r, 0, 0, l, h);
    if (NewGWorld(&g, 32, &r, NULL, NULL, useTempMem) != noErr || !g) { g = NULL; if (NewGWorld(&g, 32, &r, NULL, NULL, 0) != noErr) g = NULL; }
    if (!g) { cv_free(&im); gP->doc.img[i].etat = IE_ECHEC; return false; }
    {
        PixMapHandle pm = GetGWorldPixMap(g);
        LockPixels(pm);
        reduire(&im, (unsigned char *)GetPixBaseAddr(pm), (long)((**pm).rowBytes & 0x3FFF), l, h, fond ? gP->doc.coul[fond] : 0xFFFFFFUL);
        UnlockPixels(pm);
    }
    cv_free(&im);
    nav_pix_rendre(x);                                      /* l'ancienne taille servait encore */
    x->vue = g; x->vl = l; x->vh = h; x->age = TickCount();
    gVues += (long)l * h * 4;
    return true;
}

static void dessiner_image(const NavSeg *s, const Rect *r)
{
    NavPix *x = gP->pix ? &gP->pix[s->a] : NULL;
    const NavImg *im = &gP->doc.img[s->a];
    if (!x || r->right <= r->left) return;
    if (x->vue) {                                           /* d'une autre taille : étirée en attendant la bonne */
        PixMapHandle pm = GetGWorldPixMap((GWorldPtr)x->vue);
        Rect o;
        GrafPtr p;
        GetPort(&p);
        SetRect(&o, 0, 0, x->vl, x->vh);
        RGBForeColor(&NOIR); RGBBackColor(&BLANC);
        LockPixels(pm);
        CopyBits((BitMap *)*pm, &p->portBits, &o, r, srcCopy, NULL);
        UnlockPixels(pm);
        x->age = TickCount();
        return;
    }
    /* pas encore là : un cadre léger à la bonne place, avec son texte */
    RGBForeColor(&CLAIR); FrameRect(r);
    if (im->alt && r->bottom - r->top > 16 && r->right - r->left > 40) {
        unsigned char t[256];
        Rect q = *r;
        pstr(gP->doc.pool + im->alt, t);
        InsetRect(&q, 4, 3);
        RGBForeColor(&GRIS);
        TextFont(kFontIDGeneva); TextSize(9); TextFace(0);
        if (q.bottom - q.top > 60) q.bottom = (short)(q.top + 60);
        TETextBox(t + 1, t[0], &q, teFlushLeft);
    }
    RGBForeColor(&NOIR);
}

/* --- Champs de texte dessinés ------------------------------------------------------------------ */

static void cadre_champ(const Rect *r)
{
    Rect q = *r;
    RGBForeColor(&BLANC); PaintRect(&q); RGBForeColor(&NOIR);
    if (g_appearance) { InsetRect(&q, 2, 2); DrawThemeEditTextFrame(&q, kThemeStateActive); }
    else FrameRect(&q);
    RGBForeColor(&NOIR); RGBBackColor(&BLANC);
}

static void rect_texte(const NavChamp *c, const Rect *r, Rect *t)
{
    *t = *r;
    if (c->genre == CH_ZONE) InsetRect(t, 4, 4);
    else { short h = (short)(gPol.p[0].asc + gPol.p[0].desc); InsetRect(t, 5, 0); t->top = (short)(r->top + (r->bottom - r->top - h) / 2); t->bottom = (short)(t->top + h); }
}

static void dessiner_champ(long i, const Rect *r)
{
    const NavChamp *c = &gP->doc.ch[i];
    const char *u = c->valeur > 0 ? gP->doc.pool + c->valeur : "";
    Rect t;
    cadre_champ(r);
    if (i == gChamp) return;                            /* TextEdit dessinera le reste */
    rect_texte(c, r, &t);
    poser_police(0);
    if (!*u && c->indice > 0) { u = gP->doc.pool + c->indice; RGBForeColor(&GRIS); }
    if (*u) {
        size_t n = strlen(u);
        unsigned char *m;
        if (n > 8000) n = 8000;
        m = (unsigned char *)malloc(n + 8);
        if (m) {
            n = nav_mr(u, n, m, n + 8);
            if (c->genre == CH_SECRET && c->valeur > 0) memset(m, 0xA5, n);
            if (c->genre == CH_ZONE) { size_t k; for (k = 0; k < n; k++) if (m[k] == '\n') m[k] = '\r'; TETextBox(m, (long)n, &t, teFlushLeft); }
            else {
                long l = nav_largeur(&gPol.p[0], m, (long)n);
                while (n && l > t.right - t.left) l -= gPol.p[0].l[m[--n]];
                MoveTo(t.left, (short)(t.top + gPol.p[0].asc));
                DrawText(m, 0, (short)n);
            }
            free(m);
        }
    }
    RGBForeColor(&NOIR);
}

/* --- Dessin d'une tranche de page ------------------------------------------------------------------ */

/* Dans le port courant : page de y0 à y1, décalée de dx, dy */
static void dessiner_tranche(long y0, long y1, short dx, long dy)
{
    const NavMise *m = &gP->mise;
    const NavDoc *d = &gP->doc;
    long a, b, k;
    int pol = -1;
    long encre = 0;                                         /* couleur posée dans le port, 0xRRVVBB */
    nav_mise_entre(m, y0, y1, &a, &b);
    for (k = a; k < b; k++) if (m->s[k].genre == SG_FOND && m->s[k].y < y1 && m->s[k].y + m->s[k].a > y0) {      /* les fonds d'abord : une image flottante passe dessus */
        const NavSeg *s = &m->s[k];
        const long h0 = s->y > y0 ? s->y : y0, h1 = s->y + s->a < y1 ? s->y + s->a : y1;
        Rect r; RGBColor c;
        teinte(s->fond, 0xFFFFFFUL, &c);
        SetRect(&r, (short)(s->x + dx), (short)(h0 + dy), (short)(s->x + s->l + dx), (short)(h1 + dy));
        RGBForeColor(&c); PaintRect(&r);
        encre = -1;
    }
    if (encre) { RGBForeColor(&NOIR); encre = 0; }
    for (k = a; k < b; k++) {
        const NavSeg *s = &m->s[k];
        short x, y;
        Rect r;
        if (s->genre == SG_FOND || s->y >= y1 || s->y + s->h < y0) continue;
        x = (short)(s->x + dx); y = (short)(s->y + dy);
        SetRect(&r, x, y, (short)(x + s->l), (short)(y + s->h));
        switch (s->genre) {
        case SG_TEXTE:
            if (!s->n) break;
            if (s->police != pol || (s->style & S_SOUL) || s->lien) {
                int mono, corps, gras, ital;
                nav_police_details(s->police, gPol.taille, &mono, &corps, &gras, &ital);
                TextFont(mono ? kFontIDMonaco : kFontIDGeneva); TextSize((short)corps);
                TextFace((Style)((gras ? bold : 0) | (ital ? italic : 0) | (s->lien || (s->style & S_SOUL) ? underline : 0)));
                pol = s->lien || (s->style & S_SOUL) ? -1 : s->police;
            }
            { const long v = s->coul ? (long)d->coul[s->coul] : s->lien ? 0x0000CCL : 0; if (v != encre) { RGBColor c; teinte(s->coul, (unsigned long)v, &c); RGBForeColor(&c); encre = v; } }
            if (s->extra && s->reste) SpaceExtra(FixRatio(s->extra, s->reste));
            MoveTo(x, (short)(y + s->base));
            DrawText(d->t + s->a, 0, (short)s->n);
            if (s->extra && s->reste) SpaceExtra(0);
            if (s->style & S_BARRE) { MoveTo(x, (short)(y + s->base - 4)); Line((short)(s->l - 1), 0); }
            break;
        case SG_IMAGE: if (s->l) { dessiner_image(s, &r); pol = -1; encre = 0; RGBForeColor(&NOIR); } break;
        case SG_CHAMP: {
            int g = d->ch[s->a].genre;
            if (g == CH_TEXTE || g == CH_SECRET || g == CH_ZONE) { dessiner_champ(s->a, &r); pol = -1; encre = 0; RGBForeColor(&NOIR); }
            break;
        }
        case SG_PUCE: poser_police(0); pol = 0; { RGBColor c; teinte(s->coul, 0, &c); RGBForeColor(&c); encre = -1; } MoveTo(x, (short)(y + s->base)); DrawChar(0xA5); break;
        case SG_NUMERO: {
            unsigned char t[256];
            poser_police(0); pol = 0;
            { RGBColor c; teinte(s->coul, 0, &c); RGBForeColor(&c); encre = -1; }
            NumToString(s->a, t); t[++t[0]] = '.';
            MoveTo(x, (short)(y + s->base)); DrawString(t);
            break;
        }
        case SG_TRAIT: RGBForeColor(&GRIS); MoveTo(x, y); Line((short)(s->l - 1), 0); RGBForeColor(&NOIR); encre = 0; break;
        case SG_FILET: RGBForeColor(&CLAIR); MoveTo(x, y); Line((short)(s->l - 1), 0); RGBForeColor(&NOIR); encre = 0; break;
        case SG_CITATION: RGBForeColor(&CLAIR); PaintRect(&r); RGBForeColor(&NOIR); encre = 0; break;
        }
    }
    if (encre) RGBForeColor(&NOIR);
    if (gSelB > gSelA)                                      /* sélection, dans la couleur du système */
        for (k = a; k < b; k++) {
            const NavSeg *s = &m->s[k];
            long i, j;
            Rect r;
            if (s->genre != SG_TEXTE || s->a >= gSelB || s->a + s->n <= gSelA || s->y >= y1 || s->y + s->h < y0) continue;
            i = gSelA > s->a ? gSelA - s->a : 0; j = gSelB < s->a + s->n ? gSelB - s->a : s->n;
            SetRect(&r, (short)(s->x + dx + nav_mise_x(s, d, &gPol, i)), (short)(s->y + dy), (short)(s->x + dx + nav_mise_x(s, d, &gPol, j)), (short)(s->y + dy + s->h));
            { RGBColor c; teinte(s->fond ? s->fond : d->fond, 0xFFFFFFUL, &c); RGBBackColor(&c); }      /* la surbrillance remplace la couleur du fond */
            LMSetHiliteMode((UInt8)(LMGetHiliteMode() & 0x7F));
            InvertRect(&r);
            RGBBackColor(&BLANC);
        }
}

static void rect_seg(const NavSeg *s, Rect *r)
{
    short x = (short)(gR.left + MARGE + s->x), y = ecran_y(s->y);
    SetRect(r, x, y, (short)(x + s->l), (short)(y + s->h));
}

static long seg_champ(long ch)
{
    long k;
    for (k = 0; k < gP->mise.ns; k++) if (gP->mise.s[k].genre == SG_CHAMP && gP->mise.s[k].a == ch) return k;
    return -1;
}

/* Peint les lignes h0 à h1 de la fenêtre (coordonnées locales), sans toucher aux contrôles */
static void peindre(short h0, short h1)
{
    CGrafPtr port; GDHandle gd;
    RgnHandle clip, tmp;
    short h, i;
    Rect r;
    RGBColor page;
    if (h0 < gR.top) h0 = gR.top;
    if (h1 > gR.bottom) h1 = gR.bottom;
    if (h1 <= h0 || !gP) return;
    port_page();
    teinte(gP->doc.fond, 0xFFFFFFUL, &page);
    clip = NewRgn(); tmp = NewRgn();
    r = gR; r.top = h0; r.bottom = h1;
    RectRgn(clip, &r);
    for (i = 0; i < gNC; i++) { r = (**gC[i].c).contrlRect; RectRgn(tmp, &r); DiffRgn(clip, tmp, clip); }
    if (gTE) { r = (**gTE).viewRect; RectRgn(tmp, &r); DiffRgn(clip, tmp, clip); }
    for (h = h0; h < h1; h = (short)(h + BANDE)) {
        short b = (short)(h + BANDE > h1 ? h1 : h + BANDE);
        long y0 = gP->defil + (h - gR.top) - HAUT;
        Rect d;
        SetRect(&d, gR.left, h, gR.right, b);
        if (gBande && LockPixels(GetGWorldPixMap(gBande))) {
            Rect o;
            SetRect(&o, 0, 0, (short)(gR.right - gR.left), (short)(b - h));
            GetGWorld(&port, &gd);
            SetGWorld(gBande, NULL);
            PenNormal(); RGBForeColor(&NOIR); RGBBackColor(&page); BackPat(&qd.white); TextMode(srcOr);
            ClipRect(&o); EraseRect(&o); RGBBackColor(&BLANC);
            dessiner_tranche(y0, y0 + (b - h), MARGE, -y0);
            SetGWorld(port, gd);
            port_page();
            SetClip(clip);
            CopyBits((BitMap *)*GetGWorldPixMap(gBande), &((GrafPtr)gF)->portBits, &o, &d, srcCopy, NULL);
            UnlockPixels(GetGWorldPixMap(gBande));
        } else {                                            /* pas de mémoire pour la bande : dessin direct */
            RectRgn(tmp, &d); SectRgn(clip, tmp, tmp);
            SetClip(tmp);
            RGBBackColor(&page); EraseRect(&d); RGBBackColor(&BLANC);
            TextMode(srcOr);
            dessiner_tranche(y0, y0 + (b - h), (short)(gR.left + MARGE), gR.top + HAUT - gP->defil);
        }
    }
    clip_page();
    r = gR; r.top = h0; r.bottom = h1;
    for (i = 0; i < gNC; i++) { Rect q = (**gC[i].c).contrlRect; if (SectRect(&q, &r, &q)) {
        if (gC[i].fond) { RGBColor c; teinte(gC[i].fond, 0xFFFFFFUL, &c); RGBBackColor(&c); q = (**gC[i].c).contrlRect; EraseRect(&q); }      /* les coins d'un bouton */
        Draw1Control(gC[i].c);
        if (gC[i].fond) RGBBackColor(&BLANC);
    } }
    port_page(); clip_page();
    if (gTE) { Rect q = (**gTE).viewRect; if (SectRect(&q, &r, &q)) TEUpdate(&q, gTE); }
    clip_tout();
    DisposeRgn(clip); DisposeRgn(tmp);
}

/* --- Contrôles du système : seulement ceux qu'on voit ------------------------------------------------- */

static void oter_controle(int i)
{
    port_page(); clip_rien();
    if (gC[i].liste >= 0) { HideControl(gC[i].c); gPop[gC[i].liste].pris = false; }
    else DisposeControl(gC[i].c);
    clip_tout();
    gC[i] = gC[--gNC];
}
static void oter_controles(void) { while (gNC) oter_controle(gNC - 1); }

/* Une liste déroulante avec les choix du champ c */
static int liste(const NavChamp *c, const Rect *r)
{
    const char *p = gP->doc.pool + c->options;
    unsigned char t[256];
    int i, lmax;
    short k;
    MenuHandle m;
    for (i = 0; i < gNPop && gPop[i].pris; i++) ;
    if (i == CTL) return -1;
    m = i < gNPop ? gPop[i].m : NewMenu((short)(1000 + i), P("\pX"));
    if (!m) return -1;
    for (k = CountMenuItems(m); k > 0; k--) DeleteMenuItem(m, k);
    /* un menu tient dans 32 Ko : 750 chapitres, donc des noms plus courts */
    lmax = 30000 / (c->nopt + 1) - 6; if (lmax > 60) lmax = 60; if (lmax < 6) lmax = 6;
    for (k = 0; k < c->nopt; k++) {
        pstr(p, t); if (t[0] > lmax) t[0] = (unsigned char)lmax;
        if (!t[0]) { t[0] = 1; t[1] = ' '; }
        AppendMenu(m, P("\pX")); SetMenuItemText(m, (short)(k + 1), t);       /* texte posé ensuite : ni « ; » ni « ( » interprétés */
        p += strlen(p) + 1; p += strlen(p) + 1;
    }
    GetMenuItemText(m, (short)(c->choix + 1), t);
    if (i == gNPop) {
        ControlHandle h;
        if (g_appearance) { InsertMenu(m, -1); h = NewControl(gF, r, P("\p"), true, popupTitleLeftJust, (short)(1000 + i), 0, kControlPopupButtonProc + kControlPopupFixedWidthVariant, 0); }
        else h = NewControl(gF, r, t, true, 0, 0, 1, pushButProc, 0);       /* Système 7 : un bouton au nom du choix, le menu s'ouvre dessus */
        if (!h) { DeleteMenu((short)(1000 + i)); DisposeMenu(m); return -1; }
        gPop[i].c = h; gPop[i].m = m; gNPop++;
    } else {
        SizeControl(gPop[i].c, (short)(r->right - r->left), (short)(r->bottom - r->top));
        MoveControl(gPop[i].c, r->left, r->top);
        ShowControl(gPop[i].c);
    }
    if (g_appearance) { SetControlMinimum(gPop[i].c, 1); SetControlMaximum(gPop[i].c, c->nopt); SetControlValue(gPop[i].c, (short)(c->choix + 1)); }
    else SetControlTitle(gPop[i].c, t);
    gPop[i].pris = true;
    return i;
}

static void creer_controle(long ch, const Rect *r, int fond)
{
    const NavChamp *c = &gP->doc.ch[ch];
    unsigned char t[256];
    ControlHandle h = NULL;
    int l = -1;
    if (gNC == CTL) return;
    t[0] = 0;
    port_page(); clip_rien();                               /* créé sans être dessiné : peindre() le fera */
    switch (c->genre) {
    case CH_BOUTON: case CH_EFFACE:
        if (c->indice > 0) pstr(gP->doc.pool + c->indice, t); else pstr(c->genre == CH_EFFACE ? L("Effacer", "Reset") : L("Envoyer", "Send"), t);
        if (t[0] > 60) t[0] = 60;
        h = NewControl(gF, r, t, true, 0, 0, 1, pushButProc, 0);
        break;
    case CH_CASE: h = NewControl(gF, r, t, true, c->coche, 0, 1, checkBoxProc, 0); break;
    case CH_RADIO: h = NewControl(gF, r, t, true, c->coche, 0, 1, radioButProc, 0); break;
    case CH_LISTE: l = c->nopt > 0 ? liste(c, r) : -1; if (l >= 0) h = gPop[l].c; break;
    }
    if (h) {
        HiliteControl(h, (short)(gActif && !c->inactif ? 0 : 255));
        gC[gNC].ch = ch; gC[gNC].c = h; gC[gNC].liste = l; gC[gNC].fond = fond ? fond : gP->doc.fond; gNC++;
    }
    clip_tout();
}

/* Après un défilement ou une mise en page : chaque contrôle à sa place, les absents créés, les partis rendus */
static void suivre_controles(void)
{
    const NavMise *m = &gP->mise;
    long a, b, k;
    int i;
    nav_mise_entre(m, gP->defil - 60, gP->defil + hauteur() + 60, &a, &b);
    /* Rendre d'abord ceux qui partent, créer ensuite : un écran plein de cases suivi d'un autre
     * passait la limite, et le dernier bouton de la page manquait (vu par Alex, 31 déc.) */
    for (i = gNC - 1; i >= 0; i--) {
        Rect r;
        k = seg_champ(gC[i].ch);
        if (k >= 0) rect_seg(&m->s[k], &r);
        if (k < 0 || r.bottom < gR.top - 20 || r.top > gR.bottom + 20) oter_controle(i);
    }
    for (k = a; k < b; k++) {
        const NavSeg *s = &m->s[k];
        Rect r;
        int g;
        if (s->genre != SG_CHAMP) continue;
        g = gP->doc.ch[s->a].genre;
        if (g == CH_TEXTE || g == CH_SECRET || g == CH_ZONE) continue;
        rect_seg(s, &r);
        if (r.bottom < gR.top - 20 || r.top > gR.bottom + 20) continue;
        for (i = 0; i < gNC && gC[i].ch != s->a; i++) ;
        if (i == gNC) { creer_controle(s->a, &r, s->fond); continue; }
        if (!EqualRect(&r, &(**gC[i].c).contrlRect)) {
            port_page(); clip_rien();
            if ((**gC[i].c).contrlRect.right - (**gC[i].c).contrlRect.left != r.right - r.left) SizeControl(gC[i].c, (short)(r.right - r.left), (short)(r.bottom - r.top));
            MoveControl(gC[i].c, r.left, r.top);
            clip_tout();
        }
    }
}

static void valeur_controle(long ch, short v)               /* reflète l'état d'un champ dans son contrôle, s'il est visible */
{
    int i;
    for (i = 0; i < gNC; i++) if (gC[i].ch == ch && GetControlValue(gC[i].c) != v) { port_page(); clip_page(); SetControlValue(gC[i].c, v); clip_tout(); }
}

/* --- Ascenseur ---------------------------------------------------------------------------------------------- */

static void ascenseur(void)
{
    long m = defil_max();
    if (!gAsc) return;
    gUnite = m / 30000 + 1;
    port_page(); clip_tout();
    if (g_appearance) SetControlViewSize(gAsc, hauteur() / gUnite);     /* curseur proportionnel */
    SetControlMaximum(gAsc, (short)((m + gUnite - 1) / gUnite));
    SetControlValue(gAsc, (short)(gP->defil / gUnite));
    HiliteControl(gAsc, (short)(gActif && m > 0 ? 0 : 255));
}

void vue_defiler(long y)
{
    long m = defil_max(), dv;
    short h = hauteur();
    if (y > m) y = m;
    if (y < 0) y = 0;
    dv = y - gP->defil;
    if (!dv) return;
    if (gTE) TEDeactivate(gTE);
    port_page();
    if (dv < h && dv > -h) {
        RgnHandle neuf = NewRgn(), tmp = NewRgn();
        Rect r = gR;
        clip_page();
        { RGBColor c; teinte(gP->doc.fond, 0xFFFFFFUL, &c); RGBBackColor(&c); }
        ScrollRect(&gR, 0, (short)-dv, neuf);
        gP->defil = y;
        if (gTE) { OffsetRect(&(**gTE).viewRect, 0, (short)-dv); OffsetRect(&(**gTE).destRect, 0, (short)-dv); }
        suivre_controles();
        if (dv > 0) r.top = (short)(gR.bottom - dv); else r.bottom = (short)(gR.top - dv);
        peindre(r.top, r.bottom);
        /* ce qui venait de sous une autre fenêtre n'a pas pu être déplacé */
        RectRgn(tmp, &r); DiffRgn(neuf, tmp, neuf);
        if (!EmptyRgn(neuf)) { port_page(); InvalRgn(neuf); }
        DisposeRgn(neuf); DisposeRgn(tmp);
    } else {
        gP->defil = y;
        if (gTE) { OffsetRect(&(**gTE).viewRect, 0, (short)(dv > 30000 ? -30000 : dv < -30000 ? 30000 : -dv)); OffsetRect(&(**gTE).destRect, 0, (short)(dv > 30000 ? -30000 : dv < -30000 ? 30000 : -dv)); }
        suivre_controles();
        peindre(gR.top, gR.bottom);
    }
    if (gAsc && GetControlValue(gAsc) != (short)(y / gUnite)) { port_page(); clip_tout(); SetControlValue(gAsc, (short)(y / gUnite)); }
    if (gTE && gActif) { port_page(); clip_page(); TEActivate(gTE); clip_tout(); }
}

static pascal void action(ControlHandle c, short part)
{
    long h = hauteur() - 24;
    switch (part) {
    case kControlUpButtonPart: vue_defiler(gP->defil - 24); break;
    case kControlDownButtonPart: vue_defiler(gP->defil + 24); break;
    case kControlPageUpPart: vue_defiler(gP->defil - h); break;
    case kControlPageDownPart: vue_defiler(gP->defil + h); break;
    case kControlIndicatorPart: vue_defiler(GetControlValue(c) >= GetControlMaximum(c) ? defil_max() : GetControlValue(c) * gUnite); break;
    }
}

/* --- Mise en page ----------------------------------------------------------------------------------------------- */

static void mise(void)
{
    short l = (short)(gR.right - gR.left - 2 * MARGE);
    if (l < 60) l = 60;
    if (nav_mise(&gP->mise, &gP->doc, &gPol, l, hauteur())) app_etat(L("Mémoire insuffisante pour toute la page.", "Not enough memory for the whole page."));
}

/* Le champ actif suit sa place */
static void te_suivre(void)
{
    long k;
    Rect r, t;
    if (!gTE) return;
    k = seg_champ(gChamp);
    if (k < 0) { vue_champ_quitter(); return; }
    rect_seg(&gP->mise.s[k], &r);
    rect_texte(&gP->doc.ch[gChamp], &r, &t);
    OffsetRect(&(**gTE).destRect, (short)(t.left - (**gTE).viewRect.left), (short)(t.top - (**gTE).viewRect.top));
    (**gTE).viewRect = t;
}

void vue_page(void)
{
    long y = gP->defil;
    gSelA = gSelB = 0;
    gVues = 0;
    if (gP->pix) { long k; for (k = 0; k < gP->doc.ni; k++) if (gP->pix[k].vue) gVues += (long)gP->pix[k].vl * gP->pix[k].vh * 4; }
    oter_controles();
    mise();
    if (y > defil_max()) y = defil_max();
    gP->defil = y;
    te_suivre();
    suivre_controles();
    ascenseur();
    peindre(gR.top, gR.bottom);
}

/* Remet en page en gardant sous les yeux la ligne du haut */
void vue_refaire(void)
{
    const NavMise *m = &gP->mise;
    long a, b, k, t = -1, ec = 0;
    if (!gP->doc.nop) { suivre_controles(); ascenseur(); return; }
    if (gP->defil > 0) {
        nav_mise_entre(m, gP->defil, gP->defil + hauteur(), &a, &b);
        for (k = a; k < b; k++) if (m->s[k].genre == SG_TEXTE && m->s[k].y >= gP->defil) { t = m->s[k].a; ec = m->s[k].y - gP->defil; break; }
    }
    mise();
    if (t >= 0) for (k = 0; k < m->ns; k++) if (m->s[k].genre == SG_TEXTE && t >= m->s[k].a && t < m->s[k].a + m->s[k].n) { gP->defil = m->s[k].y - ec; break; }
    if (gP->defil > defil_max()) gP->defil = defil_max();
    if (gP->defil < 0) gP->defil = 0;
    te_suivre();
    suivre_controles();
    ascenseur();
    peindre(gR.top, gR.bottom);
}

void vue_image(long i)
{
    long k;
    for (k = 0; k < gP->mise.ns; k++) if (gP->mise.s[k].genre == SG_IMAGE && gP->mise.s[k].a == i) {
        const NavSeg *s = &gP->mise.s[k];
        Rect r;
        if (s->y + s->h < gP->defil - HAUT || s->y > gP->defil + hauteur()) return;      /* pas à l'écran : plus tard */
        if (preparer(i, s->l, s->h, s->fond ? s->fond : gP->doc.fond)) { rect_seg(s, &r); peindre(r.top, r.bottom); }
        return;
    }
}

void vue_creer(WindowPtr f, NavPage *p, short taille)
{
    Rect r;
    gF = f; gP = p;
    gAction = NewControlActionUPP(action);
    SetRect(&r, 0, 0, 16, 60);
    port_page();
    gLive = g_appearance;
    gAsc = NewControl(f, &r, P("\p"), true, 0, 0, 0, g_appearance ? kControlScrollBarLiveProc : scrollBarProc, 0);
    mesurer(taille);
}

void vue_placer(const Rect *r)
{
    Rect b, a = gR;
    SetRect(&gR, r->left, r->top, (short)(r->right - 15), r->bottom);
    if (EqualRect(&a, &gR)) return;
    port_page(); clip_rien();
    MoveControl(gAsc, gR.right, (short)(r->top - 1));
    SizeControl(gAsc, 16, (short)(gF->portRect.bottom - 14 - r->top + 1));      /* la case d'agrandissement reste libre dessous */
    clip_tout();
    SetRect(&b, 0, 0, (short)(gR.right - gR.left), BANDE);
    if (!gBande || a.right - a.left != gR.right - gR.left) {
        if (gBande) { DisposeGWorld(gBande); gBande = NULL; }
        if (NewGWorld(&gBande, 0, &b, NULL, NULL, 0) != noErr) gBande = NULL;
        if (gP->doc.nop) vue_refaire();
    } else { if (gP->defil > defil_max()) gP->defil = defil_max(); te_suivre(); suivre_controles(); ascenseur(); }
    if (!gP->doc.nop) ascenseur();
}

void vue_taille(short t) { mesurer(t); if (gP->doc.nop) { vue_champ_quitter(); oter_controles(); vue_refaire(); } }

void vue_quitter_page(void) { vue_champ_quitter(); oter_controles(); gSelA = gSelB = 0; }

void vue_dessiner(RgnHandle zone)
{
    Rect r = gR;
    port_page(); clip_tout();
    if (gAsc) Draw1Control(gAsc);
    if (zone) { Rect z = (**zone).rgnBBox; if (!SectRect(&z, &r, &r)) return; }
    if (!gP->doc.nop) { port_page(); EraseRect(&r); return; }
    peindre(r.top, r.bottom);
}

void vue_activer(Boolean oui)
{
    int i;
    gActif = oui;
    port_page(); clip_tout();
    HiliteControl(gAsc, (short)(oui && defil_max() > 0 ? 0 : 255));
    clip_page();
    for (i = 0; i < gNC; i++) HiliteControl(gC[i].c, (short)(oui && !gP->doc.ch[gC[i].ch].inactif ? 0 : 255));
    if (gTE) { if (oui) TEActivate(gTE); else TEDeactivate(gTE); }
    clip_tout();
}

void vue_ancre(const char *nom)
{
    unsigned long h;
    long k, y;
    char t[300];
    size_t n = 0;
    for (; *nom && n < sizeof t - 1; nom++) {                    /* « %C3%A9 » -> é */
        if (*nom == '%' && nom[1] && nom[2]) { char x[3]; x[0] = nom[1]; x[1] = nom[2]; x[2] = 0; t[n++] = (char)strtol(x, NULL, 16); nom += 2; }
        else t[n++] = *nom;
    }
    if (!n) { vue_defiler(0); return; }
    h = nav_empreinte(t, n);
    for (k = 0; k < gP->doc.na; k++) if (gP->doc.anc[k].h == h) {
        y = nav_mise_op(&gP->mise, &gP->doc, gP->doc.anc[k].op);
        if (y >= 0) vue_defiler(y);
        return;
    }
}

/* --- Champ actif ---------------------------------------------------------------------------------------------------- */

void annul_oublier(Annul *n) { if (n->t) DisposeHandle(n->t); n->t = NULL; n->frappe = false; }

/* Avant un changement : garde le texte. Une suite de frappes ne compte que pour un changement. */
void annul_noter(Annul *n, TEHandle te, Boolean frappe)
{
    if (frappe && n->frappe && n->t) return;
    annul_oublier(n);
    n->t = (**te).hText;
    if (HandToHand(&n->t)) { n->t = NULL; return; }
    SetHandleSize(n->t, (**te).teLength);
    n->a = (**te).selStart; n->b = (**te).selEnd; n->frappe = frappe;
}
Boolean annul_faire(Annul *n, TEHandle te)                       /* annuler deux fois rétablit */
{
    Handle h = n->t;
    short a = n->a, b = n->b;
    if (!h) return false;
    n->t = NULL; n->frappe = false;
    annul_noter(n, te, false);
    HLock(h);
    TESetText(*h, GetHandleSize(h), te);
    DisposeHandle(h);
    TESetSelect(a, b, te);
    return true;
}

void te_coller_ligne(TEHandle te, Boolean adresse)
{
    long n = TEGetScrapLength(), k, o = 0;
    Handle h = TEScrapHandle();
    char *t;
    if (!h || n <= 0 || n > 30000 || !(t = (char *)malloc((size_t)n))) return;
    for (k = 0; k < n; k++) {                            /* fins de ligne : un blanc, ou rien dans une adresse coupée en deux */
        char c = (*h)[k];
        if ((unsigned char)c < ' ') { if (adresse) continue; c = ' '; }
        if (c == ' ' && !o) continue;
        t[o++] = c;
    }
    while (o && t[o - 1] == ' ') o--;
    TEDelete(te);
    TEInsert(t, o, te);
    free(t);
    TESelView(te);
}

enum { AU_CLIC = 0, TOUT, AU_POINT };                              /* AU_POINT : sans suivre la souris (Ctrl-clic) */
static void champ_ouvrir(long ch, Point pt, int ou)
{
    NavChamp *c = &gP->doc.ch[ch];
    const char *u = c->valeur > 0 ? gP->doc.pool + c->valeur : "";
    long k = seg_champ(ch);
    size_t n = strlen(u);
    unsigned char *m;
    Rect r, t, d;
    if (k < 0 || c->inactif) return;
    vue_champ_quitter();
    rect_seg(&gP->mise.s[k], &r);
    rect_texte(c, &r, &t);
    d = t;
    if (c->genre != CH_ZONE) d.right = (short)(d.left + 4000);    /* une seule ligne, qui défile de côté */
    port_page(); clip_page();
    poser_police(0);
    gTE = TENew(&d, &t);
    if (!gTE) { clip_tout(); return; }
    if (c->genre != CH_ZONE) (**gTE).crOnly = -1;
    TEAutoView(true, gTE);
    gChamp = ch;
    if (n > 30000) n = 30000;
    m = (unsigned char *)malloc(n + 8);
    if (m) {
        size_t i;
        n = nav_mr(u, n, m, n + 8);
        for (i = 0; i < n; i++) if (m[i] == '\n') m[i] = '\r';
        if (c->genre == CH_SECRET) { gSecretN = (short)(n > 250 ? 250 : n); memcpy(gSecret, m, (size_t)gSecretN); memset(m, 0xA5, n); n = (size_t)gSecretN; }
        TESetText(m, (long)n, gTE);
        free(m);
    }
    cadre_champ(&r);
    TEUpdate(&t, gTE);
    if (gActif) TEActivate(gTE);
    if (ou == TOUT) TESetSelect(0, 32767, gTE); else if (ou == AU_POINT) te_viser(gTE, pt); else TEClick(pt, false, gTE);
    clip_tout();
    annul_oublier(&gAnnul);
}

/* Ctrl-clic dans un champ de texte de la page */
static void champ_contexte(long ch, Point pt, Point ou)
{
    char q;
    if (ch == gChamp) { port_page(); clip_page(); te_viser(gTE, pt); clip_tout(); } else champ_ouvrir(ch, pt, AU_POINT);
    if (!gTE) return;                                             /* champ grisé */
    menu_ctx_debut();
    menu_ctx_texte(vue_peut('c'), true);                          /* pas de copie d'un mot de passe */
    menu_ctx_tout((**gTE).teLength > 0);
    if ((q = menu_ctx_choisir(ou)) != 0) vue_edition(q);
}

void vue_champ_quitter(void)
{
    long ch = gChamp, k;
    NavChamp *c;
    if (!gTE) return;
    c = &gP->doc.ch[ch];
    if ((**gTE).teLength || c->valeur > 0) {                      /* le texte retourne dans la page, en UTF-8 */
        long n = c->genre == CH_SECRET ? gSecretN : (**gTE).teLength;
        char *u = (char *)malloc((size_t)MR_VERS_UTF8_MAX(n) + 1);
        if (u) {
            size_t l;
            HLock((**gTE).hText);
            l = mr_vers_utf8(c->genre == CH_SECRET ? gSecret : (unsigned char *)*(**gTE).hText, (size_t)n, u, (size_t)MR_VERS_UTF8_MAX(n) + 1);
            HUnlock((**gTE).hText);
            if (strcmp(u, c->valeur > 0 ? gP->doc.pool + c->valeur : "")) { long a = nav_pool(&gP->doc, u, l); gP->doc.ch[ch].valeur = a; }
            free(u);
        }
    }
    port_page(); clip_page();
    TEDispose(gTE);
    clip_tout();
    gTE = NULL; gChamp = -1;
    memset(gSecret, 0, sizeof gSecret); gSecretN = 0;
    annul_oublier(&gAnnul);
    k = seg_champ(ch);
    if (k >= 0) { Rect r; rect_seg(&gP->mise.s[k], &r); peindre(r.top, r.bottom); }
}
Boolean vue_champ_actif(void) { return gTE != NULL; }

/* Page de Firefox (nav_ff.h) : ses formulaires vivent chez lui. Un choix lui est dit aussitôt, puisque des
 * scripts y réagissent ; et Retour dit dans quel champ, puisque la vraie page peut n'avoir aucun bouton. */
static Boolean chez_firefox(int form) { return gP->ff && form >= 0 && form < gP->doc.nf && !strncmp(gP->doc.pool + gP->doc.form[form].action, "plume:remplir/", 14); }

static void envoyer(int form, long bouton, const char *plus, const char *valeur)
{
    const NavForm *f;
    char *d, act[NAV_URL * 2];
    if (form < 0 || form >= gP->doc.nf) return;
    vue_champ_quitter();
    f = &gP->doc.form[form];
    d = nav_form_donnees(&gP->doc, form, bouton);
    if (!d) return;
    if (plus) {
        char *t = (char *)realloc(d, strlen(d) + strlen(plus) + strlen(valeur) + 3);
        if (!t) { free(d); return; }
        d = t;
        if (d[0]) strcat(d, "&");
        strcat(d, plus); strcat(d, "="); strcat(d, valeur);
    }
    if (nav_page_lien(gP, gP->doc.pool + f->action, act, sizeof act)) { free(d); return; }
    act[strcspn(act, "#")] = 0;
    if (f->poste) { app_suivre(act, d, false); return; }
    {
        char *u = (char *)malloc(strlen(act) + strlen(d) + 2);
        if (u) {
            strcpy(u, act); u[strcspn(u, "?")] = 0;
            strcat(u, "?"); strcat(u, d);
            if (strlen(u) < NAV_URL * 2) app_suivre(u, NULL, false); else SysBeep(1);
            free(u);
        }
        free(d);
    }
}

static void effacer_form(int form)
{
    long k;
    for (k = 0; k < gP->doc.nc; k++) {
        NavChamp *c = &gP->doc.ch[k];
        if (c->form != form) continue;
        c->valeur = c->valeur0; c->coche = c->coche0; c->choix = c->choix0;
        if (c->genre == CH_CASE || c->genre == CH_RADIO) valeur_controle(k, c->coche);
    }
    oter_controles(); suivre_controles();
    peindre(gR.top, gR.bottom);
}

static void basculer(long ch)                                    /* case ou bouton radio, cliqué lui-même ou par son <label> */
{
    NavChamp *c = &gP->doc.ch[ch];
    long k;
    if (c->genre == CH_CASE) { c->coche = !c->coche; valeur_controle(ch, c->coche); }
    else for (k = 0; k < gP->doc.nc; k++) {
        NavChamp *q = &gP->doc.ch[k];
        if (q->genre == CH_RADIO && q->form == c->form && !strcmp(gP->doc.pool + q->nom, gP->doc.pool + c->nom)) { q->coche = k == ch; valeur_controle(k, q->coche); }
    }
    if (chez_firefox(c->form)) envoyer(c->form, -1, "x", "1");
}

Boolean vue_controle(ControlHandle h, Point pt, const EventRecord *ev)
{
    int i;
    long ch;
    NavChamp *c;
    (void)ev;
    if (h == gAsc) {
        short part = TestControl(h, pt);
        port_page(); clip_tout();
        if (part == kControlIndicatorPart && !gLive) { if (TrackControl(h, pt, NULL)) action(h, kControlIndicatorPart); }
        else TrackControl(h, pt, gAction);
        return true;
    }
    for (i = 0; i < gNC && gC[i].c != h; i++) ;
    if (i == gNC) return false;
    if (!PtInRect(pt, &gR)) return true;
    ch = gC[i].ch; c = &gP->doc.ch[ch];
    port_page(); clip_page();
    if (c->genre == CH_LISTE) {
        const short choix = c->choix;
        if (g_appearance) { TrackControl(h, pt, (ControlActionUPP)-1); c->choix = (short)(GetControlValue(h) - 1); }
        else {
            Point g; long r;
            unsigned char t[256];
            MenuHandle m = gPop[gC[i].liste].m;
            g.h = (**h).contrlRect.left; g.v = (**h).contrlRect.top;
            LocalToGlobal(&g);
            CheckItem(m, (short)(c->choix + 1), true);
            InsertMenu(m, -1);
            r = PopUpMenuSelect(m, g.v, g.h, (short)(c->choix + 1));
            DeleteMenu((**m).menuID);
            CheckItem(m, (short)(c->choix + 1), false);
            if (r >> 16) { c->choix = (short)((r & 0xFFFF) - 1); GetMenuItemText(m, (short)(r & 0xFFFF), t); SetControlTitle(h, t); }
        }
        clip_tout();
        if (c->choix != choix && chez_firefox(c->form)) envoyer(c->form, -1, "x", "1");
        return true;
    }
    if (!TrackControl(h, pt, NULL)) { clip_tout(); return true; }
    clip_tout();
    switch (c->genre) {
    case CH_CASE: case CH_RADIO: basculer(ch); break;
    case CH_BOUTON: envoyer(c->form, ch, NULL, NULL); break;
    case CH_EFFACE: vue_champ_quitter(); effacer_form(c->form); break;
    }
    return true;
}

/* --- Sélection et clics ------------------------------------------------------------------------------------------------- */

static void repeindre_texte(long a, long b)                       /* les lignes du texte a à b */
{
    long k, i, j, h0 = 32000, h1 = -32000;
    nav_mise_entre(&gP->mise, gP->defil, gP->defil + hauteur(), &i, &j);
    for (k = i; k < j; k++) {
        const NavSeg *s = &gP->mise.s[k];
        long y;
        if (s->genre != SG_TEXTE || s->a >= b || s->a + s->n <= a) continue;
        y = s->y - gP->defil;
        if (y < h0) h0 = y;
        if (y + s->h > h1) h1 = y + s->h;
    }
    if (h1 > h0) peindre((short)(gR.top + HAUT + (h0 < -100 ? -100 : h0)), (short)(gR.top + HAUT + (h1 > 5000 ? 5000 : h1)));
}

static void selection(long a, long b)
{
    long a0 = gSelA, b0 = gSelB;
    if (a > b) { long t = a; a = b; b = t; }
    if (a == a0 && b == b0) return;
    gSelA = a; gSelB = b;
    if (b0 <= a0) repeindre_texte(a, b);
    else if (b <= a) repeindre_texte(a0, b0);
    else {                                                        /* seulement ce qui change */
        if (a != a0) repeindre_texte(a < a0 ? a : a0, a < a0 ? a0 : a);
        if (b != b0) repeindre_texte(b < b0 ? b : b0, b < b0 ? b0 : b);
    }
}

static long car_a(Point p) { return nav_mise_car(&gP->mise, &gP->doc, &gPol, p.h - gR.left - MARGE, gP->defil + p.v - gR.top - HAUT); }

static Boolean mot_car(unsigned char c) { return (c >= '0' && c <= '9') || ((c | 32) >= 'a' && (c | 32) <= 'z') || c >= 0x80 || c == '_'; }

static void suivre_selection(Point p0, const EventRecord *ev)
{
    static unsigned long dernier; static Point ou;
    long a, b;
    Point p;
    Boolean mots;
    p = p0;
    a = (ev->modifiers & shiftKey) && gSelB > gSelA ? gSelA : car_a(p);
    if (a < 0) return;
    mots = ev->when - dernier < (unsigned long)GetDblTime() && abs(p.h - ou.h) < 4 && abs(p.v - ou.v) < 4;    /* double-clic : le mot */
    dernier = ev->when; ou = p;
    if (mots) {
        const unsigned char *t = gP->doc.t;
        b = a;
        while (a > 0 && mot_car(t[a - 1])) a--;
        while (b < gP->doc.n && mot_car(t[b])) b++;
        selection(a, b);
        while (StillDown()) ;
        return;
    }
    if (!(ev->modifiers & shiftKey)) selection(a, a);
    while (StillDown()) {
        port_page();
        GetMouse(&p);
        if (p.v < gR.top) vue_defiler(gP->defil - 16); else if (p.v > gR.bottom) vue_defiler(gP->defil + 16);
        b = car_a(p);
        if (b >= 0) selection(a, b);
    }
}

/* Adresse absolue du lien d'un segment, ou faux */
static Boolean adresse_lien(short lien, char *u, size_t cap)
{
    if (lien <= 0 || lien >= gP->doc.nl) return false;
    return nav_page_lien(gP, gP->doc.pool + gP->doc.lien[lien], u, cap) == 0;
}

/* Contrôle que commande le <label> sous la souris, ou -1 ; un lien dans un <label> reste un lien */
static long etiquette_sous(const NavSeg *s, Point pt)
{
    const NavDoc *d = &gP->doc;
    long k = d->ne, a;
    if (!s || s->lien || !k || (s->genre != SG_TEXTE && s->genre != SG_IMAGE)) return -1;
    a = s->genre == SG_IMAGE ? s->a : car_a(pt);
    while (k-- > 0) {                                             /* le plus intérieur d'abord */
        const NavEtiq *e = &d->etiq[k];
        if (s->genre == SG_IMAGE ? a >= e->i0 && a < e->i1 : a >= e->t0 && a <= e->t1 && s->a < e->t1 && s->a + s->n > e->t0) return d->ch[e->ch].inactif ? -1 : e->ch;
    }
    return -1;
}

Boolean vue_clic(Point pt, const EventRecord *ev)
{
    long k;
    const NavSeg *s = NULL;
    Rect r;
    if (!PtInRect(pt, &gR)) return false;
    k = nav_mise_sous(&gP->mise, pt.h - gR.left - MARGE, gP->defil + pt.v - gR.top - HAUT);
    if (k >= 0) s = &gP->mise.s[k];
    if (s && s->genre == SG_CHAMP) {
        int g = gP->doc.ch[s->a].genre;
        if (g == CH_TEXTE || g == CH_SECRET || g == CH_ZONE) {
            if (ev->modifiers & controlKey) champ_contexte(s->a, pt, ev->where);
            else if (s->a == gChamp) { port_page(); clip_page(); TEClick(pt, (ev->modifiers & shiftKey) != 0, gTE); clip_tout(); gAnnul.frappe = false; }
            else champ_ouvrir(s->a, pt, AU_CLIC);
        }
        return true;
    }
    vue_champ_quitter();
    if (ev->modifiers & controlKey) {                              /* menu contextuel : image, lien, sélection */
        char u[NAV_URL * 2];
        u[0] = 0;
        if (s && s->lien) adresse_lien(s->lien, u, sizeof u);
        app_contexte(s && s->genre == SG_IMAGE && s->l ? s->a : -1, u, ev->where);
        return true;
    }
    if ((k = etiquette_sous(s, pt)) >= 0) {                       /* texte ou image d'un <label> : comme un clic sur sa case */
        const Boolean image = s->genre == SG_IMAGE;
        const int g = gP->doc.ch[k].genre;
        Point p = pt;
        rect_seg(s, &r);
        while (StillDown()) { port_page(); GetMouse(&p); if (!image && (abs(p.h - pt.h) > 6 || abs(p.v - pt.v) > 6)) break; }
        if (!StillDown()) {
            if (image && !PtInRect(p, &r)) return true;
            if (g == CH_CASE || g == CH_RADIO) basculer(k);
            else if (g == CH_TEXTE || g == CH_SECRET || g == CH_ZONE) champ_ouvrir(k, pt, TOUT);
            return true;
        }                                                         /* la souris est partie : une sélection de texte */
    } else if (s && s->genre == SG_IMAGE && s->l) {
        long i = s->a;
        short lien = s->lien;
        rect_seg(s, &r);
        SectRect(&r, &gR, &r);
        port_page();
        if (glisser_commence(ev)) { app_deposer(i, ev, &r); return true; }        /* tirée : à enregistrer là où elle tombe */
        if (lien) {
            char u[NAV_URL * 2];
            if (adresse_lien(lien, u, sizeof u)) app_suivre(u, NULL, (ev->modifiers & cmdKey) != 0);
            else app_autre_lien(gP->doc.pool + gP->doc.lien[lien]);
        }
        return true;
    }
    if (s && s->genre == SG_TEXTE && s->lien) {
        char u[NAV_URL * 2];
        Point p = pt;
        short lien = s->lien;
        while (StillDown()) { port_page(); GetMouse(&p); if (abs(p.h - pt.h) > 6 || abs(p.v - pt.v) > 6) break; }
        if (!StillDown() && abs(p.h - pt.h) <= 6 && abs(p.v - pt.v) <= 6) {
            if (adresse_lien(lien, u, sizeof u)) app_suivre(u, NULL, (ev->modifiers & cmdKey) != 0);
            else app_autre_lien(gP->doc.pool + gP->doc.lien[lien]);
            return true;
        }
    }
    suivre_selection(pt, ev);
    return true;
}

void vue_curseur(Point pt)
{
    static short lien_avant = -1; static char forme = 0;
    char f = 'f';
    short lien = 0;
    if (PtInRect(pt, &gR) && gP->mise.ns) {
        long k = nav_mise_sous(&gP->mise, pt.h - gR.left - MARGE, gP->defil + pt.v - gR.top - HAUT);
        if (k >= 0) {
            const NavSeg *s = &gP->mise.s[k];
            int g = s->genre == SG_CHAMP ? gP->doc.ch[s->a].genre : 0;
            lien = s->lien;
            f = lien ? 'm' : s->genre == SG_TEXTE || g == CH_TEXTE || g == CH_SECRET || g == CH_ZONE ? 'i' : 'f';
        }
    }
    if (f != forme) {
        CursHandle c = NULL;
        forme = f;
        if (f == 'm' && g_appearance) SetThemeCursor(kThemePointingHandCursor);
        else if (f == 'm' && (c = GetCursor(128)) != NULL) SetCursor(*c);
        else if (f == 'i' && (c = GetCursor(iBeamCursor)) != NULL) SetCursor(*c);
        else SetCursor(&qd.arrow);
    }
    if (lien != lien_avant) {                                      /* adresse du lien survolé */
        char u[NAV_URL * 2];
        lien_avant = lien;
        app_etat(!lien ? "" : adresse_lien(lien, u, sizeof u) ? u : gP->doc.pool + gP->doc.lien[lien]);
    }
}

/* --- Clavier et édition ----------------------------------------------------------------------------------------------------- */

static void secret_touche(char c)
{
    short a = (**gTE).selStart, b = (**gTE).selEnd;
    if (c == 8) { if (a == b && a > 0) a--; memmove(gSecret + a, gSecret + b, (size_t)(gSecretN - b)); gSecretN = (short)(gSecretN - (b - a)); TEKey(8, gTE); }
    else if ((unsigned char)c >= ' ' && gSecretN - (b - a) < 250) {
        memmove(gSecret + a + 1, gSecret + b, (size_t)(gSecretN - b));
        gSecret[a] = (unsigned char)c; gSecretN = (short)(gSecretN - (b - a) + 1);
        TEKey((char)0xA5, gTE);
    } else if (c >= 28 && c <= 31) TEKey(c, gTE);
}

static void champ_suivant(Boolean avant)
{
    long k = gChamp, n = gP->doc.nc, i;
    Point p = {0, 0};
    for (i = 0; i < n; i++) {
        int g;
        k = avant ? (k + n - 1) % n : (k + 1) % n;
        g = gP->doc.ch[k].genre;
        if ((g == CH_TEXTE || g == CH_SECRET || g == CH_ZONE) && !gP->doc.ch[k].inactif) {
            long s = seg_champ(k);
            vue_champ_quitter();
            if (s >= 0) {
                const NavSeg *q = &gP->mise.s[s];
                if (q->y < gP->defil || q->y + q->h > gP->defil + hauteur() - 20) vue_defiler(q->y - hauteur() / 3);
            }
            champ_ouvrir(k, p, TOUT);
            return;
        }
    }
}

Boolean vue_touche(char c, const EventRecord *ev)
{
    if (gTE) {
        NavChamp *ch = &gP->doc.ch[gChamp];
        if (c == '\t') { champ_suivant((ev->modifiers & shiftKey) != 0); return true; }
        if (c == 27) { vue_champ_quitter(); return true; }
        if ((c == '\r' || c == 3) && ch->genre != CH_ZONE) {       /* Retour : comme le premier bouton du formulaire */
            long k; int f = ch->form;
            if (chez_firefox(f)) { char nom[16]; strncpy(nom, gP->doc.pool + ch->nom, 15); nom[15] = 0; envoyer(f, -1, "e", nom); return true; }
            for (k = 0; k < gP->doc.nc && !(gP->doc.ch[k].form == f && gP->doc.ch[k].genre == CH_BOUTON); k++) ;
            envoyer(f, k < gP->doc.nc ? k : -1, NULL, NULL);
            return true;
        }
        if ((**gTE).teLength > 30000 && c != 8 && !(c >= 28 && c <= 31)) { SysBeep(1); return true; }
        port_page(); clip_page();
        if (c >= 28 && c <= 31) gAnnul.frappe = false; else if (ch->genre != CH_SECRET) annul_noter(&gAnnul, gTE, true);
        if (ch->genre == CH_SECRET) secret_touche(c); else TEKey(c == 3 ? '\r' : c, gTE);
        clip_tout();
        return true;
    }
    switch (c) {
    case 30: vue_defiler(ev->modifiers & cmdKey ? 0 : gP->defil - 40); return true;
    case 31: vue_defiler(ev->modifiers & cmdKey ? defil_max() : gP->defil + 40); return true;
    case 11: vue_defiler(gP->defil - hauteur() + 24); return true;
    case 12: case ' ': vue_defiler(gP->defil + ((ev->modifiers & shiftKey) ? -1 : 1) * (hauteur() - 24)); return true;
    case 1: vue_defiler(0); return true;
    case 4: vue_defiler(defil_max()); return true;
    case '\t': champ_suivant(false); return true;
    }
    return false;
}

Boolean vue_peut(char q)
{
    if (gTE) {
        Boolean sel = (**gTE).selEnd > (**gTE).selStart, secret = gP->doc.ch[gChamp].genre == CH_SECRET;
        return q == 'z' ? gAnnul.t != NULL : q == 'x' || q == 'c' ? sel && !secret : true;
    }
    return q == 'c' ? gSelB > gSelA : q == 'a' ? gP->doc.n > 0 : false;
}

void vue_edition(char q)
{
    if (gTE) {
        Boolean secret = gP->doc.ch[gChamp].genre == CH_SECRET;
        port_page(); clip_page();
        switch (q) {
        case 'z': if (annul_faire(&gAnnul, gTE)) { Rect v = (**gTE).viewRect; EraseRect(&v); TEUpdate(&v, gTE); } break;
        case 'x': annul_noter(&gAnnul, gTE, false); TECut(gTE); ZeroScrap(); TEToScrap(); break;
        case 'c': TECopy(gTE); ZeroScrap(); TEToScrap(); break;
        case 'v':
            TEFromScrap();
            if (secret) { Handle h = TEScrapHandle(); long i, n = TEGetScrapLength(); for (i = 0; h && i < n && i < 250; i++) if ((unsigned char)(*h)[i] >= ' ') secret_touche((*h)[i]); }
            else if (TEGetScrapLength() + (**gTE).teLength > 30000) SysBeep(1);
            else { annul_noter(&gAnnul, gTE, false); if (gP->doc.ch[gChamp].genre == CH_ZONE) TEPaste(gTE); else te_coller_ligne(gTE, false); }
            break;
        case 'a': TESetSelect(0, 32767, gTE); break;
        }
        clip_tout();
        return;
    }
    if (q == 'a') selection(0, gP->doc.n);
    else if (q == 'c' && gSelB > gSelA) { ZeroScrap(); PutScrap(gSelB - gSelA, 'TEXT', gP->doc.t + gSelA); TEFromScrap(); }
}

/* --- Temps libre ---------------------------------------------------------------------------------------------------------------- */

/* Première image visible reçue mais pas encore prête à l'écran */
static long a_preparer(const NavSeg **ps)
{
    long a, b, k;
    if (!gP->pix || !gP->mise.ns) return -1;
    nav_mise_entre(&gP->mise, gP->defil - 200, gP->defil + hauteur() + 200, &a, &b);
    for (k = a; k < b; k++) {
        const NavSeg *s = &gP->mise.s[k];
        if (s->genre == SG_IMAGE && s->l && gP->doc.img[s->a].etat == IE_RECUE && gP->pix[s->a].b &&
            (!gP->pix[s->a].vue || gP->pix[s->a].vl != s->l || gP->pix[s->a].vh != s->h)) { *ps = s; return s->a; }
    }
    return -1;
}
Boolean vue_travail(void) { const NavSeg *s; return a_preparer(&s) >= 0; }

void vue_repos(void)
{
    const NavSeg *s;
    long i;
    if (gTE && gActif) { port_page(); clip_page(); TEIdle(gTE); clip_tout(); }
    i = a_preparer(&s);
    if (i >= 0) {                                                  /* une seule par tour : la main reste à l'utilisateur */
        Rect r;
        preparer(i, s->l, s->h, s->fond ? s->fond : gP->doc.fond);
        rect_seg(s, &r);
        if (r.bottom > gR.top && r.top < gR.bottom) peindre(r.top, r.bottom);
    }
}
