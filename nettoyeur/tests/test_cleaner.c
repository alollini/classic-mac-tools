/*
 *  test_cleaner.c - the cleaner itself, whole, on a make-believe disk in memory
 *
 *  Its look, Set Aside, Repair and Put Back are run on System Folders made here:
 *  names, types, creators and versions as Apple System Profiler lists them on a
 *  healthy 9.2.2 (public reports; ports/tiger/classic-propre.command in
 *  Ptolemy-Ports has the same versions), contents of our own. Built for the 68k,
 *  as on the Mac (its order of bytes, long of 32 bits), and run by QEMU:
 *    apt install gcc-m68k-linux-gnu libc6-dev-m68k-cross qemu-user
 *    m68k-linux-gnu-gcc -static -std=gnu11 -O1 -w -Inettoyeur/tests/fake -Inettoyeur nettoyeur/tests/test_cleaner.c \
 *      -o /tmp/test_cleaner -Wl,--unresolved-symbols=ignore-all && qemu-m68k /tmp/test_cleaner
 *  The last line counts the faults; none: exit status 0.
 *  ShapeShiftShaver (C) 2026 Alexandre Lollini (alollini), GPL 2 or later
 */
#define main cleaner_main
#include "cleaner.c"
#undef main
#include "disk.h"
/* A file: a version, a library, texts (a 'STR#', which a bad copy loses) */
static unsigned char B[70000]; static long bn; static void w1(int v) { B[bn++] = v; } static void w2(int v) { w1(v >> 8); w1(v); } static void w4(unsigned long v) { w2(v >> 16); w2(v); } static void ws(const char *s) { while (*s) w1(*s++); }
static void fill(Node *x, const char *lib, int vers, int texts) {
	long at[3], dl, m; int k, n = 1 + !!lib + !!texts; unsigned char *q;
	if (lib) { bn = 0; ws("Joy!peffpwpc"); w4(1); while (bn < 32) w1(0); w2(1); while (bn < 40) w1(0); w4(-1); w4(0); w4(16); w4(16); w4(16); w4(68); w4(0); while (bn < 84) w1(0x60);
		x->f[0] = malloc(bn); memcpy(x->f[0], B, x->n[0] = bn); }
	bn = 256; at[0] = bn - 256; w4(14); w2(vers); w1(0x80); w1(0); w2(0); w1(3); ws("x.y"); w1(3); ws("x.y"); q = B + 256; q[0] = 0; q[3] = bn - 256 - 4;
	if (lib) { long a = bn, L = strlen(lib), ms = (43 + L + 3) & ~3; at[1] = bn - 256; w4(32 + ms); memset(B + bn, 0, 32 + ms); B[bn + 31] = 1; q = B + bn + 32; memcpy(q, "pwpc", 4); q[23] = 1; q[40] = ms >> 8; q[41] = ms; q[42] = L; memcpy(q + 43, lib, L); bn += 32 + ms; (void)a; }
	if (texts) { at[1 + !!lib] = bn - 256; w4(texts); for (k = 0; k < texts; k++) w1('t'); }
	dl = bn - 256; m = bn; for (k = 0; k < 24; k++) w1(0); w2(28); w2(28 + 2 + 8 * n + 12 * n); w2(n - 1);
	for (k = 0; k < n; k++) { ws(k == 0 ? "vers" : k == 1 && lib ? "cfrg" : "STR#"); w2(0); w2(2 + 8 * n + 12 * k); }
	for (k = 0; k < n; k++) { w2(k == 0 ? 1 : k == 1 && lib ? 0 : 128); w2(0xffff); w4(at[k]); w4(0); }
	{ long ml = bn - m, e = bn; bn = 0; w4(256); w4(m); w4(dl); w4(ml); bn = 16; while (bn < 256) w1(0); bn = e; }
	x->f[1] = malloc(bn); memcpy(x->f[1], B, x->n[1] = bn); }
