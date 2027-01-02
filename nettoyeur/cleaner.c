/*
 *  cleaner.c - System Folder Cleaner, for Mac OS 8 and 9
 *
 *  ShapeShiftShaver (C) 2026 Alexandre Lollini (alollini) and contributors
 *  GPL 2 or later (see COPYING)
 *
 *  Version 6, 29 Dec 2026 (ORCHESTRE 008): a disk named "Reference..." comes before
 *  any other, locked or not; a piece whose code is not that disk's is told; so is
 *  what carries a remain of the nVIR virus (found that day in an old 9.2.2).
 *  Version 5, 29 Dec 2026 (Alex): it speaks English, unless French is chosen in
 *  its Language menu, and then remembers; Repair also looks into a System Folder
 *  that merely lies on a disk, from an opened .sit for example.
 *  Version 4, 29 Dec 2026: each piece is compared with the version our labs found
 *  good for this Mac OS, 8.1, 9.0.4 or 9.2.2 (reference.h, asked by Alex); what
 *  is older or not there is told, and Repair brings the ticked ones back from
 *  another disk.
 *  Version 3, 28 Dec 2026: from ShapeShiftShaver (ORIGINE.txt), its home is now
 *  classic-mac-tools. New: in Classic, a missing piece that Tiger has comes from
 *  Tiger; RAVE and the sprockets too old are told; a short list for Mac OS 8.
 *
 *  Asked by Alex, 28 Dec 2026. One 68k program for the three places Mac OS runs
 *  in: ShapeShiftShaver, Basilisk II, Classic; it opens on a real Mac too. Version
 *  2 joins two programs of the same night, this one and Ptolemy-Ports' (its list
 *  for Classic, the boxes to tick, French, the report). In the order that matters
 *  (GaiaVoyage's advice): what is MISSING, DAMAGED or OLD, for that stops
 *  programs; then the drivers of parts this machine does not have, which cost
 *  next to nothing.
 *  It acts only by its three buttons, by the File Manager alone:
 *  - Set Aside: the ticked ones go where Extensions Manager puts what it turns
 *    off, "Extensions (Disabled)": it shows them unticked. None deleted;
 *  - Put Back: those, exactly (their names are kept in a small text file of the
 *    Preferences folder, "System Folder Cleaner");
 *  - Repair: a missing or damaged piece is taken from what is turned off, or
 *    copied from another disk or CD with the same Mac OS, or from a System Folder
 *    of the same Mac OS at the top of a disk or one folder down, then read again and
 *    compared; the damaged one is set aside, not deleted.
 *  On a real Mac each driver may serve: nothing is called needless there.
 *  Texts: English then French, MacRoman (\216 is e acute).
 */

#include <Multiverse.h>
#include "whole.h"
#include "known.h"
#include "reference.h"

enum { MISSING, DAMAGED, DIFFERS, NEEDLESS, ASIDE, KINDS };	/* the window's groups, in order */
enum { ON, OFF };

typedef struct { short vol; long dir; } Place;
typedef struct { Place at; Str63 name; } Spec;
typedef struct {
	short kind, folder, lib;								/* lib: the missing or old one, else -1 */
	short wrong, ticked;									/* ticked: -1 = no box */
	Str63 name;
	const char *why, *as;									/* as: Mac OS 8's missing one, by type and creator */
	short ref;												/* DIFFERS: its line of reference.h; else -1 */
	u32 version;											/* DIFFERS: the one that is here; 0: none is */
} Item;

enum { MOST = 200 };
static const OSType folder_types[2][2] = { { 'extn', 'ctrl' }, { 'extD', 'ctrD' } };	/* ON, OFF */
static Place folders[2][2];
static Item items[MOST], before[MOST];						/* before: whose boxes to keep at the next look */
static short ref_system = -1;								/* the column of reference.h; -1: no reference */
static short nitems, nbefore, nfiles[2], here, ppc9, m68k, gl_all;	/* gl_all: the pieces of OpenGL wanted here */
static short french, french_mac;							/* what it speaks (Language menu); what this Mac OS speaks: the names of its pieces */
static long system_version;
static u32 lib_on, lib_version[NLIBS], coming;				/* coming: Tiger brings them at Classic's next start */
static char where[100];
static WindowPtr win;
static ControlHandle button[3], bar;
enum { PUT_BACK, REPAIR, SET_ASIDE };
static char status[200];
static Boolean done;

#define SAY(english, francais) (french ? francais : english)

/* What is wrong with a file: the numbers of whole.h */
static const char *const wrongs[][2] = {
	{ "", "" },
	{ "is cut short", "est coup\216" },
	{ "is damaged", "est ab\224m\216" },
	{ "has lost its type: Mac OS does not see it", "a perdu son type : Mac OS ne le voit pas" },
	{ "has lost its resources", "a perdu ses ressources" },
	{ "carries the mark of an old virus", "porte la marque d'un vieux virus" },	/* (said with its name: virus_said) */
	{ "has lost its texts: it can stop Classic's start", "a perdu ses textes : il peut emp\220cher Classic de d\216marrer" },
	{ "is older than Mac OS 9's, by an old installer: games quit", "est plus vieux que celui de Mac OS 9 : des jeux quittent" },
	{ "is not of the same version as OpenGLLibrary", "n'est pas de la m\220me version qu'OpenGLLibrary" },
	{ "Tiger brings it when Classic next starts: click Update there", "Tiger l'apporte au prochain d\216marrage de Classic : cliquez Update" } };

/* What programs ask Mac OS 9 for by name */
static const struct { short lib, not_in; const char *name, *why[2]; } needs[] = {
	{ L_RAVE, 0, "QuickDraw 3D RAVE", { "3D games such as Unreal do not start", "les jeux en 3D comme Unreal ne d\216marrent pas" } },
	{ L_DRAW, 0, "DrawSprocketLib", { "games that change the screen do not start", "les jeux qui changent l'\216cran ne d\216marrent pas" } },
	{ L_INPUT, 0, "InputSprocket Extension", { "Unreal and other games do not start", "Unreal et d'autres jeux ne d\216marrent pas" } },
	{ L_SOUND, 0, "SoundSprocketLib", { "some 3D games do not start", "certains jeux en 3D ne d\216marrent pas" } },
	{ L_CARBON, 0, "CarbonLib", { "programs made for Carbon do not start", "les programmes faits pour Carbon ne d\216marrent pas" } },
	{ L_LASER, 0, "LaserWriter 8", { "no PostScript printer", "pas d'imprimante PostScript" } },
	{ L_PRINT, 0, "PrintingLib", { "LaserWriter 8 does not print without it", "LaserWriter 8 n'imprime pas sans elle" } },
	{ L_OT, CLASSIC, "Open Transport", { "no network", "pas de r\216seau" } } };

/* The same for Mac OS 8, whose 68k extensions have no libraries: by type and creator, the same in every
   language (read on a healthy French 8.1, ShapeShiftShaver's lab, 28 Dec 2026). Short on purpose: only
   what is sure. m68k: for a 68k Mac only. (QuickTime's creator begins with an a with a ring, 8C: a listing without
   accents said "and6", and version 3 missed a QuickTime that was there) */
static const struct { const char *type_creator, *name; short m68k; const char *why[2]; } needs8[] = {
	{ "RDEVafpt", "AppleShare", 0, { "no disks of other computers", "pas de disques d'autres ordinateurs" } },
	{ "PRERvgrd", "LaserWriter 8", 0, { "no PostScript printer", "pas d'imprimante PostScript" } },
	{ "shlbvgrd", "PrintingLib", 0, { "LaserWriter 8 does not print without it", "LaserWriter 8 n'imprime pas sans elle" } },
	{ "INIT\214nd6", "QuickTime", 0, { "no films; many CD-ROMs ask for it", "pas de films ; beaucoup de CD-ROM le demandent" } },
	{ "INITcfm8", "CFM-68K Runtime Enabler", 1, { "programs made for CFM-68K do not open", "les programmes faits pour CFM-68K ne s'ouvrent pas" } } };
enum { NEEDS8 = sizeof(needs8) / sizeof(needs8[0]) };

/* Older than this = put there by an old installer: Mac OS 9.0's own versions. (Classic's sound is Tiger's) */
static const struct { short lib, not_in; u32 version; } least[] = {
	{ L_SNDLIB, CLASSIC, 0x0360 }, { L_RAVE, 0, 0x0160 }, { L_DRAW, 0, 0x0170 }, { L_INPUT, 0, 0x0170 } };

/* What Tiger has for Classic: an empty file of version 0.1 is enough, Classic's Update puts Tiger's own in
   its place at the next start (Ptolemy-Ports' idea, proved in classic-propre.command) */
static const struct { short lib; const char *name; OSType type, creator; } tigers[] = {
	{ L_GL, "OpenGLLibrary", 'shlb', 'opgl' }, { L_RAVE, "QuickDraw\252 3D RAVE", 'shlb', 'QD3D' },
	{ L_LASER, "LaserWriter 8", 'PRER', 'vgrd' }, { L_PRINT, "PrintingLib", 'shlb', 'vgrd' } };
enum { TIGERS = sizeof(tigers) / sizeof(tigers[0]) };

/* ------------------------------------------------------------ strings */

