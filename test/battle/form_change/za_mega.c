#include "global.h"
#include "config/za_megas.h"  /* MEGA_ROSTER */
#include "test/battle.h"
#include "battle_util.h"
#include "constants/form_change_types.h"
#include "constants/hold_effects.h"
#include "item.h"
#include "rogue_baked.h"
#include "pokedex.h"

SINGLE_BATTLE_TEST("ZA Mega stones evolve the exact form, keep its learnset and revert on battle end")  /* MEGA_ROSTER */
{
    u32 species, item, mega, ability;
    PARAMETRIZE { species = SPECIES_CLEFABLE; item = ITEM_CLEFABLITE; mega = SPECIES_CLEFABLE_MEGA; ability = ABILITY_MAGIC_BOUNCE; }
    PARAMETRIZE { species = SPECIES_VICTREEBEL; item = ITEM_VICTREEBELITE; mega = SPECIES_VICTREEBEL_MEGA; ability = ABILITY_INNARDS_OUT; }
    PARAMETRIZE { species = SPECIES_STARMIE; item = ITEM_STARMINITE; mega = SPECIES_STARMIE_MEGA; ability = ABILITY_HUGE_POWER; }
    PARAMETRIZE { species = SPECIES_DRAGONITE; item = ITEM_DRAGONINITE; mega = SPECIES_DRAGONITE_MEGA; ability = ABILITY_MULTISCALE; }
    PARAMETRIZE { species = SPECIES_MEGANIUM; item = ITEM_MEGANIUMITE; mega = SPECIES_MEGANIUM_MEGA; ability = ABILITY_MEGA_SOL; }  /* PERSONAL_SUN */
    PARAMETRIZE { species = SPECIES_FERALIGATR; item = ITEM_FERALIGITE; mega = SPECIES_FERALIGATR_MEGA; ability = ABILITY_DRAGONIZE; }
    PARAMETRIZE { species = SPECIES_SKARMORY; item = ITEM_SKARMORITE; mega = SPECIES_SKARMORY_MEGA; ability = ABILITY_STALWART; }
    PARAMETRIZE { species = SPECIES_FROSLASS; item = ITEM_FROSLASSITE; mega = SPECIES_FROSLASS_MEGA; ability = ABILITY_SNOW_WARNING; }
    PARAMETRIZE { species = SPECIES_EMBOAR; item = ITEM_EMBOARITE; mega = SPECIES_EMBOAR_MEGA; ability = ABILITY_MOLD_BREAKER; }
    PARAMETRIZE { species = SPECIES_EXCADRILL; item = ITEM_EXCADRITE; mega = SPECIES_EXCADRILL_MEGA; ability = ABILITY_PIERCING_DRILL; }
    PARAMETRIZE { species = SPECIES_SCOLIPEDE; item = ITEM_SCOLIPITE; mega = SPECIES_SCOLIPEDE_MEGA; ability = ABILITY_SHELL_ARMOR; }
    PARAMETRIZE { species = SPECIES_SCRAFTY; item = ITEM_SCRAFTINITE; mega = SPECIES_SCRAFTY_MEGA; ability = ABILITY_INTIMIDATE; }
    PARAMETRIZE { species = SPECIES_EELEKTROSS; item = ITEM_EELEKTROSSITE; mega = SPECIES_EELEKTROSS_MEGA; ability = ABILITY_EELEVATE; }
    PARAMETRIZE { species = SPECIES_CHANDELURE; item = ITEM_CHANDELURITE; mega = SPECIES_CHANDELURE_MEGA; ability = ABILITY_INFILTRATOR; }
    PARAMETRIZE { species = SPECIES_CHESNAUGHT; item = ITEM_CHESNAUGHTITE; mega = SPECIES_CHESNAUGHT_MEGA; ability = ABILITY_BULLETPROOF; }
    PARAMETRIZE { species = SPECIES_DELPHOX; item = ITEM_DELPHOXITE; mega = SPECIES_DELPHOX_MEGA; ability = ABILITY_LEVITATE; }
    PARAMETRIZE { species = SPECIES_GRENINJA; item = ITEM_GRENINJITE; mega = SPECIES_GRENINJA_MEGA; ability = ABILITY_PROTEAN; }
    PARAMETRIZE { species = SPECIES_PYROAR; item = ITEM_PYROARITE; mega = SPECIES_PYROAR_MEGA; ability = ABILITY_FIRE_MANE; }
    PARAMETRIZE { species = SPECIES_MALAMAR; item = ITEM_MALAMARITE; mega = SPECIES_MALAMAR_MEGA; ability = ABILITY_CONTRARY; }
    PARAMETRIZE { species = SPECIES_DRAGALGE; item = ITEM_DRAGALGITE; mega = SPECIES_DRAGALGE_MEGA; ability = ABILITY_REGENERATOR; }
    PARAMETRIZE { species = SPECIES_HAWLUCHA; item = ITEM_HAWLUCHANITE; mega = SPECIES_HAWLUCHA_MEGA; ability = ABILITY_NO_GUARD; }
    PARAMETRIZE { species = SPECIES_FLOETTE_ETERNAL_FLOWER; item = ITEM_FLOETTITE; mega = SPECIES_FLOETTE_MEGA; ability = ABILITY_FAIRY_AURA; }
    PARAMETRIZE { species = SPECIES_BARBARACLE; item = ITEM_BARBARACITE; mega = SPECIES_BARBARACLE_MEGA; ability = ABILITY_TOUGH_CLAWS; }
#if KLEEN_PREVIEW_MEGAS
    PARAMETRIZE { species = SPECIES_ZYGARDE_COMPLETE; item = ITEM_ZYGARDITE; mega = SPECIES_ZYGARDE_MEGA; ability = ABILITY_AURA_BREAK; }
#endif
    PARAMETRIZE { species = SPECIES_DRAMPA; item = ITEM_DRAMPANITE; mega = SPECIES_DRAMPA_MEGA; ability = ABILITY_BERSERK; }
    PARAMETRIZE { species = SPECIES_FALINKS; item = ITEM_FALINKSITE; mega = SPECIES_FALINKS_MEGA; ability = ABILITY_DEFIANT; }
#if KLEEN_PREVIEW_MEGAS
    PARAMETRIZE { species = SPECIES_HEATRAN; item = ITEM_HEATRANITE; mega = SPECIES_HEATRAN_MEGA; ability = ABILITY_WATER_COMPACTION; }
    PARAMETRIZE { species = SPECIES_DARKRAI; item = ITEM_DARKRANITE; mega = SPECIES_DARKRAI_MEGA; ability = ABILITY_BAD_DREAMS; }
    PARAMETRIZE { species = SPECIES_ZERAORA; item = ITEM_ZERAORITE; mega = SPECIES_ZERAORA_MEGA; ability = ABILITY_VOLT_ABSORB; }
#endif
    PARAMETRIZE { species = SPECIES_RAICHU; item = ITEM_RAICHUNITE_X; mega = SPECIES_RAICHU_MEGA_X; ability = ABILITY_ELECTRIC_SURGE; }
    PARAMETRIZE { species = SPECIES_RAICHU; item = ITEM_RAICHUNITE_Y; mega = SPECIES_RAICHU_MEGA_Y; ability = ABILITY_NO_GUARD; }
    PARAMETRIZE { species = SPECIES_CHIMECHO; item = ITEM_CHIMECHITE; mega = SPECIES_CHIMECHO_MEGA; ability = ABILITY_LEVITATE; }
#if KLEEN_PREVIEW_MEGAS
    PARAMETRIZE { species = SPECIES_ABSOL; item = ITEM_ABSOLITE_Z; mega = SPECIES_ABSOL_MEGA_Z; ability = ABILITY_SHARPNESS; }
#endif
    PARAMETRIZE { species = SPECIES_STARAPTOR; item = ITEM_STARAPTITE; mega = SPECIES_STARAPTOR_MEGA; ability = ABILITY_CONTRARY; }
#if KLEEN_PREVIEW_MEGAS
    PARAMETRIZE { species = SPECIES_GARCHOMP; item = ITEM_GARCHOMPITE_Z; mega = SPECIES_GARCHOMP_MEGA_Z; ability = ABILITY_LEVITATE; }
    PARAMETRIZE { species = SPECIES_LUCARIO; item = ITEM_LUCARIONITE_Z; mega = SPECIES_LUCARIO_MEGA_Z; ability = ABILITY_AURA_GUARD; }
#endif
    PARAMETRIZE { species = SPECIES_GOLURK; item = ITEM_GOLURKITE; mega = SPECIES_GOLURK_MEGA; ability = ABILITY_UNSEEN_FIST; }
    PARAMETRIZE { species = SPECIES_MEOWSTIC_MALE; item = ITEM_MEOWSTICITE; mega = SPECIES_MEOWSTIC_MALE_MEGA; ability = ABILITY_TRACE; }
    PARAMETRIZE { species = SPECIES_MEOWSTIC_FEMALE; item = ITEM_MEOWSTICITE; mega = SPECIES_MEOWSTIC_FEMALE_MEGA; ability = ABILITY_TRACE; }
    PARAMETRIZE { species = SPECIES_CRABOMINABLE; item = ITEM_CRABOMINITE; mega = SPECIES_CRABOMINABLE_MEGA; ability = ABILITY_IRON_FIST; }
#if KLEEN_PREVIEW_MEGAS
    PARAMETRIZE { species = SPECIES_GOLISOPOD; item = ITEM_GOLISOPITE; mega = SPECIES_GOLISOPOD_MEGA; ability = ABILITY_TOUGH_CLAWS; }
    PARAMETRIZE { species = SPECIES_MAGEARNA; item = ITEM_MAGEARNITE; mega = SPECIES_MAGEARNA_MEGA; ability = ABILITY_SOUL_HEART; }
    PARAMETRIZE { species = SPECIES_MAGEARNA_ORIGINAL_COLOR; item = ITEM_MAGEARNITE; mega = SPECIES_MAGEARNA_ORIGINAL_COLOR_MEGA; ability = ABILITY_SOUL_HEART; }
#endif
    PARAMETRIZE { species = SPECIES_SCOVILLAIN; item = ITEM_SCOVILLAINITE; mega = SPECIES_SCOVILLAIN_MEGA; ability = ABILITY_SPICY_SPRAY; }
#if KLEEN_PREVIEW_MEGAS
    PARAMETRIZE { species = SPECIES_BAXCALIBUR; item = ITEM_BAXCALIBRITE; mega = SPECIES_BAXCALIBUR_MEGA; ability = ABILITY_THERMAL_EXCHANGE; }
    PARAMETRIZE { species = SPECIES_TATSUGIRI_CURLY; item = ITEM_TATSUGIRINITE; mega = SPECIES_TATSUGIRI_CURLY_MEGA; ability = ABILITY_SPECIAL_ORDER; }
    PARAMETRIZE { species = SPECIES_TATSUGIRI_DROOPY; item = ITEM_TATSUGIRINITE; mega = SPECIES_TATSUGIRI_DROOPY_MEGA; ability = ABILITY_SPECIAL_ORDER; }
    PARAMETRIZE { species = SPECIES_TATSUGIRI_STRETCHY; item = ITEM_TATSUGIRINITE; mega = SPECIES_TATSUGIRI_STRETCHY_MEGA; ability = ABILITY_SPECIAL_ORDER; }
#endif
    PARAMETRIZE { species = SPECIES_GLIMMORA; item = ITEM_GLIMMORANITE; mega = SPECIES_GLIMMORA_MEGA; ability = ABILITY_ADAPTABILITY; }

    GIVEN {
        PLAYER(species) { Item(item); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE, megaEvolve: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_MEGA_EVOLUTION, player);
    } THEN {
        EXPECT_EQ(player->species, mega);
        EXPECT_EQ(gSpeciesInfo[mega].abilities[0], ability);
        EXPECT_EQ(player->ability, ability == ABILITY_TRACE ? ABILITY_SHADOW_TAG : ability);
        EXPECT_EQ(player->item, item);
        EXPECT(!CanBattlerGetOrLoseItem(B_POSITION_PLAYER_LEFT, item));
        EXPECT_EQ(ItemId_GetHoldEffect(item), HOLD_EFFECT_MEGA_STONE);
        EXPECT_EQ(ItemId_GetPocket(item), POCKET_STONES);
        EXPECT(ItemId_GetDescription(item) != NULL);
        EXPECT(Rogue_GetItemIconPicOrPalette(item, 0) != NULL);
        EXPECT(Rogue_GetItemIconPicOrPalette(item, 1) != NULL);
        EXPECT(gSpeciesInfo[mega].isMegaEvolution);
        EXPECT(gSpeciesInfo[mega].frontPic != NULL && gSpeciesInfo[mega].backPic != NULL);
        EXPECT(gSpeciesInfo[mega].iconSprite != NULL && gSpeciesInfo[mega].shinyPalette != NULL);
        EXPECT(gRoguePokemonProfiles[mega].levelUpMoves != NULL);
        EXPECT_EQ(gRoguePokemonProfiles[mega].levelUpMoves, gRoguePokemonProfiles[species].levelUpMoves);
        EXPECT_EQ(gRoguePokemonProfiles[mega].tutorMoves, gRoguePokemonProfiles[species].tutorMoves);
        EXPECT(TryBattleFormChange(B_POSITION_PLAYER_LEFT, FORM_CHANGE_END_BATTLE));
        EXPECT_EQ(player->species, species);
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_SPECIES, NULL), species);
    }
}

