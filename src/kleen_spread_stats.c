#include "global.h"
#include "battle.h"
#include "battle_anim.h"
#include "battle_controllers.h"
#include "battle_scripts.h"
#include "constants/abilities.h"
#include "constants/battle_string_ids.h"
#include "constants/hold_effects.h"
#include "innate.h"
#include "kleen_spread.h"
#include "kleen_battlers.h"
#include "kleen_spread_stats.h"
#include "util.h"

extern const u8 BattleScript_KleenSpreadStats[];
extern const u8 BattleScript_KleenSpreadWait[];
extern const u8 BattleScript_TryAdrenalineOrb[];

#define sDrops (gBattleResources->drops)

void KleenResetSpreadStats(void)
{
    sDrops = (struct SpreadStats){0};
}

bool32 KleenCanGroupMoveDrop(void)
{
    u32 targetType, i;

    if (!IsDoubleBattle())
        return FALSE;

    targetType = GetBattlerMoveTargetType(gBattlerAttacker, gCurrentMove);
    if (targetType != MOVE_TARGET_BOTH && targetType != MOVE_TARGET_FOES_AND_ALLY)
        return FALSE;

    // An original target cannot share a drop with the reflected pass.
    // Once reflected it cannot bounce again, so group that side normally.
    if (IS_MOVE_STATUS(gCurrentMove) && !gProtectStructs[gBattlerAttacker].usesBouncedMove)
    {
        for (i = 0; i < gBattlersCount; i++)
        {
            if (GetBattlerSide(i) != GetBattlerSide(gBattlerAttacker)
                && IsBattlerAlive(i) && (gProtectStructs[i].bounceMove || BattlerHasTrait(i, ABILITY_MAGIC_BOUNCE)))
                return FALSE;
        }
    }
    return TRUE;
}

bool32 KleenQueueSpreadDrop(u32 stat, u32 stages, u32 spreadFlags)
{
    struct DropRow *row;
    u32 i;

    if (!IsDoubleBattle() || !IsBattlerAlive(gBattlerTarget)
        || gBattleResources->battleScriptsStack->size + 4 > ARRAY_COUNT(gBattleResources->battleScriptsStack->ptr))
        return FALSE;

    if (spreadFlags & (STAT_CHANGE_SPREAD_ENTRY | STAT_CHANGE_SPREAD_SIDE))
    {
        row = &sDrops.side;
        sDrops.entry = (spreadFlags & STAT_CHANGE_SPREAD_ENTRY) != 0;
    }
    else
    {
        if (!KleenCanGroupMoveDrop())
            return FALSE;
        for (i = 0; i < ARRAY_COUNT(sDrops.move); i++)
        {
            if (sDrops.move[i].stat == stat || !sDrops.move[i].stat)
                break;
        }
        if (i == ARRAY_COUNT(sDrops.move))
            return FALSE;
        row = &sDrops.move[i];
    }
    row->stat = stat;
    row->stages[gBattlerTarget] = stages;
    return TRUE;
}

static u32 FirstRecipient(u32 mask)
{
    u32 i;
    for (i = 0; i < gBattlersCount; i++)
        if (mask & gBitTable[i])
            return i;
    return MAX_BATTLERS_COUNT;
}

static struct DropRow *NextRow(bool32 side)
{
    u32 i;
    if (side)
        return sDrops.side.stat ? &sDrops.side : NULL;
    for (i = 0; i < ARRAY_COUNT(sDrops.move); i++)
        if (sDrops.move[i].stat)
            return &sDrops.move[i];
    return NULL;
}

static bool32 StartDrop(bool32 side)
{
    struct DropRow *row = NextRow(side);
    u32 i, first, mask = 0, largest = 0;

    if (!row)
        return FALSE;
    if (gBattleControllerExecFlags)
        return TRUE;

    // Commit the entire row together, before any target can react.
    for (i = 0; i < gBattlersCount; i++)
    {
        if (!row->stages[i] || !IsBattlerAlive(i))
            continue;
        row->stages[i] = min(row->stages[i], gBattleMons[i].statStages[row->stat] - MIN_STAT_STAGE);
        if (!row->stages[i])
            continue;
        gBattleMons[i].statStages[row->stat] -= row->stages[i];
        gProtectStructs[i].statFell = TRUE;
        gSpecialStatuses[i].changedStatsBattlerId = gBattlerAttacker;
        mask |= gBitTable[i];
        largest = max(largest, row->stages[i]);
    }
    if (!mask)
    {
        *row = (struct DropRow){0};
        return TRUE;
    }

    // Defiant, Competitive and an Orb can all borrow the script battler
    // before we return to the Intimidate or move that started the row.
    KleenSaveBattlers();
    sDrops.savedStat = gBattleScripting.statChanger;
    sDrops.savedChooser = gBattleCommunication[MULTISTRING_CHOOSER];
    sDrops.sideActive = side;
    sDrops.messages = sDrops.reactions = mask;
    sDrops.checkOrb = FALSE;

    // One controller owns the scrolling layer for all successful recipients.
    first = FirstRecipient(mask);
    BtlController_EmitBattleAnimation(first, BUFFER_A, B_ANIM_STATS_CHANGE, &gDisableStructs[first],
        ((largest > 1 ? STAT_ANIM_MINUS2 : STAT_ANIM_MINUS1) + row->stat) | (mask << KLEEN_STAT_ANIM_MASK_SHIFT) | KLEEN_STAT_ANIM_TAG);
    MarkBattlerForControllerExec(first);
    BattleScriptPushCursor();
    gBattlescriptCurrInstr = BattleScript_KleenSpreadStats;
    return TRUE;
}

