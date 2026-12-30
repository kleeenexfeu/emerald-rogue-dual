#include "global.h"
#include "test/battle.h"

// Kleen | Every active battler carries all three effects. Use a second
// pass with the primary and innate swapped in all four positions.
static void CopyLoadout(bool32 swap)
{
    Ability(swap ? ABILITY_COSTAR : ABILITY_OPPORTUNIST);
    Innate(swap ? ABILITY_OPPORTUNIST : ABILITY_COSTAR);
    Item(ITEM_MIRROR_HERB);
}

static void CheckCopyLoadout(const struct BattlePokemon *mon)
{
    EXPECT((mon->ability == ABILITY_COSTAR && mon->innate == ABILITY_OPPORTUNIST)
        || (mon->ability == ABILITY_OPPORTUNIST && mon->innate == ABILITY_COSTAR));
}

// Left and right on each side get the same two opposing moves, but only
// the faster opposing move is doubled. This checks all 24 action orders.
DOUBLE_BATTLE_TEST("Kleen four copiers resolve four different boosts in every Speed order")
{
    u32 a = 0, b = 0, c = 0, d = 0;
    bool32 swap = FALSE;
    for (u32 p = 1; p <= 4; p++)
        for (u32 q = 1; q <= 4; q++)
            for (u32 r = 1; r <= 4; r++)
                if (p != q && p != r && q != r)
                    for (u32 s = 0; s < 2; s++)
                        PARAMETRIZE { a = p; b = q; c = r; d = 10 - p - q - r; swap = s; }
    GIVEN {
        PLAYER(SPECIES_FLAMIGO) { Speed(a * 50); CopyLoadout(swap); }
        PLAYER(SPECIES_FALINKS) { Speed(c * 50); CopyLoadout(!swap); }
        OPPONENT(SPECIES_MANKEY) { Speed(b * 50); CopyLoadout(!swap); }
        OPPONENT(SPECIES_SHINX) { Speed(d * 50); CopyLoadout(swap); }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_SWORDS_DANCE);
            MOVE(opponentLeft, MOVE_CALM_MIND);
            MOVE(playerRight, MOVE_IRON_DEFENSE);
            MOVE(opponentRight, MOVE_NASTY_PLOT);
        }
    } THEN {
        for (u32 slot = 0; slot < MAX_BATTLERS_COUNT; slot++) {
            const struct BattlePokemon *mon = &gBattleMons[slot];
            CheckCopyLoadout(mon);
            EXPECT_EQ(mon->item, ITEM_NONE);
            EXPECT_EQ(mon->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
            if (slot == B_POSITION_PLAYER_LEFT || slot == B_POSITION_PLAYER_RIGHT) {
                EXPECT_EQ(mon->statStages[STAT_ATK], DEFAULT_STAT_STAGE + (mon == playerLeft ? 2 : 0));
                EXPECT_EQ(mon->statStages[STAT_DEF], DEFAULT_STAT_STAGE + (mon == playerRight ? 2 : 0));
                EXPECT_EQ(mon->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + (b > d ? 4 : 5));
                EXPECT_EQ(mon->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE + (b > d ? 2 : 1));
            } else {
                EXPECT_EQ(mon->statStages[STAT_ATK], DEFAULT_STAT_STAGE + (a > c ? 4 : 2));
                EXPECT_EQ(mon->statStages[STAT_DEF], DEFAULT_STAT_STAGE + (a > c ? 2 : 4));
                EXPECT_EQ(mon->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + (mon == opponentLeft ? 1 : 2));
                EXPECT_EQ(mon->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE + (mon == opponentLeft ? 1 : 0));
            }
        }
    }
}

// Order of rows is player left, foe left, player right, foe right.
// Each row holds signed Attack, Defense, Speed, Sp. Atk and Sp. Def.
// The expected rows are fixed so an engine regression cannot change them.
struct CopyScenario
{
    s8 start[4][5];
    s8 finish[4][5];
    u8 keptHerbs;
};

