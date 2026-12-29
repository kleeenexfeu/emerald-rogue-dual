#include "global.h"
#include "test/battle.h"
#include "item.h"

// Kleen | The runner observes real HP commands when the controllers start.
// Compare every recipient's mask, so moving only the messages cannot pass.
static void ExpectConcurrentBars(u32 mask)
{
    u32 battler;
    for (battler = 0; battler < MAX_BATTLERS_COUNT; battler++)
        if (mask & gBitTable[battler])
            EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[battler], mask);
}

#define BOTH_FOES (gBitTable[B_POSITION_OPPONENT_LEFT] | gBitTable[B_POSITION_OPPONENT_RIGHT])
#define FOES_AND_PARTNER (BOTH_FOES | gBitTable[B_POSITION_PLAYER_RIGHT])

DOUBLE_BATTLE_TEST("Kleen spread Earthquake starts all three HP bars together from every position")
{
    u32 attacker;
    PARAMETRIZE { attacker = B_POSITION_PLAYER_LEFT; }
    PARAMETRIZE { attacker = B_POSITION_PLAYER_RIGHT; }
    PARAMETRIZE { attacker = B_POSITION_OPPONENT_LEFT; }
    PARAMETRIZE { attacker = B_POSITION_OPPONENT_RIGHT; }

    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(&gBattleMons[attacker], MOVE_EARTHQUAKE); }
    } THEN {
        u32 battler;
        ExpectConcurrentBars((gBitTable[MAX_BATTLERS_COUNT] - 1) ^ gBitTable[attacker]);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[attacker], 0);
        EXPECT_EQ(gBattleMons[attacker].hp, gBattleMons[attacker].maxHP);
        for (battler = 0; battler < MAX_BATTLERS_COUNT; battler++)
            if (battler != attacker)
                EXPECT_LT(gBattleMons[battler].hp, gBattleMons[battler].maxHP);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Earthquake groups weak foes separately from the resistant partner")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Attack(50); }
        PLAYER(SPECIES_CHIKORITA);
        OPPONENT(SPECIES_PIKACHU);
        OPPONENT(SPECIES_CHARMANDER);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_EARTHQUAKE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_EARTHQUAKE, playerLeft);
        HP_BAR(opponentLeft);
        HP_BAR(playerRight);
        HP_BAR(opponentRight);
        MESSAGE("Super effective on Pikachu and Charmander!");
        MESSAGE("Not very effective on Chikorita.");
        NONE_OF {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_EARTHQUAKE, playerLeft);
            MESSAGE("It's super effective!");
            MESSAGE("It's not very effective…");
        }
    } THEN {
        ExpectConcurrentBars(FOES_AND_PARTNER);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread simultaneous knockouts keep each Moxie boost and actual Shell Bell damage")
{
    bool32 innate;
    PARAMETRIZE { innate = FALSE; }
    PARAMETRIZE { innate = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            MaxHP(240); HP(100); Attack(500); Item(ITEM_SHELL_BELL);
            if (innate) Innate(ABILITY_MOXIE);
            else Ability(ABILITY_MOXIE);
        }
        PLAYER(SPECIES_WYNAUT) { HP(9); }
        OPPONENT(SPECIES_ABRA) { HP(8); }
        OPPONENT(SPECIES_KADABRA) { HP(15); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_EARTHQUAKE);
            SEND_OUT(opponentLeft, 2);
            SEND_OUT(opponentRight, 3);
        }
    } SCENE {
        HP_BAR(opponentLeft, damage: 8);
        HP_BAR(playerRight, damage: 9);
        HP_BAR(opponentRight, damage: 15);
        MESSAGE("Abra, Wynaut and Kadabra fainted!");
        ABILITY_POPUP(playerLeft, ABILITY_MOXIE);
        MESSAGE("Wobbuffet's Attack drastically rose!");
        HP_BAR(playerLeft, damage: -4);
        NOT HP_BAR(playerLeft);
    } THEN {
        ExpectConcurrentBars(FOES_AND_PARTNER);
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 3);
        EXPECT_EQ(playerLeft->hp, 104);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Moxie cannot increase the same move's damage to a later target", s16 damage)
{
    bool32 knockout;
    PARAMETRIZE { knockout = FALSE; }
    PARAMETRIZE { knockout = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_MOXIE); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { if (knockout) HP(1); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_EARTHQUAKE); }
    } SCENE {
        HP_BAR(opponentRight, captureDamage: &results[i].damage);
    } THEN {
        ExpectConcurrentBars(FOES_AND_PARTNER);
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + knockout);
    } FINALLY {
        EXPECT_EQ(results[0].damage, results[1].damage);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Rough Skin and Rocky Helmet each trigger for all three contacts")
{
    bool32 pads;
    PARAMETRIZE { pads = FALSE; }
    PARAMETRIZE { pads = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(240); HP(240); if (pads) Item(ITEM_PROTECTIVE_PADS); }
        PLAYER(SPECIES_CARVANHA) { Ability(ABILITY_ROUGH_SKIN); Item(ITEM_ROCKY_HELMET); }
        OPPONENT(SPECIES_CARVANHA) { Ability(ABILITY_ROUGH_SKIN); Item(ITEM_ROCKY_HELMET); }
        OPPONENT(SPECIES_WOBBUFFET) { Innate(ABILITY_ROUGH_SKIN); Item(ITEM_ROCKY_HELMET); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_BRUTAL_SWING); }
    } SCENE {
        HP_BAR(opponentLeft);
        HP_BAR(playerRight);
        HP_BAR(opponentRight);
        if (!pads) {
            ABILITY_POPUP(opponentRight, ABILITY_ROUGH_SKIN);
        } else {
            NOT HP_BAR(playerLeft);
        }
    } THEN {
        ExpectConcurrentBars(FOES_AND_PARTNER);
        EXPECT_EQ(playerLeft->hp, pads ? 240 : 240 - 3 * (30 + 40));
    }
}

