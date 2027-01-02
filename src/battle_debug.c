#include "global.h"
#include "rogue_save.h"
#include "battle.h"
#include "debug.h"
#include "debug_scroll.h"
#include "battle_debug.h"
#include "battle_util.h"
#include "battle_dynamax.h"
#include "battle_z_move.h"
#include "battle_terastal.h"
#include "innate.h"
#include "battle_anim.h"
#include "battle_message.h"
#include "main.h"
#include "menu.h"
#include "menu_helpers.h"
#include "scanline_effect.h"
#include "palette.h"
#include "party_menu.h"
#include "pokemon_icon.h"
#include "sprite.h"
#include "item.h"
#include "task.h"
#include "bg.h"
#include "gpu_regs.h"
#include "window.h"
#include "text.h"
#include "text_window.h"
#include "international_string_util.h"
#include "strings.h"
#include "battle_ai_main.h"
#include "battle_ai_util.h"
#include "list_menu.h"
#include "decompress.h"
#include "trainer_pokemon_sprites.h"
#include "malloc.h"
#include "string_util.h"
#include "util.h"
#include "data.h"
#include "reset_rtc_screen.h"
#include "reshow_battle_screen.h"
#include "constants/abilities.h"
#include "constants/battle_move_effects.h"
#include "constants/party_menu.h"
#include "constants/moves.h"
#include "constants/items.h"
#include "constants/rgb.h"
#include "constants/hold_effects.h"

#define MAX_MODIFY_DIGITS 4  /* BATTLE_INSPECTOR */


// Kleen | Inspect one field at a time. A draft belongs to this battler
// and row, never to the saved Pokémon until the player confirms it.
struct BattleDebugModifyArrows
{
    u16 minValue, maxValue;
    int currValue, originalValue;
    u8 currentDigit, maxDigits; // 0 is ones, 1 is tens, and so on.
    void *modifiedValPtr;
    u8 typeOfVal;
};

struct BattleDebugMenu
{
    u8 battlerId, order[MAX_BATTLERS_COUNT], count;
    u8 header, body, footer;
    u8 currentMainListItemId, currentSecondaryListItemId;
    u8 activeWindow, groupTop, rowTop;
    s16 repeat;
    u16 blockedDirections;
    struct BattleDebugModifyArrows modifyArrows;
    const struct BitfieldInfo *bitfield;
};

struct __attribute__((__packed__)) BitfieldInfo
{
    u8 bitsCount;
    u8 currBit;
};

enum
{
    LIST_ITEM_MOVES,
    LIST_ITEM_ABILITY,
    LIST_ITEM_HELD_ITEM,
    LIST_ITEM_PP,
    LIST_ITEM_TYPES,
    LIST_ITEM_STATS,
    LIST_ITEM_STAT_STAGES,
    LIST_ITEM_STATUS1,
    LIST_ITEM_STATUS2,
    LIST_ITEM_STATUS3,
    LIST_ITEM_STATUS4,
    LIST_ITEM_SIDE_STATUS,
    LIST_ITEM_AI,
    LIST_ITEM_AI_MOVES_PTS,
    LIST_ITEM_AI_INFO,
    LIST_ITEM_AI_PARTY,
    LIST_ITEM_VARIOUS,
    LIST_ITEM_GIMMICKS,
    LIST_ITEM_COUNT
};

enum
{
    ACTIVE_WIN_MAIN,
    ACTIVE_WIN_SECONDARY,
    ACTIVE_WIN_MODIFY
};

enum
{
    VAL_U8,
    VAL_U16,
    VAL_U32,
    VAL_BITFIELD_8,
    VAL_BITFIELD_16,
    VAL_BITFIELD_32,
    VAR_SIDE_STATUS,
    VAR_SHOW_HP,
    VAR_SUBSTITUTE,
    VAR_IN_LOVE,
    VAR_U16_4_ENTRIES,
    VAL_S8,
    VAL_ALL_STAT_STAGES,
};

enum
{
    LIST_SIDE_REFLECT,
    LIST_SIDE_LIGHTSCREEN,
    LIST_SIDE_SPIKES,
    LIST_SIDE_SAFEGUARD,
    LIST_SIDE_MIST,
    LIST_SIDE_AURORA_VEIL,
    LIST_SIDE_LUCKY_CHANT,
    LIST_SIDE_TAILWIND,
    LIST_SIDE_STEALTH_ROCK,
    LIST_SIDE_TOXIC_SPIKES,
    LIST_SIDE_STICKY_WEB,
    LIST_SIDE_STEELSURGE,
};

enum
{
    VARIOUS_SHOW_HP,
    VARIOUS_SUBSTITUTE_HP,
    VARIOUS_IN_LOVE,
};

// Static Declarations
static const u8 *GetHoldEffectName(u16 holdEffect);

// const rom data
static const u8 sText_HoldEffect[] = _("Hold Effect");
static const u8 sText_Ability[] = _("Ability");
static const u8 sText_Moves[] = _("Moves");
static const u8 sText_Stats[] = _("Stats");
static const u8 sText_StatStages[] = _("Stages");
static const u8 sText_Status1[] = _("Ailments");
static const u8 sText_Status2[] = _("Volatile");
static const u8 sText_Status3[] = _("Effects");
static const u8 sText_Status4[] = _("Charge");
static const u8 sText_HeldItem[] = _("Held item");
static const u8 sText_SideStatus[] = _("Team");
static const u8 sText_MaxHp[] = _("HP Max");
static const u8 sText_CurrHp[] = _("HP Current");
static const u8 sText_Freeze[] = _("Freeze");
static const u8 sText_Frostbite[] = _("Frostbite");
static const u8 sText_ToxicPoison[] = _("Toxic Poison");
static const u8 sText_ToxicCounter[] = _("Toxic Counter");
static const u8 sText_Flinch[] = _("Flinch");
static const u8 sText_Uproar[] = _("Uproar");
static const u8 sText_Bide[] = _("Bide");
static const u8 sText_LockConfuse[] = _("Lock Confuse");
static const u8 sText_MultipleTurns[] = _("MultipleTurns");
static const u8 sText_FocusEnergy[] = _("Focus Energy");
static const u8 sText_Transformed[] = _("Transformed");
static const u8 sText_Recharge[] = _("Recharge");
static const u8 sText_Rage[] = _("Rage");
static const u8 sText_Substitute[] = _("Substitute");
static const u8 sText_SubstituteHp[] = _("Substitute HP");
static const u8 sText_DestinyBond[] = _("Destiny Bond");
static const u8 sText_CantEscape[] = _("Cant Escape");
static const u8 sText_Nightmare[] = _("Nightmare");
static const u8 sText_Cursed[] = _("Cursed");
static const u8 sText_Foresight[] = _("Foresighted");
static const u8 sText_DefenseCurl[] = _("Def Curled");
static const u8 sText_Tormented[] = _("Tormented");
static const u8 sText_AlwaysHits[] = _("Sure Hit");
static const u8 sText_ChargedUp[] = _("Charged Up");
static const u8 sText_Rooted[] = _("Rooted");
static const u8 sText_Yawned[] = _("Yawned");
static const u8 sText_Minimized[] = _("Minimized");
static const u8 sText_NoCrit[] = _("No Crit");
static const u8 sText_Imprisoned[] = _("Imprison");
static const u8 sText_Reflect[] = _("Reflect");
static const u8 sText_LightScreen[] = _("Light Screen");
static const u8 sText_Spikes[] = _("Spikes");
static const u8 sText_Safeguard[] = _("Safeguard");
static const u8 sText_Mist[] = _("Mist");
static const u8 sText_ShowOpponentHP[] = _("Opponent Hp");
static const u8 sText_Types[] = _("Types");
static const u8 sText_GastroAcid[] = _("Gastro Acid");
static const u8 sText_SmackDown[] = _("Smacked Down");
static const u8 sText_MiracleEye[] = _("Miracle Eye");
static const u8 sText_AquaRing[] = _("Aqua Ring");
static const u8 sText_LaserFocus[] = _("Laser Focused");
static const u8 sText_Electrified[] = _("Electrified");
static const u8 sText_AuroraVeil[] = _("Aurora Veil");
static const u8 sText_LuckyChant[] = _("Lucky Chant");
static const u8 sText_Tailwind[] = _("Tailwind");
static const u8 sText_PP[] = _("PP");
static const u8 sText_StealthRock[] = _("Stealth Rock");
static const u8 sText_ToxicSpikes[] = _("Toxic Spikes");
static const u8 sText_StickyWeb[] = _("Sticky Web");
static const u8 sText_Steelsurge[] = _("Steelsurge");
static const u8 sText_AI[] = _("AI");
static const u8 sText_NoBadMoves[] = _("No Bad Moves");
static const u8 sText_Viability[] = _("Viability");
static const u8 sText_TryFaint[] = _("Try Faint");
static const u8 sText_SetUpFirstTurn[] = _("Setup 1 turn");
static const u8 sText_Risky[] = _("Risky");
static const u8 sText_StrongestMove[] = _("Most dmg move");
static const u8 sText_Various[] = _("Other");
static const u8 sText_ShowHP[] = _("Show HP");
static const u8 sText_PreferBatonPass[] = _("Baton Pass");
static const u8 sText_InDoubles[] = _("In Doubles");
static const u8 sText_HpAware[] = _("HP aware");
static const u8 sText_Unknown[] = _("Unknown");
static const u8 sText_InLove[] = _("In Love");
static const u8 sText_AIMovePts[] = _("AI scores");
static const u8 sText_AiKnowledge[] = _("AI intel");
static const u8 sText_AiParty[] = _("AI party");

static const u8 sText_EmptyString[] = _("");

static const struct BitfieldInfo sStatus1Bitfield[] =
{
    {/*Sleep*/ 3, 0},
    {/*Poison*/ 1, 3},
    {/*Burn*/ 1, 4},
    {/*Freeze*/ 1, 5},
    {/*Paralysis*/1, 6},
    {/*Toxic Poison*/ 1, 7},
    {/*Toxic Counter*/ 4, 8},
    {/*Frostbite*/ 1, 12},
};

static const struct BitfieldInfo sStatus2Bitfield[] =
{
    {/*Confusion*/ 3, 0},
    {/*Flinch*/ 1, 3},
    {/*Uproar*/ 3, 4},
    // Dragon Cheer (bit 7) is not in this menu.
    {/*Bide*/ 2, 8},
    {/*Lock Confuse*/ 2, 10},
    {/*Multiple Turns*/ 1, 12},
    // Wrap bits are omitted. Done in various.
    // In Love bits are omitted. Done in various.
    {/*(Focus Energy*/ 1, 20},
    // Transform is intentionally absent from the editable list.
    {/*Recharge*/ 1, 22},
    {/*Rage*/ 1, 23},
    {/*Substitute*/ 1, 24},
    {/*Destiny bond*/ 1, 25},
    {/*Can't escape*/ 1, 26},
    {/*Nightmares*/ 1, 27},
    {/*Cursed*/ 1, 28},
    {/*Foresighted*/ 1, 29},
    {/*Defense Curled*/ 1, 30},
    {/*Tormented*/ 1, 31},
};

static const struct BitfieldInfo sStatus3Bitfield[] =
{
    {/*Always hits*/ 2, 3}, // bits 3-4, leaving Perish Song (5) alone
    //*Perish Song*/ 1, 5},
    // On Air 1, 6,
    // Underground 1, 7,
    {/*Minimized*/ 1, 8},
    {/*Charged Up*/ 1, 9},
    {/*Rooted*/ 1, 10},
    {/*Yawn*/ 2, 11},
    {/*Imprison*/ 1, 13},
    // Grudge 1, 14,
    {/*No Crit*/ 1, 15},
    {/*Gastro Acid*/ 1, 16},
    // Embargo 1, 17,
    // Underwater 1, 18,
    // Intimidated Mons 1, 19,
    // Traced 1, 20,
    {/*Smacked Down*/ 1, 21},
    // Me First 1, 22,
    // Telekinesis 1, 23,
    // Phantom Force 1, 24},
    {/*Miracle Eyed*/ 1, 25},
    // Magnet Rise 1, 26,
    // Heal Block 1, 27,
    {/*Aqua Ring*/ 1, 28},
    {/*Laser Focus*/ 1, 29},
    // Power Trick 1, 30,
};

static const struct BitfieldInfo sStatus4Bitfield[] =
{
    {/*Electrified*/ 1, 0,}
};

static const struct BitfieldInfo sAIBitfield[] =
{
    {/*Check bad move*/ 1, 0},
    {/*Try To Faint*/ 1, 1},
    {/*Viability*/ 1, 2},
    {/*Set up first turn*/ 1, 3},
    {/*Risky*/ 1, 4},
    {/*Prefer Strongest Move*/ 1, 5},
    {/*Prefer Baton Pass*/ 1, 6},
    {/*In Doubles*/ 1, 7},
    {/*Hp aware*/ 1, 8},
    {/*Unknown*/ 1, 9},
};



static const u8 sTextAbilities[] = _("Abilities");
static const u8 sTextGimmicks[] = _("Gimmicks");
static const u8 sTextAiFlags[] = _("AI flags");
static const u8 *const sGroups[] =
{
    [LIST_ITEM_MOVES] = sText_Moves,
    [LIST_ITEM_ABILITY] = sTextAbilities,
    [LIST_ITEM_HELD_ITEM] = sText_HeldItem,
    [LIST_ITEM_PP] = sText_PP,
    [LIST_ITEM_TYPES] = sText_Types,
    [LIST_ITEM_STATS] = sText_Stats,
    [LIST_ITEM_STAT_STAGES] = sText_StatStages,
    [LIST_ITEM_STATUS1] = sText_Status1,
    [LIST_ITEM_STATUS2] = sText_Status2,
    [LIST_ITEM_STATUS3] = sText_Status3,
    [LIST_ITEM_STATUS4] = sText_Status4,
    [LIST_ITEM_SIDE_STATUS] = sText_SideStatus,
    [LIST_ITEM_AI] = sTextAiFlags,
    [LIST_ITEM_AI_MOVES_PTS] = sText_AIMovePts,
    [LIST_ITEM_AI_INFO] = sText_AiKnowledge,
    [LIST_ITEM_AI_PARTY] = sText_AiParty,
    [LIST_ITEM_VARIOUS] = sText_Various,
    [LIST_ITEM_GIMMICKS] = sTextGimmicks,
};
STATIC_ASSERT(ARRAY_COUNT(sGroups) == LIST_ITEM_COUNT, InspectorGroups);

