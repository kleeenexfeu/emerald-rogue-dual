#ifndef GUARD_BATTLE_DEBUG_H
#define GUARD_BATTLE_DEBUG_H

void CB2_BattleDebugMenu(void);

#if TESTING && DEBUG_BATTLE_MENU
u32 Debug_TestInspectorNext(u32 battler, bool32 forward);
u32 Debug_TestInspectorInnate(u32 place, u32 frames, bool32 confirm);
u32 Debug_TestInspectorDigits(const u16 *buttons, u32 count);
bool32 Debug_TestInspectorItem(u16 item);
#endif

#endif // GUARD_BATTLE_DEBUG_H
