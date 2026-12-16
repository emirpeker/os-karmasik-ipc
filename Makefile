CC = gcc
CPPFLAGS += -Iinclude -D_POSIX_C_SOURCE=200809L
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic

PROGRAMS = build/ipc-demo build/pipe-demo build/ipc-shm-demo build/ipc-shm-test \
           build/ipc-socket-demo build/ipc-socket-test

.PHONY: all clean pipe-demo shm-demo socket-demo test-shm test-socket test

all: build/ipc-demo

pipe-demo: build/pipe-demo
shm-demo: build/ipc-shm-demo
socket-demo: build/ipc-socket-demo

test-shm: build/ipc-shm-demo build/ipc-shm-test
	./build/ipc-shm-demo
	./build/ipc-shm-test

test-socket: build/ipc-socket-demo build/ipc-socket-test
	./build/ipc-socket-demo
	./build/ipc-socket-test

test: all pipe-demo test-shm test-socket
	./build/pipe-demo
	bash tests/test_ipc_integration.sh
	python3 tests/test_ipc_lines.py

build/ipc-demo: src/main.c src/ipc_pipe.c src/ipc_shm.c src/ipc_socket.c \
                include/ipc_pipe.h include/ipc_shm.h include/ipc_socket.h
build/pipe-demo: examples/pipe_demo.c src/ipc_pipe.c include/ipc_pipe.h
build/ipc-shm-demo: examples/ipc_shm_demo.c src/ipc_shm.c include/ipc_shm.h
build/ipc-shm-test: tests/ipc_shm_test.c src/ipc_shm.c include/ipc_shm.h
build/ipc-socket-demo: examples/ipc_socket_demo.c src/ipc_socket.c include/ipc_socket.h
build/ipc-socket-test: tests/ipc_socket_test.c src/ipc_socket.c include/ipc_socket.h

$(PROGRAMS): include/ipc.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $(LDFLAGS) -o $@ $(filter %.c,$^) $(LDLIBS)

build:
	mkdir -p $@

clean:
	rm -f $(PROGRAMS)
