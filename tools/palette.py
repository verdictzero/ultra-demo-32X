"""The 32 base colours, under neutral midday light, linear-ish 0..1 RGB.

Every 32X pixel is  level(3 bits) : base(5 bits)  - the level is distance haze.
The SH-2 re-lights all of them for time of day, weather and season, so the
frame buffer never has to change for a sunset.
Index 0 is transparent in textures and doubles as the dark foliage outline.
"""
def _h(s): return tuple(int(s[i:i + 2], 16) / 255 for i in (0, 2, 4))
BASE = [_h(c) for c in (
    "1c2a18",                                                    # 0  outline
    "24401c", "31541f", "426a27", "557f2f", "6b953a", "86ab4c",  # 1  grass
    "5f7a2c", "7f9438", "a0ab4a", "c2c468",                      # 7  meadow
    "2e2217", "4a3725", "6b5136", "8f7350",                      # 11 earth / bark
    "3d3f40", "5f6160", "868883", "b4b5ab",                      # 15 rock
    "1d4458", "2c6076", "5f98a6",                                # 19 water
    "14301a", "1f4622", "2f5f2b", "457a36", "659646",            # 22 foliage
    "7c9a3c", "b0bc58",                                          # 27 light foliage
    "c8486a", "f0c83c", "ece8f4",                                # 29 flowers
)]
