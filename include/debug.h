#ifndef GUARD_DEBUG_H
#define GUARD_DEBUG_H

void Debug_ShowMainMenu(void);
void Debug_UpdateDexFlags(bool8 catchAll);
void Debug_ShowFromStart(void);  /* DEBUG_MENU_ACCESS */
bool8 Debug_TryResumeGrid(void);
u8 Debug_GridMove(u8 pos, u16 key);
#if TESTING
bool8 Debug_GridValid(void);
struct Pokemon;
bool8 Debug_TestCommonItems(void);
bool8 Debug_TestGiftMoves(struct Pokemon *mon, u16 first, u16 second);
void Debug_TestGift(struct Pokemon *mon, bool8 shiny);
void Debug_TestInspectorField(struct Pokemon *mon, u8 field, u8 row);
u32 Debug_TestStatusMask(bool8 third, u8 row);
bool8 Debug_TestNativeLimits(void);
#endif
void Debug_OpenRogueSettings(void);
extern const u8 Debug_FlagsAndVarNotSetBattleConfigMessage[];

extern EWRAM_DATA bool8 gIsDebugBattle;
extern EWRAM_DATA u32 gDebugAIFlags;

#endif // GUARD_DEBUG_H
