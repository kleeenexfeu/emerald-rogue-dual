#ifndef GUARD_GLOBAL_H
#define GUARD_GLOBAL_H

#include <string.h>
#include <limits.h>
#include "config.h" // we need to define config before gba headers as print stuff needs the functions nulled before defines.
#include "gba/gba.h"
#include "fpmath.h"
#include "constants/global.h"
#include "constants/flags.h"
#include "constants/vars.h"
#include "constants/species.h"
#include "constants/pokedex.h"
#include "constants/berry.h"
#include "constants/items.h"
#include "constants/maps.h"
#include "constants/moves.h"
#include "constants/pokemon.h"
#include "constants/easy_chat.h"
#include "constants/trainer_hill.h"
#include "constants/rogue.h"

// Prevent cross-jump optimization.
#define BLOCK_CROSS_JUMP asm("");

// to help in decompiling
#define asm_unified(x) asm(".syntax unified\n" x "\n.syntax divided")
#define NAKED __attribute__((naked))

/// IDE support
#if defined(__APPLE__) || defined(__CYGWIN__) || defined(__INTELLISENSE__)
// We define these when using certain IDEs to fool preproc
#define _(x)        {x}
#define __(x)       {x}
#define INCBIN(...) {0}
#define INCBIN_U8   INCBIN
#define INCBIN_U16  INCBIN
#define INCBIN_U32  INCBIN
#define INCBIN_S8   INCBIN
#define INCBIN_S16  INCBIN
#define INCBIN_S32  INCBIN
#endif // IDE support

#define ARRAY_COUNT(array) (size_t)(sizeof(array) / sizeof((array)[0]))

// GameFreak used a macro called "NELEMS", as evidenced by
// AgbAssert calls.
#define NELEMS(arr) (sizeof(arr)/sizeof(*(arr)))

#define SWAP(a, b, temp)    \
{                           \
    temp = a;               \
    a = b;                  \
    b = temp;               \
}

#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) >= (b) ? (a) : (b))

#if MODERN
#define abs(x) (((x) < 0) ? -(x) : (x))
#endif

// Used in cases where division by 0 can occur in the retail version.
// Avoids invalid opcodes on some emulators, and the otherwise UB.
#ifdef UBFIX
#define SAFE_DIV(a, b) (((b) != 0) ? (a) / (b) : 0)
#else
#define SAFE_DIV(a, b) ((a) / (b))
#endif

// Wrap a nonnegative index. A power-of-two limit needs only a mask.  [NATIONAL_DEX_LISTS]
// Pass a positive limit with no side effects because n is evaluated repeatedly.
#define MOD(a, n)(((n) & ((n)-1)) ? ((a) % (n)) : ((a) & ((n)-1)))

// Extracts the upper 16 bits of a 32-bit number
#define HIHALF(n) (((n) & 0xFFFF0000) >> 16)

// Extracts the lower 16 bits of a 32-bit number
#define LOHALF(n) ((n) & 0xFFFF)

// Script commands can be unaligned. Read little-endian bytes individually.
// Keep the original pointer types for battle commands (u8 *) and animation
// or map script destinations (void *). The historical T1/T2 prefixes identify
// the two sets of helpers, with identical byte order.
#define T1_READ_8(ptr)  ((ptr)[0])
#define T1_READ_16(ptr) ((ptr)[0] | ((ptr)[1] << 8))
#define T1_READ_32(ptr) ((ptr)[0] | ((ptr)[1] << 8) | ((ptr)[2] << 16) | ((ptr)[3] << 24))
#define T1_READ_PTR(ptr) (u8 *) T1_READ_32(ptr)

#define T2_READ_32(ptr) ((ptr)[0] + ((ptr)[1] << 8) + ((ptr)[2] << 16) + ((ptr)[3] << 24))
#define T2_READ_PTR(ptr) (void *) T2_READ_32(ptr)

// Macros for checking the joypad
#define TEST_BUTTON(field, button) ((field) & (button))
#define JOY_NEW(button) TEST_BUTTON(gMain.newKeys,  button)
#define JOY_HELD(button)  TEST_BUTTON(gMain.heldKeys, button)
#define JOY_HELD_RAW(button) TEST_BUTTON(gMain.heldKeysRaw, button)
#define JOY_REPEAT(button) TEST_BUTTON(gMain.newAndRepeatedKeys, button)

#define S16TOPOSFLOAT(val)   \
({                           \
    s16 v = (val);           \
    float f = (float)v;      \
    if(v < 0) f += 65536.0f; \
    f;                       \
})

