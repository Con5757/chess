#include "../src/movegen/movegen.h"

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

static bool hasMove(const MoveList *list, int from, int to, int promotion,
                    uint8_t flags) {
  for (size_t i = 0; i < list->count; ++i) {
    Move move = list->moves[i];

    if (moveFrom(move) == from && moveTo(move) == to &&
        movePromotionPiece(move) == promotion && moveFlags(move) == flags) {
      return true;
    }
  }

  return false;
}

static void testStartingPosition(void) {
  Position pos;
  MoveList list;

  positionStart(&pos);

  CHECK(movegenGeneratePseudoLegal(&pos, &list));
  CHECK(list.count == 20);

  /* Pawn movement. */
  CHECK(hasMove(&list, 12, 20, MOVE_NO_PROMOTION, 0));

  CHECK(hasMove(&list, 12, 28, MOVE_NO_PROMOTION, MOVE_FLAG_DOUBLE_PAWN_PUSH));

  /* Knight movement. */
  CHECK(hasMove(&list, 1, 16, MOVE_NO_PROMOTION, 0));
  CHECK(hasMove(&list, 1, 18, MOVE_NO_PROMOTION, 0));

  CHECK(hasMove(&list, 6, 21, MOVE_NO_PROMOTION, 0));
  CHECK(hasMove(&list, 6, 23, MOVE_NO_PROMOTION, 0));
}

static void testBlackToMove(void) {
  Position pos;
  MoveList list;

  CHECK(positionFromFen(
      &pos, "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1"));

  CHECK(movegenGeneratePseudoLegal(&pos, &list));

  CHECK(list.count == 20);

  CHECK(hasMove(&list, 52, 36, MOVE_NO_PROMOTION, MOVE_FLAG_DOUBLE_PAWN_PUSH));
}

static void testEnPassant(void) {
  Position pos;
  MoveList list;

  CHECK(positionFromFen(&pos, "4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1"));

  CHECK(movegenGeneratePseudoLegal(&pos, &list));

  CHECK(hasMove(&list, 36, 43, MOVE_NO_PROMOTION,
                MOVE_FLAG_CAPTURE | MOVE_FLAG_EN_PASSANT));
}

static void testPromotions(void) {
  Position pos;
  MoveList list;

  CHECK(positionFromFen(&pos, "4k3/P7/8/8/8/8/8/4K3 w - - 0 1"));

  CHECK(movegenGeneratePseudoLegal(&pos, &list));

  int promotionCount = 0;

  for (size_t i = 0; i < list.count; ++i) {
    Move move = list.moves[i];

    if (moveFrom(move) == 48 && moveTo(move) == 56) {
      ++promotionCount;
    }
  }

  CHECK(promotionCount == 4);

  CHECK(hasMove(&list, 48, 56, QUEEN, 0));
  CHECK(hasMove(&list, 48, 56, ROOK, 0));
  CHECK(hasMove(&list, 48, 56, BISHOP, 0));
  CHECK(hasMove(&list, 48, 56, KNIGHT, 0));
}

static void testCastling(void) {
  Position pos;
  MoveList list;

  CHECK(positionFromFen(&pos, "r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1"));

  CHECK(movegenGeneratePseudoLegal(&pos, &list));

  CHECK(hasMove(&list, 4, 6, MOVE_NO_PROMOTION, MOVE_FLAG_CASTLING));

  CHECK(hasMove(&list, 4, 2, MOVE_NO_PROMOTION, MOVE_FLAG_CASTLING));
}

static void testCastlingThroughCheck(void) {
  Position pos;
  MoveList list;

  /*
   * Black rook on f8 attacks f1.
   * White cannot castle kingside through f1.
   */
  CHECK(positionFromFen(&pos, "5r1k/8/8/8/8/8/8/4K2R w K - 0 1"));

  CHECK(movegenGeneratePseudoLegal(&pos, &list));

  CHECK(!hasMove(&list, 4, 6, MOVE_NO_PROMOTION, MOVE_FLAG_CASTLING));
}

static void testKingCannotBeCaptured(void) {
  Position pos;
  MoveList list;

  CHECK(positionFromFen(&pos, "4k3/8/8/8/8/8/8/4R1K1 w - - 0 1"));

  CHECK(movegenGeneratePseudoLegal(&pos, &list));

  CHECK(!hasMove(&list, 4, 60, MOVE_NO_PROMOTION, MOVE_FLAG_CAPTURE));
}

static void testPinnedPieceIsStillPseudoLegal(void) {
  Position pos;
  MoveList list;

  CHECK(positionFromFen(&pos, "4r1k1/8/8/8/8/8/4R3/4K3 w - - 0 1"));

  CHECK(movegenGeneratePseudoLegal(&pos, &list));

  /*
   * The rook can geometrically move from e2 to d2.
   * Doing so exposes the white king to the black rook.
   *
   * Pseudo-legal generation intentionally includes it.
   */
  CHECK(hasMove(&list, 12, 11, MOVE_NO_PROMOTION, 0));
}

static void testInvalidArguments(void) {
  Position pos;
  MoveList list;

  positionStart(&pos);

  CHECK(!movegenGeneratePseudoLegal(NULL, &list));
  CHECK(!movegenGeneratePseudoLegal(&pos, NULL));
}

int main(void) {
  testStartingPosition();
  testBlackToMove();
  testEnPassant();
  testPromotions();
  testCastling();
  testCastlingThroughCheck();
  testKingCannotBeCaptured();
  testPinnedPieceIsStillPseudoLegal();
  testInvalidArguments();

  if (failures != 0) {
    fprintf(stderr, "%d move generation test(s) failed.\n", failures);
    return EXIT_FAILURE;
  }

  puts("All move generation tests passed.");

  return EXIT_SUCCESS;
}