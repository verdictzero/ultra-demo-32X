#ifndef ENGINE_H
#define ENGINE_H
#include "mars.h"
#include "sprites.h"
#define COLS 160
#define VIEW_H 200
#define FOCAL 216
#define MAX_SLICES 192
#define N_SNAP 32
#define MAX_SPR 320
#define NBUCKET 256
#define EYE (1700)                     /* eye height, 1/1024 m */

/* everything a CPU needs to draw its part of a frame; written by the master */
typedef struct {
  u32 fb, fbo;                         /* back buffer, overwrite image */
  s32 camx, camy, eye;                 /* 16.16 m, 16.16 m, 1/1024 m */
  s16 fx, fy, rx, ry;                  /* 2.14 forward and right */
  s16 horizon; u16 split;              /* master draws [0,split), slave the rest */
  u16 nslices, fogk;                   /* haze per metre */
  u16 nspr; u16 vbl;
  u16 rain, snow, wind, night;
  u16 sky[VIEW_H];
} Frame;
typedef struct {
  s32 xc;                              /* 16.16 px: left edge */
  s32 top;                             /* 16.16 row of the texture top */
  u32 ppt;                             /* 16.16 pixels per texel */
  u32 tpp;                             /* 16.16 texels per pixel */
  const SprMip *mip;
  u16 haze; u8 snap, flip; s16 next;
} Spr;
typedef struct { u16 busy, terrain, sprites, spare; u32 samples, pixels; } Perf;

extern Frame frame;
extern Spr spr[MAX_SPR];
extern s16 bucket[NBUCKET];
extern volatile Perf perf[2];
extern u16 map0[128 * 128], map1[128 * 128], map2[128 * 128], map3[128 * 128];
extern u32 detail[64 * 64];
extern u32 slice_z[MAX_SLICES];        /* 8.8 m */
extern u8 snap_of_z[256];              /* by half metre */
extern HostState host;
extern ViewState view;
extern volatile u16 vblanks;

int slices_until(u32 fogk);
void render_init(void);
void render_terrain(int cpu);          /* 0 master, 1 slave */
void render_sprites(int cpu);
void render_fx(int cpu);
void world_init(void);
void world_stream(s32 x, s32 y, s16 fx, s16 fy);
s32 ground(s32 x, s32 y, u16 *mat);    /* bilinear height, 1/1024 m */
void player_init(void);
void player_update(int ticks);
void sprites_build(void);
void palette_update(void);
void palette_upload(void);
void palette_sky(void);
void pwm_init(void);
void pwm_play(int snd, int vol, int pan, int step);
void pwm_ambience(void);
extern volatile u16 snd_req[8];
u16 rnd16(void);

/* asm */
typedef struct { u32 x17, y24, dx, dy; const u16 *map; s32 K; u32 S; const u16 *lut; u32 *yb, *yend; u32 fbcol; } SliceArgs;
typedef struct { u32 x17, y24, dx, dy; const u16 *map; u32 D, dD; const u16 *lut; u32 *yb, *yend; u32 fbcol; const s32 *rows; const u32 *detail; } LerpArgs;
void slice_raw(const SliceArgs *a);
void slice_lerp(const LerpArgs *a);
void slice_wide(const LerpArgs *a);     /* same, one sample per two columns */
void sky_cols(const u32 *yb, u32 n, u32 fbcol, const u16 *sky);
void snap_cols(const u32 *yb, u32 n, u8 *out);
typedef struct { s32 x, y, dx, dy; const u16 *map; s32 K, S; s32 *out, *end; } RowArgs;
s32 height_row(const RowArgs *a);
typedef struct { u32 dst, end, u, tpp; s32 ppt, top; const u8 *span, *clip; const u16 *tex; u32 h2, last, haze; } SprArgs;
u32 spr_cols(const SprArgs *a);
u32 spr_cols_flip(const SprArgs *a);
u32 spr_cols_near(const SprArgs *a);
u32 spr_cols_near_flip(const SprArgs *a);
#endif
