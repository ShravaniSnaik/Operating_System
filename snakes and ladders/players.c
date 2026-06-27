#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>
#include <time.h>

int *mp;
int *mb;
int n;
pid_t bp_pid;
int player_index;
int other_player(int next_pos)
{
    for (int i = 0; i < n; i++)
    {
        if (mp[i] == next_pos)
        {
            printf("move not permitted (place occupied by %c)\n", 'A' + i);
            return 1;
        }
    }
    return 0;
}
void player_move(int sig)
{
    printf("Player PID %d got turn\n", getpid());
    int move;
    int times_six = 0;
    int curr_pos = mp[player_index];
    int next_pos;
    int repeat = 1;

    while (1)
    {
        if (repeat == 1)
        {

            move = rand() % 6 + 1;
            printf("Player %c : %d \n", 'A' + player_index, move);
            next_pos = curr_pos + move;
            repeat = 0;
        }
        else
            break;
        if (next_pos > 100)
        {
            printf("move not permitted (cannot go beyond 100)\n");
            break;
        }
        if (next_pos == 100)
        {
            mp[n]--;
            curr_pos = next_pos;
            break;
        }
        if (other_player(next_pos))
        {
            printf("invalid move as some other player there at next_pos \n");
            printf("*******************************************************************************\n");
            kill(bp_pid, SIGUSR1);
            return;
        }
        if (move == 6)
            times_six++;
        if (times_six > 2)
        {
            printf("invalid move as got 6 beyong limit\n");
            printf("*******************************************************************************\n");
            kill(bp_pid, SIGUSR1);
            return;
        }
        while (curr_pos != next_pos)
        {
            if (mb[next_pos] > 0)
            {
                printf("Ladder at cell %d jumps to %d\n", next_pos, next_pos + mb[next_pos]);
                next_pos += mb[next_pos];
            }
            else if (mb[next_pos] < 0)
            {
                printf("Snake at cell %d jumps to %d\n", next_pos, next_pos + mb[next_pos]);
                next_pos += mb[next_pos];
            }
            else
            {
                break;
            }
        }
        curr_pos = next_pos;
        if (move == 6)
            repeat = 1;
    }

    printf("Player %c moves to %d \n", player_index + 'A', curr_pos);
    printf("*******************************************************************************\n");
    mp[player_index] = curr_pos;
    kill(bp_pid, SIGUSR1);
    if (curr_pos == 100)
    {

        for (int i = n + 1; i <= 2 * n; i++)
        {
            if (mp[i] == 0)
            {
                mp[i] = player_index + 1;
                break;
            }
        }
        exit(0);
    }
    return;
}
int curr = 0;
pid_t *player_pid;

void next_player(int sig)
{
    for (int i = 0; i < n; i++)
    {
        int idx = (curr + i) % n;

        if (mp[idx] != 100)
        {

            curr = (idx + 1) % n;
            kill(player_pid[idx], SIGUSR1);
            break;
        }
    }
}

void end_game(int sig)
{
    int rank = 1;
    if (mp[n] == 0)
    {
        printf("****************RANKING OF GAME*****************\n");

        for (int i = n + 1; i <= 2 * n; i++)
        {
            printf("rank of %c is %d \n", mp[i] - 1 + 'A', rank);
            fflush(stdout);
            rank++;
        }
    }
    printf("players are terminating \n");
    for (int i = 0; i < n; i++)
    {
        if (mp[i] != 100)
        {
            kill(player_pid[i], SIGINT);
        }
    }
    sleep(10);
    exit(0);
}
int main(int argc, char *argv[])
{
    n = atoi(argv[1]);

    int pipefd = atoi(argv[2]);
    int shmid_mb = atoi(argv[3]);
    int shmid_mp = atoi(argv[4]);
    bp_pid = atoi(argv[5]);
    mp = shmat(shmid_mp, NULL, 0);
    mb = shmat(shmid_mb, NULL, 0);
    player_pid = malloc(n * sizeof(pid_t));
    pid_t pp_pid = getpid();
    write(pipefd, &pp_pid, sizeof(pid_t));

    for (int i = 0; i < n; i++)
    {
        pid_t child_pid = fork();
        if (child_pid == 0)
        {
            srand(getpid() * time(NULL));
            player_index = i;
            signal(SIGUSR1, player_move);

            while (1)
                pause();

            exit(0);
        }
        else
            player_pid[i] = child_pid;
    }
    signal(SIGUSR1, next_player);
    signal(SIGUSR2, end_game);
    while (1)
    {
        pause();
    }
}
