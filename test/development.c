#include "global.h"
#include "development.h"
#include "rogue_baked.h"
#include "test/test.h"

TEST("Debug access follows the build and preserves legacy save preferences")  /* DEBUG_MENU_ACCESS */
{
    u32 original = gSaveBlockPlayerPtr->developmentTools;  /* DEBUG_MENU_ACCESS FOUR_SAVE_BLOCKS */
    // Kleen | Cover new saves and every combination of the two retired
    // pins and the old hide bit. Preserve unrelated bits in older saves.
    gSaveBlockPlayerPtr->developmentTools = 0;
    EXPECT_EQ(DebugMenuEnabled(), ROGUE_DEBUG_ACTIVE);
    EXPECT_EQ(gSaveBlockPlayerPtr->developmentTools, 0u);
    for (u32 bits = 0; bits < 8; ++bits)
    {
        gSaveBlockPlayerPtr->developmentTools = 0x80000000u | bits;
        EXPECT_EQ(DebugMenuEnabled(), ROGUE_DEBUG_ACTIVE);
        EXPECT_EQ(gSaveBlockPlayerPtr->developmentTools, 0x80000000u | bits);
    }
    gSaveBlockPlayerPtr->developmentTools = original;
}

#if DEV_MENU_ENABLED
#include "config/za_megas.h"
#include "pokemon.h"
#include "data.h"
#include "characters.h"
#include "string_util.h"
#include "constants/abilities.h"
#include "constants/moves.h"

#include "debug.h"

#if DEBUG_OVERWORLD_MENU
TEST("Debug native gift honors shiny choice, nature, hidden ability, IVs and move 255")  /* DEBUG_MENU_ACCESS */
{
    struct Pokemon mon;
    for (u8 shiny = 0; shiny <= 1; shiny++)
    {
        Debug_TestGift(&mon, shiny);
        EXPECT_EQ((u8)mon.box.isShiny, shiny);
        EXPECT_EQ((u8)mon.box.nature, 3);
        EXPECT_EQ((u8)mon.box.abilityNum, 2);
        EXPECT_EQ(GetMonAbility(&mon), ABILITY_CHLOROPHYLL);
        EXPECT_EQ(GetMonData(&mon, MON_DATA_HP_IV, NULL), 31);
        EXPECT_EQ(GetMonData(&mon, MON_DATA_SPDEF_IV, NULL), 21);
        EXPECT_EQ(mon.hp, mon.maxHP);
        EXPECT_EQ(GetMonData(&mon, MON_DATA_MOVE1, NULL), MOVE_SPIT_UP);
        EXPECT_EQ(GetMonData(&mon, MON_DATA_MOVE2, NULL), MOVE_SURF);
        EXPECT_EQ(GetMonData(&mon, MON_DATA_MOVE3, NULL), MOVE_PROTECT);
        EXPECT_EQ(GetMonData(&mon, MON_DATA_MOVE4, NULL), MOVE_ICE_BEAM);
    }
}

TEST("Debug native pickers respect reserved actions and unsigned variable limits")  /* DEBUG_MENU_ACCESS */
{
    EXPECT(Debug_TestNativeLimits());
}

TEST("Debug grid opens with the guide and moves in both axes")  /* DEBUG_MENU_ACCESS */
{
    EXPECT(Debug_GridValid());
    EXPECT_EQ(Debug_GridMove(0, DPAD_DOWN), 1);
    EXPECT_EQ(Debug_GridMove(1, DPAD_RIGHT), 2);
    EXPECT_EQ(Debug_GridMove(2, DPAD_LEFT), 1);
    EXPECT_EQ(Debug_GridMove(2, DPAD_DOWN), 4);
    EXPECT_EQ(Debug_GridMove(4, DPAD_UP), 2);
    EXPECT_EQ(Debug_GridMove(2, DPAD_UP), 0);
    EXPECT_EQ(Debug_GridMove(Debug_GridMove(0, DPAD_UP), DPAD_DOWN), 0);
}

TEST("Debug help text fits the field of view")  /* DEBUG_MENU_ACCESS */
{
    EXPECT(DevTestGuideFits());
}

