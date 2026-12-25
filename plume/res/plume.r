/* Ressources de Plume. Ce fichier est écrit en UTF-8 et converti en
 * MacRoman (iconv) avant Rez : les accents arrivent intacts sous Mac OS 9. */

#define DLOG_RezTemplateVersion 1
#define ALRT_RezTemplateVersion 1
#include "Processes.r"
#include "Dialogs.r"
#include "ControlDefinitions.r"
#include "Finder.r"
#include "Icons.r"
#include "MacTypes.r"

/* Mémoire : 2 Mo souhaités, 1,5 Mo minimum. Mesuré sur G5 (1.0d7) :
 * environ 360 Ko utilisés au plus ; 1.0d12 ajoute le décodage des images
 * (code : environ 300 Ko). Images, vignettes et fichiers reçus vont dans
 * la mémoire libre du Mac (mémoire temporaire), pas dans la partition ;
 * 1.0d15 : les pages web aussi (réponse, document lu) ; dans la partition,
 * seulement la page montrée par TextEdit (28 000 caractères au plus).
 * Le code s'ajoute à la partition quand la mémoire virtuelle est coupée. */
resource 'SIZE' (-1) {
	reserved, acceptSuspendResumeEvents, reserved, canBackground,
	doesActivateOnFGSwitch, backgroundAndForeground, dontGetFrontClicks,
	ignoreChildDiedEvents, is32BitCompatible, isHighLevelEventAware,
	onlyLocalHLEvents, notStationeryAware, dontUseTextEditServices,
	reserved, reserved, reserved,
	2048 * 1024,
	1536 * 1024
};

/* Onglets */
resource 'tab#' (128) {
	versionZero {
		{
			0, "Chat";
			0, "Traduction";
			0, "Reformuler";
			0, "Web";
			0, "Images"
		}
	}
};

resource 'tab#' (129) {
	versionZero {
		{
			0, "Chat";
			0, "Translation";
			0, "Rewrite";
			0, "Web";
			0, "Images"
		}
	}
};

/* Préférences et connexion (128 : français ; 131 : anglais, mêmes numéros d'éléments) */
resource 'DLOG' (128) {
	{ 0, 0, 436, 480 }, movableDBoxProc, invisible, noGoAway, 0x0, 128,
	"Préférences et connexion", centerMainScreen
};
resource 'dlgx' (128) {
	versionZero { kDialogFlagsUseThemeBackground + kDialogFlagsUseThemeControls }
};
resource 'DITL' (128) {
	{
		{ 402, 390, 422, 464 }, Button { enabled, "OK" };
		{ 402, 300, 422, 374 }, Button { enabled, "Annuler" };
		{ 12, 16, 28, 464 }, StaticText { disabled, "Clé API (à créer sur console.anthropic.com) :" };
		{ 34, 19, 66, 461 }, EditText { enabled, "" };
		{ 80, 16, 96, 80 }, StaticText { disabled, "Modèle :" };
		{ 80, 83, 96, 290 }, EditText { enabled, "" };
		{ 77, 310, 97, 464 }, Button { enabled, "Tester la connexion" };
		{ 102, 16, 118, 464 }, StaticText { disabled, "Le test se déroule dans la fenêtre principale (ligne d'état en bas)." };
		{ 146, 16, 178, 464 }, StaticText { disabled, "Consignes générales, pour le chat, la traduction et la reformulation (contexte, style, ce que Claude doit savoir) :" };
		{ 182, 19, 246, 461 }, EditText { enabled, "" };
		{ 258, 16, 274, 464 }, StaticText { disabled, "Consignes propres à la traduction :" };
		{ 278, 19, 326, 461 }, EditText { enabled, "" };
		{ 338, 16, 356, 464 }, StaticText { disabled, "Internet : case « Sur Internet » du chat, pour un message à la fois." };
		{ 369, 16, 385, 74 }, StaticText { disabled, "Langue :" };
		{ 368, 76, 386, 156 }, RadioButton { enabled, "Français" };
		{ 368, 158, 386, 240 }, RadioButton { enabled, "English" };
		{ 120, 16, 136, 464 }, StaticText { disabled, "" }
	}
};

