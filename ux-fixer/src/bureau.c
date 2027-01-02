/* UX fixer - voir le bureau (d11 ; refait d'après le vrai Mac OS 9, d12).
 *
 * Rien que des moyens officiels, donc réversibles :
 *  - les autres programmes sont masqués par le Finder, comme le menu
 *    Application : « tell application "Finder" to set visible of process X
 *    to false », en Apple events. Le Finder les envoie à lui-même, à son vrai
 *    numéro : ils passent par sa file d'attente et sont traités à sa façon,
 *    quand il est prêt (jamais au milieu de notre filtre). Un à la fois : il
 *    anime chacun (13 ticks), et l'on regarde entre deux ce qui reste ;
 *  - ses propres fenêtres sont poussées hors de l'écran, comme d9 le fait de
 *    la fenêtre qu'on déplace : leur contenu et leur ordre ne changent pas.
 *
 * Tout revient, dans l'ordre d'avant : au même coin ; à Esc ; quand un autre
 * programme passe devant ; et avant tout ordre qui pourrait viser une fenêtre
 * écartée, qu'on ne voit pas : barre des menus, touche Commande, ouverture
 * d'un dossier dont la fenêtre est écartée, départ du Finder. (Il enregistre
 * la place de ses fenêtres : elles doivent être rentrées avant « Éteindre ».)
 *
 * Le travail avance étape par étape, à chaque passage dans le programme en
 * charge ; chaque étape a une limite de temps. Notre filtre n'est appelé que
 * pour le programme de devant (d12, vu dans le vrai Mac OS) : quand
 * l'utilisateur est passé dans un autre, c'est un Apple event à nous (Repere)
 * qui fait travailler le Finder derrière lui. */
#include "interne.h"

enum { B_RIEN,
       B_PASSE,              /* le Finder passe devant */
       B_MASQUE,             /* il masque les autres, un par un */
       B_LIBRE,              /* le bureau est là */
       B_RETOUR,             /* le Finder doit tout remettre */
       B_MONTRE,             /* le Finder montre les autres */
       B_ORDRE };            /* les programmes repassent devant, le dernier en dernier */
enum { MAX_PROG = 20, MAX_FEN = 48,
       ETAPE = 120,          /* au plus pour une étape, en ticks */
       INSISTER = 60,        /* redemander à ceux qui ne sont pas partis, en ticks */
       PAR_PROG = 20 };      /* ... et de plus par programme à masquer */
enum { M_A_VOIR,             /* pas encore demandé */
       M_ESSAI,              /* on ne le voit pas là où on le croyait : demandé, pour savoir */
       M_RESTE,              /* retour avant son tour : il est resté visible */
       M_PAR_NOUS,           /* masqué par nous */
       M_DEJA };             /* il l'était déjà : l'utilisateur */

Boolean bureauOuvert;
static short etat;
static unsigned long limite;
static ProcessSerialNumber finder, dernier;      /* « dernier » : à remettre devant à la fin */
static struct {
    ProcessSerialNumber psn;
    short prog, quoi, essais;                    /* sa ligne dans la table ; M_* ; demandes faites */
    Boolean dessus;                              /* il était au-dessus du Finder */
    Str31 nom;
} masques[MAX_PROG];                             /* du plus haut au plus bas */
static short nMasques;
static struct { WindowRef w; Point o; } poussees[MAX_FEN];
static short nPoussees;
static ProcessSerialNumber suite[MAX_PROG + 1];  /* à repasser devant, dans cet ordre */
static short nSuite, iSuite;
static short essai;                              /* celui qui est en M_ESSAI, ou -1 */
static long aireAvant;                           /* ... et ce qui se voyait du bureau avant */
static unsigned long insiste;                    /* depuis quand ; 0 : pas encore */
static short envoyes, traites;                   /* Apple events */
static unsigned long envoi;                      /* ... partis à ce tick */
static Boolean agi;                              /* l'utilisateur a agi depuis l'ouverture */
static Boolean choisi;                           /* il est passé dans un autre programme */
static Boolean appele;                           /* le Finder a été appelé (Appel) */
static Boolean gel;                              /* SSS montre une photo de l'écran pendant le passage */

static void Etape(short e, const ProcessSerialNumber *qui, long duree)
{
    etat = e;
    limite = TickCount() + duree;
    Reveiller(qui);
}

