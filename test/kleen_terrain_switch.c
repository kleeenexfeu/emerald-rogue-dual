#include "global.h"
#include "test/battle.h"
#include "battle_ai_util.h"
#include "battle_controllers.h"
#include "battle_main.h"
#include "battle_util.h"

extern u32 TestAIGrassySwitch(u32 battler, const struct BattlePokemon *mon, s32 damage, u32 hazards);
extern bool32 TestAIActionPreventsYawn(u32 user, u32 target);

// Keep the incoming Pokémon separate from all four active slots so
// accidental writes to the field or a partner reservation are visible.
static void InitTerrainForecast(void)
{
    u32 i;
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE | BATTLE_TYPE_TRAINER;
    gBattlersCount = 4;
    AllocateBattleResources();
    // Direct TEST fixtures can follow a scripted weather or hazard case
    // on the same worker. Start this forecast on a genuinely empty field.
    gBattleWeather = B_WEATHER_NONE;
    gAbsentBattlerFlags = 0;
    gFieldStatuses = 0;
    memset(&gFieldTimers, 0, sizeof(gFieldTimers));
    memset(&gWishFutureKnock, 0, sizeof(gWishFutureKnock));
    memset(gStatuses3, 0, sizeof(gStatuses3));
    memset(gSideStatuses, 0, sizeof(gSideStatuses));
    memset(gSideTimers, 0, sizeof(gSideTimers));
    for (i = 0; i < gBattlersCount; ++i)
    {
        gBattlerPositions[i] = i;
        gBattlerPartyIndexes[i] = i / 2;
        gBattleStruct->monToSwitchIntoId[i] = PARTY_SIZE;
        gBattleStruct->aiMoveOrAction[i] = 0;
        gBattleMons[i] = (struct BattlePokemon){
            .species = SPECIES_EEVEE, .level = 50, .hp = 100, .maxHP = 160,
            .moves = {MOVE_ELECTRIC_TERRAIN, MOVE_SPLASH}, .pp = {10, 10},
            .type1 = TYPE_NORMAL, .type2 = TYPE_NORMAL, .type3 = TYPE_MYSTERY,
        };
    }
}

TEST("Kleen switch AI counts only grounded Grassy Terrain turns and never revives a fainted reserve")
{
    InitTerrainForecast();
    struct BattlePokemon mon = gBattleMons[1];
    EXPECT_EQ(TestAIGrassySwitch(1, &mon, 10, 0), 10);
    gFieldStatuses = STATUS_FIELD_GRASSY_TERRAIN;
    gFieldTimers.terrainTimer = 1;
    // At 160 max HP one tick cancels exactly one 10 HP hit. This
    // temporary stalemate must not count as infinite recovery.
    EXPECT_EQ(TestAIGrassySwitch(1, &mon, 10, 0), 11);
    mon.ability = ABILITY_GRASSY_SURGE;
    EXPECT_EQ(TestAIGrassySwitch(1, &mon, 10, 0), 11);
    mon.item = ITEM_AIR_BALLOON;
    EXPECT_EQ(TestAIGrassySwitch(1, &mon, 10, 0), 10);
    gFieldStatuses |= STATUS_FIELD_GRAVITY | STATUS_FIELD_TERRAIN_PERMANENT;
    EXPECT_EQ(TestAIGrassySwitch(1, &mon, 10, 0), 101);
    EXPECT_EQ(TestAIGrassySwitch(1, &mon, 10, 100), 0);
    EXPECT_EQ(TestAIGrassySwitch(1, &mon, 100, 0), 1);
    mon.ability = ABILITY_MISTY_SURGE;
    EXPECT_EQ(TestAIGrassySwitch(1, &mon, 10, 0), 10);
    EXPECT_EQ(mon.hp, 100);
    EXPECT_EQ(gFieldTimers.terrainTimer, 1);
    EXPECT_EQ(gFieldStatuses, STATUS_FIELD_GRASSY_TERRAIN | STATUS_FIELD_GRAVITY | STATUS_FIELD_TERRAIN_PERMANENT);
    FreeBattleResources();
}

TEST("Kleen switch AI predicts Terrain Extender, Gas and conflicting terrain setters without changing the field")
{
    InitTerrainForecast();
    struct BattlePokemon mon = gBattleMons[1];
    mon.ability = ABILITY_GRASSY_SURGE;
    EXPECT_EQ(TestAIGrassySwitch(1, &mon, 10, 0), 15);
    mon.item = ITEM_TERRAIN_EXTENDER;
    EXPECT_EQ(TestAIGrassySwitch(1, &mon, 10, 0), 18);
    AI_DATA->abilities[1] = ABILITY_NEUTRALIZING_GAS; // the outgoing slot
    EXPECT_EQ(TestAIGrassySwitch(1, &mon, 10, 0), 18);
    AI_DATA->abilities[3] = ABILITY_NEUTRALIZING_GAS;
    EXPECT_EQ(TestAIGrassySwitch(1, &mon, 10, 0), 10);
    EXPECT_EQ(GetEntryTerrain(ABILITY_GRASSY_SURGE, ABILITY_HADRON_ENGINE), STATUS_FIELD_ELECTRIC_TERRAIN);
    EXPECT_EQ(GetEntryTerrain(ABILITY_MISTY_SURGE, ABILITY_GRASSY_SURGE), STATUS_FIELD_GRASSY_TERRAIN);
    EXPECT_EQ(GetEntryTerrain(ABILITY_TERAVOLT, ABILITY_TRINITY_CORE), 0);
    EXPECT_EQ(gFieldStatuses, 0);
    EXPECT_EQ(gFieldTimers.terrainTimer, 0);
    EXPECT_EQ(mon.item, ITEM_TERRAIN_EXTENDER);
    FreeBattleResources();
}

TEST("Kleen switch AI only trusts its own usable actions and actual partner reservation against Yawn")
{
    InitTerrainForecast();
    EXPECT(!TestAIActionPreventsYawn(0, 2)); // human controller
    EXPECT(TestAIActionPreventsYawn(3, 1));
    AI_DATA->moveLimitations[3] = 1;
    EXPECT(!TestAIActionPreventsYawn(3, 1));
    AI_DATA->moveLimitations[3] = 0;
    AI_DATA->shouldDynamax[3] = TRUE;
    EXPECT(!TestAIActionPreventsYawn(3, 1)); // Max Guard
    AI_DATA->shouldDynamax[3] = FALSE;
    AI_DATA->partnerMove = MOVE_ELECTRIC_TERRAIN;
    gBattleStruct->aiMoveOrAction[3] = 1;
    EXPECT(!TestAIActionPreventsYawn(3, 1)); // Splash, not the cached move
    gBattleStruct->aiMoveOrAction[3] = 0;
    gEnemyParty[2] = (struct Pokemon){.box.species = SPECIES_EEVEE, .hp = 100, .maxHP = 100};
    gBattleStruct->monToSwitchIntoId[3] = 2;
    EXPECT(!TestAIActionPreventsYawn(3, 1));
    gEnemyParty[2].box.species = SPECIES_TAPU_KOKO;
    EXPECT(TestAIActionPreventsYawn(3, 1));
    gBattleMons[1].type2 = TYPE_FLYING;
    EXPECT(!TestAIActionPreventsYawn(3, 1));
    EXPECT_EQ(gBattleStruct->monToSwitchIntoId[3], 2);
    EXPECT_EQ(gFieldStatuses, 0);
    FreeBattleResources();
}
