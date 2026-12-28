#ifndef MOVEGEN_H
#define MOVEGEN_H

#include "../core/move.h"

#include <stdbool.h>
#include <stddef.h>

#define MAX_MOVES 256

typedef struct {
  Move moves[MAX_MOVES];
  size_t count;
} MoveList;

bool movegenGeneratePseudoLegal(const Position *pos, MoveList *list);
bool movegenGenerateLegal(const Position *pos, MoveList *list);

#endif