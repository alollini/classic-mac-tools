/*
 *  reference.h - the version of each piece of Mac OS that our labs found good
 *
 *  classic-mac-tools (C) 2026 Alexandre Lollini (alollini) and contributors
 *  GPL 2 or later (see COPYING)
 *
 *  Asked by Alex, 29 Dec 2026: each piece of a System Folder of Mac OS 8.1, 9.0.4
 *  or 9.2.2 on the last version or on one found good, and what is not there to be
 *  had again. Read on healthy disks where everything works: 8.1 (French, 68k) and
 *  9.0.4, ShapeShiftShaver's lab, 28 Dec 2026; 9.2.2 in Classic, Ptolemy-Ports'
 *  lab, 28 Dec, completed on Alex's own on the 29th. Facts only: names, versions.
 *  The one list of the three System Folders (ORCHESTRE 008): the cleaner compiles the table, outils/inventaire.py reads it all.
 *  A newer one is never blamed; an older one is a difference, not a fault: Mac OS
 *  works with it. (What does break something is in cleaner.c, "least".)
 *  Left out: drivers of real parts, what others than Apple made. No reference for
 *  8.5, 8.6, 9.1: no healthy disk of these was read.
 *  A piece is known by its type and creator; where several share them, or where the
 *  creator is not sure, by its name too (English|French, as in known.h).
 *  Plain C, no Mac header; needs known.h. Names shown: MacRoman.
 */

#ifndef REFERENCE_H
#define REFERENCE_H

enum { PANEL = 1, ONLY_68K = 2, ONLY_PPC = 4, ONLY_CLASSIC = 8 };

static const struct {
	short is;
	const char *type_creator;					/* 8 letters; 4: the type alone; 0: any */
	const char *names;							/* the whole name, plain; 0: the letters are enough */
	const char *name, *nom;						/* to show; nom 0: the same in French, or not known */
	unsigned short version[3];					/* 8.1, 9.0.4, 9.2.2; 0x0178 is 1.7.8; 0: no reference */
} reference[] = {
	{ ONLY_68K, "INITcfm8", 0, "CFM-68K Runtime Enabler", 0, { 0x0400, 0, 0 } },
	{ 0, "INITappr", 0, "Appearance Extension", "Extension apparence", { 0x0101, 0, 0 } },
	{ 0, "INITreno", 0, "Apple Guide", 0, { 0x0221, 0, 0x0254 } },
	{ 0, "INITascr", 0, "AppleScript", 0, { 0x0112, 0, 0 } },
	{ 0, "thngascr", 0, "AppleScript", 0, { 0, 0x0140, 0x0183 } },
	{ 0, "shlbcfmg", "applescriptlib", "AppleScriptLib", 0, { 0x0122, 0x0110, 0 } },
	{ 0, "RDEVafpt", 0, "AppleShare", 0, { 0x0374, 0x0386, 0x0394 } },
	{ 0, "appeapsw", 0, "Application Switcher", 0, { 0, 0x0100, 0x0100 } },
	{ 0, "INITcbon", 0, "CarbonLib", 0, { 0, 0x0160, 0x0161 } },
	{ ONLY_CLASSIC, "shlbrvgl", 0, "Classic RAVE", 0, { 0, 0, 0x0181 } },
	{ 0, "INITcpmg", 0, "Color Picker", "Nuancier", { 0x0211, 0x0211, 0x0211 } },
	{ 0, "INITsync", 0, "ColorSync Extension", "ColorSync", { 0x0212, 0, 0 } },
	{ 0, "appeSync", 0, "ColorSync Extension", "ColorSync", { 0, 0, 0x0304 } },
	{ 0, "INITcmnu", 0, "Contextual Menu Extension", "Extension menus contextuels", { 0x0101, 0x0102, 0x0102 } },
	{ 0, "shlbCSca", 0, "Default Calibrator", 0, { 0, 0, 0x0304 } },
	{ 0, 0, "desktop printer menu", "Desktop Printer Menu", 0, { 0, 0, 0x0221 } },
	{ 0, "appedtps", 0, "Desktop Printer Spooler", 0, { 0x0210, 0x0221, 0x0221 } },
	{ 0, "APPLprmt", "desktop printmonitor|service printmonitor", "Desktop PrintMonitor", "Service PrintMonitor", { 0x0210, 0x0221, 0x0221 } },
	{ 0, "shlbnslp", "dnsplugin", "DNSPlugin", 0, { 0, 0x0110, 0x0113 } },
	{ 0, "shlb", "drawsprocketlib", "DrawSprocketLib", 0, { 0, 0x0172, 0x0178 } },
	{ 0, "INIThhgg", 0, "File Sharing Extension", "Extension partage de fichiers", { 0x0762, 0x0765, 0x0768 } },
	{ 0, "shlb", "file sharing library|biblio. partage de fichiers", "File Sharing Library", "Biblio. partage de fichiers", { 0x0800, 0x0900, 0x0902 } },
	{ 0, "INITffEx", 0, "Find File Extension", 0, { 0, 0x0111, 0 } },
	{ 0, "appessrv", 0, "Folder Actions", 0, { 0, 0x0140, 0x0160 } },
	{ 0, "appefns ", 0, "FontSync Extension", 0, { 0, 0x0100, 0x0200 } },
	{ 0, "INITufox", 0, "Foreign File Access", "Traducteur CD", { 0x0520, 0x0531, 0 } },
	{ 0, "thngufox", "audio cd access|acces cd audio", "Audio CD Access", "Acc\217s CD audio", { 0x0510, 0x0520, 0 } },
	{ 0, "thngufox", "high sierra file access|acces high sierra", "High Sierra File Access", "Acc\217s High Sierra", { 0x0520, 0x0530, 0 } },
	{ 0, "thngufox", "iso 9660 file access|acces iso 9660", "ISO 9660 File Access", "Acc\217s ISO 9660", { 0x0520, 0x0530, 0 } },
	{ 0, "thngufox", "apple photo access|acces photo cd", "Apple Photo Access", "Acc\217s Photo CD", { 0x0520, 0x0530, 0x0533 } },
	{ 0, "thnglino", 0, "Heidelberg CMM", 0, { 0, 0x0300, 0x0301 } },
	{ 0, 0, "htmlrenderinglib", "HTMLRenderingLib", 0, { 0, 0x0100, 0x0104 } },
	{ ONLY_CLASSIC, "shlbinsp", "inputsprocket classic", "InputSprocket Classic", 0, { 0, 0, 0x0190 } },
	{ 0, "shlbinsp", "inputsprocket extension", "InputSprocket Extension", 0, { 0, 0x0172, 0x0173 } },
	{ 0, "shlbINTA", 0, "Internet Access", "Acc\217s Internet", { 0x0101, 0x0133, 0 } },
	{ 0, "thngICAp", 0, "Internet Config Extension", 0, { 0x0140, 0x0205, 0x0207 } },
	{ 0, "PRERvgrd", 0, "LaserWriter 8", 0, { 0x0851, 0x0870, 0x0873 } },
	{ 0, "shlbvgrd", 0, "PrintingLib", 0, { 0x0851, 0x0870, 0x0873 } },
	{ 0, "shlbldap", 0, "LDAP Client Library", 0, { 0, 0x0100, 0 } },
	{ 0, "shlbnslp", "ldapplugin", "LDAPPlugin", 0, { 0, 0x0110, 0 } },
	{ 0, "shlbnslp", "nbp plugin", "NBP Plugin", 0, { 0, 0x0110, 0 } },
	{ 0, "shlbnslp", "slpplugin", "SLPPlugin", 0, { 0, 0x0110, 0 } },
	{ 0, "shlbnsl ", 0, "NSL UI Library", 0, { 0, 0x0110, 0 } },
	{ 0, "shlb", "netsprocketlib", "NetSprocketLib", 0, { 0, 0x0171, 0x0171 } },
	{ 0, "shlbntex", 0, "Network Setup Extension", 0, { 0, 0x0111, 0x0133 } },
	{ 0, "shlbcfmg", "objectsupportlib", "ObjectSupportLib", 0, { 0x0120, 0, 0 } },
	{ 0, "otslotan", 0, "Open Transport", 0, { 0, 0x0261, 0x0283 } },
	{ 0, "librOMGR", "open transport aslm modules", "Open Transport ASLM Modules", 0, { 0, 0x0261, 0x0283 } },
	{ ONLY_68K, "librOMGR", "open transport library", "Open Transport Library", 0, { 0x0130, 0, 0 } },
	{ ONLY_68K, "librOMGR", "open tpt internet library", "Open Tpt Internet Library", 0, { 0x0130, 0, 0 } },
	{ ONLY_68K, "librOMGR", "open tpt appletalk library", "Open Tpt AppleTalk Library", 0, { 0x0130, 0, 0 } },
	{ 0, "shlbotan", "opentransportlib", "OpenTransportLib", 0, { 0x0130, 0, 0 } },
	{ 0, "shlbotan", "opentptinternetlib", "OpenTptInternetLib", 0, { 0x0130, 0, 0 } },
	{ 0, "shlbotan", "opentptappletalklib", "OpenTptAppleTalkLib", 0, { 0x0130, 0, 0 } },
	{ 0, "shlbopgl", 0, "OpenGLLibrary", 0, { 0, 0x0113, 0x0125 } },
	{ 0, "shlbgli1", "openglengine", "OpenGLEngine", 0, { 0, 0x0113, 0x0124 } },
	{ 0, "shlbglm1", 0, "OpenGLMemory", 0, { 0, 0x0113, 0x0124 } },
	{ 0, "shlbgld1", "openglrenderer", "OpenGLRenderer", 0, { 0, 0x0113, 0x0124 } },
	{ 0, "shlbglu1", 0, "OpenGLUtility", 0, { 0, 0x0113, 0x0124 } },
	{ 0, "APPLprmt", "printmonitor", "PrintMonitor", 0, { 0x0712, 0x0712, 0x0714 } },
	{ 0, "INITQD3D", 0, "QuickDraw\252 3D", 0, { 0, 0x0160, 0x0160 } },
	{ 0, "shlbQ3XT", "quickdraw 3d ir", "QuickDraw\252 3D IR", 0, { 0, 0x0160, 0x0160 } },
	{ 0, "shlbQ3XT", "qd3dcustomelements", "QD3DCustomElements", 0, { 0, 0x0160, 0x0160 } },
	{ 0, "shlbQD3D", "quickdraw 3d rave", "QuickDraw\252 3D RAVE", 0, { 0, 0x0160, 0x0181 } },
	{ 0, "shlbQD3D", "quickdraw 3d viewer", "QuickDraw\252 3D Viewer", 0, { 0, 0x0160, 0x0160 } },
	{ 0, "INIT\214nd6", 0, "QuickTime\252", 0, { 0x0250, 0x0410, 0x0603 } },
	{ 0, "INIT", "quicktime mpeg extension|quicktime mpeg", "QuickTime\252 MPEG Extension", "QuickTime\252 MPEG", { 0x0100, 0x0112, 0x0602 } },
	{ 0, "INITdvb ", 0, "QuickTime\252 Musical Instruments", "Instruments QuickTime\252", { 0x0250, 0x0410, 0x0602 } },
	{ ONLY_PPC, "INIT", "quicktime powerplug|quicktime module ppc", "QuickTime\252 PowerPlug", "QuickTime\252 Module PPC", { 0x0250, 0x0410, 0x0603 } },
	{ 0, "INITqtvr", 0, "QuickTime\252 VR", 0, { 0x0201, 0x0230, 0x0602 } },
	{ 0, "shlbcdsa", "security cert module", "Security Cert Module", 0, { 0, 0x0200, 0 } },
	{ 0, "shlbkchn", 0, "Security Library", 0, { 0, 0x0201, 0 } },
	{ 0, "shlbcdsa", "security manager", "Security Manager", 0, { 0, 0x0200, 0 } },
	{ 0, "shlbcdsa", "security policy module", "Security Policy Module", 0, { 0, 0x0200, 0 } },
	{ 0, "shlbcdsa", "security storage module", "Security Storage Module", 0, { 0, 0x0200, 0 } },
	{ 0, "INITOMGR", 0, "Shared Library Manager", 0, { 0x0201, 0x0202, 0x0202 } },
	{ ONLY_PPC, "INITOMgr", 0, "Shared Library Manager PPC", 0, { 0x0201, 0x0202, 0x0202 } },
	{ 0, "shlbcfmg", "somobjects for mac os", "SOMobjects\252 for Mac OS", 0, { 0x0208, 0x0208, 0x0208 } },
	{ 0, "INITsad ", 0, "Sound Manager", "Gestionnaire audio", { 0, 0x0364, 0x0371 } },
	{ 0, "thngsnd3", 0, "SoundSprocket Filter", 0, { 0, 0x0171, 0x0171 } },
	{ 0, "shlb", "soundsprocketlib", "SoundSprocketLib", 0, { 0, 0x0171, 0x0171 } },
	{ 0, "shlbencv", 0, "Text Encoding Converter", "Conversion encodages texte", { 0x0130, 0x0150, 0x0160 } },
	{ 0, "sclrats ", 0, "Type 1 Scaler", 0, { 0, 0x0100, 0x0101 } },
	{ 0, "INIT55DF", 0, "UDF Volume Access", 0, { 0, 0x0153, 0 } },
	{ 0, "otslsbwf", 0, "URL Access", 0, { 0, 0x0200, 0 } },
	{ PANEL, "APPCapcp", 0, "Appearance", "Apparence", { 0x0101, 0x0114, 0x0114 } },
	{ PANEL, "cdevCDJR", 0, "Apple Menu Options", "Options Menu Pomme", { 0x0113, 0, 0 } },
	{ PANEL, "APPCCDJR", 0, "Apple Menu Options", "Options Menu Pomme", { 0, 0x0117, 0x0122 } },
	{ PANEL, "cdevatdv", 0, "AppleTalk", 0, { 0x0110, 0x0110, 0x0110 } },
	{ PANEL, "APPCsynC", 0, "ColorSync", 0, { 0, 0, 0x0303 } },
	{ PANEL, "APPCtim2", 0, "Date & Time", "Date et heure", { 0x0801, 0x0820, 0x0833 } },
	{ PANEL, "APPC8INI", 0, "Extensions Manager", "Gestionnaire d'extensions", { 0x0403, 0x0404, 0x0408 } },
	{ PANEL, "cdevdosa", 0, "PC Exchange", "\203change PC/Macintosh", { 0x0221, 0, 0 } },
	{ PANEL, "APPCflex", 0, "File Exchange", 0, { 0, 0x0303, 0x0305 } },
	{ PANEL, "APPCshcp", 0, "File Sharing", "Partage de fichiers", { 0x0800, 0x0900, 0x0902 } },
	{ PANEL, "cdevmisc", 0, "General Controls", "G\216n\216ral", { 0x0770, 0x0772, 0 } },
	{ PANEL, "APPCmisc", 0, "General Controls", "G\216n\216ral", { 0, 0, 0x0803 } },
	{ PANEL, "APPCparv", 0, "Internet", 0, { 0, 0x0101, 0x0104 } },
	{ PANEL, "APPCkycp", 0, "Keyboard", "Clavier", { 0x0800, 0x0840, 0x0862 } },
	{ PANEL, "APPLkcmr", 0, "Keychain Access", 0, { 0, 0x0200, 0 } },
	{ PANEL, "cdevmmry", 0, "Memory", "M\216moire", { 0x0759, 0, 0 } },
	{ PANEL, "APPCmmry", 0, "Memory", "M\216moire", { 0, 0x0811, 0x0813 } },
	{ PANEL, "APPCalav", 0, "Monitors", "Moniteurs", { 0, 0x0851, 0 } },
	{ PANEL, "cdevmous", 0, "Mouse", "Souris", { 0x0754, 0, 0 } },
	{ PANEL, "APPCmous", 0, "Mouse", "Souris", { 0, 0x0800, 0 } },
	{ PANEL, "cdevnbrs", 0, "Numbers", "Nombres", { 0x0710, 0x0710, 0x0710 } },
	{ PANEL, "cdev", "quicktime settings|reglages quicktime", "QuickTime\252 Settings", "R\216glages QuickTime\252", { 0x0250, 0x0410, 0x0602 } },
	{ PANEL, "APPCsoun", 0, "Sound", "Son", { 0, 0x0813, 0x0858 } },
	{ PANEL, "cdevsdsk", 0, "Startup Disk", "D\216marrage", { 0x0762, 0x0777, 0 } },
	{ PANEL, "APPCsd2k", 0, "Startup Disk", "D\216marrage", { 0, 0, 0x0926 } },
	{ PANEL, "cdevztcp", 0, "TCP/IP", 0, { 0x0130, 0x0250, 0x0250 } },
	{ PANEL, "cdevtecd", 0, "Text", "Texte", { 0x0710, 0x0800, 0x0800 } },
};
enum { REFERENCES = sizeof(reference) / sizeof(reference[0]) };

