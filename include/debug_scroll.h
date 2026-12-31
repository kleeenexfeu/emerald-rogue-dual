#ifndef GUARD_DEBUG_SCROLL_H
#define GUARD_DEBUG_SCROLL_H

#include "global.h"

// Shared by the field and battle pickers. ITEM_NONE clears a held
// item. Give Item starts at ID 1, so it never offers that action.
bool8 DebugCanSelectItem(u16 itemId);
// For a valid item, provide ITEM_NAME_LENGTH + 8 bytes for the machine
// prefix, the fixed-width move name and a final EOS.
const u8 *DebugItemLabel(u16 itemId, u8 *buffer);

// Decimal places are indexed from the right. Moving the cursor left
// selects a larger place even though its on-screen column decreases.
static inline u8 DebugMoveDigit(u8 digit, u8 digits, u16 keys)
{
    keys &= DPAD_LEFT | DPAD_RIGHT;
    if (keys == DPAD_LEFT && digit + 1 < digits)
        ++digit;
    else if (keys == DPAD_RIGHT && digit)
        --digit;
    return digit;
}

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
