/* StuffIt method 15. Format reference and supported subset: UPSTREAM.md. */
#include "../../update/crc32.h"

typedef struct ArsenicBits {
    FILE *file;
    uint32_t packed;
    uint32_t span, value;
    unsigned byte, bits;
    int error;
} ArsenicBits;

typedef struct ArsenicModel {
    uint16_t *weights;
    unsigned count, total, step, limit;
} ArsenicModel;

typedef struct ArsenicOutput {
    UpdateCRC32 crc;
    uint32_t remaining;
    unsigned used, repeat;
    unsigned char previous;
    short ref;
} ArsenicOutput;

static unsigned arsenic_bit(ArsenicBits *bits) {
    if (!bits->bits) {
        int next = bits->packed ? getc(bits->file) : EOF;
        if (next == EOF) {
            bits->error = cancelled ? userCanceledErr : paramErr;
            return 0;
        }
        --bits->packed;
        bits->byte = (unsigned)next;
        bits->bits = 8;
    }
    return (bits->byte >> --bits->bits) & 1;
}

static void arsenic_model(ArsenicModel *model, uint16_t *weights, unsigned count, unsigned step,
                          unsigned limit) {
    *model = (ArsenicModel){weights, count, count * step, step, limit};
    for (unsigned i = 0; i < count; ++i)
        weights[i] = step;
}

/* The stock CPU divides a long by a word in one instruction when the
 * quotient fits in a word. Keep the general form for wider operands. */
static inline uint32_t arsenic_quotient(uint32_t dividend, uint32_t divisor) {
#ifdef __m68k__
    if (divisor <= UINT16_MAX && (dividend >> 16) < divisor) {
        __asm__("divu.w %1,%0" : "+d"(dividend) : "d"((uint16_t)divisor) : "cc");
        return (uint16_t)dividend;
    }
#endif
    return dividend / divisor;
}

static unsigned arsenic_symbol(ArsenicBits *bits, ArsenicModel *model) {
    if (bits->error)
        return 0;
    uint32_t unit = arsenic_quotient(bits->span, model->total);
    if (!unit || bits->value >= bits->span) {
        bits->error = paramErr;
        return 0;
    }
    unsigned target = arsenic_quotient(bits->value, unit);
    unsigned lower = 0;
    unsigned symbol = 0;
    while (symbol + 1 < model->count && lower + model->weights[symbol] <= target)
        lower += model->weights[symbol++];
    uint32_t start = unit * lower;
    bits->value -= start;
    bits->span = symbol + 1 == model->count ? bits->span - start : unit * model->weights[symbol];
    while (bits->span <= (UINT32_C(1) << 24) && !bits->error) {
        unsigned bit = arsenic_bit(bits);
        bits->value = (bits->value << 1) | bit;
        bits->span <<= 1;
    }

    model->weights[symbol] += model->step;
    model->total += model->step;
    if (model->total > model->limit) {
        model->total = 0;
        for (unsigned i = 0; i < model->count; ++i) {
            model->weights[i] = (model->weights[i] + 1) >> 1;
            model->total += model->weights[i];
        }
    }
    return symbol;
}

static uint32_t arsenic_field(ArsenicBits *bits, ArsenicModel *binary, unsigned count) {
    uint32_t value = 0;
    for (unsigned i = 0; i < count; ++i)
        value |= (uint32_t)arsenic_symbol(bits, binary) << i;
    return value;
}

typedef struct ArsenicBlock {
    uint16_t *rows;
    uint32_t *wide_rows;
    unsigned char *high;
    uint32_t capacity;
} ArsenicBlock;

static int arsenic_repeat(ArsenicBlock *block, uint32_t start, uint32_t count,
                          unsigned char value) {
    for (uint32_t i = 0; i < count; ++i) {
        if (block->rows)
            block->rows[start + i] = value;
        else
            block->wide_rows[start + i] = value;
        if ((i & 4095) == 4095) {
            int error = poll_input();
            if (error)
                return error;
        }
    }
    return 0;
}

