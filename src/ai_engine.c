#include "ai_engine.h"
#include "omweso_engine.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

/*
 * Returns true with the given percentage probability.
 *
 *
 * Example:
 *  ai_chance(30) returns true about 30% chance of the time.
 */
static bool ai_chance(int percent) {
  if (percent <= 0) {
    return false;
  }

  if (percent >= 100) {
    return true;
  }

  return (rand() % 100) < percent;
}

/*
 * Returns the score bonus for a particular game-over type.
 */
static int ai_game_over_bonus(int game_over_type) {
  switch (game_over_type) {
  case GAME_OVER_AKAWUMBI:
    return AI_AKAWUMBI_BONUS;
  case GAME_OVER_BAKUSAZE:
    return AI_OKUSALA_BONUS;
  case GAME_OVER_GUWEDDEMU:
    return AI_NORMAL_WIN_BONUS;

  default:
    return 0;
  }
}

/*
 * A legal move is when:
 *  1. A pit belonging to the current player has >= 2 seeds.
 *  2. A direction: DIR_FORWARD or DIR_REVERSE
 *
 * DIR_FORWARD:
 *  Only a pit with >= 2 seeds can have a forward move
 *
 * DIR_REVERSE:
 *  Only pits 1,2,15 and 16 in 1-based indices can move in reverse and must have
 * >= seeds and it's a legal capture
 */
int ai_enumerate_moves(const Board *board, Omwesi omwesi,
                       AiMoveList *move_list) {
  if (board == NULL || move_list == NULL) {
    return 0;
  }

  move_list->count = 0;
  for (int i = 0; i < AMASA_PER_PLAYER; i++) {
    int empiki = board->empiki[omwesi][i]; // empiki means "seeds"
    /*
     * A pit must have at least 2 seeds to be captured.
     */
    if (empiki < 2) {
      continue;
    }

    /*
     * Each pit with >= 2 seeds can be moved forward.
     */
    if (move_list->count < AI_MAX_MOVES) {
      move_list->moves[move_list->count].pit_index = i;
      move_list->moves[move_list->count].direction = DIR_FORWARD;
      move_list->count++;
    }

    /*
     * A reverse move is only possible from reversible pits,
     * and only if it produces a legal capture.
     *
     * Reversible bits are 1,2,15,and 16 in 1-based indexing
     */
    if (omweso_is_reversible_pit(i)) {
      int reverse_landing;

      if (omweso_reverse_is_legal(board, omwesi, i, empiki, &reverse_landing)) {
        if (move_list->count < AI_MAX_MOVES) {
          move_list->moves[move_list->count].pit_index = i;
          move_list->moves[move_list->count].direction = DIR_REVERSE;
          move_list->count++;
        }
      }
    }
  }
  return move_list->count;
}

/*
 * Counting "exposed" pits
 *
 * A pit is exposed when:
 *  - It has seeds in both inner and outer rows
 *  - Opponent has at least one seed in the opposite inner row, meaning they
 * have a presence there and could land and capture
 *
 * If a player only has seeds in the inner row, they are safe from capture. This
 * function counts how many of the player's own seeds are currently threatened
 * by the opponent
 */
int ai_count_exposed_pits(const Board *board, Omwesi omwesi) {
  if (board == NULL) {
    return 0;
  }

  Omwesi opponent = (omwesi == OMWESI_1) ? OMWESI_2 : OMWESI_1;
  int exposed = 0;

  /* Iterate through the inner row (indices 8..15) */
  for (int i = 8; i <= 15; i++) {
    int player_inner = i;
    int player_outer = i - 8;
    int opp_inner = 23 - i; // The opponent's opposite inner pit

    /*
     * The player is ONLY exposed if they have seeds in BOTH
     * their inner and outer pits AND the opponent has a presence in the
     * opposites inner pit.
     */
    if (board->empiki[omwesi][player_inner] > 0 &&
        board->empiki[omwesi][player_outer] > 0 &&
        board->empiki[opponent][opp_inner] > 0) {
      exposed++;
    }
  }
  return exposed;
}

/*
 * Simulating a move
 *
 * Simulate a move on a private copy of the board and never modify the current
 * original board.
 *
 * This is how AI works. Every decision the AI makes is based on simulating
 * candiate moves and comparing outcomes.
 */
