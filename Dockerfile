# make image stages the verified archives on the host. No package mirrors.
FROM ubuntu:22.04
ENV PATH="/avr32-tools/bin:/opt/cmake/bin:${PATH}"
COPY cmake/avr32.sha256 /opt/avr32.sha256
RUN --mount=type=bind,source=.deps,target=/archives \
    cd /archives && sha256sum -c /opt/avr32.sha256 \
    && mkdir /opt/cmake /avr32-tools \
    && tar xzf cmake-*-linux-x86_64.tar.gz --strip-components=1 -C /opt/cmake \
    && tar xzf avr32-gnu-toolchain-*.tar.gz --strip-components=1 -C /avr32-tools \
    && cd /avr32-tools/avr32/include && cmake -E tar xf /archives/avr32-headers-*.zip \
    && cd /opt/cmake/bin && cmake -E tar xf /archives/ninja-*-linux.zip \
    && ninja --version && avr32-gcc --version
WORKDIR /target
