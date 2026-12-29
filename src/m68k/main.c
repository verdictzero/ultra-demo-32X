/* ULTRA DEMO 32X - main 68000: input, Mega Drive VDP, HUD, and the glue between
 * the SH-2s, the Z80 and the Sega CD. */
#include "../shared/sim.h"
#include "../shared/sky.h"
#include "../shared/cdshare.h"
#include "md_gen.h"
#define V8(a) (*(volatile u8 *)(a))
#define V16(a) (*(volatile u16 *)(a))
#define V32(a) (*(volatile u32 *)(a))
#define VDATA V16(0xC00000)
#define VCTRL V16(0xC00004)
#define VCTRL32 V32(0xC00004)
#define COMM(n) V16(0xA15120 + 2 * (n))
#define VRAM(a) (0x40000000UL | ((u32)((a) & 0x3fff) << 16) | ((a) >> 14))
#define CLOUD_TILE 336
#define A_PLANE 0xC000
#define B_PLANE 0xE000
#define WINDOW 0xF000
#define SPRITES 0xF000
#define HSCROLL 0xF400
#define WR 0x600000
extern const u8 a_tiles[], a_clouds_fb[], a_cloud_a[], a_cloud_b[], a_pcm[], a_sub[], a_sub_end[], a_z80[], a_z80_end[], a_clouds_fb_end[], a_cloud_a_end[], a_cloud_b_end[];
extern const short mtn_map[];

static volatile u16 vcount, vdone; static u16 cd, pad, padnew;
static u16 hud[3][64], satbuf[16 * 4], cram[64], hs[2], vs[2];
static HostState host; static ViewState view; static SimInput in; static Sim localsim; static SimState sim; static SkyKey sky;
static u16 img_yaw, img_image; static s16 img_hor = 96; static u16 subload, load68;
static u16 clouds_ok;

static void vreg(u16 r, u16 v) { VCTRL = 0x8000 | r << 8 | v; }
static void dma(u32 src, u32 dst_cmd, u16 words) {
  static volatile u16 trig;
  vreg(19, words & 255); vreg(20, words >> 8);
  src >>= 1; vreg(21, src & 255); vreg(22, (src >> 8) & 255); vreg(23, (src >> 16) & 127);
  VCTRL = dst_cmd >> 16; trig = (dst_cmd & 0xffff) | 0x80; VCTRL = trig;       /* last write from RAM */
}
static void cp16(volatile u16 *d, const volatile u16 *s, u16 n) { while (n--) *d++ = *s++; }

void vint(void) {
  (void)VCTRL;
  if (cd && (V8(0xA12003) & 1)) {                          /* the Sega CD handed Word RAM over */
    CdShare *sh = (CdShare *)(WR + WR_SHARE); u16 part = sh->part, image = sh->image;
    if (sh->ready) {
      u32 src = WR + (image ? WR_IMG1 : WR_IMG0) + (u32)part * (IMG_BYTES / CLOUD_PARTS);
      u16 dst = (CLOUD_TILE + (image ? CLOUD_W * CLOUD_H : 0) + part * (CLOUD_W * CLOUD_H / CLOUD_PARTS)) * 32;
      dma(src + 2, VRAM(dst), IMG_BYTES / CLOUD_PARTS / 2);  /* Word RAM DMA lags one word... */
      VCTRL32 = VRAM(dst); VDATA = V16(src);                 /* ...so patch the first by hand */
      if (part == CLOUD_PARTS - 1) { img_image = image; img_yaw = sh->yaw; img_hor = sh->horizon; clouds_ok = 1; }
    }
    cp16((u16 *)&sim, (u16 *)&sh->sim, sizeof sim / 2); subload = sh->load;
    cp16((u16 *)&sh->in, (u16 *)&in, sizeof in / 2);
    V8(0xA12003) = 2;                                        /* back to the sub CPU */
  }
  dma((u32)satbuf & 0xffffff, VRAM(SPRITES), 64);
  dma((u32)cram & 0xffffff, 0xC0000000, 64);
  dma((u32)hud & 0xffffff, VRAM(WINDOW + 25 * 128), 3 * 64);
  VCTRL32 = VRAM(HSCROLL); VDATA = hs[0]; VDATA = hs[1];
  VCTRL32 = 0x40000010; VDATA = vs[0]; VDATA = vs[1];
  if (cd) V8(0xA12000) = 1;                                  /* level 2 interrupt: the sub CPU's clock tick */
  vcount++; vdone = 1;
}

