/* Sky and light colours over the day, bent by the weather.  Shared so that the
 * 32X palette and the Mega Drive palette always agree. */
#include "sky.h"
static const struct { u8 t; SkyKey k; } keys[] = {
  {   0, { {  7,  9, 30}, { 18, 26, 56}, { 70, 86,140}, { 44, 50, 80}, { 14, 17, 36}, 255 } },
  {  43, { {  7,  9, 30}, { 18, 26, 58}, { 70, 86,140}, { 44, 50, 80}, { 14, 17, 36}, 255 } },
  {  55, { { 18, 24, 66}, {104, 66, 90}, { 80, 78,118}, {120, 86,100}, { 38, 36, 64}, 130 } },
  {  64, { { 46, 70,134}, {250,152, 92}, {184,142,124}, {255,182,134}, {116, 88,112},  20 } },
  {  75, { { 72,122,198}, {252,214,162}, {238,212,174}, {255,238,208}, {156,154,174},   0 } },
  {  96, { { 58,124,216}, {180,214,238}, {252,248,234}, {255,255,250}, {168,182,204},   0 } },
  { 128, { { 44,110,216}, {164,206,242}, {255,255,250}, {255,255,255}, {174,190,212},   0 } },
  { 171, { { 56,118,210}, {198,214,224}, {254,242,216}, {255,250,236}, {164,174,192},   0 } },
  { 188, { { 70,104,182}, {253,198,122}, {250,200,144}, {255,216,162}, {152,128,142},   0 } },
  { 196, { { 54, 58,132}, {250,120, 64}, {206,126,100}, {255,146,100}, {114, 74,102},  10 } },
  { 205, { { 28, 32, 86}, {136, 70, 94}, {108, 88,126}, {144, 88,112}, { 52, 42, 76}, 110 } },
  { 217, { {  9, 12, 38}, { 28, 30, 68}, { 74, 88,140}, { 48, 52, 82}, { 17, 19, 40}, 235 } },
  { 255, { {  7,  9, 30}, { 18, 26, 56}, { 70, 86,140}, { 44, 50, 80}, { 14, 17, 36}, 255 } },
};
static u8 mix(int a, int b, int k) { return a + (((b - a) * k) >> 8); }
void sky_eval(const SimState *s, SkyKey *o) {
  int i = 0, j, k, t = s->time >> 8, span;
  const u8 *a, *b; u8 *d = (u8 *)o;
  int over, fog = s->fog, lum;
  while (keys[i + 1].t < t) i++;
  a = (const u8 *)&keys[i].k; b = (const u8 *)&keys[i + 1].k;
  span = keys[i + 1].t - keys[i].t;
  k = (((u16)(s->time - (keys[i].t << 8)) >> 2) * 4) / span; if (k > 256) k = 256;
  for (j = 0; j < (int)sizeof(SkyKey); j++) d[j] = mix(a[j], b[j], k);
  /* overcast: grey out the sky, dim and flatten the light */
  over = (s->cloud - 120) * 2; if (over < 0) over = 0; if (over > 256) over = 256;
  lum = (o->hor[0] + 2 * o->hor[1] + o->hor[2]) >> 2;
  { int g = lum * (300 - (over >> 1)) >> 8; if (g > 210) g = 210;
    static const s8 tint[3] = { -5, 0, 9 };
    for (j = 0; j < 3; j++) {
      int c = g + ((tint[j] * g) >> 7), z = mix(o->zen[j], (c * 190) >> 8, (over * 225) >> 8), h;
      h = mix(o->hor[j], c, (over * 225) >> 8);
      o->zen[j] = mix(z, h, (fog * 230) >> 8); o->hor[j] = h;
      { int l = (o->light[0] + 2 * o->light[1] + o->light[2]) >> 2;
        o->light[j] = mix(o->light[j], (l * 184) >> 8, (over * 200) >> 8); }
      o->lit[j] = mix(o->lit[j], c, (over * 170) >> 8); o->shade[j] = mix(o->shade[j], (c * 150) >> 8, (over * 200) >> 8);
    } }
  o->stars = (o->stars * (256 - over)) >> 8;
  if (s->flash) for (j = 0; j < 15; j++) d[j] = mix(d[j], 255, (s->flash * 200) >> 8);
}
