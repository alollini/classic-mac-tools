#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "api.h"
#include "texte.h"
static void montrer(const char *titre, const unsigned char *mr, size_t n) {
    char u[4096]; size_t k = mr_vers_utf8(mr, n, u, sizeof u);
    printf("%s [%zu] : %s\n", titre, n, u); (void)k; }
int main(void) {
    /* « Été à Nice »<CR>oblitération (MacRoman) */
    const unsigned char src[] = "\xC7\xCA\x83t\x8E \x88 Nice\xCA\xC8\rOblit\x8Eration \"1er jour\"";
    size_t len; char *j = api_corps_traduction("claude-haiku-5-5", 1, 3, "Context: stamps.", "Keep French titles in italics.", src, sizeof src - 1, &len);
    FILE *f = fopen("/tmp/corps.json", "w"); fwrite(j, 1, len, f); fclose(f); free(j);
    j = api_corps_test("claude-haiku-5-5", &len); f = fopen("/tmp/test.json", "w"); fwrite(j, 1, len, f); fclose(f); free(j);
    const char *rep = "{\"id\":\"msg_1\",\"type\":\"message\",\"role\":\"assistant\",\"content\":["
        "{\"type\":\"thinking\",\"thinking\":\"hmm\"},"
        "{\"type\":\"text\",\"text\":\"\\u00abEstate a Nizza\\u202f\\u00bb\\nAnnullo \\\"primo giorno\\\" \\ud83d\\ude80 Ope\\u0301ra\\u2009\\u2013 fin\"}],"
        "\"stop_reason\":\"end_turn\",\"usage\":{\"input_tokens\":10}}";
    unsigned char *t, err[256]; size_t n; int tr;
    int r = api_lire_reponse(rep, strlen(rep), 200, &t, &n, &tr, err, sizeof err);
    printf("retour %d tronqué %d\n", r, tr); if (!r) { montrer("texte", t, n); for (size_t i=0;i<n;i++) if (t[i]=='\r') printf("  (CR à la position %zu)\n", i); free(t); }
    const char *e1 = "{\"type\":\"error\",\"error\":{\"type\":\"authentication_error\",\"message\":\"invalid x-api-key\"}}";
    r = api_lire_reponse(e1, strlen(e1), 401, &t, &n, &tr, err, sizeof err); printf("retour %d\n", r); montrer("erreur", err, strlen((char*)err));
    const char *e2 = "<html>502 Bad Gateway</html>";
    r = api_lire_reponse(e2, strlen(e2), 502, &t, &n, &tr, err, sizeof err); printf("retour %d\n", r); montrer("erreur", err, strlen((char*)err));
    const char *e3 = "{\"content\":[{\"type\":\"text\",\"text\":\"coupé\"}],\"stop_reason\":\"max_tokens\"}";
    r = api_lire_reponse(e3, strlen(e3), 200, &t, &n, &tr, err, sizeof err); printf("retour %d tronqué %d\n", r, tr); if(!r) free(t);
    return 0; }
