/* UX fixer - partagé entre les fichiers de l'INIT (d11).
 *   init.c      portes, déplacement plein, mode hôte (d1 à d10)
 *   coins.c     coins de l'écran, aiguillage des événements
 *   fenetres.c  table des fenêtres de tous les programmes, leurs images
 *   bureau.c    voir le bureau
 *   images.c    toute l'image de chaque fenêtre, même couverte (d16)
 *   expose.c    Exposé ; places.c en calcule les places */
#ifndef UX_INTERNE_H
#define UX_INTERNE_H

#include "ux_fixer.h"

/* Absentes des Multiversal Interfaces, présentes dans InterfaceLib */
extern pascal OSErr GetFrontProcess(ProcessSerialNumber *psn);

/* Mémoire basse : l'asm vide empêche le compilateur de raisonner sur une
 * adresse si proche de zéro. */
static inline volatile short *Basse(unsigned long a)
{
    volatile short *p = (volatile short *)a;
    __asm__("" : "+r"(p));
    return p;
}
static inline long A5(void) { return *(volatile long *)Basse(0x0904); }      /* CurrentA5 : à chaque programme le sien */

/* --- init.c --- */
extern Fiche fiche;
extern Boolean enCours;                  /* un déplacement de fenêtre est en cours */
long       Hote(void);                   /* version de l'interface de l'hôte ; 0 : pas d'hôte */
long       hote(long op, long a, long b, long c, long d);    /* lui demander H_* ; -1 : pas d'hôte */
WindowPeek PremiereFenetre(void);
Boolean    Existe(WindowRef w);
Boolean    ToucheTenue(short code);
Boolean    MemePsn(const ProcessSerialNumber *a, const ProcessSerialNumber *b);
void       Souris(Point *p);
Point      Origine(WindowRef w);
short      HauteurMenus(void);
enum { HT_LOIN = 20000 };                /* hors de tout écran */

/* --- coins.c --- */
enum { COIN_AUCUN, COIN_EXPOSE, COIN_BUREAU };
typedef struct {
    Boolean pret;                        /* le Process Manager est là */
    volatile short demande;              /* COIN_* : coin demandé, à servir par le filtre */
    volatile unsigned long quand;        /* ... et à quel tick */
    volatile Boolean reveil;             /* un travail attend : réveiller « qui » */
    volatile Boolean photo;              /* il est temps de refaire l'image de devant */
    volatile Boolean rapide;             /* un mode est ouvert : retour presque immédiat... */
    volatile unsigned long depuis;       /* ... dans les 10 s qui suivent */
    ProcessSerialNumber qui;             /* le programme à réveiller */
    ProcessSerialNumber devant;          /* le programme de devant, vu par le filtre */
    Rect ecran;                          /* écran principal */
    long a5;                             /* CurrentA5 du dernier programme vu par le filtre */
    Boolean clique;                      /* clic depuis le dernier recensement : une fenêtre a pu bouger */
} Coins;
extern Coins coins;
OSErr CoinsDemarrer(UniversalProcPtr tache);
pascal void CoinsTache(VBLTaskPtr t);
void Passage(EventRecord *e);
void Reveiller(const ProcessSerialNumber *psn);     /* tenir ce programme éveillé */
void Avaler(EventRecord *e);                        /* le programme ne verra pas cet événement */

