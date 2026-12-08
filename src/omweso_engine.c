#include "omweso_engine.h"
#include "ai_engine.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

/*
 * Returns the empiki count for a single pit under a predefined setup.
 * Used by omweso_generate_setup()
 */
static int get_setup_seed_count(SetupType setup, int pit) {
  switch (setup) {
  case SETUP_STANDARD:
    return 2;

  case SETUP_OUTER_FOUR:
    return (pit < 8) ? 4 : 0;
  case SETUP_ALTERNATE_ODD:
    return (pit % 2 == 0) ? 4 : 0;
  case SETUP_ALTERNATE_EVEN:
    return (pit % 2 == 1) ? 4 : 0;
  case SETUP_SENIOR_23:
    if (pit == 1)
      return 23;
    if (pit == 2 || pit == 4 || pit == 6)
      return 2;
    if (pit == 3 || pit == 5 || pit == 7)
      return 1;
    return 0;
  case SETUP_NSANVE:
    if (pit == 14)
      return 17;
    if (pit == 2 || pit == 4 || pit == 6 || pit == 8 || pit == 10)
      return 2;
    if (pit == 3 || pit == 5 || pit == 7 || pit == 9 || pit == 11)
      return 1;
    return 0;
  default:
    return 0;
  }
}

static void reset_board_state(Board *board) {
  memset(board, 0, sizeof(Board));
  board->current_turn = OMWESI_1;
  board->is_game_over = false;
  board->winner = 0;
}

void teka_omweso(Board *board) {
  memset(board, 0, sizeof(Board));
  board->current_turn = OMWESI_1;
  board->is_game_over = false;
  board->winner = 0;

  for (int p = 0; p < 2; p++) {
    for (int i = 0; i < AMASA_PER_PLAYER; i++) {
      board->empiki[p][i] = 2; // Standard setup of board game
    }
  }
}

void omweso_generate_setup(SetupType setup, int output[AMASA_PER_PLAYER]) {
  if (output == NULL) {
    return;
  }

  for (int i = 0; i < AMASA_PER_PLAYER; i++) {
    output[i] = get_setup_seed_count(setup, i);
  }
}

void teka_omweso_setup(Board *board, SetupType setup) {
  if (board == NULL) {
    return;
  }

  reset_board_state(board);

  if (setup == SETUP_CUSTOM) {
    return;
  }

  for (int p = 0; p < 2; p++) {
    for (int i = 0; i < AMASA_PER_PLAYER; i++) {
      switch (setup) {
      case SETUP_STANDARD:
        board->empiki[p][i] = 2;
        break;
      case SETUP_OUTER_FOUR:
        board->empiki[p][i] = (i < 8) ? 4 : 0;
        break;
      case SETUP_ALTERNATE_ODD:
        board->empiki[p][i] = (i % 2 == 0) ? 4 : 0;
        break;
      case SETUP_ALTERNATE_EVEN:
        board->empiki[p][i] = (i % 2 == 1) ? 4 : 0;
        break;
      case SETUP_SENIOR_23:
        if (i == 1) {
          board->empiki[p][i] = 23;
        } else if (i == 2 || i == 4 || i == 6) {
          board->empiki[p][i] = 2;
        } else if (i == 3 || i == 5 || i == 7) {
          board->empiki[p][i] = 1;
        } else {
          board->empiki[p][i] = 0;
        }
        break;
      case SETUP_NSANVE:
        if (i == 14) {
          board->empiki[p][i] = 17;
        } else if (i == 2 || i == 4 || i == 6 || i == 8 || i == 10) {
          board->empiki[p][i] = 2;
        } else if (i == 3 || i == 5 || i == 7 || i == 9 || i == 11) {
          board->empiki[p][i] = 1;
        } else {
          board->empiki[p][i] = 0;
        }
        break;
      case SETUP_CUSTOM:
        board->empiki[p][i] = 0;
        break;
      default:
        board->empiki[p][i] = 0;
        break;
      }
    }
  }
}

void omweso_set_player_setup(Board *board, Omwesi omwesi,
                             const int setup[AMASA_PER_PLAYER]) {
  if (board == NULL || setup == NULL) {
    return;
  }

  if (omwesi != OMWESI_1 && omwesi != OMWESI_2) {
    return;
  }

  for (int i = 0; i < AMASA_PER_PLAYER; i++) {
    board->empiki[omwesi][i] = setup[i];
  }
}

