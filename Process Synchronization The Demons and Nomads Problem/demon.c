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
struct house *H;
struct conda_t CV;
int *count;

void child(int id)
{

    while (1)
    {
        conda_lock(&CV);

        printf("Demon %d arrives (D_CNT = %d, N_CNT = %d, state = %s)\n",
               id, H->demon_count, H->nomad_count,
               H->state == 0 ? "EMPTY" : H->state == 1 ? "N_INSIDE"
                                                       : "D_INSIDE");

        while (H->state == 1)
        {
            H->demon_wait_count++;
            printf("Demon %d waits (DW_CNT = %d)\n", id, H->demon_wait_count);

            conda_wait(&CV);

            H->demon_wait_count--;
        }

        H->demon_count++;

        if (H->demon_count == 1)
        {
            H->state = 2;
            printf("Demon %d enters [house empty] (D_CNT = %d, N_CNT = %d, state = D_INSIDE)\n",
                   id, H->demon_count, H->nomad_count);
        }
        else
        {
            printf("Demon %d enters [other demons present] (D_CNT = %d, N_CNT = %d, state = D_INSIDE)\n",
                   id, H->demon_count, H->nomad_count);
        }

        conda_unlock(&CV);

        usleep(1000000);

        conda_lock(&CV);

        H->demon_count--;

        printf("Demon %d leaves (D_CNT = %d, N_CNT = %d, state = %s)\n",
               id, H->demon_count, H->nomad_count,
               H->demon_count == 0 ? "EMPTY" : "D_INSIDE");

        if (H->demon_count == 0)
        {
            H->state = 0;

            if (H->nomad_wait_count > 0)
                conda_signal(&CV);
        }

        conda_unlock(&CV);

        usleep(4000000);
    }
}
int j, n;
void handler(int sig)
{
    for (int i = j + 1; i < n; i++)
    {
        wait(NULL);
    }
    shmdt(H);
    shmdt(count);
    exit(0);
}
int main()
{

    shm_house = shmget(ftok(".", 3), sizeof(struct house), 0666);
    H = (struct house *)shmat(shm_house, NULL, 0);

    key_t shm_key = ftok(".", 1);
    key_t sem_key = ftok(".", 2);

    CV.shmid = shmget(shm_key, sizeof(int), 0666);
    CV.semid = semget(sem_key, 2, 0666);

    count = (int *)shmat(CV.shmid, NULL, 0);
    n = 10;
    pid_t pid;
    for (int i = 0; i < n; i++)
    {

        pid = fork();
        if (pid == 0)
        {
            child(i);
            exit(0);
        }
    }
    signal(SIGINT, handler);
    j = 0;
    for (int i = 0; i < n; i++)
    {
        wait(NULL);
        j = i;
    }
}