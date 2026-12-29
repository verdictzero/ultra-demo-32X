/* Block at the top of the Sega CD's 2 Mbit Word RAM, handed back and forth
 * between the two 68000s every vertical blank. */
#ifndef CDSHARE_H
#define CDSHARE_H
#include "state.h"
#define CLOUD_W 40            /* cells */
#define CLOUD_H 15
#define CLOUD_PARTS 3         /* uploaded, and rendered, in thirds */
#define IMG_BYTES (CLOUD_W * CLOUD_H * 32)
#define WR_IMG0 0x10000
#define WR_IMG1 0x18000
#define WR_SHARE 0x3FE00
#define PRG_PCM 0x20000
#define PRG_CLOUD_A 0x40000
#define PRG_CLOUD_B 0x60000
typedef struct {
  /* sub -> main */
  u16 ready, part, image;     /* upload third `part` of finished picture `image` */
  u16 yaw; s16 horizon;       /* the view that picture was drawn for */
  u16 load;                   /* sub CPU busy % */
  SimState sim;
  /* main -> sub */
  SimInput in;
  u16 opts;
  u16 prof[4];
} CdShare;
#endif