AiMoveResult ai_simulate_move(const Board *board, Omwesi omwesi,
                              AiMove aiMove) {
  AiMoveResult result;
  memset(&result, 0, sizeof(result));

  if (board == NULL) {
    result.valid = false;
    return result;
  }

  /*
   * Work on a private copy so the real game is untouched.
   */
  Board temp_board = *board;

  /*
   * yesa_trace checks that current_turn matches the player
   * Force it so the simulation always runs for the right side.
   */
  temp_board.current_turn = omwesi;

  /*
   * Record the opponent's seed count BEFORE the move.
   * The difference after the move tells us how many seeds
   * were captured.
   */
  Omwesi opponent = (omwesi == OMWESI_1) ? OMWESI_2 : OMWESI_1;

  int opponent_seeds_before = omweso_player_seed_count(&temp_board, opponent);

  /*
   * Execute the move on the copy
   *
   * We pass NULL for the trace because the AI does not need animation data. It
   * only needs the final board state.
   */
  Tambula outcome =
      yesa_trace(&temp_board, omwesi, aiMove.pit_index, aiMove.direction, NULL);

  /*
   * Check whether the move was actually executed.
   * If the engine rejected it, mark the result as invalid.
   */
  if (outcome == MOVE_ERR_NOT_TURN || outcome == MOVE_ERR_INVALID_PIT ||
      outcome == MOVE_ERR_EMPTY_PIT || outcome == MOVE_ERR_REVERSE_INVALID) {
    result.valid = false;
    return result;
  }

  result.valid = true;

  /*
   * Store the winner if the move ended the game.
   *
   * Board winner uses:
   * 0 = none
   * 1 = OMWESI_1
   * 2 = OMWESI_2
   */
  result.winner = temp_board.winner;

  /*
   * Measure seeds captured
   */
  int opponent_seeds_after = omweso_player_seed_count(&temp_board, opponent);

  result.seeds_captured = opponent_seeds_before - opponent_seeds_after;

  /*
   * Detect game-over outcomes.
   */
  if (outcome == GAME_OVER_GUWEDDEMU || outcome == GAME_OVER_BAKUSAZE ||
      outcome == GAME_OVER_AKAWUMBI) {
    result.game_over = true;
    result.game_over_type = (int)outcome;
  } else {
    result.game_over = false;
    result.game_over_type = 0;
  }

  /*
   * Count how many of the player's own pits are now exposed
   * to capture by the opponent. This is a risk measure.
   */
  result.seeds_lost = ai_count_exposed_pits(&temp_board, omwesi);

  /*
   * Store the final board state for deeper evaluation.
   */
  result.final_board = temp_board;

  return result;
}

/*
 * Positional Evaluation
 *
 * Evaluate the board from the given player's perspective.
 *
 * This is a static evaluation. It does not simulate future moves but the
 * "shape" of the position
 *
 * Positive factors:
 *  - Having pits with >= 2 seeds
 *  - Having seeds in the inner row
 *  - Opponent's pits are exposed
 *
 *  Negative factors are handled elsewhere through exposure penalty.
 */
int ai_evaluate_position(const Board *board, Omwesi omwesi) {
  if (board == NULL) {
    return 0;
  }
  Omwesi opponent = (omwesi == OMWESI_1) ? OMWESI_2 : OMWESI_1;
  int score = 0;

  for (int i = 0; i < AMASA_PER_PLAYER; i++) {
    /*
     * Own side evaluation
     */
    int own_seeds = board->empiki[omwesi][i];

    // Moveable pits: >= 2
    if (own_seeds >= 2) {
      score += AI_INNER_ROW_BONUS;
    }

    // Opponent's side evaluation
    int opp_seeds = board->empiki[opponent][i];

    /*
     * Opponent's exposed pits:
     * If the opponent has an inner-row pit that faces two of the player's
     * seeded pits, the opponent is vulnerable.
     */
    if (i >= 8 && opp_seeds > 0) {
      int player_inner = 23 - i;
      int player_outer = i - 8;

      if (board->empiki[omwesi][player_inner] > 0 &&
          board->empiki[omwesi][player_outer] > 0) {
        score += AI_OPP_EXPOSED_BONUS;
      }
    }
  }
  return score;
}

/*
 * Scoring Heuristic
 *
 * The score of a move is a wighted sum of:
 * + Seeds captured
 * + Game-over win bonuses
 * - Game-over loss penalties
 * + Positional evaluation
 */
