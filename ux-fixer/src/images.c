/* UX fixer - les images entières (d16 ; méthode de ShapeShiftShaver,
 * tools/lab/expose/uxfixer-d14.diff, 155f7c1, reprise et changée).
 *
 * Mac OS 9 ne garde pas ce qui est couvert, mais chaque programme sait
 * redessiner ses fenêtres, même derrière. On lui demande celles dont l'hôte
 * n'a pas toute l'image. Rien ne se voit : l'hôte tient une image pendant ce
 * temps (une photo de l'écran, ou Exposé déjà ouvert). Aucune fenêtre ne change
 * de place ni d'ordre, aucun programme ne passe devant.
 *
 * Une fenêtre à la fois :
 *  1. ce qu'elle va recouvrir sur l'écran caché est mis de côté (GWorld) ;
 *  2. Forcer : sa région visible devient tout son contenu ; son cadre est
 *     dessiné tout de suite, le contenu par un updateEvt ordinaire. C'est ce
 *     que Mac OS fait quand une fenêtre est découverte ;
 *  3. son programme redessine quand son tour vient ;
 *  4. plus rien à redessiner, ET l'écran ne change plus : Photoshop rend la
 *     main aussitôt et dessine ensuite, morceau par morceau ; prise trop tôt,
 *     sa fenêtre était blanche ou coupée (vu par Alex, 31 déc.) ;
 *  5. photo ; CalcVis rend à la fenêtre sa vraie région visible ; l'écran
 *     caché reprend ce qu'il avait.
 * Une image entière le reste tant que la fenêtre garde sa taille ; ce qui s'en
 * voit est repris à chaque ouverture (Photographier). Ce qui est couvert a pu
 * changer : Exposé ouvert, les images de plus de 10 s sont refaites dessous. */
#include "interne.h"

enum { UNE = 45,             /* au plus pour une fenêtre, en ticks */
       CALME = 3,            /* regards de suite sans changement */
       BLANCHE = 12,         /* ... d'une seule couleur : vide, ou pas encore dessinée ? */
       VIEILLE = 600 };      /* une image de 10 s : à rafraîchir, derrière Exposé ouvert */
enum { FINI = -1 };

static short i = FINI;                           /* la ligne en cours, ou FINI */
static Fenetre *f;
static Rect z;                                   /* ce qu'elle couvre de l'écran */
static GWorldPtr dessous;                        /* ... et ce qu'il y avait là */
static Boolean faite[NB_FENS];                   /* déjà demandée cette fois */
static unsigned long depuis, vu;
static long empreinte;
static short calme;
static Boolean anciennes;                        /* rafraîchir aussi les vieilles */
static Rect fond;                                /* l'écran dont l'hôte a tout le fond */

/* L'écran, de quoi savoir s'il change : un point sur cinq, une ligne sur huit.
 * uni : tout le contenu d'une même couleur */
static long Empreinte(const Rect *r, const Rect *c, Boolean *uni)
{
    const PixMapPtr pm = *(**GetMainDevice()).gdPMap;
    const long ligne = pm->rowBytes & 0x3FFF;
    const Ptr base = pm->baseAddr;
    unsigned long h = 5381, premier = 0;
    Boolean pris = false;
    short x, y;
    *uni = true;
    if (pm->pixelSize != 32) return 0;
    for (y = r->top + 3; y < r->bottom; y += 8) {
        const unsigned long *p = (const unsigned long *)(base + (y - coins.ecran.top) * ligne);
        for (x = r->left + (y & 3); x < r->right; x += 5) {
            const unsigned long v = p[x - coins.ecran.left];
            h = (h << 5 | h >> 27) ^ v;
            if (*uni && y > c->top + 4 && y < c->bottom - 20 && x > c->left + 4 && x < c->right - 20) {
                if (!pris) { premier = v; pris = true; }
                else if (v != premier) *uni = false;
            }
        }
    }
    return (long)h;
}

