#include "global.h"
#include "kleen_spread_stats.h"
#include "battle.h"
#include "battle_main.h"
#include "mon_idle.h"
#include "pokemon_animation.h"
#include "trig.h"
#include "battle_controllers.h"
#include "battle_ai_main.h"
#include "battle_anim.h"
#include "constants/battle_anim.h"
#include "battle_interface.h"
#include "main.h"
#include "dma3.h"
#include "malloc.h"
#include "graphics.h"
#include "random.h"
#include "util.h"
#include "pokemon.h"
#include "constants/moves.h"
#include "task.h"
#include "sprite.h"
#include "sound.h"
#include "party_menu.h"
#include "m4a.h"
#include "decompress.h"
#include "data.h"
#include "palette.h"
#include "contest.h"
#include "constants/songs.h"
#include "constants/rgb.h"
#include "constants/battle_palace.h"

#include "rogue_controller.h"

extern const u8 gBattlePalaceNatureToMoveTarget[];
extern const struct CompressedSpriteSheet gSpriteSheet_EnemyShadow;
extern const struct SpriteTemplate gSpriteTemplate_EnemyShadow;

// this file's functions
static u8 GetBattlePalaceMoveGroup(u8 battler, u16 move);
static u16 GetBattlePalaceTarget(u32 battler);
static void SpriteCB_TrainerSlideVertical(struct Sprite *sprite);
static bool8 ShouldAnimBeDoneRegardlessOfSubstitute(u8 animId);
static void Task_ClearBitWhenBattleTableAnimDone(u8 taskId);
static void Task_ClearBitWhenSpecialAnimDone(u8 taskId);
static void ClearSpritesBattlerHealthboxAnimData(void);

// const rom data
static const struct CompressedSpriteSheet sSpriteSheet_SinglesPlayerHealthbox =
{
    gHealthboxSinglesPlayerGfx, 0x1000, TAG_HEALTHBOX_PLAYER1_TILE
};

static const struct CompressedSpriteSheet sSpriteSheet_SinglesOpponentHealthbox =
{
    gHealthboxSinglesOpponentGfx, 0x1000, TAG_HEALTHBOX_OPPONENT1_TILE
};

static const struct CompressedSpriteSheet sSpriteSheets_DoublesPlayerHealthbox[2] =
{
    {gHealthboxDoublesPlayerGfx, 0x800, TAG_HEALTHBOX_PLAYER1_TILE},
    {gHealthboxDoublesPlayerGfx, 0x800, TAG_HEALTHBOX_PLAYER2_TILE}
};

static const struct CompressedSpriteSheet sSpriteSheets_DoublesOpponentHealthbox[2] =
{
    {gHealthboxDoublesOpponentGfx, 0x800, TAG_HEALTHBOX_OPPONENT1_TILE},
    {gHealthboxDoublesOpponentGfx, 0x800, TAG_HEALTHBOX_OPPONENT2_TILE}
};

static const struct CompressedSpriteSheet sSpriteSheet_SafariHealthbox =
{
    gHealthboxSafariGfx, 0x1000, TAG_HEALTHBOX_SAFARI_TILE
};

static const struct CompressedSpriteSheet sSpriteSheets_HealthBar[MAX_BATTLERS_COUNT] =
{
    {gBlankGfxCompressed, 0x0100, TAG_HEALTHBAR_PLAYER1_TILE},
    {gBlankGfxCompressed, 0x0120, TAG_HEALTHBAR_OPPONENT1_TILE},
    {gBlankGfxCompressed, 0x0100, TAG_HEALTHBAR_PLAYER2_TILE},
    {gBlankGfxCompressed, 0x0120, TAG_HEALTHBAR_OPPONENT2_TILE}
};

const struct SpritePalette sSpritePalettes_HealthBoxHealthBar[2] =
{
    {gBattleInterface_BallStatusBarPal, TAG_HEALTHBOX_PAL},
    {gBattleInterface_BallDisplayPal, TAG_HEALTHBAR_PAL}
};

// code
void AllocateBattleSpritesData(void)
{
    gBattleSpritesDataPtr = AllocZeroed(sizeof(struct BattleSpriteData));
    gBattleSpritesDataPtr->battlerData = AllocZeroed(sizeof(struct BattleSpriteInfo) * MAX_BATTLERS_COUNT);
    gBattleSpritesDataPtr->healthBoxesData = AllocZeroed(sizeof(struct BattleHealthboxInfo) * MAX_BATTLERS_COUNT);
    gBattleSpritesDataPtr->animationData = AllocZeroed(sizeof(struct BattleAnimationInfo));
    gBattleSpritesDataPtr->battleBars = AllocZeroed(sizeof(struct BattleBarInfo) * MAX_BATTLERS_COUNT);
}

void FreeBattleSpritesData(void)
{
    if (gBattleSpritesDataPtr == NULL)
        return;

    FREE_AND_SET_NULL(gBattleSpritesDataPtr->battleBars);
    FREE_AND_SET_NULL(gBattleSpritesDataPtr->animationData);
    FREE_AND_SET_NULL(gBattleSpritesDataPtr->healthBoxesData);
    FREE_AND_SET_NULL(gBattleSpritesDataPtr->battlerData);
    FREE_AND_SET_NULL(gBattleSpritesDataPtr);
}

// Pokemon chooses move to use in Battle Palace rather than player
u16 ChooseMoveAndTargetInBattlePalace(u32 battler)
{
    s32 i, var1, var2;
    s32 chosenMoveId = -1;
    struct ChooseMoveStruct *moveInfo = (struct ChooseMoveStruct *)(&gBattleResources->bufferA[battler][4]);
    u8 unusableMovesBits = CheckMoveLimitations(battler, 0, MOVE_LIMITATIONS_ALL);
    s32 percent = Random() % 100;

    // Heavy variable re-use here makes this hard to read without defines
    // Possibly just optimization? might still match with additional vars
    #define maxGroupNum var1
    #define minGroupNum var2
    #define selectedGroup percent
    #define selectedMoves var2
    #define moveTarget var1
    #define numMovesPerGroup var1
    #define numMultipleMoveGroups var2
    #define randSelectGroup var2

    // If battler is < 50% HP and not asleep, use second set of move group likelihoods
    // otherwise use first set
    i = (gBattleStruct->palaceFlags & gBitTable[battler]) ? 2 : 0;
    minGroupNum = i;

    maxGroupNum = i + 2; // + 2 because there are two percentages per set of likelihoods

    // Each nature has a different percent chance to select a move from one of 3 move groups
    // If percent is less than 1st check, use move from "Attack" group
    // If percent is less than 2nd check, use move from "Defense" group
    // Otherwise use move from "Support" group
    for (; i < maxGroupNum; i++)
    {
        if (gBattlePalaceNatureToMoveGroupLikelihood[GetNatureFromPersonality(gBattleMons[battler].personality)][i] > percent)
            break;
    }
    selectedGroup = i - minGroupNum;
    if (i == maxGroupNum)
        selectedGroup = PALACE_MOVE_GROUP_SUPPORT;

    // Flag moves that match selected group, to be passed to AI
    for (selectedMoves = 0, i = 0; i < MAX_MON_MOVES; i++)
    {
        if (moveInfo->moves[i] == MOVE_NONE)
            break;
        if (selectedGroup == GetBattlePalaceMoveGroup(battler, moveInfo->moves[i]) && moveInfo->currentPp[i] != 0)
            selectedMoves |= gBitTable[i];
    }

    // Pass selected moves to AI, pick one
    if (selectedMoves != 0)
    {
        // Lower 4 bits of palaceFlags are flags for each battler.
        // Clear the rest of palaceFlags, then set the selected moves in the upper 4 bits.
        gBattleStruct->palaceFlags &= (1 << MAX_BATTLERS_COUNT) - 1;
        gBattleStruct->palaceFlags |= (selectedMoves << MAX_BATTLERS_COUNT);
        BattleAI_SetupAIData(selectedMoves, battler);
        chosenMoveId = BattleAI_ChooseMoveOrAction();
    }

    // If no moves matched the selected group, pick a new move from groups the pokemon has
    // In this case the AI is not checked again, so the choice may be worse
    // If a move is chosen this way, there's a 50% chance that it will be unable to use it anyway
    if (chosenMoveId == -1 || chosenMoveId >= MAX_MON_MOVES)
    {
        chosenMoveId = -1;
        if (unusableMovesBits != ALL_MOVES_MASK)
        {
            numMovesPerGroup = 0, numMultipleMoveGroups = 0;

            for (i = 0; i < MAX_MON_MOVES; i++)
            {
                // Count the number of usable moves the battler has in each move group.
                // The totals will be stored separately in 3 groups of 4 bits each in numMovesPerGroup.
                if (GetBattlePalaceMoveGroup(battler, moveInfo->moves[i]) == PALACE_MOVE_GROUP_ATTACK && !(gBitTable[i] & unusableMovesBits))
                    numMovesPerGroup += (1 << 0);
                if (GetBattlePalaceMoveGroup(battler, moveInfo->moves[i]) == PALACE_MOVE_GROUP_DEFENSE && !(gBitTable[i] & unusableMovesBits))
                    numMovesPerGroup += (1 << 4);
                if (GetBattlePalaceMoveGroup(battler, moveInfo->moves[i]) == PALACE_MOVE_GROUP_SUPPORT && !(gBitTable[i] & unusableMovesBits))
                    numMovesPerGroup += (1 << 8);
            }

            // Count the number of move groups for which the battler has at least 2 usable moves.
            // This is a roundabout way to determine if there is a move group that should be
            // preferred, because it has multiple move options and the others do not.
            // The condition intended to check the total for the Support group is accidentally
            // checking the Defense total, and is never true. As a result the preferences for
            // random move selection here will skew away from the Support move group.
            if ((numMovesPerGroup & 0xF) >= 2)
                numMultipleMoveGroups++;
            if ((numMovesPerGroup & (0xF << 4)) >= (2 << 4))
                numMultipleMoveGroups++;
#ifdef BUGFIX
            if ((numMovesPerGroup & (0xF << 8)) >= (2 << 8))
#else
            if ((numMovesPerGroup & (0xF << 4)) >= (2 << 8))
#endif
                numMultipleMoveGroups++;


            // By this point we already know the battler only has usable moves from at most 2 of the 3 move groups,
            // because they had no usable moves from the move group that was selected based on Nature.
            //
            // The below condition is effectively 'numMultipleMoveGroups != 1'.
            // There is no stand-out group with multiple moves to choose from, so we pick randomly.
            // Note that because of the bug above the battler may actually have any number of Support moves.
            if (numMultipleMoveGroups > 1 || numMultipleMoveGroups == 0)
            {
                do
                {
                    i = Random() % MAX_MON_MOVES;
                    if (!(gBitTable[i] & unusableMovesBits))
                        chosenMoveId = i;
                } while (chosenMoveId == -1);
            }
            else
            {
                // The battler has just 1 move group with multiple move options to choose from.
                // Choose a move randomly from this group.

                // Same bug as the previous set of conditions (the condition for Support is never true).
                // This bug won't cause a softlock below, because if Support is the only group with multiple
                // moves then it won't have been counted, and the 'numMultipleMoveGroups == 0' above will be true.
                if ((numMovesPerGroup & 0xF) >= 2)
                    randSelectGroup = PALACE_MOVE_GROUP_ATTACK;
                if ((numMovesPerGroup & (0xF << 4)) >= (2 << 4))
                    randSelectGroup = PALACE_MOVE_GROUP_DEFENSE;
#ifdef BUGFIX
                if ((numMovesPerGroup & (0xF << 8)) >= (2 << 8))
#else
                if ((numMovesPerGroup & (0xF << 4)) >= (2 << 8))
#endif
                    randSelectGroup = PALACE_MOVE_GROUP_SUPPORT;

                do
                {
                    i = Random() % MAX_MON_MOVES;
                    if (!(gBitTable[i] & unusableMovesBits) && randSelectGroup == GetBattlePalaceMoveGroup(battler, moveInfo->moves[i]))
                        chosenMoveId = i;
                } while (chosenMoveId == -1);
            }

            // Because the selected move was not from the Nature-chosen move group there's a 50% chance
            // that it will be unable to use it. This could have been checked earlier to avoid the above work.
            if (Random() % 100 >= 50)
            {
                gProtectStructs[battler].palaceUnableToUseMove = TRUE;
                return 0;
            }
        }
        else
        {
            // All the battler's moves were flagged as unusable.
            gProtectStructs[battler].palaceUnableToUseMove = TRUE;
            return 0;
        }
    }

    moveTarget = GetBattlerMoveTargetType(battler, moveInfo->moves[chosenMoveId]);

    if (moveTarget & MOVE_TARGET_USER)
        chosenMoveId |= (battler << 8);
    else if (moveTarget == MOVE_TARGET_SELECTED)
        chosenMoveId |= GetBattlePalaceTarget(battler);
    else
        chosenMoveId |= (GetBattlerAtPosition(BATTLE_OPPOSITE(GetBattlerSide(battler))) << 8);

    return chosenMoveId;
}