/* --- fenetres.c --- */
enum { NB_PROGS = 32, NB_FENS = 80 };
typedef struct {
    Boolean pris;                        /* ligne occupée */
    Boolean finder, fond;                /* le Finder ; sans fenêtres (programme de fond) */
    Boolean exclu, modale;               /* exclu par l'utilisateur ; un dialogue attend */
    Boolean cache, muet;                 /* masqué ; n'a pas répondu au dernier appel */
    Boolean abonne, essaye;              /* d14 : il entend l'appel général (Inscrire) ; ou on a essayé, une fois */
    ProcessSerialNumber psn;
    unsigned long quand;                 /* horloge : dernière fois devant */
    long tour;                           /* dernier appel auquel il a répondu */
    Str31 nom;
} Programme;
typedef struct {
    WindowRef w;                         /* NULL : ligne libre. Hors de son programme : un simple nom */
    short prog, ordre;                   /* programme ; 0 = la plus haute de ce programme */
    long id;                             /* numéro de son image chez l'hôte */
    unsigned long quand;                 /* horloge : dernière fois active */
    Rect r, cont, vue;                   /* cadre, contenu, ce qui se voit du contenu */
    Point zero;                          /* son (0, 0) à l'écran */
    Boolean doc;                         /* vraie fenêtre ; faux : palette */
    Boolean photo, entiere;              /* l'hôte a son image ; et complète */
    Boolean la;                          /* vue au dernier recensement */
    Boolean masquee;                     /* d14 : dans la liste de son programme, mais pas montrée (programme masqué) */
    Str31 nom;
    RgnHandle struc, cadre;              /* d16 : ses poignées, notées dans son programme : tant qu'elle les a, c'est elle */
    StringHandle titre;
    unsigned long prise;                 /* d16 : quand l'image entière a été prise, en ticks */
    Boolean allumee, refaire;            /* d16 : elle l'a été active ; elle mêle les deux aspects, à refaire */
} Fenetre;
extern Programme progs[NB_PROGS];
extern Fenetre fens[NB_FENS];
extern long tour;
extern Boolean appelPhotos;              /* les réponses à l'appel comprennent les images */
short   Recenser(const ProcessSerialNumber *moi);   /* le programme en cours ; rend sa ligne ou -1 */
void    Photographier(short p, Boolean neuves);     /* ses fenêtres, juste après ; neuves : celles sans image entière seulement */
void    Appeler(Boolean photos);         /* demande à tous les programmes de se recenser */
Boolean FenetresPreparer(void);          /* au démarrage, zone système */
void    Inscrire(short p);               /* d14 : dans le programme p, qu'il entende l'appel général */
void    Purger(void);                    /* oublie les programmes qui ont quitté */
Boolean Complet(Boolean fini);           /* tous ont répondu ; fini : ne plus attendre les autres */
void    Examiner(Boolean bureau);        /* quels programmes sont masqués */
short   Pile(short *idx);                /* lignes, de la plus haute à la plus basse */
short   PileAvec(short *idx, Boolean masquees);
short   LigneFinder(void);               /* ou -1 */
Boolean EstDocument(WindowPeek x, Boolean finder);  /* vraie fenêtre, ni palette ni bureau */
WindowPeek FenetreBureau(void);          /* dans le Finder : la fenêtre du bureau, ou NULL */
long    Active(short p);                 /* numéro de sa fenêtre du dessus, ou 0 */

Rect    Part(const Rect *r);             /* d16 : ce qui est sur l'écran */
Boolean EstLa(const Fenetre *f);         /* d16 : cette fenêtre, même d'un autre programme, est encore la même, visible, à sa place */

/* --- images.c (d16) : les images entières --- */
void    ImagesPreparer(void);                /* le motif du bureau, pour ce qu'on n'en a jamais vu */
Boolean ImagesDebut(void);               /* vrai : il en manque, on commence */
Boolean ImagesReste(Boolean vieilles);   /* vieilles : aussi celles de plus de 10 s, pour les rafraîchir */
Boolean ImagesSuite(const EventRecord *e, Boolean assez);      /* à chaque événement du programme de devant ; faux : fini */
void    ImagesFin(void);                 /* tout de suite : l'écran redevient ce qu'il était */

/* --- bureau.c --- */
extern Boolean bureauOuvert;             /* le bureau est dégagé, ou en train de l'être */
Boolean BureauPreparer(void);
void BureauDemande(const ProcessSerialNumber *moi);
void BureauEvenement(EventRecord *e, const ProcessSerialNumber *moi);

/* --- expose.c --- */
extern Boolean exposeAttend;             /* une ouverture ou une activation est en route */
Boolean ExposePossible(void);
void ExposeDemande(const ProcessSerialNumber *moi);
void ExposeEvenement(EventRecord *e, const ProcessSerialNumber *moi);

#endif
