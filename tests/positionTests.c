#include "../src/core/chess.h"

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

static void testStartPosition(void) {
  Position pos;

  positionStart(&pos);

  CHECK(pos.sideToMove == WHITE);

  CHECK(pos.castlingRights == (CASTLE_WHITE_KING | CASTLE_WHITE_QUEEN |
                               CASTLE_BLACK_KING | CASTLE_BLACK_QUEEN));

  CHECK(pos.epSquare == NO_SQUARE);
  CHECK(pos.halfmoveClock == 0);
  CHECK(pos.fullmoveNumber == 1);

  CHECK(pos.pieces[WHITE][PAWN] == UINT64_C(0x000000000000FF00));

  CHECK(pos.pieces[BLACK][PAWN] == UINT64_C(0x00FF000000000000));

  CHECK(pos.pieces[WHITE][KING] == squareBB(4));
  CHECK(pos.pieces[BLACK][KING] == squareBB(60));

  CHECK(pos.occupancy[WHITE] == UINT64_C(0x000000000000FFFF));

  CHECK(pos.occupancy[BLACK] == UINT64_C(0xFFFF000000000000));

  CHECK(pos.all == UINT64_C(0xFFFF00000000FFFF));
}

static void testFenParsing(void) {
  Position pos = {0};

  const char *fen =
      "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1";

  CHECK(positionFromFen(&pos, fen));

  CHECK(pos.sideToMove == BLACK);
  CHECK(pos.epSquare == 20);
  CHECK(pos.halfmoveClock == 0);
  CHECK(pos.fullmoveNumber == 1);

  CHECK((pos.pieces[WHITE][PAWN] & squareBB(28)) != 0);
  CHECK((pos.all & squareBB(20)) == 0);
}

static void testInvalidFenDoesNotModifyPosition(void) {
  Position pos;

  positionStart(&pos);

  BitBoard originalWhite = pos.occupancy[WHITE];
  BitBoard originalBlack = pos.occupancy[BLACK];

  Color originalSide = pos.sideToMove;
  uint8_t originalCastling = pos.castlingRights;
  int8_t originalEp = pos.epSquare;

  CHECK(!positionFromFen(&pos, "this is not a FEN"));

  CHECK(!positionFromFen(
      &pos, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR x KQkq - 0 1"));

  CHECK(!positionFromFen(
      &pos, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq e3 0 1"));

  CHECK(pos.occupancy[WHITE] == originalWhite);
  CHECK(pos.occupancy[BLACK] == originalBlack);

  CHECK(pos.sideToMove == originalSide);
  CHECK(pos.castlingRights == originalCastling);
  CHECK(pos.epSquare == originalEp);
}

int main(void) {
  testStartPosition();
  testFenParsing();
  testInvalidFenDoesNotModifyPosition();

  if (failures != 0) {
    fprintf(stderr, "%d test(s) failed.\n", failures);
    return EXIT_FAILURE;
  }

  puts("All position tests passed.");

  return EXIT_SUCCESS;
}