#include "global.h"
#include "test/test.h"
#include "event_data.h"
#include "event_object_movement.h"
#include "field_player_avatar.h"
#include "fieldmap.h"
#include "item.h"
#include "item_menu.h"
#include "item_use.h"
#include "main.h"
#include "overworld.h"
#include "rogue_followmon.h"
#include "rogue_hub.h"
#include "rogue_player_customisation.h"
#include "rogue_ridemon.h"
#include "rogue_save.h"
#include "rogue_worldmap.h"
#include "script.h"
#include "sound.h"
#include "task.h"
#include "constants/maps.h"
#include "constants/rogue.h"
#include "constants/rogue_hub.h"

static void PlacePlayerOnFoot(void)  /* RIDE_WARP */
{
    ResetTasks();
    ResetSpriteData();
    FreeAllSpritePalettes();
    ResetObjectEvents();
    UnlockPlayerFieldControls();
    InitPlayerAvatar(8, 8, DIR_SOUTH, 0);
    EXPECT(!Rogue_IsRideActive());
}

static void SetupHub(u16 *blocks)
{
    SaveBlockRogue_ClearData();
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    FlagSet(FLAG_ROGUE_UNLOCKED_MAP_TELEPORT);
    FlagSet(FLAG_SYS_RIDING_FLY);
    VarSet(VAR_ROGUE_REMAINING_FLIGHT_CHARGES, 2);
    RogueHub_BuildArea(HUB_AREA_LABS, 0, 0);
    RogueHub_BuildArea(HUB_AREA_ADVENTURE_ENTRANCE, 1, 0);
    gSaveBlockWorldPtr->location.mapGroup = MAP_GROUP(ROGUE_AREA_LABS);
    gSaveBlockWorldPtr->location.mapNum = MAP_NUM(ROGUE_AREA_LABS);
    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(ROGUE_AREA_LABS), MAP_NUM(ROGUE_AREA_LABS));
    gBackupMapLayout = (struct BackupMapLayout){20, 20, blocks};
    blocks[8 * 20 + 8] = 0x3001;
    memset(&gSaveBlockPlayerPtr->follower, 0, sizeof(gSaveBlockPlayerPtr->follower));
    memset(&gPlayerAvatar, 0, sizeof(gPlayerAvatar));
    Rogue_RideMonInit();
    FollowMon_ClearCachedPartnerSpecies();
    RoguePlayer_SetNewGameOutfit();
    ZeroPlayerPartyMons();
    CreateMon(&gPlayerParty[0], SPECIES_CHARIZARD, 50, 31, TRUE, 123, OT_ID_PLAYER_ID, 0);
    CalculatePlayerPartyCount();
    VarSet(VAR_ROGUE_REGISTERED_RIDE_MON, SPECIES_RESHIRAM);
    memset(gSaveBlockWorldPtr->registeredItems, 0, sizeof(gSaveBlockWorldPtr->registeredItems));
    gSaveBlockWorldPtr->registeredItems[0] = ITEM_GOLD_RIDING_WHISTLE;
    PlacePlayerOnFoot();
}

static void CallGoldWhistle(void)  /* REGISTERED_WHISTLE */
{
    u32 tick;
    EXPECT(UseRegisteredKeyItemOnField());
    EXPECT_EQ(gSpecialVar_ItemId, ITEM_GOLD_RIDING_WHISTLE);
    EXPECT(FuncIsActiveTask(ItemUseOutOfBattle_RideMon));
    for (tick = 0; tick < 10; ++tick)
        RunTasks();
    EXPECT(Rogue_IsRideActive());
    Rogue_HandleRideMonMovementIfNeeded(gPlayerAvatar.objectEventId);
    EXPECT_EQ(Rogue_GetRideMonSpeciesGfx(0), SPECIES_RESHIRAM);
}

static void CheckGrounded(void)
{
    struct ObjectEvent *player = &gObjectEvents[gPlayerAvatar.objectEventId];
    EXPECT(!Rogue_IsRideMonFlying());
    EXPECT(!Rogue_GetPlayerRideMonStatePtr()->flyingState);
    EXPECT_EQ((u32)Rogue_GetPlayerRideMonStatePtr()->flyingHeight, 0);
    EXPECT(!player->hasShadow && !player->hideReflection);
    EXPECT_EQ(VarGet(VAR_ROGUE_REMAINING_FLIGHT_CHARGES), 2);
    EXPECT_EQ(VarGet(VAR_ROGUE_REGISTERED_RIDE_MON), SPECIES_RESHIRAM);
}

static void TakeOff(void)
{
    u32 i;
    CallGoldWhistle();
    MovePlayerOnRideMon(DIR_NONE, R_BUTTON, R_BUTTON);
    for (i = 0; i < 12; ++i)
        MovePlayerOnRideMon(DIR_NONE, 0, 0);
    EXPECT(Rogue_IsRideMonFlying());
    EXPECT(Rogue_GetPlayerRideMonStatePtr()->flyingHeight > 0);
    EXPECT(gObjectEvents[gPlayerAvatar.objectEventId].hideReflection);
    EXPECT(gObjectEvents[gPlayerAvatar.objectEventId].hasShadow);
}

static void ReturnFromMap(void)
{
}

static void MapFrame(u16 keys)
{
    gMain.newKeys = keys;
    gMain.callback2();
    gMain.newKeys = 0;
    MapMusicMain();
    VBlankIntrWait();
}

