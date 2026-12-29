#include "global.h"
#include "test/battle.h"
#include "battle_ai_util.h"
#include "battle_controllers.h"
#include "battle_script_commands.h"
#include "battle_z_move.h"
#include "item.h"

// Kleen | Use real battle turns for switches, protection and damage.
// Menu checks also need a direct fixture because recorded input can submit
// an action that an interactive controller would never offer.
static void InitGimmickSelection(void)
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

SINGLE_BATTLE_TEST("Kleen gimmicks Z-Celebrate raises exactly the five combat stats")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_NORMALIUM_Z); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_CELEBRATE, zMove: TRUE); }
    } THEN {
        for (u32 stat = STAT_ATK; stat <= STAT_SPDEF; stat++)
            EXPECT_EQ(opponent->statStages[stat], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponent->statStages[STAT_HP], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponent->statStages[STAT_ACC], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponent->statStages[STAT_EVASION], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Kleen gimmicks Z-Protect restores evasion and preserves positive stages")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_NORMALIUM_Z); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SWORDS_DANCE); MOVE(player, MOVE_SWEET_SCENT); }
        TURN { MOVE(opponent, MOVE_PROTECT, zMove: TRUE); MOVE(player, MOVE_TACKLE); }
    } THEN {
        EXPECT(gBattleStruct->zmove.used[1]);
        EXPECT_EQ(opponent->statStages[STAT_EVASION], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(opponent->hp, opponent->maxHP);
    }
}

SINGLE_BATTLE_TEST("Kleen gimmicks Z-Parting Shot and Z-Memento cannot heal an opposing later switch")
{
    u16 move;
    PARAMETRIZE { move = MOVE_PARTING_SHOT; }
    PARAMETRIZE { move = MOVE_MEMENTO; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(200); HP(20); }
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_DARKINIUM_Z); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, move, zMove: TRUE); SEND_OUT(opponent, 1); }
        TURN { SWITCH(player, 1); }
    } THEN {
        EXPECT_EQ(player->hp, 20);
        EXPECT_EQ(gBattleStruct->zmove.healReplacementMask, 0);
    }
}

SINGLE_BATTLE_TEST("Kleen gimmicks both Z-heals restore the intended replacement before hazards")
{
    u16 move;
    bool32 spikes;
    PARAMETRIZE { move = MOVE_PARTING_SHOT; spikes = FALSE; }
    PARAMETRIZE { move = MOVE_MEMENTO; spikes = FALSE; }
    PARAMETRIZE { move = MOVE_PARTING_SHOT; spikes = TRUE; }
    PARAMETRIZE { move = MOVE_MEMENTO; spikes = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_DARKINIUM_Z); }
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(200); HP(20); }
    } WHEN {
        if (spikes)
            TURN { MOVE(player, MOVE_SPIKES); }
        TURN { MOVE(opponent, move, zMove: TRUE); SEND_OUT(opponent, 1); }
    } THEN {
        EXPECT_EQ(opponent->hp, spikes ? 175 : 200);
        EXPECT_EQ(gBattleStruct->zmove.healReplacementMask, 0);
    }
}

SINGLE_BATTLE_TEST("Kleen gimmicks a blocked Z-Parting Shot expires before next turn")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_DARKINIUM_Z); }
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(200); HP(20); }
    } WHEN {
        TURN { MOVE(player, MOVE_PROTECT); MOVE(opponent, MOVE_PARTING_SHOT, zMove: TRUE); }
        TURN { SWITCH(opponent, 1); }
    } THEN {
        EXPECT(gBattleStruct->zmove.used[1]);
        EXPECT_EQ(opponent->hp, 20);
    }
}

