#define _CRT_SECURE_NO_WARNINGS
#include "game.h"
#include<stdio.h>
#include <windows.h>
int main() {
	SetConsoleOutputCP(CP_UTF8);
	Game game;
	game_init(&game);
	print_board(&game);
	char col;
	int lastcol, lastrow;
	while (1) {
		printf(game.current_color == BLACK ? "请黑方落子" : "请白方落子");
		if (scanf(" %c%d", &col, &lastrow) != 2) {
			printf("输入格式有误！");
			continue;
		}
		lastcol = col - 'A';
		lastrow -= 1;
		if (!game_play_move(&game, lastcol, lastrow)) { continue; }
		print_board(&game);
		if (game_check_forbidden(&game, lastrow, lastcol, game.board[lastrow][lastcol])) {
			printf("禁手了扎啤，白方获胜");
			break;
		}
		if (game_check_win(&game)) { break; }
 	}
}
