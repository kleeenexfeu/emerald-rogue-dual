#include "global.h"
#include "test/battle.h"

ASSUMPTIONS
{
    ASSUME(gItems[ITEM_MIRROR_HERB].holdEffect == HOLD_EFFECT_MIRROR_HERB);
}

SINGLE_BATTLE_TEST("Mirror Herb copies all of foe's positive stat changes in a turn", s16 damage)
{
    u32 item;
    PARAMETRIZE { item = ITEM_NONE; }
    PARAMETRIZE { item = ITEM_MIRROR_HERB; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(4); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(5); Item(item); }
    } WHEN {
        TURN { MOVE(player, MOVE_DRAGON_DANCE); }
        TURN { MOVE(player, MOVE_TACKLE); MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        if (item == ITEM_NONE) {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
            ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
            HP_BAR(player, captureDamage: &results[i].damage);
        } else {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
            HP_BAR(player, captureDamage: &results[i].damage);
            ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
        }
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(1.5), results[1].damage);
        EXPECT_EQ(player->statStages[STAT_ATK], opponent->statStages[STAT_ATK]);
        EXPECT_EQ(player->statStages[STAT_SPEED], opponent->statStages[STAT_SPEED]);
    }
}

SINGLE_BATTLE_TEST("Mirror Herb copies all of Stuff Cheeks' stat boosts")
{
    GIVEN {
        ASSUME(gItems[ITEM_LIECHI_BERRY].holdEffect == HOLD_EFFECT_ATTACK_UP);
        PLAYER(SPECIES_SKWOVET) { Item(ITEM_LIECHI_BERRY); }
        OPPONENT(SPECIES_WOBBUFFET) { Item(ITEM_MIRROR_HERB); }
    } WHEN {
        TURN { MOVE(player, MOVE_STUFF_CHEEKS); }
    } THEN {
        EXPECT_EQ(player->statStages[STAT_ATK], opponent->statStages[STAT_ATK]);
        EXPECT_EQ(player->statStages[STAT_DEF], opponent->statStages[STAT_DEF]);
    }
}

// Kleen | The holder keeps its Herb after the foe copies Calm Mind.
// If the foe then uses Agility, the Herb should copy only the Speed gain.
SINGLE_BATTLE_TEST("Kleen Mirror Herb ignores Opportunist and waits for an original boost")  /* OPPORTUNIST_COPY DUAL_ABILITY_LOGIC */
{
    bool32 innate = FALSE, agility = FALSE;
    PARAMETRIZE { innate = FALSE; agility = FALSE; }
    PARAMETRIZE { innate = TRUE;  agility = FALSE; }
    PARAMETRIZE { innate = FALSE; agility = TRUE; }
    PARAMETRIZE { innate = TRUE;  agility = TRUE; }
    GIVEN {
        PLAYER(SPECIES_ESPATHRA) {
            Speed(20);
            Ability(innate ? ABILITY_FRISK : ABILITY_OPPORTUNIST);
            if (innate) Innate(ABILITY_OPPORTUNIST);
        }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(80); Item(ITEM_MIRROR_HERB); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_CALM_MIND); MOVE(player, agility ? MOVE_AGILITY : MOVE_CELEBRATE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_CALM_MIND, opponent);
        ABILITY_POPUP(player, ABILITY_OPPORTUNIST);
        NOT ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponent);
        if (agility) {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_AGILITY, player);
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_EFFECT, opponent);
            NOT ABILITY_POPUP(player, ABILITY_OPPORTUNIST);
        }
    } THEN {
        EXPECT_EQ(opponent->item, agility ? ITEM_NONE : ITEM_MIRROR_HERB);
        EXPECT_EQ(player->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(player->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + (agility ? 2 : 0));
        EXPECT_EQ(opponent->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponent->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponent->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + (agility ? 2 : 0));
    }
}

// Kleen | Both battlers start with an independent totem boost. The
// opposing Opportunist copies Attack before Mirror Herb resolves.
// Only the original Defense boost should reach the Herb.
SINGLE_BATTLE_TEST("Mirror Herb ignores an Opportunist copy queued alongside a genuine totem boost")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Item(ITEM_MIRROR_HERB); }
        OPPONENT(SPECIES_ESPATHRA) { Ability(ABILITY_OPPORTUNIST); }
        gQueuedStatBoosts[B_POSITION_PLAYER_LEFT] = (struct QueuedStatBoost) {
            .stats = 0x80 | (1 << (STAT_ATK - 1)), .statChanges = {[STAT_ATK - 1] = 1},
        };
        gQueuedStatBoosts[B_POSITION_OPPONENT_LEFT] = (struct QueuedStatBoost) {
            .stats = 0x80 | (1 << (STAT_DEF - 1)), .statChanges = {[STAT_DEF - 1] = 1},
        };
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); }
    } THEN {
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(player->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(opponent->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(player->item, ITEM_NONE);
    }
}