DOUBLE_BATTLE_TEST("Kleen gimmicks a partner pivot cannot take the Z-Memento heal")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_DARKINIUM_Z); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(200); HP(20); }
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(300); HP(30); }
    } WHEN {
        TURN {
            MOVE(opponentLeft, MOVE_MEMENTO, zMove: TRUE, target: playerLeft);
            MOVE(opponentRight, MOVE_U_TURN, target: playerRight);
            SEND_OUT(opponentRight, 2);
            SEND_OUT(opponentLeft, 3);
        }
    } THEN {
        EXPECT_EQ(opponentRight->hp, 20);
        EXPECT_EQ(opponentLeft->hp, 300);
    }
}

SINGLE_BATTLE_TEST("Kleen gimmicks Stellar keeps a type after a flinch")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { TeraType(TYPE_STELLAR); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_FAKE_OUT); MOVE(player, MOVE_TACKLE, tera: TRUE); }
    } SCENE {
        MESSAGE("Wobbuffet flinched!");
    } THEN {
        EXPECT(IsTerastallized(0));
        EXPECT(IsTypeStellarBoosted(0, TYPE_NORMAL));
    }
}

SINGLE_BATTLE_TEST("Kleen gimmicks Stellar keeps a type on a miss")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { TeraType(TYPE_STELLAR); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_SLAM, tera: TRUE, hit: FALSE); }
    } THEN {
        EXPECT_EQ(opponent->hp, opponent->maxHP);
        EXPECT(IsTypeStellarBoosted(0, TYPE_NORMAL));
    }
}

SINGLE_BATTLE_TEST("Kleen gimmicks Stellar keeps a type on immunity or Protect and spends it on a hit")
{
    bool32 immune, protect;
    PARAMETRIZE { immune = TRUE;  protect = FALSE; }
    PARAMETRIZE { immune = FALSE; protect = TRUE; }
    PARAMETRIZE { immune = FALSE; protect = FALSE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { TeraType(TYPE_STELLAR); }
        OPPONENT(immune ? SPECIES_GENGAR : SPECIES_WOBBUFFET);
    } WHEN {
        TURN {
            if (protect)
                MOVE(opponent, MOVE_PROTECT);
            MOVE(player, MOVE_TACKLE, tera: TRUE);
        }
    } THEN {
        EXPECT(IsTerastallized(0));
        EXPECT_EQ(opponent->hp == opponent->maxHP, immune || protect);
        EXPECT_EQ(IsTypeStellarBoosted(0, TYPE_NORMAL), immune || protect);
        EXPECT(IsTypeStellarBoosted(0, TYPE_FIRE));
    }
}

DOUBLE_BATTLE_TEST("Kleen gimmicks Stellar boosts both spread targets and counts an earlier hit if the last target protects")
{
    bool32 protect;
    PARAMETRIZE { protect = FALSE; }
    PARAMETRIZE { protect = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { TeraType(TYPE_STELLAR); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {
            if (protect)
                MOVE(opponentRight, MOVE_PROTECT);
            MOVE(playerLeft, MOVE_HYPER_VOICE, tera: TRUE, target: opponentLeft);
        }
    } THEN {
        EXPECT_LT(opponentLeft->hp, opponentLeft->maxHP);
        if (protect)
            EXPECT_EQ(opponentRight->hp, opponentRight->maxHP);
        else
            EXPECT_EQ(opponentRight->maxHP - opponentRight->hp, opponentLeft->maxHP - opponentLeft->hp);
        EXPECT(!IsTypeStellarBoosted(0, TYPE_NORMAL));
    }
}

// The unguarded hit is the control. Only Protect should quarter these
// single-target, normal-priority attacks. Check the message as well as HP.
SINGLE_BATTLE_TEST("Kleen gimmicks Max Strike ignores Wide Guard, Quick Guard and Crafty Shield", s16 damage)
{
    u16 guard;
    PARAMETRIZE { guard = MOVE_CELEBRATE; }
    PARAMETRIZE { guard = MOVE_WIDE_GUARD; }
    PARAMETRIZE { guard = MOVE_QUICK_GUARD; }
    PARAMETRIZE { guard = MOVE_CRAFTY_SHIELD; }
    PARAMETRIZE { guard = MOVE_PROTECT; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(3000); HP(3000); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, guard); MOVE(opponent, MOVE_TACKLE, dynamax: TRUE); }
    } SCENE {
        if (guard == MOVE_PROTECT) {
            MESSAGE("Wobbuffet couldn't fully protect itself and got hurt!");
        } else {
            NOT MESSAGE("Wobbuffet couldn't fully protect itself and got hurt!");
        }
        HP_BAR(player, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_GT(results[0].damage, 0);
        for (u32 j = 1; j <= 3; j++)
            EXPECT_EQ(results[j].damage, results[0].damage);
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(0.25), results[4].damage);
    }
}