DOUBLE_BATTLE_TEST("Kleen spread a lethal contact reaction cannot cancel other hits or damage a replacement")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { HP(1); }
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_ABRA);
        OPPONENT(SPECIES_CARVANHA) { Ability(ABILITY_ROUGH_SKIN); }
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_ROCKY_HELMET); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_BRUTAL_SWING); SEND_OUT(playerLeft, 2); }
    } SCENE {
        HP_BAR(opponentLeft);
        HP_BAR(playerRight);
        HP_BAR(opponentRight);
        HP_BAR(playerLeft, hp: 0);
        NOT HP_BAR(playerLeft);
    } THEN {
        ExpectConcurrentBars(FOES_AND_PARTNER);
        EXPECT_LT(playerRight->hp, playerRight->maxHP);
        EXPECT_LT(opponentRight->hp, opponentRight->maxHP);
        EXPECT_EQ(playerLeft->species, SPECIES_ABRA);
        EXPECT_EQ(playerLeft->hp, playerLeft->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Innards Out and Aftermath use the right targets and respect Damp")
{
    bool32 damp;
    PARAMETRIZE { damp = FALSE; }
    PARAMETRIZE { damp = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(240); HP(240); Attack(300); }
        PLAYER(SPECIES_WOBBUFFET) { Defense(1000); if (damp) Ability(ABILITY_DAMP); }
        OPPONENT(SPECIES_PYUKUMUKU) { Ability(ABILITY_INNARDS_OUT); HP(7); }
        OPPONENT(SPECIES_DRIFBLIM) { Ability(ABILITY_AFTERMATH); HP(11); }
        OPPONENT(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_BRUTAL_SWING);
            SEND_OUT(opponentLeft, 2);
            SEND_OUT(opponentRight, 3);
        }
    } SCENE {
        HP_BAR(opponentLeft, damage: 7);
        HP_BAR(playerRight);
        HP_BAR(opponentRight, damage: 11);
        ABILITY_POPUP(opponentLeft, ABILITY_INNARDS_OUT);
        HP_BAR(playerLeft, damage: 7);
    } THEN {
        ExpectConcurrentBars(FOES_AND_PARTNER);
        EXPECT_EQ(playerLeft->hp, 240 - 7 - (damp ? 0 : 60));
    }
}

