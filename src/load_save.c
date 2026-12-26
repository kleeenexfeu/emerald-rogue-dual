#include "global.h"
#include "malloc.h"
#include "item.h"
#include "load_save.h"
#include "main.h"
#include "overworld.h"
#include "pokemon.h"
#include "pokemon_storage_system.h"
#include "random.h"
#include "save_location.h"
#include "trainer_hill.h"
#include "gba/flash_internal.h"
#include "decoration_inventory.h"
#include "agb_flash.h"
#include "event_data.h"
#include "constants/event_objects.h"

#include "rogue_controller.h"
#include "rogue_save.h"

static void ApplyNewEncryptionKeyToAllEncryptedData(u32 encryptionKey);  /* FOUR_SAVE_BLOCKS */

struct LoadedSaveData
{
    struct ItemSlot items[BAG_ITEM_CAPACITY];
};

// One allocation per save region. PC and Rogue data never alias each other.
EWRAM_DATA struct SaveBlockPlayer gSaveBlockPlayer = {0};
EWRAM_DATA struct SaveBlockWorld gSaveBlockWorld = {0};
EWRAM_DATA struct SaveBlockPc gSaveBlockPc = {0};
EWRAM_DATA struct SaveBlockRogue gSaveBlockRogue = {0};

EWRAM_DATA struct LoadedSaveData gLoadedSaveData = {0};
EWRAM_DATA u32 gLastEncryptionKey = 0;

// IWRAM common
bool32 gFlashMemoryPresent;
struct SaveBlockWorld *gSaveBlockWorldPtr;
struct SaveBlockPlayer *gSaveBlockPlayerPtr;
struct SaveBlockPc *gSaveBlockPcPtr;
struct RogueProgress *gRogueProgressPtr;

// code
void CheckForFlashMemory(void)
{
    if (!IdentifyFlash())
    {
        gFlashMemoryPresent = TRUE;
        InitFlashTimer();
    }
    else
    {
        gFlashMemoryPresent = FALSE;
    }
}

void ClearSaveBlockPlayer(void)  /* FOUR_SAVE_BLOCKS */
{
    CpuFill16(0, &gSaveBlockPlayer, sizeof(struct SaveBlockPlayer));
}

void ClearSaveBlockWorld(void)  /* FOUR_SAVE_BLOCKS */
{
    CpuFill16(0, &gSaveBlockWorld, sizeof(struct SaveBlockWorld));
}

// Fixed EWRAM addresses. Keep pointer indirection for the Assistant interface.
void InitSavePointers(void)  /* FOUR_SAVE_BLOCKS */
{
    gSaveBlockPlayerPtr = &gSaveBlockPlayer;
    gSaveBlockWorldPtr = &gSaveBlockWorld;
    gSaveBlockPcPtr = &gSaveBlockPc;
    SaveBlockRogue_UpdatePointers();

    SetDecorationInventoriesPointers();
}

void ResetHeapAndRefreshSavePointers(void)  /* FOUR_SAVE_BLOCKS */
{
    void *vblankCB, *hblankCB;
    u32 encryptionKey;

    // save interrupt functions and turn them off
    vblankCB = gMain.vblankCallback;
    hblankCB = gMain.hblankCallback;
    gMain.vblankCallback = NULL;
    gMain.hblankCallback = NULL;
    gTrainerHillVBlankCounter = NULL;

    UpdateBagItemsPointers();
    SaveBlockRogue_UpdatePointers();

    InitHeap(gHeap, HEAP_SIZE);

    // restore interrupt functions
    gMain.hblankCallback = hblankCB;
    gMain.vblankCallback = vblankCB;

    encryptionKey = 0; // This fork keeps the save data unencrypted.
    ApplyNewEncryptionKeyToAllEncryptedData(encryptionKey);
    gSaveBlockPlayerPtr->encryptionKey = encryptionKey;  /* FOUR_SAVE_BLOCKS */
}

u32 UseContinueGameWarp(void)
{
    return gSaveBlockPlayerPtr->specialSaveWarpFlags & CONTINUE_GAME_WARP;
}

void ClearContinueGameWarpStatus(void)
{
    gSaveBlockPlayerPtr->specialSaveWarpFlags &= ~CONTINUE_GAME_WARP;
}

