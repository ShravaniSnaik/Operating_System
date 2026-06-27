#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>
/*make
./manager
./demon &
./nomad &*/

void P(int semid, int semnum)
{
    struct sembuf op;

    op.sem_num = semnum; // tells which sem in set
    op.sem_op = -1;      // sem=sem-1;
    op.sem_flg = 0;

    semop(semid, &op, 1); // 1 is number of operation
}

void V(int semid, int semnum)
{
    struct sembuf op;

    op.sem_num = semnum;
    op.sem_op = 1; // sem=sem+1;
    op.sem_flg = 0;

    semop(semid, &op, 1);
}
// In conda.h
struct conda_t
{
    int semid;
    int shmid;
    int *count; // Store pointer to count in the structure
};

// In conda.c
struct conda_t conda_create(key_t shm_key, key_t sem_key)
{
    struct conda_t CV;
    CV.shmid = shmget(shm_key, sizeof(int), IPC_CREAT | 0666);
    CV.semid = semget(sem_key, 2, IPC_CREAT | 0666);
    return CV;
}

int *conda_init(struct conda_t *CV)
{
    CV->count = (int *)shmat(CV->shmid, NULL, 0);
    *(CV->count) = 0;
    semctl(CV->semid, 0, SETVAL, 1); // sem_mtx
    semctl(CV->semid, 1, SETVAL, 0); // sem_cnd
    return CV->count;
}

void conda_wait(struct conda_t *CV)
{
    (*(CV->count))++;
    V(CV->semid, 0);
    sleep(1);
    P(CV->semid, 1);
    P(CV->semid, 0);
    (*(CV->count))--;
}

void conda_signal(struct conda_t *CV)
{
    if (*(CV->count) > 0)
        V(CV->semid, 1);
}

void conda_broadcast(struct conda_t *CV)
{
    int n = *(CV->count);
    for (int i = 0; i < n; i++)
    {
        V(CV->semid, 1);
    }
}

void conda_lock(struct conda_t *CV)
{
    P(CV->semid, 0);
}

void conda_unlock(struct conda_t *CV)
{
    V(CV->semid, 0);
}