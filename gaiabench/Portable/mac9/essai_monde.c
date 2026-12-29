/* Gaia r32 — la création du monde calculé, chronométrée (idée d'Alex, 26 déc. 2026). r36 (Alex) : toujours faite, en premier, sans case
   à cocher : on ne peut rien afficher sans monde, et l'orbite, l'animation et le visuel dessinent tous celui-ci. Deux mesures du même calcul, en petit (5 passages, le meilleur) puis en grand (une fois, gardé) ; les
   empreintes disent si le processeur calcule juste (entiers et flottants simples, sans fmadd). Lignes « NIVEAU » : pour
   Outils/niveau.py ; leurs noms ne changent jamais. */
#include <MacTypes.h>
#include "commun_mac9.h"
#include "../monde.h"
#include "../plateforme.h"

int gaia_tout_arreter(void);                                /* main_sonde_mac9.c */
static int dernier = -1, depart, part;
static int avance(int pc) {
    pc = depart + pc * part / 100;
    if (pc != dernier) {
        Texte t;
        dernier = pc;
        t_init(&t, 100);
        t_ajout(&t, "Making a world computed from Gaia DR4: "); t_entier(&t, pc); t_ajout(&t, " %");
        pf_message(t.b);
        pf_free(t.b);
    }
    return gaia_tout_arreter();
}
static void hexa(Texte *t, u32 v) {
    char s[9];
    int i;
    for (i = 7; i >= 0; i--) { s[i] = "0123456789abcdef"[v & 15]; v >>= 4; }
    s[8] = 0;
    t_ajout(t, s);
}
static int juste(Texte *t, const char *quoi, u32 lue, u32 attendue) {
    t_ajout(t, "# fingerprint "); t_ajout(t, quoi); t_ajout(t, ": "); hexa(t, lue);
    if (lue == attendue) { t_ligne(t, " right"); return 1; }
    t_ajout(t, " WRONG, expected "); hexa(t, attendue); t_ligne(t, ": this machine, or this program, computes wrong");
    return 0;
}
static void niveau(Texte *t, const char *nom, double v, const char *unite) {
    t_ajout(t, "LEVEL "); t_ajout(t, nom); t_ajout(t, " "); t_reel(t, v, v < 10.0 ? 3 : v < 1000.0 ? 1 : 0); t_ajout(t, " "); t_ligne(t, unite);
}
int monde_essai(char *verdict) {
    unsigned char *m = 0;
    long n = pf_lire_integre(&m);
    Texte t;
    MondeBilan b;
    Ciel c;
    const char *source;
    double te = 1e9, tc = 1e9;
    int i, e = 1, bon = 1, lent = 0;
    t_init(&t, 3000);
    t_ajout(&t, "No catalog: "); t_entier(&t, n); t_ligne(&t, " bytes of measures (Gaia DR4, clusters of Hunt and Reffert 2024, photos of 17 nebulae), the rest is computed, always the same");
    if (n > 0) for (i = 0; i < 5 && !lent; i++) {                       /* le petit monde : 69 381 étoiles, carte 256 x 128 */
        depart = i * 3; part = 3;
        e = monde_creer(&c, m, n, 1, avance, &b);
        if (e) break;
        if (b.t_etoiles < te) te = b.t_etoiles;
        if (b.t_carte < tc) tc = b.t_carte;
        lent = te + tc > 8.0;                                  /* 39 : un vrai 68040 : le monde entier prend onze fois plus : on s'en passe */
        if (i == 4 || lent || b.e_etoiles != monde_attendu(1, 0) || b.e_carte != monde_attendu(1, 1)) {
            bon &= juste(&t, "small world, stars", b.e_etoiles, monde_attendu(1, 0));
            bon &= juste(&t, "small world, map  ", b.e_carte, monde_attendu(1, 1));
        }
        if (i == 4 || lent) {
            niveau(&t, "world.stars", te > 0 ? (double)c.ne / te * 1.0e-3 : 0.0, "kstars/s");
            niveau(&t, "world.map", tc > 0 ? (double)c.cw * (double)c.ch / tc * 1.0e-6 : 0.0, "Mpixels/s");
        }
        monde_detruire(&c);
    }
    if (m) pf_free(m);
    if (!e) {
        depart = 15; part = 85;
        sonde_ciel_rendre();
        b.vraies = 0;
        e = sonde_ciel(&c, &source, lent, avance, &b);
    }
    if (!e) {
        int entier = c.cw == 1024;
        t_entier(&t, (long)c.ne); t_ajout(&t, " stars: "); t_entier(&t, b.vraies); t_ajout(&t, " real (the brightest of Gaia), ");
        t_entier(&t, b.champ); t_ajout(&t, " of the field, "); t_entier(&t, b.amas); t_ajout(&t, " in "); t_entier(&t, b.d_amas);
        t_ajout(&t, " clusters and "); t_entier(&t, b.complexes); t_ajout(&t, " nurseries; "); t_entier(&t, b.nebules); t_ajout(&t, " nebulae, of which "); t_entier(&t, (long)c.nmod); t_ligne(&t, " real");
        t_entier(&t, (long)c.nf); t_ajout(&t, " leaves, "); t_entier(&t, (long)c.nb); t_ajout(&t, " branches; map "); t_entier(&t, c.cw); t_ajout(&t, " x ");
        t_entier(&t, c.ch); t_ajout(&t, "; memory "); t_reel(&t, (double)b.octets * 1e-6, 1); t_ajout(&t, " MB; stars in "); t_reel(&t, b.t_etoiles, 2);
        t_ajout(&t, " s, map in "); t_reel(&t, b.t_carte, 2); t_ligne(&t, " s");
        bon &= juste(&t, "whole world, stars", b.e_etoiles, monde_attendu(!entier, 0));
        bon &= juste(&t, "whole world, map  ", b.e_carte, monde_attendu(!entier, 1));
        bon &= juste(&t, "nebulae            ", b.e_nebules, monde_attendu(!entier, 2));
        if (!entier) t_ligne(&t, lent ? "Machine too slow for the whole world: the small one is used by the next tests." : "Not enough memory for the whole world: the small one is used by the next tests.");
        n = t.n;
        t_reel(&t, b.t_etoiles + b.t_carte, 1); t_ajout(&t, " s for "); t_entier(&t, (long)c.ne); t_ajout(&t, " stars");
        t_ajout(&t, bon ? "; fingerprints right" : "; FINGERPRINT WRONG"); if (!entier) t_ajout(&t, "; small world");
    } else {
        t_ajout(&t, "error "); t_entier(&t, e); t_ligne(&t, " (1: measures not readable; 2: memory; 3: stopped)");
        n = t.n;
        t_ajout(&t, e == 3 ? "stopped" : e == 2 ? "FAILED: not enough memory" : "FAILED: measures not readable");
    }
    for (i = 0; i < 99 && n + i < t.n; i++) verdict[i] = t.b[n + i];
    verdict[i] = 0;
    mac9_journal_ajouter(t.b, n);
    pf_free(t.b);
    return e ? e : bon ? 0 : 4;
}
