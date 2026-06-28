#include <time.h>

#include "game_runner.h"
#include "mcts.h"
#include "negamax.h"
#ifdef SIM_HAS_RL
#include "reinforcement_learning.h"
#endif

/* Under -DMCTS_MEASURE, mcts.c references this to record the peak live nodes of
 * any single search (for arena sizing). Defined here so every experiment that
 * links game_runner.o provides the symbol; bench reads it, others just satisfy the
 * link. Relaxed atomic max is done on the mcts.c side. */
#ifdef MCTS_MEASURE
int mcts_peak_nodes;
#endif

double now_sec(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

char play_game(const struct ai *o, const struct ai *x, struct play_stats *stats)
{
    unsigned int table = 0;
    char turn = CELL_O;

    for (;;) {
        char w = check_win(table);
        if (w != CELL_EMPTY)
            return w;

        const struct ai *cur = (turn == CELL_O) ? o : x;
        int side = turn - 1; /* CELL_O=1 -> 0, CELL_X=2 -> 1 */
        int move;
        if (stats) {
            double t0 = now_sec();
            move = cur->play(table, turn);
            stats->secs[side] += now_sec() - t0;
            stats->moves[side]++;
        } else {
            move = cur->play(table, turn);
        }
        if (move < 0) /* no legal move (shouldn't happen before a terminal) */
            return CELL_D;
        table = VAL_SET_CELL(table, move, turn);
        turn ^= CELL_O ^ CELL_X;
    }
}

void sim_init_all(void)
{
    fill_win_patterns();
    mcts_init();
    negamax_init();
#ifdef SIM_HAS_RL
    init_rl_agent();
#endif
}
