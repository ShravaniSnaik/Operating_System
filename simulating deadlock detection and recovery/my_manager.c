#include <stdio.h>
#include <stdlib.h>

#include <string.h>  /* Needed for strcpy() */
#include <time.h>    /* Needed for time() to seed the RNG */
#include <unistd.h>  /* Needed for sleep() and usleep() */
#include <pthread.h> /* Needed for all pthread library calls */
#include "global.c"
#include "my_worker.c"
#include "my_dhandler.c"

static void print_wait_queue(void)
{
    printf("Workers waiting: ( ");
    for (int i = 0; i < rq_size; i++)
    {
        int idx = (rq_front + i) % n;
        printf("%d ", RQ[idx]);
    }
    printf(")\n");
}

void manager_to_serve_queue()
{
    int size = rq_size;
    for (int i = 0; i < size; i++)
    {
        int id = dequeue();
        if (id < 0)
            break;
        int flag = 0;
        for (int j = 0; j < m; j++)
        {
            if (request[id][j] > available[j])
            {
                flag = 1;
                break;
            }
        }
        if (flag == 0)
        {
            printf("Worker %d granted pending request\n", id);
            for (int j = 0; j < m; j++)
            {
                available[j] -= request[id][j];
                allocation[id][j] += request[id][j];
                printf("%d ", request[id][j]);
                request[id][j] = 0;
            }

            printf("]\n");
            printf("AVAILABLE = [ ");
            for (int j = 0; j < m; j++)
                printf("%d ", available[j]);
            printf("]\n");

            /* Signal the granted worker.
               We must lock w_mtx[id] to avoid a lost wakeup:
               the worker holds w_mtx[id] while waiting on wcnd[id].  */
            pthread_mutex_lock(&w_mtx[id]);
            pthread_cond_signal(&wcnd[id]);
            pthread_mutex_unlock(&w_mtx[id]);
        }
        else
        {
            enqueue(id);
        }
    }
}
int main(int argc, char *argv[])
{
    if (argc < 4)
    {
        printf("enter the arguments\n");
        exit(1);
    }
    m = atoi(argv[1]);
    n = atoi(argv[2]);
    r = atoi(argv[3]);
    srand(time(NULL));

    // allocate memory
    total = (int *)malloc(sizeof(int) * m);
    available = (int *)malloc(sizeof(int) * m);
    work = (int *)malloc(sizeof(int) * m);
    finish = (int *)malloc(sizeof(int) * n);
    allocation = (int **)malloc(sizeof(int *) * n);
    request = (int **)malloc(sizeof(int *) * n);
    release = (int **)malloc(sizeof(int *) * n);

    for (int i = 0; i < n; i++)
    {
        allocation[i] = (int *)malloc(sizeof(int) * m);
        request[i] = (int *)malloc(sizeof(int) * m);
        release[i] = (int *)malloc(sizeof(int) * m);
    }

    status = (int *)malloc(sizeof(int) * n);

    // queue
    init_queue(n);

    // initialize TOTAL and AVAILABLE
    printf("TOTAL = [ ");
    for (int j = 0; j < m; j++)
    {
        total[j] = 8 + rand() % 25; // 8–32
        available[j] = total[j];
        printf("%d ", total[j]);
    }
    printf("]\n");

    // initialize matrices
    for (int i = 0; i < n; i++)
    {
        status[i] = ACTIVE;

        for (int j = 0; j < m; j++)
        {
            allocation[i][j] = 0;
            request[i][j] = 0;
            release[i][j] = 0;
        }
    }

    nactive = n;

    // mutex init
    pthread_mutex_init(&r_mtx, NULL);
    pthread_mutex_init(&s_mtx, NULL);
    pthread_mutex_init(&a_mtx, NULL);

    // worker-specific mutex + cond
    w_mtx = (pthread_mutex_t *)malloc(sizeof(pthread_mutex_t) * n);
    wcnd = (pthread_cond_t *)malloc(sizeof(pthread_cond_t) * n);

    for (int i = 0; i < n; i++)
    {
        pthread_mutex_init(&w_mtx[i], NULL);
        pthread_cond_init(&wcnd[i], NULL);
    }

    pthread_cond_init(&scnd, NULL);
    pthread_cond_init(&acnd, NULL);

    // threads initialisation and allocation

    pthread_t *workers;
    pthread_t dl_thread;

    // allocate worker thread array
    workers = (pthread_t *)malloc(sizeof(pthread_t) * n);

    // create worker threads
    for (int i = 0; i < n; i++)
    {
        int *id = (int *)malloc(sizeof(int));
        *id = i;

        pthread_create(&workers[i], NULL, worker, id);
    }

    pthread_create(&dl_thread, NULL, dlhandler, NULL);

    while (1)
    {
        pthread_mutex_lock(&s_mtx);
        pthread_cond_wait(&scnd, &s_mtx);
        pthread_mutex_unlock(&s_mtx);

        if (req_type == QUIT)
            break;

        if (req_type == RELEASE)
        {
            for (int i = 0; i < m; i++)
            {
                available[i] += release[req_from][i];
                allocation[req_from][i] -= release[req_from][i];
                release[req_from][i] = 0;
            }
            printf("AVAILABLE = [ ");
            for (int i = 0; i < m; i++)
                printf("%d ", available[i]);
            printf("]\n");
            // check if now can satsfy any process
            manager_to_serve_queue();
            print_wait_queue();

            pthread_mutex_lock(&a_mtx);
            pthread_cond_signal(&acnd);
            pthread_mutex_unlock(&a_mtx);
        }
        else if (req_type == ALLOCATE)
        {
            int flag = 0;
            for (int i = 0; i < m; i++)
            {
                if (request[req_from][i] > available[i])
                {
                    flag = 1;
                    break;
                }
            }

            if (flag == 0)
            {
                printf("Worker %d granted request\n", req_from);

                for (int i = 0; i < m; i++)
                {
                    available[i] -= request[req_from][i];
                    allocation[req_from][i] += request[req_from][i];
                    request[req_from][i] = 0;
                }
                printf("AVAILABLE = [ ");
                for (int i = 0; i < m; i++)
                    printf("%d ", available[i]);
                printf("]\n");

                pthread_mutex_lock(&a_mtx);
                pthread_cond_signal(&acnd);
                pthread_mutex_unlock(&a_mtx);

                /* Now signal grant */
                pthread_mutex_lock(&w_mtx[req_from]);
                pthread_cond_signal(&wcnd[req_from]);
                pthread_mutex_unlock(&w_mtx[req_from]);
            }
            else
            {
                printf("Worker %d has to wait\n", req_from);
                enqueue(req_from);

                print_wait_queue();

                pthread_mutex_lock(&a_mtx);
                pthread_cond_signal(&acnd);
                pthread_mutex_unlock(&a_mtx);
            }
        }
    }

    // wait for all worker threads
    for (int i = 0; i < n; i++)
    {
        pthread_join(workers[i], NULL);
    }

    // wait for deadlock handler thread
    pthread_join(dl_thread, NULL);
    /* ---- Cleanup ---- */
    for (int i = 0; i < n; i++)
    {
        free(allocation[i]);
        free(request[i]);
        free(release[i]);
        pthread_mutex_destroy(&w_mtx[i]);
        pthread_cond_destroy(&wcnd[i]);
    }
    free(allocation);
    free(request);
    free(release);
    free(total);
    free(available);
    free(work);
    free(finish);
    free(status);
    free(workers);
    free(w_mtx);
    free(wcnd);
    free(RQ);

    pthread_mutex_destroy(&r_mtx);
    pthread_mutex_destroy(&s_mtx);
    pthread_mutex_destroy(&a_mtx);
    pthread_cond_destroy(&scnd);
    pthread_cond_destroy(&acnd);

    printf("bye bye all work done\n");
    return 0;
}