#include "global.h"
#include "battle_anim.h"
#include "scanline_effect.h"
#include "task.h"
#include "trig.h"
#include "constants/rgb.h"

static void AnimDragonDanceOrb_Step(struct Sprite *);
static void AnimOverheatFlame_Step(struct Sprite *);
static void AnimTask_DragonDanceWaver_Step(u8);
static void UpdateDragonDanceScanlineEffect(struct Task *);
static void AnimDragonRushStep(struct Sprite *sprite);
static void AnimSpinningDracoMeteor(struct Sprite *sprite);
static void AnimSpinningDracoMeteorFinish(struct Sprite *sprite);
static void AnimDracoMeteorRock_Step(struct Sprite *sprite);

EWRAM_DATA static u16 sUnusedOverheatData[7] = {0};

static const union AnimCmd sAnim_OutrageOverheatFire_0[] =
{
    ANIMCMD_FRAME(0, 4),
    ANIMCMD_FRAME(16, 4),
    ANIMCMD_FRAME(32, 4),
    ANIMCMD_FRAME(48, 4),
    ANIMCMD_FRAME(64, 4),
    ANIMCMD_JUMP(0),
};

static const union AnimCmd *const sAnims_OutrageOverheatFire[] =
{
    sAnim_OutrageOverheatFire_0,
};

const struct SpriteTemplate gOutrageFlameSpriteTemplate =
{
    .tileTag = ANIM_TAG_SMALL_EMBER,
    .paletteTag = ANIM_TAG_SMALL_EMBER,
    .oam = &gOamData_AffineOff_ObjNormal_32x32,
    .anims = sAnims_OutrageOverheatFire,
    .images = NULL,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = AnimOutrageFlame,
};

static const union AnimCmd sAnim_DragonBreathFire_0[] =
{
    ANIMCMD_FRAME(16, 3),
    ANIMCMD_FRAME(32, 3),
    ANIMCMD_FRAME(48, 3),
    ANIMCMD_JUMP(0),
};

static const union AnimCmd sAnim_DragonBreathFire_1[] =
{
    ANIMCMD_FRAME(16, 3, .vFlip = TRUE, .hFlip = TRUE),
    ANIMCMD_FRAME(32, 3, .vFlip = TRUE, .hFlip = TRUE),
    ANIMCMD_FRAME(48, 3, .vFlip = TRUE, .hFlip = TRUE),
    ANIMCMD_JUMP(0),
};

const union AnimCmd *const gAnims_DragonBreathFire[] =
{
    sAnim_DragonBreathFire_0,
    sAnim_DragonBreathFire_1,
};

static const union AffineAnimCmd sAffineAnim_DragonBreathFire_0[] =
{
    AFFINEANIMCMD_FRAME(0x50, 0x50, 127, 0),
    AFFINEANIMCMD_FRAME(0xD, 0xD, 0, 100),
    AFFINEANIMCMD_END,
};

static const union AffineAnimCmd sAffineAnim_DragonBreathFire_1[] =
{
    AFFINEANIMCMD_FRAME(0x50, 0x50, 0, 0),
    AFFINEANIMCMD_FRAME(0xD, 0xD, 0, 100),
    AFFINEANIMCMD_END,
};

const union AffineAnimCmd *const gAffineAnims_DragonBreathFire[] =
{
    sAffineAnim_DragonBreathFire_0,
    sAffineAnim_DragonBreathFire_1,
};

const struct SpriteTemplate gDragonBreathFireSpriteTemplate =
{
    .tileTag = ANIM_TAG_SMALL_EMBER,
    .paletteTag = ANIM_TAG_SMALL_EMBER,
    .oam = &gOamData_AffineDouble_ObjNormal_32x32,
    .anims = gAnims_DragonBreathFire,
    .images = NULL,
    .affineAnims = gAffineAnims_DragonBreathFire,
    .callback = AnimDragonFireToTarget,
};

static const union AnimCmd sAnim_DragonRageFirePlume[] =
{
    ANIMCMD_FRAME(0, 5),
    ANIMCMD_FRAME(16, 5),
    ANIMCMD_FRAME(32, 5),
    ANIMCMD_FRAME(48, 5),
    ANIMCMD_FRAME(64, 5),
    ANIMCMD_END,
};

const union AnimCmd *const gAnims_DragonRageFirePlume[] =
{
    sAnim_DragonRageFirePlume,
};

