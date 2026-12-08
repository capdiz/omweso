#include "player_state.h"

typedef struct {
  int fd;
  PlayerState player_state;
  int selected_char;
  int player_slot;
} Player;
