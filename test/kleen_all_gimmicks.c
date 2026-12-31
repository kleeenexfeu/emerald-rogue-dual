#include "global.h"
#include "test/battle.h"
#include "battle_main.h"
#include "battle_controllers.h"
#include "battle_interface.h"
#include "battle_setup.h"
#include "battle_tweaks.h"
#include "battle_util.h"
#include "battle_z_move.h"
#include "event_data.h"
#include "item.h"
#include "palette.h"
#include "constants/rgb.h"

// Kleen | Recorded battles skip Rogue's trainer setup. Supply the actual
// key items and battle flags so the next turn's eligibility checks run too.
static void EnableAllGimmicks(void)
{
    SetBattleTweak(TWEAK_ALL_GIMMICKS, TRUE);
    ClearBag();
    EXPECT(AddBagItem(ITEM_MEGA_RING, 1));
    EXPECT(AddBagItem(ITEM_Z_POWER_RING, 1));
    EXPECT(AddBagItem(ITEM_DYNAMAX_BAND, 1));
    EXPECT(AddBagItem(ITEM_TERA_ORB, 1));
    FlagSet(FLAG_ROGUE_DYNAMAX_BATTLE);
    FlagSet(FLAG_ROGUE_TERASTALLIZE_BATTLE);
    FlagSet(FLAG_ROGUE_TERA_ORB_CHARGED);
}

static void DisableAllGimmicks(void)
{
    FlagClear(FLAG_ROGUE_DYNAMAX_BATTLE);
    FlagClear(FLAG_ROGUE_TERASTALLIZE_BATTLE);
    FlagClear(FLAG_ROGUE_TERA_ORB_CHARGED);
    ClearBag();
    SetBattleTweak(TWEAK_ALL_GIMMICKS, FALSE);
    SetBattleTweak(TWEAK_FLEXIBLE_Z_CRYSTALS, FALSE);
}

SINGLE_BATTLE_TEST("Kleen all gimmicks five different party members spend one use each across switches")
{
    GIVEN {
        EnableAllGimmicks();
        PLAYER(SPECIES_GARDEVOIR) { Item(ITEM_GARDEVOIRITE); }
        PLAYER(SPECIES_NECROZMA_DUSK_MANE) { Item(ITEM_ULTRANECROZIUM_Z); }
        PLAYER(SPECIES_TAUROS) { Item(ITEM_NORMALIUM_Z); }
        PLAYER(SPECIES_CHARIZARD);
        PLAYER(SPECIES_WYNAUT) { TeraType(TYPE_WATER); }
        OPPONENT(SPECIES_MAGIKARP) { MaxHP(999); HP(999); Defense(400); SpDefense(400); }
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE, megaEvolve: TRUE); }
        TURN { SWITCH(player, 1); }
        TURN { MOVE(player, MOVE_CELEBRATE, ultraBurst: TRUE); }
        TURN { SWITCH(player, 2); }
        TURN { MOVE(player, MOVE_TACKLE, zMove: TRUE); }
        TURN { SWITCH(player, 3); }
        TURN { MOVE(player, MOVE_EMBER, dynamax: TRUE); }
        TURN { SWITCH(player, 4); }
        TURN { MOVE(player, MOVE_CELEBRATE, tera: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_MEGA_EVOLUTION, player);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_ULTRA_BURST, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BREAKNECK_BLITZ, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_G_MAX_WILDFIRE, player);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_TERA_ACTIVATE, player);
    } THEN {
        EXPECT(AllowAllGimmicks());
        EXPECT(HasTrainerMegaEvolved(0));
        EXPECT(HasTrainerUltraBursted(0));
        EXPECT(gBattleStruct->zmove.used[0]);
        EXPECT(gBattleStruct->dynamax.alreadyDynamaxed[B_SIDE_PLAYER]);
        EXPECT(gBattleStruct->tera.alreadyTerastallized[0]);
        EXPECT(!FlagGet(FLAG_ROGUE_TERA_ORB_CHARGED));
        EXPECT_EQ(gBattleStruct->tera.isTerastallized[B_SIDE_PLAYER], gBitTable[4]);
        EXPECT_EQ(GetBattlerType(0, 0, FALSE), TYPE_WATER);
        EXPECT_EQ((u32)gPlayerParty[0].box.species, SPECIES_GARDEVOIR_MEGA);
        EXPECT_EQ((u32)gPlayerParty[1].box.species, SPECIES_NECROZMA_ULTRA);
        EXPECT(!IsDynamaxed(0));
        EXPECT_EQ((u32)gPlayerParty[3].box.species, SPECIES_CHARIZARD);
        EXPECT_EQ(gPlayerParty[3].maxHP, PLAYER_PARTY[3].maxHP);
        RestorePartyAfterBattle();
        for (u32 slot = 0; slot < 5; slot++)
        {
            EXPECT_EQ((u32)gPlayerParty[slot].box.species, PLAYER_PARTY[slot].box.species);
            EXPECT_EQ((u32)gPlayerParty[slot].box.heldItem, PLAYER_PARTY[slot].box.heldItem);
            EXPECT_EQ(gBattleStruct->changedSpecies[B_SIDE_PLAYER][slot], SPECIES_NONE);
        }
        DisableAllGimmicks();
    }
}

DOUBLE_BATTLE_TEST("Kleen all gimmicks Mega and Ultra Burst face Tera and Dynamax on the same turn")
{
    GIVEN {
        EnableAllGimmicks();
        PLAYER(SPECIES_GARDEVOIR) { Speed(400); Item(ITEM_GARDEVOIRITE); }
        PLAYER(SPECIES_NECROZMA_DAWN_WINGS) { Speed(200); Item(ITEM_ULTRANECROZIUM_Z); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(300); TeraType(TYPE_WATER); }
        OPPONENT(SPECIES_WYNAUT) { Speed(100); }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_CELEBRATE, megaEvolve: TRUE);
            MOVE(opponentLeft, MOVE_CELEBRATE, tera: TRUE);
            MOVE(playerRight, MOVE_CELEBRATE, ultraBurst: TRUE);
            MOVE(opponentRight, MOVE_CELEBRATE, dynamax: TRUE);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_MEGA_EVOLUTION, playerLeft);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_TERA_ACTIVATE, opponentLeft);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_ULTRA_BURST, playerRight);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_DYNAMAX_GROWTH, opponentRight);
    } THEN {
        EXPECT_EQ(playerLeft->species, SPECIES_GARDEVOIR_MEGA);
        EXPECT_EQ(playerRight->species, SPECIES_NECROZMA_ULTRA);
        EXPECT(HasTrainerMegaEvolved(2));
        EXPECT(HasTrainerUltraBursted(0));
        EXPECT(!gBattleStruct->zmove.used[2]);
        EXPECT(IsTerastallized(1));
        EXPECT(IsDynamaxed(3));
        EXPECT(!IsTerastallized(3));
        EXPECT(!IsDynamaxed(1));
        EXPECT(!gBattleStruct->dynamax.alreadyDynamaxed[B_SIDE_PLAYER]);
        EXPECT(FlagGet(FLAG_ROGUE_TERA_ORB_CHARGED));
        EXPECT_EQ(gBattleStruct->mega.toEvolve | gBattleStruct->burst.toBurst
                  | gBattleStruct->tera.toTera | gBattleStruct->dynamax.toDynamax, 0);
        DisableAllGimmicks();
    }
}

DOUBLE_BATTLE_TEST("Kleen all gimmicks spending Tera or Dynamax leaves the other choice on the partner")
{
    bool32 useTera, useMax;
    PARAMETRIZE { useTera = TRUE;  useMax = FALSE; }
    PARAMETRIZE { useTera = FALSE; useMax = TRUE; }
    PARAMETRIZE { useTera = TRUE;  useMax = TRUE; }
    GIVEN {
        EnableAllGimmicks();
        PLAYER(SPECIES_WYNAUT) { TeraType(TYPE_GRASS); }
        PLAYER(SPECIES_CHARIZARD) { TeraType(TYPE_WATER); }
        OPPONENT(SPECIES_MAGIKARP);
        OPPONENT(SPECIES_FEEBAS);
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_CELEBRATE, tera: useTera);
            MOVE(playerRight, MOVE_CELEBRATE, dynamax: useMax);
        }
    } THEN {
        EXPECT_EQ(!!IsTerastallized(0), useTera);
        EXPECT_EQ(!!IsGigantamaxed(2), useMax);
        EXPECT_EQ(!!CanDynamax(2), !useMax);
        EXPECT_EQ(!!CanTerastallize(0), !useTera);
        EXPECT(!CanDynamax(0));
        EXPECT(!CanTerastallize(2));
        EXPECT_EQ(!!FlagGet(FLAG_ROGUE_TERA_ORB_CHARGED), !useTera);
        DisableAllGimmicks();
    }
}

