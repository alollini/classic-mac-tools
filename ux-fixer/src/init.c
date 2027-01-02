/* UX fixer - INIT (PowerPC) : déplacement plein des fenêtres.
 *
 * Trois portes, posées au démarrage :
 *  - _DragWindow, que la plupart des applications appellent ;
 *  - _DragGrayRgn, quand on y tire une fenêtre entière (d4 ; d5 : la fenêtre
 *    est celle dont la région de structure est la région tirée) ;
 *  - d5 : le Finder, qui ne passe par aucune des deux (voir plus bas) ;
 *    d6 : son geste est mené ici, comme celui des autres applications, à
 *    60 images par seconde (d5 : 30, et le Finder à son propre rythme).
 *  - d8 : la photo de l'écran, pour les fenêtres du même programme que la
 *    fenêtre déplacée (voir « La photo »).
 *  - d9 : dans ShapeShiftShaver, c'est l'émulateur qui déplace l'image de
 *    la fenêtre (voir « L'hôte ») ; ailleurs, rien ne change.
 *  - d11 : les coins de l'écran, voir le bureau, Exposé (interne.h dit où).
 *
 * Chargement : la ressource 'INIT' est un « code accéléré » (en-tête Mixed
 * Mode + fragment PEF). Le Start Manager l'appelle comme du code 68k ; Mixed
 * Mode prépare le fragment (code dans la ressource, données dans le tas
 * système) et appelle Demarrer. On détache la ressource pour qu'elle reste
 * en mémoire après le démarrage.
 *
 * Règle d'or : au moindre doute, l'appel d'origine (le contour gris), et le
 * compteur de sa raison pour le tableau de bord. */
#include "interne.h"

/* Absents des Multiversal ; dans InterfaceLib (NewGestaltValue : Mac OS 8.5) */
extern pascal OSErr NewGestaltValue(OSType selector, long newValue);
#ifndef LMGetWindowList
extern pascal WindowRef LMGetWindowList(void);
#endif

/* Première fenêtre de la liste (WindowList). Multiversal : macro qui lit la
 * mémoire basse (0x9D6), comme le fait InterfaceLib ; l'asm vide empêche le
 * compilateur de raisonner sur une adresse si proche de zéro. */
WindowPeek PremiereFenetre(void)
{
#ifdef LMGetWindowList
    WindowPeek *a = (WindowPeek *)0x09D6;
    __asm__("" : "+r"(a));
    return *a;
#else
    return (WindowPeek)LMGetWindowList();
#endif
}

/* pascal void DragWindow(WindowRef, Point, const Rect *) : 3 paramètres de 4 octets.
 * pascal long DragGrayRgn(RgnHandle, Point, const Rect *, const Rect *, short,
 * DragGrayRgnUPP) : résultat 4 octets (0x30), 4+4+4+4 (0xC0, 0x300, 0xC00,
 * 0x3000), le short (2 << 14), la procédure (3 << 16).
 * pascal void PaintRgn(RgnHandle), et notre filtre d'événements : un
 * paramètre de 4 octets (0xC0). */
enum { INFO_DRAG = 0x0FC0, TRAP_DRAG = 0xA925,
       INFO_GRIS = 0x3BFF0, TRAP_GRIS = 0xA905,
       INFO_PAINT = 0x00C0, TRAP_PAINT = 0xA8D3,
       INFO_FILTRE = 0x00C0,
       INFO_TACHE = 0x9802 };           /* VBL : pascal void (VBLTaskPtr en A0) */

Fiche fiche;                         /* dans les données du fragment (tas système) */
static UniversalProcPtr ancien;      /* DragWindow d'origine */
static UniversalProcPtr ancienGris;  /* DragGrayRgn d'origine */
static UniversalProcPtr ancienPaint; /* PaintRgn d'origine */
Boolean enCours;                     /* notre déplacement, ou un contour d'origine en cours */

Boolean ToucheTenue(short code)
{
    unsigned char km[16];                 /* KeyMap : 128 touches, 1 bit chacune */
    GetKeys((void *)km);
    return (km[code >> 3] >> (code & 7)) & 1;
}

static Boolean DansTasSysteme(const void *p)
{
    THz z = SystemZone();
    return (Ptr)p > (Ptr)z && (Ptr)p < z->bkLim;
}

Boolean Existe(WindowRef w)                      /* encore dans la liste des fenêtres */
{
    WindowPeek p;
    for (p = PremiereFenetre(); p; p = p->nextWindow)
        if ((WindowRef)p == w) return true;
    return false;
}

/* Une fenêtre visible devant w la touche (palette de XPress...) : des
 * morceaux de w jamais dessinés apparaîtraient vides en glissant de
 * dessous. Une fenêtre absente de la liste n'est pas cachée.
 * d4 : le bord de l'écran ne compte plus (demande d'Alex) ; ce qui était
 * hors de l'écran revient vide jusqu'au relâchement. */
static Boolean Cachee(WindowPeek w)
{
    RgnHandle r = NewRgn();
    WindowPeek p;
    Boolean touche = false;
    if (!r) return true;
    for (p = PremiereFenetre(); !touche && p && p != w; p = p->nextWindow)
        if (p->visible) {
            SectRgn(w->strucRgn, p->strucRgn, r);
            touche = !EmptyRgn(r);
        }
    DisposeRgn(r);
    return touche;
}

/* Application en cours : son nom (ou vide) et sa signature (ou 0) */
static OSType Courante(ProcessSerialNumber *psn, StringPtr nom)
{
    ProcessInfoRec info;
    if (nom) nom[0] = 0;
    if (GetCurrentProcess(psn)) return 0;
    info.processInfoLength = sizeof(info);
    info.processName = nom;
    info.processAppSpec = NULL;
    if (GetProcessInformation(psn, &info)) {
        if (nom) nom[0] = 0;
        return 0;
    }
    return info.processSignature;
}

static Boolean ApplicationExclue(void)
{
    ProcessSerialNumber psn;
    Str255 nom;
    if (fiche.r.exclues[0] == 0) return false;
    Courante(&psn, nom);
    if (nom[0] == 0) return true;                        /* doute : exclue */
    return NomExclu(nom, fiche.r.exclues);
}

