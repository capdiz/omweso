#include "imgui.h"
#include "raylib.h"
#include "rlImGui.h"
#include <cerrno>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <string.h>

extern "C"
{
#include "ai_engine.h"
#include "omweso_engine.h"
}

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

/* ===================
 * UI CONFIGS
 * =================== */
static const int WINDOW_W = 1250;
static const int WINDOW_H = 820;
static const int SERVER_PORT = 8080;

static const int PIT_RADIUS = 28;
static const int SEED_RADIUS = 5;
static const int BOARD_X = 100;
static const int BOARD_Y = 120;
static const int CELL_W = 90;
static const int CELL_H = 80;

/* ======================
 * ANIMATION VARIABLES
 * ======================*/
static MoveTrace trace;
static bool animating = false;
static int anim_index = 0;
static float anim_timer = 0.0f;
static float anim_delay = 0.25f;

static Board pending_board;
static bool have_pending_board = false;

/*
 * Client application states.
 *
 * MAIN_MENU:
 *  Play Online
 *  Plal Local
 *  AI vs AI
 *  Quit
 *
 * ONLINE_LOBBY:
 *  Connected to server
 *  Waiting for opponent
 *  Option to play AI if no human is available
 *
 * SETUP:
 *  Okuteeka arrangement screen
 *
 * PLAY:
 *  Actual game
 *
 * INTERRUPT:
 *  Popup when server asks whether to switch from AI to human
 *
 */
enum class ClientState
{
  MAIN_MENU,
  ONLINE_LOBBY,
  SETUP,
  PLAY,
  INTERRUPT
};

static ClientState client_state = ClientState::MAIN_MENU;

static Board board;
static bool have_board = false;
static bool in_ai_match = false;

static std::string interrupt_message;

static Omwesi my_player = OMWESI_1;
static bool ai_match = false;
static bool online_waiting = false;
static bool ai_is_thinking = false;
static std::string step_narration = "";

static std::string status_log;
static std::string last_ai_move;

static int seeds_in_hand = 0;

/* =====================
 * NETWORK STATE
 * ===================== */
static int server_fd = -1;
static char recv_buf[4096];
static int recv_len = 0;

static void log_line(const std::string &line)
{
  status_log += line;
  status_log += "\n";

  if (status_log.size() > 12000)
  {
    status_log.erase(0, status_log.size() - 8000);
  }
}

static void send_line(const std::string &line)
{
  if (server_fd < 0)
    return;

  std::string msg = line + "\n";
  send(server_fd, msg.c_str(), msg.size(), 0);
  log_line("> " + line);
}

/* ===============================
 * BOARD PARSING
 *
 * Server format:
 *  BOARD:<turn>:s0,s1,...,s31
 *
 *  turn:
 *  1 = OMWESI_1
 *  2 = OMWESI_2
 *  ===============================*/
static bool parse_board_message(const char *line, Board *out)
{
  if (strncmp(line, "BOARD:", 6) != 0)
    return false;

  const char *p = line + 6;
  int turn = atoi(p);

  const char *colon = strchr(p, ':');
  if (!colon)
    return false;

  const char *q = colon + 1;

  Board b{};
  b.current_turn = (turn == 1) ? OMWESI_1 : OMWESI_2;
  b.is_game_over = false;
  b.winner = 0;

  for (int side = 0; side < 2; side++)
  {
    for (int i = 0; i < AMASA_PER_PLAYER; i++)
    {
      b.empiki[side][i] = atoi(q);

      const char *comma = strchr(q, ',');
      if (comma)
        q = comma + 1;
    }
  }
  *out = b;
  return true;
}

static void reset_client_game_state()
{
  animating = false;
  anim_index = 0;
  anim_timer = 0.0f;
  trace.count = 0;
  have_pending_board = false;
  last_ai_move.clear();

  ai_is_thinking = false;
  step_narration = "";
  seeds_in_hand = 0;
}