static Boolean Trop(void) { return (long)(TickCount() - limite) >= 0; }

/* Dans ShapeShiftShaver : l'écran reste figé (0,2 à 0,5 s) pendant que les
 * fenêtres s'en vont une à une ; on ne voit que le résultat. L'hôte retire
 * la photo de lui-même après 2 s. */
static void Geler(void)
{
    if (gel) return;
    if (!fiche.r.hote || Hote() < 1 || GetGDevice() != GetMainDevice()) return;
    HideCursor();
    gel = hote(H_DEBUT, 1, (long)&coins.ecran, 0, 0) >= 0;
    ShowCursor();
}

static void Degeler(void)
{
    if (gel) hote(H_FIN, 0, 0, 0, 0);
    gel = false;
}

static void Fin(void)
{
    Degeler();
    etat = B_RIEN;
    bureauOuvert = false;
    coins.rapide = false;
    Reveiller(NULL);
}

/* --- Apple events ---------------------------------------------------------- */

/* Désigne un objet du Finder : de telle classe, par tel moyen (nom ou
 * propriété), dans tel autre. Un « object specifier » est un AERecord d'un
 * autre type ; CreateObjSpecifier est dans une bibliothèque de plus, dont on
 * se passe. */
static OSErr Objet(DescType classe, DescType moyen, DescType type, const void *cle, Size n,
                   const AEDesc *dans, AEDesc *objet)
{
    AEDesc r;
    OSErr e = AECreateList(NULL, 0, true, (AEDescList *)&r);
    if (e != noErr) return e;
    e = AEPutParamPtr((AERecord *)&r, 'want', 'type', (Ptr)&classe, 4);
    if (e == noErr) e = AEPutParamPtr((AERecord *)&r, 'form', 'enum', (Ptr)&moyen, 4);
    if (e == noErr) e = AEPutParamPtr((AERecord *)&r, 'seld', type, (Ptr)cle, n);
    if (e == noErr) e = AEPutParamDesc((AERecord *)&r, 'from', (AEDesc *)dans);
    if (e == noErr && AECoerceDesc(&r, 'obj ', objet) != noErr) {
        *objet = r;                              /* même contenu, autre étiquette */
        objet->descriptorType = 'obj ';
        return noErr;
    }
    AEDisposeDesc(&r);
    return e;
}

static OSErr Adresser(AEEventClass classe, AEEventID id, AppleEvent *ev)       /* au Finder */
{
    AEDesc cible;
    OSErr e = AECreateDesc('psn ', (Ptr)&finder, sizeof(finder), &cible);
    if (e != noErr) return e;
    e = AECreateAppleEvent(classe, id, &cible, kAutoGenerateReturnID, kAnyTransactionID, ev);
    AEDisposeDesc(&cible);
    return e;
}

static OSErr Poster(AppleEvent *ev)              /* sans réponse, sans dialogue, sans enregistrement */
{
    AppleEvent rep;
    OSErr e = AESend(ev, &rep, 0x00000001 | 0x00000010 | 0x00001000, 0, -1, NULL, NULL);
    AEDisposeDesc((AEDesc *)ev);
    return e;
}

/* Finder : set visible of process « nom » to oui */
static OSErr Visible(ConstStr255Param nom, Boolean oui)
{
    AEDesc rien, prog, prop;
    AppleEvent ev;
    DescType pvis = 'pvis';
    OSErr e;
    rien.descriptorType = 'null';
    rien.dataHandle = NULL;
    e = Objet('prcs', 'name', 'TEXT', nom + 1, nom[0], &rien, &prog);
    if (e != noErr) return e;
    e = Objet('prop', 'prop', 'type', &pvis, 4, &prog, &prop);
    AEDisposeDesc(&prog);
    if (e != noErr) return e;
    e = Adresser('core', 'setd', &ev);
    if (e == noErr) {
        e = AEPutParamDesc((AERecord *)&ev, '----', &prop);
        if (e == noErr) e = AEPutParamPtr((AERecord *)&ev, 'data', 'bool', (Ptr)&oui, 1);
        if (e == noErr) e = Poster(&ev);
        else AEDisposeDesc((AEDesc *)&ev);
    }
    AEDisposeDesc(&prop);
    return e;
}

