// Kleen | Included by party_menu.c. Normal Quick Heal still treats a single
// problem. These modes instead reserve a shared supply in party order.
// Only the two party snapshots and compact counters live in the menu heap.
// An item already listed in the prompt accumulates a count, not another row.
static const u16 sQuickPPItems[] =
{
    ITEM_ETHER, ITEM_MAX_ETHER, ITEM_LEPPA_BERRY, ITEM_ELIXIR, ITEM_MAX_ELIXIR,
};

enum
{
    QB_MEDICINE = ARRAY_COUNT(sQuickRevives),
    QB_CURE = QB_MEDICINE + ARRAY_COUNT(sQuickMedicines),
    QB_PP = QB_CURE + ARRAY_COUNT(sQuickCures),
    QB_COUNT = QB_PP + ARRAY_COUNT(sQuickPPItems),
};

struct QuickBatch
{
    struct Pokemon before[PARTY_SIZE], after[PARTY_SIZE];
    struct QuickDose doses[QB_COUNT];
    u16 stock[QB_COUNT], left[QB_COUNT];
    u8 row[QB_COUNT]; // One-based index into doses, or zero if unused.
    // Kleen | Sorting a small array of indices leaves the actual Bag
    // withdrawals, rollback and quest hooks in their original order.
    u8 display[QB_COUNT];
    u16 peak[ARRAY_COUNT(sQuickMedicines)];
    u8 size, partyCount, firstItem, endItem;
    bool8 partial;
};

STATIC_ASSERT(sizeof(struct QuickBatch) <= 1536, QuickBatchFitsMenuHeap);

static u16 QuickBatchItem(u32 i)
{
    if (i < QB_MEDICINE)
        return sQuickRevives[i];
    if (i < QB_CURE)
        return sQuickMedicines[i - QB_MEDICINE];
    if (i < QB_PP)
        return sQuickCures[i - QB_CURE];
    return sQuickPPItems[i - QB_PP];
}

// Only successful effects on a private copy consume a reservation. The field
// effect also applies the Revival Herb friendship cost and clears Toxic's
// counter. The quest hook belongs to commit, never to the preview.
static bool32 QuickReserve(struct QuickBatch *batch, u32 slot, u32 i, u32 move)
{
    u16 item = QuickBatchItem(i);
    u16 oldHP = batch->after[slot].hp;
    if (!batch->left[i] || ExecuteTableBasedItemEffect(&batch->after[slot], item, slot, move))
        return FALSE;
    // A berry can have different values on different teammates. Rank
    // the whole row by its biggest single effective heal, after rounding
    // and capping, never by the summed HP of a stack of weak berries.
    if (i >= QB_MEDICINE && i < QB_CURE)
    {
        u16 gain = batch->after[slot].hp - oldHP;
        if (gain > batch->peak[i - QB_MEDICINE])
            batch->peak[i - QB_MEDICINE] = gain;
    }
    if (!batch->row[i])
    {
        batch->doses[batch->size].item = item;
        batch->row[i] = ++batch->size;
    }
    ++batch->doses[batch->row[i] - 1].count;
    --batch->left[i];
    return TRUE;
}

static void QuickBatchHP(struct QuickBatch *batch, u32 slot)
{
    struct Pokemon *mon = &batch->after[slot];
    u32 i;

    if (!mon->hp)
    {
        for (i = 0; i < QB_MEDICINE; ++i)
            if (QuickReserve(batch, slot, i, 0))
                break;
        if (!mon->hp)
        {
            batch->partial = TRUE;
            return;
        }
    }

    if (mon->hp < mon->maxHP)
    {
        u16 gain[ARRAY_COUNT(sQuickMedicines)] = {0};

        // Like PlanQuickHeal, measure each available type just once. Compare
        // capped gains again after each dose so berries win the final tie.
        for (i = 0; i < ARRAY_COUNT(gain); ++i)
        {
            if (batch->left[QB_MEDICINE + i])
            {
                struct Pokemon preview = *mon;
                if (!ExecuteTableBasedItemEffect(&preview, sQuickMedicines[i], slot, 0))
                    gain[i] = preview.hp - mon->hp;
            }
        }
        while (mon->hp < mon->maxHP)
        {
            u32 best = ARRAY_COUNT(gain), remaining = mon->maxHP - mon->hp;
            u32 least = remaining + 1;
            for (i = 0; i < ARRAY_COUNT(gain); ++i)
            {
                u32 actual = min(remaining, gain[i]);
                if (batch->left[QB_MEDICINE + i] && actual && actual < least)
                {
                    best = i;
                    least = actual;
                }
            }
            if (best == ARRAY_COUNT(gain))
                break;
            if (!QuickReserve(batch, slot, QB_MEDICINE + best, 0))
                gain[best] = 0;
        }
    }

    // HP treatment may already have removed the ailment. A Full Restore
    // can also cure status at full HP, after the dedicated cures run out.
    if (mon->status & STATUS1_ANY)
    {
        for (i = QB_CURE; i < QB_PP; ++i)
            if (batch->left[i] && (mon->status & GetItemStatus1Mask(QuickBatchItem(i)))
                && QuickReserve(batch, slot, i, 0))
                break;
        if (mon->status & STATUS1_ANY)
            for (i = QB_MEDICINE; i < QB_CURE; ++i)
                if (QuickBatchItem(i) == ITEM_FULL_RESTORE)
                    QuickReserve(batch, slot, i, 0);
    }
    if (mon->hp < mon->maxHP || (mon->status & STATUS1_ANY))
        batch->partial = TRUE;
}

