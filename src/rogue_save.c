#include "global.h"
#include "constants/items.h"
#include "constants/layouts.h"

#include "berry.h"
#include "load_save.h"
#include "item.h"
#include "money.h"
#include "play_time.h"
#include "pokemon_storage_system.h"
#include "random.h"

#include "rogue_adventurepaths.h"
#include "rogue_assistant.h"
#include "rogue_charms.h"
#include "rogue_controller.h"
#include "rogue_followmon.h"
#include "rogue_multiplayer.h"
#include "rogue_ridemon.h"
#include "rogue_save.h"

// This is an in-place, versioned image. sizeof includes compiler padding,
// every nested array and the complete hub map (including statueLevel).
// There is no separate list of fields to update and no serialization buffer.
STATIC_ASSERT(offsetof(struct SaveBlockRogue, header) == 0, RogueHeaderFirst);
STATIC_ASSERT(sizeof(struct SaveBlockRogueHeader) <= SECTOR_DATA_SIZE, RogueHeaderFitsOneSector);
STATIC_ASSERT(sizeof(struct SaveBlockRogue) + 1024 <= SAVE_ROGUE_BYTES, SaveBlockRogueGrowthMargin);

// Sizes catch accidental growth even if the developer forgets the version bump.
// Same-size semantic changes still require a new version and sector signature.
static const struct SaveBlockRogueHeader sExpectedHeader =
{
    .magic = 0x39474F52, // ROG9
    .version = ROGUE_SAVE_VERSION,
    .imageSize = sizeof(struct SaveBlockRogue),
    .progressSize = sizeof(struct RogueProgress),
    .restoreSize = sizeof(struct HubReturnSave),
    .runSize = sizeof(struct RogueRunData),
    .pcSize = sizeof(struct SaveBlockPc),
    .worldSize = sizeof(struct SaveBlockWorld),
    .playerSize = sizeof(struct SaveBlockPlayer),
};

// The colour offsets changed in v9 and daycare alignment is explicit. Reject
// an old slot before copying any part of it into live game state.
bool8 SaveBlockRogue_IsSectorValid(u16 id, const u8 *data)
{
    return id != SAVE_ROGUE_FIRST
        || memcmp(data, &sExpectedHeader, sizeof(sExpectedHeader)) == 0;
}

void SaveBlockRogue_UpdatePointers(void)
{
    gRogueProgressPtr = &gSaveBlockRogue.progress;
}

void SaveBlockRogue_ClearData(void)
{
    struct SaveBlockRogue *image = &gSaveBlockRogue;
    memset(image, 0, sizeof(*image));
    image->header = sExpectedHeader;
    SaveBlockRogue_UpdatePointers();
}

void SaveBlockRogue_FormatForWriting(void)
{
    struct SaveBlockRogue *image = &gSaveBlockRogue;

    // The progress and hubReturn members are already current. Saving never
    // switches the representation of live data, even if a flash write fails.
    image->header = sExpectedHeader;
    image->run = gRogueRun;
    image->rng = gRngRogueValue;
    image->ride = *Rogue_GetPlayerRideMonStatePtr();
    image->roomParams = gRogueAdvPath.currentRoomParams;
    image->roomType = gRogueAdvPath.currentRoomType;
#ifdef ROGUE_DEBUG
    image->hasDebug = TRUE;
    image->debug = gRogueDebug;
#else
    image->hasDebug = FALSE;
    memset(&image->debug, 0, sizeof(image->debug));
#endif
}

bool8 SaveBlockRogue_FormatForReading(void)
{
    const struct SaveBlockRogue *image = &gSaveBlockRogue;
    if (!SaveBlockRogue_IsSectorValid(SAVE_ROGUE_FIRST, (const u8 *)&image->header))
        return FALSE;

    InitExtraBoxLabels();

    SaveBlockRogue_UpdatePointers();
    gRogueRun = image->run;
    gRngRogueValue = image->rng;
    *Rogue_GetPlayerRideMonStatePtr() = image->ride;
    gRogueAdvPath.currentRoomParams = image->roomParams;
    gRogueAdvPath.currentRoomType = image->roomType;
#ifdef ROGUE_DEBUG
    if (image->hasDebug)
        gRogueDebug = image->debug;
    else
        memset(&gRogueDebug, 0, sizeof(gRogueDebug));
#endif
    return TRUE;
}

