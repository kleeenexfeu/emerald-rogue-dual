#include "global.h"
#include "battle_tweaks.h"
#include "battle.h"
#include "constants/battle_ai.h"
#include "battle_ai_main.h"
#include "battle_ai_util.h"
#include "battle_util.h"
#include "battle_anim.h"
#include "battle_controllers.h"
#include "battle_dynamax.h"
#include "battle_main.h"
#include "constants/hold_effects.h"
#include "battle_setup.h"
#include "data.h"
#include "item.h"
#include "party_menu.h"
#include "pokemon.h"
#include "random.h"
#include "util.h"
#include "constants/abilities.h"
#include "constants/item_effects.h"
#include "constants/battle_move_effects.h"
#include "constants/items.h"
#include "constants/moves.h"

#include "rogue_trainers.h"

// this file's functions  [AI_SWITCH_PREDICTION]
static bool8 HasSuperEffectiveMoveAgainstOpponents(u32 battler, bool8 noRng);
static bool8 FindMonWithFlagsAndSuperEffective(u32 battler, u16 flags, u8 moduloPercent);
static bool8 ShouldUseItem(u32 battler);
static bool32 AiExpectsToFaintPlayer(u32 battler);
static bool32 AI_ShouldHeal(u32 battler, u32 healAmount);
static bool32 AI_OpponentCanFaintAiWithMod(u32 battler, u32 healAmount);
static u32 GetSwitchinHazardsDamage(u32 battler, struct BattlePokemon *battleMon);

// Party reads resolve locks, unique overrides and the global innate option.  [AI_SWITCH_PREDICTION DUAL_ABILITY_LOGIC]
static bool32 PartyHasTrait(struct Pokemon *mon, u32 ability)  /* AI_SWITCH_PREDICTION DUAL_ABILITY_LOGIC */
{
    return GetMonAbility(mon) == ability || GetMonData(mon, MON_DATA_ABILITY_2, NULL) == ability;  /* AI_SWITCH_PREDICTION MON_DATA_ACCESS DUAL_ABILITY_LOGIC */
}

static bool32 CandidateHasTrait(const struct BattlePokemon *mon, u32 ability)  /* AI_SWITCH_PREDICTION DUAL_ABILITY_LOGIC */
{
    return mon->ability == ability || (InnatesEnabled() && mon->innate == ability);
}

static void InitializeSwitchinCandidate(struct Pokemon *mon)
{
    PokemonToBattleMon(mon, &AI_DATA->switchinCandidate.battleMon);
    Rogue_ModifyBattleMon(0, &AI_DATA->switchinCandidate.battleMon, FALSE);
    AI_DATA->switchinCandidate.hypotheticalStatus = FALSE;
}

static bool32 IsAceMon(u32 battler, u32 monPartyId)
{
    if (AI_THINKING_STRUCT->aiFlags & AI_FLAG_ACE_POKEMON
        && !(gBattleStruct->forcedSwitch & gBitTable[battler])
        && monPartyId == CalculateEnemyPartyCount()-1)
            return TRUE;
    return FALSE;
}

void GetAIPartyIndexes(u32 battler, s32 *firstId, s32 *lastId)
{
    if (BATTLE_TWO_VS_ONE_OPPONENT && (battler & BIT_SIDE) == B_SIDE_OPPONENT)
    {
        *firstId = 0, *lastId = PARTY_SIZE;
    }
    else if (gBattleTypeFlags & (BATTLE_TYPE_TWO_OPPONENTS | BATTLE_TYPE_INGAME_PARTNER | BATTLE_TYPE_TOWER_LINK_MULTI))
    {
        if ((battler & BIT_FLANK) == B_FLANK_LEFT)
            *firstId = 0, *lastId = PARTY_SIZE / 2;
        else
            *firstId = PARTY_SIZE / 2, *lastId = PARTY_SIZE;
    }
    else
    {
        *firstId = 0, *lastId = PARTY_SIZE;
    }
}

// Note that as many return statements as possible are INTENTIONALLY put after all of the loops;
// the function can take a max of about 0.06s to run, and this prevents the player from identifying
// whether the mon will switch or not by seeing how long the delay is before they select a move
static bool8 HasBadOdds(u32 battler)

{
    //Variable initialization
	u8 opposingPosition, atkType1, atkType2, defType1, defType2, effectiveness;
    s32 i, damageDealt = 0, maxDamageDealt = 0, damageTaken = 0, maxDamageTaken = 0;
    u32 aiMove, playerMove, aiBestMove = MOVE_NONE, aiAbility = GetBattlerAbility(battler), opposingBattler;
    bool8 getsOneShot = FALSE, hasStatusMove = FALSE, hasSuperEffectiveMove = FALSE;
	u16 typeEffectiveness = UQ_4_12(1.0), aiMoveEffect; //baseline typing damage

    // Only use this if AI_FLAG_SMART_SWITCHING is set for the trainer
    if (!(AI_THINKING_STRUCT->aiFlags & AI_FLAG_SMART_SWITCHING))
        return FALSE;

    // Won't bother configuring this for double battles
    if (gBattleTypeFlags & BATTLE_TYPE_DOUBLE)
        return FALSE;

	opposingPosition = BATTLE_OPPOSITE(GetBattlerPosition(battler));
    opposingBattler = GetBattlerAtPosition(opposingPosition);

    // Gets types of player (opposingBattler) and computer (battler)
	atkType1 = gBattleMons[opposingBattler].type1;
	atkType2 = gBattleMons[opposingBattler].type2;
	defType1 = gBattleMons[battler].type1;
	defType2 = gBattleMons[battler].type2;

    // Check AI moves for damage dealt
    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        aiMove = gBattleMons[battler].moves[i];
        aiMoveEffect = gBattleMoves[aiMove].effect;
        if (aiMove != MOVE_NONE)
        {
            // Check if mon has an "important" status move
            if (aiMoveEffect == EFFECT_REFLECT || aiMoveEffect == EFFECT_LIGHT_SCREEN
            || aiMoveEffect == EFFECT_SPIKES || aiMoveEffect == EFFECT_TOXIC_SPIKES || aiMoveEffect == EFFECT_STEALTH_ROCK || aiMoveEffect == EFFECT_STICKY_WEB || aiMoveEffect == EFFECT_LEECH_SEED
            || aiMoveEffect == EFFECT_EXPLOSION
            || aiMoveEffect == EFFECT_SLEEP || aiMoveEffect == EFFECT_YAWN || aiMoveEffect == EFFECT_TOXIC || aiMoveEffect == EFFECT_WILL_O_WISP || aiMoveEffect == EFFECT_PARALYZE
            || aiMoveEffect == EFFECT_TRICK || aiMoveEffect == EFFECT_TRICK_ROOM || aiMoveEffect== EFFECT_WONDER_ROOM || aiMoveEffect ==  EFFECT_PSYCHO_SHIFT || aiMoveEffect == EFFECT_FAKE_OUT
            )
            {
                hasStatusMove = TRUE;
            }

            // Only check damage if move has power
            if (gBattleMoves[aiMove].power != 0)
            {
                // Check if mon has a super effective move
                if (AI_GetTypeEffectiveness(aiMove, battler, opposingBattler) >= UQ_4_12(2.0))
                    hasSuperEffectiveMove = TRUE;

                // Get maximum damage mon can deal
                damageDealt = AI_DATA->simulatedDmg[battler][opposingBattler][i];
                if(damageDealt > maxDamageDealt)
                {
                    maxDamageDealt = damageDealt;
                    aiBestMove = aiMove;
                }

            }
        }
    }

    // Calculate type advantage
    typeEffectiveness = uq4_12_multiply(typeEffectiveness, (GetTypeModifier(atkType1, defType1)));
    if (atkType2 != atkType1)
        typeEffectiveness = uq4_12_multiply(typeEffectiveness, (GetTypeModifier(atkType2, defType1)));
    if (defType2 != defType1)
    {
        typeEffectiveness = uq4_12_multiply(typeEffectiveness, (GetTypeModifier(atkType1, defType2)));
        if (atkType2 != atkType1)
            typeEffectiveness = uq4_12_multiply(typeEffectiveness, (GetTypeModifier(atkType2, defType2)));
    }

    // Get max damage mon could take
    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        playerMove = GetMovesArray(opposingBattler)[i];
        if (playerMove != MOVE_NONE && playerMove != MOVE_UNAVAILABLE && gBattleMoves[playerMove].power != 0)
        {
            damageTaken = AI_CalcDamageSaveBattlers(playerMove, opposingBattler, battler, &effectiveness, FALSE);
            if (damageTaken > maxDamageTaken)
                maxDamageTaken = damageTaken;
        }
    }

    // Check if mon gets one shot
    if (maxDamageTaken >= gBattleMons[battler].hp)
    {
        getsOneShot = TRUE;
    }

    // Check if current mon can outspeed and KO in spite of bad matchup, and don't switch out if it can
    if (maxDamageDealt >= gBattleMons[opposingBattler].hp)
    {
        if (AI_WhoStrikesFirst(battler, opposingBattler, aiBestMove) == AI_IS_FASTER)
            return FALSE;
    }

    // If we don't have any other viable options, don't switch out
    if (AI_GetPlannedSwitch(battler) == PARTY_SIZE)
        return FALSE;

    // Start assessing whether or not mon has bad odds
    // Jump straight to swtiching out in cases where mon gets OHKO'd
    if (((getsOneShot && gBattleMons[opposingBattler].speed > gBattleMons[battler].speed) // If the player OHKOs and outspeeds OR OHKOs, doesn't outspeed but isn't 2HKO'd
            || (getsOneShot && gBattleMons[opposingBattler].speed <= gBattleMons[battler].speed && maxDamageDealt < gBattleMons[opposingBattler].hp / 2))
        && (gBattleMons[battler].hp >= gBattleMons[battler].maxHP / 2 // And the current mon has at least 1/2 their HP, or 1/4 HP and Regenerator
            || (HasTraitWithAbility(battler, aiAbility, ABILITY_REGENERATOR)  /* AI_SWITCH_PREDICTION DUAL_ABILITY_LOGIC */
            && gBattleMons[battler].hp >= gBattleMons[battler].maxHP / 4)))
    {
        // 50% chance to stay in regardless
        if (Random() % 2 == 0)
            return FALSE;

        // Switch mon out
        *(gBattleStruct->AI_monToSwitchIntoId + battler) = PARTY_SIZE;
        return TRUE;
    }

    // General bad type matchups have more wiggle room
	if (typeEffectiveness >= UQ_4_12(2.0)) // If the player has at least a 2x type advantage
	{
		if (!hasSuperEffectiveMove // If the AI doesn't have a super effective move
		&& (gBattleMons[battler].hp >= gBattleMons[battler].maxHP / 2 // And the current mon has at least 1/2 their HP, or 1/4 HP and Regenerator
            || (HasTraitWithAbility(battler, aiAbility, ABILITY_REGENERATOR)
            && gBattleMons[battler].hp >= gBattleMons[battler].maxHP / 4)))
		{
            // Then check if they have an important status move, which is worth using even in a bad matchup
            if(hasStatusMove)
                return FALSE;

            // 50% chance to stay in regardless
            if (Random() % 2 == 0)
                return FALSE;

            // Switch mon out
			*(gBattleStruct->AI_monToSwitchIntoId + battler) = PARTY_SIZE;
			return TRUE;
		}
	}
	return FALSE;
}

static bool8 ShouldSwitchIfAllBadMoves(u32 battler)
{
    if (AI_DATA->shouldSwitchMon & gBitTable[battler])
    {
        AI_DATA->shouldSwitchMon &= ~(gBitTable[battler]);
        gBattleStruct->AI_monToSwitchIntoId[battler] = AI_DATA->monToSwitchId[battler];
        return TRUE;
    }
    else
    {
        return FALSE;
    }
}

