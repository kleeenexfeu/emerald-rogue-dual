#include "global.h"
#include "test/battle.h"
#include "battle_ai_main.h"
#include "battle_ai_util.h"

// Kleen | An otherwise removable item gives Knock Off its damage bonus.
// Compare the very same two battlers with no item, a matching stone and
// an ordinary item, then repeat with the stone's species on the other side.
SINGLE_BATTLE_TEST("Kleen item loss checks both species for Knock Off damage and removal", s16 damage)
{
    u32 user = SPECIES_TORKOAL, target = SPECIES_EEVEE, item = ITEM_NONE;
    bool32 locked = TRUE;
    PARAMETRIZE { target = SPECIES_VENUSAUR; }
    PARAMETRIZE { target = SPECIES_VENUSAUR; item = ITEM_VENUSAURITE; }
    PARAMETRIZE { target = SPECIES_VENUSAUR; item = ITEM_POTION; locked = FALSE; }
    PARAMETRIZE { user = SPECIES_VENUSAUR; }
    PARAMETRIZE { user = SPECIES_VENUSAUR; item = ITEM_VENUSAURITE; }
    PARAMETRIZE { user = SPECIES_VENUSAUR; item = ITEM_POTION; locked = FALSE; }
    PARAMETRIZE { item = ITEM_VENUSAURITE; locked = FALSE; }
    PARAMETRIZE { target = SPECIES_ZACIAN; item = ITEM_RUSTED_SWORD; }
    PARAMETRIZE { target = SPECIES_ZAMAZENTA; item = ITEM_RUSTED_SHIELD; }
    PARAMETRIZE { target = SPECIES_OGERPON; item = ITEM_WELLSPRING_MASK; }
    PARAMETRIZE { target = SPECIES_GENESECT; item = ITEM_BURN_DRIVE; }
    PARAMETRIZE { target = SPECIES_SILVALLY; item = ITEM_LEGEND_MEMORY; }
    PARAMETRIZE { target = SPECIES_ARCEUS; item = ITEM_LEGEND_PLATE; }
    PARAMETRIZE { item = ITEM_NORMALIUM_Z; }
    // Sun keeps the original Booster Energy in place until the hit.
    PARAMETRIZE { target = SPECIES_GREAT_TUSK; item = ITEM_BOOSTER_ENERGY; }
    PARAMETRIZE { user = SPECIES_GREAT_TUSK; item = ITEM_BOOSTER_ENERGY; }
    PARAMETRIZE { item = ITEM_BOOSTER_ENERGY; locked = FALSE; }
    GIVEN {
        PLAYER(user) {
            Attack(150);
            if (user == SPECIES_TORKOAL) Ability(ABILITY_DROUGHT);
        }
        OPPONENT(target) { Item(item); MaxHP(500); HP(500); Defense(120); }
    } WHEN {
        TURN { MOVE(player, MOVE_KNOCK_OFF); MOVE(opponent, MOVE_SPLASH); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } THEN {
        EXPECT_EQ(opponent->item, locked ? item : ITEM_NONE);
    } FINALLY {
        EXPECT_EQ(results[0].damage, results[1].damage);
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(1.5), results[2].damage);
        EXPECT_EQ(results[3].damage, results[4].damage);
        EXPECT_MUL_EQ(results[3].damage, Q_4_12(1.5), results[5].damage);
    }
}

// Kleen | ITEM_NONE selects Genesect's base form, but an empty slot is
// not a protected item. A user's own Substitute must not block giving,
// receiving or throwing an ordinary item.
SINGLE_BATTLE_TEST("Kleen item loss allows one-sided Trick and Fling behind the user's Substitute")
{
    GIVEN {
        PLAYER(SPECIES_GENESECT);
        OPPONENT(SPECIES_EEVEE) { Item(ITEM_POTION); }
    } WHEN {
        TURN { MOVE(player, MOVE_SUBSTITUTE); }
        TURN { MOVE(player, MOVE_TRICK); }
        TURN { MOVE(player, MOVE_FLING); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TRICK, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_FLING, player);
        HP_BAR(opponent);
    } THEN {
        EXPECT_EQ(player->item, ITEM_NONE);
        EXPECT_EQ(opponent->item, ITEM_NONE);
        EXPECT(player->status2 & STATUS2_SUBSTITUTE);
    }
}

// The hit itself determines whether the doll intercepted the attack.
// Breaking the doll cannot retroactively make that hit remove an item.
SINGLE_BATTLE_TEST("Kleen item loss protects a breaking Substitute but respects Infiltrator")
{
    u32 ability;
    PARAMETRIZE { ability = ABILITY_INNER_FOCUS; }
    PARAMETRIZE { ability = ABILITY_INFILTRATOR; }
    GIVEN {
        PLAYER(SPECIES_CROBAT) { Ability(ability); Attack(140); }
        OPPONENT(SPECIES_EEVEE) { MaxHP(200); HP(200); Defense(100); Item(ITEM_POTION); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SUBSTITUTE); }
        TURN { MOVE(player, MOVE_KNOCK_OFF); }
    } THEN {
        EXPECT_EQ(opponent->item, ability == ABILITY_INFILTRATOR ? ITEM_NONE : ITEM_POTION);
        EXPECT_EQ(!!(opponent->status2 & STATUS2_SUBSTITUTE), ability == ABILITY_INFILTRATOR);
    }
}

