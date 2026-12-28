#include "global.h"
#include "pokemon.h"
#include "rogue_baked.h"
#include "test/test.h"

// Kleen | Use real levels and stored stats, including the IV and EV rounding. [HP_IV]
static struct Pokemon MakeHPMon(u16 species, u8 level, u8 iv, u8 ev, u8 bonus)
{
    struct Pokemon mon = {0};
    mon.box.species = species;
    mon.box.experience = Rogue_ModifyExperienceTables(gSpeciesInfo[species].growthRate, level);
    mon.box.hpIV = iv;
    mon.box.hpEV = ev;
    mon.box.customHp = bonus;
    CalculateMonStats(&mon);
    return mon;
}

TEST("Kleen HP counts each IV once for a level 100 rival Lapras")  /* HP_IV */
{
    for (u32 iv = 0; iv <= 31; ++iv)
    {
        struct Pokemon mon = MakeHPMon(SPECIES_LAPRAS, 100, iv, 0, 0);
        EXPECT_EQ(mon.maxHP, 370 + iv);
        EXPECT_EQ(mon.hp, mon.maxHP);
    }
}

TEST("Kleen HP preserves custom base points, level rounding and real EVs")  /* HP_IV */
{
    struct Pokemon mon = MakeHPMon(SPECIES_CHARIZARD, 97, 31, 0, 2);
    struct Pokemon fromBox;
    EXPECT_EQ(mon.maxHP, 327);
    BoxMonToMon(&mon.box, &fromBox);
    EXPECT_EQ(fromBox.hp, 327);
    EXPECT_EQ(fromBox.maxHP, 327);
    mon = MakeHPMon(SPECIES_LAPRAS, 100, 31, 126, 0);
    EXPECT_EQ(mon.maxHP, 432);
    mon = MakeHPMon(SPECIES_LAPRAS, 50, 29, 7, 3);
    EXPECT_EQ(mon.maxHP, 235);
}

TEST("Kleen HP keeps Shedinja at one and leaves fainted Pokemon fainted")  /* HP_IV */
{
    struct Pokemon mon = MakeHPMon(SPECIES_SHEDINJA, 100, 31, 252, 3);
    EXPECT_EQ(mon.maxHP, 1);
    EXPECT_EQ(mon.hp, 1);
    mon.hp = 0;
    CalculateMonStats(&mon);
    EXPECT_EQ(mon.hp, 0);
    mon = MakeHPMon(SPECIES_LAPRAS, 100, 31, 0, 0);
    mon.hp = 0;
    CalculateMonStats(&mon);
    EXPECT_EQ(mon.hp, 0);
}
