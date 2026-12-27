#include "global.h"
#include "battle.h"
#include "battle_main.h"
#include "main.h"
#include "battle_anim.h"
#include "battle_controllers.h"
#include "malloc.h"
#include "battle_gfx_sfx_util.h"
#include "decompress.h"
#include "dma3.h"
#include "mon_idle.h"
#include "palette.h"
#include "trig.h"
#include "constants/rgb.h"
#include "test/test.h"

extern void TestLoadBattlerIdle(u32 position, u32 species, u8 gender);  /* IDLE_PLAYBACK */

static u32 UnovaTileNum(u32 pos)
{
    return (OBJ_VRAM1 - OBJ_VRAM0 + pos * MON_PIC_SIZE) / TILE_SIZE_4BPP;
}

static void CheckIdleCycle(u32 species, const u8 *frontTiles, const u8 *backTiles,
                           bool32 frontSweepMode, u32 frontTicks, bool32 backSweepMode, u32 backTicks, const u8 *finish, const u8 *holds)
{
    static const u8 frontSweep[] = {2, 3, 1, 3, 2, 0};
    static const u8 backSweep[] = {1, 2, 3, 2, 1, 0};
    static const u8 frontLoop[] = {2, 1, 3, 0};
    static const u8 backLoop[] = {1, 2, 3, 0};
    static const u8 frontFire[] = {2, 0, 2, 0, 2, 0, 2, 1, 3, 1, 3, 1, 3, 1, 3, 0};
    static const u8 backFire[] = {1, 0, 1, 0, 1, 0, 1, 2, 3, 2, 3, 2, 3, 2, 3, 0};
    static const u8 smokeLoop[] = {2, 3, 1, 0};
    u32 pos, step, tick;
    // Kleen | UI tests can leave DMA transfers to the low OBJ tiles pending.
    // Isolate each battler in a separate 64-tile block in the upper half.
    ResetSpriteData();
    ClearDma3Requests();
    AllocateMonSpritesGfx();
    for (pos = 0; pos < MAX_BATTLERS_COUNT; pos++)
    {
        bool32 front = (pos & BIT_SIDE) == B_SIDE_OPPONENT;
        bool32 sweep = front ? frontSweepMode : backSweepMode;
        u32 ticks = front ? frontTicks : backTicks;
        const u32 *base = front ? gSpeciesInfo[species].frontPic : gSpeciesInfo[species].backPic;
        u32 baseSize = GetDecompressedDataSize(base);
        u8 *slot = gMonSpritesGfxPtr->sprites.byte[pos];
        struct BattlerIdle *idle = &gMonSpritesGfxPtr->idle[pos];
        const u8 *order = sweep ? (front ? frontSweep : backSweep) : (front ? frontLoop : backLoop);
        const u8 *custom = front ? holds : NULL;
        u32 count = sweep ? 6 : 4;
        struct Sprite sprite = {0};
        const u8 *dest = (const u8 *)OBJ_VRAM1 + pos * MON_PIC_SIZE;

        if (species == SPECIES_CYNDAQUIL || species == SPECIES_QUILAVA)
        {
            order = front ? frontFire : backFire;
            count = ARRAY_COUNT(frontFire);
        }
        if (custom && !sweep)
            order = smokeLoop;
        EXPECT_EQ(baseSize, front ? 2 * MON_PIC_SIZE : MON_PIC_SIZE);
        LZ77UnCompWram(base, slot);
        TestLoadBattlerIdle(pos, species, MON_MALE);
        EXPECT(idle->enabled);
        if (front && finish)
        {
            EXPECT(idle->sequence != 0);
            EXPECT_EQ(idle->delay, custom ? custom[0] : ticks + ticks / 2);
            EXPECT(memcmp(finish, slot + MON_PIC_SIZE, MON_PIC_SIZE) != 0);
        }
        else
        {
            EXPECT_EQ((u32)idle->sequence, 0);
            EXPECT_EQ((u32)idle->ticks, ticks);
            EXPECT_EQ((u32)idle->sweep, sweep);
        }
        LZ77UnCompWram(base, gDecompressionBuffer);
        EXPECT_EQ(memcmp(slot, gDecompressionBuffer, baseSize), 0);
        EXPECT_EQ(memcmp(slot + baseSize, front ? frontTiles : backTiles, 4 * MON_PIC_SIZE - baseSize), 0);

        // Kleen | Check the actual pose order through the menu callback, including
        // the longer sweep endpoints, then interrupt a second cycle mid-pose.
        sprite.inUse = TRUE;
        sprite.oam.tileNum = UnovaTileNum(pos);
        sprite.animEnded = TRUE;
        sprite.callback = SpriteCallbackDummy;
        sprite.images = gMonSpritesGfxPtr->frameImages[pos];
        gPaletteFade.active = FALSE;
        for (step = 0; step < count; step++)
        {
            u32 delay = idle->delay;
            for (tick = 0; tick < delay; tick++)
                UpdateMenuMonIdle(idle, &sprite, front, FALSE);
            EXPECT_EQ((u32)idle->frame, order[step]);
            // Kleen | A custom sequence can have different holds on its return.
            if (custom)
                EXPECT_EQ(idle->delay, custom[(step + 1) % count]);
            else
                EXPECT_EQ(idle->delay, ticks + (sweep && step % 3 == 2 ? ticks / 2 : 0));
            // Kleen | Verify the actual OBJ copy, including the idle-only pose  [IDLE_PLAYBACK]
            // that takes the place of entry frame 1 in a custom sequence.
            BuildOamBuffer();
            ProcessSpriteCopyRequests();
            if (front && finish && idle->frame == 1)
                EXPECT_EQ(memcmp(dest, finish, MON_PIC_SIZE), 0);
            else
                EXPECT_EQ(memcmp(dest, slot + idle->frame * MON_PIC_SIZE, MON_PIC_SIZE), 0);
        }
        idle->delay = 1;
        UpdateMenuMonIdle(idle, &sprite, front, FALSE);
        EXPECT_EQ((u32)idle->frame, order[0]);
        UpdateMenuMonIdle(idle, &sprite, front, TRUE);
        EXPECT_EQ((u32)idle->frame, 0);
        idle->delay = 1;
        UpdateMenuMonIdle(idle, &sprite, front, FALSE);
        EXPECT_EQ((u32)idle->frame, order[0]);
        BuildOamBuffer();
        ProcessSpriteCopyRequests();
        EXPECT_EQ(memcmp(slot, gDecompressionBuffer, baseSize), 0);
    }
    FreeMonSpritesGfx();
}

static void CheckUnovaIdle(u32 species, const u8 *frontTiles, const u8 *backTiles,
                           bool32 frontSweepMode, u32 frontTicks, bool32 backSweepMode, u32 backTicks, const u8 *finish)
{
    CheckIdleCycle(species, frontTiles, backTiles, frontSweepMode, frontTicks,
                   backSweepMode, backTicks, finish, NULL);
}

TEST("Kleen Unova idle - Serperior entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 front[] = INCBIN_U8("graphics/pokemon/serperior/idle_front.4bpp");
    static const u8 back[] = INCBIN_U8("graphics/pokemon/serperior/idle_back.4bpp");
    CheckUnovaIdle(SPECIES_SERPERIOR, front, back, TRUE, 10, TRUE, 10, NULL);
}

TEST("Kleen Unova idle - Emboar entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 front[] = INCBIN_U8("graphics/pokemon/emboar/idle_front.4bpp");
    static const u8 back[] = INCBIN_U8("graphics/pokemon/emboar/idle_back.4bpp");
    CheckUnovaIdle(SPECIES_EMBOAR, front, back, FALSE, 12, FALSE, 12, NULL);
}

TEST("Kleen Unova idle - Samurott entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 front[] = INCBIN_U8("graphics/pokemon/samurott/idle_front.4bpp");
    static const u8 back[] = INCBIN_U8("graphics/pokemon/samurott/idle_back.4bpp");
    CheckUnovaIdle(SPECIES_SAMUROTT, front, back, TRUE, 10, TRUE, 10, NULL);
}

