#include "../src/movegen/movegen.h"
#include "../src/search/search.h"

#include <stdio.h>
#include <stdlib.h>

static int failures = 0;

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      fprintf(stderr, "FAIL: %s (line %d)\n", #condition, __LINE__);           \
      ++failures;                                                              \
    }                                                                          \
  } while (0)

static bool positionsEqual(const Position *a, const Position *b) {
  for (int color = WHITE; color <= BLACK; ++color) {
    for (int piece = PAWN; piece <= KING; ++piece) {
      if (a->pieces[color][piece] != b->pieces[color][piece])
        return false;
    }

    if (a->occupancy[color] != b->occupancy[color])
      return false;
  }

  return a->all == b->all && a->sideToMove == b->sideToMove &&
         a->castlingRights == b->castlingRights && a->epSquare == b->epSquare &&
         a->halfmoveClock == b->halfmoveClock &&
         a->fullmoveNumber == b->fullmoveNumber;
}

static bool hasMove(const MoveList *list, Move move) {
  for (size_t i = 0; i < list->count; ++i) {
    if (list->moves[i] == move)
      return true;
  }

  return false;
}

static void testStartingPositionSearch(void) {
  Position pos;
  Position original;
  SearchResult result;
  MoveList legalMoves;

  positionStart(&pos);
  original = pos;

  CHECK(searchFindBestMove(&pos, 3, &result));

  CHECK(result.bestMove != MOVE_NONE);
  CHECK(result.depth == 3);
  CHECK(result.nodes > 0);
  CHECK(result.qnodes > 0);
  CHECK(result.nodes >= result.qnodes);

  CHECK(movegenGenerateLegal(&pos, &legalMoves));
  CHECK(hasMove(&legalMoves, result.bestMove));

  CHECK(positionsEqual(&pos, &original));
}

static void testFindsMateInOne(void) {
  Position pos;
  SearchResult result;

  CHECK(positionFromFen(&pos, "7k/8/5KQ1/8/8/8/8/8 w - - 0 1"));

  CHECK(searchFindBestMove(&pos, 1, &result));

  CHECK(moveFrom(result.bestMove) == 46);
  CHECK(moveTo(result.bestMove) == 54);
  CHECK(result.score == SEARCH_MATE_SCORE - 1);
}

static void testCheckmatePosition(void) {
  Position pos;
  SearchResult result;

  CHECK(positionFromFen(&pos, "7k/6Q1/6K1/8/8/8/8/8 b - - 0 1"));

  CHECK(searchFindBestMove(&pos, 3, &result));

  CHECK(result.bestMove == MOVE_NONE);
  CHECK(result.score == -SEARCH_MATE_SCORE);
}

static void testStalematePosition(void) {
  Position pos;
  SearchResult result;

  CHECK(positionFromFen(&pos, "7k/5Q2/6K1/8/8/8/8/8 b - - 0 1"));

  CHECK(searchFindBestMove(&pos, 3, &result));

  CHECK(result.bestMove == MOVE_NONE);
  CHECK(result.score == 0);
}

static void testTranspositionTableReuse(void) {
  Position pos;
  MoveList legalMoves;
  SearchResult first;
  SearchResult second;

  positionStart(&pos);

  searchClearTranspositionTable();

  CHECK(searchFindBestMove(&pos, 4, &first));
  CHECK(first.bestMove != MOVE_NONE);
  CHECK(first.depth == 4);

  CHECK(searchFindBestMove(&pos, 4, &second));
  CHECK(second.bestMove != MOVE_NONE);
  CHECK(second.depth == 4);

  CHECK(second.ttHits > 0);
  CHECK(second.score == first.score);

  CHECK(movegenGenerateLegal(&pos, &legalMoves));
  CHECK(hasMove(&legalMoves, second.bestMove));
}

static void testFindsFreeQueenCapture(void) {
  Position pos;
  Position original;
  SearchResult result;

  CHECK(positionFromFen(&pos, "4k3/8/8/3q4/4P3/8/8/4K3 w - - 0 1"));

  original = pos;

  CHECK(searchFindBestMove(&pos, 2, &result));

  CHECK(result.bestMove != MOVE_NONE);

  CHECK(moveFrom(result.bestMove) == 28);
  CHECK(moveTo(result.bestMove) == 35);

  CHECK(positionsEqual(&pos, &original));
}
static void testSelectiveSearchCounters(void) {
  Position pos;
  SearchResult result;

  positionStart(&pos);

  searchClearTranspositionTable();

  CHECK(searchFindBestMove(&pos, 5, &result));

  CHECK(result.bestMove != MOVE_NONE);
  CHECK(result.depth == 5);

  CHECK(result.nullMoveAttempts > 0);
  CHECK(result.lmrReductions > 0);

  CHECK(result.lmrResearches <= result.lmrReductions);
}

static void testNullMoveDisabledInPawnEndgame(void) {
  Position pos;
  SearchResult result;

  CHECK(positionFromFen(&pos, "8/8/8/8/8/2k5/2p5/K7 w - - 0 1"));

  searchClearTranspositionTable();

  CHECK(searchFindBestMove(&pos, 5, &result));

  CHECK(result.nullMoveAttempts == 0);
}
static void testInvalidArguments(void) {
  Position pos;
  SearchResult result;

  positionStart(&pos);

  CHECK(!searchFindBestMove(NULL, 3, &result));
  CHECK(!searchFindBestMove(&pos, 0, &result));
  CHECK(!searchFindBestMove(&pos, SEARCH_MAX_DEPTH + 1, &result));
  CHECK(!searchFindBestMove(&pos, 3, NULL));
}

int main(void) {
  testStartingPositionSearch();
  testFindsMateInOne();
  testCheckmatePosition();
  testStalematePosition();
  testTranspositionTableReuse();
  testFindsFreeQueenCapture();
  testSelectiveSearchCounters();
  testNullMoveDisabledInPawnEndgame();
  testInvalidArguments();

  if (failures != 0) {
    fprintf(stderr, "%d search test(s) failed.\n", failures);
    return EXIT_FAILURE;
  }

  puts("All search tests passed.");
  return EXIT_SUCCESS;
}