// Kleen | Test the same position with a fresh replacement and then with
// the original user back. Its history belongs to the party member.
DOUBLE_BATTLE_TEST("Kleen all gimmicks only the former Max user loses Tera after expiry or an early switch")
{
    bool32 earlySwitch;
    PARAMETRIZE { earlySwitch = FALSE; }
    PARAMETRIZE { earlySwitch = TRUE; }
    GIVEN {
        EnableAllGimmicks();
        PLAYER(SPECIES_CHARIZARD) { TeraType(TYPE_GRASS); }
        PLAYER(SPECIES_WYNAUT) { TeraType(TYPE_WATER); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_MAGIKARP);
        OPPONENT(SPECIES_FEEBAS);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_CELEBRATE, dynamax: TRUE); }
        if (earlySwitch)
        {
            TURN { SWITCH(playerLeft, 2); }
            TURN { SWITCH(playerLeft, 0); }
        }
        else
        {
            TURN {}
            TURN {}
        }
    } THEN {
        EXPECT_EQ(playerLeft->species, SPECIES_CHARIZARD);
        EXPECT(!IsDynamaxed(0));
        EXPECT(!CanDynamax(2));
        EXPECT(!CanTerastallize(0));
        EXPECT(CanTerastallize(2));
        EXPECT(FlagGet(FLAG_ROGUE_TERA_ORB_CHARGED));
        DisableAllGimmicks();
    }
}

DOUBLE_BATTLE_TEST("Kleen all gimmicks Z and G-Max attacks use their own PP and hit separate targets")
{
    bool32 flexible;
    PARAMETRIZE { flexible = FALSE; }
    PARAMETRIZE { flexible = TRUE; }
    GIVEN {
        EnableAllGimmicks();
        SetBattleTweak(TWEAK_FLEXIBLE_Z_CRYSTALS, flexible);
        PLAYER(SPECIES_TAUROS) { Speed(400); Item(ITEM_NORMALIUM_Z); }
        PLAYER(SPECIES_CHARIZARD) { Speed(300); Item(flexible ? ITEM_FIRIUM_Z : ITEM_NONE); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(200); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(100); }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_TACKLE, zMove: TRUE, target: opponentRight);
            MOVE(playerRight, MOVE_EMBER, dynamax: TRUE, target: opponentLeft);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BREAKNECK_BLITZ, playerLeft);
        HP_BAR(opponentRight);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_G_MAX_WILDFIRE, playerRight);
        HP_BAR(opponentLeft);
    } THEN {
        EXPECT_EQ(playerLeft->pp[0], gBattleMoves[MOVE_TACKLE].pp - 1);
        EXPECT_EQ(playerRight->pp[0], gBattleMoves[MOVE_EMBER].pp - 1);
        EXPECT(gBattleStruct->zmove.used[0] && gBattleStruct->zmove.used[2]);
        EXPECT(!gBattleStruct->zmove.used[1] && !gBattleStruct->zmove.used[3]);
        EXPECT(!IsDynamaxed(0));
        EXPECT(IsGigantamaxed(2));
        DisableAllGimmicks();
    }
}

SINGLE_BATTLE_TEST("Kleen all gimmicks Ultra Necrozma can still use its signature Z-Move the next turn")
{
    bool32 flexible;
    PARAMETRIZE { flexible = FALSE; }
    PARAMETRIZE { flexible = TRUE; }
    GIVEN {
        EnableAllGimmicks();
        SetBattleTweak(TWEAK_FLEXIBLE_Z_CRYSTALS, flexible);
        PLAYER(SPECIES_NECROZMA_DUSK_MANE) { Item(ITEM_ULTRANECROZIUM_Z); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE, ultraBurst: TRUE); }
        TURN { MOVE(player, MOVE_PHOTON_GEYSER, zMove: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_ULTRA_BURST, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_LIGHT_THAT_BURNS_THE_SKY, player);
        HP_BAR(opponent);
    } THEN {
        EXPECT_EQ(player->species, SPECIES_NECROZMA_ULTRA);
        EXPECT(HasTrainerUltraBursted(0));
        EXPECT(gBattleStruct->zmove.used[0]);
        EXPECT(!HasUsableZMove(0));
        EXPECT(!HasTrainerMegaEvolved(0));
        DisableAllGimmicks();
    }
}

// Kleen | Recorded commands can request a gimmick the real menu would
// never offer. Exercise the same list and selection code used by Fight.
static void SetMenuMon(u32 battler, u16 species, u16 item)
{
    struct Pokemon *party = GetBattlerParty(battler);
    party[gBattlerPartyIndexes[battler]] = (struct Pokemon){
        .box.species = species, .box.heldItem = item, .box.teraType = 1 + TYPE_WATER,
    };
    gBattleMons[battler] = (struct BattlePokemon){
        .species = species, .item = item, .level = 50, .hp = 100, .maxHP = 100,
        .moves = {MOVE_DRAGON_ASCENT, MOVE_TACKLE, MOVE_TERA_BLAST, MOVE_EARTHQUAKE},
        .pp = {5, 10, 5, 10}, .type1 = TYPE_FLYING, .type2 = TYPE_DRAGON, .type3 = TYPE_MYSTERY,
    };
    GetUsableZMoves(battler, gBattleMons[battler].moves);
}

static void BeginGimmickMenu(void)
{
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE | BATTLE_TYPE_TRAINER;
    gBattlersCount = 4;
    AllocateBattleResources();
    EnableAllGimmicks();
    SetGimmickScope(GIMMICK_SCOPE_NORMAL);
    for (u32 i = 0; i < gBattlersCount; ++i)
    {
        gBattlerPositions[i] = i;
        gBattlerPartyIndexes[i] = i / 2;
        SetMenuMon(i, SPECIES_RAYQUAZA, ITEM_NONE);
    }
}

static void EndGimmickMenu(void)
{
    SetGimmickScope(GIMMICK_SCOPE_NORMAL);
    DisableAllGimmicks();
    FreeBattleResources();
}

TEST("Kleen all gimmicks Gale Wings checks the resolved Max type without changing the last attack")
{
    BeginGimmickMenu();
    SetMenuMon(0, SPECIES_TALONFLAME, ITEM_NONE);
    gBattleStruct->dynamax.usingMaxMove[0] = TRUE;
    gBattleStruct->dynamax.splits[0] = SPLIT_SPECIAL;
    gBattleStruct->dynamicMoveType = F_DYNAMIC_TYPE_SET | TYPE_WATER;
    gBattleMons[0].ability = ABILITY_GALE_WINGS;
    gBattleMons[0].speedIV = 1; // Hidden Power Flying with all other IVs even.
    EXPECT_EQ(GetMaxMoveForSelection(0, MOVE_HIDDEN_POWER), MOVE_MAX_AIRSTREAM);
    EXPECT_EQ(GetMovePriority(0, MOVE_HIDDEN_POWER), 1);
    EXPECT_EQ(GetMovePriority(0, MOVE_TACKLE), 0);
    gBattleMons[0].ability = ABILITY_AERILATE;
    gBattleMons[0].innate = ABILITY_GALE_WINGS;
    EXPECT_EQ(GetMovePriority(0, MOVE_TACKLE), 1);
    EXPECT_EQ(GetMovePriority(0, MOVE_MAX_STRIKE), 0);
    EXPECT_EQ(GetMovePriority(0, MOVE_PROTECT), 4);
    gStatuses3[0] |= STATUS3_GASTRO_ACID;
    EXPECT_EQ(GetMovePriority(0, MOVE_TACKLE), 0);
    gStatuses3[0] &= ~STATUS3_GASTRO_ACID;
    EXPECT_EQ(gBattleStruct->dynamax.splits[0], SPLIT_SPECIAL);
    EXPECT_EQ(gBattleStruct->dynamicMoveType, F_DYNAMIC_TYPE_SET | TYPE_WATER);
    EndGimmickMenu();
}

