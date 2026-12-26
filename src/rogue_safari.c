#include "global.h"
#include "characters.h"
#include "constants/items.h"
#include "constants/layouts.h"

#include "event_data.h"
#include "event_object_movement.h"
#include "random.h"
#include "string_util.h"

#include "rogue_controller.h"
#include "rogue_followmon.h"
#include "rogue_gifts.h"
#include "rogue_pokedex.h"
#include "rogue_save.h"
#include "rogue_safari.h"

#define INVALID_SAFARI_MON_IDX 255  /* SAFARI_RETENTION SAFARI_RECONSTRUCTION */
STATIC_ASSERT(ROGUE_SAFARI_TOTAL_MONS < INVALID_SAFARI_MON_IDX, SafariIndexWidth);  /* SAFARI_RETENTION SAFARI_SELECTION */
STATIC_ASSERT(ROGUE_SAFARI_LEGENDS_START_INDEX > 0 && ROGUE_SAFARI_LEGENDS_START_INDEX < ROGUE_SAFARI_TOTAL_MONS, SafariRanges);  /* SAFARI_RETENTION */
STATIC_ASSERT(MAX_LEVEL * 2 / 5 + ROGUE_SAFARI_TOTAL_MONS / 2 <= 255, SafariPriorityWidth);  /* SAFARI_RETENTION */

struct SafariData
{
    u8 spawnIndex;
    u8 pendingBattleIdx;
    u8 slotToIndexMap[FOLLOWMON_MAX_SPAWN_SLOTS];
};

static EWRAM_DATA struct SafariData sSafariData = {0};

static void ZeroSafariMon(struct RogueSafariMon* mon);
static u8 AllocSafariMonSlotFor(struct BoxPokemon* mon);
// One write transfers the identity as well as the visible attributes.
static void PushBoxMonInternal(struct BoxPokemon* monToCopy, bool32 isLowPriority)
{
    u8 index;  /* MON_DATA_ACCESS */
    struct RogueSafariMon *writeMon;  /* SAFARI_RETENTION */
    if (monToCopy->species == SPECIES_NONE || monToCopy->isEgg)
        return;

    index = AllocSafariMonSlotFor(monToCopy);
    writeMon = &gRogueProgressPtr->safariMons[index];  /* SAFARI_RETENTION SAFARI_SELECTION FOUR_SAVE_BLOCKS */
    ZeroSafariMon(writeMon);
    RogueSafari_CopyToSafariMon(monToCopy, writeMon);

    if (isLowPriority)
    {
        // A declined catch is first in line for replacement when full.  [RUN_CATCH_FLOW]
        writeMon->priorityCounter = 0;
    }
    else
    {
        u8 metLevel = GetBoxMonData(monToCopy, MON_DATA_MET_LEVEL, NULL);
        u8 currentLevel = GetBoxMonData(monToCopy, MON_DATA_LEVEL, NULL);
        u8 levelsGained = currentLevel > metLevel ? currentLevel - metLevel : 0;

        // For each 5 levels we raise priority by 2
        // if we caught a mon at the very begining and took it to the end it would have +40 priority
        writeMon->priorityCounter = (levelsGained * 2) / 5;
    }

    if(writeMon->shinyFlag)
    {
        // Shinies will last much longer than regular mons
        writeMon->priorityCounter += ROGUE_SAFARI_TOTAL_MONS / 2;  /* SAFARI_RETENTION */
    }
}

void RogueSafari_PushMon(struct Pokemon* mon)
{
    if(!mon->rogueExtraData.isSafariIllegal)
    {
        PushBoxMonInternal(&mon->box, FALSE);

        // Just in case we somehow try to add this mon twice, don't
        mon->rogueExtraData.isSafariIllegal = TRUE;
    }
}

void RogueSafari_PushLowPriorityMon(struct Pokemon* mon)
{
    if(!mon->rogueExtraData.isSafariIllegal)
    {
        PushBoxMonInternal(&mon->box, TRUE);

        // Just in case we somehow try to add this mon twice, don't
        mon->rogueExtraData.isSafariIllegal = TRUE;
    }
}

void RogueSafari_PushBoxMon(struct BoxPokemon* monToCopy)
{
    PushBoxMonInternal(monToCopy, FALSE);
}

