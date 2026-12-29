# ULTRA DEMO 32X.  Toolchain: see tools/setup-toolchain.sh
SHCC   ?= /opt/sh-elf/bin/sh-elf-gcc
SHAS   ?= sh-elf-as
SHLD   ?= sh-elf-ld
M68CC  ?= m68k-linux-gnu-gcc
M68AS  ?= m68k-linux-gnu-as
M68LD  ?= m68k-linux-gnu-ld
B      := build
$(shell mkdir -p $(B))
SHFLAGS := -m2 -mb -O2 -ffreestanding -fomit-frame-pointer -fno-common -Wall -Wno-misleading-indentation -Wno-parentheses -I$(B) -Isrc
MFLAGS := -m68000 -O2 -ffreestanding -fomit-frame-pointer -fno-common -fno-pic -fno-builtin -fno-stack-protector -Wall -Wno-misleading-indentation -Wno-parentheses -Wno-array-bounds -I$(B) -Isrc
PY     := python3
NAME   := rom/ultra-demo-32x

all: $(NAME).32x

GEN := $(B)/.world $(B)/.sprites $(B)/.md $(B)/.audio $(B)/.music $(B)/.pal
$(B):; mkdir -p $(B)
$(B)/.world: tools/gen_world.py tools/palette.py | $(B); $(PY) $< $(B) && touch $@
$(B)/.sprites: tools/gen_sprites.py tools/palette.py | $(B); $(PY) $< $(B) && touch $@
$(B)/.md: tools/gen_md.py | $(B); $(PY) $< $(B) && touch $@
$(B)/.audio: tools/gen_audio.py | $(B); $(PY) $< $(B) && touch $@
$(B)/.music: tools/gen_music.py | $(B); $(PY) $< $(B) && touch $@
$(B)/.pal: tools/gen_pal.py tools/palette.py | $(B); $(PY) $< $(B) && touch $@
HDR := $(wildcard src/*/*.h) $(GEN)

SHOBJ := $(addprefix $(B)/sh_,crt0.o draw.o main.o render.o world.o palette.o pwm.o sky.o sintab.o sprites_gen.o)
$(B)/sh_%.o: src/sh2/%.s; $(SHAS) --isa=sh2 -big -o $@ $< 2>/dev/null || $(SHAS) -big -o $@ $<
$(B)/sh_%.o: src/sh2/%.c $(HDR); $(SHCC) $(SHFLAGS) -c -o $@ $<
$(B)/sh_%.o: src/shared/%.c $(HDR); $(SHCC) $(SHFLAGS) -c -o $@ $<
$(B)/sh_sprites_gen.o: $(B)/.sprites; $(SHCC) $(SHFLAGS) -Isrc/sh2 -c -o $@ $(B)/sprites_gen.c
$(B)/sh2.elf: $(SHOBJ) src/sh2/sh2.ld; $(SHCC) -m2 -mb -nostdlib -T src/sh2/sh2.ld -Wl,--no-warn-rwx-segments,-Map,$(B)/sh2.map -o $@ $(SHOBJ) -lgcc
$(B)/sh2.bin: $(B)/sh2.elf; $(SHCC:gcc=objcopy) -O binary $< $@ 2>/dev/null || sh-elf-objcopy -O binary $< $@
$(B)/sh2.sym: $(B)/sh2.elf; sh-elf-nm $< > $@

$(B)/m_%.o: src/m68k/%.s; $(M68AS) -m68000 -o $@ $<
$(B)/m_%.o: src/m68k/%.c $(HDR); $(M68CC) $(MFLAGS) -c -o $@ $<
$(B)/x_%.o: src/shared/%.s; $(M68AS) -m68000 -o $@ $<
$(B)/x_%.o: src/shared/%.c $(HDR); $(M68CC) $(MFLAGS) -c -o $@ $<
$(B)/x_md_gen.o: $(B)/.md; $(M68CC) $(MFLAGS) -c -o $@ $(B)/md_gen.c
$(B)/s_%.o: src/sub/%.s; $(M68AS) -m68000 -o $@ $<
$(B)/s_%.o: src/sub/%.c $(HDR); $(M68CC) $(MFLAGS) -c -o $@ $<
XOBJ := $(addprefix $(B)/x_,m68klib.o sim.o sintab.o)
$(B)/sub.elf: $(B)/s_crt0.o $(B)/s_main.o $(XOBJ) src/sub/sub.ld; $(M68LD) --no-warn-rwx-segments -z noexecstack -T src/sub/sub.ld -Map $(B)/sub.map -o $@ $(filter %.o,$^)
$(B)/m_crt0.o: $(B)/sub.bin $(B)/z80.bin $(GEN)
$(B)/m68k.elf: $(B)/m_crt0.o $(B)/m_main.o $(XOBJ) $(B)/x_sky.o $(B)/x_md_gen.o src/m68k/m68k.ld; $(M68LD) --no-warn-rwx-segments -z noexecstack -T src/m68k/m68k.ld -Map $(B)/m68k.map -o $@ $(filter %.o,$^)
$(B)/sub.bin $(B)/m68k.bin: %.bin: %.elf; m68k-linux-gnu-objcopy -O binary $< $@

$(B)/z80.bin: src/z80/crt0.s src/z80/driver.c $(B)/.music tools/ihx2bin.py Makefile
	sdasz80 -o $(B)/z_crt0.rel src/z80/crt0.s
	sdcc -mz80 --opt-code-speed -I$(B) -c -o $(B)/z_driver.rel src/z80/driver.c
	sdcc -mz80 --no-std-crt0 --code-loc 0x50 --data-loc 0x1C00 -o $(B)/z80.ihx $(B)/z_crt0.rel $(B)/z_driver.rel
	$(PY) tools/ihx2bin.py $(B)/z80.ihx $@ 0x1C00

$(NAME).32x: $(B)/sh2.bin $(B)/sh2.sym $(B)/m68k.bin tools/mkrom.py src/shared/romlayout.h; mkdir -p $(dir $(NAME)) && $(PY) tools/mkrom.py $(B) $(NAME)

clean:; rm -rf $(B)
.PHONY: all clean
.SECONDARY:
