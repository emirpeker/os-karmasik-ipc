#ifndef IPC_PIPE_H
#define IPC_PIPE_H

#include <stddef.h>
#include <sys/types.h>
#include "ipc.h"

//Başarılı: 0, hata: -1
int ipc_pipe_send(
    int fd,
    const void *data,
    size_t lenght
);

//Başarılı: veri uzunluğu, EOF: 0, hata: -1
ssize_t ipc_pipe_receive(
    int fd,
    void *data,
    size_t capacity
);

#endif