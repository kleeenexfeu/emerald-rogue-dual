#include "global.h"
#include "test/battle.h"
#include "battle_ai_util.h"
#include "battle_controllers.h"
#include "battle_z_move.h"
#include "item.h"

// Kleen | Exercise the controller's checks in the same doubles positions as
// the menu. Recorded battle tests bypass parts of the interactive controller.
static void InitMoveSelection(void)
{
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    gBattlersCount = 4;
    AllocateBattleResources();
    for (u32 i = 0; i < gBattlersCount; i++)
    {
        gBattlerPositions[i] = i;
        gBattlerPartyIndexes[i] = i / 2;
        gBattleMons[i] = (struct BattlePokemon){
            .species = SPECIES_WOBBUFFET, .hp = 500, .maxHP = 500, .level = 50,
            .speed = 100, .attack = 110, .defense = 100, .spAttack = 110, .spDefense = 100,
            .moves = {MOVE_TACKLE, MOVE_GROWL}, .pp = {10, 10},
            .type1 = TYPE_WATER, .type2 = TYPE_WATER, .type3 = TYPE_MYSTERY,
        };
        memset(gBattleMons[i].statStages, DEFAULT_STAT_STAGE, sizeof(gBattleMons[i].statStages));
    }
}

// Use a neutral target with no immunities. Verify the crystal lookup, menu
// power and actual damage routine independently against the Gen VII values.
TEST("Kleen powered moves use the listed power of all 15 direct damage signature Z-Moves")
{
    static const struct
    {
        u16 species, crystal, base, zMove, power;
    } cases[] =
    {
        {SPECIES_PIKACHU, ITEM_PIKANIUM_Z, MOVE_VOLT_TACKLE, MOVE_CATASTROPIKA, 210},
        {SPECIES_PIKACHU_ORIGINAL_CAP, ITEM_PIKASHUNIUM_Z, MOVE_THUNDERBOLT, MOVE_10000000_VOLT_THUNDERBOLT, 195},
        {SPECIES_RAICHU_ALOLAN, ITEM_ALORAICHIUM_Z, MOVE_THUNDERBOLT, MOVE_STOKED_SPARKSURFER, 175},
        {SPECIES_SNORLAX, ITEM_SNORLIUM_Z, MOVE_GIGA_IMPACT, MOVE_PULVERIZING_PANCAKE, 210},
        {SPECIES_MEW, ITEM_MEWNIUM_Z, MOVE_PSYCHIC, MOVE_GENESIS_SUPERNOVA, 185},
        {SPECIES_DECIDUEYE, ITEM_DECIDIUM_Z, MOVE_SPIRIT_SHACKLE, MOVE_SINISTER_ARROW_RAID, 180},
        {SPECIES_INCINEROAR, ITEM_INCINIUM_Z, MOVE_DARKEST_LARIAT, MOVE_MALICIOUS_MOONSAULT, 180},
        {SPECIES_PRIMARINA, ITEM_PRIMARIUM_Z, MOVE_SPARKLING_ARIA, MOVE_OCEANIC_OPERETTA, 195},
        {SPECIES_LYCANROC_MIDDAY, ITEM_LYCANIUM_Z, MOVE_STONE_EDGE, MOVE_SPLINTERED_STORMSHARDS, 190},
        {SPECIES_MIMIKYU_DISGUISED, ITEM_MIMIKIUM_Z, MOVE_PLAY_ROUGH, MOVE_LETS_SNUGGLE_FOREVER, 190},
        {SPECIES_KOMMO_O, ITEM_KOMMONIUM_Z, MOVE_CLANGING_SCALES, MOVE_CLANGOROUS_SOULBLAZE, 185},
        {SPECIES_SOLGALEO, ITEM_SOLGANIUM_Z, MOVE_SUNSTEEL_STRIKE, MOVE_SEARING_SUNRAZE_SMASH, 200},
        {SPECIES_LUNALA, ITEM_LUNALIUM_Z, MOVE_MOONGEIST_BEAM, MOVE_MENACING_MOONRAZE_MAELSTROM, 200},
        {SPECIES_NECROZMA_ULTRA, ITEM_ULTRANECROZIUM_Z, MOVE_PHOTON_GEYSER, MOVE_LIGHT_THAT_BURNS_THE_SKY, 200},
        {SPECIES_MARSHADOW, ITEM_MARSHADIUM_Z, MOVE_SPECTRAL_THIEF, MOVE_SOUL_STEALING_7_STAR_STRIKE, 195},
    };
    InitMoveSelection();
    gBattlerAttacker = 1;
    for (u32 i = 0; i < ARRAY_COUNT(cases); i++)
    {
        gBattleMons[1].item = cases[i].crystal;
        gBattleMons[1].species = cases[i].species;
        gBattleMons[1].moves[0] = cases[i].base;
        QueueZMove(1, cases[i].base);
        gCurrentMove = gBattleStruct->zmove.toBeUsed[1];
        EXPECT_EQ(gCurrentMove, cases[i].zMove);
        EXPECT_EQ(GetZMovePower(cases[i].base, gCurrentMove), cases[i].power);
        gBattleStruct->zmove.active = TRUE;
        gBattleStruct->zmove.activeSplit = gBattleStruct->zmove.splits[1];
        CalculateMoveDamage(gCurrentMove, 1, 0, gBattleMoves[gCurrentMove].type, 0, FALSE, FALSE, TRUE);
        EXPECT_EQ(gBattleMovePower, cases[i].power);
        gBattleStruct->zmove.active = FALSE;
        ClearQueuedZMove(1);
    }
    EXPECT_EQ(GetZMovePower(MOVE_EXTRASENSORY, MOVE_SHATTERED_PSYCHE), 160);
    EXPECT_EQ(GetZMovePower(MOVE_VOLT_TACKLE, MOVE_GIGAVOLT_HAVOC), 190);
    EXPECT_EQ(GetZMovePower(MOVE_MULTI_ATTACK, MOVE_BREAKNECK_BLITZ), 185);
    FreeBattleResources();
}