static const struct CopyScenario sCopyScenarios[] =
{
    {   // All at -6
        .start  = { {-6, -6, -6, -6, -6}, {-6, -6, -6, -6, -6}, {-6, -6, -6, -6, -6}, {-6, -6, -6, -6, -6} },
        .finish = { {-1, -6, -2, -4, -6}, { 0, -5, -4, -5, -5}, { 0, -5, -1, -3, -5}, { 1, -6, -3, -3, -6} },
        .keptHerbs = 0x0,
    },
    {   // All at neutral
        .start  = { { 0,  0,  0,  0,  0}, { 0,  0,  0,  0,  0}, { 0,  0,  0,  0,  0}, { 0,  0,  0,  0,  0} },
        .finish = { { 4,  0,  4,  2,  0}, { 6,  1,  2,  1,  1}, { 5,  1,  5,  3,  1}, { 6,  0,  3,  3,  0} },
        .keptHerbs = 0x0,
    },
    {   // All at +2
        .start  = { { 2,  2,  2,  2,  2}, { 2,  2,  2,  2,  2}, { 2,  2,  2,  2,  2}, { 2,  2,  2,  2,  2} },
        .finish = { { 3,  2,  6,  4,  2}, { 6,  3,  4,  3,  3}, { 4,  3,  6,  5,  3}, { 6,  2,  5,  5,  2} },
        .keptHerbs = 0x0,
    },
    {   // All at +5
        .start  = { { 5,  5,  5,  5,  5}, { 5,  5,  5,  5,  5}, { 5,  5,  5,  5,  5}, { 5,  5,  5,  5,  5} },
        .finish = { { 6,  5,  6,  5,  5}, { 6,  6,  6,  6,  6}, { 6,  6,  6,  6,  6}, { 6,  5,  6,  6,  5} },
        .keptHerbs = 0xF,
    },
    {   // All at +6
        .start  = { { 6,  6,  6,  6,  6}, { 6,  6,  6,  6,  6}, { 6,  6,  6,  6,  6}, { 6,  6,  6,  6,  6} },
        .finish = { { 6,  6,  6,  6,  6}, { 6,  6,  6,  6,  6}, { 6,  6,  6,  6,  6}, { 6,  5,  6,  6,  5} },
        .keptHerbs = 0xF,
    },
    {   // Mixed starting stages 1
        .start  = { {-6, -6, -6, -6, -6}, { 0,  0,  0,  0,  0}, { 2,  2,  2,  2,  2}, { 5,  5,  5,  5,  5} },
        .finish = { {-3, -6, -4, -6, -6}, { 6,  1,  2,  1,  1}, { 6,  3,  5,  3,  3}, { 6,  5,  6,  6,  5} },
        .keptHerbs = 0x8,
    },
    {   // Mixed starting stages 2
        .start  = { { 5,  5,  5,  5,  5}, {-6, -6, -6, -6, -6}, { 0,  0,  0,  0,  0}, { 2,  2,  2,  2,  2} },
        .finish = { { 6,  5,  6,  6,  5}, { 0, -5, -4, -5, -5}, { 4,  1,  5,  3,  1}, { 6,  2,  5,  5,  2} },
        .keptHerbs = 0x1,
    },
    {   // Mixed starting stages 3
        .start  = { { 2,  2,  2,  2,  2}, { 5,  5,  5,  5,  5}, {-6, -6, -6, -6, -6}, { 0,  0,  0,  0,  0} },
        .finish = { { 4,  2,  6,  4,  2}, { 6,  6,  6,  6,  6}, {-3, -5, -1, -3, -5}, { 6,  0,  3,  3,  0} },
        .keptHerbs = 0x2,
    },
    {   // Mixed starting stages 4
        .start  = { { 0,  0,  0,  0,  0}, { 2,  2,  2,  2,  2}, { 5,  5,  5,  5,  5}, {-6, -6, -6, -6, -6} },
        .finish = { { 3,  0,  4,  2,  0}, { 6,  3,  3,  3,  3}, { 6,  6,  6,  6,  6}, { 0, -6, -4, -3, -6} },
        .keptHerbs = 0x4,
    },
    {   // Mixed starting stages 5
        .start  = { { 6,  6,  6,  6,  6}, { 0,  0,  0,  0,  0}, {-6, -6, -6, -6, -6}, { 6,  6,  6,  6,  6} },
        .finish = { { 6,  6,  6,  6,  6}, { 4,  1,  2,  1,  1}, {-2, -5, -3, -5, -5}, { 6,  5,  6,  6,  5} },
        .keptHerbs = 0x9,
    },
    {   // Mixed starting stages 6
        .start  = { {-6, -6, -6, -6, -6}, { 6,  6,  6,  6,  6}, { 6,  6,  6,  6,  6}, { 0,  0,  0,  0,  0} },
        .finish = { {-1, -6, -2, -2, -6}, { 6,  6,  6,  6,  6}, { 6,  6,  6,  6,  6}, { 4, -1,  2,  2, -1} },
        .keptHerbs = 0x6,
    },
    {   // Only one Howl recipient has room
        .start  = { { 6,  0, -6,  3,  6}, { 1, -1,  0,  6,  3}, { 2, -6,  5, -6,  5}, { 6, -6, -2,  5, -3} },
        .finish = { { 6,  0, -2,  3,  6}, { 5,  0,  1,  6,  4}, { 6, -5,  6, -5,  6}, { 6, -5,  0,  6, -2} },
        .keptHerbs = 0x0,
    },
    {   // Attack is capped on both Howl recipients
        .start  = { { 6, -6,  0,  4,  0}, { 2,  5, -6,  5,  0}, { 6,  5,  1,  6, -6}, {-6,  0,  5,  5,  3} },
        .finish = { { 6, -6,  2,  5,  0}, { 3,  6, -3,  5,  2}, { 6,  6,  4,  6, -5}, {-4,  1,  6,  6,  4} },
        .keptHerbs = 0x0,
    },
    {   // Only Speed fits on one opposing holder
        .start  = { { 5,  5, -1,  4,  2}, { 6,  6,  0,  6,  6}, {-3,  0, -6,  3,  4}, {-6,  0,  2,  5,  5} },
        .finish = { { 6,  5,  3,  4,  2}, { 6,  6,  3,  6,  6}, { 1,  1, -1,  4,  5}, { 1,  0,  5,  6,  5} },
        .keptHerbs = 0x0,
    },
};

