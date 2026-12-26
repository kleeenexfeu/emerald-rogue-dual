#include "global.h"
#include "constants/items.h"
#include "constants/layouts.h"

#include "berry.h"
#include "load_save.h"
#include "item.h"
#include "malloc.h"
#include "money.h"
#include "play_time.h"
#include "random.h"

#include "rogue_adventurepaths.h"
#include "rogue_assistant.h"
#include "rogue_charms.h"
#include "rogue_controller.h"
#include "rogue_followmon.h"
#include "rogue_multiplayer.h"
#include "rogue_ridemon.h"
#include "rogue_save.h"

#define ROGUE_SAVE_BLOCK_CAPACITY   ((SECTOR_DATA_SIZE)*(SECTOR_ID_PKMN_STORAGE_END - SECTOR_ID_PKMN_STORAGE_START +1) \
                                    - sizeof(struct __UseablePokemonStorage))

                                    // maybe this is better ??
// #define ROGUE_SAVE_BLOCK_CAPACITY   (sizeof(struct PokemonStorage) - sizeof(struct __UseablePokemonStorage))


enum
{
    ROGUE_SAVE_FORMAT_UNKNOWN,
    ROGUE_SAVE_FORMAT_READ,
    ROGUE_SAVE_FORMAT_WRITE,
};

struct SaveBlockStream
{
    void* data;
    size_t offset;
    size_t size;
    u32 encryptionKey;
    bool8 isWriteMode;
};

// Restore states when the player returns to the hub
struct RogueRunRestoreBlock
{
    struct Pokemon playerParty[PARTY_SIZE];
    struct ItemSlot bagItems[BAG_ITEM_CAPACITY];
    struct RogueDaycarePokemon daycarePokemon[DAYCARE_SLOT_COUNT];
    struct RogueDifficultyConfig difficultyConfig;
    u32 money;
    u32 playTime;
};

// For the following assertion, we're trying to account for serialization.
// I don't like that it was done this way, it's hard to keep visibility on what's available as save space.
// TODO : Just have RogueSaveBlock, RogueRunData, and potentially others directly raw saved. We don't really care
// about save compatibility, we'll break it anyway.
// Problem is if I myself release several patches. Then it might be better to keep serialization.
// The solution would be to update the assert automatically to not miss a field or something.
STATIC_ASSERT(
    (sizeof(((struct RogueSaveBlock *)0)->saveVersion)
    + sizeof(((struct RogueSaveBlock *)0)->questStates)
    + sizeof(((struct RogueSaveBlock *)0)->campaignData)

    + sizeof(((struct RogueSaveBlock *)0)->hubMap.areaBuiltFlags)
    + sizeof(((struct RogueSaveBlock *)0)->hubMap.areaCoords)
    + sizeof(((struct RogueSaveBlock *)0)->hubMap.upgradeFlags)
    + sizeof(((struct RogueSaveBlock *)0)->hubMap.homeDecorations)
    + sizeof(((struct RogueSaveBlock *)0)->hubMap.homeStyles)
    + sizeof(((struct RogueSaveBlock *)0)->hubMap.homeWanderingMonSpecies)
    + sizeof(((struct RogueSaveBlock *)0)->hubMap.weatherState)
    + sizeof(((struct RogueSaveBlock *)0)->timeOfDayMinutes)
    + sizeof(((struct RogueSaveBlock *)0)->seasonCounter)
    + sizeof(((struct RogueSaveBlock *)0)->safariMons)
    + sizeof(((struct RogueSaveBlock *)0)->daycarePokemon)
    + sizeof(((struct RogueSaveBlock *)0)->difficultyConfig.toggleBits)
    + sizeof(((struct RogueSaveBlock *)0)->difficultyConfig.rangeValues)
    + sizeof(((struct RogueSaveBlock *)0)->dynamicUniquePokemon)
    + sizeof(((struct RogueSaveBlock *)0)->safariMonCustomIds)
    + sizeof(((struct RogueSaveBlock *)0)->monMasteryFlags)
    + 1 /*isDebug*/
    + sizeof(struct RogueDebugConfig)
    + sizeof(struct RogueDebugConfig) /*twice, just in case*/
    + sizeof(struct RogueRideMonState)
    + sizeof(((struct RogueSaveBlock *)0)->adventureReplay)
    + sizeof(gRngRogueValue)
    + sizeof(struct RogueRunRestoreBlock)
    + sizeof(struct RogueRunData)
    + sizeof(struct RogueAdvPath) 
    + sizeof(struct BoxPokemon) * 30 /*safety net. Idk where it is done, but there's about
    the size of a boxe that is needed in here to check the right value. Maybe because serialization 
    or alignment somewhere else? Idk*/) < ROGUE_SAVE_BLOCK_CAPACITY, RogueSaveBlockSize);