static bool8 ShouldSwitchIfWonderGuard(u32 battler)
{
    u8 opposingPosition;
    u8 opposingBattler;
    s32 i, j;
    s32 firstId;
    s32 lastId; // + 1
    struct Pokemon *party = NULL;
    u16 move;

    if (gBattleTypeFlags & BATTLE_TYPE_DOUBLE)
        return FALSE;

    opposingPosition = BATTLE_OPPOSITE(GetBattlerPosition(battler));

    if (!BattlerHasTrait(GetBattlerAtPosition(opposingPosition), ABILITY_WONDER_GUARD))  /* AI_SWITCH_PREDICTION DUAL_ABILITY_LOGIC */
        return FALSE;

    // Check if Pokemon has a super effective move.
    for (opposingBattler = GetBattlerAtPosition(opposingPosition), i = 0; i < MAX_MON_MOVES; i++)
    {
        move = gBattleMons[battler].moves[i];
        if (move != MOVE_NONE)
        {
            if (AI_GetTypeEffectiveness(move, battler, opposingBattler) >= UQ_4_12(2.0))
                return FALSE;
        }
    }

    // Get party information.
    GetAIPartyIndexes(battler, &firstId, &lastId);

    if (GetBattlerSide(battler) == B_SIDE_PLAYER)
        party = gPlayerParty;
    else
        party = gEnemyParty;

    // Find a Pokemon in the party that has a super effective move.
    for (i = firstId; i < lastId; i++)
    {
        if (!IsValidForBattle(&party[i]))
            continue;
        if (i == gBattlerPartyIndexes[battler])
            continue;
        if (IsAceMon(battler, i))
            continue;

        for (opposingBattler = GetBattlerAtPosition(opposingPosition), j = 0; j < MAX_MON_MOVES; j++)
        {
            move = GetMonData(&party[i], MON_DATA_MOVE1 + j, NULL);  /* AI_SWITCH_PREDICTION MON_DATA_ACCESS */
            if (move != MOVE_NONE)
            {
                if (AI_GetTypeEffectiveness(move, battler, opposingBattler) >= UQ_4_12(2.0) && Random() % 3 < 2)
                {
                    // We found a mon.
                    *(gBattleStruct->AI_monToSwitchIntoId + battler) = i;
                    return TRUE;
                }
            }
        }
    }

    return FALSE; // There is not a single Pokemon in the party that has a super effective move against a mon with Wonder Guard.
}

static bool8 FindMonThatAbsorbsOpponentsMove(u32 battler)
{
    u8 battlerIn1, battlerIn2;
    u8 numAbsorbingAbilities = 0;
    u16 absorbingTypeAbilities[3]; // Array size is maximum number of absorbing abilities for a single type
    s32 firstId;
    s32 lastId; // + 1
    struct Pokemon *party;
    s32 i, j;

    if (HasSuperEffectiveMoveAgainstOpponents(battler, TRUE) && Random() % 3 != 0)
        return FALSE;
    if (gLastLandedMoves[battler] == MOVE_NONE)
        return FALSE;
    if (gLastLandedMoves[battler] == MOVE_UNAVAILABLE)
        return FALSE;
    if (IS_MOVE_STATUS(gLastLandedMoves[battler]))
        return FALSE;

    if (gBattleTypeFlags & BATTLE_TYPE_DOUBLE)
    {
        battlerIn1 = battler;
        if (gAbsentBattlerFlags & gBitTable[GetBattlerAtPosition(BATTLE_PARTNER(GetBattlerPosition(battler)))])
            battlerIn2 = battler;
        else
            battlerIn2 = GetBattlerAtPosition(BATTLE_PARTNER(GetBattlerPosition(battler)));
    }
    else
    {
        battlerIn1 = battler;
        battlerIn2 = battler;
    }

    // Create an array of possible absorb abilities so the AI considers all of them
    if (gBattleMoves[gLastLandedMoves[battler]].type == TYPE_FIRE)
    {
        absorbingTypeAbilities[0] = ABILITY_FLASH_FIRE;
        numAbsorbingAbilities = 1;
    }
    else if (gBattleMoves[gLastLandedMoves[battler]].type == TYPE_WATER)
    {
        absorbingTypeAbilities[0] = ABILITY_WATER_ABSORB;
        absorbingTypeAbilities[1] = ABILITY_STORM_DRAIN;
        absorbingTypeAbilities[2] = ABILITY_DRY_SKIN;
        numAbsorbingAbilities = 3;
    }
    else if (gBattleMoves[gLastLandedMoves[battler]].type == TYPE_ELECTRIC)
    {
        absorbingTypeAbilities[0] = ABILITY_VOLT_ABSORB;
        absorbingTypeAbilities[1] = ABILITY_MOTOR_DRIVE;
        absorbingTypeAbilities[2] = ABILITY_LIGHTNING_ROD;
        numAbsorbingAbilities = 3;
    }
    else if (gBattleMoves[gLastLandedMoves[battler]].type == TYPE_GRASS)
    {
        absorbingTypeAbilities[0] = ABILITY_SAP_SIPPER;
        numAbsorbingAbilities = 1;
    }
    else if (gBattleMoves[gLastLandedMoves[battler]].type == TYPE_GROUND)
    {
        absorbingTypeAbilities[0] = ABILITY_EARTH_EATER;
        numAbsorbingAbilities = 1;
    }
    else
    {
        return FALSE;
    }

    // Check current mon for all absorbing abilities
    for (i = 0; i < numAbsorbingAbilities; i++)
    {
        if (HasTraitWithAbility(battler, AI_DATA->abilities[battler], absorbingTypeAbilities[i]))  /* AI_TRAIT_CHECKS AI_SWITCH_PREDICTION DUAL_ABILITY_LOGIC */
            return FALSE;
    }

    GetAIPartyIndexes(battler, &firstId, &lastId);

    if (GetBattlerSide(battler) == B_SIDE_PLAYER)
        party = gPlayerParty;
    else
        party = gEnemyParty;

    for (i = firstId; i < lastId; i++)
    {
        if (!IsValidForBattle(&party[i]))
            continue;
        if (i == gBattlerPartyIndexes[battlerIn1])
            continue;
        if (i == gBattlerPartyIndexes[battlerIn2])
            continue;
        if (i == *(gBattleStruct->monToSwitchIntoId + battlerIn1))
            continue;
        if (i == *(gBattleStruct->monToSwitchIntoId + battlerIn2))
            continue;
        if (IsAceMon(battler, i))
            continue;

        for (j = 0; j < numAbsorbingAbilities; j++)
        {
            if (PartyHasTrait(&party[i], absorbingTypeAbilities[j]) && (Random() & 1))  /* AI_SWITCH_PREDICTION DUAL_ABILITY_LOGIC */
            {
                // we found a mon.
                *(gBattleStruct->AI_monToSwitchIntoId + battler) = i;
                return TRUE;
            }
        }
    }
    return FALSE;
}

// Kleen | The outgoing battler cannot suppress its replacement. Check
// only known, remaining Gas users. In this ruleset Gas disables the main
// ability and leaves the innate active. Do not edit the live field or
// rerun any switch scripts for a preview.
static u32 PredictEntryTerrain(u32 outgoing, u32 primary, u32 innate)
{
    u32 i;
    u32 terrain = GetEntryTerrain(primary, innate);
    if (!terrain || gBattleStruct->isSkyBattle)
        return 0;
    for (i = 0; i < gBattlersCount; ++i)
        if (i != outgoing && AI_DATA->abilities[i] == ABILITY_NEUTRALIZING_GAS
            && IsBattlerAlive(i) && !(gStatuses3[i] & STATUS3_GASTRO_ACID))
            return GetEntryTerrain(ABILITY_NONE, innate);
    return terrain;
}

// Evaluate the chosen action, not an unused terrain move in the set or
// a cached partnerMove belonging to the other slot. Only AI-controlled
// choices may be read. A switch cancels that slot's earlier move plan.
static bool32 ActionPreventsYawn(u32 user, u32 target)
{
    u32 slot, move;
    if (!IsBattlerAlive(user) || !IsAiBattlerAware(user) || IsCommanding(user))
        return FALSE;
    slot = gBattleStruct->monToSwitchIntoId[user];
    if (user != target && slot < PARTY_SIZE)
    {
        struct Pokemon *mon = &GetBattlerParty(user)[slot];
        if (!IsBattlerGrounded(target) || !IsValidForBattle(mon)
            || PartyBattlerShouldAvoidHazards(user, slot))
            return FALSE;
        return (PredictEntryTerrain(user, GetMonAbility(mon), GetMonData(mon, MON_DATA_ABILITY_2, NULL))
                & (STATUS_FIELD_ELECTRIC_TERRAIN | STATUS_FIELD_MISTY_TERRAIN)) != 0;
    }

    slot = gBattleStruct->aiMoveOrAction[user];
    if (slot >= MAX_MON_MOVES || (AI_DATA->moveLimitations[user] & gBitTable[slot]))
        return FALSE;
    move = GetAIChosenMove(user);
    if (!move || move >= MOVES_COUNT)
        return FALSE;
    // A terrain status move becomes Max Guard. Conversely, an attack
    // can become Max Lightning or Max Starfall and protect the team.
    if (!IsMaxMove(move) && (AI_DATA->shouldDynamax[user] || ShouldUseMaxMove(user, move)))
        move = GetMaxMoveForSelection(user, move);
    if (move == MOVE_UPROAR)
        return B_UPROAR_IGNORE_SOUNDPROOF >= GEN_5 || !BattlerHasTrait(target, ABILITY_SOUNDPROOF);
    return (move == MOVE_MISTY_TERRAIN || move == MOVE_ELECTRIC_TERRAIN
            || move == MOVE_MAX_LIGHTNING || move == MOVE_MAX_STARFALL)
        && !gBattleStruct->isSkyBattle && IsBattlerGrounded(target);
}

