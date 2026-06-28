# kxo_sim — Userspace Harness for kxo Kernel Algorithms

`kxo_sim` compiles the real kxo kernel algorithm sources (negamax, MCTS, RL,
transposition table) directly from the kxo tree (`KXO_PATH`) so you can
benchmark and verify them from the command line — no kernel module load, no
`dmesg`, no algorithm copies.

> Why bother? Kernel modules are hard to debug: no sanitizers, no gdb, only
> `pr_info` + `dmesg`, with N_GAMES games running concurrently on a workqueue.
> Bringing the same sources into userspace lets you run ThreadSanitizer on the
> lock-free transposition table, use a brute-force minimax oracle to verify move
> correctness, and reproduce multi-game concurrency with pthreads — all
> deterministic and single-step debuggable.

---

## Experiments

Each experiment is a small standalone program. To add one: drop `foo.c` here
and add it to `EXPERIMENTS` in the Makefile.

| Experiment | What it does | Usage |
| :--- | :--- | :--- |
| **`bench`** | Sweeps `mcts_iterations`, reports MCTS vs negamax win rate, think time, and peak tree size. Uses pthreads to reproduce the kernel's concurrent N_GAMES scenario. | `./bench [games_per_iter] [seed] [threads]` |
| **`defense_test`** | Presents MCTS with a board where the opponent wins in one move; checks that it plays the unique blocking move. Isolates defensive correctness from first-player advantage. | `./defense_test` |
| **`peak_nodes`** | Measures peak live-node count of a single `mcts()` call to size the node arena. Single-threaded for an exact peak. | `./peak_nodes [games_per_iter] [seeds]` |
| **`negamax_verify`** | Compares the optimized negamax against a **brute-force minimax oracle** (`minimax_ref`): for many random positions, negamax must pick a game-theoretically optimal move. | `./negamax_verify [positions] [seed]` |
| **`mcts_verify`** | Like `negamax_verify` but for MCTS. Tested only on positions where the optimal-move set is small (so a wrong pick is a clear mistake). Allows a small failure budget — this is a stochastic estimator. | `./mcts_verify [positions] [iters] [seed]` |
| **`score_probe`** | Traces how terminal scores `+/-(WIN_SCORE + depth)` propagate up the negamax tree, confirming the sign/magnitude claims in the negamax source. `#include`s `negamax.c` directly to call its file-static `negamax()`. | `./score_probe` |
| **`rl_smoke`** | RL smoke test (requires `RL=1`). Checks that `play_rl` returns legal moves and runs a batch of RL vs negamax games to exercise the real `find_rl_state` / `update_state_value` / LRU paths. | `./rl_smoke [games]` |

> All AIs share the interface `int play(unsigned int table, char player)`, so
> any two agents can be paired against each other.

---

## Prerequisites

**LKL (Linux Kernel Library)** kernel headers (`tools/include`) are used to
compile the kernel sources without modification. You only need the source tree —
**LKL itself does not need to be built**.

Clone LKL anywhere you like:

```sh
git clone https://github.com/lkl/linux /path/of/your/choice
```

Then pass `LKL_PATH` at build time (see below).

---

## Path Configuration

Two variables control what gets compiled:

| Variable  | Meaning |
| :---  | :--- |
| `LKL_PATH`  | LKL source tree (kernel headers) |
| `KXO_PATH`  | kxo kernel module tree (`src/` and `include/`) |

Override either at build time:

```sh
make LKL_PATH=/path/to/lkl
make LKL_PATH=/path/to/lkl KXO_PATH=/path/to/kxo
```

Verify the headers are in place before building:

```sh
ls $LKL_PATH/tools/include/linux/hash.h   # must exist
```

Header search order: local `stub/` and `kshim.h` first, then
`$LKL_PATH/tools/include`, then `$KXO_PATH/include`. `kshim.h` is force-included
via `-include` to supply the few things LKL headers lack (`pr_*`,
`module_param`, …), keeping the kernel sources unmodified.

---

## Building and Running

```sh
make                  # build all experiments (RL excluded by default)
make bench            # build a single experiment
make run              # build and run bench
make V=1              # show full compiler commands (default: kbuild-style "CC foo.o")
make clean            # remove all build artifacts
./build/bench         # run (see the table above for per-experiment arguments)
```

### RL

RL is not compiled in by default. Add `RL=1` to pull in
`reinforcement_learning.c` and the hash-table state store
(`rl_find_state_ht.c`), and to define `SIM_HAS_RL` so `play_rl` /
`init_rl_agent` are wired up:

```sh
make RL=1 rl_smoke
./build/rl_smoke 100
```

> Only the hash-table state store (`rl_find_state_ht.c`) is covered by the sim.
> The red-black tree variant (`rl_find_state_rb.c`) is not.

### Sanitizer / Debug Builds

These are mutually exclusive and slow; use them selectively:

```sh
make TSAN=1 bench    # ThreadSanitizer: races in lock-free tt.c / thread-local PRNG
make ASAN=1 bench    # AddressSanitizer + UBSan: buffer overflows, UB
make DEBUG=1 bench   # -g -O1 for gdb
```

For Valgrind/memcheck, use a plain build (no sanitizer flags) and run under
`valgrind`.

### Other Tuning Flags

```sh
make PW=3 bench      # override MCTS progressive-widening factor (PW_FACTOR)
```

Build settings (RL / sanitizers / PW) are baked into `.o` files. The Makefile
tracks them via a `.flags` stamp and triggers a full rebuild when they change,
so switching settings never silently mixes incompatible objects.

---

## Directory Layout

```
kxo_sim/
├── Makefile            # build rules (EXPERIMENTS list, path vars, flags)
├── game_runner.c / .h  # shared match driver (play_game / sim_init_all)
├── kshim.h             # thin shim: pr_* / module_param / … (-include injected)
├── wrap.c              # libc-backed kmalloc/kfree shim
├── minimax_ref.c / .h  # brute-force minimax oracle for *_verify experiments
├── stub/linux/*.h      # stubs for kernel headers not covered by LKL tools/include
├── bench.c             # ┐
├── defense_test.c      # │
├── peak_nodes.c        # │ per-experiment main (see table above)
├── negamax_verify.c    # │
├── mcts_verify.c       # │
├── score_probe.c       # │
└── rl_smoke.c          # ┘ (compiled only with RL=1)
```

The algorithm sources being tested live in `$KXO_PATH/src` (`mcts.c`,
`negamax.c`, `tt.c`, `game.c`, `xoroshiro.c`, and the RL files). The Makefile
compiles them from there directly — nothing is copied into this directory.