/* garder : l'écran (z) dans dessous ; sinon le contraire */
static void Copier(Boolean garder)
{
    RGBColor noir = {0, 0, 0}, blanc = {0xFFFF, 0xFFFF, 0xFFFF}, encre, papier;
    CGrafPtr ecran, port;
    GDHandle gd;
    PixMapHandle pm;
    RgnHandle clip;
    if (!dessous || !(clip = NewRgn())) return;
    pm = GetGWorldPixMap(dessous);
    GetCWMgrPort(&ecran);
    GetGWorld(&port, &gd);
    if (LockPixels(pm)) {
        if (garder) {
            SetGWorld(dessous, NULL);
            CopyBits((BitMap *)*((CGrafPtr)ecran)->portPixMap, (BitMap *)*pm, &z, &z, srcCopy, NULL);
        } else {
            SetGWorld(ecran, GetMainDevice());
            GetClip(clip);
            ClipRect(&z);
            GetForeColor(&encre); GetBackColor(&papier);
            RGBForeColor(&noir); RGBBackColor(&blanc);
            CopyBits((BitMap *)*pm, (BitMap *)*((CGrafPtr)ecran)->portPixMap, &z, &z, srcCopy, NULL);
            RGBForeColor(&encre); RGBBackColor(&papier);
            SetClip(clip);
        }
        UnlockPixels(pm);
    }
    SetGWorld(port, gd);
    DisposeRgn(clip);
}

/* Une fenêtre peinte comme si elle était seule. Pas PaintOne : il lui ôte ce
 * que les autres couvrent. Donc à la main, comme lui : sa WDEF pour le cadre,
 * le fond effacé, et tout son contenu à redessiner. */
static void Forcer(WindowPeek w)
{
    GrafPtr garde;
    CGrafPtr ecran;
    RgnHandle vis = ((GrafPtr)w)->visRgn, clip = NewRgn(), ou = NewRgn();
    Handle def = w->windowDefProc;
    if (!clip || !ou) { if (clip) DisposeRgn(clip); return; }
    CopyRgn(w->contRgn, vis);
    SectRgn(vis, GetGrayRgn(), vis);
    OffsetRgn(vis, -f->zero.h, -f->zero.v);
    GetPort(&garde);
    GetCWMgrPort(&ecran);
    if (def && !*def) LoadResource(def);
    if (def && *def) {
        SetPort((GrafPtr)ecran);
        GetClip(clip);
        SectRgn(w->strucRgn, GetGrayRgn(), ou);                   /* jamais sur la barre des menus */
        SetClip(ou);
        CallUniversalProc((UniversalProcPtr)*def, 0x3BB0, GetWVariant((WindowRef)w), w, 0, 0L);       /* wDraw */
        SetClip(clip);
    }
    SetPort((GrafPtr)w);
    GetClip(clip);
    ClipRect(&((GrafPtr)w)->portRect);
    EraseRgn(vis);
    InvalRgn(vis);                               /* et non updateRgn : Mac OS ne le saurait pas */
    SetClip(clip);
    SetPort(garde);
    DisposeRgn(clip);
    DisposeRgn(ou);
}

/* À chaque demande. Le bureau sert de fond : son motif partout, une fois par taille
 * d'écran ; ce qui s'en voit vraiment (icônes, image) est photographié par-dessus */
void ImagesPreparer(void)
{
    PixPatHandle motif = *(PixPatHandle volatile *)Basse(0x0CD8);           /* DeskCPat */
    GWorldPtr gw = NULL;
    CGrafPtr port;
    GDHandle gd;
    PixMapHandle pm;
    short k;
    for (k = 0; k < NB_FENS; k++) faite[k] = false;
    if (EqualRect(&fond, &coins.ecran) || !motif) return;
    if (NewGWorld(&gw, 32, &coins.ecran, NULL, NULL, useTempMem) != noErr || !gw) return;
    GetGWorld(&port, &gd);
    pm = GetGWorldPixMap(gw);
    if (LockPixels(pm)) {
        SetGWorld(gw, NULL);
        FillCRect(&coins.ecran, motif);
        SetGWorld(port, gd);
        if (hote(H_IMAGE, 1, (long)GetPixBaseAddr(pm), (**pm).rowBytes & 0x3FFF, (long)&coins.ecran) >= 0) fond = coins.ecran;
        UnlockPixels(pm);
    }
    DisposeGWorld(gw);
}

