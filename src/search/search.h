#ifndef SEARCH_H
#define SEARCH_H

#include "../core/move.h"

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#define SEARCH_INFINITY 32000
#define SEARCH_MATE_SCORE 30000
#define SEARCH_MAX_DEPTH 32

typedef struct {
  unsigned int maxDepth;

  uint64_t moveTimeMs;
  uint64_t remainingTimeMs;
  uint64_t incrementMs;

  unsigned int movesToGo;
} SearchLimits;
typedef struct {
  Move bestMove;
  int score;
  unsigned int depth;
  uint64_t nodes;
  uint64_t qnodes;
  uint64_t elapsedMs;
  uint64_t ttHits;
  uint64_t ttCutoffs;

  uint64_t nullMoveAttempts;
  uint64_t nullMoveCutoffs;
  uint64_t lmrReductions;
  uint64_t lmrResearches;
} SearchResult;

bool searchFindBestMoveWithLimits(const Position *pos,
                                  const SearchLimits *limits,
                                  atomic_bool *stopRequested,
                                  SearchResult *result);
bool searchFindBestMove(const Position *pos, unsigned int depth,
                        SearchResult *result);
void searchClearTranspositionTable(void);

#endif