// Kleen | Sticky Hold vetoes the loss, not the damage. A Mold Breaker
// attacker bypasses that veto but must still respect a species-bound item.
SINGLE_BATTLE_TEST("Kleen item loss keeps Sticky Hold separate from Knock Off power", s16 damage)
{
    u32 item = ITEM_POTION, ability = ABILITY_UNNERVE;
    PARAMETRIZE { item = ITEM_NONE; }
    PARAMETRIZE { }
    PARAMETRIZE { ability = ABILITY_MOLD_BREAKER; }
    GIVEN {
        PLAYER(SPECIES_HAXORUS) { Ability(ability); Attack(140); }
        OPPONENT(SPECIES_MUK) { Ability(ABILITY_STICKY_HOLD); Item(item); MaxHP(500); HP(500); Defense(120); }
    } WHEN {
        TURN { MOVE(player, MOVE_KNOCK_OFF); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } THEN {
        EXPECT_EQ(opponent->item, ability == ABILITY_MOLD_BREAKER ? ITEM_NONE : item);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(1.5), results[1].damage);
        EXPECT_EQ(results[1].damage, results[2].damage);
    }
}

// A reserve keeps the battle alive. The attacking Pokémon itself needs
// to survive the Helmet for the deferred removal to happen.
SINGLE_BATTLE_TEST("Kleen item loss keeps Rocky Helmet when contact KOs the attacker")
{
    GIVEN {
        PLAYER(SPECIES_EEVEE) { HP(1); }
        PLAYER(SPECIES_SNORLAX);
        OPPONENT(SPECIES_MUK) { Ability(ABILITY_STENCH); Item(ITEM_ROCKY_HELMET); }
    } WHEN {
        TURN { MOVE(player, MOVE_KNOCK_OFF); SEND_OUT(player, 1); }
    } THEN {
        EXPECT_EQ(opponent->item, ITEM_ROCKY_HELMET);
    }
}

// A receiving slot must not be assigned the old holder's effect before
// the actual transfer. A Potion is public after Trick even though its
// passive effect is zero. Thief also uses the delayed assignment path.
SINGLE_BATTLE_TEST("Kleen item loss records the received item after Trick, Switcheroo and Thief")
{
    u32 move = MOVE_TRICK, item = ITEM_POTION;
    PARAMETRIZE { }
    PARAMETRIZE { move = MOVE_SWITCHEROO; item = ITEM_CHOICE_BAND; }
    PARAMETRIZE { move = MOVE_THIEF; item = ITEM_CHOICE_BAND; }
    GIVEN {
        PLAYER(SPECIES_EEVEE);
        OPPONENT(SPECIES_SNORLAX) { Item(item); }
    } WHEN {
        TURN { MOVE(player, move); MOVE(opponent, MOVE_SPLASH); }
    } THEN {
        EXPECT_EQ(player->item, item);
        EXPECT_EQ(opponent->item, ITEM_NONE);
        EXPECT_EQ(AI_PARTY->mons[B_SIDE_PLAYER][0].item, item);
        EXPECT_EQ(AI_PARTY->mons[B_SIDE_OPPONENT][0].item, ITEM_NONE);
    }
}

// Kleen | Frisk can expose an item even when it has no passive effect.
// Only an observed item may add a removal bonus. Even after Frisk, a
// matching stone is locked. The real held slot survives all forecasts.
SINGLE_BATTLE_TEST("Kleen item loss scores only observed, removable items after Frisk")
{
    u32 item = ITEM_POTION, ability = ABILITY_FRISK;
    PARAMETRIZE { }
    PARAMETRIZE { ability = ABILITY_INSOMNIA; }
    PARAMETRIZE { item = ITEM_VENUSAURITE; }
    GIVEN {
        PLAYER(SPECIES_VENUSAUR) { Item(item); }
        OPPONENT(SPECIES_BANETTE) { Ability(ability); Moves(MOVE_KNOCK_OFF, MOVE_SPLASH); }
    } WHEN {
        TURN { MOVE(player, MOVE_SPLASH); MOVE(opponent, MOVE_SPLASH); }
    } THEN {
        gBattleTypeFlags |= BATTLE_TYPE_TRAINER;
        SetAiLogicDataForTurn(AI_DATA);
        EXPECT_EQ(AI_DATA->items[0], ability == ABILITY_FRISK ? item : ITEM_NONE);
        EXPECT_EQ(AI_CanChangeItems(1, 0, MOVE_KNOCK_OFF), ability == ABILITY_FRISK && item == ITEM_POTION);
        EXPECT_EQ(player->item, item);
    }
}
