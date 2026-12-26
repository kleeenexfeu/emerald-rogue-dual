#ifndef GUARD_POKEMON_ICON_H
#define GUARD_POKEMON_ICON_H

extern const struct SpritePalette gMonIconPaletteTable[];

const u8 *GetMonIconTiles(u16 species, u32 personality, u8 gender);
void TryLoadAllMonIconPalettesAtOffset(u16 offset);
u8 GetValidMonIconPalIndex(u16 species);
const u8 *GetMonIconWithShiny(u16 species, u32 personality, u8 gender, bool32 shiny);
u8 CreateMonIconWithShiny(u16 species, void (*callback)(struct Sprite *), s16 x, s16 y, u8 subpriority, u32 personality, u8 gender, bool32 shiny);
const u8 *GetMonIconPtr(u16 speciesId, u32 personality, u8 gender);
const u16 *GetValidMonIconPalettePtr(u16 speciesId);
u16 GetIconSpecies(u16 species, u32 personality);
u16 GetUnownLetterByPersonality(u32 personality);
u16 GetIconSpeciesNoPersonality(u16 speciesId);
const u16* GetValidMonIconPalettePtr(u16 species);
void LoadMonIconPalettes(void);
void LoadMonIconPalette(u16 species);
void FreeMonIconPalettes(void);
u8 CreateMonIconNoPersonality(u16 species, void (*callback)(struct Sprite *), s16 x, s16 y, u8 subpriority);
u8 CreateMissingMonIcon(void (*callback)(struct Sprite *), s16 x, s16 y, u8 subpriority, u16 paletteOffset);
void FreeMonIconPalette(u16 species);
// Kleen | Start owns one grayscale palette for the entire encounter grid.
// A successful load gives the caller one release obligation, even when
// the first icon fails. A failed load gives it none. Each created icon
// owns only its tiles. Destroy those sprites with DestroySprite before
// releasing the tag once. Normal animated party icons use a different
// image layout and require FreeAndDestroyMonIconSprite instead.
bool8 TryLoadEncounterIconPalette(u16 species);  /* FIELD_PALETTE_LIMITS START_MENU_ICONS */
u8 CreateEncounterIcon(u16 species, s16 x, s16 y);  /* FIELD_PALETTE_LIMITS START_MENU_ICONS */
void FreeEncounterIconPalette(void);  /* FIELD_PALETTE_LIMITS START_MENU_ICONS */
void FreeAndDestroyMonIconSprite(struct Sprite *sprite);
u8 CreateMonIcon(u16 species, void (*callback)(struct Sprite *), s16 x, s16 y, u8 subpriority, u32 personality, u8 gender);
u8 UpdateMonIconFrame(struct Sprite *sprite);
void LoadMonIconPalette(u16 species);
void LoadMonIconPaletteGender(u16 species, u8 gender);
void SpriteCB_MonIcon(struct Sprite *sprite);
void SetPartyHPBarSprite(struct Sprite *sprite, u8 animNum);
u8 GetMonIconPaletteIndexFromSpecies(u16 species);
u8 GetMonIconPaletteFromSpecies(u16 species);

#endif // GUARD_POKEMON_ICON_H
