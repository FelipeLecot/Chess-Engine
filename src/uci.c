#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include <pthread.h>
#include "board.h"
#include "fen.h"
#include "search.h"
#include "movegen.h"
#include "evaluation.h"
#include "zobrist.h"
#include "san.h"
#include "bitboards.h"

void parsePosition(char *command, Board *board);
void parseGo(char *command, Board board);
void stopSearch(void);
void printEngineInfo(void);

char *AUTHOR = "Felipe Lecot";
char *ENGINE_NAME = "Basic Chess Engine";
const int DEFAULT_DEPTH = 7;
const int MAX_DEPTH = 64;

int main(void) {
    // Init engine
    initBitboards();
    initZobrist();
    initMoveGeneration();
    initEvaluation();
    // Init engine

    setbuf(stdin, NULL);
    setbuf(stdout, NULL);

    int bufferSize = 2000;
    char input[2000];

    Board board = {};
    while (1)
    {
        memset(input, 0, sizeof(input));
        fflush(stdout);

        if (!fgets(input, bufferSize, stdin)) {
            if (feof(stdin))
                break;
            continue;
        }

        if (input[0] == '\n')
            continue;

        if (strncmp(input, "isready", 7) == 0) {
            printf("readyok\n");
            continue;
        }

        else if (strncmp(input, "position", 8) == 0) {
            stopSearch();
            parsePosition(input, &board);
        }

        else if (strncmp(input, "ucinewgame", 10) == 0) {
            stopSearch();
            parsePosition("position startpos", &board);
        }

        else if (strncmp(input, "go", 2) == 0)
            parseGo(input, board);

        else if (strncmp(input, "stop", 4) == 0)
            stopSearch();

        else if (strncmp(input, "quit", 4) == 0) {
            stopSearch();
            break;
        }

        else if (strncmp(input, "uci", 3) == 0)
            printEngineInfo();
    }

    return 0;
}

void parsePosition(char *command, Board *board) {
    command += 9;
    char *current_char = command;

    setFen(board, START_FEN);

    current_char = strstr(command, "fen");
    if (current_char != NULL)
    {
        current_char += 4;
        setFen(board, current_char);
    }

    char *san = strstr(command, "moves");

    if (san != NULL)
    {
        san += 6;

        while (*san)
        {
            pushSan(board, san);
            while (*san && *san != ' ')
                san++;
            san++;
        }
    }
}

static clock_t go_start;

static void onDepthComplete(int depth, int eval, int nodes) {
    double ms = (double)(clock() - go_start) * 1000 / CLOCKS_PER_SEC;
    printf("info depth %d score cp %d nodes %d time %.0f\n", depth, eval, nodes, ms);
}

typedef struct {
    Board board;
    int depth;
    SearchContext ctx;
} GoJob;

static GoJob go_job;
static pthread_t search_thread;
static int search_running = 0;

static void *runSearch(void *arg) {
    GoJob *job = (GoJob *)arg;
    int eval = search(job->board, job->depth, &job->ctx);
    double time_spent = (double)(clock() - go_start) * 1000 / CLOCKS_PER_SEC;

    printf("info depth %d score cp %d nodes %d time %.0f\n",
           job->ctx.maxDepth, eval, job->ctx.nodesSearched, time_spent);

    char san[8];
    memset(san, 0, sizeof(san));
    if (job->ctx.bestMove.fromSquare == 0 && job->ctx.bestMove.toSquare == 0) {
        Move moves[256];
        Board copy = job->board;
        if (legalMoves(&copy, moves) > 0)
            moveToSan(moves[0], san);
    } else {
        moveToSan(job->ctx.bestMove, san);
    }
    printf("bestmove %s\n", san);
    fflush(stdout);
    return NULL;
}

void stopSearch(void) {
    if (!search_running)
        return;
    go_job.ctx.stop = 1;
    pthread_join(search_thread, NULL);
    search_running = 0;
}

void parseGo(char *command, Board board) {
    int depth = DEFAULT_DEPTH;

    char *depthStr = strstr(command, "depth");
    if (depthStr != NULL) {
        depthStr += 5;
        while (*depthStr == ' ') depthStr++;

        int parsedDepth = atoi(depthStr);
        if (parsedDepth > 0 && parsedDepth <= MAX_DEPTH) {
            depth = parsedDepth;
        }
    } else if (strstr(command, "infinite") != NULL) {
        depth = MAX_DEPTH;
    }

    Move legal[256];
    if (legalMoves(&board, legal) == 0) {
        printf("bestmove 0000\n");
        return;
    }

    stopSearch();

    memset(&go_job, 0, sizeof(go_job));
    go_job.board = board;
    go_job.depth = depth;
    go_job.ctx.onDepthComplete = onDepthComplete;
    go_start = clock();

    if (pthread_create(&search_thread, NULL, runSearch, &go_job) == 0)
        search_running = 1;
    else
        runSearch(&go_job);
}

void printEngineInfo(void) {
    printf("id name %s\n", ENGINE_NAME);
    printf("id author %s\n", AUTHOR);
    printf("uciok\n");
    fflush(stdout);
}