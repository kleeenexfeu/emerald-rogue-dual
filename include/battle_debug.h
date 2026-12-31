#ifndef GUARD_BATTLE_DEBUG_H
#define GUARD_BATTLE_DEBUG_H

void CB2_BattleDebugMenu(void);

#if TESTING && DEBUG_BATTLE_MENU
u32 Debug_TestInspectorNext(u32 battler, bool32 forward);
u32 Debug_TestInspectorInnate(u32 place, u32 frames, bool32 confirm);
#endif

#endif // GUARD_BATTLE_DEBUG_H
