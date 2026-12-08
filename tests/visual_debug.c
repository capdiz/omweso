#include "ai_engine.h"
#include "omweso_engine.h"
#include "raylib.h"
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

/* ================================================================
 * SCREEN LAYOUT CONSTANTS
 * ================================================================ */
#define WINDOW_W 1250
#define WINDOW_H 800
#define PIT_RADIUS 28
#define SEED_RADIUS 5
#define BOARD_X 100
#define BOARD_Y 120
#define CELL_W 90
#define CELL_H 80

/* Setup screen layout */
#define SIDEBAR_X 870
#define SIDEBAR_W 360
#define BTN_H 26
#define BTN_GAP 4

/* ================================================================
 * GAME MODE
 * ================================================================ */
typedef enum {
  GAME_MODE_HUMAN_VS_HUMAN = 0,
  GAME_MODE_HUMAN_VS_AI,
  GAME_MODE_AI_VS_AI
} GameMode;

static GameMode game_mode = GAME_MODE_HUMAN_VS_HUMAN;

/* ================================================================
 * AI CONFIGURATION
 * ================================================================ */
static AiLevel ai_level = AI_LEVEL_NOVICE;
static Omwesi ai_player = OMWESI_2;

/*
 * AI vs AI observation mode Levels.
 *
 * Player 1 and Player 2 can use different AI Levels.
 * This lets us watch matches such as:
 *
 *  - Novice vs Advanced
 *  - Advanced vs Expert
 *  - Beginner vs Novice
 *  for testing purposes
 */
static AiLevel ai_vs_ai_level_p1 =
    AI_LEVEL_NOVICE; // can change to match what we want to test
static AiLevel ai_vs_ai_level_p2 = AI_LEVEL_ADVANCED;

/* ================================================================
 * DEBUGGER STATE MACHINE
 * ================================================================ */
typedef enum { STATE_SETUP = 0, STATE_PLAY } DebuggerState;

static DebuggerState debugger_state = STATE_SETUP;

/* Which player's board is being edited in setup mode. */
static Omwesi setup_edit_target = OMWESI_1;

/* Tracks whether each player has chosen a valid arrangement. */
static bool setup_p1_ready = false;
static bool setup_p2_ready = false;

/* ================================================================
 * ANIMATION GLOBALS
 * ================================================================ */
static MoveTrace trace;
static bool animating = false;
static int anim_index = 0;
static float anim_timer = 0.0f;

static float anim_delay = 0.25f;

static bool ai_waiting_to_move = false;
static float ai_wait_timer = 0.0f;
static float ai_wait_duration = 0.0f;

/*
 * Coach / Hint mode
 */
static bool hint_visible = false;
static AiMove hint_move;
static char hint_text[160] = "";

static void clear_hint(void);

/* ================================================================
 * BUTTON HELPER
 * ================================================================ */
typedef struct {
  Rectangle rect;
  const char *text;
} SetupButton;

static void draw_setup_button(SetupButton btn, bool active, bool enabled) {
  Color bg;

  if (!enabled) {
    bg = GRAY;
  } else if (active) {
    bg = DARKBLUE;
  } else {
    bg = DARKGRAY;
  }

  DrawRectangleRec(btn.rect, bg);
  DrawRectangleLines((int)btn.rect.x, (int)btn.rect.y, (int)btn.rect.width,
                     (int)btn.rect.height, BLACK);

  Color text_color = enabled ? WHITE : LIGHTGRAY;
  int text_w = MeasureText(btn.text, 16);

  DrawText(btn.text, (int)(btn.rect.x + btn.rect.width / 2 - text_w / 2),
           (int)(btn.rect.y + btn.rect.height / 2 - 8), 16, text_color);
}

static bool is_button_clicked(SetupButton btn) {
  if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    return false;
  }

  Vector2 mouse = GetMousePosition();
  return CheckCollisionPointRec(mouse, btn.rect);
}

/*
 * Cycle to the next AI Level.
 */
static AiLevel next_ai_level(AiLevel level) {
  if (level == AI_LEVEL_EXPERT) {
    return AI_LEVEL_BEGINNER;
  }

  return (AiLevel)(level + 1);
}

/*
 * Return the AI Level that should control this player,
 * depending on the current game mode
 */
static AiLevel get_ai_level_for_player(Omwesi omwesi) {
  if (game_mode == GAME_MODE_AI_VS_AI) {
    return (omwesi == OMWESI_1) ? ai_vs_ai_level_p1 : ai_vs_ai_level_p2;
  }
  /*
   * In Human vs AI mode, the single AI Level applies to
   * whichever player is controlled by the AI.
   */
  return ai_level;
}

/* ================================================================
 * BOARD POSITION HELPER
 * ================================================================ */