#undef maxGroupNum
#undef minGroupNum
#undef selectedGroup
#undef selectedMoves
#undef moveTarget
#undef numMovesPerGroup
#undef numMultipleMoveGroups
#undef randSelectGroup

static u8 GetBattlePalaceMoveGroup(u8 battler, u16 move)
{
    switch (GetBattlerMoveTargetType(battler, move))
    {
    case MOVE_TARGET_SELECTED:
    case MOVE_TARGET_USER_OR_SELECTED:
    case MOVE_TARGET_RANDOM:
    case MOVE_TARGET_BOTH:
    case MOVE_TARGET_FOES_AND_ALLY:
        if (IS_MOVE_STATUS(move))
            return PALACE_MOVE_GROUP_SUPPORT;
        else
            return PALACE_MOVE_GROUP_ATTACK;
        break;
    case MOVE_TARGET_DEPENDS:
    case MOVE_TARGET_OPPONENTS_FIELD:
        return PALACE_MOVE_GROUP_SUPPORT;
    case MOVE_TARGET_USER:
        return PALACE_MOVE_GROUP_DEFENSE;
    default:
        return PALACE_MOVE_GROUP_ATTACK;
    }
}

static u16 GetBattlePalaceTarget(u32 battler)
{
    if (gBattleTypeFlags & BATTLE_TYPE_DOUBLE)
    {
        u8 opposing1, opposing2;

        if (GetBattlerSide(battler) == B_SIDE_PLAYER)
        {
            opposing1 = GetBattlerAtPosition(B_POSITION_OPPONENT_LEFT);
            opposing2 = GetBattlerAtPosition(B_POSITION_OPPONENT_RIGHT);
        }
        else
        {
            opposing1 = GetBattlerAtPosition(B_POSITION_PLAYER_LEFT);
            opposing2 = GetBattlerAtPosition(B_POSITION_PLAYER_RIGHT);
        }

        if (gBattleMons[opposing1].hp == gBattleMons[opposing2].hp)
            return (BATTLE_OPPOSITE(battler & BIT_SIDE) + (Random() & 2)) << 8;

        switch (gBattlePalaceNatureToMoveTarget[GetNatureFromPersonality(gBattleMons[battler].personality)])
        {
        case PALACE_TARGET_STRONGER:
            if (gBattleMons[opposing1].hp > gBattleMons[opposing2].hp)
                return opposing1 << 8;
            else
                return opposing2 << 8;
        case PALACE_TARGET_WEAKER:
            if (gBattleMons[opposing1].hp < gBattleMons[opposing2].hp)
                return opposing1 << 8;
            else
                return opposing2 << 8;
        case PALACE_TARGET_RANDOM:
            return (BATTLE_OPPOSITE(battler & BIT_SIDE) + (Random() & 2)) << 8;
        }
    }

    return BATTLE_OPPOSITE(battler) << 8;
}

// Wait for the pokemon to finish appearing out from the pokeball on send out
void SpriteCB_WaitForBattlerBallReleaseAnim(struct Sprite *sprite)
{
    u8 spriteId = sprite->data[1];

    if (!gSprites[spriteId].affineAnimEnded)
        return;
    if (gSprites[spriteId].invisible)
        return;

    if (gSprites[spriteId].animPaused)
    {
        gSprites[spriteId].animPaused = 0;
    }
    else
    {
        if (gSprites[spriteId].animEnded)
            sprite->callback = SpriteCallbackDummy;
    }
}

static void UNUSED UnusedDoBattleSpriteAffineAnim(struct Sprite *sprite, bool8 pointless)
{
    sprite->animPaused = TRUE;
    sprite->callback = SpriteCallbackDummy;

    if (!pointless)
        StartSpriteAffineAnim(sprite, 1);
    else
        StartSpriteAffineAnim(sprite, 1);

    AnimateSprite(sprite);
}

#define sSpeedX data[0]

void SpriteCB_TrainerSlideIn(struct Sprite *sprite)
{
    if (!(gIntroSlideFlags & 1))
    {
        if(sprite->x2 < 0)
        {
            sprite->x2 += sprite->sSpeedX;
            if(sprite->x2 >= 0)
                sprite->x2 = 0;
        }
        else
        {
            sprite->x2 += sprite->sSpeedX;

            if(sprite->x2 <= 0)
                sprite->x2 = 0;
        }

        if (sprite->x2 == 0)
        {
            if (sprite->y2 != 0)
                sprite->callback = SpriteCB_TrainerSlideVertical;
            else
                sprite->callback = SpriteCallbackDummy;
        }
    }
}

// Slide up to 0 if necessary (used by multi battle intro)
static void SpriteCB_TrainerSlideVertical(struct Sprite *sprite)
{
    sprite->y2 -= 2;
    if (sprite->y2 == 0)
        sprite->callback = SpriteCallbackDummy;
}

#undef sSpeedX

void InitAndLaunchChosenStatusAnimation(u32 battler, bool32 isStatus2, u32 status)
{
    gBattleSpritesDataPtr->healthBoxesData[battler].statusAnimActive = 1;
    if (!isStatus2)
    {
        if (status == STATUS1_FREEZE || status == STATUS1_FROSTBITE)
            LaunchStatusAnimation(battler, B_ANIM_STATUS_FRZ);
        else if (status == STATUS1_POISON || status & STATUS1_TOXIC_POISON)
            LaunchStatusAnimation(battler, B_ANIM_STATUS_PSN);
        else if (status == STATUS1_BURN)
            LaunchStatusAnimation(battler, B_ANIM_STATUS_BRN);
        else if (status & STATUS1_SLEEP)
            LaunchStatusAnimation(battler, B_ANIM_STATUS_SLP);
        else if (status == STATUS1_PARALYSIS)
            LaunchStatusAnimation(battler, B_ANIM_STATUS_PRZ);
        else // no animation
            gBattleSpritesDataPtr->healthBoxesData[battler].statusAnimActive = 0;
    }
    else
    {
        if (status & STATUS2_INFATUATION)
            LaunchStatusAnimation(battler, B_ANIM_STATUS_INFATUATION);
        else if (status & STATUS2_CONFUSION)
            LaunchStatusAnimation(battler, B_ANIM_STATUS_CONFUSION);
        else if (status & STATUS2_CURSED)
            LaunchStatusAnimation(battler, B_ANIM_STATUS_CURSED);
        else if (status & STATUS2_NIGHTMARE)
            LaunchStatusAnimation(battler, B_ANIM_STATUS_NIGHTMARE);
        else if (status & STATUS2_WRAPPED)
            LaunchStatusAnimation(battler, B_ANIM_STATUS_WRAPPED); // this animation doesn't actually exist
        else // no animation
            gBattleSpritesDataPtr->healthBoxesData[battler].statusAnimActive = 0;
    }
}

#define tBattlerId data[0]

bool8 TryHandleLaunchBattleTableAnimation(u8 activeBattler, u8 atkBattler, u8 defBattler, u8 tableId, u16 argument)
{
    u8 taskId;

    // Kleen | A tagged drop lists only targets that passed Substitute
    // checks. Sound moves can reach both foes even behind two substitutes.
    if (gBattleSpritesDataPtr->battlerData[activeBattler].behindSubstitute
        && !ShouldAnimBeDoneRegardlessOfSubstitute(tableId)
        && !(tableId == B_ANIM_STATS_CHANGE && (argument & 0xF000) == KLEEN_STAT_ANIM_TAG))
    {
        return TRUE;
    }
    if (gBattleSpritesDataPtr->battlerData[activeBattler].behindSubstitute
        && tableId == B_ANIM_SUBSTITUTE_FADE
        && gSprites[gBattlerSpriteIds[activeBattler]].invisible)
    {
        LoadBattleMonGfxAndAnimate(activeBattler, TRUE, gBattlerSpriteIds[activeBattler]);
        ClearBehindSubstituteBit(activeBattler);
        return TRUE;
    }

    if (tableId == B_ANIM_ILLUSION_OFF)
    {
        gBattleStruct->illusion[activeBattler].broken = 1;
        gBattleStruct->illusion[activeBattler].on = 0;
    }

    gBattleAnimAttacker = atkBattler;
    gBattleAnimTarget = defBattler;
    gBattleSpritesDataPtr->animationData->animArg = argument;
    LaunchBattleAnimation(ANIM_TYPE_GENERAL, tableId);
    taskId = CreateTask(Task_ClearBitWhenBattleTableAnimDone, 10);
    gTasks[taskId].tBattlerId = activeBattler;
    gBattleSpritesDataPtr->healthBoxesData[gTasks[taskId].tBattlerId].animFromTableActive = 1;

    return FALSE;
}

static void Task_ClearBitWhenBattleTableAnimDone(u8 taskId)
{
    gAnimScriptCallback();
    if (!gAnimScriptActive)
    {
        gBattleSpritesDataPtr->healthBoxesData[gTasks[taskId].tBattlerId].animFromTableActive = 0;
        DestroyTask(taskId);
    }
}

#undef tBattlerId

static bool8 ShouldAnimBeDoneRegardlessOfSubstitute(u8 animId)
{
    switch (animId)
    {
    case B_ANIM_SUBSTITUTE_FADE:
    case B_ANIM_RAIN_CONTINUES:
    case B_ANIM_SUN_CONTINUES:
    case B_ANIM_SANDSTORM_CONTINUES:
    case B_ANIM_HAIL_CONTINUES:
    case B_ANIM_SNOW_CONTINUES:
    case B_ANIM_SNATCH_MOVE:
        return TRUE;
    default:
        return FALSE;
    }
}

#define tBattlerId data[0]

void InitAndLaunchSpecialAnimation(u8 activeBattler, u8 atkBattler, u8 defBattler, u8 tableId)
{
    u8 taskId;

    gBattleAnimAttacker = atkBattler;
    gBattleAnimTarget = defBattler;
    LaunchBattleAnimation(ANIM_TYPE_SPECIAL, tableId);
    taskId = CreateTask(Task_ClearBitWhenSpecialAnimDone, 10);
    gTasks[taskId].tBattlerId = activeBattler;
    gBattleSpritesDataPtr->healthBoxesData[gTasks[taskId].tBattlerId].specialAnimActive = 1;
}

static void Task_ClearBitWhenSpecialAnimDone(u8 taskId)
{
    gAnimScriptCallback();
    if (!gAnimScriptActive)
    {
        gBattleSpritesDataPtr->healthBoxesData[gTasks[taskId].tBattlerId].specialAnimActive = 0;
        DestroyTask(taskId);
    }
}

#undef tBattlerId

// Check if SE has finished or 30 calls, whichever comes first
bool8 IsBattleSEPlaying(u8 battler)
{
    u8 zero = 0;

    if (IsSEPlaying())
    {
        gBattleSpritesDataPtr->healthBoxesData[battler].soundTimer++;
        if (gBattleSpritesDataPtr->healthBoxesData[battler].soundTimer < 30)
            return TRUE;

        m4aMPlayStop(&gMPlayInfo_SE1);
        m4aMPlayStop(&gMPlayInfo_SE2);
    }
    if (zero == 0)
    {
        gBattleSpritesDataPtr->healthBoxesData[battler].soundTimer = 0;
        return FALSE;
    }

    // Never reached
    return TRUE;
}

// Each command regenerates one 32-bit row of a 4bpp tile. Resolve these
// once, using the existing scratch buffer. No decompression per idle tick.
// All references are to completed frames, never to the current output.
#define IDLE_WORDS (MON_PIC_SIZE / sizeof(u32))
#define IDLE_LITERAL 255  /* IDLE_PLAYBACK */
#define IDLE_BLANK 254

