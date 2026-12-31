#include "global.h"
#include "test/test.h"
#include "constants/abilities.h"
#include "constants/event_objects.h"
#include "constants/layouts.h"
#include "constants/moves.h"
#include "constants/rogue.h"
#include "constants/rogue_pokedex.h"
#include "event_data.h"
#include "event_object_movement.h"
#include "overworld.h"
#include "pokemon.h"
#include "random.h"
#include "rogue_adventurepaths.h"
#include "rogue_baked.h"
#include "rogue_controller.h"
#include "rogue_followmon.h"
#include "rogue_gifts.h"
#include "rogue_hub.h"
#include "rogue_pokedex.h"
#include "rogue_popup.h"
#include "rogue_save.h"
#include "rogue_settings.h"

extern void Rogue_TestRollHoneyTreeGrass(void);
extern u8 Rogue_TestNotifyTrackedEncounters(u16 visitor);

// Kleen | Reproduce the three-badge Kanto room whose first roll was Dark.
// The seed is a fixture, not a special case in the encounter generator.
static void StartHoneyTree(void)
{
    SaveBlockRogue_ClearData();
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    FlagClear(FLAG_SYS_SAFARI_MODE);
    FlagClear(FLAG_ROGUE_WILD_SAFARI);
    RoguePokedex_SetDexVariant(POKEDEX_VARIANT_KANTO_RBY);
    Rogue_SetConfigToggle(CONFIG_TOGGLE_OVERWORLD_MONS, TRUE);
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    memset(&gRogueAdvPath, 0, sizeof(gRogueAdvPath));
    gRogueRun.currentDifficulty = 3;
    gRogueRun.adventureRoomId = 15;
    gRogueAdvPath.currentRoomType = ADVPATH_ROOM_HONEY_TREE;
    gRogueAdvPath.roomCount = 16;
    gRogueAdvPath.rooms[15].roomType = ADVPATH_ROOM_HONEY_TREE;
    gRogueAdvPath.rooms[15].rngSeed = 55893;
    SeedRogueRng(55893);
}

static void EndHoneyTree(void)
{
    Rogue_ClearPopupQueue();
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    memset(&gRogueAdvPath, 0, sizeof(gRogueAdvPath));
    SaveBlockRogue_ClearData();
}

TEST("Kleen honey grass recovers Kanto Dark without spending bait or changing the next roll")
{
    StartHoneyTree();
    EXPECT_EQ(RoguePokedex_GetDexVariant(), POKEDEX_VARIANT_KANTO_RBY);
    EXPECT_EQ(RogueRandom() % NUMBER_OF_MON_TYPES, TYPE_DARK);
    u16 next = RogueRandom();
    SeedRogueRng(55893);
    EXPECT_EQ(Rogue_SelectHoneyTreeEncounterRoom(), SPECIES_NONE);
    gRogueRun.honeyTreePokeblockTypeFlags = MON_TYPE_VAL_TO_FLAGS(TYPE_FIRE);
    gRogueAdvPath.currentRoomParams.perType.honeyTree.species = SPECIES_CHARMELEON;
    Rogue_TestRollHoneyTreeGrass();
    u16 species = Rogue_SelectRandomWildMon();
    EXPECT(species != SPECIES_NONE && RoguePokedex_IsSpeciesEnabled(species));
    EXPECT(!RoguePokedex_IsSpeciesLegendary(species));
    EXPECT(Rogue_AreWildMonEnabled());
    EXPECT_EQ(RogueRandom(), next);
    EXPECT_EQ(gRogueRun.honeyTreePokeblockTypeFlags, MON_TYPE_VAL_TO_FLAGS(TYPE_FIRE));
    EXPECT_EQ(gRogueAdvPath.currentRoomParams.perType.honeyTree.species, SPECIES_CHARMELEON);
    Rogue_SetConfigToggle(CONFIG_TOGGLE_OVERWORLD_MONS, FALSE);
    EXPECT_EQ(Rogue_SelectRandomWildMon(), species);
    EXPECT(!Rogue_AreWildMonEnabled());
    EndHoneyTree();
}

