// Kleen | Spread moves share one impact, but most scripts operate on a single
// target. Suspend each at the damage boundary. Keep the continuation (including
// a possible call to EffectHit_Ret) so drains, secondary effects, etc. still
// run their own scripts. This file is included by battle_script_commands.c.
enum SpreadPhase
{
    SPREAD_IDLE,
    SPREAD_COLLECT,
    SPREAD_IMPACT,
    SPREAD_SECONDARIES,
    SPREAD_REACTIONS,
    SPREAD_RECOIL,
    SPREAD_CRIES,
    SPREAD_FAINTS,
    SPREAD_FINISH,
};

#define sSpread (gBattleResources->spread)

extern const u8 BattleScript_HitFromAccCheck[];
extern const u8 BattleScript_ExplosionAnimEndRet_Return[];
extern const u8 BattleScript_KleenSpreadImpact[];
extern const u8 BattleScript_KleenSpreadApply[];
extern const u8 BattleScript_KleenSpreadWait[];
extern const u8 BattleScript_KleenSpreadReactions[];
extern const u8 BattleScript_KleenSpreadFaint[];
extern const u8 BattleScript_KleenSpreadCry[];
extern const u8 BattleScript_KleenSpreadCleanup[];

void KleenResetSpread(void)
{
    sSpread.phase = SPREAD_IDLE;
    KleenResetSpreadStats();
    KleenResetBattlerStacks();
}

static bool32 SpreadActive(u32 phase)
{
    return sSpread.phase == phase && gCurrentMove == sSpread.move
        && gBattlerAttacker == sSpread.attacker;
}

// Only the flags local to a single hit travel with its target. In particular,
// never resurrect an already-fainted battler by restoring the entire marker.
#define SPREAD_HIT_FLAGS (HITMARKER_DESTINYBOND | HITMARKER_SYNCHRONISE_EFFECT | HITMARKER_IGNORE_SUBSTITUTE | HITMARKER_IGNORE_DISGUISE | HITMARKER_IGNORE_BIDE)

// Kleen | Most hits have few suspended callers. Only copy live addresses
// when pausing or resuming a target, regardless of the nesting limit.
// The three tag bytes travel with the return addresses. Overwriting them
// with another slot's tags could pop a caller's saved roles on a plain
// return. The roles of each hit are copied separately by SpreadSave.
// A temporary C reaction must finish before yielding to the next target.
static void SpreadCopyStack(struct BattleScriptsStack *dest, const struct BattleScriptsStack *src)
{
    dest->size = src->size;
    memcpy(dest->restoreBattlers, src->restoreBattlers, sizeof(dest->restoreBattlers));
    if (src->size)
        memcpy(dest->ptr, src->ptr, src->size * sizeof(src->ptr[0]));
}

static void SpreadSave(struct SpreadHit *hit, const u8 *resume)
{
    SpreadCopyStack(&hit->stack, gBattleResources->battleScriptsStack);
    hit->resume = resume;
    hit->markers = gHitMarker & SPREAD_HIT_FLAGS;
    hit->result = gMoveResultFlags;
    hit->effect = gBattleScripting.moveEffect;
    hit->effect2 = gBattleStruct->moveEffect2;
    hit->synchronize = gBattleStruct->synchronizeMoveEffect;
    hit->critical = gIsCriticalHit;
    hit->miss = gBattleCommunication[MISS_TYPE];
    hit->damage = gBattleMoveDamage;
    KleenReadBattlers(&hit->roles);
    hit->contactProtect = gProtectStructs[gBattlerAttacker].touchedProtectLike;
}

