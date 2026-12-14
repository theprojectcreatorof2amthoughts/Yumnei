CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2

.PHONY: test clean
test: yex-test
	./yex-test

yex-test: yex.c tests/test_yex.c yex.h
	$(CC) $(CFLAGS) -I. yex.c tests/test_yex.c -o $@

clean:
	rm -f yex-test