TEST("Kleen Unova idle - Tornadus entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 front[] = INCBIN_U8("graphics/pokemon/tornadus/idle_front.4bpp");
    static const u8 back[] = INCBIN_U8("graphics/pokemon/tornadus/idle_back.4bpp");
    CheckUnovaIdle(SPECIES_TORNADUS_INCARNATE, front, back, FALSE, 12, FALSE, 12, NULL);
}

TEST("Kleen Unova idle - Bisharp entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 front[] = INCBIN_U8("graphics/pokemon/bisharp/idle_front.4bpp");
    static const u8 back[] = INCBIN_U8("graphics/pokemon/bisharp/idle_back.4bpp");
    CheckUnovaIdle(SPECIES_BISHARP, front, back, TRUE, 9, TRUE, 9, NULL);
}

TEST("Kleen Unova idle - Bouffalant entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 front[] = INCBIN_U8("graphics/pokemon/bouffalant/idle_front.4bpp");
    static const u8 back[] = INCBIN_U8("graphics/pokemon/bouffalant/idle_back.4bpp");
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/bouffalant/idle_finish.4bpp");
    CheckUnovaIdle(SPECIES_BOUFFALANT, front, back, TRUE, 11, TRUE, 11, finish);
}

TEST("Kleen Unova idle - Braviary entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 front[] = INCBIN_U8("graphics/pokemon/braviary/idle_front.4bpp");
    static const u8 back[] = INCBIN_U8("graphics/pokemon/braviary/idle_back.4bpp");
    CheckUnovaIdle(SPECIES_BRAVIARY, front, back, TRUE, 6, FALSE, 10, NULL);
}

TEST("Kleen Unova idle - Mandibuzz entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 front[] = INCBIN_U8("graphics/pokemon/mandibuzz/idle_front.4bpp");
    static const u8 back[] = INCBIN_U8("graphics/pokemon/mandibuzz/idle_back.4bpp");
    CheckUnovaIdle(SPECIES_MANDIBUZZ, front, back, TRUE, 10, TRUE, 10, NULL);
}

TEST("Kleen Unova idle - Heatmor entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 front[] = INCBIN_U8("graphics/pokemon/heatmor/idle_front.4bpp");
    static const u8 back[] = INCBIN_U8("graphics/pokemon/heatmor/idle_back.4bpp");
    CheckUnovaIdle(SPECIES_HEATMOR, front, back, TRUE, 10, TRUE, 10, NULL);
}

TEST("Kleen Unova idle - Haxorus entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 front[] = INCBIN_U8("graphics/pokemon/haxorus/idle_front.4bpp");
    static const u8 back[] = INCBIN_U8("graphics/pokemon/haxorus/idle_back.4bpp");
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/haxorus/idle_finish.4bpp");
    CheckUnovaIdle(SPECIES_HAXORUS, front, back, TRUE, 10, TRUE, 10, finish);
}

TEST("Kleen Unova idle - Volcarona entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 front[] = INCBIN_U8("graphics/pokemon/volcarona/idle_front.4bpp");
    static const u8 back[] = INCBIN_U8("graphics/pokemon/volcarona/idle_back.4bpp");
    CheckUnovaIdle(SPECIES_VOLCARONA, front, back, TRUE, 7, TRUE, 7, NULL);
}

TEST("Kleen idle - Darkrai entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 front[] = INCBIN_U8("graphics/pokemon/darkrai/idle_front.4bpp");
    static const u8 back[] = INCBIN_U8("graphics/pokemon/darkrai/idle_back.4bpp");
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/darkrai/idle_finish.4bpp");
    static const u8 holds[] = { 10, 9, 10, 9 };
    CheckIdleCycle(SPECIES_DARKRAI, front, back, FALSE, 0, FALSE, 9, finish, holds);
}

TEST("Kleen idle - Arceus entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 front[] = INCBIN_U8("graphics/pokemon/arceus/idle_front.4bpp");
    static const u8 back[] = INCBIN_U8("graphics/pokemon/arceus/idle_back.4bpp");
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/arceus/idle_finish.4bpp");
    static const u8 holds[] = { 18, 9, 10, 15, 10, 9 };
    CheckIdleCycle(SPECIES_ARCEUS, front, back, TRUE, 0, TRUE, 10, finish, holds);
}

TEST("Kleen idle - Druddigon entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 front[] = INCBIN_U8("graphics/pokemon/druddigon/idle_front.4bpp");
    static const u8 back[] = INCBIN_U8("graphics/pokemon/druddigon/idle_back.4bpp");
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/druddigon/idle_finish.4bpp");
    static const u8 holds[] = { 16, 9, 9, 13, 9, 10 };
    CheckIdleCycle(SPECIES_DRUDDIGON, front, back, TRUE, 0, TRUE, 10, finish, holds);
}

TEST("Kleen idle - Chandelure entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 front[] = INCBIN_U8("graphics/pokemon/chandelure/idle_front.4bpp");
    static const u8 back[] = INCBIN_U8("graphics/pokemon/chandelure/idle_back.4bpp");
    CheckIdleCycle(SPECIES_CHANDELURE, front, back, FALSE, 8, FALSE, 8, NULL, NULL);
}

TEST("Kleen idle - Beartic entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 front[] = INCBIN_U8("graphics/pokemon/beartic/idle_front.4bpp");
    static const u8 back[] = INCBIN_U8("graphics/pokemon/beartic/idle_back.4bpp");
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/beartic/idle_finish.4bpp");
    static const u8 holds[] = { 17, 9, 9, 12, 10, 10 };
    CheckIdleCycle(SPECIES_BEARTIC, front, back, TRUE, 0, TRUE, 10, finish, holds);
}

TEST("Kleen idle - Golurk entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 front[] = INCBIN_U8("graphics/pokemon/golurk/idle_front.4bpp");
    static const u8 back[] = INCBIN_U8("graphics/pokemon/golurk/idle_back.4bpp");
    CheckIdleCycle(SPECIES_GOLURK, front, back, TRUE, 10, TRUE, 10, NULL, NULL);
}

TEST("Kleen idle - Eelektross entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 front[] = INCBIN_U8("graphics/pokemon/eelektross/idle_front.4bpp");
    static const u8 back[] = INCBIN_U8("graphics/pokemon/eelektross/idle_back.4bpp");
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/eelektross/idle_finish.4bpp");
    static const u8 holds[] = { 15, 9, 9, 12, 9, 9 };
    CheckIdleCycle(SPECIES_EELEKTROSS, front, back, TRUE, 0, TRUE, 9, finish, holds);
}

TEST("Kleen idle - Ferrothorn entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 front[] = INCBIN_U8("graphics/pokemon/ferrothorn/idle_front.4bpp");
    static const u8 back[] = INCBIN_U8("graphics/pokemon/ferrothorn/idle_back.4bpp");
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/ferrothorn/idle_finish.4bpp");
    static const u8 holds[] = { 16, 10, 9, 13, 9, 10 };
    CheckIdleCycle(SPECIES_FERROTHORN, front, back, TRUE, 0, TRUE, 10, finish, holds);
}

// Kleen | Exercise the battle callback with a custom front and a wing loop
// on the field together. A skipped partner must not consume another slot.
static void LoadUnovaBattler(u32 pos, u32 species)
{
    const struct SpeciesInfo *info = &gSpeciesInfo[species];
    const u32 *base = (pos & BIT_SIDE) ? info->frontPic : info->backPic;
    gBattlerPositions[pos] = pos;
    gBattlerSpriteIds[pos] = pos;
    gBattleMons[pos].hp = 100;
    gSprites[pos] = (struct Sprite){
        .inUse = TRUE, .animEnded = TRUE, .callback = SpriteCallbackDummy,
        .images = gMonSpritesGfxPtr->frameImages[pos],
    };
    gSprites[pos].oam.tileNum = UnovaTileNum(pos);
    LZ77UnCompWram(base, gMonSpritesGfxPtr->sprites.byte[pos]);
    TestLoadBattlerIdle(pos, species, MON_MALE);
    EXPECT(gMonSpritesGfxPtr->idle[pos].enabled);
}

