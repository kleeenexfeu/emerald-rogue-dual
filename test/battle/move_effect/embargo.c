#include "global.h"
#include "test/battle.h"

ASSUMPTIONS  /* BATTLE_ITEM_CHECKS */
{
    ASSUME(gBattleMoves[MOVE_EMBARGO].effect == EFFECT_EMBARGO);
}

SINGLE_BATTLE_TEST("Embargo blocks the effect of an affected Pokémon's held item")  /* BATTLE_TEST_COVERAGE */
{
    GIVEN {
        ASSUME(gItems[ITEM_FOCUS_SASH].holdEffect == HOLD_EFFECT_FOCUS_SASH);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_FOCUS_SASH); };
    } WHEN {
        TURN { MOVE(player, MOVE_EMBARGO); }
        TURN { MOVE(player, MOVE_FISSURE); }
    } SCENE {
        // Turn 1
        MESSAGE("Wobbuffet used Embargo!");
        MESSAGE("Foe Wobbuffet can't use items anymore!");
        // Turn 2
        MESSAGE("Wobbuffet used Fissure!");
        HP_BAR(opponent, hp: 0);
    }
}

SINGLE_BATTLE_TEST("Embargo blocks an affected Pokémon's trainer from using items")
{
    // As of writing, the battle tests system doesn't perform all the operations involved
    // in the action of an NPC using an item in battle.
    GIVEN {
        ASSUME(gItems[ITEM_POTION].battleUsage == EFFECT_ITEM_RESTORE_HP);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { HP(1); }
    } WHEN {
        TURN { MOVE(player, MOVE_EMBARGO); }
        TURN { USE_ITEM(opponent, ITEM_POTION, partyIndex: 0); }
    } SCENE {
        MESSAGE("Wobbuffet used Embargo!");
        MESSAGE("Foe Wobbuffet can't use items anymore!");
    } THEN {
        EXPECT_EQ(opponent->hp, 1);
    }
}

// Rogue awards no per-KO EVs. Power Weight must not leak vanilla EVs
// into either branch, even though its Speed modifier is suppressible.
WILD_BATTLE_TEST("Embargo and Power Weight keep Rogue's zero wild EV reward")  /* BATTLE_ITEM_CHECKS */
{
    u32 move;
    PARAMETRIZE { move = MOVE_SPLASH; }
    PARAMETRIZE { move = MOVE_EMBARGO; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Item(ITEM_POWER_WEIGHT); Speed(10); }
        OPPONENT(SPECIES_CATERPIE) { HP(1); Speed(50); }
    } WHEN {
        TURN { MOVE(opponent, move); MOVE(player, MOVE_SCRATCH); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, opponent);
        MESSAGE("Wild Caterpie fainted!");
    } THEN {
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HP_EV, NULL), GetMonData(&PLAYER_PARTY[0], MON_DATA_HP_EV, NULL));
    }
}

SINGLE_BATTLE_TEST("Embargo negates a held item's Speed reduction")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(19); }
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_MACHO_BRACE); Speed(20); }
        ASSUME(gItems[ITEM_MACHO_BRACE].holdEffect == HOLD_EFFECT_MACHO_BRACE);
    } WHEN {
        TURN { MOVE(player, MOVE_EMBARGO); }
        TURN { MOVE(player, MOVE_SCRATCH); MOVE(opponent, MOVE_SCRATCH); }
    } SCENE {
        // Turn 1
        MESSAGE("Wobbuffet used Embargo!");
        MESSAGE("Foe Wobbuffet can't use items anymore!");
        // Turn 2
        MESSAGE("Foe Wobbuffet used Scratch!");
        MESSAGE("Wobbuffet used Scratch!");
    }
}

