#include "global.h"
#include "test/battle.h"
#include "battle_util.h"
#include "battle_main.h"
#include "battle_z_move.h"
#include "item.h"
#include "event_data.h"
#include "rogue_controller.h"
#include "constants/form_change_types.h"

SINGLE_BATTLE_TEST("Kleen Tidy Up boosts the user even with Sticky Web only on the opposing side")  /* TIDY_UP_CLEANUP */
{
    GIVEN {
        PLAYER(SPECIES_MAUSHOLD);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_STICKY_WEB); }
        TURN { MOVE(player, MOVE_TIDY_UP); }
    } THEN {
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponent->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
        EXPECT(!(gSideStatuses[B_SIDE_OPPONENT] & SIDE_STATUS_STICKY_WEB));
        EXPECT_EQ(gSideTimers[B_SIDE_OPPONENT].stickyWebAmount, 0);
    }
}

DOUBLE_BATTLE_TEST("Kleen Tidy Up preserves a right-side user while clearing both teams and a substitute")  /* TIDY_UP_CLEANUP */
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_STEALTH_ROCK); MOVE(opponentLeft, MOVE_SPIKES); MOVE(playerRight, MOVE_SUBSTITUTE); }
        TURN { MOVE(opponentRight, MOVE_TIDY_UP); }
    } THEN {
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponentRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
        EXPECT(!(playerRight->status2 & STATUS2_SUBSTITUTE));
        EXPECT(!(gSideStatuses[B_SIDE_PLAYER] & SIDE_STATUS_SPIKES));
        EXPECT(!(gSideStatuses[B_SIDE_OPPONENT] & SIDE_STATUS_STEALTH_ROCK));
    }
}

SINGLE_BATTLE_TEST("Kleen Substitute HP cost does not pop Miraidon's Air Balloon")  /* HIT_ITEM_TRIGGERS */
{
    GIVEN {
        PLAYER(SPECIES_MIRAIDON) { Item(ITEM_AIR_BALLOON); }
        OPPONENT(SPECIES_DONPHAN);
    } WHEN {
        TURN { MOVE(player, MOVE_SUBSTITUTE); }
        TURN { MOVE(opponent, MOVE_EARTHQUAKE); }
    } THEN {
        EXPECT(player->status2 & STATUS2_SUBSTITUTE);
        EXPECT_EQ(player->item, ITEM_AIR_BALLOON);
    }
}

SINGLE_BATTLE_TEST("Kleen Mega Gengar retains its hit-time traits when reverting on a knockout")
{
    GIVEN {
        PLAYER(SPECIES_GENGAR) { Item(ITEM_GENGARITE); HP(1); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE, megaEvolve: TRUE); MOVE(opponent, MOVE_PSYCHIC); }
    } SCENE {
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_MEGA_EVOLUTION, player);
        NOT ABILITY_POPUP(player, ABILITY_CURSED_BODY);
    } THEN {
        EXPECT_EQ(player->hp, 0);
        EXPECT_EQ(player->species, SPECIES_GENGAR);
        EXPECT_NE(player->ability, ABILITY_CURSED_BODY);
        EXPECT(!BattlerHasTrait(B_POSITION_PLAYER_LEFT, ABILITY_CURSED_BODY));
    }
}

WILD_BATTLE_TEST("Kleen a wild catch cannot copy an item Rogue will restore")  /* CAPTURE_ITEM_OWNERSHIP */
{
    u32 move;
    PARAMETRIZE { move = MOVE_SWITCHEROO; }
    PARAMETRIZE { move = MOVE_TRICK; }
    PARAMETRIZE { move = MOVE_BESTOW; }
    GIVEN {
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        PLAYER(SPECIES_WOBBUFFET) { Item(ITEM_FLAME_ORB); }
        OPPONENT(SPECIES_IRON_VALIANT);
    } WHEN {
        TURN { MOVE(player, move); }
        TURN { USE_ITEM(player, ITEM_MASTER_BALL); }
    } THEN {
        EXPECT_EQ(gPlayerPartyCount, 2);
        EXPECT(Rogue_IsRunActive());
        EXPECT_EQ((u32)gBattleStruct->itemLost[0].originalItem, ITEM_FLAME_ORB);
        EXPECT_EQ((u32)gBattleStruct->itemLost[0].playerHasRestorableItem, FALSE);
        EXPECT_EQ((u32)gBattleStruct->itemLost[0].foeHasRestorableItem, FALSE);
        // The battle runner skips the overworld callbacks. Supply the pre-battle
        // snapshot and run the actual wild-battle restoration before counting.
        gRogueRun.partyHeldItems[0] = ITEM_FLAME_ORB;
        gRogueRun.partyHeldItems[1] = ITEM_NONE;
        Rogue_Battle_EndWildBattle();
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HELD_ITEM, NULL), ITEM_FLAME_ORB);
        EXPECT_EQ(GetMonData(&gPlayerParty[1], MON_DATA_SPECIES, NULL), SPECIES_IRON_VALIANT);
        EXPECT_EQ(GetMonData(&gPlayerParty[1], MON_DATA_HELD_ITEM, NULL), ITEM_NONE);
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    }
}

