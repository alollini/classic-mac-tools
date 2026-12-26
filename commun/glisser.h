/* glisser.h - tirer une image vers le bureau ou un dossier du Finder : un seul geste
 * pour l'onglet Images de Plume et pour PlumeWeb.
 *
 * Le Drag Manager est cherché au lancement : s'il manquait, l'application s'ouvrirait
 * quand même (Télécharger, ou Ctrl-clic > Enregistrer l'image, restent possibles). */
#ifndef GLISSER_H
#define GLISSER_H
#include <Events.h>
#include <Files.h>

void    glisser_ouvrir(void);
Boolean glisser_commence(const EventRecord *ev);     /* bouton tenu : la souris est-elle partie ? Faux : un clic */

typedef struct {
    const char   *nom, *ext;             /* UTF-8 : le nom du fichier en vient (image_nom) ; extension annoncée */
    OSType        type;                  /* annoncé au Finder */
    unsigned long octets;                /* place demandée, au moins ; 0 : inconnue */
    OSErr       (*ecrire)(FSSpec *fs);   /* image déjà là : l'écrire entière dans le dossier de fs, avec son
                                          * icône ; NULL : à télécharger, un fichier vide l'attend */
} GlisserImage;
enum { GLISSER_RIEN = 0, GLISSER_ECRITE, GLISSER_ATTENDUE };

/* r : l'image à l'écran, en coordonnées globales. ATTENDUE : ou est le fichier vide, à
 * remplir (image_ecrire, existe = 1) ou à effacer. RIEN : e dit pourquoi, noErr si
 * l'image a simplement été lâchée ailleurs. */
int         glisser_image(const GlisserImage *g, const EventRecord *ev, const Rect *r, FSSpec *ou, OSErr *e);
const char *glisser_refus(OSErr e);      /* la raison, dans la langue de l'application */
#endif
