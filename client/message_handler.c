#include "message_handler.h"
#include "board_parser.h"
#include "client_input.h"
#include "ui_layout.h"
#include <stdlib.h>
#include <string.h>

void process_server_msg(const char *line, int *player_id, BoardState *board) {
  // Server has acknowledged new connection request, START_NEW, with "WELCOME"
  // response
  if (strncmp(line, "WELCOME", 7) == 0) {
    log_event("Connected. Waiting for character list...");
    // Server is responding with a list of selectable characters
  } else if (strncmp(line, "CHAR_LIST:", 10) == 0) {
    log_event("================================");
    log_event("   SELECT A GUARDIAN   ");
    log_event("================================");

    const char *ptr = line + 10;
    int count = 0;

    while (*ptr != '\0') {
      int id = atoi(ptr);

      const char *comma = strchr(ptr, ',');
      if (!comma)
        break;
      ptr = comma + 1;

      const char *next_comma = strchr(ptr, ',');
      int name_len = next_comma ? (int)(next_comma - ptr) : (int)strlen(ptr);

      log_event(" %2d) %.*s", id, name_len, ptr);
      count++;

      if (next_comma)
        ptr = next_comma + 1;
      else
        break;
    }

    log_event("===============================");
    log_event("Type the NUMBER only, then press ENTER.");

    set_char_count(count);
    input_mode = MODE_CHAR_SELECT;
    set_status_hint("Enter a number from 1 to %d, then press ENTER.", count);
    // Server is waiting for an opponent and your character is locked
  } else if (strncmp(line, "WAITING:", 8) == 0) {
    log_event("%s", line + 8);
    input_mode = MODE_IDLE;
    set_status_hint("Character locked. Waiting for an opponent to join...");
    // An opponent successfully connected and game is starting
  } else if (strncmp(line, "GAME_START:", 11) == 0) {
    int goes_first = atoi(line + 11);
    *player_id = (goes_first == 1) ? 1 : 2;

    input_mode = MODE_GAME;

    if (goes_first) {
      log_event("You are Player %d. YOU GO FIRST!", *player_id);
      set_status_hint(">> YOUR TURN! Type MOVE:<pit 1-16>:<F|R> then ENTER");
    } else {
      log_event("You are Player %d. Opponent moves first.", *player_id);
      set_status_hint("Opponent's turn. Waiting...");
    }

    log_event("Move format: MOVE:<pit>:<F=Forward | R=Reverse>");
  }
  // Server has updated with a new board and positions
  else if (strncmp(line, "BOARD:", 6) == 0) {
    if (parse_board_message(line, board)) {
      log_event("Board updated. Turn: Player %d", board->turn);
      input_mode = MODE_GAME;

      if (board->turn == *player_id) {
        set_status_hint(">> YOUR TURN! Type MOVE:<pit>:<F|R>  then ENTER");
      } else {
        set_status_hint("Opponent's turn. Waiting...");
      }
    } else {
      log_event("ERROR: could not parse board data.");
    }

  } else if (strncmp(line, "GAME_OVER:", 10) == 0) {
    log_event("*** GAME OVER: %s ***", line + 10);
    input_mode = MODE_IDLE;
    set_status_hint("Game over. Type START_NEW and press ENTER to play again.");

  } else if (strncmp(line, "DISCONNECT:", 11) == 0) {
    log_event("*** SERVER DISCONNECTED ***", line + 11);
    set_status_hint("Server disconnected. Wait for server to come back online "
                    "and reconnect again.");
  }
}
