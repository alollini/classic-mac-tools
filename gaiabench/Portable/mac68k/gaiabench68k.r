/* GaiaBench_68k : mémoire (monde entier 19 Mo et 7 de plus pendant sa création, images 640 x 360 ; avec moins
   de 40 Mo, le petit monde : 20 Mo en tout ; avec 8 : Niveau et la Sonde), version, mesures du monde, cas d'essai de la Sonde 68k (cas68k.dat, fait par CMake) */
#include "Processes.r"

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
	notHighLevelEventAware,
	onlyLocalHLEvents,
	notStationeryAware,
	dontUseTextEditServices,
	reserved,
	reserved,
	reserved,
	48 * 1024 * 1024,
	8 * 1024 * 1024
};

resource 'vers' (1) {
	0x41, 0x00, development, 0x00, 1,
	"41",
	"GaiaBench_68k 41 - Espace Lollini, 2026"
};

data 'GVdt' (128, "Monde") { $$read("Monde.dat") };
data 'GV68' (128, "cas68k") { $$read("cas68k.dat") };
