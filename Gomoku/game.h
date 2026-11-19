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
int outside(int row, int col);
int game_play_move(Game* game, int row, int col);
int game_check_forbidden( Game* game, int row, int col, int color);
int game_check_win(const Game* game);
int count_consequtive(const Game* game, int row, int col, int dx, int dy); //给定坐标、方向返回连续数量
int is_overline(const Game* game, int row, int col);
int count_open_four(Game* game, int row, int col, int dx, int dy); //给定坐标、方向，判断参与形成活四数量(最多1个)
int count_close_four(Game* game, int row, int col, int dx, int dy); //给定坐标、方向，判断参与形成冲四数量
int is_double_four(Game* game, int row, int col); //四四禁手
int count_open_three(Game* game, int row, int col, int dx, int dy); //给定坐标、方向判断参与形成活三数量
int is_double_three(Game* game, int row, int col); //三三禁手


