# ---------------------------------------------------------------------------
# devkitSMS / SDCC project Makefile  (single 32/48 KiB ROM, no bank switching)
#
# Assumes the toolchain from scripts/setup_toolchain.sh is installed and on PATH.
# Override DEVKIT if you installed it somewhere other than ~/.devkitsms.
# ---------------------------------------------------------------------------
DEVKIT   ?= $(HOME)/.devkitsms
PROG     ?= puckorbit

CC       := sdcc
IHX2SMS  := ihx2sms
FOLDER2C := folder2c

CFLAGS   := -mz80 -I$(DEVKIT)/include --peep-file $(DEVKIT)/include/peep-rules.txt -Isrc
LDFLAGS  := -mz80 --no-std-crt0 --data-loc 0xC000

# List your object files here. data.rel (generated from assets/) must come
# with the rest; the crt0 and libs are added explicitly at link time.
OBJS     := gfx.rel sound.rel main.rel

all: $(PROG).sms

# Assets: every file in data/ becomes a const array in data.c/.h via folder2c.
# Put pre-converted tiles/palettes/music (.psgcompr/.bin/.psg/.1bpp) in data/.
src/gfx.c src/gfx.h: tools/gen.py
	python3 tools/gen.py src

%.rel: src/%.c src/gfx.h
	$(CC) $(CFLAGS) --max-allocs-per-node 20000 -c $< -o $@

# Always relink: a failed link still leaves a stale .ihx that would look "fresh".
.PHONY: $(PROG).ihx
$(PROG).ihx: $(OBJS)
	$(CC) -o $@ $(LDFLAGS) $(DEVKIT)/lib/crt0_sms.rel $(OBJS) \
	      $(DEVKIT)/lib/SMSlib.lib $(DEVKIT)/lib/PSGlib.lib

# ihx2sms pads the ROM and (if a SEGA header is embedded) fixes the checksum.
$(PROG).sms: $(PROG).ihx
	$(IHX2SMS) $< $@

# Automated playtest — see assets/playtest.example.txt and references/testing.md.
# The .noi symbol file is produced by the SDCC linker next to the .ihx.
playtest: $(PROG).sms
	@mkdir -p shots
	smstest $(PROG).sms tests/playtest.txt

clean:
	rm -f *.rel *.ihx *.sym *.lst *.map *.noi *.lk *.asm *.rst \
	      $(PROG).sms

.PHONY: all playtest clean
