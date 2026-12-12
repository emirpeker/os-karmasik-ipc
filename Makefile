CC = gcc
CPPFLAGS += -Iinclude -D_POSIX_C_SOURCE=200809L
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic

.PHONY: all clean pipe-demo

all: build/ipc-demo

build/ipc-demo: src/main.c include/ipc.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $(LDFLAGS) -o $@ $< $(LDLIBS)

pipe-demo: build/pipe-demo

build/pipe-demo: examples/pipe_demo.c src/ipc_pipe.c include/ipc_pipe.h include/ipc.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $(LDFLAGS) -o $@ examples/pipe_demo.c src/ipc_pipe.c $(LDLIBS)

build:
	mkdir -p $@

clean:
	rm -f build/ipc-demo build/pipe-demo