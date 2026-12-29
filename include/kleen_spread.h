#ifndef GUARD_KLEEN_SPREAD_H
#define GUARD_KLEEN_SPREAD_H

enum KleenSpreadMessage
{
    SPREAD_CRITICAL,
    SPREAD_SUPER,
    SPREAD_RESISTED,
    SPREAD_PROTECTED,
    SPREAD_AVOIDED,
    SPREAD_IMMUNE,
    SPREAD_FAINT,
    SPREAD_DROP,
    SPREAD_INTIMIDATE,
    SPREAD_POSTPONED,
};

#if TESTING
// Exercise hypothetical spread versions without altering any live move.
extern u16 gTestSpreadMove;
// Kleen | Select a targeting rule and an optional fraction of actual damage
// as recoil for the current fixture only. No live move ID is reserved.
extern bool8 gTestSpreadFoesOnly;
extern u8 gTestSpreadRecoilDivisor;
#endif
void KleenResetSpread(void);
void KleenPrintSpreadResult(u32 kind, u32 battlerMask);
void KleenPrintSpreadStat(u32 battlerMask, u32 stat, u32 stages, bool32 intimidate);

#endif
