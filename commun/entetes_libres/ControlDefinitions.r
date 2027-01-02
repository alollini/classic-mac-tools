/* ControlDefinitions.r : ce que les définitions libres de Retro68 n'ont pas (voir manque.h) */
#ifndef verFrance
#define verFrance 1
#endif
#define kDialogFlagsUseThemeBackground 1
#define kDialogFlagsUseControlHierarchy 2
#define kDialogFlagsHandleMovableModal 4
#define kDialogFlagsUseThemeControls 8
type 'dlgx' {
	switch {
		case versionZero:
			key integer = 0;
			unsigned longint;
	};
};
