/* UX fixer - les coins de l'écran, et l'aiguillage des événements (d11).
 *
 * Deux moitiés :
 *  1. CoinsTache, une petite tâche au rythme de l'écran (Vertical Retrace
 *     Manager) : elle regarde où est la souris, compte le temps passé dans un
 *     coin, et réveille le programme en charge (WakeUpProcess, permis sous
 *     interruption : sans cela un programme endormi répondrait en retard).
 *     Elle ne fait que lire et lever un drapeau.
 *  2. Passage, appelé par le filtre d'événements : tout le travail est fait
 *     là, à un moment où Mac OS le permet. Vu dans le vrai Mac OS 9.0.4 (d12) :
 *     le filtre n'est appelé que pour le programme de devant, et ne voit pas
 *     les événements « tu passes devant », « tu cèdes la place » (osEvt).
 *
 * Un coin ne répond pas : bouton enfoncé (on déplace quelque chose), après un
 * clic dans le coin tant que la souris n'en est pas sortie (menu Application),
 * et quand la barre des menus est absente (jeu, économiseur, plein écran). */
#include "interne.h"

Coins coins;

enum { PAS = 2,              /* ticks entre deux regards (60 par seconde) */
       PREMIER = 16,         /* premier délai : 0,27 s */
       RETOUR = 4,           /* pour revenir : 0,07 s... */
       VITE = 600,           /* ... pendant 10 s */
       PERIME = 60,          /* une demande non servie en 1 s est oubliée */
       PHOTO = 300,          /* image de la fenêtre de devant : toutes les 5 s */
       BORD = 4 };           /* côté du coin, en pixels */

static VBLTask tache;

static short Coin(void)                          /* où est la souris */
{
    volatile short *m = Basse(0x0830);           /* Mouse : vertical, horizontal */
    short v = m[0], h = m[1];
    if (*Basse(0x0BAA) <= 0) return COIN_AUCUN;  /* MBarHeight : pas de barre des menus */
    if (h < coins.ecran.right - BORD || h >= coins.ecran.right) return COIN_AUCUN;
    if (v >= coins.ecran.top && v < coins.ecran.top + BORD)
        return fiche.r.expose && fiche.hote >= HOTE_EXPOSE ? COIN_EXPOSE : COIN_AUCUN;
    if (v >= coins.ecran.bottom - BORD && v < coins.ecran.bottom) return fiche.r.bureau ? COIN_BUREAU : COIN_AUCUN;
    return COIN_AUCUN;
}

/* Sous interruption : lire, compter, réveiller. Rien d'autre. */
pascal void CoinsTache(VBLTaskPtr t)
{
    static short coin, compte, image;
    static Boolean arme;
    unsigned long maintenant;
    short c;

    t->vblCount = PAS;                           /* à refaire dans deux ticks */
    if (!coins.pret) return;
    maintenant = TickCount();
    c = Coin();
    if (c != coin) { coin = c; compte = 0; arme = true; }
    if (!(*Basse(0x0172) & 0x8000)) arme = false;          /* MBState : bouton enfoncé */
    if (c != COIN_AUCUN && arme && coins.demande == COIN_AUCUN) {
        compte += PAS;
        if (compte >= (coins.rapide && maintenant - coins.depuis < VITE ? RETOUR : PREMIER)) {
            arme = false;                        /* une fois par entrée dans le coin */
            coins.quand = maintenant;
            coins.demande = c;
        }
    }
    if ((image += PAS) >= PHOTO) { image = 0; coins.photo = fiche.r.expose && fiche.hote >= HOTE_EXPOSE; }
    if (coins.demande != COIN_AUCUN) WakeUpProcess(&coins.devant);
    else if (coins.reveil) WakeUpProcess(&coins.qui);
}

OSErr CoinsDemarrer(UniversalProcPtr routine)
{
    tache.qType = 1;                             /* vType */
    tache.vblAddr = (ProcPtr)routine;
    tache.vblCount = PAS;
    tache.vblPhase = 0;
    return VInstall(&tache);
}

void Reveiller(const ProcessSerialNumber *psn)
{
    coins.reveil = psn != NULL;
    if (psn) coins.qui = *psn;
}

void Avaler(EventRecord *e)
{
    e->what = nullEvent;
    e->message = 0;
}

/* Le Process Manager n'arrive qu'après les extensions : avant lui, ses
 * fonctions n'existent pas. */
static Boolean Pret(void)
{
    long v;
    return GetToolTrapAddress(0xA88F) != GetToolTrapAddress(0xA89F)          /* OSDispatch */
        && Gestalt('os  ', &v) == noErr && (v & (1L << 3));                  /* gestaltLaunchControl */
}

