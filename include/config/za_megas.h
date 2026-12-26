#ifndef GUARD_CONFIG_ZA_MEGAS_H  /* PREVIEW_ONLY_MEGAS MEGA_ROSTER */
#define GUARD_CONFIG_ZA_MEGAS_H

#include "constants/items.h"
#include "constants/species.h"

// Set to 1 only for preview builds while the dedicated sprites are missing.
// Both builds use identical item, species and quest IDs.
#define KLEEN_PREVIEW_MEGAS 0

static inline bool8 IsDeferredMegaStone(u16 item)  /* PREVIEW_ONLY_MEGAS MEGA_ROSTER */
{
#if defined(ROGUE_EXPANSION) && !KLEEN_PREVIEW_MEGAS
    switch (item)
    {
    case ITEM_ZYGARDITE:
    case ITEM_HEATRANITE:
    case ITEM_DARKRANITE:
    case ITEM_ZERAORITE:
    case ITEM_ABSOLITE_Z:
    case ITEM_GARCHOMPITE_Z:
    case ITEM_LUCARIONITE_Z:
    case ITEM_GOLISOPITE:
    case ITEM_MAGEARNITE:
    case ITEM_BAXCALIBRITE:
    case ITEM_TATSUGIRINITE:
        return TRUE;
    }
#endif
    return FALSE;
}

// Check the target directly. Some entries in a Dex family (Zygarde,
// Magearna, Tatsugiri) are reached through a different base form.
static inline bool8 IsDeferredMegaForm(u16 species)  /* PREVIEW_ONLY_MEGAS MEGA_ROSTER */
{
#if defined(ROGUE_EXPANSION) && !KLEEN_PREVIEW_MEGAS
    switch (species)
    {
    case SPECIES_ZYGARDE_MEGA:  /* NIHIL_LIGHT_REPLACEMENT */
    case SPECIES_HEATRAN_MEGA:
    case SPECIES_DARKRAI_MEGA:
    case SPECIES_ZERAORA_MEGA:
    case SPECIES_ABSOL_MEGA_Z:
    case SPECIES_GARCHOMP_MEGA_Z:
    case SPECIES_LUCARIO_MEGA_Z:
    case SPECIES_GOLISOPOD_MEGA:
    case SPECIES_MAGEARNA_MEGA:
    case SPECIES_MAGEARNA_ORIGINAL_COLOR_MEGA:
    case SPECIES_BAXCALIBUR_MEGA:
    case SPECIES_TATSUGIRI_CURLY_MEGA:
    case SPECIES_TATSUGIRI_DROOPY_MEGA:
    case SPECIES_TATSUGIRI_STRETCHY_MEGA:
        return TRUE;
    }
#endif
    return FALSE;
}

#endif
