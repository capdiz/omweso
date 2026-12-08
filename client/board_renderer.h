#ifndef BOARD_RENDERER_H
#define BOARD_RENDERER_H

#include "board_state.h"
#include <ncurses.h>

void render_board(WINDOW *win, const BoardState *board, int player_id);
#endif
