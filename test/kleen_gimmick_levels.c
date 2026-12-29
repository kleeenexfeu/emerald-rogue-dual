#include "global.h"
#include "test/battle.h"
#include "battle_main.h"
#include "battle_ai_util.h"
#include "constants/hold_effects.h"
#include "main.h"
#include "party_menu.h"
#include "battle_util.h"
#include "event_data.h"
#include "rogue_settings.h"
#include "rogue_trainers.h"
#include "rogue_baked.h"
#include "rogue_controller.h"

// Kleen | Exercise the real EXP controller, then run the same party cleanup
// as the overworld transition. The recorded party is the pre-battle copy.
WILD_BATTLE_TEST("Kleen recheck level gains survive Mega, Tera, Primal and Ultra forms")
{
    u32 base, active, item;
    PARAMETRIZE { base = SPECIES_CHARIZARD; active = SPECIES_CHARIZARD_MEGA_X; item = ITEM_CHARIZARDITE_X; }
    PARAMETRIZE { base = SPECIES_MAREEP; active = SPECIES_PIKIN_MEGA; item = ITEM_NONE; }
    PARAMETRIZE { base = SPECIES_WOBBUFFET; active = SPECIES_WOBBUFFET; item = ITEM_NONE; }
    PARAMETRIZE { base = SPECIES_OGERPON_WELLSPRING_MASK; active = SPECIES_OGERPON_WELLSPRING_MASK_TERA; item = ITEM_WELLSPRING_MASK; }
    PARAMETRIZE { base = SPECIES_TERAPAGOS_NORMAL; active = SPECIES_TERAPAGOS_STELLAR; item = ITEM_NONE; }
    PARAMETRIZE { base = SPECIES_GROUDON; active = SPECIES_GROUDON_PRIMAL; item = ITEM_RED_ORB; }
    PARAMETRIZE { base = SPECIES_NECROZMA_DUSK_MANE; active = SPECIES_NECROZMA_ULTRA; item = ITEM_ULTRANECROZIUM_Z; }
    GIVEN {
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        PLAYER(base) {
            Level(2); HP(3); Speed(5); Item(item);
            if (base == SPECIES_WOBBUFFET) TeraType(TYPE_FIRE);
            if (base == SPECIES_MAREEP) Moves(MOVE_TACKLE, MOVE_HURRICANE);
        }
        OPPONENT(SPECIES_CATERPIE) { Level(5); HP(1); Speed(80); }
    } WHEN {
        TURN {
            MOVE(opponent, MOVE_SPLASH);
            if (base == SPECIES_CHARIZARD || base == SPECIES_MAREEP)
                MOVE(player, MOVE_TACKLE, megaEvolve: TRUE);
            else if (base == SPECIES_NECROZMA_DUSK_MANE)
                MOVE(player, MOVE_TACKLE, ultraBurst: TRUE);
            else if (base == SPECIES_GROUDON)
                MOVE(player, MOVE_TACKLE);
            else
                MOVE(player, MOVE_TACKLE, tera: TRUE);
        }
    } THEN {
        struct Pokemon *mon = &gPlayerParty[0];
        struct Pokemon expected = PLAYER_PARTY[0];
        u32 gainedExp = GetMonData(mon, MON_DATA_EXP, NULL);
        u32 missing = expected.maxHP - expected.hp;
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
        EXPECT_GT(mon->level, 3);
        EXPECT_EQ(player->species, active);
        EXPECT_EQ(GetMonData(mon, MON_DATA_SPECIES, NULL), active);
        EXPECT_EQ(player->level, mon->level);
        EXPECT_EQ(player->hp, mon->hp);
        EXPECT_EQ(player->maxHP, mon->maxHP);
        EXPECT_EQ(player->maxHP - player->hp, missing);
        EXPECT_EQ(player->attack, GetMonData(mon, MON_DATA_ATK, NULL));
        EXPECT_EQ(player->spAttack, GetMonData(mon, MON_DATA_SPATK, NULL));
        EXPECT_EQ(player->experience, gainedExp);
        if (base == SPECIES_WOBBUFFET)
            EXPECT_EQ(GetBattlerType(0, 0, FALSE), TYPE_FIRE);
        SetMonData(&expected, MON_DATA_EXP, &gainedExp);
        CalculateMonStats(&expected);
        RestorePartyAfterBattle();
        EXPECT_EQ(GetMonData(mon, MON_DATA_SPECIES, NULL), base);
        EXPECT_EQ(GetMonData(mon, MON_DATA_EXP, NULL), gainedExp);
        EXPECT_EQ(mon->level, expected.level);
        EXPECT_EQ(mon->maxHP, expected.maxHP);
        EXPECT_EQ(mon->hp, expected.hp);
        EXPECT_EQ(GetMonData(mon, MON_DATA_HELD_ITEM, NULL), item);
        EXPECT_EQ(GetMonData(mon, MON_DATA_ATK, NULL), GetMonData(&expected, MON_DATA_ATK, NULL));
        EXPECT_EQ(gBattleStruct->changedSpecies[B_SIDE_PLAYER][0], SPECIES_NONE);
    }
}

SINGLE_BATTLE_TEST("Kleen recheck Stellar Terapagos loses only its temporary HP when battle ends")
{
    u32 hp, expected;
    PARAMETRIZE { hp = 0; expected = 0; }
    PARAMETRIZE { hp = 1; expected = 1; }
    PARAMETRIZE { hp = 69; expected = 1; }
    PARAMETRIZE { hp = 100; expected = 30; }
    GIVEN {
        PLAYER(SPECIES_TERAPAGOS_NORMAL) { Level(50); Ability(ABILITY_TERA_SHIFT); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE, tera: TRUE); }
    } THEN {
        EXPECT_EQ(player->species, SPECIES_TERAPAGOS_STELLAR);
        EXPECT_EQ(player->maxHP, PLAYER_PARTY[0].maxHP + 70);
        // Recreate the HP pool just before cleanup, including exhaustion.
        player->hp = gPlayerParty[0].hp = hp;
        RestorePartyAfterBattle();
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_SPECIES, NULL), SPECIES_TERAPAGOS_NORMAL);
        EXPECT_EQ(gPlayerParty[0].maxHP, PLAYER_PARTY[0].maxHP);
        EXPECT_EQ(gPlayerParty[0].hp, expected);
    }
}

