# Battle idles in the species table · Kleen · 26 December 2026

Apply this update over Kleen-Shell-and-Wings.zip in the source folder beside Makefile. Let the files overwrite their previous versions and rebuild with Build.cmd. Keep all existing sprite sheets. No file removal or save conversion is needed.

## Editing one Pokémon

Find its entry in `src/data/pokemon/species_info/gen_1.h` through `gen_5.h`. The `BATTLE_IDLE` block next to the pictures controls the idle. Omit a view to keep it still. The send-out fields remain separate. Shared form macros such as Unown supply the same settings to every form using that macro.

Darkrai in `gen_4.h` uses four individually timed front poses, a forward loop on the back and an independent black glow.

```c
BATTLE_IDLE(
    .front = {
        .sheet = sIdleDarkraiFront,
        IDLE_TIMELINE(sIdleDarkraiFinish,
            {1, 10}, {2, 9}, {3, 10}, {4, 9}),
    },
    .back = { .sheet = sIdleDarkraiBack, IDLE_FORWARD_LOOP(9) },
    .periodicAnimation = ANIM_GLOW_BLACK,
    .periodicAnimationInterval = 400,
)
```

The interval counts eligible idle frames between the starts of two pulses. At 400 frames the starts are roughly 6.7 seconds apart. Each pulse takes 129 frames. Set the interval to zero to disable it. Only `ANIM_GLOW_BLACK` has an idle palette renderer. Other send-out animations need their own safe renderer before use here.

The commented definitions are in `include/mon_idle.h`. Choose one playback setting per view. Numbers in this table refer to poses in playback order, starting at one. They do not refer to raw tile slots.

| Setting | Playback after the initial delay |
| --- | --- |
| `IDLE_FORWARD_LOOP(10)` | 1 → 2 → 3 → 4, ten frames each |
| `IDLE_BACK_AND_FORTH(10)` | 1 → 2 → 3 → 4 → 3 → 2, fifteen frames at each end and ten in between |
| `IDLE_ALTERNATING_PAIRS(3)` | Flicker every three frames and change the body pose every eight steps |
| `.playback = IDLE_BREATHING` | Use the shared front or back breathing rhythm. Add `.wingBeat = TRUE` for the wing rhythm |
| `IDLE_TIMELINE(NULL, {1, 8}, {2, 4}, {2, 7}, {2, 5}, {3, 6}, {4, 9})` | Repeat pose 2 with three separate holds. Up to 64 steps can reuse four pictures |
| `.playback = IDLE_COORDINATES_ONLY` | Run the chosen path using just the original picture |
| `.playback = IDLE_FLOATING_GLYPH` | Generate the shifted Unown poses from the loaded glyph |

A timeline begins with pose 1. Its first argument can name an idle-only replacement for the second physical picture. The front timeline stores poses 1, 2, 3 and 4 in slots 0, 2, 3 and 1. The ordinary forward loop on the front uses 0, 2, 1 and 3. Check that slot order when changing patterns. The back normally uses 0, 1, 2 and 3.

Set `.path` in the same view to add travel. The 48-point path runs independently of the poses. For example, `.path = IDLE_SMALL_FIGURE_EIGHT, .framesPerPoint = 3` takes 144 display frames per trip. Omit the speed to use two frames per point. The back mirrors horizontal travel. The separate female view, when present, has its own choices. Shared artwork uses the normal view.

Set the opponent's `enemyMonElevation` in the same species entry to enable a shadow. `.followShadow` moves the shadow horizontally. `.shadowDrop`, `.groundOffset` and `.upperGroundOffset` adjust placement. The comments in the header cover personality spots, edge clearance and the higher doubles slot.

## Where the data lives

The generation headers replace the separate sheet, timing and custom sequence tables. `src/data/mon_idle.h` only declares the packed artwork. `src/battle_gfx_sfx_util.c` owns the shared path points and playback routines. The battle clocks fit in the reserved graphics block. The Unique portrait uses eight spare task bytes. The save format, sprite dimensions and four-picture limit are unchanged.

The notes below record earlier art selections and measurements. Use the generation headers as the current reference.

## Four poses and longer movement paths

