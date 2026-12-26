// Shared by Clear Body, Full Metal Body and White Smoke. A stat stage  [STAT_STAGE_RULES]
// guard must not cancel damage/speed modifiers or protect against self-drops.
SINGLE_BATTLE_TEST(GUARD_NAME " stops opposing moves that lower each of the seven stages")  /* STAT_STAGE_RULES */
{
    u32 move, stat;
    PARAMETRIZE { move = MOVE_GROWL; stat = STAT_ATK; }
    PARAMETRIZE { move = MOVE_LEER; stat = STAT_DEF; }
    PARAMETRIZE { move = MOVE_CONFIDE; stat = STAT_SPATK; }
    PARAMETRIZE { move = MOVE_FAKE_TEARS; stat = STAT_SPDEF; }
    PARAMETRIZE { move = MOVE_SCARY_FACE; stat = STAT_SPEED; }
    PARAMETRIZE { move = MOVE_SWEET_SCENT; stat = STAT_EVASION; }
    PARAMETRIZE { move = MOVE_SAND_ATTACK; stat = STAT_ACC; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(GUARD_ABILITY); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, move); }
    } SCENE {
        ABILITY_POPUP(player, GUARD_ABILITY);
    } THEN {
        EXPECT_EQ(player->statStages[stat], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST(GUARD_NAME " prevents Sticky Web on entry")  /* STAT_STAGE_RULES */
{
    GIVEN {
        PLAYER(SPECIES_WYNAUT);
        PLAYER(SPECIES_WOBBUFFET) { Ability(GUARD_ABILITY); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_STICKY_WEB); }
        TURN { SWITCH(player, 1); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_STICKY_WEB, opponent);
        MESSAGE("Wobbuffet was caught in a Sticky Web!");
    } THEN {
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST(GUARD_NAME " allows Superpower's self-drops")  /* STAT_STAGE_RULES */
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(GUARD_ABILITY); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_SUPERPOWER); }
    } THEN {
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(player->statStages[STAT_DEF], DEFAULT_STAT_STAGE - 1);
    }
}

SINGLE_BATTLE_TEST(GUARD_NAME " allows Iron Ball and paralysis to reverse move order")  /* STAT_STAGE_RULES */
{
    u32 item, status;
    PARAMETRIZE { item = ITEM_NONE; status = STATUS1_NONE; }
    PARAMETRIZE { item = ITEM_IRON_BALL; status = STATUS1_NONE; }
    PARAMETRIZE { item = ITEM_NONE; status = STATUS1_PARALYSIS; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(GUARD_ABILITY); Speed(100); Item(item); Status1(status); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(80); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); MOVE(opponent, MOVE_POUND); }
    } SCENE {
        if (!status && !item)
            ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_POUND, opponent);
        if (status || item)
            ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
    } THEN {
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST(GUARD_NAME " allows burn to halve physical damage", s16 damage)  /* STAT_STAGE_RULES */
{
    u32 status;
    PARAMETRIZE { status = STATUS1_NONE; }
    PARAMETRIZE { status = STATUS1_BURN; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(GUARD_ABILITY); Status1(status); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_BODY_SLAM); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(0.5), results[1].damage);
    }
}

SINGLE_BATTLE_TEST(GUARD_NAME " receives negative stages via Baton Pass")  /* STAT_STAGE_RULES */
{
    GIVEN {
        PLAYER(SPECIES_WYNAUT);
        PLAYER(SPECIES_WOBBUFFET) { Ability(GUARD_ABILITY); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_GROWL); }
        TURN { MOVE(player, MOVE_BATON_PASS); SEND_OUT(player, 1); }
    } THEN {
        EXPECT_EQ(player->species, SPECIES_WOBBUFFET);
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 1);
    }
}

SINGLE_BATTLE_TEST(GUARD_NAME " allows Topsy-Turvy and Spectral Thief")  /* SPECTRAL_THIEF_TIMING STAT_STAGE_RULES */
{
    u32 move;
    PARAMETRIZE { move = MOVE_TOPSY_TURVY; }
    PARAMETRIZE { move = MOVE_SPECTRAL_THIEF; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(GUARD_ABILITY); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_SWORDS_DANCE); }
        TURN { MOVE(opponent, move); }
    } THEN {
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE - (move == MOVE_TOPSY_TURVY ? 2 : 0));
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE + (move == MOVE_SPECTRAL_THIEF ? 2 : 0));
    }
}

SINGLE_BATTLE_TEST(GUARD_NAME " checks Mold Breaker against the correct ability")  /* STAT_STAGE_RULES */
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(GUARD_ABILITY); }
        OPPONENT(SPECIES_PINSIR) { Ability(ABILITY_MOLD_BREAKER); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_GROWL); }
    } THEN {
        // Full Metal Body is explicitly unbreakable.
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE - (GUARD_ABILITY != ABILITY_FULL_METAL_BODY));
    }
}
