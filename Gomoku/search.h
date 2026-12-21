#ifndef GOMOKU_SEARCH_H
#define GOMOKU_SEARCH_H

#include "game.h"

/*
 * Choose a move for game->current_color. Depth counts plies, including
 * the chosen move. Use depth 2 to consider one opponent reply.
 * completed_depth receives the last finished iteration (0 if none).
 * Pass NULL when the caller does not need this value.
 * Returns 1 and writes zero-based coordinates on success, otherwise 0.
 */
int ai_choose_move(const Game* game, int depth, int* row, int* col, int* completed_depth);

#endif
