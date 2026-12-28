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

static bool hasMove(const MoveList *list, int from, int to) {
  for (size_t i = 0; i < list->count; ++i) {
    if (moveFrom(list->moves[i]) == from && moveTo(list->moves[i]) == to)
      return true;
  }

  return false;
}

static void testStartingPosition(void) {
  Position pos;
  MoveList list;

  positionStart(&pos);

  CHECK(movegenGenerateLegal(&pos, &list));
  CHECK(list.count == 20);
}

static void testPinnedRook(void) {
  Position pos;
  MoveList pseudo;
  MoveList legal;

  CHECK(positionFromFen(&pos, "4r1k1/8/8/8/8/8/4R3/4K3 w - - 0 1"));

  CHECK(movegenGeneratePseudoLegal(&pos, &pseudo));
  CHECK(movegenGenerateLegal(&pos, &legal));

  CHECK(hasMove(&pseudo, 12, 11));
  CHECK(!hasMove(&legal, 12, 11));

  CHECK(hasMove(&legal, 12, 20));
}

static void testCheckEvasion(void) {
  Position pos;
  MoveList list;

  CHECK(positionFromFen(&pos, "4r1k1/8/8/8/8/8/8/4K3 w - - 0 1"));

  CHECK(movegenGenerateLegal(&pos, &list));

  CHECK(list.count == 4);

  for (size_t i = 0; i < list.count; ++i)
    CHECK(moveFrom(list.moves[i]) == 4);
}

static void testEnPassantDiscoveredCheck(void) {
  Position pos;
  MoveList pseudo;
  MoveList legal;

  CHECK(positionFromFen(&pos, "k3r3/8/8/3pP3/8/8/8/4K3 w - d6 0 1"));

  CHECK(movegenGeneratePseudoLegal(&pos, &pseudo));
  CHECK(movegenGenerateLegal(&pos, &legal));

  CHECK(hasMove(&pseudo, 36, 43));
  CHECK(!hasMove(&legal, 36, 43));
}

static void testKingCanCaptureCheckingPiece(void) {
  Position pos;
  MoveList list;

  CHECK(positionFromFen(&pos, "4k3/8/8/8/8/8/4r3/4K3 w - - 0 1"));

  CHECK(movegenGenerateLegal(&pos, &list));

  /* The king can capture the checking rook. */
  CHECK(hasMove(&list, 4, 12));

  /* The rook still attacks the adjacent squares. */
  CHECK(!hasMove(&list, 4, 11));
  CHECK(!hasMove(&list, 4, 13));
}

static void testCheckmate(void) {
  Position pos;
  MoveList list;

  CHECK(positionFromFen(&pos, "7k/6Q1/6K1/8/8/8/8/8 b - - 0 1"));

  CHECK(movegenGenerateLegal(&pos, &list));
  CHECK(list.count == 0);
}

static void testStalemate(void) {
  Position pos;
  MoveList list;

  CHECK(positionFromFen(&pos, "7k/5Q2/6K1/8/8/8/8/8 b - - 0 1"));

  CHECK(movegenGenerateLegal(&pos, &list));
  CHECK(list.count == 0);
}

static void testInvalidArguments(void) {
  Position pos;
  MoveList list;

  positionStart(&pos);

  CHECK(!movegenGenerateLegal(NULL, &list));
  CHECK(!movegenGenerateLegal(&pos, NULL));
}

int main(void) {
  testStartingPosition();
  testPinnedRook();
  testCheckEvasion();
  testEnPassantDiscoveredCheck();
  testKingCanCaptureCheckingPiece();
  testCheckmate();
  testStalemate();
  testInvalidArguments();

  if (failures != 0) {
    fprintf(stderr, "%d legal move test(s) failed.\n", failures);
    return EXIT_FAILURE;
  }

  puts("All legal move tests passed.");

  return EXIT_SUCCESS;
}