static void c2p(const char *c, unsigned char *p)
{
	short n = strlen(c);
	BlockMoveData(c, p + 1, n);
	p[0] = n;
}
static void add(char *to, const char *c)			/* status and lines: 199 characters at most */
{
	strncat(to, c, 199 - strlen(to));
}
static void addp(char *to, const unsigned char *p)
{
	char c[256];
	BlockMoveData(p + 1, c, p[0]);
	c[p[0]] = 0;
	add(to, c);
}
static void addn(char *to, long n)
{
	Str255 s;
	NumToString(n, s);
	addp(to, s);
}
static void addv(char *to, u32 v)					/* 0x0364: 3.6.4 */
{
	addn(to, (v >> 12) * 10 + (v >> 8 & 15)); add(to, "."); addn(to, v >> 4 & 15);
	if (v & 15) { add(to, "."); addn(to, v & 15); }
}
/* ------------------------------------------------------------ files */

typedef struct { short rn[2]; } Forks;

static int read_fork(void *file, int fork, u32 at, void *to, u32 n)
{
	Forks *f = (Forks *)file;
	long count = n;
	return f->rn[fork] == 0 || SetFPos(f->rn[fork], 1 /* fsFromStart */, at) || FSRead(f->rn[fork], &count, to);
}

static Boolean info(const Place *at, short index, unsigned char *name, CInfoPBRec *c)
{
	memset(c, 0, sizeof(*c));
	c->hFileInfo.ioNamePtr = name;
	c->hFileInfo.ioVRefNum = at->vol;
	c->hFileInfo.ioDirID = at->dir;
	c->hFileInfo.ioFDirIndex = index;
	return PBGetCatInfoSync(c) == noErr;
}

/* Is this file whole? false: could not be opened, not judged */
static Boolean judge(const Place *at, const unsigned char *name, CInfoPBRec *c, Whole *w)
{
	Forks f = { { 0, 0 } };
	Boolean ok = true;
	if (c->hFileInfo.ioFlLgLen && HOpen(at->vol, at->dir, name, fsRdPerm, &f.rn[0]))
		f.rn[0] = 0, ok = false;
	if (c->hFileInfo.ioFlRLgLen && HOpenRF(at->vol, at->dir, name, fsRdPerm, &f.rn[1]))
		f.rn[1] = 0, ok = false;
	w->wrong = FINE; w->version = w->libs = 0; w->virus = 0;
	if (ok)
		whole(read_fork, &f, (const char *)&c->hFileInfo.ioFlFndrInfo.fdType, c->hFileInfo.ioFlLgLen, c->hFileInfo.ioFlRLgLen, w);
	if (f.rn[0]) FSClose(f.rn[0]);
	if (f.rn[1]) FSClose(f.rn[1]);
	return ok;
}

static OSErr move(const Place *from, const unsigned char *name, const Place *to)
{
	CMovePBRec p;
	memset(&p, 0, sizeof(p));
	p.ioNamePtr = (StringPtr)name;
	p.ioVRefNum = from->vol;
	p.ioDirID = from->dir;
	p.ioNewDirID = to->dir;
	return from->dir && to->dir ? PBCatMoveSync(&p) : fnfErr;
}

/* A file with both its forks, type and dates; read again and compared. A name
   already there is never written over */
static OSErr copy(const Spec *from, const Place *to)
{
	CInfoPBRec c, n;
	short a = 0, b = 0, fork, pass;
	const long size = 32768;
	Ptr buf = NewPtr(2 * size);
	OSErr err = buf ? noErr : memFullErr;
	Str63 name;
	BlockMoveData(from->name, name, from->name[0] + 1);
	if (!err && !info(&from->at, 0, name, &c)) err = fnfErr;
	if (!err) err = HCreate(to->vol, to->dir, name, c.hFileInfo.ioFlFndrInfo.fdCreator, c.hFileInfo.ioFlFndrInfo.fdType);
	if (err) {
		if (buf) DisposePtr(buf);
		return err;
	}
	for (pass = 0; pass < 2 && !err; pass++)				/* 0 writes, 1 compares */
		for (fork = 0; fork < 2 && !err; fork++) {
			long left = fork ? c.hFileInfo.ioFlRLgLen : c.hFileInfo.ioFlLgLen, k, k2;
			if (!left) continue;
			err = fork ? HOpenRF(from->at.vol, from->at.dir, name, fsRdPerm, &a) : HOpen(from->at.vol, from->at.dir, name, fsRdPerm, &a);
			if (err) { a = 0; break; }
			err = fork ? HOpenRF(to->vol, to->dir, name, pass ? fsRdPerm : fsRdWrPerm, &b) : HOpen(to->vol, to->dir, name, pass ? fsRdPerm : fsRdWrPerm, &b);
			if (err) b = 0;
			while (left > 0 && !err) {
				k = k2 = left < size ? left : size;
				err = FSRead(a, &k, buf);
				if (!err) err = pass ? FSRead(b, &k2, buf + size) : FSWrite(b, &k2, buf);
				/* a resource fork's bytes 16 to 255 are reserved: Mac OS 8.1 writes the file's name, type and
				   creator there by itself (ShapeShiftShaver's lab, 28 Dec 2026) */
				if (!err && pass && fork && left == c.hFileInfo.ioFlRLgLen && k >= 256) memset(buf + 16, 0, 240), memset(buf + size + 16, 0, 240);
				if (!err && pass && memcmp(buf, buf + size, k)) err = ioErr;
				left -= k;
			}
			if (b && FSClose(b) && !err) err = ioErr;
			FSClose(a);
			a = b = 0;
			if (!pass) FlushVol(0, to->vol);
		}
	if (!err && info(to, 0, name, &n)) {					/* the Finder's information and the dates */
		n.hFileInfo.ioFlFndrInfo.fdFlags = c.hFileInfo.ioFlFndrInfo.fdFlags & ~0x0100;		/* not "seen" yet */
		n.hFileInfo.ioFlCrDat = c.hFileInfo.ioFlCrDat;
		n.hFileInfo.ioFlMdDat = c.hFileInfo.ioFlMdDat;
		n.hFileInfo.ioDirID = to->dir;
		err = PBSetCatInfoSync(&n);
	}
	if (err) HDelete(to->vol, to->dir, name);				/* the one just made, not whole */
	FlushVol(0, to->vol);
	DisposePtr(buf);
	return err;
}

/* ------------------------------------------------------------ the names set aside: a text file a person can read */

static const char notes_head[] = "Set aside by System Folder Cleaner. Extensions Manager shows them turned off.\r";
static const unsigned char notes_name[] = "\025System Folder Cleaner";
static const char *const folder_names[2] = { "Extensions:", "Control Panels:" };

static Boolean notes_place(Place *p)
{
	return FindFolder((short)0x8000, 'pref', true, &p->vol, &p->dir) == noErr;
}

/* ticked: 1 or 0 at first, then as it was left; -1: no box */
static void new_item(short kind, short folder, const unsigned char *name, const char *why, short lib, short wrong, short ticked)
{
	Item *i = &items[nitems];
	short k;
	if (nitems >= MOST) return;
	i->as = 0; i->ref = -1; i->version = 0;
	i->kind = kind; i->folder = folder; i->why = why; i->lib = lib; i->wrong = wrong; i->ticked = ticked;
	BlockMoveData(name, i->name, name[0] + 1);
	for (k = 0; k < nbefore && ticked >= 0; k++)
		if (before[k].ticked >= 0 && before[k].kind == kind && before[k].folder == folder && EqualString(before[k].name, name, true, true))
			i->ticked = before[k].ticked;
	nitems++;
}

static void notes_read(void)
{
	Place p;
	short rn, f;
	long n = 8000;
	char *buf = (char *)NewPtrClear(n + 1), *line, *end;
	if (buf && notes_place(&p) && !HOpen(p.vol, p.dir, notes_name, fsRdPerm, &rn)) {
		FSRead(rn, &n, buf);
		FSClose(rn);
		for (line = buf; *line; line = end) {
			for (end = line; *end && *end != '\r'; end++) ;
			for (f = 0; f < 2; f++) {
				const short k = strlen(folder_names[f]), len = end - line - k;
				CInfoPBRec c;
				Str63 name;
				if (len < 1 || len > 31 || memcmp(line, folder_names[f], k)) continue;
				BlockMoveData(line + k, name + 1, len);
				name[0] = len;
				if (info(&folders[OFF][f], 0, name, &c))	/* still there: not turned on again by hand */
					new_item(ASIDE, f, name, "", -1, FINE, -1);
			}
			while (*end == '\r') end++;
		}
	}
	if (buf) DisposePtr(buf);
}

static void notes_write(void)
{
	Place p;
	short rn, i;
	long n;
	Boolean any = false;
	for (i = 0; i < nitems; i++) any |= items[i].kind == ASIDE;
	if (!notes_place(&p)) return;
	HDelete(p.vol, p.dir, notes_name);
	if (!any || HCreate(p.vol, p.dir, notes_name, 'ttxt', 'TEXT') || HOpen(p.vol, p.dir, notes_name, fsRdWrPerm, &rn)) return;
	n = strlen(notes_head);
	FSWrite(rn, &n, notes_head);
	for (i = 0; i < nitems; i++)
		if (items[i].kind == ASIDE) {
			char line[160] = "";
			add(line, folder_names[items[i].folder]); addp(line, items[i].name); add(line, "\r");
			n = strlen(line);
			FSWrite(rn, &n, line);
		}
	FSClose(rn);
	FlushVol(0, p.vol);
}

