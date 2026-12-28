#define _POSIX_C_SOURCE 200809L

#include "search.h"

#include "transpositionTable.h"

#include "../attacks/attacks.h"
#include "../evaluation/evaluation.h"
#include "../makemove/makemove.h"
#include "../movegen/movegen.h"

#include <stdint.h>

#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif

#include <windows.h>

static uint64_t getTimeMs(void) { return (uint64_t)GetTickCount64(); }

#else

#include <time.h>

static uint64_t getTimeMs(void) {
  struct timespec value;

  if (clock_gettime(CLOCK_MONOTONIC, &value) == 0) {
    return (uint64_t)value.tv_sec * 1000u + (uint64_t)value.tv_nsec / 1000000u;
  }

  if (timespec_get(&value, TIME_UTC) == TIME_UTC) {
    return (uint64_t)value.tv_sec * 1000u + (uint64_t)value.tv_nsec / 1000000u;
  }

  return 0;
}

#endif

typedef struct {
  uint64_t nodes;
  uint64_t ttHits;
  uint64_t ttCutoffs;

  uint64_t startTimeMs;
  uint64_t softTimeMs;
  uint64_t hardTimeMs;

  atomic_bool *stopRequested;
  bool stopped;
} SearchContext;

static const int orderingValues[6] = {100, 320, 330, 500, 900, 20000};

void searchClearTranspositionTable(void) { transpositionTableClear(); }

static int scoreToTable(int score, int ply) {
  if (score >= SEARCH_MATE_SCORE - SEARCH_MAX_DEPTH)
    return score + ply;

  if (score <= -SEARCH_MATE_SCORE + SEARCH_MAX_DEPTH)
    return score - ply;

  return score;
}

static int scoreFromTable(int score, int ply) {
  if (score >= SEARCH_MATE_SCORE - SEARCH_MAX_DEPTH)
    return score - ply;

  if (score <= -SEARCH_MATE_SCORE + SEARCH_MAX_DEPTH)
    return score + ply;

  return score;
}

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

    if ((flags & MOVE_FLAG_EN_PASSANT) != 0)
      victim = PAWN;
    else
      victim = findPieceAt(pos, enemy, to);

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

static void calculateTimeLimits(const SearchLimits *limits,
                                SearchContext *context) {
  if (limits->moveTimeMs > 0) {
    uint64_t hard = limits->moveTimeMs;

    if (hard > 10)
      hard -= 10;
    else if (hard > 1)
      hard--;

    context->hardTimeMs = hard;
    context->softTimeMs = hard * 7 / 10;

    if (context->softTimeMs == 0)
      context->softTimeMs = 1;

    return;
  }

  if (limits->remainingTimeMs == 0)
    return;

  uint64_t reserve = limits->remainingTimeMs / 20;

  if (reserve > 1000)
    reserve = 1000;

  if (reserve < 10)
    reserve = 10;

  if (reserve >= limits->remainingTimeMs)
    reserve = limits->remainingTimeMs / 10;

  const uint64_t usable = limits->remainingTimeMs - reserve;

  const uint64_t movesToGo = limits->movesToGo > 0 ? limits->movesToGo : 30;

  uint64_t budget = usable / movesToGo;

  const uint64_t incrementBonus = limits->incrementMs - limits->incrementMs / 4;

  if (UINT64_MAX - budget < incrementBonus)
    budget = UINT64_MAX;
  else
    budget += incrementBonus;

  uint64_t maximumBudget = usable / 5;

  if (maximumBudget == 0)
    maximumBudget = 1;

  if (budget > maximumBudget)
    budget = maximumBudget;

  if (budget == 0)
    budget = 1;

  uint64_t hard = budget * 2;
  const uint64_t maximumHard = usable / 2;

  if (maximumHard > 0 && hard > maximumHard)
    hard = maximumHard;

  if (hard == 0)
    hard = 1;

  context->softTimeMs = budget;
  context->hardTimeMs = hard;
}

static bool shouldStop(SearchContext *context) {
  if (context->stopRequested != NULL &&
      atomic_load_explicit(context->stopRequested, memory_order_relaxed)) {
    context->stopped = true;
    return true;
  }

  if (context->hardTimeMs > 0 && context->nodes % 256 == 0) {
    const uint64_t elapsed = getTimeMs() - context->startTimeMs;

    if (elapsed >= context->hardTimeMs) {
      context->stopped = true;
      return true;
    }
  }

  return false;
}

