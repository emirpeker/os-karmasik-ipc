#include "ipc.h"
#include "ipc_pipe.h"
#include "ipc_shm.h"
#include "ipc_socket.h"

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

enum { REPLY_TIMEOUT_SECONDS = 3 };

static volatile sig_atomic_t interrupted;

static void on_interrupt(int signo)
{
    interrupted = signo;
}

static int worker_a(int input, ipc_shm_t *area)
{
    unsigned char data[IPC_MAX_PAYLOAD_BYTES];
    for (;;) {
        ssize_t n = ipc_pipe_receive(input, data, sizeof data);
        if (n < 0) return -1;
        if (n == 0) return ipc_shm_send_eof(area);

        printf("Pipe | Ana süreç (PID %ld) -> İşçi A (PID %ld) | %zd bayt\n",
               (long)getppid(), (long)getpid(), n);
        if (ipc_shm_send(area, data, (size_t)n) < 0) return -1;
    }
}

static int worker_b(ipc_shm_t *area, int output, pid_t a)
{
    unsigned char data[IPC_MAX_PAYLOAD_BYTES];
    for (;;) {
        ssize_t n = ipc_shm_receive(area, data, sizeof data);
        if (n <= 0) return (int)n;

        printf("Shared memory | İşçi A (PID %ld) -> İşçi B (PID %ld) | %zd bayt\n",
               (long)a, (long)getpid(), n);
        char reply[64];
        int size = snprintf(reply, sizeof reply, "ALINDI %zd bayt", n);
        if (size < 0 || (size_t)size >= sizeof reply) {
            errno = EOVERFLOW;
            return -1;
        }
        if (ipc_socket_send(output, reply, (size_t)size) < 0) return -1;
    }
}

static _Noreturn void finish_worker(int result, int fd, ipc_shm_t *area, const char *name)
{
    if (result < 0) perror(name);
    close(fd);
    if (ipc_shm_detach(area) < 0) {
        perror("ipc_shm_detach");
        result = -1;
    }
    _exit(result == 0 ? EXIT_SUCCESS : EXIT_FAILURE);
}

static int request(int output, int input, pid_t b, const char *line, size_t len)
{
    if (len == 0 || len > IPC_MAX_PAYLOAD_BYTES) {
        printf("Ana süreç | %zu bayt reddedildi (izin verilen 1-%d bayt).\n",
               len, IPC_MAX_PAYLOAD_BYTES);
        return 0;
    }
    if (ipc_pipe_send(output, line, len) < 0) {
        perror("ipc_pipe_send");
        return -1;
    }

    char reply[IPC_MAX_PAYLOAD_BYTES];
    ssize_t n = ipc_socket_receive(input, reply, sizeof reply);
    if (n <= 0) {
        if (n == 0) errno = EPIPE;
        if (errno == EAGAIN || errno == EWOULDBLOCK) errno = ETIMEDOUT;
        perror("Unix socket yanıtı");
        return -1;
    }
    printf("Unix socket | İşçi B (PID %ld) -> Ana süreç (PID %ld) | %.*s\n",
           (long)b, (long)getpid(), (int)n, reply);
    return 0;
}

/* Uzun satırın tamamını tüket, bellekte yalnızca geçerli olabilecek kısmı tut. */
static int process_input(int output, int input, pid_t b)
{
    struct pollfd in = { .fd = STDIN_FILENO, .events = POLLIN };
    char line[IPC_MAX_PAYLOAD_BYTES], block[4096];
    size_t len = 0;
    int last = 0;
    while (!interrupted) {
        /* Terminalde girdi beklerken de erken çıkan işçiyi fark et.
           Çıkış durumunu son aşamada waitpid ile toplayacağız. */
        siginfo_t info = {0};
        if (waitid(P_ALL, 0, &info, WEXITED | WNOHANG | WNOWAIT) < 0) {
            if (errno == EINTR) continue;
            perror("waitid");
            return -1;
        }
        if (info.si_pid != 0) {
            fprintf(stderr, "İşçi (PID %ld) erken kapandı.\n", (long)info.si_pid);
            return -1;
        }
        int ready = poll(&in, 1, 500);
        if (ready == 0 || (ready < 0 && errno == EINTR)) continue;
        if (ready < 0) {
            perror("poll");
            return -1;
        }

        ssize_t n = read(STDIN_FILENO, block, sizeof block);
        if (n < 0) {
            if (errno == EINTR) continue;
            perror("stdin");
            return -1;
        }
        if (n == 0) return len ? request(output, input, b, line, len) : 0;
        for (ssize_t i = 0; i < n && !interrupted; i++) {
            if (block[i] == '\n') {
                if (len && last == '\r') len--;
                if (request(output, input, b, line, len) < 0) return -1;
                len = 0;
            } else {
                last = block[i];
                if (len < sizeof line) line[len] = block[i];
                len++;
            }
        }
    }
    fputs("Girdi kesildi. İşçiler kapatılıyor.\n", stderr);
    return -1;
}