#define DIV_ROUND_UP(val, roundBy)(((val) / (roundBy)) + (((val) % (roundBy)) ? 1 : 0))

#define ROUND_BITS_TO_BYTES(numBits) DIV_ROUND_UP(numBits, 8)

// Save v9 has two fixed 191-byte planes. Never grow them into daycare.  [DAYCARE_EXCHANGE FOUR_SAVE_BLOCKS]
#define NUM_DEX_FLAG_BYTES 191
#define DEX_SPECIES_CAPACITY 2048
#define EXTRA_DEX_FLAG_BYTES (DEX_SPECIES_CAPACITY / 8 - NUM_DEX_FLAG_BYTES)
#define NUM_FLAG_BYTES ROUND_BITS_TO_BYTES(FLAGS_COUNT)
#define NUM_TRENDY_SAYING_BYTES ROUND_BITS_TO_BYTES(NUM_TRENDY_SAYINGS)

// Calls m0/m1/.../m8 depending on how many arguments are passed.
#define VARARG_8(m, ...) CAT(m, NARG_8(__VA_ARGS__))(__VA_ARGS__)

// This returns the number of arguments passed to it (up to 8).
#define NARG_8(...) NARG_8_(_, ##__VA_ARGS__, 8, 7, 6, 5, 4, 3, 2, 1, 0)
#define NARG_8_(_, a, b, c, d, e, f, g, h, N, ...) N

#define CAT(a, b) CAT_(a, b)
#define CAT_(a, b) a ## b

#define STR(a) STR_(a)
#define STR_(a) #a

// Converts a string to a compound literal, essentially making it a pointer to const u8
#define COMPOUND_STRING(str) (const u8[]) _(str)

// RogueNote: we don't need dex entries so wipe them
#define POKEDEX_DESC_STRING(str) (const u8[]) _("")

// This produces an error at compile-time if expr is zero.
// It looks like file.c:line: size of array `id' is negative
#define STATIC_ASSERT(expr, id) typedef char id[(expr) ? 1 : -1];

#define FEATURE_FLAG_ASSERT(flag, id) STATIC_ASSERT(flag > TEMP_FLAGS_END || flag == 0, id)

struct Coords8
{
    s8 x;
    s8 y;
    u32 : 0; // Match the word-sized stride of the ARM GCC save layout.
};

struct UCoords8
{
    u8 x;
    u8 y;
};

struct Coords16
{
    s16 x;
    s16 y;
};

struct UCoords16
{
    u16 x;
    u16 y;
};

struct Coords32
{
    s32 x;
    s32 y;
};

struct UCoords32
{
    u32 x;
    u32 y;
};

struct PCG32
{
    u32 seed;
    u32 low;
    u32 high;
};

#include "rogue.h"
#include "random.h" // RAND_TYPE in the Rogue save

struct Time
{
    /*0x00*/ s16 days;
    /*0x02*/ s8 hours;
    /*0x03*/ s8 minutes;
    /*0x04*/ s8 seconds;
    u32 : 0; // Match the word-sized stride of the ARM GCC save layout.
};

struct Pokedex
{
    /*0x00*/ u8 order;
    /*0x01*/ u8 mode;
    /*0x02*/ u8 nationalMagic; // must equal 0xDA in order to have National mode
    /*0x03*/ u8 unknown2;
    /*0x04*/ u32 unownPersonality; // set when you first see Unown
    /*0x08*/ u32 spindaPersonality; // set when you first see Spinda
    /*0x0C*/ u32 unknown3;
};

struct PyramidBag
{
    u16 itemId[FRONTIER_LVL_MODE_COUNT][PYRAMID_BAG_ITEMS_COUNT];
    u8 quantity[FRONTIER_LVL_MODE_COUNT][PYRAMID_BAG_ITEMS_COUNT];
};

struct BattleTowerPokemon
{
    u16 species;
    u16 heldItem;
    u16 moves[MAX_MON_MOVES];
    u8 level;
    u8 ppBonuses;
    u8 hpEV;
    u8 attackEV;
    u8 defenseEV;
    u8 speedEV;
    u8 spAttackEV;
    u8 spDefenseEV;
    u32 otId;
    u32 hpIV:5;
    u32 attackIV:5;
    u32 defenseIV:5;
    u32 speedIV:5;
    u32 spAttackIV:5;
    u32 spDefenseIV:5;
    u32 gap:1;
    u32 abilityNum:1;
    u32 personality;
    u8 nickname[POKEMON_NAME_LENGTH + 1];
    u8 friendship;
};

