# How spread moves resolve

[Watch the eight recorded battles](../../README.md#double-battles)

A spread attack can land on both foes or on both foes and the user's partner. If only one target remains, its normal single-target animation and text still work. A move keeps its original targeting in gameplay.

## What happens during a hit

1. **Check each recipient.** A miss, Protect, immunity, Substitute, Disguise or Ice Face only affects that slot. Damage for every recipient is calculated before any KO boost. A changed form or a missing foe cannot add an unintended target.
2. **Start the impact together.** The game issues the HP bar commands on one frame. A small hit can finish earlier than a large one. Substitute takes its own damage. Disguise pays its separate HP cost and Ice Face loses no HP to the blocked hit.
3. **Report the results.** Critical hits, weaknesses, resistances and immunities get separate messages. The names within one result share a box. A long list of nicknames can scroll inside that box.
4. **Resolve move effects.** Drains use each target's actual loss, including the remaining HP on a doll. The ally's share comes first when applicable, followed by the opposing left and right slots. Big Root scales the shares individually. Liquid Ooze reverses only its own share. A later drain cannot revive the user. Matcha Gotcha checks each burn after that target's drain.
5. **Apply stat drops.** The game checks every eligible target, then applies the same stat's drops together before Defiant, Competitive or an Adrenaline Orb reacts. Simple and stage limits can change the amounts, so different amounts get separate text. Intimidate uses the same process on entry. Contrary, Mirror Armor and other exceptions retain their own responses.
6. **Check damage reactions.** The game checks Rough Skin, Iron Barbs, Innards Out and Aftermath first, then Rocky Helmets, then the remaining defensive abilities. In each pass the partner precedes the opposing slots. Both ability slots get their own checks. A knockout here cannot cancel damage to another target.
7. **Settle recoil and knockouts.** Ordinary proportional recoil uses the combined actual loss once. Mind Blown pays its own half-HP cost once before impact. A surviving attacker gets credit for each direct KO, including its partner. Multiple direct KOs share a message. The sprites normally fall together. If a Substitute needs the shared animation system, the game finishes those animations individually.
8. **Finish each target and the move.** Attacker abilities such as Toxic Chain, target items and item removal use the original recipient. Toxic Chain has a 30% chance of badly poisoning each eligible hit, with or without contact. Shield Dust and Covert Cloak block it. A global berry check waits until every Knock Off has resolved. A qualifying Eject Button can bring in an Intimidate user before Red Card checks the original attacker. Make It Rain accounts for each successful hit but shows one coin message. Its Special Attack cost and Clanging Scales' Defense cost each apply once per successful move.

In this fork, Roar of Time still hits Fairy types. It delays a surviving foe only if that foe took direct damage and has a move left to use. The two confirmations share a message. A replacement never inherits a postponed action.

## How the scripts keep track of battlers

[The spread handler](../../src/kleen_spread.inc.c) saves each recipient's damage, status to reflect, move effects, script position and active return addresses. It resumes targets in battle order. [The battler helpers](../../src/kleen_battlers.c) restore nested effects in reverse call order.

The [battle engine](../../include/battle.h) sets `BATTLE_SCRIPT_STACK_DEPTH` to 20 for script returns, callbacks and each of the three independent battler stacks. Depth counts callers waiting to resume. For example, Brutal Swing can trigger two abilities and a Weakness Policy on each of three targets. Those nine reactions reuse slots as they finish. An Eject Pack switch that brings in Intimidate can go deeper because the switch is still waiting while the new abilities run.

| Script operations | State kept for the caller |
| --- | --- |
| `saveattacker` and `restoreattacker` | Just the move user |
| `savetarget` and `restoretarget` | Just the current target |
| `savebattlers` and `restorebattlers` | Both battlers, the script and effect battlers, ability and item holders and IDs, the old saved battler byte and swap direction |

Restores leave HP, status, stat stages, item consumption, party changes and faint markers intact. The game resets the battler stacks between actions. A script `call` skips the subroutine if it cannot save a return address. Paired script and callback pushes require space in both stacks. An ability can require three free script entries and one free callback entry, and grouped stat drops require four free script entries. Check the available space before adding a native reaction that redirects the script.

### Calling a temporary script from C

Use `KleenCallWithBattlers(script)` **before** changing the attacker, target or popup owner. It returns false if either the script stack or the full battler stack is full. On success it saves the current instruction as the return point. The caller must consume the trigger or advance its state so that returning to that instruction does not repeat the reaction.

The script stack has one bit per return address. Only a tagged return pops a full battler frame. An ordinary nested call can run an ability popup, and an explicit `savebattlers` pair can protect a smaller section of the same script. Each finishes independently. The [stack tests](../../test/kleen_spread_stack.c) mix all three kinds of calls, fill all 20 levels and reuse the slots after return.

| Example | What must survive the return |
| --- | --- |
| King's Shield, Obstruct or Silk Trap | The attacker can receive a stat drop and trigger both traits. The original move user still owes Life Orb damage for hitting a different recipient. |
| Defog or Tidy Up | A removal message can name either side and the animation can select a Substitute. Each subsequent check starts with the original user and target. |
| Eject Button or Eject Pack | Hazards can temporarily set the current move to `MOVE_NONE`. If the attacker stayed in, restore the move for its own costs and items. A pivot move gives the item control of the switch. |
| Red Card | A blocked switch leaves the attacker responsible for its costs. A successful switch clears the outgoing Pokémon's damage history. A reserve with Shell Bell cannot collect its healing. |
| Pickpocket | A successful theft persists. A later Protect on a different recipient cannot cancel the contact. |

A battler ID identifies a **position**. Check the party index before resuming the interrupted move because a different Pokémon may now occupy that position. The engine deliberately leaves ordinary calls alone when a new target or move is the intended result, such as a redirected move or a Dancer copy. Spread recipients also have their own continuations because they resume in target order.

### Checking the fixes in a battle

- Give a reserve Pokémon a Shell Bell and leave it injured. Have its teammate use a spread attack into Red Card with that reserve as the only possible replacement. The reserve should enter at its previous HP before any hazards.
- Use Hyper Voice on one Ghost and one normal recipient, then use Stomping Tantrum. Swapping the two opponents should leave its power unchanged. Two immune foes should activate the double-power bonus.
- Use Flame Burst on a target with 1 HP beside a partner at 160 of 320 HP. The first target should faint and the partner should finish at 140 HP. Magic Guard on the partner should keep it at 160 HP.

## Switches, hazards and copied boosts

In Scarlet and Violet, [Opportunist acts before Mirror Herb](https://wiki.xn--rckteqa2e.com/wiki/びんじょう). The holder keeps the Herb if all the stats it could copy have reached +6. A [cartridge test with Agility](https://www.smogon.com/forums/threads/scarlet-violet-battle-mechanics-research.3709545/page-11) gave the holder +4 Speed. [Gains from two opposing Pokémon can add together](https://www.smogon.com/forums/threads/scarlet-violet-battle-mechanics-research.3709545/page-21). Each effect now records the original gains independently. Neither can copy a boost from Opportunist or Mirror Herb.

[Costar](https://bulbapedia.bulbagarden.net/wiki/Costar_%28Ability%29) takes the ally’s current stages on entry, including drops and critical-hit effects. This does not trigger an opposing Herb or Opportunist. Another change to the partner later in the turn leaves the snapshot alone. The entrant can still use its own Herb on an opposing boost.

The two-ability combinations below belong to this fork. These are repeatable scenarios from the [hazard tests](../../test/kleen_spread_hazards.c) and [Costar tests](../../test/kleen_spread_costar.c). The measured peaks count suspended battle scripts. They do not measure the CPU stack or establish a worst case.

| Situation | Sequence and result |
| --- | --- |
| Roar into all five hazards | Shinx starts with 480 HP. Three Spikes layers take 120, Stealth Rock takes 60, and two Toxic Spikes layers badly poison it. Sticky Web drops Speed by one. Defiant and Competitive give +2 Attack and +2 Sp. Atk. Steelsurge takes 30 HP. Opportunist and then Mirror Herb give Copperajah +4 in both attacking stats. The first poison tick takes 30, leaving Shinx at 240 HP. Peak depth was four. |
| Snarl into Eject Pack or Eject Button | Wobbuffet has +2 Attack from Swords Dance and −1 Sp. Atk from Snarl. After hazards, Shinx copies those stages with Costar, replacing the Web drop with neutral Speed. Intimidate triggers two Defiants, one Competitive and an Adrenaline Orb. Each opposing Herb copies +4 Attack, +2 Sp. Atk and +1 Speed. With both Herbs, Shinx and Wobbuffet finish at +6 Attack, +1 Sp. Atk and +1 Speed. Only Shinx takes hazards. Peak depth was six. |
| Both partners have Costar | Mankey uses Swords Dance. Flamigo switches back in at +2 Attack, then uses Dragon Dance. Mankey returns and copies +3 Attack and +1 Speed. A second Dragon Dance leaves Flamigo at +4 and +2, while Mankey stays at +3 and +1. |
| Both partners have Costar and Mirror Herb | Flamigo enters beside Mankey after Swords Dance. Both Herbs copy the first opposing Dragon Dance. A second dance gives them nothing further. Both partners finish at +3 Attack and +1 Speed. |

The switch scripts save the entrant while a message names a partner or another battler. On return, hazards and further entry effects resume on the same entrant. In the animated test build, the two-minute timeout restarts when playback advances to a new turn.

## Four Pokémon with all three effects

The [four-battler tests](../../test/kleen_four_copiers.c) give every active Pokémon both Costar and Opportunist and a Mirror Herb. Starting stages are set after the opening abilities on the first turn. This test setup leaves all four Herbs intact and does not change the game or save format.

In a neutral opening, **Howl → Dragon Dance → No Retreat → Shell Smash** produces eight Opportunist activations and four Herb uses. The highest script depth was three. Each Pokémon finishes its own copy before the next one starts.

1. Flamigo uses Howl. It and Falinks each gain one Attack stage. Mankey and Cloyster each copy the combined two stages twice, reaching +4 Attack.
2. Mankey uses Dragon Dance. It reaches +5 Attack and +1 Speed. Both opposing Pokémon copy the two gains twice and spend their Herbs.
3. Falinks uses No Retreat. Mankey reaches +6 Attack and Cloyster reaches +5. Both also copy the other four gains once.
4. Cloyster uses Shell Smash. Only one more Attack stage fits, so each foe gains just one Attack stage. Both receive +2 Speed and +2 Sp. Atk. Neither copies the drops in Defense and Sp. Def.

| Pokémon | Attack | Defense | Sp. Atk | Sp. Def | Speed |
| --- | ---: | ---: | ---: | ---: | ---: |
| Flamigo | +4 | 0 | +2 | 0 | +4 |
| Mankey | +6 | +1 | +1 | +1 | +2 |
| Falinks | +5 | +1 | +3 | +1 | +5 |
| Cloyster | +6 | 0 | +3 | 0 | +3 |

The same sequence also runs with all five stats at −6, +2, +5 or +6. All four Herbs are used from −6, neutral or +2. All four are kept from +5 or +6. Nine additional positions mix different stages across battlers and stats. They use four turns to keep the move order fixed as Speed changes. For example, with starting stages of −6, 0, +2 and +5 in the table’s order, only Cloyster keeps its Herb.

The other tests cover all 24 move orders for Swords Dance, Calm Mind, Iron Defense and Nasty Plot, plus a battle where all four return to the field and use Costar. In the Meteor Beam tests, all four charge from neutral and finish the charge turn at +4 Sp. Atk. Each gains one stage from charging, two from copying both opposing charges, and one from the Herb. All four then fire at their chosen targets.

## Battle memory

[Battle setup](../../src/battle_util2.c) allocates and clears the following data as part of `BattleResources`. The data follows the existing transfer buffer, so its addition preserves the earlier field offsets. Battle teardown releases it with the same allocation. A move needs no extra allocation for these records.

| Data | GBA bytes |
| --- | ---: |
| Per-target hit snapshots and spread state | 540 |
| Saved battler roles, move IDs and user party slots | 352 |
| Grouped stat changes | 40 |
| Four Mirror Herb queues | 32 |
| **Total added to BattleResources** | **964** |

Compared with the eight-level version, the two live stacks each grow from 36 to 84 bytes. Together with the 964 bytes above, that uses 1,060 additional bytes of the existing 112 KiB heap during battle. It frees 512 bytes of fixed EWRAM, for a net cost of 548 bytes during battle. The heap size and save format stay the same.

The C calls add 60 bytes to the previous 20-level build. Each full frame gets a two-byte move ID and a one-byte party index. The return bits fit in the existing three bytes of padding in each script stack. The ARM build puts `BattleResources` at 5,348 bytes, up from 5,288. `BattleScriptsStack` stays at 84 bytes.

The [allocator](../../gflib/malloc.c) rounds requests to four bytes. A small remainder can stay in an allocated block. Battle code requests the size of each structure and uses only that space. The shared heap supplies temporary storage for windows, animations and the battle overview.

On 29 December 2026 the ARM release check walked the heap after each setup step. Ten consecutive cycles alternated singles and doubles. Each measurement found one contiguous free block. Every teardown returned the heap to one free block of 114,672 bytes plus its 16-byte header.

| Setup step | Free heap in bytes |
| --- | ---: |
| Core battle allocations | 86,412 |
| Sprite data and battler graphics | 48,924 |
| Backgrounds and windows | 15,788 |

For historical comparison, the preceding 20-level build used 60 fewer bytes. Its animated mGBA tests recorded minimum free space of 11,736 bytes during Roar and Snarl hazard sequences and 5,736 bytes while toggling the battle overview. These two animated minimums have not been remeasured since adding the move and party fields. Other battles or menus may use more.

## Reproducing the tests

Run these from the source directory. The first command runs all spread checks. The second runs the move-family cases. The third runs the 32 audit tests with 81 configurations across singles and doubles.

```sh
make -j8 RELEASE=0 check TESTS='Kleen spread'
make -j8 RELEASE=0 check TESTS='Kleen spread variety'
make -j8 RELEASE=0 check TESTS='Kleen spread audit'
```

Run the four-holder sequences with `make -j8 RELEASE=0 check TESTS='Kleen four copiers'`. Run the other switch and copy sequences with `make -j8 RELEASE=0 check TESTS='Kleen spread hazards'` and `make -j8 RELEASE=0 check TESTS='Kleen spread Costar'`.

For the nesting limit alone, use `make -j8 RELEASE=0 check TESTS='Kleen spread stack'`. These tests check all 20 levels, excess calls, independent saves, paired returns and repeated battles ending with unfinished reactions.

The test runner reports a parameterized group as one test. The table lists 1,375 individual configurations across the named groups. The basic timing tests also sweep the damaging moves in the move table and test Earthquake from all four positions.

| Test files under [test](../../test/) | Configurations | What varies |
| --- | ---: | --- |
| `kleen_audit_damage.c` | 16 | Explosions, Flash Fire, Wind Rider, resistance berries, Ice Face and Substitute after Neutralizing Gas |
| `kleen_audit_effects.c` | 47 | Forced switches, both trait slots, contact, shields, partial hits, Stomping Tantrum and Flame Burst |
| `kleen_audit_stats.c` | 18 | Intimidate, Rattled, Supersweet Syrup, White Herb, Contrary and Mirror Armor |
| `kleen_four_copiers.c` | 80 | All 24 Speed orders, mixed stages, repeated switches and split or focused Meteor Beam targets |
| `kleen_spread_costar.c` | 23 | One or both partners, re-entry, opposite teams, drops, Focus Energy and switching items |
| `kleen_spread_hazards.c` | 29 | Full hazards, both ability orders, repeated copies, stat caps, suppression and double Herbs |
| `kleen_spread_card.c` | 168 | Red Card, competing items, two active traits and their order |
| `kleen_spread_eject.c` | 86 | Eject Button competition, contact reactions and Speed changes |
| `kleen_spread_policy.c` | 112 | Weakness Policy with two ability slots and a second holder |
| `kleen_spread_contact.c` | 78 | Eight Helmet layouts, contact prevention, powder immunity, lethal Ooze and mixed switches |
| `kleen_spread_extreme.c` | 24 | Brutal Swing at 384, 321 or 320 HP with two direct KOs |
| `kleen_spread_drain.c` | 100 | Parabolic Charge, Matcha Gotcha, healing items, status and blockers |
| `kleen_spread_recoil.c` | 53 | Actual loss, burn, paralysis, recoil prevention and Mind Blown |
| `kleen_spread_combos_cost.c` | 120 | Ten moves with a test-only recoil cost, two target rules and six configurations each |
| `kleen_spread_combos_drain.c` | 63 | Seven drain moves with different recovery rates and contact rules |
| `kleen_spread_combos_effects.c` | 60 | Four ailments, cures, flinching, immunities and turn order |
| `kleen_spread_combos_stats.c` | 72 | Opponent drops, Eject Pack, White Herb, Simple and Contrary |
| `kleen_spread_combos_self.c` | 60 | Make It Rain and Clanging Scales, partial hits, KOs and self-drops |
| `kleen_spread_combos_time.c` | 22 | Roar of Time, pending moves, switching and survival effects |
| `kleen_spread_combos_field.c` | 29 | Wyrmfire, Core Enforcer, Thousand Waves and trapping |
| `kleen_spread_combos_items.c` | 40 | Absolute Zero, Incinerate, Knock Off, Sticky Hold and berry ownership |
| `kleen_spread_combos_chain.c` and `kleen_spread_combos_sync.c` | 75 | Toxic Chain odds, Mind Blown, contact, blockers, Sheer Force and reflected statuses |

The test harness can temporarily widen a move to both foes or all other battlers, and can add a recoil fraction. These switches exist only in the test build. The code still uses the normal damage, status, ability and item scripts. The runner compares controller masks to catch HP bars starting on different frames, and checks the stat animation's recipient mask separately.

## Checking the animation in an emulator

Watch the first Earthquake clip or step through the same test in mGBA. After the hit flash the three green bars should get shorter on the same frame. The user’s bar should stay full. In the full-rate test recording the first three lengths went from 48 to 47 pixels together. Chikorita stopped at 45, Pikachu at 30 and Charmander at 32.

For a switch-in check, replay the four-transformation Bulldoze example. The Speed overlay should cover three targets. After Gyarados enters, the Attack overlay should cover Swampert and Necrozma. Gyarados should have full HP and its normal Speed.

## References

The order draws on Pokémon Showdown’s [spread damage handling](https://github.com/smogon/pokemon-showdown/blob/master/sim/battle-actions.ts), [ability events](https://github.com/smogon/pokemon-showdown/blob/master/data/abilities.ts) and [item events](https://github.com/smogon/pokemon-showdown/blob/master/data/items.ts). The second ability slot and custom moves follow this fork’s rules.

The comparison with RHH Expansion covered its [saved battlers](https://github.com/rh-hideout/pokeemerald-expansion/blob/master/include/battle.h), [KO counting](https://github.com/rh-hideout/pokeemerald-expansion/blob/master/src/battle_util.c), [Disguise HP bar fix](https://github.com/rh-hideout/pokeemerald-expansion/pull/9691), [Ice Face report](https://github.com/rh-hideout/pokeemerald-expansion/issues/9697) and [missing target report](https://github.com/rh-hideout/pokeemerald-expansion/issues/8890).