static EWRAM_DATA struct RogueRunRestoreBlock sRunRestoreBlock = {0};

// Kleen | The offset counts bytes already used. Check the end of the next copy against the
// reserved space. The strict comparison also rejects a copy ending exactly on the boundary.
static bool8 UNUSED_RELEASE IsSerializeRangeValid(struct SaveBlockStream* block, size_t size)
{
    void* startAddr = block->data + block->offset;
    void* endAddr = startAddr + size;
    return (size_t)endAddr < (size_t)(block->data + block->size);
}

// Kleen | Saving and loading walk the same byte stream in opposite copy directions. Both
// advance by the same number of bytes, so each field must appear in the same order.
static void SerializeData(struct SaveBlockStream* block, void* ptr, size_t size)
{
    void* addr = block->data + block->offset;
    AGB_ASSERT(IsSerializeRangeValid(block, size));

    if(block->isWriteMode)
        memcpy(addr, ptr, size);
    else
        memcpy(ptr, addr, size);

    block->offset += size;
}

// Kleen | Store the element count before the records. When an older save contains too many
// entries, skip the excess bytes so the next field still starts at the right address.
static void SerializeArray(struct SaveBlockStream* block, void* ptr, size_t elementSize, size_t arraySize)
{
    u16 serializedSize = arraySize;
    SerializeData(block, &serializedSize, sizeof(serializedSize));

    if(serializedSize <= arraySize)
    {
        SerializeData(block, ptr, elementSize * serializedSize);
    }
    else
    {
        // Fire this as a warning but tbh it's probably fine
        // This happens if we reduce an array
        AGB_ASSERT(FALSE);

        // We have more data in the save than we now have capacity for
        SerializeData(block, ptr, elementSize * arraySize); // grab as much as we can
        block->offset += elementSize * (serializedSize - arraySize); // skip over the rest of the data
    }
}

// Kleen | The Rogue data begins immediately after the last PC box. Increasing the box count
// shifts this address and changes how much room remains for Safari and other data.
void RogueSave_UpdatePointers()
{
    void* ptr = &gPokemonStoragePtr->boxes[TOTAL_BOXES_COUNT][0];
    gRogueSaveBlock = (struct RogueSaveBlock*)ptr;
}

void RogueSave_ClearData()
{
    memset(gRogueSaveBlock, 0, sizeof(struct RogueSaveBlock));
}