void get_essa_position(Omwesi player, int essa_index, int *screen_x,
                       int *screen_y) {
  int row, col;

  if (player == OMWESI_1) {
    if (essa_index < 8) {
      /* O1 Outer: displayed right to left */
      row = 0;
      col = 7 - essa_index;
    } else {
      /* O1 Inner: displayed left to right */
      row = 1;
      col = essa_index - 8;
    }
  } else {
    if (essa_index < 8) {
      /* O2 Outer: displayed left to right */
      row = 3;
      col = essa_index;
    } else {
      /* O2 Inner: displayed right to left */
      row = 2;
      col = 15 - essa_index;
    }
  }

  *screen_x = BOARD_X + col * CELL_W + CELL_W / 2;
  *screen_y = BOARD_Y + row * CELL_H + CELL_H / 2;
}

/* ================================================================
 * SEED DRAWING
 * ================================================================ */
void draw_seeds(int cx, int cy, int seed_count) {
  if (seed_count == 0) {
    return;
  }

  if (seed_count <= 12) {
    for (int i = 0; i < seed_count; i++) {
      float angle = (i * 360.0f) / seed_count;
      float rad = angle * DEG2RAD;
      float dist = (seed_count <= 4) ? 6 : 14;

      int sx = cx + (int)(dist * cosf(rad));
      int sy = cy + (int)(dist * sinf(rad));

      DrawCircle(sx, sy, SEED_RADIUS, DARKBROWN);
      DrawCircle(sx, sy, SEED_RADIUS - 1, BROWN);
    }
  } else {
    DrawCircle(cx, cy, PIT_RADIUS - 8, DARKBROWN);

    char count_str[8];
    snprintf(count_str, sizeof(count_str), "%d", seed_count);

    int text_w = MeasureText(count_str, 16);

    DrawText(count_str, cx - text_w / 2, cy - 8, 16, WHITE);
  }
}

/* ================================================================
 * STEP TEXT (animation narration)
 * ================================================================ */
void draw_step_text(const MoveStep *step) {
  if (step == NULL) {
    return;
  }

  char msg[128];

  switch (step->type) {
  case STEP_PICK:
    snprintf(msg, sizeof(msg), "Picking from Player %d pit %d",
             step->player + 1, step->pit + 1);
    break;

  case STEP_DROP:
    snprintf(msg, sizeof(msg), "Dropping into Player %d pit %d",
             step->player + 1, step->pit + 1);
    break;

  case STEP_CAPTURE:
    snprintf(msg, sizeof(msg), "Capturing Player %d pits %d and %d",
             step->player + 1, step->pit + 1, step->pit2 + 1);
    break;

  case STEP_RELAY_PICKUP:
    snprintf(msg, sizeof(msg), "Relay pickup from Player %d pit %d",
             step->player + 1, step->pit + 1);
    break;

  case STEP_END:
    snprintf(msg, sizeof(msg), "Move finished");
    break;

  default:
    msg[0] = '\0';
    break;
  }

  if (msg[0] != '\0') {
    DrawText(msg, 20, WINDOW_H - 80, 16, DARKGRAY);
  }
}

/* ================================================================
 * PIT HIGHLIGHT
 * ================================================================ */
void draw_pit_highlight(Omwesi omwesi, int pit, Color color) {
  int px, py;

  get_essa_position(omwesi, pit, &px, &py);

  DrawCircle(px, py, PIT_RADIUS + 5, Fade(color, 0.3f));
  DrawCircleLines(px, py, PIT_RADIUS + 5, color);
  DrawCircleLines(px, py, PIT_RADIUS + 6, color);
}

/* ================================================================
 * BOARD DRAWING
 *
 * editable_player:
 *   -1 = play mode (no setup highlighting)
 *    0 = OMWESI_1 is being edited
 *    1 = OMWESI_2 is being edited
 * ================================================================ */
