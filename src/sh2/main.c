/* ULTRA DEMO 32X - SH-2 main loops */
#include "engine.h"
volatile u16 vblanks;
static HostState host_in; static volatile HostState host_ready; static volatile ViewState view_out;
static volatile u16 job, job_fs, spr_ok, slave_done, slave_t, slave_busy;   /* uncached only */
#define U(x) (*UNCACHED(&(x)))

void *memcpy(void *d, const void *s, __SIZE_TYPE__ n) { char *a = d; const char *b = s; while (n--) *a++ = *b++; return d; }
void master_vint(void) { MARS_V_CLR = 0; vblanks++; (void)MARS_V_CLR; }
/* 68000 mailbox: three words in, three words out, per command interrupt */
void master_cmd(void) {
  u16 c = COMM(0); int i = (c & 255) * 3;
  MARS_CMD_CLR = 0;
  if (i < (int)HOST_WORDS) { u16 *d = (u16 *)&host_in + i; d[0] = COMM(2); d[1] = COMM(3); d[2] = COMM(4); }
  if (i < (int)VIEW_WORDS) { volatile u16 *s = (volatile u16 *)&view_out + i; COMM(5) = s[0]; COMM(6) = s[1]; COMM(7) = s[2]; }
  if (i + 3 >= (int)HOST_WORDS) { u16 *a = (u16 *)&host_in; volatile u16 *b = (volatile u16 *)&host_ready; for (i = 0; i < (int)HOST_WORDS; i++) b[i] = a[i]; }
  COMM(1) = c; (void)COMM(1);
}
static void clock_start(void) {
  u32 s = irq_off(); u32 z = 0;
  R16(0xFFFFFE80) = 0xA518; R16(0xFFFFFE80) = 0x5A00;        /* stop, clear */
  asm volatile("mov.l %0,@(0,gbr)" : : "z"(z));
  R16(0xFFFFFEE4) = 73 << 8; R16(0xFFFFFEE2) = (R16(0xFFFFFEE2) & 0xff0f) | 0x20;    /* vector 73, priority 2 */
  R16(0xFFFFFE80) = 0xA53B;                                  /* interval timer, clock/256 */
  sr_set(s);
}
static void vdp_init(void) {
  int b, i; volatile u16 *l = FB_LINES;
  R8(0x20004000) = 0x80;                                     /* the SH-2s own the 32X VDP */
  while (!(VDP_FBCTL & 0x8000)) ;
  VDP_MODE = 0x0081;                                         /* 256 colours, 32X over MD (except "through" colours) */
  for (b = 0; b < 2; b++) {
    u16 fs = VDP_FBCTL & 1;
    for (i = 0; i < VIEW_H; i++) l[i] = 0x100 + i * 160;
    for (; i < 256; i++) l[i] = 0x100 + VIEW_H * 160;        /* HUD rows: one transparent line */
    for (i = 0x100; i < 0x100 + VIEW_H * 160; i++) l[i] = 0xE0E0;
    for (i = 0; i < 160; i++) l[0x100 + VIEW_H * 160 + i] = 0xFFFF;
    VDP_FBCTL = fs ^ 1; while ((VDP_FBCTL & 1) == fs) ;
  }
}
/* fixed course: BENCH_FRAMES pictures along the trail, then totals per second */
#define BENCH_FRAMES 900
static void bench_frame(u16 v, u32 samples, u32 pixels, u16 sprites) {
  static u16 n, t0, tw, nw, worst; static u32 rays, pix, spr;
  if (!(host.opts & OPT_BENCH)) { n = 0; view.bench[0] = 0; return; }
  if (n > BENCH_FRAMES) return;
  if (!n) { t0 = tw = v; nw = 0; worst = 999; rays = pix = spr = 0; }
  else {
    rays += samples; pix += pixels; spr += sprites; nw++;
    if ((u16)(v - tw) >= 60) { u16 f = (u32)nw * 600 / (u16)(v - tw); if (f < worst) worst = f; nw = 0; tw = v; }
  }
  if (n == BENCH_FRAMES) {
    u32 vb = (u16)(v - t0); 
    view.bench[1] = (u32)n * 600 / vb; view.bench[2] = worst; view.bench[3] = rays / 100 * 6 / vb;
    view.bench[4] = pix / 100 * 6 / vb; view.bench[5] = spr * 60 / vb; view.bench[0] = 101;
  } else view.bench[0] = (u32)n * 100 / BENCH_FRAMES;
  n++;
}
static void wait_flip(u16 fs) { while ((VDP_FBCTL & 1) != fs) ; }

