#include "../src/core/move.h"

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

static void testQuietMove(void) {
  Move move = moveCreate(12, 28, MOVE_NO_PROMOTION, 0);

  CHECK(move != MOVE_NONE);
  CHECK(moveFrom(move) == 12);
  CHECK(moveTo(move) == 28);
  CHECK(movePromotionPiece(move) == MOVE_NO_PROMOTION);
  CHECK(moveFlags(move) == 0);
}

static void testDoublePawnPush(void) {
  Move move = moveCreate(12, 28, MOVE_NO_PROMOTION, MOVE_FLAG_DOUBLE_PAWN_PUSH);

  CHECK(move != MOVE_NONE);

  CHECK((moveFlags(move) & MOVE_FLAG_DOUBLE_PAWN_PUSH) != 0);
}

static void testCapture(void) {
  Move move = moveCreate(28, 35, MOVE_NO_PROMOTION, MOVE_FLAG_CAPTURE);

  CHECK(move != MOVE_NONE);

  CHECK((moveFlags(move) & MOVE_FLAG_CAPTURE) != 0);
}

static void testEnPassant(void) {
  Move move = moveCreate(36, 43, MOVE_NO_PROMOTION,
                         MOVE_FLAG_CAPTURE | MOVE_FLAG_EN_PASSANT);

  CHECK(move != MOVE_NONE);

  CHECK((moveFlags(move) & MOVE_FLAG_EN_PASSANT) != 0);

  CHECK((moveFlags(move) & MOVE_FLAG_CAPTURE) != 0);
}

static void testCastling(void) {
  Move move = moveCreate(4, 6, MOVE_NO_PROMOTION, MOVE_FLAG_CASTLING);

  CHECK(move != MOVE_NONE);
  CHECK(moveFrom(move) == 4);
  CHECK(moveTo(move) == 6);

  CHECK((moveFlags(move) & MOVE_FLAG_CASTLING) != 0);
}

static void testPromotion(void) {
  const int pieces[] = {KNIGHT, BISHOP, ROOK, QUEEN};

  for (int i = 0; i < 4; ++i) {
    Move move = moveCreate(48, 56, pieces[i], 0);

    CHECK(move != MOVE_NONE);
    CHECK(movePromotionPiece(move) == pieces[i]);
  }
}

static void testCapturePromotion(void) {
  Move move = moveCreate(48, 57, QUEEN, MOVE_FLAG_CAPTURE);

  CHECK(move != MOVE_NONE);
  CHECK(movePromotionPiece(move) == QUEEN);
  CHECK((moveFlags(move) & MOVE_FLAG_CAPTURE) != 0);
}

static void testInvalidMoves(void) {
  CHECK(moveCreate(-1, 10, MOVE_NO_PROMOTION, 0) == MOVE_NONE);
  CHECK(moveCreate(10, 64, MOVE_NO_PROMOTION, 0) == MOVE_NONE);
  CHECK(moveCreate(10, 10, MOVE_NO_PROMOTION, 0) == MOVE_NONE);

  CHECK(moveCreate(10, 20, PAWN, 0) == MOVE_NONE);
  CHECK(moveCreate(10, 20, KING, 0) == MOVE_NONE);

  CHECK(moveCreate(10, 20, MOVE_NO_PROMOTION, 16) == MOVE_NONE);
}

int main(void) {
  testQuietMove();
  testDoublePawnPush();
  testCapture();
  testEnPassant();
  testCastling();
  testPromotion();
  testCapturePromotion();
  testInvalidMoves();

  if (failures != 0) {
    fprintf(stderr, "%d move test(s) failed.\n", failures);
    return EXIT_FAILURE;
  }

  puts("All move tests passed.");

  return EXIT_SUCCESS;
}