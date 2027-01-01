CC = clang
CFLAGS ?= -O2 -g
WARN = -Wall -Wextra -Wshadow -Wstrict-prototypes -Wformat=2
SOURCES = src/main.c src/common.c src/lexer.c src/parser.c src/check.c src/contracts.c src/emit.c src/native.c
HEADERS = src/plekc.h src/runtime.h lib/standard.plek lib/st-numeric.plek

.PHONY: all test test-native test-full update-diagnostics bootstrap clean
all: plekc

plekc: $(SOURCES) $(HEADERS)
	$(CC) -std=c23 -D_POSIX_C_SOURCE=200809L $(WARN) $(CFLAGS) $(SOURCES) $(LDFLAGS) -o $@

test: test-native test-full

build/test-stack: bootstrap tests/support.plek tests/small-stack.plek
	cat tests/support.plek tests/small-stack.plek > $@.plek
	PATH=/nonexistent ./build/plekc-native < $@.plek > $@.tmp
	chmod +x $@.tmp
	mv $@.tmp $@

FULL_SUITE = tests/support.plek tests/rejections.plek tests/json.plek tests/schema.plek tests/compiler.plek \
             tests/arithmetic.plek tests/contracts.plek tests/backend.plek tests/diagnostics.plek

test-full: build/test-stack
test-full update-diagnostics: plekc bootstrap
	cat $(FULL_SUITE) $(if $(filter test-full,$@),tests/all.plek,tests/update.plek) > build/$@.plek
	PATH=/nonexistent ./build/plekc-native < build/$@.plek > build/$@.tmp
	chmod +x build/$@.tmp
	mv build/$@.tmp build/$@
	@set -eu; work=$$(mktemp -d build/full.XXXXXXXX); \
	trap 'rm -rf -- "$$work"' EXIT; \
	cp -R docs examples tests/programs "$$work/"; \
	cp plekc "$$work/plekc"; \
	(cd "$$work" && timeout 180 ../$@); \
	if [ "$@" = update-diagnostics ]; then \
	    cp "$$work"/docs/diagnostics/examples/*.json docs/diagnostics/examples/; \
	else \
	    (cd "$$work" && ulimit -s 1024 && timeout 15 env PATH=/nonexistent ../test-stack); \
	fi

# Concatenate test helpers and the selected entry point. Assertions and
# subprocess management run in the compiled C Plek executable.
test-native: build/test-stack
	cat tests/support.plek tests/json.plek tests/schema.plek tests/rejections.plek tests/native.plek > build/test-native.plek
	PATH=/nonexistent ./build/plekc-native < build/test-native.plek > build/test-native.tmp
	chmod +x build/test-native.tmp
	mv build/test-native.tmp build/test-native
	@set -eu; work=$$(mktemp -d build/native.XXXXXXXX); \
	trap 'rm -rf -- "$$work"' EXIT; \
	cp -R build/stage[123] bootstrap tests/programs examples docs "$$work/"; \
	(cd "$$work" && timeout 90 env PATH=/nonexistent ../test-native); \
	(cd "$$work" && ulimit -s 1024 && timeout 15 env PATH=/nonexistent ../test-stack)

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
	# A previous release may emit different machine code. Rebuild once
	# with the new emitter before comparing all three stages.
	PATH=/nonexistent "$(SEED)" < $(BOOT_SOURCE) > build/stage0.tmp
	chmod +x build/stage0.tmp
	mv build/stage0.tmp build/stage0
	PATH=/nonexistent ./build/stage0 < $(BOOT_SOURCE) > build/stage1.tmp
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
	$(RM) build/test-stack build/test-stack.plek build/test-stack.tmp
	$(RM) build/test-full build/test-full.plek build/test-full.tmp
	$(RM) build/update-diagnostics build/update-diagnostics.plek build/update-diagnostics.tmp
	$(RM) plekc build/test-native build/test-native.plek build/test-native.tmp
	$(RM) build/stage[0123] build/stage[0123].tmp build/plekc-native