void draw_board(const Board *board, const MoveStep *step, int editable_player) {
  /* Wooden board background */
  DrawRectangle(BOARD_X - 20, BOARD_Y - 20, 8 * CELL_W + 40, 4 * CELL_H + 40,
                DARKBROWN);
  DrawRectangle(BOARD_X - 15, BOARD_Y - 15, 8 * CELL_W + 30, 4 * CELL_H + 30,
                BROWN);

  DrawText("Player 1", BOARD_X - 90, BOARD_Y + CELL_H / 2 - 8, 14, BLUE);
  DrawText(" A (O1)", BOARD_X - 15, BOARD_Y + CELL_H / 2 - 8, 14, WHITE);
  DrawText(" B (O1)", BOARD_X - 15, BOARD_Y + CELL_H + CELL_H / 2 - 8, 14,
           WHITE);

  DrawText("Player 2", BOARD_X - 90, BOARD_Y + 2 * CELL_H + CELL_H / 2 - 8, 14,
           PURPLE);
  DrawText(" C (O2)", BOARD_X - 15, BOARD_Y + 2 * CELL_H + CELL_H / 2 - 8, 14,
           WHITE);
  DrawText(" D (O2)", BOARD_X - 15, BOARD_Y + 3 * CELL_H + CELL_H / 2 - 8, 14,
           WHITE);

  for (int p = 0; p < 2; p++) {
    for (int i = 0; i < AMASA_PER_PLAYER; i++) {
      int px, py;
      get_essa_position((Omwesi)p, i, &px, &py);

      Color pit_color;

      if (editable_player >= 0) {
        /* Setup mode: dim the non-editable player */
        if (p != editable_player) {
          pit_color = DARKGRAY;
        } else {
          pit_color = (p == OMWESI_1) ? DARKBLUE : DARKPURPLE;
        }
      } else {
        /* Play mode: highlight current player's moveable pits */
        pit_color = (p == OMWESI_1) ? DARKBLUE : DARKPURPLE;

        if (board->current_turn == (Omwesi)p && board->empiki[p][i] >= 2) {
          pit_color = (p == OMWESI_1) ? BLUE : PURPLE;
        }
      }

      DrawCircle(px, py, PIT_RADIUS, pit_color);
      DrawCircleLines(px, py, PIT_RADIUS, BLACK);

      draw_seeds(px, py, board->empiki[p][i]);

      /* Pit number label */
      char label[4];
      snprintf(label, sizeof(label), "%d", i + 1);
      int label_w = MeasureText(label, 12);
      DrawText(label, px - label_w / 2, py + PIT_RADIUS + 4, 12, LIGHTGRAY);
    }
  }

  /* In setup mode, draw gold ring around editable player's pits */
  if (editable_player >= 0) {
    for (int i = 0; i < AMASA_PER_PLAYER; i++) {
      int px, py;
      get_essa_position((Omwesi)editable_player, i, &px, &py);
      DrawCircleLines(px, py, PIT_RADIUS + 3, GOLD);
    }
  }

  /* Animation highlights during playback */
  if (step != NULL) {
    switch (step->type) {
    case STEP_PICK:
      draw_pit_highlight(step->player, step->pit, GOLD);
      break;

    case STEP_DROP:
      draw_pit_highlight(step->player, step->pit, GREEN);
      break;

    case STEP_CAPTURE:
      draw_pit_highlight(step->player, step->pit, RED);
      draw_pit_highlight(step->player, step->pit2, RED);
      break;

    case STEP_RELAY_PICKUP:
      draw_pit_highlight(step->player, step->pit, ORANGE);
      break;

    case STEP_END:
      break;

    default:
      break;
    }
  }
}

/* ================================================================
 * INFO PANEL
 * ================================================================ */
void draw_info(const Board *board, const char *last_move,
               const char *last_result) {
  DrawText("OMWESO ENGINE VISUAL DEBUGGER", WINDOW_W / 2 - 180, 20, 24, BLACK);

  /* Turn indicator */
  const char *turn_text = (board->current_turn == OMWESI_1)
                              ? "TURN: OMWESI 1 (BLUE)"
                              : "TURN: OMWESI 2 (PURPLE)";
  DrawText(turn_text, 20, 50, 20,
           board->current_turn == OMWESI_1 ? BLUE : PURPLE);

  /* Game over status */
  if (board->is_game_over) {
    char win_text[64];
    snprintf(win_text, sizeof(win_text),
             "*** GAME OVER - Winner: Omwesi %d ***", board->winner);
    DrawText(win_text, WINDOW_W / 2 - MeasureText(win_text, 24) / 2, 80, 24,
             RED);
  }

  /* Last move info */
  if (last_move[0] != '\0') {
    DrawText(TextFormat("Last Move: %s", last_move), 20, WINDOW_H - 60, 16,
             DARKGRAY);
    DrawText(TextFormat("Result: %s", last_result), 20, WINDOW_H - 35, 16,
             DARKGRAY);
  }

  /* Instructions */
  DrawText("Click a pit to sow FORWARD. Right-click to sow REVERSE. "
           "H: Hint. F: fast animation. R = Reset. ESC = Quit.",
           20, WINDOW_H - 15, 14, BLACK);
}

/* ================================================================
 * START ANIMATION
 * ================================================================ */
static void start_animation(void) {
  if (trace.count > 0) {
    animating = true;
    anim_index = 0;
    anim_timer = 0.0f;
  }
}

/* ================================================================
 * SETUP SCREEN: DRAW AND HANDLE
 * ================================================================ */
