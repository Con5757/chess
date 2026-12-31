#include "uci.h"

#include "../core/chess.h"
#include "../core/move.h"
#include "../makemove/makemove.h"
#include "../movegen/movegen.h"
#include "../search/search.h"

#include <errno.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>

typedef HANDLE thrd_t;

#define thrd_success 0

typedef struct {
  int (*function)(void *);
  void *argument;
} WindowsThreadStart;

static DWORD WINAPI windowsThreadEntry(LPVOID parameter) {
  WindowsThreadStart *start = parameter;

  int (*function)(void *) = start->function;
  void *argument = start->argument;

  free(start);

  return (DWORD)function(argument);
}

static int thrd_create(thrd_t *thread, int (*function)(void *),
                       void *argument) {
  WindowsThreadStart *start = malloc(sizeof(*start));

  if (start == NULL)
    return -1;

  start->function = function;
  start->argument = argument;

  *thread = CreateThread(NULL, 0, windowsThreadEntry, start, 0, NULL);

  if (*thread == NULL) {
    free(start);
    return -1;
  }

  return thrd_success;
}

static int thrd_join(thrd_t thread, int *result) {
  if (WaitForSingleObject(thread, INFINITE) != WAIT_OBJECT_0) {
    CloseHandle(thread);
    return -1;
  }

  DWORD exitCode = 0;
  const BOOL success = GetExitCodeThread(thread, &exitCode);

  CloseHandle(thread);

  if (!success)
    return -1;

  if (result != NULL)
    *result = (int)exitCode;

  return thrd_success;
}

#else

#include <threads.h>

#endif

#define UCI_LINE_MAX 4096
#define UCI_FEN_MAX 256
#define UCI_DEFAULT_DEPTH 4

typedef struct {
  Position position;
  SearchLimits limits;
  atomic_bool stopRequested;
} SearchJob;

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

