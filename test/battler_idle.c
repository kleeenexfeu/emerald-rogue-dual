#include "global.h"
#include "battle.h"
#include "mon_idle.h"
#include "pokemon_animation.h"
#include "battle_main.h"
#include "test/test.h"
#include "decompress.h"
#include "dma3.h"
#include "battle_anim.h"
#include "battle_controllers.h"
#include "battle_gfx_sfx_util.h"
#include "malloc.h"
#include "palette.h"

extern void TestLoadBattlerIdle(u32 position, u32 species, u8 gender);  /* IDLE_PLAYBACK */

static void CheckIdle(u32 species, const u32 *frontTiles, const u32 *backTiles)
{
    u32 pos, i, j;
    AllocateMonSpritesGfx();
    for (pos = 0; pos < MAX_BATTLERS_COUNT; pos++)
    {
        u8 *slot = gMonSpritesGfxPtr->sprites.byte[pos];
        bool32 front = (pos & BIT_SIDE) == B_SIDE_OPPONENT;
        const u32 *base = front ? gSpeciesInfo[species].frontPic : gSpeciesInfo[species].backPic;
        u32 baseSize = GetDecompressedDataSize(base);
        LZ77UnCompWram(base, slot);
        TestLoadBattlerIdle(pos, species, MON_MALE);
        EXPECT(gMonSpritesGfxPtr->idle[pos].enabled);
        LZ77UnCompWram(base, gDecompressionBuffer);
        EXPECT_EQ(memcmp(slot, gDecompressionBuffer, baseSize), 0);
        EXPECT_EQ(baseSize, front ? 2 * MON_PIC_SIZE : MON_PIC_SIZE);
        // Kleen | Keep the test ROM below the DACS area. These reference
        // frames are compressed independently of the game's idle deltas.
        EXPECT_EQ(GetDecompressedDataSize(front ? frontTiles : backTiles), 4 * MON_PIC_SIZE - baseSize);
        LZ77UnCompWram(front ? frontTiles : backTiles, gDecompressionBuffer);
        EXPECT_EQ(memcmp(slot + baseSize, gDecompressionBuffer, 4 * MON_PIC_SIZE - baseSize), 0);
        for (i = 0; i < BATTLER_PIC_FRAMES; i++)
        {
            EXPECT(gMonSpritesGfxPtr->frameImages[pos][i].data == slot + i * MON_PIC_SIZE);
            for (j = 0; j < i; j++)
                EXPECT(memcmp(slot + i * MON_PIC_SIZE, slot + j * MON_PIC_SIZE, MON_PIC_SIZE) != 0);
        }
        TestLoadBattlerIdle(pos, SPECIES_SCEPTILE_MEGA, MON_MALE);
        EXPECT(!gMonSpritesGfxPtr->idle[pos].enabled);
        TestLoadBattlerIdle(pos, species, MON_FEMALE);
        EXPECT(gMonSpritesGfxPtr->idle[pos].enabled);
        TestLoadBattlerIdle(pos, SPECIES_CHARIZARD_MEGA_X, MON_MALE);
        EXPECT(!gMonSpritesGfxPtr->idle[pos].enabled);
    }
    FreeMonSpritesGfx();
}

TEST("Kleen battler idle preserves Charmander entry and decodes all four poses")  /* IDLE_PLAYBACK */
{
    static const u32 front[] = INCBIN_U32("graphics/pokemon/charmander/idle_front.4bpp.lz");
    static const u32 back[] = INCBIN_U32("graphics/pokemon/charmander/idle_back.4bpp.lz");
    CheckIdle(SPECIES_CHARMANDER, front, back);
}

TEST("Kleen battler idle preserves Charmeleon entry and decodes all four poses")  /* IDLE_PLAYBACK */
{
    static const u32 front[] = INCBIN_U32("graphics/pokemon/charmeleon/idle_front.4bpp.lz");
    static const u32 back[] = INCBIN_U32("graphics/pokemon/charmeleon/idle_back.4bpp.lz");
    CheckIdle(SPECIES_CHARMELEON, front, back);
}

