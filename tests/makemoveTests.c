#include "../src/makemove/makemove.h"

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

static void testQuietMoveAndUndo(void) {
  Position pos;
  Position original;
  MoveUndo undo;

  positionStart(&pos);
  original = pos;

  Move move = moveCreate(12, 28, MOVE_NO_PROMOTION, MOVE_FLAG_DOUBLE_PAWN_PUSH);

  CHECK(positionMakeMove(&pos, move, &undo));

  CHECK((pos.pieces[WHITE][PAWN] & squareBB(12)) == 0);
  CHECK((pos.pieces[WHITE][PAWN] & squareBB(28)) != 0);

  CHECK(pos.sideToMove == BLACK);
  CHECK(pos.epSquare == 20);
  CHECK(pos.halfmoveClock == 0);
  CHECK(pos.fullmoveNumber == 1);

  positionUnmakeMove(&pos, move, &undo);

  CHECK(positionsEqual(&pos, &original));
}

static void testCaptureAndUndo(void) {
  Position pos;
  Position original;
  MoveUndo undo;

  CHECK(positionFromFen(&pos, "4k3/8/8/3p4/4P3/8/8/4K3 w - - 0 1"));

  original = pos;

  Move move = moveCreate(28, 35, MOVE_NO_PROMOTION, MOVE_FLAG_CAPTURE);

  CHECK(positionMakeMove(&pos, move, &undo));

  CHECK((pos.pieces[WHITE][PAWN] & squareBB(28)) == 0);
  CHECK((pos.pieces[WHITE][PAWN] & squareBB(35)) != 0);
  CHECK((pos.pieces[BLACK][PAWN] & squareBB(35)) == 0);

  CHECK(pos.halfmoveClock == 0);

  positionUnmakeMove(&pos, move, &undo);

  CHECK(positionsEqual(&pos, &original));
}

static void testEnPassantAndUndo(void) {
  Position pos;
  Position original;
  MoveUndo undo;

  CHECK(positionFromFen(&pos, "4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1"));

  original = pos;

  Move move = moveCreate(36, 43, MOVE_NO_PROMOTION,
                         MOVE_FLAG_CAPTURE | MOVE_FLAG_EN_PASSANT);

  CHECK(positionMakeMove(&pos, move, &undo));

  CHECK((pos.pieces[WHITE][PAWN] & squareBB(36)) == 0);
  CHECK((pos.pieces[WHITE][PAWN] & squareBB(43)) != 0);

  CHECK((pos.pieces[BLACK][PAWN] & squareBB(35)) == 0);

  positionUnmakeMove(&pos, move, &undo);

  CHECK(positionsEqual(&pos, &original));
}

static void testPromotionAndUndo(void) {
  Position pos;
  Position original;
  MoveUndo undo;

  CHECK(positionFromFen(&pos, "4k3/P7/8/8/8/8/8/4K3 w - - 0 1"));

  original = pos;

  Move move = moveCreate(48, 56, QUEEN, 0);

  CHECK(positionMakeMove(&pos, move, &undo));

  CHECK((pos.pieces[WHITE][PAWN] & squareBB(48)) == 0);
  CHECK((pos.pieces[WHITE][QUEEN] & squareBB(56)) != 0);

  positionUnmakeMove(&pos, move, &undo);

  CHECK(positionsEqual(&pos, &original));
}

static void testCastlingAndUndo(void) {
  Position pos;
  Position original;
  MoveUndo undo;

  CHECK(positionFromFen(&pos, "r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1"));

  original = pos;

  Move move = moveCreate(4, 6, MOVE_NO_PROMOTION, MOVE_FLAG_CASTLING);

  CHECK(positionMakeMove(&pos, move, &undo));

  CHECK((pos.pieces[WHITE][KING] & squareBB(4)) == 0);
  CHECK((pos.pieces[WHITE][KING] & squareBB(6)) != 0);

  CHECK((pos.pieces[WHITE][ROOK] & squareBB(7)) == 0);
  CHECK((pos.pieces[WHITE][ROOK] & squareBB(5)) != 0);

  CHECK((pos.castlingRights & CASTLE_WHITE_KING) == 0);
  CHECK((pos.castlingRights & CASTLE_WHITE_QUEEN) == 0);

  positionUnmakeMove(&pos, move, &undo);

  CHECK(positionsEqual(&pos, &original));
}

static void testBlackMoveCountersAndUndo(void) {
  Position pos;
  Position original;
  MoveUndo undo;

  CHECK(positionFromFen(
      &pos, "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1"));

  original = pos;

  Move move = moveCreate(52, 36, MOVE_NO_PROMOTION, MOVE_FLAG_DOUBLE_PAWN_PUSH);

  CHECK(positionMakeMove(&pos, move, &undo));

  CHECK(pos.sideToMove == WHITE);
  CHECK(pos.fullmoveNumber == 2);
  CHECK(pos.epSquare == 44);

  positionUnmakeMove(&pos, move, &undo);

  CHECK(positionsEqual(&pos, &original));
}

static void testRookMoveAndUndo(void) {
  Position pos;
  Position original;
  MoveUndo undo;

  CHECK(positionFromFen(&pos, "4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1"));

  original = pos;

  Move move = moveCreate(7, 15, MOVE_NO_PROMOTION, 0);

  CHECK(positionMakeMove(&pos, move, &undo));

  CHECK((pos.castlingRights & CASTLE_WHITE_KING) == 0);
  CHECK((pos.castlingRights & CASTLE_WHITE_QUEEN) != 0);

  positionUnmakeMove(&pos, move, &undo);

  CHECK(positionsEqual(&pos, &original));
}

static void testCapturedRookRemovesCastlingRight(void) {
  Position pos;
  Position original;
  MoveUndo undo;

  CHECK(positionFromFen(&pos, "r3k2r/8/8/8/8/8/8/R3K2R b KQkq - 0 1"));

  original = pos;

  Move move = moveCreate(63, 7, MOVE_NO_PROMOTION, MOVE_FLAG_CAPTURE);

  CHECK(positionMakeMove(&pos, move, &undo));

  CHECK((pos.castlingRights & CASTLE_WHITE_KING) == 0);
  CHECK((pos.castlingRights & CASTLE_BLACK_KING) == 0);

  CHECK((pos.castlingRights & CASTLE_WHITE_QUEEN) != 0);
  CHECK((pos.castlingRights & CASTLE_BLACK_QUEEN) != 0);

  positionUnmakeMove(&pos, move, &undo);

  CHECK(positionsEqual(&pos, &original));
}

static void testInvalidMoves(void) {
  Position pos;
  MoveUndo undo;

  positionStart(&pos);

  CHECK(!positionMakeMove(NULL, MOVE_NONE, &undo));
  CHECK(!positionMakeMove(&pos, MOVE_NONE, NULL));
  CHECK(!positionMakeMove(&pos, MOVE_NONE, &undo));

  Move emptySquareMove = moveCreate(40, 41, MOVE_NO_PROMOTION, 0);

  CHECK(!positionMakeMove(&pos, emptySquareMove, &undo));
}

int main(void) {
  testQuietMoveAndUndo();
  testCaptureAndUndo();
  testEnPassantAndUndo();
  testPromotionAndUndo();
  testCastlingAndUndo();
  testBlackMoveCountersAndUndo();
  testRookMoveAndUndo();
  testCapturedRookRemovesCastlingRight();
  testInvalidMoves();

  if (failures != 0) {
    fprintf(stderr, "%d make/unmake test(s) failed.\n", failures);
    return EXIT_FAILURE;
  }

  puts("All make/unmake tests passed.");

  return EXIT_SUCCESS;
}