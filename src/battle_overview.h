// Read-only action-menu overlay. Pause both battle callbacks while open.
// The 20 KiB BG0 footprint is saved in the decompression scratch area
// plus 4 KiB of heap. Render one strip at a time to fit doubles battles.
#include "battle_util.h"
#include "decompress.h"
#include "gpu_regs.h"
#include "malloc.h"
#include "menu.h"
#include "pokemon_icon.h"

// Kleen | The color names below are palette indices. Change the RGB values in
// sOverviewColors to adjust the charcoal background, green boosts and red drops. The GBA
// uses 0 to 31 per channel.
enum { OV_HEADER = 1, OV_PANEL, OV_BODY, OV_INK, OV_TEXT, OV_MUTED,
       OV_ACCENT, OV_UP, OV_DOWN, OV_GOLD, OV_TRACK, OV_SELECTED };
static const u16 sOverviewColors[16] =
{
    RGB(4,4,5), RGB(4,4,5), RGB(6,6,8), RGB(5,5,6), RGB(3,3,4),
    RGB(31,31,31), RGB(22,23,26), RGB(16,19,31), RGB(10,29,21),
    RGB(31,13,15), RGB(31,25,12), RGB(10,10,13), RGB(10,12,24)
};

struct OverviewLine
{
    const u8 *name;
    u8 color, amount;
    bool8 layers;
};

struct BattleOverview
{
    MainCallback battle;
    IntrCallback vblank, hblank;
    u16 display, bg0, blend;
    u8 order[4], count, index, scroll, length;
    struct OverviewLine lines[64];
    u16 palette[5 * 16];
    u32 tail[0x1000 / 4];
    u32 strip[30 * 4 * 8];
};

static EWRAM_DATA struct BattleOverview *sOverview = NULL;

// Kleen | Each entry is one row in the right column. A zero amount hides the counter.
// Layers use x2 or x3, while timed effects use 2T or 3T.
static void OverviewAdd(const u8 *name, u8 color, u8 amount, bool8 layers)
{
    struct BattleOverview *o = sOverview;
    if (o->length < ARRAY_COUNT(o->lines))
        o->lines[o->length++] = (struct OverviewLine){name, color, amount, layers};
}

// Kleen | The labels need to outlive OverviewEffects. Each macro gives its text static
// storage because the menu keeps a pointer and prints the text again on later scrolls.
#define OV_LINE(name, color, amount) do { static const u8 label[] = _(name); OverviewAdd(label, color, amount, FALSE); } while (0)
#define OV_EFFECT(flag, name, timer) if (flag) OV_LINE(name, OV_TEXT, timer)
#define OV_HAZARD(flag, name, count) if (sideFlags & (flag)) { static const u8 label[] = _(name); OverviewAdd(label, OV_DOWN, count, TRUE); }