DOUBLE_BATTLE_TEST("Kleen spread only the fastest surviving Red Card holder switches the attacker")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(3); Item(ITEM_RED_CARD); }
        PLAYER(SPECIES_WYNAUT) { Speed(4); Item(ITEM_RED_CARD); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(5); }
        OPPONENT(SPECIES_WYNAUT) { Speed(2); }
        OPPONENT(SPECIES_ABRA) { Speed(1); }
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_HYPER_VOICE); }
    } SCENE {
        HP_BAR(playerLeft);
        HP_BAR(playerRight);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, playerRight);
        MESSAGE("Foe Abra was dragged out!");
    } THEN {
        ExpectConcurrentBars(gBitTable[B_POSITION_PLAYER_LEFT] | gBitTable[B_POSITION_PLAYER_RIGHT]);
        EXPECT_EQ(playerLeft->item, ITEM_RED_CARD);
        EXPECT_EQ(playerRight->item, ITEM_NONE);
        EXPECT_EQ(opponentLeft->species, SPECIES_ABRA);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Effect Spore checks contact even when several holders are hit")
{
    bool32 guarded;
    PARAMETRIZE { guarded = FALSE; }
    PARAMETRIZE { guarded = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { if (guarded) Ability(ABILITY_OVERCOAT); }
        PLAYER(SPECIES_PARAS) { Ability(ABILITY_EFFECT_SPORE); }
        OPPONENT(SPECIES_PARAS) { Ability(ABILITY_EFFECT_SPORE); }
        OPPONENT(SPECIES_PARAS) { Ability(ABILITY_EFFECT_SPORE); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_BRUTAL_SWING, WITH_RNG(RNG_EFFECT_SPORE, 0)); }
    } THEN {
        ExpectConcurrentBars(FOES_AND_PARTNER);
        EXPECT_EQ(playerLeft->status1, guarded ? STATUS1_NONE : STATUS1_POISON);
        EXPECT_EQ(playerRight->status1, STATUS1_NONE);
        EXPECT_EQ(opponentLeft->status1, STATUS1_NONE);
        EXPECT_EQ(opponentRight->status1, STATUS1_NONE);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Protect and Levitate exclude only the protected or immune target")
{
    bool32 protect;
    PARAMETRIZE { protect = FALSE; }
    PARAMETRIZE { protect = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { if (!protect) Innate(ABILITY_LEVITATE); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {
            if (protect) MOVE(opponentLeft, MOVE_PROTECT);
            MOVE(playerLeft, MOVE_EARTHQUAKE);
        }
    } THEN {
        ExpectConcurrentBars(gBitTable[B_POSITION_PLAYER_RIGHT] | gBitTable[B_POSITION_OPPONENT_RIGHT]);
        EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[B_POSITION_OPPONENT_LEFT], 0);
        EXPECT_LT(playerRight->hp, playerRight->maxHP);
        EXPECT_LT(opponentRight->hp, opponentRight->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread a miss cannot cancel No Guard on another slot or leak to the next turn")
{
    bool32 left;
    PARAMETRIZE { left = FALSE; }
    PARAMETRIZE { left = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { if (left) Ability(ABILITY_NO_GUARD); }
        OPPONENT(SPECIES_WOBBUFFET) { if (!left) Ability(ABILITY_NO_GUARD); }
    } WHEN {
        TURN { MOVE(playerRight, MOVE_ROCK_SLIDE, hit: FALSE); }
        TURN { MOVE(playerRight, MOVE_ROCK_SLIDE); }
    } THEN {
        u32 hit = left ? B_POSITION_OPPONENT_LEFT : B_POSITION_OPPONENT_RIGHT;
        u32 missed = left ? B_POSITION_OPPONENT_RIGHT : B_POSITION_OPPONENT_LEFT;
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[hit], gBitTable[hit]);
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[missed], BOTH_FOES);
        EXPECT_LT(gBattleMons[hit].hp, gBattleMons[missed].hp);
        EXPECT_EQ(playerLeft->hp, playerLeft->maxHP);
    }
}

SINGLE_BATTLE_TEST("Kleen spread Earthquake in singles keeps the ordinary effectiveness text")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_PIKACHU);
    } WHEN {
        TURN { MOVE(player, MOVE_EARTHQUAKE); }
    } SCENE {
        HP_BAR(opponent);
        MESSAGE("It's super effective!");
    } THEN {
        ExpectConcurrentBars(gBitTable[B_POSITION_OPPONENT_LEFT]);
    }
}

