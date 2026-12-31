#ifndef GUARD_POKEMON_TYPES_H
#define GUARD_POKEMON_TYPES_H

// Shared by pokemon.h and the save structures in rogue.h. Keep these records
// independent of battle and sprite declarations. Using the real types lets
// the compiler align every array element, even after another field is added.
// Extra data for pokemon in party
struct RoguePartyMon
{
    bool8 hasPendingEvo : 1;
    u8 lastPopupLevel : 7;

    bool8 isSafariIllegal : 1;
    u8 pad0 : 7;

    u8 pad1[2];
};

STATIC_ASSERT(sizeof(struct RoguePartyMon) == 4, SizeOfRoguePartyMon);

// Second word of a dynamic Unique. OT ID holds three permanent move IDs
// plus the two Rogue flags. Zero ability or innate means no override.
// RogueSafariMon and BoxPokemon embed this same four-byte value. Copying it
// preserves both slots and their overrides without saving a pointer.
struct UniqueTraits  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
{
    u32 ability:9;
    u32 innate:9;
    u32 types:2;
    u32 stats:6;
    u32 customInnate:1; // Distinguish an override from a saved species innate.  [DUAL_ABILITY_LOGIC UNIQUE_IDENTITY]
    u32 rarity:2;
    // Kleen | Reuse two reserved bits. Zero keeps both original overrides
    // selected on existing saves, including PC, Safari and hub copies.
    u32 customAbilityDisabled:1;
    u32 customInnateDisabled:1;
    u32 reserved:1;
};
STATIC_ASSERT(sizeof(struct UniqueTraits) == 4, UniqueTraitsSize);  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */

struct BoxPokemon  /* MON_DATA_ACCESS */
{
    u32 personality;

    u32 otId;

    u32 experience:16;
    u32 move4:10;
    u32 pokeball:5;
    u32 isShiny:1;

    u32 species:16;
    u32 heldItem:16;

    // Equipped moves are independent of the three permanent tutor IDs.
    u32 move1:10;
    u32 move2:10;
    u32 move3:10;
    u32 abilityNum:2;
    struct UniqueTraits traits;  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */

    u32 hpIV:5;
    u32 attackIV:5;
    u32 defenseIV:5;
    u32 speedIV:5;
    u32 spAttackIV:5;
    u32 spDefenseIV:5;
    u32 innateActive:1;  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
    u32 gigantamaxFactor:1;
    
    // A unit is +10 base points. Unique rolls currently grant three units.
    // Keep stat order identical to MON_DATA_CUSTOM_HP ... CUSTOM_SPDEF.
    u32 customHp:3;  /* UNIQUE_TYPES_AND_STATS */
    u32 customAtk:3;  /* UNIQUE_TYPES_AND_STATS */
    u32 customDef:3;  /* UNIQUE_TYPES_AND_STATS */
    u32 customSpeed:3;  /* UNIQUE_TYPES_AND_STATS */
    u32 customSpAtk:3;  /* UNIQUE_TYPES_AND_STATS */
    u32 customSpDef:3;  /* UNIQUE_TYPES_AND_STATS */
    u32 reservedStats:6;
    u32 customType1:8;  /* UNIQUE_TYPES_AND_STATS */

    u8 customType2;  /* UNIQUE_TYPES_AND_STATS */
    u8 nature:7; 
    u8 isEgg:1;
    u8 ppBonuses;
    u8 ppmove1;

    u8 ppmove2;
    u8 ppmove3;
    u8 ppmove4;
    u8 metLocation;

    u8 friendship;
    u8 metLevel:7;
    u8 otGender:1;
    u8 markings:4; // PC marks. The high four bits belong to ribbons.  [PC_MARKING_BITS]
    u8 championRibbon:1;
    u8 winningRibbon:1;
    u8 victoryRibbon:1;
    u8 effortRibbon:1;
    u8 teraType:5;
    u8 genderFlag:3;

    u8 hpEV;
    u8 attackEV;
    u8 defenseEV;
    u8 speedEV;

    u8 spAttackEV;
    u8 spDefenseEV;
    u8 nickname[POKEMON_NAME_LENGTH];
};

struct Pokemon
{
    struct BoxPokemon box;  /* MON_DATA_ACCESS */
    u16 status; // u16 probably enough, because only non-volatile statuses are stored here, rest is only for the BattleMons structure
    u16 hp;
    u16 maxHP;
    u8 level;
    struct RoguePartyMon rogueExtraData;
};

STATIC_ASSERT(sizeof(struct BoxPokemon) == 60, SizeOfBoxPokemon);
STATIC_ASSERT(sizeof(struct Pokemon) == 72, SizeOfPokemon);

#endif // GUARD_POKEMON_TYPES_H
