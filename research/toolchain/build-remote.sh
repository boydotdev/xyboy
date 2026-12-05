#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
host=${BFIN_HOST:?Set BFIN_HOST (e.g. user@build-host)}
ssh "$host" 'mkdir -p ~/xyboy-toolchain'
rsync -az toolchain/ "$host:xyboy-toolchain/"
ssh "$host" 'cd ~/xyboy-toolchain && docker build --progress=plain -t xyboy-bfin:e4408a1 .'