static const struct ListMenuItem sVariousListItems[] =
{
    {sText_ShowHP, VARIOUS_SHOW_HP},
    {sText_SubstituteHp, VARIOUS_SUBSTITUTE_HP},
    {sText_InLove, VARIOUS_IN_LOVE},
};

static const struct ListMenuItem sAIListItems[] =
{
    {sText_NoBadMoves, 0},
    {sText_TryFaint, 1},
    {sText_Viability, 2},
    {sText_SetUpFirstTurn, 3},
    {sText_Risky, 4},
    {sText_StrongestMove, 5},
    {sText_PreferBatonPass, 6},
    {sText_InDoubles, 7},
    {sText_HpAware, 8},
    // {sText_Unknown, 9},
};

static const struct ListMenuItem sStatsListItems[] =
{
    {sText_CurrHp, 0},
    {sText_MaxHp, 1},
    {gText_Attack, 2},
    {gText_Defense, 3},
    {gText_Speed, 4},
    {gText_SpAtk, 5},
    {gText_SpDef, 6},
};

static const struct ListMenuItem sStatus1ListItems[] =
{
    {gText_Sleep, 0},
    {gText_Poison, 1},
    {gText_Burn, 2},
    {sText_Freeze, 3},
    {gText_Paralysis, 4},
    {sText_ToxicPoison, 5},
    {sText_ToxicCounter, 6},
    {sText_Frostbite, 7},
};

static const struct ListMenuItem sStatus2ListItems[] =
{
    {gText_Confusion, 0},
    {sText_Flinch, 1},
    {sText_Uproar, 2},
    {sText_Bide, 3},
    {sText_LockConfuse, 4},
    {sText_MultipleTurns, 5},
    {sText_FocusEnergy, 6},
    {sText_Recharge, 7},
    {sText_Rage, 8},
    {sText_Substitute, 9},
    {sText_DestinyBond, 10},
    {sText_CantEscape, 11},
    {sText_Nightmare, 12},
    {sText_Cursed, 13},
    {sText_Foresight, 14},
    {sText_DefenseCurl, 15},
    {sText_Tormented, 16},
};

static const struct ListMenuItem sStatus3ListItems[] =
{
    {sText_AlwaysHits, 0},
    {sText_Minimized, 1},
    {sText_ChargedUp, 2},
    {sText_Rooted, 3},
    {sText_Yawned, 4},
    {sText_Imprisoned, 5},
    {sText_NoCrit, 6},
    {sText_GastroAcid, 7},
    {sText_SmackDown, 8},
    {sText_MiracleEye, 9},
    {sText_AquaRing, 10},
    {sText_LaserFocus, 11},
};

static const struct ListMenuItem sStatus4ListItems[] =
{
    {sText_Electrified, 0},
};

// Position in each visible list indexes the corresponding packed field.  [BATTLE_INSPECTOR]
STATIC_ASSERT(ARRAY_COUNT(sStatus1ListItems) == ARRAY_COUNT(sStatus1Bitfield), DebugStatus1Rows);
STATIC_ASSERT(ARRAY_COUNT(sStatus2ListItems) == ARRAY_COUNT(sStatus2Bitfield), DebugStatus2Rows);
STATIC_ASSERT(ARRAY_COUNT(sStatus3ListItems) == ARRAY_COUNT(sStatus3Bitfield), DebugStatus3Rows);
STATIC_ASSERT(ARRAY_COUNT(sStatus4ListItems) == ARRAY_COUNT(sStatus4Bitfield), DebugStatus4Rows);

static const struct ListMenuItem sSideStatusListItems[] =
{
    {sText_Reflect, LIST_SIDE_REFLECT},
    {sText_LightScreen, LIST_SIDE_LIGHTSCREEN},
    {sText_Spikes, LIST_SIDE_SPIKES},
    {sText_Safeguard, LIST_SIDE_SAFEGUARD},
    {sText_Mist, LIST_SIDE_MIST},
    {sText_AuroraVeil, LIST_SIDE_AURORA_VEIL},
    {sText_LuckyChant, LIST_SIDE_LUCKY_CHANT},
    {sText_Tailwind, LIST_SIDE_TAILWIND},
    {sText_StealthRock, LIST_SIDE_STEALTH_ROCK},
    {sText_ToxicSpikes, LIST_SIDE_TOXIC_SPIKES},
    {sText_StickyWeb, LIST_SIDE_STICKY_WEB},
    {sText_Steelsurge, LIST_SIDE_STEELSURGE},
};


static void SyncInspectorEdit(struct BattleDebugMenu *data);
static u8 *GetSideStatusValue(struct BattleDebugMenu *data, bool32 changeStatus, bool32 statusTrue);

static u32 GetBitfieldToAndValue(u32 currBit, u32 bitsCount)
{
    u32 i;
    u32 toAnd = 0;

    for (i = 0; i < bitsCount; i++)
        toAnd |= (1u << (currBit + i));

    return toAnd;
}

static u32 GetBitfieldValue(u32 value, u32 currBit, u32 bitsCount)
{
    return (value & (GetBitfieldToAndValue(currBit, bitsCount))) >> currBit;
}

// Kleen | Effects created by the inspector still need a real source.
// Prefer the facing foe, then the other flank. A commanding Tatsugiri
// is alive for battle bookkeeping, but cannot be the source of a trap.
static u32 InspectorFoe(u32 id)
{
    u32 pos = BATTLE_OPPOSITE(GetBattlerPosition(id));
    for (u32 i = 0; i < 2; ++i, pos = BATTLE_PARTNER(pos))
    {
        u32 foe = GetBattlerAtPosition(pos);
        if (IsBattlerAlive(foe) && !IsCommanding(foe))
            return foe;
    }
    return MAX_BATTLERS_COUNT;
}

static u32 InspectorMask(const struct BattleDebugMenu *data)
{
    const struct BitfieldInfo *field = &data->bitfield[data->currentSecondaryListItemId];
    return GetBitfieldToAndValue(field->currBit, field->bitsCount);
}

// Uproar, Bide and rampage all skip the next Fight prompt. Their
// countdowns are only safe to start with a matching move and PP slot.
static u32 InspectorLockSlot(u32 id, u32 mask)
{
    u32 effect = mask == STATUS2_UPROAR ? EFFECT_UPROAR : mask == STATUS2_BIDE ? EFFECT_BIDE : EFFECT_RAMPAGE;
    for (u32 i = 0; i < MAX_MON_MOVES; ++i)
    {
        u32 move = gBattleMons[id].moves[i];
        if (move != MOVE_NONE && move < MOVES_COUNT && gBattleMoves[move].effect == effect)
            return i;
    }
    return MAX_MON_MOVES;
}

// Kleen | Use the same validation for the key legend and for A. An
// invalid draft remains editable, and B still cancels without writing.
static const u8 *InspectorProblem(const struct BattleDebugMenu *data)
{
    static const u8 invalidItem[] = _("Invalid item ID    B Cancel");
    static const u8 empty[] = _("Keep one move    B Cancel");
    static const u8 gap[] = _("Fill earlier slots first    B Cancel");
    static const u8 clearLast[] = _("Clear last slot first    B Cancel");
    static const u8 queued[] = _("Move already queued    B Cancel");
    static const u8 missingTimer[] = _("Set a move timer first    B Cancel");
    static const u8 locked[] = _("Already locked    B Cancel");
    static const u8 missingMove[] = _("Needs matching move    B Cancel");
    static const u8 missingFoe[] = _("Needs a live foe    B Cancel");
    u32 id = data->battlerId;
    u32 row = data->currentSecondaryListItemId;
    u32 value = data->modifyArrows.currValue;
    const struct BattlePokemon *mon = &gBattleMons[id];
    switch (data->currentMainListItemId)
    {
    case LIST_ITEM_HELD_ITEM:
        if (!DebugCanSelectItem(value))
            return invalidItem;
        break;
    case LIST_ITEM_MOVES:
        // The controller counts occupied slots, then allows navigation
        // only up to that count. Never create an unreachable move or
        // leave a battler with no usable slot (including Replace all).
        if (!value && (!row || row == MAX_MON_MOVES))
            return empty;
        if (row != MAX_MON_MOVES)
        {
            for (u32 i = 0; i < MAX_MON_MOVES; ++i)
            {
                if (value && i < row && !mon->moves[i])
                    return gap;
                if (!value && i > row && mon->moves[i])
                    return clearLast;
            }
        }
        // The engine re-targets a replaced ordinary move. It cannot
        // recover a deleted slot, or rebuild a committed powered move.
        // A forced follow-up also has to keep its original move.
        if (((mon->status2 & (STATUS2_MULTIPLETURNS | STATUS2_RECHARGE))
             || (gChosenActionByBattler[id] == B_ACTION_USE_MOVE && (!value
                 || gBattleStruct->zmove.toBeUsed[id] || gBattleStruct->dynamax.usingMaxMove[id])))
            && gBattleStruct->chosenMovePositions[id] < MAX_MON_MOVES
            && (row == MAX_MON_MOVES || row == gBattleStruct->chosenMovePositions[id])
            && value != mon->moves[gBattleStruct->chosenMovePositions[id]])
            return queued;
        break;
    case LIST_ITEM_STATUS2:
        if (value && !data->modifyArrows.originalValue)
        {
            u32 mask = InspectorMask(data);
            if (mask == STATUS2_MULTIPLETURNS)
                return missingTimer;
            if ((mask & (STATUS2_UPROAR | STATUS2_BIDE | STATUS2_LOCK_CONFUSE | STATUS2_ESCAPE_PREVENTION))
                && InspectorFoe(id) == MAX_BATTLERS_COUNT)
                return missingFoe;
            if (mask & (STATUS2_UPROAR | STATUS2_BIDE | STATUS2_LOCK_CONFUSE | STATUS2_RECHARGE))
            {
                if (mon->status2 & (STATUS2_MULTIPLETURNS | STATUS2_RECHARGE))
                    return locked;
                if (mask != STATUS2_RECHARGE && InspectorLockSlot(id, mask) == MAX_MON_MOVES)
                    return missingMove;
            }
        }
        break;
    case LIST_ITEM_STATUS3:
        if (value && !data->modifyArrows.originalValue && InspectorMask(data) == STATUS3_ALWAYS_HITS
            && InspectorFoe(id) == MAX_BATTLERS_COUNT)
            return missingFoe;
        break;
    case LIST_ITEM_VARIOUS:
        if (value && row == VARIOUS_IN_LOVE && InspectorFoe(id) == MAX_BATTLERS_COUNT)
            return missingFoe;
        break;
    }
    return NULL;
}

static void InspectorVolatile(struct BattleDebugMenu *data)
{
    u32 id = data->battlerId;
    u32 value = data->modifyArrows.currValue;
    u32 mask = InspectorMask(data);
    struct DisableStruct *state = &gDisableStructs[id];
    if (data->currentMainListItemId == LIST_ITEM_STATUS3)
    {
        // Opened at action selection, so one turn remains. A bare
        // Charged Up flag with a zero timer would never expire.
        if (mask == STATUS3_CHARGED_UP)
            state->chargeTimer = value;
        else if (mask == STATUS3_LASER_FOCUS)
            state->laserFocusTimer = value;
        else if (mask == STATUS3_ALWAYS_HITS)
        {
            // Changing the duration of a real Lock-On keeps its user.
            if (!value)
                state->battlerWithSureHit = 0;
            else if (!data->modifyArrows.originalValue)
                state->battlerWithSureHit = InspectorFoe(id);
        }
        return;
    }
    if (mask == STATUS2_ESCAPE_PREVENTION)
        state->battlerPreventingEscape = value ? InspectorFoe(id) : 0;
    else if (mask == STATUS2_RECHARGE)
    {
        state->rechargeTimer = value;
        // The attack canceller consumes the turn, but first the engine
        // reads the locked move. A fresh battle starts with MOVE_NONE.
        gLockedMoves[id] = value ? gBattleMons[id].moves[0] : MOVE_NONE;
        if (value)
            gBattleStruct->chosenMovePositions[id] = 0;
    }
    else if (mask & (STATUS2_MULTIPLETURNS | STATUS2_UPROAR | STATUS2_BIDE | STATUS2_LOCK_CONFUSE))
    {
        if (!value)
        {
            // Use the ordinary interruption path to free both Sky Drop
            // partners and remove any remaining action lock together.
            CancelMultiTurnMoves(id);
            gLockedMoves[id] = MOVE_NONE;
        }
        else if (!data->modifyArrows.originalValue)
        {
            u32 slot = InspectorLockSlot(id, mask);
            gBattleMons[id].status2 |= STATUS2_MULTIPLETURNS;
            gLockedMoves[id] = gBattleMons[id].moves[slot];
            gBattleStruct->chosenMovePositions[id] = slot;
            gBattleStruct->moveTarget[id] = InspectorFoe(id);
            if (mask == STATUS2_BIDE)
                gBideDmg[id] = 0;
        }
    }
}

// Move selection caches live outside the party. Replacing a move must
// not leave a Choice user locked to a move they can no longer select.
static void InspectorMoveState(u32 id)
{
    u16 *moves = gBattleMons[id].moves;
    struct DisableStruct *state = &gDisableStructs[id];
    if (gMoveSelectionCursor[id] >= MAX_MON_MOVES || !moves[gMoveSelectionCursor[id]])
        gMoveSelectionCursor[id] = 0;
    if (state->encoredMove && (state->encoredMovePos >= MAX_MON_MOVES || moves[state->encoredMovePos] != state->encoredMove))
    {
        state->encoredMove = MOVE_NONE;
        state->encoredMovePos = state->encoreTimer = 0;
    }
    if (state->disabledMove && GetMoveSlot(moves, state->disabledMove) == MAX_MON_MOVES)
    {
        state->disabledMove = MOVE_NONE;
        state->disableTimer = 0;
    }
    if (gBattleStruct->choicedMove[id] && gBattleStruct->choicedMove[id] != MOVE_UNAVAILABLE
        && GetMoveSlot(moves, gBattleStruct->choicedMove[id]) == MAX_MON_MOVES)
        gBattleStruct->choicedMove[id] = MOVE_NONE;
}