static void UnovaIdleTick(void)
{
    UpdateBattlerIdles();
    BuildOamBuffer();
    ProcessSpriteCopyRequests();
}

TEST("Kleen Unova idle - singles, doubles, absent partner and graphic changes")  /* IDLE_PLAYBACK */
{
    struct BattlerIdle *idle;
    u32 pos;
    ResetSpriteData();
    ClearDma3Requests();
    AllocateMonSpritesGfx();
    AllocateBattleSpritesData();
    gBattleResources = AllocZeroed(sizeof(*gBattleResources));
    gBattlersCount = 2;
    gBattleOutcome = gAbsentBattlerFlags = gBattleControllerExecFlags = 0;
    gAnimScriptActive = gPaletteFade.active = FALSE;
    idle = gMonSpritesGfxPtr->idle;
    LoadUnovaBattler(0, SPECIES_VOLCARONA);
    LoadUnovaBattler(1, SPECIES_HAXORUS);
    idle[1].delay = 1;
    UnovaIdleTick();
    EXPECT_EQ((u32)idle[1].frame, 2);
    gBattleControllerExecFlags = 1;
    gBattleResources->bufferA[0][0] = CONTROLLER_MOVEANIMATION;
    UnovaIdleTick();
    EXPECT_EQ((u32)idle[1].frame, 0);
    gBattleControllerExecFlags = 0;
    UnovaIdleTick();
    EXPECT_EQ(idle[1].delay, 14);

    gBattlersCount = MAX_BATTLERS_COUNT;
    LoadUnovaBattler(2, SPECIES_BRAVIARY);
    LoadUnovaBattler(3, SPECIES_BOUFFALANT);
    for (pos = 0; pos < MAX_BATTLERS_COUNT; pos++)
        idle[pos].delay = 1;
    gAbsentBattlerFlags = 1u << 2;
    for (pos = 0; pos < 3; pos++)
        UnovaIdleTick();
    EXPECT_EQ((u32)idle[0].frame, 1);
    EXPECT_EQ((u32)idle[1].frame, 2);
    EXPECT_EQ((u32)idle[2].frame, 0);
    EXPECT_EQ((u32)idle[3].frame, 2);
    gAbsentBattlerFlags = 0;
    gBattleControllerExecFlags = 1u << 3;
    gBattleResources->bufferA[3][0] = CONTROLLER_SWITCHINANIM;
    UnovaIdleTick();
    EXPECT_EQ((u32)idle[2].frame, 1);
    EXPECT_EQ((u32)idle[3].frame, 0);

    // Replacing a displayed form must clear the previous finish pointer.
    gBattleControllerExecFlags = 0;
    LoadUnovaBattler(3, SPECIES_BISHARP);
    EXPECT_EQ((u32)idle[3].sequence, 0);
    idle[3].delay = 1;
    UnovaIdleTick();
    EXPECT_EQ((u32)idle[3].frame, 2);
    EXPECT_EQ(memcmp((u8 *)OBJ_VRAM1 + 3 * MON_PIC_SIZE,
                     gMonSpritesGfxPtr->sprites.byte[3] + 2 * MON_PIC_SIZE, MON_PIC_SIZE), 0);
    ResetSpriteData();
    FREE_AND_SET_NULL(gBattleResources);
    FreeBattleSpritesData();
    FreeMonSpritesGfx();
}

// Kleen | Sample a full display cycle. Read OAM, not just the offset table,
// to catch a phase that advances without ever reaching the screen.
TEST("Kleen motion - two lobes, mirrored backs, independent doubles and script ownership")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    u32 tick, pos, lobes = 0, levels = 0;
    ResetSpriteData();
    ClearDma3Requests();
    AllocateMonSpritesGfx();
    AllocateBattleSpritesData();
    gBattleResources = AllocZeroed(sizeof(*gBattleResources));
    gBattlersCount = 2;
    gBattleOutcome = gAbsentBattlerFlags = gBattleControllerExecFlags = 0;
    gAnimScriptActive = gPaletteFade.active = FALSE;
    for (pos = 0; pos < 2; ++pos)
    {
        LoadUnovaBattler(pos, SPECIES_EMOLGA);
        gSprites[pos].x = 90;
        gSprites[pos].y = 64;
        gSprites[pos].x2 = 2;
        gSprites[pos].y2 = -2;
    }
    for (tick = 0; tick < 96; ++tick)
    {
        s32 x, y;
        BuildBattlerOamBuffer();
        x = (s32)gSprites[1].oam.x - 92;
        y = (s32)gSprites[1].oam.y - 62;
        EXPECT(x >= -6 && x <= 6 && y >= -3 && y <= 3);
        EXPECT_EQ((s32)gSprites[0].oam.x, 92 - x);
        EXPECT_EQ((s32)gSprites[0].oam.y, 62 + y);
        EXPECT_EQ(gSprites[1].x2, 2);
        EXPECT_EQ(gSprites[1].y2, -2);
        if (x && y)
            lobes |= 1u << ((x > 0) + 2 * (y > 0));
        levels |= 1u << (6 + x);
    }
    EXPECT_EQ(lobes, 15);
    EXPECT_EQ(levels, 8191);
    EXPECT_EQ(gMonSpritesGfxPtr->motion[1].phase, 0);
    gBattlersCount = MAX_BATTLERS_COUNT;
    LoadUnovaBattler(2, SPECIES_COTTONEE);
    LoadUnovaBattler(3, SPECIES_MAGNEMITE);
    gAbsentBattlerFlags = 1u << 3;
    for (tick = 0; tick < 25; ++tick)
        BuildBattlerOamBuffer();
    EXPECT_EQ((u32)gSprites[1].oam.x, 98);
    EXPECT_EQ(gMonSpritesGfxPtr->motion[2].phase, 25);
    EXPECT_EQ(gMonSpritesGfxPtr->motion[3].phase, 0);
    gAbsentBattlerFlags = 0;
    gBattleSpritesDataPtr->battlerData[2].behindSubstitute = TRUE;
    gBattleControllerExecFlags = 1;
    gBattleResources->bufferA[0][0] = CONTROLLER_SWITCHINANIM;
    BuildBattlerOamBuffer();
    EXPECT_EQ((u32)gSprites[0].oam.x, 92);
    EXPECT_EQ(gMonSpritesGfxPtr->motion[1].phase, 26);
    EXPECT_EQ(gMonSpritesGfxPtr->motion[2].phase, 0);
    EXPECT_EQ(gMonSpritesGfxPtr->motion[3].phase, 1);
    gBattleControllerExecFlags = 0;
    gAnimScriptActive = TRUE;
    BuildBattlerOamBuffer();
    EXPECT_EQ((u32)gSprites[1].oam.x, 92);
    EXPECT_EQ((u32)gSprites[1].oam.y, 62);
    gAnimScriptActive = FALSE;
    BuildBattlerOamBuffer();
    EXPECT_EQ(gMonSpritesGfxPtr->motion[1].phase, 1);
    LoadUnovaBattler(1, SPECIES_SPIRITOMB);
    EXPECT_EQ(gMonSpritesGfxPtr->motion[1].path, 0);
    EXPECT_EQ(gMonSpritesGfxPtr->motion[1].phase, 0);
    ResetSpriteData();
    FREE_AND_SET_NULL(gBattleResources);
    FreeBattleSpritesData();
    FreeMonSpritesGfx();
}

