#include "global.h"
#include "test/battle.h"
#include "battle_ai_switch_items.h"
#include "battle_main.h"
#include "constants/battle_ai.h"
#include "battle_ai_util.h"
#include "battle_controllers.h"
#include "battle_script_commands.h"
#include "battle_z_move.h"
#include "constants/hold_effects.h"
#include "item.h"
#include "event_data.h"
#include "rogue_settings.h"
#include "rogue_trainers.h"

// Kleen | Give the AI and power checks four valid slots without playing a turn.
static void InitPredictionBattle(void)
{
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    gBattlersCount = 4;
    AllocateBattleResources();
    for (u32 i = 0; i < gBattlersCount; i++)
    {
        gBattlerPositions[i] = i;
        gBattlerPartyIndexes[i] = i / 2;
        gBattleMons[i] = (struct BattlePokemon){
            .species = SPECIES_CHARIZARD, .level = 50, .hp = 500, .maxHP = 500,
            .speed = 100, .attack = 110, .defense = 100, .spAttack = 110, .spDefense = 100,
            .moves = {MOVE_FLAMETHROWER, MOVE_FLY}, .pp = {10, 10},
            .type1 = TYPE_FIRE, .type2 = TYPE_FLYING, .type3 = TYPE_MYSTERY,
        };
        memset(gBattleMons[i].statStages, DEFAULT_STAT_STAGE, sizeof(gBattleMons[i].statStages));
    }
}

// Kleen | The bench candidate can KO a 1 HP opponent immediately. Smart
// switching should recommend it only if it can survive entry hazards.
SINGLE_BATTLE_TEST("Kleen recheck AI includes Steelsurge damage when choosing a switch")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { HP(1); Moves(MOVE_SPLASH); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_CLEFABLE) {
            HP(80); MaxHP(320); Ability(ABILITY_CUTE_CHARM); Moves(MOVE_QUICK_ATTACK);
        }
    } WHEN {
        TURN { MOVE(player, MOVE_SPLASH); }
    } THEN {
        AI_THINKING_STRUCT->aiFlags = AI_FLAG_SMART_MON_CHOICES;
        gBattleStruct->monToSwitchIntoId[1] = PARTY_SIZE;
        EXPECT_EQ(GetMostSuitableMonToSwitchInto(1, TRUE), 1);
        gSideStatuses[B_SIDE_OPPONENT] |= SIDE_STATUS_STEELSURGE;
        EXPECT_EQ(GetMostSuitableMonToSwitchInto(1, TRUE), PARTY_SIZE);
    }
}

SINGLE_BATTLE_TEST("Kleen recheck AI remembers the bench candidate's Tera type on re-entry")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { HP(1); Moves(MOVE_SPLASH); }
        OPPONENT(SPECIES_CHARIZARD) { HP(81); MaxHP(320); TeraType(TYPE_WATER); Moves(MOVE_QUICK_ATTACK, MOVE_SPLASH); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_SPLASH, tera: TRUE); MOVE(player, MOVE_SPLASH); }
        TURN { SWITCH(opponent, 1); MOVE(player, MOVE_SPLASH); }
    } THEN {
        AI_THINKING_STRUCT->aiFlags = AI_FLAG_SMART_MON_CHOICES;
        gBattleStruct->monToSwitchIntoId[1] = PARTY_SIZE;
        gSideStatuses[B_SIDE_OPPONENT] |= SIDE_STATUS_STEALTH_ROCK;
        EXPECT_EQ(GetMostSuitableMonToSwitchInto(1, TRUE), 0);
        EXPECT_EQ(gBattlerPartyIndexes[1], 1);
        EXPECT(!IsTerastallized(1));
    }
}

// The active battler and the switch candidate must not trade Tera states.
SINGLE_BATTLE_TEST("Kleen recheck AI simulates the incoming Pokemon's own Ghost Tera immunity")
{
    GIVEN {
        PLAYER(SPECIES_SLAKING) { Moves(MOVE_TACKLE, MOVE_SPLASH, MOVE_CELEBRATE); }
        OPPONENT(SPECIES_WOBBUFFET) { HP(30); MaxHP(300); TeraType(TYPE_GHOST); Moves(MOVE_SPLASH, MOVE_CELEBRATE); }
        OPPONENT(SPECIES_WOBBUFFET) { HP(30); MaxHP(300); TeraType(TYPE_GHOST); Moves(MOVE_SPLASH, MOVE_CELEBRATE); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SPLASH, tera: TRUE); MOVE(player, MOVE_SPLASH); }
    } THEN {
        AI_THINKING_STRUCT->aiFlags = AI_FLAG_SMART_MON_CHOICES;
        gBattleStruct->monToSwitchIntoId[1] = PARTY_SIZE;
        // Splash is all the trainer has seen. A private Tackle cannot
        // deter the switch until it's revealed. Slaking's visible species
        // alone is enough to predict a KO on the non-Ghost candidate.
        EXPECT_EQ(GetMostSuitableMonToSwitchInto(1, FALSE), 1);
        RecordKnownMove(0, MOVE_TACKLE);
        EXPECT_EQ(GetMostSuitableMonToSwitchInto(1, FALSE), PARTY_SIZE);
        EXPECT_EQ(gBattlerPartyIndexes[1], 0);
        EXPECT(IsTerastallized(1));

        // Repeat the same prediction with only the reserve Terastallized.
        gBattleStruct->tera.isTerastallized[B_SIDE_OPPONENT] = gBitTable[1];
        EXPECT_EQ(GetMostSuitableMonToSwitchInto(1, FALSE), 1);
        EXPECT_EQ(gBattlerPartyIndexes[1], 0);
        EXPECT(!IsTerastallized(1));
    }
}

