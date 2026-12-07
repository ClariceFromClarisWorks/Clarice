#ifndef CLARICE_BUSYBOX_STRINGS_EXTRA_H
#define CLARICE_BUSYBOX_STRINGS_EXTRA_H

/* Match upstream's initial-digit rule; retain the existing checked conversion. */
static inline unsigned xatou_range(const char *text, unsigned minimum,
                                  unsigned maximum)
{
    int saved_errno = errno;
    if (*text < '0' || *text > '9')
        bb_error_msg_and_die("invalid number: %s", text);
    unsigned value = xstrtoul_range(text, 10, minimum, maximum);
    errno = saved_errno;
    return value;
}

#endif