// Kleen | Follow the calls in order to read the save layout. The Safari records and their
// custom ID list take separate space even though the game shows one Pokemon.
static u16 SerializeRogueBlockInternal(struct SaveBlockStream* stream, struct RogueSaveBlock* saveBlock)
{
    u8 rogueVersion;
    u16 secretId;

    // Serialize header
    //
    SerializeData(stream, &saveBlock->saveVersion, sizeof(saveBlock->saveVersion));

    // Block read/write mode
    SerializeData(stream, &saveBlock->currentBlockFormat, sizeof(saveBlock->currentBlockFormat));

    // Secret ID to ensure this is a valid NEW Rogue save
    secretId = 27615;
    SerializeData(stream, &secretId, sizeof(secretId));

    if(secretId != 27615)
    {
        DebugPrintf("Couldn't load save as missing secret ID (expected 27615, found %d)", secretId);
        return SAVE_VER_ID_UNKNOWN;
    }

    // Serialize data
    //

    rogueVersion = ROGUE_VERSION;
    SerializeData(stream, &rogueVersion, sizeof(rogueVersion)); // todo - should flag if version doesn't match (make sure to handle blank/new saves)

    // Quests
    SerializeArray(stream, saveBlock->questStates, sizeof(saveBlock->questStates[0]), ARRAY_COUNT(saveBlock->questStates));

    // Campaigns
    SerializeArray(stream, saveBlock->campaignData, sizeof(saveBlock->campaignData[0]), ARRAY_COUNT(saveBlock->campaignData));
    
    // Hub progression
    SerializeArray(stream, saveBlock->hubMap.areaBuiltFlags, sizeof(saveBlock->hubMap.areaBuiltFlags[0]), ARRAY_COUNT(saveBlock->hubMap.areaBuiltFlags));
    SerializeArray(stream, saveBlock->hubMap.areaCoords, sizeof(saveBlock->hubMap.areaCoords[0]), ARRAY_COUNT(saveBlock->hubMap.areaCoords));
    SerializeArray(stream, saveBlock->hubMap.upgradeFlags, sizeof(saveBlock->hubMap.upgradeFlags[0]), ARRAY_COUNT(saveBlock->hubMap.upgradeFlags));
    SerializeArray(stream, saveBlock->hubMap.homeDecorations, sizeof(saveBlock->hubMap.homeDecorations[0]), ARRAY_COUNT(saveBlock->hubMap.homeDecorations));
    SerializeArray(stream, saveBlock->hubMap.homeStyles, sizeof(saveBlock->hubMap.homeStyles[0]), ARRAY_COUNT(saveBlock->hubMap.homeStyles));
    SerializeArray(stream, saveBlock->hubMap.homeWanderingMonSpecies, sizeof(saveBlock->hubMap.homeWanderingMonSpecies[0]), ARRAY_COUNT(saveBlock->hubMap.homeWanderingMonSpecies));
    SerializeData(stream, &saveBlock->hubMap.weatherState, sizeof(saveBlock->hubMap.weatherState));

    // Time/Seasons
    SerializeData(stream, &saveBlock->timeOfDayMinutes, sizeof(saveBlock->timeOfDayMinutes));
    SerializeData(stream, &saveBlock->seasonCounter, sizeof(saveBlock->seasonCounter));

    // Safari
    SerializeArray(stream, saveBlock->safariMons, sizeof(saveBlock->safariMons[0]), ARRAY_COUNT(saveBlock->safariMons));

    // Daycare
    SerializeArray(stream, saveBlock->daycarePokemon, sizeof(saveBlock->daycarePokemon[0]), ARRAY_COUNT(saveBlock->daycarePokemon));

    // Difficulty/Adventure Settings
    SerializeArray(stream, saveBlock->difficultyConfig.toggleBits, sizeof(saveBlock->difficultyConfig.toggleBits[0]), ARRAY_COUNT(saveBlock->difficultyConfig.toggleBits));
    SerializeArray(stream, saveBlock->difficultyConfig.rangeValues, sizeof(saveBlock->difficultyConfig.rangeValues[0]), ARRAY_COUNT(saveBlock->difficultyConfig.rangeValues));

    // Dynamic Unique Mons
    SerializeArray(stream, saveBlock->dynamicUniquePokemon, sizeof(saveBlock->dynamicUniquePokemon[0]), ARRAY_COUNT(saveBlock->dynamicUniquePokemon));
    SerializeArray(stream, saveBlock->safariMonCustomIds, sizeof(saveBlock->safariMonCustomIds[0]), ARRAY_COUNT(saveBlock->safariMonCustomIds));

    // Mon Mastery
    SerializeArray(stream, saveBlock->monMasteryFlags, sizeof(saveBlock->monMasteryFlags[0]), ARRAY_COUNT(saveBlock->monMasteryFlags));

    // Serialize debug data
    {
        bool8 isDebug = FALSE;
#ifdef ROGUE_DEBUG
        isDebug = TRUE;
#endif
        SerializeData(stream, &isDebug, sizeof(isDebug));

        if(isDebug)
        {
#ifdef ROGUE_DEBUG
            SerializeArray(stream, gRogueDebug.toggleBits, sizeof(gRogueDebug.toggleBits[0]), ARRAY_COUNT(gRogueDebug.toggleBits));
            SerializeArray(stream, gRogueDebug.rangeValues, sizeof(gRogueDebug.rangeValues[0]), ARRAY_COUNT(gRogueDebug.rangeValues));
#else
            struct RogueDebugConfig throwaway;

            SerializeArray(stream, throwaway.toggleBits, sizeof(throwaway.toggleBits[0]), ARRAY_COUNT(throwaway.toggleBits));
            SerializeArray(stream, throwaway.rangeValues, sizeof(throwaway.rangeValues[0]), ARRAY_COUNT(throwaway.rangeValues));
#endif
        }
    }

    {
        struct RogueRideMonState* rideState = Rogue_GetPlayerRideMonStatePtr();
        SerializeData(stream, rideState, sizeof(struct RogueRideMonState));
    }

    // Data below here should be wiped each patch
    //

    // Adventure Replay
    SerializeArray(stream, saveBlock->adventureReplay, sizeof(saveBlock->adventureReplay[0]), ARRAY_COUNT(saveBlock->adventureReplay));

    // Run Data
    // Don't need to worry about versioning these, as it's not valid to patch midway through a run
    SerializeData(stream, &gRngRogueValue, sizeof(gRngRogueValue));

    // For development it's easier to keep the restore block first, as it's not as likely to change as the run data
    SerializeData(stream, &sRunRestoreBlock, sizeof(sRunRestoreBlock));
    SerializeData(stream, &gRogueRun, sizeof(gRogueRun));

    SerializeData(stream, &gRogueAdvPath.currentRoomParams, sizeof(gRogueAdvPath.currentRoomParams));
    SerializeData(stream, &gRogueAdvPath.currentRoomType, sizeof(gRogueAdvPath.currentRoomType));

    return saveBlock->saveVersion;
}