static u8 TH(u8 v) { V8(0xA10003) = v; __asm__ volatile("nop; nop; nop; nop"); return V8(0xA10003); }
static u16 read_pad(void) {
  u8 a, b, x; u16 r;
  a = TH(0x40); b = TH(0); r = (a & 0x3f) | (b & 0x30) << 2;
  if ((b & 0x0c) == 0) {
    TH(0x40); TH(0); TH(0x40); x = TH(0);                    /* third low: all direction bits 0 on a 6-button pad */
    if ((x & 15) == 0) { x = TH(0x40); r |= (u16)(x & 15) << 8; TH(0); } else r |= 0xf00;
    TH(0x40);
  } else return 0;                                           /* nothing plugged in */
  return ~r & 0xfff;
}

/* ---- video set-up ------------------------------------------------------- */
static const u8 vinit[19] = { 0x04, 0x14, A_PLANE >> 10, WINDOW >> 10, B_PLANE >> 13, SPRITES >> 9, 0, 0, 0, 0, 255, 0, 0x81, HSCROLL >> 10, 0, 2, 0x11, 0, 0x99 };
static void vload(u16 addr, const u8 *s, u32 bytes) { const u16 *p = (const u16 *)s; VCTRL32 = VRAM(addr); for (bytes >>= 1; bytes; bytes--) VDATA = *p++; }
static void stars(int on) {                                  /* rows 0..17 of plane B */
  u16 r, c, s = 0x1234;
  for (r = 0; r < 18; r++) { VCTRL32 = VRAM(B_PLANE + r * 128); for (c = 0; c < 64; c++) { s ^= s << 7; s ^= s >> 9; s ^= s << 8; VDATA = on && (s & 3) == 0 ? (T_STAR + ((s >> 4) % 6)) | (s & 0x1800) : 0; } }
}
static void video_init(void) {
  int i, r, c;
  for (i = 0; i < 19; i++) vreg(i, vinit[i]);
  VCTRL32 = VRAM(0); for (i = 0; i < 0x4000; i++) V32(0xC00000) = 0;
  VCTRL32 = 0x40000010; for (i = 0; i < 40; i++) VDATA = 0;
  vload(0, a_tiles, T_COUNT * 32);
  if (cd) {
    int im;
    for (im = 0; im < 2; im++) for (r = 0; r < CLOUD_H; r++) { VCTRL32 = VRAM(A_PLANE + (im * 32 + r) * 128); for (c = 0; c < CLOUD_W; c++) VDATA = 0xA000 | (CLOUD_TILE + im * CLOUD_W * CLOUD_H + c * CLOUD_H + r); }
  } else {
    vload(CLOUD_TILE * 32, a_clouds_fb, a_clouds_fb_end - a_clouds_fb);
    for (r = 0; r < 15; r++) { VCTRL32 = VRAM(A_PLANE + r * 128); for (c = 0; c < 64; c++) VDATA = 0xA000 | (CLOUD_TILE + r * 64 + c); }
  }
  for (r = 0; r < MTN_H; r++) { VCTRL32 = VRAM(B_PLANE + (19 + r) * 128); for (c = 0; c < MTN_W; c++) { int t = mtn_map[r * MTN_W + c]; VDATA = t < 0 ? 0 : 0x4000 | (T_MTN + t); } }
}