// Only real save slots own extensions. A caller converting a temporary  [MON_DATA_ACCESS]
// 32-byte record must never index either array with a stack address.
static u8 SafariSlot(const struct RogueSafariMon *entry)  /* SAFARI_RETENTION */
{
    u32 offset = (u32)entry - (u32)gRogueProgressPtr->safariMons;  /* SAFARI_RETENTION FOUR_SAVE_BLOCKS */
    if (offset >= sizeof(gRogueProgressPtr->safariMons) || offset % sizeof(*entry))
        return INVALID_SAFARI_MON_IDX;
    return offset / sizeof(*entry);
}

static void ZeroSafariMon(struct RogueSafariMon* mon)
{
    u8 i = SafariSlot(mon);
    if (i != INVALID_SAFARI_MON_IDX)
    {
        memset(&gSaveBlockRogue.safariCustom[i], 0, sizeof(struct SafariCustomization));  /* SAFARI_RECONSTRUCTION FOUR_SAVE_BLOCKS */
        memset(&gSaveBlockWorldPtr->safariTraining[i], 0, sizeof(struct SafariTraining));
    }
    memset(mon, 0, sizeof(*mon));
    mon->nickname[0] = EOS;
}

// This is shared by discarded catches, voluntary and automatic releases,
// replacement, the ending party and occupied run daycare slots. Priority
// chooses a destination and never changes the amount of data we save.
#define SAFARI_CUSTOM_TAG 0xC1  /* SAFARI_RECONSTRUCTION */
static void SaveCustomization(struct RogueSafariMon *entry, const struct BoxPokemon *b)  /* MON_DATA_ACCESS SAFARI_RETENTION SAFARI_RECONSTRUCTION UNIQUE_IDENTITY */
{
    u8 i = SafariSlot(entry);
    entry->hasCustomization = FALSE;
    if (i == INVALID_SAFARI_MON_IDX)
        return;

    // Leave the v9 move and PP Up fields zero. Only customMonId supplies permanent moves.  [SAFARI_RETENTION UNIQUE_IDENTITY]
    gSaveBlockRogue.safariCustom[i] = (struct SafariCustomization) {
        .hp = b->customHp, .atk = b->customAtk, .def = b->customDef,  /* UNIQUE_TYPES_AND_STATS */
        .speed = b->customSpeed, .spAtk = b->customSpAtk, .spDef = b->customSpDef,  /* UNIQUE_TYPES_AND_STATS */
        .type1 = b->customType1, .type2 = b->customType2,  /* UNIQUE_TYPES_AND_STATS */
        .tag = SAFARI_CUSTOM_TAG,  /* SAFARI_RECONSTRUCTION */
    };
    gSaveBlockWorldPtr->safariTraining[i] = (struct SafariTraining) {  /* FOUR_SAVE_BLOCKS */
        .hp = b->hpEV, .atk = b->attackEV, .def = b->defenseEV, .speed = b->speedEV,
        .spAtk = b->spAttackEV, .spDef = b->spDefenseEV,
        .friendship = b->friendship, .metLevel = b->metLevel,
    };
    entry->hasCustomization = TRUE;
}

void RogueSafari_RestoreCustomization(const struct RogueSafariMon *entry, struct BoxPokemon *b)  /* MON_DATA_ACCESS SAFARI_RETENTION SAFARI_RECONSTRUCTION UNIQUE_IDENTITY */
{
    u8 i = SafariSlot(entry);
    if (!entry->hasCustomization || i == INVALID_SAFARI_MON_IDX)
        return;
    const struct SafariCustomization *c = &gSaveBlockRogue.safariCustom[i];
    const struct SafariTraining *t = &gSaveBlockWorldPtr->safariTraining[i];
    // Existing v9 entries have no tag. Leave the species or Unique
    // reconstruction intact in that case, even if another slot was cleared.
    if (c->tag != SAFARI_CUSTOM_TAG)
        return;
    b->customHp = c->hp;  /* UNIQUE_TYPES_AND_STATS */
    b->customAtk = c->atk;  /* UNIQUE_TYPES_AND_STATS */
    b->customDef = c->def;  /* UNIQUE_TYPES_AND_STATS */
    b->customSpeed = c->speed;  /* UNIQUE_TYPES_AND_STATS */
    b->customSpAtk = c->spAtk;  /* UNIQUE_TYPES_AND_STATS */
    b->customSpDef = c->spDef;  /* UNIQUE_TYPES_AND_STATS */
    b->customType1 = c->type1;  /* UNIQUE_TYPES_AND_STATS */
    b->customType2 = c->type2;  /* UNIQUE_TYPES_AND_STATS */
    b->hpEV = t->hp;
    b->attackEV = t->atk;
    b->defenseEV = t->def;
    b->speedEV = t->speed;
    b->spAttackEV = t->spAtk;
    b->spDefenseEV = t->spDef;
    b->friendship = t->friendship;
    b->metLevel = t->metLevel;
    // Ignore equipped moves and PP Ups even in older tagged records.
}

