# ULTRA DEMO 32X

An open-world forest for the **Sega 32X**, with a full day/night cycle and seven kinds of
weather. It is a real 4 MB cartridge ROM. Plug the same ROM into a "Tower of Power"
(Mega Drive + 32X + Sega CD) and the Sega CD's processors join in.

![Meadow, sunset, moonrise, storm, autumn, snow, flight, forest and the benchmark](docs/gallery.png)

> **Not tested on real hardware.** Everything here was developed and measured in the
> [PicoDrive](https://github.com/irixxxx/picodrive) emulator. See [Caveats](#caveats).

## Running it

The ROM is already built, in `rom/`. In RetroArch, use the PicoDrive core:

| Load this | You get |
|---|---|
| `rom/ultra-demo-32x.cue` | **Tower of Power**: 32X + Sega CD. Keep the `.cue`, `.bin` and `.32x` together. No BIOS file needed. |
| `rom/ultra-demo-32x.32x` | 32X alone |

The boot banner and the `MCD` meter tell you which one you are in.

| Button | On foot | Flying (menu: MODE) |
|---|---|---|
| D-pad | walk and turn; the first press takes over from the tour | fly and turn |
| A | run (hold) | descend |
| B | jump | climb |
| C + D-pad | look up and down, step sideways | same |
| X, Z | step sideways | same |
| START | menu: hour, sky, clock speed, season, mode, benchmark | same |
| MODE | show or hide the HUD | same |

X, Z and MODE need a 6-button pad.
Left alone, it tours a trail by itself.

## What every processor does

| Processor | Clock | Job |
|---|---|---|
| Master SH-2 | 23 MHz | player, map streaming, billboard list, palette; draws its share of the screen |
| Slave SH-2 | 23 MHz | draws the rest of the screen; mixes the PWM sound |
| 32X VDP | | 256-colour frame buffer, over the Mega Drive picture |
| 68000 | 7.7 MHz | pads, menu, HUD, Mega Drive VDP, moves data between everyone |
| Mega Drive VDP | | clouds, mountains, stars, sun, moon, birds, HUD |
| Z80 | 3.6 MHz | music on the FM and PSG chips, entirely from its own 8 KB |
| Sega CD 68000 | 12.5 MHz | weather, clock and wildlife simulation; reshapes the clouds; ambience |
| Sega CD graphics ASIC | | the cloud dome: a rotated, perspective-mapped 320x120 plane, 20 pictures a second |
| Sega CD PCM chip | | rain, wind, birds, crickets, owl, thunder |

The SH-2s split the screen into left and right parts, and the split moves every frame so
both finish together. Without a Sega CD the main 68000 runs the simulation, the clouds
become a flat scrolling layer, and the 32X's PWM channels play the ambience.

The ground is a voxel height field (1024 x 1024 m, wrapping) drawn in depth slices, with
trees, grass, rocks and animals as scaled billboards that hills can hide.

## Is it more powerful than a PlayStation?

**Overall, no.** The tower has more general-purpose CPU than a PlayStation, but the
PlayStation has 3D hardware, and that matters far more.

The menu's BENCH entry draws the same 900 pictures along the trail and shows the totals:

| Benchmark | Average | Worst second | Pixels/s | Terrain samples/s | Billboards/s |
|---|---|---|---|---|---|
| Tower, PicoDrive | 18.1 fps | 15.0 | 2.29 million | 403,000 | 2,454 |
| 32X alone, PicoDrive | 18.0 fps | 15.0 | 2.28 million | 401,000 | 2,443 |
| Tower, with my bus and cache cost model | 15.8 fps | 12.0 | 2.01 million | 353,000 | 2,147 |
| 32X alone, with the cost model | 15.6 fps | 12.0 | 1.98 million | 348,000 | 2,118 |

| | Tower of Power | PlayStation | Ahead |
|---|---|---|---|
| General-purpose CPU | 2 x SH-2 at 23 MHz, plus two 68000s and a Z80 | one R3000A at 33.9 MHz | Tower |
| 3D geometry | software | GTE coprocessor | PlayStation |
| Drawing textured pixels | about 2.3 million/s, measured here | 33 million/s, theoretical peak | PlayStation, by up to 14 times |
| Polygons | software | 360,000 flat or 180,000 textured per second, as advertised | PlayStation |
| Picture layers | 32X picture, two scroll planes and sprites, combined for free | one frame buffer | Tower |
| Loading | 4 MB cartridge, instantly readable | CD-ROM | Tower |

So the claim holds on CPU count and clock, layers and loading. For what players see, I would
expect a PlayStation to draw this scene with polygons at a higher frame rate and resolution.

Two things the numbers also show:

* **The Sega CD does not raise the frame rate** (18.1 against 18.0 fps). It cannot reach the
  32X's frame buffer, so it adds things instead: the turning cloud dome and richer sound.
* The measured 2.3 million pixels a second includes the whole game: terrain sampling,
  sorting and simulation. The PlayStation figure is a peak that real games did not reach.

PlayStation figures:
[Wikipedia, PlayStation technical specifications](https://en.wikipedia.org/wiki/PlayStation_technical_specifications)
and [Video Game Console Library](https://www.videogameconsolelibrary.com/?p=87). Sources
disagree about what the advertised polygon rates cover.

## Caveats

* PicoDrive does not charge for SH-2 cache misses, slow ROM or bus conflicts, so its frame
  rates are optimistic. The cost model in `tools/emu/patch_picodrive.py` adds estimates of
  those, but it is my approximation and has never been checked against a console.
* A real console could show bugs the emulator hides, above all in Sega CD start-up, DMA
  timing and handshakes between the CPUs.
* The first 1 KB of 32X start-up code is Sega's standard boot block, which every 32X
  cartridge must contain. Everything else, art and music included, is generated by this
  repository.

## Building

    sudo tools/setup-toolchain.sh   # Debian/Ubuntu; builds an SH-2 GCC, once
    make

All art, terrain, music and sound comes from the Python scripts in `tools/`, and the build
is reproducible: a clean build gives the same ROM, byte for byte.

| Folder | Contents |
|---|---|
| `src/sh2` | both SH-2s: renderer (`draw.s`, `render.c`), world, palette, PWM |
| `src/m68k` | main 68000 |
| `src/sub` | Sega CD 68000 and graphics ASIC |
| `src/z80` | music driver |
| `src/shared` | simulation, sky colours, structures the CPUs exchange |
| `tools/emu` | scripted headless test runner, sound-chip solo, cost model, SH-2 profiler |
