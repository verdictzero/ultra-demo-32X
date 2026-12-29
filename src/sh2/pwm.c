/* PWM sound, owned by the slave SH-2: DMA channel 1 feeds the 32X DAC while the
 * CPU renders; the end-of-buffer interrupt mixes the next 11.6 ms. */
#include "engine.h"
#define PWM_TABLE
#include "audio_gen.h"
#define LEN 128                          /* mixed at 11025 Hz, played at 22050 Hz */
#define CENTRE 522
#define NV 7
static u32 buf[2][LEN * 2] __attribute__((aligned(16)));
static struct { const s8 *p; u32 pos, step, end; s16 vl, vr; u8 loop; } v[NV];
static volatile u32 rq[8]; static volatile u16 rq_head; static u16 rq_tail; static u8 cur, nextv;
static volatile u16 amb[2];              /* rain, wind volume (no Sega CD) */
volatile u16 snd_req[8];
void pwm_play(int snd, int vol, int pan, int step) {         /* master side */
  u16 h = *UNCACHED(&rq_head);
  *UNCACHED(&rq[h & 7]) = snd << 24 | (vol & 255) << 16 | (pan & 255) << 8 | (step >> 1 & 255);
  *UNCACHED(&rq_head) = h + 1;
}
static void start(int k, int snd, int vol, int pan, int step) {
  v[k].p = (const s8 *)ROM(ROMOFF_PWM) + pwm_tab[snd].off; v[k].pos = 0; v[k].step = step << 8; v[k].end = pwm_tab[snd].len << 16;
  v[k].loop = pwm_tab[snd].loop; v[k].vl = vol * (255 - pan) >> 7; v[k].vr = vol * pan >> 7;
}
static void fill(u32 *out) {
  static s32 mix[LEN * 2]; int i, k; static s32 pl, pr;
  for (i = 0; i < LEN * 2; i += 4) mix[i] = mix[i + 1] = mix[i + 2] = mix[i + 3] = 0;
  while (rq_tail != *UNCACHED(&rq_head)) {
    u32 r = *UNCACHED(&rq[rq_tail & 7]); int snd = r >> 24; rq_tail++;
    k = snd == SND_THUNDER ? 4 : nextv; if (k != 4) nextv = (nextv + 1) & 3;
    start(k, snd, (r >> 16) & 255, (r >> 8) & 255, (r & 255) * 2);
  }
  for (k = 5; k < 7; k++) {
    int vol = *UNCACHED(&amb[k - 5]);
    if (vol && !v[k].p) start(k, k == 5 ? SND_RAIN : SND_WIND, vol, 128, 256);
    if (v[k].p) { v[k].vl = v[k].vr = vol; if (!vol) v[k].p = 0; }
  }
  for (k = 0; k < NV; k++) if (v[k].p) {
    const s8 *p = v[k].p; u32 pos = v[k].pos, st = v[k].step, end = v[k].end; int vl = v[k].vl, vr = v[k].vr; s32 *m = mix;
    for (i = LEN; i; i--) {
      int s = p[pos >> 16]; *m++ += s * vl; *m++ += s * vr;
      pos += st; if (pos >= end) { if (v[k].loop) pos -= end; else { v[k].p = 0; break; } }
    }
    v[k].pos = pos;
  }
  out = UNCACHED(out);
  for (i = 0; i < LEN; i++) {
    s32 l = CENTRE + (mix[2 * i] >> 7), r = CENTRE + (mix[2 * i + 1] >> 7);
    if (l < 2) l = 2; if (l > 1042) l = 1042; if (r < 2) r = 2; if (r > 1042) r = 1042;
    *out++ = ((pl + l) >> 1) << 16 | ((pr + r) >> 1); *out++ = l << 16 | r; pl = l; pr = r;
  }
}
static void kick(int b) {
  R32(0xFFFFFF9C) = 0;                                       /* CHCR1 off, clear TE */
  (void)R32(0xFFFFFF9C); R32(0xFFFFFF9C) = 0;
  R32(0xFFFFFF90) = (u32)buf[b] | 0x20000000; R32(0xFFFFFF94) = 0x20004034; R32(0xFFFFFF98) = LEN * 2;
  R32(0xFFFFFF9C) = 0x18E5;                                  /* long, src++, DREQ edge, interrupt, go */
}
void slave_dma(void) { cur ^= 1; kick(cur); fill(buf[cur ^ 1]); }
void pwm_init(void) {
  int i;
  PWM_CYCLE = 1044; PWM_CTL = 0x0185;                        /* 23.01 MHz / 1043 = 22.06 kHz */
  for (i = 0; i < 64; i++) { int t = 5000; while ((PWM_L & 0x8000) && --t) ; PWM_L = CENTRE; PWM_R = CENTRE; }
  for (i = 0; i < LEN * 2; i++) UNCACHED(buf[0])[i] = UNCACHED(buf[1])[i] = CENTRE << 16 | CENTRE;
  R8(0xFFFFFE72) = 0;                                        /* DRCR1: external request */
  R32(0xFFFFFFA8) = 72;                                      /* DMA1 end vector */
  R16(0xFFFFFEE2) = 0x0A00;                         /* DMAC priority 10 */
  R32(0xFFFFFFB0) = 1;                                       /* DMAOR: enable */
  kick(0);
}
/* master, once per frame: ambience for a 32X without the Sega CD */
void pwm_ambience(void) {
  static u16 wait = 90, thunder; const SimState *s = &host.sim; int cd = host.opts & OPT_CD, day = s->time > 0x3800 && s->time < 0xD000;
  if (s->thunder != thunder) { thunder = s->thunder; pwm_play(SND_THUNDER, 215 + (rnd16() & 31), 80 + (rnd16() & 95), 200 + (rnd16() & 63)); }
  *UNCACHED(&amb[0]) = cd ? 0 : (s->rain * 5) >> 4; *UNCACHED(&amb[1]) = cd ? 0 : (s->wind * 3) >> 4;
  if (cd || --wait) return;
  wait = 24 + (rnd16() & 63);
  if (s->rain > 60 || s->snow > 60) return;
  if (day) pwm_play(rnd16() & 1 ? SND_BIRD1 : SND_BIRD2, 26 + (rnd16() & 31), rnd16() & 255, 220 + (rnd16() & 63)); else pwm_play(SND_CRICKET, 22, 64 + (rnd16() & 127), 256), wait = 12;
}
