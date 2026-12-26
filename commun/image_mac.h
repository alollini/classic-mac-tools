/* image_mac.h - une image reçue du web devient un fichier Mac : une seule façon de
 * faire, pour l'onglet Images de Plume et pour PlumeWeb (glisser, enregistrer).
 *
 *   - format reconnu par le contenu, jamais par l'extension ;
 *   - WebP : PNG si la transparence sert, sinon JPG (qualité 99) ; le reste tel quel ;
 *   - nom MacRoman, 31 caractères au plus, extension juste comprise ;
 *   - type du format, créateur 8BIM (double-clic : Photoshop) ;
 *   - icône 32 x 32 d'Iconizer ; image incomplète : gardée, son bas en rouge ;
 *   - écrite, puis relue et comparée ; effacée si un octet diffère. */
#ifndef IMAGE_MAC_H
#define IMAGE_MAC_H
#include <Files.h>
#include "cv_core.h"
#include "cv_icone.h"

enum { IMG_BONNE = 0, IMG_FORMAT, IMG_ILLISIBLE, IMG_COUPEE, IMG_MEMOIRE };   /* image_lire */

typedef struct {
    int   type;                          /* format reçu (CV_...) */
    int   converti;                      /* 0 ; WebP : 1 en JPG, 2 en PNG */
    int   incomplet;
    long  rouge;                         /* où commence le manque, en millièmes de la hauteur ; -1 : rien ne manque */
    long  w, h;                          /* 0 si inconnues */
    unsigned long besoin;                /* Ko, quand la mémoire manque */
    const char *ext, *mac;               /* « jpg », « JPEG » */
    cv_image img;                        /* image décodée (WebP) */
    const unsigned char *b; size_t n;    /* octets reçus ; b NULL après une conversion : ils peuvent être rendus */
    unsigned char note[CV_NOTE_MAX]; size_t nn;
} ImageMac;

void  image_encodeur(void);              /* prépare et contrôle l'encodeur JPEG ; fait de lui-même au premier WebP */
/* b : octets reçus, gardés par l'appelant ; coupee : liaison fermée avant la fin ; attendu : longueur annoncée, ou 0 */
int   image_lire(ImageMac *m, const unsigned char *b, size_t n, int coupee, long attendu);
void  image_rendre(ImageMac *m);
long  image_rouge(const unsigned char *b, size_t n, int type, long attendu);      /* essais */

/* Avant tout téléchargement : 0 le disque peut recevoir octets (0 : taille inconnue),
 * 1 il est verrouillé, 2 trop plein ; ko : place libre */
int   image_disque(short vref, unsigned long octets, unsigned long *ko);

/* Nom libre dans un dossier, d'après un titre UTF-8 (son extension d'image, s'il en a une, est ôtée) */
OSErr image_nom(const char *titre, const char *ext, short vref, long dir, FSSpec *fs);

/* Écrit m dans fs, créé ici s'il n'existe pas encore (existe : posé par un glisser ; son
 * extension est alors corrigée, fs suit). rvb : vignette vw x vh pour l'icône, ou NULL.
 * Échec : le fichier est effacé ; memFullErr : m->besoin. */
OSErr image_ecrire(ImageMac *m, FSSpec *fs, int existe, const unsigned char *rvb, int vw, int vh);
#endif
