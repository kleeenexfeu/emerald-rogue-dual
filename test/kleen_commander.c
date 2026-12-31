#include "global.h"
#include "test/battle.h"

DOUBLE_BATTLE_TEST("Kleen Commander raises all five stats once and Order Up uses Tatsugiri's form")
{
    u32 species = 0, extra = 0;
    bool32 innate = FALSE;
    for (u32 slot = 0; slot < 2; slot++) {
        PARAMETRIZE { species = SPECIES_TATSUGIRI_CURLY; extra = STAT_ATK; innate = slot; }
        PARAMETRIZE { species = SPECIES_TATSUGIRI_DROOPY; extra = STAT_DEF; innate = slot; }
        PARAMETRIZE { species = SPECIES_TATSUGIRI_STRETCHY; extra = STAT_SPEED; innate = slot; }
    }
    GIVEN {
        PLAYER(species) {
            Ability(innate ? ABILITY_STORM_DRAIN : ABILITY_COMMANDER);
            if (innate) Innate(ABILITY_COMMANDER);
        }
        PLAYER(SPECIES_DONDOZO);
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(700); HP(700); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { SKIP_TURN(playerLeft); MOVE(playerRight, MOVE_ORDER_UP, target: opponentLeft); }
        TURN { SKIP_TURN(playerLeft); }
    } SCENE {
        ABILITY_POPUP(playerLeft, ABILITY_COMMANDER);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_ORDER_UP, playerRight);
        HP_BAR(opponentLeft);
        NOT ABILITY_POPUP(playerLeft, ABILITY_COMMANDER);
    } THEN {
        EXPECT(IsCommanding(B_POSITION_PLAYER_LEFT));
        EXPECT(IsCommanderActive(B_POSITION_PLAYER_RIGHT));
        EXPECT(!CanBattlerEscape(B_POSITION_PLAYER_RIGHT));
        for (u32 stat = STAT_ATK; stat <= STAT_SPDEF; stat++) {
            EXPECT_EQ(playerRight->statStages[stat], DEFAULT_STAT_STAGE + 2 + (stat == extra));
            EXPECT_EQ(playerLeft->statStages[stat], DEFAULT_STAT_STAGE);
        }
        EXPECT_EQ(playerRight->statStages[STAT_ACC], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerRight->statStages[STAT_EVASION], DEFAULT_STAT_STAGE);
    }
}

DOUBLE_BATTLE_TEST("Kleen Commander avoids No Guard and spread hits but poison still ticks")
{
    GIVEN {
        PLAYER(SPECIES_DONDOZO);
        PLAYER(SPECIES_TATSUGIRI) { Ability(ABILITY_COMMANDER); Status1(STATUS1_POISON); MaxHP(200); HP(200); }
        OPPONENT(SPECIES_MACHAMP) { Ability(ABILITY_NO_GUARD); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {
            SKIP_TURN(playerRight);
            MOVE(opponentLeft, MOVE_TACKLE, target: playerRight);
            MOVE(opponentRight, MOVE_SWIFT);
        }
    } THEN {
        EXPECT_EQ(playerRight->hp, 175);
        EXPECT_LT(playerLeft->hp, playerLeft->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Kleen Commander cancels a pending move and releases only after the whole spread hit")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(45); }
        PLAYER(SPECIES_TATSUGIRI) { Ability(ABILITY_COMMANDER); Speed(10); }
        PLAYER(SPECIES_DONDOZO) { Speed(60); HP(1); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(200); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(30); }
    } WHEN {
        TURN {
            SWITCH(playerLeft, 2);
            MOVE(opponentLeft, MOVE_SWIFT);
            MOVE(playerRight, MOVE_SWORDS_DANCE);
            SEND_OUT(playerLeft, 0);
        }
        TURN { MOVE(playerRight, MOVE_AGILITY); }
    } SCENE {
        ABILITY_POPUP(playerRight, ABILITY_COMMANDER);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SWIFT, opponentLeft);
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_SWORDS_DANCE, playerRight);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_AGILITY, playerRight);
    } THEN {
        EXPECT(!IsCommanderActive(B_POSITION_PLAYER_RIGHT));
        EXPECT_EQ(playerRight->hp, playerRight->maxHP);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 2);
    }
}