// Kleen | The cursor is only focus. Check every preview bit independently
// of the controller's priority order so a second stale flag cannot hide.
static void ExpectGimmickInput(u8 *cursor, u32 options, u16 keys, u32 action, u8 focus, u32 selected)
{
    EXPECT_EQ(UpdateMoveGimmickMenu(0, options, cursor, keys), action);
    EXPECT_EQ(*cursor, focus);
    u32 active = (gBattleStruct->mega.playerSelect ? MOVE_GIMMICK_MEGA : 0)
               | (gBattleStruct->burst.playerSelect ? MOVE_GIMMICK_BURST : 0)
               | (gBattleStruct->zmove.viewing ? MOVE_GIMMICK_Z : 0)
               | (gBattleStruct->dynamax.playerSelect ? MOVE_GIMMICK_MAX : 0)
               | (gBattleStruct->tera.playerSelect ? MOVE_GIMMICK_TERA : 0);
    EXPECT_EQ(active, selected);
}

TEST("Kleen all gimmicks two allies facing one trainer share only the opposing team's uses")
{
    u16 oldB = gTrainerBattleOpponent_B;
    BeginGimmickMenu();
    gBattleTypeFlags |= BATTLE_TYPE_INGAME_PARTNER | BATTLE_TYPE_MULTI;
    gTrainerBattleOpponent_B = 0xFFFF;
    EXPECT(!IsPartnerMonFromSameTrainer(0));
    EXPECT(IsPartnerMonFromSameTrainer(1));
    EXPECT(CanTerastallize(3));
    PrepareBattlerForTera(1);
    EXPECT(!CanTerastallize(3));
    gBattleStruct->mega.alreadyEvolved[B_POSITION_OPPONENT_LEFT] = TRUE;
    gBattleStruct->burst.alreadyBursted[B_POSITION_OPPONENT_LEFT] = TRUE;
    EXPECT(HasTrainerMegaEvolved(3));
    EXPECT(HasTrainerUltraBursted(3));

    // A real second opponent keeps its own choices.
    gTrainerBattleOpponent_B = 1;
    gBattleTypeFlags |= BATTLE_TYPE_TWO_OPPONENTS;
    EXPECT(CanTerastallize(3));
    EXPECT(!HasTrainerMegaEvolved(3));
    EXPECT(!HasTrainerUltraBursted(3));
    gTrainerBattleOpponent_B = oldB;
    EndGimmickMenu();
}

// Kleen | Fight checks for Struggle before opening the gimmick menu.
TEST("Kleen all gimmicks Disable forces Struggle only when the last usable move is blocked")
{
    BeginGimmickMenu();
    SetBattleTweak(TWEAK_FLEXIBLE_Z_CRYSTALS, TRUE);
    SetMenuMon(0, SPECIES_RAYQUAZA, ITEM_FLYINIUM_Z);
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), MOVE_GIMMICK_MEGA | MOVE_GIMMICK_Z | MOVE_GIMMICK_MAX | MOVE_GIMMICK_TERA);
    gDisableStructs[0].disabledMove = MOVE_DRAGON_ASCENT;
    gDisableStructs[0].disableTimer = 2;
    EXPECT(!AreAllMovesUnusable(0));
    for (u32 slot = 1; slot < MAX_MON_MOVES; ++slot)
        gBattleMons[0].pp[slot] = 0;
    EXPECT(AreAllMovesUnusable(0));
    EXPECT(gProtectStructs[0].noValidMoves);
    EXPECT(!HasUsedBattleTransformation(0));
    EXPECT(!gBattleStruct->zmove.used[0]);
    EXPECT(FlagGet(FLAG_ROGUE_TERA_ORB_CHARGED));
    gDisableStructs[0].disabledMove = MOVE_NONE;
    gDisableStructs[0].disableTimer = 0;
    EXPECT(!AreAllMovesUnusable(0));
    EXPECT(!gProtectStructs[0].noValidMoves);
    EndGimmickMenu();
}

// Kleen | The move determines the Z entry, even with a Max preview on.
// Cancelling or changing a preview never commits a party slot or trainer.
TEST("Kleen all gimmicks flexible crystals allow four choices and reversible Z and Max previews")
{
    BeginGimmickMenu();
    u8 cursor = MOVE_GIMMICK_NONE;
    SetMenuMon(0, SPECIES_RAYQUAZA, ITEM_FLYINIUM_Z);
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), MOVE_GIMMICK_Z);
    EXPECT_EQ(GetMoveGimmickOptions(0, 1), MOVE_GIMMICK_NONE);
    SetBattleTweak(TWEAK_FLEXIBLE_Z_CRYSTALS, TRUE);
    u32 choices = GetMoveGimmickOptions(0, 0);
    EXPECT_EQ(choices, MOVE_GIMMICK_MEGA | MOVE_GIMMICK_Z | MOVE_GIMMICK_MAX | MOVE_GIMMICK_TERA);
    ExpectGimmickInput(&cursor, choices, START_BUTTON, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_MEGA, 0);
    ExpectGimmickInput(&cursor, choices, DPAD_RIGHT, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_Z, 0);
    ExpectGimmickInput(&cursor, choices, A_BUTTON, GIMMICK_INPUT_APPLY, 0, MOVE_GIMMICK_Z);
    ExpectGimmickInput(&cursor, choices, START_BUTTON, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_Z, MOVE_GIMMICK_Z);
    ExpectGimmickInput(&cursor, choices, DPAD_RIGHT, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_MAX, MOVE_GIMMICK_Z);
    ExpectGimmickInput(&cursor, choices, A_BUTTON, GIMMICK_INPUT_APPLY, 0, MOVE_GIMMICK_MAX);
    EXPECT_EQ(GetMoveGimmickOptions(0, 1), choices & ~MOVE_GIMMICK_Z);
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), choices);
    ExpectGimmickInput(&cursor, choices, START_BUTTON, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_MAX, MOVE_GIMMICK_MAX);
    ExpectGimmickInput(&cursor, choices, DPAD_LEFT, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_Z, MOVE_GIMMICK_MAX);
    ExpectGimmickInput(&cursor, choices, B_BUTTON, GIMMICK_INPUT_CANCEL, 0, MOVE_GIMMICK_MAX);
    ExpectGimmickInput(&cursor, choices, B_BUTTON, GIMMICK_INPUT_APPLY, 0, 0);
    EXPECT(!HasUsedBattleTransformation(0));
    EXPECT(!gBattleStruct->zmove.used[0]);
    SetBattleTweak(TWEAK_FLEXIBLE_Z_CRYSTALS, FALSE);
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), MOVE_GIMMICK_Z);
    EndGimmickMenu();
}

TEST("Kleen all gimmicks flexible crystals work independently and respect partner reservations and item requirements")
{
    BeginGimmickMenu();
    SetBattleTweak(TWEAK_ALL_GIMMICKS, FALSE);
    SetBattleTweak(TWEAK_FLEXIBLE_Z_CRYSTALS, TRUE);
    FlagClear(FLAG_ROGUE_TERASTALLIZE_BATTLE);
    SetMenuMon(0, SPECIES_TAUROS, ITEM_NORMALIUM_Z);
    SetMenuMon(2, SPECIES_TAUROS, ITEM_NORMALIUM_Z);
    EXPECT_EQ(GetMoveGimmickOptions(0, 1), MOVE_GIMMICK_Z | MOVE_GIMMICK_MAX);
    QueueZMove(0, MOVE_TACKLE);
    EXPECT_EQ(GetMoveGimmickOptions(2, 1), MOVE_GIMMICK_MAX);
    ClearQueuedZMove(0);
    EXPECT_EQ(GetMoveGimmickOptions(2, 1), MOVE_GIMMICK_Z | MOVE_GIMMICK_MAX);
    FlagClear(FLAG_ROGUE_DYNAMAX_BATTLE);
    EXPECT_EQ(GetMoveGimmickOptions(2, 1), MOVE_GIMMICK_Z | MOVE_GIMMICK_TERA);
    FlagClear(FLAG_ROGUE_TERA_ORB_CHARGED);
    EXPECT_EQ(GetMoveGimmickOptions(2, 1), MOVE_GIMMICK_Z);
    ClearBag();
    SetMenuMon(2, SPECIES_RAYQUAZA, ITEM_FLYINIUM_Z);
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_NONE);
    EnableAllGimmicks();
    SetMenuMon(2, SPECIES_CHARIZARD, ITEM_CHARIZARDITE_X);
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_MEGA | MOVE_GIMMICK_MAX | MOVE_GIMMICK_TERA);
    SetMenuMon(2, SPECIES_ZACIAN, ITEM_NORMALIUM_Z);
    EXPECT_EQ(GetMoveGimmickOptions(2, 1), MOVE_GIMMICK_Z | MOVE_GIMMICK_TERA);
    EndGimmickMenu();
}

