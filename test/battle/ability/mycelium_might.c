#include "global.h"
#include "test/battle.h"
#include "battle_ai_util.h"
#include "battle_tweaks.h"

SINGLE_BATTLE_TEST("Mycelium Might causes the user to move last in the priority bracket if it uses a status move")
{
    GIVEN {
        PLAYER(SPECIES_TOEDSCOOL) { Speed(100); Ability(ABILITY_MYCELIUM_MIGHT); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(1); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_CELEBRATE); MOVE(player, MOVE_SPORE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_CELEBRATE, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SPORE, player);
        STATUS_ICON(opponent, sleep: TRUE);
    }
}

SINGLE_BATTLE_TEST("Mycelium Might will respect the speed if both battlers have the ability")
{
    GIVEN {
        PLAYER(SPECIES_TOEDSCOOL) { Speed(100); Ability(ABILITY_MYCELIUM_MIGHT); }
        OPPONENT(SPECIES_TOEDSCOOL) { Speed(1); Ability(ABILITY_MYCELIUM_MIGHT); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_WILL_O_WISP); MOVE(player, MOVE_WILL_O_WISP); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_WILL_O_WISP, player);
        STATUS_ICON(opponent, burn: TRUE);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_WILL_O_WISP, opponent);
        STATUS_ICON(player, burn: TRUE);
    }
}

SINGLE_BATTLE_TEST("Mycelium Might ignores opposing abilities")
{
    GIVEN {
        PLAYER(SPECIES_TOEDSCOOL) { Speed(100); Ability(ABILITY_MYCELIUM_MIGHT); }
        OPPONENT(SPECIES_BELDUM) { Speed(1); Ability(ABILITY_CLEAR_BODY);}
    } WHEN {
        TURN { MOVE(opponent, MOVE_CELEBRATE); MOVE(player, MOVE_SCREECH); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_CELEBRATE, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SCREECH, player);
        NOT ABILITY_POPUP(opponent, ABILITY_CLEAR_BODY);
    } THEN {
        EXPECT_EQ(opponent->statStages[STAT_DEF], DEFAULT_STAT_STAGE - 2);
    }
}

// Kleen | The partner's Screech must respect Clear Body. Only the holder's
// Growl can bypass it, whether the guard is primary or unlocked.
DOUBLE_BATTLE_TEST("Kleen Mycelium Might only bypasses defenses for its own status move")
{
    bool32 innate, disabled;
    PARAMETRIZE { innate = FALSE; disabled = FALSE; }
    PARAMETRIZE { innate = TRUE;  disabled = FALSE; }
    PARAMETRIZE { innate = FALSE; disabled = TRUE; }
    PARAMETRIZE { innate = TRUE;  disabled = TRUE; }
    bool32 bypass = !innate || !disabled;
    GIVEN {
        SetBattleTweak(TWEAK_NO_INNATES, disabled);
        PLAYER(SPECIES_WOBBUFFET) {
            Speed(100);
            if (innate) Innate(ABILITY_MYCELIUM_MIGHT);
            else Ability(ABILITY_MYCELIUM_MIGHT);
        }
        PLAYER(SPECIES_WYNAUT) { Speed(200); }
        OPPONENT(SPECIES_BELDUM) { Speed(80); Ability(ABILITY_CLEAR_BODY); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(60); Innate(ABILITY_CLEAR_BODY); }
    } WHEN {
        TURN {
            MOVE(playerRight, MOVE_SCREECH, target: opponentLeft);
            MOVE(playerLeft, MOVE_GROWL);
        }
    } SCENE {
        ABILITY_POPUP(opponentLeft, ABILITY_CLEAR_BODY);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_GROWL, playerLeft);
        if (bypass) NONE_OF {
            ABILITY_POPUP(opponentLeft, ABILITY_CLEAR_BODY);
            ABILITY_POPUP(opponentRight, ABILITY_CLEAR_BODY);
        }
    } THEN {
        EXPECT_EQ(opponentLeft->statStages[STAT_DEF], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE - bypass);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(DoesBattlerIgnoreAbilityChecks(0, playerLeft->ability, MOVE_GROWL), bypass);
        EXPECT(!DoesBattlerIgnoreAbilityChecks(0, playerLeft->ability, MOVE_TACKLE));
        SetBattleTweak(TWEAK_NO_INNATES, FALSE);
    }
}

SINGLE_BATTLE_TEST("Kleen Mycelium Might respects Gastro Acid on the primary slot")
{
    bool32 innate;
    PARAMETRIZE { innate = FALSE; }
    PARAMETRIZE { innate = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            if (innate) Innate(ABILITY_MYCELIUM_MIGHT);
            else Ability(ABILITY_MYCELIUM_MIGHT);
        }
        OPPONENT(SPECIES_BELDUM) { Ability(ABILITY_CLEAR_BODY); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_GASTRO_ACID); }
        TURN { MOVE(player, MOVE_SCREECH); }
    } THEN {
        EXPECT(gStatuses3[B_POSITION_PLAYER_LEFT] & STATUS3_GASTRO_ACID);
        EXPECT_EQ(opponent->statStages[STAT_DEF], DEFAULT_STAT_STAGE - 2 * innate);
    }
}

SINGLE_BATTLE_TEST("Kleen Mycelium Might delays only the status user when both have it")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(200); Innate(ABILITY_MYCELIUM_MIGHT); }
        OPPONENT(SPECIES_TOEDSCOOL) { Speed(100); Ability(ABILITY_MYCELIUM_MIGHT); }
    } WHEN {
        TURN { MOVE(player, MOVE_SCREECH); MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SCREECH, player);
    }
}
