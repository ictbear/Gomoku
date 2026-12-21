#include "evaluate.h"

typedef struct {
    int row;
    int col;
} Square;

typedef struct {
    unsigned long stones;
    int winning_points;
} Four;

static int wins_in_direction(Game* board, Square point, int color,
    int dx, int dy)
{
    board->board[point.row][point.col] = color;
    int length = count_consequtive(board, point.row, point.col, dx, dy);
    board->board[point.row][point.col] = EMPTY;

    return length == 5 || (color == WHITE && length > 5);
}

/* Match a window containing one empty point and otherwise friendly stones. */
static unsigned long match_window(const Game* board, const Square line[],
    int start, int width, int color, int* gap)
{
    unsigned long stones = 0;
    *gap = -1;

    for (int i = start; i < start + width; ++i) {
        int cell = board->board[line[i].row][line[i].col];

        if (cell == color) {
            stones |= 1UL << i;
        }
        else if (cell == EMPTY && *gap == -1) {
            *gap = i;
        }
        else {
            return 0;
        }
    }
    return *gap == -1 ? 0 : stones;
}

static void count_line(Game* board, const Square line[], int length,
    int color, int dx, int dy, PatternCount* counts)
{
    Four fours[BOARD_SIZE];
    int four_count = 0;

    for (int start = 0; start + 4 < length; ++start) {
        int gap;
        unsigned long stones = match_window(board, line, start, 5, color, &gap);
        if (stones == 0 || !wins_in_direction(board, line[gap], color, dx, dy)) {
            continue;
        }

        int index = 0;
        while (index < four_count && fours[index].stones != stones) {
            ++index;
        }
        if (index == four_count) {
            fours[four_count++] = (Four){ stones, 0 };
        }
        ++fours[index].winning_points;
    }

    for (int i = 0; i < four_count; ++i) {
        if (fours[i].winning_points >= 2) {
            ++counts->open_four;
        }
        else {
            ++counts->closed_four;
        }
    }

    unsigned long threes[BOARD_SIZE];
    int three_count = 0;

    for (int left = 0; left + 5 < length; ++left) {
        Square a = line[left];
        Square b = line[left + 5];
        if (board->board[a.row][a.col] != EMPTY ||
            board->board[b.row][b.col] != EMPTY) {
            continue;
        }

        int gap;
        unsigned long stones = match_window(board, line, left + 1, 4, color, &gap);
        if (stones == 0) {
            continue;
        }

        int index = 0;
        while (index < three_count && threes[index] != stones) {
            ++index;
        }
        if (index < three_count) {
            continue;
        }

        Square point = line[gap];
        board->board[point.row][point.col] = color;
        int open_four = wins_in_direction(board, a, color, dx, dy) &&
            wins_in_direction(board, b, color, dx, dy);
        int legal = open_four &&
            (color == WHITE ||
                !game_check_forbidden(board, point.row, point.col, color));
        board->board[point.row][point.col] = EMPTY;

        if (legal) {
            threes[three_count++] = stones;
            ++counts->open_three;
        }
    }
}

PatternCount count_position_patterns(const Game* game, int color)
{
    static const int dx[] = { 1, 0, 1, 1 };
    static const int dy[] = { 0, 1, 1, -1 };
    PatternCount counts = { 0 };
    Game trial = *game;

    for (int d = 0; d < 4; ++d) {
        for (int row = 0; row < BOARD_SIZE; ++row) {
            for (int col = 0; col < BOARD_SIZE; ++col) {
                if (!outside(row - dy[d], col - dx[d])) {
                    continue;
                }

                Square line[BOARD_SIZE];
                int length = 0;
                int r = row;
                int c = col;
                while (!outside(r, c)) {
                    line[length++] = (Square){ r, c };
                    r += dy[d];
                    c += dx[d];
                }
                count_line(&trial, line, length, color, dx[d], dy[d], &counts);
            }
        }
    }

    return counts;
}

static int pattern_score(PatternCount counts)
{
    return 10000 * counts.open_four +
        1000 * counts.closed_four +
        200 * counts.open_three;
}

int evaluate_position(const Game* game, int ai_color)
{
    int opponent = ai_color == BLACK ? WHITE : BLACK;
    return pattern_score(count_position_patterns(game, ai_color)) -
        pattern_score(count_position_patterns(game, opponent));
}