TEST("Debug inspector requests survive an access check on a legacy save")  /* DEBUG_MENU_ACCESS */
{
    u32 original = gSaveBlockPlayerPtr->developmentTools;  /* DEBUG_MENU_ACCESS FOUR_SAVE_BLOCKS */
    gSaveBlockPlayerPtr->developmentTools = 1u << 2;
    DevTestToggleDebugRequest();
    EXPECT(DebugMenuEnabled());
    EXPECT(DebugConsumeBattleRequest());
    EXPECT(!DebugConsumeBattleRequest());
    gSaveBlockPlayerPtr->developmentTools = original;
}

TEST("Debug battle request is cancellable and consumed once")  /* DEBUG_MENU_ACCESS */
{
    EXPECT(!DebugConsumeBattleRequest());
    DevTestToggleDebugRequest();
    DevTestToggleDebugRequest();
    EXPECT(!DebugConsumeBattleRequest());
    DevTestToggleDebugRequest();
    EXPECT(DebugConsumeBattleRequest());
    EXPECT(!DebugConsumeBattleRequest());
}
#endif

// Set up a real party slot with known HP, nickname and move data. These tests
// call the same bounds checks, setters and commit path that the UI uses.
static void StartDraft(u8 page)
{
    struct Pokemon *mon = &gPlayerParty[0];
    memset(gPlayerParty, 0, sizeof(gPlayerParty));
    gPlayerPartyCount = 1;
    mon->box.species = SPECIES_CHARIZARD;
    mon->box.experience = 50 * 300;
    SetMonData(mon, MON_DATA_NICKNAME, GetSpeciesName(mon->box.species));
    SetMonMoveSlot(mon, MOVE_EMBER, 0);
    CalculateMonStats(mon);
    DevTestStart(page);
}

#if DEV_PARTY_EDITOR
TEST("Development editor isolates a draft until Apply and recalculates stats")  /* DEBUG_MENU_ACCESS PARTY_EDITING */
{
    StartDraft(PROFILE);
    DevTestSet(D_LEVEL, 100);
    DevTestSet(D_SHINY, TRUE);
    EXPECT_EQ(gPlayerParty[0].level, 50);
    EXPECT_EQ((u32)gPlayerParty[0].box.isShiny, FALSE);
    DevTestStart(PROFILE);
    EXPECT_EQ(DevTestGet(D_LEVEL), 50);
    gPlayerParty[0].rogueExtraData.hasPendingEvo = TRUE;
    DevTestStart(PROFILE);
    DevTestSet(D_LEVEL, 75);
    DevTestSet(D_SPECIES, SPECIES_RESHIRAM);
    EXPECT(DevTestApply());
    EXPECT_EQ(gPlayerParty[0].level, 75);
    EXPECT(!gPlayerParty[0].rogueExtraData.hasPendingEvo);
    EXPECT_EQ((u32)gPlayerParty[0].rogueExtraData.lastPopupLevel, 74);
    EXPECT_EQ((u32)gPlayerParty[0].box.species, SPECIES_RESHIRAM);
    EXPECT_EQ(gPlayerParty[0].hp, gPlayerParty[0].maxHP);
}

TEST("Development editor enforces per-stat and combined EV limits")  /* DEBUG_MENU_ACCESS PARTY_EDITING */
{
    StartDraft(EVS);
    DevTestSet(D_HP, 252);
    DevTestSet(D_ATK, 252);
    DevTestSet(D_SPEED, 7);
    EXPECT_EQ(DevTestGet(D_SPEED), 0);
    DevTestSet(D_SPEED, 6);
    EXPECT(DevTestApply());
    EXPECT_EQ(GetMonEVCount(gPlayerParty), 510);
    DevTestStart(TRAINING);
    DevTestSet(D_ZERO_EV, 1);
    DevTestSet(D_MAX_IV, 1);
    EXPECT(DevTestApply());
    EXPECT_EQ(GetMonEVCount(gPlayerParty), 0);
    for (u8 i = 0; i < 6; i++)
        EXPECT_EQ(GetMonData(gPlayerParty, MON_DATA_HP_IV + i, NULL), 31);
}

TEST("Development editor changes all six packed base bonuses independently")  /* DEBUG_MENU_ACCESS PARTY_EDITING */
{
    StartDraft(BASE);
    u16 oldHp = gPlayerParty[0].maxHP;
    for (u8 i = 0; i < 6; i++)
        DevTestSet(D_HP + i, i + 1);
    DevTestSet(D_HP, 8);
    EXPECT(DevTestApply());
    for (u8 i = 0; i < 6; i++)
        EXPECT_EQ(GetMonData(gPlayerParty, MON_DATA_CUSTOM_HP + i, NULL), i + 1);  /* UNIQUE_TYPES_AND_STATS */
    EXPECT_EQ(gPlayerParty[0].maxHP, oldHp + 10);
}

