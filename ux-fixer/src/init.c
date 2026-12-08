/* UX fixer - INIT (PowerPC) : remplace _DragWindow par un déplacement plein.
 *
 * Chargement : la ressource 'INIT' est un « code accéléré » (en-tête Mixed
 * Mode + fragment PEF). Le Start Manager l'appelle comme du code 68k ; Mixed
 * Mode prépare le fragment (code dans la ressource, données dans le tas
 * système) et appelle Demarrer. On détache la ressource pour qu'elle reste
 * en mémoire après le démarrage.
 *
 * Règle d'or : au moindre doute, le DragWindow d'origine (le contour gris). */
#include "ux_fixer.h"

/* Absents des Multiversal ; dans InterfaceLib (NewGestaltValue : Mac OS 8.5) */
extern pascal OSErr NewGestaltValue(OSType selector, long newValue);
#ifndef LMGetWindowList
extern pascal WindowRef LMGetWindowList(void);
#endif

/* Première fenêtre de la liste (WindowList). Multiversal : macro qui lit la
 * mémoire basse (0x9D6), comme le fait InterfaceLib ; l'asm vide empêche le
 * compilateur de raisonner sur une adresse si proche de zéro. */
static WindowPeek PremiereFenetre(void)
{
#ifdef LMGetWindowList
    WindowPeek *a = (WindowPeek *)0x09D6;
    __asm__("" : "+r"(a));
    return *a;
#else
    return (WindowPeek)LMGetWindowList();
#endif
}

/* pascal void DragWindow(WindowRef, Point, const Rect *) : 3 paramètres de 4 octets */
enum { INFO_DRAG = 0x0FC0, TRAP_DRAG = 0xA925 };

static Fiche fiche;                  /* dans les données du fragment (tas système) */
static UniversalProcPtr ancien;      /* DragWindow d'origine */
static Boolean enCours;              /* pas de réentrée */

static Boolean ToucheTenue(short code)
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

/* Fenêtre entièrement visible : dans la zone grise (écrans moins la barre
 * de menus), et aucune fenêtre visible devant elle ne la touche. Sinon des
 * morceaux du contenu, jamais dessinés, apparaîtraient vides pendant le
 * déplacement : son application ne peut pas les redessiner avant la fin. */
static Boolean Degagee(WindowPeek w)
{
    RgnHandle r = NewRgn();
    WindowPeek p;
    Boolean ok;
    if (!r) return false;
    DiffRgn(w->strucRgn, GetGrayRgn(), r);
    ok = EmptyRgn(r);
    for (p = PremiereFenetre(); ok && p && p != w; p = p->nextWindow)
        if (p->visible) {
            SectRgn(w->strucRgn, p->strucRgn, r);
            ok = EmptyRgn(r);
        }
    DisposeRgn(r);
    return ok && p == w;              /* w doit être dans la liste des fenêtres */
}

static Boolean ApplicationExclue(void)
{
    ProcessSerialNumber psn;
    ProcessInfoRec info;
    Str255 nom;
    if (fiche.r.exclues[0] == 0) return false;
    if (GetCurrentProcess(&psn)) return true;            /* doute : exclue */
    info.processInfoLength = sizeof(info);
    info.processName = nom;
    info.processAppSpec = NULL;
    if (GetProcessInformation(&psn, &info)) return true;
    return NomExclu(nom, fiche.r.exclues);
}

/* Les conditions du déplacement plein (point 3 du cahier des charges) */
static Boolean Admissible(WindowRef w)
{
    WindowPeek p = (WindowPeek)w;
    if (!fiche.r.plein || !w || !p->visible) return false;
    if (!p->hilited) return false;                  /* fenêtre active (devant) seulement */
    if (ToucheTenue(0x37)) return false;            /* Commande : contour habituel */
    if (ApplicationExclue()) return false;
    return Degagee(p);
}

/* Souris en coordonnées globales : le port du Window Manager a son origine
 * en haut à gauche de l'écran principal. */
static void Souris(Point *pt)
{
    GrafPtr garde, wm;
    GetPort(&garde);
    GetWMgrPort(&wm);
    SetPort(wm);
    GetMouse(pt);
    SetPort(garde);
}

/* Attend que TickCount atteigne t. Case « Redessiner » : WaitNextEvent sans
 * aucun événement pour nous (masque 0), qui laisse tourner les autres
 * applications (leurs fenêtres découvertes se redessinent) et reposer le
 * processeur. Sinon : on surveille Ticks, comme le contour d'origine
 * (DragGrayRgn) surveille la souris. */
static void Attendre(unsigned long t)
{
    EventRecord ev;
    while ((long)(TickCount() - t) < 0) {
        if (fiche.r.redessiner)
            WaitNextEvent(0, &ev, 1, NULL);
    }
}

