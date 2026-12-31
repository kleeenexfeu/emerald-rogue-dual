#ifndef GUARD_ROGUE_BATTLECHECKER_H
#define GUARD_ROGUE_BATTLECHECKER_H

#include "main.h"

void Rogue_OpenBattleChecker(MainCallback callback);
void Rogue_ClearBattleHistory(void);
void Rogue_RecordBossBattle(u32 boss);
u16 Rogue_GetBattleCheckerMon(u32 boss, u32 slot);
u32 Rogue_GetBattleCheckerBoss(u32 page);

#endif
