#include "global.h"
#include "innate.h"
#include "battle_z_move.h"
#include "malloc.h"
#include "battle.h"
#include "battle_anim.h"
#include "battle_ai_util.h"
#include "battle_controllers.h"
#include "battle_ai_main.h"
#include "battle_ai_switch_items.h"
#include "battle_tweaks.h"
#include "battle_factory.h"
#include "battle_setup.h"
#include "event_data.h"
#include "data.h"
#include "item.h"
#include "pokemon.h"
#include "random.h"
#include "recorded_battle.h"
#include "util.h"
#include "constants/abilities.h"
#include "constants/battle_ai.h"
#include "constants/battle_move_effects.h"
#include "constants/battle_script_commands.h"
#include "constants/hold_effects.h"
#include "constants/moves.h"
#include "constants/items.h"

#define CHECK_MOVE_FLAG(flag)                                                                                   \
    s32 i;                                                                                                      \
    u16 *moves = GetMovesArray(battler);                                                                        \
    for (i = 0; i < MAX_MON_MOVES; i++)                                                                         \
    {                                                                                                           \
        if (moves[i] != MOVE_NONE && moves[i] != MOVE_UNAVAILABLE && gBattleMoves[moves[i]].flag)               \
            return TRUE;                                                                                        \
    }                                                                                                           \
    return FALSE

static u32 AI_GetEffectiveness(uq4_12_t multiplier);  /* AI_TRAIT_CHECKS */

// Const Data
static const s8 sAiAbilityRatings[ABILITIES_COUNT] =
{
    [ABILITY_ADAPTABILITY] = 8,
    [ABILITY_AFTERMATH] = 5,
    [ABILITY_AERILATE] = 8,
    [ABILITY_AIR_LOCK] = 5,
    [ABILITY_ANALYTIC] = 5,
    [ABILITY_ANGER_POINT] = 4,
    [ABILITY_ANTICIPATION] = 2,
    [ABILITY_ARENA_TRAP] = 9,
    [ABILITY_AROMA_VEIL] = 3,
    [ABILITY_AURA_BREAK] = 3,
    [ABILITY_BAD_DREAMS] = 4,
    [ABILITY_BATTERY] = 0,
    [ABILITY_BATTLE_ARMOR] = 2,
    [ABILITY_BATTLE_BOND] = 6,
    [ABILITY_BEAST_BOOST] = 7,
    [ABILITY_BERSERK] = 5,
    [ABILITY_BIG_PECKS] = 1,
    [ABILITY_BLAZE] = 5,
    [ABILITY_BULLETPROOF] = 7,
    [ABILITY_CHEEK_POUCH] = 4,
    [ABILITY_CHLOROPHYLL] = 6,
    [ABILITY_CLEAR_BODY] = 4,
    [ABILITY_CLOUD_NINE] = 5,
    [ABILITY_COLOR_CHANGE] = 2,
    [ABILITY_COMATOSE] = 6,
    [ABILITY_COMPETITIVE] = 5,
    [ABILITY_COMPOUND_EYES] = 7,
    [ABILITY_CONTRARY] = 8,
    [ABILITY_CORROSION] = 5,
    [ABILITY_CURSED_BODY] = 4,
    [ABILITY_CUTE_CHARM] = 2,
    [ABILITY_DAMP] = 2,
    [ABILITY_DANCER] = 5,
    [ABILITY_DARK_AURA] = 6,
    [ABILITY_DAZZLING] = 5,
    [ABILITY_DEFEATIST] = -1,
    [ABILITY_DEFIANT] = 5,
    [ABILITY_DELTA_STREAM] = 10,
    [ABILITY_DESOLATE_LAND] = 10,
    [ABILITY_DISGUISE] = 8,
    [ABILITY_DOWNLOAD] = 7,
    [ABILITY_DRIZZLE] = 9,
    [ABILITY_DROUGHT] = 9,
    [ABILITY_DRY_SKIN] = 6,
    [ABILITY_EARLY_BIRD] = 4,
    [ABILITY_EFFECT_SPORE] = 4,
    [ABILITY_ELECTRIC_SURGE] = 8,
    [ABILITY_EMERGENCY_EXIT] = 3,
    [ABILITY_FAIRY_AURA] = 6,
    [ABILITY_FILTER] = 6,
    [ABILITY_FLAME_BODY] = 4,
    [ABILITY_FLARE_BOOST] = 5,
    [ABILITY_FLASH_FIRE] = 6,
    [ABILITY_FLOWER_GIFT] = 4,
    [ABILITY_FLOWER_VEIL] = 0,
    [ABILITY_FLUFFY] = 5,
    [ABILITY_FORECAST] = 6,
    [ABILITY_FOREWARN] = 2,
    [ABILITY_FRIEND_GUARD] = 0,
    [ABILITY_FRISK] = 3,
    [ABILITY_FULL_METAL_BODY] = 4,
    [ABILITY_FUR_COAT] = 7,
    [ABILITY_GALE_WINGS] = 6,
    [ABILITY_GALVANIZE] = 8,
    [ABILITY_GLUTTONY] = 3,
    [ABILITY_GOOEY] = 5,
    [ABILITY_GRASS_PELT] = 2,
    [ABILITY_GRASSY_SURGE] = 8,
    [ABILITY_GUTS] = 6,
    [ABILITY_HARVEST] = 5,
    [ABILITY_HEALER] = 0,
    [ABILITY_HEATPROOF] = 5,
    [ABILITY_HEAVY_METAL] = -1,
    [ABILITY_HONEY_GATHER] = 0,
    [ABILITY_HUGE_POWER] = 10,
    [ABILITY_HUSTLE] = 7,
    [ABILITY_HYDRATION] = 4,
    [ABILITY_HYPER_CUTTER] = 3,
    [ABILITY_ICE_BODY] = 3,
    [ABILITY_ILLUMINATE] = 0,
    [ABILITY_ILLUSION] = 8,
    [ABILITY_IMMUNITY] = 4,
    [ABILITY_IMPOSTER] = 9,
    [ABILITY_INFILTRATOR] = 6,
    [ABILITY_INNARDS_OUT] = 5,
    [ABILITY_INNER_FOCUS] = 2,
    [ABILITY_INSOMNIA] = 4,
    [ABILITY_INTIMIDATE] = 7,
    [ABILITY_IRON_BARBS] = 6,
    [ABILITY_IRON_FIST] = 6,
    [ABILITY_JUSTIFIED] = 4,
    [ABILITY_KEEN_EYE] = 1,
    [ABILITY_KLUTZ] = -1,
    [ABILITY_LEAF_GUARD] = 2,
    [ABILITY_LEVITATE] = 7,
    [ABILITY_LIGHT_METAL] = 2,
    [ABILITY_LIGHTNING_ROD] = 7,
    [ABILITY_LIMBER] = 3,
    [ABILITY_LIQUID_OOZE] = 3,
    [ABILITY_LIQUID_VOICE] = 5,
    [ABILITY_LONG_REACH] = 3,
    [ABILITY_MAGIC_BOUNCE] = 9,
    [ABILITY_MAGIC_GUARD] = 9,
    [ABILITY_MAGICIAN] = 3,
    [ABILITY_MAGMA_ARMOR] = 1,
    [ABILITY_MAGNET_PULL] = 9,
    [ABILITY_MARVEL_SCALE] = 5,
    [ABILITY_MEGA_LAUNCHER] = 7,
    [ABILITY_MERCILESS] = 4,
    [ABILITY_MINUS] = 0,
    [ABILITY_MISTY_SURGE] = 8,
    [ABILITY_MOLD_BREAKER] = 7,
    [ABILITY_MOODY] = 10,
    [ABILITY_MOTOR_DRIVE] = 6,
    [ABILITY_MOXIE] = 7,
    [ABILITY_MULTISCALE] = 8,
    [ABILITY_MULTITYPE] = 8,
    [ABILITY_MUMMY] = 5,
    [ABILITY_NATURAL_CURE] = 7,
    [ABILITY_NEUROFORCE] = 6,
    [ABILITY_NO_GUARD] = 8,
    [ABILITY_NORMALIZE] = -1,
    [ABILITY_OBLIVIOUS] = 2,
    [ABILITY_OVERCOAT] = 5,
    [ABILITY_OVERGROW] = 5,
    [ABILITY_OWN_TEMPO] = 3,
    [ABILITY_PARENTAL_BOND] = 10,
    [ABILITY_PICKUP] = 1,
    [ABILITY_PICKPOCKET] = 3,
    [ABILITY_PIXILATE] = 8,
    [ABILITY_PLUS] = 0,
    [ABILITY_POISON_HEAL] = 8,
    [ABILITY_POISON_POINT] = 4,
    [ABILITY_POISON_TOUCH] = 4,
    [ABILITY_POWER_CONSTRUCT] = 10,
    [ABILITY_POWER_OF_ALCHEMY] = 0,
    [ABILITY_PRANKSTER] = 8,
    [ABILITY_PRESSURE] = 5,
    [ABILITY_PRIMORDIAL_SEA] = 10,
    [ABILITY_PRISM_ARMOR] = 6,
    [ABILITY_PROTEAN] = 8,
    [ABILITY_PSYCHIC_SURGE] = 8,
    [ABILITY_PURE_POWER] = 10,
    [ABILITY_QUEENLY_MAJESTY] = 6,
    [ABILITY_QUICK_FEET] = 5,
    [ABILITY_RAIN_DISH] = 3,
    [ABILITY_RATTLED] = 3,
    [ABILITY_RECEIVER] = 0,
    [ABILITY_RECKLESS] = 6,
    [ABILITY_REFRIGERATE] = 8,
    [ABILITY_REGENERATOR] = 8,
    [ABILITY_RIVALRY] = 1,
    [ABILITY_RKS_SYSTEM] = 8,
    [ABILITY_ROCK_HEAD] = 5,
    [ABILITY_ROUGH_SKIN] = 6,
    [ABILITY_RUN_AWAY] = 0,
    [ABILITY_SAND_FORCE] = 4,
    [ABILITY_SAND_RUSH] = 6,
    [ABILITY_SAND_STREAM] = 9,
    [ABILITY_SAND_VEIL] = 3,
    [ABILITY_SAP_SIPPER] = 7,
    [ABILITY_SCHOOLING] = 6,
    [ABILITY_SCRAPPY] = 6,
    [ABILITY_SERENE_GRACE] = 8,
    [ABILITY_SHADOW_SHIELD] = 8,
    [ABILITY_SHADOW_TAG] = 10,
    [ABILITY_SHED_SKIN] = 7,
    [ABILITY_SHEER_FORCE] = 8,
    [ABILITY_SHELL_ARMOR] = 2,
    [ABILITY_SHIELD_DUST] = 5,
    [ABILITY_SHIELDS_DOWN] = 6,
    [ABILITY_SIMPLE] = 8,
    [ABILITY_SKILL_LINK] = 7,
    [ABILITY_SLOW_START] = -2,
    [ABILITY_SLUSH_RUSH] = 5,
    [ABILITY_SNIPER] = 3,
    [ABILITY_SNOW_CLOAK] = 3,
    [ABILITY_SNOW_WARNING] = 8,
    [ABILITY_SOLAR_POWER] = 3,
    [ABILITY_SOLID_ROCK] = 6,
    [ABILITY_SOUL_HEART] = 7,
    [ABILITY_SOUNDPROOF] = 4,
    [ABILITY_SPEED_BOOST] = 9,
    [ABILITY_STAKEOUT] = 6,
    [ABILITY_STALL] = -1,
    [ABILITY_STAMINA] = 6,
    [ABILITY_STANCE_CHANGE] = 10,
    [ABILITY_STATIC] = 4,
    [ABILITY_STEADFAST] = 2,
    [ABILITY_STEELWORKER] = 6,
    [ABILITY_STENCH] = 1,
    [ABILITY_STICKY_HOLD] = 3,
    [ABILITY_STORM_DRAIN] = 7,
    [ABILITY_STRONG_JAW] = 6,
    [ABILITY_STURDY] = 6,
    [ABILITY_SUCTION_CUPS] = 2,
    [ABILITY_SUPER_LUCK] = 3,
    [ABILITY_SURGE_SURFER] = 4,
    [ABILITY_SWARM] = 5,
    [ABILITY_SWEET_VEIL] = 4,
    [ABILITY_SWIFT_SWIM] = 6,
    [ABILITY_SYMBIOSIS] = 0,
    [ABILITY_SYNCHRONIZE] = 4,
    [ABILITY_TANGLED_FEET] = 2,
    [ABILITY_TANGLING_HAIR] = 5,
    [ABILITY_TECHNICIAN] = 8,
    [ABILITY_TELEPATHY] = 0,
    [ABILITY_TERAVOLT] = 7,
    [ABILITY_THICK_FAT] = 7,
    [ABILITY_TINTED_LENS] = 7,
    [ABILITY_TORRENT] = 5,
    [ABILITY_TOXIC_BOOST] = 6,
    [ABILITY_TOUGH_CLAWS] = 7,
    [ABILITY_TRACE] = 6,
    [ABILITY_TRIAGE] = 7,
    [ABILITY_TRUANT] = -2,
    [ABILITY_TURBOBLAZE] = 7,
    [ABILITY_UNAWARE] = 6,
    [ABILITY_UNBURDEN] = 7,
    [ABILITY_UNNERVE] = 3,
    [ABILITY_VICTORY_STAR] = 6,
    [ABILITY_VITAL_SPIRIT] = 4,
    [ABILITY_VOLT_ABSORB] = 7,
    [ABILITY_WATER_ABSORB] = 7,
    [ABILITY_WATER_BUBBLE] = 8,
    [ABILITY_WATER_COMPACTION] = 4,
    [ABILITY_WATER_VEIL] = 4,
    [ABILITY_WEAK_ARMOR] = 2,
    [ABILITY_WHITE_SMOKE] = 4,
    [ABILITY_WIMP_OUT] = 3,
    [ABILITY_WONDER_GUARD] = 10,
    [ABILITY_WONDER_SKIN] = 4,
    [ABILITY_ZEN_MODE] = -1,
    [ABILITY_INTREPID_SWORD] = 3,
    [ABILITY_DAUNTLESS_SHIELD] = 3,
    [ABILITY_BALL_FETCH] = 0,
    [ABILITY_COTTON_DOWN] = 3,
    [ABILITY_MIRROR_ARMOR] = 6,
    [ABILITY_GULP_MISSILE] = 3,
    [ABILITY_STALWART] = 2,
    [ABILITY_PROPELLER_TAIL] = 2,
    [ABILITY_STEAM_ENGINE] = 3,
    [ABILITY_PUNK_ROCK] = 2,
    [ABILITY_SAND_SPIT] = 5,
    [ABILITY_ICE_SCALES] = 7,
    [ABILITY_RIPEN] = 4,
    [ABILITY_ICE_FACE] = 4,
    [ABILITY_POWER_SPOT] = 2,
    [ABILITY_MIMICRY] = 2,
    [ABILITY_SCREEN_CLEANER] = 3,
    [ABILITY_NEUTRALIZING_GAS] = 5,
    [ABILITY_HUNGER_SWITCH] = 2,
    [ABILITY_PASTEL_VEIL] = 4,
    [ABILITY_STEELY_SPIRIT] = 2,
    [ABILITY_PERISH_BODY] = -1,
    [ABILITY_WANDERING_SPIRIT] = 2,
    [ABILITY_GORILLA_TACTICS] = 4,
    [ABILITY_EARTH_EATER] = 7,
    [ABILITY_WELL_BAKED_BODY] = 7,
    [ABILITY_THERMAL_EXCHANGE] = 7,

    [ABILITY_FORECAST_PRIORITY] = 9,
    [ABILITY_MEGA_SOL] = 8,  /* AI_TRAIT_CHECKS PERSONAL_SUN */
    [ABILITY_THERMAL_MASTERY] = 7,  /* AI_TRAIT_CHECKS THERMAL_ACCURACY */
    [ABILITY_TRINITY_CORE] = 7,  /* AI_TRAIT_CHECKS PERSONAL_TERRAIN COMPLETE_KYUREM PERSONAL_SUN */
    [ABILITY_FORESEEN_PATH] = 8,  /* AI_TRAIT_CHECKS FORESEEN_ACCURACY */
};

static const u16 sEncouragedEncoreEffects[] =
{
    EFFECT_DREAM_EATER,
    EFFECT_ATTACK_UP,
    EFFECT_DEFENSE_UP,
    EFFECT_SPEED_UP,
    EFFECT_SPECIAL_ATTACK_UP,
    EFFECT_HAZE,
    EFFECT_ROAR,
    EFFECT_CONVERSION,
    EFFECT_TOXIC,
    EFFECT_LIGHT_SCREEN,
    EFFECT_REST,
    EFFECT_SUPER_FANG,
    EFFECT_SPECIAL_DEFENSE_UP_2,
    EFFECT_CONFUSE,
    EFFECT_POISON,
    EFFECT_PARALYZE,
    EFFECT_LEECH_SEED,
    EFFECT_DO_NOTHING,
    EFFECT_ATTACK_UP_2,
    EFFECT_ENCORE,
    EFFECT_CONVERSION_2,
    EFFECT_LOCK_ON,
    EFFECT_HEAL_BELL,
    EFFECT_MEAN_LOOK,
    EFFECT_NIGHTMARE,
    EFFECT_PROTECT,
    EFFECT_SKILL_SWAP,
    EFFECT_FORESIGHT,
    EFFECT_PERISH_SONG,
    EFFECT_SANDSTORM,
    EFFECT_ENDURE,
    EFFECT_SWAGGER,
    EFFECT_ATTRACT,
    EFFECT_SAFEGUARD,
    EFFECT_RAIN_DANCE,
    EFFECT_SUNNY_DAY,
    EFFECT_BELLY_DRUM,
    EFFECT_PSYCH_UP,
    EFFECT_FUTURE_SIGHT,
    EFFECT_FAKE_OUT,
    EFFECT_STOCKPILE,
    EFFECT_SPIT_UP,
    EFFECT_SWALLOW,
    EFFECT_HAIL,
    EFFECT_SNOWSCAPE,
    EFFECT_TORMENT,
    EFFECT_WILL_O_WISP,
    EFFECT_FOLLOW_ME,
    EFFECT_CHARGE,
    EFFECT_TRICK,
    EFFECT_ROLE_PLAY,
    EFFECT_INGRAIN,
    EFFECT_RECYCLE,
    EFFECT_KNOCK_OFF,
    EFFECT_SKILL_SWAP,
    EFFECT_IMPRISON,
    EFFECT_REFRESH,
    EFFECT_GRUDGE,
    EFFECT_TEETER_DANCE,
    EFFECT_MUD_SPORT,
    EFFECT_WATER_SPORT,
    EFFECT_DRAGON_DANCE,
    EFFECT_CAMOUFLAGE,
};

// Functions
// Kleen | The trainer plans Dynamax before the controller queues it.
// Resolve status moves for scoring only. Damaging moves still need their
// original slot, power and category for the Max damage simulation.
u16 AI_ResolveMaxGuard(u32 battler, u16 move)
{
    if (move == MOVE_NONE || move == MOVE_UNAVAILABLE)
        return MOVE_NONE;
    if (IS_MOVE_STATUS(move) && (AI_DATA->shouldDynamax[battler] || ShouldUseMaxMove(battler, move))
        && !IsMaxMove(move) && !IsZMove(move))
        return GetMaxMoveForSelection(battler, move);
    return move;
}

u32 GetAIChosenMove(u32 battlerId)
{
    u32 slot = gBattleStruct->aiMoveOrAction[battlerId];
    if (slot >= MAX_MON_MOVES)
        return MOVE_NONE;
    return AI_ResolveMaxGuard(battlerId, gBattleMons[battlerId].moves[slot]);
}

bool32 AI_RandLessThan(u32 val)
{
    if ((Random() % 0xFF) < val)
        return TRUE;
    return FALSE;
}

bool32 IsAiVsAiBattle(void)
{
    return (B_FLAG_AI_VS_AI_BATTLE && FlagGet(B_FLAG_AI_VS_AI_BATTLE));
}

bool32 BattlerHasAi(u32 battlerId)
{
    switch (GetBattlerPosition(battlerId))
    {
    case B_POSITION_PLAYER_LEFT:
        if (IsAiVsAiBattle())
            return TRUE;
    default:
        return FALSE;
    case B_POSITION_OPPONENT_LEFT:
        return TRUE;
    case B_POSITION_PLAYER_RIGHT:
        if ((gBattleTypeFlags & BATTLE_TYPE_INGAME_PARTNER) || IsAiVsAiBattle())
            return TRUE;
        else
            return FALSE;
    case B_POSITION_OPPONENT_RIGHT:
        return TRUE;
    }
}

bool32 IsAiBattlerAware(u32 battlerId)
{
    // Kleen | A trainer flag cannot grant access to human inputs or sets.
    // The AI still controls its own moves and can coordinate its two slots.

    return BattlerHasAi(battlerId);
}

void ClearBattlerMoveHistory(u32 battlerId)
{
    memset(BATTLE_HISTORY->usedMoves[battlerId], 0, sizeof(BATTLE_HISTORY->usedMoves[battlerId]));
    memset(BATTLE_HISTORY->moveHistory[battlerId], 0, sizeof(BATTLE_HISTORY->moveHistory[battlerId]));
    BATTLE_HISTORY->moveHistoryIndex[battlerId] = 0;
}

// Kleen | A powered attack is public but cannot be chosen as a regular
// move. Struggle and invalid slots likewise say nothing about the moveset.
// A Z-status move keeps the status move's name, so it remains observable.
static bool32 IsReusableAiMove(u32 move)
{
    return move != MOVE_NONE && move < MOVES_COUNT && move != MOVE_STRUGGLE
        && !IsMaxMove(move) && !IsZMove(move);
}

void RecordLastUsedMoveBy(u32 battlerId, u32 move)
{
    u8 *index = &BATTLE_HISTORY->moveHistoryIndex[battlerId];

    if (++(*index) >= AI_MOVE_HISTORY_COUNT)
        *index = 0;
    BATTLE_HISTORY->moveHistory[battlerId][*index] = IsReusableAiMove(move) ? move : MOVE_NONE;
}

void RecordKnownMove(u32 battlerId, u32 move)
{
    s32 i;
    if (!IsReusableAiMove(move) || gBattlerPartyIndexes[battlerId] >= PARTY_SIZE)
        return;
    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (BATTLE_HISTORY->usedMoves[battlerId][i] == move)
            break;
        if (BATTLE_HISTORY->usedMoves[battlerId][i] == MOVE_NONE)
        {
            BATTLE_HISTORY->usedMoves[battlerId][i] = move;
            if (!(gBattleMons[battlerId].status2 & STATUS2_TRANSFORMED))
                AI_PARTY->mons[GetBattlerSide(battlerId)][gBattlerPartyIndexes[battlerId]].moves[i] = move;
            break;
        }
    }
}

void RecordAllMoves(u32 battler)
{
    // Transform copies our own moves. They are known for this appearance
    // only, and must never overwrite Ditto's permanent history.
    memcpy(BATTLE_HISTORY->usedMoves[battler], gBattleMons[battler].moves, sizeof(gBattleMons[battler].moves));
}

// Kleen | This feeds the AI's memory of revealed abilities. Keep the identity of the
// observed effect separate from guesses about the main slot.
void RecordAbilityBattle(u32 battlerId, u32 abilityId)
{
    struct AiPartyMon *known = &AI_PARTY->mons[GetBattlerSide(battlerId)][gBattlerPartyIndexes[battlerId]];
    // Only the triggered slot is public. A custom innate may be locked.  [AI_TRAIT_CHECKS TRIGGERED_ABILITY_NAME DUAL_ABILITY_LOGIC]
    if (abilityId && abilityId == ResolveBattleInnate(gBattleMons[battlerId].innate)  /* AI_TRAIT_CHECKS INNATE_SUBSTITUTIONS DUAL_ABILITY_LOGIC */
        && abilityId != gBattleMons[battlerId].ability)
    {
        known->innate = abilityId;
        return;
    }
    BATTLE_HISTORY->abilities[battlerId] = abilityId;
    // Skill Swap, Transform and Doodle expire when this battler leaves.
    if (!gBattleStruct->overwrittenAbilities[battlerId] && !(gBattleMons[battlerId].status2 & STATUS2_TRANSFORMED))
        known->ability = abilityId;
}

void ClearBattlerAbilityHistory(u32 battlerId)
{
    BATTLE_HISTORY->abilities[battlerId] = ABILITY_NONE;
}

void RecordItemEffectBattle(u32 battlerId, u32 itemEffect)
{
    // Kleen | A staged transfer can leave the slot empty until move end.
    // Never attach an old effect to that empty slot. Frisk can also show
    // an item with no passive effect, so remember its identity separately.
    struct AiPartyMon *known = &AI_PARTY->mons[GetBattlerSide(battlerId)][gBattlerPartyIndexes[battlerId]];
    known->item = gBattleMons[battlerId].item;
    if (known->item == ITEM_NONE)
        itemEffect = HOLD_EFFECT_NONE;
    BATTLE_HISTORY->itemEffects[battlerId] = itemEffect;
    known->heldEffect = itemEffect;
}

void ClearBattlerItemEffectHistory(u32 battlerId)
{
    BATTLE_HISTORY->itemEffects[battlerId] = 0;
}

void SaveBattlerData(u32 battlerId)
{
    if (!AI_PARTY->viewDepth && !BattlerHasAi(battlerId))
    {
        u32 i;

        AI_THINKING_STRUCT->saved[battlerId].innate = gBattleMons[battlerId].innate; /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
        AI_THINKING_STRUCT->saved[battlerId].ability = gBattleMons[battlerId].ability;
        AI_THINKING_STRUCT->saved[battlerId].heldItem = gBattleMons[battlerId].item;
        AI_THINKING_STRUCT->saved[battlerId].species = gBattleMons[battlerId].species;
        for (i = 0; i < 4; i++)
            AI_THINKING_STRUCT->saved[battlerId].moves[i] = gBattleMons[battlerId].moves[i];
    }
    // Save and restore types even for AI controlled battlers in case it gets changed during move evaluation process.
    AI_THINKING_STRUCT->saved[battlerId].types[0] = gBattleMons[battlerId].type1;
    AI_THINKING_STRUCT->saved[battlerId].types[1] = gBattleMons[battlerId].type2;
}