/* ------------------------------------------------------------ the look at the System Folder */

/* Classic: Tiger keeps its own copy of some extensions, without their texts. One in
   the System Folder that is no longer than it has lost its texts, and such a
   PrintingLib keeps Classic from finishing its start (found by Ptolemy-Ports) */
static Boolean textless(const unsigned char *name, const CInfoPBRec *c)
{
	Str255 path = "\120:System:Library:CoreServices:Classic Startup.app:Contents:Resources:UniversalForks:";
	CInfoPBRec tiger;
	Place root;
	if (here != CLASSIC || !c->hFileInfo.ioFlRLgLen) return false;
	path[0] = strlen((char *)path + 1);
	BlockMoveData(name + 1, path + 1 + path[0], name[0]);
	path[0] += name[0];
	root.vol = folders[ON][0].vol; root.dir = 2 /* the disk itself */;
	return info(&root, 0, path, &tiger) && tiger.hFileInfo.ioFlRLgLen >= c->hFileInfo.ioFlRLgLen;
}

/* Which Mac OS is in this System Folder? A number to compare: how long the System
   file's data fork is, all code. (Its version says 9.0 in 9.0.4 too, its resources
   change with use; ours is open, and could not be read.) 0: not known */
static u32 which_system(const Place *system)
{
	short i;
	for (i = 1; ; i++) {
		CInfoPBRec c;
		Str63 name;
		if (!info(system, i, name, &c)) return 0;
		if (!(c.hFileInfo.ioFlAttrib & 0x10) && c.hFileInfo.ioFlFndrInfo.fdType == 'zsys') return c.hFileInfo.ioFlLgLen;
	}
}

/* Not of the library's OpenGL? The first two figures count: in a healthy 9.2.2, and in Classic with
   Tiger's library, it is 1.2.5 and its other pieces 1.2.4 */
static Boolean gl_other(u32 version) { return version >> 4 != lib_version[0] >> 4; }

/* Is this library older than Mac OS 9's? Its number, or -1 */
static short too_old(u32 libs, u32 version)
{
	unsigned short k;
	for (k = 0; k < sizeof(least) / sizeof(least[0]); k++)
		if ((libs >> least[k].lib & 1) && ppc9 && !(least[k].not_in & here) && version && version < least[k].version) return least[k].lib;
	return -1;
}

/* Which of Tiger's is it, by its library, or by its name? -1: none, or not in Classic */
static short tigers_own(short lib, const unsigned char *name)
{
	short k;
	for (k = 0; k < TIGERS && here == CLASSIC; k++) {
		Str63 n;
		c2p(tigers[k].name, n);
		if (lib >= 0 ? tigers[k].lib == lib : EqualString(n, name, false, true)) return k;
	}
	return -1;
}

/* Which piece of reference.h is this one, for this Mac OS? -1: none */
static short reference_for(short panel, const unsigned char *name, const char *type_creator)
{
	short k;
	for (k = 0; k < REFERENCES && ref_system >= 0; k++)
		if (reference[k].version[ref_system] && is_reference(k, panel, name, type_creator)) return k;
	return -1;
}
static void ref_name(short k, unsigned char *name) { c2p(french_mac && reference[k].nom ? reference[k].nom : reference[k].name, name); }

static Boolean same_name(const unsigned char *a, const unsigned char *b)	/* letters alone: no accent, no trade mark */
{
	short i = 1, j = 1;
	for (;; i++, j++) {
		while (i <= a[0] && !plain(a[i])) i++;
		while (j <= b[0] && !plain(b[j])) j++;
		if (i > a[0] || j > b[0]) return i > a[0] && j > b[0];
		if (plain(a[i]) != plain(b[j])) return false;
	}
}

/* The System Folder of a disk named "Reference...", this same Mac OS (Reference-8.1, Reference-9.0.4, Reference-Tiger). It is
   only read: it may be locked */
static Boolean same_system(short vol, const HParamBlockRec *p, u32 ours, const unsigned char *folder, Place *at);
static short ref_vol;										/* that disk; 0: none is there */
static Place ref_at[2];										/* its Extensions, its Control Panels */
static char ref_disk[32];
static void find_reference(void)
{
	Place mine;
	Str63 folder, disk;
	CInfoPBRec c;
	u32 ours;
	short v, f;
	ref_vol = 0;
	if (FindFolder((short)0x8000, 'macs', false, &mine.vol, &mine.dir) || !(ours = which_system(&mine))) return;
	for (v = 1; ; v++) {
		HParamBlockRec p;
		memset(&p, 0, sizeof(p));
		p.volumeParam.ioNamePtr = disk;
		p.volumeParam.ioVolIndex = v;
		if (PBHGetVInfoSync(&p)) return;
		if (p.volumeParam.ioVRefNum == mine.vol || !begins(disk, "reference", 0)) continue;
		for (f = 0; f < 2 && info(&folders[ON][f], -1, folder, &c) && same_system(p.volumeParam.ioVRefNum, &p, ours, folder, &ref_at[f]); f++) ;
		if (f < 2) continue;
		ref_vol = p.volumeParam.ioVRefNum;
		ref_disk[0] = 0; addp(ref_disk, disk);
		return;
	}
}

/* Has it the code (the data fork) of the same piece on that disk? One of another version there says nothing. Read once for
   each file, as long as it does not change */
static Boolean other_code(short f, const unsigned char *name, const CInfoPBRec *mine, u32 version)
{
	static struct { long id; unsigned long date; short vol, other; } known_code[REFERENCES + 60];
	static short next;
	const long size = 32768, id = mine->hFileInfo.ioDirID;
	CInfoPBRec c;
	Whole w;
	Str63 n;
	Ptr buf;
	short k, a = 0, b = 0, other = 0;
	long left = mine->hFileInfo.ioFlLgLen, x, y;
	for (k = 0; k < REFERENCES + 60; k++)
		if (known_code[k].id == id && known_code[k].date == mine->hFileInfo.ioFlMdDat && known_code[k].vol == ref_vol) return known_code[k].other;
	BlockMoveData(name, n, name[0] + 1);
	if (!info(&ref_at[f], 0, n, &c) || c.hFileInfo.ioFlFndrInfo.fdCreator != mine->hFileInfo.ioFlFndrInfo.fdCreator
			|| !judge(&ref_at[f], n, &c, &w) || w.wrong || w.version != version) return false;
	if (c.hFileInfo.ioFlLgLen != left) other = 1;
	else if (left && (buf = NewPtr(2 * size)) != 0) {
		if (HOpen(ref_at[f].vol, ref_at[f].dir, n, fsRdPerm, &a)) a = 0;
		else if (HOpen(folders[ON][f].vol, folders[ON][f].dir, n, fsRdPerm, &b)) b = 0;
		for (; left > 0 && a && b && !other; left -= x) {
			x = y = left < size ? left : size;
			if (FSRead(a, &x, buf) || FSRead(b, &y, buf + size)) break;	/* not read, not judged */
			other = memcmp(buf, buf + size, x) != 0;
		}
		if (a) FSClose(a);
		if (b) FSClose(b);
		DisposePtr(buf);
	}
	known_code[next].id = id; known_code[next].date = mine->hFileInfo.ioFlMdDat; known_code[next].vol = ref_vol; known_code[next].other = other;
	next = (next + 1) % (REFERENCES + 60);
	return other;
}

static void differs(short k, const unsigned char *name, u32 version)	/* older: ticked; not there: Alex's choice */
{
	const short at = nitems;
	new_item(DIFFERS, (reference[k].is & PANEL) != 0, name, "", -1, version ? TOO_OLD : FINE, version != 0);
	if (nitems > at) items[at].ref = k, items[at].version = version;
}

/* The pieces of the reference that are not there. Not those of another processor or of Classic, nor what is of no
   use here, nor what stands already under "Missing" */
static void absent(const Boolean *seen)
{
	const short all = nitems;
	short k, i;
	for (k = 0; k < REFERENCES && ref_system >= 0; k++) {
		const short is = reference[k].is;
		const char *t = reference[k].type_creator;
		Str63 name;
		ref_name(k, name);
		if (seen[k] || !reference[k].version[ref_system] || !nfiles[is & PANEL]) continue;
		if ((is & ONLY_68K && !m68k) || (is & ONLY_PPC && m68k) || (is & ONLY_CLASSIC && here != CLASSIC)) continue;
		if (useless(name, t && strlen(t) == 8 ? t : "        ", here) >= 0) continue;
		for (i = 0; i < all && !(items[i].kind == MISSING && same_name(items[i].name, name)); i++) ;
		if (i == all) differs(k, name, 0);
	}
}

/* "carries the mark of an old virus (Scores)": kept as long as the list */
static const char *virus_said(const char *name)
{
	static char said[8][80];
	static short n;
	char *s;
	short k;
	char now[80];
	strcpy(now, SAY("carries the mark of an old virus (", "porte la marque d'un vieux virus ("));
	strcat(now, name); strcat(now, ")");
	for (k = 0; k < 8; k++)
		if (!strcmp(said[k], now)) return said[k];
	if (n == 8) return wrongs[VIRUS][french];
	s = said[n++];
	return strcpy(s, now);
}

