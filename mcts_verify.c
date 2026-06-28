/* Experiment: verify MCTS against the brute-force minimax oracle.
 *
 * MCTS cannot be checked move-for-move like negamax: it is a randomised
 * estimator, so it is allowed to differ on positions where several moves are
 * close in value. Instead we check it where the oracle says the choice MATTERS —
 * positions with a *small* optimal-move set (so a wrong move is genuinely a
 * blunder) — and require MCTS, given enough iterations, to pick an optimal move
 * the overwhelming majority of the time. A small failure budget is expected and
 * is the honest difference between verifying an exact search and a Monte-Carlo
 * one.
 *
 * This complements bench.c: bench checks the *statistical* property (win rate
 * rises with iterations); this checks *decision quality* against ground truth.
 *
 * Build: make mcts_verify    Run: ./mcts_verify [positions] [iters] [seed]
 */
#include <stdio.h>
#include <stdlib.h>

#include "game_runner.h"
#include "minimax_ref.h"

#include "mcts.h"

extern int mcts_iterations;

#define MIN_FILLED 8
/* Only test positions where the choice clearly matters: at most this many moves
 * are optimal (so picking outside the set is a real mistake, not a toss-up). */
#define MAX_OPTIMAL 2
/* MCTS is stochastic; allow this fraction of decisive positions to be missed
 * before we call it broken. A correct MCTS at high iters should be well under. */
#define FAIL_BUDGET_PCT 5

static char other(char p)
{
    return p ^ CELL_O ^ CELL_X;
}

static int popcount(unsigned x)
{
    int c = 0;
    for (; x; x &= x - 1)
        c++;
    return c;
}

static unsigned int random_position(unsigned int *seed, char *to_move, int *ok)
{
    unsigned int table = 0;
    char turn = CELL_O;
    int filled = 0;
    *ok = 0;
    while (filled < MIN_FILLED) {
        if (check_win(table) != CELL_EMPTY)
            return table;
        int moves[N_GRIDS];
        int n = fill_moves(table, moves);
        if (n == 0)
            return table;
        int mv = moves[rand_r(seed) % n];
        table = VAL_SET_CELL(table, mv, turn);
        turn = other(turn);
        filled++;
    }
    if (check_win(table) != CELL_EMPTY)
        return table;
    *to_move = turn;
    *ok = 1;
    return table;
}

int main(int argc, char **argv)
{
    int want = (argc > 1) ? atoi(argv[1]) : 300;
    int iters = (argc > 2) ? atoi(argv[2]) : 50000;
    unsigned int seed = (argc > 3) ? (unsigned) atoi(argv[3]) : 1;

    sim_init_all();
    mcts_iterations = iters;

    int decisive = 0, blunders = 0;
    unsigned int s = seed;
    for (long attempts = 0; decisive < want && attempts < (long) want * 200;
         attempts++) {
        char to_move;
        int ok;
        unsigned int table = random_position(&s, &to_move, &ok);
        if (!ok)
            continue;

        struct mm_result truth = mm_solve(table, to_move);
        /* Only positions where the move matters (small optimal set). */
        if (popcount(truth.best_mask) > MAX_OPTIMAL)
            continue;

        int got = mcts(table, to_move);
        decisive++;
        if (!((truth.best_mask >> got) & 1u)) {
            blunders++;
            if (blunders <= 10) {
                printf("MISS table=0x%08x to_move=%c: mcts=%d, "
                       "optimal_mask=0x%05x value=%d\n",
                       table, to_move == CELL_O ? 'O' : 'X', got,
                       truth.best_mask, truth.value);
            }
        }
    }

    double pct = decisive ? 100.0 * blunders / decisive : 0.0;
    printf("\nMCTS @ %d iters on %d decisive positions: %d blunders (%.1f%%), "
           "budget %d%%\n",
           iters, decisive, blunders, pct, FAIL_BUDGET_PCT);
    int bad = pct > FAIL_BUDGET_PCT;
    printf("%s\n", bad ? "FAIL: over budget" : "PASS: within budget");
    return bad;
}
