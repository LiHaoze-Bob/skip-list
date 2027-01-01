CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wpedantic
SANITIZERS = -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all
COMMON = skip_list_config.c skip_list.h
BASELINE = skip_list.c $(COMMON)
SPAN = span_skip_list.c $(COMMON)
HISTORY = benchmark_history.c benchmark_history.h

.PHONY: test sanitize benchmark benchmark-span benchmark-learned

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

benchmark-learned: build/benchmark_learned
	./build/benchmark_learned

build/benchmark: $(BASELINE) benchmark.c $(HISTORY) | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(filter %.c,$^) $(LDFLAGS) -o $@

build/benchmark_span: $(SPAN) benchmark.c $(HISTORY) | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -DBENCHMARK_VARIANT='"span"' $(filter %.c,$^) $(LDFLAGS) -o $@

build/benchmark_learned: experiments/benchmark_learned.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LDFLAGS) -lm -o $@

build/test_skip_list build/test_skip_list_sanitize: $(BASELINE) test_skip_list.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(TEST_FLAGS) $(filter %.c,$^) $(LDFLAGS) -o $@

build/test_span_skip_list build/test_span_skip_list_sanitize: $(SPAN) test_skip_list.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(TEST_FLAGS) $(filter %.c,$^) $(LDFLAGS) -o $@

build/test_skip_list_sanitize build/test_span_skip_list_sanitize: TEST_FLAGS = $(SANITIZERS)

build:
	mkdir -p $@

.PHONY: test-bptree sanitize-bptree benchmark-bptree

test: test-bptree
sanitize: sanitize-bptree

test-bptree: build/test_bptree
	./build/test_bptree

sanitize-bptree: build/test_bptree_sanitize
	./build/test_bptree_sanitize

benchmark-bptree: build/benchmark_bptree
	./build/benchmark_bptree

build/benchmark_bptree: benchmark_bptree.c $(HISTORY)
build/test_bptree build/test_bptree_sanitize: test_bptree.c
build/test_bptree_sanitize: TEST_FLAGS = $(SANITIZERS)
build/benchmark_bptree build/test_bptree build/test_bptree_sanitize: bptree.c bptree.h $(BASELINE) | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(TEST_FLAGS) $(filter %.c,$^) $(LDFLAGS) -o $@