static bool8 ShouldSwitchIfGameStatePrompt(u32 battler)
{
    bool8 switchMon = FALSE;
    u16 monAbility = AI_DATA->abilities[battler];
    u16 holdEffect = AI_DATA->holdEffects[battler];
    u8 opposingPosition = BATTLE_OPPOSITE(GetBattlerPosition(battler));
    u8 opposingBattler = GetBattlerAtPosition(opposingPosition);
    s32 moduloChance = 4; //25% Chance Default
    s32 chanceReducer = 1; //No Reduce default. Increase to reduce

    if (AnyStatIsRaised(battler))
        chanceReducer = 5; // Reduce switchout probability by factor of 5 if setup

    //Perish Song
    if (gStatuses3[battler] & STATUS3_PERISH_SONG
        && gDisableStructs[battler].perishSongTimer == 0
        && !HasTraitWithAbility(battler, monAbility, ABILITY_SOUNDPROOF))  /* AI_SWITCH_PREDICTION DUAL_ABILITY_LOGIC */
        switchMon = TRUE;

    if (AI_THINKING_STRUCT->aiFlags & AI_FLAG_SMART_SWITCHING)
    {
        //Yawn
        if (gStatuses3[battler] & STATUS3_YAWN
            && AI_CanSleep(battler, monAbility)
            && gBattleMons[battler].hp > gBattleMons[battler].maxHP / 3)
        {
            switchMon = TRUE;

            if (ActionPreventsYawn(battler, battler)
                || (IsDoubleBattle() && ActionPreventsYawn(BATTLE_PARTNER(battler), battler)))
                switchMon = FALSE;

            //Check if Active Pokemon can KO opponent instead of switching
            //Will still fall asleep, but take out opposing Pokemon first
            if (AiExpectsToFaintPlayer(battler))
                switchMon = FALSE;

            //Checks to see if active Pokemon can do something against sleep
            if ((HasTraitWithAbility(battler, monAbility, ABILITY_NATURAL_CURE)
                || HasTraitWithAbility(battler, monAbility, ABILITY_SHED_SKIN)
                || HasTraitWithAbility(battler, monAbility, ABILITY_EARLY_BIRD))
                || holdEffect == HOLD_EFFECT_CURE_SLP || holdEffect == HOLD_EFFECT_CURE_STATUS
                || HasMove(battler, MOVE_SLEEP_TALK)
                || (HasMove(battler, MOVE_SNORE) && AI_GetTypeEffectiveness(MOVE_SNORE, battler, opposingBattler) >= UQ_4_12(1.0))
                )
                switchMon = FALSE;

            //Check if Active Pokemon evasion boosted and might be able to dodge until awake
            if (gBattleMons[battler].statStages[STAT_EVASION] > (DEFAULT_STAT_STAGE + 3)
                && !HasTraitWithAbility(opposingBattler, AI_DATA->abilities[opposingBattler], ABILITY_UNAWARE)  /* AI_TRAIT_CHECKS AI_SWITCH_PREDICTION DUAL_ABILITY_LOGIC */
                && !HasTraitWithAbility(opposingBattler, AI_DATA->abilities[opposingBattler], ABILITY_KEEN_EYE)
                && !HasTraitWithAbility(opposingBattler, AI_DATA->abilities[opposingBattler], ABILITY_MINDS_EYE)
                && (B_ILLUMINATE_EFFECT >= GEN_9 && !HasTraitWithAbility(opposingBattler, AI_DATA->abilities[opposingBattler], ABILITY_ILLUMINATE))
                && !(gBattleMons[battler].status2 & STATUS2_FORESIGHT)
                && !(gStatuses3[battler] & STATUS3_MIRACLE_EYED))
                switchMon = FALSE;

        }

        //Secondary Damage
        if (!HasTraitWithAbility(battler, monAbility, ABILITY_MAGIC_GUARD)
            && !AiExpectsToFaintPlayer(battler))
        {
            //Toxic
            moduloChance = 2; //50%
            if (((gBattleMons[battler].status1 & STATUS1_TOXIC_COUNTER) >= STATUS1_TOXIC_TURN(2))
                && gBattleMons[battler].hp >= (gBattleMons[battler].maxHP / 3)
                && (Random() % (moduloChance*chanceReducer)) == 0)
                switchMon = TRUE;

            //Cursed
            moduloChance = 2; //50%
            if (gBattleMons[battler].status2 & STATUS2_CURSED
                && (Random() % (moduloChance*chanceReducer)) == 0)
                switchMon = TRUE;

            //Nightmare
            moduloChance = 3; //33.3%
            if (gBattleMons[battler].status2 & STATUS2_NIGHTMARE
                && (Random() % (moduloChance*chanceReducer)) == 0)
                switchMon = TRUE;

            //Leech Seed
            moduloChance = 4; //25%
            if (gStatuses3[battler] & STATUS3_LEECHSEED
                && (Random() % (moduloChance*chanceReducer)) == 0)
                switchMon = TRUE;
        }

        //Infatuation
        if (gBattleMons[battler].status2 & STATUS2_INFATUATION
            && !AiExpectsToFaintPlayer(battler))
            switchMon = TRUE;

        //Todo
        //Pass Wish Heal

        //Semi-Invulnerable
        if (gStatuses3[opposingBattler] & STATUS3_SEMI_INVULNERABLE)
        {
            if (FindMonThatAbsorbsOpponentsMove(battler)) //If find absorber default to switch
                switchMon = TRUE;
            if (!AI_OpponentCanFaintAiWithMod(battler, 0)
                && AnyStatIsRaised(battler))
                switchMon = FALSE;
            if (AiExpectsToFaintPlayer(battler)
                && !AI_STRIKES_FIRST(battler, opposingBattler, 0)
                && !AI_OpponentCanFaintAiWithMod(battler, 0))
                switchMon = FALSE;
        }
    }

    if (switchMon)
    {
        *(gBattleStruct->AI_monToSwitchIntoId + battler) = PARTY_SIZE;
        return TRUE;
    }
    else
    {
        return FALSE;
    }
}

// Kleen | Only Palafin in Zero Form gains anything from leaving. A
// transformed copy cannot keep the form change, and leaving during
// Dynamax would spend the rest of its turns. Zero to Hero itself works
// through Neutralizing Gas, unlike Natural Cure and Regenerator.
enum ZeroToHeroPlan AI_GetZeroToHeroPlan(u32 battler, u32 target, u32 slot)
{
    s32 first, last, reserve;
    u32 partner = BATTLE_PARTNER(battler);

    if (gBattleMons[battler].species != SPECIES_PALAFIN_ZERO
        || (gBattleMons[battler].status2 & STATUS2_TRANSFORMED)
        || !BattlerHasTrait(battler, ABILITY_ZERO_TO_HERO)
        || IsDynamaxed(battler) || AI_DATA->shouldDynamax[battler])
        return AI_HERO_NONE;

    // Never invent a replacement. A partner can reserve the same slot
    // between scoring and action selection. Check both entries for lethal
    // hazards, including Palafin's eventual return in Hero Form.
    reserve = AI_GetPlannedSwitch(battler);
    GetAIPartyIndexes(battler, &first, &last);
    if (reserve < first || reserve >= last || reserve == gBattlerPartyIndexes[battler]
        || !IsValidForBattle(&GetBattlerParty(battler)[reserve])
        || (IsDoubleBattle() && IsBattlerAlive(partner)
            && (reserve == gBattlerPartyIndexes[partner] || reserve == gBattleStruct->monToSwitchIntoId[partner]))
        || PartyBattlerShouldAvoidHazards(battler, reserve)
        || GetSwitchinHazardsDamage(battler, &gBattleMons[battler]) >= gBattleMons[battler].hp)
        return AI_HERO_NONE;

    // Prefer a usable hit-and-run move if the ordinary AI estimates it
    // can connect before a knockout. Never inspect a player's selection.
    if (slot < MAX_MON_MOVES && target < gBattlersCount && IsBattlerAlive(target)
        && GetBattlerSide(battler) != GetBattlerSide(target)
        && gBattleMons[battler].moves[slot] < MOVES_COUNT
        && gBattleMoves[gBattleMons[battler].moves[slot]].effect == EFFECT_HIT_ESCAPE
        && AI_DATA->simulatedDmg[battler][target][slot] > 0
        && (!CanTargetFaintAi(target, battler)
            || AI_WhoStrikesFirst(battler, target, gBattleMons[battler].moves[slot]) == AI_IS_FASTER))
        return AI_HERO_PIVOT;
    return AI_HERO_SWITCH;
}

static bool8 ShouldSwitchIfAbilityBenefit(u32 battler)
{
    s32 moduloChance = 4; //25% Chance Default
    s32 chanceReducer = 1; //No Reduce default. Increase to reduce

    if (AnyStatIsRaised(battler))
        chanceReducer = 5; // Reduce switchout probability by factor of 5 if setup

    //Check if ability is blocked
    if (gStatuses3[battler] & STATUS3_GASTRO_ACID
        ||IsNeutralizingGasOnField())
        return FALSE;

    if (gBattleMons[battler].status1 & STATUS1_ANY)
    {
        if (!BattlerHasTrait(battler, ABILITY_NATURAL_CURE))  /* AI_SWITCH_PREDICTION DUAL_ABILITY_LOGIC */
            return FALSE;
        if (!(gBattleMons[battler].status1 & (STATUS1_SLEEP | STATUS1_FREEZE | STATUS1_TOXIC_POISON))
            && (gBattleMons[battler].hp < gBattleMons[battler].maxHP / 2 || Random() % (moduloChance * chanceReducer)))
            return FALSE;
    }
    else if (!BattlerHasTrait(battler, ABILITY_REGENERATOR)
             || gBattleMons[battler].hp > (gBattleMons[battler].maxHP * 2) / 3
             || Random() % (2 * chanceReducer))
        return FALSE;

    if (AI_GetPlannedSwitch(battler) == PARTY_SIZE)  /* AI_SWITCH_PREDICTION */
        return FALSE;
    *(gBattleStruct->AI_monToSwitchIntoId + battler) = PARTY_SIZE;

    return TRUE;
}

static bool8 HasSuperEffectiveMoveAgainstOpponents(u32 battler, bool8 noRng)
{
    u8 opposingPosition;
    u8 opposingBattler;
    s32 i;
    u16 move;

    opposingPosition = BATTLE_OPPOSITE(GetBattlerPosition(battler));
    opposingBattler = GetBattlerAtPosition(opposingPosition);

    if (!(gAbsentBattlerFlags & gBitTable[opposingBattler]))
    {
        for (i = 0; i < MAX_MON_MOVES; i++)
        {
            move = gBattleMons[battler].moves[i];
            if (move == MOVE_NONE)
                continue;

            if (AI_GetTypeEffectiveness(move, battler, opposingBattler) >= UQ_4_12(2.0))
            {
                if (noRng)
                    return TRUE;
                if (Random() % 10 != 0)
                    return TRUE;
            }
        }
    }
    if (!(gBattleTypeFlags & BATTLE_TYPE_DOUBLE))
        return FALSE;

    opposingBattler = GetBattlerAtPosition(BATTLE_PARTNER(opposingPosition));

    if (!(gAbsentBattlerFlags & gBitTable[opposingBattler]))
    {
        for (i = 0; i < MAX_MON_MOVES; i++)
        {
            move = gBattleMons[battler].moves[i];
            if (move == MOVE_NONE)
                continue;

            if (AI_GetTypeEffectiveness(move, battler, opposingBattler) >= UQ_4_12(2.0))
            {
                if (noRng)
                    return TRUE;
                if (Random() % 10 != 0)
                    return TRUE;
            }
        }
    }

    return FALSE;
}

static bool8 AreStatsRaised(u32 battler)
{
    u8 buffedStatsValue = 0;
    s32 i;

    for (i = 0; i < NUM_BATTLE_STATS; i++)
    {
        if (gBattleMons[battler].statStages[i] > DEFAULT_STAT_STAGE)
            buffedStatsValue += gBattleMons[battler].statStages[i] - DEFAULT_STAT_STAGE;
    }

    return (buffedStatsValue > 3);
}

static bool8 FindMonWithFlagsAndSuperEffective(u32 battler, u16 flags, u8 moduloPercent)
{
    u8 battlerIn1, battlerIn2;
    s32 firstId;
    s32 lastId; // + 1
    struct Pokemon *party;
    s32 i, j;
    u16 move;

    if (gLastLandedMoves[battler] == MOVE_NONE)
        return FALSE;
    if (gLastLandedMoves[battler] == MOVE_UNAVAILABLE)
        return FALSE;
    if (gLastHitBy[battler] == 0xFF)
        return FALSE;
    if (IS_MOVE_STATUS(gLastLandedMoves[battler]))
        return FALSE;

    if (gBattleTypeFlags & BATTLE_TYPE_DOUBLE)
    {
        battlerIn1 = battler;
        if (gAbsentBattlerFlags & gBitTable[GetBattlerAtPosition(BATTLE_PARTNER(GetBattlerPosition(battler)))])
            battlerIn2 = battler;
        else
            battlerIn2 = GetBattlerAtPosition(BATTLE_PARTNER(GetBattlerPosition(battler)));
    }
    else
    {
        battlerIn1 = battler;
        battlerIn2 = battler;
    }

    GetAIPartyIndexes(battler, &firstId, &lastId);

    if (GetBattlerSide(battler) == B_SIDE_PLAYER)
        party = gPlayerParty;
    else
        party = gEnemyParty;

    for (i = firstId; i < lastId; i++)
    {
        u16 species, monAbility;

        if (!IsValidForBattle(&party[i]))
            continue;
        if (i == gBattlerPartyIndexes[battlerIn1])
            continue;
        if (i == gBattlerPartyIndexes[battlerIn2])
            continue;
        if (i == *(gBattleStruct->monToSwitchIntoId + battlerIn1))
            continue;
        if (i == *(gBattleStruct->monToSwitchIntoId + battlerIn2))
            continue;
        if (IsAceMon(battler, i))
            continue;

        species = GetMonData(&party[i], MON_DATA_SPECIES_OR_EGG, NULL);  /* AI_SWITCH_PREDICTION MON_DATA_ACCESS */
        monAbility = GetMonAbility(&party[i]);
        CalcPartyMonTypeEffectivenessMultiplier(gLastLandedMoves[battler], species, monAbility);
        if (gMoveResultFlags & flags)
        {
            battlerIn1 = gLastHitBy[battler];

            for (j = 0; j < MAX_MON_MOVES; j++)
            {
                move = GetMonData(&party[i], MON_DATA_MOVE1 + j, NULL);
                if (move == 0)
                    continue;

                if (AI_GetTypeEffectiveness(move, battler, battlerIn1) >= UQ_4_12(2.0) && Random() % moduloPercent == 0)
                {
                    *(gBattleStruct->AI_monToSwitchIntoId + battler) = i;
                    return TRUE;
                }
            }
        }
    }

    return FALSE;
}

