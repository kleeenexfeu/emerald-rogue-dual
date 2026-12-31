#ifndef ROGUE_SAVE_H  /* FOUR_SAVE_BLOCKS */
#define ROGUE_SAVE_H

struct Pokemon;

// The version to use for tracking/updating internal save game data
// Update "SaveBlockRogue_GetVersionIdFor" every time the save structure changes
// Even a same-size reordering changes the raw format. Bump SECTOR_SIGNATURE too.
#define ROGUE_SAVE_VERSION 9  /* FLASH_RECOVERY FOUR_SAVE_BLOCKS */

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
    SAVE_VER_ID_KLEEN_V9,  /* FOUR_SAVE_BLOCKS */
    SAVE_VER_ID_LATEST = SAVE_VER_ID_KLEEN_V9,
};

void SaveBlockRogue_UpdatePointers();  /* FOUR_SAVE_BLOCKS */

void SaveBlockRogue_ClearData();  /* FOUR_SAVE_BLOCKS */

void SaveBlockRogue_FormatForWriting();  /* FOUR_SAVE_BLOCKS */
bool8 SaveBlockRogue_FormatForReading(void);  /* FOUR_SAVE_BLOCKS */
bool8 SaveBlockRogue_IsSectorValid(u16 id, const u8 *data);  /* FOUR_SAVE_BLOCKS */

u16 SaveBlockRogue_GetVersionIdFor(u16 saveVersion);  /* FOUR_SAVE_BLOCKS */
u16 SaveBlockRogue_GetVersionId();  /* FOUR_SAVE_BLOCKS */

void SaveBlockRogue_OnSaveLoaded();  /* FOUR_SAVE_BLOCKS */

void SaveBlockRogue_SaveHubStates();  /* HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
void SaveBlockRogue_LoadHubStates();  /* HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
void SaveBlockRogue_RecordRunDeparture(struct Pokemon *mon);  /* HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
void SaveBlockRogue_RecordRunEdit(const struct Pokemon *before, const struct Pokemon *after);  /* PARTY_EDITING HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
void SaveBlockRogue_RecordRunGmaxUnlock(const struct Pokemon *mon);
void SaveBlockRogue_RecordRunInnateUnlock(struct Pokemon *mon);  /* PERMANENT_INNATE HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */

u16 SaveBlockRogue_GetHubBagItemIdAt(u16 index);  /* FOUR_SAVE_BLOCKS */
u16 SaveBlockRogue_GetHubBagItemQuantityAt(u16 index);  /* FOUR_SAVE_BLOCKS */

#endif //ROGUE_SAVE_H
