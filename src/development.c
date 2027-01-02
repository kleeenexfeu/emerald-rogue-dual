#include "global.h"
#include "development.h"
// Kleen | Start and its shortcuts follow the build, even on saves that
// previously hid Debug. Leave the reserved save word untouched.
bool8 DebugMenuEnabled(void)  /* DEBUG_MENU_ACCESS */
{
    return ROGUE_DEBUG_ACTIVE && DEBUG_OVERWORLD_MENU;
}

#if defined(ROGUE_DEBUG) || DEV_MENU_ENABLED
#include "config/za_megas.h"
#include "battle.h"
#include "battle_main.h"
#include "bg.h"
#include "data.h"
#include "gpu_regs.h"
#include "innate.h"
#include "item.h"
#include "main.h"
#include "malloc.h"
#include "characters.h"
#include "menu.h"
#include "overworld.h"
#include "palette.h"
#include "pokemon.h"
#include "pokemon_summary_screen.h"
#include "rogue.h"
#include "rogue_baked.h"
#include "rogue_followmon.h"
#include "rogue_ridemon.h"
#include "rogue_save.h"
#include "rogue_gifts.h"
#include "scanline_effect.h"
#include "sprite.h"
#include "string_util.h"
#include "task.h"
#include "text.h"
#include "window.h"
#include "constants/moves.h"
#include "constants/rgb.h"
#include "constants/abilities.h"

#define S(str) COMPOUND_STRING(str)
struct Page
{
    const u8 *name;
    u8 first;
};
static const struct Page sPages[] = {
    {S("Identity"), D_SPECIES}, {S("Traits"), D_SLOT}, {S("Moves"), D_MOVE1},  {S("Base bonus"), D_HP},
    {S("IVs"), D_HP},           {S("EVs"), D_HP},      {S("Details"), D_TERA}, {S("Training"), D_PP1},
    {S("Scene"), D_ANIM},       {S("Cast"), D_USER1},  {S("Playback"), D_RATE}};
static const u8 *const sLabels[] = {S("Species ID"),  /* ANIMATION_LAB_CONTROLS */
                                    S("Level"),
                                    S("Shiny"),
                                    S("Gender"),
                                    S("Nature"),
                                    S("Friendship"),
                                    S("Ability index"),
                                    S("Custom ability"),
                                    S("Custom innate"),  /* DUAL_ABILITY_LOGIC */
                                    S("Innate unlock"),
                                    S("First type"),
                                    S("Second type"),
                                    S("Move 1"),
                                    S("Move 2"),
                                    S("Move 3"),
                                    S("Move 4"),
                                    S("Held item"),
                                    S("Ball"),
                                    S("HP"),
                                    S("Attack"),
                                    S("Defense"),
                                    S("Speed"),
                                    S("Sp. Atk"),
                                    S("Sp. Def"),
                                    S("Tera type"),
                                    S("G-Max factor"),
                                    S("Met level"),
                                    S("PC marks"),
                                    S("Heal fully"),
                                    S("Swap to slot"),
                                    S("Move ID"),
                                    S("Battle"),
                                    S("Attacker"),
                                    S("Target"),
                                    S("Weather"),
                                    S("Play"),
                                    S("Player left"),
                                    S("Foe left"),
                                    S("Player right"),
                                    S("Foe right"),
                                    S("Shiny"),
                                    S("Mega stone"),
                                    S("Speed"),
                                    S("Repeat"),
                                    S("Move phase"),
                                    S("Last frames"),
                                    S("Peak OBJ / tasks"),
                                    S("Extra OBJ / tiles"),
                                    S("PP Ups 1"),
                                    S("PP Ups 2"),
                                    S("PP Ups 3"),
                                    S("PP Ups 4"),
                                    S("Max all IVs"),
                                    S("Clear all EVs"),
                                    S("Minutes left"), S("Rarity"), S("Type 1"), S("Type 2"), S("Convert")};
static const u8 *const sNames[] = {S("Player L"), S("Foe L"), S("Player R"), S("Foe R")};
static const u8 *const sTargets[] = {S("Auto"),  S("Player L"),  S("Foe L"),      S("Player R"),  /* PARTY_EDITING */
                                     S("Foe R"), S("Both foes"), S("Foes + ally")};
static const u8 *const sWeather[] = {S("Clear"), S("Rain"), S("Sun"), S("Sand"), S("Hail"), S("Snow")};
static const u8 *const sEffects[] = {S("Move"), S("Mega Evolution"), S("Dynamax"), S("Tera charge"),
                                     S("Terastallize")};
static const u8 *const sRates[] = {S("Normal"), S("Half speed"), S("Quarter speed"), S("Frame step")};
static const u8 *const sLoops[] = {S("Once"), S("Loop"), S("Next move")};
static const struct BgTemplate sBg = {.bg = 0, .charBaseIndex = 0, .mapBaseIndex = 31};
static const struct WindowTemplate sWindow[] = {
    {.bg = 0, .width = 30, .height = 20, .paletteNum = 0, .baseBlock = 1}, DUMMY_WIN_TEMPLATE};
static const u16 sColors[16] = {RGB(3, 5, 9),    RGB(4, 6, 11),   RGB(29, 31, 31),  /* PARTY_EDITING */
                                RGB(6, 10, 15),  RGB(8, 28, 24),  RGB(5, 13, 16),
                                RGB(18, 23, 26), RGB(31, 25, 11), RGB(12, 18, 24)};
// This storage survives callback changes. The first six entries are a private
// draft. The lab borrows the real party arrays only after taking its own copy.
// Never store a menu window, sprite or heap pointer across scene transitions.
enum
{
    FILTER_LETTER,
    FILTER_GROUP,
    FILTER_TYPE,  /* EDITOR_FILTERS */
    FILTER_CLASS,
    FILTER_COUNT
};
struct Search
{
    u8 values[FILTER_COUNT];
};
enum
{
    DIALOG_NONE,
    DIALOG_LIST,
    DIALOG_APPLY,
    DIALOG_DISCARD,
    DIALOG_FILTER
};

static EWRAM_DATA struct
{
    union
    {
        struct Pokemon party[PARTY_SIZE];
        struct
        {
            struct UniqueMon uniques[DYNAMIC_UNIQUE_MON_COUNT];  /* UNIQUE_PC_MENU */
            // Kleen | Reuse the party buffer. Timer overrides belong to
            // this screen only, never to the saved encounter records.
            u8 timerEdits, lastMinute;
        };
    };
    u32 holdStart, lastStep;
    u16 arrow;
    u8 unique, enabled;
    struct DevScene scene;  /* ANIMATION_LAB_CONTROLS */
    u16 pick;
    u8 page, row, slot, dialog, swap, dirty;
    const u8 *notice;
    // Results belong only to an open picker. The pending copy lets B leave
    // the previous search and cursor untouched while changing conditions.
    struct Search filter, pending;
    u16 *results;
    u16 matches, cursor;
    u8 filterRow;
} sDev = {0};

#ifdef ROGUE_DEBUG
// Use ROM text and a single reused window. Each line has its own row so
// paging never starts a text task or holds a pointer to a previous page.
enum { GUIDE_START, GUIDE_FIELD, GUIDE_ROGUE, GUIDE_SPRITES, GUIDE_BATTLE,
       GUIDE_LAB, GUIDE_PLAY, GUIDE_EDIT, GUIDE_UNIQUE, GUIDE_FIND, GUIDE_SAFE, GUIDE_COUNT };
struct GuidePage
{
    const u8 *title;
    const u8 *lines[6];
};
static const struct GuidePage sGuide[GUIDE_COUNT] =
{
    [GUIDE_START] = {S("How to Debug"), {
        S("START opens the field menu."),
        S("Choose Debug to open the grid."),
        S("Shortcut  Hold R and press START."),
        S("Use all four directions to move."),
        S("A opens a tool. B goes back."),
        S("Only debug builds show these tools.")}},
    [GUIDE_FIELD] = {S("Field tools"), {
        S("Utilities has maps, warps and weather."),
        S("Rogue Utils has run and team tools."),
        S("Party/Boxes manages stored Pokémon."),
        S("Give X adds items or Pokémon."),
        S("Scripts runs special events. Sound"),
        S("opens the game's audio test list.")}},
    [GUIDE_ROGUE] = {S("Rogue Settings"), {
        S("Left/Right changes the selected row."),
        S("Use L/R to jump through the list."),
        S("INFO PANEL adds extra details to"),
        S("Start. Use L/R there to change tabs."),
        S("B returns to the main config page."),
        S("Save & Exit returns to the field.")}},
    [GUIDE_SPRITES] = {S("Pokémon Sprites"), {
        S("Or press SELECT in a field summary."),
        S("Left/Right picks a digit. Up/Down"),
        S("changes species. A opens more tools."),
        S("L plays back art. R plays front art."),
        S("START toggles shiny. SELECT changes"),
        S("gender where available. B backs out.")}},
    [GUIDE_BATTLE] = {S("Battle Debug"), {
        S("At Fight / Bag, press SELECT."),
        S("With L=A, hold R and press SELECT."),
        S("L/R changes battler. A opens a row."),
        S("B backs out. SELECT exits the list."),
        S("A here toggles auto-open once at"),
        S("your next solo battle command.")}},
    [GUIDE_LAB] = {S("Animation Lab"), {  /* ANIMATION_LAB_CONTROLS */
        S("Scene sets move, sides and weather."),
        S("A lists moves. SELECT jumps families."),
        S("Use L/R for Cast and Playback."),
        S("Cast sets species and Mega branch."),
        S("Pick a compatible user for a Mega."),
        S("START plays with temporary actors.")}},
    [GUIDE_PLAY] = {S("Playback"), {
        S("A pauses. Right steps while paused."),
        S("In Frame step mode A advances once."),
        S("START replays. L/R changes moves."),
        S("B stops and returns to setup."),
        S("Playback shows frames, peak sprites"),
        S("and any extra sprite or tile count.")}},
    [GUIDE_EDIT] = {S("Party Editor"), {  /* PARTY_EDITING */
        S("SELECT changes mon. L/R turns pages."),
        S("Hold arrows to speed through species."),
        S("START then A applies the whole draft."),
        S("B then A discards unapplied changes."),
        S("Dismount before changing ride art."),
        S("Save normally to keep your edits.")}},
    [GUIDE_UNIQUE] = {S("Unique Editor"), {  /* UNIQUE_EDITING */
        S("Edit active slots from Bill's Lab."),  /* UNIQUE_PC_MENU */
        S("SELECT switches slots. L/R flips pages."),
        S("Move 1 and 2 can set type 1 and 2."),
        S("Pick up to two +30 bonuses."),
        S("START then A applies all drafts."),
        S("Save normally. B cancels edits.")}},
    [GUIDE_FIND] = {S("Filtering lists"), {  /* EDITOR_FILTERS */
        S("Press A on a move, species, ability"),
        S("or item, then SELECT for filters."),
        S("Combine initial, type and category."),
        S("A searches. SELECT clears filters."),
        S("In results Left/Right moves by 7."),
        S("L/R jumps 50. A picks. B cancels.")}},
    [GUIDE_SAFE] = {S("Before changing data"), {
        S("Back up the save before testing."),
        S("Flags & Vars may change story state."),
        S("Fill can overwrite boxes or pockets."),
        S("Most native edits apply immediately."),
        S("Use Continue after switching builds."),
        S("Old emulator states can crash.")}},
};
static EWRAM_DATA u8 sGuidePage = 0;
// Temporary by design. A reboot or a new ROM must not inherit a request.
static EWRAM_DATA bool8 sDebugNextBattle = FALSE;
#endif

