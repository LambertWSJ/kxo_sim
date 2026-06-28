/* See minimax_ref.h. Plain exhaustive negamax — no pruning of any kind. */
#include "minimax_ref.h"

#define MM_WIN 1000 /* terminal magnitude; minus depth so faster wins rank higher */

static char other(char p)
{
    return p ^ CELL_O ^ CELL_X;
}

/* Negamax value of `table` with `player` to move, `depth` plies deep so far.
 * Returns the value from `player`'s perspective. */
static int mm_value(unsigned int table, char player, int depth)
{
    char win = check_win(table);
    if (win != CELL_EMPTY) {
        if (win == CELL_D)
            return 0;
        /* A finished line means the *previous* mover won, i.e. `player` (to move
         * now) has lost. Lose later (bigger depth) is less bad. */
        return -(MM_WIN - depth);
    }

    int moves[N_GRIDS];
    int n = fill_moves(table, moves);
    int best = -1000000;
    for (int i = 0; i < n; i++) {
        unsigned int next = VAL_SET_CELL(table, moves[i], player);
        int v = -mm_value(next, other(player), depth + 1);
        if (v > best)
            best = v;
    }
    return best;
}

struct mm_result mm_solve(unsigned int table, char player)
{
    struct mm_result r = {.value = -1000000, .best_mask = 0};
    int moves[N_GRIDS];
    int n = fill_moves(table, moves);
    for (int i = 0; i < n; i++) {
        unsigned int next = VAL_SET_CELL(table, moves[i], player);
        int v = -mm_value(next, other(player), 1);
        if (v > r.value) {
            r.value = v;
            r.best_mask = 1u << moves[i]; /* new best resets the set */
        } else if (v == r.value) {
            r.best_mask |= 1u << moves[i]; /* tie joins the optimal set */
        }
    }
    return r;
}

int mm_is_optimal(unsigned int table, char player, int move)
{
    if (move < 0 || move >= N_GRIDS)
        return 0;
    struct mm_result r = mm_solve(table, player);
    return (r.best_mask >> move) & 1u;
}
