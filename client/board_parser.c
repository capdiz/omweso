#include "board_state.h"
#include <stdlib.h>
#include <string.h>

// Parses "BOARD:1:2,2,2" into a BoardStarte
// Returns 1 on success, 0 on failure
int parse_board_message(const char *line, BoardState *board) {
  // Cut the "BOARD:" prefix (6 characters)
  const char *ptr = line + 6;

  // Extract turn
  board->turn = atoi(ptr);

  // Find the second colon after turm :
  ptr = strchr(ptr, ':');
  if (!ptr)
    return 0;
  ptr++; // skip the colon

  // Extract 32 comma-separated seed values
  for (int i = 0; i < 32; i++) {
    board->empiki[i] = atoi(ptr);

    // Move past the comma (unless it's the last value)
    const char *comma = strchr(ptr, ',');
    if (comma && i < 31) {
      ptr = comma + 1;
    }
  }

  return 1;
}