// Kleen | A stone still decides which Mega form is available. The Fight
// menu must also offer the other legal transformations before any is spent.
TEST("Kleen Mega choice Charizardite can preview G-Max Wildfire and cancel without spending a use")
{
    u8 cursor = MOVE_GIMMICK_NONE;
    u32 choices = MOVE_GIMMICK_MEGA | MOVE_GIMMICK_MAX | MOVE_GIMMICK_TERA;
    BeginGimmickMenu();
    SetMenuMon(0, SPECIES_CHARIZARD, ITEM_CHARIZARDITE_X);
    gBattleMons[0].moves[0] = MOVE_EMBER;
    SetBattleTweak(TWEAK_FLEXIBLE_Z_CRYSTALS, FALSE);
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), MOVE_GIMMICK_MEGA);
    SetBattleTweak(TWEAK_FLEXIBLE_Z_CRYSTALS, TRUE);
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), choices);
    ExpectGimmickInput(&cursor, choices, START_BUTTON, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_MEGA, 0);
    ExpectGimmickInput(&cursor, choices, DPAD_RIGHT, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_MAX, 0);
    ExpectGimmickInput(&cursor, choices, A_BUTTON, GIMMICK_INPUT_APPLY, 0, MOVE_GIMMICK_MAX);
    EXPECT_EQ(GetMaxMoveForSelection(0, MOVE_EMBER), MOVE_G_MAX_WILDFIRE);
    ExpectGimmickInput(&cursor, choices, B_BUTTON, GIMMICK_INPUT_APPLY, 0, 0);
    EXPECT(!HasUsedBattleTransformation(0));
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), choices);
    EXPECT(RemoveBagItem(ITEM_MEGA_RING, 1));
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), MOVE_GIMMICK_MAX | MOVE_GIMMICK_TERA);
    EXPECT(RemoveBagItem(ITEM_DYNAMAX_BAND, 1));
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), MOVE_GIMMICK_TERA);
    FlagClear(FLAG_ROGUE_TERA_ORB_CHARGED);
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), MOVE_GIMMICK_NONE);
    EndGimmickMenu();
}

TEST("Kleen Mega choice without All Gimmicks respects the encounter, partner and species rules")
{
    BeginGimmickMenu();
    SetBattleTweak(TWEAK_ALL_GIMMICKS, FALSE);
    SetBattleTweak(TWEAK_FLEXIBLE_Z_CRYSTALS, TRUE);
    SetMenuMon(2, SPECIES_CHARIZARD, ITEM_CHARIZARDITE_Y);
    FlagClear(FLAG_ROGUE_TERASTALLIZE_BATTLE);
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_MEGA | MOVE_GIMMICK_MAX);
    gBattleStruct->dynamax.toDynamax = gBitTable[0];
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_MEGA);
    gBattleStruct->dynamax.toDynamax = 0;
    gBattleStruct->mega.toEvolve = gBitTable[0];
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_MAX);
    gBattleStruct->mega.toEvolve = 0;
    SetMenuMon(2, SPECIES_ZACIAN, ITEM_CHARIZARDITE_Y);
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_NONE);
    SetMenuMon(2, SPECIES_CHARIZARD, ITEM_CHARIZARDITE_Y);
    FlagClear(FLAG_ROGUE_DYNAMAX_BATTLE);
    FlagSet(FLAG_ROGUE_TERASTALLIZE_BATTLE);
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_MEGA | MOVE_GIMMICK_TERA);
    SetBattleTweak(TWEAK_FLEXIBLE_Z_CRYSTALS, FALSE);
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_MEGA);
    EndGimmickMenu();
}

DOUBLE_BATTLE_TEST("Kleen Mega choice G-Max Wildfire keeps the stone and leaves Mega available to the partner")
{
    GIVEN {
        EnableAllGimmicks();
        SetBattleTweak(TWEAK_FLEXIBLE_Z_CRYSTALS, TRUE);
        PLAYER(SPECIES_CHARIZARD) { Item(ITEM_CHARIZARDITE_X); }
        PLAYER(SPECIES_GARDEVOIR) { Item(ITEM_GARDEVOIRITE); }
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(999); HP(999); SpDefense(400); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_EMBER, dynamax: TRUE, target: opponentLeft); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_G_MAX_WILDFIRE, playerLeft);
    } THEN {
        EXPECT(IsGigantamaxed(0));
        EXPECT_EQ(playerLeft->item, ITEM_CHARIZARDITE_X);
        EXPECT(!HasTrainerMegaEvolved(0));
        EXPECT(!CanMegaEvolve(0));
        EXPECT(CanMegaEvolve(2));
        EXPECT(!CanDynamax(2));
        EXPECT(FlagGet(FLAG_ROGUE_TERA_ORB_CHARGED));
        DisableAllGimmicks();
    }
}

DOUBLE_BATTLE_TEST("Kleen Mega choice only one transformation per stone holder even after a switch or Max expiry")
{
    u32 choice;
    PARAMETRIZE { choice = MOVE_GIMMICK_MEGA; }
    PARAMETRIZE { choice = MOVE_GIMMICK_MAX; }
    PARAMETRIZE { choice = MOVE_GIMMICK_TERA; }
    GIVEN {
        EnableAllGimmicks();
        SetBattleTweak(TWEAK_FLEXIBLE_Z_CRYSTALS, TRUE);
        PLAYER(SPECIES_CHARIZARD) { Item(ITEM_CHARIZARDITE_Y); TeraType(TYPE_WATER); }
        PLAYER(SPECIES_GARDEVOIR) { Item(ITEM_GARDEVOIRITE); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_CELEBRATE, megaEvolve: choice == MOVE_GIMMICK_MEGA,
                    dynamax: choice == MOVE_GIMMICK_MAX, tera: choice == MOVE_GIMMICK_TERA); }
        TURN {}
        TURN {}
        TURN { SWITCH(playerLeft, 2); }
        TURN { SWITCH(playerLeft, 0); }
    } THEN {
        EXPECT_EQ(playerLeft->species, choice == MOVE_GIMMICK_MEGA ? SPECIES_CHARIZARD_MEGA_Y : SPECIES_CHARIZARD);
        EXPECT_EQ(playerLeft->item, ITEM_CHARIZARDITE_Y);
        EXPECT(HasUsedBattleTransformation(0));
        EXPECT(!IsDynamaxed(0));
        EXPECT_EQ(!!IsTerastallized(0), choice == MOVE_GIMMICK_TERA);
        EXPECT_EQ(GetMoveGimmickOptions(0, 0), MOVE_GIMMICK_NONE);
        EXPECT_EQ(!!CanMegaEvolve(2), choice != MOVE_GIMMICK_MEGA);
        EXPECT_EQ(!!CanDynamax(2), choice != MOVE_GIMMICK_MAX);
        EXPECT_EQ(!!CanTerastallize(2), choice != MOVE_GIMMICK_TERA);
        DisableAllGimmicks();
    }
}

