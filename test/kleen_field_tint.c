#include "global.h"
#include "test/test.h"
#include "event_data.h"
#include "palette.h"
#include "rogue_settings.h"
#include "rogue_timeofday.h"
#include "constants/flags.h"
#include "constants/map_types.h"
#include "constants/rgb.h"
#include "constants/rogue.h"

extern const u16 gTilesetPalettes_General02_Spring[];
extern const u16 gTilesetPalettes_General02_Summer[];
extern const u16 gTilesetPalettes_General02_Autumn[];
extern const u16 gTilesetPalettes_General02_Winter[];

// Kleen | Compare the actual field palette update to the original ordered
// lookup and integer division. Include near matches and flagged colours.
TEST("Kleen field tint preserves seasonal matches, daylight and night on a newly loaded sprite")
{
    static const u16 *const seasons[] = {
        gTilesetPalettes_General02_Spring, gTilesetPalettes_General02_Summer,
        gTilesetPalettes_General02_Autumn, gTilesetPalettes_General02_Winter,
    };
    const u32 offset = OBJ_PLTT_ID(6);
    struct MapHeader oldMap = gMapHeader;
    u16 oldTime = RogueToD_GetTime();
    u8 oldSeason = RogueToD_GetSeasonCounter();
    bool8 oldTimeVisuals = gSaveBlockPlayerPtr->timeOfDayVisuals;
    bool8 oldSeasonVisuals = gSaveBlockPlayerPtr->seasonVisuals;
    bool8 oldDebug = RogueDebug_GetConfigToggle(DEBUG_TOGGLE_TOD_TINT_USE_PLAYER_COLOUR);
    bool8 oldRun = FlagGet(FLAG_ROGUE_RUN_ACTIVE);
    bool8 oldDisabled;
    u16 expected[16];
    u32 season, pass, i, j;

    // Keep clock changes local to the test without running hub day events.
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    gMapHeader = (struct MapHeader){.mapType = MAP_TYPE_ROUTE};
    gSaveBlockPlayerPtr->seasonVisuals = TRUE;
    gSaveBlockPlayerPtr->timeOfDayVisuals = TRUE;
    oldDisabled = !RogueToD_ApplyTimeVisuals();
    RogueToD_SetTempDisableTimeVisuals(FALSE);
    RogueDebug_SetConfigToggle(DEBUG_TOGGLE_TOD_TINT_USE_PLAYER_COLOUR, FALSE);

    for (pass = 0; pass < 3; pass++)
    {
        RogueToD_SetTime(pass == 2 ? 0 : 10 * 60);
        for (season = 0; season < ARRAY_COUNT(seasons); season++)
        {
            RogueToD_SetSeason(season);
            for (i = 0; i < ARRAY_COUNT(expected); i++)
            {
                u16 colour = seasons[0][i];
                if (pass == 1)
                    colour ^= i % 3 == 0 ? 0x8000 : i % 3 == 1 ? RGB_BLUE : RGB_RED;
                gPlttBufferUnfaded[offset + i] = colour;
                for (j = 0; j < 16; j++)
                {
                    if (seasons[0][j] == colour)
                    {
                        colour = seasons[season][j];
                        break;
                    }
                }
                expected[i] = pass == 2
                    ? RGB(GET_R(colour) * 9 / 31, GET_G(colour) * 15 / 31, GET_B(colour) * 21 / 31)
                    : colour & RGB_WHITE;
                gPlttBufferFaded[offset + i] = ~expected[i];
            }
            RogueToD_ModifyOverworldPalette(offset, sizeof(expected));
            for (i = 0; i < ARRAY_COUNT(expected); i++)
            {
                EXPECT_EQ(gPlttBufferUnfaded[offset + i], expected[i]);
                EXPECT_EQ(gPlttBufferFaded[offset + i], expected[i]);
            }
        }
    }
    RogueToD_SetTime(oldTime);
    RogueToD_SetSeasonCounter(oldSeason);
    RogueDebug_SetConfigToggle(DEBUG_TOGGLE_TOD_TINT_USE_PLAYER_COLOUR, oldDebug);
    RogueToD_SetTempDisableTimeVisuals(oldDisabled);
    gSaveBlockPlayerPtr->timeOfDayVisuals = oldTimeVisuals;
    gSaveBlockPlayerPtr->seasonVisuals = oldSeasonVisuals;
    gMapHeader = oldMap;
    if (!oldRun)
        FlagClear(FLAG_ROGUE_RUN_ACTIVE);
}
