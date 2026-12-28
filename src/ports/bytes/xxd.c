#define FLAG_e 1UL
#define FLAG_i 2UL
#define FLAG_p 4UL
#define FLAG_r 8UL
#define FLAG_c 16UL
#define FLAG_g 32UL
#define FLAG_l 64UL
#define FLAG_o 128UL
#define FLAG_s 256UL
/* Toybox xxd, Copyright 2015 The Android Open Source Project.
 * Adapted for Clarice. See THIRD_PARTY.md and licenses/toybox-rev.txt. */
#include "../compat.h"
#include "../../help-output.h"
#include <ctype.h>
#include <getopt.h>
#include <limits.h>
#define FLAG(x) (toys.optflags & FLAG_##x)
static struct {
    char **optargs;
    int optc, exitval;
    unsigned long optflags;
} toys;
static unsigned char toybuf[4096];
static struct {
    long s, g, o, l, c;
} TT;
static void error_exit(const char *msg) {
    fprintf(stderr, "xxd: %s\n", msg);
    exit(2);
}
static void perror_exit(const char *msg) {
    fprintf(stderr, "xxd: %s: %s\n", msg, strerror(errno));
    exit(1);
}
static void perror_msg_raw(const char *name) {
    fprintf(stderr, "xxd: %s: %s\n", name, strerror(errno));
    toys.exitval = 1;
}
static void do_xxd(int fd, char *name) {
    FILE *fp = (fd == 0 ? stdin : fopen(name, "r"));
    if (!fp)
        perror_exit("open");
    long long pos = 0;
    long long limit = TT.l;
    int i, j, k, len, space, c = TT.c ?: sizeof(toybuf);

    if (FLAG(s)) {
        if (fseek(fp, TT.s, SEEK_SET))
            perror_exit("seek");
        pos = TT.s;
        if (limit)
            limit += TT.s;
    }

    while ((!FLAG(l) || TT.l) &&
           (len = fread(toybuf, 1, (limit && limit - pos < c) ? limit - pos : c, fp)) > 0) {
        port_poll();
        if (FLAG(p)) {
            /* Plain hex needs neither grouping nor a printf conversion per byte. */
            static const char digits[] = "0123456789abcdef";
            char pair[128];
            for (int start = 0; start < len;) {
                int used = 0;
                while (start < len && used < (int)sizeof pair) {
                    unsigned byte = toybuf[start++];
                    pair[used++] = digits[byte >> 4];
                    pair[used++] = digits[byte & 15];
                }
                if (fwrite(pair, 1, used, stdout) != (size_t)used)
                    perror_exit("write");
            }
            pos += len;
            if (TT.c)
                putchar('\n');
            continue;
        }
        if (!FLAG(p))
            printf("%08lx: ", (unsigned long)(TT.o + pos));
        pos += len;
        space = 2 * TT.c;
        space += TT.g ? (TT.c + TT.g - 1) / TT.g + 1 : 2;

        for (i = 0, j = 1; i < len;) {
            // Insert padding for short groups in little-endian mode.
            if (FLAG(e) && j == 1 && (len - i) < TT.g) {
                for (k = 0; k < (TT.g - (len - i)); k++) {
                    space -= printf("  ");
                    j++;
                }
            }

            space -= printf("%02x", toybuf[FLAG(e) ? (i + TT.g - j) : i]);
            i++, j += 2;
            if (!FLAG(p) && TT.g && !(i % TT.g)) {
                putchar(' ');
                space--;
                j = 1;
            }
        }

        if (!FLAG(p)) {
            while (space-- > 0)
                putchar(' ');
            for (i = 0; i < len; i++)
                putchar((toybuf[i] >= ' ' && toybuf[i] <= '~') ? toybuf[i] : '.');
        }
        if (TT.c || !FLAG(p))
            putchar('\n');
    }
    if (!TT.c && FLAG(p))
        putchar('\n');
    if (ferror(fp))
        perror_exit("read");
    if (fd && fclose(fp))
        perror_exit("close");
}

