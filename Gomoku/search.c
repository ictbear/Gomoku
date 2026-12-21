#include "search.h"
#include "evaluate.h"

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

/* 搜索入口是文件末尾的 ai_choose_move。每次选点共用一个截止时间，
 * 逐层加深时不会重新计时。编译时可覆盖默认的 14 秒预算。 */
#ifndef SEARCH_BUDGET_MS
#define SEARCH_BUDGET_MS 14000
#endif

#ifndef USE_TT
#define USE_TT 0
#endif

#ifndef USE_DOOM
#define USE_DOOM 1
#endif

/* 超时值只用于通知上层中止，本身不参与局面评分。 */
/* This value is outside the range of every completed search score. */
#define SEARCH_TIMEOUT INT_MAX

enum { WIN_SCORE = 100000000 };

static int other_color(int color)
{
    return color == BLACK ? WHITE : BLACK;
}

/* 只检查经过最后一手的四条线。初始空盘没有有效的最后落点。 */
static int last_move_winner(const Game* game)
{
    static const int dx[] = { 1, 0, 1, 1 };
    static const int dy[] = { 0, 1, 1, -1 };
    int row = game->last_row;
    int col = game->last_col;

    if (outside(row, col)) {
        return EMPTY;
    }

    int color = game->board[row][col];
    if (color == EMPTY) {
        return EMPTY;
    }

    /* 黑棋必须恰好五连；白棋五连或长连都算赢。 */
    for (int direction = 0; direction < 4; ++direction) {
        int length = count_consequtive(game, row, col, dx[direction], dy[direction]);
        if (length == 5 || (color == WHITE && length > 5)) {
            return color;
        }
    }
    return EMPTY;
}

/* 调用者保证坐标在棋盘内。返回 1 时，child 是落子并换手后的局面。 */
/* The callers enumerate only coordinates inside the board. */
static int build_child(const Game* game, int row, int col, Game* child)
{
    const int center = BOARD_SIZE / 2;
    int color = game->current_color;

    if (game->board[row][col] != EMPTY ||
        (game->move_count == 0 && (row != center || col != center))) {
        return 0;
    }

    /* 在副本上检查黑棋禁手并试走，搜索下一条分支时无需撤销落子。 */
    *child = *game;
    if (color == BLACK && game_check_forbidden(child, row, col, color)) {
        return 0;
    }

    return game_play_move(child, row, col);
}

/* 分数始终从 AI 的角度计算。ply 是从根局面走到这里的手数：
 * 同样能赢时优先早赢，同样会输时尽量晚输。 */
static int result_score(int winner, int ai_color, int ply)
{
    return winner == ai_color ? WIN_SCORE - ply : -WIN_SCORE + ply;
}

typedef struct {
    int row;
    int col;
} Move;


enum { CELLS = BOARD_SIZE * BOARD_SIZE };

#if USE_TT
/* 置换表缓存不同落子顺序到达的相同局面。bound 标记 score 是
 * 精确值（EXACT）、下界（LOWER）还是上界（UPPER）；0 表示空槽。 */
enum { TT_SIZE = 1 << 16 };
enum { EXACT = 1, LOWER, UPPER };
typedef struct {
    uint64_t key;
    int score, depth, bound;
    Move best;
} Entry;

/* 同一次选点的各轮搜索共享此表。换回合后，评分视角或根节点距离可能改变，须清表。 */
/* The console game searches one turn at a time. Entries are cleared each turn
   so the score perspective and mate distance are always relative to this root. */
static Entry table[TT_SIZE];
static uint64_t stones[CELLS][2];
static const uint64_t side_key = UINT64_C(0x26a5b61ec217e985);

/* 固定种子生成 Zobrist 哈希键：每个交叉点分别对应一枚黑子键和一枚白子键。 */
static void init_keys(void)
{
    static int ready;
    if (ready) return;
    uint64_t s = UINT64_C(0x18e8fd89249eec2b);
    for (int i = 0; i < CELLS; ++i) {
        for (int c = 0; c < 2; ++c) {
            s ^= s >> 12;
            s ^= s << 25;
            s ^= s >> 27;
            stones[i][c] = s * UINT64_C(2685821657736338717);
        }
    }
    ready = 1;
}

/* 把盘面上的棋子键逐一异或；白方行棋时再异或 side_key，区分轮到谁走。 */
static uint64_t board_key(const Game* g)
{
    uint64_t key = g->current_color == WHITE ? side_key : 0;
    for (int r = 0; r < BOARD_SIZE; ++r)
        for (int c = 0; c < BOARD_SIZE; ++c)
            if (g->board[r][c] != EMPTY)
                key ^= stones[r * BOARD_SIZE + c][g->board[r][c] == WHITE];
    return key;
}
#endif

