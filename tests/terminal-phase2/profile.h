/* Opt-in sampling only. Nested phases overlap; do not add them together. */
#ifdef CLARICE_PHASE2_PROFILE
enum { P2Layout, P2Compose, P2History, P2Input, P2Retained, P2GlyphInit,
 P2Planes, P2Paint, P2Kinds };
static unsigned long p2_ticks[P2Kinds],p2_calls[P2Kinds];
static int p2_command;
static unsigned long p2_shell_begin,p2_shell_end,p2_output,p2_output_frame;
#define P2_START(name) unsigned long name=TickCount()
#define P2_END(name,kind) (p2_ticks[kind]+=TickCount()-(name),p2_calls[kind]++)
static void p2_reset(void){memset(p2_ticks,0,sizeof p2_ticks);memset(p2_calls,0,sizeof p2_calls);}
#else
#define P2_START(name) ((void)0)
#define P2_END(name,kind) ((void)0)
#endif
