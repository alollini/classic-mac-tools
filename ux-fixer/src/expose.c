/* UX fixer - Exposé, toutes les fenêtres (d11 ; ORCHESTRE 005, sections 2 et 3).
 *
 * Seulement dans ShapeShiftShaver, interface 'SSSw' version 2 : Mac OS ne
 * garde pas ce qui est couvert, l'hôte si. Ici : la liste, les places, le
 * clic. L'hôte : garder les images, les réduire, les montrer.
 *
 * Déroulement
 *  1. Le coin est touché : tous les programmes recensent leurs fenêtres
 *     (fenetres.c), et l'hôte photographie ce qui se voit.
 *  2. Le programme de devant mène la suite, sans rendre la main, comme pour
 *     un menu déroulé : rien ne bouge derrière. Les fenêtres vont de leur
 *     vraie place à leur place réduite.
 *  3. Un clic : cette fenêtre devient active. Esc, clic à côté, même coin, ou
 *     une minute sans rien : tout revient comme avant. Les vraies fenêtres
 *     n'ont pas bougé : il n'y a rien à remettre.
 *  4. Le programme choisi passe devant (SetFrontProcess), et c'est dans son
 *     contexte que la fenêtre est activée. L'image reste affichée jusqu'à ce
 *     qu'il ait dessiné, une seconde au plus. */
#include "interne.h"

enum { E_RIEN, E_APPEL, E_CHOIX, E_DESSIN };
enum { ATTENTE = 8,          /* réponses à l'appel, en ticks */
       PAS = 10,             /* étapes de l'animation, une par tick */
       NOIR = 45,            /* le fond, assombri de 45 % */
       MARGE = 16,           /* autour des fenêtres */
       FICHES = 64,          /* au plus, pour l'hôte */
       OUBLI = 3600 };       /* une minute sans rien : on referme */
enum { I_BUREAU = 1, I_CADRE, I_NOM, I_NOMS = 0x40000000 };       /* images qui ne sont pas des fenêtres */

Boolean exposeAttend;
static short etat;
static unsigned long limite;
static ProcessSerialNumber cible;                /* E_CHOIX, E_DESSIN : le programme choisi */
static WindowRef cibleFen;

/* La liste : du dessous au dessus */
static short nListe;
static short liste[UX_FENETRES], rang[UX_FENETRES];
static Rect vraie[UX_FENETRES], place[UX_FENETRES];
static HoteFiche fiches[FICHES];
static Rect taille;                              /* du nom affiché */

Boolean ExposePossible(void)
{
    return fiche.r.expose && !fiche.classic && Hote() >= HOTE_EXPOSE;
}

static void Fermer(void)
{
    etat = E_RIEN;
    exposeAttend = false;
    Reveiller(NULL);
}

/* --- la liste ---------------------------------------------------------------- */

static short Lister(void)
{
    short idx[NB_FENS], n = Pile(idx), i, j, m = 0;
    const Fenetre *f;
    for (i = 0; i < n && m < UX_FENETRES; i++) {                  /* du dessus au dessous */
        f = &fens[idx[i]];
        if (!f->doc || progs[f->prog].exclu || progs[f->prog].cache || progs[f->prog].fond) continue;
        if (f->r.right <= coins.ecran.left || f->r.left >= coins.ecran.right
            || f->r.bottom <= coins.ecran.top || f->r.top >= coins.ecran.bottom) continue;
        liste[m++] = idx[i];
    }
    for (i = 0; i < m / 2; i++) { j = liste[i]; liste[i] = liste[m - 1 - i]; liste[m - 1 - i] = j; }
    fiche.entieres = 0;
    for (i = 0; i < m; i++) {
        f = &fens[liste[i]];
        vraie[i] = f->r;
        rang[i] = 0;                             /* 0 : la plus anciennement active */
        for (j = 0; j < m; j++)
            if (fens[liste[j]].quand < f->quand || (fens[liste[j]].quand == f->quand && j < i)) rang[i]++;
        if (f->entiere) fiche.entieres++;
    }
    return m;
}

/* --- ce que l'hôte montre ------------------------------------------------------ */

