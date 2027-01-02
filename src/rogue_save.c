#include "global.h"
#include "constants/items.h"
#include "constants/layouts.h"

#include "berry.h"
#include "event_data.h"
#include "constants/flags.h"
#include "constants/vars.h"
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
#include "rogue_baked.h"

// This is an in-place, versioned image. sizeof includes compiler padding,
// every nested array and the complete hub map (including statueLevel).
// There is no separate list of fields to update and no serialization buffer.
STATIC_ASSERT(offsetof(struct SaveBlockRogue, header) == 0, RogueHeaderFirst);  /* FOUR_SAVE_BLOCKS */
STATIC_ASSERT(sizeof(struct SaveBlockRogueHeader) <= SECTOR_DATA_SIZE, RogueHeaderFitsOneSector);  /* FLASH_RECOVERY FOUR_SAVE_BLOCKS */
STATIC_ASSERT(sizeof(struct SaveBlockRogue) + 1024 <= SAVE_ROGUE_BYTES, SaveBlockRogueGrowthMargin);

// Sizes catch accidental growth even if the developer forgets the version bump.
// Same-size semantic changes still require a new version and sector signature.
static const struct SaveBlockRogueHeader sExpectedHeader =
{
    .magic = 0x39474F52, // ROG9
    .version = ROGUE_SAVE_VERSION,  /* FLASH_RECOVERY FOUR_SAVE_BLOCKS */
    .imageSize = sizeof(struct SaveBlockRogue),
    .progressSize = sizeof(struct RogueProgress),
    .restoreSize = sizeof(struct HubReturnSave),  /* HUB_PARTNER_RETURN */
    .runSize = sizeof(struct RogueRunData),
    .pcSize = sizeof(struct SaveBlockPc),
    .worldSize = sizeof(struct SaveBlockWorld),
    .playerSize = sizeof(struct SaveBlockPlayer),
};

// The colour offsets changed in v9 and daycare alignment is explicit. Reject  [DAYCARE_EXCHANGE DAYCARE_REWARDS FLASH_RECOVERY FOUR_SAVE_BLOCKS]
// an old slot before copying any part of it into live game state.
bool8 SaveBlockRogue_IsSectorValid(u16 id, const u8 *data)  /* FOUR_SAVE_BLOCKS */
{
    return id != SAVE_ROGUE_FIRST
        || memcmp(data, &sExpectedHeader, sizeof(sExpectedHeader)) == 0;
}

void SaveBlockRogue_UpdatePointers(void)  /* FOUR_SAVE_BLOCKS */
{
    gRogueProgressPtr = &gSaveBlockRogue.progress;
}

void SaveBlockRogue_ClearData(void)  /* FOUR_SAVE_BLOCKS */
{
    struct SaveBlockRogue *image = &gSaveBlockRogue;
    memset(image, 0, sizeof(*image));
    image->header = sExpectedHeader;
    SaveBlockRogue_UpdatePointers();
}

void SaveBlockRogue_FormatForWriting(void)  /* FOUR_SAVE_BLOCKS */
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

bool8 SaveBlockRogue_FormatForReading(void)  /* FOUR_SAVE_BLOCKS */
{
    const struct SaveBlockRogue *image = &gSaveBlockRogue;
    if (!SaveBlockRogue_IsSectorValid(SAVE_ROGUE_FIRST, (const u8 *)&image->header))
        return FALSE;

    InitExtraBoxLabels();  /* PC_BOX_EXPANSION */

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

u16 SaveBlockRogue_GetVersionIdFor(u16 saveVersion)  /* FOUR_SAVE_BLOCKS */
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
        return SAVE_VER_ID_KLEEN_V8;  /* FOUR_SAVE_BLOCKS */
    case ROGUE_SAVE_VERSION:  /* FLASH_RECOVERY FOUR_SAVE_BLOCKS */
        return SAVE_VER_ID_KLEEN_V9;  /* FLASH_RECOVERY FOUR_SAVE_BLOCKS */
    
    default:
        AGB_ASSERT(FALSE);
        return SAVE_VER_ID_UNKNOWN;
    }
}

