# V2.0 Makefile —— C 原生测量引擎
# 原则：零警告、产物小、能单独编译每个模块

CC      ?= cc
CFLAGS  ?= -std=c11 -O2 -g -Wall -Wextra -Wconversion -Wshadow
LDFLAGS ?=
BUILD   := build
TARGET  := $(BUILD)/v2

LDLIBS  ?= -lm
SRCS := src/main.c src/sysadapter.c src/probe.c src/jsonl.c src/reporter.c src/record.c src/protocol.c src/conductor.c src/runner.c src/mem_probe.c src/hist.c src/ppl_parse.c src/netloop.c src/gguf.c
OBJS := $(patsubst src/%.c,$(BUILD)/%.o,$(SRCS))

.PHONY: all test size clean

all: $(TARGET)

$(BUILD):
	@mkdir -p $(BUILD)

$(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $@ $(LDFLAGS) $(LDLIBS)

$(BUILD)/test_sysadapter: tests/test_sysadapter.c src/sysadapter.c tests/assert.h | $(BUILD)
	$(CC) $(CFLAGS) tests/test_sysadapter.c src/sysadapter.c -o $@ $(LDFLAGS) $(LDLIBS)

$(BUILD)/test_probe: tests/test_probe.c src/probe.c src/sysadapter.c tests/assert.h | $(BUILD)
	$(CC) $(CFLAGS) tests/test_probe.c src/probe.c src/sysadapter.c -o $@ $(LDFLAGS) $(LDLIBS)

$(BUILD)/test_reporter: tests/test_reporter.c src/jsonl.c src/reporter.c src/record.c tests/assert.h | $(BUILD)
	$(CC) $(CFLAGS) tests/test_reporter.c src/jsonl.c src/reporter.c src/record.c -o $@ $(LDFLAGS) $(LDLIBS)

$(BUILD)/test_protocol: tests/test_protocol.c src/protocol.c src/conductor.c src/jsonl.c tests/assert.h | $(BUILD)
	$(CC) $(CFLAGS) tests/test_protocol.c src/protocol.c src/conductor.c src/jsonl.c src/record.c -o $@ $(LDFLAGS) $(LDLIBS)

$(BUILD)/test_conductor: tests/test_conductor.c src/conductor.c src/protocol.c src/jsonl.c src/record.c tests/assert.h | $(BUILD)
	$(CC) $(CFLAGS) tests/test_conductor.c src/conductor.c src/protocol.c src/jsonl.c src/record.c -o $@ $(LDFLAGS) $(LDLIBS)

$(BUILD)/test_runner: tests/test_runner.c src/runner.c src/sysadapter.c tests/assert.h | $(BUILD)
	$(CC) $(CFLAGS) tests/test_runner.c src/runner.c src/sysadapter.c -o $@ $(LDFLAGS) $(LDLIBS)

$(BUILD)/test_memprobe: tests/test_memprobe.c src/mem_probe.c src/sysadapter.c tests/assert.h | $(BUILD)
	$(CC) $(CFLAGS) tests/test_memprobe.c src/mem_probe.c src/sysadapter.c -o $@ $(LDFLAGS) $(LDLIBS)

$(BUILD)/test_hist: tests/test_hist.c src/hist.c tests/assert.h | $(BUILD)
	$(CC) $(CFLAGS) tests/test_hist.c src/hist.c -o $@ $(LDFLAGS) $(LDLIBS)

$(BUILD)/test_pplparse: tests/test_pplparse.c src/ppl_parse.c tests/assert.h | $(BUILD)
	$(CC) $(CFLAGS) tests/test_pplparse.c src/ppl_parse.c -o $@ $(LDFLAGS) $(LDLIBS)

$(BUILD)/test_netloop: tests/test_netloop.c src/netloop.c src/hist.c src/sysadapter.c tests/assert.h | $(BUILD)
	$(CC) $(CFLAGS) tests/test_netloop.c src/netloop.c src/hist.c src/sysadapter.c -o $@ $(LDFLAGS) $(LDLIBS)

$(BUILD)/test_gguf: tests/test_gguf.c src/gguf.c tests/assert.h | $(BUILD)
	$(CC) $(CFLAGS) tests/test_gguf.c src/gguf.c -o $@ $(LDFLAGS) $(LDLIBS)

test: $(BUILD)/test_sysadapter $(BUILD)/test_probe $(BUILD)/test_reporter $(BUILD)/test_protocol $(BUILD)/test_conductor $(BUILD)/test_runner $(BUILD)/test_memprobe $(BUILD)/test_hist $(BUILD)/test_pplparse $(BUILD)/test_netloop $(BUILD)/test_gguf
	./$(BUILD)/test_sysadapter
	./$(BUILD)/test_probe
	./$(BUILD)/test_reporter
	./$(BUILD)/test_protocol
	./$(BUILD)/test_conductor
	./$(BUILD)/test_runner
	./$(BUILD)/test_memprobe
	./$(BUILD)/test_hist
	./$(BUILD)/test_pplparse
	./$(BUILD)/test_netloop
	./$(BUILD)/test_gguf

size: $(TARGET)
	@ls -l $(TARGET) | awk '{printf "产物大小: %.1f KB（目标 <= 500 KB）\n", $$5/1024}'

clean:
	rm -rf $(BUILD)