static void apply_pending_board()
{
  if (have_pending_board)
  {
    board = pending_board;
    have_board = true;
    have_pending_board = false;
  }
}

static void start_animation()
{
  if (trace.count > 0)
  {
    animating = true;
    anim_index = 0;
    anim_timer = 0.0f;
  }
}

static void update_animation()
{
  if (!animating)
  {
    step_narration = "";
    seeds_in_hand = 0;
    return;
  }

  /* Space skips the animation. */
  if (IsKeyPressed(KEY_SPACE))
  {
    animating = false;
    apply_pending_board();
    step_narration = "";
    seeds_in_hand = 0;
    return;
  }

  anim_timer += GetFrameTime();

  if (anim_timer >= anim_delay)
  {
    anim_timer = 0.0f;
    anim_index++;

    if (anim_index >= trace.count)
    {
      animating = false;
      apply_pending_board();
      step_narration = "";
    }
  }

  /*
   * Generate narration based on the current animation steo.
   */
  if (animating && anim_index < trace.count)
  {
    const MoveStep &step = trace.steps[anim_index];
    switch (step.type)
    {
    case STEP_PICK:
      step_narration = "Picking " + std::to_string(step.seeds) + " seeds...";
      break;
    case STEP_DROP:
      step_narration = "Dropping 1 seed";
      break;
    case STEP_CAPTURE:
      step_narration = "Capturing " + std::to_string(step.seeds) + " seeds!";
      break;
    case STEP_RELAY_PICKUP:
      step_narration =
          "Relay! Picking up " + std::to_string(step.seeds) + " seeds...";
      break;
    default:
      step_narration = "";
      break;
    }
  }
}

static void disconnect_from_server()
{
  if (server_fd >= 0)
  {
    close(server_fd);
    server_fd = -1;
  }

  recv_len = 0;
  online_waiting = false;
  in_ai_match = false;
  ai_match = false;

  reset_client_game_state();

  log_line("[client] disconnected");
}

/*
 * Handle:
 * AI_MOVE:<pit_1_based>:<F|R>:<result_code>
 *
 * The server has already the move.
 * We replay it locally so the user can watch it.
 */
static void handle_ai_move_message(const char *line)
{
  last_ai_move = line;

  if (!have_board)
    return;

  int pit_one_based = 0;
  char dir_char = 'F';
  int result_code = 0;

  if (sscanf(line, "AI_MOVE:%d:%c:%d", &pit_one_based, &dir_char,
             &result_code) != 3)
  {
    return;
  }

  int pit_index = pit_one_based - 1;

  Entambula dir =
      (dir_char == 'R' || dir_char == 'r') ? DIR_REVERSE : DIR_FORWARD;

  /*
   * In a Human vs Server AI match, the AI is the opponent of the local human
   * player
   */
  Omwesi mover = (my_player == OMWESI_1) ? OMWESI_2 : OMWESI_1;

  Board temp = board;
  temp.current_turn = mover;

  trace.count = 0;

  Tambula result = yesa_trace(&temp, mover, pit_index, dir, &trace);

  bool rejected =
      (result == MOVE_ERR_NOT_TURN || result == MOVE_ERR_INVALID_PIT ||
       result == MOVE_ERR_EMPTY_PIT || result == MOVE_ERR_REVERSE_INVALID);

  if (!rejected)
  {
    /*
     * Use the locally simulated board as a fallback.
     *
     * If the authoritative BOARD message arrives from the server,
     * it overwrites the pending board.
     */
    pending_board = temp;
    have_pending_board = true;

    start_animation();
  }
}

/* ==========================
 * SERVER MESSAGE HANDLER
 * ==========================*/
