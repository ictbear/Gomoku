#include "evaluate.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum {
    AXES = 4,
    BOARD_CELLS = BOARD_SIZE * BOARD_SIZE,
    LINE_COUNT = 2 * BOARD_SIZE + 2 * (2 * BOARD_SIZE - 9),
    MAX_WINDOWS = BOARD_SIZE - 4
};

typedef enum {
    NONE, SLEEP_TWO, JUMP_TWO, OPEN_TWO, SLEEP_THREE,
    OPEN_THREE, CLOSED_FOUR, OPEN_FOUR
} ShapeKind;

static const int weight[] = { 0, 5, 30, 50, 100, 1000, 10000, 100000 };
enum { TWO_TWO = 80, THREE_TWO = 350, THREE_THREE = 5000,
       FOUR_THREE = 20000, FOUR_FOUR = 60000 };

typedef struct {
    int cells[BOARD_SIZE];
    int length;
    int axis;
} Line;

typedef struct {
    uint16_t pieces;
    uint16_t windows;
    unsigned char color;
    unsigned char kind;
} Shape;

typedef struct {
    Shape shapes[MAX_WINDOWS];
    int count;
    int score[3];
} LineScore;

typedef struct {
    int cell;
    LineScore before[AXES];
} Undo;

struct DoomEval {
    Line lines[LINE_COUNT];
    int line_at[BOARD_CELLS][AXES];
    LineScore scores[LINE_COUNT];
    int total[3];
    int stack_size;
    Undo history[BOARD_CELLS];
};

static const int row_step[] = { 0, 1, 1, 1 };
static const int col_step[] = { 1, 0, 1, -1 };

static int bit_index(unsigned mask)
{
    int index = 0;
    while ((mask & 1u) == 0) {
        ++index;
        mask >>= 1;
    }
    return index;
}

static int read_cell(const Game* game, int cell)
{
    return game->board[cell / BOARD_SIZE][cell % BOARD_SIZE];
}

static void build_lines(DoomEval* state)
{
    int count = 0;
    for (int cell = 0; cell < BOARD_CELLS; ++cell) {
        int row = cell / BOARD_SIZE, col = cell % BOARD_SIZE;
        for (int axis = 0; axis < AXES; ++axis) {
            int dr = row_step[axis], dc = col_step[axis];
            if (!outside(row - dr, col - dc) || outside(row + 4 * dr, col + 4 * dc))
                continue;
            Line* line = &state->lines[count];
            line->axis = axis;
            line->length = 0;
            for (int step = 0; !outside(row + step * dr, col + step * dc); ++step) {
                int point = cell + step * (dr * BOARD_SIZE + dc);
                line->cells[line->length++] = point;
                state->line_at[point][axis] = count + 1;
            }
            ++count;
        }
    }
}

static ShapeKind classify(unsigned pieces, unsigned windows)
{
    int size = 0;
    for (unsigned remaining = pieces; remaining; remaining &= remaining - 1) ++size;
    int open = (windows & (windows >> 1)) != 0;
    if (size == 4) return open ? OPEN_FOUR : CLOSED_FOUR;
    if (size == 3) return open ? OPEN_THREE : SLEEP_THREE;
    if (!open) return SLEEP_TWO;
    return (pieces & (pieces >> 1)) ? OPEN_TWO : JUMP_TWO;
}

static void scan_line(const Game* game, const Line* line, LineScore* result)
{
    unsigned occupied[3] = {0};
    memset(result, 0, sizeof *result);
    for (int pos = 0; pos < line->length; ++pos)
        occupied[read_cell(game, line->cells[pos])] |= 1u << pos;

    for (int start = 0; start + 5 <= line->length; ++start) {
        unsigned window = 31u << start;
        unsigned black = occupied[BLACK] & window;
        unsigned white = occupied[WHITE] & window;
        if (black && white) continue;
        unsigned pieces = black | white;
        if (!(pieces & (pieces - 1)) || pieces == window) continue;
        if (black && (occupied[BLACK] & ((window << 1 | window >> 1) & ~window)))
            continue;
        int index = 0;
        while (index < result->count && result->shapes[index].pieces != pieces) ++index;
        Shape* shape = &result->shapes[index];
        if (index == result->count) {
            ++result->count;
            shape->pieces = (uint16_t)pieces;
            shape->color = black ? BLACK : WHITE;
        }
        shape->windows |= (uint16_t)(1u << start);
    }

    for (int index = 0; index < result->count; ++index) {
        Shape* shape = &result->shapes[index];
        int subset = 0;
        for (int other = 0; other < result->count; ++other) {
            if (index != other && !(shape->pieces & ~result->shapes[other].pieces)) {
                subset = 1;
                break;
            }
        }
        if (subset) continue;
        shape->kind = (unsigned char)classify(shape->pieces, shape->windows);
        result->score[shape->color] += weight[shape->kind];
    }
}

static void replace_line(DoomEval* state, int index, const LineScore* replacement)
{
    LineScore* old = &state->scores[index];
    for (int color = BLACK; color <= WHITE; ++color)
        state->total[color] += replacement->score[color] - old->score[color];
    *old = *replacement;
}

DoomEval* doom_create(const Game* game)
{
    DoomEval* state = calloc(1, sizeof *state);
    if (!state) return NULL;
    build_lines(state);
    for (int index = 0; index < LINE_COUNT; ++index) {
        LineScore score;
        scan_line(game, &state->lines[index], &score);
        replace_line(state, index, &score);
    }
    return state;
}

void doom_destroy(DoomEval* state)
{
    free(state);
}