TEST("Kleen motion - flicker, forward rotations and closing shell")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    static const u8 flameFront[] = INCBIN_U8("graphics/pokemon/cyndaquil/idle_front.4bpp");
    static const u8 flameBack[] = INCBIN_U8("graphics/pokemon/cyndaquil/idle_back.4bpp");
    static const u8 quilavaFront[] = INCBIN_U8("graphics/pokemon/quilava/idle_front.4bpp");
    static const u8 quilavaBack[] = INCBIN_U8("graphics/pokemon/quilava/idle_back.4bpp");
    static const u8 cloudFront[] = INCBIN_U8("graphics/pokemon/spiritomb/idle_front.4bpp");
    static const u8 cloudBack[] = INCBIN_U8("graphics/pokemon/spiritomb/idle_back.4bpp");
    static const u8 gearFront[] = INCBIN_U8("graphics/pokemon/klinklang/idle_front.4bpp");
    static const u8 gearBack[] = INCBIN_U8("graphics/pokemon/klinklang/idle_back.4bpp");
    static const u8 shellFront[] = INCBIN_U8("graphics/pokemon/cloyster/idle_front.4bpp");
    static const u8 shellBack[] = INCBIN_U8("graphics/pokemon/cloyster/idle_back.4bpp");
    static const u8 yanmaFront[] = INCBIN_U8("graphics/pokemon/yanma/idle_front.4bpp");
    static const u8 yanmaBack[] = INCBIN_U8("graphics/pokemon/yanma/idle_back.4bpp");
    CheckIdleCycle(SPECIES_CYNDAQUIL, flameFront, flameBack, FALSE, 3, FALSE, 3, NULL, NULL);
    CheckIdleCycle(SPECIES_QUILAVA, quilavaFront, quilavaBack, FALSE, 3, FALSE, 3, NULL, NULL);
    CheckIdleCycle(SPECIES_SPIRITOMB, cloudFront, cloudBack, FALSE, 9, FALSE, 9, NULL, NULL);
    CheckIdleCycle(SPECIES_KLINKLANG, gearFront, gearBack, FALSE, 6, FALSE, 6, NULL, NULL);
    CheckIdleCycle(SPECIES_CLOYSTER, shellFront, shellBack, TRUE, 10, TRUE, 10, NULL, NULL);
    CheckIdleCycle(SPECIES_YANMA, yanmaFront, yanmaBack, FALSE, 7, TRUE, 4, NULL, NULL);
    EXPECT_EQ((u32)gSpeciesInfo[SPECIES_MURKROW].enemyMonElevation, 0);
}

// Kleen | A four-pose timing change must not enable movement on the wrong side.
TEST("Kleen motion - swimming cycles, Chimecho and the rapid Ninjask wingbeat")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    static const u8 fishFront[] = INCBIN_U8("graphics/pokemon/remoraid/idle_front.4bpp");
    static const u8 fishBack[] = INCBIN_U8("graphics/pokemon/remoraid/idle_back.4bpp");
    static const u8 bugFront[] = INCBIN_U8("graphics/pokemon/ninjask/idle_front.4bpp");
    static const u8 bugBack[] = INCBIN_U8("graphics/pokemon/ninjask/idle_back.4bpp");
    static const u8 feebasFront[] = INCBIN_U8("graphics/pokemon/feebas/idle_front.4bpp");
    static const u8 feebasBack[] = INCBIN_U8("graphics/pokemon/feebas/idle_back.4bpp");
    static const u8 chimechoFront[] = INCBIN_U8("graphics/pokemon/chimecho/idle_front.4bpp");
    static const u8 chimechoBack[] = INCBIN_U8("graphics/pokemon/chimecho/idle_back.4bpp");
    CheckIdleCycle(SPECIES_REMORAID, fishFront, fishBack, TRUE, 9, TRUE, 9, NULL, NULL);
    CheckIdleCycle(SPECIES_FEEBAS, feebasFront, feebasBack, TRUE, 10, TRUE, 10, NULL, NULL);
    CheckIdleCycle(SPECIES_CHIMECHO, chimechoFront, chimechoBack, TRUE, 7, TRUE, 7, NULL, NULL);
    CheckIdleCycle(SPECIES_NINJASK, bugFront, bugBack, FALSE, 3, FALSE, 3, NULL, NULL);
}

TEST("Kleen motion - Starmie front hover and flying paths")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    static const u16 flying[] = {SPECIES_BEAUTIFLY, SPECIES_DUSTOX, SPECIES_COTTONEE, SPECIES_VANILLUXE};
    u32 tick, i;
    ResetSpriteData();
    ClearDma3Requests();
    AllocateMonSpritesGfx();
    AllocateBattleSpritesData();
    gBattleResources = AllocZeroed(sizeof(*gBattleResources));
    gBattlersCount = 2;
    gBattleOutcome = gAbsentBattlerFlags = gBattleControllerExecFlags = 0;
    gAnimScriptActive = gPaletteFade.active = FALSE;
    for (i = 0; i < 2; ++i)
    {
        LoadUnovaBattler(i, SPECIES_STARMIE);
        gSprites[i].y = 64;
    }
    for (tick = 0; tick <= 48; ++tick)
        BuildBattlerOamBuffer();
    EXPECT_EQ((u32)gSprites[0].oam.y, 64);
    EXPECT_EQ((u32)gSprites[1].oam.y, 61);
    gBattlersCount = MAX_BATTLERS_COUNT;
    for (i = 0; i < ARRAY_COUNT(flying); ++i)
    {
        LoadUnovaBattler(i, flying[i]);
        gSprites[i].x = 90;
        gSprites[i].y = 64;
        if (i < 2)
            EXPECT_EQ((u32)gMonSpritesGfxPtr->idle[i].ticks, 7);
    }
    for (tick = 0; tick < 96; ++tick)
    {
        BuildBattlerOamBuffer();
        for (i = 0; i < ARRAY_COUNT(flying); ++i)
        {
            if (tick == 12 || tick == 60)
                EXPECT(gSprites[i].oam.y < 64);
            if (tick == 36 || tick == 84)
                EXPECT(gSprites[i].oam.y > 64);
            if (tick == 24 || tick == 72)
            {
                bool32 right = (i & BIT_SIDE) == B_SIDE_OPPONENT;
                if (tick == 72)
                    right = !right;
                EXPECT(right ? gSprites[i].oam.x > 90 : gSprites[i].oam.x < 90);
            }
            EXPECT_EQ(gSprites[i].x2, 0);
            EXPECT_EQ(gSprites[i].y2, 0);
        }
    }
    LoadUnovaBattler(0, SPECIES_VENOMOTH);
    LoadUnovaBattler(1, SPECIES_BUTTERFREE);
    EXPECT_EQ((u32)gMonSpritesGfxPtr->idle[0].ticks, 6);
    EXPECT(gMonSpritesGfxPtr->idle[0].sweep);
    EXPECT(gMonSpritesGfxPtr->motion[0].path != 0);
    EXPECT_EQ(gMonSpritesGfxPtr->motion[0].path, gMonSpritesGfxPtr->motion[1].path);
    // Kleen | Keep the rapid wingbeat independent of the longer glide.
    for (i = 0; i < 2; ++i)
    {
        LoadUnovaBattler(i, SPECIES_NINJASK);
        EXPECT_EQ(gMonSpritesGfxPtr->motion[i].path, gMonSpritesGfxPtr->motion[3].path);
    }
    // Kleen | The entire fish is visible on both sides, so both rise together.
    for (i = 0; i < 2; ++i)
    {
        LoadUnovaBattler(i, SPECIES_REMORAID);
        LoadUnovaBattler(i + 2, SPECIES_FEEBAS);
        gSprites[i].x = 90;
        gSprites[i].y = 64;
    }
    for (tick = 0; tick <= 48; ++tick)
        BuildBattlerOamBuffer();
    for (i = 0; i < 2; ++i)
    {
        EXPECT_EQ((u32)gSprites[i].oam.x, 90);
        EXPECT_EQ((u32)gSprites[i].oam.y, 61);
    }
    for (i = 0; i < 2; ++i)
    {
        EXPECT_EQ(gMonSpritesGfxPtr->motion[i + 2].path, gMonSpritesGfxPtr->motion[i].path);
        LoadUnovaBattler(i + 2, SPECIES_CHIMECHO);
    }
    // Kleen | Only the full front view follows the figure eight.
    LoadUnovaBattler(0, SPECIES_YANMA);
    LoadUnovaBattler(1, SPECIES_YANMA);
    EXPECT_EQ(gMonSpritesGfxPtr->motion[0].path, 0);
    EXPECT(gMonSpritesGfxPtr->motion[1].path != 0);
    LoadUnovaBattler(0, SPECIES_MAGNETON);
    LoadUnovaBattler(1, SPECIES_MAGNEMITE);
    for (i = 0; i < 2; ++i)
        EXPECT_EQ(gMonSpritesGfxPtr->motion[i + 2].path, gMonSpritesGfxPtr->motion[i].path);
    for (i = 0; i < 2; ++i)
    {
        gSprites[i].x = 90;
        gSprites[i].y = 64;
    }
    for (tick = 0; tick < 192; ++tick)
    {
        if (tick < 96)
            BuildBattlerOamBuffer();
        else
            BuildMenuMonOamBuffer(&gMonSpritesGfxPtr->motion[1], &gSprites[1],
                                  &gMonSpritesGfxPtr->motion[0], &gSprites[0]);
        EXPECT_EQ((u32)gSprites[0].oam.x + gSprites[1].oam.x, 180);
        EXPECT_EQ((u32)gSprites[0].oam.y, gSprites[1].oam.y);
        if (tick % 48 == 12)
            EXPECT_EQ((u32)gSprites[1].oam.y, 62);
        if (tick % 48 == 36)
            EXPECT_EQ((u32)gSprites[1].oam.y, 66);
        if (tick % 96 == 24)
            EXPECT_EQ((u32)gSprites[1].oam.x, 93);
        if (tick % 96 == 72)
            EXPECT_EQ((u32)gSprites[1].oam.x, 87);
        EXPECT_EQ(gSprites[1].x2, 0);
        EXPECT_EQ(gSprites[0].y2, 0);
    }
    gSprites[1].animPaused = TRUE;
    BuildMenuMonOamBuffer(&gMonSpritesGfxPtr->motion[1], &gSprites[1], NULL, NULL);
    EXPECT_EQ(gMonSpritesGfxPtr->motion[1].phase, 0);
    gSprites[1].animPaused = FALSE;
    LoadUnovaBattler(1, SPECIES_ARCHEN);
    EXPECT_EQ((u32)gMonSpritesGfxPtr->idle[1].ticks, 8);
    EXPECT_EQ(gMonSpritesGfxPtr->motion[1].path, 0);
    ResetSpriteData();
    FREE_AND_SET_NULL(gBattleResources);
    FreeBattleSpritesData();
    FreeMonSpritesGfx();
}

