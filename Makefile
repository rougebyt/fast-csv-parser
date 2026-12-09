CC = gcc
CFLAGS = -O3 -Wall -Wextra -std=c11 -Iinclude -D_XOPEN_SOURCE=500
TARGET = csvparse
TEST_TARGET = test_parser
HEADER_TEST_TARGET = test_header_compile
SRC = src/main.c src/csv_parser.c
TEST_SRC = tests/test_parser.c src/csv_parser.c
OBJ = $(SRC:.c=.o)

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC)

$(TEST_TARGET): $(TEST_SRC)
	$(CC) $(CFLAGS) -o $(TEST_TARGET) $(TEST_SRC)

$(HEADER_TEST_TARGET): tests/test_header_compile.c include/csv_parser.h
	$(CC) $(CFLAGS) -o $(HEADER_TEST_TARGET) tests/test_header_compile.c

test: $(TEST_TARGET) $(HEADER_TEST_TARGET)
	@echo "=== Running Unit Tests ==="
	chmod +x ./$(TEST_TARGET)
	@./$(TEST_TARGET)
	@./$(HEADER_TEST_TARGET)

clean:
	rm -f $(TARGET) $(TEST_TARGET) $(HEADER_TEST_TARGET) $(OBJ)
	rm -f /tmp/csvtest.*

bench: $(TARGET)
	@echo "=== Running Full Benchmark ==="
	@cd examples && python3 benchmark.py

.PHONY: all clean test bench