struct EmeraldBattleTowerRecord
{
    /*0x00*/ u8 lvlMode; // 0 = level 50, 1 = level 100
    /*0x01*/ u8 facilityClass;
    /*0x02*/ u16 winStreak;
    /*0x04*/ u8 name[PLAYER_NAME_LENGTH + 1];
    /*0x0C*/ u8 trainerId[TRAINER_ID_LENGTH];
    /*0x10*/ u16 greeting[EASY_CHAT_BATTLE_WORDS_COUNT];
    /*0x1C*/ u16 speechWon[EASY_CHAT_BATTLE_WORDS_COUNT];
    /*0x28*/ u16 speechLost[EASY_CHAT_BATTLE_WORDS_COUNT];
    /*0x34*/ struct BattleTowerPokemon party[MAX_FRONTIER_PARTY_SIZE];
    /*0xE4*/ u8 language;
    /*0xE7*/ //u8 padding[3];
    /*0xE8*/ u32 checksum;
};

struct BattleTowerInterview
{
    u16 playerSpecies;
    u16 opponentSpecies;
    u8 opponentName[PLAYER_NAME_LENGTH + 1];
    u8 opponentMonNickname[POKEMON_NAME_LENGTH + 1];
    u8 opponentLanguage;
};

// For displaying party information on the player's Battle Dome tourney page
struct DomeMonData
{
    u16 moves[MAX_MON_MOVES];
    u8 evs[NUM_STATS];
    u8 nature;
    //u8 padding;
};

struct RentalMon
{
    u16 monId;
    //u8 padding1[2];
    u32 personality;
    u8 ivs;
    u8 abilityNum;
    //u8 padding2[2];
};

struct BattleDomeTrainer
{
    u16 trainerId:10;
    u16 isEliminated:1;
    u16 eliminatedAt:2;
    u16 forfeited:3;
    u32 : 0; // Match the word-sized stride of the ARM GCC save layout.
};

#define DOME_TOURNAMENT_TRAINERS_COUNT 16
#define BATTLE_TOWER_RECORD_COUNT 5

