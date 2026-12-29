#ifndef MARS_H
#define MARS_H
#include "../shared/state.h"
#include "../shared/romlayout.h"
#define R8(a)  (*(volatile u8 *)(a))
#define R16(a) (*(volatile u16 *)(a))
#define R32(a) (*(volatile u32 *)(a))
#define MARS_INTMASK  R16(0x20004000)
#define MARS_VRES_CLR R16(0x20004014)
#define MARS_V_CLR    R16(0x20004016)
#define MARS_H_CLR    R16(0x20004018)
#define MARS_CMD_CLR  R16(0x2000401A)
#define MARS_PWM_CLR  R16(0x2000401C)
#define COMM(n)       R16(0x20004020 + 2 * (n))
#define PWM_CTL       R16(0x20004030)
#define PWM_CYCLE     R16(0x20004032)
#define PWM_L         R16(0x20004034)
#define PWM_R         R16(0x20004036)
#define VDP_MODE      R16(0x20004100)
#define VDP_SHIFT     R16(0x20004102)
#define VDP_FBCTL     R16(0x2000410A)
#define CRAM32        ((volatile u16 *)0x20004200)
#define FB            0x24000000
#define FB_OVER       0x24020000
#define FB_LINES      ((volatile u16 *)FB)
#define ROM(o)        (0x02000000 + (o))
#define UNCACHED(p)   ((__typeof__((p) + 0))((u32)(p) | 0x20000000))
#define CCR           R8(0xFFFFFE92)
#define cache_purge() (CCR = 0x11)
/* Profiling clock: the watchdog as an 8-bit interval timer at clock/256 (11.1 us),
 * extended to 32 bits by its overflow interrupt.  GBR points at the high part. */
static inline u16 now(void) {
  u32 a, b; u8 l;
  asm volatile("mov.l @(0,gbr),%0" : "=z"(a)); l = R8(0xFFFFFE81);
  asm volatile("mov.l @(0,gbr),%0" : "=z"(b)); if (a != b) l = R8(0xFFFFFE81);
  return b << 8 | l;
}
#define TICKS_PER_VBLANK 1500
static inline u32 sr_get(void) { u32 s; asm volatile("stc sr,%0" : "=r"(s)); return s; }
static inline void sr_set(u32 s) { asm volatile("ldc %0,sr" : : "r"(s)); }
#define irq_off() ({ u32 s_ = sr_get(); sr_set(s_ | 0xf0); s_; })
/* hardware divider: signed 32/32, ~39 cycles, overlappable */
#define DIVU_START(n, d) (R32(0xFFFFFF00) = (d), R32(0xFFFFFF04) = (n))
#define DIVU_RESULT() ((s32)R32(0xFFFFFF04))
static inline s32 divs(s32 n, s32 d) { u32 s = irq_off(); s32 r; DIVU_START(n, d); r = DIVU_RESULT(); sr_set(s); return r; }
/* shifts and fixed-point products without the compiler's shift helpers (no barrel shifter) */
#define SH14(v) ((s32)(s16)((u32)((v) << 2) >> 16))          /* v >> 14, result must fit 16 bits */
#define SH16(v) ((s32)(s16)((u32)(v) >> 16))
static inline s32 fmul16(s32 a, s32 b) {                      /* (a * b) >> 16 */
  s32 h, l; asm("dmuls.l %2,%3\n\tsts mach,%0\n\tsts macl,%1\n\txtrct %0,%1" : "=&r"(h), "=&r"(l) : "r"(a), "r"(b) : "mach", "macl"); return l;
}
#endif
