#include "global.h"
#include "test/battle.h"
#include "battle_tweaks.h"
#include "event_data.h"
#include "item.h"

// Kleen | Reproduce an Agility against an opposing Opportunist holding
// Mirror Herb. The original user has both too, so any rebound is visible.
SINGLE_BATTLE_TEST("Kleen spread hazards Opportunist and Mirror Herb copy independently without echoing")
{
    bool32 innate = FALSE, repeat = FALSE;
    for (u32 a = 0; a < 2; a++)
        for (u32 b = 0; b < 2; b++)
            PARAMETRIZE { innate = a; repeat = b; }
    GIVEN {
        PLAYER(SPECIES_ESPATHRA) {
            Ability(innate ? ABILITY_FRISK : ABILITY_OPPORTUNIST);
            if (innate) Innate(ABILITY_OPPORTUNIST);
            Item(ITEM_MIRROR_HERB);
        }
        OPPONENT(SPECIES_ESPATHRA) { Ability(ABILITY_OPPORTUNIST); Item(ITEM_MIRROR_HERB); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_AGILITY); }
        if (repeat) TURN { MOVE(opponent, MOVE_DRAGON_DANCE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_AGILITY, opponent);
        ABILITY_POPUP(player, ABILITY_OPPORTUNIST);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, player);
        if (repeat) ABILITY_POPUP(player, ABILITY_OPPORTUNIST);
        NOT ABILITY_POPUP(opponent, ABILITY_OPPORTUNIST);
    } THEN {
        EXPECT_EQ(player->item, ITEM_NONE);
        EXPECT_EQ(opponent->item, ITEM_MIRROR_HERB);
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 4 + repeat);
        EXPECT_EQ(opponent->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 2 + repeat);
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE + repeat);
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE + repeat);
    }
}

SINGLE_BATTLE_TEST("Kleen spread hazards late Speed Boost gives two copies once, then only Opportunist")
{
    GIVEN {
        PLAYER(SPECIES_ESPATHRA) { Ability(ABILITY_OPPORTUNIST); Item(ITEM_MIRROR_HERB); }
        OPPONENT(SPECIES_TORCHIC) { Ability(ABILITY_SPEED_BOOST); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_CELEBRATE); }
        TURN { MOVE(opponent, MOVE_CELEBRATE); }
    } SCENE {
        ABILITY_POPUP(opponent, ABILITY_SPEED_BOOST);
        ABILITY_POPUP(player, ABILITY_OPPORTUNIST);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, player);
        ABILITY_POPUP(opponent, ABILITY_SPEED_BOOST);
        ABILITY_POPUP(player, ABILITY_OPPORTUNIST);
    } THEN {
        EXPECT_EQ(player->item, ITEM_NONE);
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 3);
        EXPECT_EQ(opponent->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 2);
    }
}

// Kleen | Test workers run many battles against the same temporary save.
// Leaving this Band and flag behind opens Fight in a later Encore test
// which recorded only a forced action. Reset after every parameter as
// well as after each test, regardless of which worker runs it.
static void SetUpSteelsurge(void)
{
    SetBattleTweak(TWEAK_ALL_GIMMICKS, TRUE);
    ClearBag();
    EXPECT(AddBagItem(ITEM_DYNAMAX_BAND, 1));
    FlagSet(FLAG_ROGUE_DYNAMAX_BATTLE);
}

static void TearDownSteelsurge(void)
{
    FlagClear(FLAG_ROGUE_DYNAMAX_BATTLE);
    ClearBag();
    SetBattleTweak(TWEAK_ALL_GIMMICKS, FALSE);
    EXPECT(!CheckBagHasItem(ITEM_DYNAMAX_BAND, 1));
    EXPECT(!FlagGet(FLAG_ROGUE_DYNAMAX_BATTLE));
}

