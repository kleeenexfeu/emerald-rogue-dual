#include "global.h"
#include "test/battle.h"
#include "battle_tweaks.h"
#include "battle_util.h"
#include "event_data.h"
#include "innate_options.h"
#include "link.h"
#include "party_menu.h"
#include "rogue_gifts.h"
#include "rogue_safari.h"
#include "rogue_save.h"
#include "constants/party_menu.h"

// Kleen | Give the individual a hidden ability slot and two overrides.
// The original slot and all the other parts of its recipe must survive.
static struct Pokemon *PrepareCustomEevee(void)
{
    const u32 id = OTID_FLAG_CUSTOM_MON | OTID_FLAG_DYNAMIC_CUSTOM_MON | MOVE_SURF;
    const struct UniqueTraits traits = {
        .ability = ABILITY_PUNK_ROCK, .customInnate = TRUE, .innate = ABILITY_PIXILATE,
        .types = 1, .stats = 1 << STAT_HP, .rarity = UNIQUE_RARITY_EPIC,
    };
    gMain.inBattle = FALSE;
    gReceivedRemoteLinkPlayers = FALSE;
    gPartyMenu = (struct PartyMenu){
        .menuType = PARTY_MENU_TYPE_FIELD, .layout = PARTY_LAYOUT_SINGLE,
        .action = PARTY_ACTION_CHOOSE_MON,
    };
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    SetBattleTweak(TWEAK_NO_INNATES, FALSE);
    SetAllInnatesEnabled(FALSE);
    ZeroPlayerPartyMons();
    RogueGift_CreateWithTraits(id, traits, gPlayerParty, SPECIES_EEVEE, 30, 31);
    gPlayerParty[0].box.abilityNum = 2;
    CalculatePlayerPartyCount();
    return gPlayerParty;
}

static void ExpectBlocked(struct Pokemon *mon)
{
    struct Pokemon before = *mon;
    EXPECT(!CanTogglePartyCustomTrait(mon, FALSE));
    EXPECT(!CanTogglePartyCustomTrait(mon, TRUE));
    EXPECT(!TogglePartyCustomTrait(mon, FALSE));
    EXPECT(!TogglePartyCustomTrait(mon, TRUE));
    EXPECT_EQ(memcmp(&before, mon, sizeof(before)), 0);
}

TEST("Kleen custom traits require the ordinary field party and a matching override")
{
    struct Pokemon *mon = PrepareCustomEevee();
    EXPECT(CanTogglePartyCustomTrait(mon, FALSE));
    EXPECT(CanTogglePartyCustomTrait(mon, TRUE));
    gMain.inBattle = TRUE;
    ExpectBlocked(mon);
    gMain.inBattle = FALSE;
    gPartyMenu.menuType = PARTY_MENU_TYPE_IN_BATTLE;
    ExpectBlocked(mon);
    gPartyMenu.menuType = PARTY_MENU_TYPE_FIELD;
    gPartyMenu.action = PARTY_ACTION_GIVE_ITEM;
    ExpectBlocked(mon);
    gPartyMenu.action = PARTY_ACTION_CHOOSE_MON;
    gPartyMenu.layout = PARTY_LAYOUT_DOUBLE;
    ExpectBlocked(mon);
    gPartyMenu.layout = PARTY_LAYOUT_SINGLE;
    gReceivedRemoteLinkPlayers = TRUE;
    ExpectBlocked(mon);
    gReceivedRemoteLinkPlayers = FALSE;
    mon->box.isEgg = TRUE;
    ExpectBlocked(mon);
    mon->box.isEgg = FALSE;
    mon->box.traits.ability = ABILITY_NONE;
    EXPECT(!CanTogglePartyCustomTrait(mon, FALSE));
    EXPECT(CanTogglePartyCustomTrait(mon, TRUE));
    mon->box.traits.customInnate = FALSE;
    mon->box.traits.innate = ABILITY_QUICK_FEET;
    mon->box.innateActive = TRUE;
    ExpectBlocked(mon);
}

