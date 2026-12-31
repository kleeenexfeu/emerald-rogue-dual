#include "global.h"
#include "bg.h"
#include "data.h"
#include "decompress.h"
#include "gpu_regs.h"
#include "menu.h"
#include "palette.h"
#include "pokemon.h"
#include "pokemon_icon.h"
#include "rogue_battlechecker.h"
#include "rogue_controller.h"
#include "rogue_player_customisation.h"
#include "scanline_effect.h"
#include "sound.h"
#include "sprite.h"
#include "string_util.h"
#include "task.h"
#include "text.h"
#include "trainer_pokemon_sprites.h"
#include "window.h"
#include "constants/rgb.h"
#include "constants/songs.h"
#include "constants/trainers.h"

// Kleen | Keep the v9 player snapshots untouched. Two species plus their
// shiny flags fit in three bytes. Use byte accesses even on odd rows.
#define HISTORY_SHINY (1u << 11)
STATIC_ASSERT(NUM_SPECIES <= HISTORY_SHINY, BattleCheckerSpeciesFit);
STATIC_ASSERT((1u << ROGUE_MAX_BOSS_COUNT) <= ROGUE_HISTORY_NEW_FACILITIES, BattleCheckerBossesFit);
STATIC_ASSERT(PARTY_SIZE * 12 == sizeof(gSaveBlockRogue.bossHistory[0]) * 8, BattleCheckerRowSize);

void Rogue_ClearBattleHistory(void)
{
    gSaveBlockRogue.bossHistoryMask = 0;
    memset(gSaveBlockRogue.bossHistory, 0, sizeof(gSaveBlockRogue.bossHistory));
}

static u16 GetEnemyIcon(u32 slot)
{
    struct Pokemon *mon = &gEnemyParty[slot];
    u16 species = GetMonData(mon, MON_DATA_SPECIES, NULL);
    if (!species || species >= NUM_SPECIES || !IsSpeciesEnabled(species)
        || !GetMonData(mon, MON_DATA_HP, NULL))
        return 0;
    return species | (IsMonShiny(mon) ? HISTORY_SHINY : 0);
}

void Rogue_RecordBossBattle(u32 boss)
{
    if (boss >= ROGUE_MAX_BOSS_COUNT || !gRogueRun.partySnapshotCount
        || gRogueRun.partySnapshotCount >= ARRAY_COUNT(gRogueRun.partySnapshots) - 1
        || gRogueRun.bossTrainerNums[boss] >= gRogueTrainerCount)
        return;

    u8 *row = gSaveBlockRogue.bossHistory[boss];
    for (u32 slot = 0; slot < PARTY_SIZE; slot += 2, row += 3)
    {
        u16 a = GetEnemyIcon(slot);
        u16 b = GetEnemyIcon(slot + 1);
        row[0] = a;
        row[1] = (a >> 8) | (b << 4);
        row[2] = b >> 4;
    }

    // A second trainer can fill the rest of the same team. Refresh the
    // opponent row without advancing through two player snapshots.
    if (!(gSaveBlockRogue.bossHistoryMask & (1u << boss)))
        Rogue_AddPartySnapshot();
    gSaveBlockRogue.bossHistoryMask |= 1u << boss;
}

u16 Rogue_GetBattleCheckerMon(u32 boss, u32 slot)
{
    if (boss >= ROGUE_MAX_BOSS_COUNT || slot >= PARTY_SIZE
        || !(gSaveBlockRogue.bossHistoryMask & (1u << boss)))
        return SPECIES_NONE;

    const u8 *pair = &gSaveBlockRogue.bossHistory[boss][(slot / 2) * 3];
    u16 value = (slot & 1) ? (pair[1] >> 4) | (pair[2] << 4) : pair[0] | ((pair[1] & 15) << 8);
    u16 species = value & (HISTORY_SHINY - 1);
    if (!species || species >= NUM_SPECIES || !IsSpeciesEnabled(species))
        return SPECIES_NONE;
    return species + ((value & HISTORY_SHINY) ? FOLLOWMON_SHINY_OFFSET : 0);
}

static u32 PageCount(void)
{
    u32 count = gRogueRun.partySnapshotCount;
    return count <= ARRAY_COUNT(gRogueRun.partySnapshots) ? count : 0;
}