/* -1 : déplacement plein possible ; sinon la raison du contour */
static short Raison(WindowRef w)
{
    WindowPeek p = (WindowPeek)w;
    if (!w || !p->visible || !p->hilited) return R_FOND;   /* fenêtre active seulement */
    if (ToucheTenue(0x37)) return R_COMMANDE;               /* Commande : contour habituel */
    if (ApplicationExclue()) return R_EXCLUE;
    if (Cachee(p)) return R_CACHEE;
    return -1;
}

static void Contour(short raison)                /* compte un contour, et pourquoi */
{
    ProcessSerialNumber psn;
    Str255 nom;
    short i;
    fiche.contours++;
    if (raison < 0 || raison >= R_NB) return;
    fiche.raisons[raison]++;
    Courante(&psn, nom);
    if (nom[0] > 31) nom[0] = 31;
    for (i = 0; i <= nom[0]; i++) fiche.dernier[i] = nom[i];
}

/* Souris en coordonnées globales : le port du Window Manager a son origine
 * en haut à gauche de l'écran principal. */
void Souris(Point *pt)
{
    GrafPtr garde, wm;
    GetPort(&garde);
    GetWMgrPort(&wm);
    SetPort(wm);
    GetMouse(pt);
    SetPort(garde);
}

/* Attend que TickCount atteigne t. Case « Redessiner » : WaitNextEvent sans
 * aucun événement pour nous (masque 0 : rien n'est retiré de la file, le
 * relâchement du bouton reste à l'application). Les AUTRES applications
 * tournent alors : leurs animations continuent, leurs fenêtres découvertes
 * se redessinent. Celle dont on déplace la fenêtre ne peut pas : elle
 * attend la fin de son appel (DragWindow...), comme sous Mac OS 9 nu.
 * Sinon : on surveille Ticks, comme le contour d'origine (DragGrayRgn)
 * surveille la souris. */
/* d9 : l'hôte, s'il mène ce geste (voir « L'hôte », plus bas) */
enum { HT_RECTS = 32 };
static HoteProc brut;                  /* fonction de ShapeShiftShaver, ou NULL */
static struct {
    Boolean actif;                     /* l'hôte montre l'image, la fenêtre est hors écran */
    WindowRef w;
    Point o;                           /* origine de la fenêtre au début (MoveWindow) */
    short dx, dy;                      /* dernier décalage montré */
    Rect struc[HT_RECTS], cont[HT_RECTS];  /* structure et contenu, à la place de départ */
    short nStruc, nCont;
    RgnHandle tmp, maj;                /* travail ; mises à jour déjà dues au début */
} ht;

static Boolean dansWNE;                /* notre WaitNextEvent : le filtre se tait */
static Boolean ceder;                  /* ce geste-ci laisse tourner les autres */
static long pauses;                    /* WaitNextEvent de ce geste */

/* d7 : décidé une fois par geste. On ne cède la main que là où une
 * application le ferait elle-même : au premier plan, avec de la pile.
 * (Une application qui appelle DragWindow ne s'attend pas à ce que
 * d'autres tournent ; au moindre doute on ne cède pas, le geste reste
 * plein, seules les animations attendent.) */
static void Debut(void)
{
    ProcessSerialNumber moi, devant;
    pauses = 0;
    ceder = fiche.r.redessiner && !fiche.classic
        && StackSpace() >= 16384
        && GetCurrentProcess(&moi) == noErr && GetFrontProcess(&devant) == noErr
        && MemePsn(&moi, &devant);
}

static void Attendre(unsigned long t)
{
    EventRecord ev;
    while ((long)(TickCount() - t) < 0) {
        if (ceder) {
            dansWNE = true;
            WaitNextEvent(0, &ev, 0, NULL);   /* 0 : ne pas dormir au-delà du rendez-vous */
            dansWNE = false;
            pauses++;
        } else if (ht.actif) {
            hote(H_ATTEND, 0, 0, 0, 0);       /* d9 : le processeur émulé se repose */
        }
    }
}

/* ---------------------------------------------------------------------------
 * La photo (d8, case « Redessiner »). Le programme dont on déplace la
 * fenêtre attend la fin du geste : il ne peut pas redessiner ses autres
 * fenêtres (pour le Finder : ses fenêtres et le bureau) que le geste
 * découvre. Idée du fil ShapeShiftShaver : au début du geste, une photo
 * de l'écran ; à chaque pas, ce que la fenêtre découvre de ces fenêtres-là
 * est recopié depuis la photo. Elles ne changent pas pendant le geste
 * (leur programme attend) : la photo est exacte.
 *  - « memes » : le contenu visible, au début, des autres fenêtres du
 *    programme (WindowList ne contient que les siennes ; visRgn tient
 *    compte de tout ce qui les couvre, la fenêtre déplacée comprise). Ce
 *    que la fenêtre couvrait au départ n'y est donc pas : Mac OS y remet
 *    cadres et fond, le programme le complète au relâchement.
 *  - Les fenêtres des autres programmes ne sont jamais servies par la
 *    photo : ils se redessinent pendant les pauses.
 *  - Rien n'est validé : au relâchement le programme redessine tout,
 *    comme d'habitude. La photo n'est qu'un affichage provisoire.
 *  - Photo à la profondeur de l'écran (aller-retour exact), en mémoire
 *    temporaire, rendue à la fin du geste. Pas de mémoire : pas de photo,
 *    le geste est celui de d7.
 *  - Notre propre port sur l'écran principal : celui du Window Manager
 *    reste intact. Un second écran n'est pas servi.
 * ------------------------------------------------------------------------- */
enum { PH_RECTS = 24 };

static struct {
    GWorldPtr gw;              /* NULL : pas de photo pour ce geste */
    PixMapHandle pm;           /* ses pixels, verrouillés pendant le geste */
    CGrafPort port;            /* notre port sur l'écran */
    RgnHandle memes;           /* ce que la photo peut servir */
    RgnHandle avant, r;        /* structure avant le pas ; travail */
    long pas;
} ph;

