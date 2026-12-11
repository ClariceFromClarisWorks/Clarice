SHA-256 originates from the public-domain implementation distributed by
sbase, commit c546c3a5724c81cee9a11d816a38ccdf17472129. Original notices retained.
Source: https://git.suckless.org/sbase/ (sha256.h and libutil/sha256.c).

Clarice's `CLARICE_SHA256_BIG_ENDIAN_COPY` specialization copies the first
16 input words with byte-safe `memcpy` into the existing schedule array on
big-endian 68000 builds. The portable byte-loading path remains available.
The remote password adapter, updater command and offline installer select
the specialization.