static void SpreadSelect(u32 battler)
{
    const struct SpreadHit *hit = &sSpread.hit[battler];
    KleenWriteBattlers(&hit->roles);
    gBattleStruct->moveTarget[gBattlerAttacker] = battler;
    gHitMarker = (gHitMarker & ~SPREAD_HIT_FLAGS) | hit->markers;
    gMoveResultFlags = hit->result;
    gBattleScripting.moveEffect = hit->effect;
    gBattleStruct->moveEffect2 = hit->effect2;
    gBattleStruct->synchronizeMoveEffect = hit->synchronize;
    gIsCriticalHit = hit->critical;
    gBattleCommunication[MISS_TYPE] = hit->miss;
    gBattleMoveDamage = hit->damage;
    gHpDealt = hit->dealt;
    gProtectStructs[gBattlerAttacker].touchedProtectLike = hit->contactProtect;
}

static void SpreadResume(u32 battler)
{
    SpreadSelect(battler);
    SpreadCopyStack(gBattleResources->battleScriptsStack, &sSpread.hit[battler].stack);
    gBattlescriptCurrInstr = sSpread.hit[battler].resume;
    gBattleScripting.moveendState = 0;
    gBattleCommunication[MSG_DISPLAY] = 0;
}

static bool32 BeginSpread(void)
{
    u32 i, kind;
    u8 mask = 0;
    if (sSpread.phase != SPREAD_IDLE)
        return SpreadActive(SPREAD_COLLECT) && (sSpread.remaining & gBitTable[gBattlerTarget]);
    if (!(gBattleTypeFlags & BATTLE_TYPE_DOUBLE) || gMultiHitCounter
        || (gHitMarker & (HITMARKER_UNABLE_TO_USE_MOVE | HITMARKER_NO_ATTACKSTRING | HITMARKER_PASSIVE_DAMAGE))
        || IS_MOVE_STATUS(gCurrentMove))
        return FALSE;
    kind = GetBattlerMoveTargetType(gBattlerAttacker, gCurrentMove);
    if (kind != MOVE_TARGET_BOTH && kind != MOVE_TARGET_FOES_AND_ALLY)
        return FALSE;
    for (i = 0; i < gBattlersCount; i++)
        if (i != gBattlerAttacker && IsBattlerAlive(i)
            && !(gBattleStruct->targetsDone[gBattlerAttacker] & gBitTable[i])
            && (kind == MOVE_TARGET_FOES_AND_ALLY || GetBattlerSide(i) != GetBattlerSide(gBattlerAttacker)))
            mask |= gBitTable[i];
    if (!(mask & gBitTable[gBattlerTarget]) || !(mask & (mask - 1)))
        return FALSE;

    memset(&sSpread, 0, sizeof(sSpread));
    sSpread.phase = SPREAD_COLLECT;
    sSpread.move = gCurrentMove;
    sSpread.attacker = gBattlerAttacker;
    sSpread.remaining = mask;
    return TRUE;
}

// Kleen | A blocked target still participates in move-end bookkeeping.
// A miss needs a result message. An absorbing ability has already explained
// what happened and may have healed its holder. Keep its continuation, but
// do not show a second immunity message or apply damage to it.
enum SpreadOutcome
{
    SPREAD_HIT,
    SPREAD_MISS,
    SPREAD_EXPLAINED, // The blocking ability already printed its own message.
};

