#include "global.h"
#include "test/test.h"
#include "constants/flags.h"
#include "constants/items.h"
#include "constants/moves.h"
#include "constants/rogue.h"
#include "constants/rogue_pokedex.h"
#include "event_data.h"
#include "item.h"
#include "random.h"
#include "rogue_baked.h"
#include "rogue_charms.h"
#include "rogue_controller.h"
#include "rogue_pokedex.h"
#include "rogue_query.h"
#include "rogue_save.h"
#include "rogue_settings.h"

// Kleen | Copy membership before closing the live query. Checking the actual
// sorted list catches lost stock, duplicates and sparkles on the wrong rows.
struct ShopVisit
{
    u8 items[(ITEMS_COUNT + 7) / 8];
    u16 count;
};

static void StartShopRun(void)
{
    u32 i;
    SaveBlockRogue_ClearData();
    ClearBag();
    RogueQuery_Init();
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    Rogue_SetConfigRange(CONFIG_RANGE_GAME_MODE_NUM, ROGUE_GAME_MODE_STANDARD);
    Rogue_SetConfigToggle(CONFIG_TOGGLE_EV_GAIN, TRUE);
    RogueDebug_SetConfigToggle(DEBUG_TOGGLE_DEBUG_SHOPS, FALSE);
    RoguePokedex_SetDexVariant(POKEDEX_VARIANT_NATIONAL_GEN9);
    gRogueRun.baseSeed = 4679;
    for (i = 0; i < ARRAY_COUNT(gRogueRun.dynamicTRMoves); ++i)
        gRogueRun.dynamicTRMoves[i] = MOVE_THUNDERBOLT;
    SeedRogueRng(8391);
    Rogue_ResetMartVisits();
}

static void EndShopRun(void)
{
    Rogue_ResetMartVisits();
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    ClearBag();
    SaveBlockRogue_ClearData();
}

static bool8 WasStocked(const struct ShopVisit *visit, u16 item)
{
    return (visit->items[item / 8] & (1 << (item % 8))) != 0;
}

static u16 VisitShop(struct ShopVisit *last, u16 category, u8 tier)
{
    struct ShopVisit now = {0};
    u16 price = 0, newCount = 0xFFFF;
    const u16 *list;
    RAND_TYPE seed;
    u8 sort = (category == ROGUE_SHOP_GENERAL || category == ROGUE_SHOP_BALLS
        || category == ROGUE_SHOP_TREATS || category == ROGUE_SHOP_RARE_HELD_ITEMS)
        ? ITEM_SORT_MODE_TYPE : ITEM_SORT_MODE_NAME;

    Rogue_SetCurrentDifficulty(tier);
    (void)RogueRandom(); // Each visit uses a different point in the adventure RNG.
    seed = gRngRogueValue;
    list = Rogue_OpenMartList(category, &price, sort, &newCount);
    while (list[now.count] != ITEM_NONE)
    {
        u16 item = list[now.count];
        EXPECT_LT(item, ITEMS_COUNT);
        EXPECT(!WasStocked(&now, item));
        if (last->count != 0)
            EXPECT_EQ(now.count < newCount, !WasStocked(last, item));
        now.items[item / 8] |= 1 << (item % 8);
        ++now.count;
    }
    RogueListQuery_End();
    Rogue_CloseMartQuery();
    EXPECT_EQ(memcmp(&seed, &gRngRogueValue, sizeof(seed)), 0);
    if (last->count == 0)
        EXPECT_EQ(newCount, 0);
    else
        EXPECT_EQ(now.count, last->count + newCount);
    *last = now;
    return newCount;
}

