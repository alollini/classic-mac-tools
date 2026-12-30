/* essai_installeur.c - l'installeur entier, sur des disques en mémoire (GPL 2 ou suivante)
 *
 * Le vrai source, compilé en 68k et lancé par QEMU, avec la vraie liste et les vrais dossiers à côté de lui : Mac OS 9 avec
 * d'anciennes versions et Power Windows, Mac OS 8.1 en 68k, Classic avec Tiger sur un
 * autre disque ; et les deux disques du labo de ShapeShiftShaver (28 déc.) : un 9.0.4 sans
 * dossier Applications, un 8.1 français qui ne connaît pas 'apps', n'a pas ce dossier non
 * plus et dont Kaleidoscope s'écrit « Kaléidoscope ». Puis la même installation cent fois et plus, le disque refusant à chaque
 * fois un geste différent (écriture, déplacement, nom...) : aucun fichier d'Alex ne doit
 * manquer, aucun des nôtres n'être à moitié écrit, et « Tout retirer » doit tout rendre.
 * Lancer : bash installeur/tests/essai.sh ; la dernière ligne compte les fautes.
 */
#include <Multiverse.h>
/* les deux icônes de son dossier (habiller) : 3 000 octets, 1 pour un 68k, 2 pour un PowerPC */
static unsigned char icones_[2][3000]; static unsigned char *icones_p[2];
Handle GetResource(OSType t, short k) { int i; if (t != 'CMTf' || k < 1 || k > 2) return 0; k--; for (i = 0; i < 3000; i++) icones_[k][i] = i * (k + 3); icones_p[k] = icones_[k]; return (Handle)&icones_p[k]; }
long GetHandleSize(Handle h) { return 3000; } void HLock(Handle h) {} void HUnlock(Handle h) {}
/* la fenêtre et le Finder, quand il travaille seul (8c) */
static OSType suivant; OSErr AECreateDesc(OSType a, const void *b, long c, AEDesc *d) { return 0; } OSErr AECreateAppleEvent(OSType a, OSType id, const AEDesc *d, short r, long t, AppleEvent *e) { suivant = id; return 0; }
OSErr AESend(const AppleEvent *a, AppleEvent *b, long c, short d, long e, void *f, void *g) { return 0; } OSErr AEDisposeDesc(AppleEvent *a) { return 0; }
void HideControl(ControlHandle c) {} void ShowControl(ControlHandle c) {} void HiliteControl(ControlHandle c, short k) { (*c)->contrlHilite = k; } void SetControlValue(ControlHandle c, short k) {} void SetControlTitle(ControlHandle c, ConstStr255Param t) {} void InvalRect(const Rect *r) {}
void MoveTo(short a, short b) {} void LineTo(short a, short b) {} void DrawText(const void *p, short a, short b) {} void DrawControls(WindowPtr w) {} void RGBForeColor(const RGBColor *c) {} void ForeColor(long c) {} void FrameRoundRect(const Rect *r, short a, short b) {} void PenSize(short a, short b) {} void PenNormal(void) {} void DrawString(ConstStr255Param s) {} void InsetRect(Rect *r, short a, short b) {} void SetPort(GrafPtr p) {}
#define main installeur_main
#include "installeur.c"
#undef main
#define OWN_VOLUMES
#include "disk.h"

static Node *paquet_ici; static int disques = 1, tiger_sur, apps_connu = 1, nu, themes_fr;	/* nu : un disque du labo, sans rien à nous ni dossier Applications */ static unsigned short libres = 20000;
static const char *nom_apps = "Applications", *nom_ctrl = "Control Panels";
void SetRect(Rect *r, short a, short b, short c, short d) {} void TextFont(short a) {} void TextSize(short a) {} void TextFace(short a) {} void EraseRect(const Rect *r) {} void TETextBox(void *p, long n, const Rect *r, short j) {}
short CurResFile(void) { return 1; }
OSErr PBGetFCBInfoSync(FCBPBRec *p) { memcpy(p->ioNamePtr, paquet_ici->name, 64); p->ioFCBVRefNum = paquet_ici->vol; p->ioFCBParID = paquet_ici->parent; return 0; }
void StringToNum(ConstStr255Param s, long *n) { char b[40]; memcpy(b, s + 1, s[0]); b[s[0]] = 0; *n = strtol(b, 0, 10); }
OSErr PBDirCreateSync(HParamBlockRec *p) { char s[64]; HFileParam *h = &p->fileParam; FAULT; if (child(h->ioVRefNum, h->ioDirID, h->ioNamePtr)) return dupFNErr;
	memcpy(s, h->ioNamePtr + 1, h->ioNamePtr[0]); s[h->ioNamePtr[0]] = 0; h->ioDirID = put_node(h->ioVRefNum, h->ioDirID, s, 1)->id; return 0; }
