#ifndef IPC_SOCKET_H
#define IPC_SOCKET_H

#include <stddef.h>
#include <sys/types.h>

/* Başarıda 0, hatada -1. */
int ipc_socket_send(int fd, const void *data, size_t length);

/* Veri uzunluğu, temiz kapanışta 0, hatada -1. */
ssize_t ipc_socket_receive(int fd, void *data, size_t capacity);

#endif