SINGLE_BATTLE_TEST("Kleen gimmicks Breakneck Blitz ignores Wide Guard, Quick Guard and Crafty Shield", s16 damage)
{
    u16 guard;
    PARAMETRIZE { guard = MOVE_CELEBRATE; }
    PARAMETRIZE { guard = MOVE_WIDE_GUARD; }
    PARAMETRIZE { guard = MOVE_QUICK_GUARD; }
    PARAMETRIZE { guard = MOVE_CRAFTY_SHIELD; }
    PARAMETRIZE { guard = MOVE_PROTECT; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(3000); HP(3000); }
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_NORMALIUM_Z); }
    } WHEN {
        TURN { MOVE(player, guard); MOVE(opponent, MOVE_TACKLE, zMove: TRUE); }
    } SCENE {
        HP_BAR(player, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_GT(results[0].damage, 0);
        for (u32 j = 1; j <= 3; j++)
            EXPECT_EQ(results[j].damage, results[0].damage);
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(0.25), results[4].damage);
    }
}

TEST("Kleen gimmicks Wide Guard still covers spread Z attacks and Max Guard still blocks Max Strike")
{
    InitGimmickSelection();
    gBattlerAttacker = 1;
    gSideStatuses[B_SIDE_PLAYER] = SIDE_STATUS_WIDE_GUARD;
    EXPECT(IsMovePartiallyProtected(1, 0, MOVE_CLANGOROUS_SOULBLAZE));
    EXPECT(!IsMovePartiallyProtected(1, 0, MOVE_MAX_STRIKE));
    gProtectStructs[0].maxGuarded = TRUE;
    EXPECT(!IsMovePartiallyProtected(1, 0, MOVE_CLANGOROUS_SOULBLAZE));
    EXPECT(IsBattlerProtected(0, MOVE_MAX_STRIKE));
    EXPECT(IsBattlerProtected(0, MOVE_BREAKNECK_BLITZ));
    EXPECT(!IsBattlerProtected(0, MOVE_G_MAX_ONE_BLOW));
    EXPECT(!IsBattlerProtected(0, MOVE_G_MAX_RAPID_FLOW));
    FreeBattleResources();
}

SINGLE_BATTLE_TEST("Kleen gimmicks G-Max One Blow bypasses Protect and Max Guard at full power", s16 damage)
{
    bool32 protect, max;
    PARAMETRIZE { protect = FALSE; max = FALSE; }
    PARAMETRIZE { protect = TRUE;  max = FALSE; }
    PARAMETRIZE { protect = TRUE;  max = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(3000); HP(3000); }
        OPPONENT(SPECIES_URSHIFU_SINGLE_STRIKE_STYLE);
    } WHEN {
        TURN {
            MOVE(player, protect ? MOVE_PROTECT : MOVE_CELEBRATE, dynamax: max);
            MOVE(opponent, MOVE_BITE, dynamax: TRUE);
        }
    } SCENE {
        NOT MESSAGE("Wobbuffet couldn't fully protect itself and got hurt!");
        HP_BAR(player, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_GT(results[0].damage, 0);
        EXPECT_EQ(results[1].damage, results[0].damage);
        EXPECT_EQ(results[2].damage, results[0].damage);
    }
}

