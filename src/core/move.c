#include "move.h"
#include "chess.h"
#include <stdint.h>

#define MOVE_FROM_SHIFT 0
#define MOVE_TO_SHIFT 6
#define MOVE_PROMOTION_SHIFT 12
#define MOVE_FLAGS_SHIFT 15

#define MOVE_SQUARE_MASK UINT32_C(0X3F)
#define MOVE_PROMOTION_MASK UINT32_C(0X07)
#define MOVE_FLAGS_MASK UINT32_C(0X0F)

static int promotionToCode(int piece) {
  switch (piece) {
  case KNIGHT:
    return 1;
  case BISHOP:
    return 2;
  case ROOK:
    return 3;
  case QUEEN:
    return 4;
  default:
    return 0;
  }
}
static int codeToPromotion(int code) {
  switch (code) {
  case 1:
    return KNIGHT;
  case 2:
    return BISHOP;
  case 3:
    return ROOK;
  case 4:
    return QUEEN;
  default:
    return MOVE_NO_PROMOTION;
  }
}

Move moveCreate(int from, int to, int promotionPiece, uint8_t flags) {
  if (from < 0 || from >= 64 || to < 0 || to >= 64 || from == to)
    return MOVE_NONE;
  if (((uint32_t)flags & ~MOVE_FLAGS_MASK) != 0)
    return MOVE_NONE;

  int promotionCode = 0;
  if (promotionPiece != MOVE_NO_PROMOTION) {
    promotionCode = promotionToCode(promotionPiece);

    if (promotionCode == 0)
      return MOVE_NONE;
  }

  Move move = 0;

  move |= ((Move)from << MOVE_FROM_SHIFT);
  move |= ((Move)to << MOVE_TO_SHIFT);
  move |= ((Move)promotionCode << MOVE_PROMOTION_SHIFT);
  move |= ((Move)flags << MOVE_FLAGS_SHIFT);

  return move;
}

int moveFrom(Move move) {
  return (int)((move >> MOVE_FROM_SHIFT) & MOVE_SQUARE_MASK);
}
int moveTo(Move move) {
  return (int)((move >> MOVE_TO_SHIFT) & MOVE_SQUARE_MASK);
}
int movePromotionPiece(Move move) {
  const int code = (int)((move >> MOVE_PROMOTION_SHIFT) & MOVE_PROMOTION_MASK);
  return codeToPromotion(code);
}
uint8_t moveFlags(Move move) {
  return (uint8_t)((move >> MOVE_FLAGS_SHIFT) & MOVE_FLAGS_MASK);
}