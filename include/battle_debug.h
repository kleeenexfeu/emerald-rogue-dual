#ifndef GUARD_BATTLE_DEBUG_H
#define GUARD_BATTLE_DEBUG_H

void CB2_BattleDebugMenu(void);

#if TESTING && DEBUG_BATTLE_MENU
enum DebugInspectorPage
{
    DEBUG_INSPECT_MOVES,
    DEBUG_INSPECT_STATUS2,
    DEBUG_INSPECT_STATUS3,
    DEBUG_INSPECT_TEAM,
};
bool32 Debug_TestInspectorApply(u32 id, u32 page, u32 row, u32 value);
u32 Debug_TestInspectorNext(u32 battler, bool32 forward);
u32 Debug_TestInspectorInnate(u32 place, u32 frames, bool32 confirm);
u32 Debug_TestInspectorDigits(const u16 *buttons, u32 count);
bool32 Debug_TestInspectorItem(u16 item);
#endif

#endif // GUARD_BATTLE_DEBUG_H
