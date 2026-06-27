#include "global.h"

int check_deadlock()
{

    for (int j = 0; j < m; j++)
        work[j] = available[j];
    for (int i = 0; i < n; i++)
    {
        if (status[i] == ACTIVE)
            finish[i] = 0;
        else
            finish[i] = 1;
    }
    int done = 1;
    while (done)
    {
        done = 0;
        for (int i = 0; i < n; i++)
        {
            if (finish[i])
                continue;

            int flag = 0;
            for (int j = 0; j < m; j++)
            {
                if (request[i][j] > work[j])
                {
                    flag = 1;
                    break;
                }
            }
            if (flag == 0)
            {
                done = 1;
                for (int j = 0; j < m; j++)
                {
                    work[j] += allocation[i][j];
                }
                finish[i] = 1;
                break;
            }
        }
    }
    for (int i = 0; i < n; i++)
    {
        if (finish[i] == 0)
        {
            return 0;
        }
    }

    return 1;
}

void try_to_serve_queue()
{
    int size = rq_size;
    for (int i = 0; i < size; i++)
    {
        int id = dequeue();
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
                request[id][j] = 0;
            }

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
void *dlhandler(void *arg)
{
    // loop + sleep(1)
    while (1)
    {
        sleep(1);
        pthread_mutex_lock(&r_mtx);
        printf("\nDeadlock detection in progress\n");
        if (nactive == 0)
        {
            pthread_mutex_lock(&s_mtx);
            req_type = QUIT;
            pthread_cond_signal(&scnd);
            pthread_mutex_unlock(&s_mtx);
            pthread_mutex_unlock(&r_mtx);
            pthread_exit(NULL);
        }
        if (check_deadlock())
        {
            printf("No deadlock detected\n");
            pthread_mutex_unlock(&r_mtx);
            continue;
        }

        printf("Deadlock detected\n");
        while (!check_deadlock())
        {
            int maxi = 0;
            int victim = -1;
            int curr = 0;
            for (int i = 0; i < n; i++)
            {
                curr = 0;
                if (finish[i] == 0 && status[i] == ACTIVE)
                {
                    for (int j = 0; j < m; j++)
                    {
                        curr += allocation[i][j];
                    }
                    if (curr > maxi || (curr == maxi && curr > 0 && (victim == -1 || i < victim)))
                    {
                        victim = i;
                        maxi = curr;
                    }
                }
            }
            if (victim == -1)
            {
                try_to_serve_queue();
                break;
            }
            printf("Preempting resources from worker %d with %d resources\n", victim, maxi);
            for (int i = 0; i < m; i++)
            {

                available[i] += allocation[victim][i];
                allocation[victim][i] = 0;
            }
            try_to_serve_queue();
        }
        printf("Deadlock resolved\n");
        pthread_mutex_unlock(&r_mtx);
    }
}