#define _CRT_SECURE_NO_WARNINGS
#include "game.h"
#include<stdio.h>
#include<windows.h>
#include<conio.h>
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
		if (!game_play_move(&game, lastrow, lastcol)) { continue; }
		print_board(&game);
		if (game_check_forbidden(&game, lastrow, lastcol, game.board[lastrow][lastcol])) {
			printf("禁手，白方获胜\n");
			printf("按任意键退出...");
			_getch();
			break;
		}
		if (game_check_win(&game)) { 
			printf("按任意键退出...\n");
			_getch();
			break; 
		}
		if (game.move_count == BOARD_SIZE * BOARD_SIZE) {
			printf("和棋\n");
			printf("按任意键退出...");
			_getch();
			break;
		}
 	}
}
