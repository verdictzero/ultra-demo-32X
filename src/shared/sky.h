#ifndef SKY_H
#define SKY_H
#include "state.h"
typedef struct { u8 zen[3], hor[3], light[3], lit[3], shade[3], stars; } SkyKey;   /* 0..255 */
void sky_eval(const SimState *s, SkyKey *out);
#endif