static void do_xxd_include(int fd, char *name) {
    int c = 1, i, len;

    /* Emit initializer bytes without choosing a C symbol from an HFS filename. */
    long remaining = FLAG(l) ? TT.l : -1;
    if (FLAG(s) && lseek(fd, TT.s, SEEK_SET) < 0)
        perror_exit("seek");
    len = 0;
    while (remaining) {
        size_t request = sizeof(toybuf);
        if (remaining > 0 && (unsigned long)remaining < request)
            request = remaining;
        len = read(fd, toybuf, request);
        if (len <= 0)
            break;
        if (remaining > 0)
            remaining -= len;
        port_poll();
        for (i = 0; i < len; ++i) {
            printf("%s0x%02x", c > 1 ? ", " : "  ", (unsigned char)toybuf[i]);
            if (c++ == TT.c) {
                printf(",\n");
                c = 1;
            }
        }
    }
    if (len < 0)
        perror_msg_raw(name);
    if (c > 1)
        putchar('\n');
    if (fd)
        close(fd);
}

static int dehex(char ch) {
    if (ch >= '0' && ch <= '9')
        return ch - '0';
    if (ch >= 'a' && ch <= 'f')
        return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F')
        return ch - 'A' + 10;
    return (ch == '\n') ? -2 : -1;
}

static int strict;
static void do_xxd_reverse(int fd, char *name) {
    FILE *fp = (fd == 0 ? stdin : fopen(name, "r"));
    if (!fp)
        perror_exit("open");
    int tmp;

    if (!FLAG(p) || FLAG(i))
        error_exit("use -rp for plain hex reverse");
    if (strict) {
        int high = -1, ch;
        unsigned poll = 0;
        while ((ch = fgetc(fp)) != EOF) {
            if (!(poll++ & 1023))
                port_poll();
            if (isspace((unsigned char)ch))
                continue;
            int digit = dehex(ch);
            if (digit < 0)
                error_exit("invalid hex");
            if (high < 0)
                high = digit;
            else {
                if (fputc(high * 16 + digit, stdout) == EOF)
                    perror_exit("write");
                high = -1;
            }
        }
        if (ferror(fp))
            perror_exit("read");
        if (high >= 0)
            error_exit("incomplete hex");
        if (fd && fclose(fp))
            perror_exit("close");
        return;
    }
    while (!feof(fp) && !ferror(fp)) {
        port_poll();
        int col = 0;
        // A plain hexdump can have as many bytes per line as you like,
        // but a non-plain hexdump assumes garbage after it's seen the
        // specified number of bytes.
        while (FLAG(p) || !TT.c || col < TT.c) {
            int n1, n2;

            // If we're at EOF or EOL or we read some non-hex...
            if ((n1 = n2 = dehex(fgetc(fp))) < 0 || (n2 = dehex(fgetc(fp))) < 0) {
                // If we're at EOL, start on that line.
                if (n1 == -2 || n2 == -2)
                    continue;
                // Otherwise, skip to the next line.
                break;
            }

            fputc((n1 << 4) | (n2 & 0xf), stdout);
            col++;

            // Is there any grouping going on? Ignore a single space.
            tmp = fgetc(fp);
            if (tmp != ' ')
                ungetc(tmp, fp);
        }

        // Skip anything else on this line (such as the ASCII dump).
        while ((tmp = fgetc(fp)) != EOF && tmp != '\n')
            ;
    }

    if (ferror(fp))
        perror_msg_raw(name);
    if (fd && fclose(fp))
        perror_exit("close");
}