// Kleen | The first five positions use a single turn with a known order.
// Mixed Speed stages use four turns to enforce the same order. Howl can
// give two original gains. Shell Smash can only pass on positive gains.
DOUBLE_BATTLE_TEST("Kleen four copiers use Howl Dragon Dance No Retreat and Shell Smash from mixed stages")
{
    u32 scenario = 0;
    bool32 swap = FALSE;
    for (u32 k = 0; k < ARRAY_COUNT(sCopyScenarios); k++)
        for (u32 s = 0; s < 2; s++)
            PARAMETRIZE { scenario = k; swap = s; }
    GIVEN {
        PLAYER(SPECIES_FLAMIGO) { Speed(700); CopyLoadout(swap); }
        PLAYER(SPECIES_FALINKS) { Speed(60); CopyLoadout(!swap); }
        OPPONENT(SPECIES_MANKEY) { Speed(210); CopyLoadout(!swap); }
        OPPONENT(SPECIES_CLOYSTER) { Speed(10); CopyLoadout(swap); }
        for (u32 b = 0; b < MAX_BATTLERS_COUNT; b++)
            for (u32 stat = STAT_ATK; stat <= STAT_SPDEF; stat++)
                gBattleTestRunnerState->data.startingStages[b][stat] = sCopyScenarios[scenario].start[b][stat - STAT_ATK];
    } WHEN {
        if (scenario < 5) {
            TURN {
                MOVE(playerLeft, MOVE_HOWL);
                MOVE(opponentLeft, MOVE_DRAGON_DANCE);
                MOVE(playerRight, MOVE_NO_RETREAT);
                MOVE(opponentRight, MOVE_SHELL_SMASH);
            }
        } else {
            TURN { MOVE(playerLeft, MOVE_HOWL); }
            TURN { MOVE(opponentLeft, MOVE_DRAGON_DANCE); }
            TURN { MOVE(playerRight, MOVE_NO_RETREAT); }
            TURN { MOVE(opponentRight, MOVE_SHELL_SMASH); }
        }
    } THEN {
        const struct CopyScenario *expected = &sCopyScenarios[scenario];
        for (u32 b = 0; b < MAX_BATTLERS_COUNT; b++) {
            const struct BattlePokemon *mon = &gBattleMons[b];
            CheckCopyLoadout(mon);
            EXPECT_EQ(mon->item, (expected->keptHerbs & (1 << b)) ? ITEM_MIRROR_HERB : ITEM_NONE);
            EXPECT_EQ(mon->statStages[STAT_ACC], DEFAULT_STAT_STAGE);
            EXPECT_EQ(mon->statStages[STAT_EVASION], DEFAULT_STAT_STAGE);
            for (u32 stat = STAT_ATK; stat <= STAT_SPDEF; stat++)
                EXPECT_EQ(mon->statStages[stat], DEFAULT_STAT_STAGE + expected->finish[b][stat - STAT_ATK]);
        }
    }
}