// Kleen | Build a fresh list when the selection changes. The first section follows the
// selected team, the middle section is shared, and the last section belongs to one battler.
// Scrolling only moves the visible slice.
static void OverviewEffects(u32 b)
{
    struct BattleOverview *o = sOverview;
    u32 side = GetBattlerSide(b), sideFlags = gSideStatuses[side];
    const struct SideTimer *t = &gSideTimers[side];
    const struct DisableStruct *d = &gDisableStructs[b];
    u32 status = gBattleMons[b].status1, vol = gBattleMons[b].status2;
    u32 other = gStatuses3[b], f = gFieldStatuses, weather = gBattleWeather;
    u8 time = (weather & (B_WEATHER_PRIMAL_ANY | B_WEATHER_SUN_PERMANENT | B_WEATHER_RAIN_PERMANENT
                | B_WEATHER_HAIL_PERMANENT | B_WEATHER_SNOW_PERMANENT | B_WEATHER_SANDSTORM_PERMANENT))
                ? 0 : gWishFutureKnock.weatherDuration;
    u8 terrain = f & STATUS_FIELD_TERRAIN_PERMANENT ? 0 : gFieldTimers.terrainTimer;
    u32 start;

    o->length = o->scroll = 0;
    if (side == B_SIDE_PLAYER)
        OV_LINE("YOUR SIDE", OV_ACCENT, 0);
    else
        OV_LINE("FOE SIDE", OV_ACCENT, 0);
    start = o->length;
    OV_EFFECT(sideFlags & SIDE_STATUS_REFLECT, "Reflect", t->reflectTimer);
    OV_EFFECT(sideFlags & SIDE_STATUS_LIGHTSCREEN, "Light Screen", t->lightscreenTimer);
    OV_EFFECT(sideFlags & SIDE_STATUS_AURORA_VEIL, "Aurora Veil", t->auroraVeilTimer);
    // Kleen | Read the same counter used by residual damage. A hit on turn one leaves three
    // ticks to display when the next action menu opens.
    if (t->wyrmfireTimer)
        OV_LINE("Wyrmfire", OV_GOLD, t->wyrmfireTimer);
    OV_HAZARD(SIDE_STATUS_STEALTH_ROCK, "Stealth Rock", 0);
    OV_HAZARD(SIDE_STATUS_SPIKES, "Spikes", t->spikesAmount);
    OV_HAZARD(SIDE_STATUS_TOXIC_SPIKES, "Toxic Spikes", t->toxicSpikesAmount);
    OV_HAZARD(SIDE_STATUS_STICKY_WEB, "Sticky Web", 0);
    OV_HAZARD(SIDE_STATUS_STEELSURGE, "Steelsurge", 0);
    OV_EFFECT(sideFlags & SIDE_STATUS_TAILWIND, "Tailwind", t->tailwindTimer);
    OV_EFFECT(sideFlags & SIDE_STATUS_SAFEGUARD, "Safeguard", t->safeguardTimer);
    OV_EFFECT(sideFlags & SIDE_STATUS_MIST, "Mist", t->mistTimer);
    OV_EFFECT(sideFlags & SIDE_STATUS_LUCKY_CHANT, "Lucky Chant", t->luckyChantTimer);
    OV_EFFECT(sideFlags & SIDE_STATUS_RAINBOW, "Rainbow", t->rainbowTimer);
    OV_EFFECT(sideFlags & SIDE_STATUS_SWAMP, "Swamp", t->swampTimer);
    OV_EFFECT(sideFlags & SIDE_STATUS_SEA_OF_FIRE, "Sea of Fire", t->seaOfFireTimer);
    OV_EFFECT(sideFlags & SIDE_STATUS_DAMAGE_NON_TYPES, "G-Max damage", t->damageNonTypesTimer);
    if (o->length == start)
        OV_LINE("Clear", OV_MUTED, 0);

    // Kleen | Show the real weather and terrain here. Mega Sol and Teravolt simulate
    // conditions for a move without changing the field either team sees.
    OV_LINE("FIELD", OV_ACCENT, 0);
    start = o->length;
    OV_EFFECT(weather & B_WEATHER_SUN, "Sunlight", time);
    OV_EFFECT(weather & B_WEATHER_RAIN, "Rain", time);
    OV_EFFECT(weather & B_WEATHER_SANDSTORM, "Sandstorm", time);
    OV_EFFECT(weather & B_WEATHER_SNOW, "Snow", time);
    OV_EFFECT(weather & B_WEATHER_HAIL, "Hail", time);
    OV_EFFECT(weather & B_WEATHER_STRONG_WINDS, "Strong winds", 0);
    OV_EFFECT(f & STATUS_FIELD_ELECTRIC_TERRAIN, "Electric Terrain", terrain);
    OV_EFFECT(f & STATUS_FIELD_GRASSY_TERRAIN, "Grassy Terrain", terrain);
    OV_EFFECT(f & STATUS_FIELD_MISTY_TERRAIN, "Misty Terrain", terrain);
    OV_EFFECT(f & STATUS_FIELD_PSYCHIC_TERRAIN, "Psychic Terrain", terrain);
    OV_EFFECT(f & STATUS_FIELD_TRICK_ROOM, "Trick Room", gFieldTimers.trickRoomTimer);
    OV_EFFECT(f & STATUS_FIELD_MAGIC_ROOM, "Magic Room", gFieldTimers.magicRoomTimer);
    OV_EFFECT(f & STATUS_FIELD_WONDER_ROOM, "Wonder Room", gFieldTimers.wonderRoomTimer);
    OV_EFFECT(f & STATUS_FIELD_GRAVITY, "Gravity", gFieldTimers.gravityTimer);
    OV_EFFECT(f & STATUS_FIELD_MUDSPORT, "Mud Sport", gFieldTimers.mudSportTimer);
    OV_EFFECT(f & STATUS_FIELD_WATERSPORT, "Water Sport", gFieldTimers.waterSportTimer);
    OV_EFFECT(f & STATUS_FIELD_FAIRY_LOCK, "Fairy Lock", gFieldTimers.fairyLockTimer);
    if (o->length == start)
        OV_LINE("Clear", OV_MUTED, 0);

    OV_LINE("POKéMON", OV_ACCENT, 0);
    start = o->length;
    OV_EFFECT(status & STATUS1_SLEEP, "Asleep", 0);
    OV_EFFECT(status & STATUS1_BURN, "Burned", 0);
    OV_EFFECT(status & STATUS1_PARALYSIS, "Paralyzed", 0);
    OV_EFFECT(status & STATUS1_FREEZE, "Frozen", 0);
    OV_EFFECT(status & STATUS1_FROSTBITE, "Frostbite", 0);
    OV_EFFECT(status & STATUS1_POISON, "Poisoned", 0);
    OV_EFFECT(status & STATUS1_TOXIC_POISON, "Badly poisoned", 0);
    OV_EFFECT(vol & STATUS2_CONFUSION, "Confusion", 0);
    OV_EFFECT(vol & STATUS2_SUBSTITUTE, "Substitute", 0);
    OV_EFFECT(vol & STATUS2_FOCUS_ENERGY_ANY, "Focus Energy", 0);
    OV_EFFECT(vol & STATUS2_CURSED, "Curse", 0);
    OV_EFFECT(vol & STATUS2_WRAPPED, "Trapped", 0);
    OV_EFFECT(vol & STATUS2_INFATUATION, "Infatuation", 0);
    OV_EFFECT(vol & STATUS2_TORMENT, "Torment", 0);
    OV_EFFECT(vol & STATUS2_NIGHTMARE, "Nightmare", 0);
    OV_EFFECT(other & STATUS3_LEECHSEED, "Leech Seed", 0);
    OV_EFFECT(other & STATUS3_YAWN, "Drowsy", 0);
    OV_EFFECT(other & STATUS3_ROOTED, "Ingrain", 0);
    OV_EFFECT(other & STATUS3_AQUA_RING, "Aqua Ring", 0);
    OV_EFFECT(other & STATUS3_MAGNET_RISE, "Magnet Rise", d->magnetRiseTimer);
    OV_EFFECT(other & STATUS3_GASTRO_ACID, "Gastro Acid", 0);
    OV_EFFECT(other & STATUS3_HEAL_BLOCK, "Heal Block", d->healBlockTimer);
    OV_EFFECT(other & STATUS3_PERISH_SONG, "Perish Song", d->perishSongTimer);
    OV_EFFECT(gStatuses4[b] & STATUS4_SALT_CURE, "Salt Cure", 0);
    OV_EFFECT(gStatuses4[b] & STATUS4_SYRUP_BOMB, "Syrup Bomb", 0);
    OV_EFFECT(d->tauntTimer, "Taunt", d->tauntTimer);
    OV_EFFECT(d->encoreTimer, "Encore", d->encoreTimer);
    OV_EFFECT(d->disableTimer, "Disable", d->disableTimer);
    if (o->length == start)
        OV_LINE("Clear", OV_MUTED, 0);
}
#undef OV_HAZARD
#undef OV_EFFECT
#undef OV_LINE