struct BattleFrontier
{
    /*0x64C*/ struct EmeraldBattleTowerRecord towerPlayer;
    /*0x738*/ struct EmeraldBattleTowerRecord towerRecords[BATTLE_TOWER_RECORD_COUNT]; // From record mixing.
    /*0xBEB*/ struct BattleTowerInterview towerInterview;
    /*0xCA8*/ u8 challengeStatus;
    /*0xCA9*/ u8 lvlMode:2;
              u8 challengePaused:1;
              u8 disableRecordBattle:1;
              //u8 padding1:4;
    /*0xCAA*/ u16 selectedPartyMons[MAX_FRONTIER_PARTY_SIZE];
    /*0xCB2*/ u16 curChallengeBattleNum; // Battle number / room number (Pike) / floor number (Pyramid)
    /*0xCB4*/ u16 trainerIds[20];
    /*0xCDC*/ u32 winStreakActiveFlags;
    /*0xCE0*/ u16 towerWinStreaks[4][FRONTIER_LVL_MODE_COUNT];
    /*0xCF0*/ u16 towerRecordWinStreaks[4][FRONTIER_LVL_MODE_COUNT];
    /*0xD00*/ u16 battledBrainFlags;
    /*0xD02*/ u16 towerSinglesStreak; // Never read
    /*0xD04*/ u16 towerNumWins; // Increments to MAX_STREAK but never read otherwise
    /*0xD06*/ u8 towerBattleOutcome;
    /*0xD07*/ u8 towerLvlMode;
    /*0xD08*/ u8 domeAttemptedSingles50:1;
    /*0xD08*/ u8 domeAttemptedSinglesOpen:1;
    /*0xD08*/ u8 domeHasWonSingles50:1;
    /*0xD08*/ u8 domeHasWonSinglesOpen:1;
    /*0xD08*/ u8 domeAttemptedDoubles50:1;
    /*0xD08*/ u8 domeAttemptedDoublesOpen:1;
    /*0xD08*/ u8 domeHasWonDoubles50:1;
    /*0xD08*/ u8 domeHasWonDoublesOpen:1;
    /*0xD09*/ u8 domeUnused;
    /*0xD0A*/ u8 domeLvlMode;
    /*0xD0B*/ u8 domeBattleMode;
    /*0xD0C*/ u16 domeWinStreaks[2][FRONTIER_LVL_MODE_COUNT];
    /*0xD14*/ u16 domeRecordWinStreaks[2][FRONTIER_LVL_MODE_COUNT];
    /*0xD1C*/ u16 domeTotalChampionships[2][FRONTIER_LVL_MODE_COUNT];
    /*0xD24*/ struct BattleDomeTrainer domeTrainers[DOME_TOURNAMENT_TRAINERS_COUNT];
    /*0xD64*/ u16 domeMonIds[DOME_TOURNAMENT_TRAINERS_COUNT][FRONTIER_PARTY_SIZE];
    /*0xDC4*/ u16 unused_DC4;
    /*0xDC6*/ u16 palacePrize;
    /*0xDC8*/ u16 palaceWinStreaks[2][FRONTIER_LVL_MODE_COUNT];
    /*0xDD0*/ u16 palaceRecordWinStreaks[2][FRONTIER_LVL_MODE_COUNT];
    /*0xDD8*/ u16 arenaPrize;
    /*0xDDA*/ u16 arenaWinStreaks[FRONTIER_LVL_MODE_COUNT];
    /*0xDDE*/ u16 arenaRecordStreaks[FRONTIER_LVL_MODE_COUNT];
    /*0xDE2*/ u16 factoryWinStreaks[2][FRONTIER_LVL_MODE_COUNT];
    /*0xDEA*/ u16 factoryRecordWinStreaks[2][FRONTIER_LVL_MODE_COUNT];
    /*0xDF6*/ u16 factoryRentsCount[2][FRONTIER_LVL_MODE_COUNT];
    /*0xDFA*/ u16 factoryRecordRentsCount[2][FRONTIER_LVL_MODE_COUNT];
    /*0xE02*/ u16 pikePrize;
    /*0xE04*/ u16 pikeWinStreaks[FRONTIER_LVL_MODE_COUNT];
    /*0xE08*/ u16 pikeRecordStreaks[FRONTIER_LVL_MODE_COUNT];
    /*0xE0C*/ u16 pikeTotalStreaks[FRONTIER_LVL_MODE_COUNT];
    /*0xE10*/ u8 pikeHintedRoomIndex:3;
              u8 pikeHintedRoomType:4;
              u8 pikeHealingRoomsDisabled:1;
    /*0xE11*/ //u8 padding2;
    /*0xE12*/ u16 pikeHeldItemsBackup[FRONTIER_PARTY_SIZE];
    /*0xE18*/ u16 pyramidPrize;
    /*0xE1A*/ u16 pyramidWinStreaks[FRONTIER_LVL_MODE_COUNT];
    /*0xE1E*/ u16 pyramidRecordStreaks[FRONTIER_LVL_MODE_COUNT];
    /*0xE22*/ u16 pyramidRandoms[4];
    /*0xE2A*/ u8 pyramidTrainerFlags; // 1 bit for each trainer (MAX_PYRAMID_TRAINERS)
    /*0xE2B*/ //u8 padding3;
    /*0xE2C*/ struct PyramidBag pyramidBag;
    /*0xE68*/ u8 pyramidLightRadius;
    /*0xE69*/ //u8 padding4;
    /*0xE6A*/ u16 verdanturfTentPrize;
    /*0xE6C*/ u16 fallarborTentPrize;
    /*0xE6E*/ u16 slateportTentPrize;
    /*0xE70*/ struct RentalMon rentalMons[FRONTIER_PARTY_SIZE * 2];
    /*0xEB8*/ u16 battlePoints;
    /*0xEBA*/ u16 cardBattlePoints;
    /*0xEBC*/ u32 battlesCount;
    /*0xEC0*/ u16 domeWinningMoves[DOME_TOURNAMENT_TRAINERS_COUNT];
    /*0xEE0*/ u8 trainerFlags;
    /*0xEE1*/ u8 opponentNames[FRONTIER_LVL_MODE_COUNT][PLAYER_NAME_LENGTH + 1];
    /*0xEF1*/ u8 opponentTrainerIds[FRONTIER_LVL_MODE_COUNT][TRAINER_ID_LENGTH];
    /*0xEF9*/ u8 unk_EF9:7; // Never read
    /*0xEF9*/ u8 savedGame:1;
    /*0xEFA*/ u8 unused_EFA;
    /*0xEFB*/ u8 unused_EFB;
    /*0xEFC*/ struct DomeMonData domePlayerPartyData[FRONTIER_PARTY_SIZE];
};

struct RankingHall1P
{
    u8 id[TRAINER_ID_LENGTH];
    u16 winStreak;
    u8 name[PLAYER_NAME_LENGTH + 1];
    u8 language;
    //u8 padding;
};