static bool32 ShouldFailForIllusion(u32 illusionSpecies, u32 battlerId)
{
    const struct RoguePokemonProfile *profile = &gRoguePokemonProfiles[illusionSpecies];
    u32 i, j;

    if (BATTLE_HISTORY->abilities[battlerId] == ABILITY_ILLUSION
        || AI_PARTY->mons[GetBattlerSide(battlerId)][gBattlerPartyIndexes[battlerId]].ability == ABILITY_ILLUSION)
        return FALSE;

    // Kleen | The history stores move IDs. CanSpeciesLearnTM takes an item
    // ID, so passing a move there could expose a perfectly legal disguise.
    // Rogue puts machine moves and tutors together in the same profile.
    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        u32 move = BATTLE_HISTORY->usedMoves[battlerId][i];
        if (move == MOVE_NONE || move == MOVE_UNAVAILABLE)
            continue;
        if (profile->levelUpMoves && CanSpeciesLearnMoveByLevelup(illusionSpecies, move))
            continue;
        if (profile->tutorMoves == NULL)
            return FALSE;
        for (j = 0; profile->tutorMoves[j] != MOVE_NONE; j++)
            if (profile->tutorMoves[j] == move)
                break;
        if (profile->tutorMoves[j] == MOVE_NONE)
            return FALSE;
    }

    return TRUE;
}

// Kleen | Inspect the disguise already shown on entry. Calling the normal
// lazy getter while scoring moves can set up Illusion on a simulated switch,
// changing the real battler's party pointer before the switch even happens.
static struct Pokemon *AI_GetIllusionDisguise(u32 battlerId)
{
    const struct Illusion *illusion = &gBattleStruct->illusion[battlerId];
    u32 species;

    if (!illusion->on || illusion->broken || illusion->mon == NULL || IsAiBattlerAware(battlerId))
        return NULL;
    species = GetMonData(illusion->mon, MON_DATA_SPECIES, NULL);  /* MON_DATA_ACCESS */
    if (species == SPECIES_NONE || species >= NUM_SPECIES || !ShouldFailForIllusion(species, battlerId))
        return NULL;
    return illusion->mon;
}

void SetBattlerData(u32 battlerId)
{
    // When the turn view is already installed, all moves and targets
    // share its observations, including the expensive Illusion check.
    if (!AI_PARTY->viewDepth && !IsAiBattlerAware(battlerId))
    {
        struct BattlePokemon *mon = &gBattleMons[battlerId];
        u32 side = GetBattlerSide(battlerId);
        const struct AiPartyMon *known = &AI_PARTY->mons[side][gBattlerPartyIndexes[battlerId]];
        struct Pokemon *disguise = AI_GetIllusionDisguise(battlerId);

        if (disguise != NULL)
        {
            // Kleen | Either party member can have custom types. Keep visible
            // battle changes such as Soak and leave the third type and Tera
            // alone. RestoreBattlerData rolls back the preview after scoring.
            if (gBattleMons[battlerId].type1 == GetMonDataFromBattler(battlerId, MON_DATA_TYPE1)
                && gBattleMons[battlerId].type2 == GetMonDataFromBattler(battlerId, MON_DATA_TYPE2))
            {
                gBattleMons[battlerId].type1 = GetMonData(disguise, MON_DATA_TYPE1, NULL);  /* MON_DATA_ACCESS */
                gBattleMons[battlerId].type2 = GetMonData(disguise, MON_DATA_TYPE2, NULL);
            }
            gBattleMons[battlerId].species = GetMonData(disguise, MON_DATA_SPECIES, NULL);
        }

        // Kleen | Observations are packed in discovery order. If slot four
        // was used first it is observation zero. Masking the real moves by
        // this index would reveal the unused move in slot one instead.
        memcpy(mon->moves, BATTLE_HISTORY->usedMoves[battlerId], sizeof(mon->moves));
        mon->ability = AI_DecideKnownAbilityForTurn(battlerId);
        mon->innate = known->innate; /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
        if (known->item != mon->item)
            mon->item = ITEM_NONE;
    }
}

// Kleen | Several lower-level damage, priority and switch helpers read
// gBattleMons directly. Give all of them the same view as the score table.
// Never put estimates in the save or in party data. Synchronous callers
// restore the exact live battlers before returning to the controllers.
void AI_BeginTurnView(struct AiTurnView *view)
{
    u32 battler, i;
    view->count = 0;
    if (AI_PARTY->viewDepth)
    {
        ++AI_PARTY->viewDepth;
        return;
    }
    view->queuedMax = gBattleStruct->dynamax.toDynamax;
    view->queuedTera = gBattleStruct->tera.toTera;
    for (battler = 0; battler < gBattlersCount; ++battler)
    {
        struct BattlePokemon *mon = &gBattleMons[battler];
        if (GetBattlerSide(battler) != B_SIDE_PLAYER || BattlerHasAi(battler)
            || !IsBattlerAlive(battler) || gBattlerPartyIndexes[battler] >= PARTY_SIZE)
            continue;

        // A transformation is public after it happens. The pending
        // command selected on a controller is never a prediction input.
        gBattleStruct->dynamax.toDynamax &= ~gBitTable[battler];
        gBattleStruct->tera.toTera &= ~gBitTable[battler];
        view->queuedZ[view->count] = gBattleStruct->zmove.toBeUsed[battler];
        gBattleStruct->zmove.toBeUsed[battler] = MOVE_NONE;
        // Encore needs the original slot, even behind a damaging Z-Move.
        // For prediction, require an actual observation of that move on
        // this turn. An earlier reveal doesn't identify this turn's base.
        u32 last = view->lastMoves[view->count] = gLastMoves[battler];
        u32 index = BATTLE_HISTORY->moveHistoryIndex[battler];
        if (!IsReusableAiMove(last) || last != BATTLE_HISTORY->moveHistory[battler][index]
            || GetMoveSlot(BATTLE_HISTORY->usedMoves[battler], last) >= MAX_MON_MOVES)
            gLastMoves[battler] = MOVE_NONE;
        view->slots[view->count] = battler;
        view->actual[view->count++] = *mon;
        SetBattlerData(battler);
        // Exact remaining PP, IVs, EVs and nature are private. Use neutral
        // untrained stats from the visible species, including an intact disguise.
        for (i = 0; i < MAX_MON_MOVES; ++i)
            mon->pp[i] = mon->moves[i] ? 1 : 0;
        const struct SpeciesInfo *info = &gSpeciesInfo[mon->species];
        mon->attack = 2 * info->baseAttack * mon->level / 100 + 5;
        mon->defense = 2 * info->baseDefense * mon->level / 100 + 5;
        mon->spAttack = 2 * info->baseSpAttack * mon->level / 100 + 5;
        mon->spDefense = 2 * info->baseSpDefense * mon->level / 100 + 5;
        mon->speed = 2 * info->baseSpeed * mon->level / 100 + 5;
    }
    ++AI_PARTY->viewDepth;
}

void AI_EndTurnView(const struct AiTurnView *view)
{
    u32 i;
    if (--AI_PARTY->viewDepth)
        return;
    gBattleStruct->dynamax.toDynamax = view->queuedMax;
    gBattleStruct->tera.toTera = view->queuedTera;
    for (i = 0; i < view->count; ++i)
    {
        gLastMoves[view->slots[i]] = view->lastMoves[i];
        gBattleStruct->zmove.toBeUsed[view->slots[i]] = view->queuedZ[i];
        gBattleMons[view->slots[i]] = view->actual[i];
    }
}

void RestoreBattlerData(u32 battlerId)
{
    if (!AI_PARTY->viewDepth && !BattlerHasAi(battlerId))
    {
        u32 i;

        gBattleMons[battlerId].innate = AI_THINKING_STRUCT->saved[battlerId].innate; /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
        gBattleMons[battlerId].ability = AI_THINKING_STRUCT->saved[battlerId].ability;
        gBattleMons[battlerId].item = AI_THINKING_STRUCT->saved[battlerId].heldItem;
        gBattleMons[battlerId].species = AI_THINKING_STRUCT->saved[battlerId].species;
        for (i = 0; i < 4; i++)
            gBattleMons[battlerId].moves[i] = AI_THINKING_STRUCT->saved[battlerId].moves[i];
    }
    gBattleMons[battlerId].type1 = AI_THINKING_STRUCT->saved[battlerId].types[0];
    gBattleMons[battlerId].type2 = AI_THINKING_STRUCT->saved[battlerId].types[1];
}

u32 GetHealthPercentage(u32 battlerId)
{
    return (u32)((100 * gBattleMons[battlerId].hp) / gBattleMons[battlerId].maxHP);
}

bool32 AtMaxHp(u32 battlerId)
{
    if (AI_DATA->hpPercents[battlerId] == 100)
        return TRUE;
    return FALSE;
}

bool32 IsBattlerTrapped(u32 battler, bool32 checkSwitch)
{
    u32 holdEffect = AI_DATA->holdEffects[battler];

    if (IsCommanderActive(battler))
        return TRUE;

    if (B_GHOSTS_ESCAPE >= GEN_6 && IS_BATTLER_OF_TYPE(battler, TYPE_GHOST))
        return FALSE;
    if (checkSwitch && holdEffect == HOLD_EFFECT_SHED_SHELL)
        return FALSE;
    else if (!checkSwitch && BattlerHasTrait(battler, ABILITY_RUN_AWAY))  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
        return FALSE;
    else if (!checkSwitch && holdEffect == HOLD_EFFECT_CAN_ALWAYS_RUN)
        return FALSE;
    else if (gBattleMons[battler].status2 & (STATUS2_ESCAPE_PREVENTION | STATUS2_WRAPPED))
        return TRUE;
    else if (gStatuses3[battler] & (STATUS3_ROOTED | STATUS3_SKY_DROPPED))
        return TRUE;
    else if (gFieldStatuses & STATUS_FIELD_FAIRY_LOCK)
        return TRUE;
    else if (IsAbilityPreventingEscape(battler))
        return TRUE;

    return FALSE;
}

u32 GetTotalBaseStat(u32 species)
{
    return gSpeciesInfo[species].baseHP
        + gSpeciesInfo[species].baseAttack
        + gSpeciesInfo[species].baseDefense
        + gSpeciesInfo[species].baseSpeed
        + gSpeciesInfo[species].baseSpAttack
        + gSpeciesInfo[species].baseSpDefense;
}

bool32 IsTruantMonVulnerable(u32 battlerAI, u32 opposingBattler)
{
    int i;

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        u32 move = gBattleResources->battleHistory->usedMoves[opposingBattler][i];
        if (gBattleMoves[move].effect == EFFECT_PROTECT && move != MOVE_ENDURE)
            return TRUE;
        if (gBattleMoves[move].effect == EFFECT_SEMI_INVULNERABLE && AI_WhoStrikesFirst(battlerAI, opposingBattler, GetAIChosenMove(battlerAI)) == AI_IS_SLOWER)
            return TRUE;
    }
    return FALSE;
}

// move checks
bool32 IsAffectedByPowder(u32 battler, u32 ability, u32 holdEffect)
{
    if (HasTraitWithAbility(battler, ability, ABILITY_OVERCOAT)  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
        || (B_POWDER_GRASS >= GEN_6 && IS_BATTLER_OF_TYPE(battler, TYPE_GRASS))
        || holdEffect == HOLD_EFFECT_SAFETY_GOGGLES)
        return FALSE;
    return TRUE;
}

// This function checks if all physical/special moves are either unusable or unreasonable to use.
// Consider a pokemon boosting their attack against a ghost pokemon having only normal-type physical attacks.
bool32 MovesWithSplitUnusable(u32 attacker, u32 target, u32 split)
{
    s32 i, moveType;
    u32 usable = 0;
    u32 unusable = AI_DATA->moveLimitations[attacker];
    u16 *moves = GetMovesArray(attacker);

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (moves[i] != MOVE_NONE
            && moves[i] != MOVE_UNAVAILABLE
            && GetBattleMoveSplit(moves[i]) == split
            && !(unusable & gBitTable[i]))
        {
            SetTypeBeforeUsingMove(moves[i], attacker);
            GET_MOVE_TYPE(moves[i], moveType);
            if (CalcTypeEffectivenessMultiplier(moves[i], moveType, attacker, target, AI_DATA->abilities[target], FALSE) != 0)
                usable |= gBitTable[i];
        }
    }

    return (usable == 0);
}

// To save computation time this function has 2 variants. One saves, sets and restores battlers, while the other doesn't.
// A prediction runs outside the live turn order. Apply the same breakable  [AI_TRAIT_CHECKS]
// ability list locally, then restore both slots before scoring the next move.
struct PredictedTraits
{
    u16 primary, innate, estimate;  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
};

static struct PredictedTraits PredictTargetTraits(u32 attacker, u32 target, u32 move)
{
    struct BattlePokemon *mon = &gBattleMons[target];
    struct PredictedTraits saved = {mon->ability, mon->innate, AI_DATA->abilities[target]};
    if (attacker != target && DoesBattlerIgnoreAbilityChecks(attacker, AI_DATA->abilities[attacker], move))
    {
        if (IsMoldBreakerAffected(saved.primary))  /* AI_TRAIT_CHECKS TRAIT_SUPPRESSION */
            mon->ability = ABILITY_NONE;
        if (IsMoldBreakerAffected(saved.innate))
            mon->innate = ABILITY_NONE;
        if (IsMoldBreakerAffected(saved.estimate))
            AI_DATA->abilities[target] = ABILITY_NONE;
    }
    return saved;
}

static void RestoreTargetTraits(u32 target, struct PredictedTraits saved)  /* AI_TRAIT_CHECKS */
{
    gBattleMons[target].ability = saved.primary;
    gBattleMons[target].innate = saved.innate;  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
    AI_DATA->abilities[target] = saved.estimate;
}

s32 AI_CalcDamageSaveBattlers(u32 move, u32 battlerAtk, u32 battlerDef, u8 *typeEffectiveness, bool32 considerZPower)
{
    SaveBattlerData(battlerAtk);
    SaveBattlerData(battlerDef);
    return AI_CalcDamage(move, battlerAtk, battlerDef, typeEffectiveness, considerZPower, AI_GetWeather(AI_DATA));
}

static inline s32 LowestRollDmg(s32 dmg)
{
    dmg *= 100 - 15;
    dmg /= 100;
    return dmg;
}

// Kleen | The ice charge happens before damage, even with a Power Herb
// or a field shortcut. Predict the stage without running a stat script.
static s8 PredictIceChargeStage(u32 battler, u32 stat)
{
    u32 ability = AI_DATA->abilities[battler];
    s32 stage = gBattleMons[battler].statStages[stat];
    s32 amount = HasTraitWithAbility(battler, ability, ABILITY_SIMPLE) ? 2 : 1;

    if (HasTraitWithAbility(battler, ability, ABILITY_SHEER_FORCE))
        return stage;
    if (!HasTraitWithAbility(battler, ability, ABILITY_CONTRARY))
        return min(MAX_STAT_STAGE, stage + amount);

    // ChangeStatBuffs treats the reversed secondary as a drop.
    if (gSideTimers[GetBattlerSide(battler)].mistTimer || IsFlowerVeilProtected(battler)
        || (stat == STAT_ATK && HasTraitWithAbility(battler, ability, ABILITY_HYPER_CUTTER))
        || HasTraitWithAbility(battler, ability, ABILITY_SHIELD_DUST)
        || AI_DATA->holdEffects[battler] == HOLD_EFFECT_COVERT_CLOAK)
        return stage;
    return max(MIN_STAT_STAGE, stage - amount);
}

// Kleen | Estimate the move with the same offensive category as the live attack. Absolute
// Zero can favor Attack on one Kyurem and Special Attack on another.
// Kleen | Match the move canceller and the status scripts. This runs
// inside the masked turn view for BOTH attacking directions. Real terrain
// protects its occupants. Personal Electric Terrain never protects a side.
// Call only with a resolved attack, so Max Strike is not Extreme Speed.
static bool32 FieldStopsMove(u32 atk, u32 def, u32 move)
{
    u32 effect = gBattleMoves[move].effect;
    u32 target = gBattleMoves[move].target;

    // Steel Roller needs a removable field. Ice Spinner has the same
    // effect code but still hits an empty field.
    if (effect == EFFECT_HIT_SET_REMOVE_TERRAIN
        && gBattleMoves[move].argument == ARG_TRY_REMOVE_TERRAIN_FAIL)
        return !(gFieldStatuses & STATUS_FIELD_TERRAIN_ANY);

    if (effect == EFFECT_EXPLOSION && (HasTraitWithAbility(atk, AI_DATA->abilities[atk], ABILITY_DAMP)
        || (!DoesBattlerIgnoreAbilityChecks(atk, AI_DATA->abilities[atk], move) && IsAbilityOnField(ABILITY_DAMP))))
        return TRUE;

    if (!(gFieldStatuses & STATUS_FIELD_TERRAIN_ANY))
        return FALSE;
    // Repeating a terrain move fails, even on its last turn. Attacks
    // such as Max Lightning still do damage with their own field up.
    if (effect == EFFECT_GRASSY_TERRAIN)
        return (gFieldStatuses & STATUS_FIELD_GRASSY_TERRAIN) != 0;
    if (effect == EFFECT_PSYCHIC_TERRAIN)
        return (gFieldStatuses & STATUS_FIELD_PSYCHIC_TERRAIN) != 0;
    if (effect == EFFECT_ELECTRIC_TERRAIN)
        return (gFieldStatuses & STATUS_FIELD_ELECTRIC_TERRAIN) != 0;
    if (effect == EFFECT_MISTY_TERRAIN)
        return (gFieldStatuses & STATUS_FIELD_MISTY_TERRAIN) != 0;
    if (effect == EFFECT_REST)
        return AI_IsTerrainAffected(atk, STATUS_FIELD_ELECTRIC_TERRAIN | STATUS_FIELD_MISTY_TERRAIN);
    if ((target & (MOVE_TARGET_USER | MOVE_TARGET_ALLY | MOVE_TARGET_OPPONENTS_FIELD | MOVE_TARGET_USER_OR_SELECTED))
        || GetBattlerSide(atk) == GetBattlerSide(def))
        return FALSE;

    if (gFieldStatuses & STATUS_FIELD_PSYCHIC_TERRAIN)
    {
        // Priority includes Prankster, Triage and Gale Wings. Suppress the
        // live queue during this hypothetical lookup and restore its latch.
        bool8 elevated = gProtectStructs[atk].pranksterElevated;
        u16 queued = gBattleStruct->zmove.toBeUsed[atk];
        s8 priority;
        gBattleStruct->zmove.toBeUsed[atk] = MOVE_NONE;
        priority = GetMovePriority(atk, move);
        gBattleStruct->zmove.toBeUsed[atk] = queued;
        gProtectStructs[atk].pranksterElevated = elevated;
        return priority > 0 && AI_IsBattlerGrounded(def);
    }
    // Never discard the damage part of a move just because its secondary
    // status is blocked. Toxic Thread, for instance, can still lower Speed.
    if (!IS_MOVE_STATUS(move))
        return FALSE;
    if (effect == EFFECT_SLEEP || effect == EFFECT_DARK_VOID || effect == EFFECT_YAWN)
        return AI_IsTerrainAffected(def, STATUS_FIELD_ELECTRIC_TERRAIN | STATUS_FIELD_MISTY_TERRAIN);
    if (IsNonVolatileStatusMoveEffect(effect) || IsConfusionMoveEffect(effect) || effect == EFFECT_PSYCHO_SHIFT)
        return AI_IsTerrainAffected(def, STATUS_FIELD_MISTY_TERRAIN);
    return FALSE;
}

