#include "game.h"
#include<stdio.h>
//棋盘初始化
void game_init(Game *game) {
	for (int row = 0; row < BOARD_SIZE; row++) {
		for (int col = 0; col < BOARD_SIZE; col++) {
			game->board[row][col] = 0;
		}
	}
	game->current_color = BLACK;
	game->move_count = 0;
	game->last_col = -1;
	game->last_row = -1;
}
//打印棋盘
void print_board(const Game* game) {
	for (int row = BOARD_SIZE - 1; row >= 0; row--) {
		printf("%2d", row + 1);
		for (int col = 0; col < BOARD_SIZE; col++) {
			if ((row == game->last_row) && (col == game->last_col)) {
				printf(game->board[row][col] == BLACK ? "△ " : "▲ ");
				continue;
			}
			if (game->board[row][col] == EMPTY) {
				if (!row && !col) { printf("└ "); }
				else if (!row && (col == BOARD_SIZE - 1)) { printf("┘"); }
				else if ((row == BOARD_SIZE - 1) && (col == BOARD_SIZE - 1)) { printf("┐"); }
				else if ((row == BOARD_SIZE - 1) && !col) { printf("┌ "); }
				else if (!row) { printf("┴ "); }
				else if (row == BOARD_SIZE - 1) { printf("┬ "); }
				else if (!col) { printf("├ "); }
				else if (col == BOARD_SIZE - 1) { printf("┤"); }
				else { printf("┼ "); }
			}
			else if (game->board[row][col] == BLACK) { printf("○ "); }
			else { printf("● "); }
		}
		printf("\n");
	}
	printf("  ");
	for (int col = 0; col < BOARD_SIZE; col++) {
		int c;
		c = 'A' + col;
		printf("%c ", c);
	}
	printf("\n");
}
//是否越界
int outside(int col, int row) {
	if (row < 0 || row >= BOARD_SIZE || col < 0 || col >= BOARD_SIZE) {
		return 1;
	}
	return 0;
}
//落子
int game_play_move(Game* game, int col, int row) {
	//越界
	if (outside(col, row)) {
		printf("超出棋盘范围！");
		return 0;
	}
	//所下位置已有棋子
	if (game->board[row][col] != EMPTY) {
		printf("所下位置已有棋子！");
		return 0;
	}
	//黑棋第一手没下天元
	int mid = (BOARD_SIZE - 1) / 2;
	if (game->move_count == 0 && !(row == mid && col == mid)) {
		printf("黑棋第一手必须落于天元！");
		return 0;
	}
	game->board[row][col] = game->current_color;
	game->current_color = game->current_color == BLACK ? WHITE : BLACK;
	game->move_count++;
	game->last_col = col;
	game->last_row = row;
	return 1;
}
//判断五连
game_check_win(const Game* game) {
	int direct_x[4] = { 1, 0, 1, 1 };
	int direct_y[4] = { 0, 1, 1, -1 };
	int color = game->board[game->last_row][game->last_col];
	for (int direct_mode = 0; direct_mode < 4; direct_mode++) {//0,1,2,3分别对应横、竖、上斜、下斜
		int i = 0, j = 0;
		for (int k = 0; k < 5; k++) {
			if (outside(game->last_col + direct_x[direct_mode] * (i + 1), game->last_row + direct_y[direct_mode] * (i + 1))) {
				break;
			}
			else if (game->board[game->last_row + direct_y[direct_mode] * (i + 1)][game->last_col + direct_x[direct_mode] * (i + 1)] != color) {
				break;
			}
			else { i++; }
		}
		for (int k = 0; k < 5; k++) {
			if (outside(game->last_col - direct_x[direct_mode] * (j + 1), game->last_row - direct_y[direct_mode] * (j + 1))) {
				break;
			}
			else if (game->board[game->last_row - direct_y[direct_mode] * (j + 1)][game->last_col - direct_x[direct_mode] * (j + 1)] != color) {
				break;
			}
			else { j++; }
		}
		if (i + j >= 4) {
			printf(color == BLACK ? "黑胜" : "白胜");
			return 1;
		}
	}
	return 0;
}
	