/* Un nom, blanc sur sombre, dessiné par le Mac hors écran, donné à l'hôte.
 * Pour la fenêtre pointée, et pour celles dont il n'a pas toute l'image. */
static Boolean Nom(long id, ConstStr255Param nom)
{
    RGBColor blanc = {0xFFFF, 0xFFFF, 0xFFFF}, sombre = {0x2222, 0x2222, 0x2222};
    GWorldPtr gw = NULL;
    CGrafPtr port;
    GDHandle ecran;
    PixMapHandle pm;
    Boolean fait = false;
    short l;

    if (nom[0] == 0) return false;
    GetGWorld(&port, &ecran);
    taille.top = taille.left = 0;
    taille.bottom = 20;
    taille.right = 400;
    if (NewGWorld(&gw, 32, &taille, NULL, NULL, useTempMem) != noErr || !gw) return false;
    pm = GetGWorldPixMap(gw);
    if (pm && LockPixels(pm)) {
        SetGWorld(gw, NULL);
        TextFont(0);                             /* la police du système */
        TextSize(12);
        TextFace(0);
        TextMode(srcOr);
        l = StringWidth(nom) + 16;
        if (l < 400) taille.right = l;
        RGBBackColor(&sombre);
        EraseRect(&taille);
        RGBForeColor(&blanc);
        MoveTo(8, 14);
        DrawString(nom);
        SetGWorld(port, ecran);
        fait = hote(H_IMAGE, id, (long)GetPixBaseAddr(pm), (**pm).rowBytes & 0x3FFF, (long)&taille) >= 0;
        UnlockPixels(pm);
    }
    DisposeGWorld(gw);
    return fait;
}

static void Mettre(short *n, long id, const Rect *r)
{
    if (*n >= FICHES) return;
    fiches[*n].id = id;
    fiches[*n].r = *r;
    ++*n;
}

static void MettreNom(short *n, long id, const Rect *sous, const Rect *t)
{
    Rect r;
    short l = t->right - t->left;
    r.left = (short)((sous->left + sous->right - l) / 2);
    if (r.left > coins.ecran.right - l) r.left = coins.ecran.right - l;
    if (r.left < coins.ecran.left) r.left = coins.ecran.left;
    r.top = sous->bottom - 24;
    if (r.top < sous->top) r.top = sous->top;
    r.right = r.left + l;
    r.bottom = r.top + 20;
    Mettre(n, id, &r);
}

static Rect tNoms[UX_FENETRES];                  /* noms permanents : leur taille, vide s'il n'y en a pas */

/* Étape k de l'animation (0 : vraies places, PAS : places réduites).
 * vise : la fenêtre pointée, ou -1. */
static Boolean Montrer(short k, short vise)
{
    Rect r, c;
    short i, n = 0;
    Mettre(&n, I_BUREAU, &coins.ecran);
    for (i = 0; i < nListe; i++) {
        Entre(&vraie[i], &place[i], k, PAS, &r);
        if (i == vise) {
            c = r;
            c.left -= 4; c.top -= 4; c.right += 4; c.bottom += 4;
            Mettre(&n, I_CADRE, &c);
        }
        Mettre(&n, fens[liste[i]].id, &r);
    }
    if (k == PAS) {
        for (i = 0; i < nListe; i++)
            if (i != vise && tNoms[i].right) MettreNom(&n, I_NOMS + fens[liste[i]].id, &place[i], &tNoms[i]);
        if (vise >= 0 && taille.right) MettreNom(&n, I_NOM, &place[vise], &taille);
    }
    return hote(H_MONTRE, n, (long)fiches, (long)NOIR * k / PAS, 1) >= 0;
}

static void Tick(void)                           /* attend le tick suivant ; l'hôte se repose */
{
    unsigned long t = TickCount();
    while (TickCount() == t) hote(H_ATTEND, 0, 0, 0, 0);
}

static Boolean Animer(short de, short a)
{
    short k, d = de < a ? 1 : -1;
    if (!fiche.r.anime) return Montrer(a, -1);
    for (k = de; ; k += d) {
        if (!Montrer(k, -1)) return false;
        if (k == a) return true;
        Tick();
    }
}

/* --- le choix ------------------------------------------------------------------- */