// Kleen | Three layers of Spikes, two of Toxic Spikes, rocks, Web and
// G-Max Steelsurge. Each hazard must apply exactly once, only to the entrant.
DOUBLE_BATTLE_TEST("Kleen spread hazards Roar triggers Defiant and Competitive in either slot with one or two copies")
{
    bool32 right = FALSE, reverse = FALSE, both = FALSE;
    for (u32 a = 0; a < 2; a++)
        for (u32 b = 0; b < 2; b++)
            for (u32 c = 0; c < 2; c++)
                PARAMETRIZE { right = a; reverse = b; both = c; }
    GIVEN {
        SetUpSteelsurge();
        PLAYER(SPECIES_MANKEY) { Speed(40); Ability(ABILITY_BLAZE); Item(ITEM_MIRROR_HERB); }
        PLAYER(SPECIES_COPPERAJAH) {
            Speed(80); Attack(45); Ability(ABILITY_OPPORTUNIST);
            if (both) Item(ITEM_MIRROR_HERB);
        }
        OPPONENT(SPECIES_WYNAUT) { Speed(190); HP(480); MaxHP(480); Defense(150); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(130); HP(480); MaxHP(480); Defense(150); Ability(ABILITY_BLAZE); }
        OPPONENT(SPECIES_SHINX) {
            Speed(10); HP(480); MaxHP(480);
            Ability(reverse ? ABILITY_COMPETITIVE : ABILITY_DEFIANT);
            Innate(reverse ? ABILITY_DEFIANT : ABILITY_COMPETITIVE);
        }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SPIKES); MOVE(playerRight, MOVE_TOXIC_SPIKES); }
        TURN { MOVE(playerLeft, MOVE_SPIKES); MOVE(playerRight, MOVE_TOXIC_SPIKES); }
        TURN { MOVE(playerLeft, MOVE_SPIKES); MOVE(playerRight, MOVE_STEALTH_ROCK); }
        TURN { MOVE(playerLeft, MOVE_STICKY_WEB); MOVE(playerRight, MOVE_IRON_HEAD, target: opponentRight, dynamax: TRUE); }
        TURN { MOVE(playerLeft, MOVE_ROAR, target: right ? opponentRight : opponentLeft); }
    } SCENE {
        MESSAGE("Foe Shinx is hurt by spikes!");
        MESSAGE("Pointed stones dug into Foe Shinx!");
        MESSAGE("Foe Shinx was poisoned!");
        MESSAGE("Foe Shinx was caught in a Sticky Web!");
        ABILITY_POPUP((right ? opponentRight : opponentLeft), ABILITY_DEFIANT);
        ABILITY_POPUP((right ? opponentRight : opponentLeft), ABILITY_COMPETITIVE);
        MESSAGE("Sharp steel bit into Foe Shinx!");
        ABILITY_POPUP(playerRight, ABILITY_OPPORTUNIST);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, playerLeft);
        if (both) ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, playerRight);
        NOT MESSAGE("Foe Shinx is hurt by spikes!");
    } THEN {
        TearDownSteelsurge();
        const struct BattlePokemon *entrant = right ? opponentRight : opponentLeft;
        const struct BattlePokemon *partner = right ? opponentLeft : opponentRight;
        EXPECT_EQ(gSideTimers[B_SIDE_OPPONENT].spikesAmount, 3);
        EXPECT_EQ(gSideTimers[B_SIDE_OPPONENT].toxicSpikesAmount, 2);
        EXPECT_EQ(gSideTimers[B_SIDE_OPPONENT].stealthRockAmount, 1);
        EXPECT_EQ(gSideTimers[B_SIDE_OPPONENT].stickyWebAmount, 1);
        EXPECT_EQ(gSideTimers[B_SIDE_OPPONENT].steelsurgeAmount, 1);
        EXPECT_EQ(entrant->species, SPECIES_SHINX);
        EXPECT_EQ(entrant->hp, 240);
        EXPECT(entrant->status1 & STATUS1_TOXIC_POISON);
        EXPECT_EQ(entrant->statStages[STAT_SPEED], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(entrant->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(entrant->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(partner->hp, right ? 480 : 438);
        EXPECT_EQ(partner->status1, 0);
        EXPECT_EQ(partner->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerLeft->item, ITEM_NONE);
        EXPECT_EQ(playerRight->item, ITEM_NONE);
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + (both ? 4 : 2));
        EXPECT_EQ(playerRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + (both ? 4 : 2));
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
    }
}

// Kleen | An Eject script is still waiting when Web, Costar, Intimidate,
// three reactions and the held items run. The standing partner must never
// become the recipient of hazards when a copy message names it.
DOUBLE_BATTLE_TEST("Kleen spread hazards preserve the entrant with Costar and Mirror Herb on one or both allies")
{
    enum { PACK, BUTTON, SWITCH_IN };
    u32 method = PACK;
    bool32 both = FALSE, costarFirst = FALSE;
    for (u32 a = PACK; a <= SWITCH_IN; a++)
        for (u32 b = 0; b < 2; b++)
            for (u32 c = 0; c < 2; c++)
                PARAMETRIZE { method = a; both = b; costarFirst = c; }
    GIVEN {
        SetUpSteelsurge();
        PLAYER(SPECIES_MANKEY) {
            Speed(40); Attack(45); SpAttack(45);
            Ability(ABILITY_DEFIANT); Innate(ABILITY_COMPETITIVE);
        }
        PLAYER(SPECIES_COPPERAJAH) {
            Speed(80); Attack(45);
            Ability(ABILITY_OPPORTUNIST); Innate(ABILITY_DEFIANT); Item(ITEM_ADRENALINE_ORB);
        }
        OPPONENT(SPECIES_WYNAUT) {
            Speed(190); HP(480); MaxHP(480); Defense(150); SpDefense(150);
            if (method == PACK) Item(ITEM_EJECT_PACK);
            if (method == BUTTON) Item(ITEM_EJECT_BUTTON);
        }
        OPPONENT(SPECIES_WOBBUFFET) {
            Speed(130); HP(480); MaxHP(480); Defense(150); SpDefense(150);
            Ability(both ? ABILITY_COSTAR : ABILITY_RUN_AWAY);
            if (both) Item(ITEM_MIRROR_HERB);
        }
        OPPONENT(SPECIES_SHINX) {
            Speed(10); HP(480); MaxHP(480); Item(ITEM_MIRROR_HERB);
            Ability(costarFirst ? ABILITY_COSTAR : ABILITY_INTIMIDATE);
            Innate(costarFirst ? ABILITY_INTIMIDATE : ABILITY_COSTAR);
        }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SPIKES); MOVE(playerRight, MOVE_TOXIC_SPIKES); MOVE(opponentRight, MOVE_SWORDS_DANCE); }
        TURN { MOVE(playerLeft, MOVE_SPIKES); MOVE(playerRight, MOVE_TOXIC_SPIKES); }
        TURN { MOVE(playerLeft, MOVE_SPIKES); MOVE(playerRight, MOVE_STEALTH_ROCK); }
        TURN { MOVE(playerLeft, MOVE_STICKY_WEB); MOVE(playerRight, MOVE_IRON_HEAD, target: opponentRight, dynamax: TRUE); }
        if (method == SWITCH_IN) {
            TURN { SWITCH(opponentLeft, 2); }
        } else {
            TURN { MOVE(playerLeft, MOVE_SNARL); SEND_OUT(opponentLeft, 2); }
        }
    } SCENE {
        MESSAGE("Foe Shinx is hurt by spikes!");
        MESSAGE("Foe Shinx was caught in a Sticky Web!");
        MESSAGE("Sharp steel bit into Foe Shinx!");
        ABILITY_POPUP(opponentLeft, ABILITY_COSTAR);
        NOT HP_BAR(opponentRight);
    } THEN {
        TearDownSteelsurge();
        // The standing partner has +2 Attack from Swords Dance. Snarl
        // lowers its Sp. Atk before Costar. Each Herb adds +4/+2/+1.
        s32 spAtk = DEFAULT_STAT_STAGE - (method != SWITCH_IN);
        EXPECT_EQ(opponentLeft->species, SPECIES_SHINX);
        EXPECT_EQ(opponentLeft->hp, 240);
        EXPECT(opponentLeft->status1 & STATUS1_TOXIC_POISON);
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], MAX_STAT_STAGE);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPATK], spAtk + 2);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponentLeft->item, ITEM_NONE);
        EXPECT_EQ(opponentRight->hp, method == SWITCH_IN ? 396 : 378);
        EXPECT_EQ(opponentRight->status1, 0);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + (both ? 6 : 2));
        EXPECT_EQ(opponentRight->statStages[STAT_SPATK], spAtk + (both ? 2 : 0));
        EXPECT_EQ(opponentRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + both);
        EXPECT_EQ(opponentRight->item, ITEM_NONE);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 3);
        EXPECT_EQ(playerRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
    }
}