void SetContinueGameWarpStatus(void)
{
    gSaveBlockPlayerPtr->specialSaveWarpFlags |= CONTINUE_GAME_WARP;
}

void SetContinueGameWarpStatusToDynamicWarp(void)
{
    SetContinueGameWarpToDynamicWarp(0);
    gSaveBlockPlayerPtr->specialSaveWarpFlags |= CONTINUE_GAME_WARP;
}

void ClearContinueGameWarpStatus2(void)
{
    gSaveBlockPlayerPtr->specialSaveWarpFlags &= ~CONTINUE_GAME_WARP;  /* FOUR_SAVE_BLOCKS */
}

void SavePlayerParty(void)
{
    int i;

    gSaveBlockWorldPtr->playerPartyCount = gPlayerPartyCount;

    for (i = 0; i < PARTY_SIZE; i++)
        gSaveBlockWorldPtr->playerParty[i] = gPlayerParty[i];
}

void LoadPlayerParty(void)
{
    int i;

    gPlayerPartyCount = gSaveBlockWorldPtr->playerPartyCount;

    for (i = 0; i < PARTY_SIZE; i++)
        gPlayerParty[i] = gSaveBlockWorldPtr->playerParty[i];
}

void SaveObjectEvents(void)
{
    int i;

    for (i = 0; i < OBJECT_EVENTS_COUNT; i++)
    {
        gSaveBlockWorldPtr->objectEvents[i] = gObjectEvents[i];  /* FOUR_SAVE_BLOCKS */

        if(Rogue_IsObjectEventExcludedFromSave(&gSaveBlockWorldPtr->objectEvents[i]))
            gSaveBlockWorldPtr->objectEvents[i].active = FALSE;
    }
}

void LoadObjectEvents(void)
{
    int i;

    for (i = 0; i < OBJECT_EVENTS_COUNT; i++)
    {
        gObjectEvents[i] = gSaveBlockWorldPtr->objectEvents[i];

        if(Rogue_IsObjectEventExcludedFromSave(&gObjectEvents[i]))
            gObjectEvents[i].active = FALSE;
    }
}

void CopyPartyAndObjectsToSave(void)
{
    SavePlayerParty();
    SaveObjectEvents();
}

void CopyPartyAndObjectsFromSave(void)
{
    LoadPlayerParty();
    LoadObjectEvents();
}

void LoadPlayerBag(void)
{
    int i;

    // load bag items.
    for (i = 0; i < BAG_ITEM_CAPACITY; i++)
        gLoadedSaveData.items[i] = gSaveBlockWorldPtr->bagPockets[i];  /* FOUR_SAVE_BLOCKS */



    gLastEncryptionKey = gSaveBlockPlayerPtr->encryptionKey;
}

void SavePlayerBag(void)
{
    int i;
    u32 encryptionKeyBackup;

    // save player items.
    for (i = 0; i < BAG_ITEM_CAPACITY; i++)
        gSaveBlockWorldPtr->bagPockets[i] = gLoadedSaveData.items[i];



    encryptionKeyBackup = gSaveBlockPlayerPtr->encryptionKey;
    gSaveBlockPlayerPtr->encryptionKey = gLastEncryptionKey;
    ApplyNewEncryptionKeyToBagItems(encryptionKeyBackup);
    gSaveBlockPlayerPtr->encryptionKey = encryptionKeyBackup; // updated twice?
}

void ApplyNewEncryptionKeyToHword(u16 *hWord, u32 newKey)  /* FOUR_SAVE_BLOCKS */
{
    *hWord ^= gSaveBlockPlayerPtr->encryptionKey;
    *hWord ^= newKey;
}

void ApplyNewEncryptionKeyToWord(u32 *word, u32 newKey)  /* FOUR_SAVE_BLOCKS */
{
    *word ^= gSaveBlockPlayerPtr->encryptionKey;
    *word ^= newKey;
}

static void ApplyNewEncryptionKeyToAllEncryptedData(u32 encryptionKey)
{
    ApplyNewEncryptionKeyToGameStats(encryptionKey);
    ApplyNewEncryptionKeyToBagItems_(encryptionKey);
    ApplyNewEncryptionKeyToWord(&gSaveBlockWorldPtr->money, encryptionKey);
    //ApplyNewEncryptionKeyToHword(&gSaveBlockWorldPtr->coins, encryptionKey);
}