OSErr PBHGetVInfoSync(HParamBlockRec *p) { HVolumeParam *h = &p->volumeParam; int k = h->ioVolIndex ? h->ioVolIndex : h->ioVRefNum; if (k < 1 || k > disques) return -35; h->ioVRefNum = k; h->ioVFrBlk = libres; h->ioVAlBlkSiz = 4096; return 0; }
static Node *dans(int vol, long dir, const char *nom, Boolean creer) { Node *x = child(vol, dir, pn(nom)); return x || !creer ? x : put_node(vol, dir, nom, 1); }
OSErr FindFolder(short v, OSType t, Boolean c, short *vol, long *dir) { Node *x; *vol = v > 0 ? v : 1;
	x = t == 'apps' ? apps_connu ? dans(1, 2, nom_apps, c) : 0 : t == 'trsh' ? dans(*vol, 2, "Trash", c) : t == 'desk' ? dans(1, 2, "Desktop Folder", c) : t == 'macs' ? byid(1, blessed[1])
		: t == 'ctrl' ? dans(1, blessed[1], nom_ctrl, c) : t == 'ctrD' ? dans(1, blessed[1], "Control Panels (Disabled)", c) : t == 'extn' ? dans(1, blessed[1], "Extensions", c)
		: t == 'extD' ? dans(1, blessed[1], "Extensions (Disabled)", c) : t == 'pref' ? dans(1, blessed[1], "Preferences", c) : 0;
	if (!x) return fnfErr; *dir = x->id; return 0; }

static int fautes; static const char *cas;
static void faux(const char *quoi, const char *nom) { fautes++; printf("    FAUTE (%s) : %s %s\n", cas, quoi, nom); }
static Node *mettre(int vol, long dir, const char *nom, const char *tc, const char *texte) { Node *x = put_node(vol, dir, nom, 0); int k; memcpy(&x->type, tc, 4); memcpy(&x->creator, tc + 4, 4);
	x->cr = 1000 + x->id; for (k = 0; k < 2; k++) { x->n[k] = strlen(texte) * (k + 1); x->f[k] = malloc(x->n[k] + 1); memcpy(x->f[k], texte, strlen(texte)); if (k) memcpy(x->f[k] + strlen(texte), texte, strlen(texte)); } return x; }

static unsigned char *octets, *clair; static long combien, long_clair;	/* la liste ; les dossiers en clair, posés à côté de l'installeur */
static const char *sans_dossier = "", *sans_fichier = ""; static unsigned char *victime; static int seul;
static Node *dans(int vol, long dir, const char *nom, Boolean creer);
static int au_paquet(const unsigned char *f) { return f == octets || (f >= clair && f < clair + long_clair); }
static void poser_dossiers(long bureau) { unsigned char *p = clair; if (seul) return; while (p < clair + long_clair) { char d[40], n[40]; Node *x; int k; long l[2]; memcpy(d, p + 1, p[0]); d[p[0]] = 0; memcpy(n, p + 33, p[32]); n[p[32]] = 0;
	memcpy(l, p + 74, 8); if (strcmp(d, sans_dossier)) { Node *y = dans(1, bureau, d, 1); if (strcmp(n, sans_fichier)) { x = put_node(1, y->id, n, 0); memcpy(&x->type, p + 64, 4); memcpy(&x->creator, p + 68, 4); x->cr = 5000 + x->id;
		for (k = 0; k < 2; k++) { x->n[k] = l[k]; x->f[k] = l[k] ? p + 82 + (k ? l[0] : 0) : 0; } } } p += 82 + l[0] + l[1]; } }
