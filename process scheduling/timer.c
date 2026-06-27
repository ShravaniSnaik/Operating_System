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

#define D 25
#define d 5
#define max_process 100

struct pcb
{
    int serial;
    pid_t pid;
    int priority;
    int state;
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

void P(int s)
{
    struct sembuf b = {0, -1, 0};
    semop(s, &b, 1);
}
void V(int s)
{
    struct sembuf b = {0, 1, 0};
    semop(s, &b, 1);
}

void handler(int sig)
{
    shmdt(RQ);
    shmdt(PCB);
    shmdt(T);
    printf("[Timer] Exiting\n");
    exit(0);
}

int main()
{
    shm_rq = shmget(ftok("manager.c", 1), sizeof(int) * (max_process + 3), 0666);
    shm_pcb = shmget(ftok("manager.c", 2), sizeof(struct pcb) * max_process, 0666);
    shm_t = shmget(ftok("manager.c", 3), sizeof(struct timer), 0666);

    sem_rq = semget(ftok("manager.c", 4), 1, 0666);
    sem_pcb = semget(ftok("manager.c", 5), 1, 0666);
    sem_t = semget(ftok("manager.c", 6), 1, 0666);
    sem_sync = semget(ftok("manager.c", 7), 1, 0666);

    RQ = (int *)shmat(shm_rq, NULL, 0);
    PCB = (struct pcb *)shmat(shm_pcb, NULL, 0);
    T = (struct timer *)shmat(shm_t, NULL, 0);

    P(sem_t);
    T->timer_pid = getpid();
    T->global_time = 0;
    V(sem_t);

    signal(SIGINT, handler);

    printf("[Timer] Started. Waiting for first process...\n");

    struct sembuf wait_for_start = {0, 0, 0};
    semop(sem_sync, &wait_for_start, 1);

    printf("[Timer] First process started. Beginning simulation.\n");

    
    P(sem_sync);
    usleep(d * 1000);
    V(sem_sync);

    while (1)
    {
        
        usleep(D * 1000);

       
        usleep(d * 1000);

        
        P(sem_sync);

        
        P(sem_t);
        T->global_time++;
        int current_time = T->global_time;
        int running = T->current_running_process;
        int interrupt_time = T->next_interrupt_time;
        V(sem_t);

        
        if (current_time == interrupt_time && running != -1)
        {
            P(sem_pcb);
            if (PCB[running].pid > 0)
                kill(PCB[running].pid, SIGUSR1);
            V(sem_pcb);
        }

        
        usleep(d * 1000);
        V(sem_sync);
    }
    return 0;
}