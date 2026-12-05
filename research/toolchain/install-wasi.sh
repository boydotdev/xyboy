#!/bin/sh
set -eu
cache=${XYBOY_TOOLCHAIN_CACHE:-$HOME/.cache/xyboy-toolchain}
mkdir -p "$cache"
free_kb=$(df -Pk "$cache" | awk 'NR==2 {print $4}')
[ "$free_kb" -gt 23068672 ] || { echo 'Need >22 GiB free to preserve the 20 GiB reserve' >&2; exit 1; }
archive="$cache/wasi-sdk.tar.gz"
curl -fLsS --retry 5 --speed-time 30 --speed-limit 1024 https://github.com/WebAssembly/wasi-sdk/releases/download/wasi-sdk-34/wasi-sdk-34.0-arm64-macos.tar.gz -o "$archive"
printf '%s  %s\n' 9c59398106b417f8f14913380fdf0097a8cc0ff4af9eb3ce0065a859e88d49e9 "$archive" | shasum -a 256 -c -
tar -xzf "$archive" -C "$cache"