DOUBLE_BATTLE_TEST("Kleen all gimmicks using Z first locks the holder after switching but leaves its partner free")
{
    GIVEN {
        EnableAllGimmicks();
        SetBattleTweak(TWEAK_FLEXIBLE_Z_CRYSTALS, TRUE);
        PLAYER(SPECIES_RAYQUAZA) { Item(ITEM_FLYINIUM_Z); }
        PLAYER(SPECIES_TAUROS) { Item(ITEM_NORMALIUM_Z); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) { MaxHP(999); HP(999); Defense(500); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_DRAGON_ASCENT, zMove: TRUE, target: opponentLeft); }
        TURN { SWITCH(playerLeft, 2); }
        TURN { SWITCH(playerLeft, 0); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SUPERSONIC_SKYSTRIKE, playerLeft);
    } THEN {
        EXPECT(gBattleStruct->zmove.used[0] && gBattleStruct->zmove.used[2]);
        EXPECT(!CanDynamax(0) && !CanTerastallize(0) && !CanMegaEvolve(0));
        EXPECT(CanDynamax(2) && CanTerastallize(2));
        EXPECT(!HasTrainerMegaEvolved(0));
        EXPECT_EQ(playerLeft->item, ITEM_FLYINIUM_Z);
        DisableAllGimmicks();
    }
}

DOUBLE_BATTLE_TEST("Kleen all gimmicks transforming with a crystal locks only the holder even after Max expires")
{
    u32 choice;
    PARAMETRIZE { choice = MOVE_GIMMICK_MEGA; }
    PARAMETRIZE { choice = MOVE_GIMMICK_TERA; }
    PARAMETRIZE { choice = MOVE_GIMMICK_MAX; }
    GIVEN {
        EnableAllGimmicks();
        SetBattleTweak(TWEAK_FLEXIBLE_Z_CRYSTALS, TRUE);
        PLAYER(SPECIES_RAYQUAZA) { Item(ITEM_FLYINIUM_Z); Moves(MOVE_DRAGON_ASCENT, MOVE_CELEBRATE); TeraType(TYPE_WATER); }
        PLAYER(SPECIES_TAUROS) { Item(ITEM_NORMALIUM_Z); Moves(MOVE_TACKLE, MOVE_CELEBRATE); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_CELEBRATE, megaEvolve: choice == MOVE_GIMMICK_MEGA, tera: choice == MOVE_GIMMICK_TERA, dynamax: choice == MOVE_GIMMICK_MAX); }
        TURN {}
        TURN {}
    } THEN {
        EXPECT(HasUsedBattleTransformation(0));
        EXPECT(!IsDynamaxed(0));
        EXPECT_EQ(!!HasTrainerMegaEvolved(0), choice == MOVE_GIMMICK_MEGA);
        EXPECT_EQ(!!IsTerastallized(0), choice == MOVE_GIMMICK_TERA);
        EXPECT_EQ(!!gBattleStruct->dynamax.alreadyDynamaxed[B_SIDE_PLAYER], choice == MOVE_GIMMICK_MAX);
        EXPECT(!HasUsableZMove(0));
        EXPECT(!CanMegaEvolve(0) && !CanDynamax(0) && !CanTerastallize(0));
        EXPECT_EQ(playerLeft->item, ITEM_FLYINIUM_Z);
        EXPECT(!gBattleStruct->zmove.used[2]);
        EXPECT_EQ(ResolveZMove(2, MOVE_TACKLE), MOVE_BREAKNECK_BLITZ);
        DisableAllGimmicks();
    }
}

TEST("Kleen all gimmicks START opens the row, arrows skip missing icons and A changes the preview")
{
    BeginGimmickMenu();
    u8 cursor = MOVE_GIMMICK_NONE;
    u32 choices = GetMoveGimmickOptions(0, 0);
    EXPECT_EQ(choices, MOVE_GIMMICK_MEGA | MOVE_GIMMICK_MAX | MOVE_GIMMICK_TERA);
    ExpectGimmickInput(&cursor, choices, DPAD_RIGHT, GIMMICK_INPUT_NONE, MOVE_GIMMICK_NONE, MOVE_GIMMICK_NONE);
    ExpectGimmickInput(&cursor, choices, START_BUTTON, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_MEGA, MOVE_GIMMICK_NONE);
    ExpectGimmickInput(&cursor, choices, DPAD_LEFT, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_TERA, MOVE_GIMMICK_NONE);
    ExpectGimmickInput(&cursor, choices, DPAD_RIGHT, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_MEGA, MOVE_GIMMICK_NONE);
    ExpectGimmickInput(&cursor, choices, A_BUTTON, GIMMICK_INPUT_APPLY, MOVE_GIMMICK_NONE, MOVE_GIMMICK_MEGA);
    ExpectGimmickInput(&cursor, choices, START_BUTTON, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_MEGA, MOVE_GIMMICK_MEGA);
    ExpectGimmickInput(&cursor, choices, DPAD_RIGHT, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_MAX, MOVE_GIMMICK_MEGA);
    EXPECT_EQ(GetMoveTargetForSelection(0, MOVE_EARTHQUAKE), MOVE_TARGET_FOES_AND_ALLY);
    ExpectGimmickInput(&cursor, choices, A_BUTTON, GIMMICK_INPUT_APPLY, MOVE_GIMMICK_NONE, MOVE_GIMMICK_MAX);
    EXPECT_EQ(GetMoveTargetForSelection(0, MOVE_EARTHQUAKE), MOVE_TARGET_SELECTED);
    ExpectGimmickInput(&cursor, choices, START_BUTTON, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_MAX, MOVE_GIMMICK_MAX);
    ExpectGimmickInput(&cursor, choices, DPAD_RIGHT, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_TERA, MOVE_GIMMICK_MAX);
    ExpectGimmickInput(&cursor, choices, A_BUTTON, GIMMICK_INPUT_APPLY, MOVE_GIMMICK_NONE, MOVE_GIMMICK_TERA);
    EXPECT_EQ(GetMoveTargetForSelection(0, MOVE_EARTHQUAKE), MOVE_TARGET_FOES_AND_ALLY);
    EXPECT_EQ(GetMoveDisplayTyping(0, MOVE_TERA_BLAST), TYPE_WATER);
    ExpectGimmickInput(&cursor, choices, B_BUTTON, GIMMICK_INPUT_APPLY, MOVE_GIMMICK_NONE, MOVE_GIMMICK_NONE);
    ExpectGimmickInput(&cursor, choices, B_BUTTON, GIMMICK_INPUT_NONE, MOVE_GIMMICK_NONE, MOVE_GIMMICK_NONE);
    EXPECT_EQ(GetMoveDisplayTyping(0, MOVE_TERA_BLAST), TYPE_NORMAL);
    EXPECT_EQ(gBattleStruct->dynamax.toDynamax | gBattleStruct->tera.toTera | gBattleStruct->mega.toEvolve, 0);
    EXPECT(FlagGet(FLAG_ROGUE_TERA_ORB_CHARGED));
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), choices);
    EndGimmickMenu();
}

TEST("Kleen all gimmicks B and START cancel browsing without replacing or spending the previous selection")
{
    BeginGimmickMenu();
    u8 cursor = MOVE_GIMMICK_NONE;
    u32 choices = GetMoveGimmickOptions(0, 0);
    ExpectGimmickInput(&cursor, choices, START_BUTTON, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_MEGA, MOVE_GIMMICK_NONE);
    ExpectGimmickInput(&cursor, choices, DPAD_LEFT, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_TERA, MOVE_GIMMICK_NONE);
    ExpectGimmickInput(&cursor, choices, A_BUTTON, GIMMICK_INPUT_APPLY, MOVE_GIMMICK_NONE, MOVE_GIMMICK_TERA);
    for (u32 i = 0; i < 8; ++i)
    {
        ExpectGimmickInput(&cursor, choices, START_BUTTON, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_TERA, MOVE_GIMMICK_TERA);
        ExpectGimmickInput(&cursor, choices, DPAD_LEFT, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_MAX, MOVE_GIMMICK_TERA);
        ExpectGimmickInput(&cursor, choices, i & 1 ? START_BUTTON : B_BUTTON, GIMMICK_INPUT_CANCEL,
                           MOVE_GIMMICK_NONE, MOVE_GIMMICK_TERA);
        EXPECT_EQ(GetMoveDisplayTyping(0, MOVE_TERA_BLAST), TYPE_WATER);
        EXPECT_EQ(GetMoveTargetForSelection(0, MOVE_EARTHQUAKE), MOVE_TARGET_FOES_AND_ALLY);
    }
    ExpectGimmickInput(&cursor, choices, A_BUTTON, GIMMICK_INPUT_NONE, MOVE_GIMMICK_NONE, MOVE_GIMMICK_TERA);
    ExpectGimmickInput(&cursor, choices, B_BUTTON, GIMMICK_INPUT_APPLY, MOVE_GIMMICK_NONE, MOVE_GIMMICK_NONE);
    EXPECT(FlagGet(FLAG_ROGUE_TERA_ORB_CHARGED));
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), choices);
    EndGimmickMenu();
}

