/* State exchanged between the processors.  Everything is 16-bit words so it can
 * cross the 32X COMM ports and the Sega CD's Word RAM unchanged. */
#ifndef STATE_H
#define STATE_H
typedef unsigned char u8; typedef signed char s8;
typedef unsigned short u16; typedef signed short s16;
typedef unsigned long u32; typedef signed long s32;

#define ANIMALS 6
/* produced by the simulation (Sega CD 68000, or the main 68000 without a CD) */
typedef struct {
  u16 time;              /* 65536 = 24 h, 0 = midnight */
  u16 cloud, fog;        /* 0..255 */
  u16 rain, snow;        /* falling, 0..255 */
  u16 wind;              /* 0..255 */
  u16 flash;             /* lightning, 0..255 */
  u16 ground;            /* hi: snow cover, lo: wetness */
  u16 season;            /* 0..255, 128 = high summer, 200+ = autumn */
  u16 weather;           /* current Weather id | target << 8 */
  struct { u16 x, y, info; } animal[ANIMALS];   /* 1/64 m; info: frame | flip << 3 | visible << 4 */
  u16 thunder;           /* increments per thunderclap */
} SimState;

/* 68000 -> master SH-2 */
typedef struct {
  u16 pad;               /* buttons, active high, see PAD_* */
  u16 vbl;
  SimState sim;
  u16 opts;              /* OPT_* */
  u16 pad_;
} HostState;
#define HOST_WORDS (sizeof(HostState) / 2)

/* master SH-2 -> 68000 */
typedef struct {
  u16 yaw; s16 horizon;  /* view direction; screen row of the horizon */
  u16 px, py;            /* 1/64 m */
  u16 alt;               /* 1/16 m */
  u16 fps10;
  u16 load;              /* master % << 8 | slave % */
  u16 ksamp, kpix;       /* terrain samples, pixels per frame / 100 */
  u16 sprites;
  u16 frame;
  u16 info;              /* mode << 8 | ground material */
  u16 bench[6];          /* progress % (101: finished), average and worst fps x 10, K rays/s, K pixels/s, billboards/s */
} ViewState;
#define VIEW_WORDS (sizeof(ViewState) / 2)

/* main 68000 -> simulation */
typedef struct {
  u16 yaw; s16 horizon; u16 px, py;
  u16 set_weather;       /* 0 = automatic, else Weather + 1 */
  u16 set_time;          /* non-zero: jump to this time */
  u16 speed;             /* 0 stop, 1 normal, 2 fast, 3 very fast */
  u16 season;
} SimInput;

enum { W_CLEAR, W_FAIR, W_OVERCAST, W_RAIN, W_STORM, W_FOG, W_SNOW, W_COUNT };
#define PAD_UP 1
#define PAD_DOWN 2
#define PAD_LEFT 4
#define PAD_RIGHT 8
#define PAD_B 16
#define PAD_C 32
#define PAD_A 64
#define PAD_START 128
#define PAD_Z 256
#define PAD_Y 512
#define PAD_X 1024
#define PAD_MODE 2048
#define OPT_AUTO 1        /* autopilot */
#define OPT_FLY 2
#define OPT_CD 4          /* Sega CD present: it plays the ambience */
#define OPT_BENCH 8       /* deterministic benchmark fly-through */
#endif
