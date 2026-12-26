#include "global.h"
#include "development.h"
#if DEV_ANIMATION_LAB  /* ANIMATION_LAB_CONTROLS */
#include "config/za_megas.h"
#include "battle.h"
#include "battle_anim.h"
#include "battle_bg.h"
#include "battle_gfx_sfx_util.h"
#include "battle_main.h"
#include "battle_util.h"
#include "battle_util2.h"
#include "bg.h"
#include "data.h"
#include "gpu_regs.h"
#include "load_save.h"
#include "m4a.h"
#include "main.h"
#include "menu.h"
#include "palette.h"
#include "pokemon.h"
#include "random.h"
#include "rogue_baked.h"
#include "reshow_battle_screen.h"
#include "scanline_effect.h"
#include "sound.h"
#include "sprite.h"
#include "string_util.h"
#include "task.h"
#include "text.h"
#include "window.h"
#include "constants/battle_anim.h"
#include "constants/form_change_types.h"
#include "constants/moves.h"
#include "constants/rgb.h"

// The battle renderer reads the party arrays directly. Save the two arrays
// outside the heap before allocating sprites. A preview never calls the
// battle controllers, enters a real encounter or runs battle-end scripts.
static EWRAM_DATA struct
{
    struct DevScene *scene;  /* ANIMATION_LAB_CONTROLS */
    struct Pokemon party[2][PARTY_SIZE];
    RAND_TYPE mainRng, altRng, rogueRng;
    u32 flags, fieldStatuses;
    u8 count, absent, positions[MAX_BATTLERS_COUNT];
    u16 indexes[MAX_BATTLERS_COUNT];
    u16 weather;
    u8 terrain, playerCount, enemyCount, result;
    u8 phase, tick, delay, baseline;
    u16 tiles;
    bool8 paused;
    u8 used[MAX_SPRITES];
} sLab = {0};

static const u16 sWeathers[] = {0,
                                B_WEATHER_RAIN_TEMPORARY,
                                B_WEATHER_SUN_TEMPORARY,
                                B_WEATHER_SANDSTORM_TEMPORARY,
                                B_WEATHER_HAIL_TEMPORARY,
                                B_WEATHER_SNOW_TEMPORARY};
static const u8 sEffects[] = {0, B_ANIM_MEGA_EVOLUTION, B_ANIM_DYNAMAX_GROWTH, B_ANIM_TERA_CHARGE,
                              B_ANIM_TERA_ACTIVATE};
enum
{
    WARMUP,
    RUNNING,
    FINISHED
};

bool8 DevLabActive(void)  /* ANIMATION_LAB_CONTROLS */
{
    return sLab.scene != NULL;
}

// 0 delegates to the ordinary move targeting code. A value of 1 represents
// MOVE_TARGET_SELECTED, which is itself zero in the battle engine.
u32 DevTargetKind(void)
{
    if (!sLab.scene || !sLab.scene->target || sLab.scene->effect)
        return 0;
    if (sLab.scene->target == 5)
        return MOVE_TARGET_BOTH + 1;
    if (sLab.scene->target == 6)
        return MOVE_TARGET_FOES_AND_ALLY + 1;  /* SPREAD_POSITIONING */
    return MOVE_TARGET_SELECTED + 1;
}

u16 DevMegaTarget(u16 species, u16 variant)
{
    // Use the real transformation table, without requiring the player's
    // bag or progress. Ignore reverse entries and the deferred stones.
    const struct FormChange *change = GetSpeciesFormChanges(species);
    if (!change || gSpeciesInfo[species].isMegaEvolution)
        return SPECIES_NONE;
    for (; change->method != FORM_CHANGE_TERMINATOR; ++change)
    {
        if ((change->method == FORM_CHANGE_BATTLE_MEGA_EVOLUTION_ITEM ||
             change->method == FORM_CHANGE_BATTLE_MEGA_EVOLUTION_MOVE) &&
            !IsDeferredMegaForm(change->targetSpecies) && change->targetSpecies != species && variant-- == 0)  /* PREVIEW_ONLY_MEGAS MEGA_ROSTER */
            return change->targetSpecies;
    }
    return SPECIES_NONE;
}

