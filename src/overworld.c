#include "global.h"
#include "overworld.h"
#include "packed_overworld.h"
#include "battle_pyramid.h"
#include "battle_setup.h"
#include "berry.h"
#include "bg.h"
#include "cable_club.h"
#include "clock.h"
#include "event_data.h"
#include "event_object_movement.h"
#include "event_scripts.h"
#include "field_camera.h"
#include "field_effect_helpers.h"
#include "field_control_avatar.h"
#include "field_effect.h"
#include "field_message_box.h"
#include "field_player_avatar.h"
#include "field_screen_effect.h"
#include "field_special_scene.h"
#include "field_specials.h"
#include "field_tasks.h"
#include "field_weather.h"
#include "fieldmap.h"
#include "fldeff.h"
#include "gpu_regs.h"
#include "heal_location.h"
#include "io_reg.h"
#include "link.h"
#include "link_rfu.h"
#include "load_save.h"
#include "main.h"
#include "malloc.h"
#include "m4a.h"
#include "map_name_popup.h"
#include "match_call.h"
#include "menu.h"
#include "metatile_behavior.h"
#include "mirage_tower.h"
#include "money.h"
#include "new_game.h"
#include "palette.h"
#include "play_time.h"
#include "random.h"
#include "roamer.h"
#include "rotating_gate.h"
#include "safari_zone.h"
#include "save.h"
#include "save_location.h"
#include "script.h"
#include "script_pokemon_util.h"
#include "sound.h"
#include "start_menu.h"
#include "task.h"
#include "tileset_anims.h"
#include "time_events.h"
#include "trainer_hill.h"
#include "trainer_pokemon_sprites.h"
#include "scanline_effect.h"
#include "wild_encounter.h"
#include "vs_seeker.h"
#include "frontier_util.h"
#include "follow_me.h"
#include "constants/abilities.h"
#include "constants/layouts.h"
#include "constants/map_types.h"
#include "constants/metatile_behaviors.h"
#include "constants/region_map_sections.h"
#include "constants/songs.h"
#include "constants/trainer_hill.h"
#include "constants/weather.h"
#include "constants/event_object_movement.h"
#include "constants/event_objects.h"

#include "constants/heal_locations.h"

#include "rogue_assistant.h"
#include "rogue_automation.h"
#include "rogue_campaign.h"
#include "rogue_charms.h"
#include "rogue_controller.h"
#include "rogue_debug.h"
#include "rogue_followmon.h"
#include "rogue_quest.h"
#include "rogue_popup.h"
#include "rogue_ridemon.h"


struct CableClubPlayer
{
    u8 playerId;
    u8 isLocalPlayer;
    u8 movementMode;
    u8 facing;
    struct MapPosition pos;
    u16 metatileBehavior;
};

#define PLAYER_LINK_STATE_IDLE 0x80
#define PLAYER_LINK_STATE_BUSY 0x81
#define PLAYER_LINK_STATE_READY 0x82
#define PLAYER_LINK_STATE_EXITING_ROOM 0x83

#define FACING_NONE 0
#define FACING_UP 1
#define FACING_DOWN 2
#define FACING_LEFT 3
#define FACING_RIGHT 4
#define FACING_FORCED_UP 7
#define FACING_FORCED_DOWN 8
#define FACING_FORCED_LEFT 9
#define FACING_FORCED_RIGHT 10

extern const struct MapLayout *const gMapLayouts[];
extern const struct MapHeader *const *const gMapGroups[];

static void Overworld_ResetStateAfterWhiteOut(void);
static void CB2_ReturnToFieldLocal(void);
static void CB2_ReturnToFieldLink(void);
static void CB2_LoadMapOnReturnToFieldCableClub(void);
static void CB2_LoadMap2(void);
static void VBlankCB_Field(void);
static void SpriteCB_LinkPlayer(struct Sprite *);
static void ChooseAmbientCrySpecies(void);
static void DoMapLoadLoop(u8 *);
static bool32 LoadMapInStepsLocal(u8 *, bool32);
static bool32 LoadMapInStepsLink(u8 *);
static bool32 ReturnToFieldLocal(u8 *);
static bool32 ReturnToFieldLink(u8 *);
static void InitObjectEventsLink(void);
static void InitObjectEventsLocal(void);
static void InitOverworldGraphicsRegisters(void);
static u8 GetSpriteForLinkedPlayer(u8);
static u16 KeyInterCB_SendNothing(u32);
static void ResetMirageTowerAndSaveBlockPtrs(void);
static void ResetScreenForMapLoad(void);
static void OffsetCameraFocusByLinkPlayerId(void);
static void SpawnLinkPlayers(void);
static void SetCameraToTrackGuestPlayer(void);
static void ResumeMap(bool32);
static void SetCameraToTrackPlayer(void);
static void InitObjectEventsReturnToField(void);
static void InitViewGraphics(void);
static void SetCameraToTrackGuestPlayer_2(void);
static void CreateLinkPlayerSprites(void);
static void ClearAllPlayerKeys(void);
static void ResetAllPlayerLinkStates(void);
static void UpdateHeldKeyCode(u16);
static void UpdateAllLinkPlayers(u16 *, s32);
static u8 FlipVerticalAndClearForced(u8, u8);
static u8 LinkPlayerGetCollision(u8, u8, s16, s16);
static void CreateLinkPlayerSprite(u8, u8);
static void GetLinkPlayerCoords(u8, s16 *, s16 *);
static u8 GetLinkPlayerFacingDirection(u8);
static u8 GetLinkPlayerElevation(u8);
static u8 GetLinkPlayerIdAt(s16, s16);
static void SetPlayerFacingDirection(u8, u8);
static void ZeroObjectEvent(struct ObjectEvent *);
static void SpawnLinkPlayerObjectEvent(u8, s16, s16, u8);
static void InitLinkPlayerObjectEventPos(struct ObjectEvent *, s16, s16);
static u8 GetSpriteForLinkedPlayer(u8);
static void RunTerminateLinkScript(void);
static u32 GetLinkSendQueueLength(void);
static void ZeroLinkPlayerObjectEvent(struct LinkPlayerObjectEvent *);
static const u8 *TryInteractWithPlayer(struct CableClubPlayer *);
static void InitLinkPlayerQueueScript(void);
static void InitLinkRoomStartMenuScript(void);
static void RunInteractLocalPlayerScript(const u8 *);
static void RunConfirmLeaveCableClubScript(void);
static void InitMenuBasedScript(const u8 *);
static void LoadCableClubPlayer(s32, s32, struct CableClubPlayer *);
static bool32 IsCableClubPlayerUnfrozen(struct CableClubPlayer *);
static bool32 CanCableClubPlayerPressStart(struct CableClubPlayer *);
static const u8 *TryGetTileEventScript(struct CableClubPlayer *);
static bool32 PlayerIsAtSouthExit(struct CableClubPlayer *);
static const u8 *TryInteractWithPlayer(struct CableClubPlayer *);
static u16 KeyInterCB_DeferToRecvQueue(u32);
static u16 KeyInterCB_DeferToSendQueue(u32);
static void ResetPlayerHeldKeys(u16 *);
static u16 KeyInterCB_SelfIdle(u32);
static u16 KeyInterCB_DeferToEventScript(u32);
static u16 GetDirectionForDpadKey(u16);
static void CB1_OverworldLink(void);
static void SetKeyInterceptCallback(u16 (*func)(u32));
static void SetFieldVBlankCallback(void);
static void FieldClearVBlankHBlankCallbacks(void);
static void TransitionMapMusic(void);
static u8 GetAdjustedInitialTransitionFlags(struct InitialPlayerAvatarState *, u16, u8);
static u8 GetAdjustedInitialDirection(struct InitialPlayerAvatarState *, u8, u16, u8);
static u16 GetCenterScreenMetatileBehavior(void);

static void *sUnusedOverworldCallback;
static u8 sPlayerLinkStates[MAX_LINK_PLAYERS];
// This callback is called with a player's key code. It then returns an
// adjusted key code, effectively intercepting the input before anything
// can process it.
static u16 (*sPlayerKeyInterceptCallback)(u32);
static bool8 sReceivingFromLink;
static u8 sRfuKeepAliveTimer;

u16 *gOverworldTilemapBuffer_Bg2;
u16 *gOverworldTilemapBuffer_Bg1;
u16 *gOverworldTilemapBuffer_Bg3;
u16 gHeldKeyCodeToSend;
void (*gFieldCallback)(void);
bool8 (*gFieldCallback2)(void);
u8 gLocalLinkPlayerId; // This is our player id in a multiplayer mode.
u8 gFieldLinkPlayerCount;

EWRAM_DATA static u8 sObjectEventLoadFlag = 0;
EWRAM_DATA struct WarpData gLastUsedWarp = {0};
EWRAM_DATA static struct WarpData sWarpDestination = {0};  // new warp position
EWRAM_DATA static struct WarpData sFixedDiveWarp = {0};
EWRAM_DATA static struct WarpData sFixedHoleWarp = {0};
EWRAM_DATA static u16 sLastMapSectionId = 0;
EWRAM_DATA static struct InitialPlayerAvatarState sInitialPlayerAvatarState = {0};
EWRAM_DATA static u16 sAmbientCrySpecies = 0;
EWRAM_DATA static bool8 sIsAmbientCryWaterMon = FALSE;
EWRAM_DATA struct LinkPlayerObjectEvent gLinkPlayerObjectEvents[4] = {0};

static const struct WarpData sDummyWarpData =
{
    .mapGroup = MAP_GROUP(UNDEFINED),
    .mapNum = MAP_NUM(UNDEFINED),
    .warpId = WARP_ID_NONE,
    .x = -1,
    .y = -1,
};

static const u32 sUnusedData[] =
{
    1200, 3600, 1200, 2400, 50, 80, -44, 44
};

const struct UCoords32 gDirectionToVectors[] =
{
    [DIR_NONE] =
    {
        .x =  0,
        .y =  0,
    },
    [DIR_SOUTH] =
    {
        .x =  0,
        .y =  1,
    },
    [DIR_NORTH] =
    {
        .x =  0,
        .y = -1,
    },
    [DIR_WEST] =
    {
        .x = -1,
        .y =  0,
    },
    [DIR_EAST] =
    {
        .x =  1,
        .y =  0,
    },
    [DIR_SOUTHWEST] =
    {
        .x = -1,
        .y =  1,
    },
    [DIR_SOUTHEAST] =
    {
        .x =  1,
        .y =  1,
    },
    [DIR_NORTHWEST] =
    {
        .x = -1,
        .y = -1,
    },
    [DIR_NORTHEAST] =
    {
        .x =  1,
        .y = -1,
    },
};

static const struct BgTemplate sOverworldBgTemplates[] =
{
    {
        .bg = 0,
        .charBaseIndex = 2,
        .mapBaseIndex = 31,
        .screenSize = 0,
        .paletteMode = 0,
        .priority = 0,
        .baseTile = 0
    },
    {
        .bg = 1,
        .charBaseIndex = 0,
        .mapBaseIndex = 29,
        .screenSize = 0,
        .paletteMode = 0,
        .priority = 1,
        .baseTile = 0
    },
    {
        .bg = 2,
        .charBaseIndex = 0,
        .mapBaseIndex = 28,
        .screenSize = 0,
        .paletteMode = 0,
        .priority = 2,
        .baseTile = 0
    },
    {
        .bg = 3,
        .charBaseIndex = 0,
        .mapBaseIndex = 30,
        .screenSize = 0,
        .paletteMode = 0,
        .priority = 3,
        .baseTile = 0
    }
};

static const struct ScanlineEffectParams sFlashEffectParams =
{
    &REG_WIN0H,
    ((DMA_ENABLE | DMA_START_HBLANK | DMA_REPEAT | DMA_DEST_RELOAD) << 16) | 1,
    1,
    0,
};

static u8 MovementEventModeCB_Normal(struct LinkPlayerObjectEvent *, struct ObjectEvent *, u8);
static u8 MovementEventModeCB_Ignored(struct LinkPlayerObjectEvent *, struct ObjectEvent *, u8);
static u8 MovementEventModeCB_Scripted(struct LinkPlayerObjectEvent *, struct ObjectEvent *, u8);

static u8 (*const sLinkPlayerMovementModes[])(struct LinkPlayerObjectEvent *, struct ObjectEvent *, u8) =
{
    [MOVEMENT_MODE_FREE]     = MovementEventModeCB_Normal,
    [MOVEMENT_MODE_FROZEN]   = MovementEventModeCB_Ignored,
    [MOVEMENT_MODE_SCRIPTED] = MovementEventModeCB_Scripted,
};

static u8 FacingHandler_DoNothing(struct LinkPlayerObjectEvent *, struct ObjectEvent *, u8);
static u8 FacingHandler_DpadMovement(struct LinkPlayerObjectEvent *, struct ObjectEvent *, u8);
static u8 FacingHandler_ForcedFacingChange(struct LinkPlayerObjectEvent *, struct ObjectEvent *, u8);

// These handlers return TRUE if the movement was scripted and successful, and FALSE otherwise.
static bool8 (*const sLinkPlayerFacingHandlers[])(struct LinkPlayerObjectEvent *, struct ObjectEvent *, u8) =
{
    FacingHandler_DoNothing,
    FacingHandler_DpadMovement,
    FacingHandler_DpadMovement,
    FacingHandler_DpadMovement,
    FacingHandler_DpadMovement,
    FacingHandler_DoNothing,
    FacingHandler_DoNothing,
    FacingHandler_ForcedFacingChange,
    FacingHandler_ForcedFacingChange,
    FacingHandler_ForcedFacingChange,
    FacingHandler_ForcedFacingChange,
};

static void MovementStatusHandler_EnterFreeMode(struct LinkPlayerObjectEvent *, struct ObjectEvent *);
static void MovementStatusHandler_TryAdvanceScript(struct LinkPlayerObjectEvent *, struct ObjectEvent *);

// These handlers are run after an attempted movement.
static void (*const sMovementStatusHandler[])(struct LinkPlayerObjectEvent *, struct ObjectEvent *) =
{
    // FALSE:
    MovementStatusHandler_EnterFreeMode,
    // TRUE:
    MovementStatusHandler_TryAdvanceScript,
};

// code
void DoWhiteOut(void)
{
    RunScriptImmediately(EventScript_WhiteOut);
    if (B_WHITEOUT_MONEY == GEN_3)
        SetMoney(&gSaveBlockWorldPtr->money, GetMoney(&gSaveBlockWorldPtr->money) / 2);  /* FOUR_SAVE_BLOCKS */
    HealPlayerParty();
    Overworld_ResetStateAfterWhiteOut();

    if(Rogue_IsRunActive() && (IsCharmActive(EFFECT_EXTRA_LIFE) || IsCharmActive(EFFECT_INFINITE_EXTRA_LIFE)))
    {
        Rogue_ExecuteExtraLife();
    }
    else
    {
        SetWarpDestinationToLastHealLocation();
    }
    
    WarpIntoMap();
}

void Overworld_ResetStateAfterFly(void)
{
    ResetInitialPlayerAvatarState();
    FlagClear(FLAG_SYS_CYCLING_ROAD);
    FlagClear(FLAG_SYS_CRUISE_MODE);
    FlagClear(FLAG_SYS_SAFARI_MODE);
    FlagClear(FLAG_SYS_USE_STRENGTH);
    FlagClear(FLAG_SYS_USE_FLASH);
}

void Overworld_ResetStateAfterTeleport(void)
{
    ResetInitialPlayerAvatarState();
    FlagClear(FLAG_SYS_CYCLING_ROAD);
    FlagClear(FLAG_SYS_CRUISE_MODE);
    FlagClear(FLAG_SYS_SAFARI_MODE);
    FlagClear(FLAG_SYS_USE_STRENGTH);
    FlagClear(FLAG_SYS_USE_FLASH);
    RunScriptImmediately(EventScript_ResetMrBriney);
}

void Overworld_ResetStateAfterDigEscRope(void)
{
    ResetInitialPlayerAvatarState();
    FlagClear(FLAG_SYS_CYCLING_ROAD);
    FlagClear(FLAG_SYS_CRUISE_MODE);
    FlagClear(FLAG_SYS_SAFARI_MODE);
    FlagClear(FLAG_SYS_USE_STRENGTH);
    FlagClear(FLAG_SYS_USE_FLASH);
}

#if B_RESET_FLAGS_VARS_AFTER_WHITEOUT  == TRUE
    void Overworld_ResetBattleFlagsAndVars(void)
{
    #if VAR_TERRAIN != 0
        VarSet(VAR_TERRAIN, 0);
    #endif

    #if B_VAR_WILD_AI_FLAGS != 0
        VarSet(B_VAR_WILD_AI_FLAGS,0);
    #endif

    FlagClear(B_FLAG_INVERSE_BATTLE);
    FlagClear(B_FLAG_FORCE_DOUBLE_WILD);
    FlagClear(B_SMART_WILD_AI_FLAG);
    FlagClear(B_FLAG_NO_BAG_USE);
    FlagClear(B_FLAG_NO_CATCHING);
    FlagClear(B_FLAG_DYNAMAX_BATTLE);
    FlagClear(B_FLAG_SKY_BATTLE);
}
#endif

static void Overworld_ResetStateAfterWhiteOut(void)
{
    ResetInitialPlayerAvatarState();
    FlagClear(FLAG_SYS_CYCLING_ROAD);
    FlagClear(FLAG_SYS_CRUISE_MODE);
    FlagClear(FLAG_SYS_SAFARI_MODE);
    FlagClear(FLAG_SYS_USE_STRENGTH);
    FlagClear(FLAG_SYS_USE_FLASH);
    if (B_RESET_FLAGS_VARS_AFTER_WHITEOUT == TRUE)
        Overworld_ResetBattleFlagsAndVars();

    FollowMe_TryRemoveFollowerOnWhiteOut();
}

static void UpdateMiscOverworldStates(void)
{
    FlagClear(FLAG_SYS_SAFARI_MODE);
    ChooseAmbientCrySpecies();
    ResetCyclingRoadChallengeData();
    UpdateLocationHistoryForRoamer();
    RoamerMoveToOtherLocationSet();
}

void ResetGameStats(void)
{
    s32 i;

    for (i = 0; i < NUM_GAME_STATS; i++)
        SetGameStat(i, 0);
}

void IncrementGameStat(u8 index)
{
    if (index < NUM_USED_GAME_STATS)
    {
        u32 statVal = GetGameStat(index);
        if (statVal < 0xFFFFFF)
            statVal++;
        else
            statVal = 0xFFFFFF;

        Rogue_CampaignNotify_StatIncrement(index);

        SetGameStat(index, statVal);
    }
}

void IncrementGameStatBy(u8 index, u32 amount)
{
    if (index < NUM_USED_GAME_STATS)
    {
        u32 statVal = GetGameStat(index);
        if (statVal + amount < 0xFFFFFF)
            statVal += amount;
        else
            statVal = 0xFFFFFF;

        Rogue_CampaignNotify_StatIncrement(index);

        SetGameStat(index, statVal);
    }
}

u32 GetGameStat(u8 index)
{
    if (index >= NUM_USED_GAME_STATS)
        return 0;

    return gSaveBlockWorldPtr->gameStats[index] ^ gSaveBlockPlayerPtr->encryptionKey;  /* FOUR_SAVE_BLOCKS */
}

void SetGameStat(u8 index, u32 value)
{
    if (index < NUM_USED_GAME_STATS)
        gSaveBlockWorldPtr->gameStats[index] = value ^ gSaveBlockPlayerPtr->encryptionKey;
}

void ApplyNewEncryptionKeyToGameStats(u32 newKey)
{
    u8 i;

    for (i = 0; i < NUM_GAME_STATS; i++)
        ApplyNewEncryptionKeyToWord(&gSaveBlockWorldPtr->gameStats[i], newKey);
}

void LoadObjEventTemplatesFromHeader(void)
{
    u8 objectCount = min(gMapHeader.events->objectEventCount, OBJECT_EVENT_TEMPLATES_COUNT);

    // Clear map object templates
    CpuFill32(0, gSaveBlockWorldPtr->objectEventTemplates, sizeof(gSaveBlockWorldPtr->objectEventTemplates));  /* FOUR_SAVE_BLOCKS */

    // Kleen | Empty maps can have a null event list. Never ask the BIOS
    // to read it, and cap a custom map's copy at the actual save capacity.
    if (objectCount != 0)
        CpuCopy32(gMapHeader.events->objectEvents,
                  gSaveBlockWorldPtr->objectEventTemplates,
                  objectCount * sizeof(struct ObjectEventTemplate));

    Rogue_ModifyObjectEvents(&gMapHeader, FALSE, gSaveBlockWorldPtr->objectEventTemplates, &objectCount, ARRAY_COUNT(gSaveBlockWorldPtr->objectEventTemplates));
    gSaveBlockWorldPtr->objectEventTemplatesCount = objectCount;
}

void LoadSaveblockObjEventScripts(void)
{
    const struct ObjectEventTemplate *mapHeaderObjTemplates = gMapHeader.events->objectEvents;
    struct ObjectEventTemplate *savObjTemplates = gSaveBlockWorldPtr->objectEventTemplates;
    u8 objectCount = min(gSaveBlockWorldPtr->objectEventTemplatesCount, OBJECT_EVENT_TEMPLATES_COUNT);
    u32 mapCount = gMapHeader.events->objectEventCount;
    u32 i, j;

    // Kleen | The save has room for 64 objects, but the ROM contains
    // only the map's actual templates (14 on the Game Show stage).
    // Route filtering can shift indices. Try the common same-index
    // match first, then search only this map for the local ID.
    for (i = 0; i < objectCount; i++)
    {
        j = i;
        if (j >= mapCount || savObjTemplates[i].localId != mapHeaderObjTemplates[j].localId)
        {
            for (j = 0; j < mapCount; j++)
                if (savObjTemplates[i].localId == mapHeaderObjTemplates[j].localId)
                    break;
        }
        // A removed object must never execute an address from the previous
        // ROM. Dynamic rooms and decorations refresh their scripts below.
        savObjTemplates[i].script = j < mapCount ? mapHeaderObjTemplates[j].script : NULL;
    }

    Rogue_ModifyObjectEvents(&gMapHeader, TRUE, savObjTemplates, &objectCount, ARRAY_COUNT(gSaveBlockWorldPtr->objectEventTemplates));  /* FOUR_SAVE_BLOCKS */
    gSaveBlockWorldPtr->objectEventTemplatesCount = objectCount;
}