SINGLE_BATTLE_TEST("Kleen spread hazards Mirror Herb keeps only gains that still fit after Opportunist")
{
    bool32 mixed = FALSE;
    PARAMETRIZE { mixed = FALSE; }
    PARAMETRIZE { mixed = TRUE; }
    GIVEN {
        PLAYER(SPECIES_ESPATHRA) { Ability(ABILITY_OPPORTUNIST); Item(ITEM_MIRROR_HERB); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_AGILITY); }
        TURN { MOVE(player, MOVE_AGILITY); }
        TURN { MOVE(opponent, mixed ? MOVE_SHELL_SMASH : MOVE_AGILITY); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_OPPORTUNIST);
        if (mixed)
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, player);
        else
            NOT ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, player);
    } THEN {
        EXPECT_EQ(player->item, mixed ? ITEM_NONE : ITEM_MIRROR_HERB);
        EXPECT_EQ(player->statStages[STAT_SPEED], MAX_STAT_STAGE);
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE + (mixed ? 4 : 0));
        EXPECT_EQ(player->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + (mixed ? 4 : 0));
        EXPECT_EQ(player->statStages[STAT_DEF], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Kleen spread hazards Gastro Acid suppresses primary Opportunist while the innate and Herb still work")
{
    bool32 innate = FALSE;
    PARAMETRIZE { innate = FALSE; }
    PARAMETRIZE { innate = TRUE; }
    GIVEN {
        PLAYER(SPECIES_ESPATHRA) {
            Ability(innate ? ABILITY_FRISK : ABILITY_OPPORTUNIST);
            if (innate) Innate(ABILITY_OPPORTUNIST);
            Item(ITEM_MIRROR_HERB);
        }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_GASTRO_ACID); }
        TURN { MOVE(opponent, MOVE_AGILITY); }
    } SCENE {
        // Kleen | This fork keeps the innate active under Gastro Acid.
        if (innate)
            ABILITY_POPUP(player, ABILITY_OPPORTUNIST);
        else
            NOT ABILITY_POPUP(player, ABILITY_OPPORTUNIST);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, player);
    } THEN {
        EXPECT(gStatuses3[B_POSITION_PLAYER_LEFT] & STATUS3_GASTRO_ACID);
        EXPECT_EQ(player->item, ITEM_NONE);
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + (innate ? 4 : 2));
    }
}
