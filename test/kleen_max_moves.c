#include "global.h"
#include "test/battle.h"
#include "battle_controllers.h"

// Kleen | Reproduce the second-turn Charizard menu after another move left
// an explicit Normal override. Previewing a slot must not prepare an attack.
TEST("(DYNAMAX) Kleen Max menu resolves each Charizard slot independently")
{
    static const u16 moves[] = {MOVE_WYRMFIRE, MOVE_HEAT_WAVE, MOVE_SOLAR_BEAM, MOVE_AIR_SLASH};
    static const u16 expected[] = {MOVE_G_MAX_WILDFIRE, MOVE_G_MAX_WILDFIRE, MOVE_MAX_OVERGROWTH, MOVE_MAX_AIRSTREAM};
    u32 i;

    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    gBattlersCount = 4;
    AllocateBattleResources();
    for (i = 0; i < gBattlersCount; i++)
        gBattlerPositions[i] = i;
    gBattleMons[0] = (struct BattlePokemon){.species = SPECIES_CHARIZARD_GIGANTAMAX, .hp = 100, .ability = ABILITY_BLAZE};
    gBattleStruct->dynamax.dynamaxed[0] = TRUE;
    gBattleStruct->dynamicMoveType = F_DYNAMIC_TYPE_SET | TYPE_NORMAL;
    gBattleStruct->dynamax.splits[0] = SPLIT_PHYSICAL;
    gPotentialItemEffectBattler = 3;
    gSpecialStatuses[0].gemBoost = TRUE;
    gBattleStruct->ateBoost[0] = TRUE;
    for (i = 0; i < MAX_MON_MOVES; i++)
        EXPECT_EQ(GetMaxMoveForSelection(0, moves[i]), expected[i]);
    EXPECT_EQ(GetMaxMoveForSelection(0, MOVE_PROTECT), MOVE_MAX_GUARD);
    EXPECT_EQ(GetMaxMoveForSelection(0, MOVE_NONE), MOVE_NONE);
    EXPECT_EQ(GetMaxMoveForSelection(0, MOVE_STRUGGLE), MOVE_STRUGGLE);
    gBattleMons[0].ability = ABILITY_AERILATE;
    EXPECT_EQ(GetMaxMoveForSelection(0, MOVE_TACKLE), MOVE_MAX_AIRSTREAM);
    EXPECT_EQ(gBattleStruct->dynamicMoveType, F_DYNAMIC_TYPE_SET | TYPE_NORMAL);
    EXPECT_EQ(gBattleStruct->dynamax.splits[0], SPLIT_PHYSICAL);
    EXPECT_EQ(gPotentialItemEffectBattler, 3);
    EXPECT(gSpecialStatuses[0].gemBoost);
    EXPECT(gBattleStruct->ateBoost[0]);
    FreeBattleResources();
}

TEST("(DYNAMAX) Kleen Max selection ignores only the converted move's repeat ban")
{
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    gBattlersCount = 4;
    AllocateBattleResources();
    gBattlerAttacker = 0;
    gBattleMons[2] = (struct BattlePokemon){.species = SPECIES_KARTANA, .hp = 100,
                                         .moves = {MOVE_TACKLE, MOVE_GIGATON_HAMMER}, .pp = {5, 4}};
    gLastResultingMoves[2] = MOVE_GIGATON_HAMMER;
    gBattleResources->bufferB[2][2] = 1;
    gBattleStruct->dynamax.dynamaxed[0] = TRUE;
    EXPECT(TrySetCantSelectMoveBattleScript(2));
    EXPECT_EQ(CheckMoveLimitations(2, 0, MOVE_LIMITATION_CANT_USE_TWICE), 2);
    gBattleStruct->dynamax.dynamaxed[0] = FALSE;
    gBattleResources->bufferB[2][2] = 1 | RET_DYNAMAX;
    EXPECT_EQ(TrySetCantSelectMoveBattleScript(2), 0);
    gBattleResources->bufferB[2][2] = 1;
    EXPECT(TrySetCantSelectMoveBattleScript(2));
    gBattleStruct->dynamax.dynamaxed[2] = TRUE;
    EXPECT_EQ(TrySetCantSelectMoveBattleScript(2), 0);
    EXPECT_EQ(CheckMoveLimitations(2, 0, MOVE_LIMITATION_CANT_USE_TWICE), 0);
    gBattleMons[2].pp[1] = 0;
    EXPECT(TrySetCantSelectMoveBattleScript(2));
    EXPECT_EQ(CheckMoveLimitations(2, 0, MOVE_LIMITATION_PP) & (1 << 1), 1 << 1);
    FreeBattleResources();
}

SINGLE_BATTLE_TEST("(DYNAMAX) Kleen Max Steelspike follows Gigaton Hammer and uses its PP")
{
    GIVEN {
        PLAYER(SPECIES_KARTANA) { Moves(MOVE_GIGATON_HAMMER, MOVE_CELEBRATE); }
        OPPONENT(SPECIES_WOBBUFFET) { HP(3000); MaxHP(3000); }
    } WHEN {
        TURN { MOVE(player, MOVE_GIGATON_HAMMER); }
        TURN { MOVE(player, MOVE_GIGATON_HAMMER, dynamax: TRUE); }
        TURN { MOVE(player, MOVE_GIGATON_HAMMER); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_GIGATON_HAMMER, player);
        MESSAGE("Kartana used Max Steelspike!");
        MESSAGE("Kartana used Max Steelspike!");
    } THEN {
        EXPECT_EQ(player->pp[0], gBattleMoves[MOVE_GIGATON_HAMMER].pp - 3);
    }
}
