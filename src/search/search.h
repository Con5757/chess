#ifndef SEARCH_H
#define SEARCH_H

#include "../core/move.h"

#include <stdbool.h>
#include <stdint.h>

#define SEARCH_INFINITY 32000
#define SEARCH_MATE_SCORE 30000
#define SEARCH_MAX_DEPTH 32

typedef struct {
  Move bestMove;
  int score;
  unsigned int depth;
  uint64_t nodes;
} SearchResult;

bool searchFindBestMove(const Position *pos, unsigned int depth,
                        SearchResult *result);

#endif