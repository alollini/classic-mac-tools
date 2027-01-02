#!/usr/bin/env python3
"""essai_etats.py — les deux fichiers d'état des bancs et de la Sonde 68k, écrits puis relus par le vrai code (banc_sss.c, essai_sonde68k.c).
   Pourquoi : en passant le journal à l'anglais (40), l'écriture a changé, la relecture cherchait encore des lettres françaises : après un plantage,
   l'étape fautive n'était plus sautée. Vu dans Executor le 29 déc. ; ici, une seconde.      python3 -I Outils/essai_etats.py      BON, ou FAUX"""
import os, re, subprocess, sys, tempfile
P = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Portable'); t = tempfile.mkdtemp()
def bloc(s, debut, fin): i = s.index(debut); return s[i:s.index(fin, i)]
banc = open(P + '/mac9/banc_sss.c', encoding='utf-8').read(); sonde = open(P + '/mac68k/essai_sonde68k.c', encoding='utf-8').read()
c = r'''#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "noyau.h"
#include "plateforme.h"
void *pf_alloc(unsigned long n) { return calloc(1, n); } void pf_free(void *p) { free(p); }
static char fichier[5000]; static long taille = -1;
int pf_ecrire(const char *n, const char *b, long k) { long i; for (i = 0; i < k; i++) fichier[i] = b[i] == '\n' ? '\r' : b[i]; taille = k; return 0; }      /* CR, comme sur le Mac */
long pf_lire(const char *n, unsigned char **b) { if (taille < 0) return -1; *b = malloc(taille + 1); memcpy(*b, fichier, taille); return taille; }
double pf_secondes(void) { return 0; } void mac9_effacer(const char *n) { taille = -1; } void gaia_etape(const char *q) {}
static int fautes; static void verifier(int ok, const char *q) { printf("%s : %s\n", ok ? "ok" : "FAUX", q); fautes += !ok; }
#define ETAT "e"
#define SONDE68_ETAT "e"
static int egal(const char *a, const char *b) { return !strcmp(a, b); }
static void copier(char *d, const char *s, int max) { int i = 0; while (s[i] && i < max - 1) { d[i] = s[i]; i++; } d[i] = 0; }
static char sauter[40][48]; static int nsauter;
''' + bloc(banc, 'static void etat_ecrire(', '/* ------------------------------------------------------------------ résultats') \
  + '\n#define contient s68_contient\n#define sauter s68_sauter\n#define apres s68_apres\n#define etat_relire s68_relire\n#define en_cours s68_en_cours\n' \
  + bloc(sonde, 'static char sautes[200]', '/* ------------------------------------------------------------------ les vitesses') + r'''
#undef sauter
int main(void) {
    etat_ecrire("gfx.gl.opening", 0); etat_lire(); verifier(nsauter == 1 && a_sauter("gfx.gl.opening"), "banc : l'étape qui a planté sera sautée");
    etat_ecrire("rob.memory", 0); nsauter = 0; { etat_lire(); } verifier(nsauter == 2 && a_sauter("gfx.gl.opening") && a_sauter("rob.memory"), "banc : deux plantages de suite, les deux sautées");
    etat_ecrire("", 1); nsauter = 0; etat_lire(); verifier(nsauter == 2, "banc : fin normale, elles le restent, sans une troisième");
    taille = -1; s68_en_cours("exceptions"); s68_relire(); verifier(s68_contient(sautes, "exceptions") && !s68_contient(sautes, "bcd"), "sonde 68k : le groupe qui a planté sera sauté");
    s68_en_cours("bcd"); sautes[0] = 0; s68_relire(); verifier(s68_contient(sautes, "exceptions") && s68_contient(sautes, "bcd"), "sonde 68k : les deux");
    puts(fautes ? "FAUX" : "BON"); return fautes != 0;
}
'''
open(t + '/e.c', 'w', encoding='utf-8').write(c)
subprocess.run(['gcc', '-g', '-w', '-fsanitize=address,undefined', '-I' + P, t + '/e.c', P + '/noyau.c', P + '/maths.c', '-o', t + '/e', '-lm'], check=True)
sys.exit(subprocess.run([t + '/e'], env=dict(os.environ, ASAN_OPTIONS='detect_leaks=0')).returncode)
