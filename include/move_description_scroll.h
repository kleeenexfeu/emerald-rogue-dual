#ifndef GUARD_MOVE_DESCRIPTION_SCROLL_H
#define GUARD_MOVE_DESCRIPTION_SCROLL_H

// Kleen | Each menu owns its clock and one unmapped line window. Initialise
// lineWindow to WINDOW_NONE. FreeAllWindowBuffers releases it with the menu.
struct MoveDescriptionScroll
{
    const u8 *start;
    const u8 *next;
    u16 wait;
    u8 step;
    u8 lineWindow;
};

const u8 *GetSummaryMoveDescription(u16 move);
void StartMoveDescriptionScroll(struct MoveDescriptionScroll *scroll, u8 window, const u8 *text, bool32 tutor);
void UpdateMoveDescriptionScroll(struct MoveDescriptionScroll *scroll, u8 window, bool32 tutor);

#endif