struct RankingHall2P
{
    u8 id1[TRAINER_ID_LENGTH];
    u8 id2[TRAINER_ID_LENGTH];
    u16 winStreak;
    u8 name1[PLAYER_NAME_LENGTH + 1];
    u8 name2[PLAYER_NAME_LENGTH + 1];
    u8 language;
    //u8 padding;
};

// follow me
struct FollowerMapData
{
    /*0x0*/ u8 id;
    /*0x1*/ u8 number;
    /*0x2*/ u8 group;
    u32 : 0; // Match the word-sized stride of the ARM GCC save layout.
}; /* size = 0x4 */
struct Follower
{
    /*0x00*/ u8 inProgress:1;
             u8 warpEnd:1;
             u8 createSurfBlob:3;
             u8 comeOutDoorStairs:3;
    /*0x01*/ u8 objId;
    /*0x02*/ u8 currentSprite;
    /*0x03*/ u8 delayedState;
    /*0x04*/ struct FollowerMapData map;
    /*0x08*/ struct Coords16 log;
    /*0x0C*/ u8 scriptId;
    /*0x10*/ u16 flag;
    /*0x12*/ u16 graphicsId;
    /*0x14*/ u16 flags;
    /*0x15*/ u8 locked;
}; /* size = 0x18 */

#include "constants/game_stat.h"
#include "global.fieldmap.h"
#include "global.berry.h"
// Shared by script number formatting and field displays.
static inline u8 CountDigits(u32 value)
{
    u8 digits = 1;
    while (value >= 10)
    {
        value /= 10;
        digits++;
    }
    return digits;
}

#include "pokemon.h"

struct WarpData
{
    s8 mapGroup;
    s8 mapNum;
    s8 warpId;
    //u8 padding;
    s16 x, y;
};

struct ItemSlot
{
    u16 itemId;
    u16 quantity;
};

// Rogue reuses Easy Chat, but these three pairs are independent of Hoenn's
// daily trend changes, sorting and record mixing. Never shuffle them.
struct RogueChatWords
{
    u16 seed[2];
    u16 campaign[2];
    u16 gameShow[2];
};

#define LINK_B_RECORDS_COUNT 5

struct LinkBattleRecord
{
    u8 name[PLAYER_NAME_LENGTH + 1];
    u16 trainerId;
    u16 wins;
    u16 losses;
    u16 draws;
};

struct LinkBattleRecords
{
    struct LinkBattleRecord entries[LINK_B_RECORDS_COUNT];
    u8 languages[LINK_B_RECORDS_COUNT];
    //u8 padding;
    u32 : 0; // Match the word-sized stride of the ARM GCC save layout.
};

struct DaycareMon
{
    struct BoxPokemon mon;
    u32 steps;
};

struct DayCare
{
    struct DaycareMon mons[DAYCARE_MON_COUNT];
    u32 offspringPersonality;
    u8 stepCounter;
    //u8 padding[3];
};

struct TrainerNameRecord
{
    u32 trainerId;
    u8 ALIGNED(2) trainerName[PLAYER_NAME_LENGTH + 1];
};

// ==========================================================================
// Save data. Keep the four roots and their EWRAM declarations together here.
// ==========================================================================
// Each of the four roots has independent flash capacity (see save.h). Only
// actual fields take EWRAM. Never add filler to reach a sector boundary.

// 1. Trainer profile, preferences and records
struct SaveBlockPlayer  /* FOUR_SAVE_BLOCKS */
{
    // Trainer identity. The ROM header exports offsets for external readers.
    u8 playerName[PLAYER_NAME_LENGTH + 1];
    u8 playerGender; // MALE, FEMALE
    u8 specialSaveWarpFlags;
    u8 playerTrainerId[TRAINER_ID_LENGTH];

    // Play clock and input preferences
    u16 playTimeHours;
    u8 playTimeMinutes;
    u8 playTimeSeconds;
    u8 playTimeVBlanks;
    u8 optionsButtonMode;  // OPTIONS_BUTTON_MODE_[NORMAL/LR/L_EQUALS_A]

