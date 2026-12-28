/* Position each operation explicitly. Both workers use one writer per fork. */
static int exchange_io(short ref, long offset, void *p, long size, int writing) {
    long n = size;
    int e = SetFPos(ref, fsFromStart, offset);
    if (!e)
        e = writing ? FSWrite(ref, &n, p) : FSRead(ref, &n, p);
    return e ? e : n == size ? 0 : ioErr;
}
