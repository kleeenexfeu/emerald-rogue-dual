#ifndef ROGUE_SAFARI_H  /* SAFARI_RETENTION SAFARI_RECONSTRUCTION */
#define ROGUE_SAFARI_H

void RogueSafari_PushMon(struct Pokemon* mon);
void RogueSafari_PushBoxMon(struct BoxPokemon* mon);
void RogueSafari_PushLowPriorityMon(struct Pokemon* mon);

void RogueSafari_ResetSpawns();

// Navigation and previews use raw save slots. A missing neighbour returns -1.
s16 RogueSafari_NextOccupiedSlot(u8 index, s8 direction);  /* SAFARI_SELECTION */
void RogueSafari_CreatePreview(struct Pokemon *mon, u8 index);  /* SAFARI_SELECTION */
void RogueSafari_RestoreCustomization(const struct RogueSafariMon *entry, struct BoxPokemon *box);  /* MON_DATA_ACCESS SAFARI_RETENTION SAFARI_RECONSTRUCTION */
void RogueSafari_CopyFromSafariMon(struct RogueSafariMon* fromMon, struct BoxPokemon* toMon);
void RogueSafari_CopyToSafariMon(struct BoxPokemon* fromMon, struct RogueSafariMon* toMon);

struct RogueSafariMon* RogueSafari_ChooseSafariMonForSlot(u8 slot);
void RogueSafari_RemoveMonFromSlot(u8 slot);

struct RogueSafariMon* RogueSafari_GetSafariMonAt(u8 index);
void RogueSafari_ClearSafariMonAtIdx(u8 index);

void RogueSafari_EnqueueBattleMon(u8 slot);
void RogueSafari_EnqueueBattleMonByIndex(u8 index);
u8 RogueSafari_GetPendingBattleMonIdx();
struct RogueSafariMon* RogueSafari_GetPendingBattleMon();

u16 RogueSafari_GetActivePokeballType();
void RogueSafari_SetActivePokeballType(u16 itemId);

void RogueSafari_CompactEmptyEntries();

#endif