SINGLE_BATTLE_TEST("Kleen gimmicks G-Max Rapid Flow bypasses Protect and Max Guard at full power", s16 damage)
{
    bool32 protect, max;
    PARAMETRIZE { protect = FALSE; max = FALSE; }
    PARAMETRIZE { protect = TRUE;  max = FALSE; }
    PARAMETRIZE { protect = TRUE;  max = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(3000); HP(3000); }
        OPPONENT(SPECIES_URSHIFU_RAPID_STRIKE_STYLE);
    } WHEN {
        TURN {
            MOVE(player, protect ? MOVE_PROTECT : MOVE_CELEBRATE, dynamax: max);
            MOVE(opponent, MOVE_WATERFALL, dynamax: TRUE);
        }
    } SCENE {
        HP_BAR(player, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_GT(results[0].damage, 0);
        EXPECT_EQ(results[1].damage, results[0].damage);
        EXPECT_EQ(results[2].damage, results[0].damage);
    }
}

SINGLE_BATTLE_TEST("Kleen gimmicks G-Max Fireball still bypasses Flash Fire")
{
    GIVEN {
        PLAYER(SPECIES_CINDERACE);
        OPPONENT(SPECIES_NINETALES) { Ability(ABILITY_FLASH_FIRE); MaxHP(3000); HP(3000); }
    } WHEN {
        TURN { MOVE(player, MOVE_EMBER, dynamax: TRUE); }
    } THEN {
        EXPECT_EQ(player->species, SPECIES_CINDERACE_GIGANTAMAX);
        EXPECT_LT(opponent->hp, opponent->maxHP);
    }
}

TEST("Kleen gimmicks Transform denies a copied Mega Stone match but allows the original species")
{
    InitGimmickSelection();
    gEnemyParty[0].box.species = SPECIES_CHARIZARD;
    gEnemyParty[0].box.heldItem = gBattleMons[1].item = ITEM_CHARIZARDITE_X;
    EXPECT(CanMegaEvolve(1));
    gBattleMons[1].status2 = STATUS2_TRANSFORMED;
    gEnemyParty[0].box.species = SPECIES_DITTO;
    EXPECT(!CanMegaEvolve(1));
    EXPECT_EQ(GetBattleFormChangeTargetSpecies(1, FORM_CHANGE_BATTLE_MEGA_EVOLUTION_ITEM), SPECIES_NONE);
    FreeBattleResources();
}

SINGLE_BATTLE_TEST("Kleen gimmicks a forced Mega request after Transform cannot spend the trainer's Mega")
{
    GIVEN {
        PLAYER(SPECIES_CHARIZARD) { Moves(MOVE_TACKLE); }
        OPPONENT(SPECIES_DITTO) { Item(ITEM_CHARIZARDITE_X); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_TRANSFORM); MOVE(player, MOVE_TACKLE); }
        TURN { MOVE(opponent, moveSlot: 0, megaEvolve: TRUE); MOVE(player, MOVE_TACKLE); }
    } THEN {
        EXPECT_EQ(opponent->species, SPECIES_CHARIZARD);
        EXPECT(!gBattleStruct->mega.alreadyEvolved[1]);
        EXPECT(!gBattleStruct->mega.toEvolve);
    }
}

TEST("Kleen gimmicks Transform previews Max Flare even when the copied form is Gigantamax")
{
    InitGimmickSelection();
    gEnemyParty[0].box.species = SPECIES_DITTO;
    gBattleMons[1].status2 = STATUS2_TRANSFORMED;
    EXPECT_EQ(GetMaxMoveForSelection(1, MOVE_FLAMETHROWER), MOVE_MAX_FLARE);
    gBattleMons[1].species = SPECIES_CHARIZARD_GIGANTAMAX;
    EXPECT(!IsGigantamaxed(1));
    EXPECT_EQ(GetMaxMoveForSelection(1, MOVE_FLAMETHROWER), MOVE_MAX_FLARE);
    FreeBattleResources();
}

