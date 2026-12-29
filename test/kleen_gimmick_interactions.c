#include "global.h"
#include "test/battle.h"
#include "battle_ai_util.h"
#include "battle_controllers.h"
#include "battle_script_commands.h"
#include "battle_z_move.h"
#include "constants/hold_effects.h"
#include "item.h"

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

SINGLE_BATTLE_TEST("Kleen interactions Z-Hypnosis rolls accuracy but grants Speed even on a miss")
{
    bool32 hit;
    PARAMETRIZE { hit = FALSE; }
    PARAMETRIZE { hit = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_PSYCHIUM_Z); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_HYPNOSIS, zMove: TRUE, hit: hit); }
    } THEN {
        EXPECT_EQ(!!(player->status1 & STATUS1_SLEEP), hit);
        EXPECT_EQ(opponent->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT(gBattleStruct->zmove.used[1]);
    }
}

SINGLE_BATTLE_TEST("Kleen interactions Z-Splash gives three stages regardless of Simple or Contrary")
{
    u16 primary, innate;
    PARAMETRIZE { primary = ABILITY_SIMPLE; innate = ABILITY_TELEPATHY; }
    PARAMETRIZE { primary = ABILITY_CONTRARY; innate = ABILITY_TELEPATHY; }
    PARAMETRIZE { primary = ABILITY_SHADOW_TAG; innate = ABILITY_SIMPLE; }
    PARAMETRIZE { primary = ABILITY_SHADOW_TAG; innate = ABILITY_CONTRARY; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_NORMALIUM_Z); Ability(primary); Innate(innate); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SPLASH, zMove: TRUE); }
    } THEN {
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 3);
    }
}

SINGLE_BATTLE_TEST("Kleen interactions Z-Metronome upgrades an attack and takes one PP", s16 damage)
{
    bool32 call;
    PARAMETRIZE { call = FALSE; }
    PARAMETRIZE { call = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(2000); HP(2000); }
        OPPONENT(SPECIES_WOBBUFFET) {
            Item(call ? ITEM_NORMALIUM_Z : ITEM_FIRIUM_Z);
            Moves(MOVE_METRONOME, MOVE_FLAMETHROWER);
        }
    } WHEN {
        if (call)
            TURN { MOVE(opponent, MOVE_METRONOME, zMove: TRUE, WITH_RNG(RNG_METRONOME, MOVE_FLAMETHROWER)); }
        else
            TURN { MOVE(opponent, MOVE_FLAMETHROWER, zMove: TRUE); }
    } SCENE {
        HP_BAR(player, captureDamage: &results[i].damage);
    } THEN {
        EXPECT_EQ(opponent->pp[0], gBattleMoves[MOVE_METRONOME].pp - call);
        EXPECT_EQ(opponent->pp[1], gBattleMoves[MOVE_FLAMETHROWER].pp - !call);
    } FINALLY {
        EXPECT_GT(results[0].damage, 0);
        EXPECT_EQ(results[0].damage, results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Kleen interactions Z-Metronome calling a status move gives no second Z bonus")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_NORMALIUM_Z); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_METRONOME, zMove: TRUE, WITH_RNG(RNG_METRONOME, MOVE_SPLASH)); }
    } SCENE {
        MESSAGE("Foe Wobbuffet used Splash!");
    } THEN {
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Kleen interactions Z-Sleep Talk upgrades its attack and keeps PP on Sleep Talk")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) {
            Item(ITEM_NORMALIUM_Z);
            Moves(MOVE_SLEEP_TALK, MOVE_FLAMETHROWER);
            Status1(STATUS1_SLEEP_TURN(4));
        }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SLEEP_TALK, zMove: TRUE); }
    } SCENE {
        MESSAGE("Foe Wobbuffet used Inferno Overdrive!");
        HP_BAR(player);
    } THEN {
        EXPECT(opponent->status2 & STATUS2_FOCUS_ENERGY);
        EXPECT_EQ(opponent->pp[0], gBattleMoves[MOVE_SLEEP_TALK].pp - 1);
        EXPECT_EQ(opponent->pp[1], gBattleMoves[MOVE_FLAMETHROWER].pp);
    }
}

