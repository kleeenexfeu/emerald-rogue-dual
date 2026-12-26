#include "global.h"
#include "constants/rgb.h"
#include "battle.h"
#include "innate.h"
#include "constants/abilities.h"
#include "constants/flags.h"
#include "constants/items.h"
#include "constants/moves.h"
#include "constants/region_map_sections.h"
#include "event_data.h"
#include "random.h"

#include "rogue_baked.h"
#include "rogue_gifts.h"
#include "rogue_hub.h"
#include "rogue_pokedex.h"
#include "rogue_query.h"
#include "rogue_quest.h"
#include "rogue_save.h"

struct CustomTrainerData
{
    u8 const* name;
    u32 trainerId;
    u8 trainerColour;
};

struct CustomMonData
{
    u8 const* nickname;
    u16 const* moves;
    u16 const* abilities;
    u32 otId;
    u16 movesCount;
    u16 customTrainerId;
    u16 species;
    u16 pokeball;
    u16 heldItem;
    u16 isShiny : 1;
    u16 isDefaultSpawn : 1;
};

static u8 const sRarityToCustomTrainerIndex[] = 
{
    [UNIQUE_RARITY_COMMON]      = CUSTOM_TRAINER_COMMON,
    [UNIQUE_RARITY_RARE]        = CUSTOM_TRAINER_RARE,
    [UNIQUE_RARITY_EPIC]        = CUSTOM_TRAINER_EPIC,
    [UNIQUE_RARITY_EXOTIC]      = CUSTOM_TRAINER_EXOTIC,
};

STATIC_ASSERT(UNIQUE_STAT_UNITS > 0 && UNIQUE_STAT_UNITS <= 7, UniqueStatFitsThreeBits);

static u16 const sDynamicCustomMonAbilities[] = 
{
#ifdef ROGUE_EXPANSION
    ABILITY_GOOD_AS_GOLD,
    ABILITY_STORM_DRAIN,
    ABILITY_MOTOR_DRIVE,
    ABILITY_FLASH_FIRE,
    ABILITY_SPEED_BOOST,
    ABILITY_ADAPTABILITY,
    ABILITY_TRIAGE,
    ABILITY_DRIZZLE,
    ABILITY_DROUGHT,
    ABILITY_SNOW_WARNING,
    ABILITY_SAND_STREAM,
    ABILITY_QUICK_DRAW,
    ABILITY_NEUTRALIZING_GAS,
    ABILITY_ELECTRIC_SURGE,
    ABILITY_PSYCHIC_SURGE,
    ABILITY_MISTY_SURGE,
    ABILITY_GRASSY_SURGE,
    ABILITY_PROTEAN,
    ABILITY_MAGIC_BOUNCE,
    ABILITY_MOXIE,
    ABILITY_ILLUSION,
    ABILITY_REGENERATOR,
    ABILITY_SUPER_LUCK,
    ABILITY_CONTRARY,
    ABILITY_NO_GUARD,
    ABILITY_SKILL_LINK,
    ABILITY_CORROSION,
    ABILITY_GUTS,
    ABILITY_THICK_FAT,
    ABILITY_ICE_SCALES,
    ABILITY_SERENE_GRACE,
    ABILITY_WEAK_ARMOR,
    ABILITY_TOXIC_DEBRIS,
    ABILITY_UNSEEN_FIST,
    ABILITY_GORILLA_TACTICS,
    ABILITY_TOUGH_CLAWS,
    ABILITY_TECHNICIAN,
    ABILITY_PRANKSTER,
    ABILITY_COMPETITIVE,
    ABILITY_OPPORTUNIST,
    ABILITY_EARTH_EATER,
    ABILITY_MULTISCALE,
    ABILITY_COSTAR,
    ABILITY_POISON_HEAL,
    ABILITY_MOODY,
    ABILITY_HOSPITALITY,
    ABILITY_COMATOSE,
    ABILITY_BERSERK,
    ABILITY_SIMPLE,
    ABILITY_TURBOBLAZE,
    ABILITY_HARVEST,
    ABILITY_TERAVOLT,
    ABILITY_SHEER_FORCE,
    ABILITY_TERA_SHELL,
    ABILITY_DEFIANT,
    ABILITY_IMPOSTER,
    ABILITY_SNIPER,
    ABILITY_MULTITYPE,
    ABILITY_MAGIC_GUARD,
    ABILITY_AERILATE,
    ABILITY_PIXILATE,
    ABILITY_GALVANIZE,
    ABILITY_REFRIGERATE,
#else
    ABILITY_DRIZZLE,
    ABILITY_SPEED_BOOST,
    ABILITY_BATTLE_ARMOR,
    ABILITY_LIMBER,
    ABILITY_SAND_VEIL,
    ABILITY_STATIC,
    ABILITY_VOLT_ABSORB,
    ABILITY_WATER_ABSORB,
    ABILITY_CLOUD_NINE,
    ABILITY_COMPOUND_EYES,
    ABILITY_COLOR_CHANGE,
    ABILITY_FLASH_FIRE,
    ABILITY_SHIELD_DUST,
    ABILITY_SUCTION_CUPS,
    ABILITY_INTIMIDATE,
    ABILITY_SHADOW_TAG,
    ABILITY_ROUGH_SKIN,
    ABILITY_LEVITATE,
    ABILITY_EFFECT_SPORE,
    ABILITY_CLEAR_BODY,
    ABILITY_SERENE_GRACE,
    ABILITY_SWIFT_SWIM,
    ABILITY_CHLOROPHYLL,
    ABILITY_HUGE_POWER,
    ABILITY_INNER_FOCUS,
    ABILITY_SOUNDPROOF,
    ABILITY_RAIN_DISH,
    ABILITY_SAND_STREAM,
    ABILITY_PRESSURE,
    ABILITY_THICK_FAT,
    ABILITY_FLAME_BODY,
    ABILITY_RUN_AWAY,
    ABILITY_PICKUP,
    ABILITY_HUSTLE,
    ABILITY_CUTE_CHARM,
    ABILITY_SHED_SKIN,
    ABILITY_GUTS,
    ABILITY_MARVEL_SCALE,
    ABILITY_ROCK_HEAD,
    ABILITY_DROUGHT,
    ABILITY_WHITE_SMOKE,
    ABILITY_PURE_POWER,
    ABILITY_SHELL_ARMOR,
    ABILITY_AIR_LOCK,
#endif
};

