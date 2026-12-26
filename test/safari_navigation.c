#include "global.h"
#include "test/test.h"
#include "rogue_safari.h"
#include "rogue_save.h"

TEST("Safari summaries skip holes and stay inside their regular or legendary list")  /* SAFARI_SELECTION */
{
    const u8 split = ROGUE_SAFARI_LEGENDS_START_INDEX;  /* SAFARI_RETENTION */
    const u8 last = ROGUE_SAFARI_TOTAL_MONS - 1;  /* SAFARI_RETENTION */
    struct RogueSafariMon *entries;

    SaveBlockRogue_ClearData();
    entries = gRogueProgressPtr->safariMons;
    entries[0].species = SPECIES_PIKACHU;
    entries[split].species = SPECIES_KYUREM;
    // A one-entry list cannot cross into the other area.
    EXPECT_EQ(RogueSafari_NextOccupiedSlot(0, 1), -1);
    EXPECT_EQ(RogueSafari_NextOccupiedSlot(split, -1), -1);
    EXPECT_EQ(RogueSafari_NextOccupiedSlot(split, 1), -1);

    // Duplicates are independent catches, even with empty slots in between.
    entries[split - 1].species = SPECIES_PIKACHU;
    entries[last].species = SPECIES_KYUREM;
    EXPECT_EQ(RogueSafari_NextOccupiedSlot(0, 1), split - 1);
    EXPECT_EQ(RogueSafari_NextOccupiedSlot(split - 1, -1), 0);
    EXPECT_EQ(RogueSafari_NextOccupiedSlot(split - 1, 1), -1);
    EXPECT_EQ(RogueSafari_NextOccupiedSlot(split, 1), last);
    EXPECT_EQ(RogueSafari_NextOccupiedSlot(last, -1), split);
    EXPECT_EQ(RogueSafari_NextOccupiedSlot(last, 1), -1);
    EXPECT_EQ(RogueSafari_NextOccupiedSlot(0, -1), -1);
    EXPECT_EQ(RogueSafari_NextOccupiedSlot(0, 0), -1);
    EXPECT_EQ(RogueSafari_NextOccupiedSlot(ROGUE_SAFARI_TOTAL_MONS, -1), -1);  /* SAFARI_RETENTION */
    SaveBlockRogue_ClearData();
}