SINGLE_BATTLE_TEST("Kleen interactions Z-Copycat and Z-Mirror Move keep the bonus and upgrade the copied attack")
{
    bool32 mirror;
    PARAMETRIZE { mirror = FALSE; }
    PARAMETRIZE { mirror = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Item(mirror ? ITEM_FLYINIUM_Z : ITEM_NORMALIUM_Z); }
    } WHEN {
        TURN {
            MOVE(player, MOVE_THUNDERBOLT);
            MOVE(opponent, mirror ? MOVE_MIRROR_MOVE : MOVE_COPYCAT, zMove: TRUE);
        }
    } SCENE {
        MESSAGE("Foe Wobbuffet used Gigavolt Havoc!");
        HP_BAR(player);
    } THEN {
        EXPECT_EQ(opponent->statStages[mirror ? STAT_ATK : STAT_ACC], DEFAULT_STAT_STAGE + (mirror ? 2 : 1));
    }
}

SINGLE_BATTLE_TEST("Kleen interactions Z-Assist upgrades an ally's attack")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_NORMALIUM_Z); }
        OPPONENT(SPECIES_WOBBUFFET) { Moves(MOVE_FLAMETHROWER); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_ASSIST, zMove: TRUE); }
    } SCENE {
        MESSAGE("Foe Wobbuffet used Inferno Overdrive!");
        HP_BAR(player);
    }
}

SINGLE_BATTLE_TEST("Kleen interactions Z-Me First upgrades the stolen move and raises Speed twice")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_NORMALIUM_Z); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_ME_FIRST, zMove: TRUE); MOVE(player, MOVE_THUNDERBOLT); }
    } SCENE {
        MESSAGE("Foe Wobbuffet used Gigavolt Havoc!");
        HP_BAR(player);
    } THEN {
        EXPECT_EQ(opponent->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 2);
    }
}

SINGLE_BATTLE_TEST("Kleen interactions G-Max Cuddle respects active Oblivious in either slot and its suppression")
{
    bool32 innate, suppress;
    PARAMETRIZE { innate = TRUE;  suppress = FALSE; }
    PARAMETRIZE { innate = FALSE; suppress = FALSE; }
    PARAMETRIZE { innate = FALSE; suppress = TRUE; }
    PARAMETRIZE { innate = TRUE;  suppress = TRUE; }
    GIVEN {
        PLAYER(SPECIES_EEVEE) { Gender(MON_MALE); }
        OPPONENT(SPECIES_WOBBUFFET) {
            Gender(MON_FEMALE);
            Ability(innate ? ABILITY_SHADOW_TAG : ABILITY_OBLIVIOUS);
            Innate(innate ? ABILITY_OBLIVIOUS : ABILITY_TELEPATHY);
        }
    } WHEN {
        if (suppress)
            TURN { MOVE(player, MOVE_GASTRO_ACID); }
        TURN { MOVE(player, MOVE_TACKLE, dynamax: TRUE); }
    } THEN {
        // Gastro Acid suppresses the primary slot in this fork. Innates remain active.
        EXPECT_EQ(!!(opponent->status2 & STATUS2_INFATUATION), suppress && !innate);
    }
}

TEST("Kleen interactions Tera keeps the calculated power of Water Spout, Flail and weight-based moves")
{
    InitPredictionBattle();
    gPlayerParty[0].box.species = SPECIES_CHARIZARD;
    gBattleStruct->tera.isTerastallized[0] = 1;
    gBattleMons[0].hp = 100;
    gPlayerParty[0].box.teraType = 1 + TYPE_WATER;
    CalculateMoveDamage(MOVE_WATER_SPOUT, 0, 1, TYPE_WATER, 0, FALSE, FALSE, TRUE);
    EXPECT_EQ(gBattleMovePower, 30);
    CalculateMoveDamage(MOVE_WATER_GUN, 0, 1, TYPE_WATER, 0, FALSE, FALSE, TRUE);
    EXPECT_EQ(gBattleMovePower, 60);
    gBattleMons[0].hp = 500;
    gPlayerParty[0].box.teraType = 1 + TYPE_NORMAL;
    CalculateMoveDamage(MOVE_FLAIL, 0, 1, TYPE_NORMAL, 0, FALSE, FALSE, TRUE);
    EXPECT_EQ(gBattleMovePower, 20);
    gBattleMons[1].species = SPECIES_DIGLETT;
    gPlayerParty[0].box.teraType = 1 + TYPE_STELLAR;
    CalculateMoveDamage(MOVE_LOW_KICK, 0, 1, TYPE_FIGHTING, 0, FALSE, FALSE, TRUE);
    EXPECT_EQ(gBattleMovePower, 20);
    FreeBattleResources();
}

