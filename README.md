# Pokémon Emerald Rogue · Kleen

Choose your route to the Champion in this fan-made version of [Pokabbie’s Pokémon Emerald Rogue](https://github.com/Pokabbie/pokeemerald-rogue) for Game Boy Advance. Play with [one or two abilities](docs/DOUBLE_ABILITIES.md#gameplay-and-minor-tweaks) per Pokémon. Many Pokémon also have animated sprites between turns.

<p>
  <img src="docs/battler-idle/Double-Battle.gif" width="49%" alt="Venomoth and Yanma face Volcarona and Genesect between turns.">
  <img src="docs/battler-idle/Innates.gif" width="49%" alt="Summary shows Charizard’s unlocked Turboblaze and Volcarona’s locked Mega Sol.">
</p>

## Guides

| Guide | Jump to |
| --- | --- |
| [New features and improvements](docs/New-Features-and-Improvements.md) | [Shortcuts](docs/New-Features-and-Improvements.md#shortcuts) · [Unique PC](docs/New-Features-and-Improvements.md#unique-pc-and-storage) · [Battles](docs/New-Features-and-Improvements.md#battles) · [New forms](docs/New-Features-and-Improvements.md#new-forms) · [Fixes](docs/New-Features-and-Improvements.md#fixes) |
| [Second abilities and Gameplay](docs/DOUBLE_ABILITIES.md) | [Edit an innate](docs/DOUBLE_ABILITIES.md#editing-the-second-ability) · [Gameplay and Minor Tweaks](docs/DOUBLE_ABILITIES.md#gameplay-and-minor-tweaks) |
| [Debug tools](docs/Development.md) | [Party Editor](docs/Development.md#party-editor) · [What carries over](docs/Development.md#keeping-custom-changes-after-a-run) · [Animation Lab](docs/Development.md#animation-lab) |
| [Where to find the code](docs/Where-to-Find-Code.md) | [Species and forms](docs/Where-to-Find-Code.md#species-and-forms) · [Battles](docs/Where-to-Find-Code.md#battles) · [Menus and saves](docs/Where-to-Find-Code.md#menus-and-saves) · [Graphics](docs/Where-to-Find-Code.md#graphics) |

<details>
<summary>Compare Summary with and without innates</summary>

<img src="docs/summary-innates.png" width="960" alt="The same Charizard with Blaze and Turboblaze on the left and only Blaze on the right.">

</details>

## Double battles

Spread moves hit all targets together. Pokémon with the same result share a message. Intimidate lowers both foes’ Attack before either can react.

<details>
<summary>Watch eight double battles</summary>

These scripted battles use handpicked abilities and items. Some clips force a secondary effect to show how it works.

| Earthquake · mixed effectiveness | Earthquake · three knockouts |
| --- | --- |
| ![Two targets share a weakness message and one resists](docs/doubles/Earthquake.gif) | ![Moxie raises Attack by three stages](docs/doubles/Triple-KO.gif) |
| **Brutal Swing · contact damage** | **Bulldoze · four transformations** |
| ![Absol survives two retaliation abilities and two Rocky Helmets](docs/doubles/Brutal-Swing.gif) | ![Mega Swampert hits Tera Leafeon, Ultra Necrozma and Gigantamax Cinderace](docs/doubles/Bulldoze.gif) |
| **Parabolic Charge · Liquid Ooze** | **Matcha Gotcha · two burns** |
| ![Heliolisk loses HP to Swalot and recovers HP from Blastoise and Lapras](docs/doubles/Parabolic-Charge.gif) | ![Sinistcha burns both foes and pays for Life Orb once](docs/doubles/Matcha-Gotcha.gif) |
| **Roar of Time · turn order** | **Mind Blown · Toxic Chain** |
| ![Dialga delays both foes so Metagross can use Swords Dance first](docs/doubles/Roar-of-Time.gif) | ![Mind Blown hits three targets and Toxic Chain badly poisons each one](docs/doubles/Mind-Blown.gif) |

</details>

## Credits

Pokabbie created Emerald Rogue using [pret’s Pokémon Emerald decompilation](https://github.com/pret/pokeemerald) and [ROM Hacking Hideout’s pokeemerald-expansion](https://github.com/rh-hideout/pokeemerald-expansion). This fork draws on [bassforte123’s traits system](https://github.com/bassforte123/pokeemerald-complete/tree/9914f65c5d5211e0842a08b955763c1d30189d88), [Mega artwork from expansion-dev](https://github.com/Pokabbie/pokeemerald-rogue/tree/853b671b39d9ef371e97c8de0c954a6e6ec10a60), [Pokémon Showdown](https://github.com/smogon/pokemon-showdown) and [Jengolus’s RAManimator](graphics/pokemon/RAManimator-LICENSE.txt).

[In-game credits](src/data/credits.h) · [Expansion contributors](https://github.com/rh-hideout/pokeemerald-expansion/wiki/Credits) · [Upstream release notes](https://github.com/rh-hideout/pokeemerald-expansion/releases)