// The two Safari selectors are independent. Match party navigation at
// either end and skip holes left by releases without moving any saved data.
s16 RogueSafari_NextOccupiedSlot(u8 index, s8 direction)  /* SAFARI_RETENTION SAFARI_SELECTION */
{
    s16 start = index < ROGUE_SAFARI_LEGENDS_START_INDEX ? 0 : ROGUE_SAFARI_LEGENDS_START_INDEX;  /* SAFARI_RETENTION */
    s16 end = start == 0 ? ROGUE_SAFARI_LEGENDS_START_INDEX : ROGUE_SAFARI_TOTAL_MONS;  /* SAFARI_RETENTION */
    s16 slot;

    if (index >= end || (direction != -1 && direction != 1))
        return -1;
    for (slot = index + direction; slot >= start && slot < end; slot += direction)
        if (gRogueProgressPtr->safariMons[slot].species != SPECIES_NONE)  /* SAFARI_RETENTION FOUR_SAVE_BLOCKS */
            return slot;
    return -1;
}

void RogueSafari_ResetSpawns()
{
    u8 i;

    sSafariData.spawnIndex = Random() % ROGUE_SAFARI_TOTAL_MONS;  /* SAFARI_RETENTION */
    sSafariData.pendingBattleIdx = INVALID_SAFARI_MON_IDX;

    for(i = 0; i < ARRAY_COUNT(sSafariData.slotToIndexMap); ++i)
    {
        sSafariData.slotToIndexMap[i] = INVALID_SAFARI_MON_IDX;
    }
}

#define COPY_MON_DATA(param, data) \
    temp = fromMon->param; \
    SetBoxMonData(toMon, data, &temp);

// Kleen | Expand the saved fields into a boxed Pokemon. Rebuild the innate after the  [DUAL_ABILITY_LOGIC]
// information used to choose it is available.
void RogueSafari_CopyFromSafariMon(struct RogueSafariMon* fromMon, struct BoxPokemon* toMon)
{
    u32 temp;

    COPY_MON_DATA(species, MON_DATA_SPECIES);

    COPY_MON_DATA(hpIV, MON_DATA_HP_IV);
    COPY_MON_DATA(attackIV, MON_DATA_ATK_IV);
    COPY_MON_DATA(defenseIV, MON_DATA_DEF_IV);
    COPY_MON_DATA(speedIV, MON_DATA_SPEED_IV);
    COPY_MON_DATA(spAttackIV, MON_DATA_SPATK_IV);
    COPY_MON_DATA(spDefenseIV, MON_DATA_SPDEF_IV);

    COPY_MON_DATA(pokeball, MON_DATA_POKEBALL);
    COPY_MON_DATA(abilityNum, MON_DATA_ABILITY_NUM);
    COPY_MON_DATA(genderFlag, MON_DATA_GENDER_FLAG);
    COPY_MON_DATA(shinyFlag, MON_DATA_IS_SHINY);
    COPY_MON_DATA(nature, MON_DATA_NATURE);

    SetBoxMonData(toMon, MON_DATA_NICKNAME, fromMon->nickname);
    SetNatureBoxMon(toMon, fromMon->nature);
    toMon->personality = fromMon->personality;  /* SAFARI_RETENTION */
    toMon->traits = fromMon->traits;
    toMon->markings = fromMon->markings;  /* PC_MARKING_BITS */
    toMon->teraType = fromMon->teraType;
    toMon->gigantamaxFactor = fromMon->gigantamaxFactor;
    toMon->innateActive = fromMon->innateActive;  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
}

