#include "global.h"
#include "test/battle.h"
#include "battle_anim.h"
#include "battle_gfx_sfx_util.h"
#include "constants/battle_anim.h"

extern const u8 *const gBattleAnims_Moves[];  /* ANIMATION_RESOURCES */
extern const u8 *const gBattleAnims_General[];
extern u8 TestBattleAnimMoveTargets(u8 *targets);

DOUBLE_BATTLE_TEST("Kleen spread animation selectors cover both foes from either side and skip fainted slots")  /* ANIMATION_RESOURCES SPREAD_POSITIONING */
{
    u8 targets[MAX_BATTLERS_COUNT];
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_CELEBRATE); }
    } THEN {
        gBattleAnimArgs[0] = ANIM_TARGET;
        gBattleAnimAttacker = B_POSITION_OPPONENT_LEFT;
        gBattleAnimTarget = B_POSITION_PLAYER_RIGHT;
        gAnimMoveIndex = MOVE_ORIGIN_PULSE;
        EXPECT_EQ(TestBattleAnimMoveTargets(targets), 2);
        EXPECT_EQ(GetAnimBattlerId(targets[0]), B_POSITION_PLAYER_RIGHT);
        EXPECT_EQ(GetAnimBattlerId(targets[1]), B_POSITION_PLAYER_LEFT);
        // Kleen | Share the coin sequence but only spread Make It Rain.
        gAnimMoveIndex = MOVE_PAY_DAY;
        EXPECT_EQ(TestBattleAnimMoveTargets(targets), 1);
        gAnimMoveIndex = MOVE_MAKE_IT_RAIN;
        EXPECT_EQ(TestBattleAnimMoveTargets(targets), 2);
        EXPECT_EQ(GetAnimBattlerId(targets[0]), B_POSITION_PLAYER_RIGHT);
        EXPECT_EQ(GetAnimBattlerId(targets[1]), B_POSITION_PLAYER_LEFT);
        gAnimMoveIndex = MOVE_SURF;
        EXPECT_EQ(TestBattleAnimMoveTargets(targets), 3);
        EXPECT_EQ(GetAnimBattlerId(targets[0]), B_POSITION_OPPONENT_RIGHT);
        EXPECT_EQ(GetAnimBattlerId(targets[1]), B_POSITION_PLAYER_RIGHT);
        EXPECT_EQ(GetAnimBattlerId(targets[2]), B_POSITION_PLAYER_LEFT);
        gBattleAnimAttacker = B_POSITION_PLAYER_RIGHT;
        gBattleAnimTarget = B_POSITION_OPPONENT_LEFT;
        // Kleen | The particle script now dispatches each charge, shake and
        // burst through this selector, including on the opponent side.
        gAnimMoveIndex = MOVE_EXPANDING_FORCE;
        EXPECT_EQ(TestBattleAnimMoveTargets(targets), 1);
        gFieldStatuses |= STATUS_FIELD_PSYCHIC_TERRAIN;
        EXPECT_EQ(TestBattleAnimMoveTargets(targets), 2);
        EXPECT_EQ(GetAnimBattlerId(targets[0]), B_POSITION_OPPONENT_LEFT);
        EXPECT_EQ(GetAnimBattlerId(targets[1]), B_POSITION_OPPONENT_RIGHT);
        gStatuses3[gBattleAnimAttacker] |= STATUS3_MAGNET_RISE;
        EXPECT_EQ(TestBattleAnimMoveTargets(targets), 1);
        gStatuses3[gBattleAnimAttacker] &= ~STATUS3_MAGNET_RISE;
        opponentRight->hp = 0;
        EXPECT_EQ(TestBattleAnimMoveTargets(targets), 1);
        opponentRight->hp = 1;
        gFieldStatuses &= ~STATUS_FIELD_PSYCHIC_TERRAIN;
        gAnimMoveIndex = MOVE_ORIGIN_PULSE;
        opponentLeft->hp = 0;
        EXPECT_EQ(TestBattleAnimMoveTargets(targets), 1);
        EXPECT_EQ(GetAnimBattlerId(targets[0]), B_POSITION_OPPONENT_RIGHT);
        gBattleAnimArgs[0] = ANIM_ATTACKER;
        EXPECT_EQ(TestBattleAnimMoveTargets(targets), 1);
        EXPECT_EQ(GetAnimBattlerId(targets[0]), B_POSITION_PLAYER_RIGHT);
    }
}

// Read the assembled commands, including calls and the two background branches.
// Sizes include the count byte but exclude variable length argument arrays.
// See asm/macros/battle_anim_script.inc and the dispatcher in battle_anim.c.
static const u8 sCommandLengths[] = {
    3,3,7,7,2,1,1,1,1,3,2,2,3,1,5,1,
    4,9,6,5,2,1,1,1,2,4,2,7,6,5,3,6,
    1,8,2,2,5,4,7,7,2,1,2,2,2,2,2,1,
    8,8,8,
};

static bool32 HasTag(const u16 *tags, u32 count, u16 tag)
{
    u32 i;
    for (i = 0; i < count; i++)
        if (tags[i] == tag)
            return TRUE;
    return FALSE;
}