static void process_server_message(const char *line)
{
  log_line(std::string("< ") + line);

  if (strcmp(line, "AI_THINKING") == 0)
  {
    ai_is_thinking = true;
    return;
  }

  if (strcmp(line, "WELCOME") == 0)
  {
    /*
     * Slice 1 still auto-selects Kabalega.
     * A full character selection screen comes later.
     */
    send_line("SELECT_CHAR:1");
    return;
  }

  if (strncmp(line, "WAITING", 7) == 0)
  {
    online_waiting = true;
    return;
  }

  if (strncmp(line, "MATCH_FOUND_AI", 14) == 0)
  {
    in_ai_match = true;
    ai_match = true;
    online_waiting = false;
    return;
  }

  if (strncmp(line, "MATCH_FOUND", 11) == 0)
  {
    in_ai_match = false;
    ai_match = false;
    online_waiting = false;
    return;
  }

  if (strncmp(line, "GAME_START:", 11) == 0)
  {
    int first = atoi(line + 11);

    /*
     * Server convention:
     *  GAME_START:1 -> you go first -> OMWESI_1
     *  GAME_START:0 -> you go second -> OMWESI_2
     */
    my_player = (first == 1) ? OMWESI_1 : OMWESI_2;

    reset_client_game_state();

    client_state = ClientState::PLAY;
    return;
  }

  if (strncmp(line, "BOARD:", 6) == 0)
  {
    Board parsed;
    if (parse_board_message(line, &parsed))
    {
      /*
       * If we are animating, do not interrupt the animation.
       * Store the authoritative board and apply it after the animation
       * finishes. */
      if (animating || have_pending_board)
      {
        pending_board = parsed;
        have_pending_board = true;
      }
      else
      {
        board = parsed;
        have_board = true;
      }
    }
    return;
  }

  if (strncmp(line, "AI_MOVE:", 8) == 0)
  {
    ai_is_thinking = false;
    handle_ai_move_message(line);
    return;
  }

  if (strncmp(line, "INTERRUPT:", 10) == 0)
  {
    /*
     * Server only sends this when playing with AI or a real human player has
     * connected
     *
     * The client enters an interrupt state and waits for the human to accept or
     * decline.
     */
    if (in_ai_match && client_state == ClientState::PLAY)
    {
      animating = false;
      apply_pending_board();

      interrupt_message = line + 10;
      client_state = ClientState::INTERRUPT;
    }
    else
    {
      log_line("[client] INTERRUPT ignored: not in AI play");
    }
    return;
  }
}

/*==========================
 * NON-BLOCKING NETWORK POLL
 *
 * Called every frame so the UI never freezes.
 * ===================================== */
static void poll_network()
{
  if (server_fd < 0)
    return;

  int bytes =
      recv(server_fd, recv_buf + recv_len, sizeof(recv_buf) - recv_len - 1, 0);

  if (bytes > 0)
  {
    recv_len += bytes;
    recv_buf[recv_len] = '\0';

    char *read_ptr = recv_buf;
    char *newline;

    while ((newline = strchr(read_ptr, '\n')) != NULL)
    {
      *newline = '\0';
      process_server_message(read_ptr);
      read_ptr = newline + 1;
    }

    int remaining = recv_len - (int)(read_ptr - recv_buf);
    memmove(recv_buf, read_ptr, remaining);
    recv_len = remaining;
    recv_buf[recv_len] = '\0';
  }
  else if (bytes == 0)
  {
    disconnect_from_server();
  }
  else
  {
    if (errno != EAGAIN && errno != EWOULDBLOCK)
    {
      disconnect_from_server();
    }
  }
}