// Function-local text can outlive a switch arm. Keep it in ROM.
#undef S
#define S(x)                                                                                                 \
    ({                                                                                                       \
        static const u8 text[] = _(x);                                                                       \
        text;                                                                                                \
    })
static bool8 Lab(void)  /* ANIMATION_LAB_CONTROLS */
{
    return sDev.page >= SCENE;
}
static u8 UniqueField(u8 row);  /* UNIQUE_EDITING */
static u8 Field(void)  /* PARTY_EDITING */
{
    if (sDev.unique)
        return UniqueField(sDev.row);
    return sPages[sDev.page].first + sDev.row;
}
static struct Pokemon *Draft(void)
{
    return &sDev.party[sDev.slot];
}

static void Print(u8 x, u8 y, u8 color, const u8 *str)  /* PARTY_EDITING */
{
    u8 colors[] = {0, color, 0};
    AddTextPrinterParameterized3(0, FONT_SMALL, x, y, colors, TEXT_SKIP_DRAW, str);
}

static u8 *Num(u8 *buf, u16 n)
{
    return ConvertIntToDecimalStringN(buf, n, STR_CONV_MODE_LEFT_ALIGN, 5);
}

static void Pair(u8 *buf, u16 n, u16 m)  /* PARTY_EDITING */
{
    Num(StringCopy(Num(buf, n), S(" / ")), m);
}

static bool8 IsSpeciesField(u8 f)  /* PARTY_EDITING */
{
    return f == D_SPECIES || (f >= D_USER1 && f <= D_FOE2);
}
// Z-Moves have empty slots in gMoveNames. Always use their own table for
// browsing, drawing and advancing, so a valid Z animation is never skipped.
// Max and G-Max moves share a table with full names and a common base ID.
const u8 *DevMoveName(u16 move)
{
    if (move >= FIRST_MAX_MOVE && move <= LAST_MAX_MOVE)
        return gMaxMoveNames[move - FIRST_MAX_MOVE];
    if (move >= FIRST_Z_MOVE && move <= LAST_Z_MOVE)
        return gZMoveNames[move - FIRST_Z_MOVE];
    return move < MOVES_COUNT ? gMoveNames[move] : gMoveNames[MOVE_NONE];
}

static bool8 IsMoveField(u8 f)  /* PARTY_EDITING */
{
    return f == D_ANIM || (f >= D_MOVE1 && f <= D_MOVE4);
}
static bool8 HasList(u8 f)  /* PARTY_EDITING */
{
    return IsSpeciesField(f) || IsMoveField(f) || f == D_ITEM || f == D_BALL || f == D_INNATE ||
           f == D_ABILITY || f == D_NATURE || f == D_TERA || f == D_TYPE1 || f == D_TYPE2;
}

// The tracker matches the base family. The live entries stay untouched
// until every modified slot validates, even when SELECT changes slots.
static const u8 sUniqueFields[][6] = {  /* UNIQUE_EDITING */
    {D_SPECIES, D_TIMER, D_RARITY, D_ABILITY, D_INNATE},
    {D_MOVE1, D_MOVE2, D_MOVE3, D_SOURCE1, D_SOURCE2},
    {D_HP, D_ATK, D_DEF, D_SPEED, D_SPA, D_SPD},
};
static const u8 *const sUniqueTabs[] = {COMPOUND_STRING("1/3  Encounter"), COMPOUND_STRING("2/3  Moves"), COMPOUND_STRING("3/3  Bonuses")};

static struct UniqueMon *UniqueDraft(void)  /* UNIQUE_EDITING UNIQUE_PC_MENU */
{
    return &sDev.uniques[sDev.slot];
}

static bool8 FixedGift(void)  /* UNIQUE_EDITING */
{
    return !(UniqueDraft()->customMonId & OTID_FLAG_DYNAMIC_CUSTOM_MON);  /* DYNAMIC_MON_POOLS UNIQUE_IDENTITY UNIQUE_EDITING */
}

static u8 UniqueField(u8 row)  /* UNIQUE_EDITING */
{
    if (FixedGift())
        return row ? D_CONVERT : D_TIMER;
    return sUniqueFields[sDev.page][row];
}

static u8 UniqueRows(void)  /* UNIQUE_EDITING */
{
    return FixedGift() ? 2 : sDev.page == 2 ? 6 : 5;
}

static bool8 NextUnique(u8 start)  /* UNIQUE_EDITING */
{
    for (u8 i = 0; i < DYNAMIC_UNIQUE_MON_COUNT; i++)
    {
        u8 slot = (start + i) % DYNAMIC_UNIQUE_MON_COUNT;
        if (sDev.enabled & (1u << slot))
        {
            sDev.slot = slot;
            if (FixedGift())
                sDev.page = 0;
            sDev.row = min(sDev.row, UniqueRows() - 1);  /* UNIQUE_EDITING */
            return TRUE;
        }
    }
    return FALSE;
}

static bool8 LoadUniques(void)  /* UNIQUE_EDITING */
{
    struct DevScene prior = sDev.scene;  /* ANIMATION_LAB_CONTROLS */
    memset(&sDev, 0, sizeof(sDev));
    sDev.scene = prior;
    sDev.unique = TRUE;
    sDev.lastMinute = gSaveBlockPlayerPtr->playTimeMinutes;
    for (u8 i = 0; i < DYNAMIC_UNIQUE_MON_COUNT; i++)
    {
        struct UniqueMon *m = RogueGift_GetDynamicUniqueMon(i);  /* DYNAMIC_MON_POOLS UNIQUE_IDENTITY UNIQUE_PC_MENU */
        if (!RogueGift_IsDynamicMonSlotEnabled(i) || m->species >= NUM_SPECIES ||
            (!(m->customMonId & OTID_FLAG_DYNAMIC_CUSTOM_MON) && m->customMonId >= CUSTOM_MON_COUNT))  /* DYNAMIC_MON_POOLS UNIQUE_IDENTITY */
            continue;
        sDev.uniques[i] = *m;
        sDev.enabled |= 1u << i;
    }
    return NextUnique(0);  /* UNIQUE_EDITING */
}

static u16 UniqueValue(u8 f)  /* UNIQUE_EDITING */
{
    const struct UniqueMon *m = UniqueDraft();  /* UNIQUE_EDITING UNIQUE_PC_MENU */
    if (f >= D_MOVE1 && f <= D_MOVE3)
        return RogueGift_GetCustomMonMove(m->customMonId, f - D_MOVE1);  /* DYNAMIC_MON_POOLS UNIQUE_IDENTITY */
    if (f >= D_HP && f <= D_SPD)
        return (m->traits.stats >> (f - D_HP)) & 1;
    switch (f)
    {
    case D_SPECIES: return m->species;
    case D_TIMER: return m->countDown;
    case D_RARITY: return m->traits.rarity;
    case D_ABILITY: return m->traits.ability;
    case D_INNATE: return m->traits.customInnate ? m->traits.innate : 0;  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
    case D_SOURCE1:
    case D_SOURCE2: return (m->traits.types >> (f - D_SOURCE1)) & 1;
    default: return 0;
    }
}

static u8 UniqueTypeFlags(const struct UniqueMon *m)
{
    return RogueGift_ResolveTypeFlags(m->species, m->customMonId, m->traits.types);
}

static u8 UniqueType(u8 slot)  /* UNIQUE_EDITING */
{
    const struct UniqueMon *m = UniqueDraft();  /* UNIQUE_EDITING UNIQUE_PC_MENU */
    u8 flags = UniqueTypeFlags(m);
    u8 type = RogueGift_MoveType(m->customMonId, slot);
    return (flags & (1u << slot)) && type != TYPE_NONE ? type : gSpeciesInfo[m->species].types[slot];
}

static bool8 TooManyBoosts(u8 mask)  /* PARTY_EDITING */
{
    mask &= mask - 1;
    return (mask & (mask - 1)) != 0;
}

static bool8 UniqueRollChanged(const struct UniqueMon *m, const struct UniqueMon *original)
{
    return m->customMonId != original->customMonId || m->species != original->species
        || memcmp(&m->traits, &original->traits, sizeof(m->traits)) != 0;
}

// Kleen | A changed roll and an explicit time extension are independent.
// Undoing the last change in one slot must remove only its own marker.
static void UpdateUniqueDirty(u8 slot, const struct UniqueMon *saved)
{
    u8 bit = 1u << slot;
    if ((sDev.timerEdits & bit) || UniqueRollChanged(&sDev.uniques[slot], saved))
        sDev.dirty |= bit;
    else
        sDev.dirty &= ~bit;
}

