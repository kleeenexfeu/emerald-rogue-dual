#ifndef GUARD_KLEEN_BATTLERS_H
#define GUARD_KLEEN_BATTLERS_H

// Kleen | A script can borrow one battler or all of these roles at once.
// This describes *who* a reaction concerns, never a copy of the Pokemon.
// In particular, restoring this record must not undo damage or a switch.
struct KleenBattlers
{
    u16 ability, item;
    u8 attacker, target, script, effect, abilityHolder, itemHolder;
    u8 saved; // Also used for the packed original user and target of a dance.
    bool8 swapped;
};

void KleenReadBattlers(struct KleenBattlers *out);
void KleenWriteBattlers(const struct KleenBattlers *in);
void KleenResetBattlerStacks(void);
void KleenSaveTarget(void);
void KleenRestoreTarget(void);
void KleenSaveAttacker(void);
void KleenRestoreAttacker(void);
void KleenSaveBattlers(void);
void KleenRestoreBattlers(void);
// Call before borrowing any roles. The matching script return restores them.
bool32 KleenCallWithBattlers(const u8 *script);
void KleenReturnWithBattlers(void);

#endif
