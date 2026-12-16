#ifndef IPC_SHM_H
#define IPC_SHM_H

#include <stddef.h>
#include <sys/types.h>

/* Ana surec olusturur; isciler fork() ile ayni eslemeyi devralir. */
typedef struct ipc_shm ipc_shm_t;

/* name: / ile baslayan benzersiz POSIX shared memory adi. */
ipc_shm_t *ipc_shm_create(const char *name);

/* Basarida 0, hatada -1. Bos veri normal mesaj olarak kabul edilmez. */
int ipc_shm_send(ipc_shm_t *area, const void *data, size_t length);

/* Sadece shared memory icin sifir uzunluklu kapanis isareti. */
int ipc_shm_send_eof(ipc_shm_t *area);

/* Veri bayti sayisi, kapanista 0, hatada -1.
 * Hedef tampon kucukse mesaj tuketilir, EMSGSIZE doner. */
ssize_t ipc_shm_receive(ipc_shm_t *area, void *data, size_t capacity);

/* Isciler yalnizca kendi bellek eslemelerini kaldirir. */
int ipc_shm_detach(ipc_shm_t *area);

/* Ana surec, iki isci de ciktiktan sonra cagirir. */
int ipc_shm_destroy(ipc_shm_t *area, const char *name);

#endif