typedef enum { MOVE_NORMAL, MOVE_BLOCK, MOVE_WIN } MoveKind;

typedef struct {
    Move move;
    MoveKind kind;
    int priority;
} Candidate;

static int inside(int r, int c)
{
    return (unsigned)r < BOARD_SIZE && (unsigned)c < BOARD_SIZE;
}

/* 只估算空点的进攻和防守价值以安排搜索顺序，实际落子是否合法由 build_child 检查。 */
static Candidate rank_move(const Game* g, int r, int c, Move preferred)
{
    static const int dr[4] = { 0, 1, 1, 1 };
    static const int dc[4] = { 1, 0, 1, -1 };
    int wins[3] = { 0 }, shape[3] = { 0 };
    for (int d = 0; d < 4; ++d) {
        /* 每条线分别向两端扫描，只累计紧邻空点的连续棋子，按颜色合并两端长度。 */
        int length[3] = { 0 };
        for (int sign = -1; sign <= 1; sign += 2) {
            int vr = sign * dr[d], vc = sign * dc[d];
            int y = r + vr, x = c + vc;
            if (!inside(y, x) || g->board[y][x] == EMPTY) continue;
            int color = g->board[y][x];
            do {
                ++length[color];
                y += vr;
                x += vc;
            } while (inside(y, x) && g->board[y][x] == color);
        }
        for (int color = BLACK; color <= WHITE; ++color) {
            /* n 不含待落的这一子。例如「黑黑 · 黑黑」中间补一子，n 为 4，正好连五。 */
            int n = length[color];
            if (n == 4 || (color == WHITE && n > 4)) wins[color] = 1;
            if (n == 3) shape[color] += 100;
            if (n == 2) shape[color] += 10;
            if (n == 1) shape[color] += 1;
        }
    }
    int me = g->current_color, them = other_color(me);
    /* 自己能赢就先赢，其次堵住对手的胜点。普通棋形分和缓存着法的加分只在同类内比较。 */
    MoveKind kind = wins[me] ? MOVE_WIN : wins[them] ? MOVE_BLOCK : MOVE_NORMAL;
    int priority = (r == preferred.row && c == preferred.col) * 1000
        + shape[me] + shape[them];
    return (Candidate){ { r, c }, kind, priority };
}

/* 先按着法类型和优先级降序排列；完全同分时按行、列升序，固定试走顺序。 */
static int compare_moves(const void* a, const void* b)
{
    const Candidate* x = a;
    const Candidate* y = b;
    if (x->kind != y->kind) return y->kind > x->kind ? 1 : -1;
    if (x->priority != y->priority) return y->priority - x->priority;
    if (x->move.row != y->move.row) return x->move.row - y->move.row;
    return x->move.col - y->move.col;
}

/* 先搜已有棋子周围两格内的空点；附近没有合法着法时，调用方才改搜全盘。 */
/* Normally search only empty points within two squares of any stone.
   The full-board pass is used only if every nearby move is unavailable. */
static int order_moves(const Game* g, Move preferred, int full, Candidate out[])
{
    if (g->move_count == 0) {
        out[0] = (Candidate){ { BOARD_SIZE / 2, BOARD_SIZE / 2 }, MOVE_NORMAL, 0 };
        return 1;
    }
    /* 用标记数组合并各棋子的 5×5 邻域，重叠的空点只生成一次。 */
    unsigned char nearby[BOARD_SIZE][BOARD_SIZE] = { 0 };
    if (!full) {
        for (int r = 0; r < BOARD_SIZE; ++r) {
            for (int c = 0; c < BOARD_SIZE; ++c) {
                if (g->board[r][c] == EMPTY) continue;
                for (int y = r - 2; y <= r + 2; ++y)
                    for (int x = c - 2; x <= c + 2; ++x)
                        if (inside(y, x)) nearby[y][x] = 1;
            }
        }
    }
    int n = 0;
    for (int r = 0; r < BOARD_SIZE; ++r) {
        for (int c = 0; c < BOARD_SIZE; ++c) {
            if (g->board[r][c] == EMPTY && (full || nearby[r][c])) {
                out[n++] = rank_move(g, r, c, preferred);
            }
        }
    }
    qsort(out, n, sizeof out[0], compare_moves);
    return n;
}

/* 从全盘查找另一手合法棋，避免把邻域内的唯一选择误当成全盘唯一选择。 */
static int has_alternative(const Game* game, Move chosen)
{
    Game trial;
    for (int row = 0; row < BOARD_SIZE; ++row) {
        for (int col = 0; col < BOARD_SIZE; ++col) {
            if (row == chosen.row && col == chosen.col) continue;
            if (build_child(game, row, col, &trial)) return 1;
        }
    }
    return 0;
}