static u16 const sDynamicCustomMonMoves[] = 
{
#ifdef ROGUE_EXPANSION
    MOVE_HYDRO_STEAM,
    MOVE_SHED_TAIL,
    MOVE_TORCH_SONG,
    MOVE_JET_PUNCH,
    MOVE_STONE_AXE,
    MOVE_THUNDEROUS_KICK,
    MOVE_SCORCHING_SANDS,
    MOVE_SURGING_STRIKES,
    MOVE_PARTING_SHOT,
    MOVE_GRASSY_GLIDE,
    MOVE_DYNAMAX_CANNON,
    MOVE_FICKLE_BEAM,
    MOVE_BANEFUL_BUNKER,
    MOVE_DIAMOND_STORM,
    MOVE_PLAY_ROUGH,
    MOVE_FREEZE_DRY,
    MOVE_PHANTOM_FORCE,
    MOVE_V_CREATE,
    MOVE_SECRET_SWORD,
    MOVE_TRICK_ROOM,
    MOVE_SPORE,
    MOVE_GUNK_SHOT,
    MOVE_NASTY_PLOT,
    MOVE_FLOWER_TRICK,
    MOVE_U_TURN,
    MOVE_VICTORY_DANCE,
    MOVE_CALM_MIND,
    MOVE_LEAF_BLADE,
    MOVE_METEOR_MASH,
    MOVE_KNOCK_OFF,
    MOVE_SKILL_SWAP,
    MOVE_FAKE_OUT,
    MOVE_EXTREME_SPEED,
    MOVE_ANCIENT_POWER,
    MOVE_RAPID_SPIN,
    MOVE_DRAGON_ENERGY,
    MOVE_WISH,
    MOVE_THUNDER,
    MOVE_SWORDS_DANCE,
    MOVE_THUNDERCLAP,
    MOVE_GIGATON_HAMMER,
    MOVE_SALT_CURE,
    MOVE_WICKED_BLOW,
    MOVE_POLTERGEIST,
    MOVE_METEOR_BEAM,
    MOVE_SPIRIT_BREAK,
    MOVE_RECOVER,
    MOVE_NO_RETREAT,
    MOVE_SUBSTITUTE,
    MOVE_METRONOME,
    MOVE_TOPSY_TURVY,
    MOVE_QUIVER_DANCE,
    MOVE_BATON_PASS,
    MOVE_MOONGEIST_BEAM,
    MOVE_MAGMA_STORM,
    MOVE_THOUSAND_ARROWS,
    MOVE_REVELATION_DANCE,
    MOVE_SUCKER_PUNCH,
    MOVE_COLLISION_COURSE,
    MOVE_ROLLOUT,
    MOVE_BODY_PRESS,
    MOVE_RAGE_FIST,
    MOVE_ACROBATICS,
    MOVE_DYNAMIC_PUNCH,
    MOVE_ZAP_CANNON,
    MOVE_INFERNO,
    MOVE_MIND_BLOWN,
    MOVE_STEEL_BEAM,
    MOVE_BOOMBURST,
    MOVE_MAKE_IT_RAIN,
    MOVE_STORM_THROW,
    MOVE_FROST_BREATH,
    MOVE_SHELL_SMASH,
    MOVE_STORED_POWER,
    MOVE_POWER_TRIP,
#else
    MOVE_PAY_DAY,
    MOVE_FIRE_PUNCH,
    MOVE_ICE_PUNCH,
    MOVE_THUNDER_PUNCH,
    MOVE_SWORDS_DANCE,
    MOVE_FLY,
    MOVE_BODY_SLAM,
    MOVE_SURF,
    MOVE_ICE_BEAM,
    MOVE_COUNTER,
    MOVE_DRAGON_RAGE,
    MOVE_EARTHQUAKE,
    MOVE_PSYCHIC,
    MOVE_METRONOME,
    MOVE_MIRROR_MOVE,
    MOVE_FIRE_BLAST,
    MOVE_SOFT_BOILED,
    MOVE_TRANSFORM,
    MOVE_SUBSTITUTE,
    MOVE_CURSE,
    MOVE_AEROBLAST,
    MOVE_MACH_PUNCH,
    MOVE_BELLY_DRUM,
    MOVE_ZAP_CANNON,
    MOVE_OUTRAGE,
    MOVE_GIGA_DRAIN,
    MOVE_ROLLOUT,
    MOVE_SACRED_FIRE,
    MOVE_MEGAHORN,
    MOVE_SYNTHESIS,
    MOVE_CRUNCH,
    MOVE_EXTREME_SPEED,
    MOVE_ANCIENT_POWER,
    MOVE_SHADOW_BALL,
    MOVE_FUTURE_SIGHT,
    MOVE_FAKE_OUT,
    MOVE_UPROAR,
    MOVE_WILL_O_WISP,
    MOVE_WISH,
    MOVE_ASSIST,
    MOVE_SUPERPOWER,
    MOVE_MAGIC_COAT,
    MOVE_BRICK_BREAK,
    MOVE_KNOCK_OFF,
    MOVE_SKILL_SWAP,
    MOVE_LUSTER_PURGE,
    MOVE_HYPER_VOICE,
    MOVE_BLAST_BURN,
    MOVE_HYDRO_CANNON,
    MOVE_OVERHEAT,
    MOVE_SIGNAL_BEAM,
    MOVE_AERIAL_ACE,
    MOVE_ICICLE_SPEAR,
    MOVE_FRENZY_PLANT,
    MOVE_BULK_UP,
    MOVE_VOLT_TACKLE,
    MOVE_CALM_MIND,
    MOVE_DRAGON_DANCE,
    MOVE_PSYCHO_BOOST,
    MOVE_ROCK_BLAST,
    MOVE_ERUPTION,
    MOVE_RECYCLE,
    MOVE_FACADE,
#endif
};

#include "data/rogue/custom_mons.h"

// These tables are generation pools only. Never decode an existing gift through them.
STATIC_ASSERT(MOVES_COUNT_ALL <= 1024, UniqueMoveIdWidth);
STATIC_ASSERT(ABILITIES_COUNT <= 512, UniqueAbilityIdWidth);

u32 RogueGift_GetCustomMonId(struct Pokemon* mon)
{
    return RogueGift_GetCustomMonIdBySpecies(GetMonData(mon, MON_DATA_SPECIES, NULL), GetMonData(mon, MON_DATA_OT_ID, NULL));
}