/* --- notre repère ----------------------------------------------------------
 * Un Apple event 'UXfx' envoyé au Finder. Il le reçoit même derrière un autre
 * programme, et le confie à Repondre, inscrite dans sa table à lui (les
 * autres programmes n'en savent rien) : notre travail se fait donc chez lui,
 * au moment où il traite ses événements. */
enum { R_RENTRER, R_FINI };                      /* tout remettre ; ce qui a été demandé avant est fait */
static UniversalProcPtr repondre;
static ProcessSerialNumber abonne;               /* le Finder où elle est inscrite */

static OSErr Repere(short quoi)
{
    AppleEvent ev;
    OSErr e = Adresser(UX_SIGNATURE, 'rep0' + quoi, &ev);
    return e == noErr ? Poster(&ev) : e;
}

static void Abonner(void)                        /* dans le Finder */
{
    if (MemePsn(&abonne, &finder)) return;
    if (AEInstallEventHandler(UX_SIGNATURE, 'rep0' + R_RENTRER, (AEEventHandlerUPP)repondre, R_RENTRER, false) == noErr
        && AEInstallEventHandler(UX_SIGNATURE, 'rep0' + R_FINI, (AEEventHandlerUPP)repondre, R_FINI, false) == noErr)
        abonne = finder;
}

static Boolean Vit(const ProcessSerialNumber *psn)                /* ce programme tourne encore */
{
    ProcessInfoRec info;
    info.processInfoLength = sizeof(info);
    info.processName = NULL;
    info.processAppSpec = NULL;
    return GetProcessInformation((ProcessSerialNumber *)psn, &info) == noErr;
}

static void Envoyer(short i, Boolean oui)
{
    OSErr e;
    if (!Vit(&masques[i].psn)) return;                            /* il a quitté */
    e = Visible(masques[i].nom, oui);
    envoi = TickCount();
    if (e == noErr) envoyes++;
    else { fiche.erreurAE = e; fiche.bureauArret = X_AE; }
}

/* Ceux que nous avons masqués, du plus bas au plus haut : Mac OS remet
 * chacun juste derrière celui de devant, l'ordre d'avant revient. */
static void Montrer(void)
{
    short i;
    envoyes = traites = 0;
    envoi = TickCount();
    for (i = nMasques - 1; i >= 0; i--) if (masques[i].quoi == M_PAR_NOUS) Envoyer(i, true);
}

/* Le Finder a tout traité : il n'a plus rien à faire (événement vide), et ses
 * Apple events sont passés devant nous ; ou, s'ils ne passent pas par là,
 * il a eu le temps. */
static Boolean Traites(const EventRecord *e)
{
    return e->what == nullEvent && (traites >= envoyes || TickCount() - envoi >= 20);
}

/* --- les fenêtres du Finder (dans son contexte) ----------------------------- */

static void Pousser(void)
{
    WindowPeek x;
    short i;
    nPoussees = 0;
    for (x = PremiereFenetre(); x && nPoussees < MAX_FEN; x = x->nextWindow)
        if (x->visible && EstDocument(x, true)) {
            poussees[nPoussees].w = (WindowRef)x;
            poussees[nPoussees].o = Origine((WindowRef)x);
            if (poussees[nPoussees].o.v < HT_LOIN / 2) nPoussees++;
        }
    for (i = 0; i < nPoussees; i++)
        MoveWindow(poussees[i].w, poussees[i].o.h, poussees[i].o.v + HT_LOIN, false);
    fiche.poussees = nPoussees;
}

static void Rentrer(void)
{
    Point o;
    short i;
    for (i = nPoussees - 1; i >= 0; i--) {
        if (!Existe(poussees[i].w)) continue;                     /* fermée entre-temps */
        o = Origine(poussees[i].w);
        if (o.v == poussees[i].o.v + HT_LOIN && o.h == poussees[i].o.h)   /* sinon : déjà déplacée */
            MoveWindow(poussees[i].w, poussees[i].o.h, poussees[i].o.v, false);
    }
    nPoussees = 0;
}

static Boolean EstPoussee(WindowRef w)
{
    short i;
    for (i = 0; i < nPoussees; i++) if (poussees[i].w == w) return true;
    return false;
}

static Boolean PousseeActive(void)               /* un ordre au clavier viserait une fenêtre écartée */
{
    WindowPeek x;
    for (x = PremiereFenetre(); x; x = x->nextWindow)
        if (x->visible && x->hilited && EstPoussee((WindowRef)x)) return true;
    return false;
}

