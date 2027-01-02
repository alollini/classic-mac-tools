/* GaiaBench_68k : un seul programme pour un 68040 avec coprocesseur et pour ce qui n'en a pas (Classic, SSS, un 68LC040).
   Ce qui calcule le monde et les images (noyau, monde, maths, sonde, essai_monde) est compilé pour le 68040 ; tout le reste,
   fenêtre, journal, Sonde 68k, en -msoft-float, pour tout 68020. Le programme n'appelle les premiers que si le coprocesseur est là.
   Les deux façons de compiler passent les arguments de même (sur la pile), mais pas un résultat à virgule (fp0, ou d0 et d1) : une
   fonction qui en rend un ne peut pas être appelée d'un côté à l'autre. Il y en a deux, les horloges ; ce fichier, inclus d'office
   dans les fichiers du 68040, les remplace par un pont. mac68k/verifier.py refuse la compilation s'il en vient d'autres. */
#define pf_secondes h_secondes
#define pf_secondes2 h_secondes2
#define NOYAU_SANS_TEXTE
