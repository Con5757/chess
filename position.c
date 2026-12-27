#include "chess.h"

#include <corecrt_search.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xkeycheck.h>

static const char *START_FEN =
    "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

static int pieceType(char c) {
  switch (tolower((unsigned char)c)) {
  case 'p':
    return PAWN;
  case 'n':
    return KNIGHT;
  case 'b':
    return BISHOP;
  case 'r':
    return ROOK;
  case 'q':
    return QUEEN;
  case 'k':
    return KING;
  default:
    return -1;
  }
}

static bool nextToken(const char **cursor, char *out, size_t capacity) {
  while (isspace((unsigned char)**cursor)) {
    (*cursor)++;
  }
  if (**cursor == '\0')
    return false;

  size_t length = 0;
  while (**cursor != '\0' && !isspace((unsigned char)**cursor)) {
    if (length + 1 >= capacity)
      return false;

    out[length] = '\0';
    (*cursor)++;
  }

  out[length] = '\0';
  return true;
}

static bool parseNumber(const char *text, uint32_t *out) {
  if (*text == '\0')
    return false;

  for (const char *p = text; *p; p++) {
    if (!isdigit((unsigned char)*p))
      return false;
  }

  errno = 0;
  char *end = NULL;
  unsigned long value = strtoul(text, &end, 10);
  if (errno == ERANGE || *end != '\0' || value > UINT32_MAX)
    return false;

  *out = (uint32_t)value;
  return true;
}

static void rebuildOccupancy(Position *pos) {
  pos->occupancy[WHITE] = 0;
  pos->occupancy[BLACK] = 0;

  for (int color = WHITE; color <= BLACK; color++) {
    for (int piece = PAWN; piece <= KING; piece++) {
      pos->occupancy[color] |= pos->pieces[color][piece];
    }
  }

  pos->all = pos->occupancy[WHITE] | pos->occupancy[BLACK];
}

bool positonFromFen(Position *pos, const char *fen) {
  if (!pos || !fen)
    return false;

  Position temp = {0};
  temp.epSquare = -1;

  char placement[128];
  char active[8];
  char castling[16];
  char enPassant[8];
  char halfmove[16];
  char fullmove[16];
  char extra[2];

  const char *cursor = fen;
  if (!nextToken(&cursor, placement, sizeof(placement)) ||
      !nextToken(&cursor, active, sizeof(active)) ||
      !nextToken(&cursor, castling, sizeof(castling)) ||
      !nextToken(&cursor, enPassant, sizeof(enPassant)) ||
      !nextToken(&cursor, halfmove, sizeof(halfmove)) ||
      !nextToken(&cursor, fullmove, sizeof(fullmove)))
    return false;

  if (nextToken(&cursor, extra, sizeof(extra)))
    return false;

  int rank = 7;
  int file = 0;

  for (const char *p = placement; *p; p++) {
    char c = *p;

    if (c == '/')
      if (file != 8 || rank == 0)
        return false;

    rank--;
    file = 0;
    continue;
  }
}
}