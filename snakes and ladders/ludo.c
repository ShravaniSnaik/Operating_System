#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <string.h>
#include <signal.h>

int *mb;
int *mp; 

void load_board_from_file(int *mb)
{
    FILE *fp = fopen("ludo.txt", "r");
    if (!fp)
    {
        perror("fopen ludo.txt");
        exit(1);
    }

    char type;
    int first, second;

    while (fscanf(fp, " %c", &type) == 1)
    {
        if (type == 'E')
            break;

        if (fscanf(fp, "%d %d", &first, &second) != 2)
        {
            fprintf(stderr, "Invalid format in ludo.txt\n");
            exit(1);
        }

        if (first < 1 || first > 100 || second < 1 || second > 100)
        {
            fprintf(stderr, "Invalid cell number in ludo.txt\n");
            exit(1);
        }

        mb[first] = second - first;
    }

    fclose(fp);
}

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        printf("enter the n i.e number of players as argument \n");
        exit(0);
    }
    int n;
    n = atoi(argv[1]);

   
    int shmid_mb = shmget(IPC_PRIVATE, 101 * sizeof(int), 0666 | IPC_CREAT);
    int shmid_mp = shmget(IPC_PRIVATE, (2 * n + 1) * sizeof(int), 0666 | IPC_CREAT);

    if (shmid_mb < 0 || shmid_mp < 0)
    {
        perror("shmget");
        exit(1);
    }

    mb = shmat(shmid_mb, NULL, 0);
    mp = shmat(shmid_mp, NULL, 0);

   
    for (int i = 0; i <= 100; i++)
        mb[i] = 0;

    for (int i = 0; i <= 2 * n; i++)
        mp[i] = 0;

    mp[n] = n; // store player count

   
    load_board_from_file(mb);

   
    int pfd[2];
    if (pipe(pfd) < 0)
    {
        perror("pipe");
        exit(1);
    }

    pid_t xbp = fork();
    if (xbp < 0)
    {
        perror("fork XBP");
        exit(1);
    }

    if (xbp == 0)
    {
        char narg[16], fdarg[16], mbarg[16], mparg[16];

        snprintf(narg, sizeof(narg), "%d", n);
        snprintf(fdarg, sizeof(fdarg), "%d", pfd[1]);
        snprintf(mbarg, sizeof(mbarg), "%d", shmid_mb);
        snprintf(mparg, sizeof(mparg), "%d", shmid_mp);

        execlp("xterm", "xterm",
               "-T", "Board",
               "-fs", "15",
               "-geometry", "150x24+50+100",
               "-bg", "#003300",
               "-e", "./board",
               narg, fdarg, mbarg, mparg,
               NULL);

        perror("execlp board");
        exit(1);
    }

  
    pid_t bp_pid;
    if (read(pfd[0], &bp_pid, sizeof(bp_pid)) != sizeof(bp_pid))
    {
        perror("read BP pid");
        exit(1);
    }
    printf("CP: BP PID = %d\n", bp_pid);

   
    pid_t xpp = fork();
    if (xpp < 0)
    {
        perror("fork XPP");
        exit(1);
    }

    if (xpp == 0)
    {
        char narg[16], fdarg[16], mbarg[16], mparg[16], bpidarg[16];

        snprintf(narg, sizeof(narg), "%d", n);
        snprintf(fdarg, sizeof(fdarg), "%d", pfd[1]);
        snprintf(mbarg, sizeof(mbarg), "%d", shmid_mb);
        snprintf(mparg, sizeof(mparg), "%d", shmid_mp);
        snprintf(bpidarg, sizeof(bpidarg), "%d", bp_pid);

        execlp("xterm", "xterm",
               "-T", "Players",
               "-fs", "15",
               "-geometry", "100x24+1000+100",
               "-bg", "#000033",
               "-e", "./players",
               narg, fdarg, mbarg, mparg, bpidarg,
               NULL);

        perror("execlp players");
        exit(1);
    }

    pid_t pp_pid;
    if (read(pfd[0], &pp_pid, sizeof(pp_pid)) != sizeof(pp_pid))
    {
        perror("read PP pid");
        exit(1);
    }
    printf("CP: PP PID = %d\n", pp_pid);

    printf("CP: Initialization complete\n");

    char user_input[20];
    int ready = 0;
    int delay;

    while (1)
    {
        if (mp[n] == 0)
        {
            kill(pp_pid, SIGUSR2);
            int rank = 1;
            for (int i = n + 1; i <= 2 * n; i++)
            {
                printf("rank of %c is %d \n", mp[i] - 1 + 'A', rank);
                rank++;
            }
            printf("game over \n");
            break;
        }
        printf("CP waits for user next command(NEXT/QUIT/AUTOPLAY)(IN CAPS): \n");
        scanf("%s", user_input);

        if (strcmp(user_input, "QUIT") == 0)
        {
            kill(pp_pid, SIGUSR2);
            break;
        }
        if (strcmp(user_input, "NEXT") == 0)
        {
            kill(pp_pid, SIGUSR1);
            if (read(pfd[0], &ready, sizeof(bp_pid)) != sizeof(bp_pid))
            {
                perror("read BP pid");
                exit(1);
            }
            if (ready == 1)
            {
                continue;
            }
        }
        else if (strcmp(user_input, "AUTOPLAY") == 0)
        {
            printf("enter how many millisecond: \n");
            scanf("%d", &delay);

            while (mp[n] != 0)
            {
                usleep(delay * 1000);
                kill(pp_pid, SIGUSR1);
                if (read(pfd[0], &ready, sizeof(bp_pid)) != sizeof(bp_pid))
                {
                    perror("read BP pid");
                    exit(1);
                }
                if (ready == 1)
                {
                    continue;
                }
            }
        }
    }

    kill(bp_pid, SIGINT);
    waitpid(xpp, NULL, 0);
    waitpid(xbp, NULL, 0);
    printf("all process terminated so now CP signing off...... \n");
    shmdt(mb);
    shmdt(mp);
    shmctl(shmid_mb, IPC_RMID, NULL);
    shmctl(shmid_mp, IPC_RMID, NULL);

    printf("shared memory cleaned bye bye \n");

    return 0;
}
