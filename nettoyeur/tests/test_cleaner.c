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
typedef struct { int used, dir, vol; long id, parent; Str63 name; OSType type, creator; unsigned short flags; unsigned char *f[2]; long n[2]; unsigned long cr, md; } Node;
enum { NODES = 900 };
static Node N[NODES]; static long next_id = 100; static int classic_mode, region; static const char *sssi; static long sysv = 0x0922, sysa = 2;
static struct { Node *n; int fork; long at; } O[40];
QDG qd;
static long blessed[3];
static unsigned char *pn(const char *c) { static unsigned char b[8][256]; static int k; unsigned char *p = b[k++ & 7]; p[0] = strlen(c); memcpy(p + 1, c, p[0]); return p; }
static int eq(ConstStr255Param a, ConstStr255Param b) { return a[0] == b[0] && !strncasecmp((char *)a + 1, (char *)b + 1, a[0]); }
static Node *byid(int vol, long id) { int i; for (i = 0; i < NODES; i++) if (N[i].used && N[i].vol == vol && N[i].id == id) return &N[i]; return 0; }
static Node *child(int vol, long dir, ConstStr255Param name) { int i;
	if (name[0] && name[1] == ':') { unsigned char part[64]; int k = 2; Node *x = 0;
		while (k <= name[0]) { int m = 0; while (k <= name[0] && name[k] != ':') part[1 + m++] = name[k++]; part[0] = m; k++; if (!(x = child(vol, dir, part))) return 0; dir = x->id; }
		return x; }
	for (i = 0; i < NODES; i++) if (N[i].used && N[i].vol == vol && N[i].parent == dir && eq(N[i].name, name)) return &N[i]; return 0; }
static Node *put_node(int vol, long parent, const char *name, int dir) { int i; Node *x; for (i = 0; N[i].used; i++) ; x = &N[i]; memset(x, 0, sizeof *x);
	x->used = 1; x->vol = vol; x->parent = parent; x->dir = dir; x->id = next_id++; memcpy(x->name, pn(name), strlen(name) + 1); return x; }
OSErr PBGetCatInfoSync(CInfoPBRec *p) { HFileInfo *h = &p->hFileInfo; Node *x = 0; int i, k = h->ioFDirIndex;
	if (k > 0) { for (i = 0; i < NODES; i++) if (N[i].used && N[i].vol == h->ioVRefNum && N[i].parent == h->ioDirID && !--k) { x = &N[i]; break; } }
	else if (k < 0) x = byid(h->ioVRefNum, h->ioDirID); else x = child(h->ioVRefNum, h->ioDirID, h->ioNamePtr);
	if (!x) return fnfErr; if (h->ioFDirIndex && h->ioNamePtr) memcpy(h->ioNamePtr, x->name, x->name[0] + 1);
	h->ioFlAttrib = x->dir ? 0x10 : 0; h->ioDirID = x->id; h->ioFlParID = x->parent;
	h->ioFlFndrInfo.fdType = x->type; h->ioFlFndrInfo.fdCreator = x->creator; h->ioFlFndrInfo.fdFlags = x->flags; h->ioFlLgLen = x->n[0]; h->ioFlRLgLen = x->n[1];
	h->ioFlCrDat = x->cr; h->ioFlMdDat = x->md; return 0; }
OSErr PBSetCatInfoSync(CInfoPBRec *p) { HFileInfo *h = &p->hFileInfo; Node *x = child(h->ioVRefNum, h->ioDirID, h->ioNamePtr); if (!x) return fnfErr;
	x->type = h->ioFlFndrInfo.fdType; x->creator = h->ioFlFndrInfo.fdCreator; x->flags = h->ioFlFndrInfo.fdFlags; x->cr = h->ioFlCrDat; x->md = h->ioFlMdDat; return 0; }
OSErr PBCatMoveSync(CMovePBRec *p) { Node *x = child(p->ioVRefNum, p->ioDirID, p->ioNamePtr); if (!x) return fnfErr;
	if (child(p->ioVRefNum, p->ioNewDirID, x->name)) return dupFNErr; x->parent = p->ioNewDirID; return 0; }
