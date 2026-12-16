/* SPDX-License-Identifier: GPL-2.0-only
 * Clarice port, 16 December 2026. The current input is a port descriptor.
 * Avoid freopen on the shell's stdin. The runtime owns descriptors on exit.
 */
static void finish_input(priv_dumper_t *d) {
    if (d->fd > 0 && close(d->fd))
        bb_simple_perror_msg_and_die("close");
    d->fd = -1;
}

static void do_skip(priv_dumper_t *d) {
    /* Named data forks are seekable. Stdin might be a pipeline or device. */
    if (d->fd > 0) {
        struct stat st;
        if (fstat(d->fd, &st))
            bb_simple_perror_msg_and_die(d->name);
        off_t amount = MIN(st.st_size, d->pub.dump_skip);
        if (amount < st.st_size)
            xlseek(d->fd, amount, SEEK_SET);
        d->pub.dump_skip -= amount;
        d->pub.address += amount;
        /* A skip exactly to the end must not restart this input. */
        if (amount == st.st_size)
            finish_input(d);
    } else {
        while (d->pub.dump_skip) {
            int n = read(0, d->buf, MIN(d->pub.dump_skip, 512));
            if (n < 0)
                bb_simple_perror_msg_and_die("stdin");
            if (!n) {
                finish_input(d);
                break;
            }
            d->pub.dump_skip -= n;
            d->pub.address += n;
        }
    }
    d->savaddress = d->pub.address;
}

static NOINLINE int next(priv_dumper_t *d) {
    finish_input(d);
    for (;;) {
        d->name = *d->argv;
        if (d->name)
            d->argv++;
        else if (d->next__done)
            return 0;
        else
            d->name = "-";
        d->next__done = 1;
        d->fd = open_or_warn_stdin(d->name);
        if (d->fd < 0) {
            d->exitval = 1;
            continue;
        }
        if (d->pub.dump_skip)
            do_skip(d);
        if (d->fd >= 0)
            return 1;
    }
}

/* Cap each refill at the remaining -n count on shared stdin. */
static int input_bytes(priv_dumper_t *d, unsigned char *out, int need) {
    if (!d->avail) {
        int want = 512;
        if (d->pub.dump_length >= 0)
            want = MIN(want, d->pub.dump_length);
        int n = read(d->fd, d->buf, want);
        if (n < 0)
            bb_simple_perror_msg_and_die(d->name);
        if (!n)
            return 0;
        d->avail = n;
        d->cursor = d->buf;
    }
    int n = MIN(need, d->avail);
    if (d->pub.address > 2147483647UL - (d->blocksize - need) - n)
        bb_simple_error_msg_and_die("input exceeds 2147483647 bytes");
    memcpy(out, d->cursor, n);
    d->cursor += n;
    d->avail -= n;
    return n;
}