static void libre(void) { int i, k; for (i = 0; i < NODES; i++) for (k = 0; k < 2; k++) { if (N[i].f[k] && !au_paquet(N[i].f[k])) free(N[i].f[k]); N[i].f[k] = 0; } }
/* Un Mac : 9 (PowerPC), 8 (68k, 8.1), 0 (Classic) */
static void mac(int lequel) {
	Node *s; long outils; const char *c;
	libre(); memset(N, 0, sizeof N); memset(O, 0, sizeof O); next_id = 100; fault = 0; region = 0; disques = 1; tiger_sur = 0; nom_apps = "Applications"; nom_ctrl = "Control Panels"; apps_connu = 1; libres = 20000; note_faite = 0; etape = AVANT; etat[0] = 0;
	put_node(1, 1, "Macintosh HD", 1)->id = 2; s = put_node(1, 2, "System Folder", 1); blessed[1] = s->id;
	sysv = lequel == 9 ? 0x0904 : lequel == 8 ? 0x0810 : 0x0922; sysa = lequel == 8 ? 1 : 2; classic_mode = !lequel; sssi = lequel == 9 ? "ShapeShiftShaver r86 ; x" : lequel == 8 ? "Basilisk II r86 ; x" : 0;
	mac81 = lequel == 8; if (lequel == 8) region = 1, nom_ctrl = "Tableaux de bord", apps_connu = 0;	/* Mac OS 8.1 ne connaît pas 'apps' */
	if (!lequel) nom_apps = "Applications (Mac OS 9)";
	mettre(1, dans(1, s->id, nom_ctrl, 1)->id, "Memory", "cdevmemo", "memoire"); mettre(1, dans(1, s->id, "Extensions", 1)->id, "CarbonLib", "INITcbon", "carbone");
	dans(1, s->id, "Preferences", 1); if (!nu) dans(1, 2, nom_apps, 1);
	if (nu) { long ctrl = dans(1, s->id, nom_ctrl, 0)->id;		/* Kaleidoscope 2.3.1, en français « Kaléidoscope », et Power Windows */
		mettre(1, ctrl, lequel == 8 ? "Kal\216idoscope" : "Kaleidoscope", "cdevAcid", "Kaleidoscope 2.3.1"); mettre(1, ctrl, "Power Windows", "cdevpWin", "Power Windows 2.4.5");
		if (themes_fr) mettre(1, dans(1, s->id, "Th\217mes Kal\216idoscope", 1)->id, "Mon th\217me", "ColrAcid", "un theme d'Alex"); }
	if (lequel == 9 && !nu) {						/* les affaires d'Alex : anciennes versions, Power Windows, son thème */
		long ctrl = dans(1, s->id, nom_ctrl, 0)->id, k;
		mettre(1, ctrl, "UX fixer", "cdevUXfx", "UX fixer d10"); mettre(1, ctrl, "UX fixer (d6)", "cdevUXfx", "UX fixer d6"); mettre(1, ctrl, "Power Windows", "cdevpWin", "Power Windows"); mettre(1, ctrl, "Kaleidoscope", "cdevAcid", "Kaleidoscope 2.3.1");
		k = dans(1, s->id, "Kaleidoscope Schemes", 1)->id; mettre(1, k, "Alex grey", "ColrAcid", "son Alex grey 2"); mettre(1, k, "Another scheme", "ColrAcid", "un autre");
		k = dans(1, dans(1, 2, nom_apps, 0)->id, "Classic Mac Tools", 1)->id; mettre(1, k, "Plume d23", "APPLPlum", "Plume d23"); mettre(1, k, "Alex's notes", "TEXTttxt", "a garder");
		k = dans(1, k, "Old versions", 1)->id; mettre(1, k, "UX fixer", "cdevUXfx", "un plus vieux encore");
		mettre(1, dans(1, s->id, "Preferences", 0)->id, "Plume Preferences", "prefPlum", "sa cle API"); }
	if (!lequel) { long b; int v = tiger_sur = 2; disques = 2; put_node(2, 1, "Tiger", 1)->id = 3; b = 2; put_node(2, 1, "x", 1); child(2, 1, pn("Tiger"))->id = 2;
		dans(2, dans(2, dans(2, 2, "System", 1)->id, "Library", 1)->id, "CoreServices", 1); b = dans(2, 2, "Applications", 1)->id; mettre(2, b, "Classic propre.term", "TEXTtrmx", "une vieille copie"); (void)v; }
	paquet_ici = put_node(1, dans(1, 2, "Desktop Folder", 1)->id, "Installer", 0); paquet_ici->type = 'APPL'; paquet_ici->creator = 'CMTi'; paquet_ici->f[0] = octets; paquet_ici->n[0] = combien; poser_dossiers(paquet_ici->parent); }
static void ouvrir_installeur(void) { francais_ = 0; machine(); faire_table(); etape = AVANT; if (!lire_liste()) { faux("la liste ne se lit pas", ""); return; } { char *t = note_lire(); note_faite = t != 0; if (t) DisposePtr(t); } regarder(true); }

static Node avant[NODES]; static unsigned char *av[NODES][2];
static void retenir(void) { int i, k; for (i = 0; i < NODES; i++) for (k = 0; k < 2; k++) { free(av[i][k]); av[i][k] = 0; } memcpy(avant, N, sizeof N); for (i = 0; i < NODES; i++) for (k = 0; k < 2; k++) if (N[i].used && N[i].n[k] && N[i].f[k] != octets) memcpy(av[i][k] = malloc(N[i].n[k]), N[i].f[k], N[i].n[k]); }
/* Rien d'avant ne manque ; a_sa_place : chacun est où il était, sous son nom */
static void rien_perdu(int a_sa_place) { int i, k; char s[64]; for (i = 0; i < NODES; i++) { Node *x = byid(avant[i].vol, avant[i].id); if (!avant[i].used) continue; memcpy(s, avant[i].name + 1, 63); s[avant[i].name[0]] = 0;
	if (!x) { faux("perdu :", s); continue; } if (x->dir) continue;
	for (k = 0; k < 2; k++) if (x->n[k] != avant[i].n[k] || (av[i][k] && memcmp(x->f[k], av[i][k], x->n[k]))) faux("changé :", s);
	if (x->type != avant[i].type || x->creator != avant[i].creator || x->cr != avant[i].cr) faux("infos changées :", s);
	if (a_sa_place && (x->parent != avant[i].parent || memcmp(x->name, avant[i].name, x->name[0] + 1))) faux("pas remis :", s); } }
