#include "global.h"
#include "test/battle.h"
#include "battle_util.h"

// Kleen | Verify the whole link table. A dangling entry breaks future
// Sky Drops and can also block switching, even when both sprites reappear.
static void ExpectLanded(void)
{
    for (u32 i = 0; i < gBattlersCount; ++i)
    {
        EXPECT_EQ(gBattleStruct->skyDropTargets[i], 0xFF);
        EXPECT_EQ(gStatuses3[i] & (STATUS3_ON_AIR | STATUS3_SKY_DROPPED), 0);
    }
}

SINGLE_BATTLE_TEST("Kleen sky drop skips the held action, then lands once and frees the slower foe")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_WYNAUT) { Speed(50); }
    } WHEN {
        TURN { MOVE(player, MOVE_SKY_DROP); MOVE(opponent, MOVE_SCRATCH); }
        TURN { SKIP_TURN(player); MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SKY_DROP, player);
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_SCRATCH, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SKY_DROP, player);
        HP_BAR(opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
    } THEN {
        ExpectLanded();
        EXPECT_EQ(player->pp[0], gBattleMoves[MOVE_SKY_DROP].pp - 1);
    }
}

SINGLE_BATTLE_TEST("Kleen sky drop releases rampaging targets on the ground or in flight")
{
    u16 species;
    PARAMETRIZE { species = SPECIES_WOBBUFFET; }
    PARAMETRIZE { species = SPECIES_PIDGEOT; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(10); }
        OPPONENT(species) { Speed(50); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_THRASH); MOVE(player, MOVE_SKY_DROP); }
        TURN { SKIP_TURN(player); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_THRASH, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SKY_DROP, player);
        if (species == SPECIES_WOBBUFFET)
            HP_BAR(opponent);
        else
            NOT HP_BAR(opponent);
        ANIMATION(ANIM_TYPE_STATUS, B_ANIM_STATUS_CONFUSION, opponent);
    } THEN {
        ExpectLanded();
        EXPECT(!(opponent->status2 & STATUS2_LOCK_CONFUSE));
        EXPECT(opponent->status2 & STATUS2_CONFUSION);
    }
}

DOUBLE_BATTLE_TEST("Kleen sky drop Gravity releases both slots even when it visits the passenger first")
{
    bool32 reverse;
    PARAMETRIZE { reverse = FALSE; }
    PARAMETRIZE { reverse = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(90); }
        PLAYER(SPECIES_WOBBUFFET) { Speed(5); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(80); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(4); }
    } WHEN {
        TURN {
            if (reverse)
                MOVE(opponentLeft, MOVE_SKY_DROP, target: playerLeft);
            else
                MOVE(playerLeft, MOVE_SKY_DROP, target: opponentLeft);
            MOVE(playerRight, MOVE_GRAVITY);
        }
        TURN {
            MOVE(playerLeft, MOVE_TACKLE, target: opponentLeft);
            MOVE(opponentLeft, MOVE_SCRATCH, target: playerLeft);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SKY_DROP);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_GRAVITY, playerRight);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, playerLeft);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SCRATCH, opponentLeft);
    } THEN {
        ExpectLanded();
    }
}

SINGLE_BATTLE_TEST("Kleen sky drop refuses a replacement occupying the same slot")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(10); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(20); HP(1); Status1(STATUS1_BURN); }
        OPPONENT(SPECIES_WYNAUT) { Speed(100); }
    } WHEN {
        TURN { MOVE(player, MOVE_SKY_DROP); SEND_OUT(opponent, 1); }
        TURN { MOVE(opponent, MOVE_FLY); SKIP_TURN(player); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SKY_DROP, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_FLY, opponent);
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_SKY_DROP, player);
    } THEN {
        EXPECT_EQ(opponent->hp, opponent->maxHP);
        EXPECT(gStatuses3[1] & STATUS3_ON_AIR);
        EXPECT_EQ(gBattleStruct->skyDropTargets[0], 0xFF);
        EXPECT_EQ(gBattleStruct->skyDropTargets[1], 0xFF);
    }
}

