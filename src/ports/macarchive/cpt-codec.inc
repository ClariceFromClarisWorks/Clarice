// SPDX-License-Identifier: MIT
// Copyright (c) pappadf

// cpt.c — Compact Pro (.cpt) archive peeler.
//
// Format spec: docs/cpt.md

/* Adapted from Peeler 855e3fab. Preserve its byte-source interface,
 * entropy decoder and run decoding. File access and CRCs stay in macarchive.
 * Full MIT terms in peeler.LICENSE. */

// ============================================================================
// Constants and Macros
//
// cpt.md § 3.1 "Initial Archive Header" — CP_MAGIC / CP_VOLUME_SINGLE.
// cpt.md § 3.2.3 "Directory Entry — File" — CP_FLAG_RSRC_LZH / CP_FLAG_DATA_LZH / CP_DIR_MARKER.
// cpt.md § 6 "LZH" — CP_WIN_SIZE (8 KiB), CP_BLOCK_COST (0x1FFF0).
// ============================================================================

#define CP_MAGIC         0x01
#define CP_VOLUME_SINGLE 0x01
#define CP_FLAG_ENCRYPT  0x0001
#define CP_FLAG_RSRC_LZH 0x0002
#define CP_FLAG_DATA_LZH 0x0004
#define CP_DIR_MARKER    0x80

#define CP_WIN_SIZE   8192
#define CP_WIN_MASK   (CP_WIN_SIZE - 1)
#define CP_BLOCK_COST 0x1FFF0

#define CP_LIT_COUNT  256
#define CP_LEN_COUNT   64
#define CP_OFF_COUNT  128
#define CP_MAX_CODELEN 15

#define CP_HUFF_POOL_MAX 2048

// ============================================================================
// Byte-supplier callback type
//
// cpt.md § 9.1 "Memory Model" — all byte consumers (bit reader, RLE decoder) use
// this uniform int (*fn)(void *, int *) interface returning 1/0.
// ============================================================================

typedef int (*cp_getbyte_fn)(void *ctx, int *out);

// ============================================================================
// Accumulator-based MSB-first bit reader
//
// cpt.md § 6.2 "Bitstream Conventions" — bytes enter the high bits of a 32-bit accumulator;
// bits are consumed from the top.
// ============================================================================

// Accumulator-based MSB-first bit reader state.
typedef struct {
    uint32_t acc;        // accumulator holding bits in MSB-first order
    int      fill;       // number of valid bits in acc (top fill bits)
    cp_getbyte_fn src;   // callback to pull one byte
    void    *src_ctx;
    size_t   bytes_read; // total bytes consumed from source
    int      eof;        // source exhausted flag
} cp_bits_t;

// Initialize a bit reader from the given byte-supplier callback.
static void cp_bits_init(cp_bits_t *b, cp_getbyte_fn fn, void *ctx) {
    memset(b, 0, sizeof(*b));
    b->src = fn;
    b->src_ctx = ctx;
}

// Pull bytes into the accumulator until we have at least 'need' bits, or EOF.
// cpt.md § 6.2 "Bitstream Conventions" — demand-driven
// refill: bytes enter the high bits of the 32-bit accumulator.
static void cp_bits_refill(cp_bits_t *b, int need) {
    while (b->fill < need && !b->eof) {
        int byte_val;
        if (!b->src(b->src_ctx, &byte_val)) {
            b->eof = 1;
            return;
        }
        b->acc |= ((uint32_t)(byte_val & 0xFF)) << (24 - b->fill);
        b->fill += 8;
        b->bytes_read++;
    }
}

// Read n bits (1..25) from the accumulator, MSB-first. Returns 0 on underflow.
// cpt.md § 6.2 "Bitstream Conventions" — underflow
// returns zero-padded top bits and resets the accumulator to empty.
static unsigned cp_bits_get(cp_bits_t *b, int n) {
    if (n <= 0) return 0;
    cp_bits_refill(b, n);
    if (b->fill < n) {
        // not enough bits — return what we have, padded with zeros
        unsigned val = b->acc >> (32 - n);
        b->acc = 0;
        b->fill = 0;
        return val;
    }
    unsigned val = b->acc >> (32 - n);
    b->acc <<= n;
    b->fill -= n;
    return val;
}