const struct SpriteTemplate gDragonRageFirePlumeSpriteTemplate =
{
    .tileTag = ANIM_TAG_FIRE_PLUME,
    .paletteTag = ANIM_TAG_FIRE_PLUME,
    .oam = &gOamData_AffineOff_ObjNormal_32x32,
    .anims = gAnims_DragonRageFirePlume,
    .images = NULL,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = AnimDragonRageFirePlume,
};

static const union AnimCmd sAnim_DragonRageFire[] =
{
    ANIMCMD_FRAME(16, 3),
    ANIMCMD_FRAME(32, 3),
    ANIMCMD_FRAME(48, 3),
    ANIMCMD_JUMP(0),
};

const union AnimCmd *const gAnims_DragonRageFire[] =
{
    sAnim_DragonRageFire,
    sAnim_DragonRageFire,
};

static const union AffineAnimCmd sAffineAnim_DragonRageFire_0[] =
{
    AFFINEANIMCMD_FRAME(0x64, 0x64, 127, 1),
    AFFINEANIMCMD_END,
};

static const union AffineAnimCmd sAffineAnim_DragonRageFire_1[] =
{
    AFFINEANIMCMD_FRAME(0x64, 0x64, 0, 1),
    AFFINEANIMCMD_END,
};

const union AffineAnimCmd *const gAffineAnims_DragonRageFire[] =
{
    sAffineAnim_DragonRageFire_0,
    sAffineAnim_DragonRageFire_1,
};

const struct SpriteTemplate gDragonRageFireSpitSpriteTemplate =
{
    .tileTag = ANIM_TAG_SMALL_EMBER,
    .paletteTag = ANIM_TAG_SMALL_EMBER,
    .oam = &gOamData_AffineDouble_ObjNormal_32x32,
    .anims = gAnims_DragonRageFire,
    .images = NULL,
    .affineAnims = gAffineAnims_DragonRageFire,
    .callback = AnimDragonFireToTarget,
};

const struct SpriteTemplate gDragonDanceOrbSpriteTemplate =
{
    .tileTag = ANIM_TAG_HOLLOW_ORB,
    .paletteTag = ANIM_TAG_HOLLOW_ORB,
    .oam = &gOamData_AffineOff_ObjNormal_16x16,
    .anims = gDummySpriteAnimTable,
    .images = NULL,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = AnimDragonDanceOrb,
};

const struct SpriteTemplate gOverheatFlameSpriteTemplate =
{
    .tileTag = ANIM_TAG_SMALL_EMBER,
    .paletteTag = ANIM_TAG_SMALL_EMBER,
    .oam = &gOamData_AffineOff_ObjNormal_32x32,
    .anims = sAnims_OutrageOverheatFire,
    .images = NULL,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = AnimOverheatFlame,
};

// Draco Meteor Rocks
const struct SpriteTemplate gDracoMeteorRocksSpriteTemplate =
{
    .tileTag = ANIM_TAG_ROCKS,
    .paletteTag = ANIM_TAG_FAIRY_LOCK_CHAINS,
    .oam = &gOamData_AffineNormal_ObjNormal_32x32,
    .anims = gDummySpriteAnimTable,
    .images = NULL,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = AnimDracoMeteorRock,
};

// Draco Meteor Tail
const struct SpriteTemplate gDracoMeteorTailSpriteTemplate =
{
    .tileTag = ANIM_TAG_WATER_GUN,
    .paletteTag = ANIM_TAG_WATER_GUN,
    .oam = &gOamData_AffineDouble_ObjBlend_16x16,
    .anims = gDummySpriteAnimTable,
    .images = NULL,
    .affineAnims = sSpriteAffineAnimTable_HydroCannonBall,
    .callback = AnimDracoMeteorRock,
};

const union AnimCmd gDragonRushAnimCmds[] =
{
    ANIMCMD_FRAME(0, 4),
    ANIMCMD_FRAME(64, 4),
    ANIMCMD_END,
};

const union AnimCmd *const gDragonRushAnimTable[] =
{
    gDragonRushAnimCmds,
};

const union AffineAnimCmd gDragonRushAffineanimCmds1[] =
{
    AFFINEANIMCMD_FRAME(0x100, 0x100, 0, 0),
    AFFINEANIMCMD_FRAME(0, 0, -4, 8),
    AFFINEANIMCMD_END,
};

const union AffineAnimCmd gDragonRushAffineanimCmds2[] =
{
    AFFINEANIMCMD_FRAME(-0x100, 0x100, 0, 0),
    AFFINEANIMCMD_FRAME(0, 0, 4, 8),
    AFFINEANIMCMD_END,
};