void doom_push(DoomEval* state, const Game* child)
{
    Undo* undo = &state->history[state->stack_size++];
    undo->cell = child->last_row * BOARD_SIZE + child->last_col;
    for (int axis = 0; axis < AXES; ++axis) {
        int index = state->line_at[undo->cell][axis] - 1;
        if (index < 0) continue;
        undo->before[axis] = state->scores[index];
        LineScore score;
        scan_line(child, &state->lines[index], &score);
        replace_line(state, index, &score);
    }
}

void doom_pop(DoomEval* state)
{
    const Undo* undo = &state->history[--state->stack_size];
    for (int axis = 0; axis < AXES; ++axis) {
        int index = state->line_at[undo->cell][axis] - 1;
        if (index >= 0) replace_line(state, index, &undo->before[axis]);
    }
}

static int possible_forbidden(const Game* game, int row, int col)
{
    int active_axes = 0;
    for (int axis = 0; axis < AXES; ++axis) {
        int neighbors = 0;
        for (int sign = -1; sign <= 1; sign += 2) {
            int dr = sign * row_step[axis], dc = sign * col_step[axis];
            for (int step = 1; step <= 4; ++step) {
                int next_row = row + step * dr, next_col = col + step * dc;
                if ((unsigned)next_row >= BOARD_SIZE || (unsigned)next_col >= BOARD_SIZE) break;
                int stone = game->board[next_row][next_col];
                if (stone == WHITE) break;
                if (stone == BLACK) ++neighbors;
            }
        }
        if (neighbors >= 4 || (neighbors >= 2 && ++active_axes >= 2)) return 1;
    }
    return 0;
}

static int legal_path(Game* trial, const Line* line, unsigned gaps, int steps)
{
    for (unsigned options = gaps; options; options &= options - 1) {
        int pos = bit_index(options);
        int cell = line->cells[pos];
        int row = cell / BOARD_SIZE, col = cell % BOARD_SIZE;
        if (possible_forbidden(trial, row, col) &&
            game_check_forbidden(trial, row, col, BLACK)) continue;
        if (steps == 1) return 1;
        trial->board[row][col] = BLACK;
        int legal = legal_path(trial, line, gaps ^ (1u << pos), steps - 1);
        trial->board[row][col] = EMPTY;
        if (legal) return 1;
    }
    return 0;
}

static ShapeKind legal_kind(Game* trial, const Line* line, const Shape* shape)
{
    ShapeKind kind = (ShapeKind)shape->kind;
    if (shape->color == WHITE || kind >= CLOSED_FOUR || kind == NONE) return kind;
    int steps = kind >= SLEEP_THREE ? 1 : 2;
    unsigned pairs = shape->windows & (shape->windows >> 1);
    for (; pairs; pairs &= pairs - 1) {
        unsigned middle = 15u << (bit_index(pairs) + 1);
        if (legal_path(trial, line, middle & ~shape->pieces, steps)) return kind;
    }
    for (unsigned starts = shape->windows; starts; starts &= starts - 1) {
        unsigned window = 31u << bit_index(starts);
        if (legal_path(trial, line, window & ~shape->pieces, steps))
            return steps == 1 ? SLEEP_THREE : SLEEP_TWO;
    }
    return NONE;
}

typedef struct {
    unsigned char twos[BOARD_CELLS];
    unsigned char threes[BOARD_CELLS];
    unsigned char fours[BOARD_CELLS];
    int first_win;
    int bonus;
} Combinations;

static void record_shape(Combinations* combo, const Line* line, const Shape* shape,
                         ShapeKind kind)
{
    if (kind == NONE || kind == SLEEP_TWO || kind == SLEEP_THREE) return;
    if (kind == CLOSED_FOUR) {
        unsigned window = 31u << bit_index(shape->windows);
        int point = line->cells[bit_index(window & ~shape->pieces)] + 1;
        if (combo->first_win && combo->first_win != point) combo->bonus = FOUR_FOUR;
        combo->first_win = point;
    }
    unsigned char axis = (unsigned char)(1u << line->axis);
    for (unsigned mask = shape->pieces; mask; mask &= mask - 1) {
        int cell = line->cells[bit_index(mask)];
        int two = combo->twos[cell] & ~axis;
        int three = combo->threes[cell] & ~axis;
        int four = combo->fours[cell] & ~axis;
        int bonus = 0;
        if (kind >= CLOSED_FOUR) {
            if (three) bonus = FOUR_THREE;
            combo->fours[cell] |= axis;
        } else if (kind == OPEN_THREE) {
            bonus = four ? FOUR_THREE : three ? THREE_THREE : two ? THREE_TWO : 0;
            combo->threes[cell] |= axis;
        } else {
            bonus = three ? THREE_TWO : two ? TWO_TWO : 0;
            combo->twos[cell] |= axis;
        }
        if (bonus > combo->bonus) combo->bonus = bonus;
    }
}

int doom_score(const DoomEval* state, const Game* game, int ai_color)
{
    Game trial = *game;
    Combinations combos[3] = {0};
    int score[3] = { 0, state->total[BLACK], state->total[WHITE] };
    for (int index = 0; index < LINE_COUNT; ++index) {
        const Line* line = &state->lines[index];
        const LineScore* cached = &state->scores[index];
        for (int item = 0; item < cached->count; ++item) {
            const Shape* shape = &cached->shapes[item];
            ShapeKind kind = legal_kind(&trial, line, shape);
            int color = shape->color;
            score[color] += weight[kind] - weight[shape->kind];
            record_shape(&combos[color], line, shape, kind);
        }
    }
    int black = score[BLACK] + combos[BLACK].bonus;
    int white = score[WHITE] + combos[WHITE].bonus;
    return ai_color == BLACK ? black - white : white - black;
}
