# neo6502-NES

An NES hardware emulation for the RP2040 based
[Olimex Neo6502](https://www.olimex.com/Products/Retro-Computers/Neo6502/)
retro computer. The board's real W65C02 runs the code; the RP2040 clocks it and
emulates the rest of the console (memory, video, input, storage).

## TODO list

- [x] Basic RAM memory emulation
- [x] Detect USB components
- [ ] Video out and simple file menu
- [ ] Load ROM in RAM/other mem
- [ ] Emulate PPU
- [ ] Emulate controls
- [ ] Playable game
- [ ] APU/others

## Building

You need:

- [Pico SDK](https://github.com/raspberrypi/pico-sdk) 2.x with its submodules
  (TinyUSB, which also provides FatFs). Tested with 2.2.0.
- Arm GNU toolchain (`arm-none-eabi-gcc`), CMake 3.13+, Python 3

```sh
git clone --recurse-submodules <this repository>
cd neo6502-NES
# already cloned without --recurse-submodules?  git submodule update --init

export PICO_SDK_PATH=/path/to/pico-sdk
cmake -B build
cmake --build build -j
```

This produces `build/nes_emu.uf2`; copy it to the RP2040 in BOOTSEL mode. With
SDK 2.x, the first configure also downloads and builds `picotool` unless it is
installed.

Build options (`cmake -B build -D...`):

| Option | Default | |
| --- | --- | --- |
| `PICODVI_PATH` | `lib/picodvi` (submodule) | PicoDVI checkout |
| `PICO_TINYUSB_PATH` | the SDK's `lib/tinyusb` | TinyUSB checkout (env var also works) |
| `FATFS_PATH` | `${PICO_TINYUSB_PATH}/lib/fatfs/source` | FatFs sources; `ffconf.h` there is used |

Compile-time switches (for example `CFLAGS="-DNES_VIDEO_PAL" cmake -B build`):

- `NES_VIDEO_PAL`: show all 240 lines instead of the 224 visible on NTSC
- `NES_DEBUG_BUS=1`: print every 65C02 bus access on the UART (very slow)

## Source layout

| Path | |
| --- | --- |
| `src/main.c` | Start-up and main loop |
| `src/board/` | Neo6502 pin assignments |
| `src/cpu/` | 65C02 control (clock, reset, interrupts) and bus/memory access |
| `src/video/` | HDMI output (PicoDVI) and 8x8 text drawing |
| `src/audio/` | Audio (placeholder, empty) |
| `src/usb/` | USB host: keyboard, USB drives (FatFs), TinyUSB config |
| `test/` | Host-side tests (empty for now) |
| `lib/` | Third-party code: PicoDVI (submodule), font8x8 |

Includes are relative to `src/`, e.g. `#include "cpu/mem.h"`.

## Hardware notes

- Debug console: UART0, TX on GPIO 28 and RX on GPIO 29, 9600 baud.
- The system clock runs at 252 MHz (the HDMI bit clock), with the core voltage
  raised to 1.2 V.
- Core 1 is dedicated to HDMI; core 0 runs the 65C02 bus loop and USB.
- GPIO assignments are in [src/board/neo6502_pins.h](src/board/neo6502_pins.h).

## License

neo6502-NES is licensed under the GNU General Public License v3, see
[LICENSE](LICENSE).

Parts of it are adapted from third-party code, and the firmware is built with
the Pico SDK, TinyUSB, PicoDVI and FatFs. Those keep their own permissive
licenses (MIT, BSD-3-Clause, zlib, FatFs), all compatible with the GPL; see
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for what comes from where and
the license texts.