SINGLE_BATTLE_TEST("ZA Mega Floette requires Eternal Flower and ordinary Raichu stones exclude Alolan Raichu")  /* FLOETTE_SWITCH MEGA_ROSTER */
{
    u32 species, stone;
    PARAMETRIZE { species = SPECIES_FLOETTE; stone = ITEM_FLOETTITE; }
    PARAMETRIZE { species = SPECIES_RAICHU_ALOLAN; stone = ITEM_RAICHUNITE_X; }
    PARAMETRIZE { species = SPECIES_ZYGARDE; stone = ITEM_ZYGARDITE; }
    PARAMETRIZE { species = SPECIES_DRAGONITE; stone = ITEM_DRAMPANITE; }
    GIVEN {
        PLAYER(species) { Item(stone); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {}
    } THEN {
        EXPECT_EQ(GetBattleFormChangeTargetSpecies(B_POSITION_PLAYER_LEFT, FORM_CHANGE_BATTLE_MEGA_EVOLUTION_ITEM), SPECIES_NONE);
    }
}

#if KLEEN_PREVIEW_MEGAS
SINGLE_BATTLE_TEST("ZA Mega Zygarde uses Nihil Light through Fairy immunity without rewriting the party move")  /* MEGA_ROSTER NIHIL_LIGHT_REPLACEMENT */
{
    GIVEN {
        PLAYER(SPECIES_ZYGARDE_COMPLETE) { Item(ITEM_ZYGARDITE); Moves(MOVE_CORE_ENFORCER); }
        OPPONENT(SPECIES_CLEFABLE);
    } WHEN {
        TURN { MOVE(player, MOVE_CORE_ENFORCER, megaEvolve: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_NIHIL_LIGHT, player);  /* NIHIL_LIGHT_REPLACEMENT */
        HP_BAR(opponent);
    } THEN {
        EXPECT_EQ(player->moves[0], MOVE_NIHIL_LIGHT);  /* NIHIL_LIGHT_REPLACEMENT */
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_MOVE1, NULL), MOVE_CORE_ENFORCER);
        EXPECT_EQ(player->pp[0], 9);
    }
}

