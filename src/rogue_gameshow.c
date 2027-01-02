#include "global.h"
#include "characters.h"
#include "constants/item.h"
#include "easy_chat.h"
#include "event_data.h"
#include "event_object_movement.h"
#include "battle_tweaks.h"
#include "pokemon.h"
#include "item.h"
#include "random.h"
#include "script_menu.h"
#include "string_util.h"

#include "rogue_baked.h"
#include "rogue_controller.h"
#include "rogue_gameshow.h"
#include "rogue_pokedex.h"
#include "rogue_query.h"

// Kleen | These local IDs and terminal states are shared with the
// Rogue_Encounter_GameShow map and scripts. Reward index zero is item 0.
#define FIRST_PRIZE_LOCAL_ID        9
#define STOP_ROUND_COUNTER          99
#define FAIL_ROUND_COUNTER          100

#define VAR_CURRENT_ROUND           VAR_TEMP_0
#define VAR_CURRENT_REWARD_COUNTER  VAR_TEMP_2
#define VAR_CURRENT_REWARD_ITEM     VAR_TEMP_3
#define VAR_CURRENT_REWARD_COUNT    VAR_TEMP_4
#define VAR_PRIZES_PER_ROUND        VAR_TEMP_6

#define VAR_TRIVIA_ANSWER           VAR_TEMP_A

// Specials
//
void GameShow_RestartGameShow()
{
    struct RogueGameShow* gameShow = Rogue_GetGameShow();
    memset(gameShow, 0, sizeof(*gameShow));

    VarSet(VAR_CURRENT_ROUND, 1);
    VarSet(VAR_CURRENT_REWARD_COUNTER, 0);

    // Reset default answer
    gSaveBlockWorldPtr->rogueWords.gameShow[0] = 0;  /* FOUR_SAVE_BLOCKS */
}

static void BeginGameshowSpeciesQuery()
{
    RogueMonQuery_Begin();
    RogueMonQuery_IsSpeciesActive();
    RogueMonQuery_IsBaseSpeciesInCurrentDex(QUERY_FUNC_INCLUDE);
    //RogueMonQuery_IsSeenInPokedex(QUERY_FUNC_INCLUDE);
}

void GameShow_SelectRandomSpecies()
{
    struct RogueGameShow* gameShow = Rogue_GetGameShow();

    BeginGameshowSpeciesQuery();
    // A custom dex with no enabled base species must never attempt a
    // random selection from an empty set. Give it one valid prompt.
    gameShow->recentSpecies = RogueMiscQuery_AnyActiveElements()
        ? RogueMiscQuery_SelectRandomElement(Random()) : SPECIES_PIKACHU;
    RogueMonQuery_End();
}

u16 GameShow_BufferSpecies()
{
    struct RogueGameShow* gameShow = Rogue_GetGameShow();
    return gameShow->recentSpecies;
}

void GameShow_CheckResultMatchesSpecies()
{
    struct RogueGameShow* gameShow = Rogue_GetGameShow();
    gSpecialVar_Result = gSpecialVar_Result == gameShow->recentSpecies;
}

