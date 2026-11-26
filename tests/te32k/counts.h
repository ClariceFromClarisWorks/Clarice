/* Original test instrumentation. Counts explicit calls, not Toolbox internals. */
#ifndef TE32K_BENCH_COUNTS_H
#define TE32K_BENCH_COUNTS_H
#include <Multiverse.h>
typedef struct { unsigned long nh,sh,dh,np,dp,nr,dr; } BenchCounts;
extern BenchCounts bench_counts;
static inline Handle bc_nh(Size n){bench_counts.nh++;return NewHandle(n);}
static inline void bc_sh(Handle h,Size n){bench_counts.sh++;SetHandleSize(h,n);}
static inline void bc_dh(Handle h){bench_counts.dh++;DisposeHandle(h);}
static inline Ptr bc_np(Size n){bench_counts.np++;return NewPtr(n);}
static inline void bc_dp(Ptr p){bench_counts.dp++;DisposePtr(p);}
static inline RgnHandle bc_nr(void){bench_counts.nr++;return NewRgn();}
static inline void bc_dr(RgnHandle r){bench_counts.dr++;DisposeRgn(r);}
#define NewHandle bc_nh
#define SetHandleSize bc_sh
#define DisposeHandle bc_dh
#define NewPtr bc_np
#define DisposePtr bc_dp
#define NewRgn bc_nr
#define DisposeRgn bc_dr
#endif