SINGLE_BATTLE_TEST("Kleen interactions fainting ends Tera without refunding the trainer's use")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { HP(1); TeraType(TYPE_FIRE); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE, tera: TRUE); MOVE(opponent, MOVE_TACKLE); SEND_OUT(player, 1); }
    } THEN {
        EXPECT_EQ(gBattleStruct->tera.isTerastallized[0], 0);
        EXPECT(gBattleStruct->tera.alreadyTerastallized[0]);
    }
}

TEST("Kleen interactions AI uses Tera Blast's physical category only when Terastallizing")
{
    u8 effectiveness;
    InitPredictionBattle();
    gEnemyParty[0].box.species = SPECIES_CHARIZARD;
    gEnemyParty[0].box.teraType = 1 + TYPE_NORMAL;
    gBattleMons[1].attack = 240;
    gBattleMons[1].spAttack = 60;
    s32 special = AI_CalcDamageSaveBattlers(MOVE_TERA_BLAST, 1, 0, &effectiveness, FALSE);
    AI_DATA->shouldTerastal[1] = TRUE;
    s32 physical = AI_CalcDamageSaveBattlers(MOVE_TERA_BLAST, 1, 0, &effectiveness, FALSE);
    EXPECT_GT(physical, 4 * special);
    EXPECT(!IsTerastallized(1));
    FreeBattleResources();
}

TEST("Kleen interactions AI evaluates the selected Max Move without borrowing another battler's power or category")
{
    u8 effectiveness;
    InitPredictionBattle();
    gBattlerAttacker = 0;
    gBattleMons[1].species = SPECIES_CINDERACE_GIGANTAMAX;
    gBattleMons[1].moves[0] = MOVE_TACKLE;
    gBattleMons[1].moves[1] = MOVE_EMBER;
    gBattleStruct->dynamax.dynamaxed[1] = TRUE;
    gBattleStruct->dynamax.activeSplit = SPLIT_PHYSICAL;
    gBattleStruct->chosenMovePositions[1] = 0;
    gBattleStruct->dynamax.baseMove[1] = MOVE_TACKLE;
    AI_CalcDamageSaveBattlers(MOVE_EMBER, 1, 0, &effectiveness, FALSE);
    EXPECT_EQ(gBattleMovePower, 160);
    EXPECT_EQ(gBattleStruct->dynamax.activeSplit, SPLIT_PHYSICAL);
    EXPECT_EQ(gBattleStruct->dynamax.baseMove[1], MOVE_TACKLE);
    EXPECT_EQ(gBattleStruct->chosenMovePositions[1], 0);
    FreeBattleResources();
}

