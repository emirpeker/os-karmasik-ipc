#include "ipc_shm.h"
#include "ipc.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <semaphore.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

struct ipc_shm {
    sem_t empty;
    sem_t ready;
    unsigned char frame[IPC_MAX_FRAME_BYTES];
};

_Static_assert(sizeof(uint32_t) == IPC_HEADER_BYTES, "IPC header size");

static int wait_sem(sem_t *sem)
{
    int result;
    do {
        result = sem_wait(sem);
    } while (result == -1 && errno == EINTR);
    return result;
}

ipc_shm_t *ipc_shm_create(const char *name)
{
    int fd = shm_open(name, O_CREAT | O_EXCL | O_RDWR, 0600);
    if (fd == -1) {
        return NULL;
    }

    ipc_shm_t *area = MAP_FAILED;
    if (ftruncate(fd, (off_t)sizeof *area) == -1) {
        goto fail_fd;
    }
    area = mmap(NULL, sizeof *area, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (area == MAP_FAILED) {
        goto fail_fd;
    }
    if (close(fd) == -1) {
        goto fail_map;
    }

    /* pshared=1: semaforlar ayri surecler arasinda kullanilir. */
    if (sem_init(&area->empty, 1, 1) == -1) {
        goto fail_map;
    }
    if (sem_init(&area->ready, 1, 0) == -1) {
        int saved = errno;
        sem_destroy(&area->empty);
        errno = saved;
        goto fail_map;
    }
    return area;

fail_fd: {
        int saved = errno;
        close(fd);
        shm_unlink(name);
        errno = saved;
        return NULL;
    }
fail_map: {
        int saved = errno;
        munmap(area, sizeof *area);
        shm_unlink(name);
        errno = saved;
        return NULL;
    }
}

static int publish(ipc_shm_t *area, const void *data, size_t length)
{
    if (wait_sem(&area->empty) == -1) {
        return -1;
    }

    uint32_t header = htonl((uint32_t)length);
    memcpy(area->frame, &header, IPC_HEADER_BYTES);
    if (length != 0) {
        memcpy(area->frame + IPC_HEADER_BYTES, data, length);
    }
    return sem_post(&area->ready);
}

int ipc_shm_send(ipc_shm_t *area, const void *data, size_t length)
{
    if (area == NULL || data == NULL || length == 0) {
        errno = EINVAL;
        return -1;
    }
    if (length > IPC_MAX_PAYLOAD_BYTES) {
        errno = EMSGSIZE;
        return -1;
    }
    return publish(area, data, length);
}

int ipc_shm_send_eof(ipc_shm_t *area)
{
    if (area == NULL) {
        errno = EINVAL;
        return -1;
    }
    return publish(area, NULL, 0);
}

ssize_t ipc_shm_receive(ipc_shm_t *area, void *data, size_t capacity)
{
    if (area == NULL || data == NULL || capacity == 0) {
        errno = EINVAL;
        return -1;
    }
    if (wait_sem(&area->ready) == -1) {
        return -1;
    }

    uint32_t header;
    memcpy(&header, area->frame, IPC_HEADER_BYTES);
    size_t length = ntohl(header);
    int error = 0;
    if (length > IPC_MAX_PAYLOAD_BYTES) {
        error = EPROTO;
    } else if (length > capacity) {
        error = EMSGSIZE;
    } else if (length != 0) {
        /* Alan serbest birakilmadan once yerel tampona kopyala. */
        memcpy(data, area->frame + IPC_HEADER_BYTES, length);
    }

    if (sem_post(&area->empty) == -1) {
        return -1;
    }
    if (error != 0) {
        errno = error;
        return -1;
    }
    return (ssize_t)length;
}

int ipc_shm_detach(ipc_shm_t *area)
{
    return munmap(area, sizeof *area);
}

int ipc_shm_destroy(ipc_shm_t *area, const char *name)
{
    int error = 0;
    if (sem_destroy(&area->ready) == -1) {
        error = errno;
    }
    if (sem_destroy(&area->empty) == -1 && error == 0) {
        error = errno;
    }
    if (ipc_shm_detach(area) == -1 && error == 0) {
        error = errno;
    }
    if (shm_unlink(name) == -1 && error == 0) {
        error = errno;
    }
    if (error != 0) {
        errno = error;
        return -1;
    }
    return 0;
}
