// Author: Maurice Kusasirwa
// AI used for referencs only, just as we used stackoverflow site back in the
// day
#include "ai_engine.h"
#include "http_parser.h"
#include "omweso_engine.h"
#include "player.h"
#include <arpa/inet.h>
#include <asm-generic/errno-base.h>
#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define PORT 8080
#define BACKLOG 5
#define BUFFER_SIZE 1024
#define MAX_PLAYER_SELECTION 2

Board game_board;

bool is_ai_match = false;
int ai_match_human_fd = -1;
AiLevel current_ai_level = AI_LEVEL_NOVICE;

const char *default_user_names[12] = {
    "Kabalega", "Mwanga",  "Chwa",   "Ruhinda rwa Njunaki",
    "Kahaya",   "Olimi",   "Duhaga", "Jjunju",
    "Ttembo",   "Lubanga", "Kilak",  "Lubongo"};

const char *demi_gods[6] = {"Ggulu",    "Musoke",  "Mukasa",
                            "Kiwanuka", "Lukenge", "Kibuuka"};

// using volatile to tell compiler not to cache this in a register but read from
// memeory
volatile sig_atomic_t running = 1;

// -------------------
// function prototypes
// -------------------

// Signal handling.
void handle_sigint(int sig);

// Network communication utilities
ssize_t send_all(int fd, const void *buf, size_t len);

// int initiate_player(int player_fd, const char *default_user_names[]);
// void process_player_input(Player *player, Player *opponent, char *buffer,
//                           ssize_t bytes);

// Recalculate max_fd whenever sockets change
int get_max_fd(int server_fd, Player *p1, Player *p2);

// Reset client's strcu and remove from watchlist
void reset_client(Player *player, fd_set *master_fds);

// Handle a player disconnecting mid-session
void handle_disconnect(Player *leaving, Player *opponent, fd_set *master_fds);

// Check if players are ready and transition them to game play
void check_and_start_play(Player *p1, Player *p2);

// Process incoming input based onthe client's current state
void process_player_input(Player *player, Player *opponent, char *buffer,
                          ssize_t bytes, fd_set *master_fds);

// Send protocol message to connected client
void send_protocol_msg(int fd, const char *frmt, ...);

// Execute the AI's turn and sends the result to the human client.
void execute_ai_turn(int human_fd);