s32 AI_CalcDamage(u32 move, u32 battlerAtk, u32 battlerDef, u8 *typeEffectiveness, bool32 considerZPower, u32 weather)
{
    s32 dmg, moveType;
    uq4_12_t effectivenessMultiplier;
    bool32 toggledDynamax = FALSE;
    bool32 toggledTera = FALSE;
    u16 savedSpecies = gBattleMons[battlerAtk].species;
    struct AiLogicData *aiData = AI_DATA;

    struct PredictedTraits savedTraits;  /* AI_TRAIT_CHECKS */
    u32 savedType = gBattleStruct->dynamicMoveType;
    u8 savedSlide = gBattleStruct->trainerSlideFirstSTABMoveMsgState;
    // Kleen | Protean clears any added type as well as replacing types
    // one and two. The shared prediction snapshot holds only the first two.
    u8 savedThirdType = gBattleMons[battlerAtk].type3;
    struct ZMoveData savedZ = gBattleStruct->zmove;
    u16 savedBaseMove = gBattleStruct->dynamax.baseMove[battlerAtk];
    u8 savedSplit = gBattleStruct->dynamax.activeSplit;
    bool32 savedCategory = gBattleStruct->swapDamageCategory;
    SetBattlerData(battlerAtk);
    SetBattlerData(battlerDef);

    // Kleen | Estimate the actual attack, including signature power, without
    // erasing a queued base move or changing the other battler's preview.
    gBattleStruct->zmove.active = FALSE;
    gBattleStruct->swapDamageCategory = FALSE;
    // Kleen | Max Guard and Max attacks replace the base effect entirely.
    // Score each candidate with its own power and damage category without
    // borrowing the live attacker's selected move or changing its queue.
    if ((AI_DATA->shouldDynamax[battlerAtk] || ShouldUseMaxMove(battlerAtk, move))
        && !IsMaxMove(move) && !IsZMove(move) && move != MOVE_STRUGGLE)
    {
        gBattleStruct->dynamax.baseMove[battlerAtk] = move;
        gBattleStruct->dynamax.activeSplit = gBattleMoves[move].split;
        move = GetMaxMoveForSelection(battlerAtk, move);
    }
    else if (gBattleMoves[move].effect == EFFECT_NATURE_POWER)
    {
        // Kleen | Check the crystal against Nature Power before resolving
        // terrain. The saved Z state below keeps predictions out of the queue.
        u16 calledMove = GetNaturePowerMoveForBattler(battlerAtk, aiData->abilities[battlerAtk]);  /* AI_TRAIT_CHECKS PERSONAL_TERRAIN */
        move = considerZPower && IsViableZMove(battlerAtk, move)
            ? ActivateCalledZMove(battlerAtk, calledMove) : calledMove;
    }
    else if (considerZPower && !IS_MOVE_STATUS(move) && IsViableZMove(battlerAtk, move))
    {
        gBattleStruct->zmove.baseMoves[battlerAtk] = move;
        gBattleStruct->zmove.active = TRUE;
        gBattleStruct->zmove.activeSplit = gBattleStruct->zmove.chosenZMove == MOVE_LIGHT_THAT_BURNS_THE_SKY
            ? GetSplitBasedOnStats(battlerAtk) : gBattleMoves[move].split;
        move = gBattleStruct->zmove.chosenZMove;
    }
    else if (gBattleMoves[move].effect == EFFECT_PHOTON_GEYSER || move == MOVE_ABSOLUTE_ZERO)  /* ABSOLUTE_ZERO_ATTACK AI_TRAIT_CHECKS */
        gBattleStruct->swapDamageCategory = (GetSplitBasedOnStats(battlerAtk) == SPLIT_PHYSICAL);

    // Temporarily enable other gimmicks for damage calcs if planned
    if (AI_DATA->shouldDynamax[battlerAtk] && !gBattleStruct->dynamax.dynamaxed[battlerAtk])
    {
        toggledDynamax = TRUE;
        gBattleStruct->dynamax.dynamaxed[battlerAtk] = TRUE;
    }
    if (AI_DATA->shouldTerastal[battlerAtk] && !IsTerastallized(battlerAtk))
    {
        toggledTera = TRUE;
        // Kleen | Starstorm reads the actual form for its type, category
        // and spread penalty. Change it only for this damage calculation.
        if (savedSpecies == SPECIES_TERAPAGOS_TERASTAL && GetBattlerTeraType(battlerAtk) == TYPE_STELLAR)
            gBattleMons[battlerAtk].species = SPECIES_TERAPAGOS_STELLAR;
        gBattleStruct->tera.isTerastallized[GetBattlerSide(battlerAtk)] |= gBitTable[gBattlerPartyIndexes[battlerAtk]];
    }

    // Kleen | Check the projected form before choosing Attack or Sp. Atk.
    // Normal Tera Blast is always special before Terastallization.
    if ((move == MOVE_TERA_BLAST && IsTerastallized(battlerAtk))
        || (move == MOVE_TERA_STARSTORM && gBattleMons[battlerAtk].species == SPECIES_TERAPAGOS_STELLAR))
        gBattleStruct->swapDamageCategory = GetSplitBasedOnStats(battlerAtk) == SPLIT_PHYSICAL;

    savedTraits = PredictTargetTraits(battlerAtk, battlerDef, move);
    gBattleStruct->dynamicMoveType = 0;
    SetTypeBeforeUsingMove(move, battlerAtk);
    GET_MOVE_TYPE(move, moveType);

    // A blocked attack cannot earn a KO bonus, including in switch
    // predictions. Still run the shared cleanup below to restore both mons.
    if (FieldStopsMove(battlerAtk, battlerDef, move))
        effectivenessMultiplier = 0;
    else
        effectivenessMultiplier = CalcTypeEffectivenessMultiplier(move, moveType, battlerAtk, battlerDef, aiData->abilities[battlerDef], FALSE);
    // Kleen | Immunities must bypass both fixed damage and the minimum
    // damage floor. A Ghost disguise cannot be KO'd by Tackle at 1 HP.
    if (gBattleMoves[move].power && effectivenessMultiplier != 0)
    {
        s32 critChanceIndex, normalDmg, fixedBasePower, n;
        s8 *chargeStage = NULL;
        s8 savedStage = 0;

        ProteanTryChangeType(battlerAtk, aiData->abilities[battlerAtk], move, moveType);
        // Certain moves like Rollout calculate damage based on values which change during the move execution, but before calling dmg calc.
        switch (gBattleMoves[move].effect)
        {
        case EFFECT_BEAT_UP:
            // Estimate the visible hit only. The normal formula walks
            // party data, including the player's unrevealed bench.
            fixedBasePower = IsAiBattlerAware(battlerAtk) ? 0
                : 5 + gSpeciesInfo[gBattleMons[battlerAtk].species].baseAttack / 10;
            break;
        case EFFECT_ROLLOUT:
            n = gDisableStructs[battlerAtk].rolloutTimer - 1;
            fixedBasePower = CalcRolloutBasePower(battlerAtk, gBattleMoves[move].power, n < 0 ? 5 : n);
            break;
        case EFFECT_FURY_CUTTER:
            fixedBasePower = CalcFuryCutterBasePower(gBattleMoves[move].power, min(gDisableStructs[battlerAtk].furyCutterCounter + 1, 5));
            break;
        default:
            fixedBasePower = 0;
            break;
        }
        // Kleen | Use the resolved move so Max and Z attacks never inherit
        // the boost. On the release turn the live stage already includes it.
        if ((move == MOVE_ICE_BURN || move == MOVE_FREEZE_SHOCK)
            && BattleTweakEnabled(TWEAK_ICE_CHARGE)
            && !(gBattleMons[battlerAtk].status2 & STATUS2_MULTIPLETURNS))
        {
            u32 stat = move == MOVE_ICE_BURN ? STAT_SPATK : STAT_ATK;
            chargeStage = &gBattleMons[battlerAtk].statStages[stat];
            savedStage = *chargeStage;
            *chargeStage = PredictIceChargeStage(battlerAtk, stat);
        }
        normalDmg = CalculateMoveDamageVars(move, battlerAtk, battlerDef, moveType, fixedBasePower,
                                             effectivenessMultiplier, weather, FALSE,
                                             aiData->holdEffects[battlerAtk], aiData->holdEffects[battlerDef],
                                             aiData->abilities[battlerAtk], aiData->abilities[battlerDef]);

        critChanceIndex = CalcCritChanceStageArgs(battlerAtk, battlerDef, move, FALSE, aiData->abilities[battlerAtk], aiData->abilities[battlerDef], aiData->holdEffects[battlerAtk]);
        if (critChanceIndex > 1) // Consider crit damage only if a move has at least +1 crit chance
        {
            s32 critDmg = CalculateMoveDamageVars(move, battlerAtk, battlerDef, moveType, fixedBasePower,
                                             effectivenessMultiplier, weather, TRUE,
                                             aiData->holdEffects[battlerAtk], aiData->holdEffects[battlerDef],
                                             aiData->abilities[battlerAtk], aiData->abilities[battlerDef]);
            u32 critChance = GetCritHitChance(critChanceIndex);
            // With critChance getting closer to 1, dmg gets closer to critDmg.
            dmg = LowestRollDmg((critDmg + normalDmg * (critChance - 1)) / (critChance));
        }
        else
        {
            dmg = LowestRollDmg(normalDmg);
        }
        if (chargeStage != NULL)
            *chargeStage = savedStage;

        if (!gBattleStruct->zmove.active)
        {
            // Handle dynamic move damage
            switch (gBattleMoves[move].effect)
            {
            case EFFECT_LEVEL_DAMAGE:
            case EFFECT_PSYWAVE:
                dmg = gBattleMons[battlerAtk].level * (HasTraitWithAbility(battlerAtk, aiData->abilities[battlerAtk], ABILITY_PARENTAL_BOND) ? 2 : 1);  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
                break;
            case EFFECT_DRAGON_RAGE:
                dmg = 40 * (HasTraitWithAbility(battlerAtk, aiData->abilities[battlerAtk], ABILITY_PARENTAL_BOND) ? 2 : 1);
                break;
            case EFFECT_SONICBOOM:
                dmg = 20 * (HasTraitWithAbility(battlerAtk, aiData->abilities[battlerAtk], ABILITY_PARENTAL_BOND) ? 2 : 1);
                break;
            case EFFECT_MULTI_HIT:
                dmg *= (HasTraitWithAbility(battlerAtk, aiData->abilities[battlerAtk], ABILITY_SKILL_LINK) ? 5 : 3);
                break;
            case EFFECT_ENDEAVOR:
                // If target has less HP than user, Endeavor does no damage
                dmg = max(0, gBattleMons[battlerDef].hp - gBattleMons[battlerAtk].hp);
                break;
            case EFFECT_SUPER_FANG:
                dmg = (HasTraitWithAbility(battlerAtk, aiData->abilities[battlerAtk], ABILITY_PARENTAL_BOND)
                    ? max(2, gBattleMons[battlerDef].hp * 3 / 4)
                    : max(1, gBattleMons[battlerDef].hp / 2));
                break;
            case EFFECT_FINAL_GAMBIT:
                dmg = gBattleMons[battlerAtk].hp;
                break;
            case EFFECT_BEAT_UP:
                if (B_BEAT_UP >= GEN_5 && IsAiBattlerAware(battlerAtk))
                {
                    u32 partyCount = CalculatePartyCount(GetBattlerParty(battlerAtk));
                    u32 i;
                    u8 savedSlot = gBattleStruct->beatUpSlot;
                    gBattleStruct->beatUpSlot = 0;
                    dmg = 0;
                    for (i = 0; i < partyCount; i++) {
                        dmg += CalculateMoveDamage(move, battlerAtk, battlerDef, moveType, 0, FALSE, FALSE, FALSE);
                    }
                    gBattleStruct->beatUpSlot = savedSlot;
                }
                break;
            }

            // Handle other multi-strike moves
            if (gBattleMoves[move].strikeCount > 1 && gBattleMoves[move].effect != EFFECT_TRIPLE_KICK)
                dmg *= gBattleMoves[move].strikeCount;
            else if (move == MOVE_WATER_SHURIKEN && gBattleMons[battlerAtk].species == SPECIES_GRENINJA_ASH)
                dmg *= 3;

            if (dmg == 0)
                dmg = 1;
        }
    }
    else
    {
        dmg = 0;
    }

    RestoreTargetTraits(battlerDef, savedTraits);  /* AI_TRAIT_CHECKS */
    gBattleStruct->dynamicMoveType = savedType;
    // Kleen | The type checker also signals trainer dialogue. Only a
    // real hit should count toward that trigger.
    gBattleStruct->trainerSlideFirstSTABMoveMsgState = savedSlide;
    RestoreBattlerData(battlerAtk);
    RestoreBattlerData(battlerDef);
    gBattleMons[battlerAtk].type3 = savedThirdType;

    // convert multiper to AI_EFFECTIVENESS_xX
    *typeEffectiveness = AI_GetEffectiveness(effectivenessMultiplier);

    gBattleStruct->swapDamageCategory = savedCategory;
    gBattleStruct->dynamax.baseMove[battlerAtk] = savedBaseMove;
    gBattleStruct->dynamax.activeSplit = savedSplit;
    gBattleStruct->zmove = savedZ;
    if (toggledDynamax)
        gBattleStruct->dynamax.dynamaxed[battlerAtk] = FALSE;
    if (toggledTera)
    {
        gBattleMons[battlerAtk].species = savedSpecies;
        gBattleStruct->tera.isTerastallized[GetBattlerSide(battlerAtk)] &= ~(gBitTable[gBattlerPartyIndexes[battlerAtk]]);
    }

    return dmg;
}

bool32 AI_IsDamagedByRecoil(u32 battler)
{
    u32 ability = AI_DATA->abilities[battler];
    if (HasTraitWithAbility(battler, ability, ABILITY_MAGIC_GUARD) || HasTraitWithAbility(battler, ability, ABILITY_ROCK_HEAD))  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
        return FALSE;
    return TRUE;
}

// Decide whether move having an additional effect for .
static bool32 AI_IsMoveEffectInPlus(u32 battlerAtk, u32 battlerDef, u32 move, s32 noOfHitsToKo)
{
    u32 i;
    u32 abilityDef = AI_DATA->abilities[battlerDef];
    u32 abilityAtk = AI_DATA->abilities[battlerAtk];

    switch (gBattleMoves[move].effect)
    {
    case EFFECT_HIT:
    default:
        return FALSE;
    case EFFECT_PARALYZE_HIT:
        if (AI_CanParalyze(battlerAtk, battlerDef, abilityDef, move, MOVE_NONE))
            return TRUE;
        break;
    case EFFECT_BURN_HIT:
        if (AI_CanBurn(battlerAtk, battlerDef, abilityDef, BATTLE_PARTNER(battlerAtk), move, MOVE_NONE))
            return TRUE;
        break;
    case EFFECT_POISON_HIT:
    case EFFECT_POISON_FANG:
        if (AI_CanPoison(battlerAtk, battlerDef, abilityDef, move, MOVE_NONE))
            return TRUE;
        break;
    case EFFECT_FREEZE_HIT:
        if (AI_CanGetFrostbite(battlerDef, abilityDef))
            return TRUE;
        break;
    case EFFECT_CONFUSE_HIT:
        if (AI_CanConfuse(battlerAtk, battlerDef, abilityDef, BATTLE_PARTNER(battlerAtk), move, MOVE_NONE))
            return TRUE;
        break;
    case EFFECT_FLINCH_STATUS:
        switch (gBattleMoves[move].argument)
        {
        case STATUS1_PARALYSIS:
            if (AI_CanParalyze(battlerAtk, battlerDef, abilityDef, move, MOVE_NONE))
                return TRUE;
            break;
        case STATUS1_BURN:
            if (AI_CanBurn(battlerAtk, battlerDef, abilityDef, BATTLE_PARTNER(battlerAtk), move, MOVE_NONE))
                return TRUE;
            break;
        case STATUS1_FREEZE:
            if (AI_CanGetFrostbite(battlerDef, abilityDef))
                return TRUE;
            break;
        }
        // fallthrough
    case EFFECT_FLINCH_HIT:
        if (ShouldTryToFlinch(battlerAtk, battlerDef, abilityAtk, abilityDef, move))
            return TRUE;
        break;
    case EFFECT_HIT_ESCAPE:
        if (CountUsablePartyMons(battlerAtk) != 0 && ShouldPivot(battlerAtk, battlerDef, abilityDef, move, AI_THINKING_STRUCT->movesetIndex))
            return TRUE;
        break;
    case EFFECT_ATTACK_UP_HIT:
    case EFFECT_FELL_STINGER:
        if (BattlerStatCanRise(battlerAtk, abilityAtk, STAT_ATK))
            return TRUE;
        break;
    case EFFECT_DEFENSE_UP2_HIT:
    case EFFECT_DEFENSE_UP_HIT:
        if (BattlerStatCanRise(battlerAtk, abilityAtk, STAT_DEF))
            return TRUE;
        break;
    case EFFECT_SPEED_UP_HIT:
        if (BattlerStatCanRise(battlerAtk, abilityAtk, STAT_SPEED))
            return TRUE;
        break;
    case EFFECT_SPECIAL_ATTACK_UP_HIT:
        if (BattlerStatCanRise(battlerAtk, abilityAtk, STAT_SPATK))
            return TRUE;
        break;
    case EFFECT_ATTACK_DOWN_HIT:
        if (ShouldLowerStat(battlerDef, abilityDef, STAT_ATK) && !HasTraitWithAbility(battlerDef, abilityDef, ABILITY_HYPER_CUTTER) && noOfHitsToKo != 1)  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
            return TRUE;
        break;
    case EFFECT_DEFENSE_DOWN_HIT:
        if (ShouldLowerStat(battlerDef, abilityDef, STAT_DEF) && noOfHitsToKo != 1)
            return TRUE;
        break;
    case EFFECT_BULLDOZE:
    case EFFECT_SPEED_DOWN_HIT:
        if (ShouldLowerStat(battlerDef, abilityDef, STAT_SPEED) && noOfHitsToKo != 1)
            return TRUE;
        break;
    case EFFECT_SPECIAL_ATTACK_DOWN_HIT:
        if (ShouldLowerStat(battlerDef, abilityDef, STAT_SPATK) && noOfHitsToKo != 1)
            return TRUE;
        break;
    case EFFECT_SPECIAL_DEFENSE_DOWN_HIT:
    case EFFECT_SPECIAL_DEFENSE_DOWN_HIT_2:
        if (ShouldLowerStat(battlerDef, abilityDef, STAT_SPDEF) && noOfHitsToKo != 1)
            return TRUE;
        break;
    case EFFECT_ACCURACY_DOWN_HIT:
        if (ShouldLowerStat(battlerDef, abilityDef, STAT_ACC) && noOfHitsToKo != 1)
            return TRUE;
        break;
    case EFFECT_EVASION_DOWN_HIT:
        if (ShouldLowerStat(battlerDef, abilityDef, STAT_EVASION) && noOfHitsToKo != 1)
            return TRUE;
        break;
    case EFFECT_ALL_STATS_UP_HIT:
        for (i = STAT_ATK; i <= NUM_STATS; i++)
        {
            if (BattlerStatCanRise(battlerAtk, abilityAtk, i))
                return TRUE;
        }
        break;
    }

    return FALSE;
}

static bool32 AI_IsMoveEffectInMinus(u32 battlerAtk, u32 battlerDef, u32 move, s32 noOfHitsToKo)
{
    u32 abilityAtk = AI_DATA->abilities[battlerAtk];
    u32 abilityDef = AI_DATA->abilities[battlerDef];

    switch (gBattleMoves[move].effect)
    {
    case EFFECT_PAY_DAY:
        // Kleen | Break a damage tie against Make It Rain only if the
        // follow-up script would actually cost the user a Sp. Atk stage.
        return move == MOVE_MAKE_IT_RAIN && AI_GetBattlerMoveTargetType(battlerAtk, move) == MOVE_TARGET_BOTH
            && gBattleMons[battlerAtk].statStages[STAT_SPATK] > MIN_STAT_STAGE
            && !HasTraitWithAbility(battlerAtk, abilityAtk, ABILITY_CONTRARY);
    case EFFECT_RECHARGE:
    case EFFECT_SUPERPOWER:
    case EFFECT_OVERHEAT:
    case EFFECT_MIND_BLOWN:
    case EFFECT_MAX_HP_50_RECOIL:
        return TRUE;
    case EFFECT_RECOIL_25:
    case EFFECT_RECOIL_IF_MISS:
    case EFFECT_RECOIL_50:
    case EFFECT_RECOIL_33:
    case EFFECT_RECOIL_33_STATUS:
        if (AI_IsDamagedByRecoil(battlerAtk))
            return TRUE;
        break;
    case EFFECT_SPEED_DOWN_HIT:
    case EFFECT_ATTACK_DOWN_HIT:
    case EFFECT_DEFENSE_DOWN_HIT:
    case EFFECT_SPECIAL_ATTACK_DOWN_HIT:
    case EFFECT_SPECIAL_DEFENSE_DOWN_HIT:
    case EFFECT_SPECIAL_DEFENSE_DOWN_HIT_2:
        if (noOfHitsToKo != 1 && HasTraitWithAbility(battlerDef, abilityDef, ABILITY_CONTRARY) && !IsMoldBreakerTypeAbility(abilityAtk))  /* AI_TRAIT_CHECKS STAT_STAGE_RULES DUAL_ABILITY_LOGIC */
            return TRUE;
        break;
    }
    return FALSE;
}

// Checks if one of the moves has side effects or perks, assuming equal dmg or equal no of hits to KO
u32 AI_WhichMoveBetter(u32 move1, u32 move2, u32 battlerAtk, u32 battlerDef, s32 noOfHitsToKo)
{
    bool32 effect1, effect2;
    s32 defAbility = AI_DATA->abilities[battlerDef];

    // Check if physical moves hurt.
    if (AI_DATA->holdEffects[battlerAtk] != HOLD_EFFECT_PROTECTIVE_PADS
        && (AI_DATA->holdEffects[battlerDef] == HOLD_EFFECT_ROCKY_HELMET
        || HasTraitWithAbility(battlerDef, defAbility, ABILITY_IRON_BARBS) || HasTraitWithAbility(battlerDef, defAbility, ABILITY_ROUGH_SKIN)))
    {
        if (IS_MOVE_PHYSICAL(move1) && !IS_MOVE_PHYSICAL(move2))
            return 1;
        if (IS_MOVE_PHYSICAL(move2) && !IS_MOVE_PHYSICAL(move1))
            return 0;
    }

    // Check additional effects.
    effect1 = AI_IsMoveEffectInMinus(battlerAtk, battlerDef, move1, noOfHitsToKo);
    effect2 = AI_IsMoveEffectInMinus(battlerAtk, battlerDef, move2, noOfHitsToKo);
    if (effect2 && !effect1)
        return 0;
    if (effect1 && !effect2)
        return 1;

    effect1 = AI_IsMoveEffectInPlus(battlerAtk, battlerDef, move1, noOfHitsToKo);
    effect2 = AI_IsMoveEffectInPlus(battlerAtk, battlerDef, move2, noOfHitsToKo);
    if (effect2 && !effect1)
        return 1;
    if (effect1 && !effect2)
        return 0;

    return 2;
}

u32 GetNoOfHitsToKO(u32 dmg, s32 hp)
{
    if (dmg == 0)
        return 0;
    return hp / (dmg + 1) + 1;
}

u32 GetNoOfHitsToKOBattlerDmg(u32 dmg, u32 battlerDef)
{
    return GetNoOfHitsToKO(dmg, gBattleMons[battlerDef].hp);
}

u32 GetNoOfHitsToKOBattler(u32 battlerAtk, u32 battlerDef, u32 moveIndex)
{
    return GetNoOfHitsToKOBattlerDmg(AI_DATA->simulatedDmg[battlerAtk][battlerDef][moveIndex], battlerDef);
}

u32 GetCurrDamageHpPercent(u32 battlerAtk, u32 battlerDef)
{
    int bestDmg = AI_DATA->simulatedDmg[battlerAtk][battlerDef][AI_THINKING_STRUCT->movesetIndex];

    return (bestDmg * 100) / gBattleMons[battlerDef].maxHP;
}

uq4_12_t AI_GetTypeEffectiveness(u32 move, u32 battlerAtk, u32 battlerDef)
{
    uq4_12_t typeEffectiveness;
    u32 moveType;

    SaveBattlerData(battlerAtk);
    SaveBattlerData(battlerDef);

    struct PredictedTraits savedTraits;
    u32 savedType = gBattleStruct->dynamicMoveType;
    u8 savedSlide = gBattleStruct->trainerSlideFirstSTABMoveMsgState;
    SetBattlerData(battlerAtk);
    SetBattlerData(battlerDef);
    savedTraits = PredictTargetTraits(battlerAtk, battlerDef, move);

    gBattleStruct->dynamicMoveType = 0;
    SetTypeBeforeUsingMove(move, battlerAtk);
    GET_MOVE_TYPE(move, moveType);
    typeEffectiveness = CalcTypeEffectivenessMultiplier(move, moveType, battlerAtk, battlerDef, AI_DATA->abilities[battlerDef], FALSE);

    RestoreTargetTraits(battlerDef, savedTraits);  /* AI_TRAIT_CHECKS */
    gBattleStruct->dynamicMoveType = savedType;
    gBattleStruct->trainerSlideFirstSTABMoveMsgState = savedSlide;
    RestoreBattlerData(battlerAtk);
    RestoreBattlerData(battlerDef);

    return typeEffectiveness;
}

u32 AI_GetMoveEffectiveness(u32 move, u32 battlerAtk, u32 battlerDef)
{
    return AI_GetEffectiveness(AI_GetTypeEffectiveness(move, battlerAtk, battlerDef));
}

static u32 AI_GetEffectiveness(uq4_12_t multiplier)
{
    switch (multiplier)
    {
    case UQ_4_12(0.0):
        return AI_EFFECTIVENESS_x0;
    case UQ_4_12(0.125):
        return AI_EFFECTIVENESS_x0_125;
    case UQ_4_12(0.25):
        return AI_EFFECTIVENESS_x0_25;
    case UQ_4_12(0.5):
        return AI_EFFECTIVENESS_x0_5;
    case UQ_4_12(1.0):
    default:
        return AI_EFFECTIVENESS_x1;
    case UQ_4_12(2.0):
        return AI_EFFECTIVENESS_x2;
    case UQ_4_12(4.0):
        return AI_EFFECTIVENESS_x4;
    case UQ_4_12(8.0):
        return AI_EFFECTIVENESS_x8;
    }
}

/* Checks to see if AI will move ahead of another battler
 * Output:
    * AI_IS_FASTER: is user(ai) faster
    * AI_IS_SLOWER: is target faster
*/
u32 AI_WhoStrikesFirst(u32 battlerAI, u32 battler2, u32 moveConsidered)
{
    u32 fasterAI = 0, fasterPlayer = 0, i;
    s8 prioAI = 0;
    s8 prioBattler2 = 0;
    u16 otherMove = MOVE_NONE;
    u16 *battler2Moves = GetMovesArray(battler2);

    // Check move priorities first.
    prioAI = GetMovePriority(battlerAI, moveConsidered);
    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (battler2Moves[i] == MOVE_NONE || battler2Moves[i] == MOVE_UNAVAILABLE)
            continue;
        // Kleen | Use the same candidate as the priority comparison.
        // Reading the live selection would leak the player's choice to AI.
        otherMove = battler2Moves[i];
        prioBattler2 = GetMovePriority(battler2, otherMove);
        if (prioBattler2 > prioAI && !CanIndexMoveFaintTarget(battler2, battlerAI, i, 2))
            continue;

        if (prioAI > prioBattler2)
            fasterAI++;
        else if (prioBattler2 > prioAI)
            fasterPlayer++;
    }

    if (fasterAI > fasterPlayer)
    {
        return AI_IS_FASTER;
    }
    else if (fasterAI < fasterPlayer)
    {
        return AI_IS_SLOWER;
    }
    else
    {
        if (prioAI > prioBattler2)
            return AI_IS_FASTER;    // if we didn't know any of battler 2's moves to compare priorities, assume they don't have a prio+ move
        // Priorities are the same(at least comparing to moves the AI is aware of), decide by speed.
        if (GetWhichBattlerFasterArgs(battlerAI, battler2, moveConsidered, otherMove,
                                      AI_DATA->abilities[battlerAI], AI_DATA->abilities[battler2],
                                      AI_DATA->holdEffects[battlerAI], AI_DATA->holdEffects[battler2],
                                      GetMoveOrderSpeed(AI_DATA->speedStats[battlerAI], moveConsidered), AI_DATA->speedStats[battler2],  /* ABSOLUTE_ZERO_ATTACK AI_TRAIT_CHECKS MOVE_ORDER_SPEED ROAR_OF_TIME_ATTACK */
                                      prioAI, prioBattler2) == 0)
            return AI_IS_FASTER;
        else
            return AI_IS_SLOWER;
    }
}

// Check if target has means to faint ai mon.
bool32 CanTargetFaintAi(u32 battlerDef, u32 battlerAtk)
{
    s32 i;
    u32 unusable = AI_DATA->moveLimitations[battlerDef];
    u16 *moves = GetMovesArray(battlerDef);

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (moves[i] != MOVE_NONE && moves[i] != MOVE_UNAVAILABLE && !(unusable & gBitTable[i])
            && AI_DATA->simulatedDmg[battlerDef][battlerAtk][i] >= gBattleMons[battlerAtk].hp)
        {
            return TRUE;
        }
    }

    return FALSE;
}

// Check if AI mon has the means to faint the target with any of its moves.
// If numHits > 1, check if the target will be KO'ed by that number of hits (ignoring healing effects)
bool32 CanAIFaintTarget(u32 battlerAtk, u32 battlerDef, u32 numHits)
{
    s32 i, dmg;
    u32 moveLimitations = AI_DATA->moveLimitations[battlerAtk];
    u16 *moves = gBattleMons[battlerAtk].moves;

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (moves[i] != MOVE_NONE && moves[i] != MOVE_UNAVAILABLE && !(moveLimitations & gBitTable[i]))
        {
            // Use the pre-calculated value in simulatedDmg instead of re-calculating it
            dmg = AI_DATA->simulatedDmg[battlerAtk][battlerDef][i];

            if (numHits)
                dmg *= numHits;

            if (gBattleMons[battlerDef].hp <= dmg)
                return TRUE;
        }
    }

    return FALSE;
}

bool32 CanTargetMoveFaintAi(u32 move, u32 battlerDef, u32 battlerAtk, u32 nHits)
{
    u32 indexSlot = GetMoveSlot(GetMovesArray(battlerDef), move);
    if (indexSlot < MAX_MON_MOVES)
    {
        // Kleen | A blocked move reports zero hits because no number of
        // repetitions can score a KO. Don't switch out to avoid it.
        u32 hits = GetNoOfHitsToKOBattler(battlerDef, battlerAtk, indexSlot);
        return hits != 0 && hits <= nHits;
    }
    return FALSE;
}

// Check if target has means to faint ai mon after modding hp/dmg
bool32 CanTargetFaintAiWithMod(u32 battlerDef, u32 battlerAtk, s32 hpMod, s32 dmgMod)
{
    u32 i;
    u32 unusable = AI_DATA->moveLimitations[battlerDef];
    s32 dmg;
    u16 *moves = gBattleResources->battleHistory->usedMoves[battlerDef];
    u32 hpCheck = gBattleMons[battlerAtk].hp + hpMod;

    if (hpCheck > gBattleMons[battlerAtk].maxHP)
        hpCheck = gBattleMons[battlerAtk].maxHP;

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        dmg = AI_DATA->simulatedDmg[battlerDef][battlerAtk][i];
        if (dmgMod)
            dmg *= dmgMod;

        if (moves[i] != MOVE_NONE && moves[i] != MOVE_UNAVAILABLE && !(unusable & gBitTable[i]) && dmg >= hpCheck)
        {
            return TRUE;
        }
    }

    return FALSE;
}

bool32 AI_IsAbilityOnSide(u32 battlerId, u32 ability)
{
    if (IsBattlerAlive(battlerId) && HasTraitWithAbility(battlerId, AI_DATA->abilities[battlerId], ability))  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
        return TRUE;
    else if (IsBattlerAlive(BATTLE_PARTNER(battlerId)) && HasTraitWithAbility(BATTLE_PARTNER(battlerId), AI_DATA->abilities[BATTLE_PARTNER(battlerId)], ability))
        return TRUE;
    else
        return FALSE;
}

