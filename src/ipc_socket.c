#include "ipc_socket.h"

#include <arpa/inet.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>

#include "ipc.h"

static ssize_t receive_bytes(int fd, void *buffer, size_t length)
{
    unsigned char *bytes = buffer;
    size_t offset = 0;

    while (offset < length) {
        ssize_t count = recv(fd, bytes + offset, length - offset, 0);
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count < 0) {
            return -1;
        }
        if (count == 0) {
            break;
        }
        offset += (size_t)count;
    }

    return (ssize_t)offset;
}

int ipc_socket_send(int fd, const void *data, size_t length)
{
    if (data == NULL || length == 0) {
        errno = EINVAL;
        return -1;
    }
    if (length > IPC_MAX_PAYLOAD_BYTES) {
        errno = EMSGSIZE;
        return -1;
    }

    unsigned char frame[IPC_MAX_FRAME_BYTES];
    uint32_t header = htonl((uint32_t)length);
    memcpy(frame, &header, IPC_HEADER_BYTES);
    memcpy(frame + IPC_HEADER_BYTES, data, length);

    size_t frame_length = IPC_HEADER_BYTES + length;
    size_t offset = 0;

    while (offset < frame_length) {
        ssize_t count = send(fd, frame + offset, frame_length - offset,
                             MSG_NOSIGNAL);
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count <= 0) {
            if (count == 0) {
                errno = EPIPE;
            }
            return -1;
        }
        offset += (size_t)count;
    }

    return 0;
}

ssize_t ipc_socket_receive(int fd, void *data, size_t capacity)
{
    if (data == NULL || capacity == 0) {
        errno = EINVAL;
        return -1;
    }

    uint32_t header;
    ssize_t count = receive_bytes(fd, &header, IPC_HEADER_BYTES);
    if (count <= 0) {
        return count;
    }
    if (count != IPC_HEADER_BYTES) {
        errno = EPROTO;
        return -1;
    }

    size_t length = ntohl(header);
    if (length == 0) {
        errno = EPROTO;
        return -1;
    }
    if (length > IPC_MAX_PAYLOAD_BYTES || length > capacity) {
        errno = EMSGSIZE;
        return -1;
    }

    count = receive_bytes(fd, data, length);
    if (count >= 0 && (size_t)count != length) {
        errno = EPROTO;
        return -1;
    }
    return count;
}
