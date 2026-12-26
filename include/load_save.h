#ifndef GUARD_LOAD_SAVE_H  /* FOUR_SAVE_BLOCKS */
#define GUARD_LOAD_SAVE_H

#include "pokemon_storage_system.h"

extern bool32 gFlashMemoryPresent;

void CheckForFlashMemory(void);
void ClearSaveBlockPlayer(void);  /* FOUR_SAVE_BLOCKS */
void ClearSaveBlockWorld(void);  /* FOUR_SAVE_BLOCKS */
void InitSavePointers(void);  /* FOUR_SAVE_BLOCKS */
void ResetHeapAndRefreshSavePointers(void);  /* FOUR_SAVE_BLOCKS */
u32 UseContinueGameWarp(void);
void ClearContinueGameWarpStatus(void);
void SetContinueGameWarpStatus(void);
void SetContinueGameWarpStatusToDynamicWarp(void);
void ClearContinueGameWarpStatus2(void);
void SavePlayerParty(void);
void LoadPlayerParty(void);
void SaveObjectEvents(void);
void LoadObjectEvents(void);
void CopyPartyAndObjectsToSave(void);
void CopyPartyAndObjectsFromSave(void);
void LoadPlayerBag(void);
void SavePlayerBag(void);
void ApplyNewEncryptionKeyToHword(u16 *hWord, u32 newKey);
void ApplyNewEncryptionKeyToWord(u32 *word, u32 newKey);

#endif // GUARD_LOAD_SAVE_H