static struct Pokemon *Actor(u8 id)  /* ANIMATION_LAB_CONTROLS */
{
    // Battle IDs interleave the two teams. The low bit picks a side and
    // the remaining bit picks the left or right member of that side.
    return (id & 1 ? gEnemyParty : gPlayerParty) + (id >> 1);
}

static u16 UsedTiles(void)  /* ANIMATION_LAB_CONTROLS */
{
    u16 n = 0;
    // Operation 2 reads the allocator without reserving any tiles.
    for (u16 i = 0; i < 1024; ++i)
        n += !!SpriteTileAllocBitmapOp(i, 2);
    return n;
}

static u8 SpriteCount(bool8 snapshot)  /* ANIMATION_LAB_CONTROLS */
{
    u8 n = 0;
    struct DevScene *a = sLab.scene;
    for (u8 i = 0; i < MAX_SPRITES; ++i)
    {
        struct Sprite *sprite = &gSprites[i];
        // Record occupied slots before starting the script. A visible
        // sprite in a previously free slot is a candidate effect marker.
        if (snapshot)
            sLab.used[i] = sprite->inUse;
        if (!sprite->inUse)
            continue;
        ++n;
        if (!sLab.used[i] && !sprite->invisible)
        {
            a->effectX = sprite->x + sprite->x2;
            a->effectY = sprite->y + sprite->y2;
        }
    }
    return n;
}

static void Sample(void)  /* ANIMATION_LAB_CONTROLS */
{
    struct DevScene *a = sLab.scene;
    struct Sprite *user = &gSprites[gBattlerSpriteIds[a->attacker]];
    u16 n = SpriteCount(FALSE);
    // Include secondary motion offsets so stepping through a shake shows
    // the visible movement. Coordinates refer to the centre of a sprite.
    a->posX = user->x + user->x2;
    a->posY = user->y + user->y2;
    a->peakSprites = max(a->peakSprites, n);
    n = 0;
    for (u8 i = 0; i < NUM_TASKS; ++i)
        n += !!gTasks[i].isActive;
    a->peakTasks = max(a->peakTasks, n);
}

static void PlaybackText(void)  /* ANIMATION_LAB_CONTROLS */
{
    struct DevScene *a = sLab.scene;
    u8 text[72], *p;
    // B_WIN_MSG uses the battle palette. Index 6 gives dark text on its
    // light background even when the ordinary battle text speed is instant.
    const u8 colors[] = {1, 6, 3};
    const u8 *const names[] = {NULL, COMPOUND_STRING("Mega Evolution"), COMPOUND_STRING("Dynamax"),
                               COMPOUND_STRING("Tera charge"), COMPOUND_STRING("Terastallize")};
    FillWindowPixelBuffer(B_WIN_MSG, PIXEL_FILL(1));
    PutWindowTilemap(B_WIN_MSG);
    p = StringCopy(text, a->effect ? names[a->effect] : DevMoveName(a->move));
    p = StringCopy(p, COMPOUND_STRING("   F "));
    p = ConvertIntToDecimalStringN(p, a->frames, STR_CONV_MODE_LEFT_ALIGN, 4);
    p = StringCopy(p, COMPOUND_STRING("  OBJ "));
    ConvertIntToDecimalStringN(p, a->peakSprites, STR_CONV_MODE_LEFT_ALIGN, 2);
    AddTextPrinterParameterized3(B_WIN_MSG, FONT_SMALL, 0, 0, colors, TEXT_SKIP_DRAW, text);
    if (sLab.phase == FINISHED && a->stopped)
        StringCopy(text, COMPOUND_STRING("Time limit     A Retry    B Return"));
    else if (sLab.phase == FINISHED)
        StringCopy(text, COMPOUND_STRING("A Replay    L/R Move    B Return"));
    else if (sLab.paused || a->speed == 3)
    {
        p = StringCopy(text, COMPOUND_STRING("XY "));
        p = ConvertIntToDecimalStringN(p, a->posX, STR_CONV_MODE_LEFT_ALIGN, 3);
        p = StringCopy(p, COMPOUND_STRING("/"));
        p = ConvertIntToDecimalStringN(p, a->posY, STR_CONV_MODE_LEFT_ALIGN, 3);
        p = StringCopy(p, COMPOUND_STRING("   FX "));
        p = ConvertIntToDecimalStringN(p, a->effectX, STR_CONV_MODE_LEFT_ALIGN, 3);
        p = StringCopy(p, COMPOUND_STRING("/"));
        p = ConvertIntToDecimalStringN(p, a->effectY, STR_CONV_MODE_LEFT_ALIGN, 3);
        StringCopy(p, COMPOUND_STRING("   A Step"));
    }
    else
        StringCopy(text, COMPOUND_STRING("A Pause    L/R Move    B Return"));
    AddTextPrinterParameterized3(B_WIN_MSG, FONT_SMALL, 0, 15, colors, TEXT_SKIP_DRAW, text);
    CopyWindowToVram(B_WIN_MSG, COPYWIN_FULL);
}

