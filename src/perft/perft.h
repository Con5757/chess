#ifndef PERFT_H
#define PERFT_H

#include "../core/chess.h"

#include <stdbool.h>
#include <stdint.h>

bool perftCount(const Position *pos, unsigned int depth, uint64_t *nodes);

#endif