/* Tests sous Linux du format des conversations et des corps de requête.
 * gcc -std=c99 -Isrc -Ithird_party/jsmn tests/test_format.c src/format.c src/api.c src/texte.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "format.h"
#include "api.h"
#include "texte.h"

static int echecs;
#define VERIF(c, msg) do { if (!(c)) { printf("ÉCHEC : %s\n", msg); echecs++; } else printf("ok   : %s\n", msg); } while (0)

static void mr_affiche(const char *titre, const unsigned char *mr, size_t n)
{
    char u[70000];
    size_t i, k = mr_vers_utf8(mr, n, u, sizeof u);
    (void)k;
    printf("%s :\n", titre);
    for (i = 0; u[i]; i++) putchar(u[i]);
    printf("\n---\n");
}

static void nom31(const char *nom_u8, int suite, int doublon, const char *attendu)
{
    unsigned char mr[256], out[32];
    size_t n = utf8_vers_mr(nom_u8, strlen(nom_u8), mr, sizeof mr), sl = fmt_racine(mr, n), on;
    char u[128], m[256];
    int s = fmt_suite(mr, &sl);
    on = fmt_nom31(mr, sl, suite ? suite : s, doublon, out);
    mr_vers_utf8(out, on, u, sizeof u);
    snprintf(m, sizeof m, "nom « %s » -> « %s » (%zu car.), attendu « %s »", nom_u8, u, on, attendu);
    VERIF(on <= 31 && !strcmp(u, attendu), m);
}

int main(void)
{
    /* --- normalisation ---------------------------------------------------- */
    {
        const unsigned char a[] = "\xEF\xBB\xBF## Alex\r\nBonjour \xC3\xA9t\xC3\xA9\r\n";
        size_t n; int ch;
        char *o = fmt_normaliser(a, sizeof a - 1, &n, &ch);
        VERIF(ch && !strcmp(o, "## Alex\nBonjour \xC3\xA9t\xC3\xA9\n"), "UTF-8 avec BOM et CRLF -> UTF-8 LF");
        free(o);
        const unsigned char b[] = "\x83t\x8E \x88 Nice\rfin";        /* MacRoman */
        o = fmt_normaliser(b, sizeof b - 1, &n, &ch);
        VERIF(ch && !strcmp(o, "\xC3\x89t\xC3\xA9 \xC3\xA0 Nice\nfin"), "MacRoman CR -> UTF-8 LF");
        free(o);
        const unsigned char c[] = "deja propre\n";
        o = fmt_normaliser(c, sizeof c - 1, &n, &ch);
        VERIF(!ch, "fichier déjà valide : pas de réécriture");
        free(o);
        VERIF(!fmt_est_texte((const unsigned char *)"ab\0cd", 5), "octet nul : pas du texte");
    }
    /* --- noms ------------------------------------------------------------- */
    nom31("Résumé de la conversation sur Plume et Tiger.txt", 0, 1, "Résumé de la conversation s.txt");
    nom31("Résumé de la conversa#1A2B3.txt", 0, 1, "Résumé de la conversa.txt");
    nom31("Notes de projet#12.txt", 0, 1, "Notes de projet#12.txt");
    nom31("Notes.md", 0, 1, "Notes.txt");
    nom31("Installer Plume", 0, 1, "Installer Plume.txt");
    nom31("Installer Plume.txt", 2, 1, "Installer Plume_02.txt");
    nom31("Installer Plume_02.txt", 0, 1, "Installer Plume_02.txt");
    nom31("Bilan 2026.txt", 0, 2, "Bilan 2026-2.txt");
    nom31("a:b/c.txt", 0, 1, "a-b-c.txt");
    nom31(".cache.txt", 0, 1, "_cache.txt");
    {
        unsigned char r[64]; size_t sl;
        memcpy(r, "Installer Plume_02", 18); sl = 18;
        VERIF(fmt_suite(r, &sl) == 2 && sl == 15, "suite _02 reconnue");
        memcpy(r, "Notes_2026", 10); sl = 10;
        VERIF(fmt_suite(r, &sl) == 1 && sl == 10, "« _2026 » n'est pas une suite");
        unsigned char nom[32]; size_t n = fmt_nom31((const unsigned char *)"Une tres longue conversation su", 31, 12, 1, nom);
        VERIF(n == 31 && !memcmp(nom + 24, "_12.txt", 7), "suite _12 tient en 31 caractères");
    }
    {
        unsigned char t[64]; size_t n;
        const char *m = "  ### Comment installer Inconsolata sous Tiger ?\rEt ensuite";
        n = fmt_titre((const unsigned char *)m, strlen(m), t, 27); t[n] = 0;
        VERIF(!strcmp((char *)t, "Comment installer"), "titre coupé à un mot");
        m = "Bonjour : test/essai";
        n = fmt_titre((const unsigned char *)m, strlen(m), t, 27); t[n] = 0;
        VERIF(!strcmp((char *)t, "Bonjour - test-essai"), "titre sans « : » ni « / »");
    }
    /* --- en-têtes et rendu ------------------------------------------------ */
    VERIF(fmt_entete("## Alex", 7, "Alex") == 1, "en-tête Alex");
    VERIF(fmt_entete("## Claude  ", 11, "Alex") == 2, "en-tête Claude");
    VERIF(fmt_entete("## Introduction", 15, "Alex") == 0, "titre ## ordinaire");
    {
        const char *conv =
            "### Notes importées\n"
            "Le **convertisseur** tourne sous `systemd`.\n"
            "\n\n\n"
            "## Alex\n"
            "Comment voir le *journal* ?\n"
            "## Claude\n"
            "### Journal\n"
            "- tapez la commande :\n"
            "  - sous-liste\n"
            "```bash\n"
            "journalctl --user -u convertir-images-web -n 30\n"
            "## Alex\n"
            "```\n"
            "| a | b |\n"
            "---\n"
            "snake_case_nom et 2 * 3 et **gras `code` dedans**\n";
        FmtRendu r;
        long k;
        VERIF(fmt_rendre(conv, strlen(conv), "Alex", 30000, "avis", &r) == 0, "rendu");
        mr_affiche("rendu", r.texte, (size_t)r.n);
        for (k = 0; k < r.nruns; k++) {
            long f = k + 1 < r.nruns ? r.runs[k + 1].debut : r.n;
            unsigned char seg[200]; size_t sn = (size_t)(f - r.runs[k].debut);
            char u[600];
            if (sn > 60) sn = 60;
            memcpy(seg, r.texte + r.runs[k].debut, sn);
            mr_vers_utf8(seg, sn, u, sizeof u);
            for (char *p = u; *p; p++) if (*p == '\n') *p = '|';
            printf("  run %ld style %d : «%s»\n", r.runs[k].debut, r.runs[k].style, u);
        }
        VERIF(r.debut_dernier > 0 && r.texte[r.debut_dernier] == 'C', "dernier tour = Claude (le ## Alex du bloc ignoré)");
        fmt_liberer(&r);

        /* coupe : 300 tours */
        char *gros = malloc(200000); size_t g = 0; int i;
        for (i = 0; i < 300; i++) g += (size_t)sprintf(gros + g, "## %s\nMessage numéro %d, assez long pour remplir l'affichage de TextEdit.\n\n", i % 2 ? "Claude" : "Alex", i);
        VERIF(fmt_rendre(gros, g, "Alex", 2000, "Début masqué.", &r) == 0 && r.n <= 2000 + 20, "coupe à 2000 caractères");
        VERIF(r.runs[0].style == ST_AVIS && r.runs[1].style == ST_NOM, "coupe sur un début de tour, avis en tête");
        mr_affiche("fin d'une longue conversation (début)", r.texte, 120);
        fmt_liberer(&r);
        free(gros);
    }
    /* --- corps JSON du chat ----------------------------------------------- */
    {
        size_t len;
        const char *c1 = "### Résumé\nNotes importées.\n\n## Alex\nPremière question\n\n## Claude\nRéponse \"citée\"\n\n## Alex\nSuite ?\n";
        char *j = api_corps_chat("claude-haiku-5-5", "Alex", "2026-11-24", "Context: stamps.", 0, c1, strlen(c1), &len);
        VERIF(j != NULL, "corps du chat");
        if (j) { FILE *f = fopen("/tmp/chat.json", "w"); fwrite(j, 1, len, f); fclose(f); free(j); }
        VERIF(api_attend_reponse(c1, strlen(c1), "Alex"), "attend une réponse");
        const char *c2 = "## Claude\nBonjour\n## Alex\nSalut\n";
        j = api_corps_chat("m", "Alex", NULL, NULL, 0, c2, strlen(c2), &len);
        VERIF(j && strstr(j, "(Start of the conversation.)"), "premier tour de Claude : message utilisateur ajouté");
        if (j) { FILE *f = fopen("/tmp/chat2.json", "w"); fwrite(j, 1, len, f); fclose(f); free(j); }
        const char *c3 = "## Alex\nQ\n## Claude\nR\n";
        VERIF(api_corps_chat("m", "Alex", NULL, NULL, 0, c3, strlen(c3), &len) == NULL, "dernier tour Claude : rien à envoyer");
        VERIF(!api_attend_reponse(c3, strlen(c3), "Alex"), "n'attend pas de réponse");
        const char *c4 = "Un résumé sans en-tête.\n\n## Alex\nOn reprend.\n## Alex\nEt encore.\n";
        j = api_corps_chat("m", "Alex", NULL, NULL, 1, c4, strlen(c4), &len);
        VERIF(j && strstr(j, "\"tools\":[{\"type\":\"web_search_20250305\"") != NULL, "recherche web demandée");
        if (j) { FILE *f = fopen("/tmp/chat4.json", "w"); fwrite(j, 1, len, f); fclose(f); free(j); }
        j = api_corps_resume("m", "Alex", c1, strlen(c1), &len);
        if (j) { FILE *f = fopen("/tmp/resume.json", "w"); fwrite(j, 1, len, f); fclose(f); free(j); }
        const unsigned char t[] = "Ceci est un texte a corriger.";
        j = api_corps_reformuler("m", 3, "Context: stamps.", t, sizeof t - 1, &len);
        if (j) { FILE *f = fopen("/tmp/reform.json", "w"); fwrite(j, 1, len, f); fclose(f); free(j); }
    }
    {   /* recherche web : sources ajoutées, sans doublon */
        const char *rep =
          "{\"content\":[{\"type\":\"server_tool_use\",\"id\":\"s1\",\"name\":\"web_search\",\"input\":{\"query\":\"ESA\"}},"
          "{\"type\":\"web_search_tool_result\",\"tool_use_id\":\"s1\",\"content\":[{\"type\":\"web_search_result\",\"url\":\"https://esa.int/a\",\"title\":\"ESA\",\"encrypted_content\":\"xyz\",\"page_age\":null}]},"
          "{\"type\":\"text\",\"text\":\"Selon l'ESA, \"},"
          "{\"type\":\"text\",\"text\":\"la mission part en 2027\",\"citations\":[{\"type\":\"web_search_result_location\",\"url\":\"https://esa.int/a\",\"title\":\"ESA \\u2013 Missions\",\"encrypted_index\":\"e1\",\"cited_text\":\"...\"}]},"
          "{\"type\":\"text\",\"text\":\".\",\"citations\":[{\"type\":\"web_search_result_location\",\"url\":\"https://esa.int/a\",\"title\":\"ESA\",\"encrypted_index\":\"e2\",\"cited_text\":\"...\"},"
          "{\"type\":\"web_search_result_location\",\"url\":\"https://nasa.gov/b\",\"title\":\"NASA\",\"encrypted_index\":\"e3\",\"cited_text\":\"...\"}]}],"
          "\"stop_reason\":\"end_turn\"}";
        char *t; size_t n; int tr; unsigned char err[256];
        int r = api_lire_reponse_u8(rep, strlen(rep), 200, &t, &n, &tr, err, sizeof err);
        printf("réponse avec recherche web :\n%s\n---\n", r == 0 ? t : (char *)err);
        VERIF(r == 0 && strstr(t, "Sources :\n- ESA \xE2\x80\x93 Missions : https://esa.int/a\n- NASA : https://nasa.gov/b") != NULL,
              "sources de la recherche web, sans doublon");
        if (r == 0) free(t);
    }
    {   /* texte avant la recherche puis reprise : nouveau paragraphe ; citations collées */
        const char *rep =
          "{\"content\":[{\"type\":\"text\",\"text\":\"I'll search for that now.\"},"
          "{\"type\":\"server_tool_use\",\"id\":\"s1\",\"name\":\"web_search\",\"input\":{\"query\":\"VA271\"}},"
          "{\"type\":\"web_search_tool_result\",\"tool_use_id\":\"s1\",\"content\":[]},"
          "{\"type\":\"text\",\"text\":\"### Ariane 6 flight VA271\\n\\nLaunch date: \"},"
          "{\"type\":\"text\",\"text\":\"24 November 2026\",\"citations\":[{\"type\":\"web_search_result_location\",\"url\":\"https://esa.int/v\",\"title\":\"ESA\",\"encrypted_index\":\"e\",\"cited_text\":\"...\"}]},"
          "{\"type\":\"text\",\"text\":\", from Kourou.\"}],\"stop_reason\":\"end_turn\"}";
        char *t; size_t n; int tr; unsigned char err[256];
        int r = api_lire_reponse_u8(rep, strlen(rep), 200, &t, &n, &tr, err, sizeof err);
        printf("réponse en deux temps :\n%s\n---\n", r == 0 ? t : (char *)err);
        VERIF(r == 0 && strstr(t, "now.\n\n### Ariane 6 flight VA271\n\nLaunch date: 24 November 2026, from Kourou.") != NULL,
              "reprise après recherche : nouveau paragraphe, citations dans la phrase");
        if (r == 0) free(t);
    }
    {
        const char *rep = "{\"content\":[{\"type\":\"text\",\"text\":\"\\n\\nVoici :\\n```\\nls -l\\n```\\n\"}],\"stop_reason\":\"end_turn\"}";
        char *t; size_t n; int tr; unsigned char err[256];
        VERIF(api_lire_reponse_u8(rep, strlen(rep), 200, &t, &n, &tr, err, sizeof err) == 0 &&
              !strcmp(t, "Voici :\n```\nls -l\n```"), "réponse UTF-8 nettoyée");
        free(t);
    }
    printf("\n%s (%d échec%s)\n", echecs ? "ÉCHECS" : "TOUT EST BON", echecs, echecs > 1 ? "s" : "");
    return echecs != 0;
}