Animated sheets use four 64×64 indexed poses. Solrock, Claydol and Bronzong move their resting picture without allocating extra poses. A loop plays 1 → 2 → 3 → 4 repeatedly. A sweep returns through 3 and 2, holding the endpoints a little longer. The numbers after “loop” and “sweep” give the basic hold in display frames. The table lists RAManimator frame numbers starting at one, in playback order, from the supplied archive at 3579dcb. Front poses are stored out of order because the second slot also serves as the second entry picture.

Battle, the sprite viewer and the summary screen sample 48 coordinate pairs over 96 display frames, independently of the pose clock. Back sprites mirror horizontal travel. The renderer restores both secondary coordinates immediately after building OAM. The summary keeps its phase separate from the battle. Separate female sheets retain their previous poses and timing.

| Movement | Species | Travel from rest |
| --- | --- | --- |
| Wide figure eight | Cottonee, Emolga | ±6 px horizontally and ±3 px vertically |
| Figure eight | Butterfree, Venomoth, Beautifly, Dustox, Yanma front, Ninjask, Vanillite, Vanillish, Vanilluxe, Volbeat, Illumise, Drifloon | ±5 px horizontally and ±2 px vertically |
| Small figure eight | Magnemite, Magneton, Chimecho | ±3 px horizontally and ±2 px vertically |
| Hover | Cloyster, Starmie front, Remoraid, Feebas, Solrock, Claydol | Up to 3 px above rest |
| U-shaped path | Combee, Bronzong | ±6 px horizontally and up to 3 px above the center |
| Sway | Forretress | ±4 px horizontally and ±1 px vertically |

Cyndaquil and Quilava have two pairs of flame poses. Play 1 and 2 four times, then 3 and 4 four times. Each flame state lasts three display frames. The body changes posture every 24 frames. This uses the same four tile slots as a regular idle.

## Shell and Wings

- Both halves of Cloyster move, including the ridge above the front horn and the shell to the left of the diagonal back seam. The face stays between the valves. Venomoth closes the right wing over the left wing.
- Yanma loops through four front poses in 28 display frames. The back sweeps through a flap over the same interval while the body stays anchored. Heracross keeps the outline of its head and horn intact.
- Remoraid and Feebas swim on both sides. Combee completes a wingbeat in 20 frames. The wing and swim cycles run independently of the 96-frame paths.
- Glameow uses the clean expansion artwork redrawn into four poses per view with the project’s existing palette indices. Froslass has a continuous front collar and neck.
- Cottonee and the Vanillite family have opponent shadows. The shadows follow the side-to-side movement while staying level. The higher doubles slot gives tall sprites extra room at the top. Check the clouds and the gap under the cones at the two extremes.
- At the far left of doubles, Combee and Bronzong start the U at its left end. Venomoth travels three pixels left and five right. Other slots keep the full centered paths.
- Darkrai uses the send-out Glow Black curve on both sides. Each cycle begins after 400 eligible idle ticks and repeats every 400 ticks, about 6.7 seconds at normal speed. The darkening and return take 129 samples. Only the displayed OBJ colors change. An interrupting move cancels an active pulse and the ordinary send-out animation retains control on entry.

## Earlier touch-ups

- Spearow keeps the feet planted while the chest and folded wing move together. Both sides of Cloyster’s shell move down to the lower spikes. The gap widens on the back view as the shell opens.
- Cubone’s bone follows the hand. Paras and Parasect have restored leg outlines. Tentacruel’s trunk has a continuous curve. Tauros has a repaired hump and cheek. Lapras’s front spike follows the shell as a single piece.
- Venomoth’s back wings fold together with a six-frame sweep. Beautifly, Dustox and Archen flap more slowly. Archen’s raised wing and Combusken’s front crest have repaired edges.
- Vanilluxe changes expression as the cloud grows. The two faces keep their different expressions.

## Checks without a debugger

Run the Kleen suite from Build.cmd. The motion tests exercise the rendered coordinates, pauses, missing battlers, replacement graphics, pose order and holds. For a visual check, watch a complete figure eight on each side, then start a move, switch or hide a battler behind a substitute. Check the return to neutral, then repeat with a missing doubles partner and native speedup. Inspect Cyndaquil and Quilava at normal speed and watch the transition from the fourth pose to the first on Spiritomb and the three gears.

In the sprite viewer, cycle both palettes, press L and R, and switch species during a delayed intro. Check that the summary returns to its normal position when changing Pokémon. Watch Magnemite and Magneton in both views and check that Starmie only floats in front.