typedef struct { const char *name, *tc, *lib; int vers, panel; } Real;
static Node *add_file(int vol, OSType folder, const Real *r, int texts) { Node *x = put_node(vol, sf(vol, folder), r->name, 0); memcpy(&x->type, r->tc, 4); memcpy(&x->creator, r->tc + 4, 4); fill(x, r->lib, r->vers, texts); return x; }
static const Real nine22[] = {
	{ "CarbonLib", "INITcbon", "CarbonLib", 0x0161 }, { "Open Transport", "otslotan", "OTClientLib", 0x0283 }, { "OpenGLLibrary", "shlbopgl", "OpenGLLibrary", 0x0125 },
	{ "OpenGLEngine", "shlbgli1", "OpenGLEngine", 0x0124 }, { "OpenGLMemory", "shlbglm1", "OpenGLMemory", 0x0124 }, { "OpenGLRenderer", "shlbgld1", "OpenGLRenderer", 0x0124 },
	{ "OpenGLUtility", "shlbglu1", "OpenGLUtility", 0x0124 }, { "OpenGLRendererATI", "shlbgld1", "OpenGLRendererATI", 0x0134 }, { "QuickDraw\252 3D RAVE", "shlbQD3D", "QuickDraw\252 3D Accelerator", 0x0181 },
	{ "Classic RAVE", "shlbrvgl", "ClassicRAVE", 0x0181 }, { "DrawSprocketLib", "shlbcfrg", "DrawSprocketLib", 0x0178 }, { "InputSprocket Extension", "shlbinsp", "InputSprocketLib", 0x0173 },
	{ "SoundSprocketLib", "shlbcfrg", "SoundSprocketLib", 0x0171 }, { "LaserWriter 8", "PRERvgrd", "PrGeneralLib", 0x0873 }, { "PrintingLib", "shlbvgrd", "PSUtilsLib", 0x0873 },
	{ "Sound Manager", "INITsad ", "SoundLib", 0x0371 }, { "HID Library", "shlbusbm", "HIDLib", 0x0159 }, { "Apple Enet", "ndrvcfrg", 0, 0x0245 }, { "ATI Radeon 3D Accelerator", "shlbtnsl", "ATIx", 0x0635 },
	{ "Printer Share", "INITpbc2", 0, 0x0113 }, { "Startup Disk", "APPCsdsk", 0, 0x0921, 1 }, { "Energy Saver", "APPCwnkl", 0, 0x0305, 1 }, { "General Controls", "cdevgctl", 0, 0x0803, 1 }, { 0 } };
static void system_folder(int vol, const Real *all, const char *without, int gl_same) { Node *s = put_node(vol, 2, "System Folder", 1), *z; const Real *r; blessed[vol] = s->id;
	z = put_node(vol, s->id, "System", 0); z->type = 'zsys'; z->creator = 'MACS'; z->f[0] = calloc(1, 5000); z->n[0] = 5000;
	for (r = all; r->name; r++) { Real x = *r; if (without && strstr(without, r->name)) continue; if (gl_same && !strncmp(r->name, "OpenGL", 6)) x.vers = gl_same; add_file(vol, r->panel ? 'ctrl' : 'extn', &x, 300); } }