TEST("Kleen battler idle preserves Charizard entry and decodes all four poses")  /* IDLE_PLAYBACK */
{
    static const u32 front[] = INCBIN_U32("graphics/pokemon/charizard/idle_front.4bpp.lz");
    static const u32 back[] = INCBIN_U32("graphics/pokemon/charizard/idle_back.4bpp.lz");
    CheckIdle(SPECIES_CHARIZARD, front, back);
}

// Exercise all registered base and alternate views without embedding another
// complete copy of the artwork in the test ROM.
static void CheckIdleRange(u32 first, u32 last)
{
    u32 species, pos, i, j;
    // Kleen | The ROM pointer and interval reuse the old reserved area.
    EXPECT_EQ(sizeof(struct BattlerIdle), 8);
    EXPECT_EQ(sizeof(struct IdleMotion), 8);
    EXPECT_EQ(__builtin_offsetof(struct MonSpritesGfx, barFontGfx) - __builtin_offsetof(struct MonSpritesGfx, idle), 64);
    AllocateMonSpritesGfx();
    for (species = first; species <= last; ++species)
    {
        const struct SpeciesInfo *info = &gSpeciesInfo[species];
        for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
        {
            u8 *slot = gMonSpritesGfxPtr->sprites.byte[pos];
            bool32 front = (pos & BIT_SIDE) == B_SIDE_OPPONENT;
            u8 gender = pos < 2 ? MON_MALE : MON_FEMALE;
            const u32 *base = front ? info->frontPic : info->backPic;
            if (gender == MON_FEMALE)
            {
                base = front ? info->frontPicFemale : info->backPicFemale;
                if (base == NULL)
                    continue;
            }
            LZ77UnCompWram(base, slot);
            TestLoadBattlerIdle(pos, species, gender);
            EXPECT(gMonSpritesGfxPtr->idle[pos].enabled);
            if (species == SPECIES_KOFFING)
                EXPECT(gMonSpritesGfxPtr->idle[pos].ticks == 0);
            if (species == SPECIES_SLUGMA || species == SPECIES_CHIKORITA)
            {
                EXPECT(gMonSpritesGfxPtr->idle[pos].sweep);
                EXPECT(gMonSpritesGfxPtr->idle[pos].ticks > 0);
            }
            if (species == SPECIES_BAYLEEF)
                EXPECT((gMonSpritesGfxPtr->idle[pos].ticks != 0) == !front);
            if (species == SPECIES_AERODACTYL || species == SPECIES_ZUBAT || species == SPECIES_BEEDRILL
                || species == SPECIES_PIDGEOT || species == SPECIES_FEAROW || species == SPECIES_CROBAT
                || species == SPECIES_YANMA || species == SPECIES_MURKROW)
                EXPECT(gMonSpritesGfxPtr->idle[pos].wingBeat == front);
            else
                EXPECT(!gMonSpritesGfxPtr->idle[pos].wingBeat);
            LZ77UnCompWram(base, gDecompressionBuffer);
            // The second stored Unown pose is blank. The live slot replaces
            // it with a translated copy of the glyph selected by personality.
            if (species == SPECIES_UNOWN || (species >= SPECIES_UNOWN_B && species <= SPECIES_UNOWN_QMARK))
            {
                static const s8 dx[2][4] = {{0, 1, 0, -1}, {0, 0, 1, -1}};
                static const s8 dy[2][4] = {{0, -2, -4, -2}, {0, -4, -2, -2}};
                u32 frame, x, y;
                for (frame = 0; frame < 4; frame++)
                {
                    bool32 matched = TRUE;
                    for (y = 0; y < 64; y++)
                    {
                        for (x = 0; x < 64; x++)
                        {
                            s32 sx = x - dx[front][frame], sy = y - dy[front][frame];
                            u8 expected = 0;
                            u32 dst = frame * MON_PIC_SIZE + (y / 8) * 256 + (x / 8) * 32 + (y % 8) * 4 + (x % 8) / 2;
                            if ((u32)sx < 64 && (u32)sy < 64)
                            {
                                u32 src = (sy / 8) * 256 + (sx / 8) * 32 + (sy % 8) * 4 + (sx % 8) / 2;
                                expected = (gDecompressionBuffer[src] >> (4 * (sx & 1))) & 15;
                            }
                            if (((slot[dst] >> (4 * (x & 1))) & 15) != expected)
                                matched = FALSE;
                        }
                    }
                    EXPECT(matched);
                }
            }
            else
                EXPECT_EQ(memcmp(slot, gDecompressionBuffer, GetDecompressedDataSize(base)), 0);
            for (i = 1; i < BATTLER_PIC_FRAMES; ++i)
                for (j = 0; j < i; ++j)
                    EXPECT(memcmp(slot + i * MON_PIC_SIZE, slot + j * MON_PIC_SIZE, MON_PIC_SIZE) != 0);
        }
    }
    FreeMonSpritesGfx();
}

