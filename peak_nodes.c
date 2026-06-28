/* Experiment: measure the peak live node count of a single mcts() search across
 * iteration counts, to size the node arena (see notes/mcts_opt.md). mcts.c, when
 * built with -DMCTS_MEASURE, raises the shared mcts_peak_nodes to the largest
 * tree any search reached; here we drive real MCTS-vs-negamax games and read it.
 *
 * Single-threaded on purpose: the peak is a cross-thread max done with a relaxed
 * atomic in mcts.c, which is fine for a benign maximum but can under-count under
 * contention. One thread gives the exact per-iters peak. We run several seeds
 * and report the largest, since the arena must hold the worst case, plus the
 * nodes/iter ratio that the arena-sizing rule of thumb comes from.
 *
 * Build: make peak_nodes    Run: ./peak_nodes [games_per_iter] [seeds]
 */
#include <stdio.h>
#include <stdlib.h>

#include "game_runner.h"

#include "mcts.h"
#include "negamax.h"

/* Set in mcts.c per move; defined in game_runner.c (see -DMCTS_MEASURE). */
extern int mcts_iterations;
extern int mcts_peak_nodes;

static const struct ai ai_mcts = {"MCTS", mcts};
static const struct ai ai_nega = {"NEGA", negamax_predict};

/* Play `games` MCTS-vs-negamax games (random side each) at the current
 * mcts_iterations, returning the largest mcts_peak_nodes seen. */
static int measure_peak(int games, unsigned int seed)
{
    mcts_peak_nodes = 0;
    unsigned int s = seed;
    for (int g = 0; g < games; g++) {
        int mcts_is_o = rand_r(&s) & 1;
        const struct ai *o = mcts_is_o ? &ai_mcts : &ai_nega;
        const struct ai *x = mcts_is_o ? &ai_nega : &ai_mcts;
        play_game(o, x, NULL);
    }
    return mcts_peak_nodes;
}

int main(int argc, char **argv)
{
    int games = (argc > 1) ? atoi(argv[1]) : 8;
    int seeds = (argc > 2) ? atoi(argv[2]) : 3;
    if (seeds < 1)
        seeds = 1;

    sim_init_all();

    int iters[] = {
        10000, 20000, 30000, 40000, 50000, 60000, 70000, 80000, 90000, 100000,
    };
    printf("games/iter=%d  seeds=%d  (peak = max over seeds)\n", games, seeds);
    printf("%-8s %-12s %-12s\n", "ITERS", "peak_nodes", "nodes/iter");
    for (unsigned k = 0; k < sizeof(iters) / sizeof(*iters); k++) {
        mcts_iterations = iters[k];
        int peak = 0;
        for (int s = 0; s < seeds; s++) {
            int p = measure_peak(games, 1u + (unsigned) s * 0x9e3779b9u);
            if (p > peak)
                peak = p;
        }
        printf("%-8d %-12d %-12.2f\n", iters[k], peak,
               (double) peak / iters[k]);
        fflush(stdout);
    }
    return 0;
}
