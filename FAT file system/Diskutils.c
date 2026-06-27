#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <time.h>

#define BLOCK_SIZE 1024u
#define NBLOCKS_DEFAULT 65536u
#define VD_SIZE ((unsigned long)BLOCK_SIZE * NBLOCKS_DEFAULT)

#define BITMAP_START 1u
#define FAT_START 9u
#define ROOT_BLOCK 265u

#define ENTRIES_PER_BLOCK 32u /* 1024 / 32 */
#define FAT_NULL 0u

#define MAX_PATH 4096

#define KEY_PATH "."
#define KEY_ID 42

static void safe_copy(char *dst, const char *src, size_t dstlen)
{
    size_t slen = strlen(src);
    if (slen >= dstlen)
        slen = dstlen - 1;
    memset(dst, 0, dstlen);
    memcpy(dst, src, slen);
}

typedef struct
{
    char type;               
    char name[23];          
    unsigned int size;       
    unsigned int firstblock; 
} metadata;

unsigned char *D = NULL;
unsigned int NBLOCKS = 0;
unsigned int NFREEBLOCKS = 0;
unsigned int RBN = 0;


static unsigned int read_uint(unsigned long pos)
{
    unsigned int v;
    memcpy(&v, D + pos, 4);
    return v;
}

/* public alias for foosh.c */
unsigned int vd_read_uint(unsigned long pos) { return read_uint(pos); }

static void write_uint(unsigned long pos, unsigned int v)
{
    memcpy(D + pos, &v, 4);
}

/* bitmap */
static int bitmap_get(unsigned int blk)
{
    unsigned long off = (unsigned long)BITMAP_START * BLOCK_SIZE + blk / 8;
    return (D[off] >> (7 - (blk % 8))) & 1;
}
static void bitmap_set(unsigned int blk)
{
    unsigned long off = (unsigned long)BITMAP_START * BLOCK_SIZE + blk / 8;
    D[off] |= (unsigned char)(1u << (7 - (blk % 8)));
}
static void bitmap_clear(unsigned int blk)
{
    unsigned long off = (unsigned long)BITMAP_START * BLOCK_SIZE + blk / 8;
    D[off] &= (unsigned char)(~(1u << (7 - (blk % 8))));
}

/* FAT */
static unsigned int fat_get(unsigned int blk)
{
    return read_uint((unsigned long)FAT_START * BLOCK_SIZE + (unsigned long)blk * 4);
}
static void fat_set(unsigned int blk, unsigned int next)
{
    write_uint((unsigned long)FAT_START * BLOCK_SIZE + (unsigned long)blk * 4, next);
}

/* block base address */
static unsigned long blkaddr(unsigned int blk)
{
    return (unsigned long)blk * BLOCK_SIZE;
}

int joindisk(void)
{
    key_t key = ftok(KEY_PATH, KEY_ID);
    if (key == (key_t)-1)
    {
        perror("ftok");
        return -1;
    }

    int shmid = shmget(key, VD_SIZE, 0666);
    if (shmid == -1)
    {
        perror("shmget");
        return -1;
    }

    D = (unsigned char *)shmat(shmid, NULL, 0);
    if (D == (unsigned char *)-1)
    {
        perror("shmat");
        D = NULL;
        return -1;
    }

    NBLOCKS = read_uint(0);
    NFREEBLOCKS = read_uint(4);
    RBN = read_uint(8);
    return 0;
}

void leavedisk(void)
{
    if (D)
    {
        shmdt(D);
        D = NULL;
    }
}