// Kleen | The displayed species can justify a prediction when all its
// slots agree. Otherwise wait for a trigger. Never peek at the selected
// ability (even trapping abilities) or the real member behind Illusion.
s32 AI_DecideKnownAbilityForTurn(u32 battlerId)
{
    u32 i, species, first;
    struct Pokemon *disguise;
    if (IsAiBattlerAware(battlerId))
        return GetBattlerAbility(battlerId);
    if (gBattleStruct->overwrittenAbilities[battlerId])
        return gBattleStruct->overwrittenAbilities[battlerId];
    if (BATTLE_HISTORY->abilities[battlerId])
        return BATTLE_HISTORY->abilities[battlerId];
    disguise = AI_GetIllusionDisguise(battlerId);
    species = disguise ? GetMonData(disguise, MON_DATA_SPECIES, NULL) : gBattleMons[battlerId].species; /* MON_DATA_ACCESS */
    first = gSpeciesInfo[species].abilities[0];
    for (i = 1; i < NUM_ABILITY_SLOTS; ++i)
        if (gSpeciesInfo[species].abilities[i] && gSpeciesInfo[species].abilities[i] != first)
            return ABILITY_NONE;
    return first;
}

u32 AI_DecideHoldEffectForTurn(u32 battlerId)
{
    u32 holdEffect;

    if (!IsAiBattlerAware(battlerId))
    {
        const struct AiPartyMon *known = &AI_PARTY->mons[GetBattlerSide(battlerId)][gBattlerPartyIndexes[battlerId]];
        holdEffect = known->item != ITEM_NONE && known->item == gBattleMons[battlerId].item
            ? known->heldEffect : HOLD_EFFECT_NONE;
    }
    else
        holdEffect = GetBattlerHoldEffect(battlerId, FALSE);

    if (AI_THINKING_STRUCT->aiFlags & AI_FLAG_NEGATE_UNAWARE)
        return holdEffect;

    if (gStatuses3[battlerId] & STATUS3_EMBARGO)
        return HOLD_EFFECT_NONE;
    if (gFieldStatuses & STATUS_FIELD_MAGIC_ROOM)
        return HOLD_EFFECT_NONE;
    if (HasTraitWithAbility(battlerId, AI_DATA->abilities[battlerId], ABILITY_KLUTZ) && !(gStatuses3[battlerId] & STATUS3_GASTRO_ACID))  /* AI_TRAIT_CHECKS TRAIT_SUPPRESSION DUAL_ABILITY_LOGIC */
        return HOLD_EFFECT_NONE;

    return holdEffect;
}

bool32 AI_IsTerrainAffected(u32 battlerId, u32 flags)
{
    if (IsCommanding(battlerId) || (gStatuses3[battlerId] & STATUS3_SEMI_INVULNERABLE))
        return FALSE;
    else if (!(gFieldStatuses & flags))
        return FALSE;
    return AI_IsBattlerGrounded(battlerId);
}

// different from IsBattlerGrounded in that we don't always know battler's hold effect or ability
bool32 AI_IsBattlerGrounded(u32 battlerId)
{
    u32 holdEffect = AI_DATA->holdEffects[battlerId];

    if (holdEffect == HOLD_EFFECT_IRON_BALL)
        return TRUE;
    else if (gFieldStatuses & STATUS_FIELD_GRAVITY)
        return TRUE;
    else if (B_ROOTED_GROUNDING >= GEN_4 && gStatuses3[battlerId] & STATUS3_ROOTED)
        return TRUE;
    else if (gStatuses3[battlerId] & STATUS3_SMACKED_DOWN)
        return TRUE;
    else if (gStatuses3[battlerId] & STATUS3_TELEKINESIS)
        return FALSE;
    else if (gStatuses3[battlerId] & STATUS3_MAGNET_RISE)
        return FALSE;
    else if (holdEffect == HOLD_EFFECT_AIR_BALLOON)
        return FALSE;
    else if ((HasTraitWithAbility(battlerId, AI_DATA->abilities[battlerId], ABILITY_LEVITATE) || HasTraitWithAbility(battlerId, AI_DATA->abilities[battlerId], ABILITY_EELEVATE)))  /* AI_TRAIT_CHECKS EELEVATE_EFFECT DUAL_ABILITY_LOGIC */
        return FALSE;
    else if (IS_BATTLER_OF_TYPE(battlerId, TYPE_FLYING))
        return FALSE;
    else
        return TRUE;
}

bool32 DoesBattlerIgnoreAbilityChecks(u32 battlerAtk, u32 atkAbility, u32 move)
{
    if (AI_THINKING_STRUCT->aiFlags & AI_FLAG_NEGATE_UNAWARE)
        return FALSE;   // AI handicap flag: doesn't understand ability suppression concept

    return MoveBypassesAbilities(move, atkAbility, GetBattlerInnate(battlerAtk));
}

static inline bool32 AI_WeatherHasEffect(struct AiLogicData *aiData)
{
    if (AI_THINKING_STRUCT->aiFlags & AI_FLAG_NEGATE_UNAWARE)
        return TRUE;   // AI doesn't understand weather supression (handicap)

    return aiData->weatherHasEffect;  // weather damping abilities are announced
}

u32 AI_GetWeather(struct AiLogicData *aiData)
{
    if (gBattleWeather == B_WEATHER_NONE)
        return B_WEATHER_NONE;
    if (!AI_WeatherHasEffect(aiData))
        return B_WEATHER_NONE;
    return gBattleWeather;
}

// Kleen | A spread attack such as Hyper Voice becomes single-target
// when powered up. Keep the chosen foe until the final move is known.
u32 AI_ChooseMoveTarget(u32 battler, u32 target, u16 move, u32 gimmick)
{
    u32 kind;
    if (gimmick == RET_DYNAMAX || ShouldUseMaxMove(battler, move))
        move = GetMaxMoveForSelection(battler, move);
    else if (gimmick == 0)
    {
        if (GetBattlerMoveTargetType(battler, move) & (MOVE_TARGET_USER | MOVE_TARGET_USER_OR_SELECTED))
            target = battler;
        if (ShouldUseZMove(battler, target, move))
            QueueZMove(battler, move);
        move = GetZMoveForAction(move, gBattleStruct->zmove.toBeUsed[battler]);
    }

    kind = GetBattlerMoveTargetType(battler, move);
    if (kind & (MOVE_TARGET_USER | MOVE_TARGET_USER_OR_SELECTED))
        return battler;
    if (kind & MOVE_TARGET_BOTH)
    {
        target = GetBattlerAtPosition(GetBattlerSide(battler) == B_SIDE_PLAYER ? B_POSITION_OPPONENT_LEFT : B_POSITION_PLAYER_LEFT);
        if (gAbsentBattlerFlags & gBitTable[target])
            target = BATTLE_PARTNER(target);
    }
    return target;
}

static u32 ProjectSlotMove(u32 battlerId, u32 move)
{
    // Kleen | Score the same targets that the transformed move can hit.
    if ((AI_DATA->shouldDynamax[battlerId] || ShouldUseMaxMove(battlerId, move))
        && move != MOVE_STRUGGLE && !IsMaxMove(move) && !IsZMove(move))
        move = GetMaxMoveForSelection(battlerId, move);
    else if (move == gBattleStruct->zmove.baseMoves[battlerId])
        move = GetZMoveForAction(move, gBattleStruct->zmove.toBeUsed[battlerId]);

    return move;
}

u32 AI_GetBattlerMoveTargetType(u32 battlerId, u32 move)
{
    move = ProjectSlotMove(battlerId, move);
    if (move == MOVE_TERA_STARSTORM && (gBattleMons[battlerId].species == SPECIES_TERAPAGOS_STELLAR
        || (AI_DATA->shouldTerastal[battlerId] && gBattleMons[battlerId].species == SPECIES_TERAPAGOS_TERASTAL
            && GetBattlerTeraType(battlerId) == TYPE_STELLAR)))
        return MOVE_TARGET_BOTH;
    if (gBattleMoves[move].effect == EFFECT_EXPANDING_FORCE  /* AI_TRAIT_CHECKS MOVE_TARGET_RESOLUTION */
        // Kleen | A grounded Teravolt user can hit both foes on Psychic
        // Terrain when its personal terrain is off. Keep the AI's own
        // grounding estimate, since it may not know the held item yet.
        && (GetMoveTerrain(battlerId, AI_DATA->abilities[battlerId]) & STATUS_FIELD_PSYCHIC_TERRAIN)
        && AI_IsTerrainAffected(battlerId, STATUS_FIELD_PSYCHIC_TERRAIN))
        return MOVE_TARGET_BOTH;
    else
        return gBattleMoves[move].target;
}

// Defined beside the species gate in the battle script command.
extern bool32 IsDarkLugia(u32 battler);

// Run once per target after every scoring pass, including low-level
// trainers without CHECK_BAD_MOVE. Bonuses must not bring a blocked KO back.
// Score one is a legal last resort if completely locked. Zero is reserved
// for disabled, unavailable or untargetable slots.
void AI_ApplyTerrainScores(u32 atk, u32 def)
{
    u32 i;
    for (i = 0; i < MAX_MON_MOVES; ++i)
    {
        u32 base = gBattleMons[atk].moves[i];
        u32 move;
        if (!AI_THINKING_STRUCT->score[i] || !base || base == MOVE_UNAVAILABLE)
            continue;
        if (!(gFieldStatuses & STATUS_FIELD_TERRAIN_ANY)
            && base != MOVE_STEEL_ROLLER && base != MOVE_DARK_VOID && gBattleMoves[base].effect != EFFECT_EXPLOSION)
            continue;
        move = ProjectSlotMove(atk, base);
        // The AI knows its own gift identity. Never inspect a human
        // opponent's party when estimating a previously revealed move.
        if (B_DARK_VOID_FAIL >= GEN_7 && move == MOVE_DARK_VOID
            && gBattleMons[atk].species != SPECIES_DARKRAI && !IsDarkLugia(atk))
        {
            SET_SCORE(atk, i, 1);
            continue;
        }
        if (!FieldStopsMove(atk, def, move))
            continue;

        // A damaging Z conversion can rescue an otherwise blocked slot.
        // Only allow it if the controller can actually commit that crystal.
        if (move == base && !IS_MOVE_STATUS(base)
            && !((gBattleTypeFlags & BATTLE_TYPE_DOUBLE) && IsPartnerMonFromSameTrainer(atk)
                && gBattleStruct->zmove.toBeUsed[BATTLE_PARTNER(atk)] != MOVE_NONE)
            && ShouldUseZMove(atk, def, base)
            && !FieldStopsMove(atk, def, ResolveZMove(atk, base)))
            continue;
        SET_SCORE(atk, i, 1);
    }
}

bool32 IsAromaVeilProtectedMove(u32 move)
{
    switch (move)
    {
    case MOVE_DISABLE:
    case MOVE_ATTRACT:
    case MOVE_ENCORE:
    case MOVE_TORMENT:
    case MOVE_TAUNT:
    case MOVE_HEAL_BLOCK:
        return TRUE;
    default:
        return FALSE;
    }
}

bool32 IsNonVolatileStatusMoveEffect(u32 moveEffect)
{
    switch (moveEffect)
    {
    case EFFECT_SLEEP:
    case EFFECT_DARK_VOID:
    case EFFECT_TOXIC:
    case EFFECT_POISON:
    case EFFECT_PARALYZE:
    case EFFECT_WILL_O_WISP:
    case EFFECT_YAWN:
        return TRUE;
    default:
        return FALSE;
    }
}

bool32 IsConfusionMoveEffect(u32 moveEffect)
{
    switch (moveEffect)
    {
    case EFFECT_CONFUSE:
    case EFFECT_SWAGGER:
    case EFFECT_FLATTER:
    case EFFECT_TEETER_DANCE:
        return TRUE;
    default:
        return FALSE;
    }
}

bool32 IsHazardMoveEffect(u32 moveEffect)
{
    switch (moveEffect)
    {
    case EFFECT_SPIKES:
    case EFFECT_TOXIC_SPIKES:
    case EFFECT_STICKY_WEB:
    case EFFECT_STEALTH_ROCK:
        return TRUE;
    default:
        return FALSE;
    }
}

bool32 IsMoveRedirectionPrevented(u32 battlerAtk, u32 move, u32 atkAbility)  /* AI_TRAIT_CHECKS MOVE_TARGET_RESOLUTION */
{
    if (AI_THINKING_STRUCT->aiFlags & AI_FLAG_NEGATE_UNAWARE)
        return FALSE;

    if (move == MOVE_SKY_DROP || move == MOVE_SNIPE_SHOT
      || (AI_GetBattlerMoveTargetType(battlerAtk, move) & (MOVE_TARGET_BOTH | MOVE_TARGET_FOES_AND_ALLY))
      || HasTraitWithAbility(battlerAtk, atkAbility, ABILITY_PROPELLER_TAIL)  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
      || HasTraitWithAbility(battlerAtk, atkAbility, ABILITY_STALWART))
        return TRUE;
    return FALSE;
}

// Kleen | Absolute Zero has a special exception here. The AI needs to know when it can  [ABSOLUTE_ZERO_ATTACK AI_TRAIT_CHECKS MOVE_TARGET_RESOLUTION]
// still hit a target that ordinary attacks would miss.
bool32 IsSemiInvulnerable(u32 battlerDef, u32 move)
{
    if (move == MOVE_ABSOLUTE_ZERO)  /* ABSOLUTE_ZERO_ATTACK */
        return FALSE;
    if (gStatuses3[battlerDef] & STATUS3_PHANTOM_FORCE)
        return TRUE;
    else if (!gBattleMoves[move].damagesAirborne && gStatuses3[battlerDef] & STATUS3_ON_AIR)
        return TRUE;
    else if (!gBattleMoves[move].damagesUnderwater && gStatuses3[battlerDef] & STATUS3_UNDERWATER)
        return TRUE;
    else if (!gBattleMoves[move].damagesUnderground && gStatuses3[battlerDef] & STATUS3_UNDERGROUND)
        return TRUE;
    else
        return FALSE;
}

// Kleen | For Foreseen Path the acting order matters. Reconsider the accuracy benefit for  [AI_TRAIT_CHECKS FORESEEN_ACCURACY]
// each target in doubles.
bool32 IsMoveEncouragedToHit(u32 battlerAtk, u32 battlerDef, u32 move)
{
    u32 weather;
    if (move == MOVE_ABSOLUTE_ZERO)  /* ABSOLUTE_ZERO_ATTACK AI_TRAIT_CHECKS */
        return TRUE;
    // Kleen | Judge a Max attack by its own accuracy, never by the
    // original Blizzard or Thunder. A Z-status move keeps the usual roll.
    if ((AI_DATA->shouldDynamax[battlerAtk] || ShouldUseMaxMove(battlerAtk, move))
        && !IsMaxMove(move) && !IsZMove(move))
        move = GetMaxMoveForSelection(battlerAtk, move);
    else if (!IS_MOVE_STATUS(move) && AI_DATA->holdEffects[battlerAtk] == HOLD_EFFECT_Z_CRYSTAL)
        move = GetZMoveForAction(move, ResolveZMove(battlerAtk, move));
    if (IsSemiInvulnerable(battlerDef, move))
        return FALSE;

    if (gBattleMoves[move].accuracy == 0 || IsZMove(move) || IsMaxMove(move))
        return TRUE;

    // always hits
    if ((gStatuses3[battlerDef] & STATUS3_ALWAYS_HITS) && gDisableStructs[battlerDef].battlerWithSureHit == battlerAtk)
        return TRUE;

    if (HasTraitWithAbility(battlerDef, AI_DATA->abilities[battlerDef], ABILITY_NO_GUARD) || HasTraitWithAbility(battlerAtk, AI_DATA->abilities[battlerAtk], ABILITY_NO_GUARD))  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
        return TRUE;

    if (B_TOXIC_NEVER_MISS >= GEN_6 && gBattleMoves[move].effect == EFFECT_TOXIC && IS_BATTLER_OF_TYPE(battlerAtk, TYPE_POISON))
        return TRUE;

    if (IsAbilityOnSide(battlerAtk, ABILITY_FORESEEN_PATH)  /* AI_TRAIT_CHECKS FORESEEN_ACCURACY */
        && AI_WhoStrikesFirst(battlerAtk, battlerDef, move) == AI_IS_FASTER)
        return TRUE;

    // Thermal Mastery guarantees ordinary Fire/Ice moves.
    if (HasTraitWithAbility(battlerAtk, AI_DATA->abilities[battlerAtk], ABILITY_THERMAL_MASTERY)  /* AI_TRAIT_CHECKS THERMAL_ACCURACY DUAL_ABILITY_LOGIC */
        && (gBattleMoves[move].type == TYPE_FIRE || gBattleMoves[move].type == TYPE_ICE)
        && gBattleMoves[move].effect != EFFECT_OHKO)  /* AI_TRAIT_CHECKS OHKO_ACCURACY_RULES */
        return TRUE;

    // discouraged from hitting
    weather = MoveUsesSun(battlerAtk, AI_DATA->abilities[battlerAtk]) ? B_WEATHER_SUN_TEMPORARY : AI_GetWeather(AI_DATA);  /* AI_TRAIT_CHECKS PERSONAL_SUN */
    if ((weather & B_WEATHER_SUN)
      && (gBattleMoves[move].effect == EFFECT_THUNDER || gBattleMoves[move].effect == EFFECT_HURRICANE))
        return FALSE;

    // Weather, Vital Throw and the Minimize bonus can skip the roll.
    if ((((weather & B_WEATHER_RAIN) && AI_DATA->holdEffects[battlerDef] != HOLD_EFFECT_UTILITY_UMBRELLA
            && (gBattleMoves[move].effect == EFFECT_THUNDER || gBattleMoves[move].effect == EFFECT_HURRICANE
                || move == MOVE_BLEAKWIND_STORM || move == MOVE_WILDBOLT_STORM || move == MOVE_SANDSEAR_STORM))
            || (((weather & (B_WEATHER_HAIL | B_WEATHER_SNOW)) && move == MOVE_BLIZZARD)))
        || (gBattleMoves[move].effect == EFFECT_VITAL_THROW)
        || (B_MINIMIZE_DMG_ACC >= GEN_6 && (gStatuses3[battlerDef] & STATUS3_MINIMIZED) && gBattleMoves[move].minimizeDoubleDamage))
    {
        return TRUE;
    }

    return FALSE;
}

bool32 ShouldTryOHKO(u32 battlerAtk, u32 battlerDef, u32 atkAbility, u32 defAbility, u32 move)
{
    u32 holdEffect = AI_DATA->holdEffects[battlerDef];
    u32 accuracy = AI_DATA->moveAccuracy[battlerAtk][battlerDef][AI_THINKING_STRUCT->movesetIndex];

    gPotentialItemEffectBattler = battlerDef;
    if (holdEffect == HOLD_EFFECT_FOCUS_BAND && (Random() % 100) < AI_DATA->holdEffectParams[battlerDef])
        return FALSE;   //probabilistically speaking, focus band should activate so dont OHKO
    else if (holdEffect == HOLD_EFFECT_FOCUS_SASH && AtMaxHp(battlerDef))
        return FALSE;

    if (!DoesBattlerIgnoreAbilityChecks(battlerAtk, atkAbility, move) && HasTraitWithAbility(battlerDef, defAbility, ABILITY_STURDY))  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
        return FALSE;

    if ((((gStatuses3[battlerDef] & STATUS3_ALWAYS_HITS)
        && gDisableStructs[battlerDef].battlerWithSureHit == battlerAtk)
        || HasTraitWithAbility(battlerAtk, atkAbility, ABILITY_NO_GUARD) || HasTraitWithAbility(battlerDef, defAbility, ABILITY_NO_GUARD))
        && gBattleMons[battlerAtk].level >= gBattleMons[battlerDef].level)
    {
        return TRUE;
    }
    else    // test the odds
    {
        u32 odds = accuracy + (gBattleMons[battlerAtk].level - gBattleMons[battlerDef].level);
        if (B_SHEER_COLD_ACC >= GEN_7 && move == MOVE_SHEER_COLD && !IS_BATTLER_OF_TYPE(gBattlerAttacker, TYPE_ICE))
            odds -= 10;
        if (Random() % 100 + 1 < odds && gBattleMons[battlerAtk].level >= gBattleMons[battlerDef].level)
            return TRUE;
    }
    return FALSE;
}

bool32 ShouldSetSandstorm(u32 battler, u32 ability, u32 holdEffect)
{
    u32 weather = AI_GetWeather(AI_DATA);
    if (weather & B_WEATHER_SANDSTORM)
        return FALSE;

    if (HasTraitWithAbility(battler, ability, ABILITY_SAND_VEIL)  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
      || HasTraitWithAbility(battler, ability, ABILITY_SAND_RUSH)
      || HasTraitWithAbility(battler, ability, ABILITY_SAND_FORCE)
      || HasTraitWithAbility(battler, ability, ABILITY_OVERCOAT)
      || HasTraitWithAbility(battler, ability, ABILITY_MAGIC_GUARD)
      || holdEffect == HOLD_EFFECT_SAFETY_GOGGLES
      || IS_BATTLER_OF_TYPE(battler, TYPE_ROCK)
      || IS_BATTLER_OF_TYPE(battler, TYPE_STEEL)
      || IS_BATTLER_OF_TYPE(battler, TYPE_GROUND)
      || HasMoveEffect(battler, EFFECT_SHORE_UP)
      || HasMoveEffect(battler, EFFECT_WEATHER_BALL))
    {
        return TRUE;
    }
    return FALSE;
}

bool32 ShouldSetHail(u32 battler, u32 ability, u32 holdEffect)
{
    u32 weather = AI_GetWeather(AI_DATA);
    if (weather & (B_WEATHER_HAIL | B_WEATHER_SNOW))
        return FALSE;

    if (HasTraitWithAbility(battler, ability, ABILITY_SNOW_CLOAK)  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
      || HasTraitWithAbility(battler, ability, ABILITY_ICE_BODY)
      || IS_FORECAST_ABILITY(ability)
      || HasTraitWithAbility(battler, ability, ABILITY_SLUSH_RUSH)
      || HasTraitWithAbility(battler, ability, ABILITY_MAGIC_GUARD)
      || HasTraitWithAbility(battler, ability, ABILITY_OVERCOAT)
      || holdEffect == HOLD_EFFECT_SAFETY_GOGGLES
      || IS_BATTLER_OF_TYPE(battler, TYPE_ICE)
      || HasMove(battler, MOVE_BLIZZARD)
      || HasMoveEffect(battler, EFFECT_AURORA_VEIL)
      || HasMoveEffect(battler, EFFECT_WEATHER_BALL))
    {
        return TRUE;
    }
    return FALSE;
}

bool32 ShouldSetRain(u32 battlerAtk, u32 atkAbility, u32 holdEffect)
{
    u32 weather = AI_GetWeather(AI_DATA);
    if (weather & B_WEATHER_RAIN)
        return FALSE;

    if (holdEffect != HOLD_EFFECT_UTILITY_UMBRELLA
     && (HasTraitWithAbility(battlerAtk, atkAbility, ABILITY_SWIFT_SWIM)  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
      || IS_FORECAST_ABILITY(atkAbility)
      || HasTraitWithAbility(battlerAtk, atkAbility, ABILITY_HYDRATION)
      || HasTraitWithAbility(battlerAtk, atkAbility, ABILITY_RAIN_DISH)
      || HasTraitWithAbility(battlerAtk, atkAbility, ABILITY_DRY_SKIN)
      || HasMoveEffect(battlerAtk, EFFECT_ELECTRO_SHOT)
      || HasMoveEffect(battlerAtk, EFFECT_THUNDER)
      || HasMoveEffect(battlerAtk, EFFECT_HURRICANE)
      || HasMoveEffect(battlerAtk, EFFECT_WEATHER_BALL)
      || HasMoveWithType(battlerAtk, TYPE_WATER)))
    {
        return TRUE;
    }
    return FALSE;
}

bool32 ShouldSetSun(u32 battlerAtk, u32 atkAbility, u32 holdEffect)
{
    u32 weather = AI_GetWeather(AI_DATA);
    if (weather & B_WEATHER_SUN)
        return FALSE;

    if (holdEffect != HOLD_EFFECT_UTILITY_UMBRELLA
     && (HasTraitWithAbility(battlerAtk, atkAbility, ABILITY_CHLOROPHYLL)  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
      || HasTraitWithAbility(battlerAtk, atkAbility, ABILITY_FLOWER_GIFT)
      || IS_FORECAST_ABILITY(atkAbility)
      || HasTraitWithAbility(battlerAtk, atkAbility, ABILITY_LEAF_GUARD)
      || HasTraitWithAbility(battlerAtk, atkAbility, ABILITY_SOLAR_POWER)
      || HasTraitWithAbility(battlerAtk, atkAbility, ABILITY_HARVEST)  /* AI_TRAIT_CHECKS ITEM_RECOVERY_ORDER DUAL_ABILITY_LOGIC */
      || HasMoveEffect(battlerAtk, EFFECT_SOLAR_BEAM)
      || (BattleTweakEnabled(TWEAK_ICE_CHARGE) && HasMoveEffect(battlerAtk, EFFECT_ICE_BURN)
          && !MoveUsesSun(battlerAtk, atkAbility))  /* AI_TRAIT_CHECKS ICE_CHARGE_MOVES */
      || HasMoveEffect(battlerAtk, EFFECT_MORNING_SUN)
      || HasMoveEffect(battlerAtk, EFFECT_SYNTHESIS)
      || HasMoveEffect(battlerAtk, EFFECT_MOONLIGHT)
      || HasMoveEffect(battlerAtk, EFFECT_WEATHER_BALL)
      || HasMoveEffect(battlerAtk, EFFECT_GROWTH)
      || HasMoveWithType(battlerAtk, TYPE_FIRE)))
    {
        return TRUE;
    }
    return FALSE;
}