static OSErr op(int vol, long dir, ConstStr255Param n, int fork, short *rn) { int i; Node *x = child(vol, dir, n); if (!x || x->dir) return fnfErr; for (i = 1; O[i].n; i++) ; O[i].n = x; O[i].fork = fork; O[i].at = 0; *rn = i; return 0; }
OSErr HOpen(short v, long d, ConstStr255Param n, char p, short *r) { return op(v, d, n, 0, r); }
OSErr HOpenRF(short v, long d, ConstStr255Param n, char p, short *r) { return op(v, d, n, 1, r); }
OSErr FSClose(short r) { O[r].n = 0; return 0; }
OSErr SetFPos(short r, short m, long at) { if (at > O[r].n->n[O[r].fork]) return eofErr; O[r].at = at; return 0; }
OSErr FSRead(short r, long *n, void *to) { long left = O[r].n->n[O[r].fork] - O[r].at, k = *n < left ? *n : left; memcpy(to, O[r].n->f[O[r].fork] + O[r].at, k); O[r].at += k; if (k < *n) { *n = k; return eofErr; } return 0; }
OSErr FSWrite(short r, long *n, const void *b) { Node *x = O[r].n; int k = O[r].fork; if (O[r].at + *n > x->n[k]) { x->f[k] = realloc(x->f[k], O[r].at + *n); x->n[k] = O[r].at + *n; } memcpy(x->f[k] + O[r].at, b, *n); O[r].at += *n; return 0; }
OSErr FlushVol(const void *a, short v) { return 0; }
OSErr HCreate(short v, long d, ConstStr255Param n, OSType c, OSType t) { Node *x; char s[64]; if (child(v, d, n)) return dupFNErr; memcpy(s, n + 1, n[0]); s[n[0]] = 0; x = put_node(v, d, s, 0); x->type = t; x->creator = c; return 0; }
OSErr HDelete(short v, long d, ConstStr255Param n) { Node *x = child(v, d, n); if (!x) return fnfErr; x->used = 0; return 0; }
OSErr HRename(short v, long d, ConstStr255Param a, ConstStr255Param b) { Node *x = child(v, d, a); if (!x) return fnfErr; if (child(v, d, b)) return dupFNErr; memcpy(x->name, b, b[0] + 1); return 0; }
OSErr PBHGetVInfoSync(HParamBlockRec *p) { HVolumeParam *h = &p->volumeParam; int k = h->ioVolIndex; if (k < 1 || k > 2 || !blessed[k]) return -35; h->ioVRefNum = k; memset(h->ioVFndrInfo, 0, 32); h->ioVFndrInfo[k == 1 && classic_mode ? 3 : 0] = blessed[k]; return 0; }
static long sf(int vol, OSType t) { Node *s = byid(vol, blessed[vol]), *x; const char *n = t == 'extn' ? "Extensions" : t == 'ctrl' ? "Control Panels" : t == 'extD' ? "Extensions (Disabled)" : t == 'ctrD' ? "Control Panels (Disabled)" : t == 'pref' ? "Preferences" : 0;
	if (t == 'macs') return s->id; if (!n) return 0; x = child(vol, s->id, pn(n)); if (!x) x = put_node(vol, s->id, n, 1); return x->id; }
OSErr FindFolder(short v, OSType t, Boolean c, short *vol, long *dir) { *vol = 1; *dir = sf(1, t); return *dir ? 0 : fnfErr; }
OSErr Gestalt(OSType t, long *r) { if (t == 'SSSi' && sssi) { *r = (long)sssi; return 0; } if (t == 'bbox' && classic_mode) { *r = 1; return 0; } if (t == 'sysv') { *r = sysv; return 0; } if (t == 'sysa') { *r = sysa; return 0; } return -5551; }
Boolean EqualString(ConstStr255Param a, ConstStr255Param b, Boolean c, Boolean d) { return c ? a[0] == b[0] && !memcmp(a + 1, b + 1, a[0]) : eq(a, b); }
long GetScriptManagerVariable(short s) { return region; }
void NumToString(long n, StringPtr p) { char b[20]; sprintf(b, "%ld", n); p[0] = strlen(b); memcpy(p + 1, b, p[0]); }
Ptr NewPtr(long n) { return malloc(n); } Ptr NewPtrClear(long n) { return calloc(1, n); } void DisposePtr(Ptr p) { free(p); }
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
	{ "SoundSprocketLib", "shlb????", "SoundSprocketLib", 0x0100 }, { "LaserWriter 8", "PRERvgrd", "PrGeneralLib", 0x0873 }, { "PrintingLib", "shlbvgrd", "PSUtilsLib", 0x0873 },
	{ "Sound Manager", "INITsad ", "SoundLib", 0x0371 }, { "HID Library", "shlbusbm", "HIDLib", 0x0159 }, { "Apple Enet", "ndrvcfrg", 0, 0x0245 }, { "ATI Radeon 3D Accelerator", "shlbtnsl", "ATIx", 0x0635 },
	{ "Printer Share", "INITpbc2", 0, 0x0113 }, { "Startup Disk", "APPCsdsk", 0, 0x0921, 1 }, { "Energy Saver", "APPCwnkl", 0, 0x0305, 1 }, { "General Controls", "cdevgctl", 0, 0x0803, 1 }, { 0 } };
