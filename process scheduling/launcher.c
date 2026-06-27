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
 int local_time = 0;
pid_t manager, timer;
int serial = 0;

struct pcb {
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

#define FRONT_INDEX max_process
#define REAR_INDEX (max_process + 1)
#define COUNT_INDEX (max_process + 2)

void P(int s) { struct sembuf b = {0, -1, 0}; semop(s, &b, 1); }
void V(int s) { struct sembuf b = {0, 1, 0}; semop(s, &b, 1); }

void terminate() {
    printf("[Launcher] All processes exited, cleaning up...\n");
    
  
    if (timer > 0) kill(timer, SIGINT);
    if (manager > 0) kill(manager, SIGINT);
    
  
    shmdt(RQ); 
    shmdt(PCB); 
    shmdt(T);
    
    printf("[Launcher] Done\n");
    exit(0);
}
void check_all_processes_exited() {
    int all_exited = 1;
    
    P(sem_pcb);
    for (int i = 0; i < serial; i++) {
        if (PCB[i].state != 3) { // Not EXITED
            all_exited = 0;
            break;
        }
    }
    V(sem_pcb);
    
    if (all_exited && serial > 0) {
        printf("[Launcher] All %d processes have exited\n", serial);
        terminate();
    }
}
int main() {
   
    
    shm_rq = shmget(ftok("manager.c", 1), sizeof(int)*(max_process+3), 0666);
    shm_pcb = shmget(ftok("manager.c", 2), sizeof(struct pcb)*max_process, 0666);
    shm_t = shmget(ftok("manager.c", 3), sizeof(struct timer), 0666);
    
    sem_rq = semget(ftok("manager.c", 4), 1, 0666);
    sem_pcb = semget(ftok("manager.c", 5), 1, 0666);
    sem_t = semget(ftok("manager.c", 6), 1, 0666);
    sem_sync = semget(ftok("manager.c", 7), 1, 0666);
    
    RQ = (int*)shmat(shm_rq, NULL, 0);
    PCB = (struct pcb*)shmat(shm_pcb, NULL, 0);
    T = (struct timer*)shmat(shm_t, NULL, 0);
    
    P(sem_t);
    manager = T->manager_pid;
    timer = T->timer_pid;
    V(sem_t);
    
    signal(SIGINT, terminate);
    
    FILE *fp = fopen("bursts10_input.txt", "r");
    if (!fp) { perror("File open failed"); return 1; }
    
    printf("[0] Launcher Ready\n");
    
    int arrival_time, priority;
    int bursts[24];
    
    while (1) {
        if (fscanf(fp, "%d", &arrival_time) != 1) break;
        if (arrival_time == -1) break;
        if (fscanf(fp, "%d", &priority) != 1) break;
        
        bursts[0] = serial;
        bursts[1] = arrival_time;
        bursts[2] = priority;
        for (int i = 3; i < 24; i++) {
            if (fscanf(fp, "%d", &bursts[i]) != 1) break;
        }
        
        
if (arrival_time > 0) {
    while (1) {
        usleep(D * 1000);
        
        struct sembuf wait_zero = {0, 0, 0};
        semop(sem_sync, &wait_zero, 1);
        
        P(sem_t);
        local_time = T->global_time;
        V(sem_t);
        
        if (local_time >= arrival_time) break;
    }
}
        
        pid_t child = fork();
        if (child == 0) {
            char *args[26];
            char temp[24][12];
            args[0] = "./process";
            for (int i = 0; i < 24; i++) {
                sprintf(temp[i], "%d", bursts[i]);
                args[i+1] = temp[i];
            }
            args[25] = NULL;
            execvp("./process", args);
            perror("exec failed");
            exit(1);
        } else {
            P(sem_pcb);
            PCB[serial].serial = serial;
            PCB[serial].priority = priority;
            PCB[serial].pid = child;
            PCB[serial].state = 0; 
            V(sem_pcb);
            serial++;
            usleep(10000); 
        }
    }
    
    fclose(fp);
    printf("[Launcher] All processes launched. Monitoring for completion...\n");
    
    while (1) {
        check_all_processes_exited();
        
        usleep(100000); 
    }
    
    return 0;
}
    