static void PreviewVBlank(void)  /* ANIMATION_LAB_CONTROLS */
{
    // Keep battle OAM, DMA and palette transfers in their original order.
    // Only the active lab scene adds the key sampler to the battle callback.
    DevSampleInput();
    VBlankCB_Battle();
}

static void Launch(void)  /* ANIMATION_LAB_CONTROLS */
{
    struct DevScene *a = sLab.scene;
    u8 user = a->attacker;
    u8 target = user ^ 1;
    // The animation commands consult all three attacker/target pairs.
    // In particular, MegaSwapSprite reads the replacement from target.
    if (a->target && a->target <= 4)
        target = a->target - 1;
    else if (!a->target && GetBattlerMoveTargetType(user, a->move) == MOVE_TARGET_USER)  /* MOVE_TARGET_RESOLUTION */
        target = user;
    if (a->effect)
        target = user;
    gBattleAnimAttacker = gBattlerAttacker = user;
    gBattleAnimTarget = gBattlerTarget = target;
    gCurrentMove = gChosenMove = a->move;
    gAnimMoveTurn = a->turn;
    gAnimMovePower = gBattleMoves[a->move].power;
    gAnimMoveDmg = 60;
    gAnimFriendship = 255;
    gWeatherMoveAnim = gBattleWeather;
    gAnimDisableStructPtr = &gDisableStructs[user];
    // Take the baseline after health boxes and shadows have been created.
    // The counters report net changes, not a proof of a memory leak.
    sLab.baseline = SpriteCount(TRUE);
    sLab.tiles = UsedTiles();
    if (a->effect == 1)
    {
        // The scene was drawn with the original sprites. Change only the
        // scratch identity now so the script can swap it at the white flash.
        u16 mega = DevMegaTarget(a->species[user], a->variant);
        Actor(user)->box.species = mega;
        gBattleMons[user].species = mega;
    }
    LaunchBattleAnimation(a->effect ? ANIM_TYPE_GENERAL : ANIM_TYPE_MOVE,
                          a->effect ? sEffects[a->effect] : a->move);
    DevBeginInput();
    SetVBlankCallback(PreviewVBlank);
    sLab.phase = RUNNING;
    Sample();
    PlaybackText();
}

