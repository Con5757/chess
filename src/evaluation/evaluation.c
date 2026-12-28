#include "evaluation.h"

static const int pieceValues[6] = {
    100, // Pawn
    320, // Knight
    330, // Bishop
    500, // Rook
    900, // Queen
    0    // King
};

static int absolute(int value) { return value < 0 ? -value : value; }

static int bitCount(BitBoard bits) {
  int count = 0;

  while (bits != 0) {
    bits &= bits - 1;
    ++count;
  }

  return count;
}

static int countPawnsOnFile(BitBoard pawns, int file) {
  int count = 0;

  for (int rank = 0; rank < 8; ++rank) {
    if ((pawns & squareBB(rank * 8 + file)) != 0)
      ++count;
  }

  return count;
}

static int centerScore(int file, int rank) {
  return 14 - absolute(2 * file - 7) - absolute(2 * rank - 7);
}

static bool isPassedPawn(const Position *pos, Color color, int square) {
  const Color enemy = color == WHITE ? BLACK : WHITE;
  const int file = squareFile(square);
  const int rank = squareRank(square);

  BitBoard enemyPawns = pos->pieces[enemy][PAWN];

  for (int enemySquare = 0; enemySquare < 64; ++enemySquare) {
    if ((enemyPawns & squareBB(enemySquare)) == 0)
      continue;

    const int enemyFile = squareFile(enemySquare);
    const int enemyRank = squareRank(enemySquare);

    if (absolute(enemyFile - file) > 1)
      continue;

    if (color == WHITE && enemyRank > rank)
      return false;

    if (color == BLACK && enemyRank < rank)
      return false;
  }

  return true;
}

static int calculateGamePhase(const Position *pos) {
  int phase = 0;

  for (int color = WHITE; color <= BLACK; ++color) {
    phase += bitCount(pos->pieces[color][KNIGHT]);
    phase += bitCount(pos->pieces[color][BISHOP]);
    phase += bitCount(pos->pieces[color][ROOK]) * 2;
    phase += bitCount(pos->pieces[color][QUEEN]) * 4;
  }

  if (phase > 24)
    phase = 24;

  return phase;
}

static int evaluateSide(const Position *pos, Color color, int phase) {
  const Color enemy = color == WHITE ? BLACK : WHITE;

  const BitBoard pawns = pos->pieces[color][PAWN];
  const BitBoard enemyPawns = pos->pieces[enemy][PAWN];

  int score = 0;

  for (int piece = PAWN; piece <= KING; ++piece) {
    BitBoard pieces = pos->pieces[color][piece];

    for (int square = 0; square < 64; ++square) {
      const BitBoard mask = squareBB(square);

      if ((pieces & mask) == 0)
        continue;

      const int file = squareFile(square);
      const int rank = squareRank(square);
      const int relativeRank = color == WHITE ? rank : 7 - rank;
      const int center = centerScore(file, rank);

      score += pieceValues[piece];

      switch (piece) {
      case PAWN:
        score += relativeRank * 8;
        score += center * 2;

        if (isPassedPawn(pos, color, square))
          score += relativeRank * relativeRank * 3;

        break;

      case KNIGHT:
        score += center * 8;
        break;

      case BISHOP:
        score += center * 5;
        break;

      case ROOK: {
        if (relativeRank == 6)
          score += 12;

        const int ownPawns = countPawnsOnFile(pawns, file);
        const int opposingPawns = countPawnsOnFile(enemyPawns, file);

        if (ownPawns == 0)
          score += opposingPawns == 0 ? 15 : 8;

        break;
      }

      case QUEEN:
        score += center * 2;
        break;

      case KING: {
        const int middleGameScore = -center * 6 + (relativeRank == 0 ? 10 : 0);
        const int endGameScore = center * 6;

        score += (middleGameScore * phase + endGameScore * (24 - phase)) / 24;

        break;
      }
      }
    }
  }

  if (bitCount(pos->pieces[color][BISHOP]) >= 2)
    score += 28;

  for (int file = 0; file < 8; ++file) {
    const int ownCount = countPawnsOnFile(pawns, file);

    if (ownCount == 0)
      continue;

    if (ownCount > 1)
      score -= (ownCount - 1) * 12;

    const int adjacentLeft = file > 0 ? countPawnsOnFile(pawns, file - 1) : 0;
    const int adjacentRight = file < 7 ? countPawnsOnFile(pawns, file + 1) : 0;

    if (adjacentLeft == 0 && adjacentRight == 0)
      score -= ownCount * 10;
  }

  return score;
}

int evaluationEvaluate(const Position *pos) {
  if (pos == NULL)
    return 0;

  if (pos->sideToMove != WHITE && pos->sideToMove != BLACK)
    return 0;

  const int phase = calculateGamePhase(pos);

  const int whiteScore = evaluateSide(pos, WHITE, phase);
  const int blackScore = evaluateSide(pos, BLACK, phase);

  const int score = whiteScore - blackScore;

  return pos->sideToMove == WHITE ? score : -score;
}