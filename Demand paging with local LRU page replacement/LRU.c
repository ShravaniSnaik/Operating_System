#include <stdio.h>
#include <stdlib.h>

#define ROWS 1080
#define COLS 1920
#define PAGE_SIZE 4096
#define MAX_PAGES 5000

typedef struct Node
{
    int page;
    struct Node *prev, *next;
} Node;

Node *head, *tail;
Node *PT[MAX_PAGES];

long long mem_accesses, page_faults;
int frames, used_frames;

void reset_LRU()
{
    head = tail = NULL;
    for (int i = 0; i < MAX_PAGES; i++)
        PT[i] = NULL;
    mem_accesses = 0;
    page_faults = 0;
    used_frames = 0;
}

void move_to_front(Node *node)
{
    if (node == head)
        return;

    if (node == tail)
    {
        tail = node->prev;
        if (tail)
            tail->next = NULL;
    }
    else
    {
        node->prev->next = node->next;
        node->next->prev = node->prev;
    }

    node->prev = NULL;
    node->next = head;
    if (head)
        head->prev = node;
    head = node;
}

void insert_front(int page)
{
    Node *node = (Node *)malloc(sizeof(Node));
    node->page = page;
    node->prev = NULL;
    node->next = head;

    if (head)
        head->prev = node;
    head = node;

    if (!tail)
        tail = node;

    PT[page] = node;
}

void remove_tail()
{
    if (!tail)
        return;

    Node *tmp = tail;
    PT[tmp->page] = NULL;

    if (tail->prev)
    {
        tail = tail->prev;
        tail->next = NULL;
    }
    else
    {
        head = tail = NULL;
    }

    free(tmp);
}

void page_access(long long addr)
{
    int page = addr / PAGE_SIZE;

    if (PT[page])
    {
        move_to_front(PT[page]);
    }
    else
    {
        page_faults++;
        if (used_frames < frames)
        {
            insert_front(page);
            used_frames++;
        }
        else
        {
            remove_tail();
            insert_front(page);
        }
    }
}