static void LeaveScene(bool8 replay)  /* ANIMATION_LAB_CONTROLS */
{
    struct DevScene *a = sLab.scene;
    // Stop all old writers before any buffers can be reused. This path
    // also runs when B interrupts a palette blend or a scanline effect.
    SetVBlankCallback(NULL);
    SetHBlankCallback(NULL);
    ScanlineEffect_Stop();
    ScanlineEffect_Clear();
    SetGpuReg(REG_OFFSET_DISPCNT, 0);
    ResetTasks();
    ClearBattleAnimationVars();
    gAnimScriptCallback = NULL;  /* ANIMATION_RESOURCES */
    ResetSpriteData();
    FreeAllSpritePalettes();
    FreeAllWindowBuffers();
    FreeMonSpritesGfx();
    FreeBattleSpritesData();
    FreeBattleResources();
    m4aMPlayVolumeControl(&gMPlayInfo_BGM, TRACKS_ALL, 256);
    memcpy(gPlayerParty, sLab.party[0], sizeof(gPlayerParty));
    memcpy(gEnemyParty, sLab.party[1], sizeof(gEnemyParty));
    gPlayerPartyCount = sLab.playerCount;
    gEnemyPartyCount = sLab.enemyCount;  /* EVEN_DOUBLE_TEAMS */
    // Restore field-facing state even on a mid-animation abort. Battle
    // memory was allocated for the preview and is no longer safe to read.
    gBattleTypeFlags = sLab.flags;
    gFieldStatuses = sLab.fieldStatuses;
    gBattlersCount = sLab.count;
    gAbsentBattlerFlags = sLab.absent;
    memcpy(gBattlerPositions, sLab.positions, sizeof(sLab.positions));
    memcpy(gBattlerPartyIndexes, sLab.indexes, sizeof(sLab.indexes));
    gBattleTerrain = sLab.terrain;
    gBattleWeather = sLab.weather;
    gBattleOutcome = sLab.result;
    gRngValue = sLab.mainRng;
    gRng2Value = sLab.altRng;
    gRngRogueValue = sLab.rogueRng;
    gMain.inBattle = FALSE;
    gDoingBattleAnim = FALSE;
    sLab.scene = NULL;
    // Heap-owned particles from interrupted scripts cannot safely run
    // their callbacks now. The field loader and each replay get a clean heap.
    ResetHeapAndRefreshSavePointers();  /* FOUR_SAVE_BLOCKS */
    if (replay)
        DevPlayScene(a);
    else
        DevResumeMenu();
}

static void NextMove(int dir)  /* ANIMATION_LAB_CONTROLS */
{
    struct DevScene *a = sLab.scene;
    // L/R always returns to move playback, even from a transformation.
    // Moves are a circular list. Zero is reserved for the empty slot.
    a->effect = 0;
    do
    {
        a->move = (a->move - 1 + dir + MOVES_COUNT_ALL - 1) % (MOVES_COUNT_ALL - 1) + 1;
    } while (!DevMoveName(a->move) || !DevMoveName(a->move)[0] || DevMoveName(a->move)[0] == EOS);
    LeaveScene(TRUE);
}

