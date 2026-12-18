CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2

.PHONY: test clean
test: capability-test raex-test
	./capability-test
	./raex-test

capability-test: capability.c tests/test_capability.c capability.h
	$(CC) $(CFLAGS) -I. capability.c tests/test_capability.c -o $@

raex-test: capability.c raex.c tests/test_raex.c capability.h raex.h
	$(CC) $(CFLAGS) -I. capability.c raex.c tests/test_raex.c -o $@

clean:
	rm -f capability-test raex-test