// Kleen | The stream size is the byte budget for the serialized data. Array length prefixes
// also use that budget, so adding up the raw records alone underestimates the space needed.
static u16 SerializeRogueBlock(bool8 inWriteMode)
{
    u16 saveVersion;
    struct RogueSaveBlock blockCopy;
    struct SaveBlockStream stream;

    //blockCopy = Alloc(sizeof(struct RogueSaveBlock));
    //AGB_ASSERT(blockCopy != NULL);

    if(inWriteMode)
    {
        // Write directly from the copy into the save ptr
        memcpy(&blockCopy, gRogueSaveBlock, sizeof(struct RogueSaveBlock));

        stream.data = gRogueSaveBlock;
        stream.size = ROGUE_SAVE_BLOCK_CAPACITY;
        stream.encryptionKey = 0;
        stream.offset = 0;
        stream.isWriteMode = TRUE; // write to above

        saveVersion = SerializeRogueBlockInternal(&stream, &blockCopy);
        DebugPrintf("RogueBlock WRITE (offset: %d, free: %d, size: %d)", stream.offset, (stream.size - stream.offset), stream.size);
    }
    else
    {
        // Write directly into the copy into from save ptr
        // then stomp back ontop of the save ptr to be safely used elsewhere
        memset(&blockCopy, 0, sizeof(struct RogueSaveBlock));

        stream.data = gRogueSaveBlock;
        stream.size = ROGUE_SAVE_BLOCK_CAPACITY;
        stream.encryptionKey = 0;
        stream.offset = 0;
        stream.isWriteMode = FALSE; // read from above

        saveVersion = SerializeRogueBlockInternal(&stream, &blockCopy);
        DebugPrintf("RogueBlock READ (offset: %d, free: %d, size: %d)", stream.offset, (stream.size - stream.offset), stream.size);

        memcpy(gRogueSaveBlock, &blockCopy, sizeof(struct RogueSaveBlock));
    }

    //Free(blockCopy);
    return saveVersion;
}

void RogueSave_FormatForWriting()
{
    if(gRogueSaveBlock->currentBlockFormat != ROGUE_SAVE_FORMAT_WRITE)
    {
        gRogueSaveBlock->saveVersion = ROGUE_SAVE_VERSION;
        gRogueSaveBlock->currentBlockFormat = ROGUE_SAVE_FORMAT_WRITE;

        SerializeRogueBlock(TRUE);
    }
}

void RogueSave_FormatForReading()
{
    if(gRogueSaveBlock->currentBlockFormat != ROGUE_SAVE_FORMAT_READ)
    {
        SerializeRogueBlock(FALSE);

        gRogueSaveBlock->currentBlockFormat = ROGUE_SAVE_FORMAT_READ;
    }
}