unsigned int getfreeblock(void)
{
    NFREEBLOCKS = read_uint(4);
    if (NFREEBLOCKS == 0)
    {
        fprintf(stderr, "*** Disk full!\n");
        return 0;
    }

    srand((unsigned int)time(NULL) ^ (unsigned int)(size_t)D);
    unsigned int blk;
    int tries = 0;

    do
    {
        blk = (unsigned int)(rand() % (int)(NBLOCKS - ROOT_BLOCK - 1)) + ROOT_BLOCK + 1;
        if (++tries > (int)NBLOCKS * 3)
        {
            for (blk = ROOT_BLOCK + 1; blk < NBLOCKS; blk++)
                if (!bitmap_get(blk))
                    goto found;
            fprintf(stderr, "*** Disk full!\n");
            return 0;
        }
    } while (bitmap_get(blk));

found:
    bitmap_set(blk);
    NFREEBLOCKS--;
    write_uint(4, NFREEBLOCKS);
    fat_set(blk, FAT_NULL);
    memset(D + blkaddr(blk), 0, BLOCK_SIZE);
    return blk;
}

void freeblock(unsigned int blk)
{
    if (blk == 0 || blk >= NBLOCKS)
        return;
    bitmap_clear(blk);
    fat_set(blk, FAT_NULL);
    NFREEBLOCKS = read_uint(4) + 1;
    write_uint(4, NFREEBLOCKS);
}

static void free_chain(unsigned int blk)
{
    while (blk != FAT_NULL)
    {
        unsigned int nx = fat_get(blk);
        freeblock(blk);
        blk = nx;
    }
}


static int dir_read_entry(unsigned int dbn, unsigned int i, metadata *m)
{
    unsigned int bidx = i / ENTRIES_PER_BLOCK;
    unsigned int boff = i % ENTRIES_PER_BLOCK;
    unsigned int cur = dbn;
    unsigned int k;
    for (k = 0; k < bidx; k++)
    {
        cur = fat_get(cur);
        if (cur == FAT_NULL)
            return -1;
    }
    memcpy(m, D + blkaddr(cur) + (unsigned long)boff * sizeof(metadata), sizeof(metadata));
    return 0;
}

static int dir_write_entry(unsigned int dbn, unsigned int i, const metadata *m)
{
    unsigned int bidx = i / ENTRIES_PER_BLOCK;
    unsigned int boff = i % ENTRIES_PER_BLOCK;
    unsigned int cur = dbn;
    unsigned int k;
    for (k = 0; k < bidx; k++)
    {
        unsigned int nx = fat_get(cur);
        if (nx == FAT_NULL)
        {
            unsigned int nb = getfreeblock();
            if (nb == 0)
                return -1;
            fat_set(cur, nb);
            nx = nb;
        }
        cur = nx;
    }
    memcpy(D + blkaddr(cur) + (unsigned long)boff * sizeof(metadata), m, sizeof(metadata));
    return 0;
}

static unsigned int dir_size(unsigned int dbn)
{
    metadata dot;
    if (dir_read_entry(dbn, 0, &dot) != 0)
        return 0;
    return dot.size;
}

static void dir_inc_size(unsigned int dbn)
{
    metadata dot;
    if (dir_read_entry(dbn, 0, &dot) != 0)
        return;
    dot.size++;
    dir_write_entry(dbn, 0, &dot);
}

static int dir_find(unsigned int dbn, const char *name)
{
    unsigned int sz = dir_size(dbn);
    unsigned int i;
    metadata m;
    for (i = 0; i < sz; i++)
    {
        if (dir_read_entry(dbn, i, &m) == 0 && strcmp(m.name, name) == 0)
            return (int)i;
    }
    return -1;
}

static int dir_append(unsigned int dbn, const metadata *m)
{
    unsigned int sz = dir_size(dbn);
    if (dir_write_entry(dbn, sz, m) != 0)
        return -1;
    dir_inc_size(dbn);
    return 0;
}