/* Rend la fenêtre choisie, ou -1. Le bouton est relâché au retour. */
static short Choisir(void)
{
    Point p;
    short vise = -1, sous, clic = -2, calme = 0;
    EventRecord touche;
    unsigned long depuis = TickCount();

    coins.depuis = depuis;
    coins.rapide = true;
    for (;;) {
        Souris(&p);
        sous = SousPoint(place, nListe, p);
        if (sous != vise) {
            vise = sous;
            taille.right = 0;
            if (vise >= 0) Nom(I_NOM, fens[liste[vise]].nom);
            if (!Montrer(PAS, vise)) return -1;
            depuis = TickCount();
            calme = 0;
        } else if (++calme >= 30) {              /* signe de vie pour l'hôte */
            if (!Montrer(PAS, vise)) return -1;
            calme = 0;
        }
        if (Button()) {
            if (clic == -2) clic = sous;         /* où le bouton a été enfoncé */
        } else if (clic != -2) {
            if (clic == sous) return sous;       /* sur une fenêtre ; ou à côté : -1 */
            clic = -2;                           /* relâché ailleurs : sans effet */
        }
        if (ToucheTenue(0x35) || coins.demande != COIN_AUCUN || TickCount() - depuis > OUBLI) return -1;
        while (GetOSEvent(keyDownMask | autoKeyMask, &touche))    /* d14 : une Esc plus brève qu'un tick (vu au labo de SSS) */
            if ((touche.message & charCodeMask) == 0x1B) return -1;
        Tick();
    }
}

/* Active la fenêtre w du programme en cours. Ses palettes restent devant
 * (SelectWindow la mettrait au-dessus d'elles) ; si un dialogue y attend une
 * réponse, rien ne change : le programme est devant, avec son dialogue. */
static void Activer(const ProcessSerialNumber *moi, WindowRef w)
{
    WindowPeek x, avant = NULL, palette = NULL;
    short p = Recenser(moi);
    if (p < 0 || !Existe(w) || !((WindowPeek)w)->visible) return;
    for (x = PremiereFenetre(); x && !avant; x = x->nextWindow) {
        if (!x->visible) continue;
        if (x->windowKind == dialogKind && !x->goAwayFlag) return;
        if (EstDocument(x, progs[p].finder)) avant = x;
        else palette = x;
    }
    if ((WindowRef)avant == w) return;
    if (!palette) { SelectWindow(w); return; }
    if (avant && avant->hilited) HiliteWindow((WindowRef)avant, false);
    SendBehind(w, (WindowRef)palette);           /* vers l'avant : les deux appels qui suivent sont dus */
    PaintOne((WindowPeek)w, ((WindowPeek)w)->strucRgn);           /* (Inside Macintosh, SendBehind) */
    CalcVis((WindowPeek)w);
    HiliteWindow(w, true);
    *(WindowRef volatile *)Basse(0x0A68) = (WindowRef)avant;      /* CurDeactive, CurActivate : */
    *(WindowRef volatile *)Basse(0x0A64) = w;                     /* les événements que le programme attend */
}

/* Pour le retour : le programme choisi passe au-dessus, sa fenêtre en dernier */
static void Remonter(short choix)
{
    short l[UX_FENETRES], i, m = 0, prog = fens[liste[choix]].prog, passe, f = liste[choix];
    Rect v[UX_FENETRES], p[UX_FENETRES];
    for (passe = 0; passe < 3; passe++)
        for (i = 0; i < nListe; i++)
            if ((liste[i] == f ? 2 : fens[liste[i]].prog == prog ? 1 : 0) == passe) {
                l[m] = liste[i]; v[m] = vraie[i]; p[m] = place[i]; m++;
            }
    for (i = 0; i < nListe; i++) { liste[i] = l[i]; vraie[i] = v[i]; place[i] = p[i]; }
}