static void PhotoRegions(Boolean creer)
{
    if (creer) {
        ph.memes = NewRgn(); ph.avant = NewRgn(); ph.r = NewRgn();
        if (ph.memes && ph.avant && ph.r) return;
    }
    if (ph.memes) DisposeRgn(ph.memes);
    if (ph.avant) DisposeRgn(ph.avant);
    if (ph.r) DisposeRgn(ph.r);
    ph.memes = ph.avant = ph.r = NULL;
}

static void PhotoDebut(WindowRef w)
{
    GrafPtr garde;
    WindowPeek x;
    Rect ecran;
    Point z;

    fiche.photos = -1;
    ph.pas = 0;
    if (ph.gw || !fiche.r.redessiner || fiche.classic || StackSpace() < 16384) return;
    /* OpenCPort prend l'écran courant : si le programme dessinait hors écran
     * (son propre GDevice), ce ne serait pas l'écran. Alors pas de photo. */
    if (GetGDevice() != GetMainDevice()) return;
    PhotoRegions(true);
    if (!ph.memes) return;
    GetPort(&garde);
    for (x = PremiereFenetre(); x; x = x->nextWindow) {
        if ((WindowRef)x == w || !x->visible) continue;
        SetPort((GrafPtr)x);
        z.h = z.v = 0;
        LocalToGlobal(&z);
        CopyRgn(((GrafPtr)x)->visRgn, ph.r);
        OffsetRgn(ph.r, z.h, z.v);
        UnionRgn(ph.memes, ph.r, ph.memes);
    }
    if (EmptyRgn(ph.memes)) {                        /* rien du même programme n'est visible */
        SetPort(garde);
        PhotoRegions(false);
        return;
    }
    OpenCPort(&ph.port);                             /* devient le port courant */
    ecran = ph.port.portRect;
    if (NewGWorld(&ph.gw, 0, &ecran, NULL, NULL, noNewDevice | useTempMem) != noErr) ph.gw = NULL;
    if (ph.gw) {
        ph.pm = GetGWorldPixMap(ph.gw);
        if (!ph.pm || !LockPixels(ph.pm)) {
            DisposeGWorld(ph.gw);
            ph.gw = NULL;
        }
    }
    if (ph.gw) {
        z.h = z.v = 0;
        ShieldCursor(&ecran, z);                     /* pas de pointeur dans la photo */
        CopyBits(&((GrafPtr)&ph.port)->portBits, (BitMap *)*ph.pm, &ecran, &ecran, srcCopy, NULL);
        ShowCursor();
        fiche.photos = 0;
    } else {
        CloseCPort(&ph.port);
        PhotoRegions(false);
    }
    SetPort(garde);
}

/* Après un pas : ce que la fenêtre vient de découvrir des fenêtres du même
 * programme revient de la photo, rectangle par rectangle. */
static void PhotoPas(WindowRef w)
{
    Rect rc[PH_RECTS], bb;
    GrafPtr garde;
    BitMap *src, *dst;
    short n, i;

    DiffRgn(ph.avant, ((WindowPeek)w)->strucRgn, ph.r);
    SectRgn(ph.r, ph.memes, ph.r);
    if (EmptyRgn(ph.r)) return;
    GetPort(&garde);
    SetPort((GrafPtr)&ph.port);
    n = RectsRegion((const short *)*ph.r, rc, PH_RECTS);   /* lu d'un coup : rien ne bouge en mémoire */
    src = (BitMap *)*ph.pm;
    dst = &((GrafPtr)&ph.port)->portBits;
    if (n >= 0) {
        for (i = 0; i < n; i++) CopyBits(src, dst, &rc[i], &rc[i], srcCopy, NULL);
    } else {                                         /* trop morcelé : la région sert de découpe */
        bb = (**ph.r).rgnBBox;
        SetClip(ph.r);
        CopyBits(src, dst, &bb, &bb, srcCopy, NULL);
        ClipRect(&ph.port.portRect);
    }
    SetPort(garde);
    ph.pas++;
}

static void PhotoFin(void)
{
    if (!ph.gw) return;
    fiche.photos = ph.pas;
    UnlockPixels(ph.pm);
    DisposeGWorld(ph.gw);
    ph.gw = NULL;
    CloseCPort(&ph.port);
    PhotoRegions(false);
}

/* ---------------------------------------------------------------------------
 * L'hôte (d9). Dans ShapeShiftShaver, déplacer une fenêtre n'a pas besoin de
 * Mac OS : l'émulateur peut montrer l'image de la fenêtre où l'on veut,
 * par-dessus l'écran du Mac, avec la carte graphique de la machine hôte.
 *  1. Début : on lui donne les rectangles de la fenêtre ; il en garde
 *     l'image et la montre à la même place. Puis la vraie fenêtre part hors
 *     écran, une seule fois : Mac OS redessine ce qu'elle couvrait.
 *  2. Pendant le geste : un décalage par tick. Mac OS ne fait rien.
 *  3. Fin : la vraie fenêtre revient à l'arrivée ; l'hôte recopie l'image du
 *     contenu dans l'écran du Mac et retire la sienne. Les pixels sont ceux
 *     qu'un MoveWindow ordinaire aurait gardés : le contenu est donc validé
 *     (sauf ce qui attendait déjà une mise à jour au début), et le programme
 *     n'a rien à redessiner.
 * Conditions, sinon le geste est celui de d8 (compteur « refus ») : fenêtre
 * entière sur l'écran principal, sous la barre des menus, contenu
 * entièrement visible, au plus 32 rectangles, hôte d'accord.
 * Si l'hôte ne répond plus en cours de geste, la vraie fenêtre revient et
 * le geste continue comme en d8.
 * Sur un vrai Mac, le sélecteur Gestalt n'existe pas : rien de tout cela.
 * ------------------------------------------------------------------------- */
short HauteurMenus(void) { return *Basse(0x0BAA); }  /* MBarHeight */

/* La fonction de l'hôte est posée par lui après les extensions : cherchée au
 * premier besoin, puis, tant qu'elle manque, toutes les 5 s au plus. */
long Hote(void)
{
    static unsigned long essai;
    long v = 0;
    if (!brut && !fiche.classic && (essai == 0 || TickCount() - essai >= 300)) {
        essai = TickCount() | 1;
        if (Gestalt(UX_HOTE, &v) == noErr && v != 0) {
            brut = (HoteProc)v;
            fiche.hote = hote(H_VERSION, 0, 0, 0, 0);
        }
    }
    return fiche.hote;
}