TEST("Kleen honey reload repairs old empty grass once and preserves valid encounters and catches")
{
    StartHoneyTree();
    u16 layout = gMapHeader.mapLayoutId;
    gMapHeader.mapLayoutId = LAYOUT_ROGUE_ENCOUNTER_HONEY_TREE;
    Rogue_TestRollHoneyTreeGrass();
    u16 expected = gRogueRun.wildEncounters.species[0];
    EXPECT(expected != SPECIES_NONE);
    memset(gRogueRun.wildEncounters.species, 0, sizeof(gRogueRun.wildEncounters.species));
    SeedRogueRng(1234);
    Rogue_OnLoadMap();
    EXPECT_EQ(Rogue_SelectRandomWildMon(), expected);
    gRogueRun.wildEncounters.species[0] = SPECIES_EEVEE;
    gRogueRun.wildEncounters.catchCounts[0] = 4;
    Rogue_OnLoadMap();
    EXPECT_EQ(Rogue_SelectRandomWildMon(), SPECIES_EEVEE);
    EXPECT_EQ(gRogueRun.wildEncounters.catchCounts[0], 4);
    gMapHeader.mapLayoutId = layout;
    EndHoneyTree();
}

static struct UniqueMon *TrackHoneyMon(u16 species)
{
    RogueHub_SetUpgrade(HUB_UPGRADE_LAB_UNIQUE_MON_LAB, TRUE);
    struct UniqueMon *entry = RogueGift_GetDynamicUniqueMon(0);
    *entry = (struct UniqueMon){
        .customMonId = OTID_FLAG_CUSTOM_MON | OTID_FLAG_DYNAMIC_CUSTOM_MON | MOVE_SURF,
        .species = Rogue_GetEggSpecies(species), .countDown = 60,
        .traits = { .ability = ABILITY_PUNK_ROCK, .rarity = UNIQUE_RARITY_RARE },
    };
    return entry;
}

TEST("Kleen honey nearby alert includes the visitor and counts only unlocked active grass families once")
{
    StartHoneyTree();
    struct UniqueMon *entry = TrackHoneyMon(SPECIES_EEVEE);
    gRogueRun.wildEncounters.species[0] = SPECIES_PIDGEY;
    gRogueRun.wildEncounters.species[1] = SPECIES_VAPOREON; // Hidden without a charm.
    EXPECT_EQ(Rogue_TestNotifyTrackedEncounters(SPECIES_NONE), 0);
    EXPECT_EQ(Rogue_TestNotifyTrackedEncounters(SPECIES_JOLTEON), 1);
    gRogueRun.wildEncounters.species[0] = SPECIES_VAPOREON;
    EXPECT_EQ(Rogue_TestNotifyTrackedEncounters(SPECIES_NONE), 1);
    EXPECT_EQ(Rogue_TestNotifyTrackedEncounters(SPECIES_JOLTEON), 1);
    entry->countDown = 0;
    EXPECT_EQ(Rogue_TestNotifyTrackedEncounters(SPECIES_JOLTEON), 0);
    entry->countDown = 60;
    RogueHub_SetUpgrade(HUB_UPGRADE_LAB_UNIQUE_MON_LAB, FALSE);
    EXPECT_EQ(Rogue_TestNotifyTrackedEncounters(SPECIES_JOLTEON), 0);
    EndHoneyTree();
}

// Kleen | Both Honey Tree scripts call seteventmon. Exercise the same
// creation path as a player touching the visible overworld Pokemon.
static void MeetHoneyMon(u16 species)
{
    gSpecialVar_0x8004 = VAR_0x800A;
    gSpecialVar_0x8005 = 1;
    gSpecialVar_0x8006 = ITEMS_COUNT;
    gSpecialVar_0x8007 = VAR_0x800B;
    gSpecialVar_0x800A = species;
    gSpecialVar_0x800B = TRUE;
    CreateEnemyEventMon();
}