bool32 KleenFlushSpreadStats(void)
{
    return StartDrop(FALSE);
}

bool32 KleenFlushSideDrops(void)
{
    return StartDrop(TRUE);
}

static void PrintIndividualDrop(u32 stat, u32 stages, bool32 intimidate)
{
    // Bypass PrepareStringBattle here. Its reaction hook runs once per
    // recipient in the next phase, after all messages for this stat.
    u32 index = 1;

    gBattleScripting.battler = gBattlerAttacker;
    PREPARE_STAT_BUFFER(gBattleTextBuff1, stat);
    gBattleTextBuff2[0] = B_BUFF_PLACEHOLDER_BEGIN;
    if (stages > 1)
    {
        u16 word = stages == 2 ? STRINGID_STATHARSHLY : STRINGID_SEVERELY;
        gBattleTextBuff2[index++] = B_BUFF_STRING;
        gBattleTextBuff2[index++] = word & 0xFF;
        gBattleTextBuff2[index++] = word >> 8;
    }
    gBattleTextBuff2[index++] = B_BUFF_STRING;
    gBattleTextBuff2[index++] = STRINGID_STATFELL & 0xFF;
    gBattleTextBuff2[index++] = STRINGID_STATFELL >> 8;
    gBattleTextBuff2[index] = B_BUFF_EOS;
    BtlController_EmitPrintString(gBattlerAttacker, BUFFER_A,
        intimidate && stages == 1 ? STRINGID_PKMNCUTSATTACKWITH : STRINGID_DEFENDERSSTATFELL);
    MarkBattlerForControllerExec(gBattlerAttacker);
}

bool32 KleenStepSpreadStats(void)
{
    struct DropRow *row = NextRow(sDrops.sideActive);
    bool32 entry = sDrops.sideActive && sDrops.entry;
    bool32 intimidate = entry && row->stat == STAT_ATK;
    u32 i, mask, stages;
    const u8 *before;

    if (gBattleControllerExecFlags)
        return TRUE;
    if (sDrops.messages)
    {
        gBattlerTarget = FirstRecipient(sDrops.messages);
        stages = row->stages[gBattlerTarget];
        mask = 0;
        for (i = 0; i < gBattlersCount; i++)
            if ((sDrops.messages & gBitTable[i]) && row->stages[i] == stages)
                mask |= gBitTable[i];

        // Simple and partial caps share the overlay, but only identical
        // changes can share a message.
        sDrops.messages &= ~mask;
        if (mask == gBitTable[gBattlerTarget])
            PrintIndividualDrop(row->stat, stages, intimidate);
        else
            KleenPrintSpreadStat(mask, row->stat, stages, intimidate);
        gBattleCommunication[MSG_DISPLAY] = 1;
        BattleScriptPushCursor();
        gBattlescriptCurrInstr = BattleScript_KleenSpreadWait;
        return TRUE;
    }

    // Consume each reaction before jumping. A second opponent or innate
    // must not overwrite an in-progress popup or respond to the same drop.
    while (sDrops.reactions)
    {
        gBattlerTarget = FirstRecipient(sDrops.reactions);
        if (!sDrops.checkOrb)
        {
            sDrops.checkOrb = TRUE;
            before = gBattlescriptCurrInstr;
            gSpecialStatuses[gBattlerTarget].changedStatsBattlerId = gBattlerAttacker;
            KleenTryDropReaction(intimidate ? STRINGID_PKMNCUTSATTACKWITH : STRINGID_DEFENDERSSTATFELL);
            if (before != gBattlescriptCurrInstr)
                return TRUE;
        }
        sDrops.checkOrb = FALSE;
        sDrops.reactions &= ~gBitTable[gBattlerTarget];
        // Kleen | Supersweet Syrup uses the same queue and can trigger
        // Defiant or Competitive. The Orb responds only to Intimidate.
        // Check the held item after the abilities, as Rattled may already
        // have filled the last available Speed stage.
        if (intimidate && GetBattlerHoldEffect(gBattlerTarget, TRUE) == HOLD_EFFECT_ADRENALINE_ORB)
        {
            gBattleScripting.battler = gBattlerTarget;
            BattleScriptPushCursor();
            gBattlescriptCurrInstr = BattleScript_TryAdrenalineOrb;
            return TRUE;
        }
    }
    KleenRestoreBattlers();
    gBattleScripting.statChanger = sDrops.savedStat;
    gBattleCommunication[MULTISTRING_CHOOSER] = sDrops.savedChooser;
    *row = (struct DropRow){0};
    return FALSE;
}
