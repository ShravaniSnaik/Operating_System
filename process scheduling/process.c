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

pid_t manager, timer;
volatile sig_atomic_t interrupted = 0;
int local_time = 0;
int cpu_burst[11];
int io_burst[10];
int serial, priority, arrival;
int curr_cpu_b = 0;
int curr_io_b = 0;
int curr_q = 0;
int quantum = 0;
int first_run = 1;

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
};

int shm_rq, shm_pcb, shm_t;
int *RQ;
struct pcb *PCB;
struct timer *T;
int sem_rq, sem_pcb, sem_t, sem_sync;

#define FRONT_INDEX max_process
#define REAR_INDEX (max_process + 1)
#define COUNT_INDEX (max_process + 2)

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

void enqueue(int s)
{
    P(sem_rq);
    int rear = RQ[REAR_INDEX];
    RQ[rear] = s;
    RQ[REAR_INDEX] = (rear + 1) % max_process;
    RQ[COUNT_INDEX]++;
    V(sem_rq);
}

int dequeue()
{
    P(sem_rq);
    if (RQ[COUNT_INDEX] == 0)
    {
        V(sem_rq);
        return -1;
    }
    int front = RQ[FRONT_INDEX];
    int s = RQ[front];
    RQ[FRONT_INDEX] = (front + 1) % max_process;
    RQ[COUNT_INDEX]--;
    V(sem_rq);
    return s;
}

void schedule_next()
{
    int next = dequeue();

    if (next == -1)
    {
        P(sem_t);
        T->current_running_process = -1;
        T->next_interrupt_time = -1;
        V(sem_t);
        printf("[%d] CPU goes idle\n", local_time);
        return;
    }

    P(sem_pcb);
    int next_priority = PCB[next].priority;
    int base_quantum = (next_priority == 0) ? 10 : (next_priority == 1) ? 5
                                                                        : 2;

    int quantum_to_use = base_quantum;

    P(sem_t);
    if (next == T->interrupted_pid && T->remaining_quantum > 0)
    {
        quantum_to_use = T->remaining_quantum;
        printf("[%d] Process %d: Continuing with remaining quantum %d\n",
               local_time, next, quantum_to_use);
        T->interrupted_pid = -1;
        T->remaining_quantum = 0;
    }
    V(sem_t);

    PCB[next].state = 1; 
    V(sem_pcb);

    P(sem_t);
    T->current_running_process = next;
    T->next_interrupt_time = T->global_time + quantum_to_use;
    int interrupt_time = T->next_interrupt_time;
    V(sem_t);

    if (next == serial)
    {
        curr_q = quantum_to_use;
    }

    printf("[%d] Process %d: Scheduled to run from time %d to %d (quantum=%d)\n",
           local_time, next, local_time, interrupt_time - 1, quantum_to_use);
}

void timer_interrupt_handler(int signo)
{
    interrupted = 1;
}

void terminate()
{
    printf("[%d] Process %d: Exiting\n", local_time, serial);
    P(sem_pcb);
    PCB[serial].state = 3; 
    V(sem_pcb);

    P(sem_t);
    if (T->current_running_process == serial)
    {
        T->current_running_process = -1;
        T->next_interrupt_time = -1;

        if (T->interrupted_pid == serial)
        {
            T->interrupted_pid = -1;
            T->remaining_quantum = 0;
        }

        V(sem_t);
        schedule_next();
    }
    else
    {
        V(sem_t);
    }

    shmdt(RQ);
    shmdt(PCB);
    shmdt(T);
    printf("[%d] Process %d: Exiting\n", local_time, serial);
    exit(0);
}

void io_complete()
{
    printf("[%d] Process %d: IO burst %d complete\n", local_time, serial, curr_io_b);
    curr_io_b++;

    P(sem_pcb);
    PCB[serial].state = 0; 
    V(sem_pcb);

    enqueue(serial);

    P(sem_t);
    int cpu_idle = (T->current_running_process == -1);
    V(sem_t);

    if (cpu_idle)
    {
        schedule_next();
        P(sem_t);
        int new_running = T->current_running_process;
        V(sem_t);

        if (new_running == serial)
        {
            
            cpu_burst[curr_cpu_b]--;
            if (cpu_burst[curr_cpu_b] >= 0)
                printf("process %d local_time %d remaining cpu burst %d\n",
                       serial, local_time, cpu_burst[curr_cpu_b]);

            if (cpu_burst[curr_cpu_b] < 0)
            {
                printf("[%d] Process %d: CPU burst %d complete\n",
                       local_time, serial, curr_cpu_b);
                curr_cpu_b++;

                if (curr_cpu_b < 11)
                {
                    P(sem_pcb);
                    PCB[serial].state = 2;
                    V(sem_pcb);
                    printf("[%d] Process %d: Starting IO burst %d\n",
                           local_time, serial, curr_io_b);

                    P(sem_t);
                    T->current_running_process = -1;
                    T->next_interrupt_time = -1;
                    V(sem_t);

                    schedule_next();
                }
                else
                {
                    terminate();
                }
            }
        }
    }
}

