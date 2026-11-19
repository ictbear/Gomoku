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
int outside(int row, int col) {
	if (row < 0 || row >= BOARD_SIZE || col < 0 || col >= BOARD_SIZE) {
		return 1;
	}
	return 0;
}
//落子
int game_play_move(Game* game, int row, int col) {
	//越界
	if (outside(row, col)) {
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

//判断连续棋子数量
int count_consequtive(const Game* game, int row, int col, int dx, int dy) {
	int color = game->board[row][col];
	int i = 0, j = 0;
	while(1) {
		if (outside(row + dy * (i + 1), col + dx * (i + 1))) {
			break;
		}
		else if (game->board[row + dy * (i + 1)][col + dx * (i + 1)] != color) {
			break;
		}
		else { i++; }
	}
	while(1) {
		if (outside(row - dy * (j + 1), col - dx * (j + 1))) {
			break;
		}
		else if (game->board[row - dy * (j + 1)][col - dx * (j + 1)] != color) {
			break;
		}
		else { j++; }
	}
	return i + j + 1;
}
//判断长连
int is_overline(const Game* game, int row, int col) {
	if (game->board[row][col] != BLACK) return 0;
	if (count_consequtive(game, row, col, 1, 0) > 5) return 1;
	if (count_consequtive(game, row, col, 0, 1) > 5) return 1;
	if (count_consequtive(game, row, col, 1, 1) > 5) return 1;
	if (count_consequtive(game, row, col, -1, 1) > 5) return 1;
	return 0;
}

//判断五连
int game_check_win(const Game* game) {
	int row = game->last_row;
	int col = game->last_col;
	if (row < 0 || col < 0) return 0;
	int color = game->board[row][col];
	int dx[4] = { 1, 0, 1, 1 };
	int dy[4] = { 0, 1, 1, -1 };
	for (int d = 0; d < 4; d++) {
		int count = count_consequtive(game, row, col, dx[d], dy[d]);
		if (color == BLACK && count == 5) {
			printf("黑胜\n");
			return 1;
		}
		if (color == WHITE && count >= 5) {
			printf("白胜\n");
			return 1;
		}
	}
	return 0;
}

//给定坐标、方向，判断参与形成活四数量(最多一个)
 int count_open_four(Game* game, int row, int col, int dx, int dy) {
	int start = -4, end = 4, color = game->board[row][col];
	//把范围缩小到界内
	while (outside(row + start * dy, col + start * dx)) start++;
	while (outside(row + end * dy, col + end * dx)) end--;
	for (int i = start; i <= end - 5; i++) {
		if (game->board[row + i * dy][col + i * dx] == EMPTY && 
			game->board[row + (i + 5) * dy][col + (i + 5) * dx] == EMPTY) {
			if (game->board[row + (i + 1) * dy][col + (i + 1) * dx] == color &&
				count_consequtive(game, row + (i + 1) * dy, col + (i + 1) * dx, dx, dy) == 4) {
				if (!game_check_forbidden(game, row + i * dy, col + i * dx, color) &&
					!game_check_forbidden(game, row + (i + 5) * dy, col + (i + 5) * dx, color))
					return 1;
			}
			else continue;
		}
	}
	return 0;
}

//给定坐标、方向，判断参与形成冲四数量
 int count_close_four(Game* game, int row, int col, int dx, int dy) {
	int start = -4, end = 4, color = game->board[row][col], count = 0;
	while (outside(row + start * dy, col + start * dx)) start++;
	while (outside(row + end * dy, col + end * dx)) end--;
	for (int i = start; i <= end; i++) {
		int r = row + i * dy;
		int c = col + i * dx;
		if (game->board[r][c] != EMPTY) continue;
		game->board[r][c] = color;
		int result = count_consequtive(game, row, col, dx, dy);
		game->board[r][c] = EMPTY;
		if (result == 5) count++;
	}
	//每个活四按这种算法会计入2次（补左右各一次），因此结果应减去两倍活四数量
	return count - 2 * count_open_four(game, row, col, dx, dy);
}

 //四四禁手
int is_double_four(Game* game, int row, int col) {
	int count_fours = 0;
	int dx[4] = { 1, 0, 1, 1 };
	int dy[4] = { 0, 1, 1, -1 };
	if (game->board[row][col] != BLACK) return 0;
	//遍历四个方向
	for (int i = 0; i <= 3; i++) {
		count_fours += count_open_four(game, row, col, dx[i], dy[i]);
		count_fours += count_close_four(game, row, col, dx[i], dy[i]);
	}
	return count_fours >= 2;
 }

//给定坐标、方向判断参与形成活三数量
int count_open_three(Game* game, int row, int col, int dx, int dy) {
	if (count_open_four(game, row, col, dx, dy)) return 0;
	int start = -3, end = 3, color = game->board[row][col];
	while (outside(row + start * dy, col + start * dx)) start++;
	while (outside(row + end * dy, col + end * dx)) end--;
	for (int i = start; i <= end; i++) {
		if (game->board[row + i * dy][col + i * dx] != EMPTY) continue;
		game->board[row + i * dy][col + i * dx] = color;
		if (!count_open_four(game, row, col, dx, dy)) {
			game->board[row + i * dy][col + i * dx] = EMPTY;
			continue;
		}
		if (!game_check_forbidden(game, row + i * dy, col + i * dx, color)) {
			game->board[row + i * dy][col + i * dx] = EMPTY;
			return 1;
		}
		game->board[row + i * dy][col + i * dx] = EMPTY;
	}
	return 0;
}
//三三禁手
int is_double_three(Game* game, int row, int col) {
	int count_threes = 0;
	int dx[4] = { 1, 0, 1, 1 };
	int dy[4] = { 0, 1, 1, -1 };
	if (game->board[row][col] != BLACK) return 0;
	for (int i = 0; i <= 3; i++) {
		count_threes += count_open_three(game, row, col, dx[i], dy[i]);
	}
	return count_threes >= 2;
}


int game_check_forbidden(Game* game, int row, int col, int color) {
	if (color != BLACK) return 0;
	int init_color = game->board[row][col];
	int dx[4] = { 1, 0, 1, 1 };
	int dy[4] = { 0, 1, 1, -1 };
	int results = 0;
	game->board[row][col] = color;
	for (int i = 0; i < 4; i++) {
		if (count_consequtive(game, row, col, dx[i], dy[i]) == 5) {
			game->board[row][col] = init_color;
			return 0;  //五连优先
		}
	}
	results = is_overline(game, row, col) || is_double_four(game, row, col) || is_double_three(game, row, col);
	game->board[row][col] = init_color;
	return results;
}