#include "global.h"
#include "test/test.h"
#include "party_menu.h"

// Exercise the same eligibility check used before the party menu spends an
// item. Leave slot one full and a later slot empty to catch early exits.
TEST("Elixir scans all moves while Ether and Leppa Berry check only the selection")  /* BATTLE_ITEM_CHECKS */
{
    struct Pokemon mon = {0};
    u8 pp = 0;
    mon.box.species = SPECIES_PIKACHU;
    SetMonMoveSlot(&mon, MOVE_TACKLE, 0);
    SetMonMoveSlot(&mon, MOVE_THUNDERBOLT, 1);
    EXPECT(!CanRestoreBattlePP(&mon, ITEM_ELIXIR, 0));
    EXPECT(!CanRestoreBattlePP(&mon, ITEM_ETHER, 0));
    SetMonData(&mon, MON_DATA_PP2, &pp);
    EXPECT(CanRestoreBattlePP(&mon, ITEM_ELIXIR, 0));
    EXPECT(CanRestoreBattlePP(&mon, ITEM_MAX_ELIXIR, 0));
    EXPECT(!CanRestoreBattlePP(&mon, ITEM_ETHER, 0));
    EXPECT(CanRestoreBattlePP(&mon, ITEM_ETHER, 1));
    EXPECT(!CanRestoreBattlePP(&mon, ITEM_LEPPA_BERRY, 0));
    EXPECT(CanRestoreBattlePP(&mon, ITEM_LEPPA_BERRY, 1));
    EXPECT(!CanRestoreBattlePP(&mon, ITEM_MAX_ETHER, 2));
}
