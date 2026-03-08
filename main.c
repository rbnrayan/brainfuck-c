#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <termios.h>
#include <sys/stat.h>

#define TODO(msg)               \
    do {                        \
        fprintf(stderr, msg);   \
        abort();                \
    } while (0)

#define BF_MEM_SIZE 16000
#define BF_STACK_SIZE 512

struct stack {
    size_t values[BF_STACK_SIZE];
    size_t top;
};

void stack_push(struct stack *st, size_t value)
{
    if (st->top >= BF_STACK_SIZE) {
        fprintf(stderr, "Abort: stack overflow\n");
        abort();
    }
    st->values[st->top++] = value;
}

ssize_t stack_pop(struct stack *st)
{
    if (st->top <= 0) {
        return -1;
    }
    return st->values[st->top--];
}

ssize_t stack_peek(struct stack *st)
{
    if (st->top <= 0) {
        return -1;
    }
    return st->values[st->top-1];
}

void bf_interpret(const char *src)
{
    uint8_t mem[BF_MEM_SIZE] = {0};
    uint8_t *mem_ptr = mem;
    struct stack jmp_table = {
        .values = {0},
        .top = 0
    };

    size_t src_len = strlen(src);
    for (size_t src_counter = 0; src_counter < src_len; src_counter++) {
        switch (src[src_counter]) {
        case '+':
            (*mem_ptr)++;
            break;
        case '-':
            (*mem_ptr)--;
            break;
        case '>':
            if (mem_ptr >= mem + BF_MEM_SIZE-1) {
                mem_ptr = mem;
            }
            else {
                mem_ptr++;
            }
            break;
        case '<':
            if (mem_ptr <= mem) {
                mem_ptr = mem + BF_MEM_SIZE-1;
            }
            else {
                mem_ptr--;
            }
            break;
        case '[':
            if (*mem_ptr == 0) {
                while (src[++src_counter] != ']');
            }
            else {
                stack_push(&jmp_table, src_counter);
            }
            break;
        case ']':
            if (*mem_ptr == 0) {
                stack_pop(&jmp_table);
            }
            else {
                ssize_t jmp_to = stack_peek(&jmp_table);
                if (jmp_to == -1) {
                    fprintf(stderr, "Error: missing `[` pair\n");
                    exit(1);
                }
                src_counter = jmp_to;
            }
            break;
        case '.':
            printf("%c", *mem_ptr);
            break;
        case ',':
            *mem_ptr = fgetc(stdin);
            break;
        case ';':
            while (src[++src_counter] != '\n');
            break;
        case '\n':
        case '\r':
        case ' ':
            continue;
        default:
            fprintf(stderr, "Error: unsupported `%c`\n", src[src_counter]);
            exit(1);
        }
    }
}

int ttyfd = STDIN_FILENO;
struct termios default_termios;

void tty_raw(void)
{
    struct termios raw = default_termios;
    raw.c_iflag &= ~(BRKINT | INPCK | IXON);
    raw.c_lflag &= ~(ECHO | ICANON);

    if (tcsetattr(ttyfd, TCSAFLUSH, &raw) == -1) {
        perror("tcsetattr");
        exit(1);
    }
}

void tty_reset(void)
{
    tcsetattr(ttyfd, TCSAFLUSH, &default_termios);
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <file>\n", argv[0]);
        return 1;
    }

    if (!isatty(ttyfd)) {
        fprintf(stderr, "Error: stdin is not a tty\n");
        return 1;
    }
    /* used to restore tty settings */
    if (tcgetattr(ttyfd, &default_termios) == -1) {
        perror("tcgetattr");
        return 1;
    }
    if (atexit(tty_reset) != 0) {
        fprintf(stderr, "Error: atexit() failure\n");
        return 1;
    }

    const char *path = argv[1];
    FILE *fp = fopen(path, "rb");
    if (fp == NULL) {
        perror("fopen");
        return 1;
    }

    struct stat fp_stat;
    if (fstat(fileno(fp), &fp_stat) != 0) {
        perror("fstat");
        fclose(fp);
        return 1;
    }

    char *src = malloc(sizeof(char) * fp_stat.st_size);
    if (src == NULL) {
        perror("malloc");
        return 1;
    }

    if (fread(src, fp_stat.st_size, 1, fp) != 1) {
        fprintf(stderr, "fread(): cannot read file `%s'\n", path);
        fclose(fp);
        return 1;
    }
    src[fp_stat.st_size-1] = '\0';
    fclose(fp);

    tty_raw();
    bf_interpret(src);

    free(src);
    return 0;
}

