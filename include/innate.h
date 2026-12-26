#ifndef GUARD_INNATE_H
#define GUARD_INNATE_H

#include "constants/abilities.h"

// Only for slot two. Use adjacent ability IDs, never the compressed unique
// pool index. Explicit replacements handle consecutive banned pairs without
// a retry loop, changing the RNG, or ever promoting ABILITY_NONE.
// Kleen | Some abilities copy, replace or suppress the main slot. The fixed substitutions
// below give those IDs a predictable second-slot effect every time the mon is loaded.
static inline u16 ResolveInnateId(u16 id)
{
    if (id >= ABILITIES_COUNT)
        return ABILITY_NONE;

    switch (id)
    {
    // These can copy, replace or suppress the primary slot.
    case ABILITY_TRACE:            return ABILITY_ILLUMINATE;     //  36 ->  35
#ifdef ROGUE_EXPANSION
    case ABILITY_RECEIVER:         return ABILITY_TANGLING_HAIR;  // 222 -> 221
    case ABILITY_POWER_OF_ALCHEMY: return ABILITY_BEAST_BOOST;    // 223 -> 224
    case ABILITY_WANDERING_SPIRIT: return ABILITY_PERISH_BODY;    // 254 -> 253
    case ABILITY_NEUTRALIZING_GAS: return ABILITY_PASTEL_VEIL;    // 256 -> 257

    // This fork handles identity, form and permanent sleep in slot one.
    case ABILITY_MULTITYPE:        return ABILITY_RECKLESS;       // 121 -> 120
    case ABILITY_ILLUSION:         return ABILITY_ANALYTIC;       // 149 -> 148
    case ABILITY_IMPOSTER:         return ABILITY_INFILTRATOR;    // 150 -> 151
    case ABILITY_COMATOSE:         return ABILITY_CORROSION;      // 213 -> 212
#endif
    default:                       return id;
    }
}

#endif // GUARD_INNATE_H
