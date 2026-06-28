/* Smoke test for RL now that it is compiled into the sim (build with RL=1).
 * Confirms play_rl runs without crashing and returns legal moves, then plays a
 * batch of RL-vs-negamax games so RL's TD updates exercise find_rl_state /
 * update_state_value / the LRU arena under the real code paths. This is the
 * first time RL runs outside the kernel module, so the goal is "does it work at
 * all", not strength.
 *
 * Build: make RL=1 rl_smoke    Run: ./rl_smoke [games]
 */
#include <stdio.h>
#include <stdlib.h>

#include "game_runner.h"

#include "negamax.h"
#include "reinforcement_learning.h"

static const struct ai ai_rl = {"RL", play_rl};
static const struct ai ai_nega = {"NEGA", negamax_predict};

int main(int argc, char **argv)
{
    int games = (argc > 1) ? atoi(argv[1]) : 50;

    sim_init_all();

    /* 1) sanity: RL returns a legal move on the empty board. */
    int mv = play_rl(0, CELL_O);
    if (mv < 0 || mv >= N_GRIDS) {
        printf("FAIL: play_rl on empty board returned illegal move %d\n", mv);
        return 1;
    }
    printf("play_rl(empty, O) = %d (legal)\n", mv);

    /* 2) play RL vs negamax both ways, just to drive the code paths. */
    int rl_win = 0, draw = 0, rl_loss = 0;
    for (int g = 0; g < games; g++) {
        int rl_is_o = g & 1;
        const struct ai *o = rl_is_o ? &ai_rl : &ai_nega;
        const struct ai *x = rl_is_o ? &ai_nega : &ai_rl;
        char w = play_game(o, x, NULL);
        char rl_cell = rl_is_o ? CELL_O : CELL_X;
        if (w == CELL_D)
            draw++;
        else if (w == rl_cell)
            rl_win++;
        else
            rl_loss++;
    }
    printf("RL vs NEGA over %d games: win=%d draw=%d loss=%d\n", games, rl_win,
           draw, rl_loss);
    printf("PASS: RL ran to completion without crashing\n");

    free_rl_agent();
    return 0;
}
