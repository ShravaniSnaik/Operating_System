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
#include "conda.h"

struct house
{
    int state; // 0 empty,1 nomad inside,2 demon inside
    int demon_count;
    int nomad_count;
    int demon_wait_count;
    int nomad_wait_count;
};

int shm_house;

int main()
{
    key_t shm_key = ftok(".", 1);
    key_t sem_key = ftok(".", 2);
    struct conda_t CV = conda_create(shm_key, sem_key);
    int *count = conda_init(&CV);

    shm_house = shmget(ftok(".", 3), sizeof(struct house), IPC_CREAT | 0666);
    struct house *H = (struct house *)shmat(shm_house, NULL, 0);

    H->demon_count = 0;
    H->demon_wait_count = 0;
    H->nomad_count = 0;
    H->nomad_wait_count = 0;
    H->state = 0;
    while (1)
    {
        pause();
    }

    conda_destroy(&CV);
    shmctl(shm_house, IPC_RMID, NULL);
    return 0;
}