// Kleen | Sweep actual move data, including the custom attacks, alternative
// battle scripts and the Z-only spread entry. Psychic recipients have no
// natural type immunities and give Synchronoise a shared type.
DOUBLE_BATTLE_TEST("Kleen spread every damaging spread move starts all intended HP bars together")
{
    u32 id, move = MOVE_NONE;
    for (id = 1; id < MOVES_COUNT_ALL; ++id)
    {
        if (gBattleMoves[id].power && gBattleMoves[id].split != SPLIT_STATUS
            && (gBattleMoves[id].target == MOVE_TARGET_BOTH || gBattleMoves[id].target == MOVE_TARGET_FOES_AND_ALLY))
            PARAMETRIZE { move = id; }
    }

    GIVEN {
        if (move == MOVE_CLANGOROUS_SOULBLAZE) {
            UpdateBagItemsPointers();
            if (!CheckBagHasItem(ITEM_Z_POWER_RING, 1))
                EXPECT(AddBagItem(ITEM_Z_POWER_RING, 1));
        }
        PLAYER(move == MOVE_CLANGOROUS_SOULBLAZE ? SPECIES_KOMMO_O : SPECIES_WOBBUFFET) {
            if (move == MOVE_CLANGOROUS_SOULBLAZE) Item(ITEM_KOMMONIUM_Z);
            if (move == MOVE_RAZOR_WIND) Item(ITEM_POWER_HERB);
        }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {
            if (move == MOVE_CLANGOROUS_SOULBLAZE)
                MOVE(playerLeft, MOVE_CLANGING_SCALES, zMove: TRUE);
            else
                MOVE(playerLeft, move);
            if (move == MOVE_SHELL_TRAP)
                MOVE(opponentLeft, MOVE_TACKLE, target: playerLeft);
        }
    } THEN {
        u32 expected = gBattleMoves[move].target == MOVE_TARGET_BOTH ? BOTH_FOES : FOES_AND_PARTNER;
        for (id = 1; id < MAX_BATTLERS_COUNT; ++id)
        {
            u32 observed = gBattleTestRunnerState->data.firstHpBarMask[id];
            if (observed != ((expected & gBitTable[id]) ? expected : 0))
                Test_ExitWithResult(TEST_RESULT_FAIL, "%S slot %d HP mask %d, expected recipients %d", gMoveNames[move], id, observed, expected);
        }
        if (move == MOVE_CLANGOROUS_SOULBLAZE)
            EXPECT(gBattleStruct->zmove.used[B_POSITION_PLAYER_LEFT]);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread critical hits exclude a partner with Battle Armor")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Attack(50); }
        PLAYER(SPECIES_WYNAUT) { Ability(ABILITY_BATTLE_ARMOR); }
        OPPONENT(SPECIES_ABRA);
        OPPONENT(SPECIES_KADABRA);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_EARTHQUAKE, criticalHit: TRUE); }
    } SCENE {
        HP_BAR(opponentLeft);
        HP_BAR(playerRight);
        HP_BAR(opponentRight);
        MESSAGE("A critical hit on Abra and Kadabra!");
        NOT MESSAGE("A critical hit!");
    } THEN {
        ExpectConcurrentBars(FOES_AND_PARTNER);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Substitute shields only its owner from damage and contact reactions")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Attack(50); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) {
            MaxHP(400); HP(400);
            Ability(ABILITY_ROUGH_SKIN); Item(ITEM_ROCKY_HELMET);
        }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_SUBSTITUTE); }
        TURN { MOVE(playerLeft, MOVE_BRUTAL_SWING); }
    } SCENE {
        HP_BAR(opponentLeft, damage: 100);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BRUTAL_SWING, playerLeft);
        NONE_OF {
            HP_BAR(opponentLeft);
            HP_BAR(playerLeft);
            ABILITY_POPUP(opponentLeft, ABILITY_ROUGH_SKIN);
        }
    } THEN {
        ExpectConcurrentBars(gBitTable[B_POSITION_PLAYER_RIGHT] | gBitTable[B_POSITION_OPPONENT_RIGHT]);
        EXPECT_EQ(opponentLeft->hp, 300);
        EXPECT_LT(gDisableStructs[B_POSITION_OPPONENT_LEFT].substituteHP, 100);
        EXPECT_GT(gDisableStructs[B_POSITION_OPPONENT_LEFT].substituteHP, 0);
        EXPECT_EQ(playerLeft->hp, playerLeft->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread an empty opposing slot leaves the partner and remaining foe synchronized")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { HP(1); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_TACKLE, target: opponentLeft); }
        TURN { MOVE(playerLeft, MOVE_EARTHQUAKE); }
    } THEN {
        ExpectConcurrentBars(gBitTable[B_POSITION_PLAYER_RIGHT] | gBitTable[B_POSITION_OPPONENT_RIGHT]);
        EXPECT_EQ(opponentLeft->hp, 0);
        EXPECT_LT(playerRight->hp, playerRight->maxHP);
        EXPECT_LT(opponentRight->hp, opponentRight->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Sturdy and Focus Sash save only their own holders")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Attack(500); }
        PLAYER(SPECIES_WYNAUT) { MaxHP(50); HP(50); }
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(50); HP(50); Ability(ABILITY_STURDY); }
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(50); HP(50); Item(ITEM_FOCUS_SASH); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_EARTHQUAKE); }
    } SCENE {
        HP_BAR(opponentLeft, hp: 1);
        HP_BAR(playerRight, hp: 0);
        HP_BAR(opponentRight, hp: 1);
    } THEN {
        ExpectConcurrentBars(FOES_AND_PARTNER);
        EXPECT_EQ(opponentLeft->hp, 1);
        EXPECT_EQ(opponentRight->hp, 1);
        EXPECT_EQ(opponentRight->item, ITEM_NONE);
        EXPECT_EQ(playerRight->hp, 0);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread retaliation precedes Rocky Helmet and only a surviving attacker gains Moxie")
{
    bool32 survive;
    PARAMETRIZE { survive = TRUE; }
    PARAMETRIZE { survive = FALSE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(240); HP(survive ? 240 : 160); Ability(ABILITY_MOXIE); }
        PLAYER(SPECIES_CARVANHA) { Ability(ABILITY_ROUGH_SKIN); }
        OPPONENT(SPECIES_FERROSEED) { Ability(ABILITY_IRON_BARBS); Item(ITEM_ROCKY_HELMET); }
        OPPONENT(SPECIES_DRIFBLIM) { Ability(ABILITY_AFTERMATH); HP(1); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_BRUTAL_SWING); }
    } SCENE {
        HP_BAR(opponentLeft);
        HP_BAR(playerRight);
        HP_BAR(opponentRight, damage: 1);

        // Kleen | Even the KO'd defender gets a retaliation before the
        // surviving holder's Helmet. The last 40 HP can deny the boost.
        ABILITY_POPUP(playerRight, ABILITY_ROUGH_SKIN);
        HP_BAR(playerLeft, damage: 30);
        ABILITY_POPUP(opponentLeft, ABILITY_IRON_BARBS);
        HP_BAR(playerLeft, damage: 30);
        ABILITY_POPUP(opponentRight, ABILITY_AFTERMATH);
        HP_BAR(playerLeft, damage: 60);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponentLeft);
        HP_BAR(playerLeft, damage: 40);
        if (survive) {
            ABILITY_POPUP(playerLeft, ABILITY_MOXIE);
        } else {
            NOT ABILITY_POPUP(playerLeft, ABILITY_MOXIE);
        }
    } THEN {
        ExpectConcurrentBars(FOES_AND_PARTNER);
        EXPECT_EQ(playerLeft->hp, survive ? 80 : 0);
        if (survive)
            EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Ice Face blocks the entire HP command and Disguise gets only its form-change cost")
{
    s16 disguiseCost;
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_EISCUE_ICE_FACE) { Ability(ABILITY_ICE_FACE); }
        OPPONENT(SPECIES_MIMIKYU_DISGUISED) { Ability(ABILITY_DISGUISE); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_EARTHQUAKE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_EARTHQUAKE, playerLeft);
        HP_BAR(playerRight);
        NOT HP_BAR(opponentRight);
        ABILITY_POPUP(opponentRight, ABILITY_DISGUISE);
        HP_BAR(opponentRight, captureDamage: &disguiseCost);
        NONE_OF {
            HP_BAR(opponentRight);
            HP_BAR(opponentLeft);
        }
    } THEN {
        EXPECT_EQ(gBattleTestRunnerState->data.firstHpBarMask[B_POSITION_OPPONENT_LEFT], 0);
        ExpectConcurrentBars(gBitTable[B_POSITION_PLAYER_RIGHT]);
        ExpectConcurrentBars(gBitTable[B_POSITION_OPPONENT_RIGHT]);
        EXPECT_EQ(opponentLeft->species, SPECIES_EISCUE_NOICE_FACE);
        EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT_EQ(opponentRight->species, SPECIES_MIMIKYU_BUSTED);
        EXPECT_EQ(disguiseCost, opponentRight->maxHP / 8);
        EXPECT_EQ(opponentRight->hp, opponentRight->maxHP - disguiseCost);
    }
}

