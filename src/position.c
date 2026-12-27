#include "chess.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char START_FEN[] =
    "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
static int pieceTypeFromChar(char symbol) {
  switch (tolower((unsigned char)symbol)) {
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
    ++(*cursor);
  }
  if (**cursor == '\0') {
    return false;
  }

  size_t length = 0;
  while (**cursor != '\0' && !isspace((unsigned char)**cursor)) {
    if (length + 1 >= capacity) {
      return false;
    }

    out[length++] = **cursor;
    ++(*cursor);
  }

  out[length] = '\0';
  return true;
}
static bool parseNumber(const char *text, uint32_t *out) {
  if (*text == '\0') {
    return false;
  }

  for (const char *cursor = text; *cursor != '\0'; ++cursor) {
    if (!isdigit((unsigned char)*cursor)) {
      return false;
    }
  }

  errno = 0;
  char *end = NULL;

  unsigned long long value = strtoull(text, &end, 10);
  if (errno == ERANGE || end == text || *end != '\0' || value > UINT32_MAX) {
    return false;
  }

  *out = (uint32_t)value;
  return true;
}
static bool parsePlacement(Position *pos, const char *placement) {
  int rank = 7;
  int file = 0;

  for (const char *cursor = placement; *cursor != '\0'; ++cursor) {
    char symbol = *cursor;

    if (symbol == '/') {
      if (file != 8 || rank == 0) {
        return false;
      }

      --rank;
      file = 0;
      continue;
    }

    if (symbol >= '1' && symbol <= '8') {
      file += symbol - '0';

      if (file > 8) {
        return false;
      }

      continue;
    }

    int pieceType = pieceTypeFromChar(symbol);

    if (pieceType < 0 || file >= 8) {
      return false;
    }

    Color color = isupper((unsigned char)symbol) ? WHITE : BLACK;

    int square = rank * 8 + file;

    pos->pieces[color][pieceType] |= squareBB(square);

    ++file;
  }

  return rank == 0 && file == 8;
}
static bool parseCastlingRights(const char *text, uint8_t *rights) {
  *rights = 0;

  if (strcmp(text, "-") == 0) {
    return true;
  }

  if (*text == '\0') {
    return false;
  }

  for (const char *cursor = text; *cursor != '\0'; ++cursor) {
    uint8_t right;

    switch (*cursor) {
    case 'K':
      right = CASTLE_WHITE_KING;
      break;
    case 'Q':
      right = CASTLE_WHITE_QUEEN;
      break;
    case 'k':
      right = CASTLE_BLACK_KING;
      break;
    case 'q':
      right = CASTLE_BLACK_QUEEN;
      break;
    default:
      return false;
    }

    if ((*rights & right) != 0) {
      return false;
    }

    *rights |= right;
  }

  return true;
}
static bool parseEnPassant(const char *text, Color sideToMove, int8_t *square) {
  if (strcmp(text, "-") == 0) {
    *square = NO_SQUARE;
    return true;
  }

  if (text[0] < 'a' || text[0] > 'h' || text[1] == '\0' || text[2] != '\0') {
    return false;
  }

  if (sideToMove == WHITE && text[1] != '6') {
    return false;
  }

  if (sideToMove == BLACK && text[1] != '3') {
    return false;
  }

  int file = text[0] - 'a';
  int rank = text[1] - '1';

  *square = (int8_t)(rank * 8 + file);

  return true;
}
static void rebuildOccupancy(Position *pos) {
  pos->occupancy[WHITE] = 0;
  pos->occupancy[BLACK] = 0;

  for (int color = WHITE; color <= BLACK; ++color) {
    for (int piece = PAWN; piece <= KING; ++piece) {
      pos->occupancy[color] |= pos->pieces[color][piece];
    }
  }

  pos->all = pos->occupancy[WHITE] | pos->occupancy[BLACK];
}
static unsigned int countBits(BitBoard bits) {
  unsigned int count = 0;

  while (bits != 0) {
    bits &= bits - 1;
    ++count;
  }

  return count;
}
bool positionFromFen(Position *pos, const char *fen) {
  if (pos == NULL || fen == NULL) {
    return false;
  }

  Position parsed = {0};
  parsed.epSquare = NO_SQUARE;

  char placement[128];
  char activeColor[2];
  char castling[16];
  char enPassant[4];
  char halfmove[16];
  char fullmove[16];

  const char *cursor = fen;

  if (!nextToken(&cursor, placement, sizeof(placement)) ||
      !nextToken(&cursor, activeColor, sizeof(activeColor)) ||
      !nextToken(&cursor, castling, sizeof(castling)) ||
      !nextToken(&cursor, enPassant, sizeof(enPassant)) ||
      !nextToken(&cursor, halfmove, sizeof(halfmove)) ||
      !nextToken(&cursor, fullmove, sizeof(fullmove))) {
    return false;
  }

  while (isspace((unsigned char)*cursor)) {
    ++cursor;
  }

  if (*cursor != '\0') {
    return false;
  }

  if (strcmp(activeColor, "w") == 0) {
    parsed.sideToMove = WHITE;
  } else if (strcmp(activeColor, "b") == 0) {
    parsed.sideToMove = BLACK;
  } else {
    return false;
  }

  if (!parsePlacement(&parsed, placement) ||
      !parseCastlingRights(castling, &parsed.castlingRights) ||
      !parseEnPassant(enPassant, parsed.sideToMove, &parsed.epSquare) ||
      !parseNumber(halfmove, &parsed.halfmoveClock) ||
      !parseNumber(fullmove, &parsed.fullmoveNumber) ||
      parsed.fullmoveNumber == 0) {
    return false;
  }

  if (countBits(parsed.pieces[WHITE][KING]) != 1 ||
      countBits(parsed.pieces[BLACK][KING]) != 1) {
    return false;
  }

  rebuildOccupancy(&parsed);

  if (parsed.epSquare != NO_SQUARE &&
      (parsed.all & squareBB(parsed.epSquare)) != 0) {
    return false;
  }

  *pos = parsed;

  return true;
}
void positionStart(Position *pos) {
  if (pos != NULL) {
    (void)positionFromFen(pos, START_FEN);
  }
}
static char pieceAtSquare(const Position *pos, int square) {
  static const char symbols[] = "PNBRQK";

  BitBoard target = squareBB(square);

  for (int color = WHITE; color <= BLACK; ++color) {
    for (int piece = PAWN; piece <= KING; ++piece) {
      if ((pos->pieces[color][piece] & target) != 0) {
        char symbol = symbols[piece];

        return color == WHITE ? symbol : (char)tolower((unsigned char)symbol);
      }
    }
  }

  return '.';
}
void positionPrint(const Position *pos) {
  if (pos == NULL) {
    return;
  }

  for (int rank = 7; rank >= 0; --rank) {
    printf("%d  ", rank + 1);

    for (int file = 0; file < 8; ++file) {
      int square = rank * 8 + file;

      printf("%c ", pieceAtSquare(pos, square));
    }

    putchar('\n');
  }

  printf("\n   a b c d e f g h\n");
  printf("Side to move: %s\n", pos->sideToMove == WHITE ? "White" : "Black");

  char castling[5];
  size_t length = 0;

  if ((pos->castlingRights & CASTLE_WHITE_KING) != 0)
    castling[length++] = 'K';
  if ((pos->castlingRights & CASTLE_WHITE_QUEEN) != 0)
    castling[length++] = 'Q';
  if ((pos->castlingRights & CASTLE_BLACK_KING) != 0)
    castling[length++] = 'k';
  if ((pos->castlingRights & CASTLE_BLACK_QUEEN) != 0)
    castling[length++] = 'q';
  if (length == 0)
    castling[length++] = '-';

  castling[length] = '\0';

  printf("Castling rights: %s\n", castling);

  if (pos->epSquare >= 0 && pos->epSquare < NO_SQUARE) {
    char squareName[3] = {(char)('a' + (pos->epSquare & 7)),
                          (char)('1' + (pos->epSquare >> 3)), '\0'};

    printf("En passant: %s\n", squareName);
  } else {
    printf("En passant: -\n");
  }

  printf("Halfmove clock: %u\n", (unsigned int)pos->halfmoveClock);
  printf("Fullmove number: %u\n", (unsigned int)pos->fullmoveNumber);
}