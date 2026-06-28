/* Experiment: sweep mcts_iterations and report MCTS-vs-negamax win rate, think
 * time, and peak tree size. Built against the real kernel sources, so results
 * transfer directly to the module.
 *
 * Games run in parallel across pthreads. Safe because: negamax's history is a
 * stack local; tt.c is a lock-free shared atomic table (threads warm each
 * other's cache like the N_GAMES workqueue); mcts_obj (rollout PRNG) is
 * thread-local via -DMCTS_TLS=__thread. Only mcts_iterations (read-only during a
 * sweep) and the win-pattern table are shared globals.
 *
 * Build: make bench    Run: ./bench [games_per_iter] [seed] [threads]
 */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

#include "game_runner.h"
#include "mcts.h"
#include "negamax.h"

/* mcts_iterations is a module_param global in mcts.c; we set it directly.
 * mcts_peak_nodes (the per-search peak node count, raised inside mcts() under
 * -DMCTS_MEASURE) is defined in game_runner.c and read here. */
extern int mcts_iterations;
extern int mcts_peak_nodes;

static const struct ai ai_mcts = {"MCTS", mcts};
static const struct ai ai_nega = {"NEGA", negamax_predict};

struct worker_arg {
    int games;         /* games this worker plays */
    unsigned int seed; /* per-worker rng seed for side selection */
    int win, draw, loss;
    double mcts_secs;
    long mcts_moves;
};

static void *worker(void *p)
{
    struct worker_arg *a = p;
    /* Initialise this thread's own rollout PRNG (mcts_obj is __thread). */
    mcts_init();
    unsigned int s = a->seed;
    for (int g = 0; g < a->games; g++) {
        int mcts_is_o = rand_r(&s) & 1; /* randomise which side MCTS takes */
        const struct ai *o = mcts_is_o ? &ai_mcts : &ai_nega;
        const struct ai *x = mcts_is_o ? &ai_nega : &ai_mcts;
        struct play_stats st = {0};
        char w = play_game(o, x, &st);
        char mcts_cell = mcts_is_o ? CELL_O : CELL_X;
        if (w == CELL_D)
            a->draw++;
        else if (w == mcts_cell)
            a->win++;
        else
            a->loss++;
        a->mcts_secs += st.secs[mcts_cell - 1];
        a->mcts_moves += st.moves[mcts_cell - 1];
    }
    return NULL;
}

int main(int argc, char **argv)
{
    int games = (argc > 1) ? atoi(argv[1]) : 100;
    unsigned int seed = (argc > 2) ? (unsigned) atoi(argv[2]) : 1;
    int nthreads = (argc > 3) ? atoi(argv[3]) : 4;
    if (nthreads < 1)
        nthreads = 1;
    if (nthreads > games)
        nthreads = games;

    sim_init_all();

    int iters[] = {
        10000, 20000, 30000, 40000,
        50000, 60000, 70000, 80000,
        90000, 100000
    };
    printf("threads=%d games=%d\n", nthreads, games);
    printf("%-8s %-10s %-10s %-12s %-10s %-10s\n", "ITERS", "MCTS_win%",
           "games", "ms/move", "wall_s", "peak_nodes");
    for (unsigned k = 0; k < sizeof(iters) / sizeof(*iters); k++) {
        mcts_iterations = iters[k];
        mcts_peak_nodes = 0; /* reset per-iters peak (raised inside mcts()) */

        pthread_t tid[nthreads];
        struct worker_arg arg[nthreads];
        int base = games / nthreads, rem = games % nthreads;
        double wall0 = now_sec();
        for (int t = 0; t < nthreads; t++) {
            arg[t] = (struct worker_arg) {
                .games = base + (t < rem ? 1 : 0),
                .seed = seed + (unsigned) t * 0x9e3779b9u,
            };
            pthread_create(&tid[t], NULL, worker, &arg[t]);
        }

        int win = 0, draw = 0, loss = 0;
        double secs = 0;
        long moves = 0;
        for (int t = 0; t < nthreads; t++) {
            pthread_join(tid[t], NULL);
            win += arg[t].win;
            draw += arg[t].draw;
            loss += arg[t].loss;
            secs += arg[t].mcts_secs;
            moves += arg[t].mcts_moves;
        }
        double wall = now_sec() - wall0;

        int total = win + draw + loss;
        printf("%-8d %-10.1f %-10d %-12.3f %-10.3f %-10d\n", iters[k],
               total ? 100.0 * win / total : 0.0, total,
               moves ? 1e3 * secs / moves : 0.0, wall, mcts_peak_nodes);
        fflush(stdout);
    }
    return 0;
}
