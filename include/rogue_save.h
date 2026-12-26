#ifndef ROGUE_SAVE_H
#define ROGUE_SAVE_H

struct Pokemon;

// The version to use for tracking/updating internal save game data
// Update "SaveBlockRogue_GetVersionIdFor" every time the save structure changes
// Even a same-size reordering changes the raw format. Bump SECTOR_SIGNATURE too.
#define ROGUE_SAVE_VERSION 9

enum
{
    SAVE_VER_ID_UNKNOWN,
    SAVE_VER_ID_1_X,
    SAVE_VER_ID_2_0_PRERELEASE,
    SAVE_VER_ID_2_0,
    SAVE_VER_ID_2_0_1,

    SAVE_VER_ID_UNIQUE64_V5,
    SAVE_VER_ID_FOUR_BLOCKS_V6,
    SAVE_VER_ID_KLEEN_V7,
    SAVE_VER_ID_KLEEN_V8,
    SAVE_VER_ID_KLEEN_V9,
    SAVE_VER_ID_LATEST = SAVE_VER_ID_KLEEN_V9,
};

void SaveBlockRogue_UpdatePointers();

void SaveBlockRogue_ClearData();

void SaveBlockRogue_FormatForWriting();
bool8 SaveBlockRogue_FormatForReading(void);
bool8 SaveBlockRogue_IsSectorValid(u16 id, const u8 *data);

u16 SaveBlockRogue_GetVersionIdFor(u16 saveVersion);
u16 SaveBlockRogue_GetVersionId();

void SaveBlockRogue_OnSaveLoaded();

void SaveBlockRogue_SaveHubStates();
void SaveBlockRogue_LoadHubStates();
void SaveBlockRogue_RecordRunDeparture(struct Pokemon *mon);
void SaveBlockRogue_RecordRunEdit(const struct Pokemon *before, const struct Pokemon *after);
void SaveBlockRogue_RecordRunInnateUnlock(struct Pokemon *mon);

u16 SaveBlockRogue_GetHubBagItemIdAt(u16 index);
u16 SaveBlockRogue_GetHubBagItemQuantityAt(u16 index);

#endif //ROGUE_SAVE_H
