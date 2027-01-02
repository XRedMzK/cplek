# All compiler stages and test executables are built by C Plek.
DEFAULT_SEED := bootstrap/seed/linux-x86_64
SEED ?= ./$(DEFAULT_SEED)
SOURCE := bootstrap/plekc.plek
.PHONY: all bootstrap verify-seed test test-native list-suites test-suite test-packages test-sort test-vector test-format test-cstr test-bfloat16 test-limits check-api update-diagnostics clean
.DELETE_ON_ERROR:

all: bootstrap

verify-seed:
ifeq ($(abspath $(SEED)),$(abspath $(DEFAULT_SEED)))
	sha256sum -c bootstrap/seed/SHA256SUMS >&2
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

build/test-native: bootstrap tests/native.plek
	PATH=/nonexistent ./plekc build tests/native.plek -o $@ >&2

build/test-packages: bootstrap tests/packages.plek
	PATH=/nonexistent ./plekc build tests/packages.plek -o $@

build/test-stack: bootstrap tests/small-stack.plek
	PATH=/nonexistent ./plekc build tests/small-stack.plek -o $@

build/test-file-limit: bootstrap tests/file-limit.plek
	PATH=/nonexistent ./plekc build tests/file-limit.plek -o $@

build/test-heap: bootstrap tests/small-heap.plek
	PATH=/nonexistent ./plekc build tests/small-heap.plek -o $@

build/api-check: bootstrap tools/api-check.plek lib/text.plek lib/decimal.plek lib/input.plek
	PATH=/nonexistent ./plekc build tools/api-check.plek -o $@

check-api: build/api-check
	@set -eu; for module in text decimal input sort vector format cstr bfloat16 io encoding utf8; do \
	    PATH=/nonexistent ./plekc api "lib/$$module.plek" > "build/$$module.api"; \
	    PATH=/nonexistent ./build/api-check "api/$$module.api" "build/$$module.api"; \
	    cmp "api/$$module.api" "build/$$module.api"; \
	done

test: test-native test-limits check-api

build/test-sort: bootstrap tests/sort_tests.plek tests/support.plek lib/sort.plek
	PATH=/nonexistent ./plekc build tests/sort_tests.plek -o $@

build/test-sort-d2: bootstrap tests/sort_tests.plek tests/support.plek lib/sort.plek
	PATH=/nonexistent ./plekc build tests/sort_tests.plek --format=json --diagnostics=D2 -o $@

test-sort: build/test-sort build/test-sort-d2
	@ulimit -s 1024 && timeout 30 env PATH=/nonexistent ./build/test-sort
	@ulimit -s 1024 && timeout 30 env PATH=/nonexistent ./build/test-sort-d2

build/test-vector: bootstrap tests/vector_reference.plek tests/support.plek tools/scalar-vector.plek lib/vector.plek lib/bfloat16.plek
	PATH=/nonexistent ./plekc build tests/vector_reference.plek -o $@

build/test-vector-d2: bootstrap tests/vector_reference.plek tests/support.plek tools/scalar-vector.plek lib/vector.plek lib/bfloat16.plek
	PATH=/nonexistent ./plekc build tests/vector_reference.plek --format=json --diagnostics=D2 -o $@

test-vector: build/test-vector build/test-vector-d2
	@ulimit -s 1024 && timeout 30 env PATH=/nonexistent ./build/test-vector
	@ulimit -s 1024 && timeout 30 env PATH=/nonexistent ./build/test-vector-d2

build/test-bfloat16: bootstrap tests/bfloat16_tests.plek tests/support.plek lib/bfloat16.plek lib/vector.plek
	PATH=/nonexistent ./plekc build tests/bfloat16_tests.plek -o $@

build/test-bfloat16-d2: bootstrap tests/bfloat16_tests.plek tests/support.plek lib/bfloat16.plek lib/vector.plek
	PATH=/nonexistent ./plekc build tests/bfloat16_tests.plek --format=json --diagnostics=D2 -o $@

test-bfloat16: build/test-bfloat16 build/test-bfloat16-d2
	@ulimit -s 1024 && timeout 30 env PATH=/nonexistent ./build/test-bfloat16
	@ulimit -s 1024 && timeout 30 env PATH=/nonexistent ./build/test-bfloat16-d2

build/test-format: bootstrap tests/format_tests.plek tests/support.plek lib/format.plek
	PATH=/nonexistent ./plekc build tests/format_tests.plek -o $@

