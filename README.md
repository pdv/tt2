# tt2

A standalone four-lane CV sequencer for monome Teletype. A rising edge advances
a pattern and sends a short trigger. Try it on the host, or edit the patterns
in RAM with a USB keyboard on the module. This is a bring-up build with no
scene storage, calibration loading, i2c, MIDI or grid support.

## Try it without hardware

Use a native C compiler, CMake 3.21+, Ninja and recent Rust. The simulator
runs the firmware's C engine with a Rust terminal on your computer.

```sh
cmake --preset host
cmake --build --preset host --target sim
```

Time advances only when you enter `+milliseconds`. Each line shows the OLED
text, TR bits and 12-bit DAC codes. Try these lines in order.

```text
(lane 1 500 param in)
adc 1024 4095
1234
+10
1
adc 1024 0
+10
1
5
quit
```

`1234` is one simultaneous hit. Lane 1 goes to 0.5 V, then samples the knob at
5 V on the next hit. Changing the knob leaves the output there until the next
hit samples IN at about 1.25 V. Gate 5 clears lane 1. `reset` clears all outputs
and rewinds every pattern. The simulator models the engine, not USB enumeration,
physical pin timing or analog calibration.

## Play it

| Input on the panel or number row | Action |
| --- | --- |
| 1–4 | Advance the matching lane, update CV, start a nominal 10 ms TR pulse |
| 5–8 | Rewind lanes 1–4 respectively, zero their CV and stop their TR |
| Front button or Esc | Cancel typing and reset all lanes, keeping the patterns |
| IN and PARAM | Shown as raw 0–4095 on the OLED, sampled by `in` and `param` steps |

On a directly connected USB HID boot keyboard with US key positions, type
`(lane 1 250 param 1500 in)` and press Enter. Use Shift+9 and Shift+0 for the
parentheses, Backspace to correct a character and forward Delete to cancel.
The bottom row scrolls to the last 20 characters. External clocks keep working
while you type. `KBD` means the keyboard has started polling.

This single S-expression sets lane 1–4 to a loop of 1–8 steps. Each step is an
integer millivolt value from 0 to 5000, `in`, or `param`. Both analog sources map
their full ADC range onto 0–5 V. They are sampled when the clock is serviced and
held. A valid edit resets just that lane. A rejected edit leaves it running.
Power loss restores the defaults. There is no general Lisp evaluator yet.

Reset and clock in the same captured batch play step one. For reliable phrasing
with separate gates, send reset slightly before the downbeat. A new clock during
a pulse extends it. Multiple rises on one input within one pass can coalesce.
The OLED stretches input activity to 100 ms. Its CV values are requests,
not measured output voltages.

## Cirklon and Assimil8or

