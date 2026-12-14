CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2

.PHONY: test clean
test: ext2-test
	./ext2-test

ext2-test: ext2.c tests/test_ext2.c ext2.h
	$(CC) $(CFLAGS) -I. ext2.c tests/test_ext2.c -o $@

clean:
	rm -f ext2-test
