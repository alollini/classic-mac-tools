/* GaiaBench_68k : ce que le PowerPC a et que le 68k n'a pas : RAVE, OpenGL, DrawSprocket, AltiVec, le banc d'instructions PowerPC, la Sonde de
   SSS, la reprise après une exception. Les essais correspondants sont absents de la fenêtre (main_sonde_mac9.c) : ces fonctions ne servent
   qu'à l'édition de liens, sauf rave_prevoir et rave_dessiner (le processeur dessine) et mac9_essayer (rien n'est rattrapé). */
#include "../mac9/commun_mac9.h"

int mac9_raveogl = 0;
void mac68_horloge(double *s, int laquelle) { *s = laquelle ? pf_secondes2() : pf_secondes(); }
int mac9_essayer(void (*f)(void *), void *arg, char *mots, Texte *t) { (void)t; mots[0] = 0; f(arg); return 0; }
int rave_prevoir(char *par) { const char *s = "processeur 68k"; while ((*par++ = *s++) != 0) ; return 0; }
int rave_dessiner(int (*f)(void), char *par) { rave_prevoir(par); sonde_dessin = 0; return f(); }
int rave_essai(WindowPtr f, Texte *t, char *v) { (void)f; (void)t; v[0] = 0; return 0; }
int ravecheck_essai(WindowPtr f, char *v) { (void)f; v[0] = 0; return 0; }
int mac9_opengl(long *e) { if (e) *e = 0; return 0; }
int banc_sss_lancer(int c, int a) { (void)c; (void)a; return 0; }
int banc_graph_lancer(WindowPtr f) { (void)f; return 0; }
void banc_graph_lacher(void *p) { (void)p; }
void banc_sss_nettoyer(void) { }
int banc_sss_rates(void) { return 0; }
double banc_sss_mhz(void) { return 0.0; }
int av_preparer(void) { return 0; }
unsigned long av_fma(long n) { return (unsigned long)n; }
unsigned long av_flou(long n) { return (unsigned long)n; }
int av_nj(void) { return 0; }
unsigned long av_empreinte_estimations(void) { return 0; }
unsigned long av_empreinte_entiers(void) { return 0; }
unsigned long av_empreinte_denormaux(void) { return 0; }