// Kleen | Use the small game font on a transparent background. TEXT_SKIP_DRAW writes into
// the temporary strip so we can transfer many labels together.
static void OverviewText(u32 x, u32 y, u8 fg, const u8 *str)
{
    u8 colors[] = {0, fg, OV_INK};
    AddTextPrinterParameterized3(0, FONT_SMALL, x, y, colors, TEXT_SKIP_DRAW, str);
}

// Kleen | Each byte holds two four-bit pixels. PIXEL_FILL puts the same color in both
// halves, including along the edges of a tiny arrow.
static void OverviewRect(u32 x, u32 y, u32 w, u32 h, u8 color)
{
    FillWindowPixelRect(0, PIXEL_FILL(color), x, y, w, h);
}

// Kleen | The engine stores neutral as 6. Subtracting 6 gives the stages a player expects,
// from -6 through +6. The arrow shows the sign and each filled pip represents one stage.
static void OverviewStat(u32 b, u32 row, u32 y)
{
    static const u8 stats[] = {STAT_ATK, STAT_DEF, STAT_SPATK, STAT_SPDEF, STAT_SPEED, STAT_ACC, STAT_EVASION};
    static const u8 names[][10] = {_("Attack"), _("Defense"), _("Sp. Atk"), _("Sp. Def"), _("Speed"), _("Accuracy"), _("Evasion")};
    s32 stage = gBattleMons[b].statStages[stats[row]] - DEFAULT_STAT_STAGE;
    u32 magnitude = stage < 0 ? -stage : stage, i;
    u8 number[4];
    u8 color = stage > 0 ? OV_UP : stage < 0 ? OV_DOWN : OV_MUTED;
    OverviewText(7, y + 1, OV_TEXT, names[row]);
    if (stage)
    {
        // Seven-pixel triangular arrow with a short stem.
        for (i = 0; i < 4; i++)
            OverviewRect(59 - i, y + (stage > 0 ? 5 + i : 11 - i), 1 + 2 * i, 1, color);
        OverviewRect(58, y + (stage > 0 ? 9 : 5), 3, 3, color);
    }
    ConvertIntToDecimalStringN(number, magnitude, STR_CONV_MODE_LEFT_ALIGN, 1);
    OverviewText(66, y + 1, color, number);
    for (i = 0; i < 6; i++)
        OverviewRect(77 + 4*i, y + 5, 3, 7, i < magnitude ? color : OV_TRACK);
}

