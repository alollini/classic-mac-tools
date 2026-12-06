/* cv_core.h - coeur commun du convertisseur WebP (toutes plateformes).
 *
 * Règles, identiques partout :
 *   - format reconnu par le contenu (signature), jamais par l'extension ;
 *   - transparence réellement utilisée -> PNG RGBA 8 bits,
 *     sinon -> JPG qualité 99, 4:4:4 ;
 *   - profil ICC conservé ;
 *   - nom de sortie : 31 caractères MacRoman au plus, extension comprise ;
 *   - l'original n'est effacé qu'après relecture réussie (fait par l'enveloppe).
 *
 * Le coeur ne touche jamais au disque : il travaille en mémoire, ou envoie
 * le fichier produit morceau par morceau à une « sortie » fournie par
 * l'enveloppe (Unix/macOS : webpconv_unix.c ; Mac OS 9 : webpconv_mac9.c).
 */
#ifndef CV_CORE_H
#define CV_CORE_H

#include <stddef.h>

/* WebP, AVIF : formats gênants, convertis.
 * PNG, JPEG, GIF, TIFF, EPS : formats acceptés, seul le nom est corrigé. */
enum { CV_NONE = 0, CV_WEBP, CV_AVIF, CV_PNG, CV_JPEG, CV_GIF, CV_TIFF, CV_EPS };

/* Codes de retour : 0 réussi, CV_ERREUR fichier illisible, CV_MEMOIRE manque de mémoire */
#define CV_ERREUR  (-1)
#define CV_MEMOIRE (-2)

/* Pour un format accepté : extension normalisée et type Mac OS (créateur 8BIM).
 * Renvoie 0 si le type n'est pas un format accepté. */
int  cv_format_accepte(int type, const char **ext, const char **type_mac);

#define CV_QUALITE_JPG 99   /* > 90 : stb_image_write passe en 4:4:4 */

typedef struct {
    int w, h;
    int alpha;               /* 1 si au moins un pixel n'est pas opaque */
    int comp;                /* 3 : RGB (image opaque), 4 : RGBA */
    unsigned char *px;       /* w*h*comp octets */
    unsigned char *icc;      /* profil ICC ou NULL */
    size_t icc_len;
} cv_image;

/* --- Mémoire --------------------------------------------------------------
 * Tous les blocs passent par ces quatre fonctions, y compris ceux de libwebp
 * et de stb. Par défaut : malloc. Sous Mac OS 9, les gros blocs sont pris
 * dans la mémoire libre du Mac (mémoire temporaire), pas dans la partition. */
void *cv_mem_malloc(size_t n);
void *cv_mem_calloc(size_t n, size_t m);
void *cv_mem_realloc(void *p, size_t n);
void  cv_mem_free(void *p);

/* Type d'après les premiers octets. */
int  cv_detect(const unsigned char *buf, size_t len);

/* En-tête d'un WebP, sans décoder. 0 si lisible. */
typedef struct { int w, h, alpha_possible, sans_perte, anime; } cv_infos;
int  cv_webp_infos(const unsigned char *buf, size_t len, cv_infos *inf);

/* Mémoire estimée (octets, arrondi large) pour chaque étape, pour dire
 * à l'utilisateur combien il en faut. */
unsigned long cv_besoin_decodage(const cv_infos *inf, size_t len);
unsigned long cv_besoin_encodage(int w, int h, int as_png);
unsigned long cv_besoin_verification(int w, int h, int as_png, size_t len);

/* Décode un WebP (1re image si animé), un PNG (sortie de sips pour l'AVIF),
 * un JPEG (en RGB) ou un GIF (avec CV_AVEC_GIF).
 * Image fixe : décodée directement dans un seul tampon, en RGB si elle n'a
 * pas de couche alpha. Renvoie 0, CV_ERREUR ou CV_MEMOIRE. */
int  cv_decode(const unsigned char *buf, size_t len, int type, cv_image *img);
/* Iconizer d6, Plume 1.0d21 : JPEG coupé (données finies avant la fin),
 * décodé jusqu'où il va (le reste à partir de zéros, comme libjpeg).
 * *manque : première ligne manquante (0 à h-1) ; h si toutes les lignes ont
 * quelque chose mais pas tout (JPEG progressif coupé après son premier
 * balayage) ; -1 si les balayages sont entiers (il peut ne manquer que la
 * marque de fin : voir cv_complet). Vu aussi quand une marque de fin a été
 * ajoutée après la coupure. Autres formats : CV_ERREUR. */
