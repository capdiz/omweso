#include "ui_layout.h"
#include <ncurses.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

// Global window pointers
WINDOW *board_win;
WINDOW *log_win;
WINDOW *status_win;

// Tracks the next line to write in the log
static int log_cursor_y = 1;

// Cached height of the log window
static int log_height;

void init_ui_layout(void) {
  // 1. Initialize ncurses
  initscr();     // Start curses mode
  cbreak();      // disable line buffering
  noecho();      // Don't echo keypresses to the screen
  curs_set(0);   // hide blinking cursor
  start_color(); // Enable colour support

  // 2. Define colour pairs (Foreground, Background)
  init_pair(1, COLOR_GREEN, COLOR_BLACK); // Player 1 / Active
  // Player 2/ Opponent
  init_pair(2, COLOR_MAGENTA, COLOR_BLACK);
  // Highlights / Borders
  init_pair(3, COLOR_CYAN, COLOR_BLACK);
  // Warnings / Captures
  init_pair(4, COLOR_YELLOW, COLOR_BLACK);
  // Errors
  init_pair(5, COLOR_RED, COLOR_BLACK);
  // Default text
  init_pair(6, COLOR_WHITE, COLOR_BLACK);
  // Log timestamps
  init_pair(7, COLOR_WHITE, COLOR_BLACK);

  // 3. Get terminal dimensions
  int max_y, max_x;
  getmaxyx(stdscr, max_y, max_x);

  // 4. Calculate split (e.g. 70% Board, 30% Log, 2 rows of status
  // If the terminal is narrower than 70 columns (e.g Vertical monitors)
  if (max_x < 70) {
    // STACKED Layout: Board on top, Log at bottom
    int status_height = 2;
    int log_height = 10;
    int board_height = max_y - log_height - status_height;

    board_win = newwin(board_height, max_x, 0, 0);
    log_win = newwin(log_height, max_x, board_height, 0);
    status_win = newwin(status_height, max_x, max_y - status_height, 0);
  } else {
    // SIDE-BY-SIDE LAYOUT:

    int board_width = (max_x * 6) / 10;
    int log_width = max_x - board_width;
    int content_height = max_y - 2; // Leave 2 rows at the bottom for status
    log_height = content_height;

    // 5. Create the Windows (height, width, start_y, start_x
    board_win = newwin(content_height, board_width, 0, 0);
    log_win = newwin(content_height, log_width, 0, board_width);
    status_win = newwin(2, max_x, max_y - 2, 0);
  }

  // 6. Draw borders around the panels
  box(board_win, 0, 0);
  box(log_win, 0, 0);

  // Add titles to the panels
  wattron(board_win, COLOR_PAIR(3) | A_BOLD);
  mvwprintw(board_win, 0, 2, "  OMWESO BOARD  ");
  wattroff(board_win, COLOR_PAIR(3) | A_BOLD);

  wattron(log_win, COLOR_PAIR(3) | A_BOLD);
  mvwprintw(log_win, 0, 2, "  EVENT LOG ");
  wattroff(log_win, COLOR_PAIR(3) | A_BOLD);

  // 7. Push to screen
  wrefresh(board_win);
  wrefresh(log_win);
  wrefresh(status_win);
}

void log_event(const char *fmt, ...) {
  va_list args;
  char msg[256];

  va_start(args, fmt);
  vsnprintf(msg, sizeof(msg), fmt, args);
  va_end(args);

  // Timestamp
  time_t now = time(NULL);
  struct tm *t = localtime(&now);
  char ts[16];
  strftime(ts, sizeof(ts), "%H:%M:%S", t);

  // Combine into one string: "[HH:MM:SS] Message"
  char combined[300];
  snprintf(combined, sizeof(combined), "[%s] %s", ts, msg);

  int max_y = getmaxy(log_win);
  int max_x = getmaxx(log_win);
  int usable_width = max_x - 2;

  int len = strlen(combined);
  int offset = 0;

  while (offset < len) {
    if (log_cursor_y >= max_y - 1) {
      wmove(log_win, 1, 0);
      wdeleteln(log_win);
      log_cursor_y--;
    }

    int chars_to_print = usable_width;
    if (offset + chars_to_print > len) {
      chars_to_print = len - offset;
    }

    // Move cursor to the correct position
    wmove(log_win, log_cursor_y, 1);

    // Colour the timestamp differently on the first line
    if (offset == 0 && chars_to_print >= 10) {
      wattron(log_win, COLOR_PAIR(7));
      waddnstr(log_win, combined, 10);
      wattroff(log_win, COLOR_PAIR(7));

      wattron(log_win, COLOR_PAIR(6));
      waddnstr(log_win, combined + 10, chars_to_print - 10);
    } else {
      wattron(log_win, COLOR_PAIR(6));
      waddnstr(log_win, combined + offset, chars_to_print);
      wattroff(log_win, COLOR_PAIR(6));
    }

    offset += chars_to_print;
    log_cursor_y++;
  }
  wrefresh(log_win);
}

void update_status(const char *fmt, ...) {
  va_list args;
  char msg[512];

  va_start(args, fmt);
  vsnprintf(msg, sizeof(msg), fmt, args);
  va_end(args);

  werase(status_win);
  wattron(status_win, COLOR_PAIR(3));
  mvwprintw(status_win, 0, 1, "%s", msg);
  wattroff(status_win, COLOR_PAIR(3));
  wrefresh(status_win);
}

void cleanup_ui() { endwin(); }
