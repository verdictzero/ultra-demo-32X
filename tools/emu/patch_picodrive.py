import sys
p=sys.argv[1]
f=p+'/cpu/sh2/mame/sh2pico.c'; s=open(f).read()
model=r'''
/* ---- ULTRA DEMO 32X: SH7604 cache + 32X bus cost model (interpreter only) ----
 * Enabled with UD_COST=1. Charges extra cycles for cache misses, uncached
 * accesses, the FIFO'd frame buffer, and contention between the two SH-2s.
 * Costs follow the 32X Hardware Manual's wait-state table. */
#include <stdlib.h>
#include <string.h>
typedef struct { u32 tag[64][4]; u8 lru[64][4]; u32 now, busfree, win, busy; float util; } udc_t;
static udc_t udc[2];
static int ud_on = -1;
unsigned long long ud_stat[2][8]; /* hits, misses, fb writes, rom, uncached, stalls */
static int ud_enabled(void) { if (ud_on < 0) { char *e = getenv("UD_COST"); ud_on = e && *e == '1'; } return ud_on; }
static inline void ud_bus(SH2 *sh2, udc_t *c, int cost, int wait) {
  udc_t *o = &udc[c == udc];
  int extra = 0;
  /* a posted write still owns the bus: stall until it is done */
  if ((s32)(c->busfree - c->now) > 0) extra += c->busfree - c->now;
  /* the other SH-2 may own the shared bus */
  extra += (int)(o->util * (cost + 6) * 0.5f + 0.5f);
  if (wait) { extra += cost; c->busfree = c->now + extra; }
  else c->busfree = c->now + extra + cost;
  c->busy += cost;
  sh2->icount -= extra; c->now += extra; ud_stat[c - udc][5] += extra;
}
static inline void ud_tick(udc_t *c) {
  if (c->now - c->win > 4096) { c->util = (float)c->busy / (c->now - c->win); if (c->util > .9f) c->util = .9f; c->busy = 0; c->win = c->now; }
}
static inline void ud_read(SH2 *sh2, u32 a, int size) {
  udc_t *c; u32 r = (a >> 24) & 0x1f, t, s; int i, w, cost;
  if (!ud_enabled()) return;
  c = &udc[sh2->is_slave];
  if (a >= 0xc0000000) return;
  if (!(a >> 29) && (PREG8(sh2->peri_regs, 0x92) & 1)) {
    if ((a & 0x07ffffff) < 0x4000) return;
    t = a & 0x1ffffff0; s = (a >> 4) & 63;
    for (i = 0; i < 4; i++) if (c->tag[s][i] == (t | 1)) break;
    if (i < 4) { ud_stat[sh2->is_slave][0]++; u8 l = c->lru[s][i]; for (w = 0; w < 4; w++) if (c->lru[s][w] < l) c->lru[s][w]++; c->lru[s][i] = 0; return; }
    ud_stat[sh2->is_slave][1]++;
    for (w = 0, i = 1; i < 4; i++) if (c->lru[s][i] > c->lru[s][w]) w = i;
    for (i = 0; i < 4; i++) c->lru[s][i]++;
    c->lru[s][w] = 0; c->tag[s][w] = t | 1;
    cost = r == 6 ? 12 : r == 2 ? 8 * 7 : r == 4 ? 8 * 6 : 8;
  } else {
    ud_stat[sh2->is_slave][4]++;
    cost = r == 6 ? 12 : r == 2 ? (size == 4 ? 14 : 7) : r == 4 ? (size == 4 ? 16 : 8) : (a & 0x1ff00) >= 0x4100 ? 5 : 2;
  }
  if (r == 2) ud_stat[sh2->is_slave][3]++;
  ud_bus(sh2, c, cost, 1);
}
static inline void ud_write(SH2 *sh2, u32 a, u32 d, int size) {
  udc_t *c; u32 r = (a >> 24) & 0x1f, s; int i;
  if (!ud_enabled()) return;
  c = &udc[sh2->is_slave];
  if (a >= 0xfffffe00) { if ((a & ~1) == 0xfffffe92 && (d & 0x10)) { memset(c->tag, 0, sizeof c->tag); for (i = 0; i < 64; i++) { c->lru[i][0] = 0; c->lru[i][1] = 1; c->lru[i][2] = 2; c->lru[i][3] = 3; } } return; }
  if (a >= 0xc0000000) return;
  if ((a >> 29) == 2) { s = (a >> 4) & 63; for (i = 0; i < 4; i++) if (c->tag[s][i] == ((a & 0x1ffffff0) | 1)) c->tag[s][i] = 0; return; }
  if (r == 4) ud_stat[sh2->is_slave][2]++;
  ud_bus(sh2, c, r == 6 ? (size == 4 ? 4 : 2) : r == 4 ? (size == 4 ? 6 : 3) : 3, 0);
}
unsigned ud_prof[2][0x20000]; static u32 ud_last[2];   /* cycles by SDRAM code address */
#define UD_TICK(sh2) do { if (ud_on == 1) { int s_ = (sh2)->is_slave; udc_t *c_ = &udc[s_]; c_->now++; ud_tick(c_); \
  if (((sh2)->ppc >> 24) == 6) ud_prof[s_][((sh2)->ppc & 0x3ffff) >> 1] += c_->now - ud_last[s_]; ud_last[s_] = c_->now; } } while (0)
const unsigned char *ud_sdram(void) { extern struct Pico32xMem *Pico32xMem; return Pico32xMem ? (unsigned char *)Pico32xMem->sdram : 0; }
'''
if 'UD_COST' not in s:
    s=s.replace('// this nasty conversion is needed',model+'\n// this nasty conversion is needed',1)
    s=s.replace('''	unsigned int ret; \\
	sh2->sr |=''','''	unsigned int ret; \\
	ud_read(sh2, a, sizeof_##name); \\
	sh2->sr |=''',1)
    s=s.replace('''{ \\
	sh2->sr |= (sh2->icount << 12) | (sh2->no_polling); \\
	cname(a, d, sh2); \\''','''{ \\
	ud_write(sh2, a, d, sizeof_##name); \\
	sh2->sr |= (sh2->icount << 12) | (sh2->no_polling); \\
	cname(a, d, sh2); \\''',1)
    s=s.replace('MAKE_READFUNC(RB,','enum { sizeof_RB = 1, sizeof_RW = 2, sizeof_RL = 4, sizeof_WB = 1, sizeof_WW = 2, sizeof_WL = 4 };\nMAKE_READFUNC(RB,',1)
    s=s.replace('		sh2->icount--;\n','		sh2->icount--; UD_TICK(sh2);\n')
    s=s.replace('#include "../sh2.h"','#include "../../../pico/pico_int.h"\n#include "../sh2.h"',1)
    open(f,'w').write(s)
# The HLE boot code idles for 0x900000 loops when a Sega CD is attached; skip that when profiling.
f=p+'/pico/32x/memory.c'; s=open(f).read()
if 'UD_COST' not in s:
    s=s.replace("Pico32xMem->sh2_rom_m.w[0x224/2] = 0x0090;",'Pico32xMem->sh2_rom_m.w[0x224/2] = getenv("UD_COST") ? 1 : 0x0090;',1)
    s='#include <stdlib.h>\n'+s
    open(f,'w').write(s)