DOUBLE_BATTLE_TEST("Kleen Commander prevents pivoting, forced switches and Eject Button")
{
    GIVEN {
        PLAYER(SPECIES_DONDOZO) { Item(ITEM_EJECT_BUTTON); }
        PLAYER(SPECIES_TATSUGIRI) { Ability(ABILITY_COMMANDER); }
        PLAYER(SPECIES_MANKEY);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {
            SKIP_TURN(playerRight);
            MOVE(playerLeft, MOVE_U_TURN, target: opponentLeft);
            MOVE(opponentLeft, MOVE_TACKLE, target: playerLeft);
            MOVE(opponentRight, MOVE_WHIRLWIND, target: playerLeft);
        }
    } THEN {
        EXPECT_EQ(playerLeft->species, SPECIES_DONDOZO);
        EXPECT_EQ(playerLeft->item, ITEM_EJECT_BUTTON);
        EXPECT_LT(playerLeft->hp, playerLeft->maxHP);
        EXPECT_LT(opponentLeft->hp, opponentLeft->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Kleen Commander remembers the first form after Tatsugiri faints")
{
    GIVEN {
        PLAYER(SPECIES_DONDOZO);
        PLAYER(SPECIES_TATSUGIRI_DROOPY) { Ability(ABILITY_COMMANDER); Status1(STATUS1_POISON); HP(1); }
        PLAYER(SPECIES_TATSUGIRI_CURLY) { Ability(ABILITY_COMMANDER); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { SKIP_TURN(playerRight); SEND_OUT(playerRight, 2); }
        TURN { MOVE(playerLeft, MOVE_ORDER_UP, target: opponentLeft); MOVE(playerRight, MOVE_AGILITY); }
    } THEN {
        EXPECT(!IsCommanding(B_POSITION_PLAYER_RIGHT));
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerLeft->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 3);
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 2);
    }
}

DOUBLE_BATTLE_TEST("Kleen Commander waits for Neutralizing Gas to leave")
{
    GIVEN {
        PLAYER(SPECIES_WEEZING) { Ability(ABILITY_NEUTRALIZING_GAS); }
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_MANKEY);
        OPPONENT(SPECIES_DONDOZO);
        OPPONENT(SPECIES_TATSUGIRI) { Ability(ABILITY_COMMANDER); }
    } WHEN {
        TURN { MOVE(opponentRight, MOVE_AGILITY); }
        TURN { SWITCH(playerLeft, 2); MOVE(opponentRight, MOVE_SWORDS_DANCE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_AGILITY, opponentRight);
        ABILITY_POPUP(opponentRight, ABILITY_COMMANDER);
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_SWORDS_DANCE, opponentRight);
    } THEN {
        EXPECT(IsCommanding(B_POSITION_OPPONENT_RIGHT));
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
    }
}

DOUBLE_BATTLE_TEST("Kleen Commander cannot activate on a departing partner")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(200); }
        PLAYER(SPECIES_TATSUGIRI) { Ability(ABILITY_COMMANDER); Speed(1); }
        PLAYER(SPECIES_DONDOZO) { Speed(100); }
        PLAYER(SPECIES_MANKEY) { Speed(50); }
        OPPONENT(SPECIES_MAGIKARP) { Speed(60); }
        OPPONENT(SPECIES_MAGIKARP) { Speed(30); }
    } WHEN {
        TURN { SWITCH(playerLeft, 2); SWITCH(playerRight, 3); }
    } SCENE {
        NOT ABILITY_POPUP(playerRight, ABILITY_COMMANDER);
    } THEN {
        EXPECT_EQ(playerLeft->statStages[STAT_DEF], DEFAULT_STAT_STAGE);
        EXPECT(!IsCommanderActive(B_POSITION_PLAYER_LEFT));
    }
}

SINGLE_BATTLE_TEST("Kleen Commander stays inactive in singles and Order Up still deals damage")
{
    GIVEN {
        PLAYER(SPECIES_DONDOZO);
        OPPONENT(SPECIES_TATSUGIRI) { Ability(ABILITY_COMMANDER); MaxHP(600); HP(600); }
    } WHEN {
        TURN { MOVE(player, MOVE_ORDER_UP); }
    } SCENE {
        NOT ABILITY_POPUP(opponent, ABILITY_COMMANDER);
        HP_BAR(opponent);
    } THEN {
        EXPECT(!IsCommanderActive(B_POSITION_PLAYER_LEFT));
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
    }
}