DOUBLE_BATTLE_TEST("Kleen spread Beast Boost and Grim Neigh credit both KOs in either trait slot")
{
    bool32 swap;
    u32 start;
    PARAMETRIZE { swap = FALSE; start = 0; }
    PARAMETRIZE { swap = TRUE;  start = 0; }
    PARAMETRIZE { swap = FALSE; start = 5; }
    PARAMETRIZE { swap = TRUE;  start = 6; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            Ability(swap ? ABILITY_GRIM_NEIGH : ABILITY_BEAST_BOOST);
            Innate(swap ? ABILITY_BEAST_BOOST : ABILITY_GRIM_NEIGH);
            Attack(500);
        }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_ABRA) { HP(1); }
        OPPONENT(SPECIES_KADABRA) { HP(1); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        // Kleen | Start at +5 to limit both gains to one stage, then +6
        // to verify that two KOs cannot force a popup at the cap.
        u32 turn;
        for (turn = 0; turn < start; turn++) {
            TURN { MOVE(playerLeft, MOVE_WORK_UP); }
        }
        TURN {
            MOVE(playerLeft, MOVE_HYPER_VOICE);
            SEND_OUT(opponentLeft, 2);
            SEND_OUT(opponentRight, 3);
        }
    } SCENE {
        MESSAGE("Abra and Kadabra fainted!");
        if (start < 6) {
            ABILITY_POPUP(playerLeft, ABILITY_BEAST_BOOST);
            if (start) MESSAGE("Wobbuffet's Attack rose!");
            else MESSAGE("Wobbuffet's Attack sharply rose!");
            ABILITY_POPUP(playerLeft, ABILITY_GRIM_NEIGH);
            if (start) MESSAGE("Wobbuffet's Sp. Atk rose!");
            else MESSAGE("Wobbuffet's Sp. Atk sharply rose!");
        }
        NONE_OF {
            ABILITY_POPUP(playerLeft, ABILITY_BEAST_BOOST);
            ABILITY_POPUP(playerLeft, ABILITY_GRIM_NEIGH);
        }
    } THEN {
        ExpectConcurrentBars(BOTH_FOES);
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], start ? MAX_STAT_STAGE : DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerLeft->statStages[STAT_SPATK], start ? MAX_STAT_STAGE : DEFAULT_STAT_STAGE + 2);
    }
}