/* --- qui se voit encore ? (dans le Finder) ---------------------------------- */

static long Aire(RgnHandle r)                    /* en pixels */
{
    static Rect rc[64];
    long a = 0;
    short n = RectsRegion((const short *)*r, rc, 64);
    if (n < 0) { rc[0] = (**r).rgnBBox; n = 1; }
    while (--n >= 0) a += (long)(rc[n].right - rc[n].left) * (rc[n].bottom - rc[n].top);
    return a;
}

static long AireBureau(void)                     /* ce qui se voit du bureau */
{
    WindowPeek b = FenetreBureau();
    return b ? Aire(((GrafPtr)b)->visRgn) : 0;
}

static void Place(short p, short bord, RgnHandle r, RgnHandle t)  /* ajoute à r les fenêtres du programme p */
{
    Rect b;
    short i;
    for (i = 0; i < NB_FENS; i++) {
        if (!fens[i].w || fens[i].prog != p || fens[i].masquee) continue;
        b = fens[i].r;
        InsetRect(&b, bord, bord);
        RectRgn(t, &b);
        UnionRgn(r, t, r);
    }
}

/* Le programme noté en k se voit-il ? 1 : oui ; 0 : non ; -1 : on ne sait pas.
 * Mac OS 9 ne le dit pas. On le voit au bureau : là où ses fenêtres seraient
 * seules (aucune autre, pas encore masquée, au même endroit), c'est elles ou
 * le bureau. Seules nulle part : on ne sait pas. */
static short SeVoit(short k)
{
    RgnHandle seul = NewRgn(), autres = NewRgn(), t = NewRgn();
    WindowPeek x, b = FenetreBureau();
    Point z;
    GrafPtr garde;
    short j, vu = masques[k].quoi == M_A_VOIR;                    /* faute de mieux */
    long a;
    if (seul && autres && t && b) {
        Place(masques[k].prog, 3, seul, t);
        SectRgn(seul, GetGrayRgn(), seul);
        for (j = 0; j < nMasques; j++)
            if (j != k && masques[j].quoi == M_A_VOIR) Place(masques[j].prog, 0, autres, t);
        for (x = PremiereFenetre(); x; x = x->nextWindow)         /* celles du Finder qui restent (onglets) */
            if (x->visible && x != b) UnionRgn(autres, x->strucRgn, autres);
        DiffRgn(seul, autres, seul);
        a = Aire(seul);
        GetPort(&garde);
        SetPort((GrafPtr)b);
        z.h = z.v = 0;
        LocalToGlobal(&z);
        SetPort(garde);
        CopyRgn(((GrafPtr)b)->visRgn, t);
        OffsetRgn(t, z.h, z.v);
        DiffRgn(seul, t, seul);                                   /* le bureau y est caché... */
        vu = a < 64 ? -1 : Aire(seul) > a / 2;                    /* ... donc par lui */
    }
    if (seul) DisposeRgn(seul);
    if (autres) DisposeRgn(autres);
    if (t) DisposeRgn(t);
    return vu;
}

/* Le prochain à masquer, ou -1. D'abord ceux qui se voient. Puis les autres :
 * masqués par l'utilisateur (ils ne doivent pas revenir avec les nôtres), ou
 * ailleurs que là où on les croyait ? On demande quand même, et le bureau
 * dit s'il y a gagné (M_ESSAI). Enfin, ceux qui ont résisté : le Finder ne
 * connaît pas tout de suite un programme qui vient de s'ouvrir (vu avec un
 * tableau de bord). */
static short Prochain(void)
{
    short k, doute = -1;
    for (k = 0; k < nMasques; k++) {
        if (masques[k].quoi != M_A_VOIR) continue;
        if (SeVoit(k) > 0) return k;
        if (doute < 0) doute = k;
    }
    if (doute >= 0) {
        masques[doute].quoi = M_ESSAI;
        return doute;
    }
    if (!insiste) insiste = TickCount() | 1;
    if (TickCount() - insiste >= INSISTER || fiche.erreurAE) return -1;
    for (k = 0; k < nMasques; k++)
        if (masques[k].quoi == M_PAR_NOUS && (doute < 0 || masques[k].essais < masques[doute].essais)
            && SeVoit(k) > 0) doute = k;                          /* le moins souvent demandé */
    return doute;
}

/* --- le déroulement --------------------------------------------------------- */