static void look(void)
{
	static const unsigned char five[] = "\006OpenGL";
	static Boolean seen[REFERENCES];
	short f, i, k, u;
	u32 v = 0, seen8 = 0;
	BlockMoveData(items, before, sizeof(items));
	nbefore = nitems;
	nitems = 0;
	lib_on = coming = 0;
	memset(seen, 0, sizeof(seen));
	find_reference();
	gl_all = here == CLASSIC ? 1 | 4 | 16 : 31;				/* in Classic the engine and the renderer are Tiger's */
	for (f = 0; f < 2; f++)
		for (nfiles[f] = 0, i = 1; ; i++) {
			CInfoPBRec c;
			Str63 name;
			Whole w;
			if (!info(&folders[ON][f], i, name, &c)) break;
			if (!(c.hFileInfo.ioFlAttrib & 0x10) && (k = mark_name(name, (const char *)&c.hFileInfo.ioFlFndrInfo.fdType)) >= 0) {	/* invisible too: a worm hides */
				nfiles[f]++;
				new_item(DAMAGED, f, name, virus_said(things[k].name), -1, VIRUS, 0);
				continue;
			}
			if ((c.hFileInfo.ioFlAttrib & 0x10) || (c.hFileInfo.ioFlFndrInfo.fdFlags & 0x4000)) continue;	/* folder, invisible */
			nfiles[f]++;
			for (k = 0; k < REFERENCES && ref_system >= 0; k++) {	/* there, by its letters or by its name alone */
				Str63 n;
				ref_name(k, n);
				if ((reference[k].is & PANEL) == f && (is_reference(k, f, name, (const char *)&c.hFileInfo.ioFlFndrInfo.fdType) || same_name(name, n))) seen[k] = true;
			}
			for (k = 0; k < NEEDS8 && !f; k++)
				if (!memcmp(needs8[k].type_creator, &c.hFileInfo.ioFlFndrInfo.fdType, 8)) seen8 |= 1ul << k;
			if (!judge(&folders[ON][f], name, &c, &w)) continue;
			if (w.version == 0x0010 && !w.wrong && !w.libs && !f && (k = tigers_own(-1, name)) >= 0) {	/* ours, not yet replaced */
				coming |= 1ul << tigers[k].lib;
				new_item(MISSING, f, name, wrongs[COMES][french], -1, COMES, -1);
				continue;
			}
			for (k = 0; k < NLIBS; k++)
				if (w.libs >> k & 1) lib_version[k] = w.version;
			lib_on |= w.libs;
			if (!w.wrong && textless(name, &c)) w.wrong = NO_TEXTS;
			if (w.wrong && !(w.wrong == VIRUS && useless(name, (const char *)&c.hFileInfo.ioFlFndrInfo.fdType, here) >= 0))
				new_item(DAMAGED, f, name, w.wrong == VIRUS ? virus_said(w.virus) : wrongs[w.wrong][french], -1, w.wrong, w.wrong == NO_TEXTS);
			else if ((k = too_old(w.libs, w.version)) >= 0)
				new_item(DAMAGED, f, name, wrongs[TOO_OLD][french], k, TOO_OLD, 0);
			else if ((u = useless(name, (const char *)&c.hFileInfo.ioFlFndrInfo.fdType, here)) >= 0)
				new_item(NEEDLESS, f, name, reasons[known[u].why][french], -1, FINE, !(known[u].where & CHOICE));
			else if (w.version && (k = reference_for(f, name, (const char *)&c.hFileInfo.ioFlFndrInfo.fdType)) >= 0 && (w.version < reference[k].version[ref_system] || (ref_vol && other_code(f, name, &c, w.version))))
				differs(k, name, w.version);
		}
	if (ppc9) {
		if (!((lib_on | coming) & gl_all))
			new_item(MISSING, 0, five, SAY("3D programs that use it do not start", "les programmes 3D qui s'en servent ne d\216marrent pas"), 0, FINE, -1);
		for (k = 0; k < 5 && ((lib_on | coming) & gl_all); k++) {
			Str63 n;
			if (!(gl_all >> k & 1) || (coming >> k & 1)) continue;
			c2p(lib_names[k], n);
			if (!(lib_on >> k & 1))
				new_item(MISSING, 0, n, SAY("OpenGL without it can stop programs", "OpenGL sans elle peut arr\220ter des programmes"), k, FINE, -1);
			else if ((lib_on & gl_all) == gl_all && gl_other(lib_version[k]) && !v++)
				new_item(DAMAGED, 0, n, wrongs[NOT_ALIKE][french], k, NOT_ALIKE, 0);
		}
		for (k = 0; k < (short)(sizeof(needs) / sizeof(needs[0])); k++)
			if (!((lib_on | coming) >> needs[k].lib & 1) && !(needs[k].not_in & here)) {
				Str63 n;
				c2p(needs[k].name, n);
				new_item(MISSING, 0, n, needs[k].why[french], needs[k].lib, FINE, -1);
			}
	} else
		for (k = 0; k < NEEDS8 && nfiles[0]; k++)
			if (!(seen8 >> k & 1) && (m68k || !needs8[k].m68k)) {
				Str63 n;
				const short at = nitems;
				c2p(needs8[k].name, n);
				new_item(MISSING, 0, n, needs8[k].why[french], -1, FINE, -1);
				if (nitems > at) items[at].as = needs8[k].type_creator;
			}
	absent(seen);
	notes_read();
}

/* ------------------------------------------------------------ the three buttons */

static short count(short kind)
{
	short i, n = 0;
	for (i = 0; i < nitems; i++) n += items[i].kind == kind;
	return n;
}

static short to_repair(void)								/* what waits for Tiger is done already */
{
	short i, n = 0;
	for (i = 0; i < nitems; i++) n += ((items[i].kind == MISSING || items[i].kind == DAMAGED) && items[i].wrong != COMES) || (items[i].kind == DIFFERS && items[i].ticked > 0);
	return n;
}

static short ticked(void)									/* for Set Aside */
{
	short i, n = 0;
	for (i = 0; i < nitems; i++) n += items[i].ticked > 0 && items[i].kind != DIFFERS;
	return n;
}

static void many(short n, const char *english, const char *francais)
{
	status[0] = 0;
	addn(status, n);
	add(status, n < 2 ? SAY(" file ", " fichier ") : SAY(" files ", " fichiers "));
	add(status, SAY(english, francais));
	add(status, here == CLASSIC		/* Classic has no Special menu (Ptolemy-Ports' lab) */
		? SAY(" It counts from Classic's next start (System Preferences, Classic, Restart).", " Effet au prochain d\216marrage de Classic (Pr\216f\216rences Syst\217me, Classic, Red\216marrer).")
		: SAY(" It counts from the next start (Special > Restart).", " Effet au prochain d\216marrage (Sp\216cial > Red\216marrer)."));
}

static void not_moved(short left, OSErr err)				/* said after the count, never instead of it */
{
	add(status, " "); addn(status, left);
	add(status, SAY(left < 2 ? " stayed where it was (" : " stayed where they were (", left < 2 ? " est rest\216 o\235 il \216tait (" : " sont rest\216s o\235 ils \216taient ("));
	if (err == fBsyErr) add(status, SAY("in use, ", "en service, "));
	addn(status, err); add(status, ").");
}

/* Moved, and seen gone: in Classic a file in use can stay where it is although Mac OS says it has moved
   (Time Synchronizer, Ptolemy-Ports' lab, 28 Dec 2026) */
static OSErr move_seen(const Place *from, const unsigned char *name, const Place *to)
{
	CInfoPBRec c;
	Str63 n;
	OSErr e = move(from, name, to);
	BlockMoveData(name, n, name[0] + 1);
	return !e && info(from, 0, n, &c) ? fBsyErr : e;
}

static void make_off_folders(void)
{
	short i;
	for (i = 0; i < 2; i++)
		if (FindFolder((short)0x8000, folder_types[OFF][i], true, &folders[OFF][i].vol, &folders[OFF][i].dir)) folders[OFF][i].dir = 0;
}

static void set_aside(void)
{
	short i, n = 0, left = 0;
	OSErr err = noErr, e;
	make_off_folders();
	for (i = 0; i < nitems; i++)
		if (items[i].ticked > 0 && items[i].kind != DIFFERS) {
			e = move_seen(&folders[ON][items[i].folder], items[i].name, &folders[OFF][items[i].folder]);
			if (e) err = e, left++;
			else items[i].kind = ASIDE, items[i].ticked = -1, n++;
		}
	notes_write();
	FlushVol(0, folders[ON][0].vol);
	many(n, "set aside, none deleted.", "mis de c\231t\216, aucun n'est effac\216.");
	if (left) not_moved(left, err);
}

static void put_back(void)
{
	short i, n = 0, left = 0;
	OSErr err = noErr, e;
	for (i = 0; i < nitems; i++)
		if (items[i].kind == ASIDE) {
			e = move_seen(&folders[OFF][items[i].folder], items[i].name, &folders[ON][items[i].folder]);
			if (e) err = e, left++;
			else items[i].kind = NEEDLESS, n++;
		}
	notes_write();
	FlushVol(0, folders[ON][0].vol);
	many(n, "put back.", "remis en place.");
	if (left) not_moved(left, err);
}