static void UpdateBattlerValue(struct BattleDebugMenu *data)
{
    u32 i;
    switch (data->modifyArrows.typeOfVal)
    {
    case VAL_U8:
        *(u8 *)(data->modifyArrows.modifiedValPtr) = data->modifyArrows.currValue;
        break;
    case VAL_S8:
        *(s8 *)(data->modifyArrows.modifiedValPtr) = data->modifyArrows.currValue;
        break;
    case VAL_U16:
        *(u16 *)(data->modifyArrows.modifiedValPtr) = data->modifyArrows.currValue;
        break;
    case VAR_U16_4_ENTRIES:
        ((u16 *)(data->modifyArrows.modifiedValPtr))[0] = data->modifyArrows.currValue;
        ((u16 *)(data->modifyArrows.modifiedValPtr))[1] = data->modifyArrows.currValue;
        ((u16 *)(data->modifyArrows.modifiedValPtr))[2] = data->modifyArrows.currValue;
        ((u16 *)(data->modifyArrows.modifiedValPtr))[3] = data->modifyArrows.currValue;
        break;
    case VAL_ALL_STAT_STAGES:
        for (i = STAT_ATK; i < NUM_BATTLE_STATS; i++)
            gBattleMons[data->battlerId].statStages[i] = data->modifyArrows.currValue;
        break;
    case VAL_U32:
        *(u32 *)(data->modifyArrows.modifiedValPtr) = data->modifyArrows.currValue;
        break;
    case VAL_BITFIELD_32:
        // A new major condition replaces its predecessor. The toxic counter
        // belongs only to toxic poison. Preserve unrelated packed bits.
        if (data->currentMainListItemId == LIST_ITEM_STATUS1)
        {
            u32 *status = data->modifyArrows.modifiedValPtr;
            if (data->currentSecondaryListItemId == 6)
            {
                if (data->modifyArrows.currValue)
                    *status = (*status & ~STATUS1_ANY) | STATUS1_TOXIC_POISON;
            }
            else if (data->modifyArrows.currValue)
                *status &= ~(STATUS1_ANY | STATUS1_TOXIC_COUNTER);
            else if (data->currentSecondaryListItemId == 5)
                *status &= ~STATUS1_TOXIC_COUNTER;
        }
        if (data->currentMainListItemId == LIST_ITEM_STATUS2 || data->currentMainListItemId == LIST_ITEM_STATUS3)
            InspectorVolatile(data);
        if (data->currentMainListItemId == LIST_ITEM_STATUS2 && data->currentSecondaryListItemId == 9)
        {
            // The on/off row and numeric HP row must agree on both the
            // damage absorber and the substitute sprite after returning.
            u32 id = data->battlerId;
            gDisableStructs[id].substituteHP = data->modifyArrows.currValue
                ? min(255, max(1, gBattleMons[id].maxHP / 4)) : 0;
            gBattleSpritesDataPtr->battlerData[id].behindSubstitute = data->modifyArrows.currValue;
        }
        *(u32 *)(data->modifyArrows.modifiedValPtr) &= ~(GetBitfieldToAndValue(data->bitfield[data->currentSecondaryListItemId].currBit, data->bitfield[data->currentSecondaryListItemId].bitsCount));
        *(u32 *)(data->modifyArrows.modifiedValPtr) |= ((u32)data->modifyArrows.currValue << data->bitfield[data->currentSecondaryListItemId].currBit);
        break;
    case VAR_SIDE_STATUS:
        *GetSideStatusValue(data, TRUE, data->modifyArrows.currValue != 0) = data->modifyArrows.currValue;
        break;
    case VAR_SHOW_HP:
        (*(struct BattleSpriteInfo*)(data->modifyArrows.modifiedValPtr)).hpNumbersNoBars = data->modifyArrows.currValue;
        break;
    case VAR_SUBSTITUTE:
        *(u8 *)(data->modifyArrows.modifiedValPtr) = data->modifyArrows.currValue;
        if (*(u8 *)(data->modifyArrows.modifiedValPtr) == 0)
        {
            gBattleMons[data->battlerId].status2 &= ~STATUS2_SUBSTITUTE;
            gBattleSpritesDataPtr->battlerData[data->battlerId].behindSubstitute = 0;
        }
        else
        {
            gBattleMons[data->battlerId].status2 |= STATUS2_SUBSTITUTE;
            gBattleSpritesDataPtr->battlerData[data->battlerId].behindSubstitute = 1;
        }
        break;
    case VAR_IN_LOVE:
        if (data->modifyArrows.currValue)
        {
            u32 foe = InspectorFoe(data->battlerId);
            if (foe < MAX_BATTLERS_COUNT)
                gBattleMons[data->battlerId].status2 |= STATUS2_INFATUATED_WITH(foe);
        }
        else
        {
            gBattleMons[data->battlerId].status2 &= ~STATUS2_INFATUATION;
        }
        break;
    }
    // Commit exactly this field while the selected row is still known.  [BATTLE_INSPECTOR]
    // Leaving the inspector must never copy the entire battle snapshot.
    if (data->currentMainListItemId == LIST_ITEM_MOVES)
        InspectorMoveState(data->battlerId);
    SyncInspectorEdit(data);
}

static u8 *GetSideStatusValue(struct BattleDebugMenu *data, bool32 changeStatus, bool32 statusTrue)
{
    struct SideTimer *sideTimer = &gSideTimers[GetBattlerSide(data->battlerId)];

    switch (data->currentSecondaryListItemId)
    {
    case LIST_SIDE_REFLECT:
        if (changeStatus)
        {
            if (statusTrue)
                *(u32 *)(data->modifyArrows.modifiedValPtr) |= SIDE_STATUS_REFLECT;
            else
                *(u32 *)(data->modifyArrows.modifiedValPtr) &= ~SIDE_STATUS_REFLECT;
            sideTimer->reflectBattlerId = data->battlerId;
        }
        return &sideTimer->reflectTimer;
    case LIST_SIDE_LIGHTSCREEN:
        if (changeStatus)
        {
            if (statusTrue)
                *(u32 *)(data->modifyArrows.modifiedValPtr) |= SIDE_STATUS_LIGHTSCREEN;
            else
                *(u32 *)(data->modifyArrows.modifiedValPtr) &= ~SIDE_STATUS_LIGHTSCREEN;
            sideTimer->lightscreenBattlerId = data->battlerId;
        }
        return &sideTimer->lightscreenTimer;
    case LIST_SIDE_SPIKES:
        if (changeStatus)
        {
            if (statusTrue)
                *(u32 *)(data->modifyArrows.modifiedValPtr) |= SIDE_STATUS_SPIKES;
            else
                *(u32 *)(data->modifyArrows.modifiedValPtr) &= ~SIDE_STATUS_SPIKES;
        }
        return &sideTimer->spikesAmount;
    case LIST_SIDE_SAFEGUARD:
        if (changeStatus)
        {
            if (statusTrue)
                *(u32 *)(data->modifyArrows.modifiedValPtr) |= SIDE_STATUS_SAFEGUARD;
            else
                *(u32 *)(data->modifyArrows.modifiedValPtr) &= ~SIDE_STATUS_SAFEGUARD;
            sideTimer->safeguardBattlerId = data->battlerId;
        }
        return &sideTimer->safeguardTimer;
    case LIST_SIDE_MIST:
        if (changeStatus)
        {
            if (statusTrue)
                *(u32 *)(data->modifyArrows.modifiedValPtr) |= SIDE_STATUS_MIST;
            else
                *(u32 *)(data->modifyArrows.modifiedValPtr) &= ~SIDE_STATUS_MIST;
            sideTimer->mistBattlerId = data->battlerId;
        }
        return &sideTimer->mistTimer;
    case LIST_SIDE_AURORA_VEIL:
        if (changeStatus)
        {
            if (statusTrue)
                *(u32 *)(data->modifyArrows.modifiedValPtr) |= SIDE_STATUS_AURORA_VEIL;
            else
                *(u32 *)(data->modifyArrows.modifiedValPtr) &= ~SIDE_STATUS_AURORA_VEIL;
            sideTimer->auroraVeilBattlerId = data->battlerId;
        }
        return &sideTimer->auroraVeilTimer;
    case LIST_SIDE_LUCKY_CHANT:
        if (changeStatus)
        {
            if (statusTrue)
                *(u32 *)(data->modifyArrows.modifiedValPtr) |= SIDE_STATUS_LUCKY_CHANT;
            else
                *(u32 *)(data->modifyArrows.modifiedValPtr) &= ~SIDE_STATUS_LUCKY_CHANT;
            sideTimer->luckyChantBattlerId = data->battlerId;
        }
        return &sideTimer->luckyChantTimer;
    case LIST_SIDE_TAILWIND:
        if (changeStatus)
        {
            if (statusTrue)
                *(u32 *)(data->modifyArrows.modifiedValPtr) |= SIDE_STATUS_TAILWIND;
            else
                *(u32 *)(data->modifyArrows.modifiedValPtr) &= ~SIDE_STATUS_TAILWIND;
            sideTimer->tailwindBattlerId = data->battlerId;
        }
        return &sideTimer->tailwindTimer;
    case LIST_SIDE_STEALTH_ROCK:
        if (changeStatus)
        {
            if (statusTrue)
                *(u32 *)(data->modifyArrows.modifiedValPtr) |= SIDE_STATUS_STEALTH_ROCK;
            else
                *(u32 *)(data->modifyArrows.modifiedValPtr) &= ~SIDE_STATUS_STEALTH_ROCK;
        }
        return &sideTimer->stealthRockAmount;
    case LIST_SIDE_TOXIC_SPIKES:
        if (changeStatus)
        {
            if (statusTrue)
                *(u32 *)(data->modifyArrows.modifiedValPtr) |= SIDE_STATUS_TOXIC_SPIKES;
            else
                *(u32 *)(data->modifyArrows.modifiedValPtr) &= ~SIDE_STATUS_TOXIC_SPIKES;
        }
        return &sideTimer->toxicSpikesAmount;
    case LIST_SIDE_STICKY_WEB:
        if (changeStatus)
        {
            // Mirror Armor needs the setter, and Defiant needs the
            // original side even if the setter switches or faints.
            u32 foe = InspectorFoe(data->battlerId);
            sideTimer->stickyWebBattlerId = statusTrue && foe < MAX_BATTLERS_COUNT ? foe : 0xFF;
            sideTimer->stickyWebBattlerSide = statusTrue ? BATTLE_OPPOSITE(GetBattlerSide(data->battlerId)) : 0xFF;
            if (statusTrue)
                *(u32 *)(data->modifyArrows.modifiedValPtr) |= SIDE_STATUS_STICKY_WEB;
            else
                *(u32 *)(data->modifyArrows.modifiedValPtr) &= ~SIDE_STATUS_STICKY_WEB;
        }
        return &sideTimer->stickyWebAmount;
    case LIST_SIDE_STEELSURGE:
        if (changeStatus)
        {
            if (statusTrue)
                *(u32 *)(data->modifyArrows.modifiedValPtr) |= SIDE_STATUS_STEELSURGE;
            else
                *(u32 *)(data->modifyArrows.modifiedValPtr) &= ~SIDE_STATUS_STEELSURGE;
        }
        return &sideTimer->steelsurgeAmount;
    default:
        return NULL;
    }
}