static bool32 IsFinalPage(u32 page)
{
    return page > 0 && page + 1 == PageCount() && Rogue_GetCurrentDifficulty() == ROGUE_MAX_BOSS_COUNT;
}

u32 Rogue_GetBattleCheckerBoss(u32 page)
{
    u32 count = PageCount();
    if (!page || page >= count || IsFinalPage(page))
        return ROGUE_MAX_BOSS_COUNT;

    // Kleen | Before this update a save could contain just the player's
    // snapshots. Match the newly recorded opponents from the newest page
    // backwards. Starting later in a debug run can skip early bosses too.
    u32 cursor = count - 1 - IsFinalPage(count - 1);
    for (u32 boss = ROGUE_MAX_BOSS_COUNT; boss-- > 0; )
    {
        if ((gSaveBlockRogue.bossHistoryMask & (1u << boss)) && cursor-- == page)
        {
            if (gRogueRun.bossTrainerNums[boss] < gRogueTrainerCount)
                return boss;
            break;
        }
    }
    return ROGUE_MAX_BOSS_COUNT;
}

static const u16 sCheckerPalette[] = INCBIN_U16("graphics/rogue_battlechecker/checker.gbapal");
static const u32 sCheckerTiles[] = INCBIN_U32("graphics/rogue_battlechecker/checker.4bpp.lz");
static const u32 sCheckerMap[] = INCBIN_U32("graphics/rogue_battlechecker/checker.bin.lz");

static const struct BgTemplate sBackgrounds[] =
{
    { .bg = 0, .charBaseIndex = 1, .mapBaseIndex = 31, .priority = 0 },
    { .bg = 1, .charBaseIndex = 0, .mapBaseIndex = 6, .priority = 1 },
};

enum { HEADER, PLAYER_PIC, TRAINER_PIC, NOTICE };

static const struct WindowTemplate sWindows[] =
{
    [HEADER]      = { 0,  1,  0, 28, 2, 15,   1 },
    [PLAYER_PIC]  = { 0, 17, 11,  8, 8,  9,  57 },
    [TRAINER_PIC] = { 0,  4,  2,  8, 8,  8, 121 },
    [NOTICE]      = { 0,  3,  5, 24, 2, 15, 185 },
    DUMMY_WIN_TEMPLATE
};

static const u8 sText_Pages[] = _("{DPAD_LEFTRIGHT}Page  {B_BUTTON}Exit");
static const u8 sText_Exit[] = _("{B_BUTTON}Exit");
static const u8 sText_Title[] = _("Battle Checker");
static const u8 sText_Separator[] = _("/");
static const u8 sText_Versus[] = _("  VS ");
static const u8 sText_Starting[] = _("  Starting team");
static const u8 sText_Finished[] = _("  Hall of Fame");
static const u8 sText_Party[] = _("  Your team");
static const u8 sText_Empty[] = _("No adventure recorded yet.");
static const u8 sText_NoEnemy[] = _("Opponent not recorded.");
static const u8 sText_Departure[] = _("Before the first battle");
static const u8 sText_Victory[] = _("Winning team");

// Kleen | The checker owns one task, with room for all twelve icon IDs.
// Portraits are drawn into windows. No trainer sprite heap survives a page.
#define tPage data[0]
#define tLeaving data[1]
#define tIcons data[2]
STATIC_ASSERT(2 + 2 * PARTY_SIZE <= ARRAY_COUNT(gTasks[0].data), BattleCheckerIconCapacity);

static void ClearIcons(struct Task *task)
{
    s16 *ids = &task->tIcons;
    for (u32 i = 0; i < 2 * PARTY_SIZE; ++i)
    {
        if (ids[i] < MAX_SPRITES)
            FreeAndDestroyMonIconSprite(&gSprites[ids[i]]);
        ids[i] = MAX_SPRITES;
    }
}

static void DrawIcon(s16 *id, u16 gfx, u32 personality, u32 x, u32 y)
{
    bool32 shiny = gfx >= FOLLOWMON_SHINY_OFFSET;
    u16 species = shiny ? gfx - FOLLOWMON_SHINY_OFFSET : gfx;
    if (species > SPECIES_NONE && species < NUM_SPECIES && IsSpeciesEnabled(species))
        *id = CreateMonIconWithShiny(species, SpriteCB_MonIcon, x, y, 0, personality, MON_MALE, shiny);
}