static short Prochaine(void)                     /* du dessus au dessous : d'abord celles qu'on vient de quitter */
{
    const Fenetre *x;
    const Programme *p;
    short idx[NB_FENS], n = Pile(idx), k;
    for (k = 0; k < n; k++) {
        x = &fens[idx[k]];
        p = &progs[x->prog];
        if (x->doc && (!x->entiere || x->refaire || (anciennes && TickCount() - x->prise > VIEILLE)) && !faite[idx[k]] && !p->exclu && !p->cache && !p->fond
            && SectRect(&x->r, &coins.ecran, &z) && z.right - z.left > 8 && z.bottom - z.top > 8) return idx[k];
    }
    return FINI;
}

/* La suivante ; faux s'il n'y en a plus */
static Boolean Avancer(void)
{
    while ((i = Prochaine()) != FINI) {
        f = &fens[i];
        faite[i] = true;
        if (!EstLa(f)) continue;
        dessous = NULL;
        if (NewGWorld(&dessous, 32, &z, NULL, NULL, useTempMem) != noErr || !dessous) { dessous = NULL; continue; }     /* la tournée s'en chargera */
        Copier(true);
        Forcer((WindowPeek)f->w);
        depuis = TickCount();
        vu = 0;
        calme = 0;
        empreinte = 0;
        return true;
    }
    return false;
}

static void Finie(Boolean photo)                 /* celle en cours : l'écran et sa région redeviennent ce qu'ils étaient */
{
    if (i == FINI) return;
    if (EstLa(f)) {
        if (photo && hote(H_PHOTO, f->id, (long)&z, 0, 0) >= 0) {
            f->photo = f->entiere = true;
            f->refaire = false;
            f->allumee = ((WindowPeek)f->w)->hilited;
            f->prise = TickCount();
        }
        CalcVis((WindowPeek)f->w);
    }
    Copier(false);
    if (dessous) DisposeGWorld(dessous);
    dessous = NULL;
    i = FINI;
}

/* Vrai : il en manque, la première est demandée. L'écran est déjà tenu par l'hôte */
Boolean ImagesDebut(void)
{
    return ImagesReste(false) && Avancer();
}

Boolean ImagesReste(Boolean vieilles)
{
    anciennes = vieilles;
    return i != FINI || Prochaine() != FINI;
}

/* Le programme de devant vient de recevoir cet événement : les autres ont eu
 * leur tour. assez : finir celle-ci, sans commencer une autre. Faux : fini */
Boolean ImagesSuite(const EventRecord *e, Boolean assez)
{
    Boolean la, trop, uni = true;
    long h;
    if (i == FINI) return !assez && Avancer();
    la = EstLa(f);
    trop = TickCount() - depuis > UNE;
    if (la && !trop) {
        if (e->what != nullEvent || TickCount() == vu) return true;
        vu = TickCount();
        if (!EmptyRgn(((WindowPeek)f->w)->updateRgn)) { calme = 0; return true; }
        h = Empreinte(&z, &f->cont, &uni);
        if (h != empreinte) { empreinte = h; calme = 0; return true; }
        if (++calme < (uni ? BLANCHE : CALME)) return true;
    }
    /* Trop long : elle dessine sans cesse (une horloge, un film), et l'image vaut mieux que rien ; ou elle n'a rien fait */
    Finie(la && (!trop || EmptyRgn(((WindowPeek)f->w)->updateRgn)));
    return !assez && Avancer();
}

void ImagesFin(void) { Finie(false); }           /* interrompu */