u16 SaveBlockRogue_GetVersionId()  /* FOUR_SAVE_BLOCKS */
{
    return SaveBlockRogue_GetVersionIdFor(gSaveBlockRogue.header.version);
}

// The first Debug builds inserted two test trainers before every real
// trainer. A run can cross builds, so hasDebug only describes the last
// writer. The evil team leader is selected once, even in gauntlet mode.
// Its four possible IDs never overlap their legacy counterparts. Confirm
// the rival independently before converting anything in a live adventure.
#define OLD_DEBUG_TRAINER_SHIFT 2
static bool8 TrainerHasRole(u16 id, u32 role)  /* FOUR_SAVE_BLOCKS TRAINER_ID_STABILITY */
{
    return id < gRogueTrainerCount && (gRogueTrainers[id].trainerFlags & role) != 0;
}

static u16 FromOldDebugTrainer(u16 id)  /* FOUR_SAVE_BLOCKS TRAINER_ID_STABILITY */
{
    // Zero means no trainer. Preserve sentinels and unrecognised values.
    if (id > OLD_DEBUG_TRAINER_SHIFT && id - OLD_DEBUG_TRAINER_SHIFT < gRogueTrainerCount)
        return id - OLD_DEBUG_TRAINER_SHIFT;
    return id;
}

static void RestoreStableTrainerIds(void)  /* FOUR_SAVE_BLOCKS TRAINER_ID_STABILITY */
{
    u16 i;
    u16 leader = gRogueRun.teamBossTrainerNum;
    u16 rival = gRogueRun.rivalTrainerNum;
    u16 last = gRogueTrainerCount - 1;

    // A valid leader wins immediately, even if the last writer was Debug.
    // This guard also makes loading a converted save a second time safe.
    if (!Rogue_IsRunActive() || TrainerHasRole(leader, TRAINER_FLAG_CLASS_TEAM_BOSS)
        || !TrainerHasRole(FromOldDebugTrainer(leader), TRAINER_FLAG_CLASS_TEAM_BOSS)  /* TRAINER_ID_STABILITY */
        || !TrainerHasRole(FromOldDebugTrainer(rival), TRAINER_FLAG_CLASS_RIVAL))
        return;

    // The schedule and spawned NPCs store separate copies. Translate
    // both or the opponent and the spectators can disagree after a reload.
    gRogueRun.teamBossTrainerNum = FromOldDebugTrainer(leader);
    gRogueRun.rivalTrainerNum = FromOldDebugTrainer(rival);
    for (i = 0; i < ARRAY_COUNT(gRogueRun.bossTrainerNums); ++i)
        gRogueRun.bossTrainerNums[i] = FromOldDebugTrainer(gRogueRun.bossTrainerNums[i]);
    for (i = 0; i < ARRAY_COUNT(gRogueRun.dynamicTrainerNums); ++i)
        gRogueRun.dynamicTrainerNums[i] = FromOldDebugTrainer(gRogueRun.dynamicTrainerNums[i]);  /* TRAINER_ID_STABILITY */

    // Other rooms use the same union and script variable for species,
    // items or other data. Never adjust those as though they were IDs.
    if (gRogueAdvPath.currentRoomType == ADVPATH_ROOM_BOSS || gRogueAdvPath.currentRoomType == ADVPATH_ROOM_MINIBOSS)
    {
        u16 id = VarGet(VAR_ROGUE_SPECIAL_ENCOUNTER_DATA);  /* FOUR_SAVE_BLOCKS */
        if (gRogueAdvPath.currentRoomType == ADVPATH_ROOM_BOSS)
            gRogueAdvPath.currentRoomParams.perType.boss.trainerNum = FromOldDebugTrainer(gRogueAdvPath.currentRoomParams.perType.boss.trainerNum);
        else
            gRogueAdvPath.currentRoomParams.perType.miniboss.trainerNum = FromOldDebugTrainer(gRogueAdvPath.currentRoomParams.perType.miniboss.trainerNum);  /* TRAINER_ID_STABILITY */
        VarSet(VAR_ROGUE_SPECIAL_ENCOUNTER_DATA, FromOldDebugTrainer(id));
    }

    // Move defeated-trainer flags down in ascending order, before a lower
    // destination can overwrite a source. The rest of the flag bank is
    // unrelated to this table. No flash writes occur during migration.
#ifdef ROGUE_DEBUG
    last -= OLD_DEBUG_TRAINER_SHIFT; // the two debug entries now come last
#endif
    for (i = 1; i <= last; ++i)
    {
        if (FlagGet(TRAINER_FLAGS_START + i + OLD_DEBUG_TRAINER_SHIFT))
            FlagSet(TRAINER_FLAGS_START + i);
        else
            FlagClear(TRAINER_FLAGS_START + i);
    }
    for (; i <= last + OLD_DEBUG_TRAINER_SHIFT; ++i)
        FlagClear(TRAINER_FLAGS_START + i);
}