/* ---- Sega CD, driven from the cartridge ("Mode 1") ---------------------------- */
static void prg_copy(u8 bank, const u8 *s, u32 n) {
  const u32 *p = (const u32 *)s; volatile u32 *d = (volatile u32 *)0x420000;
  V8(0xA12003) = bank << 6 | 2; for (n = (n + 3) >> 2; n; n--) *d++ = *p++;
}
static int cd_init(void) {
  u32 t;
  t = V32(0x400100);                                         /* "SEGA" where the CD boot ROM appears in Mode 1 */
  if (t != 0x53454741 && t != 0x45534147) return 0;          /* (PicoDrive's stand-in ROM is byte-swapped) */
  V16(0xA12002) = 0xFF00; V8(0xA12001) = 3; V8(0xA12001) = 2; V8(0xA12001) = 0;   /* gate array reset */
  for (t = 0; !(V8(0xA12001) & 2); t++) { V8(0xA12001) = 2; if (t > 100000) return 0; }
  V8(0xA12002) = 0;                                          /* no write protection */
  /* The sub CPU runs our own code from its vectors up: the CD BIOS is not used. */
  prg_copy(0, a_sub, a_sub_end - a_sub);
  prg_copy(1, a_pcm, 65536);
  prg_copy(2, a_cloud_a, a_cloud_a_end - a_cloud_a); prg_copy(3, a_cloud_b, a_cloud_b_end - a_cloud_b);
  V8(0xA12003) = 2; V8(0xA1200E) = 0;
  V8(0xA12001) = 1;                                          /* release bus and reset */
  for (t = 0; V8(0xA1200F) != 'R'; t++) if (t > 800000) { V8(0xA12001) = 2; return 0; }
  return 1;
}

/* ---- Z80 ------------------------------------------------------------------------ */
#define ZMAIL 0xA01FF0
static void z80_bus(int take) { V16(0xA11100) = take ? 0x100 : 0; if (take) while (V16(0xA11100) & 0x100) ; }
static void z80_init(void) {
  const u8 *s = a_z80; volatile u8 *d = (volatile u8 *)0xA00000; int i;
  V16(0xA11200) = 0x100; z80_bus(1);
  for (i = 0; i < 0x2000; i++) d[i] = s < a_z80_end ? *s++ : 0;
  V16(0xA11200) = 0; for (i = 0; i < 40; i++) __asm__ volatile("nop"); z80_bus(0); V16(0xA11200) = 0x100;
}
static void z80_music(u8 song, u8 att) { z80_bus(1); V8(ZMAIL) = song; V8(ZMAIL + 1) = att; z80_bus(0); }

/* ---- master SH-2 mailbox ------------------------------------------------------------ */
static void sh2_exchange(void) {
  static u8 seq; u16 i, *s = (u16 *)&host, *d = (u16 *)&view; const u16 n = (HOST_WORDS + 2) / 3;
  seq = (seq + 1) & 0x7f; if (!seq) seq = 1;
  for (i = 0; i < n; i++) {
    u16 c = 0x8000 | seq << 8 | i, t = 0;
    COMM(2) = *s++; COMM(3) = *s++; COMM(4) = *s++; COMM(0) = c;
    V8(0xA15103) = 1;                                        /* command interrupt, master */
    while (COMM(1) != c) if (++t == 60000) return;
    if (i * 3 < VIEW_WORDS) { *d++ = COMM(5); *d++ = COMM(6); *d++ = COMM(7); }
  }
}

