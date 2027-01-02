#include "global.h"
#include "play_time.h"

#include "rogue_controller.h"

enum
{
    STOPPED,
    RUNNING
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
    // Kleen | The trainer card and Hall of Fame have room for three
    // digits. Saturate only that field. Even the old 999:59:59 save must
    // reach the next minute so the Unique Lab keeps counting down.
    if (gSaveBlockPlayerPtr->playTimeHours < 999)
        gSaveBlockPlayerPtr->playTimeHours++;
    Rogue_OnHourPassed();
}

void PlayTimeCounter_SetToMax(void)
{
    // Kleen | Returning from a run combines two clocks. The minutes and
    // seconds already contain the remainder of that sum. Preserve it,
    // the partial second and the current pause state. Resetting them
    // here can lose almost an hour or resume a deliberately paused clock.
    gSaveBlockPlayerPtr->playTimeHours = 999;
}