static void QuickBatchPP(struct QuickBatch *batch, u32 slot)
{
    struct Pokemon *mon = &batch->after[slot];
    u8 limit[MAX_MON_MOVES] = {0};
    u8 bonuses = GetMonData(mon, MON_DATA_PP_BONUSES, NULL);
    u32 i, supply = QB_PP;

    // Elixirs use the engine's all-moves path. Guard every move before
    // entering it, including an unused slot in a partially populated set.
    for (i = 0; i < MAX_MON_MOVES; ++i)
    {
        u16 move = GetMonData(mon, MON_DATA_MOVE1 + i, NULL);
        if (move >= MOVES_COUNT)
        {
            batch->partial = TRUE;
            return;
        }
        if (move != MOVE_NONE)
            limit[i] = CalculatePPWithBonus(move, bonuses, i);
    }

    // Spend the preferred type across this mon's entire moveset first.
    // Re-evaluate the largest deficit after every dose. Ties are settled by
    // move order and an Elixir can fill multiple slots with one reservation.
    for (;;)
    {
        u32 best = 0, missing = 0;
        for (i = 0; i < MAX_MON_MOVES; ++i)
        {
            u32 pp = GetMonData(mon, MON_DATA_PP1 + i, NULL);
            if (limit[i] > pp + missing)
            {
                best = i;
                missing = limit[i] - pp;
            }
        }
        if (!missing)
            return;
        while (supply < QB_COUNT && !QuickReserve(batch, slot, supply, best))
            ++supply;
        if (supply == QB_COUNT)
        {
            batch->partial = TRUE;
            return;
        }
    }
}

static bool32 PlanQuickBatch(struct QuickBatch *batch, u8 mode, u8 slot)
{
    u32 i;
    memset(batch, 0, sizeof(*batch));
    if (mode < QUICK_HEAL_TEAM_ALL || mode > QUICK_HEAL_MON_PP
        || !gPlayerPartyCount || gPlayerPartyCount > PARTY_SIZE
        || (mode == QUICK_HEAL_MON_PP && slot >= gPlayerPartyCount))
        return FALSE;

    batch->partyCount = gPlayerPartyCount;
    memcpy(batch->before, gPlayerParty, sizeof(batch->before));
    memcpy(batch->after, batch->before, sizeof(batch->after));
    // PP-only visits need just five stock checks, even with a full Bag.
    batch->firstItem = mode == QUICK_HEAL_MON_PP || mode == QUICK_HEAL_TEAM_PP ? QB_PP : 0;
    batch->endItem = mode == QUICK_HEAL_TEAM_HP ? QB_PP : QB_COUNT;
    for (i = batch->firstItem; i < batch->endItem; ++i)
    {
        u16 item = QuickBatchItem(i);
        batch->stock[i] = GetItemCountInBag(item);
        if (batch->stock[i] && GetItemEffect(item) && Rogue_AllowItemUse(item))
            batch->left[i] = batch->stock[i];
    }
    for (i = 0; i < batch->partyCount; ++i)
    {
        struct Pokemon *mon = &batch->after[i];
        if ((mode == QUICK_HEAL_MON_PP && slot != i)
            || GetMonData(mon, MON_DATA_SPECIES, NULL) == SPECIES_NONE
            || GetMonData(mon, MON_DATA_IS_EGG, NULL))
            continue;
        if (mode == QUICK_HEAL_TEAM_ALL || mode == QUICK_HEAL_TEAM_HP)
            QuickBatchHP(batch, i);
        if (mode != QUICK_HEAL_TEAM_HP)
            QuickBatchPP(batch, i);
    }
    return batch->size != 0;
}