const union AffineAnimCmd *const gDragonRushAffineAnimTable[] =
{
    gDragonRushAffineanimCmds1,
    gDragonRushAffineanimCmds2,
};

const union AnimCmd gDracoMeteorAnimTable[] =
{
    ANIMCMD_FRAME(0, 1),
    ANIMCMD_END,
};

const union AnimCmd *const gDracoMeteorAnimCmd[] =
{
    gDracoMeteorAnimTable,
};

const union AffineAnimCmd gDracoMeteorAffineAnimCmd[] =
{
    AFFINEANIMCMD_FRAME(0x100, 0x100, 0, 0),
    AFFINEANIMCMD_FRAME(0xFFF8, 0xFFF8, 20, 1),
    AFFINEANIMCMD_JUMP(1),
};

const union AffineAnimCmd *const gDracoMeteorAffineAnims[] =
{
    gDracoMeteorAffineAnimCmd,
};

const struct SpriteTemplate gDragonRushSpriteTemplate =
{
    .tileTag = ANIM_TAG_SLAM_HIT_2,
    .paletteTag = ANIM_TAG_RED_HEART,
    .oam = &gOamData_AffineNormal_ObjNormal_64x64,
    .anims = gDragonRushAnimTable,
    .images = NULL,
    .affineAnims = gDragonRushAffineAnimTable,
    .callback = AnimDragonRushStep,
};

const struct SpriteTemplate gDracoMetorSpriteTemplate =
{
    .tileTag = ANIM_TAG_IMPACT,
    .paletteTag = ANIM_TAG_IMPACT,
    .oam = &gOamData_AffineDouble_ObjNormal_32x32,
    .anims = gDracoMeteorAnimCmd,
    .images = NULL,
    .affineAnims = gDracoMeteorAffineAnims,
    .callback = AnimSpinningDracoMeteor,
};

const struct SpriteTemplate gDragonPulseSpriteTemplate =
{
    .tileTag = ANIM_TAG_DRAGON_PULSE,
    .paletteTag = ANIM_TAG_DRAGON_PULSE,
    .oam = &gOamData_AffineOff_ObjNormal_16x32,
    .anims = gDummySpriteAnimTable,
    .images = NULL,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = TranslateAnimSpriteToTargetMonLocation,
};

static void AnimDragonRushStep(struct Sprite *sprite)
{
    // These two cases are identical.
    if (GetBattlerSide(gBattleAnimTarget) == B_SIDE_PLAYER)
    {
        sprite->data[1] += sprite->data[0];
        sprite->data[1] &= 0xFF;
    }
    else
    {
        sprite->data[1] += sprite->data[0];
        sprite->data[1] &= 0xFF;
    }

    sprite->x2 = Cos(sprite->data[1], 20);
    sprite->y2 = Sin(sprite->data[1], 20);
    if (sprite->animEnded)
        DestroyAnimSprite(sprite);

    sprite->data[2]++;
}

static void AnimSpinningDracoMeteorFinish(struct Sprite *sprite)
{
    StartSpriteAffineAnim(sprite, 0);
    sprite->affineAnimPaused = 1;
    sprite->data[0] = 20;

    sprite->callback = WaitAnimForDuration;
    StoreSpriteCallbackInData6(sprite, DestroyAnimSprite);
}

static void AnimSpinningDracoMeteor(struct Sprite *sprite)
{
    InitSpritePosToAnimTarget(sprite, TRUE);
    StartSpriteAnim(sprite, gBattleAnimArgs[2]);
    sprite->data[0] = gBattleAnimArgs[3];

    sprite->callback = WaitAnimForDuration;
    StoreSpriteCallbackInData6(sprite, AnimSpinningDracoMeteorFinish);
}

void AnimOutrageFlame(struct Sprite *sprite)
{
    sprite->x = GetBattlerSpriteCoord(gBattleAnimAttacker, BATTLER_COORD_X_2);
    sprite->y = GetBattlerSpriteCoord(gBattleAnimAttacker, BATTLER_COORD_Y_PIC_OFFSET);
    if (GetBattlerSide(gBattleAnimAttacker) != B_SIDE_PLAYER)
    {
        sprite->x -= gBattleAnimArgs[0];
        gBattleAnimArgs[3] = -gBattleAnimArgs[3];
        gBattleAnimArgs[4] = -gBattleAnimArgs[4];
    }
    else
    {
        sprite->x += gBattleAnimArgs[0];
    }

    sprite->y += gBattleAnimArgs[1];
    sprite->data[0] = gBattleAnimArgs[2];
    sprite->data[1] = gBattleAnimArgs[3];
    sprite->data[3] = gBattleAnimArgs[4];
    sprite->data[5] = gBattleAnimArgs[5];
    sprite->invisible = TRUE;
    StoreSpriteCallbackInData6(sprite, DestroySpriteAndMatrix);
    sprite->callback = TranslateSpriteLinearAndFlicker;
}

