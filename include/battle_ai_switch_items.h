#ifndef GUARD_BATTLE_AI_SWITCH_ITEMS_H
#define GUARD_BATTLE_AI_SWITCH_ITEMS_H

void GetAIPartyIndexes(u32 battlerId, s32 *firstId, s32 *lastId);
u32 AI_GetPlannedSwitch(u32 battler);
void AI_TrySwitchOrUseItem(u32 battler);
u8 GetMostSuitableMonToSwitchInto(u32 battler, bool32 switchAfterMonKOd);
bool32 AI_PreviewSwitch(u32 battler, u32 *candidate);

// Kleen | Move scoring and switch selection must agree on why Palafin leaves.
enum ZeroToHeroPlan
{
    AI_HERO_NONE,
    AI_HERO_SWITCH,
    AI_HERO_PIVOT,
};
enum ZeroToHeroPlan AI_GetZeroToHeroPlan(u32 battler, u32 target, u32 slot);
bool32 PartyBattlerShouldAvoidHazards(u32 battler, u32 index);

#endif // GUARD_BATTLE_AI_SWITCH_ITEMS_H
