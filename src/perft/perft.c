#include "perft.h"

#include "../makemove/makemove.h"
#include "../movegen/movegen.h"

#include <stdint.h>

static bool perftRecursive(Position *pos, unsigned int depth, uint64_t *nodes) {
  if (depth == 0) {
    *nodes = 1;
    return true;
  }

  MoveList legalMoves;

  if (!movegenGenerateLegal(pos, &legalMoves))
    return false;

  uint64_t total = 0;

  for (size_t i = 0; i < legalMoves.count; ++i) {
    const Move move = legalMoves.moves[i];
    MoveUndo undo;

    if (!positionMakeMove(pos, move, &undo))
      return false;

    uint64_t childNodes = 0;
    const bool success = perftRecursive(pos, depth - 1, &childNodes);

    positionUnmakeMove(pos, move, &undo);

    if (!success)
      return false;

    if (UINT64_MAX - total < childNodes)
      return false;

    total += childNodes;
  }

  *nodes = total;
  return true;
}

bool perftCount(const Position *pos, unsigned int depth, uint64_t *nodes) {
  if (nodes == NULL)
    return false;
  *nodes = 0;

  if (pos == NULL || (pos->sideToMove != WHITE && pos->sideToMove != BLACK))
    return false;
  Position working = *pos;

  return perftRecursive(&working, depth, nodes);
}