TEST("Development editor preserves main and custom innate through locking")  /* DEBUG_MENU_ACCESS PARTY_EDITING DUAL_ABILITY_LOGIC */
{
    StartDraft(ABILITIES);
    DevTestSet(D_ABILITY, ABILITY_TECHNICIAN);
    DevTestSet(D_INNATE, ABILITY_LIBERO);
    DevTestSet(D_INNATE, ABILITY_TRACE);
    DevTestSet(D_ACTIVE, 1);
    EXPECT(DevTestApply());
    EXPECT_EQ(GetMonAbility(gPlayerParty), ABILITY_TECHNICIAN);
    EXPECT_EQ((u32)gPlayerParty[0].box.traits.innate, ABILITY_LIBERO);
    DevTestSet(D_ACTIVE, 0);
    EXPECT(DevTestApply());
    EXPECT_EQ((u32)gPlayerParty[0].box.innateActive, 0);  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
    EXPECT_EQ((u32)gPlayerParty[0].box.traits.innate, ABILITY_LIBERO);
}

TEST("Development editor rejects gaps atomically and resets PP Ups on replacement")  /* DEBUG_MENU_ACCESS PARTY_EDITING */
{
    StartDraft(MOVES);
    DevTestSet(D_PP1, 3);
    DevTestSet(D_MOVE1, MOVE_THUNDERBOLT);
    DevTestSet(D_MOVE3, MOVE_FLY);
    EXPECT(!DevTestApply());
    EXPECT_EQ((u32)gPlayerParty[0].box.move1, MOVE_EMBER);
    DevTestSet(D_MOVE2, MOVE_CUT);
    EXPECT(DevTestApply());
    EXPECT_EQ((u32)gPlayerParty[0].box.move1, MOVE_THUNDERBOLT);
    EXPECT_EQ((u32)gPlayerParty[0].box.move3, MOVE_FLY);
    EXPECT_EQ((u32)gPlayerParty[0].box.ppBonuses, 0);
    EXPECT(gPlayerParty[0].box.ppmove1 > 0);
}

TEST("Development editor filters temporary forms, absent records and disabled stones")  /* DEBUG_MENU_ACCESS PREVIEW_ONLY_MEGAS PARTY_EDITING */
{
    StartDraft(PROFILE);
    EXPECT(!DevTestAllowed(D_SPECIES, SPECIES_EGG));
    EXPECT(!DevTestAllowed(D_SPECIES, SPECIES_CHARIZARD_MEGA_X));
    EXPECT(!DevTestAllowed(D_SPECIES, NUM_SPECIES));
    EXPECT(!DevTestAllowed(D_MOVE1, MOVE_NONE));
    EXPECT(!DevTestAllowed(D_ITEM, ITEMS_COUNT));
    EXPECT_EQ(DevTestAllowed(D_ITEM, ITEM_HEATRANITE), KLEEN_PREVIEW_MEGAS);
    EXPECT(DevTestAllowed(D_ITEM, ITEM_LEFTOVERS));
}
#endif

#if DEV_ANIMATION_LAB
TEST("Development lab combines initial, family, type and status filters")  /* DEBUG_MENU_ACCESS ANIMATION_LAB_CONTROLS */
{
    StartDraft(SCENE);
    // Filter indices reserve zero for Any, including for Normal and Physical.
    EXPECT(DevTestMatch(D_ANIM, MOVE_PROTECT, 16, 1, TYPE_NORMAL + 1, SPLIT_STATUS + 1));
    EXPECT(!DevTestMatch(D_ANIM, MOVE_PROTECT, 16, 1, TYPE_FIRE + 1, SPLIT_STATUS + 1));
    EXPECT(DevTestMatch(D_ANIM, MOVE_STOKED_SPARKSURFER, 19, 2, TYPE_ELECTRIC + 1, 0));
    EXPECT(DevTestMatch(D_ANIM, MOVE_MAX_AIRSTREAM, 13, 3, TYPE_FLYING + 1, SPLIT_SPECIAL + 1));
    EXPECT(!DevTestMatch(D_ANIM, MOVE_MAX_AIRSTREAM, 13, 4, TYPE_FLYING + 1, 0));
    EXPECT(DevTestMatch(D_ANIM, MOVE_G_MAX_WILDFIRE, 7, 4, TYPE_FIRE + 1, 0));
    EXPECT(!DevTestMatch(D_MOVE1, MOVE_G_MAX_WILDFIRE, 7, 4, TYPE_FIRE + 1, 0));
    EXPECT(DevTestMatch(D_USER1, SPECIES_RESHIRAM, 18, 0, 0, 0));
    EXPECT(!DevTestMatch(D_USER1, SPECIES_RESHIRAM, 19, 0, 0, 0));
}