SINGLE_BATTLE_TEST("ZA Mega Tatsugiri gains one Sp. Atk on evolution")  /* MEGA_ROSTER */
{
    GIVEN {
        PLAYER(SPECIES_TATSUGIRI_CURLY) { Item(ITEM_TATSUGIRINITE); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE, megaEvolve: TRUE); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_SPECIAL_ORDER);
    } THEN {
        EXPECT_EQ(player->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 1);
    }
}

#endif

SINGLE_BATTLE_TEST("ZA Mega Excadrill bypasses Protect with contact only")  /* MEGA_ROSTER */
{
    GIVEN {
        PLAYER(SPECIES_EXCADRILL) { Item(ITEM_EXCADRITE); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_PROTECT); MOVE(player, MOVE_TACKLE, megaEvolve: TRUE); }
        TURN {}
        TURN { MOVE(opponent, MOVE_PROTECT); MOVE(player, MOVE_EARTHQUAKE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
        HP_BAR(opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PROTECT, opponent);
        NONE_OF { HP_BAR(opponent); }
    }
}

SINGLE_BATTLE_TEST("ZA Mega Scovillain burns even ranged attackers")  /* MEGA_ROSTER */
{
    GIVEN {
        PLAYER(SPECIES_SCOVILLAIN) { Item(ITEM_SCOVILLAINITE); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE, megaEvolve: TRUE); MOVE(opponent, MOVE_WATER_GUN); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_SPICY_SPRAY);
        STATUS_ICON(opponent, burn: TRUE);
    }
}

