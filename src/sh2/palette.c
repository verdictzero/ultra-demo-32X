/* All lighting is done here: 7 haze levels x 32 materials are re-lit for the
 * time of day, weather, season, snow and wet ground, then uploaded in vblank. */
#include "engine.h"
#include "../shared/sky.h"
#include "../shared/sim.h"
#include "basepal.h"
static u16 pal[256] __attribute__((aligned(16)));
static SkyKey sky; static u8 adj[32][3]; static int phase;
static inline int mix(int a, int b, int k) { return a + (((b - a) * k) >> 8); }
static inline u16 rgb(int r, int g, int b) { return (b >> 3) << 10 | (g >> 3) << 5 | r >> 3; }

static void adjust(void) {                                /* season, snow and wetness */
  static const u8 autumn[8][3] = { {58,30,14}, {96,44,16}, {150,66,22}, {190,92,30}, {214,130,48}, {214,154,52}, {236,196,92}, {0,0,0} };
  int i, c, snow = host.sim.ground >> 8, wet = host.sim.ground & 255, au = (host.sim.season - 150) * 4;
  if (au < 0) au = 0; if (au > 240) au = 240;
  for (i = 0; i < 32; i++) {
    int k = 0, w = 0;
    const u8 *b = basepal[i];
    if (i >= 1 && i <= 10) k = i < 4 ? 120 + i * 30 : 235, w = 190; else if (i >= 11 && i <= 14) k = 150, w = 160; else if (i >= 15 && i <= 18) k = 130, w = 190;
    else if (i >= 22 && i <= 28) k = 120 + (i - 22) * 14, w = 220; else if (i == 0) w = 220; else w = 256;
    if (k) { int ramp = i <= 10 ? ((i - 1) % 6) * 10 : 0; k = (k * snow) >> 8; w = 256 - (((256 - w) * wet) >> 8);
      for (c = 0; c < 3; c++) {
        int v = b[c];
        if (i >= 22 && i <= 28) v = mix(v, autumn[i - 22][c], au); else if (i <= 10 && i) v = mix(v, (v * 3 + autumn[3][c]) >> 2, au);
        v = (v * w) >> 8;
        adj[i][c] = mix(v, (c == 2 ? 236 : 222) - 40 + ramp / 2 + (i & 3) * 6, k);
      } }
    else for (c = 0; c < 3; c++) adj[i][c] = b[c];
  }
}
/* one call per frame; the full set is refreshed every four frames */
void palette_update(void) {
  int i, l, c;
  if (phase == 0) { SimState s = host.sim; s.flash = 0; sky_eval(&s, &sky); adjust(); }
  for (l = phase; l < 7; l += 4) {
    int k = (l * 256) / 7 + (l == 6 ? 14 : 0), t = frame.vbl >> 3;
    for (i = 0; i < 32; i++) {
      int o[3], j = i;
      if (i >= 19 && i <= 21) {                           /* water: sky reflection plus moving glints */
        static const u8 refl[3] = { 90, 130, 205 }; int g = (i + t) % 3;
        for (c = 0; c < 3; c++) o[c] = mix((adj[19][c] * sky.light[c]) >> 8, mix(sky.zen[c], sky.hor[c], 150), refl[i == 21 ? (g ? 2 : 1) : g]);
      } else for (c = 0; c < 3; c++) o[c] = (adj[j][c] * (sky.light[c] + 6)) >> 8;
      for (c = 0; c < 3; c++) { o[c] = mix(o[c], sky.hor[c], k); if (o[c] > 255) o[c] = 255; }
      pal[l << 5 | i] = rgb(o[0], o[1], o[2]);
    }
  }
  if (phase == 3) {
    for (i = 0; i < 24; i++) {
      int k = i * 256 / 23; k = 256 - (((256 - k) * (256 - k)) >> 8);
      pal[224 + i] = 0x8000 | rgb(mix(sky.hor[0], sky.zen[0], k), mix(sky.hor[1], sky.zen[1], k), mix(sky.hor[2], sky.zen[2], k));
    }
    pal[248] = rgb(mix(sky.hor[0], 255, 70), mix(sky.hor[1], 255, 74), mix(sky.hor[2], 255, 90));
    { int w = (sky.light[1] >> 1) + 120; pal[249] = rgb(w, w, w > 245 ? 255 : w + 10); }
    pal[250] = rgb(214, 255, 90); pal[251] = rgb(120, 160, 40); pal[255] = 0x8000;
    pal[0] = 0x8000 | (pal[224] & 0x7fff);
  }
  phase = (phase + 1) & 3;
}
void palette_upload(void) {
  int i, f = host.sim.flash; volatile u16 *d = CRAM32;
  if (!f) { for (i = 0; i < 256; i += 4) { d[i] = pal[i]; d[i + 1] = pal[i + 1]; d[i + 2] = pal[i + 2]; d[i + 3] = pal[i + 3]; } return; }
  f = (f * 3) >> 6;                                       /* lightning: everything towards blue-white */
  for (i = 0; i < 256; i++) {
    u32 p = pal[i]; int r = p & 31, g = (p >> 5) & 31, b = (p >> 10) & 31;
    r += ((28 - r) * f) >> 4; g += ((29 - g) * f) >> 4; b += ((31 - b) * f) >> 4;
    d[i] = (p & 0x8000) | b << 10 | g << 5 | r;
  }
}
/* dithered gradient, one word (two pixels) per row */
void palette_sky(void) {
  int r, h = frame.horizon;
  for (r = 0; r < VIEW_H; r++) {
    int d = h - r, v, a, b;
    if (d < 0) d = 0;
    v = d * 46; if (v > 23 * 256) v = 23 * 256;
    a = v >> 8; b = v & 255;
    if (r & 1) frame.sky[r] = (224 + a + (b > 32)) << 8 | (224 + a + (b > 160));
    else frame.sky[r] = (224 + a + (b > 224)) << 8 | (224 + a + (b > 96));
  }
}
