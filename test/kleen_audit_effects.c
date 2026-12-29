#include "global.h"
#include "test/battle.h"

// Kleen | The final recipient can block a hit without undoing a successful
// contact on a different slot. A protected Pickpocket must never steal.
DOUBLE_BATTLE_TEST("Kleen spread audit Pickpocket checks the contacted holder when the other foe protects")
{
    bool32 right = FALSE, innate = FALSE, protectedHolder = FALSE;
    u32 variant;
    for (variant = 0; variant < 8; variant++)
        PARAMETRIZE { right = variant & 1; innate = (variant >> 1) & 1; protectedHolder = variant >> 2; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Attack(30); Item(ITEM_WHITE_HERB); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) {
            if (!right && innate) Innate(ABILITY_PICKPOCKET);
            if (!right && !innate) Ability(ABILITY_PICKPOCKET);
        }
        OPPONENT(SPECIES_WYNAUT) {
            if (right && innate) Innate(ABILITY_PICKPOCKET);
            if (right && !innate) Ability(ABILITY_PICKPOCKET);
        }
    } WHEN {
        TURN {
            if (right != protectedHolder) MOVE(opponentLeft, MOVE_PROTECT);
            else MOVE(opponentRight, MOVE_PROTECT);
            MOVE(playerLeft, MOVE_BRUTAL_SWING);
        }
    } SCENE {
        if (protectedHolder)
            NOT ABILITY_POPUP(right ? opponentRight : opponentLeft, ABILITY_PICKPOCKET);
        else
            ABILITY_POPUP(right ? opponentRight : opponentLeft, ABILITY_PICKPOCKET);
    } THEN {
        EXPECT_EQ(playerLeft->item, protectedHolder ? ITEM_WHITE_HERB : ITEM_NONE);
        EXPECT_EQ(opponentLeft->item, !protectedHolder && !right ? ITEM_WHITE_HERB : ITEM_NONE);
        EXPECT_EQ(opponentRight->item, !protectedHolder && right ? ITEM_WHITE_HERB : ITEM_NONE);
    }
}

// Kleen | Hyper Voice hits one foe and fails on the Ghost. Mirror the
// positions, then use two Ghosts to check the genuine failure case.
DOUBLE_BATTLE_TEST("Kleen spread audit Metronome and Stomping Tantrum track success across both targets")
{
    u32 ghosts;
    PARAMETRIZE { ghosts = 1; }
    PARAMETRIZE { ghosts = 2; }
    PARAMETRIZE { ghosts = 3; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Item(ITEM_METRONOME); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(ghosts & 1 ? SPECIES_GASTLY : SPECIES_WOBBUFFET);
        OPPONENT(ghosts & 2 ? SPECIES_GASTLY : SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_HYPER_VOICE); }
    } THEN {
        if (ghosts & 1) EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
        else EXPECT_LT(opponentLeft->hp, opponentLeft->maxHP);
        if (ghosts & 2) EXPECT_EQ(opponentRight->hp, opponentRight->maxHP);
        else EXPECT_LT(opponentRight->hp, opponentRight->maxHP);
        EXPECT_EQ(gBattleStruct->sameMoveTurns[B_POSITION_PLAYER_LEFT], ghosts == 3 ? 0 : 1);
        EXPECT_EQ(!!(gBattleStruct->lastMoveFailed & gBitTable[B_POSITION_PLAYER_LEFT]), ghosts == 3);
    }
}

// Kleen | A forced switch replaces the Pokemon, even though its battler ID
// remains the same. Shell Bell belongs to the reserve, not to the attacker.
DOUBLE_BATTLE_TEST("Kleen spread audit Red Card cannot credit the attacker's damage to an incoming Shell Bell")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { SpAttack(90); }
        PLAYER(SPECIES_WYNAUT);
        PLAYER(SPECIES_ABRA) { Item(ITEM_SHELL_BELL); MaxHP(200); HP(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_RED_CARD); }
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_HYPER_VOICE); }
    } SCENE {
        HP_BAR(opponentLeft);
        HP_BAR(opponentRight);
        MESSAGE("Abra was dragged out!");
        NOT HP_BAR(playerLeft);
    } THEN {
        EXPECT_EQ(playerLeft->species, SPECIES_ABRA);
        EXPECT_EQ(playerLeft->hp, 100);
        EXPECT_EQ(playerLeft->item, ITEM_SHELL_BELL);
        EXPECT_EQ(opponentLeft->item, ITEM_NONE);
    }
}