void teka_omweso_custom(Board *board, const int p1_setup[AMASA_PER_PLAYER],
                        const int p2_setup[AMASA_PER_PLAYER]) {
  if (board == NULL || p1_setup == NULL || p2_setup == NULL) {
    return;
  }

  reset_board_state(board);

  omweso_set_player_setup(board, OMWESI_1, p1_setup);
  omweso_set_player_setup(board, OMWESI_2, p2_setup);
}

int omweso_player_seed_count(const Board *board, Omwesi omwesi) {
  if (board == NULL)
    return 0;
  if (omwesi != OMWESI_1 && omwesi != OMWESI_2)
    return 0;

  int total = 0;
  for (int i = 0; i < AMASA_PER_PLAYER; i++) {
    total += board->empiki[omwesi][i];
  }
  return total;
}

bool omweso_player_can_move(const Board *board, Omwesi omwesi) {
  if (board == NULL)
    return false;
  if (omwesi != OMWESI_1 && omwesi != OMWESI_2)
    return false;

  for (int i = 0; i < AMASA_PER_PLAYER; i++) {
    if (board->empiki[omwesi][i] >= 2) {
      return true;
    }
  }
  return false;
}

bool omweso_setup_is_valid(const Board *board) {
  if (board == NULL)
    return false;

  for (int p = 0; p < 2; p++) {
    for (int i = 0; i < AMASA_PER_PLAYER; i++) {
      if (board->empiki[p][i] < 0)
        return false;
    }
  }

  int o1_total = omweso_player_seed_count(board, OMWESI_1);
  int o2_total = omweso_player_seed_count(board, OMWESI_2);

  if (o1_total != EMPIKI_PER_PLAYER)
    return false;
  if (o2_total != EMPIKI_PER_PLAYER)
    return false;
  if (!omweso_player_can_move(board, OMWESI_1))
    return false;
  if (!omweso_player_can_move(board, OMWESI_2))
    return false;

  return true;
}

GroupingType omweso_grouping_type(const Board *board, Omwesi omwesi) {
  if (board == NULL)
    return GROUPING_JUNIOR;
  if (omwesi != OMWESI_1 && omwesi != OMWESI_2)
    return GROUPING_JUNIOR;

  for (int i = 0; i < AMASA_PER_PLAYER; i++) {
    if (board->empiki[omwesi][i] > 16) {
      return GROUPING_SENIOR;
    }
  }
  return GROUPING_JUNIOR;
}

const char *omweso_setup_name(SetupType setup) {
  switch (setup) {
  case SETUP_STANDARD:
    return "Standard: 2 seeds per pit";
  case SETUP_OUTER_FOUR:
    return "Outer Four: 4 seeds in outer pits";
  case SETUP_ALTERNATE_ODD:
    return "Odd: 4 seedsin odd pits";
  case SETUP_ALTERNATE_EVEN:
    return "Even: 4 seeds in even pits";
  case SETUP_SENIOR_23:
    return "Senior 23: 23 seeds in pit 2";
  case SETUP_NSANVE:
    return "Nsanve: 17 seeds in pit 15";
  case SETUP_CUSTOM:
    return "Custom";
  default:
    return "Unknown";
  }
}

static void trace_add(MoveTrace *trace, StepType type, Omwesi omwesi, int pit,
                      int pit2, int seeds, const Board *board) {
  if (trace == NULL || trace->count >= MAX_MOVE_STEPS)
    return;

  MoveStep *step = &trace->steps[trace->count];
  trace->count++;

  step->type = type;
  step->player = omwesi;
  step->pit = pit;
  step->pit2 = pit2;
  step->seeds = seeds;
  step->snapshot = *board;
}

static bool reverse_start_allowed(int start_pit) {
  return start_pit == 0 || start_pit == 1 || start_pit == 14 || start_pit == 15;
}

static bool reverse_next_pit(int current_pit, int *next_out) {
  int next;
  if (current_pit == 0) {
    next = AMASA_PER_PLAYER - 1;
  } else {
    next = current_pit - 1;
  }

  if (next < 0) {
    if (next == 0 && current_pit == 1) {
      *next_out = next;
      return true;
    }
    return false;
  }
  *next_out = next;
  return true;
}