// Kleen | THEN normally sees the last turn before restoration. Run the
// production cleanup and the wild-battle hook to check what leaves battle.
WILD_BATTLE_TEST("Kleen recheck Dynamax ends at the earned level with normal HP after a win")
{
    u32 species;
    bool32 damaged;
    PARAMETRIZE { species = SPECIES_WOBBUFFET; damaged = FALSE; }
    PARAMETRIZE { species = SPECIES_WOBBUFFET; damaged = TRUE; }
    PARAMETRIZE { species = SPECIES_CHARIZARD; damaged = FALSE; }
    PARAMETRIZE { species = SPECIES_CHARIZARD; damaged = TRUE; }
    GIVEN {
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        PLAYER(species) { Level(2); Speed(5); if (damaged) HP(3); }
        OPPONENT(SPECIES_CATERPIE) { Level(5); HP(1); Speed(80); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SPLASH); MOVE(player, MOVE_TACKLE, dynamax: TRUE); }
    } THEN {
        struct Pokemon *mon = &gPlayerParty[0];
        u32 level = Rogue_CalculatePlayerMonLvl();
        u32 exp = Rogue_ModifyExperienceTables(gSpeciesInfo[species].growthRate, level);
        u32 normalMax = ((2 * gSpeciesInfo[species].baseHP + mon->box.hpIV + mon->box.hpEV / 4) * level) / 100 + level + 10;
        u32 missing = (3 * PLAYER_PARTY[0].maxHP + 1) / 2 - (3 * PLAYER_PARTY[0].hp + 1) / 2;
        u32 normalHP = (2 * ((3 * normalMax + 1) / 2 - missing) + 1) / 3;
        EXPECT_EQ(gBattleOutcome, B_OUTCOME_WON);
        EXPECT(IsDynamaxed(0));
        EXPECT_EQ(IsGigantamaxed(0), species == SPECIES_CHARIZARD);
        EXPECT_GT(level, 3);
        EXPECT_EQ(player->level, level);
        EXPECT_EQ(player->experience, exp);
        EXPECT_EQ(player->maxHP, (3 * normalMax + 1) / 2);
        EXPECT_EQ(player->maxHP - player->hp, missing);
        RestorePartyAfterBattle();
        Rogue_Battle_EndWildBattle();
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
        EXPECT(!IsDynamaxed(0));
        EXPECT_EQ(gBattleStruct->dynamax.dynamaxTurns[0], 0);
        EXPECT_EQ(gBattleStruct->changedSpecies[B_SIDE_PLAYER][0], SPECIES_NONE);
        EXPECT_EQ((u32)mon->box.species, species);
        EXPECT_EQ((u32)mon->box.experience, exp);
        EXPECT_EQ(mon->level, level);
        EXPECT_EQ(mon->maxHP, normalMax);
        EXPECT_EQ(mon->hp, normalHP);
    }
}

// Exercise the capture and item-escape paths with an active multiplier.
// The test controller can request Dynamax even if the wild menu disables it.
WILD_BATTLE_TEST("Kleen recheck a catch or escape removes Gigantamax without healing or losing EXP")
{
    bool32 catchMon;
    PARAMETRIZE { catchMon = TRUE; }
    PARAMETRIZE { catchMon = FALSE; }
    GIVEN {
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        PLAYER(SPECIES_CHARIZARD) { HP(100); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE, dynamax: TRUE); MOVE(opponent, MOVE_DRAGON_RAGE); }
        TURN { USE_ITEM(player, catchMon ? ITEM_MASTER_BALL : ITEM_POKE_TOY); }
    } SCENE {
        MESSAGE("Charizard used Max Strike!");
        HP_BAR(player, damage: 40);
    } THEN {
        EXPECT_EQ(gBattleOutcome, catchMon ? B_OUTCOME_CAUGHT : B_OUTCOME_RAN);
        RestorePartyAfterBattle();
        Rogue_Battle_EndWildBattle();
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
        EXPECT(!IsDynamaxed(0));
        EXPECT_EQ(gBattleStruct->dynamax.dynamaxTurns[0], 0);
        EXPECT_EQ(gBattleStruct->changedSpecies[B_SIDE_PLAYER][0], SPECIES_NONE);
        EXPECT_EQ((u32)gPlayerParty[0].box.species, SPECIES_CHARIZARD);
        EXPECT_EQ((u32)gPlayerParty[0].box.experience, (u32)PLAYER_PARTY[0].box.experience);
        EXPECT_EQ(gPlayerParty[0].level, PLAYER_PARTY[0].level);
        EXPECT_EQ(gPlayerParty[0].maxHP, PLAYER_PARTY[0].maxHP);
        EXPECT_EQ(gPlayerParty[0].hp, 73);
        EXPECT_EQ(gPlayerPartyCount, catchMon ? 2 : 1);
        if (catchMon)
            EXPECT_EQ((u32)gPlayerParty[1].box.species, SPECIES_WOBBUFFET);
    }
}

WILD_BATTLE_TEST("Kleen recheck a partial EXP award updates live and stored EXP before Dynamax ends")
{
    GIVEN {
        Rogue_SetConfigToggle(CONFIG_TOGGLE_OVER_LVL, TRUE);
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        PLAYER(SPECIES_WOBBUFFET) { Level(Rogue_CalculateBossMonLvl()); }
        OPPONENT(SPECIES_CATERPIE) { HP(1); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE, dynamax: TRUE); }
    } THEN {
        u32 level = Rogue_CalculateBossMonLvl();
        u32 start = Rogue_ModifyExperienceTables(GROWTH_MEDIUM_FAST, level);
        u32 step = Rogue_ModifyExperienceTables(GROWTH_MEDIUM_FAST, level + 1) - start;
        u32 expected = start + step * 34 / 100;
        EXPECT_EQ(player->level, level);
        EXPECT_EQ(player->experience, expected);
        RestorePartyAfterBattle();
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
        Rogue_SetConfigToggle(CONFIG_TOGGLE_OVER_LVL, FALSE);
        EXPECT_EQ(gPlayerParty[0].level, level);
        EXPECT_EQ((u32)gPlayerParty[0].box.experience, expected);
        EXPECT_EQ(gPlayerParty[0].maxHP, PLAYER_PARTY[0].maxHP);
        EXPECT_EQ(gPlayerParty[0].hp, gPlayerParty[0].maxHP);
    }
}

