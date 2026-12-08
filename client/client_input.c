#define _POSIX_C_SOURCE 200809L

#include "client_input.h"
#include "ui_layout.h"

#include <ncurses.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* --- Global variables ---*/
int running = 1;
InputMode input_mode = MODE_IDLE;
char input_buffer[INPUT_BUF_SIZE];
int input_len = 0;

static int char_count = 12;
static char status_hint[192] = "";

void client_input_init(void) {
  running = 1;
  input_mode = MODE_IDLE;
  input_len = 0;
  input_buffer[0] = '\0';
  status_hint[0] = '\0';
}

void set_status_hint(const char *fmt, ...) {
  va_list args;
  va_start(args, fmt);
  vsnprintf(status_hint, sizeof(status_hint), fmt, args);
  va_end(args);
}

void set_char_count(int n) {
  if (n > 0)
    char_count = n;
}

static int submit_char_select(int server_fd) {
  int id = atoi(input_buffer);

  if (id < 1 || id > char_count) {
    log_event("Invalid choice '%s'. Enter a number from 1 to %d.", input_buffer,
              char_count);
    set_status_hint("Invalid choice. Enter a number from 1 to %d, then ENTER.",
                    char_count);
    return 0; /* keep what was typed for user to fix it */
  }

  dprintf(server_fd, "SELECT_CHAR:%d\n", id);
  log_event("> SELECT_CHAR:%d", id);
  return 1;
}

static int submit_raw_command(int server_fd) {
  dprintf(server_fd, "%s\n", input_buffer);
  log_event("> %s", input_buffer);
  return 1;
}

void handle_keypress(int ch, int server_fd) {
  if (ch == ERR)
    return;

  /* ESC: clear the current input in any mode */
  if (ch == 27) {
    input_len = 0;
    input_buffer[0] = '\0';
    return;
  }

  /* Backspace (terminals report this as 8, 127, or KEY_BACKSPACE */
  if (ch == KEY_BACKSPACE || ch == 127 || ch == 8) {
    if (input_len > 0) {
      input_len--;
      input_buffer[input_len] = '\0';
    }
    return;
  }

  /* ENTER: submit */
  if (ch == '\n' || ch == '\n' || ch == KEY_ENTER) {
    if (input_len == 0)
      return;

    int keep_buffer = (input_mode == MODE_CHAR_SELECT)
                          ? submit_char_select(server_fd)
                          : submit_raw_command(server_fd);

    if (keep_buffer) {
      input_len = 0;
      input_buffer[0] = '\0';
    }
    return;
  }

  /* Q: quit shortcut (only when nothing is being typed) */
  if (input_len == 0 && (ch == 'q' || ch == 'Q') &&
      input_mode != MODE_CHAR_SELECT) {
    dprintf(server_fd, "QUIT\n");
    running = 0;
    return;
  }

  /* --- Mode-specific character filtering --- */
  if (input_mode == MODE_CHAR_SELECT) {
    /* Digits only, max 2 (covers 1-12) */
    if (ch >= '0' && ch <= '9' && input_len < 2) {
      input_buffer[input_len++] = (char)ch;
      input_buffer[input_len] = '\0';
    }
  } else {
    /* Any printable ASCII */
    if (ch >= 32 && ch <= 126 && input_len < INPUT_BUF_SIZE - 1) {
      input_buffer[input_len++] = (char)ch;
      input_buffer[input_len] = '\0';
    }
  }
}

/* --- Status bar rendering --- */
void render_statusbar_prompt(WINDOW *win) {
  int max_x = getmaxx(win);
  int room = max_x - 3; /*left border + margin + right border */
  if (room < 8)
    room = 8;

  /* Create mode-appropriate label */
  char label[64];
  if (input_mode == MODE_CHAR_SELECT) {
    snprintf(label, sizeof(label), " Pick a character (1-%d) > ", char_count);
  } else if (input_mode == MODE_GAME) {
    snprintf(label, sizeof(label), " Command > ");
  } else {
    snprintf(label, sizeof(label), " > ");
  }
  werase(win);

  /* Row 0: label (clapmped so it can never wrap and break the layout */
  int label_len = (int)strlen(label);
  int label_show = label_len < room ? label_len : room;

  wattron(win, A_BOLD | COLOR_PAIR(3));
  mvwaddnstr(win, 0, 1, label, label_show);
  wattroff(win, A_BOLD | COLOR_PAIR(3));

  int used = label_show;

  /* Row 0: what the player has typed so far */
  int buf_left = room - used - 1;
  if (buf_left > 0 && input_len > 0) {
    int buf_show = input_len < buf_left ? input_len : buf_left;
    wattron(win, A_BOLD | COLOR_PAIR(4));
    mvwaddnstr(win, 0, 1 + used, input_buffer, buf_show);
    wattroff(win, A_BOLD | COLOR_PAIR(4));
    used += buf_show;
  }

  /* Row 0: fake block cursor (the real one is hidden by curs_set(0))*/
  if (used < room) {
    wattron(win, A_REVERSE);
    mvwaddch(win, 0, 1 + used, ' ');
    wattroff(win, A_REVERSE);
  }

  int hint_len = (int)strlen(status_hint);
  int hint_show = hint_len < room ? hint_len : room;
  wattron(win, COLOR_PAIR(6));
  mvwaddnstr(win, 1, 1, status_hint, hint_show);
  wattroff(win, COLOR_PAIR(6));

  wrefresh(win);
}
