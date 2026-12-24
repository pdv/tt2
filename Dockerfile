# ./firmware.sh image stages the same Linux x86-64 tools used by native builds.
FROM ubuntu:22.04
WORKDIR /opt/tt2
COPY deps.sh ./
COPY cmake/avr32.sha256 cmake/
RUN --mount=type=bind,source=.deps,target=/opt/tt2/.deps ./deps.sh install /opt/tt2
ENV PATH="/opt/tt2/avr32/bin:/opt/tt2/cmake/bin:${PATH}"
WORKDIR /target
