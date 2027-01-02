#include "global.h"
#include "test/battle.h"
#include "constants/battle_script_commands.h"

// Kleen | Losing the boost and receiving it are two separate operations.
// A capped user still strips the foe, and Contrary must reverse the full
// amount before the engine applies limits. The reset is not a stat drop.
SINGLE_BATTLE_TEST("Kleen Spectral Thief resets at +6 even with Clear Amulet and Defiant")
{
    bool32 reverse;
    PARAMETRIZE { reverse = FALSE; }
    PARAMETRIZE { reverse = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            if (reverse) Innate(ABILITY_CONTRARY);
            Item(ITEM_COVERT_CLOAK);
        }
        OPPONENT(SPECIES_WOBBUFFET) {
            Ability(ABILITY_DEFIANT); Item(ITEM_CLEAR_AMULET);
            MaxHP(999); HP(999); Defense(300);
        }
    } WHEN {
        if (reverse) {
            TURN { MOVE(opponent, MOVE_CHARM); }
            TURN { MOVE(opponent, MOVE_CHARM); }
            TURN { MOVE(opponent, MOVE_CHARM); }
        } else {
            TURN { MOVE(player, MOVE_BELLY_DRUM); }
        }
        TURN { MOVE(opponent, MOVE_SWORDS_DANCE); }
        TURN { MOVE(player, MOVE_SPECTRAL_THIEF); }
    } THEN {
        EXPECT_EQ(player->statStages[STAT_ATK], MAX_STAT_STAGE - (reverse ? 2 : 0));
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT(opponent->hp < opponent->maxHP);
    }
}

SINGLE_BATTLE_TEST("Kleen Spectral Thief transfers only positive stages once through Simple and Contrary")
{
    bool32 reverse;
    PARAMETRIZE { reverse = FALSE; }
    PARAMETRIZE { reverse = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            Ability(ABILITY_SIMPLE);
            if (reverse) Innate(ABILITY_CONTRARY);
        }
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(999); HP(999); Defense(300); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SHELL_SMASH); }
        TURN { MOVE(player, MOVE_SPECTRAL_THIEF); }
    } THEN {
        for (u32 stat = STAT_ATK; stat < NUM_BATTLE_STATS; ++stat)
        {
            bool32 raised = stat == STAT_ATK || stat == STAT_SPATK || stat == STAT_SPEED;
            bool32 dropped = stat == STAT_DEF || stat == STAT_SPDEF;
            EXPECT_EQ(player->statStages[stat], DEFAULT_STAT_STAGE + (raised ? (reverse ? -4 : 4) : 0));
            EXPECT_EQ(opponent->statStages[stat], DEFAULT_STAT_STAGE - dropped);
        }
    }
}

// Coil gives both sides of the physical damage formula a stage to check.
// At level 50, 150 Attack against 100 Defense gives 61 before typing.
// The original Substitute must still be there after the hit.
SINGLE_BATTLE_TEST("Kleen Spectral Thief steals before dealing damage through Substitute")
{
    s16 loss;
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Level(50); Attack(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Level(50); Defense(100); MaxHP(999); HP(999); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SUBSTITUTE); }
        TURN { MOVE(opponent, MOVE_COIL); }
        TURN { MOVE(player, MOVE_SPECTRAL_THIEF, WITH_RNG(RNG_DAMAGE_MODIFIER, 0), criticalHit: FALSE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SPECTRAL_THIEF, player);
        MESSAGE("Wobbuffet stole the target's boosted stats!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SPECTRAL_THIEF, player);
        HP_BAR(opponent, captureDamage: &loss);
    } THEN {
        EXPECT_EQ(loss, 122);
        EXPECT(opponent->status2 & STATUS2_SUBSTITUTE);
        EXPECT_EQ(player->statStages[STAT_ACC], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponent->statStages[STAT_DEF], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Kleen Spectral Thief cannot steal through Protect or type and ability immunities")
{
    u32 species;
    PARAMETRIZE { species = SPECIES_WOBBUFFET; }
    PARAMETRIZE { species = SPECIES_BLISSEY; }
    PARAMETRIZE { species = SPECIES_MAGIKARP; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(species) { if (species == SPECIES_MAGIKARP) Ability(ABILITY_WONDER_GUARD); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SWORDS_DANCE); }
        TURN {
            if (species == SPECIES_WOBBUFFET) MOVE(opponent, MOVE_PROTECT);
            MOVE(player, MOVE_SPECTRAL_THIEF);
        }
    } THEN {
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(opponent->hp, opponent->maxHP);
    }
}

SINGLE_BATTLE_TEST("Kleen Spectral Thief has just one strike on a fresh target and never reuses pending boosts")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(999); HP(999); Defense(300); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SWORDS_DANCE); }
        TURN { MOVE(player, MOVE_SPECTRAL_THIEF); }
        TURN { MOVE(player, MOVE_SPECTRAL_THIEF); }
    } SCENE {
        MESSAGE("Wobbuffet stole the target's boosted stats!");
        HP_BAR(opponent);
        NOT MESSAGE("Wobbuffet stole the target's boosted stats!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SPECTRAL_THIEF, player);
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_SPECTRAL_THIEF, player);
        HP_BAR(opponent);
    } THEN {
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
    }
}

