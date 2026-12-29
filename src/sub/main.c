/* ULTRA DEMO 32X - Sega CD side.
 *   68000 : weather, clock and wildlife simulation; evolves the cloud texture
 *   ASIC  : draws the cloud ceiling in perspective, 320x120, a third per frame
 *   RF5C164 : eight channels of positional ambience */
#include "../shared/cdshare.h"
#include "../shared/sim.h"
#define PCM_TABLE
#include "audio_gen.h"
#define G8(a) (*(volatile u8 *)(0xFFFF8000UL + (a)))
#define G16(a) (*(volatile u16 *)(0xFFFF8000UL + (a)))
#define PCM(r) (*(volatile u8 *)(0xFFFF0001UL + 2 * (r)))
#define PCMRAM ((volatile u8 *)0xFFFF2001UL)
#define WRAM 0x80000UL
#define STAMP(n) (WRAM + 128UL * (n))
#define MAPS 0x0B000UL            /* one 16x16-stamp map per mip level; small mips repeat */
#define MIPS 2
#define TRACE 0x0C000UL
volatile u16 ticks;
static Sim sim; static SimInput in; static u8 lutA[128], lutB[128], lut[256];
static u16 yaw, img, part, slab; static u32 slabbuf[128], slabdst; static s16 horizon; static u32 drift; static u16 load;

/* ---- cloud texture: threshold(a*(1-w) + b*w), a slab at a time ------------------ */
static void cloud_luts(void) {
  static u16 morph; u16 w; int i, cover = sim.s.cloud, dark = cover > 200 ? cover - 200 : 0;
  morph += 90; w = (SIN(morph) >> 8) + 64;                    /* 0..128 */
  for (i = 0; i < 128; i++) { lutA[i] = (i * (128 - w)) >> 7; lutB[i] = (i * w) >> 7; }
  for (i = 0; i < 256; i++) {
    int v = i - (94 - (cover * 66 >> 8));                     /* sum has mean ~64 */
    v = v <= 0 ? 0 : 1 + ((v * (40 + (cover >> 2))) >> 7) + (v > 6 ? dark >> 4 : 0);
    lut[i] = v > 15 ? 15 : v;
  }
}
extern void cloud_row(u8 *dst, const u8 *a, const u8 *b, const u8 *la, const u8 *lb, const u8 *lut, u32 n);
#define SLABS 80
static void cloud_slab(void) {                                 /* to Program RAM: four 16x16 stamps out of 320 (256 + 64 for the half-size mip) */
  u32 o = (u32)slab * 1024;
  if (!slab) cloud_luts();
  slabdst = STAMP(1) + o / 2; cloud_row((u8 *)slabbuf, (const u8 *)PRG_CLOUD_A + o, (const u8 *)PRG_CLOUD_B + o, lutA, lutB, lut, 512);
  if (++slab == SLABS) slab = 0;
}
static void slab_store(void) { u32 *s = slabbuf, *d = (u32 *)slabdst; int i; for (i = 0; i < 32; i++) { *d++ = *s++; *d++ = *s++; *d++ = *s++; *d++ = *s++; } }
/* ---- ASIC ------------------------------------------------------------------------------ */
static s16 lim[MIPS + 2], nlim[MIPS + 2], ktab[256], tbuf[CLOUD_H * 8 * 4]; static u16 nyaw; static s16 nhor;
static s16 *const trace_ram = (s16 *)(WRAM + TRACE);                                        /* first row of each mip level, then the end */
extern void trace_rows(s16 *out, const s16 *k_end, const s16 *p, u32 n, u32 mip);
static void trace_prepare(void) {                              /* into Program RAM, while the ASIC is busy */
  /* a shallow dome: a row d pixels above the horizon looks z = h*f/(d+40) ahead, so
   * clouds do not shrink to nothing.  Mip 1 is used where a pixel spans more than a texel.
   * ASIC formats: start 13.3, step 5.11 */
  const s32 fx = SIN(in.yaw), fy = -COS(in.yaw), rx = COS(in.yaw), ry = SIN(in.yaw); s16 p[6];
  int top = in.horizon + 40, a = top - 78, b = top - 44;         /* rows where mip 1 starts, where it all ends */
  if (a < 0) a = 0; if (a > CLOUD_H * 8) a = CLOUD_H * 8; if (b < a) b = a; if (b > CLOUD_H * 8) b = CLOUD_H * 8;
  nyaw = in.yaw; nhor = in.horizon; nlim[0] = 0; nlim[1] = a; nlim[2] = b; nlim[3] = CLOUD_H * 8;
  p[0] = (fx * 216 - rx * 160) >> 8; p[1] = (fy * 216 - ry * 160) >> 8; p[2] = rx; p[3] = ry;
  p[4] = (((s32)in.px << 2) + (drift >> 6)) >> 5; p[5] = (((s32)in.py << 2) + (drift >> 8)) >> 5;
  if (a > 0) trace_rows(tbuf, ktab + top + 1, p, a, 0);
  if (b > a) trace_rows(tbuf + a * 4, ktab + top + 1 - a, p, b - a, 1);
}
static void trace_store(void) {
  int i; u32 *s = (u32 *)tbuf, *d = (u32 *)trace_ram;
  for (i = 0; i <= MIPS + 1; i++) lim[i] = nlim[i];
  yaw = nyaw; horizon = nhor;
  for (i = lim[MIPS]; i > 0; i--) { *d++ = *s++; *d++ = *s++; }
}
/* Up to three operations per third, chained by the completion interrupt so that the
 * 68000 can do something else meanwhile (anything that stays out of Word RAM). */
