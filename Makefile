# All compiler stages and test executables are built by C Plek.
DEFAULT_SEED := bootstrap/seed/linux-x86_64
SEED ?= ./$(DEFAULT_SEED)
SOURCE := bootstrap/plekc.plek
NATIVE_TESTS := tests/support.plek tests/json.plek tests/schema.plek \
                tests/rejections.plek tests/diagnostics.plek tests/driver.plek tests/native.plek
.PHONY: all bootstrap verify-seed test test-native test-limits update-diagnostics clean
.DELETE_ON_ERROR:

all: bootstrap

verify-seed:
ifeq ($(abspath $(SEED)),$(abspath $(DEFAULT_SEED)))
	sha256sum -c bootstrap/seed/SHA256SUMS
endif
	@test -x "$(SEED)" || { echo "Missing executable seed: $(SEED)" >&2; exit 1; }

# The pinned seed can emit different code. The resulting stage 0 knows
# the current emitter, so every subsequent build must be byte-identical.
bootstrap: verify-seed $(SOURCE)
	mkdir -p build
	@set -eu; compiler="$(SEED)"; \
	for stage in 0 1 2 3; do \
	    target="build/stage$$stage"; \
	    PATH=/nonexistent "$$compiler" < $(SOURCE) > "$$target.tmp"; \
	    chmod +x "$$target.tmp"; \
	    mv "$$target.tmp" "$$target"; \
	    compiler="./$$target"; \
	done
	cmp build/stage1 build/stage2
	cmp build/stage2 build/stage3
	cp build/stage3 build/plekc-native
	cp build/stage3 plekc.tmp
	mv plekc.tmp plekc

build/test-native: bootstrap $(NATIVE_TESTS)
	cat $(NATIVE_TESTS) > $@.plek
	PATH=/nonexistent ./plekc < $@.plek > $@.tmp
	chmod +x $@.tmp
	mv $@.tmp $@

build/test-stack: bootstrap tests/support.plek tests/small-stack.plek
	cat tests/support.plek tests/small-stack.plek > $@.plek
	PATH=/nonexistent ./plekc < $@.plek > $@.tmp
	chmod +x $@.tmp
	mv $@.tmp $@

test: test-native test-limits

test-native: build/test-native
	@set -eu; work=$$(mktemp -d build/native.XXXXXXXX); \
	trap 'rm -rf -- "$$work"' EXIT; \
	cp -R plekc build/stage[123] bootstrap tests/programs examples docs "$$work/"; \
	(cd "$$work" && timeout 120 env PATH=/nonexistent ../test-native)

test-limits: build/test-stack
	@set -eu; work=$$(mktemp -d build/stack.XXXXXXXX); \
	trap 'rm -rf -- "$$work"' EXIT; \
	cp build/stage3 "$$work/"; \
	(cd "$$work" && ulimit -s 1024 && timeout 30 env PATH=/nonexistent ../test-stack)

update-diagnostics: bootstrap
	cat tests/support.plek tests/json.plek tests/schema.plek tests/diagnostics.plek tests/update.plek > build/fixtures.plek
	PATH=/nonexistent ./plekc < build/fixtures.plek > build/fixtures.tmp
	chmod +x build/fixtures.tmp
	mv build/fixtures.tmp build/fixtures
	@set -eu; work=$$(mktemp -d build/reports.XXXXXXXX); \
	trap 'rm -rf -- "$$work"' EXIT; \
	cp -R plekc examples docs "$$work/"; \
	(cd "$$work" && timeout 30 env PATH=/nonexistent ../fixtures); \
	cp "$$work"/docs/diagnostics/examples/*.json docs/diagnostics/examples/

clean:
	$(RM) plekc plekc.tmp build/plekc-native build/stage[0123] build/stage[0123].tmp
	$(RM) build/test-native build/test-native.plek build/test-native.tmp
	$(RM) build/test-stack build/test-stack.plek build/test-stack.tmp
	$(RM) build/fixtures build/fixtures.plek build/fixtures.tmp