SINGLE_BATTLE_TEST("Kleen Mega Gengar has Shadow Tag at faint resolution even with an active innate")  /* DUAL_ABILITY_LOGIC */
{
    GIVEN {
        PLAYER(SPECIES_GENGAR) { Item(ITEM_GENGARITE); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE, megaEvolve: TRUE); }
    } THEN {
        EXPECT_EQ(player->species, SPECIES_GENGAR_MEGA);
        EXPECT_EQ(player->ability, ABILITY_SHADOW_TAG);
        player->innate = ABILITY_ADAPTABILITY;
        player->hp = 0;
        SetMonData(&gPlayerParty[0], MON_DATA_HP, &player->hp);
        EXPECT(TryBattleFormChange(B_POSITION_PLAYER_LEFT, FORM_CHANGE_FAINT));
        EXPECT_EQ(player->species, SPECIES_GENGAR);
        EXPECT_EQ(player->ability, ABILITY_SHADOW_TAG);
        EXPECT_EQ(player->innate, ABILITY_ADAPTABILITY);
        EXPECT(!BattlerHasTrait(B_POSITION_PLAYER_LEFT, ABILITY_CURSED_BODY));
    }
}

WILD_BATTLE_TEST("Kleen a wild Pokemon retains its own item including after two exchanges")  /* CAPTURE_ITEM_OWNERSHIP */
{
    bool32 swap;
    PARAMETRIZE { swap = FALSE; }
    PARAMETRIZE { swap = TRUE; }
    GIVEN {
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        PLAYER(SPECIES_WOBBUFFET) { Item(ITEM_FLAME_ORB); }
        OPPONENT(SPECIES_IRON_VALIANT) { Item(swap ? ITEM_LEFTOVERS : ITEM_FLAME_ORB); }
    } WHEN {
        if (swap)
        {
            TURN { MOVE(player, MOVE_SWITCHEROO); }
            TURN { MOVE(player, MOVE_SWITCHEROO); }
        }
        TURN { USE_ITEM(player, ITEM_MASTER_BALL); }
    } THEN {
        EXPECT_EQ(gPlayerPartyCount, 2);
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HELD_ITEM, NULL), ITEM_FLAME_ORB);
        EXPECT_EQ(GetMonData(&gPlayerParty[1], MON_DATA_HELD_ITEM, NULL), swap ? ITEM_LEFTOVERS : ITEM_FLAME_ORB);
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    }
}

SINGLE_BATTLE_TEST("Kleen Defiant on Annihilape responds to Rock Tomb on the switch into Unnerve")  /* DROP_REACTIONS */
{
    bool32 innate;  /* DUAL_ABILITY_LOGIC */
    PARAMETRIZE { innate = FALSE; }
    PARAMETRIZE { innate = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_ANNIHILAPE) {
            Item(ITEM_AMULET_COIN);
            Ability(innate ? ABILITY_VITAL_SPIRIT : ABILITY_DEFIANT);
            if (innate) Innate(ABILITY_DEFIANT);
        }
        OPPONENT(SPECIES_AERODACTYL) { Ability(ABILITY_UNNERVE); }
    } WHEN {
        TURN { SWITCH(player, 1); MOVE(opponent, MOVE_ROCK_TOMB); }
    } SCENE {
        MESSAGE("Annihilape's Speed fell!");
        ABILITY_POPUP(player, ABILITY_DEFIANT);
        MESSAGE("Annihilape's Attack sharply rose!");
    } THEN {
        EXPECT_EQ(player->species, SPECIES_ANNIHILAPE);
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
    }
}

SINGLE_BATTLE_TEST("Kleen Max and Z attacks discard positive and negative base priority")
{
    bool32 maxMove, slow;
    PARAMETRIZE { maxMove = TRUE;  slow = TRUE; }
    PARAMETRIZE { maxMove = TRUE;  slow = FALSE; }
    PARAMETRIZE { maxMove = FALSE; slow = TRUE; }
    PARAMETRIZE { maxMove = FALSE; slow = FALSE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) {
            Speed(slow ? 20 : 200);
            if (!maxMove) Item(slow ? ITEM_NORMALIUM_Z : ITEM_FIGHTINIUM_Z);
        }
    } WHEN {
        TURN {
            MOVE(opponent, slow ? MOVE_QUICK_ATTACK : MOVE_VITAL_THROW, dynamax: maxMove, zMove: !maxMove);
            MOVE(player, MOVE_TACKLE);
        }
    } SCENE {
        if (slow) {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
            HP_BAR(opponent);
            HP_BAR(player);
        } else {
            HP_BAR(player);
            ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
            HP_BAR(opponent);
        }
    } THEN {
        EXPECT_EQ(gBattleResults.lastUsedMoveOpponent, maxMove
            ? (slow ? MOVE_QUICK_ATTACK : MOVE_VITAL_THROW)
            : (slow ? MOVE_BREAKNECK_BLITZ : MOVE_ALL_OUT_PUMMELING));
    }
}

