#ifndef MOVE_H
#define MOVE_H

#include "chess.h"
#include <stdint.h>

#define MOVE_NONE UINT32_C(0)
#define MOVE_NO_PROMOTION (-1)

typedef uint32_t Move;
enum {
    MOVE_FLAG_CAPTURE = 1u << 0,
    MOVE_FLAG_DOUBLE_PAWN_PUSH = 1u << 1,
    MOVE_FLAG_EN_PASSANT = 1u << 2,
    MOVE_FLAG_CASTLING = 1u << 3
};

Move moveCreate(int from, int to, int promotionPiece, uint8_t flags);

int moveFrom(Move move);
int moveTo(Move move);
int movePromotionPiece(Move move);
uint8_t moveFlags(Move move);

#endif