// Kleen | Entry hazards, weather and passive damage use the defensive
// type. Leave the base types intact for Tera STAB in attack calculations.
static void ApplySwitchinTeraType(u32 battler, u32 index, struct BattlePokemon *mon)
{
    if (gBattleStruct->tera.isTerastallized[GetBattlerSide(battler)] & gBitTable[index])
    {
        u32 type = GetMonData(&GetBattlerParty(battler)[index], MON_DATA_TERA_TYPE, NULL);
        if (type != TYPE_STELLAR)
            mon->type1 = mon->type2 = type;
    }
}

static bool32 CanMonSurviveHazardSwitchin(u32 battler)
{
    u32 battlerIn1, battlerIn2;
    u32 hazardDamage = 0, battlerHp = gBattleMons[battler].hp;
    u32 ability = GetBattlerAbility(battler), aiMove;
    s32 firstId, lastId, i, j;
    struct Pokemon *party;

    if (HasTraitWithAbility(battler, ability, ABILITY_REGENERATOR))  /* AI_SWITCH_PREDICTION DUAL_ABILITY_LOGIC */
        battlerHp = min(gBattleMons[battler].maxHP, battlerHp + gBattleMons[battler].maxHP / 3);

    struct BattlePokemon returning = gBattleMons[battler];
    ApplySwitchinTeraType(battler, gBattlerPartyIndexes[battler], &returning);
    hazardDamage = GetSwitchinHazardsDamage(battler, &returning);

    // Battler will faint to hazards, check to see if another mon can clear them
    if (hazardDamage >= battlerHp)
    {
        if (gBattleTypeFlags & BATTLE_TYPE_DOUBLE)
        {
            battlerIn1 = battler;
            if (gAbsentBattlerFlags & gBitTable[GetBattlerAtPosition(BATTLE_PARTNER(GetBattlerPosition(battler)))])
                battlerIn2 = battler;
            else
                battlerIn2 = GetBattlerAtPosition(BATTLE_PARTNER(GetBattlerPosition(battler)));
        }
        else
        {
            battlerIn1 = battler;
            battlerIn2 = battler;
        }

        GetAIPartyIndexes(battler, &firstId, &lastId);
        party = GetBattlerParty(battler);

        for (i = firstId; i < lastId; i++)
        {
            if (!IsValidForBattle(&party[i]))
                continue;
            if (i == gBattlerPartyIndexes[battlerIn1])
                continue;
            if (i == gBattlerPartyIndexes[battlerIn2])
                continue;
            if (i == *(gBattleStruct->monToSwitchIntoId + battlerIn1))
                continue;
            if (i == *(gBattleStruct->monToSwitchIntoId + battlerIn2))
                continue;
            if (IsAceMon(battler, i))
                continue;

            for (j = 0; j < MAX_MON_MOVES; j++)
            {
                aiMove = GetMonData(&party[i], MON_DATA_MOVE1 + j, NULL);
                if (aiMove == MOVE_RAPID_SPIN || aiMove == MOVE_DEFOG || aiMove == MOVE_MORTAL_SPIN || aiMove == MOVE_TIDY_UP)
                {
                    // Have a mon that can clear the hazards, so switching out is okay
                    return TRUE;
                }
            }
        }
        // Faints to hazards and party can't clear them, don't switch out
        return FALSE;
    }
    return TRUE;
}

static bool32 ShouldSwitchIfEncored(u32 battler)
{
    // Only use this if AI_FLAG_SMART_SWITCHING is set for the trainer
    if (!(AI_THINKING_STRUCT->aiFlags & AI_FLAG_SMART_SWITCHING))
        return FALSE;

    // If not Encored or if no good switchin, don't switch
    if (gDisableStructs[battler].encoredMove == MOVE_NONE || AI_GetPlannedSwitch(battler) == PARTY_SIZE)
        return FALSE;

    // Otherwise 50% chance to switch out
    if (Random() & 1)
    {
        *(gBattleStruct->AI_monToSwitchIntoId + battler) = PARTY_SIZE;
        return TRUE;
    }

    return FALSE;
}

// AI should switch if it's become setup fodder and has something better to switch to
static bool8 AreAttackingStatsLowered(u32 battler)
{
    s8 attackingStage = gBattleMons[battler].statStages[STAT_ATK];
    s8 spAttackingStage = gBattleMons[battler].statStages[STAT_SPATK];

    // Only use this if AI_FLAG_SMART_SWITCHING is set for the trainer
    if (!(AI_THINKING_STRUCT->aiFlags & AI_FLAG_SMART_SWITCHING))
        return FALSE;

    // Physical attacker
    if (gBattleMons[battler].attack > gBattleMons[battler].spAttack)
    {
        // Don't switch if attack isn't below -1
        if (attackingStage > DEFAULT_STAT_STAGE - 2)
            return FALSE;
        // 50% chance if attack at -2 and have a good candidate mon
        else if (attackingStage == DEFAULT_STAT_STAGE - 2)
        {
            if (AI_GetPlannedSwitch(battler) != PARTY_SIZE && (Random() & 1))
            {
                *(gBattleStruct->AI_monToSwitchIntoId + battler) = PARTY_SIZE;
                return TRUE;
            }
        }
        // If at -3 or worse, switch out regardless
        else if (attackingStage < DEFAULT_STAT_STAGE - 2)
        {
            *(gBattleStruct->AI_monToSwitchIntoId + battler) = PARTY_SIZE;
            return TRUE;
        }
    }

    // Special attacker
    else
    {
        // Don't switch if attack isn't below -1
        if (spAttackingStage > DEFAULT_STAT_STAGE - 2)
            return FALSE;
        // 50% chance if attack at -2 and have a good candidate mon
        else if (spAttackingStage == DEFAULT_STAT_STAGE - 2)
        {
            if (AI_GetPlannedSwitch(battler) != PARTY_SIZE && (Random() & 1))
            {
                *(gBattleStruct->AI_monToSwitchIntoId + battler) = PARTY_SIZE;
                return TRUE;
            }
        }
        // If at -3 or worse, switch out regardless
        else if (spAttackingStage < DEFAULT_STAT_STAGE - 2)
        {
            *(gBattleStruct->AI_monToSwitchIntoId + battler) = PARTY_SIZE;
            return TRUE;
        }
    }
    return FALSE;
}

static bool32 ShouldSwitch(u32 battler)
{
    u8 battlerIn1, battlerIn2;
    s32 firstId;
    s32 lastId; // + 1
    struct Pokemon *party;
    s32 i;
    s32 availableToSwitch;
    bool32 hasAceMon = FALSE;

    if (IsCommanderActive(battler))
        return FALSE;
    if (gBattleMons[battler].status2 & (STATUS2_WRAPPED | STATUS2_ESCAPE_PREVENTION))
        return FALSE;
    if (gStatuses3[battler] & STATUS3_ROOTED)
        return FALSE;
    if (IsAbilityPreventingEscape(battler))
        return FALSE;
    if (gBattleTypeFlags & BATTLE_TYPE_ARENA)
        return FALSE;

    availableToSwitch = 0;

    if (gBattleTypeFlags & BATTLE_TYPE_DOUBLE)
    {
        battlerIn1 = battler;
        if (gAbsentBattlerFlags & gBitTable[GetBattlerAtPosition(BATTLE_PARTNER(GetBattlerPosition(battler)))])
            battlerIn2 = battler;
        else
            battlerIn2 = GetBattlerAtPosition(BATTLE_PARTNER(GetBattlerPosition(battler)));
    }
    else
    {
        battlerIn1 = battler;
        battlerIn2 = battler;
    }

    GetAIPartyIndexes(battler, &firstId, &lastId);

    if (GetBattlerSide(battler) == B_SIDE_PLAYER)
        party = gPlayerParty;
    else
        party = gEnemyParty;

    for (i = firstId; i < lastId; i++)
    {
        if (!IsValidForBattle(&party[i]))
            continue;
        if (i == gBattlerPartyIndexes[battlerIn1])
            continue;
        if (i == gBattlerPartyIndexes[battlerIn2])
            continue;
        if (i == *(gBattleStruct->monToSwitchIntoId + battlerIn1))
            continue;
        if (i == *(gBattleStruct->monToSwitchIntoId + battlerIn2))
            continue;
        if (IsAceMon(battler, i))
        {
            hasAceMon = TRUE;
            continue;
        }

        availableToSwitch++;
    }

    if (availableToSwitch == 0)
    {
        if (hasAceMon) // If the ace mon is the only available mon, use it
            availableToSwitch++;
        else
            return FALSE;
    }

    //NOTE: The sequence of the below functions matter! Do not change unless you have carefully considered the outcome.
    //Since the order is sequencial, and some of these functions prompt switch to specific party members.

    //These Functions can prompt switch to specific party members
    if (ShouldSwitchIfWonderGuard(battler))
        return TRUE;
    if (ShouldSwitchIfGameStatePrompt(battler))
        return TRUE;
    if (FindMonThatAbsorbsOpponentsMove(battler))
        return TRUE;

    //These Functions can prompt switch to generic pary members
    if ((AI_THINKING_STRUCT->aiFlags & AI_FLAG_SMART_SWITCHING) && (CanMonSurviveHazardSwitchin(battler) == FALSE))
        return FALSE;
    if (ShouldSwitchIfAllBadMoves(battler))
        return TRUE;
    // A selected Flip Turn already brings Palafin back to the bench.
    // Otherwise use the same reserve the trainer has already evaluated.
    if (gBattleMons[battler].species == SPECIES_PALAFIN_ZERO)
    {
        enum ZeroToHeroPlan plan = AI_GetZeroToHeroPlan(battler, gBattleStruct->aiChosenTarget[battler],
                                                       gBattleStruct->aiMoveOrAction[battler]);
        if (plan == AI_HERO_PIVOT)
            return FALSE;
        if (plan == AI_HERO_SWITCH)
        {
            gBattleStruct->AI_monToSwitchIntoId[battler] = AI_GetPlannedSwitch(battler);
            return TRUE;
        }
    }
    if (ShouldSwitchIfAbilityBenefit(battler))
        return TRUE;
    if (HasBadOdds(battler))
        return TRUE;
    if (ShouldSwitchIfEncored(battler))
        return TRUE;
    if (AreAttackingStatsLowered(battler))
        return TRUE;

    //Removing switch capabilites under specific conditions
    //These Functions prevent the "FindMonWithFlagsAndSuperEffective" from getting out of hand.
    if (HasSuperEffectiveMoveAgainstOpponents(battler, FALSE))
        return FALSE;
    if (AreStatsRaised(battler))
        return FALSE;

    //Default Function
    //Can prompt switch if AI has a pokemon in party that resists current opponent & has super effective move
    if (FindMonWithFlagsAndSuperEffective(battler, MOVE_RESULT_DOESNT_AFFECT_FOE, 2)
        || FindMonWithFlagsAndSuperEffective(battler, MOVE_RESULT_NOT_VERY_EFFECTIVE, 3))
        return TRUE;

    return FALSE;
}