SINGLE_BATTLE_TEST("ZA Mega Eelektross avoids Ground and boosts after a KO")  /* MEGA_ROSTER */
{
    GIVEN {
        PLAYER(SPECIES_EELEKTROSS) { Item(ITEM_EELEKTROSSITE); }
        OPPONENT(SPECIES_WOBBUFFET) { HP(1); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE, megaEvolve: TRUE); MOVE(opponent, MOVE_EARTHQUAKE); }
        TURN { MOVE(player, MOVE_TACKLE); SEND_OUT(opponent, 1); }
    } SCENE {
        NONE_OF { HP_BAR(player); }
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
        ABILITY_POPUP(player, ABILITY_EELEVATE);
    }
}

#if KLEEN_PREVIEW_MEGAS
SINGLE_BATTLE_TEST("ZA Mega Aura Guard halves contact damage and leaves ranged moves alone")  /* AURA_GUARD_REDUCTION MEGA_ROSTER */
{
    u32 move;
    PARAMETRIZE { move = MOVE_TACKLE; }
    PARAMETRIZE { move = MOVE_SWIFT; }
    GIVEN {
        PLAYER(SPECIES_LUCARIO) { Item(ITEM_LUCARIONITE_Z); }
        OPPONENT(SPECIES_WOBBUFFET) { Attack(400); }
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE, megaEvolve: TRUE); }
    } THEN {
        s32 guarded = CalculateMoveDamage(move, B_POSITION_OPPONENT_LEFT, B_POSITION_PLAYER_LEFT, TYPE_NORMAL, 0, FALSE, FALSE, FALSE);
        player->ability = ABILITY_NONE;
        s32 normal = CalculateMoveDamage(move, B_POSITION_OPPONENT_LEFT, B_POSITION_PLAYER_LEFT, TYPE_NORMAL, 0, FALSE, FALSE, FALSE);
        EXPECT(normal > 0);
        if (move == MOVE_TACKLE) {
            EXPECT(guarded * 2 >= normal - 2 && guarded * 2 <= normal + 2);
        } else {
            EXPECT_EQ(guarded, normal);
        }
    }
}

