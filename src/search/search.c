#include "search.h"

#include "../attacks/attacks.h"
#include "../evaluation/evaluation.h"
#include "../makemove/makemove.h"
#include "../movegen/movegen.h"

#include <stdint.h>

typedef struct {
  uint64_t nodes;
} SearchContext;

static const int orderingValues[6] = {100, 320, 330, 500, 900, 20000};

static int findPieceAt(const Position *pos, Color color, int square) {
  const BitBoard mask = squareBB(square);

  for (int piece = PAWN; piece <= KING; ++piece) {
    if ((pos->pieces[color][piece] & mask) != 0)
      return piece;
  }

  return -1;
}

static int moveOrderingScore(const Position *pos, Move move,
                             Move preferredMove) {
  if (move == preferredMove && move != MOVE_NONE)
    return 1000000;

  const int from = moveFrom(move);
  const int to = moveTo(move);

  const Color color = pos->sideToMove;
  const Color enemy = color == WHITE ? BLACK : WHITE;

  const int attacker = findPieceAt(pos, color, from);
  const uint8_t flags = moveFlags(move);

  int score = 0;

  if ((flags & MOVE_FLAG_CAPTURE) != 0) {
    int victim;

    if ((flags & MOVE_FLAG_EN_PASSANT) != 0) {
      victim = PAWN;
    } else {
      victim = findPieceAt(pos, enemy, to);
    }

    if (victim >= PAWN && victim <= KING && attacker >= PAWN &&
        attacker <= KING) {
      score += 10000 + orderingValues[victim] * 10 - orderingValues[attacker];
    }
  }

  const int promotion = movePromotionPiece(move);

  if (promotion != MOVE_NO_PROMOTION)
    score += 8000 + orderingValues[promotion];

  if ((flags & MOVE_FLAG_CASTLING) != 0)
    score += 40;

  return score;
}

static void orderMoves(const Position *pos, MoveList *moves,
                       Move preferredMove) {
  for (size_t i = 0; i < moves->count; ++i) {
    size_t bestIndex = i;

    int bestScore = moveOrderingScore(pos, moves->moves[i], preferredMove);

    for (size_t j = i + 1; j < moves->count; ++j) {
      const int score = moveOrderingScore(pos, moves->moves[j], preferredMove);

      if (score > bestScore) {
        bestScore = score;
        bestIndex = j;
      }
    }

    if (bestIndex != i) {
      const Move temporary = moves->moves[i];
      moves->moves[i] = moves->moves[bestIndex];
      moves->moves[bestIndex] = temporary;
    }
  }
}

static bool negamax(Position *pos, int depth, int alpha, int beta, int ply,
                    Move preferredMove, SearchContext *context,
                    Move *bestMoveOut, int *scoreOut) {
  if (context->nodes == UINT64_MAX)
    return false;

  ++context->nodes;

  if (bestMoveOut != NULL)
    *bestMoveOut = MOVE_NONE;

  MoveList legalMoves;

  if (!movegenGenerateLegal(pos, &legalMoves))
    return false;
  if (legalMoves.count == 0) {
    if (positionIsInCheck(pos, pos->sideToMove))
      *scoreOut = -SEARCH_MATE_SCORE + ply;
    else
      *scoreOut = 0;

    return true;
  }

  if (depth == 0) {
    *scoreOut = evaluationEvaluate(pos);
    return true;
  }

  orderMoves(pos, &legalMoves, preferredMove);

  int bestScore = -SEARCH_INFINITY;
  Move bestMove = MOVE_NONE;

  const Color movingColor = pos->sideToMove;

  for (size_t i = 0; i < legalMoves.count; ++i) {
    const Move move = legalMoves.moves[i];

    MoveUndo undo;

    if (!positionMakeMove(pos, move, &undo))
      return false;

    int childScore = 0;

    const bool success = negamax(pos, depth - 1, -beta, -alpha, ply + 1,
                                 MOVE_NONE, context, NULL, &childScore);

    positionUnmakeMove(pos, move, &undo);

    if (!success)
      return false;

    const int score = -childScore;

    if (score > bestScore) {
      bestScore = score;
      bestMove = move;
    }

    if (score > alpha)
      alpha = score;
    if (alpha >= beta)
      break;
  }

  *scoreOut = bestScore;

  if (bestMoveOut != NULL)
    *bestMoveOut = bestMove;

  return true;
}

bool searchFindBestMove(const Position *pos, unsigned int depth,
                        SearchResult *result) {
  if (result == NULL)
    return false;

  *result = (SearchResult){0};

  if (pos == NULL || (pos->sideToMove != WHITE && pos->sideToMove != BLACK) ||
      depth == 0 || depth > SEARCH_MAX_DEPTH)
    return false;

  Position working = *pos;
  SearchContext context = {0};

  Move previousBestMove = MOVE_NONE;

  for (unsigned int currentDepth = 1; currentDepth <= depth; ++currentDepth) {
    Move currentBestMove = MOVE_NONE;
    int currentScore = 0;

    if (!negamax(&working, (int)currentDepth, -SEARCH_INFINITY, SEARCH_INFINITY,
                 0, previousBestMove, &context, &currentBestMove,
                 &currentScore))
      return false;

    result->bestMove = currentBestMove;
    result->score = currentScore;
    result->depth = currentDepth;
    result->nodes = context.nodes;

    previousBestMove = currentBestMove;

    if (currentBestMove == MOVE_NONE)
      break;
  }

  return true;
}