// Kleen | Each battler gains one stage on charge, copies both opposing
// charges with Opportunist, and copies the first one again with its Herb.
DOUBLE_BATTLE_TEST("Kleen four copiers Meteor Beam charges, copies, and strikes once with four Costar and Opportunist holders")
{
    bool32 focus = FALSE;
    PARAMETRIZE { focus = FALSE; }
    PARAMETRIZE { focus = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { CopyLoadout(FALSE); SpAttack(50); SpDefense(300); }
        PLAYER(SPECIES_WOBBUFFET) { CopyLoadout(TRUE); SpAttack(50); SpDefense(300); }
        OPPONENT(SPECIES_WOBBUFFET) { CopyLoadout(FALSE); SpAttack(50); SpDefense(300); }
        OPPONENT(SPECIES_WOBBUFFET) { CopyLoadout(TRUE); SpAttack(50); SpDefense(300); }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_METEOR_BEAM, target: focus ? opponentLeft : opponentRight);
            MOVE(opponentLeft, MOVE_METEOR_BEAM, target: playerLeft);
            MOVE(playerRight, MOVE_METEOR_BEAM, target: opponentLeft);
            MOVE(opponentRight, MOVE_METEOR_BEAM, target: focus ? playerLeft : playerRight);
        }
        // With all four locked into the move, turn two runs automatically.
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_METEOR_BEAM, playerLeft);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponentLeft);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponentRight);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_METEOR_BEAM, opponentLeft);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, playerLeft);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, playerRight);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_METEOR_BEAM, playerRight);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_METEOR_BEAM, opponentRight);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_METEOR_BEAM, playerLeft);
        HP_BAR(focus ? opponentLeft : opponentRight);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_METEOR_BEAM, opponentLeft);
        HP_BAR(playerLeft);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_METEOR_BEAM, playerRight);
        HP_BAR(opponentLeft);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_METEOR_BEAM, opponentRight);
        HP_BAR(focus ? playerLeft : playerRight);
    } THEN {
        for (u32 i = 0; i < MAX_BATTLERS_COUNT; i++) {
            const struct BattlePokemon *mon = &gBattleMons[i];
            CheckCopyLoadout(mon);
            EXPECT_EQ(mon->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 4);
            EXPECT_EQ(mon->item, ITEM_NONE);
            EXPECT(mon->hp > 0);
            EXPECT_EQ(mon->hp < mon->maxHP, !focus || i < 2);
        }
    }
}