static void DrawHeader(u32 page, const struct RogueTrainer *trainer)
{
    u32 count = PageCount();
    const u8 *buttons = count > 1 ? sText_Pages : sText_Exit;
    u8 colors[] = { TEXT_COLOR_TRANSPARENT, TEXT_COLOR_WHITE, TEXT_COLOR_DARK_GRAY };
    u8 title[64];
    if (!count)
        StringCopy(title, sText_Title);
    else
    {
        u8 *ptr = ConvertUIntToDecimalStringN(title, page + 1, STR_CONV_MODE_LEFT_ALIGN, 2);
        ptr = StringCopy(ptr, sText_Separator);
        ptr = ConvertUIntToDecimalStringN(ptr, count, STR_CONV_MODE_LEFT_ALIGN, 2);
        if (trainer && trainer->trainerName)
        {
            ptr = StringCopy(ptr, sText_Versus);
            StringCopy(ptr, trainer->trainerName);
        }
        else
            StringCopy(ptr, !page ? sText_Starting : IsFinalPage(page) ? sText_Finished : sText_Party);
    }

    FillWindowPixelBuffer(HEADER, PIXEL_FILL(0));
    u32 right = 224 - GetStringWidth(FONT_NORMAL, buttons, 0);
    u32 font = GetStringWidth(FONT_NORMAL, title, 0) + 4 > right ? FONT_SMALL : FONT_NORMAL;
    AddTextPrinterParameterized4(HEADER, font, 0, 0, 0, 0, colors, TEXT_SKIP_DRAW, title);
    AddTextPrinterParameterized4(HEADER, FONT_NORMAL, right, 0, 0, 0, colors, TEXT_SKIP_DRAW, buttons);
    PutWindowTilemap(HEADER);
    CopyWindowToVram(HEADER, COPYWIN_GFX);
}

static void DrawPortrait(u32 win, u32 pic)
{
    FillWindowPixelBuffer(win, PIXEL_FILL(0));
    if (pic <= TRAINER_PIC_FLARE_LYSANDRE && gTrainerFrontPicTable[pic].data != NULL)
        CreateTrainerCardTrainerPicSprite(pic, TRUE, 0, 0, sWindows[win].paletteNum, win);
    PutWindowTilemap(win);
    CopyWindowToVram(win, COPYWIN_GFX);
}

static void DrawPage(struct Task *task)
{
    u32 page = task->tPage;
    u32 boss = Rogue_GetBattleCheckerBoss(page);
    const struct RogueTrainer *trainer = boss < ROGUE_MAX_BOSS_COUNT ? &gRogueTrainers[gRogueRun.bossTrainerNums[boss]] : NULL;
    s16 *ids = &task->tIcons;

    ClearIcons(task);
    ClearWindowTilemap(TRAINER_PIC);
    ClearWindowTilemap(NOTICE);
    DrawHeader(page, trainer);
    if (trainer)
        DrawPortrait(TRAINER_PIC, trainer->trainerPic);
    else
    {
        const u8 *notice = !PageCount() ? sText_Empty : !page ? sText_Departure : IsFinalPage(page) ? sText_Victory : sText_NoEnemy;
        u8 colors[] = { TEXT_COLOR_TRANSPARENT, TEXT_COLOR_DARK_GRAY, TEXT_COLOR_LIGHT_GRAY };
        FillWindowPixelBuffer(NOTICE, PIXEL_FILL(0));
        AddTextPrinterParameterized4(NOTICE, FONT_NORMAL, (192 - GetStringWidth(FONT_NORMAL, notice, 0)) / 2,
                                     0, 0, 0, colors, TEXT_SKIP_DRAW, notice);
        PutWindowTilemap(NOTICE);
        CopyWindowToVram(NOTICE, COPYWIN_GFX);
    }
    if (page < PageCount())
    {
        const struct RoguePartySnapshot *snapshot = &gRogueRun.partySnapshots[page];
        for (u32 i = 0; i < PARTY_SIZE; ++i)
        {
            DrawIcon(&ids[i], snapshot->partySpeciesGfx[i], snapshot->partyPersonalities[i],
                     52 + 32 * (i % 3), 104 + 32 * (i / 3));
            if (trainer)
                DrawIcon(&ids[PARTY_SIZE + i], Rogue_GetBattleCheckerMon(boss, i), 0,
                         124 + 32 * (i % 3), 32 + 32 * (i / 3));
        }
    }
    CopyBgTilemapBufferToVram(0);
}