    // Display, battle and sound options. The compiler aligns the next field.
    u32 optionsWindowFrameType:5; // Specifies one of the 20 decorative borders for text boxes
    u32 optionsTextSpeed:3; // OPTIONS_TEXT_SPEED_[SLOW/MID/FAST]
    u32 optionsSoundChannelBGM:4;
    u32 optionsSoundChannelSE:4;
    u32 optionsSoundChannelBattleSE:4;
    u32 optionsNicknameMode:3; // OPTIONS_NICKNAME_MODE_[ASK/ALWAYS/NEVER/RANDOM]
    u32 optionsWildBattleScene:3; // OPTIONS_BATTLE_SCENE_[...]
    u32 optionsTrainerBattleScene:3; // OPTIONS_BATTLE_SCENE_[...]
    u32 optionsBossBattleScene:3; // OPTIONS_BATTLE_SCENE_[...]
    u32 optionsLowHealthBeep:2; // OPTIONS_HEALTH_BEEP_[...]
    u32 optionsAutoRunToggle:1; // whether running is trigger by a B toggle or a hold
    u32 optionsSound:1; // OPTIONS_SOUND_[MONO/STEREO]
    u32 optionsPopupSoundOff:1;
    u32 timeOfDayVisuals:1;
    u32 seasonVisuals:1;
    u32 weatherVisuals:1;
    u32 optionsAllInnates:1; // Global override. Does not unlock individual Pokémon.  [GLOBAL_INNATES]
    u32 optionsAlwaysCatch:1; // Guarantee eligible ball throws.  [GUARANTEED_CATCH]
    u32 regionMapZoom:1; // whether the map is zoomed in
    u32 optionsKeepFainted:1; // Override release and include fainted party members at run heals.  [KEEP_FAINTED_RULES]

    // Player appearance and hub identity
    u8 titleScreenVariant;
    // One RGB555 halfword per outfit layer. Let the compiler insert the
    // alignment byte after titleScreenVariant. The fourth slot is reserved.
    u16 playerStyles[4];
    u32 playerOutfitUnlockFlags;
    u8 pokemonHubName[POKEMON_HUB_NAME_LENGTH + 1];
    struct Follower follower;

    // Pokédex, real-time clock and inventory key
    struct Pokedex pokedex;
    struct Time localTimeOffset;
    struct Time lastBerryTreeUpdate;
    u32 encryptionKey;

    // Facility and link records
    struct BattleFrontier frontier;
    struct RankingHall1P hallRecords1P[HALL_FACILITIES_COUNT][FRONTIER_LVL_MODE_COUNT][HALL_RECORDS_COUNT]; // From record mixing.
    struct RankingHall2P hallRecords2P[FRONTIER_LVL_MODE_COUNT][HALL_RECORDS_COUNT]; // From record mixing.
    u16 contestLinkResults[CONTEST_CATEGORIES_COUNT][CONTESTANT_COUNT];

    // First word of the original v9 reserve. Zero keeps all battle tweaks on.
    u32 disabledTweaks;

    // Append zero-default fields here. Reduce the pad by one word per 4 bytes.
    // Keep older fields in place. See the layout checks in src/save.c.
    u32 developmentTools; // v9 reserved word. Bits 0-2 are retired shortcut and Debug preferences.  [DEBUG_MENU_ACCESS]
    u32 padSaveBlockPlayer[126];  /* FOUR_SAVE_BLOCKS */
};

// 2. Current world, party and inventory
struct SaveBlockWorld
{
    // Overworld position, return points and map state
    struct Coords16 pos;
    struct WarpData location;
    struct WarpData continueGameWarp;
    struct WarpData dynamicWarp;
    struct WarpData lastHealLocation; // used by white-out and teleport
    struct WarpData escapeWarp; // used by Dig and Escape Rope
    u16 savedMusic;
    u16 mapLayoutId;
    u8 weather;
    u8 weatherCycleStage;
    u8 flashLevel;
    u8 objectEventTemplatesCount;
    u16 mapView[0x100];
    struct ObjectEvent objectEvents[OBJECT_EVENTS_COUNT];
    struct ObjectEventTemplate objectEventTemplates[OBJECT_EVENT_TEMPLATES_COUNT];

    // Current party and inventory. Hub originals are in SaveBlockRogue.hubReturn.
    u8 playerPartyCount;
    u8 bagSortMode;
    u8 bagCapacityUpgrades;
    struct Pokemon playerParty[PARTY_SIZE];
    u32 money;
    u16 registeredItems[MAX_REGISTERED_ITEMS];  /* REGISTERED_WHISTLE */
    struct ItemSlot pcItems[PC_ITEMS_COUNT];
    struct ItemSlot bagPockets[BAG_ITEM_CAPACITY];

    // Script progress, statistics and both redundant Pokédex seen flags
    u8 flags[NUM_FLAG_BYTES];
    u16 vars[VARS_COUNT];
    u32 gameStats[NUM_GAME_STATS];
    u8 pokedexBitFlags1[NUM_DEX_FLAG_BYTES];
    u8 pokedexBitFlags2[NUM_DEX_FLAG_BYTES];