WILD_BATTLE_TEST("Kleen recheck transformed Ditto keeps copied stats while leveling in Dynamax")
{
    bool32 dynamax;
    PARAMETRIZE { dynamax = FALSE; }
    PARAMETRIZE { dynamax = TRUE; }
    GIVEN {
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        PLAYER(SPECIES_DITTO) { Level(2); Speed(5); Ability(ABILITY_IMPOSTER); Moves(MOVE_TRANSFORM, MOVE_TACKLE); }
        OPPONENT(SPECIES_WOBBUFFET) { Level(5); HP(1); Attack(75); Speed(80); Moves(MOVE_SPLASH, MOVE_TACKLE); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SPLASH); MOVE(player, MOVE_TACKLE, dynamax: dynamax); }
    } THEN {
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
        EXPECT_EQ(player->species, SPECIES_WOBBUFFET);
        EXPECT_EQ(IsDynamaxed(0), dynamax);
        EXPECT_EQ(player->moves[1], MOVE_TACKLE);
        EXPECT_EQ(player->pp[1], 4);
        EXPECT_EQ(opponent->hp, 0);
        EXPECT_GT(gPlayerParty[0].level, 3);
        EXPECT_EQ(player->level, gPlayerParty[0].level);
        EXPECT_EQ(player->attack, 75);
        EXPECT_EQ(player->speed, 80);
        EXPECT_EQ(player->hp, player->maxHP);
    }
}

// Kleen | Both fused forms learn Stealth Rock at 8. The temporary
// Ultra form lists Slash at 7 and Stored Power at 13 instead.
WILD_BATTLE_TEST("Kleen recheck Ultra Burst keeps the fused form's level-up moves")
{
    u32 base;
    bool32 burst;
    PARAMETRIZE { base = SPECIES_NECROZMA_DUSK_MANE; burst = FALSE; }
    PARAMETRIZE { base = SPECIES_NECROZMA_DUSK_MANE; burst = TRUE; }
    PARAMETRIZE { base = SPECIES_NECROZMA_DAWN_WINGS; burst = TRUE; }
    GIVEN {
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        PLAYER(base) { Level(6); Moves(MOVE_TACKLE); Item(ITEM_ULTRANECROZIUM_Z); Speed(5); }
        OPPONENT(SPECIES_CATERPIE) { Level(5); HP(1); Speed(80); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SPLASH); MOVE(player, MOVE_TACKLE, ultraBurst: burst); }
    } THEN {
        struct Pokemon *mon = &gPlayerParty[0];
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
        EXPECT_EQ(player->species, burst ? SPECIES_NECROZMA_ULTRA : base);
        EXPECT_GT(mon->level, 7);
        EXPECT_EQ(GetMonData(mon, MON_DATA_MOVE2, NULL), MOVE_STEALTH_ROCK);
        RestorePartyAfterBattle();
        EXPECT_EQ(GetMonData(mon, MON_DATA_SPECIES, NULL), base);
        EXPECT_EQ(GetMonData(mon, MON_DATA_MOVE2, NULL), MOVE_STEALTH_ROCK);
        EXPECT_EQ(GetMonData(mon, MON_DATA_PP2, NULL), gBattleMoves[MOVE_STEALTH_ROCK].pp);
    }
}

// Kleen | A switched-out party member gets catch-up EXP through its
// replacement's controller. Only the recipient's level and EXP change.
WILD_BATTLE_TEST("Kleen recheck a benched Mega or Stellar form earns levels without changing its replacement's EXP")
{
    bool32 mega;
    PARAMETRIZE { mega = TRUE; }
    PARAMETRIZE { mega = FALSE; }
    GIVEN {
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        PLAYER(mega ? SPECIES_MAREEP : SPECIES_TERAPAGOS_NORMAL) {
            Level(2); HP(3); Speed(5);
            Moves(MOVE_CELEBRATE, MOVE_HURRICANE);
        }
        PLAYER(SPECIES_WOBBUFFET) { Level(20); Speed(30); }
        OPPONENT(SPECIES_CATERPIE) { Level(5); HP(1); Speed(80); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SPLASH); MOVE(player, MOVE_CELEBRATE, megaEvolve: mega, tera: !mega); }
        TURN { SWITCH(player, 1); MOVE(opponent, MOVE_SPLASH); }
        TURN { MOVE(opponent, MOVE_SPLASH); MOVE(player, MOVE_TACKLE); }
    } THEN {
        struct Pokemon *mon = &gPlayerParty[0];
        u32 level = Rogue_CalculatePlayerMonLvl();
        u32 missing = PLAYER_PARTY[0].maxHP - PLAYER_PARTY[0].hp;
        EXPECT_EQ(gBattlerPartyIndexes[0], 1);
        EXPECT_EQ(player->experience, (u32)PLAYER_PARTY[1].box.experience);
        EXPECT_EQ(player->level, 20);
        EXPECT_EQ(GetMonData(mon, MON_DATA_SPECIES, NULL), mega ? SPECIES_PIKIN_MEGA : SPECIES_TERAPAGOS_STELLAR);
        EXPECT_EQ(mon->level, level);
        EXPECT_EQ(mon->maxHP - mon->hp, missing);
        RestorePartyAfterBattle();
        Rogue_Battle_EndWildBattle();
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
        EXPECT_EQ(GetMonData(mon, MON_DATA_SPECIES, NULL), mega ? SPECIES_MAREEP : SPECIES_TERAPAGOS_NORMAL);
        EXPECT_EQ(mon->level, level);
        EXPECT_EQ(mon->maxHP - mon->hp, missing);
        EXPECT_EQ((u32)gPlayerParty[1].box.experience, (u32)PLAYER_PARTY[1].box.experience);
    }
}

extern void TestReleaseForCatch(u8 slot);

