#include "uci.h"

#include "../core/chess.h"
#include "../core/move.h"
#include "../makemove/makemove.h"
#include "../movegen/movegen.h"
#include "../search/search.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define UCI_LINE_MAX 4096
#define UCI_FEN_MAX 256
#define UCI_SEARCH_DEPTH 4

static int parseSquare(const char *text) {
  if (text == NULL || text[0] < 'a' || text[0] > 'h' || text[1] < '1' ||
      text[1] > '8')
    return NO_SQUARE;

  const int file = text[0] - 'a';
  const int rank = text[1] - '1';

  return rank * 8 + file;
}

static int parsePromotion(char symbol) {
  switch (symbol) {
  case 'n':
    return KNIGHT;
  case 'b':
    return BISHOP;
  case 'r':
    return ROOK;
  case 'q':
    return QUEEN;
  default:
    return MOVE_NO_PROMOTION;
  }
}

static bool applyUciMove(Position *pos, const char *text) {
  const size_t length = strlen(text);

  if (length != 4 && length != 5)
    return false;

  const int from = parseSquare(text);
  const int to = parseSquare(text + 2);

  if (from == NO_SQUARE || to == NO_SQUARE || from == to)
    return false;

  const int promotion =
      length == 5 ? parsePromotion(text[4]) : MOVE_NO_PROMOTION;

  if (length == 5 && promotion == MOVE_NO_PROMOTION)
    return false;

  MoveList legalMoves;

  if (!movegenGenerateLegal(pos, &legalMoves))
    return false;

  for (size_t i = 0; i < legalMoves.count; ++i) {
    const Move move = legalMoves.moves[i];

    if (moveFrom(move) != from || moveTo(move) != to ||
        movePromotionPiece(move) != promotion)
      continue;

    MoveUndo undo;
    return positionMakeMove(pos, move, &undo);
  }

  return false;
}

static bool handlePositionCommand(Position *position) {
  char *token = strtok(NULL, " \t\r\n");

  if (token == NULL)
    return false;

  Position candidate;

  if (strcmp(token, "startpos") == 0) {
    positionStart(&candidate);
    token = strtok(NULL, " \t\r\n");
  } else if (strcmp(token, "fen") == 0) {
    char fen[UCI_FEN_MAX] = {0};

    for (int i = 0; i < 6; ++i) {
      token = strtok(NULL, " \t\r\n");

      if (token == NULL)
        return false;

      const size_t used = strlen(fen);
      const size_t remaining = sizeof(fen) - used;

      const int written =
          snprintf(fen + used, remaining, "%s%s", i == 0 ? "" : " ", token);

      if (written < 0 || (size_t)written >= remaining)
        return false;
    }

    if (!positionFromFen(&candidate, fen))
      return false;

    token = strtok(NULL, " \t\r\n");
  } else {
    return false;
  }

  if (token != NULL) {
    if (strcmp(token, "moves") != 0)
      return false;

    while ((token = strtok(NULL, " \t\r\n")) != NULL) {
      if (!applyUciMove(&candidate, token))
        return false;
    }
  }

  *position = candidate;
  return true;
}

static void printBestMove(Move move) {
  if (move == MOVE_NONE) {
    puts("bestmove 0000");
    fflush(stdout);
    return;
  }

  const int from = moveFrom(move);
  const int to = moveTo(move);

  char text[6];

  text[0] = (char)('a' + squareFile(from));
  text[1] = (char)('1' + squareRank(from));
  text[2] = (char)('a' + squareFile(to));
  text[3] = (char)('1' + squareRank(to));

  size_t length = 4;

  switch (movePromotionPiece(move)) {
  case KNIGHT:
    text[length++] = 'n';
    break;
  case BISHOP:
    text[length++] = 'b';
    break;
  case ROOK:
    text[length++] = 'r';
    break;
  case QUEEN:
    text[length++] = 'q';
    break;
  default:
    break;
  }

  text[length] = '\0';

  printf("bestmove %s\n", text);
  fflush(stdout);
}

static void handleGo(const Position *position) {
  SearchResult result;

  if (!searchFindBestMove(position, UCI_SEARCH_DEPTH, &result)) {
    puts("info string search failed");
    printBestMove(MOVE_NONE);
    return;
  }

  printf("info depth %u score cp %d nodes %llu\n", result.depth, result.score,
         (unsigned long long)result.nodes);

  printBestMove(result.bestMove);
}

int uciRun(void) {
  char line[UCI_LINE_MAX];

  Position position;
  positionStart(&position);

  while (fgets(line, sizeof(line), stdin) != NULL) {
    char *command = strtok(line, " \t\r\n");

    if (command == NULL)
      continue;

    if (strcmp(command, "uci") == 0) {
      puts("id name ChessEngine");
      puts("id author Con5757");
      puts("uciok");
      fflush(stdout);
    } else if (strcmp(command, "isready") == 0) {
      puts("readyok");
      fflush(stdout);
    } else if (strcmp(command, "ucinewgame") == 0) {
      positionStart(&position);
    } else if (strcmp(command, "position") == 0) {
      if (!handlePositionCommand(&position))
        puts("info string invalid position command");

      fflush(stdout);
    } else if (strcmp(command, "go") == 0) {
      handleGo(&position);
    } else if (strcmp(command, "quit") == 0) {
      break;
    } else if (strcmp(command, "stop") == 0 ||
               strcmp(command, "ponderhit") == 0 ||
               strcmp(command, "debug") == 0 ||
               strcmp(command, "setoption") == 0) {
      // Not implemented yet
    }
  }

  return 0;
}
