#include "ipc.h"
#include "ipc_shm.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "Test hatasi (satir %d): %s\n", __LINE__, #condition); \
        goto cleanup; \
    } \
} while (0)

int main(void)
{
    char name[64];
    snprintf(name, sizeof name, "/ipc_shm_test_%ld", (long)getpid());
    ipc_shm_t *area = ipc_shm_create(name);
    if (area == NULL) {
        perror("ipc_shm_create");
        return EXIT_FAILURE;
    }
    int result = EXIT_FAILURE;
    unsigned char payload[IPC_MAX_PAYLOAD_BYTES + 2];
    unsigned char received[IPC_MAX_PAYLOAD_BYTES];
    memset(payload, 'A', sizeof payload);

    CHECK(ipc_shm_send(area, payload, 0) == -1 && errno == EINVAL);
    CHECK(ipc_shm_send(area, payload, IPC_MAX_PAYLOAD_BYTES + 1) == -1 &&
          errno == EMSGSIZE);
    puts("PASS: Bos mesaj ve 997 bayt reddedildi.");

    CHECK(ipc_shm_send(area, payload, IPC_MAX_PAYLOAD_BYTES) == 0);
    CHECK(ipc_shm_receive(area, received, sizeof received) == IPC_MAX_PAYLOAD_BYTES);
    CHECK(memcmp(payload, received, sizeof received) == 0);
    puts("PASS: 996 veri bayti + 4 baslik = 1000 bayt, eksiksiz alindi.");

    /* UTF-8 's cedilla' (U+015F) iki bayttir: C5 9F. */
    for (size_t i = 0; i < sizeof payload; i += 2) {
        payload[i] = 0xC5;
        payload[i + 1] = 0x9F;
    }
    CHECK(ipc_shm_send(area, payload, sizeof payload) == -1 && errno == EMSGSIZE);
    CHECK(ipc_shm_send(area, payload, IPC_MAX_PAYLOAD_BYTES) == 0);
    CHECK(ipc_shm_receive(area, received, sizeof received) == IPC_MAX_PAYLOAD_BYTES);
    CHECK(memcmp(payload, received, sizeof received) == 0);
    puts("PASS: 498 adet UTF-8 'ş' kabul, 499 adet reddedildi.");

    CHECK(ipc_shm_send(area, "abc", 3) == 0);
    CHECK(ipc_shm_receive(area, received, 2) == -1 && errno == EMSGSIZE);
    CHECK(ipc_shm_send(area, "son", 3) == 0);
    CHECK(ipc_shm_receive(area, received, sizeof received) == 3);
    CHECK(memcmp(received, "son", 3) == 0);
    puts("PASS: Kucuk alici tamponu reddedildi, sonraki mesaj alindi.");

    CHECK(ipc_shm_send_eof(area) == 0);
    CHECK(ipc_shm_receive(area, received, sizeof received) == 0);
    puts("PASS: Sifir uzunluklu kapanis isareti alindi.");
    result = EXIT_SUCCESS;

cleanup:
    if (ipc_shm_destroy(area, name) == -1) {
        perror("ipc_shm_destroy");
        return EXIT_FAILURE;
    }
    int fd = shm_open(name, O_RDONLY, 0);
    if (fd != -1) {
        close(fd);
        fputs("Shared memory adi hala mevcut.\n", stderr);
        return EXIT_FAILURE;
    }
    if (errno != ENOENT) {
        perror("shm_open kontrol");
        return EXIT_FAILURE;
    }
    puts("PASS: Shared memory kaynaklari temizlendi.");
    return result;
}