u32 RogueGift_GetCustomBoxMonId(struct BoxPokemon* mon)
{
    return RogueGift_GetCustomMonIdBySpecies(GetBoxMonData(mon, MON_DATA_SPECIES, NULL), GetBoxMonData(mon, MON_DATA_OT_ID, NULL));
}

static u16 TransformCheckSpecies(u16 species)
{
#ifdef ROGUE_EXPANSION
    // Special case (probably should get a proper fix for this)
    if(species >= SPECIES_PIKACHU_COSPLAY && species <= SPECIES_PICHU_SPIKY_EARED)
        return species;

    if(!gSpeciesInfo[species].isAlolanForm && !gSpeciesInfo[species].isGalarianForm && !gSpeciesInfo[species].isHisuianForm && !gSpeciesInfo[species].isPaldeanForm)
    {
        // Fix for castform/other form changes
        return GET_BASE_SPECIES_ID(species);
    }
#endif

    return species;
}

u32 RogueGift_GetCustomMonIdBySpecies(u16 species, u32 otId)
{
    u32 i;

#ifdef ROGUE_EXPANSION
    // The mega itself has it's own ability so don't redirect
    if(species == SPECIES_PIKIN_MEGA)
        return CUSTOM_MON_NONE;
#endif

    species = TransformCheckSpecies(species);

    if((otId & OTID_FLAG_CUSTOM_MON) && (otId & OTID_FLAG_DYNAMIC_CUSTOM_MON))
    {
        // otId is the custom mon id, as it encodes the data into it
        return otId;
    }
    if(otId & OTID_FLAG_CUSTOM_MON)
    {
        species = Rogue_GetEggSpecies(species);

        for(i = CUSTOM_MON_NONE + 1; i < CUSTOM_MON_COUNT; ++i)
        {
            struct CustomMonData const* monData = &sCustomPokemon[i];
            
            if(monData->otId == otId && Rogue_GetEggSpecies(monData->species) == species)
                return i;
        }
    }

    return CUSTOM_MON_NONE;
}

u16 RogueGift_GetCustomMonMove(u32 id, u8 i)
{
    if(id & OTID_FLAG_DYNAMIC_CUSTOM_MON)
    {
        u16 move = i < 3 ? (id >> (10 * i)) & 1023u : MOVE_NONE;
        return move < MOVES_COUNT ? move : MOVE_NONE;
    }
    else
    {
        AGB_ASSERT(id < CUSTOM_MON_COUNT);

        if(id != CUSTOM_MON_NONE)
        {
            struct CustomMonData const* monData = &sCustomPokemon[id];
            return i < monData->movesCount ? monData->moves[i] : MOVE_NONE;
        }
    }

    return MOVE_NONE;
}

u16 RogueGift_GetCustomMonMoveCount(u32 id)
{
    if(id & OTID_FLAG_DYNAMIC_CUSTOM_MON)
    {
        u8 count = 0;
        while (count < 3 && RogueGift_GetCustomMonMove(id, count))
            ++count;
        return count;
    }
    else
    {
        AGB_ASSERT(id < CUSTOM_MON_COUNT);

        if(id != CUSTOM_MON_NONE)
        {
            struct CustomMonData const* monData = &sCustomPokemon[id];

            if(id == CUSTOM_MON_ABBIE_MAREEP && !FlagGet(FLAG_ROGUE_UNLOCKED_PIKIN_EASTER_EGG))
            {
                // Don't show last move until activated easter egg
                return monData->movesCount - 1;
            }

            return monData->movesCount;
        }
    }

    return 0;
}

u8 RogueGift_MoveType(u32 id, u8 slot)
{
    u16 move = RogueGift_GetCustomMonMove(id, slot);
    if (move != MOVE_NONE && move < MOVES_COUNT)
    {
        u8 type = gBattleMoves[move].type;
        if (type < NUMBER_OF_MON_TYPES && IS_STANDARD_TYPE(type))
            return type;
    }
    return TYPE_NONE;
}

// A pair of identical move types replaces only the first type. Recheck
// stored tracker entries too, so old rolls preview and spawn the same way.
u8 RogueGift_ResolveTypeFlags(u32 id, u8 flags)
{
    if (flags == 3 && RogueGift_MoveType(id, 0) == RogueGift_MoveType(id, 1))
        return 1;
    return flags;
}

// OT-only ability lookups are for fixed gifts. Dynamic overrides live on the individual.
u16 RogueGift_GetCustomMonAbility(u32 id, u8 i)
{
    if (id & OTID_FLAG_DYNAMIC_CUSTOM_MON)
        return ABILITY_NONE;
    else
    {
        AGB_ASSERT(id < CUSTOM_MON_COUNT);

        if(id != CUSTOM_MON_NONE)
        {
            struct CustomMonData const* monData = &sCustomPokemon[id];
            return (monData->abilities != NULL && i < NUM_ABILITY_SLOTS) ? monData->abilities[i] : ABILITY_NONE;
        }
    }

    return ABILITY_NONE;
}

u16 RogueGift_GetCustomMonAbilityCount(u32 id)
{
    // Dynamic IDs and invalid indices have no entry in the static table.
    if ((id & OTID_FLAG_DYNAMIC_CUSTOM_MON) || id >= CUSTOM_MON_COUNT)
        return 0;
    else
    {
        struct CustomMonData const* monData = &sCustomPokemon[id];

        return (monData->abilities != NULL) ? NUM_ABILITY_SLOTS : 0;
    }
}

bool8 RogueGift_CanRenameCustomMon(u32 id)
{
    if(id & OTID_FLAG_DYNAMIC_CUSTOM_MON)
    {
        return TRUE;
    }
    else
    {
        // We're allowed to rename exotics, as they're technically dynamic custom mons too
        struct CustomMonData const* monData = &sCustomPokemon[id];

        return monData->customTrainerId == CUSTOM_TRAINER_EXOTIC;
    }
}

bool8 RogueGift_DisplayCustomMonRarity(u32 id)
{
    if(id & OTID_FLAG_DYNAMIC_CUSTOM_MON)
        return TRUE;
    else
    {
        struct CustomMonData const* monData = &sCustomPokemon[id]; 
        if(monData->customTrainerId == CUSTOM_TRAINER_EXOTIC)
            return TRUE;
    }

    return FALSE;
}