/* Toute demande à l'hôte passe ici (d12). Dans ShapeShiftShaver r76 à r79,
 * DEBUT et COPIE font passer un instant Mac OS (son pointeur) et perdent les
 * registres du programme 68k qui nous a appelés : l'émulateur 68k les tient
 * dans ses données, à partir de 68FFF740 (D0 à D7, A0 à A6, puis l'état du
 * DR). C'est ce qui faisait planter d11 : notre filtre est appelé par le
 * Process Manager, qui est en 68k. On les garde donc, et on les remet. */
long hote(long op, long a, long b, long c, long d)
{
    enum { MOTS = 32 };
    volatile long *la = (volatile long *)0x68FFF740;
    long garde[MOTS], r;
    short i;
    if (!brut) return -1;
    for (i = 0; i < MOTS; i++) garde[i] = la[i];
    r = brut(op, a, b, c, d);
    for (i = 0; i < MOTS; i++) la[i] = garde[i];
    return r;
}

static void HoteRegions(Boolean creer)
{
    if (creer) {
        ht.tmp = NewRgn(); ht.maj = NewRgn();
        if (ht.tmp && ht.maj) return;
    }
    if (ht.tmp) DisposeRgn(ht.tmp);
    if (ht.maj) DisposeRgn(ht.maj);
    ht.tmp = ht.maj = NULL;
}

static Boolean HoteRefus(short raison)
{
    fiche.refus++;
    fiche.raisonRefus = raison;
    HoteRegions(false);
    return false;
}

/* Le contenu de w, en coordonnées locales, dans ht.tmp ; rend vrai s'il est
 * entièrement visible. z : (0, 0) local en global. Le port courant est rendu. */
static Boolean ContenuVisible(WindowRef w, Point *z)
{
    GrafPtr garde;
    GetPort(&garde);
    SetPort(w);
    z->h = z->v = 0;
    LocalToGlobal(z);
    SetPort(garde);
    CopyRgn(((WindowPeek)w)->contRgn, ht.tmp);
    OffsetRgn(ht.tmp, -z->h, -z->v);
    return EqualRgn(ht.tmp, w->visRgn);
}

static Boolean HoteDebut(WindowRef w, Point o)
{
    WindowPeek x = (WindowPeek)w;
    Rect bb, ecran;
    Point z;
    long v;

    ht.actif = false;
    fiche.photos = -1;
    if (!fiche.r.hote || Hote() < 1) return false;

    bb = (**x->strucRgn).rgnBBox;
    ecran = (**GetMainDevice()).gdRect;
    if (GetGDevice() != GetMainDevice() || bb.left < ecran.left || bb.right > ecran.right
        || bb.bottom > ecran.bottom || bb.top < ecran.top + HauteurMenus())
        return HoteRefus(H_REFUS_ECRAN);
    HoteRegions(true);
    if (!ht.tmp) return HoteRefus(H_REFUS_FORME);
    if (!ContenuVisible(w, &z)) return HoteRefus(H_REFUS_COUVERTE);
    ht.nStruc = RectsRegion((const short *)*x->strucRgn, ht.struc, HT_RECTS);
    ht.nCont = RectsRegion((const short *)*x->contRgn, ht.cont, HT_RECTS);
    if (ht.nStruc <= 0 || ht.nCont < 0) return HoteRefus(H_REFUS_FORME);   /* nCont 0 : fenêtre enroulée (d10) */
    CopyRgn(x->updateRgn, ht.maj);                   /* en global, comme elle est tenue */
    /* d10 : l'hôte lit et écrit l'écran sans passer par QuickDraw, qui ne peut
     * donc pas écarter le pointeur dessiné par Mac OS. Sans HideCursor, il
     * serait pris dans l'image. */
    HideCursor();
    v = hote(H_DEBUT, ht.nStruc, (long)ht.struc, 0, 0);
    ShowCursor();
    if (v < 0) return HoteRefus(H_REFUS_HOTE);

    ht.actif = true;
    ht.w = w;
    ht.o = o;
    ht.dx = ht.dy = 0;
    MoveWindow(w, o.h, o.v + HT_LOIN, false);        /* l'image de l'hôte la remplace à l'écran */
    fiche.hotes++;
    return true;
}

/* L'hôte ne répond plus (image retirée par sa garde, mode d'écran changé...) :
 * la vraie fenêtre revient où l'image était ; son programme la redessinera. */
static Boolean HoteBouge(void)
{
    if (hote(H_BOUGE, ht.dx, ht.dy, 0, 0) >= 0) return true;
    ht.actif = false;
    hote(H_FIN, 0, 0, 0, 0);
    MoveWindow(ht.w, ht.o.h + ht.dx, ht.o.v + ht.dy, false);
    HoteRegions(false);
    return false;
}

/* Fin du geste : la vraie fenêtre à (rx, ry) de son départ, avec ses pixels. */
static void HoteFin(short rx, short ry, short tenir)
{
    GrafPtr garde;
    Boolean copie = false;
    Point z;

    if (!ht.actif) return;
    ht.actif = false;
    MoveWindow(ht.w, ht.o.h + rx, ht.o.v + ry, false);   /* cadre redessiné, contenu effacé, sous l'image */
    if (ht.nCont > 0 && ContenuVisible(ht.w, &z)) {
        /* d10 : pointeur écarté pendant la copie. Sinon Mac OS remettrait
         * ensuite, sous lui, les pixels d'avant (d9 : un « f » à moitié
         * effacé sur la copie d'écran d'Alex). */
        HideCursor();
        copie = hote(H_COPIE, rx, ry, ht.nCont, (long)ht.cont) >= 0;
        ShowCursor();
    }
    if (copie) {
        OffsetRgn(ht.maj, rx - z.h, ry - z.v);       /* ce qui était dû au début, à sa nouvelle place, en local */
        DiffRgn(ht.tmp, ht.maj, ht.tmp);
        GetPort(&garde);
        SetPort(ht.w);
        ValidRgn(ht.tmp);
        SetPort(garde);
    }
    hote(H_FIN, tenir, 0, 0, 0);
    HoteRegions(false);
}

