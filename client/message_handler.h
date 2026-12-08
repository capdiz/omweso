#ifndef MESSAGE_HANDLER_H
#define MESSAGE_HANDLER_H

#include "board_state.h"

void process_server_msg(const char *line, int *player_id, BoardState *board);

#endif