Keep the MIDI notes from Cirklon to Assimil8or. Use the Cirklon CVIO
[5 V V-gate setting](https://www.sequentix.com/pages/faq) for the eight gate
outputs, wired one-to-one into Teletype. Start with just gate 1 advancing
`(lane 1 0 500 1500 750 2000)`, and gate 5 resetting it before a phrase.
Patch CV1 to a spare [Assimil8or CV input](https://www.rossum-electro.com/products/assimil8or/)
and assign a small amount to sample start. Place the Cirklon gate a little ahead
of the MIDI note so the voltage is ready when the sample starts. Try a different
rhythm on gate 2 with `(lane 2 param)` for stepped manual modulation.

## Native C development

Use the **host** preset in your editor or terminal. It builds a debug version
of the engine and tests with the local C compiler. You can run the tests
offline with just CMake 3.21+, Ninja and a C compiler. Only the simulator
needs Rust. On macOS with Apple's command line tools, Homebrew users can
install the build tools with `brew install cmake ninja`.

```sh
cmake --preset host
cmake --build --preset host
ctest --preset host
```

Debug `build/host/test-engine` directly, or run the same tests under
AddressSanitizer and UndefinedBehaviorSanitizer with Clang or GCC.

```sh
cmake --preset sanitize
cmake --build --preset sanitize
ctest --preset sanitize
```

### Editor setup

[.clangd](.clangd) points clangd at `build/host/compile_commands.json` for
the engine and tests. For navigation and completion in the board and USB
code, fetch the pinned library and device headers and reconfigure once.

```sh
./deps.sh editor
cmake --preset host
```

CMake generates `build/host/board/compile_flags.txt` from the firmware's
include paths. A [clangd-only header](cmake/clangd-avr32.h) declares AVR32
intrinsics. Clang still uses host types and alignment. Use the firmware
build to check target-specific code. No container is needed for editing.

## Build firmware

Run `./firmware.sh` to produce `build/tt2.hex`. The script selects the
environment, runs the **firmware** CMake preset with `avr32-gcc` and Ninja,
and links the latest successful outputs into `build/`.

- **x86-64 Linux** uses local tools in `.deps/tools/`. The first build needs
  curl, tar, gzip and sha256sum. No root access or system CMake is required.
- **macOS** uses Apple's `container` with Linux amd64 support. Start the
  container service and run `./firmware.sh image` once if you need the
  `monome-build` image.
- **Other hosts** default to Docker with BuildKit and Linux amd64 support.
  To select Docker on macOS use `RUNNER=docker ./firmware.sh image` and
  `RUNNER=docker ./firmware.sh`. Other runner values are `native` and `container`.

Use `./firmware.sh shell` for an interactive shell with the firmware tools.
Each environment has its own build directory. If you replace an image under
the same tag and change compiler paths, remove its `build/firmware-<image>`
directory before rebuilding.

### Dependencies and offline builds

[deps.sh](deps.sh) verifies the [pinned archive hashes](cmake/avr32.sha256).
Run `./deps.sh fetch` to cache libavr32, Atmel GCC 4.4.7, device headers,
CMake and Ninja in `.deps/`. The Dockerfile installs from these archives.
Building with an existing image needs only the libavr32 archive on the host.
To work on the library locally, pass
`-DFETCHCONTENT_SOURCE_DIR_LIBAVR32=/absolute/path/to/libavr32` at configure time.

For direct builds on x86-64 Linux, the firmware preset sets the C locale
required by the archived assembler. Run from the repository root.

```sh
./deps.sh native
export PATH="$PWD/.deps/tools/avr32/bin:$PWD/.deps/tools/cmake/bin:$PATH"
cmake --preset firmware
cmake --build --preset firmware
```

This writes `build/firmware/tt2.hex`. Pass that path to `./flash.sh` when
flashing a direct build.

For a private backup, keep this source revision and the five archives
together. Restore them and run `./firmware.sh` offline on x86-64 Linux.
On macOS also save the builder with
`container image save --platform linux/amd64 -o monome-build.oci.tar monome-build`
and restore it with `container image load -i monome-build.oci.tar`. Rebuilding
the image needs the Ubuntu 22.04 amd64 base.

## Flash and first hardware checks

**Back up anything you want to keep.** The host script erases the device
application before flashing. Do not assume existing scenes or calibration
survive. Install `dfu-programmer` on the host. Follow
[monome's USB procedure](https://github.com/monome/libavr32#building-a-firmware).

1. Start with USB disconnected. Hold the front button while powering on,
   then attach the USB A–A update cable to the computer and module.
2. Run `./flash.sh` after a successful build. For another image use
   `./flash.sh path/to/image.hex`. Disconnect the update cable after completion.
   Monome recommends a power cycle to restore normal USB host mode.
3. Check for four idle CV rows, zero outputs and a changing PARAM reading.
   Connect a simple boot keyboard. Press 1 four times and check CV1 for about
   0.5, 1, 1.5 and 2 V with a meter. Check TR1 with a scope or trigger monitor.
   Press 5 to zero lane 1.
4. Check lanes 2, 3 and 4 for initial outputs near 2, 0.75 and 2.5 V.
   Test all eight external inputs separately and look for the corresponding
   digit on the top row. Check the front reset and keyboard reconnect.
5. Try `(lane 1 param in)` and alternate between the knob and a known voltage
   at IN. Confirm the held value only changes on the next clock. Verify timing
   under OLED activity before relying on it in a patch.

### Avoiding a case power cycle

The [UC3 bootloader manual, §§6.3 and 7.2](https://ww1.microchip.com/downloads/aemDocuments/documents/OTH/ProductDocuments/DataSheets/doc7745.pdf)
checks the button on external reset, including power-on. A watchdog reset by
itself normally restarts the application. An accessible external reset would
also work with the button held, but the reset connection on this board has
not been verified. Software entry on the documented bootloader uses the
nonvolatile `ISP_FORCE` flag (GP fuse 31) followed by a watchdog reset. The
bootloader clears that flag on START. Verify the installed loader before trying
that approach. This build leaves the fuses alone. For now, use RAM edits and
the simulator to avoid a flash for each change.

## Code and memory

- [module/main.c](module/main.c) owns GPIO, SPI, the cycle counter and OLED.
  The PA00–07 interrupt latches edges while foreground code services the bus.
  Board mapping follows [monome's initialization](https://github.com/monome/libavr32/blob/b37dc3f6c67a796072ae9196551938c9d2863875/src/init_teletype.c)
  and [Teletype's DAC order](https://github.com/monome/teletype/blob/e390bacdf024f2234e2ade6a4821773b9a80a322/module/main.c#L231-L262).
- [module/keyboard.c](module/keyboard.c) uses the ASF USB host
  stack and selects HID boot protocol. Hubs and report-only keyboards are unsupported.
- [module/engine.c](module/engine.c) contains the allocation-free sequencer,
  keyboard decoding, editor and OLED text. [tests/engine.c](tests/engine.c)
  runs against the same source as [simulator/main.rs](simulator/main.rs).
- [Rust's avr-none](https://doc.rust-lang.org/rustc/platform-support/avr-none.html)
  targets 8-bit AVR. The [AT32UC3B0512](https://www.microchip.com/en-us/product/at32uc3b0512)
  needs AVR32 code generation even for a static library with a C ABI. Keep
  native Rust on the host. A next step could be a Rust compiler for a larger
  S-expression language emitting compact instructions for a bounded C evaluator.
- The [linker script](https://github.com/monome/libavr32/blob/b37dc3f6c67a796072ae9196551938c9d2863875/src/link_uc3b0512.lds) maps 96 KiB RAM and
  512 KiB flash. The build reserves 8 KiB for the stack and 200 KiB of flash
  for NVRAM. The first 8 KiB of the binary cover the bootloader area, skipped
  by the flash script. Check `avr32-size -A build/tt2.elf` in `./firmware.sh shell`.
  The default summary counts reserved heap and stack in BSS. The initial demo
  uses about 7.25 KiB of static RAM and 21 KiB of application flash. USB also
  allocates memory at runtime.

## Third-party code

The firmware uses [monome/libavr32](https://github.com/monome/libavr32/tree/b37dc3f6c67a796072ae9196551938c9d2863875)
for board support, the display and the Atmel Software Framework (ASF).
The [upstream GPLv2 license](LICENSES/libavr32-GPL-2.0.txt) is reproduced here.
The source archive retains the original file notices, including those for
ASF and libfixmath. Henrik Theiling designed the bitmap font for Liquid
Rendering in 2009. Monome adapted it for Aleph in 2012.

Before distributing firmware, review the combined terms, including the
[ASF conditions](https://github.com/monome/libavr32/blob/b37dc3f6c67a796072ae9196551938c9d2863875/asf/avr32/drivers/usbb/usbb_host.c#L1-L43)
limiting use and redistribution to Atmel microcontroller products. Keep the
applicable notices and license texts with releases and provide the matching
application and library sources and build scripts. The builder and its
toolchain have separate redistribution terms.