static void StartDragonFireTranslation(struct Sprite *sprite)
{
    SetSpriteCoordsToAnimAttackerCoords(sprite);
    sprite->data[2] = GetBattlerSpriteCoord(gBattleAnimTarget, BATTLER_COORD_X_2);
    sprite->data[4] = GetBattlerSpriteCoord(gBattleAnimTarget, BATTLER_COORD_Y_PIC_OFFSET);
    if (GetBattlerSide(gBattleAnimAttacker) != B_SIDE_PLAYER)
    {
        sprite->x -= gBattleAnimArgs[1];
        sprite->y += gBattleAnimArgs[1];
        sprite->data[2] -= gBattleAnimArgs[2];
        sprite->data[4] += gBattleAnimArgs[3];
    }
    else
    {
        sprite->x += gBattleAnimArgs[0];
        sprite->y += gBattleAnimArgs[1];
        sprite->data[2] += gBattleAnimArgs[2];
        sprite->data[4] += gBattleAnimArgs[3];
        StartSpriteAnim(sprite, 1);
    }

    sprite->data[0] = gBattleAnimArgs[4];
    sprite->callback = StartAnimLinearTranslation;
    StoreSpriteCallbackInData6(sprite, DestroySpriteAndMatrix);
}

void AnimDragonRageFirePlume(struct Sprite *sprite)
{
    if (gBattleAnimArgs[0] == 0)
    {
        sprite->x = GetBattlerSpriteCoord(gBattleAnimAttacker, BATTLER_COORD_X);
        sprite->y = GetBattlerSpriteCoord(gBattleAnimAttacker, BATTLER_COORD_Y);
    }
    else
    {
        sprite->x = GetBattlerSpriteCoord(gBattleAnimTarget, BATTLER_COORD_X);
        sprite->y = GetBattlerSpriteCoord(gBattleAnimTarget, BATTLER_COORD_Y);
    }

    SetAnimSpriteInitialXOffset(sprite, gBattleAnimArgs[1]);
    sprite->y += gBattleAnimArgs[2];
    sprite->callback = RunStoredCallbackWhenAnimEnds;
    StoreSpriteCallbackInData6(sprite, DestroySpriteAndMatrix);
}

// For Dragon Breath and Dragon Rage
void AnimDragonFireToTarget(struct Sprite *sprite)
{
    if (GetBattlerSide(gBattleAnimAttacker) != B_SIDE_PLAYER)
        StartSpriteAffineAnim(sprite, 1);

    StartDragonFireTranslation(sprite);
}

void AnimDragonDanceOrb(struct Sprite *sprite)
{
    u16 r5;
    u16 r0;
    sprite->x = GetBattlerSpriteCoord(gBattleAnimAttacker, BATTLER_COORD_X_2);
    sprite->y = GetBattlerSpriteCoord(gBattleAnimAttacker, BATTLER_COORD_Y_PIC_OFFSET);
    sprite->data[4] = 0;
    sprite->data[5] = 1;
    sprite->data[6] = gBattleAnimArgs[0];
    r5 = GetBattlerSpriteCoordAttr(gBattlerAttacker, BATTLER_COORD_ATTR_HEIGHT);
    r0 = GetBattlerSpriteCoordAttr(gBattlerAttacker, BATTLER_COORD_ATTR_WIDTH);
    if (r5 > r0)
        sprite->data[7] = r5 / 2;
    else
        sprite->data[7] = r0 / 2;
    sprite->x2 = Cos(sprite->data[6], sprite->data[7]);
    sprite->y2 = Sin(sprite->data[6], sprite->data[7]);
    sprite->callback = AnimDragonDanceOrb_Step;
}

