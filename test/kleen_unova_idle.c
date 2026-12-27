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

static void CheckIdleCycle(u32 species, bool32 frontSweepMode, u32 frontTicks, bool32 backSweepMode, u32 backTicks, const u8 *finish, const u8 *holds)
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
        // Kleen | Use the live poses instead of embedding 74 additional sheets.
        // Entry bytes above and actual OBJ transfers below remain independent checks.
        for (u32 i = 0; i < BATTLER_PIC_FRAMES; ++i)
        {
            const u8 *pose = front && finish && i == 1 ? finish : slot + i * MON_PIC_SIZE;
            for (u32 j = 0; j < i; ++j)
            {
                const u8 *other = front && finish && j == 1 ? finish : slot + j * MON_PIC_SIZE;
                EXPECT(memcmp(pose, other, MON_PIC_SIZE) != 0);
            }
        }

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

static void CheckUnovaIdle(u32 species, bool32 frontSweepMode, u32 frontTicks, bool32 backSweepMode, u32 backTicks, const u8 *finish)
{
    CheckIdleCycle(species, frontSweepMode, frontTicks, backSweepMode, backTicks, finish, NULL);
}

TEST("Kleen Unova idle - Serperior entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    CheckUnovaIdle(SPECIES_SERPERIOR, TRUE, 10, TRUE, 10, NULL);
}

TEST("Kleen Unova idle - Emboar entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    CheckUnovaIdle(SPECIES_EMBOAR, FALSE, 12, FALSE, 12, NULL);
}

TEST("Kleen Unova idle - Samurott entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    CheckUnovaIdle(SPECIES_SAMUROTT, TRUE, 10, TRUE, 10, NULL);
}

TEST("Kleen Unova idle - Tornadus entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    CheckUnovaIdle(SPECIES_TORNADUS_INCARNATE, FALSE, 12, FALSE, 12, NULL);
}

TEST("Kleen Unova idle - Bisharp entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    CheckUnovaIdle(SPECIES_BISHARP, TRUE, 9, TRUE, 9, NULL);
}

TEST("Kleen Unova idle - Bouffalant entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/bouffalant/idle_finish.4bpp");
    CheckUnovaIdle(SPECIES_BOUFFALANT, TRUE, 11, TRUE, 11, finish);
}

TEST("Kleen Unova idle - Braviary entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    CheckUnovaIdle(SPECIES_BRAVIARY, TRUE, 6, FALSE, 10, NULL);
}

TEST("Kleen Unova idle - Mandibuzz entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    CheckUnovaIdle(SPECIES_MANDIBUZZ, TRUE, 10, TRUE, 10, NULL);
}

TEST("Kleen Unova idle - Heatmor entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    CheckUnovaIdle(SPECIES_HEATMOR, TRUE, 10, TRUE, 10, NULL);
}

TEST("Kleen Unova idle - Haxorus entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/haxorus/idle_finish.4bpp");
    CheckUnovaIdle(SPECIES_HAXORUS, TRUE, 10, TRUE, 10, finish);
}

TEST("Kleen Unova idle - Volcarona entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    CheckUnovaIdle(SPECIES_VOLCARONA, TRUE, 7, TRUE, 7, NULL);
}

TEST("Kleen idle - Darkrai entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/darkrai/idle_finish.4bpp");
    static const u8 holds[] = { 10, 9, 10, 9 };
    CheckIdleCycle(SPECIES_DARKRAI, FALSE, 0, FALSE, 9, finish, holds);
}

TEST("Kleen idle - Arceus entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/arceus/idle_finish.4bpp");
    static const u8 holds[] = { 18, 9, 10, 15, 10, 9 };
    CheckIdleCycle(SPECIES_ARCEUS, TRUE, 0, TRUE, 10, finish, holds);
}

TEST("Kleen idle - Druddigon entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/druddigon/idle_finish.4bpp");
    static const u8 holds[] = { 16, 9, 9, 13, 9, 10 };
    CheckIdleCycle(SPECIES_DRUDDIGON, TRUE, 0, TRUE, 10, finish, holds);
}

TEST("Kleen idle - Chandelure entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    CheckIdleCycle(SPECIES_CHANDELURE, FALSE, 8, FALSE, 8, NULL, NULL);
}

TEST("Kleen idle - Beartic entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/beartic/idle_finish.4bpp");
    static const u8 holds[] = { 17, 9, 9, 12, 10, 10 };
    CheckIdleCycle(SPECIES_BEARTIC, TRUE, 0, TRUE, 10, finish, holds);
}

TEST("Kleen idle - Golurk entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    CheckIdleCycle(SPECIES_GOLURK, TRUE, 10, TRUE, 10, NULL, NULL);
}

TEST("Kleen idle - Eelektross entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/eelektross/idle_finish.4bpp");
    static const u8 holds[] = { 15, 9, 9, 12, 9, 9 };
    CheckIdleCycle(SPECIES_EELEKTROSS, TRUE, 0, TRUE, 9, finish, holds);
}

TEST("Kleen idle - Ferrothorn entry, four positions and playback")  /* IDLE_PLAYBACK */
{
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/ferrothorn/idle_finish.4bpp");
    static const u8 holds[] = { 16, 10, 9, 13, 9, 10 };
    CheckIdleCycle(SPECIES_FERROTHORN, TRUE, 0, TRUE, 10, finish, holds);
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
    CheckIdleCycle(SPECIES_CYNDAQUIL, FALSE, 3, FALSE, 3, NULL, NULL);
    CheckIdleCycle(SPECIES_QUILAVA, FALSE, 3, FALSE, 3, NULL, NULL);
    CheckIdleCycle(SPECIES_SPIRITOMB, FALSE, 9, FALSE, 9, NULL, NULL);
    CheckIdleCycle(SPECIES_KLINKLANG, FALSE, 6, FALSE, 6, NULL, NULL);
    CheckIdleCycle(SPECIES_CLOYSTER, TRUE, 10, TRUE, 10, NULL, NULL);
    CheckIdleCycle(SPECIES_YANMA, FALSE, 7, TRUE, 4, NULL, NULL);
    EXPECT_EQ((u32)gSpeciesInfo[SPECIES_MURKROW].enemyMonElevation, 0);
}

