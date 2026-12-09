/* Mêmes sources avec les Multiversal Interfaces (libres, Retro68) ou les
 * Universal Interfaces 3.4.2 d'Apple. */
#ifndef SA_INTERFACES_H
#define SA_INTERFACES_H
#if defined(SA_SIM)
#include "sim_mac.h"                    /* essais sous Linux : tests/sim */
#elif __has_include(<Multiverse.h>)
#include <Multiverse.h>
/* présents dans InterfaceLib, absents des Multiversal Interfaces */
typedef struct UnsignedWide { uint32_t hi, lo; } UnsignedWide;
pascal void Microseconds(UnsignedWide *t);
pascal OSErr PBVolumeMount(ParmBlkPtr pb);
#else
#include <MacTypes.h>
#include <Devices.h>
#include <Dialogs.h>
#include <Events.h>
#include <Files.h>
#include <Finder.h>
#include <Folders.h>
#include <Fonts.h>
#include <Gestalt.h>
#include <MacMemory.h>
#include <MacTCP.h>
#include <Menus.h>
#include <Processes.h>
#include <Quickdraw.h>
#include <Resources.h>
#include <Script.h>
#include <TextEdit.h>
#include <TextUtils.h>
#include <Timer.h>
#include <ToolUtils.h>
#endif
#endif
