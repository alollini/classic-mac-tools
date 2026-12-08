/* cv_icone_mac.h - pose de l'icône personnalisée (Toolbox, Iconizer et Plume) */
#ifndef CV_ICONE_MAC_H
#define CV_ICONE_MAC_H
#include <Files.h>

/* Remplace toute la fourche de ressources par f (n octets, cv_icone_fourche),
 * la relit, puis met le drapeau Finder « icône personnalisée » ; la date de
 * modification du fichier est remise telle qu'elle était. En cas d'échec, la
 * fourche est vidée et le drapeau ôté : le fichier reste lisible, sans icône.
 * Le fichier de données n'est jamais ouvert. */
OSErr cv_icone_poser(const FSSpec *fs, const unsigned char *f, long n);

/* Drapeau mis et fourche contenant déjà l'icône d'Iconizer (ICN#, il32, l8mk) ? */
Boolean cv_icone_deja(const FSSpec *fs);

/* d5 : drapeau mis et fourche réduite à notre icône, rien d'autre ? (JPG, PNG) */
Boolean cv_icone_seule_mac(const FSSpec *fs);

/* d5 : icône ajoutée à la fourche existante, ses autres ressources gardées
 * (GIF). Fourche illisible : rien n'est touché (paramErr). En cas d'échec
 * d'écriture, l'ancienne fourche est remise. */
OSErr cv_icone_ajouter(const FSSpec *fs, const unsigned char *f, long n);

/* d5 : fourche vidée, drapeau ôté, date de modification gardée (JPG, PNG
 * sans icône possible : seule l'image reste) */
OSErr cv_fourche_vider(const FSSpec *fs);

/* d9 : fourche de ressources entière en mémoire (*b : cv_mem_malloc, NULL
 * si vide, *n = 0) ; paramErr au-delà de 16 Mo */
OSErr cv_fourche_lire(const FSSpec *fs, unsigned char **b, long *n);
/* d6 : icône marquée « incomplète » (bas en rouge pur, cv_icone_bas_rouge) ? */
Boolean cv_icone_marquee_mac(const FSSpec *fs);
/* d6 : drapeau mis et fourche identique à f (n octets) ? (rien à réécrire) */
Boolean cv_fourche_egale(const FSSpec *fs, const unsigned char *f, long n);
/* Longueur de la fourche de ressources (0 si vide ou illisible) */
long cv_fourche_longueur(const FSSpec *fs);

#endif
