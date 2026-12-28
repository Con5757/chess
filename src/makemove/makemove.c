#include "makemove.h"

static int findPieceAt(const Position *pos, Color color, int square) {
  const BitBoard target = squareBB(square);

  for (int piece = PAWN; piece <= KING; ++piece) {
    if ((pos->pieces[color][piece] & target) != 0)
      return piece;
  }
  return -1;
}
static void removePiece(Position *pos, Color color, PieceType piece,
                        int square) {
  const BitBoard mask = squareBB(square);

  pos->pieces[color][piece] &= ~mask;
  pos->occupancy[color] &= ~mask;
  pos->all &= ~mask;
}
static void addPiece(Position *pos, Color color, PieceType piece, int square) {
  const BitBoard mask = squareBB(square);

  pos->pieces[color][piece] |= mask;
  pos->occupancy[color] |= mask;
  pos->all |= mask;
}
static void clearRookRight(Position *pos, Color color, int square) {
  if (color == WHITE) {
    if (square == 0)
      pos->castlingRights &= (uint8_t)~CASTLE_WHITE_QUEEN;
    else if (square == 7)
      pos->castlingRights &= (uint8_t)~CASTLE_WHITE_KING;
  } else {
    if (square == 56)
      pos->castlingRights &= (uint8_t)~CASTLE_BLACK_QUEEN;
    else if (square == 63)
      pos->castlingRights &= (uint8_t)~CASTLE_BLACK_KING;
  }
}
static bool getCastleRookSquares(Color color, int kingTo, int *rookFrom,
                                 int *rookTo) {
  if (color == WHITE) {
    if (kingTo == 6) {
      *rookFrom = 7;
      *rookTo = 5;
      return true;
    }
    if (kingTo == 2) {
      *rookFrom = 0;
      *rookTo = 3;
      return true;
    }
  } else {
    if (kingTo == 62) {
      *rookFrom = 63;
      *rookTo = 61;
      return true;
    }
    if (kingTo == 58) {
      *rookFrom = 56;
      *rookTo = 59;
      return true;
    }
  }
  return false;
}
static bool validateCastlingMove(const Position *pos, Color color, int from,
                                 int to) {
  int kingFrom;
  int rookFrom;
  uint8_t right;
  BitBoard emptySquares;

  if (color == WHITE) {
    kingFrom = 4;

    if (to == 6) {
      right = CASTLE_WHITE_KING;
      rookFrom = 7;
      emptySquares = squareBB(5) | squareBB(6);
    } else if (to == 2) {
      right = CASTLE_WHITE_QUEEN;
      rookFrom = 0;
      emptySquares = squareBB(1) | squareBB(2) | squareBB(3);
    } else {
      return false;
    }
  } else {
    kingFrom = 60;

    if (to == 62) {
      right = CASTLE_BLACK_KING;
      rookFrom = 63;
      emptySquares = squareBB(61) | squareBB(62);
    } else if (to == 58) {
      right = CASTLE_BLACK_QUEEN;
      rookFrom = 56;
      emptySquares = squareBB(57) | squareBB(58) | squareBB(59);
    } else {
      return false;
    }
  }

  if (from != kingFrom)
    return false;
  if ((pos->castlingRights & right) == 0)
    return false;
  if ((pos->pieces[color][ROOK] & squareBB(rookFrom)) == 0)
    return false;
  if ((pos->all & emptySquares) != 0)
    return false;

  return true;
}
static bool validateMove(const Position *pos, Move move, int *movingPieceOut,
                         int *capturedPieceOut, int *capturedSquareOut) {
  if (pos == NULL)
    return false;
  if (pos->sideToMove != WHITE && pos->sideToMove != BLACK)
    return false;
  if ((move >> 19) != 0)
    return false;

  const int promotionCode = (int)((move >> 12) & 0x07);
  if (promotionCode > 4)
    return false;

  const int from = moveFrom(move);
  const int to = moveTo(move);
  const uint8_t flags = moveFlags(move);
  const int promotion = movePromotionPiece(move);

  if (from < 0 || from >= 64 || to < 0 || to >= 64 || from == to)
    return false;

  const Color color = pos->sideToMove;
  const Color enemy = color == WHITE ? BLACK : WHITE;

  const BitBoard toBB = squareBB(to);

  const int movingPiece = findPieceAt(pos, color, from);
  if (movingPiece < PAWN || movingPiece > KING)
    return false;
  if ((pos->occupancy[color] & toBB) != 0)
    return false;

  const int targetPiece = findPieceAt(pos, enemy, to);
  const bool targetOccupied = (pos->occupancy[enemy] & toBB) != 0;
  if (targetOccupied != (targetPiece >= 0))
    return false;
  if (targetPiece == KING)
    return false;

  const bool isCapture = (flags & MOVE_FLAG_CAPTURE) != 0;
  const bool isDoublePush = (flags & MOVE_FLAG_DOUBLE_PAWN_PUSH) != 0;
  const bool isEnPassant = (flags & MOVE_FLAG_EN_PASSANT) != 0;
  const bool isCastling = (flags & MOVE_FLAG_CASTLING) != 0;
  if (targetOccupied && !isCapture)
    return false;
  if (!targetOccupied && isCapture && !isEnPassant)
    return false;
  if (isCastling && (isCapture || isDoublePush || isEnPassant ||
                     promotion != MOVE_NO_PROMOTION))
    return false;
  if (isDoublePush && (isCapture || isEnPassant || isCastling ||
                       promotion != MOVE_NO_PROMOTION))
    return false;

  if (movingPiece == PAWN) {
    const int promotionRank = color == WHITE ? 7 : 0;
    const bool reachesPromotionRank = squareRank(to) == promotionRank;
    if (reachesPromotionRank && promotion == MOVE_NO_PROMOTION)
      return false;
    if (!reachesPromotionRank && promotion != MOVE_NO_PROMOTION)
      return false;
  } else if (promotion != MOVE_NO_PROMOTION) {
    return false;
  }

  int capturedPiece = -1;
  int capturedSquare = NO_SQUARE;

  if (isEnPassant) {
    if (!isCapture || isDoublePush || isCastling || movingPiece != PAWN ||
        promotion != MOVE_NO_PROMOTION)
      return false;

    const int direction = color == WHITE ? 8 : -8;
    if (pos->epSquare != to || targetOccupied)
      return false;
    if (to - from != direction - 1 && to - from != direction + 1)
      return false;

    capturedSquare = to - direction;
    if ((pos->pieces[enemy][PAWN] & squareBB(capturedSquare)) == 0)
      return false;

    capturedPiece = PAWN;
  } else if (isCapture) {
    capturedPiece = targetPiece;
    capturedSquare = to;
  }

  if (isDoublePush) {
    if (movingPiece != PAWN)
      return false;

    const int direction = color == WHITE ? 8 : -8;
    const int startingRank = color == WHITE ? 1 : 6;
    const int middleSquare = from + direction;

    if (squareRank(from) != startingRank)
      return false;
    if (to != from + direction * 2)
      return false;
    if ((pos->all & squareBB(middleSquare)) != 0)
      return false;
    if ((pos->all & toBB) != 0)
      return false;
  }

  if (isCastling) {
    if (movingPiece != KING)
      return false;
    if (!validateCastlingMove(pos, color, from, to))
      return false;
  } else if (movingPiece == KING && (to - from == 2 || from - to == 2)) {
    return false;
  }

  *movingPieceOut = movingPiece;
  *capturedPieceOut = capturedPiece;
  *capturedSquareOut = capturedSquare;

  return true;
}

