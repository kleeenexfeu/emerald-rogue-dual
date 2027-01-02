#ifndef GUARD_BATTLE_TWEAKS_H  /* ELECTRO_BALL_TWEAK ILLUSION_POWER */
#define GUARD_BATTLE_TWEAKS_H

#include "global.h"
#include "constants/hold_effects.h"

// These bit positions are part of the v9 save format. Add new bits at the end.
#define TWEAK_ILLUSION_BOOST (1u << 0)
#define TWEAK_SPEED_BALL     (1u << 1)
#define TWEAK_ALL_GIMMICKS   (1u << 2)
#define TWEAK_UNLIMITED_TERA_ORB (1u << 5) // Bits 3 and 4 are Gimmick Battles.
#define TWEAK_FLEXIBLE_Z_CRYSTALS (1u << 6)
#define TWEAK_NO_INNATES (1u << 7)
#define TWEAK_ICE_CHARGE (1u << 8)
// Kleen | Zero in either unused bit keeps the old effect on existing saves.
// Only the move-local field changes. Ability bypass is always available.
#define TWEAK_TURBOBLAZE_SUN (1u << 9)
#define TWEAK_TERAVOLT_TERRAIN (1u << 10)

// Kleen | Each stored bit flips a default. Existing v9 saves keep their
// current scope, and the optional gimmick switches default to Off.
#define TWEAK_DEFAULT_OFF    (TWEAK_ALL_GIMMICKS | TWEAK_UNLIMITED_TERA_ORB | TWEAK_FLEXIBLE_Z_CRYSTALS | TWEAK_NO_INNATES)

// Kleen | Bits 3 and 4 hold a separate player preference. Normal is zero
// so loading an earlier save keeps the usual battle restrictions.
enum GimmickScope
{
    GIMMICK_SCOPE_NORMAL,
    GIMMICK_SCOPE_KEY,
    GIMMICK_SCOPE_TRAINERS,
    GIMMICK_SCOPE_ALL,
    GIMMICK_SCOPE_COUNT,
};

#define GIMMICK_SCOPE_SHIFT  3
#define GIMMICK_SCOPE_MASK   (3u << GIMMICK_SCOPE_SHIFT)

static inline u32 GetGimmickScope(void)
{
    u32 flags = gSaveBlockPlayerPtr == NULL ? 0 : gSaveBlockPlayerPtr->disabledTweaks;
    return (flags & GIMMICK_SCOPE_MASK) >> GIMMICK_SCOPE_SHIFT;
}

static inline void SetGimmickScope(u32 scope)
{
    if (scope >= GIMMICK_SCOPE_COUNT)
        scope = GIMMICK_SCOPE_NORMAL;
    gSaveBlockPlayerPtr->disabledTweaks = (gSaveBlockPlayerPtr->disabledTweaks & ~GIMMICK_SCOPE_MASK)
        | (scope << GIMMICK_SCOPE_SHIFT);
}

static inline bool32 BattleTweakEnabled(u32 mask)
{
    u32 flags = gSaveBlockPlayerPtr == NULL ? 0 : gSaveBlockPlayerPtr->disabledTweaks;  /* FOUR_SAVE_BLOCKS */
    return !((flags ^ TWEAK_DEFAULT_OFF) & mask);
}

// Kleen | This switch takes precedence over All Innates. It masks the
// second slot without changing any Pokemon or the saved cheat preference.
static inline bool32 InnatesEnabled(void)
{
    return !BattleTweakEnabled(TWEAK_NO_INNATES);
}

static inline bool32 AllowAllGimmicks(void)
{
    return BattleTweakEnabled(TWEAK_ALL_GIMMICKS);
}

// Kleen | The menu check and the cost at activation must agree. Keep the
// normal charge flag intact while the override is on, even if it was empty.
static inline bool32 UnlimitedTeraOrb(void)
{
    return BattleTweakEnabled(TWEAK_UNLIMITED_TERA_ORB);
}

// Kleen | Reuse the saved Flexible Z-Crystals preference. Both kinds of
// held item now allow the same choice between eligible battle gimmicks.
static inline bool32 FlexibleGimmickItems(void)
{
    return BattleTweakEnabled(TWEAK_FLEXIBLE_Z_CRYSTALS);
}

static inline bool32 FlexibleZCrystals(void)
{
    return FlexibleGimmickItems();
}

static inline bool32 IsGimmickItemEffect(u32 effect)
{
    return effect == HOLD_EFFECT_MEGA_STONE || effect == HOLD_EFFECT_Z_CRYSTAL;
}

static inline void SetBattleTweak(u32 mask, bool32 enabled)
{
    // Change only this option, preserving any flags written by a later build.
    u32 bits = enabled ? TWEAK_DEFAULT_OFF : ~TWEAK_DEFAULT_OFF;
    gSaveBlockPlayerPtr->disabledTweaks = (gSaveBlockPlayerPtr->disabledTweaks & ~mask) | (bits & mask);
}

#endif // GUARD_BATTLE_TWEAKS_H