u8 RogueGift_GetCustomMonRarity(u32 id)
{
    if(id & OTID_FLAG_DYNAMIC_CUSTOM_MON)
    {
        u16 count = RogueGift_GetCustomMonMoveCount(id);
        return count >= 3 ? UNIQUE_RARITY_EPIC : count == 1 ? UNIQUE_RARITY_RARE : UNIQUE_RARITY_COMMON;
    }
    else
    {
        struct CustomMonData const* monData = &sCustomPokemon[id]; 
        AGB_ASSERT(id < CUSTOM_MON_COUNT);

        switch (monData->customTrainerId)
        {
        case CUSTOM_TRAINER_COMMON:
            return UNIQUE_RARITY_COMMON;
        
        case CUSTOM_TRAINER_RARE:
            return UNIQUE_RARITY_RARE;
        
        case CUSTOM_TRAINER_EPIC:
            return UNIQUE_RARITY_EPIC;
        
        case CUSTOM_TRAINER_EXOTIC:
            return UNIQUE_RARITY_EXOTIC;
        }

        // We expect most/all of these to be classed as exotic
        return UNIQUE_RARITY_EXOTIC;
    }
}

u8 const* RogueGift_GetRarityName(u8 rarity)
{
    switch (rarity)
    {
    case UNIQUE_RARITY_COMMON:
        return sCustomTrainers[CUSTOM_TRAINER_COMMON].name;
    
    case UNIQUE_RARITY_RARE:
        return sCustomTrainers[CUSTOM_TRAINER_RARE].name;
    
    case UNIQUE_RARITY_EPIC:
        return sCustomTrainers[CUSTOM_TRAINER_EPIC].name;
    
    case UNIQUE_RARITY_EXOTIC:
        return sCustomTrainers[CUSTOM_TRAINER_EXOTIC].name;
    }

    AGB_ASSERT(FALSE);
    return sCustomTrainers[CUSTOM_TRAINER_QUESTS].name;
}

void RogueGift_CreateMon(u32 customMonId, struct Pokemon* mon, u16 species, u8 level, u8 fixedIV)
{
    const struct UniqueTraits empty = {0};
    RogueGift_CreateWithTraits(customMonId, empty, mon, species, level, fixedIV);
}

// Assign instead of incrementing so capture and Safari cannot stack the bonuses.
static void ApplyUniqueTraits(struct Pokemon *mon, struct UniqueTraits traits)
{
    struct BoxPokemon *box = &mon->box;
    u8 i;
    traits.types = RogueGift_ResolveTypeFlags(box->otId, traits.types);
    box->traits = traits;
    for (i = 0; i < 2; ++i)
    {
        u8 type = RogueGift_MoveType(box->otId, i);
        if ((traits.types & (1u << i)) && type != TYPE_NONE)
        {
            u8 value = F_DYNAMIC_TYPE_SET | type;
            SetMonData(mon, i ? MON_DATA_CUSTOM_TYPE2 : MON_DATA_CUSTOM_TYPE1, &value);
        }
    }
    for (i = 0; i < 6; ++i)
    {
        u8 value = traits.stats & (1u << i) ? UNIQUE_STAT_UNITS : 0;
        SetMonData(mon, MON_DATA_CUSTOM_HP + i, &value);
    }
    CalculateMonStats(mon);
}

void RogueGift_CreateWithTraits(u32 customMonId, struct UniqueTraits traits, struct Pokemon* mon, u16 species, u8 level, u8 fixedIV)
{
    struct CustomTrainerData const* trainerData = NULL;
    u32 temp = 0;
    // Validate before either count lookup. A debug assertion by itself
    // cannot prevent out-of-range reads when execution continues.
    if (!(customMonId & OTID_FLAG_DYNAMIC_CUSTOM_MON) && customMonId >= CUSTOM_MON_COUNT)
    {
        AGB_ASSERT(FALSE);
        return;
    }
    u16 customMoveCount = RogueGift_GetCustomMonMoveCount(customMonId);
    u16 customAbilityCount = RogueGift_GetCustomMonAbilityCount(customMonId);
    
    if(customMonId & OTID_FLAG_DYNAMIC_CUSTOM_MON)
    {
        u8 customTrainerId = sRarityToCustomTrainerIndex[traits.rarity];
        trainerData = &sCustomTrainers[customTrainerId];

        ZeroMonData(mon);
        CreateMon(mon, species, level, fixedIV, 0, 0, OT_ID_CUSTOM_MON, customMonId);

        ApplyUniqueTraits(mon, traits);
        // Assign pokeball
        temp = ITEM_ROGUE_BALL;
        SetMonData(mon, MON_DATA_POKEBALL, &temp);
    }
    else
    {
        struct CustomMonData const* monData = &sCustomPokemon[customMonId]; 
        trainerData = &sCustomTrainers[monData->customTrainerId];

        AGB_ASSERT(customMonId < CUSTOM_MON_COUNT);
        AGB_ASSERT(Rogue_GetEggSpecies(species) == Rogue_GetEggSpecies(monData->species));
        AGB_ASSERT(trainerData->trainerId & OTID_FLAG_CUSTOM_MON);
        AGB_ASSERT(!(trainerData->trainerId & OTID_FLAG_DYNAMIC_CUSTOM_MON));

        ZeroMonData(mon);
        CreateMon(mon, species, level, fixedIV, 0, 0, OT_ID_CUSTOM_MON, trainerData->trainerId);

        // Update nickname
        if(monData->nickname != NULL)
        {
            SetMonData(mon, MON_DATA_NICKNAME, monData->nickname);
        }

        // Assign pokeball
        temp = monData->pokeball;
        SetMonData(mon, MON_DATA_POKEBALL, &temp);

        // Set shiny state
        temp = monData->isShiny ? 1 : 0;
        SetMonData(mon, MON_DATA_IS_SHINY, &temp);
    }

    // Met location
    temp = METLOC_FATEFUL_ENCOUNTER;
    SetMonData(mon, MON_DATA_MET_LOCATION, &temp);

    // Update OT colour
    temp = trainerData->trainerColour;
    SetMonData(mon, MON_DATA_OT_GENDER, &temp);

    // Only fresh gifts and reconstructed catches start with custom moves.
    // Append the species defaults in order, skipping any already equipped.
    if (customMoveCount)
    {
        u16 defaults[MAX_MON_MOVES];
        for (u8 i = 0; i < MAX_MON_MOVES; ++i)
        {
            defaults[i] = GetMonData(mon, MON_DATA_MOVE1 + i, NULL);
            SetMonMoveSlot(mon, MOVE_NONE, i);
        }
        for (u8 i = 0; i < customMoveCount && i < MAX_MON_MOVES; ++i)
        {
            u16 move = RogueGift_GetCustomMonMove(customMonId, i);
            if (move != MOVE_NONE && move < MOVES_COUNT)
                GiveMoveToMon(mon, move);
        }
        for (u8 i = 0; i < MAX_MON_MOVES && defaults[i] != MOVE_NONE; ++i)
            if (GiveMoveToMon(mon, defaults[i]) == MON_HAS_MAX_MOVES)
                break;
    }

    // Default custom ability
    if(customAbilityCount)
    {
        temp = (RogueGift_GetCustomMonAbility(customMonId, 1) != ABILITY_NONE) ? (Random() % 2) : 0;
        SetMonData(mon, MON_DATA_ABILITY_NUM, &temp);
    }
}

