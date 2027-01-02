#ifndef ROGUE_GIFTS_H
#define ROGUE_GIFTS_H

#include "constants/generated/custom_mons.h"

enum
{
    UNIQUE_RARITY_COMMON,   // 2 moves  [UNIQUE_RARITY_ROLLS UNIQUE_IDENTITY]
    UNIQUE_RARITY_RARE,     // 1 moves & ability  [UNIQUE_RARITY_ROLLS UNIQUE_IDENTITY]
    UNIQUE_RARITY_EPIC,     // 3 moves and main ability, innate or both  [UNIQUE_RARITY_ROLLS DUAL_ABILITY_LOGIC UNIQUE_IDENTITY]
    UNIQUE_RARITY_EXOTIC,   // bespoke made mons for Quest rewards  [UNIQUE_RARITY_ROLLS UNIQUE_IDENTITY]
};

u32 RogueGift_GetCustomMonId(struct Pokemon* mon);
u32 RogueGift_GetCustomBoxMonId(struct BoxPokemon* mon);
u32 RogueGift_GetCustomMonIdBySpecies(u16 species, u32 otId);

u16 RogueGift_GetCustomMonMove(u32 id, u8 i);
u16 RogueGift_GetCustomMonMoveCount(u32 id);

u16 RogueGift_GetCustomMonAbility(u32 id, u8 i);
u16 RogueGift_GetCustomMonAbilityCount(u32 id);
#define UNIQUE_STAT_UNITS 3  /* UNIQUE_IDENTITY UNIQUE_TYPES_AND_STATS */
u8 RogueGift_FixedType(u32 id, u8 slot);  /* UNIQUE_TYPES_AND_STATS */
u8 RogueGift_MoveType(u32 id, u8 slot);  /* UNIQUE_TYPES_AND_STATS */
u8 RogueGift_ResolveTypeFlags(u16 species, u32 id, u8 flags);  /* UNIQUE_TYPES_AND_STATS */
u8 RogueGift_ActiveTypeFlags(const struct BoxPokemon *mon);
bool8 RogueGift_TintPalette(u32 id, u8 flags, bool8 shiny, u16 *pal);  /* UNIQUE_COLORS */
void RogueGift_CreateWithTraits(u32 id, struct UniqueTraits traits, struct Pokemon *mon, u16 species, u8 level, u8 fixedIV);  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
struct UniqueMon *RogueGift_FindUnique(u16 species);  /* UNIQUE_PC_MENU */

bool8 RogueGift_CanRenameCustomMon(u32 id);

bool8 RogueGift_DisplayCustomMonRarity(u32 id);  /* UNIQUE_RARITY_ROLLS */
u8 RogueGift_GetCustomMonRarity(u32 id);  /* UNIQUE_RARITY_ROLLS */
u8 const* RogueGift_GetRarityName(u8 rarity);

void RogueGift_CreateMon(u32 customMonId, struct Pokemon* mon, u16 species, u8 level, u8 fixedIV);
u32 RogueGift_CreateDynamicMonId(u8 rarity, u16 species, struct UniqueTraits *traits);  /* DYNAMIC_MON_POOLS DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */

bool8 RogueGift_CanConsultUniquePC(void);  /* UNIQUE_PC_MENU */
void RogueGift_RefreshUniquePC(void);  /* UNIQUE_PC_MENU */
void RogueGift_EnsureDynamicCustomMonsAreValid();  /* DYNAMIC_MON_POOLS UNIQUE_IDENTITY */
void RogueGift_CountDownDynamicCustomMons();  /* DYNAMIC_MON_POOLS UNIQUE_IDENTITY */
void RogueGift_RemoveDynamicCustomMon(u32 customMonId, u16 species);  /* DYNAMIC_MON_POOLS UNIQUE_IDENTITY */
struct UniqueMon* RogueGift_GetDynamicUniqueMon(u8 slot);  /* DYNAMIC_MON_POOLS UNIQUE_IDENTITY */
bool8 RogueGift_IsDynamicMonSlotEnabled(u8 slot);

u32 RogueGift_TryFindEnabledDynamicCustomMonForSpecies(u16 species);  /* DYNAMIC_MON_POOLS UNIQUE_IDENTITY */

#endif // ROGUE_GIFTS_H