TEST("Kleen powered moves resolve Z preview and targeting without modifying the last attack")
{
    InitMoveSelection();
    gBattleStruct->dynamicMoveType = F_DYNAMIC_TYPE_SET | TYPE_NORMAL;
    EXPECT_EQ(GetMoveDisplayTyping(0, MOVE_SHATTERED_PSYCHE), TYPE_PSYCHIC);
    EXPECT_EQ(gBattleStruct->dynamicMoveType, F_DYNAMIC_TYPE_SET | TYPE_NORMAL);
    gBattleStruct->dynamicMoveType = F_DYNAMIC_TYPE_SET | TYPE_WATER;
    EXPECT_EQ(GetMoveDisplayTyping(2, MOVE_SHATTERED_PSYCHE), TYPE_PSYCHIC);
    EXPECT_EQ(gBattleStruct->dynamicMoveType, F_DYNAMIC_TYPE_SET | TYPE_WATER);
    gBattleStruct->zmove.toBeUsed[0] = MOVE_EXTREME_EVOBOOST;
    EXPECT_EQ(GetMoveTargetForSelection(0, MOVE_LAST_RESORT), MOVE_TARGET_USER);
    ClearQueuedZMove(0);
    EXPECT_EQ(GetMoveTargetForSelection(0, MOVE_LAST_RESORT), MOVE_TARGET_SELECTED);
    gBattleStruct->zmove.toBeUsed[2] = MOVE_CLANGOROUS_SOULBLAZE;
    EXPECT_EQ(GetMoveTargetForSelection(2, MOVE_CLANGING_SCALES), MOVE_TARGET_BOTH);
    gBattleStruct->zmove.toBeUsed[2] = MOVE_BREAKNECK_BLITZ;
    EXPECT_EQ(GetMoveTargetForSelection(2, MOVE_HYPER_VOICE), MOVE_TARGET_SELECTED);
    EXPECT_EQ(GetMoveTargetForSelection(2, MOVE_PROTECT), MOVE_TARGET_USER);
    EXPECT_EQ(GetMovePriority(2, MOVE_PROTECT), 4);
    EXPECT_EQ(GetMovePriority(2, MOVE_ROAR), -6);
    EXPECT_EQ(GetMovePriority(2, MOVE_QUICK_ATTACK), 0);
    FreeBattleResources();
}