static unsigned int resolve_path(unsigned int start_dbn,
                                 const char *path,
                                 int *is_dir,
                                 unsigned int *parent_dbn,
                                 char *leaf_name)
{
    char buf[MAX_PATH];
    safe_copy(buf, path, sizeof(buf));

    unsigned int cur = start_dbn;

    /* strip trailing slashes except lone "/" */
    int len = (int)strlen(buf);
    while (len > 1 && buf[len - 1] == '/')
        buf[--len] = '\0';

    /* absolute path */
    if (buf[0] == '/')
    {
        cur = RBN;
        memmove(buf, buf + 1, (size_t)len);
        len--;
    }

    if (len == 0)
    {
        if (is_dir)
            *is_dir = 1;
        if (parent_dbn)
            *parent_dbn = RBN;
        if (leaf_name)
            safe_copy(leaf_name, ".", 23);
        return RBN;
    }

    char *token;
    char *next_tok;
    unsigned int prev = cur;

    token = strtok(buf, "/");
    while (token != NULL)
    {
        next_tok = strtok(NULL, "/");

        if (strcmp(token, ".") == 0)
        {
            if (next_tok == NULL)
            {
                if (is_dir)
                    *is_dir = 1;
                if (parent_dbn)
                    *parent_dbn = prev;
                if (leaf_name)
                    safe_copy(leaf_name, ".", 23);
                return cur;
            }
            token = next_tok;
            continue;
        }

        if (strcmp(token, "..") == 0)
        {
            metadata dotdot;
            if (dir_read_entry(cur, 1, &dotdot) != 0)
                return FAT_NULL;
            prev = cur;
            cur = dotdot.firstblock;
            if (next_tok == NULL)
            {
                if (is_dir)
                    *is_dir = 1;
                if (parent_dbn)
                    *parent_dbn = prev;
                if (leaf_name)
                    safe_copy(leaf_name, "..", 23);
                return cur;
            }
            token = next_tok;
            continue;
        }

        int idx = dir_find(cur, token);
        if (idx < 0)
        {
            if (next_tok == NULL)
            {
                if (parent_dbn)
                    *parent_dbn = cur;
                if (leaf_name)
                    safe_copy(leaf_name, token, 23);
                if (is_dir)
                    *is_dir = 0;
            }
            return FAT_NULL;
        }

        metadata m;
        dir_read_entry(cur, (unsigned int)idx, &m);
        prev = cur;
        cur = m.firstblock;

        if (next_tok == NULL)
        {
            if (is_dir)
                *is_dir = (m.type == 'd');
            if (parent_dbn)
                *parent_dbn = prev;
            if (leaf_name)
                safe_copy(leaf_name, token, 23);
            return cur;
        }
        if (m.type != 'd')
            return FAT_NULL;
        token = next_tok;
    }
    return FAT_NULL;
}

int vd_mkdir(unsigned int cbn, const char *path)
{
    char buf[MAX_PATH];
    safe_copy(buf, path, sizeof(buf));

    int len = (int)strlen(buf);
    while (len > 1 && buf[len - 1] == '/')
        buf[--len] = '\0';

    char parent_path[MAX_PATH];
    char leaf[23];

    char *slash = strrchr(buf, '/');
    if (slash != NULL)
    {
        *slash = '\0';
        safe_copy(parent_path, (buf[0] == '\0') ? "/" : buf, sizeof(parent_path));
        safe_copy(leaf, slash + 1, sizeof(leaf));
    }
    else
    {
        safe_copy(parent_path, ".", sizeof(parent_path));
        safe_copy(leaf, buf, sizeof(leaf));
    }

    if (leaf[0] == '\0' || strcmp(leaf, ".") == 0 || strcmp(leaf, "..") == 0)
    {
        fprintf(stderr, "*** Invalid directory name: %s\n", path);
        return -1;
    }

    int is_dir = 0;
    unsigned int dummy_par;
    char dummy_leaf[23];
    unsigned int par_dbn = resolve_path(cbn, parent_path, &is_dir, &dummy_par, dummy_leaf);
    if (par_dbn == FAT_NULL || !is_dir)
    {
        fprintf(stderr, "*** Error: parent directory not found: %s\n", parent_path);
        return -1;
    }

    if (dir_find(par_dbn, leaf) >= 0)
    {
        fprintf(stderr, "*** Error: '%s' already exists\n", leaf);
        return -1;
    }

    unsigned int new_dbn = getfreeblock();
    if (new_dbn == 0)
        return -1;

    metadata dot, dotdot;
    memset(&dot, 0, sizeof(metadata));
    memset(&dotdot, 0, sizeof(metadata));

    dot.type = 'd';
    safe_copy(dot.name, ".", sizeof(dot.name));
    dot.size = 2;
    dot.firstblock = new_dbn;

    dotdot.type = 'd';
    safe_copy(dotdot.name, "..", sizeof(dotdot.name));
    dotdot.size = 0;
    dotdot.firstblock = par_dbn;

    memcpy(D + blkaddr(new_dbn), &dot, sizeof(metadata));
    memcpy(D + blkaddr(new_dbn) + sizeof(metadata), &dotdot, sizeof(metadata));

    metadata ent;
    memset(&ent, 0, sizeof(metadata));
    ent.type = 'd';
    safe_copy(ent.name, leaf, sizeof(ent.name));
    ent.size = 0;
    ent.firstblock = new_dbn;

    if (dir_append(par_dbn, &ent) != 0)
    {
        free_chain(new_dbn);
        return -1;
    }
    return 0;
}

