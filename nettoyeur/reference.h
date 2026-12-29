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

#endif