TEST("Development lab lists every Z, Max and G-Max animation using its own name table")  /* DEBUG_MENU_ACCESS ANIMATION_LAB_CONTROLS POWERED_MOVE_RULES */
{
    StartDraft(SCENE);
    for (u16 move = FIRST_Z_MOVE; move <= LAST_MAX_MOVE; ++move)
    {
        const u8 *expected = move < FIRST_MAX_MOVE ? gZMoveNames[move - FIRST_Z_MOVE] : gMaxMoveNames[move - FIRST_MAX_MOVE];
        EXPECT(expected && expected[0] && expected[0] != EOS);
        EXPECT(DevTestAllowed(D_ANIM, move));
        EXPECT(!DevTestAllowed(D_MOVE1, move));
        EXPECT_EQ(StringCompare(DevMoveName(move), expected), 0);
    }
}

TEST("Development lab maps both Charizard stones and skips disabled transformations")  /* DEBUG_MENU_ACCESS ANIMATION_LAB_CONTROLS */
{
    EXPECT_EQ(DevMegaTarget(SPECIES_CHARIZARD, 0), SPECIES_CHARIZARD_MEGA_X);
    EXPECT_EQ(DevMegaTarget(SPECIES_CHARIZARD, 1), SPECIES_CHARIZARD_MEGA_Y);
    EXPECT_EQ(DevMegaTarget(SPECIES_CHARIZARD_MEGA_X, 0), SPECIES_NONE);
    EXPECT_EQ(DevMegaTarget(SPECIES_HEATRAN, 0), KLEEN_PREVIEW_MEGAS ? SPECIES_HEATRAN_MEGA : SPECIES_NONE);
    EXPECT(!DevLabActive());
    EXPECT_EQ(DevTargetKind(), 0);
}

TEST("Development lab switching to singles clears doubles-only targets and positions")  /* DEBUG_MENU_ACCESS ANIMATION_LAB_CONTROLS */
{
    StartDraft(SCENE);
    DevTestSet(D_MODE, 1);
    DevTestSet(D_FROM, 3);
    DevTestSet(D_TO, 6);
    EXPECT_EQ(DevTestGet(D_TO), 6);
    DevTestSet(D_MODE, 0);
    EXPECT_EQ(DevTestGet(D_FROM), 1);
    EXPECT_EQ(DevTestGet(D_TO), 0);
    EXPECT(!DevTestAllowed(D_FROM, 2));
    EXPECT(!DevTestAllowed(D_TO, 3));
}
#endif
#endif

#if TESTING && DEBUG_BATTLE_MENU
#include "battle.h"
#include "debug.h"
#include "constants/items.h"
#include "constants/moves.h"