TEST("Kleen Kanto idle poses 1 to 10")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_BULBASAUR, SPECIES_CATERPIE);
}

TEST("Kleen Kanto idle poses 11 to 20")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_METAPOD, SPECIES_RATICATE);
}

TEST("Kleen Kanto idle poses 21 to 30")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_SPEAROW, SPECIES_NIDORINA);
}

TEST("Kleen Kanto idle poses 31 to 40")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_NIDOQUEEN, SPECIES_WIGGLYTUFF);
}

TEST("Kleen Kanto idle poses 41 to 50")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_ZUBAT, SPECIES_DIGLETT);
}

TEST("Kleen Kanto idle poses 51 to 60")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_DUGTRIO, SPECIES_POLIWAG);
}

TEST("Kleen Kanto idle poses 61 to 70")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_POLIWHIRL, SPECIES_WEEPINBELL);
}

TEST("Kleen Kanto idle poses 71 to 80")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_VICTREEBEL, SPECIES_SLOWBRO);
}

TEST("Kleen Kanto idle poses 81 to 90")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_MAGNEMITE, SPECIES_SHELLDER);
}

TEST("Kleen Kanto idle poses 91 to 100")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_CLOYSTER, SPECIES_VOLTORB);
}

TEST("Kleen Kanto idle poses 101 to 110")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_ELECTRODE, SPECIES_WEEZING);
}

TEST("Kleen Kanto idle poses 111 to 120")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_RHYHORN, SPECIES_STARYU);
}

TEST("Kleen Kanto idle poses 121 to 130")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_STARMIE, SPECIES_GYARADOS);
}

TEST("Kleen Kanto idle poses 131 to 140")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_LAPRAS, SPECIES_KABUTO);
}

TEST("Kleen Kanto idle poses 141 to 150")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_KABUTOPS, SPECIES_MEWTWO);
}

TEST("Kleen Kanto idle poses 151 to 151")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_MEW, SPECIES_MEW);
}

