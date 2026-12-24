#!/bin/sh
# Run the same firmware preset locally or in the amd64 Linux builder.
set -eu
cd "$(dirname "$0")"
case "$(uname -s)-$(uname -m)" in
    Linux-x86_64) runner=${RUNNER:-native} ;;
    Darwin-*) runner=${RUNNER:-container} ;;
    *) runner=${RUNNER:-docker} ;;
esac
image=${IMAGE:-monome-build}
case "${1:-build}" in
    image)
        ./deps.sh fetch
        if [ "$runner" = native ]; then runner=docker; fi
        exec "$runner" build --platform linux/amd64 -t "$image" . ;;
    build|shell) ;;
    *) echo "usage: $0 [build|image|shell]" >&2; exit 2 ;;
esac

action=${1:-build}
if [ "$runner" = native ]; then
    ./deps.sh native
    export PATH="$PWD/.deps/tools/avr32/bin:$PWD/.deps/tools/cmake/bin:$PATH"
    export LC_ALL=C
    tree=firmware
    set --
else
    ./deps.sh libavr32
    tree=firmware-$(printf '%s' "$image" | tr '/:' '__')
    set -- "$runner" run --rm --platform linux/amd64 -v "$PWD:/target" -w /target
    if [ "$runner" = docker ]; then set -- "$@" --user "$(id -u):$(id -g)"; fi
    if [ "$action" = shell ]; then set -- "$@" -it; fi
    set -- "$@" "$image"
fi

if [ "$action" = shell ]; then exec "$@" bash; fi
"$@" sh -c 'cmake --preset firmware -B "$1" && cmake --build "$1"' sh "build/$tree"
cd build
ln -sf "$tree"/tt2.* .
