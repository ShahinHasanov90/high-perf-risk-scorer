# Makefile -- Convenience wrapper for CMake build system.
#
# Targets:
#   make build   - Release build
#   make debug   - Debug build (with sanitizers)
#   make test    - Build and run all tests
#   make bench   - Generate test data and run benchmark (median of BENCH_RUNS)
#   make clean   - Remove all build artifacts
#   make help    - Show available targets

.PHONY: build debug test bench clean help

BUILD_DIR     := build
DEBUG_DIR     := build-debug
BENCH_ROWS    := 100000 1000000 5000000
BENCH_RUNS    := 5

build:
	@echo "==> Building release..."
	@mkdir -p $(BUILD_DIR)
	@cd $(BUILD_DIR) && cmake -DCMAKE_BUILD_TYPE=Release .. && make -j$$(nproc 2>/dev/null || sysctl -n hw.ncpu)
	@echo "==> Build complete: $(BUILD_DIR)/risk_scorer"

debug:
	@echo "==> Building debug (with sanitizers)..."
	@mkdir -p $(DEBUG_DIR)
	@cd $(DEBUG_DIR) && cmake -DCMAKE_BUILD_TYPE=Debug .. && make -j$$(nproc 2>/dev/null || sysctl -n hw.ncpu)
	@echo "==> Debug build complete: $(DEBUG_DIR)/risk_scorer"

test: build
	@echo "==> Running tests..."
	@$(BUILD_DIR)/test_runner
	@echo "==> Tests complete."

bench: build
	@echo "==> Running benchmark (rows: $(BENCH_ROWS); runs: $(BENCH_RUNS))..."
	@python3 bench/run_bench.py --binary $(BUILD_DIR)/risk_scorer --rows $(BENCH_ROWS) --runs $(BENCH_RUNS)
	@echo "==> Benchmark complete."

clean:
	@echo "==> Cleaning build artifacts..."
	@rm -rf $(BUILD_DIR) $(DEBUG_DIR)
	@rm -f bench/*.csv
	@echo "==> Clean complete."

help:
	@echo "Available targets:"
	@echo "  make build   - Release build (optimized)"
	@echo "  make debug   - Debug build (with AddressSanitizer)"
	@echo "  make test    - Build and run unit tests"
	@echo "  make bench   - Generate data and run benchmark"
	@echo "  make clean   - Remove build artifacts"
	@echo "  make help    - Show this message"