TEST("Debug inspector keeps temporary Transform and Mimic moves out of the party")  /* DEBUG_MENU_ACCESS BATTLE_INSPECTOR */
{
    struct BattlePokemon before = gBattleMons[0];
    u8 mimic = gDisableStructs[0].mimickedMoves;
    struct Pokemon mon = {0};
    CreateMon(&mon, SPECIES_DITTO, 32, 10, TRUE, 123, OT_ID_PLAYER_ID, 0);
    SetMonMoveSlot(&mon, MOVE_TRANSFORM, 0);
    struct Pokemon original = mon;
    gBattleMons[0].status2 = STATUS2_TRANSFORMED;
    gBattleMons[0].moves[0] = MOVE_SURF;
    gBattleMons[0].item = ITEM_LEFTOVERS;
    Debug_TestInspectorField(&mon, 0, 0);
    EXPECT_EQ(memcmp(&mon, &original, sizeof(mon)), 0);
    Debug_TestInspectorField(&mon, 1, 0);
    Debug_TestInspectorField(&mon, 2, 0);
    EXPECT_EQ(memcmp(&mon, &original, sizeof(mon)), 0);
    gBattleMons[0].status2 = 0;
    gDisableStructs[0].mimickedMoves = 1;
    Debug_TestInspectorField(&mon, 1, 0);
    EXPECT_EQ(memcmp(&mon, &original, sizeof(mon)), 0);
    Debug_TestInspectorField(&mon, 3, 0);
    EXPECT_EQ((u16)mon.box.heldItem, ITEM_LEFTOVERS);
    EXPECT_EQ((u16)mon.box.move1, MOVE_TRANSFORM);
    gDisableStructs[0].mimickedMoves = 0;
    gBattleMons[0].ppBonuses = 0;
    Debug_TestInspectorField(&mon, 1, 0);
    EXPECT_EQ((u16)mon.box.move1, MOVE_SURF);
    EXPECT_EQ(mon.box.ppmove1, CalculatePPWithBonus(MOVE_SURF, 0, 0));
    gBattleMons[0].pp[0] = 2;
    Debug_TestInspectorField(&mon, 2, 0);
    EXPECT_EQ(mon.box.ppmove1, 2);
    gBattleMons[0] = before;
    gDisableStructs[0].mimickedMoves = mimic;
}

TEST("Debug inspector status rows target the intended bits without overlapping Transform or Perish Song")  /* DEBUG_MENU_ACCESS BATTLE_INSPECTOR */
{
    EXPECT_EQ(Debug_TestStatusMask(FALSE, 7), STATUS2_RECHARGE);
    EXPECT_EQ(Debug_TestStatusMask(FALSE, 8), STATUS2_RAGE);
    EXPECT_EQ(Debug_TestStatusMask(FALSE, 9), STATUS2_SUBSTITUTE);
    EXPECT_EQ(Debug_TestStatusMask(FALSE, 16), (u32)STATUS2_TORMENT);
    EXPECT_EQ(Debug_TestStatusMask(TRUE, 0), STATUS3_ALWAYS_HITS);
    EXPECT_EQ(Debug_TestStatusMask(TRUE, 0) & STATUS3_PERISH_SONG, 0);
}
#endif

#if DEV_MENU_ENABLED && DEV_PARTY_EDITOR
#include "rogue_save.h"
#include "rogue_controller.h"
#include "load_save.h"
#include "event_data.h"
#include "battle.h"
#include "rogue_gifts.h"
#include "rogue_hub.h"

static struct UniqueMon *SetupTrackedFamily(void)
{
    SaveBlockRogue_ClearData();
    RogueHub_SetUpgrade(HUB_UPGRADE_LAB_UNIQUE_MON_LAB, TRUE);
    struct UniqueMon *m = RogueGift_GetDynamicUniqueMon(0);  /* DYNAMIC_MON_POOLS UNIQUE_IDENTITY */
    *m = (struct UniqueMon){
        .customMonId = OTID_FLAG_CUSTOM_MON | OTID_FLAG_DYNAMIC_CUSTOM_MON | MOVE_SURF,
        .species = SPECIES_LARVITAR, .countDown = 60,
    };
    return m;
}

