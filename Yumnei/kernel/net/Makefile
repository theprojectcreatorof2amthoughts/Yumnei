CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2

.PHONY: test clean
test: net-parser-test
	./net-parser-test

net-parser-test: ethernet.c tests/test_ethernet.c net.h
	$(CC) $(CFLAGS) -I. ethernet.c tests/test_ethernet.c -o $@

clean:
	rm -f net-parser-test