static void reset(void) { locked_vol = locked_tries = 0; vol_name[2] = 0; memset(N, 0, sizeof N); memset(O, 0, sizeof O); memset(blessed, 0, sizeof blessed); next_id = 100; nitems = nbefore = 0; where[0] = status[0] = 0; here = 0; memset(folders, 0, sizeof folders); qd.screenBits.bounds.bottom = 768; }
static void begin(void) { short f, i; machine(); for (i = 0; i < 2; i++) for (f = 0; f < 2; f++) FindFolder(0, folder_types[i][f], false, &folders[i][f].vol, &folders[i][f].dir); look(); }
static void list(const char *t, int kinds) { short i; static const char *const k[] = { "missing ", "damaged ", "differs ", "needless", "aside   " }; printf("  %s\n", t); for (i = 0; i < nitems; i++) if (kinds >> items[i].kind & 1) printf("    %s %s%-26.*s %s\n", k[items[i].kind], items[i].ticked > 0 ? "x " : "  ", items[i].name[0], items[i].name + 1, items[i].why); if (!count(MISSING) && !count(DAMAGED)) printf("    nothing missing, nothing damaged\n"); if (*status) printf("    -> %s\n", status); }
static const char *state(const char *name) { static char b[80]; Node *x = child(1, sf(1, 'extn'), pn(name)); if (!x) return "not there"; sprintf(b, "there, %ld bytes of resources", x->n[1]); return b; }
static void tiger_copy(const char *name, const Real *r) { static const char *const p[] = { "System", "Library", "CoreServices", "Classic Startup.app", "Contents", "Resources", "UniversalForks" }; long d = 2; int i; Node *x; for (i = 0; i < 7; i++) { x = child(1, d, pn(p[i])); if (!x) x = put_node(1, d, p[i], 1); d = x->id; } x = put_node(1, d, name, 0); fill(x, r->lib, r->vers, 0); }
static const Real *real(const char *n) { const Real *r; for (r = nine22; r->name && strcmp(r->name, n); r++) ; return r; }
static void strip(const char *n) { Node *x = child(1, sf(1, 'extn'), pn(n)); fill(x, real(n)->lib, real(n)->vers, 0); }
/* A System Folder made of reference.h itself, for one of its three Mac OS: every piece on the version our labs found good */
static Node *of_reference(int vol, int k, int which, const char *name, int vers) {
	const char *t = reference[k].type_creator; char tc[9] = "zzzzzzzz"; Real r = { name, tc, 0, vers }; int j; Node *x;
	if (t) memcpy(tc, t, strlen(t)); for (j = 0; j < NLIBS; j++) if (!strcmp(name, lib_names[j])) r.lib = lib_names[j];
	if (strstr(name, "RAVE") && !strstr(name, "Classic")) r.lib = lib_names[L_RAVE]; if (!strcmp(name, "InputSprocket Extension")) r.lib = lib_names[L_INPUT];
	if (which) { if (!strcmp(name, "PrintingLib")) r.lib = lib_names[L_PRINT]; if (!strncmp(name, "LaserWriter", 11)) r.lib = lib_names[L_LASER]; if (!strcmp(name, "Open Transport")) r.lib = lib_names[L_OT]; if (!strcmp(name, "Sound Manager")) r.lib = lib_names[L_SNDLIB]; }
	return add_file(vol, reference[k].is & PANEL ? 'ctrl' : 'extn', &r, 300); }
static void healthy_disk(int vol, int which) { int k; Node *z; static const Real none[] = { { 0 } }; system_folder(vol, none, 0, 0);
	for (k = 0; k < REFERENCES; k++) if (reference[k].version[which] && !(which == 0 && reference[k].is & ONLY_PPC)) of_reference(vol, k, which, french_mac && reference[k].nom ? reference[k].nom : reference[k].name, reference[k].version[which]); }
