// Comments around Luganda variables or types are translations into their
// English equivalents
#ifndef OMWESO_ENGINE_H
#define OMWESO_ENGINE_H

#include <stdbool.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

#define AMASA_PER_PLAYER 16 // Amasa means pits/holes
#define EMPIKI_TOTAL 64     // Total number of playing seeds
#define MAX_MOVE_STEPS 1024
#define EMPIKI_PER_PLAYER (EMPIKI_TOTAL / 2)

/*
 * Well-known Okuteeka arrangements
 * These are different board setups before the game starts
 *
 * SETUP_STANDARD   : 2 seeds per pit
 * SETUP_OUTER_FOUR : Mulira's case 1, 4 seeds in outer row only.
 * SETUP_ALTERNATE_ODD : Mulira's case 2, 4 seeds in odd-numbered pits.
 * SETUP_ALTERNATE_EVEN : Mulira's case 3, 4 seeds in even-numbered pits.
 * SETUP_SENIOR_23  : Mulira case 5, 23 seeds in pit 2
 * SETUP_NSANVE  : Muliar case 6, 17 seeds in pit 15
 * SETUP_CUSTOM : Player-defined arrangement
 */
typedef enum {
  SETUP_STANDARD = 0,
  SETUP_OUTER_FOUR,
  SETUP_ALTERNATE_ODD,
  SETUP_ALTERNATE_EVEN,
  SETUP_SENIOR_23,
  SETUP_NSANVE,
  SETUP_CUSTOM
} SetupType;

/*
 * M.B. Nsimbi classifocation
 *
 * Senior grouping: one hole has more than 16 counters.
 * Junior grouping: no hole has more than 16 counters
 *
 */
typedef enum { GROUPING_JUNIOR = 0, GROUPING_SENIOR } GroupingType;

typedef enum {
  STEP_NONE = 0,
  STEP_PICK,
  STEP_DROP,
  STEP_CAPTURE,
  STEP_RELAY_PICKUP,
  STEP_END
} StepType;

typedef enum {
  OMWESI_1 = 0, // PLAYER_1
  OMWESI_2 = 1  // PLAYER_2
} Omwesi;       // Player

typedef enum {
  DIR_FORWARD = 1, // FORWARD
  DIR_REVERSE = -1
} Entambula; // Direction

typedef enum {
  MOVE_OK = 0,
  MOVE_ERR_EMPTY_PIT = -1,
  MOVE_ERR_NOT_TURN = -2,
  MOVE_ERR_INVALID_PIT = -3,
  MOVE_ERR_REVERSE_INVALID = -4,
  GAME_OVER_GUWEDDEMU = 1, // Normal. No more moves avaiable
  GAME_OVER_BAKUSAZE = 2,  // Okusala/Okutema: Both heads have been captured
  GAME_OVER_AKAWUMBI =
      3 // Akawumbi: All opponent seeds captured in one relay */

} Tambula; // Move
           //
           //
typedef struct {
  int empiki[2]
            [AMASA_PER_PLAYER]; // [0] Omwesi 1 (player), [1] Omwesi 2 (player)
  Omwesi current_turn;
  bool is_game_over;
  int winner; // 0 = none, 1 = O1, 2 = O2
} Board;

typedef struct {
  StepType type;

  /*
   * For STEP_PICK, STEP_DROP, STEP_RELAY_PICKUP:
   * player is the moving player.
   *
   * For STEP_CAPTURE:
   * Player is the player whose pits were captured.
   *
   */
  Omwesi player;

  int pit;   // primary pit, 0-based
  int pit2;  // second pit for captures, otherwise -1
  int seeds; // seeds involved

  Board snapshot;
} MoveStep;

typedef struct {
  MoveStep steps[MAX_MOVE_STEPS];
  int count;
} MoveTrace;

// initiate board
/*
 * Standard setup for beginners to learn
 */
void teka_omweso(Board *board);

/*
 * Apply one predefined setup BOTH players.
 * Will best be used for testing
 */
void teka_omweso_setup(Board *board, SetupType setup);

/*
 * Apply a fully custom setup.
 * Easch array must contain 16 seed counts, one for each pit.
 */
void teka_omweso_custom(Board *board, const int p1_setup[AMASA_PER_PLAYER],
                        const int p2_setup[AMASA_PER_PLAYER]);

/*
 * Set only one player's arrangement
 * Useful for the future setup screen where each player arranges separately
 */
void omweso_set_player_setup(Board *board, Omwesi omwesi,
                             const int setup[AMASA_PER_PLAYER]);

void omweso_generate_setup(SetupType setup, int output[AMASA_PER_PLAYER]);

/*
 * Validation and helper functions
 */
bool omweso_setup_is_valid(const Board *board);
int omweso_player_seed_count(const Board *board, Omwesi omwesi);
bool omweso_player_can_move(const Board *board, Omwesi omwesi);
GroupingType omweso_grouping_type(const Board *board, Omwesi omwesi);

/*
 * Huma-readble name for a setup
 * Useful for menus later.
 */
const char *omweso_setup_name(SetupType setup);

Tambula yesa_trace(Board *board, Omwesi omwesi, int pit_index,
                   Entambula entambula, MoveTrace *trace);
// Make a move
// Expected types are Board, Omwesi, index of Amasa, Direction
Tambula yesa(Board *board, Omwesi omwesi, int pit_index, Entambula entambula);

bool omweso_check_game_over(Board *board);
void omweso_serialize_board(const Board *board, char *buffer, size_t buf_size);

#ifdef __cplusplus
}
#endif

#endif