// Kleen | Let all four actually trigger Costar by returning one pair at
// a time. Neither copying an ally nor switching back restores a used Herb.
DOUBLE_BATTLE_TEST("Kleen four copiers each return to copy an ally after their Herbs are gone")
{
    bool32 swap = FALSE;
    PARAMETRIZE { swap = FALSE; }
    PARAMETRIZE { swap = TRUE; }
    GIVEN {
        PLAYER(SPECIES_FLAMIGO) { Speed(400); CopyLoadout(swap); }
        PLAYER(SPECIES_FALINKS) { Speed(200); CopyLoadout(!swap); }
        PLAYER(SPECIES_MAGIKARP) { Speed(80); }
        OPPONENT(SPECIES_MANKEY) { Speed(300); CopyLoadout(!swap); }
        OPPONENT(SPECIES_SHINX) { Speed(100); CopyLoadout(swap); }
        OPPONENT(SPECIES_FEEBAS) { Speed(40); }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_SWORDS_DANCE);
            MOVE(opponentLeft, MOVE_CALM_MIND);
            MOVE(playerRight, MOVE_IRON_DEFENSE);
            MOVE(opponentRight, MOVE_NASTY_PLOT);
        }
        TURN { SWITCH(playerLeft, 2); SWITCH(opponentLeft, 2); }
        TURN { SWITCH(playerLeft, 0); SWITCH(opponentLeft, 0); }
        TURN { MOVE(playerLeft, MOVE_DRAGON_DANCE); MOVE(opponentLeft, MOVE_AGILITY); }
        TURN { SWITCH(playerRight, 2); SWITCH(opponentRight, 2); }
        TURN { SWITCH(playerRight, 1); SWITCH(opponentRight, 1); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_NASTY_PLOT, opponentRight);
        ABILITY_POPUP(playerLeft, ABILITY_COSTAR);
        ABILITY_POPUP(opponentLeft, ABILITY_COSTAR);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_DRAGON_DANCE, playerLeft);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_AGILITY, opponentLeft);
        ABILITY_POPUP(playerRight, ABILITY_COSTAR);
        ABILITY_POPUP(opponentRight, ABILITY_COSTAR);
    } THEN {
        for (u32 b = 0; b < MAX_BATTLERS_COUNT; b++) {
            const struct BattlePokemon *mon = &gBattleMons[b];
            bool32 foe = mon == opponentLeft || mon == opponentRight;
            CheckCopyLoadout(mon);
            EXPECT_EQ(mon->item, ITEM_NONE);
            EXPECT_EQ(mon->statStages[STAT_ATK], DEFAULT_STAT_STAGE + (foe ? 5 : 1));
            EXPECT_EQ(mon->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 2);
            EXPECT_EQ(mon->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 3);
            EXPECT_EQ(mon->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + (foe ? 2 : 4));
            EXPECT_EQ(mon->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE + (foe ? 0 : 2));
        }
    }
}

// Kleen | Split each team's copies between two battlers. The first
// move must leave the allied Herb available for a real opposing boost
// later in the same turn, even after both opponents have copied Attack.
DOUBLE_BATTLE_TEST("Kleen four copiers Opportunist and Mirror Herb ignore each other's gains across both teams")
{
    bool32 innate = FALSE, followUp = FALSE;
    for (u32 a = 0; a < 2; a++)
        for (u32 b = 0; b < 2; b++)
            PARAMETRIZE { innate = a; followUp = b; }
    GIVEN {
        PLAYER(SPECIES_ESPATHRA) {
            Speed(200);
            Ability(innate ? ABILITY_FRISK : ABILITY_OPPORTUNIST);
            if (innate) Innate(ABILITY_OPPORTUNIST);
        }
        PLAYER(SPECIES_WOBBUFFET) { Speed(180); Item(ITEM_MIRROR_HERB); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(120); Item(ITEM_MIRROR_HERB); }
        OPPONENT(SPECIES_ESPATHRA) {
            Speed(100);
            Ability(innate ? ABILITY_OPPORTUNIST : ABILITY_FRISK);
            if (!innate) Innate(ABILITY_OPPORTUNIST);
        }
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_SWORDS_DANCE);
            if (followUp) MOVE(opponentLeft, MOVE_CALM_MIND);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SWORDS_DANCE, playerLeft);
        ABILITY_POPUP(opponentRight, ABILITY_OPPORTUNIST);
        NONE_OF {
            ABILITY_POPUP(playerLeft, ABILITY_OPPORTUNIST);
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, playerRight);
        }
        if (followUp) {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_CALM_MIND, opponentLeft);
            ABILITY_POPUP(playerLeft, ABILITY_OPPORTUNIST);
            NOT ABILITY_POPUP(opponentRight, ABILITY_OPPORTUNIST);
        }
    } THEN {
        EXPECT_EQ(playerLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT_EQ(opponentLeft->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(opponentRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(opponentLeft->item, ITEM_NONE);
        EXPECT_EQ(playerRight->item, followUp ? ITEM_NONE : ITEM_MIRROR_HERB);
        for (u32 stat = STAT_SPATK; stat <= STAT_SPDEF; stat++) {
            EXPECT_EQ(playerLeft->statStages[stat], DEFAULT_STAT_STAGE + followUp);
            EXPECT_EQ(playerRight->statStages[stat], DEFAULT_STAT_STAGE + followUp);
            EXPECT_EQ(opponentLeft->statStages[stat], DEFAULT_STAT_STAGE + followUp);
            EXPECT_EQ(opponentRight->statStages[stat], DEFAULT_STAT_STAGE);
        }
    }
}