TEST("Kleen recheck Stellar is super effective once per Tera opponent, regardless of type count")
{
    InitPredictionBattle();
    gEnemyParty[0].box.species = SPECIES_CHARIZARD;
    gEnemyParty[0].box.teraType = 1 + TYPE_STELLAR;
    EXPECT_EQ(CalcTypeEffectivenessMultiplier(MOVE_TERA_BLAST, TYPE_STELLAR, 0, 1, ABILITY_NONE, FALSE), UQ_4_12(1.0));
    gBattleStruct->tera.isTerastallized[B_SIDE_OPPONENT] = 1;
    EXPECT_EQ(CalcTypeEffectivenessMultiplier(MOVE_TERA_BLAST, TYPE_STELLAR, 0, 1, ABILITY_NONE, FALSE), UQ_4_12(2.0));
    EXPECT_EQ(CalcTypeEffectivenessMultiplierForUI(MOVE_TERA_STARSTORM, TYPE_STELLAR, 0, 1, ABILITY_NONE, FALSE), UQ_4_12(2.0));
    gBattleWeather = B_WEATHER_STRONG_WINDS;
    gEnemyParty[0].box.teraType = 1 + TYPE_FLYING;
    EXPECT_EQ(CalcTypeEffectivenessMultiplier(MOVE_TERA_STARSTORM, TYPE_STELLAR, 0, 1, ABILITY_NONE, FALSE), UQ_4_12(2.0));
    gBattleWeather = 0;
    FreeBattleResources();
}

SINGLE_BATTLE_TEST("Kleen recheck Stealth Rock and Steelsurge use the returning battler's Tera type")
{
    u32 type, rockDivisor, steelDivisor;
    PARAMETRIZE { type = TYPE_FAIRY;   rockDivisor = 8;  steelDivisor = 4; }
    PARAMETRIZE { type = TYPE_STEEL;   rockDivisor = 16; steelDivisor = 16; }
    PARAMETRIZE { type = TYPE_STELLAR; rockDivisor = 2;  steelDivisor = 16; }
    GIVEN {
        PLAYER(SPECIES_CHARIZARD) { TeraType(type); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE, tera: TRUE); }
        TURN { SWITCH(player, 1); MOVE(opponent, MOVE_STEALTH_ROCK); }
        TURN { SWITCH(player, 0); }
    } THEN {
        EXPECT(IsTerastallized(0));
        EXPECT_EQ(player->hp, player->maxHP - player->maxHP / rockDivisor);
        EXPECT_EQ(GetStealthHazardDamage(TYPE_STEEL, 0), player->maxHP / steelDivisor);
    }
}

TEST("Kleen recheck a dual-typed target only takes a single Tera Shell reduction")
{
    InitPredictionBattle();
    gBattleStruct->distortedTypeMatchups = gBitTable[1];
    EXPECT_EQ(CalcTypeEffectivenessMultiplier(MOVE_ROCK_SLIDE, TYPE_ROCK, 0, 1, ABILITY_TERA_SHELL, FALSE), UQ_4_12(0.5));
    EXPECT_EQ(CalcTypeEffectivenessMultiplierForUI(MOVE_ROCK_SLIDE, TYPE_ROCK, 0, 1, ABILITY_TERA_SHELL, FALSE), UQ_4_12(0.5));
    FreeBattleResources();
}

TEST("Kleen recheck Ultra Burst eligibility respects Transform and independent trainers")
{
    InitPredictionBattle();
    gEnemyParty[1] = (struct Pokemon){.box.species = SPECIES_NECROZMA_DUSK_MANE, .box.heldItem = ITEM_ULTRANECROZIUM_Z};
    gBattleMons[3].species = SPECIES_NECROZMA_DUSK_MANE;
    gBattleMons[3].item = ITEM_ULTRANECROZIUM_Z;
    EXPECT(CanUltraBurst(3));
    gBattleStruct->burst.alreadyBursted[1] = TRUE;
    EXPECT(!CanUltraBurst(3));
    gBattleTypeFlags |= BATTLE_TYPE_TWO_OPPONENTS;
    EXPECT(CanUltraBurst(3));
    gBattleMons[3].status2 |= STATUS2_TRANSFORMED;
    EXPECT(!CanUltraBurst(3));
    FreeBattleResources();
}