// Kleen | The screen fits seven lines beside the seven stats. Add the scroll offset before
// reading the entry. The gold value is aligned against the right edge even when a timer has
// two digits.
static void OverviewEffectRow(u32 row, u32 y)
{
    struct BattleOverview *o = sOverview;
    u32 idx = o->scroll + row;
    if (idx < o->length)
    {
        struct OverviewLine *line = &o->lines[idx];
        u8 number[10], *end;
        OverviewText(114, y + 1, line->color, line->name);
        if (line->amount)
        {
            end = number;
            if (line->layers)
                end = StringCopy(end, COMPOUND_STRING("x"));
            end = ConvertIntToDecimalStringN(end, line->amount, STR_CONV_MODE_LEFT_ALIGN, 3);
            if (!line->layers)
                StringCopy(end, COMPOUND_STRING("T"));
            OverviewText(230 - GetStringWidth(FONT_SMALL, number, 0), y + 1, OV_GOLD, number);
        }
    }
    // Kleen | The scrollbar is 112 pixels tall. Scale both ends of the visible range to
    // that height so the thumb gets shorter as the list grows.
    if (o->length > 7)
    {
        u32 i, top = 112 * o->scroll / o->length, end = 112 * (o->scroll + 7) / o->length;
        for (i = 0; i < 16; i++)
        {
            u32 p = row * 16 + i;
            OverviewRect(235, y + i, 2, 1, p >= top && p < end ? OV_ACCENT : OV_TRACK);
        }
    }
}

// Kleen | Show the disguise while Illusion is intact. Reading the existing illusion record
// here avoids setting up a new disguise just because the player opened a menu.
static u16 OverviewSpecies(u32 b)
{
    struct Pokemon *illusion = gBattleStruct->illusion[b].mon;
    if (gBattleStruct->illusion[b].on && !gBattleStruct->illusion[b].broken && illusion != NULL)
        return GetMonData(illusion, MON_DATA_SPECIES, NULL);
    return gBattleMons[b].species;
}