/* Une étape : MoveWindow copie les pixels de la fenêtre (CopyBits, natif) et
 * fait redessiner cadres et bureau dans la zone découverte.
 * Si un jour la copie limite (mesure sur G4 à l'appui), c'est ici qu'un
 * copieur AltiVec prendrait la place de la copie faite par MoveWindow. */
static Boolean HoteBouge(void);

static void Deplacer(WindowRef w, short h, short v)
{
    if (ht.actif) {                                  /* d9 : seule l'image bouge */
        ht.dx = h - ht.o.h;
        ht.dy = v - ht.o.v;
        if (HoteBouge()) return;                     /* sinon l'hôte a lâché : */
    }                                                /* la vraie fenêtre vient ici */
    if (ph.gw) CopyRgn(((WindowPeek)w)->strucRgn, ph.avant);
    MoveWindow(w, h, v, false);
    if (ph.gw) PhotoPas(w);
}

/* Coin haut-gauche du portRect, en global : exactement ce que MoveWindow
 * attend (d4 ; d3 prenait le cadre du contenu, égal chez les fenêtres
 * ordinaires, mais rien ne l'oblige). */
Point Origine(WindowRef w)
{
    GrafPtr garde;
    Point o;
    GetPort(&garde);
    SetPort(w);
    o.h = w->portRect.left;
    o.v = w->portRect.top;
    LocalToGlobal(&o);
    SetPort(garde);
    return o;
}

static void Borner(Point *p, const Rect *b)
{
    if (p->h < b->left) p->h = b->left;
    if (p->h > b->right - 1) p->h = b->right - 1;
    if (p->v < b->top) p->v = b->top;
    if (p->v > b->bottom - 1) p->v = b->bottom - 1;
}

/* Une étape commence juste après un changement de Ticks (VBL) : dans
 * ShapeShiftShaver l'écran est montré à chaque VBL, une étape courte n'y est
 * jamais vue à moitié. Rend le premier rendez-vous. */
static unsigned long Caler(void)
{
    unsigned long t = TickCount();
    while (TickCount() == t && StillDown()) ;
    return TickCount();
}

/* Un rendez-vous par tick : 60 images/s, le rythme de l'écran et de la
 * souris (d5 : un tick sur deux, moins fluide que Power Windows d'après
 * l'essai d'Alex). En retard : tick suivant. */
static void Suivant(unsigned long *prochain)
{
    unsigned long t;
    if (ht.actif) HoteBouge();                       /* d9 : signe de vie à chaque tick */
    *prochain += 1;
    t = TickCount();
    if ((long)(*prochain - t) <= 0) *prochain = t + 1;
    Attendre(*prochain);
}

/* Rythme du dernier geste, pour le tableau de bord : images montrées et
 * durée en ticks. Moins de 60 images par seconde en bougeant sans arrêt :
 * c'est la copie des pixels (MoveWindow) qui limite. */
static void Mesure(long images, unsigned long depart)
{
    fiche.images = images;
    fiche.ticks = TickCount() - depart;
    fiche.pauses = pauses;
}

/* Portes DragWindow et Finder : la fenêtre suit la souris, puis reste où on
 * la lâche. bornes : NULL pour le Finder (il pose lui-même la fenêtre à la
 * fin, avec ses propres limites). */
static void Glisser(WindowRef w, Point debut, const Rect *bornes)
{
    Point o = Origine(w), der = debut, p;
    unsigned long prochain, depart;
    long images = 0;

    Debut();
    if (!HoteDebut(w, o)) PhotoDebut(w);
    depart = prochain = Caler();

    while (StillDown()) {
        Souris(&p);
        if (bornes) Borner(&p, bornes);
        if (p.h != der.h || p.v != der.v) {
            Deplacer(w, o.h + p.h - debut.h, o.v + p.v - debut.v);
            der = p;
            images++;
        }
        Suivant(&prochain);
    }
    Souris(&p);                                      /* position du relâchement */
    if (bornes) Borner(&p, bornes);
    if (p.h != der.h || p.v != der.v)
        Deplacer(w, o.h + p.h - debut.h, o.v + p.v - debut.v);
    HoteFin(ht.dx, ht.dy, 0);                        /* la vraie fenêtre revient là où est l'image */
    PhotoFin();
    Mesure(images, depart);
}

/* Porte DragGrayRgn : même geste, mais c'est le demandeur qui déplace la
 * fenêtre avec le décalage rendu. On la remet donc à sa place de départ
 * juste après un changement de Ticks : son MoveWindow suit dans le même
 * tick, et l'écran ne montre que la place finale. */
static long GlisserGris(WindowRef w, Point debut, const Rect *limite, const Rect *marge)
{
    Point o = Origine(w), der = debut, p, q;
    Boolean dedans = true;
    unsigned long t, prochain, depart;
    long images = 0;

    Debut();
    if (!HoteDebut(w, o)) PhotoDebut(w);
    depart = prochain = Caler();

    while (StillDown()) {
        Souris(&p);
        q = Cible(p, debut, limite, marge, &dedans);    /* hors de marge : retour au départ */
        if (q.h != der.h || q.v != der.v) {
            Deplacer(w, o.h + q.h - debut.h, o.v + q.v - debut.v);
            der = q;
            images++;
        }
        Suivant(&prochain);
    }
    Mesure(images, depart);
    Souris(&p);
    q = Cible(p, debut, limite, marge, &dedans);
    if (ht.actif) {
        /* d9 : la vraie fenêtre revient à sa place de départ, avec ses
         * pixels ; l'image reste affichée à l'arrivée le temps que le
         * demandeur y déplace la fenêtre (3 ticks au plus). */
        t = TickCount();
        while (TickCount() == t) ;
        HoteFin(0, 0, 3);
    } else if (der.h != debut.h || der.v != debut.v) {
        t = TickCount();
        while (TickCount() == t) ;
        Deplacer(w, o.h, o.v);
    }
    PhotoFin();
    return Decalage(q, debut, dedans);
}

