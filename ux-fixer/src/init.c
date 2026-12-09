/* UX fixer - INIT (PowerPC) : déplacement plein des fenêtres.
 *
 * Deux portes, posées au démarrage :
 *  - _DragWindow, que la plupart des applications appellent ;
 *  - d4 : _DragGrayRgn, quand on y tire une fenêtre entière par sa barre de
 *    titre (applications qui font leur propre déplacement ; le Finder,
 *    peut-être : en d3, seule la fenêtre d'UX fixer glissait pleine).
 *
 * Chargement : la ressource 'INIT' est un « code accéléré » (en-tête Mixed
 * Mode + fragment PEF). Le Start Manager l'appelle comme du code 68k ; Mixed
 * Mode prépare le fragment (code dans la ressource, données dans le tas
 * système) et appelle Demarrer. On détache la ressource pour qu'elle reste
 * en mémoire après le démarrage.
 *
 * Règle d'or : au moindre doute, l'appel d'origine (le contour gris), et le
 * compteur de sa raison pour le tableau de bord. */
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

/* pascal void DragWindow(WindowRef, Point, const Rect *) : 3 paramètres de 4 octets.
 * pascal long DragGrayRgn(RgnHandle, Point, const Rect *, const Rect *, short,
 * DragGrayRgnUPP) : résultat 4 octets (0x30), 4+4+4+4 (0xC0, 0x300, 0xC00,
 * 0x3000), le short (2 << 14), la procédure (3 << 16). */
enum { INFO_DRAG = 0x0FC0, TRAP_DRAG = 0xA925,
       INFO_GRIS = 0x3BFF0, TRAP_GRIS = 0xA905 };

static Fiche fiche;                  /* dans les données du fragment (tas système) */
static UniversalProcPtr ancien;      /* DragWindow d'origine */
static UniversalProcPtr ancienGris;  /* DragGrayRgn d'origine */
static Boolean enCours;              /* notre déplacement, ou le DragWindow d'origine */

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

static void NomCourant(StringPtr nom)            /* application en cours, ou vide */
{
    ProcessSerialNumber psn;
    ProcessInfoRec info;
    nom[0] = 0;
    if (GetCurrentProcess(&psn)) return;
    info.processInfoLength = sizeof(info);
    info.processName = nom;
    info.processAppSpec = NULL;
    if (GetProcessInformation(&psn, &info)) nom[0] = 0;
}

static Boolean ApplicationExclue(void)
{
    Str255 nom;
    if (fiche.r.exclues[0] == 0) return false;
    NomCourant(nom);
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
    Str255 nom;
    short i;
    fiche.contours++;
    if (raison < 0 || raison >= R_NB) return;
    fiche.raisons[raison]++;
    NomCourant(nom);
    if (nom[0] > 31) nom[0] = 31;
    for (i = 0; i <= nom[0]; i++) fiche.dernier[i] = nom[i];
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

/* Coin haut-gauche du portRect, en global : exactement ce que MoveWindow
 * attend (d4 ; d3 prenait le cadre du contenu, égal chez les fenêtres
 * ordinaires, mais rien ne l'oblige). */
static Point Origine(WindowRef w)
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

static void Suivant(unsigned long *prochain)     /* 30 images/s ; en retard : tick suivant */
{
    unsigned long t;
    *prochain += 2;
    t = TickCount();
    if ((long)(*prochain - t) <= 0) *prochain = t + 1;
    Attendre(*prochain);
}

/* Porte DragWindow : la fenêtre suit la souris, puis reste où on la lâche. */
static void Glisser(WindowRef w, Point debut, const Rect *bornes)
{
    Point o = Origine(w), der = debut, p;
    unsigned long prochain = Caler();

    while (StillDown()) {
        Souris(&p);
        Borner(&p, bornes);
        if (p.h != der.h || p.v != der.v) {
            Deplacer(w, o.h + p.h - debut.h, o.v + p.v - debut.v);
            der = p;
        }
        Suivant(&prochain);
    }
    Souris(&p);                                      /* position du relâchement */
    Borner(&p, bornes);
    if (p.h != der.h || p.v != der.v)
        Deplacer(w, o.h + p.h - debut.h, o.v + p.v - debut.v);
    /* comme DragWindow (sans Commande) : la fenêtre devient la première si
     * elle ne l'est pas (palettes d'une application, devant mais à côté) */
    if (w != FrontWindow()) SelectWindow(w);
}

/* Porte DragGrayRgn (d4) : même geste, mais c'est le demandeur qui déplace
 * la fenêtre avec le décalage rendu. On la remet donc à sa place de départ
 * juste après un changement de Ticks : son MoveWindow suit dans le même
 * tick, et l'écran ne montre que la place finale. */
static long GlisserGris(WindowRef w, Point debut, const Rect *limite, const Rect *marge)
{
    Point o = Origine(w), der = debut, p, q;
    Boolean dedans = true;
    unsigned long t, prochain = Caler();

    while (StillDown()) {
        Souris(&p);
        q = Cible(p, debut, limite, marge, &dedans);    /* hors de marge : retour au départ */
        if (q.h != der.h || q.v != der.v) {
            Deplacer(w, o.h + q.h - debut.h, o.v + q.v - debut.v);
            der = q;
        }
        Suivant(&prochain);
    }
    Souris(&p);
    q = Cible(p, debut, limite, marge, &dedans);
    if (der.h != debut.h || der.v != debut.v) {
        t = TickCount();
        while (TickCount() == t) ;
        Deplacer(w, o.h, o.v);
    }
    return Decalage(q, debut, dedans);
}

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
    if (raison < 0) {
        enCours = true;
        fiche.pleins++;
        Glisser(w, d.pt, bornes);
        enCours = garde;
        return;
    }
    Contour(raison);
    enCours = true;                    /* il appelle DragGrayRgn : le laisser faire son contour */
    CallUniversalProc(ancien, INFO_DRAG, w, debut, bornes);
    enCours = garde;
}

