#include "game.h"
#include<stdio.h>
void print_board(int board[BOARD_SIZE][BOARD_SIZE]) {
	for (int row = 0; row < BOARD_SIZE; row++) {
		for (int col = 0; col < BOARD_SIZE; col++) {
			if (board[row][col] == EMPTY) { printf(". "); }
			else if (board[row][col] == BLACK) { printf("x ");}
			else { printf("o "); }
		}
		printf("\n");
	}
}
int main() {
	Game game;
	game_init(&game);
	print_board(game.board);
}