// Kleen | Row descriptors are also used to preview values while browsing.
// This function must never write through a pointer or consume any RNG.
static void DescribeRow(struct BattleDebugMenu *data)
{
    switch (data->currentMainListItemId)
    {
    case LIST_ITEM_ABILITY:
        data->modifyArrows.minValue = 0;
        data->modifyArrows.maxValue = ABILITIES_COUNT - 1;
        data->modifyArrows.maxDigits = 3;
        data->modifyArrows.modifiedValPtr = data->currentSecondaryListItemId == 0
            ? &gBattleMons[data->battlerId].ability : &gBattleMons[data->battlerId].innate;
        data->modifyArrows.typeOfVal = VAL_U16;
        data->modifyArrows.currValue = *(u16 *)data->modifyArrows.modifiedValPtr;
        break;
    case LIST_ITEM_MOVES:
        data->modifyArrows.minValue = 0;
        data->modifyArrows.maxValue = MOVES_COUNT - 1;
        data->modifyArrows.maxDigits = MOVES_COUNT > 1000 ? 4 : 3;
        if (data->currentSecondaryListItemId == 4)
        {
            data->modifyArrows.modifiedValPtr = &gBattleMons[data->battlerId].moves[0];
            data->modifyArrows.currValue = gBattleMons[data->battlerId].moves[0];
            data->modifyArrows.typeOfVal = VAR_U16_4_ENTRIES;
        }
        else
        {
            data->modifyArrows.modifiedValPtr = &gBattleMons[data->battlerId].moves[data->currentSecondaryListItemId];
            data->modifyArrows.currValue = gBattleMons[data->battlerId].moves[data->currentSecondaryListItemId];
            data->modifyArrows.typeOfVal = VAL_U16;
        }
        break;
    case LIST_ITEM_PP:
        data->modifyArrows.minValue = 0;
        data->modifyArrows.maxValue = CalculatePPWithBonus(gBattleMons[data->battlerId].moves[data->currentSecondaryListItemId], gBattleMons[data->battlerId].ppBonuses, data->currentSecondaryListItemId);
        data->modifyArrows.maxDigits = 2;
        data->modifyArrows.modifiedValPtr = &gBattleMons[data->battlerId].pp[data->currentSecondaryListItemId];
        data->modifyArrows.typeOfVal = VAL_U8;
        data->modifyArrows.currValue = gBattleMons[data->battlerId].pp[data->currentSecondaryListItemId];
        break;
    case LIST_ITEM_HELD_ITEM:
        data->modifyArrows.minValue = 0;
        data->modifyArrows.maxValue = ITEMS_COUNT - 1;
        data->modifyArrows.maxDigits = ITEMS_COUNT > 1000 ? 4 : 3;
        data->modifyArrows.modifiedValPtr = &gBattleMons[data->battlerId].item;
        data->modifyArrows.typeOfVal = VAL_U16;
        data->modifyArrows.currValue = gBattleMons[data->battlerId].item;
        break;
    case LIST_ITEM_TYPES:
        data->modifyArrows.minValue = 0;
        data->modifyArrows.maxValue = NUMBER_OF_MON_TYPES - 1;
        data->modifyArrows.maxDigits = 2;
        data->modifyArrows.modifiedValPtr = (u8 *)((&gBattleMons[data->battlerId].type1) + data->currentSecondaryListItemId);
        data->modifyArrows.typeOfVal = VAL_U8;
        data->modifyArrows.currValue = *(u8 *)((&gBattleMons[data->battlerId].type1) + data->currentSecondaryListItemId);
        break;
    case LIST_ITEM_STATS:
        // Avoid zero divisors in damage and speed calculations.  [BATTLE_INSPECTOR]
        data->modifyArrows.minValue = 1;
        data->modifyArrows.maxValue = 9999;
        data->modifyArrows.maxDigits = 4;
        if (data->currentSecondaryListItemId == 0)
        {
            data->modifyArrows.modifiedValPtr = &gBattleMons[data->battlerId].hp;
            data->modifyArrows.currValue = gBattleMons[data->battlerId].hp;
            data->modifyArrows.minValue = 1;
            data->modifyArrows.maxValue = gBattleMons[data->battlerId].maxHP;
        }
        else if (data->currentSecondaryListItemId == 1)
        {
            data->modifyArrows.modifiedValPtr = &gBattleMons[data->battlerId].maxHP;
            data->modifyArrows.minValue = gBattleMons[data->battlerId].hp;
            data->modifyArrows.currValue = gBattleMons[data->battlerId].maxHP;
        }
        else
        {
            data->modifyArrows.modifiedValPtr = (u16 *)((&gBattleMons[data->battlerId].attack) + (data->currentSecondaryListItemId - 2));
            data->modifyArrows.currValue = *(u16 *)((&gBattleMons[data->battlerId].attack) + (data->currentSecondaryListItemId - 2));
        }
        data->modifyArrows.typeOfVal = VAL_U16;
        break;
    case LIST_ITEM_STAT_STAGES:
        data->modifyArrows.minValue = 0;
        data->modifyArrows.maxValue = 12;
        data->modifyArrows.maxDigits = 2;
        if (data->currentSecondaryListItemId == NUM_BATTLE_STATS - 1) // Change all stats
        {
            data->modifyArrows.modifiedValPtr = &gBattleMons[data->battlerId].statStages[STAT_ATK];
            data->modifyArrows.currValue = gBattleMons[data->battlerId].statStages[STAT_ATK];
            data->modifyArrows.typeOfVal = VAL_ALL_STAT_STAGES;
        }
        else
        {
            data->modifyArrows.modifiedValPtr = &gBattleMons[data->battlerId].statStages[data->currentSecondaryListItemId + STAT_ATK];
            data->modifyArrows.typeOfVal = VAL_U8;
            data->modifyArrows.currValue = gBattleMons[data->battlerId].statStages[data->currentSecondaryListItemId + STAT_ATK];
        }
        break;
    case LIST_ITEM_VARIOUS:
        if (data->currentSecondaryListItemId == VARIOUS_SHOW_HP)
        {
            data->modifyArrows.minValue = 0;
            data->modifyArrows.maxValue = 1;
            data->modifyArrows.maxDigits = 1;
            data->modifyArrows.modifiedValPtr = &gBattleSpritesDataPtr->battlerData[data->battlerId];
            data->modifyArrows.typeOfVal = VAR_SHOW_HP;
            data->modifyArrows.currValue = gBattleSpritesDataPtr->battlerData[data->battlerId].hpNumbersNoBars;
        }
        else if (data->currentSecondaryListItemId == VARIOUS_SUBSTITUTE_HP)
        {
            data->modifyArrows.minValue = 0;
            data->modifyArrows.maxValue = 255;
            data->modifyArrows.maxDigits = 3;
            data->modifyArrows.modifiedValPtr = &gDisableStructs[data->battlerId].substituteHP;
            data->modifyArrows.typeOfVal = VAR_SUBSTITUTE;
            data->modifyArrows.currValue = gDisableStructs[data->battlerId].substituteHP;
        }
        else if (data->currentSecondaryListItemId == VARIOUS_IN_LOVE)
        {
            data->modifyArrows.minValue = 0;
            data->modifyArrows.maxValue = 1;
            data->modifyArrows.maxDigits = 1;
            data->modifyArrows.modifiedValPtr = NULL;
            data->modifyArrows.typeOfVal = VAR_IN_LOVE;
            data->modifyArrows.currValue = (gBattleMons[data->battlerId].status2 & STATUS2_INFATUATION) != 0;
        }
        break;
    case LIST_ITEM_STATUS1:
        data->modifyArrows.modifiedValPtr = &gBattleMons[data->battlerId].status1;
        data->modifyArrows.currValue = GetBitfieldValue(gBattleMons[data->battlerId].status1, data->bitfield[data->currentSecondaryListItemId].currBit, data->bitfield[data->currentSecondaryListItemId].bitsCount);
        data->modifyArrows.typeOfVal = VAL_BITFIELD_32;
        goto CASE_ITEM_STATUS;
    case LIST_ITEM_STATUS2:
        data->modifyArrows.modifiedValPtr = &gBattleMons[data->battlerId].status2;
        data->modifyArrows.currValue = GetBitfieldValue(gBattleMons[data->battlerId].status2, data->bitfield[data->currentSecondaryListItemId].currBit, data->bitfield[data->currentSecondaryListItemId].bitsCount);
        data->modifyArrows.typeOfVal = VAL_BITFIELD_32;
        goto CASE_ITEM_STATUS;
    case LIST_ITEM_STATUS3:
        data->modifyArrows.modifiedValPtr = &gStatuses3[data->battlerId];
        data->modifyArrows.currValue = GetBitfieldValue(gStatuses3[data->battlerId], data->bitfield[data->currentSecondaryListItemId].currBit, data->bitfield[data->currentSecondaryListItemId].bitsCount);
        data->modifyArrows.typeOfVal = VAL_BITFIELD_32;
        goto CASE_ITEM_STATUS;
    case LIST_ITEM_STATUS4:
        data->modifyArrows.modifiedValPtr = &gStatuses4[data->battlerId];
        data->modifyArrows.currValue = GetBitfieldValue(gStatuses4[data->battlerId], data->bitfield[data->currentSecondaryListItemId].currBit, data->bitfield[data->currentSecondaryListItemId].bitsCount);
        data->modifyArrows.typeOfVal = VAL_BITFIELD_32;
        goto CASE_ITEM_STATUS;
    case LIST_ITEM_AI:
        data->modifyArrows.modifiedValPtr = &gBattleResources->ai->aiFlags;
        data->modifyArrows.currValue = GetBitfieldValue(gBattleResources->ai->aiFlags, data->bitfield[data->currentSecondaryListItemId].currBit, data->bitfield[data->currentSecondaryListItemId].bitsCount);
        data->modifyArrows.typeOfVal = VAL_BITFIELD_32;
        goto CASE_ITEM_STATUS;
    CASE_ITEM_STATUS:
        data->modifyArrows.minValue = 0;
        data->modifyArrows.maxValue = (1 << data->bitfield[data->currentSecondaryListItemId].bitsCount) - 1;
        data->modifyArrows.maxDigits = data->modifyArrows.maxValue >= 10 ? 2 : 1;
        break;
    case LIST_ITEM_SIDE_STATUS:
        data->modifyArrows.minValue = 0;

        if (data->currentSecondaryListItemId == LIST_SIDE_SPIKES)
            data->modifyArrows.maxValue = 3;
        else if (data->currentSecondaryListItemId == LIST_SIDE_TOXIC_SPIKES)  /* BATTLE_INSPECTOR */
            data->modifyArrows.maxValue = 2;
        else if (data->currentSecondaryListItemId == LIST_SIDE_STEALTH_ROCK
                 || data->currentSecondaryListItemId == LIST_SIDE_STICKY_WEB  /* HAZARD_OWNERSHIP */
                 || data->currentSecondaryListItemId == LIST_SIDE_STEELSURGE)
            data->modifyArrows.maxValue = 1;
        else
            data->modifyArrows.maxValue = 9;

        data->modifyArrows.maxDigits = 1;
        data->modifyArrows.modifiedValPtr = &gSideStatuses[GetBattlerSide(data->battlerId)];
        data->modifyArrows.typeOfVal = VAR_SIDE_STATUS;
        data->modifyArrows.currValue = *GetSideStatusValue(data, FALSE, FALSE);
        break;
    }

    data->modifyArrows.currentDigit = 0;
    data->modifyArrows.originalValue = data->modifyArrows.currValue;
}

// Live battle data includes temporary moves, items and transformations.  [BATTLE_INSPECTOR]
// Only the field explicitly edited can reach the permanent party record.
// A copied move and its PP remain temporary even when explicitly edited.
static void SyncInspectorField(struct Pokemon *mon, u8 id, u8 field, u8 row)
{
    struct BattlePokemon *b = &gBattleMons[id];
    switch (field)
    {
    case LIST_ITEM_MOVES:
    case LIST_ITEM_PP:
        for (u8 i = 0; i < MAX_MON_MOVES; ++i)
        {
            if (i != row && !(field == LIST_ITEM_MOVES && row == MAX_MON_MOVES))  /* BATTLE_INSPECTOR */
                continue;
            bool8 permanent = MOVE_IS_PERMANENT(id, i);
            if (field == LIST_ITEM_MOVES)
            {
                // A new move gets its own PP, never the previous move's count.
                b->pp[i] = b->moves[i] ? CalculatePPWithBonus(b->moves[i], b->ppBonuses, i) : 0;
                if (permanent)
                    SetMonData(mon, MON_DATA_MOVE1 + i, &b->moves[i]);  /* MON_DATA_ACCESS */
            }
            if (permanent && GetMonData(mon, MON_DATA_MOVE1 + i, NULL) == b->moves[i])
                SetMonData(mon, MON_DATA_PP1 + i, &b->pp[i]);
        }
        break;
    case LIST_ITEM_HELD_ITEM:  /* BATTLE_INSPECTOR */
        SetMonData(mon, MON_DATA_HELD_ITEM, &b->item);
        break;
    case LIST_ITEM_STATUS1:
        SetMonData(mon, MON_DATA_STATUS, &b->status1);
        break;
    case LIST_ITEM_STATS:
        if (row == 0)
            SetMonData(mon, MON_DATA_HP, &b->hp);
        else if (row == 1)
            SetMonData(mon, MON_DATA_MAX_HP, &b->maxHP);
        break;
    default:
        // Types, abilities, stages, side effects and AI stay in battle.
        break;
    }
}

static void SyncInspectorEdit(struct BattleDebugMenu *data)  /* BATTLE_INSPECTOR */
{
    u8 id = data->battlerId;
    if (id >= gBattlersCount || (gAbsentBattlerFlags & gBitTable[id]) || gBattlerPartyIndexes[id] >= PARTY_SIZE)
        return;

    struct Pokemon *party = GetBattlerSide(id) == B_SIDE_PLAYER ? gPlayerParty : gEnemyParty;
    struct Pokemon *mon = &party[gBattlerPartyIndexes[id]];
    if (party == gPlayerParty && data->currentMainListItemId == LIST_ITEM_MOVES)
    {
        // SyncInspectorField filters Transform and Mimic first. Only a
        // permanent move edit may reach an imported partner's hub copy.
        struct Pokemon before = *mon;
        SyncInspectorField(mon, id, data->currentMainListItemId, data->currentSecondaryListItemId);
        if (memcmp(&before.box, &mon->box, sizeof(before.box)))
            SaveBlockRogue_RecordRunEdit(&before, mon);  /* PARTY_EDITING FOUR_SAVE_BLOCKS */
    }
    else
        SyncInspectorField(mon, id, data->currentMainListItemId, data->currentSecondaryListItemId);  /* BATTLE_INSPECTOR */
}

#if TESTING && DEBUG_BATTLE_MENU
void Debug_TestInspectorField(struct Pokemon *mon, u8 field, u8 row)
{
    const u8 fields[] = {LIST_ITEM_STAT_STAGES, LIST_ITEM_MOVES, LIST_ITEM_PP, LIST_ITEM_HELD_ITEM};
    SyncInspectorField(mon, 0, fields[field], row);
}

u32 Debug_TestStatusMask(bool8 third, u8 row)
{
    const struct BitfieldInfo *field = third ? &sStatus3Bitfield[row] : &sStatus2Bitfield[row];
    return GetBitfieldToAndValue(field->currBit, field->bitsCount);
}
#endif

// Kleen | Like Battle Overview, visit both allies first, then both foes.
// Battle positions need not be the same as battler IDs. Dead or empty
// slots must never be treated as editable party records.
static bool32 InspectorOrder(struct BattleDebugMenu *data, u8 current)
{
    static const u8 positions[] = {B_POSITION_PLAYER_LEFT, B_POSITION_PLAYER_RIGHT,
                                   B_POSITION_OPPONENT_LEFT, B_POSITION_OPPONENT_RIGHT};
    u32 i;
    data->count = 0;
    for (i = 0; i < ARRAY_COUNT(positions); ++i)
    {
        u32 b = GetBattlerAtPosition(positions[i]);
        if (!IsBattlerAlive(b) || gBattlerPartyIndexes[b] >= PARTY_SIZE)
            continue;
        if (!data->count || b == current)
            data->battlerId = b;
        data->order[data->count++] = b;
    }
    return data->count != 0;
}

static u8 Cycle(u8 index, bool32 forward, u8 limit)
{
    return (index + (forward ? 1 : limit - 1)) % limit;
}

static void ChangeBattler(struct BattleDebugMenu *data, bool32 forward)
{
    u32 i;
    for (i = 0; i < data->count; ++i)
        if (data->order[i] == data->battlerId)
            break;

    data->battlerId = data->order[Cycle(i, forward, data->count)];
    data->repeat = 0;
}

// A read-only move score page can still open on a player-controlled slot.
// The original unbounded AI lookup could loop forever with no AI present.
static u32 InspectorAI(const struct BattleDebugMenu *data)
{
    u32 i;
    if (BattlerHasAi(data->battlerId))
        return data->battlerId;
    for (i = 0; i < data->count; ++i)
        if (BattlerHasAi(data->order[i]))
            return data->order[i];
    return MAX_BATTLERS_COUNT;
}

static const struct ListMenuItem *const sInspectorLabels[] =
{
    [LIST_ITEM_STATS] = sStatsListItems,
    [LIST_ITEM_STATUS1] = sStatus1ListItems,
    [LIST_ITEM_STATUS2] = sStatus2ListItems,
    [LIST_ITEM_STATUS3] = sStatus3ListItems,
    [LIST_ITEM_STATUS4] = sStatus4ListItems,
    [LIST_ITEM_SIDE_STATUS] = sSideStatusListItems,
    [LIST_ITEM_AI] = sAIListItems,
    [LIST_ITEM_VARIOUS] = sVariousListItems,
};

