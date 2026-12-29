#ifndef GUARD_OPTION_MENU_H
#define GUARD_OPTION_MENU_H

#include "global.h"
#include "config/debug.h"

// Kleen | The same build flag controls the page and its effects. Keep
// debug choices in the save when a release build reads or saves it.
#define CHEATS_AVAILABLE ROGUE_DEBUG_ACTIVE

static inline bool32 AlwaysCatchEnabled(void)
{
    return CHEATS_AVAILABLE && gSaveBlockPlayerPtr != NULL && gSaveBlockPlayerPtr->optionsAlwaysCatch;
}

static inline bool32 KeepFaintedEnabled(void)
{
    return CHEATS_AVAILABLE && gSaveBlockPlayerPtr != NULL && gSaveBlockPlayerPtr->optionsKeepFainted;
}

void CB2_InitOptionMenu(void);

#endif // GUARD_OPTION_MENU_H
