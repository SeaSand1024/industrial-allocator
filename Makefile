# Industrial Memory Allocator - Makefile

CC = gcc
CFLAGS = -Wall -Wextra -O2 -g -Iinclude -D_DARWIN_C_SOURCE
LDFLAGS = -lpthread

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
BENCH_BIN = $(BIN_DIR)/benchmark

# Targets
.PHONY: all clean benchmark tests docs

all: $(BUILD_DIR)/liballocator.a

$(BUILD_DIR)/liballocator.a: $(ALLOCATOR_OBJ)
	ar rcs $@ $^
	@echo "Built: $@"

$(ALLOCATOR_OBJ): $(ALLOCATOR_SRC) $(INC_DIR)/allocator.h
	$(CC) $(CFLAGS) -c $< -o $@

$(BENCH_BIN): $(ALLOCATOR_OBJ) $(BENCH_SRC)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $< $(ALLOCATOR_OBJ) -o $@ $(LDFLAGS)
	@echo "Built: $@"

benchmark: $(BENCH_BIN)
	@echo "Running benchmark..."
	@$(BENCH_BIN)

clean:
	rm -rf $(BUILD_DIR) $(BIN_DIR)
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

# Install
PREFIX ?= /usr/local
install: all
	install -d $(PREFIX)/lib
	install -d $(PREFIX)/include
	install -m 644 $(BUILD_DIR)/liballocator.a $(PREFIX)/lib/
	install -m 644 $(INC_DIR)/allocator.h $(PREFIX)/include/
	@echo "Installed to $(PREFIX)"