// Kleen | Drive the actual Town Map fade, cursor and exit tasks. Stop just
// before CB2_LoadMap rebuilds the field so a fresh whistle cannot hide a  [REGISTERED_WHISTLE]
// missed landing on the departure map.
static void VisitMap(u16 exitKey)
{
    MainCallback saved2 = gMain.callback2, savedReturn = gMain.savedCallback;
    IntrCallback savedBlank = gMain.vblankCallback;
    MainCallback savedField = gFieldCallback;
    MainCallback map;
    u32 i;

    Rogue_OpenWorldMap(ReturnFromMap);
    MapFrame(0);
    map = gMain.callback2;
    for (i = 0; i < 48; ++i)
        MapFrame(0);
    MapFrame(DPAD_RIGHT);
    MapFrame(0);
    MapFrame(exitKey);
    for (i = 0; i < 120 && gMain.callback2 == map; ++i)
        MapFrame(0);
    EXPECT(gMain.callback2 == (exitKey == A_BUTTON ? CB2_LoadMap : ReturnFromMap));
    SetVBlankCallback(savedBlank);
    gMain.callback2 = saved2;
    gMain.savedCallback = savedReturn;
    gFieldCallback = savedField;
    UnlockPlayerFieldControls();
}

TEST("Kleen ride warp - Town Map teleport lands before the next Gold Whistle")  /* RIDE_WARP REGISTERED_WHISTLE */
{
    u16 blocks[20 * 20] = {0};
    SetupHub(blocks);
    TakeOff();
    VisitMap(A_BUTTON);
    EXPECT_EQ(RogueHub_GetAreaFromCurrentMap(), HUB_AREA_ADVENTURE_ENTRANCE);
    CheckGrounded();
    PlacePlayerOnFoot();
    CallGoldWhistle();
    CheckGrounded();
    EXPECT(Rogue_GetGroundMountSprite(gPlayerAvatar.objectEventId) < MAX_SPRITES);
    gBackupMapLayout = (struct BackupMapLayout){0};
}

TEST("Kleen ride warp - cancelling the Town Map keeps the same hover")  /* RIDE_WARP */
{
    u16 blocks[20 * 20] = {0};
    u32 height;
    SetupHub(blocks);
    TakeOff();
    height = Rogue_GetPlayerRideMonStatePtr()->flyingHeight;
    VisitMap(B_BUTTON);
    EXPECT_EQ(RogueHub_GetAreaFromCurrentMap(), HUB_AREA_LABS);
    EXPECT(Rogue_IsRideMonFlying());
    EXPECT_EQ((u32)Rogue_GetPlayerRideMonStatePtr()->flyingHeight, height);
    EXPECT(gObjectEvents[gPlayerAvatar.objectEventId].hideReflection);
    EXPECT(gObjectEvents[gPlayerAvatar.objectEventId].hasShadow);
    gBackupMapLayout = (struct BackupMapLayout){0};
}

TEST("Kleen ride warp - a fresh whistle clears leftover descent from an older save")  /* RIDE_WARP REGISTERED_WHISTLE */
{
    u16 blocks[20 * 20] = {0};
    SetupHub(blocks);
    // During descent the intent to fly is already off, but height is nonzero.
    Rogue_GetPlayerRideMonStatePtr()->flyingHeight = 6;
    CallGoldWhistle();
    CheckGrounded();
    EXPECT(Rogue_GetGroundMountSprite(gPlayerAvatar.objectEventId) < MAX_SPRITES);
    gBackupMapLayout = (struct BackupMapLayout){0};
}

TEST("Kleen ride warp - an intentional mounted reload and a refused dismount keep flight")  /* RIDE_WARP */
{
    u16 blocks[20 * 20] = {0};
    u32 height;
    SetupHub(blocks);
    TakeOff();
    height = Rogue_GetPlayerRideMonStatePtr()->flyingHeight;
    Rogue_GetOnOffRideMon(RIDE_WHISTLE_GOLD, FALSE);
    EXPECT(Rogue_IsRideMonFlying());
    StoreInitialPlayerAvatarStateForReloadWarp();
    SetWarpDestination(MAP_GROUP(ROGUE_AREA_LABS), MAP_NUM(ROGUE_AREA_LABS), -1, 1, 1);
    WarpIntoMap();
    EXPECT(Rogue_IsRideMonFlying());
    EXPECT_EQ((u32)Rogue_GetPlayerRideMonStatePtr()->flyingHeight, height);
    ResetInitialPlayerAvatarState();
    gBackupMapLayout = (struct BackupMapLayout){0};
}

TEST("Kleen ride warp - a forced dismount before a scripted warp leaves no saved flight")  /* RIDE_WARP */
{
    u16 blocks[20 * 20] = {0};
    SetupHub(blocks);
    TakeOff();
    gPlayerAvatar.flags = PLAYER_AVATAR_FLAG_ON_FOOT;
    EXPECT(!Rogue_IsRideMonFlying());
    EXPECT(Rogue_GetPlayerRideMonStatePtr()->flyingState);
    ResetInitialPlayerAvatarState();
    SetWarpDestination(MAP_GROUP(ROGUE_AREA_ADVENTURE_ENTRANCE), MAP_NUM(ROGUE_AREA_ADVENTURE_ENTRANCE), -1, 1, 1);
    WarpIntoMap();
    EXPECT(!Rogue_GetPlayerRideMonStatePtr()->flyingState);
    EXPECT_EQ((u32)Rogue_GetPlayerRideMonStatePtr()->flyingHeight, 0);
    gBackupMapLayout = (struct BackupMapLayout){0};
}
