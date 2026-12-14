CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2

.PHONY: test clean
test: capability-test
	./capability-test

capability-test: capability.c tests/test_capability.c capability.h
	$(CC) $(CFLAGS) -I. capability.c tests/test_capability.c -o $@

clean:
	rm -f capability-test
