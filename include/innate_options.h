#ifndef GUARD_INNATE_OPTIONS_H
#define GUARD_INNATE_OPTIONS_H

#include "global.h"

// Leaving this setting off restores each Pokémon's individual activation state.
static inline bool32 AllInnatesEnabled(void)
{
    return gSaveBlockPlayerPtr != NULL && gSaveBlockPlayerPtr->optionsAllInnates;
}

static inline void SetAllInnatesEnabled(bool32 enabled)
{
    gSaveBlockPlayerPtr->optionsAllInnates = !!enabled;
}

#endif // GUARD_INNATE_OPTIONS_H
