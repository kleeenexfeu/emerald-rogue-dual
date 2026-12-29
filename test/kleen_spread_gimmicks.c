#include "global.h"
#include "test/battle.h"
#include "battle_main.h"
#include "battle_tweaks.h"
#include "battle_util.h"
#include "battle_dynamax.h"
#include "event_data.h"
#include "item.h"

// Kleen | The hit must see all four transformations. Leafeon normally
// resists Bulldoze, but Electric Tera makes it weak alongside Cinderace.
// Its replacement arrives after the Speed loss and applies Intimidate to
// both transformed players. The reserve must inherit neither HP nor drops.
DOUBLE_BATTLE_TEST("Kleen spread four gimmicks share Bulldoze before Eject Button brings in Intimidate")
{
    GIVEN {
        SetBattleTweak(TWEAK_ALL_GIMMICKS, TRUE);
        ClearBag();
        EXPECT(AddBagItem(ITEM_MEGA_RING, 1));
        EXPECT(AddBagItem(ITEM_Z_POWER_RING, 1));
        EXPECT(AddBagItem(ITEM_DYNAMAX_BAND, 1));
        EXPECT(AddBagItem(ITEM_TERA_ORB, 1));
        FlagSet(FLAG_ROGUE_DYNAMAX_BATTLE);
        FlagSet(FLAG_ROGUE_TERASTALLIZE_BATTLE);
        FlagSet(FLAG_ROGUE_TERA_ORB_CHARGED);

        PLAYER(SPECIES_SWAMPERT) { Speed(80); Item(ITEM_SWAMPERTITE); }
        PLAYER(SPECIES_NECROZMA_DAWN_WINGS) { Speed(40); Item(ITEM_ULTRANECROZIUM_Z); }
        OPPONENT(SPECIES_LEAFEON) { Speed(60); TeraType(TYPE_ELECTRIC); Item(ITEM_EJECT_BUTTON); }
        OPPONENT(SPECIES_CINDERACE) { Speed(20); Ability(ABILITY_BLAZE); }
        OPPONENT(SPECIES_GYARADOS) { Speed(10); Ability(ABILITY_INTIMIDATE); }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_BULLDOZE, megaEvolve: TRUE);
            MOVE(opponentLeft, MOVE_TACKLE, target: playerLeft, tera: TRUE);
            MOVE(playerRight, MOVE_CELEBRATE, ultraBurst: TRUE);
            MOVE(opponentRight, MOVE_EMBER, target: playerLeft, dynamax: TRUE);
            SEND_OUT(opponentLeft, 2);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_MEGA_EVOLUTION, playerLeft);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_TERA_ACTIVATE, opponentLeft);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_ULTRA_BURST, playerRight);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_DYNAMAX_GROWTH, opponentRight);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BULLDOZE, playerLeft);
        HP_BAR(opponentLeft);
        HP_BAR(playerRight);
        HP_BAR(opponentRight);
        MESSAGE("Super effective on Leafeon and Cinderace!");
        MESSAGE("Leafeon, Necrozma and Cinderace's Speed fell!");
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponentLeft);
        ABILITY_POPUP(opponentLeft, ABILITY_INTIMIDATE);
        MESSAGE("Intimidate cut Swampert and Necrozma's Attack!");
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponentLeft);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_G_MAX_FIREBALL, opponentRight);
    } THEN {
        const u32 targets = (1u << B_POSITION_OPPONENT_LEFT) | (1u << B_POSITION_PLAYER_RIGHT)
                          | (1u << B_POSITION_OPPONENT_RIGHT);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[B_POSITION_OPPONENT_LEFT], targets);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[B_POSITION_PLAYER_RIGHT], targets);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[B_POSITION_OPPONENT_RIGHT], targets);
        EXPECT_EQ(gBattleTestRunnerState->data.firstStatMask, targets);
        EXPECT_EQ(playerLeft->species, SPECIES_SWAMPERT_MEGA);
        EXPECT_EQ(playerRight->species, SPECIES_NECROZMA_ULTRA);
        EXPECT(IsGigantamaxed(B_POSITION_OPPONENT_RIGHT));
        EXPECT(gBattleStruct->tera.isTerastallized[B_SIDE_OPPONENT] & 1);
        EXPECT_EQ(GetMonData(&gEnemyParty[0], MON_DATA_HELD_ITEM, NULL), ITEM_NONE);
        EXPECT_GT(gEnemyParty[0].hp, 0);
        EXPECT_LT(gEnemyParty[0].hp, gEnemyParty[0].maxHP);
        EXPECT_EQ(opponentLeft->species, SPECIES_GYARADOS);
        EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(playerLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 1);
        FlagClear(FLAG_ROGUE_DYNAMAX_BATTLE);
        FlagClear(FLAG_ROGUE_TERASTALLIZE_BATTLE);
        FlagClear(FLAG_ROGUE_TERA_ORB_CHARGED);
        ClearBag();
        SetBattleTweak(TWEAK_ALL_GIMMICKS, FALSE);
    }
}