TEST("Kleen interactions special Z powers match in selection and damage")
{
    static const struct { u16 move, zMove, power; } cases[] =
    {
        { MOVE_TRIPLE_KICK, MOVE_ALL_OUT_PUMMELING, 120 },
        { MOVE_DOUBLE_HIT, MOVE_BREAKNECK_BLITZ, 140 },
        { MOVE_MAGNITUDE, MOVE_TECTONIC_RAGE, 140 },
        { MOVE_LOW_KICK, MOVE_ALL_OUT_PUMMELING, 160 },
        { MOVE_REVERSAL, MOVE_ALL_OUT_PUMMELING, 160 },
        { MOVE_FLAIL, MOVE_BREAKNECK_BLITZ, 160 },
        { MOVE_RETURN, MOVE_BREAKNECK_BLITZ, 160 },
        { MOVE_FRUSTRATION, MOVE_BREAKNECK_BLITZ, 160 },
        { MOVE_ENDEAVOR, MOVE_BREAKNECK_BLITZ, 160 },
        { MOVE_NATURAL_GIFT, MOVE_BREAKNECK_BLITZ, 160 },
        { MOVE_TRUMP_CARD, MOVE_BREAKNECK_BLITZ, 160 },
        { MOVE_GRASS_KNOT, MOVE_BLOOM_DOOM, 160 },
        { MOVE_GYRO_BALL, MOVE_CORKSCREW_CRASH, 160 },
        { MOVE_HEAVY_SLAM, MOVE_CORKSCREW_CRASH, 160 },
        { MOVE_HEAT_CRASH, MOVE_INFERNO_OVERDRIVE, 160 },
        { MOVE_PUNISHMENT, MOVE_BLACK_HOLE_ECLIPSE, 160 },
        { MOVE_POWER_TRIP, MOVE_BLACK_HOLE_ECLIPSE, 160 },
        { MOVE_STORED_POWER, MOVE_SHATTERED_PSYCHE, 160 },
        { MOVE_FINAL_GAMBIT, MOVE_ALL_OUT_PUMMELING, 180 },
        { MOVE_THOUSAND_ARROWS, MOVE_TECTONIC_RAGE, 180 },
        { MOVE_LANDS_WRATH, MOVE_TECTONIC_RAGE, 185 },
        { MOVE_WRING_OUT, MOVE_BREAKNECK_BLITZ, 190 },
        { MOVE_CRUSH_GRIP, MOVE_BREAKNECK_BLITZ, 190 },
    };
    InitPredictionBattle();
    gBattlerAttacker = 1;
    gBattleMons[0].type2 = TYPE_MYSTERY; // Ground attacks must connect for power to be calculated.
    for (u32 i = 0; i < ARRAY_COUNT(cases); ++i)
    {
        u16 move = cases[i].move, zMove = cases[i].zMove;
        EXPECT_EQ(GetZMovePower(move, zMove), cases[i].power);
        gBattleStruct->zmove.active = TRUE;
        gBattleStruct->zmove.activeSplit = gBattleMoves[move].split;
        gBattleStruct->zmove.baseMoves[1] = move;
        CalculateMoveDamage(zMove, 1, 0, gBattleMoves[zMove].type, 0, FALSE, FALSE, TRUE);
        EXPECT_EQ(gBattleMovePower, cases[i].power);
    }
    FreeBattleResources();
}

TEST("Kleen interactions Max power honors per-move exceptions and leaves the queued category untouched")
{
    static const struct { u16 move, power; } cases[] =
    {
        { MOVE_DUAL_WINGBEAT, 130 }, { MOVE_GEAR_GRIND, 130 },
        { MOVE_SURGING_STRIKES, 130 }, { MOVE_FINAL_GAMBIT, 100 },
        { MOVE_ENDEAVOR, 130 }, { MOVE_ELECTRO_BALL, 130 },
        { MOVE_TERRAIN_PULSE, 130 }, { MOVE_WEATHER_BALL, 130 },
        { MOVE_DYNAMAX_CANNON, 140 }, { MOVE_RISING_VOLTAGE, 140 },
        { MOVE_TRIPLE_KICK, 80 }, { MOVE_TRIPLE_AXEL, 140 },
        { MOVE_EARTHQUAKE, 130 }, { MOVE_TACKLE, 90 },
    };
    InitPredictionBattle();
    gBattlerAttacker = 1;
    gBattleMons[0].type2 = TYPE_MYSTERY; // Ground attacks must connect for power to be calculated.
    gBattleStruct->dynamax.dynamaxed[1] = TRUE;
    gBattleStruct->dynamax.splits[1] = SPLIT_SPECIAL;
    for (u32 i = 0; i < ARRAY_COUNT(cases); ++i)
    {
        u16 move = cases[i].move;
        u16 maxMove = GetMaxMoveForSelection(1, move);
        gBattleMons[1].moves[0] = gBattleStruct->dynamax.baseMove[1] = move;
        gBattleStruct->dynamax.activeSplit = gBattleMoves[move].split;
        CalculateMoveDamage(maxMove, 1, 0, gBattleMoves[maxMove].type, 0, FALSE, FALSE, TRUE);
        EXPECT_EQ(gBattleMovePower, cases[i].power);
        EXPECT_EQ(gBattleStruct->dynamax.splits[1], SPLIT_SPECIAL);
    }
    FreeBattleResources();
}