/* ---- HUD ------------------------------------------------------------------------------- */
static void text(u16 r, u16 c, const char *s) { u16 *d = &hud[r][c]; while (*s) *d++ = 0x8000 | (T_FONT + *s++ - 32); }
static void num(u16 r, u16 c, u16 v, u16 digits, char pad0) {
  int i; for (i = digits - 1; i >= 0; i--) { hud[r][c + i] = 0x8000 | (T_FONT + (v || i == digits - 1 ? '0' + v % 10 : pad0) - 32); v /= 10; }
}
static void bar(u16 r, u16 c, const char *name, u16 pct) {
  int i, px; text(r, c, name); c += 4; if (pct > 100) pct = 100; px = pct * 40 / 100;
  for (i = 0; i < 5; i++, px -= 8) hud[r][c + i] = 0x8000 | (T_BAR + (pct > 85 ? 9 : 0) + (px <= 0 ? 0 : px > 8 ? 8 : px));
}
static const char *const wname[W_COUNT] = { "CLEAR   ", "FAIR    ", "OVERCAST", "RAIN    ", "STORM   ", "FOG     ", "SNOW    " };
static const char *const sname[4] = { "PAUSED", "NORMAL", "FAST  ", "ULTRA " };
static u16 page = 1, menu, sel, mode = 1 /* 0 walk 1 tour 2 fly */, idle, season = 0, wsel, bench;
static const u8 season_v[4] = { 128, 170, 215, 60 }; static const char *const season_n[4] = { "SUMMER", "LATE  ", "AUTUMN", "SPRING" };
static const char *const mode_n[4] = { "WALK ", "TOUR ", "FLY  ", "GLIDE" };
static void clear(u16 r) { u16 i; for (i = 0; i < 64; i++) hud[r][i] = 0x8000 | T_FONT; }
static void hud_draw(void) {
  static u16 drawn = 99; u16 tm = ((u32)sim.time * 1440) >> 16, tip = mode == 1 && page == 1 && !bench && (vcount & 511) < 256, st = menu ? 10 : bench && view.bench[0] > 100 ? 12 : vcount < 420 ? 11 : page * 2 + tip;
  if (st != drawn) { clear(0); clear(1); clear(2); drawn = st; }
  if (menu) {
    static const u8 pos[6][2] = { {0, 1}, {0, 21}, {1, 1}, {1, 21}, {2, 1}, {2, 21} }; int i;
    for (i = 0; i < 6; i++) text(pos[i][0], pos[i][1] - 1, i == sel ? ">" : " ");
    text(0, 1, "HOUR"); num(0, 9, tm / 60, 2, '0'); text(0, 11, ":"); num(0, 12, tm % 60, 2, '0');
    text(0, 21, "SKY"); text(0, 28, wsel ? wname[wsel - 1] : "AUTO    ");
    text(1, 1, "CLOCK"); text(1, 9, sname[in.speed]); text(1, 21, "SEASON"); text(1, 28, season_n[season]);
    text(2, 1, "MODE"); text(2, 9, mode_n[mode]); text(2, 21, "BENCH"); text(2, 28, bench ? "RUNNING" : "OFF    ");
    return;
  }
  if (st == 11) {
    text(0, 13, "ULTRA DEMO 32X"); text(1, 3, cd ? "2XSH-2  2X68000  Z80  ASIC  VDPS" : "2XSH-2   68000   Z80   VDP  32XVDP");
    text(2, 3, cd ? "SEGA CD FOUND - TOWER OF POWER ON" : "NO SEGA CD - RUNNING ON 32X ALONE"); return;
  }
  if (st == 12) {
    text(0, 1, "BENCHMARK"); num(0, 12, view.bench[1] / 10, 2, ' '); text(0, 14, "."); num(0, 15, view.bench[1] % 10, 1, '0'); text(0, 17, "FPS AVG");
    num(0, 26, view.bench[2] / 10, 2, ' '); text(0, 28, "."); num(0, 29, view.bench[2] % 10, 1, '0'); text(0, 31, "WORST");
    num(1, 1, view.bench[3], 4, ' '); text(1, 6, "K RAYS/S"); num(1, 17, view.bench[4], 4, ' '); text(1, 22, "K PIXELS/S");
    num(2, 1, view.bench[5], 4, ' '); text(2, 6, "BILLBOARDS/S"); text(2, 22, "START: MENU"); return;
  }
  if (!page) return;
  if (bench) { text(0, 1, "BENCH"); num(0, 8, view.bench[0], 2, ' '); text(0, 10, "%"); } else
  num(0, 1, tm / 60, 2, '0'); if (!bench) { text(0, 3, ":"); num(0, 4, tm % 60, 2, '0'); text(0, 7, sim.weather < W_COUNT ? wname[sim.weather] : ""); }
  { static const char ring[33] = "N...ne..E...se..S...sw..W...nw.."; char b[14]; u16 a = view.yaw + 1024, i, h = a >> 11;
    for (i = 0; i < 13; i++) { char k = ring[(h + i - 6) & 31]; b[i] = k >= 'a' ? k - 32 : k; } b[13] = 0; text(0, 17, b); }
  num(0, 32, view.fps10 / 10, 2, ' '); text(0, 34, "."); num(0, 35, view.fps10 % 10, 1, '0'); text(0, 36, "FPS");
  bar(1, 1, "SHM", view.load >> 8); bar(1, 11, "SHS", view.load & 255); bar(1, 21, "68K", load68); bar(1, 31, cd ? "MCD" : "---", cd ? subload : 0);
  if (tip) text(2, 1, "D-PAD: TAKE CONTROL    START: MENU");
  else {
    num(2, 1, view.ksamp / 10, 3, ' '); text(2, 4, "K RAYS"); num(2, 11, view.kpix / 10, 3, ' '); text(2, 14, "K PIX"); num(2, 20, view.sprites, 3, ' '); text(2, 24, "SPR");
    num(2, 29, view.px >> 6, 4, '0'); text(2, 33, ","); num(2, 34, view.py >> 6, 4, '0');
  }
}
static void input(void) {
  static u16 rep; u16 d = 0;
  if (padnew & PAD_START) { if (bench && view.bench[0] > 100) bench = 0; menu ^= 1; padnew &= ~PAD_START; if (!menu) page = 1; }
  if (padnew & PAD_MODE) page = (page + 1) % 3;
  if (menu) {
    if (padnew & PAD_UP) sel = (sel + 4) % 6; if (padnew & PAD_DOWN) sel = (sel + 2) % 6;
    if (padnew & (PAD_A | PAD_B)) sel = (sel + 1) % 6;
    if (pad & (PAD_LEFT | PAD_RIGHT)) { if (++rep == 1 || (rep > 18 && (rep & 3) == 0)) d = pad & PAD_LEFT ? -1 : 1; } else rep = 0;
    if (d) switch (sel) {
      case 0: in.set_time = sim.time + (s16)d * 682; if (!in.set_time) in.set_time = 1; break;
      case 1: if (rep == 1) wsel = (wsel + W_COUNT + 1 + (s16)d) % (W_COUNT + 1); break;
      case 2: if (rep == 1) in.speed = (in.speed + d) & 3; break;
      case 3: if (rep == 1) season = (season + d) & 3; break;
      case 4: if (rep == 1) mode = (mode + d) & 3, idle = 0; break;
      case 5: if (rep == 1) bench ^= 1; break;
    }
    idle = 0; host.pad = 0; return;
  }
  if (pad) { idle = 0; if (mode & 1 && pad & 15) mode &= ~1; }     /* touch the d-pad and it is yours */
  else if (mode == 0 && ++idle > 60 * 45) mode = 1;
  host.pad = pad;
}