void SetObjEventTemplateCoords(u8 localId, s16 x, s16 y)
{
    s32 i;
    struct ObjectEventTemplate *savObjTemplates = gSaveBlockWorldPtr->objectEventTemplates;

    for (i = 0; i < OBJECT_EVENT_TEMPLATES_COUNT; i++)
    {
        struct ObjectEventTemplate *objectEventTemplate = &savObjTemplates[i];
        if (objectEventTemplate->localId == localId)
        {
            objectEventTemplate->x = x;
            objectEventTemplate->y = y;
            return;
        }
    }
}

void SetObjEventTemplateMovementType(u8 localId, u8 movementType)
{
    s32 i;

    struct ObjectEventTemplate *savObjTemplates = gSaveBlockWorldPtr->objectEventTemplates;  /* FOUR_SAVE_BLOCKS */
    for (i = 0; i < OBJECT_EVENT_TEMPLATES_COUNT; i++)
    {
        struct ObjectEventTemplate *objectEventTemplate = &savObjTemplates[i];
        if (objectEventTemplate->localId == localId)
        {
            objectEventTemplate->movementType = movementType;
            return;
        }
    }
}

static void InitMapView(void)
{
    ResetFieldCamera();
    CopyMapTilesetsToVram(gMapHeader.mapLayout);
    LoadMapTilesetPalettes(gMapHeader.mapLayout);
    DrawWholeMapView();
    InitTilesetAnimations();
}

const struct MapLayout *GetMapLayout(u16 mapLayoutId)
{
    return gMapLayouts[mapLayoutId - 1];
}

void ApplyCurrentWarp(void)
{
    gLastUsedWarp = gSaveBlockWorldPtr->location;  /* FOUR_SAVE_BLOCKS */
    gSaveBlockWorldPtr->location = sWarpDestination;
    sFixedDiveWarp = sDummyWarpData;
    sFixedHoleWarp = sDummyWarpData;
}

static void ClearDiveAndHoleWarps(void)
{
    sFixedDiveWarp = sDummyWarpData;
    sFixedHoleWarp = sDummyWarpData;
}

static void SetWarpData(struct WarpData *warp, s8 mapGroup, s8 mapNum, s8 warpId, s8 x, s8 y)
{
    warp->mapGroup = mapGroup;
    warp->mapNum = mapNum;
    warp->warpId = warpId;
    warp->x = x;
    warp->y = y;

    //Rogue_OnSetWarpData(warp);
}

static bool32 IsDummyWarp(struct WarpData *warp)
{
    if (warp->mapGroup != (s8)MAP_GROUP(UNDEFINED))
        return FALSE;
    else if (warp->mapNum != (s8)MAP_NUM(UNDEFINED))
        return FALSE;
    else if (warp->warpId != WARP_ID_NONE)
        return FALSE;
    else if (warp->x != -1)
        return FALSE;
    else if (warp->y != -1)
        return FALSE;
    else
        return TRUE;
}

struct MapHeader const *const Overworld_GetMapHeaderByGroupAndId(u16 mapGroup, u16 mapNum)
{
    return gMapGroups[mapGroup][mapNum];
}

struct MapHeader const *const GetDestinationWarpMapHeader(void)
{
    return Overworld_GetMapHeaderByGroupAndId(sWarpDestination.mapGroup, sWarpDestination.mapNum);
}

static void LoadCurrentMapData(void)
{
    sLastMapSectionId = gMapHeader.regionMapSectionId;
    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(gSaveBlockWorldPtr->location.mapGroup, gSaveBlockWorldPtr->location.mapNum);  /* FOUR_SAVE_BLOCKS */
    gSaveBlockWorldPtr->mapLayoutId = gMapHeader.mapLayoutId;
    gMapHeader.mapLayout = GetMapLayout(gMapHeader.mapLayoutId);

    Rogue_ModifyMapHeader(&gMapHeader);
}

static void LoadSaveblockMapHeader(void)
{
    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(gSaveBlockWorldPtr->location.mapGroup, gSaveBlockWorldPtr->location.mapNum);
    gMapHeader.mapLayout = GetMapLayout(gMapHeader.mapLayoutId);

    Rogue_ModifyMapHeader(&gMapHeader);
}

static void SetPlayerCoordsFromWarp(void)
{
    if (gSaveBlockWorldPtr->location.warpId >= 0 && gSaveBlockWorldPtr->location.warpId < gMapHeader.events->warpCount)
    {
        // warpId is a valid warp for this map, use the coords of that warp.
        gSaveBlockWorldPtr->pos.x = gMapHeader.events->warps[gSaveBlockWorldPtr->location.warpId].x;
        gSaveBlockWorldPtr->pos.y = gMapHeader.events->warps[gSaveBlockWorldPtr->location.warpId].y;
    }
    else if (gSaveBlockWorldPtr->location.x >= 0 && gSaveBlockWorldPtr->location.y >= 0)  /* FOUR_SAVE_BLOCKS */
    {
        // Invalid warpId given. The given coords are valid, use those instead.
        // WARP_ID_NONE is used to reach this intentionally.
        gSaveBlockWorldPtr->pos.x = gSaveBlockWorldPtr->location.x;
        gSaveBlockWorldPtr->pos.y = gSaveBlockWorldPtr->location.y;
    }
    else
    {
        // Invalid warpId and coords given. Put player in center of map.
        gSaveBlockWorldPtr->pos.x = gMapHeader.mapLayout->width / 2;
        gSaveBlockWorldPtr->pos.y = gMapHeader.mapLayout->height / 2;
    }
}

void WarpIntoMap(void)
{
    // Kleen | The Town Map and scripted warps can skip the step/door hooks.  [RIDE_WARP]
    // Once the warp commits, land before replacing the old rider's object so
    // its shadow and reflection are restored too. A mounted field reload
    // explicitly keeps the ride, and cancelling a menu never reaches here.
    if (sInitialPlayerAvatarState.transitionFlags != PLAYER_AVATAR_FLAG_RIDING)
        Rogue_OnRideMonWarp();  /* MOUNT_REFLECTIONS RIDE_WARP REGISTERED_WHISTLE */

    ApplyCurrentWarp();
    LoadCurrentMapData();
    SetPlayerCoordsFromWarp();

    Rogue_OnWarpIntoMap();
}

void SetWarpDestination(s8 mapGroup, s8 mapNum, s8 warpId, s8 x, s8 y)
{
    SetWarpData(&sWarpDestination, mapGroup, mapNum, warpId, x, y);
    Rogue_OnSetWarpData(&sWarpDestination);
}

void SetWarpDestinationToMapWarp(s8 mapGroup, s8 mapNum, s8 warpId)
{
    SetWarpDestination(mapGroup, mapNum, warpId, -1, -1);
}

void SetDynamicWarp(s32 unused, s8 mapGroup, s8 mapNum, s8 warpId)
{
    SetWarpData(&gSaveBlockWorldPtr->dynamicWarp, mapGroup, mapNum, warpId, gSaveBlockWorldPtr->pos.x, gSaveBlockWorldPtr->pos.y);  /* FOUR_SAVE_BLOCKS */
}

void SetDynamicWarpWithCoords(s32 unused, s8 mapGroup, s8 mapNum, s8 warpId, s8 x, s8 y)
{
    SetWarpData(&gSaveBlockWorldPtr->dynamicWarp, mapGroup, mapNum, warpId, x, y);
}

void SetWarpDestinationToDynamicWarp(u8 unusedWarpId)
{
    sWarpDestination = gSaveBlockWorldPtr->dynamicWarp;
}

void SetWarpDestinationToHealLocation(u8 healLocationId)
{
    const struct HealLocation *healLocation = GetHealLocation(healLocationId);
    if (healLocation)
        SetWarpDestination(healLocation->group, healLocation->map, WARP_ID_NONE, healLocation->x, healLocation->y);
}

void SetWarpDestinationToLastHealLocation(void)
{
    sWarpDestination = gSaveBlockWorldPtr->lastHealLocation;  /* FOUR_SAVE_BLOCKS */
}

void SetLastHealLocationWarp(u8 healLocationId)
{
    const struct HealLocation *healLocation = GetHealLocation(healLocationId);
    //if(healLocationId == HEAL_LOCATION_ROGUE_HUB)
    //{
    //    s16 playerX, playerY;
    //    PlayerGetDestCoords(&playerX, &playerY);
    //
    //    // RogueNote: We want to apply an additional offset based on the player start location
    //    if (healLocation)
    //        SetWarpData(&gSaveBlockWorldPtr->lastHealLocation, healLocation->group, healLocation->map, WARP_ID_NONE, playerX - MAP_OFFSET, playerY - MAP_OFFSET);
    //}
    //else
    {
        if (healLocation)
            SetWarpData(&gSaveBlockWorldPtr->lastHealLocation, healLocation->group, healLocation->map, WARP_ID_NONE, healLocation->x, healLocation->y);
    }
}

void UpdateEscapeWarp(s16 x, s16 y)
{
    //u8 currMapType = GetCurrentMapType();
    //u8 destMapType = GetMapTypeByGroupAndId(sWarpDestination.mapGroup, sWarpDestination.mapNum);
    //if (IsMapTypeOutdoors(currMapType) && IsMapTypeOutdoors(destMapType) != TRUE)
    //    SetEscapeWarp(gSaveBlockWorldPtr->location.mapGroup, gSaveBlockWorldPtr->location.mapNum, WARP_ID_NONE, x - MAP_OFFSET, y - MAP_OFFSET + 1);
}

void SetEscapeWarp(s8 mapGroup, s8 mapNum, s8 warpId, s8 x, s8 y)
{
    SetWarpData(&gSaveBlockWorldPtr->escapeWarp, mapGroup, mapNum, warpId, x, y);
}

void SetWarpDestinationToEscapeWarp(void)
{
    // RogueNote: We're just going to jump to the next warp location
    Rogue_OnSetWarpData(&sWarpDestination);

    //sWarpDestination = gSaveBlockWorldPtr->escapeWarp;
}

void SetFixedDiveWarp(s8 mapGroup, s8 mapNum, s8 warpId, s8 x, s8 y)
{
    SetWarpData(&sFixedDiveWarp, mapGroup, mapNum, warpId, x, y);
}

static void SetWarpDestinationToDiveWarp(void)
{
    sWarpDestination = sFixedDiveWarp;
}

void SetFixedHoleWarp(s8 mapGroup, s8 mapNum, s8 warpId, s8 x, s8 y)
{
    SetWarpData(&sFixedHoleWarp, mapGroup, mapNum, warpId, x, y);
}

void SetWarpDestinationToFixedHoleWarp(s16 x, s16 y)
{
    if (IsDummyWarp(&sFixedHoleWarp) == TRUE)
        sWarpDestination = gLastUsedWarp;
    else
        SetWarpDestination(sFixedHoleWarp.mapGroup, sFixedHoleWarp.mapNum, WARP_ID_NONE, x, y);
}

static void SetWarpDestinationToContinueGameWarp(void)
{
    sWarpDestination = gSaveBlockWorldPtr->continueGameWarp;  /* FOUR_SAVE_BLOCKS */
}

void SetContinueGameWarp(s8 mapGroup, s8 mapNum, s8 warpId, s8 x, s8 y)
{
    SetWarpData(&gSaveBlockWorldPtr->continueGameWarp, mapGroup, mapNum, warpId, x, y);
}

void SetContinueGameWarpToHealLocation(u8 healLocationId)
{
    //if(healLocationId == HEAL_LOCATION_ROGUE_HUB)
    //{
    //    // RogueNote: Just copy the heal location
    //    SetWarpData(&gSaveBlockWorldPtr->continueGameWarp, gSaveBlockWorldPtr->lastHealLocation.mapGroup, gSaveBlockWorldPtr->lastHealLocation.mapNum, gSaveBlockWorldPtr->lastHealLocation.warpId, gSaveBlockWorldPtr->lastHealLocation.x, gSaveBlockWorldPtr->lastHealLocation.y);
    //}
    //else
    {
        const struct HealLocation *healLocation = GetHealLocation(healLocationId);
        if (healLocation)
            SetWarpData(&gSaveBlockWorldPtr->continueGameWarp, healLocation->group, healLocation->map, WARP_ID_NONE, healLocation->x, healLocation->y);
    }
}

void SetContinueGameWarpToDynamicWarp(int unused)
{
    gSaveBlockWorldPtr->continueGameWarp = gSaveBlockWorldPtr->dynamicWarp;  /* FOUR_SAVE_BLOCKS */
}

const struct MapConnection *GetMapConnection(u8 dir)
{
    s32 i;
    s32 count = gMapHeader.connections->count;
    const struct MapConnection *connection = gMapHeader.connections->connections;

    if (connection == NULL)
        return NULL;

    for(i = 0; i < count; i++, connection++)
    {
        if(!Rogue_AcceptMapConnection(&gMapHeader, connection))
            continue;

        if (connection->direction == dir)
            return connection;
    }

    return NULL;
}

static bool8 SetDiveWarp(u8 dir, u16 x, u16 y)
{
    const struct MapConnection *connection = GetMapConnection(dir);

    if (connection != NULL)
    {
        SetWarpDestination(connection->mapGroup, connection->mapNum, WARP_ID_NONE, x, y);
    }
    else
    {
        RunOnDiveWarpMapScript();
        if (IsDummyWarp(&sFixedDiveWarp))
            return FALSE;
        SetWarpDestinationToDiveWarp();
    }
    return TRUE;
}

bool8 SetDiveWarpEmerge(u16 x, u16 y)
{
    return SetDiveWarp(CONNECTION_EMERGE, x, y);
}

bool8 SetDiveWarpDive(u16 x, u16 y)
{
    return SetDiveWarp(CONNECTION_DIVE, x, y);
}

void LoadMapFromCameraTransition(u8 mapGroup, u8 mapNum)
{
    s32 paletteIndex;

    SetWarpDestination(mapGroup, mapNum, WARP_ID_NONE, -1, -1);

    // Dont transition map music between BF Outside West/East
    if (gMapHeader.regionMapSectionId != MAPSEC_BATTLE_FRONTIER)
        TransitionMapMusic();

    ApplyCurrentWarp();
    LoadCurrentMapData();
    LoadObjEventTemplatesFromHeader();
    TrySetMapSaveWarpStatus();
    ClearTempFieldEventData();
    ResetCyclingRoadChallengeData();
    RestartWildEncounterImmunitySteps();
    TryUpdateRandomTrainerRematches(mapGroup, mapNum);

    if (I_VS_SEEKER_CHARGING != 0)
        MapResetTrainerRematches(mapGroup, mapNum);

    DoTimeBasedEvents();
    SetSavedWeatherFromCurrMapHeader();
    ChooseAmbientCrySpecies();
    SetDefaultFlashLevel();
    Overworld_ClearSavedMusic();
    RunOnTransitionMapScript();
    InitMap();
    CopySecondaryTilesetToVramUsingHeap(gMapHeader.mapLayout);
    LoadSecondaryTilesetPalette(gMapHeader.mapLayout);

    for (paletteIndex = NUM_PALS_IN_PRIMARY; paletteIndex < NUM_PALS_TOTAL; paletteIndex++)
        ApplyWeatherColorMapToPal(paletteIndex);

    InitSecondaryTilesetAnimation();
    UpdateLocationHistoryForRoamer();
    RoamerMove();
    DoCurrentWeather();
    ResetFieldTasksArgs();
    RunOnResumeMapScript();

    if (gMapHeader.regionMapSectionId != MAPSEC_BATTLE_FRONTIER
     || gMapHeader.regionMapSectionId != sLastMapSectionId)
        ShowMapNamePopup();
}

static void LoadMapFromWarp(bool32 a1)
{
    bool8 isOutdoors;
    bool8 isIndoors;

    LoadCurrentMapData();
    if (!(sObjectEventLoadFlag & SKIP_OBJECT_EVENT_LOAD))
    {
        if (InTrainerHill())
            LoadTrainerHillObjectEventTemplates();
        else
            LoadObjEventTemplatesFromHeader();
    }

    isOutdoors = IsMapTypeOutdoors(gMapHeader.mapType);
    isIndoors = IsMapTypeIndoors(gMapHeader.mapType);

    TrySetMapSaveWarpStatus();
    ClearTempFieldEventData();
    ResetCyclingRoadChallengeData();
    RestartWildEncounterImmunitySteps();
    TryUpdateRandomTrainerRematches(gSaveBlockWorldPtr->location.mapGroup, gSaveBlockWorldPtr->location.mapNum);  /* FOUR_SAVE_BLOCKS */

if (I_VS_SEEKER_CHARGING != 0)
     MapResetTrainerRematches(gSaveBlockWorldPtr->location.mapGroup, gSaveBlockWorldPtr->location.mapNum);

    if (a1 != TRUE)
        DoTimeBasedEvents();
    SetSavedWeatherFromCurrMapHeader();
    ChooseAmbientCrySpecies();
    if (isOutdoors)
        FlagClear(FLAG_SYS_USE_FLASH);
    SetDefaultFlashLevel();
    Overworld_ClearSavedMusic();
    RunOnTransitionMapScript();
    UpdateLocationHistoryForRoamer();
    RoamerMoveToOtherLocationSet();
    if (InTrainerHill())
        InitTrainerHillMap();
    else
        InitMap();

    if (a1 != TRUE && isIndoors)
    {
    }
}

void ResetInitialPlayerAvatarState(void)
{
    sInitialPlayerAvatarState.direction = DIR_SOUTH;
    sInitialPlayerAvatarState.transitionFlags = PLAYER_AVATAR_FLAG_ON_FOOT;
    sInitialPlayerAvatarState.maintainDirection = FALSE;
}

void StoreInitialPlayerAvatarState(void)
{
    sInitialPlayerAvatarState.direction = GetPlayerFacingDirection();
    sInitialPlayerAvatarState.maintainDirection = FALSE;

    if (TestPlayerAvatarFlags(PLAYER_AVATAR_FLAG_MACH_BIKE))
        sInitialPlayerAvatarState.transitionFlags = PLAYER_AVATAR_FLAG_MACH_BIKE;
    else if (TestPlayerAvatarFlags(PLAYER_AVATAR_FLAG_ACRO_BIKE))
        sInitialPlayerAvatarState.transitionFlags = PLAYER_AVATAR_FLAG_ACRO_BIKE;
    else if (TestPlayerAvatarFlags(PLAYER_AVATAR_FLAG_SURFING))
        sInitialPlayerAvatarState.transitionFlags = PLAYER_AVATAR_FLAG_SURFING;
    else if (TestPlayerAvatarFlags(PLAYER_AVATAR_FLAG_UNDERWATER))
        sInitialPlayerAvatarState.transitionFlags = PLAYER_AVATAR_FLAG_UNDERWATER;
    else if (TestPlayerAvatarFlags(PLAYER_AVATAR_FLAG_RIDING))
        sInitialPlayerAvatarState.transitionFlags = PLAYER_AVATAR_FLAG_RIDING;
    else
        sInitialPlayerAvatarState.transitionFlags = PLAYER_AVATAR_FLAG_ON_FOOT;
}

void StoreInitialPlayerAvatarStateForReloadWarp(void)
{
    StoreInitialPlayerAvatarState();
    sInitialPlayerAvatarState.maintainDirection = TRUE;
}

static struct InitialPlayerAvatarState *GetInitialPlayerAvatarState(void)
{
    struct InitialPlayerAvatarState playerStruct;
    u8 mapType = GetCurrentMapType();
    u16 metatileBehavior = GetCenterScreenMetatileBehavior();
    u8 transitionFlags = GetAdjustedInitialTransitionFlags(&sInitialPlayerAvatarState, metatileBehavior, mapType);
    playerStruct.transitionFlags = transitionFlags;
    playerStruct.direction = GetAdjustedInitialDirection(&sInitialPlayerAvatarState, transitionFlags, metatileBehavior, mapType);
    sInitialPlayerAvatarState = playerStruct;
    return &sInitialPlayerAvatarState;
}

static u8 GetAdjustedInitialTransitionFlags(struct InitialPlayerAvatarState *playerStruct, u16 metatileBehavior, u8 mapType)
{
    if (mapType != MAP_TYPE_INDOOR && FlagGet(FLAG_SYS_CRUISE_MODE))
        return PLAYER_AVATAR_FLAG_ON_FOOT;
    else if (mapType == MAP_TYPE_UNDERWATER)
        return PLAYER_AVATAR_FLAG_UNDERWATER;
    else if (MetatileBehavior_IsSurfableWaterOrUnderwater(metatileBehavior) == TRUE)
        return PLAYER_AVATAR_FLAG_SURFING;
    else if (Overworld_IsBikingAllowed() != TRUE)
        return PLAYER_AVATAR_FLAG_ON_FOOT;
    else if (playerStruct->transitionFlags == PLAYER_AVATAR_FLAG_MACH_BIKE)
        return PLAYER_AVATAR_FLAG_MACH_BIKE;
    else if (playerStruct->transitionFlags == PLAYER_AVATAR_FLAG_ACRO_BIKE)
        return PLAYER_AVATAR_FLAG_ACRO_BIKE;
    else if (playerStruct->transitionFlags == PLAYER_AVATAR_FLAG_RIDING)
        return PLAYER_AVATAR_FLAG_RIDING;
    else
        return PLAYER_AVATAR_FLAG_ON_FOOT;
}

