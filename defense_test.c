/* Minimal defensive-play probe for the in-kernel MCTS. The bench measures MCTS
 * vs negamax win rate but never isolates whether MCTS *defends*: a high win rate
 * could come mostly from first-move advantage. Here we hand MCTS a position
 * where the opponent threatens to complete a line next move, and check that MCTS
 * plays the only blocking move. If it does not, the "looks dumb in the TUI"
 * report is reproduced in isolation.
 *
 * Build with the sim Makefile flags; see `make defense` target.
 */
#include <stdio.h>

#include "game_runner.h"

#include "mcts.h"
#include "negamax.h"
#include "reinforcement_learning.h"

extern int mcts_iterations;

/* Place a sequence of (cell,pos) onto an empty board. */
static unsigned int board_of(const int *pos, const int *cell, int n)
{
    unsigned int t = 0;
    for (int i = 0; i < n; i++)
        t = VAL_SET_CELL(t, pos[i], (char) cell[i]);
    return t;
}

struct probe {
    const char *name;
    int pos[6];
    int cell[6];
    int n;
    char to_move;  /* whose turn (the AI under test) */
    int must_play; /* the only correct (blocking/winning) move */
};

int main(void)
{
    sim_init_all();
    mcts_iterations = 50000;

    /* O occupies two of a line; the third cell is the threat to block. */
    struct probe probes[] = {
        {
            .name = "block row 0,2 (O at 0,1)",
            .pos = {GET_INDEX(0, 0), GET_INDEX(0, 1)},
            .cell = {CELL_O, CELL_O},
            .n = 2,
            .to_move = CELL_X,
            .must_play = GET_INDEX(0, 2),
        },
        {
            .name = "block col 0,2 (O at 0,0 / 1,0)",
            .pos = {GET_INDEX(0, 0), GET_INDEX(1, 0)},
            .cell = {CELL_O, CELL_O},
            .n = 2,
            .to_move = CELL_X,
            .must_play = GET_INDEX(2, 0),
        },
        {
            .name = "take own win row (X at 1,0 / 1,1)",
            .pos = {GET_INDEX(1, 0), GET_INDEX(1, 1), GET_INDEX(0, 0)},
            .cell = {CELL_X, CELL_X, CELL_O},
            .n = 3,
            .to_move = CELL_X,
            .must_play = GET_INDEX(1, 2),
        },
    };

    struct ai ais[] = {
        {"MCTS", mcts},
        {"NEGA", negamax_predict},
    };

    int fails = 0;
    for (unsigned a = 0; a < sizeof(ais) / sizeof(*ais); a++) {
        for (unsigned i = 0; i < sizeof(probes) / sizeof(*probes); i++) {
            struct probe *p = &probes[i];
            unsigned int t = board_of(p->pos, p->cell, p->n);
            int move = ais[a].play(t, p->to_move);
            int ok = (move == p->must_play);
            printf("[%s] %-5s %s: played %d, expected %d\n",
                   ok ? "PASS" : "FAIL", ais[a].name, p->name, move,
                   p->must_play);
            fails += !ok;
        }
    }
    printf("\n%d failed\n", fails);
    return fails ? 1 : 0;
}
