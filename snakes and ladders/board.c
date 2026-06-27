#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/types.h>

int *mb; 
int *mp;
int n;

char player_at(int cell)
{
    for (int i = 0; i < n; i++)
    {
        if (mp[i] == cell)
            return 'A' + i;
    }
    return 0;
}

void print_legend()
{
    for (int c = 1; c <= 100; c++)
    {
        if (mb[c] > 0)
            printf("L(%d -> %d)  ", c, c + mb[c]);
        else if (mb[c] < 0)
            printf("S(%d -> %d)  ", c, c + mb[c]);
    }
    printf("\n");
}

void print_board(int sig)
{
    printf("\033[H\033[J"); 

    for (int row = 9; row >= 0; row--)
    {
        printf("+----+----+----+----+----+----+----+----+----+----+\n");

        for (int col = 0; col < 10; col++)
        {
            int cell;

            if (row % 2 == 0)
                cell = row * 10 + col + 1;
            else
                cell = row * 10 + (9 - col) + 1;

            char p = player_at(cell);

            if (p)
                printf("| %2c ", p);
            else
                printf("|%3d ", cell);
        }
        printf("|\n");
    }

    printf("+----+----+----+----+----+----+----+----+----+----+\n\n");

    print_legend();
    fflush(stdout);
}

int main(int argc, char *argv[])
{
    if (argc < 5)
    {
        fprintf(stderr, "Usage: board n pipefd shmid_mb shmid_mp\n");
        exit(1);
    }

    n = atoi(argv[1]);
    int pipefd = atoi(argv[2]);
    int shmid_mb = atoi(argv[3]);
    int shmid_mp = atoi(argv[4]);

    mb = shmat(shmid_mb, NULL, SHM_RDONLY);
    mp = shmat(shmid_mp, NULL, 0);

    if (mb == (void *)-1 || mp == (void *)-1)
    {
        perror("shmat");
        exit(1);
    }

    pid_t bp_pid = getpid();
    write(pipefd, &bp_pid, sizeof(bp_pid));

    signal(SIGUSR1, print_board);

    print_board(0);
    int play = 1;
    while (1)
    {
        pause();
        write(pipefd, &play, sizeof(play));
    }
}
