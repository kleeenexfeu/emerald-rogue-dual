# Emerald Rogue · Kleen

**What changed between the earliest saved fork and the current game**

The earliest Kleen source I could verify calls itself **EX v2.0.1a**. The current title reads **2.1.1 Kleen**. The first copy already contained custom changes, including expanded Dynamic Mon pools, an Illusion bonus, Legend Plate and extra storage. The exact upstream commit before those edits is still uncertain.

**Keep a matching ROM and save together.** The current game expects save layout **v9** and rejects v8 saves. Adding the search comments leaves the format unchanged.

## What you can do immediately

| Where | Control | Result |
| --- | --- | --- |
| Fight / Bag / Pokémon / Run | **L** or **Select** with L=A | Inspect living battlers and field effects. Left/Right changes battler, Up/Down scrolls and B returns to the same decision. |
| Field party | **Select** | Move a held item or swap two items, even with a full bag. |
| Field party | **L** or **R** | Reorder Pokémon. B cancels either operation. |
| Full party after a catch | **New Catch**, then **Select** | Compare the newcomer with the team before deciding whom to release. |
| Summary | Wait on long text | Read both abilities and longer move descriptions as they scroll inside their panels. |
| TM shop | Highlight a machine | Check the party at a glance. Incompatible members appear gray. |
| Riding | **L** or **R** | L cycles eligible mounts. R toggles flight while stationary when available. |
| Debug build | **Start → Debug** or **R + Start** | Open the tools and their built-in guide. |

## Building a team

**Two abilities can work at once.** Each form has a default innate alongside its main ability. Locked innates appear gray. Confirm an Innate Patch for a permanent unlock, or enable All Innates under Cheats for a temporary change on both sides. A duplicate effect triggers once. Selected trainer aces can use their innate too. Battle messages identify the slot that actually triggered.

**Dynamic Mons are still here.** The early list of 75 distinct move candidates still feeds the Unique generator. A roll can add moves outside the normal learnset, change a primary ability or innate, alter typing and grant stat bonuses. The new record stores the move IDs themselves, so reordering the list no longer changes what an existing roll means. The preview, encounter, PC and Safari can follow the same individual. The Unique PC opens after the lab upgrade and meeting Bill.

**Tracking changes the odds.** An eligible tracked legendary family gets 100 times the weight of an ordinary candidate. A tracked roamer gets a 35% return check instead of 7%. A Kyurem candidate has a separate 50% chance of becoming Complete when the run is built. That roll happens after the family wins selection.

**Coming home matters.** Original partners can keep improved IVs, nature changes and permanent innate unlocks. They recover their hub moves and equipment. Eligible catches and releases can reappear in the Safari with their individual traits. Day Care slots stay in place through gaps, upgraded residents earn post-run levels and a waiting egg stays available when both destinations are full. New games start with 100% Catch and Keep Fainted enabled. Ordinary capture restrictions still apply.

## New forms and signature moves

| Pokémon | What changes in play |
| --- | --- |
| **Kyurem Complete** | Trinity Core combines the holder’s sun and Electric Terrain move effects. Thermal Mastery helps Fire and Ice attacks connect. Absolute Zero hits both foes, uses the stronger offensive stat, breaks guards and screens and counts 20% extra Speed for turn order. |
| **Black and White Kyurem** | The field encounter matches the selected form. Freeze Shock boosts Attack and Ice Burn boosts Sp. Atk. Electric Terrain and sun respectively can skip the wait without spending a Power Herb. |
| **Dialga** | Foreseen Path protects Dialga from friendly attacks and helps the team hit foes that still have a move pending. Roar of Time hits both foes, bypasses Fairy immunity, delays surviving targets it damages and requires no recharge. It counts 50% extra Speed for order. |
| **Charmander family** | Wyrmfire uses Fire for offensive bonuses and Dragon for type matchups. Its four-turn effect damages eligible non-Dragons. Reusing the move while active leaves the original end turn intact. |
| **Arceus and Silvally** | Legend Plate and Legend Memory use a shared type choice for Judgment and Multi-Attack. It considers the target’s typing, absorption and weather. |
| **Honedge family** | Swirling Blade is a high-critical-hit Steel slicing move. Other species can access it through tutors. |

The source contains **49 additional Mega forms and 45 stones**. The supplied settings enable **35 forms and 34 stones**. Fourteen forms still use temporary artwork, including the Mega Zygarde path to Nihil Light. Choosing Debug leaves that gate closed. New mastery rewards, form tables, shop stock, Pokédex entries, species abilities and the Floettite field action support the roster.

## Fixes you are likely to notice

- **Battle effects** now account for the actual stat change after Contrary, Simple and caps. Opportunist can copy a real end-of-turn Speed Boost. Parting Shot resolves reactions before switching. Booster Energy can take over when a qualifying field ends.
- **Targets and damage** get more consistent treatment in doubles. The game checks redirection, ally protection, hazards and screens against the relevant battler or side. Shell Bell totals damage actually dealt across hits and targets. Fickle Beam uses one roll for power, text and animation.
- **Trainers and AI** handle odd-sized doubles teams, two-trainer party gaps, rival swaps, boss history and saved identities more carefully. The AI considers both abilities and estimates switch-in damage without changing the actual party.
- **Battle art** includes separate front and back idle loops across generations 1–5, alternate views, motion paths and special effects. Animations pause during moves and resume afterward. Roar of Time centers between two foes and falls back to one. Mega Evolution, Transform, charge moves and battle buttons have additional cleanup and positioning fixes.
- **Riding and maps** handle Town Map warps, landing, a single registered whistle, bridge dismounts, trees, shorelines, ledges, reflections and large followers. Ride Training refreshes Ditto when the chosen mount changes. Start-menu encounter icons, weather and field effects check limited sprite and palette space.
- **Storage and menus** include 15 usable PC boxes for 450 Pokémon. The early fork already had 85 Safari slots, split 60 ordinary and 25 legendary. The substantial changes there concern retention, navigation and reconstruction. PC markings, item icons, vending balances, outfit colors, four-digit Dex numbers and returning cursors have dedicated fixes.

## Behind the scenes

The player, world, PC and Rogue data now occupy four separate save blocks. Two rotating copies support recovery after interrupted writes. Compact Pokémon records share the same access routines. Retired Emerald systems free storage, while Rogue’s own hub decorations, berry blenders and bag Pokéblocks remain.

The debug build includes a battle inspector, party and Unique editors, Animation Lab and sprite viewer. The Windows launcher offers ROM only, Python and ARM checks, or those checks plus C scenarios in mGBA. It asks separately whether to build Standard or Debug.

For exact mechanics, search keys, the Mega roster and the idle index, open [Kleen-Reference.md](Kleen-Reference.md). To follow a fix in VS Code, press **Ctrl+Shift+F** and paste a key such as `RIDE_WARP`, `DYNAMIC_MON_POOLS` or `SHELL_BELL_HEALING`. Exclude `docs/**` to see only the implementation and tests.
