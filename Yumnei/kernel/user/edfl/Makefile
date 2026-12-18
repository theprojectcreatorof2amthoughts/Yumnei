CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2

.PHONY: all test clean
all: test

test: edfl-test
	./edfl-test

edfl-test: edfl.c app.c tests/test_edfl.c edfl.h app.h
	$(CC) $(CFLAGS) -I. edfl.c app.c tests/test_edfl.c -o $@

clean:
	rm -f edfl-test