void vd_dir(unsigned int cbn)
{
    unsigned int sz = dir_size(cbn);
    unsigned int i;
    int col = 0;
    for (i = 0; i < sz; i++)
    {
        metadata m;
        if (dir_read_entry(cbn, i, &m) != 0)
            break;
        char display[28];
        if (m.type == 'd')
            snprintf(display, sizeof(display), "%s/", m.name);
        else
            snprintf(display, sizeof(display), "%s", m.name);
        printf("%-16s", display);
        if (++col == 4)
        {
            printf("\n");
            col = 0;
        }
    }
    if (col != 0)
        printf("\n");
}

static void print_ls_header(unsigned int count)
{
    printf("Total %u entries\n", count);
    printf("-----------------------------------------------------------------------\n");
    printf("%-8s %-24s %-10s %s\n", "TYPE", "NAME", "SIZE", "FIRST BLOCK");
    printf("-----------------------------------------------------------------------\n");
}

static void print_ls_footer(void)
{
    printf("-----------------------------------------------------------------------\n");
}

static void print_ls_entry(const metadata *m)
{
    char display[28];
    unsigned int show_size = m->size;

    if (m->type == 'd')
    {
        snprintf(display, sizeof(display), "%s/", m->name);
        if (m->firstblock != FAT_NULL)
        {
            metadata dot;
            if (dir_read_entry(m->firstblock, 0, &dot) == 0)
                show_size = dot.size;
        }
    }
    else
    {
        snprintf(display, sizeof(display), "%s", m->name);
    }
    printf("%-8c %-24s %-10u %u\n", m->type, display, show_size, m->firstblock);
}

static void ls_dir_block(unsigned int dbn)
{
    unsigned int sz = dir_size(dbn);
    print_ls_header(sz);
    unsigned int i;
    for (i = 0; i < sz; i++)
    {
        metadata m;
        if (dir_read_entry(dbn, i, &m) != 0)
            break;
        print_ls_entry(&m);
    }
    print_ls_footer();
}

void vd_ls(unsigned int cbn, const char *path)
{
    if (path == NULL || path[0] == '\0')
    {
        ls_dir_block(cbn);
        return;
    }

    int is_dir = 0;
    unsigned int par_dbn;
    char leaf[23];
    unsigned int target = resolve_path(cbn, path, &is_dir, &par_dbn, leaf);

    if (target == FAT_NULL)
    {
        fprintf(stderr, "*** Error: '%s' not found\n", path);
        return;
    }

    if (is_dir)
    {
        ls_dir_block(target);
    }
    else
    {
        int idx = dir_find(par_dbn, leaf);
        if (idx < 0)
        {
            fprintf(stderr, "*** Error: not found\n");
            return;
        }
        metadata m;
        dir_read_entry(par_dbn, (unsigned int)idx, &m);
        printf("%u %c %u %s\n", m.firstblock, m.type, m.size, path);
    }
}