static bool32 DecodeIdleFrames(u32 *slot, u32 baseFrames, const u32 *extra)  /* IDLE_PLAYBACK */
{
    u32 count = (BATTLER_PIC_FRAMES - baseFrames) * IDLE_WORDS;
    u32 size = GetDecompressedDataSize(extra);
    const u8 *commands = gDecompressionBuffer + 4;
    const u32 *literal = (const u32 *)(commands + count);
    const u32 *end;
    u32 i;

    if (size < 4 + count || size > 4 + count * 5 || size > sizeof(gDecompressionBuffer) || (size & 3))
        return FALSE;
    LZ77UnCompWram(extra, gDecompressionBuffer);
    if (T1_READ_16(gDecompressionBuffer) != baseFrames
     || T1_READ_16(gDecompressionBuffer + 2) != BATTLER_PIC_FRAMES - baseFrames)
        return FALSE;
    end = (const u32 *)(gDecompressionBuffer + size);

    for (i = 0; i < count; ++i)
    {
        u32 code = commands[i];
        u32 value;
        if (code == IDLE_BLANK)
            value = 0;
        else if (code == IDLE_LITERAL)  /* IDLE_PLAYBACK */
        {
            if (literal == end)
                return FALSE;
            value = *literal++;
        }
        else
        {
            u32 ref = code & 3;
            u32 column = (i >> 3) & 7;
            s32 y = ((i >> 6) & 7) * 8 + (i & 7);
            s32 dx = (s32)(code >> 5) - 2;
            const u32 *src;

            y += (s32)((code >> 2) & 7) - 3;
            if (ref >= baseFrames + i / IDLE_WORDS || (u32)y >= 64 || dx > 2)
                return FALSE;
            src = slot + ref * IDLE_WORDS + (y >> 3) * 64 + column * 8 + (y & 7);
            value = *src;
            if (dx < 0)
            {
                value <<= -dx * 4;
                if (column != 0)
                    value |= src[-8] >> (32 + dx * 4);
            }
            else if (dx > 0)
            {
                value >>= dx * 4;
                if (column != 7)
                    value |= src[8] << (32 - dx * 4);
            }
        }
        slot[baseFrames * IDLE_WORDS + i] = value;
    }
    return literal == end;
}

// The base Unown ID can load any glyph according to personality. Translate
// the actual tile rows, including carries across 8-pixel tile boundaries.
// The front loop visits slots 0, 2, 1, 3. Backs use 0, 1, 2, 3.
static void FloatUnown(u32 *slot, bool32 front)
{
    u32 y, x;
    u32 *right = slot + (front ? 2 : 1) * IDLE_WORDS;
    u32 *apex = slot + (front ? 1 : 2) * IDLE_WORDS;
    u32 *left = slot + 3 * IDLE_WORDS;

    memset(slot + IDLE_WORDS, 0, 3 * MON_PIC_SIZE);
    for (y = 2; y < 64; y++)
    {
        const u32 *row = slot + (y >> 3) * 64 + (y & 7);
        u32 mid = ((y - 2) >> 3) * 64 + ((y - 2) & 7);
        for (x = 0; x < 64; x += 8)
        {
            right[mid + x] = (row[x] << 4) | (x ? row[x - 8] >> 28 : 0);
            left[mid + x] = (row[x] >> 4) | (x < 56 ? row[x + 8] << 28 : 0);
            if (y >= 4)
                apex[((y - 4) >> 3) * 64 + ((y - 4) & 7) + x] = row[x];
        }
    }
}

// Kleen | Resolve the displayed form and artwork once at load time.
// A form has no implicit fallback to the base species. A separate female
// sheet cannot safely decode against the male base, even at the same size.
static const struct SpeciesIdle *GetSpeciesIdle(u32 species)  /* IDLE_PLAYBACK */
{
    return species < NUM_SPECIES ? gSpeciesInfo[species].idle : NULL;
}

static const struct IdleView *GetIdleView(u32 species, bool32 front, u8 gender)
{
    const struct SpeciesIdle *settings = GetSpeciesIdle(species);
    const struct SpeciesInfo *info;
    const u32 *base, *female;
    if (!settings)
        return NULL;
    info = &gSpeciesInfo[species];
    base = front ? info->frontPic : info->backPic;
    female = front ? info->frontPicFemale : info->backPicFemale;
    if (gender == MON_FEMALE && female && female != base)
        return front ? settings->frontFemale : settings->backFemale;
    return front ? &settings->front : &settings->back;
}

static u8 IdleStartDelay(const struct BattlerIdle *idle, u8 fallback)  /* IDLE_PLAYBACK */
{
    return idle->sequence ? idle->sequence->steps[0].frames : fallback;
}

static const u8 *IdleFrameData(const struct BattlerIdle *idle, u32 frame, const u8 *original)
{
    // Kleen | A timeline may show an idle-only tile block in place of
    // slot 1. Never overwrite the original send-out frame in RAM.
    if (frame == 1 && idle->sequence && idle->sequence->finish)  /* IDLE_ASSETS */
        return (const u8 *)idle->sequence->finish;
    return original;
}

// Validate user-authored timelines once, before the first tile request.
// Pose labels are one-based so the list can be read like a storyboard.
static bool32 ValidIdleSequence(const struct IdleSequence *sequence)  /* IDLE_PLAYBACK */
{
    u32 i;
    if (!sequence || !sequence->steps || !sequence->count || sequence->count > 64
     || sequence->steps[0].pose != 1)
        return FALSE;
    for (i = 0; i < sequence->count; ++i)
        if (!sequence->steps[i].pose || sequence->steps[i].pose > BATTLER_PIC_FRAMES
         || !sequence->steps[i].frames)
            return FALSE;
    return TRUE;
}

void InitMonIdle(struct BattlerIdle *idle, u32 *slot, u32 species, u8 gender, bool32 front, u32 personality)  /* IDLE_PLAYBACK */
{
    const struct IdleView *view = GetIdleView(species, front, gender);
    const struct SpeciesInfo *info;
    const u32 *base, *female;
    u32 baseSize;

    *idle = (struct BattlerIdle){0};
    if (!slot || !view || view->playback == IDLE_NONE)
        return;
    if (view->playback == IDLE_COORDINATES_ONLY)  /* IDLE_MOTION_PATHS */
    {
        idle->enabled = TRUE;
        idle->motionOnly = TRUE;
        return;
    }
    if (view->playback == IDLE_FLOATING_GLYPH)
    {
        FloatUnown(slot, front);
        idle->enabled = TRUE;
        idle->delay = 13;
        return;
    }
    if (view->playback == IDLE_TIMED_POSES && !ValidIdleSequence(view->sequence))  /* IDLE_PLAYBACK */
        return;

    info = &gSpeciesInfo[species];
    base = front ? info->frontPic : info->backPic;
    female = front ? info->frontPicFemale : info->backPicFemale;
    if (gender == MON_FEMALE && female)
        base = female;
    if (!base || !view->sheet)
        return;
    baseSize = GetDecompressedDataSize(base);
    if (baseSize != MON_PIC_SIZE && baseSize != 2 * MON_PIC_SIZE)
        return;
    if (view->drawSpots)
    {
        u32 i;
        bool32 decoded;
        // The loader has already painted the entry poses. Decode from the
        // clean sheet first, then paint each pose with the same personality.
        LZ77UnCompWram(base, slot);
        decoded = DecodeIdleFrames(slot, baseSize / MON_PIC_SIZE, view->sheet);  /* IDLE_PLAYBACK */
        for (i = 0; i < (decoded ? BATTLER_PIC_FRAMES : 2); i++)
            DrawSpindaPoseSpots(personality, (u8 *)slot, i);
        if (!decoded)
            return;
    }
    else if (!DecodeIdleFrames(slot, baseSize / MON_PIC_SIZE, view->sheet))
        return;

    // Kleen | Copy common settings into the original pose clock. Timelines
    // keep their own ROM pointer, so either view can use a variable sequence.
    idle->enabled = TRUE;
    idle->sequence = view->playback == IDLE_TIMED_POSES ? view->sequence : NULL;  /* IDLE_PLAYBACK */
    idle->wingBeat = view->wingBeat;
    idle->flicker = view->playback == IDLE_PAIRS;
    idle->sweep = view->playback == IDLE_RETURN;
    idle->ticks = view->framesPerPose;
    idle->delay = IdleStartDelay(idle, idle->ticks ? idle->ticks : idle->wingBeat ? 9 : 13);
}

// Kleen | Only the reusable path geometry lives here. The selected path,
// its speed and the per-slot adjustments are properties of the species.
#define IDLE_PATH_HOLD 2  /* IDLE_MOTION_PATHS */
static const struct { s8 x, y; } sIdlePath[IDLE_PATH_COUNT][48] =  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    [IDLE_WIDE_FIGURE_EIGHT] =
    {
        { 0, 0}, { 1,-1}, { 2,-1}, { 2,-2}, { 3,-3}, { 4,-3}, { 4,-3}, { 5,-3},
        { 5,-3}, { 6,-2}, { 6,-1}, { 6,-1}, { 6, 0}, { 6, 1}, { 6, 1}, { 6, 2},
        { 5, 3}, { 5, 3}, { 4, 3}, { 4, 3}, { 3, 3}, { 2, 2}, { 2, 2}, { 1, 1},
        { 0, 0}, {-1,-1}, {-2,-2}, {-2,-2}, {-3,-3}, {-4,-3}, {-4,-3}, {-5,-3},
        {-5,-3}, {-6,-2}, {-6,-1}, {-6,-1}, {-6, 0}, {-6, 1}, {-6, 1}, {-6, 2},
        {-5, 3}, {-5, 3}, {-4, 3}, {-4, 3}, {-3, 3}, {-2, 2}, {-2, 2}, {-1, 1},
    },
    [IDLE_FIGURE_EIGHT] =  /* IDLE_MOTION_PATHS */
    {
        { 0, 0}, { 1,-1}, { 1,-1}, { 2,-1}, { 2,-2}, { 3,-2}, { 4,-2}, { 4,-2},
        { 4,-2}, { 5,-1}, { 5,-1}, { 5,-1}, { 5, 0}, { 5, 1}, { 5, 1}, { 5, 1},
        { 4, 2}, { 4, 2}, { 4, 2}, { 3, 2}, { 2, 2}, { 2, 1}, { 1, 1}, { 1, 1},
        { 0, 0}, {-1,-1}, {-1,-1}, {-2,-1}, {-2,-2}, {-3,-2}, {-4,-2}, {-4,-2},
        {-4,-2}, {-5,-1}, {-5,-1}, {-5,-1}, {-5, 0}, {-5, 1}, {-5, 1}, {-5, 1},
        {-4, 2}, {-4, 2}, {-4, 2}, {-3, 2}, {-3, 2}, {-2, 1}, {-1, 1}, {-1, 1},
    },
    [IDLE_HOVER] =
    {
        { 0, 0}, { 0, 0}, { 0, 0}, { 0, 0}, { 0, 0}, { 0, 0}, { 0, 0}, { 0,-1},
        { 0,-1}, { 0,-1}, { 0,-1}, { 0,-1}, { 0,-1}, { 0,-2}, { 0,-2}, { 0,-2},
        { 0,-2}, { 0,-2}, { 0,-3}, { 0,-3}, { 0,-3}, { 0,-3}, { 0,-3}, { 0,-3},
        { 0,-3}, { 0,-3}, { 0,-3}, { 0,-3}, { 0,-3}, { 0,-3}, { 0,-3}, { 0,-2},
        { 0,-2}, { 0,-2}, { 0,-2}, { 0,-2}, { 0,-2}, { 0,-1}, { 0,-1}, { 0,-1},
        { 0,-1}, { 0,-1}, { 0, 0}, { 0, 0}, { 0, 0}, { 0, 0}, { 0, 0}, { 0, 0},
    },
    [IDLE_SMALL_FIGURE_EIGHT] =  /* IDLE_MOTION_PATHS */
    {
        { 0, 0}, { 0, 0}, { 1,-1}, { 1,-1}, { 1,-1}, { 2,-2}, { 2,-2}, { 2,-2},
        { 3,-1}, { 3,-1}, { 3,-1}, { 3, 0}, { 3, 0}, { 3, 0}, { 3, 1}, { 3, 1},
        { 3, 1}, { 2, 2}, { 2, 2}, { 2, 2}, { 1, 1}, { 1, 1}, { 1, 1}, { 0, 0},
        { 0, 0}, { 0, 0}, {-1,-1}, {-1,-1}, {-1,-1}, {-2,-2}, {-2,-2}, {-2,-2},
        {-3,-1}, {-3,-1}, {-3,-1}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 1}, {-3, 1},
        {-3, 1}, {-2, 2}, {-2, 2}, {-2, 2}, {-2, 1}, {-1, 1}, {-1, 1}, { 0, 0},
    },
    // Kleen | Trace the same U on the return, with a low center
    // and a short pause at the top of each side.
    [IDLE_U_SHAPE] =  /* IDLE_MOTION_PATHS */
    {
        { 0, 0}, { 1, 0}, { 2, 0}, { 2, 0}, { 3,-1}, { 4,-1}, { 4,-2}, { 5,-2},
        { 5,-2}, { 6,-3}, { 6,-3}, { 6,-3}, { 6,-3}, { 6,-3}, { 6,-3}, { 6,-3},
        { 5,-2}, { 5,-2}, { 4,-2}, { 4,-1}, { 3,-1}, { 2, 0}, { 2, 0}, { 1, 0},
        { 0, 0}, {-1, 0}, {-2, 0}, {-2, 0}, {-3,-1}, {-4,-1}, {-4,-2}, {-5,-2},
        {-5,-2}, {-6,-3}, {-6,-3}, {-6,-3}, {-6,-3}, {-6,-3}, {-6,-3}, {-6,-3},
        {-5,-2}, {-5,-2}, {-4,-2}, {-4,-1}, {-3,-1}, {-2, 0}, {-2, 0}, {-1, 0},
    },
    [IDLE_SWAY] =
    {
        { 0, 0}, { 1, 0}, { 1, 0}, { 2, 0}, { 2, 0}, { 2,-1}, { 3,-1}, { 3,-1},
        { 3,-1}, { 4,-1}, { 4,-1}, { 4,-1}, { 4,-1}, { 4,-1}, { 4,-1}, { 4,-1},
        { 3,-1}, { 3,-1}, { 3,-1}, { 2,-1}, { 2, 0}, { 2, 0}, { 1, 0}, { 1, 0},
        { 0, 0}, {-1, 0}, {-1, 0}, {-2, 0}, {-2, 0}, {-2, 1}, {-3, 1}, {-3, 1},
        {-3, 1}, {-4, 1}, {-4, 1}, {-4, 1}, {-4, 1}, {-4, 1}, {-4, 1}, {-4, 1},
        {-3, 1}, {-3, 1}, {-3, 1}, {-2, 1}, {-2, 1}, {-2, 0}, {-1, 0}, {-1, 0},
    },
};