/* ---------------------------------------------------------------------------
 * Le Finder (d5). Celui de Mac OS 9 déplace ses fenêtres lui-même : ni
 * DragWindow ni DragGrayRgn (d4 n'en voyait aucune). Il dessine son contour
 * gris avec PaintRgn, en mode notPatXor et motif gris, dans le port du
 * Window Manager. Appris en étudiant Power Windows 2.4.5 (Greg Landweber),
 * qui le repère ainsi ; ce code-ci est le nôtre.
 *  1. Filtre d'événements (jGNEFilter) : un clic dans une barre de titre
 *     « arme » cette fenêtre et note le point du clic.
 *  2. PaintRgn : au premier contour gris du Finder après ce clic, bouton
 *     tenu, on décide (mêmes raisons qu'aux autres portes). Si c'est plein,
 *     d6 : on mène le geste ici même, avant de lui rendre la main, avec la
 *     boucle des autres portes (Glisser) ; le Finder attend dans son appel.
 *     Bouton relâché, il reprend, lit la souris et pose la fenêtre : là où
 *     elle est déjà. (Power Windows fait de même, sans surveiller
 *     MoveWindow : c'est donc bien ainsi que le Finder finit. d5 déplaçait
 *     la fenêtre à chaque contour du Finder, à son rythme : saccadé.)
 *  3. Ensuite on tait ses contours gris jusqu'au clic suivant (il efface le
 *     dernier en relâchant : effacer un contour jamais dessiné en
 *     laisserait un).
 * ------------------------------------------------------------------------- */
enum { LIBRE, ARME, SUIVI };

static short geste = LIBRE;
static WindowRef geFenetre;            /* ARME : fenêtre cliquée */
static Point geClic;                   /* ARME : point du clic, global */
static ProcessSerialNumber gePsn;      /* SUIVI : le Finder (ses contours sont tus) */

Boolean MemePsn(const ProcessSerialNumber *a, const ProcessSerialNumber *b)
{
    return a->highLongOfPSN == b->highLongOfPSN && a->lowLongOfPSN == b->lowLongOfPSN;
}

/* Appelé (par le relais 68k ci-dessous) pour chaque événement que GetNextEvent
 * ou WaitNextEvent rend, dans toutes les applications. Un clic finit le
 * geste précédent. Les événements vides, les plus nombreux, ne coûtent que
 * ces quelques tests. */
static pascal void Filtre(EventRecord *e)
{
    WindowRef w = NULL;
    if (!e || dansWNE) return;
    if (e->what != nullEvent || coins.demande || coins.reveil || coins.photo || bureauOuvert
        || coins.clique || coins.a5 != A5()) Passage(e);    /* d11 ; autre programme (d12) */
    if (e->what != mouseDown) return;
    if ((e->modifiers & 0x1000) && fiche.panneau && FrontWindow() == fiche.panneau) {
        GrafPtr garde;                 /* d12 : Contrôle-clic dans la zone de texte du tableau de bord */
        Point p = e->where;
        GetPort(&garde);
        SetPort(fiche.panneau);
        GlobalToLocal(&p);
        SetPort(garde);
        if (PtInRect(p, &fiche.zone)) {
            fiche.clic = e->where;     /* il ouvrira son menu à l'événement vide que voici, bouton encore enfoncé */
            Avaler(e);
            return;
        }
    }
    geste = LIBRE;
    if (enCours || !fiche.r.plein) return;
    if (FindWindow(e->where, &w) == inDrag && w) {
        geste = ARME;
        geFenetre = w;
        geClic = e->where;
    }
}

/* Relais 68k du filtre : la mémoire basse jGNEFilter (0x29A) attend du code
 * 68k, appelé avec A1 = l'événement, et qui doit tout préserver puis passer
 * la main au filtre précédent. Assemblé à la main ; essayé tel quel dans un
 * 68040 émulé (tests/essai_filtre.py). Les deux derniers mots longs sont
 * remplis au démarrage. */
static const unsigned short RELAIS[18] = {
    0x48E7, 0xFFFE,      /*  0  movem.l d0-d7/a0-a6,-(sp)  : tous (d12)       */
    0x2F09,              /*  4  move.l  a1,-(sp)       : l'événement          */
    0x207A, 0x0014,      /*  6  movea.l filtre(pc),a0                         */
    0x4E90,              /* 10  jsr     (a0)           : Mixed Mode -> Filtre */
    0x4CDF, 0x7FFF,      /* 12  movem.l (sp)+,d0-d7/a0-a6                     */
    0x2F3A, 0x000E,      /* 16  move.l  precedent(pc),-(sp)                   */
    0x6604,              /* 20  bne.s   26                                    */
    0x588F,              /* 22  addq.l  #4,sp          : pas de précédent     */
    0x4E75,              /* 24  rts                                           */
    0x4E75,              /* 26  rts                    : vers le précédent    */
    0, 0,                /* 28  filtre    : notre descripteur (UPP)           */
    0, 0                 /* 32  precedent : le filtre d'avant, ou 0           */
};

/* Mémoire basse jGNEFilter : adresse paire, pas multiple de 4 : en deux mots */
static unsigned short *Vecteur(void)
{
    unsigned short *a = (unsigned short *)0x029A;
    __asm__("" : "+r"(a));
    return a;
}

static Boolean PortGestion(GrafPtr p)            /* port du Window Manager (N&B ou couleur) */
{
    GrafPtr wm;
    CGrafPtr cwm;
    GetWMgrPort(&wm);
    GetCWMgrPort(&cwm);
    return p == wm || p == (GrafPtr)cwm;
}

static Boolean Gris(const Pattern *m)            /* motif gris : AA 55 AA 55... */
{
    short i;
    for (i = 0; i < 8; i++)
        if (m->pat[i] != ((i & 1) ? 0x55 : 0xAA)) return false;
    return true;
}

/* Le crayon d'un contour gris : notPatXor, motif gris (port N&B ou couleur) */
static Boolean CrayonContour(GrafPtr p)
{
    PenState ps;
    PixPatHandle pp;
    GetPenState(&ps);
    if (ps.pnMode != notPatXor) return false;
    if (Gris(&ps.pnPat)) return true;
    if (!(((CGrafPtr)p)->portVersion & 0xC000)) return false;
    pp = ((CGrafPtr)p)->pnPixPat;                /* port couleur : motif du pnPixPat */
    return pp && *pp && (**pp).patType == 0 && Gris(&(**pp).pat1Data);
}

