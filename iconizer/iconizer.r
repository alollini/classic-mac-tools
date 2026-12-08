/* Ressources du droplet « Iconizer » (Mac OS 9 / Classic), suite de
 * « Convertir WebP » 1.3 pour PowerPC.
 * Pas d'accents dans ce fichier : Rez écrirait l'UTF-8 tel quel. */

#include "Processes.r"
#include "Dialogs.r"
#include "Finder.r"
#include "Icons.r"
#include "MacTypes.r"

/* Memoire : 16 Mo souhaites, 8 Mo minimum. Les grandes images utilisent la
 * memoire libre du Mac (memoire temporaire), pas cette partition. */
resource 'SIZE' (-1) {
	reserved,
	acceptSuspendResumeEvents,
	reserved,
	canBackground,
	doesActivateOnFGSwitch,
	backgroundAndForeground,
	dontGetFrontClicks,
	ignoreChildDiedEvents,
	is32BitCompatible,
	isHighLevelEventAware,
	onlyLocalHLEvents,
	notStationeryAware,
	dontUseTextEditServices,
	reserved,
	reserved,
	reserved,
	16 * 1024 * 1024,
	8 * 1024 * 1024
};

/* Fenetre de resume : ^0 = premiere ligne, ^1 = details */
resource 'ALRT' (128) {
	{ 0, 0, 232, 460 },
	128,
	{
		OK, visible, silent;
		OK, visible, silent;
		OK, visible, silent;
		OK, visible, silent
	},
	alertPositionMainScreen
};

resource 'DITL' (128) {
	{
		{ 200, 368, 220, 448 }, Button { enabled, "OK" };
		{ 12, 68, 78, 448 }, StaticText { disabled, "^0" };
		{ 84, 68, 192, 448 }, StaticText { disabled, "^1" };
	}
};

/* Confirmation avant un gros depot : ^0 = nombre de fichiers, ^1 = regles.
 * Bouton 1 (par defaut) : Continuer ; bouton 2 : Annuler. */
resource 'ALRT' (129) {
	{ 0, 0, 176, 460 },
	129,
	{
		OK, visible, silent;
		OK, visible, silent;
		OK, visible, silent;
		OK, visible, silent
	},
	alertPositionMainScreen
};

resource 'DITL' (129) {
	{
		{ 144, 368, 164, 448 }, Button { enabled, "Continuer" };
		{ 144, 268, 164, 348 }, Button { enabled, "Annuler" };
		{ 12, 68, 46, 448 }, StaticText { disabled, "^0" };
		{ 52, 68, 132, 448 }, StaticText { disabled, "^1" };
	}
};

/* d9 : au premier EPS, icone ou pas : ^0 = nom, ^1 = explication. Bouton 1
 * « Non » : par defaut (Retour, Entree) et aussi pour Echap et Cmd-point
 * (SetDialogDefaultItem, SetDialogCancelItem) ; bouton 2 : « Oui ». */
resource 'DLOG' (130) {
	{ 0, 0, 190, 460 },
	movableDBoxProc,
	visible,
	noGoAway,
	0x0,
	130,
	"Iconizer",
	alertPositionMainScreen
};

resource 'DITL' (130) {
	{
		{ 156, 368, 176, 448 }, Button { enabled, "Non" };
		{ 156, 268, 176, 348 }, Button { enabled, "Oui" };
		{ 12, 68, 46, 448 }, StaticText { disabled, "^0" };      /* nom de 31 caracteres : 2 lignes */
		{ 52, 68, 146, 448 }, StaticText { disabled, "^1" };
		{ 12, 20, 44, 52 }, Icon { disabled, 2 };
	}
};

/* Le Finder accepte qu'on depose n'importe quel fichier ou dossier sur l'icone */
resource 'BNDL' (128) {
	'WbCv', 0,
	{
		'ICN#', { 0, 128 };
		'FREF', { 0, 128; 1, 129; 2, 130 }
	}
};
resource 'FREF' (128) { 'APPL', 0, "" };
resource 'FREF' (129) { '****', 0, "" };
resource 'FREF' (130) { 'fold', 0, "" };
data 'WbCv' (0, "Owner resource") { $"00" };

resource 'vers' (1) {
	0x00, 0x00, development, 0x09, verFrance,
	"d9",
	"d9, 8 dec. 2026 - Iconizer : icones 32 x 32 ; EPS : icone d'apres leur apercu, si on le veut"
};

#include "icone.r"