TEST("Kleen powered moves ignore only the selecting battler's Z restrictions")
{
    InitMoveSelection();
    gBattlerAttacker = 0;
    gDisableStructs[2].disabledMove = MOVE_TACKLE;
    gDisableStructs[2].tauntTimer = 2;
    for (u32 slot = 0; slot < 2; slot++)
    {
        gBattleResources->bufferB[2][2] = slot;
        gBattleStruct->zmove.toBeUsed[0] = MOVE_BREAKNECK_BLITZ;
        EXPECT(TrySetCantSelectMoveBattleScript(2));
        ClearQueuedZMove(0);
        gBattleStruct->zmove.toBeUsed[2] = MOVE_BREAKNECK_BLITZ;
        EXPECT_EQ(TrySetCantSelectMoveBattleScript(2), 0);
        gBattleMons[2].pp[slot] = 0;
        EXPECT(TrySetCantSelectMoveBattleScript(2));
        ClearQueuedZMove(2);
    }
    FreeBattleResources();
}

SINGLE_BATTLE_TEST("Kleen powered moves let a slower Z-Protect block Tackle")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_NORMALIUM_Z); Speed(10); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_PROTECT, zMove: TRUE); MOVE(player, MOVE_TACKLE); }
    } THEN {
        EXPECT_EQ(opponent->hp, opponent->maxHP);
    }
}

TEST("Kleen powered moves allow Max and Z choices during Encore but keep normal moves locked")
{
    InitMoveSelection();
    gDisableStructs[2].encoredMove = MOVE_GROWL;
    gDisableStructs[2].encoredMovePos = 1;
    gDisableStructs[2].encoreTimer = 2;
    gBattleResources->bufferB[2][2] = 1;
    EXPECT_EQ(TrySetCantSelectMoveBattleScript(2), 0);
    gBattleResources->bufferB[2][2] = 0;
    EXPECT(TrySetCantSelectMoveBattleScript(2));
    gBattleResources->bufferB[2][2] = RET_DYNAMAX;
    EXPECT_EQ(TrySetCantSelectMoveBattleScript(2), 0);
    gBattleResources->bufferB[2][2] = 0;
    gBattleStruct->zmove.toBeUsed[2] = MOVE_BREAKNECK_BLITZ;
    EXPECT_EQ(TrySetCantSelectMoveBattleScript(2), 0);
    ClearQueuedZMove(2);
    EXPECT(TrySetCantSelectMoveBattleScript(2));

    // Checking availability before Fight must leave the other cursor alone.
    gBattleStruct->zmove.chosenZMove = MOVE_SHATTERED_PSYCHE;
    gBattleMons[1].item = ITEM_NORMALIUM_Z;
    EXPECT(HasUsableZMove(1));
    gBattleStruct->zmove.toBeUsed[3] = MOVE_BREAKNECK_BLITZ;
    EXPECT(!HasUsableZMove(1));
    ClearQueuedZMove(3);
    gBattleMons[1].pp[0] = gBattleMons[1].pp[1] = 0;
    EXPECT(!HasUsableZMove(1));
    EXPECT_EQ(gBattleStruct->zmove.chosenZMove, MOVE_SHATTERED_PSYCHE);
    FreeBattleResources();
}