In a double battle, check each opposing position with Cottonee, the Vanillite family, Solrock, Claydol and Chimecho. Start a move during the widest part of the path. Switch the higher slot to a grounded species and check the shadow disappears. Leave Darkrai idle for two pulses, interrupt one with an attack and switch to a different species. Its new palette should appear immediately.

## Six base-form idles · 26 December 2026

Typhlosion, Girafarig and Swampert use both original front pictures in the idle. The two drawings in `idle_front.png` connect them. Keep the finish argument set to `NULL` so pose 4 displays the original second picture. The return trip plays the two drawings in reverse. Meganium, Feraligatr and Slowking keep their approved idle finishes. All six retain their original send-out pictures, palettes and separate variants.

| Pokémon | Ticks per cycle | What to watch |
| --- | ---: | --- |
| Meganium | 64 | The head leads the dip and the petals settle behind it. |
| Typhlosion | 56 | The forearm swings back as the stance widens. The back keeps its paired flame poses. |
| Feraligatr | 62 | The head lowers into the crouch. Check the back of the neck above the shoulder. |
| Slowking | 90 | Check the leg outline at the low point of the nod. |
| Girafarig | 58 | The forelegs lift as the tail head dips. The back keeps its previous timing. |
| Swampert | 72 | The arms draw in as the head drops and the cheek fins follow the face. |

Run `make -j8 RELEASE=0 check TESTS='Kleen six idles'` to check the displayed tiles in all four battler slots, the return to rest, pause recovery and the original entry pictures.

## Deferred on 26 December 2026

- Consider replaying the send-out animation after a configurable interval or during selected moves. The interval is undecided. Keep the existing pause rules until moves that control tiles, positions, affine transforms or visibility have been checked. Independent effects such as flame flicker are candidates for selective playback.
- Arceus remains provisional. Revisit the weight of the rise and the back view while keeping the green details attached to the gold ring.

## Frame selections

| Species | Front | Back |
| --- | --- | --- |
| Charmander | 1, 2, 3, 6 · loop 10 | 1, 2, 3, 6 · loop 10 |
| Squirtle | 3, 2, 1, 5 · sweep 8 | 3, 2, 1, 5 · sweep 8 |
| Caterpie | 1, 3, 5, 7 · loop 11 | 1, 3, 5, 7 · loop 11 |
| Spearow | 1, 2, 5, 3 · sweep 7 | 1, 2, 5, 3 · sweep 7 |
| Vulpix | 1, 3, 5, 8 · loop 13 | 1, 3, 5, 8 · loop 13 |
| Primeape | 9, 8, 7, 5 · sweep 8 | Unchanged |
| Machop | 18, 16, 11, 13 · sweep 7 | 17, 14, 21, 24 · sweep 7 |
| Magnemite | 33, 1, 2, 7 · sweep 9 | Existing poses + small figure eight |
| Cloyster | Project art · sweep 10 | Project art · sweep 10 |
| Gengar | Project art · sweep 7 | Unchanged |
| Cubone | 2, 1, 17, 18 · sweep 8 | 2, 14, 1, 16 · sweep 8 |
| Hitmonchan | 1, 8, 2, 3 · sweep 7 | 1, 2, 4, 3 · sweep 7 |
| Starmie | 1, 2, 19, 21 · loop 9 | 1, 2, 3, 4 · loop 9 |
| Magmar | 1, 3, 4, 5 · sweep 8 | 1, 3, 4, 5 · sweep 8 |
| Cyndaquil | 1, 2, 7, 8 · pairs 3 | 1, 2, 7, 8 · pairs 3 |
| Quilava | 1, 2, 22, 23 · pairs 3 | 1, 2, 22, 23 · pairs 3 |
| Espeon | Project art · sweep 7 | Unchanged |
| Murkrow | Shadow removed, 4 px lower | Unchanged |
| Forretress | 24, 29, 35, 38 · sweep 9 | 24, 29, 35, 38 · sweep 9 |
| Sneasel | 9, 10, 11, 13 · sweep 9 | 9, 10, 11, 13 · sweep 9 |
| Combusken | Project art · sweep 7 | Project art · sweep 10 |
| Beautifly | 1, 2, 5, 6 · loop 7 | 1, 2, 5, 6 · loop 7 |
| Dustox | 1, 2, 7, 8 · loop 7 | 1, 2, 7, 8 · loop 7 |
| Ninjask | 1, 2, 6, 5 · loop 3 | 1, 2, 6, 5 · loop 3 |
| Carvanha | 1, 6, 7, 8 · loop 10 | Unchanged |
| Remoraid | 4, 1, 13, 15 · sweep 9 | 4, 24, 13, 15 · sweep 9 |
| Feebas | 5, 15, 18, 10 · sweep 10 | 5, 7, 1, 10 · sweep 10 |
| Combee | 29, 1, 6, 17 · sweep 3 | 15, 1, 14, 3 · sweep 3 |
| Yanma | Repaired poses · loop 7 | Wing redraw · sweep 4 |
| Glameow | Redrawn · sweep 9 | Redrawn · sweep 7 |
| Starly | 9, 11, 12, 14 · sweep 9 | 9, 11, 12, 14 · sweep 9 |
| Spiritomb | 1, 2, 3, 5 · loop 9 | 1, 4, 3, 2 · loop 9 |
| Whirlipede | 13, 9, 1, 6 · sweep 9 | 4, 1, 6, 7 · sweep 9 |
| Cottonee | 12, 13, 17, 14 · loop 10 | 18, 19, 20, 22 · loop 10 |
| Archen | 2, 4, 6, 7 · loop 8 | 2, 4, 6, 7 · loop 8 |
| Vanillite | 13, 15, 17, 21 · loop 10 | 11, 13, 16, 19 · loop 10 |
| Vanilluxe | 27, 35, 39, 37 · loop 11 | Existing poses + figure eight |
| Klink | 1, 6, 11, 16 · loop 6 | 1, 2, 3, 4 · loop 6 |
| Klang | 1, 6, 11, 16 · loop 6 | 1, 2, 3, 4 · loop 6 |
| Klinklang | 1, 6, 11, 16 · loop 6 | 1, 6, 11, 16 · loop 6 |
| Emolga | 1, 6, 16, 14 · loop 24 | 1, 6, 15, 13 · loop 24 |
| Volbeat | 1, 2, 5, 6 · loop 4 | 1, 2, 5, 6 · loop 4 |
| Illumise | 1, 2, 5, 6 · loop 4 | 1, 2, 5, 6 · loop 4 |
| Drifloon | 1, 4, 11, 12 · loop 12 | 1, 7, 10, 11 · loop 12 |

