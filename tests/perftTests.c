#include "../src/perft/perft.h"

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

static void checkPerft(const char *name, const char *fen,
                       const uint64_t expected[], unsigned int maxDepth) {
  Position pos;
  Position original;

  CHECK(positionFromFen(&pos, fen));
  original = pos;

  for (unsigned int depth = 0; depth <= maxDepth; ++depth) {
    uint64_t nodes = 0;

    if (!perftCount(&pos, depth, &nodes)) {
      fprintf(stderr, "FAIL: %s depth %u could not be calculated\n", name,
              depth);
      ++failures;
      continue;
    }

    if (nodes != expected[depth]) {
      fprintf(stderr, "FAIL: %s depth %u: expected %llu, got %llu\n", name,
              depth, (unsigned long long)expected[depth],
              (unsigned long long)nodes);
      ++failures;
    } else {
      printf("PASS: %s depth %u: %llu nodes\n", name, depth,
             (unsigned long long)nodes);
    }

    CHECK(positionsEqual(&pos, &original));
  }
}

static void testStartingPosition(void) {
  static const uint64_t expected[] = {1, 20, 400, 8902, 197281};

  checkPerft("Starting position",
             "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
             expected, 4);
}

static void testKiwipete(void) {
  static const uint64_t expected[] = {1, 48, 2039, 97862};

  checkPerft(
      "Kiwipete",
      "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
      expected, 3);
}

static void testPawnAndEnPassantPosition(void) {
  static const uint64_t expected[] = {1, 14, 191, 2812};

  checkPerft("Pawn and en passant position",
             "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", expected, 3);
}

static void testInvalidArguments(void) {
  Position pos;
  uint64_t nodes = 123;

  positionStart(&pos);

  CHECK(!perftCount(NULL, 1, &nodes));
  CHECK(nodes == 0);

  CHECK(!perftCount(&pos, 1, NULL));
}

int main(void) {
  testStartingPosition();
  testKiwipete();
  testPawnAndEnPassantPosition();
  testInvalidArguments();

  if (failures != 0) {
    fprintf(stderr, "%d perft test(s) failed.\n", failures);
    return EXIT_FAILURE;
  }

  puts("All perft tests passed.");

  return EXIT_SUCCESS;
}