/* Tout ce qui n'était pas là : entier, et à nous. final : le provisoire ne doit pas rester non plus */
static int icone_vue;
static void les_notres(int en_place, int final) { int i, j; long corbeille = child(1, 2, pn("Trash")) ? child(1, 2, pn("Trash"))->id : -1, corbeille2 = disques > 1 && child(2, 2, pn("Trash")) ? child(2, 2, pn("Trash"))->id : -1; char s[64];
	for (i = 0; i < NODES; i++) { Node *x = &N[i]; u32 crc[2]; int k, vu = 0; if (!x->used || x->dir) continue; for (j = 0; j < NODES && !(avant[j].used && avant[j].id == x->id && avant[j].vol == x->vol); j++) ; if (j < NODES) continue;
		memcpy(s, x->name + 1, 63); s[x->name[0]] = 0; if (!strcmp(s, "Classic Mac Tools") && x->type == 'TEXT') { if (!en_place && final) faux("la note reste", ""); continue; }
		if (x->type == 'CMTt') { if (final) faux("un provisoire reste", ""); continue; }
		if (!strcmp(s, "Icon\r")) { Node *d = byid(x->vol, x->parent); const unsigned char *b = (unsigned char *)*GetResource('CMTf', ppc ? 2 : 1);	/* l'icône du dossier */
			if (!final) continue; if (!en_place) { faux("l'icône du dossier reste", ""); continue; }
			if (x->type != 'icon' || x->creator != 'MACS' || !(x->flags & 0x4000) || x->n[0] || x->n[1] != 3000 || memcmp(x->f[1], b, 16) || memcmp(x->f[1] + 256, b + 256, 2744) || !(d->flags & 0x0400) || d != child(d->vol, d->parent, pn("Classic Mac Tools"))) faux("l'icône du dossier : pas la bonne", ""); icone_vue = 1; continue; }
		for (k = 0; k < 2; k++) { u32 c = 0xFFFFFFFF; long n; for (n = 0; n < x->n[k]; n++) if (!k || n < 16 || n > 255) c = table[(c ^ x->f[k][n]) & 255] ^ c >> 8; crc[k] = ~c; }
		for (j = 0; j < tete.nfichiers; j++) vu |= fichiers[j].n[0] == x->n[0] && fichiers[j].n[1] == x->n[1] && fichiers[j].crc[0] == crc[0] && fichiers[j].crc[1] == crc[1] && fichiers[j].type == x->type && fichiers[j].createur == x->creator;
		if (!vu) faux("pas entier :", s); if (!en_place && final && x->parent != corbeille && x->parent != corbeille2) faux("pas retiré :", s); }
	for (i = 0; i < NODES && !en_place && final; i++) { Node *x = &N[i]; if (!x->used || !x->dir) continue;		/* pas même un dossier vide (labo de SSS : il en restait deux) */
		for (j = 0; j < NODES && !(avant[j].used && avant[j].id == x->id && avant[j].vol == x->vol); j++) ; memcpy(s, x->name + 1, 63); s[x->name[0]] = 0;
		if (j == NODES && strcmp(s, "Trash")) faux("dossier resté :", s); } }
static int poses(void) { int j, n = 0; for (j = 0; j < tete.nfichiers; j++) { Lieu l; n += lieu(fichiers[j].lieu, false, &l) && pareil(&l, &fichiers[j], true); } return n; }
static void dire(const char *t) { short p; char s[200]; printf("  %s\n", t); for (p = 0; p < tete.nparties; p++) { ligne(p, s, sizeof s); printf("    %c %-26.*s %s\n", refus[p] ? '-' : coche[p] ? 'x' : 'o', parties[p].nom[0], parties[p].nom + 1, s); } }
static void arbre(int vol, long dir, int n) { int i; for (i = 0; i < NODES; i++) if (N[i].used && N[i].vol == vol && N[i].parent == dir) { printf("    %*s%.*s%s\n", n * 2, "", N[i].name[0], N[i].name + 1, N[i].dir ? "/" : ""); if (N[i].dir) arbre(vol, N[i].id, n + 1); } }
static char *lire(const char *f, long *n) { FILE *x = fopen(f, "rb"); char *b; fseek(x, 0, 2); *n = ftell(x); rewind(x); b = malloc(*n); fread(b, 1, *n, x); fclose(x); return b; }
static Boolean ici_existe(short k, const char *nom) { Lieu l; return lieu(k, false, &l) && child(l.vol, l.dir, pn(nom)); }

