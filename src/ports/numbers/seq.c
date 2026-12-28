/* Adapted 2026-12-23 from Toybox seq.c (6a0c0ef5) and sbase seq.c
 * (c546c3a5). Copyright 2006 Rob Landley <rob@landley.net> and sbase
 * contributors. See THIRD_PARTY.md. Extend the integer fast path to
 * fixed decimals, avoiding accumulated float error and non-finite steps. */
#define COMMAND "seq"
#define HELP "Usage: seq [-w | -f FORMAT] [-s SEP] [FIRST [STEP]] LAST\n" \
"List numbers through LAST. FIRST and STEP default to 1. Use a negative step to count down.\n" \
"  -w\tPad numbers with zeros to equal width.\n  -s SEP\tSeparate values with SEP instead of a newline.\n" \
"  -f FORMAT\tOne fixed-point conversion such as %06.2f. Width up to 255, precision up to 18. Use %% for a percent sign.\n" \
"Use decimal numbers that fit signed 64 bits at their common precision. A zero step is invalid.\nExamples\n  seq 10 -2 2\n  seq -s , 0 .25 1\n" \
"Exit 0 on success, 1 on write failure, 2 on invalid input, 130 on interruption.\n"
#include "numeric.h"
typedef struct {
    int64_t value;
    int scale;
} Decimal;
static int precision, width, zeros, explicit_precision;
static const char *prefix = "", *suffix = "";
static size_t prefix_length;
static Decimal decimal(const char *s) {
    int negative = *s == '-', point = 0, digits = 0;
    if (negative || *s == '+')
        ++s;
    Decimal d = {0, 0};
    while (*s) {
        if (*s == '.' && !point) {
            point = 1;
            ++s;
            continue;
        }
        if (*s < '0' || *s > '9' || (point && ++d.scale > 18))
            usage();
        int x = *s++ - '0';
        if (__builtin_mul_overflow(d.value, 10, &d.value) ||
            __builtin_add_overflow(d.value, negative ? -x : x, &d.value))
            fatal(2, "number out of range");
        ++digits;
    }
    if (!digits)
        usage();
    return d;
}
static int64_t scaled(Decimal d, int target) {
    while (d.scale++ < target)
        if (__builtin_mul_overflow(d.value, 10, &d.value))
            fatal(2, "common precision out of range");
    return d.value;
}
static int field(const char **p, int max) {
    int n = 0;
    while (**p >= '0' && **p <= '9') {
        n = 10 * n + *(*p)++ - '0';
        if (n > max)
            usage();
    }
    return n;
}
static void format(const char *p) {
    prefix = p;
    while (*p) {
        if (*p == '%') {
            if (p[1] != '%')
                break;
            ++p;
        }
        ++p;
    }
    prefix_length = p - prefix;
    if (!*p)
        usage();
    ++p;
    zeros = *p == '0';
    width = field(&p, 255);
    precision = 6;
    explicit_precision = 1;
    if (*p == '.') {
        ++p;
        precision = field(&p, 18);
    }
    if (*p != 'f' && *p != 'F')
        usage();
    suffix = ++p;
    while (*p) {
        if (*p++ == '%' && *p++ != '%')
            usage();
    }
}
static void literal(const char *p, size_t n) {
    while (n) {
        if (*p == '%') {
            ++p;
            --n;
        }
        emit(p++, 1);
        --n;
    }
}
static size_t render(char *buf, int64_t value, int scale) {
    uint64_t n = value < 0 ? 0 - (uint64_t)value : (uint64_t)value;
    /* If fewer digits were requested, round half away from zero. */
    while (scale > precision) {
        int up = scale == precision + 1 && n % 10 >= 5;
        n = n / 10 + up;
        --scale;
    }
    char *p = buf;
    if (value < 0)
        *p++ = '-';
    char digits[24];
    int len = 0;
    do {
        digits[len++] = '0' + n % 10;
        n /= 10;
    } while (n);
    while (len <= scale)
        digits[len++] = '0';
    while (len > scale)
        *p++ = digits[--len];
    if (precision)
        *p++ = '.';
    while (len)
        *p++ = digits[--len];
    while (scale++ < precision)
        *p++ = '0';
    return p - buf;
}
/* Batch short integer lines through one small buffer in the hot path.
 * The loop stops on a checked add, including at either signed endpoint. */
