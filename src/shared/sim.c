/* Weather, time of day and wildlife.  Compiled for both 68000s: it runs on the
 * Sega CD's 12.5 MHz CPU when there is one and on the console's own otherwise. */
#include "sim.h"

/*                         cloud fog rain snow wind cover wet */
static const u8 target[W_COUNT][7] = {
  [W_CLEAR]    = {  30,   0,   0,   0,  40,   0,   0 },
  [W_FAIR]     = { 110,   8,   0,   0,  70,   0,   0 },
  [W_OVERCAST] = { 200,  40,   0,   0, 100,   0,  30 },
  [W_RAIN]     = { 235,  80, 170,   0, 130,   0, 220 },
  [W_STORM]    = { 255, 100, 255,   0, 240,   0, 255 },
  [W_FOG]      = { 150, 215,   0,   0,  15,   0,  80 },
  [W_SNOW]     = { 215,  90,   0, 220,  60, 255,   0 },
};
/* how fast each quantity follows its target (1/128 units per 8 ticks) */
static const u8 rate[7] = { 30, 30, 48, 48, 40, 26, 26 };
/* likely successors, picked at random */
static const u8 next[W_COUNT][4] = {
  { W_FAIR, W_FAIR, W_FOG, W_CLEAR }, { W_CLEAR, W_OVERCAST, W_OVERCAST, W_FAIR },
  { W_RAIN, W_RAIN, W_SNOW, W_FAIR }, { W_STORM, W_OVERCAST, W_FAIR, W_STORM },
  { W_RAIN, W_RAIN, W_OVERCAST, W_FAIR }, { W_FAIR, W_CLEAR, W_OVERCAST, W_FAIR },
  { W_OVERCAST, W_FAIR, W_SNOW, W_CLEAR },
};
static u16 rnd(Sim *z) { u16 s = z->seed; s ^= s << 7; s ^= s >> 9; s ^= s << 8; return z->seed = s; }

void sim_init(Sim *z, u16 seed) {
  u16 *p = (u16 *)z; int i;
  for (i = 0; i < (int)(sizeof *z / 2); i++) p[i] = 0;
  z->seed = seed | 1;
  z->clock = 0x5000UL << 8;               /* 07:30 */
  z->w = W_FAIR; z->hold = 60 * 45; z->s.season = 128;
  for (i = 0; i < 7; i++) z->cur[i] = (s16)target[W_FAIR][i] << 7;
  for (i = 0; i < ANIMALS; i++) z->an[i].t = 30 * i + 1;
}
static void animals(Sim *z, const SimInput *in) {
  int i;
  for (i = 0; i < ANIMALS; i++) {
    u16 *ax = &z->s.animal[i].x, *ay = &z->s.animal[i].y; u16 frame = 4, d;
    s16 dx = (s16)(*ax - in->px), dy = (s16)(*ay - in->py);
    s16 adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy; s16 dist = adx > ady ? adx + (ady >> 1) : ady + (adx >> 1);
    if (!z->an[i].state || dist > 95 * 64) {           /* (re)introduce ahead of the player, out of sight range */
      d = in->yaw + (s16)(rnd(z) >> 2) - 8192;
      *ax = in->px + (((s32)SIN(d) * (55 * 64)) >> 14) + (rnd(z) & 511);
      *ay = in->py - (((s32)COS(d) * (55 * 64)) >> 14) + (rnd(z) & 511);
      z->an[i].state = 1; z->an[i].dir = rnd(z); z->an[i].t = 60 + (rnd(z) & 255);
    }
    if (dist < 14 * 64 && z->an[i].state != 3) {       /* startled: bolt directly away */
      z->an[i].state = 3; z->an[i].t = 130;
      z->an[i].dir = adx > ady ? (dx > 0 ? 16384 : 49152) : (dy > 0 ? 32768 : 0);
      z->an[i].dir += (s16)(rnd(z) >> 3) - 4096;
    }
    if (--z->an[i].t == 0) {
      z->an[i].state = (rnd(z) & 3) ? 1 : 2; z->an[i].dir += (s16)(rnd(z) >> 2) - 8192; z->an[i].t = 80 + (rnd(z) & 255);
    }
    if (z->an[i].state >= 2) {                         /* 1 graze, 2 walk, 3 run */
      s16 sp = z->an[i].state == 3 ? 9 : 1; d = z->an[i].dir;
      if (sp > 1 || (z->tick & 1)) { *ax += (s16)(((s32)SIN(d) * sp) >> 14); *ay -= (s16)(((s32)COS(d) * sp) >> 14); }
      if (sp == 1 && (z->tick & 3) == 1) { *ax += SIN(d) > 0 ? 1 : -1; *ay -= COS(d) > 0 ? 1 : -1; }
      frame = (z->tick >> (z->an[i].state == 3 ? 2 : 4)) & 3;
    }
    d = z->an[i].dir - in->yaw;                        /* which way does it face on screen? */
    z->s.animal[i].info = 16 | frame | (SIN(d) < 0 ? 8 : 0);
  }
}
void sim_step(Sim *z, const SimInput *in) {
  static const u16 spd[4] = { 0, 776, 7760, 38800 };   /* 24 h in 6 min, 36 s, 7 s */
  int i;
  z->tick++;
  z->clock += spd[in->speed & 3];
  if (in->set_time) z->clock = (u32)in->set_time << 8;
  z->clock &= 0xffffffUL; z->s.time = z->clock >> 8;
  z->s.season = in->season;
  if (in->set_weather) { z->w = in->set_weather - 1; z->hold = 600; }
  else if (--z->hold == 0) { z->w = next[z->w][rnd(z) & 3]; z->hold = 60 * 40 + (rnd(z) & 2047); }
  if ((z->tick & 7) == 0) {
    for (i = 0; i < 7; i++) {
      s16 t = (s16)target[z->w][i] << 7, d = t - z->cur[i], r = rate[i] * 4;
      z->cur[i] += d > r ? r : d < -r ? -r : d;
    }
    z->s.cloud = z->cur[0] >> 7; z->s.fog = z->cur[1] >> 7; z->s.rain = z->cur[2] >> 7; z->s.snow = z->cur[3] >> 7;
    z->s.wind = z->cur[4] >> 7; z->s.ground = (z->cur[5] >> 7) << 8 | z->cur[6] >> 7;
    z->s.weather = z->w;
    if (z->w == W_STORM && z->s.rain > 180 && !z->flash_t && (rnd(z) & 63) == 0) z->flash_t = 26;
  }
  if (z->flash_t) {                                    /* double flicker, then the clap */
    static const u8 f[26] = { 0,0,0,0,0,0,0,0,20,40,70,110,160,220,120,60,40,30,60,140,255,200,140,255,90,20 };
    z->s.flash = f[--z->flash_t]; if (!z->flash_t) z->s.thunder++;
  } else z->s.flash = 0;
  animals(z, in);
}