u16 SaveBlockRogue_GetVersionIdFor(u16 saveVersion)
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
    case 4:
        return SAVE_VER_ID_2_0_1;
    case 5:
        return SAVE_VER_ID_UNIQUE64_V5;
    case 6:
        return SAVE_VER_ID_FOUR_BLOCKS_V6;
    case 7:
        return SAVE_VER_ID_KLEEN_V7;
    case 8:
        return SAVE_VER_ID_KLEEN_V8;
    case ROGUE_SAVE_VERSION:
        return SAVE_VER_ID_KLEEN_V9;
    
    default:
        AGB_ASSERT(FALSE);
        return SAVE_VER_ID_UNKNOWN;
    }
}

u16 SaveBlockRogue_GetVersionId()
{
    return SaveBlockRogue_GetVersionIdFor(gSaveBlockRogue.header.version);
}

void SaveBlockRogue_OnSaveLoaded()
{
    RAND_TYPE startSeed = gRngRogueValue;

    Rogue_NotifySaveLoaded();

    if(Rogue_IsRunActive() && Rogue_GetCurrentDifficulty() < ROGUE_MAX_BOSS_COUNT)
    {
        // Rebuild the generated path from the saved seed and current room.
        RogueAdv_GenerateAdventurePathsIfRequired();

        gRogueAdvPath.isOverviewActive = FALSE;

        if(gSaveBlockWorldPtr->location.mapGroup == MAP_GROUP(ROGUE_ADVENTURE_PATHS) && gSaveBlockWorldPtr->location.mapNum == MAP_NUM(ROGUE_ADVENTURE_PATHS))
        {
            gRogueAdvPath.isOverviewActive = TRUE;
        }
    }

    UpdateBagItemsPointers();

    // We cache these values for faster lookup
    RecalcCharmCurseValues();
    
    // Fixes bugs with follow mon permanently stealing a random NPC from a map
    ResetFollowParterMonObjectEvent();

    // Remove any net objects which we shouldn't have saved anyway
    RogueMP_RemoveObjectEvents();

    // Restore the seed as path generation will likely reset the seed
    gRngRogueValue = startSeed;
}