int ai_score_move(const AiMoveResult *result, Omwesi omwesi) {
  if (result == NULL || !result->valid) {
    return -1000000;
  }
  int score = 0;

  // material gain
  score += result->seeds_captured * AI_CAPTURE_WEIGHT;

  // Game over handling
  // A game over result is good or bad depending on who actually won

  if (result->game_over) {
    int bonus = ai_game_over_bonus(result->game_over_type);
    if (result->winner == (int)omwesi + 1) {
      // The player making the move wins.
      score += bonus;
    } else if (result->winner != 0) {
      // Opponent wins.
      score -= bonus;
    }
    return score;
  }

  /*
   * Risk: own pits left exposed.
   */
  score -= result->seeds_lost * AI_EXPOSURE_PENALTY;

  // position evaluation
  score += ai_evaluate_position(&result->final_board, omwesi);
  return score;
}

/*
 * Expert evaluation
 *
 * Logic:
 *
 * 1. Simulate the player's move
 * 2. If that move wins or loses immediately, score it directly
 * 3. Otherwise, enumerare the opponent's Legal replies
 * 4. Simulate each opponent reply
 * 5. Assume the opponent chooses their best reply
 * 6. Subtract the opponent's best reply score from the player's original move
 * score.
 *
 * This produces a simple 2-ply lookahead:
 *  "If i do this, what will my opponent do?"
 */
int ai_evaluate_expert_move(const Board *board, Omwesi omwesi, AiMove move) {
  /*
   * Simulate the player's candidate move
   */
  AiMoveResult own_result = ai_simulate_move(board, omwesi, move);

  if (!own_result.valid) {
    return -100000;
  }

  /*
   * If move ends the game, use its direct score.
   * ai_score_move() already handles win versus loss.
   */
  if (own_result.game_over) {
    return ai_score_move(&own_result, omwesi);
  }

  /*
   * Score the position after the player's move.
   */
  int base_score = ai_score_move(&own_result, omwesi);

  /*
   * Opponent's turn
   */
  Omwesi opponent = (omwesi == OMWESI_1) ? OMWESI_2 : OMWESI_1;

  Board reply_board = own_result.final_board;
  reply_board.current_turn = opponent;
  reply_board.is_game_over = false;
  reply_board.winner = 0;

  /*
   * Enumerate all legal replies for the opponent
   */
  AiMoveList replies;
  int reply_count = ai_enumerate_moves(&reply_board, omwesi, &replies);

  /*
   * If the opponent has no replies, this is effectively a win
   */
  if (reply_count == 0) {
    return base_score + AI_NORMAL_WIN_BONUS;
  }

  /*
   * Find the opponent's best reply.
   *
   * The opponent wants to maximise their own score.
   * From the player's perspective, that is the worst case.
   */
  int best_reply_score = -1000000000;

  for (int i = 0; i < reply_count; i++) {
    AiMoveResult reply_result =
        ai_simulate_move(&reply_board, opponent, replies.moves[i]);

    if (!reply_result.valid) {
      continue;
    }

    int reply_score = ai_score_move(&reply_result, opponent);

    if (reply_score > best_reply_score) {
      best_reply_score = reply_score;
    }
  }

  /*
   * If every opponent reply was somehow invalid, fall back to
   * the immediate score.
   */
  if (best_reply_score == -1000000000) {
    return base_score;
  }

  /*
   * Expert score:
   *
   * How good is my move, after subtracting how good my opponent's best reply
   * is?
   */
  return base_score - best_reply_score;
}

/*
 * AI Move Selection
 *
 * Beginner:
 *  Random legal moves
 *
 * Novice:
 *  Greedy but beatable
 *  Often plays randomly
 *  Usually only notices immediate captures.
 *  Sometimes misses small captures
 *  Rarely uses reverse moves
 *
 * Advanced:
 *  Full 1-ply lookahead with scoring heuristic
 *
 * Expert:
 *  2-ply lookahead
 *  Considers the opponent's best reply
 */
