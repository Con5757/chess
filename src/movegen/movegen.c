#include "movegen.h"
#include "../attacks/attacks.h"
#include "../makemove/makemove.h"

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
static bool generateCastlingMoves(const Position *pos, MoveList *list,
                                  Color color) {
  if (color == WHITE) {
    if (!tryCastle(pos, list, color, CASTLE_WHITE_KING, 4, 5, 6, 7, 5,
                   squareBB(5) | squareBB(6)))
      return false;

    if (!tryCastle(pos, list, color, CASTLE_WHITE_QUEEN, 4, 3, 2, 0, 3,
                   squareBB(1) | squareBB(2) | squareBB(3)))
      return false;
  } else {
    if (!tryCastle(pos, list, color, CASTLE_BLACK_KING, 60, 61, 62, 63, 61,
                   squareBB(61) | squareBB(62)))
      return false;

    if (!tryCastle(pos, list, color, CASTLE_BLACK_QUEEN, 60, 59, 58, 56, 59,
                   squareBB(57) | squareBB(58) | squareBB(59)))
      return false;
  }

  return true;
}
static bool generatePieceMoves(const Position *pos, MoveList *list, Color color,
                               PieceType piece) {
  const Color enemy = color == WHITE ? BLACK : WHITE;
  BitBoard pieces = pos->pieces[color][piece];
  const BitBoard enemyKing = pos->pieces[enemy][KING];

  while (pieces != 0) {
    const int from = popSquare(&pieces);
    BitBoard targets = 0;

    switch (piece) {
    case KNIGHT:
      targets = attacksKnight(from);
      break;
    case BISHOP:
      targets = attacksBishop(from, pos->all);
      break;
    case ROOK:
      targets = attacksRook(from, pos->all);
      break;
    case QUEEN:
      targets = attacksQueen(from, pos->all);
      break;
    case KING:
      targets = attacksKing(from);
      break;

    default:
      break;
    }

    targets &= ~pos->occupancy[color];
    targets &= ~enemyKing;

    while (targets != 0) {
      const int to = popSquare(&targets);
      const uint8_t flags =
          (pos->occupancy[enemy] & squareBB(to)) != 0 ? MOVE_FLAG_CAPTURE : 0;

      if (!appendMove(list, from, to, MOVE_NO_PROMOTION, flags))
        return false;
    }
  }
  return true;
}

bool movegenGeneratePseudoLegal(const Position *pos, MoveList *list) {
  if (list == NULL)
    return false;
  list->count = 0;

  if (pos == NULL || (pos->sideToMove != WHITE && pos->sideToMove != BLACK))
    return false;

  attacksInit();

  const Color color = pos->sideToMove;

  if (!generatePawnMoves(pos, list, color))
    goto overflow;
  if (!generatePieceMoves(pos, list, color, KNIGHT))
    goto overflow;
  if (!generatePieceMoves(pos, list, color, BISHOP))
    goto overflow;
  if (!generatePieceMoves(pos, list, color, ROOK))
    goto overflow;
  if (!generatePieceMoves(pos, list, color, QUEEN))
    goto overflow;
  if (!generatePieceMoves(pos, list, color, KING))
    goto overflow;
  if (!generateCastlingMoves(pos, list, color))
    goto overflow;

  return true;

overflow:
  list->count = 0;
  return false;
}
bool movegenGenerateLegal(const Position *pos, MoveList *list) {
  if (list == NULL)
    return false;

  list->count = 0;

  if (pos == NULL || (pos->sideToMove != WHITE && pos->sideToMove != BLACK))
    return false;

  MoveList pseudoLegal;

  if (!movegenGeneratePseudoLegal(pos, &pseudoLegal))
    return false;

  Position working = *pos;
  const Color movingColor = pos->sideToMove;

  for (size_t i = 0; i < pseudoLegal.count; ++i) {
    const Move move = pseudoLegal.moves[i];
    MoveUndo undo;

    if (!positionMakeMove(&working, move, &undo)) {
      list->count = 0;
      return false;
    }

    const bool legal = !positionIsInCheck(&working, movingColor);

    positionUnmakeMove(&working, move, &undo);

    if (legal) {
      if (list->count >= MAX_MOVES) {
        list->count = 0;
        return false;
      }

      list->moves[list->count++] = move;
    }
  }

  return true;
}