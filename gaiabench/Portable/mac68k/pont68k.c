/* Voir pont68k.h (inclus d'office). Compilé pour le 68040. */
void mac68_horloge(double *s, int laquelle);                  /* remplacants68k.c, en -msoft-float */
double h_secondes(void) { double s; mac68_horloge(&s, 0); return s; }
double h_secondes2(void) { double s; mac68_horloge(&s, 1); return s; }
void mac68_coprocesseur(void) { __asm__ volatile ("fmove.l %0,%%fpcr" : : "d"(0)); }