// Kleen | Take one row per category per round. HP and PP have no
// common scale. This lets a Max Elixir and a large HP heal both show
// up on the first page even with a long list of other medicines.
// Scan backwards to reverse the actual spend lists, including ties
// (medicines before berries on display). Skip unreserved items.
static u32 TakePreviewRow(struct QuickBatch *batch, u32 out, u32 first, u32 end)
{
    u32 best = QB_COUNT;
    for (u32 i = end; i-- > first;)
    {
        if (!batch->row[i])
            continue;
        if (first != QB_MEDICINE)
        {
            best = i;
            break;
        }
        if (best == QB_COUNT || batch->peak[i - first] > batch->peak[best - first])
            best = i;
    }
    if (best != QB_COUNT)
    {
        batch->display[out++] = batch->row[best] - 1;
        // Reservations are finished. Mark only the lookup as visited,
        // leaving the exact item and quantity used for commit intact.
        batch->row[best] = 0;
    }
    return out;
}

static void BuildTeamPreview(struct QuickBatch *batch)
{
    u32 out = 0;
    while (out < batch->size)
    {
        out = TakePreviewRow(batch, out, 0, QB_MEDICINE);
        out = TakePreviewRow(batch, out, QB_MEDICINE, QB_CURE);
        out = TakePreviewRow(batch, out, QB_PP, QB_COUNT);
        out = TakePreviewRow(batch, out, QB_CURE, QB_PP);
    }
}

const struct QuickDose *QuickHealPreviewDose(const struct QuickHealPreview *view, u32 index)
{
    if (!view->batch || index >= view->size)
        return NULL;
    return &view->doses[view->batch->display[index]];
}

// No scripts or callbacks between validation and the last removal. The
// preview is the exact result we commit. Never quietly substitute a fresh
// plan if a different team or a different stock is present at confirmation.
static bool32 ApplyQuickBatch(struct QuickBatch *batch)
{
    u32 i, j;
    u16 savedItem = gSpecialVar_ItemId;
    if (!batch->size || batch->size > QB_COUNT || batch->partyCount != gPlayerPartyCount
        || memcmp(batch->before, gPlayerParty, sizeof(batch->before)))
        return FALSE;
    for (i = batch->firstItem; i < batch->endItem; ++i)
        if (GetItemCountInBag(QuickBatchItem(i)) != batch->stock[i])
            return FALSE;
    for (i = 0; i < batch->size; ++i)
        if (!Rogue_AllowItemUse(batch->doses[i].item))
            return FALSE;

    // One withdrawal per distinct item. RemoveBagItem checks every stack
    // before touching any. On failure roll back only completed withdrawals.
    for (i = 0; i < batch->size; ++i)
    {
        if (!RemoveBagItem(batch->doses[i].item, batch->doses[i].count))
        {
            while (i)
            {
                --i;
                AddBagItem(batch->doses[i].item, batch->doses[i].count);
            }
            return FALSE;
        }
    }
    memcpy(gPlayerParty, batch->after, sizeof(batch->after));
    for (i = 0; i < batch->size; ++i)
    {
        gSpecialVar_ItemId = batch->doses[i].item;
        for (j = 0; j < batch->doses[i].count; ++j)
            Rogue_OnItemUse(batch->doses[i].item);
    }
    gSpecialVar_ItemId = savedItem;
    return TRUE;
}

// Kleen | The overworld stays loaded for team heals. Never enter a
// partner, link or contest flow with a private copy of another party.
// Recheck the restrictions at commit just as we do for Bag quantities.
static bool32 QuickHealAllowed(void)
{
    return !gMain.inBattle && !Rogue_IsCatchingContestActive()
        && !InMultiPartnerRoom() && !MenuHelpers_IsLinkActive();
}

void QuickHealRelease(struct QuickHealPreview *view)
{
    TRY_FREE_AND_SET_NULL(view->batch);
    *view = (struct QuickHealPreview){0};
}

void QuickHealPrepare(struct QuickHealPreview *view, u8 mode, u8 slot)
{
    // An empty preview means the party is already fine. An empty partial
    // preview means we lack supplies. A null batch means no plan could
    // safely be made. None of these cases can consume an item.
    QuickHealRelease(view);
    if (!QuickHealAllowed())
        return;
    struct QuickBatch *batch = Alloc(sizeof(*batch));
    if (!batch)
        return;

    PlanQuickBatch(batch, mode, slot);
    view->batch = batch;
    view->doses = batch->doses;
    view->size = batch->size;
    view->partial = batch->partial;
    for (u32 i = 0; i < batch->size; ++i)
    {
        view->total += batch->doses[i].count;
        batch->display[i] = i;
    }
    if (mode != QUICK_HEAL_MON_PP && batch->size > 1)
        BuildTeamPreview(batch);
}

bool32 QuickHealCommit(struct QuickHealPreview *view)
{
    // Confirmation is single-use, including stale or rejected plans.
    bool32 used = view->batch && QuickHealAllowed() && ApplyQuickBatch(view->batch);
    QuickHealRelease(view);
    return used;
}
