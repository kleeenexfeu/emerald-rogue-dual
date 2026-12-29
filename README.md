# Pokémon Emerald Rogue

This is a fan-made version of [Pokabbie’s Pokémon Emerald Rogue](https://github.com/Pokabbie/pokeemerald-rogue) for the Game Boy Advance. It turns Pokémon Emerald into a series of adventures where you choose your own route to becoming Champion.

## What’s different in this version?

Pokémon can use **two abilities at once**. The second ability, called an **innate**, appears on the Summary screen. Use an Innate Patch to unlock it permanently for that Pokémon.

Many Pokémon have **animated battle sprites** that move between turns. There are also a few quality-of-life improvements and optional tweaks.

<p>
  <img src="docs/battler-idle/Double-Battle.gif" width="49%" alt="Venomoth and Yanma facing Volcarona and Genesect between turns in a double battle">
  <img src="docs/battler-idle/Innates.gif" width="49%" alt="Charizard’s Summary shows Turboblaze unlocked. After three seconds, the screen switches to Volcarona with Mega Sol locked.">
</p>

## Double battles

Spread moves start every affected HP bar on the same frame. Matching results share a message. Intimidate, Snarl and Breaking Swipe also show matching stat drops together, before either opponent can react.

These eight clips come from scripted battles in the GBA test ROM. The tests assign specific items, abilities and innates to make unusual interactions easy to see. A few messages stay on screen a little longer in the recordings.

| Earthquake · mixed effectiveness | Earthquake · three knockouts |
| --- | --- |
| ![Earthquake hits Pikachu, Charmander and Chikorita together](docs/doubles/Earthquake.gif) | ![Abra, Wynaut and Kadabra faint together after Earthquake](docs/doubles/Triple-KO.gif) |
| Pikachu and Charmander share one super-effective message. Chikorita gets a separate message for resisting the hit. | Moxie gives Wobbuffet three Attack stages at once. Shell Bell restores 4 HP for the 32 HP the three targets actually lost. |

| Brutal Swing · two knockouts | Bulldoze · four transformations |
| --- | --- |
| ![Absol survives two retaliation abilities and two Rocky Helmets](docs/doubles/Brutal-Swing.gif) | ![Mega Swampert hits Tera Leafeon, Ultra Necrozma and Gigantamax Cinderace with Bulldoze](docs/doubles/Bulldoze.gif) |
| Innards Out, Aftermath and two Rocky Helmets leave Absol at 64 HP. Beast Boost and Grim Neigh each count both KOs. Its partner Metagross activates Stamina, Justified and Weakness Policy. | Bulldoze lowers three Pokémon’s Speed. Leafeon’s Eject Button brings in Gyarados, whose Intimidate cuts both opponents’ Attack together. |

| Parabolic Charge · Liquid Ooze | Matcha Gotcha · two burns |
| --- | --- |
| ![Heliolisk loses HP to Swalot and recovers HP from Blastoise and Lapras](docs/doubles/Parabolic-Charge.gif) | ![Sinistcha drains and burns Milotic and Feraligatr, then pays for Life Orb once](docs/doubles/Matcha-Gotcha.gif) |
| Big Root increases each share. Swalot’s Liquid Ooze turns the first share into damage. Heliolisk then heals from both foes, who trigger Stamina and Cell Battery. | The test forces both independent burn rolls to succeed. Milotic eats its Rawst Berry, Feraligatr activates Berserk and Sinistcha pays the Life Orb cost once. |

| Roar of Time · turn order | Mind Blown · Toxic Chain |
| --- | --- |
| ![Dialga postpones both foes so Metagross can use Swords Dance first](docs/doubles/Roar-of-Time.gif) | ![Mind Blown damages all three targets and Toxic Chain badly poisons each one](docs/doubles/Mind-Blown.gif) |
| Dialga hits Clefable through its Fairy immunity. Dragonite activates Weakness Policy. With both foes delayed, the slower Metagross gets to act before either of them. | Wobbuffet pays 201 of its 401 HP. The test forces all three Toxic Chain rolls to succeed. Wynaut and Grumpig cure themselves with berries. Abra takes poison damage. |

See [how spread moves resolve](docs/doubles/README.md) for the order of effects and the regression cases. To run the checks, use `make -j8 RELEASE=0 check TESTS='Kleen spread'` from the directory containing `Makefile`.

## Documentation

Start with the [Kleen overview](docs/Kleen-Overview.md) for controls and gameplay changes. The [docs folder](docs/) also includes a [mechanics reference](docs/Kleen-Reference.md) and guides to innates, battle animations and testing.

## Credits

Pokabbie created Emerald Rogue. The game builds on [pret’s Pokémon Emerald decompilation](https://github.com/pret/pokeemerald) and [ROM Hacking Hideout’s pokeemerald-expansion](https://github.com/rh-hideout/pokeemerald-expansion). Battle animations include artwork adapted from Jengolus’s RAManimator.

See the [in-game credits](src/data/credits.h), [expansion contributors](https://github.com/rh-hideout/pokeemerald-expansion/wiki/Credits) and [sprite credits and license](graphics/pokemon/RAManimator-LICENSE.txt).
