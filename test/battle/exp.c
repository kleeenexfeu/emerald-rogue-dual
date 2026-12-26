#include "global.h"
#include "test/battle.h"
#include "event_data.h"
#include "rogue_settings.h"
#include "rogue_trainers.h"

#if B_EXP_CATCH >= GEN_6  /* BATTLE_TEST_COVERAGE */

WILD_BATTLE_TEST("Pokemon gain exp after catching a Pokemon")
{
    u8 level = 0;

    PARAMETRIZE { level = 50; }
    PARAMETRIZE { level = MAX_LEVEL; }

    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Level(level); }
        OPPONENT(SPECIES_CATERPIE) { HP(1); }
    } WHEN {
        TURN { USE_ITEM(player, ITEM_ULTRA_BALL); }
    } SCENE {
        MESSAGE("You used Ultra Ball!");
        ANIMATION(ANIM_TYPE_SPECIAL, B_ANIM_BALL_THROW, player);
        if (level != MAX_LEVEL) {
            EXPERIENCE_BAR(player);
        }
    }
}

#endif // B_EXP_CATCH

// Rogue awards catch-up levels according to the run cap. Outside a run
// the experience bar must stay empty, even against a high-level opponent.
WILD_BATTLE_TEST("Outside a run neither high levels nor Lucky Egg award experience")
{
    u32 level;
    PARAMETRIZE { level = 5; }
    PARAMETRIZE { level = 100; }
    GIVEN {
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
        PLAYER(SPECIES_WOBBUFFET) { Level(20); Item(ITEM_LUCKY_EGG); Speed(200); }
        OPPONENT(SPECIES_CATERPIE) { Level(level); HP(1); Speed(15); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
    } SCENE {
        MESSAGE("Wild Caterpie fainted!");
    } THEN {
        EXPECT_EQ((u32)gPlayerParty[0].box.experience, (u32)PLAYER_PARTY[0].box.experience);
        EXPECT_EQ(gPlayerParty[0].level, 20);
    }
}

WILD_BATTLE_TEST("Run catch-up awards multiple levels up to the moving cap, even with Lucky Egg and Embargo")
{
    u32 item, move;
    PARAMETRIZE { item = ITEM_NONE; move = MOVE_SPLASH; }
    PARAMETRIZE { item = ITEM_LUCKY_EGG; move = MOVE_SPLASH; }
    PARAMETRIZE { item = ITEM_LUCKY_EGG; move = MOVE_EMBARGO; }
    GIVEN {
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        EXPECT(FlagGet(FLAG_ROGUE_RUN_ACTIVE));
        PLAYER(SPECIES_WOBBUFFET) { Level(2); Item(item); Speed(5); }
        OPPONENT(SPECIES_CATERPIE) { Level(5); HP(1); Speed(80); }
    } WHEN {
        TURN { MOVE(opponent, move); MOVE(player, MOVE_TACKLE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, opponent);
        MESSAGE("Wild Caterpie fainted!");
    } THEN {
        u32 target = Rogue_CalculatePlayerMonLvl();
        EXPECT(FlagGet(FLAG_ROGUE_RUN_ACTIVE));
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
        EXPECT_GT(target, 3);
        EXPECT_EQ((u32)gPlayerParty[0].box.experience, Rogue_ModifyExperienceTables(GROWTH_MEDIUM_FAST, target));
        EXPECT_EQ(gPlayerParty[0].level, target);
    }
}

WILD_BATTLE_TEST("Run Exp Share and Exp All independently include an eligible benched Pokemon")
{
    u32 item;
    bool32 all;
    PARAMETRIZE { item = ITEM_NONE; all = FALSE; }
    PARAMETRIZE { item = ITEM_EXP_SHARE; all = FALSE; }
    PARAMETRIZE { item = ITEM_NONE; all = TRUE; }
    GIVEN {
        Rogue_SetConfigToggle(CONFIG_TOGGLE_EXP_ALL, all);
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        EXPECT(FlagGet(FLAG_ROGUE_RUN_ACTIVE));
        PLAYER(SPECIES_WOBBUFFET) { Level(20); }
        PLAYER(SPECIES_WYNAUT) { Level(5); Item(item); }
        OPPONENT(SPECIES_CATERPIE) { Level(5); HP(1); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
    } THEN {
        u32 target = Rogue_CalculatePlayerMonLvl();
        EXPECT(FlagGet(FLAG_ROGUE_RUN_ACTIVE));
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
        Rogue_SetConfigToggle(CONFIG_TOGGLE_EXP_ALL, FALSE);
        EXPECT_GT(target, 5);
        EXPECT_EQ(gPlayerParty[0].level, 20);
        EXPECT_EQ(gPlayerParty[1].level, (all || item == ITEM_EXP_SHARE) ? target : 5);
    }
}

WILD_BATTLE_TEST("The boss cap awards 34 percent of a level only with Overlevel enabled")
{
    bool32 over;
    PARAMETRIZE { over = FALSE; }
    PARAMETRIZE { over = TRUE; }
    GIVEN {
        Rogue_SetConfigToggle(CONFIG_TOGGLE_OVER_LVL, over);
        FlagSet(FLAG_ROGUE_RUN_ACTIVE);
        PLAYER(SPECIES_WOBBUFFET) { Level(Rogue_CalculateBossMonLvl()); }
        OPPONENT(SPECIES_CATERPIE) { HP(1); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
    } THEN {
        u32 level = Rogue_CalculateBossMonLvl();
        u32 start = Rogue_ModifyExperienceTables(GROWTH_MEDIUM_FAST, level);
        u32 step = Rogue_ModifyExperienceTables(GROWTH_MEDIUM_FAST, level + 1) - start;
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
        Rogue_SetConfigToggle(CONFIG_TOGGLE_OVER_LVL, FALSE);
        EXPECT_EQ((u32)gPlayerParty[0].box.experience, start + (over ? step * 34 / 100 : 0));
    }
}