bool32 ShouldSetSnow(u32 battler, u32 ability, u32 holdEffect)
{
    u32 weather = AI_GetWeather(AI_DATA);
    if (weather & (B_WEATHER_SNOW | B_WEATHER_HAIL))
        return FALSE;

    if (HasTraitWithAbility(battler, ability, ABILITY_SNOW_CLOAK)
      || HasTraitWithAbility(battler, ability, ABILITY_ICE_BODY)  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
      || IS_FORECAST_ABILITY(ability)
      || HasTraitWithAbility(battler, ability, ABILITY_SLUSH_RUSH)
      || IS_BATTLER_OF_TYPE(battler, TYPE_ICE)
      || HasMove(battler, MOVE_BLIZZARD)
      || HasMoveEffect(battler, EFFECT_AURORA_VEIL)
      || HasMoveEffect(battler, EFFECT_WEATHER_BALL))
    {
        return TRUE;
    }
    return FALSE;
}

void ProtectChecks(u32 battlerAtk, u32 battlerDef, u32 move, u32 predictedMove, s32 *score)
{
    // TODO more sophisticated logic
    u32 uses = gDisableStructs[battlerAtk].protectUses;

    /*if (GetMoveResultFlags(predictedMove) & (MOVE_RESULT_NO_EFFECT | MOVE_RESULT_MISSED))
    {
        ADJUST_SCORE_PTR(-5);
        return;
    }*/

    if (uses == 0)
    {
        // Don't waste protect turns when at max HP
        if(gBattleMons[battlerAtk].maxHP != 1 && gBattleMons[battlerAtk].hp == gBattleMons[battlerAtk].maxHP)
            ADJUST_SCORE_PTR(-1);
        else if (predictedMove != MOVE_NONE && predictedMove != 0xFFFF && !IS_MOVE_STATUS(predictedMove))
            ADJUST_SCORE_PTR(2);
        else if (Random() % 256 < 100)
            ADJUST_SCORE_PTR(1);
    }
    else
    {
        if (IsDoubleBattle())
            ADJUST_SCORE_PTR(-(2 * min(uses, 3)));
        else
            ADJUST_SCORE_PTR(-(min(uses, 3)));
    }

    if (gBattleMons[battlerAtk].status1 & (STATUS1_PSN_ANY | STATUS1_BURN | STATUS1_FROSTBITE)
     || gBattleMons[battlerAtk].status2 & (STATUS2_CURSED | STATUS2_INFATUATION)
     || gStatuses3[battlerAtk] & (STATUS3_PERISH_SONG | STATUS3_LEECHSEED | STATUS3_YAWN))
    {
        ADJUST_SCORE_PTR(-1);
    }

    if (gBattleMons[battlerDef].status1 & STATUS1_TOXIC_POISON
      || gBattleMons[battlerDef].status2 & (STATUS2_CURSED | STATUS2_INFATUATION)
      || gStatuses3[battlerDef] & (STATUS3_PERISH_SONG | STATUS3_LEECHSEED | STATUS3_YAWN))
        ADJUST_SCORE_PTR(2);
}

// stat stages
bool32 ShouldLowerStat(u32 battler, u32 battlerAbility, u32 stat)
{
    if (gBattleMons[battler].statStages[stat] > MIN_STAT_STAGE && !HasTraitWithAbility(battler, battlerAbility, ABILITY_CONTRARY))  /* AI_TRAIT_CHECKS STAT_STAGE_RULES DUAL_ABILITY_LOGIC */
    {
        if (AI_DATA->holdEffects[battler] == HOLD_EFFECT_CLEAR_AMULET
         || HasTraitWithAbility(battler, battlerAbility, ABILITY_CLEAR_BODY)
         || HasTraitWithAbility(battler, battlerAbility, ABILITY_WHITE_SMOKE)
         || HasTraitWithAbility(battler, battlerAbility, ABILITY_FULL_METAL_BODY))
            return FALSE;

        // If AI is faster and doesn't have any mons left, lowering speed doesn't give any
        if (stat == STAT_SPEED)
        {
            if (AI_WhoStrikesFirst(sBattler_AI, battler, AI_THINKING_STRUCT->moveConsidered) == AI_IS_FASTER
                && CountUsablePartyMons(sBattler_AI) == 0
                // Kleen | Only classic Electro Ball benefits from slowing the target.
                && (BattleTweakEnabled(TWEAK_SPEED_BALL) || !HasMoveEffect(sBattler_AI, EFFECT_ELECTRO_BALL)))
                return FALSE;
        }
        return TRUE;
    }

    return FALSE;
}

bool32 BattlerStatCanRise(u32 battler, u32 battlerAbility, u32 stat)
{
    if ((gBattleMons[battler].statStages[stat] < MAX_STAT_STAGE && !HasTraitWithAbility(battler, battlerAbility, ABILITY_CONTRARY))  /* AI_TRAIT_CHECKS STAT_STAGE_RULES DUAL_ABILITY_LOGIC */
      || (HasTraitWithAbility(battler, battlerAbility, ABILITY_CONTRARY) && gBattleMons[battler].statStages[stat] > MIN_STAT_STAGE))
        return TRUE;
    return FALSE;
}

bool32 AreBattlersStatsMaxed(u32 battlerId)
{
    u32 i;
    for (i = STAT_ATK; i < NUM_BATTLE_STATS; i++)
    {
        if (gBattleMons[battlerId].statStages[i] < MAX_STAT_STAGE)
            return FALSE;
    }
    return TRUE;
}

bool32 AnyStatIsRaised(u32 battlerId)
{
    u32 i;

    for (i = STAT_ATK; i < NUM_BATTLE_STATS; i++)
    {
        if (gBattleMons[battlerId].statStages[i] > DEFAULT_STAT_STAGE)
            return TRUE;
    }
    return FALSE;
}

u32 CountPositiveStatStages(u32 battlerId)
{
    u32 count = 0;
    u32 i;
    for (i = STAT_ATK; i < NUM_BATTLE_STATS; i++)
    {
        if (gBattleMons[battlerId].statStages[i] > DEFAULT_STAT_STAGE)
            count++;
    }
    return count;
}

u32 CountNegativeStatStages(u32 battlerId)
{
    u32 count = 0;
    u32 i;
    for (i = STAT_ATK; i < NUM_BATTLE_STATS; i++)
    {
        if (gBattleMons[battlerId].statStages[i] < DEFAULT_STAT_STAGE)
            count++;
    }
    return count;
}

bool32 ShouldLowerAttack(u32 battlerAtk, u32 battlerDef, u32 defAbility)
{
    if (AI_STRIKES_FIRST(battlerAtk, battlerDef, AI_THINKING_STRUCT->moveConsidered) && (AI_THINKING_STRUCT->aiFlags & AI_FLAG_TRY_TO_FAINT) && CanAIFaintTarget(battlerAtk, battlerDef, 0))
        return FALSE; // Don't bother lowering stats if can kill enemy.

    if (gBattleMons[battlerDef].statStages[STAT_ATK] > 4
      && HasMoveWithSplit(battlerDef, SPLIT_PHYSICAL)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_CONTRARY)  /* AI_TRAIT_CHECKS STAT_STAGE_RULES DUAL_ABILITY_LOGIC */
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_CLEAR_BODY)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_WHITE_SMOKE)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_FULL_METAL_BODY)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_HYPER_CUTTER)
      && AI_DATA->holdEffects[battlerDef] != HOLD_EFFECT_CLEAR_AMULET)
        return TRUE;
    return FALSE;
}

bool32 ShouldLowerDefense(u32 battlerAtk, u32 battlerDef, u32 defAbility)
{
    if (AI_STRIKES_FIRST(battlerAtk, battlerDef, AI_THINKING_STRUCT->moveConsidered) && (AI_THINKING_STRUCT->aiFlags & AI_FLAG_TRY_TO_FAINT) && CanAIFaintTarget(battlerAtk, battlerDef, 0))
        return FALSE; // Don't bother lowering stats if can kill enemy.

    if (gBattleMons[battlerDef].statStages[STAT_DEF] > 4
      && HasMoveWithSplit(battlerAtk, SPLIT_PHYSICAL)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_CONTRARY)  /* AI_TRAIT_CHECKS STAT_STAGE_RULES DUAL_ABILITY_LOGIC */
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_CLEAR_BODY)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_WHITE_SMOKE)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_FULL_METAL_BODY)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_BIG_PECKS)
      && AI_DATA->holdEffects[battlerDef] != HOLD_EFFECT_CLEAR_AMULET)
        return TRUE;
    return FALSE;
}

bool32 ShouldLowerSpeed(u32 battlerAtk, u32 battlerDef, u32 defAbility)
{
    if (AI_STRIKES_FIRST(battlerAtk, battlerDef, AI_THINKING_STRUCT->moveConsidered) && (AI_THINKING_STRUCT->aiFlags & AI_FLAG_TRY_TO_FAINT) && CanAIFaintTarget(battlerAtk, battlerDef, 0))
        return FALSE; // Don't bother lowering stats if can kill enemy.

    if (!AI_STRIKES_FIRST(battlerAtk, battlerDef, AI_THINKING_STRUCT->moveConsidered)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_CONTRARY)  /* AI_TRAIT_CHECKS STAT_STAGE_RULES DUAL_ABILITY_LOGIC */
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_CLEAR_BODY)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_FULL_METAL_BODY)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_WHITE_SMOKE)
      && AI_DATA->holdEffects[battlerDef] != HOLD_EFFECT_CLEAR_AMULET)
        return TRUE;
    return FALSE;
}

bool32 ShouldLowerSpAtk(u32 battlerAtk, u32 battlerDef, u32 defAbility)
{
    if (AI_STRIKES_FIRST(battlerAtk, battlerDef, AI_THINKING_STRUCT->moveConsidered) && (AI_THINKING_STRUCT->aiFlags & AI_FLAG_TRY_TO_FAINT) && CanAIFaintTarget(battlerAtk, battlerDef, 0))
        return FALSE; // Don't bother lowering stats if can kill enemy.

    if (gBattleMons[battlerDef].statStages[STAT_SPATK] > 4
      && HasMoveWithSplit(battlerDef, SPLIT_SPECIAL)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_CONTRARY)  /* AI_TRAIT_CHECKS STAT_STAGE_RULES DUAL_ABILITY_LOGIC */
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_CLEAR_BODY)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_FULL_METAL_BODY)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_WHITE_SMOKE)
      && AI_DATA->holdEffects[battlerDef] != HOLD_EFFECT_CLEAR_AMULET)
        return TRUE;
    return FALSE;
}

bool32 ShouldLowerSpDef(u32 battlerAtk, u32 battlerDef, u32 defAbility)
{
    if (AI_STRIKES_FIRST(battlerAtk, battlerDef, AI_THINKING_STRUCT->moveConsidered) && (AI_THINKING_STRUCT->aiFlags & AI_FLAG_TRY_TO_FAINT) && CanAIFaintTarget(battlerAtk, battlerDef, 0))
        return FALSE; // Don't bother lowering stats if can kill enemy.

    if (gBattleMons[battlerDef].statStages[STAT_SPDEF] > 4
      && HasMoveWithSplit(battlerAtk, SPLIT_SPECIAL)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_CONTRARY)  /* AI_TRAIT_CHECKS STAT_STAGE_RULES DUAL_ABILITY_LOGIC */
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_CLEAR_BODY)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_FULL_METAL_BODY)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_WHITE_SMOKE)
      && AI_DATA->holdEffects[battlerDef] != HOLD_EFFECT_CLEAR_AMULET)
        return TRUE;
    return FALSE;
}

bool32 ShouldLowerAccuracy(u32 battlerAtk, u32 battlerDef, u32 defAbility)
{
    if (AI_STRIKES_FIRST(battlerAtk, battlerDef, AI_THINKING_STRUCT->moveConsidered) && (AI_THINKING_STRUCT->aiFlags & AI_FLAG_TRY_TO_FAINT) && CanAIFaintTarget(battlerAtk, battlerDef, 0))
        return FALSE; // Don't bother lowering stats if can kill enemy.

    if (!HasTraitWithAbility(battlerDef, defAbility, ABILITY_CONTRARY)  /* AI_TRAIT_CHECKS STAT_STAGE_RULES DUAL_ABILITY_LOGIC */
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_CLEAR_BODY)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_WHITE_SMOKE)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_FULL_METAL_BODY)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_KEEN_EYE)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_MINDS_EYE)
      && (B_ILLUMINATE_EFFECT >= GEN_9 && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_ILLUMINATE))
      && AI_DATA->holdEffects[battlerDef] != HOLD_EFFECT_CLEAR_AMULET)
        return TRUE;
    return FALSE;
}

bool32 ShouldLowerEvasion(u32 battlerAtk, u32 battlerDef, u32 defAbility)
{
    if (AI_STRIKES_FIRST(battlerAtk, battlerDef, AI_THINKING_STRUCT->moveConsidered) && (AI_THINKING_STRUCT->aiFlags & AI_FLAG_TRY_TO_FAINT) && CanAIFaintTarget(battlerAtk, battlerDef, 0))
        return FALSE; // Don't bother lowering stats if can kill enemy.

    if (gBattleMons[battlerDef].statStages[STAT_EVASION] > DEFAULT_STAT_STAGE
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_CONTRARY)  /* AI_TRAIT_CHECKS STAT_STAGE_RULES DUAL_ABILITY_LOGIC */
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_CLEAR_BODY)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_FULL_METAL_BODY)
      && !HasTraitWithAbility(battlerDef, defAbility, ABILITY_WHITE_SMOKE)
      && AI_DATA->holdEffects[battlerDef] != HOLD_EFFECT_CLEAR_AMULET)
        return TRUE;
    return FALSE;
}

bool32 CanIndexMoveFaintTarget(u32 battlerAtk, u32 battlerDef, u32 index, u32 numHits)
{
    s32 dmg = AI_DATA->simulatedDmg[battlerAtk][battlerDef][index];

    if (numHits)
        dmg *= numHits;

    if (gBattleMons[battlerDef].hp <= dmg)
        return TRUE;
    return FALSE;
}

u16 *GetMovesArray(u32 battler)
{
    if (IsAiBattlerAware(battler))
        return gBattleMons[battler].moves;
    else
        return gBattleResources->battleHistory->usedMoves[battler];
}

bool32 HasOnlyMovesWithSplit(u32 battlerId, u32 split, bool32 onlyOffensive)
{
    u32 i;
    u16 *moves = GetMovesArray(battlerId);

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (onlyOffensive && IS_MOVE_STATUS(moves[i]))
            continue;
        if (moves[i] != MOVE_NONE && moves[i] != MOVE_UNAVAILABLE && GetBattleMoveSplit(moves[i]) != split)
            return FALSE;
    }

    return TRUE;
}

bool32 HasMoveWithSplit(u32 battler, u32 split)
{
    u32 i;
    u16 *moves = GetMovesArray(battler);

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (moves[i] != MOVE_NONE && moves[i] != MOVE_UNAVAILABLE && GetBattleMoveSplit(moves[i]) == split)
            return TRUE;
    }
    return FALSE;
}

bool32 HasMoveWithType(u32 battler, u32 type)
{
    s32 i;
    u16 *moves = GetMovesArray(battler);

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (moves[i] != MOVE_NONE && moves[i] != MOVE_UNAVAILABLE && (moves[i] == MOVE_TERRAIN_PULSE ? AI_GetTerrainPulseType(battler) : gBattleMoves[moves[i]].type) == type)
            return TRUE;
    }

    return FALSE;
}

bool32 HasMoveEffect(u32 battlerId, u32 moveEffect)
{
    s32 i;
    u16 *moves = GetMovesArray(battlerId);

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        u16 move = AI_ResolveMaxGuard(battlerId, moves[i]);
        if (move != MOVE_NONE && gBattleMoves[move].effect == moveEffect)
            return TRUE;
    }

    return FALSE;
}

bool32 HasMoveWithCriticalHitChance(u32 battlerId)
{
    //s32 i;
    //u16 *moves = GetMovesArray(battlerId);
//
    //for (i = 0; i < MAX_MON_MOVES; i++)
    //{
    //    if (moves[i] != MOVE_NONE && moves[i] != MOVE_UNAVAILABLE
    //        && gBattleMoves[moves[i]].criticalHitStage > 0)
    //        return TRUE;
    //}

    // RogueNote: todo
    return FALSE;
}

bool32 HasMove(u32 battlerId, u32 move)
{
    s32 i;
    u16 *moves = GetMovesArray(battlerId);

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (moves[i] != MOVE_NONE && moves[i] != MOVE_UNAVAILABLE && moves[i] == move)
            return TRUE;
    }

    return FALSE;
}

bool32 HasMoveWithLowAccuracy(u32 battlerAtk, u32 battlerDef, u32 accCheck, bool32 ignoreStatus, u32 atkAbility, u32 defAbility, u32 atkHoldEffect, u32 defHoldEffect)
{
    s32 i;
    u16 *moves = GetMovesArray(battlerAtk);
    u32 moveLimitations = AI_DATA->moveLimitations[battlerAtk];

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (moves[i] == MOVE_NONE || moves[i] == MOVE_UNAVAILABLE)
            continue;

        if (!(gBitTable[i] & moveLimitations))
        {
            if (ignoreStatus && IS_MOVE_STATUS(moves[i]))
                continue;
            else if ((!IS_MOVE_STATUS(moves[i]) && gBattleMoves[moves[i]].accuracy == 0)
              || AI_GetBattlerMoveTargetType(battlerAtk, moves[i]) & (MOVE_TARGET_USER | MOVE_TARGET_OPPONENTS_FIELD))
                continue;

            if (AI_DATA->moveAccuracy[battlerAtk][battlerDef][i] <= accCheck)
                return TRUE;
        }
    }

    return FALSE;
}

bool32 HasSleepMoveWithLowAccuracy(u32 battlerAtk, u32 battlerDef)
{
    u32 moveLimitations = AI_DATA->moveLimitations[battlerAtk];
    u32 i;
    u16 *moves = GetMovesArray(battlerAtk);

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (moves[i] == MOVE_NONE)
            break;
        if (!(gBitTable[i] & moveLimitations))
        {
            if (gBattleMoves[moves[i]].effect == EFFECT_SLEEP
              && AI_DATA->moveAccuracy[battlerAtk][battlerDef][i] < 85)
                return TRUE;
        }
    }
    return FALSE;
}

bool32 IsHealingMove(u32 move)
{
    return gBattleMoves[move].healBlockBanned;
}

bool32 HasHealingEffect(u32 battlerId)
{
    s32 i;
    u16 *moves = GetMovesArray(battlerId);

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (moves[i] != MOVE_NONE && moves[i] != MOVE_UNAVAILABLE && IsHealingMove(moves[i]))
            return TRUE;
    }

    return FALSE;
}

bool32 IsTrappingMoveEffect(u32 effect)
{
    switch (effect)
    {
    case EFFECT_MEAN_LOOK:
    case EFFECT_TRAP:
    case EFFECT_HIT_PREVENT_ESCAPE:
    case EFFECT_FAIRY_LOCK:
    //case EFFECT_NO_RETREAT:   // TODO
        return TRUE;
    default:
        return FALSE;
    }
}

bool32 HasTrappingMoveEffect(u32 battler)
{
    s32 i;
    u16 *moves = GetMovesArray(battler);

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (moves[i] != MOVE_NONE && moves[i] != MOVE_UNAVAILABLE && IsTrappingMoveEffect(gBattleMoves[moves[i]].effect))
            return TRUE;
    }

    return FALSE;
}

bool32 HasThawingMove(u32 battler)
{
    CHECK_MOVE_FLAG(thawsUser);
}

bool32 IsUngroundingEffect(u32 effect)
{
    switch (effect)
    {
    case EFFECT_MAGNET_RISE:
        return TRUE;
    default:
        return FALSE;
    }
}

// for anger point
bool32 IsAttackBoostMoveEffect(u32 effect)
{
    switch (effect)
    {
    case EFFECT_ATTACK_UP:
	case EFFECT_ATTACK_UP_2:
    case EFFECT_ATTACK_ACCURACY_UP:
    case EFFECT_ATTACK_SPATK_UP:
    case EFFECT_DRAGON_DANCE:
    case EFFECT_COIL:
    case EFFECT_BELLY_DRUM:
    case EFFECT_BULK_UP:
    case EFFECT_GROWTH:
    case EFFECT_FILLET_AWAY:
        return TRUE;
    default:
        return FALSE;
    }
}

bool32 IsStatRaisingEffect(u32 effect)
{
    switch (effect)
    {
    case EFFECT_ATTACK_UP:
	case EFFECT_ATTACK_UP_2:
	case EFFECT_DEFENSE_UP:
	case EFFECT_DEFENSE_UP_2:
    case EFFECT_DEFENSE_UP_3:
	case EFFECT_SPEED_UP:
	case EFFECT_SPEED_UP_2:
	case EFFECT_SPECIAL_ATTACK_UP:
	case EFFECT_SPECIAL_ATTACK_UP_2:
    case EFFECT_SPECIAL_ATTACK_UP_3:
	case EFFECT_SPECIAL_DEFENSE_UP:
	case EFFECT_SPECIAL_DEFENSE_UP_2:
    case EFFECT_ACCURACY_UP:
    case EFFECT_ACCURACY_UP_2:
    case EFFECT_EVASION_UP:
    case EFFECT_EVASION_UP_2:
    case EFFECT_MINIMIZE:
    case EFFECT_DEFENSE_CURL:
	case EFFECT_CALM_MIND:
    case EFFECT_COSMIC_POWER:
	case EFFECT_DRAGON_DANCE:
	case EFFECT_ACUPRESSURE:
	case EFFECT_SHELL_SMASH:
	case EFFECT_SHIFT_GEAR:
	case EFFECT_ATTACK_ACCURACY_UP:
	case EFFECT_ATTACK_SPATK_UP:
	case EFFECT_GROWTH:
	case EFFECT_COIL:
	case EFFECT_QUIVER_DANCE:
    case EFFECT_BULK_UP:
    case EFFECT_GEOMANCY:
    case EFFECT_STOCKPILE:
    case EFFECT_VICTORY_DANCE:
        return TRUE;
    case EFFECT_CHARGE:
        return B_CHARGE_SPDEF_RAISE >= GEN_5;
    default:
        return FALSE;
    }
}

bool32 IsStatLoweringEffect(u32 effect)
{
    // ignore other potentially-beneficial effects like defog, gravity
    switch (effect)
    {
    case EFFECT_ATTACK_DOWN:
    case EFFECT_DEFENSE_DOWN:
    case EFFECT_SPEED_DOWN:
    case EFFECT_SPECIAL_ATTACK_DOWN:
    case EFFECT_SPECIAL_DEFENSE_DOWN:
    case EFFECT_ACCURACY_DOWN:
    case EFFECT_EVASION_DOWN:
    case EFFECT_ATTACK_DOWN_2:
    case EFFECT_DEFENSE_DOWN_2:
    case EFFECT_SPEED_DOWN_2:
    case EFFECT_SPECIAL_ATTACK_DOWN_2:
    case EFFECT_SPECIAL_DEFENSE_DOWN_2:
    case EFFECT_ACCURACY_DOWN_2:
    case EFFECT_EVASION_DOWN_2:
    case EFFECT_TICKLE:
    case EFFECT_CAPTIVATE:
    case EFFECT_NOBLE_ROAR:
        return TRUE;
    default:
        return FALSE;
    }
}

bool32 HasDamagingMove(u32 battlerId)
{
    u32 i;
    u16 *moves = GetMovesArray(battlerId);

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (moves[i] != MOVE_NONE && moves[i] != MOVE_UNAVAILABLE && gBattleMoves[moves[i]].power != 0)
            return TRUE;
    }

    return FALSE;
}

bool32 HasDamagingMoveOfType(u32 battlerId, u32 type)
{
    s32 i;
    u16 *moves = GetMovesArray(battlerId);

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        if (moves[i] != MOVE_NONE && moves[i] != MOVE_UNAVAILABLE
          && (moves[i] == MOVE_TERRAIN_PULSE ? AI_GetTerrainPulseType(battlerId) : gBattleMoves[moves[i]].type) == type && gBattleMoves[moves[i]].power != 0)
            return TRUE;
    }

    return FALSE;
}

bool32 HasSubstituteIgnoringMove(u32 battler)
{
    CHECK_MOVE_FLAG(ignoresSubstitute);
}

bool32 HasSoundMove(u32 battler)
{
    CHECK_MOVE_FLAG(soundMove);
}

bool32 HasHighCritRatioMove(u32 battler)
{
    CHECK_MOVE_FLAG(highCritRatio);
}

bool32 HasMagicCoatAffectedMove(u32 battler)
{
    CHECK_MOVE_FLAG(magicCoatAffected);
}

bool32 HasSnatchAffectedMove(u32 battler)
{
    CHECK_MOVE_FLAG(snatchAffected);
}

bool32 IsEncoreEncouragedEffect(u32 moveEffect)
{
    u32 i;

    for (i = 0; i < ARRAY_COUNT(sEncouragedEncoreEffects); i++)
    {
        if (moveEffect == sEncouragedEncoreEffects[i])
            return TRUE;
    }
    return FALSE;
}

bool32 IsChargingMove(u32 battlerAtk, u32 effect)
{
    // Kleen | Scoring still passes the base effect for damaging Max Moves.
    if (AI_DATA->shouldDynamax[battlerAtk] || ShouldUseMaxMove(battlerAtk, MOVE_NONE))
        return FALSE;

    switch (effect)
    {
    case EFFECT_ICE_BURN:  /* ICE_CHARGE_MOVES */
    case EFFECT_FREEZE_SHOCK:
        // Kleen | A Herb works in both modes. Only the enhanced moves
        // can skip a turn through the field or a personal ability.
        if ((gBattleMons[battlerAtk].status2 & STATUS2_MULTIPLETURNS)
            || AI_DATA->holdEffects[battlerAtk] == HOLD_EFFECT_POWER_HERB)
            return FALSE;
        if (!BattleTweakEnabled(TWEAK_ICE_CHARGE))
            return TRUE;
        if (effect == EFFECT_FREEZE_SHOCK)
            return !(GetMoveTerrain(battlerAtk, AI_DATA->abilities[battlerAtk]) & STATUS_FIELD_ELECTRIC_TERRAIN);
        return !MoveUsesSun(battlerAtk, AI_DATA->abilities[battlerAtk])
            && (AI_DATA->holdEffects[battlerAtk] == HOLD_EFFECT_UTILITY_UMBRELLA || !(AI_GetWeather(AI_DATA) & B_WEATHER_SUN));
    case EFFECT_SOLAR_BEAM:
        if (MoveUsesSun(battlerAtk, AI_DATA->abilities[battlerAtk]) || (AI_GetWeather(AI_DATA) & B_WEATHER_SUN))  /* AI_TRAIT_CHECKS PERSONAL_SUN */
            return FALSE;
        return AI_DATA->holdEffects[battlerAtk] != HOLD_EFFECT_POWER_HERB;
    case EFFECT_ELECTRO_SHOT:
        if (!MoveUsesSun(battlerAtk, AI_DATA->abilities[battlerAtk]) && (AI_GetWeather(AI_DATA) & B_WEATHER_RAIN))
            return FALSE;
    case EFFECT_SKULL_BASH:
    case EFFECT_METEOR_BEAM:
    case EFFECT_TWO_TURNS_ATTACK:
        if (AI_DATA->holdEffects[battlerAtk] == HOLD_EFFECT_POWER_HERB)
            return FALSE;
        return TRUE;
    default:
        return FALSE;
    }
}

