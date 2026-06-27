#ifndef GLOBAL_H
#define GLOBAL_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>

// macros
#define ALLOCATE 0
#define RELEASE 1
#define QUIT 2

#define ACTIVE 0
#define EXITED 1

// system size
extern int n, m, r;

// resource vectors
extern int *total;
extern int *available;

// matrices
extern int **allocation;
extern int **request;
extern int **release;

// request handling
extern int req_type; // 0 allocate, 1 release, 2 quit
extern int req_from;

// worker state
extern int *status; // 0 ACTIVE, 1 EXITED
extern int *work;
extern int *finish;
extern int nactive;

// waiting queue
extern int *RQ;
extern int rq_front, rq_rear, rq_size;

// mutexes
extern pthread_mutex_t r_mtx;
extern pthread_mutex_t s_mtx;
extern pthread_mutex_t a_mtx;
extern pthread_mutex_t *w_mtx;

// condition variables
extern pthread_cond_t scnd;
extern pthread_cond_t acnd;
extern pthread_cond_t *wcnd;

// function declarations
void init_queue(int capacity);
int is_empty();
int is_full();
void enqueue(int worker_id);
int dequeue();
int front();

#endif