TEST("Development Unique Editor applies moves, types, ability, innate and boosts to the encounter")  /* DEBUG_MENU_ACCESS DUAL_ABILITY_LOGIC UNIQUE_EDITING */
{
    struct UniqueMon *m = SetupTrackedFamily();
    EXPECT(DevTestUniqueStart());
    EXPECT(!DevTestAllowed(D_SPECIES, SPECIES_TYRANITAR));
    EXPECT(!DevTestAllowed(D_TIMER, 0));
    EXPECT(DevTestAllowed(D_TIMER, 16383));
    EXPECT(!DevTestAllowed(D_TIMER, 16384));
    DevTestSet(D_RARITY, UNIQUE_RARITY_EPIC);
    DevTestSet(D_ABILITY, ABILITY_GUTS);
    DevTestSet(D_INNATE, ABILITY_TERA_SHELL);
    DevTestSet(D_MOVE1, MOVE_POLTERGEIST);
    DevTestSet(D_MOVE2, MOVE_RAGE_FIST);
    DevTestSet(D_MOVE3, MOVE_METRONOME);
    DevTestSet(D_SOURCE1, 1);
    DevTestSet(D_SOURCE2, 1);
    DevTestSet(D_DEF, 1);
    DevTestSet(D_SPA, 1);
    DevTestSet(D_SPD, 1);
    EXPECT_EQ(DevTestGet(D_SPD), 0);
    EXPECT_EQ(RogueGift_GetCustomMonMove(m->customMonId, 0), MOVE_SURF);
    EXPECT(DevTestApply());
    EXPECT_EQ((u32)m->traits.rarity, UNIQUE_RARITY_EPIC);
    EXPECT_EQ((u32)m->traits.ability, ABILITY_GUTS);
    EXPECT_EQ((u32)m->traits.types, 1);
    EXPECT_EQ(RogueGift_GetCustomMonMove(m->customMonId, 2), MOVE_METRONOME);
    struct Pokemon *mon = &gEnemyParty[0];
    RogueGift_CreateWithTraits(m->customMonId, m->traits, mon, m->species, 25, 31);
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE1, NULL), TYPE_GHOST);
    EXPECT_EQ(GetMonData(mon, MON_DATA_TYPE2, NULL), TYPE_GROUND);
    EXPECT_EQ(GetMonData(mon, MON_DATA_INNATE_ID, NULL), ABILITY_TERA_SHELL);  /* INNATE_ASSIGNMENTS DUAL_ABILITY_LOGIC */
    EXPECT_EQ(GetMonData(mon, MON_DATA_CUSTOM_DEF, NULL), 3);  /* UNIQUE_TYPES_AND_STATS */
    EXPECT_EQ(GetMonData(mon, MON_DATA_CUSTOM_SPATK, NULL), 3);  /* UNIQUE_TYPES_AND_STATS */
}

TEST("Kleen Development Unique Editor permits swaps and drops only a final collision")
{
    struct UniqueMon *m = SetupTrackedFamily();
    EXPECT(DevTestUniqueStart());
    DevTestSet(D_MOVE1, MOVE_EARTHQUAKE);
    DevTestSet(D_MOVE2, MOVE_ROCK_SLIDE);
    DevTestSet(D_SOURCE1, 1);
    DevTestSet(D_SOURCE2, 1);
    EXPECT(DevTestApply());
    EXPECT_EQ((u32)m->traits.types, 3);
    DevTestSet(D_SOURCE1, 0);
    EXPECT(DevTestApply());
    EXPECT_EQ((u32)m->traits.types, 0);

    // A timer-only edit on a legacy entry preserves the original tracker roll.
    m->traits.types = 1;
    EXPECT(DevTestUniqueStart());
    DevTestSet(D_TIMER, 90);
    EXPECT(DevTestApply());
    EXPECT_EQ((u32)m->countDown, 90);
    EXPECT_EQ((u32)m->traits.types, 1);
    EXPECT_EQ(RogueGift_ResolveTypeFlags(m->species, m->customMonId, m->traits.types), 0);
}

TEST("Development Unique Editor skips expired slots and validates all edits before writing")  /* DEBUG_MENU_ACCESS UNIQUE_EDITING */
{
    struct UniqueMon *first = SetupTrackedFamily();
    struct UniqueMon *third = RogueGift_GetDynamicUniqueMon(2);  /* DYNAMIC_MON_POOLS UNIQUE_IDENTITY */
    first->countDown = 0;
    EXPECT(!DevTestUniqueStart());
    first->countDown = 60;
    *third = *first;
    third->species = SPECIES_BOUFFALANT;
    EXPECT(DevTestUniqueStart());
    DevTestSet(D_TIMER, 90);
    EXPECT(DevTestUniqueNext());
    EXPECT_EQ(DevTestGet(D_SPECIES), SPECIES_BOUFFALANT);
    DevTestSet(D_SPECIES, SPECIES_LARVITAR);
    EXPECT(!DevTestApply());
    EXPECT_EQ((u32)first->countDown, 60);
    EXPECT_EQ((u32)third->species, SPECIES_BOUFFALANT);
    EXPECT_EQ(DevTestGet(D_TIMER), 60); // Focus returns to the offending third slot.
    DevTestSet(D_SPECIES, SPECIES_BULBASAUR);
    DevTestSet(D_MOVE3, MOVE_SURF);
    EXPECT(!DevTestApply());
    DevTestSet(D_MOVE2, MOVE_TACKLE);
    EXPECT(!DevTestApply());
    DevTestSet(D_MOVE3, MOVE_THUNDERBOLT);
    EXPECT(DevTestApply());
    EXPECT_EQ((u32)first->countDown, 90);
    EXPECT_EQ((u32)third->species, SPECIES_BULBASAUR);
}