void SaveBlockRogue_OnSaveLoaded()  /* FOUR_SAVE_BLOCKS */
{
    RAND_TYPE startSeed = gRngRogueValue;

    // Regenerating the path below reads the saved boss list, so convert
    // before the first lookup. Saving is still controlled by the usual game flow.
    RestoreStableTrainerIds();  /* FOUR_SAVE_BLOCKS TRAINER_ID_STABILITY */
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

void SaveBlockRogue_SaveHubStates()  /* DAYCARE_EXCHANGE HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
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

    for(i = 0; i < DAYCARE_SLOT_COUNT; ++i)  /* DAYCARE_EXCHANGE */
    {
        CopyMon(&hub->daycarePokemon[i], &gRogueProgressPtr->daycarePokemon[i], sizeof(struct RogueDaycarePokemon));  /* DAYCARE_EXCHANGE HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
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

// A hub partner can move between party and daycare repeatedly. Look in  [DAYCARE_EXCHANGE HUB_PARTNER_RETURN]
// both collections on each side of the snapshot and match each identity
// once. Slot order and species can change during an adventure.
#define TRAINING_SLOT_COUNT (PARTY_SIZE + DAYCARE_SLOT_COUNT)
static struct BoxPokemon *TrainingBox(u8 index, bool8 hub)  /* MON_DATA_ACCESS HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
{
    struct HubReturnSave *snapshot = &gSaveBlockRogue.hubReturn;
    if (index < PARTY_SIZE)
        return hub ? &snapshot->playerParty[index].box : &gPlayerParty[index].box;

    index -= PARTY_SIZE;
    return hub ? &snapshot->daycarePokemon[index].box : Rogue_GetDaycareBoxMon(index);  /* DAYCARE_EXCHANGE HUB_PARTNER_RETURN */
}

static bool8 SamePartner(const struct BoxPokemon *a, const struct BoxPokemon *b)  /* MON_DATA_ACCESS HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
{
    return a->species && b->species && a->personality == b->personality && a->otId == b->otId;
}

static void PreserveRunMonInnate(struct BoxPokemon *original, const struct BoxPokemon *current)  /* MON_DATA_ACCESS PERMANENT_INNATE HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS DUAL_ABILITY_LOGIC */
{
    // All-innates mode does not set the permanent activation bit.
    if (!current->innateActive || original->innateActive)  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
        return;
    if (current->species == original->species)
    {
        original->traits.innate = current->traits.innate;
        original->innateActive = TRUE;  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
    }
    else
        RestoreBoxMonInnate(original);  /* PERMANENT_INNATE HUB_PARTNER_RETURN DUAL_ABILITY_LOGIC */
}

// Kleen | A Mushroom can be used after swapping with the daycare. Save
// only the individual factor now, before a later trade can remove the mon.
void SaveBlockRogue_RecordRunGmaxUnlock(const struct Pokemon *current)
{
    if (!Rogue_IsRunActive() || !current->box.gigantamaxFactor)
        return;
    for (u8 i = 0; i < TRAINING_SLOT_COUNT; ++i)
    {
        struct BoxPokemon *original = TrainingBox(i, TRUE);
        if (SamePartner(original, &current->box))
        {
            original->gigantamaxFactor = TRUE;
            return;
        }
    }
}

void SaveBlockRogue_RecordRunInnateUnlock(struct Pokemon *current)  /* PERMANENT_INNATE HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
{
    // Commit at Patch use because the withdrawn mon might subsequently
    // faint, be released or be traded before the end-of-run pass.
    if (!Rogue_IsRunActive() || !current->box.innateActive)  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
        return;
    for (u8 i = 0; i < TRAINING_SLOT_COUNT; i++)
    {
        struct BoxPokemon *original = TrainingBox(i, TRUE);  /* MON_DATA_ACCESS HUB_PARTNER_RETURN */
        if (SamePartner(original, &current->box))
        {
            PreserveRunMonInnate(original, &current->box);  /* PERMANENT_INNATE HUB_PARTNER_RETURN DUAL_ABILITY_LOGIC */
            return;
        }
    }
}

