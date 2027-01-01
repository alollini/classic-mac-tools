/*
 *  virus.h - the marks of the old viruses of the Mac (before Mac OS X)
 *
 *  classic-mac-tools (C) 2026-2027 Alexandre Lollini (alollini) and contributors
 *  GPL 2 or later (see COPYING)
 *
 *  One list, read by System Folder Cleaner and by outils/inventaire.py (which reads
 *  the lines { ... } below as they are). NOT an antivirus: it knows a mark, it does
 *  not know how to cure, and "no mark" is no promise. Nothing is ever removed for it.
 *
 *  A mark is a resource: its type, its number, its size, and bytes inside. Bytes:
 *  hexadecimal; #n: n bytes of any kind (n: one hexadecimal digit); *: any number
 *  of them; @nn in front: exactly at that place. A name that ends with "?": a mark
 *  that a healthy file could carry too.
 *
 *  Where they come from: Virus Bulletin, October 1990 (sizes) and February, April,
 *  August 1992 (strings); Spafford and others, Purdue, 1989; CIAC-2301, May 1998
 *  (SAM's and VirusDetective's strings); J. Dalgliesh's Agax pages (SevenDust,
 *  CODE 9811); D. Harley's Mac virus FAQ (AutoStart 9805).
 *  NOT HERE, no sure mark found: T4, CODE 1, CODE 32, INIT-M, INIT 9403, MBDF B,
 *  Merry Xmas (HyperCard stacks), Word and Excel macros. Frankie: only on Ataris.
 */
#ifndef VIRUS_H
#define VIRUS_H

enum { ANY = -32768 };						/* whatever its number */

typedef struct { const char *name, *type; short id; int low, high; const char *bytes, *file; } Mark;	/* file: only in files of this type; "": in all */
static const Mark marks[] = {
	{ "nVIR", "nVIR", ANY, 0, 65535, "", "" },				/* 1987; then its copies, a type of their own */
	{ "nVIR (Hpat)", "Hpat", ANY, 0, 65535, "", "" },
	{ "nVIR (MEV#)", "MEV#", ANY, 0, 65535, "", "" },
	{ "nVIR (nFLU)", "nFLU", ANY, 0, 65535, "", "" },
	{ "nVIR (nCAM)", "nCAM", ANY, 0, 65535, "", "" },
	{ "nVIR (Jude)", "Jude", ANY, 0, 65535, "", "" },
	{ "nVIR (kOOL)", "kOOL", ANY, 0, 65535, "", "" },
	{ "nVIR (MODM)", "MODM", ANY, 0, 65535, "", "" },
	{ "nVIR (AIDS)", "AIDS", ANY, 0, 65535, "", "" },
	{ "nVIR", "CODE", ANY, 300, 800, "2F3A#F00#C80#B00", "" },
	{ "nVIR", "INIT", 32, 300, 800, "2F3A#F00#C80#B00", "" },
	{ "Scores", "atpl", 128, 2410, 2410, "", "" },
	{ "Scores", "DATA", -4001, 7026, 7026, "", "" },
	{ "Scores", "CODE", ANY, 7026, 7026, "", "" },
	{ "Scores", "INIT", 6, 772, 772, "", "" },
	{ "Scores", "INIT", 10, 1020, 1020, "", "" },
	{ "Scores", "INIT", 17, 480, 480, "", "" },
	{ "INIT 29", "INIT", 29, 712, 712, "", "" },
	{ "INIT 29", "CODE", ANY, 600, 800, "41FA#92E#797", "" },
	{ "Peace", "INIT", 6, 1832, 1832, "", "" },
	{ "Peace", "INIT", 6, 1908, 1908, "", "" },
	{ "ANTI", "CODE", 1, 0, 65535, "000A317CFFFF000CA033303C0997A146", "" },
	{ "ZUC", "CODE", 1, 0, 65535, "4E56FF74A03641FA04D25290", "" },
	{ "ZUC", "CODE", 1, 0, 65535, "7002A2604E752014A0552240", "" },
	{ "WDEF", "WDEF", 0, 1836, 1836, "", "" },				/* in the invisible "Desktop" file, as CDEF */
	{ "CDEF", "CDEF", 1, 510, 510, "45463F3C0001487A0046A9AB", "" },
	{ "MDEF A", "MDEF", 0, 314, 314, "2F3C434F44454267A9A0", "" },
	{ "MDEF B", "MDEF", 0, 532, 532, "2F3C4D4445464267487A", "" },
	{ "MDEF C", "MDEF", 0, 556, 556, "4D4445464267487A005EA9AB", "" },
	{ "MDEF D", "MDEF", 8375, 506, 506, "", "" },
	{ "MBDF", "MBDF", 0, 630, 630, "", "" },
	{ "INIT 1984", "INIT", ANY, 0, 4500, "494E#EA994*4954#8A9AB", "" },
	{ "CODE 252", "CODE", ANY, 0, 1200, "2F2C#23F3C#2A9A0*3F3C#24878#2A9AB", "" },
	{ "CODE 252 ?", "INIT", 34, 0, 1200, "2F2C#23F3C#2A9A0", "" },
	{ "INIT 17 ?", "INIT", 17, 0, 65535, "", "APPL" },
	{ "ChinaTalk", "INIT", 0, 13392, 13392, "", "" },
	{ "SevenDust", "MDEF", ANY, 0, 8000, "@074A53", "" },
	{ "SevenDust ?", "MDEF", 666, 0, 8000, "", "" },
	{ "CODE 9811 ?", "TEXT", 8650, 0, 65535, "", "APPL" },
};
enum { MARKS = sizeof(marks) / sizeof(marks[0]) };