static void StageSpreadTarget(const u8 *resume, enum SpreadOutcome outcome)
{
    u32 battler = gBattlerTarget, bit = gBitTable[battler], i;
    struct SpreadHit *hit = &sSpread.hit[battler];
    SpreadSave(hit, resume);
    hit->apply = outcome == SPREAD_HIT;
    sSpread.order[sSpread.count++] = battler;
    sSpread.visited |= bit;
    sSpread.remaining &= ~bit;
    if (hit->apply && !(hit->result & MOVE_RESULT_NO_EFFECT))
    {
        sSpread.flash |= bit;
        // A spread Flare Blitz or Volt Tackle rolls its secondary here,
        // once per recipient, even when recoil itself is prevented.
        if (gBattleMoves[gCurrentMove].effect == EFFECT_RECOIL_33_STATUS)
            hit->effect = GetArgumentStatusEffect();
        hit->substitute = DoesSubstituteBlockMove(gBattlerAttacker, battler, gCurrentMove)
            && gDisableStructs[battler].substituteHP && !(gHitMarker & HITMARKER_IGNORE_SUBSTITUTE);
        hit->disguise = !hit->substitute && DoesDisguiseBlockMove(battler, gCurrentMove);
        hit->iceFace = (gBattleResources->flags->flags[battler] & RESOURCE_FLAG_ICE_FACE) != 0;
        if (!hit->substitute && !hit->disguise && !hit->iceFace && hit->damage > 0)
            sSpread.bars |= bit;
        if (!hit->disguise && !hit->iceFace)
        {
            if (hit->critical)
                sSpread.messages[SPREAD_CRITICAL] |= bit;
            if (hit->result & MOVE_RESULT_SUPER_EFFECTIVE)
                sSpread.messages[SPREAD_SUPER] |= bit;
            else if (hit->result & MOVE_RESULT_NOT_VERY_EFFECTIVE)
                sSpread.messages[SPREAD_RESISTED] |= bit;
        }
    }
    else if (outcome != SPREAD_EXPLAINED)
    {
        if ((hit->result & MOVE_RESULT_DOESNT_AFFECT_FOE)
            && (!(hit->result & MOVE_RESULT_MISSED) || hit->miss <= B_MSG_AVOIDED_ATK))
            sSpread.messages[SPREAD_IMMUNE] |= bit;
        else if ((hit->result & MOVE_RESULT_MISSED) && hit->miss == B_MSG_PROTECTED)
            sSpread.messages[SPREAD_PROTECTED] |= bit;
        else if ((hit->result & MOVE_RESULT_MISSED) && hit->miss == B_MSG_AVOIDED_ATK)
            sSpread.messages[SPREAD_AVOIDED] |= bit;
    }

    gBattleResources->battleScriptsStack->size = 0;
    gBattleStruct->moveEffect2 = 0;
    gProtectStructs[gBattlerAttacker].touchedProtectLike = FALSE;
    if (sSpread.remaining)
    {
        for (i = 0; !(sSpread.remaining & gBitTable[i]); i++)
            ;
        gHitMarker |= HITMARKER_NO_PPDEDUCT;
        gHitMarker &= ~SPREAD_HIT_FLAGS;
        gBattleStruct->moveTarget[gBattlerAttacker] = gBattlerTarget = i;
        gBattleScripting.moveendState = 0;
        MoveValuesCleanUp();
        gHpDealt = 0;
        gBattleScripting.moveEffect = gBattleScripting.savedMoveEffect;
        // The Power Herb and the charging turn are already spent. An
        // additional recipient only needs the release turn's hit check.
        if (gBattleMoves[gCurrentMove].effect == EFFECT_TWO_TURNS_ATTACK)
            gBattlescriptCurrInstr = BattleScript_HitFromAccCheck;
        else
            gBattlescriptCurrInstr = gBattleScriptsForMoveEffects[gBattleMoves[gCurrentMove].effect];
        return;
    }
    sSpread.phase = SPREAD_IMPACT;
    gBattleStruct->targetsDone[gBattlerAttacker] |= sSpread.visited;
    gBattlescriptCurrInstr = BattleScript_KleenSpreadImpact;
}

void BS_KleenStageSpreadHit(void)
{
    NATIVE_ARGS(const u8 *resume);
    if (gBattleControllerExecFlags)
        return;
    if (BeginSpread())
        StageSpreadTarget(cmd->resume, SPREAD_HIT);
    else
        gBattlescriptCurrInstr = cmd->nextInstr;
}

void BS_KleenStageSpreadMiss(void)
{
    NATIVE_ARGS();
    if (gBattleControllerExecFlags)
        return;
    if (BeginSpread())
        StageSpreadTarget(cmd->nextInstr, SPREAD_MISS);
    else
        gBattlescriptCurrInstr = cmd->nextInstr;
}

