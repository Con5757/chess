#include "transpositionTable.h"

#include <string.h>

#ifdef _MSC_VER
#include <intrin.h>
#endif

#define TT_ENTRY_COUNT (1u << 18)
#define TT_INDEX_MASK (TT_ENTRY_COUNT - 1u)

static TTEntry table[TT_ENTRY_COUNT];

static uint64_t mix64(uint64_t value) {
  value = (value ^ (value >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
  value = (value ^ (value >> 27)) * UINT64_C(0x94d049bb133111eb);
  value ^= value >> 31;

  return value;
}

static unsigned int popLeastSignificantBit(BitBoard *board) {
#ifdef _MSC_VER
  unsigned long index;
  _BitScanForward64(&index, *board);
  *board &= *board - 1;
  return (unsigned int)index;
#else
  const unsigned int index = (unsigned int)__builtin_ctzll(*board);

  *board &= *board - 1;

  return index;
#endif
}

void transpositionTableClear(void) { memset(table, 0, sizeof(table)); }

uint64_t transpositionTableHashPosition(const Position *pos) {
  if (pos == NULL)
    return 0;

  uint64_t key = 0;

  for (int color = WHITE; color <= BLACK; ++color) {
    for (int piece = PAWN; piece <= KING; ++piece) {
      BitBoard board = pos->pieces[color][piece];

      while (board != 0) {
        const unsigned int square = popLeastSignificantBit(&board);

        const uint64_t index =
            ((uint64_t)color * 6u + (uint64_t)piece) * 64u + square;

        key ^= mix64(UINT64_C(0x1000000000000000) + index);
      }
    }
  }

  if (pos->sideToMove == BLACK)
    key ^= mix64(UINT64_C(0x2000000000000000));

  key ^= mix64(UINT64_C(0x3000000000000000) + (uint64_t)pos->castlingRights);

  if (pos->epSquare >= 0 && pos->epSquare < 64) {
    key ^= mix64(UINT64_C(0x4000000000000000) + (uint64_t)pos->epSquare);
  }

  key ^= mix64(UINT64_C(0x5000000000000000) + (uint64_t)pos->halfmoveClock);

  return key;
}

const TTEntry *transpositionTableProbe(uint64_t key) {
  const size_t index = (size_t)(key & TT_INDEX_MASK);
  const TTEntry *entry = &table[index];

  if (!entry->occupied || entry->key != key)
    return NULL;

  return entry;
}

void transpositionTableStore(uint64_t key, int depth, int score, TTBound bound,
                             Move bestMove) {
  const size_t index = (size_t)(key & TT_INDEX_MASK);
  TTEntry *entry = &table[index];

  if (entry->occupied && entry->key != key && entry->depth > depth) {
    return;
  }

  if (entry->occupied && entry->key == key && entry->depth > depth) {
    return;
  }

  *entry = (TTEntry){.key = key,
                     .bestMove = bestMove,
                     .score = score,
                     .depth = depth,
                     .bound = bound,
                     .occupied = true};
}