SINGLE_BATTLE_TEST("ZA Mega Zygarde reverts to its original Power Construct form after two transformations")  /* MEGA_ROSTER */
{
    u32 species;
    PARAMETRIZE { species = SPECIES_ZYGARDE_10_POWER_CONSTRUCT; }
    PARAMETRIZE { species = SPECIES_ZYGARDE_50_POWER_CONSTRUCT; }
    GIVEN {
        PLAYER(species) { Item(ITEM_ZYGARDITE); HP(10); Moves(MOVE_CORE_ENFORCER, MOVE_CELEBRATE); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {}
        TURN { MOVE(player, MOVE_CORE_ENFORCER, megaEvolve: TRUE); }
    } THEN {
        EXPECT_EQ(player->species, SPECIES_ZYGARDE_MEGA);
        EXPECT_EQ(player->moves[0], MOVE_NIHIL_LIGHT);  /* NIHIL_LIGHT_REPLACEMENT */
        EXPECT(TryBattleFormChange(B_POSITION_PLAYER_LEFT, FORM_CHANGE_END_BATTLE));
        EXPECT_EQ(player->species, species);
        EXPECT_EQ(player->moves[0], MOVE_CORE_ENFORCER);
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_SPECIES, NULL), species);
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_MOVE1, NULL), MOVE_CORE_ENFORCER);
    }
}
#else

