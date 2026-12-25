/* Mêmes sources avec les Multiversal Interfaces (libres, Retro68) ou les
 * Universal Interfaces 3.4.2 d'Apple ; et sous Linux pour les essais. */
#ifndef UX_INTERFACES_H
#define UX_INTERFACES_H
#if defined(UX_ESSAI_LINUX)
#include <MacTypes.h>
#include <Files.h>
#include <Folders.h>
#include <TextUtils.h>
#elif __has_include(<Multiverse.h>)
#include <Multiverse.h>
#else
#include <MacTypes.h>
#include <AppleEvents.h>
#include <Controls.h>
#include <Dialogs.h>
#include <Events.h>
#include <Files.h>
#include <Folders.h>
#include <Gestalt.h>
#include <LowMem.h>
#include <MacMemory.h>
#include <MacWindows.h>
#include <MixedMode.h>
#include <OSUtils.h>
#include <Patches.h>
#include <Processes.h>
#include <QDOffscreen.h>
#include <Resources.h>
#include <Retrace.h>
#include <TextUtils.h>
#include <Traps.h>
#endif
#endif