DOUBLE_BATTLE_TEST("Kleen Commander keeps both teams independent and respects protection and Ally Switch")
{
    GIVEN {
        PLAYER(SPECIES_DONDOZO) { Item(ITEM_SHED_SHELL); }
        PLAYER(SPECIES_TATSUGIRI) { Ability(ABILITY_COMMANDER); }
        OPPONENT(SPECIES_TATSUGIRI_STRETCHY) { Ability(ABILITY_COMMANDER); }
        OPPONENT(SPECIES_DONDOZO);
    } WHEN {
        TURN {
            SKIP_TURN(playerRight);
            SKIP_TURN(opponentLeft);
            MOVE(playerLeft, MOVE_ORDER_UP, target: opponentRight);
            MOVE(opponentRight, MOVE_PROTECT);
        }
        TURN {
            SKIP_TURN(playerRight);
            SKIP_TURN(opponentLeft);
            MOVE(playerLeft, MOVE_ALLY_SWITCH);
            MOVE(opponentRight, MOVE_ORDER_UP, target: playerLeft);
        }
    } THEN {
        EXPECT(IsCommanding(B_POSITION_PLAYER_RIGHT));
        EXPECT(IsCommanding(B_POSITION_OPPONENT_LEFT));
        EXPECT(!CanBattlerEscape(B_POSITION_PLAYER_LEFT));
        EXPECT_EQ(playerLeft->species, SPECIES_DONDOZO);
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(opponentRight->hp, opponentRight->maxHP);
        EXPECT_EQ(opponentRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 3);
    }
}

DOUBLE_BATTLE_TEST("Kleen Commander respects stat caps and triggers opposing Opportunist and Mirror Herb")
{
    GIVEN {
        PLAYER(SPECIES_DONDOZO) { Ability(ABILITY_SIMPLE); }
        PLAYER(SPECIES_TATSUGIRI) { Ability(ABILITY_COMMANDER); }
        OPPONENT(SPECIES_ESPATHRA) { Ability(ABILITY_OPPORTUNIST); }
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_MIRROR_HERB); }
    } WHEN {
        TURN { SKIP_TURN(playerRight); MOVE(playerLeft, MOVE_SWORDS_DANCE); }
    } THEN {
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], MAX_STAT_STAGE);
        EXPECT_EQ(playerLeft->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 4);
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], MAX_STAT_STAGE);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 4);
        EXPECT_EQ(opponentRight->item, ITEM_NONE);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 4);
        EXPECT_EQ(opponentRight->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE + 4);
    }
}

DOUBLE_BATTLE_TEST("Kleen Commander consumes Red Card without phasing and hidden Storm Drain cannot redirect")
{
    GIVEN {
        PLAYER(SPECIES_TATSUGIRI) { Ability(ABILITY_STORM_DRAIN); Innate(ABILITY_COMMANDER); }
        PLAYER(SPECIES_DONDOZO);
        PLAYER(SPECIES_MANKEY);
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_RED_CARD); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {
            SKIP_TURN(playerLeft);
            MOVE(playerRight, MOVE_TACKLE, target: opponentLeft);
            MOVE(opponentRight, MOVE_WATER_GUN, target: playerRight);
        }
    } THEN {
        EXPECT_EQ(opponentLeft->item, ITEM_NONE);
        EXPECT_EQ(playerRight->species, SPECIES_DONDOZO);
        EXPECT_LT(playerRight->hp, playerRight->maxHP);
        EXPECT_EQ(playerLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE);
    }
}