int main() {
  // Configure signal action
  struct sigaction sa;
  sa.sa_handler = handle_sigint;
  sigemptyset(&sa.sa_mask);
  sa.sa_flags = 0;

  if (sigaction(SIGINT, &sa, NULL) == -1) {
    perror("sigaction");
    exit(EXIT_FAILURE);
  }

  int server_fd;

  // Prepare the server to accept incoming connections. socket is like phone
  // waiting for connections Create a TCP socket or we could use fancy name of
  // internet (AF_INET) stream (SOCK_STREAM) socket this returns a file
  // descriptor which is a small integer
  server_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (server_fd < 0) {
    perror("error");
    exit(EXIT_FAILURE);
  }

  // Allow port reuse (prevents "Address already in use" during testing)
  int opt = 1;
  setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

  // Configure local address

  struct sockaddr_in server_addr;
  memset(&server_addr, 0, sizeof(server_addr));
  server_addr.sin_family = AF_INET;         // set address family to AF_INET
  server_addr.sin_addr.s_addr = INADDR_ANY; // Bind to all interfaces
  server_addr.sin_port = htons(PORT);       // host to network short (htons)

  // Bind socket to address
  // It's like telling other people your phone number so they can call you
  if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) <
      0) {
    perror("bind error");
    close(server_fd);
    exit(EXIT_FAILURE);
  }

  // listening for incoming connections
  // more like having a ringtone so you can hear when you're being called
  if (listen(server_fd, BACKLOG) < 0) {
    perror("listen");
    close(server_fd);
    exit(EXIT_FAILURE);
  }

  printf("[SERVER] Listening on port %d. Press cltr+c to exit\n", PORT);

  // Initialize Players
  Player player1 = {-1, STATE_NEW, 0, 0};
  Player player2 = {-1, STATE_NEW, 0, 1};

  // Initialize fd_set
  fd_set master_fds;
  FD_ZERO(&master_fds);
  FD_SET(server_fd, &master_fds);
  int max_fd = server_fd;

  // accept loop
  while (running) {
    fd_set read_fds = master_fds; // make a copy of master_fds
    // listen for any incoming activities sent to list of file descriptors which
    // is our copy of master_fds, read_fds
    int activity = select(max_fd + 1, &read_fds, NULL, NULL, NULL);
    if (activity < 0) {
      if (errno == EINTR)
        continue;
      perror("select");
      break;
    }

    // EVENT 1. A PLAYER IS TRYING TO CONNECT
    if (FD_ISSET(server_fd, &read_fds)) {
      struct sockaddr_in client_addr;
      socklen_t client_len = sizeof(client_addr);
      // return client's identity after connection is accepted
      int client_fd =
          accept(server_fd, (struct sockaddr *)&client_addr, &client_len);

      // connection failed
      if (client_fd < 0) {
        perror("accept");
        continue;
      }

      // Connection accepted
      printf("[SERVER] New connection from %s:%d\n",
             inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));

      // Assign to an empty slot
      Player *target = NULL;
      if (player1.fd == -1) {
        target = &player1;
        target->player_slot = 0;
      } else if (player2.fd == -1) {
        target = &player2;
        target->player_slot = 1;
      }

      if (target != NULL) {
        target->fd = client_fd;
        target->player_state = STATE_NEW;
        FD_SET(client_fd, &master_fds);
        if (client_fd > max_fd)
          max_fd = client_fd;

        printf("[SERVER] Player %d connected to server successfully. ",
               player1.fd);
        // char *selection_prompt = "Select a character from the list below:\n";
        //        send_all(client_fd, selection_prompt,
        //        strlen(selection_prompt));

        //     for (int i = 0; i < 12; i++) {
        //     char buf[256];
        //   snprintf(buf, sizeof(buf), "%d. %s\n", i + 1,
        //   default_user_names[i]); send_all(client_fd, buf, strlen(buf));
        // }
        //     send_all(client_fd, "Enter your selection (1-12): ", 29);
      } else {
        // Server is fuull
        const char *full_msg = "Server full. Game already in progress.\n";
        send_all(client_fd, full_msg, strlen(full_msg));
        close(client_fd);
      }
    }

    if (player1.fd != -1 && FD_ISSET(player1.fd, &read_fds)) {
      fflush(stdout);

      char buffer[BUFFER_SIZE];
      ssize_t bytes = recv(player1.fd, buffer, sizeof(buffer) - 1,
                           0); // player 1 enters move
      process_player_input(&player1, &player2, buffer, bytes, &master_fds);

      // recalculate max_fd in case of disconnect
      max_fd = get_max_fd(server_fd, &player1, &player2);

      // check if match can start
      check_and_start_play(&player1, &player2);
    }

    // EVENT C: Player 2 sent a move
    if (player2.fd != -1 && FD_ISSET(player2.fd, &read_fds)) {
      char buffer[BUFFER_SIZE];
      ssize_t bytes = recv(player2.fd, buffer, sizeof(buffer) - 1,
                           0); // player 2 enters a move
      process_player_input(&player2, &player1, buffer, bytes, &master_fds);

      max_fd = get_max_fd(server_fd, &player1, &player2);
      check_and_start_play(&player1, &player2);
    }
  }

  const char *shutdown_msg = "[SERVER] Shutting down gracefully. Goodbye!\n";
  printf("[SERVER] Shuting down gracefully...\n");
  if (player1.fd != -1) {
    send_all(player1.fd, shutdown_msg, strlen(shutdown_msg));

    shutdown(player1.fd, SHUT_WR);

    sleep(1);

    close(player1.fd);
  }
  if (player2.fd != -1) {
    send_all(player2.fd, "Server shutdown unexpectedly...", 21);
    close(player2.fd);
  }

  close(server_fd);
  printf("[SERVER] Peace Y'all!\n");
  // outer loop restarts and server_fd remains open and listening

  return 0;
}

// Signal handler that runs asynchronously when cltr+c is pressed
void handle_sigint(int sig) {
  (void)sig; // supress unused parameter warning
  running = 0;
}