// Kleen | An absorb can be the first or the last recipient. Finish the
// current release without restarting a charge, and preserve the return
// to Explosion's HP cost and faint check even if every hit was absorbed.
void BS_KleenStageAbsorbed(void)
{
    NATIVE_ARGS();
    const u8 *resume = cmd->nextInstr;
    u32 effect = gBattleMoves[gCurrentMove].effect;
    if (gBattleControllerExecFlags)
        return;
    if (effect == EFFECT_EXPLOSION || effect == EFFECT_MIND_BLOWN)
        resume = BattleScript_ExplosionAnimEndRet_Return;
    if (BeginSpread())
        StageSpreadTarget(resume, SPREAD_EXPLAINED);
    else
        gBattlescriptCurrInstr = resume;
}

void BS_KleenSpreadSound(void)
{
    NATIVE_ARGS();
    u32 mask = sSpread.flash;
    u32 i, sound = SE_EFFECTIVE;
    if (mask)
    {
        if (sSpread.messages[SPREAD_SUPER])
        {
            sound = SE_SUPER_EFFECTIVE;
            mask = sSpread.messages[SPREAD_SUPER];
        }
        else if (mask == sSpread.messages[SPREAD_RESISTED])
            sound = SE_NOT_EFFECTIVE;
        for (i = 0; !(mask & gBitTable[i]); i++)
            ;
        BtlController_EmitPlaySE(i, BUFFER_A, sound);
        MarkBattlerForControllerExec(i);
    }
    gBattlescriptCurrInstr = cmd->nextInstr;
}

void BS_KleenSpreadFlash(void)
{
    NATIVE_ARGS();
    u32 i;
    for (i = 0; i < gBattlersCount; i++)
        if (sSpread.flash & gBitTable[i])
        {
            BtlController_EmitHitAnimation(i, BUFFER_A);
            MarkBattlerForControllerExec(i);
        }
    gBattlescriptCurrInstr = cmd->nextInstr;
}

void BS_KleenSpreadBars(void)
{
    NATIVE_ARGS();
    u32 i;
    // Set every controller bit before yielding a frame. The party still holds
    // the starting HP required by BtlController_HandleHealthBarUpdate.
    for (i = 0; i < gBattlersCount; i++)
        if (sSpread.bars & gBitTable[i])
        {
            BtlController_EmitHealthBarUpdate(i, BUFFER_A, min(sSpread.hit[i].damage, 10000));
            MarkBattlerForControllerExec(i);
            if (GetBattlerSide(i) == B_SIDE_PLAYER)
                gBattleResults.playerMonWasDamaged = TRUE;
        }
    gBattlescriptCurrInstr = cmd->nextInstr;
}

void BS_KleenSpreadCommit(void)
{
    NATIVE_ARGS();
    if (gBattleControllerExecFlags)
        return;
    while (sSpread.cursor < sSpread.count)
    {
        u32 battler = sSpread.order[sSpread.cursor++];
        struct SpreadHit *hit = &sSpread.hit[battler];
        if (!hit->apply)
            continue;
        SpreadSelect(battler);
        if (hit->substitute)
        {
            hit->dealt = min(hit->damage, gDisableStructs[battler].substituteHP);
            PrepareStringBattle(STRINGID_SUBSTITUTEDAMAGED, battler);
        }
        else if (sSpread.bars & gBitTable[battler])
        {
            hit->dealt = min(hit->damage, gBattleMons[battler].hp);
            if (hit->dealt == gBattleMons[battler].hp)
            {
                sSpread.fainted |= gBitTable[battler];
                sSpread.koCount++;
            }
        }
        // Use the ordinary HP command exactly once (Bide, Mirror Coat,
        // Shell Bell, the party write and Substitute fading all live there).
        BattleScriptPushCursor();
        gBattlescriptCurrInstr = BattleScript_KleenSpreadApply;
        return;
    }
    sSpread.cursor = 0;
    gBattlescriptCurrInstr = cmd->nextInstr;
}