---

# Kanto idle animations · Kleen 2.1.1 · sprite revisions

## Updating a previous Kanto installation

If you installed the preceding Kanto revision with the faster Zubat and Aerodactyl wingbeats, extract the graphics directory and rebuild. This update changes 24 PNG strips for 11 species. The code, timing, cries and save format are unchanged. For earlier versions use the full overlay.

## Install

1. Start with Kleen 2.1.1 including Run Moves and Unique Preview. This overlay includes the entire Charmander family update. You can apply it directly or over the previous idle ZIP.
2. Back up or merge any overlapping local edits, especially Makefile and src/script_menu.c. Extract at the source root next to Makefile, graphics, include and src.
3. Run Build.cmd as usual. The build uses Python 3 and the project’s graphics tools. No extra Python packages are needed for packing. A clean rebuild is useful if an archive extractor preserves old timestamps over a newer local build.

The ZIP contains changed files only. It has no ROM, recording, save or audio. The save layout and cry assignments are unchanged. During a run, the Unique PC can now add new tracked families when slots are available.

## Scope and motion

Bulbasaur through Mew have four poses per view. The 174 fronts and 172 backs include 23 alternate female fronts and 21 alternate female backs. Regular, shiny and Unique colors share the indexed tiles. Later regional, Mega, Gigantamax and other separate form IDs retain their existing behavior.

### Latest artwork

- Bulbasaur’s jaw, face and ears move as one, with a delayed lift relative to the bulb. Seel’s horn, eyes, muzzle and tongue move together. Primeape bends above the ankle cuff.
- Charizard uses both original front pictures, including the small change in its mouth. Two intermediate poses lift the neck and shoulders one pixel above rest. Blastoise’s near cannon stays with the shell, with blue neck shading behind the rim.
- Beedrill’s drill, grip and forearm stay together while the wing flexes behind them. Marowak’s bone moves with its grip. The club dips from the top of the frame to avoid clipping. The back view separates the skull from the shoulder and club.
- Flareon’s tail meets the back in all four poses. Omastar’s lower outline follows the jaw up one pixel. Aerodactyl keeps the same wing shape with lighter detailing on the two intermediate poses. Moltres uses the flame motion from Ponyta and Rapidash on both views, with the beak, eyes and feet protected.