TEST("Kleen mixed doubles isolate partner pauses and respect shared battle animations")  /* IDLE_PLAYBACK */
{
    u32 i, battler;
    AllocateMonSpritesGfx();
    AllocateBattleSpritesData();
    gBattleResources = AllocZeroed(sizeof(*gBattleResources));
    gBattlersCount = MAX_BATTLERS_COUNT;
    gBattleOutcome = gAbsentBattlerFlags = gBattleControllerExecFlags = 0;
    gAnimScriptActive = gPaletteFade.active = FALSE;

    // Swap the positions so checking a position against a controller mask fails.
    for (i = 0; i < MAX_BATTLERS_COUNT; ++i)
    {
        gBattlerPositions[i] = BATTLE_PARTNER(i);
        gBattlerSpriteIds[i] = i;
        gBattleMons[i].hp = 100;
        gSprites[i] = (struct Sprite){
            .inUse = TRUE, .animEnded = TRUE, .callback = SpriteCallbackDummy,
            .images = gMonSpritesGfxPtr->frameImages[GetBattlerPosition(i)],
        };
    }

    for (battler = B_POSITION_OPPONENT_LEFT; battler <= B_POSITION_OPPONENT_RIGHT; battler += BIT_FLANK)
    {
        u32 partner = BATTLE_PARTNER(battler);
        u32 pos = GetBattlerPosition(battler);
        u32 other = GetBattlerPosition(partner);
        struct BattlerIdle *idle = &gMonSpritesGfxPtr->idle[pos];
        u32 start;

        LZ77UnCompWram(gSpeciesInfo[SPECIES_MACHOP].frontPic, gMonSpritesGfxPtr->sprites.byte[pos]);
        TestLoadBattlerIdle(pos, SPECIES_MACHOP, MON_MALE);
        TestLoadBattlerIdle(other, SPECIES_SCEPTILE_MEGA, MON_MALE);
        EXPECT(idle->enabled);
        EXPECT(!gMonSpritesGfxPtr->idle[other].enabled);
        start = idle->delay;
        gSprites[battler].callback = SpriteCB_HideAsMoveTarget;
        UpdateBattlerIdles();
        EXPECT_EQ(idle->delay, start);
        SpriteCB_HideAsMoveTarget(&gSprites[battler]);
        EXPECT(gSprites[battler].callback == SpriteCallbackDummy_2);

        // Stay within the first pose so no sprite copy is queued by this test.
        gBattleSpritesDataPtr->healthBoxesData[partner].specialAnimActive = TRUE;
        UpdateBattlerIdles();
        EXPECT_EQ(idle->delay, start - 1);
        gBattleSpritesDataPtr->healthBoxesData[partner].specialAnimActive = FALSE;
        gBattleControllerExecFlags = 1u << partner;
        gBattleResources->bufferA[partner][0] = CONTROLLER_SWITCHINANIM;
        UpdateBattlerIdles();
        EXPECT_EQ(idle->delay, start - 2);

        gBattleResources->bufferA[partner][0] = CONTROLLER_MOVEANIMATION;
        UpdateBattlerIdles();
        EXPECT_EQ(idle->delay, start);
        gBattleControllerExecFlags = 0;
        UpdateBattlerIdles();
        EXPECT_EQ(idle->delay, start - 1);
        gAnimScriptActive = TRUE;
        UpdateBattlerIdles();
        EXPECT_EQ(idle->delay, start);
        gAnimScriptActive = FALSE;
        UpdateBattlerIdles();
        EXPECT_EQ(idle->delay, start - 1);
        gBattleSpritesDataPtr->healthBoxesData[battler].statusAnimActive = TRUE;
        UpdateBattlerIdles();
        EXPECT_EQ(idle->delay, start);
        gBattleSpritesDataPtr->healthBoxesData[battler].statusAnimActive = FALSE;
    }

    for (i = 0; i < MAX_BATTLERS_COUNT; ++i)
        gSprites[i] = (struct Sprite){0};
    FREE_AND_SET_NULL(gBattleResources);
    FreeBattleSpritesData();
    FreeMonSpritesGfx();
}

TEST("Kleen Johto idle poses chikorita to sentret")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_CHIKORITA, SPECIES_SENTRET);
}

TEST("Kleen Johto idle poses furret to lanturn")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_FURRET, SPECIES_LANTURN);
}

TEST("Kleen Johto idle poses pichu to ampharos")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_PICHU, SPECIES_AMPHAROS);
}

TEST("Kleen Johto idle poses bellossom to sunkern")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_BELLOSSOM, SPECIES_SUNKERN);
}

TEST("Kleen Johto idle poses sunflora to unown")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_SUNFLORA, SPECIES_UNOWN);
}

TEST("Kleen Johto idle poses wobbuffet to qwilfish")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_WOBBUFFET, SPECIES_QWILFISH);
}

TEST("Kleen Johto idle poses scizor to piloswine")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_SCIZOR, SPECIES_PILOSWINE);
}

TEST("Kleen Johto idle poses corsola to phanpy")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_CORSOLA, SPECIES_PHANPY);
}

TEST("Kleen Johto idle poses donphan to miltank")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_DONPHAN, SPECIES_MILTANK);
}

TEST("Kleen Johto idle poses blissey to celebi")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_BLISSEY, SPECIES_CELEBI);
}

