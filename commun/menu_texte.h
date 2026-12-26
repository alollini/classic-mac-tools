/* menu_texte.h - menu contextuel (Ctrl-clic ; bouton droit dans l'émulateur) : le même dans
 * Plume et PlumeWeb, pour les pages, les champs et les dialogues. Il ne montre que ce qui
 * s'applique là où l'on clique. */
#ifndef MENU_TEXTE_H
#define MENU_TEXTE_H
#include <Dialogs.h>
#include <Events.h>
#include <TextEdit.h>

void menu_ctx_debut(void);
void menu_ctx_article(char code, const char *u8);
void menu_ctx_groupe(void);              /* un trait avant le prochain article, s'il y en a déjà */
/* Couper 'x', Copier 'c', Coller 'v'. Pas de « Coller sans mise en forme » : tous nos champs ne
 * gardent que le texte, Coller y est donc toujours sans mise en forme. */
void menu_ctx_texte(Boolean selection, Boolean modifiable);
void menu_ctx_tout(Boolean contenu);     /* Tout sélectionner 'a' */
char menu_ctx_choisir(Point ou);         /* code de l'article choisi, 0 : aucun ; ou : coordonnées globales */

/* Ctrl-clic dans un champ : hors de la sélection, le curseur y va (pt : coordonnées du port) */
void te_viser(TEHandle te, Point pt);
/* Dans le filtre d'un dialogue : Cmd-X, C, V, A et le menu contextuel de ses champs ; vrai : fait.
 * Les autres Cmd-lettre y sont sans effet ; Cmd-point et Esc restent au système (Annuler). */
Boolean dialogue_texte(DialogPtr d, const EventRecord *ev);
void presse_papiers(const char *u8);
#endif