// Check if at least 'n' bits are available.
// cpt.md § 6.2 "Bitstream Conventions" — triggers demand-driven refill, used throughout LZH to
// distinguish end-of-stream from valid data.
static int cp_bits_avail(cp_bits_t *b, int n) {
    cp_bits_refill(b, n);
    return b->fill >= n;
}

// Align to next byte boundary by discarding partial-byte bits.
static void cp_bits_align(cp_bits_t *b) {
    int discard = b->fill & 7;
    if (discard > 0) {
        b->acc <<= discard;
        b->fill -= discard;
    }
}

// Skip exactly n bits (in chunks of up to 25).
// cpt.md § 6.2 "Bitstream Conventions" — skip N bits,
// used by end-of-block flush to skip 2 or 3 padding bytes.
static void cp_bits_skip(cp_bits_t *b, int n) {
    while (n > 0) {
        int take = n < 25 ? n : 25;
        (void)cp_bits_get(b, take);
        n -= take;
    }
}

// Return total bytes consumed from source so far.
static size_t cp_bits_consumed(cp_bits_t *b) {
    return b->bytes_read;
}

// ============================================================================
// Pool-allocated Huffman tree
//
// cpt.md § 6.4.2 "Canonical Huffman Code Construction" — codes are built in canonical order
// (ascending code-length, then ascending symbol value within each
// length) and the in-tree traversal is MSB-first.
// ============================================================================

// Single node in a pool-allocated Huffman tree.
typedef struct {
    int child[2]; // indices into pool; -1 = unused
    int sym;      // >=0 when this is a leaf node
} cp_hnode_t;

// Pool-allocated Huffman decode tree.
typedef struct {
    cp_hnode_t pool[CP_HUFF_POOL_MAX];
    int        used; // next free index
    int        root; // root node index
} cp_htree_t;

// Allocate a new internal (non-leaf) node. Returns index or -1 on overflow.
static int cp_htree_alloc(cp_htree_t *t) {
    if (t->used >= CP_HUFF_POOL_MAX) return -1;
    int idx = t->used++;
    t->pool[idx].child[0] = -1;
    t->pool[idx].child[1] = -1;
    t->pool[idx].sym = -1;
    return idx;
}

// Build a canonical Huffman decode tree from code lengths.
// code_lens[i] = number of bits for symbol i (0 means symbol not present).
// Returns 0 on success, -1 on overflow.
//
// cpt.md § 6.4.2 "Canonical Huffman Code Construction"
// — canonical code assignment (ascending length, then ascending symbol),
// MSB-first tree insertion, pool-allocated nodes (2048 per tree).
static int cp_htree_build(cp_htree_t *t, const int *code_lens, int sym_count) {
    t->used = 0;
    t->root = cp_htree_alloc(t);
    if (t->root < 0) return -1;

    int code = 0;
    for (int len = 1; len <= CP_MAX_CODELEN; len++) {
        for (int sym = 0; sym < sym_count; sym++) {
            if (code_lens[sym] != len) continue;

            // Walk the tree for this code, creating nodes as needed.
            int node = t->root;
            for (int bp = len - 1; bp >= 0; bp--) {
                int bit = (code >> bp) & 1;
                if (t->pool[node].child[bit] < 0) {
                    int nidx = cp_htree_alloc(t);
                    if (nidx < 0) return -1;
                    t->pool[node].child[bit] = nidx;
                }
                node = t->pool[node].child[bit];
            }
            t->pool[node].sym = sym;
            code++;
        }
        code <<= 1;
    }
    return 0;
}

