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
#define MAP0 0x0B000UL            /* 16x16 stamps, full texture */
#define MAP1 0x0B200UL            /* half-size texture, tiled 2x2, for the far rows */
#define TRACE 0x0C000UL
volatile u16 gfx_busy, ticks;
static Sim sim; static SimInput in; static u8 lutA[128], lutB[128], lut[256];
static u16 yaw, img, part, slab, texready; static s16 horizon; static u32 drift; static u16 load;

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
static void cloud_slab(void) {                                 /* 1/80 of both mips: four stamps */
  u32 o = (u32)slab * 1024;
  if (!slab) cloud_luts();
  cloud_row((u8 *)STAMP(1) + o / 2, (const u8 *)PRG_CLOUD_A + o, (const u8 *)PRG_CLOUD_B + o, lutA, lutB, lut, 512);
  if (++slab == SLABS) slab = 0, texready = 1;
}
/* ---- ASIC ------------------------------------------------------------------------------ */
static void trace_setup(void) {
  /* a ceiling at height h over the camera: a row d pixels above the horizon looks
   * z = h*f/d ahead; one texel is h/72.  ASIC formats: start 13.3, step 5.11 */
  s16 *t = (s16 *)(WRAM + TRACE); int r; const s32 fx = SIN(yaw), fy = -COS(yaw), rx = COS(yaw), ry = SIN(yaw);
  const s16 ox = (s16)(in.px >> 5) + (s16)(drift >> 8), oy = (s16)(in.py >> 5) + (s16)(drift >> 10);
  for (r = 0; r < CLOUD_H * 8; r++) {
    int d = horizon - r;
    if (d < 5) { *t++ = 0; *t++ = 0; *t++ = 0; *t++ = 0; continue; }   /* never drawn */
    {
      s32 k = (72L * 2048) / d; int far = d < 30;                      /* texels per pixel, 5.11 */
      s32 sx, sy, dx = (k * (rx >> 4)) >> 10, dy = (k * (ry >> 4)) >> 10;
      sx = ((k * (((fx * 216) >> 7) - ((rx * 160) >> 7))) >> 7) >> 8;  /* 13.3 */
      sy = ((k * (((fy * 216) >> 7) - ((ry * 160) >> 7))) >> 7) >> 8;
      if (far) { dx >>= 1; dy >>= 1; sx >>= 1; sy >>= 1; *t++ = (sx + (ox >> 1)) & 0x7ff; *t++ = (sy + (oy >> 1)) & 0x7ff; }
      else { *t++ = (sx + ox) & 0x7ff; *t++ = (sy + oy) & 0x7ff; }
      *t++ = dx; *t++ = dy;
    }
  }
}
static void asic_start(u16 part, u16 first, u16 lines, u32 map) {
  u32 dst = (img ? WR_IMG1 : WR_IMG0) + (first >> 3) * 32; (void)part;
  G16(0x58) = 1;                                               /* repeat; 16-dot stamps, 256x256 map */
  G16(0x5A) = map >> 2; G16(0x5C) = CLOUD_H - 1; G16(0x5E) = dst >> 2;
  G16(0x60) = first & 7 ? (first & 7) << 3 : 0; G16(0x62) = CLOUD_W * 8; G16(0x64) = lines;
  gfx_busy = 1; G16(0x66) = (TRACE + first * 8) >> 2;          /* go */
}
static void asic_wait(void) { while (G16(0x58) & 0x8000) ; }
/* Rows closer than 5 px to the horizon stay empty.  Everything else uses the full
 * texture above d = 30 and the half-size one below. */
static void draw_rows(u16 a, u16 b) {
  s16 split = horizon - 29, end = horizon - 4; volatile u32 *p; u16 c, r;
  if (split < (s16)a) split = a; if (split > (s16)b) split = b;
  if (end < split) end = split; if (end > (s16)b) end = b;
  if (split > (s16)a) { asic_start(0, a, split - a, MAP0); asic_wait(); }
  if (end > split) { asic_start(0, split, end - split, MAP1); asic_wait(); }
  if (end < (s16)b) for (c = 0; c < CLOUD_W; c++) { p = (volatile u32 *)(WRAM + (img ? WR_IMG1 : WR_IMG0) + (u32)c * CLOUD_H * 32 + end * 4); for (r = end; r < b; r++) *p++ = 0; }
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
  u16 *m = (u16 *)(WRAM + MAP0), *n = (u16 *)(WRAM + MAP1); int x, y; u32 *z = (u32 *)WRAM; long i;
  for (i = 0; i < 0x3FE00 / 4; i++) z[i] = 0;
  for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) { *m++ = 1 + y * 16 + x; *n++ = 257 + (y & 7) * 8 + (x & 7); }
}
int main(void) {
  CdShare *sh = (CdShare *)(WRAM + WR_SHARE); u16 last = 0, t0; int i;
  G8(0x0F) = 0; G16(0x32) = 0x0006;                              /* allow the ASIC and main-CPU interrupts */
  pcm_init();
  sim_init(&sim, 0x7A31); in.speed = 1; in.season = 128; in.yaw = 0x1800; in.horizon = 96;
  while (!(G8(0x03) & 2)) ;                                      /* Word RAM is ours */
  maps(); for (i = 0; i < SLABS; i++) cloud_slab();
  yaw = in.yaw; horizon = in.horizon;
  sh->ready = 0; G8(0x0F) = 'R'; G8(0x03) = 1;
  __asm__ volatile("move.w #0x2000,%sr");
  for (;;) {
    while (!(G8(0x03) & 2)) ;                                    /* wait for the main CPU's blank to finish */
    t0 = G16(0x0C) & 0xfff;
    in = sh->in;
    i = (u16)(ticks - last); last += i; if (i > 6) i = 6; if (i < 1) i = 1;
    while (i--) { sim_step(&sim, &in); in.set_time = 0; drift += 30 + sim.s.wind; }
    pcm_update();
    if (part == 0) { yaw = in.yaw; horizon = in.horizon; trace_setup(); }
    draw_rows(part * 40, part * 40 + 40);
    cloud_slab(); 
    sh->sim = sim.s; sh->load = load;
    /* what the main CPU may upload next: thirds of the previous picture */
    sh->ready = 1;
    {
      static u16 done_yaw; static s16 done_hor;
      sh->part = part; sh->image = img ^ 1; sh->yaw = done_yaw; sh->horizon = done_hor;
      if (++part == CLOUD_PARTS) { part = 0; done_yaw = yaw; done_hor = horizon; img ^= 1; }
    }
    t0 = ((G16(0x0C) & 0xfff) - t0) & 0xfff;                      /* 30.72 us units; a frame is 543 */
    load += ((s16)((u32)t0 * 100 / 543) - (s16)load) >> 2;
    G8(0x03) = 1;                                                 /* give Word RAM back for the next blank */
  }
}
