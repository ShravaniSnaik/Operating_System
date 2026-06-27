#include "global.h"

CarType foo;
CarType bar;

CarType *current_car;

int *PSTAT;
int *WSTAT;
int *WINFO;

int production_done = 0;

pthread_mutex_t mtx;

pthread_barrier_t bop;
pthread_barrier_t eop;

pthread_cond_t *cnd;