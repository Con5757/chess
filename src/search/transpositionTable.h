#ifndef TRANSPOSITION_TABLE_H
#define TRANSPOSITION_TABLE_H

#include "../core/move.h"

#include <stdbool.h>
#include <stdint.h>

typedef enum { TT_BOUND_EXACT = 0, TT_BOUND_LOWER, TT_BOUND_UPPER } TTBound;
typedef struct {
  uint64_t key;
  Move bestMove;
  int score;
  int depth;
  TTBound bound;
  bool occupied;
} TTEntry;

void transpositionTableClear(void);
uint64_t transpositionTableHashPosition(const Position *pos);
const TTEntry *transpositionTableProbe(uint64_t key);
void transpositionTableStore(uint64_t key, int depth, int score, TTBound bound,
                             Move bestMove);

#endif