/* Le geste du Finder, mené ici (d6). Port, crayon et découpe du Finder
 * sont rendus tels quels : il est au milieu de son dessin. */
static void MenerFinder(WindowRef w)
{
    GrafPtr port;
    PenState ps;
    RgnHandle clip;
    GetPort(&port);
    GetPenState(&ps);
    clip = NewRgn();
    if (clip) GetClip(clip);
    PenNormal();
    enCours = true;
    Glisser(w, geClic, NULL);
    enCours = false;
    SetPort(port);
    if (clip) {
        SetClip(clip);
        DisposeRgn(clip);
    }
    SetPenState(&ps);
}

static pascal void NouveauPaintRgn(RgnHandle rgn)
{
    GrafPtr port;
    ProcessSerialNumber psn;
    WindowRef w;
    short raison;
    if (geste != LIBRE && !enCours && rgn && *rgn) {     /* rare : juste après un clic */
        GetPort(&port);
        if (port && PortGestion(port) && CrayonContour(port)) {
            if (geste == ARME) {                         /* premier contour : on décide */
                w = geFenetre;
                geste = LIBRE;
                if (Button() && Existe(w) && Courante(&psn, NULL) == 'MACS') {
                    raison = Raison(w);
                    if (raison < 0 && !MemeTaille(&(**rgn).rgnBBox,
                                                  &(**((WindowPeek)w)->strucRgn).rgnBBox))
                        raison = R_FORME;
                    if (raison < 0) {
                        geste = SUIVI;
                        gePsn = psn;
                        fiche.pleins++;
                        fiche.finder++;
                        MenerFinder(w);
                        return;                          /* son contour n'est pas dessiné */
                    }
                    Contour(raison);
                }
            } else if (geste == SUIVI && GetCurrentProcess(&psn) == noErr
                       && MemePsn(&psn, &gePsn)) {
                return;                                  /* contour tu jusqu'au clic suivant */
            }
        }
    }
    CallUniversalProc(ancienPaint, INFO_PAINT, rgn);
}

/* ------------------------------------------------------------------------- */

/* Le point arrive de Mixed Mode comme un mot de 32 bits (v puis h) : on le
 * reçoit et on le rend tel quel, sans dépendre de la façon dont le
 * compilateur passe une petite structure. */
typedef union { long mot; Point pt; } PointMot;

static pascal void NouveauDragWindow(WindowRef w, long debut, const Rect *bornes)
{
    PointMot d;
    short raison = enCours || !fiche.r.plein ? R_NB : Raison(w);   /* R_NB : sans raison à compter */
    Boolean garde = enCours;
    d.mot = debut;
    geste = LIBRE;                     /* ce clic est pris ici, pas par la porte du Finder */
    if (raison < 0) {
        enCours = true;
        fiche.pleins++;
        Glisser(w, d.pt, bornes);
        /* comme DragWindow (sans Commande) : la fenêtre devient la première si
         * elle ne l'est pas (palettes d'une application, devant mais à côté) */
        if (w != FrontWindow()) SelectWindow(w);
        enCours = garde;
        return;
    }
    Contour(raison);
    enCours = true;                    /* il appelle DragGrayRgn : le laisser faire son contour */
    CallUniversalProc(ancien, INFO_DRAG, w, debut, bornes);
    enCours = garde;
}

/* La fenêtre dont rgn est la région de structure. La région et le point
 * sont alors dans ses coordonnées : globales. (d4 passait le point en
 * global par le port courant, puis FindWindow : rien ne prouve que le
 * demandeur règle le port.) */
static WindowRef ParRegion(RgnHandle rgn)
{
    WindowPeek p;
    for (p = PremiereFenetre(); p; p = p->nextWindow)
        if (p->visible && p->strucRgn && EqualRgn(rgn, p->strucRgn))
            return (WindowRef)p;
    return NULL;
}

static pascal long NouveauDragGrayRgn(RgnHandle rgn, long debut, const Rect *limite,
                                      const Rect *marge, short axe, UniversalProcPtr action)
{
    PointMot d;
    WindowRef w;
    short raison;
    long r;
    Boolean garde = enCours;
    d.mot = debut;
    if (!enCours && fiche.r.plein && rgn && *rgn && limite && marge) {
        fiche.grisVus++;
        w = ParRegion(rgn);
        if (!w) fiche.grisSans++;                        /* autre chose qu'une fenêtre */
        else {
            geste = LIBRE;
            raison = Raison(w);
            if (raison < 0 && action) raison = R_ACTION; /* ce qu'il ferait pendant le geste : inconnu */
            if (raison < 0 && axe != 0) raison = R_AXE;
            if (raison < 0) {
                enCours = true;
                fiche.pleins++;
                fiche.gris++;
                r = GlisserGris(w, d.pt, limite, marge);
                enCours = false;
                return r;
            }
            Contour(raison);
        }
    }
    enCours = true;                    /* contour d'origine : la porte PaintRgn n'y touche pas */
    r = CallUniversalProc(ancienGris, INFO_GRIS, rgn, debut, limite, marge, axe, action);
    enCours = garde;
    return r;
}

/* Appelé une fois au démarrage (point d'entrée du fragment de l'INIT) */
/* d13 : Power Windows remplace les mêmes appels. L'installeur le coupe ; posé à
 * la main à côté de lui, UX fixer s'abstient, et le tableau de bord dit pourquoi.
 * Reconnu à son créateur, ou à son nom ; ce que coupe le Gestionnaire
 * d'extensions est dans un autre dossier, donc ne compte pas. */