// Decode one symbol from the bit stream using tree walk.
// Returns the symbol value (>=0) or -1 on error/EOF.
//
// cpt.md § 6.4.3 "Decoding with a Binary Tree" — read one bit at a time, traverse
// left (0) or right (1) until a leaf is reached.
static int cp_htree_decode(cp_htree_t *t, cp_bits_t *bits) {
    int node = t->root;
    for (;;) {
        if (t->pool[node].sym >= 0)
            return t->pool[node].sym;
        if (!cp_bits_avail(bits, 1))
            return -1;
        int bit = (int)cp_bits_get(bits, 1);
        int next = t->pool[node].child[bit];
        if (next < 0) return -1;
        node = next;
    }
}

// ============================================================================
// Streaming LZH decoder (LZSS + Huffman, block-based)
//
// cpt.md § 6 "LZH — LZSS + Huffman Compression" — LZSS with an 8 KiB
// sliding window, Huffman-coded literals and match tokens, processed
// in blocks terminated by a cumulative cost counter.
// ============================================================================

// Streaming LZH decoder state (LZSS + Huffman, block-based).
typedef struct {
    cp_bits_t  bits;
    cp_htree_t lit_tree;
    cp_htree_t len_tree;
    cp_htree_t off_tree;
    int        tables_ok;     // nonzero when current block tables are built

    uint8_t    win[CP_WIN_SIZE];
    size_t     wpos;          // next write position in window

    unsigned   blk_cost;      // symbol cost counter for current block
    size_t     blk_byte_start;// byte offset at start of block data portion

    // Streaming match state (replaces pend_buf for correct overlapping).
    size_t     match_src;     // absolute source position for current match
    unsigned   match_rem;     // bytes remaining in current match
} cp_lzh_t;

// Initialize an LZH decoder from the given byte-supplier callback.
static void cp_lzh_init(cp_lzh_t *lz, cp_getbyte_fn fn, void *ctx) {
    memset(lz, 0, sizeof(*lz));
    cp_bits_init(&lz->bits, fn, ctx);
    memset(lz->win, 0, sizeof(lz->win));
}

// Read one Huffman code-length table from the bitstream.
// cpt.md § 6.4.1 "Table Serialization Format" — each table is encoded
// as a sequence of nibble-packed code lengths.
static int cp_lzh_read_table(cp_bits_t *bits, int *lens, int sym_count) {
    if (!cp_bits_avail(bits, 8)) return -1;
    unsigned nbytes = cp_bits_get(bits, 8);
    if (nbytes * 2u > (unsigned)sym_count) return -1;

    memset(lens, 0, (size_t)sym_count * sizeof(int));
    for (unsigned i = 0; i < nbytes; i++) {
        if (!cp_bits_avail(bits, 8)) return -1;
        unsigned v = cp_bits_get(bits, 8);
        lens[2 * i]     = (int)(v >> 4);
        lens[2 * i + 1] = (int)(v & 0x0F);
    }
    return 0;
}

// Build the three Huffman tables for a new block.
// cpt.md § 6.4.1 "Table Serialization Format" — three independent Huffman
// trees (literal, length, offset) are each built from nibble-packed
// code lengths.  Each tree gets its own 2048-node pool
// (cpt.md § 9.3 "Huffman Tree Pool Allocation").
static int cp_lzh_build_tables(cp_lzh_t *lz) {
    int lens[CP_LIT_COUNT]; // largest table

    if (cp_lzh_read_table(&lz->bits, lens, CP_LIT_COUNT) < 0) return -1;
    if (cp_htree_build(&lz->lit_tree, lens, CP_LIT_COUNT) < 0) return -1;

    if (cp_lzh_read_table(&lz->bits, lens, CP_LEN_COUNT) < 0) return -1;
    if (cp_htree_build(&lz->len_tree, lens, CP_LEN_COUNT) < 0) return -1;

    if (cp_lzh_read_table(&lz->bits, lens, CP_OFF_COUNT) < 0) return -1;
    if (cp_htree_build(&lz->off_tree, lens, CP_OFF_COUNT) < 0) return -1;

    lz->tables_ok = 1;
    lz->blk_cost = 0;
    lz->blk_byte_start = cp_bits_consumed(&lz->bits);
    return 0;
}

