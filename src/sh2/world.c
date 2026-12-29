/* The open world: streaming height maps, the player, and the billboard list. */
#include "engine.h"
#include "../shared/sim.h"
#include "../shared/world.h"
#include "audio_gen.h"
typedef long long s64;
u16 map0[128 * 128] __attribute__((aligned(16))), map1[128 * 128] __attribute__((aligned(16))), map2[128 * 128] __attribute__((aligned(16))), map3[128 * 128] __attribute__((aligned(16)));
u32 detail[64 * 64] __attribute__((aligned(16)));
u8 spr_ram[SPR_RAM_SIZE] __attribute__((aligned(16)));
Spr spr[MAX_SPR]; s16 bucket[NBUCKET];
Frame frame; HostState host; ViewState view;
#define OBJIDX ((const u32 *)ROM(ROMOFF_OBJIDX))
#define OBJECTS ((const u8 *)ROM(ROMOFF_OBJECTS))
#define PATH ((const u16 *)ROM(ROMOFF_PATH))

/* ---- streaming: three 128x128 windows (1, 2 and 4 m cells), addressed
 * toroidally, kept ahead of the camera.  Only new rows and columns are read. */
static struct { u16 *map; u32 rom; int size; s32 ox, oy; } lv[3] = {
  { map0, ROMOFF_WORLD0, 1024, 0, 0 }, { map1, ROMOFF_WORLD1, 512, 0, 0 }, { map2, ROMOFF_WORLD2, 256, 0, 0 } };
static void load_row(int l, s32 x, s32 y) {
  int m = lv[l].size - 1, i; const u16 *s = (const u16 *)ROM(lv[l].rom) + (y & m) * lv[l].size; u16 *d = lv[l].map + ((y & 127) << 7);
  for (i = 0; i < 128; i++, x++) d[x & 127] = s[x & m];
}
static void load_col(int l, s32 x, s32 y) {
  int m = lv[l].size - 1, n = lv[l].size, i; const u16 *s = (const u16 *)(ROM(lv[l].rom) | 0x20000000) + (x & m); u16 *d = lv[l].map + (x & 127);
  for (i = 0; i < 128; i++, y++) d[(y & 127) << 7] = s[(y & m) * n];
}
static s32 wrapd(s32 d, int n) { d &= n - 1; return d >= n / 2 ? d - n : d; }
void world_stream(s32 x, s32 y, s16 fx, s16 fy) {
  int l;
  for (l = 0; l < 3; l++) {
    s32 ox = (x >> (16 + l)) + ((fx * 30) >> 14) - 64, oy = (y >> (16 + l)) + ((fy * 30) >> 14) - 64;
    s32 dx = wrapd(ox - lv[l].ox, lv[l].size), dy = wrapd(oy - lv[l].oy, lv[l].size);
    if (dx > 127 || dx < -127 || dy > 127 || dy < -127) { int i; for (i = 0; i < 128; i++) load_row(l, ox, oy + i); }
    else {
      s32 cx = lv[l].ox, cy = lv[l].oy;
      while (dy > 0) { load_row(l, cx, cy + 128); cy++; dy--; }
      while (dy < 0) { cy--; load_row(l, cx, cy); dy++; }
      while (dx > 0) { load_col(l, cx + 128, cy); cx++; dx--; }
      while (dx < 0) { cx--; load_col(l, cx, cy); dx++; }
    }
    lv[l].ox = ox; lv[l].oy = oy;
  }
}
void world_init(void) {
  int i; const u32 *s = (const u32 *)ROM(ROMOFF_SPR_RAM); u32 *d = (u32 *)spr_ram; const u32 *q = (const u32 *)ROM(ROMOFF_DETAIL);
  for (i = 0; i < (int)(sizeof spr_ram + 3) / 4; i++) d[i] = s[i];
  for (i = 0; i < 64 * 64; i++) detail[i] = q[i];
  q = (const u32 *)ROM(ROMOFF_WORLD3); d = (u32 *)map3; for (i = 0; i < 64 * 128; i++) d[i] = q[i];      /* the whole world at 8 m */
  for (i = 0; i < 3; i++) lv[i].ox = lv[i].oy = 100000;
}