// Kleen | A defender switching out must preserve the user's pending cost.
DOUBLE_BATTLE_TEST("Kleen spread audit Eject Button preserves the user's self drop and Throat Spray")
{
    u32 move;
    PARAMETRIZE { move = MOVE_CLANGING_SCALES; }
    PARAMETRIZE { move = MOVE_MAKE_IT_RAIN; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { SpAttack(50); Item(ITEM_THROAT_SPRAY); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_EJECT_BUTTON); }
        OPPONENT(SPECIES_WYNAUT);
        OPPONENT(SPECIES_ABRA);
    } WHEN {
        TURN { MOVE(playerLeft, move); SEND_OUT(opponentLeft, 2); }
    } THEN {
        EXPECT_EQ(opponentLeft->species, SPECIES_ABRA);
        EXPECT_EQ(playerLeft->item, move == MOVE_CLANGING_SCALES ? ITEM_NONE : ITEM_THROAT_SPRAY);
        EXPECT_EQ(playerLeft->statStages[STAT_DEF], DEFAULT_STAT_STAGE - (move == MOVE_CLANGING_SCALES));
        EXPECT_EQ(playerLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + (move == MOVE_CLANGING_SCALES ? 1 : -1));
    }
}

DOUBLE_BATTLE_TEST("Kleen spread audit a defender's Eject Pack does not waive the attacker's Life Orb cost")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { SpAttack(50); Item(ITEM_LIFE_ORB); MaxHP(240); HP(240); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_EJECT_PACK); }
        OPPONENT(SPECIES_WYNAUT);
        OPPONENT(SPECIES_ABRA);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SNARL); SEND_OUT(opponentLeft, 2); }
    } THEN {
        EXPECT_EQ(opponentLeft->species, SPECIES_ABRA);
        EXPECT_EQ(playerLeft->hp, 216);
        EXPECT_EQ(playerLeft->item, ITEM_LIFE_ORB);
    }
}

// Kleen | The attacker's Synchronize must reflect a defensive ability to
// its actual source before another recipient takes over the script globals.
DOUBLE_BATTLE_TEST("Kleen spread audit attacking Synchronize reflects Spicy Spray only to the source")
{
    bool32 right = FALSE, innate = FALSE;
    PARAMETRIZE { right = FALSE; innate = FALSE; }
    PARAMETRIZE { right = FALSE; innate = TRUE; }
    PARAMETRIZE { right = TRUE; innate = FALSE; }
    PARAMETRIZE { right = TRUE; innate = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            SpAttack(50);
            if (innate) Innate(ABILITY_SYNCHRONIZE);
            else Ability(ABILITY_SYNCHRONIZE);
        }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) { if (!right) Ability(ABILITY_SPICY_SPRAY); }
        OPPONENT(SPECIES_WYNAUT) { if (right) Innate(ABILITY_SPICY_SPRAY); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_HYPER_VOICE); }
    } SCENE {
        ABILITY_POPUP(right ? opponentRight : opponentLeft, ABILITY_SPICY_SPRAY);
        STATUS_ICON(playerLeft, burn: TRUE);
        ABILITY_POPUP(playerLeft, ABILITY_SYNCHRONIZE);
        STATUS_ICON(right ? opponentRight : opponentLeft, burn: TRUE);
        NOT ABILITY_POPUP(playerLeft, ABILITY_SYNCHRONIZE);
    } THEN {
        EXPECT_EQ(playerLeft->status1, STATUS1_BURN);
        EXPECT_EQ(playerRight->status1, STATUS1_NONE);
        EXPECT_EQ(opponentLeft->status1, right ? STATUS1_NONE : STATUS1_BURN);
        EXPECT_EQ(opponentRight->status1, right ? STATUS1_BURN : STATUS1_NONE);
    }
}