DOUBLE_BATTLE_TEST("Kleen Commander does not let a transformed copy join Dondozo")
{
    GIVEN {
        PLAYER(SPECIES_DITTO) { Ability(ABILITY_LIMBER); }
        PLAYER(SPECIES_DONDOZO);
        OPPONENT(SPECIES_TATSUGIRI) { Ability(ABILITY_COMMANDER); }
        OPPONENT(SPECIES_DONDOZO);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_TRANSFORM, target: opponentLeft); SKIP_TURN(opponentLeft); }
    } THEN {
        EXPECT_EQ(playerLeft->species, SPECIES_TATSUGIRI);
        EXPECT(playerLeft->status2 & STATUS2_TRANSFORMED);
        EXPECT(!IsCommanderActive(B_POSITION_PLAYER_LEFT));
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT(IsCommanding(B_POSITION_OPPONENT_LEFT));
    }
}

DOUBLE_BATTLE_TEST("Kleen Commander cancels a queued gimmick when Dondozo switches in")
{
    enum { MEGA, Z_MOVE, TERA, MAX } choice = MEGA;
    PARAMETRIZE { choice = MEGA; }
    PARAMETRIZE { choice = Z_MOVE; }
    PARAMETRIZE { choice = TERA; }
    PARAMETRIZE { choice = MAX; }
    GIVEN {
        PLAYER(SPECIES_MANKEY);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_TATSUGIRI) {
            Ability(ABILITY_COMMANDER);
            if (choice == MEGA) Item(ITEM_TATSUGIRINITE);
            if (choice == Z_MOVE) Item(ITEM_NORMALIUM_Z);
        }
        OPPONENT(SPECIES_DONDOZO);
    } WHEN {
        TURN {
            SWITCH(opponentLeft, 2);
            if (choice == MEGA) MOVE(opponentRight, MOVE_TACKLE, target: playerLeft, megaEvolve: TRUE);
            if (choice == Z_MOVE) MOVE(opponentRight, MOVE_TACKLE, target: playerLeft, zMove: TRUE);
            if (choice == TERA) MOVE(opponentRight, MOVE_TACKLE, target: playerLeft, tera: TRUE);
            if (choice == MAX) MOVE(opponentRight, MOVE_TACKLE, target: playerLeft, dynamax: TRUE);
        }
    } THEN {
        EXPECT(IsCommanding(B_POSITION_OPPONENT_RIGHT));
        EXPECT_EQ(playerLeft->hp, playerLeft->maxHP);
        EXPECT_EQ(opponentRight->species, SPECIES_TATSUGIRI);
        EXPECT_EQ(gBattleStruct->transformationUsers[B_SIDE_OPPONENT], 0);
        EXPECT(!gBattleStruct->zmove.used[B_POSITION_OPPONENT_RIGHT]);
        EXPECT(!gBattleStruct->zmove.toBeUsed[B_POSITION_OPPONENT_RIGHT]);
        EXPECT(!gBattleStruct->dynamax.dynamaxed[B_POSITION_OPPONENT_RIGHT]);
    }
}

DOUBLE_BATTLE_TEST("Kleen Commander sends both Dragon Darts hits to Dondozo from either selected slot")
{
    bool32 hidden = FALSE;
    PARAMETRIZE { hidden = TRUE; }
    PARAMETRIZE { hidden = FALSE; }
    GIVEN {
        PLAYER(SPECIES_TATSUGIRI) { Ability(ABILITY_COMMANDER); }
        PLAYER(SPECIES_DONDOZO);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {
            SKIP_TURN(playerLeft);
            MOVE(opponentLeft, MOVE_DRAGON_DARTS, target: hidden ? playerLeft : playerRight);
        }
    } SCENE {
        HP_BAR(playerRight);
        HP_BAR(playerRight);
    } THEN {
        EXPECT_EQ(playerLeft->hp, playerLeft->maxHP);
    }
}