/* ---- player ------------------------------------------------------------- */
static s32 px, py, pz, vz, vx, vy; static u16 yaw; static s16 turn, hor = 98; static int onground = 1, wpt, stride; static s16 autohor;
static u16 oldpad, oldopts; static s32 bob;
void player_init(void) {
  px = PATH[4] << 10; py = PATH[5] << 10; wpt = 3; yaw = 0x1800; hor = 98; vz = 0; onground = 1;
  world_stream(px, py, 0, -16384);
  pz = ground(px, py, 0);
}
static s32 iabs(s32 a) { return a < 0 ? -a : a; }
u16 rnd16(void) { static u16 s = 0xACE1; s ^= s << 7; s ^= s >> 9; s ^= s << 8; return s; }
static u16 heading(s32 dx, s32 dy) {            /* atan2 by search on the sine table: fine for steering */
  s32 ax = iabs(dx), ay = iabs(dy), r; u16 a;
  if (ax + ay == 0) return 0;
  r = ax > ay ? divs(ay << 13, ax) : divs(ax << 13, ay);        /* 0..8192 */
  r = r + ((r * (8192 - r)) >> 15);                              /* octant bulge */
  a = ax > ay ? 16384 - r : r;                                   /* from north, clockwise */
  if (dy > 0) a = 32768 - a;                                     /* y grows to the south */
  return dx < 0 ? -a : a;
}
void player_update(int ticks) {
  u16 pad = host.pad, mat; int t, fly = host.opts & OPT_FLY, autop = host.opts & (OPT_AUTO | OPT_BENCH);
  s32 gz;
  if (ticks > 8) ticks = 8;
  if ((host.opts & OPT_BENCH) && !(oldopts & OPT_BENCH)) { player_init(); }
  if (autop && !(oldopts & (OPT_AUTO | OPT_BENCH))) {            /* join the trail at its nearest point */
    int i; s32 best = 0x7fffffff;
    for (i = 0; i < 256; i++) { s32 dx = (s16)(PATH[2 * i] - (px >> 10)), dy = (s16)(PATH[2 * i + 1] - (py >> 10)), d = iabs(dx) + iabs(dy); if (d < best) best = d, wpt = i; }
  }
  oldopts = host.opts;
  for (t = 0; t < ticks; t++) {
    s16 want = 0; s32 fwd = 0, side = 0, sp, tx, ty;
    if (autop) {
      s32 dx = (s16)(PATH[2 * ((wpt + 2) & 255)] - (px >> 10)), dy = (s16)(PATH[2 * ((wpt + 2) & 255) + 1] - (py >> 10)); s16 e;
      if (iabs(dx) + iabs(dy) < 14 * 64) wpt = (wpt + 1) & 255;
      e = heading(dx, dy) - yaw; want = e >> 5; if (want > 260) want = 260; if (want < -260) want = -260;
      fwd = fly ? 420 : 260; autohor += ((98 - hor) >> 3);
      if (hor > 100) hor--; else if (hor < 96) hor++;
    } else {
      int look = pad & PAD_C;
      if (!look || !(pad & (PAD_LEFT | PAD_RIGHT))) { if (pad & PAD_LEFT) want = -420; if (pad & PAD_RIGHT) want = 420; }
      if (look) {
        if (pad & PAD_UP && hor < 136) hor++; if (pad & PAD_DOWN && hor > 40) hor--;
        if (pad & PAD_LEFT) side = -190; if (pad & PAD_RIGHT) side = 190;
      } else { if (pad & PAD_UP) fwd = fly ? 330 : pad & PAD_A ? 560 : 230; if (pad & PAD_DOWN) fwd = -170; }
      if (pad & PAD_X) side = -190; if (pad & PAD_Z) side = 190;
      if (fly) { fwd *= 4; side *= 3; if (pad & PAD_B) vz += 60; else if (pad & (PAD_A | PAD_Y)) vz -= 60; }
      else if (pad & PAD_B && onground) { vz = 270; onground = 0; }
    }
    turn += (want - turn) >> 2; yaw += turn;
    /* velocity in 1/4096 m per tick, smoothed */
    tx = (SIN(yaw) * fwd + COS(yaw) * side) >> 12; ty = (-COS(yaw) * fwd + SIN(yaw) * side) >> 12;
    ground(px, py, &mat);
    if ((mat & 32) && !fly) { tx >>= 1; ty >>= 1; }
    vx += (tx - vx) >> 3; vy += (ty - vy) >> 3;
    if (vx < 0 && vx > -8) vx = 0; if (vy < 0 && vy > -8) vy = 0;
    px = (px + vx * 4) & 0x3ffffff; py = (py + vy * 4) & 0x3ffffff;
    gz = ground(px, py, 0);
    sp = iabs(vx) + iabs(vy);
    if (fly) {
      vz -= vz >> 4; pz += vz >> 2; onground = 0;
      if (autop) pz += ((gz + 14000) - pz) >> 6;
      if (pz < gz) pz = gz; if (pz > 88000) pz = 88000;
    } else {
      if (!onground) {
        vz -= 11; pz += vz >> 2;
        if (pz <= gz) { pz = gz; onground = 1; pwm_play((mat & 32) ? SND_SPLASH : SND_LAND, 200, 128, 256); vz = 0; }
      } else {
        if (gz < pz - 700) { onground = 0; vz = 0; } else pz += (gz - pz) >> 2;
        stride += sp;
        if (stride > 26000) {                                      /* a footfall */
          static u8 foot; int m = mat & 31, path = m >= 11 && m <= 18;
          stride -= 26000; foot ^= 1;
          pwm_play((mat & 32) ? SND_SPLASH : (path ? SND_PATH1 : SND_STEP1) + foot, (mat & 32) ? 110 : 90 + (rnd16() & 31), foot ? 150 : 106, 236 + (rnd16() & 31));
        }
      }
      bob = sp > 200 && onground ? (SIN((stride * 5) >> 1) >> 9) + 32 : bob - (bob >> 3);
    }
  }
  /* solid trunks: push out of any within 0.7 m, across sector borders too */
  if (!fly) {
    int x0 = (px - 0xC000) >> 20, x1 = (px + 0xC000) >> 20, y0 = (py - 0xC000) >> 20, y1 = (py + 0xC000) >> 20, i, j;
    for (j = y0; j <= y1; j++) for (i = x0; i <= x1; i++) {
      u32 k = (j & 63) * 64 + (i & 63), a = OBJIDX[k], b = OBJIDX[k + 1];
      for (; a < b; a++) {
        const u8 *o = OBJECTS + a * 4; s32 dx, dy;
        if (!((OBJ_SOLID >> o[2]) & 1)) continue;
        dx = (px >> 10) - (i * 1024 + o[0] * 4); dy = (py >> 10) - (j * 1024 + o[1] * 4);
        if (iabs(dx) >= 45 || iabs(dy) >= 45) continue;
        if (iabs(dx) > iabs(dy)) px += ((dx > 0 ? 45 : -45) - dx) << 10; else py += ((dy > 0 ? 45 : -45) - dy) << 10;
      }
    }
    px &= 0x3ffffff; py &= 0x3ffffff;
  }
  ground(px, py, &mat);
  { Frame *f = &frame; s32 eye = pz + (fly ? 1200 : EYE + bob - ((mat & 32) ? 500 : 0));
    f->camx = px; f->camy = py; f->eye = eye;
    f->fx = SIN(yaw); f->fy = -COS(yaw); f->rx = COS(yaw); f->ry = SIN(yaw);
    f->horizon = hor; }
  oldpad = pad;
  view.yaw = yaw; view.horizon = hor; view.px = px >> 10; view.py = py >> 10; view.alt = pz >> 6;
  view.info = (fly ? 1 : 0) << 8 | (autop ? 1 : 0) << 9 | mat;
}