/* Files that are the thing itself: a name, and a type; first: 1, a name that begins with an invisible sign */
typedef struct { const char *name, *title, *file; short first; } Thing;
static const Thing things[] = {
	{ "AutoStart 9805", "Desktop Print Spooler", "appe", 0 },
	{ "AutoStart 9805", "Desktop Printr Spooler", "appe", 0 },
	{ "AutoStart 9805", "DELDesktop Print Spooler", "appe", 0 },
	{ "AutoStart 9805", "DB", "APPL", 0 },
	{ "AutoStart 9805", "BD", "APPL", 0 },
	{ "AutoStart 9805", "DELDB", "APPL", 0 },
	{ "SevenDust", "Graphics Accelerator", "", 1 },
	{ "SevenDust", "666", "", 1 },
};
enum { THINGS = sizeof(things) / sizeof(things[0]) };

static int mark_hex(char c) { return c <= '9' ? c - '0' : c - 'A' + 10; }

/* The bytes of a mark in b, from place i; 1: there */
static int mark_here(const char *p, const unsigned char *b, unsigned int n, unsigned int i)
{
	for (; *p; p += 2) {
		if (*p == '*') {
			for (; i < n; i++)
				if (mark_here(p + 1, b, n, i)) return 1;
			return 0;
		}
		if (*p == '#') i += mark_hex(p[1]);
		else if (i >= n || b[i++] != (mark_hex(p[0]) << 4 | mark_hex(p[1]))) return 0;
	}
	return i <= n;
}

static int mark_bytes(const char *p, const unsigned char *b, unsigned int n)
{
	unsigned int i;
	if (*p == '@') return mark_here(p + 3, b, n, mark_hex(p[1]) << 4 | mark_hex(p[2]));
	for (i = 0; i < n; i++)
		if (mark_here(p, b, n, i)) return 1;
	return !*p;
}

/* Could this resource carry the k-th mark, before its bytes are read? file: the file's type, 4 letters */
static int mark_like(int k, const unsigned char *type, short id, unsigned int size, const char *file)
{
	const Mark *m = &marks[k];
	return !memcmp(type, m->type, 4) && (m->id == ANY || m->id == id) && size >= (unsigned int)m->low && size <= (unsigned int)m->high
		&& (!*m->file || !memcmp(file, m->file, 4));
}

/* A file that is itself the worm, by its name (Pascal) and its type: its number in things, or -1 */
static int mark_name(const unsigned char *name, const char *file)
{
	int k;
	for (k = 0; k < THINGS; k++) {
		const Thing *t = &things[k];
		const unsigned int n = (unsigned int)strlen(t->title);
		if ((!*t->file || !memcmp(file, t->file, 4)) && name[0] == n + t->first && (!t->first || name[1] < 32) && !memcmp(name + 1 + t->first, t->title, n))
			return k;
	}
	return -1;
}

#endif
