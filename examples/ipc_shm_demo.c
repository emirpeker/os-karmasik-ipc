#include "ipc.h"
#include "ipc_shm.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int producer(ipc_shm_t *area)
{
    const char *messages[] = {"abc", "XYZ"};
    for (size_t i = 0; i < 2; i++) {
        printf("Shared memory | Isci A (PID %ld) | '%s' icin bos alan bekleniyor.\n",
               (long)getpid(), messages[i]);
        if (ipc_shm_send(area, messages[i], strlen(messages[i])) == -1) {
            perror("ipc_shm_send");
            return EXIT_FAILURE;
        }
        printf("Shared memory | Isci A (PID %ld) | '%s' yazildi (3 bayt).\n",
               (long)getpid(), messages[i]);
    }
    if (ipc_shm_send_eof(area) == -1) {
        perror("ipc_shm_send_eof");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

static int consumer(ipc_shm_t *area)
{
    printf("Shared memory | Isci B (PID %ld) | Okumadan once 1 saniye bekliyor.\n",
           (long)getpid());
    struct timespec delay = {1, 0};
    while (nanosleep(&delay, &delay) == -1) {
        if (errno != EINTR) {
            perror("nanosleep");
            return EXIT_FAILURE;
        }
    }

    const char *expected[] = {"abc", "XYZ"};
    unsigned char buffer[IPC_MAX_PAYLOAD_BYTES];
    for (size_t i = 0; i < 2; i++) {
        ssize_t n = ipc_shm_receive(area, buffer, sizeof buffer);
        if (n != 3 || memcmp(buffer, expected[i], 3) != 0) {
            fputs("Mesaj sirasi veya icerigi hatali.\n", stderr);
            return EXIT_FAILURE;
        }
        printf("Shared memory | Isci B (PID %ld) | '%.*s' alindi (%zd bayt).\n",
               (long)getpid(), (int)n, (char *)buffer, n);
    }
    if (ipc_shm_receive(area, buffer, sizeof buffer) != 0) {
        fputs("Kapanis isareti alinamadi.\n", stderr);
        return EXIT_FAILURE;
    }
    puts("Isci B: Kapanis isareti alindi.");
    return EXIT_SUCCESS;
}

/* Bir isci hata verirse digerini semaforda bekler halde birakma. */
static int wait_workers(pid_t a, pid_t b)
{
    int ok = 1;
    struct timespec start, now;
    clock_gettime(CLOCK_MONOTONIC, &start);
    while (a > 0 || b > 0) {
        int status;
        pid_t pid = waitpid(-1, &status, WNOHANG);
        if (pid > 0) {
            if (pid == a) a = 0;
            if (pid == b) b = 0;
            if (!WIFEXITED(status) || WEXITSTATUS(status) != EXIT_SUCCESS) {
                ok = 0;
            }
        } else if (pid == -1 && errno != EINTR) {
            perror("waitpid");
            ok = 0;
            break;
        }
        clock_gettime(CLOCK_MONOTONIC, &now);
        if (now.tv_sec - start.tv_sec >= 10) {
            fputs("Demo zaman asimina ugradi.\n", stderr);
            ok = 0;
        }
        if (!ok) break;
        if (pid == 0) {
            struct timespec pause = {0, 10000000};
            nanosleep(&pause, NULL);
        }
    }
    if (a > 0) {
        kill(a, SIGKILL);
        while (waitpid(a, NULL, 0) == -1 && errno == EINTR) {}
    }
    if (b > 0) {
        kill(b, SIGKILL);
        while (waitpid(b, NULL, 0) == -1 && errno == EINTR) {}
    }
    return ok ? 0 : -1;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    char name[64];
    snprintf(name, sizeof name, "/ipc_shm_demo_%ld", (long)getpid());
    ipc_shm_t *area = ipc_shm_create(name);
    if (area == NULL) {
        perror("ipc_shm_create");
        return EXIT_FAILURE;
    }
    printf("Ana surec (PID %ld) | shared memory: %s | empty=1, ready=0\n",
           (long)getpid(), name);

    pid_t a = fork();
    if (a == 0) {
        int result = producer(area);
        if (ipc_shm_detach(area) == -1) result = EXIT_FAILURE;
        _exit(result);
    }
    pid_t b = -1;
    if (a > 0) {
        b = fork();
        if (b == 0) {
            int result = consumer(area);
            if (ipc_shm_detach(area) == -1) result = EXIT_FAILURE;
            _exit(result);
        }
    }

    int result = EXIT_FAILURE;
    if (a < 0 || b < 0) {
        perror("fork");
        if (a > 0) {
            kill(a, SIGKILL);
            while (waitpid(a, NULL, 0) == -1 && errno == EINTR) {}
        }
    } else if (wait_workers(a, b) == 0) {
        puts("Iki mesaj sirayla ve icerikleri korunarak alindi.");
        result = EXIT_SUCCESS;
    }

    if (ipc_shm_destroy(area, name) == -1) {
        perror("ipc_shm_destroy");
        return EXIT_FAILURE;
    }
    int fd = shm_open(name, O_RDONLY, 0);
    if (fd != -1) {
        close(fd);
        fputs("Shared memory adi temizlenemedi.\n", stderr);
        return EXIT_FAILURE;
    }
    if (errno != ENOENT) {
        perror("shm_open kontrol");
        return EXIT_FAILURE;
    }
    puts("Semaforlar ve shared memory temizlendi.");
    return result;
}