TEST("Kleen run shops retain random stock through a save, skipped tiers and repeated visits")
{
    struct ShopVisit berries = {0};
    StartShopRun();
    VisitShop(&berries, ROGUE_SHOP_BERRIES, 0);
    EXPECT_GT(berries.count, 0);
    EXPECT_EQ(VisitShop(&berries, ROGUE_SHOP_BERRIES, 0), 0);
    SaveBlockRogue_FormatForWriting();
    memset(&gRogueRun, 0, sizeof(gRogueRun));
    EXPECT(SaveBlockRogue_FormatForReading());
    EXPECT_GT(VisitShop(&berries, ROGUE_SHOP_BERRIES, ROGUE_FINAL_CHAMP_DIFFICULTY), 0);
    EXPECT_EQ(VisitShop(&berries, ROGUE_SHOP_BERRIES, ROGUE_FINAL_CHAMP_DIFFICULTY), 0);
    EndShopRun();
}

TEST("Kleen run shops compare the ball and general price tiers independently and reset for a new run")
{
    struct ShopVisit balls = {0}, general = {0};
    StartShopRun();
    VisitShop(&balls, ROGUE_SHOP_BALLS, 0);
    EXPECT(WasStocked(&balls, ITEM_POKE_BALL));
    EXPECT(!WasStocked(&balls, ITEM_ULTRA_BALL));
    VisitShop(&general, ROGUE_SHOP_GENERAL, 0);
    EXPECT_GT(general.count, 0);
    EXPECT_GT(VisitShop(&balls, ROGUE_SHOP_BALLS, 3), 0);
    EXPECT(WasStocked(&balls, ITEM_ULTRA_BALL));
    EXPECT_GT(VisitShop(&general, ROGUE_SHOP_GENERAL, 3), 0);
    EXPECT_EQ(VisitShop(&balls, ROGUE_SHOP_BALLS, 3), 0);
    Rogue_ResetMartVisits();
    memset(&balls, 0, sizeof(balls));
    VisitShop(&balls, ROGUE_SHOP_BALLS, ROGUE_FINAL_CHAMP_DIFFICULTY);
    EXPECT(WasStocked(&balls, ITEM_ULTRA_BALL));
    EndShopRun();
}

TEST("Kleen run shops preserve held items, stones, treats and enhancers across the Elite Four boundary")
{
    static const u16 categories[] = {ROGUE_SHOP_HELD_ITEMS, ROGUE_SHOP_RARE_HELD_ITEMS,
                                    ROGUE_SHOP_TREATS, ROGUE_SHOP_BATTLE_ENHANCERS};
    u32 i;
    StartShopRun();
    for (i = 0; i < ARRAY_COUNT(categories); ++i)
    {
        struct ShopVisit stock = {0};
        VisitShop(&stock, categories[i], ROGUE_ELITE_START_DIFFICULTY - 1);
        EXPECT_GT(stock.count, 0);
        VisitShop(&stock, categories[i], ROGUE_ELITE_START_DIFFICULTY);
        VisitShop(&stock, categories[i], ROGUE_FINAL_CHAMP_DIFFICULTY);
    }
    EndShopRun();
}

TEST("Kleen run shops keep owned TMs in the list without giving them a new marker")
{
    struct ShopVisit machines = {0};
    u16 item;
    StartShopRun();
    VisitShop(&machines, ROGUE_SHOP_TMS, ROGUE_FINAL_CHAMP_DIFFICULTY);
    for (item = ITEM_TM01; item <= ITEM_TM50 && !WasStocked(&machines, item); ++item)
        ;
    EXPECT_LE(item, ITEM_TM50);
    EXPECT(AddBagItem(item, 1));
    EXPECT_EQ(VisitShop(&machines, ROGUE_SHOP_TMS, ROGUE_FINAL_CHAMP_DIFFICULTY), 0);
    EXPECT(WasStocked(&machines, item));
    EXPECT(CheckBagHasItem(item, 1));
    EndShopRun();
}

