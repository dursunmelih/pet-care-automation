# C99 port of the petcare control core.
#
#   make test    build and run the host tests (exit code != 0 on failure)
#   make sim     build the host simulator: build/petcare_sim simulate --hours 24
#   make cxx-check  check that the public headers compile as C++ (Arduino)
#   make clean   remove the build folder
#
# Works with gcc + GNU make on Linux and with MinGW gcc on Windows
# (Git Bash: mingw32-make or make).

ifeq ($(origin CC),default)
CC = gcc
endif

ifeq ($(OS),Windows_NT)
EXE := .exe
else
EXE :=
endif

BUILD := build

# Strict C99. -ffp-contract=off keeps float results identical to the Python
# reference (no fused multiply-add), which the parity check relies on.
STD_FLAGS  := -std=c99 -pedantic -ffp-contract=off
WARN_FLAGS := -Wall -Wextra -Werror
CFLAGS     ?= -O2 -g
# __USE_MINGW_ANSI_STDIO: standard printf rounding on MinGW (no effect elsewhere).
ALL_CFLAGS  = $(STD_FLAGS) $(WARN_FLAGS) $(CFLAGS) -D__USE_MINGW_ANSI_STDIO=1 \
              -Iinclude -MMD -MP
LDLIBS     := -lm

CORE_SRC  := $(wildcard src/*.c)
SIM_SRC   := $(filter-out sim/main.c,$(wildcard sim/*.c))
TEST_SRC  := $(wildcard test/*.c)
UNITY_SRC := test/vendor/unity/unity.c

CORE_OBJ  := $(CORE_SRC:%.c=$(BUILD)/%.o)
SIM_OBJ   := $(SIM_SRC:%.c=$(BUILD)/%.o)
TEST_OBJ  := $(TEST_SRC:%.c=$(BUILD)/%.o)
UNITY_OBJ := $(UNITY_SRC:%.c=$(BUILD)/%.o)

TEST_BIN  := $(BUILD)/petcare_tests$(EXE)
SIM_BIN   := $(BUILD)/petcare_sim$(EXE)

.PHONY: all test sim cxx-check clean

all: $(TEST_BIN) $(SIM_BIN)

sim: $(SIM_BIN)

test: $(TEST_BIN)
	@mkdir -p $(BUILD)/test-tmp
	./$(TEST_BIN) $(BUILD)/test-tmp

$(TEST_BIN): $(TEST_OBJ) $(UNITY_OBJ) $(SIM_OBJ) $(CORE_OBJ)
	$(CC) $(ALL_CFLAGS) -o $@ $^ $(LDLIBS)

$(SIM_BIN): $(BUILD)/sim/main.o $(SIM_OBJ) $(CORE_OBJ)
	$(CC) $(ALL_CFLAGS) -o $@ $^ $(LDLIBS)

# The core (src/) only sees include/. The simulator and the tests are host
# code and may also use the profile, the simulator and internal headers.
$(BUILD)/sim/%.o: ALL_CFLAGS += -Iprofiles
$(BUILD)/test/%.o: ALL_CFLAGS += -Isrc -Isim -Iprofiles -Itest -Itest/vendor/unity -DUNITY_INCLUDE_DOUBLE

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(ALL_CFLAGS) -c -o $@ $<

ifeq ($(origin CXX),default)
CXX = g++
endif

cxx-check:
	$(CXX) -std=c++11 -pedantic -Wall -Wextra -Werror -Iinclude -fsyntax-only test/cxx_headers_check.cpp

clean:
	rm -rf $(BUILD)

-include $(wildcard $(BUILD)/*/*.d $(BUILD)/*/*/*.d $(BUILD)/*/*/*/*.d)