static int arsenic_column(ArsenicBits *bits, ArsenicBlock *block, uint32_t *length) {
    ArsenicModel selector, ranks[7];
    uint16_t selector_weights[11], rank_weights[254];
    unsigned char alphabet[256];
    static const unsigned char steps[] = {8, 4, 4, 4, 2, 2, 1};
    arsenic_model(&selector, selector_weights, 11, 8, 1024);
    for (unsigned i = 0, start = 2; i < 7; ++i, start *= 2)
        arsenic_model(&ranks[i], rank_weights + start - 2, start, steps[i], 1024);
    for (unsigned i = 0; i < 256; ++i)
        alphabet[i] = i;

    uint32_t used = 0;
    unsigned steps_until_poll = 1;
    unsigned token = arsenic_symbol(bits, &selector);
    while (!bits->error && token != 10) {
        if (!--steps_until_poll) {
            int error = poll_input();
            if (error)
                return error;
            steps_until_poll = 256;
        }
        if (token < 2) {
            uint32_t weight = 1;
            do {
                uint32_t run = weight << token;
                if (run > block->capacity - used)
                    return paramErr;
                int error = arsenic_repeat(block, used, run, alphabet[0]);
                if (error)
                    return error;
                used += run;
                weight <<= 1;
                token = arsenic_symbol(bits, &selector);
            } while (!bits->error && token < 2);
            continue;
        }

        unsigned rank = 1;
        if (token > 2)
            rank = (1U << (token - 2)) + arsenic_symbol(bits, &ranks[token - 3]);
        if (used == block->capacity)
            return paramErr;
        unsigned char next = alphabet[rank];
        memmove(alphabet + 1, alphabet, rank);
        alphabet[0] = next;
        if (block->rows)
            block->rows[used++] = next;
        else
            block->wide_rows[used++] = next;
        token = arsenic_symbol(bits, &selector);
    }
    *length = used;
    return bits->error;
}

static int arsenic_flush(ArsenicOutput *out) {
    int error = write_exact(out->ref, buffer, out->used);
    if (error)
        return error;
    update_crc32_bytes(&out->crc, buffer, out->used);
    out->used = 0;
    return poll_input();
}

static int arsenic_emit(ArsenicOutput *out, unsigned char value, unsigned count) {
    if (count > out->remaining)
        return paramErr;
    out->remaining -= count;
    while (count) {
        unsigned space = sizeof buffer - out->used;
        unsigned chunk = count < space ? count : space;
        memset(buffer + out->used, value, chunk);
        out->used += chunk;
        count -= chunk;
        if (out->used == sizeof buffer) {
            int error = arsenic_flush(out);
            if (error)
                return error;
        }
    }
    return 0;
}

static unsigned char arsenic_mask(uint32_t index) {
    return 1U << (index & 7);
}

static uint32_t arsenic_link(const ArsenicBlock *block, uint32_t index) {
    if (block->wide_rows)
        return block->wide_rows[index];
    uint32_t value = block->rows[index];
    if (block->high && (block->high[index >> 3] & arsenic_mask(index)))
        value += UINT32_C(65536);
    return value;
}

static void arsenic_set_link(ArsenicBlock *block, uint32_t index, uint32_t value) {
    if (block->wide_rows) {
        block->wide_rows[index] = value;
        return;
    }
    block->rows[index] = value;
    if (block->high) {
        unsigned char mask = arsenic_mask(index);
        if (value >= UINT32_C(65536))
            block->high[index >> 3] |= mask;
        else
            block->high[index >> 3] &= (unsigned char)~mask;
    }
}

static int arsenic_reverse_links(ArsenicBlock *block, uint32_t length, unsigned char *visited) {
    unsigned until_poll = 4096;
    for (uint32_t first = 0; first < length; ++first) {
        if (visited[first >> 3] & arsenic_mask(first))
            continue;
        uint32_t previous = first;
        uint32_t current = arsenic_link(block, first);
        /* The counting sort assigns every row a unique destination. Walk each
         * cycle once, turning its backward links into forward links in place. */
        do {
            uint32_t next = arsenic_link(block, current);
            arsenic_set_link(block, current, previous);
            visited[current >> 3] |= arsenic_mask(current);
            previous = current;
            current = next;
            if (!--until_poll) {
                int error = poll_input();
                if (error)
                    return error;
                until_poll = 4096;
            }
        } while (previous != first);
    }
    return 0;
}