// Kleen | The card is spent on the blocked switch. The original user is
// still on the field and still owes Life Orb recoil for the successful hit.
DOUBLE_BATTLE_TEST("Kleen spread audit Suction Cups blocking Red Card preserves the Life Orb cost")
{
    bool32 right = FALSE, innate = FALSE;
    PARAMETRIZE { right = FALSE; innate = FALSE; }
    PARAMETRIZE { right = FALSE; innate = TRUE; }
    PARAMETRIZE { right = TRUE; innate = FALSE; }
    PARAMETRIZE { right = TRUE; innate = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            SpAttack(50); Item(ITEM_LIFE_ORB); MaxHP(240); HP(240);
            if (innate) Innate(ABILITY_SUCTION_CUPS);
            else Ability(ABILITY_SUCTION_CUPS);
        }
        PLAYER(SPECIES_WYNAUT);
        PLAYER(SPECIES_ABRA);
        OPPONENT(SPECIES_WOBBUFFET) { if (!right) Item(ITEM_RED_CARD); }
        OPPONENT(SPECIES_WYNAUT) { if (right) Item(ITEM_RED_CARD); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_HYPER_VOICE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, right ? opponentRight : opponentLeft);
        MESSAGE("Wobbuffet anchors itself with Suction Cups!");
        HP_BAR(playerLeft, damage: 24);
        NOT HP_BAR(playerLeft);
    } THEN {
        EXPECT_EQ(playerLeft->species, SPECIES_WOBBUFFET);
        EXPECT_EQ(playerLeft->item, ITEM_LIFE_ORB);
        EXPECT_EQ(playerLeft->hp, 216);
        EXPECT_EQ(opponentLeft->item, ITEM_NONE);
        EXPECT_EQ(opponentRight->item, ITEM_NONE);
    }
}

// Kleen | Transfer the trait whose contact reaction actually fired, even
// when the holder has a different primary ability in the same slot.
DOUBLE_BATTLE_TEST("Kleen spread audit Mummy and Lingering Aroma transfer the reacting trait")
{
    u32 variant, trait = ABILITY_NONE;
    bool32 innate = FALSE, shield = FALSE;
    for (variant = 0; variant < 8; variant++)
        PARAMETRIZE {
            trait = (variant & 1) ? ABILITY_MUMMY : ABILITY_LINGERING_AROMA;
            innate = (variant & 2) != 0;
            shield = (variant & 4) != 0;
        }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            Attack(30); Ability(ABILITY_RUN_AWAY); Innate(ABILITY_MAGIC_GUARD);
            if (shield) Item(ITEM_ABILITY_SHIELD);
        }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) {
            Ability(innate ? ABILITY_KEEN_EYE : trait);
            if (innate) Innate(trait);
        }
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_BRUTAL_SWING); }
    } SCENE {
        if (shield) NOT ABILITY_POPUP(opponentLeft, trait);
        else ABILITY_POPUP(opponentLeft, trait);
    } THEN {
        EXPECT_EQ(playerLeft->ability, shield ? ABILITY_RUN_AWAY : trait);
        EXPECT_EQ(playerLeft->innate, ABILITY_MAGIC_GUARD);
        EXPECT_EQ(opponentLeft->ability, innate ? ABILITY_KEEN_EYE : trait);
    }
}

// Kleen | Each shield reverses attacker and target for one drop, which
// itself calls two ability scripts. Life Orb must then use the real move
// user. Mirror the protected slot so another spread hit can follow it.
DOUBLE_BATTLE_TEST("Kleen spread audit shield drops return from both traits to the original Life Orb user")
{
    u32 shield, variant;
    bool32 right = FALSE;
    shield = MOVE_NONE;
    for (variant = 0; variant < 6; variant++)
        PARAMETRIZE {
            shield = variant < 2 ? MOVE_KINGS_SHIELD : variant < 4 ? MOVE_OBSTRUCT : MOVE_SILK_TRAP;
            right = variant & 1;
        }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            Ability(ABILITY_DEFIANT); Innate(ABILITY_COMPETITIVE);
            Item(ITEM_LIFE_ORB); MaxHP(320); HP(320); Attack(30);
        }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN {
            if (right) MOVE(opponentRight, shield);
            else MOVE(opponentLeft, shield);
            MOVE(playerLeft, MOVE_BRUTAL_SWING);
        }
    } SCENE {
        ABILITY_POPUP(playerLeft, ABILITY_DEFIANT);
        ABILITY_POPUP(playerLeft, ABILITY_COMPETITIVE);
        HP_BAR(playerLeft, damage: 32);
        NOT HP_BAR(playerLeft);
    } THEN {
        EXPECT_EQ(playerLeft->hp, 288);
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2 - (shield == MOVE_KINGS_SHIELD));
        EXPECT_EQ(playerLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerLeft->statStages[STAT_DEF], DEFAULT_STAT_STAGE - 2 * (shield == MOVE_OBSTRUCT));
        EXPECT_EQ(playerLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE - (shield == MOVE_SILK_TRAP));
        EXPECT_EQ(opponentLeft->hp == opponentLeft->maxHP, !right);
        EXPECT_EQ(opponentRight->hp == opponentRight->maxHP, right);
        EXPECT_LT(playerRight->hp, playerRight->maxHP);
    }
}

