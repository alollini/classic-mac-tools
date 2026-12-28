/* L'installeur : mémoire, version, fenêtre À propos */
#include "Processes.r"
#include "Dialogs.r"
#include "MacTypes.r"
#include "Finder.r"
#include "icone.r"

resource 'SIZE' (-1) {
	reserved, acceptSuspendResumeEvents, reserved, canBackground, doesActivateOnFGSwitch, backgroundAndForeground,
	dontGetFrontClicks, ignoreChildDiedEvents, is32BitCompatible, isHighLevelEventAware, onlyLocalHLEvents,
	notStationeryAware, dontUseTextEditServices, reserved, reserved, reserved,
	700 * 1024, 500 * 1024
};

resource 'vers' (1) { 0x01, 0x00, development, 0x01, 0, "c1", "c1, Classic Mac Tools, Espace Lollini, 2026" };

data 'CMTi' (0) { "\0x11Classic Mac Tools" };				/* la signature du programme, et son icône */
resource 'FREF' (128) { 'APPL', 0, "" };
resource 'BNDL' (128) { 'CMTi', 0, { 'ICN#', { 0, 128 }, 'FREF', { 0, 128 } } };

resource 'ALRT' (128) { { 80, 80, 236, 480 }, 128, { OK, visible, silent, OK, visible, silent, OK, visible, silent, OK, visible, silent }, alertPositionMainScreen };
resource 'DITL' (128) { {
	{ 122, 306, 142, 386 }, Button { enabled, "OK" };
	{ 14, 20, 112, 386 }, StaticText { disabled,
		"Classic Mac Tools ^2\r\r^0\r^1" }
} };