// Kleen | Transform can copy the visible species on either side of the
// pair. Neither copy is eligible to start a second Commander pairing.
DOUBLE_BATTLE_TEST("Kleen Commander does not let a transformed Dondozo host Tatsugiri")
{
    GIVEN {
        PLAYER(SPECIES_DITTO) { Ability(ABILITY_LIMBER); }
        PLAYER(SPECIES_TATSUGIRI) { Ability(ABILITY_COMMANDER); }
        OPPONENT(SPECIES_DONDOZO);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_TRANSFORM, target: opponentLeft); }
    } THEN {
        EXPECT_EQ(playerLeft->species, SPECIES_DONDOZO);
        EXPECT(playerLeft->status2 & STATUS2_TRANSFORMED);
        EXPECT(!IsCommanderActive(B_POSITION_PLAYER_LEFT));
        EXPECT(!IsCommanding(B_POSITION_PLAYER_RIGHT));
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Kleen Commander cannot be traded by Wandering Spirit on contact")
{
    GIVEN {
        PLAYER(SPECIES_TATSUGIRI) { Ability(ABILITY_COMMANDER); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_WANDERING_SPIRIT); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
    } THEN {
        EXPECT_LT(opponent->hp, opponent->maxHP);
        EXPECT_EQ(player->ability, ABILITY_COMMANDER);
        EXPECT_EQ(opponent->ability, ABILITY_WANDERING_SPIRIT);
    }
}

// Kleen | Order Up is an exception to Sheer Force. Its power increases
// while the form bonus is still a self boost, even through Covert Cloak.
DOUBLE_BATTLE_TEST("Kleen Commander Order Up keeps its boost with Sheer Force in either slot", s16 damage)
{
    u32 slot = 0;
    PARAMETRIZE { slot = 0; }
    PARAMETRIZE { slot = 1; }
    PARAMETRIZE { slot = 2; }
    GIVEN {
        PLAYER(SPECIES_DONDOZO) {
            Ability(slot == 1 ? ABILITY_SHEER_FORCE : ABILITY_WATER_VEIL);
            if (slot == 2) Innate(ABILITY_SHEER_FORCE);
            Item(ITEM_COVERT_CLOAK);
        }
        PLAYER(SPECIES_TATSUGIRI_DROOPY) { Ability(ABILITY_COMMANDER); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_SHIELD_DUST); Item(ITEM_COVERT_CLOAK); MaxHP(900); HP(900); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { SKIP_TURN(playerRight); MOVE(playerLeft, MOVE_ORDER_UP, target: opponentLeft); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_ORDER_UP, playerLeft);
        HP_BAR(opponentLeft, captureDamage: &results[i].damage);
    } THEN {
        EXPECT_EQ(playerLeft->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 3);
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
    } FINALLY {
        EXPECT_GT(results[1].damage, results[0].damage);
        EXPECT_EQ(results[2].damage, results[1].damage);
    }
}

// Kleen | Haze clears stages, not the pairing. After Haze a hit on a
// Substitute gives one stage, while a Fairy immunity gives none.
DOUBLE_BATTLE_TEST("Kleen Commander Order Up after Haze distinguishes Substitute from immunity")
{
    bool32 immune;
    PARAMETRIZE { immune = FALSE; }
    PARAMETRIZE { immune = TRUE; }
    GIVEN {
        PLAYER(SPECIES_TATSUGIRI_STRETCHY) { Ability(ABILITY_COMMANDER); Speed(80); }
        PLAYER(SPECIES_DONDOZO) { Speed(10); }
        OPPONENT(immune ? SPECIES_CLEFAIRY : SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(200); }
    } WHEN {
        TURN {
            SKIP_TURN(playerLeft);
            MOVE(opponentRight, MOVE_HAZE);
            if (!immune) MOVE(opponentLeft, MOVE_SUBSTITUTE);
            MOVE(playerRight, MOVE_ORDER_UP, target: opponentLeft);
        }
    } SCENE {
        ABILITY_POPUP(playerLeft, ABILITY_COMMANDER);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_HAZE, opponentRight);
        if (!immune) {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_SUBSTITUTE, opponentLeft);
            ANIMATION(ANIM_TYPE_MOVE, MOVE_ORDER_UP, playerRight);
        }
    } THEN {
        EXPECT(IsCommanding(B_POSITION_PLAYER_LEFT));
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + !immune);
        if (immune) EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Kleen Commander Z and Max replacements for Order Up do not grant its form boost")
{
    bool32 max;
    PARAMETRIZE { max = FALSE; }
    PARAMETRIZE { max = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(900); HP(900); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_DONDOZO) { if (!max) Item(ITEM_DRAGONIUM_Z); }
        OPPONENT(SPECIES_TATSUGIRI_CURLY) { Ability(ABILITY_COMMANDER); }
    } WHEN {
        TURN {
            SKIP_TURN(opponentRight);
            MOVE(opponentLeft, MOVE_ORDER_UP, target: playerLeft, dynamax: max, zMove: !max);
        }
    } SCENE {
        ABILITY_POPUP(opponentRight, ABILITY_COMMANDER);
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_ORDER_UP, opponentLeft);
        HP_BAR(playerLeft);
    } THEN {
        EXPECT(IsCommanding(B_POSITION_OPPONENT_RIGHT));
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        if (max)
            EXPECT(gBattleStruct->dynamax.dynamaxed[B_POSITION_OPPONENT_LEFT]);
        else
            EXPECT(gBattleStruct->zmove.used[B_POSITION_OPPONENT_LEFT]);
    }
}