    // Pokémon care, berries and decorations
    struct DayCare daycare;  /* DAYCARE_EXCHANGE */
    struct BerryTree berryTrees[BERRY_TREES_COUNT];
    u32 padWorldCare[78]; // e-Reader and registry space. Room decorations are still live.
    u8 playerRoomDecorations[DECOR_MAX_PLAYERS_HOUSE];
    u8 playerRoomDecorationPositions[DECOR_MAX_PLAYERS_HOUSE];
    u32 padWorldRoom[6];

    // Rogue phrases and shared Easy Chat vocabulary
    struct RogueChatWords rogueWords;
    u16 easyChatProfile[EASY_CHAT_BATTLE_WORDS_COUNT];
    u16 easyChatBattleStart[EASY_CHAT_BATTLE_WORDS_COUNT];
    u16 easyChatBattleWon[EASY_CHAT_BATTLE_WORDS_COUNT];
    u16 easyChatBattleLost[EASY_CHAT_BATTLE_WORDS_COUNT];
    u8 unlockedTrendySayings[NUM_TRENDY_SAYING_BYTES]; // Bitfield for unlockable Easy Chat words in EC_GROUP_TRENDY_SAYING

    // Reclaimed broadcast and outbreak data. Keep the trainer records in place.
    u32 padWorldEvents[245];

    // Trainer records and link data
    u32 trainerHillTimes[NUM_TRAINER_HILL_MODES];
    u16 trainerCardSpecies[PARTY_SIZE];
    struct LinkBattleRecords linkBattleRecords;
    struct TrainerNameRecord trainerNameRecords[20];
    u8 giftRibbons[GIFT_RIBBONS_COUNT];
    u8 registeredTexts[UNION_ROOM_KB_ROW_COUNT][21];

    // Append zero-default fields here. Reduce the pad by one word per 4 bytes.
    // Keep older fields in place. See the layout checks in src/save.c.
    u8 extraDexFlags[2][EXTRA_DEX_FLAG_BYTES] __attribute__((aligned(4)));
    u8 dexAlignment[2];
    struct SafariTraining safariTraining[ROGUE_SAFARI_TOTAL_MONS] __attribute__((aligned(4)));  /* SAFARI_RETENTION */
    u32 padSaveBlockWorld[53]; // 680 bytes consumed, all existing offsets retained.  [FOUR_SAVE_BLOCKS]
};

// 3. PC boxes and labels
// Change only TOTAL_BOXES_COUNT to expose more boxes. Existing save offsets
// stay fixed, including names and wallpapers. Never shrink a populated PC.
#define TOTAL_BOXES_COUNT       15  /* PC_BOX_EXPANSION */
#define PC_ORIGINAL_BOXES       15
#define PC_BOX_CAPACITY         18
#define IN_BOX_ROWS             5 // Number of rows, 6 Pokémon per row
#define IN_BOX_COLUMNS          6 // Number of columns, 5 Pokémon per column
#define IN_BOX_COUNT            (IN_BOX_ROWS * IN_BOX_COLUMNS)
#define BOX_NAME_LENGTH         8

/*
            COLUMNS
ROWS        0   1   2   3   4   5
            6   7   8   9   10  11
            12  13  14  15  16  17
            18  19  20  21  22  23
            24  25  26  27  28  29
*/

struct SaveBlockPc  /* FOUR_SAVE_BLOCKS */
{
    u8 currentBox;
    u8 boxNames[PC_ORIGINAL_BOXES][BOX_NAME_LENGTH + 1];  /* PC_BOX_EXPANSION */
    u8 boxWallpapers[PC_ORIGINAL_BOXES];
    // Box 16 starts exactly where the original v8 PC ended.
    struct BoxPokemon boxes[PC_BOX_CAPACITY][IN_BOX_COUNT];  /* MON_DATA_ACCESS */
    u8 extraNames[PC_BOX_CAPACITY - PC_ORIGINAL_BOXES][BOX_NAME_LENGTH + 1];
    u8 extraWallpapers[PC_BOX_CAPACITY - PC_ORIGINAL_BOXES];
    u32 padSaveBlockPc[22]; // 88 bytes after the three future boxes and their labels.
};

// 4. Permanent Rogue progress, run snapshot and hub return data
// These 198 quest IDs precede the campaign records in v9. New quest
// states live at the end of SaveBlockRogue, never inside this array.
#define V9_ORIGINAL_QUEST_COUNT 198  /* MASTERY_REWARDS */
#define V9_EXTRA_QUEST_CAPACITY 36
struct RogueProgress
{
    // Progress and records
    struct RogueQuestState questStates[V9_ORIGINAL_QUEST_COUNT];
    struct RogueCampaignState campaignData[ROGUE_CAMPAIGN_COUNT];
    struct AdventureReplay adventureReplay[ROGUE_ADVENTURE_REPLAY_COUNT];
    u8 monMasteryFlags[MON_MASTERY_BYTE_COUNT];

