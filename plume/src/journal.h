/* journal.h - fichier « Plume Journal » (dossier Préférences), remis à zéro à
 * chaque lancement.
 *   journal()          une ligne utile (une ou deux par demande), écrite aussitôt
 *   journal_detail()   le détail d'une connexion (états TLS, octets...) : gardé
 *                      en mémoire, écrit seulement si la demande échoue
 *                      (ou toujours, avec la ligne « journal=1 » des préférences)
 * Mesures : temps en millisecondes, mémoire libre minimale, pile utilisée. */
#ifndef JOURNAL_H
#define JOURNAL_H

#define PLUME_VERSION "1.0d23"
/* 1.0d19 : la même présentation partout (API Claude, Wikimedia, sites, en
 * https comme en http), qu'il tourne sous Mac OS 9, SheepShaver ou Classic */
#define PLUME_UA "Plume/" PLUME_VERSION " (alollini's Plume browser; Macintosh; PPC Mac OS 9.0.4; " \
                 "+https://www.espacelollini.com/) Certainly/BearSSL"

extern int journal_complet;                      /* 1 : tout le détail sur le disque */

void journal_ouvrir(void);
void journal(const char *u8);                    /* une ligne, UTF-8 */
void journal_n(const char *u8, long nombre);     /* une ligne terminée par un nombre */
void journal_detail(const char *u8, long nombre);/* détail (nombre -999999 : aucun) */
void journal_detail_effacer(void);               /* début d'une demande */
void journal_detail_ecrire(void);                /* échec : le détail va sur le disque */

/* Chronomètre en microsecondes (Microseconds), pour des écarts en ms */
unsigned long journal_us(void);
/* Mémoire : note la mémoire libre si c'est un nouveau minimum */
void journal_memoire(void);
/* Pile : peinte au lancement, mesurée ensuite (octets utilisés au plus) */
void journal_pile_peindre(void);
long journal_pile_max(void);
/* Bilan (à la fin) : mémoire libre minimale, pile, partition */
void journal_bilan(void);

#endif