TEST("Kleen motion - Solrock and Claydol hover without reading extra poses")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    static const u16 species[] = {SPECIES_SOLROCK, SPECIES_SOLROCK, SPECIES_CLAYDOL, SPECIES_CLAYDOL};
    u32 tick, pos;
    ResetSpriteData();
    ClearDma3Requests();
    AllocateMonSpritesGfx();
    AllocateBattleSpritesData();
    gBattleResources = AllocZeroed(sizeof(*gBattleResources));
    gBattlersCount = MAX_BATTLERS_COUNT;
    gBattleOutcome = gAbsentBattlerFlags = gBattleControllerExecFlags = 0;
    gAnimScriptActive = gPaletteFade.active = FALSE;
    for (pos = 0; pos < MAX_BATTLERS_COUNT; pos++)
    {
        LoadUnovaBattler(pos, species[pos]);
        gSprites[pos].y = 64;
        EXPECT(gMonSpritesGfxPtr->idle[pos].motionOnly);
        gMonSpritesGfxPtr->idle[pos].delay = 1;
    }
    for (tick = 0; tick < 96; ++tick)
    {
        UpdateBattlerIdles();
        BuildBattlerOamBuffer();
        for (pos = 0; pos < MAX_BATTLERS_COUNT; pos++)
        {
            EXPECT_EQ((u32)gMonSpritesGfxPtr->idle[pos].frame, 0);
            EXPECT_EQ((u32)gMonSpritesGfxPtr->idle[pos].step, 0);
            EXPECT_EQ(gSprites[pos].y2, 0);
            if (tick == 48)
                EXPECT_EQ((u32)gSprites[pos].oam.y, 61);
        }
    }
    for (pos = 0; pos < MAX_BATTLERS_COUNT; pos++)
        EXPECT_EQ(gMonSpritesGfxPtr->motion[pos].phase, 0);

    // Kleen | A menu can render both sides with no frame changes.
    for (tick = 0; tick <= 48; ++tick)
    {
        UpdateMenuMonIdle(&gMonSpritesGfxPtr->idle[1], &gSprites[1], TRUE, FALSE);
        UpdateMenuMonIdle(&gMonSpritesGfxPtr->idle[2], &gSprites[2], FALSE, FALSE);
        BuildMenuMonOamBuffer(&gMonSpritesGfxPtr->motion[1], &gSprites[1],
                              &gMonSpritesGfxPtr->motion[2], &gSprites[2]);
    }
    EXPECT_EQ((u32)gSprites[1].oam.y, 61);
    EXPECT_EQ((u32)gSprites[2].oam.y, 61);
    EXPECT_EQ((u32)gMonSpritesGfxPtr->idle[1].frame, 0);
    EXPECT_EQ((u32)gMonSpritesGfxPtr->idle[2].frame, 0);
    gAnimScriptActive = TRUE;
    BuildBattlerOamBuffer();
    EXPECT_EQ((u32)gSprites[1].oam.y, 64);
    EXPECT_EQ(gMonSpritesGfxPtr->motion[2].phase, 0);
    gAnimScriptActive = FALSE;
    BuildBattlerOamBuffer();
    EXPECT_EQ(gMonSpritesGfxPtr->motion[2].phase, 1);
    LoadUnovaBattler(1, SPECIES_REMORAID);
    EXPECT(!gMonSpritesGfxPtr->idle[1].motionOnly);
    gMonSpritesGfxPtr->idle[1].delay = 1;
    UpdateBattlerIdles();
    EXPECT_EQ((u32)gMonSpritesGfxPtr->idle[1].frame, 2);
    ResetSpriteData();
    FREE_AND_SET_NULL(gBattleResources);
    FreeBattleSpritesData();
    FreeMonSpritesGfx();
}

TEST("Kleen motion - Combee, Glameow and Froslass play the correct artwork and holds")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    static const u8 beeF[] = INCBIN_U8("graphics/pokemon/combee/idle_front.4bpp");
    static const u8 beeB[] = INCBIN_U8("graphics/pokemon/combee/idle_back.4bpp");
    static const u8 catF[] = INCBIN_U8("graphics/pokemon/glameow/idle_front.4bpp");
    static const u8 catB[] = INCBIN_U8("graphics/pokemon/glameow/idle_back.4bpp");
    static const u8 snowF[] = INCBIN_U8("graphics/pokemon/froslass/idle_front.4bpp");
    static const u8 snowB[] = INCBIN_U8("graphics/pokemon/froslass/idle_back.4bpp");
    CheckIdleCycle(SPECIES_COMBEE, beeF, beeB, TRUE, 3, TRUE, 3, NULL, NULL);
    CheckIdleCycle(SPECIES_GLAMEOW, catF, catB, TRUE, 9, TRUE, 7, NULL, NULL);
    CheckIdleCycle(SPECIES_FROSLASS, snowF, snowB, TRUE, 10, TRUE, 7, NULL, NULL);
}

static void BeginHoverTest(void)
{
    u32 pos;
    // Kleen | Absent controllers still have distinct field positions.
    // Leaving all four at zero lets an absent battler reset the left
    // slot's path every tick when this test runs on its own.
    for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
    {
        gBattlerPositions[pos] = pos;
        gBattlerSpriteIds[pos] = MAX_SPRITES;
    }
    ResetSpriteData();
    ClearDma3Requests();
    AllocateMonSpritesGfx();
    AllocateBattleSpritesData();
    gBattleResources = AllocZeroed(sizeof(*gBattleResources));
    gBattlersCount = MAX_BATTLERS_COUNT;
    gBattleOutcome = gAbsentBattlerFlags = gBattleControllerExecFlags = 0;
    gAnimScriptActive = gPaletteFade.active = FALSE;
}