TEST("Kleen powered moves keep a disabled last slot usable under Dynamax and respect PP and Taunt")
{
    InitMoveSelection();
    gBattleMons[0].pp[1] = 0;
    gDisableStructs[0].disabledMove = MOVE_TACKLE;
    EXPECT(AreAllMovesUnusable(0));
    gBattleStruct->dynamax.dynamaxed[0] = TRUE;
    EXPECT(!AreAllMovesUnusable(0));
    gBattleMons[0].pp[0] = 0;
    EXPECT(AreAllMovesUnusable(0));
    gBattleMons[0].pp[1] = 1;
    EXPECT(!AreAllMovesUnusable(0));
    gDisableStructs[0].tauntTimer = 2;
    EXPECT(AreAllMovesUnusable(0));
    gDisableStructs[0].tauntTimer = 0;
    gBattleMons[0].item = ITEM_ASSAULT_VEST;
    EXPECT(AreAllMovesUnusable(0));
    FreeBattleResources();
}

TEST("Kleen powered moves preview Max Guard as Normal and self-targeting then restore Rain Dance")
{
    InitMoveSelection();
    gBattleStruct->dynamax.playerSelect = TRUE;
    EXPECT_EQ(GetMaxMoveForSelection(0, MOVE_RAIN_DANCE), MOVE_MAX_GUARD);
    EXPECT_EQ(GetMoveDisplayTyping(0, MOVE_MAX_GUARD), TYPE_NORMAL);
    EXPECT_EQ(GetMoveTargetForSelection(0, MOVE_RAIN_DANCE), MOVE_TARGET_USER);
    gBattleStruct->dynamax.playerSelect = FALSE;
    EXPECT_EQ(GetMoveDisplayTyping(0, MOVE_RAIN_DANCE), TYPE_WATER);
    EXPECT_EQ(GetMoveTargetForSelection(0, MOVE_RAIN_DANCE), gBattleMoves[MOVE_RAIN_DANCE].target);
    FreeBattleResources();
}

TEST("Kleen powered moves suspend primary and innate Gorilla Tactics bonuses while Dynamaxed")
{
    InitMoveSelection();
    gBattleStruct->dynamax.dynamaxed[0] = TRUE;
    gBattleStruct->dynamax.activeSplit = SPLIT_PHYSICAL;
    gBattleStruct->dynamax.usingMaxMove[0] = TRUE;
    gCurrentMove = MOVE_MAX_STRIKE;
    CalculateMoveDamage(gCurrentMove, 0, 1, TYPE_NORMAL, 0, FALSE, FALSE, TRUE);
    u32 power = gBattleMovePower;
    EXPECT_GT(power, 0);
    gBattleMons[0].ability = ABILITY_GORILLA_TACTICS;
    CalculateMoveDamage(gCurrentMove, 0, 1, TYPE_NORMAL, 0, FALSE, FALSE, TRUE);
    EXPECT_EQ(gBattleMovePower, power);
    gBattleMons[0].ability = ABILITY_NONE;
    gBattleMons[0].innate = ABILITY_GORILLA_TACTICS;
    EXPECT(BattlerHasTrait(0, ABILITY_GORILLA_TACTICS));
    CalculateMoveDamage(gCurrentMove, 0, 1, TYPE_NORMAL, 0, FALSE, FALSE, TRUE);
    EXPECT_EQ(gBattleMovePower, power);
    FreeBattleResources();
}

SINGLE_BATTLE_TEST("Kleen powered moves restore the original Choice lock after three turns of Dynamax")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Item(ITEM_CHOICE_BAND); Moves(MOVE_TACKLE, MOVE_POUND); }
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(3000); HP(3000); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
        TURN { MOVE(player, MOVE_POUND, dynamax: TRUE); }
        TURN { MOVE(player, MOVE_POUND); }
        TURN { MOVE(player, MOVE_POUND); }
    } THEN {
        EXPECT(!IsDynamaxed(0));
        EXPECT_EQ(gBattleStruct->choicedMove[0], MOVE_TACKLE);
    }
}

