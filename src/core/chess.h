#ifndef CHESS_H
#define CHESS_H

#include <stdbool.h>
#include <stdint.h>

#define NO_SQUARE 64

typedef uint64_t BitBoard;
typedef enum { WHITE = 0, BLACK = 1 } Color;
typedef enum { PAWN = 0, KNIGHT, BISHOP, ROOK, QUEEN, KING } PieceType;
typedef struct {
  BitBoard pieces[2][6];
  BitBoard occupancy[2];
  BitBoard all;

  Color sideToMove;
  uint8_t castlingRights;
  int8_t epSquare;

  uint32_t halfmoveClock;
  uint32_t fullmoveNumber;
} Position;

enum {
  CASTLE_WHITE_KING = 1u << 0,
  CASTLE_WHITE_QUEEN = 1u << 1,
  CASTLE_BLACK_KING = 1u << 2,
  CASTLE_BLACK_QUEEN = 1u << 3
};

void positionStart(Position *pos);
bool positionFromFen(Position *pos, const char *fen);
void positionPrint(const Position *pos);

static inline BitBoard squareBB(int square) {
  return square >= 0 && square < 64 ? (UINT64_C(1) << (unsigned int)square)
                                    : UINT64_C(0);
}
static inline int squareFile(int square) {
  return square >= 0 && square < 64 ? square & 7 : -1;
}
static inline int squareRank(int square) {
  return square >= 0 && square < 64 ? square >> 3 : -1;
}

#endif