static void AnimDragonDanceOrb_Step(struct Sprite *sprite)
{
    switch (sprite->data[0])
    {
    case 0:
        sprite->data[6] = (sprite->data[6] - sprite->data[5]) & 0xFF;
        sprite->x2 = Cos(sprite->data[6], sprite->data[7]);
        sprite->y2 = Sin(sprite->data[6], sprite->data[7]);
        if (++sprite->data[4] > 5)
        {
            sprite->data[4] = 0;
            if (sprite->data[5] <= 15 && ++sprite->data[5] > 15)
                sprite->data[5] = 16;
        }
        if (++sprite->data[3] > 0x3C)
        {
            sprite->data[3] = 0;
            sprite->data[0]++;
        }
        break;
    case 1:
        sprite->data[6] = (sprite->data[6] - sprite->data[5]) & 0xFF;
        if (sprite->data[7] <= 0x95 && (sprite->data[7] += 8) > 0x95)
            sprite->data[7] = 0x96;
        sprite->x2 = Cos(sprite->data[6], sprite->data[7]);
        sprite->y2 = Sin(sprite->data[6], sprite->data[7]);
        if (++sprite->data[4] > 5)
        {
            sprite->data[4] = 0;
            if (sprite->data[5] <= 15 && ++sprite->data[5] > 15)
                sprite->data[5] = 16;
        }
        if (++sprite->data[3] > 20)
            DestroyAnimSprite(sprite);
        break;
    }
}

// Wavers the attacker back and forth. Progressing vertical wave of scanline shifts
// Used by Dragon Dance
// Kleen | Dragon Dance, Quiver Dance, Natural Gift and Lunar Dance share this ripple.
// Each screen row gets its own horizontal offset on the attacker's background layer.
void AnimTask_DragonDanceWaver(u8 taskId)
{
    struct ScanlineEffectParams scanlineParams;
    struct Task *task = &gTasks[taskId];
    u16 i;
    const struct Sprite *sprite = &gSprites[gBattlerSpriteIds[gBattleAnimAttacker]];
    s16 top = sprite->y + sprite->y2 - MON_PIC_HEIGHT / 2;
    s16 oldStart = GetBattlerYCoordWithElevation(gBattleAnimAttacker) - MON_PIC_HEIGHT / 2;

    if (GetBattlerSpriteBGPriorityRank(gBattleAnimAttacker) == 1)
    {
        scanlineParams.dmaDest = &REG_BG1HOFS;
        task->data[2] = gBattle_BG1_X;
    }
    else
    {
        scanlineParams.dmaDest = &REG_BG2HOFS;
        task->data[2] = gBattle_BG2_X;
    }

    scanlineParams.dmaControl = SCANLINE_EFFECT_DMACNT_16BIT;
    scanlineParams.initState = 1;
    scanlineParams.unused9 = 0;
    // Kleen | MoveBattlerSpriteToBG places the picture using the live sprite position.
    // The usual battle position can be several rows higher, leaving the feet outside
    // the wave. Use the actual 64 rows and clip them to the screen before indexing.
    task->data[3] = max(0, top);
    task->data[4] = min(DISPLAY_HEIGHT - 1, top + MON_PIC_HEIGHT - 1);

    // Keep the original wave phase on rows that were already drawn correctly.
    // UpdateDragonDanceScanlineEffect advances eight sine steps per screen row.
    task->data[5] = ((task->data[3] - max(0, oldStart)) * 8) & 0xFF;

    // DMA reads every visible row, alternating buffers each frame. Give both
    // buffers the layer's normal horizontal position outside the moving band.
    for (i = 0; i < DISPLAY_HEIGHT; i++)
    {
        gScanlineEffectRegBuffers[0][i] = task->data[2];
        gScanlineEffectRegBuffers[1][i] = task->data[2];
    }

    ScanlineEffect_SetParams(scanlineParams);
    task->func = AnimTask_DragonDanceWaver_Step;
}

static void AnimTask_DragonDanceWaver_Step(u8 taskId)
{
    struct Task *task = &gTasks[taskId];
    switch (task->data[0])
    {
    case 0:
        if (++task->data[7] > 1)
        {
            task->data[7] = 0;
            if (++task->data[6] == 3)
                task->data[0]++;
        }
        UpdateDragonDanceScanlineEffect(task);
        break;
    case 1:
        if (++task->data[1] > 0x3C)
            task->data[0]++;
        UpdateDragonDanceScanlineEffect(task);
        break;
    case 2:
        if (++task->data[7] > 1)
        {
            task->data[7] = 0;
            if (--task->data[6] == 0)
                task->data[0]++;
        }
        UpdateDragonDanceScanlineEffect(task);
        break;
    case 3:
        gScanlineEffect.state = 3;
        task->data[0]++;
        break;
    case 4:
        DestroyAnimVisualTask(taskId);
        break;
    }
}

