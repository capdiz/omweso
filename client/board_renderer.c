#include "ansi_ui.h"
#include "board_state.h"
#include <ncurses.h>
#include <stdio.h>

// function to print a single pit cell
void print_essa(WINDOW *win, int empiki, int is_my_pit, int is_active_turn) {
  // Choose color based on ownership
  if (is_my_pit && is_active_turn) {
    wattron(win, COLOR_PAIR(1) | A_BOLD);
  } else if (is_my_pit) {
    wattron(win, COLOR_PAIR(1));
  } else {
    wattron(win, COLOR_PAIR(2));
  }

  if (empiki == 0) {
    wprintw(win, "  ··  ");
  } else if (empiki <= 4) {
    // For 1 - 4 seeds use ○
    if (empiki == 1)
      wprintw(win, " o  ");
    if (empiki == 2)
      wprintw(win, " oo ");
    if (empiki == 3)
      wprintw(win, "ooo ");
    if (empiki == 4)
      wprintw(win, "oooo");
  } else {
    wprintw(win, "   %3d   ", empiki);
  }

  wattroff(win, COLOR_PAIR(1) | A_BOLD | COLOR_PAIR(2));
}

// Render the 4*8 Omweso board
void render_board(WINDOW *win, const BoardState *board, int player_id) {
  int is_my_turn = (board->turn == player_id);

  int o1_owns = (player_id == 1);
  int o2_owns = (player_id == 2);

  werase(win);
  box(win, 0, 0);

  // Title
  wattron(win, COLOR_PAIR(3) | A_BOLD);
  mvwprintw(win, 1, 1, "OMWESO - The Young Wizards");
  wattron(win, COLOR_PAIR(4) | A_BOLD);

  // Column numbers
  mvwprintw(win, 2, 1, "  1     2     3     4     5     6     7     8");

  // Top boarder
  mvwprintw(win, 3, 1,
            "+------+------+------+------+------+------+------+------+");

  mvwprintw(win, 4, 2, "Player O1");

  // Row A
  wattroff(win, COLOR_PAIR(1) | A_BOLD);
  mvwprintw(win, 5, 2, "A|");
  for (int i = 7; i >= 0; i--) {
    print_essa(win, board->empiki[i], o1_owns, is_my_turn && o1_owns);
    wprintw(win, "|");
  }
  wprintw(win, " O1");

  // Row B
  wattron(win, COLOR_PAIR(2) | A_BOLD);
  mvwprintw(win, 6, 2, "B|");
  for (int i = 8; i <= 15; i++) {
    print_essa(win, board->empiki[i], o1_owns, is_my_turn && o1_owns);
    wprintw(win, "|");
  }
  wprintw(win, " O1");

  mvwprintw(win, 7, 2, "Player O2");

  // Row C
  mvwprintw(win, 8, 1, "C|");
  for (int i = 31; i >= 24; i--) {
    print_essa(win, board->empiki[i], o2_owns, is_my_turn && o2_owns);
    wprintw(win, "|");
  }
  wprintw(win, " O2");

  // Row D
  mvwprintw(win, 9, 1, "D|");
  for (int i = 16; i <= 23; i++) {
    print_essa(win, board->empiki[i], o2_owns, is_my_turn && o2_owns);
    wprintw(win, "|");
  }
  wprintw(win, " O2");

  mvwprintw(win, 10, 1,
            "+------+------+------+------+------+------+------+------+");

  // Turn indicator
  if (is_my_turn) {
    wattron(win, COLOR_PAIR(1) | A_BOLD);
    mvwprintw(win, 14, 2, ">> YOUR TURN!");
    wattroff(win, COLOR_PAIR(1) | A_BOLD);
  } else {
    wattron(win, COLOR_PAIR(6));
    mvwprintw(win, 14, 2, "  Waiting for opponent...");
    wattroff(win, COLOR_PAIR(6));
  }

  wrefresh(win);
}
