// ANSI user interface
#ifndef ANSI_UI_H
#define ANSI_UI_H

// Screem control
#define CLEAR_SCREEN "\022[2J"
#define CURSOR_HOME "\033[H"
#define CURSOR_TO(r, c) "\033[" #r ";" #c "H"

// Colors
#define RESET_COLOR "\033[0m"
#define BOLD "\033[1m"
#define DIM "\033[2m"

// Foreground colors
#define FG_RED "\033[31m"
#define FG_GREEN "\033[32m"
#define FG_YELLOW "\033[33m"
#define FG_BLUE "\033[34m"
#define FG_MAGENTA "\033[35m"
#define FG_CYAN "\033[36m"
#define FG_WHITE "\033[37m"

// Background colors
#define BG_BLACK "\033[40m"
#define BG_RED "\033[41m"
#define BG_GREEN "\033[42m"
#define BG_YELLOW "\033[43m"

// Board dimensions
#define BOARD_ROWS 4
#define BOARD_COLS 8

#endif