static u32 GetLeechSeedDamage(u32 battlerId)
{
    u32 damage = 0;
    if ((gStatuses3[battlerId] & STATUS3_LEECHSEED)
     && gBattleMons[gStatuses3[battlerId] & STATUS3_LEECHSEED_BATTLER].hp != 0)
     {
        damage = GetNonDynamaxMaxHP(battlerId) / 8;
        if (damage == 0)
            damage = 1;
     }
     return damage;
}

static u32 GetNightmareDamage(u32 battlerId)
{
    u32 damage = 0;
    if ((gBattleMons[battlerId].status2 & STATUS2_NIGHTMARE) && gBattleMons[battlerId].status1 & STATUS1_SLEEP)
    {
        damage = GetNonDynamaxMaxHP(battlerId) / 4;
        if (damage == 0)
            damage = 1;
    }
    return damage;
}

static u32 GetCurseDamage(u32 battlerId)
{
    u32 damage = 0;
    if (gBattleMons[battlerId].status2 & STATUS2_CURSED)
    {
        damage = GetNonDynamaxMaxHP(battlerId) / 4;
        if (damage == 0)
            damage = 1;
    }
    return damage;
}

static u32 GetTrapDamage(u32 battlerId)
{
    if (!(gBattleMons[battlerId].status2 & STATUS2_WRAPPED))
        return 0;
    return GetBindingDamage(battlerId, TRUE);
}

static u32 GetPoisonDamage(u32 battlerId)
{
    u32 status = gBattleMons[battlerId].status1;
    if (!(status & (STATUS1_POISON | STATUS1_TOXIC_POISON))
        || HasTraitWithAbility(battlerId, AI_DATA->abilities[battlerId], ABILITY_POISON_HEAL))  /* AI_TRAIT_CHECKS POISON_HEAL_CONFLICT DUAL_ABILITY_LOGIC */
        return 0;

    // Kleen | Scoring multiple moves must never advance live Toxic turns.
    // The real end-of-turn handler increments once and caps the count at 15.
    u32 hp = GetNonDynamaxMaxHP(battlerId);
    if (status & STATUS1_POISON)
        return max(1, hp / 8);
    u32 turns = (status & STATUS1_TOXIC_COUNTER) / STATUS1_TOXIC_TURN(1);
    return max(1, hp / 16) * min(15, turns + 1);
}

static bool32 BattlerAffectedBySandstorm(u32 battlerId, u32 ability)
{
    if (!IS_BATTLER_OF_TYPE(battlerId, TYPE_ROCK)
      && !IS_BATTLER_OF_TYPE(battlerId, TYPE_GROUND)
      && !IS_BATTLER_OF_TYPE(battlerId, TYPE_STEEL)
      && !HasTraitWithAbility(battlerId, ability, ABILITY_SAND_VEIL)  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
      && !HasTraitWithAbility(battlerId, ability, ABILITY_SAND_FORCE)
      && !HasTraitWithAbility(battlerId, ability, ABILITY_SAND_RUSH)
      && !HasTraitWithAbility(battlerId, ability, ABILITY_OVERCOAT))
        return TRUE;
    return FALSE;
}

static bool32 BattlerAffectedByHail(u32 battlerId, u32 ability)
{
    if (!IS_BATTLER_OF_TYPE(battlerId, TYPE_ICE)
      && !HasTraitWithAbility(battlerId, ability, ABILITY_SNOW_CLOAK)
      && !HasTraitWithAbility(battlerId, ability, ABILITY_OVERCOAT)
      && !HasTraitWithAbility(battlerId, ability, ABILITY_ICE_BODY))
        return TRUE;
    return FALSE;
}

// Kleen | Weather expires before damage. Compare the actual unboosted
// tick to the remaining live HP, including for Dynamax and Gigantamax.
static u32 GetWeatherDamage(u32 battlerId, u32 ability)
{
    u32 weather = AI_GetWeather(AI_DATA);
    if (!(weather & (B_WEATHER_SANDSTORM | B_WEATHER_HAIL))
        || (!(weather & (B_WEATHER_SANDSTORM_PERMANENT | B_WEATHER_HAIL_PERMANENT))
            && gWishFutureKnock.weatherDuration == 1)
        || (gStatuses3[battlerId] & (STATUS3_UNDERGROUND | STATUS3_UNDERWATER))
        || AI_DATA->holdEffects[battlerId] == HOLD_EFFECT_SAFETY_GOGGLES
        || HasTraitWithAbility(battlerId, ability, ABILITY_MAGIC_GUARD))
        return 0;

    if (((weather & B_WEATHER_SANDSTORM) && BattlerAffectedBySandstorm(battlerId, ability))
        || ((weather & B_WEATHER_HAIL) && BattlerAffectedByHail(battlerId, ability)))
    {
        u32 hp = GetNonDynamaxMaxHP(battlerId);
        return max(1, hp / 16);
    }
    return 0;
}

// Kleen | These two side timers count down before their damage scripts.
// Salt Cure instead stays with the recipient until it switches out.
static u32 GetResidualFieldDamage(u32 battler)
{
    u32 side = GetBattlerSide(battler);
    u32 damage = 0;
    u32 hp = GetNonDynamaxMaxHP(battler);
    if ((gSideStatuses[side] & SIDE_STATUS_DAMAGE_NON_TYPES) && gSideTimers[side].damageNonTypesTimer > 1
        && !IS_BATTLER_OF_TYPE(battler, gSideTimers[side].damageNonTypesType))
        damage += max(1, hp / 6);
    if ((gSideStatuses[side] & SIDE_STATUS_SEA_OF_FIRE) && gSideTimers[side].seaOfFireTimer > 1
        && !IS_BATTLER_OF_TYPE(battler, TYPE_FIRE))
        damage += max(1, hp / 8);
    if (gStatuses4[battler] & STATUS4_SALT_CURE)
    {
        u32 divisor = IS_BATTLER_OF_TYPE(battler, TYPE_STEEL) || IS_BATTLER_OF_TYPE(battler, TYPE_WATER) ? 4 : 8;
        damage += max(1, hp / divisor);
    }
    return damage;
}

u32 GetBattlerSecondaryDamage(u32 battlerId)
{
    u32 ability = AI_DATA->abilities[battlerId];
    if (HasTraitWithAbility(battlerId, ability, ABILITY_MAGIC_GUARD))
        return 0;

    return GetLeechSeedDamage(battlerId)
         + GetNightmareDamage(battlerId)
         + GetCurseDamage(battlerId)
         + GetTrapDamage(battlerId)
         + GetPoisonDamage(battlerId)
         + GetWeatherDamage(battlerId, ability)
         + GetResidualFieldDamage(battlerId);
}

bool32 BattlerWillFaintFromWeather(u32 battler, u32 ability)
{
    return gBattleMons[battler].hp && gBattleMons[battler].hp <= GetWeatherDamage(battler, ability);
}

bool32 BattlerWillFaintFromSecondaryDamage(u32 battler, u32 ability)
{
    return gBattleMons[battler].hp && gBattleMons[battler].hp <= GetBattlerSecondaryDamage(battler);
}

static bool32 AnyUsefulStatIsRaised(u32 battler)
{
    u32 statId;

    for (statId = STAT_ATK; statId < NUM_BATTLE_STATS; statId++)
    {
        if (gBattleMons[battler].statStages[statId] > DEFAULT_STAT_STAGE)
        {
            switch (statId)
            {
            case STAT_ATK:
                if (HasMoveWithSplit(battler, SPLIT_PHYSICAL))
                    return TRUE;
                break;
            case STAT_SPATK:
                if (HasMoveWithSplit(battler, SPLIT_SPECIAL))
                    return TRUE;
                break;
            case STAT_SPEED:
                return TRUE;
            }
        }
    }

    return FALSE;
}

enum {
    DONT_PIVOT,
    CAN_TRY_PIVOT,
    PIVOT,
};
bool32 ShouldPivot(u32 battlerAtk, u32 battlerDef, u32 defAbility, u32 move, u32 moveIndex)
{
    bool32 hasStatBoost = AnyUsefulStatIsRaised(battlerAtk) || gBattleMons[battlerDef].statStages[STAT_EVASION] >= 9; //Significant boost in evasion for any class
    bool32 shouldSwitch;
    u32 battlerToSwitch;

    shouldSwitch = AI_PreviewSwitch(battlerAtk, &battlerToSwitch);

    if (PartyBattlerShouldAvoidHazards(battlerAtk, battlerToSwitch))
        return DONT_PIVOT;

    if (!IsDoubleBattle())
    {
        if (CountUsablePartyMons(battlerAtk) == 0)
            return CAN_TRY_PIVOT; // can't switch, but attack might still be useful

        //TODO - predict opponent switching
        /*if (IsPredictedToSwitch(battlerDef, battlerAtk) && !hasStatBoost)
            return PIVOT; // Try pivoting so you can switch to a better matchup to counter your new opponent*/

        if (AI_WhoStrikesFirst(battlerAtk, battlerDef, move) == AI_IS_FASTER) // Attacker goes first
        {
            if (!CanAIFaintTarget(battlerAtk, battlerDef, 0)) // Can't KO foe otherwise
            {
                if (CanAIFaintTarget(battlerAtk, battlerDef, 2))
                {
                    // attacker can kill target in two hits (theoretically)
                    if (CanTargetFaintAi(battlerDef, battlerAtk))
                        return PIVOT;   // Won't get the two turns, pivot

                    if (!IS_MOVE_STATUS(move) && (shouldSwitch
                        || (AtMaxHp(battlerDef) && (AI_DATA->holdEffects[battlerDef] == HOLD_EFFECT_FOCUS_SASH
                        || (B_STURDY >= GEN_5 && HasTraitWithAbility(battlerDef, defAbility, ABILITY_STURDY))  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
                        || HasTraitWithAbility(battlerDef, defAbility, ABILITY_MULTISCALE)
                        || HasTraitWithAbility(battlerDef, defAbility, ABILITY_SHADOW_SHIELD)))))
                        return PIVOT;   // pivot to break sash/sturdy/multiscale
                }
                else if (!hasStatBoost)
                {
                    if (!IS_MOVE_STATUS(move) && (AtMaxHp(battlerDef) && (AI_DATA->holdEffects[battlerDef] == HOLD_EFFECT_FOCUS_SASH
                        || (B_STURDY >= GEN_5 && HasTraitWithAbility(battlerDef, defAbility, ABILITY_STURDY))
                        || HasTraitWithAbility(battlerDef, defAbility, ABILITY_MULTISCALE)
                        || HasTraitWithAbility(battlerDef, defAbility, ABILITY_SHADOW_SHIELD))))
                        return PIVOT;   // pivot to break sash/sturdy/multiscale

                    if (shouldSwitch)
                        return PIVOT;

                    /* TODO - check if switchable mon unafffected by/will remove hazards
                    if (gSideStatuses[battlerAtk] & SIDE_STATUS_SPIKES && switchScore >= SWITCHING_INCREASE_CAN_REMOVE_HAZARDS)
                        return PIVOT;*/

                    /*if (BattlerWillFaintFromSecondaryDamage(battlerAtk, AI_DATA->abilities[battlerAtk]) && switchScore >= SWITCHING_INCREASE_WALLS_FOE)
                        return PIVOT;*/

                    /*if (IsClassDamager(class) && switchScore >= SWITCHING_INCREASE_HAS_SUPER_EFFECTIVE_MOVE)
                    {
                        bool32 physMoveInMoveset = PhysicalMoveInMoveset(battlerAtk);
                        bool32 specMoveInMoveset = SpecialMoveInMoveset(battlerAtk);

                        //Pivot if attacking stats are bad
                        if (physMoveInMoveset && !specMoveInMoveset)
                        {
                            if (STAT_STAGE_ATK < 6)
                                return PIVOT;
                        }
                        else if (!physMoveInMoveset && specMoveInMoveset)
                        {
                            if (STAT_STAGE_SPATK < 6)
                                return PIVOT;
                        }
                        else if (physMoveInMoveset && specMoveInMoveset)
                        {
                            if (STAT_STAGE_ATK < 6 && STAT_STAGE_SPATK < 6)
                                return PIVOT;
                        }

                        return CAN_TRY_PIVOT;
                    }*/
                }
            }
        }
        else // Opponent Goes First
        {
            if (CanTargetFaintAi(battlerDef, battlerAtk))
            {
                if (gBattleMoves[move].effect == EFFECT_TELEPORT)
                    return DONT_PIVOT; // If you're going to faint because you'll go second, use a different move
                else
                    return CAN_TRY_PIVOT; // You're probably going to faint anyways so if for some reason you don't, better switch
            }
            else if (CanTargetFaintAiWithMod(battlerDef, battlerAtk, 0, 2)) // Foe can 2HKO AI
            {
                if (CanAIFaintTarget(battlerAtk, battlerDef, 0))
                {
                    if (!BattlerWillFaintFromSecondaryDamage(battlerAtk, AI_DATA->abilities[battlerAtk]))
                        return CAN_TRY_PIVOT; // Use this move to KO if you must
                }
                else // Can't KO the foe
                {
                    return PIVOT;
                }
            }
            else // Foe can 3HKO+ AI
            {
                if (CanAIFaintTarget(battlerAtk, battlerDef, 0))
                {
                    if (!BattlerWillFaintFromSecondaryDamage(battlerAtk, AI_DATA->abilities[battlerAtk]) // This is the only move that can KO
                      && !hasStatBoost) //You're not wasting a valuable stat boost
                    {
                        return CAN_TRY_PIVOT;
                    }
                }
                else if (CanAIFaintTarget(battlerAtk, battlerDef, 2))
                {
                    // can knock out foe in 2 hits
                    if (IS_MOVE_STATUS(move) && (shouldSwitch //Damaging move
                      //&& (switchScore >= SWITCHING_INCREASE_RESIST_ALL_MOVES + SWITCHING_INCREASE_KO_FOE //remove hazards
                     || (AI_DATA->holdEffects[battlerDef] == HOLD_EFFECT_FOCUS_SASH && AtMaxHp(battlerDef))))
                        return DONT_PIVOT; // Pivot to break the sash
                    else
                        return CAN_TRY_PIVOT;
                }
                else
                {
                    //if (IsClassDamager(class) && switchScore >= SWITCHING_INCREASE_KO_FOE)
                        //return PIVOT; //Only switch if way better matchup

                    if (!hasStatBoost)
                    {
                        // TODO - check if switching prevents/removes hazards
                        //if (gSideStatuses[battlerAtk] & SIDE_STATUS_SPIKES && switchScore >= SWITCHING_INCREASE_CAN_REMOVE_HAZARDS)
                            //return PIVOT;

                        // TODO - not always a good idea
                        //if (BattlerWillFaintFromSecondaryDamage(battlerAtk) && switchScore >= SWITCHING_INCREASE_HAS_SUPER_EFFECTIVE_MOVE)
                            //return PIVOT;

                        /*if (IsClassDamager(class) && switchScore >= SWITCHING_INCREASE_HAS_SUPER_EFFECTIVE_MOVE)
                        {
                            bool32 physMoveInMoveset = PhysicalMoveInMoveset(battlerAtk);
                            bool32 specMoveInMoveset = SpecialMoveInMoveset(battlerAtk);

                            //Pivot if attacking stats are bad
                            if (physMoveInMoveset && !specMoveInMoveset)
                            {
                                if (STAT_STAGE_ATK < 6)
                                    return PIVOT;
                            }
                            else if (!physMoveInMoveset && specMoveInMoveset)
                            {
                                if (STAT_STAGE_SPATK < 6)
                                    return PIVOT;
                            }
                            else if (physMoveInMoveset && specMoveInMoveset)
                            {
                                if (STAT_STAGE_ATK < 6 && STAT_STAGE_SPATK < 6)
                                    return PIVOT;
                            }
                        }*/

                        return CAN_TRY_PIVOT;
                    }
                }
            }
        }
    }

    return DONT_PIVOT;
}

// Kleen | All inputs come from the public turn view. A masked player slot
// is unknown, not proof the player has no item. Don't award removal bonuses
// for it, or reject a transfer solely because its contents are unknown.
bool32 AI_CanChangeItems(u32 attacker, u32 target, u32 move)
{
    u32 effect = gBattleMoves[move].effect;
    u16 ours = AI_DATA->items[attacker], theirs = AI_DATA->items[target];
    bool32 knockedOff = gWishFutureKnock.knockedOffMons[GetBattlerSide(target)] & gBitTable[gBattlerPartyIndexes[target]];

    if (DoesSubstituteBlockMove(attacker, target, move))
        return FALSE;

    // Bestow gives without taking. Neither Klutz nor a lack of a passive
    // effect makes a held item disappear.
    if (effect == EFFECT_BESTOW)
        return ours != ITEM_NONE && theirs == ITEM_NONE && !knockedOff
            && CanBattlerGetOrLoseItem(attacker, ours) && CanBattlerGetOrLoseItem(target, ours);

    if (HasTraitWithAbility(target, AI_DATA->abilities[target], ABILITY_STICKY_HOLD)
        && (AI_DATA->holdEffects[target] == HOLD_EFFECT_ABILITY_SHIELD
            || !DoesBattlerIgnoreAbilityChecks(attacker, AI_DATA->abilities[attacker], move)))
        return FALSE;

    // The trainer restriction applies to stealing and swapping, not to
    // knocking an item off. A swap must be legal in both directions.
    switch (effect)
    {
    case EFFECT_KNOCK_OFF:
        return theirs != ITEM_NONE && CanKnockOffTargetItem(attacker, target, theirs);
    case EFFECT_THIEF:
        return ours == ITEM_NONE && theirs != ITEM_NONE && CanStealItem(attacker, target, theirs);
    case EFFECT_TRICK:
        if (knockedOff && !(gBattleTypeFlags & (BATTLE_TYPE_LINK | BATTLE_TYPE_EREADER_TRAINER
                                             | BATTLE_TYPE_FRONTIER | BATTLE_TYPE_RECORDED_LINK)))
            return FALSE;
        if (ours != ITEM_NONE && (!CanBattlerGetOrLoseItem(attacker, ours) || !CanBattlerGetOrLoseItem(target, ours)))
            return FALSE;
        return CanStealItem(attacker, target, theirs);
    case EFFECT_CORROSIVE_GAS:
        return theirs == ITEM_NONE ? !IsAiBattlerAware(target) && !knockedOff : CanBattlerGetOrLoseItem(target, theirs);
    default:
        return theirs != ITEM_NONE && CanBattlerGetOrLoseItem(target, theirs);
    }
}

// status checks
bool32 IsBattlerIncapacitated(u32 battler, u32 ability)
{
    if ((gBattleMons[battler].status1 & STATUS1_FREEZE) && !HasThawingMove(battler))
        return TRUE;    // if battler has thawing move we assume they will definitely use it, and thus being frozen should be neglected

    if (gBattleMons[battler].status1 & STATUS1_SLEEP)
        return TRUE;

    if (gBattleMons[battler].status2 & STATUS2_RECHARGE || (HasTraitWithAbility(battler, ability, ABILITY_TRUANT) && gDisableStructs[battler].truantCounter != 0))
        return TRUE;

    return FALSE;
}

bool32 AI_CanSleep(u32 battler, u32 ability)
{
    if (HasTraitWithAbility(battler, ability, ABILITY_INSOMNIA)  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
      || HasTraitWithAbility(battler, ability, ABILITY_VITAL_SPIRIT)
      || HasTraitWithAbility(battler, ability, ABILITY_COMATOSE)
      || gBattleMons[battler].status1 & STATUS1_ANY
      || gSideStatuses[GetBattlerSide(battler)] & SIDE_STATUS_SAFEGUARD
      || HasTraitWithAbility(battler, ability, ABILITY_PURIFYING_SALT)
      || AI_IsAbilityOnSide(battler, ABILITY_SWEET_VEIL)
      || AI_IsTerrainAffected(battler, STATUS_FIELD_MISTY_TERRAIN | STATUS_FIELD_ELECTRIC_TERRAIN)
      || IsAbilityStatusProtected(battler))
        return FALSE;
    return TRUE;
}

bool32 AI_CanPutToSleep(u32 battlerAtk, u32 battlerDef, u32 defAbility, u32 move, u32 partnerMove)
{
    if (!AI_CanSleep(battlerDef, defAbility)
      || DoesSubstituteBlockMove(battlerAtk, battlerDef, move)
      || PartnerMoveEffectIsStatusSameTarget(BATTLE_PARTNER(battlerAtk), battlerDef, partnerMove))   // shouldn't try to sleep mon that partner is trying to make sleep
        return FALSE;
    return TRUE;
}

static bool32 AI_CanBePoisoned(u32 battlerAtk, u32 battlerDef, u32 move)
{
    u32 ability = AI_DATA->abilities[battlerDef];

    if (!(CanPoisonType(battlerAtk, battlerDef))
     || gSideStatuses[GetBattlerSide(battlerDef)] & SIDE_STATUS_SAFEGUARD
     || gBattleMons[battlerDef].status1 & STATUS1_ANY
     || HasTraitWithAbility(battlerDef, ability, ABILITY_IMMUNITY)  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
     || HasTraitWithAbility(battlerDef, ability, ABILITY_COMATOSE)
     || AI_IsAbilityOnSide(battlerDef, ABILITY_PASTEL_VEIL)
     || HasTraitWithAbility(battlerDef, ability, ABILITY_PURIFYING_SALT)
     || IsAbilityStatusProtected(battlerDef)
     || AI_IsTerrainAffected(battlerDef, STATUS_FIELD_MISTY_TERRAIN))
        return FALSE;
    return TRUE;
}

bool32 ShouldPoisonSelf(u32 battler, u32 ability)
{
    if (AI_CanBePoisoned(battler, battler, 0) && (
     HasTraitWithAbility(battler, ability, ABILITY_MARVEL_SCALE)
      || HasTraitWithAbility(battler, ability, ABILITY_POISON_HEAL)  /* AI_TRAIT_CHECKS POISON_HEAL_CONFLICT DUAL_ABILITY_LOGIC */
      || HasTraitWithAbility(battler, ability, ABILITY_QUICK_FEET)
      || HasTraitWithAbility(battler, ability, ABILITY_MAGIC_GUARD)
      || (HasTraitWithAbility(battler, ability, ABILITY_TOXIC_BOOST) && HasMoveWithSplit(battler, SPLIT_PHYSICAL))
      || (HasTraitWithAbility(battler, ability, ABILITY_GUTS) && HasMoveWithSplit(battler, SPLIT_PHYSICAL))
      || HasMoveEffect(battler, EFFECT_FACADE)
      || HasMoveEffect(battler, EFFECT_PSYCHO_SHIFT)))
        return TRUE;    // battler can be poisoned and has move/ability that synergizes with being poisoned
    return FALSE;
}

bool32 AI_CanPoison(u32 battlerAtk, u32 battlerDef, u32 defAbility, u32 move, u32 partnerMove)
{
    if (!AI_CanBePoisoned(battlerAtk, battlerDef, move)
      || AI_GetMoveEffectiveness(move, battlerAtk, battlerDef) == AI_EFFECTIVENESS_x0
      || DoesSubstituteBlockMove(battlerAtk, battlerDef, move)
      || PartnerMoveEffectIsStatusSameTarget(BATTLE_PARTNER(battlerAtk), battlerDef, partnerMove))
        return FALSE;
    else if (!HasTraitWithAbility(battlerDef, defAbility, ABILITY_CORROSION) && (IS_BATTLER_OF_TYPE(battlerDef, TYPE_POISON) || IS_BATTLER_OF_TYPE(battlerDef, TYPE_STEEL)))
        return FALSE;
    else if (IsValidDoubleBattle(battlerAtk) && HasTraitWithAbility(BATTLE_PARTNER(battlerDef), AI_DATA->abilities[BATTLE_PARTNER(battlerDef)], ABILITY_PASTEL_VEIL))
        return FALSE;

    return TRUE;
}

static bool32 AI_CanBeParalyzed(u32 battler, u32 ability)
{
    if (HasTraitWithAbility(battler, ability, ABILITY_LIMBER)  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
      || HasTraitWithAbility(battler, ability, ABILITY_COMATOSE)
      || IS_BATTLER_OF_TYPE(battler, TYPE_ELECTRIC)
      || gBattleMons[battler].status1 & STATUS1_ANY
      || HasTraitWithAbility(battler, ability, ABILITY_PURIFYING_SALT)
      || AI_IsTerrainAffected(battler, STATUS_FIELD_MISTY_TERRAIN)
      || IsAbilityStatusProtected(battler))
        return FALSE;
    return TRUE;
}

bool32 AI_CanParalyze(u32 battlerAtk, u32 battlerDef, u32 defAbility, u32 move, u32 partnerMove)
{
    if (!AI_CanBeParalyzed(battlerDef, defAbility)
      || AI_GetMoveEffectiveness(move, battlerAtk, battlerDef) == AI_EFFECTIVENESS_x0
      || gSideStatuses[GetBattlerSide(battlerDef)] & SIDE_STATUS_SAFEGUARD
      || DoesSubstituteBlockMove(battlerAtk, battlerDef, move)
      || PartnerMoveEffectIsStatusSameTarget(BATTLE_PARTNER(battlerAtk), battlerDef, partnerMove))
        return FALSE;
    return TRUE;
}

