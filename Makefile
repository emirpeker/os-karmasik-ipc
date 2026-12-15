CC = gcc
CPPFLAGS += -Iinclude -D_POSIX_C_SOURCE=200809L
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic

.PHONY: all clean shm-demo test-shm

all: build/ipc-demo

build/ipc-demo: src/main.c include/ipc.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $(LDFLAGS) -o $@ $< $(LDLIBS)

build:
	mkdir -p $@

shm-demo: build/ipc-shm-demo

test-shm: build/ipc-shm-demo build/ipc-shm-test
	./build/ipc-shm-demo
	./build/ipc-shm-test

build/ipc-shm-demo: examples/ipc_shm_demo.c src/ipc_shm.c include/ipc_shm.h include/ipc.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $(LDFLAGS) -o $@ $(filter %.c,$^) $(LDLIBS)

build/ipc-shm-test: tests/ipc_shm_test.c src/ipc_shm.c include/ipc_shm.h include/ipc.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $(LDFLAGS) -o $@ $(filter %.c,$^) $(LDLIBS)

clean:
	rm -f build/ipc-demo build/ipc-shm-demo build/ipc-shm-test
