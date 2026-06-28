/* Experiment: watch the +-(WIN_SCORE + depth) terminal score flow up the negamax
 * tree, to confirm the sign/magnitude story in negamax.c's terminal comment.
 *
 * It #includes the REAL kxo negamax.c so it can call the file-static negamax()
 * directly (negamax.h only exposes negamax_predict). For each root move it prints
 * the per-move score the search returns -- i.e. what the root sees AFTER one
 * negation -- so a forced win shows up as +(3000+depth) and a forced loss as
 * -(3000+depth). Because we #include the .c, this experiment links its own
 * negamax (see the score_probe rule in the Makefile: it must NOT also link
 * build/negamax.o, or negamax would be defined twice).
 *
 * Build: make score_probe    Run: ./score_probe
 */
#include <stdarg.h>
#include <stdio.h>

#include "game_runner.h"
#include "negamax.h"

/* Pull in the file-static negamax(). util.h's get_score, tt.c's tt_*, and
 * game.c's check_win/fill_moves come from the headers/other objects. */
#include "../kxo_2025/src/negamax.c"

static char other(char p)
{
    return p ^ CELL_O ^ CELL_X;
}

/* Build a board by placing cells: pairs of (pos, cell), terminated by pos < 0. */
static unsigned int board_of(int first, ...)
{
    unsigned int t = 0;
    va_list ap;
    va_start(ap, first);
    for (int pos = first; pos >= 0; pos = va_arg(ap, int)) {
        int cell = va_arg(ap, int);
        t = VAL_SET_CELL(t, pos, cell);
    }
    va_end(ap);
    return t;
}

static void show_cell(unsigned int t, int p)
{
    int c = TABLE_GET_CELL(t, p);
    putchar(c == CELL_O ? 'O' : c == CELL_X ? 'X' : '.');
}

static void print_board(unsigned int t)
{
    for (int r = 0; r < BOARD_SIZE; r++) {
        printf("    ");
        for (int c = 0; c < BOARD_SIZE; c++)
            show_cell(t, GET_INDEX(r, c));
        putchar('\n');
    }
}

/* For `to_move` at the root `table`, evaluate every legal move with the real
 * negamax at the given depth and print the score the root sees for that move
 * (already negated once, so it is from `to_move`'s perspective). */
static void probe(const char *label, unsigned int table, char to_move, int depth)
{
    struct history h;
    memset(&h, 0, sizeof(h));

    printf("== %s  (to move: %c, depth=%d)\n", label,
           to_move == CELL_O ? 'O' : 'X', depth);
    print_board(table);

    int moves[N_GRIDS];
    int n = fill_moves(table, moves);
    char opp = other(to_move);
    int best = -1000000, best_mv = -1;
    for (int i = 0; i < n; i++) {
        unsigned int next = VAL_SET_CELL(table, moves[i], to_move);
        /* Same negation the search itself applies at the parent. */
        int s = -negamax(&h, next, depth - 1, opp, -100000, 100000).score;
        printf("    move %2d (r%dc%d) -> score %+d%s\n", moves[i],
               GET_ROW(moves[i]), GET_COL(moves[i]), s,
               (s > WIN_SCORE - 100) ? "   <- forced WIN"
               : (s < -(WIN_SCORE - 100)) ? "   <- forced LOSS"
                                          : "");
        if (s > best) {
            best = s;
            best_mv = moves[i];
        }
    }
    printf("    => negamax picks move %d with score %+d\n\n", best_mv, best);
}

int main(void)
{
    sim_init_all();

    /* Case 1: O to move, O already has two-in-a-row (0,1); playing 2 completes
     * three-in-a-row on the top edge -> immediate win. The winning move's score
     * must come back as +(WIN_SCORE + depth-of-the-terminal-child). */
    unsigned int win_now =
        board_of(0, CELL_O, 1, CELL_O, 4, CELL_X, 5, CELL_X, -1);
    probe("O wins this move", win_now, CELL_O, 6);

    /* Case 2: O to move, X already has two-in-a-row in two separate lines
     * (a double threat O cannot block both of) -> O loses next ply whatever it
     * does. Every root move should come back negative, near -(WIN_SCORE+depth).
     * X threats: (4,5)->6 and (8,9)->10; O cannot cover both. */
    unsigned int lose_soon = board_of(4, CELL_X, 5, CELL_X, 8, CELL_X, 9, CELL_X,
                                      0, CELL_O, 1, CELL_O, -1);
    probe("O loses soon (X double threat)", lose_soon, CELL_O, 6);

    return 0;
}