SINGLE_BATTLE_TEST("Kleen recheck a copied Necrozma cannot spend Ultra Burst")
{
    GIVEN {
        PLAYER(SPECIES_NECROZMA_DUSK_MANE) { Moves(MOVE_CELEBRATE); }
        OPPONENT(SPECIES_DITTO) { Ability(ABILITY_LIMBER); Item(ITEM_ULTRANECROZIUM_Z); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_TRANSFORM); MOVE(player, MOVE_CELEBRATE); }
        TURN { MOVE(opponent, moveSlot: 0, ultraBurst: TRUE); MOVE(player, MOVE_CELEBRATE); }
    } THEN {
        EXPECT_EQ(opponent->species, SPECIES_NECROZMA_DUSK_MANE);
        EXPECT(!gBattleStruct->burst.alreadyBursted[1]);
        EXPECT(!gBattleStruct->burst.toBurst);
    }
}

DOUBLE_BATTLE_TEST("Kleen recheck two Ultra Burst requests from one trainer transform only one Necrozma")
{
    GIVEN {
        PLAYER(SPECIES_NECROZMA_DUSK_MANE) { Item(ITEM_ULTRANECROZIUM_Z); }
        PLAYER(SPECIES_NECROZMA_DAWN_WINGS) { Item(ITEM_ULTRANECROZIUM_Z); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_CELEBRATE, ultraBurst: TRUE);
            MOVE(playerRight, MOVE_CELEBRATE, ultraBurst: TRUE);
        }
    } THEN {
        EXPECT_EQ((playerLeft->species == SPECIES_NECROZMA_ULTRA) + (playerRight->species == SPECIES_NECROZMA_ULTRA), 1);
        EXPECT_EQ(gBattleStruct->burst.toBurst, 0);
    }
}

DOUBLE_BATTLE_TEST("Kleen recheck Ally Switch carries Dynamax and the queued Max Move to the new slot")
{
    GIVEN {
        PLAYER(SPECIES_ABRA);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_ALLY_SWITCH);
            MOVE(playerRight, MOVE_TACKLE, target: opponentRight, dynamax: TRUE);
        }
    } SCENE {
        MESSAGE("Abra used Ally Switch!");
        MESSAGE("Wobbuffet used Max Strike!");
        HP_BAR(opponentRight);
    } THEN {
        EXPECT_EQ(gBattleMons[0].species, SPECIES_WOBBUFFET);
        EXPECT_EQ(gBattleMons[2].species, SPECIES_ABRA);
        EXPECT(IsDynamaxed(0));
        EXPECT(!IsDynamaxed(2));
        EXPECT_EQ(gBattleStruct->dynamax.dynamaxTurns[0], 2);
        EXPECT_EQ(gBattleStruct->dynamax.dynamaxTurns[2], 0);
    }
}

DOUBLE_BATTLE_TEST("Kleen recheck Ally Switch does not cancel the partner's queued Z-Move")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_NORMALIUM_Z); }
        OPPONENT(SPECIES_ABRA);
    } WHEN {
        TURN {
            MOVE(opponentRight, MOVE_ALLY_SWITCH);
            MOVE(opponentLeft, MOVE_SPLASH, zMove: TRUE);
        }
    } THEN {
        EXPECT_EQ(gBattleMons[1].species, SPECIES_ABRA);
        EXPECT_EQ(gBattleMons[3].species, SPECIES_WOBBUFFET);
        EXPECT_EQ(gBattleMons[3].statStages[STAT_ATK], DEFAULT_STAT_STAGE + 3);
        EXPECT_EQ(gBattleMons[1].statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT(gBattleStruct->zmove.used[3]);
        EXPECT_EQ(gBattleStruct->zmove.toBeUsed[3], MOVE_NONE);
    }
}

SINGLE_BATTLE_TEST("Kleen recheck powder immunity stops sleep after the Z bonus and costs")
{
    u32 species, ability, item;
    PARAMETRIZE { species = SPECIES_ODDISH; ability = ABILITY_CHLOROPHYLL; item = ITEM_NONE; }
    PARAMETRIZE { species = SPECIES_WOBBUFFET; ability = ABILITY_OVERCOAT; item = ITEM_NONE; }
    PARAMETRIZE { species = SPECIES_WOBBUFFET; ability = ABILITY_SHADOW_TAG; item = ITEM_SAFETY_GOGGLES; }
    GIVEN {
        PLAYER(species) { Ability(ability); Item(item); }
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_GRASSIUM_Z); Moves(MOVE_SLEEP_POWDER, MOVE_SPLASH); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SLEEP_POWDER, zMove: TRUE); }
    } THEN {
        EXPECT(!(player->status1 & STATUS1_SLEEP));
        EXPECT_EQ(opponent->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT(gBattleStruct->zmove.used[1]);
        EXPECT_EQ(opponent->pp[0], gBattleMoves[MOVE_SLEEP_POWDER].pp - 1);
    }
}

