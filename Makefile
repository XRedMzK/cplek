CC = clang
CFLAGS ?= -O2 -g
WARN = -Wall -Wextra -Wshadow -Wstrict-prototypes -Wformat=2
SOURCES = src/main.c src/common.c src/lexer.c src/parser.c src/check.c src/contracts.c src/emit.c src/native.c
HEADERS = src/plekc.h src/runtime.h lib/standard.plek lib/st-numeric.plek

.PHONY: all test bootstrap clean
all: plekc

plekc: $(SOURCES) $(HEADERS)
	$(CC) -std=c23 -D_POSIX_C_SOURCE=200809L $(WARN) $(CFLAGS) $(SOURCES) $(LDFLAGS) -o $@

test: plekc
	python3 -m unittest discover -s tests -v

# Pass SEED=./plekc-native to rebuild from the standalone compiler alone.
BOOT_SOURCE = bootstrap/plekc.plek
ifeq ($(strip $(SEED)),)
bootstrap: plekc
endif
bootstrap: $(BOOT_SOURCE)
	mkdir -p build
ifeq ($(strip $(SEED)),)
	PATH=/nonexistent ./plekc build $(BOOT_SOURCE) --backend=native -o build/stage1
else
	PATH=/nonexistent "$(SEED)" < $(BOOT_SOURCE) > build/stage1.tmp
	chmod +x build/stage1.tmp
	mv build/stage1.tmp build/stage1
endif
	PATH=/nonexistent ./build/stage1 < $(BOOT_SOURCE) > build/stage2.tmp
	chmod +x build/stage2.tmp
	mv build/stage2.tmp build/stage2
	PATH=/nonexistent ./build/stage2 < $(BOOT_SOURCE) > build/stage3.tmp
	chmod +x build/stage3.tmp
	mv build/stage3.tmp build/stage3
	cmp build/stage2 build/stage3
	cp build/stage3 build/plekc-native

clean:
	$(RM) plekc build/stage[123] build/stage[123].tmp build/plekc-native
