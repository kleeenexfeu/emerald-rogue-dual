# Second abilities and Gameplay

[Editing the second ability](#editing-the-second-ability) · [Gameplay and Minor Tweaks](#gameplay-and-minor-tweaks) · [All guides](../README.md#guides)

A Pokémon’s second ability is its **innate**. A gray innate on the Summary screen is locked. Use an **Innate Patch** to unlock it permanently for that Pokémon.

## Editing the second ability

[src/data/rogue/species_innates.h](../src/data/rogue/species_innates.h)

```c
[SPECIES_CHARIZARD] = ABILITY_TURBOBLAZE,
[SPECIES_VOLCARONA] = ABILITY_MEGA_SOL,
```

## Gameplay and Minor Tweaks

In the hub, open **Start → Options → Gameplay**. Press **Right** on that row for **Minor Tweaks**. Both menus are read-only during runs in release builds.

<img src="tweaks.png" width="960" alt="Option menu with Gameplay and Minor Tweaks side by side, followed by both settings pages.">

**Turboblaze sun** and **Teravolt terrain** start **On** in **Minor Tweaks**. Turboblaze lets the user’s moves benefit from sunlight. Teravolt does the same for Electric Terrain, even if the user is airborne. Neither changes the field for anyone else.

Switch either bonus **Off** to keep just that ability’s usual bypass effect. Actual sunlight and Electric Terrain still work under their normal rules. These settings apply to primary abilities and unlocked innates on both teams.

**Play with innate** is **On** by default. Switch it **Off** to use only primary abilities on both teams. Each Pokémon keeps its unlock, so switching it back **On** restores previously unlocked innates.

With innates **Off**, Innate Patches disappear from run shops, pickups and rewards. If you bring one from the hub, trying to use it displays a message and leaves it in your bag.

In Debug, **Off** also pauses the cheat that activates all innates. If you turn innates off after a room has generated an Innate Patch, picking it up gives you an Ability Patch instead.

<img src="summary-innates.png" width="960" alt="Charizard’s Summary with innates on the left and without innates on the right.">
