#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ipc.h"
#include "ipc_socket.h"

int main(void)
{
    int sockets[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) == -1) {
        perror("socketpair");
        return EXIT_FAILURE;
    }

    pid_t worker = fork();
    if (worker == -1) {
        perror("fork");
        close(sockets[0]);
        close(sockets[1]);
        return EXIT_FAILURE;
    }

    if (worker == 0) {
        close(sockets[0]);
        const char reply[] = "ALINDI 7 bayt";
        int result = ipc_socket_send(sockets[1], reply, sizeof reply - 1);
        if (result == -1) {
            perror("ipc_socket_send");
        }
        close(sockets[1]);
        _exit(result == 0 ? EXIT_SUCCESS : EXIT_FAILURE);
    }

    close(sockets[1]);
    char message[IPC_MAX_PAYLOAD_BYTES];
    ssize_t received = ipc_socket_receive(sockets[0], message, sizeof message);
    if (received == -1) {
        perror("ipc_socket_receive");
    }
    close(sockets[0]);

    int status;
    pid_t finished;
    do {
        finished = waitpid(worker, &status, 0);
    } while (finished == -1 && errno == EINTR);

    if (finished == -1 || !WIFEXITED(status) ||
        WEXITSTATUS(status) != EXIT_SUCCESS || received <= 0) {
        fputs("Socket aktarımı tamamlanamadı.\n", stderr);
        return EXIT_FAILURE;
    }

    printf("Unix socket | İşçi B (PID %ld) -> Ana süreç (PID %ld) | %.*s\n",
           (long)worker, (long)getpid(), (int)received, message);
    return EXIT_SUCCESS;
}