/* ---- billboards ------------------------------------------------------------ */
static int nspr;
static void add_sprite(int id, s32 z64, s32 x64, s32 H, int size, int flip) {
  const SprDef *d = &spr_defs[id]; Spr *s; const SprMip *m; Frame *f = &frame;
  s32 S, w, h, k, l, b, ppt;
  if (nspr >= MAX_SPR) return;
  S = divs(FOCAL * 4096, z64);                                     /* px per 1/1024 m, 16.16 */
  h = (d->h * size) >> 7;
  k = z64 < 12 * 64 ? 0 : z64 < 26 * 64 ? 1 : z64 < 58 * 64 ? 2 : 3;
  if (d->h < 2500) k = z64 < 4 * 64 ? 0 : z64 < 9 * 64 ? 1 : z64 < 20 * 64 ? 2 : 3;
  m = &d->mip[k];
  ppt = divs(h * S, m->h); if (ppt < 256) return;
  s = &spr[nspr];
  s->ppt = ppt; s->tpp = (u32)divs(0x7fffffff, ppt) << 1;
  w = m->cols * ppt;
  s->xc = (80 << 16) + x64 * S * 8 - (w >> 1);
  if (s->xc >= COLS << 16 || s->xc + w <= 0) return;
  s->top = ((s32)f->horizon << 16) + (f->eye - H) * S - m->h * ppt;
  if (s->top >= VIEW_H << 16) return;
  l = (s32)(((z64 << 2) * f->fogk) >> 20) - 1; if (l < 0) l = 0; if (l > 12) l = 12; l = (l + 1) >> 1;
  s->haze = l << 13 | l << 5; s->flip = flip; s->mip = m;
  b = z64 >> 5; if (b > 255) b = 255;
  s->snap = snap_of_z[b]; s->next = bucket[b]; bucket[b] = nspr++;
}
static s32 height_at(s32 x64, s32 y64, s32 z64) {                    /* absolute position, 1/64 m */
  if (z64 < 27 * 64) return ground(x64 << 10, y64 << 10, 0);
  if (z64 < 62 * 64) return map0[((y64 >> 6) & 127) << 7 | ((x64 >> 6) & 127)] & 0xffc0;
  return map1[((y64 >> 7) & 127) << 7 | ((x64 >> 7) & 127)] & 0xffc0;
}
void sprites_build(void) {
  static const u8 spr_of[OBJ_COUNT] = { SPR_OAK, SPR_PINE, SPR_SPRUCE, SPR_BIRCH, SPR_BUSH, SPR_ROCK, SPR_STONE, SPR_DEAD, SPR_FERN, SPR_FLOWERS, SPR_REEDS, SPR_LOG };
  static const u16 far_of[OBJ_COUNT] = { 7680, 7680, 7680, 7680, 3400, 3600, 7680, 6400, 1300, 2000, 3000, 2500 };
  const Frame *f = &frame; const s32 fx = f->fx, fy = f->fy, rx = f->rx, ry = f->ry; int i, j; u32 a, b;
  s32 cx = f->camx >> 10, cy = f->camy >> 10, sx = cx >> 10, sy = cy >> 10, lim = slice_z[f->nslices - 1] >> 2;
  nspr = 0;
  for (i = 0; i < NBUCKET; i++) bucket[i] = -1;
  /* wildlife first so that it always fits */
  for (i = 0; i < ANIMALS; i++) if (host.sim.animal[i].info & 16) {
    u16 ax = host.sim.animal[i].x, ay = host.sim.animal[i].y, mat; s32 dx = (s16)(ax - cx), dy = (s16)(ay - cy);
    s32 z = (dx * fx + dy * fy) >> 14, x = SH14(dx * rx + dy * ry);
    if (z < 96 || z > 60 * 64 || z > lim || iabs(x) > z) continue;
    mat = map0[((ay >> 6) & 127) << 7 | ((ax >> 6) & 127)]; if (mat & 32) continue;
    add_sprite(SPR_DEER0 + (host.sim.animal[i].info & 7), z, x, height_at(ax, ay, z), 128, host.sim.animal[i].info & 8);
  }
  if (lim > 7680) lim = 7680;
  /* grass and hay tufts are hashed out of the ground colour around the camera */
  { int gx = cx >> 6, gy = cy >> 6, swayt = f->vbl * (40 + f->wind); u32 snowy = host.sim.ground >> 8;
    s32 ox = (gx << 6) + 32 - cx, oy = (gy << 6) + 32 - cy, zr = (ox - 12 * 64) * fx + (oy - 12 * 64) * fy, zi = fx * 64, zj = fy * 64;
    for (j = -12; j <= 12; j++, zr += zj) { s32 zz = zr; for (i = -12; i <= 12; i++, zz += zi) {      /* zz: depth in 1/64 m, .14 */
      s32 wx, wy, dx, dy, z, x; u32 h; int m, hay, fr;
      if (zz < 90 << 14 || zz > (12 * 64) << 14) continue;
      wx = gx + i; wy = gy + j;
      m = map0[(wy & 127) << 7 | (wx & 127)] & 63;
      if (m < 1 || m > 10) continue; hay = m >= 7;
      h = (wx & 1023) * 0x9E3779B1u ^ (wy & 1023) * 0x85EBCA77u; h ^= h >> 16;
      if ((h & 255) > (hay ? 160u : 100u) || (snowy > 100 && (h & 256))) continue;
      dx = ox + (i << 6) + ((h >> 8) & 63) - 32; dy = oy + (j << 6) + ((h >> 14) & 63) - 32; z = SH14(dx * fx + dy * fy); x = SH14(dx * rx + dy * ry);
      if (z < 80 || iabs(x) > z - (z >> 2) + 50) continue;
      fr = SIN(swayt + (wx + wy) * 5000); fr = fr > 6000 ? 2 : fr < -6000 ? 0 : 1;
      add_sprite((hay ? SPR_HAY0 : SPR_GRASS0) + fr, z, x, ground((dx + cx) << 10, (dy + cy) << 10, 0), 90 + ((h >> 20) & 63), (h >> 26) & 1);
    } } }
  /* static objects, by 16 m sector */
  for (j = -8; j <= 8; j++) for (i = -8; i <= 8; i++) {
    s32 bx = ((sx + i) << 10) - cx, by = ((sy + j) << 10) - cy, dx = bx + 512, dy = by + 512, z = SH14(dx * fx + dy * fy), x; int si;
    if (z < -724 || z > lim + 724) continue;
    x = SH14(dx * rx + dy * ry); if (iabs(x) > z - (z >> 2) + 1300) continue;
    si = ((sy + j) & 63) << 6 | ((sx + i) & 63); a = OBJIDX[si]; b = OBJIDX[si + 1];
    for (; a < b; a++) {
      u32 o = ((const u32 *)OBJECTS)[a]; int ty = (o >> 8) & 255;
      dx = bx + ((o >> 24) << 2); dy = by + (((o >> 16) & 255) << 2);
      z = SH14(dx * fx + dy * fy); if (z < 56 || z > lim || z > far_of[ty]) continue;
      x = SH14(dx * rx + dy * ry); if (iabs(x) > z - (z >> 2) + 400) continue;
      if (z > 5000 && ((o >> 17) & 1) && ty != OBJ_STONE) continue;          /* thin out the far woods */
      add_sprite(spr_of[ty], z, x, height_at(dx + cx, dy + cy, z), o & 255, (o >> 19) & 1);
    }
  }
  view.sprites = nspr;
}