int main(int argc, char *argv[])
{
    signal(SIGUSR1, timer_interrupt_handler);
    signal(SIGINT, terminate);

    if (argc != 25)
    {
        exit(1);
    }

   
    serial = atoi(argv[1]);
    arrival = atoi(argv[2]);
    priority = atoi(argv[3]);

    int cpu_idx = 0, io_idx = 0;
    for (int i = 4; i < 25; i++)
    {
        if ((i - 4) % 2 == 0)
            cpu_burst[cpu_idx++] = atoi(argv[i]);
        else
            io_burst[io_idx++] = atoi(argv[i]);
    }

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

    
    if (priority == 0)
        quantum = 10;
    else if (priority == 1)
        quantum = 5;
    else
        quantum = 2;
    curr_q = quantum;

    printf("[%d] Process %d: Arrival with priority = %d\n", arrival, serial, priority);

    
    P(sem_pcb);
    PCB[serial].pid = getpid();
    PCB[serial].state = 0; 
    PCB[serial].priority = priority;
    V(sem_pcb);

    if (serial == 0)
    {
        printf("[Process 0] Starting timer...\n");
        V(sem_sync); 
    }

    
    enqueue(serial);
    schedule_next();

    struct sembuf wait_zero = {0, 0, 0};
    int last_time = -1;

    while (1)
    {

        semop(sem_sync, &wait_zero, 1);

        P(sem_t);
        local_time = T->global_time;
        int current_running = T->current_running_process;
        int interrupt_time = T->next_interrupt_time;
        V(sem_t);
        

        if (current_running == -1)
        {
            P(sem_pcb);
            if (PCB[serial].state == 1)
            {
              
                PCB[serial].state = 0; 
                enqueue(serial);
               
            }
            V(sem_pcb);

            if (RQ[COUNT_INDEX] > 0)
            {
                schedule_next();
                continue;
            }
        }
        if (local_time == last_time)
        {
            usleep(D * 1000);
            continue;
        }
        last_time = local_time;

        if (current_running != -1 && current_running != serial)
        {
            P(sem_pcb);
            int other_state = PCB[current_running].state;
            V(sem_pcb);

            if (other_state == 3)
            { 
                P(sem_t);
                if (T->current_running_process == current_running)
                {
                    T->current_running_process = -1;
                    T->next_interrupt_time = -1;

                    if (T->interrupted_pid == current_running)
                    {
                        T->interrupted_pid = -1;
                        T->remaining_quantum = 0;
                    }
                }
                V(sem_t);

                schedule_next();

                P(sem_t);
                current_running = T->current_running_process;
                V(sem_t);
            }
        }
        if (local_time == interrupt_time && current_running == serial)
        {
            printf("[%d] Process %d: Interrupted by timer - \n",
                   local_time, serial);

            P(sem_t);
            int remaining = T->next_interrupt_time - T->global_time;
            T->interrupted_pid = serial;
            T->remaining_quantum = remaining;
            V(sem_t);

            P(sem_pcb);
            PCB[serial].state = 0;
            V(sem_pcb);

            enqueue(serial);

            schedule_next();

            P(sem_t);
            int new_running = T->current_running_process;
            V(sem_t);

            if (new_running == serial)
            {
                
                cpu_burst[curr_cpu_b]--;
                if (cpu_burst[curr_cpu_b] >= 0)
                    printf("process %d local_time %d remaining cpu burst %d\n",
                           serial, local_time, cpu_burst[curr_cpu_b]);

                if (cpu_burst[curr_cpu_b] < 0)
                {
                    printf("[%d] Process %d: CPU burst %d complete\n",
                           local_time, serial, curr_cpu_b);
                    curr_cpu_b++;

                    if (curr_cpu_b < 11)
                    {
                        // Go to IO
                        P(sem_pcb);
                        PCB[serial].state = 2;
                        V(sem_pcb);
                        printf("[%d] Process %d: Starting IO burst %d\n",
                               local_time, serial, curr_io_b);

                        P(sem_t);
                        T->current_running_process = -1;
                        T->next_interrupt_time = -1;
                        V(sem_t);

                        schedule_next();
                    }
                    else
                    {
                        terminate();
                    }
                }
            }

            continue;
        }

        P(sem_pcb);
        int state = PCB[serial].state;
        V(sem_pcb);

        if (state == 1 && current_running == serial)
        {
            cpu_burst[curr_cpu_b]--;
            if (cpu_burst[curr_cpu_b] >= 0)
                printf("process %d local_time %d remaining cpu burst %d\n",
                       serial, local_time, cpu_burst[curr_cpu_b]);

            if (cpu_burst[curr_cpu_b] < 0)
            {
                printf("[%d] Process %d: CPU burst %d complete\n",
                       local_time, serial, curr_cpu_b);
                curr_cpu_b++;

                if (curr_cpu_b < 11)
                {
                    // Go to IO
                    P(sem_pcb);
                    PCB[serial].state = 2;
                    V(sem_pcb);
                    printf("[%d] Process %d: Starting IO burst %d\n",
                           local_time, serial, curr_io_b);

                    P(sem_t);
                    T->current_running_process = -1;
                    T->next_interrupt_time = -1;
                    V(sem_t);

                    schedule_next();
                    continue;
                }
                else
                {
                    terminate();
                }
            }
        }
        else if (state == 2)
        {
            io_burst[curr_io_b]--;

            if (io_burst[curr_io_b] == 0)
            {
                io_complete();
            }
        }

       
        usleep(D * 1000);
    }

    terminate();
    return 0;
}
