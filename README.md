# tt2

A minimal, standalone teletype "hello world" for the monome AT32UC3B0512
(eurorack). It vendors [`libavr32`](libavr32/) and compiles only the boot +
screen path — enough to bring up the clocks/SPI and draw text to the OLED —
instead of the full teletype firmware.

## Layout

| Path | What |
|------|------|
| `module/main.c` | the application |
| `libavr32/` | vendored ASF + monome screen/font/region drivers |
| `CMakeLists.txt`, `cmake/` | the build (sources, flags, AVR32 toolchain file) |
| `Dockerfile` | the amd64 build environment (AVR32 toolchain + CMake/Ninja) |
| `flash.sh` | flash a hex to hardware over USB DFU (host) |

## Why a container?

The AVR32 cross-toolchain (`avr32-gcc`, GCC 4.4.7) is amd64-only and doesn't run
on modern macOS, so the build runs in the `monome-build` Docker image — under
Rosetta on Apple Silicon. The image pulls the prebuilt Atmel toolchain that
[monome archived](https://github.com/monome/avr32-toolchain-linux), so it builds
in about a minute (nothing is compiled from source). Flashing is separate: it
talks to the device over USB with `dfu-programmer`, which Docker can't reach, so
it runs on the host.

## Prerequisites

- Docker (Docker Desktop, with Rosetta enabled for x86 emulation)
- `dfu-programmer` on the host, for flashing: `brew install dfu-programmer`

## Build

```sh
make image   # build the monome-build image (one time / on Dockerfile change)
make build   # CMake build in the container -> build/tt2.hex
make shell   # interactive shell in the build container
make clean   # remove build/
```

`make build` runs `cmake -S . -B build -G Ninja && cmake --build build` inside
the container, with the repo bind-mounted, so `build/` lands on the host.

## Flash

Runs on the **host**:

```sh
# 1. Put the module in bootloader mode: hold the front button during power-on.
make flash            # flashes build/tt2.hex
# or: ./flash.sh path/to/other.hex
```

## Develop in CLion

Open the project in the dev container ([`.devcontainer/`](.devcontainer/)):
**Remote Development → Dev Containers → New Dev Container → From Local Project**,
select `.devcontainer/devcontainer.json`.

CLion runs inside the container, detects `CMakeLists.txt`, and gets a full,
native code model directly from CMake (`compile_commands.json` is exported
automatically) — go-to-definition and error-checking across the whole ASF tree,
no extra setup.