/* ------------------------------------------------------------------ */
/* cp: HD->VD                                                          */
/* ------------------------------------------------------------------ */
static int cp_hd_to_vd(const char *hd_path, unsigned int cbn, const char *vd_dest)
{
    FILE *fp = fopen(hd_path, "rb");
    if (!fp)
    {
        fprintf(stderr, "*** Error: Unable to read input file %s\n", hd_path);
        return -1;
    }
    fseek(fp, 0, SEEK_END);
    long fsize = ftell(fp);
    rewind(fp);

    int is_dir = 0;
    unsigned int par_dbn;
    char leaf[23];
    unsigned int target = resolve_path(cbn, vd_dest, &is_dir, &par_dbn, leaf);

    unsigned int dest_dbn;
    char dest_name[23];

    if (target != FAT_NULL && is_dir)
    {
        dest_dbn = target;
        const char *base = strrchr(hd_path, '/');
        safe_copy(dest_name, base ? base + 1 : hd_path, sizeof(dest_name));
    }
    else
    {
        dest_dbn = par_dbn;
        safe_copy(dest_name, leaf, sizeof(dest_name));
    }

    int eidx = dir_find(dest_dbn, dest_name);
    if (eidx >= 0)
    {
        metadata old;
        dir_read_entry(dest_dbn, (unsigned int)eidx, &old);
        if (old.type == 'f')
            free_chain(old.firstblock);
    }

    unsigned int first_blk = FAT_NULL;
    unsigned int prev_blk = FAT_NULL;
    long written = 0;
    unsigned char ibuf[BLOCK_SIZE];

    if (fsize == 0)
    {
        first_blk = getfreeblock();
        if (first_blk == 0)
        {
            fclose(fp);
            return -1;
        }
    }

    while (written < fsize)
    {
        unsigned int nb = getfreeblock();
        if (nb == 0)
        {
            fclose(fp);
            return -1;
        }
        if (first_blk == FAT_NULL)
            first_blk = nb;
        if (prev_blk != FAT_NULL)
            fat_set(prev_blk, nb);
        size_t chunk = (size_t)(fsize - written);
        if (chunk > BLOCK_SIZE)
            chunk = BLOCK_SIZE;
        memset(ibuf, 0, BLOCK_SIZE);
        written += (long)fread(ibuf, 1, chunk, fp);
        memcpy(D + blkaddr(nb), ibuf, BLOCK_SIZE);
        fat_set(nb, FAT_NULL);
        prev_blk = nb;
    }
    fclose(fp);

    if (eidx >= 0)
    {
        metadata upd;
        dir_read_entry(dest_dbn, (unsigned int)eidx, &upd);
        upd.size = (unsigned int)fsize;
        upd.firstblock = first_blk;
        dir_write_entry(dest_dbn, (unsigned int)eidx, &upd);
    }
    else
    {
        metadata ent;
        memset(&ent, 0, sizeof(metadata));
        ent.type = 'f';
        safe_copy(ent.name, dest_name, sizeof(ent.name));
        ent.size = (unsigned int)fsize;
        ent.firstblock = first_blk;
        dir_append(dest_dbn, &ent);
    }
    return 0;
}