TEST("Kleen interactions Rayquaza cannot Mega Evolve while Dynamaxed or Terastallized")
{
    InitPredictionBattle();
    gEnemyParty[0] = (struct Pokemon){.box.species = SPECIES_RAYQUAZA};
    gBattleMons[1].species = SPECIES_RAYQUAZA;
    gBattleMons[1].moves[0] = MOVE_DRAGON_ASCENT;
    EXPECT(CanMegaEvolve(1));
    gBattleStruct->dynamax.dynamaxed[1] = TRUE;
    EXPECT(!CanMegaEvolve(1));
    gBattleStruct->dynamax.dynamaxed[1] = FALSE;
    gBattleStruct->tera.isTerastallized[1] = 1;
    EXPECT(!CanMegaEvolve(1));
    gBattleStruct->tera.isTerastallized[1] = 0;
    EXPECT(CanMegaEvolve(1));
    FreeBattleResources();
}

DOUBLE_BATTLE_TEST("Kleen interactions simultaneous Mega requests cannot give one trainer two Megas")
{
    GIVEN {
        PLAYER(SPECIES_CHARIZARD) { Item(ITEM_CHARIZARDITE_X); }
        PLAYER(SPECIES_GARDEVOIR) { Item(ITEM_GARDEVOIRITE); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_CELEBRATE, megaEvolve: TRUE);
            MOVE(playerRight, MOVE_CELEBRATE, megaEvolve: TRUE);
        }
    } THEN {
        EXPECT_EQ((playerLeft->species == SPECIES_CHARIZARD_MEGA_X) + (playerRight->species == SPECIES_GARDEVOIR_MEGA), 1);
        EXPECT_EQ(gBattleStruct->mega.toEvolve, 0);
    }
}

TEST("Kleen interactions one trainer's Mega use leaves an independent partner free to evolve")
{
    InitPredictionBattle();
    gEnemyParty[1] = (struct Pokemon){.box.species = SPECIES_CHARIZARD, .box.heldItem = ITEM_CHARIZARDITE_X};
    gBattleMons[3].item = ITEM_CHARIZARDITE_X;
    gBattleStruct->mega.alreadyEvolved[1] = TRUE;
    EXPECT(!CanMegaEvolve(3));
    gBattleTypeFlags |= BATTLE_TYPE_TWO_OPPONENTS;
    EXPECT(CanMegaEvolve(3));
    FreeBattleResources();
}

SINGLE_BATTLE_TEST("Kleen interactions Stellar Transform fails but an ordinary Tera type still allows Transform")
{
    bool32 stellar;
    PARAMETRIZE { stellar = FALSE; }
    PARAMETRIZE { stellar = TRUE; }
    GIVEN {
        PLAYER(SPECIES_DITTO) { Ability(ABILITY_LIMBER); TeraType(stellar ? TYPE_STELLAR : TYPE_FIRE); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_TRANSFORM, tera: TRUE); }
    } THEN {
        EXPECT_EQ(!!(player->status2 & STATUS2_TRANSFORMED), !stellar);
        EXPECT_EQ(player->species, stellar ? SPECIES_DITTO : SPECIES_WOBBUFFET);
    }
}

SINGLE_BATTLE_TEST("Kleen interactions Transform cannot copy a Terastallized Ogerpon or Terapagos")
{
    u16 species;
    PARAMETRIZE { species = SPECIES_OGERPON_TEAL_MASK; }
    PARAMETRIZE { species = SPECIES_TERAPAGOS_TERASTAL; }
    GIVEN {
        PLAYER(SPECIES_DITTO) { Ability(ABILITY_LIMBER); }
        OPPONENT(species) { TeraType(species == SPECIES_OGERPON_TEAL_MASK ? TYPE_GRASS : TYPE_STELLAR); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_CELEBRATE, tera: TRUE); MOVE(player, MOVE_TRANSFORM); }
    } THEN {
        EXPECT(IsTerastallized(1));
        EXPECT_EQ(player->species, SPECIES_DITTO);
        EXPECT(!(player->status2 & STATUS2_TRANSFORMED));
    }
}

