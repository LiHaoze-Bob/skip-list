CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wpedantic
SANITIZERS = -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all
COMMON = skip_list_config.c skip_list.h
BASELINE = skip_list.c $(COMMON)
SPAN = span_skip_list.c $(COMMON)

.PHONY: test sanitize benchmark benchmark-span

test: build/test_skip_list build/test_span_skip_list
	./build/test_skip_list
	./build/test_span_skip_list

sanitize: build/test_skip_list_sanitize build/test_span_skip_list_sanitize
	./build/test_skip_list_sanitize
	./build/test_span_skip_list_sanitize

benchmark: build/benchmark
	./build/benchmark

benchmark-span: build/benchmark_span
	./build/benchmark_span

build/benchmark: $(BASELINE) benchmark.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(filter %.c,$^) $(LDFLAGS) -o $@

build/benchmark_span: $(SPAN) benchmark.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -DBENCHMARK_VARIANT='"span"' $(filter %.c,$^) $(LDFLAGS) -o $@

build/test_skip_list build/test_skip_list_sanitize: $(BASELINE) test_skip_list.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(TEST_FLAGS) $(filter %.c,$^) $(LDFLAGS) -o $@

build/test_span_skip_list build/test_span_skip_list_sanitize: $(SPAN) test_skip_list.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(TEST_FLAGS) $(filter %.c,$^) $(LDFLAGS) -o $@

build/test_skip_list_sanitize build/test_span_skip_list_sanitize: TEST_FLAGS = $(SANITIZERS)

build:
	mkdir -p $@
