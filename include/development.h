#ifndef GUARD_DEVELOPMENT_H  /* DEBUG_MENU_ACCESS */
#define GUARD_DEVELOPMENT_H
#include "config/development.h"


// Save an opt-out. Zero-initialized v9 saves and new games get the
// default ON in a debug build. Bits 0 and 1 belong to the retired pins.
#define DEV_HIDE_DEBUG_MENU (1u << 2)
bool8 DebugMenuEnabled(void);  /* DEBUG_MENU_ACCESS */
void DebugSetMenuEnabled(bool8 enabled);
void CB2_HowToDebug(void);
void CB2_DebugBattleGuide(void);  /* BATTLE_INSPECTOR */
bool8 DebugConsumeBattleRequest(void);  /* BATTLE_INSPECTOR */
void CB2_DevelopmentLab(void);  /* ANIMATION_LAB_CONTROLS */
void CB2_DevelopmentEditor(void);
void CB2_DevelopmentUnique(void);
bool8 DevLabActive(void);  /* ANIMATION_LAB_CONTROLS */
void CB2_DevPlayback(void);
u32 DevTargetKind(void);
const u8 *DevMoveName(u16 move);

// All pages contain six consecutive fields. Three stat pages deliberately
// reuse the same row IDs so the order cannot drift between IV, EV and bonus.
enum { D_SPECIES, D_LEVEL, D_SHINY, D_GENDER, D_NATURE, D_FRIEND,
       D_SLOT, D_ABILITY, D_INNATE, D_ACTIVE, D_TYPE1, D_TYPE2,
       D_MOVE1, D_MOVE2, D_MOVE3, D_MOVE4, D_ITEM, D_BALL,
       D_HP, D_ATK, D_DEF, D_SPEED, D_SPA, D_SPD,
       D_TERA, D_GMAX, D_MET, D_MARK, D_HEAL, D_SWAP,
       D_ANIM, D_MODE, D_FROM, D_TO, D_WEATHER, D_EFFECT,
       D_USER1, D_FOE1, D_USER2, D_FOE2, D_SPARKLE, D_VARIANT,
       D_RATE, D_LOOP, D_TURN, D_FRAMES, D_PEAK, D_DELTA,
       D_PP1, D_PP2, D_PP3, D_PP4, D_MAX_IV, D_ZERO_EV,
       D_TIMER, D_RARITY, D_SOURCE1, D_SOURCE2, D_CONVERT };
enum { PROFILE, ABILITIES, MOVES, BASE, IVS, EVS, OTHER, TRAINING, SCENE, CAST, PLAY };

#if TESTING && DEV_MENU_ENABLED  /* DEBUG_MENU_ACCESS */
// Drive the same setters and validator as the menu without allocating a BG.
bool8 DevTestGuideFits(void);
void DevTestToggleDebugRequest(void);
void DevTestStart(u8 page);
bool8 DevTestUniqueStart(void);
bool8 DevTestUniqueNext(void);
u16 DevTestScrollStep(u16 frames);  /* EDITOR_FILTERS */
void DevTestSet(u8 field, u16 value);
u16 DevTestGet(u8 field);
bool8 DevTestAllowed(u8 field, u16 value);
bool8 DevTestApply(void);
bool8 DevTestMatch(u8 field, u16 id, u8 letter, u8 family, u8 type, u8 category);
#endif

// Kept outside the heap. Preview teardown frees the entire battle heap,
// including any particles whose destruction callbacks never got a turn.
struct DevScene  /* ANIMATION_LAB_CONTROLS */
{
    u16 species[4];
    u16 move, mode, attacker, target, weather, effect, speed, loop, shiny, turn, variant;
    u16 frames, peakSprites, peakTasks, extraSprites, extraTiles, posX, posY, effectX, effectY;
    bool8 stopped;
};
void DevPlayScene(struct DevScene *scene);  /* ANIMATION_LAB_CONTROLS */
void DevResumeMenu(void);
void DevBeginInput(void);
void DevSampleInput(void);
u16 DevTakeInput(void);
u16 DevMegaTarget(u16 species, u16 variant);
#endif