static struct { u16 map, dst, ofs, lines, trace; } op[MIPS + 1]; static volatile u16 op_i, op_n, asic_busy;
void asic_next(void) {
  u16 i = op_i;
  if (i >= op_n) { asic_busy = 0; return; }
  op_i = i + 1;
  G16(0x58) = 1;                                               /* repeat; 16-dot stamps, 256x256 map */
  G16(0x5A) = op[i].map; G16(0x5C) = CLOUD_H - 1; G16(0x5E) = op[i].dst; G16(0x60) = op[i].ofs;
  G16(0x62) = CLOUD_W * 8; G16(0x64) = op[i].lines; G16(0x66) = op[i].trace;      /* go */
}
static void draw_rows(s16 a, s16 b) {                           /* one third of the picture */
  const u32 buf = img ? WR_IMG1 : WR_IMG0; int m, k = 0;
  for (m = 0; m <= MIPS; m++) {                                  /* the last "level" is an empty map: blank rows under the horizon */
    s16 y0 = lim[m] > a ? lim[m] : a, y1 = lim[m + 1] < b ? lim[m + 1] : b;
    if (y1 <= y0) continue;
    op[k].map = (MAPS + m * 0x200) >> 2; op[k].dst = (buf + (y0 >> 3) * 32) >> 2; op[k].ofs = (y0 & 7) << 3; op[k].lines = y1 - y0; op[k].trace = (TRACE + y0 * 8) >> 2; k++;
  }
  op_i = 0; op_n = k; asic_busy = 1; asic_next();
}
/* ---- PCM ambience ------------------------------------------------------------------------ */
static u8 chan_on = 0xff;
static void pcm_vol(int c, int env, int pan) { PCM(7) = 0xC0 | c; PCM(0) = env; PCM(1) = (pan & 15) << 4 | (15 - (pan & 15)); }
static void pcm_note(int c, int s, int env, int pan, int fd) {
  chan_on |= 1 << c; PCM(8) = chan_on; pcm_vol(c, env, pan);
  PCM(2) = fd; PCM(3) = fd >> 8; PCM(4) = pcm_tab[s].loop; PCM(5) = pcm_tab[s].loop >> 8; PCM(6) = pcm_tab[s].st;
  { int i; for (i = 0; i < 40; i++) __asm__ volatile("nop"); } chan_on &= ~(1 << c); PCM(8) = chan_on;
}
static void pcm_init(void) {
  int b, i; const u8 *s = (const u8 *)PRG_PCM;
  PCM(8) = 0xff; PCM(7) = 0;
  for (b = 0; b < 16; b++) { PCM(7) = b; for (i = 0; i < 4096; i++) PCMRAM[2 * i] = *s++; }
  PCM(7) = 0x80;
  pcm_note(0, PCM_RAIN, 0, 4, 0x400); pcm_note(1, PCM_RAIN, 0, 11, 0x3a0);   /* two detuned beds, wide */
  pcm_note(2, PCM_WIND, 0, 8, 0x200); pcm_note(3, PCM_CRICKET, 0, 5, 0x400);
}
static void pcm_update(void) {
  static u16 wait = 60, last, gust, rng = 0x55AA; const SimState *s = &sim.s; int day = s->time > 0x3800 && s->time < 0xCC00, quiet = s->rain < 50 && s->snow < 50, v;
#define RND (rng ^= rng << 7, rng ^= rng >> 9, rng ^= rng << 8, rng)
  gust += 37 + (s->wind >> 2);
  pcm_vol(0, s->rain * 5 >> 3, 4); pcm_vol(1, s->rain * 5 >> 3, 11);
  v = (s->wind * (150 + (SIN(gust) >> 8) + (SIN(gust * 3) >> 9))) >> 8; pcm_vol(2, v < 0 ? 0 : v > 150 ? 150 : v, 7 + (SIN(gust >> 1) >> 13));
  PCM(7) = 0xC2; v = 0x1c0 + (SIN(gust) >> 8) + s->wind / 2; PCM(2) = v; PCM(3) = v >> 8;
  pcm_vol(3, !day && quiet && s->fog < 200 ? 58 : 0, 5);
  if (s->thunder != last) { last = s->thunder; pcm_note(7, PCM_THUNDER, 255, 8, 0x150); }
  if (--wait == 0) {
    u16 r = RND; int pan = r & 15;
    wait = 20 + ((r >> 4) & 63);
    if (quiet) {
      if (day) { int k = (r >> 10) % 5; if (k < 2) pcm_note(4 + k, PCM_BIRD1, 40 + ((r >> 5) & 63), pan, 0x380 + (RND & 0x1ff)); else if (k < 4) pcm_note(2 + k, PCM_BIRD2, 40 + ((r >> 5) & 47), pan, 0x380 + (RND & 0x1ff)); else if (!(RND & 3)) pcm_note(6, PCM_CUCKOO, 70, pan, 0x200); }
      else if (!(r & 0x380)) pcm_note(6, PCM_OWL, 90, pan, 0x1e0 + (RND & 0x3f));
    }
  }
}
/* -------------------------------------------------------------------------------------------- */
static void maps(void) {
  static const u16 base[MIPS] = { 1, 257 }; int x, y, m; u16 *p = (u16 *)(WRAM + MAPS); u32 *z = (u32 *)WRAM; long i;
  for (i = 0; i < 0x3FE00 / 4; i++) z[i] = 0;
  for (m = 0; m < MIPS; m++) for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) { int w = 16 >> m; *p++ = base[m] + (y & (w - 1)) * w + (x & (w - 1)); }
}
int main(void) {
  CdShare *sh = (CdShare *)(WRAM + WR_SHARE); u16 last = 0, t0, t1; int i;
  G8(0x0F) = 0; G16(0x32) = 0x0006;                              /* allow the ASIC and main-CPU interrupts */
  pcm_init();
  sim_init(&sim, 0x7A31); in.speed = 1; in.season = 128; in.yaw = 0x1800; in.horizon = 96;
  while (!(G8(0x03) & 2)) ;                                      /* Word RAM is ours */
  maps(); for (i = 0; i < SLABS; i++) { cloud_slab(); slab_store(); }
  for (i = 45; i < 256; i++) ktab[i] = (78L * 2048) / i;
  trace_prepare();
  sh->ready = 0; G8(0x0F) = 'R'; G8(0x03) = 1;
  __asm__ volatile("move.w #0x2000,%sr");
  for (;;) {
    while (!(G8(0x03) & 2)) ;                                    /* wait for the main CPU's blank to finish */
    t0 = G16(0x0C) & 0xfff;
    in = sh->in;
    if (part == 0) trace_store();
    draw_rows(part * 40, part * 40 + 40);                        /* the ASIC works in the background from here */
    i = (u16)(ticks - last); last += i; if (i > 6) i = 6; if (i < 1) i = 1;
    while (i--) { sim_step(&sim, &in); in.set_time = 0; drift += 30 + sim.s.wind; }
    pcm_update();
    cloud_slab();
    if (part == CLOUD_PARTS - 1) trace_prepare();
    t1 = ((G16(0x0C) & 0xfff) - t0) & 0xfff;                      /* 30.72 us units; a frame is 543 */
    while (asic_busy) ;
    slab_store();
    sh->sim = sim.s; sh->load = load;
    /* what the main CPU may upload next: thirds of the previous picture */
    sh->ready = 1;
    {
      static u16 done_yaw; static s16 done_hor;
      sh->part = part; sh->image = img ^ 1; sh->yaw = done_yaw; sh->horizon = done_hor;
      if (++part == CLOUD_PARTS) { part = 0; done_yaw = yaw; done_hor = horizon; img ^= 1; }
    }
    load += ((s16)((u32)t1 * 100 / 543) - (s16)load) >> 2; sh->prof[0] = t1; sh->prof[1] = ((G16(0x0C) & 0xfff) - t0) & 0xfff;
    G8(0x03) = 1;                                                 /* give Word RAM back for the next blank */
  }
}