// Kleen | Two successive switches produce a three-way permutation. The
// active Pokemon appears first in the menu but was third in the field.
WILD_BATTLE_TEST("Kleen recheck a full-party catch replaces a transformed lead after two switches")
{
    bool32 mega;
    PARAMETRIZE { mega = TRUE; }
    PARAMETRIZE { mega = FALSE; }
    GIVEN {
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        PLAYER(SPECIES_BULBASAUR) { Item(ITEM_LEFTOVERS); }
        PLAYER(SPECIES_PIKACHU);
        PLAYER(SPECIES_CHARIZARD) { Item(mega ? ITEM_CHARIZARDITE_X : ITEM_CHARCOAL); }
        PLAYER(SPECIES_SQUIRTLE);
        PLAYER(SPECIES_PIDGEY);
        PLAYER(SPECIES_RATTATA);
        OPPONENT(SPECIES_CATERPIE);
    } WHEN {
        TURN { SWITCH(player, 1); }
        TURN { SWITCH(player, 2); }
        TURN {
            if (mega)
                MOVE(player, MOVE_CELEBRATE, megaEvolve: TRUE);
            else
                MOVE(player, MOVE_CELEBRATE, dynamax: TRUE);
        }
    } THEN {
        u32 i;
        u32 hp = gEnemyParty[0].hp;
        bool32 wasInBattle = gMain.inBattle;
        EXPECT_EQ(gBattlerPartyIndexes[0], 2);
        EXPECT_EQ(player->species, mega ? SPECIES_CHARIZARD_MEGA_X : SPECIES_CHARIZARD_GIGANTAMAX);
        EXPECT_EQ(gBattleStruct->changedSpecies[B_SIDE_PLAYER][2], SPECIES_CHARIZARD);
        EXPECT_EQ(CalculatePlayerPartyCount(), PARTY_SIZE);

        // Recorded battles bypass the release decision. Recreate the menu
        // ordering and remembered held items supplied by the run controller.
        gMain.inBattle = TRUE;
        gBattlePartyCurrentOrder[0] = 0x20;
        gBattlePartyCurrentOrder[1] = 0x13;
        gBattlePartyCurrentOrder[2] = 0x45;
        for (i = 0; i < PARTY_SIZE; i++)
            gRogueRun.partyHeldItems[i] = GetMonData(&gPlayerParty[i], MON_DATA_HELD_ITEM, NULL);
        gPlayerParty[2].rogueExtraData.isSafariIllegal = FALSE;
        gRogueProgressPtr->safariMons[0].species = SPECIES_NONE;
        TestReleaseForCatch(0);
        gMain.inBattle = wasInBattle;
        EXPECT_EQ(GetMonData(&gPlayerParty[2], MON_DATA_SPECIES, NULL), SPECIES_NONE);
        EXPECT_EQ(GiveMonToPlayer(&gEnemyParty[0]), MON_GIVEN_TO_PARTY);
        gBattleOutcome = B_OUTCOME_CAUGHT;
        RestorePartyAfterBattle();
        Rogue_Battle_EndWildBattle();
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);

        EXPECT_EQ(gPlayerPartyCount, PARTY_SIZE);
        EXPECT_EQ(GetMonData(&gPlayerParty[2], MON_DATA_SPECIES, NULL), SPECIES_CATERPIE);
        EXPECT_EQ(GetMonData(&gPlayerParty[2], MON_DATA_HELD_ITEM, NULL), ITEM_NONE);
        EXPECT_EQ(gPlayerParty[2].hp, hp);
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_SPECIES, NULL), SPECIES_BULBASAUR);
        EXPECT_EQ(GetMonData(&gPlayerParty[1], MON_DATA_SPECIES, NULL), SPECIES_PIKACHU);
        EXPECT_EQ(gRogueRun.partyHeldItems[0], ITEM_LEFTOVERS);
        EXPECT_EQ(gRogueRun.partyHeldItems[2], ITEM_NONE);
        EXPECT_EQ((u32)gRogueProgressPtr->safariMons[0].species, SPECIES_CHARIZARD);
    }
}

WILD_BATTLE_TEST("Kleen recheck wild Tera permission expires without consuming the next battle's gimmick")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { TeraType(TYPE_FIRE); }
        OPPONENT(SPECIES_CATERPIE) { HP(1); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE, tera: TRUE); }
    } THEN {
        EXPECT(IsTerastallized(0));
        FlagSet(FLAG_ROGUE_TERASTALLIZE_BATTLE);
        RestorePartyAfterBattle();
        Rogue_Battle_EndWildBattle();
        EXPECT(!FlagGet(FLAG_ROGUE_TERASTALLIZE_BATTLE));
    }
}

// Kleen | The EXP controller can be driving the partner or a benched mon.
// Both start as Lapras with 190 maximum HP at Lv. 50 and reach 370 at 100.
TEST("Kleen recheck Dynamax doubles EXP follows the actual party slot and leaves the bench unboosted")
{
    struct Pokemon *active = &gPlayerParty[1];
    struct Pokemon *bench = &gPlayerParty[2];
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    gBattlersCount = 4;
    AllocateBattleResources();
    for (u32 i = 0; i < gBattlersCount; ++i)
    {
        gBattlerPositions[i] = i;
        gBattlerPartyIndexes[i] = i / 2;
    }
    *active = (struct Pokemon){0};
    active->box.species = SPECIES_LAPRAS;
    active->box.experience = Rogue_ModifyExperienceTables(gSpeciesInfo[SPECIES_LAPRAS].growthRate, 50);
    CalculateMonStats(active);
    EXPECT_EQ(active->maxHP, 190);
    active->hp = 150;
    *bench = *active;
    gBattleMons[2] = (struct BattlePokemon){.species = SPECIES_LAPRAS, .hp = 225, .maxHP = 285};
    gBattleStruct->dynamax.dynamaxed[2] = TRUE;
    active->maxHP = 285;
    active->hp = 225;
    active->box.experience = bench->box.experience = Rogue_ModifyExperienceTables(gSpeciesInfo[SPECIES_LAPRAS].growthRate, 100);

    RecalculateMonStatsInBattle(0, active);
    EXPECT_EQ(active->maxHP, 555);
    EXPECT_EQ(active->hp, 495);
    EXPECT_EQ(gBattleMons[2].hp, 495);
    EXPECT_EQ(gBattleMons[2].maxHP, 555);
    RecalculateMonStatsInBattle(2, bench);
    EXPECT_EQ(bench->maxHP, 370);
    EXPECT_EQ(bench->hp, 330);
    EXPECT_EQ(gBattleMons[2].hp, 495);
    EXPECT_EQ(gBattleMons[2].maxHP, 555);
    FreeBattleResources();
}

