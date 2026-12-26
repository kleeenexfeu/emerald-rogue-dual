#ifndef GUARD_BATTLE_TWEAKS_H  /* ELECTRO_BALL_TWEAK ILLUSION_POWER */
#define GUARD_BATTLE_TWEAKS_H

#include "global.h"

// These bit positions are part of the v9 save format. Add new bits at the end.
// Store opt-outs so that unused space in older saves gives the same defaults.
#define TWEAK_ILLUSION_BOOST (1u << 0)
#define TWEAK_SPEED_BALL     (1u << 1)

static inline bool32 BattleTweakEnabled(u32 mask)
{
    return gSaveBlockPlayerPtr == NULL || !(gSaveBlockPlayerPtr->disabledTweaks & mask);  /* FOUR_SAVE_BLOCKS */
}

static inline void SetBattleTweak(u32 mask, bool32 enabled)
{
    // Change only this option, preserving any flags written by a later build.
    if (enabled)
        gSaveBlockPlayerPtr->disabledTweaks &= ~mask;
    else
        gSaveBlockPlayerPtr->disabledTweaks |= mask;
}

#endif // GUARD_BATTLE_TWEAKS_H