TEST("Development Unique Editor preserves fixed gifts until explicitly converted")  /* DEBUG_MENU_ACCESS UNIQUE_EDITING */
{
    struct UniqueMon *gift = SetupTrackedFamily();
    gift->customMonId = CUSTOM_MON_EXOTIC_FARFETCHD;
    gift->species = SPECIES_FARFETCHD;
    EXPECT(DevTestUniqueStart());
    DevTestSet(D_TIMER, 111);
    EXPECT(DevTestApply());
    EXPECT_EQ(gift->customMonId, CUSTOM_MON_EXOTIC_FARFETCHD);
    EXPECT_EQ((u32)gift->countDown, 111);
    DevTestSet(D_CONVERT, 1);
    EXPECT_EQ(gift->customMonId, CUSTOM_MON_EXOTIC_FARFETCHD);
    // Kleen | The fixed gift now pairs Super Luck with Sharpness.
    // Recreate the old collision deliberately. A rejected edit must
    // preserve the original gift until a valid conversion is confirmed.
    EXPECT_EQ(DevTestGet(D_ABILITY), ABILITY_SUPER_LUCK);
    DevTestSet(D_ABILITY, ABILITY_SHARPNESS);
    EXPECT_EQ(DevTestGet(D_ABILITY), ABILITY_SHARPNESS);
    EXPECT(!DevTestApply());
    EXPECT_EQ(gift->customMonId, CUSTOM_MON_EXOTIC_FARFETCHD);
    DevTestSet(D_INNATE, ABILITY_TERA_SHELL);
    EXPECT(DevTestApply());
    EXPECT(gift->customMonId & OTID_FLAG_DYNAMIC_CUSTOM_MON);
    EXPECT_EQ((u32)gift->traits.rarity, UNIQUE_RARITY_EPIC);
    EXPECT_EQ(RogueGift_GetCustomMonMove(gift->customMonId, 0),
              RogueGift_GetCustomMonMove(CUSTOM_MON_EXOTIC_FARFETCHD, 0));
}

TEST("Development species scroll ramps up in stages and starts with one step")  /* DEBUG_MENU_ACCESS EDITOR_FILTERS */
{
    EXPECT_EQ(DevTestScrollStep(0), 1);
    EXPECT_EQ(DevTestScrollStep(29), 1);
    EXPECT_EQ(DevTestScrollStep(30), 2);
    EXPECT_EQ(DevTestScrollStep(55), 5);
    EXPECT_EQ(DevTestScrollStep(85), 10);
    EXPECT_EQ(DevTestScrollStep(120), 20);
    EXPECT_EQ(DevTestScrollStep(600), 20);
}