TEST("Kleen Johto idle poses unown/b to unown/k")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_UNOWN_B, SPECIES_UNOWN_K);
}

TEST("Kleen Johto idle poses unown/l to unown/u")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_UNOWN_L, SPECIES_UNOWN_U);
}

TEST("Kleen Johto idle poses unown/v to unown/question_mark")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_UNOWN_V, SPECIES_UNOWN_QMARK);
}

TEST("Kleen Hoenn Sinnoh Unova and seasonal forms decode all four idle poses")  /* IDLE_PLAYBACK */
{
    CheckIdleRange(SPECIES_TREECKO, SPECIES_GROVYLE);
    CheckIdleRange(SPECIES_CASTFORM_SUNNY, SPECIES_CASTFORM_SNOWY);
    CheckIdleRange(SPECIES_TURTWIG, SPECIES_GROTLE);
    CheckIdleRange(SPECIES_VICTINI, SPECIES_SNIVY);
    CheckIdleRange(SPECIES_DEERLING_SUMMER, SPECIES_DEERLING_WINTER);
}

TEST("Kleen partial views leave the missing side alone")  /* IDLE_PLAYBACK */
{
    u32 pos, species;
    AllocateMonSpritesGfx();
    for (pos = 0; pos < MAX_BATTLERS_COUNT; pos++)
    {
        bool32 front = (pos & BIT_SIDE) == B_SIDE_OPPONENT;
        u8 *slot = gMonSpritesGfxPtr->sprites.byte[pos];
        // Kleen | Lucario and Fraxure now have both views. Exercise every
        // remaining partial sheet without tying a missing view to one species.
        for (species = 1; species < NUM_SPECIES; ++species)
        {
            const struct SpeciesInfo *info = &gSpeciesInfo[species];
            if (species == SPECIES_LUCARIO || species == SPECIES_FRAXURE)
            {
                LZ77UnCompWram(front ? info->frontPic : info->backPic, slot);
                TestLoadBattlerIdle(pos, species, MON_MALE);
                EXPECT(gMonSpritesGfxPtr->idle[pos].enabled);
            }
            else if (info->idle && (info->idle->front.playback == IDLE_NONE) != (info->idle->back.playback == IDLE_NONE))
            {
                bool32 hasFront = info->idle->front.playback != IDLE_NONE;
                LZ77UnCompWram(front ? info->frontPic : info->backPic, slot);
                TestLoadBattlerIdle(pos, species, MON_MALE);
                EXPECT(gMonSpritesGfxPtr->idle[pos].enabled == (front == hasFront));
            }
        }
    }
    FreeMonSpritesGfx();
}

TEST("Kleen Spinda spots follow the personality across every pose")  /* IDLE_PLAYBACK */
{
    u32 i;
    u32 *slot;
    struct BattlerIdle idle;
    AllocateMonSpritesGfx();
    slot = gMonSpritesGfxPtr->sprites.ptr[1];
    InitMonIdle(&idle, slot, SPECIES_SPINDA, MON_MALE, TRUE, 0x88888888);
    EXPECT(idle.enabled);
    memcpy(gMonSpritesGfxPtr->sprites.ptr[2], slot, BATTLER_PIC_FRAMES * MON_PIC_SIZE);
    InitMonIdle(&idle, slot, SPECIES_SPINDA, MON_MALE, TRUE, 0x55555555);
    for (i = 0; i < BATTLER_PIC_FRAMES; ++i)
        EXPECT(memcmp(gMonSpritesGfxPtr->sprites.byte[1] + i * MON_PIC_SIZE,
                      gMonSpritesGfxPtr->sprites.byte[2] + i * MON_PIC_SIZE, MON_PIC_SIZE) != 0);
    FreeMonSpritesGfx();
}