// Kleen | A residual knockout has no move-end callback, and without a
// reserve there is no switch-in callback before the next action selection.
DOUBLE_BATTLE_TEST("Kleen Commander activates after the last Neutralizing Gas user faints to burn")
{
    GIVEN {
        PLAYER(SPECIES_WEEZING) { Ability(ABILITY_NEUTRALIZING_GAS); HP(1); Status1(STATUS1_BURN); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_DONDOZO);
        OPPONENT(SPECIES_TATSUGIRI) { Ability(ABILITY_COMMANDER); }
    } WHEN {
        TURN { MOVE(opponentRight, MOVE_AGILITY); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_AGILITY, opponentRight);
        ABILITY_POPUP(opponentRight, ABILITY_COMMANDER);
    } THEN {
        EXPECT_EQ(playerLeft->hp, 0);
        EXPECT(IsCommanding(B_POSITION_OPPONENT_RIGHT));
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
    }
}

// Kleen | The field protects its grounded occupants. An item can still
// inflict status on Tatsugiri while it is hidden inside Dondozo.
DOUBLE_BATTLE_TEST("Kleen Commander Misty Terrain protects Dondozo but not a hidden Toxic Orb holder")
{
    GIVEN {
        PLAYER(SPECIES_DONDOZO) { Item(ITEM_TOXIC_ORB); }
        PLAYER(SPECIES_TATSUGIRI) { Ability(ABILITY_COMMANDER); Item(ITEM_TOXIC_ORB); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { SKIP_TURN(playerRight); MOVE(opponentLeft, MOVE_MISTY_TERRAIN); }
    } THEN {
        EXPECT(IsCommanding(B_POSITION_PLAYER_RIGHT));
        EXPECT(!(playerLeft->status1 & STATUS1_ANY));
        EXPECT(playerRight->status1 & STATUS1_TOXIC_POISON);
    }
}

// Kleen | These support scripts do not pass through accuracycheck.
// A hidden partner cannot receive a direct boost from Dondozo.
DOUBLE_BATTLE_TEST("Kleen Commander blocks partner-only support while Tatsugiri is hidden")
{
    u32 move = MOVE_COACHING;
    PARAMETRIZE { move = MOVE_COACHING; }
    PARAMETRIZE { move = MOVE_AROMATIC_MIST; }
    PARAMETRIZE { move = MOVE_HELPING_HAND; }
    GIVEN {
        PLAYER(SPECIES_DONDOZO);
        PLAYER(SPECIES_TATSUGIRI) { Ability(ABILITY_COMMANDER); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, move); SKIP_TURN(playerRight); }
    } SCENE {
        ABILITY_POPUP(playerRight, ABILITY_COMMANDER);
        NOT ANIMATION(ANIM_TYPE_MOVE, move, playerLeft);
        MESSAGE("But it failed!");
    } THEN {
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerRight->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE);
    }
}

