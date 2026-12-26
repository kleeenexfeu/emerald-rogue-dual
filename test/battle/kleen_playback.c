#include "global.h"
#include "test/battle.h"
#include "item.h"

// Use real base moves and items. Passing a transformed move directly would
// miss errors in crystal checks, Dynamax selection and G-Max eligibility.
// The regular runner checks event order. Run the same filtered test ELF
// without the headless flag to execute the sprite and sound tasks as well.
SINGLE_BATTLE_TEST("Kleen playback converts the selected move to the correct Z animation")  /* BATTLE_TEST_COVERAGE */
{
    u32 species, crystal, move, animation;
    PARAMETRIZE { species = SPECIES_TAUROS; crystal = ITEM_NORMALIUM_Z; move = MOVE_TACKLE; animation = MOVE_BREAKNECK_BLITZ; }
    PARAMETRIZE { species = SPECIES_PIKACHU; crystal = ITEM_PIKANIUM_Z; move = MOVE_VOLT_TACKLE; animation = MOVE_CATASTROPIKA; }
    PARAMETRIZE { species = SPECIES_RAICHU_ALOLAN; crystal = ITEM_ALORAICHIUM_Z; move = MOVE_THUNDERBOLT; animation = MOVE_STOKED_SPARKSURFER; }
    PARAMETRIZE { species = SPECIES_MEW; crystal = ITEM_MEWNIUM_Z; move = MOVE_PSYCHIC; animation = MOVE_GENESIS_SUPERNOVA; }
    GIVEN {
        // Player-side activation requires the real key item in the bag.
        UpdateBagItemsPointers();
        if (!CheckBagHasItem(ITEM_Z_POWER_RING, 1))
            EXPECT(AddBagItem(ITEM_Z_POWER_RING, 1));
        PLAYER(species) { Item(crystal); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, move, zMove: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, animation, player);
        HP_BAR(opponent);
    }
}

SINGLE_BATTLE_TEST("Kleen playback converts four attacks to ordinary Max animations")  /* POWERED_MOVE_RULES */
{
    u32 move, animation;
    PARAMETRIZE { move = MOVE_AERIAL_ACE; animation = MOVE_MAX_AIRSTREAM; }
    PARAMETRIZE { move = MOVE_EARTHQUAKE; animation = MOVE_MAX_QUAKE; }
    PARAMETRIZE { move = MOVE_PSYCHIC; animation = MOVE_MAX_MINDSTORM; }
    PARAMETRIZE { move = MOVE_DRAGON_PULSE; animation = MOVE_MAX_WYRMWIND; }
    GIVEN {
        PLAYER(SPECIES_DRAGONITE);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, move, dynamax: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, animation, player);
        HP_BAR(opponent);
    }
}

SINGLE_BATTLE_TEST("Kleen playback converts four signature attacks to G-Max animations")  /* POWERED_MOVE_RULES */
{
    u32 species, move, animation;
    PARAMETRIZE { species = SPECIES_CHARIZARD; move = MOVE_FLAMETHROWER; animation = MOVE_G_MAX_WILDFIRE; }
    PARAMETRIZE { species = SPECIES_BLASTOISE; move = MOVE_WATER_PULSE; animation = MOVE_G_MAX_CANNONADE; }
    PARAMETRIZE { species = SPECIES_PIKACHU; move = MOVE_THUNDERBOLT; animation = MOVE_G_MAX_VOLT_CRASH; }
    PARAMETRIZE { species = SPECIES_LAPRAS; move = MOVE_ICE_BEAM; animation = MOVE_G_MAX_RESONANCE; }
    GIVEN {
        PLAYER(species);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, move, dynamax: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, animation, player);
        HP_BAR(opponent);
    }
}

SINGLE_BATTLE_TEST("Kleen playback regular moves keep their own animation IDs")  /* BATTLE_TEST_COVERAGE */
{
    u32 move;
    PARAMETRIZE { move = MOVE_SACRED_SWORD; }
    PARAMETRIZE { move = MOVE_CORE_ENFORCER; }
    PARAMETRIZE { move = MOVE_SWIRLING_BLADE; }  /* SWIRLING_BLADE_MOVE */
    PARAMETRIZE { move = MOVE_THUNDERBOLT; }
    GIVEN {
        PLAYER(SPECIES_DRAGONITE);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, move); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, player);
        HP_BAR(opponent);
    }
}

DOUBLE_BATTLE_TEST("Kleen playback spread animations damage both opposing slots")  /* BATTLE_TEST_COVERAGE */
{
    u32 move;
    PARAMETRIZE { move = MOVE_ROAR_OF_TIME; }  /* ROAR_OF_TIME_ATTACK */
    PARAMETRIZE { move = MOVE_ABSOLUTE_ZERO; }  /* ABSOLUTE_ZERO_ATTACK */
    GIVEN {
        PLAYER(SPECIES_DIALGA);
        PLAYER(SPECIES_KYUREM);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(playerLeft, move); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, playerLeft);
        HP_BAR(opponentLeft);
        HP_BAR(opponentRight);
    }
}
