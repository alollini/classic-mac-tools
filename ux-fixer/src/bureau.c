/* UX fixer - voir le bureau (d11 ; ORCHESTRE 005, section 4).
 *
 * Rien que des moyens officiels, donc réversibles :
 *  - les autres programmes sont masqués par le Finder, comme le menu
 *    Application : « tell application "Finder" to set visible of process X
 *    to false », en Apple events. Le Finder les envoie à lui-même, à son vrai
 *    numéro : ils passent par sa file d'attente et sont traités à sa façon,
 *    quand il est prêt (jamais au milieu de notre filtre) ;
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
 * charge ; chaque étape a une limite de temps. */
#include "interne.h"

enum { B_RIEN,
       B_APPEL,              /* les programmes recensent leurs fenêtres */
       B_PASSE,              /* le Finder passe devant */
       B_MASQUE,             /* le Finder masque les autres */
       B_LIBRE,              /* le bureau est là */
       B_RETOUR,             /* le Finder doit tout remettre */
       B_MONTRE,             /* le Finder montre les autres */
       B_ORDRE };            /* les programmes repassent devant, le dernier en dernier */
enum { MAX_PROG = 20, MAX_FEN = 48,
       ATTENTE = 8,          /* réponses à l'appel, en ticks */
       ETAPE = 120 };        /* au plus pour une étape */

Boolean bureauOuvert;
static short etat;
static unsigned long limite;
static ProcessSerialNumber finder, dernier;      /* « dernier » : à remettre devant à la fin */
static struct { ProcessSerialNumber psn; Str31 nom; } masques[MAX_PROG];   /* du plus haut au plus bas */
static short nMasques, nDessus;                  /* dont ceux qui étaient au-dessus du Finder */
static struct { WindowRef w; Point o; } poussees[MAX_FEN];
static short nPoussees;
static ProcessSerialNumber suite[MAX_PROG + 1];  /* à repasser devant, dans cet ordre */
static short nSuite, iSuite;
static short envoyes, traites;                   /* Apple events */
static unsigned long envoi;                      /* ... partis à ce tick */
static Boolean agi;                              /* l'utilisateur a agi depuis l'ouverture */
static Boolean choisi;                           /* il est passé dans un autre programme */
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
    gel = false;
    if (!fiche.r.hote || Hote() < 1 || GetGDevice() != GetMainDevice()) return;
    HideCursor();
    gel = hote(H_DEBUT, 1, (long)&coins.ecran, 0, 0) >= 0;
    ShowCursor();
}

