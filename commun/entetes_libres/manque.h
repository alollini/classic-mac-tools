/* manque.h : ce que les interfaces libres de Retro68 (Multiversal) n'ont pas, et dont Iconizer, Plume et PlumeWeb se servent.
 * Constantes et prototypes seulement, repris de la documentation d'Apple (Inside Macintosh, notes d'Appearance). Avec les
 * Universal Interfaces 3.4.2, ce dossier n'est pas lu : les vrais en-têtes suffisent. */
#ifndef MANQUE_H
#define MANQUE_H
#include <Multiverse.h>

/* Fichiers */
enum { kOnSystemDisk = -32768, kCreateFolder = 1, fileBoundsErr = -1309, afpAccessDenied = -5000, afpVolLocked = -5031,
       kioVAtrbHardwareLockedMask = 0x0080, kioVAtrbSoftwareLockedMask = 0x8000, kHasCustomIcon = 0x0400 };
/* Gestalt */
enum { gestaltPowerPCProcessorFeatures = 'ppcf', gestaltPowerPCHasVectorInstructions = 4 };
/* Commandes et Apparence (AppearanceLib, ControlsLib) */
enum { kControlProgressBarProc = 80, kControlPushButtonProc = 368, kControlEntireControl = 0,
       kControlProgressBarIndeterminateTag = 'inde', kThemeBrushDialogBackgroundActive = 1 };
enum { kThemeBrushModelessDialogBackgroundActive = 5, kThemeBrushModelessDialogBackgroundInactive = 6, kThemeStateInactive = 0, kThemeStateActive = 1,
       kControlPopupButtonProc = 400, kControlPopupFixedWidthVariant = 1, kControlPageUpPart = 22, kControlPageDownPart = 23, controlKey = 0x1000 };
enum { gestaltDragMgrAttr = 'drag', gestaltDragMgrPresent = 0, gestaltMacOSCompatibilityBoxAttr = 'bbox', gestaltMacOSCompatibilityBoxPresent = 0 };
enum { kControlUpButtonPart = 20, kControlDownButtonPart = 21, kControlIndicatorPart = 129, kControlBevelButtonSmallBevelProc = 32,
       kControlContentIconSuiteRes = 1, kControlScrollBarProc = 384, kControlScrollBarLiveProc = 386,
       kThemePointingHandCursor = 10, kThemeResizeLeftRightCursor = 17 };
enum { zoomDocProc = 8, hMenuCmd = 27, suspendResumeMessage = 1, resumeFlag = 1 };       /* fenêtres, menus, événements */
enum { smScriptLang = 28, langFrench = 1, gestaltAppearanceAttr = 'appr', kAEFinderSuite = 'fndr', kAESync = 'fupd' };
pascal long RegisterAppearanceClient(void);
pascal Boolean StdFilterProc(DialogPtr d, EventRecord *e, short *element);
pascal long SetThemeCursor(UInt32 curseur);
pascal long SetThemeBackground(short pinceau, short profondeur, Boolean couleur);
pascal long DrawThemeEditTextFrame(const Rect *r, UInt32 etat);
enum { kThemeDisclosureButton = 6, kThemeDisclosureRight = 0, kThemeDisclosureDown = 1, kThemeAdornmentNone = 0 };
typedef struct { UInt32 state; UInt16 value, adornment; } ThemeButtonDrawInfo;
pascal long DrawThemeButton(const Rect *r, UInt16 genre, const ThemeButtonDrawInfo *neuf, const ThemeButtonDrawInfo *avant, void *effacer, void *etiquette, UInt32 donnee);
pascal void SetControlViewSize(ControlHandle c, long taille);
#define CountMenuItems CountMItems
#define MeasureText(n, t, x) MeasureText((n), (Ptr)(t), (Ptr)(x))
/* Code Fragment Manager : les mêmes, sous leurs noms récents */
#define kPowerPCCFragArch kPowerPCArch
typedef ConnectionID CFragConnectionID;
typedef SymClass CFragSymbolClass;
/* Temps et lieu (Timer.h, OSUtils.h) */
typedef struct { UInt32 hi, lo; } UnsignedWide;
pascal void Microseconds(UnsignedWide *t);
typedef struct { Fract latitude, longitude; union { SInt8 dlsDelta; long gmtDelta; } u; } MachineLocation;
pascal void ReadLocation(MachineLocation *l);
typedef UInt32 KeyMap[4];
#define GetKeys(k) GetKeys((uint8_t *)(k))
pascal OSErr SetControlData(ControlHandle c, short partie, ResType quoi, Size taille, Ptr donnees);
pascal void IdleControls(WindowPtr w);
pascal long SetThemeWindowBackground(WindowPtr w, short pinceau, Boolean redessiner);
#endif
