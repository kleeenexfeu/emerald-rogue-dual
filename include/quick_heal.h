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

void OpenQuickHealParty(u8 mode);

#if TESTING
bool32 QuickHealTestBatch(u8 mode, u8 slot, bool8 commit, bool8 *partial);
bool32 QuickHealTestMenu(void);
#endif

#endif
