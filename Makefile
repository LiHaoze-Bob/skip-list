CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wpedantic
SANITIZERS = -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all

.PHONY: test sanitize benchmark

test: build/test_skip_list
	./build/test_skip_list

sanitize: build/test_skip_list_sanitize
	./build/test_skip_list_sanitize

benchmark: build/benchmark
	./build/benchmark

build/benchmark: skip_list.c benchmark.c skip_list.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) skip_list.c benchmark.c $(LDFLAGS) -o $@

build/test_skip_list: skip_list.c test_skip_list.c skip_list.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) skip_list.c test_skip_list.c $(LDFLAGS) -o $@

build/test_skip_list_sanitize: skip_list.c test_skip_list.c skip_list.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SANITIZERS) skip_list.c test_skip_list.c $(LDFLAGS) -o $@

build:
	mkdir -p $@
