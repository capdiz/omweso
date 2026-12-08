#ifndef BOARD_PARSER_H
#define BOARD_PARSER_H

#include "board_state.h"

int parse_board_message(const char *line, BoardState *board);
#endif