// Copy permanent individual changes, never an entire run record. Normal
// level gains, equipment, in-battle state and temporary evolutions belong
// to the adventure. The hub still owns the original level and inventory.
static void KeepPartnerData(u8 index, struct BoxPokemon *current)  /* MON_DATA_ACCESS HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
{
    struct BoxPokemon *original = TrainingBox(index, TRUE);
    for (u8 k = 0; k < NUM_STATS; k++)
    {
        u8 iv = GetBoxMonData(current, MON_DATA_HP_IV + k, NULL);
        if (iv > GetBoxMonData(original, MON_DATA_HP_IV + k, NULL))
            SetBoxMonData(original, MON_DATA_HP_IV + k, &iv);
    }
    // Kleen | Also recover upgrades from runs saved before the immediate
    // write was added. Mastery alone never sets this individual bit.
    if (current->gigantamaxFactor)
        original->gigantamaxFactor = TRUE;
    original->nature = current->nature;
    original->customHp = current->customHp;  /* HUB_PARTNER_RETURN UNIQUE_TYPES_AND_STATS */
    original->customAtk = current->customAtk;  /* UNIQUE_TYPES_AND_STATS */
    original->customDef = current->customDef;  /* UNIQUE_TYPES_AND_STATS */
    original->customSpeed = current->customSpeed;  /* UNIQUE_TYPES_AND_STATS */
    original->customSpAtk = current->customSpAtk;  /* UNIQUE_TYPES_AND_STATS */
    original->customSpDef = current->customSpDef;  /* UNIQUE_TYPES_AND_STATS */
    original->customType1 = current->customType1;  /* UNIQUE_TYPES_AND_STATS */
    original->customType2 = current->customType2;  /* UNIQUE_TYPES_AND_STATS */

    // A species default follows the restored hub species. A custom
    // innate, including a locked one, belongs to the individual.
    u16 savedInnate = original->traits.innate;  /* HUB_PARTNER_RETURN DUAL_ABILITY_LOGIC */
    bool8 hadCustom = original->traits.customInnate;  /* HUB_PARTNER_RETURN DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
    original->traits = current->traits;
    if (!current->traits.customInnate && original->species != current->species)  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
    {
        original->traits.innate = savedInnate;
        if (hadCustom && original->innateActive)  /* PERMANENT_INNATE HUB_PARTNER_RETURN DUAL_ABILITY_LOGIC */
            RestoreBoxMonInnate(original);  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
        else if (!original->innateActive)  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
            original->traits.innate = 0;
    }
    PreserveRunMonInnate(original, current);
    if (index < PARTY_SIZE)
        CalculateMonStats(&gSaveBlockRogue.hubReturn.playerParty[index]);  /* HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
}

// Imported partners are excluded from Safari. Preserve their training
// before release or fainting removes the last live copy from both lists.
void SaveBlockRogue_RecordRunDeparture(struct Pokemon *mon)  /* HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
{
    if (!Rogue_IsRunActive() || mon->box.isEgg || !mon->rogueExtraData.isSafariIllegal)
        return;
    for (u8 i = 0; i < TRAINING_SLOT_COUNT; ++i)
        if (SamePartner(TrainingBox(i, TRUE), &mon->box))
        {
            KeepPartnerData(i, &mon->box);
            return;
        }
}

// An explicit editor change is different from automatic level-ups, EV  [HUB_PARTNER_RETURN]
// training, evolution or learning a move normally. Commit only edits at
// Apply, while the before/after pair still exists. Do not copy items into
// the hub bag or make a battle-only form permanent.
void SaveBlockRogue_RecordRunEdit(const struct Pokemon *before, const struct Pokemon *after)  /* PARTY_EDITING HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
{
    const struct BoxPokemon *old = &before->box, *now = &after->box;  /* MON_DATA_ACCESS */
    if (!Rogue_IsRunActive() || old->isEgg || !SamePartner(old, now))
        return;
    for (u8 i = 0; i < TRAINING_SLOT_COUNT; ++i)
    {
        struct BoxPokemon *home = TrainingBox(i, TRUE);
        if (!SamePartner(home, old))
            continue;

        if (old->species != now->species)
        {
            home->species = now->species;
            memcpy(home->nickname, now->nickname, sizeof(home->nickname));
        }
        if (before->level != after->level)
            home->experience = Rogue_ModifyExperienceTables(gSpeciesInfo[home->species].growthRate, after->level);
        if (old->species != now->species || old->innateActive != now->innateActive ||  /* PERMANENT_INNATE HUB_PARTNER_RETURN DUAL_ABILITY_LOGIC */
            old->traits.customInnate != now->traits.customInnate || old->traits.innate != now->traits.innate)  /* HUB_PARTNER_RETURN DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
        {
            home->innateActive = now->innateActive;  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
            home->traits.innate = now->traits.innate;
            home->traits.customInnate = now->traits.customInnate;  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
            if (home->innateActive && !home->traits.customInnate && home->species != now->species)  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
                RestoreBoxMonInnate(home);  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
        }
        // EVs have a shared 510-point cap. Treat an edited spread as one
        // change instead of mixing it with a different six-stat hub spread.
        if (old->hpEV != now->hpEV || old->attackEV != now->attackEV ||
            old->defenseEV != now->defenseEV || old->speedEV != now->speedEV ||
            old->spAttackEV != now->spAttackEV || old->spDefenseEV != now->spDefenseEV)
        {
            home->hpEV = now->hpEV;
            home->attackEV = now->attackEV;
            home->defenseEV = now->defenseEV;
            home->speedEV = now->speedEV;
            home->spAttackEV = now->spAttackEV;
            home->spDefenseEV = now->spDefenseEV;
        }
        // Never edit the hub move slots, PP or PP Ups from a run. Even a
        // Unique may deliberately have left its permanent moves unequipped.
#define KEEP_EDIT(field) if (old->field != now->field) home->field = now->field
        KEEP_EDIT(hpIV);
        KEEP_EDIT(attackIV);
        KEEP_EDIT(defenseIV);
        KEEP_EDIT(speedIV);
        KEEP_EDIT(spAttackIV);
        KEEP_EDIT(spDefenseIV);
        KEEP_EDIT(isShiny);
        KEEP_EDIT(genderFlag);
        KEEP_EDIT(abilityNum);
        KEEP_EDIT(friendship);
        KEEP_EDIT(pokeball);
        KEEP_EDIT(teraType);
        KEEP_EDIT(gigantamaxFactor);
        KEEP_EDIT(metLevel);
        KEEP_EDIT(markings);  /* PC_MARKING_BITS HUB_PARTNER_RETURN */
#undef KEEP_EDIT
        // Use the same custom data path even when the edited Pokémon is
        // released or traded away immediately afterwards.
        KeepPartnerData(i, (struct BoxPokemon *)now);  /* MON_DATA_ACCESS HUB_PARTNER_RETURN */
        return;
    }
}

