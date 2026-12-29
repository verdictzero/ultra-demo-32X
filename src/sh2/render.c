/* Per-CPU rendering: both SH-2s run this code on their own strip of columns. */
#include "engine.h"
#include "../shared/sim.h"
#define SINF(a) SIN(a)
typedef long long s64;
u32 ybuf[COLS] __attribute__((aligned(16)));
u8 snap[N_SNAP][COLS] __attribute__((aligned(16)));
u16 slice_z[MAX_SLICES], slice_S[MAX_SLICES];
s8 slice_snap[MAX_SLICES];
u8 snap_of_z[256];
u16 hazelut[13][64];
static u16 n_lerp, n_l0, n_l1, n_all;
volatile Perf perf[2];

void render_init(void) {
  static const u8 snap_m[N_SNAP] = { 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 14, 16, 18, 20, 23, 26, 30, 34, 38, 43, 48, 54, 60, 66, 72, 80, 88, 96, 104, 112, 120, 127 };
  u32 z = 256; int n = 0, k = 0, i, l;
#define ADD(step) (slice_z[n++] = z, z += (step))
  while (z < 4 * 256) ADD(z / 16 + 1);
  while (z < 12 * 256) ADD(z * z / (170 * 256));
  while (z < 28 * 256) ADD(216);
  n_lerp = n;
  while (z < 63 * 256) ADD(310);
  n_l0 = n;
  while (z < 127 * 256) ADD(640);
  n_l1 = n;
  while (z < 253 * 256) ADD(1400);
  n_all = n;
  for (i = 0; i < n; i++) {
    slice_S[i] = divs(FOCAL * 64 * 256, slice_z[i]);
    slice_snap[i] = -1;
    if (k < N_SNAP && (i + 1 == n || slice_z[i + 1] > snap_m[k] * 256)) slice_snap[i] = k++;
  }
  for (i = 0; i < 256; i++) { int s = -1; for (l = 0; l < N_SNAP; l++) if (snap_m[l] * 2 <= i) s = l; snap_of_z[i] = s; }
  for (l = 0; l < 13; l++) for (i = 0; i < 64; i++) {
    int a = (l + 1) / 2, b = l / 2; if (a > 6) a = 6;
    hazelut[l][i] = (a << 5 | (i & 31)) << 8 | (b << 5 | (i & 31));
  }
}
int slices_until(u32 fogk) {               /* stop once everything is pure haze */
  int i; for (i = n_lerp; i < n_all; i++) if ((slice_z[i] * fogk) >> 20 > 14) break;
  return i;
}
static inline s32 bilin(s32 x, s32 y) {    /* 16.16 m -> height 1/1024 m, level 0 */
  /* a map word with its material bits masked off already is a height in 1/1024 m */
  u32 ix = ((u32)x >> 16) & 127, iy = ((u32)y >> 16) & 127; s16 fx = (u16)x >> 1, fy = (u16)y >> 1;
  const u16 *r0 = (const u16 *)((const char *)map0 + (iy << 8)), *r1 = (const u16 *)((const char *)map0 + (((iy + 1) & 127) << 8));
  u32 ix1 = (ix + 1) & 127;
  s32 a = r0[ix] & 0xffc0, b = r0[ix1] & 0xffc0, c = r1[ix] & 0xffc0, d = r1[ix1] & 0xffc0;
  a += SH16((s16)(b - a) * fx * 2); c += SH16((s16)(d - c) * fx * 2);
  return a + SH16((s16)(c - a) * fy * 2);
}
s32 ground(s32 x, s32 y, u16 *mat) {
  if (mat) *mat = map0[((y >> 16) & 127) << 7 | ((x >> 16) & 127)] & 63;
  return bilin(x, y);
}
void render_terrain(int cpu) {
  const Frame *f = &frame;
  int c0 = cpu ? f->split : 0, c1 = cpu ? COLS : f->split, n = c1 - c0, i, l, seg = n >> 3;
  s32 lx = f->fx + ((f->rx * (2 * c0 - 159) * 303) >> 16), ly = f->fy + ((f->ry * (2 * c0 - 159) * 303) >> 16);
  s32 rsx = (f->rx * 607) >> 8, rsy = (f->ry * 607) >> 8;
  s32 hor = (s32)f->horizon << 16, rows[COLS / 8 + 1];
  u32 *yb = ybuf + c0; u16 t0 = now();
  SliceArgs a; LerpArgs p;
  for (i = 0; i < n; i += 4) { yb[i] = yb[i + 1] = yb[i + 2] = yb[i + 3] = (u32)VIEW_H << 16; }
  a.yb = p.yb = yb; a.yend = p.yend = yb + n;
  a.fbcol = p.fbcol = f->fb - ((u32)ybuf >> 1);
  p.map = map0; p.rows = rows; p.detail = detail;
  for (i = 0; i < f->nslices; i++) {
    s32 z = slice_z[i], S = slice_S[i], K = hor + f->eye * S;
    s32 x = f->camx + ((z * lx) >> 6), y = f->camy + ((z * ly) >> 6);
    s32 dx = (z * rsx) >> 14, dy = (z * rsy) >> 14;
    l = (s32)((z * f->fogk) >> 20) - 1; if (l < 0) l = 0; if (l > 12) l = 12;
    if (i < n_lerp) {
      s32 px = x, py = y; int s;
      for (s = 0; s <= seg; s++) { rows[s] = K - bilin(px, py) * S; px += dx << 3; py += dy << 3; }
      p.x17 = x << 1; p.dx = dx << 1; p.y24 = y << 8; p.dy = dy << 8;
      p.D = ((u32)(y << 12) & 0xffff0000) + ((x >> 2) & 0xffff);   /* 1/16 m texels */
      p.dD = ((u32)(dy << 12) & 0xffff0000) + (dx >> 2);
      p.lut = hazelut[l];
      slice_lerp(&p);
    } else {
      if (i < n_l0) { a.map = map0; a.x17 = x << 1; a.dx = dx << 1; a.y24 = y << 8; a.dy = dy << 8; }
      else if (i < n_l1) { a.map = map1; a.x17 = x; a.dx = dx; a.y24 = y << 7; a.dy = dy << 7; }
      else { a.map = map2; a.x17 = x >> 1; a.dx = dx >> 1; a.y24 = y << 6; a.dy = dy << 6; }
      a.K = K; a.S = S; a.lut = hazelut[l];
      slice_raw(&a);
    }
    if (slice_snap[i] >= 0) snap_cols(yb, n, snap[slice_snap[i]] + c0);
  }
  /* haze ended the view early: later snapshots equal the last one */
  for (; i < n_l1; i++) if (slice_snap[i] >= 0) snap_cols(yb, n, snap[slice_snap[i]] + c0);
  sky_cols(yb, n, f->fb + c0 * 2, f->sky);
  UNCACHED(perf)[cpu].samples = f->nslices * n;
  UNCACHED(perf)[cpu].terrain = now() - t0;
}
void render_sprites(int cpu) {
  const Frame *f = &frame; u16 t0 = now();
  int c0 = cpu ? f->split : 0, c1 = cpu ? COLS : f->split, b, i;
  u32 px = 0; const u32 fbo = f->fbo;
  for (b = NBUCKET - 1; b >= 0; b--) for (i = bucket[b]; i >= 0; i = spr[i].next) {
    const Spr *s = &spr[i]; const SprMip *m = s->mip; s32 ppt = s->ppt, tpp = s->tpp;
    int c = (s->xc + 0xffff) >> 16, ce = (s->xc + m->cols * ppt + 0xffff) >> 16; s32 u;
    const u8 *clip = snap[s->snap]; const int h = m->h, flip = s->flip;
    if (c < c0) c = c0; if (ce > c1) ce = c1;
    if (c >= ce) continue;
    u = fmul16((c << 16) - s->xc, tpp);
    for (; c < ce; c++, u += tpp) {
      int tc = u >> 16, y0, y1, lim; const u8 *sp; s32 v;
      if (tc >= m->cols) break;
      if (flip) tc = m->cols - 1 - tc;
      sp = m->span + tc * 2;
      if (!sp[1]) continue;
      lim = s->snap == 255 ? VIEW_H : clip[c];
      y0 = (s->top + sp[0] * ppt + 0xffff) >> 16; y1 = (s->top + sp[1] * ppt + 0xffff) >> 16;
      if (y0 < 0) y0 = 0; if (y1 > lim) y1 = lim;
      if (y1 <= y0) continue;
      v = fmul16((y0 << 16) - s->top, tpp);
      if (!s->haze) (flip ? spr_near_flip : spr_near)(fbo + y0 * 320 + c * 2, m->tex + tc * h, v, tpp, y1 - y0);
      else if (flip) spr_run_flip(fbo + y0 * 320 + c * 2, m->tex + tc * h, v, tpp, y1 - y0, s->haze);
      else spr_run(fbo + y0 * 320 + c * 2, m->tex + tc * h, v, tpp, y1 - y0, s->haze);
      px += y1 - y0;
    }
  }
  UNCACHED(perf)[cpu].pixels = px * 2;
  UNCACHED(perf)[cpu].sprites = now() - t0;
}
/* ---- precipitation and fireflies --------------------------------------- */
static inline u32 hash(u32 x) { x *= 0x9E3779B1; x ^= x >> 15; x *= 0x85EBCA77; return x ^ x >> 13; }
void render_fx(int cpu) {
  const Frame *f = &frame; int c0 = cpu ? f->split * 2 : 0, c1 = cpu ? 320 : f->split * 2, i, k;
  if (f->rain) {
    int n = f->rain, slant = f->wind >> 5;                   /* px of drift per 16 rows */
    for (i = 0; i < n; i++) {
      u32 r = hash(i * 7919 + f->vbl * 31337); int x = r % 340 - 8, y = (r >> 12) % 190, len = 5 + (i & 7) + (f->rain >> 5);
      volatile u8 *p;
      for (k = 0; k < len && y < VIEW_H; k++, y++) {
        int xx = x + ((k * slant) >> 4); if (xx < c0 || xx >= c1) continue;
        p = (volatile u8 *)(f->fbo + y * 320 + xx); *p = 248;
      }
    }
  }
  if (f->snow) {
    int n = f->snow;
    for (i = 0; i < n; i++) {
      u32 r = hash(i * 104729); int layer = i & 3, sp = 90 + layer * 60, x, y;
      y = ((r >> 16) + f->vbl * sp / 64) % VIEW_H;
      x = ((r & 0xffff) + (f->vbl * (f->wind + 10) * (layer + 1) >> 8) + ((SINF(f->vbl * 300 + r) * (4 + layer)) >> 14) + 640) % 320;
      if (x < c0 || x >= c1) continue;
      *(volatile u8 *)(f->fbo + y * 320 + x) = 249;
      if (layer == 3 && x + 1 < c1) { *(volatile u8 *)(f->fbo + y * 320 + x + 1) = 249; if (y + 1 < VIEW_H) *(volatile u16 *)(f->fbo + (y + 1) * 320 + (x & ~1)) = x & 1 ? 249 : 249 << 8; }
    }
  }
  if (host.sim.time < 0x3600 || host.sim.time > 0xD400) if (f->rain < 30 && f->snow < 30) for (i = 0; i < 28; i++) {   /* fireflies, warm nights */
    u32 r = hash(i * 7907), t = f->vbl + (r & 4095); s32 dx, dy, z, x, S, row; int px, on = (t >> 3) & 15;
    if (on > 5) continue;                                    /* blink */
    dx = ((((r & 0xffff) << 5) + (SIN(t * 90) << 1) - f->camx) & 0x1fffff) - 0x100000;      /* one 32 m block, repeated */
    dy = ((((r >> 16) << 5) + (COS(t * 70 + r) << 1) - f->camy) & 0x1fffff) - 0x100000;
    z = ((dx >> 8) * f->fx + (dy >> 8) * f->fy) >> 16; if (z < 100 || z > 960) continue;    /* 1/64 m */
    x = ((dx >> 8) * f->rx + (dy >> 8) * f->ry) >> 16; S = divs(FOCAL * 4096, z);
    px = 160 + ((x * S) >> 12); if (px < c0 || px >= c1 - 1) continue;
    row = f->horizon + (((f->eye - bilin(f->camx + dx, f->camy + dy) - 700 - (SIN(t * 130 + r) >> 5)) * S) >> 16);
    if (row < 0 || row >= VIEW_H - 1 || row >= snap[snap_of_z[z >> 5] & 31][px >> 1]) continue;
    *(volatile u8 *)(f->fbo + row * 320 + px) = on == 0 || on == 5 ? 251 : 250;
    if (z < 420) { *(volatile u8 *)(f->fbo + row * 320 + px + 1) = 251; *(volatile u8 *)(f->fbo + (row + 1) * 320 + px) = 251; }
  }
}