TEST("Kleen Hoenn starter front idles keep both entry poses with the new back idles")  /* IDLE_PLAYBACK */
{
    static const struct
    {
        u16 species;
        u8 gender;
        u8 delay;
    } cases[] = {
        {SPECIES_SCEPTILE, MON_MALE, 16},
        {SPECIES_BLAZIKEN, MON_MALE, 13},
        {SPECIES_BLAZIKEN, MON_FEMALE, 13},
        {SPECIES_SWAMPERT, MON_MALE, 19},
    };
    u32 i;
    u32 pos = B_POSITION_OPPONENT_LEFT;
    u8 *slot;
    AllocateMonSpritesGfx();
    slot = gMonSpritesGfxPtr->sprites.byte[pos];
    for (i = 0; i < ARRAY_COUNT(cases); ++i)
    {
        const struct SpeciesInfo *info = &gSpeciesInfo[cases[i].species];
        const u32 *base = cases[i].gender == MON_FEMALE ? info->frontPicFemale : info->frontPic;
        struct BattlerIdle *idle = &gMonSpritesGfxPtr->idle[pos];
        EXPECT(base != NULL);
        EXPECT_EQ(GetDecompressedDataSize(base), 2 * MON_PIC_SIZE);
        LZ77UnCompWram(base, slot);
        TestLoadBattlerIdle(pos, cases[i].species, cases[i].gender);
        EXPECT(idle->enabled);
        EXPECT(idle->sequence != 0);
        EXPECT_EQ(idle->delay, cases[i].delay);
        LZ77UnCompWram(base, gDecompressionBuffer);
        EXPECT_EQ(memcmp(slot, gDecompressionBuffer, 2 * MON_PIC_SIZE), 0);
        EXPECT(memcmp(slot + 2 * MON_PIC_SIZE, slot + 3 * MON_PIC_SIZE, MON_PIC_SIZE) != 0);
    }
    FreeMonSpritesGfx();
}

TEST("Kleen Unova and Hoenn base views keep entry art and decode four distinct poses")  /* IDLE_PLAYBACK */
{
    static const u16 species[] = {
        SPECIES_THUNDURUS, SPECIES_LANDORUS, SPECIES_MELOETTA, SPECIES_RESHIRAM,
        SPECIES_VOLCARONA, SPECIES_HAXORUS, SPECIES_TERRAKION, SPECIES_VIRIZION,
        SPECIES_COBALION, SPECIES_KELDEO, SPECIES_GENESECT, SPECIES_ZEKROM,
        SPECIES_KYUREM, SPECIES_SCEPTILE, SPECIES_BLAZIKEN, SPECIES_SWAMPERT,
    };
    u32 n, pos, i, j;
    AllocateMonSpritesGfx();
    for (n = 0; n < ARRAY_COUNT(species); ++n)
    {
        const struct SpeciesInfo *info = &gSpeciesInfo[species[n]];
        for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
        {
            bool32 front = (pos & BIT_SIDE) == B_SIDE_OPPONENT;
            const u32 *base = front ? info->frontPic : info->backPic;
            struct BattlerIdle *idle = &gMonSpritesGfxPtr->idle[pos];
            u8 *slot = gMonSpritesGfxPtr->sprites.byte[pos];
            EXPECT_EQ(GetDecompressedDataSize(base), (front ? 2 : 1) * MON_PIC_SIZE);
            LZ77UnCompWram(base, slot);
            TestLoadBattlerIdle(pos, species[n], MON_MALE);
            EXPECT(idle->enabled);
            EXPECT(idle->sequence || idle->ticks);
            LZ77UnCompWram(base, gDecompressionBuffer);
            EXPECT_EQ(memcmp(slot, gDecompressionBuffer, GetDecompressedDataSize(base)), 0);
            for (i = 1; i < BATTLER_PIC_FRAMES; ++i)
                for (j = 0; j < i; ++j)
                    EXPECT(memcmp(slot + i * MON_PIC_SIZE, slot + j * MON_PIC_SIZE, MON_PIC_SIZE) != 0);
        }
    }
    FreeMonSpritesGfx();
}

