/* Decimal seconds on the System 6 tick clock. Validate every operand before
 * waiting and round the sum up once, so many short waits do not add ticks. */
#include <ctype.h>
#include <limits.h>

extern int cli_pause_ticks(unsigned long);

static int add_duration(const char *text, unsigned *seconds, unsigned long *nanos) {
    while (isspace((unsigned char)*text))
        text++;
    int negative = *text == '-';
    if (*text == '+' || negative)
        text++;
    char *end = (char *)text;
    unsigned long whole = 0;
    if (isdigit((unsigned char)*text)) {
        errno = 0;
        whole = strtoul(text, &end, 10);
        if (errno || whole > UINT_MAX)
            return 0;
    } else if (*text != '.' || !isdigit((unsigned char)text[1]))
        return 0;

    const char *digits = end;
    if (*end == '.') {
        digits = ++end;
        while (isdigit((unsigned char)*end))
            end++;
        if (end - digits > 9)
            return 0;
    }
    if (*end && end[1])
        return 0;
    unsigned long unit = 1;
    switch (*end) {
        case 's':
        case 0:
            break;
        case 'm':
            unit = 60;
            break;
        case 'h':
            unit = 3600;
            break;
        case 'd':
            unit = 86400;
            break;
        default:
            return 0;
    }

    /* Multiply the fraction by the unit from right to left. Even for
       days the carry is below 86400. No floating point or 64-bit divide. */
    unsigned long carry = 0, fraction = 0;
    while (digits < end) {
        unsigned long value = (*--end - '0') * unit + carry;
        carry = value / 10;
        fraction = fraction / 10 + value % 10 * 100000000UL;
    }
    if (negative && (whole || carry || fraction))
        return 0;
    fraction += *nanos;
    if (fraction >= 1000000000UL) {
        fraction -= 1000000000UL;
        carry++;
    }
    if (carry > UINT_MAX - *seconds || whole > (UINT_MAX - *seconds - carry) / unit)
        return 0;
    *seconds += whole * unit + carry;
    *nanos = fraction;
    return *seconds != UINT_MAX || !fraction;
}
