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

#endif
