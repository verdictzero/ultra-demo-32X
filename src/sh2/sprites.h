#ifndef SPRITES_H
#define SPRITES_H
#include "../shared/state.h"
#include "../shared/romlayout.h"
#include "sprites_ids.h"
typedef struct { const u8 *span; const u16 *tex; u16 cols, h; } SprMip;
typedef struct { s32 w, h; SprMip mip[4]; } SprDef;       /* world size, 1/1024 m */
extern u8 spr_ram[SPR_RAM_SIZE];
#define SPR_RAM spr_ram
#define SPR_ROM ((const u8 *)(0x02000000 + ROMOFF_SPR_ROM))
extern const SprDef spr_defs[SPR_COUNT];
#endif