SINGLE_BATTLE_TEST("Embargo blocks X Accuracy and leaves Soothe Bell friendship unchanged")  /* BATTLE_ITEM_CHECKS */
{
    bool32 embargo;
    PARAMETRIZE { embargo = FALSE; }
    PARAMETRIZE { embargo = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Item(ITEM_SOOTHE_BELL); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, embargo ? MOVE_EMBARGO : MOVE_SPLASH); }
        TURN { USE_ITEM(player, ITEM_X_ACCURACY); }
    } THEN {
        if (embargo)
            EXPECT_EQ(player->statStages[STAT_ACC], DEFAULT_STAT_STAGE);
        else
            EXPECT_GT(player->statStages[STAT_ACC], DEFAULT_STAT_STAGE);
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_FRIENDSHIP, NULL), GetMonData(&PLAYER_PARTY[0], MON_DATA_FRIENDSHIP, NULL));
    }
}

SINGLE_BATTLE_TEST("Embargo doesn't block a held item's form-changing effect, but it does block its other effects", s16 damage)
{
    u32 heldItem;

    PARAMETRIZE { heldItem = ITEM_NONE; }
    PARAMETRIZE { heldItem = ITEM_MEADOW_PLATE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_ARCEUS_GRASS) { Item(heldItem); };
        ASSUME(gItems[ITEM_MEADOW_PLATE].holdEffect == HOLD_EFFECT_PLATE);
        ASSUME(gItems[ITEM_MEADOW_PLATE].holdEffectParam == 20);
        ASSUME(gItems[ITEM_MEADOW_PLATE].secondaryId == TYPE_GRASS);
    } WHEN {
        TURN { MOVE(player, MOVE_EMBARGO); MOVE(opponent, MOVE_RAZOR_LEAF); }
    } SCENE {
        HP_BAR(player, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(1.0), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Embargo makes Fling and Natural Gift fail")
{
    u32 heldItem, moveId;

    PARAMETRIZE { heldItem = ITEM_LIGHT_BALL; moveId = MOVE_FLING; }
    PARAMETRIZE { heldItem = ITEM_CHERI_BERRY; moveId = MOVE_NATURAL_GIFT; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Item(heldItem); };
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_EMBARGO); }
        TURN { MOVE(player, moveId); }
    } SCENE {
        // Turn 1
        MESSAGE("Foe Wobbuffet used Embargo!");
        MESSAGE("Wobbuffet can't use items anymore!");
        // Turn 2
        if (moveId == MOVE_FLING)
            MESSAGE("Wobbuffet used Fling!");
        else
            MESSAGE("Wobbuffet used Natural Gift!");
        MESSAGE("But it failed!");
    }
}

SINGLE_BATTLE_TEST("Embargo doesn't stop an item flung at an affected target from activating")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Item(ITEM_LIGHT_BALL); };
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_EMBARGO); }
        TURN { MOVE(player, MOVE_FLING); }
    } SCENE {
        // Turn 1
        MESSAGE("Wobbuffet used Embargo!");
        MESSAGE("Foe Wobbuffet can't use items anymore!");
        // Turn 2
        MESSAGE("Wobbuffet used Fling!");
        MESSAGE("Wobbuffet flung its Light Ball!");
        HP_BAR(opponent);
        MESSAGE("Foe Wobbuffet is paralyzed! It may be unable to move!");
    }
}

SINGLE_BATTLE_TEST("Embargo is passed via Baton Pass")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT) { Item(ITEM_LIGHT_BALL); };
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_EMBARGO); }
        TURN { MOVE(player, MOVE_BATON_PASS); SEND_OUT(player, 1); }
        TURN { MOVE(player, MOVE_FLING); }
    } SCENE {
        // Turn 1
        MESSAGE("Foe Wobbuffet used Embargo!");
        MESSAGE("Wobbuffet can't use items anymore!");
        // Turn 2
        MESSAGE("Wobbuffet used Baton Pass!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BATON_PASS, player);
        MESSAGE("Go! Wynaut!");
        // Turn 3
        MESSAGE("Wynaut used Fling!");
        MESSAGE("But it failed!");
    }
}