static int cp_vd_to_hd(unsigned int cbn, const char *vd_src, const char *hd_dest)
{
    int is_dir = 0;
    unsigned int par_dbn;
    char leaf[23];
    unsigned int target = resolve_path(cbn, vd_src, &is_dir, &par_dbn, leaf);

    if (target == FAT_NULL || is_dir)
    {
        fprintf(stderr, "*** Error: VD source not found or is a directory: %s\n", vd_src);
        return -1;
    }

    int idx = dir_find(par_dbn, leaf);
    if (idx < 0)
    {
        fprintf(stderr, "*** Error: not found\n");
        return -1;
    }
    metadata m;
    dir_read_entry(par_dbn, (unsigned int)idx, &m);

    FILE *fp = fopen(hd_dest, "wb");
    if (!fp)
    {
        perror(hd_dest);
        return -1;
    }

    unsigned int blk = target;
    unsigned int written = 0;
    while (blk != FAT_NULL && written < m.size)
    {
        unsigned int chunk = m.size - written;
        if (chunk > BLOCK_SIZE)
            chunk = BLOCK_SIZE;
        fwrite(D + blkaddr(blk), 1, chunk, fp);
        written += chunk;
        blk = fat_get(blk);
    }
    fclose(fp);
    return 0;
}

static int cp_vd_to_vd(unsigned int cbn, const char *vd_src, const char *vd_dest)
{
    int is_dir = 0;
    unsigned int par_src;
    char leaf_src[23];
    unsigned int src_blk = resolve_path(cbn, vd_src, &is_dir, &par_src, leaf_src);

    if (src_blk == FAT_NULL || is_dir)
    {
        fprintf(stderr, "*** Error: VD source not found or is a directory: %s\n", vd_src);
        return -1;
    }
    int sidx = dir_find(par_src, leaf_src);
    if (sidx < 0)
        return -1;
    metadata sm;
    dir_read_entry(par_src, (unsigned int)sidx, &sm);

    int dest_is_dir = 0;
    unsigned int par_dst;
    char leaf_dst[23];
    unsigned int dst_blk = resolve_path(cbn, vd_dest, &dest_is_dir, &par_dst, leaf_dst);

    unsigned int dest_dbn;
    char dest_name[23];

    if (dst_blk != FAT_NULL && dest_is_dir)
    {
        dest_dbn = dst_blk;
        safe_copy(dest_name, leaf_src, sizeof(dest_name));
    }
    else
    {
        dest_dbn = par_dst;
        safe_copy(dest_name, leaf_dst, sizeof(dest_name));
    }

    int eidx = dir_find(dest_dbn, dest_name);
    if (eidx >= 0)
    {
        metadata old;
        dir_read_entry(dest_dbn, (unsigned int)eidx, &old);
        if (old.type == 'f')
            free_chain(old.firstblock);
    }

    unsigned int first_blk = FAT_NULL;
    unsigned int prev_blk = FAT_NULL;
    unsigned int src = src_blk;
    unsigned int copied = 0;

    if (sm.size == 0)
    {
        first_blk = getfreeblock();
        if (first_blk == 0)
            return -1;
    }

    while (src != FAT_NULL && copied < sm.size)
    {
        unsigned int nb = getfreeblock();
        if (nb == 0)
            return -1;
        if (first_blk == FAT_NULL)
            first_blk = nb;
        if (prev_blk != FAT_NULL)
            fat_set(prev_blk, nb);
        memcpy(D + blkaddr(nb), D + blkaddr(src), BLOCK_SIZE);
        fat_set(nb, FAT_NULL);
        prev_blk = nb;
        src = fat_get(src);
        copied += BLOCK_SIZE;
    }

    if (eidx >= 0)
    {
        metadata upd;
        dir_read_entry(dest_dbn, (unsigned int)eidx, &upd);
        upd.size = sm.size;
        upd.firstblock = first_blk;
        dir_write_entry(dest_dbn, (unsigned int)eidx, &upd);
    }
    else
    {
        metadata ent;
        memset(&ent, 0, sizeof(metadata));
        ent.type = 'f';
        safe_copy(ent.name, dest_name, sizeof(ent.name));
        ent.size = sm.size;
        ent.firstblock = first_blk;
        dir_append(dest_dbn, &ent);
    }
    return 0;
}

