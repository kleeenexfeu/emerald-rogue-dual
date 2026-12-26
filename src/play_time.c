#include "global.h"
#include "play_time.h"

#include "rogue_controller.h"

enum
{
    STOPPED,
    RUNNING,
    MAXED_OUT
};

static u8 sPlayTimeCounterState;

void PlayTimeCounter_Reset(void)
{
    sPlayTimeCounterState = STOPPED;

    gSaveBlockPlayerPtr->playTimeHours = 0;  /* FOUR_SAVE_BLOCKS */
    gSaveBlockPlayerPtr->playTimeMinutes = 0;
    gSaveBlockPlayerPtr->playTimeSeconds = 0;
    gSaveBlockPlayerPtr->playTimeVBlanks = 0;
}

void PlayTimeCounter_Start(void)
{
    sPlayTimeCounterState = RUNNING;

    if (gSaveBlockPlayerPtr->playTimeHours > 999)
        PlayTimeCounter_SetToMax();
}

void PlayTimeCounter_Stop(void)
{
    sPlayTimeCounterState = STOPPED;
}

void PlayTimeCounter_Update(void)
{
    if (sPlayTimeCounterState != RUNNING)
        return;

    gSaveBlockPlayerPtr->playTimeVBlanks++;  /* FOUR_SAVE_BLOCKS */

    if (gSaveBlockPlayerPtr->playTimeVBlanks < 60)
        return;

    gSaveBlockPlayerPtr->playTimeVBlanks = 0;
    gSaveBlockPlayerPtr->playTimeSeconds++;
    Rogue_OnSecondPassed();

    if (gSaveBlockPlayerPtr->playTimeSeconds < 60)
        return;

    gSaveBlockPlayerPtr->playTimeSeconds = 0;
    gSaveBlockPlayerPtr->playTimeMinutes++;
    Rogue_OnMinutePassed();

    if (gSaveBlockPlayerPtr->playTimeMinutes < 60)
        return;

    gSaveBlockPlayerPtr->playTimeMinutes = 0;
    gSaveBlockPlayerPtr->playTimeHours++;
    Rogue_OnHourPassed();

    if (gSaveBlockPlayerPtr->playTimeHours > 999)  /* FOUR_SAVE_BLOCKS */
        PlayTimeCounter_SetToMax();
}

void PlayTimeCounter_SetToMax(void)
{
    sPlayTimeCounterState = MAXED_OUT;

    gSaveBlockPlayerPtr->playTimeHours = 999;
    gSaveBlockPlayerPtr->playTimeMinutes = 59;
    gSaveBlockPlayerPtr->playTimeSeconds = 59;
    gSaveBlockPlayerPtr->playTimeVBlanks = 59;
}
