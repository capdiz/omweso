/*
 * 12/11/2026
 * Author: Maurice Kusasirwa
 * AI Engine for our Omweso game, based on Mulira's original C code game.
 *
 * Our AI engine has different difficult levels that are shown below.
 *
 */
#ifndef AI_ENGINE_H
#define AI_ENGINE_H

#include "omweso_engine.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Scoring weights for the AI heuristic.
 * These values control how our AI balances attack vs defence
 * We shall fine tune it through playtestin
 */
#define AI_CAPTURE_WEIGHT 10     /* Points per seed captured */
#define AI_AKAWUMBI_BONUS 10000  /* Instant win: full set */
#define AI_OKUSALA_BONUS 1000    /* Instant win: both heads */
#define AI_NORMAL_WIN_BONUS 5000 /* Instant win: opponent cannot move */
#define AI_EXPOSURE_PENALTY 5    /* Points lost per own exposed pit*/
#define AI_MOVEABLE_BONUS 3      /* Points per own pit with >= 2 seeds */
#define AI_INNER_ROW_BONUS 2     /* Points per own inner-row pit with seeds */
#define AI_OPP_EXPOSED_BONUS 4   /* Points per opponent pit Left exposed */

/*
 * AI personality like features
 *
 * We make the Lower levels beatable and not overwhelming
 * Increase the random chances to make the AI weaker.
 */
#define AI_NOVICE_RANDOM_CHANCE 45 /* AI_NOVICE plays a random this often */
#define AI_NOVICE_SMALL_CAPTURE_MISS                                           \
  50 /* Novice misses 1-2 seed captures this often */
#define AI_NOVICE_REVERSE_CHANCE                                               \
  20 /* Novice considers reverse moves this often */

#define AI_ADVANCED_BLUNDER_CHANCE 10 /* Advanced occasionally blunders */

/*
 * AI difficulty Levels.
 *
 * BEGINNER : Chooses a random legal move
 * NOVICE : Greedy. Picks the move that captures the most seeds immediately.
 * ADVANCED : 1-ply Lookahead. Simulates each move and scores the outcome.
 * EXPERT : 2-ply Lookahead. Considers the opponent's best reply.
 */
typedef enum {
  AI_LEVEL_BEGINNER = 0,
  AI_LEVEL_NOVICE,
  AI_LEVEL_ADVANCED,
  AI_LEVEL_EXPERT
} AiLevel;

/*
 * A single move the AI can make.
 */
typedef struct {
  int pit_index; /* 0-based index of the pit to pick from */
  Entambula direction;
} AiMove;

/*
 * A list of all legal moves available to the AI.
 * Maximum is 16 forward + 4 reverse = 20, but we allocate extra.
 */
#define AI_MAX_MOVES 32

typedef struct {
  AiMove moves[AI_MAX_MOVES];
  int count;
} AiMoveList;

/*
 * Result of simulating a move. Used for scoring.
 */
typedef struct {
  int seeds_captured; /* How many seeds can be captured from opponent */
  int seeds_lost; /* How many of the AI seeds could the AI loose to opponent*/
  bool game_over; /* Did the move end the game? */
  int game_over_type; /* GAME_OVER_GUWEDDEMU, BAKUSAZE, or AKAWUMBI */
  int winner;         /* 0 = none, 1 = OMWESI_1, 2 = OMWESI_2 */
  bool valid;         /* Was the simulated move actually Legal and executed */
  Board final_board;  /*Board state after the move */
} AiMoveResult;

/*
 * Score a simulated move result.
 * Higher score = preferred and better move
 */
int ai_score_move(const AiMoveResult *result, Omwesi omwesi);

/*
 * Evaluate the positional strength of a board from a player's perspective.
 * Used internally by ai_score_move and later by the Expert level.
 */
int ai_evaluate_position(const Board *board, Omwesi omwesi);

/*
 * Enumerate all Legal moves for the given player.
 * Returns the number of Legal moves found.
 */
int ai_enumerate_moves(const Board *board, Omwesi omwesi,
                       AiMoveList *move_list);

/*
 * Expert level evaluation of a single move.
 * Simulates the move, then simulates the opponent's best reply.
 */
int ai_evaluate_expert_move(const Board *board, Omwesi omwesi, AiMove move);

/*
 * Count the number of the player's pits that are "exposed"
 * meaning the opponent could capture them on the next move.
 * A pit is exposed when it is in the inner row an the opponent
 * has seeds in both opposite pits.
 */
int ai_count_exposed_pits(const Board *board, Omwesi omwesi);

/*
 * Simulate a move on a copy of the board and return the result.
 * The original board is not modified
 */
AiMoveResult ai_simulate_move(const Board *board, Omwesi omwesi, AiMove aiMove);

/*
 * Choose the best move for the given player at the given Level.
 * This is the main entry point for the AI.
 */
AiMove ai_choose_move(const Board *board, Omwesi omwesi, AiLevel level);

/*
 * Human-readable name for an AI Level.
 */
const char *ai_level_name(AiLevel level);

/*
 * Public wrappers for Ai use.
 * These expose internal engine helpers needed for move enumeration
 */
bool omweso_is_reversible_pit(int pit);
bool omweso_reverse_is_legal(const Board *board, Omwesi omwesi, int pit,
                             int seeds, int *landing);
#ifdef __cplusplus
}
#endif

#endif
