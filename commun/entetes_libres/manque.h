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
typedef UInt32 KeyMap[4];
#define GetKeys(k) GetKeys((uint8_t *)(k))
pascal OSErr SetControlData(ControlHandle c, short partie, ResType quoi, Size taille, Ptr donnees);
pascal void IdleControls(WindowPtr w);
pascal long SetThemeWindowBackground(WindowPtr w, short pinceau, Boolean redessiner);
#endif
