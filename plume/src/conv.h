/* conv.h - le dossier « Plume Conversations » (à côté de l'application) :
 * validation des fichiers, liste, lecture, ajout, import. Voir format.h
 * pour le contenu des fichiers. */
#ifndef CONV_H
#define CONV_H
#include <Files.h>
#include <stddef.h>

typedef struct {
    unsigned char nom[32];     /* chaîne Pascal, MacRoman, 31 caractères au plus */
    unsigned long date;        /* dernière modification */
    long taille;
} ConvInfo;

/* Trouve ou crée le dossier (à côté de l'application ; à défaut, dans Documents). */
OSErr conv_init(void);
/* Valide chaque fichier du dossier (contenu UTF-8/LF, nom de 31 caractères,
 * type TEXT et créateur Plum) puis liste les conversations, la plus récente
 * d'abord. *liste : malloc. *ignores : fichiers laissés de côté. */
OSErr conv_scanner(ConvInfo **liste, int *n, int *ignores);
/* Lit une conversation entière (UTF-8, malloc, terminée par 0). */
OSErr conv_lire(const unsigned char *nom, char **u8, long *n, unsigned long *date);
/* Ajoute du texte à la fin du fichier ; *date : nouvelle date de modification. */
OSErr conv_ajouter(const unsigned char *nom, const char *u8, long n, unsigned long *date);
/* Crée une conversation « racine[_NN].txt » (nom libre : -2, -3...). */
OSErr conv_creer(const unsigned char *racine, size_t sl, int suite,
                 const char *u8, long n, unsigned char nom[32]);
/* Copie un fichier déposé sur l'icône dans le dossier (déjà présent à
 * l'identique : rien n'est copié). 0 : fait ; 1 : pas du texte ; 2 : trop gros ;
 * autre : erreur du système. */
OSErr conv_importer(const FSSpec *src, unsigned char nom[32]);
/* Ouvre le dossier dans le Finder. */
OSErr conv_montrer_dossier(void);

#endif