/* Une étape : MoveWindow copie les pixels de la fenêtre (CopyBits, natif) et
 * fait redessiner cadres et bureau dans la zone découverte.
 * Si un jour la copie limite (mesure sur G4 à l'appui), c'est ici qu'un
 * copieur AltiVec prendrait la place de la copie faite par MoveWindow. */
static void Deplacer(WindowRef w, short h, short v)
{
    MoveWindow(w, h, v, false);
}

static void Borner(Point *p, const Rect *b)
{
    if (p->h < b->left) p->h = b->left;
    if (p->h > b->right - 1) p->h = b->right - 1;
    if (p->v < b->top) p->v = b->top;
    if (p->v > b->bottom - 1) p->v = b->bottom - 1;
}

static void Glisser(WindowRef w, Point debut, const Rect *bornes)
{
    Rect c = (**((WindowPeek)w)->contRgn).rgnBBox;  /* contenu, en global */
    Point der = debut, p;
    unsigned long t, prochain;

    /* une étape commence juste après un changement de Ticks (VBL) :
     * dans ShapeShiftShaver l'écran est montré à chaque VBL, une étape
     * courte n'y est jamais vue à moitié */
    t = TickCount();
    while (TickCount() == t && StillDown()) ;
    prochain = TickCount();
    while (StillDown()) {
        Souris(&p);
        Borner(&p, bornes);
        if (p.h != der.h || p.v != der.v) {
            Deplacer(w, c.left + p.h - debut.h, c.top + p.v - debut.v);
            der = p;
        }
        prochain += 2;                               /* 30 images/s */
        t = TickCount();
        if ((long)(prochain - t) <= 0) prochain = t + 1;   /* en retard : tick suivant */
        Attendre(prochain);
    }
    Souris(&p);                                      /* position du relâchement */
    Borner(&p, bornes);
    if (p.h != der.h || p.v != der.v)
        Deplacer(w, c.left + p.h - debut.h, c.top + p.v - debut.v);
    /* comme DragWindow (sans Commande) : la fenêtre devient la première si
     * elle ne l'est pas (palettes d'une application, devant mais à côté) */
    if (w != FrontWindow()) SelectWindow(w);
}

/* Le point arrive de Mixed Mode comme un mot de 32 bits (v puis h) : on le
 * reçoit et on le rend tel quel, sans dépendre de la façon dont le
 * compilateur passe une petite structure. */
typedef union { long mot; Point pt; } PointMot;

static pascal void NouveauDragWindow(WindowRef w, long debut, const Rect *bornes)
{
    PointMot d;
    d.mot = debut;
    if (!enCours && Admissible(w)) {
        enCours = true;
        fiche.pleins++;
        Glisser(w, d.pt, bornes);
        enCours = false;
        return;
    }
    fiche.contours++;
    CallUniversalProc(ancien, INFO_DRAG, w, debut, bornes);
}

/* Appelé une fois au démarrage (point d'entrée du fragment de l'INIT) */
void Demarrer(void)
{
    long v;
    Handle moi;
    UniversalProcPtr nouveau;
    THz zone;

    if (Gestalt(UX_SIGNATURE, &v) == noErr) return;           /* déjà chargé */
    if (ToucheTenue(0x3B)) {                                  /* Contrôle */
        NewGestaltValue(UX_SIGNATURE, UX_SAUTE);
        return;
    }
    /* (Mac OS 8.5 au moins : avant, InterfaceLib n'a pas NewGestaltValue et
     * le fragment ne se prépare même pas : ne pas installer sur 8.1.) */
    /* Code (dans la ressource) et données doivent survivre au démarrage :
     * tous deux dans le tas système, sinon on ne touche à rien. */
    moi = Get1Resource('INIT', UX_ID_INIT);
    if (!moi || !DansTasSysteme(*moi) || !DansTasSysteme(&fiche)
             || !DansTasSysteme(*(void **)NouveauDragWindow)) {    /* adresse du code */
        NewGestaltValue(UX_SIGNATURE, UX_MEMOIRE);
        return;
    }

    fiche.signature = UX_SIGNATURE;
    fiche.version = UX_VERSION;
    fiche.classic = Gestalt('bbox', &v) == noErr && (v & 1);
    LireReglages(&fiche.r);

    zone = GetZone();
    SetZone(SystemZone());
    nouveau = NewRoutineDescriptor((ProcPtr)NouveauDragWindow, INFO_DRAG, kPowerPCISA);
    SetZone(zone);
    if (!nouveau) {
        NewGestaltValue(UX_SIGNATURE, UX_MEMOIRE);
        return;
    }
    HLock(moi);
    DetachResource(moi);                     /* reste en mémoire jusqu'à l'extinction */
    ancien = (UniversalProcPtr)GetToolTrapAddress(TRAP_DRAG);
    SetToolTrapAddress((void *)nouveau, TRAP_DRAG);
    NewGestaltValue(UX_SIGNATURE, (long)&fiche);
}