// Kleen | A trainer battle awards EXP with a second opponent still alive.
// Seismic Toss hits the boosted pool before the KO. Stop at distinct
// points so a later switch or cleanup cannot conceal an earlier error.
enum { AFTER_KO, ON_BENCH, BACK_IN, EXPIRED };

AI_SINGLE_BATTLE_TEST("Kleen switch Charizard takes damage, earns several levels in G-Max and switches early")
{
    u32 stage, hit;
    PARAMETRIZE { stage = AFTER_KO; hit = 7; }
    PARAMETRIZE { stage = ON_BENCH; hit = 7; }
    PARAMETRIZE { stage = BACK_IN; hit = 7; }
    PARAMETRIZE { stage = EXPIRED; hit = 7; }
    PARAMETRIZE { stage = BACK_IN; hit = 8; }
    PARAMETRIZE { stage = BACK_IN; hit = 9; }
    GIVEN {
        AI_FLAGS(0);
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        PLAYER(SPECIES_CHARIZARD) { Level(2); Speed(5); Moves(MOVE_EMBER, MOVE_CELEBRATE); }
        PLAYER(SPECIES_WYNAUT) { Level(20); Speed(30); }
        OPPONENT(SPECIES_CATERPIE) { Level(hit); Speed(80); HP(1); Moves(MOVE_SEISMIC_TOSS); }
        OPPONENT(SPECIES_MAGIKARP) { Level(20); Speed(70); Moves(MOVE_SPLASH); }
    } WHEN {
        TURN {
            EXPECT_MOVE(opponent, MOVE_SEISMIC_TOSS);
            MOVE(player, MOVE_EMBER, dynamax: TRUE);
            EXPECT_SEND_OUT(opponent, 1);
        }
        if (stage == ON_BENCH || stage == BACK_IN) {
            TURN { SWITCH(player, 1); }
            if (stage == BACK_IN) {
                TURN { SWITCH(player, 0); }
            }
        } else if (stage == EXPIRED) {
            TURN { MOVE(player, MOVE_CELEBRATE); }
            TURN { MOVE(player, MOVE_CELEBRATE); }
        }
    } SCENE {
        HP_BAR(player, damage: hit);
        MESSAGE("Charizard used G-Max Wildfire!");
    } THEN {
        struct Pokemon *mon = &gPlayerParty[0];
        struct Pokemon normal = PLAYER_PARTY[0];
        u32 level = Rogue_CalculatePlayerMonLvl();
        u32 exp = Rogue_ModifyExperienceTables(gSpeciesInfo[SPECIES_CHARIZARD].growthRate, level);
        u32 boosted, hp;
        SetMonData(&normal, MON_DATA_EXP, &exp);
        CalculateMonStats(&normal);
        boosted = (3 * normal.maxHP + 1) / 2;
        hp = (2 * (boosted - hit) + 1) / 3;
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
        EXPECT_GT(level, 3);
        EXPECT_EQ(mon->level, level);
        EXPECT_EQ((u32)mon->box.experience, exp);
        EXPECT_EQ(GetMonData(mon, MON_DATA_MOVE3, NULL), MOVE_DRAGON_BREATH);
        EXPECT_EQ((u32)mon->box.species, stage == AFTER_KO ? SPECIES_CHARIZARD_GIGANTAMAX : SPECIES_CHARIZARD);
        EXPECT_EQ(mon->maxHP, stage == AFTER_KO ? boosted : normal.maxHP);
        EXPECT_EQ(mon->hp, stage == AFTER_KO ? boosted - hit : hp);
        EXPECT_EQ(IsDynamaxed(0), stage == AFTER_KO);
        EXPECT_EQ(gBattleStruct->dynamax.dynamaxTurns[0], stage == AFTER_KO ? 2 : 0);
        EXPECT(gBattleStruct->dynamax.alreadyDynamaxed[B_SIDE_PLAYER]);
        EXPECT_EQ(gBattlerPartyIndexes[0], stage == ON_BENCH ? 1 : 0);
        EXPECT_EQ(player->level, gPlayerParty[gBattlerPartyIndexes[0]].level);
        EXPECT_EQ(player->hp, gPlayerParty[gBattlerPartyIndexes[0]].hp);
        EXPECT_EQ(player->maxHP, gPlayerParty[gBattlerPartyIndexes[0]].maxHP);
        EXPECT_EQ(player->experience, (u32)gPlayerParty[gBattlerPartyIndexes[0]].box.experience);
        EXPECT_EQ(gPlayerParty[1].hp, PLAYER_PARTY[1].hp);
        EXPECT_EQ(gPlayerParty[1].maxHP, PLAYER_PARTY[1].maxHP);
        EXPECT_EQ(GetMonData(mon, MON_DATA_PP1, NULL), gBattleMoves[MOVE_EMBER].pp - 1);
        RestorePartyAfterBattle();
        EXPECT_EQ((u32)mon->box.species, SPECIES_CHARIZARD);
        EXPECT_EQ(mon->level, level);
        EXPECT_EQ((u32)mon->box.experience, exp);
        EXPECT_EQ(mon->maxHP, normal.maxHP);
        EXPECT_EQ(mon->hp, hp);
        EXPECT_EQ(gBattleStruct->changedSpecies[B_SIDE_PLAYER][0], SPECIES_NONE);
    }
}

// Kleen | These effects are fractions of normal max HP. Use 160 -> 240
// so an accidental use of the enlarged pool is visible without rounding.
SINGLE_BATTLE_TEST("Kleen switch Ice Body heals the same amount in snow and hail during Dynamax")
{
    u32 weather;
    bool32 innate;
    PARAMETRIZE { weather = MOVE_HAIL; innate = FALSE; }
    PARAMETRIZE { weather = MOVE_SNOWSCAPE; innate = FALSE; }
    PARAMETRIZE { weather = MOVE_SNOWSCAPE; innate = TRUE; }
    GIVEN {
        PLAYER(SPECIES_GLALIE) {
            MaxHP(160); HP(80);
            if (innate) { Ability(ABILITY_INNER_FOCUS); Innate(ABILITY_ICE_BODY); }
            else Ability(ABILITY_ICE_BODY);
        }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE, dynamax: TRUE); MOVE(opponent, weather); }
    } THEN {
        EXPECT_EQ(player->maxHP, 240);
        EXPECT_EQ(player->hp, 130);
        EXPECT_EQ(gPlayerParty[0].hp, 130);
    }
}