int  cv_decode_tronque(const unsigned char *buf, size_t len, int type, cv_image *img, long *manque);
/* Iconizer d7 : décodage pour une icône. Un JPEG d'au moins CV_HUITIEME_MIN
 * pixels sur son grand côté est décodé au 1/8 (moyenne de chaque bloc 8 x 8,
 * sans le détail) : 64 fois moins de mémoire, plus rapide, et une icône 32 x 32
 * aussi juste (mesuré : écart au Lanczos idéal pas plus grand qu'en décodage
 * entier, à 0,6 niveau sur 255 près, dès 1024 px). Sinon comme
 * cv_decode_tronque. *manque : en lignes de l'image rendue. */
#define CV_HUITIEME_MIN 1024
int  cv_huitieme(int type, int w, int h);
int  cv_decode_icone(const unsigned char *buf, size_t len, int type, cv_image *img, long *manque);
unsigned long cv_besoin_icone(int type, int w, int h, size_t len);   /* Ko, fichier compris */

/* --- Encodage au fil de l'eau ---------------------------------------------
 * L'enveloppe fournit ecrire() ; le coeur y envoie le fichier dans l'ordre,
 * profil ICC inséré au passage, et tient le CRC-32 et la longueur. */
typedef struct cv_sortie {
    int (*ecrire)(struct cv_sortie *s, const unsigned char *p, size_t n);  /* 0 = ok */
    unsigned long crc;       /* registre CRC-32 de tout ce qui est sorti */
    unsigned long total;     /* octets sortis */
    int err;
    /* interne */
    const cv_image *img;
    int png, etat;
    size_t ntete, pos;
    unsigned char tete[64];
} cv_sortie;

/* Encode en PNG (as_png=1) ou JPG vers s. 0 si réussi. */
int  cv_encode_vers(const cv_image *img, int as_png, cv_sortie *s);

/* CRC-32 (celui du PNG et du zip). Registre de départ 0xFFFFFFFF ;
 * deux registres égaux = mêmes octets. */
#define CV_CRC_DEPART 0xFFFFFFFFUL
unsigned long cv_crc32(unsigned long registre, const unsigned char *p, size_t n);

/* Encode en mémoire ; *out alloué par cv_mem_malloc. 0 si réussi. */
int  cv_encode(const cv_image *img, int as_png, unsigned char **out, size_t *out_len);

/* Relit entièrement un PNG/JPG et vérifie ses dimensions.
 * 0 si valide, CV_ERREUR si invalide, CV_MEMOIRE si la mémoire a manqué. */
int  cv_verify(const unsigned char *buf, size_t len, int w, int h);

/* Largeur et hauteur d'un PNG, JPEG ou GIF, d'après l'en-tête. 0 si lu. */
int  cv_dimensions(const unsigned char *buf, size_t len, int *w, int *h);

void cv_free(cv_image *img);

/* --- Noms de fichier (MacRoman) ------------------------------------------ */

/* UTF-8 -> MacRoman. Accents décomposés (NFD) recomposés, diacritique isolé
 * supprimé, caractère absent de MacRoman -> '_'. Renvoie la longueur. */
size_t cv_utf8_to_macroman(const char *utf8, unsigned char *mr, size_t mr_max);

/* MacRoman -> UTF-8 (NFC). Renvoie la longueur (sans le zéro final). */
size_t cv_macroman_to_utf8(const unsigned char *mr, size_t n, char *out, size_t out_max);

/* Fabrique « racine[-suffixe].ext » en 31 octets MacRoman au plus.
 * ':' et '/' -> '-', caractères de contrôle -> '_', pas d'espace ni de point
 * final, racine vide -> « image ». suffixe <= 1 : pas de suffixe.
 * out doit faire 32 octets ; renvoie la longueur. */
size_t cv_name31(const unsigned char *stem, size_t n, int suffixe,
                 const char *ext, unsigned char out[32]);

#endif
