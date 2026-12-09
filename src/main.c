#include <stdio.h>

#include "ipc.h"

int main(void)
{
    printf("IPC başlangıç programı hazır. Çerçeve %d bayt, veri en çok %d bayt.\n",
           IPC_MAX_FRAME_BYTES, IPC_MAX_PAYLOAD_BYTES);
    return 0;
}
