/* Ressources de PlumeWeb. Écrit en UTF-8, converti en MacRoman (iconv)
 * avant Rez. */
#define DLOG_RezTemplateVersion 1
#define ALRT_RezTemplateVersion 1
#include "Processes.r"
#include "Dialogs.r"
#include "ControlDefinitions.r"
#include "Finder.r"
#include "Icons.r"
#include "MacTypes.r"

/* Mémoire : 4 Mo souhaités, 2,5 Mo minimum. Pages, images et fichiers reçus
 * vont dans la mémoire libre du Mac (mémoire temporaire), pas ici. */
resource 'SIZE' (-1) {
	reserved, acceptSuspendResumeEvents, reserved, canBackground,
	doesActivateOnFGSwitch, backgroundAndForeground, dontGetFrontClicks,
	ignoreChildDiedEvents, is32BitCompatible, isHighLevelEventAware,
	onlyLocalHLEvents, notStationeryAware, dontUseTextEditServices,
	reserved, reserved, reserved,
	4096 * 1024,
	2560 * 1024
};

/* Préférences (128 : français ; 131 : anglais, mêmes numéros d'éléments) */
resource 'DLOG' (128) {
	{ 0, 0, 310, 440 }, movableDBoxProc, invisible, noGoAway, 0x0, 128, "Préférences", centerMainScreen
};
resource 'dlgx' (128) { versionZero { kDialogFlagsUseThemeBackground + kDialogFlagsUseThemeControls } };
resource 'DITL' (128) {
	{
		{ 276, 350, 296, 424 }, Button { enabled, "OK" };
		{ 276, 260, 296, 334 }, Button { enabled, "Annuler" };
		{ 12, 16, 28, 300 }, StaticText { disabled, "Page d'accueil (bouton maison) :" };
		{ 32, 19, 48, 421 }, EditText { enabled, "" };
		{ 60, 16, 76, 424 }, StaticText { disabled, "Page d'un nouvel onglet :" };
		{ 80, 19, 96, 421 }, EditText { enabled, "" };
		{ 108, 16, 124, 424 }, StaticText { disabled, "Page de recherche (bouton loupe) :" };
		{ 128, 19, 144, 421 }, EditText { enabled, "" };
		{ 156, 16, 172, 424 }, StaticText { disabled, "Moteur de recherche (vide : DuckDuckGo) :" };
		{ 176, 19, 192, 421 }, EditText { enabled, "" };
		{ 208, 16, 224, 74 }, StaticText { disabled, "Langue :" };
		{ 207, 76, 225, 160 }, RadioButton { enabled, "Français" };
		{ 207, 164, 225, 250 }, RadioButton { enabled, "English" };
		{ 8, 304, 28, 424 }, Button { enabled, "Page affichée" };
		{ 234, 16, 266, 424 }, StaticText { disabled, "" }
	}
};
resource 'DLOG' (131) {
	{ 0, 0, 310, 440 }, movableDBoxProc, invisible, noGoAway, 0x0, 131, "Preferences", centerMainScreen
};
resource 'dlgx' (131) { versionZero { kDialogFlagsUseThemeBackground + kDialogFlagsUseThemeControls } };
resource 'DITL' (131) {
	{
		{ 276, 350, 296, 424 }, Button { enabled, "OK" };
		{ 276, 260, 296, 334 }, Button { enabled, "Cancel" };
		{ 12, 16, 28, 300 }, StaticText { disabled, "Home page (house button):" };
		{ 32, 19, 48, 421 }, EditText { enabled, "" };
		{ 60, 16, 76, 424 }, StaticText { disabled, "New tab page:" };
		{ 80, 19, 96, 421 }, EditText { enabled, "" };
		{ 108, 16, 124, 424 }, StaticText { disabled, "Search page (magnifier button):" };
		{ 128, 19, 144, 421 }, EditText { enabled, "" };
		{ 156, 16, 172, 424 }, StaticText { disabled, "Search engine (empty: DuckDuckGo):" };
		{ 176, 19, 192, 421 }, EditText { enabled, "" };
		{ 208, 16, 224, 86 }, StaticText { disabled, "Language:" };
		{ 207, 88, 225, 172 }, RadioButton { enabled, "Français" };
		{ 207, 176, 225, 262 }, RadioButton { enabled, "English" };
		{ 8, 304, 28, 424 }, Button { enabled, "Current Page" };
		{ 234, 16, 266, 424 }, StaticText { disabled, "" }
	}
};

/* Alerte : ^0 = première ligne, ^1 = détails */
resource 'ALRT' (129) {
	{ 0, 0, 140, 420 }, 129,
	{ OK, visible, silent; OK, visible, silent; OK, visible, silent; OK, visible, silent },
	alertPositionMainScreen
};
resource 'DITL' (129) {
	{
		{ 108, 330, 128, 404 }, Button { enabled, "OK" };
		{ 10, 20, 42, 404 }, StaticText { disabled, "^0" };
		{ 48, 20, 100, 404 }, StaticText { disabled, "^1" }
	}
};

/* Signature : l'application (128) et ses onglets (129) */
data 'PlWb' (0, "Owner resource") { $"00" };
resource 'BNDL' (128) {
	'PlWb', 0,
	{
		'ICN#', { 0, 128; 1, 129 };
		'FREF', { 0, 128; 1, 129 }
	}
};
resource 'FREF' (128) { 'APPL', 0, "" };
resource 'FREF' (129) { 'PTab', 1, "" };

resource 'vers' (1) {
	0x01, 0x00, beta, 0x03, verFrance, "1.0b3", "1.0b3, Espace Lollini"
};
resource 'vers' (2) {
	0x01, 0x00, beta, 0x03, verFrance, "1.0b3", "PlumeWeb 1.0b3"
};

#include "icones.r"
