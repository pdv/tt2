#!/bin/sh
# Run from the project root. Only the host downloads files.
set -eu

host=$(uname -s)-$(uname -m)
mode=${1:-fetch}
if [ "$#" -eq 0 ] && [ "$host" = Linux-x86_64 ]; then mode=native; fi
case "$mode" in
    native|install)
        if [ "$host" != Linux-x86_64 ]; then
            echo "The compiler needs x86-64 Linux. Use ./firmware.sh with a container runner." >&2
            exit 1
        fi ;;
    fetch|libavr32|editor) ;;
    *) echo "usage: $0 [native|fetch|libavr32|editor|install]" >&2; exit 2 ;;
esac

verify() {
    if command -v sha256sum >/dev/null; then sha256sum -c -
    else shasum -a 256 -c -
    fi
}

tools_url=https://raw.githubusercontent.com/monome/avr32-toolchain-linux/ac4fe6f831ffcd026147ce88bf8427df1678737b
manifest=cmake/avr32.sha256
while read -r sum file; do
    case "$mode:$file" in
        *:libavr32-*.tar.gz)
            rev=${file#libavr32-}
            url="https://codeload.github.com/monome/libavr32/tar.gz/${rev%.tar.gz}" ;;
        libavr32:*) continue ;;
        *:avr32-headers-*) headers=$file; url="$tools_url/$file" ;;
        editor:*) continue ;;
        *:avr32-gnu-*) compiler=$file; url="$tools_url/$file" ;;
        *:cmake-*)
            cmake=$file
            version=${file#cmake-}
            url="https://github.com/Kitware/CMake/releases/download/v${version%-linux-x86_64.tar.gz}/$file" ;;
        *:ninja-*)
            ninja=$file
            version=${file#ninja-}
            url="https://github.com/ninja-build/ninja/releases/download/v${version%-linux.zip}/ninja-linux.zip" ;;
        *) echo "unknown archive: $file" >&2; exit 1 ;;
    esac
    path=".deps/$file"
    if [ ! -f "$path" ] && [ "$mode" != install ]; then
        mkdir -p .deps
        curl -fLsS --retry 3 "$url" -o "$path.part"
        printf '%s  %s\n' "$sum" "$path.part" | verify
        mv "$path.part" "$path"
    else
        printf '%s  %s\n' "$sum" "$path" | verify
    fi
done < "$manifest"

case "$mode" in
    libavr32|editor|fetch) exit 0 ;;
    native|install) prefix=${2:-"$PWD/.deps/tools"} ;;
esac

# Reuse the installation while the pinned inputs match.
if [ -x "$prefix/cmake/bin/cmake" ] && [ -x "$prefix/cmake/bin/ninja" ] &&
   [ -x "$prefix/avr32/bin/avr32-gcc" ] && [ -f "$prefix/installed.sha256" ] &&
   [ "$(cat "$prefix/installed.sha256")" = "$(cat "$manifest")" ]; then
    exit 0
fi

mkdir -p "$prefix/cmake" "$prefix/avr32"
tar xzf ".deps/$cmake" --strip-components=1 -C "$prefix/cmake"
tar xzf ".deps/$compiler" --strip-components=1 -C "$prefix/avr32"
export PATH="$prefix/cmake/bin:$PATH"
cmake -E chdir "$prefix/cmake/bin" cmake -E tar xf "$PWD/.deps/$ninja"
cmake -E chdir "$prefix/avr32/avr32/include" cmake -E tar xf "$PWD/.deps/$headers"
cp "$manifest" "$prefix/installed.sha256"