SINGLE_BATTLE_TEST("Kleen powered moves apply Adaptability only to Crawdaunt's new Tera type")
{
    GIVEN {
        PLAYER(SPECIES_CRAWDAUNT) { Ability(ABILITY_ADAPTABILITY); TeraType(TYPE_NORMAL); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE, tera: TRUE); }
    } THEN {
        EXPECT(IsTerastallized(0));
        EXPECT_EQ(GetTeraMultiplier(0, TYPE_WATER), UQ_4_12(1.5));
        EXPECT_EQ(GetTeraMultiplier(0, TYPE_DARK), UQ_4_12(1.5));
        EXPECT_EQ(GetTeraMultiplier(0, TYPE_NORMAL), UQ_4_12(2.0));
        player->ability = ABILITY_NONE;
        player->innate = ABILITY_ADAPTABILITY;
        EXPECT_EQ(GetTeraMultiplier(0, TYPE_WATER), UQ_4_12(1.5));
        EXPECT_EQ(GetTeraMultiplier(0, TYPE_NORMAL), UQ_4_12(2.0));
        EXPECT_EQ(GetTeraMultiplier(0, TYPE_FIRE), UQ_4_12(1.0));
    }
}

SINGLE_BATTLE_TEST("Kleen powered moves preserve Stellar boosts only for Stellar Terapagos")
{
    u32 species;
    PARAMETRIZE { species = SPECIES_TERAPAGOS_TERASTAL; }
    PARAMETRIZE { species = SPECIES_WOBBUFFET; }
    GIVEN {
        PLAYER(species) { TeraType(TYPE_STELLAR); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE, tera: TRUE); }
    } THEN {
        EXPECT(IsTerastallized(0));
        EXPECT_EQ(IsTypeStellarBoosted(0, TYPE_NORMAL), species == SPECIES_TERAPAGOS_TERASTAL);
    }
}

TEST("Kleen powered moves target both opponents only when Stellar Starstorm is selected")
{
    InitMoveSelection();
    gBattleMons[0].species = SPECIES_TERAPAGOS_TERASTAL;
    EXPECT_EQ(GetMoveTargetForSelection(0, MOVE_TERA_STARSTORM), MOVE_TARGET_SELECTED);
    gBattleStruct->tera.playerSelect = TRUE;
    EXPECT_EQ(GetMoveTargetForSelection(0, MOVE_TERA_STARSTORM), MOVE_TARGET_BOTH);
    EXPECT_EQ(GetMoveDisplayTyping(0, MOVE_TERA_STARSTORM), TYPE_STELLAR);
    EXPECT_EQ(GetBattlerMoveTargetType(0, MOVE_TERA_STARSTORM), MOVE_TARGET_SELECTED);
    gBattleStruct->tera.playerSelect = FALSE;
    EXPECT_EQ(GetMoveTargetForSelection(0, MOVE_TERA_STARSTORM), MOVE_TARGET_SELECTED);
    FreeBattleResources();
}

DOUBLE_BATTLE_TEST("Kleen powered moves hit both foes with Starstorm on the turn Terapagos transforms")
{
    GIVEN {
        PLAYER(SPECIES_TERAPAGOS_TERASTAL) { TeraType(TYPE_STELLAR); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(3000); HP(3000); }
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(3000); HP(3000); }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_TERA_STARSTORM, tera: TRUE, target: opponentLeft);
            MOVE(playerRight, MOVE_CELEBRATE);
            MOVE(opponentLeft, MOVE_CELEBRATE);
            MOVE(opponentRight, MOVE_CELEBRATE);
        }
    } THEN {
        EXPECT_EQ(playerLeft->species, SPECIES_TERAPAGOS_STELLAR);
        EXPECT_LT(opponentLeft->hp, 3000);
        EXPECT_LT(opponentRight->hp, 3000);
    }
}

