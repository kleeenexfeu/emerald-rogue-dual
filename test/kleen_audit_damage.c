#include "global.h"
#include "test/battle.h"

// Absorption already printed its own explanation before the shared impact.
DOUBLE_BATTLE_TEST("Kleen spread audit Water Absorb does not repeat the immunity message after healing")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_VAPOREON) { MaxHP(320); HP(100); Ability(ABILITY_WATER_ABSORB); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SURF); }
    } SCENE {
        ABILITY_POPUP(opponentRight, ABILITY_WATER_ABSORB);
        HP_BAR(opponentRight, damage: -80);
        NOT MESSAGE("It doesn't affect Vaporeon…");
    } THEN {
        EXPECT_EQ(opponentRight->hp, 180);
        EXPECT_LT(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT_LT(playerRight->hp, playerRight->maxHP);
    }
}

// Kleen | Wind Rider leaves the hit script by way of moveend. Whichever
// side absorbs it, the other opponent must still face the release turn.
DOUBLE_BATTLE_TEST("Kleen spread audit Razor Wind releases once against either Wind Rider slot")
{
    bool32 herb, left;
    PARAMETRIZE { herb = FALSE; left = FALSE; }
    PARAMETRIZE { herb = FALSE; left = TRUE; }
    PARAMETRIZE { herb = TRUE; left = FALSE; }
    PARAMETRIZE { herb = TRUE; left = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { if (herb) Item(ITEM_POWER_HERB); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { if (left) Ability(ABILITY_WIND_RIDER); }
        OPPONENT(SPECIES_WOBBUFFET) { if (!left) Innate(ABILITY_WIND_RIDER); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_RAZOR_WIND); }
        if (!herb) TURN { SKIP_TURN(playerLeft); }
    } THEN {
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + left);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + !left);
        EXPECT_EQ(opponentLeft->hp == opponentLeft->maxHP, left);
        EXPECT_EQ(opponentRight->hp == opponentRight->maxHP, !left);
        EXPECT_EQ(playerLeft->status2 & STATUS2_MULTIPLETURNS, 0);
        EXPECT_EQ(playerLeft->item, ITEM_NONE);
    }
}

// Kleen | An explosive attack still costs the user HP when the target
// protects, but the shield must intercept it before defensive effects.
DOUBLE_BATTLE_TEST("Kleen spread audit Protect preserves the resist berry against Explosion and Mind Blown")
{
    u32 move;
    PARAMETRIZE { move = MOVE_EXPLOSION; }
    PARAMETRIZE { move = MOVE_MIND_BLOWN; }
    u32 berry = move == MOVE_EXPLOSION ? ITEM_CHILAN_BERRY : ITEM_OCCA_BERRY;
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(240); HP(240); Attack(20); SpAttack(20); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_CHIKORITA) { Item(berry); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {
            MOVE(opponentLeft, MOVE_PROTECT);
            MOVE(playerLeft, move);
        }
    } THEN {
        EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT_EQ(opponentLeft->item, berry);
        EXPECT_EQ(playerLeft->hp, move == MOVE_EXPLOSION ? 0 : 120);
        EXPECT_LT(playerRight->hp, playerRight->maxHP);
        EXPECT_LT(opponentRight->hp, opponentRight->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread audit a protected Ice Face does not break on Explosion")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Attack(20); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_EISCUE_ICE_FACE) { Ability(ABILITY_ICE_FACE); }
    } WHEN {
        TURN {
            MOVE(opponentRight, MOVE_PROTECT);
            MOVE(playerLeft, MOVE_EXPLOSION);
        }
    } THEN {
        EXPECT_EQ(opponentRight->hp, opponentRight->maxHP);
        EXPECT_EQ(opponentRight->species, SPECIES_EISCUE_ICE_FACE);
        EXPECT_EQ(playerLeft->hp, 0);
        EXPECT_LT(playerRight->hp, playerRight->maxHP);
        EXPECT_LT(opponentLeft->hp, opponentLeft->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread audit lethal Mind Blown still costs the user its HP when Flash Fire absorbs the last hit")
{
    bool32 all;
    PARAMETRIZE { all = FALSE; }
    PARAMETRIZE { all = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(240); HP(120); SpAttack(20); }
        PLAYER(SPECIES_WOBBUFFET) { if (all) Ability(ABILITY_FLASH_FIRE); }
        OPPONENT(SPECIES_WOBBUFFET) { if (all) Innate(ABILITY_FLASH_FIRE); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_FLASH_FIRE); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_MIND_BLOWN); }
    } SCENE {
        HP_BAR(playerLeft, hp: 0);
        ABILITY_POPUP(opponentRight, ABILITY_FLASH_FIRE);
        MESSAGE("Wobbuffet fainted!");
        NOT MESSAGE("Wobbuffet fainted!");
    } THEN {
        EXPECT_EQ(playerLeft->hp, 0);
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HP, NULL), 0);
        EXPECT_EQ(opponentRight->hp, opponentRight->maxHP);
        EXPECT_EQ(opponentLeft->hp == opponentLeft->maxHP, all);
        EXPECT_EQ(playerRight->hp == playerRight->maxHP, all);
    }
}

