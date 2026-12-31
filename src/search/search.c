#define _POSIX_C_SOURCE 200809L

#include "search.h"

#include "staticExchangeEvaluation.h"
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

#define SEARCH_MAX_QPLY 32
#define HISTORY_MAX_SCORE 4096
#define SEARCH_INITIAL_ASPIRATION_WINDOW 50
#define SEARCH_NULL_MOVE_MIN_DEPTH 3
#define SEARCH_LMR_MIN_DEPTH 3
#define SEARCH_LMR_MIN_MOVE_INDEX 3
#define SEARCH_LMR_HISTORY_THRESHOLD 400

typedef struct {
  uint64_t nodes;
  uint64_t qnodes;
  uint64_t ttHits;
  uint64_t ttCutoffs;

  uint64_t nullMoveAttempts;
  uint64_t nullMoveCutoffs;
  uint64_t lmrReductions;
  uint64_t lmrResearches;

  uint64_t startTimeMs;
  uint64_t softTimeMs;
  uint64_t hardTimeMs;

  Move killerMoves[SEARCH_MAX_DEPTH][2];
  int history[2][64][64];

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
static Color oppositeColor(Color color) {
  return color == WHITE ? BLACK : WHITE;
}
static bool hasSufficientNonPawnMaterial(const Position *pos, Color color) {
  const BitBoard majorPieces =
      pos->pieces[color][ROOK] | pos->pieces[color][QUEEN];
  const BitBoard minorPieces =
      pos->pieces[color][KNIGHT] | pos->pieces[color][BISHOP];

  return majorPieces != 0 || (minorPieces & (minorPieces - 1)) != 0;
}
static Position createNullMovePosition(const Position *pos) {
  Position nullPosition = *pos;
  const Color movingColor = pos->sideToMove;
  nullPosition.sideToMove = oppositeColor(movingColor);
  nullPosition.epSquare = NO_SQUARE;

  if (nullPosition.halfmoveClock < UINT32_MAX)
    ++nullPosition.halfmoveClock;
  if (movingColor == BLACK && nullPosition.fullmoveNumber < UINT32_MAX)
    ++nullPosition.fullmoveNumber;

  return nullPosition;
}
static bool isKillerMove(const SearchContext *context, int ply, Move move) {
  if (context == NULL || ply < 0 || ply >= SEARCH_MAX_DEPTH)
    return false;

  return context->killerMoves[ply][0] == move ||
         context->killerMoves[ply][1] == move;
}
static int calculateLateMoveReduction(int depth, size_t moveIndex) {
  int reduction = 1;

  if (depth >= 6 && moveIndex >= 6)
    ++reduction;
  if (depth >= 10 && moveIndex >= 12)
    ++reduction;
  if (reduction > depth - 2)
    reduction = depth - 2;

  return reduction;
}
static bool isQuietMove(Move move) {
  const uint8_t flags = moveFlags(move);
  return (flags & MOVE_FLAG_CAPTURE) == 0 &&
         movePromotionPiece(move) == MOVE_NO_PROMOTION;
}
static void recordKillerMove(SearchContext *context, int ply, Move move) {
  if (context == NULL || !isQuietMove(move) || ply < 0 ||
      ply >= SEARCH_MAX_DEPTH)
    return;
  if (context->killerMoves[ply][0] == move)
    return;

  context->killerMoves[ply][1] = context->killerMoves[ply][0];
  context->killerMoves[ply][0] = move;
}
static void updateHistoryScore(SearchContext *context, Color color, Move move,
                               int depth) {
  if (context == NULL || color < WHITE || color > BLACK || !isQuietMove(move) ||
      depth <= 0)
    return;

  const int from = moveFrom(move);
  const int to = moveTo(move);
  int *score = &context->history[color][from][to];

  int bonus = depth * depth;
  if (bonus > HISTORY_MAX_SCORE)
    bonus = HISTORY_MAX_SCORE;

  *score += bonus - (*score * bonus) / HISTORY_MAX_SCORE;
}
static int moveOrderingScore(const Position *pos, Move move, Move preferredMove,
                             const SearchContext *context, int ply) {
  if (move == preferredMove && move != MOVE_NONE)
    return 1000000;

  const int from = moveFrom(move);
  const int to = moveTo(move);
  const Color color = pos->sideToMove;
  const uint8_t flags = moveFlags(move);

  int score = 0;

  if ((flags & MOVE_FLAG_CAPTURE) != 0) {
    const int exchangeScore = staticExchangeEvaluation(pos, move);

    if (exchangeScore >= 0)
      score += 10000 + exchangeScore;
    else
      score += exchangeScore;
  }

  const int promotion = movePromotionPiece(move);

  if (promotion != MOVE_NO_PROMOTION && (flags & MOVE_FLAG_CAPTURE) == 0) {
    score += 8000 + orderingValues[promotion];
  }

  if ((flags & MOVE_FLAG_CASTLING) != 0)
    score += 40;

  if (isQuietMove(move)) {
    if (ply >= 0 && ply < SEARCH_MAX_DEPTH) {
      if (context->killerMoves[ply][0] == move)
        return 9000;

      if (context->killerMoves[ply][1] == move)
        return 8000;
    }

    score += context->history[color][from][to];
  }

  return score;
}
static void orderMoves(const Position *pos, MoveList *moves, Move preferredMove,
                       const SearchContext *context, int ply) {
  for (size_t i = 0; i < moves->count; ++i) {
    size_t bestIndex = i;

    int bestScore =
        moveOrderingScore(pos, moves->moves[i], preferredMove, context, ply);

    for (size_t j = i + 1; j < moves->count; ++j) {
      const int score =
          moveOrderingScore(pos, moves->moves[j], preferredMove, context, ply);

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
static bool quiescence(Position *pos, int alpha, int beta, int ply,
                       unsigned int qply, SearchContext *context,
                       int *scoreOut) {
  if (shouldStop(context))
    return false;
  if (context->nodes == UINT64_MAX || context->qnodes == UINT64_MAX)
    return false;

  ++context->nodes;
  ++context->qnodes;

  MoveList legalMoves;
  if (!movegenGenerateLegal(pos, &legalMoves))
    return false;

  const bool inCheck = positionIsInCheck(pos, pos->sideToMove);
  if (legalMoves.count == 0) {
    if (inCheck)
      *scoreOut = -SEARCH_MATE_SCORE + ply;
    else
      *scoreOut = 0;

    return true;
  }

  if (qply >= SEARCH_MAX_QPLY) {
    if (!inCheck) {
      *scoreOut = evaluationEvaluate(pos);
      return true;
    }

    int bestScore = -SEARCH_INFINITY;
    for (size_t i = 0; i < legalMoves.count; ++i) {
      const Move move = legalMoves.moves[i];
      MoveUndo undo;

      if (!positionMakeMove(pos, move, &undo))
        return false;

      const int score = -evaluationEvaluate(pos);
      positionUnmakeMove(pos, move, &undo);

      if (score > bestScore)
        bestScore = score;
    }

    *scoreOut = bestScore;
    return true;
  }

  int bestScore = -SEARCH_INFINITY;
  if (!inCheck) {
    const int standPat = evaluationEvaluate(pos);

    bestScore = standPat;
    if (standPat >= beta) {
      *scoreOut = standPat;
      return true;
    }
    if (standPat > alpha)
      alpha = standPat;
  }

  MoveList tacticalMoves = {0};

  for (size_t i = 0; i < legalMoves.count; ++i) {
    const Move move = legalMoves.moves[i];
    const uint8_t flags = moveFlags(move);
    const bool isCapture = (flags & MOVE_FLAG_CAPTURE) != 0;
    const bool isPromotion = movePromotionPiece(move) != MOVE_NO_PROMOTION;

    if (inCheck || isCapture || isPromotion)
      tacticalMoves.moves[tacticalMoves.count++] = move;
  }

  orderMoves(pos, &tacticalMoves, MOVE_NONE, context, ply);

  for (size_t i = 0; i < tacticalMoves.count; ++i) {
    const Move move = tacticalMoves.moves[i];
    MoveUndo undo;

    if (!positionMakeMove(pos, move, &undo))
      return false;

    int childScore = 0;
    const bool success =
        quiescence(pos, -beta, -alpha, ply + 1, qply + 1, context, &childScore);
    positionUnmakeMove(pos, move, &undo);

    if (!success)
      return false;

    const int score = -childScore;
    if (score > bestScore)
      bestScore = score;
    if (score > alpha)
      alpha = score;
    if (alpha >= beta) {
      *scoreOut = bestScore;
      return true;
    }
  }

  *scoreOut = bestScore;
  return true;
}
static bool negamax(Position *pos, int depth, int alpha, int beta, int ply,
                    bool allowNullMove, Move preferredMove,
                    SearchContext *context, Move *bestMoveOut, int *scoreOut) {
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

  const bool inCheck = positionIsInCheck(pos, pos->sideToMove);

  if (legalMoves.count == 0) {
    if (inCheck)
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
    return quiescence(pos, alpha, beta, ply, 0, context, scoreOut);
  }

  if (alpha >= beta) {
    *scoreOut = alpha;
    return true;
  }

  const bool zeroWindow = beta - alpha == 1;

  const bool outsideMateWindow = beta < SEARCH_MATE_SCORE - SEARCH_MAX_DEPTH &&
                                 beta > -SEARCH_MATE_SCORE + SEARCH_MAX_DEPTH;

  if (allowNullMove && ply > 0 && depth >= SEARCH_NULL_MOVE_MIN_DEPTH &&
      zeroWindow && !inCheck && outsideMateWindow &&
      hasSufficientNonPawnMaterial(pos, pos->sideToMove)) {

    const int nullReduction = 2 + depth / 4;
    const int nullDepth = depth - 1 - nullReduction;

    if (nullDepth >= 0) {
      Position nullPosition = createNullMovePosition(pos);

      int nullChildScore = 0;

      ++context->nullMoveAttempts;

      const bool success =
          negamax(&nullPosition, nullDepth, -beta, -beta + 1, ply + 1, false,
                  MOVE_NONE, context, NULL, &nullChildScore);

      if (!success)
        return false;

      const int nullScore = -nullChildScore;

      if (nullScore >= beta) {
        int cutoffScore = nullScore;
        bool verified = true;

        if (depth >= 6) {
          int verificationScore = 0;

          if (!negamax(pos, depth - nullReduction, beta - 1, beta, ply, false,
                       MOVE_NONE, context, NULL, &verificationScore)) {
            return false;
          }

          verified = verificationScore >= beta;
          cutoffScore = verificationScore;
        }

        if (verified) {
          ++context->nullMoveCutoffs;

          *scoreOut = cutoffScore;

          transpositionTableStore(key, depth, scoreToTable(cutoffScore, ply),
                                  TT_BOUND_LOWER, tableMove);

          return true;
        }
      }
    }
  }

  const Move orderingMove =
      preferredMove != MOVE_NONE ? preferredMove : tableMove;

  orderMoves(pos, &legalMoves, orderingMove, context, ply);

  int bestScore = -SEARCH_INFINITY;
  Move bestMove = MOVE_NONE;

  for (size_t i = 0; i < legalMoves.count; ++i) {
    const Move move = legalMoves.moves[i];

    const Color movingColor = pos->sideToMove;

    MoveUndo undo;

    if (!positionMakeMove(pos, move, &undo))
      return false;

    int reduction = 0;

    if (i >= SEARCH_LMR_MIN_MOVE_INDEX && depth >= SEARCH_LMR_MIN_DEPTH &&
        !inCheck && isQuietMove(move) && move != orderingMove &&
        !isKillerMove(context, ply, move) &&
        (moveFlags(move) & MOVE_FLAG_CASTLING) == 0) {

      const int historyScore =
          context->history[movingColor][moveFrom(move)][moveTo(move)];

      const bool givesCheck = positionIsInCheck(pos, pos->sideToMove);

      if (historyScore < SEARCH_LMR_HISTORY_THRESHOLD && !givesCheck) {

        reduction = calculateLateMoveReduction(depth, i);

        if (reduction > 0)
          ++context->lmrReductions;
      }
    }

    int childScore = 0;
    bool success;

    if (i == 0) {
      success = negamax(pos, depth - 1, -beta, -alpha, ply + 1, true, MOVE_NONE,
                        context, NULL, &childScore);
    } else {
      success = negamax(pos, depth - 1 - reduction, -alpha - 1, -alpha, ply + 1,
                        true, MOVE_NONE, context, NULL, &childScore);
      if (success && reduction > 0 && -childScore > alpha) {

        ++context->lmrResearches;

        success = negamax(pos, depth - 1, -alpha - 1, -alpha, ply + 1, true,
                          MOVE_NONE, context, NULL, &childScore);
      }

      if (success) {
        const int nullWindowScore = -childScore;

        if (nullWindowScore > alpha && nullWindowScore < beta) {

          success = negamax(pos, depth - 1, -beta, -alpha, ply + 1, true,
                            MOVE_NONE, context, NULL, &childScore);
        }
      }
    }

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

    if (alpha >= beta) {
      if (isQuietMove(move)) {
        recordKillerMove(context, ply, move);

        updateHistoryScore(context, movingColor, move, depth);
      }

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

    int aspirationWindow = SEARCH_INITIAL_ASPIRATION_WINDOW;
    int alpha = -SEARCH_INFINITY;
    int beta = SEARCH_INFINITY;

    if (currentDepth > 1) {
      alpha = result->score - aspirationWindow;
      beta = result->score + aspirationWindow;

      if (alpha < -SEARCH_INFINITY)
        alpha = -SEARCH_INFINITY;

      if (beta > SEARCH_INFINITY)
        beta = SEARCH_INFINITY;
    }

    for (;;) {
      currentBestMove = MOVE_NONE;
      currentScore = 0;

      if (!negamax(&working, (int)currentDepth, alpha, beta, 0, true,
                   previousBestMove, &context, &currentBestMove,
                   &currentScore)) {
        if (context.stopped)
          break;

        return false;
      }

      if (currentScore > alpha && currentScore < beta)
        break;

      if (alpha == -SEARCH_INFINITY && beta == SEARCH_INFINITY)
        break;

      if (aspirationWindow < SEARCH_INFINITY / 2) {
        aspirationWindow *= 2;
      } else {
        alpha = -SEARCH_INFINITY;
        beta = SEARCH_INFINITY;
        continue;
      }

      alpha = result->score - aspirationWindow;
      beta = result->score + aspirationWindow;

      if (alpha < -SEARCH_INFINITY)
        alpha = -SEARCH_INFINITY;

      if (beta > SEARCH_INFINITY)
        beta = SEARCH_INFINITY;
    }

    if (context.stopped)
      break;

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
  result->qnodes = context.qnodes;
  result->ttHits = context.ttHits;
  result->ttCutoffs = context.ttCutoffs;

  result->nullMoveAttempts = context.nullMoveAttempts;
  result->nullMoveCutoffs = context.nullMoveCutoffs;
  result->lmrReductions = context.lmrReductions;
  result->lmrResearches = context.lmrResearches;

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