static void PreserveRunPartyTraining(void)  /* HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
{
    bool8 matched[TRAINING_SLOT_COUNT] = {FALSE};
    for (u8 i = 0; i < TRAINING_SLOT_COUNT; i++)
    {
        struct BoxPokemon *original = TrainingBox(i, TRUE);
        if (!original->species || original->isEgg)
            continue;
        for (u8 j = 0; j < TRAINING_SLOT_COUNT; j++)
        {
            struct BoxPokemon *current = TrainingBox(j, FALSE);  /* MON_DATA_ACCESS HUB_PARTNER_RETURN */
            if (matched[j] || !SamePartner(original, current))
                continue;
            matched[j] = TRUE;
            KeepPartnerData(i, current);
            break;
        }
    }
}

void SaveBlockRogue_LoadHubStates()  /* DAYCARE_EXCHANGE HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
{
    struct HubReturnSave *hub = &gSaveBlockRogue.hubReturn;
    u8 i;
    u16 bagItemIdx;
    u32 totalTime;

    SetMoney(&gSaveBlockWorldPtr->money, hub->money);

    // Add previous run time to total time
    //
    totalTime = 
        (u32)gSaveBlockPlayerPtr->playTimeSeconds +  /* HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
        (u32)gSaveBlockPlayerPtr->playTimeMinutes * 60 +
        (u32)gSaveBlockPlayerPtr->playTimeHours * 60 * 60;

    // Kleen | Each clock has already counted its own full minutes for
    // the Unique Lab. The two leftover fractions can finish one more
    // minute together (e.g. 40s in the hub and 20s on a run). Count
    // only that carry, even when the displayed hours are capped.
    if (hub->playTime % 60 + gSaveBlockPlayerPtr->playTimeSeconds >= 60)
        Rogue_OnMinutePassed();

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


    PreserveRunPartyTraining();  /* HUB_PARTNER_RETURN */

    for(i = 0; i < PARTY_SIZE; ++i)
    {
        CopyMon(&gPlayerParty[i], &hub->playerParty[i], sizeof(gPlayerParty[i]));
    }

    for(i = 0; i < PARTY_SIZE; ++i)
    {
        if(GetMonData(&gPlayerParty[i], MON_DATA_SPECIES, NULL) == SPECIES_NONE)  /* MON_DATA_ACCESS */
            break;
    }
    gPlayerPartyCount = i;

    for(i = 0; i < DAYCARE_SLOT_COUNT; ++i)
    {
        CopyMon(&gRogueProgressPtr->daycarePokemon[i], &hub->daycarePokemon[i], sizeof(struct RogueDaycarePokemon));  /* DAYCARE_EXCHANGE HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
    }

    // Restore the default difficulty settings, in case the adventure overwrote anything
    memcpy(&gRogueProgressPtr->difficultyConfig, &hub->difficultyConfig, sizeof(hub->difficultyConfig));

    // Restore the exact stacks, including a full bag, under the current key.
    // Re-adding via AddBagItem can merge stacks or apply run capacity limits.
    for (bagItemIdx = 0; bagItemIdx < BAG_ITEM_CAPACITY; ++bagItemIdx)
    {
        struct ItemSlot *dst = &gSaveBlockWorldPtr->bagPockets[bagItemIdx];  /* HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
        dst->itemId = hub->bagItems[bagItemIdx].itemId;
        SetBagItemQuantity(&dst->quantity, hub->bagItems[bagItemIdx].quantity);
    }
    UpdateBagItemsPointers();
}

u16 SaveBlockRogue_GetHubBagItemIdAt(u16 index)  /* FOUR_SAVE_BLOCKS */
{
    if(index < ARRAY_COUNT(gSaveBlockRogue.hubReturn.bagItems))
    {
        return gSaveBlockRogue.hubReturn.bagItems[index].itemId;  /* HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
    }

    return ITEM_NONE;
}

u16 SaveBlockRogue_GetHubBagItemQuantityAt(u16 index)  /* FOUR_SAVE_BLOCKS */
{
    if(index < ARRAY_COUNT(gSaveBlockRogue.hubReturn.bagItems))
    {
        return gSaveBlockRogue.hubReturn.bagItems[index].quantity;  /* HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
    }

    return 0;
}