CC = gcc
CPPFLAGS += -Iinclude -D_POSIX_C_SOURCE=200809L
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic

.PHONY: all clean

all: build/ipc-demo

build/ipc-demo: src/main.c include/ipc.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $(LDFLAGS) -o $@ $< $(LDLIBS)

build:
	mkdir -p $@

clean:
	rm -f build/ipc-demo
