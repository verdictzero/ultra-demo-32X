#ifndef SIM_H
#define SIM_H
#include "state.h"
typedef struct {
  SimState s;
  u32 clock; u16 seed;
  s16 cur[7];            /* cloud fog rain snow wind cover wet, 8.7 fixed */
  u16 w, hold, flash_t, tick;
  struct { u16 dir, state, t; } an[ANIMALS];
  u16 started;
} Sim;
void sim_init(Sim *z, u16 seed);
void sim_step(Sim *z, const SimInput *in);     /* one 60 Hz tick */
extern const s16 sintab[256];
#define SIN(a) sintab[((u16)(a)) >> 8]
#define COS(a) sintab[((u16)((a) + 16384)) >> 8]
#endif