    // Each Safari entry owns its custom identity, including during compaction.
    struct RogueSafariMon safariMons[ROGUE_SAFARI_TOTAL_MONS];  /* SAFARI_RETENTION */
    struct RogueDaycarePokemon daycarePokemon[DAYCARE_SLOT_COUNT];  /* DAYCARE_EXCHANGE */
    struct UniqueMon dynamicUniquePokemon[DYNAMIC_UNIQUE_MON_COUNT];  /* UNIQUE_PC_MENU */

    // Hub construction, settings and calendar
    struct RogueHubMap hubMap;
    struct RogueDifficultyConfig difficultyConfig;
    u16 timeOfDayMinutes;
    u8 seasonCounter;
};

// Persistent fields must contain values or stable IDs, never live pointers.
// The same image is used by release and debug builds. Its header must fit
// inside one sector so the loader can check it before choosing a save slot.
struct SaveBlockRogueHeader  /* FOUR_SAVE_BLOCKS */
{
    u32 magic;
    u16 version;
    u16 imageSize;
    u16 progressSize;
    u16 restoreSize;
    u16 runSize;
    u16 pcSize;
    u16 worldSize;
    u16 playerSize;
};

// Snapshot taken once on departure. Keep this separate from the current party,
// bag and money in SaveBlockWorld so an in-run save cannot overwrite hub progress.
struct HubReturnSave  /* HUB_PARTNER_RETURN */
{
    struct Pokemon playerParty[PARTY_SIZE];
    struct ItemSlot bagItems[BAG_ITEM_CAPACITY];
    struct RogueDaycarePokemon daycarePokemon[DAYCARE_SLOT_COUNT];  /* DAYCARE_EXCHANGE */
    struct RogueDifficultyConfig difficultyConfig;
    u32 money;
    u32 playTime;
};

struct SaveBlockRogue  /* FOUR_SAVE_BLOCKS */
{
    struct SaveBlockRogueHeader header;
    struct RogueProgress progress;
    struct HubReturnSave hubReturn;  /* HUB_PARTNER_RETURN */

    // Freeze the active run before a full or frame-by-frame save. Quicksave
    // uses this same snapshot, including its single-use validity flag. Only
    // restore it to the live run after the whole slot passes validation.
    struct RogueRunData run;
    RAND_TYPE rng;
    struct RogueRideMonState ride;
    struct RogueAdvPathRoomParams roomParams;
    u8 roomType;
    bool8 hasDebug;
    struct RogueDebugConfig debug;

    // Append zero-default fields here. Reduce the pad by one word per 4 bytes.
    // Keep older fields in place. See the layout checks in src/save.c.
    struct RogueQuestState extraQuestStates[V9_EXTRA_QUEST_CAPACITY] __attribute__((aligned(4)));  /* MASTERY_REWARDS */
    struct SafariCustomization safariCustom[ROGUE_SAFARI_TOTAL_MONS];  /* SAFARI_RETENTION SAFARI_RECONSTRUCTION */
    // Kleen | Use only the final 136 reserved v9 bytes. No existing records move.
    struct RogueQuestState encounterQuestStates[4];
    u8 bossHistory[ROGUE_MAX_BOSS_COUNT][9];
    u16 bossHistoryMask;
};

// Fixed EWRAM objects, in the same order as the flash layout in save.h.
// The Assistant reads the player, world and progress pointers indirectly.
extern struct SaveBlockPlayer gSaveBlockPlayer;  /* FOUR_SAVE_BLOCKS */
extern struct SaveBlockWorld gSaveBlockWorld;
extern struct SaveBlockPc gSaveBlockPc;
extern struct SaveBlockRogue gSaveBlockRogue;

extern struct SaveBlockPlayer *gSaveBlockPlayerPtr;
extern struct SaveBlockWorld *gSaveBlockWorldPtr;
extern struct SaveBlockPc *gSaveBlockPcPtr;
extern struct RogueProgress *gRogueProgressPtr;

// The live run can change while an incremental save is being written.
extern EWRAM_DATA struct RogueRunData gRogueRun;

struct MapPosition
{
    s16 x;
    s16 y;
    s8 elevation;
};

#endif // GUARD_GLOBAL_H