TEST("Kleen powered moves preview Mega Pixilate on a copy and honor suppression and custom traits")
{
    InitMoveSelection();
    gBattleMons[0].species = SPECIES_GARDEVOIR;
    gBattleMons[0].ability = ABILITY_SYNCHRONIZE;
    gBattleMons[0].item = ITEM_GARDEVOIRITE;
    gPlayerParty[0] = (struct Pokemon){.box.species = SPECIES_GARDEVOIR, .box.heldItem = ITEM_GARDEVOIRITE};
    EXPECT_EQ(GetMoveDisplayTyping(0, MOVE_HYPER_VOICE), TYPE_NORMAL);
    gBattleStruct->mega.playerSelect = TRUE;
    EXPECT_EQ(GetMoveDisplayTyping(0, MOVE_HYPER_VOICE), TYPE_FAIRY);
    EXPECT_EQ(gBattleMons[0].species, SPECIES_GARDEVOIR);
    EXPECT_EQ(gBattleMons[0].ability, ABILITY_SYNCHRONIZE);
    EXPECT_EQ((u32)gPlayerParty[0].box.species, SPECIES_GARDEVOIR);
    gStatuses3[0] |= STATUS3_GASTRO_ACID;
    EXPECT_EQ(GetMoveDisplayTyping(0, MOVE_HYPER_VOICE), TYPE_NORMAL);
    gStatuses3[0] &= ~STATUS3_GASTRO_ACID;
    gPlayerParty[0].box.traits.ability = ABILITY_AERILATE;
    EXPECT_EQ(GetMoveDisplayTyping(0, MOVE_HYPER_VOICE), TYPE_FLYING);
    gPlayerParty[0].box.traits.ability = ABILITY_SYNCHRONIZE;
    gPlayerParty[0].box.traits.customInnate = TRUE;
    gPlayerParty[0].box.traits.innate = ABILITY_AERILATE;
    gPlayerParty[0].box.innateActive = TRUE;
    EXPECT_EQ(GetMoveDisplayTyping(0, MOVE_HYPER_VOICE), TYPE_FLYING);
    gBattleStruct->mega.playerSelect = FALSE;
    EXPECT_EQ(GetMoveDisplayTyping(0, MOVE_HYPER_VOICE), TYPE_NORMAL);
    FreeBattleResources();
}