TEST("Kleen all gimmicks a single Z icon supports reselecting and rapid toggles without queuing a move")
{
    BeginGimmickMenu();
    u8 cursor = MOVE_GIMMICK_NONE;
    SetMenuMon(0, SPECIES_TAUROS, ITEM_NORMALIUM_Z);
    u32 choices = GetMoveGimmickOptions(0, 1);
    EXPECT_EQ(choices, MOVE_GIMMICK_Z);
    for (u32 i = 0; i < 8; ++i)
    {
        ExpectGimmickInput(&cursor, choices, START_BUTTON, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_Z, MOVE_GIMMICK_NONE);
        // A single icon wraps to itself, so no change or new sound is needed.
        ExpectGimmickInput(&cursor, choices, DPAD_RIGHT, GIMMICK_INPUT_NONE, MOVE_GIMMICK_Z, MOVE_GIMMICK_NONE);
        ExpectGimmickInput(&cursor, choices, DPAD_LEFT, GIMMICK_INPUT_NONE, MOVE_GIMMICK_Z, MOVE_GIMMICK_NONE);
        ExpectGimmickInput(&cursor, choices, A_BUTTON, GIMMICK_INPUT_APPLY, MOVE_GIMMICK_NONE, MOVE_GIMMICK_Z);
        ExpectGimmickInput(&cursor, choices, START_BUTTON, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_Z, MOVE_GIMMICK_Z);
        ExpectGimmickInput(&cursor, choices, A_BUTTON, GIMMICK_INPUT_APPLY, MOVE_GIMMICK_NONE, MOVE_GIMMICK_NONE);
        EXPECT_EQ(gBattleStruct->zmove.toBeUsed[0], MOVE_NONE);
        EXPECT(!gBattleStruct->zmove.used[0]);
        EXPECT_EQ(GetMoveGimmickOptions(0, 1), choices);
    }
    EndGimmickMenu();
}

TEST("Kleen all gimmicks unavailable moves leave normal controls alone and Ultra Burst needs confirmation")
{
    BeginGimmickMenu();
    u8 cursor = MOVE_GIMMICK_NONE;
    SetMenuMon(0, SPECIES_TAUROS, ITEM_NORMALIUM_Z);
    u32 choices = GetMoveGimmickOptions(0, 0);
    EXPECT_EQ(choices, MOVE_GIMMICK_NONE);
    ExpectGimmickInput(&cursor, choices, START_BUTTON, GIMMICK_INPUT_NONE, MOVE_GIMMICK_NONE, MOVE_GIMMICK_NONE);
    ExpectGimmickInput(&cursor, choices, A_BUTTON, GIMMICK_INPUT_NONE, MOVE_GIMMICK_NONE, MOVE_GIMMICK_NONE);
    ExpectGimmickInput(&cursor, choices, B_BUTTON, GIMMICK_INPUT_NONE, MOVE_GIMMICK_NONE, MOVE_GIMMICK_NONE);
    SetMenuMon(0, SPECIES_NECROZMA_DUSK_MANE, ITEM_ULTRANECROZIUM_Z);
    choices = GetMoveGimmickOptions(0, 0);
    EXPECT_EQ(choices, MOVE_GIMMICK_BURST);
    ExpectGimmickInput(&cursor, choices, START_BUTTON, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_BURST, MOVE_GIMMICK_NONE);
    ExpectGimmickInput(&cursor, choices, B_BUTTON, GIMMICK_INPUT_CANCEL, MOVE_GIMMICK_NONE, MOVE_GIMMICK_NONE);
    ExpectGimmickInput(&cursor, choices, START_BUTTON, GIMMICK_INPUT_FOCUS, MOVE_GIMMICK_BURST, MOVE_GIMMICK_NONE);
    ExpectGimmickInput(&cursor, choices, A_BUTTON, GIMMICK_INPUT_APPLY, MOVE_GIMMICK_NONE, MOVE_GIMMICK_BURST);
    ExpectGimmickInput(&cursor, choices, B_BUTTON, GIMMICK_INPUT_APPLY, MOVE_GIMMICK_NONE, MOVE_GIMMICK_NONE);
    EXPECT_EQ(gBattleStruct->burst.toBurst, 0);
    EXPECT(!HasTrainerUltraBursted(0));
    EndGimmickMenu();
}

TEST("Kleen all gimmicks partner reservations remove just one choice and cancellation restores it")
{
    BeginGimmickMenu();
    u32 choices = MOVE_GIMMICK_MEGA | MOVE_GIMMICK_MAX | MOVE_GIMMICK_TERA;
    gBattleStruct->mega.toEvolve = 1;
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), choices & ~MOVE_GIMMICK_MEGA);
    gBattleStruct->mega.toEvolve = 0;
    gBattleStruct->dynamax.toDynamax = 1;
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), choices & ~MOVE_GIMMICK_MAX);
    gBattleStruct->dynamax.toDynamax = 0;
    gBattleStruct->tera.toTera = 1;
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), choices & ~MOVE_GIMMICK_TERA);
    gBattleStruct->tera.toTera = 0;
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), choices);
    SetMenuMon(2, SPECIES_NECROZMA_DUSK_MANE, ITEM_ULTRANECROZIUM_Z);
    gBattleStruct->mega.toEvolve = 1;
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_BURST);
    gBattleStruct->burst.toBurst = 1;
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_NONE);
    gBattleStruct->burst.toBurst = 0;
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_BURST);
    EndGimmickMenu();
}

TEST("Kleen all gimmicks held items, highlighted move, PP and required key items still apply")
{
    BeginGimmickMenu();
    SetMenuMon(0, SPECIES_CHARIZARD, ITEM_CHARIZARDITE_X);
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), MOVE_GIMMICK_MEGA);
    EXPECT(RemoveBagItem(ITEM_MEGA_RING, 1));
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), MOVE_GIMMICK_NONE);
    SetMenuMon(0, SPECIES_TAUROS, ITEM_NORMALIUM_Z);
    SetMenuMon(2, SPECIES_TAUROS, ITEM_NORMALIUM_Z);
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), MOVE_GIMMICK_NONE);
    EXPECT_EQ(GetMoveGimmickOptions(0, 1), MOVE_GIMMICK_Z);
    QueueZMove(0, MOVE_TACKLE);
    EXPECT_EQ(GetMoveGimmickOptions(2, 1), MOVE_GIMMICK_NONE);
    ClearQueuedZMove(0);
    EXPECT_EQ(GetMoveGimmickOptions(2, 1), MOVE_GIMMICK_Z);
    gBattleMons[2].pp[1] = 0;
    GetUsableZMoves(2, gBattleMons[2].moves);
    EXPECT_EQ(GetMoveGimmickOptions(2, 1), MOVE_GIMMICK_NONE);
    EXPECT(RemoveBagItem(ITEM_Z_POWER_RING, 1));
    SetMenuMon(2, SPECIES_TAUROS, ITEM_NORMALIUM_Z);
    EXPECT_EQ(GetMoveGimmickOptions(2, 1), MOVE_GIMMICK_NONE);
    SetMenuMon(2, SPECIES_NECROZMA_DAWN_WINGS, ITEM_ULTRANECROZIUM_Z);
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_NONE);
    SetMenuMon(2, SPECIES_ZACIAN, ITEM_NONE);
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_TERA);
    SetMenuMon(2, SPECIES_CHARIZARD, ITEM_NONE);
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_TERA | MOVE_GIMMICK_MAX);
    FlagClear(FLAG_ROGUE_TERA_ORB_CHARGED);
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_MAX);
    FlagSet(FLAG_ROGUE_TERA_ORB_CHARGED);
    EXPECT(RemoveBagItem(ITEM_DYNAMAX_BAND, 1));
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_TERA);
    EXPECT(RemoveBagItem(ITEM_TERA_ORB, 1));
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_NONE);
    EndGimmickMenu();
}

