typedef enum {
  STATE_NEW,                  // player just connected, needs prompt
  STATE_SELECTING_CHARACTER,  // waiting for character selection/input (1-12)
  STATE_WAITING_FOR_OPPONENT, // Character picked, waiting for opponent
  STATE_GAME_IN_PROGRESS,     // Play and game move relay taking place
  STATE_DISCONNECTED
} PlayerState;