bool positionMakeMove(Position *pos, Move move, MoveUndo *undo) {
  if (pos == NULL || undo == NULL)
    return false;

  int movingPiece;
  int capturedPiece;
  int capturedSquare;

  if (!validateMove(pos, move, &movingPiece, &capturedPiece, &capturedSquare))
    return false;

  const Color color = pos->sideToMove;
  const Color enemy = color == WHITE ? BLACK : WHITE;

  const int from = moveFrom(move);
  const int to = moveTo(move);

  const uint8_t flags = moveFlags(move);
  const int promotion = movePromotionPiece(move);

  const bool isDoublePush = (flags & MOVE_FLAG_DOUBLE_PAWN_PUSH) != 0;
  const bool isCastling = (flags & MOVE_FLAG_CASTLING) != 0;

  MoveUndo previous = {
      .movingPiece = (PieceType)movingPiece,
      .capturedPiece = (int8_t)capturedPiece,
      .capturedSquare = (int8_t)capturedSquare,
      .sideToMove = pos->sideToMove,
      .castlingRights = pos->castlingRights,
      .epSquare = pos->epSquare,
      .halfmoveClock = pos->halfmoveClock,
      .fullmoveNumber = pos->fullmoveNumber,
  };

  *undo = previous;

  if (capturedPiece >= PAWN)
    removePiece(pos, enemy, (PieceType)capturedPiece, capturedSquare);

  removePiece(pos, color, (PieceType)movingPiece, from);

  if (promotion != MOVE_NO_PROMOTION)
    addPiece(pos, color, (PieceType)promotion, to);
  else
    addPiece(pos, color, (PieceType)movingPiece, to);

  if (isCastling) {
    int rookFrom;
    int rookTo;

    (void)getCastleRookSquares(color, to, &rookFrom, &rookTo);

    removePiece(pos, color, ROOK, rookFrom);
    addPiece(pos, color, ROOK, rookTo);
  }

  if (movingPiece == KING) {
    if (color == WHITE) {
      pos->castlingRights &= (uint8_t)~(CASTLE_WHITE_KING | CASTLE_WHITE_QUEEN);
    } else {
      pos->castlingRights &= (uint8_t)~(CASTLE_BLACK_KING | CASTLE_BLACK_QUEEN);
    }
  }

  if (movingPiece == ROOK)
    clearRookRight(pos, color, from);

  if (capturedPiece == ROOK)
    clearRookRight(pos, enemy, capturedSquare);

  pos->epSquare = NO_SQUARE;

  if (isDoublePush)
    pos->epSquare = (int8_t)((from + to) / 2);

  if (movingPiece == PAWN || capturedPiece >= PAWN)
    pos->halfmoveClock = 0;
  else if (pos->halfmoveClock < UINT32_MAX)
    ++pos->halfmoveClock;

  if (color == BLACK && pos->fullmoveNumber < UINT32_MAX)
    ++pos->fullmoveNumber;

  pos->sideToMove = enemy;

  return true;
}
void positionUnmakeMove(Position *pos, Move move, const MoveUndo *undo) {
  if (pos == NULL || undo == NULL)
    return;

  const Color color = undo->sideToMove;
  const Color enemy = color == WHITE ? BLACK : WHITE;

  const int from = moveFrom(move);
  const int to = moveTo(move);

  const uint8_t flags = moveFlags(move);
  const int promotion = movePromotionPiece(move);

  const bool isCastling = (flags & MOVE_FLAG_CASTLING) != 0;

  if (promotion != MOVE_NO_PROMOTION)
    removePiece(pos, color, (PieceType)promotion, to);
  else
    removePiece(pos, color, undo->movingPiece, to);

  if (isCastling) {
    int rookFrom;
    int rookTo;

    if (getCastleRookSquares(color, to, &rookFrom, &rookTo)) {
      removePiece(pos, color, ROOK, rookTo);
      addPiece(pos, color, ROOK, rookFrom);
    }
  }

  addPiece(pos, color, undo->movingPiece, from);

  if (undo->capturedPiece >= PAWN) {
    addPiece(pos, enemy, (PieceType)undo->capturedPiece, undo->capturedSquare);
  }

  pos->sideToMove = undo->sideToMove;
  pos->castlingRights = undo->castlingRights;
  pos->epSquare = undo->epSquare;
  pos->halfmoveClock = undo->halfmoveClock;
  pos->fullmoveNumber = undo->fullmoveNumber;
}