TEST("Kleen custom traits can change during a run only in debug and never during battle")
{
    struct Pokemon *mon = PrepareCustomEevee();
    // Kleen | Start with one choice already made in the hub. Release
    // must keep using it through the run even though editing is blocked.
    EXPECT(TogglePartyCustomTrait(mon, FALSE));
    SaveBlockRogue_ClearData();
    SaveBlockRogue_SaveHubStates();
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    gMain.inBattle = TRUE;
    ExpectBlocked(mon);
    gMain.inBattle = FALSE;
    EXPECT_EQ(CanTogglePartyCustomTrait(mon, FALSE), ROGUE_DEBUG_ACTIVE);
    EXPECT_EQ(CanTogglePartyCustomTrait(mon, TRUE), ROGUE_DEBUG_ACTIVE);
    EXPECT_EQ(TogglePartyCustomTrait(mon, FALSE), ROGUE_DEBUG_ACTIVE);
    EXPECT_EQ(TogglePartyCustomTrait(mon, TRUE), ROGUE_DEBUG_ACTIVE);
    EXPECT_EQ(GetMonAbility(mon), ROGUE_DEBUG_ACTIVE ? ABILITY_PUNK_ROCK : ABILITY_ANTICIPATION);
    EXPECT_EQ(GetInnateToUnlock(mon), ROGUE_DEBUG_ACTIVE ? ABILITY_QUICK_FEET : ABILITY_PIXILATE);
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    SaveBlockRogue_LoadHubStates();
    EXPECT_EQ(GetMonAbility(mon), ROGUE_DEBUG_ACTIVE ? ABILITY_PUNK_ROCK : ABILITY_ANTICIPATION);
    EXPECT_EQ(GetInnateToUnlock(mon), ROGUE_DEBUG_ACTIVE ? ABILITY_QUICK_FEET : ABILITY_PIXILATE);
    EXPECT(CanTogglePartyCustomTrait(mon, FALSE));
    EXPECT(CanTogglePartyCustomTrait(mon, TRUE));
    SaveBlockRogue_ClearData();
}

static void CheckVoice(struct Pokemon *mon, u16 ability, u16 innate, u32 type, u32 power)
{
    struct BattlePokemon battler = {0};
    EXPECT_EQ(GetMonAbility(mon), ability);
    EXPECT_EQ(GetBoxMonData(&mon->box, MON_DATA_ABILITY, NULL), ability);
    EXPECT_EQ(GetBoxMonData(&mon->box, MON_DATA_ABILITY_2, NULL), innate);
    EXPECT_EQ(GetMonMoveType(mon, MOVE_HYPER_VOICE), type);
    EXPECT_EQ(GetMonMovePower(mon, MOVE_HYPER_VOICE, 90), power);
    PokemonToBattleMon(mon, &battler);
    EXPECT_EQ(battler.ability, ability);
    EXPECT_EQ(battler.innate, innate);
}

TEST("Kleen custom traits independently change Hyper Voice and restore the exact original record")
{
    struct Pokemon *mon = PrepareCustomEevee();
    EXPECT(UnlockMonInnate(mon, ABILITY_PIXILATE));
    struct Pokemon original = *mon;
    CheckVoice(mon, ABILITY_PUNK_ROCK, ABILITY_PIXILATE, TYPE_FAIRY, 140);
    EXPECT_EQ(GetBoxMonAbilityBySlot(&mon->box, 0), ABILITY_PUNK_ROCK);
    EXPECT_EQ(GetBoxMonAbilityBySlot(&mon->box, 1), ABILITY_PUNK_ROCK);
    EXPECT(TogglePartyCustomTrait(mon, FALSE));
    EXPECT_EQ(GetBoxMonAbilityBySlot(&mon->box, 0), ABILITY_RUN_AWAY);
    EXPECT_EQ(GetBoxMonAbilityBySlot(&mon->box, 1), ABILITY_ADAPTABILITY);
    CheckVoice(mon, ABILITY_ANTICIPATION, ABILITY_PIXILATE, TYPE_FAIRY, 108);
    EXPECT(TogglePartyCustomTrait(mon, TRUE));
    CheckVoice(mon, ABILITY_ANTICIPATION, ABILITY_QUICK_FEET, TYPE_NORMAL, 90);
    EXPECT(TogglePartyCustomTrait(mon, FALSE));
    CheckVoice(mon, ABILITY_PUNK_ROCK, ABILITY_QUICK_FEET, TYPE_NORMAL, 117);
    EXPECT(TogglePartyCustomTrait(mon, TRUE));
    EXPECT_EQ(memcmp(mon, &original, sizeof(original)), 0);
}