SINGLE_BATTLE_TEST("Kleen gimmicks Dynamaxed Ditto sets sun instead of G-Max Wildfire after Transform")
{
    GIVEN {
        PLAYER(SPECIES_CHARIZARD) { Moves(MOVE_FLAMETHROWER, MOVE_CELEBRATE); MaxHP(2000); HP(2000); }
        OPPONENT(SPECIES_DITTO) { MaxHP(2000); HP(2000); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_TRANSFORM); MOVE(player, MOVE_CELEBRATE); }
        TURN { MOVE(opponent, moveSlot: 0, dynamax: TRUE); MOVE(player, MOVE_CELEBRATE); }
    } THEN {
        EXPECT_EQ(opponent->species, SPECIES_CHARIZARD);
        EXPECT(IsDynamaxed(1));
        EXPECT(!(gSideStatuses[B_SIDE_PLAYER] & SIDE_STATUS_DAMAGE_NON_TYPES));
        EXPECT(gBattleWeather & B_WEATHER_SUN);
    }
}

// Binding Band changes 1/8 of 2400 (300) to 1/6 (400). Swap the item
// between attacker and victim, then remove the attacker from the field.
SINGLE_BATTLE_TEST("Kleen gimmicks G-Max Sandblast uses the source's Binding Band after switching", s16 first, s16 second)
{
    bool32 band;
    PARAMETRIZE { band = FALSE; }
    PARAMETRIZE { band = TRUE; }
    GIVEN {
        PLAYER(SPECIES_SANDACONDA) { if (band) Item(ITEM_BINDING_BAND); }
        PLAYER(SPECIES_WOBBUFFET) { if (!band) Item(ITEM_BINDING_BAND); }
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(2400); HP(2400); if (!band) Item(ITEM_BINDING_BAND); }
    } WHEN {
        TURN { MOVE(player, MOVE_EARTHQUAKE, dynamax: TRUE); }
        TURN { SWITCH(player, 1); }
    } SCENE {
        HP_BAR(opponent);
        HP_BAR(opponent, captureDamage: &results[i].first);
        HP_BAR(opponent, captureDamage: &results[i].second);
    } FINALLY {
        EXPECT_EQ(results[0].first, 300);
        EXPECT_EQ(results[0].second, 300);
        EXPECT_EQ(results[1].first, 400);
        EXPECT_EQ(results[1].second, 400);
    }
}

DOUBLE_BATTLE_TEST("Kleen gimmicks G-Max Centiferno applies the attacker's Binding Band to both foes", s16 left, s16 right)
{
    bool32 band;
    PARAMETRIZE { band = FALSE; }
    PARAMETRIZE { band = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(20); }
        PLAYER(SPECIES_CENTISKORCH) { Speed(40); if (band) Item(ITEM_BINDING_BAND); }
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(2400); HP(2400); Speed(30); }
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(2400); HP(2400); Speed(10); Item(ITEM_BINDING_BAND); }
    } WHEN {
        TURN { MOVE(playerRight, MOVE_EMBER, dynamax: TRUE, target: opponentLeft); }
    } SCENE {
        HP_BAR(opponentLeft);
        HP_BAR(opponentLeft, captureDamage: &results[i].left);
        HP_BAR(opponentRight, captureDamage: &results[i].right);
    } FINALLY {
        EXPECT_EQ(results[0].left, 300);
        EXPECT_EQ(results[0].right, 300);
        EXPECT_EQ(results[1].left, 400);
        EXPECT_EQ(results[1].right, 400);
    }
}

SINGLE_BATTLE_TEST("Kleen gimmicks an ordinary Fire Spin still ends when its user switches")
{
    GIVEN {
        PLAYER(SPECIES_CHARIZARD) { Item(ITEM_BINDING_BAND); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(2400); HP(2400); }
    } WHEN {
        TURN { MOVE(player, MOVE_FIRE_SPIN, hit: TRUE); }
        TURN { SWITCH(player, 1); }
    } SCENE {
        HP_BAR(opponent);
        HP_BAR(opponent, damage: 400);
        NOT HP_BAR(opponent);
    } THEN {
        EXPECT(!(opponent->status2 & STATUS2_WRAPPED));
    }
}

