#include "../src/evaluation/evaluation.h"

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

static void testStartingPositionIsBalanced(void) {
  Position pos;

  positionStart(&pos);

  CHECK(evaluationEvaluate(&pos) == 0);
}

static void testMaterialAdvantage(void) {
  Position pos;

  CHECK(positionFromFen(&pos, "4k3/8/8/8/8/8/4P3/4K3 w - - 0 1"));

  CHECK(evaluationEvaluate(&pos) > 0);
}

static void testSideToMovePerspective(void) {
  Position whiteToMove;
  Position blackToMove;

  CHECK(positionFromFen(&whiteToMove, "4k3/8/8/8/8/8/4P3/4K3 w - - 0 1"));

  CHECK(positionFromFen(&blackToMove, "4k3/8/8/8/8/8/4P3/4K3 b - - 0 1"));

  CHECK(evaluationEvaluate(&whiteToMove) == -evaluationEvaluate(&blackToMove));
}

static void testNullPosition(void) { CHECK(evaluationEvaluate(NULL) == 0); }

int main(void) {
  testStartingPositionIsBalanced();
  testMaterialAdvantage();
  testSideToMovePerspective();
  testNullPosition();

  if (failures != 0) {
    fprintf(stderr, "%d evaluation test(s) failed.\n", failures);
    return EXIT_FAILURE;
  }

  puts("All evaluation tests passed.");
  return EXIT_SUCCESS;
}