static int arsenic_unrotate(ArsenicOutput *out, ArsenicBlock *block, uint32_t length,
                            uint32_t position) {
    if (position >= length)
        return paramErr;
    uint32_t ends[256] = {0};
    uint32_t bytes = (length + 7) >> 3;
    int needs_high = block->rows && length > UINT32_C(65536);
    unsigned char *marks = cli_alloc(needs_high ? bytes * 2 : bytes);
    if (!marks)
        return memFullErr;
    memset(marks, 0, needs_high ? bytes * 2 : bytes);
    block->high = needs_high ? marks + bytes : NULL;

    int error = 0;
    for (uint32_t i = 0; i < length; ++i) {
        unsigned char value = block->rows ? block->rows[i] : block->wide_rows[i];
        ++ends[value];
        if ((i & 4095) == 4095 && (error = poll_input()))
            goto done;
    }

    uint32_t next = 0;
    for (unsigned i = 0; i < 256; ++i) {
        uint32_t count = ends[i];
        ends[i] = next;
        next += count;
    }
    for (uint32_t i = 0; i < length; ++i) {
        unsigned char value = block->rows ? block->rows[i] : block->wide_rows[i];
        arsenic_set_link(block, i, ends[value]++);
        if ((i & 4095) == 4095 && (error = poll_input()))
            goto done;
    }
    error = arsenic_reverse_links(block, length, marks);
    if (error)
        goto done;

    /* Each bucket starts at a row in the sorted first column. The anchor
     * places the search near its symbol without a byte array for all rows. */
    unsigned char anchors[512];
    unsigned shift = 0;
    while (((length - 1) >> shift) >= sizeof anchors)
        ++shift;
    unsigned anchor_count = ((length - 1) >> shift) + 1;
    unsigned symbol = 0;
    for (unsigned i = 0; i < anchor_count; ++i) {
        uint32_t row = (uint32_t)i << shift;
        while (row >= ends[symbol])
            ++symbol;
        anchors[i] = symbol;
    }
    for (uint32_t i = 0; i < length; ++i) {
        unsigned char value = anchors[position >> shift];
        while (position >= ends[value])
            ++value;
        position = arsenic_link(block, position);
        if (out->repeat == 4) {
            error = arsenic_emit(out, out->previous, value);
            out->repeat = 0;
        } else {
            out->repeat = out->repeat && value == out->previous ? out->repeat + 1 : 1;
            out->previous = value;
            if (!out->remaining) {
                error = paramErr;
                break;
            }
            --out->remaining;
            buffer[out->used++] = value;
            if (out->used == sizeof buffer)
                error = arsenic_flush(out);
        }
        if (error)
            break;
    }
done:
    cli_free(marks);
    block->high = NULL;
    return error;
}

static int arsenic_fork(FILE *file, uint32_t packed, uint32_t expanded, short ref) {
    ArsenicBits bits = {file, packed, UINT32_C(1) << 25, 0, 0, 0, 0};
    ArsenicModel binary;
    uint16_t binary_weights[2];
    arsenic_model(&binary, binary_weights, 2, 1, 256);
    for (unsigned i = 0; i < 26; ++i) {
        unsigned bit = arsenic_bit(&bits);
        bits.value = (bits.value << 1) | bit;
    }
    uint32_t signature = arsenic_field(&bits, &binary, 16);
    if (bits.error)
        return bits.error;
    if (signature != 0x7341)
        return paramErr;
    unsigned index_bits = 9 + arsenic_field(&bits, &binary, 4);
    /* Four output bytes can require five transformed bytes. Cap the allocation
     * by the declared fork size as well as the block size in the bitstream. */
    uint32_t capacity = UINT32_C(1) << index_bits;
    if (capacity > expanded && capacity - expanded > expanded / 4)
        capacity = expanded + expanded / 4;
    ArsenicBlock block = {.capacity = capacity};
    ArsenicOutput out = {.remaining = expanded, .ref = ref};
    update_crc32_init(&out.crc);

    int error = 0;
    while (!arsenic_field(&bits, &binary, 1) && !bits.error) {
        if (arsenic_field(&bits, &binary, 1)) {
            error = paramErr; /* Randomized blocks are outside the supported subset. */
            break;
        }
        uint32_t position = arsenic_field(&bits, &binary, index_bits);
        if (!capacity || position >= capacity) {
            error = paramErr;
            break;
        }
        if (!block.rows && !block.wide_rows) {
            if (capacity <= UINT32_C(131072))
                block.rows = cli_alloc(capacity * sizeof *block.rows);
            else
                block.wide_rows = cli_alloc(capacity * sizeof *block.wide_rows);
            if (!block.rows && !block.wide_rows) {
                error = memFullErr;
                break;
            }
        }
        uint32_t length = 0;
        error = arsenic_column(&bits, &block, &length);
        if (!error)
            error = arsenic_unrotate(&out, &block, length, position);
        if (error)
            break;
    }
    if (!error)
        error = bits.error;
    if (!error) {
        uint32_t expected = arsenic_field(&bits, &binary, 32);
        if (bits.error)
            error = bits.error;
        else if (out.remaining || out.repeat == 4 || bits.packed)
            error = paramErr;
        else {
            if (out.used)
                error = arsenic_flush(&out);
            if (!error && update_crc32_sum(&out.crc) != expected)
                error = paramErr;
        }
    }
    if (block.rows)
        cli_free(block.rows);
    if (block.wide_rows)
        cli_free(block.wide_rows);
    return error;
}
