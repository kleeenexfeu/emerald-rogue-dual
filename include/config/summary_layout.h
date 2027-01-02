#ifndef GUARD_CONFIG_SUMMARY_LAYOUT_H
#define GUARD_CONFIG_SUMMARY_LAYOUT_H

// Kleen Studio | Tools > Summary editor. Tile counts are 8-pixel units.
// The controls move fields inside the existing panels, leaving the game’s
// palette slots, button prompts, selector grid and Pokémon data intact.
#define SUMMARY_SKILLS_LEFT_TILES 11
#define SUMMARY_SKILLS_VALUE_PAD 3
#define SUMMARY_SKILLS_BADGE_X 3
#define SUMMARY_SKILLS_ITEM_TILES 11

// 0 = normal with automatic narrow fallback, 1 = narrow, 2 = normal.
// Only descriptions which exceed the three lines use a timed second page.
#define SUMMARY_MOVES_TEXT_PAD 5
#define SUMMARY_MOVES_FONT 0
#define SUMMARY_MOVES_CENTER 0
#define SUMMARY_MOVES_ICON_RIGHT 0
#define SUMMARY_MOVES_ACCURACY_FIRST 0
// Kleen Studio updates this mask when a 240x160 layer gains or loses its
// last painted pixel. Bits 0..5 select Info, single ability, Egg, Skills,
// Moves and Move details respectively. Omit unused artwork from the ROM.
#define SUMMARY_PAINTED_PAGES 0

#if SUMMARY_SKILLS_LEFT_TILES < 11 || SUMMARY_SKILLS_LEFT_TILES > 12 || SUMMARY_SKILLS_VALUE_PAD < 2 || SUMMARY_SKILLS_VALUE_PAD > 4 || SUMMARY_SKILLS_BADGE_X < 1 || SUMMARY_SKILLS_BADGE_X > 3 || SUMMARY_SKILLS_ITEM_TILES < 10 || SUMMARY_SKILLS_ITEM_TILES > 12
#error "Skills settings exceed the Summary grid."
#endif
#if SUMMARY_MOVES_TEXT_PAD < 3 || SUMMARY_MOVES_TEXT_PAD > 10 || SUMMARY_MOVES_FONT < 0 || SUMMARY_MOVES_FONT > 2 || SUMMARY_MOVES_CENTER < 0 || SUMMARY_MOVES_CENTER > 1 || SUMMARY_MOVES_ICON_RIGHT < 0 || SUMMARY_MOVES_ICON_RIGHT > 1 || SUMMARY_MOVES_ACCURACY_FIRST < 0 || SUMMARY_MOVES_ACCURACY_FIRST > 1
#error "Move settings exceed the Summary grid."
#endif
#endif
