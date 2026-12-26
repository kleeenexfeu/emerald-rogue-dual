#include "global.h"
#include "agb_flash.h"
#include "gba/flash_internal.h"
#include "fieldmap.h"
#include "save.h"
#include "task.h"
#include "decompress.h"
#include "load_save.h"
#include "overworld.h"
#include "pokemon_storage_system.h"
#include "main.h"
#include "trainer_hill.h"
#include "link.h"
#include "constants/game_stat.h"

#include "rogue_save.h"

static u16 CalculateChecksum(void *, u16);  /* FLASH_RECOVERY FOUR_SAVE_BLOCKS */
static bool8 ReadFlashSector(u8, struct SaveSector *);
static u8 GetSaveValidStatus(const struct SaveSectorLocation *);
static u8 TryWriteSector(u8, u8 *);
static u8 HandleWriteSector(u16, const struct SaveSectorLocation *);
static u8 HandleReplaceSector(u16, const struct SaveSectorLocation *);

// Each slot rotates over fifteen physical positions. Keep the two original
// contiguous ranges and skip the Hall of Fame for the extra position.
// All readers and writers, including the final link commit, go through here.
static u16 PhysicalSector(u16 slot, u16 position)  /* FLASH_RECOVERY */
{
    if (position == SLOT_BASE_SECTORS)
        return SLOT_EXTENSION_FIRST + slot;
    return slot * SLOT_BASE_SECTORS + position;
}

static u16 CurrentWriteSector(u16 id)
{
    return PhysicalSector(gSaveCounter % NUM_SAVE_SLOTS,
                          (gLastWrittenSector + id) % NUM_SECTORS_PER_SLOT);  /* FLASH_RECOVERY */
}

STATIC_ASSERT(sizeof(struct SaveSector) == 4096, PhysicalFlashSector);
STATIC_ASSERT(NUM_SECTORS_PER_SLOT == SLOT_BASE_SECTORS + 1, OneExtensionPerSlot);
STATIC_ASSERT(NUM_SAVE_SLOTS == 2 && NUM_HOF_SECTORS == 2, FlashLayout);
STATIC_ASSERT(SLOT_EXTENSION_FIRST + NUM_SAVE_SLOTS == SECTORS_COUNT, FullFlashCoverage);
STATIC_ASSERT(SECTORS_COUNT <= 32 && NUM_SECTORS_PER_SLOT < 32, SectorBitMasks);
STATIC_ASSERT(SECTOR_DATA_SIZE % 4 == 0, SectorWordAlignment);
// These numbers describe the on-flash layout. A larger struct can still fit
// in flash and silently move existing fields, so check both sizes and offsets.
_Static_assert(TOTAL_BOXES_COUNT >= PC_ORIGINAL_BOXES && TOTAL_BOXES_COUNT <= PC_BOX_CAPACITY,  /* PC_BOX_EXPANSION */
               "PC supports 15 to 18 boxes. More requires a new flash layout and migration.");
_Static_assert(IN_BOX_COUNT == 30 && BOX_NAME_LENGTH == 8, "Changing the PC grid or name length moves existing data.");
_Static_assert(sizeof(struct BoxPokemon) == 60, "BoxPokemon must stay 60 bytes. Changing its stride corrupts every PC box.");  /* MON_DATA_ACCESS */
_Static_assert(sizeof(struct Pokemon) == 72, "Pokemon must stay 72 bytes. Migrate party, daycare and hub copies first.");  /* DAYCARE_EXCHANGE MON_DATA_ACCESS */
_Static_assert(sizeof(struct SaveBlockPlayer) == 3784, "SaveBlockPlayer size changed. Append before padSaveBlockPlayer and resize the pad.");  /* FOUR_SAVE_BLOCKS */
_Static_assert(sizeof(struct SaveBlockWorld) == 10748, "SaveBlockWorld size changed. Append before padSaveBlockWorld and resize the pad.");
_Static_assert(sizeof(struct SaveBlockPc) == 32672, "SaveBlockPc size changed. Use TOTAL_BOXES_COUNT or consume padSaveBlockPc.");
_Static_assert(sizeof(struct SaveBlockRogue) == 9216, "SaveBlockRogue size changed. Append before padSaveBlockRogue and resize the pad.");
_Static_assert(sizeof(struct RogueProgress) == 4364 && sizeof(struct HubReturnSave) == 2444 && sizeof(struct RogueRunData) == 1128,
               "A nested Rogue block changed size. Store new fields before padSaveBlockRogue or migrate the save.");