/* Le Finder doit tout remettre. Devant, il le fera à son prochain événement,
 * notre filtre y veille ; derrière un autre programme, il faut l'appeler. */
static void Appel(void)
{
    ProcessSerialNumber devant;
    if (GetFrontProcess(&devant) != noErr || MemePsn(&devant, &finder)) return;
    appele = true;
    if (Repere(R_RENTRER) != noErr)
        SetFrontProcess(&finder);                /* ce programme ignore les Apple events : le Finder devant, un instant */
}

static void Retour(void)
{
    Etape(B_RETOUR, &finder, ETAPE);
    appele = false;
    Appel();
}

static void Revenir(void)
{
    Geler();
    Retour();
}

/* L'utilisateur donne un ordre au Finder : ses fenêtres reviennent avant
 * qu'il l'exécute, les autres programmes ensuite, et le Finder reste
 * devant. L'écran n'est pas figé : un menu va s'y dérouler. */
static void Obeir(void)
{
    dernier = finder;
    choisi = true;
    Rentrer();
    Retour();
}

static void ToutRemettre(void)                   /* dans le Finder */
{
    short k;
    if (essai >= 0) masques[essai].quoi = M_PAR_NOUS;             /* demandé, pas encore vu : dans le doute, le montrer */
    essai = -1;
    for (k = 0; k < nMasques; k++)
        if (masques[k].quoi == M_A_VOIR && SeVoit(k) > 0) masques[k].quoi = M_RESTE;
    Rentrer();
    Recenser(&finder);
    Montrer();
    Repere(R_FINI);                              /* arrivera après les demandes de Montrer */
    Etape(B_MONTRE, &finder, ETAPE);
}

static Boolean TrouverFinder(void)
{
    ProcessInfoRec info;
    short k;
    finder.highLongOfPSN = 0;
    finder.lowLongOfPSN = kNoProcess;
    for (k = 0; k < 64 && GetNextProcess(&finder) == noErr; k++) {
        info.processInfoLength = sizeof(info);
        info.processName = NULL;
        info.processAppSpec = NULL;
        if (GetProcessInformation(&finder, &info) == noErr
            && info.processSignature == 'MACS' && info.processType == 'FNDR') return true;
    }
    return false;
}

/* Les programmes qui ont des fenêtres, d'après la table, du plus haut au plus
 * bas. Rend le nombre de fenêtres du Finder. */
static short Noter(void)
{
    short idx[NB_FENS], n = Pile(idx), i, k, p, f = LigneFinder(), siennes = 0;
    nMasques = 0;
    for (i = 0; i < n; i++) {
        p = fens[idx[i]].prog;
        if (p == f) {
            if (fens[idx[i]].doc) siennes++;
            continue;
        }
        if (progs[p].fond || nMasques == MAX_PROG) continue;
        for (k = 0; k < nMasques && masques[k].prog != p; k++) ;
        if (k < nMasques) continue;
        masques[nMasques].psn = progs[p].psn;
        masques[nMasques].prog = p;
        masques[nMasques].quoi = M_A_VOIR;
        masques[nMasques].essais = 0;
        masques[nMasques].dessus = f < 0 || progs[p].quand > progs[f].quand;
        for (k = 0; k <= progs[p].nom[0]; k++) masques[nMasques].nom[k] = progs[p].nom[k];
        nMasques++;
    }
    return siennes;
}

/* Le coin est touché ; ici, le programme de devant, sur un événement vide */
void BureauDemande(const ProcessSerialNumber *moi)
{
    short p;
    if (etat == B_LIBRE) { Revenir(); return; }
    if (etat != B_RIEN) return;
    fiche.bureauArret = 0;
    p = Recenser(moi);
    if (p >= 0 && progs[p].modale) { fiche.bureauArret = X_MODALE; return; }
    if (!TrouverFinder()) { fiche.bureauArret = X_FINDER; return; }
    Purger();
    if (Noter() == 0 && nMasques == 0) { fiche.bureauArret = X_VIDE; return; }
    fiche.masques = fiche.erreurAE = 0;
    insiste = 0;
    essai = -1;
    dernier = *moi;
    choisi = false;
    bureauOuvert = true;
    nPoussees = -1;                              /* pas encore poussées */
    Geler();
    if (!MemePsn(moi, &finder)) SetFrontProcess(&finder);
    Etape(B_PASSE, &finder, ETAPE);
}