void CB2_DevPlayback(void)  /* ANIMATION_LAB_CONTROLS */
{
    struct DevScene *a = sLab.scene;
    // During reshow the standard battle VBlank still owns the screen.
    // Only consume the preview buffer after Launch installs PreviewVBlank.
    u16 keys = sLab.phase == WARMUP ? gMain.newKeysRaw : DevTakeInput();
    u16 stepKeys = keys | (gMain.newAndRepeatedKeys & ~gMain.newKeysRaw);
    // Always poll escape before checking the playback clock. A broken
    // script waiting for an effect must not trap the player in this scene.
    if (TEST_BUTTON(keys, B_BUTTON))
    {
        LeaveScene(FALSE);
        return;
    }
    if (TEST_BUTTON(keys, L_BUTTON | R_BUTTON))
    {
        NextMove(TEST_BUTTON(keys, L_BUTTON) ? -1 : 1);
        return;
    }
    if (sLab.phase == FINISHED)
    {
        if (TEST_BUTTON(keys, A_BUTTON | START_BUTTON))
        {
            LeaveScene(TRUE);
            return;
        }
        // A timed-out script must never continuously relaunch itself.
        if (!a->stopped && a->loop && ++sLab.delay >= 36)
        {
            if (a->loop == 2)
                NextMove(1);
            else
                LeaveScene(TRUE);
        }
        // A completed preview can breathe without ticking the script, tasks
        // or counters. Leave timeout and manually stepped frames untouched.
        if (!a->stopped && !sLab.paused && a->speed != 3)
        {
            UpdateBattlerIdles();  /* IDLE_PLAYBACK */
            BuildOamBuffer();
        }
        return;
    }
    if (sLab.phase == RUNNING)
    {
        if (TEST_BUTTON(keys, START_BUTTON))
        {
            LeaveScene(TRUE);
            return;
        }
        // Pause the command interpreter, sprites, palette and tasks as a
        // group. Advancing just the script could strand a waitforvisualfinish.
        if (a->speed == 3)
        {
            if (!TEST_BUTTON(keys, A_BUTTON) && !TEST_BUTTON(stepKeys, DPAD_RIGHT))
                return;
        }
        else
        {
            if (TEST_BUTTON(keys, A_BUTTON))
            {
                sLab.paused = !sLab.paused;
                PlaybackText();
                return;
            }
            if (sLab.paused && !TEST_BUTTON(stepKeys, DPAD_RIGHT))
                return;
            if (!sLab.paused && (++sLab.tick & ((1 << a->speed) - 1)))
                return;
        }
        if (gAnimScriptActive)  /* ANIMATION_RESOURCES */
            gAnimScriptCallback();
        ++a->frames;
    }
    AnimateSprites();
    BuildOamBuffer();
    RunTextPrinters();
    UpdatePaletteFade();
    RunTasks();
    if (sLab.phase == WARMUP)
    {
        // Avoid counting the field-to-battle fade as animation frames.
        if (!gPaletteFade.active && ++sLab.delay >= 5)
            Launch();
        return;
    }
    Sample();
    if (!gAnimScriptActive || a->frames >= 2400)
    {
        // Sample before releasing any graphics. A positive delta is worth
        // inspecting, especially for temporary sprites on spread attacks.
        a->stopped = gAnimScriptActive;
        a->extraSprites = max(0, (int)SpriteCount(FALSE) - sLab.baseline);
        a->extraTiles = max(0, (int)UsedTiles() - sLab.tiles);
        sLab.phase = FINISHED;
        sLab.delay = 0;
        PlaybackText();
    }
    else if (sLab.paused || a->speed == 3 || !(a->frames % 12))
        PlaybackText();
}

