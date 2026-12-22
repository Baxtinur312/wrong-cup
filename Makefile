CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -pedantic -O2 -Iinclude
LDFLAGS ?= -lm

CORE_SRCS = src/cup_world.c src/decision.c src/scenarios.c
BIN = wrong-cup-sim
TEST_BIN = test_decision

.PHONY: all test sanitize clean

all: $(BIN)

$(BIN): $(CORE_SRCS) src/main.c include/cup_world.h include/decision.h
	$(CC) $(CFLAGS) $(CORE_SRCS) src/main.c -o $(BIN) $(LDFLAGS)

$(TEST_BIN): $(CORE_SRCS) tests/test_decision.c include/cup_world.h include/decision.h
	$(CC) $(CFLAGS) $(CORE_SRCS) tests/test_decision.c -o $(TEST_BIN) $(LDFLAGS)

test: $(TEST_BIN)
	./$(TEST_BIN)

sanitize:
	$(CC) -std=c11 -Wall -Wextra -Werror -pedantic -g -O1 -fsanitize=address,undefined -Iinclude \
		$(CORE_SRCS) tests/test_decision.c -o $(TEST_BIN)_san $(LDFLAGS)
	./$(TEST_BIN)_san
	rm -f $(TEST_BIN)_san

clean:
	rm -f $(BIN) $(TEST_BIN) $(TEST_BIN)_san