SINGLE_BATTLE_TEST("Kleen switch Enigma Berry heals one quarter of normal HP in Dynamax")
{
    s16 damage;
    GIVEN {
        PLAYER(SPECIES_WYNAUT) { MaxHP(160); HP(80); Item(ITEM_ENIGMA_BERRY); }
        OPPONENT(SPECIES_WOBBUFFET) { Level(5); MaxHP(999); HP(999); Defense(255); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE, dynamax: TRUE); MOVE(opponent, MOVE_BITE); }
    } SCENE {
        HP_BAR(player, captureDamage: &damage);
    } THEN {
        EXPECT_EQ(player->item, ITEM_NONE);
        EXPECT_EQ(player->hp, 120 - damage + 40);
    }
}

SINGLE_BATTLE_TEST("Kleen switch Salt Cure uses the normal HP pool for both damage rates")
{
    u32 species, loss;
    s16 damage;
    PARAMETRIZE { species = SPECIES_WOBBUFFET; loss = 20; }
    PARAMETRIZE { species = SPECIES_LAPRAS; loss = 40; }
    PARAMETRIZE { species = SPECIES_JIRACHI; loss = 40; }
    GIVEN {
        PLAYER(species) { MaxHP(160); HP(160); }
        OPPONENT(SPECIES_WOBBUFFET) { Level(5); MaxHP(999); HP(999); Defense(255); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE, dynamax: TRUE); MOVE(opponent, MOVE_SALT_CURE); }
    } SCENE {
        HP_BAR(player, captureDamage: &damage);
    } THEN {
        EXPECT_EQ(player->maxHP, 240);
        EXPECT_EQ(GetBattlerSecondaryDamage(0), loss);
        EXPECT_EQ(player->hp, 240 - damage - loss);
    }
}

DOUBLE_BATTLE_TEST("Kleen switch Sea of Fire uses normal HP and respects the recipient's type and traits")
{
    u32 species, ability, innate, loss;
    PARAMETRIZE { species = SPECIES_WOBBUFFET; ability = ABILITY_TELEPATHY; innate = ABILITY_NONE; loss = 20; }
    PARAMETRIZE { species = SPECIES_CHARIZARD; ability = ABILITY_BLAZE; innate = ABILITY_NONE; loss = 0; }
    PARAMETRIZE { species = SPECIES_WOBBUFFET; ability = ABILITY_MAGIC_GUARD; innate = ABILITY_NONE; loss = 0; }
    PARAMETRIZE { species = SPECIES_WOBBUFFET; ability = ABILITY_TELEPATHY; innate = ABILITY_MAGIC_GUARD; loss = 0; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(4); }
        PLAYER(SPECIES_WYNAUT) { Speed(3); }
        OPPONENT(species) { MaxHP(160); HP(160); Speed(8); Ability(ability); if (innate) Innate(innate); }
        OPPONENT(SPECIES_WYNAUT) { Speed(5); }
    } WHEN {
        TURN {
            MOVE(opponentLeft, MOVE_TACKLE, target: playerLeft, dynamax: TRUE);
            MOVE(playerLeft, MOVE_FIRE_PLEDGE, target: opponentRight);
            MOVE(playerRight, MOVE_GRASS_PLEDGE, target: opponentRight);
        }
    } THEN {
        EXPECT(gSideStatuses[B_SIDE_OPPONENT] & SIDE_STATUS_SEA_OF_FIRE);
        EXPECT_EQ(opponentLeft->maxHP, 240);
        EXPECT_EQ(opponentLeft->hp, 240 - loss);
        AI_DATA->abilities[1] = ability;
        EXPECT_EQ(GetBattlerSecondaryDamage(1), loss);
    }
}

SINGLE_BATTLE_TEST("Kleen switch Struggle after the last Max Move spends a quarter of normal HP")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(160); HP(160); MovesWithPP({MOVE_TACKLE, 1}); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE, dynamax: TRUE); }
        TURN { FORCED_MOVE(player); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_STRUGGLE, player);
    } THEN {
        EXPECT_EQ(player->maxHP, 240);
        EXPECT_EQ(player->hp, 200);
    }
}