static bool draw_and_handle_setup(Board *board) {
  bool start_clicked = false;

  /* Title */
  DrawText("OMWESO SETUP", WINDOW_W / 2 - 100, 20, 24, BLACK);
  DrawText("Arrange each player's counters before starting", WINDOW_W / 2 - 200,
           50, 16, DARKGRAY);

  /* Sidebar background */
  DrawRectangle(SIDEBAR_X - 10, 80, SIDEBAR_W + 20, WINDOW_H - 100, BEIGE);
  DrawRectangleLines(SIDEBAR_X - 10, 80, SIDEBAR_W + 20, WINDOW_H - 100, BLACK);

  int x = SIDEBAR_X;
  int y = 100;

  /* ---- Editing target ---- */
  DrawText("Editing:", x, y, 18, BLACK);
  y += 28;

  SetupButton btn_p1 = {{x, y, SIDEBAR_W / 2 - 2, BTN_H}, "Player 1"};
  SetupButton btn_p2 = {{x + SIDEBAR_W / 2 + 2, y, SIDEBAR_W / 2 - 2, BTN_H},
                        "Player 2"};

  draw_setup_button(btn_p1, setup_edit_target == OMWESI_1, true);
  draw_setup_button(btn_p2, setup_edit_target == OMWESI_2, true);

  if (is_button_clicked(btn_p1))
    setup_edit_target = OMWESI_1;
  if (is_button_clicked(btn_p2))
    setup_edit_target = OMWESI_2;

  y += BTN_H + 12;

  /* ---- Predefined setups ---- */
  DrawText("Predefined setups:", x, y, 16, BLACK);
  y += 22;

  static const SetupType predefined[] = {
      SETUP_STANDARD,       SETUP_OUTER_FOUR, SETUP_ALTERNATE_ODD,
      SETUP_ALTERNATE_EVEN, SETUP_SENIOR_23,  SETUP_NSANVE,
  };
  static const int num_predefined = 6;

  for (int i = 0; i < num_predefined; i++) {
    SetupButton btn = {{x, y, SIDEBAR_W, BTN_H},
                       omweso_setup_name(predefined[i])};

    draw_setup_button(btn, false, true);

    if (is_button_clicked(btn)) {
      int arrangement[AMASA_PER_PLAYER];
      omweso_generate_setup(predefined[i], arrangement);
      omweso_set_player_setup(board, setup_edit_target, arrangement);
    }

    y += BTN_H + BTN_GAP;
  }

  /* ---- Clear button ---- */
  SetupButton btn_clear = {{x, y, SIDEBAR_W, BTN_H}, "Clear (all pits to 0)"};
  draw_setup_button(btn_clear, false, true);

  if (is_button_clicked(btn_clear)) {
    int empty[AMASA_PER_PLAYER] = {0};
    omweso_set_player_setup(board, setup_edit_target, empty);
  }

  y += BTN_H + 12;

  /* ---- Validation info ---- */
  int seed_count = omweso_player_seed_count(board, setup_edit_target);
  bool can_move = omweso_player_can_move(board, setup_edit_target);
  bool valid = (seed_count == EMPIKI_PER_PLAYER) && can_move;

  GroupingType grouping = omweso_grouping_type(board, setup_edit_target);
  const char *grouping_name =
      (grouping == GROUPING_SENIOR) ? "Senior" : "Junior";

  char info[128];

  snprintf(info, sizeof(info), "Player %d seeds: %d / %d",
           setup_edit_target + 1, seed_count, EMPIKI_PER_PLAYER);
  DrawText(info, x, y, 18, BLACK);
  y += 24;

  snprintf(info, sizeof(info), "Grouping: %s", grouping_name);
  DrawText(info, x, y, 18, BLACK);
  y += 24;

  if (valid) {
    DrawText("Valid setup", x, y, 18, GREEN);
  } else if (seed_count != EMPIKI_PER_PLAYER) {
    snprintf(info, sizeof(info), "Need %d seeds", EMPIKI_PER_PLAYER);
    DrawText(info, x, y, 18, RED);
  } else {
    DrawText("No moveable pit", x, y, 18, RED);
  }

  y += 30;

  /* Track readiness for each player */
  if (setup_edit_target == OMWESI_1)
    setup_p1_ready = valid;
  else
    setup_p2_ready = valid;

  /* ---- AI settings ---- */
  DrawText("AI Settings:", x, y, 16, BLACK);
  y += 22;

  const char *mode_label;
  if (game_mode == GAME_MODE_HUMAN_VS_HUMAN) {
    mode_label = "Mode: Human vs Human";
  } else if (game_mode == GAME_MODE_HUMAN_VS_AI) {

    mode_label = "Mode: Human vs AI";
  } else {
    mode_label = "Model: AI vs AI";
  }

  SetupButton btn_mode = {{x, y, SIDEBAR_W, BTN_H}, mode_label};

  draw_setup_button(btn_mode, game_mode != GAME_MODE_HUMAN_VS_HUMAN, true);

  if (is_button_clicked(btn_mode)) {
    if (game_mode == GAME_MODE_HUMAN_VS_HUMAN) {
      game_mode = GAME_MODE_HUMAN_VS_AI;
    } else if (game_mode == GAME_MODE_HUMAN_VS_AI) {
      game_mode = GAME_MODE_AI_VS_AI;
    } else {
      game_mode = GAME_MODE_HUMAN_VS_HUMAN;
    }
  }

  y += BTN_H + BTN_GAP;

  if (game_mode == GAME_MODE_HUMAN_VS_AI) {
    /*
     * Choose which player the AI controls.
     */
    char ai_player_label[64];
    snprintf(ai_player_label, sizeof(ai_player_label), "AI plays as: Player %d",
             ai_player + 1);

    SetupButton btn_ai_player = {{x, y, SIDEBAR_W, BTN_H}, ai_player_label};

    draw_setup_button(btn_ai_player, false, true);

    if (is_button_clicked(btn_ai_player)) {
      ai_player = (ai_player == OMWESI_1) ? OMWESI_2 : OMWESI_1;
    }

    y += BTN_H + BTN_GAP;

    char ai_level_label[64];
    snprintf(ai_level_label, sizeof(ai_level_label), "AI level: %s",
             ai_level_name(ai_level));

    SetupButton btn_ai_level = {{x, y, SIDEBAR_W, BTN_H}, ai_level_label};

    draw_setup_button(btn_ai_level, false, true);

    if (is_button_clicked(btn_ai_level)) {

      ai_level = next_ai_level(ai_level);

      y += BTN_H + BTN_GAP;
    }
  } else if (game_mode == GAME_MODE_AI_VS_AI) {
    /*
     * Choose Player 1 AI Level.
     */
    char p1_label[64];
    snprintf(p1_label, sizeof(p1_label), "O1 AI: %s",
             ai_level_name(ai_vs_ai_level_p1));

    SetupButton btn_p1_ai = {{x, y, SIDEBAR_W, BTN_H}, p1_label};
    draw_setup_button(btn_p1_ai, false, true);

    if (is_button_clicked(btn_p1_ai)) {
      ai_vs_ai_level_p1 = next_ai_level(ai_vs_ai_level_p1);
    }

    y += BTN_H + BTN_GAP;

    /*
     * Choose Player 2 AI Level.
     */
    char p2_label[64];
    snprintf(p2_label, sizeof(p2_label), "O2 AI: %s",
             ai_level_name(ai_vs_ai_level_p2));

    SetupButton btn_p2_ai = {{x, y, SIDEBAR_W, BTN_H}, p2_label};

    draw_setup_button(btn_p2_ai, false, true);

    if (is_button_clicked(btn_p2_ai)) {
      ai_vs_ai_level_p2 = next_ai_level(ai_vs_ai_level_p2);
    }
    y += BTN_H + BTN_GAP;
  } else {
    DrawText("AI is disabled in Human vs Human", x, y + 4, 14, GRAY);
    y += BTN_H + BTN_GAP;
  }

  y += BTN_H + 12;

  /* ---- Instructions ---- */
  DrawText("Left-click pit:  +1 seed", x, y, 14, DARKGRAY);
  y += 18;
  DrawText("Right-click pit: -1 seed", x, y, 14, DARKGRAY);
  y += 18;
  DrawText("Shift+click:     +/-4 seeds", x, y, 14, DARKGRAY);
  y += 18;
  DrawText("Only gold-ringed pits are editable", x, y, 14, DARKGRAY);
  y += 26;

  /* ---- Start Game button ---- */
  bool both_valid = omweso_setup_is_valid(board);
  SetupButton btn_start = {{x, y, SIDEBAR_W, 40}, "START GAME"};

  draw_setup_button(btn_start, false, both_valid);

  if (both_valid && is_button_clicked(btn_start)) {
    start_clicked = true;
  }

  return start_clicked;
}