/* Which column for this Mac OS? -1: none */
static int reference_of(long system)
{
	return system == 0x0810 ? 0 : system == 0x0904 ? 1 : system == 0x0922 ? 2 : -1;
}

/* Is this file that piece? */
static int is_reference(int k, int panel, const unsigned char *name, const char *type_creator)
{
	const char *t = reference[k].type_creator;
	return (reference[k].is & PANEL) == panel && (!t || !memcmp(t, type_creator, strlen(t)))
		&& (!reference[k].names || begins(name, reference[k].names, 1));
}

/*
PROOFS (ORCHESTRE 008, 29 Dec 2026): where each piece is, and what tells it to the byte. The compiler skips this; outils/inventaire.py
reads it, and writes it (--preuves). Facts only: names, versions, sizes, sums. One line for each content:
    PROOF system  place:name  version language  D size sum  R size sum  source
D: the data fork; R: the resources one by one, without what is no part of the piece (the stamp of the package, "vers" 2; a window's
place): the tool's head says how. A sum: 16 digits of a SHA-256. The place is told in English for the pieces of the list above, as
it stands on the disk for Apple's other pieces. A source: the first 8 digits of its own SHA-256, a file of Alex's folder for the labs:
SOURCE a8e91f1d75025037589913dbb7b228d03356042f561cd3b8f33f4b6d06eed504  boot81FRminiHFSstd.dsk.zip
SOURCE 785da7b3b4dd56432b79d9e724dc10337abea3e189d20d1a69b96287703751af  Minimal250.dsk.zip
SOURCE a8e2efbaf4585d75991923878deffdd0742bea17e31a01a7697c4c24410c0ea4  Mac_OS_9.2.2_Unsupported_G4.iso (its own System Folder, and the fuller one in MacOS9LivesMR.img)
SOURCE f4a057ee9cffbaad0cb17daa79e693bd777dd127b32a616dde105b1fe7e3eb4f  MacOS_9.2.2.sit (all in the iso too)
SOURCE 09db6d116c4de5d206eda41044a554cb82b9021fc6f8f343468a325b65f55eeb  GameSprockets_1.7.5.smi_.bin (an installer: its pieces are packed)
NOT PROVED for 9.2.2, no whole copy in these: Desktop Printer Menu 2.2.1 (seen in Alex's Classic only); Apple Guide 2.5.4, LaserWriter 8
and PrintingLib 8.7.3, Apple Menu Options 1.2.2, Internet 1.0.4: in Tiger's Classic Startup.app, in two halves that Classic joins.
NEVER TAKE from the iso's own System Folder, nor from the .sit: Appearance, Date & Time, Energy Saver, File Sharing, Memory, Startup
Disk, Key Caps, QuickTime Player, USB Overdrive. They carry a remain of an old virus (one 'nVIR' resource, asleep). Those inside
MacOS9LivesMR.img are clean, and are the ones below.

PROOF 8.1  Compléments de pilotage:Bip  1.1.2 FR  D 0 -  R 1680 c2ed11fdb13c74f4  a8e91f1d
PROOF 8.1  Compléments de pilotage:Charger le script  1.1.2 FR  D 0 -  R 2282 49ec427c8b84f398  a8e91f1d
PROOF 8.1  Compléments de pilotage:Commandes Lecture/Écriture  1.1.1 FR  D 0 -  R 20188 5ab48aa6445df7cf  a8e91f1d
PROOF 8.1  Compléments de pilotage:Commandes PPP  1.0.1 FR  D 0 -  R 52021 c949303436878cfa  a8e91f1d
PROOF 8.1  Compléments de pilotage:Commandes de fichier  1.1.2 FR  D 0 -  R 16121 bcf1512f2ca3234f  a8e91f1d
PROOF 8.1  Compléments de pilotage:Commandes de partage  8.0 FR  D 0 -  R 28784 13dddf9bf6362787  a8e91f1d
PROOF 8.1  Compléments de pilotage:Commandes sur les chaînes  1.1.2 FR  D 0 -  R 5869 54750f3b17eff7ec  a8e91f1d
PROOF 8.1  Compléments de pilotage:Compléments clavier  8.0 FR  D 0 -  R 13880 2ae69178490f6fa6  a8e91f1d
PROOF 8.1  Compléments de pilotage:Date courante  1.1.2 FR  D 0 -  R 1608 b52bfb78804be0d1  a8e91f1d
PROOF 8.1  Compléments de pilotage:Décalage horaire GMT  1.1.2 FR  D 0 -  R 1628 945eff05142525d0  a8e91f1d
PROOF 8.1  Compléments de pilotage:Inclure le script  1.1.2 FR  D 0 -  R 4582 ea1831c3bd0be223  a8e91f1d
PROOF 8.1  Compléments de pilotage:Lancer le script  1.1.2 FR  D 0 -  R 4479 51cc5bd3fb77d50a  a8e91f1d
PROOF 8.1  Compléments de pilotage:Nouveau fichier  1.1.2 FR  D 0 -  R 2734 71c1c03cb21cf9c7  a8e91f1d
PROOF 8.1  Compléments de pilotage:Numériques  1.1.2 FR  D 0 -  R 6578 a3cee12670ec361d  a8e91f1d
PROOF 8.1  Compléments de pilotage:Ouvre AppleGuide  1.0 FR  D 0 -  R 1387 064e1b169ff4996b  a8e91f1d
PROOF 8.1  Compléments de pilotage:Pilotage Internet  1.0 FR  D 0 -  R 29945 29ac1551fa30a0d8  a8e91f1d
PROOF 8.1  Compléments de pilotage:Profondeur de couleurs  1.0 FR  D 0 -  R 3029 10cbbd6d1026d57a  a8e91f1d
PROOF 8.1  Compléments de pilotage:Régler le volume  1.0 FR  D 0 -  R 1404 92bf331f20674281  a8e91f1d
PROOF 8.1  Compléments de pilotage:Sélectionner un fichier  1.1.2 FR  D 0 -  R 6206 046a603553ae77e9  a8e91f1d
PROOF 8.1  Compléments de pilotage:Sélectionner une application  1.1.2 FR  D 0 -  R 2527 8af915de9c922462  a8e91f1d
PROOF 8.1  Compléments de pilotage:Zone de dialogue  1.1.2 FR  D 0 -  R 10522 b75495360d1fc8c5  a8e91f1d
PROOF 8.1  Compléments de pilotage:Éléments de programmation  1.1.2 FR  D 0 -  R 1751 c8552289a4d43de1  a8e91f1d
PROOF 8.1  Control Panels:Appearance  1.0.1 FR  D 0 -  R 192912 9d42c660437b2fa8  a8e91f1d
PROOF 8.1  Control Panels:Apple Menu Options  1.1.3 FR  D 0 -  R 61530 445c7046b0779320  a8e91f1d
PROOF 8.1  Control Panels:AppleTalk  1.1 FR  D 99944 2936ab2cdf037ab1  R 112206 4506024356249740  a8e91f1d
PROOF 8.1  Control Panels:AppleTalk  1.1 US  D 99944 2936ab2cdf037ab1  R 111673 02204366d4426c0b  785da7b3
PROOF 8.1  Control Panels:Date & Time  8.0.1 FR  D 0 -  R 80665 0181d4a13b429be4  a8e91f1d
PROOF 8.1  Control Panels:Extensions Manager  4.0.3 FR  D 0 -  R 178387 a80924471e7f3d48  a8e91f1d
PROOF 8.1  Control Panels:File Sharing  8.0 FR  D 512626 1000bc7845f1e859  R 92487 24049e3ff0ca8350  a8e91f1d
PROOF 8.1  Control Panels:General Controls  7.7 FR  D 0 -  R 59398 ea8085f23023f30f  a8e91f1d
PROOF 8.1  Control Panels:Keyboard  8.0 FR  D 0 -  R 47068 33dd25adc7f1f606  a8e91f1d
PROOF 8.1  Control Panels:Memory  7.5.9 FR  D 0 -  R 38874 c32a5da65dde42ac  a8e91f1d
PROOF 8.1  Control Panels:Mouse  7.5.4 FR  D 0 -  R 27984 6bd3e05e0c3e24f3  a8e91f1d
PROOF 8.1  Control Panels:Numbers  7.1 FR  D 0 -  R 15965 4bf093d4238e3b3b  a8e91f1d
PROOF 8.1  Control Panels:Numbers  7.1 US  D 0 -  R 16035 d89dd6102a4e7081  785da7b3
PROOF 8.1  Control Panels:PC Exchange  2.2.1 FR  D 0 -  R 363966 35c8a4eabdb2df2a  a8e91f1d
PROOF 8.1  Control Panels:QuickTime™ Settings  2.5 FR  D 0 -  R 16390 8a50930db970060e  a8e91f1d
PROOF 8.1  Control Panels:Startup Disk  7.6.2 FR  D 0 -  R 9042 d0689080e37b700d  a8e91f1d
PROOF 8.1  Control Panels:TCP/IP  1.3 FR  D 122036 3ff224aeff85b395  R 177719 92f6744e5b5ee70a  a8e91f1d
PROOF 8.1  Control Panels:Text  7.1 FR  D 0 -  R 15296 623bdb1a87ba8f41  a8e91f1d
PROOF 8.1  Encodages texte:Encodages Europe centrale  1.3 FR  D 0 -  R 13122 b0282a28059da486  a8e91f1d
PROOF 8.1  Encodages texte:Encodages Unicode  1.3 FR  D 16624 45d2cabd42b962a7  R 5772 64724bb0dcd154cd  a8e91f1d
PROOF 8.1  Encodages texte:Encodages des symboles  1.3 FR  D 0 -  R 7175 7d382ee49f6b3473  a8e91f1d
PROOF 8.1  Extensions: Extension GE  4.0.3 FR  D 0 -  R 5321 a9218490e8352320  a8e91f1d
PROOF 8.1  Extensions:Appearance Extension  1.0.1 FR  D 121624 8d3585f5da81dc4e  R 633316 f0b3aceaa970a317  a8e91f1d
PROOF 8.1  Extensions:Apple Built-In Ethernet  1.0.5 FR  D 0 -  R 41159 aebe868a259a68d2  a8e91f1d
PROOF 8.1  Extensions:Apple Color SW Pro CMM  1.0.1 US  D 0 -  R 39556 ea615f826b5115bb  a8e91f1d
PROOF 8.1  Extensions:Apple Ethernet NB  1.0.3 US  D 0 -  R 20220 91ac64b83885f0d6  a8e91f1d
PROOF 8.1  Extensions:Apple Guide  2.2.1 FR  D 360866 054c53a9f9301779  R 524158 1f29d9e22f744360  a8e91f1d
PROOF 8.1  Extensions:Apple Photo Access  5.2 FR  D 0 -  R 162398 baa9c1a8c0a75380  a8e91f1d
PROOF 8.1  Extensions:Apple Remote Access Client  2.1 FR  D 0 -  R 96400 a47240794ac18137  a8e91f1d
PROOF 8.1  Extensions:AppleScript  1.1.2 FR  D 0 -  R 478946 774e5eaaa477f483  a8e91f1d
PROOF 8.1  Extensions:AppleScriptLib  1.2.2 US  D 22636 a1d198588455f5ab  R 5871 aa801168e90aaa72  a8e91f1d
PROOF 8.1  Extensions:AppleShare  3.7.4 FR  D 0 -  R 278256 44d62dff3b5308f9  a8e91f1d
PROOF 8.1  Extensions:Arbitrage port série  2.1 FR  D 0 -  R 5972 d74232437562f36d  a8e91f1d
PROOF 8.1  Extensions:Audio CD Access  5.1 FR  D 0 -  R 10787 e904ea60bf276a1b  a8e91f1d
PROOF 8.1  Extensions:Bibliothèques OpenDoc:OpenDoc DialogsLib  1.2.1 FR  D 116896 5b65bf0f9c02b5c9  R 167877 a16fa9ac07fa5137  a8e91f1d
PROOF 8.1  Extensions:Bibliothèques OpenDoc:OpenDoc System Data  1.2.1 US  D 448 f03ec85b3f2a54fb  R 529 3dd0c1f051246203  a8e91f1d
PROOF 8.1  Extensions:Bibliothèques OpenDoc:OpenDocLib  1.2.1 FR  D 943200 554d63539a27eaac  R 68132 1e2454af34591c25  a8e91f1d
PROOF 8.1  Extensions:Bibliothèques OpenDoc:OpenDoc™  1.2.1 FR  D 39098 45668a1e427cd832  R 123016 9466346e8480ed6f  a8e91f1d
PROOF 8.1  Extensions:CFM-68K Runtime Enabler  4.0 FR  D 354720 9d3b11cbd8e4740b  R 69451 9ff8d9049825a80a  a8e91f1d
PROOF 8.1  Extensions:Color Picker  2.1.1 FR  D 6400 0092b0702f5a1d1b  R 492861 d90ff8b40a723dc0  a8e91f1d
PROOF 8.1  Extensions:Color Picker  2.1.1 US  D 6400 0092b0702f5a1d1b  R 492079 64954b3c0dc3df09  785da7b3
PROOF 8.1  Extensions:ColorSync Extension  2.1.2 FR  D 110576 f077fea2d68ab84c  R 478084 62c0bedaf17e952b  a8e91f1d
PROOF 8.1  Extensions:Compléments Open Transport  1.5 FR  D 560640 dffeaa3ec58aa842  R 29309 4ff878e1a97e90ef  a8e91f1d
PROOF 8.1  Extensions:Contextual Menu Extension  1.0.1 FR  D 66103 d32025d08b4c5e0d  R 8200 8ac57b3c0b838e0d  a8e91f1d
PROOF 8.1  Extensions:Desktop PrintMonitor  2.1 FR  D 59087 5517d79a1efdd285  R 54443 9601f6e88e47c52d  a8e91f1d
PROOF 8.1  Extensions:Desktop Printer Spooler  2.1 FR  D 23469 fab53465bfd13d6e  R 20765 82919b09f426021a  a8e91f1d
PROOF 8.1  Extensions:Démarrage vidéo  1.7.1 FR  D 0 -  R 69841 60cece2b8322504b  a8e91f1d
PROOF 8.1  Extensions:EtherTalk Phase 2  2.5.7 FR  D 0 -  R 15252 d62e0932aab71717  a8e91f1d
PROOF 8.1  Extensions:Ethernet (intégré)  2.0.2 FR  D 101234 3b014ef577727bf7  R 3044 e4fa55e1de18f8a9  a8e91f1d
PROOF 8.1  Extensions:Extension partage Web  1.1.1 FR  D 317860 1a798f6d0603906e  R 302689 3309c6e741ddc85d  a8e91f1d
PROOF 8.1  Extensions:File Sharing Extension  7.6.2 FR  D 0 -  R 194180 a2d38acb49c560ea  a8e91f1d
PROOF 8.1  Extensions:File Sharing Library  8.0 FR  D 91214 95fd1085f592829f  R 3831 266c87b86fc116e8  a8e91f1d
PROOF 8.1  Extensions:Foreign File Access  5.2 FR  D 0 -  R 39815 a5a15fb84921d85b  a8e91f1d
PROOF 8.1  Extensions:Gestionnaire de saisie  1.5 FR  D 0 -  R 17034 7d15293a4d252d9e  a8e91f1d
PROOF 8.1  Extensions:Graphiques GX  1.1.6 FR  D 2323856 d0527764ce200612  R 35847 a8194ffa7c9eb576  a8e91f1d
PROOF 8.1  Extensions:Guide Numéris  1.1 FR  D 98304 2947616558cf9935  R 347181 a31af3cb55dc53ed  a8e91f1d
PROOF 8.1  Extensions:Guide SimpleText  1.0.2 FR  D 246784 a7a39dbc973b3539  R 161758 331a8c04523c33a2  a8e91f1d
PROOF 8.1  Extensions:High Sierra File Access  5.2 FR  D 0 -  R 19290 e829cf336d1bcbe3  a8e91f1d
PROOF 8.1  Extensions:ISO 9660 File Access  5.2 FR  D 0 -  R 19670 5db96cc33122c2f6  a8e91f1d
PROOF 8.1  Extensions:InputBackSupport  7.5.4 FR  D 26320 fd75ef00b8da6867  R 81352 271972e946a42efb  a8e91f1d
PROOF 8.1  Extensions:Internet Access  1.0.1 US  D 343616 70dd9db1f3d339c5  R 3219 91144c6121aa5c9c  a8e91f1d
PROOF 8.1  Extensions:Internet Config Extension  1.4 15  D 0 -  R 56324 d1b0dce3ddd2e1c5  a8e91f1d
PROOF 8.1  Extensions:LaserWriter 8  8.5.1 FR  D 732592 bf6b9bd28b461feb  R 137768 12775a8239afb7f6  a8e91f1d
PROOF 8.1  Extensions:MRJ Libraries:MRJLib  1.0.2 US  D 1138969 0d3d0a9ee41cff39  R 10763 3b533445902b4fc2  a8e91f1d
PROOF 8.1  Extensions:Macintosh Drag and Drop  1.1 US  D 0 -  R 33986 4a40ddc5cda3e184  a8e91f1d
PROOF 8.1  Extensions:Memory Manager  1.2.1 US  D 30174 7c21b6eafaf5f461  R 579 60b8f26c52436798  a8e91f1d
PROOF 8.1  Extensions:NuDragLib.slb  1.1 US  D 4224 c9919cd0a96865a7  R 507 1253c60fe7b44fc5  a8e91f1d
PROOF 8.1  Extensions:NuTranslationLib.slb  1.0.1 US  D 6448 e35a1f839a5747a4  R 515 1ae87e11331d631f  a8e91f1d
PROOF 8.1  Extensions:ObjectSupportLib  1.2 US  D 22321 7f052830d4f12a07  R 19271 930e0fbdde2a3b67  a8e91f1d
PROOF 8.1  Extensions:Open Tpt AppleTalk Library  1.3 FR  D 0 -  R 541917 22a6fcb2d21eef9c  a8e91f1d
PROOF 8.1  Extensions:Open Tpt AppleTalk Library  1.3 US  D 0 -  R 541758 06c34e056782b65d  a8e91f1d
PROOF 8.1  Extensions:Open Tpt Internet Library  1.3 FR  D 0 -  R 485324 be35632f7875ae65  a8e91f1d
PROOF 8.1  Extensions:Open Tpt Internet Library  1.3 US  D 0 -  R 485159 332a7b27dfe31de2  a8e91f1d
PROOF 8.1  Extensions:Open Transport Library  1.3 FR  D 0 -  R 587456 e0e0ae74c31d2bc6  a8e91f1d
PROOF 8.1  Extensions:Open Transport Library  1.3 US  D 0 -  R 587356 c98b9c58134830b4  a8e91f1d
PROOF 8.1  Extensions:OpenTpt Serial Arbitrator  1.0.1 US  D 0 -  R 7644 4dc0d47f10b8c2a0  a8e91f1d
PROOF 8.1  Extensions:OpenTptAppleTalkLib  1.3 FR  D 54706 76c69bcc0364c9e1  R 4898 459cb33dd83b0e41  a8e91f1d
PROOF 8.1  Extensions:OpenTptAppleTalkLib  1.3 US  D 54706 76c69bcc0364c9e1  R 4753 edaaf750b61e8fad  a8e91f1d
PROOF 8.1  Extensions:OpenTptInternetLib  1.3 FR  D 275054 f488ea23bfc26f3b  R 6325 19320bfece1df7b3  a8e91f1d
PROOF 8.1  Extensions:OpenTptInternetLib  1.3 US  D 275054 f488ea23bfc26f3b  R 6160 67958a22d4a16fef  a8e91f1d
PROOF 8.1  Extensions:OpenTransportLib  1.3 FR  D 563840 66690812eb6c0300  R 22397 cc0c517a9a7d857b  a8e91f1d
PROOF 8.1  Extensions:OpenTransportLib  1.3 US  D 563840 66690812eb6c0300  R 22297 a8cace7dfa590e2c  a8e91f1d
PROOF 8.1  Extensions:Outil Modem Personnel  2.1 FR  D 0 -  R 47730 dbe04baa9503e4b7  a8e91f1d
PROOF 8.1  Extensions:Outil Série  1.0.2 FR  D 0 -  R 33660 7b06c436068f5dc6  a8e91f1d
PROOF 8.1  Extensions:Outil TTY  1.0.1 FR  D 0 -  R 65867 b8d7e7a7393abfc4  a8e91f1d
PROOF 8.1  Extensions:Outil Texte  1.0.1 FR  D 0 -  R 26377 0c889b71281fd5cc  a8e91f1d
PROOF 8.1  Extensions:Outil VT102  1.0.2 FR  D 0 -  R 163830 d4d27aae4adc3dc6  a8e91f1d
PROOF 8.1  Extensions:Outil XMODEM  1.1 FR  D 0 -  R 70185 3255ecba66e072f5  a8e91f1d
PROOF 8.1  Extensions:Outil pour Modem Apple  1.5.6 FR  D 0 -  R 268088 04f338fa9f24b332  a8e91f1d
PROOF 8.1  Extensions:Outils de liaison  2.1 FR  D 0 -  R 87603 416d23a8d6ebe473  a8e91f1d
PROOF 8.1  Extensions:PrintMonitor  7.1.2 FR  D 0 -  R 64217 10a7cd81d51e4d39  a8e91f1d
PROOF 8.1  Extensions:PrintMonitor  7.1.2 US  D 0 -  R 64001 a35191188bea8a66  785da7b3
PROOF 8.1  Extensions:PrintingLib  8.5.1 FR  D 908576 e684568218ee0a31  R 212593 8293cef272cefaba  a8e91f1d
PROOF 8.1  Extensions:QuickDraw™ GX Enabler  1.1.4 US  D 84896 47fb39f7ff7c641c  R 519 3403eb6f9a030429  a8e91f1d
PROOF 8.1  Extensions:QuickTime™  2.5 FR  D 298076 82d36e9ff44b746d  R 1152514 501c0c808a4e1f3e  a8e91f1d
PROOF 8.1  Extensions:QuickTime™ MPEG Extension  1.0 FR  D 3166 ae747e38bc54741c  R 251145 bce272ef7d9350db  a8e91f1d
PROOF 8.1  Extensions:QuickTime™ Musical Instruments  2.5 FR  D 0 -  R 477775 9f037f9972d5f401  a8e91f1d
PROOF 8.1  Extensions:QuickTime™ PowerPlug  2.5 FR  D 170185 75a53d96d07e406d  R 735435 852e4ce35dfff094  a8e91f1d
PROOF 8.1  Extensions:QuickTime™ VR  2.0.1 FR  D 15610 e491444de17a7711  R 544276 08b50986f8c137fa  a8e91f1d
PROOF 8.1  Extensions:SOMobjects™ for Mac OS  2.0.8 US  D 128944 54583c3e326feb93  R 5789 d27b0276e98e1883  a8e91f1d
PROOF 8.1  Extensions:SOMobjects™ for Mac OS  2.0.8 US  D 129152 522ec2c4ce12a99b  R 5780 0d47195c46641ced  785da7b3
PROOF 8.1  Extensions:Shared Library Manager  2.0.1 FR  D 0 -  R 168337 2ea2dc74dd180500  a8e91f1d
PROOF 8.1  Extensions:Shared Library Manager  2.0.1 US  D 0 -  R 168341 6429cd46f8c06021  a8e91f1d
PROOF 8.1  Extensions:Shared Library Manager PPC  2.0.1 FR  D 0 -  R 211706 e25b8693af149fd1  a8e91f1d
PROOF 8.1  Extensions:Shared Library Manager PPC  2.0.1 US  D 0 -  R 211710 ded52ba58e67ee22  a8e91f1d
PROOF 8.1  Extensions:Sound Manager  3.0b0 US  D 0 -  R 77041 7713ee8858f4e72c  a8e91f1d
PROOF 8.1  Extensions:Système AV  1.3.3 FR  D 0 -  R 268659 f1e1429ec610e314  a8e91f1d
PROOF 8.1  Extensions:Text Encoding Converter  1.3 FR  D 152368 0e8a20e3db6fc19f  R 455969 20335477e814dbb7  a8e91f1d
PROOF 8.1  Extensions:WorldScript™ I  7.5.4 FR  D 46752 0366321882b6b537  R 50096 47bd462f35f352bd  a8e91f1d
PROOF 8.1  Extensions:WorldScript™ II  7.5.2 FR  D 18176 230568f4a3ede1b8  R 61547 95c96fb1a957688c  a8e91f1d
PROOF 8.1  Extensions:À propos de l’aide  1.4 FR  D 1536 1fc3091932825923  R 921 f8bb1df199481b39  a8e91f1d
PROOF 8.1  Finder  8.1 9  D 3631000 9bcbdc5f27780ec7  R 549272 f4edee802e2691d0  a8e91f1d
PROOF 8.1  OpenDocFolders•  1.0 US  D 0 -  R 602 2324f51981f0e76b  a8e91f1d
PROOF 8.1  System  8.1 FR  D 966352 fed2785d819f7b9c  R 5965612 9d078f43e27f7776  a8e91f1d
PROOF 8.1  Tableaux de bord:CloseView  7.2.1 FR  D 0 -  R 36690 bd473519e324a64d  a8e91f1d
PROOF 8.1  Tableaux de bord:Contrôle cache  7.0.1 FR  D 0 -  R 7001 9df5793a618917cd  a8e91f1d
PROOF 8.1  Tableaux de bord:Fonds d’écran  1.0.1 FR  D 0 -  R 848887 f25f743239411c7c  a8e91f1d
PROOF 8.1  Tableaux de bord:Lanceur  3.1 FR  D 0 -  R 61581 6119e2ede0718e38  a8e91f1d
PROOF 8.1  Tableaux de bord:Mac OS Easy Open  1.1.3 FR  D 8320 6a0ec5ce6e8f538e  R 132703 f7760c56f16e97ed  a8e91f1d
PROOF 8.1  Tableaux de bord:Moniteurs et son  1.3.3 FR  D 0 -  R 170344 c3cb7c33538e2916  a8e91f1d
PROOF 8.1  Tableaux de bord:Options d’accès  7.2.1 FR  D 0 -  R 12728 6b99e56ca5ddcaba  a8e91f1d
PROOF 8.1  Tableaux de bord:PPP  1.0.1 FR  D 186360 d61bf40d1a22f4ee  R 287161 2cb3eb6db69546e2  a8e91f1d
PROOF 8.1  Tableaux de bord:Partage Web  1.1.1 FR  D 64773 bd53180735a90eb1  R 101981 86d1fb3773c340af  a8e91f1d
PROOF 8.1  Tableaux de bord:Planisphère  7.5.1 FR  D 0 -  R 40213 532ca3bf2a3905ac  a8e91f1d
PROOF 8.1  Tableaux de bord:Profil ColorSync™ Système  2.1 FR  D 0 -  R 12854 d5385c2f95f53103  a8e91f1d
PROOF 8.1  Tableaux de bord:Réglages OpenDoc  1.2.1 FR  D 0 -  R 41133 efaf5e6aa2fcb321  a8e91f1d
PROOF 8.1  Tableaux de bord:Réglages Remote Access  2.1 FR  D 0 -  R 44440 433b339cfad3096d  a8e91f1d
PROOF 8.1  Tableaux de bord:Réglages éditeur  1.2.1 FR  D 5148 09a20e6e1e8d8bca  R 12351 8363b9a1420b173a  a8e91f1d
PROOF 8.1  Tableaux de bord:Son  8.0.5 FR  D 0 -  R 53913 e27aeb2e2eaa6352  a8e91f1d
PROOF 8.1  Tableaux de bord:Sound  8.0.1 US  D 0 -  R 46533 1ea937a96b14e36a  a8e91f1d
PROOF 8.1  Tableaux de bord:Utilisateurs et groupes  8.0 FR  D 643995 96cbb5ba9785ff8d  R 49122 a5a6c83a7f5e20c8  a8e91f1d
PROOF 9.0.4  Contextual Menu Items:Find CM Items  3.0.1 US  D 26370 dc219d80921e1ee9  R 883 2ee9dcdd8f967a0c  785da7b3
PROOF 9.0.4  Contextual Menu Items:Folder Actions Menus  1.4 US  D 10079 d9876e526f553691  R 1542 8a2bc132a93e5be1  785da7b3
PROOF 9.0.4  Contextual Menu Items:UDFBridgeCMPlugin  1.5.3 US  D 5261 25ac7879ce59bc24  R 777 c81be9719d4ac969  785da7b3
PROOF 9.0.4  Control Panels:Appearance  1.1.4 US  D 184011 ceaa69a2b29da3ec  R 452110 3103a1384aa98cae  785da7b3
PROOF 9.0.4  Control Panels:Apple Menu Options  1.1.7 US  D 16492 faad3353f0f43b87  R 45969 b4d97b7692db7d4e  785da7b3
PROOF 9.0.4  Control Panels:AppleTalk  1.1 FR  D 99944 2936ab2cdf037ab1  R 112206 4506024356249740  a8e91f1d
PROOF 9.0.4  Control Panels:AppleTalk  1.1 US  D 99944 2936ab2cdf037ab1  R 111673 02204366d4426c0b  785da7b3
PROOF 9.0.4  Control Panels:Date & Time  8.2 US  D 87992 6b4ce88353329661  R 55778 69e0b571b0239763  785da7b3
PROOF 9.0.4  Control Panels:Extensions Manager  4.0.4 US  D 0 -  R 173872 f580a692a8091635  785da7b3
PROOF 9.0.4  Control Panels:File Exchange  3.0.3 US  D 253417 4d83e8db584ec971  R 355597 5777d95b7e34d437  785da7b3
PROOF 9.0.4  Control Panels:File Sharing  9.0 US  D 462671 4a96faf64ca87d43  R 72416 dba637ae5d3d6a2b  785da7b3
PROOF 9.0.4  Control Panels:General Controls  7.7.2 US  D 0 -  R 41675 396f085fea70a495  785da7b3
PROOF 9.0.4  Control Panels:Internet  1.0.1 US  D 242999 c534e038c4697b3e  R 67872 0e56e303d31f92ed  785da7b3
PROOF 9.0.4  Control Panels:Keyboard  8.4 US  D 0 -  R 87659 112a280e21e76eb8  785da7b3
PROOF 9.0.4  Control Panels:Keychain Access  2.0 US  D 608365 89e26e86245a1784  R 95993 ad8201407b42339e  785da7b3
PROOF 9.0.4  Control Panels:Memory  8.1.1 US  D 45872 09cf141f9f4c8f99  R 23968 36ab7265da1ad5df  785da7b3
PROOF 9.0.4  Control Panels:Monitors  8.5.1 US  D 0 -  R 133951 b4113292c46e9729  785da7b3
PROOF 9.0.4  Control Panels:Mouse  8.0 US  D 25206 f7073ec4025eb1cb  R 40993 501fde19b732c1aa  785da7b3
PROOF 9.0.4  Control Panels:Numbers  7.1 FR  D 0 -  R 15965 4bf093d4238e3b3b  a8e91f1d
PROOF 9.0.4  Control Panels:Numbers  7.1 US  D 0 -  R 16035 d89dd6102a4e7081  785da7b3
PROOF 9.0.4  Control Panels:QuickTime™ Settings  4.1 US  D 0 -  R 132830 c7ebda039e49e76e  785da7b3
PROOF 9.0.4  Control Panels:Sound  8.1.3 US  D 16412 922d665b02f9a02e  R 122147 4d03dcc0e7b93acb  785da7b3
PROOF 9.0.4  Control Panels:Startup Disk  7.7.7 US  D 0 -  R 47108 a48860cb098a74cd  785da7b3
PROOF 9.0.4  Control Panels:TCP/IP  2.5 US  D 116520 c0788e51ba5a7aa3  R 174294 743083bd2f427f86  785da7b3
PROOF 9.0.4  Control Panels:Text  8.0 US  D 0 -  R 15568 d79f1f27e03ae071  785da7b3
PROOF 9.0.4  Extensions: EM Extension  4.0.5 US  D 0 -  R 5331 3713191edc0deeed  785da7b3
PROOF 9.0.4  Extensions:About Apple Guide  2.0 US  D 1536 8cdb3f3b5404ebf9  R 2456 a715aca129da224b  785da7b3
PROOF 9.0.4  Extensions:Apple Color SW Pro CMM  1.0.1 US  D 0 -  R 39550 ea615f826b5115bb  785da7b3
PROOF 9.0.4  Extensions:Apple Monitor Plugins  1.8.1 US  D 0 -  R 702892 b376487b6ba0c67f  785da7b3
PROOF 9.0.4  Extensions:Apple Photo Access  5.3 US  D 0 -  R 161230 6bffb4cdcffe5d2c  785da7b3
PROOF 9.0.4  Extensions:AppleScript  1.4 US  D 66912 9314265f6e2d3b12  R 701927 d9dcd87060681c8d  785da7b3
PROOF 9.0.4  Extensions:AppleScriptLib  1.1 US  D 13152 bafaa35893a615ca  R 2896 927fbf9268754816  785da7b3
PROOF 9.0.4  Extensions:AppleShare  3.8.6 US  D 175360 cd26076bb4f97c67  R 469963 aef5cd477f5bdb94  785da7b3
PROOF 9.0.4  Extensions:Application Switcher  1.0 US  D 80825 5aebfb4f923d62bf  R 6198 536e2eec8db2ce2e  785da7b3
PROOF 9.0.4  Extensions:Audio CD Access  5.2 US  D 0 -  R 12381 ad7111fd8e406238  785da7b3
PROOF 9.0.4  Extensions:CarbonLib  1.6 US  D 3521150 839c4b7a1c0796ca  R 602351 5ceda819beeecb58  785da7b3
PROOF 9.0.4  Extensions:Color Picker  2.1.1 FR  D 6400 0092b0702f5a1d1b  R 492861 d90ff8b40a723dc0  a8e91f1d
PROOF 9.0.4  Extensions:Color Picker  2.1.1 US  D 6400 0092b0702f5a1d1b  R 492079 64954b3c0dc3df09  785da7b3
PROOF 9.0.4  Extensions:Contextual Menu Extension  1.0.2 US  D 66663 a8d6db0baa158639  R 8110 2a1fa95a80dc5471  785da7b3
PROOF 9.0.4  Extensions:DNSPlugin  1.1 US  D 115334 f59f651b29b4601d  R 2803 57934ad636618b90  785da7b3
PROOF 9.0.4  Extensions:Desktop PrintMonitor  2.2.1 US  D 62710 0a584387175ed972  R 15571 6cf70d9ce75bf733  785da7b3
PROOF 9.0.4  Extensions:Desktop PrintMonitor  2.2.1 US  D 62710 0a584387175ed972  R 15573 b440f8efbc2fb11e  a8e2efba
PROOF 9.0.4  Extensions:Desktop Printer Spooler  2.2.1 US  D 64151 4abf9bd1a8431bef  R 5341 258d2967cb2079fa  785da7b3
PROOF 9.0.4  Extensions:DrawSprocketLib  1.7.2 US  D 111926 c839a46ee729e046  R 4317 aac8d730a3d8061b  785da7b3
PROOF 9.0.4  Extensions:FM Radio Extension  1.2 US  D 0 -  R 7623 476a76889f22ac93  785da7b3
PROOF 9.0.4  Extensions:File Sharing Extension  7.6.5 US  D 0 -  R 200255 9fc16803a3dedc60  785da7b3
PROOF 9.0.4  Extensions:File Sharing Library  9.0 US  D 58401 a9e0404a39fb409f  R 4520 59bd074dae6fd128  785da7b3
PROOF 9.0.4  Extensions:Find File Extension  1.1.1 US  D 0 -  R 3042 9ab10b1911b22d3d  785da7b3
PROOF 9.0.4  Extensions:Folder Actions  1.4 US  D 20788 c29e81059655a6fd  R 5203 3f2f188aa1d50c77  785da7b3
PROOF 9.0.4  Extensions:FontSync Extension  1.0 US  D 119192 ab19f602ba67e8cd  R 8268 8f38647336a5c3b5  785da7b3
PROOF 9.0.4  Extensions:Foreign File Access  5.3.1 US  D 0 -  R 39347 21b57cc224d533a6  785da7b3
PROOF 9.0.4  Extensions:HTMLRenderingLib  1.0 US  D 451146 b50302a466e4e22c  R 8132 da5d6f2fc0895992  785da7b3
PROOF 9.0.4  Extensions:Heidelberg CMM  3.0 US  D 0 -  R 184903 078625ec0f3aea4f  785da7b3
PROOF 9.0.4  Extensions:High Sierra File Access  5.3 US  D 0 -  R 19246 f978d74f7fcb7c67  785da7b3
PROOF 9.0.4  Extensions:ISO 9660 File Access  5.3 US  D 0 -  R 19626 6e4c61224464d048  785da7b3
PROOF 9.0.4  Extensions:InputSprocket Extension  1.7.2 US  D 410824 043ce3d3c5fb0d82  R 98675 039cd11f0d561aea  785da7b3
PROOF 9.0.4  Extensions:Internet Access  1.3.3 US  D 302565 b14451937f06400c  R 904 b271405848faee12  785da7b3
PROOF 9.0.4  Extensions:Internet Config Extension  2.0.5 US  D 27708 6d0b4f132e4c5c9e  R 85207 7a82bd3aef66df4b  785da7b3
PROOF 9.0.4  Extensions:LDAP Client Library  1.0 US  D 269886 4a0c0283e4cb26d2  R 905 885d865d038e891a  785da7b3
PROOF 9.0.4  Extensions:LDAPPlugin  1.1 US  D 71854 610fe0689a2127c3  R 4339 8a85c654d9cd98a8  785da7b3
PROOF 9.0.4  Extensions:LaserWriter 8  8.7 US  D 503264 125559eec47a6b0f  R 150006 d56764c234385856  785da7b3
PROOF 9.0.4  Extensions:MRJ Libraries:MRJ Symantec JITC  2.2 US  D 614530 487d0c100b52e16e  R 616 6e2aa5ac7e4f22c3  785da7b3
PROOF 9.0.4  Extensions:MRJ Libraries:MRJLib  2.2 US  D 1875956 187658c514db92d1  R 16690 e79b626b84721c17  785da7b3
PROOF 9.0.4  Extensions:Macintosh Guide  3.0.1 US  D 2560 2ddb5369346105e4  R 2620 a8eef0ee10c1f238  785da7b3
PROOF 9.0.4  Extensions:Multiprocessing:Apple CPU Plugins  2.4 US  D 0 -  R 57550 9ed860b1108ead7a  785da7b3
PROOF 9.0.4  Extensions:NBP Plugin  1.1 US  D 29971 44c7a94d9a971a71  R 1641 84aaa338515d7e30  785da7b3
PROOF 9.0.4  Extensions:NSL UI Library  1.1 US  D 602274 e635828e5b075f6e  R 52205 4298a2a18a41ec82  785da7b3
PROOF 9.0.4  Extensions:NetSprocketLib  1.7.1 US  D 154922 d7646f9362dbd45b  R 7032 26399b4ddb0edb72  785da7b3
PROOF 9.0.4  Extensions:Network Setup Extension  1.1.1 US  D 464456 160d28492e59ff11  R 27687 8ed12a7ffbb2a8d2  785da7b3
PROOF 9.0.4  Extensions:Open Transport  2.6.1 US  D 974130 606398403086756c  R 11645 b1de096313862e15  785da7b3
PROOF 9.0.4  Extensions:Open Transport ASLM Modules  2.6.1 US  D 0 -  R 586883 2344564bf387df5f  785da7b3
PROOF 9.0.4  Extensions:OpenGLEngine  1.1.3 US  D 622071 a6c40304e1beb3e1  R 3145 c265b775d7236c39  785da7b3
PROOF 9.0.4  Extensions:OpenGLLibrary  1.1.3 US  D 128474 25dcad095223fa50  R 3145 2bf6f9768627071b  785da7b3
PROOF 9.0.4  Extensions:OpenGLMemory  1.1.3 US  D 10370 10ab5e91b1a0f5c2  R 3145 1fcc8a07f3446f0b  785da7b3
PROOF 9.0.4  Extensions:OpenGLRenderer  1.1.3 US  D 2541981 d49d6d8594998542  R 3457 d7f00df1d89146f1  785da7b3
PROOF 9.0.4  Extensions:OpenGLUtility  1.1.3 US  D 214786 538be8b442709e0d  R 3145 e20ebc0cdc433f58  785da7b3
PROOF 9.0.4  Extensions:PrintMonitor  7.1.2 FR  D 0 -  R 64217 10a7cd81d51e4d39  a8e91f1d
PROOF 9.0.4  Extensions:PrintMonitor  7.1.2 US  D 0 -  R 64001 a35191188bea8a66  785da7b3
PROOF 9.0.4  Extensions:PrintingLib  8.7 US  D 714874 ea0e8e3c857999fb  R 184320 5b088307c13e64c9  785da7b3
PROOF 9.0.4  Extensions:QD3DCustomElements  1.6 US  D 14053 5cd5a63029890e0d  R 760 77a7f6d53be78974  785da7b3
PROOF 9.0.4  Extensions:QuickDraw™ 3D  1.6 US  D 1260863 0cf8e2836daeb45b  R 10102 884d611e84eefc6f  785da7b3
PROOF 9.0.4  Extensions:QuickDraw™ 3D IR  1.6 US  D 208659 1f6ca7792047a8d4  R 5647 adf3729ee85005dc  785da7b3
PROOF 9.0.4  Extensions:QuickDraw™ 3D RAVE  1.6 US  D 286738 84e431d36fa15e69  R 794 b8aefa4e04217bab  785da7b3
PROOF 9.0.4  Extensions:QuickDraw™ 3D Viewer  1.6 US  D 73636 930ac9e9305eeda7  R 52185 5e969da70a20b571  785da7b3
PROOF 9.0.4  Extensions:QuickTime Extensions:QuickTime Authoring  4.1 US  D 0 -  R 1361673 4ec8cf10429c8214  785da7b3
PROOF 9.0.4  Extensions:QuickTime Extensions:QuickTime Capture  4.1 US  D 0 -  R 134230 782ca0197e170f30  785da7b3
PROOF 9.0.4  Extensions:QuickTime Extensions:QuickTime Effects  4.1 US  D 0 -  R 541948 341230ba77f3575a  785da7b3
PROOF 9.0.4  Extensions:QuickTime Extensions:QuickTime Image  4.1 US  D 148032 f7ecfb0d4e288e37  R 402170 01a7d516842bab7b  785da7b3
PROOF 9.0.4  Extensions:QuickTime Extensions:QuickTime Internet Extras  4.1 US  D 0 -  R 616768 e1ef5ec83d3f15d9  785da7b3
PROOF 9.0.4  Extensions:QuickTime Extensions:QuickTime Music  4.1 US  D 0 -  R 344872 f56ef2f70c200899  785da7b3
PROOF 9.0.4  Extensions:QuickTime Extensions:QuickTime Player Extras  4.1 US  D 0 -  R 94918 dcd55999eb32e580  785da7b3
PROOF 9.0.4  Extensions:QuickTime Extensions:QuickTime QD3D  4.1 US  D 0 -  R 81666 afce3fed915ccbe5  785da7b3
PROOF 9.0.4  Extensions:QuickTime Extensions:QuickTime Streaming  4.1 US  D 179700 9ed95d3d443e0b67  R 1109221 2e8f9c2293f2b6b9  785da7b3
PROOF 9.0.4  Extensions:QuickTime Extensions:QuickTime Streaming Authoring  4.1 US  D 0 -  R 412711 f2445fec62fec149  785da7b3
PROOF 9.0.4  Extensions:QuickTime Extensions:QuickTime Streaming Extras  4.1 US  D 0 -  R 65131 94f4699126fb4943  785da7b3
PROOF 9.0.4  Extensions:QuickTime Extensions:QuickTime Web Helper  4.1 US  D 157260 8c48784e05d349fa  R 127284 a05cba5bc6ace9b2  785da7b3
PROOF 9.0.4  Extensions:QuickTime™  4.1 US  D 454020 be149ebecb3259ec  R 588983 cce7244a9a2754a0  785da7b3
PROOF 9.0.4  Extensions:QuickTime™ MPEG Extension  1.1.2 US  D 3166 ae747e38bc54741c  R 272792 7433fa455f8467da  785da7b3
PROOF 9.0.4  Extensions:QuickTime™ Musical Instruments  4.1 US  D 0 -  R 2129207 a2347f52cb835846  785da7b3
PROOF 9.0.4  Extensions:QuickTime™ PowerPlug  4.1 US  D 224542 5850ea8636eaa536  R 1603288 c8f579129d25156e  785da7b3
PROOF 9.0.4  Extensions:QuickTime™ VR  2.3 US  D 14958 14bd6a3ca615db09  R 328618 b33979ba3ccfe186  785da7b3
PROOF 9.0.4  Extensions:SLPPlugin  1.1 US  D 217162 4ffb5123889abfc8  R 3193 93425f704def5a86  785da7b3
PROOF 9.0.4  Extensions:SOMobjects™ for Mac OS  2.0.8 US  D 128944 54583c3e326feb93  R 5789 d27b0276e98e1883  a8e91f1d
PROOF 9.0.4  Extensions:SOMobjects™ for Mac OS  2.0.8 US  D 129152 522ec2c4ce12a99b  R 5780 0d47195c46641ced  785da7b3
PROOF 9.0.4  Extensions:Security Cert Module  2.0 US  D 305716 cf454228e381e80e  R 9118 88f6ace777128afb  785da7b3
PROOF 9.0.4  Extensions:Security Library  2.0.1 US  D 1027058 398fb5e1e403351f  R 92521 800ee32fe4bef264  785da7b3
PROOF 9.0.4  Extensions:Security Manager  2.0 US  D 296758 aa847ede7886a0fc  R 2762 948a35fb32e7054c  785da7b3
PROOF 9.0.4  Extensions:Security Policy Module  2.0 US  D 191454 3d04c69c697035d4  R 4268 c555612d395966bd  785da7b3
PROOF 9.0.4  Extensions:Security Storage Module  2.0 US  D 498979 aed8ccb619aabbbb  R 74801 bca4711255c56156  785da7b3
PROOF 9.0.4  Extensions:Serial (Built-in)  1.3.3 US  D 5234 feb0a502d2e997fb  R 63254 307954bf4460b97c  785da7b3
PROOF 9.0.4  Extensions:Shared Library Manager  2.0.2 US  D 0 -  R 168381 02a35cde9e3ac377  785da7b3
PROOF 9.0.4  Extensions:Shared Library Manager PPC  2.0.2 US  D 0 -  R 212276 0cc49572e453b88b  785da7b3
PROOF 9.0.4  Extensions:SimpleText Guide  1.0.2 US  D 236032 f429e254dfd02e79  R 130405 ecfa9e00a1378dcb  785da7b3
PROOF 9.0.4  Extensions:Sound Manager  3.6.4 US  D 19522 4130c551d6c892aa  R 245842 9f72706ec17b246a  785da7b3
PROOF 9.0.4  Extensions:SoundSprocket Filter  1.7.1 US  D 0 -  R 76444 131b593d8c5a73fe  785da7b3
PROOF 9.0.4  Extensions:SoundSprocketLib  1.7.1 US  D 18082 c89d5e865471637e  R 3793 c63906d6d6b18a62  785da7b3
PROOF 9.0.4  Extensions:System Monitor Plugins  8.5.1 US  D 0 -  R 182698 0ca0163911b0add1  785da7b3
PROOF 9.0.4  Extensions:Text Encoding Converter  1.5 US  D 153744 644ebe28aefac285  R 711746 9dbe33216fddbdd4  785da7b3
PROOF 9.0.4  Extensions:Type 1 Scaler  1.0 US  D 554359 1f12437300a3fd1f  R 1025 2bb49729534372c9  785da7b3
PROOF 9.0.4  Extensions:UDF Volume Access  1.5.3 US  D 330308 ce296d955c357a6b  R 43546 042446e338da360d  785da7b3
PROOF 9.0.4  Extensions:URL Access  2.0 US  D 424787 143a3015ff28113a  R 11951 34a7a4ff2e9afef6  785da7b3
PROOF 9.0.4  Finder  9.0 US  D 1892346 4bc62aedee686f19  R 613390 bf5fc95ec3494e70  785da7b3
PROOF 9.0.4  Login  1.1 US  D 0 -  R 667920 9a60e6957c1ded29  785da7b3
PROOF 9.0.4  MacTCP DNR  1.0 US  D 0 -  R 3549 3fde31e8d455bd07  785da7b3
PROOF 9.0.4  Panels  1.1 US  D 626962 5eb1efe3b0dd0b55  R 597872 cb903bb986aea8eb  785da7b3
PROOF 9.0.4  PowerPC Enabler 9.0.4  9.0.4 US  D 749985 192510dec815fa84  R 963754 d833d78c326b71af  785da7b3
PROOF 9.0.4  Scripting Additions:Desktop Printer Manager  1.0 US  D 66961 ee6d69a58821556e  R 8333 288ee454c789b518  785da7b3
PROOF 9.0.4  Scripting Additions:FileSharing Commands  9.0 US  D 0 -  R 23515 f1b7a3bae7695a67  785da7b3
PROOF 9.0.4  Scripting Additions:Keyboard Addition  8.3.2 US  D 0 -  R 12561 55176d911e97166a  785da7b3
PROOF 9.0.4  Scripting Additions:Keychain Scripting  2.0 US  D 52849 a43e1a7f066057c8  R 10190 2994a463e9cf864d  785da7b3
PROOF 9.0.4  Scripting Additions:MonitorDepth  1.0 US  D 0 -  R 2783 70099d3df9a1da8b  785da7b3
PROOF 9.0.4  Scripting Additions:Network Setup Scripting  1.1.1 US  D 136713 8c5242f721de4cf4  R 74996 4e92a7b9f7e3d60a  785da7b3
PROOF 9.0.4  Scripting Additions:Standard Additions  1.4.2 US  D 141764 61e190f95b6b74b5  R 40070 f51ad615f00ad45c  785da7b3
PROOF 9.0.4  Scripting Additions:URL Access Scripting  2.0 US  D 19917 4c27effdff627128  R 5098 6247cbcb2ac89840  785da7b3
PROOF 9.0.4  System  9.0 US  D 6284692 8081581886ff9955  R 8027867 183e87fba518956e  785da7b3
PROOF 9.0.4  System Resources  9.0.4 US  D 0 -  R 1018210 bcd97aa54f9def8c  785da7b3
PROOF 9.0.4  Text Encodings:Arabic Encodings  1.5 US  D 0 -  R 36206 3809c9dac4bdb944  785da7b3
PROOF 9.0.4  Text Encodings:Central European Encodings  1.5 US  D 0 -  R 31867 120e6db1ca936fad  785da7b3
PROOF 9.0.4  Text Encodings:Chinese Encodings  1.5 US  D 14984 382a35702a0259e4  R 264348 68c48833ed9369f6  785da7b3
PROOF 9.0.4  Text Encodings:Chinese Encodings Supplement  1.5 US  D 0 -  R 133685 53e8525d9413c301  785da7b3
PROOF 9.0.4  Text Encodings:Cyrillic Encodings  1.5 US  D 0 -  R 18159 1281c2c647f876e0  785da7b3
PROOF 9.0.4  Text Encodings:Greek Encodings  1.5 US  D 0 -  R 10556 6f906e348b8aca59  785da7b3
PROOF 9.0.4  Text Encodings:Hebrew Encodings  1.5 US  D 0 -  R 16793 54562ee35ec103ec  785da7b3
PROOF 9.0.4  Text Encodings:Indic Encodings  1.5 US  D 0 -  R 16240 a31fddf842b75a55  785da7b3
PROOF 9.0.4  Text Encodings:Japanese Encodings  1.5 US  D 16104 8db194bb98a979c8  R 196957 f7b63ebf87553f63  785da7b3
PROOF 9.0.4  Text Encodings:Korean Encodings  1.5 US  D 10488 d594ddabf0bcfca3  R 240065 fbad606b785f5aac  785da7b3
PROOF 9.0.4  Text Encodings:Symbol Encodings  1.5 US  D 0 -  R 10405 e0db444ee32d119d  785da7b3
PROOF 9.0.4  Text Encodings:Thai Encodings  1.5 US  D 0 -  R 7224 18eb23299055a9fa  785da7b3
PROOF 9.0.4  Text Encodings:Turkish Encodings  1.5 US  D 0 -  R 10626 4bdf4042a63d830b  785da7b3
PROOF 9.0.4  Text Encodings:Unicode Encodings  1.5 US  D 16760 7f31502cfa9516c3  R 5871 214d40e95a9b1d44  785da7b3
PROOF 9.0.4  Text Encodings:Western Language Encodings  1.5 US  D 0 -  R 58101 15ab7901f074d3ae  785da7b3
PROOF 9.2.2  Classic  - -  D 2477716 5564ee6aaf875766  R 789269 e2a7c296b3363220  a8e2efba
PROOF 9.2.2  Classic Support  2.2 US  D 196470 371976e0750fdf20  R 14463 5af5207094cd975a  a8e2efba
PROOF 9.2.2  Classic Support UI  2.2 US  D 253049 ecac1ab54d87d9aa  R 11630 1e2f77f03d900da7  a8e2efba
PROOF 9.2.2  Contextual Menu Items:Find CM Items  3.0.2 US  D 26370 6c57a2e83ca187d4  R 887 0ea4a75d400429ab  a8e2efba
PROOF 9.2.2  Contextual Menu Items:Folder Actions Menus  1.6 US  D 10367 8d17ac2c5348b95b  R 1546 52f56091b7f49a6c  a8e2efba
PROOF 9.2.2  Contextual Menu Items:UDFBridgeCMPlugin  1.5.3 US  D 5261 25ac7879ce59bc24  R 779 c81be9719d4ac969  a8e2efba
PROOF 9.2.2  Control Panels:Appearance  1.1.4 US  D 184011 ceaa69a2b29da3ec  R 452112 3103a1384aa98cae  a8e2efba
PROOF 9.2.2  Control Panels:AppleTalk  1.1 FR  D 99944 2936ab2cdf037ab1  R 112206 4506024356249740  a8e91f1d
PROOF 9.2.2  Control Panels:AppleTalk  1.1 US  D 99944 2936ab2cdf037ab1  R 111675 02204366d4426c0b  a8e2efba
PROOF 9.2.2  Control Panels:ColorSync  3.0.3 US  D 70640 1c8213850e20ccd6  R 39350 ee502735f3b7225d  a8e2efba
PROOF 9.2.2  Control Panels:Control Strip  2.0.3 US  D 19208 6a5d24a04acf7f0b  R 13573 83c3c3c2bb74102a  a8e2efba
PROOF 9.2.2  Control Panels:Date & Time  8.3.3 US  D 89804 161b4637684cd1a9  R 55529 12a8c9540acfc3e0  a8e2efba
PROOF 9.2.2  Control Panels:Extensions Manager  4.0.8 US  D 0 -  R 183895 267ad42ea883929b  a8e2efba
PROOF 9.2.2  Control Panels:File Exchange  3.0.5 US  D 251702 0c45c9ce43ae412e  R 355082 4938e19ae2b85a97  a8e2efba
PROOF 9.2.2  Control Panels:File Sharing  9.0.2 US  D 463117 6a9e7044db3b3335  R 64540 8a6699e092c3499b  a8e2efba
PROOF 9.2.2  Control Panels:General Controls  8.0.3 US  D 13560 1b9ef96a36f2f115  R 32400 8ac90077536e8680  a8e2efba
PROOF 9.2.2  Control Panels:Keyboard  8.6.2 US  D 0 -  R 93921 0f672e1f690a2719  a8e2efba
PROOF 9.2.2  Control Panels:Keychain Access  2.4.2 US  D 582813 9e56e98ec90ccfde  R 175582 ef0184ccbe79ab9b  a8e2efba
PROOF 9.2.2  Control Panels:Launcher  3.1.3 US  D 0 -  R 61556 d97cd3ecac177dbe  a8e2efba
PROOF 9.2.2  Control Panels:Memory  8.1.3 US  D 60052 50ef8b5d6b0450cc  R 22392 b759699ce97c9e9e  a8e2efba
PROOF 9.2.2  Control Panels:Numbers  7.1 FR  D 0 -  R 15965 4bf093d4238e3b3b  a8e91f1d
PROOF 9.2.2  Control Panels:Numbers  7.1 US  D 0 -  R 16037 d89dd6102a4e7081  a8e2efba
PROOF 9.2.2  Control Panels:QuickTime™ Settings  6.0.2 US  D 0 -  R 184501 19a8518b714d8534  a8e2efba
PROOF 9.2.2  Control Panels:Sound  8.5.8 US  D 85297 df4a965fb32a11ca  R 137725 557c9b301f980b0e  a8e2efba
PROOF 9.2.2  Control Panels:Startup Disk  9.2.6 US  D 132813 48e084dd0b6525a9  R 45952 34c10ada2db0b195  a8e2efba
PROOF 9.2.2  Control Panels:TCP/IP  2.5 US  D 116520 c0788e51ba5a7aa3  R 174296 743083bd2f427f86  a8e2efba
PROOF 9.2.2  Control Panels:Text  8.0 US  D 0 -  R 15570 d79f1f27e03ae071  a8e2efba
PROOF 9.2.2  Control Panels:Web Sharing  1.5.5 US  D 473811 0a0abee7ebdd337a  R 124313 256a12dd682f6007  a8e2efba
PROOF 9.2.2  Control Strip Modules:Battery Monitor  2.0.2 US  D 9930 fa61e04d9c383455  R 26643 2d67e29f8f474a64  a8e2efba
PROOF 9.2.2  Control Strip Modules:Energy Settings  3.0 US  D 7430 2c2f8721ecc422b2  R 8149 8e486649d7e47736  a8e2efba
PROOF 9.2.2  Control Strip Modules:Keychain Strip  2.2 US  D 0 -  R 18380 4ac58af5a11d18ab  a8e2efba
PROOF 9.2.2  Control Strip Modules:Media Bay  2.2 US  D 8186 ca3c97359048860d  R 24782 d40fb2458936645c  a8e2efba
PROOF 9.2.2  Control Strip Modules:Monitor BitDepth  2.5 US  D 7722 f3f478737e440eb4  R 4293 0e78807048c5bd63  a8e2efba
PROOF 9.2.2  Control Strip Modules:Monitor Resolution  2.5 US  D 13906 e4f69504adb677dd  R 4375 0f6f990a7095746b  a8e2efba
PROOF 9.2.2  Control Strip Modules:Printer Selector  2.2.1 US  D 0 -  R 7077 ff37bea5bce8a02d  a8e2efba
PROOF 9.2.2  Control Strip Modules:QuickTime Strip  6.0.2 US  D 0 -  R 14862 67c96e6adb33d712  a8e2efba
PROOF 9.2.2  Control Strip Modules:Remote Access Control Strip  4.0.2 US  D 0 -  R 28241 57df31761b9b6f16  a8e2efba
PROOF 9.2.2  Control Strip Modules:Sound Volume  2.0.5 US  D 7466 e44853cf52f9c1cd  R 4000 d6c22a2b70ce7585  a8e2efba
PROOF 9.2.2  Control Strip Modules:SoundSource Strip  1.3.2 US  D 7014 1b564d08f0f6d18e  R 4608 a594560ba1c145ca  a8e2efba
PROOF 9.2.2  Control Strip Modules:TV Mirroring  2.3.1 US  D 20654 86cbe9917f8c91d5  R 5688 150a3e0b17861cec  a8e2efba
PROOF 9.2.2  Control Strip Modules:Video Mirroring  2.0.4 US  D 5194 0cba5d9c17704ad2  R 4716 084d5949c2253cf1  a8e2efba
PROOF 9.2.2  Control Strip Modules:Web Sharing CS  1.5.5 US  D 21334 457ee722a5d555f1  R 20817 50440085971e9ef1  a8e2efba
PROOF 9.2.2  Control Strip Modules:iTunes Strip  2.0.4 US  D 0 -  R 6794 192a47d69e0a42f9  a8e2efba
PROOF 9.2.2  Extensions: EM Extension  4.0.7 US  D 0 -  R 5480 07ba0352d5a2d72f  a8e2efba
PROOF 9.2.2  Extensions:AMD  2.1.2 US  D 49410 1fa3e4d6b588ce79  R 918 3025e8503157d5ff  a8e2efba
PROOF 9.2.2  Extensions:About Apple Guide  2.0 US  D 1536 8cdb3f3b5404ebf9  R 2458 a715aca129da224b  a8e2efba
PROOF 9.2.2  Extensions:Apple Modem Tool  1.5.7 US  D 0 -  R 172168 d75e2cad7b4983e9  a8e2efba
PROOF 9.2.2  Extensions:Apple Monitor Plugins  2.2.1 US  D 33904 9fd31883f968a050  R 934638 5259024ee717e167  a8e2efba
PROOF 9.2.2  Extensions:Apple Packet Media Access  1.0.1 US  D 0 -  R 5387 5f746b5b0cfd09af  a8e2efba
PROOF 9.2.2  Extensions:Apple Photo Access  5.3.3 US  D 0 -  R 160324 cb5c43da84cc5f09  a8e2efba
PROOF 9.2.2  Extensions:AppleScript  1.8.3 US  D 734826 9982bc40b2c9f5fc  R 106343 00844c6fd30641dd  a8e2efba
PROOF 9.2.2  Extensions:AppleShare  3.9.4 US  D 109664 f648e06f4dc2aed5  R 495953 6d1867161142ca25  a8e2efba
PROOF 9.2.2  Extensions:AppleShare  3.9.4 US  D 109664 f648e06f4dc2aed5  R 495967 9dbbd3a6bf31b3ac  a8e2efba
PROOF 9.2.2  Extensions:Application Switcher  1.0 US  D 80825 5aebfb4f923d62bf  R 6200 536e2eec8db2ce2e  a8e2efba
PROOF 9.2.2  Extensions:Audio CD Access  5.3.4 US  D 0 -  R 11655 c721ddc5b7b1edea  a8e2efba
PROOF 9.2.2  Extensions:Authoring Support  1.1.9 US  D 712424 eb76ee1ece5773f2  R 34054 41233b0a8c74a420  a8e2efba
PROOF 9.2.2  Extensions:CarbonLib  1.6.1 US  D 3521726 2570d44479c03a7f  R 602358 a2c19440a420abd6  a8e2efba
PROOF 9.2.2  Extensions:Classic RAVE  1.8.1 US  D 71218 6b4a74c3dc7f6b3e  R 715 3bfdeac6f45783c8  a8e2efba
PROOF 9.2.2  Extensions:Color Picker  2.1.1 FR  D 6400 0092b0702f5a1d1b  R 492861 d90ff8b40a723dc0  a8e91f1d
PROOF 9.2.2  Extensions:Color Picker  2.1.1 US  D 6400 0092b0702f5a1d1b  R 492081 64954b3c0dc3df09  a8e2efba
PROOF 9.2.2  Extensions:ColorSync Extension  3.0.4 US  D 426762 5725a3a2ba6caa24  R 420343 79a5c9110425b2a9  a8e2efba
PROOF 9.2.2  Extensions:Contextual Menu Extension  1.0.2 US  D 66663 a8d6db0baa158639  R 8112 2a1fa95a80dc5471  a8e2efba
PROOF 9.2.2  Extensions:Control Strip Extension  2.0.3 US  D 3368 3ded6e56a2c79341  R 73481 ffe2c179e2172ac5  a8e2efba
PROOF 9.2.2  Extensions:DNSPlugin  1.1.3 US  D 116029 121ffe3a5a41fae6  R 2811 dec2f57bbc46bd16  a8e2efba
PROOF 9.2.2  Extensions:DVDRuntimeLib  2.7 US  D 1118391 f65cce76cd3ce52d  R 2352 f9540f71a4f01f88  a8e2efba
PROOF 9.2.2  Extensions:Default Calibrator  3.0.4 US  D 54908 f5debcafc659aafd  R 179963 445d8eae7390ab37  a8e2efba
PROOF 9.2.2  Extensions:Desktop PrintMonitor  2.2.1 US  D 62710 0a584387175ed972  R 15571 6cf70d9ce75bf733  785da7b3
PROOF 9.2.2  Extensions:Desktop PrintMonitor  2.2.1 US  D 62710 0a584387175ed972  R 15573 b440f8efbc2fb11e  a8e2efba
PROOF 9.2.2  Extensions:Desktop Printer Spooler  2.2.1 US  D 64151 4abf9bd1a8431bef  R 5343 258d2967cb2079fa  a8e2efba
PROOF 9.2.2  Extensions:Disc Burner Extension  1.0.2 US  D 4282 d867f5b72ec3b67d  R 201049 75b0c8884961ba43  a8e2efba
PROOF 9.2.2  Extensions:DrawSprocketLib  1.7.8 US  D 116162 7920cb82edc0e571  R 4332 a4b30c6852a83358  a8e2efba
PROOF 9.2.2  Extensions:File Sharing Extension  7.6.8 US  D 0 -  R 203737 e4d4f448362f3851  a8e2efba
PROOF 9.2.2  Extensions:File Sharing Library  9.0.2 US  D 58401 3e6fb78ff1158e71  R 4531 40062b3cf4e8823b  a8e2efba
PROOF 9.2.2  Extensions:Find:English Stopwords  3.0.2 US  D 4637 fbbb82fe60ceb0b1  R 3209 7e4fe09389c90f8f  a8e2efba
PROOF 9.2.2  Extensions:Find:English Substitutions  3.0.2 US  D 1799 59587f86db2ebc02  R 3209 c1f503082a13db45  a8e2efba
PROOF 9.2.2  Extensions:Find:StopExts  3.0.2 US  D 451 faae4714f9fac85a  R 3255 1170ce2cf2062d43  a8e2efba
PROOF 9.2.2  Extensions:Find:StopTypes  3.0.2 US  D 752 c49ed9af3f6c6a5f  R 3257 aa9176f8db03f655  a8e2efba
PROOF 9.2.2  Extensions:Find:Western European Abbreviations  3.0.2 US  D 2145 53ae7e893cf8ab3e  R 3212 26f509a4d6dffcd0  a8e2efba
PROOF 9.2.2  Extensions:Find:Western European Stopwords  3.0.2 US  D 7012 74adbad482bef0fa  R 3273 7150ea55fa2f1cff  a8e2efba
PROOF 9.2.2  Extensions:Folder Actions  1.6 US  D 21088 758802269e99bd5b  R 5231 c757fb272a784864  a8e2efba
PROOF 9.2.2  Extensions:FontSync Extension  2.0 US  D 120940 3c557de5df392024  R 8134 746d5692d9827022  a8e2efba
PROOF 9.2.2  Extensions:Foreign File Access  5.3.3 US  D 0 -  R 39562 d73a8b13b8b328b7  a8e2efba
PROOF 9.2.2  Extensions:HTMLRenderingLib  1.0.4 US  D 471570 876032ed5aff342f  R 7988 5ed407e84ec0f789  a8e2efba
PROOF 9.2.2  Extensions:Heidelberg CMM  3.0.1 US  D 0 -  R 184951 2410de8537acd9f6  a8e2efba
PROOF 9.2.2  Extensions:ISO 9660 File Access  5.3.3 US  D 0 -  R 19615 672714ad5aec2c0d  a8e2efba
PROOF 9.2.2  Extensions:InputSprocket Classic  1.9 US  D 47996 e6744133cbb77767  R 8406 b6539cfbf5ef08c7  a8e2efba
PROOF 9.2.2  Extensions:InputSprocket Extension  1.7.3 US  D 410824 b4f396b87210baf1  R 98677 1e7686cb0f737664  a8e2efba
PROOF 9.2.2  Extensions:Internet Config Extension  2.0.7 US  D 27708 6d0b4f132e4c5c9e  R 85616 6840feb0e50f74f3  a8e2efba
PROOF 9.2.2  Extensions:LDAP Client Library  1.0 US  D 269886 4a0c0283e4cb26d2  R 907 885d865d038e891a  a8e2efba
PROOF 9.2.2  Extensions:LDAPPlugin  1.1.3 US  D 72414 38c5d5a32b139550  R 4349 3893ead05c5ab3ac  a8e2efba
PROOF 9.2.2  Extensions:MRJ Libraries:MRJ Symantec JITC  2.2.6 US  D 625642 872e13245fe45f68  R 620 7dc31069d263f905  a8e2efba
PROOF 9.2.2  Extensions:MRJ Libraries:MRJLib  2.2.6 US  D 1871316 8d0917820d61fa03  R 16680 720fc49077980071  a8e2efba
PROOF 9.2.2  Extensions:Mac OS Tutorial Launcher  2.0 US  D 1536 5c6aa73a4f3b9c70  R 2018 c635e417d9c6ebaf  a8e2efba
PROOF 9.2.2  Extensions:Macintosh Guide  4.0.1 US  D 2560 f0164dc4bea93a19  R 2719 df475db2415a7f48  a8e2efba
PROOF 9.2.2  Extensions:Multiprocessing:Apple CPU Plugins  4.0.1 US  D 0 -  R 79889 aa2efa4c98db6e2f  a8e2efba
PROOF 9.2.2  Extensions:NBP Plugin  1.1.3 US  D 29971 4b41db0d75f00e30  R 1649 780eab66ca04a552  a8e2efba
PROOF 9.2.2  Extensions:NSL UI Library  1.1.3 US  D 602228 9d86d564250714be  R 52213 c41cc1e6512cc31d  a8e2efba
PROOF 9.2.2  Extensions:NetSprocketLib  1.7.1 US  D 154922 d7646f9362dbd45b  R 7034 26399b4ddb0edb72  a8e2efba
PROOF 9.2.2  Extensions:Network Setup Extension  1.3.3 US  D 497231 0d448e4d43ea3bd6  R 29619 6b73ab304aaffeb6  a8e2efba
PROOF 9.2.2  Extensions:Open Transport  2.8.3 US  D 1120922 973b8e9e1db3c3b8  R 254374 f8265e5a0eff2791  a8e2efba
PROOF 9.2.2  Extensions:Open Transport ASLM Modules  2.8.3 US  D 0 -  R 622562 8b23a081270d7339  a8e2efba
PROOF 9.2.2  Extensions:OpenGLEngine  1.2.4 US  D 716021 df4dbb7d3dcfa1fa  R 3140 1cdba1e13b8477a7  a8e2efba
PROOF 9.2.2  Extensions:OpenGLLibrary  1.2.5 US  D 233966 ec9a99787306f3ff  R 3151 0f153333211c2b4b  a8e2efba
PROOF 9.2.2  Extensions:OpenGLMemory  1.2.4 US  D 10370 9650ce61caf1e99e  R 3140 aef604dc055eaf27  a8e2efba
PROOF 9.2.2  Extensions:OpenGLRenderer  1.2.4 US  D 2869768 679d3cd4e01f45df  R 3452 697d5a00227a7a6c  a8e2efba
PROOF 9.2.2  Extensions:OpenGLUtility  1.2.4 US  D 214786 d92c1f944bba93ad  R 3140 a5dec0f042b02790  a8e2efba
PROOF 9.2.2  Extensions:OpenTpt Serial Arbitrator  4.0.2 US  D 0 -  R 7755 83608d95a7e36f47  a8e2efba
PROOF 9.2.2  Extensions:PrintMonitor  7.1.4 US  D 0 -  R 64127 3e1547cd97b250de  a8e2efba
PROOF 9.2.2  Extensions:QD3DCustomElements  1.6 US  D 14053 5cd5a63029890e0d  R 754 77a7f6d53be78974  a8e2efba
PROOF 9.2.2  Extensions:QuickDraw™ 3D  1.6 US  D 1260863 0cf8e2836daeb45b  R 10096 884d611e84eefc6f  a8e2efba
PROOF 9.2.2  Extensions:QuickDraw™ 3D IR  1.6 US  D 208659 1f6ca7792047a8d4  R 5641 adf3729ee85005dc  a8e2efba
PROOF 9.2.2  Extensions:QuickDraw™ 3D RAVE  1.8.1 US  D 275241 da95c5082ac6940d  R 802 64fa139ac1e50ea1  a8e2efba
PROOF 9.2.2  Extensions:QuickDraw™ 3D Viewer  1.6 US  D 73636 930ac9e9305eeda7  R 52179 5e969da70a20b571  a8e2efba
PROOF 9.2.2  Extensions:QuickTime Extensions:QuickTime Authoring  6.0.2 US  D 0 -  R 2014822 6861b1fdf523eb33  a8e2efba
PROOF 9.2.2  Extensions:QuickTime Extensions:QuickTime Capture  6.0.2 US  D 0 -  R 285395 aee86e8ec59c0630  a8e2efba
PROOF 9.2.2  Extensions:QuickTime Extensions:QuickTime Effects  6.0.2 US  D 0 -  R 578035 46efc2d6a598297f  a8e2efba
PROOF 9.2.2  Extensions:QuickTime Extensions:QuickTime Essentials  6.0.2 US  D 0 -  R 536710 4fc2f0b596ae7780  a8e2efba
PROOF 9.2.2  Extensions:QuickTime Extensions:QuickTime Image  6.0.3 US  D 147686 293489739591596b  R 485009 3248e5eaca4e734c  a8e2efba
PROOF 9.2.2  Extensions:QuickTime Extensions:QuickTime Internet Extras  6.0.2 US  D 0 -  R 656221 bc3ab66fa428e8ed  a8e2efba
PROOF 9.2.2  Extensions:QuickTime Extensions:QuickTime Java Extras  6.0.2 US  D 0 -  R 12014 3c3ba8db4d2fe511  a8e2efba
PROOF 9.2.2  Extensions:QuickTime Extensions:QuickTime MPEG4  6.0.2 US  D 0 -  R 419990 c8cd6c3508dc2a25  a8e2efba
PROOF 9.2.2  Extensions:QuickTime Extensions:QuickTime MPEG4 Authoring  6.0.2 US  D 0 -  R 484244 2a9b00addaaaa55e  a8e2efba
PROOF 9.2.2  Extensions:QuickTime Extensions:QuickTime Music  6.0.2 US  D 0 -  R 894916 c80c85501b583bf7  a8e2efba
PROOF 9.2.2  Extensions:QuickTime Extensions:QuickTime Player Extras  6.0.2 US  D 0 -  R 208971 4218e07c3113d18a  a8e2efba
PROOF 9.2.2  Extensions:QuickTime Extensions:QuickTime QD3D  6.0.2 US  D 0 -  R 79976 d7491122eb9bb5c9  a8e2efba
PROOF 9.2.2  Extensions:QuickTime Extensions:QuickTime Streaming  6.0.2 US  D 198964 b9e57451ab3c7632  R 1140684 d25e0e5ac2f6aaa8  a8e2efba
PROOF 9.2.2  Extensions:QuickTime Extensions:QuickTime Streaming Authoring  6.0.2 US  D 0 -  R 442355 6f2ea779b18258ce  a8e2efba
PROOF 9.2.2  Extensions:QuickTime Extensions:QuickTime Streaming Broadcast  6.0.2 US  D 0 -  R 358257 e4f5bcbf0c2cd8b1  a8e2efba
PROOF 9.2.2  Extensions:QuickTime Extensions:QuickTime Streaming Extras  6.0.2 US  D 0 -  R 67548 7d5fc25e98d332aa  a8e2efba
PROOF 9.2.2  Extensions:QuickTime Extensions:QuickTime VR Authoring  6.0.2 US  D 0 -  R 229533 443d118a8c23cce3  a8e2efba
PROOF 9.2.2  Extensions:QuickTime Extensions:QuickTime Web Helper  6.0.2 US  D 165663 36f4d6cf0f40698a  R 147162 c5538d32aa7eaefd  a8e2efba
PROOF 9.2.2  Extensions:QuickTime Extensions:iTunes QuickTime Extension  2.0.4 US  D 0 -  R 8942 ab8a5eae1ecabd66  a8e2efba
PROOF 9.2.2  Extensions:QuickTime™  6.0.3 US  D 637076 75bdc473793c7ad1  R 565082 6910d80bd1fcd5ff  a8e2efba
PROOF 9.2.2  Extensions:QuickTime™ MPEG Extension  6.0.2 US  D 3166 ae747e38bc54741c  R 418482 2b6b90337284c9ac  a8e2efba
PROOF 9.2.2  Extensions:QuickTime™ Musical Instruments  6.0.2 US  D 1996068 3f85a6b2c7665f18  R 10866 c08d33a0a41309ca  a8e2efba
PROOF 9.2.2  Extensions:QuickTime™ PowerPlug  6.0.3 US  D 270398 3c7647fd219a99f3  R 1975754 5d62f54df272ad8b  a8e2efba
PROOF 9.2.2  Extensions:QuickTime™ VR  6.0.2 US  D 16282 eb9992b5ace3d821  R 401293 97505b632e91bbae  a8e2efba
PROOF 9.2.2  Extensions:SDAP Authoring Support  1.0.1 US  D 37756 56a2acebbdd206ea  R 101192 a7856bfb501ff35b  a8e2efba
PROOF 9.2.2  Extensions:SLPPlugin  1.1.4 US  D 214792 b67835eb85212a7f  R 3255 26512e737d87a1b9  a8e2efba
PROOF 9.2.2  Extensions:SOMobjects™ for Mac OS  2.0.8 US  D 128944 54583c3e326feb93  R 5789 d27b0276e98e1883  a8e91f1d
PROOF 9.2.2  Extensions:SOMobjects™ for Mac OS  2.0.8 US  D 129152 522ec2c4ce12a99b  R 5782 0d47195c46641ced  a8e2efba
PROOF 9.2.2  Extensions:Security Cert Module  2.4 US  D 305982 abb6185814196574  R 9122 9385b85241525f32  a8e2efba
PROOF 9.2.2  Extensions:Security Library  2.4 US  D 1032178 f1ef488a47a7e38e  R 92586 64280836f17caa7b  a8e2efba
PROOF 9.2.2  Extensions:Security Manager  2.4 US  D 297030 f8a1b8d48db39e8a  R 2766 bc6fe17983299eaf  a8e2efba
PROOF 9.2.2  Extensions:Security Policy Module  2.4 US  D 191742 132bd12df81869b1  R 4272 ac3a6cd8e5950e79  a8e2efba
PROOF 9.2.2  Extensions:Security Storage Module  2.4 US  D 499294 d4ab57a5c8ba87fb  R 83178 e5040b4b7787877d  a8e2efba
PROOF 9.2.2  Extensions:Serial Tool  1.0.2a1 US  D 0 -  R 32893 c00690de81cf89d2  a8e2efba
PROOF 9.2.2  Extensions:Setup Assistant API  1.0 US  D 117586 28f321271c7880c1  R 11654 a6db65dbfda831a2  a8e2efba
PROOF 9.2.2  Extensions:Setup Assistant Launcher  2.1.5 US  D 0 -  R 4772 1e798f05eb7c0bf2  a8e2efba
PROOF 9.2.2  Extensions:Setup Internet Support  2.1.2 US  D 390823 55909cec0ac785d4  R 134867 994f9295997c1ad9  a8e2efba
PROOF 9.2.2  Extensions:Setup Modem Selector  3.0 US  D 63736 de4d8eb100ab1fb1  R 3208 2f7b4e95a78ce0dc  a8e2efba
PROOF 9.2.2  Extensions:Shared Library Manager  2.0.2 US  D 0 -  R 168383 02a35cde9e3ac377  a8e2efba
PROOF 9.2.2  Extensions:Shared Library Manager PPC  2.0.2 US  D 0 -  R 212278 0cc49572e453b88b  a8e2efba
PROOF 9.2.2  Extensions:SimpleText Guide  1.0.2 US  D 236032 f429e254dfd02e79  R 130407 ecfa9e00a1378dcb  a8e2efba
PROOF 9.2.2  Extensions:Sound Manager  3.7.1 US  D 19522 bc8474c3bca3764b  R 408714 05b210995752baa0  a8e2efba
PROOF 9.2.2  Extensions:SoundSpace2Lib  2.0.4 US  D 10342 9d1832afd340887d  R 589 4e11c5fc8bbf1eab  a8e2efba
PROOF 9.2.2  Extensions:SoundSprocket Filter  1.7.1 US  D 0 -  R 76444 131b593d8c5a73fe  785da7b3
PROOF 9.2.2  Extensions:SoundSprocketLib  1.7.1 US  D 18082 c89d5e865471637e  R 3793 c63906d6d6b18a62  785da7b3
PROOF 9.2.2  Extensions:System Monitor Plugins  8.6.4 US  D 0 -  R 295258 14186893dd158322  a8e2efba
PROOF 9.2.2  Extensions:TTY Tool  1.0.1 US  D 0 -  R 65460 465c149d4ca02ca1  a8e2efba
PROOF 9.2.2  Extensions:Text Encoding Converter  1.6 US  D 157136 41f62e556c71b66f  R 729738 541f87114b88c8d7  a8e2efba
PROOF 9.2.2  Extensions:Text Tool  1.0.1 US  D 0 -  R 26076 8f6b99e356d17886  a8e2efba
PROOF 9.2.2  Extensions:Theater Mode  2.1 US  D 41912 7dfb4884caa6f015  R 13270 30b8778301fe6e4f  a8e2efba
PROOF 9.2.2  Extensions:Type 1 Scaler  1.0.1 US  D 554407 c7e0106bee2d25d6  R 1031 23fd04028dbe639b  a8e2efba
PROOF 9.2.2  Extensions:UDF Volume Access  1.5.3 US  D 330308 ce296d955c357a6b  R 43548 042446e338da360d  a8e2efba
PROOF 9.2.2  Extensions:URL Access  2.5 US  D 495797 f302ca4340fe9fb0  R 11955 abcd2fd6cc052856  a8e2efba
PROOF 9.2.2  Extensions:VT102 Tool  1.0.2 US  D 0 -  R 162854 9d2f0f00be7c3787  a8e2efba
PROOF 9.2.2  Extensions:Voice Verification  1.0.2 US  D 286002 854dffac20989c5f  R 331359 f035f4723111645d  a8e2efba
PROOF 9.2.2  Extensions:Web Sharing Extension  1.5.5 US  D 328201 af2f39f7c2c6037e  R 49357 7b3ed762c766aa38  a8e2efba
PROOF 9.2.2  Extensions:XMODEM Tool  1.1 US  D 0 -  R 69204 d1b944d9f1915c5f  a8e2efba
PROOF 9.2.2  Extensions:iTunes Extension  2.0.4 US  D 0 -  R 26744 3f5245d4f40cf686  a8e2efba
PROOF 9.2.2  Finder  9.2 US  D 1914636 19b69177e5c02c1c  R 524729 905dc8764f26f0b5  a8e2efba
PROOF 9.2.2  Login  1.4.1 US  D 0 -  R 698309 8f5994705a554191  a8e2efba
PROOF 9.2.2  MacTCP DNR  1.0 US  D 0 -  R 3551 3fde31e8d455bd07  a8e2efba
PROOF 9.2.2  Panels  1.4.1 US  D 647391 da223428f37f582a  R 643537 bf5ef3c517375fac  a8e2efba
PROOF 9.2.2  Scripting Additions:Desktop Printer Manager  1.0 US  D 66961 ee6d69a58821556e  R 8335 288ee454c789b518  a8e2efba
PROOF 9.2.2  Scripting Additions:FileSharing Commands  9.0.1 US  D 0 -  R 23546 93ecf409640f4daa  a8e2efba
PROOF 9.2.2  Scripting Additions:Keyboard Addition  8.3.2 US  D 0 -  R 12563 55176d911e97166a  a8e2efba
PROOF 9.2.2  Scripting Additions:Keychain Scripting  2.4 US  D 98936 dcb484b644f76524  R 10662 4df22a21d4e39c24  a8e2efba
PROOF 9.2.2  Scripting Additions:MonitorDepth  1.0 US  D 0 -  R 2785 70099d3df9a1da8b  a8e2efba
PROOF 9.2.2  Scripting Additions:Network Setup Scripting  1.3.1 US  D 143987 41c4619fc3cfb3e6  R 74170 6bda19eaa63ec98c  a8e2efba
PROOF 9.2.2  Scripting Additions:Sound Scripting  8.5.6 US  D 21558 bc99bac53c158a62  R 4268 4598e99b81245304  a8e2efba
PROOF 9.2.2  Scripting Additions:Standard Additions  1.8.3 US  D 140912 d339d097076c96cf  R 41188 ca3570c204e80be1  a8e2efba
PROOF 9.2.2  Scripting Additions:URL Access Scripting  2.5 US  D 19917 3a15e84d07f64e21  R 5102 234b557f376aac05  a8e2efba
PROOF 9.2.2  System  9.2.2 US  D 7193280 a24d333989e6ec4a  R 7070135 7be2bc40c35cd388  a8e2efba
PROOF 9.2.2  System Resources  9.2.2 US  D 0 -  R 1047655 dbeb7c216ae7e171  a8e2efba
PROOF 9.2.2  Text Encodings:Arabic Encodings  1.6 US  D 0 -  R 36502 5cc1bf56d43fee7a  a8e2efba
PROOF 9.2.2  Text Encodings:Central European Encodings  1.6 US  D 0 -  R 37196 41da77fcf5006912  a8e2efba
PROOF 9.2.2  Text Encodings:Chinese Encodings  1.6 US  D 16328 8ea83a7c3be85725  R 264476 6cfa9753c8fb8c98  a8e2efba
PROOF 9.2.2  Text Encodings:Chinese Encodings Supplement  1.6 US  D 0 -  R 133785 ece81537bb8f917f  a8e2efba
PROOF 9.2.2  Text Encodings:Cyrillic Encodings  1.6 US  D 0 -  R 18455 73b98090287e8bdf  a8e2efba
PROOF 9.2.2  Text Encodings:Greek Encodings  1.6 US  D 0 -  R 10688 ce74e73090a1668b  a8e2efba
PROOF 9.2.2  Text Encodings:Hebrew Encodings  1.6 US  D 0 -  R 16945 e897afe789aaf91c  a8e2efba
PROOF 9.2.2  Text Encodings:Indic Encodings  1.6 US  D 0 -  R 16396 9fbed8ea0fd5b60c  a8e2efba
PROOF 9.2.2  Text Encodings:Japanese Encodings  1.6 US  D 16152 bdefa2391d9e9df6  R 197257 fb5de68f88113b04  a8e2efba
PROOF 9.2.2  Text Encodings:Korean Encodings  1.6 US  D 11768 a7b91b5a295ec9e3  R 240221 54f2a4516ccf2487  a8e2efba
PROOF 9.2.2  Text Encodings:Symbol Encodings  1.6 US  D 0 -  R 13553 306bd74a0ae5b24e  a8e2efba
PROOF 9.2.2  Text Encodings:Thai Encodings  1.6 US  D 0 -  R 7324 3c3b1bfb1d54c703  a8e2efba
PROOF 9.2.2  Text Encodings:Turkish Encodings  1.6 US  D 0 -  R 14391 8bd7307b4d6f0736  a8e2efba
PROOF 9.2.2  Text Encodings:Unicode Encodings  1.6 US  D 16872 4897775d1b019f71  R 6755 6b99401505a5db3b  a8e2efba
PROOF 9.2.2  Text Encodings:Western Language Encodings  1.6 US  D 0 -  R 61809 d68982c1b9b3a813  a8e2efba
*/

#endif
