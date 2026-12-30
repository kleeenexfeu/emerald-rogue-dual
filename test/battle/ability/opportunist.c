#include "global.h"
#include "test/battle.h"

SINGLE_BATTLE_TEST("Opportunist only copies foe's positive stat changes in a turn", s16 damage)  /* OPPORTUNIST_COPY */
{
    u32 ability;
    PARAMETRIZE { ability = ABILITY_FRISK; }
    PARAMETRIZE { ability = ABILITY_OPPORTUNIST; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(4); }
        OPPONENT(SPECIES_ESPATHRA) { Speed(5); Ability(ability); }
    } WHEN {
        TURN { MOVE(player, MOVE_SHELL_SMASH); }
        TURN { MOVE(player, MOVE_TACKLE); MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        if (ability == ABILITY_FRISK) {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_SHELL_SMASH, player);
            ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
            HP_BAR(player, captureDamage: &results[i].damage);
        } else {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
            HP_BAR(player, captureDamage: &results[i].damage);
            ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
        }
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(2.0), results[1].damage);
        // stat boosts should be the same
        EXPECT_EQ(player->statStages[STAT_ATK], opponent->statStages[STAT_ATK]);
        EXPECT_EQ(player->statStages[STAT_SPATK], opponent->statStages[STAT_SPATK]);
        EXPECT_EQ(player->statStages[STAT_SPEED], opponent->statStages[STAT_SPEED]);
        // opportunist should not copy stat drops from shell smash
        EXPECT_LT(player->statStages[STAT_DEF], opponent->statStages[STAT_DEF]);
        EXPECT_LT(player->statStages[STAT_SPDEF], opponent->statStages[STAT_SPDEF]);
    }
}


DOUBLE_BATTLE_TEST("Opportunist raises Attack only once when partner has Intimidate against Contrary foe in a double battle", s16 damageLeft, s16 damageRight)
{
    u32 abilityLeft, abilityRight;

    PARAMETRIZE { abilityLeft = ABILITY_CONTRARY; abilityRight = ABILITY_CONTRARY; }
    PARAMETRIZE { abilityLeft = ABILITY_TANGLED_FEET; abilityRight = ABILITY_TANGLED_FEET; }
    PARAMETRIZE { abilityLeft = ABILITY_CONTRARY; abilityRight = ABILITY_TANGLED_FEET; }
    PARAMETRIZE { abilityLeft = ABILITY_TANGLED_FEET; abilityRight = ABILITY_CONTRARY; }

    GIVEN {
        PLAYER(SPECIES_MIGHTYENA) { Ability(ABILITY_INTIMIDATE); }
        PLAYER(SPECIES_ESPATHRA) { Ability(ABILITY_OPPORTUNIST); }
        OPPONENT(SPECIES_SPINDA) { Ability(abilityLeft); }
        OPPONENT(SPECIES_SPINDA) { Ability(abilityRight); }
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_TACKLE, target: playerLeft); MOVE(opponentRight, MOVE_TACKLE, target: playerRight); }
    } SCENE {
        ABILITY_POPUP(playerLeft, ABILITY_INTIMIDATE);
        // Kleen | Reversed gains have their own popup. Only actual drops
        // enter the shared animation after both recipients were checked.
        if (abilityLeft == ABILITY_CONTRARY) {
            ABILITY_POPUP(opponentLeft, ABILITY_CONTRARY);
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, opponentLeft);
            MESSAGE("Foe Spinda's Attack rose!");
        }
        if (abilityRight == ABILITY_CONTRARY) {
            ABILITY_POPUP(opponentRight, ABILITY_CONTRARY);
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, opponentRight);
            MESSAGE("Foe Spinda's Attack rose!");
        }
        if (abilityLeft != ABILITY_CONTRARY && abilityRight != ABILITY_CONTRARY) {
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, opponentLeft);
            MESSAGE("Intimidate cut Spinda and Spinda's Attack!");
        } else if (abilityLeft != ABILITY_CONTRARY || abilityRight != ABILITY_CONTRARY) {
            if (abilityLeft == ABILITY_CONTRARY)
                ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, opponentRight);
            else
                ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, opponentLeft);
            MESSAGE("Mightyena's Intimidate cuts Foe Spinda's attack!");
        }

        if ((abilityLeft == ABILITY_CONTRARY && abilityRight != ABILITY_CONTRARY)
                || (abilityLeft != ABILITY_CONTRARY && abilityRight == ABILITY_CONTRARY)) {
            ABILITY_POPUP(playerRight, ABILITY_OPPORTUNIST);
            MESSAGE("Espathra copied its opponent's stat changes!");
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, playerRight);
            MESSAGE("Espathra's Attack rose!");
        } else if (abilityLeft == ABILITY_CONTRARY && abilityRight == ABILITY_CONTRARY) {
            ABILITY_POPUP(playerRight, ABILITY_OPPORTUNIST);
            MESSAGE("Espathra copied its opponent's stat changes!");
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, playerRight);
            MESSAGE("Espathra's Attack sharply rose!");
        }

        HP_BAR(playerLeft, captureDamage: &results[i].damageLeft);
        HP_BAR(playerRight, captureDamage: &results[i].damageRight);
    } THEN {
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK],  DEFAULT_STAT_STAGE + (abilityLeft  == ABILITY_CONTRARY ? 1 : - 1));
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + (abilityRight == ABILITY_CONTRARY ? 1 : - 1));
        if ((abilityLeft == ABILITY_CONTRARY && abilityRight != ABILITY_CONTRARY)
                || (abilityLeft != ABILITY_CONTRARY && abilityRight == ABILITY_CONTRARY)) {
            EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
        } else if (abilityLeft == ABILITY_CONTRARY && abilityRight == ABILITY_CONTRARY) {
            EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        }
    }
    FINALLY {
        EXPECT_MUL_EQ(results[1].damageLeft, Q_4_12(2.25), results[0].damageLeft);
        EXPECT_MUL_EQ(results[1].damageRight, Q_4_12(2.25), results[0].damageRight);
    }
}

