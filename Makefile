# Industrial Memory Allocator - Makefile

CC = gcc
CFLAGS = -Wall -Wextra -O2 -g -Iinclude -D_DARWIN_C_SOURCE
LDFLAGS = -lpthread -lm

# Directories
SRC_DIR = src
INC_DIR = include
BENCH_DIR = benchmarks
BUILD_DIR = build
BIN_DIR = bin

# Files
ALLOCATOR_SRC = $(SRC_DIR)/allocator.c
ALLOCATOR_OBJ = $(BUILD_DIR)/allocator.o
BENCH_SRC = $(BENCH_DIR)/benchmark.c
BENCH_V2_SRC = $(BENCH_DIR)/benchmark_v2.c
BENCH_FINAL_SRC = $(BENCH_DIR)/benchmark_final.c
BENCH_BIN = $(BIN_DIR)/benchmark
BENCH_FINAL_BIN = $(BIN_DIR)/benchmark_final
BENCH_OUTPUT = benchmark_output.txt
BENCH_CHARTS_DIR = benchmark_charts

# Targets
.PHONY: all clean benchmark bench-visualize benchmark-full tests docs

all: $(BUILD_DIR)/liballocator.a

$(BUILD_DIR)/liballocator.a: $(ALLOCATOR_OBJ)
	ar rcs $@ $^
	@echo "Built: $@"

$(ALLOCATOR_OBJ): $(ALLOCATOR_SRC) $(INC_DIR)/allocator.h
	$(CC) $(CFLAGS) -c $< -o $@

$(BENCH_FINAL_BIN): $(ALLOCATOR_OBJ) $(BENCH_FINAL_SRC)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $(BENCH_FINAL_SRC) $(ALLOCATOR_OBJ) -o $@ $(LDFLAGS)
	@echo "Built: $@"

# Legacy benchmark (single-file from initial commit)
$(BENCH_BIN): $(ALLOCATOR_OBJ) $(BENCH_SRC)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(ALLOCATOR_OBJ) -o $@ $(LDFLAGS)
	@echo "Built: $@"

benchmark: $(BENCH_FINAL_BIN)
	@echo "Running benchmark (default: 200K ops, 4 threads)..."
	@$(BENCH_FINAL_BIN)

bench-full: $(BENCH_FINAL_BIN)
	@echo "Running extended benchmark (1M ops, 8 threads)..."
	@$(BENCH_FINAL_BIN) --ops 1000000 --threads 8 > $(BENCH_OUTPUT) 2>&1
	@echo "Output saved to $(BENCH_OUTPUT)"

bench-visualize: $(BENCH_FINAL_BIN)
	@if [ ! -f $(BENCH_OUTPUT) ]; then \
		echo "$(BENCH_OUTPUT) not found, generating..."; \
		$(BENCH_FINAL_BIN) --ops 1000000 --threads 4 > $(BENCH_OUTPUT) 2>&1; \
	fi
	@python3 $(BENCH_DIR)/visualize_benchmark.py $(BENCH_OUTPUT) $(BENCH_CHARTS_DIR)
	@echo "Charts saved to $(BENCH_CHARTS_DIR)/"

clean:
	rm -rf $(BUILD_DIR) $(BIN_DIR) $(BENCH_CHARTS_DIR) $(BENCH_OUTPUT)
	@echo "Cleaned"

tests: $(BUILD_DIR)/liballocator.a
	@mkdir -p $(BIN_DIR)
	@echo "Building tests..."
	$(CC) $(CFLAGS) -I$(INC_DIR) tests/test_allocator.c $(BUILD_DIR)/liballocator.a -o $(BIN_DIR)/test_allocator $(LDFLAGS)
	@echo "Running tests..."
	@$(BIN_DIR)/test_allocator

docs:
	@echo "Generating documentation..."
	@echo "See docs/allocator_design.md for design documentation"

# Debug build
debug: CFLAGS += -DDEBUG_ALLOCATOR -g
debug: all

# Release build with optimizations
release: CFLAGS = -Wall -O3 -DNDEBUG -Iinclude
release: all

# Run full pipeline: build + benchmark + visualize
pipeline: all bench-visualize
	@echo "Full pipeline complete!"

# Install
PREFIX ?= /usr/local
install: all
	install -d $(PREFIX)/lib
	install -d $(PREFIX)/include
	install -m 644 $(BUILD_DIR)/liballocator.a $(PREFIX)/lib/
	install -m 644 $(INC_DIR)/allocator.h $(PREFIX)/include/
	@echo "Installed to $(PREFIX)"