TEST("Kleen gimmicks G-Max Chi Strike uses the estimated battler for critical hits")
{
    InitGimmickSelection();
    // Simulate the AI scoring the opponent while the player is still the active attacker.
    gBattlerAttacker = 0;
    gBattleStruct->bonusCritStages[1] = 1;
    EXPECT_EQ(CalcCritChanceStageArgs(1, 0, MOVE_TACKLE, FALSE, 0, 0, 0), 1);
    EXPECT_EQ(CalcCritChanceStageArgs(0, 1, MOVE_TACKLE, FALSE, 0, 0, 0), 0);
    gBattlerAttacker = 1;
    EXPECT_EQ(CalcCritChanceStageArgs(0, 1, MOVE_TACKLE, FALSE, 0, 0, 0), 0);
    FreeBattleResources();
}

TEST("Kleen gimmicks 10,000,000 Volt Thunderbolt has two critical stages and respects Battle Armor")
{
    InitGimmickSelection();
    EXPECT_EQ(CalcCritChanceStageArgs(0, 1, MOVE_10000000_VOLT_THUNDERBOLT, FALSE, 0, 0, 0), 2);
    EXPECT_EQ(CalcCritChanceStageArgs(0, 1, MOVE_10000000_VOLT_THUNDERBOLT, FALSE, ABILITY_SUPER_LUCK, 0, 0), 3);
    EXPECT_EQ(CalcCritChanceStageArgs(0, 1, MOVE_10000000_VOLT_THUNDERBOLT, FALSE, 0, ABILITY_BATTLE_ARMOR, 0), -1);
    EXPECT_EQ(CalcCritChanceStageArgs(0, 1, MOVE_SPACIAL_REND, FALSE, 0, 0, 0), 1);
    FreeBattleResources();
}

TEST("Kleen gimmicks Bullet Seed and Icicle Spear use 140 Z power in the menu and battle")
{
    static const struct { u16 move, zMove; } cases[] =
    {
        { MOVE_BULLET_SEED, MOVE_BLOOM_DOOM },
        { MOVE_ICICLE_SPEAR, MOVE_SUBZERO_SLAMMER },
        { MOVE_ROCK_BLAST, MOVE_CONTINENTAL_CRUSH },
        { MOVE_BONE_RUSH, MOVE_TECTONIC_RAGE },
        { MOVE_PIN_MISSILE, MOVE_SAVAGE_SPIN_OUT },
        { MOVE_TAIL_SLAP, MOVE_BREAKNECK_BLITZ },
    };
    InitGimmickSelection();
    gBattlerAttacker = 1;
    for (u32 i = 0; i < ARRAY_COUNT(cases); i++)
    {
        gCurrentMove = cases[i].zMove;
        EXPECT_EQ(GetZMovePower(cases[i].move, gCurrentMove), 140);
        gBattleStruct->zmove.baseMoves[1] = cases[i].move;
        gBattleStruct->zmove.active = TRUE;
        gBattleStruct->zmove.activeSplit = gBattleMoves[cases[i].move].split;
        CalculateMoveDamage(gCurrentMove, 1, 0, gBattleMoves[gCurrentMove].type, 0, FALSE, FALSE, TRUE);
        EXPECT_EQ(gBattleMovePower, 140);
    }
    EXPECT_EQ(GetZMovePower(MOVE_TACKLE, MOVE_BREAKNECK_BLITZ), 100);
    EXPECT_EQ(GetZMovePower(MOVE_GEAR_GRIND, MOVE_CORKSCREW_CRASH), 180);
    FreeBattleResources();
}

