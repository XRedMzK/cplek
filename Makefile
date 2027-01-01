CC = clang
CFLAGS ?= -O2 -g
WARN = -Wall -Wextra -Wshadow -Wstrict-prototypes -Wformat=2
SOURCES = src/main.c src/common.c src/lexer.c src/parser.c src/check.c src/contracts.c src/emit.c src/native.c
HEADERS = src/plekc.h src/runtime.h lib/standard.plek lib/st-numeric.plek

.PHONY: all test clean
all: plekc

plekc: $(SOURCES) $(HEADERS)
	$(CC) -std=c23 -D_POSIX_C_SOURCE=200809L $(WARN) $(CFLAGS) $(SOURCES) $(LDFLAGS) -o $@

test: plekc
	python3 -m unittest discover -s tests -v

clean:
	$(RM) plekc