void simulate_run(int scheme, int k)
{

    long long base = 0;

    long long base_R = 0, base_G = 0, base_B = 0;
    long long base_r = 0, base_g = 0, base_b = 0;
    long long base_RGB = 0, base_rgb = 0;
    long long base_RP = 0, base_GP = 0, base_BP = 0;
    long long base_rp = 0, base_gp = 0, base_bp = 0;
    long long base_rgbp = 0;

    long long size_char = ROWS * COLS;
    long long size_struct = ROWS * COLS * 4;
    long long ptr_block = ROWS * 8;

    switch (scheme)
    {
    case 1:
        base_R = base;
        base_G = base_R + size_char;
        base_B = base_G + size_char;

        base_r = base_B + size_char;
        base_g = base_r + size_char;
        base_b = base_g + size_char;
        break;

    case 2:
        base_RGB = base;
        base_rgb = base_RGB + (ROWS * COLS * 3);
        break;

    case 3:
        base_RGB = base;
        base_rgb = base_RGB + size_struct;
        break;

    case 4:
        base_RP = base;
        base_GP = base_RP + ptr_block;
        base_BP = base_GP + ptr_block;

        base_R = base_BP + ptr_block;
        base_G = base_R + size_char;
        base_B = base_G + size_char;

        base_rp = base_B + size_char;
        base_gp = base_rp + ptr_block;
        base_bp = base_gp + ptr_block;

        base_r = base_bp + ptr_block;
        base_g = base_r + size_char;
        base_b = base_g + size_char;
        break;

    case 5:
        base_RP = base;
        base_RGB = base_RP + ptr_block;
        base_rgbp = base_RGB + (ROWS * COLS * 3);
        break;

    case 6:
        base_RP = base;
        base_RGB = base_RP + ptr_block;
        base_rgbp = base_RGB + size_struct;
        break;
    }

    for (int i = 0; i < ROWS; i++)
    {
        for (int j = 0; j < COLS; j++)
        {

            int rs = i - k;
            if (rs < 0)
                rs = 0;
            int re = i + k;
            if (re >= ROWS)
                re = ROWS - 1;
            int cs = j - k;
            if (cs < 0)
                cs = 0;
            int ce = j + k;
            if (ce >= COLS)
                ce = COLS - 1;

            for (int row = rs; row <= re; row++)
            {
                for (int col = cs; col <= ce; col++)
                {

                    if ((row - i) * (row - i) + (col - j) * (col - j) <= k * k)
                    {

                        long long offset = row * COLS + col;

                        switch (scheme)
                        {

                        case 1:
                            page_access(base_R + offset);
                            page_access(base_G + offset);
                            page_access(base_B + offset);
                            mem_accesses += 3;
                            break;

                        case 2:
                            page_access(base_RGB + offset * 3);
                            page_access(base_RGB + offset * 3 + 1);
                            page_access(base_RGB + offset * 3 + 2);
                            mem_accesses += 3;
                            break;

                        case 3:
                            page_access(base_RGB + offset * 4);
                            mem_accesses += 1;
                            break;

                        case 4:
                            page_access(base_RP + row * 8);
                            page_access(base_R + offset);

                            page_access(base_GP + row * 8);
                            page_access(base_G + offset);

                            page_access(base_BP + row * 8);
                            page_access(base_B + offset);

                            mem_accesses += 6;
                            break;

                        case 5:
                        {
                            long long row_base = base_RGB + row * (COLS * 3);

                            page_access(base_RP + row * 8);
                            page_access(row_base + col * 3);
                            page_access(row_base + col * 3 + 1);
                            page_access(row_base + col * 3 + 2);

                            mem_accesses += 6;
                            break;
                        }

                        case 6:
                        {
                            long long row_base = base_RGB + row * (COLS * 4);

                            page_access(base_RP + row * 8);
                            page_access(row_base + col * 4);

                            mem_accesses += 2;
                            break;
                        }
                        }
                    }
                }
            }

            long long offset = i * COLS + j;

            switch (scheme)
            {

            case 1:
                page_access(base_r + offset);
                page_access(base_g + offset);
                page_access(base_b + offset);
                mem_accesses += 3;
                break;

            case 2:
                page_access(base_rgb + offset * 3);
                page_access(base_rgb + offset * 3 + 1);
                page_access(base_rgb + offset * 3 + 2);
                mem_accesses += 3;
                break;

            case 3:
                page_access(base_rgb + offset * 4);
                mem_accesses += 1;
                break;

            case 4:
                page_access(base_rp + i * 8);
                page_access(base_r + offset);

                page_access(base_gp + i * 8);
                page_access(base_g + offset);

                page_access(base_bp + i * 8);
                page_access(base_b + offset);

                mem_accesses += 6;
                break;

            case 5:
            {
                long long row_base = base_rgbp + i * (COLS * 3);

                page_access(base_rgbp + i * 8);
                page_access(row_base + j * 3);
                page_access(row_base + j * 3 + 1);
                page_access(row_base + j * 3 + 2);

                mem_accesses += 6;
                break;
            }

            case 6:
            {
                long long row_base = base_rgbp + i * (COLS * 4);

                page_access(base_rgbp + i * 8);
                page_access(row_base + j * 4);

                mem_accesses += 2;
                break;
            }
            }
        }
    }
}

int main(int argc, char *argv[])
{

    if (argc != 3)
    {
        printf("Usage: %s k f\n", argv[0]);
        return 0;
    }

    int k = atoi(argv[1]);
    frames = atoi(argv[2]);

    printf("+++ k = %d, f = %d\n", k, frames);

    for (int s = 1; s <= 6; s++)
    {

        reset_LRU();
        simulate_run(s, k);

        double rate = (double)page_faults * 100.0 / mem_accesses;
        double time = mem_accesses * 100e-9 + page_faults * 10e-3;

        switch (s)
        {
        case 1:
            printf("+++ Scheme 1: Three static arrays\n");
            break;
        case 2:
            printf("+++ Scheme 2: One static array of char\n");
            break;
        case 3:
            printf("+++ Scheme 3: One static array of struct\n");
            break;
        case 4:
            printf("+++ Scheme 4: Three dynamic arrays\n");
            break;
        case 5:
            printf("+++ Scheme 5: One dynamic array of char\n");
            break;
        case 6:
            printf("+++ Scheme 6: One dynamic array of struct\n");
            break;
        }

        printf("Total number of memory accesses = %lld\n", mem_accesses);
        printf("Total number of page faults = %lld\n", page_faults);
        printf("Page fault rate (percentage) = %.2f\n", rate);
        printf("Total memory access time = %.2f sec\n", time);

        printf("\n\n");
    }

    return 0;
}