TEST("Kleen all gimmicks only the owner's Tera spends the player's Orb in partner battles")
{
    BeginGimmickMenu();
    gBattleTypeFlags |= BATTLE_TYPE_INGAME_PARTNER;
    FlagClear(FLAG_ROGUE_TERA_ORB_CHARGED);
    EXPECT(!CanTerastallize(0));
    EXPECT(CanTerastallize(2));
    FlagSet(FLAG_ROGUE_TERA_ORB_CHARGED);
    PrepareBattlerForTera(2);
    EXPECT(FlagGet(FLAG_ROGUE_TERA_ORB_CHARGED));
    EXPECT(CanTerastallize(0));
    PrepareBattlerForTera(0);
    EXPECT(!FlagGet(FLAG_ROGUE_TERA_ORB_CHARGED));
    EndGimmickMenu();

    BeginGimmickMenu();
    EXPECT(CanTerastallize(2));
    PrepareBattlerForTera(2);
    EXPECT(!FlagGet(FLAG_ROGUE_TERA_ORB_CHARGED));
    EXPECT(!CanTerastallize(0));
    EndGimmickMenu();
}

// Kleen | Reproduce the wild doubles menu with all four key items,
// no trainer gimmick flags, a discharged Orb and Charcoal on Charizard.
TEST("Kleen all gimmicks Unlimited Tera Orb restores both icons without changing the saved charge")
{
    BeginGimmickMenu();
    SetGimmickScope(GIMMICK_SCOPE_ALL);
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    FlagClear(FLAG_ROGUE_DYNAMAX_BATTLE);
    FlagClear(FLAG_ROGUE_TERASTALLIZE_BATTLE);
    FlagClear(FLAG_ROGUE_TERA_ORB_CHARGED);
    SetMenuMon(0, SPECIES_CHARIZARD, ITEM_CHARCOAL);
    SetMenuMon(2, SPECIES_PALKIA, ITEM_NONE);
    EXPECT(!UnlimitedTeraOrb());
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), MOVE_GIMMICK_MAX);
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_MAX);
    SetBattleTweak(TWEAK_UNLIMITED_TERA_ORB, TRUE);
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), MOVE_GIMMICK_MAX | MOVE_GIMMICK_TERA);
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_MAX | MOVE_GIMMICK_TERA);
    gBattleStruct->dynamax.toDynamax = gBitTable[0];
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_TERA);
    gBattleStruct->dynamax.toDynamax = 0;
    gBattleStruct->tera.toTera = gBitTable[0];
    EXPECT_EQ(GetMoveGimmickOptions(2, 0), MOVE_GIMMICK_MAX);
    gBattleStruct->tera.toTera = 0;
    SetBattleTweak(TWEAK_UNLIMITED_TERA_ORB, FALSE);
    EXPECT(!FlagGet(FLAG_ROGUE_TERA_ORB_CHARGED));
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), MOVE_GIMMICK_MAX);
    EndGimmickMenu();
}

TEST("Kleen all gimmicks Unlimited Tera Orb respects ownership, held items and battle scope with mixing off")
{
    BeginGimmickMenu();
    SetMenuMon(0, SPECIES_CHARIZARD, ITEM_NONE);
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    FlagClear(FLAG_ROGUE_DYNAMAX_BATTLE);
    FlagClear(FLAG_ROGUE_TERA_ORB_CHARGED);
    SetBattleTweak(TWEAK_ALL_GIMMICKS, FALSE);
    SetBattleTweak(TWEAK_UNLIMITED_TERA_ORB, TRUE);
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), MOVE_GIMMICK_TERA);
    SetGimmickScope(GIMMICK_SCOPE_TRAINERS);
    EXPECT(!CanTerastallize(0));
    gBattleTypeFlags |= BATTLE_TYPE_TRAINER;
    EXPECT(RemoveBagItem(ITEM_DYNAMAX_BAND, 1));
    EXPECT(CanTerastallize(0));
    SetMenuMon(0, SPECIES_CHARIZARD, ITEM_CHARIZARDITE_X);
    EXPECT(!CanTerastallize(0));
    SetMenuMon(0, SPECIES_CHARIZARD, ITEM_NONE);
    EXPECT(RemoveBagItem(ITEM_TERA_ORB, 1));
    EXPECT(!CanTerastallize(0));
    SetBattleTweak(TWEAK_UNLIMITED_TERA_ORB, FALSE);
    EndGimmickMenu();
}

DOUBLE_BATTLE_TEST("Kleen all gimmicks Unlimited Tera Orb preserves either charge state but never grants two Teras")
{
    bool32 charged;
    PARAMETRIZE { charged = FALSE; }
    PARAMETRIZE { charged = TRUE; }
    GIVEN {
        EnableAllGimmicks();
        SetBattleTweak(TWEAK_UNLIMITED_TERA_ORB, TRUE);
        if (!charged)
            FlagClear(FLAG_ROGUE_TERA_ORB_CHARGED);
        PLAYER(SPECIES_CHARIZARD) { Item(ITEM_CHARCOAL); }
        PLAYER(SPECIES_PALKIA) { TeraType(TYPE_WATER); }
        OPPONENT(SPECIES_HAPPINY);
        OPPONENT(SPECIES_VOLTORB);
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_CELEBRATE);
            MOVE(playerRight, MOVE_CELEBRATE, tera: TRUE);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_TERA_ACTIVATE, playerRight);
    } THEN {
        EXPECT(IsTerastallized(2));
        EXPECT(!CanTerastallize(0));
        EXPECT(!CanTerastallize(2));
        EXPECT(CanDynamax(0));
        EXPECT_EQ(!!FlagGet(FLAG_ROGUE_TERA_ORB_CHARGED), charged);
        SetBattleTweak(TWEAK_UNLIMITED_TERA_ORB, FALSE);
        DisableAllGimmicks();
    }
}

static void ExpectSharedScope(bool32 enabled)
{
    SetMenuMon(0, SPECIES_RAYQUAZA, ITEM_NONE);
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), enabled ? MOVE_GIMMICK_MEGA | MOVE_GIMMICK_MAX | MOVE_GIMMICK_TERA : 0);
    SetMenuMon(0, SPECIES_NECROZMA_DUSK_MANE, ITEM_ULTRANECROZIUM_Z);
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), enabled ? MOVE_GIMMICK_BURST : 0);
    SetMenuMon(0, SPECIES_TAUROS, ITEM_NORMALIUM_Z);
    EXPECT_EQ(GetMoveGimmickOptions(0, 1), enabled ? MOVE_GIMMICK_Z : 0);
}

TEST("Kleen all gimmicks the shared scope applies to all five without widening the AI rules")
{
    BeginGimmickMenu();
    FlagClear(FLAG_ROGUE_DYNAMAX_BATTLE);
    SetGimmickScope(GIMMICK_SCOPE_KEY);
    gTrainerBattleOpponent_A = 0;
    ExpectSharedScope(FALSE);
    SetGimmickScope(GIMMICK_SCOPE_TRAINERS);
    ExpectSharedScope(TRUE);
    EXPECT(!CanDynamax(1));
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    ExpectSharedScope(FALSE);
    SetGimmickScope(GIMMICK_SCOPE_ALL);
    ExpectSharedScope(TRUE);
    EXPECT(!CanDynamax(1));
    gBattleTypeFlags = BATTLE_TYPE_SAFARI;
    ExpectSharedScope(FALSE);
    EndGimmickMenu();
}