// Kleen | Scoring Baton Pass and pivot moves may ask the switch
// heuristics for a candidate. Do not spend a pending forced choice or
// leave a reservation behind if the AI goes on to play another move.
bool32 AI_PreviewSwitch(u32 battler, u32 *candidate)
{
    u32 pending = AI_DATA->shouldSwitchMon;
    u32 reserved = gBattleStruct->AI_monToSwitchIntoId[battler];
    bool32 wantsSwitch = ShouldSwitch(battler);

    if (candidate != NULL)
    {
        u32 slot = gBattleStruct->AI_monToSwitchIntoId[battler];
        *candidate = wantsSwitch && slot < PARTY_SIZE ? slot : AI_GetPlannedSwitch(battler);
    }
    gBattleStruct->AI_monToSwitchIntoId[battler] = reserved;
    AI_DATA->shouldSwitchMon = pending;
    return wantsSwitch;
}

static void AI_TrySwitchOrUseItemFromHistory(u32 battler);

void AI_TrySwitchOrUseItem(u32 battler)
{
    // Keep every early return in the decision helper inside the same
    // observation boundary as move scoring, including replacement after KO.
    struct AiTurnView view;
    AI_BeginTurnView(&view);
    AI_TrySwitchOrUseItemFromHistory(battler);
    AI_EndTurnView(&view);
}

// A partner can reserve a slot after scoring. Recheck the requested
// switch before sending it, including this trainer's half in a multi
// battle. Skip lethal entry damage for voluntary switches and save an
// ace unless it is the only safe choice. Forced replacements after a
// knockout are handled separately by the controller.
static u32 ResolveSwitchSlot(u32 battler)
{
    s32 first, last, i;
    u32 partner = IsDoubleBattle() ? BATTLE_PARTNER(battler) : battler;
    u32 preferred = gBattleStruct->AI_monToSwitchIntoId[battler];
    u32 fallback = PARTY_SIZE, ace = PARTY_SIZE;
    struct Pokemon *party = GetBattlerParty(battler);

    if (preferred >= PARTY_SIZE)
        preferred = AI_GetPlannedSwitch(battler);
    GetAIPartyIndexes(battler, &first, &last);
    for (i = last - 1; i >= first; --i)
    {
        if (i == gBattlerPartyIndexes[battler] || i == gBattleStruct->monToSwitchIntoId[battler]
            || (IsBattlerAlive(partner) && (i == gBattlerPartyIndexes[partner] || i == gBattleStruct->monToSwitchIntoId[partner]))
            || !IsValidForBattle(&party[i]) || PartyBattlerShouldAvoidHazards(battler, i))
            continue;
        if (IsAceMon(battler, i))
            ace = i;
        else if (i == preferred)
            return i;
        else if (fallback == PARTY_SIZE)
            fallback = i;
    }
    return fallback != PARTY_SIZE ? fallback : ace;
}

static void AI_TrySwitchOrUseItemFromHistory(u32 battler)
{
    if (gBattleTypeFlags & BATTLE_TYPE_TRAINER)
    {
        if (ShouldSwitch(battler))
        {
            // This is the only place where a switch decision commits.
            // A preview never writes the controller buffer or sends a link packet.
            u32 slot = ResolveSwitchSlot(battler);
            gBattleStruct->AI_monToSwitchIntoId[battler] = slot;
            if (slot < PARTY_SIZE)
            {
                gBattleStruct->monToSwitchIntoId[battler] = slot;
                BtlController_EmitTwoReturnValues(battler, BUFFER_B, B_ACTION_SWITCH, 0);
                return;
            }
        }
        if (ShouldUseItem(battler))
            return;
    }

    BtlController_EmitTwoReturnValues(battler, BUFFER_B, B_ACTION_USE_MOVE, BATTLE_OPPOSITE(battler) << 8);
}

// Kleen | Both switch strategies build a mask of eligible Baton Pass
// users. Sample that set directly. Rolling a random party index could
// previously return the active Pokémon, a fainted slot or even an egg.
static u32 GetRandomSwitchinWithBatonPass(u32 aliveCount, u32 bits)
{
    u8 eligible[PARTY_SIZE];
    u32 i, count = 0;

    if (!bits || aliveCount < 2 || (aliveCount > 2 && Random() % 3 != 0))
        return PARTY_SIZE;
    for (i = 0; i < PARTY_SIZE; ++i)
        if (bits & gBitTable[i])
            eligible[count++] = i;
    return count ? eligible[Random() % count] : PARTY_SIZE;
}

static u32 GetBestMonBatonPass(struct Pokemon *party, int firstId, int lastId, u8 invalidMons, int aliveCount)
{
    int i, j, bits = 0;

    for (i = firstId; i < lastId; i++)
    {
        if (invalidMons & gBitTable[i])
            continue;

        for (j = 0; j < MAX_MON_MOVES; j++)
        {
            if (GetMonData(&party[i], MON_DATA_MOVE1 + j, NULL) == MOVE_BATON_PASS)
            {
                bits |= gBitTable[i];
                break;
            }
        }
    }

    return GetRandomSwitchinWithBatonPass(aliveCount, bits);
}

static u32 GetBestMonTypeMatchup(struct Pokemon *party, int firstId, int lastId, u8 invalidMons, u32 battler, u32 opposingBattler)
{
    int i, bits = 0;

    while (bits != 0x3F) // All mons were checked.
    {
        uq4_12_t bestResist = UQ_4_12(1.0);
        int bestMonId = PARTY_SIZE;
        // Find the mon whose type is the most suitable defensively.
        for (i = firstId; i < lastId; i++)
        {
            if (!(gBitTable[i] & invalidMons) && !(gBitTable[i] & bits))
            {
                uq4_12_t typeEffectiveness = UQ_4_12(1.0);

                u8 atkType1 = gBattleMons[opposingBattler].type1;
                u8 atkType2 = gBattleMons[opposingBattler].type2;
                u8 defType1 = GetMonData(&party[i], MON_DATA_TYPE1, NULL);  /* AI_SWITCH_PREDICTION MON_DATA_ACCESS */
                u8 defType2 = GetMonData(&party[i], MON_DATA_TYPE2, NULL);

                typeEffectiveness = uq4_12_multiply(typeEffectiveness, (GetTypeModifier(atkType1, defType1)));
                if (atkType2 != atkType1)
                    typeEffectiveness = uq4_12_multiply(typeEffectiveness, (GetTypeModifier(atkType2, defType1)));
                if (defType2 != defType1)
                {
                    typeEffectiveness = uq4_12_multiply(typeEffectiveness, (GetTypeModifier(atkType1, defType2)));
                    if (atkType2 != atkType1)
                        typeEffectiveness = uq4_12_multiply(typeEffectiveness, (GetTypeModifier(atkType2, defType2)));
                }
                if (typeEffectiveness < bestResist)
                {
                    bestResist = typeEffectiveness;
                    bestMonId = i;
                }
            }
        }

        // Ok, we know the mon has the right typing but does it have at least one super effective move?
        if (bestMonId != PARTY_SIZE)
        {
            for (i = 0; i < MAX_MON_MOVES; i++)
            {
                u32 move = GetMonData(&party[bestMonId], MON_DATA_MOVE1 + i, NULL);  /* AI_SWITCH_PREDICTION MON_DATA_ACCESS */
                if (move != MOVE_NONE && AI_GetTypeEffectiveness(move, battler, opposingBattler) >= UQ_4_12(2.0))
                    break;
            }

            if (i != MAX_MON_MOVES)
                return bestMonId; // Has both the typing and at least one super effective move.

            bits |= gBitTable[bestMonId]; // Sorry buddy, we want something better.
        }
        else
        {
            bits = 0x3F; // No viable mon to switch.
        }
    }

    return PARTY_SIZE;
}

static u32 GetBestMonDmg(struct Pokemon *party, int firstId, int lastId, u8 invalidMons, u32 battler, u32 opposingBattler)
{
    int i, j;
    int dmg, bestDmg = 0;
    int bestMonId = PARTY_SIZE;
    u32 aiMove;

    gMoveResultFlags = 0;
    // If we couldn't find the best mon in terms of typing, find the one that deals most damage.
    for (i = firstId; i < lastId; i++)
    {
        if (gBitTable[i] & invalidMons)
            continue;
        InitializeSwitchinCandidate(&party[i]);
        for (j = 0; j < MAX_MON_MOVES; j++)
        {
            aiMove = AI_DATA->switchinCandidate.battleMon.moves[j];
            if (aiMove != MOVE_NONE && gBattleMoves[aiMove].power != 0)
            {
                aiMove = GetMonData(&party[i], MON_DATA_MOVE1 + j, NULL);  /* AI_SWITCH_PREDICTION MON_DATA_ACCESS */
                dmg = AI_CalcPartyMonDamage(aiMove, battler, opposingBattler, i, TRUE);
                if (bestDmg < dmg)
                {
                    bestDmg = dmg;
                    bestMonId = i;
                }
            }
        }
    }

    return bestMonId;
}

static bool32 CandidateHasType(const struct BattlePokemon *mon, u32 type)
{
    return mon->type1 == type || mon->type2 == type;
}

static u16 CandidateItem(const struct BattlePokemon *mon)
{
    if ((gFieldStatuses & STATUS_FIELD_MAGIC_ROOM) || CandidateHasTrait(mon, ABILITY_KLUTZ))  /* AI_SWITCH_PREDICTION DUAL_ABILITY_LOGIC */
        return ITEM_NONE;
    return mon->item;
}

static bool32 IsMonGrounded(const struct BattlePokemon *mon)
{
    u32 effect = gItems[CandidateItem(mon)].holdEffect;
    if (effect == HOLD_EFFECT_IRON_BALL || (gFieldStatuses & STATUS_FIELD_GRAVITY))
        return TRUE;
    return !CandidateHasType(mon, TYPE_FLYING) && !CandidateHasTrait(mon, ABILITY_LEVITATE) && !CandidateHasTrait(mon, ABILITY_EELEVATE)  /* AI_SWITCH_PREDICTION EELEVATE_EFFECT DUAL_ABILITY_LOGIC */
        && effect != HOLD_EFFECT_AIR_BALLOON;  /* AI_SWITCH_PREDICTION HIT_ITEM_TRIGGERS */
}

// Entry damage only. Poison from Toxic Spikes starts at the end of the turn.  [AI_SWITCH_PREDICTION HAZARD_OWNERSHIP]
static u32 GetSwitchinHazardsDamage(u32 battler, struct BattlePokemon *mon)  /* AI_SWITCH_PREDICTION */
{
    u32 side = GetBattlerSide(battler), flags = gSideStatuses[side], damage = 0;
    if (CandidateHasTrait(mon, ABILITY_MAGIC_GUARD) || CandidateItem(mon) == ITEM_HEAVY_DUTY_BOOTS)
        return 0;
    if (flags & SIDE_STATUS_STEALTH_ROCK)
        damage += GetStealthHazardDamageByTypesAndHP(gBattleMoves[MOVE_STEALTH_ROCK].type, mon->type1, mon->type2, mon->maxHP);
    if (flags & SIDE_STATUS_STEELSURGE)
        damage += GetStealthHazardDamageByTypesAndHP(gBattleMoves[MOVE_G_MAX_STEELSURGE].type, mon->type1, mon->type2, mon->maxHP);
    if ((flags & SIDE_STATUS_SPIKES) && IsMonGrounded(mon))
        damage += max(1, mon->maxHP / ((5 - gSideTimers[side].spikesAmount) * 2));
    return damage;
}

// Kleen | A pivot and a manual switch must agree on lethal entry damage.
bool32 PartyBattlerShouldAvoidHazards(u32 battler, u32 index)
{
    struct BattlePokemon incoming = {0};
    if (index >= PARTY_SIZE || !(gSideStatuses[GetBattlerSide(battler)]
        & (SIDE_STATUS_SPIKES | SIDE_STATUS_STEALTH_ROCK | SIDE_STATUS_STEELSURGE)))
        return FALSE;
    PokemonToBattleMon(&GetBattlerParty(battler)[index], &incoming);
    ApplySwitchinTeraType(battler, index, &incoming);
    return GetSwitchinHazardsDamage(battler, &incoming) >= incoming.hp;
}