static void integers(int32_t i, int32_t step, int32_t last) {
    char buffer[512], digits[12];
    size_t used = 0;
    for (;;) {
        port_poll();
        uint32_t n = i < 0 ? 0 - (uint32_t)i : (uint32_t)i;
        int len = 0;
        do {
            digits[len++] = '0' + n % 10;
            n /= 10;
        } while (n);
        if (i < 0)
            buffer[used++] = '-';
        while (len)
            buffer[used++] = digits[--len];
        buffer[used++] = '\n';
        if (used > sizeof(buffer) - 12) {
            emit(buffer, used);
            used = 0;
        }
        if (__builtin_add_overflow(i, step, &i) || (step > 0 ? i > last : i < last))
            break;
    }
    emit(buffer, used);
}
static int run(int argc, char **argv) {
    const char *sep = "\n", *fmt = NULL;
    int pad = 0;
    ++argv;
    --argc;
    while (argc && argv[0][0] == '-') {
        const char *p = argv[0] + 1;
        if (*p == '.' || (*p >= '0' && *p <= '9'))
            break;
        ++argv;
        --argc;
        if (!strcmp(p, "-"))
            break;
        if (!*p)
            usage();
        while (*p) {
            char k = *p++;
            if (k == 'w') {
                pad = 1;
                continue;
            }
            if (k != 's' && k != 'f')
                usage();
            const char *arg = p;
            if (!*p) {
                if (!argc)
                    usage();
                arg = *argv++;
                --argc;
            }
            if (k == 's')
                sep = arg;
            else
                fmt = arg;
            break;
        }
    }
    if (argc < 1 || argc > 3 || (fmt && pad))
        usage();
    if (fmt)
        format(fmt);
    Decimal a = decimal(argc > 1 ? argv[0] : "1"), d = decimal(argc == 3 ? argv[1] : "1"),
            b = decimal(argv[argc - 1]);
    int scale = a.scale > d.scale ? a.scale : d.scale;
    if (b.scale > scale)
        scale = b.scale;
    if (!explicit_precision)
        precision = scale;
    int64_t first = scaled(a, scale), last = scaled(b, scale), step = scaled(d, scale);
    if (!step)
        fatal(2, "step cannot be zero");
    if (step > 0 ? first > last : first < last)
        return 0;
    uint64_t span = step > 0 ? (uint64_t)last - first : (uint64_t)first - last;
    uint64_t magnitude = step > 0 ? (uint64_t)step : 0 - (uint64_t)step;
    if (span / magnitude >= INT32_MAX)
        fatal(2, "sequence too long");
    if (!fmt && !scale && !pad && !strcmp(sep, "\n") && first >= INT32_MIN && first <= INT32_MAX &&
        last >= INT32_MIN && last <= INT32_MAX && step >= INT32_MIN && step <= INT32_MAX) {
        integers(first, step, last);
        return 0;
    }
    char buffer[48];
    if (pad) {
        zeros = 1;
        int l = render(buffer, first, scale), r = render(buffer, last, scale);
        width = l > r ? l : r;
    }
    for (int64_t i = first;;) {
        port_poll();
        if (i != first)
            emit(sep, strlen(sep));
        if (!fmt && !scale && !pad && i >= INT32_MIN && i <= INT32_MAX) {
            if (fprintf(stdout, "%ld", (long)i) < 0)
                fatal(1, "write failed");
        } else {
            literal(prefix, prefix_length);
            size_t n = render(buffer, i, scale), start = 0;
            if (zeros && i < 0) {
                emit("-", 1);
                start = 1;
            }
            for (int j = n; j < width; j++)
                emit(zeros ? "0" : " ", 1);
            emit(buffer + start, n - start);
            literal(suffix, strlen(suffix));
        }
        if (__builtin_add_overflow(i, step, &i) || (step > 0 ? i > last : i < last))
            break;
    }
    emit("\n", 1);
    return 0;
}
