#ifndef GUARD_QUICK_HEAL_H
#define GUARD_QUICK_HEAL_H

// Zero belongs to the ordinary party screen. A on the Start row uses
// NORMAL, and the four consecutive values below are the Left submenu.
enum QuickHealMode
{
    QUICK_HEAL_NORMAL = 1,
    QUICK_HEAL_TEAM_ALL,
    QUICK_HEAL_TEAM_HP,
    QUICK_HEAL_TEAM_PP,
    QUICK_HEAL_MON_PP,
};

// Kleen | Both views read the same itemized plan. The field only needs
// this small summary while choosing. Keep the two party snapshots and
// inventory in a private heap block for the duration of a confirmation.
struct QuickDose
{
    u16 item, count;
};

struct QuickHealPreview
{
    struct QuickBatch *batch;
    const struct QuickDose *doses;
    u16 total;
    u8 size;
    bool8 partial;
};

void QuickHealPrepare(struct QuickHealPreview *view, u8 mode, u8 slot);
// Display only. The Bag still uses view->doses in the original order.
const struct QuickDose *QuickHealPreviewDose(const struct QuickHealPreview *view, u32 index);
bool32 QuickHealCommit(struct QuickHealPreview *view);
void QuickHealRelease(struct QuickHealPreview *view);
void CB2_OpenQuickHealPPPicker(void);

#if TESTING
bool32 QuickHealTestBatch(u8 mode, u8 slot, bool8 commit, bool8 *partial);
bool32 QuickHealTestMenu(void);
#endif

#endif