static bool parseUnsigned(const char *text, uint64_t *value) {
  if (text == NULL || value == NULL || text[0] == '-')
    return false;

  errno = 0;

  char *end = NULL;
  const unsigned long long parsed = strtoull(text, &end, 10);

  if (errno == ERANGE || end == text || *end != '\0')
    return false;

  *value = (uint64_t)parsed;
  return true;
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

static void printSearchResult(const SearchResult *result) {
  printf("info depth %u score cp %d nodes %llu time %llu\n", result->depth,
         result->score, (unsigned long long)result->nodes,
         (unsigned long long)result->elapsedMs);

  printf("info string tt_hits %llu tt_cutoffs %llu qnodes %llu "
         "null_attempts %llu null_cutoffs %llu "
         "lmr_reductions %llu lmr_researches %llu\n",

         (unsigned long long)result->ttHits,
         (unsigned long long)result->ttCutoffs,
         (unsigned long long)result->qnodes,

         (unsigned long long)result->nullMoveAttempts,
         (unsigned long long)result->nullMoveCutoffs,

         (unsigned long long)result->lmrReductions,
         (unsigned long long)result->lmrResearches);

  printBestMove(result->bestMove);
}

static int searchWorker(void *argument) {
  SearchJob *job = argument;

  SearchResult result;

  if (!searchFindBestMoveWithLimits(&job->position, &job->limits,
                                    &job->stopRequested, &result)) {
    puts("info string search failed");
    printBestMove(MOVE_NONE);
    return 0;
  }

  printSearchResult(&result);

  return 0;
}

static SearchLimits parseGoLimits(const Position *position) {
  SearchLimits limits = {.maxDepth = UCI_DEFAULT_DEPTH};

  uint64_t whiteTime = 0;
  uint64_t blackTime = 0;
  uint64_t whiteIncrement = 0;
  uint64_t blackIncrement = 0;

  bool hasWhiteTime = false;
  bool hasBlackTime = false;
  bool hasWhiteIncrement = false;
  bool hasBlackIncrement = false;

  bool hasMoveTime = false;
  bool hasDepth = false;
  bool hasClock = false;

  char *token;

  while ((token = strtok(NULL, " \t\r\n")) != NULL) {
    if (strcmp(token, "infinite") == 0) {
      limits.maxDepth = SEARCH_MAX_DEPTH;
      continue;
    }

    if (strcmp(token, "ponder") == 0)
      continue;

    char *value = strtok(NULL, " \t\r\n");

    if (value == NULL)
      break;

    uint64_t parsed;

    if (!parseUnsigned(value, &parsed))
      continue;

    if (strcmp(token, "depth") == 0) {
      if (parsed > 0) {
        limits.maxDepth =
            parsed > SEARCH_MAX_DEPTH ? SEARCH_MAX_DEPTH : (unsigned int)parsed;

        hasDepth = true;
      }
    } else if (strcmp(token, "movetime") == 0) {
      limits.moveTimeMs = parsed;
      hasMoveTime = true;
    } else if (strcmp(token, "wtime") == 0) {
      whiteTime = parsed;
      hasWhiteTime = true;
      hasClock = true;
    } else if (strcmp(token, "btime") == 0) {
      blackTime = parsed;
      hasBlackTime = true;
      hasClock = true;
    } else if (strcmp(token, "winc") == 0) {
      whiteIncrement = parsed;
      hasWhiteIncrement = true;
    } else if (strcmp(token, "binc") == 0) {
      blackIncrement = parsed;
      hasBlackIncrement = true;
    } else if (strcmp(token, "movestogo") == 0) {
      limits.movesToGo =
          parsed > UINT32_MAX ? UINT32_MAX : (unsigned int)parsed;
    }
  }

  if (hasMoveTime) {
    limits.maxDepth = hasDepth ? limits.maxDepth : SEARCH_MAX_DEPTH;
  } else if (hasClock) {
    if (position->sideToMove == WHITE) {
      limits.remainingTimeMs = hasWhiteTime ? whiteTime : 0;

      limits.incrementMs = hasWhiteIncrement ? whiteIncrement : 0;
    } else {
      limits.remainingTimeMs = hasBlackTime ? blackTime : 0;

      limits.incrementMs = hasBlackIncrement ? blackIncrement : 0;
    }

    if (!hasDepth)
      limits.maxDepth = SEARCH_MAX_DEPTH;
  }

  return limits;
}

static void stopAndJoinSearch(SearchJob *job, thrd_t *worker, bool *running) {
  if (!*running)
    return;

  atomic_store_explicit(&job->stopRequested, true, memory_order_relaxed);

  thrd_join(*worker, NULL);

  *running = false;
}

static void startSearch(SearchJob *job, thrd_t *worker, bool *running,
                        const Position *position, const SearchLimits *limits) {
  job->position = *position;
  job->limits = *limits;

  atomic_init(&job->stopRequested, false);

  if (thrd_create(worker, searchWorker, job) == thrd_success) {
    *running = true;
    return;
  }

  puts("info string search thread unavailable; using synchronous search");

  SearchResult result;

  if (searchFindBestMoveWithLimits(&job->position, &job->limits,
                                   &job->stopRequested, &result)) {
    printSearchResult(&result);
  } else {
    puts("info string search failed");
    printBestMove(MOVE_NONE);
  }

  *running = false;
}

int uciRun(void) {
  char line[UCI_LINE_MAX];

  Position position;
  positionStart(&position);

  SearchJob searchJob;
  thrd_t worker;
  bool searchRunning = false;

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
      stopAndJoinSearch(&searchJob, &worker, &searchRunning);

      positionStart(&position);
      searchClearTranspositionTable();

    } else if (strcmp(command, "position") == 0) {
      stopAndJoinSearch(&searchJob, &worker, &searchRunning);

      if (!handlePositionCommand(&position))
        puts("info string invalid position command");

      fflush(stdout);

    } else if (strcmp(command, "go") == 0) {
      stopAndJoinSearch(&searchJob, &worker, &searchRunning);

      const SearchLimits limits = parseGoLimits(&position);

      startSearch(&searchJob, &worker, &searchRunning, &position, &limits);

    } else if (strcmp(command, "stop") == 0) {
      stopAndJoinSearch(&searchJob, &worker, &searchRunning);

    } else if (strcmp(command, "quit") == 0) {
      stopAndJoinSearch(&searchJob, &worker, &searchRunning);

      break;

    } else if (strcmp(command, "ponderhit") == 0 ||
               strcmp(command, "debug") == 0 ||
               strcmp(command, "setoption") == 0) {
      // NIY
    }
  }

  stopAndJoinSearch(&searchJob, &worker, &searchRunning);

  return 0;
}