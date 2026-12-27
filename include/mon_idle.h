#ifndef GUARD_MON_IDLE_H  /* IDLE_PLAYBACK */
#define GUARD_MON_IDLE_H

// Kleen | Editing a species
// Put BATTLE_IDLE(...) beside FRONT_PIC in its gen_N.h entry. The macro
// supplies the trailing comma. Omitting it leaves this species static.
// These settings are read-only ROM data. The separate frontAnimId,
// backAnimId and frontAnimFrames fields still own the send-out animation.
//
// A pose is a 64x64 image. A tick is one advance of the idle clock.
// Four pictures fit the existing battle buffers. Reusing an image in a
// longer sequence costs no extra tiles. See the constructors below.
enum IdlePlayback  /* IDLE_PLAYBACK */
{
    IDLE_NONE,              // No pose or coordinate animation for this view.
    IDLE_FORWARD,           // 1 2 3 4, then repeat.
    IDLE_RETURN,            // 1 2 3 4 3 2, with longer holds at 1 and 4.
    IDLE_PAIRS,             // Flicker between pairs of flame poses (16 steps).
    // Steady holds starting at rest, in display frames. Front 21/13/16/14,
    // back 24/15/18/15. With wingBeat set, use 10/7/8/7 instead.
    IDLE_BREATHING,
    IDLE_TIMED_POSES,       // Explicit list with its own hold for each step.
    IDLE_COORDINATES_ONLY,  // Move the existing picture without decoding tiles.  [IDLE_MOTION_PATHS]
    IDLE_FLOATING_GLYPH,    // Generate four shifted copies of the loaded glyph.
};

// Offsets are measured in pixels from the resting position. Positive Y
// points down. Each path has 48 points. At the default 2 display frames
// per point a full trip lasts 96 frames, independent of the pose clock.
enum IdlePath  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
{
    IDLE_STILL,                // No displacement.
    IDLE_WIDE_FIGURE_EIGHT,    // +/-6 horizontally and +/-3 vertically.
    IDLE_FIGURE_EIGHT,         // +/-5 horizontally and +/-2 vertically.
    IDLE_HOVER,                // Rise up to 3 pixels and settle.
    IDLE_SWAY,                 // +/-4 horizontally and +/-1 vertically.
    IDLE_SMALL_FIGURE_EIGHT,   // +/-3 horizontally and +/-2 vertically.
    IDLE_U_SHAPE,              // +/-6 horizontally, ends 3 pixels above center.
    IDLE_PATH_COUNT,
};

// Custom steps use artist-facing pose numbers 1..4. Each hold is 1..255
// ticks. Adjacent steps may repeat the same pose. The first step must be
// pose 1 (rest), whose hold also applies when resuming after a move.
struct IdleStep  /* IDLE_PLAYBACK */
{
    u8 pose;
    u8 frames;
};

struct IdleSequence
{
    const struct IdleStep *steps;
    const u32 *finish; // Optional replacement for slot 1 during idle only.
    u8 count;
};

struct IdleView  /* IDLE_PLAYBACK */
{
    const u32 *sheet; // Packed extension matching this exact base picture.
    const struct IdleSequence *sequence;
    u8 playback;
    u8 framesPerPose;
    u8 path:7;
    // Kleen | A back with no left margin can start its figure eight
    // at the left tip in the far-left doubles slot. Other slots stay centered.
    u8 startAtLeftTip:1;
    u8 framesPerPoint:5; // 0 selects 2. Use 1..31 for a different path speed.  [IDLE_MOTION_PATHS]
    u8 wingBeat:1;       // Use wing timing for breathing and a quick menu restart.
    u8 drawSpots:1;      // Decode clean tiles before adding personality spots.
    u8 narrowLeft:1;     // Limit left travel to 3 px at the left screen edge.
};

struct SpeciesIdle  /* IDLE_PLAYBACK */
{
    struct IdleView front;
    struct IdleView back;
    // A separate female base needs its own matching delta. Omit these
    // when the artwork is shared. A missing separate view stays static.
    const struct IdleView *frontFemale;
    const struct IdleView *backFemale;

    // Periodic effects run alongside both pose and path clocks. Zero
    // disables them. ANIM_GLOW_BLACK is the supported effect. Its pulse
    // lasts 129 display frames. The interval is start-to-start in eligible
    // idle frames (129..65407), so 400 means roughly once every 6.7 s.
    u16 periodicAnimationInterval;  /* DARKRAI_PULSE */
    u8 periodicAnimation;