// Kleen | Unlike Dynamax these forms persist on the bench. Normal Tera
// follows the party member even though it has no separate species ID.
AI_SINGLE_BATTLE_TEST("Kleen switch Mega, Tera, Primal and Ultra keep earned stats on re-entry and revert after battle")
{
    u32 base, active, item;
    PARAMETRIZE { base = SPECIES_CHARIZARD; active = SPECIES_CHARIZARD_MEGA_X; item = ITEM_CHARIZARDITE_X; }
    PARAMETRIZE { base = SPECIES_CHARIZARD; active = SPECIES_CHARIZARD_MEGA_Y; item = ITEM_CHARIZARDITE_Y; }
    PARAMETRIZE { base = SPECIES_CHARIZARD; active = SPECIES_CHARIZARD; item = ITEM_NONE; }
    PARAMETRIZE { base = SPECIES_OGERPON_WELLSPRING_MASK; active = SPECIES_OGERPON_WELLSPRING_MASK_TERA; item = ITEM_WELLSPRING_MASK; }
    PARAMETRIZE { base = SPECIES_TERAPAGOS_NORMAL; active = SPECIES_TERAPAGOS_STELLAR; item = ITEM_NONE; }
    PARAMETRIZE { base = SPECIES_GROUDON; active = SPECIES_GROUDON_PRIMAL; item = ITEM_RED_ORB; }
    PARAMETRIZE { base = SPECIES_KYOGRE; active = SPECIES_KYOGRE_PRIMAL; item = ITEM_BLUE_ORB; }
    PARAMETRIZE { base = SPECIES_NECROZMA_DUSK_MANE; active = SPECIES_NECROZMA_ULTRA; item = ITEM_ULTRANECROZIUM_Z; }
    PARAMETRIZE { base = SPECIES_NECROZMA_DAWN_WINGS; active = SPECIES_NECROZMA_ULTRA; item = ITEM_ULTRANECROZIUM_Z; }
    GIVEN {
        AI_FLAGS(0);
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        PLAYER(base) { Level(2); Speed(5); Item(item); Moves(MOVE_TACKLE); if (base == SPECIES_CHARIZARD) TeraType(TYPE_WATER); }
        PLAYER(SPECIES_WYNAUT) { Level(20); Speed(30); }
        OPPONENT(SPECIES_CATERPIE) { Level(7); Speed(80); HP(1); Moves(MOVE_SEISMIC_TOSS); }
        OPPONENT(SPECIES_MAGIKARP) { Level(20); Speed(70); Moves(MOVE_SPLASH); }
    } WHEN {
        TURN {
            EXPECT_MOVE(opponent, MOVE_SEISMIC_TOSS);
            if (item == ITEM_CHARIZARDITE_X || item == ITEM_CHARIZARDITE_Y)
                MOVE(player, MOVE_TACKLE, megaEvolve: TRUE);
            else if (item == ITEM_ULTRANECROZIUM_Z)
                MOVE(player, MOVE_TACKLE, ultraBurst: TRUE);
            else if (item == ITEM_RED_ORB || item == ITEM_BLUE_ORB)
                MOVE(player, MOVE_TACKLE);
            else
                MOVE(player, MOVE_TACKLE, tera: TRUE);
            EXPECT_SEND_OUT(opponent, 1);
        }
        TURN { SWITCH(player, 1); }
        TURN { SWITCH(player, 0); }
    } SCENE {
        HP_BAR(player, damage: 7);
    } THEN {
        struct Pokemon *mon = &gPlayerParty[0];
        struct Pokemon expected = PLAYER_PARTY[0];
        u32 level = Rogue_CalculatePlayerMonLvl();
        u32 exp = Rogue_ModifyExperienceTables(gSpeciesInfo[base].growthRate, level);
        SetMonData(&expected, MON_DATA_EXP, &exp);
        CalculateMonStats(&expected);
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
        EXPECT_GT(level, 3);
        EXPECT_EQ(player->species, active);
        EXPECT_EQ(player->level, level);
        EXPECT_EQ(player->experience, exp);
        EXPECT_EQ(player->maxHP - player->hp, 7);
        EXPECT_EQ(player->hp, mon->hp);
        EXPECT_EQ(player->maxHP, mon->maxHP);
        EXPECT_EQ(player->attack, GetMonData(mon, MON_DATA_ATK, NULL));
        EXPECT_EQ(player->spAttack, GetMonData(mon, MON_DATA_SPATK, NULL));
        EXPECT_EQ(IsTerastallized(0), item == ITEM_NONE || item == ITEM_WELLSPRING_MASK);
        if (active == SPECIES_CHARIZARD)
            EXPECT_EQ(GetBattlerType(0, 0, FALSE), TYPE_WATER);
        EXPECT_EQ(gPlayerParty[1].hp, PLAYER_PARTY[1].hp);
        RestorePartyAfterBattle();
        EXPECT_EQ((u32)mon->box.species, base);
        EXPECT_EQ(GetMonData(mon, MON_DATA_HELD_ITEM, NULL), item);
        EXPECT_EQ(mon->level, level);
        EXPECT_EQ((u32)mon->box.experience, exp);
        EXPECT_EQ(mon->maxHP, expected.maxHP);
        EXPECT_EQ(mon->hp, expected.maxHP - 7);
        EXPECT_EQ(GetMonData(mon, MON_DATA_ATK, NULL), GetMonData(&expected, MON_DATA_ATK, NULL));
        EXPECT_EQ(GetMonData(mon, MON_DATA_SPATK, NULL), GetMonData(&expected, MON_DATA_SPATK, NULL));
    }
}

// Kleen | A fixed hit from the other flank avoids random AI targeting.
// Both active slots level independently. A third party member replaces
// Charizard while the other opposing Pokemon is still on the field.
AI_DOUBLE_BATTLE_TEST("Kleen switch doubles EXP and early G-Max exit stay with the right-hand party member")
{
    GIVEN {
        AI_FLAGS(0);
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        PLAYER(SPECIES_MACHOP) { Level(7); Speed(80); Moves(MOVE_SEISMIC_TOSS, MOVE_CELEBRATE); }
        PLAYER(SPECIES_CHARIZARD) { Level(2); Speed(5); Moves(MOVE_EMBER); }
        PLAYER(SPECIES_WYNAUT) { Level(20); Speed(30); }
        OPPONENT(SPECIES_CATERPIE) { Level(5); HP(1); Speed(70); Moves(MOVE_SPLASH); }
        OPPONENT(SPECIES_MAGMAR) { Level(20); Speed(60); Moves(MOVE_SPLASH); }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_SEISMIC_TOSS, target: playerRight);
            MOVE(playerRight, MOVE_EMBER, dynamax: TRUE, target: opponentLeft);
        }
        TURN { SWITCH(playerRight, 2); }
    } SCENE {
        HP_BAR(playerRight, damage: 7);
        MESSAGE("Charizard used G-Max Wildfire!");
    } THEN {
        struct Pokemon normal = PLAYER_PARTY[1];
        u32 level = Rogue_CalculatePlayerMonLvl();
        u32 exp = Rogue_ModifyExperienceTables(gSpeciesInfo[SPECIES_CHARIZARD].growthRate, level);
        SetMonData(&normal, MON_DATA_EXP, &exp);
        CalculateMonStats(&normal);
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
        EXPECT_GT(level, 8);
        EXPECT_EQ(gBattlerPartyIndexes[2], 2);
        EXPECT_EQ(playerRight->species, SPECIES_WYNAUT);
        EXPECT_EQ(playerRight->maxHP, PLAYER_PARTY[2].maxHP);
        EXPECT_EQ(playerRight->hp, PLAYER_PARTY[2].hp);
        EXPECT_EQ(playerLeft->level, level);
        EXPECT_EQ(playerLeft->hp, playerLeft->maxHP);
        EXPECT_EQ(playerLeft->hp, gPlayerParty[0].hp);
        EXPECT(!IsDynamaxed(2));
        EXPECT_EQ(gBattleStruct->dynamax.dynamaxTurns[2], 0);
        EXPECT_EQ((u32)gPlayerParty[1].box.species, SPECIES_CHARIZARD);
        EXPECT_EQ((u32)gPlayerParty[1].box.experience, exp);
        EXPECT_EQ(gPlayerParty[1].level, level);
        EXPECT_EQ(gPlayerParty[1].maxHP, normal.maxHP);
        EXPECT_EQ(gPlayerParty[1].hp, (2 * ((3 * normal.maxHP + 1) / 2 - 7) + 1) / 3);
    }
}