resource 'DLOG' (131) {
	{ 0, 0, 436, 480 }, movableDBoxProc, invisible, noGoAway, 0x0, 131,
	"Preferences and Connection", centerMainScreen
};
resource 'dlgx' (131) {
	versionZero { kDialogFlagsUseThemeBackground + kDialogFlagsUseThemeControls }
};
resource 'DITL' (131) {
	{
		{ 402, 390, 422, 464 }, Button { enabled, "OK" };
		{ 402, 300, 422, 374 }, Button { enabled, "Cancel" };
		{ 12, 16, 28, 464 }, StaticText { disabled, "API key (create one at console.anthropic.com):" };
		{ 34, 19, 66, 461 }, EditText { enabled, "" };
		{ 80, 16, 96, 80 }, StaticText { disabled, "Model:" };
		{ 80, 83, 96, 290 }, EditText { enabled, "" };
		{ 77, 310, 97, 464 }, Button { enabled, "Test the Connection" };
		{ 102, 16, 118, 464 }, StaticText { disabled, "The test runs in the main window (status line at the bottom)." };
		{ 146, 16, 178, 464 }, StaticText { disabled, "General instructions, for chat, translation and rewriting (context, style, what Claude should know):" };
		{ 182, 19, 246, 461 }, EditText { enabled, "" };
		{ 258, 16, 274, 464 }, StaticText { disabled, "Instructions for translation only:" };
		{ 278, 19, 326, 461 }, EditText { enabled, "" };
		{ 338, 16, 356, 464 }, StaticText { disabled, "Web: the “Web search” box in the chat, one message at a time." };
		{ 369, 16, 385, 86 }, StaticText { disabled, "Language:" };
		{ 368, 88, 386, 168 }, RadioButton { enabled, "Français" };
		{ 368, 170, 386, 252 }, RadioButton { enabled, "English" };
		{ 120, 16, 136, 464 }, StaticText { disabled, "" }
	}
};

/* Alertes : ^0 = première ligne, ^1 = détails */
resource 'ALRT' (129) {
	{ 0, 0, 160, 430 }, 129,
	{ OK, visible, silent; OK, visible, silent; OK, visible, silent; OK, visible, silent },
	alertPositionMainScreen
};
resource 'DITL' (129) {
	{
		{ 128, 340, 148, 414 }, Button { enabled, "OK" };
		{ 10, 70, 46, 414 }, StaticText { disabled, "^0" };
		{ 50, 70, 120, 414 }, StaticText { disabled, "^1" };
	}
};
resource 'ALRT' (130) {
	{ 0, 0, 160, 430 }, 130,
	{ OK, visible, sound1; OK, visible, sound1; OK, visible, sound1; OK, visible, sound1 },
	alertPositionMainScreen
};
resource 'DITL' (130) {
	{
		{ 128, 340, 148, 414 }, Button { enabled, "OK" };
		{ 10, 70, 80, 414 }, StaticText { disabled, "^0" };
		{ 84, 70, 120, 414 }, StaticText { disabled, "^1" };
	}
};

/* Icônes et signature : l'application (128), ses conversations (129).
 * FREF 'TEXT' et '****' : tout fichier peut être déposé sur l'icône
 * (Plume vérifie ensuite que c'est du texte). */
resource 'BNDL' (128) {
	'Plum', 0,
	{
		'ICN#', { 0, 128; 1, 129 };
		'FREF', { 0, 128; 1, 129; 2, 130 }
	}
};
resource 'FREF' (128) { 'APPL', 0, "" };
resource 'FREF' (129) { 'TEXT', 1, "" };
resource 'FREF' (130) { '****', 0, "" };
data 'Plum' (0, "Owner resource") { $"00" };

resource 'vers' (1) {
	0x01, 0x00, development, 0x18, verFrance,
	"1.0d24",
	"1.0d24, décembre 2026 — Plume : chat, traduction, reformulation, web, images / chat, translation, rewriting, web, images"
};

#include "icone.r"