SINGLE_BATTLE_TEST("Kleen interactions Imposter stays inactive opposite Stellar Terapagos")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_DITTO) { Ability(ABILITY_IMPOSTER); }
        OPPONENT(SPECIES_TERAPAGOS_TERASTAL) { TeraType(TYPE_STELLAR); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_CELEBRATE, tera: TRUE); }
        TURN { SWITCH(player, 1); }
    } SCENE {
        NOT ABILITY_POPUP(player, ABILITY_IMPOSTER);
    } THEN {
        EXPECT_EQ(player->species, SPECIES_DITTO);
        EXPECT(!(player->status2 & STATUS2_TRANSFORMED));
    }
}

TEST("Kleen interactions a copy of Ogerpon or Terapagos cannot Terastallize")
{
    InitPredictionBattle();
    gBattleMons[1].status2 = STATUS2_TRANSFORMED;
    EXPECT(CanTerastallize(1));
    gBattleMons[1].species = SPECIES_OGERPON_HEARTHFLAME_MASK;
    EXPECT(!CanTerastallize(1));
    gBattleMons[1].species = SPECIES_TERAPAGOS_TERASTAL;
    EXPECT(!CanTerastallize(1));
    FreeBattleResources();
}

TEST("Kleen interactions two trainers on one side have separate Stellar boosts")
{
    InitPredictionBattle();
    gBattleTypeFlags |= BATTLE_TYPE_TWO_OPPONENTS;
    ExpendTypeStellarBoost(1, TYPE_FIRE);
    EXPECT(!IsTypeStellarBoosted(1, TYPE_FIRE));
    EXPECT(IsTypeStellarBoosted(3, TYPE_FIRE));
    EXPECT(IsTypeStellarBoosted(0, TYPE_FIRE));
    ExpendTypeStellarBoost(3, TYPE_WATER);
    EXPECT(IsTypeStellarBoosted(1, TYPE_WATER));
    EXPECT(!IsTypeStellarBoosted(3, TYPE_WATER));
    FreeBattleResources();
}

DOUBLE_BATTLE_TEST("Kleen interactions two requests from one trainer cannot spend Tera twice")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { TeraType(TYPE_FIRE); }
        PLAYER(SPECIES_WOBBUFFET) { TeraType(TYPE_WATER); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_CELEBRATE, tera: TRUE); MOVE(playerRight, MOVE_CELEBRATE, tera: TRUE); }
    } THEN {
        EXPECT_EQ(!!IsTerastallized(0) + !!IsTerastallized(2), 1);
        EXPECT_EQ(gBattleStruct->tera.toTera, 0);
    }
}

DOUBLE_BATTLE_TEST("Kleen interactions simultaneous Z requests from one trainer can only power one attack")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_NORMALIUM_Z); }
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_NORMALIUM_Z); }
    } WHEN {
        TURN {
            MOVE(opponentLeft, MOVE_SPLASH, zMove: TRUE);
            MOVE(opponentRight, MOVE_SPLASH, zMove: TRUE);
        }
    } THEN {
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK] + opponentRight->statStages[STAT_ATK], 2 * DEFAULT_STAT_STAGE + 3);
    }
}

DOUBLE_BATTLE_TEST("Kleen interactions simultaneous Dynamax requests leave the second move at its normal power")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_TACKLE, target: opponentLeft, dynamax: TRUE);
            MOVE(playerRight, MOVE_TACKLE, target: opponentRight, dynamax: TRUE);
        }
    } SCENE {
        MESSAGE("Wobbuffet used Max Strike!");
        MESSAGE("Wobbuffet used Tackle!");
    } THEN {
        EXPECT_EQ(!!IsDynamaxed(0) + !!IsDynamaxed(2), 1);
        EXPECT_EQ(gBattleStruct->dynamax.toDynamax, 0);
    }
}

