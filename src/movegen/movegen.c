#include "movegen.h"
#include "../attacks/attacks.h"

static int firstSquare(BitBoard bits) {
  for (int square = 0; square < 64; ++square) {
    if ((bits & squareBB(square)) != 0)
      return square;
  }

  return NO_SQUARE;
}
static int popSquare(BitBoard *bits) {
  if (bits == NULL || *bits == 0)
    return NO_SQUARE;

  const int square = firstSquare(*bits);
  *bits &= *bits - 1;

  return square;
}
static bool appendMove(MoveList *list, int from, int to, int promotion,
                       uint8_t flags) {
  if (list == NULL || list->count >= MAX_MOVES)
    return false;

  Move move = moveCreate(from, to, promotion, flags);
  if (move == MOVE_NONE)
    return false;

  list->moves[list->count++] = move;
  return true;
}
static bool appendPawnMove(MoveList *list, int from, int to, Color color,
                           uint8_t flags) {
  const int promotionRank = color == WHITE ? 7 : 0;
  if (squareRank(to) != promotionRank)
    return appendMove(list, from, to, MOVE_NO_PROMOTION, flags);

  static const PieceType promotionPieces[4] = {QUEEN, ROOK, BISHOP, KNIGHT};
  for (int i = 0; i < 4; ++i) {
    if (!appendMove(list, from, to, promotionPieces[i], flags))
      return false;
  }

  return true;
}
static bool generatePawnMoves(const Position *pos, MoveList *list,
                              Color color) {
  const Color enemy = color == WHITE ? BLACK : WHITE;
  const int direction = color == WHITE ? 8 : -8;
  const int startingRank = color == WHITE ? 1 : 6;

  BitBoard pawns = pos->pieces[color][PAWN];
  const BitBoard enemyTargets =
      pos->occupancy[enemy] & ~pos->pieces[enemy][KING];

  while (pawns != 0) {
    const int from = popSquare(&pawns);
    const int oneStep = from + direction;

    if (oneStep >= 0 && oneStep < 64 && (pos->all & squareBB(oneStep)) == 0) {
      if (!appendPawnMove(list, from, oneStep, color, 0))
        return false;

      const int twoSteps = from + direction * 2;
      if (squareRank(from) == startingRank &&
          (pos->all & squareBB(twoSteps)) == 0)
        if (!appendMove(list, from, twoSteps, MOVE_NO_PROMOTION,
                        MOVE_FLAG_DOUBLE_PAWN_PUSH))
          return false;
    }

    BitBoard captures = attacksPawn(color, from) & enemyTargets;
    while (captures != 0) {
      const int to = popSquare(&captures);
      if (!appendPawnMove(list, from, to, color, MOVE_FLAG_CAPTURE))
        return false;
    }

    const int epSquare = pos->epSquare;
    if (epSquare >= 0 && epSquare < 64) {
      const BitBoard epBB = squareBB(epSquare);

      if ((attacksPawn(color, from) & epBB) != 0 && (pos->all & epBB) == 0) {
        const int capturedSquare = epSquare - direction;
        if (capturedSquare >= 0 && capturedSquare < 64 &&
            (pos->pieces[enemy][PAWN] & squareBB(capturedSquare)) != 0)
          if (!appendMove(list, from, epSquare, MOVE_NO_PROMOTION,
                          MOVE_FLAG_CAPTURE | MOVE_FLAG_EN_PASSANT))
            return false;
      }
    }
  }

  return true;
}
static void relocatePiece(Position *pos, Color color, PieceType piece, int from,
                          int to) {
  const BitBoard fromBB = squareBB(from);
  const BitBoard toBB = squareBB(to);

  pos->pieces[color][piece] &= ~fromBB;
  pos->pieces[color][piece] |= toBB;

  pos->occupancy[color] &= ~fromBB;
  pos->occupancy[color] |= toBB;

  pos->all &= ~fromBB;
  pos->all |= toBB;
}
static bool castlePathIsSafe(const Position *pos, Color color, int kingFrom,
                             int kingTransit, int kingTo, int rookFrom,
                             int rookTo) {
  const Color enemy = color == WHITE ? BLACK : WHITE;
  if (positionIsSquareAttacked(pos, kingFrom, enemy))
    return false;

  Position transit = *pos;
  relocatePiece(&transit, color, KING, kingFrom, kingTransit);
  if (positionIsSquareAttacked(&transit, kingTransit, enemy))
    return false;

  Position final = *pos;
  relocatePiece(&final, color, KING, kingFrom, kingTo);
  relocatePiece(&final, color, ROOK, rookFrom, rookTo);
  if (positionIsSquareAttacked(&final, kingTo, enemy))
    return false;

  return true;
}
static bool tryCastle(const Position *pos, MoveList *list, Color color,
                      uint8_t right, int kingFrom, int kingTransit, int kingTo,
                      int rookFrom, int rookTo, BitBoard emptySquares) {
  if ((pos->castlingRights & right) == 0)
    return true;

  const BitBoard kingBB = squareBB(kingFrom);
  const BitBoard rookBB = squareBB(rookFrom);
  if ((pos->pieces[color][KING] & kingBB) == 0 ||
      (pos->pieces[color][ROOK] & rookBB) == 0)
    return true;
  if ((pos->all & emptySquares) != 0)
    return true;
  if (!castlePathIsSafe(pos, color, kingFrom, kingTransit, kingTo, rookFrom,
                        rookTo))
    return true;

  return appendMove(list, kingFrom, kingTo, MOVE_NO_PROMOTION,
                    MOVE_FLAG_CASTLING);
}