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
 *     qu'il ait dessiné, une seconde au plus.
 *  Les images entières. Mac OS ne garde pas ce qui est couvert : une fenêtre
 *  jamais vue entière avait du gris.
 *  1 bis (d16). Avant d'ouvrir, une demi-seconde au plus, l'écran figé par
 *     l'hôte : chaque programme redessine ses fenêtres couvertes sans qu'elles
 *     bougent (images.c). Exposé s'ouvre avec des fenêtres, plus avec du gris.
 *  2 bis. S'il en reste, la même chose derrière Exposé ouvert.
 *  2 ter (d15, idée d'Alex). Et s'il en reste encore, chacune passe devant une
 *     fois, derrière l'image d'Exposé : « la tournée », plus bas. */
#include "interne.h"

enum { E_RIEN, E_APPEL, E_IMAGES, E_DESSOUS, E_TOURNEE, E_CHOIX, E_DESSIN };
enum { ATTENTE = 8,          /* réponses à l'appel, en ticks */
       PAS = 24,             /* étapes de l'animation ; ouvrir : 0,4 s (d16 : 0,17 s, trop vite pour Alex)... */
       RETOUR = 15,          /* ... revenir : un quart de seconde... */
       LENT = 8,             /* ... et Majuscule enfoncée : huit fois plus lent, comme dans Mac OS X */
       AVANT = 30,           /* ticks : les images entières, avant d'ouvrir */
       NOIR = 45,            /* le fond, assombri de 45 % */
       MARGE = 16,           /* autour des fenêtres */
       FICHES = 64,          /* au plus, pour l'hôte */
       OUBLI = 3600 };       /* une minute sans rien : on referme */
enum { I_BUREAU = 1, I_CADRE, I_NOM, I_NOMS = 0x40000000 };       /* images qui ne sont pas des fenêtres */

Boolean exposeAttend;
static Boolean imagesAvant;                      /* d16 : images.c ; faux dans le Mac simulé, qui ne sait pas le jouer (il répond 1002) */
Boolean tourneeAutres = true;                    /* d15 : la tournée visite aussi les programmes de derrière (étape 2) */
static short etat;
static unsigned long limite;
static ProcessSerialNumber cible;                /* E_CHOIX, E_DESSIN : le programme choisi */
static WindowRef cibleFen;

/* La liste : du dessous au dessus */
static short nListe;
static short liste[UX_FENETRES], rang[UX_FENETRES];
static Rect vraie[UX_FENETRES], place[UX_FENETRES];
static HoteFiche fiches[FICHES];
static Boolean tClicVu, tEsc;                    /* ce que l'utilisateur a fait pendant qu'on travaillait dessous */
static Point tClic;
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
    short idx[NB_FENS], n = PileAvec(idx, true), i, j, m = 0;
    const Fenetre *f;
    for (i = 0; i < n && m < UX_FENETRES; i++) {                  /* du dessus au dessous */
        f = &fens[idx[i]];
        if (!f->doc || progs[f->prog].exclu || progs[f->prog].fond) continue;
        /* d15 : les programmes masqués (menu Application) sont montrés aussi, avec leur dernière image ; un clic
         * les fait revenir. Case « Programmes masqués » décochée : comme Mac OS X Tiger, ils restent dehors */
        if ((f->masquee || progs[f->prog].cache) && ((fiche.r.sans & SANS_MASQUES) || !f->photo)) continue;
        if (f->r.right <= coins.ecran.left || f->r.left >= coins.ecran.right
            || f->r.bottom <= coins.ecran.top || f->r.top >= coins.ecran.bottom) continue;
        liste[m++] = idx[i];
    }
    for (i = 0; i < m / 2; i++) { j = liste[i]; liste[i] = liste[m - 1 - i]; liste[m - 1 - i] = j; }
    fiche.entieres = 0;
    for (i = 0; i < m; i++) {
        f = &fens[liste[i]];
        vraie[i] = Part(&f->r);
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
            if (i != vise && tNoms[i].right && !fens[liste[i]].entiere) MettreNom(&n, I_NOMS + fens[liste[i]].id, &place[i], &tNoms[i]);
        if (vise >= 0 && taille.right) MettreNom(&n, I_NOM, &place[vise], &taille);
    }
    return hote(H_MONTRE, n, (long)fiches, (long)NOIR * k / PAS, 1) >= 0;
}