/* 到达深度上限时已排除满盘。白棋有空点就能走；黑棋若只剩禁手，按白胜计分。 */
/* A non-full board always gives White a legal move. For Black, retain the
   existing rule for losing when every remaining empty point is forbidden. */
static int leaf_score(const Game* g, int ai_color, int ply, ULONGLONG deadline,
    const DoomEval* evaluation)
{
    if (g->current_color == BLACK) {
        Game trial;
        for (int r = 0; r < BOARD_SIZE; ++r) {
            if (GetTickCount64() >= deadline) return SEARCH_TIMEOUT;
            for (int c = 0; c < BOARD_SIZE; ++c) {
                /* 找到一手合法棋即可。这里评估的是当前局面 g，不是试走后的 trial。 */
                if (build_child(g, r, c, &trial))
                    return evaluation ? doom_score(evaluation, g, ai_color) : evaluate_position(g, ai_color);
            }
        }
        return result_score(WHITE, ai_color, ply);
    }
    return evaluation ? doom_score(evaluation, g, ai_color) : evaluate_position(g, ai_color);
}

/* depth 是剩余搜索手数，ply 是已走手数。AI 取最大值，对手取最小值。
 * alpha、beta 分别记录当前搜索窗口的下界、上界；仅根节点需要写回着法。 */
static int minimax(const Game* g, int depth, int ai_color, int ply,
    int alpha, int beta, ULONGLONG deadline, uint64_t key, Move* root_move, DoomEval* evaluation)
{
    if (GetTickCount64() >= deadline) return SEARCH_TIMEOUT;
    int winner = last_move_winner(g);
    if (winner != EMPTY) return result_score(winner, ai_color, ply);
    if (g->move_count == CELLS) return 0;

    Move preferred = { -1, -1 };
#if USE_TT
    /* 先保存原始窗口，搜索结束时用它判断结果是精确值还是边界值。 */
    int a0 = alpha, b0 = beta;
    Entry* e = &table[key & (TT_SIZE - 1)];
    /* 低位相同的局面共用一个槽，必须再核对完整键。不同深度只借用最佳着法排序。 */
    if (e->bound && e->key == key) {
        preferred = e->best;
        /* 同深度时，精确值可直接用；下界达到 beta 或上界不超过 alpha 时也能直接剪枝。 */
        if (e->depth == depth && (e->bound == EXACT ||
            (e->bound == LOWER && e->score >= beta) ||
            (e->bound == UPPER && e->score <= alpha))) {
            if (root_move) *root_move = e->best;
            return e->score;
        }
    }

#endif
    if (depth == 0) {
        int score = leaf_score(g, ai_color, ply, deadline, evaluation);
#if USE_TT
        if (score != SEARCH_TIMEOUT)
            *e = (Entry){ key, score, 0, EXACT,{ -1, -1 } };
#endif
        return score;
    }

    int maximizing = g->current_color == ai_color;
    int best = maximizing ? INT_MIN : INT_MAX;
    Move best_move = { -1, -1 };
    Game child;
    Candidate moves[CELLS];
    /* 第一轮只尝试邻域。若所有候选均不合法，best_move 仍无效，才进入全盘搜索。 */
    for (int full = 0; full <= 1 && best_move.row < 0; ++full) {
        int count = order_moves(g, preferred, full, moves);
        for (int i = 0; i < count; ++i) {
            if (GetTickCount64() >= deadline) return SEARCH_TIMEOUT;
            Move m = moves[i].move;
            if (!build_child(g, m.row, m.col, &child)) continue;
            /* 当前方这一步就能获胜，无需再展开子树。 */
            if (moves[i].kind == MOVE_WIN) {
                best = result_score(g->current_color, ai_color, ply + 1);
                best_move = m;
                break;
            }
            /* 若排在最前的是防守点，说明对手下一手可以连五。 */
            if (moves[0].kind == MOVE_BLOCK) {
                int multiple_threats = count > 1 && moves[1].kind == MOVE_BLOCK;
                /* 有多个胜点，或唯一的堵点不合法时，一手无法防住，按对手下一手获胜计分。 */
                if (i != 0 || multiple_threats) {
                    best = result_score(other_color(g->current_color), ai_color, ply + 2);
                    best_move = m;
                    break;
                }
                /* 只有一个胜点且可以堵住，其余着法都会立刻输，只递归检查这一手。 */
                count = 1;
            }
#if USE_TT
            /* 子局面只多了一枚棋子且行棋方切换，异或这两个键即可，无需重扫棋盘。 */
            uint64_t next = key ^ side_key ^
                stones[m.row * BOARD_SIZE + m.col][g->current_color == WHITE];
#else
            uint64_t next = key;
#endif
            if (evaluation) doom_push(evaluation, &child);
            int score = minimax(&child, depth - 1, ai_color, ply + 1,
                alpha, beta, deadline, next, NULL, evaluation);
            if (evaluation) doom_pop(evaluation);
            /* 立即向上层传递超时，防止把 INT_MAX 当成好棋或将未完成的结果写入置换表。 */
            if (score == SEARCH_TIMEOUT) return SEARCH_TIMEOUT;
            if (maximizing ? score > best : score < best) {
                best = score;
                best_move = m;
            }
            /* 最大层抬高下界，最小层压低上界。窗口闭合或已达到本层最快胜分即可停止。 */
            if (maximizing && best > alpha) alpha = best;
            if (!maximizing && best < beta) beta = best;
            if (alpha >= beta || best == result_score(g->current_color, ai_color, ply + 1))
                break;
        }
    }
    /* 全盘都没有合法着法，当前方判负。 */
    if (best_move.row < 0) best = result_score(other_color(g->current_color), ai_color, ply);
    if (GetTickCount64() >= deadline) return SEARCH_TIMEOUT;
#if USE_TT
    /* 未超过原下界时只能给出上界，达到原上界时只能给出下界；窗口内的分数才是精确值。 */
    int bound = best <= a0 ? UPPER : best >= b0 ? LOWER : EXACT;
    *e = (Entry){ key, best, depth, bound, best_move };
#endif
    if (root_move) *root_move = best_move;
    return best;
}

