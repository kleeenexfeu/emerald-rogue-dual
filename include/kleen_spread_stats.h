#ifndef GUARD_KLEEN_SPREAD_STATS_H
#define GUARD_KLEEN_SPREAD_STATS_H

// Kleen | The general stat animation uses the low byte. Only spread drops
// supply a battler mask in the upper byte of the same controller command.
#define KLEEN_STAT_ANIM_MASK_SHIFT 8
#define KLEEN_STAT_ANIM_TAG 0xA000

void KleenResetSpreadStats(void);
bool32 KleenCanGroupMoveDrop(void);
bool32 KleenQueueSpreadDrop(u32 stat, u32 stages, u32 spreadFlags);
bool32 KleenFlushSpreadStats(void);
bool32 KleenFlushSideDrops(void);
bool32 KleenStepSpreadStats(void);
void KleenTryDropReaction(u16 stringId);

#endif
