#include <stdio.h>
#include <stdlib.h>

#include <string.h>  /* Needed for strcpy() */
#include <time.h>    /* Needed for time() to seed the RNG */
#include <unistd.h>  /* Needed for sleep() and usleep() */
#include <pthread.h> /* Needed for all pthread library calls */
#include "global.h"

/*Responsibilities of manager.c

The manager thread must:

Read the input files

Prepare global data structures

Build graphs (dependency + prerequisite)

Create worker to-do lists

Initialize synchronization primitives

Create worker threads

Schedule car productions (f and b)

Use barriers to start/end each production

Wait for worker threads to finish

Destroy synchronization objects*/

void create_mutex(int M)
{

    pthread_mutex_init(&mtx, NULL);

    pthread_barrier_init(&bop, NULL, M + 1);
    pthread_barrier_init(&eop, NULL, M + 1);
    pthread_mutex_trylock(&mtx);
    pthread_mutex_unlock(&mtx);

    for (int i = 0; i < M; i++)
    {
        pthread_cond_init(&cnd[i], NULL);
    }
}

CarType read_initi(char *filename)
{
    FILE *fp = fopen(filename, "r");

    CarType car;

    fscanf(fp, "%d%d", &car.N, &car.M);

    int n = car.N;
    int m = car.M;

    car.dep = malloc(n * sizeof(int *));
    car.pre = malloc(n * sizeof(int *));
    car.todo = malloc(m * sizeof(int *));

    for (int i = 0; i < n; i++)
    {
        car.dep[i] = malloc(n * sizeof(int));
        car.pre[i] = malloc(n * sizeof(int));
    }

    for (int i = 0; i < m; i++)
        car.todo[i] = malloc(n * sizeof(int));

    car.dep_cnt = malloc(n * sizeof(int));
    car.pre_cnt = malloc(n * sizeof(int));
    car.todo_cnt = malloc(m * sizeof(int));

    for (int i = 0; i < n; i++)
    {
        car.dep_cnt[i] = 0;
        car.pre_cnt[i] = 0;
    }

    for (int i = 0; i < m; i++)
        car.todo_cnt[i] = 0;

    int part, worker, np;

    for (int i = 0; i < n; i++)
    {
        fscanf(fp, "%d%d", &part, &worker);

        int j = 0;

        while (1)
        {
            fscanf(fp, "%d", &np);

            if (np == -1)
                break;

            car.dep[part][j++] = np;

            car.pre[np][car.pre_cnt[np]++] = part;
        }

        car.dep_cnt[part] = j;

        car.todo[worker][car.todo_cnt[worker]++] = part;
    }

    fclose(fp);

    return car;
}
void print_worker_assignment(CarType car)
{
    printf("Worker assignment\n");

    for (int w = 0; w < car.M; w++)
    {
        printf("%d :", w);

        for (int j = 0; j < car.todo_cnt[w]; j++)
        {
            printf(" %d", car.todo[w][j]);
        }

        printf("\n");
    }
}
void print_dependencies(CarType car)
{
    printf("Dependencies\n");

    for (int i = 0; i < car.N; i++)
    {
        printf("%d ->", i);

        for (int j = 0; j < car.dep_cnt[i]; j++)
        {
            printf(" %d", car.dep[i][j]);
        }

        printf("\n");
    }
}
void print_prerequisites(CarType car)
{
    printf("Prerequisites\n");

    for (int i = 0; i < car.N; i++)
    {
        printf("%d <-", i);

        for (int j = 0; j < car.pre_cnt[i]; j++)
        {
            printf(" %d", car.pre[i][j]);
        }

        printf("\n");
    }
}
void print_car(CarType car, char *name)
{
    printf("+++ %s\n", name);

    print_dependencies(car);
    print_prerequisites(car);
    print_worker_assignment(car);
}
pthread_t *workers;

extern void *worker(void *arg);

void create_work_threads()
{
    pthread_attr_t attr;
    int i;

    int M = (foo.M > bar.M) ? foo.M : bar.M;

    workers = malloc(M * sizeof(pthread_t));

    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_JOINABLE);

    for (i = 0; i < M; i++)
    {
        WINFO[i] = i;

        if (pthread_create(&workers[i], &attr, worker, &WINFO[i]))
        {
            fprintf(stderr, "Manager: Unable to create worker thread\n");
            pthread_attr_destroy(&attr);
            exit(1);
        }

        printf("Worker %d created\n", i);
    }

    pthread_attr_destroy(&attr);
}
int manager_main(int argc, char *argv[])
{
    if (argc < 5)
    {
        printf("input arguments\n");
        exit(1);
    }
    foo = read_initi(argv[3]);
    bar = read_initi(argv[4]);

    print_car(foo, "Foocar");
    print_car(bar, "Barcar");

    int fcnt = atoi(argv[1]);
    int bcnt = atoi(argv[2]);
    int chance = 0;
    int M = (foo.M > bar.M) ? foo.M : bar.M;
    int N = (foo.N > bar.N) ? foo.N : bar.N;
    cnd = malloc(M * sizeof(pthread_cond_t));
    PSTAT = malloc(N * sizeof(int));
    WSTAT = malloc(M * sizeof(int));
    WINFO = malloc(M * sizeof(int));
    create_mutex(M);
    create_work_threads();
    while (fcnt != 0 || bcnt != 0)
    {

        if (chance == 0 && fcnt > 0)
        {
            current_car = &foo;
            printf("+++++production for foocars begins\n");
            fcnt--;
        }
        else if (bcnt > 0)
        {
            current_car = &bar;
            printf("+++++production for barcars begins\n");
            bcnt--;
        }
        printf("\n");

        for (int i = 0; i < M; i++)
        {
            printf("WORKER %-2d ", i);
        }

        printf("\n");

        for (int i = 0; i < M; i++)
        {
            printf("-------- ");
        }

        printf("\n");
        for (int i = 0; i < current_car->N; i++)
            PSTAT[i] = PENDING;

        for (int i = 0; i < M; i++)
            WSTAT[i] = START;
        pthread_barrier_wait(&bop);
        pthread_barrier_wait(&eop);
        chance = 1 - chance;
    }
    printf("all productions completed\n");
    production_done = 1;
    pthread_barrier_wait(&bop);
    for (int i = 0; i < M; i++)
        pthread_join(workers[i], NULL);

    pthread_mutex_destroy(&mtx);
    for (int i = 0; i < M; i++)
        pthread_cond_destroy(&cnd[i]);
    pthread_barrier_destroy(&bop);
    pthread_barrier_destroy(&eop);

    return 0;
}