// End-of-block flush: align to byte and skip 2 or 3 bytes.
// cpt.md § 6.8 "End-of-Block Input Flush" — when a block's cumulative cost
// reaches CP_BLOCK_COST, the remaining bits in the current byte are
// discarded.  Even/odd byte parity determines whether an extra padding
// byte must also be skipped.
static void cp_lzh_flush_block(cp_lzh_t *lz) {
    cp_bits_align(&lz->bits);
    size_t consumed = cp_bits_consumed(&lz->bits) - lz->blk_byte_start;
    if (consumed & 1)
        cp_bits_skip(&lz->bits, 24); // skip 3 bytes
    else
        cp_bits_skip(&lz->bits, 16); // skip 2 bytes
    lz->tables_ok = 0;
}

// Produce the next decompressed byte from the LZH stream.
//
// cpt.md § 6.5 "Block Data — Decoding Literals and Matches" — symbols
// 0..255 are literals; 256+ encodes a match with a length/offset pair
// read from the match-length and match-offset Huffman trees.
// cpt.md § 6.6 "Overlapping Matches" —
// match source and destination ranges may overlap, requiring
// byte-by-byte copy.
//
// Returns 1 on success (byte written to *out), 0 on EOF, -1 on error.
static int cp_lzh_next(cp_lzh_t *lz, int *out) {
    // Continue emitting bytes from an in-progress match.
    if (lz->match_rem > 0) {
        uint8_t b = lz->win[lz->match_src & CP_WIN_MASK];
        lz->win[lz->wpos & CP_WIN_MASK] = b;
        lz->wpos++;
        lz->match_src++;
        lz->match_rem--;
        *out = b;
        return 1;
    }

    for (;;) {
        // Check block boundary.
        if (lz->tables_ok && lz->blk_cost >= CP_BLOCK_COST) {
            cp_lzh_flush_block(lz);
        }

        // Build tables for a new block if needed.
        if (!lz->tables_ok) {
            if (!cp_bits_avail(&lz->bits, 8))
                return 0; // end of compressed stream
            if (cp_lzh_build_tables(lz) < 0)
                return 0;
        }

        // Need at least one bit for the literal/match flag.
        if (!cp_bits_avail(&lz->bits, 1))
            return 0;

        unsigned flag = cp_bits_get(&lz->bits, 1);

        if (flag) {
            // Literal byte.
            int sym = cp_htree_decode(&lz->lit_tree, &lz->bits);
            if (sym < 0) return 0;

            uint8_t b = (uint8_t)sym;
            lz->win[lz->wpos & CP_WIN_MASK] = b;
            lz->wpos++;
            lz->blk_cost += 2;
            *out = b;
            return 1;
        } else {
            // Match.
            int mlen_sym = cp_htree_decode(&lz->len_tree, &lz->bits);
            if (mlen_sym < 0) return 0;
            int off_sym = cp_htree_decode(&lz->off_tree, &lz->bits);
            if (off_sym < 0) return 0;
            if (!cp_bits_avail(&lz->bits, 6)) return 0;
            unsigned lower6 = cp_bits_get(&lz->bits, 6);

            unsigned offset = ((unsigned)off_sym << 6) | lower6; // 1-based
            unsigned mlen = (unsigned)mlen_sym;
            if (mlen == 0) return 0;

            lz->blk_cost += 3;

            // Set up streaming match — emit first byte now, track remainder.
            // Source position is absolute; byte-by-byte emission ensures
            // overlapping matches (length > offset) are handled correctly.
            size_t src_start = lz->wpos - (size_t)offset;
            uint8_t first = lz->win[src_start & CP_WIN_MASK];
            lz->win[lz->wpos & CP_WIN_MASK] = first;
            lz->wpos++;

            if (mlen > 1) {
                lz->match_src = src_start + 1;
                lz->match_rem = mlen - 1;
            }

            *out = first;
            return 1;
        }
    }
}