// Kleen | Check the editable records without hardcoding the roster size.
// Static views and separate female art can deliberately omit their idle.
TEST("Kleen idle species settings use valid paths, pose holds and periodic effects")  /* IDLE_PLAYBACK */
{
    u32 species, i, j;
    for (species = 1; species < NUM_SPECIES; ++species)
    {
        const struct SpeciesIdle *idle = gSpeciesInfo[species].idle;
        if (!idle)
            continue;
        const struct IdleView *views[] = {&idle->front, &idle->back, idle->frontFemale, idle->backFemale};
        if (idle->periodicAnimationInterval)
        {
            EXPECT_EQ(idle->periodicAnimation, ANIM_GLOW_BLACK);
            EXPECT(idle->periodicAnimationInterval >= 129 && idle->periodicAnimationInterval <= 65407);
        }
        for (i = 0; i < ARRAY_COUNT(views); ++i)
        {
            const struct IdleView *view = views[i];
            if (!view || view->playback == IDLE_NONE)
                continue;
            EXPECT(view->playback <= IDLE_FLOATING_GLYPH);
            EXPECT(view->path < IDLE_PATH_COUNT);
            if (view->playback == IDLE_COORDINATES_ONLY)
                EXPECT(view->path != IDLE_STILL);
            else if (view->playback != IDLE_FLOATING_GLYPH)
                EXPECT(view->sheet != NULL);
            if (view->playback == IDLE_FORWARD || view->playback == IDLE_RETURN || view->playback == IDLE_PAIRS)
                EXPECT(view->framesPerPose > 0 && view->framesPerPose <= 31);
            if (view->playback != IDLE_TIMED_POSES)
                continue;
            const struct IdleSequence *seq = view->sequence;
            EXPECT(seq && seq->steps && seq->count && seq->count <= 64);
            EXPECT_EQ(seq->steps[0].pose, 1);
            for (j = 0; j < seq->count; ++j)
            {
                EXPECT(seq->steps[j].pose >= 1 && seq->steps[j].pose <= BATTLER_PIC_FRAMES);
                EXPECT(seq->steps[j].frames != 0);
            }
        }
    }
}

TEST("Kleen idle timelines repeat a pose with independent holds in both views")  /* IDLE_PLAYBACK */
{
    const struct IdleView view = {
        IDLE_TIMELINE(NULL, {1, 2}, {2, 3}, {2, 4}, {2, 5}, {3, 6}, {4, 7}),
    };
    static const u8 slots[2][6] = {{1, 1, 1, 2, 3, 0}, {2, 2, 2, 3, 1, 0}};
    static const u8 holds[] = {3, 4, 5, 6, 7, 2};
    u32 front, i, t;
    ResetSpriteData();
    AllocateMonSpritesGfx();
    gPaletteFade.active = FALSE;
    for (front = 0; front < 2; ++front)
    {
        struct Sprite sprite = {0};
        struct BattlerIdle idle = {.enabled = TRUE, .sequence = view.sequence, .delay = 2};
        sprite.inUse = TRUE;
        sprite.animEnded = TRUE;
        sprite.callback = SpriteCallbackDummy;
        sprite.images = gMonSpritesGfxPtr->frameImages[front];
        for (i = 0; i < ARRAY_COUNT(holds); ++i)
        {
            u32 delay = idle.delay;
            for (t = 0; t < delay; ++t)
                UpdateMenuMonIdle(&idle, &sprite, front, FALSE);
            EXPECT_EQ((u32)idle.frame, slots[front][i]);
            EXPECT_EQ(idle.delay, holds[i]);
            BuildOamBuffer();
            ProcessSpriteCopyRequests();
        }
    }
    FreeMonSpritesGfx();
}