TEST("Run customization follows an edited hub partner through daycare and release without duplication")  /* DAYCARE_EXCHANGE DEBUG_MENU_ACCESS HUB_PARTNER_RETURN */
{
    ClearSaveBlockWorld();
    ClearSaveBlockPlayer();
    SaveBlockRogue_ClearData();
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    StartDraft(BASE);
    struct Pokemon *m = &gPlayerParty[0];
    m->box.personality = 417;
    m->box.hpIV = 31;
    m->box.heldItem = ITEM_LEFTOVERS;
    SaveBlockRogue_SaveHubStates();
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    m->rogueExtraData.isSafariIllegal = TRUE;
    m->box.heldItem = ITEM_NONE;
    m->box.experience = 10 * 300;
    CalculateMonStats(m);
    DevTestStart(BASE);
    DevTestSet(D_HP, 7);
    DevTestSet(D_SPEED, 5);
    EXPECT(DevTestApply());
    DevTestStart(ABILITIES);
    DevTestSet(D_INNATE, ABILITY_LIBERO);
    DevTestSet(D_ACTIVE, 1);
    DevTestSet(D_TYPE1, TYPE_WATER + 1);
    DevTestSet(D_TYPE2, TYPE_DRAGON + 1);
    EXPECT(DevTestApply());
    DevTestStart(MOVES);
    DevTestSet(D_MOVE1, MOVE_SURF);
    DevTestSet(D_MOVE2, MOVE_SWIRLING_BLADE);  /* SWIRLING_BLADE_MOVE */
    DevTestSet(D_PP1, 2);
    EXPECT(DevTestApply());
    DevTestStart(PROFILE);
    DevTestSet(D_SHINY, TRUE);
    EXPECT(DevTestApply());
    // An invalid draft must not change the snapshot.
    DevTestStart(MOVES);
    DevTestSet(D_MOVE4, MOVE_THUNDERBOLT);
    EXPECT(!DevTestApply());
    Rogue_SwapMonInDaycare(m, 2);
    SaveBlockRogue_FormatForWriting();
    EXPECT(SaveBlockRogue_FormatForReading());
    Rogue_SwapMonInDaycare(m, 2);
    EXPECT_EQ(m->box.personality, 417);
    EXPECT(m->rogueExtraData.isSafariIllegal);
    RemoveMonAtSlot(0, TRUE, TRUE);
    EXPECT_EQ(gPlayerPartyCount, 0);
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    SaveBlockRogue_LoadHubStates();
    EXPECT_EQ(gPlayerPartyCount, 1);
    EXPECT_EQ(m->level, 50);
    EXPECT_EQ((u32)m->box.heldItem, ITEM_LEFTOVERS);
    EXPECT_EQ((u32)m->box.customHp, 7);  /* UNIQUE_TYPES_AND_STATS */
    EXPECT_EQ((u32)m->box.customSpeed, 5);  /* UNIQUE_TYPES_AND_STATS */
    EXPECT_EQ((u32)m->box.traits.innate, ABILITY_LIBERO);
    EXPECT(m->box.innateActive && m->box.traits.customInnate);  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
    EXPECT_EQ(GetMonData(m, MON_DATA_TYPE1, NULL), TYPE_WATER);
    EXPECT_EQ(GetMonData(m, MON_DATA_TYPE2, NULL), TYPE_DRAGON);
    EXPECT(m->box.isShiny);
    EXPECT_EQ((u32)m->box.move1, MOVE_EMBER);
    EXPECT_EQ((u32)m->box.move2, MOVE_NONE);
    EXPECT_EQ((u32)m->box.move3, MOVE_NONE);
    EXPECT_EQ((u32)m->box.move4, MOVE_NONE);
    EXPECT_EQ(m->box.ppBonuses, 0);
    for (u8 i = 0; i < ROGUE_SAFARI_TOTAL_MONS; ++i)  /* SAFARI_RETENTION */
        EXPECT_EQ((u32)gRogueProgressPtr->safariMons[i].species, SPECIES_NONE);
    ClearSaveBlockWorld();
    SaveBlockRogue_ClearData();
    memset(&gRogueRun, 0, sizeof(gRogueRun));
}
#endif

#if DEBUG_POKEMON_MENU
#include "pokemon_animation.h"
#include "task.h"

TEST("Replacing a preview cancels only the intro tasks bound to that sprite")  /* DEBUG_MENU_ACCESS SPRITE_VIEWER_CONTROLS */
{
    struct Sprite first = {0}, second = {0};
    u8 original = GetTaskCount();

    EXPECT_LE(original + 3, NUM_TASKS);
    LaunchAnimationTaskForFrontSprite(&first, ANIM_H_VIBRATE);
    LaunchAnimationTaskForFrontSprite(&second, ANIM_V_SLIDE);
    LaunchAnimationTaskForFrontSprite(&first, ANIM_H_SLIDE);
    EXPECT_EQ(GetTaskCount(), original + 3);
    CancelDebugMonAnimation(&first);
    EXPECT_EQ(GetTaskCount(), original + 1);
    CancelDebugMonAnimation(&first);
    EXPECT_EQ(GetTaskCount(), original + 1);
    CancelDebugMonAnimation(&second);
    EXPECT_EQ(GetTaskCount(), original);
}
#endif

TEST("Run history uses the full capacity and keeps the newest entries first")  /* DEBUG_MENU_ACCESS */
{
    u16 history[5] = {99, 1, 2, 3, 88};
    HistoryBufferPush(&history[1], 3, 4);
    EXPECT_EQ(history[0], 99);
    EXPECT_EQ(history[1], 4);
    EXPECT_EQ(history[2], 1);
    EXPECT_EQ(history[3], 2);
    EXPECT_EQ(history[4], 88);
    HistoryBufferPush(&history[1], 0, 5);
    EXPECT_EQ(history[1], 4);
    HistoryBufferPush(&history[1], 1, 6);
    EXPECT_EQ(history[1], 6);
    EXPECT_EQ(history[2], 1);
}
