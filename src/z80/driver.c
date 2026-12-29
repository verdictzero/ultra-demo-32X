/* ULTRA DEMO 32X - Z80 music driver.  Runs entirely from its own 8 KB, so it
 * never touches the 68000 bus.  Six FM voices plus two PSG echoes; each channel
 * loops its own phrase list, so the parts drift against each other. */
typedef unsigned char u8; typedef unsigned int u16;
#define YM_A0 (*(volatile u8 *)0x4000)
#define YM_D0 (*(volatile u8 *)0x4001)
#define YM_A1 (*(volatile u8 *)0x4002)
#define YM_D1 (*(volatile u8 *)0x4003)
#define PSG   (*(volatile u8 *)0x7F11)
#define MAIL  ((volatile u8 *)0x1FF0)        /* song, attenuation (0.75 dB steps) */
#include "music_gen.h"
extern volatile u8 tick;
static const u16 fnum[12] = { 644, 682, 723, 766, 811, 859, 910, 964, 1021, 1081, 1146, 1214 };
static const u16 psgdiv[12] = { 851, 803, 758, 715, 675, 637, 601, 568, 536, 506, 477, 450 };   /* octave 3 */
static const u8 carriers[8] = { 8, 8, 8, 8, 0x0C, 0x0E, 0x0E, 0x0F };          /* bit per register slot: S1 S3 S2 S4 */
static struct { const u8 *start, *p; u8 dur, left, patch, on; } ch[8];
static u8 song, fade, frames, psgvol[2]; static const Song *cur;
static void ym(u8 part, u8 r, u8 d) {
  while (YM_A0 & 0x80) ;
  if (part) { YM_A1 = r; while (YM_A0 & 0x80) ; YM_D1 = d; } else { YM_A0 = r; while (YM_A0 & 0x80) ; YM_D0 = d; }
}
static void levels(u8 c) {
  const u8 *q = patches[ch[c].patch]; u8 part = c >= 3, k = c >= 3 ? c - 3 : c, i, m = carriers[q[24] & 7], t;
  for (i = 0; i < 4; i++) { t = q[4 + i]; if (m & (1 << i)) { t += fade; if (t > 127) t = 127; } ym(part, 0x40 + (i << 2) + k, t); }
}
static void patch(u8 c, u8 n) {
  const u8 *q = patches[n]; u8 part = c >= 3, k = c >= 3 ? c - 3 : c, i;
  ch[c].patch = n;
  for (i = 0; i < 4; i++) {
    ym(part, 0x30 + (i << 2) + k, q[i]); ym(part, 0x50 + (i << 2) + k, q[8 + i]); ym(part, 0x60 + (i << 2) + k, q[12 + i]);
    ym(part, 0x70 + (i << 2) + k, q[16 + i]); ym(part, 0x80 + (i << 2) + k, q[20 + i]);
  }
  ym(part, 0xB0 + k, q[24]); ym(part, 0xB4 + k, q[25]); levels(c);
}
static void keyoff(u8 c) { ym(0, 0x28, c >= 3 ? c + 1 : c); }
static void note(u8 c, u8 n) {
  u8 o = 0, part = c >= 3, k = c >= 3 ? c - 3 : c; u16 f;
  while (n >= 12) { n -= 12; o++; }
  if (c < 6) {
    keyoff(c); f = fnum[n]; if (c & 1) f += 2;
    ym(part, 0xA4 + k, (o << 3) | (u8)(f >> 8)); ym(part, 0xA0 + k, (u8)f);
    ym(0, 0x28, 0xF0 | (c >= 3 ? c + 1 : c));
  } else {
    f = psgdiv[n]; while (o > 3) { f >>= 1; o--; }
    c -= 6; PSG = 0x80 | (c << 5) | (u8)(f & 15); PSG = (u8)(f >> 4) & 63; psgvol[c] = 5;
  }
}
static void start(u8 s) {
  u8 c; cur = &songs[s - 1];
  for (c = 0; c < 8; c++) { ch[c].start = ch[c].p = cur->part[c]; ch[c].left = 1; ch[c].dur = 4; if (c < 6) { keyoff(c); patch(c, cur->patch[c]); } }
  frames = 1;
}
static void step(void) {
  u8 c, b;
  for (c = 0; c < 8; c++) {
    if (!ch[c].p || --ch[c].left) continue;
    for (;;) {
      b = *ch[c].p++;
      if (b == 0xFF) { ch[c].p = ch[c].start; continue; }
      if (b & 0x80) { ch[c].dur = b & 0x7F; continue; }
      if (b == 0x60) { if (c < 6) keyoff(c); } else if (b != 0x61) note(c, b);   /* 0x61: tie */
      ch[c].left = ch[c].dur; break;
    }
  }
}
void main(void) {
  u8 c, n = 0, want;
  for (c = 0; c < 6; c++) keyoff(c);
  ym(0, 0x22, 0x0B); ym(0, 0x27, 0); ym(0, 0x2B, 0);        /* LFO on, no DAC */
  song = 0; fade = 0;
  __asm__("ei");
  for (;;) {
    while (!tick) ;
    tick = 0; n++;
    want = MAIL[0];
    if (want != song) {                                       /* fade out, then switch */
      if (song == 0 || fade >= 60) { song = want; fade = 0; if (song) start(song); }
      else if ((n & 3) == 0) { fade++; levels(n >> 2 & 7 ? (n >> 2) % 6 : 0); }
    } else if (fade != MAIL[1] && (n & 3) == 0) { if (fade > MAIL[1]) fade--; else fade++; levels((n >> 2) % 6); }
    if (song && --frames == 0) { frames = cur->tempo; step(); }
    if ((n & 7) == 0) for (c = 0; c < 2; c++) { PSG = 0x90 | (c << 5) | (psgvol[c] > 15 ? 15 : psgvol[c]); if (psgvol[c] < 15) psgvol[c]++; }
  }
}