static u8 GetAdjustedInitialDirection(struct InitialPlayerAvatarState *playerStruct, u8 transitionFlags, u16 metatileBehavior, u8 mapType)
{
    if(playerStruct->maintainDirection)
        return playerStruct->direction;
    else if (FlagGet(FLAG_SYS_CRUISE_MODE) && mapType == MAP_TYPE_OCEAN_ROUTE)
        return DIR_EAST;
    else if (MetatileBehavior_IsDeepSouthWarp(metatileBehavior) == TRUE)
        return DIR_NORTH;
    else if (MetatileBehavior_IsNonAnimDoor(metatileBehavior) == TRUE || MetatileBehavior_IsDoor(metatileBehavior) == TRUE)
        return DIR_SOUTH;
    else if (MetatileBehavior_IsSouthArrowWarp(metatileBehavior) == TRUE)
        return DIR_NORTH;
    else if (MetatileBehavior_IsNorthArrowWarp(metatileBehavior) == TRUE)
        return DIR_SOUTH;
    else if (MetatileBehavior_IsWestArrowWarp(metatileBehavior) == TRUE)
        return DIR_EAST;
    else if (MetatileBehavior_IsEastArrowWarp(metatileBehavior) == TRUE)
        return DIR_WEST;
    else if ((playerStruct->transitionFlags == PLAYER_AVATAR_FLAG_UNDERWATER  && transitionFlags == PLAYER_AVATAR_FLAG_SURFING)
          || (playerStruct->transitionFlags == PLAYER_AVATAR_FLAG_SURFING && transitionFlags == PLAYER_AVATAR_FLAG_UNDERWATER))
        return playerStruct->direction;
    else if (MetatileBehavior_IsLadder(metatileBehavior) == TRUE)
        return playerStruct->direction;
    else
        return DIR_SOUTH;
}

static u16 GetCenterScreenMetatileBehavior(void)
{
    return MapGridGetMetatileBehaviorAt(gSaveBlockWorldPtr->pos.x + MAP_OFFSET, gSaveBlockWorldPtr->pos.y + MAP_OFFSET);  /* FOUR_SAVE_BLOCKS */
}

bool32 Overworld_IsBikingAllowed(void)
{
    if (!gMapHeader.allowCycling)
        return FALSE;
    else
        return TRUE;
}

// Flash level of 0 is fully bright
// Flash level of 1 is the largest flash radius
// Flash level of 7 is the smallest flash radius
// Flash level of 8 is fully black
void SetDefaultFlashLevel(void)
{
    if (!gMapHeader.cave)
        gSaveBlockWorldPtr->flashLevel = 0;
    else if (FlagGet(FLAG_SYS_USE_FLASH))
        gSaveBlockWorldPtr->flashLevel = 1;
    else
        gSaveBlockWorldPtr->flashLevel = gMaxFlashLevel - 1;  /* FOUR_SAVE_BLOCKS */
}

void SetFlashLevel(s32 flashLevel)
{
    if (flashLevel < 0 || flashLevel > gMaxFlashLevel)
        flashLevel = 0;
    gSaveBlockWorldPtr->flashLevel = flashLevel;
}

u8 GetFlashLevel(void)
{
    return gSaveBlockWorldPtr->flashLevel;
}

void SetCurrentMapLayout(u16 mapLayoutId)
{
    gSaveBlockWorldPtr->mapLayoutId = mapLayoutId;
    gMapHeader.mapLayout = GetMapLayout(mapLayoutId);
}

void SetObjectEventLoadFlag(u8 flag)
{
    sObjectEventLoadFlag = flag;
}

// sObjectEventLoadFlag is read directly
static u8 UNUSED GetObjectEventLoadFlag(void)
{
    return sObjectEventLoadFlag;
}

static bool16 ShouldLegendaryMusicPlayAtLocation(struct WarpData *warp)
{
    return FALSE;
}

static bool16 NoMusicInSotopolisWithLegendaries(struct WarpData *warp)
{
    return FALSE;
}

static bool16 IsInfiltratedWeatherInstitute(struct WarpData *warp)
{
    return FALSE;
}

static bool16 IsInflitratedSpaceCenter(struct WarpData *warp)
{
    return FALSE;
}

u16 GetLocationMusic(struct WarpData *warp)
{
    if (NoMusicInSotopolisWithLegendaries(warp) == TRUE)
        return MUS_NONE;
    else if (ShouldLegendaryMusicPlayAtLocation(warp) == TRUE)
        return MUS_ABNORMAL_WEATHER;
    else if (IsInflitratedSpaceCenter(warp) == TRUE)
        return MUS_ENCOUNTER_MAGMA;
    else if (IsInfiltratedWeatherInstitute(warp) == TRUE)
        return MUS_MT_CHIMNEY;
    else
        return Rogue_ModifyPlayBGM(Overworld_GetMapHeaderByGroupAndId(warp->mapGroup, warp->mapNum)->music);
}

u16 GetCurrLocationDefaultMusic(void)
{
    u16 music;

    music = GetLocationMusic(&gSaveBlockWorldPtr->location);  /* FOUR_SAVE_BLOCKS */
    if (music != MUS_ROUTE118)
    {
        return music;
    }
    else
    {
        if (gSaveBlockWorldPtr->pos.x < 24)
            return MUS_ROUTE110;
        else
            return MUS_ROUTE119;
    }
}

u16 GetWarpDestinationMusic(void)
{
    u16 music = GetLocationMusic(&sWarpDestination);
    if (music != MUS_ROUTE118)
    {
        return music;
    }
    else
    {
        return MUS_ROUTE119;
    }
}

void Overworld_ResetMapMusic(void)
{
    ResetMapMusic();
}

void Overworld_PlaySpecialMapMusic(void)
{
    u16 music = GetCurrLocationDefaultMusic();

    if (music != MUS_ABNORMAL_WEATHER && music != MUS_NONE)
    {
        if (gSaveBlockWorldPtr->savedMusic)  /* FOUR_SAVE_BLOCKS */
            music = gSaveBlockWorldPtr->savedMusic;
        else if (GetCurrentMapType() == MAP_TYPE_UNDERWATER)
            music = MUS_UNDERWATER;
        else if (TestPlayerAvatarFlags(PLAYER_AVATAR_FLAG_SURFING))
            music = MUS_SURF;
    }

    if(gSaveBlockWorldPtr->location.mapGroup == MAP_GROUP(ROGUE_INTRO) && gSaveBlockWorldPtr->location.mapNum == MAP_NUM(ROGUE_INTRO))
    {
        // Use whatever the music we previously had on is
        // (We call a bunch of special screens and want the same music throughout)
        music = GetCurrentMapMusic();
    }

    if (music != GetCurrentMapMusic())
        PlayNewMapMusic(music);
}

void Overworld_SetSavedMusic(u16 songNum)
{
    gSaveBlockWorldPtr->savedMusic = songNum;
}

void Overworld_ClearSavedMusic(void)
{
    gSaveBlockWorldPtr->savedMusic = MUS_DUMMY;  /* FOUR_SAVE_BLOCKS */
}

static void TransitionMapMusic(void)
{
    if (FlagGet(FLAG_DONT_TRANSITION_MUSIC) != TRUE)
    {
        u16 newMusic = GetWarpDestinationMusic();
        u16 currentMusic = GetCurrentMapMusic();
        if (newMusic != MUS_ABNORMAL_WEATHER && newMusic != MUS_NONE)
        {
            if (currentMusic == MUS_UNDERWATER || currentMusic == MUS_SURF)
                return;
            if (TestPlayerAvatarFlags(PLAYER_AVATAR_FLAG_SURFING))
                newMusic = MUS_SURF;
        }
        if (newMusic != currentMusic)
        {
            if (TestPlayerAvatarFlags(PLAYER_AVATAR_FLAG_MACH_BIKE | PLAYER_AVATAR_FLAG_ACRO_BIKE))
                FadeOutAndFadeInNewMapMusic(newMusic, 4, 4);
            else
                FadeOutAndPlayNewMapMusic(newMusic, 8);
        }
    }
}

void Overworld_ChangeMusicToDefault(void)
{
    u16 currentMusic = GetCurrentMapMusic();
    if (currentMusic != GetCurrLocationDefaultMusic())
        FadeOutAndPlayNewMapMusic(GetCurrLocationDefaultMusic(), 8);
}

void Overworld_ChangeMusicTo(u16 newMusic)
{
    u16 currentMusic = GetCurrentMapMusic();
    if (currentMusic != newMusic && currentMusic != MUS_ABNORMAL_WEATHER)
        FadeOutAndPlayNewMapMusic(newMusic, 8);
}

u8 GetMapMusicFadeoutSpeed(void)
{
    const struct MapHeader *mapHeader = GetDestinationWarpMapHeader();
    if (IsMapTypeIndoors(mapHeader->mapType) == TRUE)
        return 2;
    else
        return 4;
}

void TryFadeOutOldMapMusic(void)
{
    u16 currentMusic = GetCurrentMapMusic();
    u16 warpMusic = GetWarpDestinationMusic();

    if(!WaitFanfare(FALSE))
    {
        // We're actively playing a fanfare
        return;
    }

    if (FlagGet(FLAG_DONT_TRANSITION_MUSIC) != TRUE && warpMusic != currentMusic)
    {
        FadeOutMapMusic(GetMapMusicFadeoutSpeed());
    }
}

bool8 BGMusicStopped(void)
{
    return IsNotWaitingForBGMStop();
}

void Overworld_FadeOutMapMusic(void)
{
    FadeOutMapMusic(4);
}

static void PlayAmbientCry(void)
{
    s16 x, y;
    s8 pan;
    s8 volume;

    PlayerGetDestCoords(&x, &y);
    if (sIsAmbientCryWaterMon == TRUE
     && !MetatileBehavior_IsSurfableWaterOrUnderwater(MapGridGetMetatileBehaviorAt(x, y)))
        return;
    pan = (Random() % 88) + 212;
    volume = (Random() % 30) + 50;
    PlayCry_NormalNoDucking(sAmbientCrySpecies, pan, volume, CRY_PRIORITY_AMBIENT);
}

// States for UpdateAmbientCry
enum {
    AMB_CRY_INIT,
    AMB_CRY_FIRST,
    AMB_CRY_RESET,
    AMB_CRY_WAIT,
    AMB_CRY_IDLE,
};

void UpdateAmbientCry(s16 *state, u16 *delayCounter)
{
    u8 i, monsCount, divBy;

    switch (*state)
    {
    case AMB_CRY_INIT:
        ChooseAmbientCrySpecies();

        if (sAmbientCrySpecies == SPECIES_NONE)
            *state = AMB_CRY_IDLE;
        else
            *state = AMB_CRY_FIRST;
        break;
    case AMB_CRY_FIRST:
        // It takes between 1200-3599 frames (~20-60 seconds) to play the first ambient cry after entering a map
        *delayCounter = (Random() % 2400) + 1200;
        *state = AMB_CRY_WAIT;
        break;
    case AMB_CRY_RESET:
        divBy = 1;
        monsCount = CalculatePlayerPartyCount();
        for (i = 0; i < monsCount; i++)
        {
            if (!GetMonData(&gPlayerParty[i], MON_DATA_SANITY_IS_EGG, NULL)  /* MON_DATA_ACCESS */
                && GetMonAbility(&gPlayerParty[0]) == ABILITY_SWARM)
            {
                divBy = 2;
                break;
            }
        }
        // Ambient cries after the first one take between 1200-2399 frames (~20-40 seconds)
        // If the player has a pokemon with the ability Swarm in their party, the time is halved to 600-1199 frames (~10-20 seconds)
        *delayCounter = ((Random() % 1200) + 1200) / divBy;
        *state = AMB_CRY_WAIT;
        break;
    case AMB_CRY_WAIT:
        if (--(*delayCounter) == 0)
        {
            PlayAmbientCry();
            *state = AMB_CRY_RESET;
        }
        break;
    case AMB_CRY_IDLE:
        // No land/water pokemon on this map
        break;
    }
}

static void ChooseAmbientCrySpecies(void)
{
    //if ((gSaveBlockWorldPtr->location.mapGroup == MAP_GROUP(ROUTE130)  [FOUR_SAVE_BLOCKS]
    // && gSaveBlockWorldPtr->location.mapNum == MAP_NUM(ROUTE130))
    // && !IsMirageIslandPresent())
    //{
    //    // Only play water pokemon cries on this route
    //    // when Mirage Island is not present
    //    sIsAmbientCryWaterMon = TRUE;
    //    sAmbientCrySpecies = GetLocalWaterMon();
    //}
    //else
    {
        sAmbientCrySpecies = GetLocalWildMon(&sIsAmbientCryWaterMon);
    }
}

u8 GetMapTypeByGroupAndId(s8 mapGroup, s8 mapNum)
{
    return Overworld_GetMapHeaderByGroupAndId(mapGroup, mapNum)->mapType;
}

u8 GetMapTypeByWarpData(struct WarpData *warp)
{
    return GetMapTypeByGroupAndId(warp->mapGroup, warp->mapNum);
}

u8 GetCurrentMapType(void)
{
    return GetMapTypeByWarpData(&gSaveBlockWorldPtr->location);  /* FOUR_SAVE_BLOCKS */
}

u8 GetLastUsedWarpMapType(void)
{
    return GetMapTypeByWarpData(&gLastUsedWarp);
}

bool8 IsMapTypeOutdoors(u8 mapType)
{
    if (mapType == MAP_TYPE_ROUTE
     || mapType == MAP_TYPE_TOWN
     || mapType == MAP_TYPE_UNDERWATER
     || mapType == MAP_TYPE_CITY
     || mapType == MAP_TYPE_OCEAN_ROUTE)
        return TRUE;
    else
        return FALSE;
}

bool8 Overworld_MapTypeAllowsTeleportAndFly(u8 mapType)
{
    if (mapType == MAP_TYPE_ROUTE
     || mapType == MAP_TYPE_TOWN
     || mapType == MAP_TYPE_OCEAN_ROUTE
     || mapType == MAP_TYPE_CITY)
        return TRUE;
    else
        return FALSE;
}

bool8 IsMapTypeIndoors(u8 mapType)
{
    if (mapType == MAP_TYPE_INDOOR
     || mapType == MAP_TYPE_SECRET_BASE)
        return TRUE;
    else
        return FALSE;
}

u8 GetSavedWarpRegionMapSectionId(void)
{
    return Overworld_GetMapHeaderByGroupAndId(gSaveBlockWorldPtr->dynamicWarp.mapGroup, gSaveBlockWorldPtr->dynamicWarp.mapNum)->regionMapSectionId;  /* FOUR_SAVE_BLOCKS */
}

u8 GetCurrentRegionMapSectionId(void)
{
    return Overworld_GetMapHeaderByGroupAndId(gSaveBlockWorldPtr->location.mapGroup, gSaveBlockWorldPtr->location.mapNum)->regionMapSectionId;
}

u8 GetCurrentMapBattleScene(void)
{
    return Overworld_GetMapHeaderByGroupAndId(gSaveBlockWorldPtr->location.mapGroup, gSaveBlockWorldPtr->location.mapNum)->battleType;
}

static void InitOverworldBgs(void)
{
    InitBgsFromTemplates(0, sOverworldBgTemplates, ARRAY_COUNT(sOverworldBgTemplates));
    SetBgAttribute(1, BG_ATTR_MOSAIC, 1);
    SetBgAttribute(2, BG_ATTR_MOSAIC, 1);
    SetBgAttribute(3, BG_ATTR_MOSAIC, 1);
    gOverworldTilemapBuffer_Bg1 = AllocZeroed(BG_SCREEN_SIZE);
    gOverworldTilemapBuffer_Bg2 = AllocZeroed(BG_SCREEN_SIZE);
    gOverworldTilemapBuffer_Bg3 = AllocZeroed(BG_SCREEN_SIZE);
    SetBgTilemapBuffer(1, gOverworldTilemapBuffer_Bg1);
    SetBgTilemapBuffer(2, gOverworldTilemapBuffer_Bg2);
    SetBgTilemapBuffer(3, gOverworldTilemapBuffer_Bg3);
    InitStandardTextBoxWindows();
}

void CleanupOverworldWindowsAndTilemaps(void)
{
    ClearMirageTowerPulseBlendEffect();
    FreeAllOverworldWindowBuffers();
    TRY_FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg3);
    TRY_FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg2);
    TRY_FREE_AND_SET_NULL(gOverworldTilemapBuffer_Bg1);
}

static void ResetSafariZoneFlag_(void)
{
    ResetSafariZoneFlag();
}

bool32 IsOverworldLinkActive(void)
{
    if (gMain.callback1 == CB1_OverworldLink)
        return TRUE;
    else
        return FALSE;
}

static void DoCB1_Overworld(u16 newKeys, u16 heldKeys)
{
    bool8 inputActive = FALSE;
    struct FieldInput inputStruct;

    START_TIMER(OVERWORLD_CB1);

    UpdatePlayerAvatarTransitionState();
    FieldClearPlayerInput(&inputStruct);
    FieldGetPlayerInput(&inputStruct, newKeys, heldKeys);
    if (!ArePlayerFieldControlsLocked())
    {
        START_TIMER(OVERWORLD_PLAYER_FIELD_INPUT);
        if (ProcessPlayerFieldInput(&inputStruct) == 1)
        {
            LockPlayerFieldControls();
            HideMapNamePopUpWindow(); 
            Rogue_UpdatePopups(TRUE, FALSE);
            PUSH_ASSISTANT_STATE2(OVERWORLD, LOCKED);
        }
        else
        {
            START_TIMER(OVERWORLD_PLAYER_STEP);
            PlayerStep(inputStruct.dpadDirection, newKeys, heldKeys);
            STOP_TIMER(OVERWORLD_PLAYER_STEP);

            Rogue_UpdatePopups(TRUE, TRUE);

            START_TIMER(ROGUE_FOLLOWMON_CB);
            FollowMon_OverworldCB();
            STOP_TIMER(ROGUE_FOLLOWMON_CB);

            inputActive = TRUE;
            PUSH_ASSISTANT_STATE2(OVERWORLD, MOVEMENT);
        }
        STOP_TIMER(OVERWORLD_PLAYER_FIELD_INPUT);
    }
    else
    {
        PUSH_ASSISTANT_STATE2(OVERWORLD, LOCKED);
        //PlayerStep(0, 0, 0); // since dynamic player model, it forgets direction when reloading (Force update here for that reason)
        Rogue_UpdatePopups(TRUE, FALSE);
    }

    START_TIMER(OVERWORLD_ROGUE_CALLBACK);
    Rogue_OverworldCB(newKeys, heldKeys, inputActive);
    STOP_TIMER(OVERWORLD_ROGUE_CALLBACK);

    // if stop running but keep holding B -> fix follower frame
    if (PlayerHasFollower() && IsPlayerOnFoot() && IsPlayerStandingStill())
        ObjectEventSetHeldMovement(&gObjectEvents[GetFollowerObjectId()], GetFaceDirectionAnimNum(gObjectEvents[GetFollowerObjectId()].facingDirection));

#ifdef ROGUE_FEATURE_AUTOMATION
    Rogue_PushAutomationInputState(AUTO_INPUT_STATE_OVERWORLD);
#endif

    STOP_TIMER(OVERWORLD_CB1);
}

void CB1_Overworld(void)
{
    if (gMain.callback2 == CB2_Overworld)
        DoCB1_Overworld(gMain.newKeys, gMain.heldKeys);
}

extern const struct Tileset gTileset_General;  /* RIDER_OCCLUSION */
extern const struct Tileset gTileset_GeneralHub;
extern const struct Tileset gTileset_Fallarbor;

// Only the raised wooden planks in the shared outdoor tileset. Flat
// flooring is on BG2, and other tilesets can reuse the same tile numbers.
static bool32 IsRaisedPlank(u16 entry)  /* BRIDGE_LAYERS RIDER_OCCLUSION */
{
    u32 t = entry & 0x3FF;
    return (entry >> 12) == 3 && (t == 0x13D || t == 0x14D || t == 0x13E || t == 0x13C)
        && (gMapHeader.mapLayout->primaryTileset == &gTileset_General
         || gMapHeader.mapLayout->primaryTileset == &gTileset_GeneralHub);
}