static void Ouvrir(void)
{
    ProcessSerialNumber devant;
    if (GetFrontProcess(&devant) == noErr && !MemePsn(&devant, &finder)) {
        dernier = devant;                        /* l'utilisateur est déjà ailleurs : tout remettre */
        choisi = true;
        Revenir();
        return;
    }
    Etape(B_LIBRE, NULL, 0);
    if (ExposePossible()) hote(H_PHOTO, 1, (long)&coins.ecran, 0, 0);   /* le fond d'Exposé, enfin entier */
    Degeler();
    fiche.bureaux++;
    coins.depuis = TickCount();
    coins.rapide = true;
}

/* Remettre devant, l'un après l'autre, ceux qui étaient au-dessus du Finder ;
 * si l'utilisateur est passé ailleurs entre-temps, on le laisse là. */
static void Remonter(void)
{
    ProcessSerialNumber devant;
    short i;
    if (GetFrontProcess(&devant) == noErr && !MemePsn(&devant, &finder)) {
        dernier = devant;
        choisi = true;
    }
    nSuite = iSuite = 0;
    if (!choisi)
        for (i = nMasques - 1; i >= 0; i--)
            if (masques[i].dessus && (masques[i].quoi == M_PAR_NOUS || masques[i].quoi == M_RESTE)
                && !MemePsn(&masques[i].psn, &dernier) && Vit(&masques[i].psn)) suite[nSuite++] = masques[i].psn;
    if (Vit(&dernier)) suite[nSuite++] = dernier;
    if (nSuite == 0) { Fin(); return; }
    SetFrontProcess(&suite[0]);
    Etape(B_ORDRE, &suite[0], ETAPE);
}

/* Masquer le suivant ; quand il n'y en a plus, le bureau est là */
static void Masquer(void)
{
    short k;
    if (essai >= 0) {                            /* le bureau s'est-il agrandi ? */
        masques[essai].quoi = AireBureau() > aireAvant + 64 ? M_PAR_NOUS : M_DEJA;
        if (masques[essai].quoi == M_PAR_NOUS) fiche.masques++;
        essai = -1;
    }
    k = Trop() ? -1 : Prochain();
    if (k < 0) {
        if (Trop()) fiche.bureauArret = X_DELAI;
        else if (fiche.masques == 0 && nPoussees == 0) {          /* le bureau était déjà libre */
            fiche.bureauArret = X_VIDE;
            if (!MemePsn(&dernier, &finder)) SetFrontProcess(&dernier);
            Fin();
            return;
        }
        Ouvrir();
        return;
    }
    if (masques[k].quoi == M_ESSAI) {
        essai = k;
        aireAvant = AireBureau();
    } else {
        masques[k].quoi = M_PAR_NOUS;
        if (masques[k].essais == 0) fiche.masques++;
    }
    masques[k].essais++;
    envoyes = traites = 0;
    Envoyer(k, false);
}

static OSType Evenement(const EventRecord *e)    /* Apple event : son identité est rangée dans « where » */
{
    return (OSType)(unsigned short)e->where.v << 16 | (unsigned short)e->where.h;
}

/* L'utilisateur agit pendant que le bureau est dégagé, ou qu'il se dégage */
static void Agir(EventRecord *e)
{
    WindowRef w = NULL;
    switch (e->what) {
    case keyDown:
    case autoKey:
        if ((e->message & charCodeMask) == 0x1B || PousseeActive()) {     /* Esc ; ou une touche perdue */
            Avaler(e);
            Revenir();
        } else if (e->modifiers & cmdKey) Obeir();
        agi = true;
        break;
    case mouseDown:
        agi = true;
        if (FindWindow(e->where, &w) == inMenuBar) Obeir();
        break;
    case activateEvt:
        if (agi && (e->modifiers & activeFlag) && EstPoussee((WindowRef)e->message)) Obeir();
        break;
    }
}