SINGLE_BATTLE_TEST("Kleen switch AI repeated Toxic estimates leave the real counter untouched")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(160); HP(160); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE, dynamax: TRUE); }
    } THEN {
        u32 status = STATUS1_TOXIC_POISON | STATUS1_TOXIC_TURN(2);
        player->status1 = status;
        u32 first = GetBattlerSecondaryDamage(0);
        EXPECT_EQ(player->status1, status);
        EXPECT_EQ(first, 30);
        EXPECT_EQ(GetBattlerSecondaryDamage(0), first);
        EXPECT_EQ(player->status1, status);
        player->status1 = STATUS1_TOXIC_POISON | STATUS1_TOXIC_TURN(15);
        EXPECT_EQ(GetBattlerSecondaryDamage(0), 150);
    }
}

SINGLE_BATTLE_TEST("Kleen switch AI compares poison against actual Dynamax HP")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(160); HP(160); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE, dynamax: TRUE); }
    } THEN {
        AI_DATA->abilities[0] = ABILITY_TELEPATHY;
        player->hp = 20;
        player->status1 = STATUS1_POISON;
        EXPECT_EQ(GetBattlerSecondaryDamage(0), 20);
        EXPECT(BattlerWillFaintFromSecondaryDamage(0, ABILITY_TELEPATHY));
        player->hp = 21;
        EXPECT(!BattlerWillFaintFromSecondaryDamage(0, ABILITY_TELEPATHY));
    }
}

SINGLE_BATTLE_TEST("Kleen switch AI tests the current weather and the unboosted damage threshold")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(160); HP(160); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE, dynamax: TRUE); }
    } THEN {
        AI_DATA->weatherHasEffect = TRUE;
        AI_DATA->holdEffects[0] = HOLD_EFFECT_NONE;
        player->hp = 10;
        EXPECT(!BattlerWillFaintFromWeather(0, ABILITY_TELEPATHY));
        gBattleWeather = B_WEATHER_SANDSTORM_PERMANENT;
        EXPECT(BattlerWillFaintFromWeather(0, ABILITY_TELEPATHY));
        gBattleWeather = B_WEATHER_SANDSTORM_TEMPORARY;
        gWishFutureKnock.weatherDuration = 1;
        EXPECT(!BattlerWillFaintFromWeather(0, ABILITY_TELEPATHY));
        gWishFutureKnock.weatherDuration = 2;
        player->hp = 11;
        EXPECT(!BattlerWillFaintFromWeather(0, ABILITY_TELEPATHY));
        player->hp = 10;
        EXPECT(!BattlerWillFaintFromWeather(0, ABILITY_MAGIC_GUARD));
        AI_DATA->holdEffects[0] = HOLD_EFFECT_SAFETY_GOGGLES;
        EXPECT(!BattlerWillFaintFromWeather(0, ABILITY_TELEPATHY));
    }
}

SINGLE_BATTLE_TEST("Kleen switch AI counts remaining G-Max field ticks using normal HP")
{
    GIVEN {
        PLAYER(SPECIES_CHARIZARD);
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(180); HP(180); }
    } WHEN {
        TURN { MOVE(player, MOVE_EMBER, dynamax: TRUE); MOVE(opponent, MOVE_TACKLE, dynamax: TRUE); }
    } THEN {
        EXPECT_EQ(opponent->maxHP, 270);
        EXPECT_EQ(GetBattlerSecondaryDamage(1), 30);
        opponent->hp = 30;
        EXPECT(BattlerWillFaintFromSecondaryDamage(1, AI_DATA->abilities[1]));
        opponent->type1 = TYPE_FIRE;
        EXPECT_EQ(GetBattlerSecondaryDamage(1), 0);
        opponent->type1 = TYPE_PSYCHIC;
        gSideTimers[B_SIDE_OPPONENT].damageNonTypesTimer = 1;
        EXPECT_EQ(GetBattlerSecondaryDamage(1), 0);
    }
}

SINGLE_BATTLE_TEST("Kleen switch Magic Guard blocks Salt Cure ticks in either slot during Dynamax")
{
    bool32 innate;
    s16 damage;
    PARAMETRIZE { innate = FALSE; }
    PARAMETRIZE { innate = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            MaxHP(160); HP(160);
            if (innate) Innate(ABILITY_MAGIC_GUARD);
            else Ability(ABILITY_MAGIC_GUARD);
        }
        OPPONENT(SPECIES_WOBBUFFET) { Level(5); MaxHP(999); HP(999); Defense(255); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE, dynamax: TRUE); MOVE(opponent, MOVE_SALT_CURE); }
    } SCENE {
        HP_BAR(player, captureDamage: &damage);
    } THEN {
        EXPECT_GT(damage, 0);
        EXPECT_EQ(player->hp, 240 - damage);
    }
}

SINGLE_BATTLE_TEST("Kleen switch a spent Z attack stays spent after a switch and return")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(999); HP(999); }
        OPPONENT(SPECIES_CHARIZARD) { Item(ITEM_FIRIUM_Z); Moves(MOVE_EMBER); }
        OPPONENT(SPECIES_MAGIKARP);
    } WHEN {
        TURN { MOVE(opponent, MOVE_EMBER, zMove: TRUE); }
        TURN { SWITCH(opponent, 1); }
        TURN { SWITCH(opponent, 0); }
        TURN { MOVE(opponent, MOVE_EMBER); }
    } SCENE {
        MESSAGE("Foe Charizard used Inferno Overdrive!");
        MESSAGE("Foe Charizard used Ember!");
    } THEN {
        EXPECT(gBattleStruct->zmove.used[1]);
        EXPECT_EQ(gBattleStruct->zmove.toBeUsed[1], MOVE_NONE);
        EXPECT_EQ(opponent->pp[0], gBattleMoves[MOVE_EMBER].pp - 2);
    }
}
