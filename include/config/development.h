#ifndef GUARD_CONFIG_DEVELOPMENT_H  /* DEBUG_MENU_ACCESS PARTY_EDITING ANIMATION_LAB_CONTROLS */
#define GUARD_CONFIG_DEVELOPMENT_H

// One build choice for the original debug tools and the two Kleen tools.
// Replace either value with 0 to hide just that tool in the debug launcher.
#include "config/debug.h"
#define DEV_ANIMATION_LAB ROGUE_DEBUG_ACTIVE
#define DEV_PARTY_EDITOR  ROGUE_DEBUG_ACTIVE
#define DEV_MENU_ENABLED (DEV_ANIMATION_LAB || DEV_PARTY_EDITOR)

#endif
