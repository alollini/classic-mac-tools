/* coffre.h - Super alias : le coffre (fiche chiffrée) et la fiche de montage
 * AppleShare. C99 sans Toolbox : mêmes octets sur le Mac (PowerPC,
 * gros-boutiste) et sous Linux (essais), car tout est lu octet par octet. */
#ifndef COFFRE_H
#define COFFRE_H
#include <stddef.h>
#include <stdint.h>

/* SHA-256 (FIPS 180-4) : réserve d'entropie, identifiant de clé */
typedef struct { uint32_t h[8]; uint64_t n; uint8_t b[64]; } Sha;
void sha_debut(Sha *s);
void sha_ajout(Sha *s, const void *p, size_t n);
void sha_fin(Sha *s, uint8_t out[32]);             /* puis s est effacé */

/* ChaCha20-Poly1305 (RFC 8439). sceller : chiffre m sur place et calcule
 * l'étiquette ; ouvrir : vérifie d'abord, déchiffre ensuite (0 = bon,
 * -1 = refusé et m intact). */
void aead_sceller(const uint8_t cle[32], const uint8_t nonce[12],
                  const uint8_t *ad, size_t nad, uint8_t *m, size_t n, uint8_t tag[16]);
int aead_ouvrir(const uint8_t cle[32], const uint8_t nonce[12],
                const uint8_t *ad, size_t nad, uint8_t *m, size_t n, const uint8_t tag[16]);

/* Ce que sait un super alias (chaînes Pascal) */
typedef struct {
    uint8_t ip[4];
    uint16_t port;                  /* 548 d'habitude */
    unsigned char volume[32];       /* 31 caractères au plus */
    unsigned char nom[64];          /* vide : invité */
    unsigned char mdp[65];          /* 64 au plus (limite de DHX) */
} Fiche;

/* Ressource 'UXsr' : « SA », version, clé (4 octets d'empreinte), nonce,
 * fiche chiffrée de taille fixe (la longueur du mot de passe ne se voit pas),
 * étiquette. */
enum { SCEAU = 228 };
enum { OUVERT = 0, AUTRE_CLE = 1, ABIME = 2 };
void fiche_sceller(const Fiche *f, const uint8_t cle[32], const uint8_t nonce[12], uint8_t s[SCEAU]);
int fiche_ouvrir(const uint8_t s[SCEAU], const uint8_t cle[32], Fiche *f);

/* AFPXVolMountInfo (Technote 1111) pour PBVolumeMount. Volume vide et
 * dialogue permis : AppleShare montre la liste des volumes du serveur. */
enum { AFPX_MAX = 256 };
size_t afpx(const Fiche *f, int dialogue, uint8_t o[AFPX_MAX]);

/* « 192.168.1.20 » ou « 192.168.1.20:548 » (chaîne Pascal) ; 0 = bon */
int ip_lire(const unsigned char *s, uint8_t ip[4], uint16_t *port);
void ip_ecrire(const uint8_t ip[4], unsigned char s[16]);

void effacer(void *p, size_t n);    /* mise à zéro que le compilateur garde */
#endif
