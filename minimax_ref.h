/* Reference full-minimax oracle for verifying the kxo AIs. Deliberately the
 * dumbest correct implementation: plain negamax, NO alpha-beta, NO transposition
 * table, NO move ordering, NO heuristic. It is too slow to run from the empty
 * board, but on positions with few empty cells it gives the exact game-theoretic
 * answer, which is the standard against which the real (optimised, and therefore
 * bug-prone) negamax / mcts are checked.
 *
 * "Simple enough to be obviously correct" is the whole point: you cannot verify
 * a complex negamax with another complex negamax — they would share bugs.
 */
#pragma once

#include "game.h"

/* Result for a position from the side-to-move's perspective. */
struct mm_result {
    int value;          /* >0 win, 0 draw, <0 loss (magnitude encodes speed) */
    unsigned best_mask; /* bitmask of all optimal moves (cells), bit i = cell i */
};

/* Solve `table` with `player` to move, by exhaustive minimax. Fills the optimal
 * move set. Must be called on a non-terminal position (at least one empty cell).
 */
struct mm_result mm_solve(unsigned int table, char player);

/* Convenience: is `move` an optimal move in this position? */
int mm_is_optimal(unsigned int table, char player, int move);