// BG0 map uses tiles 0..39 (20 rows of 32 entries). Pixel data follows.
// Kleen | The screen is 240 by 160 pixels. A full window would take 19,200 bytes. Borrow
// window 0 to draw five strips of 32 pixels each, then give the game its original window
// back.
static void OverviewDraw(bool32 first)
{
    struct BattleOverview *o = sOverview;
    struct Window saved = gWindows[0];
    u32 b = o->order[o->index], i, j, x, y, row;
    u16 *map = (u16 *)VRAM;
    u8 *dest = (u8 *)VRAM + 40 * 32;
    u16 species = OverviewSpecies(b);
    u8 *strip = (u8 *)o->strip;

    gWindows[0].window = (struct WindowTemplate){.width = 30, .height = 4};
    gWindows[0].tileData = strip;
    if (first)
    {
        for (y = 0; y < 20; y++)
            for (x = 0; x < 30; x++)
                map[y * 32 + x] = 40 + y * 30 + x;
        CpuCopy16(sOverviewColors, (void *)BG_PLTT, 32);
    }
    FillWindowPixelBuffer(0, PIXEL_FILL(OV_HEADER));
    OverviewText(8, 1, OV_TEXT, GetSpeciesName(species));
    if (GetBattlerSide(b) == B_SIDE_PLAYER)
        OverviewText(8, 15, OV_UP, GetBattlerPosition(b) == B_POSITION_PLAYER_LEFT ? COMPOUND_STRING("Ally 1") : COMPOUND_STRING("Ally 2"));
    else
        OverviewText(8, 15, OV_DOWN, GetBattlerPosition(b) == B_POSITION_OPPONENT_LEFT ? COMPOUND_STRING("Foe 1") : COMPOUND_STRING("Foe 2"));

    // Kleen | Each icon occupies four by four tiles. It has its own palette, so a
    // shiny-looking effect or a text color cannot recolor all four portraits.
    for (i = 0; first && i < o->count; i++)
    {
        u32 id = o->order[i];
        u16 sp = OverviewSpecies(id);
        const u8 *icon = GetMonIconPtr(sp, gBattleMons[id].personality, GetBattlerGender(id));
        x = 30 - 4 * (o->count - i);
        CpuCopy16(GetValidMonIconPalettePtr(sp), (void *)(BG_PLTT + 32 * (i + 1)), 32);
        for (y = 0; y < 4; y++)
        {
            CpuCopy32(icon + 128 * y, strip + 32 * (30 * y + x), 128);
            for (j = 0; j < 4; j++)
                map[y * 32 + x + j] |= (i + 1) << 12;
        }
    }
    // Icon pixels and palettes stay in place while the selection moves.
    for (y = 0; y < 4; y++)
        CpuFastCopy(strip + y * 960, dest + y * 960, (first ? 30 : 30 - 4 * o->count) * 32);
    dest += sizeof(o->strip);
    for (row = 0; row < 8; row += 2)
    {
        FillWindowPixelBuffer(0, PIXEL_FILL(OV_BODY));
        OverviewRect(0, 0, 106, 32, OV_PANEL);
        OverviewRect(106, 0, 2, 32, OV_HEADER);
        // Kleen | The blue line sits just below the selected portrait. The icons are packed
        // against the right edge in both singles and doubles.
        if (row == 0)
            OverviewRect((30 - 4 * (o->count - o->index)) * 8, 0, 32, 2, OV_ACCENT);
        for (j = 0; j < 2 && row + j < 7; j++)
        {
            OverviewStat(b, row + j, 16 * j);
            OverviewEffectRow(row + j, 16 * j);
        }
        if (row == 6)
        {
            OverviewRect(0, 16, 240, 16, OV_HEADER);
            OverviewText(7, 17, OV_TEXT, COMPOUND_STRING("{LEFT_ARROW}{RIGHT_ARROW} Pokémon"));
            if (o->length > 7)
                OverviewText(86, 17, OV_TEXT, COMPOUND_STRING("{UP_ARROW}{DOWN_ARROW} Scroll"));
            OverviewRect(190, 18, 12, 12, OV_SELECTED);
            OverviewText(193, 17, OV_TEXT, COMPOUND_STRING("B"));
            OverviewText(206, 17, OV_TEXT, COMPOUND_STRING("Back"));
        }
        CpuFastCopy(strip, dest, sizeof(o->strip));
        dest += sizeof(o->strip);
    }
    gWindows[0] = saved;
}

// Kleen | B always comes here. Restore battle graphics and scrolling before handing control
// back to the battle. No choice is sent to the battle engine, so the highlighted action
// stays selected.
static void OverviewClose(void)
{
    struct BattleOverview *o = sOverview;
    SetGpuReg(REG_OFFSET_DISPCNT, 0);
    CpuFastCopy(gDecompressionBuffer, (void *)VRAM, 0x4000);
    CpuFastCopy(o->tail, (void *)(VRAM + 0x4000), sizeof(o->tail));
    CpuCopy16(o->palette, (void *)BG_PLTT, sizeof(o->palette));
    SetGpuReg(REG_OFFSET_BG0CNT, o->bg0);
    SetGpuReg(REG_OFFSET_BG0HOFS, gBattle_BG0_X);
    SetGpuReg(REG_OFFSET_BG0VOFS, gBattle_BG0_Y);
    SetGpuReg(REG_OFFSET_BLDCNT, o->blend);
    SetGpuReg(REG_OFFSET_DISPCNT, o->display);
    SetVBlankCallback(o->vblank);
    SetHBlankCallback(o->hblank);
    gMain.callback1 = o->battle;
    gMain.callback2 = BattleMainCB2;
    FREE_AND_SET_NULL(sOverview);
    PlaySE(SE_SELECT);
}

