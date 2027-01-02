#include "global.h"
#include "development.h"
#include "test/test.h"

#if DEV_MENU_ENABLED && DEV_PARTY_EDITOR
#include "battle.h"
#include "constants/abilities.h"
#include "constants/moves.h"
#include "rogue_gifts.h"
#include "rogue_hub.h"
#include "rogue_save.h"

// Two active families. Pass time through the same countdown function
// called by the field clock, without waiting a real minute in the test.
static struct UniqueMon *OpenTracker(u16 minutes)
{
    SaveBlockRogue_ClearData();
    RogueHub_SetUpgrade(HUB_UPGRADE_LAB_UNIQUE_MON_LAB, TRUE);
    struct UniqueMon *entries = RogueGift_GetDynamicUniqueMon(0);
    entries[0] = (struct UniqueMon){
        .customMonId = OTID_FLAG_CUSTOM_MON | OTID_FLAG_DYNAMIC_CUSTOM_MON | MOVE_SURF,
        .species = SPECIES_LARVITAR, .countDown = minutes,
        .traits = {.ability = ABILITY_LEVITATE, .customAbilityDisabled = TRUE,
                   .innate = ABILITY_GUTS, .customInnate = TRUE, .customInnateDisabled = TRUE},
    };
    entries[1] = (struct UniqueMon){
        .customMonId = OTID_FLAG_CUSTOM_MON | OTID_FLAG_DYNAMIC_CUSTOM_MON | MOVE_CUT,
        .species = SPECIES_BULBASAUR, .countDown = 30,
    };
    EXPECT(DevTestUniqueStart());
    return entries;
}

TEST("Kleen Unique Editor preserves elapsed time and undoes only the changed slot")
{
    struct UniqueMon *m = OpenTracker(60);
    DevTestSet(D_ABILITY, ABILITY_LEVITATE);
    DevTestSet(D_MOVE1, MOVE_SURF);
    EXPECT_EQ(DevTestUniqueDirty(), 0);
    DevTestSet(D_MOVE1, MOVE_THUNDERBOLT);
    EXPECT(DevTestUniqueNext());
    DevTestSet(D_TIMER, 90);
    EXPECT_EQ(DevTestUniqueDirty(), 3);
    DevTestSet(D_TIMER, 30);
    EXPECT_EQ(DevTestUniqueDirty(), 1);
    DevTestSet(D_TIMER, 90);
    RogueGift_CountDownDynamicCustomMons();
    EXPECT(DevTestApply());
    EXPECT_EQ((u32)m[0].countDown, 59);
    EXPECT_EQ((u32)m[1].countDown, 90);
    EXPECT(m[0].traits.customAbilityDisabled && m[0].traits.customInnateDisabled);
    // Applying a timer override releases it. Further edits follow the
    // live clock again and never reset a previously confirmed timer.
    RogueGift_CountDownDynamicCustomMons();
    DevTestSet(D_MOVE1, MOVE_ROCK_SLIDE);
    EXPECT(DevTestUniqueNext());
    DevTestSet(D_ABILITY, ABILITY_TECHNICIAN);
    DevTestSet(D_INNATE, ABILITY_TERA_SHELL);
    EXPECT(DevTestApply());
    EXPECT_EQ((u32)m[1].countDown, 89);
    EXPECT(!m[0].traits.customAbilityDisabled && !m[0].traits.customInnateDisabled);
}

TEST("Kleen Unique Editor expires a draft without losing the other slot")
{
    struct UniqueMon *m = OpenTracker(1);
    DevTestSet(D_TIMER, 99);
    EXPECT(DevTestUniqueNext());
    DevTestSet(D_TIMER, 45);
    EXPECT(DevTestUniqueNext());
    RogueGift_CountDownDynamicCustomMons();
    // Expiration dismisses stale confirmation. The surviving draft
    // remains editable and gets its own fresh confirmation.
    EXPECT(!DevTestApply());
    EXPECT_EQ(DevTestUniqueDirty(), 2);
    EXPECT_EQ(DevTestGet(D_SPECIES), SPECIES_BULBASAUR);
    EXPECT_EQ((u32)m[1].countDown, 29);
    EXPECT(DevTestApply());
    EXPECT_EQ((u32)m[0].countDown, 0);
    EXPECT_EQ((u32)m[1].countDown, 45);
}

TEST("Kleen Unique Editor jumps across short results without stalling")
{
    EXPECT(DevTestPickerSteps());
}
#endif
