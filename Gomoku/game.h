#pragma once
#define BOARD_SIZE 15
#define EMPTY  0
#define BLACK 1
#define WHITE 2
typedef struct {
	int board[BOARD_SIZE][BOARD_SIZE];
	int current_color;
	int last_row;
	int last_col;
	int move_count;
} Game; 
void game_init(Game* game);
void print_board(const Game* game);
int outside(int col, int row);
int game_play_move(Game* game, int row, int col);
int game_check_forbidden(const Game* game);
int game_check_win(const Game* game);