/* ---- sky on the Mega Drive layers ---------------------------------------------------------- */
static u16 col9(u16 r, u16 g, u16 b) { r = r > 239 ? 239 : r; g = g > 239 ? 239 : g; b = b > 239 ? 239 : b; return ((b + 8) >> 5) << 9 | ((g + 8) >> 5) << 5 | ((r + 8) >> 5) << 1; }
static u16 mixc(const u8 *a, const u8 *b, s16 k) { return col9(a[0] + (((b[0] - a[0]) * k) >> 8), a[1] + (((b[1] - a[1]) * k) >> 8), a[2] + (((b[2] - a[2]) * k) >> 8)); }
static void sky_palette(void) {
  static const u16 hudpal[8] = { 0x000, 0x200, 0xEEE, 0x422, 0x6C4, 0x48E, 0x622, 0xEFE & 0xEEE }; static u8 star_state = 9; static u16 slot;
  s16 veil = sim.fog * 7 >> 1; static const u8 white[3] = { 255, 255, 255 }, sunc[3] = { 255, 244, 190 }, moonc[3] = { 226, 230, 240 }; int i; u8 mid[3];
  if (veil > 256) veil = 256;
  for (i = 0; i < 8; i++) cram[i] = hudpal[i];
  switch (slot++ & 3) {
  case 0: sky_eval(&sim, &sky); break;
  case 1:                                                    /* clouds: thin edges glow, thick cores darken */
    for (i = 0; i < 3; i++) {                                 /* fog veils the clouds too */
      mid[i] = (sky.zen[i] + sky.hor[i]) >> 1; sky.lit[i] += ((mid[i] - sky.lit[i]) * (veil >> 3)) >> 8; sky.shade[i] += ((mid[i] - sky.shade[i]) * (veil >> 3)) >> 8;
    }
    for (i = 1; i < 16; i++) { static const u8 thin[4] = { 0, 60, 130, 200 }; cram[16 + i] = i < 4 ? mixc(mid, sky.lit, thin[i]) : mixc(sky.lit, sky.shade, (i - 4) * 23); }
    break;
  case 2:                                                    /* distant mountains sink into the haze */
    { u8 rockl[3], rockd[3], snow[3]; for (i = 0; i < 3; i++) { static const u8 rl[3] = { 116, 122, 128 }, rd[3] = { 66, 78, 92 }; rockl[i] = (rl[i] * sky.light[i]) >> 8; rockd[i] = (rd[i] * sky.light[i]) >> 8; snow[i] = (236 * sky.light[i]) >> 8; }
#define FAR(k) ((k) + (((256 - (k)) * veil) >> 8))
      cram[32 + 1] = mixc(rockd, sky.hor, FAR(150)); cram[32 + 2] = mixc(rockl, sky.hor, FAR(172)); cram[32 + 3] = mixc(rockd, sky.hor, FAR(176)); cram[32 + 4] = mixc(rockd, sky.hor, FAR(200)); cram[32 + 5] = mixc(snow, sky.hor, FAR(120)); }
    break;
  case 3:
    for (i = 0; i < 3; i++) mid[i] = (sky.zen[i] * 3 + sky.hor[i]) >> 2;
    for (i = 0; i < 4; i++) cram[12 + i] = mixc(mid, white, (sky.stars * (100 + i * 50 + ((vcount >> 3) + i * 5) % 7 * 6)) >> 8 > 256 ? 256 : (sky.stars * (100 + i * 50)) >> 8);
    for (i = 1; i < 7; i++) cram[48 + i] = mixc(sky.hor, sunc, 60 + i * 30); cram[48 + 7] = mixc(sky.hor, sunc, 235); cram[48 + 8] = 0xEEE;
    cram[48 + 10] = mixc(mid, moonc, 150); cram[48 + 11] = mixc(mid, moonc, 196); cram[48 + 12] = mixc(mid, moonc, 256); cram[48 + 13] = 0xEEE; cram[48 + 14] = mixc(sky.zen, sky.shade, 0) & 0x444;
    if (star_state != (sky.stars > 36)) { star_state = sky.stars > 36; stars(star_state); }
    break;
  }
}
static void spr(u16 *n, s16 x, s16 y, u16 size, u16 tile) {
  u16 *s = satbuf + *n * 4; if (x < -31 || x > 319 || y < -31 || y > 199) return;
  s[0] = y + 128; s[1] = size << 8; s[2] = tile; s[3] = x + 128; if (*n) satbuf[(*n - 1) * 4 + 1] |= *n; ++*n;
}
static int project(u16 az, s16 el14, s16 *x, s16 *y) {        /* el14 = tan(elevation) in 2.14 */
  s16 d = az - view.yaw; s32 c, t; if (d > 11000 || d < -11000) return 0;
  c = COS(d); if (c < 3000) return 0;
  t = ((s32)SIN(d) * 216) / c; *x = 160 + t; *y = view.horizon - ((s32)el14 * 216) / c; return 1;
}
static void sky_objects(void) {
  u16 n = 0, i, t = sim.time; s16 x, y, up = -(COS(t) - (COS(t) >> 3)); static u16 fl; 
  satbuf[1] = 0; satbuf[0] = 0;
  if (sim.cloud < 236 && up > -2200 && project(t, up, &x, &y)) for (i = 0; i < 4; i++) spr(&n, x - 24 + (i & 1) * 24, y - 24 + (i >> 1) * 24, 0x0A, 0x6000 | (T_SUN + i * 9));
  if (sky.stars > 60 && up < 2600 && project(t + 32768, -up, &x, &y)) spr(&n, x - 16, y - 16, 0x0F, 0x6000 | T_MOON);
  if (sky.light[1] > 130 && sim.rain < 40 && sim.snow < 40) for (i = 0; i < 5; i++) {   /* a small flock */
    u16 a = 0x3000 + vcount * 12 + i * 330; s16 el = 3800 + (SIN(vcount * 40 + i * 9000) >> 5) + (i & 1 ? i * 160 : i * -120); fl = ((vcount >> 3) + i) & 7;
    if (project(a, el, &x, &y)) spr(&n, x, y, 0, 0x6000 | (T_BIRD + (fl < 4 ? fl : 1)));
  }
  if (cd) { hs[0] = clouds_ok ? ((s32)(s16)(img_yaw - view.yaw) * 1357) >> 16 : 330; vs[0] = (img_image ? 256 : 0) + img_hor - view.horizon; }
  else { hs[0] = -(s16)(((u32)view.yaw * 1536) >> 16) + (vcount >> 4); vs[0] = 96 - view.horizon; if (sim.cloud < 40) hs[0] = hs[0]; }
  hs[1] = -(s16)(((u32)view.yaw * 1536) >> 16); vs[1] = 178 - view.horizon;
  if (sim.fog >= 74) vs[1] = -32;                             /* faded into the haze completely: park them under the terrain (rows 33-59 hold other tables) */
}

