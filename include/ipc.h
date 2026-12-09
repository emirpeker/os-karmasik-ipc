#ifndef IPC_H
#define IPC_H

enum {
    // Başlık, veri uzunluğunu ağ bayt sırasında 32 bit olarak taşır.
    IPC_HEADER_BYTES = 4,
    IPC_MAX_FRAME_BYTES = 1000,
    IPC_MAX_PAYLOAD_BYTES = IPC_MAX_FRAME_BYTES - IPC_HEADER_BYTES
};

#endif
