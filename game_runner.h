/* Game runner shared by all sim experiments.
 *
 * Every kxo AI has the same shape: int play(unsigned int table, char player).
 * game_runner is agnostic to which ones it drives: MCTS vs negamax, RL vs RL, etc.
 */
#pragma once

#include "game.h"

/* A player: name for reporting + the kxo move function (mcts / negamax_predict /
 * play_rl). All three share this signature. */
typedef int (*ai_play_fn)(unsigned int table, char player);

struct ai {
    const char *name;
    ai_play_fn play;
};

/* Per-side timing/move accounting, filled by play_game so callers can report
 * ms/move for whichever side they care about. NULL pointers are ignored. */
struct play_stats {
    double secs[2]; /* [CELL_O-1], [CELL_X-1] cumulative think time */
    long moves[2];  /* matching move counts */
};

/* Play one full game from the empty board. o / x are the AIs for CELL_O (moves
 * first, as in the kernel) and CELL_X. Returns the winner cell
 * (CELL_O / CELL_X / CELL_D). Pass stats to accumulate per-side timing, or NULL.
 */
char play_game(const struct ai *o, const struct ai *x, struct play_stats *stats);

/* Monotonic seconds, for ad-hoc timing in experiments. */
double now_sec(void);

/* One-time setup before playing: win-pattern table plus per-AI init
 * (tt clear for negamax, PRNG for mcts, state space for RL). */
void sim_init_all(void);
