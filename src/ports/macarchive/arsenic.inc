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

/* The sorted first column groups equal bytes. Within each group the row
 * numbers in the last column increase. An Elias–Fano index stores those
 * sequences as packed low bits and unary high bits, with sampled selects. */
enum { ARSENIC_SELECT_STEP = 32 };

typedef struct ArsenicRows {
    uint32_t count, used, start, low, high, sample;
    unsigned width;
} ArsenicRows;

typedef struct ArsenicIndex {
    ArsenicRows by_byte[256];
    uint32_t *storage;
    unsigned char *bits;
} ArsenicIndex;

typedef struct ArsenicBlock {
    uint16_t *rows;
    uint32_t *wide;
    unsigned char *high;
    ArsenicIndex *index;
    uint32_t capacity;
} ArsenicBlock;

static unsigned char arsenic_mask(uint32_t index) {
    return 1U << (index & 7);
}

static void arsenic_pack_low(unsigned char *bits, uint32_t at, unsigned width, uint32_t value) {
    unsigned shift = at & 7;
    unsigned bytes = (shift + width + 7) >> 3;
    value &= (UINT32_C(1) << width) - 1;
    value <<= shift;
    bits += at >> 3;
    while (bytes--) {
        *bits++ |= (unsigned char)value;
        value >>= 8;
    }
}

static uint32_t arsenic_unpack_low(const unsigned char *bits, uint32_t at, unsigned width) {
    if (!width)
        return 0;
    unsigned shift = at & 7;
    unsigned bytes = (shift + width + 7) >> 3;
    uint32_t value = 0;
    bits += at >> 3;
    while (bytes) {
        --bytes;
        value = (value << 8) | bits[bytes];
    }
    return (value >> shift) & ((UINT32_C(1) << width) - 1);
}

static int arsenic_make_index(ArsenicIndex *index, uint32_t length) {
    uint32_t end = 0, bit = 0, samples = 0;
    for (unsigned c = 0; c < 256; ++c) {
        ArsenicRows *rows = &index->by_byte[c];
        rows->start = end;
        if (!rows->count)
            continue;
        end += rows->count;
        uint32_t ratio = arsenic_quotient(length, rows->count);
        while (ratio > 1) {
            ++rows->width;
            ratio >>= 1;
        }
        rows->low = bit;
        bit += rows->width * rows->count;
        rows->high = (bit + 7) & ~UINT32_C(7);
        bit = rows->high + ((length - 1) >> rows->width) + rows->count;
        rows->sample = samples;
        samples += (rows->count + ARSENIC_SELECT_STEP - 1) / ARSENIC_SELECT_STEP;
    }
    uint32_t bytes = (bit + 7) >> 3;
    index->storage = cli_alloc(samples * sizeof *index->storage + bytes);
    if (!index->storage)
        return memFullErr;
    index->bits = (unsigned char *)(index->storage + samples);
    memset(index->bits, 0, bytes);
    return poll_input();
}

static int arsenic_store(ArsenicBlock *block, uint32_t position, unsigned char value) {
    if (block->wide) {
        block->wide[position] = value;
        return 0;
    }
    if (block->rows) {
        block->rows[position] = value;
        return 0;
    }
    ArsenicIndex *index = block->index;
    ArsenicRows *rows = &index->by_byte[value];
    if (!index->storage) {
        ++rows->count;
        return 0;
    }
    uint32_t ordinal = rows->used++;
    if (ordinal >= rows->count)
        return paramErr;
    uint32_t high = rows->high + (position >> rows->width) + ordinal;
    index->bits[high >> 3] |= arsenic_mask(high);
    if (ordinal % ARSENIC_SELECT_STEP == 0)
        index->storage[rows->sample + ordinal / ARSENIC_SELECT_STEP] = high;
    if (rows->width)
        arsenic_pack_low(index->bits, rows->low + ordinal * rows->width, rows->width, position);
    return 0;
}