/* ================================================================
 * SETUP BOARD CLICK HANDLER
 * ================================================================ */
static void handle_setup_board_click(Board *board, Omwesi edit_target) {
  if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
      !IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
    return;
  }

  int mouse_x = GetMouseX();
  int mouse_y = GetMouseY();

  int step = IsKeyDown(KEY_LEFT_SHIFT) ? 4 : 1;

  for (int i = 0; i < AMASA_PER_PLAYER; i++) {
    int px, py;
    get_essa_position(edit_target, i, &px, &py);

    int dx = mouse_x - px;
    int dy = mouse_y - py;

    if (dx * dx + dy * dy <= PIT_RADIUS * PIT_RADIUS) {

      if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        board->empiki[edit_target][i] += step;
      } else if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
        board->empiki[edit_target][i] -= step;
        if (board->empiki[edit_target][i] < 0) {
          board->empiki[edit_target][i] = 0;
        }
      }

      return;
    }
  }
}

static float get_ai_think_delay(Omwesi mover) {
  if (game_mode == GAME_MODE_AI_VS_AI) {
    return 0.2f +
           (rand() % 300) / 1000.0f; // AI vs AI observation should be faster
  }

  AiLevel ai_level = get_ai_level_for_player(mover);

  float base;

  switch (ai_level) {
  case AI_LEVEL_BEGINNER:
    base = 1.6f;
    break;
  case AI_LEVEL_NOVICE:
    base = 1.3f;
    break;
  case AI_LEVEL_ADVANCED:
    base = 1.0f;
    break;
  case AI_LEVEL_EXPERT:
    base = 0.8f;
    break;

  default:
    base = 1.0f;
    break;
  }
  /*
   * Add a little randomness so the delay feels human.
   * Extra delay: 0.0 to 0.7 seconds
   */
  int extra_ms = rand() % 700;
  return base + (extra_ms / 1000.0f);
}