// signed size_t a POSIX type.
// fd is a file descriptor integer the kernel uses to track our connection
ssize_t send_all(int fd, const void *buf, size_t len) {
  size_t total_sent = 0;
  const char *ptr = buf;

  while (total_sent < len) {
    ssize_t sent = send(fd, ptr + total_sent, len - total_sent, 0);
    if (sent < 0) {
      if (errno == EINTR)
        continue;
      perror("send");
    }

    if (sent == 0)
      break;
    total_sent += sent;
  }
  return total_sent;
}

int get_max_fd(int server_fd, Player *p1, Player *p2) {
  int max = server_fd;
  if (p1->fd > max)
    max = p1->fd;
  if (p2->fd > max)
    max = p2->fd;
  return max;
}

void reset_player(Player *player, fd_set *master_fds) {
  if (player->fd != -1) {
    FD_CLR(player->fd, master_fds);
    close(player->fd);
    printf("[SERVER] Closed FD %d\n", player->fd);
  }
  player->fd = -1;
  player->player_state = STATE_NEW;
  player->selected_char = 0;
}

// Handle abrupt disconnection from player
void handle_disconnect(Player *leaving, Player *opponent, fd_set *master_fds) {
  printf("[SERVER] FD %d disconnected while in state %d\n", leaving->fd,
         leaving->player_state);

  // Rset AI state if human leaves
  if (is_ai_match && leaving->fd == ai_match_human_fd) {
    is_ai_match = false;
    ai_match_human_fd = -1;
    printf("[SERVER] AI match terminated due to disconnect.\n");
  }

  // If play had already matched, notify remaining player and reset their
  // state to waiting
  if (leaving->player_state == STATE_GAME_IN_PROGRESS &&
      opponent->player_state == STATE_GAME_IN_PROGRESS) {
    char msg_buffer[128];
    snprintf(
        msg_buffer, sizeof(msg_buffer),
        "OPPONENT_DISCONNECTED: Player %s left. Waiting for new connection\n",
        default_user_names[leaving->selected_char - 1]);
    send_all(opponent->fd, msg_buffer, strlen(msg_buffer));

    // change opponents state to waiting for other player
    opponent->player_state = STATE_WAITING_FOR_OPPONENT;
    // opponent->selected_char =
    //    0; // Might change to remain with originally selected character

    const char *requeue = "You have to wait for another opponent to proceed.\n";
    send_all(opponent->fd, requeue, strlen(requeue));
  } else if (leaving->player_state == STATE_WAITING_FOR_OPPONENT &&
             opponent->player_state == STATE_WAITING_FOR_OPPONENT) {
    const char *msg = "Challenger disconnected. Waiting for opponent...\n";
    send_all(opponent->fd, msg, strlen(msg));
  }

  reset_player(leaving, master_fds);
}

void send_protocol_msg(int fd, const char *frmt, ...) {
  char buf[1024];
  va_list args;
  va_start(args, frmt);
  vsnprintf(buf, sizeof(buf) - 1, frmt, args);
  va_end(args);

  // Ensure it ends with a mewline
  strcat(buf, "\n");
  send_all(fd, buf, strlen(buf));
}