### Cycle and previous revisions

The artwork uses separate cutouts during editing. Each finished frame is a single 64×64 sprite. The game has no extra body parts to draw or position.

- The front cycle moves from rest to an intermediate pose, then to the second main pose and through a separate recovery pose. 345 of 346 resting pictures match the baseline. The front Flareon sheet fills a three-pixel gap at the base of its tail in the resting picture as well as closing the seam throughout the loop. Of 174 front sheets, 34 also retain the exact original second picture. The others use adjusted poses because many originals jump, strike or face a different direction. The second picture also appears in ordinary two-frame animations.
- Venusaur raises its body and plant before its head. The face settles after the body. Many other views use the same staggered timing where the neck and shoulders can move separately. The visible crop limits movement in back portraits.
- Ivysaur’s feet stay planted as the leaves rise. Its eyes, jaw and ears follow together. Charmander’s face and flame have different timing. Charizard carries the whole neck with the shoulders. Blastoise’s near cannon stays attached to the shell as the head moves behind the barrel.
- Pidgeot’s beak stays in front of the far wing. Aerodactyl and Zubat use both of their original front poses. The two intermediate wing positions differ on the way down and back up. Beedrill’s front wings keep their full span. These three join Pidgeot and Fearow on the faster front cycle.
- Doduo’s two heads and Dodrio’s three heads have staggered motion on both sides. Gyarados and Dragonair move their heads along with the front of the neck. Koffing and Weezing reuse the earlier moving clouds with rigid bodies. Electrode rocks slightly from side to side.
- The other adjustments cover Raticate, Raichu, Nidorina, Nidoking, Wigglytuff, Poliwhirl, Graveler, Golem, Slowpoke, Farfetch’d, Gengar, Eevee, Vaporeon, Jolteon, Flareon, Omastar, Kabutops, Moltres and Mewtwo. Alternate female views are included where present.

| View | Existing poses | Added poses | Frame order, zero-based | Ticks per pose | Loop |
|---|---:|---:|---|---|---|
| Front | 2 | 2 | 0 → 2 → 1 → 3 | 21, 13, 16, 14 | 1.07 s |
| Faster wingbeat front | 2 | 2 | 0 → 2 → 1 → 3 | 10, 7, 8, 7 | 0.54 s |
| Back | 1 | 3 | 0 → 1 → 2 → 3 | 24, 15, 18, 15 | 1.21 s |

Each battler checks its own artwork and position. A missing idle sheet, a local animation flag or a switch on one battler leaves its partner’s clock alone. The target cursor returns a sprite to a second resting callback, which now also permits playback. Active scripts, introductions, captures and queued move animations take priority across the field. The engine restores the resting pose when possible before the script begins. Shiny colors use the existing palette.

## Unique PC and Bill’s Lab

Opening Start → Unique PC during a run fills unlocked empty and expired slots before the first portrait. Existing valid entries keep their positions, traits and countdowns. A full list skips the generation query entirely. New rolls use the existing species, rarity and upgrade rules and consume randomness. If the eligible pool runs out, remaining vacancies stay empty. Bill’s Lab retains its normal list compaction and reset option.

The portrait uses its existing sprite, palette, 64 OBJ tiles, four-pose allocation and window task. The clock uses four spare bytes in that task. It queues a 2 KiB tile copy on a pose change. The type icons and text remain in their normal windows. Overworld objects have no new per-frame work.

When a portrait cannot safely fit, the details open alone. The code checks for a free sprite, a private palette, contiguous tile space, a memory block for the existing buffers and a task slot for the details. With zero task slots available it returns control to the script. Non-Unique picture boxes retain the original behavior.

## Summary and debug menus

- **Summary** — After the normal entrance animation, the front sprite idles on the summary pages. Party, PC and in-battle summaries all use the same artwork. Eggs and fainted Pokémon stay still after their entrance. Selecting another Pokémon clears the previous animation state.
- **Pokémon Sprites** — Both large sprites idle together. L and R play the normal animation previews. Both views pause and then resume. Changing the species, form, gender or shiny selection reloads the graphics. The small icon and follower use their original animation logic.
- **Animation Lab** — Press Start to run the scene. The battlers idle on the completed scene while waiting for replay. Running scripts, paused playback, manual step mode and timeouts stay under the lab’s control. The finished scene updates graphics without advancing the move counter or restarting effects.