static void system_folder(int vol, const Real *all, const char *without, int gl_same) { Node *s = put_node(vol, 2, "System Folder", 1), *z; const Real *r; blessed[vol] = s->id;
	z = put_node(vol, s->id, "System", 0); z->type = 'zsys'; z->creator = 'MACS'; z->f[0] = calloc(1, 5000); z->n[0] = 5000;
	for (r = all; r->name; r++) { Real x = *r; if (without && strstr(without, r->name)) continue; if (gl_same && !strncmp(r->name, "OpenGL", 6)) x.vers = gl_same; add_file(vol, r->panel ? 'ctrl' : 'extn', &x, 300); } }
static void reset(void) { memset(N, 0, sizeof N); memset(O, 0, sizeof O); memset(blessed, 0, sizeof blessed); next_id = 100; nitems = nbefore = 0; where[0] = status[0] = 0; here = 0; memset(folders, 0, sizeof folders); qd.screenBits.bounds.bottom = 768; }
static void begin(void) { short f, i; machine(); for (i = 0; i < 2; i++) for (f = 0; f < 2; f++) FindFolder(0, folder_types[i][f], false, &folders[i][f].vol, &folders[i][f].dir); look(); }
static void list(const char *t, int kinds) { short i; static const char *const k[] = { "missing ", "damaged ", "needless", "aside   " }; printf("  %s\n", t); for (i = 0; i < nitems; i++) if (kinds >> items[i].kind & 1) printf("    %s %s%-26.*s %s\n", k[items[i].kind], items[i].ticked > 0 ? "x " : "  ", items[i].name[0], items[i].name + 1, items[i].why); if (!count(MISSING) && !count(DAMAGED)) printf("    nothing missing, nothing damaged\n"); if (*status) printf("    -> %s\n", status); }
static const char *state(const char *name) { static char b[80]; Node *x = child(1, sf(1, 'extn'), pn(name)); if (!x) return "not there"; sprintf(b, "there, %ld bytes of resources", x->n[1]); return b; }
static void tiger_copy(const char *name, const Real *r) { static const char *const p[] = { "System", "Library", "CoreServices", "Classic Startup.app", "Contents", "Resources", "UniversalForks" }; long d = 2; int i; Node *x; for (i = 0; i < 7; i++) { x = child(1, d, pn(p[i])); if (!x) x = put_node(1, d, p[i], 1); d = x->id; } x = put_node(1, d, name, 0); fill(x, r->lib, r->vers, 0); }
static const Real *real(const char *n) { const Real *r; for (r = nine22; r->name && strcmp(r->name, n); r++) ; return r; }
static void strip(const char *n) { Node *x = child(1, sf(1, 'extn'), pn(n)); fill(x, real(n)->lib, real(n)->vers, 0); }
static void reset_look(void) { short f; make_off_folders(); for (f = 0; f < 2; f++) FindFolder(0, folder_types[OFF][f], false, &folders[OFF][f].vol, &folders[OFF][f].dir); look(); }
int main(void)
{
	static Node was[NODES];
	int bad = 0, i, d = 0;
	Node *x;
	char said[200];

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
	begin(); list("at the start", 7); bad += count(DAMAGED) + count(MISSING);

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
	{ static const Real eight[] = { { "LaserWriter 8", "PRERvgrd", 0, 0x0851 }, { "AppleShare", "RDEVafpt", 0, 0x0374 }, { "General Controls", "cdevgctl", 0, 0x0754, 1 }, { 0 } };
	reset(); sssi = "Basilisk II r86 ; x"; sysv = 0x0810; sysa = 1; system_folder(1, eight, 0, 0);
	begin(); list("at the start", 3); bad += count(DAMAGED) + count(MISSING);
	x = child(1, sf(1, 'extn'), pn("AppleShare")); x->parent = sf(1, 'extD');
	reset_look(); list("AppleShare off", 3); bad += count(MISSING) != 1;
	repair(); look(); list("after Repair", 3); bad += count(MISSING) || !child(1, sf(1, 'extn'), pn("AppleShare")); }
	printf("%d faults\n", bad);
	return bad != 0;
}