// Only choose IDs that the innate resolver accepts without substitution.
static u16 RollGiftAbility(u16 species, bool8 innate, u16 exclude)
{
    u32 start = Random() % ARRAY_COUNT(sDynamicCustomMonAbilities);
    u32 n, slot;
    for (n = 0; n < ARRAY_COUNT(sDynamicCustomMonAbilities); ++n)
    {
        u16 id = sDynamicCustomMonAbilities[(start + n) % ARRAY_COUNT(sDynamicCustomMonAbilities)];
        if (!id || id >= ABILITIES_COUNT || id == exclude || id == GetSpeciesInnate(species))
            continue;
        if (innate && ResolveInnateId(id) != id)
            continue;
        for (slot = 0; slot < NUM_ABILITY_SLOTS; ++slot)
            if (GetAbilityBySpecies(species, slot, 0) == id)
                break;
        if (slot == NUM_ABILITY_SLOTS)
            return id;
    }
    return ABILITY_NONE;
}

u32 RogueGift_CreateDynamicMonId(u8 rarity, u16 species, struct UniqueTraits *traits)
{
    u16 i;
    u8 moves = rarity == UNIQUE_RARITY_EPIC ? 3 : rarity == UNIQUE_RARITY_RARE ? 1 : 2;
    u32 id = OTID_FLAG_CUSTOM_MON | OTID_FLAG_DYNAMIC_CUSTOM_MON;
    u8 count, first;
    *traits = (struct UniqueTraits){0};
    traits->rarity = rarity;

    // Start query with moves which are valid
    RogueCustomQuery_Begin();

    for (i = 0; i < ARRAY_COUNT(sDynamicCustomMonMoves); i++)
    {
        if (sDynamicCustomMonMoves[i] && sDynamicCustomMonMoves[i] < MOVES_COUNT)
            RogueMiscQuery_EditElement(QUERY_FUNC_INCLUDE, sDynamicCustomMonMoves[i]);
    }

    for (i = 0; gRoguePokemonProfiles[species].levelUpMoves[i].move != MOVE_NONE; i++)
    {
        RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, gRoguePokemonProfiles[species].levelUpMoves[i].move);
    }

    for (i = 0; gRoguePokemonProfiles[species].tutorMoves[i] != MOVE_NONE; i++)
    {
        RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, gRoguePokemonProfiles[species].tutorMoves[i]);
    }

    for (i = 0; i < moves && RogueMiscQuery_AnyActiveElements(); ++i)
    {
        u16 move = RogueMiscQuery_SelectRandomElement(Random());
        RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, move);
        id |= (u32)move << (10 * i);
    }
    RogueCustomQuery_End();

    if (rarity == UNIQUE_RARITY_RARE || rarity == UNIQUE_RARITY_EPIC)
    {
        u8 choice = 1 + Random() % (rarity == UNIQUE_RARITY_EPIC ? 3 : 2);
        if (choice & 1)
            traits->ability = RollGiftAbility(species, FALSE, ABILITY_NONE);
        if (choice & 2)
            traits->innate = RollGiftAbility(species, TRUE, traits->ability);
        traits->customInnate = traits->innate != ABILITY_NONE;
    }

    // Roll each eligible type independently. An absent move cannot change its type.
    for (i = 0; i < 2; ++i)
    {
        u8 type = RogueGift_MoveType(id, i);
        if (type != TYPE_NONE && type != gSpeciesInfo[species].types[i] && (Random() & 1))
            traits->types |= 1u << i;
    }

    traits->types = RogueGift_ResolveTypeFlags(id, traits->types);

    // Uniform 0/1/2 boosts. Sample without replacement.
    count = Random() % 3;
    if (count)
    {
        first = Random() % 6;
        traits->stats = 1u << first;
        if (count == 2)
            traits->stats |= 1u << ((first + 1 + Random() % 5) % 6);
    }
    return id;
}

static bool8 IsDynamicUniqueMonValid(struct UniqueMon* mon)
{
    return !(mon->species == SPECIES_NONE || mon->customMonId == 0 || mon->countDown == 0);
}

static u8 RandomRarity()
{
    u8 rarity;

    switch (Random() % 21)
    {
    case 0:
    case 19:
    case 20:
        rarity = UNIQUE_RARITY_EPIC;
        break;

    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
        rarity = UNIQUE_RARITY_EPIC;
        break;

    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
        rarity = UNIQUE_RARITY_RARE;
        break;
    
    case 13:
    case 14:
    case 15:
    case 16:
    case 17:
    case 18:
        rarity = UNIQUE_RARITY_COMMON;
        break;

    default:
        AGB_ASSERT(FALSE);
        rarity = UNIQUE_RARITY_COMMON;
        break;
    }

    if(rarity == UNIQUE_RARITY_EXOTIC && !RogueHub_HasUpgrade(HUB_UPGRADE_LAB_UNIQUE_MON_RARITY_EXOTIC))
        rarity = UNIQUE_RARITY_EPIC;

    if(rarity == UNIQUE_RARITY_EPIC && !RogueHub_HasUpgrade(HUB_UPGRADE_LAB_UNIQUE_MON_RARITY_EPIC))
        rarity = UNIQUE_RARITY_RARE;

    if(rarity == UNIQUE_RARITY_RARE && !RogueHub_HasUpgrade(HUB_UPGRADE_LAB_UNIQUE_MON_RARITY_RARE))
        rarity = UNIQUE_RARITY_COMMON;

    return rarity;
}