TEST("Kleen honey tracked evolved visitor can be ordinary or Unique and only capture consumes the entry")
{
    StartHoneyTree();
    struct UniqueMon *entry = TrackHoneyMon(SPECIES_EEVEE);
    gRogueAdvPath.currentRoomParams.perType.honeyTree.species = SPECIES_JOLTEON;
    struct Pokemon *mon = &gEnemyParty[0];
    u32 id = entry->customMonId;
    bool8 ordinary = FALSE, unique = FALSE;
    for (u16 i = 0; i < 32; ++i)
    {
        SeedRng(i);
        MeetHoneyMon(SPECIES_JOLTEON);
        EXPECT_EQ((u16)mon->box.species, SPECIES_JOLTEON);
        EXPECT(IsMonShiny(mon));
        EXPECT_EQ((u16)entry->countDown, 60);
        if (RogueGift_GetCustomMonId(mon) == id)
        {
            unique = TRUE;
            EXPECT_EQ(GetMonAbility(mon), ABILITY_PUNK_ROCK);
            if (ordinary)
                break;
        }
        else
            ordinary = TRUE;
    }
    EXPECT(ordinary && unique);
    EXPECT_EQ(RogueGift_GetCustomMonId(mon), id);
    Rogue_ModifyCaughtMon(mon);
    EXPECT_EQ((u16)entry->countDown, 0);
    EXPECT_EQ(RogueGift_GetCustomMonId(mon), id);
    EXPECT_EQ(GetMonAbility(mon), ABILITY_PUNK_ROCK);
    EndHoneyTree();
}

TEST("Kleen honey fallback grass uses the tracked family and rejects expired or unrelated entries")
{
    StartHoneyTree();
    Rogue_TestRollHoneyTreeGrass();
    u16 species = Rogue_SelectRandomWildMon();
    EXPECT(species != SPECIES_NONE);
    struct UniqueMon *entry = TrackHoneyMon(species);
    struct Pokemon *mon = &gEnemyParty[0];
    CreateMon(mon, species, 30, 31, FALSE, 0, OT_ID_PLAYER_ID, 0);
    SeedRng(0); // First ordinary route roll succeeds.
    Rogue_ModifyWildMon(mon);
    EXPECT_EQ(RogueGift_GetCustomMonId(mon), entry->customMonId);
    CreateMon(mon, SPECIES_LUGIA, 30, 31, FALSE, 0, OT_ID_PLAYER_ID, 0);
    SeedRng(0);
    Rogue_ModifyWildMon(mon);
    EXPECT_EQ(RogueGift_GetCustomMonId(mon), CUSTOM_MON_NONE);
    entry->countDown = 0;
    CreateMon(mon, species, 30, 31, FALSE, 0, OT_ID_PLAYER_ID, 0);
    SeedRng(0);
    Rogue_ModifyWildMon(mon);
    EXPECT_EQ(RogueGift_GetCustomMonId(mon), CUSTOM_MON_NONE);
    EndHoneyTree();
}

TEST("Kleen honey visitor and grass keep the shiny Antique form while sharing the ordinary sprite")
{
    StartHoneyTree();
    struct ObjectEvent old = gObjectEvents[0];
    for (u8 i = 0; i <= 1; ++i)
    {
        u16 species;
        u8 slot;
        bool8 shiny;
        gObjectEvents[0] = (struct ObjectEvent){
            .active = TRUE, .localId = 1, .graphicsId = OBJ_EVENT_GFX_FOLLOW_MON_0 + i,
            .mapNum = gSaveBlockWorldPtr->location.mapNum, .mapGroup = gSaveBlockWorldPtr->location.mapGroup,
        };
        VarSet(VAR_LAST_TALKED, 1);
        FollowMon_SetGraphics(i, SPECIES_SINISTEA_ANTIQUE, TRUE);
        EXPECT_EQ(FollowMon_GetGraphics(i), SPECIES_SINISTEA + FOLLOWMON_SHINY_OFFSET);
        FollowMon_GetSpeciesFromLastInteracted(&species, &shiny, &slot);
        EXPECT_EQ(slot, i);
        EXPECT_EQ(species, SPECIES_SINISTEA_ANTIQUE);
        EXPECT(shiny);
        FollowMon_SetGraphics(i, SPECIES_NONE, FALSE);
    }
    gObjectEvents[0] = old;
    EndHoneyTree();
}