SINGLE_BATTLE_TEST("Kleen recheck Powder stops Inferno Overdrive but consumes Z-Power")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_FIRIUM_Z); Moves(MOVE_FLAMETHROWER, MOVE_SPLASH); }
    } WHEN {
        TURN { MOVE(player, MOVE_POWDER); MOVE(opponent, MOVE_FLAMETHROWER, zMove: TRUE); }
    } THEN {
        EXPECT_EQ(player->hp, player->maxHP);
        EXPECT_LT(opponent->hp, opponent->maxHP);
        EXPECT(gBattleStruct->zmove.used[1]);
        EXPECT_EQ(opponent->pp[0], gBattleMoves[MOVE_FLAMETHROWER].pp - 1);
    }
}

SINGLE_BATTLE_TEST("Kleen recheck Magic Bounce keeps the reflector's own Z action")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(200); }
        OPPONENT(SPECIES_ESPEON) { Speed(100); Ability(ABILITY_MAGIC_BOUNCE); Item(ITEM_NORMALIUM_Z); }
    } WHEN {
        TURN { MOVE(player, MOVE_TAIL_WHIP); MOVE(opponent, MOVE_SPLASH, zMove: TRUE); }
    } THEN {
        EXPECT_EQ(player->statStages[STAT_DEF], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 3);
        EXPECT(gBattleStruct->zmove.used[1]);
    }
}

SINGLE_BATTLE_TEST("Kleen recheck Dancer copies a dance before using its own selected Z attack")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(200); }
        OPPONENT(SPECIES_ORICORIO_BAILE) {
            Speed(100); Ability(ABILITY_DANCER); Item(ITEM_FIRIUM_Z);
            Moves(MOVE_FLAMETHROWER, MOVE_SPLASH);
        }
    } WHEN {
        TURN { MOVE(player, MOVE_SWORDS_DANCE); MOVE(opponent, MOVE_FLAMETHROWER, zMove: TRUE); }
    } SCENE {
        MESSAGE("Foe Oricorio used Inferno Overdrive!");
    } THEN {
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT(gBattleStruct->zmove.used[1]);
        EXPECT_EQ(opponent->pp[0], gBattleMoves[MOVE_FLAMETHROWER].pp - 1);
    }
}

DOUBLE_BATTLE_TEST("Kleen recheck Instruct leaves the partner's queued Z-Move intact")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(80); }
        PLAYER(SPECIES_WOBBUFFET) { Speed(60); }
        OPPONENT(SPECIES_ORANGURU) { Speed(200); }
        OPPONENT(SPECIES_WOBBUFFET) {
            Speed(100); Item(ITEM_NORMALIUM_Z); Moves(MOVE_SWORDS_DANCE, MOVE_SPLASH);
        }
    } WHEN {
        TURN { MOVE(opponentRight, MOVE_SWORDS_DANCE); }
        TURN {
            MOVE(opponentLeft, MOVE_INSTRUCT, target: opponentRight);
            MOVE(opponentRight, MOVE_SPLASH, zMove: TRUE);
        }
    } THEN {
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], MAX_STAT_STAGE);
        EXPECT_EQ(opponentRight->pp[0], gBattleMoves[MOVE_SWORDS_DANCE].pp - 2);
        EXPECT_EQ(opponentRight->pp[1], gBattleMoves[MOVE_SPLASH].pp - 1);
        EXPECT(gBattleStruct->zmove.used[3]);
    }
}

SINGLE_BATTLE_TEST("Kleen recheck Gravity stops Magnet Rise called by Z-Metronome")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(200); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(100); Item(ITEM_NORMALIUM_Z); Moves(MOVE_METRONOME, MOVE_SPLASH); }
    } WHEN {
        TURN {
            MOVE(player, MOVE_GRAVITY);
            MOVE(opponent, MOVE_METRONOME, zMove: TRUE, WITH_RNG(RNG_METRONOME, MOVE_MAGNET_RISE));
        }
    } THEN {
        EXPECT(!(gStatuses3[1] & STATUS3_MAGNET_RISE));
        EXPECT(gBattleStruct->zmove.used[1]);
        EXPECT_EQ(opponent->pp[0], gBattleMoves[MOVE_METRONOME].pp - 1);
    }
}

