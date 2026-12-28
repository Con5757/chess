#ifndef MAKEMOVE_H
#define MAKEMOVE_H

#include "../core/move.h"

#include <stdint.h>

typedef struct {
  PieceType movingPiece;
  int8_t capturedPiece;
  int8_t capturedSquare;

  Color sideToMove;
  uint8_t castlingRights;
  int8_t epSquare;

  uint32_t halfmoveClock;
  uint32_t fullmoveNumber;
} MoveUndo;

bool positionMakeMove(Position *pos, Move move, MoveUndo *undo);
void positionUnmakeMove(Position *pos, Move move, const MoveUndo *undo);

#endif