// Kleen | Both hit checks saw Neutralizing Gas. Committing a KO first
// cannot switch the other hit from the Substitute to its owner or let
// Icy Wind apply a Speed drop through that same Substitute.
DOUBLE_BATTLE_TEST("Kleen spread audit a Gas KO does not restore Infiltrator midway through Icy Wind")
{
    bool32 gasLeft;
    PARAMETRIZE { gasLeft = FALSE; }
    PARAMETRIZE { gasLeft = TRUE; }
    struct BattlePokemon *owner = gasLeft ? opponentRight : opponentLeft;
    struct BattlePokemon *gas = gasLeft ? opponentLeft : opponentRight;
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { SpAttack(45); Ability(ABILITY_INFILTRATOR); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) {
            MaxHP(400); HP(gasLeft ? 1 : 400); SpDefense(200);
            if (gasLeft) Ability(ABILITY_NEUTRALIZING_GAS);
        }
        OPPONENT(SPECIES_WOBBUFFET) {
            MaxHP(400); HP(gasLeft ? 400 : 1); SpDefense(200);
            if (!gasLeft) Ability(ABILITY_NEUTRALIZING_GAS);
        }
    } WHEN {
        TURN { MOVE(owner, MOVE_SUBSTITUTE); }
        TURN { MOVE(playerLeft, MOVE_ICY_WIND); }
    } THEN {
        EXPECT_EQ(gas->hp, 0);
        EXPECT_EQ(owner->hp, 300);
        EXPECT_LT(gDisableStructs[gasLeft ? B_POSITION_OPPONENT_RIGHT : B_POSITION_OPPONENT_LEFT].substituteHP, 100);
        EXPECT_EQ(owner->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
    }
}

// Kleen | An absorbing script must return to the original cost/faint
// continuation, including singles where there is no staged impact.
SINGLE_BATTLE_TEST("Kleen spread audit Mind Blown pays exactly once against Flash Fire in singles")
{
    bool32 lethal;
    PARAMETRIZE { lethal = FALSE; }
    PARAMETRIZE { lethal = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(240); HP(lethal ? 120 : 121); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_FLAREON) { Ability(ABILITY_FLASH_FIRE); }
    } WHEN {
        TURN {
            MOVE(player, MOVE_MIND_BLOWN);
            if (lethal) SEND_OUT(player, 1);
        }
    } SCENE {
        HP_BAR(player, damage: 120);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_MIND_BLOWN, player);
        ABILITY_POPUP(opponent, ABILITY_FLASH_FIRE);
        if (lethal) MESSAGE("Wobbuffet fainted!");
        NONE_OF {
            MESSAGE("Wobbuffet fainted!");
            HP_BAR(opponent);
        }
    } THEN {
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HP, NULL), lethal ? 0 : 1);
        EXPECT_EQ(player->species, lethal ? SPECIES_WYNAUT : SPECIES_WOBBUFFET);
        EXPECT_EQ(player->hp, lethal ? player->maxHP : 1);
        EXPECT_EQ(opponent->hp, opponent->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread audit Galvanize Explosion still sacrifices its user against Volt Absorb")
{
    bool32 full;
    PARAMETRIZE { full = FALSE; }
    PARAMETRIZE { full = TRUE; }
    GIVEN {
        PLAYER(SPECIES_GRAVELER_ALOLAN) { Attack(20); Ability(ABILITY_GALVANIZE); }
        PLAYER(SPECIES_WYNAUT);
        PLAYER(SPECIES_ABRA);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_JOLTEON) { MaxHP(320); HP(full ? 320 : 100); Ability(ABILITY_VOLT_ABSORB); }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_EXPLOSION);
            SEND_OUT(playerLeft, 2);
        }
    } SCENE {
        HP_BAR(playerLeft, hp: 0);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_EXPLOSION, playerLeft);
        ABILITY_POPUP(opponentRight, ABILITY_VOLT_ABSORB);
        if (!full) HP_BAR(opponentRight, damage: -80);
        NOT HP_BAR(opponentRight);
    } THEN {
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HP, NULL), 0);
        EXPECT_EQ(playerLeft->species, SPECIES_ABRA);
        EXPECT_EQ(playerLeft->hp, playerLeft->maxHP);
        EXPECT_EQ(opponentRight->hp, full ? 320 : 180);
        EXPECT_LT(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT_LT(playerRight->hp, playerRight->maxHP);
    }
}