#undef COPY_MON_DATA

#define COPY_MON_DATA(param, data) \
    temp = GetBoxMonData(fromMon, data, NULL); \
    toMon->param = temp

// Kleen | Safari keeps a smaller record than a PC box. Save the unlock flag here so the  [SAFARI_RETENTION SAFARI_RECONSTRUCTION]
// reverse conversion can recover the trait.
void RogueSafari_CopyToSafariMon(struct BoxPokemon* fromMon, struct RogueSafariMon* toMon)
{
    u8 nickname[POKEMON_NAME_LENGTH + 1] = {0};
    u32 temp;

    COPY_MON_DATA(species, MON_DATA_SPECIES);

    COPY_MON_DATA(hpIV, MON_DATA_HP_IV);
    COPY_MON_DATA(attackIV, MON_DATA_ATK_IV);
    COPY_MON_DATA(defenseIV, MON_DATA_DEF_IV);
    COPY_MON_DATA(speedIV, MON_DATA_SPEED_IV);
    COPY_MON_DATA(spAttackIV, MON_DATA_SPATK_IV);
    COPY_MON_DATA(spDefenseIV, MON_DATA_SPDEF_IV);

    COPY_MON_DATA(pokeball, MON_DATA_POKEBALL);
    COPY_MON_DATA(abilityNum, MON_DATA_ABILITY_NUM);
    COPY_MON_DATA(genderFlag, MON_DATA_GENDER_FLAG);
    COPY_MON_DATA(shinyFlag, MON_DATA_IS_SHINY);
    COPY_MON_DATA(nature, MON_DATA_NATURE);
    COPY_MON_DATA(innateActive, MON_DATA_INNATE_ACTIVE);  /* MON_DATA_ACCESS PERMANENT_INNATE SAFARI_RETENTION SAFARI_RECONSTRUCTION DUAL_ABILITY_LOGIC */
    toMon->personality = fromMon->personality;
    toMon->customMonId = RogueGift_GetCustomBoxMonId(fromMon);  /* SAFARI_RETENTION UNIQUE_IDENTITY */
    toMon->traits = fromMon->traits;
    toMon->markings = fromMon->markings;  /* PC_MARKING_BITS */
    toMon->teraType = fromMon->teraType;
    toMon->gigantamaxFactor = fromMon->gigantamaxFactor;
    // The getter writes an EOS after the ten stored bytes. Keep it out of priorityCounter.
    GetBoxMonData(fromMon, MON_DATA_NICKNAME, nickname);
    memcpy(toMon->nickname, nickname, sizeof(toMon->nickname));
    SaveCustomization(toMon, fromMon);  /* SAFARI_RETENTION SAFARI_RECONSTRUCTION UNIQUE_IDENTITY */
}

#undef COPY_MON_DATA

static bool8 IsMonAlreadySpawned(u8 safariIndex)
{
    u8 i;

    for(i = 0; i < ARRAY_COUNT(sSafariData.slotToIndexMap); ++i)
    {
        if(sSafariData.slotToIndexMap[i] == safariIndex)
            return TRUE;
    }

    return FALSE;
}

struct RogueSafariMon* RogueSafari_ChooseSafariMonForSlot(u8 slot)
{
    u8 i;

    for(i = 0; i < ROGUE_SAFARI_TOTAL_MONS; ++i)  /* SAFARI_RETENTION */
    {
        sSafariData.spawnIndex = (sSafariData.spawnIndex + 1) % ROGUE_SAFARI_LEGENDS_START_INDEX;  /* SAFARI_RETENTION */

        if(gRogueProgressPtr->safariMons[sSafariData.spawnIndex].species != SPECIES_NONE && !IsMonAlreadySpawned(sSafariData.spawnIndex))  /* SAFARI_RETENTION SAFARI_RECONSTRUCTION SAFARI_SELECTION FOUR_SAVE_BLOCKS */
        {
            sSafariData.slotToIndexMap[slot] = sSafariData.spawnIndex;
            return &gRogueProgressPtr->safariMons[sSafariData.spawnIndex];
        }
    }

