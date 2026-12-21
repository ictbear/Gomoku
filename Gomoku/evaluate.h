#ifndef POSITION_EVAL_H
#define POSITION_EVAL_H

#include "game.h"

typedef struct {
    int open_four;
    int closed_four;
    int open_three;
} PatternCount;

/* color and ai_color must be BLACK or WHITE. */
PatternCount count_position_patterns(const Game* game, int color);

/* Evaluate a nonterminal position from ai_color's perspective. */
int evaluate_position(const Game* game, int ai_color);

typedef struct DoomEval DoomEval;
DoomEval* doom_create(const Game* game);
void doom_destroy(DoomEval* state);
void doom_push(DoomEval* state, const Game* child);
void doom_pop(DoomEval* state);
int doom_score(const DoomEval* state, const Game* game, int ai_color);

#endif