TEST("Kleen interactions Max attacks and Max Guard keep the correct AI targets in doubles")
{
    InitPredictionBattle();
    EXPECT_EQ(AI_ChooseMoveTarget(1, 2, MOVE_HYPER_VOICE, 0), 0);
    gAbsentBattlerFlags = gBitTable[0];
    EXPECT_EQ(AI_ChooseMoveTarget(1, 2, MOVE_HYPER_VOICE, 0), 2);
    gAbsentBattlerFlags = 0;
    AI_DATA->shouldDynamax[1] = TRUE;
    EXPECT_EQ(AI_GetBattlerMoveTargetType(1, MOVE_HYPER_VOICE), MOVE_TARGET_SELECTED);
    EXPECT_EQ(AI_ChooseMoveTarget(1, 2, MOVE_HYPER_VOICE, RET_DYNAMAX), 2);
    EXPECT_EQ(AI_GetBattlerMoveTargetType(1, MOVE_HYPNOSIS), MOVE_TARGET_USER);
    EXPECT_EQ(AI_ChooseMoveTarget(1, 2, MOVE_HYPNOSIS, RET_DYNAMAX), 1);
    AI_DATA->shouldDynamax[1] = FALSE;
    gBattleStruct->dynamax.dynamaxed[1] = TRUE;
    EXPECT_EQ(AI_ChooseMoveTarget(1, 2, MOVE_HYPER_VOICE, 0), 2);
    FreeBattleResources();
}

TEST("Kleen interactions AI aims Z-Hyper Voice at the selected foe on either side")
{
    InitPredictionBattle();
    gBattleTypeFlags |= BATTLE_TYPE_MULTI;
    for (u32 user = 1; user <= 2; user++)
    {
        u32 target = user == 1 ? 2 : 3;
        gBattleMons[user].item = ITEM_NORMALIUM_Z;
        gBattleMons[user].moves[0] = MOVE_HYPER_VOICE;
        EXPECT_EQ(AI_ChooseMoveTarget(user, target, MOVE_HYPER_VOICE, 0), target);
        EXPECT_EQ(gBattleStruct->zmove.toBeUsed[user], MOVE_BREAKNECK_BLITZ);
        EXPECT_EQ(AI_GetBattlerMoveTargetType(user, MOVE_HYPER_VOICE), MOVE_TARGET_SELECTED);
    }
    FreeBattleResources();
}

TEST("Kleen interactions AI recognizes useful Z-status bonuses and skips redundant ones")
{
    InitPredictionBattle();
    gBattleMons[1].item = ITEM_PSYCHIUM_Z;
    gBattleMons[1].moves[0] = MOVE_HYPNOSIS;
    EXPECT(ShouldUseZMove(1, 0, MOVE_HYPNOSIS));
    gBattleMons[1].statStages[STAT_SPEED] = MAX_STAT_STAGE;
    EXPECT(!ShouldUseZMove(1, 0, MOVE_HYPNOSIS));
    gBattleMons[1].item = ITEM_NORMALIUM_Z;
    gBattleMons[1].moves[0] = MOVE_SPLASH;
    EXPECT_EQ(AI_ChooseMoveTarget(1, 2, MOVE_SPLASH, 0), 1);
    EXPECT_EQ(gBattleStruct->zmove.baseMoves[1], MOVE_SPLASH);
    FreeBattleResources();
}

TEST("Kleen interactions AI targets Eevee with Extreme Evoboost before Last Resort is usable")
{
    InitPredictionBattle();
    gBattleMons[1].species = SPECIES_EEVEE;
    gBattleMons[1].item = ITEM_EEVIUM_Z;
    gBattleMons[1].moves[0] = MOVE_LAST_RESORT;
    EXPECT_EQ(AI_ChooseMoveTarget(1, 0, MOVE_LAST_RESORT, 0), 1);
    EXPECT_EQ(gBattleStruct->zmove.toBeUsed[1], MOVE_EXTREME_EVOBOOST);
    FreeBattleResources();
}

TEST("Kleen interactions AI expects Max and damaging Z attacks to skip the ordinary accuracy roll")
{
    InitPredictionBattle();
    EXPECT(!IsMoveEncouragedToHit(1, 0, MOVE_BLIZZARD));
    AI_DATA->shouldDynamax[1] = TRUE;
    EXPECT(IsMoveEncouragedToHit(1, 0, MOVE_BLIZZARD));
    AI_DATA->shouldDynamax[1] = FALSE;
    AI_DATA->holdEffects[1] = HOLD_EFFECT_Z_CRYSTAL;
    gBattleMons[1].item = ITEM_ICIUM_Z;
    EXPECT(IsMoveEncouragedToHit(1, 0, MOVE_BLIZZARD));
    gBattleMons[1].item = ITEM_PSYCHIUM_Z;
    EXPECT(!IsMoveEncouragedToHit(1, 0, MOVE_HYPNOSIS));
    FreeBattleResources();
}

