#include "attacks.h"

static BitBoard pawnAttackTable[2][64];
static BitBoard knightAttackTable[64];
static BitBoard kingAttackTable[64];

static bool initialized = false;

static const int bishopDir[4][2] = {
    {1, 1},
    {1, -1},
    {-1, 1},
    {-1, -1},
};
static const int rookDir[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

void attacksInit(void) {
  if (initialized)
    return;

  static const int knightOffsets[8][2] = {{1, 2},   {2, 1},   {2, -1}, {1, -2},
                                          {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
  static const int kingOffsets[8][2] = {{1, 0},  {1, 1},   {0, 1},  {-1, 1},
                                        {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};

  for (int square = 0; square < 64; ++square) {
    const int file = squareFile(square);
    const int rank = squareRank(square);

    // pawn attacks: generation
    for (int color = WHITE; color <= BLACK; ++color) {
      const int rankStep = color == WHITE ? 1 : -1;
      const int targetRank = rank + rankStep;

      if (targetRank < 0 || targetRank >= 8)
        continue;

      for (int fileStep = -1; fileStep <= 1; fileStep += 2) {
        const int targetFile = file + fileStep;

        if (targetFile >= 0 && targetFile < 8) {
          const int target = targetRank * 8 + targetFile;

          pawnAttackTable[color][square] |= squareBB(target);
        }
      }
    }

    // knight&king attacks: generation
    for (int i = 0; i < 8; ++i) {
      const int knightFile = file + knightOffsets[i][0];
      const int knightRank = rank + knightOffsets[i][1];

      if (knightFile >= 0 && knightFile < 8 && knightRank >= 0 &&
          knightRank < 8)
        knightAttackTable[square] |= squareBB(knightRank * 8 + knightFile);

      const int kingFile = file + kingOffsets[i][0];
      const int kingRank = rank + kingOffsets[i][1];

      if (kingFile >= 0 && kingFile < 8 && kingRank >= 0 && kingRank < 8)
        kingAttackTable[square] |= squareBB(kingRank * 8 + kingFile);
    }
  }

  initialized = true;
}

BitBoard attacksPawn(Color color, int square) {
  if ((color != WHITE && color != BLACK) || square < 0 || square >= 64)
    return 0;

  return pawnAttackTable[color][square];
}

// knight attacks
BitBoard attacksKnight(int square) {
  if (square < 0 || square >= 64)
    return 0;

  return knightAttackTable[square];
}

// king attacks
BitBoard attacksKing(int square) {
  if (square < 0 || square >= 64)
    return 0;

  return kingAttackTable[square];
}

// sliding: gen
static BitBoard slidingAttacks(int square, BitBoard occupancy,
                               const int directions[][2], int directionCount) {
  if (square < 0 || square >= 64)
    return 0;

  const int sourceFile = squareFile(square);
  const int sourceRank = squareRank(square);

  BitBoard attacks = 0;

  for (int direction = 0; direction < directionCount; ++direction) {
    int file = sourceFile + directions[direction][0];
    int rank = sourceRank + directions[direction][1];

    while (file >= 0 && file < 8 && rank >= 0 && rank < 8) {
      const int target = rank * 8 + file;
      const BitBoard targetBB = squareBB(target);

      attacks |= targetBB;

      if ((occupancy & targetBB) != 0)
        break;

      file += directions[direction][0];
      rank += directions[direction][1];
    }
  }

  return attacks;
}

// bishop&rook&queen attacks
BitBoard attacksBishop(int square, BitBoard occupancy) {
  return slidingAttacks(square, occupancy, bishopDir, 4);
}
BitBoard attacksRook(int square, BitBoard occupancy) {
  return slidingAttacks(square, occupancy, rookDir, 4);
}
BitBoard attacksQueen(int square, BitBoard occupancy) {
  return attacksBishop(square, occupancy) | attacksRook(square, occupancy);
}

bool positionIsSquareAttacked(const Position *pos, int square, Color attacker) {
  if (pos == NULL || square < 0 || square >= 64 ||
      (attacker != WHITE && attacker != BLACK))
    return false;

  const Color reverseColor = attacker == WHITE ? BLACK : WHITE;

  if ((attacksPawn(reverseColor, square) & pos->pieces[attacker][PAWN]) != 0)
    return true;
  if ((attacksKnight(square) & pos->pieces[attacker][KNIGHT]) != 0)
    return true;
  if ((attacksKing(square) & pos->pieces[attacker][KING]) != 0)
    return true;

  const BitBoard diagonalAttackers =
      pos->pieces[attacker][BISHOP] | pos->pieces[attacker][QUEEN];

  if ((attacksBishop(square, pos->all) & diagonalAttackers) != 0)
    return true;

  const BitBoard straightAttackers =
      pos->pieces[attacker][ROOK] | pos->pieces[attacker][QUEEN];

  if ((attacksRook(square, pos->all) & straightAttackers) != 0)
    return true;

  return false;
}

static int bitboardFirstSquare(BitBoard bits) {
  for (int square = 0; square < 64; ++square) {
    if ((bits & squareBB(square)) != 0)
      return square;
  }
  return NO_SQUARE;
}
bool positionIsInCheck(const Position *pos, Color color) {
  if (pos == NULL || (color != WHITE && color != BLACK)) 
    return false;

  const BitBoard king = pos->pieces[color][KING];
  if (king == 0 || (king & (king - 1)) != 0)
    return false;

  const int kingSquare = bitboardFirstSquare(king);
  const Color opponent = color == WHITE ? BLACK : WHITE;

  return positionIsSquareAttacked(pos, kingSquare, opponent);
}