void SaveBlockRogue_SaveHubStates()
{
    u8 i;
    u16 bagItemIdx;
    struct HubReturnSave *hub = &gSaveBlockRogue.hubReturn;

    hub->money = GetMoney(&gSaveBlockWorldPtr->money);
    hub->playTime = 
        (u32)gSaveBlockPlayerPtr->playTimeSeconds +
        (u32)gSaveBlockPlayerPtr->playTimeMinutes * 60 +
        (u32)gSaveBlockPlayerPtr->playTimeHours * 60 * 60;

    AGB_ASSERT(gPlayerPartyCount <= PARTY_SIZE);
    for (i = 0; i < gPlayerPartyCount && i < PARTY_SIZE; ++i)
    {
        CopyMon(&hub->playerParty[i], &gPlayerParty[i], sizeof(gPlayerParty[i]));
    }
    for(; i < PARTY_SIZE; ++i)
    {
        ZeroMonData(&hub->playerParty[i]);
    }

    for(i = 0; i < DAYCARE_SLOT_COUNT; ++i)
    {
        CopyMon(&hub->daycarePokemon[i], &gRogueProgressPtr->daycarePokemon[i], sizeof(struct RogueDaycarePokemon));
    }

    // Remember the default difficulty settings, in case the adventure overwrote anything
    memcpy(&hub->difficultyConfig, &gRogueProgressPtr->difficultyConfig, sizeof(hub->difficultyConfig));

    // The bag is a single fixed-size array. Walking cached pocket lengths can
    // miss items after a resort. Save every slot with a decrypted quantity so
    // rotating the security key during the run cannot change the hub inventory.
    for (bagItemIdx = 0; bagItemIdx < BAG_ITEM_CAPACITY; ++bagItemIdx)
    {
        struct ItemSlot *src = &gSaveBlockWorldPtr->bagPockets[bagItemIdx];
        hub->bagItems[bagItemIdx].itemId = src->itemId;
        hub->bagItems[bagItemIdx].quantity = src->itemId == ITEM_NONE ? 0 : GetBagItemQuantity(&src->quantity);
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
        original->box.traits.innate = current->box.traits.innate;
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
// Match by personality and original trainer to follow party reordering.
void SaveBlockRogue_RecordRunInnateUnlock(struct Pokemon *current)
{
    struct HubReturnSave *hub = &gSaveBlockRogue.hubReturn;
    u8 i;

    if(!Rogue_IsRunActive() || !GetMonData(current, MON_DATA_INNATE_ACTIVE, NULL)
        || GetMonData(current, MON_DATA_SPECIES, NULL) == SPECIES_NONE)
        return;

    for(i = 0; i < PARTY_SIZE; ++i)
    {
        struct Pokemon *original = &hub->playerParty[i];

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
    struct HubReturnSave *hub = &gSaveBlockRogue.hubReturn;
    static const u8 ivFields[] = {
        MON_DATA_HP_IV, MON_DATA_ATK_IV, MON_DATA_DEF_IV,
        MON_DATA_SPEED_IV, MON_DATA_SPATK_IV, MON_DATA_SPDEF_IV,
    };
    u8 i, j, k;
    bool8 matched[PARTY_SIZE] = {FALSE};

    for(i = 0; i < PARTY_SIZE; ++i)
    {
        struct Pokemon *original = &hub->playerParty[i];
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

void SaveBlockRogue_LoadHubStates()
{
    struct HubReturnSave *hub = &gSaveBlockRogue.hubReturn;
    u8 i;
    u16 bagItemIdx;
    u32 totalTime;

    SetMoney(&gSaveBlockWorldPtr->money, hub->money);

    // Add previous run time to total time
    //
    totalTime = 
        (u32)gSaveBlockPlayerPtr->playTimeSeconds +
        (u32)gSaveBlockPlayerPtr->playTimeMinutes * 60 +
        (u32)gSaveBlockPlayerPtr->playTimeHours * 60 * 60;

    totalTime += hub->playTime;

    gSaveBlockPlayerPtr->playTimeSeconds = totalTime % 60;
    totalTime /= 60;

    gSaveBlockPlayerPtr->playTimeMinutes = totalTime % 60;
    totalTime /= 60;

    gSaveBlockPlayerPtr->playTimeHours = totalTime;

    if(gSaveBlockPlayerPtr->playTimeHours > 999)
    {
        PlayTimeCounter_SetToMax();
    }


    PreserveRunPartyTraining();

    for(i = 0; i < PARTY_SIZE; ++i)
    {
        CopyMon(&gPlayerParty[i], &hub->playerParty[i], sizeof(gPlayerParty[i]));
    }

    for(i = 0; i < PARTY_SIZE; ++i)
    {
        if(GetMonData(&gPlayerParty[i], MON_DATA_SPECIES, NULL) == SPECIES_NONE)
            break;
    }
    gPlayerPartyCount = i;

    for(i = 0; i < DAYCARE_SLOT_COUNT; ++i)
    {
        CopyMon(&gRogueProgressPtr->daycarePokemon[i], &hub->daycarePokemon[i], sizeof(struct RogueDaycarePokemon));
    }

    // Restore the default difficulty settings, in case the adventure overwrote anything
    memcpy(&gRogueProgressPtr->difficultyConfig, &hub->difficultyConfig, sizeof(hub->difficultyConfig));

    // Restore the exact stacks, including a full bag, under the current key.
    // Re-adding via AddBagItem can merge stacks or apply run capacity limits.
    for (bagItemIdx = 0; bagItemIdx < BAG_ITEM_CAPACITY; ++bagItemIdx)
    {
        struct ItemSlot *dst = &gSaveBlockWorldPtr->bagPockets[bagItemIdx];
        dst->itemId = hub->bagItems[bagItemIdx].itemId;
        SetBagItemQuantity(&dst->quantity, hub->bagItems[bagItemIdx].quantity);
    }
    UpdateBagItemsPointers();
}

u16 SaveBlockRogue_GetHubBagItemIdAt(u16 index)
{
    if(index < ARRAY_COUNT(gSaveBlockRogue.hubReturn.bagItems))
    {
        return gSaveBlockRogue.hubReturn.bagItems[index].itemId;
    }

    return ITEM_NONE;
}

u16 SaveBlockRogue_GetHubBagItemQuantityAt(u16 index)
{
    if(index < ARRAY_COUNT(gSaveBlockRogue.hubReturn.bagItems))
    {
        return gSaveBlockRogue.hubReturn.bagItems[index].quantity;
    }

    return 0;
}