static void mac_of(int which) { reset(); classic_mode = which == 2; sssi = which == 0 ? "Basilisk II r86 ; x" : which == 1 ? "ShapeShiftShaver r86 ; x" : 0; sysv = which == 0 ? 0x0810 : which == 1 ? 0x0904 : 0x0922; sysa = which ? 2 : 1; }
static Item *item(short kind, const char *name) { short i; for (i = 0; i < nitems; i++) if (items[i].kind == kind && eq(items[i].name, pn(name))) return &items[i]; return 0; }
static int version_of(short panel, const char *name) { CInfoPBRec c; Whole w; Str63 n; memcpy(n, pn(name), 64); if (!info(&folders[ON][panel], 0, n, &c) || !judge(&folders[ON][panel], n, &c, &w)) return 0; return w.version; }
static int whole_at(const char *name) { Node *x = child(1, sf(1, 'extn'), pn(name)); return x && x->n[1] > 324; }		/* in its place, the old one or the new */
static void reset_look(void) { short f; make_off_folders(); for (f = 0; f < 2; f++) FindFolder(0, folder_types[OFF][f], false, &folders[OFF][f].vol, &folders[OFF][f].dir); look(); }
int main(void)
{
	static Node was[NODES];
	int bad = 0, i, d = 0, n;
	Node *x;
	char said[200];

	setvbuf(stdout, 0, _IONBF, 0);							/* (what is said before a crash is seen) */
	printf("1. Classic, a healthy 9.2.2: OpenGLLibrary 1.2.5, its other pieces 1.2.4\n");
	reset(); classic_mode = 1; system_folder(1, nine22, 0, 0);
	begin(); list("at the start", 3); bad += count(DAMAGED) + count(MISSING);

	printf("2. Classic, OpenGLMemory and OpenGLUtility missing, a healthy 9.2.2 on a CD\n");
	reset(); system_folder(1, nine22, "OpenGLMemory OpenGLUtility", 0); system_folder(2, nine22, 0, 0);
	begin(); repair(); look(); list("after Repair", 3); bad += count(DAMAGED) + count(MISSING);

	printf("3. Classic, PrintingLib without its texts: Set Aside, then Repair, a healthy 9.2.2 on a CD\n");
	reset(); system_folder(1, nine22, 0, 0x0124); system_folder(2, nine22, 0, 0x0124);
	strip("PrintingLib"); tiger_copy("PrintingLib", real("PrintingLib"));
	begin(); list("at the start", 3); set_aside(); look(); repair(); strcpy(said, status); look(); strcpy(status, said);
	list("after both", 3); printf("    PrintingLib: %s\n", state("PrintingLib")); bad += count(DAMAGED) + count(MISSING);

	printf("4. ShapeShiftShaver, 9.0.4, OpenGL 1.2.1 everywhere\n");
	reset(); classic_mode = 0; sssi = "ShapeShiftShaver r86 ; x"; sysv = 0x0904; system_folder(1, nine22, 0, 0x0121);
	begin(); list("at the start", 11); bad += count(DAMAGED) + count(MISSING);

	printf("5. The same, OpenGLRenderer 1.1.2 among them: it must be told\n");
	reset(); system_folder(1, nine22, 0, 0x0121); x = child(1, sf(1, 'extn'), pn("OpenGLRenderer")); fill(x, "OpenGLRenderer", 0x0112, 300);
	begin(); list("at the start", 3); bad += count(DAMAGED) != 1;

	printf("6. Set Aside, then Put Back: the folder as it was\n");
	reset(); system_folder(1, nine22, 0, 0x0121); begin(); memcpy(was, N, sizeof(N)); set_aside(); look(); put_back(); look();
	for (i = 0; i < NODES; i++)
		d += was[i].used && (!N[i].used || N[i].parent != was[i].parent || memcmp(N[i].name, was[i].name, 64));
	printf("    differences: %d\n", d); bad += d;

	printf("7. Classic, LaserWriter 8 and PrintingLib missing, no CD: Tiger is asked\n");
	reset(); classic_mode = 1; sssi = 0; sysv = 0x0922; system_folder(1, nine22, "LaserWriter 8 PrintingLib", 0);
	begin(); repair(); strcpy(said, status); look(); strcpy(status, said); list("after Repair", 3);
	bad += count(MISSING) != 2 || to_repair() || !(coming >> L_LASER & 1) || !(coming >> L_PRINT & 1);
	x = child(1, sf(1, 'extn'), pn("LaserWriter 8"));
	bad += !x || x->type != 'PRER' || x->creator != 'vgrd' || x->n[1] != 324 || x->n[0];
	if (x) { FILE *f = fopen("/tmp/tiger.rsrc", "wb"); fwrite(x->f[1], 1, x->n[1], f); fclose(f); }
	repair(); look(); bad += count(MISSING) != 2 || strstr(status, "viendr") != 0;		/* once is enough */

	printf("8. Classic, PrintingLib without its texts, no CD: aside, and Tiger is asked\n");
	reset(); system_folder(1, nine22, 0, 0x0124); strip("PrintingLib"); tiger_copy("PrintingLib", real("PrintingLib"));
	begin(); repair(); strcpy(said, status); look(); strcpy(status, said); list("after Repair", 3);
	bad += count(DAMAGED) || !(coming >> L_PRINT & 1) || !child(1, sf(1, 'extD'), pn("PrintingLib damaged"));

	printf("9. ShapeShiftShaver, DrawSprocket 1.1 and RAVE 1.5 by an old game, a healthy one on a CD\n");
	reset(); classic_mode = 0; sssi = "ShapeShiftShaver r86 ; x"; sysv = 0x0904; system_folder(1, nine22, 0, 0x0121); system_folder(2, nine22, 0, 0x0121);
	fill(child(1, sf(1, 'extn'), pn("DrawSprocketLib")), "DrawSprocketLib", 0x0110, 300);
	fill(child(1, sf(1, 'extn'), pn("QuickDraw\252 3D RAVE")), "QuickDraw\252 3D Accelerator", 0x0150, 300);
	begin(); list("at the start", 3); bad += count(DAMAGED) != 2;
	repair(); look(); list("after Repair", 3); bad += count(DAMAGED) + count(MISSING);

	printf("10. Basilisk II, Mac OS 8.1: AppleShare turned off, LaserWriter 8 there\n");
	{ static const Real eight[] = { { "LaserWriter 8", "PRERvgrd", 0, 0x0851 }, { "AppleShare", "RDEVafpt", 0, 0x0374 }, { "PrintingLib", "shlbvgrd", 0, 0x0851 },
		{ "QuickTime\252", "INIT\214nd6", 0, 0x0250 }, { "CFM-68K Runtime Enabler", "INITcfm8", 0, 0x0400 }, { "General Controls", "cdevgctl", 0, 0x0754, 1 }, { 0 } };
	reset(); sssi = "Basilisk II r86 ; x"; sysv = 0x0810; sysa = 1; system_folder(1, eight, 0, 0);
	begin(); list("at the start", 3); bad += count(DAMAGED) + count(MISSING);
	x = child(1, sf(1, 'extn'), pn("AppleShare")); x->parent = sf(1, 'extD');
	reset_look(); list("AppleShare off", 3); bad += count(MISSING) != 1;
	repair(); look(); list("after Repair", 3); bad += count(MISSING) || !child(1, sf(1, 'extn'), pn("AppleShare"));
	x = child(1, sf(1, 'extn'), pn("CFM-68K Runtime Enabler")); x->used = 0; x = child(1, sf(1, 'extn'), pn("QuickTime\252")); x->used = 0;
	reset_look(); list("QuickTime and the CFM-68K enabler gone", 3); bad += count(MISSING) != 2;
	/* 8.1 writes in a resource fork's reserved bytes: a copy from another disk must hold all the same */
	system_folder(2, eight, 0, 0); mac81 = 1; begin(); repair(); printf("    -> %s\n", status); look(); mac81 = 0;
	bad += count(MISSING) || !(x = child(1, sf(1, 'extn'), pn("QuickTime\252"))) || memcmp(x->f[1] + 49, "QuickTime", 9);
	if (x) x->used = 0; if ((x = child(1, sf(1, 'extn'), pn("CFM-68K Runtime Enabler")))) x->used = 0; blessed[2] = 0;
	sysa = 2; begin(); bad += count(MISSING) != 1; sysa = 1; }		/* a PowerPC with Mac OS 8: the enabler is not asked for */
	printf("11. Classic: a file in use says it moves and stays; it is told, in Classic's words\n");
	reset(); classic_mode = 1; sssi = 0; sysv = 0x0922; sysa = 2; system_folder(1, nine22, 0, 0x0124);
	begin(); n = ticked(); stuck = "Apple Enet"; set_aside(); printf("    -> %s\n", status); stuck = 0;
	bad += !strstr(status, "1 stayed where it was (in use") || !strstr(status, "System Preferences, Classic, Restart") || strstr(status, "Special") || !child(1, sf(1, 'extn'), pn("Apple Enet"));
	look(); bad += count(ASIDE) != n - 1;
	printf("12. The reference (reference.h): a healthy 8.1, 9.0.4 and Classic 9.2.2 do not differ; 9.1 has no reference\n");
	for (french = 0; french < 2; french++) for (i = 0; i < 3; i++) for (region = 0; region < 2; region++) { mac_of(i); machine(); healthy_disk(1, i); begin(); if (count(DIFFERS) || count(MISSING) || count(DAMAGED)) list("not healthy?", 7), bad++; }
	french = region = 0; mac_of(2); sysv = 0x0910; healthy_disk(1, 2); child(1, sf(1, 'extn'), pn("CarbonLib"))->n[1] = 0; begin(); bad += count(DIFFERS) != 0;

	printf("13. Alex's Classic: DrawSprocketLib 1.7.7, Sound 8.5.6; NetSprocketLib and Color Picker gone; a newer CarbonLib. Another disk has them\n");
	mac_of(2); healthy_disk(1, 2); healthy_disk(2, 2);
	fill(child(1, sf(1, 'extn'), pn("DrawSprocketLib")), "DrawSprocketLib", 0x0177, 300); fill(child(1, sf(1, 'ctrl'), pn("Sound")), 0, 0x0856, 300);
	fill(child(1, sf(1, 'extn'), pn("CarbonLib")), "CarbonLib", 0x0170, 300); child(1, sf(1, 'extn'), pn("NetSprocketLib"))->used = 0; child(1, sf(1, 'extn'), pn("Color Picker"))->used = 0;
	begin(); { char *t = report(true); char *p = strstr(t, "Not as on"); if (p) printf("%.*s\n", (int)(strstr(p, "\r\r") - p), p); bad += !p || !strstr(t, "DrawSprocketLib: 1.7.7 here, the reference is 1.7.8") || !strstr(t, "Color Picker: not there; the reference is 2.1.1") || !strstr(t, "Reference: the healthy"); }
	bad += count(DIFFERS) != 4 || count(MISSING) || count(DAMAGED) || !item(DIFFERS, "DrawSprocketLib") || item(DIFFERS, "DrawSprocketLib")->ticked != 1 || item(DIFFERS, "Color Picker")->ticked != 0 || to_repair() != 2;
	n = ticked(); set_aside(); look(); bad += count(DIFFERS) != 4 || count(ASIDE) != n; put_back(); look();		/* Set Aside leaves them alone */
	if (item(DIFFERS, "Color Picker")) item(DIFFERS, "Color Picker")->ticked = 1;
	repair(); printf("    -> %s\n", status); look();
	bad += count(DIFFERS) != 1 || !item(DIFFERS, "NetSprocketLib") || version_of(0, "DrawSprocketLib") != 0x0178 || version_of(1, "Sound") != 0x0858 || version_of(0, "Color Picker") != 0x0211 || version_of(0, "CarbonLib") != 0x0170 || !child(1, sf(1, 'extD'), pn("DrawSprocketLib old"));

	printf("14. No other disk, or one no better: nothing changes, and it says what to do\n");
	for (i = 0; i < 2; i++) { mac_of(2); healthy_disk(1, 2); fill(child(1, sf(1, 'extn'), pn("DrawSprocketLib")), "DrawSprocketLib", 0x0177, 300);
		if (i) { healthy_disk(2, 2); fill(child(2, sf(2, 'extn'), pn("DrawSprocketLib")), "DrawSprocketLib", 0x0176, 300); }
		begin(); memcpy(was, N, sizeof(N)); repair(); bad += memcmp(was, N, sizeof(N)) != 0 || !strstr(status, "healthy Mac OS 9.2.2"); }

	printf("15. 9.0.4, OpenGL 1.1.2 in place of 1.1.3: its five pieces together, or none\n");
	for (i = 0; i < 2; i++) { mac_of(1); healthy_disk(1, 1); healthy_disk(2, 1); for (n = 0; n < 5; n++) fill(child(1, sf(1, 'extn'), pn(lib_names[n])), lib_names[n], 0x0112, 300);
		if (i) child(2, sf(2, 'extn'), pn("OpenGLMemory"))->used = 0;
		begin(); bad += count(DIFFERS) != 5; repair(); look(); printf("    %s: %d still differ\n", i ? "one is not on the other disk" : "all there", count(DIFFERS)); bad += count(DIFFERS) != (i ? 5 : 0) || count(DAMAGED); }

	printf("16. Each change to the disk refused once while DrawSprocketLib and Sound are replaced: none is ever lost\n");
	for (n = 1; ; n++) { mac_of(2); healthy_disk(1, 2); healthy_disk(2, 2); fill(child(1, sf(1, 'extn'), pn("DrawSprocketLib")), "DrawSprocketLib", 0x0177, 300); fill(child(1, sf(1, 'extn'), pn("NetSprocketLib")), 0, 0x0170, 300);
		begin(); fault = n; repair(); if (fault) break; if (!whole_at("DrawSprocketLib") || !whole_at("NetSprocketLib")) bad++, printf("    lost at %d\n", n); }
	fault = 0; printf("    %d changes, each refused once\n", n - 1);

	printf("17. No other disk, but a System Folder opened from a .sit: at the top of a disk, or one folder down; never one of another Mac OS\n");
	for (i = 0; i < 6; i++) {								/* 0-2: on the startup disk; 3-5: on another. 0, 3: at the top; 1, 4: one down; 2, 5: another Mac OS */
		const int vol = i < 3 ? 1 : 2, wrong = i % 3 == 2; long mine; Node *up = 0, *s;
		mac_of(2); healthy_disk(1, 2); mine = blessed[1]; if (vol == 2) { Node *x = put_node(2, 2, "Documents", 1); (void)x; }
		fill(child(1, sf(1, 'extn'), pn("DrawSprocketLib")), "DrawSprocketLib", 0x0177, 300); child(1, sf(1, 'extn'), pn("Color Picker"))->used = 0;
		if (i % 3) up = put_node(vol, 2, "MacOS_9.2.2", 1);
		if (vol == 1) byid(1, mine)->parent = 3;			/* (two of the same name at the top: the first one steps aside while the second is made) */
		healthy_disk(vol, 2); s = byid(vol, blessed[vol]); if (up) s->parent = up->id; if (wrong) { child(vol, s->id, pn("System"))->n[0] = 4990; }
		if (vol == 1) { memcpy(s->name, "\017Dossier Systeme", 16); byid(1, mine)->parent = 2; blessed[1] = mine; } else blessed[2] = 1;		/* 1: a disk that starts nothing */
		begin(); if (item(DIFFERS, "Color Picker")) item(DIFFERS, "Color Picker")->ticked = 1;
		repair(); look(); printf("    %d: %s | DrawSprocketLib %x, Color Picker %x\n", i, status, version_of(0, "DrawSprocketLib"), version_of(0, "Color Picker"));
		bad += wrong ? version_of(0, "DrawSprocketLib") != 0x0177 || version_of(0, "Color Picker") : version_of(0, "DrawSprocketLib") != 0x0178 || version_of(0, "Color Picker") != 0x0211 || count(DIFFERS) != 0;
		{ Node *x = child(vol, s->id, pn("Extensions")); bad += !child(vol, x->id, pn("DrawSprocketLib")) || !child(vol, x->id, pn("Color Picker")); }	/* copied, not moved: nothing left the opened folder */
	}

	printf("18. The language: English on a French Mac too; French once chosen, and remembered\n");
	mac_of(0); region = 1; machine(); healthy_disk(1, 0); spoken(false); machine(); bad += french || !french_mac || !strstr(where, " in ");
	french = 1; spoken(true); french = 0; spoken(false); machine(); bad += !french || !strstr(where, " dans "); french = 0; spoken(true); french = 1; spoken(false); bad += french;
	printf("19. The reference disk, locked: before a copy turned off here; a piece of the same version whose code is another is told; nothing is written on it\n");
	region = french = 0; machine();
	for (i = 0; i < 3; i++) { static const char *const names[] = { "Reference-8.1", "Reference-9.0.4", "Reference-Tiger" }; const char *what = i ? "SOMobjects\252 for Mac OS" : "Text Encoding Converter"; const int f0 = 0; Node *z;
		mac_of(i); healthy_disk(1, i); healthy_disk(2, i); vol_name[2] = names[i]; locked_vol = 2;
		begin(); if (!ref_vol || strcmp(ref_disk, names[i]) || count(DIFFERS) + count(DAMAGED) + count(MISSING)) bad++, printf("    %d: not the same?\n", i), list("", 7);
		for (n = 1; n < 3; n++) { z = child(n, sf(n, 'extn'), pn(what)); z->f[0] = calloc(1, 50000); z->n[0] = 50000; memset(z->f[0], 7, 50000); }
		child(1, sf(1, 'extn'), pn(what))->f[0][40000] = 8; child(1, sf(1, 'extn'), pn(what))->md++;		/* one byte, in its second half */
		begin(); { char *t = report(false); bad += count(DIFFERS) != 1 || !item(DIFFERS, what) || item(DIFFERS, what)->ticked != 1 || !strstr(t, "but its code is not the one on Reference-") || !strstr(t, "Compared with the disk Reference-"); if (!i) printf("    %s\n", strstr(t, what)); }
		memcpy(was, N, sizeof(N)); repair(); printf("    %s: %s\n", names[i], status); look();
		z = child(1, sf(1, 'extn'), pn(what)); bad += count(DIFFERS) != 0 || !z || z->f[0][40000] != 7 || locked_tries || !child(1, sf(1, 'extD'), pn(i ? "SOMobjects\252 for Mac OS old" : "Text Encoding Converter old"));
		for (n = 0; n < NODES; n++) if (was[n].used && was[n].vol == 2 && memcmp(&was[n], &N[n], sizeof(Node))) bad++, printf("    changed on the locked disk\n"); }
	mac_of(2); healthy_disk(1, 2); healthy_disk(2, 2); vol_name[2] = "Reference-Tiger"; child(2, blessed[2], pn("System"))->n[0]--; begin(); bad += ref_vol != 0;	/* another Mac OS: no reference */

	printf("20. A remain of nVIR in Sound: told damaged, and replaced; in what is not needed: set aside like the rest\n");
	mac_of(2); healthy_disk(1, 2); healthy_disk(2, 2); vol_name[2] = "Reference-Tiger"; locked_vol = 2;
	{ Real rs = { "Startup Disk", "APPCsd2k", 0, 0x0926 }; Node *z[2]; z[0] = child(1, sf(1, 'ctrl'), pn("Sound")); z[1] = child(1, sf(1, 'ctrl'), pn("Startup Disk")); if (!z[1]) z[1] = add_file(1, 'ctrl', &rs, 300);
	for (n = 0; n < 2; n++) for (i = 0; i + 4 < z[n]->n[1]; i++) if (!memcmp(z[n]->f[1] + i, "STR#", 4)) memcpy(z[n]->f[1] + i, "nVIR", 4); }
	begin(); { char *t = report(false); bad += count(DAMAGED) != 1 || !item(DAMAGED, "Sound") || !item(NEEDLESS, "Startup Disk") || !strstr(t, "Sound: carries a remain of an old virus (nVIR)"); }
	repair(); printf("    -> %s\n", status); look(); list("after Repair", 3); bad += count(DAMAGED) || locked_tries || !child(1, sf(1, 'ctrD'), pn("Sound damaged"));
	printf("%d faults\n", bad);
	return bad != 0;
}