DOUBLE_BATTLE_TEST("Kleen Commander lets the host heal itself without reaching the hidden partner")
{
    u32 move = MOVE_LIFE_DEW;
    PARAMETRIZE { move = MOVE_LIFE_DEW; }
    PARAMETRIZE { move = MOVE_JUNGLE_HEALING; }
    GIVEN {
        PLAYER(SPECIES_TATSUGIRI) { Ability(ABILITY_COMMANDER); MaxHP(160); HP(40); }
        PLAYER(SPECIES_DONDOZO) { MaxHP(160); HP(40); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { SKIP_TURN(playerLeft); MOVE(playerRight, move); }
    } THEN {
        EXPECT_EQ(playerLeft->hp, 40);
        EXPECT_EQ(playerRight->hp, 80);
    }
}

DOUBLE_BATTLE_TEST("Kleen Commander keeps both exposed foes in a spread attack when the hidden ally is first")
{
    GIVEN {
        PLAYER(SPECIES_TATSUGIRI) { Ability(ABILITY_COMMANDER); }
        PLAYER(SPECIES_DONDOZO);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { SKIP_TURN(playerLeft); MOVE(playerRight, MOVE_EARTHQUAKE); }
    } THEN {
        EXPECT_EQ(playerLeft->hp, playerLeft->maxHP);
        EXPECT_LT(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT_LT(opponentRight->hp, opponentRight->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Kleen Commander allows Haze to reset both sets of stats without ending the pair")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_TATSUGIRI_STRETCHY) { Ability(ABILITY_COMMANDER); }
        PLAYER(SPECIES_DONDOZO);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerRight, MOVE_SWORDS_DANCE); }
        TURN { SWITCH(playerLeft, 2); MOVE(opponentRight, MOVE_HAZE); }
        TURN { MOVE(playerLeft, MOVE_ORDER_UP, target:opponentLeft); SKIP_TURN(playerRight); }
    } THEN {
        EXPECT(IsCommanding(B_POSITION_PLAYER_RIGHT));
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
    }
}

DOUBLE_BATTLE_TEST("Kleen Commander blocks Instruct from repeating a hidden partner's previous move")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_TATSUGIRI) { Ability(ABILITY_COMMANDER); Moves(MOVE_SWORDS_DANCE, MOVE_CELEBRATE); }
        PLAYER(SPECIES_DONDOZO);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerRight, MOVE_SWORDS_DANCE); }
        TURN { SWITCH(playerLeft, 2); MOVE(opponentRight, MOVE_INSTRUCT, target:playerRight); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SWORDS_DANCE, playerRight);
        ABILITY_POPUP(playerRight, ABILITY_COMMANDER);
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_SWORDS_DANCE, playerRight);
    } THEN {
        EXPECT(IsCommanding(B_POSITION_PLAYER_RIGHT));
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
    }
}

DOUBLE_BATTLE_TEST("Kleen Commander retains Perish Song already heard but avoids a new one")
{
    bool32 before = FALSE;
    PARAMETRIZE { before = TRUE; }
    PARAMETRIZE { before = FALSE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_TATSUGIRI) { Ability(ABILITY_COMMANDER); }
        PLAYER(SPECIES_DONDOZO);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { if (before) MOVE(opponentRight, MOVE_PERISH_SONG); }
        TURN { SWITCH(playerLeft, 2); if (!before) MOVE(opponentRight, MOVE_PERISH_SONG); }
    } THEN {
        EXPECT(IsCommanding(B_POSITION_PLAYER_RIGHT));
        EXPECT_EQ(!!(gStatuses3[B_POSITION_PLAYER_LEFT] & STATUS3_PERISH_SONG), !before);
        EXPECT_EQ(!!(gStatuses3[B_POSITION_PLAYER_RIGHT] & STATUS3_PERISH_SONG), before);
    }
}

// Kleen | The form bonus belongs to the completed move. A second hit
// must not award another stage, and a first-hit KO must still award one.
DOUBLE_BATTLE_TEST("Kleen Commander Order Up grants one boost per use with Parental Bond")
{
    bool32 knockout;
    PARAMETRIZE { knockout = FALSE; }
    PARAMETRIZE { knockout = TRUE; }
    GIVEN {
        PLAYER(SPECIES_DONDOZO) { Innate(ABILITY_PARENTAL_BOND); }
        PLAYER(SPECIES_TATSUGIRI_CURLY) { Ability(ABILITY_COMMANDER); }
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(900); HP(knockout ? 1 : 900); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { SKIP_TURN(playerRight); MOVE(playerLeft, MOVE_ORDER_UP, target: opponentLeft); }
    } SCENE {
        HP_BAR(opponentLeft);
        if (!knockout) HP_BAR(opponentLeft);
    } THEN {
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 3);
        EXPECT_EQ(playerLeft->pp[0], gBattleMoves[MOVE_ORDER_UP].pp - 1);
    }
}