static void UpdateDragonDanceScanlineEffect(struct Task *task)
{
    u16 sineIndex = task->data[5];
    u16 i;
    for (i = task->data[3]; i <= task->data[4]; i++)
    {
        gScanlineEffectRegBuffers[gScanlineEffect.srcBuffer][i] = ((gSineTable[sineIndex] * task->data[6]) >> 7) + task->data[2];
        sineIndex = (sineIndex + 8) & 0xFF;
    }

    task->data[5] = (task->data[5] + 9) & 0xFF;
}

void AnimOverheatFlame(struct Sprite *sprite)
{
    int i;
    int yAmplitude = (gBattleAnimArgs[2] * 3) / 5;
    sprite->x = GetBattlerSpriteCoord(gBattleAnimAttacker, BATTLER_COORD_X_2);
    sprite->y = GetBattlerSpriteCoord(gBattleAnimAttacker, BATTLER_COORD_Y_PIC_OFFSET) + gBattleAnimArgs[4];
    sprite->data[1] = Cos(gBattleAnimArgs[1], gBattleAnimArgs[2]);
    sprite->data[2] = Sin(gBattleAnimArgs[1], yAmplitude);
    sprite->x += sprite->data[1] * gBattleAnimArgs[0];
    sprite->y += sprite->data[2] * gBattleAnimArgs[0];
    sprite->data[3] = gBattleAnimArgs[3];
    sprite->callback = AnimOverheatFlame_Step;
    for (i = 0; i < 7; i++)
        sUnusedOverheatData[i] = sprite->data[i];
}

static void AnimOverheatFlame_Step(struct Sprite *sprite)
{
    sprite->data[4] += sprite->data[1];
    sprite->data[5] += sprite->data[2];
    sprite->x2 = sprite->data[4] / 10;
    sprite->y2 = sprite->data[5] / 10;
    if (++sprite->data[0] > sprite->data[3])
        DestroyAnimSprite(sprite);
}

void AnimDracoMeteorRock(struct Sprite *sprite)
{
	if (GetBattlerSide(gBattleAnimTarget) == B_SIDE_PLAYER)
	{
		sprite->data[0] = sprite->x - gBattleAnimArgs[0];
		sprite->data[2] = sprite->x - gBattleAnimArgs[2];
	}
	else
	{
		sprite->data[0] = sprite->x + gBattleAnimArgs[0];
		sprite->data[2] = sprite->x + gBattleAnimArgs[2];
	}

	sprite->data[1] = sprite->y + gBattleAnimArgs[1];
	sprite->data[3] = sprite->y + gBattleAnimArgs[3];
	sprite->data[4] = gBattleAnimArgs[4];

	sprite->data[6] = gBattleAnimArgs[2];
	sprite->data[7] = gBattleAnimArgs[3];

	sprite->x = sprite->data[0];
	sprite->y = sprite->data[1];
	sprite->callback = AnimDracoMeteorRock_Step;
}

static void AnimDracoMeteorRock_Step(struct Sprite *sprite)
{
	sprite->x2 = ((sprite->data[2] - sprite->data[0]) * sprite->data[5]) / sprite->data[4];
	sprite->y2 = ((sprite->data[3] - sprite->data[1]) * sprite->data[5]) / sprite->data[4];

	if (sprite->data[5] == sprite->data[4])
		DestroyAnimSprite(sprite);

	sprite->data[5]++;
}

// Fickle Beam. Use the existing gold orb and the last (gold) straight-beam
// frame. The animation script owns the sheets. Each live particle owns only
// its sprite and, when needed, a matrix returned by DestroyAnimSprite.
static void FickleBeamOrb(struct Sprite *sprite);  /* FICKLE_BEAM_ROLL */
static void FickleBeamRay(struct Sprite *sprite);  /* FICKLE_BEAM_ROLL */
static void FickleBeamSpark(struct Sprite *sprite);  /* FICKLE_BEAM_ROLL */

#define FICKLE_PARTICLE(tag, func) { .tileTag = tag, .paletteTag = tag, \
    .oam = &gOamData_AffineOff_ObjNormal_16x16, .anims = gDummySpriteAnimTable, \
    .affineAnims = gDummySpriteAffineAnimTable, .callback = func }
static const struct SpriteTemplate sFickleOrb = FICKLE_PARTICLE(ANIM_TAG_ORBS, FickleBeamOrb);  /* ANIMATION_RESOURCES FICKLE_BEAM_ROLL */
static const struct SpriteTemplate sFickleRay = FICKLE_PARTICLE(ANIM_TAG_STRAIGHT_BEAM, FickleBeamRay);
static const struct SpriteTemplate sFickleSpark = FICKLE_PARTICLE(ANIM_TAG_GOLD_STARS, FickleBeamSpark);
#undef FICKLE_PARTICLE