SINGLE_BATTLE_TEST("Kleen recheck Z and Max attacks skip Beak Blast's contact burn and startup")
{
    bool32 max;
    PARAMETRIZE { max = FALSE; }
    PARAMETRIZE { max = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(200); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(100); if (!max) Item(ITEM_FLYINIUM_Z); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); MOVE(opponent, MOVE_BEAK_BLAST, dynamax: max, zMove: !max); }
    } SCENE {
        NOT ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_BEAK_BLAST_SETUP, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
    } THEN {
        EXPECT(!(player->status1 & STATUS1_BURN));
        EXPECT_LT(player->hp, player->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Kleen recheck powered Shell Trap never jumps ahead after a physical hit")
{
    bool32 max;
    PARAMETRIZE { max = FALSE; }
    PARAMETRIZE { max = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(200); }
        PLAYER(SPECIES_WYNAUT) { Speed(150); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(100); if (!max) Item(ITEM_FIRIUM_Z); }
        OPPONENT(SPECIES_WYNAUT) { Speed(50); }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_TACKLE, target: opponentLeft);
            MOVE(playerRight, MOVE_CELEBRATE);
            MOVE(opponentLeft, MOVE_SHELL_TRAP, target: playerLeft, dynamax: max, zMove: !max);
            MOVE(opponentRight, MOVE_CELEBRATE);
        }
    } SCENE {
        NOT ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_SHELL_TRAP_SETUP, opponentLeft);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, playerLeft);
        MESSAGE("Wynaut used Celebrate!");
        HP_BAR(playerLeft);
    }
}

SINGLE_BATTLE_TEST("Kleen recheck powered Focus Punch skips the base move's setup")
{
    bool32 max;
    PARAMETRIZE { max = FALSE; }
    PARAMETRIZE { max = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(200); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(100); if (!max) Item(ITEM_FIGHTINIUM_Z); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); MOVE(opponent, MOVE_FOCUS_PUNCH, dynamax: max, zMove: !max); }
    } SCENE {
        NOT ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_FOCUS_PUNCH_SETUP, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
        HP_BAR(player);
    }
}

SINGLE_BATTLE_TEST("Kleen recheck Dynamax preserves Transform stats, types and ability during and after the boost")
{
    bool32 revert;
    PARAMETRIZE { revert = FALSE; }
    PARAMETRIZE { revert = TRUE; }
    GIVEN {
        PLAYER(SPECIES_CHARIZARD) {
            Ability(ABILITY_BLAZE);
            Moves(MOVE_TACKLE, MOVE_CELEBRATE);
            MaxHP(2000); HP(2000);
            Attack(79); Defense(123); Speed(106); SpAttack(139); SpDefense(129);
        }
        OPPONENT(SPECIES_DITTO) { Ability(ABILITY_LIMBER); Speed(87); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_TRANSFORM); MOVE(player, MOVE_CELEBRATE); }
        TURN { MOVE(opponent, moveSlot: 0, dynamax: TRUE); MOVE(player, MOVE_CELEBRATE); }
        if (revert) {
            TURN { MOVE(opponent, moveSlot: 0); MOVE(player, MOVE_CELEBRATE); }
            TURN { MOVE(opponent, moveSlot: 0); MOVE(player, MOVE_CELEBRATE); }
        }
    } THEN {
        EXPECT_EQ(IsDynamaxed(1), !revert);
        EXPECT_EQ(opponent->species, SPECIES_CHARIZARD);
        EXPECT_EQ(opponent->type1, player->type1);
        EXPECT_EQ(opponent->type2, player->type2);
        EXPECT_EQ(opponent->ability, player->ability);
        EXPECT_EQ(opponent->attack, player->attack);
        EXPECT_EQ(opponent->defense, player->defense);
        EXPECT_EQ(opponent->speed, player->speed);
        EXPECT_EQ(opponent->spAttack, player->spAttack);
        EXPECT_EQ(opponent->spDefense, player->spDefense);
        EXPECT_EQ(opponent->pp[0], revert ? 2 : 4);
    }
}

DOUBLE_BATTLE_TEST("Kleen recheck Dynamax resolves Wildfire and Cannonade once each with the right messages")
{
    GIVEN {
        PLAYER(SPECIES_CHARIZARD) { Speed(100); }
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(2400); HP(2400); Speed(1000); }
        OPPONENT(SPECIES_BLASTOISE) { Speed(90); }
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(2400); HP(2400); Speed(900); }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_EMBER, target: opponentRight, dynamax: TRUE);
            MOVE(opponentLeft, MOVE_WATER_GUN, target: playerRight, dynamax: TRUE);
        }
    } SCENE {
        MESSAGE("Wobbuffet is hurt by G-Max Cannonade's vortex!");
        HP_BAR(playerRight, damage: 400);
        MESSAGE("Foe Wobbuffet is burning up within G-Max Wildfire's flames!");
        HP_BAR(opponentRight, damage: 400);
        NONE_OF { HP_BAR(playerRight); HP_BAR(opponentRight); }
    } THEN {
        EXPECT_EQ(gSideTimers[B_SIDE_PLAYER].damageNonTypesTimer, 4);
        EXPECT_EQ(gSideTimers[B_SIDE_OPPONENT].damageNonTypesTimer, 4);
    }
}