SINGLE_BATTLE_TEST("Kleen powered moves Mega Gardevoir converts Hyper Voice on the first turn")
{
    GIVEN {
        PLAYER(SPECIES_GARDEVOIR) { Ability(ABILITY_SYNCHRONIZE); Item(ITEM_GARDEVOIRITE); }
        OPPONENT(SPECIES_SABLEYE) { HP(3000); MaxHP(3000); }
    } WHEN {
        TURN { MOVE(player, MOVE_HYPER_VOICE, megaEvolve: TRUE); MOVE(opponent, MOVE_CELEBRATE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_MEGA_EVOLUTION, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_HYPER_VOICE, player);
        HP_BAR(opponent);
        MESSAGE("It's super effective!");
    } THEN {
        EXPECT_EQ(player->species, SPECIES_GARDEVOIR_MEGA);
        EXPECT(BattlerHasTrait(0, ABILITY_PIXILATE));
    }
}

SINGLE_BATTLE_TEST("Kleen powered moves Mega Banette new Prankster priority before faster foe")
{
    GIVEN {
        PLAYER(SPECIES_BANETTE) { Speed(5); Item(ITEM_BANETTITE); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(500); }
    } WHEN {
        TURN { MOVE(player, MOVE_SWORDS_DANCE, megaEvolve: TRUE); MOVE(opponent, MOVE_CELEBRATE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_MEGA_EVOLUTION, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SWORDS_DANCE, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_CELEBRATE, opponent);
    } THEN {
        EXPECT_EQ(player->species, SPECIES_BANETTE_MEGA);
        EXPECT(BattlerHasTrait(0, ABILITY_PRANKSTER));
    }
}

TEST("Kleen powered moves resist ability conversion while retaining Ion Deluge and Electrify")
{
    InitMoveSelection();
    gBattleMons[0].ability = ABILITY_PIXILATE;
    SetTypeBeforeUsingMove(MOVE_BREAKNECK_BLITZ, 0);
    EXPECT_EQ(gBattleStruct->dynamicMoveType, 0);
    EXPECT(!gBattleStruct->ateBoost[0]);
    gFieldStatuses |= STATUS_FIELD_ION_DELUGE;
    SetTypeBeforeUsingMove(MOVE_BREAKNECK_BLITZ, 0);
    EXPECT_EQ(gBattleStruct->dynamicMoveType, F_DYNAMIC_TYPE_SET | TYPE_ELECTRIC);
    gFieldStatuses &= ~STATUS_FIELD_ION_DELUGE;
    gBattleMons[0].ability = ABILITY_NONE;
    gBattleMons[0].innate = ABILITY_NORMALIZE;
    SetTypeBeforeUsingMove(MOVE_SHATTERED_PSYCHE, 0);
    EXPECT_EQ(gBattleStruct->dynamicMoveType, 0);
    gStatuses4[0] |= STATUS4_ELECTRIFIED;
    SetTypeBeforeUsingMove(MOVE_SHATTERED_PSYCHE, 0);
    EXPECT_EQ(gBattleStruct->dynamicMoveType, F_DYNAMIC_TYPE_SET | TYPE_ELECTRIC);
    FreeBattleResources();
}

TEST("Kleen powered moves let the AI compare signature and generic power without disturbing a queue")
{
    u8 effectiveness;
    InitMoveSelection();
    gBattleMons[1].item = ITEM_PIKANIUM_Z;
    gBattleMons[1].species = SPECIES_PIKACHU;
    gBattleMons[1].moves[0] = MOVE_VOLT_TACKLE;
    gBattleStruct->zmove.baseMoves[1] = MOVE_THUNDERBOLT;
    gBattleStruct->zmove.chosenZMove = MOVE_SHATTERED_PSYCHE;
    gBattleStruct->zmove.activeSplit = SPLIT_SPECIAL;
    gBattleStruct->dynamicMoveType = F_DYNAMIC_TYPE_SET | TYPE_WATER;
    s32 signature = AI_CalcDamage(MOVE_VOLT_TACKLE, 1, 0, &effectiveness, TRUE, 0);
    gBattleMons[1].item = ITEM_ELECTRIUM_Z;
    s32 generic = AI_CalcDamage(MOVE_VOLT_TACKLE, 1, 0, &effectiveness, TRUE, 0);
    EXPECT_GT(generic, 0);
    EXPECT_GT(signature, generic);
    EXPECT_EQ(gBattleStruct->zmove.chosenZMove, MOVE_SHATTERED_PSYCHE);
    EXPECT_EQ(gBattleStruct->zmove.baseMoves[1], MOVE_THUNDERBOLT);
    EXPECT_EQ((u32)gBattleStruct->zmove.activeSplit, SPLIT_SPECIAL);
    EXPECT(!gBattleStruct->zmove.active);
    EXPECT_EQ(gBattleStruct->dynamicMoveType, F_DYNAMIC_TYPE_SET | TYPE_WATER);
    FreeBattleResources();
}

SINGLE_BATTLE_TEST("Kleen powered moves keep the selected Z attack and PP slot when Encore lands first")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(200); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(50); Item(ITEM_NORMALIUM_Z); Moves(MOVE_CELEBRATE, MOVE_TACKLE); }
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); MOVE(opponent, MOVE_CELEBRATE); }
        TURN { MOVE(player, MOVE_ENCORE); MOVE(opponent, MOVE_TACKLE, zMove: TRUE); }
    } THEN {
        EXPECT_LT(player->hp, player->maxHP);
        EXPECT_EQ(opponent->pp[0], gBattleMoves[MOVE_CELEBRATE].pp - 1);
        EXPECT_EQ(opponent->pp[1], gBattleMoves[MOVE_TACKLE].pp - 1);
    }
}

SINGLE_BATTLE_TEST("Kleen powered moves cannot establish a new Choice lock during Dynamax")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Item(ITEM_CHOICE_BAND); Moves(MOVE_TACKLE, MOVE_POUND); }
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(3000); HP(3000); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE, dynamax: TRUE); }
        TURN { MOVE(player, MOVE_POUND); }
        TURN { MOVE(player, MOVE_POUND); }
    } THEN {
        EXPECT(!IsDynamaxed(0));
        EXPECT_EQ(gBattleStruct->choicedMove[0], MOVE_NONE);
    }
}
