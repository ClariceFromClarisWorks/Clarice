#include "codecs.h"
#include <unistd.h>
#define HAVE_UNISTD_H 1
#define bh_read archive_hqx_read
#define bh_readcrc archive_hqx_crc
#define bh_close archive_hqx_end
#include "../../vendor/hfsutils-binhex/binhex.c"
