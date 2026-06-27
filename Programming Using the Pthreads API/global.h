#ifndef GLOBAL_H
#define GLOBAL_H

#include <pthread.h>

#define PENDING 0
#define DONE 1

#define START 0
#define WORKING 1
#define WAITING 2
#define W_DONE 3

typedef struct
{
    int N;
    int M;

    int **dep;
    int *dep_cnt;

    int **pre;
    int *pre_cnt;

    int **todo;
    int *todo_cnt;

} CarType;

extern CarType foo;
extern CarType bar;
extern CarType *current_car;

extern int *PSTAT;
extern int *WSTAT;
extern int *WINFO;

extern int production_done;

extern pthread_mutex_t mtx;

extern pthread_barrier_t bop;
extern pthread_barrier_t eop;

extern pthread_cond_t *cnd;

#endif