static void Degeler(void)
{
    if (gel && hote) hote(H_FIN, 0, 0, 0, 0);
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

/* Finder : set visible of process « nom » to oui */
static OSErr Visible(ConstStr255Param nom, Boolean oui)
{
    AEDesc rien, prog, prop, cible;
    AppleEvent ev, rep;
    DescType pvis = 'pvis';
    OSErr e;
    rien.descriptorType = 'null';
    rien.dataHandle = NULL;
    e = Objet('prcs', 'name', 'TEXT', nom + 1, nom[0], &rien, &prog);
    if (e != noErr) return e;
    e = Objet('prop', 'prop', 'type', &pvis, 4, &prog, &prop);
    AEDisposeDesc(&prog);
    if (e != noErr) return e;
    e = AECreateDesc('psn ', (Ptr)&finder, sizeof(finder), &cible);
    if (e == noErr) {
        e = AECreateAppleEvent('core', 'setd', &cible, kAutoGenerateReturnID, kAnyTransactionID, &ev);
        AEDisposeDesc(&cible);
        if (e == noErr) {
            e = AEPutParamDesc((AERecord *)&ev, '----', &prop);
            if (e == noErr) e = AEPutParamPtr((AERecord *)&ev, 'data', 'bool', (Ptr)&oui, 1);
            if (e == noErr)                      /* sans réponse, sans dialogue, sans enregistrement */
                e = AESend(&ev, &rep, 0x00000001 | 0x00000010 | 0x00001000, 0, -1, NULL, NULL);
            AEDisposeDesc((AEDesc *)&ev);
        }
    }
    AEDisposeDesc(&prop);
    return e;
}

static Boolean Vit(const ProcessSerialNumber *psn)                /* ce programme tourne encore */
{
    ProcessInfoRec info;
    info.processInfoLength = sizeof(info);
    info.processName = NULL;
    info.processAppSpec = NULL;
    return GetProcessInformation((ProcessSerialNumber *)psn, &info) == noErr;
}

/* À tous les programmes notés, du plus bas au plus haut : si Mac OS remet
 * chacun juste derrière celui de devant, l'ordre d'avant revient. */
static void Envoyer(Boolean oui)
{
    OSErr e;
    short i;
    envoyes = traites = 0;
    envoi = TickCount();
    for (i = nMasques - 1; i >= 0; i--) {
        if (!Vit(&masques[i].psn)) continue;                      /* il a quitté */
        e = Visible(masques[i].nom, oui);
        if (e == noErr) envoyes++;
        else { fiche.erreurAE = e; fiche.bureauArret = X_AE; }
    }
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

/* --- le déroulement --------------------------------------------------------- */

static void Revenir(void)
{
    Geler();
    Etape(B_RETOUR, &finder, ETAPE);
}

/* L'utilisateur donne un ordre au Finder : ses fenêtres reviennent avant
 * qu'il l'exécute, les autres programmes ensuite, et le Finder reste
 * devant. L'écran n'est pas figé : un menu va s'y dérouler. */
static void Obeir(void)
{
    dernier = finder;
    choisi = true;
    Rentrer();
    Etape(B_RETOUR, &finder, ETAPE);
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
    dernier = *moi;
    choisi = false;
    bureauOuvert = true;
    Appeler(false);
    if (p >= 0) progs[p].tour = tour;
    Etape(B_APPEL, moi, ATTENTE);
}

/* Les programmes ont répondu : lesquels masquer ? */
static void Decider(const ProcessSerialNumber *moi)
{
    short idx[NB_FENS], n, i, k, p, f = LigneFinder(), siennes = 0;
    Examiner(false);
    n = Pile(idx);
    nMasques = nDessus = 0;
    for (i = 0; i < n; i++) {
        p = fens[idx[i]].prog;
        if (p == f) {
            if (fens[idx[i]].doc) siennes++;
            continue;
        }
        if (progs[p].cache || progs[p].fond) continue;
        for (k = 0; k < nMasques && !MemePsn(&masques[k].psn, &progs[p].psn); k++) ;
        if (k < nMasques || nMasques == MAX_PROG) continue;
        masques[nMasques].psn = progs[p].psn;
        for (k = 0; k <= progs[p].nom[0]; k++) masques[nMasques].nom[k] = progs[p].nom[k];
        nMasques++;
        if (f >= 0 && progs[p].quand > progs[f].quand) nDessus++;
    }
    fiche.masques = 0;
    if (f < 0 || (nMasques == 0 && siennes == 0)) {
        fiche.bureauArret = f < 0 ? X_FINDER : X_VIDE;
        Fin();
        return;
    }
    finder = progs[f].psn;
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
        Etape(B_RETOUR, &finder, ETAPE);
        return;
    }
    Etape(B_LIBRE, NULL, 0);
    if (ExposePossible()) hote(H_PHOTO, 1, (long)&coins.ecran, 0, 0);   /* le fond d'Exposé, enfin entier */
    Degeler();
    fiche.bureaux++;
    agi = false;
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
        for (i = nDessus - 1; i >= 0; i--)
            if (!MemePsn(&masques[i].psn, &dernier) && Vit(&masques[i].psn)) suite[nSuite++] = masques[i].psn;
    if (Vit(&dernier)) suite[nSuite++] = dernier;
    if (nSuite == 0) { Fin(); return; }
    SetFrontProcess(&suite[0]);
    Etape(B_ORDRE, &suite[0], ETAPE);
}

static OSType Evenement(const EventRecord *e)    /* Apple event : son identité est rangée dans « where » */
{
    return (OSType)(unsigned short)e->where.v << 16 | (unsigned short)e->where.h;
}

static void DansLeFinder(EventRecord *e, const ProcessSerialNumber *moi)
{
    WindowRef w = NULL;
    ProcessSerialNumber devant;
    Boolean vide = e->what == nullEvent;
    Boolean haut = e->what == kHighLevelEvent;

    if (haut && (Evenement(e) == 'quit' || Evenement(e) == 'shut' || Evenement(e) == 'rest')) {
        if (etat < B_RETOUR) Obeir();            /* il s'en va, ou le Mac s'éteint : tout rentrer d'abord */
        return;
    }
    if (haut && e->message == 'core' && Evenement(e) == 'setd') traites++;

    switch (etat) {
    case B_PASSE:
        if (nPoussees < 0) Pousser();
        GetFrontProcess(&devant);
        if (MemePsn(moi, &devant) && vide) {
            Envoyer(false);
            fiche.masques = envoyes;
            if (envoyes) Etape(B_MASQUE, moi, ETAPE);
            else Ouvrir();
        } else if (Trop()) {                     /* le Finder ne passe pas devant : tout annuler */
            fiche.bureauArret = X_DELAI;
            Rentrer();
            Fin();
        }
        break;
    case B_MASQUE:
        if (Traites(e)) Ouvrir();
        else if (Trop()) { fiche.bureauArret = X_DELAI; Ouvrir(); }
        break;
    case B_LIBRE:
        if (e->what == keyDown || e->what == autoKey) {
            if ((e->message & charCodeMask) == 0x1B || PousseeActive()) {   /* Esc ; ou une touche perdue */
                Avaler(e);
                Revenir();
            } else if (e->modifiers & cmdKey) Obeir();
            agi = true;
        } else if (e->what == mouseDown) {
            agi = true;
            if (FindWindow(e->where, &w) == inMenuBar) Obeir();
        } else if (e->what == activateEvt && agi && (e->modifiers & activeFlag)
                   && EstPoussee((WindowRef)e->message)) Obeir();
        break;
    case B_RETOUR:
        Rentrer();
        Envoyer(true);
        Etape(B_MONTRE, moi, ETAPE);
        break;
    case B_MONTRE:
        if (Traites(e)) Remonter();
        else if (Trop()) { fiche.bureauArret = X_DELAI; Remonter(); }
        break;
    }
}

/* Chaque événement, dans chaque programme, tant que le bureau est ouvert
 * (événements vides compris pendant les passages) */
void BureauEvenement(EventRecord *e, const ProcessSerialNumber *moi)
{
    ProcessSerialNumber devant;
    Boolean arrive;

    if (etat == B_APPEL) {
        if (MemePsn(moi, &dernier) && e->what == nullEvent && Complet(Trop())) Decider(moi);
        else if ((long)(TickCount() - limite) > ETAPE) Fin();     /* il ne répond plus : ne rien faire */
        return;
    }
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
    if (etat == B_LIBRE) {                       /* un autre programme est passé devant */
        GetFrontProcess(&devant);
        if (!MemePsn(moi, &devant)) return;
        dernier = *moi;
        choisi = true;
        Revenir();
    } else if ((long)(TickCount() - limite) > ETAPE && !Vit(&finder)) {
        fiche.bureauArret = X_FINDER;            /* il a disparu en route, et ses fenêtres avec lui */
        Fin();
    }
}