static void EndHoverTest(void)
{
    ResetSpriteData();
    FREE_AND_SET_NULL(gBattleResources);
    FreeBattleSpritesData();
    FreeMonSpritesGfx();
}

TEST("Kleen motion - Combee and Bronzong trace mirrored U paths")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    u32 tick, pos;
    BeginHoverTest();
    for (pos = 0; pos < MAX_BATTLERS_COUNT; pos++)
    {
        bool32 bell = pos == 1 || pos == 2;
        LoadUnovaBattler(pos, bell ? SPECIES_BRONZONG : SPECIES_COMBEE);
        EXPECT_EQ((u32)gMonSpritesGfxPtr->idle[pos].motionOnly, bell);
        gSprites[pos].x = 90;
        gSprites[pos].y = 64;
    }
    for (tick = 0; tick < 96; ++tick)
    {
        BuildBattlerOamBuffer();
        for (pos = 0; pos < MAX_BATTLERS_COUNT; pos++)
        {
            if (tick == 24 || tick == 72)
            {
                bool32 right = (pos & BIT_SIDE) == B_SIDE_OPPONENT;
                if (tick == 72)
                    right = !right;
                EXPECT_EQ((u32)gSprites[pos].oam.x, right ? 96 : 84);
                EXPECT_EQ((u32)gSprites[pos].oam.y, 61);
            }
            if (tick % 48 == 0)
                EXPECT_EQ((u32)gSprites[pos].oam.y, 64);
            EXPECT_EQ(gSprites[pos].x2, 0);
            EXPECT_EQ(gSprites[pos].y2, 0);
        }
    }
    EndHoverTest();
}

TEST("Kleen motion - hovering fronts clear the screen edge and their shadows in both slots")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    // Kleen | Outer rows over all poses, including the largest cloud.
    static const u16 species[] = {SPECIES_COTTONEE, SPECIES_VANILLITE, SPECIES_VANILLISH, SPECIES_VANILLUXE,
                                  SPECIES_SOLROCK, SPECIES_CLAYDOL, SPECIES_CHIMECHO, SPECIES_BEEDRILL, SPECIES_CRYOGONAL,
                                  SPECIES_PELIPPER, SPECIES_GARDEVOIR, SPECIES_ARCHEOPS, SPECIES_ANORITH};
    static const u8 top[] = {18, 10, 3, 0, 0, 2, 3, 2, 0, 0, 0, 1, 8};
    static const u8 bottom[] = {44, 47, 60, 63, 63, 60, 61, 62, 63, 61, 63, 63, 55};
    static const u8 lift[] = {10, 10, 8, 8, 4, 10, 16, 9, 3, 8, 3, 11, 4};
    static const u8 normal[] = {0, 0, 0, 1, 0, 0, 2, 0, 0, 1, 0, 2, 0};
    static const u8 ground[] = {0, 0, 4, 9, 7, 8, 10, 6, 6, 9, 6, 10, 0};
    static const u8 drop[] = {3, 3, 3, 3, 4, 0, 0, 4, 5, 2, 5, 2, 4};
    static const u8 right[] = {6, 5, 5, 5, 0, 0, 3, 5, 0, 0, 0, 0, 0};
    u32 flags = gBattleTypeFlags;
    bool32 wasInBattle = gMain.inBattle;
    u32 i, tick, pos;
    gMain.inBattle = TRUE;
    BeginHoverTest();
    for (i = 0; i < ARRAY_COUNT(species); ++i)
    {
        gBattleTypeFlags = 0;
        EXPECT_EQ((u32)gSpeciesInfo[species[i]].enemyMonElevation, lift[i]);
        gBattlerPositions[1] = 1;
        EXPECT_EQ(GetBattlerSpriteFinal_Y(1, species[i], FALSE), 40 + gSpeciesInfo[species[i]].frontPicYOffset - lift[i] + normal[i]);
        gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
        for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
        {
            struct Sprite *shadow = &gSprites[4 + pos];
            LoadUnovaBattler(pos, species[i]);
            gSprites[pos].x = 90;
            gSprites[pos].y = 64;
            EXPECT_EQ((u32)gMonSpritesGfxPtr->motion[pos].followShadow, (pos & BIT_SIDE) && species[i] != SPECIES_CLAYDOL);
            if (!(pos & BIT_SIDE))
                continue;
            gSprites[pos].y = GetBattlerSpriteFinal_Y(pos, species[i], FALSE);
            *shadow = (struct Sprite){ .inUse = TRUE, .x = 90, .y = pos == 1 ? 69 : 61 };
            shadow->data[0] = pos;
            gBattleSpritesDataPtr->healthBoxesData[pos].shadowSpriteId = 4 + pos;
            SetBattlerShadowSpriteCallback(pos, species[i]);
            EXPECT_EQ(shadow->y2, (pos == 1 ? normal[i] : ground[i]) + drop[i]);
        }
        for (tick = 0; tick < 96; ++tick)
        {
            BuildBattlerOamBuffer();
            for (pos = 1; pos < MAX_BATTLERS_COUNT; pos += 2)
            {
                const struct Sprite *shadow = &gSprites[4 + pos];
                EXPECT_EQ((u32)shadow->oam.x, (u32)gSprites[pos].oam.x);
                EXPECT_EQ((u32)shadow->oam.y, (pos == 1 ? 69 + normal[i] : 61 + ground[i]) + drop[i]);
                EXPECT((s32)gSprites[pos].oam.y - 32 + bottom[i] + 1 < (s32)shadow->oam.y - 4);
                EXPECT_EQ(shadow->x2, 0);
                if (tick == 24)
                    EXPECT_EQ((u32)shadow->oam.x, 90 + right[i]);
                EXPECT((s32)gSprites[pos].oam.y - 32 + top[i] >= 0);
            }
        }
        gAnimScriptActive = TRUE;
        BuildBattlerOamBuffer();
        EXPECT_EQ((u32)gSprites[5].oam.x, 90);
        gAnimScriptActive = FALSE;
    }
    SetBattlerShadowSpriteCallback(3, SPECIES_FEEBAS);
    EXPECT_EQ(gSprites[7].y2, 0);
    gBattleTypeFlags = flags;
    gMain.inBattle = wasInBattle;
    EndHoverTest();
}

