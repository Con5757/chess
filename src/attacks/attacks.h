#ifndef ATTACKS_H
#define ATTACKS_H

#include "../core/chess.h"

// init precomp tables
void attacksInit(void);

// leap
BitBoard attacksPawn(Color color, int square);
BitBoard attacksKnight(int square);
BitBoard attacksKing(int square);

// sliding
BitBoard attacksBishop(int square, BitBoard occupancy);
BitBoard attacksRook(int square, BitBoard occupancy);
BitBoard attacksQueen(int square, BitBoard occupancy);

// pos attack detection
bool positionIsSquareAttacked(const Position *pos, int square, Color attacker);

// check detection
bool positionIsInCheck(const Position *pos, Color color);

#endif