void GameShow_AppendSpeciesMultichoiceOptions(void)
{
    // Kleen | Reserve one answer before drawing distractors. Small dexes
    // could run out of options exactly at the chosen answer index, leaving
    // the correct answer off the list. Never exceed the last round's size.
    u16 choices[3 + GAME_SHOW_PRIZE_COUNT];
    u16 round = VarGet(VAR_CURRENT_ROUND);
    u16 answer = Rogue_GetGameShow()->recentSpecies;
    u32 count = 1, i, correct;

    if (answer == SPECIES_NONE || answer >= NUM_SPECIES)
        answer = SPECIES_PIKACHU;
    choices[0] = answer;
    BeginGameshowSpeciesQuery();
    RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, answer);

    while (count < 3 + min(round, GAME_SHOW_PRIZE_COUNT) && RogueMiscQuery_AnyActiveElements())
    {
        u16 species = RogueMiscQuery_SelectRandomElement(Random());
        // Remove the candidate even on rejection. Similar forms can share
        // a displayed name or a cry, and a retry must always make progress.
        RogueMiscQuery_EditElement(QUERY_FUNC_EXCLUDE, species);
        if (GetCryIdBySpecies(species) == GetCryIdBySpecies(answer))
            continue;
        for (i = 0; i < count; ++i)
            if (StringCompare(RoguePokedex_GetSpeciesName(choices[i]), RoguePokedex_GetSpeciesName(species)) == 0)
                break;
        if (i == count)
            choices[count++] = species;
    }
    RogueMonQuery_End();

    correct = Random() % count;
    choices[0] = choices[correct];
    choices[correct] = answer;
    for (i = 0; i < count; ++i)
        ScriptMenu_ScrollingMultichoiceDynamicAppendOption(RoguePokedex_GetSpeciesName(choices[i]), i == correct);
}

static void BufferPrize(u32 index, u8 *dst)
{
    u16 item = index < GAME_SHOW_PRIZE_COUNT ? VarGet(VAR_ROGUE_ITEM_START + index) : ITEM_NONE;
    u16 count;
    if (item >= ITEMS_COUNT)
        item = ITEM_NONE;
    // Match Rogue_DetermineItemPickupCount if innates were disabled in
    // Debug after room entry. Do not edit the original roll or the bag.
    if (item == ITEM_INNATE_PATCH && !InnatesEnabled() && Rogue_IsRunActive())
        item = ITEM_ABILITY_PATCH;
    count = item == ITEM_NONE ? 0 : Rogue_ModifyItemPickupAmount(item, 1);
    VarSet(VAR_CURRENT_REWARD_ITEM, item);
    VarSet(VAR_CURRENT_REWARD_COUNT, count);

    // Kleen | Use the shop's multiplication sign and the actual pickup
    // quantity. Appending "s" to a name gives "X Accuracys", and the
    // regular berry plural omits the count altogether.
    *dst = EOS;
    if (count == 0)
        return;
    if (count > 1)
    {
        dst = ConvertUIntToDecimalStringN(dst, count, STR_CONV_MODE_LEFT_ALIGN, BAG_ITEM_CAPACITY_DIGITS);
        *dst++ = CHAR_MULT_SIGN;
        *dst++ = CHAR_SPACE;
    }
    // CopyItemName writes a fixed-width field. TM/HM/TR add a separate
    // three-character prefix before that field. Seed both terminators
    // first so "TM Dazzling Gleam" keeps its last character.
    dst[ITEM_NAME_LENGTH] = EOS;
    dst[ITEM_NAME_LENGTH + 3] = EOS;
    CopyItemName(item, dst);
}

void GameShow_SelectRewardItem(void)
{
    // Kleen | Voltorb Flip pays adjacent pairs. Buffer the second first
    // so the script variables describe the primary prize on return.
    // Never advance the win counter or draw a fresh item for a preview.
    u32 index = VarGet(VAR_CURRENT_REWARD_COUNTER);
    if (VarGet(VAR_PRIZES_PER_ROUND) == 2)
        BufferPrize(index + 1, gStringVar2);
    BufferPrize(index, gStringVar1);
}