SINGLE_BATTLE_TEST("Opportunist does not accumulate opposing mon's stat changes")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_ESPATHRA) { Ability(ABILITY_OPPORTUNIST); }
    } WHEN {
        TURN { MOVE(player, MOVE_SWORDS_DANCE); }
        TURN { MOVE(player, MOVE_SWORDS_DANCE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SWORDS_DANCE, player);
        ABILITY_POPUP(opponent, ABILITY_OPPORTUNIST);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SWORDS_DANCE, player);
        ABILITY_POPUP(opponent, ABILITY_OPPORTUNIST);
    } THEN {
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 4);
    }
}


DOUBLE_BATTLE_TEST("Opportunist ignores an ally and cannot copy a copy back from the foe")  /* OPPORTUNIST_COPY */
{
    GIVEN {
        PLAYER(SPECIES_MAGIKARP);
        PLAYER(SPECIES_ESPATHRA) { Ability(ABILITY_OPPORTUNIST); }
        OPPONENT(SPECIES_ESPATHRA) { Ability(ABILITY_OPPORTUNIST); }
        OPPONENT(SPECIES_FEEBAS);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SWORDS_DANCE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SWORDS_DANCE, playerLeft);
        NOT ABILITY_POPUP(playerRight, ABILITY_OPPORTUNIST);
        ABILITY_POPUP(opponentLeft, ABILITY_OPPORTUNIST);
        NOT ABILITY_POPUP(playerRight, ABILITY_OPPORTUNIST);
    } THEN {
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Opportunist copies Swagger and Flatter even when it supplied the boost")  /* OPPORTUNIST_COPY */
{
    u32 move, stat, stages;
    PARAMETRIZE { move = MOVE_SWAGGER; stat = STAT_ATK; stages = 2; }
    PARAMETRIZE { move = MOVE_FLATTER; stat = STAT_SPATK; stages = 1; }
    GIVEN {
        PLAYER(SPECIES_ESPATHRA) { Ability(ABILITY_OPPORTUNIST); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, move); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_OPPORTUNIST);
    } THEN {
        EXPECT_EQ(player->statStages[stat], DEFAULT_STAT_STAGE + stages);
        EXPECT_EQ(opponent->statStages[stat], DEFAULT_STAT_STAGE + stages);
    }
}

// Kleen | verify actual Speed stages after the end-turn abilities run.
SINGLE_BATTLE_TEST("Opportunist end turn Speed Boost as main")  /* OPPORTUNIST_COPY */
{
    GIVEN {
        PLAYER(SPECIES_ESPATHRA) { Ability(ABILITY_OPPORTUNIST); }
        OPPONENT(SPECIES_TORCHIC) { Ability(ABILITY_SPEED_BOOST); }
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); MOVE(opponent, MOVE_CELEBRATE); }
    } SCENE {
        ABILITY_POPUP(opponent, ABILITY_SPEED_BOOST);
        ABILITY_POPUP(player, ABILITY_OPPORTUNIST);
    } THEN {
        EXPECT_EQ(opponent->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
    }
}

// Kleen | verify actual Speed stages after the end-turn abilities run.
SINGLE_BATTLE_TEST("Opportunist end turn Speed Boost as innate")  /* OPPORTUNIST_COPY DUAL_ABILITY_LOGIC */
{
    GIVEN {
        PLAYER(SPECIES_ESPATHRA) { Ability(ABILITY_FRISK); Innate(ABILITY_OPPORTUNIST); }
        OPPONENT(SPECIES_TORCHIC) { Ability(ABILITY_SPEED_BOOST); }
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); MOVE(opponent, MOVE_CELEBRATE); }
    } SCENE {
        ABILITY_POPUP(opponent, ABILITY_SPEED_BOOST);
        ABILITY_POPUP(player, ABILITY_OPPORTUNIST);
    } THEN {
        EXPECT_EQ(opponent->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
    }
}