static void SetUnique(u8 f, u16 v)  /* UNIQUE_EDITING */
{
    struct UniqueMon *m = UniqueDraft();  /* UNIQUE_EDITING UNIQUE_PC_MENU */
    if (FixedGift() && f != D_TIMER && f != D_CONVERT)
        return;
    // Choosing the highlighted value in a picker is a no-op, including
    // for a stored override that was deliberately switched off.
    if (UniqueValue(f) == v)
        return;
    const struct UniqueMon *saved = RogueGift_GetDynamicUniqueMon(sDev.slot);
    if (f >= D_MOVE1 && f <= D_MOVE3)
    {
        u8 shift = 10 * (f - D_MOVE1);
        m->customMonId = (m->customMonId & ~(1023u << shift)) | ((u32)v << shift);  /* UNIQUE_IDENTITY */
        if (f < D_MOVE3 && RogueGift_MoveType(m->customMonId, f - D_MOVE1) == TYPE_NONE)
            m->traits.types &= ~(1u << (f - D_MOVE1));
    }
    else if (f >= D_HP && f <= D_SPD)
    {
        u8 bit = 1u << (f - D_HP);
        u8 mask = (m->traits.stats & ~bit) | (v ? bit : 0);
        if (TooManyBoosts(mask))
        {
            sDev.notice = S("Turn off one of the two boosts first.");
            return;
        }
        m->traits.stats = mask;
    }
    else switch (f)
    {
    case D_TIMER:
        // Extending an encounter must preserve the exact roll, even on older saves.
        m->countDown = v;
        if (v == saved->countDown)
            sDev.timerEdits &= ~(1u << sDev.slot);
        else
            sDev.timerEdits |= 1u << sDev.slot;
        UpdateUniqueDirty(sDev.slot, saved);
        return;
    case D_SPECIES: m->species = v; break;
    case D_RARITY: m->traits.rarity = v; break;
    case D_ABILITY:
        m->traits.ability = v;
        m->traits.customAbilityDisabled = v == saved->traits.ability && saved->traits.customAbilityDisabled;
        break;
    case D_INNATE:
        m->traits.innate = v;  /* DUAL_ABILITY_LOGIC */
        m->traits.customInnate = v != 0;  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
        m->traits.customInnateDisabled = v == saved->traits.innate && saved->traits.customInnateDisabled;
        break;
    case D_SOURCE1:
    case D_SOURCE2:
    {
        u8 slot = f - D_SOURCE1;
        if (v && RogueGift_MoveType(m->customMonId, slot) == TYPE_NONE)
        {
            sDev.notice = S("Choose a move for this slot first.");
            return;
        }
        m->traits.types = (m->traits.types & ~(1u << slot)) | (v << slot);
        break;
    }
    case D_CONVERT:
    {
        // Fixed gifts reference ROM data. Convert this draft only, without
        // ever changing a quest reward or an already captured Pokémon.
        if (!FixedGift() || !v)  /* UNIQUE_EDITING */
            return;
        u32 old = m->customMonId;  /* UNIQUE_IDENTITY */
        m->customMonId = OTID_FLAG_CUSTOM_MON | OTID_FLAG_DYNAMIC_CUSTOM_MON;  /* DYNAMIC_MON_POOLS UNIQUE_IDENTITY */
        for (u8 i = 0; i < 3; i++)
            m->customMonId |= (u32)RogueGift_GetCustomMonMove(old, i) << (10 * i);
        m->traits = (struct UniqueTraits){.rarity = UNIQUE_RARITY_EPIC,  /* UNIQUE_RARITY_ROLLS DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
                                         .ability = RogueGift_GetCustomMonAbility(old, 0)};
        sDev.page = sDev.row = 0;
        sDev.notice = m->traits.ability && m->traits.ability == GetSpeciesInnate(m->species)  /* INNATE_ASSIGNMENTS DUAL_ABILITY_LOGIC */
                         ? S("Same ability and innate. Change one.")
                         : S("Epic draft. B discards pending edits.");
        break;
    }
    default: return;
    }
    // Kleen | Keep the requested switches in the draft. Either half of a
    // valid type swap would temporarily duplicate the other type on its own.
    if (UniqueTypeFlags(m) != m->traits.types)
        sDev.notice = S("Duplicate type. Using base instead.");
    UpdateUniqueDirty(sDev.slot, saved);
}

static u16 StatField(u8 f)  /* PARTY_EDITING */
{
    // MON_DATA orders HP, Attack, Defense, Speed, Sp. Atk, Sp. Def identically.
    // Always use accessors here. IVs and bonus points occupy packed bit fields.
    return (sDev.page == BASE  ? MON_DATA_CUSTOM_HP  /* UNIQUE_TYPES_AND_STATS */
            : sDev.page == IVS ? MON_DATA_HP_IV
                               : MON_DATA_HP_EV) +
           f - D_HP;
}

static u16 Value(u8 f)  /* PARTY_EDITING */
{
    if (sDev.unique)
        return UniqueValue(f);  /* UNIQUE_EDITING */
    struct Pokemon *m = Draft();
    struct BoxPokemon *b = &m->box;  /* MON_DATA_ACCESS */
    struct DevScene *a = &sDev.scene;  /* ANIMATION_LAB_CONTROLS */
    // Read the draft on every redraw, including after changing party slots.
    // No second cache of edits can become stale when an entire mon is swapped.
    if (f >= D_HP && f <= D_SPD)
        return GetMonData(m, StatField(f), NULL);
    if (f >= D_MOVE1 && f <= D_MOVE4)
        return GetMonData(m, MON_DATA_MOVE1 + f - D_MOVE1, NULL);
    if (f >= D_PP1 && f <= D_PP4)
        return (b->ppBonuses >> (2 * (f - D_PP1))) & 3;
    if (f >= D_USER1 && f <= D_FOE2)
        return a->species[f - D_USER1];
    switch (f)
    {
    case D_SPECIES: return b->species;
    case D_LEVEL: return m->level;
    case D_SHINY: return b->isShiny;
    case D_GENDER: return !!b->genderFlag;
    case D_NATURE: return b->nature;
    case D_FRIEND: return b->friendship;
    case D_SLOT: return b->abilityNum;
    case D_ABILITY: return b->traits.ability;
    case D_INNATE: return b->traits.customInnate ? b->traits.innate : 0;  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
    case D_ACTIVE: return b->innateActive;  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
    case D_TYPE1: return b->customType1 ? 1 + (b->customType1 & DYNAMIC_TYPE_MASK) : 0;  /* UNIQUE_TYPES_AND_STATS */
    case D_TYPE2: return b->customType2 ? 1 + (b->customType2 & DYNAMIC_TYPE_MASK) : 0;  /* UNIQUE_TYPES_AND_STATS */
    case D_ITEM: return b->heldItem;
    case D_BALL: return b->pokeball;
    case D_TERA: return b->teraType;
    case D_GMAX: return b->gigantamaxFactor;
    case D_MET: return b->metLevel;
    case D_MARK: return b->markings;  /* PC_MARKING_BITS */
    case D_SWAP: return sDev.swap + 1;
    case D_ANIM: return a->move;
    case D_MODE: return a->mode;
    case D_FROM: return a->attacker;
    case D_TO: return a->target;
    case D_WEATHER: return a->weather;
    case D_EFFECT: return a->effect;
    case D_SPARKLE: return a->shiny;
    case D_VARIANT: return a->variant;
    case D_RATE: return a->speed;
    case D_LOOP: return a->loop;
    case D_TURN: return a->turn;
    case D_FRAMES: return a->frames;
    }
    return 0;
}

static u16 Limit(u8 f)  /* PARTY_EDITING */
{
    if (sDev.unique)
    {
        if (f == D_RARITY)
            return UNIQUE_RARITY_EPIC;  /* UNIQUE_RARITY_ROLLS */
        if (f == D_TIMER)
            return 0x3FFF;
        if (f >= D_HP && f <= D_SPD)
            return 1;
    }
    if (IsSpeciesField(f))
        return NUM_SPECIES - 1;
    if (IsMoveField(f))
        return f == D_ANIM ? MOVES_COUNT_ALL - 1 : MOVES_COUNT - 1;
    if (f >= D_PP1 && f <= D_PP4)
        return 3;
    if (f >= D_HP && f <= D_SPD)
    {
        if (sDev.page == EVS)
        {
            // The current row already contributes to the total. Count only its
            // siblings before computing the largest replacement that will fit.
            s32 other = GetMonEVCount(Draft()) - Value(f);
            return min(MAX_PER_STAT_EVS, max(0, MAX_TOTAL_EVS - other));
        }
        return sDev.page == BASE ? 7 : MAX_IV_MASK;
    }
    switch (f)
    {
    case D_LEVEL:
    case D_MET: return MAX_LEVEL;
    case D_FRIEND: return 255;
    case D_NATURE: return NUM_NATURES - 1;
    case D_SLOT: return NUM_ABILITY_SLOTS - 1;
    case D_ABILITY:
    case D_INNATE: return ABILITIES_COUNT - 1;
    case D_TYPE1:
    case D_TYPE2: return TYPE_FAIRY + 1;
    case D_TERA: return NUMBER_OF_MON_TYPES;
    case D_ITEM: return ITEMS_COUNT - 1;
    case D_BALL: return LAST_BALL;
    case D_MARK: return 15;
    case D_SWAP: return gPlayerPartyCount;
    case D_FROM: return sDev.scene.mode ? 3 : 1;
    case D_TO: return sDev.scene.mode ? 6 : 2;
    case D_WEATHER: return ARRAY_COUNT(sWeather) - 1;
    case D_EFFECT: return ARRAY_COUNT(sEffects) - 1;
    case D_RATE: return ARRAY_COUNT(sRates) - 1;
    case D_LOOP: return ARRAY_COUNT(sLoops) - 1;
    default: return 1;
    }
}

static bool8 Allowed(u8 f, u16 v)  /* PARTY_EDITING */
{
    // This guard is shared by direct changes, scrolling and picker confirmation.
    // Check bounds before indexing sparse names, graphics or species tables.
    if (v > Limit(f) || (f == D_TIMER && !v))
        return FALSE;
    if (IsSpeciesField(f))
    {
        const struct SpeciesInfo *sp = &gSpeciesInfo[v];
        if (!v || v == SPECIES_EGG || !sp->baseHP || !sp->frontPic || !sp->backPic || !sp->iconSprite ||
            IsDeferredMegaForm(v))  /* PREVIEW_ONLY_MEGAS MEGA_ROSTER */
            return FALSE;
        // The field notification and tutor screens walk these lists without
        // a null check. An unfinished profile must stay out of a saved party.
        if (f == D_SPECIES && (!gRoguePokemonProfiles[v].levelUpMoves || !gRoguePokemonProfiles[v].tutorMoves))
            return FALSE;
        if (sDev.unique && Rogue_GetEggSpecies(v) != v)
            return FALSE;
        // Preview actors may use temporary forms. Never persist one in a party.
        return f != D_SPECIES || !(sp->isMegaEvolution || sp->isGigantamax || sp->isPrimalReversion ||
                                   sp->isUltraBurst || sp->isTeraForm);
    }
    if (IsMoveField(f))
    {
        if (!v)
            return f != D_MOVE1 && f != D_ANIM;
        return DevMoveName(v) && DevMoveName(v)[0] != EOS && DevMoveName(v)[0] != 0 &&
               (f == D_ANIM || gBattleMoves[v].pp);
    }
    switch (f)
    {
    case D_SWAP:
    case D_BALL:
    case D_LEVEL: return v != 0;
    // Skip unsafe secondary abilities instead of silently assigning a neighbour.
    case D_INNATE:
        if (ResolveInnateId(v) != v)  /* INNATE_SUBSTITUTIONS DUAL_ABILITY_LOGIC */
            return FALSE;
        // fall through
    case D_ABILITY: return !v || (gAbilityNames[v][0] != 0 && gAbilityNames[v][0] != EOS);
    case D_TYPE1:
    case D_TYPE2:
    case D_TERA: return v != TYPE_MYSTERY + 1;
    case D_ITEM:
        return !v || (!IsDeferredMegaStone(v) && !IS_RETIRED_ITEM(v) && ItemId_GetName(v)[0] &&  /* PREVIEW_ONLY_MEGAS MEGA_ROSTER RETIRED_SYSTEMS */
                      ItemId_GetName(v)[0] != EOS && ItemId_GetName(v)[0] != CHAR_QUESTION_MARK);
    }
    return TRUE;
}

static void SetValue(u8 f, u16 v)  /* PARTY_EDITING */
{
    struct Pokemon *m = Draft();
    struct BoxPokemon *b = &m->box;  /* MON_DATA_ACCESS */
    struct DevScene *a = &sDev.scene;  /* ANIMATION_LAB_CONTROLS */
    u32 value = v;
    if (!Allowed(f, v))
        return;
    if (sDev.unique)
    {
        SetUnique(f, v);  /* UNIQUE_EDITING */
        return;
    }
    if (Lab())
    {
        if (f >= D_USER1 && f <= D_FOE2)
            a->species[f - D_USER1] = v;
        switch (f)
        {
        case D_ANIM: a->move = v; break;
        // A right-hand position or spread override has no meaning in singles.
        // Keep the side when moving the attacker back to a legal position.
        case D_MODE:
            a->mode = v;
            if (!v)
            {
                a->attacker &= 1;
                if (a->target > 2)
                    a->target = 0;
            }
            break;
        case D_FROM: a->attacker = v; break;
        case D_TO: a->target = v; break;
        case D_WEATHER: a->weather = v; break;
        case D_EFFECT: a->effect = v; break;
        case D_SPARKLE: a->shiny = v; break;
        case D_VARIANT: a->variant = v; break;
        case D_RATE: a->speed = v; break;
        case D_LOOP: a->loop = v; break;
        case D_TURN: a->turn = v; break;
        }
        return;
    }
    if (f >= D_HP && f <= D_SPD)
        SetMonData(m, StatField(f), &value);  /* MON_DATA_ACCESS */
    else if (IsMoveField(f))
    {
        u8 slot = f - D_MOVE1;
        // Re-selecting the same move must not refill it or erase its PP Ups.
        // A replacement starts with the normal PP and no inherited bonuses.
        if (v == Value(f))
            return;
        RemoveMonPPBonus(m, slot);
        SetMonMoveSlot(m, v, slot);
    }
    else if (f >= D_PP1 && f <= D_PP4)
    {
        u8 slot = f - D_PP1;
        u16 move = Value(D_MOVE1 + slot);
        if (!move)
            return;
        RemoveMonPPBonus(m, slot);
        b->ppBonuses |= v << (slot * 2);
        value = CalculatePPWithBonus(move, b->ppBonuses, slot);
        SetMonData(m, MON_DATA_PP1 + slot, &value);
    }
    else
        switch (f)
        {
        case D_SPECIES:
        {
            u8 nick[POKEMON_NAME_BUFFER_SIZE];
            u8 level = m->level;
            // Preserve a nickname chosen by the player. When the old name was the
            // species default, update it while the old species is still available.
            GetMonData(m, MON_DATA_NICKNAME, nick);  /* MON_DATA_ACCESS */
            if (!StringCompare(nick, GetSpeciesName(b->species)))
                SetMonData(m, MON_DATA_NICKNAME, GetSpeciesName(v));
            if (b->species == v)
                return;
            b->species = v;
            // Do not suppress evolution prompts for a new species because
            // the old one had already triggered its notification. The field
            // recomputes eligibility and advances the move reminder on exit.
            m->rogueExtraData.hasPendingEvo = FALSE;
            m->rogueExtraData.lastPopupLevel = level - 1;
            b->experience = Rogue_ModifyExperienceTables(gSpeciesInfo[v].growthRate, level);
            if (!b->traits.customInnate && b->innateActive)  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
                RestoreBoxMonInnate(b);  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
            break;
        }
        case D_LEVEL:
            b->experience = Rogue_ModifyExperienceTables(gSpeciesInfo[b->species].growthRate, v);
            break;
        case D_SHINY: b->isShiny = v; break;
        case D_GENDER: b->genderFlag = v; break;
        case D_NATURE: b->nature = v; break;
        case D_FRIEND: b->friendship = v; break;
        case D_SLOT: b->abilityNum = v; break;
        // Kleen | Explicitly replacing a custom trait selects the new ID.
        // Editing unrelated fields leaves both party choices untouched.
        case D_ABILITY:
            SetMonData(m, MON_DATA_CUSTOM_ABILITY, &v);
            break;
        // A custom choice and activation are independent. Resetting to Default
        // restores the species ID on an unlocked mon and clears it on a locked one.
        case D_INNATE:
            b->traits.customInnateDisabled = FALSE;
            b->traits.customInnate = v != 0;  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
            b->traits.innate = v ? v : b->innateActive ? GetSpeciesInnate(b->species) : 0;  /* INNATE_ASSIGNMENTS PERMANENT_INNATE DUAL_ABILITY_LOGIC */
            break;
        case D_ACTIVE:
            b->innateActive = v;  /* PERMANENT_INNATE DUAL_ABILITY_LOGIC */
            if (!b->traits.customInnate)  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
                b->traits.innate = v ? GetSpeciesInnate(b->species) : 0;  /* INNATE_ASSIGNMENTS DUAL_ABILITY_LOGIC */
            break;
        case D_TYPE1: b->customType1 = v ? F_DYNAMIC_TYPE_SET | (v - 1) : 0; break;  /* UNIQUE_TYPES_AND_STATS */
        case D_TYPE2: b->customType2 = v ? F_DYNAMIC_TYPE_SET | (v - 1) : 0; break;  /* UNIQUE_TYPES_AND_STATS */
        case D_ITEM: b->heldItem = v; break;
        case D_BALL: b->pokeball = v; break;
        case D_TERA: b->teraType = v; break;
        case D_GMAX: b->gigantamaxFactor = v; break;
        case D_MET: b->metLevel = v; break;
        case D_MARK: b->markings = v; break;  /* PC_MARKING_BITS */
        case D_SWAP: sDev.swap = v - 1; return;
        case D_HEAL:
            m->hp = m->maxHP;
            m->status = 0;
            BoxMonRestorePP(b);
            break;
        case D_MAX_IV:
            value = MAX_IV_MASK;
            for (u8 i = 0; i < 6; i++)
                SetMonData(m, MON_DATA_HP_IV + i, &value);  /* MON_DATA_ACCESS */
            break;
        case D_ZERO_EV:
            value = 0;
            for (u8 i = 0; i < 6; i++)
                SetMonData(m, MON_DATA_HP_EV + i, &value);
            break;
        default: return;
        }
    // Recompute level and HP through normal game rules, including Shedinja
    // and fainted Pokémon. Only the explicit Heal command revives a draft.
    CalculateMonStats(m);
    sDev.dirty = TRUE;
}

// Kleen | Saved trait IDs occupy nine bits, more than the name table
// contains. Keep an invalid legacy ID visible and replaceable in the
// editor without treating adjacent ROM data as a string.
static const u8 *TraitName(u16 id)
{
    static const u8 invalid[] = _("Invalid");
    return id < ABILITIES_COUNT ? gAbilityNames[id] : invalid;
}

static const u8 *Label(u8 f, u16 v, u8 *buf)  /* ANIMATION_LAB_CONTROLS */
{
    struct DevScene *a = &sDev.scene;
    const u8 *name = NULL;
    if (IsSpeciesField(f))
        name = GetSpeciesName(v);
    else if (IsMoveField(f))
        name = v ? DevMoveName(v) : S("Empty");
    else if (f == D_ABILITY || f == D_INNATE)
        name = v ? TraitName(v) : S("Default");
    else if (f == D_ITEM || f == D_BALL)
        name = v ? ItemId_GetName(v) : S("None");
    else if (f == D_NATURE)
        return gNatureNamePointers[v];
    else if (f == D_TYPE1 || f == D_TYPE2 || f == D_TERA)
        return v && v <= NUMBER_OF_MON_TYPES ? gTypeNames[v - 1] : S("Default");
    if (name)
    {
        StringCopy(StringCopy(Num(buf, v), S("  ")), name);
        return buf;
    }
    switch (f)
    {
    case D_GENDER:
        return GetMonGender(Draft()) == MON_GENDERLESS ? S("Genderless")
               : GetMonGender(Draft()) == MON_FEMALE   ? S("Female")
                                                       : S("Male");
    case D_SLOT:
        StringCopy(StringCopy(Num(buf, v), S("  ")), TraitName(GetMonAbility(Draft())));
        return buf;
    case D_SHINY:
    case D_ACTIVE:
    case D_GMAX: return v ? S("On") : S("Off");
    case D_HEAL:
    case D_MAX_IV:
    case D_ZERO_EV: return S("A  Run");
    case D_SWAP: StringCopy(Num(buf, v), S("   A  Swap")); return buf;
    case D_MODE: return v ? S("Doubles") : S("Singles");
    case D_FROM: return sNames[v];
    case D_TO: return sTargets[v];
    case D_WEATHER: return sWeather[v];
    case D_EFFECT: return sEffects[v];
    case D_RATE: return sRates[v];
    case D_LOOP: return sLoops[v];
    case D_TURN: return v ? S("Second") : S("First");
    case D_SPARKLE: return v ? S("All shiny") : S("Normal");
    case D_VARIANT: return v ? S("Second") : S("First");
    case D_PEAK: Pair(buf, a->peakSprites, a->peakTasks); return buf;
    case D_DELTA: Pair(buf, a->extraSprites, a->extraTiles); return buf;
    }
    if (sDev.page == BASE)
    {
        const struct SpeciesInfo *sp = &gSpeciesInfo[Draft()->box.species];
        const u8 stats[] = {sp->baseHP,    sp->baseAttack,   sp->baseDefense,
                            sp->baseSpeed, sp->baseSpAttack, sp->baseSpDefense};
        u16 base = stats[f - D_HP];
        u8 *dst = StringCopy(Num(buf, base), S(" + "));
        dst = StringCopy(Num(dst, 10 * v), S(" = "));
        Num(dst, base + 10 * v);
    }
    else
        Num(buf, v);
    return buf;
}

// Step through valid IDs only. Bound the search even for sparse species tables.
static u16 Step(u8 f, u16 v, int delta)  /* PARTY_EDITING */
{
    int dir = delta < 0 ? -1 : 1;
    int count = Limit(f) + 1;
    int n = (v + delta % count + count) % count;
    for (int i = 0; i < count; ++i)
    {
        if (Allowed(f, n))
            return n;
        n = (n + dir + count) % count;
    }
    return v;
}

static void Bar(u8 y, u8 h, u8 color)  /* PARTY_EDITING */
{
    FillWindowPixelRect(0, PIXEL_FILL(color), 0, y, 240, h);
}

// Keep search criteria in display order. Zero means unrestricted in each
// column, so an all-zero search always restores the original ID browser.
static bool8 Searchable(u8 f)  /* EDITOR_FILTERS */
{
    return IsMoveField(f) || IsSpeciesField(f) || f == D_ABILITY || f == D_INNATE || f == D_ITEM;
}

static bool8 MatchesSearch(u8 f, u16 v, const struct Search *filter)  /* EDITOR_FILTERS */
{
    const u8 *values = filter->values;
    const u8 *name;
    if (!v || !Allowed(f, v))
        return FALSE;
    if (IsMoveField(f))
    {
        const struct BattleMove *move = &gBattleMoves[v];
        u8 family = v < FIRST_Z_MOVE ? 1 : v < FIRST_MAX_MOVE ? 2 : v < MOVE_G_MAX_VINE_LASH ? 3 : 4;
        if (values[FILTER_GROUP] && family != values[FILTER_GROUP])
            return FALSE;
        if (values[FILTER_TYPE] && move->type + 1 != values[FILTER_TYPE])  /* EDITOR_FILTERS */
            return FALSE;
        // Generic powered attacks inherit their damage category from the
        // source move. Do not treat the table's physical placeholder as fixed.
        if (values[FILTER_CLASS] && move->split + 1 != values[FILTER_CLASS])
        {
            bool8 flexible = (v >= FIRST_Z_MOVE && v < MOVE_CATASTROPIKA) || v > MOVE_MAX_GUARD;
            if (!flexible || values[FILTER_CLASS] == SPLIT_STATUS + 1)
                return FALSE;
        }
        name = DevMoveName(v);
    }
    else if (IsSpeciesField(f))
        name = GetSpeciesName(v);
    else if (f == D_ITEM)
        name = ItemId_GetName(v);
    else
        name = gAbilityNames[v];

    if (!values[FILTER_LETTER])
        return TRUE;
    u8 c = name[0];
    if (c >= CHAR_a && c <= CHAR_z)
        c -= CHAR_a - CHAR_A;
    if (values[FILTER_LETTER] == 27)
        return c < CHAR_A || c > CHAR_Z;
    return c == CHAR_A + values[FILTER_LETTER] - 1;
}

static void ClearResults(void)  /* EDITOR_FILTERS */
{
    if (sDev.results)
        FREE_AND_SET_NULL(sDev.results);
    sDev.matches = sDev.cursor = 0;
    memset(&sDev.filter, 0, sizeof(sDev.filter));
}

static void SearchList(u8 f)  /* EDITOR_FILTERS */
{
    u16 count = 0;
    u16 limit = Limit(f);
    if (!sDev.pending.values[0] && !sDev.pending.values[1] && !sDev.pending.values[2] &&
        !sDev.pending.values[3])
    {
        ClearResults();
        sDev.dialog = DIALOG_LIST;
        return;
    }
    // Allocate on demand, outside the battle scene. Build a new list before
    // freeing the old one so cancel still works after a search with no hits.
    u16 *hits = Alloc((limit + 1) * sizeof(*hits));
    if (!hits)
    {
        sDev.notice = S("Low memory. B to return.");
        return;
    }
    for (u16 v = 1; v <= limit; v++)
        if (MatchesSearch(f, v, &sDev.pending))  /* EDITOR_FILTERS */
            hits[count++] = v;
    if (!count)
    {
        Free(hits);
        sDev.notice = S("No matches. Change a filter or reset.");
        return;
    }
    ClearResults();
    sDev.results = hits;
    sDev.matches = count;
    sDev.pick = hits[0];
    sDev.filter = sDev.pending;
    sDev.dialog = DIALOG_LIST;
}

static void DrawFilters(u8 f)  /* EDITOR_FILTERS */
{
    const u8 *const groups[] = {S("Any"), S("Regular"), S("Z-Moves"), S("Max Moves"), S("G-Max Moves")};  /* POWERED_MOVE_RULES */
    const u8 *const classes[] = {S("Any"), S("Physical"), S("Special"), S("Status")};
    const u8 *const labels[] = {S("Starts with"), S("Family"), S("Type"), S("Category")};
    Print(8, 2, 4, S("FILTERS"));
    Print(121, 2, 6, sLabels[f]);
    for (u8 i = 0; i < (IsMoveField(f) ? FILTER_COUNT : 1); ++i)
    {
        u8 v = sDev.pending.values[i];
        u8 y = 24 + i * 22;
        u8 letter[] = {CHAR_A + v - 1, EOS};
        const u8 *value = S("Any");
        if (i == FILTER_LETTER && v)
            value = v == 27 ? S("Other") : letter;
        if (i == FILTER_GROUP)
            value = groups[v];
        if (i == FILTER_TYPE && v)  /* EDITOR_FILTERS */
            value = gTypeNames[v - 1];
        if (i == FILTER_CLASS)
            value = classes[v];
        if (i == sDev.filterRow)
            Bar(y, 16, 5);
        Print(8, y, i == sDev.filterRow ? 4 : 6, labels[i]);
        Print(118, y, 2, value);
    }
    Print(8, 120, 7, sDev.notice ? sDev.notice : S("Left/Right  Change    A  Show results"));
    Print(8, 140, 6, S("SELECT  Reset filters     B  Back"));
}

static void FilterInput(u8 f, int dy, int dir, u16 keys)  /* EDITOR_FILTERS */
{
    u8 row = sDev.filterRow;
    if (TEST_BUTTON(keys, B_BUTTON))
        sDev.dialog = DIALOG_LIST;
    else if (TEST_BUTTON(keys, SELECT_BUTTON))
        memset(&sDev.pending, 0, sizeof(sDev.pending));
    else if (TEST_BUTTON(keys, A_BUTTON))
        SearchList(f);
    else if (dy && IsMoveField(f))
        sDev.filterRow = (row + dy + FILTER_COUNT) % FILTER_COUNT;
    else if (dir)
    {
        u8 count = row == FILTER_LETTER  ? 28
                   : row == FILTER_CLASS ? 4
                   : row == FILTER_TYPE  ? NUMBER_OF_MON_TYPES + 1  /* EDITOR_FILTERS */
                   : f == D_ANIM         ? 5
                                         : 2;
        u8 *v = &sDev.pending.values[row];
        do
        {
            *v = (*v + dir + count) % count;
        } while (row == FILTER_TYPE && *v == TYPE_MYSTERY + 1);
    }
}

static void DrawUniques(void)  /* UNIQUE_EDITING */
{
    u8 buf[80];
    const u8 *help = sDev.notice;
    struct UniqueMon *m = UniqueDraft();  /* UNIQUE_EDITING UNIQUE_PC_MENU */
    if (!sDev.enabled)
    {
        Print(8, 2, 4, S("UNIQUE EDITOR"));
        Print(8, 45, 2, S("No active Uniques to edit."));
        Print(8, 66, 6, S("Check the tracker in Bill's Lab first."));
        Print(8, 140, 4, S("B  Back"));
        return;
    }
    u8 *p = StringCopy(Num(buf, sDev.slot + 1), S("  "));
    StringCopy(p, GetSpeciesName(m->species));
    Print(7, 2, 4, buf);
    if (sDev.dirty & (1u << sDev.slot))
        Print(105, 2, 7, S("!"));
    Print(132, 2, 2, FixedGift() ? S("Fixed gift") : sUniqueTabs[sDev.page]);  /* UNIQUE_EDITING */
    for (u8 i = 0; i < UniqueRows(); i++)
    {
        u8 f = UniqueField(i);
        u8 y = 20 + i * 16;
        u16 v = UniqueValue(f);
        const u8 *value;
        if (i == sDev.row)
        {
            Bar(y, 16, 5);
            FillWindowPixelRect(0, PIXEL_FILL(4), 0, y, 3, 16);
        }
        Print(8, y, i == sDev.row ? 4 : 6, f == D_SPECIES ? S("Family") : sLabels[f]);
        if (f >= D_HP && f <= D_SPD)
            value = v ? S("+30") : S("Off");
        else if (f == D_RARITY)
            value = RogueGift_GetRarityName(v);
        else if (f == D_SOURCE1 || f == D_SOURCE2)
        {
            bool8 active = (UniqueTypeFlags(m) & (1u << (f - D_SOURCE1))) != 0;
            p = StringCopy(buf, active ? S("Move   ") : v ? S("Base!  ") : S("Base   "));
            StringCopy(p, gTypeNames[UniqueType(f - D_SOURCE1)]);
            value = buf;
        }
        else if (f == D_CONVERT)
            value = S("A  Make Epic draft");
        else if (f == D_INNATE && !v)
        {
            StringCopy(StringCopy(buf, S("Base  ")), gAbilityNames[GetSpeciesInnate(m->species)]);  /* INNATE_ASSIGNMENTS DUAL_ABILITY_LOGIC */
            value = buf;
        }
        else
            value = Label(f, v, buf);
        Print(100, y, 2, value);
    }
    if (FixedGift())  /* UNIQUE_EDITING */
    {
        Print(8, 60, 6, S("Edit time or convert this slot to Epic."));
        Print(8, 76, 6, S("Conversion keeps up to three moves"));
        Print(8, 92, 6, S("and ability 1. Gift extras are lost."));
        if (!help)
            help = S("Change only the timer to keep the gift.");
    }
    else if (sDev.page != 2)
    {
        u8 first = UniqueType(0), second = UniqueType(1);
        p = StringCopy(StringCopy(buf, S("Result    ")), gTypeNames[first]);
        if (second != first)
            StringCopy(StringCopy(p, S(" / ")), gTypeNames[second]);
        Print(8, 101, 4, buf);
    }
    Bar(119, 1, 3);
    if (!help)
        help = sDev.page == 2 ? S("L/R  Pages    A  Toggle up to two boosts")
             : sDev.page == 1 ? S("L/R  Pages   A  List or toggle move type")
                              : S("L/R  Pages    A  Edit    B  Exit");
    Print(7, 122, 7, help);
    Print(7, 140, 6, S("SELECT  Next slot      START  Apply"));
}

static void Draw(void)  /* PARTY_EDITING */
{
    u8 buf[92];
    u8 f = Field();
    u8 *p;
    const u8 *help;
    // Paint the whole screen into one 30x20 window, then queue one upload.
    // Clearing first prevents long names leaving glyphs on a shorter value.
    FillWindowPixelBuffer(0, PIXEL_FILL(1));
    Bar(0, 18, 3);
    if (sDev.dialog == DIALOG_FILTER)
        DrawFilters(f);  /* EDITOR_FILTERS */
    else if (sDev.dialog == DIALOG_LIST)
    {
        Print(8, 2, 4, sLabels[f]);
        if (sDev.results)
        {
            // Show each hit once even if there are fewer than seven results.
            Pair(buf, sDev.cursor + 1, sDev.matches);
            Print(150, 2, 6, buf);
            int start = min(max(0, (int)sDev.cursor - 3), max(0, (int)sDev.matches - 7));
            for (int i = 0; i < 7 && i + start < sDev.matches; ++i)
            {
                bool8 chosen = i + start == sDev.cursor;
                if (chosen)
                    Bar(21 + 16 * i, 16, 5);
                Print(15, 21 + 16 * i, chosen ? 4 : 2, Label(f, sDev.results[i + start], buf));
            }
        }
        else
        {
            // Centre the selected row even at gaps in the source tables.
            u16 v = sDev.pick;
            Print(128, 2, 6, S("L/R  Jump 50"));
            for (u8 i = 0; i < 3; ++i)
                v = Step(f, v, -1);
            for (u8 i = 0; i < 7; ++i)
            {
                if (i == 3)
                    Bar(21 + 16 * i, 16, 5);
                Print(15, 21 + 16 * i, i == 3 ? 4 : 2, Label(f, v, buf));
                v = Step(f, v, 1);
            }
        }
        Print(8, 140, 6,
              Searchable(f) ? S("SELECT  Filters    A  Choose    B  Back")  /* EDITOR_FILTERS */
                            : S("Left/Right  Page    A  Choose    B  Back"));
    }
    else if (sDev.dialog)
    {
        Print(8, 2, 4, sDev.unique ? S("UNIQUE EDITOR") : S("PARTY EDITOR"));  /* PARTY_EDITING UNIQUE_EDITING */
        Print(12, 48, 2, sDev.dialog == DIALOG_DISCARD ? S("Discard all edits?")
                         : sDev.unique ? S("Apply edits to all changed slots?")
                                       : S("Apply all edits to your party?"));
        Print(12, 73, 6, S("Your in-game save is unchanged until you save."));
        Print(12, 120, 4, S("A  Confirm         B  Go back"));
    }
    else if (sDev.unique)
        DrawUniques();
    else
    {
        if (Lab())  /* ANIMATION_LAB_CONTROLS */
            Print(7, 2, 4, S("ANIMATION LAB"));
        else
        {
            p = StringCopy(Num(buf, sDev.slot + 1), S("  "));
            StringCopy(p, GetSpeciesName(Draft()->box.species));
            Print(7, 2, 4, buf);
            if (sDev.dirty)
                Print(97, 2, 7, S("!"));
        }
        p = StringCopy(Num(buf, 1 + sDev.page - (Lab() ? SCENE : 0)), Lab() ? S("/3   ") : S("/8   "));  /* ANIMATION_LAB_CONTROLS */
        StringCopy(p, sPages[sDev.page].name);
        Print(137, 2, 2, buf);
        for (u8 i = 0; i < 6; ++i)
        {
            u8 key = sPages[sDev.page].first + i;
            u8 y = 20 + i * 16;
            if (i == sDev.row)
            {
                Bar(y, 16, 5);
                FillWindowPixelRect(0, PIXEL_FILL(4), 0, y, 3, 16);
            }
            Print(8, y, i == sDev.row ? 4 : 6, sLabels[key]);
            Print(108, y, 2, Label(key, Value(key), buf));
        }
        Bar(119, 1, 3);
        // A validation message takes priority over contextual hints until
        // the next action. Give the user a reason when Apply is refused.
        if (sDev.notice)
            help = sDev.notice;
        else if (sDev.page == PLAY && sDev.row >= 3)
        {
            p = StringCopy(buf, S("User "));
            Pair(p, sDev.scene.posX, sDev.scene.posY);
            p = StringAppend(buf, S("   FX "));
            Pair(p, sDev.scene.effectX, sDev.scene.effectY);
            help = buf;
        }
        else if (sDev.page == EVS)
        {
            p = StringCopy(Num(buf, GetMonEVCount(Draft())), S(" / 510 EVs     Hold A for tens"));
            help = buf;
        }
        else if (sDev.page == ABILITIES && (f == D_INNATE || f == D_ACTIVE))
        {
            u16 innate = GetMonData(Draft(), MON_DATA_INNATE_ID, NULL);  /* INNATE_ASSIGNMENTS MON_DATA_ACCESS DUAL_ABILITY_LOGIC */
            p = StringCopy(buf, S("Innate  "));
            StringCopy(p, gAbilityNames[innate]);
            if (innate && innate == GetMonAbility(Draft()))
                StringAppend(buf, S("  (duplicate)"));
            help = buf;
        }
        else if (f == D_SPECIES)
            help = S("Hold Left/Right for speed    A  List");
        else if (f == D_ANIM)
            help = S("SELECT  Z / Max / G-Max     A  List");
        else if (Lab())  /* ANIMATION_LAB_CONTROLS */
            help = sDev.page == PLAY ? S("A  Pause / step    B  Stop    L/R  Move")
                                     : S("L/R  Pages    A  Choose    B  Exit");
        else
            help = S("L/R  Pages    A  Edit    B  Exit");
        Print(7, 122, 7, help);
        Print(7, 140, 6,
              Lab() ? S("Left/Right  Adjust      START  Play") : S("SELECT  Next mon     START  Apply"));
    }
    CopyWindowToVram(0, COPYWIN_FULL);
}

// A full-window redraw or a busy animation sometimes spans several VBlanks.
// Sample edges on each display refresh so a brief press survives until the
// next foreground update. No game-wide callback or global key mask changes.
static EWRAM_DATA volatile u16 sPendingKeys = 0;
static EWRAM_DATA u16 sHeldKeys = 0;

void DevBeginInput(void)
{
    // Do not interpret the button that opened a screen as a fresh action.
    // Called with this scene's VBlank handler detached.
    sHeldKeys = REG_KEYINPUT ^ KEYS_MASK;
    sPendingKeys = 0;
}

void DevSampleInput(void)
{
    u16 keys = REG_KEYINPUT ^ KEYS_MASK;
    sPendingKeys |= keys & ~sHeldKeys;
    sHeldKeys = keys;
}

u16 DevTakeInput(void)
{
    // Protect just the read-and-clear. Rendering, input handling and memory
    // management all stay outside the interrupt handler.
    u16 ime = REG_IME;
    REG_IME = 0;
    u16 keys = sPendingKeys;
    sPendingKeys = 0;
    REG_IME = ime;
    return keys;
}

static void VBlank(void)  /* PARTY_EDITING */
{
    DevSampleInput();
    LoadOam();
    ProcessSpriteCopyRequests();
    TransferPlttBuffer();
}

static void Close(void)  /* PARTY_EDITING */
{
    ClearResults();  /* EDITOR_FILTERS */
    // Detach the interrupt handler before releasing its buffers. The field
    // loader owns BG restoration and reopening the grid at the selected tool.
    SetVBlankCallback(NULL);
    FreeAllWindowBuffers();
    SetMainCallback2(CB2_ReturnToFieldWithOpenMenu);
}

static bool8 Editable(u8 slot)  /* PARTY_EDITING */
{
    return slot < gPlayerPartyCount && sDev.party[slot].box.species && !sDev.party[slot].box.isEgg;
}

static bool8 ChooseSlot(u8 start)  /* PARTY_EDITING */
{
    // A bounded pass also handles an empty party or a party made of Eggs.
    for (u8 i = 0; i < PARTY_SIZE; ++i)
    {
        u8 slot = (start + i) % PARTY_SIZE;
        if (Editable(slot))
        {
            sDev.slot = slot;
            sDev.swap = slot;
            return TRUE;
        }
    }
    return FALSE;
}

// Kleen | The play clock keeps running while the editor is open. Follow
// each live countdown unless the user specifically edited its timer.
// Otherwise applying a move after five minutes would give all five back.
// An expired entry must never be revived by applying its stale snapshot.
static bool8 SyncUniqueTimers(void)
{
    bool8 expired = FALSE;
    sDev.lastMinute = gSaveBlockPlayerPtr->playTimeMinutes;
    for (u8 i = 0; i < DYNAMIC_UNIQUE_MON_COUNT; ++i)
    {
        u8 bit = 1u << i;
        if (!(sDev.enabled & bit))
            continue;
        const struct UniqueMon *saved = RogueGift_GetDynamicUniqueMon(i);
        if (!saved->countDown)
        {
            sDev.enabled &= ~bit;
            sDev.dirty &= ~bit;
            sDev.timerEdits &= ~bit;
            expired = TRUE;
            continue;
        }
        if (!(sDev.timerEdits & bit))
            sDev.uniques[i].countDown = saved->countDown;
        else if (sDev.uniques[i].countDown == saved->countDown)
        {
            sDev.timerEdits &= ~bit;
            UpdateUniqueDirty(i, saved);
        }
    }
    if (expired)
    {
        // A picker belongs to the old slot. Never carry its selected ID,
        // a confirmation, or a pending button press over to another slot.
        if (!(sDev.enabled & (1u << sDev.slot)))
        {
            ClearResults();
            sDev.dialog = DIALOG_NONE;
            sDev.arrow = 0;
            NextUnique(sDev.slot + 1);
        }
        if (sDev.dialog == DIALOG_APPLY || sDev.dialog == DIALOG_DISCARD)
            sDev.dialog = DIALOG_NONE;
        sDev.notice = S("Slot expired. Review remaining edits.");
    }
    return expired;
}

static const u8 *CheckUnique(u8 slot)  /* UNIQUE_EDITING */
{
    struct UniqueMon *m = &sDev.uniques[slot];  /* UNIQUE_PC_MENU */
    if (!RogueGift_IsDynamicMonSlotEnabled(slot) || !m->countDown)
        return S("Slot unavailable. Reopen the editor.");
    const struct UniqueMon *original = RogueGift_GetDynamicUniqueMon(slot);  /* DYNAMIC_MON_POOLS UNIQUE_IDENTITY */
    if (!UniqueRollChanged(m, original))
        return NULL; // A timer change alone never converts or revalidates the roll.
    if (!Allowed(D_SPECIES, m->species))
        return S("Choose a valid base family.");
    for (u8 i = 0; i < DYNAMIC_UNIQUE_MON_COUNT; ++i)
        if (i != slot && (sDev.enabled & (1u << i)) && sDev.uniques[i].species == m->species)
            return S("Another slot uses this family.");
    if (!Allowed(D_ABILITY, m->traits.ability) ||
        (m->traits.customInnate && !Allowed(D_INNATE, m->traits.innate)))  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
        return S("Choose a valid ability and innate.");
    u16 innate = m->traits.customInnate ? m->traits.innate : GetSpeciesInnate(m->species);  /* INNATE_ASSIGNMENTS DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
    if (innate && m->traits.ability == innate)
        return S("Ability and innate must differ.");
    if (innate && !m->traits.ability && m->traits.customInnate)  /* DUAL_ABILITY_LOGIC UNIQUE_IDENTITY */
        for (u8 i = 0; i < NUM_ABILITY_SLOTS; i++)
            if (GetAbilityBySpecies(m->species, i, 0) == innate)
                return S("Innate matches a possible ability.");
    u16 moves[3];
    for (u8 i = 0; i < 3; ++i)
    {
        moves[i] = RogueGift_GetCustomMonMove(m->customMonId, i);  /* DYNAMIC_MON_POOLS UNIQUE_IDENTITY */
        if (!Allowed(D_MOVE1 + i, moves[i]) || (i && moves[i] && !moves[i - 1]))
            return S("Fill moves in order, starting at 1.");
        for (u8 j = 0; j < i; ++j)
            if (moves[i] && moves[i] == moves[j])
                return S("Choose different moves.");
    }
    if (TooManyBoosts(m->traits.stats))
        return S("Choose up to two bonuses.");
    return NULL;
}

static void ApplyUniques(void)  /* UNIQUE_EDITING */
{
    if (SyncUniqueTimers())
        return;
    for (u8 i = 0; i < DYNAMIC_UNIQUE_MON_COUNT; ++i)
    {
        if (!(sDev.dirty & (1u << i)))
            continue;
        sDev.notice = CheckUnique(i);
        if (sDev.notice)
        {
            sDev.slot = i;
            sDev.page = sDev.row = 0;
            return;
        }
    }
    for (u8 i = 0; i < DYNAMIC_UNIQUE_MON_COUNT; ++i)
        if (sDev.dirty & (1u << i))
        {
            struct UniqueMon *saved = RogueGift_GetDynamicUniqueMon(i);
            struct UniqueMon *draft = &sDev.uniques[i];
            // Kleen | Commit only the previewed overrides. A timer-only edit
            // still leaves the original saved roll byte-for-byte intact.
            if (UniqueRollChanged(draft, saved))
                draft->traits.types = UniqueTypeFlags(draft);
            *saved = *draft;
        }
    sDev.dirty = sDev.timerEdits = 0;  /* UNIQUE_PC_MENU */
    sDev.notice = S("Tracker updated. Save normally to keep it.");
}

static void Apply(void)  /* PARTY_EDITING */
{
    if (sDev.unique)
    {
        ApplyUniques();  /* UNIQUE_EDITING */
        return;
    }
    // Keep party moves packed. Empty middle slots would hide later moves.
    for (u8 i = 0; i < gPlayerPartyCount; ++i)
    {
        struct Pokemon *m = &sDev.party[i];
        if (!Editable(i))
            continue;
        if (!m->box.move1 || (!m->box.move2 && (m->box.move3 || m->box.move4)) ||
            (!m->box.move3 && m->box.move4))
        {
            ChooseSlot(i);
            sDev.page = MOVES;
            sDev.row = 0;
            sDev.notice = S("Fill empty move slots from the top.");
            return;
        }
        if (Rogue_IsRideActive() &&
            (m->box.species != gPlayerParty[i].box.species || m->box.isShiny != gPlayerParty[i].box.isShiny))
        {
            sDev.notice = S("Dismount before changing ride sprites.");
            return;
        }
    }
    // No live party mutation until every slot passes. Copy the complete
    // records so PP, Rogue flags, nickname and traits follow a swapped mon.
    // Match the pre-edit individual, not the same slot. A swap and
    // several changes can be part of a single validated transaction.
    bool8 used[PARTY_SIZE] = {FALSE};
    for (u8 i = 0; i < gPlayerPartyCount; ++i)
    {
        const struct Pokemon *edited = &sDev.party[i];
        for (u8 j = 0; j < gPlayerPartyCount; ++j)
        {
            const struct Pokemon *old = &gPlayerParty[j];
            if (used[j] || old->box.personality != edited->box.personality || old->box.otId != edited->box.otId)
                continue;
            used[j] = TRUE;
            if (memcmp(&old->box, &edited->box, sizeof(old->box)))
                SaveBlockRogue_RecordRunEdit(old, edited);  /* PARTY_EDITING HUB_PARTNER_RETURN FOUR_SAVE_BLOCKS */
            break;
        }
    }
    memcpy(gPlayerParty, sDev.party, sizeof(sDev.party));
    FollowMon_ClearCachedPartnerSpecies();
    sDev.dirty = FALSE;
    sDev.notice = S("Party updated. Save normally to keep it.");
}

// Use display frames, not redraw count. A tap always gets exactly one
// step. Releasing, reversing or changing screens cancels the last ramp.
static u16 ScrollStep(u32 held)  /* EDITOR_FILTERS */
{
    return held < 30 ? 1 : held < 55 ? 2 : held < 85 ? 5 : held < 120 ? 10 : 20;
}

static u16 EditorDirections(u8 f, u16 keys, int *stride)  /* PARTY_EDITING */
{
    u16 repeat = gMain.newAndRepeatedKeys & ~gMain.newKeysRaw;
    bool8 list = sDev.dialog == DIALOG_LIST;
    u16 mask = list ? DPAD_ANY : DPAD_LEFT | DPAD_RIGHT;
    u16 arrow = gMain.heldKeysRaw & mask;
    u32 now = gMain.vblankCounter1;
    // Kleen | Accelerate both the value row and its open list.
    // The party editor and animation lab share this input handler.
    bool8 acceleratedScroll =
           f == D_SPECIES
        || f == D_TIMER
        || (sDev.unique && f == D_ABILITY)
        || (sDev.unique && f == D_INNATE)
        || (sDev.unique && f >= D_MOVE1 && f <= D_MOVE3);

    *stride = 1;
    if (!acceleratedScroll || (sDev.dialog && !list) ||
        (keys & (A_BUTTON | B_BUTTON | SELECT_BUTTON | START_BUTTON | L_BUTTON | R_BUTTON)) ||
        (!list && (gMain.heldKeysRaw & (DPAD_UP | DPAD_DOWN))))
    {
        sDev.arrow = 0;
        return keys | repeat;
    }
    repeat &= ~mask;
    if (!arrow || (arrow & (arrow - 1)) || arrow != sDev.arrow || (keys & mask))
    {
        sDev.arrow = arrow;
        sDev.holdStart = now;
        sDev.lastStep = now;
    }
    else
    {
        u32 held = now - sDev.holdStart;
        if (held >= 14 && now - sDev.lastStep >= (held < 30 ? 5 : 3))
        {
            sDev.lastStep = now;
            *stride = ScrollStep(held);
            repeat |= arrow;  /* EDITOR_FILTERS */
        }
    }
    return keys | repeat;
}

// Kleen | A seven-entry page step in seven hits, or a shoulder jump of
// fifty in ten hits, used to land on exactly the same line. Short
// results fall back to a single step in the requested direction.
static u16 ResultPosition(u16 cursor, u16 count, int delta)
{
    if (count < 2)
        return 0;
    if (abs(delta) >= count)
        delta = delta < 0 ? -1 : 1;
    return (cursor + delta + count) % count;
}

static void Input(void)  /* PARTY_EDITING */
{
    u16 keys = DevTakeInput();
    // PlayTimeCounter_Update runs after the main callback. Do this
    // small pass only on a minute boundary, before reading Field().
    bool8 clockChanged = sDev.unique && sDev.enabled && sDev.lastMinute != gSaveBlockPlayerPtr->playTimeMinutes;
    if (clockChanged && SyncUniqueTimers())
    {
        Draw();
        return;
    }
    u8 f = Field();
    // Only borrow held-key repeats from the normal loop. Its initial edge
    // may arrive one update later and must not move the cursor twice.
    int stride;
    u16 directions = EditorDirections(f, keys, &stride);
    if (sDev.unique && !sDev.enabled)
    {
        if (keys & B_BUTTON)
            Close();
        return;
    }
    int dir = TEST_BUTTON(directions, DPAD_RIGHT) ? 1 : TEST_BUTTON(directions, DPAD_LEFT) ? -1 : 0;
    int dy = TEST_BUTTON(directions, DPAD_DOWN) ? 1 : TEST_BUTTON(directions, DPAD_UP) ? -1 : 0;
    int page = TEST_BUTTON(keys, R_BUTTON) ? 1 : TEST_BUTTON(keys, L_BUTTON) ? -1 : 0;
    if (!TEST_BUTTON(keys, A_BUTTON | B_BUTTON | START_BUTTON | SELECT_BUTTON) && !dir && !dy && !page)
    {
        if (clockChanged && !sDev.dialog && (FixedGift() || !sDev.page))
            Draw();
        return;
    }
    // Modal input wins over page changes. B in a picker never commits the
    // highlighted ID. B in a confirmation keeps all pending draft changes.
    sDev.notice = NULL;
    if (sDev.dialog == DIALOG_FILTER)
        FilterInput(f, dy, dir, keys);  /* EDITOR_FILTERS */
    else if (sDev.dialog == DIALOG_LIST)
    {
        if (TEST_BUTTON(keys, B_BUTTON | A_BUTTON))
        {
            if (!TEST_BUTTON(keys, B_BUTTON))
                SetValue(f, sDev.pick);
            ClearResults();
            sDev.dialog = DIALOG_NONE;
        }
        else if (TEST_BUTTON(keys, SELECT_BUTTON) && Searchable(f))  /* EDITOR_FILTERS */
        {
            sDev.pending = sDev.filter;
            sDev.filterRow = 0;
            sDev.dialog = DIALOG_FILTER;
        }
        else
        {
            int delta = page ? page * 50 : dir ? dir * min(50, 7 * stride) : dy * stride;
            if (sDev.results)
            {
                sDev.cursor = ResultPosition(sDev.cursor, sDev.matches, delta);
                sDev.pick = sDev.results[sDev.cursor];
            }
            else
            {
                u16 next = Step(f, sDev.pick, delta);
                // Unfiltered lists can wrap onto the same valid ID
                // after skipping gaps (or two laps of the 25 natures).
                if (next == sDev.pick && abs(delta) > 1)
                    next = Step(f, sDev.pick, delta < 0 ? -1 : 1);
                sDev.pick = next;
            }
        }
    }
    else if (sDev.dialog)
    {
        if (TEST_BUTTON(keys, B_BUTTON))
            sDev.dialog = DIALOG_NONE;
        else if (TEST_BUTTON(keys, A_BUTTON))
        {
            if (sDev.dialog == DIALOG_DISCARD)
            {
                Close();
                return;
            }
            sDev.dialog = DIALOG_NONE;
            Apply();
        }
    }
    else if (TEST_BUTTON(keys, B_BUTTON))
    {
        if (sDev.dirty)
            sDev.dialog = DIALOG_DISCARD;
        else
        {
            Close();
            return;
        }
    }
    else if (TEST_BUTTON(keys, START_BUTTON))
    {
        if (Lab())  /* ANIMATION_LAB_CONTROLS */
        {
#if DEV_ANIMATION_LAB
            if (sDev.scene.effect == 1 &&
                !DevMegaTarget(sDev.scene.species[sDev.scene.attacker], sDev.scene.variant))
                sDev.notice = S("Choose a Mega-capable attacker and stone.");
            else
            {
                // The battle renderer takes over both callbacks. Return
                // immediately or Draw would upload to freed window memory.
                SetVBlankCallback(NULL);
                FreeAllWindowBuffers();
                DevPlayScene(&sDev.scene);
                return;
            }
#endif
        }
        else if (sDev.dirty)
            sDev.dialog = DIALOG_APPLY;
        else
            sDev.notice = S("No changes to apply.");
    }
    else if (page)
    {
        // Keep the page ranges of the three tools disjoint.
        int base = Lab() ? SCENE : 0;  /* ANIMATION_LAB_CONTROLS */
        int count = sDev.unique ? (FixedGift() ? 1 : 3) : Lab() ? 3 : SCENE;  /* ANIMATION_LAB_CONTROLS UNIQUE_EDITING */
        sDev.page = base + (sDev.page - base + count + page) % count;
        sDev.row = 0;
    }
    else if (TEST_BUTTON(keys, SELECT_BUTTON) && f == D_ANIM)
    {
        // Jump directly to a family instead of scrolling over 850 IDs.
        u16 move = sDev.scene.move;
        sDev.scene.move = move < FIRST_Z_MOVE           ? FIRST_Z_MOVE
                          : move < FIRST_MAX_MOVE       ? FIRST_MAX_MOVE
                          : move < MOVE_G_MAX_VINE_LASH ? MOVE_G_MAX_VINE_LASH
                                                        : MOVE_POUND;
        sDev.scene.effect = 0;
    }
    else if (TEST_BUTTON(keys, SELECT_BUTTON) && sDev.unique)
        NextUnique(sDev.slot + 1);  /* UNIQUE_EDITING */
    else if (TEST_BUTTON(keys, SELECT_BUTTON) && !Lab())  /* ANIMATION_LAB_CONTROLS */
        ChooseSlot(sDev.slot + 1);
    else if (dy)
    {
        u8 rows = sDev.unique ? UniqueRows() : 6;
        sDev.row = (sDev.row + rows + dy) % rows;
    }
    else if (dir && f != D_MAX_IV && f != D_ZERO_EV && f != D_HEAL && f != D_CONVERT)
        SetValue(f, Step(f, Value(f), dir * ((JOY_HELD(A_BUTTON) && Limit(f) > 10) ? 10 : stride)));
    else if (TEST_BUTTON(keys, A_BUTTON))
    {
        if (HasList(f))
        {
            sDev.pick = Value(f);
            sDev.dialog = DIALOG_LIST;
        }
        else if (f == D_SWAP)
        {
            if (Editable(sDev.swap))
            {
                struct Pokemon tmp = *Draft();
                *Draft() = sDev.party[sDev.swap];
                sDev.party[sDev.swap] = tmp;
                sDev.slot = sDev.swap;
                sDev.dirty = TRUE;
            }
            else
                sDev.notice = S("Choose a party slot without an Egg.");
        }
        else
        {
            SetValue(f, Step(f, Value(f), 1));
            if (f == D_HEAL || f == D_MAX_IV || f == D_ZERO_EV)
                sDev.notice = S("Draft updated. START to apply.");
        }
    }
    Draw();
}

#ifdef ROGUE_DEBUG
bool8 DebugConsumeBattleRequest(void)  /* BATTLE_INSPECTOR */
{
    bool8 requested = sDebugNextBattle;
    sDebugNextBattle = FALSE;
    return requested;
}

static void ToggleDebugRequest(void)  /* PARTY_EDITING */
{
    sDebugNextBattle = !sDebugNextBattle;
}

#if TESTING
bool8 DevTestGuideFits(void)
{
    for (u8 i = 0; i < GUIDE_COUNT; ++i)
        for (u8 j = 0; j < ARRAY_COUNT(sGuide[i].lines); ++j)
            if (GetStringWidth(FONT_SMALL, sGuide[i].lines[j], 0) > 226)
                return FALSE;
    return TRUE;
}

void DevTestToggleDebugRequest(void)
{
    ToggleDebugRequest();
}
#endif

static void DrawGuide(void)  /* PARTY_EDITING */
{
    const struct GuidePage *page = &sGuide[sGuidePage];
    u8 buf[20];
    FillWindowPixelBuffer(0, PIXEL_FILL(1));
    Bar(0, 18, 3);
    Print(7, 2, 4, page->title);
    Pair(buf, sGuidePage + 1, GUIDE_COUNT);
    Print(187, 2, 2, buf);
    for (u8 i = 0; i < ARRAY_COUNT(page->lines); ++i)
        Print(7, 22 + i * 16, 2, page->lines[i]);
    Bar(119, 1, 3);
    if (sGuidePage == GUIDE_BATTLE)
        Print(7, 122, 7, sDebugNextBattle ? S("Next battle  ON    A  Cancel") : S("Next battle  OFF    A  Enable"));
    else
        Print(7, 122, 7, S("R + START    Open tools in the field"));
    Print(7, 140, 6, S("Left/Right or L/R    Pages       B  Back"));
    CopyWindowToVram(0, COPYWIN_FULL);
}

static void GuideInput(void)  /* PARTY_EDITING */
{
    u16 keys = DevTakeInput();
    if (keys & B_BUTTON)
    {
        Close();
        return;
    }
    if (keys & (L_BUTTON | DPAD_LEFT | DPAD_UP))
        sGuidePage = (sGuidePage + GUIDE_COUNT - 1) % GUIDE_COUNT;
    else if (keys & (R_BUTTON | DPAD_RIGHT | DPAD_DOWN))
        sGuidePage = (sGuidePage + 1) % GUIDE_COUNT;
    else if ((keys & A_BUTTON) && sGuidePage == GUIDE_BATTLE)
        ToggleDebugRequest();
    else
        return;
    DrawGuide();
}
#endif

static void OpenToolScreen(void (*paint)(void), MainCallback input)  /* PARTY_EDITING */
{
    SetVBlankCallback(NULL);
    // Animations can leave a mosaic, hardware fade or scanline DMA active.
    // Stop them before handing the tile memory back to the menu.
    SetHBlankCallback(NULL);
    SetGpuReg(REG_OFFSET_DISPCNT, 0);
    SetGpuReg(REG_OFFSET_BLDCNT, 0);
    SetGpuReg(REG_OFFSET_MOSAIC, 0);
    ScanlineEffect_Stop();
    ResetBgsAndClearDma3BusyFlags(0);
    ResetTasks();
    ResetSpriteData();
    FreeAllSpritePalettes();
    ResetPaletteFade();
    InitBgsFromTemplates(0, &sBg, 1);
    ChangeBgX(0, 0, BG_COORD_SET);
    ChangeBgY(0, 0, BG_COORD_SET);
    // If initialization fails, go through the normal field reconstruction
    // path. Do not install Input with a missing window.
    if (!InitWindows(sWindow))
    {
        SetMainCallback2(CB2_ReturnToFieldWithOpenMenu);
        return;
    }
    DeactivateAllTextPrinters();
    PutWindowTilemap(0);
    LoadPalette(sColors, 0, sizeof(sColors));
    paint();
    ShowBg(0);
    DevBeginInput();
    SetVBlankCallback(VBlank);
    SetMainCallback2(input);
}

void DevResumeMenu(void)
{
    OpenToolScreen(Draw, Input);
}

#ifdef ROGUE_DEBUG
void CB2_HowToDebug(void)
{
    sGuidePage = GUIDE_START;
    OpenToolScreen(DrawGuide, GuideInput);
}

void CB2_DebugBattleGuide(void)  /* BATTLE_INSPECTOR */
{
    sGuidePage = GUIDE_BATTLE;
    OpenToolScreen(DrawGuide, GuideInput);
}
#endif

void CB2_DevelopmentEditor(void)
{
    // Re-enter with a clean draft but keep the last preview settings for
    // convenient comparisons after a trip through the editor.
    struct DevScene prior = sDev.scene;  /* ANIMATION_LAB_CONTROLS */
    memset(&sDev, 0, sizeof(sDev));
    sDev.scene = prior;
    memcpy(sDev.party, gPlayerParty, sizeof(sDev.party));
    if (!ChooseSlot(0))
    {
        SetMainCallback2(CB2_ReturnToFieldWithOpenMenu);
        return;
    }
    DevResumeMenu();
}

void CB2_DevelopmentUnique(void)
{
    LoadUniques();  /* UNIQUE_EDITING */
    DevResumeMenu();
}

void CB2_DevelopmentLab(void)  /* ANIMATION_LAB_CONTROLS */
{
    struct DevScene prior = sDev.scene;
    memset(&sDev, 0, sizeof(sDev));
    sDev.page = SCENE;
    // A move ID of zero means no scene has been configured this boot.
    if (prior.move)
        sDev.scene = prior;
    else
    {
        sDev.scene.species[0] = SPECIES_CHARIZARD;
        sDev.scene.species[1] = SPECIES_ARTICUNO;
        sDev.scene.species[2] = SPECIES_RESHIRAM;
        sDev.scene.species[3] = SPECIES_DRAGONITE;
        sDev.scene.move = MOVE_ROAR_OF_TIME;  /* ROAR_OF_TIME_ATTACK */
        sDev.scene.mode = 1;
    }
    DevResumeMenu();
}

#if TESTING
bool8 DevTestMatch(u8 field, u16 id, u8 letter, u8 family, u8 type, u8 category)
{
    const struct Search filter = {{letter, family, type, category}};  /* EDITOR_FILTERS */
    return MatchesSearch(field, id, &filter);
}

bool8 DevTestUniqueStart(void)
{
    return LoadUniques();  /* UNIQUE_EDITING */
}
bool8 DevTestUniqueNext(void)
{
    return NextUnique(sDev.slot + 1);
}
u8 DevTestUniqueDirty(void)
{
    return sDev.dirty;
}
bool8 DevTestPickerSteps(void)
{
    return ResultPosition(6, 7, 7) == 0 && ResultPosition(0, 7, -7) == 6
        && ResultPosition(3, 10, 50) == 4 && ResultPosition(0, 10, -50) == 9
        && ResultPosition(0, 1, 50) == 0 && ResultPosition(4, 8, 7) == 3
        && ResultPosition(4, 60, -50) == 14 && TraitName(0x1FF) == TraitName(ABILITIES_COUNT);
}
u16 DevTestScrollStep(u16 frames)  /* EDITOR_FILTERS */
{
    return ScrollStep(frames);
}
void DevTestStart(u8 page)
{
    memset(&sDev, 0, sizeof(sDev));
    memcpy(sDev.party, gPlayerParty, sizeof(sDev.party));
    sDev.page = page;
    ChooseSlot(0);
}
void DevTestSet(u8 f, u16 v)
{
    SetValue(f, v);
}
u16 DevTestGet(u8 f)
{
    return Value(f);
}
bool8 DevTestAllowed(u8 f, u16 v)
{
    return Allowed(f, v);
}
bool8 DevTestApply(void)
{
    Apply();
    return !sDev.dirty;
}
#endif
#endif