/* ================================================================
 * AI TURN HANDLER
 * ================================================================ */
static void handle_ai_turn(Board *board, char *last_move, size_t move_size,
                           char *last_result, size_t result_size) {

  bool ai_controls_current_turn = false;

  if (game_mode == GAME_MODE_HUMAN_VS_AI) {
    ai_controls_current_turn = (board->current_turn == ai_player);
  } else if (game_mode == GAME_MODE_AI_VS_AI) {
    ai_controls_current_turn = true;
  }

  /*
   * If AI doesn't control the current turn,
   * cancel any pending AI wait
   */
  if (!ai_controls_current_turn || animating || board->is_game_over) {
    ai_waiting_to_move = false;
    return;
  }

  Omwesi mover = board->current_turn;
  AiLevel level = get_ai_level_for_player(mover);

  // Start the thinking delay
  if (!ai_waiting_to_move) {
    ai_waiting_to_move = true;
    ai_wait_timer = 0.0f;
    ai_wait_duration = get_ai_think_delay(mover);

    snprintf(last_result, result_size, "AI Player %d is thinking...",
             mover + 1);
    return;
  }

  // Keep waiting until the thinking delay has passed.
  ai_wait_timer += GetFrameTime();

  if (ai_wait_timer < ai_wait_duration) {
    snprintf(last_result, result_size, "AI Player %d is  thinking...",
             mover + 1);
    return;
  }

  // The AI has finished thimkimg
  ai_waiting_to_move = false;

  AiMoveList moves;
  int move_count = ai_enumerate_moves(board, mover, &moves);

  if (move_count == 0) {
    board->is_game_over = true;
    board->winner = (mover == OMWESI_1) ? 2 : 1;
    snprintf(last_result, result_size, "AI Player %d has no legal moves",
             mover + 1);
    return;
  }

  AiMove move = ai_choose_move(board, mover, level);

  snprintf(last_move, move_size, "AI P%d Pit %d %s [%s]", ai_player + 1,
           move.pit_index + 1,
           move.direction == DIR_FORWARD ? "Forward" : "Reverse",
           ai_level_name(level));

  clear_hint();

  trace.count = 0;

  Tambula result =
      yesa_trace(board, mover, move.pit_index, move.direction, &trace);

  switch (result) {
  case MOVE_OK:
    snprintf(last_result, result_size, "AI move OK");
    start_animation();
    break;

  case GAME_OVER_GUWEDDEMU:
    snprintf(last_result, result_size, "GAME OVER!");
    start_animation();
    break;

  case GAME_OVER_BAKUSAZE:
    snprintf(last_result, result_size, "OKUSALA! Both heads captured!");
    start_animation();
    break;

  case GAME_OVER_AKAWUMBI:
    snprintf(last_result, result_size, "AKAWUMBI! Full set captured!");
    start_animation();
    break;

  case MOVE_ERR_NOT_TURN:
    snprintf(last_result, result_size, "AI error: not AI's turn");
    break;

  case MOVE_ERR_INVALID_PIT:
    snprintf(last_result, result_size, "AI error: invalid pit");
    break;

  case MOVE_ERR_EMPTY_PIT:
    snprintf(last_result, result_size, "AI error: pit has < 2 seeds");
    break;

  case MOVE_ERR_REVERSE_INVALID:
    snprintf(last_result, result_size, "AI error: invalid reverse move");
    break;

  default:
    snprintf(last_result, result_size, "AI error: unknown (%d)", result);
    break;
  }
}

static void clear_hint(void) {
  hint_visible = false;
  hint_text[0] = '\0';
}

/*
 * Compute a hint for the current human player.
 *
 * This uses the same AI simulation and scoring system,
 * but only does a 1 =-ply evaluation so it stays fast.
 */
