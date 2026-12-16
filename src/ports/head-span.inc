/* sbase head adapter. Leave unread bytes in the stream for repeated '-'
   operands. As in port_getline, stdio owns refills and error handling. */
static int count_bytes, headers;

static void head(FILE *fp, const char *fname, size_t left) {
    while (left) {
#if defined(__NEWLIB__) || defined(__APPLE__)
        if (fp->_r > 0) {
            const unsigned char *p = fp->_p, *start = p;
            size_t n = fp->_r;
            if (count_bytes) {
                if (n > left)
                    n = left;
                left -= n;
            } else {
                const unsigned char *end = p + n;
                while (left && p < end) {
                    const unsigned char *lf = memchr(p, '\n', end - p);
                    if (!lf)
                        break;
                    p = lf + 1;
                    left--;
                }
                if (!left)
                    n = p - start;
            }
            if (fwrite(start, 1, n, stdout) != n)
                eprintf("write error:");
            fp->_p += n;
            fp->_r -= n;
            continue;
        }
#endif
        int c = fgetc(fp);
        if (c == EOF)
            break;
        if (putchar(c) == EOF)
            eprintf("write error:");
        if (count_bytes || c == '\n')
            left--;
        port_poll();
    }
    if (ferror(fp))
        eprintf("read %s:", fname);
}
