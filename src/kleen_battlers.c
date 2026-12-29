#include "global.h"
#include "battle.h"
#include "kleen_battlers.h"

// Kleen | Nested battle scripts, especially primary and innate popups,
// cannot share a single saved target. Like Expansion, give attacker and
// target independent stacks. A target-only loop may overlap an attacker
// substitution and finish first. A full frame is for scripts that borrow
// several roles together, including the owners of the last item and trait.
//
// Keep these stacks in the battle allocation without changing save blocks
// or the assembly offsets of BattleStruct / BattleScripting.
//
// Kleen | Choosing the lifetime of a save
// - Use a local variable when C changes a role and finishes in the same
//   invocation. A script that waits for animations can span many frames,
//   so a C local cannot hold its caller's identity across that wait.
// - A loop inside a script can save just its target. Use savebattlers
//   when the script also changes the owner of the popup or item message.
//   Balance these explicit saves on every path out of that block.
// - For a C command that temporarily starts another script, call
//   KleenCallWithBattlers before assigning the borrowed roles. On success
//   the engine returns to the current instruction. Advance the command's
//   state, or consume the event, so the same reaction cannot fire again.
// - Keep ordinary calls for scripts whose new target or move is an output.
//   A redirected move must hit its new target. A Dancer copy starts its
//   own action. Restoring those unconditionally would undo game logic.
#define sRoles (gBattleResources->roles)

void KleenResetBattlerStacks(void)
{
    // Match the battle script stack lifetime, including abandoned actions
    // and interrupted scripts. Clearing the depths makes old entries inert.
    sRoles.attacker = sRoles.target = sRoles.all = (struct BattlerStack){0};
}

static bool32 PushRole(struct BattlerStack *stack)
{
    if (stack->size < BATTLE_SCRIPT_STACK_DEPTH)
        return TRUE;
    // Keep an unmatched restore from stealing the outermost valid frame
    // if a new script ever exceeds the reserved depth.
    stack->skipped++;
    return FALSE;
}

static bool32 PopRole(struct BattlerStack *stack)
{
    if (stack->skipped)
    {
        stack->skipped--;
        return FALSE;
    }
    return stack->size != 0;
}

void KleenSaveTarget(void)
{
    if (PushRole(&sRoles.target))
        sRoles.targets[sRoles.target.size++] = gBattlerTarget;
}

void KleenRestoreTarget(void)
{
    if (PopRole(&sRoles.target))
        gBattlerTarget = sRoles.targets[--sRoles.target.size];
}

void KleenSaveAttacker(void)
{
    if (PushRole(&sRoles.attacker))
        sRoles.attackers[sRoles.attacker.size++] = gBattlerAttacker;
}

void KleenRestoreAttacker(void)
{
    if (PopRole(&sRoles.attacker))
        gBattlerAttacker = sRoles.attackers[--sRoles.attacker.size];
}

// The spread scheduler also uses this pair directly. Its snapshots are
// indexed by target because a simultaneous hit resumes in slot order,
// unlike nested effects which return in reverse order.
void KleenReadBattlers(struct KleenBattlers *out)
{
    out->attacker = gBattlerAttacker;
    out->target = gBattlerTarget;
    out->saved = gBattleScripting.savedBattler;
    out->script = gBattleScripting.battler;
    out->effect = gEffectBattler;
    out->abilityHolder = gBattlerAbility;
    out->itemHolder = gPotentialItemEffectBattler;
    out->ability = gLastUsedAbility;
    out->item = gLastUsedItem;
    out->swapped = (gHitMarker & HITMARKER_SWAP_ATTACKER_TARGET) != 0;
}

void KleenWriteBattlers(const struct KleenBattlers *in)
{
    gBattlerAttacker = in->attacker;
    gBattlerTarget = in->target;
    gBattleScripting.savedBattler = in->saved;
    gBattleScripting.battler = in->script;
    gEffectBattler = in->effect;
    gBattlerAbility = in->abilityHolder;
    gPotentialItemEffectBattler = in->itemHolder;
    gLastUsedAbility = in->ability;
    gLastUsedItem = in->item;
    // Restoring the entire marker could silently undo a faint or repeat
    // damage. Only swapattackerwithtarget's orientation travels with us.
    gHitMarker &= ~HITMARKER_SWAP_ATTACKER_TARGET;
    if (in->swapped)
        gHitMarker |= HITMARKER_SWAP_ATTACKER_TARGET;
}

void KleenSaveBattlers(void)
{
    if (PushRole(&sRoles.all))
        KleenReadBattlers(&sRoles.frames[sRoles.all.size++]);
}

void KleenRestoreBattlers(void)
{
    if (PopRole(&sRoles.all))
        KleenWriteBattlers(&sRoles.frames[--sRoles.all.size]);
}

// Kleen | Bind the save to this script stack entry. A deeper ordinary
// call, an ability popup or an early return needs no matching script edits.
// "depth" indexes return addresses and "frame" indexes full battler saves.
// They need not be equal. An ordinary call adds only a return address,
// while an explicit savebattlers inside the script adds only a role frame.
// Check both capacities before changing the cursor or borrowing a battler.
bool32 KleenCallWithBattlers(const u8 *script)
{
    struct BattleScriptsStack *stack = gBattleResources->battleScriptsStack;
    u32 depth = stack->size;
    u32 frame = sRoles.all.size;
    if (frame >= BATTLE_SCRIPT_STACK_DEPTH || sRoles.all.skipped
        || !BattleScriptPush(gBattlescriptCurrInstr))
        return FALSE;
    KleenSaveBattlers();
    sRoles.moves[frame] = gCurrentMove;
    sRoles.attackerParty[frame] = gBattlerAttacker < MAX_BATTLERS_COUNT
        ? gBattlerPartyIndexes[gBattlerAttacker] : PARTY_SIZE;
    stack->restoreBattlers[depth / 8] |= 1u << (depth % 8);
    gBattlescriptCurrInstr = script;
    return TRUE;
}

void KleenReturnWithBattlers(void)
{
    if (PopRole(&sRoles.all))
    {
        u32 frame = --sRoles.all.size;
        KleenWriteBattlers(&sRoles.frames[frame]);
        // Entry hazards run with MOVE_NONE. Resume the interrupted move
        // only if its user stayed on the field. A replacement has no cost
        // or on-hit effects left to resolve on behalf of the outgoing user.
        if (gBattlerAttacker < MAX_BATTLERS_COUNT
            && sRoles.attackerParty[frame] == gBattlerPartyIndexes[gBattlerAttacker])
            gCurrentMove = sRoles.moves[frame];
    }
}
