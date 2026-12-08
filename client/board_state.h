#ifndef BOARD_STATE_H
#define BOARD_STATE_H

#define BOARD_TOTAL_PITS 32

typedef struct {
  int turn;
  int empiki[BOARD_TOTAL_PITS];
} BoardState;

#endif