bool32 AI_CanBeConfused(u32 battler, u32 ability)
{
    if ((gBattleMons[battler].status2 & STATUS2_CONFUSION)
      || (HasTraitWithAbility(battler, ability, ABILITY_OWN_TEMPO))  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
      || AI_IsTerrainAffected(battler, STATUS_FIELD_MISTY_TERRAIN))
        return FALSE;
    return TRUE;
}

bool32 AI_CanConfuse(u32 battlerAtk, u32 battlerDef, u32 defAbility, u32 battlerAtkPartner, u32 move, u32 partnerMove)
{
    if (!AI_CanBeConfused(battlerDef, defAbility)
      || AI_GetMoveEffectiveness(move, battlerAtk, battlerDef) == AI_EFFECTIVENESS_x0
      || gSideStatuses[GetBattlerSide(battlerDef)] & SIDE_STATUS_SAFEGUARD
      || DoesSubstituteBlockMove(battlerAtk, battlerDef, move)
      || DoesPartnerHaveSameMoveEffect(battlerAtkPartner, battlerDef, move, partnerMove))
    {
        return FALSE;
    }

    return TRUE;
}

bool32 AI_CanBeBurned(u32 battler, u32 ability)
{
    // Kleen | Match CanBeBurned for both slots. Thermal Exchange blocks
    // the status even when the Fire attack itself would deal damage.
    if (HasTraitWithAbility(battler, ability, ABILITY_WATER_VEIL)  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
      || HasTraitWithAbility(battler, ability, ABILITY_WATER_BUBBLE)
      || HasTraitWithAbility(battler, ability, ABILITY_COMATOSE)
      || HasTraitWithAbility(battler, ability, ABILITY_THERMAL_EXCHANGE)
      || HasTraitWithAbility(battler, ability, ABILITY_PURIFYING_SALT)
      || IS_BATTLER_OF_TYPE(battler, TYPE_FIRE)
      || gBattleMons[battler].status1 & STATUS1_ANY
      || AI_IsTerrainAffected(battler, STATUS_FIELD_MISTY_TERRAIN)
      || IsAbilityStatusProtected(battler)
      || gSideStatuses[GetBattlerSide(battler)] & SIDE_STATUS_SAFEGUARD)
        return FALSE;
    return TRUE;
}

bool32 AI_CanGetFrostbite(u32 battler, u32 ability)
{
    if (HasTraitWithAbility(battler, ability, ABILITY_MAGMA_ARMOR)
      || HasTraitWithAbility(battler, ability, ABILITY_COMATOSE)
      || IS_BATTLER_OF_TYPE(battler, TYPE_ICE)
      || gBattleMons[battler].status1 & STATUS1_ANY
      || HasTraitWithAbility(battler, ability, ABILITY_PURIFYING_SALT)
      || AI_IsTerrainAffected(battler, STATUS_FIELD_MISTY_TERRAIN)
      || IsAbilityStatusProtected(battler)
      || gSideStatuses[GetBattlerSide(battler)] & SIDE_STATUS_SAFEGUARD)
        return FALSE;
    return TRUE;
}

bool32 ShouldBurnSelf(u32 battler, u32 ability)
{
    if (AI_CanBeBurned(battler, ability) && (
     HasTraitWithAbility(battler, ability, ABILITY_QUICK_FEET)  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
      || HasTraitWithAbility(battler, ability, ABILITY_HEATPROOF)
      || HasTraitWithAbility(battler, ability, ABILITY_MAGIC_GUARD)
      || (HasTraitWithAbility(battler, ability, ABILITY_FLARE_BOOST) && HasMoveWithSplit(battler, SPLIT_SPECIAL))
      || (HasTraitWithAbility(battler, ability, ABILITY_GUTS) && HasMoveWithSplit(battler, SPLIT_PHYSICAL))
      || HasMoveEffect(battler, EFFECT_FACADE)
      || HasMoveEffect(battler, EFFECT_PSYCHO_SHIFT)))
        return TRUE;
    return FALSE;
}

bool32 AI_CanBurn(u32 battlerAtk, u32 battlerDef, u32 defAbility, u32 battlerAtkPartner, u32 move, u32 partnerMove)
{
    if (!AI_CanBeBurned(battlerDef, defAbility)
      || AI_GetMoveEffectiveness(move, battlerAtk, battlerDef) == AI_EFFECTIVENESS_x0
      || DoesSubstituteBlockMove(battlerAtk, battlerDef, move)
      || PartnerMoveEffectIsStatusSameTarget(battlerAtkPartner, battlerDef, partnerMove))
    {
        return FALSE;
    }
    return TRUE;
}

bool32 AI_CanGiveFrostbite(u32 battlerAtk, u32 battlerDef, u32 defAbility, u32 battlerAtkPartner, u32 move, u32 partnerMove)
{
    if (!AI_CanGetFrostbite(battlerDef, defAbility)
      || AI_GetMoveEffectiveness(move, battlerAtk, battlerDef) == AI_EFFECTIVENESS_x0
      || DoesSubstituteBlockMove(battlerAtk, battlerDef, move)
      || PartnerMoveEffectIsStatusSameTarget(battlerAtkPartner, battlerDef, partnerMove))
    {
        return FALSE;
    }
    return TRUE;
}

bool32 AI_CanBeInfatuated(u32 battlerAtk, u32 battlerDef, u32 defAbility)
{
    if ((gBattleMons[battlerDef].status2 & STATUS2_INFATUATION)
      || AI_GetMoveEffectiveness(AI_THINKING_STRUCT->moveConsidered, battlerAtk, battlerDef) == AI_EFFECTIVENESS_x0
      || HasTraitWithAbility(battlerDef, defAbility, ABILITY_OBLIVIOUS)  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
      || !AreBattlersOfOppositeGender(battlerAtk, battlerDef)
      || AI_IsAbilityOnSide(battlerDef, ABILITY_AROMA_VEIL))
        return FALSE;
    return TRUE;
}

u32 ShouldTryToFlinch(u32 battlerAtk, u32 battlerDef, u32 atkAbility, u32 defAbility, u32 move)
{
    if (((!HasTraitWithAbility(battlerAtk, AI_DATA->abilities[battlerAtk], ABILITY_MOLD_BREAKER) && (HasTraitWithAbility(battlerDef, defAbility, ABILITY_SHIELD_DUST) || HasTraitWithAbility(battlerDef, defAbility, ABILITY_INNER_FOCUS)))  /* AI_TRAIT_CHECKS TRAIT_SUPPRESSION DUAL_ABILITY_LOGIC */
      || AI_DATA->holdEffects[battlerDef] == HOLD_EFFECT_COVERT_CLOAK
      || DoesSubstituteBlockMove(battlerAtk, battlerDef, move)
      || AI_WhoStrikesFirst(battlerAtk, battlerDef, move) == AI_IS_SLOWER)) // Opponent goes first
    {
        return 0;
    }
    else if ((HasTraitWithAbility(battlerAtk, atkAbility, ABILITY_SERENE_GRACE)
      || gBattleMons[battlerDef].status1 & STATUS1_PARALYSIS
      || gBattleMons[battlerDef].status2 & STATUS2_INFATUATION
      || gBattleMons[battlerDef].status2 & STATUS2_CONFUSION)
      || ((AI_WhoStrikesFirst(battlerAtk, battlerDef, move) == AI_IS_FASTER) && CanTargetFaintAi(battlerDef, battlerAtk)))
    {
        return 2;   // good idea to flinch
    }

    return 0;   // don't try to flinch
}

bool32 ShouldTrap(u32 battlerAtk, u32 battlerDef, u32 move)
{
    if (BattlerWillFaintFromSecondaryDamage(battlerDef, AI_DATA->abilities[battlerDef]))
        return TRUE;    // battler is taking secondary damage with low HP

    if (AI_THINKING_STRUCT->aiFlags & AI_FLAG_STALL)
    {
        if (!CanTargetFaintAi(battlerDef, battlerAtk))
            return TRUE;    // attacker goes first and opponent can't kill us
    }

    return FALSE;
}

bool32 ShouldFakeOut(u32 battlerAtk, u32 battlerDef, u32 move)
{
    if (!gDisableStructs[battlerAtk].isFirstTurn
    || HasTraitWithAbility(battlerAtk, AI_DATA->abilities[battlerAtk], ABILITY_GORILLA_TACTICS)  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
    || AI_DATA->holdEffects[battlerAtk] == HOLD_EFFECT_CHOICE_BAND
    || AI_DATA->holdEffects[battlerDef] == HOLD_EFFECT_COVERT_CLOAK
    || DoesSubstituteBlockMove(battlerAtk, battlerDef, move)
    || (!HasTraitWithAbility(battlerAtk, AI_DATA->abilities[battlerAtk], ABILITY_MOLD_BREAKER)  /* AI_TRAIT_CHECKS TRAIT_SUPPRESSION DUAL_ABILITY_LOGIC */
    && (HasTraitWithAbility(battlerDef, AI_DATA->abilities[battlerDef], ABILITY_SHIELD_DUST) || HasTraitWithAbility(battlerDef, AI_DATA->abilities[battlerDef], ABILITY_INNER_FOCUS))))
        return FALSE;

    return TRUE;
}

static u32 FindMoveUsedXTurnsAgo(u32 battlerId, u32 x)
{
    s32 i, index = BATTLE_HISTORY->moveHistoryIndex[battlerId];
    for (i = 0; i < x; i++)
    {
        if (--index < 0)
            index = AI_MOVE_HISTORY_COUNT - 1;
    }
    return BATTLE_HISTORY->moveHistory[battlerId][index];
}

bool32 IsWakeupTurn(u32 battler)
{
    // Check if rest was used 2 turns ago
    if ((gBattleMons[battler].status1 & STATUS1_SLEEP) == 1 && FindMoveUsedXTurnsAgo(battler, 2) == MOVE_REST)
        return TRUE;
    else // no way to know
        return FALSE;
}

bool32 AnyPartyMemberStatused(u32 battlerId, bool32 checkSoundproof)
{
    struct Pokemon *party;
    u32 i;

    if (GetBattlerSide(battlerId) == B_SIDE_PLAYER)
        party = gPlayerParty;
    else
        party = gEnemyParty;

    for (i = 0; i < PARTY_SIZE; i++)
    {
        if (checkSoundproof && GetMonAbility(&party[i]) == ABILITY_SOUNDPROOF)
            continue;

        if (GetMonData(&party[i], MON_DATA_STATUS, NULL) != STATUS1_NONE)  /* AI_TRAIT_CHECKS MON_DATA_ACCESS */
            return TRUE;
    }

    return FALSE;
}

u32 GetBattlerSideSpeedAverage(u32 battler)
{
    u32 speed1 = 0;
    u32 speed2 = 0;
    u32 numBattlersAlive = 0;

    if (IsBattlerAlive(battler))
    {
        speed1 = AI_DATA->speedStats[battler];
        numBattlersAlive++;
    }

    if (IsDoubleBattle() && IsBattlerAlive(BATTLE_PARTNER(battler)))
    {
        speed2 = AI_DATA->speedStats[BATTLE_PARTNER(battler)];
        numBattlersAlive++;
    }

    return (speed1 + speed2) / numBattlersAlive;
}

bool32 ShouldUseRecoilMove(u32 battlerAtk, u32 battlerDef, u32 recoilDmg, u32 moveIndex)
{
    if (recoilDmg >= gBattleMons[battlerAtk].hp //Recoil kills attacker
      && AI_CountReserves(battlerDef) != 0) //Foe has more than 1 target left
    {
        if (recoilDmg >= gBattleMons[battlerDef].hp && !CanAIFaintTarget(battlerAtk, battlerDef, 0))
            return TRUE; //If it's the only KO move then just use it
        else
            return FALSE; //Not as good to use move if you'll faint and not win
    }

    return TRUE;
}

bool32 ShouldAbsorb(u32 battlerAtk, u32 battlerDef, u32 move, s32 damage)
{
    if (move == 0xFFFF || AI_WhoStrikesFirst(battlerAtk, battlerDef, move) == AI_IS_FASTER)
    {
        // using item or user goes first
        u32 healPercent = (gBattleMoves[move].argument == 0) ? 50 : gBattleMoves[move].argument;
        s32 healDmg = (healPercent * damage) / 100;

        if (gStatuses3[battlerAtk] & STATUS3_HEAL_BLOCK)
            healDmg = 0;

        if (CanTargetFaintAi(battlerDef, battlerAtk)
          && !CanTargetFaintAiWithMod(battlerDef, battlerAtk, healDmg, 0))
            return TRUE;    // target can faint attacker unless they heal
        else if (!CanTargetFaintAi(battlerDef, battlerAtk) && AI_DATA->hpPercents[battlerAtk] < 60 && (Random() % 3))
            return TRUE;    // target can't faint attacker at all, attacker health is about half, 2/3rds rate of encouraging healing
    }
    else
    {
        // opponent goes first
        if (!CanTargetFaintAi(battlerDef, battlerAtk))
            return TRUE;
    }

    return FALSE;
}

bool32 ShouldRecover(u32 battlerAtk, u32 battlerDef, u32 move, u32 healPercent)
{
    if (move == 0xFFFF || AI_WhoStrikesFirst(battlerAtk, battlerDef, move) == AI_IS_FASTER)
    {
        // using item or user going first
        s32 damage = AI_DATA->simulatedDmg[battlerAtk][battlerDef][AI_THINKING_STRUCT->movesetIndex];
        s32 healAmount = (healPercent * damage) / 100;
        if (gStatuses3[battlerAtk] & STATUS3_HEAL_BLOCK)
            healAmount = 0;

        if (CanTargetFaintAi(battlerDef, battlerAtk)
          && !CanTargetFaintAiWithMod(battlerDef, battlerAtk, healAmount, 0))
            return TRUE;    // target can faint attacker unless they heal
        else if (!CanTargetFaintAi(battlerDef, battlerAtk) && AI_DATA->hpPercents[battlerAtk] < 60 && (Random() % 3))
            return TRUE;    // target can't faint attacker at all, attacker health is about half, 2/3rds rate of encouraging healing
    }
    return FALSE;
}

bool32 ShouldSetScreen(u32 battlerAtk, u32 battlerDef, u32 moveEffect)
{
    u32 atkSide = GetBattlerSide(battlerAtk);
    switch (moveEffect)
    {
    case EFFECT_AURORA_VEIL:
        // Use only in Hail and only if AI doesn't already have Reflect, Light Screen or Aurora Veil itself active.
        if ((AI_GetWeather(AI_DATA) & (B_WEATHER_HAIL | B_WEATHER_SNOW))
            && !(gSideStatuses[atkSide] & (SIDE_STATUS_REFLECT | SIDE_STATUS_LIGHTSCREEN | SIDE_STATUS_AURORA_VEIL)))
            return TRUE;
        break;
    case EFFECT_REFLECT:
        // Use only if the player has a physical move and AI doesn't already have Reflect itself active.
        if (HasMoveWithSplit(battlerDef, SPLIT_PHYSICAL)
            && !(gSideStatuses[atkSide] & SIDE_STATUS_REFLECT))
            return TRUE;
        break;
    case EFFECT_LIGHT_SCREEN:
        // Use only if the player has a special move and AI doesn't already have Light Screen itself active.
        if (HasMoveWithSplit(battlerDef, SPLIT_SPECIAL)
            && !(gSideStatuses[atkSide] & SIDE_STATUS_LIGHTSCREEN))
            return TRUE;
        break;
    }

    return FALSE;
}

// Partner Logic
bool32 IsValidDoubleBattle(u32 battlerAtk)
{
    if (IsDoubleBattle()
      && ((IsBattlerAlive(BATTLE_OPPOSITE(battlerAtk)) && IsBattlerAlive(BATTLE_PARTNER(BATTLE_OPPOSITE(battlerAtk)))) || IsBattlerAlive(BATTLE_PARTNER(battlerAtk))))
        return TRUE;
    return FALSE;
}

u32 GetAllyChosenMove(u32 battlerId)
{
    u32 partnerBattler = BATTLE_PARTNER(battlerId);

    if (!IsBattlerAlive(partnerBattler) || !IsAiBattlerAware(partnerBattler))
        return MOVE_NONE;
    if (partnerBattler > battlerId) // No choice yet. Project the last known move.
        return AI_ResolveMaxGuard(partnerBattler, gLastMoves[partnerBattler]);

    // Kleen | The earlier Max user's slot decides whether it will guard
    // or attack. The controller hasn't written chosenMovePositions yet.
    // Keep ordinary doubles predictions unchanged outside Max turns.
    if (BattlerHasAi(partnerBattler)
        && (AI_DATA->shouldDynamax[partnerBattler] || ShouldUseMaxMove(partnerBattler, MOVE_NONE)))
        return GetAIChosenMove(partnerBattler);

    u32 slot = gBattleStruct->chosenMovePositions[partnerBattler];
    if (slot >= MAX_MON_MOVES)
        return MOVE_NONE;
    return AI_ResolveMaxGuard(partnerBattler, gBattleMons[partnerBattler].moves[slot]);
}

//PARTNER_MOVE_EFFECT_IS_SAME
bool32 DoesPartnerHaveSameMoveEffect(u32 battlerAtkPartner, u32 battlerDef, u32 move, u32 partnerMove)
{
    if (!IsDoubleBattle())
        return FALSE;

    if (gBattleMoves[move].effect == gBattleMoves[partnerMove].effect
      && partnerMove != MOVE_NONE
      && gBattleStruct->moveTarget[battlerAtkPartner] == battlerDef)
    {
        return TRUE;
    }
    return FALSE;
}

//PARTNER_MOVE_EFFECT_IS_SAME_NO_TARGET
bool32 PartnerHasSameMoveEffectWithoutTarget(u32 battlerAtkPartner, u32 move, u32 partnerMove)
{
    if (!IsDoubleBattle())
        return FALSE;

    if (gBattleMoves[move].effect == gBattleMoves[partnerMove].effect
      && partnerMove != MOVE_NONE)
        return TRUE;
    return FALSE;
}

//PARTNER_MOVE_EFFECT_IS_STATUS_SAME_TARGET
bool32 PartnerMoveEffectIsStatusSameTarget(u32 battlerAtkPartner, u32 battlerDef, u32 partnerMove)
{
    if (!IsDoubleBattle())
        return FALSE;

    if (partnerMove != MOVE_NONE
     && gBattleStruct->moveTarget[battlerAtkPartner] == battlerDef
     && (gBattleMoves[partnerMove].effect == EFFECT_SLEEP
       || gBattleMoves[partnerMove].effect == EFFECT_POISON
       || gBattleMoves[partnerMove].effect == EFFECT_TOXIC
       || gBattleMoves[partnerMove].effect == EFFECT_PARALYZE
       || gBattleMoves[partnerMove].effect == EFFECT_WILL_O_WISP
       || gBattleMoves[partnerMove].effect == EFFECT_YAWN))
        return TRUE;
    return FALSE;
}

bool32 IsMoveEffectWeather(u32 move)
{
    if (move != MOVE_NONE
     && (gBattleMoves[move].effect == EFFECT_SUNNY_DAY
      || gBattleMoves[move].effect == EFFECT_RAIN_DANCE
      || gBattleMoves[move].effect == EFFECT_SANDSTORM
      || gBattleMoves[move].effect == EFFECT_HAIL
      || gBattleMoves[move].effect == EFFECT_SNOWSCAPE))
        return TRUE;
    return FALSE;
}

//PARTNER_MOVE_EFFECT_IS_TERRAIN
bool32 PartnerMoveEffectIsTerrain(u32 battlerAtkPartner, u32 partnerMove)
{
    if (!IsDoubleBattle())
        return FALSE;

    if (partnerMove != MOVE_NONE
     && (gBattleMoves[partnerMove].effect == EFFECT_GRASSY_TERRAIN
      || gBattleMoves[partnerMove].effect == EFFECT_MISTY_TERRAIN
      || gBattleMoves[partnerMove].effect == EFFECT_ELECTRIC_TERRAIN
      || gBattleMoves[partnerMove].effect == EFFECT_PSYCHIC_TERRAIN))
        return TRUE;

    return FALSE;
}

//PARTNER_MOVE_IS_TAILWIND_TRICKROOM
bool32 PartnerMoveIs(u32 battlerAtkPartner, u32 partnerMove, u32 moveCheck)
{
    if (!IsDoubleBattle())
        return FALSE;

    if (partnerMove != MOVE_NONE && partnerMove == moveCheck)
        return TRUE;
    return FALSE;
}

//PARTNER_MOVE_IS_SAME
bool32 PartnerMoveIsSameAsAttacker(u32 battlerAtkPartner, u32 battlerDef, u32 move, u32 partnerMove)
{
    if (!IsDoubleBattle())
        return FALSE;

    if (partnerMove != MOVE_NONE && move == partnerMove && gBattleStruct->moveTarget[battlerAtkPartner] == battlerDef)
        return TRUE;
    return FALSE;
}

//PARTNER_MOVE_IS_SAME_NO_TARGET
bool32 PartnerMoveIsSameNoTarget(u32 battlerAtkPartner, u32 move, u32 partnerMove)
{
    if (!IsDoubleBattle())
        return FALSE;
    if (partnerMove != MOVE_NONE && move == partnerMove)
        return TRUE;
    return FALSE;
}

bool32 ShouldUseWishAromatherapy(u32 battlerAtk, u32 battlerDef, u32 move)
{
    u32 i;
    s32 firstId, lastId;
    struct Pokemon* party;
    bool32 hasStatus = FALSE;
    bool32 needHealing = FALSE;

    GetAIPartyIndexes(battlerAtk, &firstId, &lastId);

    if (GetBattlerSide(battlerAtk) == B_SIDE_PLAYER)
        party = gPlayerParty;
    else
        party = gEnemyParty;

    if (CountUsablePartyMons(battlerAtk) == 0
      && (CanTargetFaintAi(battlerDef, battlerAtk) || BattlerWillFaintFromSecondaryDamage(battlerAtk, AI_DATA->abilities[battlerAtk])))
        return FALSE; // Don't heal if last mon and will faint

    for (i = 0; i < PARTY_SIZE; i++)
    {
        u32 currHp = GetMonData(&party[i], MON_DATA_HP, NULL);  /* AI_TRAIT_CHECKS MON_DATA_ACCESS */
        u32 maxHp = GetMonData(&party[i], MON_DATA_MAX_HP, NULL);

        if (!GetMonData(&party[i], MON_DATA_IS_EGG, NULL) && currHp > 0)
        {
            if ((currHp * 100) / maxHp < 65 // Less than 65% health remaining
              && i >= firstId && i < lastId) // Can only switch to mon on your team
            {
                needHealing = TRUE;
            }

            if (GetMonData(&party[i], MON_DATA_STATUS, NULL) != STATUS1_NONE)
            {
                if (move != MOVE_HEAL_BELL || GetMonAbility(&party[i]) != ABILITY_SOUNDPROOF)
                    hasStatus = TRUE;
            }
        }
    }

    if (!IsDoubleBattle())
    {
        switch (gBattleMoves[move].effect)
        {
        case EFFECT_WISH:
            if (needHealing)
                return TRUE;
            break;
        case EFFECT_HEAL_BELL:
            if (hasStatus)
                return TRUE;
        }
    }
    else
    {
        switch (gBattleMoves[move].effect)
        {
        case EFFECT_WISH:
            return ShouldRecover(battlerAtk, battlerDef, move, 50); // Switch recovery isn't good idea in doubles
        case EFFECT_HEAL_BELL:
            if (hasStatus)
                return TRUE;
        }
    }

    return FALSE;
}

// party logic
s32 AI_CalcPartyMonDamage(u32 move, u32 battlerAtk, u32 battlerDef, u32 partyIndex, bool8 isPartyMonAttacker)
{
    s32 dmg;
    u8 effectiveness;
    u32 slot = isPartyMonAttacker ? battlerAtk : battlerDef;  /* AI_TRAIT_CHECKS */
    // Kleen | Only this slot is replaced. AI_CalcDamage restores its
    // temporary types and traits. Avoid allocating and copying four entire
    // battlers once per move per reserve, particularly costly in doubles.
    struct BattlePokemon original = gBattleMons[slot];
    u32 ability = AI_DATA->abilities[slot], effect = AI_DATA->holdEffects[slot];
    u32 param = AI_DATA->holdEffectParams[slot];
    bool32 dynamax = AI_DATA->shouldDynamax[slot], tera = AI_DATA->shouldTerastal[slot];

    // Damage reads both gBattleMons and cached AI data. Replace and restore
    // both so one candidate cannot change the next candidate's score.
    // Kleen | Tera belongs to a party member, Dynamax to a live turn.
    // A replacement may bring its own Tera but cannot inherit either
    // transformation from the outgoing battler.
    u32 oldIndex = gBattlerPartyIndexes[slot];
    bool32 wasDynamaxed = IsDynamaxed(slot);
    u8 queued = gBattleStruct->dynamax.toDynamax;
    gBattlerPartyIndexes[slot] = partyIndex;
    gBattleStruct->dynamax.dynamaxed[slot] = FALSE;
    gBattleStruct->dynamax.toDynamax &= ~gBitTable[slot];
    gBattleMons[slot] = AI_DATA->switchinCandidate.battleMon;
    AI_DATA->abilities[slot] = gBattleMons[slot].ability;
    AI_DATA->holdEffects[slot] = GetBattlerHoldEffect(slot, TRUE);
    AI_DATA->holdEffectParams[slot] = GetBattlerHoldEffectParam(slot);
    AI_DATA->shouldDynamax[slot] = FALSE;
    AI_DATA->shouldTerastal[slot] = FALSE;
    SaveBattlerData(battlerAtk);
    SaveBattlerData(battlerDef);
    dmg = AI_CalcDamage(move, battlerAtk, battlerDef, &effectiveness, FALSE, AI_GetWeather(AI_DATA));
    AI_DATA->abilities[slot] = ability;
    AI_DATA->holdEffects[slot] = effect;
    AI_DATA->holdEffectParams[slot] = param;
    AI_DATA->shouldDynamax[slot] = dynamax;
    AI_DATA->shouldTerastal[slot] = tera;
    gBattlerPartyIndexes[slot] = oldIndex;
    gBattleStruct->dynamax.dynamaxed[slot] = wasDynamaxed;
    gBattleStruct->dynamax.toDynamax = queued;
    gBattleMons[slot] = original;
    return dmg;
}

