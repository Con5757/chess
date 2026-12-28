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

typedef struct {
  int from;
  int to;
  uint64_t nodes;
} ExpectedDivideEntry;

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

static void printMove(Move move) {
  const int from = moveFrom(move);
  const int to = moveTo(move);

  printf("%c%c%c%c", 'a' + squareFile(from), '1' + squareRank(from),
         'a' + squareFile(to), '1' + squareRank(to));

  switch (movePromotionPiece(move)) {
  case KNIGHT:
    putchar('n');
    break;
  case BISHOP:
    putchar('b');
    break;
  case ROOK:
    putchar('r');
    break;
  case QUEEN:
    putchar('q');
    break;
  default:
    break;
  }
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

static const PerftDivideEntry *findDivideMove(const PerftDivideResult *result,
                                              int from, int to) {
  for (size_t i = 0; i < result->count; ++i) {
    if (moveFrom(result->entries[i].move) == from &&
        moveTo(result->entries[i].move) == to)
      return &result->entries[i];
  }

  return NULL;
}

static void testStartingPositionDivide(void) {
  static const ExpectedDivideEntry expected[] = {
      {8, 16, 380},  {8, 24, 420},  {9, 17, 420},  {9, 25, 421},  {10, 18, 420},
      {10, 26, 441}, {11, 19, 539}, {11, 27, 560}, {12, 20, 599}, {12, 28, 600},
      {13, 21, 380}, {13, 29, 401}, {14, 22, 420}, {14, 30, 421}, {15, 23, 380},
      {15, 31, 420}, {1, 16, 400},  {1, 18, 440},  {6, 21, 440},  {6, 23, 400}};

  Position pos;
  Position original;
  PerftDivideResult result;

  positionStart(&pos);
  original = pos;

  CHECK(perftDivide(&pos, 3, &result));

  CHECK(result.count == 20);
  CHECK(result.totalNodes == 8902);

  printf("\nStarting-position divide, depth 3:\n");

  uint64_t sum = 0;

  for (size_t i = 0; i < result.count; ++i) {
    const PerftDivideEntry *entry = &result.entries[i];

    printMove(entry->move);
    printf(": %llu\n", (unsigned long long)entry->nodes);

    sum += entry->nodes;
  }

  CHECK(sum == result.totalNodes);

  for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i) {
    const PerftDivideEntry *entry =
        findDivideMove(&result, expected[i].from, expected[i].to);

    CHECK(entry != NULL);

    if (entry != NULL)
      CHECK(entry->nodes == expected[i].nodes);
  }

  CHECK(positionsEqual(&pos, &original));
}

static void testKiwipeteDivide(void) {
  Position pos;
  PerftDivideResult result;

  CHECK(positionFromFen(
      &pos,
      "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1"));

  CHECK(perftDivide(&pos, 2, &result));

  CHECK(result.count == 48);
  CHECK(result.totalNodes == 2039);

  uint64_t sum = 0;

  for (size_t i = 0; i < result.count; ++i)
    sum += result.entries[i].nodes;

  CHECK(sum == result.totalNodes);
}

static void testDivideDepthZero(void) {
  Position pos;
  PerftDivideResult result;

  positionStart(&pos);

  CHECK(perftDivide(&pos, 0, &result));
  CHECK(result.count == 0);
  CHECK(result.totalNodes == 1);
}

static void testInvalidArguments(void) {
  Position pos;
  uint64_t nodes = 123;
  PerftDivideResult result;

  positionStart(&pos);

  CHECK(!perftCount(NULL, 1, &nodes));
  CHECK(nodes == 0);
  CHECK(!perftCount(&pos, 1, NULL));

  CHECK(!perftDivide(NULL, 1, &result));
  CHECK(result.count == 0);
  CHECK(result.totalNodes == 0);

  CHECK(!perftDivide(&pos, 1, NULL));
}

int main(void) {
  testStartingPosition();
  testKiwipete();
  testPawnAndEnPassantPosition();

  testStartingPositionDivide();
  testKiwipeteDivide();
  testDivideDepthZero();

  testInvalidArguments();

  if (failures != 0) {
    fprintf(stderr, "%d perft test(s) failed.\n", failures);
    return EXIT_FAILURE;
  }

  puts("\nAll perft tests passed.");

  return EXIT_SUCCESS;
}