static u32 SpreadReactionTarget(u32 index);

void BS_KleenSpreadMessages(void)
{
    u32 i;
    if (gBattleControllerExecFlags)
        return;
    while (sSpread.cursor < ARRAY_COUNT(sSpread.messages))
    {
        u32 kind = sSpread.cursor++, mask = sSpread.messages[kind];
        if (!mask)
            continue;
        if ((kind == SPREAD_PROTECTED || kind == SPREAD_AVOIDED) && !(mask & (mask - 1)))
        {
            // Keep the original singular wording in Cmd_resultmessage.
            sSpread.messages[kind] = 0;
            continue;
        }
        for (i = 0; i < gBattlersCount; i++)
        {
            if (!(mask & gBitTable[i]) || GetBattlerSide(i) == B_SIDE_PLAYER)
                continue;
            if (kind == SPREAD_CRITICAL && gBattleStruct->trainerSlideFirstCriticalHitMsgState != 2)
                gBattleStruct->trainerSlideFirstCriticalHitMsgState = 1;
            if (kind == SPREAD_SUPER && gBattleStruct->trainerSlideFirstSuperEffectiveHitMsgState != 2)
                gBattleStruct->trainerSlideFirstSuperEffectiveHitMsgState = 1;
            if (kind == SPREAD_IMMUNE && gBattleStruct->trainerSlidePlayerMonUnaffectedMsgState != 2)
                gBattleStruct->trainerSlidePlayerMonUnaffectedMsgState = 1;
        }
        KleenPrintSpreadResult(kind, mask);
        BattleScriptPushCursor();
        gBattlescriptCurrInstr = BattleScript_KleenSpreadWait;
        return;
    }
    // Kleen | Draining moves resolve the partner first, then the foe
    // on the left and the foe on the right. HP caps and Ooze make this
    // observable. Leave the game's normal controller dispatch order intact.
    if (gBattleMoves[gCurrentMove].effect == EFFECT_ABSORB || gCurrentMove == MOVE_MATCHA_GOTCHA)
    {
        u32 n = 0;
        for (i = 0; i < MAX_BATTLERS_COUNT - 1; i++)
        {
            u32 battler = SpreadReactionTarget(i);
            if (sSpread.visited & gBitTable[battler])
                sSpread.order[n++] = battler;
        }
    }
    sSpread.phase = SPREAD_SECONDARIES;
    sSpread.cursor = 0;
    SpreadResume(sSpread.order[0]);
}

// Kleen | Showdown's DamagingHit orders. In an all-adjacent move the
// attacker's partner is checked before the opposing slots, left to right.
// HP controllers themselves always start together, irrespective of this order.
static u32 SpreadReactionTarget(u32 index)
{
    u32 pos = GetBattlerSide(gBattlerAttacker) ^ 1;
    if (index == 0)
        return BATTLE_PARTNER(gBattlerAttacker);
    return GetBattlerAtPosition(index == 1 ? pos : BATTLE_PARTNER(pos));
}

static bool32 SpreadRetaliation(u32 ability)
{
    return ability == ABILITY_ROUGH_SKIN || ability == ABILITY_IRON_BARBS
        || ability == ABILITY_AFTERMATH || ability == ABILITY_INNARDS_OUT;
}

static u32 RecoilDivisor(u32 effect)
{
#if TESTING
    // Kleen | Add a cost to one test move without changing the move table
    // or bypassing the normal Rock Head / Magic Guard and damage checks.
    if (gTestSpreadMove != MOVE_NONE && gCurrentMove == gTestSpreadMove && gTestSpreadRecoilDivisor)
        return gTestSpreadRecoilDivisor;
#endif
    switch (effect)
    {
    case EFFECT_RECOIL_25: return 4;
    case EFFECT_RECOIL_33:
    case EFFECT_RECOIL_33_STATUS: return 3;
    case EFFECT_RECOIL_50: return 2;
    default: return 0;
    }
}