static void CheckScript(const u8 *pc, bool32 branch)
{
    u16 tags[8]; // ANIM_SPRITE_INDEX_COUNT
    u32 count = 0, steps;
    const u8 *resume = NULL;

    for (steps = 0; steps < 1024; steps++)
    {
        u8 op = *pc;
        const u8 *next;
        EXPECT(op < ARRAY_COUNT(sCommandLengths));
        if (op >= ARRAY_COUNT(sCommandLengths))
            return;
        next = pc + sCommandLengths[op];
        if (op == 2 || op == 3 || op == 31 || op >= 48)
        {
            u8 argc = next[-1];
            EXPECT(argc <= ANIM_ARGS_COUNT);
            if (op >= 48)
                EXPECT(pc[6] < argc);
            next += argc * 2;
        }
        switch (op)
        {
        case 0: // loadspritegfx
            EXPECT(count < ARRAY_COUNT(tags));
            tags[count++] = T1_READ_16(pc + 1);
            break;
        case 1: // unloadspritegfx
        {
            u16 tag = T1_READ_16(pc + 1);
            u32 i;
            for (i = 0; i < count && tags[i] != tag; i++);
            EXPECT(i < count);
            tags[i] = tags[--count];
            break;
        }
        case 2:
        case 49:
        case 50:
        {
            const struct SpriteTemplate *sprite = T2_READ_PTR(pc + 1);
            if (sprite->tileTag >= ANIM_SPRITES_START && sprite->tileTag != TAG_NONE)
                EXPECT(HasTag(tags, count, sprite->tileTag));
            if (sprite->paletteTag >= ANIM_SPRITES_START && sprite->paletteTag != TAG_NONE)
                EXPECT(HasTag(tags, count, sprite->paletteTag));
            break;
        }
        case 8: // end
            EXPECT(resume == NULL);
            return;
        case 14: // call has only one return address
            EXPECT(resume == NULL);
            resume = next;
            next = T2_READ_PTR(pc + 1);
            break;
        case 15:
            EXPECT(resume != NULL);
            next = resume;
            resume = NULL;
            break;
        case 17:
            next = T2_READ_PTR(pc + (branch ? 5 : 1));
            break;
        case 18:
        case 19:
        case 33:
        case 36:
            if (op == 19 || branch)
                next = T2_READ_PTR(next - 4);
            break;
        }
        pc = next;
    }
    EXPECT(FALSE); // A loop or fall-through never reached end.
}

TEST("Kleen move and Mega scripts load every sprite before use and return within the graphics budget")  /* ANIMATION_RESOURCES */
{
    static const u16 moves[] = {
        MOVE_STEEL_BEAM, MOVE_AQUA_JET, MOVE_JET_PUNCH, MOVE_ESPER_WING,
        MOVE_CONTINENTAL_CRUSH, MOVE_PRISMATIC_LASER, MOVE_10000000_VOLT_THUNDERBOLT,
        MOVE_MENACING_MOONRAZE_MAELSTROM, MOVE_GENESIS_SUPERNOVA, MOVE_SAVAGE_SPIN_OUT,
        MOVE_CORE_ENFORCER, MOVE_SACRED_SWORD, MOVE_MAKE_IT_RAIN,
    };
    u32 i;
    EXPECT_EQ(gBattleAnims_Moves[MOVE_MAKE_IT_RAIN], gBattleAnims_Moves[MOVE_PAY_DAY]);
    for (i = 0; i < ARRAY_COUNT(moves); i++)
    {
        CheckScript(gBattleAnims_Moves[moves[i]], FALSE);
        CheckScript(gBattleAnims_Moves[moves[i]], TRUE);
    }
    CheckScript(gBattleAnims_General[B_ANIM_MEGA_EVOLUTION], FALSE);
}

TEST("Kleen animation sprite sheets and palettes use matching resource tags")  /* ANIMATION_RESOURCES */
{
    u32 i;
    for (i = 0; i <= ANIM_TAG_TERA_SHATTER - ANIM_SPRITES_START; i++)
    {
        if (gBattleAnimPicTable[i].data == NULL) // reserved slot
        {
            EXPECT(gBattleAnimPaletteTable[i].data == NULL);
            continue;
        }
        EXPECT(gBattleAnimPaletteTable[i].data != NULL);
        EXPECT_EQ(gBattleAnimPicTable[i].tag, ANIM_SPRITES_START + i);
        EXPECT_EQ(gBattleAnimPaletteTable[i].tag, ANIM_SPRITES_START + i);
    }
}

DOUBLE_BATTLE_TEST("Kleen Mega keeps its own colors and Transform copies the chosen party slot")  /* ANIMATION_RESOURCES TRANSFORMATION_GRAPHICS */
{
    GIVEN {
        PLAYER(SPECIES_DITTO);
        PLAYER(SPECIES_CHARIZARD);
        OPPONENT(SPECIES_GENGAR);
        OPPONENT(SPECIES_DRAGONITE);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_CELEBRATE); }
    } THEN {
        // Deliberately give the left and right slots opposite shiny flags.
        // Test a teammate too. Looking up the same slot on the other side
        // gets both of these cases wrong.
        for (u32 user = 0; user < 4; ++user)
        {
            struct Pokemon *owner = GetBattlerPartyData(user);
            owner->box.isShiny = user >> 1;
            for (u32 target = 0; target < 4; ++target)
            {
                struct Pokemon *other = GetBattlerPartyData(target);
                other->box.isShiny = target >> 1;
                EXPECT_EQ(GetFormChangeAppearanceMon(user, target, FALSE), owner);
                EXPECT_EQ(GetFormChangeAppearanceMon(user, target, TRUE), other);
                EXPECT_EQ(IsMonShiny(GetFormChangeAppearanceMon(user, target, TRUE)), target >> 1);
            }
        }
    }
}
