#include "global.h"

// system size
int n, m, r;

// resource vectors
int *total;
int *available;

// matrices
int **allocation;
int **request;
int **release;

// request handling
int req_type;
int req_from;

// worker state
int *status;
int *work;
int *finish;
int nactive;

// waiting queue
int *RQ;
int rq_front, rq_rear, rq_size;

// mutexes
pthread_mutex_t r_mtx;
pthread_mutex_t s_mtx;
pthread_mutex_t a_mtx;
pthread_mutex_t *w_mtx;

// condition variables
pthread_cond_t scnd;
pthread_cond_t acnd;
pthread_cond_t *wcnd;

// initialize queue
void init_queue(int capacity)
{
    RQ = (int *)malloc(sizeof(int) * capacity);
    rq_front = 0;
    rq_rear = -1;
    rq_size = 0;
}

// check empty
int is_empty()
{
    return (rq_size == 0);
}

// check full
int is_full()
{
    return (rq_size == n);
}

// enqueue
void enqueue(int worker_id)
{
    if (is_full())
    {
        printf("Queue full! Cannot enqueue\n");
        return;
    }

    rq_rear = (rq_rear + 1) % n;
    RQ[rq_rear] = worker_id;
    rq_size++;
}

// dequeue
int dequeue()
{
    if (is_empty())
    {
        return -1;
    }

    int id = RQ[rq_front];
    rq_front = (rq_front + 1) % n;
    rq_size--;

    return id;
}

// front element
int front()
{
    if (is_empty())
        return -1;

    return RQ[rq_front];
}