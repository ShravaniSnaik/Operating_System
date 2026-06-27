#include <stdio.h>
#include <stdlib.h>

#include <string.h>  /* Needed for strcpy() */
#include <time.h>    /* Needed for time() to seed the RNG */
#include <unistd.h>  /* Needed for sleep() and usleep() */
#include <pthread.h> /* Needed for all pthread library calls */
#include "global.h"
void *worker(void *arg)
{
    int w;
    // pthread_t tid;

    w = *(int *)arg;
    // tid = pthread_self();

    // printf("\t\t\t\t\t(%d) [%lu] running\n", w, tid);

    while (1)
    {
        pthread_barrier_wait(&bop);

        if (production_done)
            break;

        int parts_assigned = current_car->todo_cnt[w];
        int *list = current_car->todo[w];

        for (int i = 0; i < parts_assigned; i++)
        {
            int *req = current_car->pre[list[i]];

            pthread_mutex_lock(&mtx);

            WSTAT[w] = WORKING;
            WINFO[w] = list[i];

            for (int j = 0; j < current_car->pre_cnt[list[i]];)
            {
                if (PSTAT[req[j]] == DONE)
                {
                    j++;
                    continue;
                }
                for (int i = 0; i < w; i++)
                    printf("         ");
                printf("waits %d\n", req[j]);

                WSTAT[w] = WAITING;
                pthread_cond_wait(&cnd[w], &mtx);
                for (int i = 0; i < w; i++)
                    printf("         ");
                printf("Wake up\n");
            }

            PSTAT[list[i]] = DONE;
            for (int i = 0; i < w; i++)
                printf("         ");
            printf("part %d\n", list[i]);

            for (int j = 0; j < current_car->dep_cnt[list[i]]; j++)
            {
                int q = current_car->dep[list[i]][j];
                int worker_to_wake = -1;

                for (int k = 0; k < current_car->M; k++)
                {
                    for (int t = 0; t < current_car->todo_cnt[k]; t++)
                    {
                        if (current_car->todo[k][t] == q)
                        {
                            worker_to_wake = k;
                            break;
                        }
                    }
                }

                if (worker_to_wake != -1)
                {
                    if (WSTAT[worker_to_wake] == WAITING &&
                        WINFO[worker_to_wake] == q)
                    {
                        pthread_cond_signal(&cnd[worker_to_wake]);
                    }
                }
            }

            pthread_mutex_unlock(&mtx);
        }

        pthread_mutex_lock(&mtx);
        WSTAT[w] = W_DONE;
        for (int i = 0; i < w; i++)
            printf("         ");
        printf("All done\n");
        pthread_mutex_unlock(&mtx);

        pthread_barrier_wait(&eop);
    }

    pthread_exit(NULL);
}