static u32 RowCount(struct BattleDebugMenu *data)
{
    switch (data->currentMainListItemId)
    {
    case LIST_ITEM_MOVES: return MAX_MON_MOVES + 1;
    case LIST_ITEM_PP: return MAX_MON_MOVES;
    case LIST_ITEM_ABILITY: return 2;
    case LIST_ITEM_TYPES: return 3;
    case LIST_ITEM_STATS: return ARRAY_COUNT(sStatsListItems);
    case LIST_ITEM_STAT_STAGES: return NUM_BATTLE_STATS;
    case LIST_ITEM_STATUS1:
        data->bitfield = sStatus1Bitfield;
        return ARRAY_COUNT(sStatus1ListItems);
    case LIST_ITEM_STATUS2:
        data->bitfield = sStatus2Bitfield;
        return ARRAY_COUNT(sStatus2ListItems);
    case LIST_ITEM_STATUS3:
        data->bitfield = sStatus3Bitfield;
        return ARRAY_COUNT(sStatus3ListItems);
    case LIST_ITEM_STATUS4:
        data->bitfield = sStatus4Bitfield;
        return ARRAY_COUNT(sStatus4ListItems);
    case LIST_ITEM_AI:
        data->bitfield = sAIBitfield;
        return ARRAY_COUNT(sAIListItems);
    case LIST_ITEM_SIDE_STATUS: return ARRAY_COUNT(sSideStatusListItems);
    case LIST_ITEM_VARIOUS: return ARRAY_COUNT(sVariousListItems);
    case LIST_ITEM_AI_PARTY:
        return max(1, min(PARTY_SIZE, AI_PARTY->count[GetBattlerSide(data->battlerId)]));
    case LIST_ITEM_AI_MOVES_PTS: return max(1, data->count - 1);
    default: return 1;
    }
}

static bool32 IsReport(u32 group)
{
    return group == LIST_ITEM_AI_MOVES_PTS || group == LIST_ITEM_AI_INFO
        || group == LIST_ITEM_AI_PARTY || group == LIST_ITEM_GIMMICKS;
}

// Keep the selected decimal place when repeating. Only the draft changes.
// Holding Up must never write a chain of intermediate moves to a hub copy.
static bool32 StepDraft(struct BattleDebugMenu *data, u16 keys, u16 held, u16 repeated)
{
    static const u16 steps[] = {1, 10, 100, 1000};
    struct BattleDebugModifyArrows *edit = &data->modifyArrows;
    if (repeated & (DPAD_LEFT | DPAD_RIGHT))
    {
        u8 before = edit->currentDigit;
        edit->currentDigit = DebugMoveDigit(before, edit->maxDigits, held);
        data->repeat = 0;
        return before != edit->currentDigit;
    }
    u32 unit = steps[edit->currentDigit];
    s32 delta = DebugScrollStep(&data->repeat, keys, held, edit->maxValue - edit->minValue, unit);
    s32 next;
    if (!delta)
        return FALSE;
    next = edit->currValue + delta;
    if (next < edit->minValue || next > edit->maxValue)
    {
        // Keep smaller places intact at a boundary. Drop the accelerated
        // multiplier first, then stop if a single unit would still overflow.
        next = edit->currValue + (delta < 0 ? -(s32)unit : (s32)unit);
        if (next < edit->minValue || next > edit->maxValue)
            return FALSE;
    }
    edit->currValue = next;
    return TRUE;
}

// Every page uses the same fixed-size white layout. A lightweight text
// header avoids extra object tiles, picture decompression and AI icon tasks.
enum { WHITE = 1, INK, SOFT, BLUE, WASH, GREEN_INK, RED_INK, MUTED, LINE };
static const u16 sInspectorColors[] =
{
    RGB(31,31,31), RGB(31,31,31), RGB(4,6,9), RGB(28,29,30),
    RGB(3,10,22), RGB(24,28,31), RGB(2,14,9), RGB(23,5,7),
    RGB(12,14,17), RGB(20,23,26),
};

static void Label(u8 window, u32 x, u32 y, u8 ink, const u8 *text)
{
    const u8 colors[] = {TEXT_COLOR_TRANSPARENT, ink, TEXT_COLOR_TRANSPARENT};
    AddTextPrinterParameterized3(window, FONT_SMALL, x, y, colors, TEXT_SKIP_DRAW, text);
}

static u8 *Number(u8 *text, s32 value)
{
    u8 *start = text;
    if (value < 0)
    {
        *text++ = CHAR_HYPHEN;
        value = -max(-99999, value);
    }
    ConvertIntToDecimalStringN(text, min(value, 99999), STR_CONV_MODE_LEFT_ALIGN, 5);
    return start;
}

static void Pair(u8 window, u32 row, const u8 *key, const u8 *value, u8 ink)
{
    u32 width = GetStringWidth(FONT_SMALL, value, 0);
    Label(window, 86, row * 16 + 1, INK, key);
    Label(window, 236 - min(148, width), row * 16 + 1, ink, value);
}

static const u8 sNone[] = _("None");
static const u8 sYes[] = _("Yes");
static const u8 sNo[] = _("No");
static const u8 sInnate[] = _("Innate");
static const u8 sInspectorAll[] = _("All");
static const u8 sInspectorReplaceall[] = _("Replace all");
static const u8 sInspectorItem[] = _("Item");
static const u8 sInspectorUnavailable[] = _("Unavailable");
static const u8 sInspectorSetall[] = _("Set all");
static const u8 sInspectorDisabled[] = _("Disabled");
static const u8 sInspectorInactive[] = _("Inactive");
static const u8 sInspectorDuplicate[] = _("Duplicate");
static const u8 sInspectorActive[] = _("Active");
static const u8 sInspectorSuppressed[] = _("Suppressed");

static const u8 *AbilityLabel(u32 id)
{
    return id && id < ABILITIES_COUNT ? gAbilityNames[id] : sNone;
}

static const u8 *MoveLabel(u32 id)
{
    // The corresponding slots in gMoveNames are empty, including the
    // terminator. Predictions can contain these generated move IDs.
    if (id >= FIRST_Z_MOVE && id <= LAST_Z_MOVE)
        return GetZMoveName(id);
    if (id >= FIRST_MAX_MOVE && id <= LAST_MAX_MOVE)
        return GetMaxMoveName(id);
    return id && id < MOVES_COUNT ? gMoveNames[id] : sNone;
}

static const u8 *InspectorItemName(u16 id, u8 *buffer)
{
    // A reserved item record may have no EOS byte. Never pass it to the
    // width calculator or text renderer even for a transient preview.
    if (!DebugCanSelectItem(id))
        return sInspectorUnavailable;
    return id ? DebugItemLabel(id, buffer) : sNone;
}

static const u8 *TypeLabel(u32 id)
{
    return id < NUMBER_OF_MON_TYPES ? gTypeNames[id] : sNone;
}

// Distinguish the raw choices from what the battle engine actually
// resolves. A suppressed slot, duplicate or disabled innate is not active.
static void Traits(struct BattleDebugMenu *data)
{
    u32 b = data->battlerId, id = gBattleMons[b].innate;
    u32 live = GetBattlerInnate(b), ability = GetBattlerAbility(b);
    u8 win = data->body;
    const u8 *state;
    struct Pokemon *mon = &GetBattlerParty(b)[gBattlerPartyIndexes[b]];
    if (!InnatesEnabled())
        state = sInspectorDisabled;
    else if (!id)
        state = sInspectorInactive;
    else if (ResolveInnateId(id) == gBattleMons[b].ability)
        state = sInspectorDuplicate;
    else
        state = live ? sInspectorActive : sInspectorSuppressed;
    Pair(win, 3, COMPOUND_STRING("In effect"), AbilityLabel(ability), BLUE);
    Pair(win, 4, COMPOUND_STRING("Innate"), AbilityLabel(live), BLUE);
    Pair(win, 5, COMPOUND_STRING("State"), state, live ? GREEN_INK : MUTED);
    Pair(win, 6, COMPOUND_STRING("Party"), GetMonData(mon, MON_DATA_INNATE_ACTIVE, NULL)
         ? COMPOUND_STRING("Unlocked") : COMPOUND_STRING("Locked"), MUTED);
    Label(win, 86, 113, MUTED, COMPOUND_STRING("Edits last until switch-out"));
}

static void Report(struct BattleDebugMenu *data)
{
    u32 b = data->battlerId, row = data->currentSecondaryListItemId, i;
    u8 win = data->body;
    u8 text[48];
    switch (data->currentMainListItemId)
    {
    case LIST_ITEM_GIMMICKS:
        Pair(win, 0, COMPOUND_STRING("Mega"), IsBattlerMegaEvolved(b) ? sYes : sNo, BLUE);
        Pair(win, 1, COMPOUND_STRING("Ultra Burst"), IsBattlerUltraBursted(b) ? sYes : sNo, BLUE);
        Pair(win, 2, COMPOUND_STRING("Z used"), gBattleStruct->zmove.used[b] ? sYes : sNo, BLUE);
        Pair(win, 3, COMPOUND_STRING("Tera type"), TypeLabel(GetBattlerTeraType(b)), BLUE);
        Pair(win, 4, COMPOUND_STRING("Tera active"), IsTerastallized(b) ? sYes : sNo, BLUE);
        Pair(win, 5, COMPOUND_STRING("Max turns"), Number(text, gBattleStruct->dynamax.dynamaxTurns[b]), BLUE);
        Pair(win, 6, COMPOUND_STRING("Gigantamax"), IsGigantamaxed(b) ? sYes : sNo, BLUE);
        Pair(win, 7, COMPOUND_STRING("Commander"), IsCommanderActive(b) ? sYes : sNo, BLUE);
        break;
    case LIST_ITEM_AI_INFO:
        Pair(win, 0, sText_Ability, AbilityLabel(AI_DATA->abilities[b]), BLUE);
        Pair(win, 1, sText_HeldItem, InspectorItemName(AI_DATA->items[b], text), BLUE);
        Pair(win, 2, sText_HoldEffect, GetHoldEffectName(AI_DATA->holdEffects[b]), BLUE);
        Pair(win, 3, gText_Speed, Number(text, AI_DATA->speedStats[b]), BLUE);
        Pair(win, 4, COMPOUND_STRING("Prediction"), MoveLabel(AI_DATA->predictedMoves[b]), BLUE);
        Pair(win, 5, COMPOUND_STRING("Plan Tera"), AI_DATA->shouldTerastal[b] ? sYes : sNo, BLUE);
        Pair(win, 6, COMPOUND_STRING("Plan Max"), AI_DATA->shouldDynamax[b] ? sYes : sNo, BLUE);
        break;
    case LIST_ITEM_AI_MOVES_PTS:
    {
        u32 ai = InspectorAI(data), target = MAX_BATTLERS_COUNT;
        for (i = 0; i < data->count; ++i)
        {
            if (data->order[i] == ai)
                continue;
            if (!row)
            {
                target = data->order[i];
                break;
            }
            --row;
        }
        if (ai == MAX_BATTLERS_COUNT || target == MAX_BATTLERS_COUNT)
        {
            Label(win, 86, 1, MUTED, COMPOUND_STRING("No AI matchup"));
            break;
        }
        Pair(win, 0, COMPOUND_STRING("AI"), gBattleMons[ai].nickname, BLUE);
        Pair(win, 1, COMPOUND_STRING("Target"), gBattleMons[target].nickname, BLUE);
        Label(win, 86, 33, MUTED, COMPOUND_STRING("Move             Score    Dmg"));
        for (i = 0; i < MAX_MON_MOVES; ++i)
        {
            Label(win, 86, 49 + i * 16, INK, MoveLabel(gBattleMons[ai].moves[i]));
            Label(win, 171, 49 + i * 16, BLUE, Number(text, gBattleStruct->aiFinalScore[ai][target][i]));
            Label(win, 205, 49 + i * 16, GREEN_INK, Number(text, AI_DATA->simulatedDmg[ai][target][i]));
        }
        break;
    }
    case LIST_ITEM_AI_PARTY:
    {
        u32 side = GetBattlerSide(b);
        const struct AiPartyMon *mon = &AI_PARTY->mons[side][row];
        u8 *p = StringCopy(text, COMPOUND_STRING("Slot "));
        *p++ = CHAR_1 + row;
        *p = EOS;
        if (!mon->wasSentInBattle)
        {
            Pair(win, 0, text, sText_Unknown, MUTED);
            break;
        }
        Pair(win, 0, text, GetSpeciesName(mon->species), BLUE);
        p = StringCopy(text, COMPOUND_STRING("Lv "));
        p = ConvertIntToDecimalStringN(p, mon->level, STR_CONV_MODE_LEFT_ALIGN, 3);
        if (mon->gender == MON_MALE || mon->gender == MON_FEMALE)
            *p++ = mon->gender == MON_MALE ? CHAR_MALE : CHAR_FEMALE;
        *p = EOS;
        Pair(win, 1, text, AbilityLabel(mon->ability), BLUE);
        Pair(win, 2, sText_HoldEffect, GetHoldEffectName(mon->heldEffect), BLUE);
        for (i = 0; i < MAX_MON_MOVES; ++i)
            Pair(win, 3 + i, Number(text, i + 1), MoveLabel(mon->moves[i]), INK);
        Pair(win, 7, mon->isFainted ? COMPOUND_STRING("Fainted") :
             mon->status ? COMPOUND_STRING("Status") : COMPOUND_STRING("Switches"),
             Number(text, mon->switchInCount), MUTED);
        break;
    }
    }
}

static void DrawField(struct BattleDebugMenu *data, u32 row, u32 line, bool32 active)
{
    u32 group = data->currentMainListItemId;
    struct BattlePokemon *mon = &gBattleMons[data->battlerId];
    struct BattleDebugMenu preview;
    u8 text[ITEM_NAME_LENGTH + 8];
    u32 value;
    u8 ink = BLUE;
    const u8 *name, *label;
    if (active && data->activeWindow == ACTIVE_WIN_MODIFY)
        value = data->modifyArrows.currValue;
    else
    {
        preview = *data;
        preview.currentSecondaryListItemId = row;
        DescribeRow(&preview);
        value = preview.modifyArrows.currValue;
    }
    if (active)
    {
        FillWindowPixelRect(data->body, PIXEL_FILL(WASH), 79, line * 16, 161, 16);
        FillWindowPixelRect(data->body, PIXEL_FILL(BLUE), 79, line * 16 + 1, 3, 14);
    }
    switch (group)
    {
    case LIST_ITEM_MOVES:
        name = row == MAX_MON_MOVES ? sInspectorAll : Number(text, row + 1);
        label = row == MAX_MON_MOVES && !(active && data->activeWindow == ACTIVE_WIN_MODIFY)
            ? sInspectorReplaceall : MoveLabel(value);
        break;
    case LIST_ITEM_PP:
        name = MoveLabel(mon->moves[row]);
        label = Number(text, value);
        break;
    case LIST_ITEM_TYPES:
        name = Number(text, row + 1);
        label = TypeLabel(value);
        break;
    case LIST_ITEM_ABILITY:
        name = row ? sInnate : sText_Ability;
        label = AbilityLabel(row ? ResolveInnateId(value) : value);
        break;
    case LIST_ITEM_HELD_ITEM:
        name = sInspectorItem;
        label = InspectorItemName(value, text);
        if (label == sInspectorUnavailable)
            ink = RED_INK;
        break;
    case LIST_ITEM_STAT_STAGES:
        name = row == NUM_BATTLE_STATS - 1 ? sInspectorAll : gStatNamesTable[STAT_ATK + row];
        if (row == NUM_BATTLE_STATS - 1 && !(active && data->activeWindow == ACTIVE_WIN_MODIFY))
            label = sInspectorSetall;
        else
        {
            text[0] = value >= DEFAULT_STAT_STAGE ? CHAR_PLUS : CHAR_HYPHEN;
            text[1] = CHAR_0 + abs((s32)value - DEFAULT_STAT_STAGE);
            text[2] = EOS;
            label = text;
            ink = value == DEFAULT_STAT_STAGE ? MUTED : value > DEFAULT_STAT_STAGE ? GREEN_INK : RED_INK;
        }
        break;
    default:
        name = sInspectorLabels[group][row].name;
        label = Number(text, value);
        if (!value)
            ink = MUTED;
        break;
    }
    Pair(data->body, line, name, label, ink);
}