void master_main(void) {
  u16 lastv, fs, seq = 0, sec = 0, frames = 0, split = 80, tstart; int i;
  vdp_init(); render_init(); world_init();
  R8(0x20004001) = 0x0A; sr_set(0);                          /* vblank and command interrupts */
  while (!host_ready.vbl) ;                                  /* first complete message from the 68000 */
  { volatile u16 *s = (volatile u16 *)&host_ready; u16 *d = (u16 *)&host; for (i = 0; i < (int)HOST_WORDS; i++) d[i] = s[i]; }
  player_init(); for (i = 0; i < 4; i++) palette_update();
  clock_start();
  frame.split = split; lastv = vblanks; fs = VDP_FBCTL & 1; tstart = now();
  for (;;) {
    Frame *f = &frame; u16 t0 = now(), v = vblanks, t1, busy, k, tjob; int ticks = (u16)(v - lastv); u32 s;
    lastv = v;
    s = irq_off();
    { u16 *a = (u16 *)&host; volatile u16 *b = (volatile u16 *)&host_ready; for (i = 0; i < (int)HOST_WORDS; i++) a[i] = b[i]; }
    sr_set(s);
    if (host.opts & OPT_BENCH) ticks = 5;                    /* identical camera path at any speed */
    player_update(ticks);
    f->fb = FB + 0x200; f->fbo = FB_OVER + 0x200; f->vbl = v; f->split = split;
    world_stream(f->camx, f->camy, f->fx, f->fy);
    f->rain = host.sim.rain; f->snow = host.sim.snow; f->wind = host.sim.wind;
    f->fogk = 124 + host.sim.fog * 4 + ((u32)host.sim.fog * host.sim.fog >> 5);
    f->nslices = slices_until(f->fogk);
    palette_sky();
    U(job_fs) = fs; U(job) = ++seq; tjob = now();                                          /* slave: go */
    sprites_build();
    U(spr_ok) = seq;
    palette_update(); pwm_ambience();
    t1 = now(); wait_flip(fs); k = now() - t1;               /* time lost waiting for vblank */
    cache_purge();
    render_terrain(0); render_sprites(0); render_fx(0);
    busy = now() - t0 - k;
    { u16 done = now() - tjob; while (U(slave_done) != seq) ;
      { s16 d = (s16)(U(slave_t) - done);                    /* >0: slave finished later */
        /* moving 8 columns shifts about 530 ticks between the CPUs */
        if (d > 350) split += d > 1100 ? 16 : 8; else if (d < -350) split -= d < -1100 ? 16 : 8;
        if (split < 24) split = 24; if (split > 136) split = 136; } }
    { u16 per = now() - tstart; static u16 mload, sload; tstart += per;
      if (per) { mload += ((s16)(((u32)busy * 100) / per) - (s16)mload) >> 1; sload += ((s16)(((u32)U(slave_busy) * 100) / per) - (s16)sload) >> 1; }
      if (mload > 100) mload = 100; if (sload > 100) sload = 100;
      view.load = mload << 8 | sload; }
    frames++; if ((u16)(v - sec) >= 60) { view.fps10 = (u32)frames * 600 / (u16)(v - sec); frames = 0; sec = v; }
    { u32 sm = U(perf[0].samples) + U(perf[1].samples), px = U(perf[0].pixels) + U(perf[1].pixels) + 320 * VIEW_H;
      volatile u32 *t = (volatile u32 *)0x2603FC00;
      view.ksamp = sm / 100; view.kpix = px / 100; view.frame = seq; bench_frame(v, sm, px, view.sprites);
      t[2] = v; t[3] = ticks; t[4] = busy; t[5] = U(slave_busy); t[6] = U(perf[0].terrain); t[7] = U(perf[1].terrain); t[8] = U(perf[0].sprites); t[9] = U(perf[1].sprites);
      t[10] = sm; t[11] = px; t[12] = view.sprites; t[13] = split; t[14] = (u32)view.px << 16 | view.py; t[15] = (u32)view.yaw << 16 | view.info;
      t[0] = 0x54454C45; t[1] = seq; }
    s = irq_off();
    { u16 *a = (u16 *)&view; volatile u16 *b = (volatile u16 *)&view_out; for (i = 0; i < (int)VIEW_WORDS; i++) b[i] = a[i]; }
    sr_set(s);
    fs ^= 1; VDP_FBCTL = fs;                                 /* swaps at the next vblank */
    { u16 vb = vblanks; while (vblanks == vb && !(VDP_FBCTL & 0x8000)) ; }
    palette_upload();
  }
}
void slave_main(void) {
  u16 seq = 0;
  pwm_init(); sr_set(0);
  clock_start();
  for (;;) {
    u16 t0, t1, k, tj;
    while (U(job) == seq) { int i; for (i = 0; i < 16; i++) asm volatile("nop"); }
    seq = U(job); tj = now(); cache_purge();
    { u16 fs = U(job_fs); while ((VDP_FBCTL & 1) != fs) ; }  /* the pending swap frees the back buffer */
    t0 = now();
    render_terrain(1);
    t1 = now(); while (U(spr_ok) != seq) ; k = now() - t1;   /* master still building the list? */
    cache_purge();
    render_sprites(1); render_fx(1);
    t1 = now(); U(slave_busy) = t1 - t0 - k; U(slave_t) = t1 - tj; U(slave_done) = seq;
  }
}
