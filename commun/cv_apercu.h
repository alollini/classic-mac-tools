/* cv_apercu.h - aperçus des EPS (Iconizer d9)
 *
 * Un EPS porte en général une petite image d'aperçu, celle que XPress montre
 * à l'écran : sur Mac, une ressource 'PICT' 256 (Photoshop : 256 couleurs ou
 * JPEG) ; en EPS « DOS » (en-tête binaire C5 D0 D3 C6 : epstool, donc
 * biconv.sh, Windows, ImageMagick EPT), un TIFF. Iconizer en fait l'icône,
 * sans jamais lire le PostScript lui-même.
 *
 * Lus sans la Toolbox (ni QuickDraw ni QuickTime) : testables partout, et une
 * PICT abîmée ne fait qu'un refus, là où DrawPicture pourrait planter le Mac.
 * Image rendue en RVB 8 bits (cv_image, comp 3, cv_free pour la rendre).
 * Retour : 0, CV_ERREUR (illisible ou forme non prise en charge), CV_MEMOIRE. */
#ifndef CV_APERCU_H
#define CV_APERCU_H

#include <stddef.h>
#include "cv_core.h"

#define CV_APERCU_MAX 8192          /* côté le plus grand accepté pour un aperçu */

/* Données d'une ressource PICT (sans l'en-tête de 512 octets d'un fichier
 * PICT) : version 1 ou 2 ; PackBitsRect, BitsRect (1, 2, 4, 8 bits, table de
 * couleurs ; carte de bits noir et blanc), DirectBitsRect (16, 32 bits, tous
 * modes de compactage), QuickTime compressé en JPEG (Photoshop « Macintosh
 * (JPEG) »). Plusieurs bandes : recollées à leur place. */
int cv_pict_decode(const unsigned char *p, size_t n, cv_image *img);

/* TIFF d'aperçu : non compressé, PackBits, LZW (prédicteur 1 ou 2) ; gris ou
 * palette 1, 4, 8 bits ; RVB 8 bits (couche supplémentaire ignorée). */
int cv_tiff_decode(const unsigned char *t, size_t n, cv_image *img);

/* En-tête d'un EPS DOS (30 premiers octets au moins) : 1 et la place du TIFF
 * d'aperçu (*off, *len) s'il y en a un ; 0 sinon. */
int cv_eps_tiff(const unsigned char *h, size_t n, unsigned long *off, unsigned long *len);

#endif