// Kleen | CountUsablePartyMons is also used to execute real switches.
// Keep that exact. For predictions, assume a possible reserve until the
// player has shown every slot. Only seen, living reserves count after that.
s32 AI_CountReserves(u32 battler)
{
    u32 i, count = 0;
    bool32 unseen = FALSE;
    if (IsAiBattlerAware(battler))
        return CountUsablePartyMons(battler);
    for (i = 0; i < PARTY_SIZE; ++i)
    {
        const struct AiPartyMon *known = &AI_PARTY->mons[GetBattlerSide(battler)][i];
        if (!known->wasSentInBattle)
            unseen = TRUE;
        else if (!known->isFainted && i != gBattlerPartyIndexes[battler]
            && (!IsDoubleBattle() || i != gBattlerPartyIndexes[BATTLE_PARTNER(battler)]))
            ++count;
    }
    return count ? count : unseen;
}

s32 CountUsablePartyMons(u32 battlerId)
{
    s32 battlerOnField1, battlerOnField2, i, ret;
    struct Pokemon *party;

    if (GetBattlerSide(battlerId) == B_SIDE_PLAYER)
        party = gPlayerParty;
    else
        party = gEnemyParty;

    if (gBattleTypeFlags & BATTLE_TYPE_DOUBLE)
    {
        battlerOnField1 = gBattlerPartyIndexes[battlerId];
        battlerOnField2 = gBattlerPartyIndexes[GetBattlerAtPosition(BATTLE_PARTNER(GetBattlerPosition(battlerId)))];
    }
    else // In singles there's only one battlerId by side.
    {
        battlerOnField1 = gBattlerPartyIndexes[battlerId];
        battlerOnField2 = gBattlerPartyIndexes[battlerId];
    }

    ret = 0;
    for (i = 0; i < PARTY_SIZE; i++)
    {
        if (i != battlerOnField1 && i != battlerOnField2
         && GetMonData(&party[i], MON_DATA_HP, NULL) != 0  /* AI_TRAIT_CHECKS MON_DATA_ACCESS */
         && GetMonData(&party[i], MON_DATA_SPECIES_OR_EGG, NULL) != SPECIES_NONE
         && GetMonData(&party[i], MON_DATA_SPECIES_OR_EGG, NULL) != SPECIES_EGG)
        {
            ret++;
        }
    }

    return ret;
}

bool32 IsPartyFullyHealedExceptBattler(u32 battlerId)
{
    struct Pokemon *party;
    u32 i;

    if (GetBattlerSide(battlerId) == B_SIDE_PLAYER)
        party = gPlayerParty;
    else
        party = gEnemyParty;

    for (i = 0; i < PARTY_SIZE; i++)
    {
        if (i != gBattlerPartyIndexes[battlerId]
         && GetMonData(&party[i], MON_DATA_HP, NULL) != 0  /* AI_TRAIT_CHECKS MON_DATA_ACCESS */
         && GetMonData(&party[i], MON_DATA_SPECIES_OR_EGG, NULL) != SPECIES_NONE
         && GetMonData(&party[i], MON_DATA_SPECIES_OR_EGG, NULL) != SPECIES_EGG
         && GetMonData(&party[i], MON_DATA_HP, NULL) < GetMonData(&party[i], MON_DATA_MAX_HP, NULL))
            return FALSE;
    }
    return TRUE;
}

bool32 PartyHasMoveSplit(u32 battlerId, u32 split)
{
    struct Pokemon *party = GetBattlerParty(battlerId);
    u32 i, j;

    for (i = 0; i < PARTY_SIZE; i++)
    {
        if (GetMonData(&party[i], MON_DATA_HP, NULL) == 0)
            continue;

        for (j = 0; j < MAX_MON_MOVES; j++)
        {
            u32 move = GetMonData(&party[i], MON_DATA_MOVE1 + j, NULL);
            u32 pp = GetMonData(&party[i], MON_DATA_PP1 + j, NULL);

            if (pp > 0 && move != MOVE_NONE)
            {
                //TODO - handle photon geyser, light that burns the sky
                if (gBattleMoves[move].split == split)
                    return TRUE;
            }
        }
    }

    return FALSE;
}

bool32 SideHasMoveSplit(u32 battlerId, u32 split)
{
    if (IsDoubleBattle())
    {
        if (HasMoveWithSplit(battlerId, split) || HasMoveWithSplit(BATTLE_PARTNER(battlerId), split))
            return TRUE;
    }
    else
    {
        if (HasMoveWithSplit(battlerId, split))
            return TRUE;
    }
    return FALSE;
}

bool32 IsAbilityOfRating(u32 ability, s8 rating)
{
    if (sAiAbilityRatings[ability] >= rating)
        return TRUE;
    return FALSE;
}

s8 GetAbilityRating(u32 ability)
{
    return sAiAbilityRatings[ability];
}

static const u16 sRecycleEncouragedItems[] =
{
    ITEM_CHESTO_BERRY,
    ITEM_LUM_BERRY,
    ITEM_STARF_BERRY,
    ITEM_SITRUS_BERRY,
    ITEM_MICLE_BERRY,
    ITEM_CUSTAP_BERRY,
    ITEM_MENTAL_HERB,
    ITEM_FOCUS_SASH,
    // TODO expand this
};

// Its assumed that the berry is strategically given, so no need to check benefits of the berry
bool32 IsStatBoostingBerry(u32 item)
{
    switch (item)
    {
    case ITEM_LIECHI_BERRY:
    case ITEM_GANLON_BERRY:
    case ITEM_SALAC_BERRY:
    case ITEM_PETAYA_BERRY:
    case ITEM_APICOT_BERRY:
    //case ITEM_LANSAT_BERRY:
    case ITEM_STARF_BERRY:
    case ITEM_MICLE_BERRY:
        return TRUE;
    default:
        return FALSE;
    }
}

bool32 ShouldRestoreHpBerry(u32 battlerAtk, u32 item)
{
    switch (item)
    {
    case ITEM_ORAN_BERRY:
        if (gBattleMons[battlerAtk].maxHP <= 50)
            return TRUE;    // Only worth it in the early game
        return FALSE;
    case ITEM_SITRUS_BERRY:
    case ITEM_FIGY_BERRY:
    case ITEM_WIKI_BERRY:
    case ITEM_MAGO_BERRY:
    case ITEM_AGUAV_BERRY:
    case ITEM_IAPAPA_BERRY:
        return TRUE;
    default:
        return FALSE;
    }
}

bool32 IsRecycleEncouragedItem(u32 item)
{
    u32 i;
    for (i = 0; i < ARRAY_COUNT(sRecycleEncouragedItems); i++)
    {
        if (item == sRecycleEncouragedItems[i])
            return TRUE;
    }
    return FALSE;
}

// score increases
#define STAT_UP_2_STAGE     8
#define STAT_UP_STAGE       10
void IncreaseStatUpScore(u32 battlerAtk, u32 battlerDef, u32 statId, s32 *score)
{
    if (HasTraitWithAbility(battlerAtk, AI_DATA->abilities[battlerAtk], ABILITY_CONTRARY))  /* AI_TRAIT_CHECKS STAT_STAGE_RULES DUAL_ABILITY_LOGIC */
        return;

    if (AI_DATA->hpPercents[battlerAtk] < 80 && AI_RandLessThan(128))
        return;

    if ((AI_THINKING_STRUCT->aiFlags & AI_FLAG_TRY_TO_FAINT) && CanAIFaintTarget(battlerAtk, battlerDef, 0))
        return; // Damaging moves would get a score boost from AI_TryToFaint or PreferStrongestMove so we don't consider them here

    switch (statId)
    {
    case STAT_ATK:
        if (HasMoveWithSplit(battlerAtk, SPLIT_PHYSICAL) && AI_DATA->hpPercents[battlerAtk] > 40)
        {
            if (gBattleMons[battlerAtk].statStages[STAT_ATK] < STAT_UP_2_STAGE)
                ADJUST_SCORE_PTR(2);
            else if (gBattleMons[battlerAtk].statStages[STAT_ATK] < STAT_UP_STAGE)
                ADJUST_SCORE_PTR(1);
        }
        if (HasMoveEffect(battlerAtk, EFFECT_FOUL_PLAY))
            ADJUST_SCORE_PTR(1);
        break;
    case STAT_DEF:
        if ((HasMoveWithSplit(battlerDef, SPLIT_PHYSICAL)|| IS_MOVE_PHYSICAL(gLastMoves[battlerDef]))
          && AI_DATA->hpPercents[battlerAtk] > 70)
        {
            if (gBattleMons[battlerAtk].statStages[STAT_DEF] < STAT_UP_2_STAGE)
                ADJUST_SCORE_PTR(2); // seems better to raise def at higher HP
            else if (gBattleMons[battlerAtk].statStages[STAT_DEF] < STAT_UP_STAGE)
                ADJUST_SCORE_PTR(1);
        }
        break;
    case STAT_SPEED:
        if (!AI_STRIKES_FIRST(battlerAtk, battlerDef, AI_THINKING_STRUCT->moveConsidered))
        {
            if (gBattleMons[battlerAtk].statStages[STAT_SPEED] < STAT_UP_2_STAGE)
                ADJUST_SCORE_PTR(2);
            else if (gBattleMons[battlerAtk].statStages[STAT_SPEED] < STAT_UP_STAGE)
                ADJUST_SCORE_PTR(1);
        }
        break;
    case STAT_SPATK:
        if (HasMoveWithSplit(battlerAtk, SPLIT_SPECIAL) && AI_DATA->hpPercents[battlerAtk] > 40)
        {
            if (gBattleMons[battlerAtk].statStages[STAT_SPATK] < STAT_UP_2_STAGE)
                ADJUST_SCORE_PTR(2);
            else if (gBattleMons[battlerAtk].statStages[STAT_SPATK] < STAT_UP_STAGE)
                ADJUST_SCORE_PTR(1);
        }
        break;
    case STAT_SPDEF:
        if ((HasMoveWithSplit(battlerDef, SPLIT_SPECIAL) || IS_MOVE_SPECIAL(gLastMoves[battlerDef]))
          && AI_DATA->hpPercents[battlerAtk] > 70)
        {
            if (gBattleMons[battlerAtk].statStages[STAT_SPDEF] < STAT_UP_2_STAGE)
                ADJUST_SCORE_PTR(2); // seems better to raise spdef at higher HP
            else if (gBattleMons[battlerAtk].statStages[STAT_SPDEF] < STAT_UP_STAGE)
                ADJUST_SCORE_PTR(1);
        }
        break;
    case STAT_ACC:
        if (HasMoveWithLowAccuracy(battlerAtk, battlerDef, 80, TRUE, AI_DATA->abilities[battlerAtk], AI_DATA->abilities[battlerDef], AI_DATA->holdEffects[battlerAtk], AI_DATA->holdEffects[battlerDef]))
            ADJUST_SCORE_PTR(2); // has moves with less than 80% accuracy
        else if (HasMoveWithLowAccuracy(battlerAtk, battlerDef, 90, TRUE, AI_DATA->abilities[battlerAtk], AI_DATA->abilities[battlerDef], AI_DATA->holdEffects[battlerAtk], AI_DATA->holdEffects[battlerDef]))
            ADJUST_SCORE_PTR(1);
        break;
    case STAT_EVASION:
        if (!BattlerWillFaintFromWeather(battlerAtk, AI_DATA->abilities[battlerAtk]))
        {
            if (!GetBattlerSecondaryDamage(battlerAtk) && !(gStatuses3[battlerAtk] & STATUS3_ROOTED))
                ADJUST_SCORE_PTR(2);
            else
                ADJUST_SCORE_PTR(1);
        }
        break;
    }
}

void IncreasePoisonScore(u32 battlerAtk, u32 battlerDef, u32 move, s32 *score)
{
    if (((AI_THINKING_STRUCT->aiFlags & AI_FLAG_TRY_TO_FAINT) && CanAIFaintTarget(battlerAtk, battlerDef, 0))
    || AI_DATA->holdEffects[battlerDef] == HOLD_EFFECT_CURE_PSN || AI_DATA->holdEffects[battlerDef] == HOLD_EFFECT_CURE_STATUS)
        return;

    if (AI_CanPoison(battlerAtk, battlerDef, AI_DATA->abilities[battlerDef], move, AI_DATA->partnerMove) && AI_DATA->hpPercents[battlerDef] > 20)
    {
        if (!HasDamagingMove(battlerDef))
            ADJUST_SCORE_PTR(2);

        if (AI_THINKING_STRUCT->aiFlags & AI_FLAG_STALL && HasMoveEffect(battlerAtk, EFFECT_PROTECT))
            ADJUST_SCORE_PTR(1);    // stall tactic

        if (HasMoveEffect(battlerAtk, EFFECT_VENOSHOCK)
          || HasMoveEffect(battlerAtk, EFFECT_HEX)
          || HasMoveEffect(battlerAtk, EFFECT_VENOM_DRENCH)
          || HasTraitWithAbility(battlerAtk, AI_DATA->abilities[battlerAtk], ABILITY_MERCILESS))  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
            ADJUST_SCORE_PTR(2);
        else
            ADJUST_SCORE_PTR(1);
    }
}

void IncreaseBurnScore(u32 battlerAtk, u32 battlerDef, u32 move, s32 *score)
{
    if (((AI_THINKING_STRUCT->aiFlags & AI_FLAG_TRY_TO_FAINT) && CanAIFaintTarget(battlerAtk, battlerDef, 0))
    || AI_DATA->holdEffects[battlerDef] == HOLD_EFFECT_CURE_BRN || AI_DATA->holdEffects[battlerDef] == HOLD_EFFECT_CURE_STATUS)
        return;

    if (AI_CanBurn(battlerAtk, battlerDef, AI_DATA->abilities[battlerDef], BATTLE_PARTNER(battlerAtk), move, AI_DATA->partnerMove))
    {
        ADJUST_SCORE_PTR(1); // burning is good
        if (HasMoveWithSplit(battlerDef, SPLIT_PHYSICAL))
        {
            if (CanTargetFaintAi(battlerDef, battlerAtk))
                ADJUST_SCORE_PTR(2); // burning the target to stay alive is cool
        }

        if (HasMoveEffect(battlerAtk, EFFECT_HEX) || HasMoveEffect(BATTLE_PARTNER(battlerAtk), EFFECT_HEX))
            ADJUST_SCORE_PTR(1);
    }
}

void IncreaseParalyzeScore(u32 battlerAtk, u32 battlerDef, u32 move, s32 *score)
{
    if (((AI_THINKING_STRUCT->aiFlags & AI_FLAG_TRY_TO_FAINT) && CanAIFaintTarget(battlerAtk, battlerDef, 0))
    || AI_DATA->holdEffects[battlerDef] == HOLD_EFFECT_CURE_PAR || AI_DATA->holdEffects[battlerDef] == HOLD_EFFECT_CURE_STATUS)
        return;

    if (AI_CanParalyze(battlerAtk, battlerDef, AI_DATA->abilities[battlerDef], move, AI_DATA->partnerMove))
    {
        u32 atkSpeed = AI_DATA->speedStats[battlerAtk];
        u32 defSpeed = AI_DATA->speedStats[battlerDef];

        if ((defSpeed >= atkSpeed && defSpeed / 2 < atkSpeed) // You'll go first after paralyzing foe
          || HasMoveEffect(battlerAtk, EFFECT_HEX)
          || HasMoveEffect(battlerAtk, EFFECT_FLINCH_HIT)
          || gBattleMons[battlerDef].status2 & STATUS2_INFATUATION
          || gBattleMons[battlerDef].status2 & STATUS2_CONFUSION)
            ADJUST_SCORE_PTR(4);
        else
            ADJUST_SCORE_PTR(2);
    }
}

void IncreaseSleepScore(u32 battlerAtk, u32 battlerDef, u32 move, s32 *score)
{
    if (((AI_THINKING_STRUCT->aiFlags & AI_FLAG_TRY_TO_FAINT) && CanAIFaintTarget(battlerAtk, battlerDef, 0))
    || AI_DATA->holdEffects[battlerDef] == HOLD_EFFECT_CURE_SLP || AI_DATA->holdEffects[battlerDef] == HOLD_EFFECT_CURE_STATUS)
        return;

    if (AI_CanPutToSleep(battlerAtk, battlerDef, AI_DATA->abilities[battlerDef], move, AI_DATA->partnerMove))
        ADJUST_SCORE_PTR(2);
    else
        return;

    if ((HasMoveEffect(battlerAtk, EFFECT_DREAM_EATER) || HasMoveEffect(battlerAtk, EFFECT_NIGHTMARE))
      && !(HasMoveEffect(battlerDef, EFFECT_SNORE) || HasMoveEffect(battlerDef, EFFECT_SLEEP_TALK)))
        ADJUST_SCORE_PTR(1);

    if (HasMoveEffect(battlerAtk, EFFECT_HEX) || HasMoveEffect(BATTLE_PARTNER(battlerAtk), EFFECT_HEX))
        ADJUST_SCORE_PTR(1);
}

void IncreaseConfusionScore(u32 battlerAtk, u32 battlerDef, u32 move, s32 *score)
{
    if (((AI_THINKING_STRUCT->aiFlags & AI_FLAG_TRY_TO_FAINT) && CanAIFaintTarget(battlerAtk, battlerDef, 0))
    || AI_DATA->holdEffects[battlerDef] == HOLD_EFFECT_CURE_CONFUSION || AI_DATA->holdEffects[battlerDef] == HOLD_EFFECT_CURE_STATUS)
        return;

    if (AI_CanConfuse(battlerAtk, battlerDef, AI_DATA->abilities[battlerDef], BATTLE_PARTNER(battlerAtk), move, AI_DATA->partnerMove)
      && AI_DATA->holdEffects[battlerDef] != HOLD_EFFECT_CURE_CONFUSION
      && AI_DATA->holdEffects[battlerDef] != HOLD_EFFECT_CURE_STATUS)
    {
        if (gBattleMons[battlerDef].status1 & STATUS1_PARALYSIS
          || gBattleMons[battlerDef].status2 & STATUS2_INFATUATION
          || (HasTraitWithAbility(battlerAtk, AI_DATA->abilities[battlerAtk], ABILITY_SERENE_GRACE) && HasMoveEffect(battlerAtk, EFFECT_FLINCH_HIT)))  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
            ADJUST_SCORE_PTR(3);
        else
            ADJUST_SCORE_PTR(2);
    }
}

void IncreaseFrostbiteScore(u32 battlerAtk, u32 battlerDef, u32 move, s32 *score)
{
    if ((AI_THINKING_STRUCT->aiFlags & AI_FLAG_TRY_TO_FAINT) && CanAIFaintTarget(battlerAtk, battlerDef, 0))
        return;

    if (AI_CanGiveFrostbite(battlerAtk, battlerDef, AI_DATA->abilities[battlerDef], BATTLE_PARTNER(battlerAtk), move, AI_DATA->partnerMove))
    {
        ADJUST_SCORE_PTR(1); // frostbite is good
        if (HasMoveWithSplit(battlerDef, SPLIT_SPECIAL))
        {
            if (CanTargetFaintAi(battlerDef, battlerAtk))
                ADJUST_SCORE_PTR(2); // frostbiting the target to stay alive is cool
        }

        if (HasMoveEffect(battlerAtk, EFFECT_HEX) || HasMoveEffect(BATTLE_PARTNER(battlerAtk), EFFECT_HEX))
            ADJUST_SCORE_PTR(1);
    }
}

bool32 AI_MoveMakesContact(u32 ability, u32 holdEffect, u32 move)
{
    if (gBattleMoves[move].makesContact
      && ability != ABILITY_LONG_REACH
      && holdEffect != HOLD_EFFECT_PROTECTIVE_PADS)
        return TRUE;
    return FALSE;
}

//TODO - this could use some more sophisticated logic
// Kleen | A status move stores the generic attack ID for its crystal.
// That ID says nothing about the bonus. Avoid spending Z-Power on a
// capped stat, a redundant heal or a reset with nothing to restore.
static bool32 HasUsefulZBonus(u32 battler, u32 move)
{
    u32 effect = gBattleMoves[move].zMoveEffect;
    if (effect == Z_EFFECT_CURSE)
        effect = IS_BATTLER_OF_TYPE(battler, TYPE_GHOST) ? Z_EFFECT_RECOVER_HP : Z_EFFECT_ATK_UP_1;

    switch (effect)
    {
    case Z_EFFECT_NONE:
        return move == MOVE_NATURE_POWER || move == MOVE_ASSIST || move == MOVE_METRONOME;
    case Z_EFFECT_RESET_STATS:
        return CountNegativeStatStages(battler) != 0;
    case Z_EFFECT_ALL_STATS_UP_1:
        for (u32 stat = STAT_ATK; stat <= STAT_SPDEF; stat++)
            if (gBattleMons[battler].statStages[stat] < MAX_STAT_STAGE)
                return TRUE;
        return FALSE;
    case Z_EFFECT_BOOST_CRITS:
        return !(gBattleMons[battler].status2 & STATUS2_FOCUS_ENERGY);
    case Z_EFFECT_RECOVER_HP:
        return gBattleMons[battler].hp < gBattleMons[battler].maxHP;
    case Z_EFFECT_ATK_UP_1 ... Z_EFFECT_EVSN_UP_3:
        return gBattleMons[battler].statStages[STAT_ATK + (effect - Z_EFFECT_ATK_UP_1) % (STAT_EVASION - STAT_ATK + 1)] < MAX_STAT_STAGE;
    default:
        return TRUE;
    }
}

// The final Z decision happens in the controller, after move scoring.
// Keep it under the same visibility rules as the earlier calculations.
static bool32 ShouldUseKnownZMove(u32 battlerAtk, u32 battlerDef, u32 chosenMove);

bool32 ShouldUseZMove(u32 battlerAtk, u32 battlerDef, u32 chosenMove)
{
    struct AiTurnView view;
    bool32 result;
    // The targeting helper also services player-side multi battles.
    // The user always knows its own crystal and the move it selected.
    if (!BattlerHasAi(battlerAtk))
        return ShouldUseKnownZMove(battlerAtk, battlerDef, chosenMove);
    AI_BeginTurnView(&view);
    result = ShouldUseKnownZMove(battlerAtk, battlerDef, chosenMove);
    AI_EndTurnView(&view);
    return result;
}

static bool32 ShouldUseKnownZMove(u32 battlerAtk, u32 battlerDef, u32 chosenMove)
{
    // simple logic. just upgrades chosen move to z move if possible, unless regular move would kill opponent
    if ((gBattleTypeFlags & BATTLE_TYPE_DOUBLE) && battlerDef == BATTLE_PARTNER(battlerAtk))
        return FALSE; //don't use z move on partner
    if (gBattleStruct->zmove.used[battlerAtk])
        return FALSE;   //cant use z move twice

    u16 zMove = ResolveZMove(battlerAtk, chosenMove);
    if (zMove != MOVE_NONE)
    {
        u8 effectiveness;
        if (IS_MOVE_STATUS(chosenMove))
            return HasUsefulZBonus(battlerAtk, chosenMove);
        // Kleen | Eevee uses the status move instead of attacking.
        if (zMove == MOVE_EXTREME_EVOBOOST)
            return TRUE;

        if (gBattleMons[battlerDef].ability == ABILITY_DISGUISE && gBattleMons[battlerDef].species == SPECIES_MIMIKYU_DISGUISED)
            return FALSE; // Don't waste a Z-Move busting disguise
        if (gBattleMons[battlerDef].ability == ABILITY_ICE_FACE && gBattleMons[battlerDef].species == SPECIES_EISCUE_ICE_FACE && IS_MOVE_PHYSICAL(chosenMove))
            return FALSE; // Don't waste a Z-Move busting Ice Face

        if (AI_CalcDamageSaveBattlers(chosenMove, battlerAtk, battlerDef, &effectiveness, FALSE) >= gBattleMons[battlerDef].hp)
            return FALSE;   // don't waste damaging z move if can otherwise faint target

        return TRUE;
    }

    return FALSE;
}

bool32 AI_IsBattlerAsleepOrComatose(u32 battlerId)
{
    return (gBattleMons[battlerId].status1 & STATUS1_SLEEP) || HasTraitWithAbility(battlerId, AI_DATA->abilities[battlerId], ABILITY_COMATOSE);  /* AI_TRAIT_CHECKS DUAL_ABILITY_LOGIC */
}

u32 AI_CalcSecondaryEffectChance(u32 battler, u32 secondaryEffectChance)
{
    if (HasTraitWithAbility(battler, AI_DATA->abilities[battler], ABILITY_SERENE_GRACE))
        secondaryEffectChance *= 2;

    return secondaryEffectChance;
}

void IncreaseTidyUpScore(u32 battlerAtk, u32 battlerDef, u32 move, s32 *score)
{
    if (gSideStatuses[GetBattlerSide(battlerAtk)] & SIDE_STATUS_HAZARDS_ANY && CountUsablePartyMons(battlerAtk) != 0)
        ADJUST_SCORE_PTR(4);
    if (gSideStatuses[GetBattlerSide(battlerDef)] & SIDE_STATUS_HAZARDS_ANY && AI_CountReserves(battlerDef) != 0)
        ADJUST_SCORE_PTR(-2);

    if (gBattleMons[battlerAtk].status2 & STATUS2_SUBSTITUTE && AI_STRIKES_FIRST(battlerAtk, battlerDef, move))
        ADJUST_SCORE_PTR(-10);
    if (gBattleMons[battlerDef].status2 & STATUS2_SUBSTITUTE)
        ADJUST_SCORE_PTR(4);

    if (gStatuses3[battlerAtk] & STATUS3_LEECHSEED)
        ADJUST_SCORE_PTR(2);
    if (gStatuses3[battlerDef] & STATUS3_LEECHSEED)
        ADJUST_SCORE_PTR(-2);
}
