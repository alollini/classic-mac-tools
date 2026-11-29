/* cv_jpeg.h - encodeur JPEG de base (4:4:4), copie exacte de celui de
 * stb_image_write (mêmes octets en sortie), avec deux différences :
 *   - les octets sortent par paquets de 4 Ko, pas un par un ;
 *   - le calcul de chaque bloc 8x8 (couleurs, DCT, quantification) peut être
 *     fait par AltiVec sur G4/G5 (cv_altivec.c), avec le même résultat exact.
 */
#ifndef CV_JPEG_H
#define CV_JPEG_H

/* Mêmes paramètres que stbi_write_jpg_to_func. Qualité > 90 seulement
 * (pas de sous-échantillonnage) ; 0 si impossible. */
typedef void cv_jpeg_sortie(void *ctx, void *data, int size);
int cv_jpeg_ecrire(cv_jpeg_sortie *f, void *ctx, int w, int h, int comp,
                   const unsigned char *px, int qualite);

/* 1 : blocs calculés par AltiVec. Mis par l'enveloppe après avoir vérifié
 * que le processeur en a (Gestalt) ; sans effet si non compilé avec. */
extern int cv_altivec;

/* Contrôle au démarrage, après avoir posé cv_altivec : une petite image
 * d'essai est codée et l'empreinte du fichier comparée à celle du calcul
 * de référence. AltiVec faux (émulateur) : cv_altivec remis à 0, bit 1 du
 * résultat. Calcul C faux aussi : cv_jpeg_faux = 1, bit 2, et
 * cv_jpeg_ecrire refuse alors tout codage. 0 : tout est juste. */
int cv_jpeg_controler(void);
extern int cv_jpeg_faux;

/* Un bloc 8x8 : r, g, b (64 octets chacun, alignés sur 16) -> coefficients
 * quantifiés dans l'ordre zigzag. Version C (référence) et AltiVec. */
typedef void cv_jpeg_bloc_fn(const unsigned char *r, const unsigned char *g, const unsigned char *b,
                             const float *fd_y, const float *fd_uv, int *du_y, int *du_u, int *du_v);
void cv_jpeg_bloc_c(const unsigned char *r, const unsigned char *g, const unsigned char *b,
                    const float *fd_y, const float *fd_uv, int *du_y, int *du_u, int *du_v);
#ifdef CV_AVEC_ALTIVEC
void cv_jpeg_bloc_av(const unsigned char *r, const unsigned char *g, const unsigned char *b,
                     const float *fd_y, const float *fd_uv, int *du_y, int *du_u, int *du_v);
int  cv_av_debut(void);     /* registres vectoriels réservés ; 0 si les tampons sont mal alignés */
void cv_av_fin(void);
#endif

extern const unsigned char cv_jpeg_zigzag[64];

#endif