/* A healthy file for an item, in one folder: by its library, by its line of reference.h, or by its name, type and creator */
static Boolean healthy_in(const Place *at, const Item *it, const CInfoPBRec *like, Spec *found)
{
	short i;
	for (i = 1; ; i++) {
		CInfoPBRec c;
		Whole w;
		if (!info(at, i, found->name, &c)) return false;
		if (c.hFileInfo.ioFlAttrib & 0x10) continue;
		if (it->ref >= 0) {									/* the version of the reference, or a newer one */
			if (!is_reference(it->ref, it->folder, found->name, (const char *)&c.hFileInfo.ioFlFndrInfo.fdType)) continue;
			if (!judge(at, found->name, &c, &w) || w.wrong || w.version < reference[it->ref].version[ref_system] || textless(found->name, &c)) continue;
			found->at = *at;
			return true;
		}
		if (it->as && memcmp(it->as, &c.hFileInfo.ioFlFndrInfo.fdType, 8)) continue;
		if (it->lib < 0 && !it->as && (!EqualString(found->name, it->name, false, true) || (it->wrong != NO_TYPE
				&& (c.hFileInfo.ioFlFndrInfo.fdType != like->hFileInfo.ioFlFndrInfo.fdType
				|| c.hFileInfo.ioFlFndrInfo.fdCreator != like->hFileInfo.ioFlFndrInfo.fdCreator))))
			continue;
		if (!judge(at, found->name, &c, &w) || w.wrong) continue;
		if (textless(found->name, &c) || textless(it->name, &c)) continue;	/* (it may be the one just set aside, or "... damaged") */
		if (it->wrong == NO_TEXTS && c.hFileInfo.ioFlRLgLen <= like->hFileInfo.ioFlRLgLen) continue;
		if (it->lib >= 0 && (!(w.libs >> it->lib & 1) || too_old(1ul << it->lib, w.version) >= 0
				|| (it->lib < 5 && (lib_on & 31) && lib_version[0] && gl_other(w.version))))
			continue;
		found->at = *at;
		return true;
	}
}

/* The System Folders of the same Mac OS that merely lie on a disk, this one too: at its top, or one folder down, as an
   opened .sit leaves them. One question for each folder: has it a System file of the same size? Looked for once in a Repair. */
enum { OTHERS = 8, LOOKED_AT = 4000 };
static Place others[OTHERS];
static short nothers = -1;									/* -1: not looked for yet */
static void other_system(const Place *at, const Place *mine, const unsigned char *system, u32 ours)
{
	CInfoPBRec c;
	Str63 name;
	if (nothers >= OTHERS || (at->vol == mine->vol && at->dir == mine->dir)) return;
	BlockMoveData(system, name, system[0] + 1);
	if (info(at, 0, name, &c) && !(c.hFileInfo.ioFlAttrib & 0x10) && c.hFileInfo.ioFlFndrInfo.fdType == 'zsys' && c.hFileInfo.ioFlLgLen == ours)
		others[nothers++] = *at;
}
static void look_for_others(const Place *mine, u32 ours)
{
	Str63 system, name;
	CInfoPBRec c, d;
	short v, i, j, asked;
	nothers = 0;
	for (i = 1; ; i++) {									/* the name of the System file, in the language of this Mac OS */
		if (!info(mine, i, system, &c)) return;
		if (!(c.hFileInfo.ioFlAttrib & 0x10) && c.hFileInfo.ioFlFndrInfo.fdType == 'zsys') break;
	}
	for (v = 1; ; v++) {
		HParamBlockRec p;
		Place top, one, two;
		memset(&p, 0, sizeof(p));
		p.volumeParam.ioVolIndex = v;
		if (PBHGetVInfoSync(&p)) return;
		top.vol = one.vol = two.vol = p.volumeParam.ioVRefNum;
		top.dir = 2;
		for (i = 1, asked = 0; asked < LOOKED_AT && info(&top, i, name, &c); i++, asked++) {
			if (!(c.hFileInfo.ioFlAttrib & 0x10)) continue;
			one.dir = c.dirInfo.ioDrDirID;
			other_system(&one, mine, system, ours);
			if (one.vol == mine->vol && one.dir == mine->dir) continue;		/* not inside the one it runs from */
			for (j = 1; asked < LOOKED_AT && info(&one, j, name, &d); j++, asked++)
				if (d.hFileInfo.ioFlAttrib & 0x10) two.dir = d.dirInfo.ioDrDirID, other_system(&two, mine, system, ours);
		}
	}
}

/* Does this disk start the same Mac OS? "at": its folder of that name */
static Boolean same_system(short vol, const HParamBlockRec *p, u32 ours, const unsigned char *folder, Place *at)
{
	CInfoPBRec c;
	Str63 name;
	short k;
	for (k = 0; k <= 3; k += 3) {							/* the System Folder it starts from; 3: Mac OS 9's, beside a Mac OS X */
		at->vol = vol;
		at->dir = p->volumeParam.ioVFndrInfo[k];
		BlockMoveData(folder, name, folder[0] + 1);
		if (!at->dir || which_system(at) != ours || !info(at, 0, name, &c) || !(c.hFileInfo.ioFlAttrib & 0x10)) continue;
		at->dir = c.dirInfo.ioDrDirID;
		return true;
	}
	return false;
}

/* First the reference disk, then what is turned off here, then the other disks with the same Mac OS, then the System Folders
   that lie on a disk */
static Boolean healthy(const Item *it, Spec *found)
{
	CInfoPBRec like, c;
	Str63 name, folder;
	Place at, mine;
	u32 ours;
	short v, f = it->folder;
	BlockMoveData(it->name, name, it->name[0] + 1);
	if (it->lib < 0 && !it->as && it->ref < 0 && !info(&folders[ON][f], 0, name, &like)) return false;
	if (ref_vol && healthy_in(&ref_at[f], it, &like, found)) return true;
	if (folders[OFF][f].dir && healthy_in(&folders[OFF][f], it, &like, found)) return true;
	if (!info(&folders[ON][f], -1, folder, &c)) return false;	/* there, the folder has the name it has here: same Mac OS */
	if (FindFolder((short)0x8000, 'macs', false, &mine.vol, &mine.dir) || !(ours = which_system(&mine))) return false;
	for (v = 1; ; v++) {
		HParamBlockRec p;
		memset(&p, 0, sizeof(p));
		p.volumeParam.ioVolIndex = v;
		if (PBHGetVInfoSync(&p)) break;
		if (p.volumeParam.ioVRefNum == folders[ON][0].vol || !same_system(p.volumeParam.ioVRefNum, &p, ours, folder, &at)) continue;
		if (healthy_in(&at, it, &like, found)) return true;
	}
	if (nothers < 0) look_for_others(&mine, ours);
	for (v = 0; v < nothers; v++) {
		at = others[v];
		if (!info(&at, 0, folder, &c) || !(c.hFileInfo.ioFlAttrib & 0x10)) continue;
		at.dir = c.dirInfo.ioDrDirID;
		if (healthy_in(&at, it, &like, found)) return true;
	}
	return false;
}

/* The damaged one goes among those turned off, under a name that says it; back: "false" */
static OSErr damaged_away(const Item *it, Boolean away)
{
	const Place *on = &folders[ON][it->folder], *off = &folders[OFF][it->folder];
	Str63 name;
	OSErr err;
	const char *as = it->wrong == TOO_OLD ? SAY(" old", " vieux") : SAY(" damaged", " ab\224m\216");
	const short k = strlen(as), n = it->name[0] < 31 - k ? it->name[0] : 31 - k;
	BlockMoveData(it->name, name, n + 1);
	BlockMoveData(as, name + 1 + n, k);
	name[0] = n + k;
	if (!away) {
		if ((err = move(off, name, on)) == noErr) err = HRename(on->vol, on->dir, name, it->name);
		return err;
	}
	if ((err = HRename(on->vol, on->dir, it->name, name)) != noErr) return err;
	if ((err = move(on, name, off)) != noErr) HRename(on->vol, on->dir, name, it->name);
	return err;
}

/* The empty file of version 0.1 that Classic's Update replaces by Tiger's own */
static OSErr ask_tiger(short k)
{
	static const unsigned char vers[18] = "\0\0\0\016\0\020\200\0\0\0\0030.1\0030.1";
	static const unsigned char map[50] = "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
		"\0\034\0\062\0\0vers\0\0\0\012\0\001\377\377\0\0\0\0\0\0\0";
	const Place *on = &folders[ON][0];
	unsigned char b[256 + sizeof(vers) + sizeof(map)];
	long n = sizeof(b);
	short rn;
	OSErr err;
	Str63 name;
	memset(b, 0, sizeof(b));
	b[2] = 1; b[6] = 1; b[7] = sizeof(vers); b[11] = sizeof(vers); b[15] = sizeof(map);	/* where, and how long */
	memcpy(b + 256, vers, sizeof(vers));
	memcpy(b + 256 + sizeof(vers), map, sizeof(map));
	c2p(tigers[k].name, name);
	if ((err = HCreate(on->vol, on->dir, name, tigers[k].creator, tigers[k].type)) != noErr) return err;
	if ((err = HOpenRF(on->vol, on->dir, name, fsRdWrPerm, &rn)) == noErr) {
		err = FSWrite(rn, &n, b);
		if (FSClose(rn) && !err) err = ioErr;
	}
	if (err) HDelete(on->vol, on->dir, name);				/* the one just made */
	FlushVol(0, on->vol);
	return err;
}