DOUBLE_BATTLE_TEST("Kleen recheck Dynamax resolves Wildfire before Grassy Terrain healing")
{
    GIVEN {
        PLAYER(SPECIES_CHARIZARD);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(2400); HP(2400); }
        OPPONENT(SPECIES_WYNAUT) { MaxHP(2400); HP(2400); }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_EMBER, target: opponentLeft, dynamax: TRUE);
            MOVE(playerRight, MOVE_GRASSY_TERRAIN);
        }
    } SCENE {
        MESSAGE("Foe Wynaut is burning up within G-Max Wildfire's flames!");
        HP_BAR(opponentRight, damage: 400);
        HP_BAR(opponentRight, damage: -150);
    } THEN {
        EXPECT_EQ(opponentRight->hp, 2150);
    }
}

SINGLE_BATTLE_TEST("Kleen recheck Dynamax switching out of Gigantamax keeps full HP")
{
    GIVEN {
        PLAYER(SPECIES_CHARIZARD);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_MAGIKARP) { MaxHP(2000); HP(2000); }
    } WHEN {
        TURN { MOVE(player, MOVE_EMBER, dynamax: TRUE); }
        TURN { SWITCH(player, 1); }
    } SCENE {
        MESSAGE("Charizard used G-Max Wildfire!");
    } THEN {
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_SPECIES, NULL), SPECIES_CHARIZARD);
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HP, NULL), GetMonData(&gPlayerParty[0], MON_DATA_MAX_HP, NULL));
    }
}

SINGLE_BATTLE_TEST("Kleen recheck Dynamax keeps Simple Beam and Soak through the HP multiplier")
{
    bool32 revert;
    PARAMETRIZE { revert = FALSE; }
    PARAMETRIZE { revert = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_MAGIKARP) { MaxHP(2000); HP(2000); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SIMPLE_BEAM); }
        TURN { MOVE(opponent, MOVE_SOAK); }
        TURN { MOVE(player, MOVE_TACKLE, dynamax: TRUE); }
        if (revert) {
            TURN { MOVE(player, MOVE_TACKLE); }
            TURN { MOVE(player, MOVE_TACKLE); }
        }
    } THEN {
        EXPECT_EQ(IsDynamaxed(0), !revert);
        EXPECT_EQ(player->ability, ABILITY_SIMPLE);
        EXPECT_EQ(player->type1, TYPE_WATER);
        EXPECT_EQ(player->type2, TYPE_WATER);
    }
}

SINGLE_BATTLE_TEST("Kleen recheck Dynamax clears the substitute HP used by status animations")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_SUBSTITUTE); }
        TURN { MOVE(player, MOVE_TACKLE, dynamax: TRUE); }
    } THEN {
        EXPECT(IsDynamaxed(0));
        EXPECT(!(player->status2 & STATUS2_SUBSTITUTE));
        EXPECT_EQ(gDisableStructs[0].substituteHP, 0);
    }
}

// Kleen | Catch-up can cross several levels with the same boosted HP pool.
WILD_BATTLE_TEST("Kleen recheck Dynamax catch-up levels preserve missing HP")
{
    bool32 damaged;
    PARAMETRIZE { damaged = FALSE; }
    PARAMETRIZE { damaged = TRUE; }
    GIVEN {
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        PLAYER(SPECIES_WOBBUFFET) { Level(2); Speed(5); if (damaged) HP(3); }
        OPPONENT(SPECIES_CATERPIE) { Level(5); HP(1); Speed(80); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SPLASH); MOVE(player, MOVE_TACKLE, dynamax: TRUE); }
    } SCENE {
        MESSAGE("Wild Caterpie fainted!");
    } THEN {
        u32 oldMax = GetMonData(&PLAYER_PARTY[0], MON_DATA_MAX_HP, NULL);
        u32 oldHP = GetMonData(&PLAYER_PARTY[0], MON_DATA_HP, NULL);
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
        EXPECT_GT(gPlayerParty[0].level, 3);
        EXPECT(IsDynamaxed(0));
        EXPECT_EQ(player->maxHP - player->hp, (3 * oldMax + 1) / 2 - (3 * oldHP + 1) / 2);
        EXPECT_EQ(player->hp, GetMonData(&gPlayerParty[0], MON_DATA_HP, NULL));
        EXPECT_EQ(player->maxHP, GetMonData(&gPlayerParty[0], MON_DATA_MAX_HP, NULL));
    }
}

// Kleen | Switch-out abilities must see the original maximum immediately,
// even before the healthbox refresh. Exercise both trait slots.
SINGLE_BATTLE_TEST("Kleen recheck Dynamax Regenerator heals one third of normal max HP after switching")
{
    bool32 innate;
    PARAMETRIZE { innate = FALSE; }
    PARAMETRIZE { innate = TRUE; }
    GIVEN {
        PLAYER(SPECIES_SLOWBRO) {
            HP(1);
            if (innate) {
                Ability(ABILITY_OWN_TEMPO);
                Innate(ABILITY_REGENERATOR);
            } else {
                Ability(ABILITY_REGENERATOR);
            }
        }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_MAGIKARP) { MaxHP(2000); HP(2000); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE, dynamax: TRUE); }
        TURN { SWITCH(player, 1); }
    } THEN {
        u32 maxHP = GetMonData(&gPlayerParty[0], MON_DATA_MAX_HP, NULL);
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HP, NULL), 1 + maxHP / 3);
    }
}

