/* The AWK mailbox and helper have an independent identity. A helper
 * revision also needs an installer migration for existing resource forks. */
#define CLARICE_AWK_BUILD 2026112209
#if defined(CLARICE_AWK_WORKER) || defined(CLARICE_AWK_RESOURCE)
#include "awk-version.h"
#else
/* Central build identity. A development build has no assigned public version.
 * Latest-public fields record an already verified publication, never a target. */
#define CLARICE_UPDATE_BUILD 2026112212
#define CLARICE_UPDATE_FORMAT 1
#define CLARICE_IS_RELEASE 1
#define CLARICE_PUBLIC_VERSION "0.9.5"
#define CLARICE_LATEST_PUBLIC_VERSION "0.9.4"
#define CLARICE_LATEST_PUBLIC_BUILD 2026112173
#endif
