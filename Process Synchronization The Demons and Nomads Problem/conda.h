#ifndef CONDA_H
#define CONDA_H

#include <sys/types.h>
#include <sys/ipc.h>

struct conda_t
{
    int semid;
    int shmid;
};

/* semaphore operations */
void P(int semid, int semnum);
void V(int semid, int semnum);

/* condition variable functions */
struct conda_t conda_create(key_t shm_key, key_t sem_key);
int *conda_init(struct conda_t *CV);

void conda_lock(struct conda_t *CV);
void conda_unlock(struct conda_t *CV);

void conda_wait(struct conda_t *CV);
void conda_signal(struct conda_t *CV);
void conda_broadcast(struct conda_t *CV);

void conda_destroy(struct conda_t *CV);

#endif