static bool connect_to_server(const char *ip)
{
  server_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (server_fd < 0)
  {
    log_line("[client] socket failed");
    return false;
  }

  struct sockaddr_in addr;
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_port = htons(SERVER_PORT);
  inet_pton(AF_INET, ip, &addr.sin_addr);

  /*
   * For slice 1, connect is blocking
   * This is fine for localhost testing.
   * Later we can make connnect non-blocking too.
   */
  if (connect(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0)
  {
    close(server_fd);
    server_fd = -1;
    log_line("[client] connect failed");
    return false;
  }

  int flags = fcntl(server_fd, F_GETFL, 0);
  fcntl(server_fd, F_SETFL, flags | O_NONBLOCK);

  recv_len = 0;
  log_line(std::string("[client] connected to ") + ip);

  send_line("START_NEW");
  return true;
}

/* =================================
 * BOARD RENDERING
 *
 * We port our visual debugger board.
 * Full animation and setup screen come in later slices
 * ====================================*/
static void get_essa_position(Omwesi omwesi, int pit, int *x, int *y)
{
  int row, col;
  if (omwesi == OMWESI_1)
  {
    if (pit < 8)
    {
      row = 0;
      col = 7 - pit;
    }
    else
    {
      row = 1;
      col = pit - 8;
    }
  }
  else
  {
    if (pit < 8)
    {
      row = 3;
      col = pit;
    }
    else
    {
      row = 2;
      col = 15 - pit;
    }
  }

  *x = BOARD_X + col * CELL_W + CELL_W / 2;
  *y = BOARD_Y + row * CELL_H + CELL_H / 2;
}

static void draw_pit_highlight(Omwesi omwesi, int pit, Color color)
{
  int px, py;
  get_essa_position(omwesi, pit, &px, &py);

  /* Outer glow */
  DrawCircle(px, py, PIT_RADIUS + 8, Fade(color, 0.25f));
  /* Inner glow */
  DrawCircle(px, py, PIT_RADIUS + 5, Fade(color, 0.4f));
  /* Two thick rings for visibility */
  DrawCircleLines(px, py, PIT_RADIUS + 5, color);
  DrawCircleLines(px, py, PIT_RADIUS + 6, color);
  DrawCircleLines(px, py, PIT_RADIUS + 7, Fade(color, 0.06f));
}

static void draw_seeds_simple(int cx, int cy, int count)
{
  if (count <= 0)
    return;
  ;

  if (count <= 12)
  {
    for (int i = 0; i < count; i++)
    {
      float angle = (i * 360.0f) / count;
      float rad = angle * DEG2RAD;
      float dist = (count <= 4) ? 6.0f : 14.0f;

      int sx = cx + (int)(dist * cosf(rad));
      int sy = cy + (int)(dist * sinf(rad));

      DrawCircle(sx, sy, SEED_RADIUS, DARKBROWN);
      DrawCircle(sx, sy, SEED_RADIUS - 1, BROWN);
    }
  }
  else
  {
    DrawCircle(cx, cy, PIT_RADIUS - 8, DARKBROWN);

    char text[16];
    snprintf(text, sizeof(text), "%d", count);

    int w = MeasureText(text, 16);
    DrawText(text, cx - w / 2, cy - 8, 16, WHITE);
  }
}

static void draw_board_view(const Board *b, const MoveStep *step)
{
  DrawRectangle(BOARD_X - 20, BOARD_Y - 20, 8 * CELL_W + 40, 4 * CELL_H + 40,
                DARKBROWN);
  DrawRectangle(BOARD_X - 15, BOARD_Y - 15, 8 * CELL_W + 30, 4 * CELL_H + 30,
                BROWN);

  for (int p = 0; p < 2; p++)
  {
    for (int i = 0; i < AMASA_PER_PLAYER; i++)
    {
      int px, py;
      get_essa_position((Omwesi)p, i, &px, &py);

      Color pit_color = (p == OMWESI_1) ? DARKBLUE : DARKPURPLE;

      if (b && b->current_turn == (Omwesi)p && b->empiki[p][i] >= 2)
      {
        pit_color = (p == OMWESI_1) ? BLUE : PURPLE;
      }

      DrawCircle(px, py, PIT_RADIUS, pit_color);
      DrawCircleLines(px, py, PIT_RADIUS, BLACK);

      int seeds = b ? b->empiki[p][i] : 2;
      draw_seeds_simple(px, py, seeds);

      char label[8];
      snprintf(label, sizeof(label), "%d", i + 1);
      int w = MeasureText(label, 12);
      DrawText(label, px - w / 2, py + PI + 4, 12, LIGHTGRAY);
    }
  }

  // Show where seeds were picked from
  if (animating && anim_index > 0)
  {
    for (int t = 0; t < anim_index && t < trace.count; t++)
    {
      const MoveStep &trail_step = trace.steps[t];
      if (trail_step.type == STEP_PICK ||
          trail_step.type == STEP_RELAY_PICKUP)
      {
        int tx, ty;
        get_essa_position(trail_step.player, trail_step.pit, &tx, &ty);

        DrawCircleLines(tx, ty, PIT_RADIUS + 3, Fade(GOLD, 0.3f));
        DrawCircleLines(tx, ty, PIT_RADIUS + 4, Fade(GOLD, 0.2f));
      }
    }
  }

  if (step == NULL)
    return;

  switch (step->type)
  {
  case STEP_PICK:
  {
    draw_pit_highlight(step->player, step->pit, GOLD);
    break;
  }

  case STEP_DROP:
  {
    draw_pit_highlight(step->player, step->pit, GREEN);
    break;
  }

  case STEP_CAPTURE:
  {
    draw_pit_highlight(step->player, step->pit, RED);
    if (step->pit2 >= 0)
    {
      draw_pit_highlight(step->player, step->pit2, RED);
    }
    break;
  }

  case STEP_RELAY_PICKUP:
  {
    draw_pit_highlight(step->player, step->pit, ORANGE);
    break;
  }

  case STEP_END:
  case STEP_NONE:
  default:
    break;
  }
}

static void handle_board_click()
{
  if (client_state != ClientState::PLAY)
    return;

  if (!have_board)
    return;

  if (animating || have_pending_board)
    return;

  if (board.current_turn != my_player)
    return;

  if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
      !IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
  {
    return;
  }

  int mx = GetMouseX();
  int my = GetMouseY();

  for (int i = 0; i < AMASA_PER_PLAYER; i++)
  {
    int px, py;
    get_essa_position(my_player, i, &px, &py);

    int dx = mx - px;
    int dy = my - py;

    if (dx * dx + dy * dy <= PIT_RADIUS * PIT_RADIUS)
    {
      if (board.empiki[my_player][i] < 2)
        return;

      Entambula dir = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ? DIR_FORWARD : DIR_REVERSE;

      /*
       * Generate local trace for animation BEFORE sending to server.
       * This is exactly what visual_debug does.
       * The server's BOARD response will overwrite pending_board
       * when it arrives, ensuring we stay in sync.
       */
      Board temp = board;
      temp.current_turn = my_player;
      trace.count = 0;

      Tambula result = yesa_trace(&temp, my_player, i, dir, &trace);

      bool rejected =
          (result == MOVE_ERR_NOT_TURN || result == MOVE_ERR_INVALID_PIT ||
           result == MOVE_ERR_EMPTY_PIT || result == MOVE_ERR_REVERSE_INVALID);

      if (!rejected)
      {
        pending_board = temp;
        have_pending_board = true;
        start_animation();
      }

      /* Send to server */
      char dir_char = (dir == DIR_FORWARD) ? 'F' : 'R';
      char msg[64];
      snprintf(msg, sizeof(msg), "MOVE:%d:%c", i + 1, dir_char);
      send_line(msg);
      return;
    }
  }
}

/* ===========================
 * UI WINDOWS
 * ===========================*/
static void draw_main_menu(bool *quit_requested)
{
  ImGui::SetNextWindowSize(ImVec2(460, 420));
  ImGui::SetNextWindowPos(
      ImVec2(WINDOW_W / 2.0f - 230.0f, WINDOW_H / 2.0f - 210.0f),
      ImGuiCond_Once);

  ImGui::Begin("Omweso", nullptr,
               ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
                   ImGuiWindowFlags_NoMove);

  ImGui::Text("Omweso: Jangu Ttwese");
  ImGui::Text("It's Half time");
  ImGui::Separator();
  ImGui::Spacing();

  if (ImGui::Button("Play Online", ImVec2(-1, 48)))
  {
    if (connect_to_server("127.0.0.1"))
    {
      client_state = ClientState::ONLINE_LOBBY;
    }
  }

  ImGui::Spacing();
  ImGui::TextDisabled("Play Local vs AI - next slice");
  ImGui::TextDisabled("AI vs AI Spectator - next slice");
  ImGui::TextWrapped(
      "Local modes still live in visual_debug. "
      "This first desktop slice focuses on online play and server AI.");

  ImGui::Spacing();

  if (ImGui::Button("Quit", ImVec2(-1, 42)))
  {
    *quit_requested = true;
  }

  ImGui::End();
}

static void draw_online_lobby()
{
  ImGui::SetNextWindowSize(ImVec2(620, 520));
  ImGui::SetNextWindowPos(
      ImVec2(WINDOW_W / 2.0f - 310.0f, WINDOW_H / 2.0f - 260.0f),
      ImGuiCond_Once);

  ImGui::Begin("Akagango - Waiting Area", nullptr,
               ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
                   ImGuiWindowFlags_NoMove);

  ImGui::TextWrapped("You're a chief waiting to meet the King. Play a game of "
                     "Omweso while you wait to be summoned");

  ImGui::Separator();

  if (online_waiting)
  {
    ImGui::Text(
        "No human opponent yet. Play against the dearly departed spirits");

    if (ImGui::Button("Beginner", ImVec2(140, 36)))
      send_line("PLAY_AI:0");
    ImGui::SameLine();
    if (ImGui::Button("Novice", ImVec2(140, 36)))
      send_line("PLAY_AI:1");
    ImGui::SameLine();
    if (ImGui::Button("Advanced", ImVec2(140, 36)))
      send_line("PLAY_AI:2");
    ImGui::SameLine();
    if (ImGui::Button("Expert", ImVec2(140, 36)))
      send_line("PLAY_AI:3");
  }
  else
  {
    ImGui::Text("Connecting / waiting for server...");
  }

  ImGui::Separator();
  ImGui::TextWrapped("%s", status_log.c_str());

  ImGui::Separator();

  if (ImGui::Button("Back", ImVec2(120, 36)))
  {
    disconnect_from_server();
    client_state = ClientState::MAIN_MENU;
  }

  ImGui::End();
}

static void draw_play_panel()
{
  ImGui::SetNextWindowSize(ImVec2(360, 240));
  ImGui::SetNextWindowPos(ImVec2(20, 20), ImGuiCond_Once);

  ImGui::Begin("Game", nullptr, ImGuiWindowFlags_NoCollapse);

  const char *turn = (board.current_turn == OMWESI_1) ? "Omwesi 1" : "Omwesi 2";

  ImGui::Text("Turn: %s", turn);
  ImGui::Text("You are: Omwesi %d", (int)my_player + 1);
  ImGui::Text("Mode: %s",
              in_ai_match ? "Human vs Server AI" : "Human vs Human");

  if (!last_ai_move.empty())
  {
    ImGui::TextWrapped("Last AI move: %s", last_ai_move.c_str());
  }

  ImGui::Separator();
  ImGui::TextWrapped("Left-click: forward. Right-click: reverse.");

  if (ImGui::Button("Disconnect", ImVec2(-1, 34)))
  {
    disconnect_from_server();
    client_state = ClientState::MAIN_MENU;
  }

  ImGui::End();
}

static void draw_interrupt_screen()
{
  ImGui::SetNextWindowSize(ImVec2(520, 240));
  ImGui::SetNextWindowPos(
      ImVec2(WINDOW_W / 2.0f - 260.0f, WINDOW_H / 2.0f - 120.0f),
      ImGuiCond_Always);

  ImGui::Begin("New Player Connected", nullptr,
               ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
                   ImGuiWindowFlags_NoMove);

  ImGui::TextWrapped("A real player has connected to the server.");
  ImGui::Spacing();

  if (!interrupt_message.empty())
  {
    ImGui::TextWrapped("%s", interrupt_message.c_str());
    ImGui::Spacing();
  }

  ImGui::TextWrapped("You are currently playing the server AI. "
                     "Do you want to continue against the AI, "
                     "or accept a match against the new human player?");

  ImGui::Spacing();
  ImGui::Separator();
  ImGui::Spacing();

  if (ImGui::Button("Accept Human Match", ImVec2(220, 44)))
  {
    send_line("ACCEPT_INTERRUPT");

    /*
     * The server will now pair us with the new human player.
     * We wait for MATCH_FDOUND, GAME_START, and Board
     */
    in_ai_match = false;
    ai_match = false;
    client_state = ClientState::ONLINE_LOBBY;
  }

  ImGui::SameLine();

  if (ImGui::Button("Continue vs AI", ImVec2(220, 44)))
  {
    send_line("DECLINE_INTERRUPT");

    // Continue with AI match
    client_state = ClientState::PLAY;
  }
  ImGui::End();
}

int main()
{

  InitWindow(WINDOW_W, WINDOW_H, "Omweso Desktop Client");
  SetTargetFPS(60);

  /* Initialize Dear ImGui for Raylib */
  rlImGuiSetup(true);

  teka_omweso(&board);
  have_board = true;

  bool quit_requested = false;

  while (!WindowShouldClose() && !quit_requested)
  {
    poll_network();
    handle_board_click();
    update_animation();

    BeginDrawing();
    ClearBackground(Color{245, 238, 220, 255});

    const Board *render_board = &board;
    const MoveStep *active_step = NULL;

    if (animating && anim_index >= 0 && anim_index < trace.count)
    {
      render_board = &trace.steps[anim_index].snapshot;
      active_step = &trace.steps[anim_index];
    }

    draw_board_view(render_board, active_step);

    if (animating && anim_index > 0)
    {
      for (int t = 0; t < anim_index && t < trace.count; t++)
      {
        const MoveStep &trail_step = trace.steps[t];
        if (trail_step.type == STEP_DROP || trail_step.type == STEP_PICK)
        {
          int tx, ty;
          get_essa_position(trail_step.player, trail_step.pit, &tx, &ty);
          DrawCircle(tx, ty, 4, Fade(WHITE, 0.4f));
        }
      }
    }

    if (!step_narration.empty())
    {
      DrawText(step_narration.c_str(), BOARD_X, BOARD_Y - 40, 24, DARKBROWN);
    }

    if (ai_is_thinking)
    {
      DrawRectangle(WINDOW_W / 2 - 200, 40, 400, 50, Fade(BLACK, 0.6f));
      DrawText("Opponent is counting....", WINDOW_W / 2 - 180, 55, 20, GOLD);
    }

    rlImGuiBegin();

    switch (client_state)
    {
    case ClientState::MAIN_MENU:
      draw_main_menu(&quit_requested);
      break;

    case ClientState::ONLINE_LOBBY:
      draw_online_lobby();
      break;

    case ClientState::SETUP:
      /*
       * The Okuteeka setup screen will be added later.
       */
      draw_online_lobby();
      break;

    case ClientState::PLAY:
      draw_play_panel();
      break;

    case ClientState::INTERRUPT:
      draw_interrupt_screen();
      break;
    }

    rlImGuiEnd();

    EndDrawing();
  }

  disconnect_from_server();

  rlImGuiShutdown();
  CloseWindow();

  return 0;
}