static void VBlankCB_Checker(void)
{
    LoadOam();
    ProcessSpriteCopyRequests();
    TransferPlttBuffer();
}

static void CB2_Checker(void)
{
    RunTasks();
    AnimateSprites();
    BuildOamBuffer();
    UpdatePaletteFade();
}

static void Task_Checker(u8 taskId)
{
    struct Task *task = &gTasks[taskId];
    u32 count = PageCount();
    if (gPaletteFade.active)
        return;
    if (task->tLeaving)
    {
        SetVBlankCallback(NULL);
        ClearIcons(task);
        FreeAllSpritePalettes();
        FreeAllWindowBuffers();
        DestroyTask(taskId);
        SetMainCallback2(gMain.savedCallback);
    }
    else if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        task->tLeaving = TRUE;
        BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_BLACK);
    }
    else if (count > 1 && JOY_NEW(DPAD_LEFT | DPAD_RIGHT))
    {
        PlaySE(SE_DEX_PAGE);
        if (JOY_NEW(DPAD_RIGHT))
            task->tPage = task->tPage + 1 == count ? 0 : task->tPage + 1;
        else
            task->tPage = task->tPage ? task->tPage - 1 : count - 1;
        DrawPage(task);
    }
}

void Rogue_OpenBattleChecker(MainCallback callback)
{
    SetVBlankCallback(NULL);
    SetHBlankCallback(NULL);
    ScanlineEffect_Stop();
    SetGpuReg(REG_OFFSET_DISPCNT, 0);
    SetGpuReg(REG_OFFSET_BLDCNT, 0);
    SetGpuReg(REG_OFFSET_BLDALPHA, 0);
    SetGpuReg(REG_OFFSET_BLDY, 0);
    ResetTasks();
    ResetSpriteData();
    FreeAllSpritePalettes();
    ResetPaletteFade();
    ClearScheduledBgCopiesToVram();
    ResetBgsAndClearDma3BusyFlags(0);
    InitBgsFromTemplates(0, sBackgrounds, ARRAY_COUNT(sBackgrounds));
    for (u32 i = 0; i < 2; ++i)
    {
        ChangeBgX(i, 0, BG_COORD_SET);
        ChangeBgY(i, 0, BG_COORD_SET);
    }
    if (!InitWindows(sWindows))
    {
        FreeAllWindowBuffers();
        SetMainCallback2(callback);
        return;
    }
    DeactivateAllTextPrinters();
    // Kleen | The supplied map is 32 by 20 tiles. Load just those rows
    // directly into BG1 without a spare 4 KB tilemap or a DMA spin loop.
    DmaFill16(3, 0, VRAM, VRAM_SIZE);
    DmaFill32(3, 0, OAM, OAM_SIZE);
    LZDecompressVram(sCheckerTiles, (void *)BG_CHAR_ADDR(0));
    LZDecompressVram(sCheckerMap, (void *)BG_SCREEN_ADDR(6));
    LoadPalette(sCheckerPalette, 0, sizeof(sCheckerPalette));
    LoadPalette(gStandardMenuPalette, PLTT_ID(15), PLTT_SIZE_4BPP);
    LoadMonIconPalettes();

    gMain.savedCallback = callback;
    struct Task *task = &gTasks[CreateTask(Task_Checker, 0)];
    task->tPage = PageCount() ? PageCount() - 1 : 0;
    for (u32 i = 0; i < 2 * PARTY_SIZE; ++i)
        task->data[2 + i] = MAX_SPRITES;
    DrawPortrait(PLAYER_PIC, RoguePlayer_GetTrainerFrontPic());
    DrawPage(task);

    SetGpuReg(REG_OFFSET_DISPCNT, DISPCNT_OBJ_ON | DISPCNT_OBJ_1D_MAP);
    ShowBg(0);
    ShowBg(1);
    BlendPalettes(PALETTES_ALL, 16, RGB_BLACK);
    BeginNormalPaletteFade(PALETTES_ALL, 0, 16, 0, RGB_BLACK);
    SetVBlankCallback(VBlankCB_Checker);
    SetMainCallback2(CB2_Checker);
}