// The first target can faint and run its own cleanup before the adjacent
// recipient is selected. Start that partner at half HP to distinguish
// 1/16 of its maximum (20) from 1/16 of its remaining health (10).
// Magic Guard must protect either position and either trait slot.
DOUBLE_BATTLE_TEST("Kleen spread audit Flame Burst keeps its partner after a direct KO")
{
    bool32 right, guard;
    PARAMETRIZE { right = FALSE; guard = FALSE; }
    PARAMETRIZE { right = TRUE; guard = FALSE; }
    PARAMETRIZE { right = FALSE; guard = TRUE; }
    PARAMETRIZE { right = TRUE; guard = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(320); HP(right ? 160 : 1); if (right && guard) Innate(ABILITY_MAGIC_GUARD); }
        OPPONENT(SPECIES_WYNAUT) { MaxHP(320); HP(right ? 1 : 160); if (!right && guard) Ability(ABILITY_MAGIC_GUARD); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_FLAME_BURST, target: right ? opponentRight : opponentLeft); }
    } THEN {
        EXPECT_EQ(opponentLeft->hp, right ? (guard ? 160 : 140) : 0);
        EXPECT_EQ(opponentRight->hp, right ? 0 : (guard ? 160 : 140));
        EXPECT_EQ(playerLeft->hp, playerLeft->maxHP);
        EXPECT_EQ(playerRight->hp, playerRight->maxHP);
    }
}

// Kleen | Exercise the next turn too. Give both left-hand species the
// same Defense and Ground matchup so the previous move's success is the
// only factor which can change the damage of Stomping Tantrum.
DOUBLE_BATTLE_TEST("Kleen spread audit only a complete Hyper Voice failure doubles Stomping Tantrum", s16 damage)
{
    u32 ghosts;
    PARAMETRIZE { ghosts = 0; }
    PARAMETRIZE { ghosts = 1; }
    PARAMETRIZE { ghosts = 2; }
    PARAMETRIZE { ghosts = 3; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Attack(100); SpAttack(30); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(ghosts & 1 ? SPECIES_DUSCLOPS : SPECIES_WOBBUFFET) { MaxHP(400); HP(400); Defense(100); }
        OPPONENT(ghosts & 2 ? SPECIES_DUSCLOPS : SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_HYPER_VOICE); }
        TURN { MOVE(playerLeft, MOVE_STOMPING_TANTRUM, target: opponentLeft); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_STOMPING_TANTRUM, playerLeft);
        HP_BAR(opponentLeft, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_GT(results[0].damage, 0);
        EXPECT_EQ(results[0].damage, results[1].damage);
        EXPECT_EQ(results[0].damage, results[2].damage);
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(2.0), results[3].damage);
    }
}

// Kleen | A pivot usually prompts its user to switch. A triggered item
// replaces that continuation. Only Eject Button needs a selection, and
// Red Card must never ask the player to choose again after being forced out.
SINGLE_BATTLE_TEST("Kleen spread audit U-turn lets the switching item resolve exactly one replacement")
{
    u32 item;
    PARAMETRIZE { item = ITEM_EJECT_BUTTON; }
    PARAMETRIZE { item = ITEM_RED_CARD; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Attack(30); }
        PLAYER(SPECIES_ABRA);
        OPPONENT(SPECIES_WOBBUFFET) { Item(item); }
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN {
            MOVE(player, MOVE_U_TURN);
            if (item == ITEM_EJECT_BUTTON) SEND_OUT(opponent, 1);
        }
    } THEN {
        EXPECT_EQ(player->species, item == ITEM_RED_CARD ? SPECIES_ABRA : SPECIES_WOBBUFFET);
        EXPECT_EQ(opponent->species, item == ITEM_EJECT_BUTTON ? SPECIES_WYNAUT : SPECIES_WOBBUFFET);
        EXPECT_EQ(GetMonData(&gEnemyParty[0], MON_DATA_HELD_ITEM, NULL), ITEM_NONE);
        EXPECT_EQ(gBattleResources->roles.all.size, 0);
    }
}
