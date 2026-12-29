/* essai_enchainement.py 68k — les conversions de -msoft-float, pour l'essai sous Linux seulement. La libgcc de m68k-linux est faite pour le
   coprocesseur : ces fonctions-là y rendent leur résultat dans fp0, et le code en -msoft-float l'attend dans d0 et d1. Compilé AVEC le
   coprocesseur ; le résultat sort par une union, donc dans d0 et d1. Le vrai programme n'en a pas besoin : la libgcc de Retro68 est la bonne
   (mac68k/verifier.py y veille). */
typedef union { double d; long long l; } D;
typedef union { float f; int i; } F;
long long __floatsidf(int x) { D u; u.d = x; return u.l; }
long long __floatunsidf(unsigned x) { D u; u.d = x; return u.l; }
int __floatsisf(int x) { F u; u.f = (float)x; return u.i; }
int __floatunsisf(unsigned x) { F u; u.f = (float)x; return u.i; }
int __truncdfsf2(double x) { F u; u.f = (float)x; return u.i; }
long long __extendsfdf2(float x) { D u; u.d = x; return u.l; }
int __fixdfsi(double x) { return (int)x; }
int __fixsfsi(float x) { return (int)x; }
unsigned __fixunsdfsi(double x) { return (unsigned)x; }