TEST("Kleen interactions AI projects Stellar Starstorm without changing Terapagos on the field")
{
    u8 effectiveness;
    InitPredictionBattle();
    gEnemyParty[0].box.species = SPECIES_TERAPAGOS_TERASTAL;
    gEnemyParty[0].box.teraType = 1 + TYPE_STELLAR;
    gBattleMons[1].species = SPECIES_TERAPAGOS_TERASTAL;
    gBattleMons[1].attack = 240;
    gBattleMons[1].spAttack = 60;
    EXPECT_EQ(AI_GetBattlerMoveTargetType(1, MOVE_TERA_STARSTORM), MOVE_TARGET_SELECTED);
    AI_DATA->shouldTerastal[1] = TRUE;
    EXPECT_EQ(AI_GetBattlerMoveTargetType(1, MOVE_TERA_STARSTORM), MOVE_TARGET_BOTH);
    s32 forecast = AI_CalcDamageSaveBattlers(MOVE_TERA_STARSTORM, 1, 0, &effectiveness, FALSE);
    EXPECT_EQ(gBattleMons[1].species, SPECIES_TERAPAGOS_TERASTAL);
    EXPECT(!IsTerastallized(1));
    AI_DATA->shouldTerastal[1] = FALSE;
    gBattleMons[1].species = SPECIES_TERAPAGOS_STELLAR;
    gBattleStruct->tera.isTerastallized[B_SIDE_OPPONENT] = 1;
    EXPECT_EQ(AI_GetBattlerMoveTargetType(1, MOVE_TERA_STARSTORM), MOVE_TARGET_BOTH);
    EXPECT_GT(forecast, 0);
    EXPECT_EQ(forecast, AI_CalcDamageSaveBattlers(MOVE_TERA_STARSTORM, 1, 0, &effectiveness, FALSE));
    FreeBattleResources();
}

SINGLE_BATTLE_TEST("Kleen interactions Gravity stops Z-Magnet Rise after its evasion boost")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(200); }
        OPPONENT(SPECIES_WOBBUFFET) {
            Speed(100);
            Item(ITEM_ELECTRIUM_Z);
            Moves(MOVE_MAGNET_RISE, MOVE_TACKLE);
        }
    } WHEN {
        TURN { MOVE(player, MOVE_GRAVITY); MOVE(opponent, MOVE_MAGNET_RISE, zMove: TRUE); }
    } SCENE {
        MESSAGE("But it failed!");
    } THEN {
        EXPECT_EQ(opponent->statStages[STAT_EVASION], DEFAULT_STAT_STAGE + 1);
        EXPECT(!(gStatuses3[1] & STATUS3_MAGNET_RISE));
        EXPECT(gBattleStruct->zmove.used[1]);
        EXPECT_EQ(opponent->pp[0], gBattleMoves[MOVE_MAGNET_RISE].pp - 1);
    }
}

SINGLE_BATTLE_TEST("Kleen interactions Psychic Terrain names Hypnosis, charges PP and preserves the Z bonus")
{
    bool32 powered;
    PARAMETRIZE { powered = FALSE; }
    PARAMETRIZE { powered = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_TORNADUS) {
            Item(ITEM_PSYCHIUM_Z);
            Ability(ABILITY_PRANKSTER);
            Moves(MOVE_HYPNOSIS, MOVE_SPLASH);
        }
    } WHEN {
        TURN { MOVE(player, MOVE_PSYCHIC_TERRAIN); MOVE(opponent, MOVE_SPLASH); }
        TURN { MOVE(opponent, MOVE_HYPNOSIS, zMove: powered); }
    } SCENE {
        MESSAGE("Foe Tornadus cannot use Hypnosis!");
    } THEN {
        EXPECT_EQ(opponent->pp[0], gBattleMoves[MOVE_HYPNOSIS].pp - 1);
        EXPECT_EQ(opponent->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + powered);
        EXPECT_EQ(gBattleStruct->zmove.used[1], powered);
        EXPECT(!(player->status1 & STATUS1_SLEEP));
    }
}