SINGLE_BATTLE_TEST("Kleen gimmicks Z-Nature Power matches Z-Thunderbolt in Electric Terrain and spends one PP", s16 damage)
{
    bool32 nature;
    PARAMETRIZE { nature = FALSE; }
    PARAMETRIZE { nature = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(3000); HP(3000); }
        OPPONENT(SPECIES_WOBBUFFET) {
            Item(nature ? ITEM_NORMALIUM_Z : ITEM_ELECTRIUM_Z);
            Moves(MOVE_NATURE_POWER, MOVE_THUNDERBOLT);
        }
    } WHEN {
        TURN {
            MOVE(player, MOVE_ELECTRIC_TERRAIN);
            MOVE(opponent, nature ? MOVE_NATURE_POWER : MOVE_THUNDERBOLT, zMove: TRUE);
        }
    } SCENE {
        HP_BAR(player, captureDamage: &results[i].damage);
    } THEN {
        EXPECT(gBattleStruct->zmove.used[1]);
        EXPECT_EQ(opponent->pp[0], gBattleMoves[MOVE_NATURE_POWER].pp - nature);
        EXPECT_EQ(opponent->pp[1], gBattleMoves[MOVE_THUNDERBOLT].pp - !nature);
    } FINALLY {
        EXPECT_GT(results[0].damage, 0);
        EXPECT_EQ(results[0].damage, results[1].damage);
    }
}

TEST("Kleen gimmicks AI estimates Z-Nature Power damage in Psychic Terrain without changing a queued move")
{
    u8 effectiveness;
    InitGimmickSelection();
    gFieldStatuses = STATUS_FIELD_PSYCHIC_TERRAIN;
    gBattleMons[1].item = ITEM_NORMALIUM_Z;
    gBattleMons[1].moves[0] = MOVE_NATURE_POWER;
    gBattleStruct->zmove.baseMoves[1] = MOVE_TACKLE;
    s32 nature = AI_CalcDamageSaveBattlers(MOVE_NATURE_POWER, 1, 0, &effectiveness, TRUE);
    s32 ordinary = AI_CalcDamageSaveBattlers(MOVE_NATURE_POWER, 1, 0, &effectiveness, FALSE);
    gBattleMons[1].item = ITEM_PSYCHIUM_Z;
    gBattleMons[1].moves[0] = MOVE_PSYCHIC;
    s32 psychic = AI_CalcDamageSaveBattlers(MOVE_PSYCHIC, 1, 0, &effectiveness, TRUE);
    EXPECT_GT(nature, ordinary);
    EXPECT_EQ(nature, psychic);
    EXPECT_EQ(gBattleStruct->zmove.baseMoves[1], MOVE_TACKLE);
    EXPECT(!gBattleStruct->zmove.active);
    FreeBattleResources();
}

SINGLE_BATTLE_TEST("Kleen gimmicks Protect quarters the called Z attack from Nature Power", s16 damage)
{
    bool32 protect;
    PARAMETRIZE { protect = FALSE; }
    PARAMETRIZE { protect = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MaxHP(3000); HP(3000); }
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_NORMALIUM_Z); }
    } WHEN {
        TURN { MOVE(player, MOVE_ELECTRIC_TERRAIN); }
        TURN {
            if (protect)
                MOVE(player, MOVE_PROTECT);
            MOVE(opponent, MOVE_NATURE_POWER, zMove: TRUE);
        }
    } SCENE {
        MESSAGE("NATURE POWER turned into Gigavolt Havoc!");
        HP_BAR(player, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_GT(results[0].damage, 0);
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(0.25), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Kleen gimmicks Stellar boosts both hits of Double Kick before spending Fighting", s16 first, s16 second)
{
    PARAMETRIZE {}
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { TeraType(TYPE_STELLAR); }
        OPPONENT(SPECIES_SNORLAX) { MaxHP(3000); HP(3000); }
    } WHEN {
        TURN { MOVE(player, MOVE_DOUBLE_KICK, tera: TRUE); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].first);
        HP_BAR(opponent, captureDamage: &results[i].second);
    } THEN {
        EXPECT(!IsTypeStellarBoosted(0, TYPE_FIGHTING));
    } FINALLY {
        EXPECT_GT(results[0].first, 0);
        EXPECT_EQ(results[0].first, results[0].second);
    }
}