static bool reverse_scan_capture(const Board *board, Omwesi omwesi,
                                 int first_drop, int seeds, int *landing_out) {
  if (seeds <= 0)
    return false;

  Board temp = *board;
  int current = first_drop;

  for (int i = 0; i < seeds; i++) {
    if (i > 0) {
      int next;
      if (!reverse_next_pit(current, &next))
        return false;
      current = next;
    }

    if (current < 8 && current != 0)
      return false;
    temp.empiki[omwesi][current]++;
  }

  if (current < 8 || current > 15)
    return false;
  if (landing_out != NULL)
    *landing_out = current;

  int opponent = 1 - omwesi;
  int opp_inner = 23 - current;
  int opp_outer = current - 8;

  return temp.empiki[omwesi][current] >= 2 &&
         temp.empiki[opponent][opp_inner] > 0 &&
         temp.empiki[opponent][opp_outer] > 0;
}

static bool reverse_move_is_legal(const Board *board, Omwesi omwesi,
                                  int start_pit, int seeds, int *landing_out) {
  if (!reverse_start_allowed(start_pit))
    return false;

  Board temp = *board;
  int current = start_pit;

  for (int i = 0; i < seeds; i++) {
    int next;
    if (!reverse_next_pit(current, &next))
      return false;
    current = next;
    temp.empiki[omwesi][current]++;
  }

  if (current < 8 || current > 15)
    return false;
  if (landing_out != NULL)
    *landing_out = current;

  int opponent = 1 - omwesi;
  int opp_inner = 23 - current;
  int opp_outer = current - 8;

  return temp.empiki[omwesi][current] >= 2 &&
         temp.empiki[opponent][opp_inner] > 0 &&
         temp.empiki[opponent][opp_outer] > 0;
}

static bool player_has_moves(const Board *board, Omwesi omwesi) {
  for (int i = 0; i < AMASA_PER_PLAYER; i++) {
    if (board->empiki[omwesi][i] >= 2)
      return true;
  }
  return false;
}

static bool is_reversible_pit(int pit) {
  return pit == 0 || pit == 1 || pit == 14 || pit == 15;
}

bool omweso_is_reversible_pit(int pit) { return is_reversible_pit(pit); }

bool omweso_reverse_is_legal(const Board *board, Omwesi omwesi, int pit,
                             int seeds, int *landing) {
  return reverse_move_is_legal(board, omwesi, pit, seeds, landing);
}

Tambula yesa(Board *board, Omwesi omwesi, int pit_index, Entambula entambula) {
  return yesa_trace(board, omwesi, pit_index, entambula, NULL);
}

