# Pokémon Emerald Rogue · Kleen

Choose your route to the Champion in this fan-made version of [Pokabbie’s Pokémon Emerald Rogue](https://github.com/Pokabbie/pokeemerald-rogue) for Game Boy Advance.

<p>
  <img src="docs/battler-idle/Double-Battle.gif" width="49%" alt="Venomoth and Yanma face Volcarona and Genesect between turns.">
  <img src="docs/battler-idle/Innates.gif" width="49%" alt="Summary shows Charizard’s unlocked Turboblaze and Volcarona’s locked Mega Sol.">
</p>

## Kleen highlights

- **Animated sprites.** Many Pokémon move between turns, on the Summary screen and in PC storage.
- **Two abilities at once.** A gray second ability is a locked [innate](docs/DOUBLE_ABILITIES.md). Use an **Innate Patch** to unlock it permanently for that Pokémon.

| Quick Heal from the Start menu | Cut and Rock Smash on the move |
| --- | --- |
| <img src="docs/showcase/Quick-Heal.gif" width="460" alt="Quick Heal previews nine items before restoring the team’s HP and PP."> | <img src="docs/showcase/Field-Moves.gif" width="460" alt="The player runs right through a falling tree and a crumbling rock."> |
| Press **Left** on **Quick Heal** to choose HP, PP or both. Review the item cost before healing the team. | Hold a direction to run through as soon as the obstacle starts breaking. [Watch the video](docs/showcase/Field-Moves.mp4) |
| **Four choices for Rayquaza** | **Turboblaze and Teravolt** |
| <img src="docs/showcase/Rayquaza.gif" width="460" alt="Rayquaza previews Supersonic Skystrike and Max Airstream, then Mega Evolves."> | <img src="docs/showcase/Minor-Tweaks.gif" width="460" alt="The Minor Tweaks menu shows separate switches for Turboblaze sun and Teravolt terrain."> |
| Press **Start** in **Fight** to choose a Z-Move, Dynamax, Terastallization or Mega Evolution. Use **Left** and **Right** to browse, then **A** to select. | In [Minor Tweaks](docs/DOUBLE_ABILITIES.md#gameplay-and-minor-tweaks), switch off either ability’s extra sunlight or Electric Terrain effect. Both still bypass opposing abilities. |
| **One ability per Pokémon** | **Custom traits in the party menu** |
| <img src="docs/showcase/Innate-Setting.gif" width="460" alt="Charizard’s Summary shows Blaze and Turboblaze. Turning off Play with innate leaves only Blaze."> | <img src="docs/showcase/Custom-Traits.gif" width="460" alt="Charizard switches from Punk Rock and Pixilate back to Blaze and Turboblaze."> |
| In the hub, turn off **Options → Gameplay → Play with innate** for both teams. Your Pokémon keep their unlocks. | Choose **Ability** or **Innate** to switch one Pokémon between a custom trait and its usual one. You can change each slot independently. |

<details>
<summary>How to get all four choices on Rayquaza</summary>

Teach Rayquaza **Dragon Ascent** and give it **Flyinium Z**. Carry the Mega Ring, Z-Power Ring, Dynamax Band and a charged Tera Orb.

In **Gameplay**, turn on **All Gimmicks** and **Flexible Gimmick Items**. Set **Gimmick Battles** to **All** for wild encounters like this one. Once Rayquaza uses a gimmick, it can’t use another in the same battle.

</details>

## Guides

| Guide | Jump to |
| --- | --- |
| [New features and improvements](docs/New-Features-and-Improvements.md) | [Shortcuts](docs/New-Features-and-Improvements.md#shortcuts) · [Unique PC](docs/New-Features-and-Improvements.md#unique-pc-and-storage) · [Battles](docs/New-Features-and-Improvements.md#battles) · [New forms](docs/New-Features-and-Improvements.md#new-forms) · [Fixes](docs/New-Features-and-Improvements.md#fixes) |
| [Second abilities and Gameplay](docs/DOUBLE_ABILITIES.md) | [Edit an innate](docs/DOUBLE_ABILITIES.md#editing-the-second-ability) · [Gameplay and Minor Tweaks](docs/DOUBLE_ABILITIES.md#gameplay-and-minor-tweaks) |
| [Debug tools](docs/Development.md) | [Party Editor](docs/Development.md#party-editor) · [What carries over](docs/Development.md#keeping-custom-changes-after-a-run) · [Animation Lab](docs/Development.md#animation-lab) |
| [Where to find the code](docs/Where-to-Find-Code.md) | [Species and forms](docs/Where-to-Find-Code.md#species-and-forms) · [Battles](docs/Where-to-Find-Code.md#battles) · [Menus and saves](docs/Where-to-Find-Code.md#menus-and-saves) · [Graphics](docs/Where-to-Find-Code.md#graphics) |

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
