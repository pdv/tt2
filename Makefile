# tt2 — host-side convenience wrapper.
#
# Fetch on the host so a cached build needs no container networking.
#
# Flashing runs on the HOST — dfu-programmer needs USB access.

IMAGE   := monome-build
PLATFORM := linux/amd64
CONTAINER := container
LIB_REV := b37dc3f6c67a796072ae9196551938c9d2863875
TOOLS_URL := https://raw.githubusercontent.com/monome/avr32-toolchain-linux/ac4fe6f831ffcd026147ce88bf8427df1678737b
LIB := .deps/libavr32-$(LIB_REV).tar.gz
CMAKE_ARCHIVE := .deps/cmake-3.31.8-linux-x86_64.tar.gz
NINJA_ARCHIVE := .deps/ninja-1.12.1-linux.zip
TOOLS := .deps/avr32-gnu-toolchain-3.4.3.820-linux.any.x86_64.tar.gz .deps/avr32-headers-6.2.0.742.zip

# One-shot build container: repo mounted at /target, removed on exit.
RUN := $(CONTAINER) run --rm --platform $(PLATFORM) -v "$(CURDIR):/target" -w /target $(IMAGE) bash -c

.PHONY: build clean shell image flash help sim test deps

$(LIB): URL = https://codeload.github.com/monome/libavr32/tar.gz/$(LIB_REV)
$(TOOLS): URL = $(TOOLS_URL)/$(@F)
$(CMAKE_ARCHIVE): URL = https://github.com/Kitware/CMake/releases/download/v3.31.8/$(@F)
$(NINJA_ARCHIVE): URL = https://github.com/ninja-build/ninja/releases/download/v1.12.1/ninja-linux.zip
$(LIB) $(TOOLS) $(CMAKE_ARCHIVE) $(NINJA_ARCHIVE):
	mkdir -p .deps
	curl -fLsS --retry 3 "$(URL)" -o "$@.part"
	mv "$@.part" "$@"

## deps: cache and verify the firmware and builder archives for offline use
deps: $(LIB) $(TOOLS) $(CMAKE_ARCHIVE) $(NINJA_ARCHIVE)
	cd .deps && $(if $(shell command -v sha256sum),sha256sum,shasum -a 256) -c ../cmake/avr32.sha256

## build: configure + compile the firmware (build/tt2.hex)
build: $(LIB)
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
shell: $(LIB)
	$(CONTAINER) run --rm -it --platform $(PLATFORM) \
		-v "$(CURDIR):/target" -w /target $(IMAGE) bash

## image: build the monome-build container image
image: deps
	$(CONTAINER) build --platform $(PLATFORM) -t $(IMAGE) .

## flash: flash build/tt2.hex to the device (HOST; needs dfu-programmer,
## module in bootloader mode — hold the front button during power-on)
flash:
	./flash.sh build/tt2.hex

help:
	@grep -E '^## ' $(MAKEFILE_LIST) | sed 's/^## //'

.DEFAULT_GOAL := build