u8 GetHoverShadowDrop(u16 species)
{
    const struct SpeciesIdle *settings = GetSpeciesIdle(species);  /* IDLE_PLAYBACK */
    return settings ? settings->shadowDrop : 0;
}

u8 GetHoverGroundOffset(bool32 higherSlot, u16 species)
{
    const struct SpeciesIdle *settings = GetSpeciesIdle(species);
    if (!settings)
        return 0;
    return higherSlot ? settings->upperGroundOffset : settings->groundOffset;
}

// Kleen | ANIM_GLOW_BLACK samples Sin(0..128, 16) once per display frame.  [DARKRAI_PULSE]
// A request is only a palette overlay. Leave the send-out callback, other
// sprite data and pose clock alone. Reserve space to count the full pulse.
#define IDLE_GLOW_END 128

void InitIdleMotion(struct IdleMotion *motion, u32 species, bool32 front, u8 gender)  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    const struct SpeciesIdle *settings = GetSpeciesIdle(species);
    const struct IdleView *view = GetIdleView(species, front, gender);

    *motion = (struct IdleMotion){ .framesPerPoint = IDLE_PATH_HOLD };
    if (!settings || !view || view->playback == IDLE_NONE)
        return;
    if (view->path < ARRAY_COUNT(sIdlePath))
        motion->path = view->path;
    if (view->framesPerPoint)  /* IDLE_MOTION_PATHS */
        motion->framesPerPoint = view->framesPerPoint;
    motion->followShadow = front && settings->followShadow;
    motion->narrowLeft = !front && view->narrowLeft;
    motion->startAtLeftTip = !front && view->startAtLeftTip;
    if (settings->periodicAnimation == ANIM_GLOW_BLACK  /* DARKRAI_PULSE */
     && settings->periodicAnimationInterval > IDLE_GLOW_END
     && settings->periodicAnimationInterval <= 0xFFFF - IDLE_GLOW_END)
    {
        motion->glowClock = 1;
        motion->glowInterval = settings->periodicAnimationInterval;
    }
}

static void UpdateIdleGlow(struct IdleMotion *motion, const struct Sprite *sprite, u32 slot)  /* DARKRAI_PULSE IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    if (!motion->glowClock)
        return;
    if (motion->glowClock >= motion->glowInterval)
        QueueIdleGlow(slot, sprite->oam.paletteNum, Sin(motion->glowClock - motion->glowInterval, 16));
    // Compare before incrementing to avoid wrapping a long interval to zero.
    if (motion->glowClock == motion->glowInterval + IDLE_GLOW_END)
        motion->glowClock = IDLE_GLOW_END + 1;
    else
        ++motion->glowClock;
}

static void StopIdleGlow(struct IdleMotion *motion)  /* DARKRAI_PULSE IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    // Do not resume a half-black silhouette after a move or a switch.
    if (motion && motion->glowClock && motion->glowClock >= motion->glowInterval)
        motion->glowClock = 1;
}

// Kleen | The leftmost doubles back re-centres certain paths on their
// left tip. Placement and playback must use the same vertical origin.
static bool32 StartsAtLeftTip(const struct IdleMotion *motion, bool32 leftEdge)
{
    return leftEdge && (motion->path == IDLE_U_SHAPE || motion->startAtLeftTip);
}

// Kleen | Move only the displayed sprite. Restore both coordinates before
// returning control to a move script, a preview animation or the summary.
static void ApplyIdleMotion(struct IdleMotion *motion, struct Sprite *sprite, bool32 front, bool32 leftEdge)  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    u32 step;
    if (motion->path == IDLE_STILL || !motion->framesPerPoint)
        return;
    step = motion->phase / motion->framesPerPoint;
    // Kleen | Backs mirror X. A quarter turn reaches the left tip of
    // a U or figure eight. Use that point as the origin so a wing flush
    // with the screen stays visible without a jump from the resting pose.
    if (StartsAtLeftTip(motion, leftEdge))
    {
        const u32 tip = ARRAY_COUNT(sIdlePath[0]) / 4;  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
        step = (step + tip) % ARRAY_COUNT(sIdlePath[0]);
        sprite->x2 += sIdlePath[motion->path][tip].x - sIdlePath[motion->path][step].x;
        sprite->y2 += sIdlePath[motion->path][step].y - sIdlePath[motion->path][tip].y;
    }
    else
    {
        s32 dx = (front ? 1 : -1) * sIdlePath[motion->path][step].x;
        if (leftEdge && motion->narrowLeft && dx < 0)
            dx = -((-dx * 3 + 2) / 5);
        sprite->x2 += dx;
        sprite->y2 += sIdlePath[motion->path][step].y;  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
    }
    if (++motion->phase >= motion->framesPerPoint * ARRAY_COUNT(sIdlePath[0]))
        motion->phase = 0;
}

// Kleen | The normal shadow callback runs before the one-frame idle
// offset. Follow only the horizontal component and keep the ground fixed.
s16 GetIdleShadowOffset(const struct IdleMotion *motion)  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    if (!motion->followShadow || !motion->framesPerPoint || motion->path >= ARRAY_COUNT(sIdlePath))
        return 0;
    return sIdlePath[motion->path][motion->phase / motion->framesPerPoint].x;
}

// Kleen | Measure the outer tile columns and rows once per selection.
// Take the union of the poses because pose and path clocks are independent.
void MeasureMenuIdleBounds(struct MenuIdleBounds *bounds, const struct BattlerIdle *idle, const u32 *slot)
{
    u32 count = idle->motionOnly ? 1 : BATTLER_PIC_FRAMES;
    u32 i, y, x, left = 0, right = 0;
    s32 top = MON_PIC_HEIGHT, bottom = 0;

    for (i = 0; i < count; ++i)
    {
        const u32 *pose = (const u32 *)IdleFrameData(idle, i, (const u8 *)(slot + i * IDLE_WORDS));
        for (y = 0; y < MON_PIC_HEIGHT; ++y)
        {
            const u32 *row = pose + (y / 8) * MON_PIC_WIDTH + y % 8;
            u32 used = 0;
            left |= row[0];
            right |= row[MON_PIC_WIDTH - 8];
            for (x = 0; x < MON_PIC_WIDTH; x += 8)
                used |= row[x];
            if (used)
            {
                top = min(top, (s32)y);
                bottom = max(bottom, (s32)y);
            }
        }
    }
    // Paths travel at most six pixels sideways, so one tile per side suffices.
    for (x = 0; x < 8 && !(left & (0xFu << (4 * x))); ++x) {}
    bounds->left = -(s32)x;
    for (x = 0; x < 8 && !(right & (0xF0000000u >> (4 * x))); ++x) {}
    bounds->right = x;
    bounds->top = -top;
    bounds->bottom = MON_PIC_HEIGHT - 1 - bottom;
}

static void BuildMenuOam(struct IdleMotion *front, struct Sprite *frontSprite,
                         struct IdleMotion *back, struct Sprite *backSprite,
                         const struct MenuIdleBounds *bounds)
{
    struct IdleMotion *motions[] = {front, back};
    struct Sprite *sprites[] = {frontSprite, backSprite};
    s16 x[2], y[2];
    u32 i;

    for (i = 0; i < ARRAY_COUNT(sprites); ++i)
    {
        struct Sprite *sprite = sprites[i];
        struct IdleMotion *motion = motions[i];  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
        if (!motion || !sprite || (!motion->glowClock && motion->path == IDLE_STILL)
         || motion->path >= ARRAY_COUNT(sIdlePath)
         || !sprite->inUse || sprite->invisible || gPaletteFade.active || sprite->animPaused
         || !sprite->animEnded || sprite->animBeginning || sprite->callback != SpriteCallbackDummy)
        {
            StopIdleGlow(motion);  /* DARKRAI_PULSE IDLE_PLAYBACK */
            sprites[i] = NULL;
            continue;
        }
        UpdateIdleGlow(motion, sprite, i);
        x[i] = sprite->x2;
        y[i] = sprite->y2;
        ApplyIdleMotion(motion, sprite, i == 0, FALSE);  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
        if (bounds)
        {
            // Reserve room below a tall hovering mon so it can still rise.
            if (motion->path == IDLE_HOVER || motion->path == IDLE_U_SHAPE)
                sprite->y2 += max(0, 3 + bounds->top);
            sprite->x2 = min(bounds->right, max(bounds->left, sprite->x2));
            sprite->y2 = min(bounds->bottom, max(bounds->top, sprite->y2));
        }
    }
    BuildOamBuffer();
    for (i = 0; i < ARRAY_COUNT(sprites); ++i)
    {
        if (sprites[i])
        {
            sprites[i]->x2 = x[i];
            sprites[i]->y2 = y[i];
        }
    }
}

void BuildMenuMonOamBuffer(struct IdleMotion *front, struct Sprite *frontSprite,  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
                           struct IdleMotion *back, struct Sprite *backSprite)
{
    BuildMenuOam(front, frontSprite, back, backSprite, NULL);
}

void BuildBoxMonOamBuffer(struct IdleMotion *motion, struct Sprite *sprite, const struct MenuIdleBounds *bounds)
{
    BuildMenuOam(motion, sprite, NULL, NULL, bounds);
}

// Kleen | Each word holds one eight-pixel row of a 4bpp tile. Index
// zero is transparent. Measure the actual loaded artwork once, including
// female sheets, generated Unown glyphs and any idle-only replacement.
static u32 BackPicturePadding(const u32 *tiles)
{
    u32 gap, column;
    for (gap = 0; gap < MON_PIC_HEIGHT; ++gap)
    {
        u32 y = MON_PIC_HEIGHT - 1 - gap;
        const u32 *row = tiles + (y / 8) * MON_PIC_WIDTH + y % 8;
        for (column = 0; column < MON_PIC_WIDTH; column += 8)
            if (row[column])
                return gap;
    }
    return 0;
}

