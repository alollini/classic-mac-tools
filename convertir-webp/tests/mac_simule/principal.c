/* nouveau.c + allocateur Mac simulé : mêmes sorties attendues, aucun bloc perdu. */
#include <stdio.h>
#include <stdlib.h>
extern long sim_temp_utilise, sim_temp_max, sim_handles_vivants, sim_temp_refus, sim_maxblock;
int principal(int argc, char **argv);
int main(int argc, char **argv) {
    int r;
    if (argc > 3) sim_temp_max = atol(argv[3]) << 20;      /* mémoire temporaire en Mo */
    r = principal(argc, argv);
    printf("  [mémoire temporaire : %ld bloc(s) non rendu(s), %ld refus]\n", sim_handles_vivants, sim_temp_refus);
    return r || sim_handles_vivants; }