void BS_KleenSpreadReactions(void)
{
    if (gBattleControllerExecFlags)
        return;
    if (sSpread.phase == SPREAD_REACTIONS)
    {
        // Advance the cursor *before* handing off to another script. Each
        // defensive slot and Helmet gets one opportunity, even on a KO.
        while (sSpread.wave < 3)
        {
            while (sSpread.cursor < MAX_BATTLERS_COUNT - 1)
            {
                u32 battler = SpreadReactionTarget(sSpread.cursor);
                bool32 innate = sSpread.slot;
                u32 ability;
                if (sSpread.wave == 1 || sSpread.slot)
                {
                    sSpread.cursor++;
                    sSpread.slot = 0;
                }
                else
                    sSpread.slot = 1;
                if (!(sSpread.flash & gBitTable[battler]) || sSpread.hit[battler].substitute)
                    continue;
                SpreadSelect(battler);
                // Kleen | The defender's own pending Synchronize is saved
                // for move end. Only a new status can affect the attacker here.
                gHitMarker &= ~HITMARKER_SYNCHRONISE_EFFECT;
                if (sSpread.wave == 1)
                {
                    if (GetBattlerHoldEffect(battler, TRUE) == HOLD_EFFECT_ROCKY_HELMET
                        && ItemBattleEffects(ITEMEFFECT_TARGET, battler, FALSE))
                        return;
                    continue;
                }
                ability = innate ? GetBattlerInnate(battler) : GetBattlerAbility(battler);
                if (!ability || SpreadRetaliation(ability) != (sSpread.wave == 0))
                    continue;
                if (innate ? RunInnateEffect(ABILITYEFFECT_MOVE_END, battler)
                           : AbilityBattleEffects(ABILITYEFFECT_MOVE_END, battler, 0, 0, 0))
                    return;
            }
            sSpread.wave++;
            sSpread.cursor = 0;
        }
        sSpread.phase = SPREAD_RECOIL;
        // Kleen | A move has one recoil payment. Sum actual losses, including
        // damage to dolls, without charging for overkill or blocked slots.
        u32 divisor = RecoilDivisor(gBattleMoves[gCurrentMove].effect);
        if (divisor && IsBattlerAlive(gBattlerAttacker))
        {
            u32 i, total = 0;
            for (i = 0; i < sSpread.count; i++)
                total += sSpread.hit[sSpread.order[i]].dealt;
            if (total)
            {
                gBattleMoveDamage = max(1, total / divisor);
                BattleScriptPushCursor();
                gBattlescriptCurrInstr = BattleScript_MoveEffectRecoil;
                return;
            }
        }
    }
    if (sSpread.phase == SPREAD_RECOIL)
    {
        u32 i;
        sSpread.jointFaint = sSpread.koCount > 1;
        // Switching a substitute back to its owner uses the global special
        // animation engine. Two simultaneous swaps would share its state.
        for (i = 0; i < gBattlersCount; i++)
            if ((sSpread.fainted & gBitTable[i]) && gBattleSpritesDataPtr != NULL
                && gBattleSpritesDataPtr->battlerData[i].behindSubstitute)
                sSpread.jointFaint = FALSE;
        sSpread.phase = sSpread.jointFaint ? SPREAD_CRIES : SPREAD_FAINTS;
    }
    if (sSpread.phase == SPREAD_CRIES)
    {
        u32 i;
        // The cry channel is shared. Reveal each Illusion before animating
        // the group, then drop every sprite on the same controller frame.
        while (sSpread.cursor < sSpread.count)
        {
            u32 battler = sSpread.order[sSpread.cursor++];
            if (sSpread.fainted & gBitTable[battler])
            {
                SpreadSelect(battler);
                BattleScriptPushCursor();
                gBattlescriptCurrInstr = BattleScript_KleenSpreadCry;
                return;
            }
        }
        for (i = 0; i < gBattlersCount; i++)
            if (sSpread.fainted & gBitTable[i])
            {
                BtlController_EmitFaintAnimation(i, BUFFER_A);
                MarkBattlerForControllerExec(i);
            }
        sSpread.cursor = 0;
        sSpread.phase = SPREAD_FAINTS;
        return;
    }
    while (sSpread.cursor < sSpread.count)
    {
        u32 battler = sSpread.order[sSpread.cursor++];
        if ((sSpread.fainted & gBitTable[battler]) && !(gHitMarker & HITMARKER_FAINTED(battler)))
        {
            SpreadSelect(battler);
            BattleScriptPushCursor();
            gBattlescriptCurrInstr = BattleScript_KleenSpreadFaint;
            return;
        }
    }
    sSpread.phase = SPREAD_FINISH;
    sSpread.cursor = 0;
    SpreadResume(sSpread.order[0]);
}