AiMove ai_choose_move(const Board *board, Omwesi omwesi, AiLevel level) {
  AiMoveList move_list;
  int num_moves = ai_enumerate_moves(board, omwesi, &move_list);

  AiMove fallback = {0, DIR_FORWARD};

  if (num_moves == 0) {
    return fallback;
  }

  switch (level) {
  case AI_LEVEL_BEGINNER: {
    int index = rand() % num_moves;
    return move_list.moves[index];
  }
  case AI_LEVEL_NOVICE: {
    // sometimes just play a random move
    if (ai_chance(AI_NOVICE_RANDOM_CHANCE)) {
      int index = rand() % num_moves;
      return move_list.moves[index];
    }

    // Novice usally does not see reverse captures.
    // Only allow reverse capture with a small probabilty
    bool allow_reverse = ai_chance(AI_NOVICE_REVERSE_CHANCE);
    int best_capture = -1;

    AiMove candidates[AI_MAX_MOVES];
    int candidate_count = 0;

    for (int i = 0; i < num_moves; i++) {
      AiMove move = move_list.moves[i];

      // If this is a reverse move, usally ignore it
      if (move.direction == DIR_REVERSE && !allow_reverse) {
        continue;
      }

      AiMoveResult result = ai_simulate_move(board, omwesi, move);

      if (!result.valid) {
        continue;
      }

      // Avoid moves that immediately lose the game
      if (result.game_over && result.winner != (int)omwesi + 1) {
        continue;
      }

      int score = result.seeds_captured;

      // If this mnove wins the game, treat it as very attractive.
      if (result.game_over && result.winner == (int)omwesi + 1) {
        score += 1000;
      }

      if (score > best_capture) {
        best_capture = score;
        candidate_count = 0;
        candidates[candidate_count++] = move;
      } else if (score == best_capture && candidate_count < AI_MAX_MOVES) {
        candidates[candidate_count++] = move;
      }
    }

    // If nothing looked good, play randomly
    if (best_capture <= 0) {
      int index = rand() % num_moves;
      return move_list.moves[index];
    }

    // Novice somtetimes misses small captures
    if (best_capture <= 2 && ai_chance(AI_NOVICE_SMALL_CAPTURE_MISS)) {
      int index = rand() % num_moves;
      return move_list.moves[index];
    }

    // Choose randomly amongst equally good captures
    return candidates[rand() % candidate_count];
  }
  case AI_LEVEL_ADVANCED: {
    // Advanced is strong but not perfecr
    // Let it blunder occassionally to feel human
    if (ai_chance(AI_ADVANCED_BLUNDER_CHANCE)) {
      int index = rand() % num_moves;
      return move_list.moves[index];
    }

    int best_score = -1000000000;
    int best_index = -1;

    for (int i = 0; i < num_moves; i++) {
      AiMoveResult result = ai_simulate_move(board, omwesi, move_list.moves[i]);

      if (!result.valid) {
        continue;
      }

      int score = ai_score_move(&result, omwesi);
      if (score > best_score) {
        best_score = score;
        best_index = i;
      }
    }

    if (best_index < 0) {
      int index = rand() % num_moves;
      return move_list.moves[index];
    }

    return move_list.moves[best_index];
  }
  case AI_LEVEL_EXPERT: {
    int best_score = -1000000000;

    AiMove best_moves[AI_MAX_MOVES];
    int best_count = 0;

    for (int i = 0; i < num_moves; i++) {
      int score = ai_evaluate_expert_move(board, omwesi, move_list.moves[i]);
      if (score > best_score) {
        best_score = score;
        best_count = 0;
        best_moves[best_count++] = move_list.moves[i];
      } else if (score == best_score) {
        if (best_count < AI_MAX_MOVES) {
          best_moves[best_count++] = move_list.moves[i];
        }
      }
    }

    if (best_count == 0) {
      int index = rand() % num_moves;
      return move_list.moves[index];
    }

    // Randomly choose among equally good moves so the AI is less predictable
    return best_moves[rand() % best_count];
  }
  default: {
    int index = rand() % num_moves;
    return move_list.moves[index];
  }
  }
}

/*
 * Human readable AI level names
 */
const char *ai_level_name(AiLevel level) {
  switch (level) {
  case AI_LEVEL_BEGINNER:
    return "Beginner (random)";
  case AI_LEVEL_NOVICE:
    return "Novice";
  case AI_LEVEL_ADVANCED:
    return "Advanced";
  case AI_LEVEL_EXPERT:
    return "Expert";
  default:
    return "Unknown";
  }
}