DOUBLE_BATTLE_TEST("Kleen sky drop a fainted carrier releases a rampaging passenger and allows the replacement")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(90); }
        PLAYER(SPECIES_WOBBUFFET) { Speed(10); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(40); HP(1); Status1(STATUS1_BURN); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(30); }
        OPPONENT(SPECIES_WYNAUT) { Speed(25); }
    } WHEN {
        TURN {
            // Thrash picks a random foe in this engine. Keep the 1 HP
            // carrier alive until burn runs after it has taken off.
            MOVE(opponentRight, MOVE_FOLLOW_ME);
            MOVE(playerLeft, MOVE_THRASH, target: opponentRight);
            MOVE(opponentLeft, MOVE_SKY_DROP, target: playerLeft);
            SEND_OUT(opponentLeft, 2);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SKY_DROP, opponentLeft);
        ANIMATION(ANIM_TYPE_STATUS, B_ANIM_STATUS_CONFUSION, playerLeft);
    } THEN {
        ExpectLanded();
        EXPECT_EQ(opponentLeft->species, SPECIES_WYNAUT);
    }
}

SINGLE_BATTLE_TEST("Kleen sky drop rejects an underground target even with No Guard")
{
    GIVEN {
        PLAYER(SPECIES_MACHAMP) { Speed(20); Ability(ABILITY_NO_GUARD); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(50); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_DIG); MOVE(player, MOVE_SKY_DROP); }
        TURN { SKIP_TURN(opponent); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_DIG, opponent);
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_SKY_DROP, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_DIG, opponent);
    } THEN {
        ExpectLanded();
    }
}

DOUBLE_BATTLE_TEST("Kleen sky drop checks Volt Absorb on release only, even after Electrify")
{
    bool32 charge;
    PARAMETRIZE { charge = FALSE; }
    PARAMETRIZE { charge = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(50); }
        PLAYER(SPECIES_WOBBUFFET) { Speed(25); }
        OPPONENT(SPECIES_LANTURN) { Speed(30); Ability(ABILITY_VOLT_ABSORB); }
        OPPONENT(SPECIES_MACHAMP) { Speed(100); Ability(ABILITY_NO_GUARD); }
    } WHEN {
        TURN {
            if (charge)
                MOVE(opponentRight, MOVE_ELECTRIFY, target: playerLeft);
            MOVE(playerLeft, MOVE_SKY_DROP, target: opponentLeft);
        }
        TURN {
            if (!charge)
                MOVE(opponentRight, MOVE_ELECTRIFY, target: playerLeft);
            SKIP_TURN(playerLeft);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SKY_DROP, playerLeft);
        if (charge) {
            NOT ABILITY_POPUP(opponentLeft, ABILITY_VOLT_ABSORB);
            HP_BAR(opponentLeft);
        } else {
            ABILITY_POPUP(opponentLeft, ABILITY_VOLT_ABSORB);
            NOT HP_BAR(opponentLeft);
        }
    } THEN {
        ExpectLanded();
    }
}

SINGLE_BATTLE_TEST("Kleen sky trap physical contact can spring Shell Trap without a positive HP loss")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { HP(1); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_SHELL_TRAP); MOVE(opponent, MOVE_FALSE_SWIPE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_FALSE_SWIPE, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SHELL_TRAP, player);
        HP_BAR(opponent);
    }
}

SINGLE_BATTLE_TEST("Kleen sky trap Encore and Instruct cannot overwrite a waiting Shell Trap")
{
    u16 move;
    PARAMETRIZE { move = MOVE_ENCORE; }
    PARAMETRIZE { move = MOVE_INSTRUCT; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); }
        TURN { MOVE(player, MOVE_SHELL_TRAP); MOVE(opponent, move); }
    } SCENE {
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_SHELL_TRAP_SETUP, player);
        NOT ANIMATION(ANIM_TYPE_MOVE, move, opponent);
        MESSAGE("Wobbuffet's shell trap didn't work!");
    }
}

