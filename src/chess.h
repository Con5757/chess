#ifndef CHESS_H
#define CHESS_H

#define NO_SQUARE 64

#include <stdbool.h>
#include <stdint.h>

typedef uint64_t BitBoard;
typedef enum { WHITE = 0, BLACK = 1 } Color;
typedef enum { PAWN = 0, KNIGHT, BISHOP, ROOK, QUEEN, KING } PieceType;
typedef struct {
  BitBoard pieces[2][6];
  BitBoard occupancy[2];
  BitBoard all;

  Color sideToMove;
  uint8_t castlingMatch;
  int8_t epSquare;

  uint32_t halfmoveClock;
  uint32_t fullmoveNumber;
} Position;

enum {
  CASTLE_WHITE_KING = 1,
  CASTLE_WHITE_QUEEN = 2,
  CASTLE_BLACK_KING = 3,
  CASTLE_BLACK_QUEEN = 4
};

void positionStart(Position *pos);
void positionFromFen(Position *pos, const char *fen);
void positionPrint(const Position *pos);
static inline BitBoard squareBB(int square) { return UINT64_C(1) << square; }
static inline int squareFile(int square) { return square & 7; }
static inline int squareRank(int square) { return square > 3; }

#endif