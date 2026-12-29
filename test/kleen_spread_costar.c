#include "global.h"
#include "test/battle.h"

// Kleen | Bring the opposing observers in after Shell Smash so the only
// change they witness is Costar copying its partner's complete stat stages.
DOUBLE_BATTLE_TEST("Kleen spread Costar copies the full ally state without triggering opposing copies")
{
    GIVEN {
        PLAYER(SPECIES_MANKEY) { Ability(ABILITY_DEFIANT); }
        PLAYER(SPECIES_WYNAUT);
        PLAYER(SPECIES_FLAMIGO) { Ability(ABILITY_COSTAR); }
        OPPONENT(SPECIES_FEEBAS);
        OPPONENT(SPECIES_MAGIKARP);
        OPPONENT(SPECIES_ESPATHRA) { Ability(ABILITY_OPPORTUNIST); }
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_MIRROR_HERB); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SHELL_SMASH); }
        TURN { SWITCH(opponentLeft, 2); SWITCH(opponentRight, 3); }
        TURN { SWITCH(playerRight, 2); }
        TURN {}
    } SCENE {
        ABILITY_POPUP(playerRight, ABILITY_COSTAR);
        NOT ABILITY_POPUP(opponentLeft, ABILITY_OPPORTUNIST);
    } THEN {
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE - 1);
        for (u32 stat = STAT_ATK; stat < NUM_BATTLE_STATS; stat++) {
            EXPECT_EQ(playerRight->statStages[stat], playerLeft->statStages[stat]);
            EXPECT_EQ(opponentLeft->statStages[stat], DEFAULT_STAT_STAGE);
            EXPECT_EQ(opponentRight->statStages[stat], DEFAULT_STAT_STAGE);
        }
        EXPECT_EQ(opponentRight->item, ITEM_MIRROR_HERB);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Costar on both partners takes a new copy only on re-entry")
{
    GIVEN {
        PLAYER(SPECIES_MANKEY) { Ability(ABILITY_DEFIANT); Innate(ABILITY_COSTAR); }
        PLAYER(SPECIES_FLAMIGO) { Ability(ABILITY_COSTAR); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_FEEBAS);
        OPPONENT(SPECIES_MAGIKARP);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SWORDS_DANCE); }
        TURN { SWITCH(playerRight, 2); }
        TURN { SWITCH(playerRight, 1); }
        TURN { MOVE(playerRight, MOVE_DRAGON_DANCE); }
        TURN { SWITCH(playerLeft, 2); }
        TURN { SWITCH(playerLeft, 0); }
        TURN { MOVE(playerRight, MOVE_DRAGON_DANCE); }
    } SCENE {
        ABILITY_POPUP(playerRight, ABILITY_COSTAR);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_DRAGON_DANCE, playerRight);
        ABILITY_POPUP(playerLeft, ABILITY_COSTAR);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_DRAGON_DANCE, playerRight);
        NOT ABILITY_POPUP(playerLeft, ABILITY_COSTAR);
    } THEN {
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 3);
        EXPECT_EQ(playerLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 4);
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 2);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Costar and Mirror Herb on one or both allies copy the first opposing dance once")
{
    bool32 both = FALSE, twoHerbs = FALSE;
    PARAMETRIZE { both = FALSE; twoHerbs = FALSE; }
    PARAMETRIZE { both = TRUE; twoHerbs = FALSE; }
    PARAMETRIZE { both = TRUE; twoHerbs = TRUE; }
    GIVEN {
        PLAYER(SPECIES_MANKEY) {
            Ability(ABILITY_DEFIANT);
            if (both) Innate(ABILITY_COSTAR);
            if (twoHerbs) Item(ITEM_MIRROR_HERB);
        }
        PLAYER(SPECIES_WYNAUT);
        PLAYER(SPECIES_FLAMIGO) { Ability(ABILITY_COSTAR); Item(ITEM_MIRROR_HERB); }
        OPPONENT(SPECIES_FEEBAS);
        OPPONENT(SPECIES_MAGIKARP);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SWORDS_DANCE); }
        TURN { SWITCH(playerRight, 2); MOVE(opponentLeft, MOVE_DRAGON_DANCE); }
        TURN { MOVE(opponentLeft, MOVE_DRAGON_DANCE); }
    } SCENE {
        ABILITY_POPUP(playerRight, ABILITY_COSTAR);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_DRAGON_DANCE, opponentLeft);
        if (twoHerbs) ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, playerLeft);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, playerRight);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_DRAGON_DANCE, opponentLeft);
        NOT ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT);
    } THEN {
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 3);
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2 + twoHerbs);
        EXPECT_EQ(playerLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + twoHerbs);
        EXPECT_EQ(playerRight->item, ITEM_NONE);
        EXPECT_EQ(playerLeft->item, ITEM_NONE);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Costar on opposing teams keeps each Herb for the next original opposing boost")
{
    GIVEN {
        PLAYER(SPECIES_MANKEY) { Ability(ABILITY_DEFIANT); }
        PLAYER(SPECIES_WYNAUT);
        PLAYER(SPECIES_FLAMIGO) { Ability(ABILITY_COSTAR); Item(ITEM_MIRROR_HERB); }
        OPPONENT(SPECIES_FEEBAS);
        OPPONENT(SPECIES_MAGIKARP);
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_COSTAR); Item(ITEM_MIRROR_HERB); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SWORDS_DANCE); MOVE(opponentLeft, MOVE_AGILITY); }
        TURN { SWITCH(playerRight, 2); SWITCH(opponentRight, 2); }
        TURN { MOVE(opponentLeft, MOVE_CALM_MIND); }
        TURN { MOVE(playerLeft, MOVE_IRON_DEFENSE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_CALM_MIND, opponentLeft);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, playerRight);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_IRON_DEFENSE, playerLeft);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponentRight);
    } THEN {
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(playerRight->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(playerRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentRight->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerRight->item, ITEM_NONE);
        EXPECT_EQ(opponentRight->item, ITEM_NONE);
    }
}

