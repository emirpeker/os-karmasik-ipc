#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "ipc_socket.h"

int main(void)
{
    int sockets[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) == 0);

    char payload[997];
    char received[996];
    memset(payload, 'A', sizeof payload);

    assert(ipc_socket_send(sockets[0], payload, sizeof payload) == -1);
    assert(errno == EMSGSIZE);
    puts("997 bayt reddedildi.");

    assert(ipc_socket_send(sockets[0], payload, sizeof received) == 0);
    close(sockets[0]);

    assert(ipc_socket_receive(sockets[1], received, sizeof received) == 996);
    assert(memcmp(payload, received, sizeof received) == 0);
    puts("996 bayt eksiksiz alındı.");

    assert(ipc_socket_receive(sockets[1], received, sizeof received) == 0);
    close(sockets[1]);
    puts("Soket temiz kapandı.");

    return 0;
}