Tambula yesa_trace(Board *board, Omwesi omwesi, int pit_index,
                   Entambula entambula, MoveTrace *trace) {

  if (board->current_turn != omwesi)
    return MOVE_ERR_NOT_TURN;
  if (pit_index < 0 || pit_index >= AMASA_PER_PLAYER)
    return MOVE_ERR_INVALID_PIT;

  int empiki_in_hand = board->empiki[omwesi][pit_index];
  bool captured_head_right = false;
  bool captured_head_left = false;

  if (empiki_in_hand < 2)
    return MOVE_ERR_EMPTY_PIT;

  if (entambula == DIR_REVERSE) {
    int reverse_landing;
    if (!reverse_move_is_legal(board, omwesi, pit_index, empiki_in_hand,
                               &reverse_landing)) {
      return MOVE_ERR_REVERSE_INVALID;
    }
  }

  trace_add(trace, STEP_PICK, omwesi, pit_index, -1, empiki_in_hand, board);
  board->empiki[omwesi][pit_index] = 0;

  int seeds_in_hand = empiki_in_hand;
  int current_pit = pit_index;
  int last_picked = pit_index;
  Entambula sow_dir = entambula;

  while (seeds_in_hand > 0) {
    if (sow_dir == DIR_REVERSE) {
      int next;
      if (!reverse_next_pit(current_pit, &next))
        break;
      current_pit = next;
    } else {
      current_pit =
          (current_pit + sow_dir + AMASA_PER_PLAYER) % AMASA_PER_PLAYER;
    }

    board->empiki[omwesi][current_pit]++;
    trace_add(trace, STEP_DROP, omwesi, current_pit, -1, 1, board);
    seeds_in_hand--;

    if (seeds_in_hand == 0) {
      int seeds_in_current_pit = board->empiki[omwesi][current_pit];
      if (seeds_in_current_pit == 1)
        break;

      bool captured = false;
      if (current_pit >= 8 && current_pit <= 15) {
        int opponent = 1 - omwesi;
        int opp_inner_pit = 23 - current_pit;
        int opp_outer_pit = current_pit - 8;

        if (board->empiki[opponent][opp_inner_pit] > 0 &&
            board->empiki[opponent][opp_outer_pit] > 0) {

          int captured_seeds = board->empiki[opponent][opp_inner_pit] +
                               board->empiki[opponent][opp_outer_pit];

          board->empiki[opponent][opp_inner_pit] = 0;
          board->empiki[opponent][opp_outer_pit] = 0;

          int opponent_total = 0;
          for (int i = 0; i < AMASA_PER_PLAYER; i++) {
            opponent_total += board->empiki[opponent][i];
          }

          if (opponent_total == 0) {
            board->is_game_over = true;
            board->winner = (omwesi == OMWESI_1) ? 1 : 2;
            trace_add(trace, STEP_CAPTURE, opponent, opp_inner_pit,
                      opp_outer_pit, captured_seeds, board);
            return GAME_OVER_AKAWUMBI;
          }

          if (current_pit == 8)
            captured_head_right = true;
          if (current_pit == 15)
            captured_head_left = true;

          if (captured_head_right && captured_head_left) {
            board->is_game_over = true;
            board->winner = (omwesi == OMWESI_1) ? 1 : 2;
            trace_add(trace, STEP_CAPTURE, opponent, opp_inner_pit,
                      opp_outer_pit, captured_seeds, board);
            return GAME_OVER_BAKUSAZE;
          }

          trace_add(trace, STEP_CAPTURE, opponent, opp_inner_pit, opp_outer_pit,
                    captured_seeds, board);
          seeds_in_hand = captured_seeds;
          captured = true;

          if (sow_dir == DIR_REVERSE) {
            int scan_start;
            if (reverse_next_pit(last_picked, &scan_start)) {
              int scan_landing;
              if (reverse_scan_capture(board, omwesi, scan_start, seeds_in_hand,
                                       &scan_landing)) {
                current_pit = last_picked;
                sow_dir = DIR_REVERSE;
              } else {
                current_pit = last_picked;
                sow_dir = DIR_FORWARD;
              }
            } else {
              current_pit = last_picked;
              sow_dir = DIR_FORWARD;
            }
          } else {
            current_pit = last_picked;
            sow_dir = DIR_FORWARD;
          }
        }
      }

      if (!captured) {
        seeds_in_hand = seeds_in_current_pit;
        board->empiki[omwesi][current_pit] = 0;
        last_picked = current_pit;

        if (sow_dir == DIR_FORWARD && is_reversible_pit(current_pit)) {
          int reverse_landing;
          if (reverse_move_is_legal(board, omwesi, current_pit, seeds_in_hand,
                                    &reverse_landing)) {
            sow_dir = DIR_REVERSE;
          }
        }
        trace_add(trace, STEP_RELAY_PICKUP, omwesi, current_pit, -1,
                  seeds_in_hand, board);
      }
    }
  }

  if (!player_has_moves(board, omwesi)) {
    board->is_game_over = true;
    board->winner = (omwesi == OMWESI_1)
                        ? 2
                        : 1; // If current player has no moves, they lose
    return GAME_OVER_GUWEDDEMU;
  }

  board->current_turn = (omwesi == OMWESI_1) ? OMWESI_2 : OMWESI_1;

  if (!player_has_moves(board, board->current_turn)) {
    board->is_game_over = true;
    board->winner = (board->current_turn == OMWESI_1) ? 2 : 1;
    return GAME_OVER_GUWEDDEMU;
  }

  trace_add(trace, STEP_END, omwesi, current_pit, -1, 0, board);
  return MOVE_OK;
}

bool omweso_check_game_over(Board *board) {
  Omwesi current = board->current_turn;
  for (int i = 0; i < AMASA_PER_PLAYER; i++) {
    if (board->empiki[current][i] >= 2)
      return false;
  }
  return true;
}

void omweso_serialize_board(const Board *board, char *buffer, size_t buf_size) {
  int turn_int = (board->current_turn == OMWESI_1) ? 1 : 2;
  int offset = snprintf(buffer, buf_size, "BOARD:%d:", turn_int);

  for (int p = 0; p < 2; p++) {
    for (int i = 0; i < AMASA_PER_PLAYER; i++) {
      offset += snprintf(buffer + offset, buf_size - offset, "%d",
                         board->empiki[p][i]);
      if (!(p == 1 && i == 15)) {
        offset += snprintf(buffer + offset, buf_size - offset, ",");
      }
    }
  }
}