void GameShow_UpdateRewardVisibility(void)
{
    u16 round = VarGet(VAR_CURRENT_ROUND);
    u16 won = VarGet(VAR_CURRENT_REWARD_COUNTER);
    u8 mapNum = gSaveBlockWorldPtr->location.mapNum;
    u8 mapGroup = gSaveBlockWorldPtr->location.mapGroup;
    u32 i;

    // Kleen | During play the host holds the controls, so keep the six
    // objects available to reveal the next earned prize. Once the show
    // ends, losing forfeits the whole pot. Cashing out keeps every win.
    if (round == FAIL_ROUND_COUNTER)
        won = 0;
    for (i = 0; i < GAME_SHOW_PRIZE_COUNT; ++i)
    {
        u8 localId = FIRST_PRIZE_LOCAL_ID + i;
        u16 flag = FLAG_ROGUE_ITEM_START + i;
        if ((i >= won && (round == STOP_ROUND_COUNTER || round == FAIL_ROUND_COUNTER)) || FlagGet(flag))
        {
            // A hidden sprite still blocks movement and responds to A.
            // Remove its object too. A prize outside the camera has no
            // live object, so persist its flag separately in either case.
            FlagSet(flag);
            RemoveObjectEventByLocalIdAndMap(localId, mapNum, mapGroup);
        }
        else
        {
            SetObjectInvisibility(localId, mapNum, mapGroup, i >= won);
        }
    }
}

void GameShow_IsTeamTriviaRoundValid()
{
    // We should only do this if we have enough questions
    gSpecialVar_Result = FALSE; // TODO - (gPlayerPartyCount >= 4);
}

enum
{
    TRIVIA_QUESTION_HIGHEST_HP,
    TRIVIA_QUESTION_HIGHEST_ATK,
    TRIVIA_QUESTION_HIGHEST_DEF,
    TRIVIA_QUESTION_HIGHEST_SPEED,
    TRIVIA_QUESTION_HIGHEST_SPATK,
    TRIVIA_QUESTION_HIGHEST_SPDEF,
};

static void BufferTriviaQuestion(u8 question)
{
    u8* const stringBuffers[] = 
    {
        gStringVar1,
        gStringVar2,
        gStringVar3,
    };

    switch (question)
    {
    case TRIVIA_QUESTION_HIGHEST_HP:
    case TRIVIA_QUESTION_HIGHEST_ATK:
    case TRIVIA_QUESTION_HIGHEST_DEF:
    case TRIVIA_QUESTION_HIGHEST_SPEED:
    case TRIVIA_QUESTION_HIGHEST_SPATK:
    case TRIVIA_QUESTION_HIGHEST_SPDEF:
        {
            u8 i;
            u8 stats[NUM_STATS];
            u8 statNum = (question - TRIVIA_QUESTION_HIGHEST_HP);

            u8 highestStat = 0;
            u8 slot = 0;

            for(i = 0; i < gPlayerPartyCount; ++i)
            {
                u16 species = GetMonData(&gPlayerParty[i], MON_DATA_SPECIES, NULL);  /* MON_DATA_ACCESS */
                RoguePokedex_GetSpeciesStatArray(species, stats, NUM_STATS);

                if(stats[statNum] > highestStat)
                {
                    highestStat = stats[statNum];
                    slot = i;
                }
            }

            // Buffer answer
            {
                u8 answerOpt = RogueRandom() % 3;
                VarSet(VAR_TRIVIA_ANSWER, answerOpt);
                
                StringCopy_Nickname(stringBuffers[answerOpt], RoguePokedex_GetSpeciesName(GetMonData(&gPlayerParty[slot], MON_DATA_SPECIES, NULL)));

                for(i = 0; i < 3; ++i)
                {
                    if(i != answerOpt)
                    {
                        u8 rand = slot;
                        while(rand == slot)
                        {
                            rand = RogueRandom() % gPlayerPartyCount;
                            StringCopy_Nickname(stringBuffers[i], RoguePokedex_GetSpeciesName(GetMonData(&gPlayerParty[rand], MON_DATA_SPECIES, NULL)));  /* MON_DATA_ACCESS */
                        }
                    }
                }
            }
        }
        break;
    
    default:
        AGB_ASSERT(FALSE);
        break;
    }
}

