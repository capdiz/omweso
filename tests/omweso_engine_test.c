#include "omweso_engine.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Print the board as a clean table */
void print_board_debug(const Board *board) {
  printf("\n");
  printf("    Column:  1   2   3   4   5   6   7   8\n");
  printf("   ┌────┬────┬────┬────┬────┬────┬────┬────┐\n");

  /* Row A: P1 Outer (7 down to 0) */
  printf(" A │");
  for (int i = 7; i >= 0; i--)
    printf(" %2d │", board->empiki[OMWESI_1][i]);
  printf("  P1 Outer\n");

  printf("   ├────┼────┼────┼────┼────┼────┼────┼────┤\n");

  /* Row B: P1 Inner (8 to 15) */
  printf(" B │");
  for (int i = 8; i <= 15; i++)
    printf(" %2d │", board->empiki[OMWESI_1][i]);
  printf("  P1 Inner\n");

  printf("   ├────┼────┼────┼────┼────┼────┼────┼────┤\n");

  /* Row C: P2 Inner (15 down to 8) */
  printf(" C │");
  for (int i = 15; i >= 8; i--)
    printf(" %2d │", board->empiki[OMWESI_2][i]);
  printf("  P2 Inner\n");

  printf("   ├────┼────┼────┼────┼────┼────┼────┼────┤\n");

  /* Row D: P2 Outer (0 to 7) */
  printf(" D │");
  for (int i = 0; i <= 7; i++)
    printf(" %2d │", board->empiki[OMWESI_2][i]);
  printf("  P2 Outer\n");

  printf("   └────┴────┴────┴────┴────┴────┴────┴────┘\n");

  const char *turn_name =
      (board->current_turn == OMWESI_1) ? "OMWESI 1 (P1)" : "OMWESI 2 (P2)";
  printf("   Turn: %s", turn_name);

  if (board->is_game_over) {
    printf("   *** GAME OVER — Winner: Omwesi %d ***\n", board->winner);
  } else {
    printf("\n");
  }
}

/* Count total seeds on the board (should always be 32 unless captures happened)
 */
int count_seeds(const Board *board) {
  int total = 0;
  for (int p = 0; p < 2; p++)
    for (int i = 0; i < AMASA_PER_PLAYER; i++)
      total += board->empiki[p][i];
  return total;
}

int main(void) {
  Board board;
  teka_omweso(&board);

  printf("=== OMWESO ENGINE DEBUG HARNESS ===\n");
  printf("Commands:\n");
  printf("  MOVE:<pit 1-16>:<F|R>  — Execute a move\n");
  printf("  RESET                  — Reset the board\n");
  printf("  COUNT                  — Count total seeds\n");
  printf("  QUIT                   — Exit\n");
  printf("\n");

  print_board_debug(&board);

  char input[64];
  while (1) {
    printf("\n> ");
    if (!fgets(input, sizeof(input), stdin))
      break;

    /* Strip newline */
    input[strcspn(input, "\n")] = '\0';

    if (strcmp(input, "QUIT") == 0 || strcmp(input, "quit") == 0) {
      break;
    }

    if (strcmp(input, "RESET") == 0 || strcmp(input, "reset") == 0) {
      teka_omweso(&board);
      print_board_debug(&board);
      continue;
    }

    if (strcmp(input, "COUNT") == 0 || strcmp(input, "count") == 0) {
      printf("Total seeds on board: %d (started with 32, captured: %d)\n",
             count_seeds(&board), 32 - count_seeds(&board));
      continue;
    }

    /* Parse MOVE:<pit>:<dir> */
    int pit;
    char dir_char;
    if (sscanf(input, "MOVE:%d:%c", &pit, &dir_char) == 2) {
      int engine_pit = pit - 1;
      Entambula dir =
          (dir_char == 'F' || dir_char == 'f') ? DIR_FORWARD : DIR_REVERSE;

      printf("\n--- Before Move ---\n");
      print_board_debug(&board);
      printf("Seeds in pit %d: %d\n", pit,
             board.empiki[board.current_turn][engine_pit]);

      Tambula result = yesa(&board, board.current_turn, engine_pit, dir);

      printf("\n--- After Move (pit %d, dir %c) ---\n", pit, dir_char);
      printf("Result: ");
      switch (result) {
      case MOVE_OK:
        printf("MOVE_OK\n");
        break;
      case MOVE_ERR_NOT_TURN:
        printf("ERR: Not your turn\n");
        break;
      case MOVE_ERR_INVALID_PIT:
        printf("ERR: Invalid pit\n");
        break;
      case MOVE_ERR_EMPTY_PIT:
        printf("ERR: Pit has < 2 seeds\n");
        break;
      case GAME_OVER_GUWEDDEMU:
        printf("GAME OVER!\n");
        break;
      default:
        printf("UNKNOWN (%d)\n", result);
        break;
      }

      print_board_debug(&board);
      printf("Seeds remaining on board: %d\n", count_seeds(&board));
    } else {
      printf("Unknown command. Use MOVE:<pit>:<F|R>, RESET, COUNT, or QUIT.\n");
    }
  }

  printf("Goodbye!\n");
  return 0;
}