void process_player_input(Player *player, Player *opponent, char *buffer,
                          ssize_t bytes, fd_set *master_fds) {
  if (bytes <= 0) {
    handle_disconnect(player, opponent, master_fds);
    return;
  }
  buffer[bytes] = '\0'; // NULL-terminate for safe string parsing

  // strip trailing newline if present. TCP handles this but just to be careful
  buffer[strcspn(buffer, "\r\n")] = '\0';

  printf("\nReceiving response from client (%d): %s", player->fd, buffer);
  fflush(stdout);

  switch (player->player_state) {
  case STATE_NEW: {
    if (strcmp(buffer, "START_NEW") == 0) {
      send_protocol_msg(player->fd, "WELCOME");
      send_protocol_msg(
          player->fd,
          "CHAR_LIST:1,Kabalega,2,Mwanga,3,Chwa,4,Ruhinda,5,Kahaya,6,Olimi,7,"
          "Duhaga,8,Jjunju,9,Ttembo,10,Lubanga,11,Kilak,12,Lubongo");
      player->player_state = STATE_SELECTING_CHARACTER;
    } else {
      send_protocol_msg(player->fd, "ERR:400:Expected START_NEW");
      close(player->fd);
      FD_CLR(player->fd, master_fds);
      player->fd = -1;
    }
    break;
  }
  case STATE_SELECTING_CHARACTER: {
    int char_id;
    if (sscanf(buffer, "SELECT_CHAR:%d", &char_id) == 1 && char_id >= 1 &&
        char_id <= 12) {
      player->selected_char = char_id;
      player->player_state = STATE_WAITING_FOR_OPPONENT;
      send_protocol_msg(
          player->fd, "WAITING:Character locked as %s. Waiting for opponent...",
          default_user_names[char_id - 1]);

      // Check if the opponent is currentling the AI
      if (is_ai_match && opponent->fd != -1 &&
          opponent->player_state == STATE_GAME_IN_PROGRESS &&
          opponent->fd == ai_match_human_fd) {
        send_protocol_msg(opponent->fd,
                          "INTERRUPT:%s has connected! Switch to human match? "
                          "(Send ACCEPT_INTERRUPT or DECLINE_INTERRUPT)",
                          default_user_names[char_id - 1]);
        check_and_start_play(player, opponent);
      }
    } else {
      send_protocol_msg(player->fd, "ERR:400:Invalid SELECT_CHAR syntax or ID");
    }
    break;
  }

  case STATE_WAITING_FOR_OPPONENT: {
    // Check if player wants to play against AI instead of waiting
    int ai_lvl;
    if (sscanf(buffer, "PLAY_AI:%d", &ai_lvl) == 1 && ai_lvl >= 0 &&
        ai_lvl <= 3) {
      is_ai_match = true;
      ai_match_human_fd = player->fd;
      current_ai_level = (AiLevel)ai_lvl;

      player->player_state = STATE_GAME_IN_PROGRESS;

      send_protocol_msg(player->fd, "MATCH_FOUND_AI:Playing against Ai (%s)",
                        ai_level_name(current_ai_level));
      send_protocol_msg(player->fd, "GAME_START:1");

      teka_omweso(&game_board);
      char board_buf[512];
      omweso_serialize_board(&game_board, board_buf, sizeof(board_buf));
      send_protocol_msg(player->fd, "%s", board_buf);

      printf("[SERVER] AI Match started! FD %d vs AI (Level %d)\n", player->fd,
             ai_lvl);

    } else {
      send_protocol_msg(
          player->fd, "WAITING:Send PLAY_AI:<0-3> or wait for human opponent");
    }
    break;
  }
  case STATE_GAME_IN_PROGRESS: {
    if (is_ai_match && player->fd == ai_match_human_fd) {
      if (strcmp(buffer, "ACCEPT_INTERRUPT") == 0) {
        if (opponent->fd != -1 &&
            opponent->player_state == STATE_WAITING_FOR_OPPONENT) {
          is_ai_match = false;
          ai_match_human_fd = -1;

          opponent->player_state = STATE_GAME_IN_PROGRESS;

          send_protocol_msg(player->fd, "MATCH_FOUND:%s",
                            default_user_names[opponent->selected_char - 1]);
          send_protocol_msg(opponent->fd, "MATCH_FOUND:%s",
                            default_user_names[opponent->selected_char - 1]);

          send_protocol_msg(player->fd, "GAME_START:1");
          send_protocol_msg(opponent->fd, "GAME_START:0");

          teka_omweso(&game_board);
          char board_buf[512];
          omweso_serialize_board(&game_board, board_buf, sizeof(board_buf));
          send_protocol_msg(player->fd, "%s", board_buf);
          send_protocol_msg(opponent->fd, "%s", board_buf);

          printf("[SERVER] AI Match interrupted! FD %d vs FD %d\n", player->fd,
                 opponent->fd);
          break;
        }
      } else if (strcmp(buffer, "DECLINE_INTERRUPT") == 0) {
        if (opponent->fd != -1 &&
            opponent->player_state == STATE_WAITING_FOR_OPPONENT) {
          send_protocol_msg(
              opponent->fd,
              "WAITING:Player declined. Waiting for another opponent...");
        }
        break; // Resume AI game
      }
    }

    int pit;
    char dir_char;
    // Parse "MOVE:5:F"
    if (sscanf(buffer, "MOVE:%d:%c", &pit, &dir_char) == 2) {
      // Convert 1-based client input to 0-based engine input
      int engine_pit = pit - 1;
      Entambula dir =
          (dir_char == 'F' || dir_char == 'f') ? DIR_FORWARD : DIR_REVERSE;

      // Determine which player sent this
      Omwesi current_player = (Omwesi)player->player_slot;

      Tambula result = yesa(&game_board, current_player, engine_pit, dir);

      if (result == MOVE_OK || result == GAME_OVER_GUWEDDEMU ||
          result == GAME_OVER_BAKUSAZE || result == GAME_OVER_AKAWUMBI) {
        char board_buf[512];
        omweso_serialize_board(&game_board, board_buf, sizeof(board_buf));
        // Broadcast updated board to BOTH players
        send_protocol_msg(player->fd, "%s", board_buf);

        // If human vs human, send to opponent
        if (!is_ai_match && opponent->fd != -1) {
          send_protocol_msg(opponent->fd, "%s", board_buf);
        }

        // If it's an Ai match, game isn't over and it's AI's turn
        if (is_ai_match && !game_board.is_game_over &&
            game_board.current_turn != (Omwesi)player->player_slot) {
          // Small delay so the client has time to animate the human's move
          // before the ai's move arrives over the network
          usleep(800000); // 0.8 seconds
          execute_ai_turn(player->fd);
        }
      } else if (result == MOVE_ERR_NOT_TURN) {
        send_protocol_msg(player->fd, "ERR:403:Not your turn");
      } else if (result == MOVE_ERR_EMPTY_PIT) {
        send_protocol_msg(player->fd,
                          "ERR:400:Pit is empty or has only 1 seed");
      } else {
        send_protocol_msg(player->fd, "ERR:400:Invalid move");
      }
    } else {
      send_protocol_msg(player->fd, "ERR:400:Invalid MOVE syntax");
    }
    break;
  }
  default:
    break;
  }
}