SINGLE_BATTLE_TEST("Kleen normal and Z-Baby-Doll Eyes both keep their positive priority")  /* POWERED_MOVE_RULES */
{
    bool32 z;
    PARAMETRIZE { z = TRUE; }
    PARAMETRIZE { z = FALSE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_EEVEE) { Speed(20); Item(ITEM_FAIRIUM_Z); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_BABY_DOLL_EYES, zMove: z); MOVE(player, MOVE_TACKLE); }
    } SCENE {
        // Kleen | Z-status still uses Baby-Doll Eyes. The generic Fairy
        // attack's neutral priority only applies to damaging base moves.
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BABY_DOLL_EYES, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
    } THEN {
        EXPECT_EQ(gBattleStruct->zmove.used[1], z);
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 1);
    }
}

SINGLE_BATTLE_TEST("Kleen Max Guard has its own priority even when converted from Splash")  /* POWERED_MOVE_RULES */
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(20); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SPLASH, dynamax: TRUE); MOVE(player, MOVE_QUICK_ATTACK); }
    } SCENE {
        MESSAGE("Foe Wobbuffet used Max Guard!");
        MESSAGE("Wobbuffet used Quick Attack!");
        NOT HP_BAR(opponent);
    } THEN {
        EXPECT_EQ(opponent->hp, opponent->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Kleen a pending Alolan Raichu Z-Move cannot follow its slot to Charizard")  /* POWERED_MOVE_RULES */
{
    GIVEN {
        PLAYER(SPECIES_CHARIZARD) { Moves(MOVE_HEAT_WAVE, MOVE_CELEBRATE); }
        PLAYER(SPECIES_RAICHU_ALOLAN) { Item(ITEM_ALORAICHIUM_Z); Moves(MOVE_THUNDERBOLT, MOVE_CELEBRATE); }
        OPPONENT(SPECIES_GLACEON);
        OPPONENT(SPECIES_CLEFABLE);
    } WHEN {
        TURN { MOVE(playerRight, MOVE_CELEBRATE); }
    } THEN {
        // Recorded commands skip the UI. Reproduce the queued state between
        // choosing Thunderbolt and confirming a target, then run switch cleanup.
        u32 slot = playerRight - gBattleMons;
        UpdateBagItemsPointers();
        EXPECT(AddBagItem(ITEM_Z_POWER_RING, 1));
        EXPECT(IsViableZMove(slot, playerRight->moves[0]));
        QueueZMove(slot, playerRight->moves[0]);
        EXPECT_EQ(gBattleStruct->zmove.toBeUsed[slot], MOVE_STOKED_SPARKSURFER);
        gBattleStruct->zmove.used[B_POSITION_OPPONENT_LEFT] = TRUE;
        *playerRight = *playerLeft;
        SwitchInClearSetData(slot);
        EXPECT_EQ(playerRight->moves[0], MOVE_HEAT_WAVE);
        EXPECT_EQ(gBattleStruct->zmove.toBeUsed[slot], MOVE_NONE);
        EXPECT_EQ(gBattleStruct->zmove.baseMoves[slot], MOVE_NONE);
        EXPECT(!gBattleStruct->zmove.used[slot]);
        EXPECT(gBattleStruct->zmove.used[B_POSITION_OPPONENT_LEFT]);
        // A stale menu preview cannot be committed for a different Pokémon.
        QueueZMove(slot, playerRight->moves[0]);
        EXPECT_EQ(gBattleStruct->zmove.toBeUsed[slot], MOVE_NONE);
    }
}

DOUBLE_BATTLE_TEST("Kleen Charizard uses Heat Wave in Alolan Raichu's Thunderbolt slot after switching")
{
    GIVEN {
        PLAYER(SPECIES_SLOWBRO);
        PLAYER(SPECIES_RAICHU_ALOLAN) { Item(ITEM_ALORAICHIUM_Z); Moves(MOVE_THUNDERBOLT); }
        PLAYER(SPECIES_CHARIZARD) { Moves(MOVE_HEAT_WAVE); }
        OPPONENT(SPECIES_GLACEON);
        OPPONENT(SPECIES_CLEFABLE);
    } WHEN {
        TURN { SWITCH(playerRight, 2); }
        TURN { MOVE(playerRight, MOVE_HEAT_WAVE); }
    } SCENE {
        MESSAGE("Charizard used Heat Wave!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_HEAT_WAVE, playerRight);
    } THEN {
        EXPECT_LT(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT_LT(opponentRight->hp, opponentRight->maxHP);
        EXPECT(!gBattleStruct->zmove.used[B_POSITION_PLAYER_RIGHT]);
    }
}