#define INSPECTOR_LINES 8
static u8 ScrollTop(u8 top, u8 cursor)
{
    if (cursor < top)
        return cursor;
    if (cursor >= top + INSPECTOR_LINES)
        return cursor + 1 - INSPECTOR_LINES;
    return top;
}

static void DrawFooter(struct BattleDebugMenu *data)
{
    u8 win = data->footer;
    FillWindowPixelBuffer(win, PIXEL_FILL(SOFT));
    if (data->activeWindow == ACTIVE_WIN_MODIFY)
    {
        const struct BattleDebugModifyArrows *edit = &data->modifyArrows;
        u8 digits[8];
        ConvertIntToDecimalStringN(digits, edit->currValue, STR_CONV_MODE_LEADING_ZEROS, edit->maxDigits);
        for (u32 i = 0; i < edit->maxDigits; ++i)
        {
            u8 digit[] = {digits[i], EOS};
            // Text is drawn from the left, while place values start on the right.
            bool32 selected = (edit->maxDigits - 1 - i) == edit->currentDigit;
            if (selected)
                FillWindowPixelRect(win, PIXEL_FILL(BLUE), 4 + i * 10, 0, 10, 16);
            Label(win, 6 + i * 10, 1, selected ? WHITE : INK, digit);
        }
        const u8 *issue = InspectorProblem(data);
        if (issue)
            Label(win, 54, 1, RED_INK, issue);
        else
            Label(win, 54, 1, INK, COMPOUND_STRING("Left/Right digit    A Apply    B Cancel"));
    }
    else if (data->activeWindow == ACTIVE_WIN_MAIN)
        Label(win, 5, 1, INK, COMPOUND_STRING("L/R Battler    A Open    Start Page    B Exit"));
    else if (IsReport(data->currentMainListItemId))
        Label(win, 5, 1, INK, COMPOUND_STRING("L/R Battler    Up/Down Browse    B Back"));
    else
        Label(win, 5, 1, INK, COMPOUND_STRING("L/R Battler    A Edit    Start Page    B Back"));
    CopyWindowToVram(win, COPYWIN_GFX);
}

static void DrawInspector(struct BattleDebugMenu *data)
{
    struct BattlePokemon *mon = &gBattleMons[data->battlerId];
    u8 text[36], *p;
    u32 i, total = RowCount(data);
    bool32 left = data->activeWindow == ACTIVE_WIN_MAIN;
    data->currentSecondaryListItemId = min(data->currentSecondaryListItemId, total - 1);
    data->groupTop = ScrollTop(data->groupTop, data->currentMainListItemId);
    data->rowTop = ScrollTop(data->rowTop, data->currentSecondaryListItemId);
    FillWindowPixelBuffer(data->header, PIXEL_FILL(BLUE));
    p = StringCopy(text, GetBattlerSide(data->battlerId) == B_SIDE_PLAYER
        ? COMPOUND_STRING("ALLY ") : COMPOUND_STRING("FOE "));
    *p++ = CHAR_1 + (GetBattlerPosition(data->battlerId) >> 1);
    *p = EOS;
    Label(data->header, 5, 1, WHITE, text);
    Label(data->header, 52, 1, WHITE, mon->nickname);
    p = StringCopy(text, COMPOUND_STRING("HP "));
    p = ConvertIntToDecimalStringN(p, mon->hp, STR_CONV_MODE_LEFT_ALIGN, 5);
    *p++ = CHAR_SLASH;
    ConvertIntToDecimalStringN(p, mon->maxHP, STR_CONV_MODE_LEFT_ALIGN, 5);
    Label(data->header, 145, 1, WHITE, text);

    FillWindowPixelBuffer(data->body, PIXEL_FILL(WHITE));
    FillWindowPixelRect(data->body, PIXEL_FILL(LINE), 77, 0, 1, 128);
    for (i = 0; i < INSPECTOR_LINES && i + data->groupTop < LIST_ITEM_COUNT; ++i)
    {
        u32 idx = i + data->groupTop;
        bool32 active = data->currentMainListItemId == idx;
        if (active)
        {
            FillWindowPixelRect(data->body, PIXEL_FILL(WASH), 0, i * 16, 77, 16);
            if (left)
                FillWindowPixelRect(data->body, PIXEL_FILL(BLUE), 0, i * 16 + 1, 3, 14);
        }
        Label(data->body, 6, i * 16 + 1, active ? BLUE : INK, sGroups[idx]);
    }
    FillWindowPixelRect(data->body, PIXEL_FILL(BLUE), 74,
                        111 * data->currentMainListItemId / (LIST_ITEM_COUNT - 1), 2, 16);
    if (IsReport(data->currentMainListItemId))
        Report(data);
    else
    {
        for (i = 0; i < INSPECTOR_LINES && i + data->rowTop < total; ++i)
            DrawField(data, i + data->rowTop, i, !left && i + data->rowTop == data->currentSecondaryListItemId);
        if (data->currentMainListItemId == LIST_ITEM_ABILITY)
            Traits(data);
        if (total > INSPECTOR_LINES)
            FillWindowPixelRect(data->body, PIXEL_FILL(BLUE), 238,
                                111 * data->currentSecondaryListItemId / (total - 1), 2, 16);
    }
    CopyWindowToVram(data->header, COPYWIN_GFX);
    CopyWindowToVram(data->body, COPYWIN_GFX);
    DrawFooter(data);
}

static struct BattleDebugMenu *InspectorData(u8 taskId)
{
    return (struct BattleDebugMenu *)T1_READ_PTR((u8 *)gTasks[taskId].data);
}

static void Task_InspectorClose(u8 taskId)
{
    struct BattleDebugMenu *data;
    if (gPaletteFade.active || IsDma3ManagerBusyWithBgCopy())
        return;
    data = InspectorData(taskId);
    SetVBlankCallback(NULL);
    SetHBlankCallback(NULL);
    gBattleStruct->debugBattler = data->battlerId;
    // The body borrows the decompression workspace, never free it.
    gWindows[data->body].tileData = NULL;
    FreeAllWindowBuffers();
    Free(data);
    DestroyTask(taskId);
    SetMainCallback2(ReshowBattleScreenAfterMenu);
}

static void FinishEdit(struct BattleDebugMenu *data, bool32 confirm)
{
    struct BattleDebugModifyArrows *edit = &data->modifyArrows;
    u32 group = data->currentMainListItemId;
    u32 row = data->currentSecondaryListItemId;
    if (confirm && InspectorProblem(data))
    {
        data->repeat = 0;
        return;
    }
    // Confirming an unchanged move must not refill its PP. An explicit
    // "All" action still applies the lead value to the other entries.
    if (confirm && (edit->currValue != edit->originalValue
        || edit->typeOfVal == VAR_U16_4_ENTRIES || edit->typeOfVal == VAL_ALL_STAT_STAGES))
    {
        if (group == LIST_ITEM_ABILITY && row == 1)
            edit->currValue = ResolveInnateId(edit->currValue);
        UpdateBattlerValue(data);
    }
    data->activeWindow = ACTIVE_WIN_SECONDARY;
    data->repeat = 0;
}

// Holding a digit direction when confirming must not start changing battlers
// on the next repeat. Allow other directions immediately, even before release.
static u16 InspectorDirections(struct BattleDebugMenu *data, u16 keys, u16 held, u16 repeated)
{
    data->blockedDirections &= held & ~keys;
    if (keys & (A_BUTTON | B_BUTTON))
        data->blockedDirections = held & (DPAD_ANY | L_BUTTON | R_BUTTON);
    return repeated & ~data->blockedDirections;
}

#if TESTING && DEBUG_BATTLE_MENU
u32 Debug_TestInspectorNext(u32 battler, bool32 forward)
{
    struct BattleDebugMenu data = {0};
    if (!InspectorOrder(&data, battler))
        return MAX_BATTLERS_COUNT;
    ChangeBattler(&data, forward);
    return data.battlerId;
}

u32 Debug_TestInspectorInnate(u32 place, u32 frames, bool32 confirm)
{
    struct BattleDebugMenu data = {.currentMainListItemId = LIST_ITEM_ABILITY, .currentSecondaryListItemId = 1};
    DescribeRow(&data);
    for (u32 i = 0; i < place; ++i)
        StepDraft(&data, DPAD_LEFT, DPAD_LEFT, DPAD_LEFT);
    for (u32 i = 0; i < frames; ++i)
        StepDraft(&data, i == 0 ? DPAD_UP : 0, DPAD_UP, 0);
    FinishEdit(&data, confirm);
    return data.modifyArrows.currValue;
}

u32 Debug_TestInspectorDigits(const u16 *buttons, u32 count)
{
    struct BattleDebugMenu data = {.modifyArrows = {.maxDigits = 4, .maxValue = 9999}};
    u16 previous = 0;
    for (u32 i = 0; i < count; ++i)
    {
        u16 held = buttons[i];
        u16 keys = held & ~previous;
        u16 repeated = InspectorDirections(&data, keys, held, held);
        StepDraft(&data, keys, held, repeated);
        previous = held;
    }
    return data.modifyArrows.currValue;
}

bool32 Debug_TestInspectorItem(u16 item)
{
    u8 text[ITEM_NAME_LENGTH + 8];
    struct BattleDebugMenu data = {.activeWindow = ACTIVE_WIN_MODIFY, .currentMainListItemId = LIST_ITEM_HELD_ITEM};
    DescribeRow(&data);
    data.modifyArrows.currValue = item;
    FinishEdit(&data, TRUE);
    const u8 *name = InspectorItemName(item, text);
    return data.activeWindow == ACTIVE_WIN_SECONDARY && name != sInspectorUnavailable;
}

// Use the real row tables, draft and A-button commit path. No graphics
// or controller input is required to exercise the editor in a ROM test.
bool32 Debug_TestInspectorApply(u32 id, u32 page, u32 row, u32 value)
{
    static const u8 pages[] = {
        [DEBUG_INSPECT_MOVES] = LIST_ITEM_MOVES,
        [DEBUG_INSPECT_STATUS2] = LIST_ITEM_STATUS2,
        [DEBUG_INSPECT_STATUS3] = LIST_ITEM_STATUS3,
        [DEBUG_INSPECT_TEAM] = LIST_ITEM_SIDE_STATUS,
    };
    if (page >= ARRAY_COUNT(pages) || id >= MAX_BATTLERS_COUNT)
        return FALSE;
    struct BattleDebugMenu data = {.activeWindow = ACTIVE_WIN_MODIFY, .currentMainListItemId = pages[page], .battlerId = id};
    if (row >= RowCount(&data))
        return FALSE;
    data.currentSecondaryListItemId = row;
    DescribeRow(&data);
    if (value > data.modifyArrows.maxValue)
        return FALSE;
    data.modifyArrows.currValue = value;
    FinishEdit(&data, TRUE);
    return data.activeWindow == ACTIVE_WIN_SECONDARY;
}
#endif

static void Task_InspectorInput(u8 taskId)
{
    struct BattleDebugMenu *data = InspectorData(taskId);
    // Both shoulders are navigation keys. A remapped L=A must never apply a draft.
    u16 keys = gMain.newKeysRaw;
    u16 held = gMain.heldKeysRaw;
    u16 directions = InspectorDirections(data, keys, held, gMain.newAndRepeatedKeys);
    u32 group = data->currentMainListItemId;
    if (gPaletteFade.active || IsDma3ManagerBusyWithBgCopy())
        return;
    if ((keys & SELECT_BUTTON) || ((keys & B_BUTTON) && data->activeWindow == ACTIVE_WIN_MAIN))
    {
        BeginNormalPaletteFade(-1, 0, 0, 0x10, 0);
        gTasks[taskId].func = Task_InspectorClose;
        return;
    }
    if (data->activeWindow == ACTIVE_WIN_MODIFY)
    {
        if (keys & (B_BUTTON | A_BUTTON))
        {
            FinishEdit(data, !(keys & B_BUTTON));
        }
        else
        {
            if (!StepDraft(data, keys, held, directions))
                return;
            // Keep the address of the edited row fixed until Apply or
            // Cancel. Neither shoulder can redirect an outstanding edit.
            u32 line = data->currentSecondaryListItemId - data->rowTop;
            DrawField(data, data->currentSecondaryListItemId, line, TRUE);
            CopyWindowRectToVram(data->body, COPYWIN_GFX, 0, 2 * line, 30, 2);
            DrawFooter(data);
            return;
        }
    }
    else if (keys & B_BUTTON)
        data->activeWindow = ACTIVE_WIN_MAIN;
    else if (keys & A_BUTTON)
    {
        if (data->activeWindow == ACTIVE_WIN_MAIN)
            data->activeWindow = ACTIVE_WIN_SECONDARY;
        else if (!IsReport(group))
        {
            DescribeRow(data);
            data->repeat = 0;
            data->activeWindow = ACTIVE_WIN_MODIFY;
        }
        else
            return;
    }
    else if (directions & (L_BUTTON | R_BUTTON | DPAD_LEFT | DPAD_RIGHT))
        ChangeBattler(data, directions & (R_BUTTON | DPAD_RIGHT));
    else if ((directions & (DPAD_UP | DPAD_DOWN)) || (keys & START_BUTTON))
    {
        bool32 left = data->activeWindow == ACTIVE_WIN_MAIN;
        u8 *cursor = left ? &data->currentMainListItemId : &data->currentSecondaryListItemId;
        u32 count = left ? LIST_ITEM_COUNT : RowCount(data);
        if (keys & START_BUTTON)
            *cursor = *cursor + INSPECTOR_LINES < count ? *cursor + INSPECTOR_LINES : 0;
        else
            *cursor = Cycle(*cursor, directions & DPAD_DOWN, count);
        if (left)
            data->currentSecondaryListItemId = data->rowTop = 0;
    }
    else
        return;
    DrawInspector(data);
}