// Kleen | The GBA has a limited number of sprites and transformation matrices. If either
// runs out, drop this particle cleanly. Count it as active only once setup has succeeded.
static struct Sprite *NewFickleParticle(const struct SpriteTemplate *template, s16 x, s16 y)
{
    u8 id, matrix;
    struct Sprite *sprite;
    if (GetSpriteTileStartByTag(template->tileTag) == 0xFFFF || IndexOfSpritePaletteTag(template->paletteTag) == 0xFF)
        return NULL;
    id = CreateSprite(template, x, y, template == &sFickleRay ? 3 : 2);  /* FICKLE_BEAM_ROLL */
    if (id == MAX_SPRITES)
        return NULL;
    sprite = &gSprites[id];
    sprite->oam.priority = 1;
    if (template != &sFickleSpark)
    {
        matrix = AllocOamMatrix();
        if (matrix == 0xFF)
        {
            DestroySprite(sprite);
            return NULL;
        }
        sprite->oam.affineMode = ST_OAM_AFFINE_DOUBLE;
        sprite->oam.matrixNum = matrix;
        CalcCenterToCornerVec(sprite, sprite->oam.shape, sprite->oam.size, sprite->oam.affineMode);
        sprite->oam.tileNum += 8;
    }
    gAnimVisualTaskCount++;  /* ANIMATION_RESOURCES */
    return sprite;
}

// Six satellites spiral into firing positions around the central head.
// Kleen | The central orb stays on the firing point. The six outer orbs use sine and cosine
// to move around a circle of radius 23. Increasing the angle changes where an orb is on the
// circle.
static void FickleBeamOrb(struct Sprite *sprite)  /* FICKLE_BEAM_ROLL */
{
    s16 t = sprite->data[0]++;
    s16 scale;
    if (t >= sprite->data[1])
    {
        DestroyAnimSprite(sprite);
        return;
    }
    if (sprite->data[2])
    {
        u8 angle = sprite->data[3] + max(0, 30 - t) * 2;
        sprite->x2 = Cos(angle, 23);
        sprite->y2 = Sin(angle, 23);
    }
    scale = (sprite->data[2] ? 340 : 208) + max(0, 15 - t) * 36 + Sin((u8)(t * 12), 32);
    // Kleen | A GBA affine matrix maps screen pixels back into the source picture. A value
    // of 256 means normal size. Larger numbers make the orb appear smaller, so reducing the
    // value grows the orb.
    SetOamMatrix(sprite->oam.matrixNum, scale, 0, 0, scale);
}

// Kleen | The center beam is made of fixed strips that become visible in order. The outer
// rays move along a line and repeat the trip every ten frames.
static void FickleBeamRay(struct Sprite *sprite)  /* FICKLE_BEAM_ROLL */
{
    s16 t = sprite->data[0]++;
    if (t >= sprite->data[1])
    {
        DestroyAnimSprite(sprite);
        return;
    }
    if (sprite->data[4])
    {
        // Outer beams arrive together in successive volleys.
        s16 phase = t % 10;
        sprite->x2 = sprite->data[2] * (2 * phase + 1) / 20;
        sprite->y2 = sprite->data[3] * (2 * phase + 1) / 20;
    }
    else
        sprite->invisible = t < sprite->data[5];
}

// Kleen | The radius grows by two pixels per frame. Adding a squared term to Y bends the
// trajectory downward. Shrinking the star and blinking it near the end gives the impression
// of fading.
static void FickleBeamSpark(struct Sprite *sprite)  /* FICKLE_BEAM_ROLL */
{
    s16 t = sprite->data[0]++;
    if (t >= 18)
    {
        DestroyAnimSprite(sprite);
        return;
    }
    sprite->x2 = Cos(sprite->data[1], 4 + t * 2);
    sprite->y2 = Sin(sprite->data[1], 4 + t * 2) + t * t / 32;
    if (t == 7)
    {
        sprite->oam.size = SPRITE_SIZE(8x8);
        sprite->oam.tileNum += 4;
        CalcCenterToCornerVec(sprite, sprite->oam.shape, sprite->oam.size, ST_OAM_AFFINE_OFF);
    }
    sprite->invisible = t > 12 && (t & 1);
}