TEST("Kleen run shops leave hub visits and full-stock gauntlets unmarked")
{
    struct ShopVisit hub = {0}, full = {0};
    StartShopRun();
    FlagClear(FLAG_ROGUE_RUN_ACTIVE);
    VisitShop(&hub, ROGUE_SHOP_BALLS, 0);
    EXPECT_EQ(VisitShop(&hub, ROGUE_SHOP_BALLS, 3), 0);
    FlagSet(FLAG_ROGUE_RUN_ACTIVE);
    Rogue_SetConfigRange(CONFIG_RANGE_GAME_MODE_NUM, ROGUE_GAME_MODE_GAUNTLET);
    VisitShop(&full, ROGUE_SHOP_BALLS, 0);
    EXPECT(WasStocked(&full, ITEM_ULTRA_BALL));
    EXPECT_EQ(VisitShop(&full, ROGUE_SHOP_BALLS, ROGUE_FINAL_CHAMP_DIFFICULTY), 0);
    EndShopRun();
}

static u32 CountEvolutionStock(const struct ShopVisit *visit)
{
    u32 count = 0;
    for (u32 item = 1; item < ITEMS_COUNT; ++item)
        if (WasStocked(visit, item) && Rogue_IsEvolutionItem(item))
            ++count;
    return count;
}

TEST("Kleen run shops add evolution items after each badge with or without Snag Curse")
{
    u8 dex;
    PARAMETRIZE { dex = POKEDEX_VARIANT_EXTRAS_COLOSSEUM; }
    PARAMETRIZE { dex = POKEDEX_VARIANT_NATIONAL_GEN9; }
    struct ShopVisit first = {0}, stock = {0}, full = {0};
    u32 total, last = 0;
    StartShopRun();
    RoguePokedex_SetDexVariant(dex);
    Rogue_SetConfigRange(CONFIG_RANGE_BATTLE_FORMAT, BATTLE_FORMAT_DOUBLES);
    Rogue_SetConfigToggle(CONFIG_TOGGLE_EV_GAIN, FALSE);
    RecalcCharmCurseValues();
    EXPECT(!IsCurseActive(EFFECT_SNAG_TRAINER_MON));
    // Exercise the same active-item bits as run entry. An all-zero mock
    // dex would check only the ability items and miss the stone shortage.
    Rogue_TestPrepareRunItems();
    VisitShop(&first, ROGUE_SHOP_BATTLE_ENHANCERS, 0);
    full = first;
    VisitShop(&full, ROGUE_SHOP_BATTLE_ENHANCERS, ROGUE_FINAL_CHAMP_DIFFICULTY);
    total = CountEvolutionStock(&full);
    EXPECT_GT(total, CountEvolutionStock(&first));
    EXPECT(WasStocked(&full, ITEM_MOON_STONE));
    EXPECT(WasStocked(&full, ITEM_SUN_STONE));

    Rogue_ResetMartVisits();
    Rogue_SetCurrentDifficulty(0);
    EXPECT(AddBagItem(ITEM_SNAG_CURSE, 1));
    RecalcCharmCurseValues();
    EXPECT(IsCurseActive(EFFECT_SNAG_TRAINER_MON));
    Rogue_TestPrepareRunItems();
    for (u32 tier = 0; tier <= 5; ++tier)
    {
        VisitShop(&stock, ROGUE_SHOP_BATTLE_ENHANCERS, tier);
        u32 count = CountEvolutionStock(&stock);
        MgbaPrintf_("Dex %d badges %d evolution stock %d/%d", dex, tier, count, total);
        if (!tier)
            EXPECT_EQ(memcmp(stock.items, first.items, sizeof(stock.items)), 0);
        if (last < total)
            EXPECT_GT(count, last);
        last = count;
    }
    EXPECT_EQ(memcmp(stock.items, full.items, sizeof(stock.items)), 0);
    EXPECT_EQ(VisitShop(&stock, ROGUE_SHOP_BATTLE_ENHANCERS, 5), 0);
    EXPECT_EQ(VisitShop(&stock, ROGUE_SHOP_BATTLE_ENHANCERS, 8), 0);
    ClearBag();
    RecalcCharmCurseValues();
    EndShopRun();
}