/* 为当前行棋方选点。成功时写回从 0 开始的行、列；无法选点则返回 0。 */
int ai_choose_move(const Game* g, int depth, int* row, int* col, int* completed_depth)
{
    if (completed_depth) *completed_depth = 0;
    ULONGLONG deadline = GetTickCount64() + SEARCH_BUDGET_MS;
    if (depth < 1 || g->move_count == CELLS || last_move_winner(g) != EMPTY) return 0;
    /* 还要排除上一手黑棋已触发禁手、对局已经结束的情况。 */
    Game child = *g;
    if (inside(g->last_row, g->last_col) &&
        g->board[g->last_row][g->last_col] == BLACK &&
        game_check_forbidden(&child, g->last_row, g->last_col, BLACK)) return 0;

    const int center = BOARD_SIZE / 2;
    if (g->move_count == 1 && g->current_color == WHITE &&
        g->board[center][center] == BLACK && g->board[center + 1][center] == EMPTY) {
        *row = center + 1;
        *col = center;
        return 1;
    }

    /* 先按顺序找一手合法棋保底，即使第一轮搜索就超时也有棋可走。 */
    Candidate moves[CELLS];
    Move chosen = { -1, -1 };
    int direct_move = 0;
    for (int full = 0; full <= 1 && chosen.row < 0; ++full) {
        int n = order_moves(g, chosen, full, moves);
        for (int i = 0; i < n; ++i) {
            Move m = moves[i].move;
            if (build_child(g, m.row, m.col, &child)) {
                chosen = m;
                /* 首手天元、候选首位是胜点或堵点、全盘仅一手合法时，直接采用找到的合法点。 */
                direct_move = g->move_count == 0 || moves[0].kind != MOVE_NORMAL ||
                    !has_alternative(g, chosen);
                break;
            }
        }
    }
    if (chosen.row < 0) return 0;
    if (!direct_move) {
        DoomEval* evaluation = USE_DOOM ? doom_create(g) : NULL;
#if USE_TT
        init_keys();
        memset(table, 0, sizeof table);
        uint64_t key = board_key(g);
#else
        uint64_t key = 0;
#endif
        int remaining = CELLS - g->move_count;
        /* 迭代加深：先看一手，再看两手……最深不超过剩余空位数。 */
        for (int d = 1; d <= depth && d <= remaining; ++d) {
            Move m = { -1, -1 };
            int score = minimax(g, d, g->current_color, 0, INT_MIN, INT_MAX, deadline, key, &m, evaluation);
            /* 只采纳按时完成的整轮结果。中途超时则沿用上一轮的着法或保底点，
             * completed_depth 仍是最后完成的深度，未完成任何一轮时为 0。 */
            if (score == SEARCH_TIMEOUT || m.row < 0 || GetTickCount64() >= deadline) break;
            chosen = m;
            if (completed_depth) *completed_depth = d;
            if (score == WIN_SCORE - 1) break;
        }
        doom_destroy(evaluation);
    }
    *row = chosen.row;
    *col = chosen.col;
    return 1;
}