/* DragGrayRgn reçoit région, point et rectangles dans les coordonnées du
 * port courant (celui du demandeur) : on passe tout en global. */
static void Global(const Rect *l, Rect *g)
{
    Point a, b;
    a.h = l->left; a.v = l->top; b.h = l->right; b.v = l->bottom;
    LocalToGlobal(&a);
    LocalToGlobal(&b);
    g->left = a.h; g->top = a.v; g->right = b.h; g->bottom = b.v;
}

static pascal long NouveauDragGrayRgn(RgnHandle rgn, long debut, const Rect *limite,
                                      const Rect *marge, short axe, UniversalProcPtr action)
{
    PointMot d;
    WindowRef w = NULL;
    GrafPtr port;
    Rect lim, mar, forme;
    short raison;
    long r;
    d.mot = debut;
    GetPort(&port);
    if (!enCours && fiche.r.plein && rgn && *rgn && limite && marge && port) {
        LocalToGlobal(&d.pt);
        if (FindWindow(d.pt, &w) == inDrag && w) {          /* une barre de titre */
            Global(limite, &lim);
            Global(marge, &mar);
            Global(&(**rgn).rgnBBox, &forme);
            raison = Raison(w);
            if (raison < 0 && action) raison = R_ACTION;     /* ce qu'il ferait pendant le geste : inconnu */
            if (raison < 0 && (axe != 0
                || !MemeForme(&forme, &(**((WindowPeek)w)->strucRgn).rgnBBox)))
                raison = R_FORME;
            if (raison < 0) {
                enCours = true;
                fiche.pleins++;
                fiche.gris++;
                r = GlisserGris(w, d.pt, &lim, &mar);    /* un décalage : le même en local */
                enCours = false;
                return r;
            }
            Contour(raison);
        }
    }
    return CallUniversalProc(ancienGris, INFO_GRIS, rgn, debut, limite, marge, axe, action);
}

/* Appelé une fois au démarrage (point d'entrée du fragment de l'INIT) */
void Demarrer(void)
{
    long v;
    Handle moi;
    UniversalProcPtr nouveau, nouveauGris;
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
    fiche.version = UX_FICHE;
    fiche.classic = Gestalt('bbox', &v) == noErr && (v & 1);
    LireReglages(&fiche.r);

    zone = GetZone();
    SetZone(SystemZone());
    nouveau = NewRoutineDescriptor((ProcPtr)NouveauDragWindow, INFO_DRAG, kPowerPCISA);
    nouveauGris = NewRoutineDescriptor((ProcPtr)NouveauDragGrayRgn, INFO_GRIS, kPowerPCISA);
    SetZone(zone);
    if (!nouveau || !nouveauGris) {
        NewGestaltValue(UX_SIGNATURE, UX_MEMOIRE);
        return;
    }
    HLock(moi);
    DetachResource(moi);                     /* reste en mémoire jusqu'à l'extinction */
    ancien = (UniversalProcPtr)GetToolTrapAddress(TRAP_DRAG);
    ancienGris = (UniversalProcPtr)GetToolTrapAddress(TRAP_GRIS);
    SetToolTrapAddress((void *)nouveau, TRAP_DRAG);
    SetToolTrapAddress((void *)nouveauGris, TRAP_GRIS);
    NewGestaltValue(UX_SIGNATURE, (long)&fiche);
}