static void MeasureBattlerBack(u32 position, u32 species)
{
    struct BattlerIdle *idle = &gMonSpritesGfxPtr->idle[position];
    const struct IdleMotion *motion = &gMonSpritesGfxPtr->motion[position];
    const u32 *slot = gMonSpritesGfxPtr->sprites.ptr[position];
    u32 padding = 0, i;
    s32 minY = 0;
    u32 count = idle->enabled && !idle->motionOnly ? BATTLER_PIC_FRAMES : 1;

    // Pose and path clocks advance independently. A queued copy may
    // wait a tick, so allow the highest pose at the top of the path.
    for (i = 0; i < count; ++i)
    {
        const u8 *picture = IdleFrameData(idle, i, (const u8 *)(slot + i * IDLE_WORDS));
        u32 gap = BackPicturePadding((const u32 *)picture);
        if (gap > padding)
            padding = gap;
    }
    if (idle->enabled && motion->path != IDLE_STILL)
        for (i = 0; i < ARRAY_COUNT(sIdlePath[0]); ++i)
            if (sIdlePath[motion->path][i].y < minY)
                minY = sIdlePath[motion->path][i].y;

    idle->backPadding = min(MON_PIC_HEIGHT - 1, (s32)padding - minY);
    gMonSpritesGfxPtr->backSpecies[position / 2] = species;
}

// Kleen | The first opaque row of the message, action and move panels
// is tile row 14. The last visible row of a back should reach row 111
// even at its apex. Keep a single anchor throughout the entire cycle.
u32 GetBattlerBackMinY(u32 position, u32 species, u32 x)
{
    const struct IdleMotion *motion;
    s32 padding;
    if (!gMonSpritesGfxPtr || position >= MAX_BATTLERS_COUNT || (position & BIT_SIDE)
     || !species || gMonSpritesGfxPtr->backSpecies[position / 2] != species)
        return 0;

    padding = gMonSpritesGfxPtr->idle[position].backPadding;
    motion = &gMonSpritesGfxPtr->motion[position];
    if (StartsAtLeftTip(motion, position == B_POSITION_PLAYER_LEFT && x == MON_PIC_WIDTH / 2))
        padding += sIdlePath[motion->path][ARRAY_COUNT(sIdlePath[0]) / 4].y;
    // Kleen | Venomoth's wings end in a straight cut across all four
    // poses. Keep that cut one row behind the border at the top of its eight.
    if (species == SPECIES_VENOMOTH)
        ++padding;
    return 14 * 8 - MON_PIC_HEIGHT / 2 + padding;
}

// Kleen | A trainer, empty slot or substitute replaces the loaded back.
static void ClearBattlerIdle(u32 position)
{
    gMonSpritesGfxPtr->idle[position].enabled = FALSE;
    if (!(position & BIT_SIDE))
        gMonSpritesGfxPtr->backSpecies[position / 2] = SPECIES_NONE;
}

static void LoadBattlerIdle(u32 position, u32 species, u8 gender, u32 personality)  /* IDLE_PLAYBACK IDLE_ASSETS */
{
    struct BattlerIdle *idle = &gMonSpritesGfxPtr->idle[position];
    InitIdleMotion(&gMonSpritesGfxPtr->motion[position], species, (position & BIT_SIDE) == B_SIDE_OPPONENT, gender);  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
    InitMonIdle(idle, gMonSpritesGfxPtr->sprites.ptr[position], species, gender,
                (position & BIT_SIDE) == B_SIDE_OPPONENT, personality);
    if (!(position & BIT_SIDE))
        MeasureBattlerBack(position, species);
    if (idle->enabled)
        idle->delay = IdleStartDelay(idle, 9 + position * 4);
}

// Use controller IDs here. The idle clocks themselves are indexed by position.
static u32 GetPausedBattlerIdles(void)  /* IDLE_PLAYBACK */
{
    const u32 all = (1u << MAX_BATTLERS_COUNT) - 1;
    u32 i, paused = 0;

    if (gAnimScriptActive || gBattleSpritesDataPtr->animationData->introAnimActive)  /* ANIMATION_RESOURCES */
        return all;
    for (i = 0; i < gBattlersCount; ++i)
    {
        const struct BattleHealthboxInfo *box = &gBattleSpritesDataPtr->healthBoxesData[i];
        if (box->ballAnimActive || box->statusAnimActive || box->animFromTableActive || box->specialAnimActive)
            paused |= gBitTable[i];
        if (!(gBattleControllerExecFlags & gBitTable[i]))
            continue;
        switch (gBattleResources->bufferA[i][0])
        {
        case CONTROLLER_LOADMONSPRITE:
        case CONTROLLER_SWITCHINANIM:
        case CONTROLLER_RETURNMONTOBALL:
        case CONTROLLER_FAINTANIMATION:
        case CONTROLLER_STATUSANIMATION:
        case CONTROLLER_HITANIMATION:
            paused |= gBitTable[i];
            break;
        // These commands can take control of other battlers before the
        // animation script starts. Restore their resting poses together.
        case CONTROLLER_SUCCESSBALLTHROWANIM:
        case CONTROLLER_BALLTHROWANIM:
        case CONTROLLER_MOVEANIMATION:
        case CONTROLLER_INTROTRAINERBALLTHROW:
        case CONTROLLER_BATTLEANIMATION:
            return all;
        }
    }
    return paused;
}

// Kleen | Apply idle offsets only while constructing the display list.
// A move, a switch or a substitute must always see the script's real x2/y2.
// Recheck ownership after AnimateSprites, including accelerated battle ticks.
static struct Sprite *IdleBattlerSprite(u32 i, u32 position)  /* IDLE_PLAYBACK */
{
    struct Sprite *sprite;
    if (position >= MAX_BATTLERS_COUNT || !gMonSpritesGfxPtr->idle[position].enabled
     || gBattlerSpriteIds[i] >= MAX_SPRITES)
        return NULL;
    sprite = &gSprites[gBattlerSpriteIds[i]];
    if (!sprite->inUse || sprite->images != gMonSpritesGfxPtr->frameImages[position]
     || sprite->invisible || gBattleSpritesDataPtr->battlerData[i].behindSubstitute
     || (gAbsentBattlerFlags & gBitTable[i]) || !gBattleMons[i].hp
     || !sprite->animEnded || sprite->animBeginning)
        return NULL;
    // The alternate no-op remains after cancelling a doubles target.
    if (sprite->callback != SpriteCallbackDummy && sprite->callback != SpriteCallbackDummy_2)
        return NULL;
    return sprite;
}

void SpriteCB_EnemyShadow(struct Sprite *shadowSprite);

void BuildBattlerOamBuffer(void)
{
    struct { struct Sprite *sprite; s16 x, y; } saved[MAX_BATTLERS_COUNT * 2];
    u32 count = 0;
    if (gMonSpritesGfxPtr && gBattleSpritesDataPtr && gBattleResources
     && !gBattleOutcome && !gPaletteFade.active)
    {
        u32 i, paused = GetPausedBattlerIdles();  /* IDLE_PLAYBACK */
        for (i = 0; i < gBattlersCount; ++i)
        {
            u32 pos = GetBattlerPosition(i);
            struct IdleMotion *motion;  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
            struct Sprite *sprite;
            if (pos >= MAX_BATTLERS_COUNT)
                continue;
            motion = &gMonSpritesGfxPtr->motion[pos];
            if ((!motion->glowClock && motion->path == IDLE_STILL) || motion->path >= ARRAY_COUNT(sIdlePath))
                continue;
            sprite = IdleBattlerSprite(i, pos);
            if (!sprite || (paused & gBitTable[i]))
            {
                motion->phase = 0;
                StopIdleGlow(motion);  /* DARKRAI_PULSE IDLE_PLAYBACK */
                continue;
            }
            UpdateIdleGlow(motion, sprite, pos);
            if (motion->path == IDLE_STILL)
                continue;
            if (motion->followShadow)
            {
                u32 id = gBattleSpritesDataPtr->healthBoxesData[i].shadowSpriteId;
                if (id < MAX_SPRITES && gSprites[id].inUse && !gSprites[id].invisible
                 && gSprites[id].callback == SpriteCB_EnemyShadow && gSprites[id].data[0] == i)
                {
                    saved[count].sprite = &gSprites[id];
                    saved[count].x = gSprites[id].x2;
                    saved[count].y = gSprites[id].y2;
                    ++count;
                    gSprites[id].x2 += GetIdleShadowOffset(motion);  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
                }
            }
            saved[count].sprite = sprite;
            saved[count].x = sprite->x2;
            saved[count].y = sprite->y2;
            ++count;
            ApplyIdleMotion(motion, sprite, pos & BIT_SIDE, pos == B_POSITION_PLAYER_LEFT && sprite->x == MON_PIC_WIDTH / 2);
        }
    }
    BuildOamBuffer();
    while (count)
    {
        --count;
        saved[count].sprite->x2 = saved[count].x;
        saved[count].sprite->y2 = saved[count].y;
    }
}

// Kleen | Default physical slot order following rest. Forward loops
// override the holds. Back-and-forth cycles retrace the middle pictures.
// The two wing extremes need a shorter hold than a resting breath.
struct IdlePose { u8 frame, ticks; };  /* IDLE_PLAYBACK */

static const struct IdlePose sWingBeat[] = {{2, 7}, {1, 8}, {3, 7}, {0, 10}};
static const struct IdlePose sFrontBreath[] = {{2, 13}, {1, 16}, {3, 14}, {0, 21}};
static const struct IdlePose sBackBreath[] = {{1, 15}, {2, 18}, {3, 15}, {0, 24}};

static bool32 AdvanceMonIdle(struct BattlerIdle *idle, bool32 front, bool32 busy)  /* IDLE_PLAYBACK */
{
    const struct IdlePose *poses = idle->wingBeat ? sWingBeat : front ? sFrontBreath : sBackBreath;
    u32 count = idle->wingBeat ? ARRAY_COUNT(sWingBeat) : front ? ARRAY_COUNT(sFrontBreath) : ARRAY_COUNT(sBackBreath);

    // Kleen | Both menus and battles pass through here. A hovering
    // single pose must never queue a tile copy from another slot.
    if (idle->motionOnly)
        return FALSE;
    if (idle->delay > 1)
    {
        --idle->delay;
        return FALSE;
    }
    if (busy)
        return FALSE;
    if (idle->sequence)
    {
        // Logical poses are numbered 1..4. The front's second entry
        // picture is stored in slot 1, after the two intermediate poses.
        static const u8 frontSlots[] = {0, 2, 3, 1};
        const struct IdleStep *step;  /* IDLE_PLAYBACK */
        u32 next = idle->step + 1;
        if (next == idle->sequence->count)
            next = 0;
        idle->step = next;
        step = &idle->sequence->steps[next];
        idle->frame = front ? frontSlots[step->pose - 1] : step->pose - 1;
        idle->delay = step->frames;
        return TRUE;
    }
    if (idle->ticks)
    {
        // Front slot 1 is also the second entry pose. Slot 0 remains
        // the resting picture for every other consumer of the base art.
        static const u8 frontSweep[] = {2, 3, 1, 3, 2, 0};
        static const u8 backSweep[] = {1, 2, 3, 2, 1, 0};
        if (idle->flicker)
        {
            // Kleen | Alternate a pair four times before switching to the
            // other pair. Each step lasts the configured framesPerPose.
            static const u8 flamePairs[] = {0, 3, 0, 3, 0, 3, 0, 1, 2, 1, 2, 1, 2, 1, 2, 3};
            count = ARRAY_COUNT(flamePairs);
            idle->frame = poses[flamePairs[idle->step]].frame;  /* IDLE_PLAYBACK */
            idle->delay = idle->ticks;
        }
        else if (idle->sweep)
        {
            count = ARRAY_COUNT(frontSweep);
            idle->frame = front ? frontSweep[idle->step] : backSweep[idle->step];
            // Ease the direction change with a slightly longer endpoint.
            idle->delay = idle->ticks + ((idle->step == 2 || idle->step == 5) ? idle->ticks / 2 : 0);
        }
        else
        {
            idle->frame = poses[idle->step].frame;  /* IDLE_PLAYBACK */
            idle->delay = idle->ticks;
        }
    }
    else
    {
        idle->frame = poses[idle->step].frame;
        idle->delay = poses[idle->step].ticks;
    }
    if (++idle->step == count)
        idle->step = 0;
    return TRUE;
}

