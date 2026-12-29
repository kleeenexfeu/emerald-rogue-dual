#ifndef GUARD_INNATE_OPTIONS_H  /* GLOBAL_INNATES */
#define GUARD_INNATE_OPTIONS_H

#include "option_menu.h"

// Leaving this setting off restores each Pokémon's individual activation state.
static inline bool32 AllInnatesEnabled(void)  /* GLOBAL_INNATES DUAL_ABILITY_LOGIC */
{
    return CHEATS_AVAILABLE && gSaveBlockPlayerPtr != NULL && gSaveBlockPlayerPtr->optionsAllInnates;  /* GLOBAL_INNATES FOUR_SAVE_BLOCKS */
}

static inline void SetAllInnatesEnabled(bool32 enabled)
{
    gSaveBlockPlayerPtr->optionsAllInnates = !!enabled;
}

#endif // GUARD_INNATE_OPTIONS_H