TEST("Kleen custom traits preserve a locked roll through a Patch, evolution and Safari reconstruction")
{
    struct Pokemon *mon = PrepareCustomEevee();
    u16 evolved = SPECIES_JOLTEON;
    u32 originalId = mon->box.otId;
    EXPECT_EQ(GetInnateToUnlock(mon), ABILITY_PIXILATE);
    EXPECT(TogglePartyCustomTrait(mon, TRUE));
    EXPECT_EQ(GetMonData(mon, MON_DATA_INNATE_ID, NULL), ABILITY_QUICK_FEET);
    EXPECT_EQ(GetMonData(mon, MON_DATA_ABILITY_2, NULL), ABILITY_NONE);
    EXPECT(!UnlockMonInnate(mon, ABILITY_PIXILATE));
    EXPECT(!mon->box.innateActive);
    EXPECT(UnlockMonInnate(mon, ABILITY_QUICK_FEET));
    EXPECT(TogglePartyCustomTrait(mon, FALSE));
    SetMonData(mon, MON_DATA_SPECIES, &evolved);
    EXPECT_EQ(GetMonAbility(mon), ABILITY_QUICK_FEET);
    EXPECT_EQ(GetMonData(mon, MON_DATA_ABILITY_2, NULL), ABILITY_SURGE_SURFER);

    // Kleen | Reconstruct the base species from the compact saved record.
    // Its normal abilities must follow Eevee while both custom IDs stay intact.
    SaveBlockRogue_ClearData();
    RogueSafari_ResetSpawns();
    RogueSafari_PushBoxMon(&mon->box);
    SaveBlockRogue_FormatForWriting();
    EXPECT(SaveBlockRogue_FormatForReading());
    RogueSafari_CreatePreview(mon, 0);
    EXPECT_EQ(mon->box.otId, originalId);
    EXPECT_EQ((u32)mon->box.species, SPECIES_EEVEE);
    EXPECT_EQ((u32)mon->box.abilityNum, 2);
    EXPECT(mon->box.innateActive);
    CheckVoice(mon, ABILITY_ANTICIPATION, ABILITY_QUICK_FEET, TYPE_NORMAL, 90);
    EXPECT(TogglePartyCustomTrait(mon, TRUE));
    EXPECT(TogglePartyCustomTrait(mon, FALSE));
    CheckVoice(mon, ABILITY_PUNK_ROCK, ABILITY_PIXILATE, TYPE_FAIRY, 140);
    EXPECT_EQ(GetInnateToUnlock(mon), ABILITY_NONE);
    RogueSafari_ClearSafariMonAtIdx(0);
}

TEST("Kleen custom traits respect the innate options and never stack a duplicate ability")
{
    struct Pokemon *mon = PrepareCustomEevee();
    mon->box.traits.innate = ABILITY_ANTICIPATION;
    SetAllInnatesEnabled(TRUE);
    EXPECT(TogglePartyCustomTrait(mon, TRUE));
    EXPECT_EQ(GetMonData(mon, MON_DATA_ABILITY_2, NULL), ROGUE_DEBUG_ACTIVE ? ABILITY_QUICK_FEET : ABILITY_NONE);
    EXPECT(!mon->box.innateActive);
    SetBattleTweak(TWEAK_NO_INNATES, TRUE);
    EXPECT_EQ(GetMonData(mon, MON_DATA_ABILITY_2, NULL), ABILITY_NONE);
    EXPECT(!CanTogglePartyCustomTrait(mon, TRUE));
    EXPECT(!TogglePartyCustomTrait(mon, TRUE));
    EXPECT(CanTogglePartyCustomTrait(mon, FALSE));
    SetBattleTweak(TWEAK_NO_INNATES, FALSE);
    SetAllInnatesEnabled(FALSE);
    EXPECT(TogglePartyCustomTrait(mon, TRUE));
    EXPECT(UnlockMonInnate(mon, ABILITY_ANTICIPATION));
    EXPECT(TogglePartyCustomTrait(mon, FALSE));
    EXPECT_EQ(GetMonAbility(mon), ABILITY_ANTICIPATION);
    EXPECT_EQ(GetMonData(mon, MON_DATA_ABILITY_2, NULL), ABILITY_NONE);
    EXPECT(TogglePartyCustomTrait(mon, FALSE));
    EXPECT_EQ(GetMonData(mon, MON_DATA_ABILITY_2, NULL), ABILITY_ANTICIPATION);
}