TEST("Kleen motion - Darkrai glows every 400 idle ticks without changing either palette buffer")  /* DARKRAI_PULSE IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    volatile u16 *pltt = (volatile u16 *)PLTT;
    u32 tick, pos;
    bool32 disabled = gPaletteFade.bufferTransferDisabled;
    // Kleen | This test drives palette transfers explicitly. An earlier
    // menu's VBlank callback can consume the one-frame glow before we
    // sample it when the two tests share a runner.
    IntrCallback savedVBlank = gMain.vblankCallback;
    SetVBlankCallback(NULL);
    BeginHoverTest();
    gPaletteFade.bufferTransferDisabled = FALSE;
    for (pos = 0; pos < MAX_BATTLERS_COUNT; pos++)
    {
        LoadUnovaBattler(pos, pos < 2 ? SPECIES_DARKRAI : SPECIES_GLAMEOW);
        gSprites[pos].oam.paletteNum = 2 + pos;
        FillPalette(RGB(16, 24, 8), OBJ_PLTT_ID(2 + pos), 32);
    }
    // Kleen | Sample physical OBJ colors after the normal VBlank copy.
    for (tick = 1; tick <= 864; ++tick)
    {
        BuildBattlerOamBuffer();
        if (tick >= 399 && (tick <= 529 || tick >= 799))
        {
            u32 step = tick % 400;
            u32 scale = step <= 128 ? 16 - Sin(step, 16) : 16;
            u32 color = RGB(scale, (24 * scale) >> 4, (8 * scale) >> 4);
            TransferPlttBuffer();
            for (pos = 0; pos < MAX_BATTLERS_COUNT; pos++)
            {
                u32 offset = OBJ_PLTT_ID(2 + pos) + 10;
                EXPECT_EQ(pltt[offset], pos < 2 ? color : RGB(16, 24, 8));
                EXPECT_EQ(gPlttBufferFaded[offset], RGB(16, 24, 8));
                EXPECT_EQ(gPlttBufferUnfaded[offset], RGB(16, 24, 8));
            }
        }
    }
    gAnimScriptActive = TRUE;
    BuildBattlerOamBuffer();
    TransferPlttBuffer();
    EXPECT_EQ(pltt[OBJ_PLTT_ID(2) + 10], RGB(16, 24, 8));
    EXPECT_EQ((u32)gMonSpritesGfxPtr->motion[1].glowClock, 1);
    gAnimScriptActive = FALSE;
    LoadUnovaBattler(1, SPECIES_FEEBAS);
    EXPECT_EQ((u32)gMonSpritesGfxPtr->motion[1].glowClock, 0);
    gMonSpritesGfxPtr->motion[0].glowClock = 464;
    BuildMenuMonOamBuffer(NULL, NULL, &gMonSpritesGfxPtr->motion[0], &gSprites[0]);
    TransferPlttBuffer();
    EXPECT_EQ(pltt[OBJ_PLTT_ID(2) + 10], 0);
    TransferPlttBuffer();
    EXPECT_EQ(pltt[OBJ_PLTT_ID(2) + 10], RGB(16, 24, 8));
    gPaletteFade.bufferTransferDisabled = disabled;
    EndHoverTest();
    SetVBlankCallback(savedVBlank);
}

TEST("Kleen motion - the far left backsprite keeps its full wing or bell on screen")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    static const u16 species[] = {SPECIES_COMBEE, SPECIES_BRONZONG, SPECIES_VENOMOTH};
    u32 i, tick;
    BeginHoverTest();
    gAbsentBattlerFlags = 0xE;
    for (i = 0; i < ARRAY_COUNT(species); ++i)
    {
        LoadUnovaBattler(0, species[i]);
        gSprites[0].x = 32;
        gSprites[0].y = 80;
        for (tick = 0; tick < 96; ++tick)
        {
            BuildBattlerOamBuffer();
            EXPECT(gSprites[0].oam.x >= (i == 2 ? 29 : 32));
            EXPECT(gSprites[0].oam.x <= (i == 2 ? 37 : 44));
            EXPECT_EQ(gSprites[0].x2, 0);
            EXPECT_EQ(gSprites[0].y2, 0);
            if (tick == 0)
            {
                EXPECT_EQ((u32)gSprites[0].oam.x, 32);
                EXPECT_EQ((u32)gSprites[0].oam.y, 80);
            }
            if (tick == 48 && i != 2)
                EXPECT_EQ((u32)gSprites[0].oam.x, 44);
        }
    }
    gAbsentBattlerFlags = 0;
    EndHoverTest();
}

TEST("Kleen motion - Beedrill flies a full eight from the left wingtip only at the screen edge")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    static const u8 startX[] = {72, 32, 90};
    static const u8 slot[] = {0, 0, 2};
    static const u8 quarterX[][4] = {{72, 67, 72, 77}, {32, 37, 42, 37}, {90, 85, 90, 95}};
    u32 i, tick;
    BeginHoverTest();
    for (i = 0; i < ARRAY_COUNT(slot); ++i)
    {
        u32 pos = slot[i];
        struct Sprite *sprite = &gSprites[pos];
        gBattlersCount = i == 0 ? 2 : MAX_BATTLERS_COUNT;
        gAbsentBattlerFlags = ((1u << gBattlersCount) - 1) & ~(1u << pos);
        LoadUnovaBattler(pos, SPECIES_BEEDRILL);
        sprite->x = startX[i];
        sprite->y = 80;
        EXPECT_EQ((u32)gMonSpritesGfxPtr->idle[pos].ticks, 5);
        for (tick = 0; tick <= 108; ++tick)
        {
            BuildBattlerOamBuffer();
            EXPECT(sprite->oam.x >= 32);
            if (tick % 24 == 0)
                EXPECT_EQ((u32)sprite->oam.x, quarterX[i][tick / 24 % 4]);
            if (tick % 24 == 12)
                EXPECT_EQ((u32)sprite->oam.y, ((tick / 24 + (i == 1)) & 1) ? 82 : 78);
            EXPECT_EQ(sprite->x2, 0);
            EXPECT_EQ(sprite->y2, 0);
        }
        // Kleen | Hand back the actual coordinates and restart at rest.
        gAnimScriptActive = TRUE;
        BuildBattlerOamBuffer();
        EXPECT_EQ((u32)sprite->oam.x, startX[i]);
        EXPECT_EQ((u32)sprite->oam.y, 80);
        gAnimScriptActive = FALSE;
        BuildBattlerOamBuffer();
        EXPECT_EQ((u32)sprite->oam.x, startX[i]);
        EXPECT_EQ((u32)sprite->oam.y, 80);
    }
    gAbsentBattlerFlags = 0;
    EndHoverTest();
}

// Kleen | Play through the battle copy queue. Simultaneous requests can
// wait one tick, so check the order of the actual tile changes per slot.
static void CheckEntryPoseLoops(const u16 *species, u32 count)
{
    static const u8 order[2][6] = {{1, 2, 3, 2, 1, 0}, {2, 3, 1, 3, 2, 0}};
    u32 n, pos, tick, i, j;
    u32 flags = gBattleTypeFlags;

    BeginHoverTest();
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    for (n = 0; n < count; ++n)
    {
        u8 changes[MAX_BATTLERS_COUNT] = {0};
        u8 last[MAX_BATTLERS_COUNT] = {0};
        const struct SpeciesInfo *info = &gSpeciesInfo[species[n]];
        for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
        {
            const u32 *base = pos & BIT_SIDE ? info->frontPic : info->backPic;
            u8 *slot = gMonSpritesGfxPtr->sprites.byte[pos];
            LoadUnovaBattler(pos, species[n]);
            LZ77UnCompWram(base, gDecompressionBuffer);
            EXPECT_EQ(memcmp(slot, gDecompressionBuffer, GetDecompressedDataSize(base)), 0);
            for (i = 1; i < BATTLER_PIC_FRAMES; ++i)
                for (j = 0; j < i; ++j)
                    EXPECT(memcmp(slot + i * MON_PIC_SIZE, slot + j * MON_PIC_SIZE, MON_PIC_SIZE) != 0);
        }
        for (tick = 0; tick < 100; ++tick)
        {
            UnovaIdleTick();
            for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
            {
                u32 frame = gMonSpritesGfxPtr->idle[pos].frame;
                const u8 *tiles = gMonSpritesGfxPtr->sprites.byte[pos];
                if (frame == last[pos] || changes[pos] == ARRAY_COUNT(order[0]))
                    continue;
                EXPECT_EQ(frame, order[pos & BIT_SIDE][changes[pos]]);
                EXPECT_EQ(memcmp((u8 *)OBJ_VRAM1 + pos * MON_PIC_SIZE,
                                 tiles + frame * MON_PIC_SIZE, MON_PIC_SIZE), 0);
                last[pos] = frame;
                ++changes[pos];
            }
        }
        for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
            EXPECT_EQ(changes[pos], ARRAY_COUNT(order[0]));
    }
    EndHoverTest();
    gBattleTypeFlags = flags;
}

TEST("Kleen Unova idle - ten base forms show both original fronts and return to rest")  /* IDLE_PLAYBACK */
{
    static const u16 species[] = {
        SPECIES_MIENSHAO, SPECIES_CRYOGONAL, SPECIES_GALVANTULA, SPECIES_ALOMOMOLA,
        SPECIES_JELLICENT, SPECIES_ESCAVALIER, SPECIES_SAWSBUCK_SPRING,
        SPECIES_REUNICLUS, SPECIES_GOTHITELLE, SPECIES_ZOROARK,
    };
    CheckEntryPoseLoops(species, ARRAY_COUNT(species));
}