    // Couldn't find a mon to spawn
    return NULL;
}

void RogueSafari_RemoveMonFromSlot(u8 slot)
{
    if(slot < ARRAY_COUNT(sSafariData.slotToIndexMap))
    {
        sSafariData.slotToIndexMap[slot] = INVALID_SAFARI_MON_IDX;
    }
}

struct RogueSafariMon* RogueSafari_GetSafariMonAt(u8 index)
{
    if(index < ARRAY_COUNT(sSafariData.slotToIndexMap))
    {
        u8 safariIndex = sSafariData.slotToIndexMap[index];

        if(safariIndex < ROGUE_SAFARI_TOTAL_MONS)  /* SAFARI_RETENTION */
            return &gRogueProgressPtr->safariMons[safariIndex];  /* SAFARI_RETENTION SAFARI_SELECTION FOUR_SAVE_BLOCKS */
    }

    return NULL;
}

void RogueSafari_ClearSafariMonAtIdx(u8 index)  /* SAFARI_RETENTION SAFARI_RECONSTRUCTION */
{
    if(index < ROGUE_SAFARI_TOTAL_MONS)  /* SAFARI_RETENTION */
    {
        u8 i;

        for(i = 0; i < ARRAY_COUNT(sSafariData.slotToIndexMap); ++i)
        {
            if(sSafariData.slotToIndexMap[i] == index)
                sSafariData.slotToIndexMap[i] = INVALID_SAFARI_MON_IDX;
        }

        ZeroSafariMon(&gRogueProgressPtr->safariMons[index]);  /* SAFARI_RETENTION SAFARI_SELECTION FOUR_SAVE_BLOCKS */
        
        if(sSafariData.pendingBattleIdx == index)
            sSafariData.pendingBattleIdx = INVALID_SAFARI_MON_IDX;
    }
}

void RogueSafari_EnqueueBattleMon(u8 slot)
{
    AGB_ASSERT(slot < ARRAY_COUNT(sSafariData.slotToIndexMap));

    if(slot < ARRAY_COUNT(sSafariData.slotToIndexMap))
    {
        sSafariData.pendingBattleIdx = sSafariData.slotToIndexMap[slot];
    }
}

void RogueSafari_EnqueueBattleMonByIndex(u8 index)
{
    sSafariData.pendingBattleIdx = index;
}

u8 RogueSafari_GetPendingBattleMonIdx()
{
    return sSafariData.pendingBattleIdx;
}

struct RogueSafariMon* RogueSafari_GetPendingBattleMon()
{
    u8 safariIndex = sSafariData.pendingBattleIdx;

    if(safariIndex < ROGUE_SAFARI_TOTAL_MONS)  /* SAFARI_RETENTION */
        return &gRogueProgressPtr->safariMons[safariIndex];  /* SAFARI_RETENTION SAFARI_SELECTION FOUR_SAVE_BLOCKS */

    return NULL;
}

// Kleen | Ordinary and legendary catches have separate ranges. Prefer empty space, then
// compare priority within that range. A random starting point avoids always breaking ties
// at the first slot.
static u8 AllocSafariMonSlotFor(struct BoxPokemon* mon)
{
    u8 i;
    u16 species = GetBoxMonData(mon, MON_DATA_SPECIES, NULL);  /* MON_DATA_ACCESS */

    u8 startIndex = RoguePokedex_IsSpeciesLegendary(species) ? ROGUE_SAFARI_LEGENDS_START_INDEX : 0;  /* SAFARI_RETENTION */
    u8 endIndex = RoguePokedex_IsSpeciesLegendary(species) ? (ROGUE_SAFARI_TOTAL_MONS - 1) : ROGUE_SAFARI_LEGENDS_START_INDEX - 1;  /* SAFARI_RETENTION */

    for(i = startIndex; i <= endIndex; ++i)
    {
        if(gRogueProgressPtr->safariMons[i].species == SPECIES_NONE)  /* SAFARI_RETENTION FOUR_SAVE_BLOCKS */
        {
            // There is a free slot here
            return i;
        }
    }

    // If we got here, that means we need to get rid of a mon and take it's slot
    {
        u8 lowestPriority = 255;
        u16 idx, offset;

        // Count down priorities
        for(i = startIndex; i <= endIndex; ++i)
        {
            if(gRogueProgressPtr->safariMons[i].priorityCounter != 0)  /* MON_DATA_ACCESS SAFARI_RETENTION FOUR_SAVE_BLOCKS */
                --gRogueProgressPtr->safariMons[i].priorityCounter;

            // Keep track of lowest priority in case there isn't a free slot
            lowestPriority = min(lowestPriority, gRogueProgressPtr->safariMons[i].priorityCounter);
        }

        offset = Random();

        // Find first mon of priority and give back it's slot
        for(i = startIndex; i <= endIndex; ++i)
        {
            idx = startIndex + (offset + i - startIndex) % (endIndex - startIndex + 1);

            if(gRogueProgressPtr->safariMons[idx].priorityCounter == lowestPriority)  /* SAFARI_RETENTION FOUR_SAVE_BLOCKS */
            {
                return idx;
            }
        }
    }

    // Should never reach here
    AGB_ASSERT(FALSE);
    return 0;
}

