#ifndef CLIENT_INPUT_H
#define CLIENT_INPUT_H

#include <ncurses.h>

#define INPUT_BUF_SIZE 128

typedef enum {
  MODE_IDLE = 0,    // Nothing going on yet / waiting / gameover
  MODE_CHAR_SELECT, // Expect a character selection number -> SELECT_CHAR:n in
                    // protocol
  MODE_GAME,        // Game is in progress
  MODE_DISCONNECT
} InputMode;

extern int running;
extern InputMode input_mode;
extern char input_buffer[INPUT_BUF_SIZE];
extern int input_len;

/* Lifecycle */
void client_input_init(void);

/* Input handling */
void handle_keypress(int ch, int server_fd);

/* The only function allowed to write to status_win */
void render_statusbar_prompt(WINDOW *win);

/* Setters used by the message parser */
void set_status_hint(const char *fmt, ...);
void set_char_count(int n);

#endif
