#include "../src/search/staticExchangeEvaluation.h"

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
         a->castlingRights == b->castlingRights && a->epSquare == b->epSquare;
}

static void testRecaptureChain(void) {
  Position pos;

  CHECK(positionFromFen(&pos, "3r2k1/8/8/3p4/2P1Q3/8/8/4K3 w - - 0 1"));

  const Move move = moveCreate(28, 35, MOVE_NO_PROMOTION, MOVE_FLAG_CAPTURE);

  CHECK(staticExchangeEvaluation(&pos, move) == -300);
}

static void testSafeCapture(void) {
  Position pos;
  Position original;

  CHECK(positionFromFen(&pos, "4k3/8/8/3p4/4P3/8/8/4K3 w - - 0 1"));

  original = pos;

  const Move move = moveCreate(28, 35, MOVE_NO_PROMOTION, MOVE_FLAG_CAPTURE);

  CHECK(staticExchangeEvaluation(&pos, move) == 100);
  CHECK(positionsEqual(&pos, &original));
}

static void testLosingCapture(void) {
  Position pos;

  CHECK(positionFromFen(&pos, "3r2k1/8/8/3p4/4Q3/8/8/4K3 w - - 0 1"));

  const Move move = moveCreate(28, 35, MOVE_NO_PROMOTION, MOVE_FLAG_CAPTURE);

  CHECK(staticExchangeEvaluation(&pos, move) == -800);
}

static void testEnPassant(void) {
  Position pos;

  CHECK(positionFromFen(&pos, "4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1"));

  const Move move = moveCreate(36, 43, MOVE_NO_PROMOTION,
                               MOVE_FLAG_CAPTURE | MOVE_FLAG_EN_PASSANT);

  CHECK(staticExchangeEvaluation(&pos, move) == 100);
}

static void testPromotionCapture(void) {
  Position pos;

  CHECK(positionFromFen(&pos, "4k2r/6P1/8/8/8/8/8/4K3 w - - 0 1"));

  const Move move = moveCreate(54, 63, QUEEN, MOVE_FLAG_CAPTURE);

  CHECK(staticExchangeEvaluation(&pos, move) == 1300);
}

static void testQuietMove(void) {
  Position pos;

  positionStart(&pos);

  const Move move =
      moveCreate(12, 28, MOVE_NO_PROMOTION, MOVE_FLAG_DOUBLE_PAWN_PUSH);

  CHECK(staticExchangeEvaluation(&pos, move) == 0);
}

int main(void) {
  testSafeCapture();
  testLosingCapture();
  testEnPassant();
  testPromotionCapture();
  testRecaptureChain();
  testQuietMove();

  if (failures != 0) {
    fprintf(stderr, "%d SEE test(s) failed.\n", failures);
    return EXIT_FAILURE;
  }

  puts("All SEE tests passed.");
  return EXIT_SUCCESS;
}