// BG1 normally covers the 16px walking tile and one tile of headroom.
// Compare the object's ground row with the base of the scenery, independently
// of its animation, bobbing, facing and the size of its image.
static s32 ForegroundBaseRow(u16 entry, s32 x, s32 row, s32 groundRow)  /* RIDER_OCCLUSION */
{
    const struct MapLayout *layout = gMapHeader.mapLayout;
    u32 tile = entry & 0x3FF;

    // Kleen | A forest edge ends with the trunk on BG2, already
    // behind the actor. On that same row the matching BG1 leaves must
    // sit behind it too. Check the actual trunk in this column, including
    // its mirrored half. A neighbouring tree below us can still hide us.
    if (row < groundRow && gOverworldTilemapBuffer_Bg2
     && (layout->primaryTileset == &gTileset_General || layout->primaryTileset == &gTileset_GeneralHub)
     && (entry >> 12) == 2
     && (tile == 4 || tile == 0x14 || tile == 6 || tile == 7 || tile == 0x16
      || ((tile == 0xCC || tile == 0xCD) && row + 2 <= groundRow)))
    {
        u32 offset = (groundRow & 15) * 64 + (x & 31);
        if ((gOverworldTilemapBuffer_Bg2[offset] & ~0x400) == 0x200E
         && (gOverworldTilemapBuffer_Bg2[offset + 32] & ~0x400) == 0x201E)
            return row;
    }

    // The shallow cap of a full-size tree has two trunk rows below it.
    if ((layout->primaryTileset == &gTileset_General || layout->primaryTileset == &gTileset_GeneralHub)
     && (entry >> 12) == 2 && (tile == 0xCC || tile == 0xCD))
        return row + 2;
    // The lower half of an overlapping ash tree contains the trunk itself.
    if (layout->secondaryTileset == &gTileset_Fallarbor && (entry >> 12) == 9
     && (tile & ~0x13) == 0x2E0)
        return row;
    // A tall overhang may run down several contiguous metatiles.
    // Keep the actor behind the same near edge instead of exposing
    // the actor halfway through a roof. Tree crowns have explicit bases.
    if ((layout->primaryTileset == &gTileset_General || layout->primaryTileset == &gTileset_GeneralHub)
     && (entry >> 12) == 2 && (tile == 6 || tile == 7 || tile == 0x16))
        return row + 1;
    if (layout->secondaryTileset == &gTileset_Fallarbor && (entry >> 12) == 9
     && ((tile & ~0x13) == 0x2C0 || ((tile & ~0x10) >= 0x286 && (tile & ~0x10) <= 0x289)))
        return row + 1;
    while (row + 1 < groundRow)
    {
        u32 offset = (((row + 1) & 15) * 64) + (x & 31);
        if (!((gOverworldTilemapBuffer_Bg1[offset] | gOverworldTilemapBuffer_Bg1[offset + 32]) & 0x3FF))  /* RIDER_OCCLUSION */
            break;
        ++row;
    }
    return row + 1;
}

// Kleen: a roof touching an empty corner of the OBJ must not force its entire
// width behind a different obstacle. Use the same 1D 4bpp frame as the
// sprite engine. VRAM can still contain the previous pose before VBlank.
static const u32 *DepthFrame(const struct Sprite *sprite, u32 width, u32 height)  /* RIDER_OCCLUSION */
{
    const struct SpriteFrameImage *image;
    s32 frame;
    if (!sprite->images || !sprite->anims || !sprite->anims[sprite->animNum]
     || sprite->oam.bpp != ST_OAM_4BPP)
        return NULL;
    frame = sprite->anims[sprite->animNum][sprite->animBeginning ? 0 : sprite->animCmdIndex].type;
    if (frame < 0)
        return NULL;
    image = &sprite->images[frame];
    if (image->size != width * height / 2 || ((u32)image->data & 3))
        return NULL;
    return image->data;
}

// Kleen: a map tile can straddle two OBJ columns after a step. Each tile row is
// one little-endian word. Only nonzero palette indices in the overlap count.
static bool32 DepthTouches(const u32 *frame, s32 x, s32 y, s32 width, s32 height)  /* RIDER_OCCLUSION */
{
    s32 start = max(0, y), end = min(height, y + 8);
    s32 col, row;
    if (!frame)
        return TRUE;
    for (col = max(0, x) & ~7; col < min(width, x + 8); col += 8)
    {
        u32 mask = (0xFFFFFFFFu << (max(0, x - col) * 4))
                 & (0xFFFFFFFFu >> (max(0, col - x) * 4));
        // Kleen | Fetch each four-row block once, including at a tile
        // boundary. A clipped top or bottom must ignore the other rows.
        for (row = start; row < end; )
        {
            u32 index = (row >> 3) * width + col + (row & 7);
            const u32 *pixels = SpriteTileRows(frame, index);
            s32 stop = min(end, (row | 3) + 1);
            do
            {
                if (*pixels++ & mask)
                    return TRUE;
            } while (++row < stop);
        }
    }
    return FALSE;
}

// Find a gap between rear and front scenery in sprite coordinates. The
// 32x32 BG1 tilemap wraps at 256 pixels. Kleen: an unaligned 8px
// strip can meet a rear tree on one side and a nearer tree on the other.
// Track which halves touch the near tree in unflipped artwork coordinates.
static u32 GetDepthCut(const struct Sprite *sprite, s32 left, s32 top, u32 width, u32 height, s32 groundRow, s32 footColumn, s32 *limit, u8 *blocked)  /* RIDER_OCCLUSION */
{
    const u32 *frame = NULL;
    s32 x, y, rear = 0, front = height;
    u8 mask = 0;
    s32 right = (left + (s32)width - 1) >> 3;
    s32 bottom = (top + (s32)height - 1) >> 3;
    for (y = top >> 3; y <= bottom; y++)
    {
        const u16 *row = &gOverworldTilemapBuffer_Bg1[(y & 31) * 32];
        // Kleen | Most water and open ground have an empty BG1. Test
        // metatile pairs together. A nonzero neighbour or a wrap falls
        // through to the exact per-tile check, including tree and deck edges.
        typedef u32 TilePair __attribute__((may_alias));
        u32 first = (left >> 4) & 15;
        if (first <= 11 && !((u32)row & 3))
        {
            const TilePair *p = (const TilePair *)row + first;
            if (!(p[0] | p[1] | (width >= 32 ? p[2] : 0) | (width == 64 ? p[3] | p[4] : 0)))
                continue;
        }
        for (x = left >> 3; x <= right; x++)
        {
            u16 entry = row[x & 31];
            if (!(entry & 0x3FF))
                continue;
            // The approaches have elevation zero and inherit either the bank
            // or deck priority. Resolve side overlap from the unbobbed foot
            // column for both actors. A lower route through the span stays
            // covered until the sprite clears the deck, even on dry land.
            if (IsRaisedPlank(entry))  /* BRIDGE_LAYERS RIDER_OCCLUSION */
            {
                // Kleen: a swimmer stays below even the side of a raised deck.
                if (footColumn < 0 || IsRaisedPlank(row[footColumn & 31]))
                {
                    if (y * 8 - top <= front)
                    {
                        mask = 3;
                        front = y * 8 - top;
                    }
                }
                else
                    rear = max(rear, (y + 1) * 8 - top);
            }
            else if (ForegroundBaseRow(entry, x, y >> 1, groundRow) < groundRow)  /* RIDER_OCCLUSION */
                rear = max(rear, (y + 1) * 8 - top);
            else if (y * 8 - top <= front)
            {
                // Kleen: sample in artwork coordinates, even on mirrored frames.
                s32 localX = x * 8 - left;
                if (sprite->oam.matrixNum & ST_OAM_HFLIP)
                    localX = (s32)width - 8 - localX;
                if (!frame)
                    frame = DepthFrame(sprite, width, height);
                if (DepthTouches(frame, localX, y * 8 - top, width, height))
                {
                    front = y * 8 - top;
                    if (localX < 32)
                        mask |= 1;
                    if (localX + 8 > 32)
                        mask |= 2;
                }
            }
        }
    }
    *limit = max(0, front) & ~7;
    // Kleen: keep a full-width cut unless the two depths meet within
    // an OBJ strip and only one of its halves needs foreground coverage.
    *blocked = width == 64 && rear > *limit && mask != 3 ? mask : 0;
    if (!rear || front < 8)
        return 0;
    if (front == (s32)height)
        return height;
    // Prefer two equal hardware rectangles wherever the gap allows it.
    if (rear <= (s32)height / 2 && front >= (s32)height / 2)
        return height / 2;
    return front & ~7;
}

