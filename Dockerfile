# Build environment for the tt2 AVR32 firmware (AT32UC3B0512).
#
# Uses the prebuilt Atmel AVR32 GNU toolchain (GCC 4.4.7) that monome archived,
# so there's nothing to compile — the image builds in ~1 min. The toolchain is
# an x86_64 Linux binary; on Apple Silicon Docker runs it under Rosetta:
#   docker build --platform linux/amd64 -t monome-build .

FROM --platform=linux/amd64 ubuntu:22.04
ARG DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install --no-install-recommends -y \
    ca-certificates \
    curl \
    unzip \
    cmake \
    ninja-build \
    git \
    && rm -rf /var/lib/apt/lists/*

# Prebuilt toolchain + AVR32 device headers (archived by monome).
# https://github.com/monome/avr32-toolchain-linux
ARG TC_BASE=https://github.com/monome/avr32-toolchain-linux/raw/master
ARG TC_ARCHIVE=avr32-gnu-toolchain-3.4.3.820-linux.any.x86_64.tar.gz
ARG HDR_ARCHIVE=avr32-headers-6.2.0.742.zip
RUN curl -fsSL "$TC_BASE/$TC_ARCHIVE" | tar xz -C /opt \
    && mv /opt/avr32-gnu-toolchain-linux_x86_64 /avr32-tools \
    && curl -fsSL -o /tmp/headers.zip "$TC_BASE/$HDR_ARCHIVE" \
    && unzip -q /tmp/headers.zip -d /avr32-tools/avr32/include \
    && rm /tmp/headers.zip
ENV PATH="/avr32-tools/bin:${PATH}"

# Avoid git "dubious ownership" when the repo is bind-mounted at /target.
RUN git config --global --add safe.directory /target

WORKDIR /target