static void Tick(void)                           /* attend le tick suivant ; l'hôte se repose */
{
    unsigned long t = TickCount();
    while (TickCount() == t) hote(H_ATTEND, 0, 0, 0, 0);
}

static Boolean Animer(short de, short a)         /* à l'heure des ticks : aussi long sur un ordinateur lent */
{
    const unsigned long t0 = TickCount();
    long duree = de < a ? PAS : RETOUR, t;
    if (!fiche.r.anime) return Montrer(a, -1);
    if (ToucheTenue(0x38)) duree *= LENT;
    for (;;) {
        t = (long)(TickCount() - t0);
        if (t >= duree) return Montrer(a, -1);
        if (!Montrer((short)(de + (a - de) * t / duree), -1)) return false;
        Tick();
    }
}

/* La fenêtre sous la souris, son nom prêt ; -1 : aucune */
static short visee = -1;
static short Viser(void)
{
    Point p;
    short sous;
    Souris(&p);
    sous = SousPoint(place, nListe, p);
    if (sous != visee) {
        visee = sous;
        taille.right = 0;
        if (sous >= 0) Nom(I_NOM, fens[liste[sous]].nom);
    }
    return sous;
}

/* --- le choix ------------------------------------------------------------------- */

/* Rend la fenêtre choisie, ou -1. Le bouton est relâché au retour. */
static short Choisir(void)
{
    short vise = -2, sous, clic = -2, calme = 0;
    EventRecord touche;
    unsigned long depuis = TickCount();

    coins.depuis = depuis;
    coins.rapide = true;
    for (;;) {
        sous = Viser();
        if (sous != vise) {
            vise = sous;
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

static void Noms(void)                           /* le nom des fenêtres jamais vues entières */
{
    const Fenetre *f;
    short i, k;
    for (i = k = 0; i < nListe; i++) {
        f = &fens[liste[i]];
        if (tNoms[i].right) hote(H_OUBLIE, I_NOMS + f->id, 0, 0, 0);
        tNoms[i].right = 0;
        if (!f->entiere && nListe + k + 4 < FICHES && Nom(I_NOMS + f->id, f->nom)) { tNoms[i] = taille; k++; }
    }
}

static Boolean TourneePartir(const ProcessSerialNumber *moi);
static void Finir(const ProcessSerialNumber *moi, short choix);

static void Ouvrir(const ProcessSerialNumber *moi)
{
    static const unsigned long bleu = 0x004A90E2;                 /* le cadre de la fenêtre pointée */
    static const Rect un = {0, 0, 1, 1};
    Rect zone;
    short i;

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
    visee = -1;
    tClicVu = tEsc = false;
    for (i = 0; i < nListe; i++) tNoms[i].right = 0;
    Noms();
    InitCursor();                                /* la flèche */
    if (!Animer(0, PAS)) { fiche.exposeArret = X_HOTE; Finir(moi, -1); return; }
    fiche.exposes++;
    if (imagesAvant && ImagesReste(true)) {      /* la suite vient par ExposeEvenement, puis Finir */
        etat = E_DESSOUS;
        coins.rapide = true;
        return;
    }
    if (TourneePartir(moi)) return;              /* d15 : de même */
    Finir(moi, Choisir());
}

static void Finir(const ProcessSerialNumber *moi, short choix)
{
    const Fenetre *f;
    short i;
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
    visee = -1;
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

/* --- la tournée (d15) -----------------------------------------------------------------
 * L'image d'Exposé est à l'écran, tenue par l'hôte ; dessous, le vrai Mac OS
 * tourne, et l'on n'en voit rien. On rend donc la main, et à chaque passage :
 *  1. dans le programme de devant, chaque vraie fenêtre sans image entière
 *     passe devant (Activer : ses palettes restent au-dessus) ; le programme
 *     la dessine ; photo ; elle retourne exactement d'où elle vient
 *     (Reculer), et la fenêtre active d'avant le redevient. Une à la fois :
 *     le programme ne voit jamais qu'un échange entre deux fenêtres ;
 *  2. puis les programmes de derrière, du plus profond au plus proche : à
 *     son tour devant, chacun est photographié (ses fenêtres ne sont plus
 *     couvertes par celles des autres) et fait son étape 1. Dans cet ordre,
 *     et en finissant par le programme de départ, l'ordre des programmes est
 *     à la fin celui du début. Un programme exclu ou arrêté sur un dialogue
 *     ne peut pas être dérangé : la tournée ne va pas plus profond que lui,
 *     sinon il se retrouverait derrière les autres.
 * Un programme masqué n'est pas réveillé. Une fenêtre n'y passe qu'une fois :
 * son image reste. Un clic, Esc, le coin : on finit le geste en cours, on
 * rentre, et le clic vaut comme dans Exposé. Trois secondes au plus. Rentrer,
 * c'est passer quand même par chaque programme qui restait à visiter, sans
 * rien y faire : s'arrêter en route laisserait les programmes dans un autre
 * ordre (trouvé par le Mac simulé).
 * Case « Images entières » décochée : rien de tout cela. */
enum { T_ARRIVE, T_SUIVANTE, T_DESSIN, T_REPOS, T_VOYAGE, T_RENTRE };
enum { T_DOCS = 16,          /* fenêtres d'un programme */
       T_BUDGET = 180,       /* ticks, en tout */
       T_PATIENCE = 40,      /* pour dessiner une fenêtre */
       T_TRAJET = 90 };      /* pour qu'un programme arrive devant */
static ProcessSerialNumber tOrigine, tVers;
static short tProgs[NB_PROGS], tN, tI, tPas, tK, tNDocs, tCalme, tLigne;
static WindowRef tDocs[T_DOCS];
static unsigned long tFin, tLimite, tQuand;

static short LigneDe(const ProcessSerialNumber *psn)
{
    short i;
    for (i = 0; i < NB_PROGS; i++) if (progs[i].pris && MemePsn(&progs[i].psn, psn)) return i;
    return -1;
}

static Boolean AFaire(short q)                   /* une vraie fenêtre montrée, listée, sans image entière */
{
    short i;
    for (i = 0; i < nListe; i++)
        if (fens[liste[i]].prog == q && !fens[liste[i]].masquee && !fens[liste[i]].entiere) return true;
    return false;
}

static Boolean Montre(short q)                   /* il a une fenêtre qui se montre : il n'est pas masqué */
{
    short i;
    for (i = 0; i < NB_FENS; i++) if (fens[i].w && fens[i].prog == q && !fens[i].masquee) return true;
    return false;
}

/* w retourne juste derrière « devantElle », où elle était ; « premiere » redevient la fenêtre active */
static void Reculer(WindowRef w, WindowRef devantElle, WindowRef premiere)
{
    if (!Existe(w) || !Existe(devantElle) || !Existe(premiere)) return;
    SendBehind(w, devantElle);                   /* vers l'arrière : Mac OS redessine lui-même ce qui se découvre */
    if (((WindowPeek)w)->hilited) HiliteWindow(w, false);
    if (!((WindowPeek)premiere)->hilited) HiliteWindow(premiere, true);
    *(WindowRef volatile *)Basse(0x0A68) = w;                     /* CurDeactive, CurActivate : comme Activer */
    *(WindowRef volatile *)Basse(0x0A64) = premiere;
}

static Boolean TourneePartir(const ProcessSerialNumber *moi)
{
    short ordre[NB_PROGS], n = 0, i, j, p0 = LigneDe(moi), fond = 0;
    if ((fiche.r.sans & SANS_ENTIERES) || p0 < 0) return false;
    for (i = 0; i < NB_PROGS; i++) {             /* les programmes qui se montrent, du plus récemment devant au plus ancien */
        if (!progs[i].pris || progs[i].fond || i == p0 || !Montre(i)) continue;
        for (j = n++; j > 0 && progs[i].quand > progs[ordre[j - 1]].quand; j--) ordre[j] = ordre[j - 1];
        ordre[j] = i;
    }
    for (i = 0; i < n; i++) {                    /* jusqu'où aller : le plus profond qui en a besoin, sans passer un obstacle */
        if (progs[ordre[i]].exclu || progs[ordre[i]].modale) break;
        if (AFaire(ordre[i])) fond = i + 1;
    }
    /* L'ordre des programmes n'est connu que par « quand » : la dernière fois que chacun a été vu devant. Un seul jamais
     * vu devant (lancé derrière), et l'on ne sait plus qui est sur qui : pas d'étape 2, plutôt que de les mélanger. */
    for (i = 0; i < n; i++) if (progs[ordre[i]].quand == 0) fond = 0;
    if (!tourneeAutres) fond = 0;
    tN = 0;
    if (AFaire(p0)) tProgs[tN++] = p0;           /* celui de devant d'abord : sans changer de programme */
    for (i = fond - 1; i >= 0; i--) tProgs[tN++] = ordre[i];
    if (tN == 0) return false;
    tOrigine = *moi;
    tFin = TickCount() + T_BUDGET;
    tI = 0;
    if (tProgs[0] == p0) tPas = T_ARRIVE;
    else {
        tVers = progs[tProgs[0]].psn;
        SetFrontProcess(&tVers);
        tLimite = TickCount() + T_TRAJET;
        tPas = T_VOYAGE;
    }
    etat = E_TOURNEE;
    coins.rapide = true;
    coins.depuis = TickCount();
    fiche.tournees++;
    return true;
}

static void TourneeFinir(const ProcessSerialNumber *moi)
{
    Point p;
    short choix;
    Noms();                                      /* celles qui ont maintenant toute leur image perdent leur nom */
    Montrer(PAS, -1);
    if (tEsc) choix = -1;
    else if (tClicVu) { p = tClic; choix = SousPoint(place, nListe, p); }
    else choix = Choisir();
    Finir(moi, choix);
}

static void TourneeSuite(const ProcessSerialNumber *moi)   /* au programme suivant, ou on rentre */
{
    tI++;
    if (tI < tN) tVers = progs[tProgs[tI]].psn;
    else if (MemePsn(moi, &tOrigine)) { TourneeFinir(moi); return; }
    else { tVers = tOrigine; tI = tN; }
    SetFrontProcess(&tVers);
    Reveiller(&tVers);
    tLimite = TickCount() + T_TRAJET;
    tPas = tI < tN ? T_VOYAGE : T_RENTRE;
}

/* Ce que fait l'utilisateur pendant ce temps est pour Exposé, pas pour les fenêtres qu'il ne voit pas */
static void Prendre(EventRecord *e)
{
    if (e->what == mouseDown) {
        if (!tClicVu) { tClicVu = true; tClic = e->where; }
        Avaler(e);
    } else if (e->what == keyDown || e->what == autoKey) {
        if ((e->message & charCodeMask) == 0x1B) tEsc = true;
        Avaler(e);
    } else if (e->what == mouseUp || e->what == keyUp) Avaler(e);
    if (ToucheTenue(0x35) || coins.demande != COIN_AUCUN) tEsc = true;
    coins.depuis = TickCount();
    if (!Montrer(PAS, Viser())) tEsc = true;     /* (et signe de vie pour l'hôte, qui tient l'image) */
}

static void Tournee(EventRecord *e, const ProcessSerialNumber *moi)
{
    ProcessSerialNumber devant;
    WindowPeek x;
    Boolean presse, tard;
    short p, i;

    Prendre(e);
    presse = tClicVu || tEsc || (long)(TickCount() - tFin) >= 0;
    tard = (long)(TickCount() - tLimite) >= 0;
    GetFrontProcess(&devant);
    if (!MemePsn(moi, &devant)) return;          /* seul le programme de devant travaille */

    switch (tPas) {
    case T_VOYAGE:
    case T_RENTRE:
        if (MemePsn(moi, &tVers)) {
            if (e->what != nullEvent && !tard) return;            /* il s'installe encore */
            if (tPas == T_RENTRE) { TourneeFinir(moi); return; }
            tPas = T_ARRIVE;
        } else {
            if (tard) {                                           /* il n'est pas venu : on n'insiste pas */
                if (tPas == T_RENTRE) TourneeFinir(moi);
                else TourneeSuite(moi);
            }
            return;
        }
        /* suite : T_ARRIVE */
    case T_ARRIVE:
        p = Recenser(moi);
        tNDocs = 0;
        if (p >= 0 && !progs[p].modale && !progs[p].exclu && !presse) {
            Photographier(p, false);
            for (x = PremiereFenetre(); x && tNDocs < T_DOCS; x = x->nextWindow) {
                if (!x->visible) continue;
                if (x->windowKind == dialogKind && !x->goAwayFlag) { tNDocs = 0; break; }
                if (EstDocument(x, progs[p].finder)) tDocs[tNDocs++] = (WindowRef)x;
            }
        }
        tK = 1;                                  /* la première est devant : elle vient d'être prise */
        tPas = T_SUIVANTE;
        /* suite */
    case T_SUIVANTE:
        p = LigneDe(moi);
        for (tLigne = -1; p >= 0 && !presse && tK < tNDocs; tK++) {
            for (i = 0; i < NB_FENS; i++)
                if (fens[i].w == tDocs[tK] && fens[i].prog == p && !fens[i].masquee && !fens[i].entiere && Existe(tDocs[tK])) break;
            if (i < NB_FENS) { tLigne = i; break; }
        }
        if (tLigne < 0) { TourneeSuite(moi); return; }
        tQuand = fens[tLigne].quand;
        Activer(moi, tDocs[tK]);
        tLimite = TickCount() + T_PATIENCE;
        tCalme = 0;
        tPas = T_DESSIN;
        return;
    case T_DESSIN:                               /* son programme la dessine : plus rien à redessiner, deux passages de suite */
        if (Existe(tDocs[tK]) && !tard) {
            if (e->what == nullEvent && EmptyRgn(((WindowPeek)tDocs[tK])->updateRgn)) tCalme++;
            else if (e->what == updateEvt || e->what == activateEvt) tCalme = 0;
            if (tCalme < 2) return;
        }
        p = Recenser(moi);
        if (p >= 0) Photographier(p, true);       /* elle seule : les autres ont leur image, prise quand elles étaient actives */
        Reculer(tDocs[tK], tDocs[tK - 1], tDocs[0]);
        tLimite = TickCount() + T_PATIENCE;
        tCalme = 0;
        tPas = T_REPOS;
        return;
    case T_REPOS:                                /* et il remet de l'ordre chez lui : la fenêtre active d'avant l'est de nouveau */
        if (e->what == nullEvent) tCalme++;
        if (tCalme < 2 && !tard) return;
        Recenser(moi);
        if (tLigne >= 0 && fens[tLigne].w == tDocs[tK]) fens[tLigne].quand = tQuand;    /* elle n'a pas été « utilisée » */
        tK++;
        tPas = T_SUIVANTE;
        return;
    }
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
    imagesAvant = Hote() < 1000;
    if (imagesAvant) ImagesPreparer();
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
        if (e->what == keyDown && (e->message & charCodeMask) == 0x1B) { Avaler(e); Fermer(); break; }        /* déjà regretté */
        if (MemePsn(moi, &devant) && e->what == nullEvent && Complet(trop)) {
            Examiner(true);
            /* l'hôte tient une photo de l'écran pendant que les fenêtres couvertes se redessinent */
            if (imagesAvant && ImagesReste(false) && hote(H_DEBUT, 1, (long)&coins.ecran, 0, 0) >= 0 && ImagesDebut()) {
                etat = E_IMAGES;
                limite = TickCount() + AVANT;
            } else Ouvrir(moi);
        } else if ((long)(TickCount() - limite) > 60) Fermer();
        break;
    case E_IMAGES:
        GetFrontProcess(&devant);
        if (e->what == mouseDown || e->what == keyDown || !MemePsn(moi, &devant)) {
            ImagesFin();                         /* l'utilisateur fait autre chose : on le laisse */
            if (e->what == keyDown && (e->message & charCodeMask) == 0x1B) Avaler(e);      /* Esc était pour nous */
            hote(H_FIN, 0, 0, 0, 0);
            Fermer();
        } else {
            hote(H_BOUGE, 0, 0, 0, 0);           /* signe de vie : la photo reste */
            if (!ImagesSuite(e, trop)) Ouvrir(moi);
        }
        break;
    case E_DESSOUS:                              /* la même chose, derrière Exposé ouvert */
        GetFrontProcess(&devant);
        if (!MemePsn(moi, &devant)) { ImagesFin(); Finir(moi, -1); break; }
        Prendre(e);
        if (tClicVu || tEsc) ImagesFin();        /* le choix n'attend pas */
        else if (ImagesSuite(e, false)) break;
        if (tClicVu || tEsc || !TourneePartir(moi)) TourneeFinir(moi);
        break;
    case E_TOURNEE:
        Tournee(e, moi);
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
