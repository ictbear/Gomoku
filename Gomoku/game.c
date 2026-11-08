#include "game.h"
void game_init(Game *game) {
	for (int row = 0; row < BOARD_SIZE; row++) {
		for (int col = 0; col < BOARD_SIZE; col++) {
			game->board[row][col] = 0;
		}
	}
		game->current_color = BLACK;
		game->move_count = 0;
}
int game_play_move(Game* game, int row, int col) {
	if (row < 0 || row >= BOARD_SIZE || col < 0 || col >= BOARD_SIZE) {
		return 0;
	}
	if (game->board[row][col] != EMPTY) {
		return 0;
	}
	//第一手天元
	int mid = (BOARD_SIZE - 1) / 2;
	if (game->move_count == 0 && !(row == mid && col == mid)) {
		return 0;
	}
	game->board[row][col] = game->current_color;
	game->current_color = game->current_color == BLACK ? WHITE : BLACK;
	game->move_count++;
	return 1;
}