# RUNNER overrides host selection. Keep CONTAINER for existing invocations.
HOST := $(shell uname -s)-$(shell uname -m)
ifeq ($(HOST),Linux-x86_64)
RUNNER ?= $(or $(CONTAINER),native)
else
RUNNER ?= $(or $(CONTAINER),$(if $(filter Darwin-%,$(HOST)),container,docker))
endif
IMAGE := monome-build
PLATFORM := linux/amd64

ifeq ($(RUNNER),native)
BUILDER := docker
TREE := native
PREP := native
# The archived AVR32 assembler aborts loading modern glibc LC_TIME data.
RUN := env LC_ALL=C PATH="$(CURDIR)/.deps/tools/avr32/bin:$(CURDIR)/.deps/tools/cmake/bin:$$PATH"
else
BUILDER := $(RUNNER)
# CMake caches absolute tool paths, which can differ across images.
TREE := container-$(subst :,_,$(subst /,_,$(IMAGE)))
PREP := libavr32
ifeq ($(RUNNER),docker)
USER_FLAG := --user $(shell id -u):$(shell id -g)
endif
RUN = $(RUNNER) run --rm $(USER_FLAG) $(if $(filter shell,$@),-it) \
      --platform $(PLATFORM) -v "$(CURDIR):/target" -w /target $(IMAGE)
endif

.PHONY: build clean shell image flash help sim test deps

## build: configure and compile the firmware (build/tt2.hex)
build:
	./deps.sh $(PREP)
	$(RUN) sh -c 'cmake -S . -B build/$(TREE) -G Ninja && cmake --build build/$(TREE)'
	@cd build && ln -sf $(TREE)/tt2.* $(TREE)/compile_commands.json .

## deps: cache all dependencies and install tools on x86-64 Linux
deps:
	./deps.sh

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

## shell: open a shell in the firmware build environment
shell:
	./deps.sh $(PREP)
	$(RUN) bash

## image: build the optional Linux builder image
image:
	./deps.sh fetch
	$(BUILDER) build --platform $(PLATFORM) -t $(IMAGE) .

## flash: flash the existing build/tt2.hex over USB from the host
flash:
	./flash.sh

help:
	@sed -n 's/^## //p' $(MAKEFILE_LIST)