SINGLE_BATTLE_TEST("Kleen recheck Dynamax keeps Simple Beam and Soak when Gigantamax starts and ends")
{
    bool32 revert;
    PARAMETRIZE { revert = FALSE; }
    PARAMETRIZE { revert = TRUE; }
    GIVEN {
        PLAYER(SPECIES_CHARIZARD) { Innate(ABILITY_LIMBER); }
        OPPONENT(SPECIES_MAGIKARP) { MaxHP(2000); HP(2000); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SIMPLE_BEAM); }
        TURN { MOVE(opponent, MOVE_SOAK); }
        TURN { MOVE(player, MOVE_TACKLE, dynamax: TRUE); }
        if (revert) {
            TURN { MOVE(player, MOVE_TACKLE); }
            TURN { MOVE(player, MOVE_TACKLE); }
        }
    } THEN {
        EXPECT_EQ(IsDynamaxed(0), !revert);
        EXPECT_EQ(player->species, revert ? SPECIES_CHARIZARD : SPECIES_CHARIZARD_GIGANTAMAX);
        EXPECT_EQ(player->ability, ABILITY_SIMPLE);
        EXPECT_EQ(player->innate, ABILITY_LIMBER);
        EXPECT_EQ(player->type1, TYPE_WATER);
        EXPECT_EQ(player->type2, TYPE_WATER);
    }
}

SINGLE_BATTLE_TEST("Kleen recheck Dynamax changing weather forms does not scale current HP again")
{
    GIVEN {
        PLAYER(SPECIES_CASTFORM_NORMAL) { Ability(ABILITY_FORECAST); HP(20); }
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(2000); HP(2000); }
    } WHEN {
        TURN { MOVE(player, MOVE_EMBER, dynamax: TRUE); }
        TURN { MOVE(player, MOVE_WATER_GUN); }
    } SCENE {
        MESSAGE("Castform transformed!");
        MESSAGE("Castform transformed!");
    } THEN {
        EXPECT(IsDynamaxed(0));
        EXPECT_EQ(player->species, SPECIES_CASTFORM_RAINY);
        EXPECT_EQ(player->hp, 30);
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HP, NULL), 30);
    }
}

SINGLE_BATTLE_TEST("Kleen recheck Dancer never spends PP from an unrelated slot")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(200); Moves(MOVE_SWORDS_DANCE, MOVE_SPLASH); }
        OPPONENT(SPECIES_ORICORIO_BAILE) {
            Speed(100); Ability(ABILITY_DANCER); Moves(MOVE_FLAMETHROWER, MOVE_SPLASH);
        }
    } WHEN {
        TURN { MOVE(player, MOVE_SWORDS_DANCE); MOVE(opponent, MOVE_SPLASH); }
    } THEN {
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(opponent->pp[0], gBattleMoves[MOVE_FLAMETHROWER].pp);
        EXPECT_EQ(opponent->pp[1], gBattleMoves[MOVE_SPLASH].pp - 1);
    }
}

SINGLE_BATTLE_TEST("Kleen recheck Magic Bounce keeps the reflector's own Max action")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(200); }
        OPPONENT(SPECIES_ESPEON) { Speed(100); Ability(ABILITY_MAGIC_BOUNCE); }
    } WHEN {
        TURN { MOVE(player, MOVE_TAIL_WHIP); MOVE(opponent, MOVE_TACKLE, dynamax: TRUE); }
    } SCENE {
        MESSAGE("Foe Espeon used Max Strike!");
    } THEN {
        EXPECT_EQ(player->statStages[STAT_DEF], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE - 1);
    }
}

DOUBLE_BATTLE_TEST("Kleen recheck Ally Switch never retargets the partner's Max attack at the other foe")
{
    GIVEN {
        PLAYER(SPECIES_ABRA);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_STALWART); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_ALLY_SWITCH);
            MOVE(playerRight, MOVE_TACKLE, target: opponentRight, dynamax: TRUE);
        }
    } THEN {
        EXPECT_EQ(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT_LT(opponentRight->hp, opponentRight->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Kleen recheck Ally Switch uses the final attack's redirection rules for Snipe Shot")
{
    bool32 zMove, dynamax, innate, track;
    PARAMETRIZE { zMove = FALSE; dynamax = FALSE; innate = FALSE; track = TRUE; }
    PARAMETRIZE { zMove = TRUE;  dynamax = FALSE; innate = FALSE; track = FALSE; }
    PARAMETRIZE { zMove = FALSE; dynamax = TRUE;  innate = FALSE; track = FALSE; }
    PARAMETRIZE { zMove = FALSE; dynamax = TRUE;  innate = TRUE;  track = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) {
            Item(zMove ? ITEM_WATERIUM_Z : ITEM_NONE);
            Innate(innate ? ABILITY_PROPELLER_TAIL : ABILITY_TELEPATHY);
        }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_ALLY_SWITCH);
            MOVE(opponentLeft, MOVE_SNIPE_SHOT, target: playerLeft, zMove: zMove, dynamax: dynamax);
        }
    } THEN {
        EXPECT_EQ(gBattleMons[0].species, SPECIES_WYNAUT);
        EXPECT_EQ(gBattleMons[2].species, SPECIES_WOBBUFFET);
        EXPECT_EQ(gBattleMons[0].hp < gBattleMons[0].maxHP, !track);
        EXPECT_EQ(gBattleMons[2].hp < gBattleMons[2].maxHP, track);
    }
}