DOUBLE_BATTLE_TEST("Kleen sky trap two Shell Traps spring in pending speed order ahead of a normal move")
{
    bool32 firstLeft;
    PARAMETRIZE { firstLeft = FALSE; }
    PARAMETRIZE { firstLeft = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(firstLeft ? 30 : 10); }
        PLAYER(SPECIES_WOBBUFFET) { Speed(firstLeft ? 10 : 30); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(90); }
    } WHEN {
        TURN {
            MOVE(opponentLeft, MOVE_EARTHQUAKE);
            MOVE(playerLeft, MOVE_SHELL_TRAP);
            MOVE(playerRight, MOVE_SHELL_TRAP);
            MOVE(opponentRight, MOVE_CELEBRATE);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_EARTHQUAKE, opponentLeft);
        if (firstLeft) {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_SHELL_TRAP, playerLeft);
            ANIMATION(ANIM_TYPE_MOVE, MOVE_SHELL_TRAP, playerRight);
        } else {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_SHELL_TRAP, playerRight);
            ANIMATION(ANIM_TYPE_MOVE, MOVE_SHELL_TRAP, playerLeft);
        }
        ANIMATION(ANIM_TYPE_MOVE, MOVE_CELEBRATE, opponentRight);
    }
}

DOUBLE_BATTLE_TEST("Kleen sky trap Shell Trap ignores ally attacks and a substitute taking the hit")
{
    bool32 useDoll;
    PARAMETRIZE { useDoll = FALSE; }
    PARAMETRIZE { useDoll = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        if (useDoll)
            TURN { MOVE(playerLeft, MOVE_SUBSTITUTE); }
        TURN {
            MOVE(playerLeft, MOVE_SHELL_TRAP);
            if (useDoll)
                MOVE(opponentLeft, MOVE_TACKLE, target: playerLeft);
            else
                MOVE(playerRight, MOVE_TACKLE, target: playerLeft);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE);
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_SHELL_TRAP, playerLeft);
        MESSAGE("Wobbuffet's shell trap didn't work!");
    }
}

SINGLE_BATTLE_TEST("Kleen sky drop Yawn puts the carrier to sleep and confuses the released attacker")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(10); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(30); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_YAWN); }
        TURN { MOVE(opponent, MOVE_THRASH); MOVE(player, MOVE_SKY_DROP); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_THRASH, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SKY_DROP, player);
        ANIMATION(ANIM_TYPE_STATUS, B_ANIM_STATUS_CONFUSION, opponent);
    } THEN {
        ExpectLanded();
        EXPECT(player->status1 & STATUS1_SLEEP);
        EXPECT(!(player->status2 & STATUS2_MULTIPLETURNS));
        EXPECT(opponent->status2 & STATUS2_CONFUSION);
    }
}

DOUBLE_BATTLE_TEST("Kleen sky drop No Guard hits cannot eject either member of a linked pair")
{
    u16 item;
    PARAMETRIZE { item = ITEM_EJECT_BUTTON; }
    PARAMETRIZE { item = ITEM_EJECT_PACK; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); Item(item); }
        PLAYER(SPECIES_MACHAMP) { Speed(30); Ability(ABILITY_NO_GUARD); }
        PLAYER(SPECIES_WYNAUT) { Speed(5); }
        OPPONENT(SPECIES_VULLABY) { Speed(10); Item(item); }
        OPPONENT(SPECIES_MACHAMP) { Speed(50); Ability(ABILITY_NO_GUARD); }
        OPPONENT(SPECIES_WYNAUT) { Speed(4); }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_SKY_DROP, target: opponentLeft);
            MOVE(opponentRight, MOVE_BREAKING_SWIPE);
            if (item == ITEM_EJECT_BUTTON)
                MOVE(playerRight, MOVE_SMACK_DOWN, target: opponentLeft);
            else
                MOVE(playerRight, MOVE_BREAKING_SWIPE);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SKY_DROP, playerLeft);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BREAKING_SWIPE, opponentRight);
        HP_BAR(playerLeft);
        if (item == ITEM_EJECT_BUTTON)
            ANIMATION(ANIM_TYPE_MOVE, MOVE_SMACK_DOWN, playerRight);
        else
            ANIMATION(ANIM_TYPE_MOVE, MOVE_BREAKING_SWIPE, playerRight);
        HP_BAR(opponentLeft);
    } THEN {
        EXPECT_EQ(playerLeft->item, item);
        EXPECT_EQ(opponentLeft->item, item);
        EXPECT_EQ(gBattleStruct->skyDropTargets[0], 1);
        EXPECT_EQ(gBattleStruct->skyDropTargets[1], 0);
        EXPECT(gStatuses3[0] & STATUS3_ON_AIR);
        EXPECT(gStatuses3[1] & STATUS3_SKY_DROPPED);
        EXPECT(gStatuses3[1] & STATUS3_ON_AIR);
        EXPECT(!(gStatuses3[1] & STATUS3_SMACKED_DOWN));
    }
}

