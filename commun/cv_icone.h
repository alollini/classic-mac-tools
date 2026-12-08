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

/* Iconizer d7 : px (w x h) est l'image réduite (au 1/8) d'une image de fw x fh :
 * sa place dans le carré suit la vraie forme (sinon l'arrondi au 1/8 peut
 * changer la hauteur de l'icône d'une rangée). Mêmes règles pour les deux
 * fonctions « _forme » plus bas. */
int cv_icone_reduire_forme(const unsigned char *px, int w, int h, int comp, int fw, int fh,
                           unsigned char carre[32 * 32 * 3]);

/* Carré 32 x 32 RVB -> fourche de ressources complète (en-tête, données,
 * carte), prête à écrire telle quelle. out : CV_ICONE_MAX octets. */
size_t cv_icone_fourche(const unsigned char carre[32 * 32 * 3], unsigned char *out);

/* Les deux d'un coup ; 0 si la mémoire manque. */
size_t cv_icone(const unsigned char *px, int w, int h, int comp, unsigned char *out);
size_t cv_icone_forme(const unsigned char *px, int w, int h, int comp, int fw, int fh, unsigned char *out);

/* Iconizer d6, Plume 1.0d21 : icône d'une image incomplète. À partir de la
 * ligne rouge_y de l'image (0 à h), l'icône est rouge pur ; au moins ses deux
 * dernières lignes, pour qu'une image incomplète se voie toujours. */
size_t cv_icone_incomplete(const unsigned char *px, int w, int h, int comp, long rouge_y, unsigned char *out);
size_t cv_icone_incomplete_forme(const unsigned char *px, int w, int h, int comp, int fw, int fh,
                                 long rouge_y, unsigned char *out);
/* Rien de lisible (PNG, GIF coupés) : rectangle rouge aux proportions w x h */
size_t cv_icone_rouge(int w, int h, unsigned char *out);
/* Fourche f : son icône porte-t-elle cette marque rouge en bas ? */
int cv_icone_bas_rouge(const unsigned char *f, size_t n);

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

/* d9 : notre icône, seule à l'ID des icônes personnalisées (icns -16455 avec
 * ICN#, il32, l8mk et rien d'autre ; aucune ICN#, icl8... -16455 laissée par
 * un autre logiciel, Photoshop par exemple) ; le reste de la fourche est
 * libre (EPS : l'aperçu PICT pour XPress). */
int cv_icone_exacte(const unsigned char *f, size_t n);

/* d9 : données d'une ressource (type, id ; CV_RES_PREMIERE : la première de
 * ce type) dans une fourche lue en entier ; NULL si absente ou fourche
 * incohérente. */
#define CV_RES_PREMIERE 0x10000          /* hors des ID possibles (-32768 à 32767) */
const unsigned char *cv_fourche_ressource(const unsigned char *f, size_t n, const char *type, int id, unsigned long *lg);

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

/* Plume 1.0d21, Iconizer d6 : JPEG enregistré incomplet. Plume referme le
 * fichier reçu par un commentaire JPEG (FF FE) « Plume: incomplete download,
 * 1612345 of 2512345 bytes » et la marque de fin FF D9 : plus de logiciels
 * l'ouvrent, et Iconizer le reconnaît sans le décoder. cv_note_incomplet
 * écrit ces octets dans out (CV_NOTE_MAX au plus) et renvoie leur nombre. */
#define CV_NOTE_MAX 80
size_t cv_note_incomplet(unsigned long recus, unsigned long attendus, unsigned char *out);
/* Les derniers octets d'un fichier (CV_QUEUE au plus) montrent-ils une image
 * coupée ? JPEG sans FF D9 final ou avec la note de Plume, PNG sans bloc
 * IEND final, GIF sans 3B final (zéros de fin ignorés). Lecture rapide,
 * avant le contrôle complet (cv_complet, décodage). */
#define CV_QUEUE 128
int cv_queue_incomplete(const unsigned char *queue, size_t n, int type);

#endif