static void MainCB2(void)
{
    RunTasks();
    UpdatePaletteFade();
}

static void VBlankCB(void)
{
    TransferPlttBuffer();
}

// The battle is paused during the inspector. Use its idle 16 KiB
// decompression area for the 15 KiB scrolling body. The two 16-pixel
// strips and map are the only graphics allocations on the battle heap.
#define INSPECTOR_BODY_TILES (30 * 16)
STATIC_ASSERT(INSPECTOR_BODY_TILES * TILE_SIZE_4BPP <= sizeof(gDecompressionBuffer), InspectorBodySize);
static const struct BgTemplate sInspectorBg[] = {{.bg = 0, .mapBaseIndex = 31}};
static const struct WindowTemplate sStrips[] =
{
    {0, 0, 0, 30, 2, 15, 1},
    {0, 0, 18, 30, 2, 15, 61},
    DUMMY_WIN_TEMPLATE
};
static const struct WindowTemplate sBody = {0, 0, 2, 30, 16, 15, 121};

void CB2_BattleDebugMenu(void)
{
    struct BattleDebugMenu *data;
    u8 taskId;
    if (!gMain.state)
    {
        SetVBlankCallback(NULL);
        SetHBlankCallback(NULL);
        ResetVramOamAndBgCntRegs();
        // ReshowBattleScreenAfterMenu restores BGs but retains the OBJ bits.
        // Keep 1D sprite mapping even on an early return to battle.
        SetGpuReg(REG_OFFSET_DISPCNT, DISPCNT_OBJ_ON | DISPCNT_OBJ_1D_MAP);
        ResetBgsAndClearDma3BusyFlags(0);
        InitBgsFromTemplates(0, sInspectorBg, ARRAY_COUNT(sInspectorBg));
        ResetAllBgsCoordinates();
        FreeAllWindowBuffers();
        DeactivateAllTextPrinters();
        ResetPaletteFade();
        ScanlineEffect_Stop();
        ResetTasks();
        ResetSpriteData();
        gMain.state++;
        return;
    }
    taskId = CreateTask(Task_InspectorInput, 0);
    data = AllocZeroed(sizeof(*data));
    if (taskId == TASK_NONE || !data || !InspectorOrder(data, gBattleStruct->debugBattler)
        || !InitWindows(sStrips) || (data->body = AddWindowWithoutTileMap(&sBody)) == WINDOW_NONE)
    {
        if (data)
            Free(data);
        if (taskId != TASK_NONE)
            DestroyTask(taskId);
        FreeAllWindowBuffers();
        SetMainCallback2(ReshowBattleScreenAfterMenu);
        return;
    }

    gTasks[taskId].data[0] = (u16)(uintptr_t)data;
    gTasks[taskId].data[1] = (u16)((uintptr_t)data >> 16);
    // R+Select opens this screen in L=A mode. Ignore the opening chord.
    data->blockedDirections = gMain.heldKeysRaw & (DPAD_ANY | L_BUTTON | R_BUTTON);
    data->header = 0;
    data->footer = 1;
    gWindows[data->body].tileData = gDecompressionBuffer;
    PutWindowTilemap(data->body);
    PutWindowTilemap(data->header);
    PutWindowTilemap(data->footer);
    LoadPalette(sInspectorColors, 0xF0, sizeof(sInspectorColors));
    DrawInspector(data);
    CopyWindowToVram(data->header, COPYWIN_MAP);
    ShowBg(0);
    BeginNormalPaletteFade(-1, 0, 0x10, 0, 0);
    SetVBlankCallback(VBlankCB);
    SetMainCallback2(MainCB2);
}