// Kleen | Check the displayed tiles, not just the decoded buffer. In a front
// timeline the second picture lives in slot 1. Check that the three new
// transitions actually display it, and that the other three keep their finish.
TEST("Kleen six idles display the intended keyframes, close each loop and resume after a pause")  /* IDLE_PLAYBACK */
{
    static const u16 species[] = {
        SPECIES_MEGANIUM, SPECIES_TYPHLOSION, SPECIES_FERALIGATR,
        SPECIES_SLOWKING, SPECIES_GIRAFARIG, SPECIES_SWAMPERT,
    };
    static const u8 sweep[] = {1, 2, 3, 4, 3, 2};
    static const u8 flames[] = {1, 2, 1, 2, 1, 2, 3, 4, 3, 4, 3, 4};
    static const u8 frontSlots[] = {0, 2, 3, 1};
    u32 n, pos, step, tick;

    ResetSpriteData();
    ClearDma3Requests();
    AllocateMonSpritesGfx();
    gPaletteFade.active = FALSE;
    for (n = 0; n < ARRAY_COUNT(species); ++n)
    {
        const struct SpeciesInfo *info = &gSpeciesInfo[species[n]];
        for (pos = 0; pos < MAX_BATTLERS_COUNT; ++pos)
        {
            bool32 front = (pos & BIT_SIDE) == B_SIDE_OPPONENT;
            const bool32 fire = !front && species[n] == SPECIES_TYPHLOSION;
            const bool32 customFinish = front && (species[n] == SPECIES_MEGANIUM
                                              || species[n] == SPECIES_FERALIGATR
                                              || species[n] == SPECIES_SLOWKING);
            const u8 *order = fire ? flames : sweep;
            const u32 count = fire ? ARRAY_COUNT(flames) : ARRAY_COUNT(sweep);
            const u32 *base = front ? info->frontPic : info->backPic;
            u8 *slot = gMonSpritesGfxPtr->sprites.byte[pos];
            struct BattlerIdle *idle = &gMonSpritesGfxPtr->idle[pos];
            const u8 *dest = (const u8 *)OBJ_VRAM1 + pos * MON_PIC_SIZE;
            struct Sprite sprite = {0};
            LZ77UnCompWram(base, slot);
            TestLoadBattlerIdle(pos, species[n], MON_MALE);
            EXPECT(idle->enabled && idle->sequence);
            EXPECT_EQ(idle->sequence->count, count);
            EXPECT_EQ(idle->sequence->finish != NULL, customFinish);
            if (customFinish)
                EXPECT(memcmp(idle->sequence->finish, slot + MON_PIC_SIZE, MON_PIC_SIZE) != 0);

            sprite.inUse = TRUE;
            sprite.animEnded = TRUE;
            sprite.callback = SpriteCallbackDummy;
            sprite.images = gMonSpritesGfxPtr->frameImages[pos];
            sprite.oam.tileNum = (OBJ_VRAM1 - OBJ_VRAM0 + pos * MON_PIC_SIZE) / TILE_SIZE_4BPP;
            for (step = 0; step < count; ++step)
            {
                u32 pose = order[(step + 1) % count] - 1;
                u32 frame = front ? frontSlots[pose] : pose;
                const u8 *expected = customFinish && frame == 1
                    ? (const u8 *)idle->sequence->finish : slot + frame * MON_PIC_SIZE;
                EXPECT_EQ(idle->delay, idle->sequence->steps[step].frames);
                for (tick = 0; tick < idle->sequence->steps[step].frames; ++tick)
                    UpdateMenuMonIdle(idle, &sprite, front, FALSE);
                EXPECT_EQ((u32)idle->frame, frame);
                BuildOamBuffer();
                ProcessSpriteCopyRequests();
                EXPECT_EQ(memcmp(dest, expected, MON_PIC_SIZE), 0);
            }
            idle->delay = 1;
            UpdateMenuMonIdle(idle, &sprite, front, FALSE);
            UpdateMenuMonIdle(idle, &sprite, front, TRUE);
            BuildOamBuffer();
            ProcessSpriteCopyRequests();
            EXPECT_EQ(memcmp(dest, slot, MON_PIC_SIZE), 0);
            EXPECT_EQ(idle->delay, idle->sequence->steps[0].frames);
            idle->delay = 1;
            UpdateMenuMonIdle(idle, &sprite, front, FALSE);
            EXPECT_EQ((u32)idle->frame, front ? 2 : 1);
            BuildOamBuffer();
            ProcessSpriteCopyRequests();
            LZ77UnCompWram(base, gDecompressionBuffer);
            EXPECT_EQ(memcmp(slot, gDecompressionBuffer, GetDecompressedDataSize(base)), 0);
        }
    }
    FreeMonSpritesGfx();
}