// Kleen | Turn two belongs to the original pair even after a replacement
// changes form or gets picked up by a faster carrier.
SINGLE_BATTLE_TEST("Kleen sky drop clears the charge if the replacement Dynamaxes")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(10); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(20); HP(1); Status1(STATUS1_BURN); }
        OPPONENT(SPECIES_WYNAUT) { Speed(100); }
    } WHEN {
        TURN { MOVE(player, MOVE_SKY_DROP); SEND_OUT(opponent, 1); }
        TURN { MOVE(opponent, MOVE_TACKLE, dynamax: TRUE); SKIP_TURN(player); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SKY_DROP, player);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_DYNAMAX_GROWTH, opponent);
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_SKY_DROP, player);
    } THEN {
        EXPECT_EQ(opponent->hp, opponent->maxHP);
        EXPECT_EQ(player->pp[0], gBattleMoves[MOVE_SKY_DROP].pp - 1);
        EXPECT(!(player->status2 & STATUS2_MULTIPLETURNS));
        EXPECT(!(gStatuses3[0] & STATUS3_ON_AIR));
        EXPECT_EQ(gBattleStruct->skyDropTargets[0], 0xFF);
        EXPECT_EQ(gBattleStruct->skyDropTargets[1], 0xFF);
    }
}

DOUBLE_BATTLE_TEST("Kleen sky drop keeps a replacement linked to its new carrier")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(10); }
        PLAYER(SPECIES_WYNAUT) { Speed(50); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(20); HP(1); Status1(STATUS1_BURN); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(30); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(40); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SKY_DROP, target: opponentLeft); SEND_OUT(opponentLeft, 2); }
        TURN { MOVE(playerRight, MOVE_SKY_DROP, target: opponentLeft); SKIP_TURN(playerLeft); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SKY_DROP, playerLeft);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SKY_DROP, playerRight);
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_SKY_DROP, playerLeft);
    } THEN {
        EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT(!(playerLeft->status2 & STATUS2_MULTIPLETURNS));
        EXPECT(!(gStatuses3[0] & STATUS3_ON_AIR));
        EXPECT_EQ(gBattleStruct->skyDropTargets[0], 0xFF);
        EXPECT_EQ(gBattleStruct->skyDropTargets[1], 2);
        EXPECT_EQ(gBattleStruct->skyDropTargets[2], 1);
        EXPECT(gStatuses3[1] & STATUS3_SKY_DROPPED);
        EXPECT(gStatuses3[2] & STATUS3_ON_AIR);
    }
}

SINGLE_BATTLE_TEST("Kleen sky drop charges PP once when Protect blocks the pickup")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(opponent, MOVE_PROTECT); MOVE(player, MOVE_SKY_DROP); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PROTECT, opponent);
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_SKY_DROP, player);
    } THEN {
        EXPECT_EQ(player->pp[0], gBattleMoves[MOVE_SKY_DROP].pp - 1);
        EXPECT(!(player->status2 & STATUS2_MULTIPLETURNS));
        EXPECT_EQ(gBattleStruct->skyDropTargets[0], 0xFF);
        EXPECT_EQ(gBattleStruct->skyDropTargets[1], 0xFF);
    }
}