// ============================================================================
// RLE decoder with half-escape handling
//
// cpt.md § 5 "RLE — Run-Length Encoding" — escape
// byte 0x81.  The N-2 rule (cpt.md § 5.5 "The N-2 Rule") and half-escape
// semantics (cpt.md § 5.4 "The Half-Escape Mechanism")
// are the two most subtle aspects.
// ============================================================================

// RLE decoder state with half-escape handling.
typedef struct {
    cp_getbyte_fn  src;
    void          *src_ctx;
    int            prev_byte;      // last emitted byte (for RLE runs)
    int            run_left;       // pending repeat count
    int            escape_pending; // injected 0x81 from half-escape
} cp_rle_t;

// Initialize an RLE decoder from the given byte-supplier callback.
static void cp_rle_init(cp_rle_t *r, cp_getbyte_fn fn, void *ctx) {
    memset(r, 0, sizeof(*r));
    r->src = fn;
    r->src_ctx = ctx;
}

// Read up to 'max' decompressed bytes into 'dst'.
// Returns bytes produced (0 on EOF, negative on error).
//
// cpt.md § 5.7 "Complete Decoder Algorithm" — main decode loop: drain pending
// run, inject phantom 0x81 if half-escaped, classify next byte.
// cpt.md § 5.4 "The Half-Escape Mechanism" —
// phantom 0x81 re-enters escape detection, consuming next stream byte.
// cpt.md § 5.5 "The N-2 Rule" — RLE count byte N produces: emit saved once
// now + max(0, N-2) additional copies.
static int cp_rle_read(cp_rle_t *r, uint8_t *dst, size_t max) {
    size_t written = 0;
    while (written < max) {
        // Drain pending run copies first.
        if (r->run_left > 0) {
            r->run_left--;
            dst[written++] = (uint8_t)r->prev_byte;
            continue;
        }

        // Get source byte — either from half-escape injection or from stream.
        int byte_val;
        if (r->escape_pending) {
            byte_val = 0x81;
            r->escape_pending = 0;
        } else {
            if (!r->src(r->src_ctx, &byte_val)) {
                return (int)written;
            }
        }

        if (byte_val != 0x81) {
            // Normal literal byte.
            r->prev_byte = byte_val;
            dst[written++] = (uint8_t)byte_val;
            continue;
        }

        // Escape start (0x81) — read next byte.
        int next;
        if (!r->src(r->src_ctx, &next)) {
            return (int)written;
        }

        if (next == 0x82) {
            // RLE run: 0x81 0x82 <count>
            int count;
            if (!r->src(r->src_ctx, &count)) {
                return (int)written;
            }
            if (count == 0) {
                // Literal 0x81 followed by 0x82.
                dst[written++] = 0x81;
                r->prev_byte = 0x82;
                r->run_left = 1; // emit 0x82 on next iteration
            } else {
                // Repeat prev_byte: emit once now + (count-2) more.
                dst[written++] = (uint8_t)r->prev_byte;
                r->run_left = (count >= 2) ? (count - 2) : 0;
            }
        } else if (next == 0x81) {
            // Half-escape (0x81 0x81): emit one literal 0x81, inject
            // a phantom 0x81 that re-enters the top of the loop and
            // may start another escape sequence.
            // See cpt.md § 5.4 "The Half-Escape Mechanism".
            dst[written++] = 0x81;
            r->prev_byte = 0x81;
            r->escape_pending = 1;
        } else {
            // Simple escape (0x81 <X>): literal 0x81 then X.
            dst[written++] = 0x81;
            r->prev_byte = next;
            r->run_left = 1; // emit 'next' on next iteration
        }
    }
    return (int)written;
}

// Adapter: pull one byte from the LZH decoder for the RLE layer.
static int cp_lzh_adapter(void *ctx, int *out) {
    return cp_lzh_next((cp_lzh_t *)ctx, out);
}