static bool32 SpreadLastFaint(void)
{
    u32 i;
    for (i = sSpread.cursor; i < sSpread.count; i++)
        if (sSpread.fainted & gBitTable[sSpread.order[i]])
            return FALSE;
    return TRUE;
}

static u32 SpreadBoostStages(void)
{
    return SpreadActive(SPREAD_FAINTS) ? sSpread.koCount : 1;
}

static bool32 SpreadMoveEnd(void)
{
    if (SpreadActive(SPREAD_COLLECT))
    {
        // A blocking or absorbing ability took its own script directly to
        // moveend. It has already shown its message, and has no damage step.
        StageSpreadTarget(gBattlescriptCurrInstr, SPREAD_EXPLAINED);
        return TRUE;
    }
    if (SpreadActive(SPREAD_SECONDARIES))
    {
        u32 battler = sSpread.order[sSpread.cursor];
        struct SpreadHit *hit = &sSpread.hit[battler];
        if (sSpread.cursor + 1 == sSpread.count && sSpread.postponed)
        {
            // A faster foe, a doll and a direct KO must not appear in
            // this message. The move has marked only pending actions.
            if (gBattleControllerExecFlags)
                return TRUE;
            KleenPrintSpreadResult(SPREAD_POSTPONED, sSpread.postponed);
            sSpread.postponed = 0;
            BattleScriptPushCursor();
            gBattlescriptCurrInstr = BattleScript_KleenSpreadWait;
            return TRUE;
        }
        if (sSpread.cursor + 1 == sSpread.count && KleenFlushSpreadStats())
            return TRUE;
        // A drain or status script may have changed the global damage. Keep
        // the direct hit for recoil and the original target for KO credit.
        SpreadCopyStack(&hit->stack, gBattleResources->battleScriptsStack);
        hit->resume = gBattlescriptCurrInstr;
        hit->effect2 = gBattleStruct->moveEffect2;
        hit->effect = gBattleScripting.moveEffect;
        // The marker says that a status can be reflected. The payload
        // matters too. A neighboring target may have received an entirely
        // different status from the attacker's innate in the meantime.
        hit->synchronize = gBattleStruct->synchronizeMoveEffect;
        hit->markers |= gHitMarker & HITMARKER_SYNCHRONISE_EFFECT;
        if (++sSpread.cursor < sSpread.count)
            SpreadResume(sSpread.order[sSpread.cursor]);
        else
        {
            sSpread.phase = SPREAD_REACTIONS;
            sSpread.cursor = 0;
            gBattleResources->battleScriptsStack->size = 0;
            gBattlescriptCurrInstr = BattleScript_KleenSpreadReactions;
        }
        return TRUE;
    }
    if (sSpread.phase != SPREAD_IDLE || !(gBattleTypeFlags & BATTLE_TYPE_DOUBLE))
        return FALSE;
    if (IS_MOVE_STATUS(gCurrentMove))
    {
        u32 kind = GetBattlerMoveTargetType(gBattlerAttacker, gCurrentMove);
        if (kind == MOVE_TARGET_BOTH || kind == MOVE_TARGET_FOES_AND_ALLY)
        {
            u32 i;
            for (i = 0; i < gBattlersCount; i++)
                if (i != gBattlerTarget && i != gBattlerAttacker && IsBattlerAlive(i)
                    && !(gBattleStruct->targetsDone[gBattlerAttacker] & gBitTable[i])
                    && (kind == MOVE_TARGET_FOES_AND_ALLY || GetBattlerSide(i) != GetBattlerSide(gBattlerAttacker)))
                    return FALSE;
        }
    }
    // A damaging spread move with just one remaining target still has its
    // normal stat effect. No other battler can join the drop at this point.
    return KleenFlushSpreadStats();
}

