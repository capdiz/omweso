#define _POSIX_C_SOURCE 200809L

#include "board_renderer.h"
#include "board_state.h"
#include "client_input.h"
#include "message_handler.h"
#include "ui_layout.h"
#include <arpa/inet.h>
#include <bits/types/struct_timeval.h>
#include <ncurses.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#define PORT 8080
#define BUFFER_SIZE 2048

void send_msg(int fd, const char *msg);
void process_server_msg(const char *line, int *player_id, BoardState *board);
void handle_keypress(int ch, int server_fd);

int main(int argc, char *argv[]) {
  const char *server_ip = (argc > 1) ? argv[1] : "127.0.0.1";
  int player_id = 0;

  int server_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (server_fd < 0) {
    perror("socket");
    exit(1);
  }

  struct sockaddr_in server_addr;
  memset(&server_addr, 0, sizeof(server_addr));
  server_addr.sin_family = AF_INET;
  server_addr.sin_port = htons(PORT);
  inet_pton(AF_INET, server_ip, &server_addr.sin_addr);

  if (connect(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) <
      0) {
    perror("connect");
    exit(1);
  }

  // Initialize ncurses UI
  init_ui_layout();
  nodelay(stdscr, TRUE);
  client_input_init();

  set_status_hint("Connecting to server...");
  log_event("Connecting to %s:%d", server_ip, PORT);

  // Start protocol handshake
  dprintf(server_fd, "START_NEW\n");
  log_event("> START_NEW");

  //   printf("Connected to server. Sending START_NEW..\n");
  //   send_msg(server_fd, "START_NEW");

  BoardState board;
  memset(&board, 0, sizeof(board));

  // TCP STREAM BUFFERING
  char recv_buf[BUFFER_SIZE];
  int recv_len = 0;

  while (running) {
    fd_set read_fds;
    FD_ZERO(&read_fds);
    FD_SET(server_fd, &read_fds);

    // 50ms timeout keeps UI responsive
    struct timeval tv = {0, 50000};
    int activity = select(server_fd + 1, &read_fds, NULL, NULL, &tv);

    // ─ A. Network data arrived
    if (activity > 0 && FD_ISSET(server_fd, &read_fds)) {
      int bytes = recv(server_fd, recv_buf + recv_len,
                       sizeof(recv_buf) - recv_len - 1, 0);

      if (bytes <= 0) {
        log_event("Server disconnected.");
        running = 0;
      } else {
        recv_len += bytes;
        recv_buf[recv_len] = '\0';

        // Extract complete \n-terminated lines
        char *read_ptr = recv_buf;
        char *newline;
        while ((newline = strchr(read_ptr, '\n')) != NULL) {
          *newline = '\0';
          process_server_msg(read_ptr, &player_id, &board);
          read_ptr = newline + 1;
        }

        // Shift any partial message to the front of the buffer
        int remaining = recv_len - (read_ptr - recv_buf);
        memmove(recv_buf, read_ptr, remaining);
        recv_len = remaining;
        recv_buf[recv_len] = '\0';
      }
    }

    /* Handle keyboard input */
    handle_keypress(getch(), server_fd);

    /* Render board and status bar with prompt */
    render_board(board_win, &board, player_id);
    render_statusbar_prompt(status_win);
  }

  cleanup_ui();
  close(server_fd);
  return 0;
}