void UpdateMenuMonIdle(struct BattlerIdle *idle, struct Sprite *sprite, bool32 front, bool32 paused)  /* IDLE_PLAYBACK */
{
    if (!idle->enabled || !sprite->inUse || sprite->invisible || gPaletteFade.active  /* DARKRAI_PULSE */
     || sprite->images == NULL || sprite->callback != SpriteCallbackDummy
     || sprite->animBeginning || !sprite->animEnded || sprite->animPaused)
        return;

    if (paused)
    {
        idle->step = 0;
        idle->delay = IdleStartDelay(idle, front && !idle->wingBeat ? 13 : 9);  /* IDLE_PLAYBACK */
        if (!idle->frame)
            return;
        idle->frame = 0;
    }
    else if (!AdvanceMonIdle(idle, front, FALSE))
        return;

    // Summary has two descriptors even when its backing store fits four.
    // Copy directly from the verified four-pose block, preserving hFlip.
    RequestSpriteCopy(IdleFrameData(idle, idle->frame, sprite->images[0].data + idle->frame * MON_PIC_SIZE),  /* IDLE_PLAYBACK */
                      (u8 *)OBJ_VRAM0 + sprite->oam.tileNum * TILE_SIZE_4BPP, MON_PIC_SIZE);
}

void UpdateBattlerIdles(void)  /* IDLE_PLAYBACK */
{
    u32 i, paused;
    bool32 copied = FALSE;

    if (!gMonSpritesGfxPtr || !gBattleSpritesDataPtr || !gBattleResources
     || gBattleOutcome || gPaletteFade.active)
        return;

    paused = GetPausedBattlerIdles();
    for (i = 0; i < gBattlersCount; ++i)
    {
        u32 position = GetBattlerPosition(i);
        struct BattlerIdle *idle;  /* IDLE_PLAYBACK */
        struct Sprite *sprite;
        u32 frame;
        sprite = IdleBattlerSprite(i, position);
        if (!sprite)
            continue;
        idle = &gMonSpritesGfxPtr->idle[position];

        if (paused & gBitTable[i])
        {
            // Restore once on the way into a controller animation. A live
            // script owns the tiles outright, including temporary graphic swaps.
            idle->step = 0;
            idle->delay = IdleStartDelay(idle, 9 + position * 4);  /* IDLE_PLAYBACK */
            if (gAnimScriptActive || idle->frame == 0)  /* ANIMATION_RESOURCES */
                continue;
            frame = 0;
        }
        else
        {
            if (!AdvanceMonIdle(idle, GetBattlerSide(i) == B_SIDE_OPPONENT, copied))
                continue;
            frame = idle->frame;
            copied = TRUE;
        }
        // Only replace tile contents. Never restart the normal sprite animation
        // or modify OAM coordinates, palette, controller callbacks or RNG.
        RequestSpriteCopy(IdleFrameData(idle, frame, sprite->images[frame].data),  /* IDLE_PLAYBACK */
                          (u8 *)OBJ_VRAM0 + sprite->oam.tileNum * TILE_SIZE_4BPP, MON_PIC_SIZE);
        idle->frame = frame;
    }
}

#if TESTING
void TestLoadBattlerIdle(u32 position, u32 species, u8 gender)  /* IDLE_PLAYBACK IDLE_ASSETS */
{
    LoadBattlerIdle(position, species, gender, 0);
}
#endif

void BattleLoadMonSpriteGfx(struct Pokemon *mon, u32 battler)
{
    u32 monsPersonality, currentPersonality, species, paletteOffset, position;
    u8 gender;
    bool8 shiny;
    const void *lzPaletteData;
    struct Pokemon *illusionMon = GetIllusionMonPtr(battler);
    if (illusionMon != NULL)
        mon = illusionMon;

    position = GetBattlerPosition(battler);
    ClearBattlerIdle(position);
    if (GetMonData(mon, MON_DATA_IS_EGG, NULL) || GetMonData(mon, MON_DATA_SPECIES, NULL) == SPECIES_NONE) // Don't load GFX of egg pokemon.  [MON_DATA_ACCESS]
        return;

    monsPersonality = GetMonData(mon, MON_DATA_PERSONALITY, NULL);
    gender = GetMonGender(mon);
    shiny = IsMonShiny(mon);

    if (gBattleSpritesDataPtr->battlerData[battler].transformSpecies == SPECIES_NONE)
    {
        species = GetMonData(mon, MON_DATA_SPECIES, NULL);
        currentPersonality = monsPersonality;
    }
    else
    {
        species = gBattleSpritesDataPtr->battlerData[battler].transformSpecies;
        if (B_TRANSFORM_SHINY >= GEN_4)
        {
            currentPersonality = gTransformedPersonalities[battler];
            shiny = gTransformedShininess[battler];
        }
        else
        {
            currentPersonality = monsPersonality;
        }
    }

    if (GetBattlerSide(battler) == B_SIDE_OPPONENT)
    {
        HandleLoadSpecialPokePic(TRUE,
                                 gMonSpritesGfxPtr->sprites.ptr[position],
                                 species, currentPersonality, gender);
    }
    else
    {
        HandleLoadSpecialPokePic(FALSE,
                                 gMonSpritesGfxPtr->sprites.ptr[position],
                                 species, currentPersonality, gender);
    }

    LoadBattlerIdle(position, species, gender, currentPersonality);  /* IDLE_PLAYBACK IDLE_ASSETS */
    paletteOffset = OBJ_PLTT_ID(battler);

    if (gBattleSpritesDataPtr->battlerData[battler].transformSpecies == SPECIES_NONE)
        lzPaletteData = GetMonFrontSpritePal(mon);
    else
        lzPaletteData = GetMonSpritePalFromSpecies(species, GetMonGender(mon), shiny);

    LZDecompressWram(lzPaletteData, gDecompressionBuffer);
    LoadPalette(gDecompressionBuffer, paletteOffset, PLTT_SIZE_4BPP);
    LoadPalette(gDecompressionBuffer, BG_PLTT_ID(8) + BG_PLTT_ID(battler), PLTT_SIZE_4BPP);

    // transform's pink color
    if (gBattleSpritesDataPtr->battlerData[battler].transformSpecies != SPECIES_NONE)
    {
        BlendPalette(paletteOffset, 16, 6, RGB_WHITE);
        CpuCopy32(&gPlttBufferFaded[paletteOffset], &gPlttBufferUnfaded[paletteOffset], PLTT_SIZEOF(16));
    }

    // dynamax tint
    if (IsDynamaxed(battler))
    {
        BlendPalette(paletteOffset, 16, 4, RGB(31, 0, 12));
        CpuCopy32(gPlttBufferFaded + paletteOffset, gPlttBufferUnfaded + paletteOffset, 32);
    }

    // Terastallization's tint
    if (IsTerastallized(battler))
    {
        BlendPalette(paletteOffset, 16, 8, GetTeraTypeRGB(GetBattlerTeraType(battler)));
        CpuCopy32(gPlttBufferFaded + paletteOffset, gPlttBufferUnfaded + paletteOffset, PLTT_SIZEOF(16));
    }
}

void BattleGfxSfxDummy2(u16 species)
{
}

void DecompressTrainerFrontPic(u16 frontPicId, u8 battler)
{
    u8 position = GetBattlerPosition(battler);
    ClearBattlerIdle(position);
    DecompressPicFromTable(&gTrainerFrontPicTable[frontPicId],
                           gMonSpritesGfxPtr->sprites.ptr[position]);
    LoadCompressedSpritePalette(&gTrainerFrontPicPaletteTable[frontPicId]);
}

void DecompressTrainerBackPic(u16 backPicId, u8 battler)
{
    u8 position = GetBattlerPosition(battler);
    ClearBattlerIdle(position);
    DecompressPicFromTable(&gTrainerBackPicTable[backPicId],
                           gMonSpritesGfxPtr->sprites.ptr[position]);
    LoadCompressedPalette(gTrainerBackPicPaletteTable[backPicId].data,
                          OBJ_PLTT_ID(battler), PLTT_SIZE_4BPP);
}

void FreeTrainerFrontPicPalette(u16 frontPicId)
{
    FreeSpritePaletteByTag(gTrainerFrontPicPaletteTable[frontPicId].tag);
}

// Unused.
void BattleLoadAllHealthBoxesGfxAtOnce(void)
{
    u8 numberOfBattlers = 0;
    u8 i;

    LoadSpritePalette(&sSpritePalettes_HealthBoxHealthBar[0]);
    LoadSpritePalette(&sSpritePalettes_HealthBoxHealthBar[1]);
    if (!IsDoubleBattle())
    {
        LoadCompressedSpriteSheet(&sSpriteSheet_SinglesPlayerHealthbox);
        LoadCompressedSpriteSheet(&sSpriteSheet_SinglesOpponentHealthbox);
        numberOfBattlers = 2;
    }
    else
    {
        LoadCompressedSpriteSheet(&sSpriteSheets_DoublesPlayerHealthbox[0]);
        LoadCompressedSpriteSheet(&sSpriteSheets_DoublesPlayerHealthbox[1]);
        LoadCompressedSpriteSheet(&sSpriteSheets_DoublesOpponentHealthbox[0]);
        LoadCompressedSpriteSheet(&sSpriteSheets_DoublesOpponentHealthbox[1]);
        numberOfBattlers = MAX_BATTLERS_COUNT;
    }
    for (i = 0; i < numberOfBattlers; i++)
        LoadCompressedSpriteSheet(&sSpriteSheets_HealthBar[GetBattlerPosition(i)]);
}

bool8 BattleLoadAllHealthBoxesGfx(u8 state)
{
    bool8 retVal = FALSE;

    if (state != 0)
    {
        if (state == 1)
        {
            LoadSpritePalette(&sSpritePalettes_HealthBoxHealthBar[0]);
            LoadSpritePalette(&sSpritePalettes_HealthBoxHealthBar[1]);
            MegaIndicator_LoadSpritesGfx();
            TeraIndicator_LoadSpriteGfx();
        }
        else if (!IsDoubleBattle())
        {
            if (state == 2)
            {
                if (gBattleTypeFlags & BATTLE_TYPE_SAFARI)
                    LoadCompressedSpriteSheet(&sSpriteSheet_SafariHealthbox);
                else
                    LoadCompressedSpriteSheet(&sSpriteSheet_SinglesPlayerHealthbox);
            }
            else if (state == 3)
                LoadCompressedSpriteSheet(&sSpriteSheet_SinglesOpponentHealthbox);
            else if (state == 4)
                LoadCompressedSpriteSheet(&sSpriteSheets_HealthBar[GetBattlerPosition(0)]);
            else if (state == 5)
                LoadCompressedSpriteSheet(&sSpriteSheets_HealthBar[GetBattlerPosition(1)]);
            else
                retVal = TRUE;
        }
        else
        {
            if (state == 2)
            {
                if (WhichBattleCoords(0))
                    LoadCompressedSpriteSheet(&sSpriteSheets_DoublesPlayerHealthbox[0]);
                else
                    LoadCompressedSpriteSheet(&sSpriteSheet_SinglesPlayerHealthbox);
            }
            else if (state == 3)
                LoadCompressedSpriteSheet(&sSpriteSheets_DoublesPlayerHealthbox[1]);
            else if (state == 4)
                LoadCompressedSpriteSheet(&sSpriteSheets_DoublesOpponentHealthbox[0]);
            else if (state == 5)
                LoadCompressedSpriteSheet(&sSpriteSheets_DoublesOpponentHealthbox[1]);
            else if (state == 6)
                LoadCompressedSpriteSheet(&sSpriteSheets_HealthBar[GetBattlerPosition(0)]);
            else if (state == 7)
                LoadCompressedSpriteSheet(&sSpriteSheets_HealthBar[GetBattlerPosition(1)]);
            else if (state == 8)
                LoadCompressedSpriteSheet(&sSpriteSheets_HealthBar[GetBattlerPosition(2)]);
            else if (state == 9)
                LoadCompressedSpriteSheet(&sSpriteSheets_HealthBar[GetBattlerPosition(3)]);
            else
                retVal = TRUE;
        }
    }

    return retVal;
}

