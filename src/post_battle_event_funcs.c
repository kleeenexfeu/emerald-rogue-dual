#include "global.h"
#include "main.h"
#include "credits.h"
#include "event_data.h"
#include "hall_of_fame.h"
#include "load_save.h"
#include "overworld.h"
#include "script_pokemon_util.h"
#include "constants/heal_locations.h"

#include "rogue_controller.h"

int GameClear(void)
{
    int i;
    bool32 ribbonGet;

    // RogueNote: No need to heal party on clear
    //HealPlayerParty();

    if (FlagGet(FLAG_SYS_GAME_CLEAR) == TRUE)
    {
        gHasHallOfFameRecords = TRUE;
    }
    else
    {
        gHasHallOfFameRecords = FALSE;
        FlagSet(FLAG_SYS_GAME_CLEAR);
    }

    {
        u32 timeValue = (gSaveBlockPlayerPtr->playTimeHours << 16) | (gSaveBlockPlayerPtr->playTimeMinutes << 8) | gSaveBlockPlayerPtr->playTimeSeconds;  /* FOUR_SAVE_BLOCKS */

        if (GetGameStat(GAME_STAT_FIRST_HOF_PLAY_TIME) == 0)
        {
            SetGameStat(GAME_STAT_FIRST_HOF_PLAY_TIME, timeValue);
            SetGameStat(GAME_STAT_FASTEST_HOF_PLAY_TIME, timeValue);
            SetGameStat(GAME_STAT_SLOWEST_HOF_PLAY_TIME, timeValue);
        }
        else
        {
            if(timeValue < GetGameStat(GAME_STAT_FASTEST_HOF_PLAY_TIME))
                SetGameStat(GAME_STAT_FASTEST_HOF_PLAY_TIME, timeValue);

            if(timeValue > GetGameStat(GAME_STAT_SLOWEST_HOF_PLAY_TIME))
                SetGameStat(GAME_STAT_SLOWEST_HOF_PLAY_TIME, timeValue);
        }
    }

    SetContinueGameWarpStatus();

    ribbonGet = FALSE;

    for (i = 0; i < PARTY_SIZE; i++)
    {
        struct Pokemon *mon = &gPlayerParty[i];

        if (GetMonData(mon, MON_DATA_SANITY_HAS_SPECIES, NULL)  /* MON_DATA_ACCESS */
         && !GetMonData(mon, MON_DATA_SANITY_IS_EGG, NULL)
         && !GetMonData(mon, MON_DATA_CHAMPION_RIBBON, NULL))
        {
            u8 val[1] = {TRUE};
            SetMonData(mon, MON_DATA_CHAMPION_RIBBON, val);
            ribbonGet = TRUE;
        }
    }

    if (ribbonGet == TRUE)
    {
        //IncrementGameStat(GAME_STAT_RECEIVED_RIBBONS);
        FlagSet(FLAG_SYS_RIBBON_GET);
    }

    Rogue_GameClear();

    SetMainCallback2(CB2_DoHallOfFameScreen);
    return 0;
}

int GameClearFakeout(void)
{
    SetMainCallback2(CB2_DoHallOfFameScreenForFakeout);
    return 0;
}

bool8 SetCB2WhiteOut(void)
{
    SetMainCallback2(CB2_WhiteOut);
    return FALSE;
}
