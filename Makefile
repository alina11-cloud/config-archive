# Курсовой проект: «Архив событий инфраструктуры», вариант 39
CC      ?= cc
CFLAGS  ?= -std=c11 -Wall -Wextra -Wpedantic -O2
CFLAGS  += -Iinclude

BUILD   := build
TARGET  := config_archive
SOURCES := $(wildcard src/*.c)
OBJECTS := $(patsubst src/%.c,$(BUILD)/%.o,$(SOURCES))

# Для тестов нужны все модули, кроме main.c
LIB_OBJECTS := $(filter-out $(BUILD)/main.o,$(OBJECTS))
TEST_RUNNER := $(BUILD)/test_runner

.PHONY: all run test clean

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) -o $@ $^

$(BUILD)/%.o: src/%.c $(wildcard include/*.h) | $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD):
	mkdir -p $(BUILD)

$(TEST_RUNNER): tests/test_main.c $(LIB_OBJECTS) | $(BUILD)
	$(CC) $(CFLAGS) -o $@ $^

test: $(TEST_RUNNER)
	./$(TEST_RUNNER)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -rf $(BUILD) $(TARGET)