static int arsenic_repeat(ArsenicBlock *block, uint32_t start, uint32_t count,
                          unsigned char value) {
    if (block->index && !block->index->storage) {
        block->index->by_byte[value].count += count;
        return 0;
    }
    for (uint32_t i = 0; i < count; ++i) {
        int error = arsenic_store(block, start + i, value);
        if (error)
            return error;
        if ((i & 4095) == 4095) {
            error = poll_input();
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
            /* Arithmetic decoding can occupy several video frames on a
             * 68000. Give the event loop a chance within a long column. */
            steps_until_poll = 64;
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
        int error = arsenic_store(block, used++, next);
        if (error)
            return error;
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

static int arsenic_output_byte(ArsenicOutput *out, unsigned char value) {
    if (out->repeat == 4) {
        out->repeat = 0;
        return arsenic_emit(out, out->previous, value);
    }
    out->repeat = out->repeat && value == out->previous ? out->repeat + 1 : 1;
    out->previous = value;
    if (!out->remaining)
        return paramErr;
    --out->remaining;
    buffer[out->used++] = value;
    return out->used == sizeof buffer ? arsenic_flush(out) : 0;
}

/* A block has at most 2^24 rows. The low byte holds the original symbol
 * while the upper 24 bits hold its sorted row's forward link. */
static int arsenic_unrotate_wide(ArsenicOutput *out, uint32_t *rows, uint32_t length,
                                 uint32_t position) {
    if (position >= length)
        return paramErr;
    uint32_t starts[256] = {0};
    for (uint32_t i = 0; i < length; ++i) {
        ++starts[rows[i]];
        if ((i & 4095) == 4095 && poll_input())
            return userCanceledErr;
    }
    uint32_t next = 0;
    for (unsigned i = 0; i < 256; ++i) {
        uint32_t count = starts[i];
        starts[i] = next;
        next += count;
    }
    for (uint32_t i = 0; i < length; ++i) {
        unsigned char value = rows[i];
        rows[starts[value]++] |= i << 8;
        if ((i & 4095) == 4095 && poll_input())
            return userCanceledErr;
    }
    for (uint32_t i = 0; i < length; ++i) {
        position = rows[position] >> 8;
        int error = arsenic_output_byte(out, (unsigned char)rows[position]);
        if (!error && (i & 1023) == 1023)
            error = poll_input();
        if (error)
            return error;
    }
    return 0;
}

static uint32_t arsenic_link(const ArsenicBlock *block, uint32_t index) {
    uint32_t value = block->rows[index];
    if (block->high && (block->high[index >> 3] & arsenic_mask(index)))
        value += UINT32_C(65536);
    return value;
}

static void arsenic_set_link(ArsenicBlock *block, uint32_t index, uint32_t value) {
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
    int needs_high = length > UINT32_C(65536);
    unsigned char *marks = (unsigned char *)(block->rows + block->capacity);
    memset(marks, 0, needs_high ? bytes * 2 : bytes);
    block->high = needs_high ? marks + bytes : NULL;

    int error = 0;
    for (uint32_t i = 0; i < length; ++i) {
        unsigned char value = block->rows[i];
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
        unsigned char value = block->rows[i];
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
        error = arsenic_output_byte(out, value);
        if (!error && (i & 1023) == 1023)
            error = poll_input();
        if (error)
            break;
    }
done:
    block->high = NULL;
    return error;
}

static unsigned arsenic_popcount(unsigned byte) {
    static const unsigned char counts[] = {0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4};
    return counts[byte & 15] + counts[byte >> 4];
}

static int arsenic_select(const ArsenicIndex *index, const ArsenicRows *rows, uint32_t ordinal,
                          uint32_t *position) {
    uint32_t sample = index->storage[rows->sample + ordinal / ARSENIC_SELECT_STEP];
    uint32_t byte_at = sample >> 3;
    unsigned to_skip = ordinal % ARSENIC_SELECT_STEP;
    unsigned byte = index->bits[byte_at] & (0xffU << (sample & 7));
    unsigned count = arsenic_popcount(byte);
    /* Every requested ordinal was written during the verified second pass.
     * Long gaps between rare symbols can still span many bitmap bytes. */
    while (count <= to_skip) {
        to_skip -= count;
        byte = index->bits[++byte_at];
        count = arsenic_popcount(byte);
        if ((byte_at & 255) == 0) {
            int error = poll_input();
            if (error)
                return error;
        }
    }
    while (to_skip--)
        byte &= byte - 1;
    unsigned bit = 0;
    while (!(byte & 1)) {
        byte >>= 1;
        ++bit;
    }
    uint32_t high = (byte_at * 8 + bit - rows->high - ordinal) << rows->width;
    *position =
        high | arsenic_unpack_low(index->bits, rows->low + ordinal * rows->width, rows->width);
    return 0;
}

static int arsenic_unrotate_index(ArsenicOutput *out, const ArsenicIndex *index, uint32_t length,
                                  uint32_t position) {
    unsigned char anchors[512];
    unsigned shift = 0;
    while (((length - 1) >> shift) >= sizeof anchors)
        ++shift;
    unsigned anchor_count = ((length - 1) >> shift) + 1;
    unsigned symbol = 0;
    for (unsigned i = 0; i < anchor_count; ++i) {
        uint32_t row = (uint32_t)i << shift;
        while (symbol < 255 && row >= index->by_byte[symbol + 1].start)
            ++symbol;
        anchors[i] = symbol;
    }
    for (uint32_t i = 0; i < length; ++i) {
        unsigned value = anchors[position >> shift];
        while (value < 255 && position >= index->by_byte[value + 1].start)
            ++value;
        const ArsenicRows *rows = &index->by_byte[value];
        int error = arsenic_select(index, rows, position - rows->start, &position);
        if (!error)
            error = arsenic_output_byte(out, value);
        if (!error && (i & 1023) == 1023)
            error = poll_input();
        if (error)
            return error;
    }
    return 0;
}

static int arsenic_compact_block(ArsenicBits *bits, ReplayInput *replay, ArsenicOutput *out,
                                 uint32_t capacity, uint32_t position) {
    ArsenicIndex *index = cli_alloc(sizeof *index);
    if (!index)
        return memFullErr;
    memset(index, 0, sizeof *index);
    /* Replay the arithmetic tokens after counting each symbol. The inverse
     * index never needs to share the heap with a byte or row column. */
    ArsenicBits initial = *bits;
    ArsenicBlock block = {.index = index, .capacity = capacity};
    uint32_t length = 0;
    int error = arsenic_column(bits, &block, &length);
    if (!error && position >= length)
        error = paramErr;
    if (!error)
        error = arsenic_make_index(index, length);
    if (!error)
        error = replay_open(replay, initial.packed, &initial.file);
    if (!error) {
        block.capacity = length;
        uint32_t replayed = 0;
        error = arsenic_column(&initial, &block, &replayed);
        error = replay_close(replay, initial.file, error);
        /* Per-symbol bounds plus equal length establish that every select
         * sample was filled, even if the input changed during a yield. */
        if (!error &&
            (replayed != length || initial.packed != bits->packed || initial.bits != bits->bits))
            error = paramErr;
    }
    if (!error)
        error = arsenic_unrotate_index(out, index, length, position);
    cli_free(index->storage);
    cli_free(index);
    return error;
}

static int arsenic_fork(FILE *file, ReplayInput *replay, uint32_t packed, uint32_t expanded,
                        short ref) {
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
    int first_block = 1;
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
        if (first_block) {
            first_block = 0;
            /* Reserve all row scratch before consuming the column. A failed
             * allocation can then fall back to the two-pass compact decoder. */
            if (capacity <= UINT32_C(131072)) {
                uint32_t marks = (capacity + 7) >> 3;
                if (capacity > UINT32_C(65536))
                    marks *= 2;
                block.rows = cli_alloc(capacity * sizeof *block.rows + marks);
            } else {
                block.wide = cli_alloc(capacity * sizeof *block.wide);
            }
        }
        if (block.rows || block.wide) {
            uint32_t length = 0;
            error = arsenic_column(&bits, &block, &length);
            if (!error && block.wide)
                error = arsenic_unrotate_wide(&out, block.wide, length, position);
            else if (!error)
                error = arsenic_unrotate(&out, &block, length, position);
        } else {
            error = arsenic_compact_block(&bits, replay, &out, capacity, position);
        }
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
    cli_free(block.wide);
    cli_free(block.rows);
    return error;
}