void xxd_main(void) {
    // Plain style is 30 bytes/line, no grouping.
    if (!FLAG(c))
        TT.c = FLAG(p) ? 30 : FLAG(i) ? 12 : 16;
    if (FLAG(e) && !FLAG(g))
        TT.g = 4;
    if (FLAG(p) && !FLAG(g))
        TT.g = TT.c;
    if ((!TT.c && !FLAG(p)) || (FLAG(e) && (!TT.g || FLAG(p) || FLAG(i))))
        error_exit("incompatible grouping");

    char *name = toys.optargs[0];
    if (FLAG(i)) {
        int fd = name && strcmp(name, "-") ? open(name, O_RDONLY) : 0;
        if (fd < 0)
            perror_exit("open");
        do_xxd_include(fd, name ? name : "stdin");
    } else {
        int named = name && strcmp(name, "-");
        if (FLAG(r))
            do_xxd_reverse(named, name);
        else
            do_xxd(named, name);
    }
}

static long number(char *s) {
    char *end;
    errno = 0;
    long value = strtol(s, &end, !strncmp(s, "0x", 2) ? 16 : 10);
    if (errno || end == s || *end || value < 0)
        error_exit("invalid number");
    return value;
}

int upstream_main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(1, "Usage: xxd [--output NEW] [OPTIONS] [FILE]\n"
                              "Display bytes as hex and text. Without FILE, read stdin.\n"
                              "  -p\tPlain hex. Use -rp to decode it.\n"
                              "  -Srp\tReject invalid or odd hex. -rp skips malformed line tails.\n"
                              "  -i\tC initializer bytes without a declaration.\n"
                              "  -c N\tBytes per row, up to 256. Use -c 0 with -p to unwrap.\n"
                              "  -g N, -e\tGroup N bytes or display little-endian groups.\n"
                              "  -s N, -l N\tSkip N bytes or limit display to N bytes.\n"
                              "  -o N\tAdd N to displayed addresses.\n"
                              "Put --output first to create a new file only on success.\n"
                              "Example: xxd --output file.bin -Srp file.hex\n");
    optind = 0;
    TT.g = 2;
    int c;
    while ((c = getopt(argc, argv, "+Seiprc:g:l:o:s:")) != -1) {
        switch (c) {
            case 'S':
                strict = 1;
                break;
            case 'e':
                toys.optflags |= FLAG_e;
                break;
            case 'i':
                toys.optflags |= FLAG_i;
                break;
            case 'p':
                toys.optflags |= FLAG_p;
                break;
            case 'r':
                toys.optflags |= FLAG_r;
                break;
            case 'c':
                toys.optflags |= FLAG_c;
                break;
            case 'g':
                toys.optflags |= FLAG_g;
                break;
            case 'l':
                toys.optflags |= FLAG_l;
                break;
            case 'o':
                toys.optflags |= FLAG_o;
                break;
            case 's':
                toys.optflags |= FLAG_s;
                break;
            default:
                error_exit("unsupported option");
        }
        switch (c) {
            case 'c':
                TT.c = number(optarg);
                if (TT.c < 0 || TT.c > 256)
                    error_exit("columns out of range");
                break;
            case 'g':
                TT.g = number(optarg);
                if (TT.g < 0)
                    error_exit("negative grouping");
                break;
            case 'l':
                TT.l = number(optarg);
                break;
            case 'o':
                TT.o = number(optarg);
                break;
            case 's':
                TT.s = number(optarg);
                break;
        }
    }
    if (TT.l < 0 || TT.s < 0 || TT.g > 256)
        error_exit("invalid range");
    if (strict && !FLAG(r))
        error_exit("strict requires reverse");
    if (FLAG(r) && (FLAG(i) || FLAG(s) || FLAG(e) || FLAG(l) || FLAG(o)))
        error_exit("incompatible reverse options");
    toys.optargs = argv + optind;
    toys.optc = argc - optind;
    if (toys.optc > 1)
        error_exit("too many operands");
    xxd_main();
    if (fflush(stdout) == EOF || ferror(stdout))
        return 1;
    return toys.exitval;
}