// Kleen | A four-pose timing change must not enable movement on the wrong side.
TEST("Kleen motion - swimming cycles, Chimecho and the rapid Ninjask wingbeat")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    CheckIdleCycle(SPECIES_REMORAID, TRUE, 9, TRUE, 9, NULL, NULL);
    CheckIdleCycle(SPECIES_FEEBAS, TRUE, 10, TRUE, 10, NULL, NULL);
    CheckIdleCycle(SPECIES_CHIMECHO, TRUE, 7, TRUE, 7, NULL, NULL);
    CheckIdleCycle(SPECIES_NINJASK, FALSE, 3, FALSE, 3, NULL, NULL);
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
    CheckIdleCycle(SPECIES_COMBEE, TRUE, 3, TRUE, 3, NULL, NULL);
    CheckIdleCycle(SPECIES_GLAMEOW, TRUE, 9, TRUE, 7, NULL, NULL);
    CheckIdleCycle(SPECIES_FROSLASS, TRUE, 10, TRUE, 7, NULL, NULL);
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
                                  SPECIES_PELIPPER, SPECIES_GARDEVOIR, SPECIES_ARCHEOPS, SPECIES_ANORITH, SPECIES_FLYGON, SPECIES_METANG,
                                  SPECIES_MASQUERAIN, SPECIES_LATIAS, SPECIES_LATIOS, SPECIES_KYOGRE, SPECIES_MAGNEZONE,
                                  SPECIES_TOGEKISS, SPECIES_SWOOBAT,
                                  SPECIES_SIGILYPH, SPECIES_SHARPEDO, SPECIES_RAYQUAZA, SPECIES_PROBOPASS,
                                  SPECIES_YANMEGA, SPECIES_WAILMER, SPECIES_WAILORD, SPECIES_WHISCASH, SPECIES_VIKAVOLT,
                                  SPECIES_LANTURN, SPECIES_LEDYBA, SPECIES_AEGISLASH_SHIELD, SPECIES_AEGISLASH_BLADE};
    static const u8 top[] = {18, 10, 3, 0, 0, 2, 3, 2, 0, 0, 0, 1, 8, 2, 11, 0, 8, 0, 0, 7, 6, 0, 0, 0, 0, 4, 6, 14, 4, 8, 4, 7, 7, 0, 0};
    static const u8 bottom[] = {44, 47, 60, 63, 63, 60, 61, 62, 63, 61, 63, 63, 55, 62, 56, 59, 55, 63, 63, 59, 53, 59, 63, 63, 63, 60, 58, 53, 60, 54, 60, 55, 55, 63, 63};
    static const u8 lift[] = {10, 10, 8, 8, 4, 10, 16, 9, 3, 8, 3, 11, 4, 7, 6, 10, 12, 6, 4, 4, 14, 10, 7, 4, 6, 6, 6, 4, 4, 4, 8, 7, 6, 3, 3};
    static const u8 normal[] = {0, 0, 0, 1, 0, 0, 2, 0, 0, 1, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    static const u8 ground[] = {0, 0, 4, 9, 7, 8, 10, 6, 6, 9, 6, 10, 0, 7, 0, 8, 6, 8, 7, 2, 7, 8, 9, 7, 9, 1, 0, 0, 0, 0, 4, 0, 0, 6, 6};
    static const u8 drop[] = {3, 3, 3, 3, 4, 0, 0, 4, 5, 2, 5, 2, 4, 4, 4, 2, 2, 5, 4, 6, 2, 2, 4, 4, 5, 4, 4, 5, 5, 5, 4, 5, 4, 5, 5};
    static const u8 right[] = {6, 5, 5, 5, 0, 0, 3, 5, 0, 0, 0, 0, 0, 5, 0, 5, 5, 3, 0, 3, 6, 3, 5, 6, 0, 0, 5, 0, 0, 4, 3, 4, 3, 0, 0};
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
                const struct IdleSequence *sequence = gMonSpritesGfxPtr->idle[pos].sequence;
                // Kleen | A corrected idle finish leaves the second send-out pose in RAM.
                const u8 *display = frame == 1 && sequence && sequence->finish
                                  ? (const u8 *)sequence->finish : tiles + frame * MON_PIC_SIZE;
                // Kleen | Both hovering pairs revisit neutral as their hands
                // catch up with the body at the top of its hover.
                static const u8 arms[2][6] = {{1, 2, 1, 0, 3, 0}, {2, 3, 2, 0, 1, 0}};
                const u8 *expected = (species[n] == SPECIES_HOOPA_UNBOUND || species[n] == SPECIES_MEWTWO)
                                   ? arms[pos & BIT_SIDE] : order[pos & BIT_SIDE];
                EXPECT_EQ(frame, expected[changes[pos]]);
                EXPECT_EQ(memcmp((u8 *)OBJ_VRAM1 + pos * MON_PIC_SIZE,
                                 display, MON_PIC_SIZE), 0);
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

static const u16 sFlygonBatch[] = {
    SPECIES_FLYGON, SPECIES_AVALUGG, SPECIES_BINACLE, SPECIES_BARBARACLE,
    SPECIES_SALAMENCE, SPECIES_GIGALITH, SPECIES_CAMERUPT,
};

TEST("Kleen Flygon batch - both entry poses and two transitions in every slot")  /* IDLE_PLAYBACK */
{
    CheckEntryPoseLoops(sFlygonBatch, ARRAY_COUNT(sFlygonBatch));
}

TEST("Kleen Flygon batch - figure eight, command border and move interruption")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    // Kleen | Use the shortest back in each loop. The pose and flight
    // clocks can bring its bottom row to the top of the path together.
    static const u8 bottom[] = {60, 51, 58, 63, 59, 61, 50};
    u32 flags = gBattleTypeFlags;
    u8 playerCount = gPlayerPartyCount, enemyCount = gEnemyPartyCount;
    bool32 wasInBattle = gMain.inBattle;
    u32 n, pos, tick, count;

    BeginHoverTest();
    gMain.inBattle = TRUE;
    EXPECT_EQ(ARRAY_COUNT(sFlygonBatch), ARRAY_COUNT(bottom));
    for (count = 2; count <= MAX_BATTLERS_COUNT; count += 2)
    {
        // Kleen | WhichBattleCoords uses the singles layout for a lone party
        // member even in doubles. A previous test may have left either count at one.
        gPlayerPartyCount = gEnemyPartyCount = count / 2;
        gBattlersCount = count;
        gBattleTypeFlags = count == 2 ? 0 : BATTLE_TYPE_DOUBLE;
        for (n = 0; n < ARRAY_COUNT(sFlygonBatch); ++n)
        {
            u32 species = sFlygonBatch[n];
            for (pos = 0; pos < count; ++pos)
            {
                LoadUnovaBattler(pos, species);
                gSprites[pos].x = GetBattlerSpriteCoord(pos, BATTLER_COORD_X);
                gSprites[pos].y = GetBattlerSpriteFinal_Y(pos, species, FALSE);
                gSprites[pos].centerToCornerVecX = -32;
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
                        EXPECT_EQ(y, gSprites[pos].y - 32);
                    if (species == SPECIES_FLYGON && count == 4 && pos == 0)
                    {
                        // Kleen | Start at the left tip so the full wing clears the screen.
                        EXPECT(gSprites[pos].oam.x <= 10);
                        if (tick == 0 || tick == 48)
                            EXPECT_EQ((u32)gSprites[pos].oam.x, tick == 0 ? 0 : 10);
                    }
                    if (pos & BIT_SIDE)
                    {
                        // Kleen | OAM wraps -1 to 255. Flygon has two clear rows above its wing.
                        u32 top = species == SPECIES_FLYGON ? 2 : 0;
                        EXPECT(((y + top) & 0xFF) < DISPLAY_HEIGHT);
                    }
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
    gPlayerPartyCount = playerCount;
    gEnemyPartyCount = enemyCount;
    gBattleTypeFlags = flags;
    gMain.inBattle = wasInBattle;
}

static const u16 sRegiBatch[] = {
    SPECIES_REGIROCK, SPECIES_REGISTEEL, SPECIES_REGICE, SPECIES_REGIGIGAS,
    SPECIES_ABOMASNOW, SPECIES_BASTIODON, SPECIES_METAGROSS, SPECIES_METANG,
};

TEST("Kleen Regi batch - both entry poses and two transitions in every slot")  /* IDLE_PLAYBACK */
{
    CheckEntryPoseLoops(sRegiBatch, ARRAY_COUNT(sRegiBatch));
}

TEST("Kleen Regi batch - hover, command border and move interruption")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    // Kleen | Use the shortest back in each loop. The pose and flight
    // clocks can bring its bottom row to the top of the path together.
    static const u8 bottom[] = {53, 52, 52, 50, 59, 56, 57, 50};
    u32 flags = gBattleTypeFlags;
    bool32 wasInBattle = gMain.inBattle;
    u32 n, pos, tick, count;

    BeginHoverTest();
    gMain.inBattle = TRUE;
    EXPECT_EQ(ARRAY_COUNT(sRegiBatch), ARRAY_COUNT(bottom));
    for (count = 2; count <= MAX_BATTLERS_COUNT; count += 2)
    {
        gBattlersCount = count;
        gBattleTypeFlags = count == 2 ? 0 : BATTLE_TYPE_DOUBLE;
        for (n = 0; n < ARRAY_COUNT(sRegiBatch); ++n)
        {
            u32 species = sRegiBatch[n];
            for (pos = 0; pos < count; ++pos)
            {
                LoadUnovaBattler(pos, species);
                gSprites[pos].x = GetBattlerSpriteCoord(pos, BATTLER_COORD_X);
                gSprites[pos].y = GetBattlerSpriteFinal_Y(pos, species, FALSE);
                gSprites[pos].centerToCornerVecX = -32;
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
                    {
                        u32 rise = species == SPECIES_METANG && tick == 48 ? 3 : 0;
                        EXPECT_EQ(y, gSprites[pos].y - 32 - rise);
                    }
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

static const u16 sPalkiaBatch[] = {
    SPECIES_PALKIA, SPECIES_DIALGA, SPECIES_LUXRAY, SPECIES_HEATRAN,
    SPECIES_HIPPOWDON, SPECIES_HUNTAIL, SPECIES_INFERNAPE,
};

TEST("Kleen Palkia batch - both entry poses and two transitions in every slot")  /* IDLE_PLAYBACK */
{
    CheckEntryPoseLoops(sPalkiaBatch, ARRAY_COUNT(sPalkiaBatch));
}

TEST("Kleen Palkia batch - command border and move interruption")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    // Kleen | The cropped backs must reach the command window in both player positions.
    static const u8 bottom[] = {57, 63, 63, 50, 57, 59, 63};
    u32 flags = gBattleTypeFlags;
    u8 playerCount = gPlayerPartyCount, enemyCount = gEnemyPartyCount;
    bool32 wasInBattle = gMain.inBattle;
    u32 n, pos, tick, count;

    BeginHoverTest();
    gMain.inBattle = TRUE;
    EXPECT_EQ(ARRAY_COUNT(sPalkiaBatch), ARRAY_COUNT(bottom));
    for (count = 2; count <= MAX_BATTLERS_COUNT; count += 2)
    {
        // Kleen | WhichBattleCoords uses the singles layout for a lone party
        // member even in doubles. A previous test may have left either count at one.
        gPlayerPartyCount = gEnemyPartyCount = count / 2;
        gBattlersCount = count;
        gBattleTypeFlags = count == 2 ? 0 : BATTLE_TYPE_DOUBLE;
        for (n = 0; n < ARRAY_COUNT(sPalkiaBatch); ++n)
        {
            u32 species = sPalkiaBatch[n];
            for (pos = 0; pos < count; ++pos)
            {
                LoadUnovaBattler(pos, species);
                gSprites[pos].x = GetBattlerSpriteCoord(pos, BATTLER_COORD_X);
                gSprites[pos].y = GetBattlerSpriteFinal_Y(pos, species, FALSE);
                gSprites[pos].centerToCornerVecX = -32;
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
                    EXPECT_EQ(y, gSprites[pos].y - 32);
                    if (pos & BIT_SIDE)
                    {
                        EXPECT(y < DISPLAY_HEIGHT);
                        // Kleen | The singles HP box starts at y = 74 over Huntail's lower fin.
                        if (count == 2 && species == SPECIES_HUNTAIL)
                            EXPECT(y + MON_PIC_HEIGHT - 1 < 74);
                    }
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
    gPlayerPartyCount = playerCount;
    gEnemyPartyCount = enemyCount;
    gBattleTypeFlags = flags;
    gMain.inBattle = wasInBattle;
}

static const u16 sMedichamBatch[] = {
    SPECIES_MEDICHAM, SPECIES_MASQUERAIN, SPECIES_MANECTRIC, SPECIES_LATIAS, SPECIES_LATIOS,
    SPECIES_KYOGRE, SPECIES_GROUDON, SPECIES_MAMOSWINE, SPECIES_MAGNEZONE, SPECIES_MAGMORTAR,
};

TEST("Kleen Medicham batch - all four poses in every slot")  /* IDLE_PLAYBACK */
{
    CheckEntryPoseLoops(sMedichamBatch, ARRAY_COUNT(sMedichamBatch));
}

TEST("Kleen Medicham batch - command border and move interruption")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    // Kleen | The cropped backs must reach the command window in both player positions.
    static const u8 bottom[] = {63, 57, 63, 63, 63, 45, 55, 57, 51, 57};
    static const u8 topToFoot[] = {63, 59, 61, 55, 63, 63, 63, 59, 59, 63};
    u32 flags = gBattleTypeFlags;
    u8 playerCount = gPlayerPartyCount, enemyCount = gEnemyPartyCount;
    bool32 wasInBattle = gMain.inBattle;
    u32 n, pos, tick, count;

    BeginHoverTest();
    gMain.inBattle = TRUE;
    EXPECT_EQ(ARRAY_COUNT(sMedichamBatch), ARRAY_COUNT(bottom));
    for (count = 2; count <= MAX_BATTLERS_COUNT; count += 2)
    {
        // Kleen | WhichBattleCoords uses the singles layout for a lone party
        // member even in doubles. A previous test may have left either count at one.
        gPlayerPartyCount = gEnemyPartyCount = count / 2;
        gBattlersCount = count;
        gBattleTypeFlags = count == 2 ? 0 : BATTLE_TYPE_DOUBLE;
        for (n = 0; n < ARRAY_COUNT(sMedichamBatch); ++n)
        {
            u32 species = sMedichamBatch[n];
            for (pos = 0; pos < count; ++pos)
            {
                LoadUnovaBattler(pos, species);
                gSprites[pos].x = GetBattlerSpriteCoord(pos, BATTLER_COORD_X);
                gSprites[pos].y = GetBattlerSpriteFinal_Y(pos, species, FALSE);
                gSprites[pos].centerToCornerVecX = -32;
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
                    if (pos & BIT_SIDE)
                    {
                        // Kleen | The upper double slot and the singles HP box
                        // are the two limits for a fully spread wing or fin.
                        EXPECT(y < DISPLAY_HEIGHT);
                        if (count == 2)
                            EXPECT(y + topToFoot[n] < 74);
                    }
                    else
                    {
                        EXPECT_EQ(y, gSprites[pos].y - 32);
                        EXPECT(y + bottom[n] >= 111);
                    }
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
    gPlayerPartyCount = playerCount;
    gEnemyPartyCount = enemyCount;
    gBattleTypeFlags = flags;
    gMain.inBattle = wasInBattle;
}

static const u16 sTropiusBatch[] = {
    SPECIES_TROPIUS, SPECIES_TORTERRA, SPECIES_TOGEKISS, SPECIES_THROH,
    SPECIES_TANGROWTH, SPECIES_SWOOBAT, SPECIES_SUICUNE,
};

TEST("Kleen Tropius batch - all four poses in every slot")  /* IDLE_PLAYBACK */
{
    static const u16 paired[] = {SPECIES_TOGEKISS, SPECIES_THROH, SPECIES_TANGROWTH, SPECIES_SWOOBAT};
    CheckEntryPoseLoops(paired, ARRAY_COUNT(paired));
}

TEST("Kleen Tropius batch - command border and move interruption")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    // Kleen | The cropped backs must reach the command window in both player positions.
    static const u8 bottom[] = {63, 59, 53, 54, 57, 56, 60};
    static const u8 topToFoot[] = {63, 63, 53, 53, 61, 59, 60};
    u32 flags = gBattleTypeFlags;
    u8 playerCount = gPlayerPartyCount, enemyCount = gEnemyPartyCount;
    bool32 wasInBattle = gMain.inBattle;
    u32 n, pos, tick, count;

    BeginHoverTest();
    gMain.inBattle = TRUE;
    EXPECT_EQ(ARRAY_COUNT(sTropiusBatch), ARRAY_COUNT(bottom));
    EXPECT_EQ(ARRAY_COUNT(sTropiusBatch), ARRAY_COUNT(topToFoot));
    for (count = 2; count <= MAX_BATTLERS_COUNT; count += 2)
    {
        // Kleen | WhichBattleCoords uses the singles layout for a lone party
        // member even in doubles. A previous test may have left either count at one.
        gPlayerPartyCount = gEnemyPartyCount = count / 2;
        gBattlersCount = count;
        gBattleTypeFlags = count == 2 ? 0 : BATTLE_TYPE_DOUBLE;
        for (n = 0; n < ARRAY_COUNT(sTropiusBatch); ++n)
        {
            u32 species = sTropiusBatch[n];
            for (pos = 0; pos < count; ++pos)
            {
                LoadUnovaBattler(pos, species);
                gSprites[pos].x = GetBattlerSpriteCoord(pos, BATTLER_COORD_X);
                gSprites[pos].y = GetBattlerSpriteFinal_Y(pos, species, FALSE);
                gSprites[pos].centerToCornerVecX = -32;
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
                    if (pos & BIT_SIDE)
                    {
                        // Kleen | The upper double slot and the singles HP box
                        // are the two limits for a fully spread wing or fin.
                        EXPECT(y < DISPLAY_HEIGHT);
                        if (count == 2)
                            EXPECT(y + topToFoot[n] < 74);
                    }
                    else
                    {
                        EXPECT_EQ(y, gSprites[pos].y - 32);
                        EXPECT(y + bottom[n] >= 111);
                    }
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
    gPlayerPartyCount = playerCount;
    gEnemyPartyCount = enemyCount;
    gBattleTypeFlags = flags;
    gMain.inBattle = wasInBattle;
}

TEST("Kleen Tropius batch - Tropius stance and unchanged entry")  /* IDLE_PLAYBACK */
{
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/tropius/idle_finish.4bpp");
    static const u8 holds[] = { 25, 8, 7, 14, 7, 9 };
    CheckIdleCycle(SPECIES_TROPIUS, TRUE, 0, TRUE, 9, finish, holds);
}

TEST("Kleen Tropius batch - Torterra stance and unchanged entry")  /* IDLE_PLAYBACK */
{
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/torterra/idle_finish.4bpp");
    static const u8 holds[] = { 29, 8, 7, 18, 8, 9 };
    CheckIdleCycle(SPECIES_TORTERRA, TRUE, 0, TRUE, 10, finish, holds);
}

TEST("Kleen Tropius batch - Suicune wind loop and unchanged entry")  /* IDLE_PLAYBACK */
{
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/suicune/idle_finish.4bpp");
    static const u8 holds[] = { 8, 8, 8, 8 };
    CheckIdleCycle(SPECIES_SUICUNE, FALSE, 0, FALSE, 8, finish, holds);
}

static const u16 sSimisageBatch[] = {
    SPECIES_SIMISAGE, SPECIES_SIGILYPH, SPECIES_SHARPEDO, SPECIES_SEVIPER, SPECIES_SEISMITOAD,
    SPECIES_KROOKODILE, SPECIES_RHYPERIOR, SPECIES_RAYQUAZA, SPECIES_RAMPARDOS, SPECIES_PROBOPASS,
};

TEST("Kleen Simisage batch - all four poses in every slot")  /* IDLE_PLAYBACK */
{
    static const u16 paired[] = {
        SPECIES_SIGILYPH, SPECIES_SHARPEDO, SPECIES_SEVIPER, SPECIES_SEISMITOAD,
        SPECIES_KROOKODILE, SPECIES_RHYPERIOR, SPECIES_RAYQUAZA, SPECIES_PROBOPASS,
    };
    CheckEntryPoseLoops(paired, ARRAY_COUNT(paired));
}

// Kleen | The drawings can change independently of the motion path. Read
// the four current 4bpp poses, including the idle-only replacement for pose 2.
// Each 8 x 8 tile stores one row in a 32-bit word. Zero is transparent.
static void MeasureIdleRows(u32 pos, s32 *first, s32 *last)
{
    const struct BattlerIdle *idle = &gMonSpritesGfxPtr->idle[pos];
    const u32 *slot = gMonSpritesGfxPtr->sprites.ptr[pos];
    u32 frame, row, tile;
    bool32 front = pos & BIT_SIDE;

    *first = MON_PIC_HEIGHT;
    *last = front ? -1 : MON_PIC_HEIGHT;
    for (frame = 0; frame < BATTLER_PIC_FRAMES; ++frame)
    {
        const u32 *pose = slot + frame * (MON_PIC_SIZE / sizeof(u32));
        s32 bottom = -1;
        if (frame == 1 && idle->sequence && idle->sequence->finish)
            pose = idle->sequence->finish;
        for (row = 0; row < MON_PIC_HEIGHT; ++row)
        {
            for (tile = 0; tile < MON_PIC_WIDTH / 8; ++tile)
            {
                if (pose[(row / 8) * MON_PIC_WIDTH + tile * 8 + row % 8])
                {
                    if ((s32)row < *first)
                        *first = row;
                    bottom = row;
                    break;
                }
            }
        }
        EXPECT(bottom >= 0);
        // The tallest front must clear the UI even if a copy is delayed.
        // The shortest back must still reach the command window at its apex.
        if (front ? bottom > *last : bottom < *last)
            *last = bottom;
    }
}

static void CheckIdlePlacementAndPause(const u16 *speciesList, u32 size)
{
    u32 flags = gBattleTypeFlags;
    u8 playerCount = gPlayerPartyCount, enemyCount = gEnemyPartyCount;
    bool32 wasInBattle = gMain.inBattle;
    u32 n, pos, tick, count;

    BeginHoverTest();
    gMain.inBattle = TRUE;
    for (count = 2; count <= MAX_BATTLERS_COUNT; count += 2)
    {
        // Kleen | WhichBattleCoords uses the singles layout for a lone party
        // member even in doubles. A previous test may have left either count at one.
        gPlayerPartyCount = gEnemyPartyCount = count / 2;
        gBattlersCount = count;
        gBattleTypeFlags = count == 2 ? 0 : BATTLE_TYPE_DOUBLE;
        for (n = 0; n < size; ++n)
        {
            u32 species = speciesList[n];
            s32 unused, bottom, firstRow, topToFoot;
            for (pos = 0; pos < count; ++pos)
            {
                LoadUnovaBattler(pos, species);
                gSprites[pos].x = GetBattlerSpriteCoord(pos, BATTLER_COORD_X);
                gSprites[pos].y = GetBattlerSpriteFinal_Y(pos, species, FALSE);
                gSprites[pos].centerToCornerVecX = -32;
                gSprites[pos].centerToCornerVecY = -32;
            }
            // The partner slots load the same artwork with different coordinates.
            MeasureIdleRows(0, &unused, &bottom);
            MeasureIdleRows(1, &firstRow, &topToFoot);
            for (tick = 0; tick < 96; ++tick)
            {
                UpdateBattlerIdles();
                BuildBattlerOamBuffer();
                ProcessSpriteCopyRequests();
                for (pos = 0; pos < count; ++pos)
                {
                    s32 y = gSprites[pos].oam.y;
                    if (pos & BIT_SIDE)
                    {
                        // Kleen | OAM wraps at 256. Transparent rows can sit above the screen.
                        if (y >= DISPLAY_HEIGHT)
                            y -= 256;
                        EXPECT(y + firstRow >= 0);
                        if (count == 2)
                            EXPECT(y + topToFoot < 74);
                    }
                    else
                    {
                        // Kleen | Mewtwo and Hoopa Unbound hover on both sides.
                        // Keep the bottom of each back behind the command window.
                        if (species == SPECIES_HOOPA_UNBOUND || species == SPECIES_MEWTWO)
                        {
                            s32 rise = tick < 14 || tick >= 84 ? 0
                                     : tick < 26 || tick >= 74 ? 1
                                     : tick < 36 || tick >= 62 ? 2 : 3;
                            EXPECT_EQ(y, gSprites[pos].y - 32 - rise);
                        }
                        else
                        {
                            EXPECT_EQ(y, gSprites[pos].y - 32);
                        }
                        EXPECT(y + bottom >= 111);
                    }
                }
            }
            gBattleControllerExecFlags = 1;
            gBattleResources->bufferA[0][0] = CONTROLLER_MOVEANIMATION;
            UnovaIdleTick();
            for (pos = 0; pos < count; ++pos)
                EXPECT_EQ((u32)gMonSpritesGfxPtr->idle[pos].frame, 0);
            gBattleControllerExecFlags = 0;
            // Kleen | Leave the far slot empty on resumption. Only the visible
            // sprites should request a new pose after the move.
            if (count == MAX_BATTLERS_COUNT)
                gAbsentBattlerFlags = 1u << (count - 1);
            for (pos = 0; pos < count; ++pos)
                gMonSpritesGfxPtr->idle[pos].delay = 1;
            // Kleen | The renderer serves one waiting slot per tick. Check each
            // first copy when it lands. Yanmega can start the next wing pose
            // by tick four, after the three visible battlers have resumed.
            for (tick = 0; tick < count; ++tick)
            {
                UnovaIdleTick();
                for (pos = tick; pos < count; ++pos)
                {
                    bool32 waiting = pos > tick || (gAbsentBattlerFlags & (1u << pos));
                    EXPECT_EQ((u32)gMonSpritesGfxPtr->idle[pos].frame,
                              waiting ? 0 : (pos & BIT_SIDE) ? 2 : 1);
                }
            }
            gAbsentBattlerFlags = 0;
        }
    }
    EndHoverTest();
    gPlayerPartyCount = playerCount;
    gEnemyPartyCount = enemyCount;
    gBattleTypeFlags = flags;
    gMain.inBattle = wasInBattle;
}

TEST("Kleen Simisage batch - command border and move interruption")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    // Kleen | The cropped backs must reach the command window in both player positions.
    CheckIdlePlacementAndPause(sSimisageBatch, ARRAY_COUNT(sSimisageBatch));
}

TEST("Kleen Simisage batch - Simisage stance and unchanged entry")  /* IDLE_PLAYBACK */
{
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/simisage/idle_finish.4bpp");
    static const u8 holds[] = { 19, 7, 6, 11, 6, 7 };
    CheckIdleCycle(SPECIES_SIMISAGE, TRUE, 0, TRUE, 8, finish, holds);
}

TEST("Kleen Simisage batch - Rampardos stance and unchanged entry")  /* IDLE_PLAYBACK */
{
    static const u8 finish[] = INCBIN_U8("graphics/pokemon/rampardos/idle_finish.4bpp");
    static const u8 holds[] = { 22, 7, 6, 13, 6, 8 };
    CheckIdleCycle(SPECIES_RAMPARDOS, TRUE, 0, TRUE, 9, finish, holds);
}

TEST("Kleen Simisage batch - Rayquaza floats vertically through a full cycle")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    u32 tick, pos;
    u32 flags = gBattleTypeFlags;
    bool32 wasInBattle = gMain.inBattle;
    u8 levels[MAX_BATTLERS_COUNT] = {0};

    BeginHoverTest();
    gMain.inBattle = TRUE;
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
    {
        LoadUnovaBattler(pos, SPECIES_RAYQUAZA);
        gSprites[pos].x = 90;
        gSprites[pos].y = 64;
    }
    for (tick = 0; tick < 96; ++tick)
    {
        BuildBattlerOamBuffer();
        for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
        {
            u32 y = gSprites[pos].oam.y;
            EXPECT_EQ((u32)gSprites[pos].oam.x, 90);
            EXPECT(y >= 61 && y <= 64);
            if (y >= 61 && y <= 64)
                levels[pos] |= 1u << (64 - y);
        }
    }
    // Kleen | Both fronts visit all four heights. Cropped backs stay at the command border.
    for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
        EXPECT_EQ(levels[pos], (pos & BIT_SIDE) ? 0xF : 1);
    EndHoverTest();
    gBattleTypeFlags = flags;
    gMain.inBattle = wasInBattle;
}

static const u16 sZebstrikaBatch[] = {
    SPECIES_ZEBSTRIKA, SPECIES_ZANGOOSE, SPECIES_YANMEGA, SPECIES_WAILMER,
    SPECIES_WAILORD, SPECIES_WHISCASH, SPECIES_WEAVILE, SPECIES_WALREIN,
    SPECIES_LILLIGANT, SPECIES_VIKAVOLT, SPECIES_ZYGARDE, SPECIES_LICKILICKY,
    SPECIES_LEAVANNY, SPECIES_LANDORUS_THERIAN, SPECIES_KYUREM_BLACK, SPECIES_KYUREM_WHITE,
    SPECIES_ZYGARDE_50_POWER_CONSTRUCT,
};

TEST("Kleen Zebstrika batch - all four poses in every slot")  /* IDLE_PLAYBACK */
{
    CheckEntryPoseLoops(sZebstrikaBatch, ARRAY_COUNT(sZebstrikaBatch));
}

TEST("Kleen Zebstrika batch - command border and move interruption")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    // Kleen | The cropped backs must reach the command window in both player positions.
    CheckIdlePlacementAndPause(sZebstrikaBatch, ARRAY_COUNT(sZebstrikaBatch));
}

static const u16 sKalosBatch[] = {
    SPECIES_JANGMO_O, SPECIES_HAKAMO_O, SPECIES_KOMMO_O, SPECIES_LANTURN,
    SPECIES_LEDYBA, SPECIES_LIEPARD, SPECIES_LITLEO, SPECIES_PYROAR,
    SPECIES_EXPLOUD, SPECIES_AEGISLASH_SHIELD, SPECIES_AEGISLASH_BLADE, SPECIES_AMBIPOM,
    SPECIES_AMPHAROS, SPECIES_APPLETUN, SPECIES_ARAQUANID, SPECIES_ARBOK,
    SPECIES_BOUFFALANT, SPECIES_CHESPIN, SPECIES_QUILLADIN, SPECIES_CHESNAUGHT,
    SPECIES_FENNEKIN, SPECIES_BRAIXEN, SPECIES_DELPHOX, SPECIES_FROAKIE,
    SPECIES_FROGADIER, SPECIES_GRENINJA, SPECIES_GRENINJA_BATTLE_BOND,
};

TEST("Kleen Kalos batch - all four poses in every slot")  /* IDLE_PLAYBACK */
{
    CheckEntryPoseLoops(sKalosBatch, ARRAY_COUNT(sKalosBatch));
}

TEST("Kleen Kalos batch - command border and move interruption")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    // Kleen | The cropped backs must reach the command window in both player positions.
    // Kleen | The player health box can reach row 73 while it bobs.
    // Froakie's toes and Greninja's fingers reach below the resting pose.
    EXPECT(8 + gSpeciesInfo[SPECIES_FROAKIE].frontPicYOffset + 53 < 73);
    EXPECT(8 + gSpeciesInfo[SPECIES_GRENINJA].frontPicYOffset + 60 < 73);
    CheckIdlePlacementAndPause(sKalosBatch, ARRAY_COUNT(sKalosBatch));
}

TEST("Kleen Kalos batch - female artwork and back replacements")  /* IDLE_PLAYBACK IDLE_ASSETS */
{
    static const u16 species[] = {SPECIES_LEDYBA, SPECIES_PYROAR, SPECIES_NOCTOWL, SPECIES_BLAZIKEN};
    u32 flags = gBattleTypeFlags;
    u32 n, pos, tick;
    BeginHoverTest();
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    for (n = 0; n < ARRAY_COUNT(species); ++n)
    {
        const struct SpeciesInfo *info = &gSpeciesInfo[species[n]];
        u8 seen[MAX_BATTLERS_COUNT] = {0};
        for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
        {
            LoadUnovaBattler(pos, species[n]);
            if (n < 2)
            {
                // Kleen | Switch from male to female in place. The extension and
                // optional final picture must both match the new base sheet.
                const u32 *base = pos & BIT_SIDE ? info->frontPicFemale : info->backPicFemale;
                const struct IdleView *view = pos & BIT_SIDE ? info->idle->frontFemale : info->idle->backFemale;
                u8 *slot = gMonSpritesGfxPtr->sprites.byte[pos];
                LZ77UnCompWram(base, slot);
                TestLoadBattlerIdle(pos, species[n], MON_FEMALE);
                EXPECT(gMonSpritesGfxPtr->idle[pos].enabled);
                EXPECT(gMonSpritesGfxPtr->idle[pos].sequence == view->sequence);
                LZ77UnCompWram(base, gDecompressionBuffer);
                EXPECT_EQ(memcmp(slot, gDecompressionBuffer, GetDecompressedDataSize(base)), 0);
            }
        }
        for (tick = 0; tick < 96; ++tick)
        {
            UnovaIdleTick();
            for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
                seen[pos] |= 1u << gMonSpritesGfxPtr->idle[pos].frame;
        }
        for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
            if (n < 2 || !(pos & BIT_SIDE))
                EXPECT_EQ((u32)seen[pos], 15);
    }
    EndHoverTest();
    gBattleTypeFlags = flags;
}

static const u16 sCelesteelaBatch[] = {
    SPECIES_EXCADRILL, SPECIES_STOUTLAND, SPECIES_TURTONATOR,
    SPECIES_BOUNSWEET, SPECIES_STEENEE, SPECIES_TSAREENA,
    SPECIES_PIKIPEK, SPECIES_TRUMBEAK, SPECIES_TOUCANNON,
    SPECIES_GARBODOR, SPECIES_APPLIN, SPECIES_FLAPPLE,
    SPECIES_DIPPLIN, SPECIES_HYDRAPPLE, SPECIES_CRESSELIA,
    SPECIES_CACTURNE, SPECIES_BUZZWOLE, SPECIES_BUNNELBY,
    SPECIES_DIGGERSBY, SPECIES_CARRACOSTA, SPECIES_SIZZLIPEDE,
    SPECIES_CENTISKORCH, SPECIES_CLAUNCHER, SPECIES_CLAWITZER,
    SPECIES_COALOSSAL, SPECIES_GOOMY, SPECIES_SLIGGOO,
    SPECIES_GOODRA, SPECIES_COFAGRIGUS, SPECIES_CONKELDURR,
    SPECIES_ROOKIDEE, SPECIES_CORVISQUIRE, SPECIES_CORVIKNIGHT,
    SPECIES_CRADILY, SPECIES_CRAWDAUNT, SPECIES_CRUSTLE,
    SPECIES_CUTIEFLY, SPECIES_RIBOMBEE, SPECIES_ROWLET,
    SPECIES_DARTRIX, SPECIES_DECIDUEYE, SPECIES_LITTEN,
    SPECIES_TORRACAT, SPECIES_INCINEROAR, SPECIES_POPPLIO,
    SPECIES_BRIONNE, SPECIES_PRIMARINA, SPECIES_DARUMAKA_GALARIAN,
    SPECIES_DARMANITAN_GALARIAN_STANDARD_MODE, SPECIES_DARMANITAN_GALARIAN_ZEN_MODE,
};

TEST("Kleen Celesteela batch - all four poses in every slot")  /* IDLE_PLAYBACK */
{
    CheckEntryPoseLoops(sCelesteelaBatch, ARRAY_COUNT(sCelesteelaBatch));
}

TEST("Kleen Celesteela batch - command border and move interruption")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    // Kleen | The cropped backs must reach the command window in both player positions.
    CheckIdlePlacementAndPause(sCelesteelaBatch, ARRAY_COUNT(sCelesteelaBatch));
}

// Kleen | A one-picture front stores its last pose in slot 1. The
// independently timed arms use that slot after the second dip.
TEST("Kleen Celesteela batch - overlapping loops and partial replacements")  /* IDLE_PLAYBACK */
{
    static const u16 species[] = {SPECIES_CELESTEELA, SPECIES_LANDORUS_INCARNATE, SPECIES_DARMANITAN_STANDARD_MODE};
    u32 flags = gBattleTypeFlags;
    u32 n, pos, tick;
    BeginHoverTest();
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    for (n = 0; n < ARRAY_COUNT(species); ++n)
    {
        const struct SpeciesInfo *info = &gSpeciesInfo[species[n]];
        u8 seen[MAX_BATTLERS_COUNT] = {0};
        for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
        {
            const u32 *base = pos & BIT_SIDE ? info->frontPic : info->backPic;
            LoadUnovaBattler(pos, species[n]);
            LZ77UnCompWram(base, gDecompressionBuffer);
            EXPECT_EQ(memcmp(gMonSpritesGfxPtr->sprites.byte[pos], gDecompressionBuffer, GetDecompressedDataSize(base)), 0);
        }
        for (tick = 0; tick < 110; ++tick)
        {
            UnovaIdleTick();
            for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
                seen[pos] |= 1u << gMonSpritesGfxPtr->idle[pos].frame;
        }
        for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
            EXPECT_EQ((u32)seen[pos], 15);
    }
    EndHoverTest();
    gBattleTypeFlags = flags;
    CheckIdlePlacementAndPause(species, ARRAY_COUNT(species));
}

static const u16 sUltraBeastAndUnovaIdles[] = {  /* IDLE_PLAYBACK */
    SPECIES_NIHILEGO, SPECIES_PHEROMOSA, SPECIES_XURKITREE, SPECIES_KARTANA,
    SPECIES_GUZZLORD, SPECIES_POIPOLE, SPECIES_NAGANADEL, SPECIES_STAKATAKA,
    SPECIES_MUSHARNA, SPECIES_WOOBAT, SPECIES_MARACTUS,
};

TEST("Kleen Ultra Beasts, Musharna, Woobat and Maractus - send-out art and idle order in all slots")
{
    CheckEntryPoseLoops(sUltraBeastAndUnovaIdles, ARRAY_COUNT(sUltraBeastAndUnovaIdles));
}

TEST("Kleen Ultra Beasts, Musharna, Woobat and Maractus - singles, doubles and resuming after moves")
{
    // Kleen | Use the least back coverage and the outermost front rows
    // across all poses. A sprite copy can trail its path by a few ticks.
    CheckIdlePlacementAndPause(sUltraBeastAndUnovaIdles, ARRAY_COUNT(sUltraBeastAndUnovaIdles));
}

static const u16 sDiancieBatch[] = {  /* IDLE_PLAYBACK */
    SPECIES_DIANCIE, SPECIES_HOOPA_CONFINED, SPECIES_VOLCANION, SPECIES_FLETCHLING,
    SPECIES_SCATTERBUG, SPECIES_PANCHAM, SPECIES_ESPURR, SPECIES_INKAY,
    SPECIES_TYRUNT, SPECIES_TYRANTRUM, SPECIES_CARBINK, SPECIES_PHANTUMP, SPECIES_NOIBAT,
};

TEST("Kleen Diancie batch - entry pictures and four idle poses in every slot")
{
    CheckEntryPoseLoops(sDiancieBatch, ARRAY_COUNT(sDiancieBatch));
}

TEST("Kleen Diancie batch - singles, doubles, move interruption and resumption")
{
    // Kleen | The path can advance before a pending tile copy. Use the
    // extremes of all poses, including the low wing tips on Noibat.
    CheckIdlePlacementAndPause(sDiancieBatch, ARRAY_COUNT(sDiancieBatch));
}

static const u16 sKalosEvolutionBatch[] = {  /* IDLE_PLAYBACK */
    SPECIES_FLETCHINDER, SPECIES_TALONFLAME, SPECIES_SPEWPA, SPECIES_VIVILLON_ICY_SNOW,
    SPECIES_PANGORO, SPECIES_MEOWSTIC_MALE, SPECIES_MALAMAR, SPECIES_TREVENANT,
    SPECIES_NOIVERN, SPECIES_SKIDDO, SPECIES_GOGOAT, SPECIES_SWIRLIX,
    SPECIES_SLURPUFF, SPECIES_BERGMITE,
};

TEST("Kleen Kalos evolutions - entry pictures and four idle poses in every slot")
{
    CheckEntryPoseLoops(sKalosEvolutionBatch, ARRAY_COUNT(sKalosEvolutionBatch));
}

TEST("Kleen Kalos evolutions - singles, doubles, move interruption and resumption")
{
    // Kleen | The path can advance before a pending tile copy. Use the
    // extremes of all poses, including the full wing spread on Vivillon.
    CheckIdlePlacementAndPause(sKalosEvolutionBatch, ARRAY_COUNT(sKalosEvolutionBatch));
}

TEST("Kleen Kalos wingbeats - Talonflame and Noivern reach both original front pictures")
{
    static const u16 species[] = {SPECIES_TALONFLAME, SPECIES_NOIVERN};
    u32 flags = gBattleTypeFlags;
    u32 n, pos, tick;

    BeginHoverTest();
    gBattleTypeFlags = BATTLE_TYPE_DOUBLE;
    for (n = 0; n < ARRAY_COUNT(species); ++n)
    {
        u8 seen[MAX_BATTLERS_COUNT] = {0};
        const u32 *base = gSpeciesInfo[species[n]].frontPic;
        EXPECT_EQ(GetDecompressedDataSize(base), 2 * MON_PIC_SIZE);
        for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
            LoadUnovaBattler(pos, species[n]);
        LZ77UnCompWram(base, gDecompressionBuffer);
        // Kleen | A custom finish can override the second original in VRAM.
        // Compare both displayed endpoints directly with the send-out art.
        for (tick = 0; tick < 96; ++tick)
        {
            UnovaIdleTick();
            for (pos = BIT_SIDE; pos < MAX_BATTLERS_COUNT; pos += 2)
            {
                u32 frame = gMonSpritesGfxPtr->idle[pos].frame;
                // The test loader fills RAM. The first idle copy to VRAM happens
                // on a frame change, so verify pose zero on the loop return.
                if (frame > 1 || (frame == 0 && !(seen[pos] & 2)))
                    continue;
                EXPECT_EQ(memcmp((u8 *)OBJ_VRAM1 + pos * MON_PIC_SIZE,
                                 (u8 *)gDecompressionBuffer + frame * MON_PIC_SIZE,
                                 MON_PIC_SIZE), 0);
                seen[pos] |= 1u << frame;
            }
        }
        for (pos = BIT_SIDE; pos < MAX_BATTLERS_COUNT; pos += 2)
            EXPECT_EQ((u32)seen[pos], 3);
    }
    EndHoverTest();
    gBattleTypeFlags = flags;
}

static const u16 sKalosLines[] = {  /* IDLE_PLAYBACK */
    SPECIES_HONEDGE, SPECIES_DOUBLADE, SPECIES_SPRITZEE, SPECIES_AROMATISSE,
    SPECIES_SKRELP, SPECIES_DRAGALGE, SPECIES_HELIOPTILE, SPECIES_HELIOLISK,
    SPECIES_PUMPKABOO_AVERAGE, SPECIES_GOURGEIST_AVERAGE,
};

TEST("Kleen Kalos lines - entry pictures and four idle poses in every slot")
{
    CheckEntryPoseLoops(sKalosLines, ARRAY_COUNT(sKalosLines));
}

TEST("Kleen Kalos lines - singles, doubles, move interruption and resumption")
{
    // Kleen | The path can advance before a pending tile copy. Use the
    // extremes of all poses, including the raised sword tips on Doublade.
    CheckIdlePlacementAndPause(sKalosLines, ARRAY_COUNT(sKalosLines));
}

TEST("Kleen Kalos finale - Hoopa Unbound arm timing follows one hover")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    static const u8 poses[] = {1, 2, 3, 2, 1, 4};
    static const u8 holds[] = {10, 11, 23, 11, 14, 27};
    u32 pos, step;
    BeginHoverTest();
    for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
    {
        u32 ticks = 0;
        LoadUnovaBattler(pos, SPECIES_HOOPA_UNBOUND);
        const struct IdleSequence *seq = gMonSpritesGfxPtr->idle[pos].sequence;
        EXPECT(seq != NULL);
        EXPECT_EQ((u32)gMonSpritesGfxPtr->motion[pos].path, IDLE_HOVER);
        EXPECT_EQ(seq->count, ARRAY_COUNT(poses));
        for (step = 0; step < ARRAY_COUNT(poses); ++step)
        {
            EXPECT_EQ((u32)seq->steps[step].pose, poses[step]);
            EXPECT_EQ((u32)seq->steps[step].frames, holds[step]);
            ticks += seq->steps[step].frames;
        }
        EXPECT_EQ(ticks, 48 * gMonSpritesGfxPtr->motion[pos].framesPerPoint);
    }
    EndHoverTest();
}


static const u16 sKalosFinale[] = {  /* IDLE_PLAYBACK */
    SPECIES_FLABEBE_RED_FLOWER, SPECIES_FLOETTE_RED_FLOWER, SPECIES_FLORGES_RED_FLOWER,
    SPECIES_FURFROU_NATURAL, SPECIES_HAWLUCHA, SPECIES_DEDENNE, SPECIES_KLEFKI,
    SPECIES_GRENINJA_ASH, SPECIES_FLOETTE_ETERNAL_FLOWER,
    SPECIES_MEOWSTIC_FEMALE, SPECIES_HOOPA_UNBOUND,
};

TEST("Kleen Kalos finale - entry art and four idle poses in every slot")
{
    CheckEntryPoseLoops(sKalosFinale, ARRAY_COUNT(sKalosFinale));
}

TEST("Kleen Kalos finale - singles, doubles, move interruption and resumption")
{
    // Kleen | Include the tip of Dedenne's raised tail and both forms of
    // Floette. These bounds cover all four poses while the path advances.
    CheckIdlePlacementAndPause(sKalosFinale, ARRAY_COUNT(sKalosFinale));
}

static const u16 sSpriteReview[] = {  /* IDLE_PLAYBACK */
    SPECIES_WAILMER, SPECIES_TYRUNT, SPECIES_PIDGEY, SPECIES_MEWTWO,
    SPECIES_SNOVER, SPECIES_HAXORUS, SPECIES_BISHARP,
};

TEST("Kleen Sprite review - four poses in each slot and return to the entry picture")
{
    CheckEntryPoseLoops(sSpriteReview, ARRAY_COUNT(sSpriteReview));
}

TEST("Kleen Sprite review - placement, move interruption and resumption with an absent battler")
{
    CheckIdlePlacementAndPause(sSpriteReview, ARRAY_COUNT(sSpriteReview));
}
TEST("Kleen Sprite review - Mewtwo follows a full hover on both sides")  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    static const u8 poses[] = {1, 2, 3, 2, 1, 4, 1};
    u32 pos, step;
    BeginHoverTest();
    for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
    {
        u32 ticks = 0;
        LoadUnovaBattler(pos, SPECIES_MEWTWO);
        const struct IdleSequence *seq = gMonSpritesGfxPtr->idle[pos].sequence;
        EXPECT(seq != NULL);
        EXPECT_EQ((u32)gMonSpritesGfxPtr->motion[pos].path, IDLE_HOVER);
        EXPECT_EQ(seq->count, ARRAY_COUNT(poses));
        for (step = 0; step < ARRAY_COUNT(poses); ++step)
        {
            EXPECT_EQ((u32)seq->steps[step].pose, poses[step]);
            ticks += seq->steps[step].frames;
        }
        EXPECT_EQ(ticks, 48 * gMonSpritesGfxPtr->motion[pos].framesPerPoint);
    }
    EndHoverTest();
}

TEST("Kleen Sprite review - both points of Snover's snow line stay outlined")  /* IDLE_PLAYBACK */
{
    static const u8 tips[] = {21, 22, 35, 36};
    static const u8 rows[] = {52, 52, 53, 54};
    u32 pose, i;
    BeginHoverTest();
    LoadUnovaBattler(0, SPECIES_SNOVER);
    // Kleen | The two dark tips move with the snow above the lower bud.
    // Test the decoded 4bpp tile rows, including the two lowest poses.
    for (pose = 0; pose < ARRAY_COUNT(rows); ++pose)
    {
        const u8 *frame = gMonSpritesGfxPtr->sprites.byte[0] + pose * MON_PIC_SIZE;
        u32 y = rows[pose];
        for (i = 0; i < ARRAY_COUNT(tips); ++i)
        {
            u32 x = tips[i];
            u32 tile = (y / 8) * (MON_PIC_WIDTH / 8) + x / 8;
            u32 packed = frame[tile * 32 + (y % 8) * 4 + (x % 8) / 2];
            EXPECT_EQ((packed >> (4 * (x % 2))) & 15, 4);
        }
    }
    EndHoverTest();
}