build/test-format-d2: bootstrap tests/format_tests.plek tests/support.plek lib/format.plek
	PATH=/nonexistent ./plekc build tests/format_tests.plek --format=json --diagnostics=D2 -o $@

test-format: build/test-format build/test-format-d2
	@ulimit -s 1024 && timeout 30 env PATH=/nonexistent ./build/test-format
	@ulimit -s 1024 && timeout 30 env PATH=/nonexistent ./build/test-format-d2

build/test-cstr: bootstrap tests/cstr_tests.plek tests/support.plek lib/cstr.plek lib/encoding.plek
	PATH=/nonexistent ./plekc build tests/cstr_tests.plek -o $@

build/test-cstr-d2: bootstrap tests/cstr_tests.plek tests/support.plek lib/cstr.plek lib/encoding.plek
	PATH=/nonexistent ./plekc build tests/cstr_tests.plek --format=json --diagnostics=D2 -o $@

test-cstr: build/test-cstr build/test-cstr-d2
	@ulimit -s 1024 && timeout 30 env PATH=/nonexistent ./build/test-cstr
	@ulimit -s 1024 && timeout 30 env PATH=/nonexistent ./build/test-cstr upper
	@ulimit -s 1024 && timeout 30 env PATH=/nonexistent ./build/test-cstr-d2
	@ulimit -s 1024 && timeout 30 env PATH=/nonexistent ./build/test-cstr-d2 upper

list-suites: build/test-native
	@env PATH=/nonexistent ./build/test-native --list

test-native: test-packages test-sort test-vector test-format test-cstr test-bfloat16

test-suite test-native: build/test-native build/api-check
	@set -eu; work=$$(mktemp -d build/native.XXXXXXXX); \
	trap 'rm -rf -- "$$work"' EXIT; \
	cp -R plekc build/stage[123] build/api-check bootstrap tests/programs examples docs lib api tools "$$work/"; \
	(cd "$$work" && timeout 120 env PATH=/nonexistent ../test-native $(if $(filter test-suite,$@),--suite "$${SUITE:-}"))

test-packages: build/test-packages
	@set -eu; work=$$(mktemp -d build/packages.XXXXXXXX); \
	trap 'rm -rf -- "$$work"' EXIT; \
	cp -R plekc packages "$$work/"; \
	(cd "$$work" && timeout 60 env PATH=/nonexistent ../test-packages $${CPLEK_PACKAGE:+"$$CPLEK_PACKAGE"})

test-limits: build/test-stack build/test-heap build/test-file-limit
	@set -eu; work=$$(mktemp -d build/stack.XXXXXXXX); \
	trap 'rm -rf -- "$$work"' EXIT; \
	cp build/stage3 "$$work/"; \
	(cd "$$work" && ulimit -s 1024 && timeout 30 env PATH=/nonexistent ../test-stack); \
	report=$$(cd "$$work" && trap '' XFSZ && ulimit -f 1 && timeout 30 env PATH=/nonexistent ../test-file-limit 2>&1) || \
	    { printf '%s\n' "$$report" >&2; exit 1; }; \
	printf '%s\n' "$$report"
	@ulimit -v 32768 && timeout 30 env PATH=/nonexistent ./build/test-heap

update-diagnostics: bootstrap tests/update.plek
	PATH=/nonexistent ./plekc build tests/update.plek -o build/fixtures
	@set -eu; work=$$(mktemp -d build/reports.XXXXXXXX); \
	trap 'rm -rf -- "$$work"' EXIT; \
	cp -R plekc examples docs "$$work/"; \
	(cd "$$work" && timeout 30 env PATH=/nonexistent ../fixtures); \
	cp "$$work"/docs/diagnostics/examples/*.json docs/diagnostics/examples/

clean:
	$(RM) plekc plekc.tmp build/plekc-native build/stage[0123] build/stage[0123].tmp
	$(RM) build/test-native build/test-packages
	$(RM) build/test-stack
	$(RM) build/test-heap build/test-file-limit
	$(RM) build/fixtures
	$(RM) build/test-sort build/test-sort-d2
	$(RM) build/test-vector build/test-vector-d2
	$(RM) build/test-bfloat16 build/test-bfloat16-d2
	$(RM) build/test-format build/test-format-d2
	$(RM) build/test-cstr build/test-cstr-d2
	$(RM) build/api-check build/text.api build/decimal.api build/input.api build/sort.api build/vector.api build/format.api build/cstr.api build/bfloat16.api build/io.api build/encoding.api build/utf8.api
