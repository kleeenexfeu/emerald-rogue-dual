#ifndef GUARD_ROGUE_GAME_SHOW_H
#define GUARD_ROGUE_GAME_SHOW_H

// Six physical prizes, including two per completed Voltorb Flip board.
#define GAME_SHOW_PRIZE_COUNT 6

struct RogueGameShow
{
    u16 recentSpecies;
};

struct RogueGameShow* Rogue_GetGameShow(void);
void GameShow_SelectRewardItem(void);
void GameShow_UpdateRewardVisibility(void);

#endif // GUARD_ROGUE_GAME_SHOW_H