SINGLE_BATTLE_TEST("Kleen recheck a damaged Gigantamax switch removes only the HP multiplier")
{
    GIVEN {
        PLAYER(SPECIES_CHARIZARD) { HP(235); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE, dynamax: TRUE); MOVE(opponent, MOVE_DRAGON_RAGE); }
        TURN { SWITCH(player, 1); }
    } SCENE {
        MESSAGE("Charizard used Max Strike!");
        HP_BAR(player, damage: 40);
    } THEN {
        // 235 -> 353 at 1.5x, then 313 after Dragon Rage. Only the
        // remaining HP is converted back to the normal scale.
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HP, NULL), 209);
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_MAX_HP, NULL), GetMonData(&PLAYER_PARTY[0], MON_DATA_MAX_HP, NULL));
        EXPECT(!IsDynamaxed(0));
    }
}

SINGLE_BATTLE_TEST("Kleen recheck Tera Shell protects dual types once from either ability slot")
{
    bool32 innate;
    s16 protectedDamage, ordinaryDamage;
    PARAMETRIZE { innate = FALSE; }
    PARAMETRIZE { innate = TRUE; }
    GIVEN {
        PLAYER(SPECIES_CHARIZARD) {
            Ability(innate ? ABILITY_BLAZE : ABILITY_TERA_SHELL);
            Innate(innate ? ABILITY_TERA_SHELL : ABILITY_TELEPATHY);
        }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_TACKLE); }
        TURN { MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_TERA_SHELL);
        HP_BAR(player, captureDamage: &protectedDamage);
        NOT ABILITY_POPUP(player, ABILITY_TERA_SHELL);
        HP_BAR(player, captureDamage: &ordinaryDamage);
    } THEN {
        EXPECT_MUL_EQ(protectedDamage, Q_4_12(2.0), ordinaryDamage);
    }
}

DOUBLE_BATTLE_TEST("Kleen recheck Z-Instruct preserves the instructed attack's damage category")
{
    s16 first, repeat;
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { HP(2000); MaxHP(2000); Speed(90); }
        PLAYER(SPECIES_WOBBUFFET) { Speed(80); }
        OPPONENT(SPECIES_WOBBUFFET) { Attack(240); SpAttack(30); Speed(120); }
        OPPONENT(SPECIES_ORANGURU) { Item(ITEM_PSYCHIUM_Z); Speed(110); }
    } WHEN {
        TURN {
            MOVE(opponentLeft, MOVE_TACKLE, target: playerLeft);
            MOVE(opponentRight, MOVE_INSTRUCT, target: opponentLeft, zMove: TRUE);
        }
    } SCENE {
        HP_BAR(playerLeft, captureDamage: &first);
        HP_BAR(playerLeft, captureDamage: &repeat);
    } THEN {
        EXPECT_EQ(first, repeat);
    }
}

// Kleen | Finishing the fourth action must leave the battle ready for
// end-of-turn cleanup. There is no fifth battler to look up.
TEST("Kleen recheck finishing the last doubles action clears its Max selection and ends the turn")
{
    InitPredictionBattle();
    for (u32 slot = 0; slot < MAX_BATTLERS_COUNT; slot++)
    {
        gBattlerByTurnOrder[slot] = slot;
        gActionsByTurnOrder[slot] = B_ACTION_USE_MOVE;
    }
    gBattlerAttacker = 3;
    gCurrentTurnActionNumber = 3;
    gBattleStruct->dynamax.usingMaxMove[3] = TRUE;
    HandleAction_ActionFinished();
    EXPECT(!gBattleStruct->dynamax.usingMaxMove[3]);
    EXPECT_EQ(gCurrentTurnActionNumber, gBattlersCount);
    EXPECT_EQ(gCurrentActionFuncId, B_ACTION_FINISHED);
    gCurrentTurnActionNumber = 3;
    HandleAction_NothingIsFainted();
    EXPECT_EQ(gCurrentActionFuncId, B_ACTION_FINISHED);
    FreeBattleResources();
}