u16 RogueSave_GetVersionIdFor(u16 saveVersion)
{
    switch (saveVersion)
    {
    case 0:
        return SAVE_VER_ID_1_X;

    case 1:
        return SAVE_VER_ID_2_0_PRERELEASE;

    case 2:
        return SAVE_VER_ID_2_0;

    case 3:
        return SAVE_VER_ID_2_0_1;
    
    default:
        AGB_ASSERT(FALSE);
        return SAVE_VER_ID_UNKNOWN;
    }
}

u16 RogueSave_GetVersionId()
{
    return RogueSave_GetVersionIdFor(gRogueSaveBlock->saveVersion);
}

void RogueSave_OnSaveLoaded()
{
    RAND_TYPE startSeed = gRngRogueValue;

    Rogue_NotifySaveLoaded();

    if(gRogueSaveBlock->saveVersion != ROGUE_SAVE_VERSION)
    {
        Rogue_NotifySaveVersionUpdated(gRogueSaveBlock->saveVersion, ROGUE_SAVE_VERSION);
    }

    if(Rogue_IsRunActive() && Rogue_GetCurrentDifficulty() < ROGUE_MAX_BOSS_COUNT)
    {
        // We need to regenerate here, as we need to know which
        RogueAdv_GenerateAdventurePathsIfRequired();

        gRogueAdvPath.isOverviewActive = FALSE;

        if(gSaveBlock1Ptr->location.mapGroup == MAP_GROUP(ROGUE_ADVENTURE_PATHS) && gSaveBlock1Ptr->location.mapNum == MAP_NUM(ROGUE_ADVENTURE_PATHS))
        {
            gRogueAdvPath.isOverviewActive = TRUE;
        }
    }

    UpdateBagItemsPointers();

    // We cache these values for faster lookup
    RecalcCharmCurseValues();
    
    // Fixes bugs with follow mon permnamently stealing a random NPC from a map
    ResetFollowParterMonObjectEvent();

    // Remove any net objects which we shouldn't have saved anyway
    RogueMP_RemoveObjectEvents();

    // Restore the seed as path generation will likely reset the seed
    gRngRogueValue = startSeed;
}

static void AppendItemsFromPocket(u8 pocket, struct ItemSlot* dst, u16* index)
{
    u16 i;
    u16 writeIdx;
    u16 itemId;
    u16 count = gBagPockets[pocket].capacity;

    // Use getters to avoid encryption
    for (i = 0; i < count; i++)
    {
        writeIdx = *index;
        itemId = gBagPockets[pocket].itemSlots[i].itemId;

        if(itemId != ITEM_NONE)
        {
            dst[writeIdx].itemId = itemId;
            dst[writeIdx].quantity = GetBagItemQuantity(&gBagPockets[pocket].itemSlots[i].quantity);

            *index = writeIdx + 1;
        }
    }
}

void RogueSave_SaveHubStates()
{
    u8 i;
    u16 bagItemIdx;
    u16 pocketId;

    sRunRestoreBlock.money = GetMoney(&gSaveBlock1Ptr->money);
    sRunRestoreBlock.playTime = 
        (u32)gSaveBlock2Ptr->playTimeSeconds +
        (u32)gSaveBlock2Ptr->playTimeMinutes * 60 +
        (u32)gSaveBlock2Ptr->playTimeHours * 60 * 60;

    for(i = 0; i < gPlayerPartyCount; ++i)
    {
        CopyMon(&sRunRestoreBlock.playerParty[i], &gPlayerParty[i], sizeof(gPlayerParty[i]));
    }
    for(; i < PARTY_SIZE; ++i)
    {
        ZeroMonData(&sRunRestoreBlock.playerParty[i]);
    }

    for(i = 0; i < DAYCARE_SLOT_COUNT; ++i)
    {
        CopyMon(&sRunRestoreBlock.daycarePokemon[i], &gRogueSaveBlock->daycarePokemon[i], sizeof(struct RogueDaycarePokemon));
    }

    // Remember the default difficulty settings, just incase the adventure overwrote anything
    memcpy(&sRunRestoreBlock.difficultyConfig, &gRogueSaveBlock->difficultyConfig, sizeof(sRunRestoreBlock.difficultyConfig));

    // Put all items into a single big list
    bagItemIdx = 0;

    for(pocketId = 0; pocketId < POCKETS_COUNT; ++pocketId)
        AppendItemsFromPocket(pocketId, &sRunRestoreBlock.bagItems[0], &bagItemIdx);

    for(; bagItemIdx < BAG_ITEM_CAPACITY; ++bagItemIdx)
    {
        sRunRestoreBlock.bagItems[bagItemIdx].itemId = ITEM_NONE;
        sRunRestoreBlock.bagItems[bagItemIdx].quantity = 0;
    }
}