void check_and_start_play(Player *player1, Player *player2) {

  if (is_ai_match) {
    return;
  }
  if (player1->player_state == STATE_WAITING_FOR_OPPONENT &&
      player2->player_state == STATE_WAITING_FOR_OPPONENT) {

    player1->player_state = STATE_GAME_IN_PROGRESS;
    player2->player_state = STATE_GAME_IN_PROGRESS;

    send_protocol_msg(player1->fd, "MATCH_FOUND:Opponent found!");
    send_protocol_msg(player2->fd, "MATCH_FOUND:Opponent found!");

    // GAME_START msg (1 = you go first, 0 = you go second)
    send_protocol_msg(player1->fd, "GAME_START:1");
    send_protocol_msg(player2->fd, "GAME_START:0");

    teka_omweso(&game_board);
    char board_buf[512];
    omweso_serialize_board(&game_board, board_buf, sizeof(board_buf));

    send_protocol_msg(player1->fd, "%s", board_buf);
    send_protocol_msg(player2->fd, "%s", board_buf);

    printf("[SERVER] Match started! FD %d vs FD %d\n", player1->fd,
           player2->fd);
  }
}

void execute_ai_turn(int human_fd) {
  /*
   * 1. Tell the client the AI is deliberating.
   * This allows the client to show a "Thinking..." UI immediately. */
  send_protocol_msg(human_fd, "AI_THINKING");

  Omwesi mover = game_board.current_turn;

  // AI chooses the move
  AiMove ai_move = ai_choose_move(&game_board, mover, current_ai_level);

  // Server executes it on the authoritative board
  MoveTrace trace; // Server doesn't need to send the trace, just uses it to
                   // update the board
  trace.count = 0;
  Tambula result = yesa_trace(&game_board, mover, ai_move.pit_index,
                              ai_move.direction, &trace);

  /*
   * 2. Artificial delay.
   * We sleep here so the human client has time to read the "Thinking"
   * message and prepare for the animation.
   */
  usleep(800000); // 0.8 seconds

  // Send AI move to client so client can animate it
  // Format: AI_MOVE:<pit_1based>:<dir_char>:<result_code>
  char dir_char = (ai_move.direction == DIR_FORWARD) ? 'F' : 'R';
  send_protocol_msg(human_fd, "AI_MOVE:%d%c:%d", ai_move.pit_index + 1,
                    dir_char, result);

  // 4. Send updated board state
  char board_buf[512];
  omweso_serialize_board(&game_board, board_buf, sizeof(board_buf));
  send_protocol_msg(human_fd, "%s", board_buf);
}
