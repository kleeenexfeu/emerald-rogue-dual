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

// Kleen | Bits 0-2 of the v9 development word are retired preferences.
// New profiles clear the word. Release ignores this bit and preserves it
// so loading a Debug save cannot accidentally waive the offering.
#define FREE_SAFARI_LEGENDS_BIT (1u << 3)

static inline bool32 FreeSafariLegendsEnabled(void)
{
    return CHEATS_AVAILABLE && gSaveBlockPlayerPtr != NULL
        && (gSaveBlockPlayerPtr->developmentTools & FREE_SAFARI_LEGENDS_BIT);
}

#if CHEATS_AVAILABLE
static inline void SetFreeSafariLegends(bool32 enabled)
{
    if (enabled)
        gSaveBlockPlayerPtr->developmentTools |= FREE_SAFARI_LEGENDS_BIT;
    else
        gSaveBlockPlayerPtr->developmentTools &= ~FREE_SAFARI_LEGENDS_BIT;
}
#endif

void CB2_InitOptionMenu(void);

#endif // GUARD_OPTION_MENU_H