Outside battle, the summary owns a pool of four two-pose slots. It checks that two slots are adjacent before using them as one four-pose block. Inside battle it uses the usual summary picture buffer and keeps its own four-byte clock. The battle screen reloads its graphics on return. No additional image buffers or alternate copies of the artwork are needed.

## Why differential compression helps

The artist edits complete indexed PNGs. At build time, the packer checks that each view has exactly four distinct 64×64 poses. For each eight-pixel span of an extra frame, it tries to reference a matching span in an earlier pose with a small horizontal or vertical shift. It can also specify a blank span or store eight fresh pixels. The GBA tools then compress this instruction stream with LZ77.

At picture load the game reconstructs the full poses in the battle buffers. It never uses the currently displayed sprite to calculate the next one. Pausing mid-cycle, starting at an offset and jumping directly to the resting pose cannot accumulate errors. A stale base could reconstruct incorrect pixels, so the build tracks the base and supplemental art together and the release audit compared every decoded tile with the source bytes.

## Measured storage

| Release measurement | Bytes |
|---|---:|
| 864 extra poses as raw 4bpp | 1,769,472 |
| Same strips compressed individually with ordinary LZ77 | 477,208 |
| Packed fronts | 70,048 |
| Packed backs | 96,896 |
| Packed total | 166,944 |
| Change in shared base sheets | −46,036 |
| Code, registration and alignment | +5,196 |
| Net increase over Unique Preview | **126,104** |
| Before idle support | 30,600,600 |
| First Kanto release | 30,812,052 |
| Revised Kanto release | **30,726,704** |
| Remaining release space | **2,827,728** |
| Separate debug build | 30,729,200 |

Differential packing saved 310,264 bytes (65.0%) over individual LZ77 strips. Figures come from linked data before padding to 32 MiB. No cry savings were needed.

### Wider roster estimate

The original build has 1,520 populated species or forms. Counting distinct non-null pointers per view gives 970 two-pose fronts, 491 one-pose fronts and 1,452 one-pose backs. Palette variants cost no additional tiles. A separate encoding trial treated each Kanto front as a one-pose base to estimate the cost of three supplemental poses.

| Projection | Calculation | Bytes |
|---|---|---:|
| Two-pose fronts | 970 × 70,048 ÷ 174 | 390,497 |
| One-pose fronts | 491 × 114,628 ÷ 174 | 323,462 |
| Backs | 1,452 × 96,896 ÷ 172 | 817,983 |
| Estimated total extra graphics | | 1,531,942 |

Starting with the current release and subtracting only the remaining graphics plus 16 bytes per new registry slot leaves roughly 1,439,946 bytes. This assumes unchanged future base sizes and comparable art complexity. Special forms, one-frame front timing, code growth and additional content could change that result. Keep the original cries unless actual builds need more space.

### Optional recovery, still unapplied

The release contains 1,113 distinct cry samples occupying 8,399,556 bytes. The normal and reverse tables point to shared samples. Counting the payload twice would inflate the savings. The audit used linked sample boundaries, including alignment, and mapped the compiled species cry IDs through the normal tone table. It found no byte-identical cry sample blocks.

| Option | Potential bytes reclaimed | Method |
|---|---:|---|
| Merge identical compressed battle pictures | 6,776 | Eight redundant picture blocks across both views |
| Review three cry samples unused by populated species records | 41,404 | Mega Rayquaza, Primal Groudon and Mega Slowbro. Check direct references before deletion. |
| Use base cries for forms | 1,002,680 | Remove 85 currently used sample payloads after remapping alternate forms by National Dex number |
| Base cries plus only unambiguous final evolutions | 3,324,148 | Keep separate pre-evolution cries for 23 Dex entries with multiple reachable endpoints |
| Base cries plus final evolutions for every line | 3,425,648 | Keep the 569 terminal species cries. A design choice is needed for branching lines such as Eevee. |

The last three rows are alternatives. They exclude the 41,404 bytes under review. The family calculations combine the evolution links of all forms by Dex number and keep distinct terminal branches. They use the static evolution table, so run-specific evolution rules may differ. These figures are gross sample savings. Remapping cries alone saves no ROM unless the unused audio is also omitted from the build. 

## Runtime costs