// 1D OBJ data must retain the original row stride. For a 64-wide image
// 64x32 is the only full-width strip. Other rows need two 32x8 pieces.
#define DEPTH_PART(x, y, dim, offset, p) {x, y, SPRITE_SHAPE(dim), SPRITE_SIZE(dim), offset, p}
#define DEPTH_ROW(n, p) DEPTH_PART(-32, (n)*8-32, 32x8, (n)*8, p), DEPTH_PART(0, (n)*8-32, 32x8, (n)*8+4, p)
#define DEPTH_TOP DEPTH_PART(-32, -32, 64x32, 0, 1)
#define DEPTH_BASE DEPTH_PART(-32, 0, 64x32, 32, 2)
#define DEPTH_TABLE(n, ...) {n, (const struct Subsprite[]){__VA_ARGS__}}
static const struct SubspriteTable sDepth64[] = {  /* RIDER_OCCLUSION */
    [1] = DEPTH_TABLE(9, DEPTH_ROW(0,1), DEPTH_ROW(1,2), DEPTH_ROW(2,2), DEPTH_ROW(3,2), DEPTH_BASE),
    [2] = DEPTH_TABLE(9, DEPTH_ROW(0,1), DEPTH_ROW(1,1), DEPTH_ROW(2,2), DEPTH_ROW(3,2), DEPTH_BASE),
    [3] = DEPTH_TABLE(9, DEPTH_ROW(0,1), DEPTH_ROW(1,1), DEPTH_ROW(2,1), DEPTH_ROW(3,2), DEPTH_BASE),
    [4] = DEPTH_TABLE(2, DEPTH_TOP, DEPTH_BASE),
    [5] = DEPTH_TABLE(9, DEPTH_TOP, DEPTH_ROW(4,1), DEPTH_ROW(5,2), DEPTH_ROW(6,2), DEPTH_ROW(7,2)),
    [6] = DEPTH_TABLE(9, DEPTH_TOP, DEPTH_ROW(4,1), DEPTH_ROW(5,1), DEPTH_ROW(6,2), DEPTH_ROW(7,2)),
    [7] = DEPTH_TABLE(9, DEPTH_TOP, DEPTH_ROW(4,1), DEPTH_ROW(5,1), DEPTH_ROW(6,1), DEPTH_ROW(7,2)),
    [8] = DEPTH_TABLE(1, DEPTH_PART(-32, -32, 64x64, 0, 1)),
    // Preserve the long-grass table's bottom 16px at priority 3.
    [9] = DEPTH_TABLE(9, DEPTH_TOP, DEPTH_ROW(4,2), DEPTH_ROW(5,2), DEPTH_ROW(6,3), DEPTH_ROW(7,3)),
};
// Kleen: preserve the 64px image stride. Two 32x8 pieces on the
// boundary have separate priorities. The hardware mirrors them with the
// rest of the artwork. No new tiles, sprite IDs or temporary allocations.
#define EDGE_ROW(n,l,r) DEPTH_PART(-32,(n)*8-32,32x8,(n)*8,l), DEPTH_PART(0,(n)*8-32,32x8,(n)*8+4,r)
#define EDGE_TABLES(l,r) { \
    [1] = DEPTH_TABLE(9, DEPTH_ROW(0,1), EDGE_ROW(1,l,r), DEPTH_ROW(2,2), DEPTH_ROW(3,2), DEPTH_BASE), \
    [2] = DEPTH_TABLE(9, DEPTH_ROW(0,1), DEPTH_ROW(1,1), EDGE_ROW(2,l,r), DEPTH_ROW(3,2), DEPTH_BASE), \
    [3] = DEPTH_TABLE(9, DEPTH_ROW(0,1), DEPTH_ROW(1,1), DEPTH_ROW(2,1), EDGE_ROW(3,l,r), DEPTH_BASE), \
    [4] = DEPTH_TABLE(9, DEPTH_TOP, EDGE_ROW(4,l,r), DEPTH_ROW(5,2), DEPTH_ROW(6,2), DEPTH_ROW(7,2)), \
    [5] = DEPTH_TABLE(9, DEPTH_TOP, DEPTH_ROW(4,1), EDGE_ROW(5,l,r), DEPTH_ROW(6,2), DEPTH_ROW(7,2)), \
    [6] = DEPTH_TABLE(9, DEPTH_TOP, DEPTH_ROW(4,1), DEPTH_ROW(5,1), EDGE_ROW(6,l,r), DEPTH_ROW(7,2)), \
    [7] = DEPTH_TABLE(9, DEPTH_TOP, DEPTH_ROW(4,1), DEPTH_ROW(5,1), DEPTH_ROW(6,1), EDGE_ROW(7,l,r)), \
}
static const struct SubspriteTable sDepthEdge[2][8] = { EDGE_TABLES(2,1), EDGE_TABLES(1,2) };  /* RIDER_OCCLUSION */
#undef EDGE_TABLES
#undef EDGE_ROW
#define DEPTH_SMALL(w, stride) { \
    [1] = DEPTH_TABLE(3, DEPTH_PART(-w/2,-16,w##x8,0,1), DEPTH_PART(-w/2,-8,w##x8,stride,2), DEPTH_PART(-w/2,0,w##x16,2*stride,2)), \
    [2] = DEPTH_TABLE(2, DEPTH_PART(-w/2,-16,w##x16,0,1), DEPTH_PART(-w/2,0,w##x16,2*stride,2)), \
    [3] = DEPTH_TABLE(3, DEPTH_PART(-w/2,-16,w##x16,0,1), DEPTH_PART(-w/2,0,w##x8,2*stride,1), DEPTH_PART(-w/2,8,w##x8,3*stride,2)), \
    [4] = DEPTH_TABLE(1, DEPTH_PART(-w/2,-16,w##x32,0,1)), \
}
static const struct SubspriteTable sDepth16x32[] = DEPTH_SMALL(16, 2);
static const struct SubspriteTable sDepth32[] = DEPTH_SMALL(32, 4);  /* RIDER_OCCLUSION */
#undef DEPTH_SMALL
#undef DEPTH_TABLE
#undef DEPTH_BASE
#undef DEPTH_TOP
#undef DEPTH_ROW
#undef DEPTH_PART

struct DepthOverride
{
    struct Sprite *sprite;  /* RIDER_OCCLUSION */
    const struct SubspriteTable *tables;
    u8 mode, index;
};

struct FieldDepth
{
    struct Sprite *sprite;
    const struct SubspriteTable *table;
    s32 top, height, cut, limit;
    bool8 grass;
    u8 blocked;
};

static bool32 PlanFieldDepth(struct FieldDepth *plan, struct Sprite *sprite, s32 groundRow, s32 dx, s32 dy, s32 footColumn, bool32 paired)  /* RIDER_OCCLUSION */
{
    const struct SubspriteTable *table;
    s32 width, height, left, top;
    bool32 grass;
    if (!sprite->inUse || sprite->invisible || !sprite->coordOffsetEnabled
     || sprite->oam.priority != 2 || sprite->oam.affineMode != ST_OAM_AFFINE_OFF
     || (sprite->oam.matrixNum & ST_OAM_VFLIP) || sprite->usingSheet)
        return FALSE;
    if (sprite->oam.shape == SPRITE_SHAPE(64x64) && sprite->oam.size == SPRITE_SIZE(64x64))
    {
        width = height = 64;
        table = sDepth64;  /* RIDER_OCCLUSION */
    }
    else if (sprite->oam.shape == SPRITE_SHAPE(16x32) && sprite->oam.size == SPRITE_SIZE(16x32))
    {
        width = 16;
        height = 32;
        table = sDepth16x32;
    }
    else if (sprite->oam.shape == SPRITE_SHAPE(32x32) && sprite->oam.size == SPRITE_SIZE(32x32))
    {
        width = height = 32;
        table = sDepth32;
    }
    else
        return FALSE;

    // Exclude custom composites such as the 48x48 truck. Their base OAM
    // rectangle describes one piece, not the size or stride of the artwork.
    if (-sprite->centerToCornerVecX * 2 != width || -sprite->centerToCornerVecY * 2 != height)
        return FALSE;

    grass = sprite->subspriteTables && sprite->subspriteTableNum == 4 && height == 64;
    if (sprite->subspriteTables && (sprite->subspriteMode != SUBSPRITES_ON  /* RIDER_OCCLUSION LARGE_FOLLOWERS */
     || (sprite->subspriteTableNum != 1 && !grass)))
        return FALSE;

    left = sprite->x + sprite->x2 + dx + sprite->centerToCornerVecX;
    top = sprite->y + sprite->y2 + dy + sprite->centerToCornerVecY;
    if (!paired && top >= (groundRow - 1) * 16 && height == 32)
        return FALSE;
    plan->sprite = sprite;
    plan->table = table;
    plan->top = top;
    plan->height = height;
    plan->grass = grass;
    plan->cut = GetDepthCut(sprite, left, top, width, height, groundRow, footColumn, &plan->limit, &plan->blocked);  /* RIDER_OCCLUSION */
    if (grass || !plan->cut)
        plan->blocked = 0;
    return TRUE;
}

// Kleen: use exactly the same table when budgeting and emitting OAM.
static const struct SubspriteTable *FieldDepthTable(const struct FieldDepth *plan)
{
    if (plan->blocked && plan->cut == plan->limit && plan->cut < plan->height)
        return &sDepthEdge[plan->blocked - 1][plan->cut / 8];  /* RIDER_OCCLUSION */
    return plan->table + (plan->grass ? 9 : plan->cut / 8);
}

static void ApplyFieldDepth(const struct FieldDepth *plan, struct DepthOverride *saved, u32 *count, u32 *spare)  /* RIDER_OCCLUSION */
{
    struct Sprite *sprite = plan->sprite;
    const struct SubspriteTable *table;
    u32 extra;
    if (!plan->cut || (plan->grass && plan->cut < 32)
     || *count >= OBJECT_EVENTS_COUNT + 1 + NET_PLAYER_CAPACITY)
        return;

    table = FieldDepthTable(plan);
    extra = plan->grass ? 0 : table->subspriteCount - 1;
    if (extra > *spare)
        return;
    *spare -= extra;
    saved[*count] = (struct DepthOverride){sprite, sprite->subspriteTables, sprite->subspriteMode, sprite->subspriteTableNum};
    ++*count;
    SetSubspriteTables(sprite, table);
}

// A wide mount may see a canopy outside the rider's much narrower box.
// Do not let a promoted rear strip cover the front actor. Keep the two
// cuts in world coordinates, since their local 8px rows need not align.
static void MatchRideDepth(struct FieldDepth *front, struct FieldDepth *back)  /* RIDER_OCCLUSION */
{
    s32 end;
    // Kleen: include the exposed half-row when matching the rider. If
    // the rider cannot cover it, give both halves their normal priority.
    s32 backEnd = back->top + back->cut + (back->blocked ? 8 : 0);
    if (!back->cut || front->top >= backEnd
     || back->top >= front->top + front->height)
        return;
    end = min(backEnd, front->top + front->height);
    if (front->top + front->cut < end)
    {
        // With no actual foreground in the way the full rectangle is cheapest.
        front->cut = front->limit == front->height ? front->height
                   : min(front->limit, (end - front->top + 7) & ~7);
        if (front->top + front->cut < end)
        {
            back->blocked = 0;
            back->cut = max(0, front->top + front->cut - back->top) & ~7;
        }
    }
}

// Kleen | The metal deck and its exposed fascia share BG1. A swimmer
// beside the span is in front of the fascia, but a swimmer on a shared
// crossing (15) must disappear behind the actual deck. Use the center of
// the unbobbed walking tile so the two sprites cross the edge together,
// even halfway through a step or while the camera is panning.
enum UrbanWaterDepth { WATER_NORMAL, WATER_BESIDE_DECK, WATER_UNDER_DECK };  /* BRIDGE_LAYERS RIDER_OCCLUSION */

static enum UrbanWaterDepth UrbanWaterDepthAt(const struct ObjectEvent *obj, const struct Sprite *s)
{
    s32 x = obj->currentCoords.x, y = obj->currentCoords.y;
    s32 dx, dy;
    s16 left, top;

    GetMapCoordsFromSpritePos(x, y, &left, &top);
    if (s->x < left || s->x >= left + 16)
        x = obj->previousCoords.x;
    if (s->y - s->centerToCornerVecY - 8 < top || s->y - s->centerToCornerVecY - 8 >= top + 16)
        y = obj->previousCoords.y;

    if (MapGridGetElevationAt(x, y) == 15)
        return WATER_UNDER_DECK;  /* BRIDGE_LAYERS RIDER_OCCLUSION */
    if (MapGridGetElevationAt(x, y) != 1)
        return WATER_NORMAL;

    // A 64px mount can overlap the bridge up to two columns away and
    // four rows overhead. Leave distant shores to the canopy renderer.
    for (dy = 0; dy <= 4; ++dy)
        for (dx = -2; dx <= 2; ++dx)
            if (MapGridGetElevationAt(x + dx, y - dy) == 15)
                return WATER_BESIDE_DECK;
    return WATER_NORMAL;
}

// Kleen | On the metal slopes two walking actors can be a step apart
// but still have different inherited levels. OAM sorts level before Y,
// which puts the north walker over a follower standing closer to us.
// Keep the two separate objects in foot order just for this draw. A
// mounted pair instead uses the seating order defined by its ride data.
static struct Sprite *UrbanRampFrontSprite(u8 *subpriority)  /* BRIDGE_LAYERS RIDER_OCCLUSION */
{
    const u16 ramp = 0x2D4; // Mauville metal slope, including its level-0 foot.
    u8 id = GetFollowerObjectId();
    const struct ObjectEvent *a, *b;
    struct Sprite *front, *rear;
    if (id >= OBJECT_EVENTS_COUNT || gPlayerAvatar.objectEventId >= OBJECT_EVENTS_COUNT)
        return NULL;
    a = &gObjectEvents[gPlayerAvatar.objectEventId];
    b = &gObjectEvents[id];
    if (!a->active || !b->active || a->fixedPriority || b->fixedPriority
     || a->spriteId >= MAX_SPRITES || b->spriteId >= MAX_SPRITES
     || b->graphicsId != OBJ_EVENT_GFX_FOLLOW_MON_PARTNER
     || !((a->previousElevation == 3 && b->previousElevation == 4)
       || (a->previousElevation == 4 && b->previousElevation == 3)))
        return NULL;
    if (MapGridGetMetatileIdAt(a->currentCoords.x, a->currentCoords.y) != ramp
     && MapGridGetMetatileIdAt(b->currentCoords.x, b->currentCoords.y) != ramp)
        return NULL;
    front = &gSprites[a->previousElevation == 3 ? a->spriteId : b->spriteId];
    rear  = &gSprites[a->previousElevation == 4 ? a->spriteId : b->spriteId];
    if (!front->inUse || !rear->inUse || front->invisible || rear->invisible
     || front->oam.priority != 2 || rear->oam.priority != 1 || !rear->subpriority
     || front->y - front->centerToCornerVecY <= rear->y - rear->centerToCornerVecY)
        return NULL;
    *subpriority = rear->subpriority - 1;
    return front;
}

// Kleen | On level-zero ground an actor inherits the approach elevation.
// Check the open path along the player's row, then up the trainer's
// column. On Water Front the corner above the player is a cliff, but the
// ground below the trainer connects the two rows. A real barrier, bridge
// or abrupt level change must keep its own layering.
static bool32 IsOpenTransition(s32 x, s32 y, s32 npcX, s32 npcY)
{
    bool32 crossed = FALSE;
    for (;;)
    {
        u32 elevation = MapGridGetElevationAt(x, y);
        u32 behavior = MapGridGetMetatileBehaviorAt(x, y);
        if (MapGridIsImpassableAt(x, y) || (elevation != 0 && elevation != 3 && elevation != 4)
            || (behavior != MB_NORMAL && behavior != MB_MOUNTAIN_TOP))
            return FALSE;
        if (!elevation)
            crossed = TRUE;
        if (x != npcX)
            x += x < npcX ? 1 : -1;
        else if (y > npcY)
            --y;
        else
            return crossed;
    }
}

static bool32 FieldSpritesOverlap(const struct Sprite *a, const struct Sprite *b)
{
    s32 dx = a->x + a->x2 - b->x - b->x2;
    s32 dy = a->y + a->y2 - b->y - b->y2;
    return abs(dx) < -a->centerToCornerVecX - b->centerToCornerVecX
        && abs(dy) < -a->centerToCornerVecY - b->centerToCornerVecY;
}

// Kleen | The trees north of the Quest Board can lift an entire walking
// partner above BG1 when its idle bob touches the canopy. The board is
// an OBJ, so the tile scan cannot see it. Keep the head above the trees,
// but leave any 8px strip touching the board at normal walking priority.
// The unbobbed feet decide who is in front, even during a camera pan.
static void LimitPartnerDepthAtQuestBoard(struct FieldDepth *plan, const struct Sprite *board)
{
    const struct Sprite *partner = plan->sprite;
    s32 boardTop, partnerTop, limit;
    if (partner->y - partner->centerToCornerVecY >= board->y - board->centerToCornerVecY
        || !FieldSpritesOverlap(partner, board))
        return;
    boardTop = board->y + board->y2 + board->centerToCornerVecY;
    partnerTop = partner->y + partner->y2 + partner->centerToCornerVecY;
    limit = max(0, boardTop - partnerTop) & ~7;
    if (limit <= plan->cut)
    {
        plan->cut = limit;
        plan->blocked = 0; // No promoted half-row across the top edge.
    }
}

struct TransitionNpc
{
    u8 spriteId, subpriority;
};

static u32 MatchTransitionNpcs(struct TransitionNpc *saved)
{
    const struct ObjectEvent *player;
    const struct Sprite *rider;
    s32 x, y, i;
    u32 count = 0;
    u8 mount;
    if (gPlayerAvatar.objectEventId >= OBJECT_EVENTS_COUNT || !gBackupMapLayout.map)
        return 0;
    player = &gObjectEvents[gPlayerAvatar.objectEventId];
    if (!player->active || player->fixedPriority || player->previousElevation != 3
        || player->spriteId >= MAX_SPRITES)
        return 0;
    rider = &gSprites[player->spriteId];
    if (!rider->inUse || rider->invisible || rider->oam.priority != 2)
        return 0;

    x = player->currentCoords.x;
    y = player->currentCoords.y;
    mount = Rogue_GetGroundMountSprite(gPlayerAvatar.objectEventId);
    for (i = 0; i < OBJECT_EVENTS_COUNT; ++i)
    {
        const struct ObjectEvent *npc = &gObjectEvents[i];
        struct Sprite *rear;
        if (!npc->active || npc->fixedPriority || npc->previousElevation != 4
            || npc->spriteId >= MAX_SPRITES || abs(npc->currentCoords.x - x) > 2
            || npc->currentCoords.y >= y || npc->currentCoords.y < y - 2)
            continue;
        rear = &gSprites[npc->spriteId];
        if (!rear->inUse || rear->invisible || rear->oam.priority != 1
            || rear->subspriteMode != SUBSPRITES_ON || !rear->subspriteTables
            || rear->subspriteTableNum != 2 || Rogue_IsActiveRideMonObject(i)
            || rider->y - rider->centerToCornerVecY <= rear->y - rear->centerToCornerVecY)
            continue;
        if (!FieldSpritesOverlap(rider, rear) && (mount >= MAX_SPRITES
            || !gSprites[mount].inUse || gSprites[mount].invisible || !FieldSpritesOverlap(&gSprites[mount], rear)))
            continue;
        if (!IsOpenTransition(x, y, npc->currentCoords.x, npc->currentCoords.y))
            continue;

        // Kleen | AddSpriteToOamBuffer normally overwrites the sort
        // priority with the subsprite's priority. Match both for this
        // draw so the trainer cannot cover the saddle or a wide head.
        saved[count++] = (struct TransitionNpc){npc->spriteId, rear->subpriority};
        rear->oam.priority = 2;
        rear->subspriteMode = SUBSPRITES_IGNORE_PRIORITY;
        SetObjectSubpriorityByElevation(3, rear, 1);
        // Keep a slot for a mount drawn just behind the rider mid-step.
        rear->subpriority = max(rear->subpriority, rider->subpriority + 2);
    }
    return count;
}

// Kleen | The field and OBJ both store eight 4bpp pixels per word.
// Reduce each palette index to one bit, then expand only the nonzero
// indices to 0xF. Gaps between blades keep the original pose.
static inline u32 GrassRowMask(u32 pixels, bool32 reverse)
{
    pixels |= pixels >> 2;
    pixels |= pixels >> 1;
    pixels &= 0x11111111u;
    if (reverse)
    {
        // Swap adjacent pixels, then pairs, then the two four-pixel halves.
        pixels = ((pixels & 0x01010101u) << 4) | ((pixels >> 4) & 0x01010101u);
        pixels = ((pixels & 0x00FF00FFu) << 8) | ((pixels >> 8) & 0x00FF00FFu);
        pixels = (pixels << 16) | (pixels >> 16);
    }
    return pixels * 15u;
}

struct GrassFrame
{
    u32 *tiles;
    s32 left, top, width;
    bool32 hFlip;
};

// Kleen | Resolve flips and the horizontal offset once per
// 8x8 field tile. Only the rows in [start, end) reach the sprite's feet.
static void MaskGrassTile(const struct GrassFrame *frame, u16 entry, s32 x, s32 start, s32 end)
{
    const u32 *rows = (const u32 *)BG_CHAR_ADDR(0) + (entry & 0x3FF) * 8;
    bool32 reverse = frame->hFlip != ((entry & BG_TILE_H_FLIP(0)) != 0);
    u32 flipY = (entry & BG_TILE_V_FLIP(0)) ? 7 : 0;
    s32 sx = x - frame->left;
    s32 y, column;
    u32 shift;

    if (sx <= -8 || sx >= frame->width)
        return;
    if (frame->hFlip)
        sx = frame->width - 8 - sx;
    column = sx & ~7;
    shift = (sx & 7) * 4;
    for (y = start; y < end; ++y)
    {
        s32 sy = y - frame->top;
        u32 *line = frame->tiles + (sy >> 3) * frame->width + (sy & 7);
        u32 pixels = rows[(y & 7) ^ flipY];
        u32 mask;
        if (!pixels)
            continue;
        mask = GrassRowMask(pixels, reverse);
        // Mid-step, one field row may span two OBJ tiles eight words
        // apart. Either half can fall outside the sprite at its edges.
        if (column >= 0)
            line[column] &= ~(mask << shift);
        if (shift && column + 8 < frame->width)
            line[column + 8] &= ~(mask >> (32 - shift));
    }
}

// Kleen | Static grass and its animated overlay both key the ground
// colour to zero. Read the actual world-aligned leaves under a raised mon
// or either part of a mounted pair. Coverage is independent of the
// facing direction and the tile we entered from.
static s16 MaskedGrassFrame(const struct ObjectEvent *obj, const struct Sprite *sprite)
{
    const struct Sprite *walker = &gSprites[obj->spriteId];
    s32 width = -2 * sprite->centerToCornerVecX;
    s32 height = -2 * sprite->centerToCornerVecY;
    s16 originX, originY;
    struct GrassFrame frame;
    s32 feet, row, col;
    s16 tile = -1;

    if (!sprite->inUse || sprite->invisible || sprite->usingSheet || !gBackupMapLayout.map
     || sprite->oam.affineMode != ST_OAM_AFFINE_OFF || sprite->oam.bpp != ST_OAM_4BPP
     || (sprite->oam.matrixNum & ST_OAM_VFLIP)
     || !((height == 32 && (width == 16 || width == 32)) || (height == 64 && width == 64)))
        return -1;

    // Kleen | The map origin moves a full tile before the camera catches
    // up. Use the same sub-tile correction as other map-anchored sprites.
    SetSpritePosToMapCoords(obj->currentCoords.x, obj->currentCoords.y, &originX, &originY);
    frame.width = width;
    frame.hFlip = (sprite->oam.matrixNum & ST_OAM_HFLIP) != 0;
    frame.left = (s16)(sprite->x + sprite->x2 - width / 2 - originX);
    frame.top = (s16)(sprite->y + sprite->y2 - height / 2 - originY);
    feet = (s16)(walker->y - walker->centerToCornerVecY - originY);
    // A south-edge metatile is the base of the grass behind us. A
    // completed step there must clear the old cover even when the last
    // metatile and an adjacent hoof are both in encounter grass.
    if (!MetatileBehavior_IsPokeGrass(obj->currentMetatileBehavior)
     && feet == 16 && (s16)(walker->x - originX) == 8)
        return -1;
    for (row = max(frame.top, feet - 16) >> 4; row <= (frame.top + height - 1) >> 4; ++row)
    {
        for (col = frame.left >> 4; col <= (frame.left + width - 1) >> 4; ++col)
        {
            s32 gx = obj->currentCoords.x + col, gy = obj->currentCoords.y + row;
            s32 start, end;
            u8 behavior = MapGridGetMetatileBehaviorAt(gx, gy);
            const u16 *leaves;
            u16 id;
            if (!MetatileBehavior_IsPokeGrass(behavior))
                continue;
            // A full row of long grass hides the legs. Normal grass only
            // overlaps the tips. The south edge is already behind us.
            start = max(row * 16, feet - (MetatileBehavior_IsTallGrass(behavior) ? 6 : 16));
            start = max(start, frame.top);
            end = min(frame.top + height, (row + 1) * 16);
            if (start >= end)
                continue;
            id = MapGridGetMetatileIdAt(gx, gy);
            if (id >= NUM_METATILES_IN_PRIMARY)
                continue;
            leaves = gMapHeader.mapLayout->primaryTileset->metatiles + id * NUM_TILES_PER_METATILE;
            if (tile < 0)
            {
                tile = CopySpriteTilesForFrame(sprite->oam.tileNum, width * height / 64);
                if (tile < 0)
                    return -1; // Preserve shared graphics even when OBJ tiles run out.
                frame.tiles = (u32 *)OBJ_VRAM0 + tile * 8;
            }
            // Each 16x16 metatile contains two pairs of 8x8 tiles.
            while (start < end)
            {
                const u16 *pair = leaves + ((start & 8) ? 2 : 0);
                s32 next = min((start & ~7) + 8, end);
                MaskGrassTile(&frame, pair[0], col * 16, start, next);
                MaskGrassTile(&frame, pair[1], col * 16 + 8, start, next);
                start = next;
            }
        }
    }
    return tile;
}

// Kleen | The walking animation lifts a mon by one pixel. At the top
// of long grass that puts the first row of the low-priority half behind
// solid ground. Keep the hardware split inside the patch and mid-step.
static bool32 IsRaisedAtGrassEdge(struct ObjectEvent *obj, const struct Sprite *s, s32 dx, s32 dy)
{
    s16 originX, originY;
    s16 feet;
    s32 column, row;

    if (s->y2 != -1 || s->subspriteMode != SUBSPRITES_ON || !s->subspriteTables
        || (s->subspriteTableNum != 4 && s->subspriteTableNum != 5)
        || !gBackupMapLayout.map || !FollowMon_IsMonObject(obj, FALSE)
        || !MetatileBehavior_IsLongGrass(obj->currentMetatileBehavior))
        return FALSE;

    // The usual bare ground above a patch is already behind OBJ.
    // Only copy an image if a BG2 tile overlaps the lifted row. Scan
    // the whole width, including a half-tile movement or ring wrap.
    if (gOverworldTilemapBuffer_Bg2)
    {
        s32 y = s->y - s->centerToCornerVecY + dy - 17;
        s32 x = s->x + s->x2 + dx;
        const u16 *line = gOverworldTilemapBuffer_Bg2 + ((y >> 3) & 31) * 32;
        s32 left = (x + s->centerToCornerVecX) >> 3;
        s32 right = (x - s->centerToCornerVecX - 1) >> 3;
        while (left <= right && !(line[left & 31] & 0x3FF))
            ++left;
        if (left > right)
            return FALSE;
    }

    // Map coordinates advance at the start of a step. Sample under the
    // unbobbed sprite, independent of scrolling and the facing direction.
    SetSpritePosToMapCoords(obj->currentCoords.x, obj->currentCoords.y, &originX, &originY);
    feet = (s16)(s->y - s->centerToCornerVecY - originY);
    if (feet & 15)
        return FALSE;
    row = obj->currentCoords.y + (feet >> 4) - 1;
    column = obj->currentCoords.x + ((s16)(s->x - originX) >> 4);
    return !MetatileBehavior_IsLongGrass(MapGridGetMetatileBehaviorAt(column, row - 1));
}

// Kleen | BG1 holds tree tops and bridge decks. Draw both airborne parts
// above it, below BG0 windows and ahead of walkers on the upper route
// (subpriority 83 and up). Keep the ground priority for the shadow and
// restore the native sprite state immediately after emitting this frame.
struct FlightDepth
{
    u8 id, priority, subpriority, mode;
};

static void ApplyFlightDepth(struct FlightDepth *old, u8 id, u8 order)
{
    struct Sprite *s = &gSprites[id];
    *old = (struct FlightDepth){id, s->oam.priority, s->subpriority, s->subspriteMode};
    s->oam.priority = 1;
    s->subpriority = order;
    // No grass cut or per-strip priority in flight. One OBJ per part.
    s->subspriteMode = SUBSPRITES_OFF;
}

static void BuildOverworldOamBuffer(void)  /* BRIDGE_LAYERS RIDER_OCCLUSION */
{
    struct DepthOverride saved[OBJECT_EVENTS_COUNT + 1 + NET_PLAYER_CAPACITY];
    struct { u16 id, tile; } masked[MAX_SPRITES];
    u32 maskedCount = 0;
    struct { u8 id, table; s16 y2; } grassDraws[OBJECT_EVENTS_COUNT];
    u32 grassCount = 0;
    struct FlightDepth flying[2 * (1 + NET_PLAYER_CAPACITY)];
    u32 flyingCount = 0;
    u32 i, count = 0, used = 0, spare;
    u32 riders = 0;
    bool32 hasUpperNpc = FALSE;
    const struct Sprite *questBoard = NULL;
    s16 dx, dy;
    if (!gMapHeader.mapLayout || !gOverworldTilemapBuffer_Bg1)
    {
        BuildOamBuffer();
        return;
    }
    GetCameraOffsetWithPan(&dx, &dy);
    dx += gSpriteCoordOffsetX;
    dy += gSpriteCoordOffsetY;
    // Kleen | Long grass normally hides the lower half of a walker.
    // The rider sits above that line. Use its normal body for this draw,
    // leaving the grass effect at the mount's feet and preserving the
    // species-specific front/back order in all four directions.
    for (i = 0; i < OBJECT_EVENTS_COUNT; ++i)
    {
        struct ObjectEvent *obj = &gObjectEvents[i];
        struct Sprite *s;
        u8 mount;
        if (!obj->active || obj->spriteId >= MAX_SPRITES || obj->fixedPriority)
            continue;
        s = &gSprites[obj->spriteId];
        if (!s->inUse || s->invisible)
            continue;
        // Kleen | Reuse this pass for the next depth pass. Most actors
        // are walkers, so avoid two more ride lookups per visible wild mon.
        if (obj->previousElevation == 4)
            hasUpperNpc = TRUE;
        if (obj->graphicsId == OBJ_EVENT_GFX_QUEST_BOARD
            && gMapHeader.mapLayoutId == LAYOUT_ROGUE_AREA_ADVENTURE_ENTRANCE)
            questBoard = s;
        if (!Rogue_IsActiveRideMonObject(i))
        {
            if (IsRaisedAtGrassEdge(obj, s, dx, dy))
            {
                // Use the rider's world-aligned blade mask on a private
                // frame. If OBJ tiles are exhausted, ground this draw only.
                s16 tile = MaskedGrassFrame(obj, s);
                grassDraws[grassCount].y2 = s->y2;
                grassDraws[grassCount].id = obj->spriteId;
                grassDraws[grassCount].table = s->subspriteTableNum;
                if (tile >= 0)
                {
                    masked[maskedCount].id = obj->spriteId;
                    masked[maskedCount++].tile = s->oam.tileNum;
                    s->oam.tileNum = tile;
                    s->subspriteTableNum = s->subspriteTableNum == 4 ? 1 : 2;
                }
                else
                {
                    s->y2 = 0;
                }
                ++grassCount;
            }
            continue;
        }
        riders |= 1u << i;
        if (Rogue_GetAirborneRide(i, &mount))
        {
            // Keep each species' saddle order, including south-facing Arceus.
            bool32 paired = mount < MAX_SPRITES && gSprites[mount].inUse;
            bool32 mountFirst = paired && gSprites[mount].subpriority < s->subpriority;
            ApplyFlightDepth(&flying[flyingCount++], obj->spriteId, 80 + mountFirst);
            if (paired)
                ApplyFlightDepth(&flying[flyingCount++], mount, 80 + !mountFirst);
            continue;
        }
        if (MetatileBehavior_IsPokeGrass(obj->currentMetatileBehavior) || MetatileBehavior_IsPokeGrass(obj->previousMetatileBehavior))
        {
            mount = Rogue_GetGroundMountSprite(i);
            if (mount < MAX_SPRITES)
            {
                u32 part;
                for (part = 0; part < 2 && maskedCount < ARRAY_COUNT(masked); ++part)
                {
                    u8 id = part ? obj->spriteId : mount;
                    s16 tile = MaskedGrassFrame(obj, &gSprites[id]);
                    if (tile >= 0)
                    {
                        masked[maskedCount].id = id;
                        masked[maskedCount++].tile = gSprites[id].oam.tileNum;
                        gSprites[id].oam.tileNum = tile;
                    }
                }
            }
        }
        if (s->subspriteMode == SUBSPRITES_ON && s->subspriteTables
            && (s->subspriteTableNum == 4 || s->subspriteTableNum == 5)
            && grassCount < ARRAY_COUNT(grassDraws))
        {
            grassDraws[grassCount].id = obj->spriteId;
            grassDraws[grassCount].y2 = s->y2;
            grassDraws[grassCount++].table = s->subspriteTableNum;
            s->subspriteTableNum = s->subspriteTableNum == 4 ? 1 : 2;
        }
    }
    // Reserve room for all existing objects, including grass and field effects.
    for (i = 0; i < MAX_SPRITES; ++i)
    {
        struct Sprite *s = &gSprites[i];
        // Kleen | The camera and affine animation have both advanced now.
        // Clip the copy only for OAM, preserving the shared source frame.
        if (!s->inUse || s->invisible)
            continue;
        if (s->waterImpact)
        {
            ++used; // Kleen | A splash or ring is always one 4bpp OBJ.
            continue;
        }
        if (s->fieldReflection && maskedCount < ARRAY_COUNT(masked))
        {
            // Kleen | The actor may still be visible while its mirror
            // has gone below the screen. Cull in display coordinates,
            // not the wrapping background coordinates used for clipping.
            s16 x = s->x + s->x2 + (s->coordOffsetEnabled ? gSpriteCoordOffsetX : 0);
            s16 y = s->y + s->y2 + (s->coordOffsetEnabled ? gSpriteCoordOffsetY : 0);
            masked[maskedCount].id = i;
            masked[maskedCount++].tile = s->oam.tileNum;
            if (x + s->centerToCornerVecX >= DISPLAY_WIDTH || x <= s->centerToCornerVecX
             || y + s->centerToCornerVecY >= DISPLAY_HEIGHT || y <= s->centerToCornerVecY)
                s->invisible = TRUE;
            else
                ClipFieldReflection(s, dx, dy);
        }
        if (!s->invisible)
            used += s->subspriteMode && s->subspriteTables
                ? max(1, s->subspriteTables[s->subspriteTableNum].subspriteCount) : 1;
    }
    spare = used < gOamLimit ? gOamLimit - used : 0;
    for (i = 0; i < OBJECT_EVENTS_COUNT; ++i)  /* RIDER_OCCLUSION */
    {
        struct ObjectEvent *obj = &gObjectEvents[i];
        struct Sprite *s;
        struct FieldDepth riderPlan, mountPlan;
        u8 mount;
        s32 groundRow, footColumn;
        enum UrbanWaterDepth water = WATER_NORMAL;  /* BRIDGE_LAYERS RIDER_OCCLUSION */
        if (!obj->active || obj->fixedPriority || obj->spriteId >= MAX_SPRITES
         || obj->previousElevation >= 13)
            continue;
        s = &gSprites[obj->spriteId];
        if (!s->inUse || s->invisible || s->oam.priority != 2)
            continue;
        if (obj->previousElevation == 1 && gMapHeader.mapLayoutId == LAYOUT_ROGUE_ROUTE_URBAN0)
            water = UrbanWaterDepthAt(obj, s);
        if (water == WATER_UNDER_DECK)
            continue;

        // Only genuine shore water gets the canopy correction. Keep other
        // bridges, lower dry routes, flying mounts and reflections unchanged.
        if (water == WATER_NORMAL && ((obj->previousElevation < 3
          && (obj->previousElevation != 1
           || obj->currentMetatileBehavior >= NUM_METATILE_BEHAVIORS
           || !MetatileBehavior_IsSurfableWaterOrUnderwater(obj->currentMetatileBehavior)))
         || MetatileBehavior_IsBridgeOverWater(obj->currentMetatileBehavior)  /* BRIDGE_LAYERS RIDER_OCCLUSION */
         || MetatileBehavior_IsBridgeOverWater(obj->previousMetatileBehavior)))
            continue;
        mount = SPRITE_NONE;
        if (riders & (1u << i))
        {
            mount = Rogue_GetGroundMountSprite(i);
            if (mount == SPRITE_NONE)
                continue;
        }
        groundRow = (s->y - s->centerToCornerVecY + dy - 8) >> 4;
        // Reserve -1 for the water path, even when the map wraps to the left.
        footColumn = obj->previousElevation == 1 ? -1 : (((s->x + dx) >> 3) & 31);
        if (!PlanFieldDepth(&riderPlan, s, groundRow, dx, dy, footColumn, mount < MAX_SPRITES))
            continue;
        if (questBoard && riderPlan.cut && mount == SPRITE_NONE
            && obj->graphicsId == OBJ_EVENT_GFX_FOLLOW_MON_PARTNER)
            LimitPartnerDepthAtQuestBoard(&riderPlan, questBoard);
        if (water == WATER_BESIDE_DECK)
            riderPlan.cut = riderPlan.height;
        if (mount < MAX_SPRITES)
        {
            u32 extra = 0;
            if (!PlanFieldDepth(&mountPlan, &gSprites[mount], groundRow, dx, dy, footColumn, TRUE))  /* RIDER_OCCLUSION */
                continue;
            if (water == WATER_BESIDE_DECK)
                mountPlan.cut = mountPlan.height;
            if (s->subpriority < gSprites[mount].subpriority)
                MatchRideDepth(&riderPlan, &mountPlan);
            else
                MatchRideDepth(&mountPlan, &riderPlan);
            // Reserve both changes together or retain the native pair.
            if (riderPlan.cut)
                extra += FieldDepthTable(&riderPlan)->subspriteCount - 1;  /* RIDER_OCCLUSION */
            if (mountPlan.cut)
                extra += FieldDepthTable(&mountPlan)->subspriteCount - 1;
            if (extra > spare || count + 2 > ARRAY_COUNT(saved))
                continue;
            ApplyFieldDepth(&mountPlan, saved, &count, &spare);
        }
        ApplyFieldDepth(&riderPlan, saved, &count, &spare);
    }
    // Give the nearer walker both the correct sort key and the same BG
    // depth as the walker on the ramp. No extra OBJ or tile is allocated.
    u8 order;
    struct Sprite *front = gMapHeader.mapLayoutId == LAYOUT_ROGUE_ROUTE_URBAN0  /* BRIDGE_LAYERS RIDER_OCCLUSION */
                         ? UrbanRampFrontSprite(&order) : NULL;
    if (front)
    {
        u8 subpriority = front->subpriority;
        u8 mode = front->subspriteMode;
        front->oam.priority = 1;
        front->subpriority = order;
        if (mode == SUBSPRITES_ON)  /* RIDER_OCCLUSION LARGE_FOLLOWERS */
            front->subspriteMode = SUBSPRITES_IGNORE_PRIORITY;
        BuildOamBuffer();
        front->oam.priority = 2;
        front->subpriority = subpriority;
        front->subspriteMode = mode;
    }
    else
    {
        struct TransitionNpc npcs[OBJECT_EVENTS_COUNT];
        u32 npcCount = hasUpperNpc ? MatchTransitionNpcs(npcs) : 0;
        BuildOamBuffer();
        while (npcCount)
        {
            const struct TransitionNpc *old = &npcs[--npcCount];
            struct Sprite *rear = &gSprites[old->spriteId];
            rear->oam.priority = 1;
            rear->subspriteMode = SUBSPRITES_ON;
            rear->subpriority = old->subpriority;
        }
    }
    while (flyingCount)
    {
        const struct FlightDepth *old = &flying[--flyingCount];
        struct Sprite *s = &gSprites[old->id];
        s->oam.priority = old->priority;
        s->subpriority = old->subpriority;
        s->subspriteMode = old->mode;
    }
    while (maskedCount)
    {
        struct Sprite *s = &gSprites[masked[--maskedCount].id];
        s->oam.tileNum = masked[maskedCount].tile;
        s->invisible = FALSE;
    }
    while (count)
    {
        struct DepthOverride *old = &saved[--count];  /* RIDER_OCCLUSION */
        old->sprite->subspriteTables = old->tables;
        old->sprite->subspriteMode = old->mode;
        old->sprite->subspriteTableNum = old->index;
    }
    while (grassCount)
    {
        struct Sprite *s = &gSprites[grassDraws[--grassCount].id];
        s->subspriteTableNum = grassDraws[grassCount].table;
        s->y2 = grassDraws[grassCount].y2;
    }
}

#if TESTING
void TestBuildOverworldOamBuffer(void)  /* RIDER_OCCLUSION */
{
    BuildOverworldOamBuffer();
}
#endif

static void OverworldBasic(void)
{
    ScriptContext_RunScript();
    RunTasks();
    AnimateSprites();
    CameraUpdate();
    UpdateCameraPanning();
    BuildOverworldOamBuffer();  /* RIDER_OCCLUSION */
    UpdatePaletteFade();
    UpdateTilesetAnimations();
    DoScheduledBgTilemapCopiesToVram();
}

// This CB2 is used when starting
void CB2_OverworldBasic(void)
{
    OverworldBasic();
}

void CB2_Overworld(void)
{
    bool32 fading = (gPaletteFade.active != 0);
    if (fading)
        SetVBlankCallback(NULL);
    OverworldBasic();
    if (fading)
        SetFieldVBlankCallback();
}

void SetMainCallback1(MainCallback cb)
{
    gMain.callback1 = cb;
}

// This function is never called.
void SetUnusedCallback(void *func)
{
    sUnusedOverworldCallback = func;
}

static bool8 RunFieldCallback(void)
{
    if (gFieldCallback2)
    {
        if (!gFieldCallback2())
        {
            return FALSE;
        }
        else
        {
            gFieldCallback2 = NULL;
            gFieldCallback = NULL;
        }
    }
    else
    {
        if (gFieldCallback)
            gFieldCallback();
        else
            FieldCB_DefaultWarpExit();

        gFieldCallback = NULL;
    }

    return TRUE;
}

void CB2_NewGame(void)
{
    FieldClearVBlankHBlankCallbacks();
    StopMapMusic();
    ResetSafariZoneFlag_();
    NewGameInitData();
    ResetInitialPlayerAvatarState();
    PlayTimeCounter_Start();
    ScriptContext_Init();
    UnlockPlayerFieldControls();
    gFieldCallback = NULL;//ExecuteTruckSequence;
    gFieldCallback2 = NULL;
    DoMapLoadLoop(&gMain.state);
    SetFieldVBlankCallback();
    SetMainCallback1(CB1_Overworld);
    SetMainCallback2(CB2_Overworld);
}

void CB2_WhiteOut(void)
{
    u8 state;

    if (++gMain.state >= 120)
    {
        FieldClearVBlankHBlankCallbacks();
        StopMapMusic();
        ResetSafariZoneFlag_();
        DoWhiteOut();
        ResetInitialPlayerAvatarState();
        ScriptContext_Init();
        UnlockPlayerFieldControls();
        gFieldCallback = FieldCB_WarpExitFadeFromBlack;
        state = 0;
        DoMapLoadLoop(&state);
        SetFieldVBlankCallback();
        SetMainCallback1(CB1_Overworld);
        SetMainCallback2(CB2_Overworld);
    }
}

void CB2_LoadMap(void)
{
    FieldClearVBlankHBlankCallbacks();
    ScriptContext_Init();
    UnlockPlayerFieldControls();
    SetMainCallback1(NULL);
    SetMainCallback2(CB2_DoChangeMap);
    gMain.savedCallback = CB2_LoadMap2;
}

static void CB2_LoadMap2(void)
{
    DoMapLoadLoop(&gMain.state);
    SetFieldVBlankCallback();
    SetMainCallback1(CB1_Overworld);
    SetMainCallback2(CB2_Overworld);
}

void CB2_ReturnToFieldContestHall(void)
{
    if (!gMain.state)
    {
        FieldClearVBlankHBlankCallbacks();
        ScriptContext_Init();
        UnlockPlayerFieldControls();
        SetMainCallback1(NULL);
    }
    if (LoadMapInStepsLocal(&gMain.state, TRUE))
    {
        SetFieldVBlankCallback();
        SetMainCallback1(CB1_Overworld);
        SetMainCallback2(CB2_Overworld);
    }
}

void CB2_ReturnToFieldCableClub(void)
{
    FieldClearVBlankHBlankCallbacks();
    gFieldCallback = FieldCB_ReturnToFieldWirelessLink;
    SetMainCallback2(CB2_LoadMapOnReturnToFieldCableClub);
}

static void CB2_LoadMapOnReturnToFieldCableClub(void)
{
    if (LoadMapInStepsLink(&gMain.state))
    {
        SetFieldVBlankCallback();
        SetMainCallback1(CB1_OverworldLink);
        ResetAllMultiplayerState();
        SetMainCallback2(CB2_Overworld);
    }
}

void CB2_ReturnToField(void)
{
    if (IsOverworldLinkActive() == TRUE)
    {
        SetMainCallback2(CB2_ReturnToFieldLink);
    }
    else
    {
        FieldClearVBlankHBlankCallbacks();
        SetMainCallback2(CB2_ReturnToFieldLocal);
    }
}

static void CB2_ReturnToFieldLocal(void)
{
    if (ReturnToFieldLocal(&gMain.state))
    {
        Rogue_OnReturnToField();
        SetFieldVBlankCallback();
        SetMainCallback2(CB2_Overworld);
    }
}

static void CB2_ReturnToFieldLink(void)
{
    if (!Overworld_IsRecvQueueAtMax() && ReturnToFieldLink(&gMain.state))
        SetMainCallback2(CB2_Overworld);
}

void CB2_ReturnToFieldFromMultiplayer(void)
{
    FieldClearVBlankHBlankCallbacks();
    StopMapMusic();
    SetMainCallback1(CB1_OverworldLink);
    ResetAllMultiplayerState();

    if (gWirelessCommType != 0)
        gFieldCallback = FieldCB_ReturnToFieldWirelessLink;
    else
        gFieldCallback = FieldCB_ReturnToFieldCableLink;

    ScriptContext_Init();
    UnlockPlayerFieldControls();
    CB2_ReturnToField();
}

void CB2_ReturnToFieldWithOpenMenu(void)
{
    FieldClearVBlankHBlankCallbacks();
    gFieldCallback2 = FieldCB_ReturnToFieldOpenStartMenu;
    CB2_ReturnToField();
}

void CB2_ReturnToFieldContinueScript(void)
{
    FieldClearVBlankHBlankCallbacks();
    gFieldCallback = FieldCB_ContinueScript;
    CB2_ReturnToField();
}

void CB2_ReturnToFieldContinueScriptPlayMapMusic(void)
{
    FieldClearVBlankHBlankCallbacks();
    gFieldCallback = FieldCB_ContinueScriptHandleMusic;
    CB2_ReturnToField();
}

void CB2_ReturnToFieldFadeFromBlack(void)
{
    FieldClearVBlankHBlankCallbacks();
    gFieldCallback = FieldCB_WarpExitFadeFromBlack;
    CB2_ReturnToField();
}

static void FieldCB_FadeTryShowMapPopup(void)
{
    if (gMapHeader.showMapName == TRUE)
        ShowMapNamePopup();
    FieldCB_WarpExitFadeFromBlack();
}

void CB2_ContinueSavedGame(void)
{
    u8 trainerHillMapId;

    // RogueNote: rest handle continue

    FieldClearVBlankHBlankCallbacks();
    StopMapMusic();
    ResetSafariZoneFlag_();
    if (gSaveFileStatus == SAVE_STATUS_ERROR)
        ResetWinStreaks();

    LoadSaveblockMapHeader();
    ClearDiveAndHoleWarps();
    trainerHillMapId = GetCurrentTrainerHillMapId();
    if (trainerHillMapId != 0 && trainerHillMapId != TRAINER_HILL_ENTRANCE)
        LoadTrainerHillFloorObjectEventScripts();
    else
        LoadSaveblockObjEventScripts();

    UnfreezeObjectEvents();
    DoTimeBasedEvents();
    UpdateMiscOverworldStates();
    if (trainerHillMapId != 0)
        InitTrainerHillMap();
    else
        InitMapFromSavedGame();

    PlayTimeCounter_Start();
    ScriptContext_Init();
    UnlockPlayerFieldControls();
    InitMatchCallCounters();
    if (UseContinueGameWarp() == TRUE)
    {
        ClearContinueGameWarpStatus();
        SetWarpDestinationToContinueGameWarp();
        WarpIntoMap();
        SetMainCallback2(CB2_LoadMap);
    }
    else
    {
        gFieldCallback = FieldCB_FadeTryShowMapPopup;
        SetMainCallback1(CB1_Overworld);
        CB2_ReturnToField();
    }
}

static void FieldClearVBlankHBlankCallbacks(void)
{
    if (UsedPokemonCenterWarp() == TRUE)
        CloseLink();

    if (gWirelessCommType != 0)
    {
        EnableInterrupts(INTR_FLAG_VBLANK | INTR_FLAG_VCOUNT | INTR_FLAG_TIMER3 | INTR_FLAG_SERIAL);
        DisableInterrupts(INTR_FLAG_HBLANK);
    }
    else
    {
        u16 savedIme = REG_IME;
        REG_IME = 0;
        REG_IE &= ~INTR_FLAG_HBLANK;
        REG_IE |= INTR_FLAG_VBLANK;
        REG_IME = savedIme;
    }

    SetVBlankCallback(NULL);
    SetHBlankCallback(NULL);
}

static void SetFieldVBlankCallback(void)
{
    SetVBlankCallback(VBlankCB_Field);
}

static void VBlankCB_Field(void)
{
    LoadOam();
    ProcessSpriteCopyRequests();
    ScanlineEffect_InitHBlankDmaTransfer();
    FieldUpdateBgTilemapScroll();
    TransferPlttBuffer();
    TransferTilesetAnimsBuffer();
}

static void InitCurrentFlashLevelScanlineEffect(void)
{
    u8 flashLevel;

    if (InBattlePyramid_())
    {
        WriteBattlePyramidViewScanlineEffectBuffer();
        ScanlineEffect_SetParams(sFlashEffectParams);
    }
    else if ((flashLevel = GetFlashLevel()))
    {
        WriteFlashScanlineEffectBuffer(flashLevel);
        ScanlineEffect_SetParams(sFlashEffectParams);
    }
}

static bool32 LoadMapInStepsLink(u8 *state)
{
    switch (*state)
    {
    case 0:
        InitOverworldBgs();
        ScriptContext_Init();
        UnlockPlayerFieldControls();
        ResetMirageTowerAndSaveBlockPtrs();
        ResetScreenForMapLoad();
        (*state)++;
        break;
    case 1:
        LoadMapFromWarp(TRUE);
        (*state)++;
        break;
    case 2:
        ResumeMap(TRUE);
        (*state)++;
        break;
    case 3:
        OffsetCameraFocusByLinkPlayerId();
        InitObjectEventsLink();
        SpawnLinkPlayers();
        SetCameraToTrackGuestPlayer();
        (*state)++;
        break;
    case 4:
        InitCurrentFlashLevelScanlineEffect();
        InitOverworldGraphicsRegisters();
        InitTextBoxGfxAndPrinters();
        (*state)++;
        break;
    case 5:
        ResetFieldCamera();
        (*state)++;
        break;
    case 6:
        CopyPrimaryTilesetToVram(gMapHeader.mapLayout);
        (*state)++;
        break;
    case 7:
        CopySecondaryTilesetToVram(gMapHeader.mapLayout);
        (*state)++;
        break;
    case 8:
        if (FreeTempTileDataBuffersIfPossible() != TRUE)
        {
            LoadMapTilesetPalettes(gMapHeader.mapLayout);
            (*state)++;
        }
        break;
    case 9:
        DrawWholeMapView();
        (*state)++;
        break;
    case 10:
        InitTilesetAnimations();
        (*state)++;
        break;
    case 11:
        if (gWirelessCommType != 0)
        {
            LoadWirelessStatusIndicatorSpriteGfx();
            CreateWirelessStatusIndicatorSprite(0, 0);
        }
        (*state)++;
        break;
    case 12:
        if (RunFieldCallback())
            (*state)++;
        break;
    case 13:
        return TRUE;
    }

    return FALSE;
}

static bool32 LoadMapInStepsLocal(u8 *state, bool32 a2)
{
    switch (*state)
    {
    case 0:
        FieldClearVBlankHBlankCallbacks();
        LoadMapFromWarp(a2);
        (*state)++;
        break;
    case 1:
        ResetMirageTowerAndSaveBlockPtrs();
        ResetScreenForMapLoad();
        (*state)++;
        break;
    case 2:
        ResumeMap(a2);
        (*state)++;
        break;
    case 3:
        InitObjectEventsLocal();
        SetCameraToTrackPlayer();
        (*state)++;
        break;
    case 4:
        InitCurrentFlashLevelScanlineEffect();
        InitOverworldGraphicsRegisters();
        InitTextBoxGfxAndPrinters();
        (*state)++;
        break;
    case 5:
        ResetFieldCamera();
        (*state)++;
        break;
    case 6:
        CopyPrimaryTilesetToVram(gMapHeader.mapLayout);
        (*state)++;
        break;
    case 7:
        CopySecondaryTilesetToVram(gMapHeader.mapLayout);
        (*state)++;
        break;
    case 8:
        if (FreeTempTileDataBuffersIfPossible() != TRUE)
        {
            LoadMapTilesetPalettes(gMapHeader.mapLayout);
            (*state)++;
        }
        break;
    case 9:
        DrawWholeMapView();
        (*state)++;
        break;
    case 10:
        InitTilesetAnimations();
        (*state)++;
        break;
    case 11:
        if (gMapHeader.showMapName == TRUE)
            ShowMapNamePopup();
        (*state)++;
        break;
    case 12:
        if (RunFieldCallback())
            (*state)++;
        break;
    case 13:
        return TRUE;
    }

    return FALSE;
}

static bool32 ReturnToFieldLocal(u8 *state)
{
    switch (*state)
    {
    case 0:
        ResetMirageTowerAndSaveBlockPtrs();
        ResetScreenForMapLoad();
        ResumeMap(FALSE);
        InitObjectEventsReturnToField();
        SetCameraToTrackPlayer();
        (*state)++;
        break;
    case 1:
        InitViewGraphics();
        TryLoadTrainerHillEReaderPalette();
        FollowMe_BindToSurbBlobOnReloadScreen();
        (*state)++;
        break;
    case 2:
        if (RunFieldCallback())
            (*state)++;
        break;
    case 3:
        return TRUE;
    }

    return FALSE;
}

static bool32 ReturnToFieldLink(u8 *state)
{
    switch (*state)
    {
    case 0:
        FieldClearVBlankHBlankCallbacks();
        ResetMirageTowerAndSaveBlockPtrs();
        ResetScreenForMapLoad();
        (*state)++;
        break;
    case 1:
        ResumeMap(TRUE);
        (*state)++;
        break;
    case 2:
        CreateLinkPlayerSprites();
        InitObjectEventsReturnToField();
        SetCameraToTrackGuestPlayer_2();
        (*state)++;
        break;
    case 3:
        InitCurrentFlashLevelScanlineEffect();
        InitOverworldGraphicsRegisters();
        InitTextBoxGfxAndPrinters();
        (*state)++;
        break;
    case 4:
        ResetFieldCamera();
        (*state)++;
        break;
    case 5:
        CopyPrimaryTilesetToVram(gMapHeader.mapLayout);
        (*state)++;
        break;
    case 6:
        CopySecondaryTilesetToVram(gMapHeader.mapLayout);
        (*state)++;
        break;
    case 7:
        if (FreeTempTileDataBuffersIfPossible() != TRUE)
        {
            LoadMapTilesetPalettes(gMapHeader.mapLayout);
            (*state)++;
        }
        break;
    case 8:
        DrawWholeMapView();
        (*state)++;
        break;
    case 9:
        InitTilesetAnimations();
        (*state)++;
        break;
    case 11:
        if (gWirelessCommType != 0)
        {
            LoadWirelessStatusIndicatorSpriteGfx();
            CreateWirelessStatusIndicatorSprite(0, 0);
        }
        (*state)++;
        break;
    case 12:
        if (RunFieldCallback())
            (*state)++;
        break;
    case 10:
        (*state)++;
        break;
    case 13:
        SetFieldVBlankCallback();
        (*state)++;
        return TRUE;
    }

    return FALSE;
}

static void DoMapLoadLoop(u8 *state)
{
    while (!LoadMapInStepsLocal(state, FALSE));
}

static void ResetMirageTowerAndSaveBlockPtrs(void)
{
    ClearMirageTowerPulseBlend();
    ResetHeapAndRefreshSavePointers();  /* FOUR_SAVE_BLOCKS */
}

static void ResetScreenForMapLoad(void)
{
    SetGpuReg(REG_OFFSET_DISPCNT, 0);
    ScanlineEffect_Stop();

    DmaClear16(3, PLTT + 2, PLTT_SIZE - 2);
    DmaFillLarge16(3, 0, (void *)VRAM, VRAM_SIZE, 0x1000);
    ResetOamRange(0, 128);
    LoadOam();
}

static void InitViewGraphics(void)
{
    InitCurrentFlashLevelScanlineEffect();
    InitOverworldGraphicsRegisters();
    InitTextBoxGfxAndPrinters();
    InitMapView();
}

static void InitOverworldGraphicsRegisters(void)
{
    ClearScheduledBgCopiesToVram();
    ResetTempTileDataBuffers();
    SetGpuReg(REG_OFFSET_MOSAIC, 0);
    SetGpuReg(REG_OFFSET_WININ, WININ_WIN0_BG_ALL | WININ_WIN0_OBJ | WININ_WIN1_BG_ALL | WININ_WIN1_OBJ);
    SetGpuReg(REG_OFFSET_WINOUT, WINOUT_WIN01_BG0 | WINOUT_WINOBJ_BG0);
    SetGpuReg(REG_OFFSET_WIN0H, 0xFF);
    SetGpuReg(REG_OFFSET_WIN0V, 0xFF);
    SetGpuReg(REG_OFFSET_WIN1H, 0xFFFF);
    SetGpuReg(REG_OFFSET_WIN1V, 0xFFFF);
    SetGpuReg(REG_OFFSET_BLDCNT, gOverworldBackgroundLayerFlags[1] | gOverworldBackgroundLayerFlags[2] | gOverworldBackgroundLayerFlags[3]
                               | BLDCNT_TGT2_OBJ | BLDCNT_EFFECT_BLEND);
    SetGpuReg(REG_OFFSET_BLDALPHA, BLDALPHA_BLEND(13, 7));
    InitOverworldBgs();
    ScheduleBgCopyTilemapToVram(1);
    ScheduleBgCopyTilemapToVram(2);
    ScheduleBgCopyTilemapToVram(3);
    ChangeBgX(0, 0, BG_COORD_SET);
    ChangeBgY(0, 0, BG_COORD_SET);
    ChangeBgX(1, 0, BG_COORD_SET);
    ChangeBgY(1, 0, BG_COORD_SET);
    ChangeBgX(2, 0, BG_COORD_SET);
    ChangeBgY(2, 0, BG_COORD_SET);
    ChangeBgX(3, 0, BG_COORD_SET);
    ChangeBgY(3, 0, BG_COORD_SET);
    SetGpuReg(REG_OFFSET_DISPCNT, DISPCNT_OBJ_ON | DISPCNT_WIN0_ON | DISPCNT_WIN1_ON
                                | DISPCNT_OBJ_1D_MAP | DISPCNT_HBLANK_INTERVAL);
    ShowBg(0);
    ShowBg(1);
    ShowBg(2);
    ShowBg(3);
    InitFieldMessageBox();
}

static void ResumeMap(bool32 a1)
{
    ResetTasks();
    ResetSpriteData();
    ResetPaletteFade();
    ScanlineEffect_Clear();
    ResetAllPicSprites();
    ResetCameraUpdateInfo();
    InstallCameraPanAheadCallback();
    if (!a1)
        InitObjectEventPalettes(0);
    else
        InitObjectEventPalettes(1);

    FieldEffectActiveListClear();
    StartWeather();
    ResumePausedWeather();
    if (!a1)
        SetUpFieldTasks();
    RunOnResumeMapScript();
    TryStartMirageTowerPulseBlendEffect();

    Rogue_OnResumeMap();
}

static void InitObjectEventsLink(void)
{
    gTotalCameraPixelOffsetX = 0;
    gTotalCameraPixelOffsetY = 0;
    ResetObjectEvents();
    TrySpawnObjectEvents(0, 0);
    TryRunOnWarpIntoMapScript();
}

static void InitObjectEventsLocal(void)
{
    u16 x, y;
    struct InitialPlayerAvatarState *player;

    FollowMon_ClearCachedPartnerSpecies();
    gTotalCameraPixelOffsetX = 0;
    gTotalCameraPixelOffsetY = 0;
    ResetObjectEvents();
    GetCameraFocusCoords(&x, &y);
    player = GetInitialPlayerAvatarState();
    InitPlayerAvatar(x, y, player->direction, gSaveBlockPlayerPtr->playerGender);  /* FOUR_SAVE_BLOCKS */
    SetPlayerAvatarTransitionFlags(player->transitionFlags);
    ResetInitialPlayerAvatarState();
    TrySpawnObjectEvents(0, 0);
    TryRunOnWarpIntoMapScript();
    FollowMe_HandleSprite();

    Rogue_OnObjectEventsInit();
}

static void InitObjectEventsReturnToField(void)
{
    FollowMon_ClearCachedPartnerSpecies();
    SpawnObjectEventsOnReturnToField(0, 0);
    RotatingGate_InitPuzzleAndGraphics();
    Rogue_OnObjectEventsInit();
    RunOnReturnToFieldMapScript();
}

static void SetCameraToTrackPlayer(void)
{
    gObjectEvents[gPlayerAvatar.objectEventId].trackedByCamera = TRUE;
    InitCameraUpdateCallback(gPlayerAvatar.spriteId);
}

static void SetCameraToTrackGuestPlayer(void)
{
    InitCameraUpdateCallback(GetSpriteForLinkedPlayer(gLocalLinkPlayerId));
}

// Duplicate function.
static void SetCameraToTrackGuestPlayer_2(void)
{
    InitCameraUpdateCallback(GetSpriteForLinkedPlayer(gLocalLinkPlayerId));
}

static void OffsetCameraFocusByLinkPlayerId(void)
{
    u16 x, y;
    GetCameraFocusCoords(&x, &y);

    // This is a hack of some kind; it's undone in SpawnLinkPlayers, which is called
    // soon after this function.
    SetCameraFocusCoords(x + gLocalLinkPlayerId, y);
}

static void SpawnLinkPlayers(void)
{
    u16 i;
    u16 x, y;

    GetCameraFocusCoords(&x, &y);
    x -= gLocalLinkPlayerId;

    for (i = 0; i < gFieldLinkPlayerCount; i++)
    {
        SpawnLinkPlayerObjectEvent(i, i + x, y, gLinkPlayers[i].gender);
        CreateLinkPlayerSprite(i, gLinkPlayers[i].version);
    }

    ClearAllPlayerKeys();
}

static void CreateLinkPlayerSprites(void)
{
    u16 i;
    for (i = 0; i < gFieldLinkPlayerCount; i++)
        CreateLinkPlayerSprite(i, gLinkPlayers[i].version);
}


static void CB1_OverworldLink(void)
{
    if (gWirelessCommType == 0 || !IsRfuRecvQueueEmpty() || !IsSendingKeysToLink())
    {
        u8 selfId = gLocalLinkPlayerId;
        UpdateAllLinkPlayers(gLinkPartnersHeldKeys, selfId);

        // Note: Because guestId is between 0 and 4, while the smallest key code is
        // LINK_KEY_CODE_EMPTY, this is functionally equivalent to `sPlayerKeyInterceptCallback(0)`.
        // It is expecting the callback to be KeyInterCB_SelfIdle, and that will
        // completely ignore any input parameters.
        //
        // UpdateHeldKeyCode performs a sanity check on its input; if
        // sPlayerKeyInterceptCallback echoes back the argument, which is selfId, then
        // it'll use LINK_KEY_CODE_EMPTY instead.
        //
        // Note 2: There are some key intercept callbacks that treat the key as a player
        // ID. It's so hacky.
        UpdateHeldKeyCode(sPlayerKeyInterceptCallback(selfId));
        ClearAllPlayerKeys();
    }
}

void ResetAllMultiplayerState(void)
{
    ResetAllPlayerLinkStates();
    SetKeyInterceptCallback(KeyInterCB_SelfIdle);
}

static void ClearAllPlayerKeys(void)
{
    ResetPlayerHeldKeys(gLinkPartnersHeldKeys);
}

static void SetKeyInterceptCallback(u16 (*func)(u32))
{
    sRfuKeepAliveTimer = 0;
    sPlayerKeyInterceptCallback = func;
}

// Once every ~60 frames, if the link state hasn't changed (timer reset by calls
// to SetKeyInterceptCallback), it does a bunch of sanity checks on the connection.
// I'm not sure if sRfuKeepAliveTimer is reset in the process, though; rfu stuff is
// still undocumented.
static void CheckRfuKeepAliveTimer(void)
{
    if (gWirelessCommType != 0 && ++sRfuKeepAliveTimer > 60)
        LinkRfu_FatalError();
}

static void ResetAllPlayerLinkStates(void)
{
    s32 i;
    for (i = 0; i < MAX_LINK_PLAYERS; i++)
        sPlayerLinkStates[i] = PLAYER_LINK_STATE_IDLE;
}

// Returns true if all connected players are in state.
static bool32 AreAllPlayersInLinkState(u16 state)
{
    s32 i;
    s32 count = gFieldLinkPlayerCount;

    for (i = 0; i < count; i++)
        if (sPlayerLinkStates[i] != state)
            return FALSE;
    return TRUE;
}

static bool32 IsAnyPlayerInLinkState(u16 state)
{
    s32 i;
    s32 count = gFieldLinkPlayerCount;

    for (i = 0; i < count; i++)
        if (sPlayerLinkStates[i] == state)
            return TRUE;
    return FALSE;
}

static void HandleLinkPlayerKeyInput(u32 playerId, u16 key, struct CableClubPlayer *trainer, u16 *forceFacing)
{
    const u8 *script;

    if (sPlayerLinkStates[playerId] == PLAYER_LINK_STATE_IDLE)
    {
        script = TryGetTileEventScript(trainer);
        if (script)
        {
            *forceFacing = FACING_NONE;
            sPlayerLinkStates[playerId] = PLAYER_LINK_STATE_BUSY;
            if (trainer->isLocalPlayer)
            {
                SetKeyInterceptCallback(KeyInterCB_DeferToEventScript);
                RunInteractLocalPlayerScript(script);
            }
            return;
        }
        if (IsAnyPlayerInLinkState(PLAYER_LINK_STATE_EXITING_ROOM) == TRUE)
        {
            sPlayerLinkStates[playerId] = PLAYER_LINK_STATE_BUSY;
            if (trainer->isLocalPlayer)
            {
                SetKeyInterceptCallback(KeyInterCB_DeferToEventScript);
                RunTerminateLinkScript();
            }
            return;
        }

        switch (key)
        {
        case LINK_KEY_CODE_START_BUTTON:
            if (CanCableClubPlayerPressStart(trainer))
            {
                sPlayerLinkStates[playerId] = PLAYER_LINK_STATE_BUSY;
                if (trainer->isLocalPlayer)
                {
                    SetKeyInterceptCallback(KeyInterCB_DeferToEventScript);
                    InitLinkRoomStartMenuScript();
                }
            }
            break;
        case LINK_KEY_CODE_DPAD_DOWN:
            if (PlayerIsAtSouthExit(trainer) == TRUE)
            {
                sPlayerLinkStates[playerId] = PLAYER_LINK_STATE_BUSY;
                if (trainer->isLocalPlayer)
                {
                    SetKeyInterceptCallback(KeyInterCB_DeferToEventScript);
                    RunConfirmLeaveCableClubScript();
                }
            }
            break;
        case LINK_KEY_CODE_A_BUTTON:
            script = TryInteractWithPlayer(trainer);
            if (script)
            {
                sPlayerLinkStates[playerId] = PLAYER_LINK_STATE_BUSY;
                if (trainer->isLocalPlayer)
                {
                    SetKeyInterceptCallback(KeyInterCB_DeferToEventScript);
                    InitMenuBasedScript(script);
                }
            }
            break;
        case LINK_KEY_CODE_HANDLE_RECV_QUEUE:
            if (IsCableClubPlayerUnfrozen(trainer))
            {
                sPlayerLinkStates[playerId] = PLAYER_LINK_STATE_BUSY;
                if (trainer->isLocalPlayer)
                {
                    SetKeyInterceptCallback(KeyInterCB_DeferToRecvQueue);
                    InitLinkPlayerQueueScript();
                }
            }
            break;
        case LINK_KEY_CODE_HANDLE_SEND_QUEUE:
            if (IsCableClubPlayerUnfrozen(trainer))
            {
                sPlayerLinkStates[playerId] = PLAYER_LINK_STATE_BUSY;
                if (trainer->isLocalPlayer)
                {
                    SetKeyInterceptCallback(KeyInterCB_DeferToSendQueue);
                    InitLinkPlayerQueueScript();
                }
            }
            break;
        }
    }

    switch (key)
    {
    case LINK_KEY_CODE_EXIT_ROOM:
        sPlayerLinkStates[playerId] = PLAYER_LINK_STATE_EXITING_ROOM;
        break;
    case LINK_KEY_CODE_READY:
        sPlayerLinkStates[playerId] = PLAYER_LINK_STATE_READY;
        break;
    case LINK_KEY_CODE_IDLE:
        sPlayerLinkStates[playerId] = PLAYER_LINK_STATE_IDLE;
        if (trainer->isLocalPlayer)
            SetKeyInterceptCallback(KeyInterCB_SelfIdle);
        break;
    case LINK_KEY_CODE_EXIT_SEAT:
        if (sPlayerLinkStates[playerId] == PLAYER_LINK_STATE_READY)
            sPlayerLinkStates[playerId] = PLAYER_LINK_STATE_BUSY;
        break;
    }
}

static void UpdateAllLinkPlayers(u16 *keys, s32 selfId)
{
    struct CableClubPlayer trainer;
    s32 i;

    for (i = 0; i < MAX_LINK_PLAYERS; i++)
    {
        u8 key = keys[i];
        u16 setFacing = FACING_NONE;
        LoadCableClubPlayer(i, selfId, &trainer);
        HandleLinkPlayerKeyInput(i, key, &trainer, &setFacing);
        if (sPlayerLinkStates[i] == PLAYER_LINK_STATE_IDLE)
            setFacing = GetDirectionForDpadKey(key);
        SetPlayerFacingDirection(i, setFacing);
    }
}

static void UpdateHeldKeyCode(u16 key)
{
    if (key >= LINK_KEY_CODE_EMPTY && key < LINK_KEY_CODE_UNK_8)
        gHeldKeyCodeToSend = key;
    else
        gHeldKeyCodeToSend = LINK_KEY_CODE_EMPTY;

    if (gWirelessCommType != 0
        && GetLinkSendQueueLength() > 1
        && IsOverworldLinkActive() == TRUE
        && IsSendingKeysToLink() == TRUE)
    {
        switch (key)
        {
        case LINK_KEY_CODE_EMPTY:
        case LINK_KEY_CODE_DPAD_DOWN:
        case LINK_KEY_CODE_DPAD_UP:
        case LINK_KEY_CODE_DPAD_LEFT:
        case LINK_KEY_CODE_DPAD_RIGHT:
        case LINK_KEY_CODE_START_BUTTON:
        case LINK_KEY_CODE_A_BUTTON:
            gHeldKeyCodeToSend = LINK_KEY_CODE_NULL;
            break;
        }
    }
}

static u16 KeyInterCB_ReadButtons(u32 key)
{
    if (JOY_HELD(DPAD_UP))
        return LINK_KEY_CODE_DPAD_UP;
    if (JOY_HELD(DPAD_DOWN))
        return LINK_KEY_CODE_DPAD_DOWN;
    if (JOY_HELD(DPAD_LEFT))
        return LINK_KEY_CODE_DPAD_LEFT;
    if (JOY_HELD(DPAD_RIGHT))
        return LINK_KEY_CODE_DPAD_RIGHT;
    if (JOY_NEW(START_BUTTON))
        return LINK_KEY_CODE_START_BUTTON;
    if (JOY_NEW(A_BUTTON))
        return LINK_KEY_CODE_A_BUTTON;
    return LINK_KEY_CODE_EMPTY;
}

static u16 GetDirectionForDpadKey(u16 key)
{
    switch (key)
    {
    case LINK_KEY_CODE_DPAD_RIGHT:
        return FACING_RIGHT;
    case LINK_KEY_CODE_DPAD_LEFT:
        return FACING_LEFT;
    case LINK_KEY_CODE_DPAD_UP:
        return FACING_UP;
    case LINK_KEY_CODE_DPAD_DOWN:
        return FACING_DOWN;
    default:
        return FACING_NONE;
    }
}

// Overwrites the keys with 0x11
static void ResetPlayerHeldKeys(u16 *keys)
{
    s32 i;
    for (i = 0; i < 4; i++)
        keys[i] = LINK_KEY_CODE_EMPTY;
}


static u16 KeyInterCB_SelfIdle(u32 key)
{
    if (ArePlayerFieldControlsLocked() == TRUE)
        return LINK_KEY_CODE_EMPTY;
    if (GetLinkRecvQueueLength() > 4)
        return LINK_KEY_CODE_HANDLE_RECV_QUEUE;
    if (GetLinkSendQueueLength() <= 4)
        return KeyInterCB_ReadButtons(key);
    return LINK_KEY_CODE_HANDLE_SEND_QUEUE;
}

static u16 KeyInterCB_Idle(u32 key)
{
    CheckRfuKeepAliveTimer();
    return LINK_KEY_CODE_EMPTY;
}

// Ignore the player's inputs as long as there is an event script being executed.
static u16 KeyInterCB_DeferToEventScript(u32 key)
{
    u16 retVal;
    if (ArePlayerFieldControlsLocked() == TRUE)
    {
        retVal = LINK_KEY_CODE_EMPTY;
    }
    else
    {
        retVal = LINK_KEY_CODE_IDLE;
        SetKeyInterceptCallback(KeyInterCB_Idle);
    }
    return retVal;
}

// Ignore the player's inputs as long as there are events being recived.
static u16 KeyInterCB_DeferToRecvQueue(u32 key)
{
    u16 retVal;
    if (GetLinkRecvQueueLength() >= OVERWORLD_RECV_QUEUE_MAX)
    {
        retVal = LINK_KEY_CODE_EMPTY;
    }
    else
    {
        retVal = LINK_KEY_CODE_IDLE;
        UnlockPlayerFieldControls();
        SetKeyInterceptCallback(KeyInterCB_Idle);
    }
    return retVal;
}

// Ignore the player's inputs as long as there are events being sent.
static u16 KeyInterCB_DeferToSendQueue(u32 key)
{
    u16 retVal;
    if (GetLinkSendQueueLength() > 2)
    {
        retVal = LINK_KEY_CODE_EMPTY;
    }
    else
    {
        retVal = LINK_KEY_CODE_IDLE;
        UnlockPlayerFieldControls();
        SetKeyInterceptCallback(KeyInterCB_Idle);
    }
    return retVal;
}

static u16 KeyInterCB_ExitingSeat(u32 key)
{
    CheckRfuKeepAliveTimer();
    return LINK_KEY_CODE_EMPTY;
}

static u16 KeyInterCB_Ready(u32 keyOrPlayerId)
{
    if (sPlayerLinkStates[keyOrPlayerId] == PLAYER_LINK_STATE_READY)
    {
        if (JOY_NEW(B_BUTTON))
        {
            SetKeyInterceptCallback(KeyInterCB_ExitingSeat);
            return LINK_KEY_CODE_EXIT_SEAT;
        }
        else
        {
            return LINK_KEY_CODE_EMPTY;
        }
    }
    else
    {
        CheckRfuKeepAliveTimer();
        return LINK_KEY_CODE_EMPTY;
    }
}

static u16 KeyInterCB_SetReady(u32 key)
{
    SetKeyInterceptCallback(KeyInterCB_Ready);
    return LINK_KEY_CODE_READY;
}

static u16 KeyInterCB_SendNothing(u32 key)
{
    return LINK_KEY_CODE_EMPTY;
}

static u16 KeyInterCB_WaitForPlayersToExit(u32 keyOrPlayerId)
{
    // keyOrPlayerId could be any keycode. This callback does no sanity checking
    // on the size of the key. It's assuming that it is being called from
    // CB1_OverworldLink.
    if (sPlayerLinkStates[keyOrPlayerId] != PLAYER_LINK_STATE_EXITING_ROOM)
        CheckRfuKeepAliveTimer();
    if (AreAllPlayersInLinkState(PLAYER_LINK_STATE_EXITING_ROOM) == TRUE)
    {
        ScriptContext_SetupScript(EventScript_DoLinkRoomExit);
        SetKeyInterceptCallback(KeyInterCB_SendNothing);
    }
    return LINK_KEY_CODE_EMPTY;
}

static u16 KeyInterCB_SendExitRoomKey(u32 key)
{
    SetKeyInterceptCallback(KeyInterCB_WaitForPlayersToExit);
    return LINK_KEY_CODE_EXIT_ROOM;
}

// Identical to KeyInterCB_SendNothing
static u16 KeyInterCB_InLinkActivity(u32 key)
{
    return LINK_KEY_CODE_EMPTY;
}

u32 GetCableClubPartnersReady(void)
{
    if (IsAnyPlayerInLinkState(PLAYER_LINK_STATE_EXITING_ROOM) == TRUE)
        return CABLE_SEAT_FAILED;
    if (sPlayerKeyInterceptCallback == KeyInterCB_Ready && sPlayerLinkStates[gLocalLinkPlayerId] != PLAYER_LINK_STATE_READY)
        return CABLE_SEAT_WAITING;
    if (sPlayerKeyInterceptCallback == KeyInterCB_ExitingSeat && sPlayerLinkStates[gLocalLinkPlayerId] == PLAYER_LINK_STATE_BUSY)
        return CABLE_SEAT_FAILED;
    if (AreAllPlayersInLinkState(PLAYER_LINK_STATE_READY))
        return CABLE_SEAT_SUCCESS;
    return CABLE_SEAT_WAITING;
}

static bool32 UNUSED IsAnyPlayerExitingCableClub(void)
{
    return IsAnyPlayerInLinkState(PLAYER_LINK_STATE_EXITING_ROOM);
}

u16 SetInCableClubSeat(void)
{
    SetKeyInterceptCallback(KeyInterCB_SetReady);
    return 0;
}

u16 SetLinkWaitingForScript(void)
{
    SetKeyInterceptCallback(KeyInterCB_DeferToEventScript);
    return 0;
}

// The exit room key will be sent at the next opportunity.
// The return value is meaningless.
u16 QueueExitLinkRoomKey(void)
{
    SetKeyInterceptCallback(KeyInterCB_SendExitRoomKey);
    return 0;
}

u16 SetStartedCableClubActivity(void)
{
    SetKeyInterceptCallback(KeyInterCB_InLinkActivity);
    return 0;
}

static void LoadCableClubPlayer(s32 linkPlayerId, s32 myPlayerId, struct CableClubPlayer *trainer)
{
    s16 x, y;

    trainer->playerId = linkPlayerId;
    trainer->isLocalPlayer = (linkPlayerId == myPlayerId) ? 1 : 0;
    trainer->movementMode = gLinkPlayerObjectEvents[linkPlayerId].movementMode;
    trainer->facing = GetLinkPlayerFacingDirection(linkPlayerId);
    GetLinkPlayerCoords(linkPlayerId, &x, &y);
    trainer->pos.x = x;
    trainer->pos.y = y;
    trainer->pos.elevation = GetLinkPlayerElevation(linkPlayerId);
    trainer->metatileBehavior = MapGridGetMetatileBehaviorAt(x, y);
}

static bool32 IsCableClubPlayerUnfrozen(struct CableClubPlayer *player)
{
    u8 mode = player->movementMode;
    if (mode == MOVEMENT_MODE_SCRIPTED || mode == MOVEMENT_MODE_FREE)
        return TRUE;
    else
        return FALSE;
}

// Identical to IsCableClubPlayerUnfrozen
static bool32 CanCableClubPlayerPressStart(struct CableClubPlayer *player)
{
    u8 mode = player->movementMode;
    if (mode == MOVEMENT_MODE_SCRIPTED || mode == MOVEMENT_MODE_FREE)
        return TRUE;
    else
        return FALSE;
}

static const u8 *TryGetTileEventScript(struct CableClubPlayer *player)
{
    if (player->movementMode != MOVEMENT_MODE_SCRIPTED)
        return FACING_NONE;
    return GetCoordEventScriptAtMapPosition(&player->pos);
}

static bool32 PlayerIsAtSouthExit(struct CableClubPlayer *player)
{
    if (player->movementMode != MOVEMENT_MODE_SCRIPTED && player->movementMode != MOVEMENT_MODE_FREE)
        return FALSE;
    else if (!MetatileBehavior_IsSouthArrowWarp(player->metatileBehavior))
        return FALSE;
    else if (player->facing != DIR_SOUTH)
        return FALSE;
    else
        return TRUE;
}

static const u8 *TryInteractWithPlayer(struct CableClubPlayer *player)
{
    struct MapPosition otherPlayerPos;
    u8 linkPlayerId;

    if (player->movementMode != MOVEMENT_MODE_FREE && player->movementMode != MOVEMENT_MODE_SCRIPTED)
        return FACING_NONE;

    otherPlayerPos = player->pos;
    otherPlayerPos.x += gDirectionToVectors[player->facing].x;
    otherPlayerPos.y += gDirectionToVectors[player->facing].y;
    otherPlayerPos.elevation = 0;
    linkPlayerId = GetLinkPlayerIdAt(otherPlayerPos.x, otherPlayerPos.y);

    if (linkPlayerId != MAX_LINK_PLAYERS)
    {
        if (!player->isLocalPlayer)
            return CableClub_EventScript_TooBusyToNotice;
        else if (sPlayerLinkStates[linkPlayerId] != PLAYER_LINK_STATE_IDLE)
            return CableClub_EventScript_TooBusyToNotice;
        else if (!GetLinkTrainerCardColor(linkPlayerId))
            return CableClub_EventScript_ReadTrainerCard;
        else
            return CableClub_EventScript_ReadTrainerCardColored;
    }

    return GetInteractedLinkPlayerScript(&otherPlayerPos, player->metatileBehavior, player->facing);
}

static void InitLinkPlayerQueueScript(void)
{
    LockPlayerFieldControls();
}

static void InitLinkRoomStartMenuScript(void)
{
    PlaySE(SE_WIN_OPEN);
    ShowStartMenu();
    LockPlayerFieldControls();
}

static void RunInteractLocalPlayerScript(const u8 *script)
{
    PlaySE(SE_SELECT);
    ScriptContext_SetupScript(script);
    LockPlayerFieldControls();
}

static void RunConfirmLeaveCableClubScript(void)
{
}

static void InitMenuBasedScript(const u8 *script)
{
    PlaySE(SE_SELECT);
    ScriptContext_SetupScript(script);
    LockPlayerFieldControls();
}

static void RunTerminateLinkScript(void)
{
    ScriptContext_SetupScript(EventScript_TerminateLink);
    LockPlayerFieldControls();
}

bool32 Overworld_IsRecvQueueAtMax(void)
{
    if (!IsOverworldLinkActive())
        return FALSE;
    if (GetLinkRecvQueueLength() >= OVERWORLD_RECV_QUEUE_MAX)
        sReceivingFromLink = TRUE;
    else
        sReceivingFromLink = FALSE;
    return sReceivingFromLink;
}

bool32 Overworld_RecvKeysFromLinkIsRunning(void)
{
    u8 temp;

    if (GetLinkRecvQueueLength() < OVERWORLD_RECV_QUEUE_MAX - 1)
        return FALSE;
    else if (IsOverworldLinkActive() != TRUE)
        return FALSE;
    else if (IsSendingKeysToLink() != TRUE)
        return FALSE;
    else if (sPlayerKeyInterceptCallback == KeyInterCB_DeferToRecvQueue)
        return TRUE;
    else if (sPlayerKeyInterceptCallback != KeyInterCB_DeferToEventScript)
        return FALSE;

    temp = sReceivingFromLink;
    sReceivingFromLink = FALSE;

    if (temp == TRUE)
        return TRUE;
    else if (gPaletteFade.active && gPaletteFade.softwareFadeFinishing)
        return TRUE;
    else
        return FALSE;
}

bool32 Overworld_SendKeysToLinkIsRunning(void)
{
    if (GetLinkSendQueueLength() < 2)
        return FALSE;
    else if (IsOverworldLinkActive() != TRUE)
        return FALSE;
    else if (IsSendingKeysToLink() != TRUE)
        return FALSE;
    else if (sPlayerKeyInterceptCallback == KeyInterCB_DeferToSendQueue)
        return TRUE;
    else
        return FALSE;
}

bool32 IsSendingKeysOverCable(void)
{
    if (gWirelessCommType != 0)
        return FALSE;
    else if (!IsSendingKeysToLink())
        return FALSE;
    else
        return TRUE;
}

static u32 GetLinkSendQueueLength(void)
{
    if (gWirelessCommType != 0)
        return gRfu.sendQueue.count;
    else
        return gLink.sendQueue.count;
}

static void ZeroLinkPlayerObjectEvent(struct LinkPlayerObjectEvent *linkPlayerObjEvent)
{
    memset(linkPlayerObjEvent, 0, sizeof(struct LinkPlayerObjectEvent));
}

void ClearLinkPlayerObjectEvents(void)
{
    memset(gLinkPlayerObjectEvents, 0, sizeof(gLinkPlayerObjectEvents));
}

static void ZeroObjectEvent(struct ObjectEvent *objEvent)
{
    memset(objEvent, 0, sizeof(struct ObjectEvent));
}

// Note: Emerald reuses the direction and range variables during Link mode
// as special gender and direction values. The types and placement
// conflict with the usual Event Object struct, thus the definitions.
#define linkGender(obj) obj->singleMovementActive
// not even one can reference *byte* aligned bitfield members...
#define linkDirection(obj) ((u8 *)obj)[offsetof(typeof(*obj), fieldEffectSpriteId) - 1] // -> rangeX

static void SpawnLinkPlayerObjectEvent(u8 linkPlayerId, s16 x, s16 y, u8 gender)
{
    u8 objEventId = GetFirstInactiveObjectEventId();
    struct LinkPlayerObjectEvent *linkPlayerObjEvent = &gLinkPlayerObjectEvents[linkPlayerId];
    struct ObjectEvent *objEvent = &gObjectEvents[objEventId];

    ZeroLinkPlayerObjectEvent(linkPlayerObjEvent);
    ZeroObjectEvent(objEvent);

    linkPlayerObjEvent->active = TRUE;
    linkPlayerObjEvent->linkPlayerId = linkPlayerId;
    linkPlayerObjEvent->objEventId = objEventId;
    linkPlayerObjEvent->movementMode = MOVEMENT_MODE_FREE;

    objEvent->active = TRUE;
    linkGender(objEvent) = gender;
    linkDirection(objEvent) = DIR_NORTH;
    objEvent->spriteId = MAX_SPRITES;

    InitLinkPlayerObjectEventPos(objEvent, x, y);
}

static void InitLinkPlayerObjectEventPos(struct ObjectEvent *objEvent, s16 x, s16 y)
{
    objEvent->currentCoords.x = x;
    objEvent->currentCoords.y = y;
    objEvent->previousCoords.x = x;
    objEvent->previousCoords.y = y;
    SetSpritePosToMapCoords(x, y, &objEvent->initialCoords.x, &objEvent->initialCoords.y);
    objEvent->initialCoords.x += 8;
    ObjectEventUpdateElevation(objEvent);
}

static void UNUSED SetLinkPlayerObjectRange(u8 linkPlayerId, u8 dir)
{
    if (gLinkPlayerObjectEvents[linkPlayerId].active)
    {
        u8 objEventId = gLinkPlayerObjectEvents[linkPlayerId].objEventId;
        struct ObjectEvent *objEvent = &gObjectEvents[objEventId];
        linkDirection(objEvent) = dir;
    }
}

static void UNUSED DestroyLinkPlayerObject(u8 linkPlayerId)
{
    struct LinkPlayerObjectEvent *linkPlayerObjEvent = &gLinkPlayerObjectEvents[linkPlayerId];
    u8 objEventId = linkPlayerObjEvent->objEventId;
    struct ObjectEvent *objEvent = &gObjectEvents[objEventId];
    if (objEvent->spriteId != MAX_SPRITES)
        DestroySprite(&gSprites[objEvent->spriteId]);
    linkPlayerObjEvent->active = 0;
    objEvent->active = 0;
}

// Returns the spriteId corresponding to this player.
static u8 GetSpriteForLinkedPlayer(u8 linkPlayerId)
{
    u8 objEventId = gLinkPlayerObjectEvents[linkPlayerId].objEventId;
    struct ObjectEvent *objEvent = &gObjectEvents[objEventId];
    return objEvent->spriteId;
}

static void GetLinkPlayerCoords(u8 linkPlayerId, s16 *x, s16 *y)
{
    u8 objEventId = gLinkPlayerObjectEvents[linkPlayerId].objEventId;
    struct ObjectEvent *objEvent = &gObjectEvents[objEventId];
    *x = objEvent->currentCoords.x;
    *y = objEvent->currentCoords.y;
}

static u8 GetLinkPlayerFacingDirection(u8 linkPlayerId)
{
    u8 objEventId = gLinkPlayerObjectEvents[linkPlayerId].objEventId;
    struct ObjectEvent *objEvent = &gObjectEvents[objEventId];
    return linkDirection(objEvent);
}

static u8 GetLinkPlayerElevation(u8 linkPlayerId)
{
    u8 objEventId = gLinkPlayerObjectEvents[linkPlayerId].objEventId;
    struct ObjectEvent *objEvent = &gObjectEvents[objEventId];
    return objEvent->currentElevation;
}

static s32 UNUSED GetLinkPlayerObjectStepTimer(u8 linkPlayerId)
{
    u8 objEventId = gLinkPlayerObjectEvents[linkPlayerId].objEventId;
    struct ObjectEvent *objEvent = &gObjectEvents[objEventId];
    return 16 - (s8)objEvent->directionSequenceIndex;
}

static u8 GetLinkPlayerIdAt(s16 x, s16 y)
{
    u8 i;
    for (i = 0; i < MAX_LINK_PLAYERS; i++)
    {
        if (gLinkPlayerObjectEvents[i].active
         && (gLinkPlayerObjectEvents[i].movementMode == 0 || gLinkPlayerObjectEvents[i].movementMode == 2))
        {
            struct ObjectEvent *objEvent = &gObjectEvents[gLinkPlayerObjectEvents[i].objEventId];
            if (objEvent->currentCoords.x == x && objEvent->currentCoords.y == y)
                return i;
        }
    }
    return 4;
}

static void SetPlayerFacingDirection(u8 linkPlayerId, u8 facing)
{
    struct LinkPlayerObjectEvent *linkPlayerObjEvent = &gLinkPlayerObjectEvents[linkPlayerId];
    u8 objEventId = linkPlayerObjEvent->objEventId;
    struct ObjectEvent *objEvent = &gObjectEvents[objEventId];

    if (linkPlayerObjEvent->active)
    {
        if (facing > FACING_FORCED_RIGHT)
        {
            objEvent->triggerGroundEffectsOnMove = 1;
        }
        else
        {
            // This is a hack to split this code onto two separate lines, without declaring a local variable.
            // C++ style inline variables would be nice here.
            #define TEMP sLinkPlayerMovementModes[linkPlayerObjEvent->movementMode](linkPlayerObjEvent, objEvent, facing)

            sMovementStatusHandler[TEMP](linkPlayerObjEvent, objEvent);

            // Clean up the hack.
            #undef TEMP
        }
    }
}


static u8 MovementEventModeCB_Normal(struct LinkPlayerObjectEvent *linkPlayerObjEvent, struct ObjectEvent *objEvent, u8 dir)
{
    return sLinkPlayerFacingHandlers[dir](linkPlayerObjEvent, objEvent, dir);
}

static u8 MovementEventModeCB_Ignored(struct LinkPlayerObjectEvent *linkPlayerObjEvent, struct ObjectEvent *objEvent, u8 dir)
{
    return FACING_UP;
}

// Identical to MovementEventModeCB_Normal
static u8 MovementEventModeCB_Scripted(struct LinkPlayerObjectEvent *linkPlayerObjEvent, struct ObjectEvent *objEvent, u8 dir)
{
    return sLinkPlayerFacingHandlers[dir](linkPlayerObjEvent, objEvent, dir);
}

static bool8 FacingHandler_DoNothing(struct LinkPlayerObjectEvent *linkPlayerObjEvent, struct ObjectEvent *objEvent, u8 dir)
{
    return FALSE;
}

static bool8 FacingHandler_DpadMovement(struct LinkPlayerObjectEvent *linkPlayerObjEvent, struct ObjectEvent *objEvent, u8 dir)
{
    s16 x, y;

    linkDirection(objEvent) = FlipVerticalAndClearForced(dir, linkDirection(objEvent));
    ObjectEventMoveDestCoords(objEvent, linkDirection(objEvent), &x, &y);

    if (LinkPlayerGetCollision(linkPlayerObjEvent->objEventId, linkDirection(objEvent), x, y))
    {
        return FALSE;
    }
    else
    {
        objEvent->directionSequenceIndex = 16;
        ShiftObjectEventCoords(objEvent, x, y);
        ObjectEventUpdateElevation(objEvent);
        return TRUE;
    }
}

static bool8 FacingHandler_ForcedFacingChange(struct LinkPlayerObjectEvent *linkPlayerObjEvent, struct ObjectEvent *objEvent, u8 dir)
{
    linkDirection(objEvent) = FlipVerticalAndClearForced(dir, linkDirection(objEvent));
    return FALSE;
}

// This is called every time a free movement happens. Most of the time it's a No-Op.
static void MovementStatusHandler_EnterFreeMode(struct LinkPlayerObjectEvent *linkPlayerObjEvent, struct ObjectEvent *objEvent)
{
    linkPlayerObjEvent->movementMode = MOVEMENT_MODE_FREE;
}

static void MovementStatusHandler_TryAdvanceScript(struct LinkPlayerObjectEvent *linkPlayerObjEvent, struct ObjectEvent *objEvent)
{
    objEvent->directionSequenceIndex--;
    linkPlayerObjEvent->movementMode = MOVEMENT_MODE_FROZEN;
    MoveCoords(linkDirection(objEvent), &objEvent->initialCoords.x, &objEvent->initialCoords.y);
    if (!objEvent->directionSequenceIndex)
    {
        ShiftStillObjectEventCoords(objEvent);
        linkPlayerObjEvent->movementMode = MOVEMENT_MODE_SCRIPTED;
    }
}

// Flip Up/Down facing codes. If newFacing doesn't specify a direction, default
// to oldFacing. Note that this clears also the "FORCED" part of the facing code,
// even for Left/Right codes.
static u8 FlipVerticalAndClearForced(u8 newFacing, u8 oldFacing)
{
    switch (newFacing)
    {
    case FACING_UP:
    case FACING_FORCED_UP:
        return DIR_NORTH;
    case FACING_DOWN:
    case FACING_FORCED_DOWN:
        return DIR_SOUTH;
    case FACING_LEFT:
    case FACING_FORCED_LEFT:
        return DIR_WEST;
    case FACING_RIGHT:
    case FACING_FORCED_RIGHT:
        return DIR_EAST;
    }
    return oldFacing;
}

static u8 LinkPlayerGetCollision(u8 selfObjEventId, u8 direction, s16 x, s16 y)
{
    u8 i;
    for (i = 0; i < OBJECT_EVENTS_COUNT; i++)
    {
        if (i != selfObjEventId)
        {
            if ((gObjectEvents[i].currentCoords.x == x && gObjectEvents[i].currentCoords.y == y)
             || (gObjectEvents[i].previousCoords.x == x && gObjectEvents[i].previousCoords.y == y))
            {
                return 1;
            }
        }
    }
    return MapGridIsImpassableAt(x, y);
}

static void CreateLinkPlayerSprite(u8 linkPlayerId, u8 gameVersion)
{
    struct LinkPlayerObjectEvent *linkPlayerObjEvent = &gLinkPlayerObjectEvents[linkPlayerId];
    u8 objEventId = linkPlayerObjEvent->objEventId;
    struct ObjectEvent *objEvent = &gObjectEvents[objEventId];
    struct Sprite *sprite;

    if (linkPlayerObjEvent->active)
    {
        switch (gameVersion)
        {
        case VERSION_FIRE_RED:
        case VERSION_LEAF_GREEN:
            objEvent->spriteId = CreateObjectGraphicsSprite(GetFRLGAvatarGraphicsIdByGender(linkGender(objEvent)), SpriteCB_LinkPlayer, 0, 0, 0);
            break;
        case VERSION_RUBY:
        case VERSION_SAPPHIRE:
            objEvent->spriteId = CreateObjectGraphicsSprite(GetRSAvatarGraphicsIdByGender(linkGender(objEvent)), SpriteCB_LinkPlayer, 0, 0, 0);
            break;
        case VERSION_EMERALD:
            objEvent->spriteId = CreateObjectGraphicsSprite(GetRivalAvatarGraphicsIdByStateIdAndGender(PLAYER_AVATAR_STATE_NORMAL, linkGender(objEvent)), SpriteCB_LinkPlayer, 0, 0, 0);
            break;
        }

        sprite = &gSprites[objEvent->spriteId];
        sprite->coordOffsetEnabled = TRUE;
        sprite->data[0] = linkPlayerId;
        objEvent->triggerGroundEffectsOnMove = 0;
    }
}

static void SpriteCB_LinkPlayer(struct Sprite *sprite)
{
    struct LinkPlayerObjectEvent *linkPlayerObjEvent = &gLinkPlayerObjectEvents[sprite->data[0]];
    struct ObjectEvent *objEvent = &gObjectEvents[linkPlayerObjEvent->objEventId];
    sprite->x = objEvent->initialCoords.x;
    sprite->y = objEvent->initialCoords.y;
    SetObjectSubpriorityByElevation(objEvent->previousElevation, sprite, 1);
    sprite->oam.priority = ElevationToPriority(objEvent->previousElevation);

    if (linkPlayerObjEvent->movementMode == MOVEMENT_MODE_FREE)
        StartSpriteAnim(sprite, GetFaceDirectionAnimNum(linkDirection(objEvent)));
    else
        StartSpriteAnimIfDifferent(sprite, GetMoveDirectionAnimNum(linkDirection(objEvent)));

    UpdateObjectEventSpriteInvisibility(sprite, FALSE);
    if (objEvent->triggerGroundEffectsOnMove)
    {
        sprite->invisible = ((sprite->data[7] & 4) >> 2);
        sprite->data[7]++;
    }
}
