#include "ipc_pipe.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int worker(int fd)
{
    char buffer[IPC_MAX_PAYLOAD_BYTES];
    char expected[IPC_MAX_PAYLOAD_BYTES];

    memset(expected, 'a', sizeof expected);

    // TEST 1: Merhaba
    ssize_t n = ipc_pipe_receive(fd, buffer, sizeof buffer);

    if (n != 7 || memcmp(buffer, "Merhaba", 7) != 0)
        return 1;

    printf("[ISCI A] Merhaba aynen alindi: %zd bayt\n", n);

    // TEST 2: 996 bayt
    n = ipc_pipe_receive(fd, buffer, sizeof buffer);

    if (n != IPC_MAX_PAYLOAD_BYTES ||
        memcmp(buffer, expected, sizeof expected) != 0)
        return 1;

    printf("[ISCI A] %zd bayt aynen alindi\n", n);

    // TEST 3: Hatadan sonraki geçerli mesaj
    n = ipc_pipe_receive(fd, buffer, sizeof buffer);

    if (n != 3 || memcmp(buffer, "son", 3) != 0)
        return 1;

    printf("[ISCI A] son aynen alindi\n");

    // TEST 4: Temiz EOF
    if (ipc_pipe_receive(fd, buffer, sizeof buffer) != 0)
        return 1;

    puts("[ISCI A] Temiz EOF alindi");

    return 0;
}

int main(void)
{
    int fds[2];

    setvbuf(stdout, NULL, _IONBF, 0);

    // Alıcı kapanırsa write() hata döndürsün.
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR)
        return 1;

    // Pipe oluştur.
    if (pipe(fds) == -1) {
        perror("pipe");
        return 1;
    }

    // İşçi A sürecini oluştur.
    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        close(fds[0]);
        close(fds[1]);
        return 1;
    }

    // CHILD PROCESS - İŞÇİ A
    if (pid == 0) {
        close(fds[1]);

        printf("[ISCI A] PID: %ld\n", (long)getpid());

        int result = worker(fds[0]);

        close(fds[0]);

        _exit(result);
    }

    // PARENT PROCESS - ANA SÜREÇ
    close(fds[0]);

    printf("[ANA] PID: %ld\n", (long)getpid());

    char large[IPC_MAX_PAYLOAD_BYTES + 1];

    memset(large, 'a', sizeof large);

    // Merhaba ve 996 bayt gönder.
    int ok =
        ipc_pipe_send(fds[1], "Merhaba", 7) == 0 &&
        ipc_pipe_send(fds[1], large,
                      IPC_MAX_PAYLOAD_BYTES) == 0;

    // 997 bayt göndermeyi dene.
    if (ok) {
        if (ipc_pipe_send(fds[1], large, sizeof large) == -1
            && errno == EMSGSIZE) {

            puts("[ANA] 997 bayt reddedildi");

        } else {
            ok = 0;
        }
    }

    // Geçersiz mesajdan sonra tekrar gönder.
    if (ok)
        ok = ipc_pipe_send(fds[1], "son", 3) == 0;

    // Yazma ucunu kapat. İşçi EOF görecek.
    close(fds[1]);

    // İşçi sürecinin bitmesini bekle.
    int status;
    pid_t waited;

    do {
        waited = waitpid(pid, &status, 0);
    } while (waited == -1 && errno == EINTR);

    if (!ok || waited == -1 ||
        !WIFEXITED(status) || WEXITSTATUS(status) != 0) {

        puts("TEST BASARISIZ");
        return 1;
    }

    puts("TUM TESTLER BASARILI");

    return 0;
}