#ifndef GUARD_SAVE_H  /* FLASH_RECOVERY FOUR_SAVE_BLOCKS */
#define GUARD_SAVE_H

// A physical flash sector holds 4 KiB. Only the data portion belongs to the
// game. Its footer stores the logical sector ID, checksum, signature and counter.
#define SECTOR_DATA_SIZE 4084
#define SECTOR_FOOTER_SIZE 12
#define SECTOR_SIZE (SECTOR_DATA_SIZE + SECTOR_FOOTER_SIZE)

// Logical IDs within either slot. Grow a region by changing its sector
// count and compensating elsewhere. The assertions in save.c check the total.
#define SAVE_PLAYER_SECTORS  1
#define SAVE_WORLD_SECTORS   3
#define SAVE_PC_SECTORS      8
#define SAVE_ROGUE_SECTORS   3

#define SAVE_PLAYER_FIRST    0
#define SAVE_WORLD_FIRST     (SAVE_PLAYER_FIRST + SAVE_PLAYER_SECTORS)
#define SAVE_PC_FIRST        (SAVE_WORLD_FIRST + SAVE_WORLD_SECTORS)
#define SAVE_ROGUE_FIRST     (SAVE_PC_FIRST + SAVE_PC_SECTORS)
#define NUM_SECTORS_PER_SLOT (SAVE_ROGUE_FIRST + SAVE_ROGUE_SECTORS)  /* FLASH_RECOVERY FOUR_SAVE_BLOCKS */

#define SAVE_PLAYER_BYTES    (SAVE_PLAYER_SECTORS * SECTOR_DATA_SIZE)
#define SAVE_WORLD_BYTES     (SAVE_WORLD_SECTORS * SECTOR_DATA_SIZE)
#define SAVE_PC_BYTES        (SAVE_PC_SECTORS * SECTOR_DATA_SIZE)
#define SAVE_ROGUE_BYTES     (SAVE_ROGUE_SECTORS * SECTOR_DATA_SIZE)

// Physical flash. Preserve the Hall of Fame at 28–29. Each rotating slot
// uses its original fourteen positions plus one former special sector.
#define NUM_SAVE_SLOTS       2
#define SLOT_BASE_SECTORS    14  /* FLASH_RECOVERY */
#define SECTOR_ID_HOF_1      (NUM_SAVE_SLOTS * SLOT_BASE_SECTORS)
#define SECTOR_ID_HOF_2      (SECTOR_ID_HOF_1 + 1)
#define NUM_HOF_SECTORS      2
#define SLOT_EXTENSION_FIRST (SECTOR_ID_HOF_1 + NUM_HOF_SECTORS)
#define SECTORS_COUNT        32

#define SECTOR_SIGNATURE 0x8012069 // v9. Change with ROGUE_SAVE_VERSION.

#define SAVE_STATUS_EMPTY    0
#define SAVE_STATUS_OK       1
#define SAVE_STATUS_CORRUPT  2
#define SAVE_STATUS_NO_FLASH 4
#define SAVE_STATUS_ERROR    0xFF

// SetDamagedSectorBits states
enum
{
    ENABLE,
    DISABLE,
    CHECK // unused
};

// Do save types
enum
{
    SAVE_NORMAL,
    SAVE_LINK, // Link / Battle Frontier
    SAVE_EREADER, // deprecated in Emerald
    SAVE_HALL_OF_FAME,
    SAVE_OVERWRITE_DIFFERENT_FILE,
    SAVE_HALL_OF_FAME_ERASE_BEFORE // unused
};

// A save sector location holds a pointer to the data for a particular sector
// and the size of that data. Size cannot be greater than SECTOR_DATA_SIZE.
struct SaveSectorLocation
{
    void *data;
    u16 size;
};

struct SaveSector
{
    u8 data[SECTOR_DATA_SIZE];
    u16 id;
    u16 checksum;
    u32 signature;
    u32 counter;
}; // size is SECTOR_SIZE (0x1000)

#define SECTOR_SIGNATURE_OFFSET offsetof(struct SaveSector, signature)

extern u16 gLastWrittenSector;
extern u32 gLastSaveCounter;
extern u16 gLastKnownGoodSector;
extern u32 gDamagedSaveSectors;
extern u32 gSaveCounter;
extern u16 gIncrementalSectorId;
extern u16 gSaveFileStatus;
extern void (*gGameContinueCallback)(void);
extern struct SaveSectorLocation gRamSaveSectorLocations[];

extern struct SaveSector gSaveDataBuffer;

void ClearSaveData(void);
void Save_ResetSaveCounters(void);
u8 HandleSavingData(u8 saveType);
u8 TrySavingData(u8 saveType);
bool8 LinkFullSave_Init(void);
bool8 LinkFullSave_WriteSector(void);
bool8 LinkFullSave_ReplaceLastSector(void);
bool8 LinkFullSave_SetLastSectorSignature(void);
bool8 BeginIncrementalSave(void);  /* FLASH_RECOVERY */
bool8 ContinueIncrementalSave(void);  /* FLASH_RECOVERY */
u8 LoadGameSave(u8 saveType);
void Task_LinkFullSave(u8 taskId);

// save_failed_screen.c
void DoSaveFailedScreen(u8 saveType);

#endif // GUARD_SAVE_H