static int un(short k, OSType type, OSType cre) { Lieu l; int i, n = 0; if (lieu(k, false, &l)) for (i = 0; i < NODES; i++) n += N[i].used && N[i].vol == l.vol && N[i].parent == l.dir && N[i].type == type && N[i].creator == cre; return n; }

int main(int argc, char **argv)
{
	int k, n; char *t;
	setbuf(stdout, 0);
	octets = (unsigned char *)lire(argv[1], &combien); clair = (unsigned char *)lire(argv[2], &long_clair);

	printf("%s\n", cas = "1. Mac OS 9.0.4 dans ShapeShiftShaver, d'anciennes versions, Power Windows, Kaleidoscope");
	mac(9); retenir(); ouvrir_installeur(); dire("au lancement"); installer(); printf("    -> %s\n", etat); rien_perdu(0); les_notres(1, 1);
	if (poses() != tete.nfichiers - 2) faux("tout n'est pas posé", "");	/* tout, sauf les deux fichiers de Classic propre */
	if (etape != REDEMARRER) faux("redémarrer n'est pas demandé", "");
	if (!ici_existe(PANNEAUX_OFF, "Power Windows") || ici_existe(PANNEAUX, "Power Windows")) faux("Power Windows n'est pas désactivé", "");
	if (!ici_existe(ANCIENNES, "UX fixer 2") || !ici_existe(ANCIENNES, "UX fixer (d6)") || !ici_existe(ANCIENNES, "Plume d23") || !ici_existe(ANCIENNES, "Alex grey") || !ici_existe(THEMES, "Another scheme")) faux("Old versions", "");
	arbre(1, child(1, 2, pn("Applications"))->id, 0); t = note_lire(); for (k = 0; t && t[k]; k++) putchar(t[k] == '\r' ? '\n' : t[k]);
	printf("%s\n", cas = "2. Relancé : tout y est déjà"); ouvrir_installeur(); dire("au lancement"); for (k = 0; k < tete.nparties; k++) if (coche[k]) faux("coché alors qu'il est là", ""); else coche[k] = !refus[k];
	installer(); printf("    -> %s\n", etat); if (etape != FAIT) faux("il redemande de redémarrer", "");
	printf("%s\n", cas = "2b. Tout y est, mais Power Windows est revenu : UX fixer est encore à faire, et lui seul");
	{ long ctrl = dans(1, blessed[1], nom_ctrl, 0)->id; Node *off = child(1, dans(1, blessed[1], "Control Panels (Disabled)", 0)->id, pn("Power Windows")); long la = off->parent; off->parent = ctrl; ouvrir_installeur(); dire("au lancement");
		for (k = 0; k < tete.nparties; k++) if (coche[k] != (parties[k].code == 'uxfx')) faux("pas les bonnes cases", "");
		installer(); printf("    -> %s\n", etat); if (ici_existe(PANNEAUX, "Power Windows") || off->parent != la || etape != REDEMARRER) faux("Power Windows encore là", ""); }
	printf("%s\n", cas = "3. Tout retirer, après le changement d'heure"); for (k = 0; k < NODES; k++) N[k].cr -= 3600; for (k = 0; k < NODES; k++) avant[k].cr -= 3600; etape = AVANT; retirer(); printf("    -> %s\n", etat); rien_perdu(1); les_notres(0, 1);

	printf("%s\n", cas = "3e. L'icône du dossier : PPC ici, M68K sur un 68k ; celle de quelqu'un d'autre reste ; UX fixer, ouvert depuis, n'est pas recoché");
	for (k = 0; k < 2; k++) { mac(k ? 8 : 9); retenir(); ouvrir_installeur(); icone_vue = 0; installer(); les_notres(1, 1); if (!icone_vue) faux("pas d'icône", k ? "68k" : "PPC"); etape = AVANT; retirer(); les_notres(0, 1); }
	mac(9); ouvrir_installeur(); installer(); { Lieu o; Node *d, *x, *p; lieu(OUTILS, false, &o); d = byid(1, o.dir); x = child(1, o.dir, pn("Icon\r")); x->f[1][700] ^= 1; etape = AVANT; retirer(); if (!x->used || !(d->flags & 0x0400)) faux("l'icône d'un autre est partie", "");
		x->f[1][700] ^= 1; for (n = 100; n < 125; n++) x->f[1][n] = 9; ouvrir_installeur(); installer(); if (!x->used) faux("relancé : l'icône", "");
		p = child(1, dans(1, blessed[1], nom_ctrl, 0)->id, pn("UX fixer")); p->f[1] = realloc(p->f[1], p->n[1] + 90); p->n[1] += 90; p->cr += 3600; ouvrir_installeur(); for (k = 0; k < tete.nparties; k++) if (coche[k]) faux("recoché", ""); dire("UX fixer ouvert depuis"); p->cr += 7; ouvrir_installeur(); if (!coche[partie('uxfx')]) faux("une autre version doit être cochée", ""); }

	printf("%s\n", cas = "3b. Tout retirer, sur un disque qui ne garde pas les dates de création"); mac(9); retenir(); ouvrir_installeur(); installer(); for (k = 0; k < NODES; k++) avant[k].cr = N[k].cr = 7; etape = AVANT; retirer(); rien_perdu(1); les_notres(0, 1);

	printf("%s\n", cas = "3d. Les guides d'avant, sous leur nom français : rangés avec les anciennes versions, les autres restent"); nu = 1; mac(9); ouvrir_installeur(); installer();
	{ Lieu g; Node *a, *b; lieu(GUIDES, false, &g); a = child(1, g.dir, pn("UX fixer - Read Me")); a->used = 0; mettre(1, g.dir, "UX fixer - Lisez-moi.txt", "TEXTttxt", "vieux"); mettre(1, g.dir, "Mes notes - Lisez-moi.txt", "TEXTttxt", "a moi"); a = child(1, dans(1, blessed[1], nom_ctrl, 0)->id, pn("UX fixer")); a->n[1] -= 4; a->cr -= 4 * 86400;	/* une autre version : sa taille et sa date */
		ouvrir_installeur(); installer(); printf("    -> %s\n", etat);
		if (!ici_existe(GUIDES, "UX fixer - Read Me") || ici_existe(GUIDES, "UX fixer - Lisez-moi.txt") || !ici_existe(ANCIENNES, "UX fixer - Lisez-moi.txt") || !ici_existe(GUIDES, "Mes notes - Lisez-moi.txt") || !ici_existe(GUIDES, "Plume - Lisez-moi.txt") || !ici_existe(GUIDES, "Plume - Read Me.txt")) faux("guides", ""); } nu = 0;

	printf("%s\n", cas = "3c. Mac OS 9.0.4 du labo : rien à nous, pas de dossier Applications, Kaleidoscope et Power Windows");
	nu = 1; mac(9); retenir(); ouvrir_installeur(); dire("au lancement"); installer(); printf("    -> %s\n", etat); rien_perdu(0); les_notres(1, 1); if (poses() != tete.nfichiers - 2) faux("tout n'est pas posé", "");
	if (!ici_existe(PANNEAUX_OFF, "Power Windows")) faux("Power Windows n'est pas désactivé", ""); t = note_lire(); for (k = 0; t && t[k]; k++) putchar(t[k] == '\r' ? '\n' : t[k]); if (t && strstr(t, "\t-")) faux("une date négative dans la note", "");
	etape = AVANT; retirer(); printf("    -> %s\n", etat); rien_perdu(1); les_notres(0, 1);

	printf("%s\n", cas = "4. Mac OS 8.1 français du labo, 68k, Basilisk II : ni 'apps' ni dossier Applications, « Kaléidoscope » sans aucun thème");
	mac(8); retenir(); ouvrir_installeur(); dire("au lancement"); installer(); printf("    -> %s\n", etat); rien_perdu(1); les_notres(1, 1); if (poses() != 6) faux("le nettoyeur, GaiaBench_68k, Alex grey et leurs guides, eux seuls", ""); if (etape != FAIT) faux("rien à redémarrer", "");
	if (!ici_existe(APPLIS, "Classic Mac Tools") || !ici_existe(THEMES, "Alex grey") || !ici_existe(PANNEAUX, "Power Windows")) faux("pas à sa place", ""); arbre(1, 2, 0);
	etape = AVANT; retirer(); printf("    -> %s\n", etat); rien_perdu(1); les_notres(0, 1);
	printf("%s\n", cas = "5. Le même, avec un thème dans un dossier au nom français"); themes_fr = 1; mac(8); retenir(); ouvrir_installeur(); dire("au lancement"); installer(); printf("    -> %s\n", etat); rien_perdu(1); les_notres(1, 1);
	{ Node *d = child(1, blessed[1], pn("Th\217mes Kal\216idoscope")); if (!d || !child(1, d->id, pn("Alex grey")) || child(1, blessed[1], pn("Kaleidoscope Schemes"))) faux("Alex grey n'est pas avec les autres thèmes", ""); }
	etape = AVANT; retirer(); rien_perdu(1); les_notres(0, 1); themes_fr = 0;
	printf("%s\n", cas = "5b. Un 8.1 qui a un dossier Applications, sans connaître 'apps'"); nu = 0; mac(8); retenir(); ouvrir_installeur(); installer(); printf("    -> %s\n", etat); if (poses() != 4) faux("rien n'est posé", ""); rien_perdu(1);
	{ Node *d = child(1, 2, pn("Applications")); if (!d || !child(1, d->id, pn("Classic Mac Tools"))) faux("pas dans le dossier Applications qui était là", ""); } etape = AVANT; retirer(); rien_perdu(1); les_notres(0, 1);

	printf("%s\n", cas = "6. Classic, Tiger sur un autre disque"); mac(0); retenir(); ouvrir_installeur(); dire("au lancement"); installer(); printf("    -> %s\n", etat); rien_perdu(0); les_notres(1, 1);
	if (poses() != tete.nfichiers - 2) faux("tout n'est pas posé", ""); arbre(2, 2, 0); etape = AVANT; retirer(); printf("    -> %s\n", etat); rien_perdu(1); les_notres(0, 1);

	printf("%s\n", cas = "6b. Classic, un compte ordinaire : Applications de Tiger refuse (labo de PP)"); mac(0); retenir(); ouvrir_installeur();
	no_write_vol = 2; no_write_dir = child(2, 2, pn("Applications"))->id; installer(); regarder(etape != AVANT); dire("après Install"); printf("    -> %s\n", etat); rien_perdu(0); les_notres(1, 1);
	if (!strstr(etat, "administrator") || !strstr(etat, "beside this installer") || poses() != tete.nfichiers - 4) faux("le refus, sa raison, quoi faire", "");
	for (k = 0; k < tete.nparties; k++) if (coche[k] != (parties[k].code == 'clpr')) faux("seul Classic propre doit rester coché", "");
	no_write_dir = 0; etape = AVANT; retirer(); rien_perdu(1); les_notres(0, 1);

	printf("%s\n", cas = "7. Disque plein"); mac(9); libres = 100; retenir(); ouvrir_installeur(); installer(); printf("    -> %s\n", etat); rien_perdu(1); if (poses()) faux("quelque chose est posé", "");

	libre(); octets = (unsigned char *)lire(argv[3], &combien); clair = (unsigned char *)lire(argv[4], &long_clair);		/* un paquet plus petit : mêmes fichiers, coupés à 40 000 octets */
	printf("%s\n", cas = "8. Un outil abîmé dans son dossier"); mac(0); { Node *d = child(1, paquet_ici->parent, pn("Plume d27")), *x = child(1, d->id, pn("Plume d27")); victime = &x->f[1][5000]; *victime ^= 1; } retenir(); ouvrir_installeur(); installer(); printf("    -> %s\n", etat); if (!strstr(etat, "is not whole")) faux("la raison n'est pas dite", ""); les_notres(1, 1); etape = AVANT; retirer(); rien_perdu(1); *victime ^= 1;
	printf("%s\n", cas = "8b. Un dossier manque, puis un fichier dans son dossier, puis l'installeur est seul"); sans_dossier = "Plume d27"; mac(9); retenir(); ouvrir_installeur(); dire("sans le dossier de Plume");
	if (!refus[partie('plum')] || !strstr(refus[partie('plum')], "beside this installer") || refus[partie('plwb')]) faux("la raison du gris", ""); installer(); printf("    -> %s\n", etat); if (etape != REDEMARRER || !ici_existe(OUTILS, "PlumeWeb b6")) faux("les autres ne sont pas posés", "");
	rien_perdu(0); les_notres(1, 1); etape = AVANT; retirer(); rien_perdu(1); les_notres(0, 1); sans_dossier = "";
	sans_fichier = "PlumeWeb b6"; mac(9); retenir(); ouvrir_installeur(); installer(); printf("    -> %s\n", etat); if (!strstr(etat, "is not whole") || !strstr(etat, "PlumeWeb b6 is not installed")) faux("la raison n'est pas dite", "");
	rien_perdu(0); les_notres(1, 1); ouvrir_installeur(); retirer(); rien_perdu(1); les_notres(0, 1); sans_fichier = "";
	seul = 1; mac(9); retenir(); ouvrir_installeur(); dire("seul"); for (k = 0; k < tete.nparties; k++) if (!refus[k] || coche[k]) faux("proposé alors qu'il n'est pas là", ""); seul = 0;


	printf("%s\n", cas = "8c. Sans personne : « Installer orders » ; le compte rendu à côté de lui, et la suite demandée ; un disque verrouillé ; sans ordre, rien");
	{ static ControlRecord rec[PARTIES + 3], *pr[PARTIES + 3]; static const char *const o[] = { "install\rshut down", "Remove, then Quit", "install\rrestart", "install", "hello" }; static const OSType suite[] = { 'shut', 0, 'rest', 0, 0 }; Node *x, *r;
	for (k = 0; k < PARTIES + 3; k++) { pr[k] = &rec[k]; if (k < PARTIES) cases[k] = &pr[k]; else bouton[k - PARTIES] = &pr[k]; } fen = calloc(1, sizeof *fen);
	nu = 0; mac(9); retenir();
	for (k = 0; k < 5; k++) { const char *nom[] = { "Installer-report.txt", "Installer-report 2.txt", "Installer-report 3.txt", "Installer-report.txt" }; long ou_ = paquet_ici->parent;
		if (k == 3) { mac(9); retenir(); dans(1, 2, "debug", 1); } x = child(1, ou_, pn("Installer orders")); if (x) x->used = 0; x = put_node(1, ou_, "Installer orders", 0); x->f[0] = (unsigned char *)strdup(o[k]); x->n[0] = strlen(o[k]);
		ouvrir_installeur(); fini = tout_seul = rate = false; suivant = 0; etat[0] = 0; if (k == 3) no_write_vol = 1, no_write_dir = ou_; sans_personne(); no_write_vol = no_write_dir = 0;
		if (k == 4) { if (fini || tout_seul || etat[0]) faux("il a travaillé sans ordre", ""); continue; }
		printf("    %d. %s\n", k, etat); r = k == 3 ? child(1, dans(1, 2, "debug", 0)->id, pn(nom[k])) : child(1, ou_, pn(nom[k]));
		if (!fini || suivant != suite[k] || !r || !r->n[0]) { faux("ordre mal suivi :", o[k]); continue; } r->f[0] = realloc(r->f[0], r->n[0] + 1); r->f[0][r->n[0]] = 0;
		if ((k != 3 && !strstr((char *)r->f[0], "result = done")) || strstr((char *)r->f[0], "failed")) faux("le compte rendu ne le dit pas", o[k]); if (k != 1 && poses() != tete.nfichiers - 2) faux("tout n'est pas posé", o[k]); if (k == 1 && (poses() || note_faite)) faux("pas retiré", "");		/* (le vieux d10 est revenu à sa place) */ }
	sans_fichier = "PlumeWeb b6"; mac(9); x = put_node(1, paquet_ici->parent, "Installer orders", 0); x->f[0] = (unsigned char *)strdup("install"); x->n[0] = 7; ouvrir_installeur(); fini = tout_seul = rate = false; sans_personne(); sans_fichier = "";
	r = child(1, paquet_ici->parent, pn("Installer-report.txt")); if (!r) faux("pas de compte rendu", ""); else { r->f[0] = realloc(r->f[0], r->n[0] + 1); r->f[0][r->n[0]] = 0; if (!strstr((char *)r->f[0], "result = failed") || !strstr((char *)r->f[0], "PlumeWeb b6 is not installed")) faux("l'échec n'est pas dit", ""); } }

	for (k = 18; k >= 0; k -= 9) {
		nu = k == 18; if (nu) k = 9;				/* d'abord le 9.0.4 du labo, où tous les dossiers sont à créer */
		cas = nu ? "9a. Mac OS 9 du labo, un geste du disque refusé" : k ? "9. Mac OS 9, un geste du disque refusé" : "10. Classic, un geste du disque refusé";
		printf("%s\n", cas);
		for (n = 1; ; n++) { static char s[80]; sprintf(s, "%d. geste %d refusé", k ? 9 : 10, n); cas = s;
			mac(k); retenir(); ouvrir_installeur(); fault = n; installer(); if (fault) break;
			rien_perdu(0); les_notres(1, 0);
			if (k && !nu && (!un(PANNEAUX, 'cdev', 'UXfx') || !un(OUTILS, 'APPL', 'Plum') || !ici_existe(THEMES, "Alex grey"))) faux("ni l'ancien ni le nouveau à sa place", "");
			if (!k && !ici_existe(TIGER, "Classic propre.term")) faux("ni l'ancien ni le nouveau chez Tiger", "");
			ouvrir_installeur(); if (note_faite) retirer(); rien_perdu(1); les_notres(0, 1); }
		fault = 0; printf("    %d gestes, chacun refusé une fois à l'installation\n", n - 1);
		for (n = 1; ; n++) { static char s[80]; sprintf(s, "%d. retirer, geste %d refusé", k ? 9 : 10, n); cas = s;
			mac(k); retenir(); ouvrir_installeur(); installer(); etape = AVANT; fault = n; retirer(); if (fault) break;
			rien_perdu(0); ouvrir_installeur(); if (note_faite) retirer(); rien_perdu(1); les_notres(0, 1); }
		fault = 0; printf("    %d gestes, chacun refusé une fois au retrait\n", n - 1);
		if (nu) k = 18;
	}
	printf("%d fautes\n", fautes);
	return fautes != 0;
}