TEST("Kleen all gimmicks Off keeps the original Max or Tera rule and single START toggle")
{
    BeginGimmickMenu();
    u8 cursor = MOVE_GIMMICK_NONE;
    SetBattleTweak(TWEAK_ALL_GIMMICKS, FALSE);
    FlagClear(FLAG_ROGUE_TERASTALLIZE_BATTLE);
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), MOVE_GIMMICK_MEGA);
    SetMenuMon(0, SPECIES_CHARIZARD, ITEM_NONE);
    u32 choices = GetMoveGimmickOptions(0, 0);
    EXPECT_EQ(choices, MOVE_GIMMICK_MAX);
    ExpectGimmickInput(&cursor, choices, START_BUTTON, GIMMICK_INPUT_APPLY, MOVE_GIMMICK_NONE, MOVE_GIMMICK_MAX);
    ExpectGimmickInput(&cursor, choices, B_BUTTON, GIMMICK_INPUT_NONE, MOVE_GIMMICK_NONE, MOVE_GIMMICK_MAX);
    ExpectGimmickInput(&cursor, choices, START_BUTTON, GIMMICK_INPUT_APPLY, MOVE_GIMMICK_NONE, MOVE_GIMMICK_NONE);
    FlagClear(FLAG_ROGUE_DYNAMAX_BATTLE);
    FlagSet(FLAG_ROGUE_TERASTALLIZE_BATTLE);
    EXPECT_EQ(GetMoveGimmickOptions(0, 0), MOVE_GIMMICK_TERA);
    SetMenuMon(0, SPECIES_TAUROS, ITEM_NORMALIUM_Z);
    choices = GetMoveGimmickOptions(0, 1);
    EXPECT_EQ(choices, MOVE_GIMMICK_Z);
    ExpectGimmickInput(&cursor, choices, START_BUTTON, GIMMICK_INPUT_APPLY, MOVE_GIMMICK_NONE, MOVE_GIMMICK_Z);
    ExpectGimmickInput(&cursor, choices, B_BUTTON, GIMMICK_INPUT_APPLY, MOVE_GIMMICK_NONE, MOVE_GIMMICK_NONE);
    ExpectGimmickInput(&cursor, choices, B_BUTTON, GIMMICK_INPUT_NONE, MOVE_GIMMICK_NONE, MOVE_GIMMICK_NONE);
    EndGimmickMenu();
}

TEST("Kleen all gimmicks icons stay aligned and separated beside either healthbox")
{
    for (u32 doubles = 0; doubles <= 1; ++doubles)
    {
        gBattleTypeFlags = doubles ? BATTLE_TYPE_DOUBLE : 0;
        for (u32 battler = 0; battler <= 2 * doubles; battler += 2)
        {
            gBattlerPositions[battler] = battler;
            gHealthboxSpriteIds[battler] = 0;
            struct Sprite *box = &gSprites[0];
            GetBattlerHealthboxCoords(battler, &box->x, &box->y);
            box->x2 = -1;
            box->y2 = 2;
            for (u32 i = 1; i <= 4; ++i)
            {
                gSprites[i] = (struct Sprite){.data = {battler}, .animNum = i == 2};
                SetBattleTriggerColumn(i, i);
            }
            SetBattleTriggerColumn(0xFF, 3);
            for (u32 frame = 0; frame < 15; ++frame)
            {
                for (u32 i = 1; i <= 4; ++i)
                    EXPECT(!UpdateBattleTriggerSlide(&gSprites[i], i == 3));
                EXPECT_EQ(gSprites[1].x - gSprites[2].x, 26);
                EXPECT_EQ(gSprites[2].x - gSprites[3].x, 26);
                EXPECT_EQ(gSprites[1].y2, gSprites[2].y2);
                EXPECT_EQ(gSprites[3].y2, gSprites[2].y2);
                EXPECT_EQ(gSprites[3].x - gSprites[4].x, 26);
                EXPECT_GT(gSprites[4].x, 16);
            }
            EXPECT_EQ(box->x - gSprites[1].x, 35);
        }
    }
}

static u32 CountGimmickMenuSprites(void)
{
    u32 count = 0;
    for (u32 i = 0; i < MAX_SPRITES; ++i)
        if (gSprites[i].inUse)
            count++;
    return count;
}

TEST("Kleen all gimmicks the pointer follows a sliding icon and repeated toggles restore the original colors")
{
    BeginGimmickMenu();
    ResetSpriteData();
    FreeAllSpritePalettes();
    gHealthboxSpriteIds[0] = CreateInvisibleSprite(SpriteCallbackDummy);
    struct Sprite *box = &gSprites[gHealthboxSpriteIds[0]];
    GetBattlerHealthboxCoords(0, &box->x, &box->y);
    gBattleStruct->zmove.triggerSpriteId = SPRITE_NONE;
    gBattleStruct->mega.triggerSpriteId = SPRITE_NONE;
    CreateZMoveTriggerSprite(0, TRUE);
    CreateMegaTriggerSprite(0, 0);
    u8 z = gBattleStruct->zmove.triggerSpriteId;
    u8 mega = gBattleStruct->mega.triggerSpriteId;
    EXPECT_LT(z, MAX_SPRITES);
    EXPECT_LT(mega, MAX_SPRITES);
    u32 zColor = OBJ_PLTT_ID(gSprites[z].oam.paletteNum) + 2;
    u32 megaColor = OBJ_PLTT_ID(gSprites[mega].oam.paletteNum) + 5;
    u16 original = gPlttBufferUnfaded[zColor];
    u16 inactive = gPlttBufferFaded[zColor];
    EXPECT_EQ(GET_R(inactive), GET_B(inactive));
    EXPECT_NE(original, inactive);
    EXPECT_EQ(CountGimmickMenuSprites(), 3);
    for (u32 i = 0; i < 20; ++i)
    {
        SetBattleTriggerState(z, FALSE, TRUE);
        EXPECT_EQ(CountGimmickMenuSprites(), 4);
        EXPECT_NE(gPlttBufferFaded[zColor], original);
        EXPECT_NE(gPlttBufferFaded[zColor], inactive);
        EXPECT_EQ(gPlttBufferFaded[megaColor], gPlttBufferUnfaded[megaColor]);
        box->y2 = i % 3;
        EXPECT(!UpdateBattleTriggerSlide(&gSprites[z], TRUE));
        u32 pointer = gSprites[z].data[4] - 1;
        EXPECT_LT(pointer, MAX_SPRITES);
        EXPECT_EQ(gSprites[pointer].x, gSprites[z].x + box->x2);
        EXPECT_EQ(gSprites[pointer].y, gSprites[z].y + box->y2 - 20);
        SetBattleTriggerState(z, TRUE, FALSE);
        EXPECT_EQ(CountGimmickMenuSprites(), 3);
        EXPECT_EQ(gPlttBufferFaded[zColor], original);
        SetBattleTriggerState(z, FALSE, FALSE);
        EXPECT_EQ(gPlttBufferFaded[zColor], inactive);
        SetBattleTriggerState(mega, FALSE, TRUE);
        EXPECT_EQ(gSprites[mega].animNum, 1);
        EXPECT_NE(gPlttBufferFaded[megaColor], gPlttBufferUnfaded[megaColor]);
        SetBattleTriggerState(mega, TRUE, FALSE);
        EXPECT_EQ(gSprites[mega].animNum, 1);
        EXPECT_EQ(gPlttBufferFaded[megaColor], gPlttBufferUnfaded[megaColor]);
        SetBattleTriggerState(mega, FALSE, FALSE);
        EXPECT_EQ(gSprites[mega].animNum, 0);
        EXPECT_EQ(CountGimmickMenuSprites(), 3);
    }
    DestroyZMoveTriggerSprite();
    DestroyMegaTriggerSprite();
    ResetSpriteData();
    FreeAllSpritePalettes();
    EndGimmickMenu();
}

// Kleen | The two G-Max sprites look alike, but slot two is different.
SINGLE_BATTLE_TEST("Kleen G-Max Toxtricity retains the correct form and ability")
{
    u16 species, target, ability;
    PARAMETRIZE { species = SPECIES_TOXTRICITY_AMPED; target = SPECIES_TOXTRICITY_AMPED_GIGANTAMAX; ability = ABILITY_PLUS; }
    PARAMETRIZE { species = SPECIES_TOXTRICITY_LOW_KEY; target = SPECIES_TOXTRICITY_LOW_KEY_GIGANTAMAX; ability = ABILITY_MINUS; }
    GIVEN {
        EnableAllGimmicks();
        PLAYER(species) { Ability(ability); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_THUNDER_SHOCK, dynamax: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_G_MAX_STUN_SHOCK, player);
    } THEN {
        EXPECT_EQ(player->species, target);
        EXPECT_EQ(player->ability, ability);
        DisableAllGimmicks();
    }
}