DOUBLE_BATTLE_TEST("Kleen sky drop releases both battlers when Armor Tail blocks the landing")
{
    GIVEN {
        PLAYER(SPECIES_TALONFLAME) { Speed(100); Ability(ABILITY_GALE_WINGS); }
        PLAYER(SPECIES_WYNAUT) { Speed(20); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(40); }
        OPPONENT(SPECIES_WYNAUT) { Speed(30); }
        OPPONENT(SPECIES_FARIGIRAF) { Speed(50); Ability(ABILITY_ARMOR_TAIL); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SKY_DROP, target: opponentLeft); }
        TURN { SWITCH(opponentRight, 2); SKIP_TURN(playerLeft); MOVE(opponentLeft, MOVE_TACKLE, target: playerLeft); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SKY_DROP, playerLeft);
        ABILITY_POPUP(opponentRight, ABILITY_ARMOR_TAIL);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponentLeft);
    } THEN {
        EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT_EQ(playerLeft->pp[0], gBattleMoves[MOVE_SKY_DROP].pp - 1);
        EXPECT(!(playerLeft->status2 & STATUS2_MULTIPLETURNS));
        EXPECT(!(gStatuses3[0] & STATUS3_ON_AIR));
        EXPECT(!(gStatuses3[1] & (STATUS3_ON_AIR | STATUS3_SKY_DROPPED)));
        EXPECT_EQ(gBattleStruct->skyDropTargets[0], 0xFF);
        EXPECT_EQ(gBattleStruct->skyDropTargets[1], 0xFF);
    }
}

// Kleen | Both traps must jump the remaining normal move, without
// losing the reversed order or carrying a trigger over to the next turn.
DOUBLE_BATTLE_TEST("Kleen sky trap Shell Trap respects Trick Room and clears both triggers next turn")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(40); }
        PLAYER(SPECIES_WOBBUFFET) { Speed(30); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(10); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(20); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_TRICK_ROOM); }
        TURN {
            MOVE(opponentLeft, MOVE_EARTHQUAKE);
            MOVE(playerLeft, MOVE_SHELL_TRAP);
            MOVE(playerRight, MOVE_SHELL_TRAP);
            MOVE(opponentRight, MOVE_CELEBRATE);
        }
        TURN {
            MOVE(playerLeft, MOVE_SHELL_TRAP);
            MOVE(playerRight, MOVE_SHELL_TRAP);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_EARTHQUAKE, opponentLeft);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SHELL_TRAP, playerRight);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SHELL_TRAP, playerLeft);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_CELEBRATE, opponentRight);
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_SHELL_TRAP);
        MESSAGE("Wobbuffet's shell trap didn't work!");
        MESSAGE("Wobbuffet's shell trap didn't work!");
    }
}

// Kleen | Either foe may be the only remaining target on the next turn.
DOUBLE_BATTLE_TEST("Kleen sky trap Shell Trap hits the remaining foe after either opposing slot faints")
{
    bool32 left;
    PARAMETRIZE { left = FALSE; }
    PARAMETRIZE { left = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(60); }
        PLAYER(SPECIES_WOBBUFFET) { Speed(10); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(left ? 120 : 100); if (!left) HP(1); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(left ? 100 : 120); if (left) HP(1); }
    } WHEN {
        TURN {
            if (left)
                MOVE(opponentLeft, MOVE_SCRATCH, target: playerRight);
            else
                MOVE(opponentRight, MOVE_SCRATCH, target: playerRight);
            MOVE(playerRight, MOVE_SHELL_TRAP);
        }
        TURN {
            if (left)
                MOVE(opponentLeft, MOVE_SCRATCH, target: playerRight);
            else
                MOVE(opponentRight, MOVE_SCRATCH, target: playerRight);
            MOVE(playerRight, MOVE_SHELL_TRAP);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SHELL_TRAP, playerRight);
        MESSAGE("Foe Wobbuffet fainted!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SCRATCH);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SHELL_TRAP, playerRight);
        if (left)
            HP_BAR(opponentLeft);
        else
            HP_BAR(opponentRight);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_CELEBRATE, playerLeft);
    }
}
