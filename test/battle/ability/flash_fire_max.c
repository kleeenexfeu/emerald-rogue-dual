#include "global.h"
#include "test/battle.h"
#include "battle_util.h"

SINGLE_BATTLE_TEST("Flash Fire stops Max Flare from Hidden Power Fire on Gigantamax Venusaur")  /* MAX_MOVE_ABSORPTION */
{
    bool32 innate;  /* DUAL_ABILITY_LOGIC */
    u32 move;
    PARAMETRIZE { innate = FALSE; move = MOVE_HIDDEN_POWER; }
    PARAMETRIZE { innate = TRUE;  move = MOVE_HIDDEN_POWER; }
    PARAMETRIZE { innate = FALSE; move = MOVE_FLAMETHROWER; }
    PARAMETRIZE { innate = TRUE;  move = MOVE_FLAMETHROWER; }
    GIVEN {
        PLAYER(SPECIES_FERROTHORN) {
            if (innate) {
                Ability(ABILITY_IRON_BARBS);
                Innate(ABILITY_FLASH_FIRE);
            } else {
                // Use an actual custom primary, just as a unique Ferrothorn does.
                PLAYER_PARTY[0].box.traits.ability = ABILITY_FLASH_FIRE;
            }
        }
        OPPONENT(SPECIES_VENUSAUR) {
            // IV parity 37 (HP, Defense, Sp. Def odd) selects Fire.
            u32 ivs = 1 | (1 << 10) | (1 << 25);
            SetMonData(&OPPONENT_PARTY[0], MON_DATA_IVS, &ivs);
        }
    } WHEN {
        TURN { MOVE(opponent, move, dynamax: TRUE); }
    } SCENE {
        MESSAGE("Foe Venusaur used Max Flare!");
        ABILITY_POPUP(player, ABILITY_FLASH_FIRE);
        NOT HP_BAR(player);
    } THEN {
        EXPECT_EQ(opponent->species, SPECIES_VENUSAUR_GIGANTAMAX);
        EXPECT_EQ(player->hp, player->maxHP);
        EXPECT(gBattleResources->flags->flags[B_POSITION_PLAYER_LEFT] & RESOURCE_FLAG_FLASH_FIRE);
    }
}
