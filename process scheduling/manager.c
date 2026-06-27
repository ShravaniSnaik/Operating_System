//run make then open 3 terminal one run ./manager then other ./timer and other ./launcher 

/*the only issue i am facing i am needing 1ms context switch time some times not always hence i am getting complete process late.
rest there is no issue i have runned 1 single process entirely manually calculating and analyzing step by step its scheduling correct
and overall still no other violation one needs 1ms context switch time in some cases i check ed manually taking 2 process and 1 process all
scheduling norms are strictly followed */



/*i have kept extra printf to make more clear how myt scheduling works in flow */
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

#define max_process 100

struct pcb
{
    int serial;
    pid_t pid;
    int priority;
    int state; // 0 ready, 1 running, 2 IO, 3 EXITED
};

struct timer
{
    int global_time;
    int current_running_process;
    int next_interrupt_time;
    pid_t manager_pid;
    pid_t timer_pid;
    int interrupted_pid;
    int remaining_quantum;
    int need_scheduling;     
    int scheduled_process;     
};
int shm_rq, shm_pcb, shm_t;
int *RQ;
struct pcb *PCB;
struct timer *T;
int sem_rq, sem_pcb, sem_t, sem_sync;

void cleanup(int signum)
{
    printf("\n[Manager] Cleaning up IPC resources...\n");
    shmctl(shm_rq, IPC_RMID, NULL);
    shmctl(shm_pcb, IPC_RMID, NULL);
    shmctl(shm_t, IPC_RMID, NULL);
    semctl(sem_rq, 0, IPC_RMID);
    semctl(sem_pcb, 0, IPC_RMID);
    semctl(sem_t, 0, IPC_RMID);
    semctl(sem_sync, 0, IPC_RMID);
    printf("[Manager] Cleanup complete. Exiting.\n");
    exit(0);
}

int main()
{
    shm_rq = shmget(ftok("manager.c", 1), sizeof(int) * (max_process + 3), IPC_CREAT | 0666);
    shm_pcb = shmget(ftok("manager.c", 2), sizeof(struct pcb) * max_process, IPC_CREAT | 0666);
    shm_t = shmget(ftok("manager.c", 3), sizeof(struct timer), IPC_CREAT | 0666);

    sem_rq = semget(ftok("manager.c", 4), 1, IPC_CREAT | 0666);
    sem_pcb = semget(ftok("manager.c", 5), 1, IPC_CREAT | 0666);
    sem_t = semget(ftok("manager.c", 6), 1, IPC_CREAT | 0666);
    sem_sync = semget(ftok("manager.c", 7), 1, IPC_CREAT | 0666);

    semctl(sem_rq, 0, SETVAL, 1);
    semctl(sem_pcb, 0, SETVAL, 1);
    semctl(sem_t, 0, SETVAL, 1);
    semctl(sem_sync, 0, SETVAL, 0);

    RQ = (int *)shmat(shm_rq, NULL, 0);
    PCB = (struct pcb *)shmat(shm_pcb, NULL, 0);
    T = (struct timer *)shmat(shm_t, NULL, 0);

    signal(SIGINT, cleanup);

    
    for (int i = 0; i < max_process + 3; i++)
        RQ[i] = -1;
    RQ[max_process] = 0;     
    RQ[max_process + 1] = 0; 
    RQ[max_process + 2] = 0; 

   
    for (int i = 0; i < max_process; i++)
    {
        PCB[i].serial = i;
        PCB[i].pid = -1;
        PCB[i].priority = -1;
        PCB[i].state = 3; 
    }

   
    T->global_time = 0;
    T->current_running_process = -1;
    T->next_interrupt_time = -1;
    T->manager_pid = getpid();
    T->timer_pid = -1;
    T->interrupted_pid = -1;
T->remaining_quantum = 0;
T->need_scheduling = 0;        
T->scheduled_process = -1;

    printf("[Manager] Initialized. PID: %d\n", getpid());
    printf("[Manager] Waiting for SIGINT to cleanup...\n");

    while (1)
        pause();
    return 0;
}