static u32 SwitchinStatus(u32 battler, const struct BattlePokemon *mon)
{
    u32 side = GetBattlerSide(battler);
    u32 effect = gItems[CandidateItem(mon)].holdEffect;
    u32 partner = BATTLE_PARTNER(battler);
    if (mon->status1 || !(gSideStatuses[side] & SIDE_STATUS_TOXIC_SPIKES)
        || (gSideStatuses[side] & SIDE_STATUS_SAFEGUARD) || !IsMonGrounded(mon)
        || (gFieldStatuses & STATUS_FIELD_MISTY_TERRAIN)
        || CandidateHasType(mon, TYPE_POISON) || CandidateHasType(mon, TYPE_STEEL)
        || CandidateHasTrait(mon, ABILITY_IMMUNITY) || CandidateHasTrait(mon, ABILITY_COMATOSE)  /* AI_SWITCH_PREDICTION DUAL_ABILITY_LOGIC */
        || CandidateHasTrait(mon, ABILITY_PASTEL_VEIL)
        || (IsBattlerAlive(partner) && BattlerHasTrait(partner, ABILITY_PASTEL_VEIL))
        || effect == HOLD_EFFECT_HEAVY_DUTY_BOOTS || effect == HOLD_EFFECT_CURE_PSN || effect == HOLD_EFFECT_CURE_STATUS)
        return mon->status1;
    return gSideTimers[side].toxicSpikesAmount == 2 ? STATUS1_TOXIC_POISON : STATUS1_POISON;
}

static s32 GetSwitchinWeatherImpact(const struct BattlePokemon *mon)
{
    s32 chip = max(1, mon->maxHP / 16), eighth = max(1, mon->maxHP / 8);
    bool32 guarded = CandidateHasTrait(mon, ABILITY_MAGIC_GUARD);
    bool32 sheltered = guarded || CandidateHasTrait(mon, ABILITY_OVERCOAT) || CandidateItem(mon) == ITEM_SAFETY_GOGGLES;
    if (!WEATHER_HAS_EFFECT || CandidateHasTrait(mon, ABILITY_AIR_LOCK) || CandidateHasTrait(mon, ABILITY_CLOUD_NINE))
        return 0;
    if ((gBattleWeather & (B_WEATHER_HAIL | B_WEATHER_SNOW)) && CandidateHasTrait(mon, ABILITY_ICE_BODY))
        return chip;
    if ((gBattleWeather & B_WEATHER_HAIL) && !sheltered && !CandidateHasType(mon, TYPE_ICE) && !CandidateHasTrait(mon, ABILITY_SNOW_CLOAK))
        return -chip;
    if ((gBattleWeather & B_WEATHER_SANDSTORM) && !sheltered
        && !CandidateHasType(mon, TYPE_GROUND) && !CandidateHasType(mon, TYPE_ROCK) && !CandidateHasType(mon, TYPE_STEEL)
        && !CandidateHasTrait(mon, ABILITY_SAND_VEIL) && !CandidateHasTrait(mon, ABILITY_SAND_RUSH) && !CandidateHasTrait(mon, ABILITY_SAND_FORCE))
        return -chip;
    if (CandidateItem(mon) == ITEM_UTILITY_UMBRELLA)
        return 0;
    if ((gBattleWeather & B_WEATHER_SUN) && !guarded)
        return -eighth * (CandidateHasTrait(mon, ABILITY_SOLAR_POWER) + CandidateHasTrait(mon, ABILITY_DRY_SKIN));  /* AI_SWITCH_PREDICTION DUAL_ABILITY_LOGIC */
    if (gBattleWeather & B_WEATHER_RAIN)
        return eighth * CandidateHasTrait(mon, ABILITY_DRY_SKIN) + chip * CandidateHasTrait(mon, ABILITY_RAIN_DISH);
    return 0;
}

static s32 SwitchinStatusLoss(const struct BattlePokemon *mon, u32 status, u32 turn)  /* AI_SWITCH_PREDICTION */
{
    s32 loss = max(1, mon->maxHP / (B_BURN_DAMAGE >= GEN_7 ? 16 : 8));
    if ((status & (STATUS1_POISON | STATUS1_TOXIC_POISON)) && CandidateHasTrait(mon, ABILITY_POISON_HEAL))  /* AI_SWITCH_PREDICTION POISON_HEAL_CONFLICT DUAL_ABILITY_LOGIC */
        return -max(1, mon->maxHP / 8);
    if (CandidateHasTrait(mon, ABILITY_MAGIC_GUARD))
        return 0;
    if ((status & STATUS1_BURN) && CandidateHasTrait(mon, ABILITY_HEATPROOF))
        return max(1, loss / 2);
    if (status & (STATUS1_BURN | STATUS1_FROSTBITE))
        return loss;
    if (status & STATUS1_POISON)
        return max(1, mon->maxHP / 8);
    if (status & STATUS1_TOXIC_POISON)
        return max(1, mon->maxHP / 16) * min(15, turn);
    return 0;
}

// Kleen | A reserve can keep, replace or create Grassy Terrain. A
// second Grassy Surge never refreshes its timer. Treat permanent terrain
// as lasting past the entire forecast, and never extend the live timer.
static u32 SwitchinGrassyTurns(u32 outgoing, const struct BattlePokemon *mon, u32 item)
{
    u32 terrain = PredictEntryTerrain(outgoing, mon->ability, InnatesEnabled() ? mon->innate : ABILITY_NONE);
    if ((terrain && terrain != STATUS_FIELD_GRASSY_TERRAIN)
        || (!(gFieldStatuses & STATUS_FIELD_GRASSY_TERRAIN) && !terrain)
        || !IsMonGrounded(mon))
        return 0;
    if (gFieldStatuses & STATUS_FIELD_GRASSY_TERRAIN)
        return (gFieldStatuses & STATUS_FIELD_TERRAIN_PERMANENT) ? 101 : gFieldTimers.terrainTimer;
    return gItems[item].holdEffect == HOLD_EFFECT_TERRAIN_EXTENDER ? 8 : 5;
}

// Local simulation. A failed switch must not poison the actual party member
// or let a berry revive it. Stop at a stable cycle or a generous turn cap.
static u32 GetSwitchinHitsToKO(s32 damageTaken, u32 battler, const struct BattlePokemon *mon, u32 hazardDamage)
{
    s32 hp = (s32)mon->hp - (s32)hazardDamage;
    u32 status = SwitchinStatus(battler, mon), item = CandidateItem(mon), turn;
    s32 weather = GetSwitchinWeatherImpact(mon), itemImpact = 0;
    u32 duration = gWishFutureKnock.weatherDuration;
    u32 grassyTurns;
    bool32 unnerve;
    if (hp <= 0)
        return 0;
    grassyTurns = SwitchinGrassyTurns(battler, mon, item);
    // No passive HP effects or consumables. The remaining turns are
    // an exact ceiling division, capped just like the simulation below.
    if (!weather && !status && !grassyTurns && item == ITEM_NONE)
        return damageTaken > 0 ? min(101, 1 + (hp - 1) / damageTaken) : 101;
    unnerve = AI_IsAbilityOnSide(BATTLE_OPPOSITE(battler), ABILITY_UNNERVE);  /* AI_TRAIT_CHECKS AI_SWITCH_PREDICTION */
    if (item == ITEM_LEFTOVERS || (item == ITEM_BLACK_SLUDGE && CandidateHasType(mon, TYPE_POISON)))
        itemImpact = max(1, mon->maxHP / 16);
    else if (!CandidateHasTrait(mon, ABILITY_MAGIC_GUARD))  /* AI_SWITCH_PREDICTION DUAL_ABILITY_LOGIC */
    {
        if (item == ITEM_BLACK_SLUDGE || item == ITEM_STICKY_BARB)
            itemImpact = -max(1, mon->maxHP / 8);
        else if (item == ITEM_LIFE_ORB && !CandidateHasTrait(mon, ABILITY_SHEER_FORCE))
            itemImpact = -max(1, mon->maxHP / 10);
    }

    for (turn = 1; turn <= 100; ++turn)
    {
        s32 before = hp, heal = 0;
        hp -= damageTaken;
        if (hp <= 0)
            return turn;
        if (item == ITEM_BERRY_JUICE && hp * 2 <= mon->maxHP)
            heal = gItems[item].holdEffectParam;
        else if (!unnerve && hp * 2 <= mon->maxHP)
        {
            if (gItems[item].holdEffect == HOLD_EFFECT_RESTORE_HP)
                heal = gItems[item].holdEffectParam;
            else if (gItems[item].holdEffect == HOLD_EFFECT_RESTORE_PCT_HP)
                heal = max(1, mon->maxHP * gItems[item].holdEffectParam / 100);
            else if (hp * CONFUSE_BERRY_HP_FRACTION <= mon->maxHP
                     && (item == ITEM_AGUAV_BERRY || item == ITEM_FIGY_BERRY || item == ITEM_IAPAPA_BERRY
                         || item == ITEM_MAGO_BERRY || item == ITEM_WIKI_BERRY))
                heal = max(1, mon->maxHP / CONFUSE_BERRY_HEAL_FRACTION);
        }
        if (heal)  /* AI_SWITCH_PREDICTION */
        {
            hp = min(mon->maxHP, hp + heal);
            item = ITEM_NONE;
        }
        if (!duration || turn <= duration)
            hp = min(mon->maxHP, hp + weather);
        if (hp <= 0)
            return turn;
        // Field effects precede Leftovers, Black Sludge and status.
        // Never allow terrain to undo a lethal attack or weather tick.
        if (turn <= grassyTurns)
            hp = min(mon->maxHP, hp + max(1, mon->maxHP / 16));
        hp = min(mon->maxHP, hp + itemImpact);
        if (hp <= 0)
            return turn;
        hp = min(mon->maxHP, hp - SwitchinStatusLoss(mon, status, turn));
        if (hp <= 0)
            return turn;
        // Temporary healing is not a permanent stalemate. At least
        // one turn without that recovery must pass before stopping.
        if (!heal && hp >= before && !(status & STATUS1_TOXIC_POISON) && (!duration || turn > duration)
            && (turn > grassyTurns || grassyTurns > 100))
            break;
    }
    return 101;
}

#if TESTING
// Drive the real forecast directly without relying on random switch rolls.
u32 TestAIGrassySwitch(u32 battler, const struct BattlePokemon *mon, s32 damage, u32 hazards)
{
    return GetSwitchinHitsToKO(damage, battler, mon, hazards);
}

bool32 TestAIActionPreventsYawn(u32 user, u32 target)
{
    return ActionPreventsYawn(user, target);
}
#endif

static u16 GetSwitchinTypeMatchup(u32 opposingBattler, const struct BattlePokemon *battleMon)
{

    // Check type matchup
    u16 typeEffectiveness = UQ_4_12(1.0);
    u8 atkType1 = gBattleMons[opposingBattler].type1, atkType2 = gBattleMons[opposingBattler].type2,
    defType1 = battleMon->type1, defType2 = battleMon->type2;

    // Multiply type effectiveness by a factor depending on type matchup
    typeEffectiveness = uq4_12_multiply(typeEffectiveness, (GetTypeModifier(atkType1, defType1)));
    if (atkType2 != atkType1)
        typeEffectiveness = uq4_12_multiply(typeEffectiveness, (GetTypeModifier(atkType2, defType1)));
    if (defType2 != defType1)
    {
        typeEffectiveness = uq4_12_multiply(typeEffectiveness, (GetTypeModifier(atkType1, defType2)));
        if (atkType2 != atkType1)
            typeEffectiveness = uq4_12_multiply(typeEffectiveness, (GetTypeModifier(atkType2, defType2)));
    }
    return typeEffectiveness;
}

static s32 GetMaxDamagePlayerCouldDealToSwitchin(u32 battler, u32 opposingBattler, u32 partyIndex)
{
    int i = 0;
    const u16 *observed = GetMovesArray(opposingBattler);
    u32 playerMove;
    s32 damageTaken = 0, maxDamageTaken = 0;

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        playerMove = observed[i];
        if (playerMove != MOVE_NONE && playerMove != MOVE_UNAVAILABLE && gBattleMoves[playerMove].power != 0)
        {
            damageTaken = AI_CalcPartyMonDamage(playerMove, opposingBattler, battler, partyIndex, FALSE);
            if (damageTaken > maxDamageTaken)
                maxDamageTaken = damageTaken;
        }
    }
    return maxDamageTaken;
}

