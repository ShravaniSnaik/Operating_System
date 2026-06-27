#include "global.h"
#include "genvector.c"
void *worker(void *arg)
{
    int id = *(int *)arg;
    free(arg);
    int rtype = 0; // 0 for allocation 1 for request
    for (int k = 0; k < r; k++)
    {
        usleep(200000 + rand() % 300000); // 2–5 req/sec

        if (k == 0)
        {
            rtype = ALLOCATE;
        }
        else
        {
            int x = rand() % 3;
            if (x == 0)
                rtype = ALLOCATE;
            else
                rtype = RELEASE;
        }

        //  pthread_mutex_lock(&r_mtx);
        // pthread_mutex_lock(&w_mtx[id]);
        pthread_mutex_lock(&a_mtx);
        pthread_mutex_lock(&r_mtx);
        req_type = rtype;
        req_from = id;
        if (rtype == ALLOCATE)
        {

            while (!genallocationreq(total, allocation[id], request[id], m))
                ;
            printf("Worker %d makes allocation request [ ", id);
            for (int i = 0; i < m; i++)
                printf("%d ", request[id][i]);
            printf("]\n");
        }
        else
        {
            int has = 0;
            for (int i = 0; i < m; i++)
                has += allocation[id][i];
            if (has == 0)
            {
                /* nothing to release — convert to allocation */
                rtype = ALLOCATE;
                req_type = ALLOCATE;
                while (!genallocationreq(total, allocation[id], request[id], m))
                    ;
                printf("Worker %d makes allocation request [ ", id);
                for (int i = 0; i < m; i++)
                    printf("%d ", request[id][i]);
                printf("]\n");
            }
            else
            {
                while (!genreleasereq(allocation[id], release[id], m))
                    ;
                printf("Worker %d makes release request [ ", id);
                for (int i = 0; i < m; i++)
                    printf("%d ", release[id][i]);
                printf("]\n");
            }
        }
        if (rtype == ALLOCATE)
            pthread_mutex_lock(&w_mtx[id]);
        pthread_mutex_lock(&s_mtx);
        pthread_cond_signal(&scnd);
        pthread_mutex_unlock(&s_mtx);

        pthread_cond_wait(&acnd, &a_mtx);
        pthread_mutex_unlock(&a_mtx);

        pthread_mutex_unlock(&r_mtx);
        if (rtype == ALLOCATE)
        {
            // pthread_mutex_lock(&w_mtx[id]);
            // pthread_cond_wait(&wcnd[id], &w_mtx[id]);
            // pthread_mutex_unlock(&w_mtx[id]);

            pthread_cond_wait(&wcnd[id], &w_mtx[id]);
            pthread_mutex_unlock(&w_mtx[id]);
        }
    }

    pthread_mutex_lock(&a_mtx);
    pthread_mutex_lock(&r_mtx);

    req_type = RELEASE;
    req_from = id;

    // release everything
    for (int i = 0; i < m; i++)
        release[id][i] = allocation[id][i];

    printf("******************************************************************\n");
    printf("Worker %d going to quit\n", id);
    printf("Releasing allocation [ ");
    for (int i = 0; i < m; i++)
        printf("%d ", release[id][i]);
    printf("]\n");
    printf("******************************************************************\n");

    pthread_mutex_lock(&s_mtx);
    pthread_cond_signal(&scnd);
    pthread_mutex_unlock(&s_mtx);

    pthread_cond_wait(&acnd, &a_mtx);
    pthread_mutex_unlock(&a_mtx);

    pthread_mutex_unlock(&r_mtx);

    pthread_mutex_lock(&r_mtx);
    status[id] = EXITED;
    nactive--;
    pthread_mutex_unlock(&r_mtx);
    pthread_exit(NULL);
    return NULL;
}
