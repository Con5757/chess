#ifndef PERFT_H
#define PERFT_H

#include "../core/move.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PERFT_MAX_MOVES 256

typedef struct {
  Move move;
  uint64_t nodes;
} PerftDivideEntry;
typedef struct {
  PerftDivideEntry entries[PERFT_MAX_MOVES];
  size_t count;
  uint64_t totalNodes;
} PerftDivideResult;

bool perftCount(const Position *pos, unsigned int depth, uint64_t *nodes);
bool perftDivide(const Position *pos, unsigned int depth,
                 PerftDivideResult *result);

#endif