int main(void) {
  u16 lastpad = 0, idle_max = 1, i; 
  V8(0xC00011) = 0x9F; V8(0xC00011) = 0xBF; V8(0xC00011) = 0xDF; V8(0xC00011) = 0xFF;
  V8(0xA10009) = 0x40; V8(0xA10003) = 0x40;
  vreg(1, 0x04);
  cd = cd_init();
  video_init(); z80_init();
  in.speed = 1; in.season = 128; sim_init(&localsim, 0x7A31); in.yaw = 0x1800; in.horizon = 96; sim_step(&localsim, &in); sim = localsim.s;
  while (V32(0xA15120) != 0x4D5F4F4B) ;                       /* M_OK */
  while (V32(0xA15124) != 0x535F4F4B) ;                       /* S_OK */
  V32(0xA15120) = 0;                                          /* SH-2s, go */
  for (i = 0; i < 4; i++) sky_palette();
  vreg(1, 0x74); __asm__ volatile("move.w #0x2300,%sr");
  for (;;) {
    u16 spin = 0, p;
    while (!vdone) spin++;
    vdone = 0;
    if (spin > idle_max) idle_max = spin; load68 = (load68 * 7 + 100 - (u32)spin * 100 / idle_max) >> 3;
    p = read_pad(); padnew = p & ~lastpad; lastpad = pad = p;
    input();
    in.yaw = view.yaw; in.horizon = view.horizon; in.px = view.px; in.py = view.py; in.season = season_v[season]; in.set_weather = wsel;
    if (bench) { in.set_time = 0x6800; in.set_weather = W_FAIR + 1; }
    if (!cd) { sim_step(&localsim, &in); sim = localsim.s; in.set_time = 0; }
    else { static u16 hold; if (in.set_time) { if (++hold > 3) in.set_time = 0, hold = 0; } }
    host.sim = sim; host.vbl = vcount | 1; host.opts = (mode & 1 ? OPT_AUTO : 0) | (mode & 2 ? OPT_FLY : 0) | (cd ? OPT_CD : 0) | (bench ? OPT_BENCH : 0);
    sh2_exchange();
    sky_palette(); sky_objects(); hud_draw();
    if ((vcount & 15) == 0) z80_music(sim.time > 0x3A00 && sim.time < 0xCE00 ? 1 : 2, sim.rain >> 5);
  }
}