    // enemyMonElevation in the species entry enables the opponent shadow.
    // followShadow tracks X only. shadowDrop lowers just the shadow.
    // The two ground offsets lower both sprite and shadow to keep tall
    // pictures in bounds. Set both explicitly if both slots need room.
    bool8 followShadow;
    u8 shadowDrop;
    u8 groundOffset;       // Singles, viewer and lower doubles slot.
    u8 upperGroundOffset;  // Higher opponent slot in doubles.
};

// Kleen | Initializers for the generation headers. A species without an
// idle costs only a null pointer. No species-indexed fallback tables.
#define BATTLE_IDLE(...) .idle = &(const struct SpeciesIdle){ __VA_ARGS__ },  /* IDLE_PLAYBACK */
#define IDLE_VARIANT(...) (&(const struct IdleView){ __VA_ARGS__ })

// Base holds fit in five bits. Reject zero or truncation at compile time.
// IDLE_BACK_AND_FORTH(10) holds 1 and 4 for 15 ticks, the others for 10.
// IDLE_FORWARD_LOOP(10) holds each pose for 10. IDLE_ALTERNATING_PAIRS(3)
// changes flames every 3 ticks but changes body position only every 24.
#define IDLE_HOLD(n) ((n) + 0 * sizeof(char[(n) >= 1 && (n) <= 31 ? 1 : -1]))
#define IDLE_FORWARD_LOOP(n)      .playback = IDLE_FORWARD, .framesPerPose = IDLE_HOLD(n)
#define IDLE_BACK_AND_FORTH(n)    .playback = IDLE_RETURN,  .framesPerPose = IDLE_HOLD(n)
#define IDLE_ALTERNATING_PAIRS(n) .playback = IDLE_PAIRS,   .framesPerPose = IDLE_HOLD(n)  /* IDLE_PLAYBACK */

// IDLE_TIMELINE(finish, {pose, frames}, ...) accepts 1..64 steps.
// Use NULL for finish to keep the ordinary second entry picture.
// Front timeline poses 1,2,3,4 map to tile slots 0,2,3,1. Back poses
// map to 0,1,2,3. A finish replaces the entry picture in slot 1 on
// display only. Forward-loop front sheets instead use slots 0,2,1,3.
#define IDLE_STEP_COUNT(...) (sizeof((const struct IdleStep[]){ __VA_ARGS__ }) / sizeof(struct IdleStep))
#define IDLE_TIMELINE(lastPic, ...)                                      \
    .playback = IDLE_TIMED_POSES,                                        \
    .sequence = &(const struct IdleSequence){                            \
        .steps = (const struct IdleStep[]){ __VA_ARGS__ },                \
        .finish = (lastPic),                                             \
        .count = IDLE_STEP_COUNT(__VA_ARGS__)                            \
               + 0 * sizeof(char[IDLE_STEP_COUNT(__VA_ARGS__) >= 1       \
                              && IDLE_STEP_COUNT(__VA_ARGS__) <= 64 ? 1 : -1]), \
    }

struct BattlerIdle;  /* IDLE_PLAYBACK */
struct IdleMotion;  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
struct Sprite;

// The original picture must already be present in a four-pose buffer.
void InitMonIdle(struct BattlerIdle *idle, u32 *slot, u32 species, u8 gender, bool32 front, u32 personality);  /* IDLE_PLAYBACK */
void DrawSpindaPoseSpots(u32 personality, u8 *dest, u32 pose);
void UpdateMenuMonIdle(struct BattlerIdle *idle, struct Sprite *sprite, bool32 front, bool32 paused);  /* IDLE_PLAYBACK */

void InitIdleMotion(struct IdleMotion *motion, u32 species, bool32 front, u8 gender);  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
u32 GetBattlerBackMinY(u32 position, u32 species, u32 x);  /* IDLE_PLAYBACK */
u8 GetHoverShadowDrop(u16 species);
u8 GetHoverGroundOffset(bool32 higherSlot, u16 species);
s16 GetIdleShadowOffset(const struct IdleMotion *motion);  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
// Kleen | The PC portrait must fit a 64x64 panel even at the path extremes.
struct MenuIdleBounds
{
    s8 left, right, top, bottom;
};
void MeasureMenuIdleBounds(struct MenuIdleBounds *bounds, const struct BattlerIdle *idle, const u32 *slot);
void BuildBoxMonOamBuffer(struct IdleMotion *motion, struct Sprite *sprite, const struct MenuIdleBounds *bounds);
void BuildMenuMonOamBuffer(struct IdleMotion *front, struct Sprite *frontSprite,  /* IDLE_PLAYBACK IDLE_MOTION_PATHS */
                           struct IdleMotion *back, struct Sprite *backSprite);

#endif