#define CHECK_SAVE_OFFSET(type, member, offset) \
    _Static_assert(offsetof(struct type, member) == (offset), #type "." #member " moved. Restore the offset or migrate existing saves.")
// Check stride as well as the first address. Misaligned word loads can
// rotate data on the ARM7 even if a desktop build reads the same bytes fine.
_Static_assert(sizeof(struct RogueDaycarePokemon) == 64, "Daycare slots need 60 bytes for the box and 4 for metadata.");  /* DAYCARE_EXCHANGE */
_Static_assert(offsetof(struct RogueProgress, daycarePokemon) % 4 == 0
            && offsetof(struct HubReturnSave, daycarePokemon) % 4 == 0
            && offsetof(struct RogueRunData, labParty) % 4 == 0,
               "Daycare, hub and lab Pokemon must start on word boundaries.");
CHECK_SAVE_OFFSET(SaveBlockPlayer, titleScreenVariant, 26);
CHECK_SAVE_OFFSET(SaveBlockPlayer, playerStyles, 28);
CHECK_SAVE_OFFSET(SaveBlockPlayer, playerOutfitUnlockFlags, 36);
CHECK_SAVE_OFFSET(SaveBlockPlayer, pokedex, 80);
CHECK_SAVE_OFFSET(SaveBlockPlayer, encryptionKey, 112);
CHECK_SAVE_OFFSET(SaveBlockPlayer, contestLinkResults, 3232);
CHECK_SAVE_OFFSET(SaveBlockPlayer, disabledTweaks, 3272);
CHECK_SAVE_OFFSET(SaveBlockPlayer, developmentTools, 3276);  /* DEBUG_MENU_ACCESS FOUR_SAVE_BLOCKS */
CHECK_SAVE_OFFSET(SaveBlockWorld, playerParty, 2680);
CHECK_SAVE_OFFSET(SaveBlockWorld, bagPockets, 3324);
CHECK_SAVE_OFFSET(SaveBlockWorld, flags, 5124);
CHECK_SAVE_OFFSET(SaveBlockWorld, vars, 5424);
_Static_assert(SPECIES_KYUREM_COMPLETE == 1525, "Append new forms after Kyurem Complete.");  /* COMPLETE_KYUREM */
_Static_assert(NUM_SPECIES <= DEX_SPECIES_CAPACITY, "New species exceed the saved Pokedex.");
CHECK_SAVE_OFFSET(SaveBlockWorld, pokedexBitFlags1, 6192);
CHECK_SAVE_OFFSET(SaveBlockWorld, pokedexBitFlags2, 6383);
CHECK_SAVE_OFFSET(SaveBlockWorld, daycare, 6576);  /* DAYCARE_EXCHANGE FOUR_SAVE_BLOCKS */
CHECK_SAVE_OFFSET(SaveBlockWorld, extraDexFlags, 9724);
CHECK_SAVE_OFFSET(SaveBlockWorld, playerRoomDecorations, 8048);
CHECK_SAVE_OFFSET(SaveBlockWorld, rogueWords, 8096);
CHECK_SAVE_OFFSET(SaveBlockWorld, trainerHillTimes, 9144);
CHECK_SAVE_OFFSET(SaveBlockWorld, registeredTexts, 9511);
CHECK_SAVE_OFFSET(SaveBlockPc, boxNames, 1);  /* PC_BOX_EXPANSION FOUR_SAVE_BLOCKS */
CHECK_SAVE_OFFSET(SaveBlockPc, boxWallpapers, 136);
CHECK_SAVE_OFFSET(SaveBlockPc, boxes, 152);
CHECK_SAVE_OFFSET(SaveBlockPc, extraNames, 32552);
CHECK_SAVE_OFFSET(SaveBlockPc, extraWallpapers, 32579);
CHECK_SAVE_OFFSET(SaveBlockRogue, progress, 20);
CHECK_SAVE_OFFSET(SaveBlockRogue, hubReturn, 4384);
CHECK_SAVE_OFFSET(SaveBlockRogue, run, 6828);
CHECK_SAVE_OFFSET(SaveBlockRogue, debug, 7980);
CHECK_SAVE_OFFSET(RogueProgress, safariMons, 528);  /* SAFARI_RETENTION FOUR_SAVE_BLOCKS */
CHECK_SAVE_OFFSET(RogueProgress, daycarePokemon, 3248);  /* DAYCARE_EXCHANGE FOUR_SAVE_BLOCKS */
CHECK_SAVE_OFFSET(RogueProgress, dynamicUniquePokemon, 3440);
CHECK_SAVE_OFFSET(RogueProgress, difficultyConfig, 4348);
#undef CHECK_SAVE_OFFSET

STATIC_ASSERT(sizeof(struct SaveBlockPlayer) <= SAVE_PLAYER_BYTES, PlayerCapacity);
STATIC_ASSERT(sizeof(struct SaveBlockWorld) <= SAVE_WORLD_BYTES, WorldCapacity);
STATIC_ASSERT(sizeof(struct SaveBlockPc) <= SAVE_PC_BYTES, PcCapacity);
STATIC_ASSERT(sizeof(struct SaveBlockRogue) <= SAVE_ROGUE_BYTES, RogueCapacity);
STATIC_ASSERT(offsetof(struct SaveBlockPc, currentBox) < SECTOR_DATA_SIZE, CurrentBoxInFirstSector);  /* FLASH_RECOVERY FOUR_SAVE_BLOCKS */

u16 gLastWrittenSector;
u32 gLastSaveCounter;
u16 gLastKnownGoodSector;
u32 gDamagedSaveSectors;
u32 gSaveCounter;
u16 gIncrementalSectorId;
u16 gSaveFileStatus;
void (*gGameContinueCallback)(void);
struct SaveSectorLocation gRamSaveSectorLocations[NUM_SECTORS_PER_SLOT];
u16 gSaveAttemptStatus;

EWRAM_DATA struct SaveSector gSaveDataBuffer = {0}; // Buffer used for reading/writing sectors

void ClearSaveData(void)
{
    u16 i;

    // Clear the full save two sectors at a time
    for (i = 0; i < SECTORS_COUNT / 2; i++)
    {
        EraseFlashSector(i);
        EraseFlashSector(i + SECTORS_COUNT / 2);
    }
}

void Save_ResetSaveCounters(void)
{
    gSaveCounter = 0;
    gLastWrittenSector = 0;
    gDamagedSaveSectors = 0;
}

static bool32 SetDamagedSectorBits(u8 op, u8 sectorId)
{
    bool32 retVal = FALSE;

    switch (op)
    {
    case ENABLE:
        gDamagedSaveSectors |= (1u << sectorId);
        break;
    case DISABLE:
        gDamagedSaveSectors &= ~(1u << sectorId);
        break;
    case CHECK: // unused
        if (gDamagedSaveSectors & (1u << sectorId))
            retVal = TRUE;
        break;
    }

    return retVal;
}

// Advance rotation and slot together. Keep the last pair for write failure.
static void BeginSlotWrite(void)
{
    gLastKnownGoodSector = gLastWrittenSector;
    gLastSaveCounter = gSaveCounter;
    gLastWrittenSector = (gLastWrittenSector + 1) % NUM_SECTORS_PER_SLOT;  /* FLASH_RECOVERY */
    gSaveCounter++;
    gIncrementalSectorId = 0;
    gDamagedSaveSectors = 0;
}

// Always write a complete slot. Mixing a new party with an old hub or run
// would make an otherwise valid quicksave inconsistent.
static void WriteSaveSlot(const struct SaveSectorLocation *locations)
{
    u16 i;
    BeginSlotWrite();

    for (i = 0; i < NUM_SECTORS_PER_SLOT; ++i)  /* FLASH_RECOVERY */
        HandleWriteSector(i, locations);

    if (gDamagedSaveSectors)
    {
        gLastWrittenSector = gLastKnownGoodSector;
        gSaveCounter = gLastSaveCounter;
    }
}

// Both the ordinary writer and the incremental link writer commit exactly
// this format. Zero-fill the last chunk of each region, including a chunk
// reserved entirely for future growth. Never read beyond the source object.
static void PrepareSaveSector(u16 id, const struct SaveSectorLocation *locations)
{
    struct SaveSector *sector = &gSaveDataBuffer;
    memset(sector->data, 0, SECTOR_DATA_SIZE);  /* FLASH_RECOVERY */
    if (locations[id].size != 0)
        memcpy(sector->data, locations[id].data, locations[id].size);
    sector->id = id;
    sector->signature = SECTOR_SIGNATURE;
    sector->counter = gSaveCounter;
    sector->checksum = CalculateChecksum(sector->data, SECTOR_DATA_SIZE);
}

static u8 HandleWriteSector(u16 id, const struct SaveSectorLocation *locations)
{
    PrepareSaveSector(id, locations);
    return TryWriteSector(CurrentWriteSector(id), gSaveDataBuffer.data);
}

static u8 HandleWriteSectorNBytes(u8 sectorId, u8 *data, u16 size)
{
    u16 i;
    struct SaveSector *sector = &gSaveDataBuffer;

    // Clear temp save sector
    for (i = 0; i < SECTOR_SIZE; i++)
        ((u8 *)sector)[i] = 0;

    sector->signature = SECTOR_SIGNATURE;

    // Copy data to temp buffer for writing
    for (i = 0; i < size; i++)
        sector->data[i] = data[i];

    // Hall of Fame sectors store the checksum in the ID field.  [FLASH_RECOVERY]
    sector->id = CalculateChecksum(data, size);
    return TryWriteSector(sectorId, sector->data);
}

static u8 TryWriteSector(u8 sector, u8 *data)
{
    if (ProgramFlashSectorAndVerify(sector, data)) // is damaged?
    {
        // Failed
        SetDamagedSectorBits(ENABLE, sector);
        return SAVE_STATUS_ERROR;
    }
    else
    {
        // Succeeded
        SetDamagedSectorBits(DISABLE, sector);
        return SAVE_STATUS_OK;
    }
}

static u8 HandleWriteIncrementalSector(u16 numSectors, const struct SaveSectorLocation *locations)
{
    u8 status;

    if (gIncrementalSectorId < numSectors - 1)
    {
        status = SAVE_STATUS_OK;
        HandleWriteSector(gIncrementalSectorId, locations);
        gIncrementalSectorId++;
        if (gDamagedSaveSectors)
        {
            status = SAVE_STATUS_ERROR;
            gLastWrittenSector = gLastKnownGoodSector;
            gSaveCounter = gLastSaveCounter;
        }
    }
    else
    {
        // Exceeded max sector, finished
        status = SAVE_STATUS_ERROR;
    }

    return status;
}

static u8 HandleReplaceSectorAndVerify(u16 sectorId, const struct SaveSectorLocation *locations)
{
    u8 status = SAVE_STATUS_OK;

    HandleReplaceSector(sectorId - 1, locations);

    if (gDamagedSaveSectors)
    {
        status = SAVE_STATUS_ERROR;
        gLastWrittenSector = gLastKnownGoodSector;
        gSaveCounter = gLastSaveCounter;
    }
    return status;
}

// Similar to HandleWriteSector, but fully erases the sector first, and skips writing the first signature byte
static u8 HandleReplaceSector(u16 sectorId, const struct SaveSectorLocation *locations)
{
    u16 i;
    u16 sector = CurrentWriteSector(sectorId);
    u8 status;

    PrepareSaveSector(sectorId, locations);

    // Erase old save data
    EraseFlashSector(sector);

    status = SAVE_STATUS_OK;

    // Write new save data up to signature field
    for (i = 0; i < SECTOR_SIGNATURE_OFFSET; i++)
    {
        if (ProgramFlashByte(sector, i, ((u8 *)&gSaveDataBuffer)[i]))
        {
            status = SAVE_STATUS_ERROR;
            break;
        }
    }

    if (status == SAVE_STATUS_ERROR)
    {
        // Writing save data failed
        SetDamagedSectorBits(ENABLE, sector);
        return SAVE_STATUS_ERROR;
    }
    else
    {
        // Writing save data succeeded, write signature and counter
        status = SAVE_STATUS_OK;

        // Write signature (skipping the first byte) and counter fields.
        // The byte of signature that is skipped is instead written by CopySectorSignatureByte  [FLASH_RECOVERY]
        for (i = 0; i < SECTOR_SIZE - (SECTOR_SIGNATURE_OFFSET + 1); i++)
        {
            if (ProgramFlashByte(sector, SECTOR_SIGNATURE_OFFSET + 1 + i, ((u8 *)&gSaveDataBuffer)[SECTOR_SIGNATURE_OFFSET + 1 + i]))
            {
                status = SAVE_STATUS_ERROR;
                break;
            }
        }

        if (status == SAVE_STATUS_ERROR)
        {
            // Writing signature/counter failed
            SetDamagedSectorBits(ENABLE, sector);
            return SAVE_STATUS_ERROR;
        }
        else
        {
            // Succeeded
            SetDamagedSectorBits(DISABLE, sector);
            return SAVE_STATUS_OK;
        }
    }
}


static u8 CopySectorSignatureByte(u16 sectorId, const struct SaveSectorLocation *locations)
{
    u16 sector = CurrentWriteSector(sectorId - 1);

    // Copy just the first byte of the signature field from the read/write buffer
    if (ProgramFlashByte(sector, SECTOR_SIGNATURE_OFFSET, ((u8 *)&gSaveDataBuffer)[SECTOR_SIGNATURE_OFFSET]))  /* FLASH_RECOVERY */
    {
        // Sector is damaged, so enable the bit in gDamagedSaveSectors and restore the last written sector and save counter.
        SetDamagedSectorBits(ENABLE, sector);
        gLastWrittenSector = gLastKnownGoodSector;
        gSaveCounter = gLastSaveCounter;
        return SAVE_STATUS_ERROR;
    }
    else
    {
        // Succeeded
        SetDamagedSectorBits(DISABLE, sector);
        return SAVE_STATUS_OK;
    }
}

// Inspect without modifying game data first. Only the selected complete slot
// is read again with copy=TRUE. An interrupted write can leave a mixture of
// two generations whose individual checksums all pass. Require one counter,
// the correct physical slot, and exactly one of each logical sector ID.
static u8 InspectSaveSlot(u8 slot, const struct SaveSectorLocation *locations, u32 *counter, bool8 copy)  /* FLASH_RECOVERY */
{
    u32 seen = 0;
    u16 i;
    struct SaveSector *sector = &gSaveDataBuffer;

    for (i = 0; i < NUM_SECTORS_PER_SLOT; ++i)
    {
        u16 id;
        ReadFlashSector(PhysicalSector(slot, i), sector);
        if (sector->signature != SECTOR_SIGNATURE)  /* FLASH_RECOVERY */
            continue;

        id = sector->id;
        // Reject corrupt IDs before indexing locations or shifting a bit.
        if (id >= NUM_SECTORS_PER_SLOT || (seen & (1u << id)))
            return SAVE_STATUS_ERROR;
        if (!seen && !copy)
            *counter = sector->counter;
        if (sector->counter != *counter || sector->counter % NUM_SAVE_SLOTS != slot)
            return SAVE_STATUS_ERROR;
        if (sector->checksum != CalculateChecksum(sector->data, SECTOR_DATA_SIZE)  /* FLASH_RECOVERY */
            || !SaveBlockRogue_IsSectorValid(id, sector->data))  /* FOUR_SAVE_BLOCKS */
            return SAVE_STATUS_ERROR;

        // Validate counts before selecting a slot, so a valid backup can
        // still win even when a malformed count has a matching checksum.
        if (id == SAVE_PC_FIRST && sector->data[offsetof(struct SaveBlockPc, currentBox)] >= TOTAL_BOXES_COUNT)  /* PC_BOX_EXPANSION FOUR_SAVE_BLOCKS */
            return SAVE_STATUS_ERROR;
        if (id == SAVE_WORLD_FIRST + offsetof(struct SaveBlockWorld, playerPartyCount) / SECTOR_DATA_SIZE
            && sector->data[offsetof(struct SaveBlockWorld, playerPartyCount) % SECTOR_DATA_SIZE] > PARTY_SIZE)
            return SAVE_STATUS_ERROR;

        seen |= 1u << id;
        if (copy)
        {
            if (id == SAVE_PLAYER_FIRST)
                gLastWrittenSector = i;
            if (locations[id].size != 0)
                memcpy(locations[id].data, sector->data, locations[id].size);
        }
    }

    if (!seen)
        return SAVE_STATUS_EMPTY;
    return seen == (1u << NUM_SECTORS_PER_SLOT) - 1 ? SAVE_STATUS_OK : SAVE_STATUS_ERROR;  /* FLASH_RECOVERY */
}

static u8 TryLoadSaveSlot(const struct SaveSectorLocation *locations)
{
    u8 status;
    status = GetSaveValidStatus(locations);

    // In this API ERROR means one slot failed but a verified backup exists.
    // CORRUPT and EMPTY mean that no slot may be unpacked.
    if (status == SAVE_STATUS_OK || status == SAVE_STATUS_ERROR)
    {
        if (InspectSaveSlot(gSaveCounter % NUM_SAVE_SLOTS, locations, &gSaveCounter, TRUE) != SAVE_STATUS_OK)
            return SAVE_STATUS_CORRUPT;
    }
    return status;
}

static u8 GetSaveValidStatus(const struct SaveSectorLocation *locations)
{
    u32 saveSlot1Counter = 0;
    u32 saveSlot2Counter = 0;
    u8 saveSlot1Status = InspectSaveSlot(0, locations, &saveSlot1Counter, FALSE);
    u8 saveSlot2Status = InspectSaveSlot(1, locations, &saveSlot2Counter, FALSE);

    if (saveSlot1Status == SAVE_STATUS_OK && saveSlot2Status == SAVE_STATUS_OK)
    {
        // Unsigned distance treats zero as newer than UINT32_MAX after wrap.
        gSaveCounter = (saveSlot1Counter - saveSlot2Counter < 0x80000000u)
            ? saveSlot1Counter : saveSlot2Counter;
        return SAVE_STATUS_OK;
    }

    // One or both save slots are not OK

    if (saveSlot1Status == SAVE_STATUS_OK)
    {
        gSaveCounter = saveSlot1Counter;
        if (saveSlot2Status == SAVE_STATUS_ERROR)
            return SAVE_STATUS_ERROR; // Slot 2 errored
        return SAVE_STATUS_OK; // Slot 1 is OK, slot 2 is empty
    }

    if (saveSlot2Status == SAVE_STATUS_OK)
    {
        gSaveCounter = saveSlot2Counter;
        if (saveSlot1Status == SAVE_STATUS_ERROR)
            return SAVE_STATUS_ERROR; // Slot 1 errored
        return SAVE_STATUS_OK; // Slot 2 is OK, slot 1 is empty
    }

    // Neither slot is OK, check if both are empty
    if (saveSlot1Status == SAVE_STATUS_EMPTY
     && saveSlot2Status == SAVE_STATUS_EMPTY)
    {
        gSaveCounter = 0;
        gLastWrittenSector = 0;
        return SAVE_STATUS_EMPTY;
    }

    // Both slots errored
    gSaveCounter = 0;
    gLastWrittenSector = 0;
    return SAVE_STATUS_CORRUPT;
}

static u8 TryLoadSaveSector(u8 sectorId, u8 *data, u16 size)
{
    u16 i;
    struct SaveSector *sector = &gSaveDataBuffer;
    ReadFlashSector(sectorId, sector);
    if (sector->signature == SECTOR_SIGNATURE)
    {
        u16 checksum = CalculateChecksum(sector->data, size);
        if (sector->id == checksum)
        {
            // Signature and checksum are correct, copy data
            for (i = 0; i < size; i++)
                data[i] = sector->data[i];
            return SAVE_STATUS_OK;
        }
        else
        {
            // Incorrect checksum
            return SAVE_STATUS_CORRUPT;
        }
    }
    else
    {
        // Incorrect signature value
        return SAVE_STATUS_EMPTY;
    }
}

// Return value always ignored
static bool8 ReadFlashSector(u8 sectorId, struct SaveSector *sector)
{
    ReadFlash(sectorId, 0, sector->data, SECTOR_SIZE);
    return TRUE;
}

static u16 CalculateChecksum(void *data, u16 size)
{
    u16 i;
    u32 checksum = 0;

    for (i = 0; i < (size / 4); i++)
    {
        checksum += *((u32 *)data);
        data += sizeof(u32);
    }

    return ((checksum >> 16) + checksum);
}

// Assign only existing bytes. In particular a reserved sector with no
// payload must not point beyond the end of its EWRAM allocation. The writer
// zeroes every unused byte and checksums all 4,084 bytes, even an empty chunk.
static void MapSaveRegion(u16 first, u16 count, void *data, u32 remaining)
{
    u8 *cursor = data;
    u16 i;
    for (i = 0; i < count; ++i)
    {
        struct SaveSectorLocation *chunk = &gRamSaveSectorLocations[first + i];
        chunk->size = min(remaining, SECTOR_DATA_SIZE);  /* FLASH_RECOVERY */
        chunk->data = cursor;
        cursor += chunk->size;
        remaining -= chunk->size;
    }
}

static void UpdateSaveAddresses(void)
{
    MapSaveRegion(SAVE_PLAYER_FIRST, SAVE_PLAYER_SECTORS, gSaveBlockPlayerPtr, sizeof(*gSaveBlockPlayerPtr));  /* FOUR_SAVE_BLOCKS */
    MapSaveRegion(SAVE_WORLD_FIRST, SAVE_WORLD_SECTORS, gSaveBlockWorldPtr, sizeof(*gSaveBlockWorldPtr));
    MapSaveRegion(SAVE_PC_FIRST, SAVE_PC_SECTORS, gSaveBlockPcPtr, sizeof(*gSaveBlockPcPtr));
    MapSaveRegion(SAVE_ROGUE_FIRST, SAVE_ROGUE_SECTORS, &gSaveBlockRogue, sizeof(gSaveBlockRogue));
}

u8 HandleSavingData(u8 saveType)
{
    u8 i;
    u32 *backupVar = gTrainerHillVBlankCounter;
    u8 *tempAddr;

    gTrainerHillVBlankCounter = NULL;
    UpdateSaveAddresses();
    switch (saveType)
    {
    case SAVE_HALL_OF_FAME_ERASE_BEFORE:
        // Never erase the slot extensions adjacent to the Hall of Fame
        // before overwriting HOF.
        for (i = SECTOR_ID_HOF_1; i <= SECTOR_ID_HOF_2; i++)
            EraseFlashSector(i);
        // fallthrough
    case SAVE_HALL_OF_FAME:
        if (GetGameStat(GAME_STAT_ENTERED_HOF) < 999)
            IncrementGameStat(GAME_STAT_ENTERED_HOF);

        // Write the full save slot first
        CopyPartyAndObjectsToSave();
        SaveBlockRogue_FormatForWriting();  /* FOUR_SAVE_BLOCKS */
        WriteSaveSlot(gRamSaveSectorLocations);

        // Save the Hall of Fame
        tempAddr = gDecompressionBuffer;
        HandleWriteSectorNBytes(SECTOR_ID_HOF_1, tempAddr, SECTOR_DATA_SIZE);
        HandleWriteSectorNBytes(SECTOR_ID_HOF_2, tempAddr + SECTOR_DATA_SIZE, SECTOR_DATA_SIZE);
        break;
    // A Rogue save also needs the run and hub data in the PC sectors.
    // A partial link save would mix current party data with a stale run.
    case SAVE_LINK:
    case SAVE_EREADER:
    case SAVE_NORMAL:
    default:
        CopyPartyAndObjectsToSave();
        SaveBlockRogue_FormatForWriting();
        WriteSaveSlot(gRamSaveSectorLocations);
        break;
    case SAVE_OVERWRITE_DIFFERENT_FILE:
        // Erase Hall of Fame
        for (i = SECTOR_ID_HOF_1; i <= SECTOR_ID_HOF_2; i++)
            EraseFlashSector(i);

        // Overwrite save slot
        CopyPartyAndObjectsToSave();
        SaveBlockRogue_FormatForWriting();  /* FOUR_SAVE_BLOCKS */
        WriteSaveSlot(gRamSaveSectorLocations);
        break;
    }

    gTrainerHillVBlankCounter = backupVar;
    return 0;
}

u8 TrySavingData(u8 saveType)
{
    if (gFlashMemoryPresent != TRUE)
    {
        gSaveAttemptStatus = SAVE_STATUS_ERROR;
        return SAVE_STATUS_ERROR;
    }

    HandleSavingData(saveType);
    if (!gDamagedSaveSectors)
    {
        gSaveAttemptStatus = SAVE_STATUS_OK;
        return SAVE_STATUS_OK;
    }
    else
    {
        DoSaveFailedScreen(saveType);
        gSaveAttemptStatus = SAVE_STATUS_ERROR;
        return SAVE_STATUS_ERROR;
    }
}

bool8 LinkFullSave_Init(void)
{
    if (gFlashMemoryPresent != TRUE)
        return TRUE;
    UpdateSaveAddresses();
    CopyPartyAndObjectsToSave();
    SaveBlockRogue_FormatForWriting();  /* FOUR_SAVE_BLOCKS */
    BeginSlotWrite();
    return FALSE;
}

bool8 LinkFullSave_WriteSector(void)
{
    u8 status = HandleWriteIncrementalSector(NUM_SECTORS_PER_SLOT, gRamSaveSectorLocations);
    if (gDamagedSaveSectors)
        DoSaveFailedScreen(SAVE_NORMAL);

    // In this case "error" either means that an actual error was encountered
    // or that the given max sector has been reached (meaning it has finished successfully).
    // If there was an actual error the save failed screen above will also be shown.
    if (status == SAVE_STATUS_ERROR)
        return TRUE;
    else
        return FALSE;
}

bool8 LinkFullSave_ReplaceLastSector(void)
{
    HandleReplaceSectorAndVerify(NUM_SECTORS_PER_SLOT, gRamSaveSectorLocations);
    if (gDamagedSaveSectors)
        DoSaveFailedScreen(SAVE_NORMAL);
    return FALSE;
}

bool8 LinkFullSave_SetLastSectorSignature(void)
{
    CopySectorSignatureByte(NUM_SECTORS_PER_SLOT, gRamSaveSectorLocations);
    if (gDamagedSaveSectors)
        DoSaveFailedScreen(SAVE_NORMAL);
    return FALSE;
}

// Existing link tasks use these two entry points. Reuse the full incremental
// writer so the previous slot survives an interruption at any stage.
bool8 BeginIncrementalSave(void)  /* FLASH_RECOVERY */
{
    return LinkFullSave_Init();
}

bool8 ContinueIncrementalSave(void)  /* FLASH_RECOVERY */
{
    if (!gFlashMemoryPresent)
        return TRUE;
    if (!LinkFullSave_WriteSector())
        return FALSE;
    LinkFullSave_ReplaceLastSector();
    LinkFullSave_SetLastSectorSignature();
    return TRUE;
}

u8 LoadGameSave(u8 saveType)
{
    u8 status;

    if (gFlashMemoryPresent != TRUE)
    {
        gSaveFileStatus = SAVE_STATUS_NO_FLASH;
        return SAVE_STATUS_ERROR;
    }

    UpdateSaveAddresses();
    switch (saveType)
    {
    case SAVE_NORMAL:
    default:
        status = TryLoadSaveSlot(gRamSaveSectorLocations);
        if (status == SAVE_STATUS_OK || status == SAVE_STATUS_ERROR)
        {
            if (!SaveBlockRogue_FormatForReading())  /* FOUR_SAVE_BLOCKS */
                status = SAVE_STATUS_CORRUPT;
            else
            {
                CopyPartyAndObjectsFromSave();
                SaveBlockRogue_OnSaveLoaded();
            }
        }
        gSaveFileStatus = status;
        gGameContinueCallback = 0;
        break;
    case SAVE_HALL_OF_FAME:
        status = TryLoadSaveSector(SECTOR_ID_HOF_1, gDecompressionBuffer, SECTOR_DATA_SIZE);
        if (status == SAVE_STATUS_OK)
            status = TryLoadSaveSector(SECTOR_ID_HOF_2, &gDecompressionBuffer[SECTOR_DATA_SIZE], SECTOR_DATA_SIZE);
        break;
    }

    return status;
}

#define tState         data[0]
#define tTimer         data[1]
#define tInBattleTower data[2]

// Frame-by-frame version of a full save for link tasks.
void Task_LinkFullSave(u8 taskId)
{
    s16 *data = gTasks[taskId].data;

    switch (tState)
    {
    case 0:
        gSoftResetDisabled = TRUE;
        tState = 1;
        break;
    case 1:
        SetLinkStandbyCallback();
        tState = 2;
        break;
    case 2:
        if (IsLinkTaskFinished())
        {
            if (!tInBattleTower)
                SaveMapView();
            tState = 3;
        }
        break;
    case 3:
        if (!tInBattleTower)
            SetContinueGameWarpStatusToDynamicWarp();
        LinkFullSave_Init();
        tState = 4;
        break;
    case 4:
        if (++tTimer == 5)
        {
            tTimer = 0;
            tState = 5;
        }
        break;
    case 5:
        if (LinkFullSave_WriteSector())
            tState = 6;
        else
            tState = 4; // Not finished, delay again
        break;
    case 6:
        LinkFullSave_ReplaceLastSector();
        tState = 7;
        break;
    case 7:
        if (!tInBattleTower)
            ClearContinueGameWarpStatus2();
        SetLinkStandbyCallback();
        tState = 8;
        break;
    case 8:
        if (IsLinkTaskFinished())
        {
            LinkFullSave_SetLastSectorSignature();
            tState = 9;
        }
        break;
    case 9:
        SetLinkStandbyCallback();
        tState = 10;
        break;
    case 10:
        if (IsLinkTaskFinished())
            tState++;
        break;
    case 11:
        if (++tTimer > 5)
        {
            gSoftResetDisabled = FALSE;
            DestroyTask(taskId);
        }
        break;
    }
}
