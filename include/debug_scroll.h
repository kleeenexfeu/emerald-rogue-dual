#ifndef GUARD_DEBUG_SCROLL_H
#define GUARD_DEBUG_SCROLL_H

#include "global.h"

// Kleen | One signed counter per picker. A fresh key starts at one unit,
// and a held direction from an earlier screen never moves the next field.
// As in the party editor, repeat starts at frame 14. Speed then ramps
// through 1, 2, 5, 10 and 20 steps. Keep short enumerations precise.
static inline s32 DebugScrollStep(s16 *repeat, u16 newKeys, u16 heldKeys, u32 range, u32 unit)
{
    u16 keys = (newKeys | heldKeys) & (DPAD_UP | DPAD_DOWN);
    s32 sign = keys == DPAD_UP ? 1 : -1;
    s32 count = sign * *repeat;
    u32 scale;

    *repeat = 0;
    if ((keys != DPAD_UP && keys != DPAD_DOWN)
        || ((newKeys | heldKeys) & (DPAD_LEFT | DPAD_RIGHT | A_BUTTON | B_BUTTON | START_BUTTON | SELECT_BUTTON)))
        return 0;
    if (newKeys & keys)
    {
        *repeat = sign;
        return sign * (s32)unit;
    }
    if (count < 1)
        return 0;

    // Cycle the final three frames to avoid overflow on very long holds.
    *repeat = sign * (count >= 122 ? 120 : count + 1);
    if (count < 14 || (count < 30 ? (count - 14) % 5 : (count - 29) % 3))
        return 0;
    scale = count < 30 ? 1 : count < 55 ? 2 : count < 85 ? 5 : count < 120 ? 10 : 20;
    while (scale > 1 && scale * unit * 8 > range)
        scale = scale == 5 ? 2 : scale / 2;
    return sign * (s32)(unit * scale);
}

#endif
