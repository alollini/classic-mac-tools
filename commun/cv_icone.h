/* cv_icone.h - icône personnalisée 32 x 32 (Iconizer, Plume), C99 sans Toolbox.
 *
 * Variante retenue après les essais du 28 novembre 2026 (kit A2, B1, C3) :
 * une seule ressource 'icns' d'ID -16455 contenant
 *   ICN#  32 x 32, 1 bit tramé, masque plein (le clic prend partout)
 *   il32  32 x 32 en millions de couleurs (compression RLE des icns)
 *   l8mk  masque 8 bits plein
 * Image entière dans le carré (pas de recadrage), marges blanches, réduction
 * Lanczos 3 puis netteté légère (rayon 0,6, 60 %).
 * Mac OS 9.0.4 veut l'ICN# DANS l'icns : sans elle (essais A1, A3), icône
 * générique. Tiger affiche ces icônes, même avec l'aperçu coché. */
#ifndef CV_ICONE_H
#define CV_ICONE_H
#include <stddef.h>

#define CV_ICONE_ID   (-16455)
#define CV_ICONE_MAX  5120          /* fourche la plus grande possible : 4 718 octets */

/* Image RVB (comp 3) ou RVBA (comp 4, posée sur du blanc) -> carré 32 x 32
 * RVB. Renvoie 0, ou -1 si la mémoire manque (tampon de 256 x 256 au plus). */
int cv_icone_reduire(const unsigned char *px, int w, int h, int comp,
                     unsigned char carre[32 * 32 * 3]);

/* Carré 32 x 32 RVB -> fourche de ressources complète (en-tête, données,
 * carte), prête à écrire telle quelle. out : CV_ICONE_MAX octets. */
size_t cv_icone_fourche(const unsigned char carre[32 * 32 * 3], unsigned char *out);

/* Les deux d'un coup ; 0 si la mémoire manque. */
size_t cv_icone(const unsigned char *px, int w, int h, int comp, unsigned char *out);

/* Écart entre deux carrés 32 x 32 RVB : moyen, en centièmes de niveau
 * (100 : un niveau sur 255 en moyenne), et le plus grand (en niveaux) dans
 * *max. Sert à vérifier qu'une copie montre bien la même image. */
int cv_icone_ecart(const unsigned char a[32 * 32 * 3], const unsigned char b[32 * 32 * 3], int *max);

/* Une fourche existante porte-t-elle déjà une icône complète (icns -16455
 * avec ICN#, il32 et l8mk) ? Lecture prudente : 0 si quoi que ce soit cloche. */
int cv_icone_presente(const unsigned char *f, size_t n);

/* d5 : la fourche ne contient-elle QUE notre icône (un seul type, une seule
 * ressource : icns -16455 complète) ? C'est l'état voulu des JPG et PNG. */
int cv_icone_seule(const unsigned char *f, size_t n);

/* d5 : fourche existante a (na octets, 0 : vide) + notre icône ic (fourche
 * de cv_icone_fourche) -> nouvelle fourche dans *out (cv_mem_malloc) : toutes
 * les ressources de a gardées telles quelles (données, nom, attributs),
 * sauf une ancienne icône personnalisée (icns, ICN#, icl8... d'ID -16455),
 * remplacée par la nôtre. Renvoie la longueur, ou 0 si a est incohérente
 * (on n'y touche pas) ou si la mémoire manque. Pour les GIF. */
size_t cv_fourche_fusion(const unsigned char *a, size_t na, const unsigned char *ic, size_t ni, unsigned char **out);

/* Fichier image complet ? (fin de JPEG FFD9, bloc IEND du PNG, fin du GIF)
 * Un fichier tronqué n'est jamais touché. */
int cv_complet(const unsigned char *buf, size_t n, int type);

#endif
