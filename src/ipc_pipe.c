#include "ipc_pipe.h"

#include <arpa/inet.h>
#include <errno.h>
#include <stdint.h>
#include <unistd.h>

// Verinin tamamını pipe'a yazar.
static int write_all(int fd, const void *data, size_t length)
{
    const unsigned char *p = data;
    size_t total = 0;

    while (total < length) {
        ssize_t n = write(fd, p + total, length - total);

        if (n < 0) {
            if (errno == EINTR)
                continue;

            return -1;
        }

        if (n == 0) {
            errno = EIO;
            return -1;
        }

        total += (size_t)n;
    }

    return 0;
}

// Belirtilen miktarda veriyi eksiksiz okur.
static int read_exact(int fd, void *data, size_t length)
{
    unsigned char *p = data;
    size_t total = 0;

    while (total < length) {
        ssize_t n = read(fd, p + total, length - total);

        if (n < 0) {
            if (errno == EINTR)
                continue;

            return -1;
        }

        if (n == 0) {
            if (total == 0)
                return 0;

            errno = EPROTO;
            return -1;
        }

        total += (size_t)n;
    }

    return 1;
}

// Mesajı başlığıyla birlikte gönderir.
int ipc_pipe_send(int fd, const void *data, size_t length)
{
    if (length > IPC_MAX_PAYLOAD_BYTES) {
        errno = EMSGSIZE;
        return -1;
    }

    if (length == 0 || data == NULL) {
        errno = EINVAL;
        return -1;
    }

    // Uzunluğu ağ bayt sırasına çevir.
    uint32_t header = htonl((uint32_t)length);

    // Önce 4 baytlık başlığı gönder.
    if (write_all(fd, &header, IPC_HEADER_BYTES) == -1)
        return -1;

    // Ardından mesajın kendisini gönder.
    return write_all(fd, data, length);
}

// Pipe üzerinden mesaj alır.
ssize_t ipc_pipe_receive(int fd, void *data, size_t capacity)
{
    if (data == NULL || capacity < IPC_MAX_PAYLOAD_BYTES) {
        errno = EINVAL;
        return -1;
    }

    uint32_t header;

    // Önce mesaj başlığını oku.
    int result = read_exact(fd, &header, IPC_HEADER_BYTES);

    if (result <= 0)
        return result;

    // Ağ bayt sırasından sistemin bayt sırasına çevir.
    uint32_t length = ntohl(header);

    // Mesaj uzunluğunu doğrula.
    if (length == 0 || length > IPC_MAX_PAYLOAD_BYTES) {
        errno = EPROTO;
        return -1;
    }

    // Mesajın tamamını oku.
    result = read_exact(fd, data, length);

    if (result == 0)
        errno = EPROTO;

    if (result != 1)
        return -1;

    return (ssize_t)length;
}