#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Diskutils.c"

static unsigned int CBN = 0; 
static char CWD[4096] = "";  

static int tokenise(char *line, char *argv[], int max_args)
{
    int argc = 0;
    char *p = line;

    while (*p && argc < max_args)
    {
        while (*p == ' ' || *p == '\t')
            p++;
        if (*p == '\0' || *p == '\n')
            break;

        argv[argc++] = p;

        while (*p && *p != ' ' && *p != '\t' && *p != '\n')
            p++;
        if (*p)
            *p++ = '\0';
    }
    return argc;
}

static void print_prompt(void)
{
    if (strlen(CWD) == 0)
        printf("[foosh] VD:> ");
    else
        printf("[foosh] VD:%s> ", CWD);
    fflush(stdout);
}

static void safe_copy_cwd(char *dst, const char *src, size_t n)
{
    size_t slen = strlen(src);
    if (slen >= n)
        slen = n - 1;
    memset(dst, 0, n);
    memcpy(dst, src, slen);
}

static void do_cd(const char *path)
{
    char new_cwd[4096];
    safe_copy_cwd(new_cwd, CWD, sizeof(new_cwd));

    unsigned int new_cbn = vd_chdir(CBN, path, new_cwd, CWD);
    if (new_cbn == 0)
    {
        fprintf(stderr, "*** Error: unable to change to directory %s\n", path);
        return;
    }
    CBN = new_cbn;
    safe_copy_cwd(CWD, new_cwd, sizeof(CWD));
}

int main(void)
{
    if (joindisk() != 0)
    {
        fprintf(stderr, "*** Error: cannot attach to virtual disk. Run diskmanager first.\n");
        return 1;
    }

    NFREEBLOCKS = vd_read_uint(4);

    printf("+++ Number of blocks = %u\n", NBLOCKS);
    printf("+++ Number of free blocks = %u\n", NFREEBLOCKS);
    printf("+++ First block of the root directory = %u\n", RBN);

    CBN = RBN;
    CWD[0] = '\0';

    char line[4096];
    char *argv[64];
    int argc;

    while (1)
    {
        print_prompt();

        if (!fgets(line, sizeof(line), stdin))
            break;

        char *nl = strchr(line, '\n');
        if (nl)
            *nl = '\0';

        if (strlen(line) == 0)
            continue;

        argc = tokenise(line, argv, 64);
        if (argc == 0)
            continue;

        char *cmd = argv[0];

        if (strcmp(cmd, "exit") == 0 || strcmp(cmd, "quit") == 0)
        {
            break;
        }

        else if (strcmp(cmd, "cd") == 0 || strcmp(cmd, "chdir") == 0)
        {
            if (argc < 2)
                do_cd("/"); 
            else
                do_cd(argv[1]);
        }

        else if (strcmp(cmd, "md") == 0 || strcmp(cmd, "mkdir") == 0)
        {
            if (argc < 2)
                fprintf(stderr, "Usage: md <directory>\n");
            else
                vd_mkdir(CBN, argv[1]);
        }

        else if (strcmp(cmd, "dir") == 0)
        {
            vd_dir(CBN);
        }

        else if (strcmp(cmd, "ls") == 0)
        {
            if (argc < 2)
                vd_ls(CBN, NULL);
            else
                vd_ls(CBN, argv[1]);
        }

        else if (strcmp(cmd, "cp") == 0 || strcmp(cmd, "copy") == 0)
        {
            if (argc < 3)
                fprintf(stderr, "Usage: cp <src> <dest>\n");
            else
                vd_cp(CBN, argv[1], argv[2]);
        }

        else if (strcmp(cmd, "prn") == 0 || strcmp(cmd, "type") == 0)
        {
            if (argc < 2)
                fprintf(stderr, "Usage: prn <file>\n");
            else
                vd_prn(CBN, argv[1]);
        }

        else
        {
            fprintf(stderr, "*** Unknown command: %s\n", cmd);
        }
    }

    NFREEBLOCKS = vd_read_uint(4);
    printf("+++ Number of free blocks = %u\n", NFREEBLOCKS);

    leavedisk();
    return 0;
}