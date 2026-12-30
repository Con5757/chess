#include "staticExchangeEvaluation.h"
#include "../attacks/attacks.h"
#include "../makemove/makemove.h"

#include <stddef.h>

static const int pieceValues[6] = {100, 320, 330, 500, 900, 20000};

static Color oppositeColor(Color color) {
  return color == WHITE ? BLACK : WHITE;
}
static int firstSquare(BitBoard bits) {
  for (int square = 0; square < 64; ++square) {
    if ((bits & squareBB(square)) != 0)
      return square;
  }

  return NO_SQUARE;
} 
static void removeExchangePiece(Position *pos, Color color, PieceType piece,
                                int square) {
  const BitBoard mask = squareBB(square);

  pos->pieces[color][piece] &= ~mask;
  pos->occupancy[color] &= ~mask;
  pos->all &= ~mask;
}
static void addExchangePiece(Position *pos, Color color, PieceType piece,
                             int square) {
  const BitBoard mask = squareBB(square);

  pos->pieces[color][piece] |= mask;
  pos->occupancy[color] |= mask;
  pos->all |= mask;
}
static BitBoard attackersOfType(const Position *pos, Color color,
                                PieceType piece, int square) {
  switch (piece) {
  case PAWN:
    return attacksPawn(oppositeColor(color), square) & pos->pieces[color][PAWN];
  case KNIGHT:
    return attacksKnight(square) & pos->pieces[color][KNIGHT];
  case BISHOP:
    return attacksBishop(square, pos->all) & pos->pieces[color][BISHOP];
  case ROOK:
    return attacksRook(square, pos->all) & pos->pieces[color][ROOK];
  case QUEEN:
    return attacksQueen(square, pos->all) & pos->pieces[color][QUEEN];
  case KING:
    return attacksKing(square) & pos->pieces[color][KING];

  default:
    return 0;
  }
}
static bool findLeastValuableAttacker(const Position *pos, Color color,
                                      int targetSquare, PieceType targetPiece,
                                      int *fromOut, PieceType *attackerOut,
                                      PieceType *resultPieceOut) {
  const Color enemy = oppositeColor(color);

  for (int piece = PAWN; piece <= KING; ++piece) {
    BitBoard candidates = attackersOfType(pos, color, (PieceType)piece, targetSquare);
    
    while (candidates != 0) {
      const int from = firstSquare(candidates);
      candidates &= candidates - 1;

      Position next = *pos;

      removeExchangePiece(&next, enemy, targetPiece, targetSquare);
      removeExchangePiece(&next, color, (PieceType)piece, from);
      PieceType resultPiece = (PieceType)piece;

      const int promotionRank = color == WHITE ? 7 : 0;

      if (piece == PAWN && squareRank(targetSquare) == promotionRank)
        resultPiece = QUEEN;

      addExchangePiece(&next, color, resultPiece, targetSquare);
      
      if (positionIsInCheck(&next, color))
        continue;

      *fromOut = from;
      *attackerOut = (PieceType)piece;
      *resultPieceOut = resultPiece;

      return true;
    }
  }

  return false;
}

int staticExchangeEvaluation(const Position *pos, Move move) {
  if (pos == NULL || move == MOVE_NONE)
    return 0;

  const uint8_t flags = moveFlags(move);
  const int promotion = movePromotionPiece(move);

  const bool isCapture = (flags & MOVE_FLAG_CAPTURE) != 0;

  if (!isCapture && promotion == MOVE_NO_PROMOTION)
    return 0;

  attacksInit();

  Position working = *pos;
  MoveUndo undo;

  if (!positionMakeMove(&working, move, &undo))
    return 0;

  const int targetSquare = moveTo(move);
  PieceType targetPiece = promotion != MOVE_NO_PROMOTION ? (PieceType)promotion : undo.movingPiece;
  int gain[32] = {0};

  if (undo.capturedPiece >= PAWN)
    gain[0] = pieceValues[undo.capturedPiece];
  if (promotion != MOVE_NO_PROMOTION)
    gain[0] += pieceValues[promotion] - pieceValues[PAWN];

  Color side = working.sideToMove;
  int depth = 0;

  while (depth < 30 && targetPiece != KING) {
    int attackerSquare;
    PieceType attackerPiece;
    PieceType resultPiece;

    if (!findLeastValuableAttacker(&working, side, targetSquare, targetPiece, &attackerSquare, &attackerPiece, &resultPiece))
      break;

    const Color enemy = oppositeColor(side);
    ++depth;

    const int promotionGain = pieceValues[resultPiece] - pieceValues[attackerPiece];
    gain[depth] = pieceValues[targetPiece] + promotionGain - gain[depth - 1];

    removeExchangePiece(&working, enemy, targetPiece, targetSquare);
    removeExchangePiece(&working, side, attackerPiece, attackerSquare);
    addExchangePiece(&working, side, resultPiece, targetSquare);

    working.sideToMove = enemy;

    targetPiece = resultPiece;
    side = enemy;
  }

  while (depth > 0) {
    const int declineScore = -gain[depth - 1];
    const int captureScore = gain[depth];

    gain[depth - 1] = -(declineScore > captureScore ? declineScore : captureScore);

    --depth;
  }

  return gain[0];
}