TEST("Kleen custom traits select the normal ability on a fixed gift without changing its trainer")
{
    struct Pokemon *mon = PrepareCustomEevee();
    RogueGift_CreateMon(CUSTOM_MON_EXOTIC_FARFETCHD, mon, SPECIES_FARFETCHD, 30, 31);
    struct Pokemon original = *mon;
    EXPECT_EQ((u32)mon->box.traits.ability, ABILITY_NONE);
    EXPECT_EQ(GetMonAbility(mon), ABILITY_SUPER_LUCK);
    EXPECT(!CanTogglePartyCustomTrait(mon, TRUE));
    EXPECT(TogglePartyCustomTrait(mon, FALSE));
    EXPECT_EQ(GetMonAbility(mon), ABILITY_KEEN_EYE);
    EXPECT_EQ(RogueGift_GetCustomMonId(mon), CUSTOM_MON_EXOTIC_FARFETCHD);
    EXPECT(TogglePartyCustomTrait(mon, FALSE));
    EXPECT_EQ(GetMonAbility(mon), ABILITY_SUPER_LUCK);
    EXPECT_EQ(memcmp(mon, &original, sizeof(original)), 0);
}

// Kleen | Use real saved overrides so the battle controller has to read
// the same selections as the party. A forced test ability would bypass it.
SINGLE_BATTLE_TEST("Kleen custom traits apply only the selected battle effects and respect Gastro Acid")
{
    bool32 primary, innate, suppressed;
    PARAMETRIZE { primary = TRUE;  innate = TRUE;  suppressed = FALSE; }
    PARAMETRIZE { primary = TRUE;  innate = FALSE; suppressed = FALSE; }
    PARAMETRIZE { primary = FALSE; innate = TRUE;  suppressed = FALSE; }
    PARAMETRIZE { primary = FALSE; innate = FALSE; suppressed = FALSE; }
    PARAMETRIZE { primary = TRUE;  innate = TRUE;  suppressed = TRUE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) {
            Ability(ABILITY_SHADOW_TAG);
            Innate(ABILITY_WATER_ABSORB);
            PLAYER_PARTY[0].box.traits.ability = ABILITY_SPEED_BOOST;
            PLAYER_PARTY[0].box.traits.customAbilityDisabled = !primary;
            PLAYER_PARTY[0].box.traits.customInnateDisabled = !innate;
            MaxHP(400);
            HP(200);
        }
        OPPONENT(SPECIES_FEEBAS);
    } WHEN {
        if (suppressed)
            TURN { MOVE(opponent, MOVE_GASTRO_ACID); }
        TURN { MOVE(opponent, MOVE_WATER_GUN); }
    } SCENE {
        // Kleen | Gastro Acid suppresses only the primary slot in this fork.
        if (innate) {
            ABILITY_POPUP(player, ABILITY_WATER_ABSORB);
            HP_BAR(player, damage: -100);
        } else {
            NOT ABILITY_POPUP(player, ABILITY_WATER_ABSORB);
            HP_BAR(player);
        }
        if (primary && !suppressed) {
            ABILITY_POPUP(player, ABILITY_SPEED_BOOST);
        } else {
            NOT ABILITY_POPUP(player, ABILITY_SPEED_BOOST);
        }
    } THEN {
        EXPECT_EQ(player->ability, primary ? ABILITY_SPEED_BOOST : ABILITY_SHADOW_TAG);
        EXPECT_EQ(player->innate, innate ? ABILITY_WATER_ABSORB : ABILITY_UNAWARE);
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + (primary && !suppressed));
        if (innate)
            EXPECT_EQ(player->hp, 300);
        else
            EXPECT_LT(player->hp, 200);
    }
}

DOUBLE_BATTLE_TEST("Kleen custom traits keep opposite selections separate for two identical partners")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_SHADOW_TAG); Innate(ABILITY_WATER_ABSORB); }
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_SHADOW_TAG); Innate(ABILITY_WATER_ABSORB); }
        PLAYER_PARTY[0].box.traits.ability = ABILITY_SPEED_BOOST;
        PLAYER_PARTY[1].box.traits.ability = ABILITY_SPEED_BOOST;
        PLAYER_PARTY[0].box.traits.customInnateDisabled = TRUE;
        PLAYER_PARTY[1].box.traits.customAbilityDisabled = TRUE;
        OPPONENT(SPECIES_FEEBAS);
        OPPONENT(SPECIES_FEEBAS);
    } WHEN {
        TURN {
            MOVE(opponentLeft, MOVE_WATER_GUN, target: playerLeft);
            MOVE(opponentRight, MOVE_WATER_GUN, target: playerRight);
        }
    } SCENE {
        HP_BAR(playerLeft);
        ABILITY_POPUP(playerRight, ABILITY_WATER_ABSORB);
        ABILITY_POPUP(playerLeft, ABILITY_SPEED_BOOST);
    } THEN {
        EXPECT_LT(playerLeft->hp, playerLeft->maxHP);
        EXPECT_EQ(playerRight->hp, playerRight->maxHP);
        EXPECT_EQ(playerLeft->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
    }
}