SINGLE_BATTLE_TEST("Embargo doesn't block the effects of berries obtained through Bug Bite or Pluck")
{
    u32 hp = 10;

    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { HP(1); };
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_ORAN_BERRY); };
    } WHEN {
        TURN { MOVE(opponent, MOVE_EMBARGO); }
        TURN { MOVE(player, MOVE_PLUCK); }
    } SCENE {
        // Turn 1
        MESSAGE("Foe Wobbuffet used Embargo!");
        MESSAGE("Wobbuffet can't use items anymore!");
        // Turn 2
        MESSAGE("Wobbuffet used Pluck!");
        HP_BAR(opponent);
        MESSAGE("Wobbuffet stole and ate Foe Wobbuffet's Oran Berry!");
        HP_BAR(player, damage: -hp);
    }
}

SINGLE_BATTLE_TEST("Embargo disables the effect of the Plate items on the move Judgment", s16 damage)
{
    u32 heldItem;

    PARAMETRIZE{ heldItem = ITEM_NONE; }
    PARAMETRIZE{ heldItem = ITEM_PIXIE_PLATE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Item(heldItem); };
        OPPONENT(SPECIES_DRAGONITE);
    } WHEN {
        TURN { MOVE(opponent, MOVE_EMBARGO); MOVE(player, MOVE_JUDGMENT); }
    } SCENE {
        MESSAGE("Foe Dragonite used Embargo!");
        MESSAGE("Wobbuffet can't use items anymore!");
        MESSAGE("Wobbuffet used Judgment!");
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(1.0), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Embargo leaves Fairy Arceus without STAB on Normal Judgment", s16 damage)  /* BATTLE_ITEM_CHECKS */
{
    u32 heldItem;

    PARAMETRIZE{ heldItem = ITEM_NONE; }
    PARAMETRIZE{ heldItem = ITEM_PIXIE_PLATE; }
    GIVEN {
        PLAYER(SPECIES_ARCEUS) { Item(heldItem); };
        OPPONENT(SPECIES_DRAGONITE);
    } WHEN {
        TURN { MOVE(opponent, MOVE_EMBARGO); MOVE(player, MOVE_JUDGMENT); }
    } SCENE {
        MESSAGE("Foe Dragonite used Embargo!");
        MESSAGE("Arceus can't use items anymore!");
        MESSAGE("Arceus used Judgment!");
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[1].damage, Q_4_12(1.5), results[0].damage);
    }
}