// Both foes already have a different boost. Only the chosen foe loses
// its boost. Its ally may copy the four actual stages gained through
// Simple, never the two raw stages removed from the selected target.
DOUBLE_BATTLE_TEST("Kleen Spectral Thief targets one foe and feeds Opportunist or Mirror Herb the actual gain")
{
    enum { NO_COPY, OPPORTUNIST, MIRROR_HERB } copy;
    PARAMETRIZE { copy = NO_COPY; }
    PARAMETRIZE { copy = OPPORTUNIST; }
    PARAMETRIZE { copy = MIRROR_HERB; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_SIMPLE); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) {
            if (copy == OPPORTUNIST) Innate(ABILITY_OPPORTUNIST);
            if (copy == MIRROR_HERB) Item(ITEM_MIRROR_HERB);
        }
        OPPONENT(SPECIES_WYNAUT) { HP(999); MaxHP(999); }
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_SWORDS_DANCE); MOVE(opponentRight, MOVE_AGILITY); }
        TURN { MOVE(playerLeft, MOVE_SPECTRAL_THIEF, target: opponentRight); }
    } THEN {
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 4);
        EXPECT_EQ(opponentRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + (copy ? 4 : 0));
        EXPECT_EQ(opponentLeft->item, ITEM_NONE);
        EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT(opponentRight->hp < opponentRight->maxHP);
    }
}

// A called move can run inside nested scripts. At the stack limit, applying
// multiple stolen stats must resume the hit directly without a stray return.
TEST("Kleen Spectral Thief finishes its transfer even on a full script stack")
{
    static const u8 command[] = {0x76, BS_ATTACKER, VARIOUS_SPECTRAL_THIEF};
    const u8 *saved = gBattlescriptCurrInstr;
    gBattleTypeFlags = 0;
    gBattlersCount = 2;
    gBattleControllerExecFlags = 0;
    gBattlerAttacker = 0;
    gBattlerTarget = 1;
    gCurrentMove = MOVE_SPECTRAL_THIEF;
    AllocateBattleResources();
    for (u32 i = 0; i < gBattlersCount; ++i)
    {
        gBattlerPositions[i] = i;
        gBattleMons[i] = (struct BattlePokemon){.species = SPECIES_WOBBUFFET, .hp = 100, .maxHP = 100};
        memset(gBattleMons[i].statStages, DEFAULT_STAT_STAGE, NUM_BATTLE_STATS);
    }
    for (u32 i = 0; i < BATTLE_SCRIPT_STACK_DEPTH; ++i)
        EXPECT(BattleScriptPush(saved));
    gBattleStruct->stolenStats[0] = BIT_ATK | BIT_DEF;
    gBattleStruct->stolenStats[STAT_ATK] = 2;
    gBattleStruct->stolenStats[STAT_DEF] = 1;
    gBattlescriptCurrInstr = command;
    gBattleScriptingCommandsTable[*command]();
    EXPECT_EQ(gBattlescriptCurrInstr, command + sizeof(command));
    EXPECT_EQ(gBattleResources->battleScriptsStack->size, BATTLE_SCRIPT_STACK_DEPTH);
    EXPECT_EQ(gBattleStruct->stolenStats[0], 0);
    EXPECT_EQ(gBattleMons[0].statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
    EXPECT_EQ(gBattleMons[0].statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
    gBattlescriptCurrInstr = saved;
    FreeBattleResources();
}