static void compute_hint(const Board *board) {
  Omwesi omwesi = board->current_turn;

  AiMoveList move_list;
  int num_moves = ai_enumerate_moves(board, omwesi, &move_list);

  if (num_moves == 0) {
    snprintf(hint_text, sizeof(hint_text), "No legal moves available.");
    hint_visible = true;
    return;
  }

  int best_score = -1000000000;
  AiMove best_move = move_list.moves[0];
  AiMoveResult best_result;

  memset(&best_result, 0, sizeof(best_result));

  for (int i = 0; i < num_moves; i++) {
    AiMoveResult result = ai_simulate_move(board, omwesi, move_list.moves[i]);

    if (!result.valid) {
      continue;
    }

    int score = ai_score_move(&result, omwesi);

    if (score > best_score) {
      best_score = score;
      best_move = move_list.moves[i];
      best_result = result;
    }
  }

  hint_move = best_move;
  hint_visible = true;

  const char *dir_name =
      (best_move.direction == DIR_FORWARD) ? "Forward" : "Reverse";

  if (best_result.game_over && best_result.winner == (int)omwesi + 1) {
    snprintf(hint_text, sizeof(hint_text), "Hint: Pit %d %s wins the game!",
             best_move.pit_index + 1, dir_name);
  } else if (best_result.seeds_captured > 0) {
    snprintf(hint_text, sizeof(hint_text), "Hint: Pit %d %s captures %d seed%s",
             best_move.pit_index + 1, dir_name, best_result.seeds_captured,
             best_result.seeds_captured == 1 ? "" : "s");
  } else {
    snprintf(hint_text, sizeof(hint_text),
             "Hint: No capture found. Try Pit %d %s.", best_move.pit_index + 1,
             dir_name);
  }
}

/* ================================================================
 * MAIN
 * ================================================================ */