static void Ouvrir(const ProcessSerialNumber *moi)
{
    static const unsigned long bleu = 0x004A90E2;                 /* le cadre de la fenêtre pointée */
    static const Rect un = {0, 0, 1, 1};
    const Fenetre *f;
    Rect zone;
    short i, k, choix;

    nListe = Lister();
    fiche.fenetres = nListe;
    if (nListe == 0) { fiche.exposeArret = X_VIDE; Fermer(); return; }
    zone = coins.ecran;
    zone.top += HauteurMenus() + MARGE;
    zone.left += MARGE;
    zone.right -= MARGE;
    zone.bottom -= MARGE;
    Places(vraie, rang, nListe, &zone, place);

    hote(H_IMAGE, I_CADRE, (long)&bleu, 4, (long)&un);
    for (i = k = 0; i < nListe; i++) {           /* le nom des fenêtres jamais vues entières */
        f = &fens[liste[i]];
        tNoms[i].right = 0;
        if (!f->entiere && nListe + k + 4 < FICHES && Nom(I_NOMS + f->id, f->nom)) { tNoms[i] = taille; k++; }
    }
    InitCursor();                                /* la flèche */
    choix = -1;
    if (Animer(0, PAS)) {
        fiche.exposes++;
        choix = Choisir();
    } else fiche.exposeArret = X_HOTE;
    for (i = 0; i < nListe; i++)
        if (tNoms[i].right) {
            hote(H_OUBLIE, I_NOMS + fens[liste[i]].id, 0, 0, 0);
            tNoms[i].right = 0;
        }
    if (choix >= 0) {
        f = &fens[liste[choix]];
        cible = progs[f->prog].psn;
        cibleFen = f->w;
        Remonter(choix);
    }
    Animer(PAS, 0);
    for (i = 0; ToucheTenue(0x35) && i < 60; i++) Tick();         /* Esc relâchée : le programme ne la verra pas */
    FlushEvents(mDownMask | mUpMask | keyDownMask | keyUpMask | autoKeyMask, 0);
    coins.demande = COIN_AUCUN;
    coins.rapide = false;
    if (choix < 0) {
        hote(H_FIN, 0, 0, 0, 0);
        Fermer();
        return;
    }
    hote(H_FIN, 60, 0, 0, 0);                    /* l'image tient pendant que Mac OS dessine */
    if (MemePsn(moi, &cible)) {
        Activer(moi, cibleFen);
        etat = E_DESSIN;
    } else {
        SetFrontProcess(&cible);
        etat = E_CHOIX;
    }
    limite = TickCount() + 120;
    Reveiller(&cible);
}

/* --- le déroulement ---------------------------------------------------------------- */

void ExposeDemande(const ProcessSerialNumber *moi)
{
    short p;
    if (!ExposePossible()) return;
    fiche.exposeArret = 0;
    p = Recenser(moi);
    if (p < 0) return;
    if (progs[p].modale) { fiche.exposeArret = X_MODALE; return; }
    if (progs[p].exclu) { fiche.exposeArret = X_EXCLU; return; }
    Photographier(p, false);
    Appeler(true);
    progs[p].tour = tour;
    etat = E_APPEL;
    exposeAttend = true;
    limite = TickCount() + ATTENTE;
    Reveiller(moi);
}

void ExposeEvenement(EventRecord *e, const ProcessSerialNumber *moi)
{
    ProcessSerialNumber devant;
    Boolean trop = (long)(TickCount() - limite) >= 0;

    switch (etat) {
    case E_APPEL:
        GetFrontProcess(&devant);
        if (MemePsn(moi, &devant) && e->what == nullEvent && Complet(trop)) {
            Examiner(true);
            Ouvrir(moi);
        } else if ((long)(TickCount() - limite) > 60) Fermer();
        break;
    case E_CHOIX:                                /* le programme choisi arrive devant */
        if (!trop) hote(H_FIN, 60, 0, 0, 0);     /* il est lent : l'image tient encore */
        GetFrontProcess(&devant);
        if (MemePsn(moi, &cible) && MemePsn(moi, &devant)) {
            Activer(moi, cibleFen);
            etat = E_DESSIN;
        } else if (trop) {
            hote(H_FIN, 0, 0, 0, 0);
            fiche.exposeArret = X_DELAI;
            Fermer();
        }
        break;
    case E_DESSIN:                               /* plus rien à dessiner : on montre le vrai écran */
        if ((MemePsn(moi, &cible) && e->what == nullEvent) || trop) {
            hote(H_FIN, 0, 0, 0, 0);
            Fermer();
        } else hote(H_FIN, 60, 0, 0, 0);
        break;
    }
}