bool8 RogueGift_CanConsultUniquePC(void)
{
    // Bill sets this existing save flag during his introduction. Checking the
    // lab too keeps the shortcut hidden until the building is available.
    return FlagGet(FLAG_ROGUE_MET_BILL) && RogueHub_HasUpgrade(HUB_UPGRADE_LAB_UNIQUE_MON_LAB);
}

static bool8 IsSlotUnlocked(u8 slot)
{
    if(RogueHub_HasUpgrade(HUB_UPGRADE_LAB_UNIQUE_MON_LAB))
    {
        // 3 slots unlocked by default
        if(slot <= 2)
            return TRUE;

        if(slot == 3)
            return RogueHub_HasUpgrade(HUB_UPGRADE_LAB_UNIQUE_MON_SLOTS0);

        if(slot == 4)
            return RogueHub_HasUpgrade(HUB_UPGRADE_LAB_UNIQUE_MON_SLOTS1);
    }

    return FALSE;
}

static bool8 IsCustomMonInUse(u32 customMonId)
{
    u32 i;

    for(i = 0; i < DYNAMIC_UNIQUE_MON_COUNT; ++i)
    {
        if(IsDynamicUniqueMonValid(&gRogueProgressPtr->dynamicUniquePokemon[i]) && gRogueProgressPtr->dynamicUniquePokemon[i].customMonId == customMonId)
            return TRUE;
    }

    return FALSE;
}

static u32 SelectUnusedUnlockedExoticMon()
{
    struct RogueQuestReward const* reward;
    u32 currentList[CUSTOM_MON_COUNT];
    u32 listSize = 0;
    u32 questId, j;
    u32 questCount;

    for(j = 0; j < CUSTOM_MON_COUNT; ++j)
    {
        if(sCustomPokemon[j].isDefaultSpawn)
            currentList[listSize++] = j;
    }

    // Populate with exotic mons we have already unlocked
    for(questId = 0; questId < QUEST_ID_COUNT; ++questId)
    {
        if(RogueQuest_HasCollectedRewards(questId))
        {
            questCount = RogueQuest_GetRewardCount(questId);

            for(j = 0; j < questCount; ++j)
            {
                reward = RogueQuest_GetReward(questId, j);

                if(reward->type == QUEST_REWARD_POKEMON && reward->perType.pokemon.customMonId != 0)
                {
                    if(!IsCustomMonInUse(reward->perType.pokemon.customMonId))
                        currentList[listSize++] = reward->perType.pokemon.customMonId;
                }
            }
        }
    }

    // Pick from random options
    if(listSize != 0)
        return currentList[Random() % listSize];

    return 0;
}

static void FillDynamicCustomMons(bool8 fillOnly)
{
    u8 i, write;
    u16 newSpecies[DYNAMIC_UNIQUE_MON_COUNT] = {0};
    u32 vacancies = 0;

    // Looking at a full tracker must not perform a query or draw randomness.
    if (fillOnly)
    {
        for (i = 0; i < DYNAMIC_UNIQUE_MON_COUNT; ++i)
            if (IsSlotUnlocked(i) && !IsDynamicUniqueMonValid(&gRogueProgressPtr->dynamicUniquePokemon[i]))
                vacancies |= 1u << i;
        if (!vacancies)
            return;
    }

    // We use query below, so grab some new unique species now
    {
        u8 dexVariantToRestore = RoguePokedex_GetDexVariant();

        RogueMonQuery_Begin();
        RogueMonQuery_IsSpeciesActiveForceDexChecking(); // Only allows mon from our current dex to be generated
        RogueMonQuery_TransformIntoEggSpecies();
        RogueMonQuery_IsLegendaryImpossibleToEncounter(QUERY_FUNC_EXCLUDE);
        //RogueMonQuery_IsLegendary(QUERY_FUNC_EXCLUDE);
        
        for(i = 0; i < DYNAMIC_UNIQUE_MON_COUNT; ++i)
        {
            if(IsDynamicUniqueMonValid(&gRogueProgressPtr->dynamicUniquePokemon[i]))
            {
                RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, gRogueProgressPtr->dynamicUniquePokemon[i].species);
            }
        }

        // Remove random entries until we can safely calcualte weights without going over
        while(RogueWeightQuery_IsOverSafeCapacity())
        {
            RogueMiscQuery_FilterByChance(Random(), QUERY_FUNC_INCLUDE, 50, DYNAMIC_UNIQUE_MON_COUNT);
        }

        RogueWeightQuery_Begin();
        RogueWeightQuery_FillWeights(1);

        for(i = 0; i < DYNAMIC_UNIQUE_MON_COUNT; ++i)
        {
            if (fillOnly && !(vacancies & (1u << i)))
                continue;
            if (!RogueWeightQuery_HasAnyWeights())
                break;
            newSpecies[i] = RogueWeightQuery_SelectRandomFromWeightsWithUpdate(Random(), 0);
        }

        RogueWeightQuery_End();

        RogueMonQuery_End();

        RoguePokedex_SetDexVariant(dexVariantToRestore);
    }

    // Lab refreshes compact the list. An in-run consultation preserves indices.
    if (!fillOnly)
    {
        write = 0;
        for(i = 0; i < DYNAMIC_UNIQUE_MON_COUNT; ++i)
        {
            if(IsDynamicUniqueMonValid(&gRogueProgressPtr->dynamicUniquePokemon[i]))
            {
                if(write != i)
                {
                    memcpy(&gRogueProgressPtr->dynamicUniquePokemon[write], &gRogueProgressPtr->dynamicUniquePokemon[i], sizeof(struct UniqueMon));
                    memset(&gRogueProgressPtr->dynamicUniquePokemon[i], 0, sizeof(struct UniqueMon));
                }

                write++;
            }
            else
            {
                memset(&gRogueProgressPtr->dynamicUniquePokemon[i], 0, sizeof(struct UniqueMon));
            }
        }
    }

    // Replace invalid mons
    for(i = 0; i < DYNAMIC_UNIQUE_MON_COUNT; ++i)
    {
        // We don't want to populate slots that aren't active
        if (!IsSlotUnlocked(i) || newSpecies[i] == SPECIES_NONE)
            continue;

        if(!IsDynamicUniqueMonValid(&gRogueProgressPtr->dynamicUniquePokemon[i]))
        {
            u8 rarity = RandomRarity();
            gRogueProgressPtr->dynamicUniquePokemon[i] = (struct UniqueMon){0};

            gRogueProgressPtr->dynamicUniquePokemon[i].countDown = 60 + 30 * i; // Time remaining is based on the slot

            if(rarity == UNIQUE_RARITY_EXOTIC)
            {
                u32 customMonId = SelectUnusedUnlockedExoticMon();

                if(customMonId != 0)
                {
                    struct CustomMonData const* monData = &sCustomPokemon[customMonId];
                    AGB_ASSERT(customMonId < CUSTOM_MON_COUNT);

                    gRogueProgressPtr->dynamicUniquePokemon[i].species = Rogue_GetEggSpecies(monData->species);
                    gRogueProgressPtr->dynamicUniquePokemon[i].customMonId = customMonId;
                    continue;
                }

                // Fallback to just have an epic mon in this slot
                rarity = UNIQUE_RARITY_EPIC;
            }

            gRogueProgressPtr->dynamicUniquePokemon[i].species = newSpecies[i];
            gRogueProgressPtr->dynamicUniquePokemon[i].customMonId = RogueGift_CreateDynamicMonId(rarity, newSpecies[i], &gRogueProgressPtr->dynamicUniquePokemon[i].traits);
        }
    }

}

