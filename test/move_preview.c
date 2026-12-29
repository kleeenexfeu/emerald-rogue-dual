#include "global.h"
#include "battle.h"
#include "test/test.h"
#include "battle_tweaks.h"
#include "innate_options.h"
#include "pokemon_summary_screen.h"
#include "constants/abilities.h"
#include "constants/moves.h"

static void CheckPreview(struct Pokemon *mon, u32 move, u32 type, u32 power)  /* MOVE_POWER_PREVIEW */
{
    EXPECT_EQ(GetMonMoveType(mon, move), type);
    EXPECT_EQ(GetMonMovePower(mon, move, GetDisplayedMovePower(move)), power);
}

TEST("Summary shows the first applicable type conversion and stacks independent power modifiers")  /* MOVE_POWER_PREVIEW */
{
    struct Pokemon mon = {0};
    mon.box.species = SPECIES_SALAMENCE;
    mon.box.traits.ability = ABILITY_AERILATE;
    CheckPreview(&mon, MOVE_HYPER_VOICE, TYPE_FLYING, 108);
    CheckPreview(&mon, MOVE_DRAGON_CLAW, TYPE_DRAGON, 80);
    CheckPreview(&mon, MOVE_GROWL, TYPE_FLYING, 0);
    mon.box.innateActive = TRUE;  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
    mon.box.traits.customInnate = TRUE;  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
    mon.box.traits.innate = ABILITY_PIXILATE;
    CheckPreview(&mon, MOVE_HYPER_VOICE, TYPE_FLYING, 108);
    mon.box.traits.ability = ABILITY_PUNK_ROCK;
    CheckPreview(&mon, MOVE_HYPER_VOICE, TYPE_FAIRY, 140);
    mon.box.traits.ability = ABILITY_LIQUID_VOICE;
    CheckPreview(&mon, MOVE_HYPER_VOICE, TYPE_WATER, 90);
    mon.box.traits.ability = ABILITY_GALVANIZE;
    CheckPreview(&mon, MOVE_TACKLE, TYPE_ELECTRIC, 48);
    mon.box.traits.ability = ABILITY_REFRIGERATE;
    CheckPreview(&mon, MOVE_TACKLE, TYPE_ICE, 48);
    mon.box.traits.ability = ABILITY_NORMALIZE;
    CheckPreview(&mon, MOVE_THUNDERBOLT, TYPE_NORMAL, 108);
    CheckPreview(&mon, MOVE_HIDDEN_POWER, TYPE_FIGHTING, 60);
}

TEST("Summary respects locked innates and variable power without changing the saved unlock")  /* MOVE_POWER_PREVIEW */
{
    struct Pokemon mon = {0};
    bool32 previous = gSaveBlockPlayerPtr->optionsAllInnates;  /* GLOBAL_INNATES DUAL_ABILITY_LOGIC */
    mon.box.species = SPECIES_SALAMENCE;
    mon.box.traits.ability = ABILITY_TECHNICIAN;
    mon.box.traits.customInnate = TRUE;  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
    mon.box.traits.innate = ABILITY_AERILATE;
    SetAllInnatesEnabled(FALSE);
    CheckPreview(&mon, MOVE_TACKLE, TYPE_NORMAL, 60);
    SetAllInnatesEnabled(TRUE);
    // Kleen | A saved debug override must not turn a locked innate on
    // in the release build or overwrite the Pokémon's individual lock.
    EXPECT_EQ(AllInnatesEnabled(), ROGUE_DEBUG_ACTIVE);
    if (ROGUE_DEBUG_ACTIVE)
        CheckPreview(&mon, MOVE_TACKLE, TYPE_FLYING, 72);
    else
        CheckPreview(&mon, MOVE_TACKLE, TYPE_NORMAL, 60);
    EXPECT(gSaveBlockPlayerPtr->optionsAllInnates);
    EXPECT(!mon.box.innateActive);  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
    SetAllInnatesEnabled(previous);
    SetBattleTweak(TWEAK_SPEED_BALL, FALSE);
    CheckPreview(&mon, MOVE_ELECTRO_BALL, TYPE_ELECTRIC, 1);
    SetBattleTweak(TWEAK_SPEED_BALL, TRUE);
    CheckPreview(&mon, MOVE_ELECTRO_BALL, TYPE_ELECTRIC, 80);
}

TEST("Charmander family inherits Turboblaze on v9 without replacing an explicit custom innate")  /* MOVE_POWER_PREVIEW PERSONAL_SUN DUAL_ABILITY_LOGIC */
{
    const u16 family[] = { SPECIES_CHARMANDER, SPECIES_CHARMELEON, SPECIES_CHARIZARD,
                           SPECIES_CHARIZARD_MEGA_X, SPECIES_CHARIZARD_MEGA_Y, SPECIES_CHARIZARD_GIGANTAMAX };
    for (u32 i = 0; i < ARRAY_COUNT(family); ++i)
    {
        struct Pokemon mon = {0};
        mon.box.species = family[i];
        u32 oldInnate = i < 3 ? ABILITY_TOUGH_CLAWS : ABILITY_FLAME_BODY;
        EXPECT_EQ(GetMonData(&mon, MON_DATA_INNATE_ID, NULL), ABILITY_TURBOBLAZE);  /* INNATE_ASSIGNMENTS DUAL_ABILITY_LOGIC */
        mon.box.traits.innate = oldInnate;
        mon.box.innateActive = TRUE;  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
        EXPECT_EQ(GetMonData(&mon, MON_DATA_ABILITY_2, NULL), ABILITY_TURBOBLAZE);
        CheckPreview(&mon, MOVE_WEATHER_BALL, TYPE_FIRE, 100);
        mon.box.traits.customInnate = TRUE;  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
        EXPECT_EQ(GetMonData(&mon, MON_DATA_ABILITY_2, NULL), oldInnate);
    }
}
