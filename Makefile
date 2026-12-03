CC      := gcc
CFLAGS  := -std=c11 -Wall -Wextra -Wpedantic -g -O0 -Iinclude
LDFLAGS :=

ifeq ($(OS),Windows_NT)
EXEEXT := .exe
else
EXEEXT :=
endif

TARGET   := sift$(EXEEXT)
SRC      := $(wildcard src/*.c)
OBJ      := $(SRC:.c=.o)
TEST_SRC := tests/test_regex.c $(filter-out src/sift.c,$(SRC))
TEST_BIN := tests/test_regex$(EXEEXT)

.PHONY: all clean test asan run

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

test: $(TEST_BIN)
	./$(TEST_BIN)

$(TEST_BIN): $(TEST_SRC) $(wildcard include/*.h)
	$(CC) $(CFLAGS) -o $@ $(TEST_SRC)

asan: CFLAGS += -fsanitize=address,undefined -fno-omit-frame-pointer
asan: clean all

run: all
	./$(TARGET) "a*b" tests/fixtures/sample.txt

clean:
	rm -f $(OBJ) $(TARGET) $(TEST_BIN)