void RogueGift_EnsureDynamicCustomMonsAreValid(void)
{
    FillDynamicCustomMons(FALSE);
}

// Called by Bill's tracking script before displaying slot zero.
void RogueGift_FillEmptyRunSlots(void)
{
    FillDynamicCustomMons(TRUE);
}

void RogueGift_ClearDynamicCustomMons()
{
    memset(&gRogueProgressPtr->dynamicUniquePokemon[0], 0, sizeof(struct UniqueMon) * DYNAMIC_UNIQUE_MON_COUNT);
}

struct UniqueMon* RogueGift_GetDynamicUniqueMon(u8 slot)
{
    AGB_ASSERT(slot < DYNAMIC_UNIQUE_MON_COUNT);
    return &gRogueProgressPtr->dynamicUniquePokemon[slot];
}

// Kleen | Stop at zero. Decrementing an unsigned zero would wrap to a large number and
// bring an expired entry back.
void RogueGift_CountDownDynamicCustomMons()
{
    u8 i;

    for(i = 0; i < DYNAMIC_UNIQUE_MON_COUNT; ++i)
    {
        if(gRogueProgressPtr->dynamicUniquePokemon[i].countDown != 0)
            --gRogueProgressPtr->dynamicUniquePokemon[i].countDown;
    }
}

void RogueGift_RemoveDynamicCustomMon(u32 customMonId, u16 species)
{
    u8 i;

    for(i = 0; i < DYNAMIC_UNIQUE_MON_COUNT; ++i)
    {
        if(gRogueProgressPtr->dynamicUniquePokemon[i].customMonId == customMonId
            && gRogueProgressPtr->dynamicUniquePokemon[i].species == Rogue_GetEggSpecies(species))
        {
            memset(&gRogueProgressPtr->dynamicUniquePokemon[i], 0, sizeof(struct UniqueMon));
        }
    }
}

bool8 RogueGift_IsDynamicMonSlotEnabled(u8 slot)
{
    AGB_ASSERT(slot < DYNAMIC_UNIQUE_MON_COUNT);

    if(!IsSlotUnlocked(slot))
        return FALSE;

    return IsDynamicUniqueMonValid(&gRogueProgressPtr->dynamicUniquePokemon[slot]);
}

// Kleen | Look up the family used by the tracker. Encounter weighting and creation both
// need to agree on which active unique entry matches this species.
struct UniqueMon *RogueGift_FindUnique(u16 species)
{
    u8 i;

    species = Rogue_GetEggSpecies(species);

    for(i = 0; i < DYNAMIC_UNIQUE_MON_COUNT; ++i)
    {
        if(RogueGift_IsDynamicMonSlotEnabled(i))
        {
            if(gRogueProgressPtr->dynamicUniquePokemon[i].species == species)
                return &gRogueProgressPtr->dynamicUniquePokemon[i];
        }
    }

    return NULL;
}

u32 RogueGift_TryFindEnabledDynamicCustomMonForSpecies(u16 species)
{
    struct UniqueMon *entry = RogueGift_FindUnique(species);
    return entry ? entry->customMonId : 0;
}

// Type tints adapted from Pokabbie's expansion-dev rogue_colour_utils.c
// and rogue_gifts.c. Use the actual encoded type choices; both can coexist.
struct HSV { u8 h, s, v; };
#define UNIQUE_CHANNEL(x) ((x) * 255 / 31)
static const u16 sUniqueTypeColors[NUMBER_OF_MON_TYPES] =
{
    [TYPE_NORMAL] = RGB2GBA(255, 236, 206),
    [TYPE_FIGHTING] = RGB2GBA(179, 39, 27),
    [TYPE_FLYING] = RGB2GBA(154, 217, 232),
    [TYPE_POISON] = RGB2GBA(254, 20, 255),
    [TYPE_GROUND] = RGB2GBA(142, 102, 59),
    [TYPE_ROCK] = RGB2GBA(202, 162, 86),
    [TYPE_BUG] = RGB2GBA(188, 202, 121),
    [TYPE_GHOST] = RGB_WHITE, //RGB2GBA(106, 46, 142),
    [TYPE_STEEL] = RGB2GBA(142, 142, 142),
    [TYPE_MYSTERY] = RGB_WHITE,
    [TYPE_FIRE] = RGB2GBA(255, 170, 71),
    [TYPE_WATER] = RGB2GBA(37, 178, 255),
    [TYPE_GRASS] = RGB2GBA(33, 255, 32),
    [TYPE_ELECTRIC] = RGB2GBA(255, 227, 20),
    [TYPE_PSYCHIC] = RGB2GBA(254, 80, 255),
    [TYPE_ICE] = RGB2GBA(163, 255, 253),
    [TYPE_DRAGON] = RGB2GBA(43, 40, 255),
    [TYPE_DARK] = RGB2GBA(91, 91, 91),
#ifdef ROGUE_EXPANSION
    [TYPE_FAIRY] = RGB2GBA(255, 192, 234),
    [TYPE_STELLAR] = RGB(10, 18, 27),
#endif
};
static u16 HSVToRGB(struct HSV hsv)
{
    u8 r, g, b;
    u8 region, remainder, p, q, t;
    
    if (hsv.s == 0)
    {
        r = hsv.v;
        g = hsv.v;
        b = hsv.v;
        return RGB2GBA(r, g, b);
    }
    
    region = hsv.h / 43;
    remainder = (hsv.h - (region * 43)) * 6; 
    
    p = (hsv.v * (255 - hsv.s)) >> 8;
    q = (hsv.v * (255 - ((hsv.s * remainder) >> 8))) >> 8;
    t = (hsv.v * (255 - ((hsv.s * (255 - remainder)) >> 8))) >> 8;
    
    switch (region)
    {
        case 0:
            r = hsv.v; g = t; b = p;
            break;
        case 1:
            r = q; g = hsv.v; b = p;
            break;
        case 2:
            r = p; g = hsv.v; b = t;
            break;
        case 3:
            r = p; g = q; b = hsv.v;
            break;
        case 4:
            r = t; g = p; b = hsv.v;
            break;
        default:
            r = hsv.v; g = p; b = q;
            break;
    }
    
    return RGB2GBA(r, g, b);
}