Battle graphics already reserve four 2,048-byte pictures at each of four positions. The descriptor rows now match that capacity. The 64 extra descriptor bytes and 16 bytes of idle state fit inside previously unused space. The structure remains 320 bytes. The non-battle frame limit stays at two.

Static release EWRAM remains 258,702 bytes and IWRAM remains 25,464 bytes. No new persistent battle heap or OBJ VRAM allocation is needed. The summary clock lives in the temporary summary structure. The decoder uses at most 2,996 bytes of the existing 16 KiB decompression buffer for these views, only at load. The normal battle update queues at most one 2 KiB transfer per rendered frame. Up to four visible poses can reset together during a transition.

## Verification

- Release and debug linked. All 83 Kleen tests and 5 Unique preview tests passed. The Kanto tests cover every registered view. A separate audit decoded the linked release data, compared all 1,384 poses byte for byte with their source tiles and checked all resting poses against the baseline ROM.
- The Pokémon Sprites check in mGBA stepped through all 151 Kanto species and their alternate graphics. It compared each loaded tile buffer and the cycle in video memory with the source poses for all 346 views. For this revision, 63 targeted comparisons checked selected body parts and key poses. The audit also checked the tail seam on Flareon and the silhouettes of Aerodactyl’s two transitions.
- Nine mGBA doubles fixtures covered wild battles, trainers and two opposing trainers. With Machop in either opponent slot, its four poses resumed after targeting and a full turn. Chikorita stayed still outside battle actions. Two Machop both resumed. The tests also held individual animation flags on the other slot.
- mGBA checks covered party and PC summaries, changing pages and species, fainted state, in-battle summary and return, both Pokémon Sprites previews and Animation Lab doubles, replay, Mega and manual stepping.
- With the run flag enabled on an in-memory copy of a save, the Start menu opened Unique PC. Pidgeot and Aerodactyl cycled through the four front poses. Larvitar stayed static. The tracker filled two vacancies and kept the same entries on reopening in each test.
- Separate controlled mGBA tests opened and closed the preview three times with 63 occupied sprite slots and then with 64. One free slot was sufficient. Fully occupied sprite slots, exhausted palette space, insufficient contiguous tiles and only one free task all produced details alone. These were synthetic resource limits. A full run on physical hardware and visual review of every loop in motion remain untested.

To repeat the targeted compiled tests from WSL, run

```bash
make -j8 RELEASE=1 check TESTS="Kleen"
make -j8 RELEASE=1 check TESTS="Unique preview"
```

## Quick checks in game

In Pokémon Sprites, compare Ivysaur’s head delay with Venusaur’s. Look at Blastoise’s cannon rim, Charizard’s neck, Dodrio’s three beaks and the outline around Moltres’s bill. Check the two wings on Aerodactyl and Zubat at normal speed. Verify that Electrode rolls without lifting off the ground.

| Action | Expected result |
|---|---|
| Target Machop next to Chikorita, cancel, then attack | Machop resumes its idle after selection and the attack. Chikorita has no custom idle. |
| Consult Unique PC during a run with a vacant unlocked slot | The vacancy fills if an eligible family is available. The next consultation preserves the list. |
| Open Unique PC with an eligible flyer and close it twice | Wings move while text, tint and type icons stay stable. The map resumes normally. |
| Switch between male and female Pikachu in Pokémon Sprites | The tail follows the selected artwork on every pose. L and R take priority. |
| Run a doubles attack in Animation Lab and replay it | Idle pauses during the script and returns on the completed scene. |
| Open Summary during battle, change pages, return and use a move | The portrait idles, both battlers resume and the move takes priority. |
| Switch to a later species or Mega Evolve | The old idle stops without overwriting the new artwork. |

## Extending the roster

Keep ordinary sheets at their original sizes. Supply indexed 64-pixel-wide idle strips containing enough poses for four per view. Keep the base palette order and transparent index zero. For a two-pose front the shared second pose is the peak and the supplemental strip contains the two intermediate poses. For a one-pose front, place the peak first in the supplemental strip so slot 1 remains the peak.

The Makefile finds idle strips one or two directories below `graphics/pokemon/`. Declare the packed artwork in `src/data/mon_idle.h` and add a `BATTLE_IDLE` block to the species entry in its generation header. Each distinct female base needs a matching delta. Leave missing views unset. The build rejects duplicate poses and incorrect sheet lengths.