SINGLE_BATTLE_TEST("Embargo disables the effect of the Drive items on the move Techno Blast", s16 damage)
{
    u32 heldItem;

    PARAMETRIZE{ heldItem = ITEM_NONE; }
    PARAMETRIZE{ heldItem = ITEM_SHOCK_DRIVE; }
    GIVEN {
        PLAYER(SPECIES_GENESECT) { Item(heldItem); };
        OPPONENT(SPECIES_GYARADOS);
    } WHEN {
        TURN { MOVE(opponent, MOVE_EMBARGO); MOVE(player, MOVE_TECHNO_BLAST); }
    } SCENE {
        MESSAGE("Foe Gyarados used Embargo!");
        MESSAGE("Genesect can't use items anymore!");
        MESSAGE("Genesect used Techno Blast!");
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(1.0), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Embargo disables the effect of the Memory items on the move Multi Attack", s16 damage)
{
    u32 heldItem;

    PARAMETRIZE{ heldItem = ITEM_NONE; }
    PARAMETRIZE{ heldItem = ITEM_FIRE_MEMORY; }
    GIVEN {
        PLAYER(SPECIES_SILVALLY) { Item(heldItem); };
        OPPONENT(SPECIES_VENUSAUR);
    } WHEN {
        TURN { MOVE(opponent, MOVE_EMBARGO); MOVE(player, MOVE_MULTI_ATTACK); }
    } SCENE {
        MESSAGE("Foe Venusaur used Embargo!");
        MESSAGE("Silvally can't use items anymore!");
        MESSAGE("Silvally used Multi-Attack!");
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(1.0), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Embargo can be reflected by Magic Coat")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_LIGHT_BALL); };
    } WHEN {
        TURN { MOVE(player, MOVE_MAGIC_COAT); MOVE(opponent, MOVE_EMBARGO); }
        TURN { MOVE(opponent, MOVE_FLING); }
    } SCENE {
        // Turn 1
        MESSAGE("Wobbuffet used Magic Coat!");
        MESSAGE("Wobbuffet shrouded itself in Magic Coat!");
        MESSAGE("Foe Wobbuffet used Embargo!");
        MESSAGE("Foe Wobbuffet's Embargo was bounced back by MAGIC COAT!");
        MESSAGE("Foe Wobbuffet can't use items anymore!");
        // Turn 2
        MESSAGE("Foe Wobbuffet used Fling!");
        MESSAGE("But it failed!");
    }
}

SINGLE_BATTLE_TEST("Embargo doesn't prevent Mega Evolution")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_CHARIZARD) { Item(ITEM_CHARIZARDITE_Y); };
    } WHEN {
        TURN { MOVE(player, MOVE_EMBARGO); }
        TURN { MOVE(opponent, MOVE_BATON_PASS); SEND_OUT(opponent, 1); }
        TURN { MOVE(opponent, MOVE_CELEBRATE, megaEvolve: TRUE); }
    } SCENE {
        // Turn 1
        MESSAGE("Wobbuffet used Embargo!");
        MESSAGE("Foe Wobbuffet can't use items anymore!");
        // Turn 2
        MESSAGE("Foe Wobbuffet used Baton Pass!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BATON_PASS, opponent);
        MESSAGE("2 sent out Charizard!");
        // Turn 3
        MESSAGE("Foe Charizard's CharizarditeY is reacting to 2's Mega Ring!");
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_MEGA_EVOLUTION, opponent);
        MESSAGE("Foe Charizard has Mega Evolved into Mega Charizard!");
    }
}

SINGLE_BATTLE_TEST("Embargo doesn't prevent Primal Reversion")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_GROUDON) { Item(ITEM_RED_ORB); };
    } WHEN {
        TURN { MOVE(player, MOVE_EMBARGO); }
        TURN { MOVE(opponent, MOVE_BATON_PASS); SEND_OUT(opponent, 1); }
        TURN { MOVE(opponent, MOVE_FLING); }
    } SCENE {
        // Turn 1
        MESSAGE("Wobbuffet used Embargo!");
        MESSAGE("Foe Wobbuffet can't use items anymore!");
        // Turn 2
        MESSAGE("Foe Wobbuffet used Baton Pass!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BATON_PASS, opponent);
        MESSAGE("2 sent out Groudon!");
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_PRIMAL_REVERSION, opponent);
        MESSAGE("Foe Groudon's Primal Reversion! It reverted to its primal form!");
        ABILITY_POPUP(opponent);
        // Turn 3
        MESSAGE("Foe Groudon used Fling!");
        MESSAGE("But it failed!");
    }
}

SINGLE_BATTLE_TEST("Embargo lets the holder activate a Z-Move")  /* BATTLE_ITEM_CHECKS POWERED_MOVE_RULES */
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_EEVEE) { Item(ITEM_NORMALIUM_Z); }
    } WHEN {
        TURN { MOVE(player, MOVE_EMBARGO); }
        TURN { MOVE(opponent, MOVE_SPLASH, zMove: TRUE); }
    } THEN {
        EXPECT(gStatuses3[B_POSITION_OPPONENT_LEFT] & STATUS3_EMBARGO);
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 3);
    }
}

SINGLE_BATTLE_TEST("Embargo leaves Amulet Coin prize money doubled")  /* BATTLE_ITEM_CHECKS */
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Item(ITEM_AMULET_COIN); }
        OPPONENT(SPECIES_EEVEE);
    } WHEN {
        TURN { MOVE(opponent, MOVE_EMBARGO); }
    } THEN {
        EXPECT(gStatuses3[B_POSITION_PLAYER_LEFT] & STATUS3_EMBARGO);
        EXPECT_EQ((u32)gBattleStruct->moneyMultiplier, 2);
    }
}