static struct HSV RGBtoHSV(u16 rgb)
{
    struct HSV hsv;
    u8 r, g, b, rgbMin, rgbMax;

    r = UNIQUE_CHANNEL(GET_R(rgb));
    g = UNIQUE_CHANNEL(GET_G(rgb));
    b = UNIQUE_CHANNEL(GET_B(rgb));

    rgbMin = r < g ? (r < b ? r : b) : (g < b ? g : b);
    rgbMax = r > g ? (r > b ? r : b) : (g > b ? g : b);
    
    hsv.v = rgbMax;
    if (hsv.v == 0)
    {
        hsv.h = 0;
        hsv.s = 0;
        return hsv;
    }

    hsv.s = 255 * (s32)(rgbMax - rgbMin) / hsv.v;
    if (hsv.s == 0)
    {
        hsv.h = 0;
        return hsv;
    }

    if (rgbMax == r)
        hsv.h = 0 + 43 * (g - b) / (rgbMax - rgbMin);
    else if (rgbMax == g)
        hsv.h = 85 + 43 * (b - r) / (rgbMax - rgbMin);
    else
        hsv.h = 171 + 43 * (r - g) / (rgbMax - rgbMin);

    return hsv;
}

static u16 UniqueHueShift(u16 chosenColour, u16 layerWhitePoint, u16 inputColour)
{
    struct HSV inputHSV = RGBtoHSV(inputColour);
    struct HSV chosenHSV = RGBtoHSV(chosenColour);
    struct HSV whitePointHSV = RGBtoHSV(layerWhitePoint);
    s32 s = inputHSV.s;
    s32 sDelta = (s32)chosenHSV.s - (s32)whitePointHSV.s;
    s32 v = inputHSV.v;
    s32 vDelta = (s32)chosenHSV.v - (s32)whitePointHSV.v;
    
    inputHSV.h -= whitePointHSV.h;
    inputHSV.h += chosenHSV.h;

    s += sDelta;
    inputHSV.s = min(255, max(0, s));
    v += vDelta;
    inputHSV.v = min(255, max(0, v));

    return HSVToRGB(inputHSV);
}


static u8 UniqueHueDistance(u8 a, u8 b)
{
    u8 dist = a >= b ? a - b : b - a;
    return dist > 128 ? 256 - dist : dist;
}

static u8 ShinyTintType(u8 type)
{
    if (type != TYPE_NONE)
    {
        do { type = (type + 5) % NUMBER_OF_MON_TYPES; }
        while (!IS_STANDARD_TYPE(type));
    }
    return type;
}

bool8 RogueGift_TintPalette(u32 id, u8 flags, bool8 shiny, u16 *pal)
{
    struct HSV colors[16];
    u8 layers[16] = {0};
    u8 type[2] = {TYPE_NONE, TYPE_NONE};
    u8 point[2] = {0, 0};
    u8 near = 0, far = 0, anchor = 0, i, count = 0;
    u16 dist = 0;
    s32 total = 0;
    u8 average;
    if (!(id & OTID_FLAG_DYNAMIC_CUSTOM_MON) || !(flags & 3))
        return FALSE;
    for (i = 0; i < 2; i++)
        if (flags & (1 << i))
            type[i] = RogueGift_MoveType(id, i);
    if (type[0] == TYPE_NONE && type[1] == TYPE_NONE)
        return FALSE;
    // Ignore transparency and near-black outlines. Pure gray is a fallback
    // for otherwise completely achromatic Pokemon.
    for (i = 1; i < 16; i++)
    {
        colors[i] = RGBtoHSV(pal[i]);
        if (colors[i].s && colors[i].v > 20)
        {
            if (!count) anchor = colors[i].h;
            total += (s8)(colors[i].h - anchor);
            count++;
            layers[i] = 1;
        }
    }
    if (!count)
    {
        for (i = 1; i < 16; i++)
            if (colors[i].v > 20)
                layers[i] = 1;
        average = 0;
    }
    else
        average = anchor + total / count;
    // Nearest and furthest hue to the palette average, then two hue layers.
    for (i = 1; i < 16; i++)
    {
        if (!layers[i]) continue;
        if (!near || UniqueHueDistance(colors[i].h, average) < UniqueHueDistance(colors[near].h, average))
            near = i;
        if (!far || UniqueHueDistance(colors[i].h, average) > dist)
        {
            far = i;
            dist = UniqueHueDistance(colors[i].h, average);
        }
    }
    if (!near) return FALSE;
    for (i = 1; i < 16; i++)
    {
        u8 layer;
        if (!layers[i]) continue;
        layer = UniqueHueDistance(colors[i].h, colors[far].h) < UniqueHueDistance(colors[i].h, colors[near].h);
        layers[i] = layer + 1;
        if (!point[layer] || colors[i].v > colors[point[layer]].v)
            point[layer] = i;
    }
    // A one-hue species still recolors for a secondary-only type change.
    if (!point[1] && type[0] == TYPE_NONE)
        type[0] = type[1];
    if (shiny)
    {
        type[0] = ShinyTintType(type[0]);
        type[1] = ShinyTintType(type[1]);
    }
    // Calculate both white points before modifying any colors.
    {
        u16 whitePoint[2] = {pal[point[0]], pal[point[1]]};
        for (i = 1; i < 16; i++)
        {
            u8 layer;
            if (!layers[i]) continue;
            layer = layers[i] - 1;
            if (type[layer] != TYPE_NONE)
                pal[i] = UniqueHueShift(sUniqueTypeColors[type[layer]], whitePoint[layer], pal[i]);
        }
    }
    return TRUE;
}
#undef UNIQUE_CHANNEL
