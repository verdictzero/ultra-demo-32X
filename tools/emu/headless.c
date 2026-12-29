/* Scripted headless libretro frontend for testing ULTRA DEMO 32X.
 *
 *   headless core.so content [options]
 *     --frames N          run N frames
 *     --shot a,b,c        save a PPM of those frames (or --every N)
 *     --out DIR           output directory (default .)
 *     --input FILE        lines of "frame buttons" (e.g. "120 up+a"); held until next line
 *     --wav FILE          record audio
 *     --zram FILE         dump the Z80 RAM at the end
 *     --solo fm,psg,pcm,pwm   hear only these sound chips
 *     --opt key=value     libretro core option
 *     --poke F:ADDR=VAL   at frame F, write a 16-bit word into 68000 work RAM (hex address)
 *     --peek ADDR         print a 16-bit word of 68000 work RAM at the end
 *     --prof FILE         SH-2 cycle histogram by address (patched core, UD_COST=1)
 *     --trace FILE        write one "TLM" line per telemetry record the ROM emits
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdint.h>
#include <dlfcn.h>
#include "libretro.h"

static enum retro_pixel_format fmt = RETRO_PIXEL_FORMAT_0RGB1555;
static const char *outdir = ".";
static const char *optk[64], *optv[64]; static int nopt;
static int frame, want_shot, verbose;
static uint16_t pad;
static FILE *wav; static uint32_t wavbytes;
static uint8_t *lastimg; static unsigned lastw, lasth;

static void logcb(enum retro_log_level l, const char *f, ...) {
  va_list a; if (!verbose && l < RETRO_LOG_WARN) return;
  va_start(a, f); vfprintf(stderr, f, a); va_end(a);
}
static bool env(unsigned cmd, void *d) {
  switch (cmd) {
  case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: fmt = *(enum retro_pixel_format *)d; return true;
  case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: ((struct retro_log_callback *)d)->log = logcb; return true;
  case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
  case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char **)d = outdir; return true;
  case RETRO_ENVIRONMENT_GET_CAN_DUPE: *(bool *)d = true; return true;
  case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *(bool *)d = false; return true;
  case RETRO_ENVIRONMENT_GET_VARIABLE: {
    struct retro_variable *v = d; v->value = NULL;
    for (int i = 0; i < nopt; i++) if (!strcmp(v->key, optk[i])) v->value = optv[i];
    return v->value != NULL; }
  }
  return false;
}
static void video(const void *p, unsigned w, unsigned h, size_t pitch) {
  if (!p) { if (!want_shot || !lastimg) return; }
  else {
    lastimg = realloc(lastimg, w * h * 3); lastw = w; lasth = h;
    uint8_t *o = lastimg;
    for (unsigned y = 0; y < h; y++) {
      const uint8_t *r = (const uint8_t *)p + y * pitch;
      for (unsigned x = 0; x < w; x++) {
        if (fmt == RETRO_PIXEL_FORMAT_XRGB8888) { uint32_t c = ((uint32_t *)r)[x]; *o++ = c >> 16; *o++ = c >> 8; *o++ = c; }
        else if (fmt == RETRO_PIXEL_FORMAT_RGB565) { uint16_t c = ((uint16_t *)r)[x];
          *o++ = (c >> 11) * 255 / 31; *o++ = ((c >> 5) & 63) * 255 / 63; *o++ = (c & 31) * 255 / 31; }
        else { uint16_t c = ((uint16_t *)r)[x]; *o++ = ((c >> 10) & 31) * 255 / 31; *o++ = ((c >> 5) & 31) * 255 / 31; *o++ = (c & 31) * 255 / 31; }
      }
    }
  }
  if (want_shot) {
    char n[512]; snprintf(n, sizeof n, "%s/f%05d.ppm", outdir, frame);
    FILE *f = fopen(n, "wb"); fprintf(f, "P6\n%u %u\n255\n", lastw, lasth);
    fwrite(lastimg, 3, lastw * lasth, f); fclose(f);
  }
}
static size_t audiob(const int16_t *d, size_t n) { if (wav) { fwrite(d, 4, n, wav); wavbytes += n * 4; } return n; }
static void audio1(int16_t l, int16_t r) { int16_t s[2] = { l, r }; audiob(s, 1); }
static void poll(void) {}
static int16_t input(unsigned port, unsigned dev, unsigned idx, unsigned id) {
  if (port || (dev & 0xff) != RETRO_DEVICE_JOYPAD) return 0;
  return id == RETRO_DEVICE_ID_JOYPAD_MASK ? pad : (pad >> id) & 1;
}
static uint16_t parse(const char *s) {
  /* PicoDrive pad mapping: MD A=Y, B=B, C=A, X=L, Y=X, Z=R, MODE=select */
  static const struct { const char *n; int id; } m[] = {
    {"up",4},{"down",5},{"left",6},{"right",7},{"start",3},{"mode",2},
    {"a",1},{"b",0},{"c",8},{"x",10},{"y",9},{"z",11} };
  uint16_t r = 0; char t[128]; strncpy(t, s, 127); t[127] = 0;
  for (char *q = strtok(t, "+"); q; q = strtok(NULL, "+"))
    for (unsigned i = 0; i < sizeof m / sizeof *m; i++) if (!strcmp(q, m[i].n)) r |= 1 << m[i].id;
  return r;
}
#define SYM(t, n) __typeof__(t) *p_##n = (__typeof__(t) *)dlsym(so, #n); if (!p_##n) { fprintf(stderr, "missing %s\n", #n); return 1; }
#define ZRAM_OFS 0x20000      /* struct PicoMem: 64 KB RAM, 64 KB VRAM, then the Z80 RAM */
int main(int c, char **v) {
  int frames = 60, every = 0; int shots[256], ns = 0; const char *inp = NULL, *trace = NULL, *wn = NULL;
  static struct { int f; uint16_t b; } in[1024]; int nin = 0, ii = 0;
  static struct { int f; unsigned a, v; } pk[256]; int npk = 0; unsigned peek[32]; int npe = 0; const char *prof = NULL; unsigned mute = 0; const char *zr = NULL;
  if (c < 3) return 1;
  for (int i = 3; i < c; i++) {
    if (!strcmp(v[i], "--frames")) frames = atoi(v[++i]);
    else if (!strcmp(v[i], "--every")) every = atoi(v[++i]);
    else if (!strcmp(v[i], "--out")) outdir = v[++i];
    else if (!strcmp(v[i], "--input")) inp = v[++i];
    else if (!strcmp(v[i], "--trace")) trace = v[++i];
    else if (!strcmp(v[i], "--wav")) wn = v[++i];
    else if (!strcmp(v[i], "--poke")) { if (npk < 256 && sscanf(v[++i], "%d:%x=%i", &pk[npk].f, &pk[npk].a, (int *)&pk[npk].v) == 3) npk++; }
    else if (!strcmp(v[i], "--solo")) { static const struct { const char *n; unsigned b; } k[] = { {"fm", 1}, {"psg", 2}, {"pcm", 1 << 10}, {"pwm", 1 << 21} };
      mute = 1 | 2 | 1 << 10 | 1 << 21; i++; for (int j = 0; j < 4; j++) if (strstr(v[i], k[j].n)) mute &= ~k[j].b; }
    else if (!strcmp(v[i], "--zram")) zr = v[++i];
    else if (!strcmp(v[i], "--prof")) prof = v[++i];
    else if (!strcmp(v[i], "--peek")) { if (npe < 32) peek[npe++] = strtoul(v[++i], 0, 16); }
    else if (!strcmp(v[i], "-v")) verbose = 1;
    else if (!strcmp(v[i], "--shot")) { for (char *t = strtok(v[++i], ","); t && ns < 256; t = strtok(NULL, ",")) shots[ns++] = atoi(t); }
    else if (!strcmp(v[i], "--opt")) { char *e = strchr(v[++i], '='); *e = 0; optk[nopt] = v[i]; optv[nopt++] = e + 1; }
  }
  if (inp) { FILE *f = fopen(inp, "r"); char b[128]; if (!f) { perror(inp); return 1; }
    while (nin < 1024 && fscanf(f, "%d %127s", &in[nin].f, b) == 2) in[nin++].b = parse(b);
    fclose(f); }
  void *so = dlopen(v[1], RTLD_NOW); if (!so) { fprintf(stderr, "%s\n", dlerror()); return 1; }
  SYM(void(retro_environment_t), retro_set_environment)
  SYM(void(retro_video_refresh_t), retro_set_video_refresh)
  SYM(void(retro_audio_sample_t), retro_set_audio_sample)
  SYM(void(retro_audio_sample_batch_t), retro_set_audio_sample_batch)
  SYM(void(retro_input_poll_t), retro_set_input_poll)
  SYM(void(retro_input_state_t), retro_set_input_state)
  SYM(void(void), retro_init) SYM(void(void), retro_run)
  SYM(bool(const struct retro_game_info *), retro_load_game)
  SYM(void(struct retro_system_av_info *), retro_get_system_av_info)
  SYM(void *(unsigned), retro_get_memory_data)
  p_retro_set_environment(env); p_retro_set_video_refresh(video); p_retro_set_audio_sample(audio1);
  p_retro_set_audio_sample_batch(audiob); p_retro_set_input_poll(poll); p_retro_set_input_state(input);
  p_retro_init();
  struct retro_game_info g = { v[2], NULL, 0, NULL };
  if (!p_retro_load_game(&g)) { fprintf(stderr, "load failed\n"); return 1; }
  struct retro_system_av_info av; p_retro_get_system_av_info(&av);
  unsigned *picoin = dlsym(so, "PicoIn");      /* first field: option bits */
  if (wn) { wav = fopen(wn, "wb"); fseek(wav, 44, SEEK_SET); }
  /* the ROM's debug telemetry ring, if the core exports 32X memory */
  const uint8_t *(*tlm)(void) = (const uint8_t *(*)(void))dlsym(so, "ud_sdram");
  FILE *tf = trace ? fopen(trace, "w") : NULL; uint32_t lastseq = 0;
  for (frame = 1; frame <= frames; frame++) {
    while (ii < nin && in[ii].f <= frame) pad = in[ii++].b;
    want_shot = every && frame % every == 0;
    for (int i = 0; i < ns; i++) want_shot |= shots[i] == frame;
    for (int i = 0; i < npk; i++) if (pk[i].f == frame) { /* 16-bit word in the 68000's work RAM */
      uint16_t *ram = (uint16_t *)p_retro_get_memory_data(2); if (ram) ram[(pk[i].a & 0xffff) / 2] = pk[i].v; }
    if (mute && picoin) *picoin &= ~mute;
    p_retro_run();
    if (tf && tlm && tlm()) { /* telemetry block: magic, seq, 14 longs (see src/sh2/perf.h) */
      const uint16_t *m = (const uint16_t *)(tlm() + 0x3fc00); uint32_t w[16];
      for (int i = 0; i < 16; i++) w[i] = (uint32_t)m[i * 2] << 16 | m[i * 2 + 1];
      if (w[0] == 0x54454C45 && w[1] != lastseq) { lastseq = w[1];
        fprintf(tf, "%d", frame); for (int i = 1; i < 16; i++) fprintf(tf, " %u", w[i]); fputc('\n', tf); }
    }
  }
  for (int i = 0; i < npe; i++) printf("peek %x = %u\n", peek[i], ((uint16_t *)p_retro_get_memory_data(2))[(peek[i] & 0xffff) / 2]);
  { unsigned (*pf)[0x20000] = dlsym(so, "ud_prof"); FILE *f; /* cycles per SH-2 code address: "cpu addr cycles" */
    if (prof && pf && (f = fopen(prof, "w"))) { for (int c = 0; c < 2; c++) for (int i = 0; i < 0x20000; i++) if (pf[c][i]) fprintf(f, "%d %x %u\n", c, 0x6000000 + i * 2, pf[c][i]); fclose(f); } }
  if (zr) { uint8_t *pm = dlsym(so, "PicoMem"); FILE *f = fopen(zr, "wb"); if (pm && f) fwrite(pm + ZRAM_OFS, 1, 0x2000, f); if (f) fclose(f); }
  if (tf) fclose(tf);
  if (wav) { uint32_t rate = av.timing.sample_rate, t; uint16_t s; rewind(wav);
    fwrite("RIFF", 4, 1, wav); t = wavbytes + 36; fwrite(&t, 4, 1, wav); fwrite("WAVEfmt ", 8, 1, wav);
    t = 16; fwrite(&t, 4, 1, wav); s = 1; fwrite(&s, 2, 1, wav); s = 2; fwrite(&s, 2, 1, wav); fwrite(&rate, 4, 1, wav);
    t = rate * 4; fwrite(&t, 4, 1, wav); s = 4; fwrite(&s, 2, 1, wav); s = 16; fwrite(&s, 2, 1, wav);
    fwrite("data", 4, 1, wav); fwrite(&wavbytes, 4, 1, wav); fclose(wav); }
  fflush(NULL); _Exit(0);
}