static const u16 sHoennIdles[] = {
    SPECIES_MIGHTYENA, SPECIES_LINOONE, SPECIES_LUDICOLO,
    SPECIES_SHIFTRY, SPECIES_PELIPPER, SPECIES_GARDEVOIR,
};

TEST("Kleen Hoenn idle - two entry poses and two transitions in all four battler slots")  /* IDLE_PLAYBACK */
{
    CheckEntryPoseLoops(sHoennIdles, ARRAY_COUNT(sHoennIdles));
}

// Kleen | Sample the displayed Y at every phase, including the first
// frame back after a move. A visible cut must reach the command window.
TEST("Kleen Hoenn idle - cropped backs, wing clearance and controller handoff")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    static const u8 backBottom[] = {60, 51, 57, 54, 57, 57};
    u32 flags = gBattleTypeFlags;
    bool32 wasInBattle = gMain.inBattle;
    u32 n, pos, tick, count;

    BeginHoverTest();
    gMain.inBattle = TRUE;
    EXPECT_EQ(ARRAY_COUNT(sHoennIdles), ARRAY_COUNT(backBottom));
    // Kleen | The player may send out using the default offset before
    // the animated sheet is available for the automatic padding check.
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    EXPECT_EQ(GetBattlerSpriteFinal_Y(0, SPECIES_PELIPPER, FALSE), 89);
    EXPECT_EQ(GetBattlerSpriteFinal_Y(0, SPECIES_GARDEVOIR, FALSE), 89);
    for (count = 2; count <= MAX_BATTLERS_COUNT; count += 2)
    {
        gBattlersCount = count;
        gBattleTypeFlags = count == 2 ? 0 : BATTLE_TYPE_DOUBLE;
        for (n = 0; n < ARRAY_COUNT(sHoennIdles); ++n)
        {
            for (pos = 0; pos < count; ++pos)
            {
                LoadUnovaBattler(pos, sHoennIdles[n]);
                gSprites[pos].x = GetBattlerSpriteCoord(pos, BATTLER_COORD_X);
                gSprites[pos].y = GetBattlerSpriteFinal_Y(pos, sHoennIdles[n], FALSE);
                gSprites[pos].centerToCornerVecY = -32;
            }
            for (tick = 0; tick < 96; ++tick)
            {
                UpdateBattlerIdles();
                BuildBattlerOamBuffer();
                ProcessSpriteCopyRequests();
                for (pos = 0; pos < count; ++pos)
                {
                    if (sHoennIdles[n] == SPECIES_GARDEVOIR && (tick == 0 || tick == 48))
                        EXPECT_EQ((u32)gSprites[pos].oam.y, gSprites[pos].y - 32 - (tick == 48 ? 3 : 0));
                    if (pos & BIT_SIDE)
                        EXPECT(gSprites[pos].oam.y < DISPLAY_HEIGHT);
                    else
                        EXPECT(gSprites[pos].oam.y + backBottom[n] >= 111);
                }
            }
            gBattleControllerExecFlags = 1;
            gBattleResources->bufferA[0][0] = CONTROLLER_MOVEANIMATION;
            UnovaIdleTick();
            for (pos = 0; pos < count; ++pos)
                EXPECT_EQ((u32)gMonSpritesGfxPtr->idle[pos].frame, 0);
            gBattleControllerExecFlags = 0;
            // The first copy for each slot must survive the shared queue.
            for (pos = 0; pos < count; ++pos)
                gMonSpritesGfxPtr->idle[pos].delay = 1;
            for (tick = 0; tick < count; ++tick)
                UnovaIdleTick();
            for (pos = 0; pos < count; ++pos)
                EXPECT_EQ((u32)gMonSpritesGfxPtr->idle[pos].frame, (pos & BIT_SIDE) ? 2 : 1);
        }
    }

    // A replacement with separate female art must discard the previous
    // motion and must never decode a delta against the wrong base.
    for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
    {
        u32 species = pos < 2 ? SPECIES_LUDICOLO : SPECIES_SHIFTRY;
        const struct SpeciesInfo *info = &gSpeciesInfo[species];
        const u32 *base = pos & BIT_SIDE ? info->frontPicFemale : info->backPicFemale;
        if (base)
        {
            LoadUnovaBattler(pos, SPECIES_PELIPPER);
            LZ77UnCompWram(base, gMonSpritesGfxPtr->sprites.byte[pos]);
            TestLoadBattlerIdle(pos, species, MON_FEMALE);
            EXPECT(!gMonSpritesGfxPtr->idle[pos].enabled);
            EXPECT_EQ((u32)gMonSpritesGfxPtr->motion[pos].path, IDLE_STILL);
        }
    }
    EndHoverTest();
    gBattleTypeFlags = flags;
    gMain.inBattle = wasInBattle;
}

static const u16 sFossilBatch[] = {
    SPECIES_AMAURA, SPECIES_AURORUS, SPECIES_AGGRON,
    SPECIES_ARMALDO, SPECIES_ARCHEOPS, SPECIES_ANORITH,
};

TEST("Kleen fossil idle - both entry poses and two transitions in every slot")  /* IDLE_PLAYBACK */
{
    CheckEntryPoseLoops(sFossilBatch, ARRAY_COUNT(sFossilBatch));
}

TEST("Kleen fossil idle - command border and hover through a move interruption")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    // Kleen | Use the shortest back in each set. Anorith's tail ends
    // two rows higher in the middle of its original animation.
    static const u8 bottom[] = {60, 63, 58, 63, 51, 48};
    u32 flags = gBattleTypeFlags;
    bool32 wasInBattle = gMain.inBattle;
    u32 n, pos, tick, count;

    BeginHoverTest();
    gMain.inBattle = TRUE;
    EXPECT_EQ(ARRAY_COUNT(sFossilBatch), ARRAY_COUNT(bottom));
    for (count = 2; count <= MAX_BATTLERS_COUNT; count += 2)
    {
        gBattlersCount = count;
        gBattleTypeFlags = count == 2 ? 0 : BATTLE_TYPE_DOUBLE;
        for (n = 0; n < ARRAY_COUNT(sFossilBatch); ++n)
        {
            u32 species = sFossilBatch[n];
            bool32 airborne = species == SPECIES_ARCHEOPS || species == SPECIES_ANORITH;
            for (pos = 0; pos < count; ++pos)
            {
                LoadUnovaBattler(pos, species);
                gSprites[pos].x = GetBattlerSpriteCoord(pos, BATTLER_COORD_X);
                gSprites[pos].y = GetBattlerSpriteFinal_Y(pos, species, FALSE);
                gSprites[pos].centerToCornerVecY = -32;
            }
            for (tick = 0; tick < 96; ++tick)
            {
                UpdateBattlerIdles();
                BuildBattlerOamBuffer();
                ProcessSpriteCopyRequests();
                for (pos = 0; pos < count; ++pos)
                {
                    u32 y = gSprites[pos].oam.y;
                    if (tick == 0 || tick == 48)
                        EXPECT_EQ(y, gSprites[pos].y - 32 - (airborne && tick == 48 ? 3 : 0));
                    if (pos & BIT_SIDE)
                        EXPECT(y < DISPLAY_HEIGHT);
                    else
                        EXPECT(y + bottom[n] >= 111);
                }
            }
            gBattleControllerExecFlags = 1;
            gBattleResources->bufferA[0][0] = CONTROLLER_MOVEANIMATION;
            UnovaIdleTick();
            for (pos = 0; pos < count; ++pos)
                EXPECT_EQ((u32)gMonSpritesGfxPtr->idle[pos].frame, 0);
            gBattleControllerExecFlags = 0;
            for (pos = 0; pos < count; ++pos)
                gMonSpritesGfxPtr->idle[pos].delay = 1;
            for (tick = 0; tick < count; ++tick)
                UnovaIdleTick();
            for (pos = 0; pos < count; ++pos)
                EXPECT_EQ((u32)gMonSpritesGfxPtr->idle[pos].frame, (pos & BIT_SIDE) ? 2 : 1);
        }
    }
    EndHoverTest();
    gBattleTypeFlags = flags;
    gMain.inBattle = wasInBattle;
}