int main(void) {
  srand((unsigned int)time(NULL));

  InitWindow(WINDOW_W, WINDOW_H, "Omweso Engine Debugger");
  SetTargetFPS(60);

  Board board;

  /* Start in setup mode with a standard arrangement. */
  teka_omweso(&board);

  char last_move[64] = "";
  char last_result[64] = "";

  trace.count = 0;
  animating = false;
  anim_index = 0;
  anim_timer = 0.0f;

  debugger_state = STATE_SETUP;
  setup_edit_target = OMWESI_1;
  setup_p1_ready = false;
  setup_p2_ready = false;

  ai_waiting_to_move = false;

  while (!WindowShouldClose()) {

    /*
     * Check if Human is allowed to move.
     *
     * Human vs Human:
     *  The human controls both sides.
     *
     * Human vs AI:
     *  Human moves only when it is not the AI player's turn.
     *
     * AI vs AI
     *  Human just observes and doesn't move
     */
    bool human_turn = false;
    if (game_mode == GAME_MODE_HUMAN_VS_HUMAN) {
      human_turn = true;
    } else if (game_mode == GAME_MODE_HUMAN_VS_AI) {
      human_turn = (board.current_turn != ai_player);
    } else if (game_mode == GAME_MODE_AI_VS_AI) {
      human_turn = false;
    }

    /* =====================================================
       STATE SETUP
       ===================================================== */
    if (debugger_state == STATE_SETUP) {

      /* Handle board pit editing. */
      handle_setup_board_click(&board, setup_edit_target);

      /* Reset with R */
      if (IsKeyPressed(KEY_R)) {
        teka_omweso(&board);
        setup_p1_ready = false;
        setup_p2_ready = false;
      }

      BeginDrawing();
      ClearBackground(BEIGE);

      /* Draw the board with the editable player highlighted. */
      draw_board(&board, NULL, setup_edit_target);

      /*
       * Draw and handle the sidebar once.
       * This also handles the AI settings buttons.
       */
      bool start_requested = draw_and_handle_setup(&board);

      EndDrawing();

      /* Move to play state. */
      if (start_requested || IsKeyPressed(KEY_ENTER)) {
        if (omweso_setup_is_valid(&board)) {
          debugger_state = STATE_PLAY;
          board.current_turn = OMWESI_1;
          board.is_game_over = false;
          board.winner = 0;

          last_move[0] = '\0';
          last_result[0] = '\0';
          animating = false;
          trace.count = 0;

          ai_waiting_to_move = false;
          clear_hint();
        }
      }

      continue;
    }

    /* =====================================================
       STATE PLAY
       ===================================================== */

    /* Allow spacebar to skip the animation */
    if (IsKeyPressed(KEY_SPACE)) {
      animating = false;
    }

    if (IsKeyPressed(KEY_H) && !animating && !board.is_game_over &&
        human_turn) {
      compute_hint(&board);
    }

    /* Advance the animation */
    if (animating) {
      anim_timer += GetFrameTime();

      if (anim_timer >= anim_delay) {
        anim_timer = 0.0f;
        anim_index++;

        if (anim_index >= trace.count) {
          animating = false;
          anim_index = trace.count - 1;
        }
      }
    }

    /* Reset board and return to setup */
    if (IsKeyPressed(KEY_R)) {
      teka_omweso(&board);
      last_move[0] = '\0';
      last_result[0] = '\0';
      animating = false;
      anim_index = 0;
      anim_timer = 0.0f;
      trace.count = 0;

      ai_waiting_to_move = false;
      clear_hint();

      debugger_state = STATE_SETUP;
      setup_edit_target = OMWESI_1;
      setup_p1_ready = false;
      setup_p2_ready = false;
      continue;
    }

    /*
     * Toggle animation speed
     *
     * Normal speed: 0.25 seconds per step
     * Fast speed: 0.08 seconds per step
     */
    if (IsKeyPressed(KEY_F)) {
      if (anim_delay > 0.12f) {
        anim_delay = 0.08f;
      } else {
        anim_delay = 0.25f;
      }
    }

    /*
     * If this is the AI's turn, let the AI play.
     */
    handle_ai_turn(&board, last_move, sizeof(last_move), last_result,
                   sizeof(last_result));

    /* Handle mouse input only when not animating and human's turn */
    if (!animating && human_turn) {
      if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ||
          IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {

        int mouse_x = GetMouseX();
        int mouse_y = GetMouseY();

        for (int p = 0; p < 2; p++) {
          for (int i = 0; i < AMASA_PER_PLAYER; i++) {
            int px, py;
            get_essa_position((Omwesi)p, i, &px, &py);

            int dx = mouse_x - px;
            int dy = mouse_y - py;

            if (dx * dx + dy * dy <= PIT_RADIUS * PIT_RADIUS) {

              if (board.is_game_over) {
                snprintf(last_result, sizeof(last_result),
                         "Game over. Press R to reset.");
                goto done_click;
              }

              if ((Omwesi)p != board.current_turn) {
                snprintf(last_result, sizeof(last_result),
                         "Not Player %d's turn", p + 1);
                goto done_click;
              }

              Entambula dir = IsMouseButtonPressed(MOUSE_BUTTON_LEFT)
                                  ? DIR_FORWARD
                                  : DIR_REVERSE;

              snprintf(last_move, sizeof(last_move), "P%d Pit %d %s", p + 1,
                       i + 1, dir == DIR_FORWARD ? "Forward" : "Reverse");
              clear_hint();

              trace.count = 0;

              Tambula result =
                  yesa_trace(&board, board.current_turn, i, dir, &trace);

              switch (result) {
              case MOVE_OK:
                snprintf(last_result, sizeof(last_result), "OK");
                start_animation();
                break;

              case GAME_OVER_GUWEDDEMU:
                snprintf(last_result, sizeof(last_result), "GAME OVER!");
                start_animation();
                break;

              case GAME_OVER_BAKUSAZE:
                snprintf(last_result, sizeof(last_result),
                         "OKUSALA! Both heads!");
                start_animation();
                break;

              case GAME_OVER_AKAWUMBI:
                snprintf(last_result, sizeof(last_result),
                         "AKAWUMBI! Full set!");
                start_animation();
                break;

              case MOVE_ERR_NOT_TURN:
                snprintf(last_result, sizeof(last_result), "Not your turn");
                break;

              case MOVE_ERR_INVALID_PIT:
                snprintf(last_result, sizeof(last_result), "Invalid pit");
                break;

              case MOVE_ERR_EMPTY_PIT:
                snprintf(last_result, sizeof(last_result), "Pit has < 2 seeds");
                break;

              case MOVE_ERR_REVERSE_INVALID:
                snprintf(last_result, sizeof(last_result),
                         "Invalid reverse move");
                break;

              default:
                snprintf(last_result, sizeof(last_result), "Unknown (%d)",
                         result);
                break;
              }

              goto done_click;
            }
          }
        }

      done_click:;
      }
    }

    BeginDrawing();
    ClearBackground(BEIGE);

    const Board *render_board;
    const MoveStep *active_step;

    if (animating && anim_index >= 0 && anim_index < trace.count) {
      render_board = &trace.steps[anim_index].snapshot;
      active_step = &trace.steps[anim_index];
    } else {
      render_board = &board;
      active_step = NULL;
    }

    draw_board(render_board, active_step, -1);
    if (hint_visible && !animating && !board.is_game_over && human_turn) {
      draw_pit_highlight(board.current_turn, hint_move.pit_index, GREEN);
      DrawText(hint_text, 20, 100, 16, DARKGREEN);
      DrawText("Press H for another hint", 20, 120, 14, GRAY);
    }
    draw_step_text(active_step);
    draw_info(render_board, last_move, last_result);

    /* Show AI status during play */
    if (game_mode == GAME_MODE_HUMAN_VS_AI) {
      char ai_text[128];
      snprintf(ai_text, sizeof(ai_text), "AI: Player %d, %s", ai_player + 1,
               ai_level_name(ai_level));
      DrawText(ai_text, 20, 75, 16, DARKGRAY);
    } else if (game_mode == GAME_MODE_AI_VS_AI) {
      char ai_text[160];

      snprintf(ai_text, sizeof(ai_text), "AI vs AI: O1 %s | O2 %s",
               ai_level_name(ai_vs_ai_level_p1),
               ai_level_name(ai_vs_ai_level_p2));

      DrawText(ai_text, 20, 75, 16, DARKGRAY);
    }

    EndDrawing();
  }

  CloseWindow();
  return 0;
}
