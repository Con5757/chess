#include "../src/attacks/attacks.h"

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

static void testWhitePawnAttacks(void) {
  Position pos;

  CHECK(positionFromFen(&pos, "4k3/8/8/8/4P3/8/8/4K3 w - - 0 1"));

  CHECK(positionIsSquareAttacked(&pos, 35, WHITE));
  CHECK(positionIsSquareAttacked(&pos, 37, WHITE));

  CHECK(!positionIsSquareAttacked(&pos, 34, WHITE));
}

static void testBlackPawnAttacks(void) {
  Position pos;

  CHECK(positionFromFen(&pos, "4k3/8/8/4p3/8/8/8/4K3 b - - 0 1"));

  CHECK(positionIsSquareAttacked(&pos, 27, BLACK));
  CHECK(positionIsSquareAttacked(&pos, 29, BLACK));

  CHECK(!positionIsSquareAttacked(&pos, 26, BLACK));
}

static void testKnightAttacks(void) {
  Position pos;

  CHECK(positionFromFen(&pos, "4k3/8/8/8/3N4/8/8/4K3 w - - 0 1"));

  CHECK(positionIsSquareAttacked(&pos, 37, WHITE));
  CHECK(positionIsSquareAttacked(&pos, 44, WHITE));

  CHECK(!positionIsSquareAttacked(&pos, 45, WHITE));
}

static void testBishopAttacks(void) {
  Position pos;

  CHECK(positionFromFen(&pos, "4k3/8/8/4p3/3B4/8/8/4K3 w - - 0 1"));
  CHECK(positionIsSquareAttacked(&pos, 36, WHITE));
  CHECK(!positionIsSquareAttacked(&pos, 45, WHITE));
}

static void testRookAttacks(void) {
  Position pos;

  CHECK(positionFromFen(&pos, "4k3/8/p7/8/R7/8/8/4K3 w - - 0 1"));

  CHECK(positionIsSquareAttacked(&pos, 40, WHITE));
  CHECK(!positionIsSquareAttacked(&pos, 48, WHITE));
}

static void testQueenAttacks(void) {
  Position pos;

  CHECK(positionFromFen(&pos, "4k3/8/8/8/3Q4/8/8/4K3 w - - 0 1"));

  CHECK(positionIsSquareAttacked(&pos, 54, WHITE));
}

static void testKingAttacks(void) {
  Position pos;

  CHECK(positionFromFen(&pos, "4k3/8/8/8/8/8/8/4K3 w - - 0 1"));

  CHECK(positionIsSquareAttacked(&pos, 5, WHITE));
}

static void testInvalidArguments(void) {
  Position pos;

  positionStart(&pos);

  CHECK(!positionIsSquareAttacked(NULL, 20, WHITE));
  CHECK(!positionIsSquareAttacked(&pos, -1, WHITE));
  CHECK(!positionIsSquareAttacked(&pos, 64, WHITE));
  CHECK(!positionIsSquareAttacked(&pos, 20, (Color)2));
}
static void testCheckDetection(void) {
  Position pos;

  CHECK(positionFromFen(&pos, "4k3/8/8/8/8/8/4r3/4K3 w - - 0 1"));

  CHECK(positionIsInCheck(&pos, WHITE));
  CHECK(!positionIsInCheck(&pos, BLACK));

  CHECK(positionFromFen(&pos, "4k3/8/8/6b1/8/8/8/2K5 w - - 0 1"));

  CHECK(positionIsInCheck(&pos, WHITE));

  positionStart(&pos);

  CHECK(!positionIsInCheck(&pos, WHITE));
  CHECK(!positionIsInCheck(&pos, BLACK));

  CHECK(!positionIsInCheck(NULL, WHITE));
  CHECK(!positionIsInCheck(&pos, (Color)2));
}

int main(void) {
  attacksInit();

  testWhitePawnAttacks();
  testBlackPawnAttacks();
  testKnightAttacks();
  testBishopAttacks();
  testRookAttacks();
  testQueenAttacks();
  testKingAttacks();
  testInvalidArguments();
  testCheckDetection();

  if (failures != 0) {
    fprintf(stderr, "%d attack detection test(s) failed.\n", failures);
    return EXIT_FAILURE;
  }

  puts("All attack detection tests passed.");

  return EXIT_SUCCESS;
}