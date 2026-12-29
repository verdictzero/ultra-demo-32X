/* Cartridge layout; keep in step with tools/mkrom.py which reads this file */
#ifndef ROMLAYOUT_H
#define ROMLAYOUT_H
#define ROMOFF_M68K    0x000800
#define ROMOFF_SH2     0x060000
#define ROMOFF_WORLD0  0x080000
#define ROMOFF_WORLD1  0x280000
#define ROMOFF_WORLD2  0x300000
#define ROMOFF_OBJIDX  0x320000
#define ROMOFF_OBJECTS 0x324100
#define ROMOFF_SPR_ROM 0x340000
#define ROMOFF_SPR_RAM 0x368000
#define ROMOFF_DETAIL  0x378000
#define ROMOFF_PATH    0x37C000
#define ROMOFF_PWM     0x37E000
#define ROMOFF_WORLD3  0x398000
#endif
