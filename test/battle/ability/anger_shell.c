#include "global.h"
#include "test/battle.h"

SINGLE_BATTLE_TEST("Anger Shell activates only if the target had more than 50% of its hp")
{
    bool32 activates = FALSE;
    u16 maxHp = 500, hp = 0;

    PARAMETRIZE { hp = 249; activates = FALSE; }
    PARAMETRIZE { hp = 100; activates = FALSE; }
    PARAMETRIZE { hp = 50; activates = FALSE; }
    PARAMETRIZE { hp = 251; activates = TRUE; }
    PARAMETRIZE { hp = 254; activates = TRUE; }

    GIVEN {
        ASSUME(gBattleMoves[MOVE_TACKLE].power != 0);
        PLAYER(SPECIES_KLAWF) { Ability(ABILITY_ANGER_SHELL); MaxHP(maxHp); HP(hp); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
        if (activates) {
            ABILITY_POPUP(player, ABILITY_ANGER_SHELL);
        } else {
            NOT ABILITY_POPUP(player, ABILITY_ANGER_SHELL);
        }
    } THEN {
        if (activates) {
            EXPECT_EQ(player->statStages[STAT_DEF], DEFAULT_STAT_STAGE - 1);
            EXPECT_EQ(player->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE - 1);
            EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
            EXPECT_EQ(player->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 1);
            EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        }
    }
}

SINGLE_BATTLE_TEST("Anger Shell lowers Def/Sp.Def by 1 and raises Atk/Sp.Atk/Spd by 1")
{
    u16 maxHp = 500;
    GIVEN {
        ASSUME(gBattleMoves[MOVE_TACKLE].power != 0);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_ANGER_SHELL); MaxHP(maxHp); HP(maxHp / 2 + 1); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
        ABILITY_POPUP(player, ABILITY_ANGER_SHELL);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, player);
        MESSAGE("Wobbuffet's Defense fell!");
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, player);
        MESSAGE("Wobbuffet's Sp. Def fell!");
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, player);
        MESSAGE("Wobbuffet's Attack rose!");
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, player);
        MESSAGE("Wobbuffet's Sp. Atk rose!");
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, player);
        MESSAGE("Wobbuffet's Speed rose!");
    } THEN {
        EXPECT_EQ(player->statStages[STAT_DEF], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(player->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(player->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
    }
}

SINGLE_BATTLE_TEST("Anger Shell activates after all hits from a multi-hit move")
{
    u32 j;
    u16 maxHp = 500;
    GIVEN {
        ASSUME(gBattleMoves[MOVE_DOUBLE_SLAP].effect == EFFECT_MULTI_HIT);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_ANGER_SHELL); MaxHP(maxHp); HP(maxHp / 2 + 1); }
        OPPONENT(SPECIES_SHELLDER) { Ability(ABILITY_SKILL_LINK); } // Always hits 5 times.
    } WHEN {
        TURN { MOVE(opponent, MOVE_DOUBLE_SLAP); }
    } SCENE {
        for (j = 0; j < 4; j++)
        {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_DOUBLE_SLAP, opponent);
            NOT ABILITY_POPUP(player, ABILITY_ANGER_SHELL);
        }
        ANIMATION(ANIM_TYPE_MOVE, MOVE_DOUBLE_SLAP, opponent);
        ABILITY_POPUP(player, ABILITY_ANGER_SHELL);
    } THEN {
        EXPECT_EQ(player->statStages[STAT_DEF], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(player->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(player->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
    }
}

// Kleen | An unused sprite slot can have its invisible bit cleared too.
static bool32 HasVisibleBattlerSprite(u32 battler)
{
    u32 id = gBattlerSpriteIds[battler];
    return id < MAX_SPRITES && gSprites[id].inUse && !gSprites[id].invisible;
}

// Kleen | Switch Klawf into Volt Switch. Losing the attacker during Anger
// Shell would recall Klawf, even if Vikavolt has no replacement. Start one
// HP above half to cross the threshold without depending on the damage roll.
SINGLE_BATTLE_TEST("Kleen Anger Shell keeps Klawf in when Vikavolt uses Volt Switch")
{
    bool32 innate, reserve;
    PARAMETRIZE { innate = FALSE; reserve = TRUE; }
    PARAMETRIZE { innate = TRUE;  reserve = TRUE; }
    PARAMETRIZE { innate = FALSE; reserve = FALSE; }
    PARAMETRIZE { innate = TRUE;  reserve = FALSE; }
    GIVEN {
        PLAYER(SPECIES_WYNAUT);
        PLAYER(SPECIES_KLAWF) {
            MaxHP(1000); HP(501); SpDefense(200);
            if (innate) {
                Ability(ABILITY_SHELL_ARMOR);
                Innate(ABILITY_ANGER_SHELL);
            } else {
                Ability(ABILITY_ANGER_SHELL);
            }
        }
        OPPONENT(SPECIES_VIKAVOLT) { SpAttack(200); }
        if (reserve) OPPONENT(SPECIES_MAGIKARP);
    } WHEN {
        TURN {
            SWITCH(player, 1);
            MOVE(opponent, MOVE_VOLT_SWITCH);
            if (reserve) SEND_OUT(opponent, 1);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_VOLT_SWITCH, opponent);
        HP_BAR(player);
        ABILITY_POPUP(player, ABILITY_ANGER_SHELL);
        MESSAGE("Klawf's Speed rose!");
        if (reserve) MESSAGE("2 sent out Magikarp!");
    } THEN {
        EXPECT_EQ(player->species, SPECIES_KLAWF);
        EXPECT_EQ(player->statStages[STAT_DEF], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(player->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(player->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponent->species, reserve ? SPECIES_MAGIKARP : SPECIES_VIKAVOLT);

        // Volt Switch hides its user when a replacement is available. Verify
        // both sprites immediately, before another move can make them visible.
        EXPECT(HasVisibleBattlerSprite(B_POSITION_OPPONENT_LEFT));
        EXPECT(HasVisibleBattlerSprite(B_POSITION_PLAYER_LEFT));
    }
}

// Kleen | U-turn shares Volt Switch's pivot script. Reverse sides and use
// the right slots to catch an accidental fallback to either left battler.
DOUBLE_BATTLE_TEST("Kleen Anger Shell preserves the right-side U-turn user in doubles")
{
    GIVEN {
        PLAYER(SPECIES_WYNAUT);
        PLAYER(SPECIES_SCIZOR) { Attack(200); }
        PLAYER(SPECIES_MAGIKARP);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_FEEBAS);
        OPPONENT(SPECIES_KLAWF) { Ability(ABILITY_ANGER_SHELL); MaxHP(1000); HP(501); Defense(200); }
    } WHEN {
        TURN {
            SWITCH(opponentRight, 2);
            MOVE(playerRight, MOVE_U_TURN, target: opponentRight);
            SEND_OUT(playerRight, 2);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_U_TURN, playerRight);
        HP_BAR(opponentRight);
        ABILITY_POPUP(opponentRight, ABILITY_ANGER_SHELL);
        MESSAGE("Go! Magikarp!");
    } THEN {
        EXPECT_EQ(opponentRight->species, SPECIES_KLAWF);
        EXPECT_EQ(opponentRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(playerRight->species, SPECIES_MAGIKARP);
        EXPECT_EQ(playerLeft->species, SPECIES_WYNAUT);
        EXPECT_EQ(opponentLeft->species, SPECIES_WOBBUFFET);
        EXPECT(HasVisibleBattlerSprite(B_POSITION_OPPONENT_RIGHT));
        EXPECT(HasVisibleBattlerSprite(B_POSITION_PLAYER_RIGHT));
    }
}