static Boolean is_gl(short ref)								/* one of the five of OpenGL */
{
	short k;
	for (k = 0; k < 5; k++) if (ref >= 0 && !strcmp(reference[ref].name, lib_names[k])) return true;
	return false;
}

static void repair(void)
{
	short i, n = 0, left = 0, asked = 0, k, t;
	Boolean gl = true;
	nothers = -1;
	make_off_folders();
	for (i = 0; i < nitems; i++) {							/* OpenGL's older pieces: all together, or none; a mixture stops programs */
		Spec found;
		if (items[i].kind == DIFFERS && items[i].version && is_gl(items[i].ref) && (items[i].ticked <= 0 || !healthy(&items[i], &found))) gl = false;
	}
	for (i = 0; i < nitems; i++) {
		Item one = items[i];
		short last = one.lib;
		const Boolean instead = one.kind == DAMAGED || (one.kind == DIFFERS && one.version);	/* another is in its place */
		if (one.kind == DIFFERS ? one.ticked <= 0 : (one.kind != MISSING && one.kind != DAMAGED) || one.wrong == COMES) continue;
		if (one.kind == DIFFERS && !gl && is_gl(one.ref)) { left++; continue; }
		if (one.kind == MISSING && one.lib == 0 && !(lib_on & gl_all)) last = 4;	/* OpenGL: all its pieces, or none */
		for (k = one.lib; k <= last; k++) {
			Spec found;
			const Place *on = &folders[ON][one.folder];
			if (k >= 0 && k < 5 && !(gl_all >> k & 1)) continue;
			one.lib = k;
			if (!healthy(&one, &found)) {
				if ((t = tigers_own(k, one.name)) < 0 || (instead && damaged_away(&one, true)))
					left++;
				else if (ask_tiger(t) == noErr)
					asked++;
				else {
					if (instead) damaged_away(&one, false);
					left++;
				}
			} else if (instead && damaged_away(&one, true))
				left++;
			else if ((found.at.vol == on->vol && found.at.dir == folders[OFF][one.folder].dir ? move(&found.at, found.name, on) : copy(&found, on)) == noErr)
				n++;
			else {
				if (instead) damaged_away(&one, false);
				left++;
			}
		}
	}
	many(n, "repaired.", n < 2 ? "r\216par\216." : "r\216par\216s.");
	if (asked) {
		status[0] = 0;
		addn(status, asked);
		add(status, SAY(" will come from Tiger: restart Classic, click Update in its window.",
			asked < 2 ? " viendra de Tiger : red\216marrez Classic, cliquez Update dans sa fen\220tre." : " viendront de Tiger : red\216marrez Classic, cliquez Update dans sa fen\220tre."));
		if (left) add(status, SAY(" Then Repair again.", " Puis encore R\216parer."));
	} else if (left) {
		status[0] = 0;
		if (n) { addn(status, n); add(status, SAY(" repaired. ", n < 2 ? " r\216par\216. " : " r\216par\216s. ")); }
		add(status, SAY("For the rest: the reference disk, or a CD or a disk with a healthy Mac OS ", "Pour le reste : le disque de r\216f\216rence, ou un CD ou un disque avec un Mac OS "));
		addv(status, system_version);
		add(status, SAY(", then Repair.", " sain, puis R\216parer."));
	}
}

/* ------------------------------------------------------------ the window */

enum { LINE = 14, WIDE = 610, NAME = 38, REASON = 236, TOP = 48, FOOT = 72, BUTTON = 108 };
enum { SPACE = -1, ALL_WELL = -2, HEAD = -3 };				/* rows that are no file; HEAD - kind */

static short rows[MOST + 10], nrows, shown, first;			/* shown: how many fit; first: the one at the top */

static void text(short x, short y, const char *c) { MoveTo(x, y); DrawText((Ptr)c, 0, strlen(c)); }

static void head(char *s, short kind)						/* a group's title */
{
	static const char *const heads[][2] = { { "Missing", "Manque" }, { "Damaged or old", "Ab\224m\216 ou trop vieux" },
		{ "Not as on the healthy disk of our labs (no fault). Ticked: Repair brings it", "\203cart avec le disque sain de nos labos (pas un d\216faut). Coch\216 : R\216parer l'apporte" },
		{ "Not needed", "Inutile" }, { "Set aside by this program", "Mis de c\231t\216 par ce programme" } };
	add(s, heads[kind][french]);
	if (kind == NEEDLESS)
		add(s, here & CLASSIC ? SAY(" in Classic; a Mac started from this System Folder needs them",
			" dans Classic ; un Mac d\216marr\216 de ce Dossier Syst\217me en a besoin") : where);
}

static void words(char *s, const Item *it)					/* what is said of it */
{
	if (it->ref < 0) { add(s, it->why); return; }
	if (it->version >= reference[it->ref].version[ref_system]) {	/* (other_code) */
		addv(s, it->version); add(s, SAY(", but its code is not the one on ", ", mais son code n'est pas celui de ")); add(s, ref_disk);
		return;
	}
	if (it->version) { addv(s, it->version); add(s, SAY(" here, the reference is ", " ici, la r\216f\216rence est ")); }
	else add(s, SAY("not there; the reference is ", "absent ; la r\216f\216rence est "));
	addv(s, reference[it->ref].version[ref_system]);
}

static void row(short i)									/* the i-th one shown */
{
	const short y = TOP + i * LINE, r = first + i < nrows ? rows[first + i] : SPACE;
	Rect all;
	char s[200] = "";
	SetRect(&all, 13, y, WIDE - 29, y + LINE);
	EraseRect(&all);
	if (r <= HEAD) {
		TextFace(bold);
		head(s, HEAD - r);
		text(18, y + 10, s);
		TextFace(0);
	} else if (r == ALL_WELL)
		text(18, y + 10, ppc9 ? SAY("Nothing is missing, damaged or old.", "Rien ne manque, rien n'est ab\224m\216 ni trop vieux.")
			: SAY("Nothing is damaged; the few pieces looked for in Mac OS 8 are there.", "Rien n'est ab\224m\216 ; les quelques pi\217ces cherch\216es dans Mac OS 8 sont l\210."));
	else if (r >= 0) {
		const Item *it = &items[r];
		if (it->ticked >= 0) {
			Rect box;
			SetRect(&box, 22, y + 2, 32, y + 12);
			FrameRect(&box);
			if (it->ticked) {
				MoveTo(box.left, box.top); LineTo(box.right - 1, box.bottom - 1);
				MoveTo(box.right - 1, box.top); LineTo(box.left, box.bottom - 1);
			}
		}
		MoveTo(NAME, y + 10);
		DrawString(it->name);
		words(s, it);
		text(REASON, y + 10, s);
	}
}

static void draw(void)
{
	const Rect r = win->portRect;
	Rect list;
	char s[200] = "";
	short i;
	EraseRect(&r);
	TextFont(1); TextSize(10); TextFace(bold);
	add(s, "Mac OS "); addv(s, system_version); add(s, where);
	text(13, 18, s);
	TextFace(0);
	s[0] = 0;
	add(s, SAY("System Folder: ", "Dossier Syst\217me : ")); addn(s, nfiles[0]);
	add(s, SAY(" extensions and ", " extensions et ")); addn(s, nfiles[1]);
	add(s, SAY(" control panels, each one read.", " tableaux de bord, tous lus."));
	text(13, 34, s);
	SetRect(&list, 12, TOP - 1, WIDE - 28, TOP + shown * LINE + 1);
	FrameRect(&list);
	for (i = 0; i < shown; i++) row(i);
	text(13, r.bottom - FOOT + 22, status);
	DrawControls(win);
	if ((*button[SET_ASIDE])->contrlHilite != 255) {		/* the button of Return */
		Rect b = (*button[SET_ASIDE])->contrlRect;
		PenSize(3, 3);
		InsetRect(&b, -4, -4);
		FrameRoundRect(&b, 16, 16);
		PenNormal();
	}
}