static bool negamax(Position *pos, int depth, int alpha, int beta, int ply,
                    Move preferredMove, SearchContext *context,
                    Move *bestMoveOut, int *scoreOut) {
  if (shouldStop(context))
    return false;

  if (context->nodes == UINT64_MAX)
    return false;

  ++context->nodes;

  if (bestMoveOut != NULL)
    *bestMoveOut = MOVE_NONE;

  const int originalAlpha = alpha;
  const int originalBeta = beta;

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

  const uint64_t key = transpositionTableHashPosition(pos);

  const TTEntry *entry = transpositionTableProbe(key);

  Move tableMove = MOVE_NONE;

  if (entry != NULL) {
    ++context->ttHits;
    tableMove = entry->bestMove;

    const int tableScore = scoreFromTable(entry->score, ply);

    /*
     * Do not cut off the root. It must complete each
     * iterative-deepening depth independently.
     */
    if (ply > 0 && entry->depth >= depth) {
      if (entry->bound == TT_BOUND_EXACT) {
        *scoreOut = tableScore;

        if (bestMoveOut != NULL)
          *bestMoveOut = entry->bestMove;

        ++context->ttCutoffs;
        return true;
      }

      if (entry->bound == TT_BOUND_LOWER) {
        if (tableScore >= beta) {
          *scoreOut = tableScore;

          if (bestMoveOut != NULL)
            *bestMoveOut = entry->bestMove;

          ++context->ttCutoffs;
          return true;
        }

        if (tableScore > alpha)
          alpha = tableScore;
      } else if (entry->bound == TT_BOUND_UPPER) {
        if (tableScore <= alpha) {
          *scoreOut = tableScore;

          if (bestMoveOut != NULL)
            *bestMoveOut = entry->bestMove;

          ++context->ttCutoffs;
          return true;
        }

        if (tableScore < beta)
          beta = tableScore;
      }
    }
  }

  if (depth == 0) {
    *scoreOut = evaluationEvaluate(pos);

    transpositionTableStore(key, depth, scoreToTable(*scoreOut, ply),
                            TT_BOUND_EXACT, MOVE_NONE);

    return true;
  }

  if (alpha >= beta) {
    *scoreOut = alpha;
    return true;
  }

  const Move orderingMove =
      preferredMove != MOVE_NONE ? preferredMove : tableMove;

  orderMoves(pos, &legalMoves, orderingMove);

  int bestScore = -SEARCH_INFINITY;
  Move bestMove = MOVE_NONE;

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

  TTBound bound;

  if (bestScore <= originalAlpha)
    bound = TT_BOUND_UPPER;
  else if (bestScore >= originalBeta)
    bound = TT_BOUND_LOWER;
  else
    bound = TT_BOUND_EXACT;

  transpositionTableStore(key, depth, scoreToTable(bestScore, ply), bound,
                          bestMove);

  return true;
}

bool searchFindBestMoveWithLimits(const Position *pos,
                                  const SearchLimits *limits,
                                  atomic_bool *stopRequested,
                                  SearchResult *result) {
  if (result == NULL)
    return false;

  *result = (SearchResult){0};
  result->bestMove = MOVE_NONE;

  if (pos == NULL || limits == NULL ||
      (pos->sideToMove != WHITE && pos->sideToMove != BLACK) ||
      limits->maxDepth == 0 || limits->maxDepth > SEARCH_MAX_DEPTH) {
    return false;
  }

  Position working = *pos;

  SearchContext context = {0};

  context.startTimeMs = getTimeMs();
  context.stopRequested = stopRequested;

  calculateTimeLimits(limits, &context);

  MoveList rootMoves;

  if (!movegenGenerateLegal(&working, &rootMoves))
    return false;

  if (rootMoves.count == 0) {
    if (positionIsInCheck(&working, working.sideToMove))
      result->score = -SEARCH_MATE_SCORE;
    else
      result->score = 0;

    result->elapsedMs = getTimeMs() - context.startTimeMs;

    return true;
  }

  result->bestMove = rootMoves.moves[0];
  result->score = evaluationEvaluate(&working);

  Move previousBestMove = MOVE_NONE;

  for (unsigned int currentDepth = 1; currentDepth <= limits->maxDepth;
       ++currentDepth) {

    Move currentBestMove = MOVE_NONE;
    int currentScore = 0;

    if (!negamax(&working, (int)currentDepth, -SEARCH_INFINITY, SEARCH_INFINITY,
                 0, previousBestMove, &context, &currentBestMove,
                 &currentScore)) {
      if (context.stopped)
        break;

      return false;
    }

    result->bestMove = currentBestMove;
    result->score = currentScore;
    result->depth = currentDepth;

    previousBestMove = currentBestMove;

    const uint64_t elapsed = getTimeMs() - context.startTimeMs;

    if (context.softTimeMs > 0 && elapsed >= context.softTimeMs)
      break;

    if (currentBestMove == MOVE_NONE)
      break;
  }

  result->nodes = context.nodes;
  result->ttHits = context.ttHits;
  result->ttCutoffs = context.ttCutoffs;
  result->elapsedMs = getTimeMs() - context.startTimeMs;

  return true;
}
bool searchFindBestMove(const Position *pos, unsigned int depth,
                        SearchResult *result) {
  SearchLimits limits = {.maxDepth = depth};

  atomic_bool stopRequested;
  atomic_init(&stopRequested, false);

  return searchFindBestMoveWithLimits(pos, &limits, &stopRequested, result);
}