SINGLE_BATTLE_TEST("ZA Mega a saved stone cannot activate any of the 14 deferred forms")  /* PREVIEW_ONLY_MEGAS MEGA_ROSTER */
{
    u32 species, item;
    PARAMETRIZE { species = SPECIES_ZYGARDE_COMPLETE; item = ITEM_ZYGARDITE; }
    PARAMETRIZE { species = SPECIES_HEATRAN; item = ITEM_HEATRANITE; }
    PARAMETRIZE { species = SPECIES_DARKRAI; item = ITEM_DARKRANITE; }
    PARAMETRIZE { species = SPECIES_ZERAORA; item = ITEM_ZERAORITE; }
    PARAMETRIZE { species = SPECIES_ABSOL; item = ITEM_ABSOLITE_Z; }
    PARAMETRIZE { species = SPECIES_GARCHOMP; item = ITEM_GARCHOMPITE_Z; }
    PARAMETRIZE { species = SPECIES_LUCARIO; item = ITEM_LUCARIONITE_Z; }
    PARAMETRIZE { species = SPECIES_GOLISOPOD; item = ITEM_GOLISOPITE; }
    PARAMETRIZE { species = SPECIES_MAGEARNA; item = ITEM_MAGEARNITE; }
    PARAMETRIZE { species = SPECIES_MAGEARNA_ORIGINAL_COLOR; item = ITEM_MAGEARNITE; }
    PARAMETRIZE { species = SPECIES_BAXCALIBUR; item = ITEM_BAXCALIBRITE; }
    PARAMETRIZE { species = SPECIES_TATSUGIRI_CURLY; item = ITEM_TATSUGIRINITE; }
    PARAMETRIZE { species = SPECIES_TATSUGIRI_DROOPY; item = ITEM_TATSUGIRINITE; }
    PARAMETRIZE { species = SPECIES_TATSUGIRI_STRETCHY; item = ITEM_TATSUGIRINITE; }
    GIVEN {
        PLAYER(species) { Item(item); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); }
    } THEN {
        EXPECT_EQ(GetBattleFormChangeTargetSpecies(B_POSITION_PLAYER_LEFT, FORM_CHANGE_BATTLE_MEGA_EVOLUTION_ITEM), SPECIES_NONE);
        EXPECT_EQ(player->species, species);
        EXPECT_EQ(player->item, item);
    }
}

SINGLE_BATTLE_TEST("ZA Mega ordinary Absol, Garchomp and Lucario still evolve with their original stones")  /* MEGA_ROSTER */
{
    u32 species, item, mega;
    PARAMETRIZE { species = SPECIES_ABSOL; item = ITEM_ABSOLITE; mega = SPECIES_ABSOL_MEGA; }
    PARAMETRIZE { species = SPECIES_GARCHOMP; item = ITEM_GARCHOMPITE; mega = SPECIES_GARCHOMP_MEGA; }
    PARAMETRIZE { species = SPECIES_LUCARIO; item = ITEM_LUCARIONITE; mega = SPECIES_LUCARIO_MEGA; }
    GIVEN {
        PLAYER(species) { Item(item); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE, megaEvolve: TRUE); }
    } THEN {
        EXPECT_EQ(player->species, mega);
    }
}

SINGLE_BATTLE_TEST("ZA Mega Power Construct still reaches Complete and keeps Core Enforcer with a deferred stone")  /* CORE_ENFORCER_SPREAD PREVIEW_ONLY_MEGAS MEGA_ROSTER */
{
    u32 species;
    PARAMETRIZE { species = SPECIES_ZYGARDE_10_POWER_CONSTRUCT; }
    PARAMETRIZE { species = SPECIES_ZYGARDE_50_POWER_CONSTRUCT; }
    GIVEN {
        PLAYER(species) { Item(ITEM_ZYGARDITE); HP(10); Moves(MOVE_CORE_ENFORCER, MOVE_CELEBRATE); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); }
    } THEN {
        EXPECT_EQ(player->species, SPECIES_ZYGARDE_COMPLETE);
        EXPECT_EQ(player->moves[0], MOVE_CORE_ENFORCER);
        EXPECT_EQ(GetBattleFormChangeTargetSpecies(B_POSITION_PLAYER_LEFT, FORM_CHANGE_BATTLE_MEGA_EVOLUTION_ITEM), SPECIES_NONE);
    }
}
#endif