static void show(void)										/* after a look: rows, size, buttons */
{
	/* In Classic the screen is Tiger's, and its Dock covers the bottom: 100 points more are left free
	   (Ptolemy-Ports' lab: at 1024 x 768 the buttons were under the Dock) */
	const short room = (qd.screenBits.bounds.bottom - (here == CLASSIC ? 190 : 90) - TOP - FOOT) / LINE;
	short i, k, high;
	nrows = 0;
	if (!count(MISSING) && !count(DAMAGED)) rows[nrows++] = ALL_WELL, rows[nrows++] = SPACE;
	for (k = 0; k < KINDS; k++) {
		if (!count(k)) continue;
		rows[nrows++] = HEAD - k;
		for (i = 0; i < nitems; i++) if (items[i].kind == k) rows[nrows++] = i;
		rows[nrows++] = SPACE;
	}
	nrows--;
	shown = nrows > room ? room : nrows < 6 ? 6 : nrows;
	if (first > nrows - shown) first = nrows > shown ? nrows - shown : 0;
	high = TOP + shown * LINE + FOOT;
	SizeWindow(win, WIDE, high, true);
	MoveControl(button[PUT_BACK], 13, high - 34);			/* what undoes stands apart, at the left */
	MoveControl(button[REPAIR], WIDE - 17 - 2 * BUTTON - 16, high - 34);
	MoveControl(button[SET_ASIDE], WIDE - 17 - BUTTON, high - 34);
	MoveControl(bar, WIDE - 28, TOP - 1);
	SizeControl(bar, 16, shown * LINE + 2);
	SetControlMaximum(bar, nrows > shown ? nrows - shown : 0);
	SetControlValue(bar, first);
	HiliteControl(button[PUT_BACK], count(ASIDE) ? 0 : 255);
	HiliteControl(button[REPAIR], to_repair() ? 0 : 255);
	HiliteControl(button[SET_ASIDE], ticked() ? 0 : 255);
	InvalRect(&win->portRect);
}

static void scroll_to(short to)
{
	short i;
	if (to > nrows - shown) to = nrows - shown;
	if (to < 0) to = 0;
	if (to == first) return;
	first = to;
	SetControlValue(bar, first);
	for (i = 0; i < shown; i++) row(i);
}

static pascal void scrolls(ControlHandle c, short part)
{
	scroll_to(first + (part == 20 ? -1 : part == 21 ? 1 : part == 22 ? 1 - shown : part == 23 ? shown - 1 : 0));
}

static void press(short which)
{
	if ((*button[which])->contrlHilite == 255) return;
	SetCursor(*GetCursor(4 /* watch */));
	if (which == SET_ASIDE) set_aside();
	else if (which == PUT_BACK) put_back();
	else repair();
	look();
	show();
	InitCursor();
}

/* ------------------------------------------------------------ the report: plain letters, for a mail or a file */

enum { REPORT = 30000 };

static void four(char *s, OSType t)							/* a type or a creator; a byte that is no plain letter: a dot */
{
	char c[5];
	short i;
	for (i = 0; i < 4; i++) { c[i] = t >> (24 - 8 * i); if (c[i] < ' ' || c[i] > '~') c[i] = '.'; }
	c[4] = 0;
	add(s, c);
}

static void put(char *t, const char *c)						/* what does not fit is left out */
{
	const char *p;
	char *e = t + strlen(t);
	for (p = c; *p && e < t + REPORT - 2; p++) {
		const char l = (unsigned char)*p < 0x80 ? *p : plain(*p);
		if (l) *e++ = l;
	}
	*e = 0;
}

/* The window's words; "whole": then every file seen, with its type, creator and version */
static char *report(Boolean whole_folder)
{
	char *t = (char *)NewPtrClear(REPORT), s[200];
	short i, k, f, on;
	if (!t) return 0;
	s[0] = 0; add(s, "System Folder Cleaner 6\rMac OS "); addv(s, system_version); add(s, where); add(s, "\r"); put(t, s);
	put(t, SAY("x: ticked, o: not\r", "x : coch\216, o : non coch\216\r"));
	for (k = 0; k < KINDS; k++) {
		if (!count(k)) continue;
		s[0] = 0; add(s, "\r"); head(s, k); add(s, "\r"); put(t, s);
		for (i = 0; i < nitems; i++)
			if (items[i].kind == k) {
				s[0] = 0; add(s, items[i].ticked > 0 ? "  x " : items[i].ticked ? "    " : "  o "); addp(s, items[i].name);
				if (*items[i].why || items[i].ref >= 0) { add(s, ": "); words(s, &items[i]); }
				add(s, "\r"); put(t, s);
			}
	}
	if (*status) { put(t, "\r"); put(t, status); put(t, "\r"); }
	put(t, ref_system >= 0 ? SAY("\rReference: the healthy disks of our labs, 28 Dec 2026.\r", "\rR\216f\216rence : les disques sains de nos labos, 28 d\216c. 2026.\r")
		: SAY("\rNo reference for this Mac OS: 8.1, 9.0.4 and 9.2.2 have one.\r", "\rPas de r\216f\216rence pour ce Mac OS : 8.1, 9.0.4 et 9.2.2 en ont une.\r"));
	if (ref_vol) { s[0] = 0; add(s, SAY("Compared with the disk ", "Compar\216 au disque ")); add(s, ref_disk); add(s, ".\r"); put(t, s); }
	for (on = ON; on <= OFF && whole_folder; on++)
		for (f = 0; f < 2; f++) {
			CInfoPBRec c;
			Str63 name;
			Whole w;
			put(t, on == OFF ? "\rTurned off: " : "\r"); put(t, folder_names[f]); put(t, "\r");
			for (i = 1; folders[on][f].dir && info(&folders[on][f], i, name, &c); i++) {
				if (c.hFileInfo.ioFlAttrib & 0x10) continue;
				s[0] = 0; add(s, "  "); addp(s, name); add(s, "  ");
				four(s, c.hFileInfo.ioFlFndrInfo.fdType); add(s, "/"); four(s, c.hFileInfo.ioFlFndrInfo.fdCreator);
				if (judge(&folders[on][f], name, &c, &w) && w.version) { add(s, "  "); addv(s, w.version); }
				add(s, "  "); addn(s, (c.hFileInfo.ioFlLgLen + c.hFileInfo.ioFlRLgLen + 1023) / 1024); add(s, "K\r");
				put(t, s);
			}
		}
	return t;
}

static void copy_report(void)								/* Edit > Copy */
{
	char *t = report(false);
	if (!t) return;
	ZeroScrap();
	PutScrap(strlen(t), 'TEXT', t);
	DisposePtr(t);
}

/* File > Save Report: in the folder "debug" of a shared folder, else on the desktop */
static void save_report(void)
{
	Place at = { 0, 0 };
	Str63 name;
	Str255 volume;
	unsigned long now;
	DateTimeRec d;
	short v, rn, i;
	long n;
	char *t;
	OSErr err = memFullErr;
	SetCursor(*GetCursor(4));
	for (v = 1; !at.dir; v++) {
		HParamBlockRec p;
		CInfoPBRec c;
		Place root;
		memset(&p, 0, sizeof(p));
		p.volumeParam.ioVolIndex = v; p.volumeParam.ioNamePtr = volume;
		if (PBHGetVInfoSync(&p)) break;
		root.vol = p.volumeParam.ioVRefNum; root.dir = 2;
		c2p("debug", name);
		if (info(&root, 0, name, &c) && (c.hFileInfo.ioFlAttrib & 0x10)) at.vol = root.vol, at.dir = c.dirInfo.ioDrDirID;
	}
	if (!at.dir) FindFolder((short)0x8000, 'desk', true, &at.vol, &at.dir), volume[0] = 0;
	GetDateTime(&now); SecondsToDate(now, &d);
	c2p("Cleaner-MMDDHHMM.txt", name);
	{
		const short part[4] = { d.month, d.day, d.hour, d.minute };
		for (i = 0; i < 4; i++) name[9 + 2 * i] = '0' + part[i] / 10, name[10 + 2 * i] = '0' + part[i] % 10;
	}
	if ((t = report(true)) != 0) {
		n = strlen(t);
		HDelete(at.vol, at.dir, name);
		if ((err = HCreate(at.vol, at.dir, name, 'ttxt', 'TEXT')) == noErr && (err = HOpen(at.vol, at.dir, name, fsRdWrPerm, &rn)) == noErr) {
			err = FSWrite(rn, &n, t);
			FSClose(rn);
		}
		FlushVol(0, at.vol);
		DisposePtr(t);
	}
	status[0] = 0;
	if (err) { add(status, SAY("The report could not be written (error ", "Le compte rendu n'a pas pu \220tre \216crit (erreur ")); addn(status, err); add(status, ")."); }
	else {
		add(status, SAY("Report: ", "Compte rendu : ")); addp(status, name);
		if (volume[0]) { add(status, SAY(", in the folder debug of ", ", dans le dossier debug de ")); addp(status, volume); add(status, "."); }
		else add(status, SAY(", on the desktop.", ", sur le bureau."));
	}
	InvalRect(&win->portRect);
	InitCursor();
}

static void about(void)
{
	Str255 a, b;
	c2p(SAY("For Mac OS in ShapeShiftShaver, Basilisk II and Classic. It deletes nothing.",
			"Pour Mac OS dans ShapeShiftShaver, Basilisk II et Classic. Il n'efface rien."), a);
	c2p(SAY("Alexandre Lollini, 2026, with Claude. Free software, GNU GPL 2 or later.",
			"Alexandre Lollini, 2026, avec Claude. Logiciel libre, GNU GPL 2 ou suivantes."), b);
	ParamText(a, b, "\p", "\p");
	Alert(128, 0);
}

static void speak(void), spoken(Boolean write), machine(void);
static void menu(long choice)
{
	const short m = choice >> 16, i = choice & 0xffff;
	if (m == 128 && i == 1) about();
	else if (m == 128) { Str255 n; GetMenuItemText(GetMenuHandle(128), i, n); OpenDeskAcc(n); }
	else if (m == 129 && i == 1) save_report();
	else if (m == 129) done = true;
	else if (m == 130 && i == 4) copy_report();
	else if (m == 131 && i - 1 != french) {
		french = i - 1;
		spoken(true);
		SetCursor(*GetCursor(4));
		machine(); speak(); look(); show();
		SetPort(win); InvalRect(&win->portRect);
		InitCursor();
	}
	HiliteMenu(0);
}