static const u8 sText_HoldEffectRestoreHp[] = _("Restore Hp");
static const u8 sText_HoldEffectCurePar[] = _("Cure Par");
static const u8 sText_HoldEffectCureSlp[] = _("Cure Slp");
static const u8 sText_HoldEffectCurePsn[] = _("Cure Psn");
static const u8 sText_HoldEffectCureBrn[] = _("Cure Brn");
static const u8 sText_HoldEffectCureFrz[] = _("Cure Frz");
static const u8 sText_HoldEffectRestorePp[] = _("Restore Pp");
static const u8 sText_HoldEffectCureConfusion[] = _("Cure Confusion");
static const u8 sText_HoldEffectCureStatus[] = _("Cure Status");
static const u8 sText_HoldEffectConfuseSpicy[] = _("Confuse Spicy");
static const u8 sText_HoldEffectConfuseDry[] = _("Confuse Dry");
static const u8 sText_HoldEffectConfuseSweet[] = _("Confuse Sweet");
static const u8 sText_HoldEffectConfuseBitter[] = _("Confuse Bitter");
static const u8 sText_HoldEffectConfuseSour[] = _("Confuse Sour");
static const u8 sText_HoldEffectAttackUp[] = _("Attack Up");
static const u8 sText_HoldEffectDefenseUp[] = _("Defense Up");
static const u8 sText_HoldEffectSpeedUp[] = _("Speed Up");
static const u8 sText_HoldEffectSpAttackUp[] = _("Sp Attack Up");
static const u8 sText_HoldEffectSpDefenseUp[] = _("Sp Defense Up");
static const u8 sText_HoldEffectCriticalUp[] = _("Critical Up");
static const u8 sText_HoldEffectRandomStatUp[] = _("Random Stat Up");
static const u8 sText_HoldEffectEvasionUp[] = _("Evasion Up");
static const u8 sText_HoldEffectRestoreStats[] = _("Restore Stats");
static const u8 sText_HoldEffectMachoBrace[] = _("Macho Brace");
static const u8 sText_HoldEffectExpShare[] = _("Exp Share");
static const u8 sText_HoldEffectQuickClaw[] = _("Quick Claw");
static const u8 sText_HoldEffectFriendshipUp[] = _("Friendship Up");
static const u8 sText_HoldEffectMentalHerb[] = _("Mental Herb");
static const u8 sText_HoldEffectChoiceBand[] = _("Choice Band");
static const u8 sText_HoldEffectFlinch[] = _("Flinch");
static const u8 sText_HoldEffectBugPower[] = _("Bug Power");
static const u8 sText_HoldEffectDoublePrize[] = _("Double Prize");
static const u8 sText_HoldEffectRepel[] = _("Repel");
static const u8 sText_HoldEffectSoulDew[] = _("Soul Dew");
static const u8 sText_HoldEffectDeepSeaTooth[] = _("Deep Sea Tooth");
static const u8 sText_HoldEffectDeepSeaScale[] = _("Deep Sea Scale");
static const u8 sText_HoldEffectCanAlwaysRun[] = _("Can Always Run");
static const u8 sText_HoldEffectPreventEvolve[] = _("Prevent Evolve");
static const u8 sText_HoldEffectFocusBand[] = _("Focus Band");
static const u8 sText_HoldEffectLuckyEgg[] = _("Lucky Egg");
static const u8 sText_HoldEffectScopeLens[] = _("Scope Lens");
static const u8 sText_HoldEffectSteelPower[] = _("Steel Power");
static const u8 sText_HoldEffectLeftovers[] = _("Leftovers");
static const u8 sText_HoldEffectDragonScale[] = _("Dragon Scale");
static const u8 sText_HoldEffectLightBall[] = _("Light Ball");
static const u8 sText_HoldEffectGroundPower[] = _("Ground Power");
static const u8 sText_HoldEffectRockPower[] = _("Rock Power");
static const u8 sText_HoldEffectGrassPower[] = _("Grass Power");
static const u8 sText_HoldEffectDarkPower[] = _("Dark Power");
static const u8 sText_HoldEffectFightingPower[] = _("Fighting Power");
static const u8 sText_HoldEffectElectricPower[] = _("Electric Power");
static const u8 sText_HoldEffectWaterPower[] = _("Water Power");
static const u8 sText_HoldEffectFlyingPower[] = _("Flying Power");
static const u8 sText_HoldEffectPoisonPower[] = _("Poison Power");
static const u8 sText_HoldEffectIcePower[] = _("Ice Power");
static const u8 sText_HoldEffectGhostPower[] = _("Ghost Power");
static const u8 sText_HoldEffectPsychicPower[] = _("Psychic Power");
static const u8 sText_HoldEffectFirePower[] = _("Fire Power");
static const u8 sText_HoldEffectDragonPower[] = _("Dragon Power");
static const u8 sText_HoldEffectNormalPower[] = _("Normal Power");
static const u8 sText_HoldEffectUpgrade[] = _("Upgrade");
static const u8 sText_HoldEffectShellBell[] = _("Shell Bell");
static const u8 sText_HoldEffectLuckyPunch[] = _("Lucky Punch");
static const u8 sText_HoldEffectMetalPowder[] = _("Metal Powder");
static const u8 sText_HoldEffectThickClub[] = _("Thick Club");
static const u8 sText_HoldEffectLeek[] = _("Leek");
static const u8 sText_HoldEffectChoiceScarf[] = _("Choice Scarf");
static const u8 sText_HoldEffectChoiceSpecs[] = _("Choice Specs");
static const u8 sText_HoldEffectDampRock[] = _("Damp Rock");
static const u8 sText_HoldEffectGripClaw[] = _("Grip Claw");
static const u8 sText_HoldEffectHeatRock[] = _("Heat Rock");
static const u8 sText_HoldEffectIcyRock[] = _("Icy Rock");
static const u8 sText_HoldEffectLightClay[] = _("Light Clay");
static const u8 sText_HoldEffectSmoothRock[] = _("Smooth Rock");
static const u8 sText_HoldEffectPowerHerb[] = _("Power Herb");
static const u8 sText_HoldEffectBigRoot[] = _("Big Root");
static const u8 sText_HoldEffectExpertBelt[] = _("Expert Belt");
static const u8 sText_HoldEffectLifeOrb[] = _("Life Orb");
static const u8 sText_HoldEffectMetronome[] = _("Metronome");
static const u8 sText_HoldEffectMuscleBand[] = _("Muscle Band");
static const u8 sText_HoldEffectWideLens[] = _("Wide Lens");
static const u8 sText_HoldEffectWiseGlasses[] = _("Wise Glasses");
static const u8 sText_HoldEffectZoomLens[] = _("Zoom Lens");
static const u8 sText_HoldEffectLaggingTail[] = _("Lagging Tail");
static const u8 sText_HoldEffectFocusSash[] = _("Focus Sash");
static const u8 sText_HoldEffectFlameOrb[] = _("Flame Orb");
static const u8 sText_HoldEffectToxicOrb[] = _("Toxic Orb");
static const u8 sText_HoldEffectStickyBarb[] = _("Sticky Barb");
static const u8 sText_HoldEffectIronBall[] = _("Iron Ball");
static const u8 sText_HoldEffectBlackSludge[] = _("Black Sludge");
static const u8 sText_HoldEffectDestinyKnot[] = _("Destiny Knot");
static const u8 sText_HoldEffectShedShell[] = _("Shed Shell");
static const u8 sText_HoldEffectQuickPowder[] = _("Quick Powder");
static const u8 sText_HoldEffectAdamantOrb[] = _("Adamant Orb");
static const u8 sText_HoldEffectLustrousOrb[] = _("Lustrous Orb");
static const u8 sText_HoldEffectGriseousOrb[] = _("Griseous Orb");
static const u8 sText_HoldEffectEnigmaBerry[] = _("Enigma Berry");
static const u8 sText_HoldEffectResistBerry[] = _("Resist Berry");
static const u8 sText_HoldEffectPowerItem[] = _("Power Item");
static const u8 sText_HoldEffectRestorePctHp[] = _("Restore Pct Hp");
static const u8 sText_HoldEffectMicleBerry[] = _("Micle Berry");
static const u8 sText_HoldEffectCustapBerry[] = _("Custap Berry");
static const u8 sText_HoldEffectJabocaBerry[] = _("Jaboca Berry");
static const u8 sText_HoldEffectRowapBerry[] = _("Rowap Berry");
static const u8 sText_HoldEffectKeeBerry[] = _("Kee Berry");
static const u8 sText_HoldEffectMarangaBerry[] = _("Maranga Berry");
static const u8 sText_HoldEffectFloatStone[] = _("Float Stone");
static const u8 sText_HoldEffectEviolite[] = _("Eviolite");
static const u8 sText_HoldEffectAssaultVest[] = _("Assault Vest");
static const u8 sText_HoldEffectDrive[] = _("Drive");
static const u8 sText_HoldEffectGems[] = _("Gems");
static const u8 sText_HoldEffectRockyHelmet[] = _("Rocky Helmet");
static const u8 sText_HoldEffectAirBalloon[] = _("Air Balloon");
static const u8 sText_HoldEffectRedCard[] = _("Red Card");
static const u8 sText_HoldEffectRingTarget[] = _("Ring Target");
static const u8 sText_HoldEffectBindingBand[] = _("Binding Band");
static const u8 sText_HoldEffectEjectButton[] = _("Eject Button");
static const u8 sText_HoldEffectAbsorbBulb[] = _("Absorb Bulb");
static const u8 sText_HoldEffectCellBattery[] = _("Cell Battery");
static const u8 sText_HoldEffectFairyPower[] = _("Fairy Power");
static const u8 sText_HoldEffectMegaStone[] = _("Mega Stone");
static const u8 sText_HoldEffectSafetyGoggles[] = _("Safety Goggles");
static const u8 sText_HoldEffectLuminousMoss[] = _("Luminous Moss");
static const u8 sText_HoldEffectSnowball[] = _("Snowball");
static const u8 sText_HoldEffectWeaknessPolicy[] = _("Weakness Policy");
static const u8 sText_HoldEffectPrimalOrb[] = _("Primal Orb");
static const u8 sText_HoldEffectProtectivePads[] = _("Protective Pads");
static const u8 sText_HoldEffectTerrainExtender[] = _("Terrain Extender");
static const u8 sText_HoldEffectSeeds[] = _("Seeds");
static const u8 sText_HoldEffectAdrenalineOrb[] = _("Adrenaline Orb");
static const u8 sText_HoldEffectMemory[] = _("Memory");
static const u8 sText_HoldEffectZCrystal[] = _("Z-Crystal");
static const u8 sText_HoldEffectPlate[] = _("Plate");
static const u8 sText_HoldEffectUtilityUmbrella[] = _("Utility Umbrella");
static const u8 sText_HoldEffectEjectPack[] = _("Eject Pack");
static const u8 sText_HoldEffectRoomService[] = _("Room Service");
static const u8 sText_HoldEffectBlunderPolicy[] = _("Blunder Policy");
static const u8 sText_HoldEffectHeavyDutyBoots[] = _("Heavy Duty Boots");
static const u8 sText_HoldEffectThroatSpray[] = _("Throat Spray");
static const u8 *const sHoldEffectNames[] =
{
    [HOLD_EFFECT_NONE] = sNone,
    [HOLD_EFFECT_RESTORE_HP] = sText_HoldEffectRestoreHp,
    [HOLD_EFFECT_CURE_PAR] = sText_HoldEffectCurePar,
    [HOLD_EFFECT_CURE_SLP] = sText_HoldEffectCureSlp,
    [HOLD_EFFECT_CURE_PSN] = sText_HoldEffectCurePsn,
    [HOLD_EFFECT_CURE_BRN] = sText_HoldEffectCureBrn,
    [HOLD_EFFECT_CURE_FRZ] = sText_HoldEffectCureFrz,
    [HOLD_EFFECT_RESTORE_PP] = sText_HoldEffectRestorePp,
    [HOLD_EFFECT_CURE_CONFUSION] = sText_HoldEffectCureConfusion,
    [HOLD_EFFECT_CURE_STATUS] = sText_HoldEffectCureStatus,
    [HOLD_EFFECT_CONFUSE_SPICY] = sText_HoldEffectConfuseSpicy,
    [HOLD_EFFECT_CONFUSE_DRY] = sText_HoldEffectConfuseDry,
    [HOLD_EFFECT_CONFUSE_SWEET] = sText_HoldEffectConfuseSweet,
    [HOLD_EFFECT_CONFUSE_BITTER] = sText_HoldEffectConfuseBitter,
    [HOLD_EFFECT_CONFUSE_SOUR] = sText_HoldEffectConfuseSour,
    [HOLD_EFFECT_ATTACK_UP] = sText_HoldEffectAttackUp,
    [HOLD_EFFECT_DEFENSE_UP] = sText_HoldEffectDefenseUp,
    [HOLD_EFFECT_SPEED_UP] = sText_HoldEffectSpeedUp,
    [HOLD_EFFECT_SP_ATTACK_UP] = sText_HoldEffectSpAttackUp,
    [HOLD_EFFECT_SP_DEFENSE_UP] = sText_HoldEffectSpDefenseUp,
    [HOLD_EFFECT_CRITICAL_UP] = sText_HoldEffectCriticalUp,
    [HOLD_EFFECT_RANDOM_STAT_UP] = sText_HoldEffectRandomStatUp,
    [HOLD_EFFECT_EVASION_UP] = sText_HoldEffectEvasionUp,
    [HOLD_EFFECT_RESTORE_STATS] = sText_HoldEffectRestoreStats,
    [HOLD_EFFECT_MACHO_BRACE] = sText_HoldEffectMachoBrace,
    [HOLD_EFFECT_EXP_SHARE] = sText_HoldEffectExpShare,
    [HOLD_EFFECT_QUICK_CLAW] = sText_HoldEffectQuickClaw,
    [HOLD_EFFECT_FRIENDSHIP_UP] = sText_HoldEffectFriendshipUp,
    [HOLD_EFFECT_MENTAL_HERB] = sText_HoldEffectMentalHerb,
    [HOLD_EFFECT_CHOICE_BAND] = sText_HoldEffectChoiceBand,
    [HOLD_EFFECT_FLINCH] = sText_HoldEffectFlinch,
    [HOLD_EFFECT_BUG_POWER] = sText_HoldEffectBugPower,
    [HOLD_EFFECT_DOUBLE_PRIZE] = sText_HoldEffectDoublePrize,
    [HOLD_EFFECT_REPEL] = sText_HoldEffectRepel,
    [HOLD_EFFECT_SOUL_DEW] = sText_HoldEffectSoulDew,
    [HOLD_EFFECT_DEEP_SEA_TOOTH] = sText_HoldEffectDeepSeaTooth,
    [HOLD_EFFECT_DEEP_SEA_SCALE] = sText_HoldEffectDeepSeaScale,
    [HOLD_EFFECT_CAN_ALWAYS_RUN] = sText_HoldEffectCanAlwaysRun,
    [HOLD_EFFECT_PREVENT_EVOLVE] = sText_HoldEffectPreventEvolve,
    [HOLD_EFFECT_FOCUS_BAND] = sText_HoldEffectFocusBand,
    [HOLD_EFFECT_LUCKY_EGG] = sText_HoldEffectLuckyEgg,
    [HOLD_EFFECT_SCOPE_LENS] = sText_HoldEffectScopeLens,
    [HOLD_EFFECT_STEEL_POWER] = sText_HoldEffectSteelPower,
    [HOLD_EFFECT_LEFTOVERS] = sText_HoldEffectLeftovers,
    [HOLD_EFFECT_DRAGON_SCALE] = sText_HoldEffectDragonScale,
    [HOLD_EFFECT_LIGHT_BALL] = sText_HoldEffectLightBall,
    [HOLD_EFFECT_GROUND_POWER] = sText_HoldEffectGroundPower,
    [HOLD_EFFECT_ROCK_POWER] = sText_HoldEffectRockPower,
    [HOLD_EFFECT_GRASS_POWER] = sText_HoldEffectGrassPower,
    [HOLD_EFFECT_DARK_POWER] = sText_HoldEffectDarkPower,
    [HOLD_EFFECT_FIGHTING_POWER] = sText_HoldEffectFightingPower,
    [HOLD_EFFECT_ELECTRIC_POWER] = sText_HoldEffectElectricPower,
    [HOLD_EFFECT_WATER_POWER] = sText_HoldEffectWaterPower,
    [HOLD_EFFECT_FLYING_POWER] = sText_HoldEffectFlyingPower,
    [HOLD_EFFECT_POISON_POWER] = sText_HoldEffectPoisonPower,
    [HOLD_EFFECT_ICE_POWER] = sText_HoldEffectIcePower,
    [HOLD_EFFECT_GHOST_POWER] = sText_HoldEffectGhostPower,
    [HOLD_EFFECT_PSYCHIC_POWER] = sText_HoldEffectPsychicPower,
    [HOLD_EFFECT_FIRE_POWER] = sText_HoldEffectFirePower,
    [HOLD_EFFECT_DRAGON_POWER] = sText_HoldEffectDragonPower,
    [HOLD_EFFECT_NORMAL_POWER] = sText_HoldEffectNormalPower,
    [HOLD_EFFECT_UPGRADE] = sText_HoldEffectUpgrade,
    [HOLD_EFFECT_SHELL_BELL] = sText_HoldEffectShellBell,
    [HOLD_EFFECT_LUCKY_PUNCH] = sText_HoldEffectLuckyPunch,
    [HOLD_EFFECT_METAL_POWDER] = sText_HoldEffectMetalPowder,
    [HOLD_EFFECT_THICK_CLUB] = sText_HoldEffectThickClub,
    [HOLD_EFFECT_LEEK] = sText_HoldEffectLeek,
    [HOLD_EFFECT_CHOICE_SCARF] = sText_HoldEffectChoiceScarf,
    [HOLD_EFFECT_CHOICE_SPECS] = sText_HoldEffectChoiceSpecs,
    [HOLD_EFFECT_DAMP_ROCK] = sText_HoldEffectDampRock,
    [HOLD_EFFECT_GRIP_CLAW] = sText_HoldEffectGripClaw,
    [HOLD_EFFECT_HEAT_ROCK] = sText_HoldEffectHeatRock,
    [HOLD_EFFECT_ICY_ROCK] = sText_HoldEffectIcyRock,
    [HOLD_EFFECT_LIGHT_CLAY] = sText_HoldEffectLightClay,
    [HOLD_EFFECT_SMOOTH_ROCK] = sText_HoldEffectSmoothRock,
    [HOLD_EFFECT_POWER_HERB] = sText_HoldEffectPowerHerb,
    [HOLD_EFFECT_BIG_ROOT] = sText_HoldEffectBigRoot,
    [HOLD_EFFECT_EXPERT_BELT] = sText_HoldEffectExpertBelt,
    [HOLD_EFFECT_LIFE_ORB] = sText_HoldEffectLifeOrb,
    [HOLD_EFFECT_METRONOME] = sText_HoldEffectMetronome,
    [HOLD_EFFECT_MUSCLE_BAND] = sText_HoldEffectMuscleBand,
    [HOLD_EFFECT_WIDE_LENS] = sText_HoldEffectWideLens,
    [HOLD_EFFECT_WISE_GLASSES] = sText_HoldEffectWiseGlasses,
    [HOLD_EFFECT_ZOOM_LENS] = sText_HoldEffectZoomLens,
    [HOLD_EFFECT_LAGGING_TAIL] = sText_HoldEffectLaggingTail,
    [HOLD_EFFECT_FOCUS_SASH] = sText_HoldEffectFocusSash,
    [HOLD_EFFECT_FLAME_ORB] = sText_HoldEffectFlameOrb,
    [HOLD_EFFECT_TOXIC_ORB] = sText_HoldEffectToxicOrb,
    [HOLD_EFFECT_STICKY_BARB] = sText_HoldEffectStickyBarb,
    [HOLD_EFFECT_IRON_BALL] = sText_HoldEffectIronBall,
    [HOLD_EFFECT_BLACK_SLUDGE] = sText_HoldEffectBlackSludge,
    [HOLD_EFFECT_DESTINY_KNOT] = sText_HoldEffectDestinyKnot,
    [HOLD_EFFECT_SHED_SHELL] = sText_HoldEffectShedShell,
    [HOLD_EFFECT_QUICK_POWDER] = sText_HoldEffectQuickPowder,
    [HOLD_EFFECT_ADAMANT_ORB] = sText_HoldEffectAdamantOrb,
    [HOLD_EFFECT_LUSTROUS_ORB] = sText_HoldEffectLustrousOrb,
    [HOLD_EFFECT_GRISEOUS_ORB] = sText_HoldEffectGriseousOrb,
    [HOLD_EFFECT_ENIGMA_BERRY] = sText_HoldEffectEnigmaBerry,
    [HOLD_EFFECT_RESIST_BERRY] = sText_HoldEffectResistBerry,
    [HOLD_EFFECT_POWER_ITEM] = sText_HoldEffectPowerItem,
    [HOLD_EFFECT_RESTORE_PCT_HP] = sText_HoldEffectRestorePctHp,
    [HOLD_EFFECT_MICLE_BERRY] = sText_HoldEffectMicleBerry,
    [HOLD_EFFECT_CUSTAP_BERRY] = sText_HoldEffectCustapBerry,
    [HOLD_EFFECT_JABOCA_BERRY] = sText_HoldEffectJabocaBerry,
    [HOLD_EFFECT_ROWAP_BERRY] = sText_HoldEffectRowapBerry,
    [HOLD_EFFECT_KEE_BERRY] = sText_HoldEffectKeeBerry,
    [HOLD_EFFECT_MARANGA_BERRY] = sText_HoldEffectMarangaBerry,
    [HOLD_EFFECT_PLATE] = sText_HoldEffectPlate,
    [HOLD_EFFECT_FLOAT_STONE] = sText_HoldEffectFloatStone,
    [HOLD_EFFECT_EVIOLITE] = sText_HoldEffectEviolite,
    [HOLD_EFFECT_ASSAULT_VEST] = sText_HoldEffectAssaultVest,
    [HOLD_EFFECT_DRIVE] = sText_HoldEffectDrive,
    [HOLD_EFFECT_GEMS] = sText_HoldEffectGems,
    [HOLD_EFFECT_ROCKY_HELMET] = sText_HoldEffectRockyHelmet,
    [HOLD_EFFECT_AIR_BALLOON] = sText_HoldEffectAirBalloon,
    [HOLD_EFFECT_RED_CARD] = sText_HoldEffectRedCard,
    [HOLD_EFFECT_RING_TARGET] = sText_HoldEffectRingTarget,
    [HOLD_EFFECT_BINDING_BAND] = sText_HoldEffectBindingBand,
    [HOLD_EFFECT_EJECT_BUTTON] = sText_HoldEffectEjectButton,
    [HOLD_EFFECT_ABSORB_BULB] = sText_HoldEffectAbsorbBulb,
    [HOLD_EFFECT_CELL_BATTERY] = sText_HoldEffectCellBattery,
    [HOLD_EFFECT_FAIRY_POWER] = sText_HoldEffectFairyPower,
    [HOLD_EFFECT_MEGA_STONE] = sText_HoldEffectMegaStone,
    [HOLD_EFFECT_SAFETY_GOGGLES] = sText_HoldEffectSafetyGoggles,
    [HOLD_EFFECT_LUMINOUS_MOSS] = sText_HoldEffectLuminousMoss,
    [HOLD_EFFECT_SNOWBALL] = sText_HoldEffectSnowball,
    [HOLD_EFFECT_WEAKNESS_POLICY] = sText_HoldEffectWeaknessPolicy,
    [HOLD_EFFECT_PRIMAL_ORB] = sText_HoldEffectPrimalOrb,
    [HOLD_EFFECT_PROTECTIVE_PADS] = sText_HoldEffectProtectivePads,
    [HOLD_EFFECT_TERRAIN_EXTENDER] = sText_HoldEffectTerrainExtender,
    [HOLD_EFFECT_SEEDS] = sText_HoldEffectSeeds,
    [HOLD_EFFECT_ADRENALINE_ORB] = sText_HoldEffectAdrenalineOrb,
    [HOLD_EFFECT_MEMORY] = sText_HoldEffectMemory,
    [HOLD_EFFECT_Z_CRYSTAL] = sText_HoldEffectZCrystal,
    [HOLD_EFFECT_UTILITY_UMBRELLA] = sText_HoldEffectUtilityUmbrella,
    [HOLD_EFFECT_EJECT_PACK] = sText_HoldEffectEjectPack,
    [HOLD_EFFECT_ROOM_SERVICE] = sText_HoldEffectRoomService,
    [HOLD_EFFECT_BLUNDER_POLICY] = sText_HoldEffectBlunderPolicy,
    [HOLD_EFFECT_HEAVY_DUTY_BOOTS] = sText_HoldEffectHeavyDutyBoots,
    [HOLD_EFFECT_THROAT_SPRAY] = sText_HoldEffectThroatSpray,
};
static const u8 *GetHoldEffectName(u16 holdEffect)
{
    if (holdEffect >= ARRAY_COUNT(sHoldEffectNames) || !sHoldEffectNames[holdEffect])
        return sText_Unknown;
    return sHoldEffectNames[holdEffect];
}
