/*
 *  disk.h - a make-believe Mac disk in memory, for the tests of the cleaner and of the installer
 *  (taken out of test_cleaner.c, 28 Dec 2026). GPL 2 or later (../../COPYING)
 */
typedef struct { int used, dir, vol; long id, parent; Str63 name; OSType type, creator; unsigned short flags; unsigned char *f[2]; long n[2]; unsigned long cr, md; } Node;
enum { NODES = 900 };
static short locked_vol, locked_tries; static const char *vol_name[4];	/* a locked disk: every try to change it is refused, and counted */
#define LOCKED(v) if (locked_vol && (v) == locked_vol) { locked_tries++; return vLckdErr; }
static long fault;	/* installer: the fault-th change to the disk is refused, once; 0: none */
#define FAULT if (fault && !--fault) return ioErr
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
OSErr PBSetCatInfoSync(CInfoPBRec *p) { HFileInfo *h = &p->hFileInfo; Node *x = child(h->ioVRefNum, h->ioDirID, h->ioNamePtr); LOCKED(h->ioVRefNum) FAULT; if (!x) return fnfErr;
	x->type = h->ioFlFndrInfo.fdType; x->creator = h->ioFlFndrInfo.fdCreator; x->flags = h->ioFlFndrInfo.fdFlags; x->cr = h->ioFlCrDat; x->md = h->ioFlMdDat; return 0; }
static int mac81;	/* Mac OS 8.1 writes in the reserved bytes of a resource fork (seen by ShapeShiftShaver's lab, 28 Dec 2026) */
static const char *stuck;	/* a file that says it moves and stays (in use, in Classic) */
static long no_write_dir; static short no_write_vol;	/* a folder that another account owns */
OSErr PBCatMoveSync(CMovePBRec *p) { Node *x = child(p->ioVRefNum, p->ioDirID, p->ioNamePtr); LOCKED(p->ioVRefNum) FAULT; if (!x) return fnfErr;
	if (stuck && x->name[0] == strlen(stuck) && !memcmp(x->name + 1, stuck, x->name[0])) return 0;
	if (child(p->ioVRefNum, p->ioNewDirID, x->name)) return dupFNErr; x->parent = p->ioNewDirID; return 0; }
static OSErr op(int vol, long dir, ConstStr255Param n, int fork, short *rn) { int i; Node *x = child(vol, dir, n); if (!x || x->dir) return fnfErr; for (i = 1; O[i].n; i++) ; O[i].n = x; O[i].fork = fork; O[i].at = 0; *rn = i; return 0; }
OSErr HOpen(short v, long d, ConstStr255Param n, char p, short *r) { if (p != fsRdPerm) LOCKED(v) return op(v, d, n, 0, r); }
OSErr HOpenRF(short v, long d, ConstStr255Param n, char p, short *r) { if (p != fsRdPerm) LOCKED(v) return op(v, d, n, 1, r); }
OSErr FSClose(short r) { O[r].n = 0; return 0; }
OSErr SetFPos(short r, short m, long at) { if (at > O[r].n->n[O[r].fork]) return eofErr; O[r].at = at; return 0; }
OSErr FSRead(short r, long *n, void *to) { long left = O[r].n->n[O[r].fork] - O[r].at, k = *n < left ? *n : left; memcpy(to, O[r].n->f[O[r].fork] + O[r].at, k); O[r].at += k; if (k < *n) { *n = k; return eofErr; } return 0; }
OSErr FSWrite(short r, long *n, const void *b) { Node *x = O[r].n; int k = O[r].fork; FAULT; if (O[r].at + *n > x->n[k]) { x->f[k] = realloc(x->f[k], O[r].at + *n); x->n[k] = O[r].at + *n; } memcpy(x->f[k] + O[r].at, b, *n); O[r].at += *n;
	if (mac81 && k && x->n[1] >= 256) { memset(x->f[1] + 48, 0, 78); memcpy(x->f[1] + 48, x->name, x->name[0] + 1); memcpy(x->f[1] + 80, &x->type, 4); memcpy(x->f[1] + 84, &x->creator, 4); }
	return 0; }
OSErr FlushVol(const void *a, short v) { return 0; }
OSErr HCreate(short v, long d, ConstStr255Param n, OSType c, OSType t) { Node *x; char s[64]; LOCKED(v) FAULT; if (no_write_dir == d && no_write_vol == v) return -5000; if (child(v, d, n)) return dupFNErr; memcpy(s, n + 1, n[0]); s[n[0]] = 0; x = put_node(v, d, s, 0); x->type = t; x->creator = c; return 0; }
OSErr HDelete(short v, long d, ConstStr255Param n) { Node *x = child(v, d, n); int i; LOCKED(v) FAULT; if (!x) return fnfErr;
	for (i = 0; i < NODES && x->dir; i++) if (N[i].used && N[i].vol == v && N[i].parent == x->id) return -47; x->used = 0; return 0; }
OSErr HRename(short v, long d, ConstStr255Param a, ConstStr255Param b) { Node *x = child(v, d, a); LOCKED(v) FAULT; if (!x) return fnfErr; if (child(v, d, b)) return dupFNErr; memcpy(x->name, b, b[0] + 1); return 0; }
static long sf(int vol, OSType t) { Node *s = byid(vol, blessed[vol]), *x; const char *n = t == 'extn' ? "Extensions" : t == 'ctrl' ? "Control Panels" : t == 'extD' ? "Extensions (Disabled)" : t == 'ctrD' ? "Control Panels (Disabled)" : t == 'pref' ? "Preferences" : 0;
	if (t == 'macs') return s->id; if (!n) return 0; x = child(vol, s->id, pn(n)); if (!x) x = put_node(vol, s->id, n, 1); return x->id; }
#ifndef OWN_VOLUMES	/* (the installer's test has its own two) */
OSErr PBHGetVInfoSync(HParamBlockRec *p) { HVolumeParam *h = &p->volumeParam; int k = h->ioVolIndex; if (k < 1 || k > 2 || !blessed[k]) return -35; h->ioVRefNum = k; if (h->ioNamePtr) memcpy(h->ioNamePtr, pn(vol_name[k] ? vol_name[k] : "Disk"), 32); memset(h->ioVFndrInfo, 0, 32); h->ioVFndrInfo[k == 1 && classic_mode ? 3 : 0] = blessed[k]; return 0; }
OSErr FindFolder(short v, OSType t, Boolean c, short *vol, long *dir) { *vol = 1; *dir = sf(1, t); return *dir ? 0 : fnfErr; }
#endif
OSErr Gestalt(OSType t, long *r) { if (t == 'SSSi' && sssi) { *r = (long)sssi; return 0; } if (t == 'bbox' && classic_mode) { *r = 1; return 0; } if (t == 'sysv') { *r = sysv; return 0; } if (t == 'sysa') { *r = sysa; return 0; } return -5551; }
Boolean EqualString(ConstStr255Param a, ConstStr255Param b, Boolean c, Boolean d) { return c ? a[0] == b[0] && !memcmp(a + 1, b + 1, a[0]) : eq(a, b); }
long GetScriptManagerVariable(short s) { return region; }
void NumToString(long n, StringPtr p) { char b[20]; sprintf(b, "%ld", n); p[0] = strlen(b); memcpy(p + 1, b, p[0]); }
Ptr NewPtr(long n) { return malloc(n); } Ptr NewPtrClear(long n) { return calloc(1, n); } void DisposePtr(Ptr p) { free(p); }
