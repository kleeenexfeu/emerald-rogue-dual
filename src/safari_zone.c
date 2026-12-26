#include "global.h"
#include "battle.h"
#include "event_data.h"
#include "field_player_avatar.h"
#include "overworld.h"
#include "main.h"
#include "safari_zone.h"
#include "script.h"
#include "string_util.h"
#include "constants/game_stat.h"
#include "field_screen_effect.h"

#include "rogue_controller.h"

extern const u8 SafariZone_EventScript_TimesUp[];
extern const u8 SafariZone_EventScript_RetirePrompt[];
extern const u8 SafariZone_EventScript_OutOfBallsMidBattle[];
extern const u8 SafariZone_EventScript_OutOfBalls[];

EWRAM_DATA u8 gNumSafariBalls = 0;
EWRAM_DATA static u16 sSafariZoneStepCounter = 0;
EWRAM_DATA static u8 sSafariZoneCaughtMons = 0;


bool32 GetSafariZoneFlag(void)
{
    return FlagGet(FLAG_SYS_SAFARI_MODE);
}

void SetSafariZoneFlag(void)
{
    FlagSet(FLAG_SYS_SAFARI_MODE);
}

void ResetSafariZoneFlag(void)
{
    FlagClear(FLAG_SYS_SAFARI_MODE);
}

void EnterSafariMode(void)
{
    //IncrementGameStat(GAME_STAT_ENTERED_SAFARI_ZONE);
    SetSafariZoneFlag();
    gNumSafariBalls = gSpecialVar_0x8000;
    sSafariZoneStepCounter = 10000;
    sSafariZoneCaughtMons = 0;
}

void ExitSafariMode(void)
{
    ResetSafariZoneFlag();
    gNumSafariBalls = 0;
    sSafariZoneStepCounter = 0;
}

bool8 SafariZoneTakeStep(void)
{
    if (GetSafariZoneFlag() == FALSE)
    {
        return FALSE;
    }

    //sSafariZoneStepCounter--;
    //if (sSafariZoneStepCounter == 0)
    //{
    //    ScriptContext_SetupScript(SafariZone_EventScript_TimesUp);
    //    return TRUE;
    //}
    return FALSE;
}

void SafariZoneRetirePrompt(void)
{
    ScriptContext_SetupScript(SafariZone_EventScript_RetirePrompt);
}

void CB2_EndSafariBattle(void)
{
    Rogue_Safari_EndWildBattle();

    if(Rogue_UseSafariBattle())
    {
        SetMainCallback2(CB2_ReturnToField);
    }
    else
    {
        if (gBattleOutcome == B_OUTCOME_CAUGHT)
            sSafariZoneCaughtMons++;
        if (gNumSafariBalls != 0)
        {
            SetMainCallback2(CB2_ReturnToField);
        }
        else if (gBattleOutcome == B_OUTCOME_NO_SAFARI_BALLS)
        {
            RunScriptImmediately(SafariZone_EventScript_OutOfBallsMidBattle);
            WarpIntoMap();
            gFieldCallback = FieldCB_ReturnToFieldNoScriptCheckMusic;
            SetMainCallback2(CB2_LoadMap);
        }
        else if (gBattleOutcome == B_OUTCOME_CAUGHT)
        {
            ScriptContext_SetupScript(SafariZone_EventScript_OutOfBalls);
            ScriptContext_Stop();
            SetMainCallback2(CB2_ReturnToFieldContinueScriptPlayMapMusic);
        }
    }
}