static bool32 SpreadNextTarget(void)
{
    if (!SpreadActive(SPREAD_FINISH))
        return FALSE;
    if (++sSpread.cursor < sSpread.count)
    {
        SpreadResume(sSpread.order[sSpread.cursor]);
        return TRUE;
    }
    // Return to the ordinary once-per-move tail (Red Card, Shell Bell,
    // Life Orb, Eject Pack, etc.). Clear before a switch or Dancer copy.
    // MOVEEND_RECOIL is numerically after MOVEEND_NEXT_TARGET, even
    // though its case appears earlier in Cmd_moveend. We already charged
    // this hit before KO boosts, so consume the native accumulator too.
    if (RecoilDivisor(gBattleMoves[gCurrentMove].effect))
        gBattleScripting.savedDmg = 0;
    sSpread.phase = SPREAD_IDLE;
    return FALSE;
}
#undef SPREAD_HIT_FLAGS

// Kleen | A defensive ability can inflict a status during the reaction
// pass. Reflect it before selecting a different source and status payload.
void BS_KleenReflectContactStatus(void)
{
    NATIVE_ARGS();
    gBattlescriptCurrInstr = cmd->nextInstr;
    if (SpreadActive(SPREAD_REACTIONS) && (gHitMarker & HITMARKER_SYNCHRONISE_EFFECT)
        && IsBattlerAlive(gBattlerAttacker) && IsBattlerAlive(gBattlerTarget)
        && (gBattleMons[gBattlerAttacker].status1 & STATUS1_ANY))
        AbilityBattleEffects(ABILITYEFFECT_ATK_SYNCHRONIZE, gBattlerAttacker, 0, 0, 0);
}

// Toxic Chain runs after a target has checked the move's own secondary.
// Reflect its poison while the same pair of battlers is still selected.
void BS_KleenChainSynchronize(void)
{
    NATIVE_ARGS();
    gBattlescriptCurrInstr = cmd->nextInstr;
    if (IsBattlerAlive(gBattlerAttacker) && (gHitMarker & HITMARKER_SYNCHRONISE_EFFECT)
        && (gBattleMons[gBattlerTarget].status1 & STATUS1_TOXIC_POISON))
        AbilityBattleEffects(ABILITYEFFECT_SYNCHRONIZE, gBattlerTarget, 0, 0, 0);
}

// Native script commands keep their own return addresses in the normal
// BattleScriptsStack. These helpers only save the battlers they borrow.
void BS_KleenSaveBattlers(void)
{
    NATIVE_ARGS();
    KleenSaveBattlers();
    gBattlescriptCurrInstr = cmd->nextInstr;
}

void BS_KleenRestoreBattlers(void)
{
    NATIVE_ARGS();
    KleenRestoreBattlers();
    gBattlescriptCurrInstr = cmd->nextInstr;
}

void BS_KleenSaveAttacker(void)
{
    NATIVE_ARGS();
    KleenSaveAttacker();
    gBattlescriptCurrInstr = cmd->nextInstr;
}

void BS_KleenRestoreAttacker(void)
{
    NATIVE_ARGS();
    KleenRestoreAttacker();
    gBattlescriptCurrInstr = cmd->nextInstr;
}