void GameShow_NextTriviaQuestion()
{
    u8 i;
    RAND_TYPE startSeed = gRngRogueValue;

    for(i = 0; i < VarGet(VAR_CURRENT_ROUND);++i)
        RogueRandom();

    switch (VarGet(VAR_CURRENT_ROUND))
    {
    case 1:
        {
            const u8 questionOptions[] = 
            {
                TRIVIA_QUESTION_HIGHEST_HP,
                TRIVIA_QUESTION_HIGHEST_ATK,
                TRIVIA_QUESTION_HIGHEST_DEF,
                TRIVIA_QUESTION_HIGHEST_SPEED,
                TRIVIA_QUESTION_HIGHEST_SPATK,
                TRIVIA_QUESTION_HIGHEST_SPDEF,
            };
            BufferTriviaQuestion(questionOptions[RogueRandom() % ARRAY_COUNT(questionOptions)]);
        }
        break;

    case 2:
        {
            const u8 questionOptions[] = 
            {
                TRIVIA_QUESTION_HIGHEST_HP,
                TRIVIA_QUESTION_HIGHEST_ATK,
                TRIVIA_QUESTION_HIGHEST_DEF,
                TRIVIA_QUESTION_HIGHEST_SPEED,
                TRIVIA_QUESTION_HIGHEST_SPATK,
                TRIVIA_QUESTION_HIGHEST_SPDEF,
            };
            BufferTriviaQuestion(questionOptions[RogueRandom() % ARRAY_COUNT(questionOptions)]);
        }
        break;

    case 3:
        {
            const u8 questionOptions[] = 
            {
                TRIVIA_QUESTION_HIGHEST_HP,
                TRIVIA_QUESTION_HIGHEST_ATK,
                TRIVIA_QUESTION_HIGHEST_DEF,
                TRIVIA_QUESTION_HIGHEST_SPEED,
                TRIVIA_QUESTION_HIGHEST_SPATK,
                TRIVIA_QUESTION_HIGHEST_SPDEF,
            };
            BufferTriviaQuestion(questionOptions[RogueRandom() % ARRAY_COUNT(questionOptions)]);
        }
        break;

    case 4:
        {
            const u8 questionOptions[] = 
            {
                TRIVIA_QUESTION_HIGHEST_HP,
                TRIVIA_QUESTION_HIGHEST_ATK,
                TRIVIA_QUESTION_HIGHEST_DEF,
                TRIVIA_QUESTION_HIGHEST_SPEED,
                TRIVIA_QUESTION_HIGHEST_SPATK,
                TRIVIA_QUESTION_HIGHEST_SPDEF,
            };
            BufferTriviaQuestion(questionOptions[RogueRandom() % ARRAY_COUNT(questionOptions)]);
        }
        break;

    case 5:
        {
            const u8 questionOptions[] = 
            {
                TRIVIA_QUESTION_HIGHEST_HP,
                TRIVIA_QUESTION_HIGHEST_ATK,
                TRIVIA_QUESTION_HIGHEST_DEF,
                TRIVIA_QUESTION_HIGHEST_SPEED,
                TRIVIA_QUESTION_HIGHEST_SPATK,
                TRIVIA_QUESTION_HIGHEST_SPDEF,
            };
            BufferTriviaQuestion(questionOptions[RogueRandom() % ARRAY_COUNT(questionOptions)]);
        }
        break;

    case 6:
        {
            const u8 questionOptions[] = 
            {
                TRIVIA_QUESTION_HIGHEST_HP,
                TRIVIA_QUESTION_HIGHEST_ATK,
                TRIVIA_QUESTION_HIGHEST_DEF,
                TRIVIA_QUESTION_HIGHEST_SPEED,
                TRIVIA_QUESTION_HIGHEST_SPATK,
                TRIVIA_QUESTION_HIGHEST_SPDEF,
            };
            BufferTriviaQuestion(questionOptions[RogueRandom() % ARRAY_COUNT(questionOptions)]);
        }
        break;
    
    default:
        AGB_ASSERT(FALSE);
        break;
    }

    gRngRogueValue = startSeed;
}
