CC = gcc
FLAGS = -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Wpedantic -Werror -Iinclude
LIBS = -lcrypto -lncurses -lm
SRC = $(wildcard src/*.c)
BIN = build/nexus
CFLAGS = -O2
all: $(BIN)
$(BIN): $(SRC) include/ev.h Makefile
	mkdir -p build
	$(CC) $(FLAGS) $(CFLAGS) $(SRC) -o $@ $(LIBS)
run: all
	./run.sh
test: all
	bash tests/test.sh $(BIN)
debug:
	$(MAKE) BIN=build/debug CFLAGS="-Og -g" all
sanitize:
	$(MAKE) BIN=build/sanitize CFLAGS="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie" test
clean:
	rm -rf build
.PHONY: all run test debug sanitize clean
test: $(dir $(BIN))unit-$(notdir $(BIN))
$(dir $(BIN))unit-$(notdir $(BIN)): tests/unit.c src/controller.c src/logger.c src/adas.c src/scenario.c include/ev.h
	mkdir -p build
	$(CC) $(FLAGS) $(CFLAGS) $(filter %.c,$^) -o $@ -lm