static pascal OSErr quit_event(const AppleEvent *e, AppleEvent *reply, long ref) { done = true; return noErr; }
static pascal OSErr other_event(const AppleEvent *e, AppleEvent *reply, long ref) { return noErr; }

/* The language: English, unless French was chosen in the Language menu. One letter in a small file of the Preferences
   folder; if it cannot be written, the choice holds until Quit. */
static void spoken(Boolean write)
{
	Place p;
	short rn;
	long n = 1;
	char c = french ? 'F' : 'E';
	Str63 name;
	c2p("System Folder Cleaner language", name);
	if (FindFolder((short)0x8000, 'pref', write, &p.vol, &p.dir)) return;
	if (write) HCreate(p.vol, p.dir, name, 'SSfc', 'pref');	/* (it may be there already) */
	if (HOpen(p.vol, p.dir, name, write ? fsRdWrPerm : fsRdPerm, &rn)) return;
	if (write) FSWrite(rn, &n, &c), FlushVol(0, p.vol);
	else if (!FSRead(rn, &n, &c)) french = c == 'F';
	FSClose(rn);
}

static void machine(void)									/* where are we? */
{
	long r = GetScriptManagerVariable(40 /* smRegionCode */);
	french_mac = r == 1 || r == 6 || r == 11 || r == 18 || r == 98;	/* France, Belgium, Canada, Switzerland */
	where[0] = 0;
#ifdef FRENCH
	french = 1;												/* (lab) */
#endif
	if (!Gestalt('SSSi', &r) && r) {						/* ShapeShiftShaver and our Basilisk II: a line that begins with their name */
		const char *s = (const char *)r;
		short i;
		add(where, SAY(" in ", " dans "));
		for (i = 0; s[i] && !(s[i] == ' ' && s[i + 1] == ';') && i < 40; i++) ;
		strncat(where, s, i);
		here = !memcmp(s, "ShapeShift", 10) ? SSS : !memcmp(s, "Basilisk", 8) ? BASILISK : 0;
	} else if (!Gestalt('bbox', &r) && (r & 1))
		here = CLASSIC, add(where, SAY(" in Classic", " dans Classic"));
	else
		add(where, SAY(", on a Mac this program does not know: no driver is called needless",
			", sur un Mac inconnu de ce programme : aucun pilote n'y est dit inutile"));
#ifdef PRETEND												/* (lab: the list for another machine) */
	here = PRETEND;
#endif
	system_version = !Gestalt('sysv', &r) ? r : 0;
	ref_system = reference_of(system_version);
	ppc9 = !Gestalt('sysa', &r) && r == 2 && system_version >= 0x0900;
	m68k = !Gestalt('sysa', &r) && r == 1;
}

static const char *titles[3];									/* the buttons' */

/* The menus and the buttons, in the language chosen; again at each change */
static void speak(void)
{
	MenuHandle m;
	short i;
	for (i = 128; i <= 131; i++) if ((m = GetMenuHandle(i)) != 0) { DeleteMenu(i); DisposeMenu(m); }
	titles[PUT_BACK] = SAY("Put Back", "Remettre"); titles[REPAIR] = SAY("Repair", "R\216parer"); titles[SET_ASIDE] = SAY("Set Aside", "Mettre de c\231t\216");
	m = NewMenu(128, "\001\024");
	AppendMenu(m, french ? "\p\310 propos de System Folder Cleaner\311;(-" : "\pAbout System Folder Cleaner\311;(-");
	AppendResMenu(m, 'DRVR'); InsertMenu(m, 0);
	m = NewMenu(129, french ? "\pFichier" : "\pFile");
	AppendMenu(m, french ? "\pEnregistrer le compte rendu/S;(-;Fermer/W;Quitter/Q" : "\pSave Report/S;(-;Close/W;Quit/Q"); InsertMenu(m, 0);
	m = NewMenu(130, french ? "\p\203dition" : "\pEdit");
	AppendMenu(m, french ? "\p(Annuler/Z;(-;(Couper/X;Copier/C;(Coller/V" : "\p(Undo/Z;(-;(Cut/X;Copy/C;(Paste/V"); InsertMenu(m, 0);
	m = NewMenu(131, french ? "\pLangue" : "\pLanguage");
	AppendMenu(m, "\pEnglish;Fran\215ais"); InsertMenu(m, 0);
	CheckItem(m, french + 1, true);
	DrawMenuBar();
	if (win) for (i = 0; i < 3; i++) { Str31 t; c2p(titles[i], t); SetControlTitle(button[i], t); }
}

int main(void)
{
	static const RGBColor grey = { 0xdddd, 0xdddd, 0xdddd };
	Rect r;
	short f, i;
	InitGraf(&qd.thePort); InitFonts(); InitWindows(); InitMenus(); TEInit(); InitDialogs(0); InitCursor();
	spoken(false);
	machine();
	speak();
	AEInstallEventHandler('aevt', 'quit', NewAEEventHandlerUPP(quit_event), 0, false);
	AEInstallEventHandler('aevt', 'oapp', NewAEEventHandlerUPP(other_event), 0, false);
	for (i = 0; i < 2; i++)
		for (f = 0; f < 2; f++)
			if (FindFolder((short)0x8000, folder_types[i][f], false, &folders[i][f].vol, &folders[i][f].dir)) folders[i][f].dir = 0;
	SetRect(&r, 0, 0, WIDE, 200);
	OffsetRect(&r, (qd.screenBits.bounds.right - WIDE) / 2, 50);
	win = NewCWindow(0, &r, "\pSystem Folder Cleaner", false, noGrowDocProc, (WindowPtr)-1, true, 0);
	SetPort(win);
	RGBBackColor((RGBColor *)&grey);
	for (i = 0; i < 3; i++) {
		Str31 t;
		c2p(titles[i], t);
		SetRect(&r, 0, 0, BUTTON, 20);
		button[i] = NewControl(win, &r, t, true, 0, 0, 1, pushButProc, 0);
	}
	SetRect(&r, 0, 0, 16, 100);
	bar = NewControl(win, &r, "\p", true, 0, 0, 0, scrollBarProc, 0);
	SetCursor(*GetCursor(4));
	look();
	show();
	ShowWindow(win);
	InitCursor();
	while (!done) {
		EventRecord e;
		WindowPtr w;
		if (!WaitNextEvent(everyEvent, &e, 60, 0)) continue;
		SetPort(win);										/* a patch of the system may leave another (ShapeShiftShaver's lab) */
		switch (e.what) {
		case mouseDown:
			switch (FindWindow(e.where, &w)) {
			case inMenuBar: menu(MenuSelect(e.where)); break;
			case inSysWindow: SystemClick(&e, w); break;
			case inDrag: { Rect all = qd.screenBits.bounds; DragWindow(w, e.where, &all); break; }
			case inGoAway: if (TrackGoAway(w, e.where)) done = true; break;
			case inContent:
				if (w != FrontWindow()) SelectWindow(w);	/* the first click only brings it to the front */
				else {
					ControlHandle c;
					Point at = e.where;
					short part;
					GlobalToLocal(&at);
					part = FindControl(at, w, &c);
					if (part && c == bar && part == 129 /* the thumb */) {
						TrackControl(c, at, 0);
						i = GetControlValue(bar);
						scroll_to(i);
					} else if (part && c == bar)
						TrackControl(c, at, NewControlActionProc(scrolls));
					else if (part) {
						if (TrackControl(c, at, 0))
							for (i = 0; i < 3; i++) if (c == button[i]) press(i);
					} else if (at.h > 12 && at.h < WIDE - 28 && at.v >= TOP && (i = (at.v - TOP) / LINE) < shown
							&& first + i < nrows && rows[first + i] >= 0 && items[rows[first + i]].ticked >= 0) {	/* a line with a box */
						items[rows[first + i]].ticked ^= 1;
						row(i);
						if (((*button[SET_ASIDE])->contrlHilite != 255) != (ticked() > 0) || ((*button[REPAIR])->contrlHilite != 255) != (to_repair() > 0)) show();
					}
				}
			}
			break;
		case keyDown:
		case autoKey: {
			const char k = e.message & 255;
			if (e.modifiers & cmdKey) { if (k == '.') done = true; else if (e.what == keyDown) menu(MenuKey(k)); }
			else if ((k == '\r' || k == 3) && e.what == keyDown) press(SET_ASIDE);
			else if (k == 27) done = true;
			else if (k == 30 || k == 31) scroll_to(first + (k == 30 ? -1 : 1));		/* the arrows */
			else if (k == 11 || k == 12) scroll_to(first + (k == 11 ? 1 - shown : shown - 1));	/* page up, page down */
			break; }
		case updateEvt:
			BeginUpdate(win); draw(); EndUpdate(win); break;
		case activateEvt:
			break;
		case kHighLevelEvent:
			AEProcessAppleEvent(&e); break;
		}
	}
	return 0;
}