// This function splits switching behaviour mid-battle from after a KO.
// Mid battle, it integrates GetBestMonTypeMatchup (vanilla with modifications), GetBestMonDefensive (custom), and GetBestMonBatonPass (vanilla with modifications)
// After a KO, integrates GetBestMonRevengeKiller (custom), GetBestMonTypeMatchup (vanilla with modifications), GetBestMonBatonPass (vanilla with modifications), and GetBestMonDmg (vanilla)
// the Type Matchup code will prioritize switching into a mon with the best type matchup and also a super effective move, or just best type matchup if no super effective move is found
// the Most Defensive code will prioritize switching into the mon that takes the most hits to KO, with a minimum of 4 hits required to be considered a valid option
// the Baton Pass code will prioritize switching into a mon with Baton Pass if it can get in, boost, and BP out without being KO'd, and randomizes between multiple valid options
// the Revenge Killer code will prioritize, in order, OHKO and outspeeds / OHKO, slower but not 2HKO'd / 2HKO, outspeeds and not OHKO'd / 2HKO, slower but not 3HKO'd
// the Most Damage code will prioritize switching into whatever mon deals the most damage, which is generally not as good as having a good Type Matchup
// Everything runs in the same loop to minimize computation time. This makes it harder to read, but hopefully the comments can guide you!

static u32 GetBestMonIntegrated(struct Pokemon *party, int firstId, int lastId, u32 battler, u32 opposingBattler, u8 battlerIn1, u8 battlerIn2, bool8 isSwitchAfterKO)
{
    int revengeKillerId = PARTY_SIZE, slowRevengeKillerId = PARTY_SIZE, fastThreatenId = PARTY_SIZE, slowThreatenId = PARTY_SIZE, damageMonId = PARTY_SIZE;
    int batonPassId = PARTY_SIZE, typeMatchupId = PARTY_SIZE, typeMatchupEffectiveId = PARTY_SIZE, defensiveMonId = PARTY_SIZE, aceMonId = PARTY_SIZE;
    int i, j, aliveCount = 0, bits = 0;
    s32 defensiveMonHitKOThreshold = 3; // 3HKO threshold that candidate defensive mons must exceed
    u32 aiMove, hitsToKO, hitsToKOThreshold, maxHitsToKO = 0;
    s32 playerMonSpeed = gBattleMons[opposingBattler].speed, playerMonHP = gBattleMons[opposingBattler].hp, aiMonSpeed, maxDamageDealt = 0, damageDealt = 0;
    u16 bestResist = UQ_4_12(1.0), bestResistEffective = UQ_4_12(1.0), typeMatchup;

    if (isSwitchAfterKO)
        hitsToKOThreshold = 1; // After a KO, mons at minimum need to not be 1-shot, as they switch in for free
    else
        hitsToKOThreshold = 2; // When switching in otherwise need to not be 2-shot, as they do not switch in for free

    // Iterate through mons
    for (i = firstId; i < lastId; i++)
    {
        // Check mon validity
        if (!IsValidForBattle(&party[i])
            || gBattlerPartyIndexes[battlerIn1] == i
            || gBattlerPartyIndexes[battlerIn2] == i
            || i == *(gBattleStruct->monToSwitchIntoId + battlerIn1)
            || i == *(gBattleStruct->monToSwitchIntoId + battlerIn2))
        {
            continue;
        }
        // Save Ace Pokemon for last
        else if (IsAceMon(battler, i))
        {
            aceMonId = i;
            continue;
        }
        else
            aliveCount++;

        InitializeSwitchinCandidate(&party[i]);

        // While not really invalid per say, not really wise to switch into this mon
        if (CandidateHasTrait(&AI_DATA->switchinCandidate.battleMon, ABILITY_TRUANT) && IsTruantMonVulnerable(battler, opposingBattler))  /* AI_TRAIT_CHECKS AI_SWITCH_PREDICTION DUAL_ABILITY_LOGIC */
            continue;

        // Get max number of hits for player to KO AI mon
        struct BattlePokemon incoming = AI_DATA->switchinCandidate.battleMon;
        ApplySwitchinTeraType(battler, i, &incoming);
        u32 hazardDamage = GetSwitchinHazardsDamage(battler, &incoming);
        hitsToKO = GetSwitchinHitsToKO(GetMaxDamagePlayerCouldDealToSwitchin(battler, opposingBattler, i),
                                      battler, &incoming, hazardDamage);

        // Track max hits to KO and set GetBestMonDefensive if applicable
        if(hitsToKO > maxHitsToKO)
        {
            maxHitsToKO = hitsToKO;
            if(maxHitsToKO > defensiveMonHitKOThreshold)
                defensiveMonId = i;
        }

        typeMatchup = GetSwitchinTypeMatchup(opposingBattler, &incoming);

        // Check that good type matchups gets at least two turns and set GetBestMonTypeMatchup if applicable
        if (typeMatchup < bestResist)
        {
            if ((hitsToKO > hitsToKOThreshold && AI_DATA->switchinCandidate.battleMon.speed > playerMonSpeed) || hitsToKO > hitsToKOThreshold + 1) // Need to take an extra hit if slower
            {
                bestResist = typeMatchup;
                typeMatchupId = i;
            }
        }

        aiMonSpeed = AI_DATA->switchinCandidate.battleMon.speed;

        aiMonSpeed /= Rogue_GetSwitchAISpeedDivisor(gTrainerBattleOpponent_A, i);
        // Check through current mon's moves
        for (j = 0; j < MAX_MON_MOVES; j++)
        {
            aiMove = AI_DATA->switchinCandidate.battleMon.moves[j];

            // Only do damage calc if switching after KO, don't need it otherwise and saves ~0.02s per turn
            if (isSwitchAfterKO && aiMove != MOVE_NONE && gBattleMoves[aiMove].power != 0)
            {
                damageDealt = AI_CalcPartyMonDamage(aiMove, battler, opposingBattler, i, TRUE);
                damageDealt /= Rogue_GetSwitchAIDamageDivisor(gTrainerBattleOpponent_A, i);
            }

            // Check for Baton Pass; hitsToKO requirements mean mon can boost and BP without dying whether it's slower or not
            if (aiMove == MOVE_BATON_PASS && ((hitsToKO > hitsToKOThreshold + 1 && AI_DATA->switchinCandidate.battleMon.speed < playerMonSpeed) || (hitsToKO > hitsToKOThreshold && AI_DATA->switchinCandidate.battleMon.speed > playerMonSpeed)))
                bits |= gBitTable[i];

            // Check for mon with resistance and super effective move for GetBestMonTypeMatchup
            if (aiMove != MOVE_NONE && gBattleMoves[aiMove].power != 0)
            {
                if (hitsToKO > hitsToKOThreshold && typeMatchup < bestResistEffective)
                {
                    if (AI_GetTypeEffectiveness(aiMove, battler, opposingBattler) >= UQ_4_12(2.0))
                    {
                        // Assuming a super effective move would do significant damage or scare the player out, so not being as conservative here
                        if (hitsToKO > hitsToKOThreshold)
                        {
                            bestResistEffective = typeMatchup;
                            typeMatchupEffectiveId = i;
                        }
                    }
                }

                // Voluntary switching never reads revenge or damage ranks.
                if (!isSwitchAfterKO)
                    continue;

                // If a self destruction move doesn't OHKO, don't factor it into revenge killing
                if (gBattleMoves[aiMove].effect == EFFECT_EXPLOSION && damageDealt < playerMonHP)
                    continue;

                // Check that mon isn't one shot and set GetBestMonDmg if applicable
                if (damageDealt > maxDamageDealt)
                {
                    if(hitsToKO > hitsToKOThreshold)
                    {
                        maxDamageDealt = damageDealt;
                        damageMonId = i;
                    }
                }

                // Check if current mon can revenge kill in some capacity
                // If AI mon can one shot
                if (damageDealt > playerMonHP)
                {
                    // If AI mon is faster and doesn't die to hazards
                    if ((GetMoveOrderSpeed(aiMonSpeed, aiMove) > playerMonSpeed || gBattleMoves[aiMove].priority > 0) && incoming.hp > hazardDamage)  /* ABSOLUTE_ZERO_ATTACK AI_TRAIT_CHECKS AI_SWITCH_PREDICTION MOVE_ORDER_SPEED ROAR_OF_TIME_ATTACK */
                    {
                        // We have a revenge killer
                        revengeKillerId = i;
                    }

                    // If AI mon is slower
                    else
                    {
                        // If AI mon can't be OHKO'd
                        if (hitsToKO > hitsToKOThreshold)
                        {
                            // We have a slow revenge killer
                            slowRevengeKillerId = i;
                        }
                    }
                }

                // If AI mon can two shot
                if (damageDealt > playerMonHP / 2)
                {
                    // If AI mon is faster
                    if (GetMoveOrderSpeed(aiMonSpeed, aiMove) > playerMonSpeed || gBattleMoves[aiMove].priority > 0)  /* ABSOLUTE_ZERO_ATTACK AI_SWITCH_PREDICTION MOVE_ORDER_SPEED ROAR_OF_TIME_ATTACK */
                    {
                        // If AI mon can't be OHKO'd
                        if (hitsToKO > hitsToKOThreshold)
                        {
                            // We have a fast threaten
                            fastThreatenId = i;
                        }
                    }
                    // If AI mon is slower
                    else
                    {
                        // If AI mon can't be 2HKO'd
                        if (hitsToKO > hitsToKOThreshold + 1)
                        {
                            // We have a slow threaten
                            slowThreatenId = i;
                        }
                    }
                }
            }
        }
    }

    batonPassId = GetRandomSwitchinWithBatonPass(aliveCount, bits);

    // Different switching priorities depending on switching mid battle vs switching after a KO
    if (isSwitchAfterKO)
    {
        // Return GetBestMonRevengeKiller >  GetBestMonTypeMatchup > GetBestMonBatonPass > GetBestMonDmg
        if (revengeKillerId != PARTY_SIZE)
            return revengeKillerId;

        else if (slowRevengeKillerId != PARTY_SIZE)
            return slowRevengeKillerId;

        else if (fastThreatenId != PARTY_SIZE)
            return fastThreatenId;

        else if (slowThreatenId != PARTY_SIZE)
            return slowThreatenId;

        else if (typeMatchupEffectiveId != PARTY_SIZE)
            return typeMatchupEffectiveId;

        else if (typeMatchupId != PARTY_SIZE)
            return typeMatchupId;

        else if (batonPassId != PARTY_SIZE)
            return batonPassId;

        else if (damageMonId != PARTY_SIZE)
            return damageMonId;

        // We have no other options left, so we have to swap in the aceMon here
        else if(aceMonId != PARTY_SIZE && aliveCount == 0)
            return aceMonId;
    }
    else
    {
        // Return GetBestMonTypeMatchup > GetBestMonDefensive > GetBestMonBatonPass
        if (typeMatchupEffectiveId != PARTY_SIZE)
            return typeMatchupEffectiveId;

        else if (typeMatchupId != PARTY_SIZE)
            return typeMatchupId;

        else if (defensiveMonId != PARTY_SIZE)
            return defensiveMonId;

        else if (batonPassId != PARTY_SIZE)
            return batonPassId;

        // If ace mon is the last available Pokemon and U-Turn/Volt Switch was used - switch to the mon.
        else if (aceMonId != PARTY_SIZE
            && (gBattleMoves[gLastUsedMove].effect == EFFECT_HIT_ESCAPE || gBattleMoves[gLastUsedMove].effect == EFFECT_PARTING_SHOT))
            return aceMonId;
    }
    return PARTY_SIZE;
}