static int reap(pid_t pid, int aborted)
{
    int status;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno == EINTR) continue;
        perror("waitpid");
        return -1;
    }
    if (!aborted && (!WIFEXITED(status) || WEXITSTATUS(status) != EXIT_SUCCESS)) {
        fprintf(stderr, "İşçi (PID %ld) başarısız oldu.\n", (long)pid);
        return -1;
    }
    return 0;
}

static int run(ipc_shm_t *area)
{
    int pipe_fd[2], sock[2];
    if (pipe(pipe_fd) < 0) {
        perror("pipe");
        return -1;
    }
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sock) < 0) {
        perror("socketpair");
        close(pipe_fd[0]);
        close(pipe_fd[1]);
        return -1;
    }

    int result = -1;
    pid_t a = -1, b = -1;
    struct timeval timeout = { .tv_sec = REPLY_TIMEOUT_SECONDS };
    if (setsockopt(sock[0], SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout) < 0) {
        perror("SO_RCVTIMEO");
        goto parent;
    }

    a = fork();
    if (a == 0) {
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        close(pipe_fd[1]);
        close(sock[0]);
        close(sock[1]);
        finish_worker(worker_a(pipe_fd[0], area), pipe_fd[0], area, "İşçi A");
    }
    if (a < 0) {
        perror("fork A");
        goto parent;
    }
    b = fork();
    if (b == 0) {
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        close(pipe_fd[0]);
        close(pipe_fd[1]);
        close(sock[0]);
        finish_worker(worker_b(area, sock[1], a), sock[1], area, "İşçi B");
    }
    if (b < 0) perror("fork B");

parent:
    close(pipe_fd[0]);
    close(sock[1]);
    if (b > 0) result = process_input(pipe_fd[1], sock[0], b);

    /* Pipe EOF -> A kapanış işareti yollar -> B soketi kapatır. */
    close(pipe_fd[1]);
    if (result == 0) {
        char extra;
        ssize_t n;
        do {
            n = recv(sock[0], &extra, 1, 0);
        } while (n < 0 && errno == EINTR && !interrupted);
        if (n != 0) {
            fputs("Unix socket temiz kapanmadı.\n", stderr);
            result = -1;
        }
    }
    close(sock[0]);
    int aborted = result < 0;
    if (aborted) {
        if (a > 0) kill(a, SIGKILL);
        if (b > 0) kill(b, SIGKILL);
    }
    if (a > 0 && reap(a, aborted) < 0) result = -1;
    if (b > 0 && reap(b, aborted) < 0) result = -1;
    return result;
}

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("SIGPIPE");
        return EXIT_FAILURE;
    }
    struct sigaction action = { .sa_handler = on_interrupt };
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGINT, &action, NULL) < 0 || sigaction(SIGTERM, &action, NULL) < 0) {
        perror("sigaction");
        return EXIT_FAILURE;
    }
    char name[64];
    snprintf(name, sizeof name, "/ipc_demo_%ld", (long)getpid());
    ipc_shm_t *area = ipc_shm_create(name);
    if (!area) {
        perror("ipc_shm_create");
        return EXIT_FAILURE;
    }

    int result = run(area);
    if (ipc_shm_destroy(area, name) < 0) {
        perror("ipc_shm_destroy");
        return EXIT_FAILURE;
    }
    if (result < 0) return EXIT_FAILURE;
    puts("EOF | İki işçi kapandı, semaforlar ve paylaşılan bellek temizlendi.");
    return EXIT_SUCCESS;
}