u16 RogueSafari_GetActivePokeballType()
{
    if(Rogue_IsCatchingContestActive())
    {
        return ITEM_CATCHING_CONTEST_POKEBALL;
    }
    else
    {
        u16 itemId = VarGet(VAR_ROGUE_SAFARI_BALL_TYPE);

        if(itemId >= FIRST_BALL && itemId <= LAST_BALL)
            return itemId;

        return ITEM_POKE_BALL;
    }
}

void RogueSafari_SetActivePokeballType(u16 itemId)
{
    VarSet(VAR_ROGUE_SAFARI_BALL_TYPE, itemId);
}

// Kleen | Move surviving records together within the supplied range. This closes gaps left  [SAFARI_SELECTION]
// by releases without crossing the boundary between the two groups.
static void CompactEmptyEntriesInternal(u8 fromIndex, u8 toIndex)
{
    u8 i;
    u8 write = fromIndex;

    for(i = fromIndex; i <= toIndex; ++i)
    {
        if(gRogueProgressPtr->safariMons[i].species != SPECIES_NONE)  /* SAFARI_RETENTION FOUR_SAVE_BLOCKS */
        {
            if(write != i)
            {
                // Advance all parts of one record before clearing the tail.
                gSaveBlockRogue.safariCustom[write] = gSaveBlockRogue.safariCustom[i];  /* SAFARI_RECONSTRUCTION FOUR_SAVE_BLOCKS */
                gSaveBlockWorldPtr->safariTraining[write] = gSaveBlockWorldPtr->safariTraining[i];
                memcpy(&gRogueProgressPtr->safariMons[write], &gRogueProgressPtr->safariMons[i], sizeof(struct RogueSafariMon));
            }

            ++write;
        }
    }

    for(i = write; i <= toIndex; ++i)
    {
        ZeroSafariMon(&gRogueProgressPtr->safariMons[i]);  /* SAFARI_RETENTION FOUR_SAVE_BLOCKS */
    }
}

// Kleen | Compact each group separately. Otherwise the first legendary could slide into the
// last free ordinary slot.
void RogueSafari_CompactEmptyEntries()
{
    CompactEmptyEntriesInternal(0, ROGUE_SAFARI_LEGENDS_START_INDEX - 1);  /* SAFARI_RETENTION */
    CompactEmptyEntriesInternal(ROGUE_SAFARI_LEGENDS_START_INDEX, ROGUE_SAFARI_TOTAL_MONS - 1);  /* SAFARI_RETENTION */

    if(gMapHeader.mapLayoutId == LAYOUT_ROGUE_AREA_SAFARI_ZONE || gMapHeader.mapLayoutId == LAYOUT_ROGUE_AREA_SAFARI_ZONE_TUTORIAL)
    {
        u32 i;
        RogueSafari_ResetSpawns();

        for(i = 0; i < OBJECT_EVENTS_COUNT; ++i)
        {
            if(gObjectEvents[i].active && FollowMon_IsMonObject(&gObjectEvents[i], TRUE))
                RemoveObjectEvent(&gObjectEvents[i]);
        }
    }
}