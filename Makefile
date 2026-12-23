# tt2 — host-side convenience wrapper.
#
# The firmware is built with CMake inside the monome-build Docker container
# (the AVR32 cross-toolchain is amd64-only and won't build on macOS). CLion
# drives CMake directly; these targets are for quick command-line builds.
#
# Flashing runs on the HOST — Docker has no USB passthrough.

IMAGE   := monome-build
PLATFORM := linux/amd64
CONTAINER := container

# One-shot build container: repo mounted at /target, removed on exit.
RUN := $(CONTAINER) run --rm --platform $(PLATFORM) -v "$(CURDIR):/target" -w /target $(IMAGE) bash -c

.PHONY: build clean shell image flash help

## build: configure + compile the firmware (build/tt2.hex)
build:
	$(RUN) "cmake -S . -B build -G Ninja && cmake --build build"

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