// Transfer a real, saved unlock without copying the run's moves or other data.
// Kleen | If the Pokemon evolved during the run, the hub still has its original species.
// Carry the unlock back but rebuild that species' trait. For unchanged species keep the
// exact unlocked ID.
static void PreserveRunMonInnate(struct Pokemon *original, struct Pokemon *current)
{
    // All-innates mode grants an effective innate without setting this flag.
    if(!GetMonData(current, MON_DATA_INNATE_ACTIVE, NULL)
        || GetMonData(original, MON_DATA_INNATE_ACTIVE, NULL))
        return;

    if(GetMonData(current, MON_DATA_SPECIES, NULL) == GetMonData(original, MON_DATA_SPECIES, NULL))
    {
        // For the same species, preserve the exact saved ID (including custom innates).
        original->box.innate0 = current->box.innate0;
        original->box.innate1 = current->box.innate1;
        original->box.innate2 = current->box.innate2;
        original->box.innate3 = current->box.innate3;
        original->box.innateActive = TRUE;
    }
    else
    {
        // The hub restores the original species. Reconstruct its own innate,
        // not the innate of a temporary evolution or form.
        RestoreBoxMonInnate(&original->box);
    }
}

// Commit the unlock when the player uses an Innate Patch in an adventure.
// A later faint, release, or trade cannot erase it from the hub snapshot.
// Kleen | Match by personality and original trainer when the patch is used. Updating the
// hub copy immediately preserves the unlock even if the Pokemon leaves the party before the
// run ends.
void RogueSave_RecordRunInnateUnlock(struct Pokemon *current)
{
    u8 i;

    if(!Rogue_IsRunActive() || !GetMonData(current, MON_DATA_INNATE_ACTIVE, NULL)
        || GetMonData(current, MON_DATA_SPECIES, NULL) == SPECIES_NONE)
        return;

    for(i = 0; i < PARTY_SIZE; ++i)
    {
        struct Pokemon *original = &sRunRestoreBlock.playerParty[i];

        if(GetMonData(original, MON_DATA_SPECIES, NULL) != SPECIES_NONE
            && GetMonData(original, MON_DATA_PERSONALITY, NULL) == GetMonData(current, MON_DATA_PERSONALITY, NULL)
            && GetMonData(original, MON_DATA_OT_ID, NULL) == GetMonData(current, MON_DATA_OT_ID, NULL))
        {
            PreserveRunMonInnate(original, current);
            break;
        }
    }
}

// Preserve permanent training gains for original party members before restoring the hub.
// Match identity rather than party slot or species, since the party can be reordered
// and Pokemon can evolve during an adventure. Nature is stored separately from personality.
// Kleen | Party order can change during an adventure. Match each returning mon once, keep
// improvements to individual IVs and the chosen nature, then recalculate stats on the
// original hub Pokemon.
static void PreserveRunPartyTraining(void)
{
    static const u8 ivFields[] = {
        MON_DATA_HP_IV, MON_DATA_ATK_IV, MON_DATA_DEF_IV,
        MON_DATA_SPEED_IV, MON_DATA_SPATK_IV, MON_DATA_SPDEF_IV,
    };
    u8 i, j, k;
    bool8 matched[PARTY_SIZE] = {FALSE};

    for(i = 0; i < PARTY_SIZE; ++i)
    {
        struct Pokemon *original = &sRunRestoreBlock.playerParty[i];
        if(GetMonData(original, MON_DATA_SPECIES, NULL) == SPECIES_NONE)
            continue;

        for(j = 0; j < PARTY_SIZE; ++j)
        {
            struct Pokemon *current = &gPlayerParty[j];
            bool8 changed = FALSE;
            u8 nature;

            if(matched[j] || GetMonData(current, MON_DATA_SPECIES, NULL) == SPECIES_NONE)
                continue;
            if(GetMonData(original, MON_DATA_PERSONALITY, NULL) != GetMonData(current, MON_DATA_PERSONALITY, NULL)
                || GetMonData(original, MON_DATA_OT_ID, NULL) != GetMonData(current, MON_DATA_OT_ID, NULL))
                continue;

            matched[j] = TRUE;
            for(k = 0; k < ARRAY_COUNT(ivFields); ++k)
            {
                u8 iv = GetMonData(current, ivFields[k], NULL);
                if(iv > GetMonData(original, ivFields[k], NULL))
                {
                    SetMonData(original, ivFields[k], &iv);
                    changed = TRUE;
                }
            }

            nature = GetNature(current);
            if(nature != GetNature(original))
            {
                SetMonData(original, MON_DATA_NATURE, &nature);
                changed = TRUE;
            }

            PreserveRunMonInnate(original, current);

            // Recalculate using the original hub species, level and EVs.
            if(changed)
                CalculateMonStats(original);
            break;
        }
    }
}