// Kleen | The message temporarily names the partner as the target. On
// resuming switchineffects the target must still be the incoming Shinx.
DOUBLE_BATTLE_TEST("Kleen spread Costar restores the entrant through Roar, Red Card, Eject Button and a normal switch")
{
    enum { ROAR, CARD, BUTTON, SWITCH_IN };
    u32 method = ROAR, costarFirst = FALSE;
    for (u32 i = ROAR; i <= SWITCH_IN; i++)
        for (u32 j = 0; j < 2; j++)
            PARAMETRIZE { method = i; costarFirst = j; }
    GIVEN {
        PLAYER(SPECIES_MANKEY) {
            Attack(35); HP(480); MaxHP(480); Defense(250);
            Ability(ABILITY_DEFIANT); Innate(ABILITY_COMPETITIVE);
            if (method == CARD) Item(ITEM_RED_CARD);
        }
        PLAYER(SPECIES_COPPERAJAH) { Ability(ABILITY_OPPORTUNIST); Innate(ABILITY_DEFIANT); Item(ITEM_ADRENALINE_ORB); }
        OPPONENT(SPECIES_WYNAUT) {
            HP(480); MaxHP(480); Attack(35); Defense(250);
            if (method == BUTTON) Item(ITEM_EJECT_BUTTON);
        }
        OPPONENT(SPECIES_WOBBUFFET) { HP(480); MaxHP(480); Ability(ABILITY_RUN_AWAY); }
        OPPONENT(SPECIES_SHINX) {
            HP(480); MaxHP(480); Item(ITEM_MIRROR_HERB);
            Ability(costarFirst ? ABILITY_COSTAR : ABILITY_INTIMIDATE);
            Innate(costarFirst ? ABILITY_INTIMIDATE : ABILITY_COSTAR);
        }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SPIKES); MOVE(playerRight, MOVE_STICKY_WEB); MOVE(opponentRight, MOVE_SWORDS_DANCE); }
        if (method == ROAR) TURN { MOVE(playerLeft, MOVE_ROAR, target: opponentLeft); }
        if (method == CARD) TURN { MOVE(opponentLeft, MOVE_TACKLE, target: playerLeft); }
        if (method == BUTTON) TURN { MOVE(playerLeft, MOVE_TACKLE, target: opponentLeft); SEND_OUT(opponentLeft, 2); }
        if (method == SWITCH_IN) TURN { SWITCH(opponentLeft, 2); }
    } SCENE {
        HP_BAR(opponentLeft, damage: 60);
        MESSAGE("Foe Shinx was caught in a Sticky Web!");
        if (!costarFirst) ABILITY_POPUP(opponentLeft, ABILITY_INTIMIDATE);
        ABILITY_POPUP(opponentLeft, ABILITY_COSTAR);
        MESSAGE("Foe Shinx copied Foe Wobbuffet's stat changes!");
        if (costarFirst) ABILITY_POPUP(opponentLeft, ABILITY_INTIMIDATE);
        NOT HP_BAR(opponentRight);
    } THEN {
        EXPECT_EQ(opponentLeft->species, SPECIES_SHINX);
        EXPECT_EQ(opponentLeft->hp, 420);
        EXPECT_EQ(opponentRight->hp, 480);
        EXPECT_EQ(opponentRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        // Costar supplies +2. The Herb adds the two separate Defiant gains.
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], MAX_STAT_STAGE);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponentLeft->item, ITEM_NONE);
        // Copperajah copied the initial Swords Dance. Its own Defiant and
        // Adrenaline Orb respond to Intimidate. The Herb cannot echo back.
        EXPECT_EQ(playerRight->item, ITEM_NONE);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 3);
        EXPECT_EQ(playerRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(playerLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 2);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Costar copies lone drops, evasion or Focus Energy in both slots")
{
    u32 move = MOVE_SAND_ATTACK;
    bool32 innate = FALSE;
    for (u32 i = 0; i < 2; i++) {
        PARAMETRIZE { move = MOVE_SAND_ATTACK; innate = i; }
        PARAMETRIZE { move = MOVE_DOUBLE_TEAM; innate = i; }
        PARAMETRIZE { move = MOVE_FOCUS_ENERGY; innate = i; }
    }
    GIVEN {
        PLAYER(SPECIES_MANKEY) { Ability(ABILITY_BLAZE); }
        PLAYER(SPECIES_WYNAUT);
        PLAYER(SPECIES_FLAMIGO) {
            Ability(innate ? ABILITY_SCRAPPY : ABILITY_COSTAR);
            if (innate) Innate(ABILITY_COSTAR);
        }
        OPPONENT(SPECIES_FEEBAS);
        OPPONENT(SPECIES_MAGIKARP);
    } WHEN {
        if (move == MOVE_SAND_ATTACK) TURN { MOVE(opponentLeft, MOVE_SAND_ATTACK, target: playerLeft); }
        else TURN { MOVE(playerLeft, move); }
        TURN { SWITCH(playerRight, 2); }
    } SCENE {
        ABILITY_POPUP(playerRight, ABILITY_COSTAR);
    } THEN {
        EXPECT_EQ(playerRight->statStages[STAT_ACC], DEFAULT_STAT_STAGE - (move == MOVE_SAND_ATTACK));
        EXPECT_EQ(playerRight->statStages[STAT_EVASION], DEFAULT_STAT_STAGE + (move == MOVE_DOUBLE_TEAM));
        EXPECT_EQ(!!(playerRight->status2 & STATUS2_FOCUS_ENERGY), move == MOVE_FOCUS_ENERGY);
    }
}

// Kleen | An identical snapshot should stay silent. Later entry callbacks
// must not repeat Costar and erase Intrepid Sword or the copied Defiant.
DOUBLE_BATTLE_TEST("Kleen spread Costar next to a neutral ally does not erase a later innate or Herb boost")
{
    bool32 herb = FALSE;
    PARAMETRIZE { herb = FALSE; }
    PARAMETRIZE { herb = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WYNAUT);
        PLAYER(SPECIES_MAGIKARP);
        PLAYER(SPECIES_FLAMIGO) {
            Ability(ABILITY_COSTAR);
            Innate(herb ? ABILITY_INTIMIDATE : ABILITY_INTREPID_SWORD);
            if (herb) Item(ITEM_MIRROR_HERB);
        }
        OPPONENT(SPECIES_MANKEY) { Ability(ABILITY_DEFIANT); }
        OPPONENT(SPECIES_FEEBAS);
    } WHEN {
        TURN { SWITCH(playerLeft, 2); }
    } SCENE {
        ABILITY_POPUP(playerLeft, herb ? ABILITY_INTIMIDATE : ABILITY_INTREPID_SWORD);
        if (herb) {
            ABILITY_POPUP(opponentLeft, ABILITY_DEFIANT);
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, playerLeft);
        }
        NOT ABILITY_POPUP(playerLeft, ABILITY_COSTAR);
    } THEN {
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + (herb ? 2 : 1));
        EXPECT_EQ(playerLeft->item, ITEM_NONE);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
    }
}