static u8 GetMostSuitableMonToSwitchIntoFromHistory(u32 battler, bool32 switchAfterMonKOd);

// Kleen | Most turns never need a generic switch. Defer the full bench
// scan until a move or switch rule asks for it. PARTY_SIZE caches a
// negative answer. A forced replacement after a KO has different priorities
// and always goes through GetMostSuitableMonToSwitchInto instead.
u32 AI_GetPlannedSwitch(u32 battler)
{
    u8 *slot = &AI_DATA->mostSuitableMonId[battler];
    if (*slot > PARTY_SIZE)
    {
        if (AI_PARTY->viewDepth)
            *slot = GetMostSuitableMonToSwitchIntoFromHistory(battler, FALSE);
        else
            *slot = GetMostSuitableMonToSwitchInto(battler, FALSE);
    }
    return *slot;
}

u8 GetMostSuitableMonToSwitchInto(u32 battler, bool32 switchAfterMonKOd)
{
    // Keep every early return in the decision helper inside the same
    // observation boundary as move scoring, including replacement after KO.
    struct AiTurnView view;
    AI_BeginTurnView(&view);
    u8 result = GetMostSuitableMonToSwitchIntoFromHistory(battler, switchAfterMonKOd);
    AI_EndTurnView(&view);
    return result;
}

static u8 GetMostSuitableMonToSwitchIntoFromHistory(u32 battler, bool32 switchAfterMonKOd)
{
    u32 opposingBattler = 0;
    u32 bestMonId = PARTY_SIZE;
    u8 battlerIn1 = 0, battlerIn2 = 0;
    s32 firstId = 0;
    s32 lastId = 0; // + 1
    struct Pokemon *party;

    if (*(gBattleStruct->monToSwitchIntoId + battler) != PARTY_SIZE)
        return *(gBattleStruct->monToSwitchIntoId + battler);
    if (gBattleTypeFlags & BATTLE_TYPE_ARENA)
        return gBattlerPartyIndexes[battler] + 1;

    if (gBattleTypeFlags & BATTLE_TYPE_DOUBLE)
    {
        battlerIn1 = battler;
        if (gAbsentBattlerFlags & gBitTable[GetBattlerAtPosition(BATTLE_PARTNER(GetBattlerPosition(battler)))])
            battlerIn2 = battler;
        else
            battlerIn2 = GetBattlerAtPosition(BATTLE_PARTNER(GetBattlerPosition(battler)));

        opposingBattler = BATTLE_OPPOSITE(battlerIn1);
        if (gAbsentBattlerFlags & gBitTable[opposingBattler])
            opposingBattler ^= BIT_FLANK;
    }
    else
    {
        opposingBattler = GetBattlerAtPosition(BATTLE_OPPOSITE(GetBattlerPosition(battler)));
        battlerIn1 = battler;
        battlerIn2 = battler;
    }

    GetAIPartyIndexes(battler, &firstId, &lastId);

    if (GetBattlerSide(battler) == B_SIDE_PLAYER)
        party = gPlayerParty;
    else
        party = gEnemyParty;

    // Split ideal mon decision between after previous mon KO'd (prioritize offensive options) and after switching active mon out (prioritize defensive options), and expand the scope of both.
    // Only use better mon selection if AI_FLAG_SMART_MON_CHOICES is set for the trainer.
    if (AI_THINKING_STRUCT->aiFlags & AI_FLAG_SMART_MON_CHOICES)
    {
        bestMonId = GetBestMonIntegrated(party, firstId, lastId, battler, opposingBattler, battlerIn1, battlerIn2, switchAfterMonKOd);
        return bestMonId;
    }

    // This all handled by the GetBestMonIntegrated function if the AI_FLAG_SMART_MON_CHOICES flag is set
    else
    {
        s32 i, aliveCount = 0;
        u32 invalidMons = 0, aceMonId = PARTY_SIZE;
        // Get invalid slots ids.
        for (i = firstId; i < lastId; i++)
        {
            if (!IsValidForBattle(&party[i])
                || gBattlerPartyIndexes[battlerIn1] == i
                || gBattlerPartyIndexes[battlerIn2] == i
                || i == *(gBattleStruct->monToSwitchIntoId + battlerIn1)
                || i == *(gBattleStruct->monToSwitchIntoId + battlerIn2)
                || (PartyHasTrait(&party[i], ABILITY_TRUANT) && IsTruantMonVulnerable(battler, opposingBattler))) // While not really invalid per say, not really wise to switch into this mon.)  [AI_SWITCH_PREDICTION DUAL_ABILITY_LOGIC]
            {
                invalidMons |= gBitTable[i];
            }
            else if (IsAceMon(battler, i))// Save Ace Pokemon for last.
            {
                aceMonId = i;
                invalidMons |= gBitTable[i];
            }
            else
            {
                aliveCount++;
            }
        }
        bestMonId = GetBestMonBatonPass(party, firstId, lastId, invalidMons, aliveCount);
        if (bestMonId != PARTY_SIZE)
            return bestMonId;

        bestMonId = GetBestMonTypeMatchup(party, firstId, lastId, invalidMons, battler, opposingBattler);
        if (bestMonId != PARTY_SIZE)
            return bestMonId;

        bestMonId = GetBestMonDmg(party, firstId, lastId, invalidMons, battler, opposingBattler);
        if (bestMonId != PARTY_SIZE)
            return bestMonId;

        // If ace mon is the last available Pokemon and switch move was used - switch to the mon.
        if (aceMonId != PARTY_SIZE)
            return aceMonId;

        return PARTY_SIZE;
    }
}

static bool32 AiExpectsToFaintPlayer(u32 battler)
{
    u8 target = gBattleStruct->aiChosenTarget[battler];

    if (gBattleStruct->aiMoveOrAction[battler] > 3)
        return FALSE; // AI not planning to use move

    if (GetBattlerSide(target) != GetBattlerSide(battler)
      && CanIndexMoveFaintTarget(battler, target, gBattleStruct->aiMoveOrAction[battler], 0)
      && AI_WhoStrikesFirst(battler, target, GetAIChosenMove(battler)) == AI_IS_FASTER) {
        // We expect to faint the target and move first -> dont use an item
        return TRUE;
    }

    return FALSE;
}

static bool8 ShouldUseItem(u32 battler)
{
    struct Pokemon *party;
    s32 i;
    u8 validMons = 0;
    bool8 shouldUse = FALSE;

    if (IsAiVsAiBattle())
        return FALSE;

    // If teaming up with player and Pokemon is on the right, or Pokemon is currently held by Sky Drop
    if ((gBattleTypeFlags & BATTLE_TYPE_INGAME_PARTNER && GetBattlerPosition(battler) == B_POSITION_PLAYER_RIGHT)
       || gStatuses3[battler] & STATUS3_SKY_DROPPED)
        return FALSE;

    if (gStatuses3[battler] & STATUS3_EMBARGO)
        return FALSE;

    if (AiExpectsToFaintPlayer(battler))
        return FALSE;

    if (GetBattlerSide(battler) == B_SIDE_PLAYER)
        party = gPlayerParty;
    else
        party = gEnemyParty;

    for (i = 0; i < PARTY_SIZE; i++)
    {
        if (IsValidForBattle(&party[i]))
        {
            validMons++;
        }
    }

    for (i = 0; i < MAX_TRAINER_ITEMS; i++)
    {
        u16 item;
        const u8 *itemEffects;
        u8 battlerSide;

        item = gBattleResources->battleHistory->trainerItems[i];
        if (item == ITEM_NONE)
            continue;
        itemEffects = GetItemEffect(item);
        if (itemEffects == NULL)
            continue;

        switch (ItemId_GetBattleUsage(item))
        {
        case EFFECT_ITEM_HEAL_AND_CURE_STATUS:
            shouldUse = AI_ShouldHeal(battler, 0);
            break;
        case EFFECT_ITEM_RESTORE_HP:
            shouldUse = AI_ShouldHeal(battler, itemEffects[GetItemEffectParamOffset(battler, item, 4, ITEM4_HEAL_HP)]);
            break;
        case EFFECT_ITEM_CURE_STATUS:
            if (itemEffects[3] & ITEM3_SLEEP && gBattleMons[battler].status1 & STATUS1_SLEEP)
                shouldUse = TRUE;
            if (itemEffects[3] & ITEM3_POISON && (gBattleMons[battler].status1 & STATUS1_POISON
                                               || gBattleMons[battler].status1 & STATUS1_TOXIC_POISON))
                shouldUse = TRUE;
            if (itemEffects[3] & ITEM3_BURN && gBattleMons[battler].status1 & STATUS1_BURN)
                shouldUse = TRUE;
            if (itemEffects[3] & ITEM3_FREEZE && (gBattleMons[battler].status1 & STATUS1_FREEZE || gBattleMons[battler].status1 & STATUS1_FROSTBITE))
                shouldUse = TRUE;
            if (itemEffects[3] & ITEM3_PARALYSIS && gBattleMons[battler].status1 & STATUS1_PARALYSIS)
                shouldUse = TRUE;
            if (itemEffects[3] & ITEM3_CONFUSION && gBattleMons[battler].status2 & STATUS2_CONFUSION)
                shouldUse = TRUE;
            break;
        case EFFECT_ITEM_INCREASE_STAT:
        case EFFECT_ITEM_INCREASE_ALL_STATS:
            if (!gDisableStructs[battler].isFirstTurn
                || AI_OpponentCanFaintAiWithMod(battler, 0))
                break;
            shouldUse = TRUE;
            break;
        case EFFECT_ITEM_SET_FOCUS_ENERGY:
            if (!gDisableStructs[battler].isFirstTurn
                || gBattleMons[battler].status2 & STATUS2_FOCUS_ENERGY
                || AI_OpponentCanFaintAiWithMod(battler, 0))
                break;
            shouldUse = TRUE;
            break;
        case EFFECT_ITEM_SET_MIST:
            battlerSide = GetBattlerSide(battler);
            if (gDisableStructs[battler].isFirstTurn && gSideTimers[battlerSide].mistTimer == 0)
                shouldUse = TRUE;
            break;
        case EFFECT_ITEM_REVIVE:
            gBattleStruct->itemPartyIndex[battler] = GetFirstFaintedPartyIndex(battler);
            if (gBattleStruct->itemPartyIndex[battler] != PARTY_SIZE) // Revive if possible.
                shouldUse = TRUE;
            break;
        default:
            return FALSE;
        }
        if (shouldUse)
        {
            // Set selected party ID to current battler if none chosen.
            if (gBattleStruct->itemPartyIndex[battler] == PARTY_SIZE)
                gBattleStruct->itemPartyIndex[battler] = gBattlerPartyIndexes[battler];
            BtlController_EmitTwoReturnValues(battler, BUFFER_B, B_ACTION_USE_ITEM, 0);
            gBattleStruct->chosenItem[battler] = item;
            gBattleResources->battleHistory->trainerItems[i] = 0;
            return shouldUse;
        }
    }

    return FALSE;
}

static bool32 AI_ShouldHeal(u32 battler, u32 healAmount)
{
    bool32 shouldHeal = FALSE;

    if (gBattleMons[battler].hp < gBattleMons[battler].maxHP / 4
     || gBattleMons[battler].hp == 0
     || (healAmount != 0 && gBattleMons[battler].maxHP - gBattleMons[battler].hp > healAmount)) {
        // We have low enough HP to consider healing
        shouldHeal = !AI_OpponentCanFaintAiWithMod(battler, healAmount); // if target can kill us even after we heal, why bother
    }

    return shouldHeal;
}

static bool32 AI_OpponentCanFaintAiWithMod(u32 battler, u32 healAmount)
{
    u32 i;
    // Check special cases to NOT heal
    for (i = 0; i < gBattlersCount; i++) {
        if (GetBattlerSide(i) == B_SIDE_PLAYER) {
            if (CanTargetFaintAiWithMod(i, battler, healAmount, 0)) {
                // Target is expected to faint us
                return TRUE;
            }
        }
    }
    return FALSE;
}