// Kleen | both copies must resolve, including after a prior move raised Speed.
DOUBLE_BATTLE_TEST("Opportunist end turn both allies after Agility")  /* OPPORTUNIST_COPY */
{
    GIVEN {
        PLAYER(SPECIES_ESPATHRA) { Ability(ABILITY_OPPORTUNIST); }
        PLAYER(SPECIES_ESPATHRA) { Ability(ABILITY_FRISK); Innate(ABILITY_OPPORTUNIST); }
        OPPONENT(SPECIES_TORCHIC) { Ability(ABILITY_SPEED_BOOST); }
        OPPONENT(SPECIES_FEEBAS);
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_AGILITY); }
        TURN { MOVE(opponentLeft, MOVE_CELEBRATE); }
    } THEN {
        EXPECT_EQ(opponentLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 4);
        EXPECT_EQ(opponentRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 4);
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 4);
    }
}

// Kleen | the two separate end-turn grants should add up without copying allies.
DOUBLE_BATTLE_TEST("Opportunist end turn counts two opposing Speed Boosts and ignores its partner")  /* OPPORTUNIST_COPY */
{
    GIVEN {
        PLAYER(SPECIES_ESPATHRA) { Ability(ABILITY_OPPORTUNIST); }
        PLAYER(SPECIES_TORCHIC) { Ability(ABILITY_SPEED_BOOST); }
        OPPONENT(SPECIES_TORCHIC) { Ability(ABILITY_SPEED_BOOST); }
        OPPONENT(SPECIES_FEEBAS) { Innate(ABILITY_SPEED_BOOST); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_CELEBRATE); }
    } THEN {
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponentRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(playerLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 2);
    }
}

// Kleen | Clearing stages must leave only the current end-turn Speed Boost.
SINGLE_BATTLE_TEST("Opportunist resumes from zero after Haze clears both Speed stages")  /* OPPORTUNIST_COPY */
{
    GIVEN {
        PLAYER(SPECIES_ESPATHRA) { Ability(ABILITY_OPPORTUNIST); }
        OPPONENT(SPECIES_TORCHIC) { Ability(ABILITY_SPEED_BOOST); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_AGILITY); }
        TURN { MOVE(opponent, MOVE_AGILITY); }
        TURN { MOVE(player, MOVE_HAZE); MOVE(opponent, MOVE_CELEBRATE); }
    } THEN {
        EXPECT_EQ(opponent->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
    }
}

// Kleen | There is no copy when Speed Boost cannot raise the foe any higher.
SINGLE_BATTLE_TEST("Opportunist does not repeat a capped end turn Speed Boost")  /* OPPORTUNIST_COPY */
{
    GIVEN {
        PLAYER(SPECIES_ESPATHRA) { Ability(ABILITY_OPPORTUNIST); }
        OPPONENT(SPECIES_TORCHIC) { Ability(ABILITY_SPEED_BOOST); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_AGILITY); }
        TURN { MOVE(opponent, MOVE_AGILITY); }
        TURN { MOVE(player, MOVE_CELEBRATE); MOVE(opponent, MOVE_CELEBRATE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_AGILITY, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_AGILITY, opponent);
        MESSAGE("Espathra used Celebrate!");
        NONE_OF {
            ABILITY_POPUP(opponent, ABILITY_SPEED_BOOST);
            ABILITY_POPUP(player, ABILITY_OPPORTUNIST);
        }
    } THEN {
        EXPECT_EQ(opponent->statStages[STAT_SPEED], MAX_STAT_STAGE);
        EXPECT_EQ(player->statStages[STAT_SPEED], MAX_STAT_STAGE);
    }
}

// Kleen | The Herb copies both Dragon Dance gains. Only the foe's own
// Iron Defense later in the same turn should activate Opportunist.
SINGLE_BATTLE_TEST("Kleen Opportunist ignores Mirror Herb and still copies a later move")  /* OPPORTUNIST_COPY DUAL_ABILITY_LOGIC */
{
    bool32 innate = FALSE;
    PARAMETRIZE { innate = FALSE; }
    PARAMETRIZE { innate = TRUE; }
    GIVEN {
        PLAYER(SPECIES_ESPATHRA) {
            Speed(80);
            Ability(innate ? ABILITY_FRISK : ABILITY_OPPORTUNIST);
            if (innate) Innate(ABILITY_OPPORTUNIST);
        }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(20); Item(ITEM_MIRROR_HERB); }
    } WHEN {
        TURN { MOVE(player, MOVE_DRAGON_DANCE); MOVE(opponent, MOVE_IRON_DEFENSE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_DRAGON_DANCE, player);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponent);
        NOT ABILITY_POPUP(player, ABILITY_OPPORTUNIST);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_IRON_DEFENSE, opponent);
        ABILITY_POPUP(player, ABILITY_OPPORTUNIST);
        NOT ABILITY_POPUP(player, ABILITY_OPPORTUNIST);
    } THEN {
        EXPECT_EQ(opponent->item, ITEM_NONE);
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(player->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponent->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponent->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 2);
    }
}