static Boolean PowerWindowsLa(void)
{
    static const OSType ou[2] = { 'ctrl', 'extn' };
    static const char nom[] = "Power Windows";
    CInfoPBRec c;
    Str63 n;
    short k, i, j, vol;
    long dossier;
    for (k = 0; k < 2; k++) {
        if (FindFolder(-32768, ou[k], false, &vol, &dossier)) continue;
        for (i = 1; ; i++) {
            c.hFileInfo.ioCompletion = NULL;
            c.hFileInfo.ioNamePtr = n;
            c.hFileInfo.ioVRefNum = vol;
            c.hFileInfo.ioDirID = dossier;
            c.hFileInfo.ioFDirIndex = i;
            if (PBGetCatInfoSync(&c)) break;                  /* fin du dossier */
            if (c.hFileInfo.ioFlAttrib & 0x10) continue;      /* un dossier */
            if (c.hFileInfo.ioFlFndrInfo.fdCreator == 'pWin') return true;
            for (j = 0; j < 13 && j < n[0] && n[j + 1] == (unsigned char)nom[j]; j++) ;
            if (j == 13) return true;
        }
    }
    return false;
}

/* d17 : Contrôle a été vue tenue sans qu'Alex la tienne (SSS, 2 janv. 2027) ; UX fixer manquait,
 * et rien ne le disait. Une phrase, une fois : le Notification Manager la montre dès qu'un
 * programme peut le faire (le Finder). Fiche et texte dans le tas système, car notre code, lui,
 * n'est pas gardé ; nmResp = -1 : Mac OS la retire de lui-même. Les 300 octets restent jusqu'à
 * l'extinction : le prix d'un démarrage sans UX fixer. */
static void DireSaute(void)
{
    struct { NMRec n; Str255 t; } *p;
    Reglages r;
    short i;
    LireReglages(&r);
    i = r.langue == FRANCAIS || (r.langue == SYSTEME && SystemeFrancais());
    p = (void *)NewPtrSysClear(sizeof *p);
    if (!p) return;
    GetIndString(p->t, UX_ID + i, S_CONTROLE);
    p->n.qType = 8;                                           /* nmType */
    p->n.nmStr = p->t;
    p->n.nmResp = (void *)-1;
    if (!p->t[0] || NMInstall(&p->n)) DisposePtr((Ptr)p);
}

void Demarrer(void)
{
    long v;
    Handle moi;
    UniversalProcPtr nouveau, nouveauGris, nouveauPaint, filtre, tache;
    unsigned short relais[18], *jgne;
    unsigned long precedent;
    Ptr bloc;
    THz zone;
    short i;
    Boolean tout;

    if (Gestalt(UX_SIGNATURE, &v) == noErr) return;           /* déjà chargé */
    if (ToucheTenue(0x3B)) {                                  /* Contrôle */
        NewGestaltValue(UX_SIGNATURE, UX_SAUTE);
        DireSaute();
        return;
    }
    if (PowerWindowsLa()) {
        NewGestaltValue(UX_SIGNATURE, UX_POWER);
        return;
    }
    /* (Mac OS 8.5 au moins : avant, InterfaceLib n'a pas NewGestaltValue et
     * le fragment ne se prépare même pas : depart68k.c l'arrête avant.) */
    /* Code (dans la ressource) et données doivent survivre au démarrage :
     * tous deux dans le tas système, sinon on ne touche à rien. */
    moi = Get1Resource('INIT', UX_ID_INIT);
    if (!moi || !DansTasSysteme(*moi) || !DansTasSysteme(&fiche)
             || !DansTasSysteme(*(void **)NouveauDragWindow)) {    /* adresse du code */
        NewGestaltValue(UX_SIGNATURE, UX_MEMOIRE);
        return;
    }

    fiche.signature = UX_SIGNATURE;
    fiche.version = UX_FICHE;
    fiche.classic = Gestalt('bbox', &v) == noErr && (v & 1);
    LireReglages(&fiche.r);

    zone = GetZone();
    SetZone(SystemZone());
    nouveau = NewRoutineDescriptor((ProcPtr)NouveauDragWindow, INFO_DRAG, kPowerPCISA);
    nouveauGris = NewRoutineDescriptor((ProcPtr)NouveauDragGrayRgn, INFO_GRIS, kPowerPCISA);
    nouveauPaint = NewRoutineDescriptor((ProcPtr)NouveauPaintRgn, INFO_PAINT, kPowerPCISA);
    filtre = NewRoutineDescriptor((ProcPtr)Filtre, INFO_FILTRE, kPowerPCISA);
    tache = NewRoutineDescriptor((ProcPtr)CoinsTache, INFO_TACHE, kPowerPCISA);
    bloc = NewPtrSys(sizeof(relais));
    tout = BureauPreparer();
    SetZone(zone);
    if (!nouveau || !nouveauGris || !nouveauPaint || !filtre || !tache || !bloc || !tout) {
        NewGestaltValue(UX_SIGNATURE, UX_MEMOIRE);
        return;
    }
    HLock(moi);
    DetachResource(moi);                     /* reste en mémoire jusqu'à l'extinction */
    ancien = (UniversalProcPtr)GetToolTrapAddress(TRAP_DRAG);
    ancienGris = (UniversalProcPtr)GetToolTrapAddress(TRAP_GRIS);
    ancienPaint = (UniversalProcPtr)GetToolTrapAddress(TRAP_PAINT);
    SetToolTrapAddress((void *)nouveau, TRAP_DRAG);
    SetToolTrapAddress((void *)nouveauGris, TRAP_GRIS);
    SetToolTrapAddress((void *)nouveauPaint, TRAP_PAINT);

    /* Relais 68k du filtre : copié par BlockMove (pas BlockMoveData), qui
     * vide les caches du code ; puis posé dans jGNEFilter. */
    jgne = Vecteur();
    precedent = (unsigned long)jgne[0] << 16 | jgne[1];
    for (i = 0; i < 14; i++) relais[i] = RELAIS[i];
    relais[14] = (unsigned long)filtre >> 16;
    relais[15] = (unsigned long)filtre & 0xFFFF;
    relais[16] = precedent >> 16;
    relais[17] = precedent & 0xFFFF;
    BlockMove(relais, bloc, sizeof(relais));
    jgne[0] = (unsigned long)bloc >> 16;
    jgne[1] = (unsigned long)bloc & 0xFFFF;
    if (!fiche.classic) CoinsDemarrer(tache);       /* Classic : les coins sont ceux de Mac OS X */

    NewGestaltValue(UX_SIGNATURE, (long)&fiche);
}