void DevPlayScene(struct DevScene *a)  /* ANIMATION_LAB_CONTROLS */
{
    // ReshowBattleScreenAfterMenu loads the same BGs, health boxes, shadows
    // and battler positions as a normal battle. Its last state hands control
    // to CB2_DevPlayback only while sLab.scene is live.
    SetVBlankCallback(NULL);
    SetHBlankCallback(NULL);
    ResetHeapAndRefreshSavePointers();  /* FOUR_SAVE_BLOCKS */
    ResetTasks();
    ResetSpriteData();
    ResetPaletteFade();
    memset(&sLab, 0, sizeof(sLab));
    // Set the marker before the first reshow callback. Until LeaveScene
    // clears it, battle targeting and reshow may consult this preview only.
    sLab.scene = a;
    memcpy(sLab.party[0], gPlayerParty, sizeof(gPlayerParty));
    memcpy(sLab.party[1], gEnemyParty, sizeof(gEnemyParty));
    sLab.playerCount = gPlayerPartyCount;
    sLab.enemyCount = gEnemyPartyCount;  /* EVEN_DOUBLE_TEAMS */
    sLab.flags = gBattleTypeFlags;
    sLab.fieldStatuses = gFieldStatuses;
    sLab.count = gBattlersCount;
    sLab.absent = gAbsentBattlerFlags;
    memcpy(sLab.positions, gBattlerPositions, sizeof(sLab.positions));
    memcpy(sLab.indexes, gBattlerPartyIndexes, sizeof(sLab.indexes));
    sLab.terrain = gBattleTerrain;
    sLab.weather = gBattleWeather;
    sLab.result = gBattleOutcome;
    sLab.mainRng = gRngValue;
    sLab.altRng = gRng2Value;
    sLab.rogueRng = gRngRogueValue;
    a->frames = a->peakSprites = a->peakTasks = a->extraSprites = a->extraTiles = 0;
    a->effectX = a->effectY = a->stopped = 0;
    gMain.inBattle = TRUE;
    gBattleTypeFlags = a->mode ? BATTLE_TYPE_DOUBLE : 0;
    gBattlersCount = a->mode ? 4 : 2;
    gBattleTerrain = BATTLE_TERRAIN_GRASS;
    gBattleWeather = sWeathers[a->weather];
    gBattleControllerExecFlags = 0;
    gBattleOutcome = gBattlerInMenuId = gAbsentBattlerFlags = 0;
    gFieldStatuses = 0;
    memset(&gBattleScripting, 0, sizeof(gBattleScripting));
    memset(gBattleMons, 0, sizeof(gBattleMons));
    memset(gDisableStructs, 0, sizeof(gDisableStructs));
    ClearBattleAnimationVars();
    // Use normal allocation order because several tasks dereference the
    // battle struct even when no damage or turn processing is requested.
    AllocateBattleResources();
    AllocateBattleSpritesData();
    AllocateMonSpritesGfx();
    memset(gEnemyParty, 0, sizeof(gEnemyParty));
    memset(gPlayerParty, 0, sizeof(gPlayerParty));
    gPlayerPartyCount = gEnemyPartyCount = gBattlersCount / 2;  /* EVEN_DOUBLE_TEAMS */
    for (u8 i = 0; i < 4; ++i)
    {
        struct Pokemon *m = Actor(i);
        gBattlerPositions[i] = i;
        gBattlerPartyIndexes[i] = i / 2;
        // A fixed identity keeps comparisons between builds repeatable.
        // Do not call encounter hooks, change Dex flags or award experience.
        m->box.species = a->species[i];
        m->box.personality = 1234 + i;
        m->box.isShiny = a->shiny;
        m->box.friendship = 255;
        m->box.pokeball = ITEM_POKE_BALL;
        m->box.experience = Rogue_ModifyExperienceTables(gSpeciesInfo[m->box.species].growthRate, 50);
        SetMonData(m, MON_DATA_NICKNAME, GetSpeciesName(m->box.species));  /* MON_DATA_ACCESS */
        SetMonMoveSlot(m, a->move, 0);
        CalculateMonStats(m);
        PokemonToBattleMon(m, &gBattleMons[i]);
    }
    // Reproduce the display setup only. Reshow initializes BGs and windows
    // itself, so calling InitBattleBgsVideo here would allocate them twice.
    SetGpuReg(REG_OFFSET_DISPCNT, DISPCNT_OBJWIN_ON | DISPCNT_WIN0_ON | DISPCNT_OBJ_ON | DISPCNT_OBJ_1D_MAP);
    // The battle loader spans multiple frames with palette transfers off.
    // Hide stale menu colors until its normal hardware fade takes over.
    // This also covers replay, move changes and a return from frame step.
    SetGpuReg(REG_OFFSET_BLDCNT, BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN);
    SetGpuReg(REG_OFFSET_BLDALPHA, 0);
    SetGpuReg(REG_OFFSET_BLDY, 16);
    // Reshow skips the intro slide that normally opens the battle windows.
    SetGpuReg(REG_OFFSET_WININ, WININ_WIN0_BG_ALL | WININ_WIN0_OBJ | WININ_WIN0_CLR);
    SetGpuReg(REG_OFFSET_WINOUT, WINOUT_WIN01_BG0 | WINOUT_WIN01_BG2 | WINOUT_WIN01_BG3 | WINOUT_WIN01_OBJ |
                                     WINOUT_WIN01_CLR | WINOUT_WINOBJ_BG_ALL | WINOUT_WINOBJ_OBJ |
                                     WINOUT_WINOBJ_CLR);
    gBattle_WIN0H = DISPLAY_WIDTH;
    gBattle_WIN0V = WIN_RANGE(80, 81);
    gBattle_WIN1H = gBattle_WIN1V = 0;
    ReshowBattleScreenAfterMenu();
}
#endif