// Kleen | Handle B first so it wins even when a direction is held. Left and Right wrap
// through the visible icons. Up and Down stop at the ends of the effect list.
static void OverviewInput(void)
{
    struct BattleOverview *o = sOverview;
    if (JOY_NEW(B_BUTTON))
    {
        OverviewClose();
        return;
    }
    if (JOY_REPEAT(DPAD_LEFT | DPAD_RIGHT))
    {
        o->index = (o->index + (JOY_REPEAT(DPAD_RIGHT) ? 1 : o->count - 1)) % o->count;
        OverviewEffects(o->order[o->index]);
    }
    else if (JOY_REPEAT(DPAD_UP) && o->scroll)
        o->scroll--;
    else if (JOY_REPEAT(DPAD_DOWN) && o->scroll + 7 < o->length)
        o->scroll++;
    else
        return;
    PlaySE(SE_SELECT);
    OverviewDraw(FALSE);
}

// Kleen | Take a snapshot before replacing BG0. Pause battle logic and rendering together
// so the turn stays put and the battle cannot overwrite the menu during a screen refresh.
static void OverviewOpen(u32 battler)
{
    // Kleen | Group allies first and opponents second. The engine normally alternates teams
    // by battler ID, so walking the raw IDs would jump across the field.
    static const u8 positions[] = {B_POSITION_PLAYER_LEFT, B_POSITION_PLAYER_RIGHT,
                                   B_POSITION_OPPONENT_LEFT, B_POSITION_OPPONENT_RIGHT};
    struct BattleOverview *o;
    u32 i;
    if (gPaletteFade.active || IsDma3ManagerBusyWithBgCopy() || sOverview)
        return;
    o = AllocZeroed(sizeof(*o));
    if (!o)
        return;
    for (i = 0; i < ARRAY_COUNT(positions); i++)
    {
        u32 id;
        if (!(gBattleTypeFlags & BATTLE_TYPE_DOUBLE) && positions[i] >= 2)
            continue;
        id = GetBattlerAtPosition(positions[i]);
        if (id >= gBattlersCount || !IsBattlerAlive(id))
            continue;
        if (id == battler)
            o->index = o->count;
        o->order[o->count++] = id;
    }
    if (!o->count)
    {
        Free(o);
        return;
    }
    sOverview = o;
    o->battle = gMain.callback1;
    o->vblank = gMain.vblankCallback;
    o->hblank = gMain.hblankCallback;
    o->display = GetGpuReg(REG_OFFSET_DISPCNT);
    o->bg0 = GetGpuReg(REG_OFFSET_BG0CNT);
    o->blend = GetGpuReg(REG_OFFSET_BLDCNT);
    gMain.callback1 = NULL;
    gMain.callback2 = OverviewInput;
    SetVBlankCallback(NULL);
    SetHBlankCallback(NULL);
    SetGpuReg(REG_OFFSET_DISPCNT, 0);
    // Kleen | Save the first 16 KiB in the existing scratch buffer and the last 4 KiB in
    // the menu allocation. Only the five background palettes we replace need a backup.
    CpuFastCopy((void *)VRAM, gDecompressionBuffer, 0x4000);
    CpuFastCopy((void *)(VRAM + 0x4000), o->tail, sizeof(o->tail));
    CpuCopy16((void *)BG_PLTT, o->palette, sizeof(o->palette));
    SetGpuReg(REG_OFFSET_BG0CNT, 0);
    SetGpuReg(REG_OFFSET_BG0HOFS, 0);
    SetGpuReg(REG_OFFSET_BG0VOFS, 0);
    SetGpuReg(REG_OFFSET_BLDCNT, 0);
    OverviewEffects(o->order[o->index]);
    OverviewDraw(TRUE);
    SetGpuReg(REG_OFFSET_DISPCNT, DISPCNT_BG0_ON);
    PlaySE(SE_SELECT);
}