/* Pour chaque événement rendu à un programme ; les événements vides, les plus
 * nombreux, seulement si quelque chose attend (voir Filtre, init.c). */
void Passage(EventRecord *e)
{
    ProcessSerialNumber moi;
    long pile;
    short p = -1, quoi = e->what;
    Boolean commande = quoi == keyDown && (e->modifiers & cmdKey);
    Boolean bascule = quoi == osEvt && (((unsigned long)e->message >> 24) & 0xFF) == 1;   /* jamais vu (plus haut) */
    Boolean arrive = coins.a5 != A5();           /* premier événement d'un autre programme */
    static unsigned long derniere;               /* dernières images : quand... */
    static long derniereFen;                     /* ... et quelle fenêtre était active */

    if (fiche.classic) return;
    if (!coins.pret) {
        if (!Pret()) return;
        coins.pret = true;
        Hote();
    }
    if (!coins.reveil && coins.demande == COIN_AUCUN && !bureauOuvert && !exposeAttend    /* rien en route */
        && !arrive && !bascule && !commande && quoi != mouseDown && quoi != activateEvt && quoi != updateEvt
        && !(quoi == nullEvent && (coins.photo || coins.clique))) return;
    pile = StackSpace();                         /* négatif : pile d'un « thread », sans mesure possible */
    if ((pile >= 0 && pile < 8000) || GetCurrentProcess(&moi) != noErr) return;    /* peu de pile : ne rien risquer */

    /* 1. Qui est devant, et sa ligne dans la table */
    coins.a5 = A5();
    if (quoi != nullEvent || arrive) {
        coins.ecran = (**GetMainDevice()).gdRect;
        GetFrontProcess(&coins.devant);
    }
    if (bascule) coins.devant = moi;             /* il passe devant, ou va céder la place */
    if (arrive || bascule || quoi == activateEvt || (quoi == nullEvent && coins.clique)
        || (quoi == updateEvt && !MemePsn(&moi, &coins.devant))) {
        p = Recenser(&moi);
        coins.clique = false;
        if (p >= 0 && arrive && MemePsn(&moi, &coins.devant)) Inscrire(p);     /* d14 : chez lui, devant */
    }
    if (quoi == mouseDown) coins.clique = true;  /* il va peut-être déplacer une fenêtre : voir après */

    /* 2. Exposé possible : l'image des fenêtres du programme de devant, avant
     * qu'un clic, une commande au clavier ou un départ ne les couvre (deux
     * fois par seconde au plus pour la même fenêtre) */
    if (ExposePossible() && !exposeAttend && MemePsn(&moi, &coins.devant)) {      /* (d16 : pas pendant : l'écran caché n'est pas l'écran) */
        Boolean part = bascule && !(e->message & 1), heure = quoi == nullEvent && coins.photo;
        if (part || heure || quoi == mouseDown || commande) {
            if (p < 0) p = Recenser(&moi);
            if (p >= 0 && !progs[p].exclu
                && (part || heure || Active(p) != derniereFen || TickCount() - derniere >= 30)) {
                derniere = TickCount();
                derniereFen = Active(p);
                Photographier(p, false);
            }
            coins.photo = false;
        }
    }

    /* 3. Un appel général attend la réponse de ce programme */
    if (coins.reveil && tour) {
        short i;
        for (i = 0; i < NB_PROGS && !(progs[i].pris && MemePsn(&progs[i].psn, &moi)); i++) ;
        if (i == NB_PROGS || progs[i].tour != tour) {
            p = Recenser(&moi);
            if (p >= 0 && appelPhotos && !progs[p].exclu && !progs[p].fond) Photographier(p, !MemePsn(&moi, &coins.devant));
        }
    }

    /* 4. Ce qui est en route */
    if (bureauOuvert) BureauEvenement(e, &moi);
    if (exposeAttend) ExposeEvenement(e, &moi);

    /* 5. Un coin a été touché : c'est au programme de devant de servir */
    if (coins.demande != COIN_AUCUN) {
        quoi = coins.demande;
        GetFrontProcess(&coins.devant);
        if (TickCount() - coins.quand > PERIME || enCours) coins.demande = COIN_AUCUN;
        else if (MemePsn(&moi, &coins.devant) && e->what == nullEvent) {
            coins.demande = COIN_AUCUN;
            coins.ecran = (**GetMainDevice()).gdRect;
            Hote();
            if (quoi == COIN_BUREAU && !exposeAttend) BureauDemande(&moi);
            else if (quoi == COIN_EXPOSE && !bureauOuvert && !exposeAttend) ExposeDemande(&moi);
        }
    }
}