// Kleen | Draw a long beam using short strips. Divide the line into sections and place each
// strip at the middle of its section. The transformation matrix rotates a vertical graphic
// to follow the attacker-to-target direction.
static void LaunchFickleRay(s16 x, s16 y, s16 destX, s16 destY, bool32 outer)  /* FICKLE_BEAM_ROLL */
{
    s32 dx = destX - x, dy = destY - y;
    s32 length = Sqrt(dx * dx + dy * dy);
    s32 segments = outer ? 1 : (length + 19) / 20;
    s32 width = outer ? 750 : (gAnimMoveTurn ? 228 : 396);
    s32 i;
    if (length == 0)
        return;
    for (i = 0; i < segments; ++i)
    {
        struct Sprite *ray = NewFickleParticle(&sFickleRay, x, y);  /* FICKLE_BEAM_ROLL */
        if (ray == NULL)
            break;
        // Map the vertical strip along the attacker-to-target vector.
        SetOamMatrix(ray->oam.matrixNum, -dy * width / length, dx * width / length,
                     dx * 166 / length, dy * 166 / length);
        ray->data[1] = gAnimMoveTurn ? 30 : 20;
        ray->data[2] = dx;
        ray->data[3] = dy;
        ray->data[4] = outer;
        if (!outer)
        {
            // Kleen | For three sections the centers are 1/6, 3/6 and 5/6 of the path. This
            // formula produces those fractions using integer arithmetic.
            ray->x += dx * (2 * i + 1) / (2 * segments);
            ray->y += dy * (2 * i + 1) / (2 * segments);
            ray->data[5] = i * 10 / segments;
        }
    }
}

// Kleen | The damage calculation has already chosen the version. A normal shot charges for
// 22 frames. The boosted shot charges for 36 and adds six outer rays and a second spray of
// sparks.
static void FickleBeamStep(u8 taskId)  /* FICKLE_BEAM_ROLL */
{
    s16 *data = gTasks[taskId].data;
    s16 frame = data[0]++;
    s16 charge = gAnimMoveTurn ? 36 : 22;
    s16 i;
    if (frame == 0)
    {
        for (i = 0; i < (gAnimMoveTurn ? 7 : 1); ++i)
        {
            struct Sprite *orb = NewFickleParticle(&sFickleOrb, data[1], data[2]);  /* FICKLE_BEAM_ROLL */
            if (orb != NULL)
            {
                orb->data[1] = charge + (gAnimMoveTurn ? 30 : 20);
                orb->data[2] = i;
                orb->data[3] = (i - 1) * 256 / 6;
            }
        }
    }
    else if (frame == charge)
    {
        LaunchFickleRay(data[1], data[2], data[3], data[4], FALSE);  /* FICKLE_BEAM_ROLL */
        if (gAnimMoveTurn)
        {
            for (i = 0; i < 6; ++i)
                LaunchFickleRay(data[1] + Cos(i * 256 / 6, 23), data[2] + Sin(i * 256 / 6, 23), data[3], data[4], TRUE);
        }
    }
    else if (frame == charge + 10 || (gAnimMoveTurn && frame == charge + 25))
    {
        s16 count = gAnimMoveTurn ? 8 : 5;
        for (i = 0; i < count; ++i)
        {
            struct Sprite *spark = NewFickleParticle(&sFickleSpark, data[3], data[4]);  /* FICKLE_BEAM_ROLL */
            if (spark != NULL)
                spark->data[1] = (u8)(i * 256 / count + frame);
        }
        if (!gAnimMoveTurn || frame == charge + 25)
            DestroyAnimVisualTask(taskId);
    }
}

// Kleen | Record the firing point and destination once. Place the origin slightly toward
// the foe so the beam appears to leave the user rather than starting in the middle of its
// body.
void AnimTask_FickleBeam(u8 taskId)  /* FICKLE_BEAM_ROLL */
{
    s16 *data = gTasks[taskId].data;
    s16 x = GetBattlerSpriteCoord(gBattleAnimAttacker, BATTLER_COORD_X_2);
    s16 y = GetBattlerSpriteCoord(gBattleAnimAttacker, BATTLER_COORD_Y_PIC_OFFSET);
    data[3] = GetBattlerSpriteCoord(gBattleAnimTarget, BATTLER_COORD_X_2);
    data[4] = GetBattlerSpriteCoord(gBattleAnimTarget, BATTLER_COORD_Y_PIC_OFFSET);
    data[1] = x + (data[3] > x ? 13 : -13);
    data[2] = min(90, max(28, y - 9));
    gTasks[taskId].func = FickleBeamStep;
    FickleBeamStep(taskId);  /* FICKLE_BEAM_ROLL */
}