void LoadBattleBarGfx(u8 unused)
{
    LZDecompressWram(gBattleInterfaceGfx_BattleBar, gMonSpritesGfxPtr->barFontGfx);
}

bool8 BattleInitAllSprites(u8 *state1, u8 *battler)
{
    bool8 retVal = FALSE;

    switch (*state1)
    {
    case 0:
        ClearSpritesBattlerHealthboxAnimData();
        (*state1)++;
        break;
    case 1:
        if (!BattleLoadAllHealthBoxesGfx(*battler))
        {
            (*battler)++;
        }
        else
        {
            *battler = 0;
            (*state1)++;
        }
        break;
    case 2:
        (*state1)++;
        break;
    case 3:
        if ((gBattleTypeFlags & BATTLE_TYPE_SAFARI) && *battler == 0)
            gHealthboxSpriteIds[*battler] = CreateSafariPlayerHealthboxSprites();
        else
            gHealthboxSpriteIds[*battler] = CreateBattlerHealthboxSprites(*battler);

        (*battler)++;
        if (*battler == gBattlersCount)
        {
            *battler = 0;
            (*state1)++;
        }
        break;
    case 4:
        InitBattlerHealthboxCoords(*battler);
        if (GetBattlerPosition(*battler) <= B_POSITION_OPPONENT_LEFT)
            DummyBattleInterfaceFunc(gHealthboxSpriteIds[*battler], FALSE);
        else
            DummyBattleInterfaceFunc(gHealthboxSpriteIds[*battler], TRUE);

        (*battler)++;
        if (*battler == gBattlersCount)
        {
            *battler = 0;
            (*state1)++;
        }
        break;
    case 5:
        if (GetBattlerSide(*battler) == B_SIDE_PLAYER)
        {
            if (!(gBattleTypeFlags & BATTLE_TYPE_SAFARI))
                UpdateHealthboxAttribute(gHealthboxSpriteIds[*battler], &gPlayerParty[gBattlerPartyIndexes[*battler]], HEALTHBOX_ALL);
        }
        else
        {
            UpdateHealthboxAttribute(gHealthboxSpriteIds[*battler], &gEnemyParty[gBattlerPartyIndexes[*battler]], HEALTHBOX_ALL);
        }
        SetHealthboxSpriteInvisible(gHealthboxSpriteIds[*battler]);
        (*battler)++;
        if (*battler == gBattlersCount)
        {
            *battler = 0;
            (*state1)++;
        }
        break;
    case 6:
        LoadAndCreateEnemyShadowSprites();
        BufferBattlePartyCurrentOrder();
        retVal = TRUE;
        break;
    }

    return retVal;
}

void ClearSpritesHealthboxAnimData(void)
{
    memset(gBattleSpritesDataPtr->healthBoxesData, 0, sizeof(struct BattleHealthboxInfo) * MAX_BATTLERS_COUNT);
    memset(gBattleSpritesDataPtr->animationData, 0, sizeof(struct BattleAnimationInfo));
}

static void ClearSpritesBattlerHealthboxAnimData(void)
{
    ClearSpritesHealthboxAnimData();
    memset(gBattleSpritesDataPtr->battlerData, 0, sizeof(struct BattleSpriteInfo) * MAX_BATTLERS_COUNT);
}

void CopyAllBattleSpritesInvisibilities(void)
{
    s32 i;

    for (i = 0; i < gBattlersCount; i++)
        gBattleSpritesDataPtr->battlerData[i].invisible = gSprites[gBattlerSpriteIds[i]].invisible;
}

void CopyBattleSpriteInvisibility(u8 battler)
{
    gBattleSpritesDataPtr->battlerData[battler].invisible = gSprites[gBattlerSpriteIds[battler]].invisible;
}

// A form change belongs to its user. Only Transform copies another
// battler's appearance under the modern rule. In doubles the target can
// occupy any party slot, even on our own side. Never mirror the user's
// party index across teams to find the source of the shiny flag.
struct Pokemon *GetFormChangeAppearanceMon(u8 user, u8 target, bool8 copyTarget)  /* TRANSFORMATION_GRAPHICS */
{
    if (B_TRANSFORM_SHINY >= GEN_4 && copyTarget)
        return GetBattlerPartyData(target);
    return GetBattlerPartyData(user);
}

void HandleSpeciesGfxDataChange(u8 battlerAtk, u8 battlerDef, bool32 megaEvo, bool8 trackEnemyPersonality)
{
    u32 position, paletteOffset, targetSpecies;
    const void *lzPaletteData, *src;
    void *dst;
    struct Pokemon *appearance = NULL;
    bool8 isShiny;
    u8 gender;

    if (IsContest())
    {
        position = B_POSITION_PLAYER_LEFT;
        targetSpecies = gContestResources->moveAnim->targetSpecies;
        isShiny = FALSE;
        gender = 0; // TODO - Fix

        HandleLoadSpecialPokePic(FALSE,
                                 gMonSpritesGfxPtr->sprites.ptr[position],
                                 targetSpecies,
                                 gContestResources->moveAnim->targetPersonality, gender);
    }
    else
    {
        position = GetBattlerPosition(battlerAtk);
        // Mega, Primal and the other self swaps must use the evolving  [TRANSFORMATION_GRAPHICS]
        // battler even if an old attack target is still selected.
        targetSpecies = GetMonData(GetBattlerPartyData(megaEvo ? battlerAtk : battlerDef), MON_DATA_SPECIES, NULL);  /* MON_DATA_ACCESS */
        appearance = GetFormChangeAppearanceMon(battlerAtk, battlerDef, !megaEvo && trackEnemyPersonality);
        isShiny = IsMonShiny(appearance);
        gender = GetMonGender(appearance);
        HandleLoadSpecialPokePic(GetBattlerSide(battlerAtk) == B_SIDE_OPPONENT,
                                 gMonSpritesGfxPtr->sprites.ptr[position],
                                 targetSpecies,
                                 megaEvo ? appearance->box.personality : gTransformedPersonalities[battlerAtk], gender);
        LoadBattlerIdle(position, targetSpecies, gender,  /* IDLE_PLAYBACK IDLE_ASSETS */
                        megaEvo ? appearance->box.personality : gTransformedPersonalities[battlerAtk]);
    }
    src = gMonSpritesGfxPtr->sprites.ptr[position];
    dst = (void *)(OBJ_VRAM0 + gSprites[gBattlerSpriteIds[battlerAtk]].oam.tileNum * 32);
    DmaCopy32(3, src, dst, MON_PIC_SIZE);
    paletteOffset = OBJ_PLTT_ID(battlerAtk);
    // Keep an individual Unique's tint attached to the same Pokémon  [TRANSFORMATION_GRAPHICS]
    // whose shiny state and gender supplied this sprite.
    if (appearance)
        lzPaletteData = GetIndividualMonPalette(&appearance->box, targetSpecies, gender, isShiny);  /* UNIQUE_COLORS */
    else
        lzPaletteData = GetMonSpritePalFromSpecies(targetSpecies, gender, isShiny);
    LZDecompressWram(lzPaletteData, gDecompressionBuffer);
    LoadPalette(gDecompressionBuffer, paletteOffset, PLTT_SIZE_4BPP);

    if (!megaEvo)
    {
        BlendPalette(paletteOffset, 16, 6, RGB_WHITE);
        CpuCopy32(&gPlttBufferFaded[paletteOffset], &gPlttBufferUnfaded[paletteOffset], PLTT_SIZEOF(16));
        if (!IsContest())
        {
            gBattleSpritesDataPtr->battlerData[battlerAtk].transformSpecies = targetSpecies;
        }
    }

    gSprites[gBattlerSpriteIds[battlerAtk]].y = GetBattlerSpriteDefault_Y(battlerAtk);
    StartSpriteAnim(&gSprites[gBattlerSpriteIds[battlerAtk]], 0);
}

void BattleLoadSubstituteOrMonSpriteGfx(u8 battler, bool8 loadMonSprite)
{
    s32 i, position, palOffset;

    if (!loadMonSprite)
    {

        if (IsContest())
            position = B_POSITION_PLAYER_LEFT;
        else
            position = GetBattlerPosition(battler);

        ClearBattlerIdle(position);
        if (IsContest())
            LZDecompressVram(gBattleAnimSpriteGfx_SubstituteBack, gMonSpritesGfxPtr->sprites.ptr[position]);
        else if (GetBattlerSide(battler) != B_SIDE_PLAYER)
            LZDecompressVram(gBattleAnimSpriteGfx_Substitute, gMonSpritesGfxPtr->sprites.ptr[position]);
        else
            LZDecompressVram(gBattleAnimSpriteGfx_SubstituteBack, gMonSpritesGfxPtr->sprites.ptr[position]);

        for (i = 1; i < BATTLER_PIC_FRAMES; i++)
        {
            Dma3CopyLarge32_(gMonSpritesGfxPtr->sprites.ptr[position], &gMonSpritesGfxPtr->sprites.byte[position][MON_PIC_SIZE * i], MON_PIC_SIZE);
        }

        palOffset = OBJ_PLTT_ID(battler);
        LoadCompressedPalette(gBattleAnimSpritePal_Substitute, palOffset, PLTT_SIZE_4BPP);
    }
    else
    {
        if (!IsContest())
            BattleLoadMonSpriteGfx(&GetBattlerParty(battler)[gBattlerPartyIndexes[battler]], battler);
    }
}

void LoadBattleMonGfxAndAnimate(u8 battler, bool8 loadMonSprite, u8 spriteId)
{
    BattleLoadSubstituteOrMonSpriteGfx(battler, loadMonSprite);
    StartSpriteAnim(&gSprites[spriteId], 0);

    if (!loadMonSprite)
        gSprites[spriteId].y = GetSubstituteSpriteDefault_Y(battler);
    else
        gSprites[spriteId].y = GetBattlerSpriteDefault_Y(battler);
}

void TrySetBehindSubstituteSpriteBit(u8 battler, u16 move)
{
    if (move == MOVE_SUBSTITUTE || move == MOVE_SHED_TAIL)
        gBattleSpritesDataPtr->battlerData[battler].behindSubstitute = 1;
}

void ClearBehindSubstituteBit(u8 battler)
{
    gBattleSpritesDataPtr->battlerData[battler].behindSubstitute = 0;
}

#define tDelayTimer data[0]

static void Task_StopLowHpSongAfterLoops(u8 taskId)
{
    if(gMain.nativeSpeedUpActive)
        return;

    if(gTasks[taskId].tDelayTimer >= 95)
    {
        m4aSongNumStop(SE_LOW_HEALTH);
        DestroyTask(taskId);
    }
    else
    {
        gTasks[taskId].tDelayTimer++;
    }
}

void HandleLowHpMusicChange(struct Pokemon *mon, u8 battler)
{
    u16 hp = GetMonData(mon, MON_DATA_HP, NULL);  /* MON_DATA_ACCESS */
    u16 maxHP = GetMonData(mon, MON_DATA_MAX_HP, NULL);

    if (GetHPBarLevel(hp, maxHP) == HP_BAR_RED)
    {
        if (!gBattleSpritesDataPtr->battlerData[battler].lowHpSongHeard)
        {
            if (!gBattleSpritesDataPtr->battlerData[battler].lowHpSong)
            {

                if (!gBattleSpritesDataPtr->battlerData[BATTLE_PARTNER(battler)].lowHpSong)
                {
                    // Stop health beeping after a few beeps
                    if(gSaveBlockPlayerPtr->optionsLowHealthBeep == OPTIONS_HEALTH_BEEP_3_BEEPS)  /* FOUR_SAVE_BLOCKS */
                    {
                        u8 taskId = FindTaskIdByFunc(Task_StopLowHpSongAfterLoops);
                        if(taskId != TASK_NONE)
                        {
                            // Reset music
                            gTasks[taskId].tDelayTimer = 0;
                            m4aSongNumStop(SE_LOW_HEALTH);
                        }
                        else
                        {
                            CreateTask(Task_StopLowHpSongAfterLoops, 10);
                        }

                        PlaySE(SE_LOW_HEALTH);
                    }
                    else if(gSaveBlockPlayerPtr->optionsLowHealthBeep == OPTIONS_HEALTH_BEEP_OFF)
                    {
                        // do nothing
                    }
                    else // OPTIONS_HEALTH_BEEP_LOOPING
                    {
                        // Default loop forever
                        PlaySE(SE_LOW_HEALTH);
                    }
                }
                gBattleSpritesDataPtr->battlerData[battler].lowHpSong = 1;
            }
            gBattleSpritesDataPtr->battlerData[battler].lowHpSongHeard = 1;
        }
        // RogueNote: Old approach to stop health
        //else
        //{
        //    if (!IsDoubleBattle())
        //    {
        //        m4aSongNumStop(SE_LOW_HEALTH);
        //        return;
        //    }
        //    if (IsDoubleBattle() && !gBattleSpritesDataPtr->battlerData[battlerId ^ BIT_FLANK].lowHpSong)
        //    {
        //        m4aSongNumStop(SE_LOW_HEALTH);
        //        return;
        //    }
        //}
    }
    else
    {
        gBattleSpritesDataPtr->battlerData[battler].lowHpSong = 0;
        gBattleSpritesDataPtr->battlerData[battler].lowHpSongHeard = 0;

        if (!IsDoubleBattle())
        {
            m4aSongNumStop(SE_LOW_HEALTH);
            return;
        }
        if (IsDoubleBattle() && !gBattleSpritesDataPtr->battlerData[BATTLE_PARTNER(battler)].lowHpSong)
        {
            m4aSongNumStop(SE_LOW_HEALTH);
            return;
        }
    }
}

