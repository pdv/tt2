# tt2 — host-side convenience wrapper.
#
# The firmware is built with CMake inside the monome-build container
# (the AVR32 cross-toolchain is amd64-only and won't build on macOS). CLion
# drives CMake directly; these targets are for quick command-line builds.
#
# Flashing runs on the HOST — dfu-programmer needs USB access.

IMAGE   := monome-build
PLATFORM := linux/amd64
CONTAINER := container

# One-shot build container: repo mounted at /target, removed on exit.
RUN := $(CONTAINER) run --rm --platform $(PLATFORM) -v "$(CURDIR):/target" -w /target $(IMAGE) bash -c

.PHONY: build clean shell image flash help sim test

## build: configure + compile the firmware (build/tt2.hex)
build:
	$(RUN) "cmake -S . -B build -G Ninja && cmake --build build"

# Native targets use the host compiler, not avr32-gcc.
HOST_FLAGS := -std=c99 -Wall -Wextra -Werror -Imodule

build/engine.o: module/engine.c module/engine.h
	mkdir -p build
	$(CC) $(HOST_FLAGS) -c $< -o $@

build/sim: simulator/main.rs build/engine.o
	rustc --edition=2021 $< -C link-arg=build/engine.o -o $@

## sim: run the shared engine in a native Rust terminal simulator
sim: build/sim
	./build/sim

## test: run engine and keyboard tests on the host
test: build/engine.o tests/engine.c
	$(CC) $(HOST_FLAGS) tests/engine.c build/engine.o -o build/test-engine
	./build/test-engine

## clean: remove the build directory
clean:
	rm -rf build

## shell: interactive shell in the build container
shell:
	$(CONTAINER) run --rm -it --platform $(PLATFORM) \
		-v "$(CURDIR):/target" -w /target $(IMAGE) bash

## image: build the monome-build container image
image:
	$(CONTAINER) build --platform $(PLATFORM) -t $(IMAGE) .

## flash: flash build/tt2.hex to the device (HOST; needs dfu-programmer,
## module in bootloader mode — hold the front button during power-on)
flash:
	./flash.sh build/tt2.hex

help:
	@grep -E '^## ' $(MAKEFILE_LIST) | sed 's/^## //'

.DEFAULT_GOAL := build