void RogueSave_LoadHubStates()
{
    u8 i;
    u16 bagItemIdx;
    u32 totalTime;

    SetMoney(&gSaveBlock1Ptr->money, sRunRestoreBlock.money);

    // Add previous run time to total time
    //
    totalTime = 
        (u32)gSaveBlock2Ptr->playTimeSeconds +
        (u32)gSaveBlock2Ptr->playTimeMinutes * 60 +
        (u32)gSaveBlock2Ptr->playTimeHours * 60 * 60;

    totalTime += sRunRestoreBlock.playTime;

    gSaveBlock2Ptr->playTimeSeconds = totalTime % 60;
    totalTime /= 60;

    gSaveBlock2Ptr->playTimeMinutes = totalTime % 60;
    totalTime /= 60;

    gSaveBlock2Ptr->playTimeHours = totalTime;

    if(gSaveBlock2Ptr->playTimeHours > 999)
    {
        PlayTimeCounter_SetToMax();
    }


    PreserveRunPartyTraining();

    for(i = 0; i < PARTY_SIZE; ++i)
    {
        CopyMon(&gPlayerParty[i], &sRunRestoreBlock.playerParty[i], sizeof(gPlayerParty[i]));
    }

    for(i = 0; i < PARTY_SIZE; ++i)
    {
        if(GetMonData(&gPlayerParty[i], MON_DATA_SPECIES, NULL) == SPECIES_NONE)
            break;
    }
    gPlayerPartyCount = i;

    for(i = 0; i < DAYCARE_SLOT_COUNT; ++i)
    {
        CopyMon(&gRogueSaveBlock->daycarePokemon[i], &sRunRestoreBlock.daycarePokemon[i], sizeof(struct RogueDaycarePokemon));
    }

    // Restore the default difficulty settings, just incase the adventure overwrote anything
    memcpy(&gRogueSaveBlock->difficultyConfig, &sRunRestoreBlock.difficultyConfig, sizeof(sRunRestoreBlock.difficultyConfig));

    // Restore the bag by just clearing and adding everything back to it
    ClearBag();

    for(bagItemIdx = 0; bagItemIdx < BAG_ITEM_CAPACITY; ++bagItemIdx)
    {
        const u16 itemId = sRunRestoreBlock.bagItems[bagItemIdx].itemId;
        const u16 quantity = sRunRestoreBlock.bagItems[bagItemIdx].quantity;

        if(itemId != ITEM_NONE && quantity != 0)
        {
            AddBagItem(itemId, quantity);
        }
    }
}

u16 RogueSave_GetHubBagItemIdAt(u16 index)
{
    if(index < ARRAY_COUNT(sRunRestoreBlock.bagItems))
    {
        return sRunRestoreBlock.bagItems[index].itemId;
    }

    return ITEM_NONE;
}

u16 RogueSave_GetHubBagItemQuantityAt(u16 index)
{
    if(index < ARRAY_COUNT(sRunRestoreBlock.bagItems))
    {
        return sRunRestoreBlock.bagItems[index].quantity;
    }

    return 0;
}