static void DansLeFinder(EventRecord *e, const ProcessSerialNumber *moi)
{
    ProcessSerialNumber devant;
    Boolean vide = e->what == nullEvent;
    Boolean haut = e->what == kHighLevelEvent;

    if (haut && (Evenement(e) == 'quit' || Evenement(e) == 'shut' || Evenement(e) == 'rest')) {
        if (etat < B_RETOUR) Obeir();            /* il s'en va, ou le Mac s'éteint : tout rentrer d'abord */
        return;
    }
    if (haut && e->message == 'core' && Evenement(e) == 'setd') traites++;
    if (gel && hote(H_BOUGE, 0, 0, 0, 0) < 0) gel = false;        /* d12 : signe de vie, la photo reste */

    if (etat == B_PASSE && nPoussees < 0) {
        Abonner();
        Pousser();
        agi = false;
    }
    if (etat < B_RETOUR) Agir(e);
    switch (etat) {
    case B_PASSE:
        GetFrontProcess(&devant);
        if (MemePsn(moi, &devant) && vide) {
            Etape(B_MASQUE, moi, ETAPE + nMasques * PAR_PROG);
            Masquer();
        }
        break;
    case B_MASQUE:
        if (Traites(e) || Trop()) Masquer();
        break;
    case B_RETOUR:
        ToutRemettre();
        break;
    case B_MONTRE:
        if (Traites(e) || Trop()) Remonter();    /* Trop : un menu resté déroulé, par exemple ; tout est demandé */
        break;
    }
}

/* Le Finder a reçu notre repère */
static pascal OSErr Repondre(const AppleEvent *ev, AppleEvent *rep, long quoi)
{
    (void)ev; (void)rep;
    if (quoi == R_RENTRER && etat == B_RETOUR) ToutRemettre();
    else if (quoi == R_FINI && etat == B_MONTRE) Remonter();
    return noErr;
}

/* Au démarrage, la zone système étant la zone courante */
Boolean BureauPreparer(void)
{
    repondre = NewRoutineDescriptor((ProcPtr)Repondre, 0x0FE0, kPowerPCISA);      /* pascal OSErr (ptr, ptr, long) */
    return repondre != NULL && FenetresPreparer();
}

/* Chaque événement du programme de devant, tant que le bureau est ouvert
 * (événements vides compris) */
void BureauEvenement(EventRecord *e, const ProcessSerialNumber *moi)
{
    ProcessSerialNumber devant;
    Boolean arrive;

    if (etat == B_ORDRE) {                       /* le dernier : attendre aussi qu'il ait dessiné */
        GetFrontProcess(&devant);
        arrive = MemePsn(&devant, &suite[iSuite]);
        if (arrive && MemePsn(moi, &devant) && (e->what == nullEvent || iSuite + 1 < nSuite)) ;
        else if (!Trop()) return;
        else if (!arrive) {
            if (!MemePsn(&devant, &finder)) { Fin(); return; }    /* l'utilisateur est allé ailleurs */
            fiche.bureauArret = X_DELAI;
        }
        if (++iSuite >= nSuite) { Fin(); return; }
        SetFrontProcess(&suite[iSuite]);
        Etape(B_ORDRE, &suite[iSuite], ETAPE);
        return;
    }
    if (MemePsn(moi, &finder)) { DansLeFinder(e, moi); return; }
    GetFrontProcess(&devant);
    if (!MemePsn(moi, &devant)) return;
    switch (etat) {
    case B_PASSE:
        if (Trop()) fiche.bureauArret = X_DELAI; /* le Finder ne passe pas devant (un dialogue ?) */
        else if (MemePsn(moi, &dernier)) return; /* il va le faire ; sinon, l'utilisateur est déjà ailleurs */
        SetFrontProcess((ProcessSerialNumber *)moi);              /* qu'il ne le fasse pas plus tard */
        if (nPoussees < 0) { Fin(); return; }
        /* ses fenêtres sont déjà parties : tout remettre */
    case B_MASQUE:
    case B_LIBRE:                                /* l'utilisateur est passé dans ce programme */
        dernier = *moi;
        choisi = true;
        Revenir();
        break;
    case B_RETOUR:
        if (!appele) { Appel(); return; }        /* parti du Finder avant qu'il ait tout remis */
        if (!Trop()) return;
        fiche.bureauArret = X_DELAI;
        if (!Vit(&finder)) {                     /* il a disparu en route, et ses fenêtres avec lui */
            fiche.bureauArret = X_FINDER;
            Fin();
            return;
        }
        SetFrontProcess(&finder);                /* il n'a pas répondu : devant, notre filtre le trouvera */
        Etape(B_RETOUR, &finder, 5 * ETAPE);
        break;
    case B_MONTRE:                               /* tout est demandé, il le fera */
        if (Trop()) Remonter();
        break;
    }
}