#undef tDelayTimer

void BattleStopLowHpSound(void)
{
    u8 playerBattler = GetBattlerAtPosition(B_POSITION_PLAYER_LEFT);

    gBattleSpritesDataPtr->battlerData[playerBattler].lowHpSong = 0;
    gBattleSpritesDataPtr->battlerData[playerBattler].lowHpSongHeard = 0;
    if (IsDoubleBattle())
    {
        gBattleSpritesDataPtr->battlerData[BATTLE_PARTNER(playerBattler)].lowHpSong = 0;
        gBattleSpritesDataPtr->battlerData[BATTLE_PARTNER(playerBattler)].lowHpSongHeard = 0;
    }

    m4aSongNumStop(SE_LOW_HEALTH);
}

u8 GetMonHPBarLevel(struct Pokemon *mon)
{
    u16 hp = GetMonData(mon, MON_DATA_HP, NULL);  /* MON_DATA_ACCESS */
    u16 maxHP = GetMonData(mon, MON_DATA_MAX_HP, NULL);

    return GetHPBarLevel(hp, maxHP);
}

void HandleBattleLowHpMusicChange(void)
{
    if (gMain.inBattle)
    {
        u8 playerBattler1 = GetBattlerAtPosition(B_POSITION_PLAYER_LEFT);
        u8 playerBattler2 = GetBattlerAtPosition(B_POSITION_PLAYER_RIGHT);
        u8 battler1PartyId = GetPartyIdFromBattlePartyId(gBattlerPartyIndexes[playerBattler1]);
        u8 battler2PartyId = GetPartyIdFromBattlePartyId(gBattlerPartyIndexes[playerBattler2]);

        if (GetMonData(&gPlayerParty[battler1PartyId], MON_DATA_HP, NULL) != 0)
            HandleLowHpMusicChange(&gPlayerParty[battler1PartyId], playerBattler1);
        if (IsDoubleBattle() && GetMonData(&gPlayerParty[battler2PartyId], MON_DATA_HP, NULL) != 0)
            HandleLowHpMusicChange(&gPlayerParty[battler2PartyId], playerBattler2);
    }
}

void SetBattlerSpriteAffineMode(u8 affineMode)
{
    s32 i;

    for (i = 0; i < gBattlersCount; i++)
    {
        if (IsBattlerSpritePresent(i))
        {
            gSprites[gBattlerSpriteIds[i]].oam.affineMode = affineMode;
            if (affineMode == ST_OAM_AFFINE_OFF)
            {
                gBattleSpritesDataPtr->healthBoxesData[i].matrixNum = gSprites[gBattlerSpriteIds[i]].oam.matrixNum;
                gSprites[gBattlerSpriteIds[i]].oam.matrixNum = 0;
            }
            else
            {
                gSprites[gBattlerSpriteIds[i]].oam.matrixNum = gBattleSpritesDataPtr->healthBoxesData[i].matrixNum;
            }
        }
    }
}

#define tBattlerId data[0]

void LoadAndCreateEnemyShadowSprites(void)
{
    u8 battler;

    LoadCompressedSpriteSheet(&gSpriteSheet_EnemyShadow);

    battler = GetBattlerAtPosition(B_POSITION_OPPONENT_LEFT);
    gBattleSpritesDataPtr->healthBoxesData[battler].shadowSpriteId = CreateSprite(&gSpriteTemplate_EnemyShadow,
                                                                                    GetBattlerSpriteCoord(battler, BATTLER_COORD_X),
                                                                                    GetBattlerSpriteCoord(battler, BATTLER_COORD_Y) + 29,
                                                                                    0xC8);
    gSprites[gBattleSpritesDataPtr->healthBoxesData[battler].shadowSpriteId].data[0] = battler;

    if (IsDoubleBattle())
    {
        battler = GetBattlerAtPosition(B_POSITION_OPPONENT_RIGHT);
        gBattleSpritesDataPtr->healthBoxesData[battler].shadowSpriteId = CreateSprite(&gSpriteTemplate_EnemyShadow,
                                                                                        GetBattlerSpriteCoord(battler, BATTLER_COORD_X),
                                                                                        GetBattlerSpriteCoord(battler, BATTLER_COORD_Y) + 29,
                                                                                        0xC8);
        gSprites[gBattleSpritesDataPtr->healthBoxesData[battler].shadowSpriteId].data[0] = battler;
    }
}

void SpriteCB_EnemyShadow(struct Sprite *shadowSprite)
{
    bool8 invisible = FALSE;
    u8 battler = shadowSprite->tBattlerId;
    struct Sprite *battlerSprite = &gSprites[gBattlerSpriteIds[battler]];
    u16 transformSpecies = SanitizeSpeciesId(gBattleSpritesDataPtr->battlerData[battler].transformSpecies);

    if (!battlerSprite->inUse || !IsBattlerSpritePresent(battler))
    {
        shadowSprite->callback = SpriteCB_SetInvisible;
        return;
    }
    if (gAnimScriptActive || battlerSprite->invisible)
        invisible = TRUE;
    else if (transformSpecies != SPECIES_NONE && gSpeciesInfo[transformSpecies].enemyMonElevation == 0)
        invisible = TRUE;

    if (gBattleSpritesDataPtr->battlerData[battler].behindSubstitute)
        invisible = TRUE;

    shadowSprite->x = battlerSprite->x;
    shadowSprite->x2 = battlerSprite->x2;
    shadowSprite->invisible = invisible;
}

#undef tBattlerId

void SpriteCB_SetInvisible(struct Sprite *sprite)
{
    sprite->invisible = TRUE;
}

void SetBattlerShadowSpriteCallback(u8 battler, u16 species)
{
    // The player's shadow is never seen.
    if (GetBattlerSide(battler) == B_SIDE_PLAYER || gBattleScripting.monCaught)
        return;

    if (gBattleSpritesDataPtr->battlerData[battler].transformSpecies != SPECIES_NONE)
        species = gBattleSpritesDataPtr->battlerData[battler].transformSpecies;

    gSprites[gBattleSpritesDataPtr->healthBoxesData[battler].shadowSpriteId].y2
        = GetHoverGroundOffset(GetBattlerPosition(battler) == B_POSITION_OPPONENT_RIGHT && IsDoubleBattle(), species)
        + GetHoverShadowDrop(species);
    if (gSpeciesInfo[SanitizeSpeciesId(species)].enemyMonElevation != 0)
        gSprites[gBattleSpritesDataPtr->healthBoxesData[battler].shadowSpriteId].callback = SpriteCB_EnemyShadow;
    else
        gSprites[gBattleSpritesDataPtr->healthBoxesData[battler].shadowSpriteId].callback = SpriteCB_SetInvisible;
}

void HideBattlerShadowSprite(u8 battler)
{
    gSprites[gBattleSpritesDataPtr->healthBoxesData[battler].shadowSpriteId].callback = SpriteCB_SetInvisible;
}

// Color the background tiles surrounding the action selection and move windows
void FillAroundBattleWindows(void)
{
    u16 *vramPtr = (u16 *)(VRAM + 0x240);
    s32 i;
    s32 j;

    for (i = 0; i < 9; i++)
    {
        for (j = 0; j < 16; j++)
        {
            if (!(*vramPtr & 0xF000))
                *vramPtr |= 0xF000;
            if (!(*vramPtr & 0x0F00))
                *vramPtr |= 0x0F00;
            if (!(*vramPtr & 0x00F0))
                *vramPtr |= 0x00F0;
            if (!(*vramPtr & 0x000F))
                *vramPtr |= 0x000F;
            vramPtr++;
        }
    }
}

void ClearTemporarySpeciesSpriteData(u8 battler, bool8 dontClearSubstitute)
{
    gBattleSpritesDataPtr->battlerData[battler].transformSpecies = SPECIES_NONE;
    if (!dontClearSubstitute)
        ClearBehindSubstituteBit(battler);
}

void AllocateMonSpritesGfx(void)
{
    u8 i = 0, j;

    gMonSpritesGfxPtr = NULL;
    gMonSpritesGfxPtr = AllocZeroed(sizeof(*gMonSpritesGfxPtr));
    gMonSpritesGfxPtr->firstDecompressed = AllocZeroed(MON_PIC_SIZE * BATTLER_PIC_FRAMES * MAX_BATTLERS_COUNT);

    for (i = 0; i < MAX_BATTLERS_COUNT; i++)
    {
        gMonSpritesGfxPtr->sprites.ptr[i] = gMonSpritesGfxPtr->firstDecompressed + (i * MON_PIC_SIZE * BATTLER_PIC_FRAMES);
        *(gMonSpritesGfxPtr->templates + i) = gBattlerSpriteTemplates[i];

        for (j = 0; j < BATTLER_PIC_FRAMES; j++)
        {
            if (gMonSpritesGfxPtr->sprites.ptr[i])
            {
                gMonSpritesGfxPtr->frameImages[i][j].data = gMonSpritesGfxPtr->sprites.ptr[i] + (j * MON_PIC_SIZE);
                gMonSpritesGfxPtr->frameImages[i][j].size = MON_PIC_SIZE;
            }
        }

        gMonSpritesGfxPtr->templates[i].images = gMonSpritesGfxPtr->frameImages[i];
    }

    gMonSpritesGfxPtr->barFontGfx = AllocZeroed(0x1000);
}

void FreeMonSpritesGfx(void)
{
    if (gMonSpritesGfxPtr == NULL)
        return;

    TRY_FREE_AND_SET_NULL(gMonSpritesGfxPtr->buffer);
    FREE_AND_SET_NULL(gMonSpritesGfxPtr->barFontGfx);
    FREE_AND_SET_NULL(gMonSpritesGfxPtr->firstDecompressed);
    gMonSpritesGfxPtr->sprites.ptr[B_POSITION_PLAYER_LEFT] = NULL;
    gMonSpritesGfxPtr->sprites.ptr[B_POSITION_OPPONENT_LEFT] = NULL;
    gMonSpritesGfxPtr->sprites.ptr[B_POSITION_PLAYER_RIGHT] = NULL;
    gMonSpritesGfxPtr->sprites.ptr[B_POSITION_OPPONENT_RIGHT] = NULL;
    FREE_AND_SET_NULL(gMonSpritesGfxPtr);
}

bool32 ShouldPlayNormalMonCry(struct Pokemon *mon)
{
    s16 hp, maxHP;
    s32 barLevel;

    if (GetMonData(mon, MON_DATA_STATUS, NULL) & (STATUS1_ANY | STATUS1_TOXIC_COUNTER))  /* MON_DATA_ACCESS */
        return FALSE;

    hp = GetMonData(mon, MON_DATA_HP, NULL);
    maxHP = GetMonData(mon, MON_DATA_MAX_HP, NULL);

    barLevel = GetHPBarLevel(hp, maxHP);
    if (barLevel <= HP_BAR_YELLOW)
        return FALSE;

    return TRUE;
}
