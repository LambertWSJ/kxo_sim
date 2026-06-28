# Userspace sim for kxo kernel algorithm sources.
# Compiles sources from KXO_PATH directly — no copies here.
# Requires LKL for kernel headers (tools/include); LKL itself need not be built.
#
#   make                         build every experiment
#   make V=1                     show full compiler commands
#   make bench / make run        build one / build + run bench
#   make RL=1 ...                include RL in the build
#   make TSAN=1 / ASAN=1 / DEBUG=1   sanitizer / debug builds
#   make LKL_PATH=/path/to/lkl   set LKL source tree
#   make KXO_PATH=/path/to/kxo   set kxo kernel module tree

LKL_PATH ?= $(HOME)/develop/lkl
KXO_PATH ?= ../kxo_2025
KSRC := $(KXO_PATH)/src
KINC := $(KXO_PATH)/include
BUILD := build

# Order: our gap stubs (stub/) and kshim (.) first, then LKL's tools headers,
# then the kxo headers. stub/linux and tools/include/linux are disjoint sets.
# -DMCTS_TLS=__thread: give each bench thread its own rollout PRNG (mcts_obj).
# Expands to nothing in the real kernel build, so the source stays kernel-clean.
CFLAGS :=
CFLAGS += -O2 -Wall -std=gnu11 -pthread -DMCTS_TLS=__thread
# -DMCTS_MEASURE: export mcts_peak_nodes (per-search tree size) to size the arena.
CFLAGS += -DMCTS_MEASURE
# PW_FACTOR sweep: make PW=3 overrides the progressive-widening factor.
ifdef PW
CFLAGS += -DPW_FACTOR=$(PW)
endif
CFLAGS += -I. -Istub
CFLAGS += -I$(LKL_PATH)/tools/include -I$(LKL_PATH)/tools/arch/x86/include
CFLAGS += -I$(KINC)
CFLAGS += -include kshim.h

LDLIBS := -lm -pthread

# kxo algorithm objects shared by every experiment.
ALGO_OBJ :=
ALGO_OBJ += $(BUILD)/mcts.o
ALGO_OBJ += $(BUILD)/game.o
ALGO_OBJ += $(BUILD)/xoroshiro.o
ALGO_OBJ += $(BUILD)/negamax.o
ALGO_OBJ += $(BUILD)/tt.o

# RL=1 pulls reinforcement_learning.c + its hash-table state store into the sim
# and defines SIM_HAS_RL so play_rl / init_rl_agent are wired up.
ifeq ($(RL),1)
CFLAGS += -DSIM_HAS_RL
ALGO_OBJ += $(BUILD)/reinforcement_learning.o
ALGO_OBJ += $(BUILD)/rl_find_state_ht.o
endif

# Common objects every experiment links: game_runner + libc allocator shim +
# brute-force minimax oracle (harmless to non-verify experiments; linker drops it).
COMMON_OBJ :=
COMMON_OBJ += $(BUILD)/game_runner.o
COMMON_OBJ += $(BUILD)/wrap.o
COMMON_OBJ += $(BUILD)/minimax_ref.o

# Sanitizers are opt-in (each slows the run a lot) and mutually exclusive.
#   make TSAN=1   ThreadSanitizer: races in the lock-free tt.c / thread-local PRNG
#   make ASAN=1   Address+UB Sanitizer: stack-buffer / use-after-free / UB
# For Valgrind/memcheck build plain (no sanitizer, -g) and run under valgrind.
ifeq ($(TSAN),1)
CFLAGS += -fsanitize=thread -g
LDLIBS += -fsanitize=thread
endif
ifeq ($(ASAN),1)
CFLAGS += -fsanitize=address,undefined -fno-omit-frame-pointer -g
LDLIBS += -fsanitize=address,undefined
endif
ifeq ($(DEBUG),1)
CFLAGS += -g -O1
endif

# One program per experiment. Add new experiments here. RL-only experiments are
# added only when built with RL=1 (they need play_rl / the RL state store).
# score_probe is built by its own rule below (it #includes negamax.c), so it is
# kept out of EXPERIMENTS to avoid the generic link rule pulling in negamax.o.
EXPERIMENTS := bench defense_test peak_nodes negamax_verify mcts_verify
ifeq ($(RL),1)
EXPERIMENTS += rl_smoke
endif
BIN := $(addprefix $(BUILD)/,$(EXPERIMENTS)) $(BUILD)/score_probe
LIB_OBJ := $(ALGO_OBJ) $(COMMON_OBJ)

# --- quiet, kbuild-style output: "CC foo.o" / "LD foo"; V=1 shows commands -----
ifeq ($(V),1)
Q :=
else
Q := @
endif

# --- flags stamp: rebuild everything when CFLAGS change so objects from a
#     different setting (RL / sanitizer / PW) are never silently reused. --------
FLAGS_STAMP := $(BUILD)/.flags
CUR_FLAGS := $(CFLAGS) $(LDLIBS)
$(shell mkdir -p $(BUILD); \
        printf '%s' '$(CUR_FLAGS)' | cmp -s - $(FLAGS_STAMP) 2>/dev/null || \
        printf '%s' '$(CUR_FLAGS)' > $(FLAGS_STAMP))

all: $(BIN)

# Compile any source to build/NAME.o.
# Two pattern rules because ALGO_SRC lives in another directory.
$(BUILD)/%.o: %.c $(FLAGS_STAMP) | $(BUILD)
	@echo "  CC      $@"
	$(Q)$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/%.o: $(KSRC)/%.c $(FLAGS_STAMP) | $(BUILD)
	@echo "  CC      $@"
	$(Q)$(CC) $(CFLAGS) -c -o $@ $<

# Link each experiment: its own main object + the shared lib objects.
$(addprefix $(BUILD)/,$(EXPERIMENTS)): $(BUILD)/%: $(BUILD)/%.o $(LIB_OBJ)
	@echo "  LD      $@"
	$(Q)$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

# score_probe #includes negamax.c to reach the file-static negamax(), so it must
# NOT also link build/negamax.o (that would define negamax twice). Override the
# generic rule above with a negamax-free object list.
$(BUILD)/score_probe: $(BUILD)/score_probe.o $(filter-out $(BUILD)/negamax.o,$(LIB_OBJ))
	@echo "  LD      $@"
	$(Q)$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

# Convenience targets: build a single experiment by short name.
$(EXPERIMENTS) score_probe: %: $(BUILD)/%

$(BUILD):
	$(Q)mkdir -p $(BUILD)

run: $(BUILD)/bench
	$(BUILD)/bench

clean:
	$(Q)$(RM) -r $(BUILD)

.PHONY: all run clean