void vd_cp(unsigned int cbn, const char *src, const char *dest)
{
    int src_hd = (src[0] == '`');
    int dest_hd = (dest[0] == '`');
    const char *rsrc = src_hd ? src + 1 : src;
    const char *rdest = dest_hd ? dest + 1 : dest;

    if (src_hd && !dest_hd)
        cp_hd_to_vd(rsrc, cbn, rdest);
    else if (!src_hd && dest_hd)
        cp_vd_to_hd(cbn, rsrc, rdest);
    else if (!src_hd && !dest_hd)
        cp_vd_to_vd(cbn, rsrc, rdest);
    else
        fprintf(stderr, "*** Error: HD-to-HD copy not supported\n");
}

void vd_prn(unsigned int cbn, const char *path)
{
    int is_dir = 0;
    unsigned int par_dbn;
    char leaf[23];
    unsigned int target = resolve_path(cbn, path, &is_dir, &par_dbn, leaf);

    if (target == FAT_NULL || is_dir)
    {
        fprintf(stderr, "*** Error: file not found: %s\n", path);
        return;
    }
    int idx = dir_find(par_dbn, leaf);
    if (idx < 0)
    {
        fprintf(stderr, "*** Error: not found\n");
        return;
    }
    metadata m;
    dir_read_entry(par_dbn, (unsigned int)idx, &m);

    unsigned int blk = target;
    unsigned int printed = 0;
    while (blk != FAT_NULL && printed < m.size)
    {
        unsigned int chunk = m.size - printed;
        if (chunk > BLOCK_SIZE)
            chunk = BLOCK_SIZE;
        fwrite(D + blkaddr(blk), 1, chunk, stdout);
        printed += chunk;
        blk = fat_get(blk);
    }
    fflush(stdout);
}

unsigned int vd_chdir(unsigned int cbn, const char *path,
                      char *cwd_out, const char *cwd_in)
{
    if (path == NULL || path[0] == '\0' || strcmp(path, "/") == 0)
    {
        if (cwd_out)
            cwd_out[0] = '\0';
        return RBN;
    }

    int is_dir = 0;
    unsigned int par_dbn;
    char leaf[23];
    unsigned int target = resolve_path(cbn, path, &is_dir, &par_dbn, leaf);

    if (target == FAT_NULL || !is_dir)
        return 0;

    if (cwd_out != NULL && cwd_in != NULL)
    {
        if (path[0] == '/')
        {
            /* absolute path: strip trailing slashes and store */
            char p[MAX_PATH];
            safe_copy(p, path, sizeof(p));
            int ln = (int)strlen(p);
            while (ln > 1 && p[ln - 1] == '/')
                p[--ln] = '\0';
            safe_copy(cwd_out, p, MAX_PATH);
        }
        else
        {
            /* relative path: walk each token */
            char cur_cwd[MAX_PATH];
            safe_copy(cur_cwd, cwd_in, sizeof(cur_cwd));

            char pbuf[MAX_PATH];
            safe_copy(pbuf, path, sizeof(pbuf));
            int pln = (int)strlen(pbuf);
            while (pln > 1 && pbuf[pln - 1] == '/')
                pbuf[--pln] = '\0';

            char *tok = strtok(pbuf, "/");
            while (tok != NULL)
            {
                if (strcmp(tok, ".") == 0)
                {
                    /* stay */
                }
                else if (strcmp(tok, "..") == 0)
                {
                    char *sl = strrchr(cur_cwd, '/');
                    if (sl)
                        *sl = '\0';
                    else
                        cur_cwd[0] = '\0';
                }
                else
                {
                    int clen = (int)strlen(cur_cwd);
                    int tlen = (int)strlen(tok);
                    if (clen + 1 + tlen + 1 <= MAX_PATH)
                    {
                        cur_cwd[clen] = '/';
                        memcpy(cur_cwd + clen + 1, tok, (size_t)(tlen + 1));
                    }
                }
                tok = strtok(NULL, "/");
            }
            safe_copy(cwd_out, cur_cwd, MAX_PATH);
        }
    }
    return target;
}