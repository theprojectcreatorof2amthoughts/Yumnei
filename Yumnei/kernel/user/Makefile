CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2

.PHONY: test clean
test: yex-test elf-format-test
	./yex-test
	./elf-format-test

yex-test: yex.c tests/test_yex.c yex.h
	$(CC) $(CFLAGS) -I. yex.c tests/test_yex.c -o $@

elf-format-test: elf_format.c tests/test_elf_format.c elf_format.h
	$(CC) $(CFLAGS) -I. elf_format.c tests/test_elf_format.c -o $@

clean:
	rm -f yex-test elf-format-test
