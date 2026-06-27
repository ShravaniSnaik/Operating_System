#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/shm.h>

#define BLOCK_SIZE 1024
#define NBLOCKS 65536
#define VD_SIZE ((unsigned long)BLOCK_SIZE * NBLOCKS)

#define BITMAP_START 1
#define BITMAP_BLOCKS 8
#define FAT_START 9
#define FAT_BLOCKS 256
#define ROOT_BLOCK 265

#define KEY_PATH "."
#define KEY_ID 42

typedef struct
{
    char type;
    char name[23];
    unsigned int size;
    unsigned int firstblock;
} metadata;

static void set_bit(unsigned char *bm, unsigned int blk)
{
    bm[blk / 8] |= (unsigned char)(1u << (7 - (blk % 8)));
}

static void write_uint(unsigned char *D, unsigned long pos, unsigned int val)
{
    memcpy(D + pos, &val, 4);
}

static void init_disk(unsigned char *D)
{
    unsigned int nblocks = NBLOCKS;
    unsigned int nfree;
    unsigned int rbn = ROOT_BLOCK;
    unsigned int fat_null = 0u;
    int i;

    memset(D, 0, VD_SIZE);

    nfree = NBLOCKS - (ROOT_BLOCK + 1);

    write_uint(D, 0, nblocks);
    write_uint(D, 4, nfree);
    write_uint(D, 8, rbn);

    unsigned char *bm = D + (unsigned long)BITMAP_START * BLOCK_SIZE;
    for (i = 0; i <= ROOT_BLOCK; i++)
        set_bit(bm, i);

    (void)fat_null;

    unsigned long root_off = (unsigned long)ROOT_BLOCK * BLOCK_SIZE;

    metadata dot, dotdot;
    memset(&dot, 0, sizeof(metadata));
    memset(&dotdot, 0, sizeof(metadata));

    dot.type = 'd';
    strncpy(dot.name, ".", 22);
    dot.size = 2;
    dot.firstblock = ROOT_BLOCK;

    dotdot.type = 'd';
    strncpy(dotdot.name, "..", 22);
    dotdot.size = 0;
    dotdot.firstblock = ROOT_BLOCK;
    memcpy(D + root_off, &dot, sizeof(metadata));
    memcpy(D + root_off + sizeof(metadata), &dotdot, sizeof(metadata));

    printf("+++ Virtual disk created and initialised.\n");
    printf("+++ Number of blocks     = %u\n", nblocks);
    printf("+++ Number of free blocks = %u\n", nfree);
    printf("+++ Root directory block  = %u\n", rbn);
}

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        fprintf(stderr, "Usage: %s c|r\n", argv[0]);
        return 1;
    }

    key_t key = ftok(KEY_PATH, KEY_ID);
    if (key == (key_t)-1)
    {
        perror("ftok");
        return 1;
    }

    if (argv[1][0] == 'c')
    {
        int shmid = shmget(key, VD_SIZE, IPC_CREAT | IPC_EXCL | 0666);
        if (shmid == -1)
        {
            shmid = shmget(key, VD_SIZE, 0666);
            if (shmid != -1)
            {
                shmctl(shmid, IPC_RMID, NULL);
                shmid = shmget(key, VD_SIZE, IPC_CREAT | IPC_EXCL | 0666);
            }
            if (shmid == -1)
            {
                perror("shmget");
                return 1;
            }
        }

        unsigned char *D = (unsigned char *)shmat(shmid, NULL, 0);
        if (D == (unsigned char *)-1)
        {
            perror("shmat");
            return 1;
        }

        init_disk(D);
        shmdt(D);
    }
    else if (argv[1][0] == 'r')
    {
        int shmid = shmget(key, VD_SIZE, 0666);
        if (shmid == -1)
        {
            perror("shmget");
            return 1;
        }
        if (shmctl(shmid, IPC_RMID, NULL) == -1)
        {
            perror("shmctl IPC_RMID");
            return 1;
        }
        printf("+++ Virtual disk removed.\n");
    }
    else
    {
        fprintf(stderr, "Usage: %s c|r\n", argv[0]);
        return 1;
    }

    return 0;
}