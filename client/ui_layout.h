#ifndef UI_LAYOUT_H
#define UI_LAYOUT_H

#include <ncurses.h>

// Extern declarations - tells other files that "these variables exist
// somewhere"
extern WINDOW *board_win;
extern WINDOW *log_win;
extern WINDOW *status_win;

// Function prototypes

// Initialize the three-panel layout
void init_ui_layout(void);

// Write timestamped line to the event log (auto scrolls)
void log_event(const char *fmt, ...);

// Update status bar at the bottom
void update_status(const char *fmt, ...);

// Tear down ncurses cleanly
void cleanup_ui(void);

#endif
