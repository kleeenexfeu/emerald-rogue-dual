#ifndef GUARD_INNATE_OPTIONS_H
#define GUARD_INNATE_OPTIONS_H

#include "global.h"

// Bit 0 in SaveBlock2's reserved settings. Preserve the remaining bits.
// This override is never serialized into a Pokemon or a Safari record.
#define SETTINGS_ALL_INNATES (1u << 0)

static inline bool32 AllInnatesEnabled(void)
{
    return gSaveBlock2Ptr != NULL && (gSaveBlock2Ptr->settingsReserved & SETTINGS_ALL_INNATES) != 0;
}

static inline void SetAllInnatesEnabled(bool32 enabled)
{
    if (enabled)
        gSaveBlock2Ptr->settingsReserved |= SETTINGS_ALL_INNATES;
    else
        gSaveBlock2Ptr->settingsReserved &= ~SETTINGS_ALL_INNATES;
}

#endif // GUARD_INNATE_OPTIONS_H
