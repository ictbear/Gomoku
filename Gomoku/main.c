#include "game.h"
#include "search.h"

#include <conio.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

enum { AI_DEPTH = 14 };

static int read_human_move(int* row, int* col)
{
    char line[128], letter, extra;
    int number;
    for (;;) {
        printf("请输入坐标（例如 H8）：");
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin)) return 0;
        if (!strchr(line, '\n') && !feof(stdin)) {
            int ch;
            while ((ch = getchar()) != '\n' && ch != EOF) { }
        } else if (sscanf_s(line, " %c%d %c", &letter, 1u, &number, &extra, 1u) == 2 &&
                   letter >= 'A' && letter < 'A' + BOARD_SIZE &&
                   number >= 1 && number <= BOARD_SIZE) {
            *row = number - 1;
            *col = letter - 'A';
            return 1;
        }
        puts("坐标无效，请重新输入。");
    }
}

int main(int argc, char* argv[])
{
    SetConsoleOutputCP(CP_UTF8);
    int human;
    if (argc == 1 || (argc == 2 && strcmp(argv[1], "--human-black") == 0)) human = BLACK;
    else if (argc == 2 && strcmp(argv[1], "--human-white") == 0) human = WHITE;
    else if (argc == 2 && strcmp(argv[1], "--self-play") == 0) human = EMPTY;
    else {
        fputs("用法：Gomoku.exe [--human-black | --human-white | --self-play]\n", stderr);
        return 1;
    }

    Game game;
    game_init(&game);
    double total_seconds[3] = {0};
    int ai_moves[3] = {0};
    puts(human == EMPTY ? "机机对战，黑方 AI 先行。" :
         human == BLACK ? "人机对战，你执黑先行。" : "人机对战，你执白后行。");
    print_board(&game);

    while (game.move_count < BOARD_SIZE * BOARD_SIZE) {
        /* game_play_move switches turns, so remember who is moving now. */
        int color = game.current_color;
        const char* side = color == BLACK ? "黑方" : "白方";
        int row, col;
        if (color == human) {
            if (!read_human_move(&row, &col)) return 0;
        } else {
            printf("第 %d 手，%s AI 正在思考……\n", game.move_count + 1, side);
            fflush(stdout);
            ULONGLONG start = GetTickCount64();
            int completed_depth;
            if (!ai_choose_move(&game, AI_DEPTH, &row, &col, &completed_depth)) {
                printf("%s AI 无合法着法，%s获胜。\n", side, color == BLACK ? "白方" : "黑方");
                break;
            }
            printf("%s AI 落子：%c%d\n", side, 'A' + col, row + 1);
            fflush(stdout);
            double seconds = (GetTickCount64() - start) / 1000.0;
            total_seconds[color] += seconds;
            ++ai_moves[color];
            if (game.move_count == 0)
                printf("搜索 0 层（首手天元，无需搜索），");
            else if (completed_depth == 0)
                printf("直接选点（完整搜索 0 层），");
            else
                printf("完整搜索 %d 层，", completed_depth);
            printf("本手 %.2f 秒，%s AI 本局平均 %.2f 秒。\n",
                   seconds, side, total_seconds[color] / ai_moves[color]);
        }

        if (!game_play_move(&game, row, col)) {
            if (color == human) continue;
            fputs("AI 返回的坐标无法落子，对局中止。\n", stderr);
            return 1;
        }
        print_board(&game);
        if (game_check_forbidden(&game, row, col, color)) {
            puts("黑方禁手，白方获胜。");
            break;
        }
        if (game_check_win(&game)) break;
        if (game.move_count == BOARD_SIZE * BOARD_SIZE) puts("和棋。");
    }

    DWORD console_mode;
    if (GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &console_mode)) {
        puts("按任意键退出……");
        _getch();
    }
    return 0;
}
